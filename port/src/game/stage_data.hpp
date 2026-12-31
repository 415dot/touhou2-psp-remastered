#pragma once

#include <cstdint>

#include "playfield.hpp"

// Everything a stage needs from TH02.DAT. The layouts are written by
// tools/converter/th02convert/pack.py.

struct StageMap {
	uint32_t palette[16];
	uint8_t sections[16][ROWS_PER_SECTION][TILES_X]; // tile numbers
	uint32_t length;
	uint8_t order[320]; // sections from the start of the stage to its end

	const uint8_t *row(int index) const {
		return sections[order[index / ROWS_PER_SECTION]][index % ROWS_PER_SECTION];
	}
};
static_assert(sizeof(StageMap) == (64 + 3072 + 4 + 320));

struct EnemyTemplate {
	uint16_t unused_1;
	int16_t spawn_top;
	int16_t bullet_x, bullet_y;
	int16_t sprite; // 0 is invisible
	int16_t cels;
	int16_t cel_frames;
	uint16_t vanishes; // instead of exploding
	uint8_t drop;
	uint8_t unused_2;
	uint16_t score_low, score_high;
	int16_t hp; // or one of the values below
	uint8_t harmless; // to the touch
	uint8_t unused_3;
	int16_t fire_frames;
	uint8_t script[64];

	static constexpr int16_t HP_UNTOUCHABLE = -1;
	static constexpr int16_t HP_INVULNERABLE = -2;
};
static_assert(sizeof(EnemyTemplate) == 92);

struct EnemyWave {
	static constexpr uint8_t NONE = 0xFF;

	uint16_t progress;
	uint8_t templates[48]; // by column
	uint16_t unused;
};
static_assert(sizeof(EnemyWave) == 52);

struct StageEnemies {
	uint32_t template_count;
	uint32_t wave_count;
	EnemyTemplate templates[48];
	EnemyWave waves[320];
};
static_assert(sizeof(StageEnemies) == (8 + (48 * 92) + (320 * 52)));

struct StageText {
	char title[40];
	char music_titles[2][40]; // stage, boss
	// A second line that starts with INTRODUCTION is shown next to the name.
	static constexpr char INTRODUCTION = '@';
	char dialogue[64][2][40];
};
static_assert(sizeof(StageText) == (120 + 5120));

struct StageData {
	int number; // from 0, like in the original
	const StageMap *map;
	const StageEnemies *enemies;
	const StageText *text;
};

struct EndingText {
	static constexpr int BAD_LINES = 51;
	static constexpr int GOOD_LINES = 94;
	static constexpr int VERDICT_LINES = 12;
	static constexpr int LINE_SIZE = 48;

	char bad[BAD_LINES][LINE_SIZE];
	char good[GOOD_LINES][LINE_SIZE];
	char verdict[VERDICT_LINES][LINE_SIZE];
};
static_assert(sizeof(EndingText) == ((51 + 94 + 12) * 48));
