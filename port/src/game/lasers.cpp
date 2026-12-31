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
		if (laser.state <= LASER_ACTIVE) {
			draw.sprite(laser.x, laser.y, (SPRITE_LASER_TOP + laser.state));
		}
		for (int y = (laser.y + 8); y < PLAYFIELD_BOTTOM; y += 16) {
			draw.sprite(laser.x, y, (laser.sprite + laser.state));
		}
		if (
			(laser.state == LASER_ACTIVE) && !player.hit &&
			(player.left > (laser.x - 24)) && (player.left < (laser.x + 8)) &&
			(player.top >= laser.y)
		) {
			player.hit = true;
		}
	}
}
