#pragma once

#include <cstdint>

#include "../assets/fonts.hpp"
#include "data_file.hpp"
#include "game/draw_list.hpp"

// Drawing for the HUD and the menus, in the PSP's own 480x272 pixels. Colours
// are 0xAABBGGRR. Call between sceGuStart() and sceGuFinish().
namespace paint {

constexpr uint32_t WHITE = 0xFFF4FAFF;
constexpr uint32_t GOLD = 0xFF7ED2FF;
constexpr uint32_t DIM = 0xFF9A9CC8;
constexpr uint32_t INK = 0xFF1C1034; // on paper
constexpr uint32_t RED = 0xFF2C20BE;

enum class Align { LEFT, CENTER, RIGHT };
enum class Icon { LIFE, LIFE_GONE, BOMB, BOMB_GONE, POINTER };

void rect(int x, int y, int w, int h, uint32_t color);
void gradient(int x, int y, int w, int h, uint32_t top, uint32_t bottom);

// A dark box with a golden edge.
void frame(int x, int y, int w, int h);

int width(const Font &font, const char *text);

// [y] is the top of the capital letters.
void text(
	const Font &font, int x, int y, uint32_t color, const char *text,
	Align align = Align::LEFT, int length = 1000
);
// With a dark edge, for busy backgrounds.
void outlined(
	const Font &font, int x, int y, uint32_t color, const char *text,
	Align align = Align::LEFT, int length = 1000
);
// All digits are equally wide, so that changing numbers don't tremble. [right]
// is where the number ends. Has at least [digits] digits.
void number(
	const Font &font, int right, int y, uint32_t color, long value, int digits = 1
);

void icon(Icon icon, int x, int y);
void effect(
	EffectPicture picture, float x, float y, float size, uint32_t color, bool light
);

void panel(int x);
void menu_background(int width);
void logo(int x, int y, uint32_t color);

// One of the game's full-screen pictures, at [scale] times its size.
void picture(const data_file::Picture &picture, float x, float y, float scale);

}
