#include "world.hpp"

namespace {

constexpr int SIZE = 64;
constexpr int START_X = (PLAYFIELD_CENTER_X - (SIZE / 2));
constexpr int START_Y = (PLAYFIELD_TOP + 32);
constexpr int EXPLOSION_FRAMES = 96;
constexpr int SECOND_EXPLOSION = 24; // frames after the first
constexpr int INVINCIBLE_AFTER_DEFEAT = 200;
constexpr int COLOR_SHADOW = 14;

// Which way she leans depends on the direction of a dash.
enum MeiraSprite {
	STANDS = SPRITE_MEIRA,
	GATHERS,
	STRIKES,
	RISES, // two, by direction
	THROWS = (SPRITE_MEIRA + 5),
	SHADOW,
	DIVES, // two, by direction
};

constexpr int GROUP_1_RANDOM = 0x1A;

}

void World::meira_start() {
	const int frame = boss.frame;
	boss = {};
	boss.frame = frame;
	boss.x = boss.x_before = START_X;
	boss.y = boss.y_before = START_Y;
	boss.sprite = STANDS;
	meira = {};
	bullet_turns_max = 2;
	stage_frame = 0;
}

void World::meira_dash(int dx, int dy) {
	constexpr int LEFT_MIN = (PLAYFIELD_LEFT - 16);
	constexpr int LEFT_MAX = (PLAYFIELD_RIGHT - 48);
	const int16_t from_x = (boss.x + 12);
	const int16_t from_y = (boss.y + 12);
	boss.x += (meira.mirrored ? -dx : dx);
	boss.x = ((boss.x < LEFT_MIN) ? LEFT_MIN : boss.x);
	boss.x = ((boss.x > LEFT_MAX) ? LEFT_MAX : boss.x);
	boss.y += dy;
	// Not in the original: no piece bursts before an older one. The line would
	// have a gap behind each corner otherwise.
	const Slash &last = meira.slashes[meira.last_slash];
	const uint8_t last_wait = ((last.slot == Slot::ALIVE) ? last.wait : 0);
	const uint8_t wait = ((meira.slash_wait < last_wait)
		? last_wait
		: meira.slash_wait
	);
	for (auto &slash : meira.slashes) {
		if (slash.slot == Slot::FREE) {
			slash = {
				Slot::ALIVE, meira.slash_group, meira.slash_speed, wait, 0,
				int16_t(boss.x + 12), int16_t(boss.y + 12), from_x, from_y
			};
			meira.last_slash = (&slash - meira.slashes);
			return;
		}
	}
}

