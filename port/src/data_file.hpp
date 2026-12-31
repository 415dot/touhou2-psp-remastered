#pragma once

#include <cstdint>

#include "clip.hpp"
#include "game/stage_data.hpp"

// Reads TH02.DAT, which tools/converter makes from the player's own game.
// The file layout is described in tools/converter/th02convert/pack.py.
namespace data_file {

constexpr int PIECE_W = 352;

struct Picture {
	uint16_t width;
	uint16_t height;
	uint8_t padding[60];
	uint32_t palette[16];
	uint8_t pieces[2][(PIECE_W / 2) * 400];
};
static_assert(sizeof(Picture) == (128 + (2 * 70400)));

constexpr int SHEET_W = 256;

// Equally sized sprites or tiles in rows. 4-bit pixels follow the header.
struct Sheet {
	uint16_t cell_w;
	uint16_t cell_h;
	uint16_t count;
	uint16_t columns;
	uint8_t padding[56];

	const uint8_t *pixels() const {
		return reinterpret_cast<const uint8_t *>(this + 1);
	}
};
static_assert(sizeof(Sheet) == 64);

struct BombPicture {
	uint16_t width;
	uint16_t height;
	uint16_t tex_w;
	uint16_t tex_h;
	uint8_t padding[56];

	const uint8_t *pixels() const {
		return reinterpret_cast<const uint8_t *>(this + 1);
	}
};
static_assert(sizeof(BombPicture) == 64);

enum class Status { OK, MISSING, DAMAGED };

// Loads everything but the songs of the stages into memory.
Status load(const char *path);

// Loads "song<stage>.stage" and "song<stage>.boss" and forgets those of the
// stage before, so nothing may be playing one of them. This takes a second or
// two from a Memory Stick, unless they are in memory already.
bool load_songs(int stage);

// These return nullptr if the loaded file has no such entry.
const Picture *picture(const char *name);
const Sheet *sheet(const char *name);
const BombPicture *bomb_picture(const char *name);
const uint32_t *palette(const char *name);
const EndingText *ending_text();
const clip::Clip *clip(const char *name);

// Fills in everything about a stage, counted from 0. Returns false if any of it
// is missing or damaged.
bool stage(int number, StageData &stage);

}
