#include <initializer_list>

#include "world.hpp"

namespace {

constexpr int STONE_SIZE = 32;
constexpr int HIT_W = 32;
constexpr int HIT_H = 40;
constexpr int FIRE_X = (PLAYFIELD_LEFT + (PLAYFIELD_W / 2) - 4);
constexpr int FIRE_Y = (PLAYFIELD_TOP + 24);
constexpr int INNER_HP = 140;
constexpr int OUTER_HP = 120;
constexpr int NORTH_HP = 930;
constexpr int PHASE_4_DAMAGE_CAP = 500;
constexpr int INVINCIBLE_AFTER_DEFEAT = 200;
constexpr int BARRIER_OPEN_TILES[3] = { 41, 42, 43 };
constexpr int BARRIER_CLOSE_TILES[3] = { 42, 41, 40 };
constexpr uint8_t ORDER_LEFT[12] = {
	0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11
};
constexpr uint8_t ORDER_RIGHT[12] = {
	23, 22, 21, 20, 19, 18, 17, 16, 15, 14, 13, 12
};
constexpr uint8_t GROUP_SYMMETRIC_2 = 0x23;
constexpr uint8_t GROUP_4_RING = 0x21;
constexpr uint8_t GROUP_2_RING = 0x22;
constexpr uint8_t GROUP_8_RING = 0x24;
constexpr uint8_t GROUP_3_WIDE_AIMED = 0x0C;
constexpr uint8_t GROUP_5_WIDE_AIMED = 0x18;
constexpr int LASER_SPRITE_BEAM = 0x6F;
constexpr uint32_t PHASE_TIMEOUT_INNER = 0x514;
constexpr uint32_t PHASE_TIMEOUT_FINAL = 0x7D0;
constexpr float STONE_RING_SIZE = 64;
constexpr int EMBLEM_FRAMES = 45; // from the start of each attack

int stone_hp(int i) {
	return ((i == Stones::NORTH) ? NORTH_HP : ((i <= 1) ? INNER_HP : OUTER_HP));
}

}

void World::stones_start() {
	boss = {};
	stones = {};
	bullet_turns_max = 1;
	bullets_set_stack_multiplier(1);
	music = Music::BOSS;

	stones.stone[Stones::INNER_WEST].x = (PLAYFIELD_LEFT + 16 + (1 * 80));
	stones.stone[Stones::INNER_WEST].y = (PLAYFIELD_TOP + 16);
	stones.stone[Stones::INNER_EAST].x = (PLAYFIELD_LEFT + 16 + (3 * 80));
	stones.stone[Stones::INNER_EAST].y = (PLAYFIELD_TOP + 16);
	stones.stone[Stones::OUTER_WEST].x = (PLAYFIELD_LEFT + 16 + (0 * 80));
	stones.stone[Stones::OUTER_WEST].y = (PLAYFIELD_TOP + 32);
	stones.stone[Stones::OUTER_EAST].x = (PLAYFIELD_LEFT + 16 + (4 * 80));
	stones.stone[Stones::OUTER_EAST].y = (PLAYFIELD_TOP + 32);
	stones.stone[Stones::NORTH].x = (PLAYFIELD_LEFT + 16 + (2 * 80));
	stones.stone[Stones::NORTH].y = (PLAYFIELD_TOP + 16);

	for (auto &s : stones.stone) {
		s.state = Stones::State::DORMANT;
		s.sprite = SPRITE_STONES;
	}
	for (auto &enemy : enemies) {
		if (enemy.slot != Slot::FREE) {
			enemy.slot = Slot::REMOVED;
		}
	}
	stones.barrier_vram_y = ((96 + scroll_line) % SCREEN_ROLL_H);
	if (rank == Rank::EASY) {
		stones.inner_spread = GROUP_3_WIDE_AIMED;
		stones.gravity_first = 2;
		stones.spiral_ring = GROUP_4_RING;
		stones.random_ring = GROUP_2_RING;
	} else {
		stones.inner_spread = GROUP_5_WIDE_AIMED;
		stones.gravity_first = 0;
		stones.spiral_ring = GROUP_8_RING;
		stones.random_ring = GROUP_4_RING;
	}
	boss.x = (stones.stone[0].x - 16);
	boss.y = stones.stone[0].y;
}

