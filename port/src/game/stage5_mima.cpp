#include "world.hpp"

// Stage 5 boss: Mima (Forms 1 and 2). Translated from the original program
// with the help of the ReC98 project.

namespace {

constexpr int MIMA_W = 144; // three 48x128 strips side by side
constexpr int MIMA_START_X = (PLAYFIELD_LEFT + (PLAYFIELD_W / 2) - 80); // 144
constexpr int MIMA_START_Y = (PLAYFIELD_TOP + 48); // 64
constexpr int EMBLEM_FRAMES = 75; // from the moment she raises her staff
constexpr int VORTEX_CX = 224;
constexpr int VORTEX_CY = 200;

uint32_t palette_rgb(const Palette &palette, int index) {
	const Palette::Color &c = palette.colors[index];
	return ((uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) | uint32_t(c.b));
}

}

void World::mima_start() {
	boss = {};
	boss.x = boss.x_before = MIMA_START_X;
	boss.y = boss.y_before = MIMA_START_Y;
	boss.sprite = SPRITE_MIMA;
	mima = {};
	hide_tiles = true;
	sprite_bank = SpriteBank::MIMA_1;
	mima.bg_color_bright = 13;
	mima.bg_color_dim = 12;
	mima.bg_circle_color = 3;
	// Rank-dependent bullet groups and Form 2 fan angle step.
	if (rank == Rank::EASY) {
		mima.group_sweep = BULLETS_16_RING;
		mima.group_aimed = BULLETS_1_AIMED;
		mima.group_enraged = 0x05; // 2-way medium aimed spread
		mima.group_spiral = 0x22; // 2-way ring
		mima.form2_fan_step = 8;
	} else {
		mima.group_sweep = BULLETS_16_RING;
		mima.group_aimed = 0x17; // 5-way medium aimed spread
		mima.group_enraged = 0x27; // 32-way ring
		mima.group_spiral = 0x21; // 4-way ring
		mima.form2_fan_step = 6;
	}
}

void World::mima_start_form2() {
	sprite_bank = SpriteBank::MIMA_2;
	mima.phase = 9;
	mima.enraged = false;
	mima.vulnerable = 0;
	boss.sprite = SPRITE_MIMA;
	boss.frame = 0;
	boss.damage = 0;
	boss.ring_frame = 0;
	mima.attack = (random.next8() % 3);
	mima.attack_count = 0;
	mima.phase_hp = 0x44C; // 1100
	mima.min_attacks = 2;
	mima.max_attacks = 200;
	mima.attacks_count = 3;
	mima.bg_circle_color = 1;
	mima.bg_color_dim = 2;
	mima.bg_outer_r = 0xC8;
	mima.bg_inner_r = 0x96;
	mima.bg_inner_base = 0x96;
	for (auto &orb : mima.orbs) {
		orb = {};
	}
}

void World::mima_bg_draw() {
	const int step = (effects.reduced ? 6 : 3);
	const float dot_size = float(2 + (mima.bg_outer_r >> 6));
	const auto draw_ribbon = [&](int color_idx, uint8_t phase_off, int start) {
		const uint32_t color = rgba(palette_rgb(palette, color_idx), 220);
		for (int a = start; a < (start + 0x80); a += step) {
			const uint8_t ax = uint8_t(a);
			const uint8_t ay = uint8_t(a + phase_off);
			const int x = (VORTEX_CX + ((int(mima.bg_outer_r) * cos256(ax)) >> 8));
			const int y = (VORTEX_CY + ((int(mima.bg_outer_r) * sin256(ay)) >> 8));
			if ((x > 24) && (x < 416) && (y > 8) && (y < 384)) {
				draw.light(EFFECT_DISC, float(x), float(y), dot_size, dot_size, color);
			}
		}
	};

	// Back half of the three twisting ribbons.
	draw_ribbon(mima.bg_color_dim, uint8_t(mima.bg_phase - 16), 0x80);
	draw_ribbon(mima.bg_color_dim, uint8_t(mima.bg_phase - 8), 0x80);
	draw_ribbon(mima.bg_color_bright, mima.bg_phase, 0x80);

	// Central pulsing sphere.
	if (mima.bg_inner_r > 0) {
		const float diameter = (mima.bg_inner_r * 2.0f);
		draw.tint(
			EFFECT_DISC, float(VORTEX_CX), float(VORTEX_CY), diameter, diameter,
			rgba(palette_rgb(palette, mima.bg_circle_color), 255)
		);
	}

	// Front half of the ribbons.
	draw_ribbon(mima.bg_color_dim, uint8_t(mima.bg_phase - 16), 0x100);
	draw_ribbon(mima.bg_color_dim, uint8_t(mima.bg_phase - 8), 0x100);
	draw_ribbon(mima.bg_color_bright, mima.bg_phase, 0x100);
	mima.bg_phase++;

	// Expanding dual dotted rings behind Mima.
	if (!effects.reduced) {
		if (!(stage_frame & 1)) {
			mima.bg_ring_r = uint8_t(mima.bg_ring_r + 8);
		}
		const uint32_t ring_color = rgba(palette_rgb(palette, 3), 185);
		for (int i = 0; i < 2; i++) {
			const uint8_t radius = uint8_t(mima.bg_ring_r + (i * 0x80));
			const float size = float(1 + (radius >> 6));
			for (int a = 0; a < 0x100; a += 16) {
				const uint8_t angle = uint8_t(a);
				const int x = (VORTEX_CX + ((int(radius) * cos256(angle)) >> 8));
				const int y = (VORTEX_CY + ((int(radius) * sin256(angle)) >> 8));
				if ((x > 24) && (x < 416) && (y > 8) && (y < 384)) {
					draw.light(EFFECT_DISC, float(x), float(y), size, size, ring_color);
				}
			}
		}
	}

	if (!(stage_frame & 1) && (mima.phase & 1)) {
		mima.bg_pulse++;
		if (mima.bg_pulse >= 0x40) {
			mima.bg_pulse = 0;
		}
		mima.bg_inner_r = uint8_t(mima.bg_inner_base - (mima.bg_pulse / 4));
	}
}

