#include "world.hpp"

namespace {

constexpr int SPEED = 12;
constexpr int DAMAGE_NORMAL[10] = { 5, 5, 4, 4, 3, 3, 3, 2, 2, 1 };
constexpr int DAMAGE_OPTION[10] = { 2, 2, 2, 2, 2, 1, 1, 1, 1, 1 };
constexpr int DAMAGE_LARGE[10]  = { 0, 0, 8, 8, 7, 7, 6, 5, 4, 3 };
constexpr int LARGE_HIT_SPRITES[6] = { 39, 39, 39, 40, 41, 47 };
constexpr int NORMAL_SPRITE = 52;
constexpr int FOCUSED_SPRITE = 54;
constexpr int BLINKING_SPRITE_MIN = 50;
constexpr int LARGE_SPRITE_MIN = 0x7C;

// Only the first ones can hit anything.
constexpr int SHOTS_WITH_DAMAGE = 35;

void set_main(Shot &shot, const Player &player, int dx, int angle, int sprite, int y_off = 0) {
	shot.slot = Slot::ALIVE;
	shot.hit = 0;
	shot.blink = 0;
	shot.option = false;
	shot.sprite = uint8_t(sprite);
	shot.x = int16_t(to_subpixels(player.left + dx));
	shot.y = int16_t(to_subpixels(player.top + 32) + y_off);
	shot.vx = int16_t((cos256(uint8_t(angle)) * SPEED) >> 4);
	shot.vy = int16_t((sin256(uint8_t(angle)) * SPEED) >> 4);
}

void set_option(
	Shot &shot, const Player &player, int dx, int vx, int vy, int option_sprite
) {
	shot.slot = Slot::ALIVE;
	shot.hit = 1;
	shot.blink = 0;
	shot.option = true;
	shot.sprite = uint8_t(option_sprite);
	shot.x = int16_t(to_subpixels(player.option_left + dx));
	shot.y = int16_t(to_subpixels(player.option_top));
	shot.vx = int16_t(vx);
	shot.vy = int16_t(vy);
}

}

void World::shots_add(int sprite, int option_sprite) {
	switch (shottype) {
	case 0: shots_add_a(sprite); break;
	case 1: shots_add_b(sprite, option_sprite); break;
	default: shots_add_c(sprite, option_sprite); break;
	}
}

void World::shots_add_a(int sprite) {
	struct Pattern { int8_t x; uint8_t angle; };
	Pattern pattern[6];
	int count = 0;
	const auto add = [&](int x, int angle) {
		pattern[count++] = { int8_t(x), uint8_t(angle) };
	};
	const auto free_slots = [&] {
		int n = 0;
		for (const auto &shot : shots) {
			n += (shot.slot == Slot::FREE);
		}
		return n;
	};
	switch (player.shot_level) {
	case 0: add(8, 0xC0); break;
	case 1: add(8, (0xBE + (free_slots() ? (random.next8() & 3) : 0))); break;
	case 2:
		// The random numbers must be drawn in the original's order, and only for
		// shots that find a place.
		for (int i = 0, n = free_slots(); (i < 2) && (i < n); i++) {
			add((i * 16), (0xBC + (random.next8() & 7)));
		}
		break;
	case 3: add(0, 0xC0); add(16, 0xC0); break;
	case 4: add(8, 0xC0); add(8, 0xBB); add(8, 0xC5); break;
	case 5: add(8, 0xC0); add(8, 0xB9); add(8, 0xC7); break;
	case 6:
		add(0, 0xC0);
		add(16, 0xC0);
		for (int i = 2, n = free_slots(); (i < 4) && (i < n); i++) {
			add(8, (0xB1 + (random.next8() & 0x1F)));
		}
		break;
	case 7: add(0, 0xC0); add(16, 0xC0); add(8, 0xB8); add(8, 0xC8); break;
	case 8:
		add(8, 0xC0); add(8, 0xB8); add(8, 0xC8); add(8, 0xB0); add(8, 0xD0);
		break;
	default:
		add(0, 0xC0);
		add(16, 0xC0);
		add(8, 0xB3);
		add(8, 0xCD);
		add(-24, (0xC0 - player.shot_focus));
		add(40, (0xC0 + player.shot_focus));
		break;
	}

	int i = 0;
	for (auto &shot : shots) {
		if (i >= count) {
			break;
		}
		if (shot.slot != Slot::FREE) {
			continue;
		}
		if ((i == 2) && (player.shot_level == Player::SHOT_LEVEL_MAX)) {
			sprite = NORMAL_SPRITE;
		} else if (i == 4) {
			sprite = ((player.shot_level == Player::SHOT_LEVEL_MAX)
				? FOCUSED_SPRITE
				: sprite
			);
		}
		set_main(shot, player, pattern[i].x, pattern[i].angle, sprite);
		i++;
	}
	option_shots_active = 0;
}