void World::stones_check_hits() {
	for (int i = 0; i < Stones::COUNT; i++) {
		Stones::Stone &s = stones.stone[i];
		if (s.state > Stones::State::ACTIVE) {
			continue;
		}
		// Dormant stones absorb shots without taking damage.
		const int damage = hits(s.x, s.y, HIT_W, HIT_H);
		if (!damage || (s.state != Stones::State::ACTIVE)) {
			continue;
		}
		s.hit = true;
		s.damage += damage;
		if (s.damage >= stone_hp(i)) {
			s.state = Stones::State::KILL_ANIM;
			score_delta += 30000;
			if (i <= 3) {
				const ItemType item = (
					((i == 0) || (i == 3)) ? ItemType::BOMB : ItemType::BIG_POWER
				);
				items_add((s.x + 8), (s.y + 12), item);
				sounds.play(SOUND_MISS);
			} else {
				player.invincible_frames = INVINCIBLE_AFTER_DEFEAT;
			}
		}
	}
	for (const auto &s : stones.stone) {
		if (s.state == Stones::State::ACTIVE) {
			boss.x = (s.x - 16);
			boss.y = s.y;
			break;
		}
	}
	if (player.top < (PLAYFIELD_TOP + 80)) {
		const int8_t offset = int8_t((random.next8() & 0x0F) - 7);
		pellets_add(FIRE_X, FIRE_Y, uint8_t(offset), BULLETS_1_AIMED, 77);
	}
}

void World::stones_draw() {
	boss_draw_emblem(224, 56);
	for (int i = 0; i < Stones::COUNT; i++) {
		Stones::Stone &s = stones.stone[i];
		if (s.state == Stones::State::ACTIVE) {
			const int hp = stone_hp(i);
			const int left = (hp - s.damage);
			const float health = ((left < 0) ? 0 : (float(left) / hp));
			boss_draw_health_at(
				(s.x + (STONE_SIZE / 2)), (s.y + (STONE_SIZE / 2)), health,
				s.ring_frame, STONE_RING_SIZE, (i == Stones::NORTH)
			);
		}
	}
	for (auto &s : stones.stone) {
		if (s.state >= Stones::State::KILL_ANIM) {
			continue;
		}
		if (s.hit) {
			sounds.play(SOUND_ENEMY_HIT);
			draw.silhouette(s.x, s.y, s.sprite, COLOR_WHITE);
			s.hit = false;
		} else {
			draw.sprite(s.x, s.y, s.sprite);
		}
	}
}

void World::stones_explode(int i) {
	Stones::Stone &s = stones.stone[i];
	const int center_x = (s.x + (STONE_SIZE / 2));
	const int center_y = (s.y + (STONE_SIZE / 2));
	sparks_add(center_x, (s.y + 12), 80, 2, false);
	if (i == Stones::NORTH) {
		boss_explosion(center_x, center_y, s.kill_frame);
		if (s.kill_frame >= 24) {
			boss_explosion(center_x, center_y, (s.kill_frame - 24));
		}
		if (s.kill_frame < 32) {
			draw.sprite(s.x, s.y, s.sprite);
			s.kill_frame++;
			return;
		}
		if (!(s.kill_frame & 7)) {
			effects.boss_burns(center_x, center_y);
		}
		const int sprite = (SPRITE_EXPLOSION + ((s.kill_frame - 32) / 8));
		s.kill_frame++;
		if (s.kill_frame >= 96) {
			s.kill_frame = 0;
			s.state = Stones::State::REMOVE;
			return;
		}
		draw.sprite(s.x, s.y, sprite);
		return;
	}
	if (s.kill_frame == 0) {
		effects.boss_burns(center_x, center_y);
	}
	const int sprite = (SPRITE_EXPLOSION + (s.kill_frame / 8));
	s.kill_frame++;
	if (s.kill_frame >= 64) {
		s.kill_frame = 0;
		s.state = Stones::State::REMOVE;
		return;
	}
	draw.sprite(s.x, s.y, sprite);
}

bool World::stones_wake(int i) {
	Stones::Stone &s = stones.stone[i];
	if (i <= 1) {
		s.sprite++;
		if (s.sprite >= 155) {
			s.state = Stones::State::ACTIVE;
			return true;
		}
		return false;
	}
	if ((i == 2) || (i == 3)) {
		if (s.sprite < 152) {
			s.sprite++;
		}
		if (s.sprite == 152) {
			s.sprite = 156;
		} else {
			s.sprite++;
		}
		if (s.sprite >= 159) {
			s.state = Stones::State::ACTIVE;
			return true;
		}
		return false;
	}
	if (s.sprite < 152) {
		s.sprite++;
	}
	if (s.sprite == 152) {
		s.sprite = 160;
	} else {
		s.sprite++;
	}
	if (s.sprite >= 163) {
		s.state = Stones::State::ACTIVE;
		return true;
	}
	return false;
}