void World::mima_check_hits() {
	if (boss.defeated) {
		return;
	}
	const int damage = hits((boss.x + 48), (boss.y + 32), 64, 64);
	if (damage > 0) {
		mima.hit = true;
		boss.damage += (damage * mima.vulnerable);
		if (boss.damage >= 6000) {
			sounds.play(SOUND_MISS);
			boss.defeated = true;
			score += 500000;
			player.invincible_frames = 200;
		}
	}
	// Two thirds of the original's areas, here and for the orbs and the beam.
	const int dx = (player.center_x() - (boss.x + 80));
	const int dy = (player.dot_y() - (boss.y + 61));
	if ((dx > -32) && (dx < 32) && (dy > -27) && (dy < 27)) {
		player.hit = true;
	}
}

void World::mima_orbs_update() {
	for (int i = 0; i < 8; i++) {
		MimaOrb &orb = mima.orbs[i];
		if (orb.state == 2) {
			orb.state = 0;
			continue;
		}
		if (orb.state != 1) {
			continue;
		}
		hits((orb.x + 4), orb.y, 24, 32);
		const int dx = (player.center_x() - (orb.x + 16));
		const int dy = (player.dot_y() - (orb.y + 16));
		if ((dx >= -11) && (dx <= 11) && (dy >= -11) && (dy <= 11)) {
			player.hit = true;
		}
		draw.moving(((orb.x - orb.x_before) * 16), ((orb.y - orb.y_before) * 16));
		draw.sprite(orb.x, orb.y, (SPRITE_MIMA_ORB + (i & 3)));
		orb.x_before = orb.x;
		orb.y_before = orb.y;
	}
	draw.still();
}

void World::mima_draw() {
	draw.moving(((boss.x - boss.x_before) * 16), ((boss.y - boss.y_before) * 16));
	bool flash = false;
	if (mima.hit) {
		mima.hit_flash++;
		if ((mima.hit_flash & 3) == 0) {
			mima.hit = false;
			flash = true;
		}
	}
	for (int i = 0; i < 3; i++) {
		const int sx = (boss.x + (i * 48));
		if (flash) {
			draw.silhouette(sx, boss.y, (boss.sprite + i), COLOR_WHITE);
		} else {
			draw.sprite(sx, boss.y, (boss.sprite + i));
		}
	}
	draw.still();
}

void World::mima_drop_items() {
	const int x = (boss.x + 64);
	const int y = (boss.y + 114);
	if (boss.frame == 10) {
		sounds.play(SOUND_BOMB);
		boss.emblem_frames = EMBLEM_FRAMES;
		boss.sprite = (SPRITE_MIMA + 3);
	} else if (boss.frame == 40) {
		sounds.play(SOUND_SLASH);
		boss.sprite = (SPRITE_MIMA + 6);
		items_add(x, y, ((mima.phase == 6) ? ItemType::BOMB : ItemType::BIG_POWER));
	} else if (boss.frame == 60) {
		sounds.play(SOUND_SLASH);
		items_add(x, y, ItemType::BIG_POWER);
	} else if (boss.frame == 80) {
		sounds.play(SOUND_SLASH);
		boss.sprite = SPRITE_MIMA;
		items_add(x, y, ((mima.phase == 2) ? ItemType::EXTRA_LIFE : ItemType::BIG_POWER));
	}
}

void World::mima_attack_sweep() {
	if (boss.frame < 10) {
		return;
	}
	if (boss.frame == 10) {
		bullets_set_stack_multiplier(0);
		boss.emblem_frames = EMBLEM_FRAMES;
		boss.sprite = (SPRITE_MIMA + 3);
	}
	if (boss.frame < 66) {
		boss.x -= 2;
		if (boss.x <= 32) {
			boss.frame = 66;
		}
	} else if (boss.frame < 178) {
		boss.x += 2;
		if (boss.x >= 256) {
			boss.frame = 178;
		}
	} else if (boss.frame < 234) {
		boss.x -= 2;
		if (boss.x <= 144) {
			boss.frame = 234;
		}
	} else {
		boss.frame = 0;
		boss.sprite = SPRITE_MIMA;
		bullets_set_stack_multiplier(1);
	}
	if ((boss.frame % 32) == 0) {
		const int tx = (boss.x + 40);
		const int ty = (boss.y + 16);
		const uint8_t angle = uint8_t((random.next8() & 0x0F) + 0x38);
		pellets_add(tx, ty, angle, mima.group_sweep, 0x3C);
		pellets_add(
			tx, ty, 0, (mima.enraged ? mima.group_enraged : mima.group_aimed), 0x28
		);
	}
}

