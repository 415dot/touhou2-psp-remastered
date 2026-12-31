#include "stage_view.hpp"

#include <cstdio>
#include <cstring>

#include <pspge.h>
#include <pspgu.h>
#include <pspkernel.h>

#include "assets.hpp"
#include "layout.hpp"

namespace {

constexpr int BUFFER_W = 512;
constexpr int BYTES_PER_PIXEL = 4;
constexpr int TEXTURE_SIZE = 256;

// Offset in video memory, right behind the two screen buffers.
constexpr int PLAYFIELD_BUFFER = (
	BUFFER_W * layout::SCREEN_H * BYTES_PER_PIXEL * 2
);
static_assert(
	(PLAYFIELD_BUFFER + (BUFFER_W * PLAYFIELD_H * BYTES_PER_PIXEL)) <=
	(2 * 1024 * 1024)
);

// GE command: the last pixel that may be drawn, as (y << 10) | x. It is set for
// the 480x272 screen by default, which would cut off the larger playfield.
constexpr int GE_REGION_END = 0x16;

constexpr int PIXEL_FORMAT = (
	GU_TEXTURE_16BIT | GU_VERTEX_16BIT | GU_TRANSFORM_2D
);

struct PixelVertex {
	short u, v;
	short x, y, z;
};

struct ScaledVertex {
	float u, v;
	float x, y, z;
};

// The original shows everything in a stage with one 16-colour palette, and
// colour 0 is see-through in sprites. The other ones show every pixel of a
// sprite in the same colour.
struct __attribute__((aligned(64))) HardwarePalette {
	unsigned int colors[16];
};
constexpr int OPAQUE_COLORS = 0;
constexpr int SPRITE_COLORS = 1;
constexpr int SOLID_COLORS = 2;
constexpr int BOMB_COLORS = (SOLID_COLORS + 16); // without its background
HardwarePalette palettes[BOMB_COLORS + 3];

void set_target(void *buffer, int w, int h) {
	sceGuDrawBufferList(GU_PSM_8888, buffer, BUFFER_W);
	sceGuSendCommandi(GE_REGION_END, (((h - 1) << 10) | (w - 1)));
	sceGuOffset(2048 - (w / 2), 2048 - (h / 2));
	// 2D drawing ignores this, but PPSSPP uses it to size its picture buffers.
	sceGuViewport(2048, 2048, w, h);
	sceGuScissor(0, 0, w, h);
}

void use_sheet(const data_file::Sheet &sheet, int palette) {
	sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
	sceGuClutLoad(2, palettes[palette].colors);
	sceGuTexMode(GU_PSM_T4, 0, 0, GU_TRUE);
	sceGuTexImage(
		0, TEXTURE_SIZE, TEXTURE_SIZE, data_file::SHEET_W, sheet.pixels()
	);
}

// Coordinates are the original's screen coordinates.
void set_cell(
	PixelVertex *v, const data_file::Sheet &sheet, int cell, int x, int y,
	int zoom = 1
) {
	const short u = ((cell % sheet.columns) * sheet.cell_w);
	const short t = ((cell / sheet.columns) * sheet.cell_h);
	const short left = (x - PLAYFIELD_LEFT);
	const short top = (y - PLAYFIELD_TOP);
	v[0] = { u, t, left, top, 0 };
	v[1] = {
		short(u + sheet.cell_w), short(t + sheet.cell_h),
		short(left + (sheet.cell_w * zoom)), short(top + (sheet.cell_h * zoom)), 0
	};
}

PixelVertex *cell_vertices(int cells) {
	return static_cast<PixelVertex *>(
		sceGuGetMemory(cells * 2 * sizeof(PixelVertex))
	);
}

void draw_cells(const PixelVertex *vertices, int cells) {
	sceGuDrawArray(GU_SPRITES, PIXEL_FORMAT, (cells * 2), nullptr, vertices);
}

// Everything in one go. Vertices are 16 bytes, six for each picture.
struct EffectVertex {
	short u, v;
	unsigned int color;
	short x, y, z;
	short padding;
};

// Moves back by the part of the frame that has not passed yet.
int between(int distance, float rest) {
	const float subpixels = (distance * rest);
	return int((subpixels + ((subpixels < 0) ? -8 : 8)) / SUBPIXELS);
}

void draw_effects(const DrawCommand *command, int count, float rest) {
	auto *v = static_cast<EffectVertex *>(
		sceGuGetMemory(count * 6 * sizeof(EffectVertex))
	);
	auto *at = v;
	for (int i = 0; i < count; i++) {
		const DrawCommand &c = command[i];
		const assets::Rect &r = assets::EFFECT_RECTS[c.value];
		const float x = ((c.x - (c.dx * rest)) / SUBPIXELS - PLAYFIELD_LEFT);
		const float y = ((c.y - (c.dy * rest)) / SUBPIXELS - PLAYFIELD_TOP);
		const float half_w = (c.w / (2.0f * SUBPIXELS));
		const float half_h = (c.h / (2.0f * SUBPIXELS));
		float cos = 1;
		float sin = 0;
		if (c.angle) {
			const float angle = (c.angle * (6.2831853f / 65536));
			cos = __builtin_cosf(angle);
			sin = __builtin_sinf(angle);
		}
		EffectVertex corners[4];
		for (int corner = 0; corner < 4; corner++) {
			const bool right = (corner & 1);
			const bool bottom = (corner & 2);
			const float dx = (right ? half_w : -half_w);
			const float dy = (bottom ? half_h : -half_h);
			corners[corner] = {
				short(r.u + (right ? r.w : 0)), short(r.v + (bottom ? r.h : 0)), c.rgba,
				short(__builtin_floorf(x + (dx * cos) - (dy * sin) + 0.5f)),
				short(__builtin_floorf(y + (dx * sin) + (dy * cos) + 0.5f)), 0, 0
			};
		}
		at[0] = corners[0];
		at[1] = corners[1];
		at[2] = corners[2];
		at[3] = corners[2];
		at[4] = corners[1];
		at[5] = corners[3];
		at += 6;
	}
	const bool light = (command->kind == DrawCommand::LIGHT);
	sceGuEnable(GU_BLEND);
	if (light) {
		sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_FIX, 0, 0xFFFFFF);
	} else {
		sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
	}
	assets::use_effects();
	sceGuDrawArray(
		GU_TRIANGLES,
		(GU_TEXTURE_16BIT | GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D),
		(count * 6), nullptr, v
	);
	sceGuDisable(GU_BLEND);
	sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
	sceGuTexFilter(GU_NEAREST, GU_NEAREST);
}