bool World::stones_sleep_north() {
	Stones::Stone &s = stones.stone[Stones::NORTH];
	if (s.sprite >= 160) {
		s.sprite--;
	}
	if (s.sprite == 159) {
		s.state = Stones::State::DORMANT;
		s.sprite = 151;
	} else {
		s.sprite--;
	}
	return (s.sprite <= 148);
}

bool World::stones_barrier_step(const int tiles[3]) {
	if (boss.frame < 49) {
		return false;
	}
	if (boss.frame == 49) {
		for (auto &p : stones.barrier_pending) {
			p = 0;
		}
		stones.barrier_col = 0;
		stones.barrier_stage = 0;
		stones.barrier_done = 0;
	} else if ((stones.barrier_stage < 3) && (boss.frame & 1)) {
		const uint8_t stage = uint8_t(stones.barrier_stage + 1);
		stones.barrier_pending[ORDER_LEFT[stones.barrier_col]] = stage;
		stones.barrier_pending[ORDER_RIGHT[stones.barrier_col]] = stage;
		stones.barrier_col++;
		if (stones.barrier_col >= 12) {
			stones.barrier_stage++;
			stones.barrier_col = 0;
		}
	}
	for (int col = 0; col < TILES_X; col++) {
		const uint8_t pending = stones.barrier_pending[col];
		if ((pending >= 1) && (pending <= 3)) {
			set_tile(
				(PLAYFIELD_LEFT + (col * TILE_SIZE)), stones.barrier_vram_y,
				uint8_t(tiles[pending - 1])
			);
			stones.barrier_pending[col] = 0;
			if (pending == 3) {
				stones.barrier_done++;
			}
		}
	}
	return (stones.barrier_done >= TILES_X);
}

void World::stones_attack_inner() {
	const int f = boss.frame;
	if ((f >= 30) && (f < 180) && ((f % 24) == 0)) {
		for (int i = 0; i < 2; i++) {
			const auto &s = stones.stone[i];
			if (s.state == Stones::State::ACTIVE) {
				pellets_add((s.x + 12), (s.y + 8), 0, stones.inner_spread, 38);
			}
		}
	} else if ((f >= 200) && (f < 310) && !(f & 0x0F)) {
		for (int i = 0; i < 2; i++) {
			const auto &s = stones.stone[i];
			if (s.state == Stones::State::ACTIVE) {
				bullets_add(
					(s.x + 12), (s.y + 8), 0, BULLETS_1_AIMED, 80, SPRITE_BULLET_RED
				);
			}
		}
	} else if (f > 350) {
		boss.frame = 0;
	}
}

void World::stones_attack_outer(int removed) {
	const int f = boss.frame;
	if (f < 30) {
		return;
	}
	// The volleys come so often that the emblem would never leave.
	if ((f == 30) || (f == 200)) {
		boss.emblem_frames = EMBLEM_FRAMES;
	}
	const int period = ((f < 200) ? (110 - (removed * 20)) : (90 - (removed * 20)));
	if ((period <= 0) || ((f % period) != 0)) {
		return;
	}
	for (int i = Stones::OUTER_WEST; i < Stones::NORTH; i++) {
		const auto &s = stones.stone[i];
		if (s.state != Stones::State::ACTIVE) {
			continue;
		}
		for (int k = 0; k < 6; k++) {
			bullets_add(
				(s.x + 12), (s.y + 8), uint8_t(k * 0x2A), MOTION_DECELERATE_TURN,
				56, SPRITE_BULLET_GREEN
			);
		}
	}
}

void World::stones_attack_laser_walls() {
	if (boss.frame == 50) {
		for (const int x : { 0x30, 0xC0, 0xF0, 0x180 }) {
			lasers_add(x, 96, 0x24, 0x10, SPRITE_LASER_RED);
		}
	} else if (boss.frame == 80) {
		for (const int x : { 0x50, 0xA0, 0x110, 0x160 }) {
			lasers_add(x, 96, 0x24, 0x10, SPRITE_LASER_RED);
		}
		boss.frame = 0;
	}
}

