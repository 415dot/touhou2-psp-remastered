#include "world.hpp"

namespace {

constexpr int LEFT_MIN = (PLAYFIELD_LEFT - 4);
constexpr int LEFT_MAX = (PLAYFIELD_RIGHT - (Player::W - 6));
constexpr int TOP_MIN = PLAYFIELD_TOP;
constexpr int TOP_MAX = (PLAYFIELD_BOTTOM - (Player::H - 8));

constexpr int SPEED_ALIGNED = 5;
constexpr int SPEED_DIAGONAL = 4;

constexpr int INVINCIBLE_AFTER_MISS = 220;
constexpr int OPTION_POWER_MIN = 8;
constexpr int OPTION_DISTANCE = 48;
constexpr int PERFORMANCE_MIN = -6;

int clamp(int value, int min, int max) {
	return ((value < min) ? min : ((value > max) ? max : value));
}

int sign(int value) {
	return ((value > 0) - (value < 0));
}

}

void World::player_set_shot_level() {
	static constexpr uint8_t LEVELS[21] = {
		0, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 6, 7, 7, 7, 8, 8, 8, 8, 9
	};
	player.shot_level = LEVELS[player.power >> 2];
}

void World::player_control(uint8_t keys) {
	// The original alternates between two pictures, and moves the fastest type
	// one pixel less in every second one: 4.5 pixels on average, or 3.5 per
	// axis on diagonals.
	const bool shorter = player.odd_frame;
	player.odd_frame = !player.odd_frame;
	player.left_before = player.left;

	if (
		player.invincible_through_bomb ||
		(player.invincible_frames && !player.missing)
	) {
		player.hit = false;
	}
	if (player.hit) {
		return;
	}
	int x = 0;
	int y = 0;
	player.sprite = SPRITE_PLAYER;
	switch (keys & KEYS_MOVEMENT) {
	case KEY_UP:    y = -SPEED_ALIGNED; break;
	case KEY_DOWN:  y = +SPEED_ALIGNED; break;
	case KEY_LEFT:  x = -SPEED_ALIGNED; break;
	case KEY_RIGHT: x = +SPEED_ALIGNED; break;
	case (KEY_UP | KEY_LEFT):    x = -SPEED_DIAGONAL; y = -SPEED_DIAGONAL; break;
	case (KEY_UP | KEY_RIGHT):   x = +SPEED_DIAGONAL; y = -SPEED_DIAGONAL; break;
	case (KEY_DOWN | KEY_LEFT):  x = -SPEED_DIAGONAL; y = +SPEED_DIAGONAL; break;
	case (KEY_DOWN | KEY_RIGHT): x = +SPEED_DIAGONAL; y = +SPEED_DIAGONAL; break;
	default:
		// Opposing directions cancel all movement, even together with a third.
		break;
	}
	if (x) {
		player.sprite = ((x < 0) ? SPRITE_PLAYER_LEFT : SPRITE_PLAYER_RIGHT);
	}
	if (shorter) {
		x -= sign(x);
		y -= sign(y);
	}
	player.left = clamp((player.left + x), LEFT_MIN, LEFT_MAX);
	player.top = clamp((player.top + y), TOP_MIN, TOP_MAX);

	// The options lag behind.
	player.option_left = (player.left - 16 - x);
	player.option_top = (player.top + 16 - y);

	player_shoot(keys);
	if (keys & KEY_BOMB) {
		bomb_start();
	}
}

