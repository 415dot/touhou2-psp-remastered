#include "world.hpp"

namespace {

constexpr int PELLET_SIZE = 8;
constexpr int BULLET_SIZE = 16;
constexpr int SPEED_MIN = 16;

// Where the [i]th bullet of a group flies, relative to the requested angle.
struct Aim {
	int angle;
	bool at_player;
	bool last;
};

struct BulletColors { uint32_t glow, edge; };

BulletColors bullet_colors(const Bullet &bullet) {
	if (bullet.pellet) {
		return { 0xFF3C78, 0xE81450 };
	}
	switch (bullet.sprite) {
	case SPRITE_BULLET_GREEN: return { 0x50E060, 0x187828 };
	case SPRITE_BULLET_PURPLE:
	case SPRITE_BULLET_STAR:
	case SPRITE_BALL_PURPLE: return { 0xC060FF, 0x7018B0 };
	case SPRITE_BULLET_CURSE:
	case SPRITE_BULLET_RED:
	case SPRITE_BALL_RED: return { 0xFF4040, 0xB01020 };
	default: return { 0xFFA030, 0xC04A08 };
	}
}

Aim ring(int i, int count) {
	return { (i * (256 / count)), false, (i >= (count - 1)) };
}

Aim spread(int count, int step, int i, bool at_player) {
	// Odd groups have one bullet in the middle, even ones leave a gap there.
	int angle;
	if (count & 1) {
		angle = (((i + 1) / 2) * step);
	} else {
		angle = ((step / 2) + ((i / 2) * step));
	}
	const bool positive = ((count & 1) ? (i & 1) : !(i & 1));
	return { (positive ? angle : -angle), at_player, (i >= (count - 1)) };
}

}

void World::bullets_add(
	int left, int top, uint8_t angle, uint8_t group, int speed, int sprite
) {
	if (
		(left < (PLAYFIELD_LEFT - PELLET_SIZE)) || (left > PLAYFIELD_RIGHT) ||
		(top < (PLAYFIELD_TOP - BULLET_SIZE)) || (top > (PLAYFIELD_BOTTOM - 1)) ||
		bomb.active
	) {
		return;
	}
	if (group != MOTION_GRAVITY) {
		speed += ((speed * performance) / 48);
		speed += ((rank == Rank::EASY) ? -10 : ((rank == Rank::LUNATIC) ? 12 : 0));
		if (speed < SPEED_MIN) {
			bullet_slow_cycle++;
			if ((rank == Rank::EASY) && (bullet_slow_cycle & 1)) {
				return;
			}
			speed = SPEED_MIN;
		}
	}

	const uint8_t motion = ((group >= MOTIONS) ? group : 0);
	const auto aim = [&](int i) -> Aim {
		if (motion) {
			return { 0, false, true };
		}
		// Spreads come in blocks of six: narrow, medium and wide, first without
		// and then with aiming at the player.
		if ((group >= 0x01) && (group <= 0x18)) {
			static constexpr uint8_t STEPS[4][3] = {
				{ 6, 12, 18 }, { 8, 16, 24 }, { 6, 18, 30 }, { 6, 12, 18 }
			};
			const int count = ((group - 1) / 6);
			const int kind = ((group - 1) % 6);
			return spread((2 + count), STEPS[count][kind % 3], i, (kind >= 3));
		}
		switch (group) {
		case 0x19: return { 0, true, true };
		case 0x1A: return { random.next8(), false, true };
		case 0x1B: return { random.next8(), false, (i >= angle) };
		case 0x20: return { 0, false, true };
		case 0x21: return ring(i, 4);
		case 0x22: return ring(i, 2);
		case 0x23: return { (i ? (0x80 - (angle * 2)) : 0), false, (i > 0) };
		case 0x24: return ring(i, 8);
		case 0x25: return ring(i, 16);
		case 0x26: return spread(2, 28, i, true);
		case 0x27: return ring(i, 32);
		case BULLETS_RANDOM_ANGLE_AND_SPEED:
			return { random.next8(), false, (i >= angle) };
		default: return { 0, true, false };
		}
	};

	// Hard and Lunatic add slower copies behind every bullet.
	const int layers = (bullet_stack + 1);
	Bullet *bullet = bullets;
	Bullet *const end = (bullets + (sizeof(bullets) / sizeof(bullets[0])));
	for (int layer = 0; layer < layers; layer++) {
		if (layer > 0) {
			speed >>= 1;
			if (rank == Rank::LUNATIC) {
				speed += 8;
			}
			if (speed < SPEED_MIN) {
				break;
			}
		}
		for (int i = 0; bullet < end; bullet++) {
			if (bullet->slot != Slot::FREE) {
				continue;
			}
			const Aim a = aim(i++);
			int bullet_speed = speed;
			if (group == BULLETS_RANDOM_ANGLE_AND_SPEED) {
				bullet_speed += (random.next8() & 31);
			}
			uint8_t direction = (angle + a.angle);
			if (a.at_player) {
				direction += angle_towards(
					left, top,
					(player.center_x() - (PELLET_SIZE / 2)),
					(player.center_y() - (PELLET_SIZE / 2))
				);
			}
			const Vector v = polar(direction, bullet_speed);
			bullet->slot = Slot::ALIVE;
			bullet->pellet = (sprite == 0);
			bullet->sprite = sprite;
			bullet->x = to_subpixels(left);
			bullet->y = to_subpixels(top);
			bullet->vx = v.x;
			bullet->vy = v.y;
			bullet->motion = motion;
			bullet->turns = 0;
			bullet->angle = direction;
			bullet->speed = uint8_t(bullet_speed);
			if (a.last) {
				bullet++;
				break;
			}
		}
	}
}

