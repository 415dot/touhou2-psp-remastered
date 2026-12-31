#include <cmath>

#include "world.hpp"

namespace {

constexpr int BODY_W = 96;
constexpr int HALF_W = 48;
constexpr int BODY_H = 96;
constexpr int START_X = (PLAYFIELD_LEFT + (PLAYFIELD_W / 2) - HALF_W);
constexpr int START_Y = (PLAYFIELD_TOP + 48);
constexpr int ORB_HP = 110;
constexpr int INVINCIBLE_AFTER_DEFEAT = 200;
constexpr int EXPLOSION_FRAMES = 100;
constexpr int ORB_EXPLOSION_FRAMES = 48;
constexpr int STAR_COLORS[6] = { 10, 12, 13, 13, 12, 10 };
constexpr uint8_t GROUP_2_MEDIUM = 0x02;
constexpr uint8_t GROUP_3_NARROW_AIMED = 0x0A;

}

void World::marisa_start() {
	boss = {};
	marisa = {};
	sprite_bank = SpriteBank::MARISA;
	hide_tiles = true;
	boss.x = boss.x_before = START_X;
	boss.y = boss.y_before = START_Y;
	boss.sprite = SPRITE_MARISA;
	bullet_turns_max = 1;
	bullets_set_stack_multiplier(1);

	for (auto &shot : shots) {
		shot.slot = Slot::FREE;
	}
	marisa.first_attack = true;
	marisa.star_color = 9;
	marisa.star_speed_step = 4;
	marisa.star_init_speed = 24;
	marisa.star_stage_len = 24;
	marisa.drift_sign_1 = 2;
	marisa.drift_sign_2 = 1;
	if (rank == Rank::EASY) {
		marisa.spread_a = 0x18;
		marisa.spread_b = 0x12;
		marisa.rain_group = BULLETS_1;
		marisa.rain_count_max = 2;
	} else {
		marisa.spread_a = 0x17;
		marisa.spread_b = 0x11;
		marisa.rain_group = GROUP_2_MEDIUM;
		marisa.rain_count_max = 4;
	}
}

void World::marisa_stars_add(int x, int y, uint8_t angle) {
	for (auto &star : marisa.stars) {
		if (star.state == 0) {
			star.state = 1;
			star.angle = angle;
			star.x = int16_t(to_subpixels(x));
			star.y = int16_t(to_subpixels(y));
			star.length = 1;
			star.speed = uint8_t(marisa.star_init_speed);
			return;
		}
	}
}

void World::marisa_stars_update() {
	if (stage_frame & 1) {
		const int x = ((random.next16() % 384) + 32);
		const uint8_t angle = uint8_t(((0xE0 - x) / 3) + 0x40);
		marisa_stars_add(x, 16, angle);
	}
	if (!(stage_frame & 0x1F)) {
		marisa.star_color_idx = ((marisa.star_color_idx + 1) % 6);
		marisa.star_color = STAR_COLORS[marisa.star_color_idx];
	}
	const Palette::Color c = palette.colors[marisa.star_color];
	const uint32_t rgb = ((uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) | c.b);
	for (auto &star : marisa.stars) {
		if (star.state == 2) {
			star.state = 0;
			continue;
		}
		if (star.state != 1) {
			continue;
		}
		star.speed = uint8_t(star.speed + marisa.star_speed_step);
		star.angle = uint8_t(star.angle + marisa.star_angle_drift);
		const Vector v = polar(star.angle, star.speed);
		star.x += v.x;
		star.y += v.y;
		const int px = to_pixel(star.x);
		const int py = to_pixel(star.y);
		if ((px >= 0x1A0) || (px <= 0x18) || (py <= 8) || (py >= 0x180)) {
			star.state = 2;
			continue;
		}
		int threshold = (marisa.star_stage_len * 5);
		int len = 5;
		while ((threshold > marisa.star_stage_len) && (star.speed <= threshold)) {
			threshold -= marisa.star_stage_len;
			len--;
		}
		star.length = uint8_t(len);
		const float size = (6 + (len * 3));
		draw.moving(v.x, v.y);
		draw.light(EFFECT_STAR, px, py, size, size, rgba(rgb, (120 + (len * 22))));
	}
	draw.still();
}

