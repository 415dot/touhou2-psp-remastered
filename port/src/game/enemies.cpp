#include "world.hpp"

namespace {

constexpr int ENEMY_SIZE = 32;
constexpr int EXPLOSION_FRAMES = 24;
constexpr int COLUMN_W = 8;
constexpr int COLUMN_1_X = 24;

enum CelMode { CEL_FIXED = 0, CEL_LOOPING = 1, CEL_IS_SPRITE = 2 };

}

void World::enemies_spawn() {
	if (wave >= data.enemies->wave_count) {
		return;
	}
	const EnemyWave &w = data.enemies->waves[wave];
	if (w.progress != progress) {
		return;
	}
	wave++;
	for (int column = 0; column < 48; column++) {
		const uint8_t kind = w.templates[column];
		if ((kind == EnemyWave::NONE) || midboss_active) {
			continue;
		}
		for (auto &enemy : enemies) {
			if (enemy.slot != Slot::FREE) {
				continue;
			}
			// The original keeps these from the slot's previous owner.
			const int8_t vx = enemy.vx, vy = enemy.vy;
			const uint8_t group = enemy.group, speed = enemy.bullet_speed;
			enemy = {};
			enemy.vx = vx;
			enemy.vy = vy;
			enemy.group = group;
			enemy.bullet_speed = speed;

			enemy.slot = Slot::ALIVE;
			enemy.kind = kind;
			enemy.x = (COLUMN_1_X + (column * COLUMN_W));
			enemy.y = data.enemies->templates[kind].spawn_top;
			enemy.age = random.next8();
			enemy.cel_mode = CEL_LOOPING;
			enemy.left_half = (enemy.x < (PLAYFIELD_CENTER_X - 16));
			break;
		}
	}
}

void World::enemy_fire(const Enemy &enemy, uint8_t angle) {
	const EnemyTemplate &t = data.enemies->templates[enemy.kind];
	pellets_add(
		(enemy.x + t.bullet_x), (enemy.y + t.bullet_y), angle, enemy.group,
		enemy.bullet_speed
	);
}

