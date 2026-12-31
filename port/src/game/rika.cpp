#include "world.hpp"

namespace {

constexpr int RIKA_TOP = 48;
constexpr int RIKA_W = 64;
constexpr int RIKA_H = 96;
constexpr int BULLET_TOP = 112;
constexpr int HP = 2260;
constexpr int HP_PHASE_2 = 700;
constexpr int HP_PHASE_3 = 1400;
constexpr int EXPLOSION_FRAMES = 80;

enum RikaState { RIKA_FLOATS = 0, RIKA_CENTERS = 1, RIKA_STAYS = 2 };

}

void World::rika_start() {
	const int frame = boss.frame;
	boss = {};
	boss.frame = frame;
	boss.x = (PLAYFIELD_CENTER_X - (RIKA_W / 2));
	boss.y = RIKA_TOP;
	boss.sprite = SPRITE_RIKA;
	boss.state = RIKA_FLOATS;
	stage_frame = 0;
	for (auto &laser : lasers) {
		laser.slot = Slot::FREE;
	}
}

void World::rika_move() {
	switch (boss.state) {
	case RIKA_FLOATS:
		if (boss.frame < 16) {
			if (!(boss.frame & 3)) {
				pellets_add(
					228, BULLET_TOP, ((rank >= Rank::HARD) ? boss.frame : 0),
					BULLETS_16_RING, ((boss.frame * 4) + 40)
				);
			}
		} else if (boss.frame < 116) {
			boss.x--;
		} else if (boss.frame < 316) {
			boss.x++;
		} else {
			if (boss.frame >= 416) {
				boss.frame = 16;
			}
			boss.x--;
		}
		break;
	case RIKA_CENTERS:
		// Quirk: she can stay here and tremble, depending on when the third
		// phase starts.
		if (boss.x < (PLAYFIELD_CENTER_X - (RIKA_W / 2))) {
			boss.x++;
		} else if (boss.frame <= 192) {
			boss.state = RIKA_STAYS;
		} else {
			boss.x--;
		}
		break;
	case RIKA_STAYS:
		boss.frame = 0;
		break;
	}
}

void World::rika_attack() {
	const int x = (boss.x + 28);
	const bool easy = (rank == Rank::EASY);

	if (boss.damage < HP_PHASE_2) {
		boss.state = RIKA_FLOATS;
		if (!(boss.frame & 0x3F)) {
			sounds.play(SOUND_ENEMY_KILLED);
			pellets_add(x, BULLET_TOP, 0x00, (easy ? 0x19 : 0x0B), 50);
			pellets_add(x, BULLET_TOP, 0x40, 0x15, 30);
		}
		return;
	}
	if (boss.damage < HP_PHASE_3) {
		if (!(stage_frame & 0x1F)) {
			boss.angle = ((boss.angle + 0x18) % 0x80);
			sounds.play(SOUND_ENEMY_KILLED);
			const uint8_t mirrored = (0x80 - boss.angle);
			const uint8_t second = (easy ? BULLETS_1 : 0x02);
			pellets_add((boss.x + 8), BULLET_TOP, boss.angle, BULLETS_1, 54);
			pellets_add((boss.x + 8), BULLET_TOP, boss.angle, second, 44);
			pellets_add((boss.x + 52), BULLET_TOP, mirrored, BULLETS_1, 54);
			pellets_add((boss.x + 52), BULLET_TOP, mirrored, second, 44);
		}
		return;
	}

	if (boss.state == RIKA_FLOATS) {
		boss.state = RIKA_CENTERS;
		boss.pattern_frame = 0;
		boss.angle = 0;
	}
	const int frame = ++boss.pattern_frame;
	const auto flicker = [&] {
		boss.sprite = (SPRITE_RIKA + (((frame & 7) < 4) ? 0 : 1));
	};
	if (frame < 100) {
		flicker();
		if (!(frame & 0x1F)) {
			sounds.play(SOUND_BOMB);
		}
	} else if (frame == 100) {
		lasers_add((boss.x + 2), BULLET_TOP, 64, 160, SPRITE_LASER);
		lasers_add((boss.x + 46), BULLET_TOP, 64, 160, SPRITE_LASER);
	} else if ((frame > 164) && (frame < 280)) {
		if (frame < 250) {
			flicker();
		} else if (frame == 260) {
			boss.sprite = (SPRITE_RIKA + 2);
		} else if (frame == 270) {
			boss.sprite = (SPRITE_RIKA + 3);
		}
		if (!(frame & 15)) {
			sounds.play(SOUND_LASER_CHARGE);
			pellets_add(
				x, BULLET_TOP, 0x40,
				((frame & 0x10) ? BULLETS_4_MEDIUM : BULLETS_4_WIDE), 58
			);
		}
	} else if ((frame >= 280) && !(frame & (easy ? 7 : 3))) {
		bullets_add(
			x, (PLAYFIELD_TOP + 56), 1, BULLETS_RANDOM_ANGLE_AND_SPEED, 44,
			SPRITE_BULLET_BEIGE
		);
	}
}

