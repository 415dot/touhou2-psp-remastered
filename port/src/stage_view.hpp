#pragma once

#include "data_file.hpp"
#include "game/world.hpp"

// Draws the playfield at the original's 384x368 pixels into spare video memory,
// then scales the finished picture onto the screen. Scaling only once keeps gaps
// from opening between tiles, and keeps the picture comparable to the original.
class StageView {
public:
	// Returns false if TH02.DAT misses one of the pictures.
	bool init();

	// Uses the pictures of this stage, counted from 0. Returns false if one is
	// missing.
	bool set_stage(int number);

	// Call between sceGuStart() and sceGuFinish(). [screen_buffer] is the
	// buffer that drawing goes back to afterwards. [passed] is how much of the
	// time until the next frame of the game has passed, from 0 to 1. Things are
	// shown between their previous and their current place.
	void draw(
		const World &world, void *screen_buffer, float passed, bool shaking
	);

private:
	struct SpriteSheet {
		int first; // sprite number
		const data_file::Sheet *sheet;
	};

	void apply_bank(SpriteBank bank);
	const SpriteSheet *sheet_of(int sprite) const;
	void update_palettes(const Palette &palette);
	void draw_tiles(const World &world) const;
	void draw_commands(const World &world, float rest) const;
	void draw_fade(const World &world) const;

	SpriteSheet sprites[6] = {};
	SpriteBank loaded_bank = SpriteBank::STAGE;
	const data_file::Sheet *stage_enemy = nullptr;
	const data_file::Sheet *stage_midboss = nullptr;
	const data_file::Sheet *stage_boss = nullptr;
	const data_file::Sheet *mima_seal = nullptr;
	const data_file::Sheet *mima_1 = nullptr;
	const data_file::Sheet *mima_2 = nullptr;
	const data_file::Sheet *sigma_1 = nullptr;
	const data_file::Sheet *sigma_2 = nullptr;
	const data_file::Sheet *marisa = nullptr;
	const data_file::Sheet *orbs = nullptr;
	const data_file::Sheet *tiles = nullptr;
	const data_file::Sheet *faces = nullptr;
	const data_file::Sheet *small = nullptr;
	const data_file::BombPicture *bomb_pictures[3] = {};
};
