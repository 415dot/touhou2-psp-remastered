#include "world.hpp"

void World::sky_update() {
	switch (data.number) {
	case 0: stage1_sky_update(); break;
	case 1: stage2_sky_update(); break;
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

// It rains from the start. Lightning comes with the midboss.
void World::stage2_sky_update() {
	sky_frame++;
	spark_accel_x = -1;
	if (!(sky_frame & 1)) {
		petals_add();
	}
	petals_update(true);
	lightning_update();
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