bool World::rika_update() {
	boss.frame++;
	if (boss.defeated) {
		return rika_explode();
	}
	rika_move();
	const int damage = hits(boss.x, RIKA_TOP, RIKA_W, RIKA_H);
	if (damage) {
		boss.damage += damage;
		if (boss.damage > HP) {
			boss.defeated = true;
			score_delta += 20000;
			player.invincible_frames = 200;
		} else {
			sounds.play(SOUND_ENEMY_HIT);
			draw.silhouette(boss.x, boss.y, boss.sprite, COLOR_WHITE);
		}
	} else {
		draw.sprite(boss.x, boss.y, boss.sprite);
	}
	rika_attack();
	return false;
}

bool World::rika_explode() {
	sparks_add((boss.x + 32), (PLAYFIELD_TOP + 112), 50, 2, false);
	const int sprite = (SPRITE_EXPLOSION + ((boss.explosion_frame - 32) / 8));
	boss.explosion_frame++;
	if (boss.explosion_frame >= EXPLOSION_FRAMES) {
		boss.explosion_frame = 0;
		return true;
	}
	if (boss.frame < 32) {
		draw.sprite(boss.x, boss.y, boss.sprite);
	} else {
		draw.zoomed(boss.x, (boss.y + 16), sprite, 2);
	}
	boss_explosion((boss.x + 24), BULLET_TOP);
	return false;
}

void World::boss_explosion(int center_x, int center_y) {
	constexpr int FRAMES_GATHER = 32;
	constexpr uint8_t TILT = 0x20;
	int frame = boss.explosion_frame;
	if (frame < FRAMES_GATHER) {
		if (frame == 1) {
			sounds.play(SOUND_BOSS_DEFEATED);
		}
		if (frame < 30) {
			const int radius = (240 - (frame * 8));
			const int size = ((radius >> 6) + 1);
			const int color = ((frame & 1) ? COLOR_WHITE : 4);
			for (int i = 0; i < 128; i++) {
				const uint8_t angle = (i * 2);
				const int x = (center_x + 7 + polar(angle, radius).x);
				const int y = (center_y + polar((angle + TILT), radius).y);
				draw.box(x, y, size, size, color);
			}
		}
		return;
	}
	frame -= FRAMES_GATHER;
	if (frame >= 26) {
		return;
	}
	if (frame == 0) {
		sounds.play(SOUND_BOSS_EXPLOSION);
	}
	slowdown = 1;
	if (frame >= 24) {
		return;
	}
	for (int i = 0; i < 64; i++) {
		const uint8_t angle = ((i * 4) + frame);
		const int x = (center_x + polar(angle, (frame * 16)).x);
		const int y = (center_y + polar((angle + TILT), (frame * 16)).y);
		if (
			(x > (PLAYFIELD_LEFT - 16)) && (x < PLAYFIELD_RIGHT) &&
			(y > (PLAYFIELD_TOP - 16)) && (y < PLAYFIELD_BOTTOM)
		) {
			draw.sprite(x, y, (SPRITE_BOSS_EXPLOSION + (frame / 6)));
		}
	}
	slowdown = 2;
	if (frame <= 8) {
		palette.tone = (Palette::TONE_NORMAL + (70 * (frame & 1)));
	}
	if (frame <= 20) {
		shake = ((frame & 1) * 16);
		slowdown = 3;
	}
}