void World::stones_attack_symmetric_fan() {
	if (!(boss.frame & 3)) {
		pellets_add(FIRE_X, FIRE_Y, stones.fan_angle, GROUP_SYMMETRIC_2, 70);
		stones.fan_angle += 8;
		if (stones.fan_angle > 0x82) {
			boss.frame = 0;
			stones.fan_angle = 0;
		}
	}
}

void World::stones_attack_aimed_lasers() {
	if (boss.frame < 24) {
		return;
	}
	const int period = (28 - (int(rank) * 3));
	if ((boss.frame % period) == 0) {
		const int x = ((player.left + (Player::W / 2)) & ~0x0F);
		lasers_add(x, 96, 0x1E, 0x10, SPRITE_LASER_RED);
	}
	if (boss.frame >= 140) {
		boss.frame = 0;
	}
}

void World::stones_attack_pincer_pellets() {
	const int f = boss.frame;
	if (f >= 102) {
		boss.frame = 0;
		return;
	}
	if ((f % 6) != 0) {
		return;
	}
	const uint8_t base = angle_towards(
		stones.stone[Stones::NORTH].x, 32, player.left, player.top
	);
	const uint8_t spread = ((f < 40)
		? uint8_t((random.next8() & 0x1F) + 0x10)
		: uint8_t(0x5F - f)
	);
	pellets_add(FIRE_X, FIRE_Y, uint8_t(base + spread), BULLETS_1, 80);
	pellets_add(FIRE_X, FIRE_Y, uint8_t(base - spread), BULLETS_1, 80);
}

void World::stones_attack_closing_lasers() {
	const int f = boss.frame;
	if (f < 16) {
		return;
	}
	if (f == 16) {
		stones.laser_x = 0x20;
		stones.laser_state = 0;
	}
	if ((stones.laser_state == 0) && !(f & 7)) {
		lasers_add(stones.laser_x, 96, 0x10, 3, LASER_SPRITE_BEAM);
		lasers_add((0x1B0 - stones.laser_x), 96, 0x10, 3, LASER_SPRITE_BEAM);
		stones.laser_x += 0x10;
		if (stones.laser_x > 0xB0) {
			stones.laser_state = 1;
			stones.laser_x += 0x10;
		}
	}
	if (stones.laser_state > 0x24) {
		if (!(f & 7)) {
			lasers_add(stones.laser_x, 96, 0x10, 1, LASER_SPRITE_BEAM);
			lasers_add((0x1B0 - stones.laser_x), 96, 0x10, 1, LASER_SPRITE_BEAM);
			stones.laser_x -= 0x10;
			if (stones.laser_x < 0x40) {
				stones.laser_state = 0;
				boss.frame = 0;
				stones.laser_x = 0x20;
			}
		}
	} else if (stones.laser_state > 0) {
		stones.laser_state++;
	}
}

void World::stones_attack_gravity() {
	// Quirk: bullets keep spawning from the outer stones' spots even after
	// those stones have been destroyed.
	if (!(boss.frame & 0x0F)) {
		for (int i = stones.gravity_first; i < Stones::NORTH; i++) {
			const auto &s = stones.stone[i];
			bullets_add(
				s.x, s.y, random.next8(), MOTION_GRAVITY, 32, SPRITE_BULLET_GREEN
			);
		}
	}
	if (boss.frame > 110) {
		boss.frame = 0;
	}
}

void World::stones_attack_accelerating_rings() {
	if (!(boss.frame & 3)) {
		pellets_add(
			FIRE_X, FIRE_Y, random.next8(), stones.random_ring, (30 + (boss.frame >> 1))
		);
	}
	if (boss.frame > 130) {
		boss.frame = 0;
	}
}

void World::stones_attack_random_lasers() {
	const int f = boss.frame;
	if (f < 16) {
		return;
	}
	if (f < 80) {
		if ((f % 36) == 0) {
			const int col = ((random.next8() % 24) + 2);
			lasers_add((col << 4), 96, 0x1E, 12, LASER_SPRITE_BEAM);
		}
		if (((f % 40) == 0) && (rank != Rank::EASY)) {
			pellets_add(FIRE_X, FIRE_Y, 0, BULLETS_1_AIMED, 70);
		}
	} else if (f < 120) {
		if (f == 100) {
			for (int i = 0; i < 3; i++) {
				const int col = ((random.next8() % 24) + 2);
				lasers_add((col << 4), 96, 0x1E, 12, LASER_SPRITE_BEAM);
			}
		}
	} else {
		boss.frame = 0;
	}
}

