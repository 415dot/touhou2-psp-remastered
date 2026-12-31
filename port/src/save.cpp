#include "save.hpp"

#include <cstdio>
#include <cstring>

namespace {

constexpr uint32_t VERSION = 2;
constexpr uint32_t VERSION_V1 = 1;

struct FileV1 {
	char magic[8];
	uint32_t version;
	uint32_t checksum;
	struct {
		save::Settings settings;
		save::Score scores[4][save::SCORES];
	} data;
};

struct File {
	char magic[8];
	uint32_t version;
	uint32_t checksum;
	save::Data data;
};
static_assert(sizeof(save::Score) == 12);
static_assert(sizeof(FileV1) == (16 + 8 + (4 * 5 * 12)));
static_assert(sizeof(File) == (16 + 8 + (5 * 5 * 12)));

template <class T> uint32_t checksum_of(const T &data) {
	const auto *bytes = reinterpret_cast<const uint8_t *>(&data);
	uint32_t sum = 2166136261u;
	for (size_t i = 0; i < sizeof(data); i++) {
		sum = ((sum ^ bytes[i]) * 16777619u);
	}
	return sum;
}

bool valid_settings(const save::Settings &s) {
	return (
		(s.music_volume <= save::VOLUME_MAX) && (s.sound_volume <= save::VOLUME_MAX) &&
		(s.effects <= save::EffectLevel::REDUCED) && (s.shake <= 1) &&
		(s.speed_shown <= 1) && (s.rank < 4) && (s.shottype < 3)
	);
}

bool read(save::Data &data, const char *path) {
	FILE *file = std::fopen(path, "rb");
	if (!file) {
		return false;
	}
	std::fseek(file, 0, SEEK_END);
	const long size = std::ftell(file);
	std::fseek(file, 0, SEEK_SET);
	if (size == long(sizeof(File))) {
		File content;
		const bool complete = (std::fread(&content, 1, sizeof(content), file) == sizeof(content));
		std::fclose(file);
		if (
			!complete || std::memcmp(content.magic, "TH02SAVE", 8) ||
			(content.version != VERSION) ||
			(content.checksum != checksum_of(content.data)) ||
			!valid_settings(content.data.settings)
		) {
			return false;
		}
		data = content.data;
		return true;
	}
	if (size == long(sizeof(FileV1))) {
		FileV1 content;
		const bool complete = (std::fread(&content, 1, sizeof(content), file) == sizeof(content));
		std::fclose(file);
		if (
			!complete || std::memcmp(content.magic, "TH02SAVE", 8) ||
			(content.version != VERSION_V1) ||
			(content.checksum != checksum_of(content.data)) ||
			!valid_settings(content.data.settings)
		) {
			return false;
		}
		data = {};
		data.settings = content.data.settings;
		for (int r = 0; r < 4; r++) {
			std::memcpy(data.scores[r], content.data.scores[r], sizeof(data.scores[r]));
		}
		return true;
	}
	std::fclose(file);
	return false;
}

// Where a new file is written before it takes the old one's place.
bool new_path(char (&buffer)[256], const char *path) {
	const int length = std::snprintf(buffer, sizeof(buffer), "%s.NEW", path);
	return ((length > 0) && (length < int(sizeof(buffer))));
}

}

bool save::load(Data &data, const char *path) {
	char unfinished[256];
	// Power may have been lost between removing the old file and renaming.
	return (
		read(data, path) || (new_path(unfinished, path) && read(data, unfinished))
	);
}

bool save::store(const Data &data, const char *path) {
	char unfinished[256];
	if (!new_path(unfinished, path)) {
		return false;
	}
	File content;
	std::memcpy(content.magic, "TH02SAVE", 8);
	content.version = VERSION;
	content.data = data;
	content.checksum = checksum_of(content.data);
	FILE *file = std::fopen(unfinished, "wb");
	if (!file) {
		return false;
	}
	const bool written = (std::fwrite(&content, 1, sizeof(content), file) == sizeof(content));
	if ((std::fclose(file) != 0) || !written) {
		return false;
	}
	std::remove(path);
	return (std::rename(unfinished, path) == 0);
}

int save::add(Data &data, int rank, const Score &score) {
	if (score.score <= 0) {
		return -1;
	}
	Score (&list)[SCORES] = data.scores[rank];
	int place = 0;
	while ((place < SCORES) && (list[place].score >= score.score)) {
		place++;
	}
	if (place == SCORES) {
		return -1;
	}
	for (int i = (SCORES - 1); i > place; i--) {
		list[i] = list[i - 1];
	}
	list[place] = score;
	return place;
}
