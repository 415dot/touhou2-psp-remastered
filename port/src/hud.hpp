#pragma once

#include "data_file.hpp"
#include "game/world.hpp"

// Everything that the original shows as text: the numbers next to the
// playfield, and messages on top of it. Drawn at the PSP's own resolution, with
// the letters from the player's copy of the game.
namespace hud {

// Returns false if TH02.DAT misses the font.
bool init();

// These have to be called between sceGuStart() and sceGuFinish().
void draw_sidebar(const World &world);
void draw_messages(const World &world);
void draw_pause(int selection);
void draw_game_over(const World &world, bool asking, int selection);

const char *rank_name(Rank rank);

}
