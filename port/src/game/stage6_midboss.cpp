#include "world.hpp"

// Extra Stage midboss: timed sequence that opens background tiles and fires
// rings of pellets. Translated from the original program with the help of the
// ReC98 project.

namespace {

constexpr uint8_t OPENING_TILES[7] = { 0x00, 0x01, 0x02, 0x10, 0x11, 0x12, 0x09 };
constexpr int PELLET_SPEED = 100;

}

void World::midbossx_add(int x, int y, uint8_t group, uint8_t angle, uint8_t speed) {
	if (y < 0) {
		y += SCREEN_ROLL_H;
	} else if (y >= SCREEN_ROLL_H) {
		y -= SCREEN_ROLL_H;
	}
	for (auto &t : midbossx.tiles) {
		if (t.state == 0) {
			t = { 1, 0, int16_t(x), int16_t(y), group, angle, speed };
			return;
		}
	}
}

void World::midbossx_update_tiles() {
	for (auto &t : midbossx.tiles) {
		if (t.state == 0) {
			continue;
		}
		t.frame++;
		if (t.frame & 7) {
			continue;
		}
		set_tile(t.x, t.y, OPENING_TILES[t.state]);
		t.state++;
		if (t.state < 7) {
			continue;
		}
		int sy = (t.y - scroll_line);
		if (sy < 0) {
			sy += SCREEN_ROLL_H;
		}
		pellets_add((t.x + 4), (sy + 4), t.angle, t.group, t.speed);
		t.state = 0;
	}
}

void World::stage6_midboss_update() {
	boss.frame++;
	if (boss.frame == 1) {
		midbossx.offset = 0;
		// Prevent re-triggering on the same scroll progress once finished.
		midboss_progress = -1;
	} else {
		const auto spawn_cross = [&](int cx, int cy, uint8_t group) {
			if ((boss.frame % 16) != 0) {
				return;
			}
			const int d = midbossx.offset;
			if (d == 0) {
				midbossx_add(cx, cy, group, 0, PELLET_SPEED);
			} else {
				midbossx_add((cx - d), cy, group, 0, PELLET_SPEED);
				midbossx_add(cx, (cy - d), group, 0, PELLET_SPEED);
				midbossx_add((cx + d), cy, group, 0, PELLET_SPEED);
				midbossx_add(cx, (cy + d), group, 0, PELLET_SPEED);
			}
			midbossx.offset = uint8_t(midbossx.offset + 16);
		};
		if (boss.frame < 96) {
			spawn_cross(0x80, 0x80, 0x21); // 4-way ring
		} else if (boss.frame == 96) {
			midbossx.offset = 0;
		} else if (boss.frame < 192) {
			spawn_cross(0x130, 0x00, 0x24); // 8-way ring
		} else if (boss.frame == 192) {
			midbossx.offset = 0;
		} else if (boss.frame < 288) {
			spawn_cross(0xC0, 0x150, 0x25); // 16-way ring
		}
	}
	if (boss.frame > 420) {
		boss.frame = 0;
		midboss_active = false;
	}
	midbossx_update_tiles();
}