void World::bullet_move_specially(Bullet &bullet) {
	constexpr int CHASE_SPEED = 1; // more in every frame
	constexpr int BOUNCE_MARGIN = 8;
	const int left = to_pixel(bullet.x);
	const int top = to_pixel(bullet.y);
	const auto towards = [](int from, int to, int step) {
		return (((from < to) - (from > to)) * step);
	};
	switch (bullet.motion) {
	case MOTION_CHASE:
		bullet.vx += towards(left, (player.center_x() - (BULLET_SIZE / 2)), CHASE_SPEED);
		bullet.vy += towards(top, (player.center_y() - 16), CHASE_SPEED);
		break;
	case MOTION_DECELERATE_TURN:
		if (stage_frame & 7) {
			break;
		}
		bullet.vx /= 2;
		bullet.vy /= 2;
		if ((bullet.vx == 0) && (bullet.vy == 0)) {
			const uint8_t direction = angle_towards(
				left, top, (player.center_x() - (BULLET_SIZE / 2)),
				(player.center_y() - 16)
			);
			const Vector v = polar(direction, bullet.speed);
			bullet.vx = v.x;
			bullet.vy = v.y;
			bullet.turns++;
			if (bullet.turns >= bullet_turns_max) {
				bullet.motion = 0;
			}
		}
		break;
	case MOTION_GRAVITY:
		bullet.vy += bullet_gravity_speed;
		break;
	case MOTION_DRIFT_ANGLE_AND_SPEED:
		bullet.angle = uint8_t(bullet.angle + bullet_drift_angle);
		bullet.speed = uint8_t(bullet.speed + bullet_drift_speed);
		{
			const Vector v = polar(bullet.angle, bullet.speed);
			bullet.vx = v.x;
			bullet.vy = v.y;
		}
		bullet.turns++;
		if (bullet.turns > bullet_drift_frames) {
			bullet.motion = 0;
		}
		break;
	case MOTION_DRIFT_ANGLE_CHASE:
		bullet.angle = uint8_t(bullet.angle + bullet_drift_angle);
		{
			const Vector v = polar(bullet.angle, bullet.speed);
			bullet.vx = v.x;
			bullet.vy = v.y;
		}
		bullet.vx += towards(
			left, (player.center_x() - (BULLET_SIZE / 2)), bullet_drift_speed
		);
		bullet.vy += towards(top, (player.center_y() - 16), bullet_drift_speed);
		bullet.turns++;
		if (bullet.turns > bullet_drift_frames) {
			bullet.motion = 0;
		}
		break;
	case MOTION_BOUNCE:
		if (
			(left < (PLAYFIELD_LEFT + BOUNCE_MARGIN)) ||
			(left > (PLAYFIELD_RIGHT - BULLET_SIZE - BOUNCE_MARGIN))
		) {
			bullet.vx = -bullet.vx;
			bullet.turns++;
		}
		[[fallthrough]];
	case MOTION_BOUNCE_TOP_BOTTOM:
		if (
			(top < (PLAYFIELD_TOP + BOUNCE_MARGIN)) ||
			(top > (PLAYFIELD_BOTTOM - BULLET_SIZE - BOUNCE_MARGIN))
		) {
			bullet.vy = -bullet.vy;
			bullet.turns++;
		}
		if (bullet.turns > bullet_turns_max) {
			bullet.motion = 0;
		}
		break;
	}
}