void World::mima_attack_beam() {
	const int tip_x = (boss.x + 40);
	const int tip_y = (boss.y + 16);
	if (boss.frame < 20) {
		return;
	}
	if (boss.frame < 70) {
		boss.sprite = SPRITE_MIMA;
		boss.x += (((boss.x + 64) < player.left) ? 2 : -2);
		return;
	}
	if (boss.frame == 70) {
		sounds.play(SOUND_BOMB);
		boss.emblem_frames = EMBLEM_FRAMES;
		boss.sprite = (SPRITE_MIMA + 3);
		mima.beam_angle = 0;
		mima.beam_tone = 100;
		return;
	}
	if (boss.frame < 170) {
		const uint8_t step = uint8_t((0x40 - mima.beam_angle) >> 2);
		uint8_t angle = mima.beam_angle;
		for (int i = 0; i < 9; i++) {
			const int ex = (tip_x + ((400 * cos256(angle)) >> 8));
			const int ey = (tip_y + ((400 * sin256(angle)) >> 8));
			const float mx = ((tip_x + ex) * 0.5f);
			const float my = ((tip_y + ey) * 0.5f);
			draw.light(
				EFFECT_STREAK, mx, my, 400.0f, 3.0f, rgba(0xD8C0FF, 190),
				int(angle) * 256
			);
			angle = uint8_t(angle + step);
		}
		mima.beam_angle++;
		if (boss.frame & 1) {
			mima.beam_tone++;
		}
		palette.tone = mima.beam_tone;
		return;
	}
	if (boss.frame == 170) {
		sounds.play(SOUND_MIMA_FLASH);
		boss.sprite = (SPRITE_MIMA + 6);
		return;
	}
	if (boss.frame <= 198) {
		boss.y = (272 - ((boss.frame & 3) * 60));
		const int beam_offset = (random.next8() & 0x7F);
		const int bx = (boss.x + 8 + beam_offset);
		draw.light(
			EFFECT_STREAK, float(bx), 192.0f, 368.0f, 8.0f, rgba(0xE8D8FF, 235),
			0x4000
		);
		draw.light(
			EFFECT_STREAK, float(boss.x + 72), 192.0f, 368.0f, 64.0f,
			rgba(0xB890FF, 120), 0x4000
		);
		const int dx = (player.center_x() - (boss.x + 72));
		if ((dx > -27) && (dx < 27)) {
			player.hit = true;
		}
		// Quirk: the original tests frame & 0, so tone stays at 100 here.
		mima.beam_tone = 100;
		palette.tone = mima.beam_tone;
		return;
	}
	if (boss.frame <= 262) {
		boss.sprite = SPRITE_MIMA;
		boss.y -= 4;
		if (boss.y <= 64) {
			boss.frame = 263;
		}
		if ((rank != Rank::EASY) && ((boss.frame % 16) == 0)) {
			pellets_add(
				(boss.x + 32), (boss.y + 96), 0,
				(mima.enraged ? 0x27 : 0x25), 0x3C
			);
		}
		return;
	}
	boss.frame = 0;
}

