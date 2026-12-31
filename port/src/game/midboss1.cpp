#include <initializer_list>

#include "world.hpp"

namespace {

constexpr int HP = 300;

}

constexpr int RIKA_HP = 2260;

float World::boss_health() const {
	if (boss.defeated) {
		return 0;
	}
	const int hp = (boss_active ? RIKA_HP : HP);
	const int left = (hp - boss.damage);
	return ((left < 0) ? 0 : (float(left) / hp));
}

void World::boss_draw_circle(int center_x, int center_y) {
	constexpr int FRAMES_TO_APPEAR = 40;
	if (boss.circle_frame < 10000) {
		boss.circle_frame++;
	}
	const int n = boss.circle_frame;
	const float grown = ((n < FRAMES_TO_APPEAR) ? (float(n) / FRAMES_TO_APPEAR) : 1);
	const float breath = ((sin256((stage_frame * 2) & 0xFF) * 6) / 256);
	const float size = ((330 - (130 * grown)) + breath);
	const int turn = int(stage_frame * 180);
	draw.tint(
		EFFECT_GLOW, center_x, center_y, (size * 1.3f), (size * 1.3f),
		rgba(0x300020, int(110 * grown))
	);
	draw.tint(
		EFFECT_CIRCLE, center_x, center_y, size, size, rgba(0x901030, int(170 * grown)),
		turn
	);
	draw.light(
		EFFECT_CIRCLE, center_x, center_y, (size * 0.96f), (size * 0.96f),
		rgba(0xFFB860, int(120 * grown)), -turn
	);

	// What is left of its health. Fills up while the circle appears, and then
	// empties clockwise from the top.
	// The midboss is close to the top of the screen, where a larger one would be
	// cut off.
	const float ring = (boss_active ? 148 : 108);
	const float ring_line = (ring * 0.465f); // from the center to the line
	draw.health_ring(
		center_x, center_y, ring, (boss_health() * grown), int(255 * grown)
	);
	if (boss_active) {
		// Where Rika changes her attack.
		for (const int damage : { 700, 1400 }) {
			const float angle = ((damage * 6.2831853f) / RIKA_HP);
			const float x = (center_x + (ring_line * __builtin_sinf(angle)));
			const float y = (center_y - (ring_line * __builtin_cosf(angle)));
			// A line across the ring. Dots would look like bullets.
			draw.tint(
				EFFECT_STREAK, x, y, 18, 7, rgba(0xFFF050, int(255 * grown)),
				int(((damage * 65536) / RIKA_HP) + (65536 / 4))
			);
		}
	}
}

void World::midboss_update() {
	constexpr int W = 64;
	constexpr int H = 96;
	constexpr int PROGRESS_LEAVE = 0xB8;

	boss.frame++;
	if (boss.frame == 1) {
		boss.x = (PLAYFIELD_CENTER_X - (W / 2));
		boss.y = -16;
		boss.damage = 0;
		boss.sprite = SPRITE_MIDBOSS_1;
		sky_frame = 1;
		return;
	}
	if (boss.frame < 18) {
		boss.y += 2;
		draw.moving(0, (2 * 16));
		draw.sprite(boss.x, boss.y, boss.sprite);
		draw.still();
		return;
	}
	boss.sprite = (SPRITE_MIDBOSS_1 + (scroll_line & 1));

	if (boss.defeated) {
		const int n = boss.explosion_frame++;
		sparks_add((boss.x + 32), (boss.y + 48), 60, 1, false);
		if (boss.explosion_frame == 64) {
			sparks_add((boss.x + 32), (boss.y + 48), 128, 48, true);
			effects.boss_bursts((boss.x + 32), (boss.y + 48));
			shake = 4;
			boss = {};
			midboss_active = false;
			return;
		}
		if (!(boss.explosion_frame & 3)) {
			boss.y++;
		}
		if (!(n & 3)) {
			effects.boss_burns((boss.x + 32), (boss.y + 48));
		}
		if (n < 40) {
			draw.sprite(boss.x, boss.y, boss.sprite);
		}
		return;
	}
	boss_draw_circle((boss.x + (W / 2)), (boss.y + (H / 2)));

	const int bullet_x = (boss.x + 28);
	const int bullet_y = (boss.y + 88);
	const int cycle = (boss.frame & 0x7F);
	if ((cycle == 0) || (cycle == 96)) {
		pellets_add(bullet_x, bullet_y, 0, BULLETS_4_WIDE_AIMED, 50);
	} else if (cycle == 48) {
		pellets_add(bullet_x, bullet_y, 0, BULLETS_3_MEDIUM_AIMED, 30);
	}
	if (!(scroll_line & 15)) {
		// It leaves a trail on the ground.
		const int vram_y = ((48 + scroll_line) % SCREEN_ROLL_H);
		for (int i = 0; i < 4; i++) {
			set_tile((boss.x + (i * TILE_SIZE)), vram_y, (60 + i));
		}
	}

	const int damage = hits(boss.x, boss.y, W, H);
	if (damage) {
		boss.damage += damage;
		// Quirk: the position in video memory counts here, so there are times
		// when the midboss can't be defeated.
		const int vram_y = ((boss.y + scroll_line) % SCREEN_ROLL_H);
		if ((boss.damage > HP) && (vram_y < 304)) {
			sounds.play(SOUND_MISS);
			score_delta += 10000;
			boss.defeated = true;
		} else {
			sounds.play(SOUND_ENEMY_HIT);
			draw.silhouette(boss.x, boss.y, SPRITE_MIDBOSS_1, COLOR_WHITE);
		}
	} else if ((progress >= PROGRESS_LEAVE) && (boss.y <= 304)) {
		sounds.play(SOUND_MISS);
		boss.defeated = true;
	} else {
		draw.sprite(boss.x, boss.y, boss.sprite);
	}
}
