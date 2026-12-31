#include "data_file.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <malloc.h>

#ifdef __psp__
#include <pspkernel.h>
#endif

namespace {

constexpr uint32_t VERSION = 11;
constexpr uint32_t ALIGNMENT = 64;
constexpr uint32_t ENTRIES_MAX = 1024;

struct Header {
	char magic[8];
	uint32_t version;
	uint32_t count;
};

struct Entry {
	char name[16];
	uint32_t offset;
	uint32_t size;
};

// Everything apart from the songs of the stages stays in memory. A PSP-1000
// has no room for all songs, so there is one more block for those of one stage.
uint8_t *data = nullptr;
uint32_t data_size = 0;
char file_path[256];

struct Range {
	uint32_t start = UINT32_MAX;
	uint32_t end = 0;

	bool empty() const { return (end <= start); }
	uint32_t size() const { return (empty() ? 0 : (end - start)); }
	bool contains(const Entry &e) const {
		return ((e.offset >= start) && ((e.offset + e.size) <= end));
	}
};

uint8_t *songs = nullptr;
uint32_t songs_capacity = 0;
Range songs_loaded;

const Header &header() {
	return *reinterpret_cast<const Header *>(data);
}

const Entry *entries() {
	return reinterpret_cast<const Entry *>(data + sizeof(Header));
}

// Returns the stage that a song belongs to, or -1.
int stage_of(const Entry &e) {
	const bool song = (
		!std::strncmp(e.name, "song", 4) && (e.name[4] >= '0') && (e.name[4] <= '9')
	);
	return (song ? (e.name[4] - '0') : -1);
}

Range songs_of(const Entry *entries, uint32_t count, int stage) {
	Range range;
	for (uint32_t i = 0; i < count; i++) {
		const Entry &e = entries[i];
		if (stage_of(e) == stage) {
			range.start = ((e.offset < range.start) ? e.offset : range.start);
			const uint32_t end = (e.offset + e.size);
			range.end = ((end > range.end) ? end : range.end);
		}
	}
	return range;
}

bool valid_header(const Header &h, uint32_t file_size) {
	return (
		!std::memcmp(h.magic, "TH02PACK", 8) && (h.version == VERSION) &&
		(h.count <= ENTRIES_MAX) &&
		(h.count <= ((file_size - sizeof(Header)) / sizeof(Entry)))
	);
}

// Finds out how much of the file stays in memory. Returns 0 for a bad table.
uint32_t base_size_of(const Entry *entries, uint32_t count, uint32_t file_size) {
	uint32_t base = file_size;
	for (uint32_t i = 0; i < count; i++) {
		const Entry &e = entries[i];
		if (
			(e.offset % ALIGNMENT) || (e.offset > file_size) ||
			(e.size > (file_size - e.offset))
		) {
			return 0;
		}
		if ((stage_of(e) >= 0) && (e.offset < base)) {
			base = e.offset;
		}
	}
	for (uint32_t i = 0; i < count; i++) {
		if ((stage_of(entries[i]) < 0) && ((entries[i].offset + entries[i].size) > base)) {
			return 0;
		}
	}
	return ((base < (sizeof(Header) + (count * sizeof(Entry)))) ? 0 : base);
}

const uint8_t *bytes(const Entry &e) {
	if (stage_of(e) < 0) {
		return (data + e.offset);
	}
	return (songs_loaded.contains(e) ? (songs + (e.offset - songs_loaded.start)) : nullptr);
}

void unload() {
	std::free(data);
	std::free(songs);
	data = songs = nullptr;
	data_size = songs_capacity = 0;
	songs_loaded = {};
}

bool read_table(FILE *file, uint32_t file_size) {
	Header h;
	if ((file_size < sizeof(h)) || (std::fread(&h, sizeof(h), 1, file) != 1)) {
		return false;
	}
	if (!valid_header(h, file_size)) {
		return false;
	}
	auto *table = static_cast<Entry *>(std::malloc((h.count + 1) * sizeof(Entry)));
	if (table && (std::fread(table, sizeof(Entry), h.count, file) == h.count)) {
		data_size = base_size_of(table, h.count, file_size);
		for (int stage = 0; stage < 10; stage++) {
			const uint32_t size = songs_of(table, h.count, stage).size();
			songs_capacity = ((size > songs_capacity) ? size : songs_capacity);
		}
	}
	std::free(table);
	return (data_size > 0);
}

const Entry *find(const char *name) {
	if (data) {
		for (uint32_t i = 0; i < header().count; i++) {
			if (!std::strncmp(entries()[i].name, name, sizeof(Entry::name))) {
				return &entries()[i];
			}
		}
	}
	return nullptr;
}

template <class T> const T *find_exact(const char *name) {
	const Entry *e = find(name);
	return ((e && (e->size == sizeof(T)))
		? reinterpret_cast<const T *>(bytes(*e))
		: nullptr
	);
}

bool valid_map(const StageMap &map) {
	if ((map.length < 4) || (map.length > sizeof(map.order))) {
		return false;
	}
	for (uint32_t i = 0; i < map.length; i++) {
		if (map.order[i] >= 16) {
			return false;
		}
	}
	return true;
}

bool valid_enemies(const StageEnemies &enemies) {
	if ((enemies.template_count > 48) || (enemies.wave_count > 320)) {
		return false;
	}
	for (uint32_t i = 0; i < enemies.wave_count; i++) {
		for (const uint8_t kind : enemies.waves[i].templates) {
			if ((kind != EnemyWave::NONE) && (kind >= enemies.template_count)) {
				return false;
			}
		}
	}
	return true;
}

bool valid_lines(const void *data, size_t total, size_t line_size) {
	for (size_t end = line_size; end <= total; end += line_size) {
		if (reinterpret_cast<const char *>(data)[end - 1] != 0) {
			return false;
		}
	}
	return true;
}

bool valid_text(const StageText &text) {
	// All lines are equally long, and each must end within its own 40 bytes.
	return valid_lines(&text, sizeof(text), sizeof(text.title));
}

}

