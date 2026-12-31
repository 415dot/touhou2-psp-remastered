#pragma once

// Position of the playfield on the original's 640x400 screen. Game logic uses
// the original's screen coordinates, so its numbers can be compared directly.
constexpr int SCREEN_ROLL_H = 400;
constexpr int PLAYFIELD_LEFT = 32;
constexpr int PLAYFIELD_TOP = 16;
constexpr int PLAYFIELD_W = 384;
constexpr int PLAYFIELD_H = 368;
constexpr int PLAYFIELD_RIGHT = (PLAYFIELD_LEFT + PLAYFIELD_W);
constexpr int PLAYFIELD_BOTTOM = (PLAYFIELD_TOP + PLAYFIELD_H);
constexpr int PLAYFIELD_CENTER_X = (PLAYFIELD_LEFT + (PLAYFIELD_W / 2));

constexpr int TILE_SIZE = 16;
constexpr int TILES_X = (PLAYFIELD_W / TILE_SIZE);
constexpr int TILE_ROWS = (SCREEN_ROLL_H / TILE_SIZE);
constexpr int ROWS_PER_SECTION = 8;
