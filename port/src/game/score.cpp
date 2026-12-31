#include "world.hpp"

namespace {

constexpr int32_t EXTENDS[] = { 100000, 200000, 300000, 500000, 800000, 99999999 };

}

void World::score_init() {
	extends = 0;
	while (EXTENDS[extends] <= score) {
		extends++;
	}
	score_delta = 0;
}

void World::score_check_extend(bool as_bomb) {
	if (score > hiscore) {
		hiscore = score;
	}
	if (EXTENDS[extends] > score) {
		return;
	}
	if (player.lives < Player::LIVES_MAX) {
		player.lives++;
		sounds.play(SOUND_EXTEND);
	} else if (as_bomb) {
		if (player.bombs < Player::BOMBS_MAX) {
			player.bombs++;
		}
		sounds.play(SOUND_EXTEND);
	}
	extends++;
}

void World::score_update() {
	if (score_delta == 0) {
		score_step = 0;
		return;
	}
	// Counts up at a speed that suits the largest amount so far.
	int32_t step = (((score_delta < 32) ? 32 : score_delta) >> 5);
	if (score_step < step) {
		score_step = ((step > 1111) ? 1111 : step);
	}
	if (score_step > score_delta) {
		score_step = score_delta;
	}
	score_delta -= score_step;
	score += score_step;
	score_check_extend(true);
}

void World::score_commit() {
	score += score_delta;
	score_delta = 0;
	score_step = 0;
}

void World::score_add_bonus() {
	// The original keeps [score_delta], so it is counted once more during the
	// following frames.
	score += score_delta;
	score_check_extend(false);
}
