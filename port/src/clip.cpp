#include "clip.hpp"

namespace clip {

static const int16_t STEPS[STEP_COUNT] = {
	7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
	50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230,
	253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
	1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327,
	3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442,
	11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
	32767
};
static const int8_t INDEX_CHANGES[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };

bool valid(const Clip &clip, uint32_t size) {
	if (
		(size < sizeof(Clip)) || (clip.rate != RATE) ||
		(clip.samples > (1u << 28)) ||
		((clip.channels != 1) && (clip.channels != 2)) ||
		(size != (sizeof(Clip) + (clip.block_count() * sizeof(Block)))) ||
		(clip.loop_start < -1) ||
		((clip.loop_start >= 0) && (uint32_t(clip.loop_start) >= clip.samples))
	) {
		return false;
	}
	for (uint32_t i = 0; i < clip.block_count(); i++) {
		if (clip.blocks()[i].step_index >= STEP_COUNT) {
			return false;
		}
	}
	return true;
}

void decode(const Block &block, int16_t (&samples)[BLOCK_SAMPLES]) {
	int value = block.value;
	int index = block.step_index;
	for (uint32_t i = 0; i < BLOCK_SAMPLES; i++) {
		const int code = ((block.codes[i / 2] >> ((i & 1) * 4)) & 15);
		const int step = STEPS[index];
		int change = (step >> 3);
		change += ((code & 1) ? (step >> 2) : 0);
		change += ((code & 2) ? (step >> 1) : 0);
		change += ((code & 4) ? step : 0);
		value += ((code & 8) ? -change : change);
		value = ((value > 32767) ? 32767 : (value < -32768) ? -32768 : value);
		index += INDEX_CHANGES[code & 7];
		index = ((index < 0) ? 0 : (index >= STEP_COUNT) ? (STEP_COUNT - 1) : index);
		samples[i] = value;
	}
}

}
