#pragma once

#include <cstdint>

// The original stores speeds and many positions in 16ths of a pixel, and
// angles as 256 steps per turn, clockwise from the right.
constexpr int SUBPIXELS = 16;

constexpr int to_pixel(int subpixels) { return (subpixels >> 4); }
constexpr int to_subpixels(int pixels) { return (pixels * SUBPIXELS); }

struct Vector { int x, y; };

int sin256(uint8_t angle);
inline int cos256(uint8_t angle) { return sin256(angle + 64); }

// A vector of the given length.
Vector polar(uint8_t angle, int length);

uint8_t angle_towards(int from_x, int from_y, int to_x, int to_y);

// The original's random numbers: a generator that fills a ring of 256 bytes,
// which the game then reads over and over.
class Random {
public:
	explicit Random(uint32_t seed) : seed(seed) {}

	int next15();
	void fill_ring();

	uint8_t next8();
	uint16_t next16();

private:
	uint32_t seed;
	uint8_t ring[256] = {};
	uint8_t position = 0;
};
