#include "world.hpp"

// Extra Stage boss: Evil Eye Sigma. Translated from the original program with
// the help of the ReC98 project.

namespace {

constexpr int SIGMA_START_X = (PLAYFIELD_LEFT + (PLAYFIELD_W / 2) - 64); // 160
constexpr int SIGMA_START_Y = (PLAYFIELD_TOP + 32); // 48
constexpr int SIGMA_HALF_W = 64;
constexpr int SIGMA_CENTER_Y_OFF = 48;
constexpr int BG_CENTER_X = 224;
constexpr int BG_CENTER_Y = 200;
constexpr int PLAYER_MID_X = (PLAYFIELD_LEFT + (PLAYFIELD_W / 2) - (Player::W / 2));

constexpr int LASER_OFFSETS[5] = { 60, 44, 76, 28, 92 };
constexpr int LASER_WAITS[5] = { 0x20, 0x30, 0x30, 0x64, 0x64 };
constexpr int LASER_DURATION = 1; // short flashes
constexpr int EMBLEM_FRAMES = 80;

constexpr int BLAST_MAX_COUNT = 16;
constexpr int SIGMA_FINAL_HP = 1300;

uint32_t palette_rgb(const Palette &palette, int index) {
	const Palette::Color &c = palette.colors[index];
	return ((uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) | uint32_t(c.b));
}

}

void World::sigma_start() {
	boss = {};
	boss.x = boss.x_before = SIGMA_START_X;
	boss.y = boss.y_before = SIGMA_START_Y;
	boss.sprite = SPRITE_SIGMA;
	sigma = {};
	hide_tiles = true;
	sprite_bank = SpriteBank::SIGMA;
}

bool World::sigma_blast_add(int x, int y, int max_radius) {
	if ((x <= 0) || (x >= 444) || (y <= 0) || (y >= 400)) {
		return true;
	}
	for (auto &b : sigma.blasts) {
		if (b.state == 0) {
			b.state = 1;
			b.frame = 0;
			b.x = int16_t(x);
			b.y = int16_t(y);
			b.max_radius = int16_t(max_radius);
			b.sprite = 0x1A;
			b.radius = 0x40;
			sounds.play(SOUND_BOMB);
			return false;
		}
	}
	return true;
}

void World::sigma_blasts_trigger() {
	for (auto &b : sigma.blasts) {
		if (b.state == 2) {
			b.state = 3;
		}
	}
}

void World::sigma_blasts_update() {
	for (int i = 0; i < BLAST_MAX_COUNT; i++) {
		SigmaBlast &b = sigma.blasts[i];
		if (b.state == 0) {
			continue;
		}
		b.frame++;
		if (b.state == 1) {
			if ((b.frame & sigma.blast_step_mask) == 0) {
				b.sprite++;
				if (b.sprite >= 0x22) {
					b.state = 2;
					sounds.play(SOUND_ENEMY_KILLED);
				}
				b.frame = 0;
				b.radius = uint8_t(b.radius - 8);
			}
			if (b.state == 1) {
				const float d = float(b.radius * 2);
				draw.light(EFFECT_RING, float(b.x), float(b.y), d, d, rgba(0xE0C8FF, 190));
				draw.sprite((b.x - 16), (b.y - 16), b.sprite);
			}
		} else if (b.state == 3) {
			if ((int(stage_frame) & 1) == (i & 1)) {
				if (b.radius < b.max_radius) {
					b.radius = uint8_t(b.radius + 16);
				}
			}
			const float d = float(b.radius * 2);
			draw.light(EFFECT_GLOW, float(b.x), float(b.y), (d * 1.4f), (d * 1.4f), rgba(0xC890FF, 190));
			draw.tint(EFFECT_DISC, float(b.x), float(b.y), d, d, rgba(0xFFF4FF, 225));
			if (b.frame > 32) {
				b.state = 4;
				b.frame = 0;
				b.max_radius = b.radius;
				b.radius = 8;
			}
			// Two thirds of the original square blast hitbox.
			const int half = (((int(b.radius) - int(sigma.blast_margin) - 16) * 2) / 3);
			if (
				(half > 0) &&
				(player.center_x() > (b.x - half)) && (player.center_x() < (b.x + half)) &&
				(player.dot_y() > (b.y - half)) && (player.dot_y() < (b.y + half))
			) {
				player.hit = true;
			}
		} else if (b.state == 4) {
			if ((int(stage_frame) & 1) == (i & 1)) {
				if (b.radius >= b.max_radius) {
					b.state = 0;
					continue;
				}
				b.radius = uint8_t(b.radius + 16);
			}
			const float remain = ((b.max_radius > 0)
				? (1.0f - (float(b.radius) / b.max_radius))
				: 0.0f
			);
			const float d = float(b.max_radius * 2);
			draw.light(
				EFFECT_RING, float(b.x), float(b.y), d, d,
				rgba(0xFFFFFF, int(200 * remain))
			);
		}
	}
}

