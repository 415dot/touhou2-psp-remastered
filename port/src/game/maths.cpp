#include "maths.hpp"

namespace {

// sin(n / 256 of a turn) * 256, for the first quarter turn.
constexpr int16_t QUARTER_SINE[65] = {
	0, 6, 13, 19, 25, 31, 38, 44, 50, 56, 62, 68, 74, 80, 86, 92,
	98, 104, 109, 115, 121, 126, 132, 137, 142, 147, 152, 157, 162, 167, 172, 177,
	181, 185, 190, 194, 198, 202, 206, 209, 213, 216, 220, 223, 226, 229, 231, 234,
	237, 239, 241, 243, 245, 247, 248, 250, 251, 252, 253, 254, 255, 255, 256, 256,
	256,
};

// How often each result from 0 to 32 appears in a table of
// atan(n / 256) for n = 0 to 255.
constexpr uint8_t ARCTANGENT_RUNS[33] = {
	4, 6, 6, 7, 6, 6, 7, 6, 7, 6, 7, 7, 7, 7, 7, 7, 7,
	8, 7, 8, 8, 9, 8, 9, 9, 10, 9, 10, 11, 11, 11, 12, 6,
};

struct ArctangentTable {
	uint8_t value[256] = {};

	constexpr ArctangentTable() {
		int i = 0;
		for (int angle = 0; angle < 33; angle++) {
			for (int run = 0; run < ARCTANGENT_RUNS[angle]; run++) {
				value[i++] = angle;
			}
		}
	}
};
constexpr ArctangentTable ARCTANGENT;

int absolute(int v) {
	return ((v < 0) ? -v : v);
}

}

int sin256(uint8_t angle) {
	const int step = (angle & 0x3F);
	const int value = QUARTER_SINE[(angle & 0x40) ? (64 - step) : step];
	return ((angle & 0x80) ? -value : value);
}

Vector polar(uint8_t angle, int length) {
	return { ((length * cos256(angle)) >> 8), ((length * sin256(angle)) >> 8) };
}

uint8_t angle_towards(int from_x, int from_y, int to_x, int to_y) {
	const int x = (to_x - from_x);
	const int y = (to_y - from_y);
	const int w = absolute(x);
	const int h = absolute(y);
	int angle;
	if (!w && !h) {
		return 0;
	} else if (w == h) {
		angle = 32;
	} else if (w > h) {
		angle = ARCTANGENT.value[(h << 8) / w];
	} else {
		angle = (64 - ARCTANGENT.value[(w << 8) / h]);
	}
	if (x < 0) {
		angle = (128 - angle);
	}
	return ((y < 0) ? -angle : angle);
}

int Random::next15() {
	seed = ((seed * 0x015A4E35u) + 1);
	return ((seed >> 16) & 0x7FFF);
}

void Random::fill_ring() {
	for (auto &value : ring) {
		value = next15();
	}
}

uint8_t Random::next8() {
	return ring[position++];
}

uint16_t Random::next16() {
	const uint8_t low = position++;
	// Past the end of the ring, the original reads the position itself, which
	// has just wrapped around to 0.
	return (ring[low] | ((low == 255) ? 0 : (ring[low + 1] << 8)));
}