data_file::Status data_file::load(const char *path) {
	unload();
	FILE *file = std::fopen(path, "rb");
	if (!file) {
		return Status::MISSING;
	}
	std::snprintf(file_path, sizeof(file_path), "%s", path);
	std::fseek(file, 0, SEEK_END);
	const long size = std::ftell(file);
	std::fseek(file, 0, SEEK_SET);
	bool complete = ((size > 0) && read_table(file, size));
	if (complete) {
		data = static_cast<uint8_t *>(memalign(ALIGNMENT, data_size));
		std::fseek(file, 0, SEEK_SET);
		complete = (data && (std::fread(data, 1, data_size, file) == data_size));
	}
	std::fclose(file);
	if (complete && songs_capacity) {
		// Taken at once, before the memory is split up into small pieces.
		songs = static_cast<uint8_t *>(memalign(ALIGNMENT, songs_capacity));
		complete = (songs != nullptr);
	}
	if (!complete) {
		unload();
		return Status::DAMAGED;
	}
#ifdef __psp__
	// The graphics chip reads memory directly, behind the CPU's cache.
	sceKernelDcacheWritebackRange(data, data_size);
#endif
	return Status::OK;
}

bool data_file::load_songs(int stage) {
	if (!data) {
		return false;
	}
	const Range wanted = songs_of(entries(), header().count, stage);
	if (wanted.empty()) {
		return false;
	}
	if ((wanted.start == songs_loaded.start) && (wanted.end == songs_loaded.end)) {
		return true;
	}
	songs_loaded = {};
	FILE *file = std::fopen(file_path, "rb");
	if (!file) {
		return false;
	}
	const bool complete = (
		(std::fseek(file, wanted.start, SEEK_SET) == 0) &&
		(std::fread(songs, 1, wanted.size(), file) == wanted.size())
	);
	std::fclose(file);
	if (complete) {
		songs_loaded = wanted;
	}
	return complete;
}

const data_file::Picture *data_file::picture(const char *name) {
	return find_exact<Picture>(name);
}

const data_file::Sheet *data_file::sheet(const char *name) {
	const Entry *e = find(name);
	if (!e || (e->size < sizeof(Sheet))) {
		return nullptr;
	}
	const auto *sheet = reinterpret_cast<const Sheet *>(bytes(*e));
	if (
		!sheet->cell_w || !sheet->cell_h || !sheet->count ||
		(sheet->columns != (SHEET_W / sheet->cell_w))
	) {
		return nullptr;
	}
	const uint32_t rows = (
		(sheet->count + sheet->columns - 1) / sheet->columns
	);
	const uint32_t bytes = (rows * sheet->cell_h * (SHEET_W / 2));
	return ((e->size == (sizeof(Sheet) + bytes)) ? sheet : nullptr);
}

const data_file::BombPicture *data_file::bomb_picture(const char *name) {
	const Entry *e = find(name);
	if (!e || (e->size < sizeof(BombPicture))) {
		return nullptr;
	}
	const auto *bp = reinterpret_cast<const BombPicture *>(bytes(*e));
	if (
		((bp->tex_w != 256) && (bp->tex_w != 512)) || (bp->tex_h % 8) ||
		!bp->width || !bp->height || (bp->width > bp->tex_w) || (bp->height > bp->tex_h)
	) {
		return nullptr;
	}
	const uint32_t size = (sizeof(BombPicture) + ((bp->tex_w / 2) * bp->tex_h));
	return ((e->size == size) ? bp : nullptr);
}

const uint32_t *data_file::palette(const char *name) {
	const Entry *e = find(name);
	return ((e && (e->size == (16 * sizeof(uint32_t))))
		? reinterpret_cast<const uint32_t *>(bytes(*e))
		: nullptr
	);
}

const EndingText *data_file::ending_text() {
	const EndingText *text = find_exact<EndingText>("end.text");
	return ((text && valid_lines(text, sizeof(*text), EndingText::LINE_SIZE))
		? text
		: nullptr
	);
}

const clip::Clip *data_file::clip(const char *name) {
	const Entry *e = find(name);
	if (!e || (e->size < sizeof(clip::Clip))) {
		return nullptr;
	}
	const auto *found = reinterpret_cast<const clip::Clip *>(bytes(*e));
	return ((found && clip::valid(*found, e->size)) ? found : nullptr);
}

bool data_file::stage(int number, StageData &stage) {
	char name[16];
	const auto part = [&](const char *part) {
		std::snprintf(name, sizeof(name), "stage%d.%s", number, part);
		return name;
	};
	stage.number = number;
	stage.map = find_exact<StageMap>(part("map"));
	stage.enemies = find_exact<StageEnemies>(part("enemies"));
	stage.text = find_exact<StageText>(part("text"));
	return (
		stage.map && stage.enemies && stage.text &&
		valid_map(*stage.map) && valid_enemies(*stage.enemies) &&
		valid_text(*stage.text)
	);
}