void World::sigma_bg_draw() {
	if ((stage_frame & 1) == 0) {
		sigma.bg_radius = uint8_t(sigma.bg_radius + 8);
	}
	const int step = (effects.reduced ? 16 : 4);
	const uint32_t color = rgba(palette_rgb(palette, 4), 210);
	for (int ring = 0; ring < 2; ring++) {
		const uint8_t r = uint8_t(sigma.bg_radius + (ring * 128));
		const float dot = float(2 + (r >> 6));
		for (int a = 0; a < 256; a += step) {
			const uint8_t angle = uint8_t(a);
			const int x = (BG_CENTER_X + ((int(r) * cos256(angle)) >> 8));
			const int y = (BG_CENTER_Y + ((int(r) * sin256(angle)) >> 8));
			if ((x > 24) && (x < 416) && (y > 8) && (y < 384)) {
				draw.light(EFFECT_DISC, float(x), float(y), dot, dot, color);
			}
		}
	}
}

void World::sigma_draw(int sprite) {
	draw.moving(((boss.x - boss.x_before) * 16), ((boss.y - boss.y_before) * 16));
	draw.sprite(boss.x, boss.y, sprite);
	draw.sprite((boss.x + SIGMA_HALF_W), boss.y, (sprite + 1));
	draw.still();
}

void World::sigma_check_hits() {
	int drawn = boss.sprite;
	if (!boss.defeated) {
		const int dmg = hits((boss.x + 36), (boss.y + 32), 56, 32);
		if (dmg > 0) {
			drawn = 130;
			boss.damage += dmg;
		}
		// Two thirds of the original 80x64 body collision rectangle.
		const int cx = (boss.x + SIGMA_HALF_W);
		const int cy = (boss.y + SIGMA_CENTER_Y_OFF);
		if (
			(player.center_x() > (cx - 27)) && (player.center_x() < (cx + 27)) &&
			(player.dot_y() > (cy - 21)) && (player.dot_y() < (cy + 21))
		) {
			player.hit = true;
		}
	}
	sigma_draw(drawn);
}

bool World::sigma_explode() {
	const int f = boss.frame;
	const int beam_x = (boss.x + SIGMA_HALF_W);
	if (f < 10) {
		sigma_draw(boss.sprite);
		return false;
	}
	if (f == 10) {
		sigma.beam_half = 8;
		sigma_draw(boss.sprite);
		sounds.play(SOUND_BOMB);
		return false;
	}
	if (f < 90) {
		sigma_draw(boss.sprite);
		draw.light(
			EFFECT_GLOW, float(beam_x), float(boss.y + 64), 96, 96, rgba(0xFFFFFF, 210)
		);
		draw.tint(
			EFFECT_DISC, float(beam_x), float(boss.y + 64), 48, 48, rgba(0xFFF8FF, 230)
		);
		if (f >= 50) {
			draw.light(
				EFFECT_STREAK, float(beam_x), float((PLAYFIELD_TOP + PLAYFIELD_BOTTOM) / 2),
				float(PLAYFIELD_H * 1.4f), 8, rgba(0xFFFFFF, 220), 0x4000
			);
		}
		if (f == 89) {
			sounds.play(SOUND_ENEMY_KILLED);
		}
		return false;
	}
	const auto draw_beam_and_hit = [&](int half) {
		const float w = float(half * 2);
		draw.veil((beam_x - half), PLAYFIELD_TOP, (half * 2), PLAYFIELD_H, rgba(0xFFF8FF, 235));
		draw.light(
			EFFECT_GLOW, float(beam_x), float((PLAYFIELD_TOP + PLAYFIELD_BOTTOM) / 2),
			(w * 1.4f), float(PLAYFIELD_H * 1.4f), rgba(0xFFE0FF, 160)
		);
		const int safe_half = ((half * 2) / 3);
		if ((player.center_x() > (beam_x - safe_half)) && (player.center_x() < (beam_x + safe_half))) {
			player.hit = true;
		}
	};
	if (f < 100) {
		draw_beam_and_hit(sigma.beam_half);
		sigma.beam_half += 8;
		sigma_draw(boss.sprite);
		return false;
	}
	if (f == 100) {
		sigma.beam_left = (beam_x - sigma.beam_half);
		sigma.beam_right = (beam_x + sigma.beam_half);
		boss.sprite = 134;
		return false;
	}
	if (f <= 140) {
		draw_beam_and_hit(sigma.beam_half);
		sigma_draw(boss.sprite);
		return false;
	}
	if (f < 180) {
		draw_beam_and_hit(sigma.beam_half);
		if ((f % 10) == 0) {
			boss.sprite += 2;
		}
		sigma_draw(boss.sprite);
		shake = 4.0f;
		slowdown = 2;
		return false;
	}
	if (f <= 220) {
		slowdown = 1;
		draw_beam_and_hit(sigma.beam_half);
		return false;
	}
	if (f < 224) {
		const float alpha = (float(224 - f) / 4.0f);
		draw.veil(
			(beam_x - sigma.beam_half), PLAYFIELD_TOP, (sigma.beam_half * 2),
			PLAYFIELD_H, rgba(0xFFFFFF, int(180 * alpha))
		);
		return false;
	}
	slowdown = 1;
	palette.tone = Palette::TONE_NORMAL;
	return true;
}

