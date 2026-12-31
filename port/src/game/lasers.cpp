#include "world.hpp"

namespace {

enum LaserState { LASER_WAITING = 1, LASER_ACTIVE = 4, LASER_GONE = 9 };

constexpr int CHARGE_CELS = 4;

}

void World::lasers_add(int x, int y, int wait, int duration, int sprite) {
	if ((x < PLAYFIELD_LEFT) || (x >= PLAYFIELD_RIGHT)) {
		return;
	}
	for (auto &laser : lasers) {
		if (laser.slot == Slot::FREE) {
			laser = {
				Slot::ALIVE, LASER_WAITING, 0, uint8_t(sprite),
				int16_t(x), int16_t(y), int16_t(wait), int16_t(duration)
			};
			sounds.play(SOUND_LASER_CHARGE);
			return;
		}
	}
}

void World::lasers_charge() {
	for (auto &laser : lasers) {
		if (
			(laser.slot == Slot::ALIVE) && (laser.charge_cel <= CHARGE_CELS) &&
			!(stage_frame & 3)
		) {
			laser.charge_cel++;
		}
	}
}

void World::lasers_update() {
	for (auto &laser : lasers) {
		if (laser.slot != Slot::ALIVE) {
			continue;
		}
		if (laser.charge_cel < CHARGE_CELS) {
			const float size = (90 - (laser.charge_cel * 14));
			draw.light(
				EFFECT_RING, laser.x, laser.y, size, size, rgba(0xFF6080, 170)
			);
			draw.sprite(
				(laser.x - 8), (laser.y - 8), (SPRITE_LASER_CHARGE + laser.charge_cel)
			);
			laser.wait--;
			continue;
		}
		if (laser.state == LASER_WAITING) {
			laser.wait--;
			if (laser.wait <= 0) {
				laser.state++;
			}
		} else if (laser.state < LASER_ACTIVE) {
			if (!(stage_frame & 7)) {
				laser.state++;
				if (laser.state == LASER_ACTIVE) {
					sounds.play(SOUND_LASER);
				}
			}
		} else if (laser.state == LASER_ACTIVE) {
			laser.duration--;
			if (laser.duration == 0) {
				laser.state++;
			}
		} else if (!(stage_frame & 3)) {
			laser.state++;
			if (laser.state == LASER_GONE) {
				laser.slot = Slot::REMOVED;
				continue;
			}
		}
		if (laser.state == LASER_ACTIVE) {
			const float center = (laser.x + 8);
			const float h = (PLAYFIELD_BOTTOM - laser.y);
			const float pulse = ((stage_frame & 2) ? 54 : 48);
			draw.light(
				EFFECT_STREAK, center, (laser.y + (h / 2)), (h * 2.4f), pulse,
				rgba(0xFF4070, 200), 0x4000
			);
			draw.light(EFFECT_GLOW, center, laser.y, 70, 70, rgba(0xFF6080, 220));
		}
		if (laser.state <= LASER_ACTIVE) {
			draw.sprite(laser.x, laser.y, (SPRITE_LASER_TOP + laser.state));
		}
		for (int y = (laser.y + 8); y < PLAYFIELD_BOTTOM; y += 16) {
			draw.sprite(laser.x, y, (laser.sprite + laser.state));
		}
		if (
			(laser.state == LASER_ACTIVE) && !player.hit &&
			// Two thirds of the original's width, like the bullets.
			(player.left > (laser.x - 18)) && (player.left < (laser.x + 2)) &&
			(player.top >= laser.y)
		) {
			player.hit = true;
		}
	}
}