void World::marisa_wand_anim() {
	const int f = boss.frame;
	if (f == 50) {
		sounds.play(SOUND_BOMB);
		boss.sprite = (SPRITE_MARISA + 2);
		boss.emblem_frames = 80;
	} else if (f == 100) {
		sounds.play(SOUND_SLASH);
		boss.sprite = (SPRITE_MARISA + 4);
	} else if (f == 108) {
		sounds.play(SOUND_SLASH);
		boss.sprite = (SPRITE_MARISA + 6);
	} else if (f == 116) {
		sounds.play(SOUND_SLASH);
		boss.sprite = (SPRITE_MARISA + 8);
	} else if (f == 130) {
		boss.sprite = SPRITE_MARISA;
	}
}

void World::marisa_wand_anim_at(int start) {
	const int f = boss.frame;
	if (f == start) {
		sounds.play(SOUND_BOMB);
		boss.sprite = (SPRITE_MARISA + 2);
		boss.emblem_frames = 70;
	} else if (f == (start + 30)) {
		boss.sprite = (SPRITE_MARISA + 2);
	} else if (f == (start + 36)) {
		boss.sprite = (SPRITE_MARISA + 4);
	} else if (f == (start + 42)) {
		boss.sprite = (SPRITE_MARISA + 6);
	} else if (f == (start + 50)) {
		boss.sprite = (SPRITE_MARISA + 8);
	} else if (f == (start + 60)) {
		boss.sprite = SPRITE_MARISA;
	}
}

void World::marisa_drift_move() {
	if (boss.frame == 1) {
		return;
	}
	if (boss.frame == 2) {
		marisa.move_dx = (((boss.x + 32) < player.left) ? 1 : -1);
		if (boss.y < 72) {
			marisa.move_dy = 1;
		} else if (boss.y > 108) {
			marisa.move_dy = -1;
		} else {
			marisa.move_dy = (1 - (random.next8() % 3));
		}
	}
	if (boss.frame < 50) {
		boss.x += marisa.move_dx;
		boss.y += marisa.move_dy;
	}
}

void World::marisa_orbs_orbit() {
	for (auto &orb : marisa.orbs) {
		if (orb.state != 0) {
			continue;
		}
		orb.angle = uint8_t(orb.angle + orb.angular_speed);
		orb.x_before = orb.x;
		orb.y_before = orb.y;
		orb.x = (boss.x + 32 + ((orb.radius * cos256(orb.angle)) >> 8));
		orb.y = (boss.y + 32 + ((orb.radius * sin256(orb.angle)) >> 8));
	}
}

void World::marisa_attack_spiral_stream() {
	if (boss.frame < 50) {
		return;
	}
	marisa_wand_anim();
	if (boss.frame == 50) {
		marisa.sweep_angle = 0x18;
	} else if (boss.frame == 130) {
		boss.frame = 0;
		marisa.first_attack = false;
	}
	if ((boss.frame > 100) && ((boss.frame % 3) == 0)) {
		if (marisa.first_attack) {
			pellets_add((boss.x + 36), (boss.y + 64), marisa.sweep_angle, BULLETS_1, 60);
			pellets_add((boss.x + 52), (boss.y + 64), marisa.sweep_angle, BULLETS_1, 60);
		} else {
			pellets_add((boss.x + 44), (boss.y + 64), marisa.sweep_angle, BULLETS_1, 50);
		}
		marisa.sweep_angle += 0x0A;
	}
}

