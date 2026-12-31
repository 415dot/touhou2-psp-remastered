#pragma once

#include <cstdint>

// A song or sound effect as IMA ADPCM, 4 bits per sample.
namespace clip {

constexpr uint32_t RATE = 44100;
constexpr uint32_t BLOCK_SAMPLES = 1024;

// Each block can be decoded alone.
struct Block {
	int16_t value; // before the first sample
	uint8_t step_index;
	uint8_t padding;
	uint8_t codes[BLOCK_SAMPLES / 2]; // the low half comes first
};
static_assert(sizeof(Block) == 516);

struct Clip {
	uint32_t rate;
	uint32_t samples;
	int32_t loop_start; // the sample that follows the last, or -1

	const Block *blocks() const {
		return reinterpret_cast<const Block *>(this + 1);
	}
	uint32_t block_count() const {
		return ((samples + BLOCK_SAMPLES - 1) / BLOCK_SAMPLES);
	}
};
static_assert(sizeof(Clip) == 12);

constexpr int STEP_COUNT = 89;

bool valid(const Clip &clip, uint32_t size);

void decode(const Block &block, int16_t (&samples)[BLOCK_SAMPLES]);

}
