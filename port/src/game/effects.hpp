#pragma once

#include <cstdint>

#include "draw_list.hpp"

// Full-colour effects, which the original doesn't have. They never change how
// the game plays, and use random numbers of their own for that reason.
class Effects {
public:
	bool reduced = false; // about half of everything

	// Positions are centers, in the original's screen coordinates.
	void enemy_killed(float x, float y);
	void shot_hit(float x, float y);
	void player_hit(float x, float y);
	void item_taken(float x, float y, uint32_t rgb);
	void bullet_vanishes(float x, float y);
	void bomb_starts(float x, float y);
	void bomb_ends(float x, float y);
	void boss_burns(float x, float y); // while it explodes
	void boss_bursts(float x, float y);

	void update(DrawList &draw);
	void clear() { *this = Effects(reduced); }

	Effects(bool reduced = false) : reduced(reduced) {}

private:
	struct Particle {
		float x, y, vx, vy;
		float size, growth;
		float drag; // what is left of the speed after a frame
		uint32_t rgb;
		uint8_t age, life; // life 0: unused
		uint8_t alpha;
		EffectPicture picture;
		bool tint;
		uint16_t angle;
		int16_t spin;
	};
	static constexpr int COUNT = 160;

	Particle &add(
		EffectPicture picture, float x, float y, float size, float growth,
		uint32_t rgb, int alpha, int life
	);
	void scatter(
		EffectPicture picture, int count, float x, float y, float speed,
		float size, uint32_t rgb, int life
	);
	float random(float min, float max);

	Particle particles[COUNT] = {};
	int next = 0;
	uint32_t seed = 1;
};