void World::marisa_attack_aimed_spreads() {
	if (boss.frame < 50) {
		return;
	}
	if (boss.frame == 50) {
		sounds.play(SOUND_BOMB);
		boss.sprite = (SPRITE_MARISA + 2);
		boss.emblem_frames = 80;
	}
	if ((boss.frame % 24) == 0) {
		pellets_add((boss.x + 64), (boss.y + 16), 0, marisa.spread_a, 54);
		pellets_add((boss.x + 64), (boss.y + 16), 0, marisa.spread_b, 60);
	}
	if (boss.frame > 192) {
		boss.frame = 0;
		boss.sprite = SPRITE_MARISA;
	}
}

void World::marisa_attack_drift_stars() {
	if (boss.frame < 50) {
		return;
	}
	marisa_wand_anim();
	if (boss.frame == 50) {
		marisa.star_angle = random.next8();
		bullet_drift_angle = marisa.drift_sign_1;
		bullet_drift_speed = 2;
		bullet_drift_frames = 128;
		marisa.drift_sign_1 = -marisa.drift_sign_1;
	} else if (boss.frame == 130) {
		boss.frame = 0;
	}
	if ((boss.frame >= 100) && !(boss.frame & 3)) {
		bullets_add(
			(boss.x + 44), (boss.y + 64), marisa.star_angle,
			MOTION_DRIFT_ANGLE_AND_SPEED, 40, SPRITE_BULLET_STAR
		);
		marisa.star_angle += 0x2B;
	}
}

void World::marisa_attack_summon_orbs() {
	if (boss.frame < 100) {
		return;
	}
	if (boss.frame == 100) {
		sounds.play(SOUND_BOMB);
		boss.sprite = (SPRITE_MARISA + 2);
		boss.emblem_frames = 60;
	} else if (boss.frame == 130) {
		const int cx = (boss.x + 32);
		const int cy = (boss.y + 32);
		for (int i = 0; i < 4; i++) {
			MarisaOrb &orb = marisa.orbs[i];
			orb.state = 0;
			orb.angle = uint8_t(i << 6);
			orb.radius = 8;
			orb.angular_speed = 2;
			orb.x = orb.x_before = cx;
			orb.y = orb.y_before = cy;
			orb.damage = 0;
			orb.hit = false;
			orb.ring_frame = 0;
		}
	} else if (boss.frame == 154) {
		boss.sprite = SPRITE_MARISA;
		boss.frame = 0;
	}
	if (boss.frame > 130) {
		for (auto &orb : marisa.orbs) {
			orb.radius += 2;
		}
	}
}

void World::marisa_attack_pendulum() {
	if (boss.frame < 10) {
		return;
	}
	if (boss.frame == 10) {
		marisa.orbit_dir = (((boss.x + 32) < player.left) ? 1 : -1);
		marisa.orbit_cx = boss.x;
		marisa.orbit_cy = (boss.y + 112);
		marisa.orbit_angle = 0xC0;
	}
	marisa.orbit_angle = uint8_t(marisa.orbit_angle + marisa.orbit_dir);
	boss.x = (marisa.orbit_cx + ((0x70 * cos256(marisa.orbit_angle)) >> 8));
	boss.y = (marisa.orbit_cy + ((0x70 * sin256(marisa.orbit_angle)) >> 8));
	if (!(boss.frame & 0x0F)) {
		const int idx = (random.next8() & 3);
		const MarisaOrb &orb = marisa.orbs[idx];
		if (orb.state == 0) {
			pellets_add((orb.x + 12), (orb.y + 12), 0, BULLETS_1_AIMED, 80);
		}
		if ((marisa.orb_state_sum == 8) && (idx < 1)) {
			pellets_add(
				(boss.x + 64), (boss.y + 16), 0, GROUP_3_NARROW_AIMED, 80
			);
		}
	}
	if (boss.frame >= 266) {
		boss.frame = 0;
	}
}