// The band empties clockwise from the top. All of it is cut out of two pictures
// of a quarter ring, so that it is smooth.
void draw_health_ring(const DrawCommand &c, float rest) {
	struct RingVertex { float u, v; unsigned int color; float x, y, z; };
	constexpr int LAYERS = 3;
	constexpr int QUARTERS = 4;
	const float half = (float(c.w) / SUBPIXELS);
	const float center_x = __builtin_floorf(
		((c.x - (c.dx * rest)) / SUBPIXELS) - PLAYFIELD_LEFT + 0.5f
	);
	const float center_y = __builtin_floorf(
		((c.y - (c.dy * rest)) / SUBPIXELS) - PLAYFIELD_TOP + 0.5f
	);
	const int alpha = (c.rgba >> 24);
	const struct { EffectPicture picture; unsigned int color; float from; } layers[] = {
		{ EFFECT_BAND, rgba(0x200818, ((alpha * 2) / 5)), 0 },
		{ EFFECT_BAND, rgba(0xFFF8F6, alpha), (1 - (float(c.h) / DrawList::RING_FULL)) },
		{ EFFECT_BAND_EDGES, rgba(0xA82038, alpha), 0 },
	};
	auto *v = static_cast<RingVertex *>(
		sceGuGetMemory(LAYERS * QUARTERS * 6 * sizeof(RingVertex))
	);
	int count = 0;
	for (const auto &layer : layers) {
		const assets::Rect &r = assets::EFFECT_RECTS[layer.picture];
		const auto add = [&](float x, float y) {
			v[count++] = {
				(r.u + (__builtin_fabsf(x) * r.w)), (r.v + (__builtin_fabsf(y) * r.h)),
				layer.color, (center_x + (x * half)), (center_y + (y * half)), 0
			};
		};
		// Where the line from the center meets the square around the ring.
		const auto add_turn = [&](float turn) {
			const float x = __builtin_sinf(turn * 6.2831853f);
			const float y = -__builtin_cosf(turn * 6.2831853f);
			const float longest = __builtin_fmaxf(
				__builtin_fabsf(x), __builtin_fabsf(y)
			);
			add((x / longest), (y / longest));
		};
		for (int i = 0; i < QUARTERS; i++) {
			const float corner = ((i + 0.5f) / QUARTERS);
			const float end = (float(i + 1) / QUARTERS);
			float from = (float(i) / QUARTERS);
			from = ((layer.from > from) ? layer.from : from);
			if (from >= end) {
				continue;
			}
			if (from < corner) {
				add(0, 0);
				add_turn(from);
				add_turn(corner);
				from = corner;
			}
			add(0, 0);
			add_turn(from);
			add_turn(end);
		}
	}
	sceGuEnable(GU_BLEND);
	sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
	assets::use_effects();
	sceGuDrawArray(
		GU_TRIANGLES,
		(GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D),
		count, nullptr, v
	);
	sceGuDisable(GU_BLEND);
	sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
	sceGuTexFilter(GU_NEAREST, GU_NEAREST);
}

