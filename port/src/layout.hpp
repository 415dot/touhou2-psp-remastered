#pragma once

#include "game/playfield.hpp"

// Gameplay layout: the original 384x368 playfield fills the PSP's screen
// height, and the HUD uses the space to its right.
namespace layout {
constexpr int SCREEN_W = 480;
constexpr int SCREEN_H = 272;
constexpr float SCALE = float(SCREEN_H) / PLAYFIELD_H;
constexpr float VIEW_W = PLAYFIELD_W * SCALE;
constexpr int HUD_LEFT = 284;
}