void World::shots_add_b(int sprite, int option_sprite) {
	int main_idx = 0;
	int opt_idx = 0;
	bool main_done = false;
	const int lvl = player.shot_level;

	for (auto &shot : shots) {
		if (shot.slot != Slot::FREE) {
			continue;
		}
		if (!main_done) {
			int dx = 8;
			int angle = 0xC0;
			int max_i = 0;
			int s = sprite;
			switch (lvl) {
			case 0: break;
			case 1: angle = (0xBE + (random.next8() & 3)); break;
			case 2: angle = (0xBC + (random.next8() & 7)); break;
			case 3:
				dx = (main_idx ? 16 : 0);
				angle = (0xBC + (random.next8() & 7));
				max_i = 1;
				break;
			case 4:
				dx = ((main_idx == 1) ? 16 : 0);
				max_i = 1;
				break;
			case 5:
				dx = (main_idx ? 16 : 0);
				angle = (main_idx ? 0xC2 : 0xBE);
				max_i = 1;
				break;
			case 6:
			case 7: {
				const int spread = ((lvl == 7) ? 2 : 0);
				angle = ((main_idx == 0)
					? 0xC0
					: ((main_idx == 1) ? (0xBB - spread) : (0xC5 + spread))
				);
				max_i = 2;
				break;
			}
			case 8:
				if (main_idx == 0) {
					dx = 0;
				} else if (main_idx == 1) {
					dx = 16;
				} else {
					angle = (0xB1 + (random.next8() & 0x1F));
				}
				max_i = 3;
				break;
			default:
				if (main_idx == 0) {
					dx = 0;
				} else if (main_idx == 1) {
					dx = 16;
				} else if (main_idx == 2) {
					s = 0x32;
					dx = 0;
					if (homing_y > 0) {
						angle = (
							angle_towards(player.left, (player.top + 32), homing_x, homing_y) +
							(random.next8() & 7) - 3
						);
					} else {
						angle = 0xB7;
					}
				} else {
					s = 0x32;
					dx = 16;
					if (homing_y > 0) {
						angle = (
							angle_towards(
								(player.left + 16), (player.top + 32), homing_x, homing_y
							) + (random.next8() & 7) - 3
						);
					} else {
						angle = 0xC9;
					}
				}
				max_i = 3;
				break;
			}
			set_main(shot, player, dx, angle, s);
			if (main_idx == max_i) {
				main_done = true;
			} else {
				main_idx++;
			}
			continue;
		}

		if ((lvl < 2) || option_shots_active) {
			break;
		}
		int dx = 0;
		int vx = 0;
		int vy = -4;
		int max_opt = 1;
		if (lvl <= 4) {
			dx = (opt_idx * 48);
			vy = -4;
			max_opt = 1;
		} else if (lvl <= 7) {
			switch (opt_idx) {
			case 0: dx = 0; vx = 0; vy = -16; break;
			case 1: dx = 48; vx = 0; vy = -16; break;
			case 2: dx = -8; vx = -3; vy = -6; break;
			default: dx = 56; vx = 3; vy = -6; break;
			}
			max_opt = 3;
		} else {
			// Quirk: level 8 falls through into level 9's option velocity block in
			// the original, so both levels fire the faster 6-way spread.
			switch (opt_idx) {
			case 0: dx = 0; vx = 0; vy = -54; break;
			case 1: dx = 48; vx = 0; vy = -54; break;
			case 2: dx = -8; vx = -16; vy = -50; break;
			case 3: dx = 56; vx = 16; vy = -50; break;
			case 4: dx = -16; vx = -32; vy = -40; break;
			default: dx = 64; vx = 32; vy = -40; break;
			}
			max_opt = 5;
		}
		set_option(shot, player, dx, vx, vy, option_sprite);
		if (opt_idx == max_opt) {
			option_shots_active = 1;
			break;
		}
		opt_idx++;
	}
}