void World::mima_attack_orbs(int *vx, int *vy) {
	if (boss.frame == 40) {
		sounds.play(SOUND_BOMB);
		boss.emblem_frames = EMBLEM_FRAMES;
		boss.sprite = (SPRITE_MIMA + 3);
		mima.orb_cx = to_subpixels(boss.x + 80);
		mima.orb_cy = to_subpixels(boss.y + 64);
		mima.orb_radius = 4;
		mima.orb_r_step = -1;
		mima.orb_bursting = false;
		return;
	}
	if (boss.frame < 80) {
		return;
	}
	if (boss.frame == 80) {
		sounds.play(SOUND_SLASH);
		boss.sprite = (SPRITE_MIMA + 6);
		const int cx = to_pixel(mima.orb_cx);
		const int cy = to_pixel(mima.orb_cy);
		uint8_t angle = mima.orb_angle;
		for (int i = 0; i < 4; i++) {
			const int ox = (cx + ((mima.orb_radius * cos256(angle)) >> 8));
			const int oy = (cy + ((mima.orb_radius * sin256(angle)) >> 8));
			mima.orbs[i] = { 1, ox, oy, ox, oy };
			angle = uint8_t(angle + 0x40);
		}
		mima.orb_angle = uint8_t(mima.orb_angle + 5);
		return;
	}
	if (boss.frame < 96) {
		mima.orb_radius += 4;
		const int cx = to_pixel(mima.orb_cx);
		const int cy = to_pixel(mima.orb_cy);
		uint8_t angle = mima.orb_angle;
		for (int i = 0; i < 4; i++) {
			mima.orbs[i].x = (cx + ((mima.orb_radius * cos256(angle)) >> 8));
			mima.orbs[i].y = (cy + ((mima.orb_radius * sin256(angle)) >> 8));
			angle = uint8_t(angle + 0x40);
		}
		mima.orb_angle = uint8_t(mima.orb_angle + 5);
		return;
	}

	mima.orb_cx += *vx;
	mima.orb_cy += *vy;
	mima.orb_radius += mima.orb_r_step;

	if (!mima.orb_burst_mode) {
		if (mima.enraged) {
			if (mima.orb_radius == 0xC4) {
				boss.frame = 0;
			}
			if (mima.orb_radius < 0x14) {
				mima.orb_bursting = false;
				sounds.play(SOUND_ENEMY_KILLED);
				bullets_set_stack_multiplier(0);
				for (int i = 0; i < 4; i++) {
					const int ox = (mima.orbs[i].x + 12);
					const int oy = (mima.orbs[i].y + 12);
					uint8_t angle = uint8_t((i << 6) + mima.orb_angle - 0x40);
					for (int s = 0; s < 16; s++) {
						pellets_add(ox, oy, angle, BULLETS_1, 0x23);
						angle = uint8_t(angle + 8);
					}
					angle = uint8_t((i << 6) + mima.orb_angle - 0x3C);
					for (int s = 0; s < 16; s++) {
						pellets_add(ox, oy, angle, BULLETS_1, (0x23 - s));
						angle = uint8_t(angle + 8);
					}
					mima.orbs[i].state = 2;
				}
				bullets_set_stack_multiplier(1);
				mima.orb_radius = 0x140;
				boss.sprite = SPRITE_MIMA;
			}
		} else {
			if (mima.orb_radius < 0x20) {
				mima.orb_r_step = 2;
			} else if (mima.orb_radius > 0x80) {
				mima.orb_r_step = -2;
			}
		}
	} else {
		if (mima.orb_bursting) {
			mima.orb_angle = uint8_t(mima.orb_angle + (mima.enraged ? -3 : -5));
		}
		if (mima.orb_radius >= 0x190) {
			for (int i = 0; i < 4; i++) {
				mima.orbs[i].state = 2;
			}
			boss.frame = 0;
			boss.sprite = SPRITE_MIMA;
		} else if (mima.orb_radius < 0x14) {
			*vx = 0;
			*vy = 0;
			mima.orb_bursting = true;
			sounds.play(SOUND_ENEMY_KILLED);
			uint8_t angle = uint8_t(mima.orb_angle + 8);
			for (int i = 0; i < 4; i++) {
				const int ox = (mima.orbs[i].x + 12);
				const int oy = (mima.orbs[i].y + 12);
				for (int s = 0; s < 48; s += 12) {
					pellets_add(ox, oy, uint8_t(angle + s), BULLETS_1, (s + 0x23));
				}
				angle = uint8_t(angle + 0x40);
			}
			boss.sprite = SPRITE_MIMA;
			mima.orb_r_step = 5;
		}
	}

	const int cx = to_pixel(mima.orb_cx);
	const int cy = to_pixel(mima.orb_cy);
	if (
		((cx + mima.orb_radius) < 0) || ((cx - mima.orb_radius) > 0x1A0) ||
		((cy + mima.orb_radius) < -16) || ((cy - mima.orb_radius) > 0x182) ||
		(boss.frame > 500)
	) {
		for (int i = 0; i < 4; i++) {
			mima.orbs[i].state = 2;
		}
		boss.frame = 0;
		boss.sprite = SPRITE_MIMA;
	}

	uint8_t angle = mima.orb_angle;
	for (int i = 0; i < 4; i++) {
		mima.orbs[i].x = (cx + ((mima.orb_radius * cos256(angle)) >> 8));
		mima.orbs[i].y = (cy + ((mima.orb_radius * sin256(angle)) >> 8));
		angle = uint8_t(angle + 0x40);
	}
	mima.orb_angle = uint8_t(mima.orb_angle + 5);
}

void World::mima_attack_orbs_bounce() {
	if (boss.frame < 40) {
		return;
	}
	if (boss.frame == 40) {
		mima.orb_burst_mode = false;
		const uint8_t dir = angle_towards(
			(boss.x + 80), (boss.y + 64), player.left, player.top
		);
		const Vector v = polar(dir, 48);
		mima.orb_vx = v.x;
		mima.orb_vy = v.y;
	}
	mima_attack_orbs(&mima.orb_vx, &mima.orb_vy);
}

void World::mima_attack_spiral() {
	if (boss.frame < 10) {
		return;
	}
	if (boss.frame < 70) {
		boss.sprite = SPRITE_MIMA;
		boss.x += (((boss.x + 64) < player.left) ? 2 : -2);
	} else if (boss.frame == 70) {
		sounds.play(SOUND_BOMB);
		boss.emblem_frames = EMBLEM_FRAMES;
		boss.sprite = (SPRITE_MIMA + 3);
		mima.spiral_speed = 0x14;
	} else if (boss.frame < 100) {
		return;
	} else if (boss.frame == 100) {
		sounds.play(SOUND_SLASH);
		boss.sprite = (SPRITE_MIMA + 6);
		mima.spiral_angle = random.next8();
	} else if (boss.frame <= 160) {
		mima.spiral_angle--;
	} else if (boss.frame <= 240) {
		mima.spiral_angle++;
		mima.spiral_speed++;
	} else if (mima.enraged && (boss.frame <= 320)) {
		mima.spiral_angle++;
		mima.spiral_speed--;
	} else if (mima.enraged && (boss.frame <= 400)) {
		mima.spiral_angle--;
		mima.spiral_speed++;
	} else {
		boss.frame = 0;
		boss.sprite = SPRITE_MIMA;
	}

	if (boss.frame > 100) {
		const int period = (8 - int(rank));
		if ((boss.frame % period) == 0) {
			pellets_add(
				(boss.x + 64), (boss.y + 114), mima.spiral_angle,
				mima.group_spiral, mima.spiral_speed
			);
			sounds.play(SOUND_ENEMY_KILLED);
		}
	}
}