void World::stones_attack_aimed_pincers() {
	if (boss.frame < 16) {
		return;
	}
	if (boss.frame == 16) {
		stones.pincer_angle = 0x29;
	}
	if ((boss.frame % 30) == 0) {
		for (int i = 0; i < Stones::NORTH; i++) {
			const auto &s = stones.stone[i];
			bullets_add(
				s.x, s.y, stones.pincer_angle, BULLETS_1_AIMED, 60, SPRITE_BULLET_GREEN
			);
			bullets_add(
				s.x, s.y, uint8_t(-stones.pincer_angle), BULLETS_1_AIMED, 60,
				SPRITE_BULLET_GREEN
			);
		}
		stones.pincer_angle -= 3;
	}
	if (stones.pincer_angle >= 0xC8) {
		boss.frame = 0;
	}
}

void World::stones_attack_dual_spiral() {
	if (boss.frame == 2) {
		stones.spiral_angle = 0x3E;
	}
	if (!(boss.frame & 7)) {
		pellets_add(
			FIRE_X, FIRE_Y, uint8_t(-stones.spiral_angle), stones.spiral_ring, 64
		);
		pellets_add(FIRE_X, FIRE_Y, stones.spiral_angle, stones.spiral_ring, 64);
		stones.spiral_angle -= 3;
		if (stones.spiral_angle > 0xC8) {
			boss.frame = 0;
		}
	}
}

void World::stones_attack_laser_barrage() {
	const int f = boss.frame;
	if (f < 60) {
		return;
	}
	if ((f % 64) == 0) {
		for (int i = 0; i < Stones::COUNT; i++) {
			stones.aim_angles[i] = angle_towards(
				stones.stone[i].x, 32, player.left, player.top
			);
		}
	}
	if (!(f & 3)) {
		if (f < 384) {
			if (((f % 64) >> 2) <= 8) {
				for (int i = 0; i < Stones::COUNT; i++) {
					const auto &s = stones.stone[i];
					pellets_add(
						(s.x + 12), (s.y + 12), stones.aim_angles[i], BULLETS_1, 112
					);
				}
				sounds.play(SOUND_ENEMY_KILLED);
			}
		} else {
			bullets_set_stack_multiplier(0);
			for (int i = 0; i < Stones::COUNT; i++) {
				const auto &s = stones.stone[i];
				bullets_add(
					(s.x + 8), (s.y + 8), stones.aim_angles[Stones::NORTH],
					GROUP_4_RING, 112, SPRITE_BULLET_BALL
				);
			}
			sounds.play(SOUND_ENEMY_KILLED);
		}
	}
	if (f >= 447) {
		boss.frame = 0;
		bullets_set_stack_multiplier(1);
	}
}

