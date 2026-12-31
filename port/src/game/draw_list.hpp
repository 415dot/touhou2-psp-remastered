#pragma once

#include <cstdint>

// What to draw on top of the background, in order. Coordinates are the
// original's screen coordinates.
struct DrawCommand {
	enum Kind : uint8_t {
		SPRITE,     // value: sprite number
		SILHOUETTE, // value: sprite number
		ZOOMED,     // value: sprite number, w: zoom factor
		SMALL,      // value: SmallSprite
		BOX,        // w, h
		VEIL,       // w, h, rgba: a see-through box
		LIGHT,      // value: EffectPicture, rgba, angle; adds to what is below
		TINT,       // the same, but covers what is below
		BOMB_PICTURE, // rgba
		FACE,       // value: face number
		HEALTH_RING, // x, y: center, w: half its size, h: how much is left, rgba
	};
	Kind kind;
	uint8_t color;
	uint16_t value;
	// Of the top left corner. LIGHT and TINT: of the center, in subpixels, and
	// their size is in subpixels, too. HEALTH_RING: the same.
	int16_t x, y, w, h;
	// Subpixels that this moved since the previous frame. Lets the screen show
	// the places in between.
	int16_t dx = 0, dy = 0;
	uint32_t rgba = 0; // 0xAABBGGRR
	uint16_t angle = 0; // 65536 is a full turn
};

// The port's own pictures for effects, see tools/art/make_assets.py.
enum EffectPicture : uint8_t {
	EFFECT_GLOW, EFFECT_RING, EFFECT_DISC, EFFECT_STAR, EFFECT_STREAK,
	EFFECT_CIRCLE, EFFECT_YINYANG,
	EFFECT_BAND, EFFECT_BAND_EDGES, // the lower right quarter of a ring
	EFFECT_COGWHEEL, EFFECT_BLADES, EFFECT_CRYSTALS, EFFECT_STARS, // behind bosses
	EFFECT_MOON, EFFECT_EYE,
	EFFECT_LINE, // pieces of it join without a gap
	EFFECT_PICTURES
};

constexpr uint32_t rgba(uint32_t rgb, int alpha) {
	return (
		(uint32_t((alpha < 0) ? 0 : ((alpha > 255) ? 255 : alpha)) << 24) |
		((rgb & 0xFF) << 16) | (rgb & 0xFF00) | (rgb >> 16)
	);
}

// One-coloured 8x8 pictures, in the order the converter stores them.
enum SmallSprite : uint8_t {
	SMALL_PELLET = 0,
	SMALL_SPARK = 1,
	SMALL_BOMB_PARTICLE = 9,
	SMALL_BOMB_CIRCLE = 13,
	SMALL_NUMERAL = 14,
	SMALL_TIMES = 24,
	SMALL_COUNT = 27,
};

class DrawList {
public:
	static constexpr int CAPACITY = 2048;

	const DrawCommand *begin() const { return commands; }
	const DrawCommand *end() const { return (commands + count_); }
	int count() const { return count_; }
	void truncate(int count) {
		count_ = count;
		still();
	}

	// How far the things that are added next moved, in subpixels. Jumps are
	// not shown as movement.
	void moving(int dx, int dy) {
		constexpr int JUMP = (24 * 16);
		const bool jumps = (
			(dx < -JUMP) || (dx > JUMP) || (dy < -JUMP) || (dy > JUMP)
		);
		dx_ = (jumps ? 0 : dx);
		dy_ = (jumps ? 0 : dy);
	}
	void still() { dx_ = dy_ = 0; }

	void sprite(int x, int y, int sprite) {
		add({ DrawCommand::SPRITE, 0, uint16_t(sprite), int16_t(x), int16_t(y), 0, 0 });
	}
	void silhouette(int x, int y, int sprite, int color) {
		add({
			DrawCommand::SILHOUETTE, uint8_t(color), uint16_t(sprite),
			int16_t(x), int16_t(y), 0, 0
		});
	}
	void zoomed(int x, int y, int sprite, int zoom) {
		add({
			DrawCommand::ZOOMED, 0, uint16_t(sprite),
			int16_t(x), int16_t(y), int16_t(zoom), 0
		});
	}
	void small(int x, int y, int sprite, int color) {
		add({
			DrawCommand::SMALL, uint8_t(color), uint16_t(sprite),
			int16_t(x), int16_t(y), 0, 0
		});
	}
	void box(int x, int y, int w, int h, int color) {
		add({
			DrawCommand::BOX, uint8_t(color), 0,
			int16_t(x), int16_t(y), int16_t(w), int16_t(h)
		});
	}
	void veil(int x, int y, int w, int h, uint32_t rgba) {
		add({
			DrawCommand::VEIL, 0, 0,
			int16_t(x), int16_t(y), int16_t(w), int16_t(h), 0, 0, rgba, 0
		});
	}
	// These take the center and the size in pixels.
	void light(
		EffectPicture picture, float x, float y, float w, float h, uint32_t rgba,
		int angle = 0
	) {
		add_effect(DrawCommand::LIGHT, picture, x, y, w, h, rgba, angle);
	}
	void tint(
		EffectPicture picture, float x, float y, float w, float h, uint32_t rgba,
		int angle = 0
	) {
		add_effect(DrawCommand::TINT, picture, x, y, w, h, rgba, angle);
	}
	void bomb_picture(int x, int y, uint32_t rgba, uint8_t which = 0) {
		add({
			DrawCommand::BOMB_PICTURE, 0, which, int16_t(x), int16_t(y), 0, 0, 0, 0,
			rgba, 0
		});
	}
	static constexpr int RING_FULL = 16384;
	// [size] is in pixels, [left] goes from 0 to 1.
	void health_ring(float x, float y, float size, float left, int alpha) {
		add({
			DrawCommand::HEALTH_RING, 0, 0, int16_t(x * 16), int16_t(y * 16),
			int16_t(size * 8), int16_t(left * RING_FULL), 0, 0,
			rgba(0xFFFFFF, alpha), 0
		});
	}
	void face(int x, int y, int face) {
		add({ DrawCommand::FACE, 0, uint16_t(face), int16_t(x), int16_t(y), 0, 0 });
	}

private:
	void add(DrawCommand command) {
		if (count_ < CAPACITY) {
			command.dx = dx_;
			command.dy = dy_;
			commands[count_++] = command;
		}
	}
	void add_effect(
		DrawCommand::Kind kind, EffectPicture picture, float x, float y, float w,
		float h, uint32_t rgba, int angle
	) {
		constexpr float LIMIT = 2000;
		if (
			!(rgba >> 24) || (w < 1) || (h < 1) || (w > LIMIT) || (h > LIMIT) ||
			(x < -LIMIT) || (x > LIMIT) || (y < -LIMIT) || (y > LIMIT)
		) {
			return;
		}
		add({
			kind, 0, picture, int16_t(x * 16), int16_t(y * 16), int16_t(w * 16),
			int16_t(h * 16), 0, 0, rgba, uint16_t(angle)
		});
	}

	DrawCommand commands[CAPACITY];
	int count_ = 0;
	int16_t dx_ = 0;
	int16_t dy_ = 0;
};