bool World::sigma_move_triangle() {
	if (boss.frame < 50) {
		return true;
	}
	if (boss.frame == 50) {
		boss.emblem_frames = EMBLEM_FRAMES;
		sigma.tri_dir = ((player.left < PLAYER_MID_X) ? 1 : -1);
	}
	if (boss.frame < 114) {
		boss.x += sigma.tri_dir;
		boss.y += 1;
	} else if (boss.frame < 242) {
		boss.x -= sigma.tri_dir;
	} else if (boss.frame < 306) {
		boss.x += sigma.tri_dir;
		boss.y -= 1;
	} else {
		boss.frame = 0;
	}
	return false;
}

bool World::sigma_move_sweep() {
	if (boss.frame < 50) {
		return true;
	}
	if (boss.frame == 50) {
		boss.emblem_frames = EMBLEM_FRAMES;
		sigma.sweep_dir = ((player.left < PLAYER_MID_X) ? 2 : -2);
	}
	if (boss.frame < 130) {
		boss.x += sigma.sweep_dir;
	} else if (boss.frame < 290) {
		boss.x -= sigma.sweep_dir;
	} else if (boss.frame < 370) {
		boss.x += sigma.sweep_dir;
	} else {
		boss.frame = 0;
	}
	return false;
}

void World::sigma_attack_rain() {
	if (boss.frame < 20) {
		return;
	}
	if (boss.frame == 20) {
		boss.emblem_frames = EMBLEM_FRAMES;
		sigma.rain_spread = 0;
		sigma.rain_dir = ((player.left < PLAYER_MID_X) ? 1 : -1);
	}
	if ((boss.frame % 4) == 0) {
		sounds.play(SOUND_ENEMY_KILLED);
	}
	const auto drop_pellet = [&](uint8_t angle) {
		const int x = (boss.x + (random.next8() & 0x7F));
		const int speed = (30 + (random.next8() & 0x1F));
		pellets_add(x, (boss.y + 64), angle, BULLETS_1, speed);
	};
	if (boss.frame < 148) {
		boss.x += sigma.rain_dir;
		if (boss.frame & 1) {
			drop_pellet(0x40);
		}
	} else if (boss.frame < 212) {
		boss.x -= (sigma.rain_dir * 4);
		if (boss.frame & 1) {
			drop_pellet(0x40);
		}
	} else if (boss.frame < 340) {
		boss.x += sigma.rain_dir;
		if (boss.frame & 1) {
			drop_pellet(0x40);
		}
	} else if (boss.frame < 440) {
		sigma.rain_spread++;
		const uint8_t angle = uint8_t(
			(0x40 - sigma.rain_spread) + (random.next8() % (sigma.rain_spread * 2))
		);
		if ((boss.frame & 3) == 0) {
			for (int i = 0; i < 3; i++) {
				drop_pellet(angle);
			}
		}
	} else {
		boss.frame = 0;
	}
}

