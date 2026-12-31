#pragma once

#include <cstdint>

#include "game/draw_list.hpp"

// The port's own textures, built into the program. See tools/art.
namespace assets {

// Must run before anything is drawn.
void init();

extern const uint8_t EFFECTS[] asm("asset_effects"); // 256x256, 8 bits of brightness
extern const uint8_t FONTS[] asm("asset_fonts");   // 512x256, 4 bits of brightness
extern const uint8_t ICONS[] asm("asset_icons");   // 128x64, 32 bits

// 272 rows with 8 bits per pixel, behind a palette of 256 colours.
extern const uint8_t PANEL[] asm("asset_panel");   // 256 pixels wide, 196 used
extern const uint8_t MENU[] asm("asset_menu");    // 512 pixels wide, 480 used
constexpr int PALETTE_BYTES = 1024;

// The game's logo, 256x64 with 32 bits. nullptr if it was built without.
extern const uint8_t *const LOGO;

struct Rect { uint8_t u, v, w, h; };
constexpr Rect EFFECT_RECTS[EFFECT_PICTURES] = {
	{ 0, 0, 64, 64 }, { 64, 0, 64, 64 }, { 128, 0, 32, 32 }, { 128, 32, 32, 32 },
	{ 160, 0, 64, 16 }, { 0, 64, 128, 128 }, { 128, 64, 64, 64 },
};

// Selects a texture of brightness values, which the vertices give a colour.
void use_effects();
void use_fonts();

}