void draw_veil(int left, int top, int w, int h, unsigned int color) {
	struct BoxVertex { short x, y, z; };
	auto *v = static_cast<BoxVertex *>(sceGuGetMemory(2 * sizeof(BoxVertex)));
	v[0] = { short(left), short(top), 0 };
	v[1] = { short(left + w), short(top + h), 0 };
	sceGuDisable(GU_TEXTURE_2D);
	sceGuEnable(GU_BLEND);
	sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
	sceGuColor(color);
	sceGuDrawArray(GU_SPRITES, (GU_VERTEX_16BIT | GU_TRANSFORM_2D), 2, nullptr, v);
	sceGuDisable(GU_BLEND);
	sceGuEnable(GU_TEXTURE_2D);
}

void draw_scaled_playfield(float shake_x, float shake_y) {
	// Narrow strips suit the texture cache better than one wide rectangle.
	constexpr int STRIP_W = 64;
	constexpr int STRIPS = (PLAYFIELD_W / STRIP_W);
	auto *v = static_cast<ScaledVertex *>(
		sceGuGetMemory(STRIPS * 2 * sizeof(ScaledVertex))
	);
	for (int i = 0; i < STRIPS; i++) {
		const float left = (i * STRIP_W);
		const float right = (left + STRIP_W);
		v[(i * 2) + 0] = {
			left, 0, ((left * layout::SCALE) + shake_x), shake_y, 0
		};
		v[(i * 2) + 1] = {
			right, PLAYFIELD_H, ((right * layout::SCALE) + shake_x),
			(layout::SCREEN_H + shake_y), 0
		};
	}
	sceGuTexSync();
	sceGuTexMode(GU_PSM_8888, 0, 0, GU_FALSE);
	sceGuTexImage(
		0, 512, 512, BUFFER_W,
		(static_cast<uint8_t *>(sceGeEdramGetAddr()) + PLAYFIELD_BUFFER)
	);
	sceGuTexFlush();
	sceGuTexFilter(GU_LINEAR, GU_LINEAR);
	sceGuDrawArray(
		GU_SPRITES,
		(GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_2D),
		(STRIPS * 2), nullptr, v
	);
}

}

bool StageView::init() {
	sprites[0] = { 0, data_file::sheet("sprites0") };
	sprites[1] = { 10, data_file::sheet("sprites10") };
	sprites[2] = { 48, data_file::sheet("sprites48") };
	faces = data_file::sheet("faces");
	small = data_file::sheet("small");
	bomb_pictures[0] = data_file::bomb_picture("bomb0");
	bomb_pictures[1] = data_file::bomb_picture("bomb1");
	bomb_pictures[2] = data_file::bomb_picture("bomb2");
	mima_seal = data_file::sheet("mima");
	mima_1 = data_file::sheet("mima1");
	mima_2 = data_file::sheet("mima2");
	sigma_1 = data_file::sheet("sigma1");
	sigma_2 = data_file::sheet("sigma2");
	marisa = data_file::sheet("marisa");
	orbs = data_file::sheet("orbs");
	return (
		sprites[0].sheet && sprites[1].sheet && sprites[2].sheet && faces && (faces->count == 256) && small &&
		(small->count == SMALL_COUNT) && bomb_pictures[0] && bomb_pictures[1] && bomb_pictures[2] &&
		mima_seal && mima_1 && mima_2 && sigma_1 && sigma_2 && marisa && orbs && set_stage(0)
	);
}

