#pragma once

#include <cstdint>

// The 16 colours everything in a stage is drawn with. The original flashes and
// fades the screen by changing them.
struct Palette {
	static constexpr int TONE_NORMAL = 100; // 0 is black, 200 is white

	struct Color { uint8_t r, g, b; };

	Color colors[16];
	int tone = TONE_NORMAL;

	// As the PC-98 shows it: 4 bits per channel. Returned as 0xAABBGGRR.
	uint32_t shown(int index) const {
		const Color &c = colors[index];
		return (
			0xFF000000 | (shown_channel(c.b) << 16) |
			(shown_channel(c.g) << 8) | shown_channel(c.r)
		);
	}

private:
	uint32_t shown_channel(uint8_t value) const {
		const int level = (value >> 4);
		const int t = ((tone < 0) ? 0 : ((tone > 200) ? 200 : tone));
		const int result = ((t <= TONE_NORMAL)
			? ((level * t) / 100)
			: (15 - (((15 - level) * (200 - t)) / 100))
		);
		return (result * 17);
	}
};