// Each attack is over when it sets [boss.frame] to 0.
void World::meira_attack() {
	Meira &m = meira;
	int &frame = boss.frame;
	const bool easy = (rank == Rank::EASY);
	const uint8_t group_aimed = (easy ? BULLETS_3_MEDIUM_AIMED : 0x17);
	const uint8_t group_down = (easy ? 0x09 : 0x15);

	const auto finish = [&] {
		boss.sprite = STANDS;
		frame = 0;
	};
	const auto gather = [&] {
		sounds.play(SOUND_BOMB);
		boss.sprite = GATHERS;
		boss.emblem_frames = 100;
	};
	const auto face_player = [&] {
		m.mirrored = ((boss.x + 16) < player.left);
	};
	const auto dash = [&](int dx, int dy, int wait_more) {
		meira_dash(dx, dy);
		m.slash_wait += wait_more;
	};
	const auto fire = [&](uint8_t angle, uint8_t group, int speed) {
		pellets_add((boss.x + 24), (boss.y + 32), angle, group, speed);
	};
	const auto throw_ball = [&](int sprite) {
		bullets_add(
			(boss.x + 24), (boss.y + 24), random.next8(), MOTION_BOUNCE, 54, sprite
		);
	};

	switch ((m.phase * 4) + m.attack) {
	case 0: // Falls down onto the player's height.
		if (frame == 10) {
			gather();
		} else if (frame == 50) {
			sounds.play(SOUND_ENEMY_KILLED);
			boss.sprite = STRIKES;
		} else if ((frame > 50) && (frame <= 90)) {
			boss.y += 6;
		} else if (frame > 90) {
			finish();
		}
		break;

	case 1: { // Dashes back up in a zigzag, then across the screen.
		const int y_before = boss.y;
		if (frame < 20) {
			break;
		} else if (frame == 20) {
			face_player();
			boss.sprite = (RISES + m.mirrored);
			m.slash_group = BULLETS_1_AIMED;
			m.slash_speed = 0x40;
			m.slash_wait = 16;
		} else if (frame <= 32) {
			dash(-8, -8, 2);
		} else if (frame < 56) {
			boss.sprite = STANDS;
		} else if (frame == 56) {
			boss.sprite = (RISES + 1 - m.mirrored);
			m.slash_wait = 16;
		} else if (frame == 57) {
			dash(8, -8, 2);
			if (y_before > START_Y) {
				frame = 56;
			}
		} else if (frame < 80) {
			boss.sprite = STANDS;
		} else if (frame == 80) {
			boss.sprite = (DIVES + 1 - m.mirrored);
			m.slash_wait = 16;
		} else if ((boss.x > PLAYFIELD_LEFT) && (boss.x < (PLAYFIELD_RIGHT - SIZE))) {
			dash(8, 8, 2);
		} else if (y_before > START_Y) {
			boss.y -= 2;
			boss.sprite = STANDS;
		} else {
			frame = 0;
		}
		break;
	}

	case 2: // A V whose slashes all burst together.
		if (frame == 50) {
			gather();
			m.slash_group = GROUP_1_RANDOM;
		} else if (frame < 99) {
			break;
		} else if (frame == 99) {
			sounds.play(SOUND_ENEMY_KILLED);
			boss.sprite = (DIVES + 1 - m.mirrored);
			m.slash_wait = 80;
		} else if (frame < 120) {
			dash(-8, 8, -1);
		} else if (frame < 136) {
			boss.sprite = (RISES + m.mirrored);
			m.slash_wait--;
			if (frame == 135) {
				sounds.play(SOUND_ENEMY_KILLED);
			}
		} else if (frame < 156) {
			dash(-8, -8, -1);
		} else if (boss.x != START_X) {
			boss.sprite = STANDS;
			boss.x += (m.mirrored ? -2 : 2);
		} else {
			frame = 0;
		}
		break;

	case 3: // Faster and faster spreads straight down.
		if (frame == 50) {
			gather();
		} else if (frame == 99) {
			sounds.play(SOUND_ENEMY_KILLED);
			boss.sprite = STRIKES;
			m.bullet_speed = 32;
		} else if ((frame > 99) && (frame < 116)) {
			if (frame & 1) {
				fire(0x40, group_down, m.bullet_speed);
				m.bullet_speed += 11;
			}
		} else if (frame >= 116) {
			finish();
		}
		break;

	case 4: // The same at the player, while returning to the center.
		if (frame == 50) {
			gather();
			m.slash_group = GROUP_1_RANDOM;
		} else if (frame == 99) {
			sounds.play(SOUND_ENEMY_KILLED);
			boss.sprite = STRIKES;
			m.bullet_speed = 32;
		} else if ((frame > 99) && (frame < 120)) {
			if (frame & 1) {
				fire(0x00, group_aimed, m.bullet_speed);
				m.bullet_speed += 11;
			}
			if (boss.x != START_X) {
				boss.x += ((boss.x < START_X) ? 8 : -8);
			}
		} else if (frame >= 120) {
			finish();
		}
		break;

	case 5: // Four dashes that draw a diamond.
		if (frame == 50) {
			face_player();
			gather();
			m.slash_group = GROUP_1_RANDOM;
			m.slash_speed = 0x30;
		} else if (frame < 99) {
			break;
		} else if (frame == 99) {
			sounds.play(SOUND_ENEMY_KILLED);
			boss.sprite = (DIVES + m.mirrored);
			m.slash_wait = 20;
		} else if (frame < 116) {
			dash(-8, 8, 2);
		} else if (frame < 136) {
			boss.sprite = (DIVES + 1 - m.mirrored);
			m.slash_wait = 20;
		} else if (frame < 152) {
			dash(8, 8, 2);
		} else if (frame < 172) {
			boss.sprite = (RISES + 1 - m.mirrored);
			m.slash_wait = 20;
		} else if (frame < 188) {
			dash(8, -8, 2);
		} else if (frame < 208) {
			boss.sprite = (RISES + m.mirrored);
			m.slash_wait = 20;
		} else if (frame < 224) {
			dash(-8, -8, 2);
		} else {
			finish();
		}
		if ((frame == 135) || (frame == 171) || (frame == 207)) {
			sounds.play(SOUND_ENEMY_KILLED);
		}
		break;

	case 6: // Three quick spreads at the player.
		if (frame == 50) {
			gather();
			m.slash_group = GROUP_1_RANDOM;
		} else if ((frame == 99) || (frame == 108) || (frame == 116)) {
			sounds.play(SOUND_ENEMY_KILLED);
			boss.sprite = STRIKES;
			fire(0x00, group_aimed, 74);
		} else if (frame > 116) {
			finish();
		} else if (frame > 99) {
			boss.sprite = GATHERS;
		}
		break;

	case 8: // The first balls that bounce around.
		if (frame == 50) {
			gather();
			bullet_turns_max = 5;
		} else if (frame >= 99) {
			boss.sprite = THROWS;
			for (int i = 0; i < 3; i++) {
				throw_ball(SPRITE_BALL_RED + (i & 1));
			}
			frame = 0;
		}
		break;

	case 9: { // Flies to random places and throws two more at each.
		constexpr int FLIGHT_FRAMES = 64;
		if (frame < 50) {
			break;
		}
		if (frame == 50) {
			for (int i = 0; i < 3; i++) {
				m.shadow_x[i] = boss.x;
				m.shadow_y[i] = boss.y;
			}
			m.to_x = ((random.next16() % 320) + 32);
			m.to_y = (random.next8() + 16);
			m.from_x = boss.x;
			m.from_y = boss.y;
		} else if (frame <= (50 + FLIGHT_FRAMES)) {
			if (!(frame & 7)) {
				for (int i = 0; i < 2; i++) {
					m.shadow_x[i] = m.shadow_x[i + 1];
					m.shadow_y[i] = m.shadow_y[i + 1];
				}
				m.shadow_x[2] = boss.x;
				m.shadow_y[2] = boss.y;
			}
			const int t = (frame - 50);
			boss.x = (m.from_x + (((m.to_x - m.from_x) * t) / FLIGHT_FRAMES));
			boss.y = (m.from_y + (((m.to_y - m.from_y) * t) / FLIGHT_FRAMES));
		} else if (frame < 164) {
			break;
		} else {
			boss.sprite = THROWS;
			boss.emblem_frames = 45;
			throw_ball(SPRITE_BALL_RED);
			throw_ball(SPRITE_BALL_PURPLE);
			frame = 0;
			break;
		}
		for (int i = 0; i < 3; i++) {
			if ((m.shadow_x[i] != boss.x) && (m.shadow_y[i] != boss.y)) {
				draw.silhouette(m.shadow_x[i], m.shadow_y[i], SHADOW, COLOR_SHADOW);
			}
		}
		break;
	}
	}

	if (frame != 0) {
		return;
	}
	// Quirk: she only gets to the next phase after an attack, however much
	// damage she has taken.
	static constexpr int ATTACKS[2] = { 4, 3 };
	if (m.phase == 2) {
		m.attack = 1;
		return;
	}
	m.attack = ((m.attack + 1) % ATTACKS[m.phase]);
	// She doesn't stay at the bottom after the very first attack.
	const bool may_change = ((m.phase == 1) || (m.attack != 1));
	if (
		may_change && (boss.damage > STAGE_RULES[1].boss_attack_changes[m.phase])
	) {
		m.phase++;
		m.attack = 0;
	}
}