void World::mima_attack_symmetric() {
	if (boss.frame < 10) {
		return;
	}
	if (boss.frame < 70) {
		boss.sprite = SPRITE_MIMA;
		boss.x += (((boss.x + 64) < player.left) ? 2 : -2);
		return;
	}
	if (boss.frame == 70) {
		sounds.play(SOUND_BOMB);
		boss.emblem_frames = EMBLEM_FRAMES;
		boss.sprite = (SPRITE_MIMA + 3);
		mima.sym_angle = uint8_t(-0x28);
		return;
	}
	if (boss.frame < 100) {
		return;
	}
	if (boss.frame == 100) {
		sounds.play(SOUND_SLASH);
		boss.sprite = (SPRITE_MIMA + 6);
		return;
	}
	const int lx = (boss.x + 64);
	const int ly = (boss.y + 114);
	if (boss.frame <= 132) {
		pellets_add(lx, ly, mima.sym_angle, 0x23, 0x5A);
		mima.sym_angle = uint8_t(mima.sym_angle + 3);
		return;
	}
	if (boss.frame <= 150) {
		pellets_add(lx, ly, mima.sym_angle, 0x23, 0x5A);
		mima.sym_angle = uint8_t(mima.sym_angle - 3);
		return;
	}
	if (boss.frame <= 226) {
		if ((boss.frame % 8) == 1) {
			if (!mima.enraged) {
				pellets_add(lx, ly, 0x40, 0x07, 0x5A);
			} else {
				const uint8_t a1 = uint8_t((random.next8() & 0x3F) + 0x20);
				pellets_add(lx, ly, a1, BULLETS_1, 0x50);
				const uint8_t a2 = uint8_t((random.next8() & 0x3F) + 0x20);
				pellets_add(lx, ly, a2, BULLETS_1, 0x50);
			}
		}
		return;
	}
	boss.frame = 0;
	boss.sprite = SPRITE_MIMA;
}

void World::mima_attack_orbs_burst() {
	if (boss.frame < 40) {
		return;
	}
	if (boss.frame == 40) {
		mima.orb_burst_mode = true;
		const uint8_t dir = angle_towards(
			(boss.x + 80), (boss.y + 64), player.left, player.top
		);
		const Vector v = polar(dir, 52);
		mima.orb_vx = v.x;
		mima.orb_vy = v.y;
	}
	mima_attack_orbs(&mima.orb_vx, &mima.orb_vy);
}

void World::mima_attack_bounce_stars() {
	if (boss.frame < 10) {
		return;
	}
	if (boss.frame < 70) {
		boss.sprite = SPRITE_MIMA;
		boss.x += (((boss.x + 64) < player.left) ? 2 : -2);
		return;
	}
	if (boss.frame == 70) {
		sounds.play(SOUND_BOMB);
		boss.emblem_frames = EMBLEM_FRAMES;
		boss.sprite = (SPRITE_MIMA + 3);
		return;
	}
	if (boss.frame < 100) {
		return;
	}
	const int lx = (boss.x + 64);
	const int ly = (boss.y + 114);
	if (boss.frame == 100) {
		sounds.play(SOUND_SLASH);
		boss.sprite = (SPRITE_MIMA + 6);
		mima.bounce_angle = angle_towards(lx, ly, player.left, player.top);
		mima.bounce_dir = ((player.left > 208) ? 1 : -1);
		bullet_turns_max = (mima.enraged ? 1 : 0);
		return;
	}
	if (boss.frame <= 300) {
		if ((boss.frame % 8) == 0) {
			sounds.play(SOUND_SLASH);
			if (rank == Rank::EASY) {
				bullets_add(
					lx, ly, uint8_t(mima.bounce_angle + 0x0F),
					MOTION_BOUNCE_TOP_BOTTOM, 0x50, SPRITE_BULLET_STAR
				);
				bullets_add(
					lx, ly, uint8_t(mima.bounce_angle - 0x0F),
					MOTION_BOUNCE_TOP_BOTTOM, 0x50, SPRITE_BULLET_STAR
				);
			} else {
				bullets_add(
					lx, ly, uint8_t(mima.bounce_angle + 0x0A),
					MOTION_BOUNCE_TOP_BOTTOM, 0x50, SPRITE_BULLET_STAR
				);
				bullets_add(
					lx, ly, uint8_t(mima.bounce_angle - 0x0A),
					MOTION_BOUNCE_TOP_BOTTOM, 0x50, SPRITE_BULLET_STAR
				);
				bullets_add(
					lx, ly, uint8_t(mima.bounce_angle + 0x1E),
					MOTION_BOUNCE_TOP_BOTTOM, 0x50, SPRITE_BULLET_STAR
				);
				bullets_add(
					lx, ly, uint8_t(mima.bounce_angle - 0x1E),
					MOTION_BOUNCE_TOP_BOTTOM, 0x50, SPRITE_BULLET_STAR
				);
			}
		}
		if ((boss.frame >= 150) && (boss.frame & 1)) {
			if (boss.frame < 210) {
				mima.bounce_angle = uint8_t(mima.bounce_angle + mima.bounce_dir);
			} else {
				mima.bounce_angle = uint8_t(mima.bounce_angle - mima.bounce_dir);
			}
		}
		return;
	}
	boss.frame = 0;
	boss.sprite = SPRITE_MIMA;
}

