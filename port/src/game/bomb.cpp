#include "world.hpp"

namespace {

constexpr int CIRCLE_X = (PLAYFIELD_CENTER_X - 4);
constexpr int CIRCLE_Y = (PLAYFIELD_TOP + (PLAYFIELD_H / 2) - 4);
constexpr int COLOR_BLOCKS = 3;
constexpr int COLOR_BACKGROUND = 11;
constexpr Palette::Color GREY = { 160, 160, 160 };
constexpr Palette::Color WHITE = { 255, 255, 255 };

}

void World::bomb_start() {
	if (bomb.active || !player.bombs) {
		return;
	}
	player.bombs--;
	player.invincible_through_bomb = true;
	stage_bombs++;
	bomb.active = true;
	bomb.opening = true;
	bomb.frame = 0;
	sounds.play(SOUND_BOMB);
	bullets_clear();
}

void World::bomb_update() {
	constexpr int CIRCLE_FRAMES = 32;
	if (!bomb.active) {
		return;
	}
	bomb.frame++;
	if (!bomb.opening) {
		if (bomb_reimu_a()) {
			bomb.active = false;
			player.invincible_through_bomb = false;
			player.invincible_frames = 70;
		}
		return;
	}
	if (bomb.frame > CIRCLE_FRAMES) {
		if (bomb.frame == (CIRCLE_FRAMES + 2)) {
			bomb.opening = false;
			bomb.frame = 0;
		}
		return;
	}
	// A shrinking circle of dots.
	const int radius = (256 - (bomb.frame * 8));
	for (int i = 0; i < 64; i++) {
		const Vector v = polar((bomb.frame + (i * 4)), radius);
		const int x = (CIRCLE_X + v.x);
		const int y = (CIRCLE_Y + v.y);
		if ((y > 8) && (y < PLAYFIELD_BOTTOM) && (x > 24) && (x < PLAYFIELD_RIGHT)) {
			draw.small(x, y, SMALL_BOMB_CIRCLE, COLOR_WHITE);
		}
	}
}

// Returns true at the end of the bomb.
bool World::bomb_reimu_a() {
	constexpr int FRAME_FILLED = 32;
	constexpr int FRAME_PICTURE = 64;
	constexpr int FRAME_FLASH = 86;
	constexpr int FRAME_BACK = 136;
	constexpr int FRAME_END = 156;
	const int frame = bomb.frame;

	if (frame == 1) {
		bomb.color_0_before = palette.colors[0];
		bomb.color_3_before = palette.colors[COLOR_BLOCKS];
		palette.colors[COLOR_BLOCKS] = { 64, 16, 64 };
	}
	if (frame < FRAME_FILLED) {
		// The original reads one picture too many here, and shows whatever is
		// in memory behind the last one.
		int picture = ((frame - 1) >> 1);
		if (picture >= BombBlocks::COUNT) {
			picture = (BombBlocks::COUNT - 1);
		}
		const auto &rows = data.bomb_blocks->rows[picture];
		constexpr int CELLS = 24;
		for (int y = 0; y < (PLAYFIELD_H / TILE_SIZE); y++) {
			const uint32_t bits = (
				(rows[y][0] << 16) | (rows[y][1] << 8) | rows[y][2]
			);
			for (int x = 0; x < CELLS; x++) {
				const int start = x;
				while ((x < CELLS) && (bits & (1 << (CELLS - 1 - x)))) {
					x++;
				}
				if (x > start) {
					draw.box(
						(PLAYFIELD_LEFT + (start * TILE_SIZE)),
						(PLAYFIELD_TOP + (y * TILE_SIZE)),
						((x - start) * TILE_SIZE), TILE_SIZE, COLOR_BLOCKS
					);
				}
			}
		}
		return false;
	}
	const auto fill = [&](int color) {
		draw.box(PLAYFIELD_LEFT, PLAYFIELD_TOP, PLAYFIELD_W, PLAYFIELD_H, color);
	};
	if (frame == FRAME_FILLED) {
		palette.colors[COLOR_BLOCKS] = bomb.color_3_before;
		palette.colors[0] = { 128, 0, 128 };
		fill(0);
		return false;
	}
	if (frame < FRAME_BACK) {
		fill((frame > FRAME_PICTURE) ? COLOR_BACKGROUND : 0);
		if (frame <= FRAME_PICTURE) {
			const uint8_t fading = (256 - (frame * 4));
			palette.colors[0] = { fading, 0, fading };
			if (frame == FRAME_PICTURE) {
				palette.tone = 200;
				palette.colors[0] = WHITE;
			}
		} else {
			sparks_add(212, 190, 50, 1, false);
			if (frame == 70) {
				palette.tone = Palette::TONE_NORMAL;
			} else {
				draw.bomb_picture(112, 90);
			}
			if (frame >= FRAME_FLASH) {
				palette.colors[0] = (((frame % 3) == 0) ? GREY : WHITE);
				palette.tone = ((frame * 2) - 72);
				if (frame > 111) {
					slowdown = 2;
				}
			}
		}
		if (frame < FRAME_FLASH) {
			for (int i = 0; i < 2; i++) {
				auto &particle = bomb.particles[((frame & 15) * 2) + i];
				const int x = ((random.next16() % PLAYFIELD_W) + PLAYFIELD_LEFT);
				const int y = ((random.next16() % PLAYFIELD_H) + PLAYFIELD_TOP);
				particle = { int16_t(x & ~7), int16_t(y), 1 };
			}
			for (int i = 0; i < 32; i++) {
				auto &particle = bomb.particles[i];
				if (!particle.age) {
					continue;
				}
				if ((frame & 3) == (i & 3)) {
					particle.age++;
					if (particle.age >= 5) {
						particle.age = 0;
						continue;
					}
				}
				draw.small(
					particle.x, particle.y,
					(SMALL_BOMB_PARTICLE + particle.age - 1), COLOR_WHITE
				);
			}
			if (!(frame & 3)) {
				sounds.play(SOUND_BOMB_PARTICLES);
			}
		} else if (frame == FRAME_FLASH) {
			sounds.play(SOUND_BOMB_FLASH);
			for (auto &particle : bomb.particles) {
				particle.age = 0;
			}
		}
		return false;
	}
	if (frame == FRAME_BACK) {
		palette.colors[0] = bomb.color_0_before;
		sounds.play(SOUND_BOMB_END);
		slowdown = 1;
		palette.tone = 200;
		bullets_clear();
	} else if (frame < FRAME_END) {
		palette.tone = (200 - ((5 * frame) - 680));
	} else {
		palette.tone = Palette::TONE_NORMAL;
		return true;
	}
	return false;
}
