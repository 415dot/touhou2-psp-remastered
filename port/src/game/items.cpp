#include "world.hpp"

namespace {

constexpr int ITEM_SIZE = 16;
constexpr int GRAVITY = 1;
constexpr int MISS_ITEMS = 5;
constexpr int OVERFLOW_MAX = 42;
constexpr uint32_t GLOWS[5] = { 0xFF4040, 0x5090FF, 0x60E070, 0xFF6040, 0xFF60C0 };
constexpr uint16_t OVERFLOW_POINTS[OVERFLOW_MAX + 1] = {
	1, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100,
	150, 200, 250, 300, 350, 400, 450, 500, 550, 600, 650, 700, 750, 800, 850,
	900, 950, 1000, 1050, 1100, 1200, 1250, 1280,
};

}

void World::items_add(int left, int top, ItemType type) {
	if (item_big_power_override && (type < ItemType::BOMB)) {
		item_big_power_override--;
		type = ItemType::BIG_POWER;
	}
	if ((player.lives == Player::LIVES_MAX) && (type == ItemType::EXTRA_LIFE)) {
		type = ItemType::BOMB;
	}
	for (auto &item : items) {
		if (item.slot == Slot::FREE) {
			item = {
				Slot::ALIVE, type, int16_t(left), int16_t(to_subpixels(top)), 0, -48
			};
			return;
		}
	}
}

void World::items_add_random(int left, int top) {
	static constexpr ItemType P = ItemType::POWER;
	static constexpr ItemType O = ItemType::POINT;
	static constexpr ItemType RING[10] = { P, O, P, O, O, P, P, O, O, P };
	if (item_big_power_override) {
		item_big_power_override--;
		items_add(left, top, ItemType::BIG_POWER);
		return;
	}
	if ((item_drops++ % 3) != 0) {
		return;
	}
	const bool lucky = ((random.next16() & 511) == 18);
	items_add(left, top, (lucky ? ItemType::BOMB : RING[item_next]));
	item_next = ((item_next + 1) % 10);
}

void World::items_add_miss(bool game_over) {
	static constexpr int8_t SIDE_VY[MISS_ITEMS] = { -80, -68, -56, -44, -32 };
	static constexpr int8_t CENTER_VY[MISS_ITEMS] = { -56, -68, -80, -68, -56 };
	const int side = (
		(player.left <= (PLAYFIELD_LEFT + (PLAYFIELD_W / 4))) ? -1 :
		(player.left <= (PLAYFIELD_LEFT + ((PLAYFIELD_W / 12) * 7))) ? 0 : 1
	);
	bool big_power_due = true;
	int added = 0;
	for (auto &item : items) {
		if (item.slot != Slot::FREE) {
			continue;
		}
		ItemType type = ItemType::BIG_POWER;
		if (!game_over) {
			if (
				big_power_due && ((random.next8() % (MISS_ITEMS - added)) == 0)
			) {
				big_power_due = false;
			} else {
				type = ItemType(random.next8() % 2);
			}
		}
		item.slot = Slot::ALIVE;
		item.type = type;
		item.left = player.left;
		item.top = to_subpixels(player.top);
		item.vx = (side ? (side * -2) : (added - 2));
		item.vy = (side ? SIDE_VY : CENTER_VY)[added];
		if (++added >= MISS_ITEMS) {
			break;
		}
	}
}