void World::mima_attack_dual_spread() {
	if (boss.frame < 30) {
		return;
	}
	if (boss.frame < 70) {
		boss.sprite = SPRITE_MIMA;
		boss.x += (((boss.x + 64) < player.left) ? 2 : -2);
		return;
	}
	if (boss.frame == 70) {
		sounds.play(SOUND_BOMB);
		boss.emblem_frames = EMBLEM_FRAMES;
		boss.sprite = (SPRITE_MIMA + 3);
		return;
	}
	if (boss.frame < 120) {
		return;
	}
	if (boss.frame == 120) {
		sounds.play(SOUND_ENEMY_KILLED);
		boss.sprite = (SPRITE_MIMA + 6);
		mima.dual_angle = 0x04;
	} else if (boss.frame <= 160) {
		if ((boss.frame % 10) != 0) {
			return;
		}
		sounds.play(SOUND_ENEMY_KILLED);
	} else {
		boss.frame = 0;
		boss.sprite = SPRITE_MIMA;
		return;
	}
	const int lx = (boss.x + 64);
	const int ly = (boss.y + 114);
	pellets_add(lx, ly, uint8_t(mima.dual_angle + 8), 0x07, 0x50);
	pellets_add(lx, ly, uint8_t(0x78 - mima.dual_angle), 0x07, 0x50);
	mima.dual_angle = uint8_t(mima.dual_angle + 0x0A);
}

void World::mima_attack_pinwheel() {
	if (boss.frame < 40) {
		return;
	}
	if (boss.frame == 40) {
		sounds.play(SOUND_BOMB);
		boss.emblem_frames = EMBLEM_FRAMES;
		boss.sprite = (SPRITE_MIMA + 3);
		mima.orb_cx = (boss.x + 80);
		mima.orb_cy = (boss.y + 80);
		mima.orb_radius = 4;
		mima.orb_angle = random.next8();
		mima.orb_angle = uint8_t(mima.orb_angle - 3);
		return;
	}
	if (boss.frame < 80) {
		return;
	}
	if (boss.frame == 80) {
		sounds.play(SOUND_SLASH);
		boss.sprite = (SPRITE_MIMA + 6);
		uint8_t angle = mima.orb_angle;
		for (int i = 0; i < 4; i++) {
			const int ox = (mima.orb_cx + ((mima.orb_radius * cos256(angle)) >> 8));
			const int oy = (mima.orb_cy + ((mima.orb_radius * sin256(angle)) >> 8));
			mima.orbs[i] = { 1, ox, oy, ox, oy };
			angle = uint8_t(angle + 0x40);
		}
		mima.orb_angle = uint8_t(mima.orb_angle - 3);
		return;
	}
	mima.orb_radius += 2;
	const int threshold = (0xB4 - (int(rank) << 4));
	uint8_t angle = mima.orb_angle;
	for (int i = 0; i < 4; i++) {
		const int ox = (mima.orb_cx + ((mima.orb_radius * cos256(angle)) >> 8));
		const int oy = (mima.orb_cy + ((mima.orb_radius * sin256(angle)) >> 8));
		mima.orbs[i].x = ox;
		mima.orbs[i].y = oy;
		if ((mima.orb_radius > threshold) && ((boss.frame & 3) == 0)) {
			sounds.play(SOUND_ENEMY_KILLED);
			if ((ox > 0) && (ox < 0x1A0) && (oy > 0) && (oy < 0x190)) {
				const uint8_t shot_angle = uint8_t(
					(i << 6) + mima.orb_angle + (mima.enraged ? 0x60 : 0x40)
				);
				pellets_add(ox, oy, shot_angle, BULLETS_1, 0x80);
			}
		}
		angle = uint8_t(angle + 0x40);
	}
	if (mima.orb_radius > 0x1CC) {
		for (int i = 0; i < 4; i++) {
			mima.orbs[i].state = 0;
		}
		boss.frame = 0;
		boss.sprite = SPRITE_MIMA;
	}
	mima.orb_angle = uint8_t(mima.orb_angle - 3);
}

void World::mima_attack_form2_fan() {
	if (boss.frame < 50) {
		return;
	}
	if (boss.frame == 50) {
		mima.form2_angle = 0;
		boss.emblem_frames = EMBLEM_FRAMES;
		return;
	}
	if (boss.frame < 150) {
		if (boss.frame & 1) {
			sounds.play(SOUND_ENEMY_KILLED);
			bullets_add(
				(boss.x + 64), (boss.y + 44), mima.form2_angle, 0x23, 0x32,
				SPRITE_BULLET_BALL
			);
			mima.form2_angle = uint8_t(mima.form2_angle + mima.form2_fan_step);
		}
		return;
	}
	boss.frame = 0;
}

