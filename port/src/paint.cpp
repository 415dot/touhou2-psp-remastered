#include "paint.hpp"

#include <cstdio>
#include <cstring>

#include <pspgu.h>

#include "assets.hpp"
#include "layout.hpp"

namespace {

struct ColorVertex {
	unsigned int color;
	short x, y, z;
	short padding;
};

struct TextureVertex {
	short u, v;
	unsigned int color;
	short x, y, z;
	short padding;
};
constexpr int TEXTURE_FORMAT = (
	GU_TEXTURE_16BIT | GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D
);

template <class T> T *vertices(int count) {
	return static_cast<T *>(sceGuGetMemory(count * sizeof(T)));
}

void blend_on() {
	sceGuEnable(GU_BLEND);
	sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
}

void blend_off() {
	sceGuDisable(GU_BLEND);
	sceGuDisable(GU_TEXTURE_2D);
}

const Glyph &glyph_of(const Font &font, char c) {
	const int i = (((c < ' ') || (c > '~')) ? ('?' - ' ') : (c - ' '));
	return font.glyphs[i];
}

int width_of(const Font &font, const char *text, int length) {
	int width = 0;
	for (int i = 0; (i < length) && text[i]; i++) {
		width += glyph_of(font, text[i]).advance;
	}
	return width;
}

struct Offset { int8_t x, y; };

// Draws the text once at every offset, in one go.
void letters(
	const Font &font, int x, int y, uint32_t color, const char *text, int length,
	const Offset *offsets, int copies, bool as_number
) {
	int count = 0;
	while ((count < length) && text[count]) {
		count++;
	}
	if (count == 0) {
		return;
	}
	auto *v = vertices<TextureVertex>(count * copies * 2);
	auto *at = v;
	for (int copy = 0; copy < copies; copy++) {
		int pen = (x + offsets[copy].x);
		const int top = (y + offsets[copy].y);
		for (int i = 0; i < count; i++) {
			const Glyph &g = glyph_of(font, text[i]);
			int left = (pen + g.left);
			if (as_number) {
				left += ((font.digit_advance - g.advance) / 2);
			}
			at[0] = { short(g.u), g.v, color, short(left), short(top + g.top), 0, 0 };
			at[1] = {
				short(g.u + g.w), short(g.v + g.h), color, short(left + g.w),
				short(top + g.top + g.h), 0, 0
			};
			at += 2;
			pen += (as_number ? font.digit_advance : g.advance);
		}
	}
	blend_on();
	sceGuEnable(GU_TEXTURE_2D);
	assets::use_fonts();
	sceGuDrawArray(
		GU_SPRITES, TEXTURE_FORMAT, (count * copies * 2), nullptr, v
	);
	blend_off();
}

int start(
	const Font &font, int x, const char *text, paint::Align align, int length
) {
	switch (align) {
	case paint::Align::CENTER: return (x - (width_of(font, text, length) / 2));
	case paint::Align::RIGHT: return (x - width_of(font, text, length));
	default: return x;
	}
}

constexpr Offset PLACE[] = { { 0, 0 } };

// Narrow strips suit the texture cache better than one wide rectangle.
void colors_256(const uint8_t *data, int stride, int x, int width) {
	constexpr int STRIP = 32;
	const int strips = ((width + STRIP - 1) / STRIP);
	auto *v = vertices<TextureVertex>(strips * 2);
	for (int i = 0; i < strips; i++) {
		const int left = (i * STRIP);
		const int right = (((left + STRIP) > width) ? width : (left + STRIP));
		v[(i * 2) + 0] = { short(left), 0, 0xFFFFFFFF, short(x + left), 0, 0, 0 };
		v[(i * 2) + 1] = {
			short(right), layout::SCREEN_H, 0xFFFFFFFF, short(x + right),
			layout::SCREEN_H, 0, 0
		};
	}
	sceGuEnable(GU_TEXTURE_2D);
	sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
	sceGuClutLoad((256 / 8), data);
	sceGuTexMode(GU_PSM_T8, 0, 0, GU_TRUE);
	sceGuTexImage(0, stride, 512, stride, (data + assets::PALETTE_BYTES));
	sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
	sceGuTexFilter(GU_NEAREST, GU_NEAREST);
	sceGuDrawArray(GU_SPRITES, TEXTURE_FORMAT, (strips * 2), nullptr, v);
	sceGuDisable(GU_TEXTURE_2D);
}

void colors_32bit(
	const uint8_t *data, int texture_w, int texture_h, int u, int t, int w, int h,
	int x, int y, uint32_t color
) {
	auto *v = vertices<TextureVertex>(2);
	v[0] = { short(u), short(t), color, short(x), short(y), 0, 0 };
	v[1] = {
		short(u + w), short(t + h), color, short(x + w), short(y + h), 0, 0
	};
	blend_on();
	sceGuEnable(GU_TEXTURE_2D);
	sceGuTexMode(GU_PSM_8888, 0, 0, GU_TRUE);
	sceGuTexImage(0, texture_w, texture_h, texture_w, data);
	sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
	sceGuTexFilter(GU_NEAREST, GU_NEAREST);
	sceGuDrawArray(GU_SPRITES, TEXTURE_FORMAT, 2, nullptr, v);
	blend_off();
}

}

void paint::rect(int x, int y, int w, int h, uint32_t color) {
	auto *v = vertices<ColorVertex>(2);
	v[0] = { color, short(x), short(y), 0, 0 };
	v[1] = { color, short(x + w), short(y + h), 0, 0 };
	blend_on();
	sceGuDrawArray(
		GU_SPRITES, (GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D), 2,
		nullptr, v
	);
	blend_off();
}

