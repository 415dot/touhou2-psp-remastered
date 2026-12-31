#pragma once

#include <cstdint>

#include "game/draw_list.hpp"

// The port's own textures, built into the program. See tools/art.
namespace assets {

// Must run before anything is drawn.
void init();

extern const uint8_t EFFECTS[] asm("asset_effects"); // 512x512, 8 bits of brightness
extern const uint8_t FONTS[] asm("asset_fonts");   // 512x512, 4 bits of brightness
extern const uint8_t ICONS[] asm("asset_icons");   // 128x64, 32 bits

// 272 rows with 8 bits per pixel, behind a palette of 256 colours.
extern const uint8_t PANEL[] asm("asset_panel");   // 256 pixels wide, 196 used
constexpr int PALETTE_BYTES = 1024;

// The game's logo, 256x64 with 32 bits. nullptr if it was built without.
extern const uint8_t *const LOGO;
extern const uint8_t *const PANEL_LOGO; // smaller, for the panel

struct Rect { int16_t u, v, w, h; };
constexpr Rect EFFECT_RECTS[EFFECT_PICTURES] = {
	{ 0, 0, 64, 64 }, { 64, 0, 64, 64 }, { 128, 0, 32, 32 }, { 128, 32, 32, 32 },
	{ 160, 0, 64, 16 }, { 0, 64, 128, 128 }, { 128, 64, 64, 64 },
	{ 192, 64, 64, 64 }, { 128, 128, 64, 64 },
	{ 0, 256, 128, 128 }, { 128, 256, 128, 128 }, { 0, 384, 128, 128 },
	{ 128, 384, 128, 128 }, { 256, 0, 128, 128 }, { 384, 0, 128, 128 },
	{ 4, 192, 8, 16 },
};

// Selects a texture of brightness values, which the vertices give a colour.
void use_effects();
void use_fonts();

}