int World::enemy_script(Enemy &e) {
	const EnemyTemplate &t = data.enemies->templates[e.kind];
	const uint8_t *script = t.script;
	const int at = e.script_at;
	const auto param = [&](int i) -> int {
		return (((at + i) < int(sizeof(t.script))) ? script[at + i] : 0);
	};
	// Commands that go on for a number of frames end with this one...
	const auto timed = [&](int size) {
		e.frame++;
		if (e.frame >= param(1)) {
			e.script_at += size;
			e.frame = 0;
		}
		return SCRIPT_DONE;
	};
	// ...and this one runs the next command in the same frame.
	const auto instant = [&](int size) {
		e.script_at += size;
		return SCRIPT_AGAIN;
	};
	const auto fly = [&](uint8_t angle, int speed) {
		const Vector v = polar(angle, speed);
		e.vx = v.x;
		e.vy = v.y;
		e.x += e.vx;
		e.y += e.vy;
	};
	const auto circle = [&](int direction, int base, int interval, int speed) {
		if (interval && ((e.frame % interval) == 0)) {
			e.angle += direction;
		}
		fly((base + e.angle), speed);
	};
	const auto loop = [&](int16_t &counter, bool reset) {
		if (counter++ < param(2)) {
			e.script_at = param(1);
		} else {
			e.script_at += 3;
			if (reset) {
				counter = 0;
			}
		}
		return SCRIPT_AGAIN;
	};
	const auto random_in = [&](int range) {
		const int value = random.next16();
		return (range ? (value % range) : 0);
	};
	const int bullet_x = (e.x + t.bullet_x);
	const int bullet_y = (e.y + t.bullet_y);

	switch (param(0)) {
	case 0x00: return timed(2);
	case 0x01:
		e.vx = param(2);
		e.vy = param(3);
		e.x += e.vx;
		e.y += e.vy;
		return timed(4);
	case 0x02:
		e.y += scrolled;
		return timed(2);
	case 0x03:
		circle((param(2) ? +1 : -1), param(3), param(4), param(5));
		return timed(6);
	case 0x04:
		e.x = (param(1) * COLUMN_W);
		e.y = (param(2) * COLUMN_W);
		return instant(3);
	case 0x05:
		e.x = (random_in(param(2) * COLUMN_W) + (param(1) * COLUMN_W));
		e.y = (param(3) * COLUMN_W);
		e.left_half = (e.x < (PLAYFIELD_CENTER_X - 16));
		return instant(4);
	case 0x06:
		e.y = (random_in(param(2) * COLUMN_W) + (param(1) * COLUMN_W));
		e.x = (param(3) * COLUMN_W);
		return instant(4);
	case 0x07:
		circle((e.left_half ? -1 : +1), param(2), param(3), param(4));
		return timed(5);
	case 0x08:
		e.vx = (e.left_half ? param(2) : -param(2));
		e.vy = param(3);
		e.x += e.vx;
		e.y += e.vy;
		return timed(4);
	case 0x09:
		fly(
			angle_towards(e.x, e.y, (player.left + 24), (player.top + 16)),
			param(2)
		);
		return timed(3);
	case 0x0A:
		e.x += e.vx;
		e.y += e.vy;
		return timed(2);
	case 0x0B: {
		const int direction = (param(2) ? +1 : -1);
		const uint8_t angle = (param(3) + e.angle);
		e.angle += (param(4) * direction);
		fly(angle, param(5));
		return timed(6);
	}
	case 0x10:
		e.slot = Slot::REMOVED;
		return SCRIPT_SKIP_ENEMY;
	case 0x11:
		e.frame = 0;
		sounds.play(SOUND_ENEMY_KILLED);
		e.killed = true;
		return SCRIPT_SKIP_ENEMY;
	case 0x20:
		enemy_fire(e, 0);
		return instant(1);
	case 0x21:
		enemy_fire(e, param(1));
		return instant(2);
	case 0x22:
		enemy_fire(e, e.angle);
		e.angle += param(1);
		return instant(2);
	case 0x24:
		bullets_add(
			bullet_x, bullet_y, param(1), e.group, e.bullet_speed, param(2)
		);
		return instant(3);
	case 0x25:
		e.group = param(1);
		e.bullet_speed = param(2);
		return instant(3);
	case 0x26: {
		int y = (param(1) - scroll_line);
		if (y < 0) {
			y += SCREEN_ROLL_H;
		}
		pellets_add(bullet_x, y, param(2), param(3), param(4));
		return instant(5);
	}
	case 0x27: {
		int y = (param(1) - scroll_line);
		if (y < 0) {
			y += SCREEN_ROLL_H;
		}
		bullets_add(bullet_x, y, param(2), param(3), param(5), param(4));
		return instant(6);
	}
	case 0xA0:
		e.script_at = param(1);
		return SCRIPT_AGAIN;
	case 0xA1: return loop(e.angle, false);
	case 0xA2:
		e.angle = param(1);
		return instant(2);
	case 0xA3:
		e.cel_mode = CEL_FIXED;
		return instant(1);
	case 0xA4:
		e.cel_mode = CEL_LOOPING;
		return instant(1);
	case 0xA5:
		e.cel = param(1);
		e.cel_mode = CEL_FIXED;
		return instant(2);
	case 0xA6:
		e.cel = param(1);
		e.cel_mode = CEL_IS_SPRITE;
		return instant(2);
	case 0xA7: return loop(e.counter, true);
	case 0xA8:
		sounds.play(param(1));
		return instant(2);
	case 0xA9:
		e.leaves_vertically = true;
		return instant(1);
	case 0xAA: {
		const Vector v = polar(random.next8(), param(1));
		e.vx = v.x;
		e.vy = v.y;
		return instant(2);
	}
	case 0xAB:
		e.hidden = true;
		return instant(1);
	case 0xAC:
		e.hidden = false;
		return instant(1);
	case 0xAD:
		e.harmless = true;
		return instant(1);
	case 0xAE:
		e.harmless = false;
		return instant(1);
	case 0xAF:
		set_tile(e.x, param(1), param(2));
		return instant(3);
	default:
		return timed(0);
	}
}