bool World::stones_update() {
	for (auto &s : stones.stone) {
		if (s.state == Stones::State::REMOVE) {
			s.state = Stones::State::REMOVED;
		}
	}
	boss.frame++;
	stones.timer++;
	stones_check_hits();
	stones_draw();
	if (stones.phase >= 3) {
		homing_x = (stones.stone[Stones::NORTH].x + 8);
		homing_y = (stones.stone[Stones::NORTH].y + 8);
	}
	for (const auto &s : stones.stone) {
		if (s.state == Stones::State::ACTIVE) {
			homing_x = (s.x + 8);
			homing_y = (s.y + 8);
			break;
		}
	}

	int removed = 0;
	for (int i = 0; i < Stones::COUNT; i++) {
		if (stones.stone[i].state == Stones::State::KILL_ANIM) {
			stones_explode(i);
		} else if (stones.stone[i].state == Stones::State::REMOVED) {
			removed++;
		}
	}
	if (removed >= Stones::COUNT) {
		return true;
	}

	const auto reset_phase = [&](int next) {
		stones.phase = next;
		boss.frame = 0;
		stones.timer = 0;
		stones.attack = 0;
	};

	switch (stones.phase) {
	case 0:
		if (
			(boss.frame == 50) || (boss.frame == 52) || (boss.frame == 54) ||
			(boss.frame == 58) || (boss.frame == 60) || (boss.frame == 62)
		) {
			stones.stone[Stones::INNER_WEST].sprite++;
			stones.stone[Stones::INNER_EAST].sprite++;
		} else if (boss.frame == 64) {
			stones.stone[Stones::INNER_WEST].sprite++;
			stones.stone[Stones::INNER_EAST].sprite++;
			stones.stone[Stones::INNER_WEST].state = Stones::State::ACTIVE;
			stones.stone[Stones::INNER_EAST].state = Stones::State::ACTIVE;
			reset_phase(1);
		}
		break;
	case 1:
		if ((boss.frame == 30) || (boss.frame == 200)) {
			boss.emblem_frames = EMBLEM_FRAMES;
		}
		stones_attack_inner();
		if (stones.timer > PHASE_TIMEOUT_INNER) {
			for (int i = 0; i < 2; i++) {
				if (stones.stone[i].state == Stones::State::ACTIVE) {
					stones.stone[i].state = Stones::State::KILL_ANIM;
				}
			}
		}
		if ((removed >= 2) && ((boss.frame % 3) == 0)) {
			const bool w = stones_wake(Stones::OUTER_WEST);
			const bool e = stones_wake(Stones::OUTER_EAST);
			if (w || e) {
				reset_phase(2);
			}
			stones.timer = 0;
		}
		break;
	case 2:
		if (stones.timer > PHASE_TIMEOUT_INNER) {
			for (int i = Stones::OUTER_WEST; i < Stones::NORTH; i++) {
				if (stones.stone[i].state == Stones::State::ACTIVE) {
					stones.stone[i].state = Stones::State::KILL_ANIM;
				}
			}
		}
		if (removed >= 4) {
			reset_phase(3);
			boss.x = (stones.stone[Stones::NORTH].x - 16);
			boss.y = stones.stone[Stones::NORTH].y;
		} else {
			stones_attack_outer(removed);
		}
		break;
	case 3:
		if (
			stones_barrier_step(BARRIER_OPEN_TILES) && ((boss.frame % 3) == 0) &&
			stones_wake(Stones::NORTH)
		) {
			reset_phase(4);
		}
		break;
	case 4:
		if (boss.frame == 1) {
			boss.emblem_frames = EMBLEM_FRAMES;
		}
		switch (stones.attack) {
		case 0: stones_attack_laser_walls(); break;
		case 1: stones_attack_symmetric_fan(); break;
		case 2: stones_attack_aimed_lasers(); break;
		case 3: stones_attack_gravity(); break;
		case 4: stones_attack_accelerating_rings(); break;
		case 5: stones_attack_random_lasers(); break;
		}
		if (boss.frame == 0) {
			stones.attack++;
			if (stones.attack > 5) {
				stones.phase = 5;
				stones.attack = 0;
			}
		}
		// Quirk: the North stone cannot be brought past 500 damage here.
		if (stones.stone[Stones::NORTH].damage > PHASE_4_DAMAGE_CAP) {
			stones.stone[Stones::NORTH].damage = PHASE_4_DAMAGE_CAP;
		}
		break;
	case 5:
		if (((boss.frame % 3) == 0) && (stones.attack == 0)) {
			stones.attack = stones_sleep_north();
		}
		if (stones_barrier_step(BARRIER_CLOSE_TILES)) {
			reset_phase(6);
		}
		break;
	case 6:
		if (boss.frame == 1) {
			boss.emblem_frames = EMBLEM_FRAMES;
		}
		switch (stones.attack) {
		case 0:
		case 2: stones_attack_dual_spiral(); break;
		case 1: stones_attack_aimed_pincers(); break;
		case 3: stones_attack_laser_barrage(); break;
		}
		if (boss.frame == 0) {
			stones.attack++;
			if (stones.attack > 3) {
				stones.phase = 7;
			}
		}
		break;
	case 7:
		if (
			stones_barrier_step(BARRIER_OPEN_TILES) && ((boss.frame % 3) == 0) &&
			stones_wake(Stones::NORTH)
		) {
			reset_phase(8);
		}
		break;
	case 8:
		if (boss.frame == 1) {
			boss.emblem_frames = EMBLEM_FRAMES;
		}
		switch (stones.attack) {
		case 0: stones_attack_closing_lasers(); break;
		case 1: stones_attack_symmetric_fan(); break;
		case 2: stones_attack_pincer_pellets(); break;
		case 3: stones_attack_gravity(); break;
		case 4: stones_attack_accelerating_rings(); break;
		case 5: stones_attack_random_lasers(); break;
		}
		if (boss.frame == 0) {
			stones.attack++;
			if (stones.attack > 5) {
				stones.attack = 1;
			}
			if (stones.timer > PHASE_TIMEOUT_FINAL) {
				stones.stone[Stones::NORTH].state = Stones::State::KILL_ANIM;
			}
		}
		break;
	}
	return false;
}
