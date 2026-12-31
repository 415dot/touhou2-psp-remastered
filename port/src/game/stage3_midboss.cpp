#include "world.hpp"

namespace {

constexpr int SIZE_W = 64;
constexpr int SIZE_H = 32;
constexpr int HIT_X = 12;
constexpr int HIT_W = 40;
constexpr int HIT_H = 30;
constexpr int FRAME_FIGHT = 128;
constexpr int MAX_LOOPS = 4;
constexpr int EXPLOSION_FRAMES = 48;
constexpr float HEALTH_RING_SIZE = 88;
constexpr uint8_t GROUP_2_MEDIUM = 0x02;

}

void World::stage3_midboss_explode(int i) {
	Midboss3::Unit &u = midboss3.units[i];
	const int center_x = (u.x + (SIZE_W / 2));
	const int center_y = (u.y + (SIZE_H / 2));
	sparks_add(center_x, center_y, 60, 1, false);
	if ((u.kill_frame & 15) == 5) {
		effects.boss_burns(center_x, center_y);
	}
	const int sprite = (SPRITE_EXPLOSION + (u.kill_frame / 6));
	u.kill_frame++;
	if (u.kill_frame >= EXPLOSION_FRAMES) {
		sparks_add(center_x, center_y, 128, 32, true);
		effects.boss_bursts(center_x, center_y);
		shake = 4;
		u.kill_frame = 0;
		u.state = Midboss3::State::REMOVED;
		return;
	}
	draw.sprite(u.x, u.y, sprite);
	draw.sprite((u.x + 32), u.y, sprite);
}

void World::stage3_midboss_attack(int i) {
	Midboss3::Unit &u = midboss3.units[i];
	const int dir = ((i == 0) ? 8 : -8);
	const int top = (u.y + 12);
	const int &frame = boss.frame;

	if (frame < 152) {
		if (frame == 128) {
			midboss3.units[0].angle = 0;
			midboss3.units[1].angle = 0x80;
		}
		if (!(frame & 3)) {
			u.angle += dir;
			pellets_add((u.x + 28), top, u.angle, BULLETS_1, 40);
		}
	} else if (frame < 192) {
		u.x += dir;
		if (!(frame & 7)) {
			u.angle += (dir * 2);
			const uint8_t group = (
				(rank == Rank::EASY) ? GROUP_2_MEDIUM : uint8_t(BULLETS_4_MEDIUM)
			);
			pellets_add((u.x + 28), top, uint8_t(0x80 - u.angle), group, 40);
		}
	} else if (frame < 352) {
		u.y += 2;
		if (u.y >= SCREEN_ROLL_H) {
			u.y -= SCREEN_ROLL_H;
		}
	} else if (frame < 376) {
		if (!(frame & 3)) {
			u.angle -= dir;
			pellets_add((u.x + 28), top, u.angle, BULLETS_1, 50);
		}
	} else if (frame < 416) {
		u.x -= dir;
		if (!(frame & 3)) {
			u.angle -= dir;
			pellets_add((u.x + 28), top, u.angle, BULLETS_1, 50);
		}
	} else if (frame < 576) {
		u.y -= 2;
		if (u.y < 0) {
			u.y += SCREEN_ROLL_H;
		}
		if ((frame % 60) == 0) {
			pellets_add((u.x + 28), top, 0, BULLETS_1_AIMED, 40);
		}
	} else {
		boss.frame = 127;
	}
}

void World::stage3_midboss_update() {
	// Keep boss.x pointed at an active midboss for scripted targeting.
	const int target_idx = (
		(midboss3.units[0].state == Midboss3::State::ALIVE) ? 0 : 1
	);
	boss.x = midboss3.units[target_idx].x;
	boss.y = midboss3.units[target_idx].y;
	homing_x = (boss.x + 24);
	homing_y = (boss.y + 16);

	boss.frame++;
	if (boss.frame == 1) {
		midboss3 = {};
		midboss3.units[0].x = midboss3.units[0].x_before = PLAYFIELD_LEFT;
		midboss3.units[1].x = midboss3.units[1].x_before = (PLAYFIELD_RIGHT - SIZE_W);
		for (int i = 0; i < Midboss3::COUNT; i++) {
			midboss3.units[i].y = midboss3.units[i].y_before = -16;
		}
		return;
	}

	const int sprite = (SPRITE_MIDBOSS_3 + (scroll_line & 3));
	const int hp = STAGE_RULES[2].midboss_hp;
	const bool arriving = (boss.frame < FRAME_FIGHT);
	if (boss.frame == FRAME_FIGHT) {
		midboss3.loops++;
	}

	int removed = 0;
	for (int i = 0; i < Midboss3::COUNT; i++) {
		Midboss3::Unit &u = midboss3.units[i];
		if (u.state == Midboss3::State::KILL_ANIM) {
			stage3_midboss_explode(i);
			continue;
		}
		if (u.state == Midboss3::State::REMOVED) {
			removed++;
			continue;
		}
		if (arriving) {
			u.y += scrolled;
		} else {
			stage3_midboss_attack(i);
		}
		draw.moving(
			((u.x - u.x_before) * SUBPIXELS), ((u.y - u.y_before) * SUBPIXELS)
		);
		u.x_before = u.x;
		u.y_before = u.y;
		const int center_x = (u.x + (SIZE_W / 2));
		const int center_y = (u.y + (SIZE_H / 2));
		const int left = (hp - u.damage);
		const float health = ((left < 0) ? 0 : (float(left) / hp));
		boss_draw_health_at(center_x, center_y, health, u.ring_frame, HEALTH_RING_SIZE, false);

		const int damage = hits((u.x + HIT_X), u.y, HIT_W, HIT_H);
		if (damage) {
			u.damage += damage;
			if (!arriving && (u.damage > hp)) {
				sounds.play(SOUND_MISS);
				score_delta += 20000;
				u.state = Midboss3::State::KILL_ANIM;
			} else {
				sounds.play(SOUND_ENEMY_HIT);
				draw.silhouette(u.x, u.y, sprite, COLOR_WHITE);
			}
		} else {
			draw.sprite(u.x, u.y, sprite);
		}
		if (!arriving && (midboss3.loops >= MAX_LOOPS)) {
			u.state = Midboss3::State::KILL_ANIM;
		}
		draw.still();
	}

	if (removed >= Midboss3::COUNT) {
		boss = {};
		midboss3 = {};
		midboss_active = false;
	}
}