void World::sigma_attack_twin_blasts() {
	if (boss.frame < 100) {
		return;
	}
	if (boss.frame == 100) {
		sigma.blast_step_mask = 7;
		sigma.blast_margin = 4;
		boss.emblem_frames = EMBLEM_FRAMES;
		sigma_blast_add(0x80, 0x140, 0x40);
	} else if (boss.frame == 120) {
		sigma_blast_add(0x140, 0x140, 0x40);
	} else if ((boss.frame > 130) && (boss.frame < 150) && ((boss.frame % 4) == 0)) {
		pellets_add((boss.x + 60), (boss.y + 60), 0, 0x17, 120);
	}
	if (boss.frame > 200) {
		boss.frame = 0;
	}
}

void World::sigma_attack_tri_rings() {
	if (!sigma_move_triangle() && ((boss.frame & 0x1F) == 0)) {
		pellets_add((boss.x + 60), (boss.y + 60), random.next8(), 0x27, 85);
	}
}

void World::sigma_attack_ring_blasts() {
	if (boss.frame < 50) {
		return;
	}
	if (boss.frame == 50) {
		sounds.play(SOUND_BOMB);
		boss.emblem_frames = EMBLEM_FRAMES;
	}
	if (boss.frame < 100) {
		boss.sprite = ((stage_frame & 1) ? 132 : 128);
		return;
	}
	if (boss.frame == 100) {
		sigma.ring_x = (player.left + 16);
		sigma.ring_y = (player.top + 16);
		sigma.blast_step_mask = 3;
		sigma.blast_margin = -4;
		sigma.ring_angle = 0;
		boss.sprite = 128;
	}
	if (boss.frame < 450) {
		draw.light(
			EFFECT_RING, float(sigma.ring_x), float(sigma.ring_y), 224, 224,
			rgba(0xFFFFFF, ((boss.frame < 130) ? (((boss.frame >> 2) & 1) ? 200 : 40) : 160))
		);
		if ((boss.frame >= 150) && ((boss.frame % 12) == 0)) {
			const uint8_t a1 = sigma.ring_angle;
			const uint8_t a2 = uint8_t(a1 + 0x80);
			sigma_blast_add(
				(sigma.ring_x + ((cos256(a1) * 112) >> 8)),
				(sigma.ring_y + ((sin256(a1) * 112) >> 8)), 0x18
			);
			sigma_blast_add(
				(sigma.ring_x + ((cos256(a2) * 112) >> 8)),
				(sigma.ring_y + ((sin256(a2) * 112) >> 8)), 0x18
			);
			sigma.ring_angle = uint8_t(sigma.ring_angle - 16);
		}
		if ((boss.frame >= 200) && ((boss.frame & 0x0F) == 0)) {
			pellets_add((boss.x + 60), (boss.y + 60), random.next8(), 0x27, 80);
		}
	} else {
		boss.frame = 0;
	}
}

void World::sigma_attack_tri_rings16() {
	if (!sigma_move_triangle() && ((boss.frame & 7) == 0)) {
		pellets_add((boss.x + 60), (boss.y + 60), random.next8(), 0x25, 50);
	}
}

void World::sigma_attack_billiard_lasers() {
	if (boss.frame < 50) {
		return;
	}
	if (boss.frame == 50) {
		sounds.play(SOUND_BOMB);
		boss.emblem_frames = EMBLEM_FRAMES;
	}
	if (boss.frame < 100) {
		boss.sprite = ((stage_frame & 1) ? 132 : 128);
		return;
	}
	if (boss.frame == 100) {
		boss.sprite = 128;
		sigma.ball_x = PLAYFIELD_LEFT;
		sigma.ball_color = 0;
		bullet_turns_max = 1;
	}
	if (boss.frame & 0x0F) {
		return;
	}
	const int sprite = (SPRITE_BALL_RED + sigma.ball_color);
	bullets_add(sigma.ball_x, (PLAYFIELD_TOP + 8), 0x40, MOTION_BOUNCE, 64, sprite);
	bullets_add(
		(PLAYFIELD_RIGHT + 16 - sigma.ball_x), (PLAYFIELD_TOP + 8), 0x40,
		MOTION_BOUNCE, 64, sprite
	);
	sigma.ball_x += 16;
	if (sigma.ball_x == (PLAYFIELD_LEFT + (PLAYFIELD_W / 2))) {
		for (int i = 0; i < 5; i++) {
			lasers_add(
				(boss.x + LASER_OFFSETS[i]), (boss.y + 60), LASER_WAITS[i],
				LASER_DURATION, SPRITE_LASER
			);
		}
	}
	if (sigma.ball_x >= (PLAYFIELD_RIGHT + 16)) {
		sigma.ball_x = PLAYFIELD_LEFT;
		sigma.ball_color++;
		if (sigma.ball_color >= 2) {
			boss.frame = 0;
		}
	}
}

