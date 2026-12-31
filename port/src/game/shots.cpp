#include "world.hpp"

namespace {

constexpr int SPEED = 12;
constexpr int DAMAGE_BY_LEVEL[10] = { 5, 5, 4, 4, 3, 3, 3, 2, 2, 1 };
constexpr int NORMAL_SPRITE = 52;
constexpr int FOCUSED_SPRITE = 54;
constexpr int BLINKING_SPRITE_MIN = 50;

// Only the first ones can hit anything.
constexpr int SHOTS_WITH_DAMAGE = 35;

}

void World::shots_add(int sprite) {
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
		if (i == 2 && (player.shot_level == Player::SHOT_LEVEL_MAX)) {
			sprite = NORMAL_SPRITE;
		} else if (i == 4) {
			sprite = ((player.shot_level == Player::SHOT_LEVEL_MAX)
				? FOCUSED_SPRITE
				: sprite
			);
		}
		shot.slot = Slot::ALIVE;
		shot.hit = 0;
		shot.sprite = sprite;
		shot.x = to_subpixels(player.left + pattern[i].x);
		shot.y = to_subpixels(player.top + 32);
		shot.vx = ((cos256(pattern[i].angle) * SPEED) >> 4);
		shot.vy = ((sin256(pattern[i].angle) * SPEED) >> 4);
		i++;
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
		shot.blink++;
		draw.moving(shot.vx, shot.vy);
		if (!shot.hit) {
			draw.light(
				EFFECT_GLOW, (left + 8), (top + 8), 22, 34, rgba(0xFF7060, 110)
			);

			const bool blinking = (shot.sprite >= BLINKING_SPRITE_MIN);
			draw.sprite(left, top, (shot.sprite + (blinking && (shot.blink & 1))));
		} else if (shot.hit > HIT_CELS) {
			shot.slot = Slot::REMOVED;
		} else {
			draw.sprite(left, top, (SPRITE_SHOT_HIT + shot.hit));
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
		if ((shot.slot != Slot::ALIVE) || shot.hit) {
			continue;
		}
		const int x = to_pixel(shot.x);
		const int y = to_pixel(shot.y);
		if (
			(x <= (left - 8)) || (x >= (left + w)) ||
			(y <= (top - 8)) || (y >= (top - 8 + h))
		) {
			continue;
		}
		damage++;
		// The strongest type goes through everything it hits.
		if (shot.sprite >= BLINKING_SPRITE_MIN) {
			shot.vx >>= 3;
			shot.vy >>= 3;
			shot.hit = 2;
			damage += DAMAGE_BY_LEVEL[player.shot_level];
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