void World::item_collect(Item &item, int top) {
	int points = 0;
	switch (item.type) {
	case ItemType::POWER:
		if (player.power < Player::POWER_MAX) {
			player.power++;
			player_set_shot_level();
			player.power_overflow = 0;
		} else {
			if (player.power_overflow < OVERFLOW_MAX) {
				player.power_overflow++;
			}
			collect_skill++;
		}
		collect_skill++;
		points = OVERFLOW_POINTS[player.power_overflow];
		break;
	case ItemType::POINT:
		point_items++;
		if (top <= (PLAYFIELD_TOP + 48)) {
			collect_skill += 8;
			points = 5120;
		} else {
			points = (2800 - (top * 7));
			collect_skill += ((points >= 2000) ? 4 : ((points >= 1000) ? 2 : 1));
		}
		break;
	case ItemType::BOMB:
		if (player.bombs < Player::BOMBS_MAX) {
			player.bombs++;
			points = 1000;
		} else {
			points = 6553;
			collect_skill += 16;
		}
		break;
	case ItemType::BIG_POWER:
		if (player.power < (Player::POWER_MAX - 10)) {
			player.power += 10;
			player.power_overflow = 0;
		} else {
			player.power = Player::POWER_MAX;
			player.power_overflow += 5;
			if (player.power_overflow > OVERFLOW_MAX) {
				player.power_overflow = OVERFLOW_MAX;
			}
		}
		points = OVERFLOW_POINTS[player.power_overflow];
		player_set_shot_level();
		break;
	case ItemType::EXTRA_LIFE:
		if (player.lives < Player::LIVES_MAX) {
			player.lives++;
			sounds.play(SOUND_EXTEND);
		}
		break;
	}
	if (points) {
		point_numbers_add((item.left - 12), top, points);
	}
	score_delta += ((rank >= Rank::HARD)
		? (points << (int(rank) - int(Rank::NORMAL)))
		: points
	);
	item.slot = Slot::REMOVED;
	sounds.play(SOUND_ITEM);
	if (collect_skill >= 32) {
		item_skill++;
		collect_skill -= 32;
	}
	effects.item_taken((item.left + 8), (top + 8), GLOWS[int(item.type)]);
}

void World::items_update() {
	static constexpr uint8_t SPRITES[5] = {
		SPRITE_ITEM, (SPRITE_ITEM + 1), (SPRITE_ITEM + 2), (SPRITE_ITEM + 3),
		SPRITE_ITEM_1UP
	};
	for (auto &item : items) {
		if (item.slot != Slot::ALIVE) {
			continue;
		}
		if (item.vy <= 0) {
			item.left += item.vx;
		}
		item.top += item.vy;
		int top = to_pixel(item.top);
		if (top < (PLAYFIELD_TOP - ITEM_SIZE)) {
			top = (PLAYFIELD_TOP - ITEM_SIZE);
			item.top = to_subpixels(top);
		} else if (top >= PLAYFIELD_BOTTOM) {
			item.slot = Slot::REMOVED;
			item_drop_cycle++;
			if ((item_drop_cycle & 0x0F) == 0) {
				item_skill--;
			}
			continue;
		}
		if (
			(item.left <= (PLAYFIELD_LEFT - ITEM_SIZE)) ||
			(item.left >= PLAYFIELD_RIGHT)
		) {
			item.slot = Slot::REMOVED;
			continue;
		}
		item.vy += GRAVITY;
		if (
			!player.hit &&
			(item.left >= (player.left - 8)) && (item.left <= (player.left + 24)) &&
			(top >= player.top) && (top <= (player.top + (Player::H / 2)))
		) {
			item_collect(item, top);
			continue;
		}
		draw.moving(((item.vy <= 0) ? (item.vx * 16) : 0), item.vy);
		draw.light(
			EFFECT_GLOW, (item.left + 8), (top + 8), 32, 32,
			rgba(GLOWS[int(item.type)], 130)
		);
		draw.sprite(item.left, top, SPRITES[int(item.type)]);
	}
	draw.still();
	point_numbers_update();
}

void World::point_numbers_add(int left, int top, int points) {
	for (auto &number : point_numbers) {
		if (number.slot == Slot::FREE) {
			number = {
				Slot::ALIVE, 0, int16_t(left), int16_t(top), uint16_t(points)
			};
			return;
		}
	}
}

void World::point_numbers_update() {
	constexpr int DIGIT_W = 8;
	for (auto &number : point_numbers) {
		if (number.slot != Slot::ALIVE) {
			continue;
		}
		if (number.age > 6) {
			number.top--;
			if (number.age > 24) {
				number.slot = Slot::REMOVED;
				continue;
			}
		}
		number.age++;

		int left = number.left;
		bool started = false;
		for (int power = 1000; power; power /= 10) {
			const int digit = ((number.points / power) % 10);
			started |= (digit != 0);
			if (started) {
				draw.small(left, number.top, (SMALL_NUMERAL + digit), COLOR_WHITE);
			}
			left += DIGIT_W;
		}
		// Points are counted in tens.
		draw.small(left, number.top, SMALL_NUMERAL, COLOR_WHITE);
		if (rank >= Rank::HARD) {
			const int factor = (1 << (int(rank) - int(Rank::NORMAL)));
			draw.small((left + DIGIT_W), number.top, SMALL_TIMES, COLOR_WHITE);
			draw.small(
				(left + (2 * DIGIT_W)), number.top, (SMALL_NUMERAL + factor),
				COLOR_WHITE
			);
		}
	}
}
