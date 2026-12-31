// Checks decoding, looping and mixing of sound.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>

#include "../src/data_file.hpp"
#include "../src/game/world.hpp"
#include "../src/mixer.hpp"

static int failures = 0;

static void check(bool ok, const char *what) {
	if (!ok) {
		std::printf("FAILED: %s\n", what);
		failures++;
	}
}

// Every sample of block n is about 1000 * (n + 1).
static std::vector<uint32_t> steps_clip(
	uint32_t samples, int32_t loop_start, uint32_t channels = 1
) {
	const uint32_t blocks = ((samples + 1023) / 1024);
	std::vector<uint32_t> memory(4 + (blocks * channels * 129));
	auto *header = reinterpret_cast<clip::Clip *>(memory.data());
	*header = { clip::RATE, samples, loop_start, channels };
	auto *block = const_cast<clip::Block *>(header->blocks());
	for (uint32_t i = 0; i < (blocks * channels); i++) {
		block[i].value = (1000 * (i + 1));
		std::memset(block[i].codes, 0x80, sizeof(block[i].codes)); // +0, -0
	}
	return memory;
}

int main(int argc, char **argv) {
	const auto looping = steps_clip(2500, 1500);
	const auto once = steps_clip(1100, -1);
	const auto &song = *reinterpret_cast<const clip::Clip *>(looping.data());
	const auto &effect = *reinterpret_cast<const clip::Clip *>(once.data());
	const uint32_t size = (looping.size() * 4);
	check(clip::valid(song, size), "good clip");
	check(!clip::valid(song, size - 4), "clip cut short");
	auto bad = looping;
	reinterpret_cast<clip::Clip *>(bad.data())->loop_start = 2500;
	check(
		!clip::valid(*reinterpret_cast<const clip::Clip *>(bad.data()), size),
		"loop outside the clip"
	);
	bad = looping;
	reinterpret_cast<uint8_t *>(bad.data())[18] = 89;
	check(
		!clip::valid(*reinterpret_cast<const clip::Clip *>(bad.data()), size),
		"wrong step index"
	);

	const auto near = [](int value, int expected) {
		return (std::abs(value - (expected * 190 / 256)) <= 4);
	};
	auto mixer = std::make_unique<Mixer>();
	std::vector<int16_t> out(6000);
	std::vector<int16_t> pairs(12000);
	const auto render = [&](int count) {
		mixer->render(pairs.data(), count);
		for (int i = 0; i < count; i++) {
			out[i] = pairs[i * 2];
		}
	};
	render(100);
	check((out[0] == 0) && (out[99] == 0), "silent at first");
	mixer->song(&song);
	render(6000);
	check(near(out[0], 1000) && near(out[1023], 1000), "first block");
	check(near(out[1024], 2000) && near(out[2499], 3000), "later blocks");
	check(near(out[2500], 2000) && near(out[3047], 2000), "loops back");
	check(near(out[3048], 3000) && near(out[3500], 2000), "loops again");
	mixer->song(&song);
	mixer->effect(&effect);
	render(2000);
	check(near(out[0], 2000) && near(out[1030], 4000), "both are heard");
	check(near(out[1100], 2000), "effect ends");
	const auto wide = steps_clip(2000, -1, 2);
	const auto &stereo = *reinterpret_cast<const clip::Clip *>(wide.data());
	check(clip::valid(stereo, (wide.size() * 4)), "good stereo clip");
	mixer->song(&stereo);
	render(2100);
	check(near(pairs[0], 1000) && near(pairs[1], 2000), "left and right");
	check(near(pairs[2 * 1024], 3000) && near(pairs[2049], 4000), "next blocks");
	check((pairs[4100] == 0) && (pairs[4101] == 0), "stereo ends");
	mixer->volumes(5, 10);
	mixer->song(&song);
	render(10);
	check(near(out[0], 500), "half the volume");
	mixer->volumes(10, 10);
	mixer->song(nullptr);
	render(10);
	check(out[0] == 0, "song stops");

	mixer->song(&song);
	render(700);
	check(mixer->song_changed(), "song was taken");
	mixer->pause(true);
	render(6000);
	check((out[300] == 0) && (out[5999] == 0), "silent while paused");
	mixer->pause(false);
	render(2000);
	// 700 before the pause, 255 while the sound faded away.
	check(near(out[60], 238) && near(out[70], 555), "goes on where it stopped");
	mixer->pause(true);
	mixer->song(&song);
	check(!mixer->song_changed(), "song is not taken yet");
	render(300);
	mixer->pause(false);
	render(600);
	check(near(out[500], 1000), "a new song starts after a pause");

	// The real songs, if there are any: written out for listening.
	if (argc > 1) {
		check(data_file::load(argv[1]) == data_file::Status::OK, "data file");
		const auto check_song = [](const char *name) {
			const clip::Clip *real = data_file::clip(name);
			check(real && (real->loop_start > 0) && (real->channels == 2), name);
		};
		check_song("song.title");
		for (int stage = 0; stage < STAGES; stage++) {
			check(data_file::load_songs(stage), "songs of a stage");
			char name[24];
			for (const char *part : { "stage", "boss" }) {
				std::snprintf(name, sizeof(name), "song%d.%s", stage, part);
				check_song(name);
			}
		}
		check(!data_file::clip("song0.stage"), "only one stage's songs in memory");
		for (int i = 0; i < 19; i++) {
			char name[24];
			std::snprintf(name, sizeof(name), "effect%d", i);
			check(data_file::clip(name) != nullptr, name);
		}
	}
	std::printf("mixer: %s\n", failures ? "FAILED" : "ok");
	return (failures != 0);
}