void World::mima_attack_form2_chaos() {
	const int mx = (boss.x + 64);
	const int my = (boss.y + 44);
	if (boss.frame < 50) {
		return;
	}
	if (boss.frame == 50) {
		mima.form2_ring_r = 0x1E;
		sounds.play(SOUND_BOMB);
		boss.emblem_frames = EMBLEM_FRAMES;
		return;
	}
	if (boss.frame <= 80) {
		if (boss.frame & 1) {
			mima.form2_ring_r = uint8_t(mima.form2_ring_r - 2);
		}
		if (boss.frame < 80) {
			const uint32_t ring_color = rgba(0xD8C0FF, 200);
			draw.light(
				EFFECT_RING, float(mx), float(my),
				(mima.form2_ring_r * 2.0f), (mima.form2_ring_r * 2.0f), ring_color
			);
			draw.light(
				EFFECT_RING, float(mx), float(my),
				(mima.form2_ring_r * 4.0f), (mima.form2_ring_r * 4.0f), ring_color
			);
			draw.light(
				EFFECT_RING, float(mx), float(my),
				(mima.form2_ring_r * 8.0f), (mima.form2_ring_r * 8.0f), ring_color
			);
		}
		return;
	}
	if (boss.frame < 200) {
		if ((boss.frame & 7) == 0) {
			bullets_add(
				mx, my, 2, BULLETS_RANDOM_ANGLE_AND_SPEED, 0x3C, SPRITE_BULLET_BALL
			);
			pellets_add(mx, my, 2, BULLETS_RANDOM_ANGLE_AND_SPEED, 0x3C);
			sounds.play(SOUND_ENEMY_KILLED);
		} else if ((rank != Rank::EASY) && ((boss.frame & 7) == 4)) {
			bullets_add(
				mx, my, 2, BULLETS_RANDOM_ANGLE_AND_SPEED, 0x3C, SPRITE_BULLET_BALL
			);
			pellets_add(mx, my, 2, BULLETS_RANDOM_ANGLE_AND_SPEED, 0x3C);
		}
		return;
	}
	boss.frame = 0;
}

void World::mima_attack_form2_aimed() {
	if (boss.frame < 50) {
		return;
	}
	if (boss.frame == 50) {
		boss.emblem_frames = EMBLEM_FRAMES;
	}
	if (boss.frame < 190) {
		const int mx = (boss.x + 64);
		const int my = (boss.y + 44);
		if ((boss.frame & 0x1F) == 0) {
			bullets_add(mx, my, 0, 0x17, 0x5A, SPRITE_BULLET_BALL);
		} else if ((boss.frame & 0x1F) == 0x10) {
			bullets_add(mx, my, 0, 0x11, 0x5A, SPRITE_BULLET_BALL);
		}
		return;
	}
	boss.frame = 0;
}

void World::mima_advance() {
	if (boss.frame == 0) {
		if ((boss.damage >= mima.phase_hp) || (mima.attack_count > mima.max_attacks)) {
			mima.phase++;
			mima.vulnerable = 0;
			mima.attack_count = 0;
		} else {
			mima.attack_count++;
			if (mima.attack_count >= mima.min_attacks) {
				mima.vulnerable = 1;
			}
			// Quirk: when enraged, the original wraps past 7 back to 0, so
			// entry 8 (pinwheel) is never picked in phase 7.
			int next = (mima.attack + 1);
			if (!mima.enraged) {
				if (next >= mima.attacks_count) {
					next = 0;
				}
			} else if (next > 7) {
				next = 0;
			}
			mima.attack = next;
			if (boss.y < 48) {
				mima.vertical_step = 1;
			} else if (boss.y > 64) {
				mima.vertical_step = -1;
			} else {
				mima.vertical_step = (1 - (random.next8() % 3));
			}
		}
	}
	if (boss.frame < 10) {
		boss.y += mima.vertical_step;
	}
}

