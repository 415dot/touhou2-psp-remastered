#include "world.hpp"

void World::sky_update() {
	switch (data.number) {
	case 0: stage1_sky_update(); break;
	case 1: stage2_sky_update(); break;
	case 2: stage3_sky_update(); break;
	}
}

// From the midboss on, Stage 1 turns darker and more violet. Then petals start
// to fall and lightning strikes.
void World::stage1_sky_update() {
	constexpr int COLOR_PETAL = 8;
	if (sky_frame == 0) {
		return;
	}
	if (lightning_frame == 0) {
		const int n = sky_frame++;
		const uint8_t red = (160 - (n / 16));
		palette.colors[COLOR_PETAL] = {
			176, uint8_t(144 + (n / 16)), uint8_t(144 + (n / 8))
		};
		palette.colors[13] = { red, red, uint8_t(255 - (n / 4)) };
		if (red <= 128) {
			palette.colors[14] = { 224, 192, 176 };
			spark_accel_x = -1;
			lightning_frame = 1;
			lightning_at = 100;
		}
		return;
	}

	sky_frame++;
	if ((sky_frame % 3) == 0) {
		petals_add();
	}
	petals_update(false);
	lightning_update();
}

// Lightning comes with the midboss.
void World::stage2_sky_update() {
	sky_frame++;
	spark_accel_x = -1;
	if (!(sky_frame & 1)) {
		petals_add();
	}
	petals_update(true);
	lightning_update();
}

// Genmukai's background cycles through red, green, blue and magenta with an
// expanding ring of 64 lights after a brief slowdown flash.
void World::stage3_sky_update() {
	constexpr int CENTER_X = 224;
	constexpr int CENTER_Y = 200;
	sky_frame++;
	if (sky_frame < 0xA8) {
		return;
	}
	if (sky_frame == 0xA8) {
		sounds.play(SOUND_BOSS_EXPLOSION);
	} else if (sky_frame < 0xC8) {
		// One soft flash instead of the original flicker.
		if (sky_frame <= 0xB4) {
			palette.tone = (Palette::TONE_NORMAL + ((0xB4 - sky_frame) * 5));
		}
		shake = 2.5f;
		slowdown = 3;
		sky_ring_radius = 0;
		sky_ring_angle = 0;
	} else if (sky_frame < 0x190) {
		if (sky_frame == 0xC8) {
			slowdown = 1;
			palette.tone = Palette::TONE_NORMAL;
		}
		palette.colors[0] = { uint8_t(200 - (sky_frame >> 1)), 0, 0 };
		sky_ring_radius = (sky_frame - 0xC8);
		sky_ring_angle++;
	} else if (sky_frame < 0x258) {
		palette.colors[0] = { 0, uint8_t(44 - (sky_frame >> 1)), 0 };
		sky_ring_radius = (sky_frame - 0x190);
		sky_ring_angle--;
	} else if (sky_frame < 0x320) {
		palette.colors[0] = { 0, 0, uint8_t(144 - (sky_frame >> 1)) };
		sky_ring_radius = (sky_frame - 0x258);
		sky_ring_angle++;
	} else if (sky_frame < 0x3E8) {
		const uint8_t v = uint8_t(244 - (sky_frame >> 1));
		palette.colors[0] = { v, 0, v };
		sky_ring_radius = (sky_frame - 0x320);
		sky_ring_angle--;
	} else {
		sky_frame = 0xC8;
	}

	if (sky_frame > 0xA8) {
		for (int i = 0; i < 64; i++) {
			const uint8_t angle = (sky_ring_angle + (i * 4));
			const int x = (CENTER_X + ((sky_ring_radius * cos256(angle)) >> 8));
			const int y = (CENTER_Y + ((sky_ring_radius * sin256(angle)) >> 8));
			if (
				(x >= PLAYFIELD_LEFT) && (x < PLAYFIELD_RIGHT) &&
				(y >= PLAYFIELD_TOP) && (y < PLAYFIELD_BOTTOM)
			) {
				draw.light(EFFECT_DISC, x, y, 4, 4, rgba(0xC8B8FF, 150));
			}
		}
	}
}

void World::petals_add() {
	for (auto &petal : petals) {
		if (petal.slot == Slot::FREE) {
			petal.slot = Slot::ALIVE;
			petal.x = ((random.next16() % 640) + 48);
			petal.y = PLAYFIELD_TOP;
			petal.speed = (3 + (random.next8() & 3));
			break;
		}
	}
}

void World::petals_update(bool rain) {
	for (auto &petal : petals) {
		if (petal.slot != Slot::ALIVE) {
			continue;
		}
		petal.x -= petal.speed;
		petal.y += petal.speed;
		if (petal.x < PLAYFIELD_LEFT) {
			petal.slot = Slot::REMOVED;
		} else if ((petal.y < PLAYFIELD_BOTTOM) && (petal.x < PLAYFIELD_RIGHT)) {
			draw.moving((-petal.speed * 16), (petal.speed * 16));
			if (rain) {
				draw.light(
					EFFECT_STREAK, petal.x, petal.y, (10 + (petal.speed * 4)), 4,
					rgba(0xB090FF, 150), 0x6000
				);
				continue;
			}
			draw.tint(
				EFFECT_DISC, petal.x, petal.y, (4 + petal.speed), 4,
				rgba(0xFFC8DC, 220), ((petal.y + petal.speed) << 9)
			);
		}
	}
	draw.still();
}

void World::lightning_update() {
	if (lightning_frame == 0) {
		return;
	}
	lightning_frame++;
	if ((lightning_frame >= lightning_at) && (lightning_frame < (lightning_at + 8))) {
		// One soft flash instead of flickering.
		palette.tone = (140 - ((lightning_frame - lightning_at) * 6));
		if (lightning_frame == (lightning_at + 7)) {
			palette.tone = Palette::TONE_NORMAL;
			lightning_at += ((random.next16() & 0x3FF) + 20);
		}
	}
}
