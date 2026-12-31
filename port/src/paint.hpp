#pragma once

#include <cstdint>

#include "../assets/fonts.hpp"
#include "data_file.hpp"
#include "game/draw_list.hpp"

// Drawing for the HUD and the menus, in the PSP's own 480x272 pixels. Colours
// are 0xAABBGGRR. Call between sceGuStart() and sceGuFinish().
namespace paint {

constexpr uint32_t WHITE = 0xFFF4FAFF;
constexpr uint32_t YELLOW = 0xFF50F0FF;
constexpr uint32_t DIM = 0xFFDCB4CC;
constexpr uint32_t FADED = 0xFFAC80A8; // lines that are not chosen
constexpr uint32_t VEIL = 0xB4180410; // over the game, behind text

enum class Align { LEFT, CENTER, RIGHT };
enum class Icon { LIFE, LIFE_GONE, BOMB, BOMB_GONE };

void rect(int x, int y, int w, int h, uint32_t color);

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
// is where the number ends.
void number(
	const Font &font, int right, int y, uint32_t color, long value
);

void icon(Icon icon, int x, int y);

// The console's buttons. As in Japanese games, Circle confirms and Cross goes
// back.
enum class Button { CROSS, CIRCLE, DPAD, L, R, START };
struct Hint {
	Button button;
	const char *label; // nullptr if the next button belongs to the same label
};
// Returns the width. [y] is the top of the capital letters.
int hints(int x, int y, const Hint *hints, int count, Align align = Align::LEFT);

// The original's own symbol for music, 16x16.
void music_note(int x, int y);
void effect(
	EffectPicture picture, float x, float y, float size, uint32_t color, bool light
);

void panel(int x);
void logo(int x, int y, uint32_t color);
void panel_logo(int x, int y);

// One of the game's full-screen pictures, at [scale] times its size.
void picture(const data_file::Picture &picture, float x, float y, float scale);

// One 320x200 quarter of a 640x400 picture, optionally sliced vertically and
// using an alternate 16-colour palette.
void picture_quarter(
	const data_file::Picture &picture, int quarter, float x, float y, float scale,
	const uint32_t *palette = nullptr, int src_y = 0, int src_h = 200
);

// Single 1-pixel line segment in screen coordinates.
void line(float x0, float y0, float x1, float y1, uint32_t color);

// One animation cel (0..10) of the game's ending title graphic (80x32 source).
void endft(int cel, int x, int y, float scale = 0.75f);

}
