#pragma once

#include "game/world.hpp"

// The numbers next to the playfield, and messages on top of it.
namespace hud {

// These have to be called between sceGuStart() and sceGuFinish().
void draw_panel(const World &world);
void draw_messages(const World &world);
void draw_pause(int selection);
void draw_game_over(const World &world, bool asking, int selection);
void draw_end(const World &world, bool best);
void draw_speed(float fps, float work_ms);

constexpr int PAUSE_ITEMS = 3;

const char *rank_name(Rank rank);
uint32_t rank_color(Rank rank);

}