void World::player_shoot(uint8_t keys) {
	constexpr uint8_t IDLE = 0xFF;
	constexpr int FRAMES_BETWEEN = 8;
	constexpr int FOCUS_MAX = 26;
	Player &p = player;
	const bool strongest = (p.shot_level == Player::SHOT_LEVEL_MAX);
	const int sprite = (strongest ? 48 : 52);

	// Two interleaved volleys. Releasing the key early finishes the first one.
	if (keys & KEY_SHOT) {
		if (p.volley_a == IDLE) {
			p.volley_a = 0;
			p.volley_a_wait = 0;
		} else if (p.volley_b == IDLE) {
			p.volley_b = 0;
			p.volley_b_wait = 0;
		}
	} else if (p.volley_a >= 3) {
		p.volley_a = IDLE;
		p.volley_b = 4;
	} else if (p.volley_b >= 2) {
		p.volley_b = IDLE;
	}

	if (p.volley_a != IDLE) {
		if (p.volley_a_wait == 0) {
			shots_add(sprite);
			sounds.play(SOUND_SHOT);
			p.volley_a_wait = FRAMES_BETWEEN;
			p.volley_a++;
			return;
		}
		p.volley_a_wait--;
	}
	if (p.volley_b >= 2) {
		return;
	}
	if (p.volley_b_wait != 0) {
		sounds.play(SOUND_SHOT);
		p.volley_b_wait--;
		return;
	}
	if (strongest) {
		if (keys & KEY_DOWN) {
			p.shot_focus = clamp((p.shot_focus + 5), 0, FOCUS_MAX);
		} else if (!(keys & KEYS_MOVEMENT)) {
			p.shot_focus = clamp((p.shot_focus - 5), 0, FOCUS_MAX);
		}
	}
	shots_add(sprite);
	p.volley_b_wait = FRAMES_BETWEEN;
	p.volley_b++;
}

void World::player_draw(int sprite) {
	draw.sprite(player.left, player.top, sprite);
}

void World::player_update() {
	if (
		player.invincible_through_bomb ||
		(player.invincible_frames && !player.missing)
	) {
		player.hit = false;
	}
	if (player.invincible_frames > 0) {
		player.invincible_frames--;
	}
	shots_update();
	if (player.hit) {
		player_miss_update();
		return;
	}
	if ((player.invincible_frames & 3) < 3) {
		player_draw(player.sprite);
	}
	if (player.power >= OPTION_POWER_MIN) {
		draw.sprite(player.option_left, player.option_top, SPRITE_OPTION);
		draw.sprite(
			(player.option_left + OPTION_DISTANCE), player.option_top, SPRITE_OPTION
		);
	}
}

void World::player_miss_update() {
	constexpr int FRAME_FADED = 24;
	constexpr int FRAME_RESPAWN = 43;
	constexpr int FRAME_RESPAWNED = 68;
	Player &p = player;
	const auto burst = [&](int count) {
		sparks_add(p.center_x(), p.center_y(), 128, count, true);
	};

	if (p.miss_frame == 0) {
		sounds.play(SOUND_MISS);
		p.missing = true;
		stage_misses++;
		score_commit();
		burst(16);
	}
	p.miss_frame++;
	if (p.miss_frame < FRAME_FADED) {
		player_draw(SPRITE_PLAYER_MISS + (p.miss_frame >> 2));
	} else if (p.miss_frame == FRAME_FADED) {
		p.invincible_frames = INVINCIBLE_AFTER_MISS;
		if (performance > 2) {
			performance = 0;
		} else {
			performance -= 2;
			if (performance < PERFORMANCE_MIN) {
				performance = PERFORMANCE_MIN;
			}
		}
		burst(32);
		if (p.lives == 0) {
			p.miss_frame = 0;
			items_add_miss(true);
			p.hit = false;
			phase = Phase::GAME_OVER;
			phase_frame = 0;
		} else {
			static constexpr uint8_t POWER_AFTER_MISS[10] = {
				1, 1, 4, 8, 16, 24, 32, 40, 52, 64
			};
			p.power = POWER_AFTER_MISS[p.shot_level];
			player_set_shot_level();
			items_add_miss(false);
		}
	} else if (p.miss_frame < FRAME_RESPAWN) {
		p.top += 4;
	} else if (p.miss_frame == FRAME_RESPAWN) {
		p.lives--;
		p.bombs = 3;
		if (p.lives == 0) {
			p.bombs += 2;
		}
		burst(16);
		p.left = Player::LEFT_START;
		p.top = (PLAYFIELD_BOTTOM + 32 - Player::H - 2);
	} else if (p.miss_frame < FRAME_RESPAWNED) {
		p.top -= 2;
		player_draw(SPRITE_PLAYER);
	} else {
		p.miss_frame = 0;
		p.missing = false;
		p.hit = false;
	}
}
