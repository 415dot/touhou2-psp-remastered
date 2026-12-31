#include "world.hpp"

void World::stage2_midboss_update() {
	constexpr int SIZE = 64;
	constexpr int H_HIT = 58;
	constexpr int FRAME_FIGHT = 320;
	constexpr int FRAME_LEAVE = 1600;
	constexpr int EXPLOSION_FRAMES = 64;

	homing_x = PLAYFIELD_CENTER_X - 8;
	homing_y = (boss.y + 24);
	boss.frame++;
	if (boss.frame == 1) {
		boss.x = (PLAYFIELD_CENTER_X - (SIZE / 2));
		boss.y = (PLAYFIELD_TOP - 32);
		boss.damage = 0;
		lightning_frame = 1;
		lightning_at = 100;
		return;
	}
	boss.sprite = (SPRITE_MIDBOSS_2 + 1 + ((scroll_line >> 1) & 3));
	const bool arriving = (boss.frame < FRAME_FIGHT);
	if (arriving && !(boss.frame & 3)) {
		boss.y++;
		draw.moving(0, 16);
	}
	const int center_x = (boss.x + (SIZE / 2));
	const int center_y = (boss.y + (SIZE / 2));

	if (boss.defeated) {
		const int n = boss.explosion_frame++;
		if ((n < 48) && ((n & 15) == 5)) {
			sparks_add(center_x, center_y, 128, 24, true);
			effects.boss_burns(center_x, center_y);
		}
		if (boss.explosion_frame == EXPLOSION_FRAMES) {
			effects.boss_bursts(center_x, center_y);
			shake = 4;
			boss = {};
			midboss_active = false;
			return;
		}
		if (n < 40) {
			draw.sprite(boss.x, boss.y, boss.sprite);
		}
		return;
	}
	boss_draw_health(center_x, center_y);

	if (!arriving && !(boss.frame & 7) && ((boss.frame % 192) < 64)) {
		bullets_add(
			(boss.x + 28), (boss.y + 32), (boss.frame << 2), MOTION_CHASE, 30,
			SPRITE_BULLET_CURSE
		);
	}
	const int damage = hits(boss.x, boss.y, SIZE, H_HIT);
	if (damage) {
		// Shots do almost nothing until it has arrived.
		boss.damage += (arriving ? 1 : damage);
		// Quirk: the position in video memory counts here, like in Stage 1.
		const int vram_y = ((boss.y + scroll_line) % SCREEN_ROLL_H);
		if (
			!arriving && (boss.damage > STAGE_RULES[1].midboss_hp) && (vram_y < 304)
		) {
			sounds.play(SOUND_MISS);
			score_delta += 20000;
			boss.defeated = true;
		} else {
			sounds.play(SOUND_ENEMY_HIT);
			draw.silhouette(boss.x, boss.y, SPRITE_MIDBOSS_2, COLOR_WHITE);
		}
	} else {
		if (boss.frame > FRAME_LEAVE) {
			boss.defeated = true;
		}
		draw.sprite(boss.x, boss.y, boss.sprite);
	}
	draw.still();
}