bool StageView::set_stage(int number) {
	char name[16];
	const auto sheet = [&](const char *part) {
		std::snprintf(name, sizeof(name), "stage%d.%s", number, part);
		return data_file::sheet(name);
	};
	stage_enemy = sheet("enemy");
	stage_midboss = sheet("midboss");
	stage_boss = sheet("boss");
	tiles = sheet("tiles");
	if (!stage_enemy || !stage_midboss || !stage_boss || !tiles) {
		return false;
	}
	loaded_bank = SpriteBank::STAGE;
	// The original loads these files one after the other.
	sprites[3] = { 128, stage_enemy };
	sprites[4] = { (128 + stage_enemy->count), stage_midboss };
	sprites[5] = { (128 + stage_enemy->count + stage_midboss->count), stage_boss };
	return true;
}

void StageView::apply_bank(SpriteBank bank) {
	if (bank == loaded_bank) {
		return;
	}
	loaded_bank = bank;
	switch (bank) {
	case SpriteBank::STAGE:
		sprites[3] = { 128, stage_enemy };
		sprites[4] = { (128 + stage_enemy->count), stage_midboss };
		sprites[5] = { (128 + stage_enemy->count + stage_midboss->count), stage_boss };
		break;
	case SpriteBank::MIMA_SEAL:
		sprites[3] = { 128, mima_seal };
		sprites[4] = {};
		sprites[5] = {};
		break;
	case SpriteBank::MARISA:
		sprites[3] = { 128, marisa };
		sprites[4] = { (128 + marisa->count), orbs };
		sprites[5] = {};
		break;
	case SpriteBank::MIMA_1:
		sprites[3] = { 128, mima_1 };
		sprites[4] = { (128 + mima_1->count), orbs };
		sprites[5] = {};
		break;
	case SpriteBank::MIMA_2:
		sprites[3] = { 128, mima_2 };
		sprites[4] = {};
		sprites[5] = {};
		break;
	case SpriteBank::SIGMA:
		sprites[3] = { 128, sigma_1 };
		sprites[4] = { (128 + sigma_1->count), sigma_2 };
		sprites[5] = {};
		break;
	}
}

const StageView::SpriteSheet *StageView::sheet_of(int sprite) const {
	const SpriteSheet *found = nullptr;
	for (const auto &s : sprites) {
		if (s.sheet && (sprite >= s.first) && (sprite < (s.first + s.sheet->count))) {
			found = &s;
		}
	}
	return found;
}

void StageView::update_palettes(const Palette &palette) {
	for (int i = 0; i < 16; i++) {
		const unsigned int color = palette.shown(i);
		palettes[OPAQUE_COLORS].colors[i] = color;
		palettes[SPRITE_COLORS].colors[i] = (i ? color : 0);
		for (int pixel = 1; pixel < 16; pixel++) {
			palettes[SOLID_COLORS + i].colors[pixel] = color;
		}
	}
	// Each bomb picture's first pixel is its background.
	for (int b = 0; b < 3; b++) {
		const int background = (bomb_pictures[b]->pixels()[0] & 15);
		palettes[BOMB_COLORS + b] = palettes[OPAQUE_COLORS];
		palettes[BOMB_COLORS + b].colors[background] = 0;
	}
	sceKernelDcacheWritebackRange(palettes, sizeof(palettes));
}

void StageView::draw_tiles(const World &world) const {
	auto *vertices = cell_vertices(TILE_ROWS * TILES_X);
	int count = 0;
	for (int row = 0; row < TILE_ROWS; row++) {
		int y = ((row * TILE_SIZE) - world.scroll_line);
		if (y <= -TILE_SIZE) {
			y += SCREEN_ROLL_H;
		}
		for (int x = 0; x < TILES_X; x++) {
			const int tile = world.tiles[row][x];
			if (tile < tiles->count) {
				set_cell(
					&vertices[count * 2], *tiles, tile,
					(PLAYFIELD_LEFT + (x * TILE_SIZE)), y
				);
				count++;
			}
		}
	}
	use_sheet(*tiles, OPAQUE_COLORS);
	draw_cells(vertices, count);
	if (world.data.number == 3) {
		// Fixed 6x6 eclipse backdrop behind the action in Stage 4.
		auto *ev = cell_vertices(36);
		int ec = 0;
		for (int row = 0; row < 6; row++) {
			for (int col = 0; col < 6; col++) {
				set_cell(
					&ev[ec * 2], *tiles, ((row * 16) + col),
					(176 + (col * TILE_SIZE)), (152 + (row * TILE_SIZE))
				);
				ec++;
			}
		}
		use_sheet(*tiles, SPRITE_COLORS);
		draw_cells(ev, ec);
	}
}