// The original puts a small picture on each piece, and they miss each other
// at the corners. Here, the pieces join to one line.
void World::slashes_draw() {
	const struct {
		DrawCommand::Kind kind;
		int width;
		uint32_t color;
	} layers[] = {
		{ DrawCommand::LIGHT, 40, rgba(0xC070FF, 170) },
		{ DrawCommand::TINT, 11, rgba(0x9030D8, 255) },
		{ DrawCommand::TINT, 6, rgba(0xFFFFFF, 255) },
	};
	for (const auto &layer : layers) {
		for (const auto &slash : meira.slashes) {
			if ((slash.slot != Slot::ALIVE) || !slash.wait) {
				continue;
			}
			const int x = (slash.x + 8);
			const int y = (slash.y + 8);
			if (layer.kind == DrawCommand::LIGHT) {
				draw.light(EFFECT_GLOW, x, y, layer.width, layer.width, layer.color);
				continue;
			}
			const float dx = (slash.x - slash.from_x);
			const float dy = (slash.y - slash.from_y);
			draw.tint(
				EFFECT_LINE, (x - (dx / 2)), (y - (dy / 2)),
				__builtin_sqrtf((dx * dx) + (dy * dy)), layer.width, layer.color,
				int(__builtin_atan2f(dy, dx) * (65536 / 6.2831853f))
			);
			// Rounds the corners and both ends.
			draw.tint(
				EFFECT_DISC, x, y, (layer.width - 1), (layer.width - 1), layer.color
			);
		}
	}
}

