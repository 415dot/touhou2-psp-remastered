#include "world.hpp"

namespace {

constexpr int SIZE = 64;
constexpr int SECOND_PROGRESS = 0x660;
constexpr int EXPLOSION_FRAMES = 64;
constexpr uint8_t GROUP_4_WIDE = 0x0F;
constexpr uint8_t GROUP_5_MEDIUM = 0x14;
constexpr int LASER_SPRITE_BEAM = 0x6F;

}

void World::stage4_midboss_explode() {
	if ((boss.frame % 24) == 0) {
		sparks_add((boss.x + 32), (boss.y + 32), 128, 24, true);
		effects.boss_burns((boss.x + 32), (boss.y + 32));
	}
	const int sprite = (SPRITE_EXPLOSION + (midboss4.kill_frame / 8));
	midboss4.kill_frame++;
	if (midboss4.kill_frame >= EXPLOSION_FRAMES) {
		effects.boss_bursts((boss.x + 32), (boss.y + 32));
		shake = 4;
		midboss4.kill_frame = 0;
		boss.frame = 0;
		boss.defeated = false;
		midboss4.active_flag = false;
		midboss4.dir = -1;
		midboss_progress = ((midboss_progress == SECOND_PROGRESS) ? -1 : SECOND_PROGRESS);
		midboss_active = false;
		return;
	}
	draw.zoomed(boss.x, boss.y, sprite, 2);
}

void World::stage4_midboss_update() {
	homing_x = (boss.x + 24);
	homing_y = (boss.y + 24);
	boss.frame++;
	if (boss.frame == 1) {
		const bool first = (midboss4.dir == 0);
		boss.x = boss.x_before = (
			first ? (PLAYFIELD_LEFT + 32) : (PLAYFIELD_RIGHT - 32 - SIZE)
		);
		boss.y = boss.y_before = (PLAYFIELD_TOP - 32);
		boss.sprite = (first ? (SPRITE_MIDBOSS_4 + 2) : (SPRITE_MIDBOSS_4 + 1));
		boss.damage = 0;
		boss.defeated = false;
		boss.ring_frame = 0;
		midboss4.phase = 0;
		midboss4.dir = (first ? 1 : -1);
		midboss4.passes = 0;
		midboss4.attack = 0;
		midboss4.kill_frame = 0;
		midboss4.active_flag = true;
		return;
	}

	const int fire_y = (boss.y + 48);
	const int fire_x = (boss.x + 28 + (midboss4.dir * 16));
	if (boss.defeated) {
		stage4_midboss_explode();
		return;
	}

	if (midboss4.phase == 0) {
		boss.x += (midboss4.dir * 8);
		boss.y += 2;
		if (!(boss.frame & 7)) {
			sounds.play(SOUND_LASER);
			pellets_add(fire_x, fire_y, 0x40, BULLETS_1, 80);
		}
		if (boss.frame >= 32) {
			midboss4.phase = 1;
			boss.frame = 2;
			boss.sprite = SPRITE_MIDBOSS_4;
			midboss4.dir = -midboss4.dir;
			midboss4.attack = (random.next8() % 5);
		}
	} else if ((midboss4.phase == 1) && (boss.frame > 50)) {
		boss.sprite = (
			(midboss4.dir < 0) ? (SPRITE_MIDBOSS_4 + 1) : (SPRITE_MIDBOSS_4 + 2)
		);
		boss.x += (midboss4.dir * 4);
		switch (midboss4.attack) {
		case 0:
			if ((boss.frame % 16) == 0) {
				sounds.play(SOUND_ENEMY_KILLED);
				pellets_add(fire_x, (PLAYFIELD_TOP + 80), 0x40, BULLETS_1, 80);
			}
			break;
		case 1:
			if ((boss.frame % 16) == 0) {
				sounds.play(SOUND_ENEMY_KILLED);
				const uint8_t group = (
					(rank == Rank::EASY) ? GROUP_4_WIDE : GROUP_5_MEDIUM
				);
				pellets_add(
					fire_x, (PLAYFIELD_TOP + 80), 0x40, group, (boss.frame - 20)
				);
			}
			break;
		case 2:
			if ((boss.frame % 8) == 0) {
				bullets_add(
					fire_x, (PLAYFIELD_TOP + 80), 0x40, MOTION_CHASE, 8,
					SPRITE_BULLET_BEIGE
				);
			}
			break;
		case 3: {
			const int period = (16 - (int(rank) * 2));
			if ((boss.frame % period) == 0) {
				lasers_add(fire_x, 80, 0x10, 6, LASER_SPRITE_BEAM);
			}
			break;
		}
		case 4:
			if ((boss.frame % 16) == 0) {
				sounds.play(SOUND_LASER);
				for (int i = 0; i < 4; i++) {
					const uint8_t angle = uint8_t((random.next8() & 0x3F) + 0x20);
					pellets_add(fire_x, fire_y, angle, BULLETS_1, 70);
				}
			}
			break;
		}

		if (midboss4.passes < 12) {
			if (boss.frame >= 114) {
				boss.frame = 2;
				boss.sprite = SPRITE_MIDBOSS_4;
				midboss4.dir = -midboss4.dir;
				midboss4.attack = (random.next8() % 5);
				midboss4.passes++;
			}
		} else if ((boss.x <= 0) || (boss.x >= 384)) {
			boss.frame = 0;
			midboss4.dir = -1;
			midboss_progress = ((midboss_progress == SECOND_PROGRESS) ? -1 : SECOND_PROGRESS);
			midboss4.active_flag = false;
			midboss_active = false;
			return;
		}
	}

	draw.moving(
		((boss.x - boss.x_before) * SUBPIXELS), ((boss.y - boss.y_before) * SUBPIXELS)
	);
	boss.x_before = boss.x;
	boss.y_before = boss.y;
	const int center_x = (boss.x + (SIZE / 2));
	const int center_y = (boss.y + (SIZE / 2));
	boss_draw_health(center_x, center_y);

	const int damage = hits((boss.x + 8), boss.y, 48, 48);
	if (damage) {
		boss.damage += damage;
		// Quirk: the position in video memory counts here, like in Stages 1-2.
		const int vram_y = ((boss.y + scroll_line) % SCREEN_ROLL_H);
		if (
			(boss.damage >= STAGE_RULES[3].midboss_hp) && (vram_y > 96) && (vram_y < 336)
		) {
			sounds.play(SOUND_MISS);
			boss.defeated = true;
			score_delta += 50000;
			const ItemType drop = (
				(midboss_progress == SECOND_PROGRESS) ? ItemType::EXTRA_LIFE : ItemType::BOMB
			);
			items_add((boss.x + 24), boss.y, drop);
		} else {
			sounds.play(SOUND_ENEMY_HIT);
			draw.silhouette(boss.x, boss.y, boss.sprite, COLOR_WHITE);
		}
	} else {
		draw.sprite(boss.x, boss.y, boss.sprite);
	}
	draw.still();
}