void World::shots_add_c(int sprite, int option_sprite) {
	shot_c_cycle++;
	const int lvl = player.shot_level;
	// Quirk: the original overwrites level 9's 0x7D with 0x7C for level >= 2.
	const int main_sprite = ((lvl >= 2) ? LARGE_SPRITE_MIN : sprite);
	int main_idx = 0;
	int opt_idx = 0;
	bool main_done = false;

	const bool allow_option = (
		(lvl == 2) ? !option_shots_active :
		(lvl == 3) ? ((shot_c_cycle % 5) == 0) :
		(lvl <= 5) ? ((shot_c_cycle & 3) == 0) :
		(lvl <= 8) ? ((shot_c_cycle % 3) == 0) :
		((shot_c_cycle & 1) == 0)
	);

	for (auto &shot : shots) {
		if (shot.slot != Slot::FREE) {
			continue;
		}
		if (!main_done) {
			int dx = 8;
			int angle = 0xC0;
			int s = main_sprite;
			int y_off = 0;
			int max_i = 0;
			if (lvl <= 2) {
				max_i = 0;
			} else if (lvl <= 5) {
				angle = (0xBE + (random.next8() & 3));
				max_i = 0;
			} else if (lvl <= 8) {
				angle = (0xBC + (random.next8() & 7));
				max_i = 0;
			} else {
				if (main_idx == 0) {
					dx = 8;
					s = main_sprite;
				} else {
					s = 0x31; // piercing red laser
					dx = (((main_idx == 1) || (main_idx == 3)) ? -16 : 32);
					if (main_idx >= 3) {
						y_off = -256;
					}
				}
				max_i = (((shot_c_cycle % 3) == 0) ? 4 : 0);
			}
			set_main(shot, player, dx, angle, s, y_off);
			if (main_idx == max_i) {
				main_done = true;
			} else {
				main_idx++;
			}
			continue;
		}

		if ((lvl < 2) || !allow_option) {
			break;
		}
		int dx = 0;
		int vx = 0;
		int vy = -4;
		int max_opt = 1;
		switch (lvl) {
		case 2:
		case 3:
			dx = (opt_idx * 48);
			vy = -4;
			max_opt = 1;
			break;
		case 4:
			dx = (opt_idx * 48);
			vy = -16;
			max_opt = 1;
			break;
		case 5:
			switch (opt_idx) {
			case 0: dx = 0; vx = 4; vy = -16; break;
			case 1: dx = 48; vx = -4; vy = -16; break;
			case 2: dx = -8; vx = 0; vy = -16; break;
			default: dx = 56; vx = 0; vy = -16; break;
			}
			max_opt = 3;
			break;
		case 6:
			switch (opt_idx) {
			case 0: dx = 0; vx = 6; vy = -24; break;
			case 1: dx = 48; vx = -6; vy = -24; break;
			case 2: dx = -8; vx = 0; vy = -24; break;
			default: dx = 56; vx = 0; vy = -24; break;
			}
			max_opt = 3;
			break;
		case 7:
			switch (opt_idx) {
			case 0: dx = 0; vx = 6; vy = -26; break;
			case 1: dx = 48; vx = -6; vy = -26; break;
			case 2: dx = -8; vx = 0; vy = -26; break;
			default: dx = 56; vx = 0; vy = -26; break;
			}
			max_opt = 3;
			break;
		case 8:
			switch (opt_idx) {
			case 0: dx = 0; vx = 10; vy = -48; break;
			case 1: dx = 48; vx = -10; vy = -48; break;
			case 2: dx = -8; vx = -4; vy = -48; break;
			default: dx = 56; vx = 4; vy = -48; break;
			}
			max_opt = 3;
			break;
		default:
			switch (opt_idx) {
			case 0: dx = -10; vx = -10; vy = -160; break;
			case 1: dx = 48; vx = 10; vy = -160; break;
			case 2: dx = -8; vx = 20; vy = -140; break;
			case 3: dx = 56; vx = -20; vy = -140; break;
			case 4: dx = -16; vx = -7; vy = -120; break;
			default: dx = 64; vx = 7; vy = -120; break;
			}
			max_opt = ((shot_c_cycle & 3) ? 3 : 5);
			break;
		}
		set_option(shot, player, dx, vx, vy, option_sprite);
		if (opt_idx == max_opt) {
			option_shots_active = 1;
			break;
		}
		opt_idx++;
	}
}

