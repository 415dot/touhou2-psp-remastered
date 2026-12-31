#include "gu_text.hpp"

#include <cstdarg>
#include <cstdint>
#include <cstdio>

#include <pspgu.h>
#include <pspkernel.h>

extern "C" uint8_t msx[]; // 8x8 font in libpspdebug, one byte per glyph row

namespace {

constexpr int GLYPH = 8;
constexpr int GLYPHS_PER_ROW = 16;
constexpr int GLYPH_COUNT = 128;
constexpr int TEXTURE_W = (GLYPHS_PER_ROW * GLYPH);
constexpr int TEXTURE_H = ((GLYPH_COUNT / GLYPHS_PER_ROW) * GLYPH);
constexpr int MAX_LENGTH = 60;

struct TextVertex {
	short u, v;
	unsigned int color;
	short x, y, z;
	short padding;
};

uint8_t __attribute__((aligned(64))) texture[(TEXTURE_W / 2) * TEXTURE_H];
unsigned int __attribute__((aligned(64))) palette[16];

}

void gu_text::init() {
	for (int glyph = 0; glyph < GLYPH_COUNT; glyph++) {
		const int left = ((glyph % GLYPHS_PER_ROW) * GLYPH);
		const int top = ((glyph / GLYPHS_PER_ROW) * GLYPH);
		for (int y = 0; y < GLYPH; y++) {
			const uint8_t bits = msx[(glyph * GLYPH) + y];
			for (int x = 0; x < GLYPH; x++) {
				if (bits & (0x80 >> x)) {
					const int px = (left + x);
					// The left pixel of each pair is the low nibble.
					texture[((top + y) * (TEXTURE_W / 2)) + (px / 2)] |=
						((px & 1) ? 0x10 : 0x01);
				}
			}
		}
	}
	palette[1] = 0xFFFFFFFF;
	sceKernelDcacheWritebackRange(texture, sizeof(texture));
	sceKernelDcacheWritebackRange(palette, sizeof(palette));
}

void gu_text::print(
	int column, int row, unsigned int color, const char *format, ...
) {
	char text[MAX_LENGTH + 1];
	va_list args;
	va_start(args, format);
	std::vsnprintf(text, sizeof(text), format, args);
	va_end(args);

	int length = 0;
	while (text[length]) {
		length++;
	}
	print_at((column * GLYPH), (row * GLYPH), GLYPH, color, text, length);
}

void gu_text::print_at(
	int left, int top, int advance, unsigned int color, const char *text,
	int length
) {
	if (length <= 0) {
		return;
	}
	auto *v = static_cast<TextVertex *>(
		sceGuGetMemory(length * 2 * sizeof(TextVertex))
	);
	for (int i = 0; i < length; i++) {
		const int glyph = (static_cast<uint8_t>(text[i]) % GLYPH_COUNT);
		const short u = ((glyph % GLYPHS_PER_ROW) * GLYPH);
		const short t = ((glyph / GLYPHS_PER_ROW) * GLYPH);
		const short x = (left + (i * advance));
		const short y = top;
		v[(i * 2) + 0] = { u, t, color, x, y, 0, 0 };
		v[(i * 2) + 1] = {
			short(u + GLYPH), short(t + GLYPH), color,
			short(x + GLYPH), short(y + GLYPH), 0, 0
		};
	}

	sceGuEnable(GU_TEXTURE_2D);
	sceGuEnable(GU_ALPHA_TEST);
	sceGuAlphaFunc(GU_GREATER, 0, 0xFF);
	sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
	sceGuClutLoad(2, palette);
	sceGuTexMode(GU_PSM_T4, 0, 0, 0);
	sceGuTexImage(0, TEXTURE_W, TEXTURE_H, TEXTURE_W, texture);
	sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
	sceGuTexFilter(GU_NEAREST, GU_NEAREST);
	sceGuDrawArray(
		GU_SPRITES,
		(GU_TEXTURE_16BIT | GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D),
		(length * 2), nullptr, v
	);
	sceGuDisable(GU_ALPHA_TEST);
	sceGuDisable(GU_TEXTURE_2D);
}