void World::marisa_attack_orb_ring_pulse() {
	if (boss.frame < 50) {
		return;
	}
	if (boss.frame < 280) {
		for (auto &orb : marisa.orbs) {
			orb.radius++;
		}
	} else if (boss.frame < 510) {
		for (auto &orb : marisa.orbs) {
			orb.radius--;
		}
	} else {
		boss.frame = 0;
		boss.sprite = SPRITE_MARISA;
	}
	marisa_wand_anim_at(0xDC);
	if (boss.frame == 220) {
		marisa.ring_angle = 0;
	}
	const bool vulnerable = (marisa.orb_state_sum == 8);
	if (vulnerable) {
		boss.sprite = (SPRITE_MARISA + 2);
		marisa.ring_angle += 0x0A;
		pellets_add((boss.x + 64), (boss.y + 16), marisa.ring_angle, BULLETS_1, 60);
		if (boss.frame > 270) {
			boss.frame = 0;
			boss.sprite = SPRITE_MARISA;
		}
	} else if ((boss.frame >= 250) && (boss.frame < 270)) {
		marisa.ring_angle += 0x0D;
		if (int(rank) >= (boss.frame & 1)) {
			pellets_add((boss.x + 44), (boss.y + 64), marisa.ring_angle, BULLETS_1, 50);
		}
	}
}

void World::marisa_attack_orb_fan_burst() {
	if (boss.frame == 10) {
		for (auto &orb : marisa.orbs) {
			orb.angular_speed = -3;
		}
	}
	if (marisa.orb_state_sum == 8) {
		boss.sprite = SPRITE_MARISA;
		boss.frame = 0;
		return;
	}
	if (boss.frame < 50) {
		return;
	}
	if (boss.frame == 50) {
		for (auto &orb : marisa.orbs) {
			orb.angular_speed = -4;
		}
		sounds.play(SOUND_BOMB);
		boss.sprite = (SPRITE_MARISA + 2);
		boss.emblem_frames = 70;
	} else if (boss.frame == 100) {
		sounds.play(SOUND_ENEMY_KILLED);
		for (const auto &orb : marisa.orbs) {
			if (orb.state != 0) {
				continue;
			}
			for (int a = -0x40; a < 0x40; a += 0x10) {
				pellets_add(
					(orb.x + 12), (orb.y + 12), uint8_t(orb.angle + a), BULLETS_1, 70
				);
			}
		}
	} else if (boss.frame == 110) {
		sounds.play(SOUND_ENEMY_KILLED);
		for (auto &orb : marisa.orbs) {
			if (orb.state != 0) {
				continue;
			}
			for (int a = -0x46; a < 0x46; a += 0x0C) {
				const int speed = (16 + (random.next8() & 0x1F));
				pellets_add(
					(orb.x + 12), (orb.y + 12), uint8_t(orb.angle + a), BULLETS_1, speed
				);
			}
			orb.state = 1;
		}
	}
}

void World::marisa_attack_orb_spirals() {
	if (boss.frame < 50) {
		return;
	}
	if (boss.frame >= 150) {
		marisa_wand_anim_at(0x78);
	}
	if (boss.frame == 50) {
		sounds.play(SOUND_BOMB);
		boss.sprite = (SPRITE_MARISA + 2);
		boss.emblem_frames = 100;
		marisa.rain_count = 0;
		for (auto &orb : marisa.orbs) {
			orb.shoot_offset = 0;
		}
	} else if (boss.frame == 300) {
		boss.frame = 0;
		for (auto &orb : marisa.orbs) {
			orb.angular_speed = -orb.angular_speed;
		}
		return;
	}
	if ((boss.frame > 70) && ((boss.frame % 5) == 0)) {
		sounds.play(SOUND_SLASH);
		const int speed = ((boss.frame >> 2) + 25);
		for (auto &orb : marisa.orbs) {
			if (orb.state != 0) {
				continue;
			}
			pellets_add(
				(orb.x + 12), (orb.y + 12), uint8_t(orb.angle + orb.shoot_offset),
				BULLETS_1, speed
			);
			orb.shoot_offset = uint8_t(orb.shoot_offset + (orb.angular_speed * 2));
		}
		if ((marisa.orb_state_sum == 8) && !(marisa.rain_count & 1)) {
			pellets_add(
				(boss.x + 44), (boss.y + 44), uint8_t(boss.frame), BULLETS_16_RING, 50
			);
		}
		marisa.rain_count++;
	}
}