void World::shots_update() {
	constexpr int HIT_CELS = 5;
	for (auto &shot : shots) {
		if (shot.slot != Slot::ALIVE) {
			continue;
		}
		shot.x += shot.vx;
		shot.y += shot.vy;
		const int left = to_pixel(shot.x);
		const int top = to_pixel(shot.y);
		if (
			(shot.x <= to_subpixels(16)) || (shot.x >= to_subpixels(418)) ||
			(top > PLAYFIELD_BOTTOM) || (top < 8)
		) {
			shot.slot = Slot::REMOVED;
			continue;
		}
		draw.moving(shot.vx, shot.vy);
		if (shot.option) {
			if (shot.hit <= 1) {
				if (shot.sprite != 0x3B) {
					shot.vy -= 4;
				}
			} else {
				const int period = ((shottype == 2) ? 3 : 4);
				if ((stage_frame % period) == 0) {
					shot.hit++;
					if (shot.hit > 4) {
						shot.slot = Slot::REMOVED;
						continue;
					}
				}
				if (stage_frame & 1) {
					shot.vy /= 2;
				}
			}
			const uint32_t glow = (
				(shot.sprite == 0x37) ? 0xFF5050 :
				((shot.sprite == 0x3B) ? 0xC070FF : 0x60E870)
			);
			draw.light(EFFECT_GLOW, (left + 8), (top + 8), 24, 24, rgba(glow, 110));
			draw.sprite(left, top, (shot.sprite + shot.hit));
			continue;
		}

		shot.blink++;
		if (!shot.hit) {
			const uint32_t glow = (
				(shot.sprite == 0x32) ? 0x60F080 :
				(((shot.sprite == 0x31) || (shot.sprite >= LARGE_SPRITE_MIN))
					? 0xFF5030
					: 0xFF7060)
			);
			const float size = ((shot.sprite >= LARGE_SPRITE_MIN) ? 34.0f : 22.0f);
			draw.light(EFFECT_GLOW, (left + 8), (top + 8), size, 34, rgba(glow, 110));
			const bool blinking = (shot.sprite >= BLINKING_SPRITE_MIN);
			draw.sprite(left, top, (shot.sprite + (blinking && (shot.blink & 1))));
		} else if (shot.hit > HIT_CELS) {
			shot.slot = Slot::REMOVED;
		} else {
			if (shot.sprite >= LARGE_SPRITE_MIN) {
				draw.sprite(left, top, LARGE_HIT_SPRITES[shot.hit]);
			} else {
				draw.sprite(left, top, (SPRITE_SHOT_HIT + shot.hit));
			}
			if (!(stage_frame & 3)) {
				shot.hit++;
			}
		}
	}
	draw.still();
}

int World::hits(int left, int top, int w, int h) {
	int damage = 0;
	for (int i = 0; i < SHOTS_WITH_DAMAGE; i++) {
		Shot &shot = shots[i];
		if (shot.slot != Slot::ALIVE) {
			continue;
		}
		const int x = to_pixel(shot.x);
		const int y = to_pixel(shot.y);
		if (shot.option) {
			if (
				(x <= left) || (x >= (left + w)) ||
				(y <= (top - 8)) || (y >= (top - 8 + h))
			) {
				continue;
			}
			if (shot.hit == 1) {
				sparks_add(x, y, 40, 1, false);
				effects.shot_hit((x + 8), (y + 8));
				shot.hit = 2;
			}
			damage += DAMAGE_OPTION[player.shot_level];
			continue;
		}
		if (shot.hit) {
			continue;
		}
		if (
			(x <= (left - 8)) || (x >= (left + w)) ||
			(y <= (top - 8)) || (y >= (top - 8 + h))
		) {
			continue;
		}
		damage++;
		if (shot.sprite >= BLINKING_SPRITE_MIN) {
			shot.vx /= 8;
			shot.vy /= 8;
			if (shot.sprite >= LARGE_SPRITE_MIN) {
				shot.hit = 1;
				shot.x -= 128;
				shot.y -= 128;
				damage += DAMAGE_LARGE[player.shot_level];
			} else {
				shot.hit = 2;
				damage += DAMAGE_NORMAL[player.shot_level];
			}
		}
		sparks_add(x, y, 30, 1, false);
		effects.shot_hit((x + 8), (y + 8));
	}
	if (bomb.active && !(stage_frame & bomb_hit_mask)) {
		damage++;
	}
	score_delta += damage;
	return damage;
}