void StageView::draw_commands(const World &world, float rest) const {
	constexpr int FACE_TILES = 3;
	constexpr int FACE_ROW_IDS = 48;
	// Column and row of each face in its picture, in the order of dialogue.cpp.
	static constexpr uint8_t FACES[][2] = {
		{ 0, 0 }, { 1, 0 }, { 2, 0 }, { 3, 0 }, { 4, 0 }, { 0, 1 }, { 1, 1 },
		{ 3, 1 }, { 0, 2 }, { 1, 2 }, { 2, 1 }, { 4, 1 }, { 2, 2 }, { 2, 3 },
		{ 3, 2 }, { 4, 2 }, { 0, 3 }, { 1, 3 }, { 3, 3 }, { 4, 3 },
	};

	const DrawCommand *const end = world.draw.end();
	const DrawCommand *command = world.draw.begin();
	while (command < end) {
		const DrawCommand &c = *command;
		// Draw neighbouring commands of the same sort in one go.
		const bool from_sheet = (c.kind <= DrawCommand::ZOOMED);
		const SpriteSheet *sheet = (from_sheet ? sheet_of(c.value) : nullptr);
		const auto similar = [&](const DrawCommand &other) {
			if (from_sheet) {
				return (
					(other.kind <= DrawCommand::ZOOMED) &&
					((other.kind == DrawCommand::SILHOUETTE) ==
						(c.kind == DrawCommand::SILHOUETTE)) &&
					(other.color == c.color) && (sheet_of(other.value) == sheet)
				);
			}
			return ((other.kind == c.kind) && (other.color == c.color));
		};
		const DrawCommand *group_end = (command + 1);
		if ((c.kind <= DrawCommand::TINT) && (c.kind != DrawCommand::VEIL)) {
			while ((group_end < end) && similar(*group_end)) {
				group_end++;
			}
		}
		const int count = (group_end - command);

		switch (c.kind) {
		case DrawCommand::SPRITE:
		case DrawCommand::SILHOUETTE:
		case DrawCommand::ZOOMED: {
			if (!sheet) {
				break;
			}
			auto *v = cell_vertices(count);
			for (int i = 0; i < count; i++) {
				const DrawCommand &s = command[i];
				set_cell(
					&v[i * 2], *sheet->sheet, (s.value - sheet->first),
					(s.x - between(s.dx, rest)), (s.y - between(s.dy, rest)),
					((s.kind == DrawCommand::ZOOMED) ? s.w : 1)
				);
			}
			use_sheet(*sheet->sheet, ((c.kind == DrawCommand::SILHOUETTE)
				? (SOLID_COLORS + c.color)
				: SPRITE_COLORS
			));
			draw_cells(v, count);
			break;
		}
		case DrawCommand::SMALL: {
			auto *v = cell_vertices(count);
			for (int i = 0; i < count; i++) {
				const DrawCommand &s = command[i];
				set_cell(
					&v[i * 2], *small, s.value, (s.x - between(s.dx, rest)),
					(s.y - between(s.dy, rest))
				);
			}
			use_sheet(*small, (SOLID_COLORS + c.color));
			draw_cells(v, count);
			break;
		}
		case DrawCommand::BOX: {
			struct BoxVertex { short x, y, z; };
			auto *v = static_cast<BoxVertex *>(
				sceGuGetMemory(count * 2 * sizeof(BoxVertex))
			);
			for (int i = 0; i < count; i++) {
				const DrawCommand &b = command[i];
				const short left = (b.x - PLAYFIELD_LEFT);
				const short top = (b.y - PLAYFIELD_TOP);
				v[(i * 2) + 0] = { left, top, 0 };
				v[(i * 2) + 1] = { short(left + b.w), short(top + b.h), 0 };
			}
			sceGuDisable(GU_TEXTURE_2D);
			sceGuColor(palettes[OPAQUE_COLORS].colors[c.color]);
			sceGuDrawArray(
				GU_SPRITES, (GU_VERTEX_16BIT | GU_TRANSFORM_2D), (count * 2),
				nullptr, v
			);
			sceGuEnable(GU_TEXTURE_2D);
			break;
		}
		case DrawCommand::VEIL:
			draw_veil(
				(c.x - PLAYFIELD_LEFT), (c.y - PLAYFIELD_TOP), c.w, c.h, c.rgba
			);
			break;
		case DrawCommand::LIGHT:
		case DrawCommand::TINT:
			draw_effects(command, count, rest);
			break;
		case DrawCommand::HEALTH_RING:
			draw_health_ring(c, rest);
			break;
		case DrawCommand::BOMB_PICTURE: {
			const int which = ((c.value < 3) ? c.value : 0);
			const data_file::BombPicture &bp = *bomb_pictures[which];
			const short left = (c.x - PLAYFIELD_LEFT);
			const short top = (c.y - PLAYFIELD_TOP);
			auto *v = cell_vertices(1);
			v[0] = { 0, 0, left, top, 0 };
			v[1] = {
				short(bp.width), short(bp.height),
				short(left + bp.width), short(top + bp.height), 0
			};
			sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
			sceGuClutLoad(2, palettes[BOMB_COLORS + which].colors);
			sceGuTexMode(GU_PSM_T4, 0, 0, GU_TRUE);
			sceGuTexImage(
				0, bp.tex_w, ((bp.tex_h <= 256) ? 256 : 512), bp.tex_w, bp.pixels()
			);
			sceGuEnable(GU_BLEND);
			sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
			sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
			sceGuColor(c.rgba);
			draw_cells(v, 1);
			sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
			sceGuDisable(GU_BLEND);
			break;
		}
		case DrawCommand::FACE: {
			auto *v = cell_vertices(FACE_TILES * FACE_TILES);
			const int first = (
				(FACES[c.value][1] * FACE_ROW_IDS) + (FACES[c.value][0] * FACE_TILES)
			);
			for (int i = 0; i < (FACE_TILES * FACE_TILES); i++) {
				const int column = (i % FACE_TILES);
				const int row = (i / FACE_TILES);
				set_cell(
					&v[i * 2], *faces, (first + (row * faces->columns) + column),
					(c.x + (column * TILE_SIZE)), (c.y + (row * TILE_SIZE))
				);
			}
			use_sheet(*faces, OPAQUE_COLORS);
			draw_cells(v, (FACE_TILES * FACE_TILES));
			break;
		}
		}
		command = group_end;
	}
}