void World::marisa_attack_star_rain() {
	if (boss.frame < 50) {
		return;
	}
	if (boss.frame >= 150) {
		marisa_wand_anim_at(0x78);
	}
	if (boss.frame == 50) {
		sounds.play(SOUND_BOMB);
		boss.sprite = (SPRITE_MARISA + 2);
		boss.emblem_frames = 100;
		bullet_drift_angle = marisa.drift_sign_2;
		bullet_drift_speed = 0;
		bullet_drift_frames = 64;
		marisa.drift_sign_2 = -marisa.drift_sign_2;
		for (int i = 0; i < 4; i++) {
			marisa.orbs[i].angular_speed = ((i & 1) ? -2 : 2);
		}
	} else if (boss.frame == 70) {
		for (int i = 0; i < 4; i++) {
			marisa.orbs[i].angular_speed = ((i & 1) ? -3 : 3);
		}
	} else if (boss.frame == 80) {
		for (int i = 0; i < 4; i++) {
			marisa.orbs[i].angular_speed = ((i & 1) ? -4 : 4);
		}
	} else if (boss.frame == 200) {
		for (int i = 0; i < 4; i++) {
			marisa.orbs[i].angular_speed = ((i & 1) ? -2 : 2);
		}
		boss.frame = 0;
		return;
	}
	if ((boss.frame > 70) && ((boss.frame % 14) == 0)) {
		sounds.play(SOUND_SLASH);
		if (boss.frame <= 120) {
			for (const auto &orb : marisa.orbs) {
				if (orb.state == 0) {
					bullets_add(
						(orb.x + 8), (orb.y + 8), 0xC0, MOTION_1, 70, SPRITE_BULLET_STAR
					);
				}
			}
			bullets_add(
				(boss.x + 40), (boss.y + 40), 0xC0, MOTION_1, 70, SPRITE_BULLET_STAR
			);
		} else {
			const int side_x = ((marisa.drift_sign_2 == 1) ? 0x190 : 0x20);
			for (int i = 0; i < marisa.rain_count_max; i++) {
				const uint8_t angle = uint8_t(
					(random.next8() & 7) + (marisa.drift_sign_2 * 16) + 0x40
				);
				const int x1 = (PLAYFIELD_LEFT + (random.next16() % (PLAYFIELD_W - 16)));
				const int s1 = (16 + (random.next8() & 0x1F));
				bullets_add(x1, PLAYFIELD_TOP, angle, MOTION_1, s1, SPRITE_BULLET_STAR);
				const int y2 = (PLAYFIELD_TOP + (random.next16() % 320));
				const int s2 = (16 + (random.next8() & 0x1F));
				bullets_add(side_x, y2, angle, MOTION_1, s2, SPRITE_BULLET_STAR);
			}
		}
		if (marisa.orb_state_sum == 8) {
			for (int i = 0; i < 4; i++) {
				const uint8_t angle = uint8_t((i << 6) + (boss.frame * 2));
				bullets_add(
					(boss.x + 40), (boss.y + 40), angle, MOTION_DRIFT_ANGLE_CHASE,
					70, SPRITE_BULLET_STAR
				);
			}
		}
	}
}

