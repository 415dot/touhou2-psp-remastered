#include "data_file.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <malloc.h>

#ifdef __psp__
#include <pspkernel.h>
#endif

namespace {

constexpr uint32_t VERSION = 4;
constexpr uint32_t ALIGNMENT = 64;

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

uint8_t *data = nullptr;
uint32_t data_size = 0;

const Header &header() {
	return *reinterpret_cast<const Header *>(data);
}

const Entry *entries() {
	return reinterpret_cast<const Entry *>(data + sizeof(Header));
}

bool valid() {
	if (
		(data_size < sizeof(Header)) ||
		std::memcmp(header().magic, "TH02PACK", 8) ||
		(header().version != VERSION) ||
		(header().count > ((data_size - sizeof(Header)) / sizeof(Entry)))
	) {
		return false;
	}
	for (uint32_t i = 0; i < header().count; i++) {
		const Entry &e = entries()[i];
		if (
			(e.offset % ALIGNMENT) ||
			(e.offset > data_size) ||
			(e.size > (data_size - e.offset))
		) {
			return false;
		}
	}
	return true;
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
		? reinterpret_cast<const T *>(data + e->offset)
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
	if ((enemies.template_count > 32) || (enemies.wave_count > 256)) {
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

bool valid_text(const StageText &text) {
	// All lines are equally long, and each must end within its own 40 bytes.
	constexpr int LINE_SIZE = sizeof(text.title);
	for (size_t end = LINE_SIZE; end <= sizeof(text); end += LINE_SIZE) {
		if (reinterpret_cast<const char *>(&text)[end - 1] != 0) {
			return false;
		}
	}
	return true;
}

}

data_file::Status data_file::load(const char *path) {
	std::free(data);
	data = nullptr;
	data_size = 0;

	FILE *file = std::fopen(path, "rb");
	if (!file) {
		return Status::MISSING;
	}
	std::fseek(file, 0, SEEK_END);
	const long size = std::ftell(file);
	std::fseek(file, 0, SEEK_SET);
	if (size > 0) {
		data = static_cast<uint8_t *>(memalign(ALIGNMENT, size));
	}
	const bool complete = (
		data && (std::fread(data, 1, size, file) == static_cast<size_t>(size))
	);
	std::fclose(file);
	if (complete) {
		data_size = size;
	}
	if (!complete || !valid()) {
		std::free(data);
		data = nullptr;
		data_size = 0;
		return Status::DAMAGED;
	}
#ifdef __psp__
	// The graphics chip reads memory directly, behind the CPU's cache.
	sceKernelDcacheWritebackRange(data, data_size);
#endif
	return Status::OK;
}

const data_file::Picture *data_file::picture(const char *name) {
	return find_exact<Picture>(name);
}

const data_file::Sheet *data_file::sheet(const char *name) {
	const Entry *e = find(name);
	if (!e || (e->size < sizeof(Sheet))) {
		return nullptr;
	}
	const auto *sheet = reinterpret_cast<const Sheet *>(data + e->offset);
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

const clip::Clip *data_file::clip(const char *name) {
	const Entry *e = find(name);
	if (!e || (e->size < sizeof(clip::Clip))) {
		return nullptr;
	}
	const auto *found = reinterpret_cast<const clip::Clip *>(data + e->offset);
	return (clip::valid(*found, e->size) ? found : nullptr);
}

bool data_file::stage(StageData &stage) {
	stage.map = find_exact<StageMap>("stage0.map");
	stage.enemies = find_exact<StageEnemies>("stage0.enemies");
	stage.text = find_exact<StageText>("stage0.text");
	stage.bomb_blocks = find_exact<BombBlocks>("bomb.blocks");
	return (
		stage.map && stage.enemies && stage.text && stage.bomb_blocks &&
		valid_map(*stage.map) && valid_enemies(*stage.enemies) &&
		valid_text(*stage.text)
	);
}
