// Checks decoding, looping and mixing of sound.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>

#include "../src/data_file.hpp"
#include "../src/mixer.hpp"

static int failures = 0;

static void check(bool ok, const char *what) {
	if (!ok) {
		std::printf("FAILED: %s\n", what);
		failures++;
	}
}

// Every sample of block n is about 1000 * (n + 1).
static std::vector<uint32_t> steps_clip(uint32_t samples, int32_t loop_start) {
	const uint32_t blocks = ((samples + 1023) / 1024);
	std::vector<uint32_t> memory(3 + (blocks * 129));
	auto *header = reinterpret_cast<clip::Clip *>(memory.data());
	*header = { clip::RATE, samples, loop_start };
	auto *block = const_cast<clip::Block *>(header->blocks());
	for (uint32_t i = 0; i < blocks; i++) {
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
	reinterpret_cast<uint8_t *>(bad.data())[14] = 89;
	check(
		!clip::valid(*reinterpret_cast<const clip::Clip *>(bad.data()), size),
		"wrong step index"
	);

	const auto near = [](int value, int expected) {
		return (std::abs(value - (expected * 190 / 256)) <= 4);
	};
	auto mixer = std::make_unique<Mixer>();
	std::vector<int16_t> out(6000);
	mixer->render(out.data(), 100);
	check((out[0] == 0) && (out[99] == 0), "silent at first");
	mixer->song(&song);
	mixer->render(out.data(), 6000);
	check(near(out[0], 1000) && near(out[1023], 1000), "first block");
	check(near(out[1024], 2000) && near(out[2499], 3000), "later blocks");
	check(near(out[2500], 2000) && near(out[3047], 2000), "loops back");
	check(near(out[3048], 3000) && near(out[3500], 2000), "loops again");
	mixer->song(&song);
	mixer->effect(&effect);
	mixer->render(out.data(), 2000);
	check(near(out[0], 2000) && near(out[1030], 4000), "both are heard");
	check(near(out[1100], 2000), "effect ends");
	mixer->song(nullptr);
	mixer->render(out.data(), 10);
	check(out[0] == 0, "song stops");

	// The real songs, if there are any: written out for listening.
	if (argc > 1) {
		check(data_file::load(argv[1]) == data_file::Status::OK, "data file");
		for (const char *name : { "song.title", "song.stage0", "song.boss1" }) {
			const clip::Clip *real = data_file::clip(name);
			check(real && (real->loop_start > 0), name);
		}
		for (int i = 0; i < 19; i++) {
			char name[24];
			std::snprintf(name, sizeof(name), "effect%d", i);
			check(data_file::clip(name) != nullptr, name);
		}
	}
	std::printf("mixer: %s\n", failures ? "FAILED" : "ok");
	return (failures != 0);
}