void World::slashes_update() {
	constexpr int BURST_FRAMES = 32;
	constexpr int SPRITE_BURST = 26;
	slashes_draw();
	for (auto &slash : meira.slashes) {
		if (slash.slot != Slot::ALIVE) {
			continue;
		}
		const int center_x = (slash.x + 8);
		const int center_y = (slash.y + 8);
		if (slash.wait) {
			slash.wait--;
			// Two thirds of the original's size, like the bullets.
			const int dx = (player.center_x() - center_x);
			const int dy = (player.dot_y() - center_y);
			if ((dx >= -5) && (dx <= 5) && (dy >= -5) && (dy <= 5)) {
				player.hit = true;
			}
			continue;
		}
		if (slash.burst_frame < BURST_FRAMES) {
			if (slash.burst_frame == 0) {
				sounds.play(SOUND_SLASH);
			}
			draw.sprite(
				(slash.x - 8), (slash.y - 8), (SPRITE_BURST + (slash.burst_frame / 4))
			);
			slash.burst_frame++;
			continue;
		}
		// On Easy, only every second one turns into a bullet.
		if ((rank != Rank::EASY) || !(meira.slashes_done & 1)) {
			pellets_add(
				(slash.x + 4), (slash.y + 4), 0, slash.group, slash.speed
			);
		}
		meira.slashes_done++;
		slash.slot = Slot::REMOVED;
	}
}

bool World::meira_update() {
	boss.frame++;
	if (boss.defeated) {
		const bool finished = meira_explode();
		slashes_update();
		return finished;
	}
	meira_attack();
	const int center_x = (boss.x + (SIZE / 2));
	const int center_y = (boss.y + (SIZE / 2));
	draw.moving(
		((boss.x - boss.x_before) * SUBPIXELS), ((boss.y - boss.y_before) * SUBPIXELS)
	);
	boss.x_before = boss.x;
	boss.y_before = boss.y;
	homing_x = center_x;
	homing_y = center_y;
	boss_draw_emblem(center_x, center_y);
	boss_draw_health(center_x, center_y);

	// Two thirds of the original's 32x48 pixels.
	const int dx = (player.center_x() - center_x);
	const int dy = (player.dot_y() - center_y);
	if ((dx >= -11) && (dx <= 11) && (dy >= -16) && (dy <= 16)) {
		player.hit = true;
	}
	const int damage = hits((boss.x + 8), boss.y, 48, 48);
	if (damage) {
		boss.damage += damage;
		sounds.play(SOUND_ENEMY_HIT);
		draw.silhouette(boss.x, boss.y, boss.sprite, COLOR_WHITE);
		if (boss.damage >= STAGE_RULES[1].boss_hp) {
			boss.defeated = true;
			score_delta += 30000;
			player.invincible_frames = INVINCIBLE_AFTER_DEFEAT;
		}
	} else {
		draw.sprite(boss.x, boss.y, boss.sprite);
	}
	draw.still();
	slashes_update();
	return false;
}

bool World::meira_explode() {
	constexpr int FRAME_BURST = 32;
	const int n = boss.explosion_frame;
	const int center_x = (boss.x + (SIZE / 2));
	const int center_y = (boss.y + (SIZE / 2));
	boss_explosion(center_x, center_y, n);
	if (n >= SECOND_EXPLOSION) {
		boss_explosion(center_x, center_y, (n - SECOND_EXPLOSION));
	}
	sparks_add((boss.x + 48), (boss.y + 48), 60, 1, false);
	boss.explosion_frame++;
	if (boss.explosion_frame >= EXPLOSION_FRAMES) {
		boss.explosion_frame = 0;
		return true;
	}
	if (n < FRAME_BURST) {
		draw.sprite(boss.x, boss.y, boss.sprite);
	}
	if (!(n & ((n < FRAME_BURST) ? 3 : 7))) {
		effects.boss_burns(center_x, center_y);
	}
	return false;
}