void StageView::draw_fade(const World &world) const {
	constexpr int FRAMES = 42;
	int black;
	switch (world.phase) {
	case Phase::ENTERING: black = (FRAMES - world.phase_frame); break;
	case Phase::LEAVING: black = world.phase_frame; break;
	case Phase::FINISHED: black = FRAMES; break;
	default: return;
	}
	draw_veil(0, 0, PLAYFIELD_W, PLAYFIELD_H, rgba(0x10040C, ((black * 255) / FRAMES)));
}

void StageView::draw(
	const World &world, void *screen_buffer, float passed, bool shaking
) {
	apply_bank(world.sprite_bank);
	update_palettes(world.palette);
	set_target(
		reinterpret_cast<void *>(PLAYFIELD_BUFFER), PLAYFIELD_W, PLAYFIELD_H
	);
	sceGuClearColor(palettes[OPAQUE_COLORS].colors[0]);
	sceGuClear(GU_COLOR_BUFFER_BIT);
	sceGuEnable(GU_TEXTURE_2D);
	sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGBA);
	sceGuTexFilter(GU_NEAREST, GU_NEAREST);
	sceGuEnable(GU_ALPHA_TEST);
	sceGuAlphaFunc(GU_GREATER, 0, 0xFF);
	if (!world.hide_tiles) {
		draw_tiles(world);
	}
	draw_commands(world, (1 - passed));
	draw_fade(world);
	sceGuDisable(GU_ALPHA_TEST);

	set_target(screen_buffer, layout::SCREEN_W, layout::SCREEN_H);
	sceGuClearColor(0xFF000000);
	sceGuClear(GU_COLOR_BUFFER_BIT);
	const float shake = (shaking ? world.shake : 0);
	const uint8_t angle = (world.stage_frame * 90);
	draw_scaled_playfield(
		((shake * cos256(angle)) / 256), ((shake * sin256(angle)) / 256)
	);
	sceGuDisable(GU_TEXTURE_2D);
}