void World::enemy_draw(const Enemy &enemy, bool hit) {
	const EnemyTemplate &t = data.enemies->templates[enemy.kind];
	int sprite = (t.sprite + enemy.cel);
	if (enemy.cel_mode == CEL_IS_SPRITE) {
		sprite = enemy.cel;
	} else if (t.sprite == 0) {
		return;
	}
	if (hit) {
		draw.silhouette(enemy.x, enemy.y, sprite, COLOR_WHITE);
	} else {
		draw.sprite(enemy.x, enemy.y, sprite);
	}
}

void World::enemies_update() {
	int result = SCRIPT_DONE;
	// The shots of the next frame still aim at what is found here.
	int homing_top = 0;
	homing_x = -1;
	homing_y = -1;
	for (auto &e : enemies) {
		if (e.slot != Slot::ALIVE) {
			continue;
		}
		const EnemyTemplate &t = data.enemies->templates[e.kind];
		const int x_before = e.x;
		const int y_before = e.y;
		if (!e.killed) {
			// A damaged script could go on forever.
			int commands = 0;
			do {
				result = enemy_script(e);
			} while ((result == SCRIPT_AGAIN) && (++commands < 256));
		}
		if (result == SCRIPT_SKIP_ENEMY) {
			continue;
		}
		if (
			(e.x < 0) || (e.x > (PLAYFIELD_RIGHT + 2)) ||
			(e.leaves_vertically && ((e.y >= PLAYFIELD_BOTTOM) || (e.y <= -16)))
		) {
			e.slot = Slot::REMOVED;
			continue;
		}
		draw.moving(((e.x - x_before) * 16), ((e.y - y_before) * 16));
		e.age++;
		if (
			t.cels && (e.cel_mode == CEL_LOOPING) && t.cel_frames &&
			((e.age % t.cel_frames) == 0)
		) {
			e.cel++;
			if (e.cel >= t.cels) {
				e.cel = 0;
			}
		}

		if ((t.hp != EnemyTemplate::HP_UNTOUCHABLE) && !e.hidden) {
			if (e.killed) {
				if (e.frame == 0) {
					sparks_add((e.x + 16), (e.y + 16), 20, 8, false);
					effects.enemy_killed((e.x + 16), (e.y + 16));
				}
				e.frame++;
				if (e.frame >= EXPLOSION_FRAMES) {
					e.slot = Slot::REMOVED;
				}
				continue;
			}
			// Shot type B homes in on the lowest enemy.
			if ((e.y < 360) && (e.y > homing_top)) {
				homing_top = e.y;
				homing_x = (e.x + 8);
				homing_y = (e.y + 8);
			}
			if (
				!t.harmless && !e.harmless &&
				// Two thirds of the original's size, like the bullets.
				(player.left_before > (e.x - 11)) &&
				(player.left_before < (e.x + 11)) &&
				(player.top > (e.y - 11)) && (player.top < (e.y + 11))
			) {
				player.hit = true;
				e.frame = 0;
				e.killed = true;
			}
			const int damage = hits(e.x, e.y, ENEMY_SIZE, ENEMY_SIZE);
			if (damage) {
				if (t.hp == EnemyTemplate::HP_INVULNERABLE) {
					sounds.play(SOUND_ENEMY_HIT);
					enemy_draw(e, false);
					continue;
				}
				e.damage += damage;
				if (e.damage < t.hp) {
					sounds.play(SOUND_ENEMY_HIT);
					enemy_draw(e, true);
					continue;
				}
				e.frame = 0;
				if (t.drop > 1) {
					items_add((e.x + 12), e.y, ItemType(t.drop - 2));
				} else {
					items_add_random((e.x + 12), e.y);
				}
				sounds.play(SOUND_ENEMY_KILLED);
				score_delta += (t.score_low | (t.score_high << 16));
				if (rank == Rank::LUNATIC) {
					pellets_add(
						(e.x + t.bullet_x), (e.y + t.bullet_y), 0, BULLETS_1_AIMED, 60
					);
				}
				e.killed = true;
				continue;
			}
		}

		int interval = t.fire_frames;
		if (rank == Rank::EASY) {
			interval *= 2;
		} else if ((rank == Rank::HARD) || (rank == Rank::LUNATIC)) {
			interval /= 2;
		}
		if ((interval > 1) && ((e.age % interval) == 0)) {
			enemy_fire(e, 0);
		}
		enemy_draw(e, false);
	}
	draw.still();
}