void World::marisa_attack_orb_wave() {
	if (boss.frame == 10) {
		marisa.orbs[0].angular_speed = 3;
		marisa.orbs[2].angular_speed = 3;
		marisa.orbs[1].angular_speed = -2;
		marisa.orbs[3].angular_speed = -2;
	}
	if (boss.frame < 50) {
		return;
	}
	if (boss.frame < 130) {
		marisa.orbs[0].radius += 2;
		marisa.orbs[2].radius += 2;
	} else if ((boss.frame >= 260) && (boss.frame < 340)) {
		marisa.orbs[0].radius -= 2;
		marisa.orbs[2].radius -= 2;
		if (rank != Rank::EASY) {
			marisa.orbs[1].radius++;
			marisa.orbs[3].radius++;
		}
	} else if ((boss.frame >= 340) && (boss.frame < 420)) {
		if (rank != Rank::EASY) {
			marisa.orbs[1].radius--;
			marisa.orbs[3].radius--;
		}
	} else if (boss.frame >= 420) {
		marisa.orbs[0].angular_speed = 2;
		marisa.orbs[2].angular_speed = 2;
		marisa.orbs[1].angular_speed = -2;
		marisa.orbs[3].angular_speed = -2;
		boss.frame = 0;
		boss.sprite = SPRITE_MARISA;
	}
	marisa_wand_anim_at(0x8C);
	if (boss.frame == 140) {
		marisa.spiral_angle = 0;
	}
	if (marisa.orb_state_sum == 8) {
		boss.sprite = (SPRITE_MARISA + 2);
		marisa.spiral_angle = uint8_t(marisa.spiral_angle - (0x18 - int(rank)));
		bullets_add(
			(boss.x + 64), (boss.y + 16), marisa.spiral_angle, MOTION_1, 60,
			SPRITE_BULLET_STAR
		);
	} else if ((boss.frame >= 150) && (boss.frame < 250) && !(boss.frame & 3)) {
		marisa.spiral_angle += 3;
		sounds.play(SOUND_SLASH);
		for (int i = 0; i < 4; i += 2) {
			const MarisaOrb &orb = marisa.orbs[i];
			if (
				(orb.state == 0) && (orb.x > 0) && (orb.x < 0x1A0) &&
				(orb.y >= 0) && (orb.y <= 0x170)
			) {
				pellets_add(
					(orb.x + 12), (orb.y + 12), uint8_t(orb.angle + marisa.spiral_angle),
					BULLETS_1, 70
				);
			}
		}
	}
}

void World::marisa_check_hits() {
	if (boss.defeated) {
		return;
	}
	const int damage = hits((boss.x + 24), (boss.y + 24), 48, 48);
	if (damage) {
		if (marisa.orb_state_sum < 8) {
			sounds.play(SOUND_SHIELD);
		} else {
			sounds.play(SOUND_ENEMY_HIT);
			boss.damage += (damage * marisa.vulnerable);
			draw.silhouette(boss.x, boss.y, boss.sprite, COLOR_WHITE);
			draw.silhouette((boss.x + HALF_W), boss.y, (boss.sprite + 1), COLOR_WHITE);
			if (boss.damage >= STAGE_RULES[3].boss_hp) {
				boss.defeated = true;
				score_delta += 20000;
				player.invincible_frames = INVINCIBLE_AFTER_DEFEAT;
				return;
			}
		}
	}
	// Two thirds of the original 64x64 collision box, centered on Marisa.
	const int dx = (player.center_x() - (boss.x + HALF_W));
	const int dy = (player.dot_y() - (boss.y + HALF_W));
	if ((dx >= -21) && (dx <= 21) && (dy >= -21) && (dy <= 21)) {
		player.hit = true;
	}
}

void World::marisa_check_orbs() {
	bomb_hit_mask = 3;
	for (int i = 0; i < 4; i++) {
		MarisaOrb &orb = marisa.orbs[i];
		if (orb.state != 0) {
			continue;
		}
		if (hits((orb.x + 4), orb.y, 24, 32)) {
			orb.hit = true;
			orb.damage++;
			if (orb.damage >= ORB_HP) {
				if ((random.next8() % Player::POWER_MAX) >= player.power) {
					items_add((orb.x + 8), (orb.y + 8), ItemType::BIG_POWER);
				}
				sounds.play(SOUND_MISS);
				orb.state = 1;
				score_delta += 5000;
			}
		}
		// Two thirds of the original 32x32 box.
		const int dx = (player.center_x() - (orb.x + 16));
		const int dy = (player.dot_y() - (orb.y + 16));
		if ((dx >= -11) && (dx <= 11) && (dy >= -11) && (dy <= 11)) {
			player.hit = true;
		}
	}
	bomb_hit_mask = 1;
}