void World::sigma_attack_tri_billiard_fan() {
	if (sigma_move_triangle()) {
		return;
	}
	const int f = boss.frame;
	const auto fire_laser = [&] {
		lasers_add(
			(boss.x + LASER_OFFSETS[sigma.laser_idx]), (boss.y + 60), 0x10,
			LASER_DURATION, SPRITE_LASER
		);
		sigma.laser_idx++;
	};
	if (f == 100) {
		sigma.laser_idx = 0;
	} else if ((f == 114) || (f == 242)) {
		fire_laser();
	} else if ((f == 118) || (f == 246)) {
		fire_laser();
		fire_laser();
	} else if ((f == 122) || (f == 250)) {
		fire_laser();
		fire_laser();
		sigma.laser_idx = 0;
	} else if ((f > 120) && (f < 240) && ((f & 0x0F) == 0)) {
		int idx = 0;
		for (uint8_t angle = 0x90; angle < 0xF0; angle = uint8_t(angle + 0x10), idx++) {
			bullets_add(
				(boss.x + 60), (boss.y + 60), angle, MOTION_BOUNCE, 60,
				(SPRITE_BALL_RED + (idx & 1))
			);
		}
	}
}

void World::sigma_attack_seeking_blasts() {
	if (boss.frame < 50) {
		return;
	}
	if (boss.frame == 50) {
		sounds.play(SOUND_BOMB);
		boss.emblem_frames = EMBLEM_FRAMES;
	}
	if (boss.frame < 100) {
		boss.sprite = ((stage_frame & 1) ? 132 : 128);
		return;
	}
	const int cx = (boss.x + 60);
	const int cy = (boss.y + 60);
	const int px = (player.left + 16);
	const int py = (player.top + 16);
	if (boss.frame == 100) {
		const Vector v = polar(angle_towards(cx, cy, px, py), 48);
		sigma.trail_vx = v.x;
		sigma.trail_vy = v.y;
		sigma.trail_vx2 = -v.x;
		boss.sprite = 128;
		sigma.trail_x1 = sigma.trail_x2 = cx;
		sigma.trail_y = cy;
		sigma.blast_margin = -4;
		sigma.blast_step_mask = 3;
	}
	if (boss.frame & 7) {
		return;
	}
	const bool fail1 = sigma_blast_add(sigma.trail_x1, sigma.trail_y, 0x30);
	const bool fail2 = sigma_blast_add(sigma.trail_x2, sigma.trail_y, 0x30);
	if (fail1 && fail2) {
		boss.frame = 0;
	}
	sigma.trail_x1 += sigma.trail_vx;
	sigma.trail_x2 += sigma.trail_vx2;
	sigma.trail_y += sigma.trail_vy;
	if (px > sigma.trail_x1) {
		sigma.trail_x1 += 16;
	} else if (px < sigma.trail_x1) {
		sigma.trail_x1 -= 16;
	}
	if (px > sigma.trail_x2) {
		sigma.trail_x2 -= 16;
	} else if (px < sigma.trail_x2) {
		sigma.trail_x2 += 16;
	}
	pellets_add(cx, cy, random.next8(), 0x25, 60);
}

void World::sigma_attack_tri_targeted_blasts() {
	if (sigma_move_triangle()) {
		return;
	}
	if (boss.frame == 50) {
		sigma.blast_step_mask = 7;
	}
	if ((boss.frame & 0x3F) == 32) {
		sigma_blast_add((player.left + 16), (player.top + 16), 0x30);
	}
	if ((boss.frame & 0x3F) == 0) {
		pellets_add((boss.x + 60), (boss.y + 60), random.next8(), 0x27, 60);
	}
}

void World::sigma_attack_sweep_blasts_spread() {
	if (sigma_move_sweep()) {
		return;
	}
	if (boss.frame == 50) {
		sigma.blast_step_mask = 7;
	}
	if ((boss.frame & 0x3F) == 0) {
		sigma_blast_add((player.left + 16), (player.top + 16), 0x30);
	}
	if ((boss.frame & 7) == 0) {
		pellets_add((boss.x + 60), (boss.y + 60), 0, 0x26, 70);
	}
}