void paint::gradient(
	int x, int y, int w, int h, uint32_t top, uint32_t bottom
) {
	auto *v = vertices<ColorVertex>(4);
	v[0] = { top, short(x), short(y), 0, 0 };
	v[1] = { top, short(x + w), short(y), 0, 0 };
	v[2] = { bottom, short(x), short(y + h), 0, 0 };
	v[3] = { bottom, short(x + w), short(y + h), 0, 0 };
	blend_on();
	sceGuShadeModel(GU_SMOOTH);
	sceGuDrawArray(
		GU_TRIANGLE_STRIP, (GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D), 4,
		nullptr, v
	);
	blend_off();
}

void paint::frame(int x, int y, int w, int h) {
	constexpr uint32_t EDGE = 0xFF5CB2DE;
	gradient(x, y, w, h, 0xE6180A3C, 0xE610061C);
	rect(x, y, w, 1, EDGE);
	rect(x, (y + h - 1), w, 1, EDGE);
	rect(x, y, 1, h, EDGE);
	rect((x + w - 1), y, 1, h, EDGE);
	rect((x + 3), (y + 3), (w - 6), 1, 0x605CB2DE);
	rect((x + 3), (y + h - 4), (w - 6), 1, 0x605CB2DE);
}

int paint::width(const Font &font, const char *text) {
	return width_of(font, text, 1000);
}

void paint::text(
	const Font &font, int x, int y, uint32_t color, const char *text, Align align,
	int length
) {
	letters(
		font, start(font, x, text, align, length), y, color, text, length, PLACE, 1,
		false
	);
}

void paint::outlined(
	const Font &font, int x, int y, uint32_t color, const char *text, Align align,
	int length
) {
	static constexpr Offset AROUND[] = {
		{ -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 }, { 1, 1 }, { 1, 2 }
	};
	const int left = start(font, x, text, align, length);
	letters(
		font, left, y, 0xD0100418, text, length, AROUND,
		(sizeof(AROUND) / sizeof(AROUND[0])), false
	);
	letters(font, left, y, color, text, length, PLACE, 1, false);
}

void paint::number(
	const Font &font, int right, int y, uint32_t color, long value, int digits
) {
	char buffer[16];
	std::snprintf(buffer, sizeof(buffer), "%0*ld", digits, value);
	const int length = std::strlen(buffer);
	letters(
		font, (right - (length * font.digit_advance)), y, color, buffer, length,
		PLACE, 1, true
	);
}

void paint::icon(Icon icon, int x, int y) {
	colors_32bit(
		assets::ICONS, 128, 64, (int(icon) * 16), 0, 16, 16, x, y, 0xFFFFFFFF
	);
}

void paint::effect(
	EffectPicture picture, float x, float y, float size, uint32_t color, bool light
) {
	const assets::Rect &r = assets::EFFECT_RECTS[picture];
	const float half = (size / 2);
	auto *v = vertices<TextureVertex>(2);
	v[0] = { r.u, r.v, color, short(x - half), short(y - half), 0, 0 };
	v[1] = {
		short(r.u + r.w), short(r.v + r.h), color, short(x + half), short(y + half),
		0, 0
	};
	blend_on();
	if (light) {
		sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, 0xFFFFFF);
	}
	sceGuEnable(GU_TEXTURE_2D);
	assets::use_effects();
	sceGuDrawArray(GU_SPRITES, TEXTURE_FORMAT, 2, nullptr, v);
	blend_off();
}

void paint::panel(int x) {
	colors_256(assets::PANEL, 256, x, (layout::SCREEN_W - x));
}

void paint::menu_background(int width) {
	colors_256(assets::MENU, 512, 0, width);
}

void paint::logo(int x, int y, uint32_t color) {
	if (assets::LOGO) {
		colors_32bit(assets::LOGO, 256, 64, 0, 0, 256, 64, x, y, color);
	} else {
		outlined(FONT_LARGE, (x + 8), (y + 10), GOLD, "Touhou 2");
		outlined(FONT_SMALL, (x + 8), (y + 44), WHITE, "Story of Eastern Wonderland");
	}
}

void paint::picture(
	const data_file::Picture &picture, float x, float y, float scale
) {
	struct PictureVertex { float u, v; float x, y, z; };
	constexpr float SOURCE_H = 400;
	constexpr float HALF_W = 320;
	sceGuEnable(GU_TEXTURE_2D);
	sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
	sceGuClutLoad((16 / 8), picture.palette);
	sceGuTexMode(GU_PSM_T4, 0, 0, GU_TRUE);
	sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
	sceGuTexFilter(GU_LINEAR, GU_LINEAR);
	for (int i = 0; i < 2; i++) {
		const float u = (i ? (data_file::PIECE_W - HALF_W) : 0);
		const float left = (x + (i * HALF_W * scale));
		auto *v = vertices<PictureVertex>(2);
		v[0] = { u, 0, left, y, 0 };
		v[1] = {
			(u + HALF_W), SOURCE_H, (left + (HALF_W * scale)),
			(y + (SOURCE_H * scale)), 0
		};
		sceGuTexImage(0, 512, 512, data_file::PIECE_W, picture.pieces[i]);
		sceGuDrawArray(
			GU_SPRITES,
			(GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_2D), 2, nullptr, v
		);
	}
	sceGuDisable(GU_TEXTURE_2D);
}