void World::marisa_orb_explode(int i) {
	MarisaOrb &orb = marisa.orbs[i];
	sparks_add((orb.x + 16), (orb.y + 16), 60, 2, false);
	if (orb.kill_frame == 0) {
		effects.boss_burns((orb.x + 16), (orb.y + 16));
	}
	const int sprite = (SPRITE_EXPLOSION + (orb.kill_frame / 6));
	orb.kill_frame++;
	if (orb.kill_frame >= ORB_EXPLOSION_FRAMES) {
		orb.kill_frame = 0;
		orb.state = 2;
		orb.damage = 0;
		return;
	}
	draw.sprite(orb.x, orb.y, sprite);
}

void World::marisa_draw_orbs() {
	int alive[4];
	int count = 0;
	for (int i = 0; i < 4; i++) {
		if (marisa.orbs[i].state == 0) {
			alive[count++] = i;
		}
	}
	if (count >= 2) {
		for (int i = 0; i < count; i++) {
			const MarisaOrb &a = marisa.orbs[alive[i]];
			const MarisaOrb &b = marisa.orbs[alive[(i + 1) % count]];
			const float dx = float(b.x - a.x);
			const float dy = float(b.y - a.y);
			const float len = __builtin_sqrtf((dx * dx) + (dy * dy));
			const int angle = int(
				__builtin_atan2f(dy, dx) * (65536.0f / 6.2831853f)
			);
			draw.light(
				EFFECT_STREAK, ((a.x + b.x) * 0.5f + 16),
				((a.y + b.y) * 0.5f + 16), (len + 8), 8, rgba(0x80E0FF, 160), angle
			);
		}
	}
	for (int i = 0; i < 4; i++) {
		MarisaOrb &orb = marisa.orbs[i];
		if (orb.state != 0) {
			continue;
		}
		draw.moving(
			((orb.x - orb.x_before) * SUBPIXELS), ((orb.y - orb.y_before) * SUBPIXELS)
		);
		const int left = (ORB_HP - orb.damage);
		const float health = ((left < 0) ? 0 : (float(left) / ORB_HP));
		boss_draw_health_at(
			(orb.x + 16), (orb.y + 16), health, orb.ring_frame, 52, false
		);
		if (
			orb.hit && (orb.x > 0) && (orb.x < 0x1A0) &&
			(orb.y >= 0) && (orb.y <= 0x170)
		) {
			draw.silhouette(orb.x, orb.y, (SPRITE_MARISA_ORB + i), COLOR_WHITE);
		} else {
			draw.sprite(orb.x, orb.y, (SPRITE_MARISA_ORB + i));
		}
		orb.hit = false;
	}
	draw.still();
}

void World::marisa_draw() {
	draw.moving(
		((boss.x - boss.x_before) * SUBPIXELS), ((boss.y - boss.y_before) * SUBPIXELS)
	);
	boss.x_before = boss.x;
	boss.y_before = boss.y;
	const int center_x = (boss.x + HALF_W);
	const int center_y = (boss.y + HALF_W);
	boss_draw_emblem(center_x, center_y);
	boss_draw_health(center_x, center_y);
	draw.sprite(boss.x, boss.y, boss.sprite);
	draw.sprite((boss.x + HALF_W), boss.y, (boss.sprite + 1));
	draw.still();
}