void World::bullets_set_stack_multiplier(uint8_t v) {
	bullet_stack = (((rank == Rank::HARD) || (rank == Rank::LUNATIC)) ? v : 0);
}

void World::bullets_update() {
	for (auto &bullet : bullets) {
		if (bullet.slot != Slot::ALIVE) {
			continue;
		}
		bullet.x += bullet.vx;
		bullet.y += bullet.vy;
		if (bullet.motion) {
			bullet_move_specially(bullet);
		}
		const int left = to_pixel(bullet.x);
		const int top = to_pixel(bullet.y);
		if (
			(left <= (PLAYFIELD_LEFT - 12)) || (left >= PLAYFIELD_RIGHT) ||
			(top >= PLAYFIELD_BOTTOM) || (top <= (PLAYFIELD_TOP - BULLET_SIZE))
		) {
			bullet.slot = Slot::REMOVED;
			continue;
		}
		const int half = ((bullet.pellet ? PELLET_SIZE : BULLET_SIZE) / 2);
		const int x = (left + half - player.center_x());
		const int y = (top + half - player.dot_y());
		// The original's areas are 10x11 and 22x21 pixels. These are about two
		// thirds of that, so that a bullet has to touch the dot.
		const int reach = (bullet.pellet ? 3 : 7);
		if ((x >= -reach) && (x <= reach) && (y >= -reach) && (y <= reach)) {
			player.hit = true;
			bullet.slot = Slot::REMOVED;
		}
	}
}

// Every layer covers all bullets before the next one starts, so that no glow
// ever lies on top of a bullet.
void World::bullets_draw() {
	const auto each = [&](auto draw_one) {
		for (const auto &bullet : bullets) {
			if (bullet.slot == Slot::ALIVE) {
				const float half = ((bullet.pellet ? PELLET_SIZE : BULLET_SIZE) / 2);
				draw.moving(bullet.vx, bullet.vy);
				draw_one(
					bullet, (to_pixel(bullet.x) + half), (to_pixel(bullet.y) + half)
				);
			}
		}
	};
	each([&](const Bullet &b, float x, float y) {
		const float size = (b.pellet ? 17 : 25);
		draw.tint(EFFECT_DISC, x, y, size, size, rgba(0x180010, 130));
	});
	each([&](const Bullet &b, float x, float y) {
		const float size = (b.pellet ? 34 : 48);
		draw.light(
			EFFECT_GLOW, x, y, size, size, rgba(bullet_colors(b).glow, 210)
		);
	});
	each([&](const Bullet &b, float x, float y) {
		const float size = (b.pellet ? 14 : 21);
		draw.tint(
			EFFECT_DISC, x, y, size, size, rgba(bullet_colors(b).edge, 255)
		);
	});
	each([&](const Bullet &b, float, float) {
		const int left = to_pixel(b.x);
		const int top = to_pixel(b.y);
		if (b.pellet) {
			draw.small(left, top, SMALL_PELLET, COLOR_WHITE);
		} else {
			draw.sprite(left, top, b.sprite);
		}
	});
	draw.still();
}

void World::bullets_clear() {
	for (auto &bullet : bullets) {
		if (bullet.slot == Slot::ALIVE) {
			const int half = ((bullet.pellet ? PELLET_SIZE : BULLET_SIZE) / 2);
			effects.bullet_vanishes(
				(to_pixel(bullet.x) + half), (to_pixel(bullet.y) + half)
			);
		}
		// Bullets removed in this very frame free their slots right away.
		bullet.slot = ((bullet.slot == Slot::ALIVE) ? Slot::REMOVED : Slot::FREE);
	}
}