void World::sigma_attack_sweep_ball_spiral() {
	if (sigma_move_sweep()) {
		return;
	}
	if (boss.frame == 50) {
		sigma.spiral_angle = 0;
	}
	if ((boss.frame & 7) == 0) {
		bullets_add(
			(boss.x + 60), (boss.y + 60), sigma.spiral_angle, 0x24, 80,
			SPRITE_BULLET_BALL
		);
		sigma.spiral_angle = uint8_t(sigma.spiral_angle + 8);
	}
}

void World::sigma_attack_sweep_blasts_rings() {
	if (sigma_move_sweep()) {
		return;
	}
	if (boss.frame == 50) {
		sigma.blast_step_mask = 7;
	}
	if ((boss.frame & 0x1F) == 0) {
		sigma_blast_add((player.left + 16), (player.top + 16), 0x30);
	}
	if ((boss.frame & 0x1F) == 16) {
		pellets_add((boss.x + 60), (boss.y + 60), random.next8(), 0x25, 60);
	}
}

void World::sigma_step_phase(int attack_count) {
	switch (sigma.phase) {
	case 1:
		if (sigma.attack == 0) sigma_attack_rain();
		else if (sigma.attack == 1) sigma_attack_twin_blasts();
		else sigma_attack_tri_rings();
		break;
	case 3:
		if (sigma.attack == 0) sigma_attack_ring_blasts();
		else sigma_attack_tri_rings16();
		break;
	case 5:
		if (sigma.attack == 0) sigma_attack_billiard_lasers();
		else sigma_attack_tri_billiard_fan();
		break;
	case 7:
		if (sigma.attack == 0) sigma_attack_seeking_blasts();
		else sigma_attack_tri_targeted_blasts();
		break;
	case 9:
		if (sigma.attack == 0) sigma_attack_sweep_blasts_spread();
		else if (sigma.attack == 1) sigma_attack_sweep_ball_spiral();
		else sigma_attack_sweep_blasts_rings();
		break;
	}
	if (boss.frame == 0) {
		sigma.attack++;
		if (sigma.attack >= attack_count) {
			sigma.attack = 0;
		}
		if (boss.damage >= sigma.phase_hp) {
			boss.damage = 0;
			boss.ring_frame = 0;
			sigma.phase++;
			sigma.attack = 0;
		}
	}
}

bool World::sigma_update() {
	boss.x_before = boss.x;
	boss.y_before = boss.y;
	boss.frame++;
	homing_x = (boss.x + 60);
	homing_y = (boss.y + 60);
	sigma_bg_draw();
	sigma_blasts_trigger();

	if (boss.defeated) {
		const bool done = sigma_explode();
		sigma_blasts_update();
		return done;
	}

	sigma.fight_frames++;
	const int cx = (boss.x + SIGMA_HALF_W);
	const int cy = (boss.y + SIGMA_CENTER_Y_OFF);
	boss_draw_emblem(cx, cy);

	switch (sigma.phase) {
	case 0:
		if (boss.frame > 50) {
			sigma.attack = 0;
			sigma.phase_hp = 1800;
			sigma.phase = 1;
			boss.frame = 0;
			boss.ring_frame = 0;
		}
		break;
	case 1:
		sigma_step_phase(3);
		break;
	case 2:
		sigma.attack = 0;
		sigma.phase_hp = 1800;
		sigma.phase = 3;
		boss.frame = 0;
		boss.ring_frame = 0;
		break;
	case 3:
	case 5:
	case 7:
		sigma_step_phase(2);
		break;
	case 4:
		sigma.attack = 0;
		sigma.phase_hp = 1800;
		sigma.phase = 5;
		boss.frame = 0;
		boss.ring_frame = 0;
		break;
	case 6:
		sigma.attack = 0;
		sigma.phase_hp = 1800;
		sigma.phase = 7;
		boss.frame = 0;
		boss.ring_frame = 0;
		break;
	case 8:
		sigma.attack = 0;
		sigma.phase_hp = 5000;
		sigma.phase = 9;
		boss.frame = 0;
		boss.ring_frame = 0;
		break;
	case 9:
		sigma_step_phase(3);
		if (boss.damage >= SIGMA_FINAL_HP) {
			boss.defeated = true;
			score_delta += 300000;
			boss.frame = 0;
			bullets_clear();
		}
		break;
	}

	const int hp = ((sigma.phase >= 9) ? SIGMA_FINAL_HP : sigma.phase_hp);
	const int left = (hp - boss.damage);
	const float health = ((left < 0) ? 0.0f : (float(left) / hp));
	boss_draw_health_at(cx, cy, health, boss.ring_frame, 148, false);
	sigma_check_hits();
	sigma_blasts_update();
	return false;
}
