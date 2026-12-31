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
		BOMB_PICTURE,
		TILES,      // the background again, within w and h
		FACE,       // value: face number
	};
	Kind kind;
	uint8_t color;
	uint16_t value;
	int16_t x, y, w, h;
};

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
	static constexpr int CAPACITY = 1536;

	const DrawCommand *begin() const { return commands; }
	const DrawCommand *end() const { return (commands + count_); }
	int count() const { return count_; }
	void truncate(int count) { count_ = count; }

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
	void bomb_picture(int x, int y) {
		add({ DrawCommand::BOMB_PICTURE, 0, 0, int16_t(x), int16_t(y), 0, 0 });
	}
	void tiles(int x, int y, int w, int h) {
		add({
			DrawCommand::TILES, 0, 0,
			int16_t(x), int16_t(y), int16_t(w), int16_t(h)
		});
	}
	void face(int x, int y, int face) {
		add({ DrawCommand::FACE, 0, uint16_t(face), int16_t(x), int16_t(y), 0, 0 });
	}

private:
	void add(const DrawCommand &command) {
		if (count_ < CAPACITY) {
			commands[count_++] = command;
		}
	}

	DrawCommand commands[CAPACITY];
	int count_ = 0;
};
