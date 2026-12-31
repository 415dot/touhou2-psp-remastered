#include "stage_view.hpp"

#include <cstring>

#include <pspge.h>
#include <pspgu.h>
#include <pspkernel.h>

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
constexpr int SOLID_BLACK = (SOLID_COLORS + 16);
HardwarePalette palettes[SOLID_BLACK + 1];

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

void draw_scaled_playfield(int shake) {
	// Narrow strips suit the texture cache better than one wide rectangle.
	constexpr int STRIP_W = 64;
	constexpr int STRIPS = (PLAYFIELD_W / STRIP_W);
	auto *v = static_cast<ScaledVertex *>(
		sceGuGetMemory(STRIPS * 2 * sizeof(ScaledVertex))
	);
	for (int i = 0; i < STRIPS; i++) {
		const float left = (i * STRIP_W);
		const float right = (left + STRIP_W);
		v[(i * 2) + 0] = { left, 0, ((left - shake) * layout::SCALE), 0, 0 };
		v[(i * 2) + 1] = {
			right, PLAYFIELD_H, ((right - shake) * layout::SCALE),
			layout::SCREEN_H, 0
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
	sprites[3] = { 128, data_file::sheet("stage0.spr128") };
	sprites[4] = { 148, data_file::sheet("stage0.spr148") };
	tiles = data_file::sheet("stage0.tiles");
	faces = data_file::sheet("faces");
	small = data_file::sheet("small");
	font = data_file::sheet("font");
	bomb_picture = data_file::sheet("bomb.picture");
	for (const auto &s : sprites) {
		if (!s.sheet) {
			return false;
		}
	}
	return (
		tiles && faces && (faces->count == 256) && small &&
		(small->count == SMALL_COUNT) && font && (font->count == 256) &&
		bomb_picture
	);
}

const StageView::SpriteSheet *StageView::sheet_of(int sprite) const {
	const SpriteSheet *found = nullptr;
	for (const auto &s : sprites) {
		if ((sprite >= s.first) && (sprite < (s.first + s.sheet->count))) {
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
		palettes[SOLID_BLACK].colors[i] = (i ? 0xFF000000 : 0);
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
}

void StageView::draw_commands(const World &world) const {
	constexpr int FACE_TILES = 3;
	constexpr int FACE_ROW_IDS = 48;
	// Column and row of each face in its picture, in the order of dialogue.cpp.
	static constexpr uint8_t FACES[][2] = {
		{ 0, 0 }, { 1, 0 }, { 2, 0 }, { 3, 0 }, { 4, 0 }, { 0, 1 }, { 1, 1 },
		{ 3, 1 }, { 0, 2 }, { 1, 2 },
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
		if ((c.kind <= DrawCommand::BOX)) {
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
					&v[i * 2], *sheet->sheet, (s.value - sheet->first), s.x, s.y,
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
				set_cell(&v[i * 2], *small, s.value, s.x, s.y);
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
		case DrawCommand::BOMB_PICTURE: {
			// Its sheet has unused space on the right.
			constexpr int BOMB_PICTURE_W = 224;
			auto *v = cell_vertices(1);
			set_cell(v, *bomb_picture, 0, c.x, c.y);
			v[1].u = BOMB_PICTURE_W;
			v[1].x = (v[0].x + BOMB_PICTURE_W);
			use_sheet(*bomb_picture, OPAQUE_COLORS);
			draw_cells(v, 1);
			break;
		}
		case DrawCommand::TILES: {
			const int left = (c.x - PLAYFIELD_LEFT);
			const int top = (c.y - PLAYFIELD_TOP);
			sceGuScissor(left, top, (left + c.w), (top + c.h));
			draw_tiles(world);
			sceGuScissor(0, 0, PLAYFIELD_W, PLAYFIELD_H);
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

// Black columns that open or close from left to right.
void StageView::draw_fade(const World &world) const {
	constexpr int CELS = 9;
	constexpr int FADE_IN = 0xF1;
	constexpr int FADE_OUT = 0xCF;
	constexpr int ROWS = (PLAYFIELD_H / TILE_SIZE);
	int first;
	int frame;
	switch (world.phase) {
	case Phase::ENTERING: first = FADE_IN; frame = (world.phase_frame / 2); break;
	case Phase::LEAVING: first = FADE_OUT; frame = (world.phase_frame / 2); break;
	case Phase::FINISHED: first = FADE_OUT; frame = 100; break;
	default: return;
	}
	auto *v = cell_vertices(ROWS * TILES_X);
	int count = 0;
	for (int x = 0; x < TILES_X; x++) {
		int cel = (frame - (x / 2));
		cel = ((cel < 0) ? 0 : ((cel >= CELS) ? (CELS - 1) : cel));
		for (int y = 0; y < ROWS; y++) {
			set_cell(
				&v[count * 2], *font, (first + cel),
				(PLAYFIELD_LEFT + (x * TILE_SIZE)), (PLAYFIELD_TOP + (y * TILE_SIZE))
			);
			count++;
		}
	}
	use_sheet(*font, SOLID_BLACK);
	draw_cells(v, count);
}

void StageView::draw(const World &world, void *screen_buffer) {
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
	draw_tiles(world);
	draw_commands(world);
	draw_fade(world);
	sceGuDisable(GU_ALPHA_TEST);

	set_target(screen_buffer, layout::SCREEN_W, layout::SCREEN_H);
	draw_scaled_playfield(world.shake);
	sceGuDisable(GU_TEXTURE_2D);
}
