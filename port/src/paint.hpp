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
constexpr uint32_t EDGE = 0xFFEC82D6;
constexpr uint32_t FIELD = 0xFF3C0828; // behind bars
constexpr uint32_t CHOSEN = 0x90AA22AA; // behind the chosen line

enum class Align { LEFT, CENTER, RIGHT };
enum class Icon { LIFE, LIFE_GONE, BOMB, BOMB_GONE, POINTER };

void rect(int x, int y, int w, int h, uint32_t color);
void gradient(int x, int y, int w, int h, uint32_t top, uint32_t bottom);

// A dark box with a bright edge.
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

// One of the game's full-screen pictures, at [scale] times its size.
void picture(const data_file::Picture &picture, float x, float y, float scale);

}