bool World::mima_update() {
	boss.x_before = boss.x;
	boss.y_before = boss.y;
	boss.frame++;
	homing_x = (boss.x + (MIMA_W / 2));
	homing_y = (boss.y + 56);

	mima_bg_draw();
	boss_draw_emblem((boss.x + (MIMA_W / 2)), (boss.y + 64));

	const int f = boss.frame;
	switch (mima.phase) {
	case 0:
		mima.bg_outer_r = uint8_t(f / 2);
		mima.bg_inner_r = uint8_t(f / 3);
		palette.colors[0] = { uint8_t(f / 2), 0, uint8_t(f / 2) };
		if (f > 100) {
			mima.bg_inner_base = mima.bg_inner_r;
			mima.bg_pulse = 0;
			mima.phase = 1;
			boss.frame = 0;
			mima.attack = (random.next8() % 3);
			mima.attack_count = 0;
			mima.phase_hp = 0x258; // 600
			mima.min_attacks = 2;
			mima.max_attacks = 10;
			mima.attacks_count = 3;
			boss.damage = 0;
			boss.ring_frame = 0;
		}
		break;
	case 1:
		switch (mima.attack) {
		case 0: mima_attack_sweep(); break;
		case 1: mima_attack_beam(); break;
		case 2: mima_attack_orbs_bounce(); break;
		}
		mima_advance();
		break;
	case 2:
		mima.bg_outer_r = uint8_t((f / 4) + 50);
		mima.bg_inner_r = uint8_t((f / 5) + 30);
		mima_drop_items();
		palette.colors[0] = { uint8_t(51 - (f / 2)), uint8_t(f / 2), 50 };
		if (f > 100) {
			mima.phase = 3;
			boss.frame = 0;
			mima.attack = (random.next8() % 3);
			mima.attack_count = 0;
			mima.bg_inner_base = mima.bg_inner_r;
			mima.phase_hp = 0x2BC; // 700
			mima.min_attacks = 2;
			mima.max_attacks = 12;
			mima.attacks_count = 3;
			boss.damage = 0;
			boss.ring_frame = 0;
		}
		break;
	case 3:
		switch (mima.attack) {
		case 0: mima_attack_spiral(); break;
		case 1: mima_attack_symmetric(); break;
		case 2: mima_attack_orbs_burst(); break;
		}
		mima_advance();
		break;
	case 4:
		mima.bg_outer_r = uint8_t((f / 4) + 75);
		mima.bg_inner_r = uint8_t((f / 5) + 50);
		mima_drop_items();
		palette.colors[0] = {
			uint8_t(f / 2), uint8_t(51 - (f / 2)), uint8_t(51 - (f / 2))
		};
		if (f > 100) {
			mima.phase = 5;
			boss.frame = 0;
			mima.attack = (random.next8() % 3);
			mima.bg_inner_base = mima.bg_inner_r;
			mima.attack_count = 0;
			mima.phase_hp = 0x320; // 800
			mima.min_attacks = 2;
			mima.max_attacks = 12;
			mima.attacks_count = 3;
			boss.damage = 0;
			boss.ring_frame = 0;
		}
		break;
	case 5:
		switch (mima.attack) {
		case 0: mima_attack_bounce_stars(); break;
		case 1: mima_attack_dual_spread(); break;
		case 2: mima_attack_pinwheel(); break;
		}
		mima_advance();
		break;
	case 6:
		mima.bg_outer_r = uint8_t((f / 4) + 100);
		mima.bg_inner_r = uint8_t((f / 5) + 70);
		mima_drop_items();
		palette.colors[0] = { uint8_t(51 - (f / 2)), 0, 0 };
		if (f > 100) {
			mima.bg_inner_base = mima.bg_inner_r;
			mima.phase = 7;
			boss.frame = 0;
			mima.attack = (random.next8() & 7);
			mima.attack_count = 0;
			mima.phase_hp = 0x5DC; // 1500
			mima.min_attacks = 3;
			mima.max_attacks = 200;
			mima.attacks_count = 9;
			mima.enraged = true;
			boss.damage = 0;
			mima.bg_color_dim = 2;
			boss.ring_frame = 0;
		}
		break;
	case 7:
		switch (mima.attack) {
		case 0: mima_attack_bounce_stars(); break;
		case 1: mima_attack_orbs_bounce(); break;
		case 2: mima_attack_spiral(); break;
		case 3: mima_attack_beam(); break;
		case 4: mima_attack_symmetric(); break;
		case 5: mima_attack_orbs_burst(); break;
		case 6: mima_attack_sweep(); break;
		case 7: mima_attack_dual_spread(); break;
		case 8: mima_attack_pinwheel(); break;
		}
		mima_advance();
		break;
	case 9:
		switch (mima.attack) {
		case 0: mima_attack_form2_fan(); break;
		case 1: mima_attack_form2_chaos(); break;
		case 2: mima_attack_form2_aimed(); break;
		}
		mima_advance();
		if (boss.frame == 1) {
			boss.y = 64;
		}
		if (boss.frame < 30) {
			boss.x += (((boss.x + 64) < player.left) ? 1 : -1);
		}
		break;
	}

	mima_check_hits();
	mima_draw();
	mima_orbs_update();
	if (mima.phase & 1) {
		const int left = (mima.phase_hp - boss.damage);
		const float health = ((left < 0) ? 0.0f : (float(left) / mima.phase_hp));
		boss_draw_health_at(
			(boss.x + (MIMA_W / 2)), (boss.y + 64), health, boss.ring_frame, 148, false
		);
	}

	if (mima.phase == 8) {
		bullets_clear();
		for (auto &shot : shots) {
			shot.slot = Slot::FREE;
		}
		for (auto &orb : mima.orbs) {
			orb = {};
		}
		palette.tone = Palette::TONE_NORMAL;
		slowdown = 1;
		shake = 0;
		dialogue_start(Dialogue::Mode::MID_BOSS);
		return false;
	}
	if (mima.phase == 10) {
		bullets_clear();
		for (auto &shot : shots) {
			shot.slot = Slot::FREE;
		}
		palette.tone = Palette::TONE_NORMAL;
		slowdown = 1;
		shake = 0;
		music = Music::NONE;
		return true;
	}
	return false;
}
