// Checks that high scores and settings survive, also after an interruption.
#include <cstdio>
#include <cstring>

#include "../src/save.hpp"

static int failures = 0;

static void check(bool ok, const char *what) {
	if (!ok) {
		std::printf("FAILED: %s\n", what);
		failures++;
	}
}

static save::Score score(int32_t value) {
	save::Score result = {};
	result.score = value;
	return result;
}

int main() {
	const char *path = "build/save_test.sav";
	const char *unfinished = "build/save_test.sav.NEW";
	std::remove(path);
	std::remove(unfinished);

	save::Data data;
	check(!save::load(data, path), "no file yet");
	check(save::add(data, 1, score(0)) == -1, "nothing scored");
	check(save::add(data, 1, score(500)) == 0, "first score");
	check(save::add(data, 1, score(900)) == 0, "better score");
	check(save::add(data, 1, score(700)) == 1, "score in between");
	check(save::add(data, 1, score(700)) == 2, "the older one stays in front");
	check(save::add(data, 1, score(100)) == 4, "last place");
	check(save::add(data, 1, score(50)) == -1, "too low");
	check(save::add(data, 1, score(1000)) == 0, "best score");
	check(data.scores[1][4].score == 500, "the last one falls out");
	check(data.scores[0][0].score == 0, "other difficulties are separate");
	check(save::RANKS == 5, "five score tables including Extra");
	check(save::add(data, 4, score(1234)) == 0, "extra score added");
	check(data.scores[4][0].score == 1234, "extra score stored");
	check(!save::extra_unlocked(data.settings), "extra locked by default");
	data.settings.cleared_shots = 0x03;
	check(!save::extra_unlocked(data.settings), "extra needs all 3 shot types");
	data.settings.cleared_shots = 0x07;
	check(save::extra_unlocked(data.settings), "extra unlocked with all 3");

	data.settings.music_volume = 3;
	check(save::store(data, path), "stored");
	save::Data loaded;
	check(save::load(loaded, path), "loaded");
	check(!std::memcmp(&loaded, &data, sizeof(data)), "same as before");
	check(loaded.settings.cleared_shots == 0x07, "cleared shots survived");
	data.settings.music_volume = 7;
	check(save::store(data, path), "stored again");
	check(save::load(loaded, path), "loaded again");
	check(loaded.settings.music_volume == 7, "new value");

	// Backward compatibility: load a version 1 save file (4 ranks) into v2.
	{
		struct {
			save::Settings settings;
			save::Score scores[4][save::SCORES];
		} v1 = {};
		v1.settings.music_volume = 5;
		v1.settings.shottype = 2;
		v1.scores[1][0] = score(4321);
		uint32_t sum = 2166136261u;
		const auto *b = reinterpret_cast<const uint8_t *>(&v1);
		for (size_t i = 0; i < sizeof(v1); i++) {
			sum = ((sum ^ b[i]) * 16777619u);
		}
		const uint32_t version = 1;
		FILE *f = std::fopen(path, "wb");
		std::fwrite("TH02SAVE", 1, 8, f);
		std::fwrite(&version, 4, 1, f);
		std::fwrite(&sum, 4, 1, f);
		std::fwrite(&v1, sizeof(v1), 1, f);
		std::fclose(f);
		save::Data migrated;
		check(save::load(migrated, path), "v1 file migrated");
		check(migrated.settings.music_volume == 5, "v1 music volume kept");
		check(migrated.settings.shottype == 2, "v1 shottype kept");
		check(migrated.scores[1][0].score == 4321, "v1 score kept");
		check(migrated.scores[4][0].score == 0, "v1 extra scores start empty");
		check(save::store(data, path), "restore v2 file");
	}

	// Power lost between removing the old file and renaming the new one.
	std::rename(path, unfinished);
	loaded = {};
	check(save::load(loaded, path), "found the finished new file");
	check(loaded.scores[1][0].score == 1000, "with its scores");
	std::rename(unfinished, path);

	FILE *file = std::fopen(path, "r+b");
	std::fseek(file, 40, SEEK_SET);
	std::fputc(0x55, file);
	std::fclose(file);
	loaded = {};
	check(!save::load(loaded, path), "damaged file");
	check(loaded.settings.music_volume == 10, "defaults after damage");

	std::remove(path);
	std::printf("save: %s\n", failures ? "FAILED" : "ok");
	return (failures != 0);
}