bool World::marisa_explode() {
	const int n = marisa.explode_frame;
	const int center_x = (boss.x + HALF_W);
	const int center_y = (boss.y + HALF_W);
	boss_explosion(center_x, center_y, n);
	if (n >= 24) {
		boss_explosion(center_x, center_y, (n - 24));
	}
	if (n >= 48) {
		boss_explosion(center_x, center_y, (n - 48));
	}
	if ((n >= 64) && !(n & 0x0F)) {
		sparks_add(center_x, center_y, 136, 24, true);
		effects.boss_burns(center_x, center_y);
	}
	marisa.explode_frame++;
	if (n < 32) {
		draw.sprite(boss.x, boss.y, boss.sprite);
		draw.sprite((boss.x + HALF_W), boss.y, (boss.sprite + 1));
	} else {
		const int sprite = (SPRITE_EXPLOSION + ((n - 32) / 16));
		draw.zoomed(boss.x, boss.y, sprite, 3);
	}
	if (marisa.explode_frame >= EXPLOSION_FRAMES) {
		marisa.explode_frame = 0;
		return true;
	}
	return false;
}

bool World::marisa_update() {
	marisa.orb_state_sum = 0;
	for (const auto &orb : marisa.orbs) {
		marisa.orb_state_sum += orb.state;
	}
	boss.frame++;
	marisa_stars_update();

	if (!boss.defeated) {
		// Homing shots only find Marisa while no orb protects her.
		const bool exposed = (marisa.orb_state_sum == 8);
		homing_x = (exposed ? (boss.x + 40) : -1);
		homing_y = (exposed ? (boss.y + 40) : -1);
		if (marisa.phase == 0) {
			marisa_attack_spiral_stream();
			if (boss.frame == 0) {
				marisa.phase = 1;
			}
		} else if (marisa.phase == 1) {
			marisa_attack_summon_orbs();
			if (boss.frame == 0) {
				marisa.phase = 2;
				marisa.attack = 1;
				marisa.rand_count = 0;
			}
		} else if (marisa.phase == 2) {
			switch (marisa.attack) {
			case -3: marisa_attack_drift_stars(); marisa_drift_move(); break;
			case -2: marisa_attack_aimed_spreads(); marisa_drift_move(); break;
			case -1: marisa_attack_spiral_stream(); marisa_drift_move(); break;
			case 0: marisa_attack_summon_orbs(); break;
			case 1: marisa_attack_pendulum(); break;
			case 2: marisa_attack_orb_ring_pulse(); marisa_drift_move(); break;
			case 3: marisa_attack_orb_spirals(); marisa_drift_move(); break;
			case 4: marisa_attack_star_rain(); marisa_drift_move(); break;
			case 5: marisa_attack_orb_wave(); marisa_drift_move(); break;
			case 6: marisa_attack_orb_fan_burst(); marisa_drift_move(); break;
			case 0x7F:
				marisa_drift_move();
				if (boss.frame > 30) {
					if (marisa.orb_state_sum < 8) {
						if (marisa.rand_count >= 4) {
							marisa.attack = 6;
						} else {
							marisa.attack = ((random.next8() % 5) + 1);
							marisa.rand_count++;
						}
					} else if (marisa.sub_step < 2) {
						marisa.sub_step++;
						marisa.attack = (-1 - (random.next8() % 3));
					} else {
						marisa.rand_count = 0;
						marisa.attack = 0;
						marisa.sub_step = 0;
						marisa.cycles++;
						if (marisa.cycles >= 2) {
							marisa.vulnerable = 1;
						}
						if (marisa.cycles >= 7) {
							boss.defeated = true;
						}
					}
					boss.frame = 1;
				}
				break;
			}
			if (boss.frame == 0) {
				marisa.attack = 0x7F;
			}
		}
	}

	bool finished = false;
	if (boss.defeated) {
		finished = marisa_explode();
	} else {
		marisa_draw();
		marisa_check_hits();
	}
	marisa_check_orbs();
	for (int i = 0; i < 4; i++) {
		if (marisa.orbs[i].state == 1) {
			marisa_orb_explode(i);
		}
	}
	marisa_orbs_orbit();
	marisa_draw_orbs();
	return finished;
}
