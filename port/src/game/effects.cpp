#include "effects.hpp"

#include <cmath>

namespace {

constexpr float TAU = 6.2831853f;

constexpr uint32_t FIRE = 0xFF7A3C;
constexpr uint32_t PINK = 0xFF5078;
constexpr uint32_t GOLD = 0xFFC860;
constexpr uint32_t VIOLET = 0xB070FF;
constexpr uint32_t WHITE = 0xFFFFFF;

}

float Effects::random(float min, float max) {
	seed = ((seed * 1664525) + 1013904223);
	return (min + ((max - min) * (float(seed >> 16) / 65535)));
}

Effects::Particle &Effects::add(
	EffectPicture picture, float x, float y, float size, float growth,
	uint32_t rgb, int alpha, int life
) {
	Particle &p = particles[next];
	next = ((next + 1) % COUNT);
	p = {};
	p.x = x;
	p.y = y;
	p.size = size;
	p.growth = growth;
	p.drag = 1;
	p.rgb = rgb;
	p.alpha = alpha;
	p.life = life;
	p.picture = picture;
	return p;
}

void Effects::scatter(
	EffectPicture picture, int count, float x, float y, float speed, float size,
	uint32_t rgb, int life
) {
	if (reduced) {
		count = ((count + 1) / 2);
	}
	for (int i = 0; i < count; i++) {
		const float angle = random(0, TAU);
		const float v = (speed * random(0.35f, 1));
		const int frames = int(life * random(0.6f, 1));
		Particle &p = add(
			picture, x, y, (size * random(0.6f, 1.2f)), (-size * 0.5f / life), rgb,
			230, frames
		);
		p.vx = (std::cos(angle) * v);
		p.vy = (std::sin(angle) * v);
		p.drag = 0.93f;
		p.angle = uint16_t(int32_t((angle / TAU) * 65536));
	}
}

void Effects::enemy_killed(float x, float y) {
	add(EFFECT_GLOW, x, y, 40, 3.0f, FIRE, 220, 16);
	add(EFFECT_GLOW, x, y, 26, 0.5f, WHITE, 230, 8);
	add(EFFECT_RING, x, y, 14, 4.2f, GOLD, 210, 15);
	scatter(EFFECT_STREAK, 7, x, y, 5.5f, 24, GOLD, 18);
	scatter(EFFECT_GLOW, 6, x, y, 2.6f, 18, PINK, 24);
}

void Effects::shot_hit(float x, float y) {
	add(EFFECT_STAR, x, y, 18, 0.6f, GOLD, 150, 6);
	if (!reduced) {
		scatter(EFFECT_STREAK, 1, x, y, 4, 14, GOLD, 9);
	}
}

void Effects::player_hit(float x, float y) {
	add(EFFECT_RING, x, y, 16, 8, PINK, 255, 22);
	add(EFFECT_RING, x, y, 8, 5, WHITE, 220, 18);
	add(EFFECT_GLOW, x, y, 90, 2, PINK, 230, 16);
	scatter(EFFECT_STREAK, 16, x, y, 8, 34, PINK, 26);
	scatter(EFFECT_STAR, 8, x, y, 4, 20, WHITE, 30);
}

void Effects::item_taken(float x, float y, uint32_t rgb) {
	add(EFFECT_RING, x, y, 10, 2.4f, rgb, 170, 10);
	add(EFFECT_STAR, x, y, 26, 0, WHITE, 150, 8);
}

void Effects::bullet_vanishes(float x, float y) {
	Particle &p = add(EFFECT_STAR, x, y, 22, 0.8f, VIOLET, 230, 18);
	p.vy = -0.6f;
	p.spin = 900;
}

void Effects::bomb_starts(float x, float y) {
	add(EFFECT_RING, x, y, 20, 14, WHITE, 230, 26);
	add(EFFECT_GLOW, x, y, 120, 6, VIOLET, 230, 20);
}

void Effects::bomb_ends(float x, float y) {
	add(EFFECT_RING, x, y, 60, 18, WHITE, 220, 22);
	add(EFFECT_RING, x, y, 30, 13, VIOLET, 220, 26);
	add(EFFECT_GLOW, x, y, 260, 8, VIOLET, 230, 22);
	scatter(EFFECT_STAR, 18, x, y, 9, 30, WHITE, 34);
}

void Effects::boss_burns(float x, float y) {
	const float at_x = (x + random(-30, 30));
	const float at_y = (y + random(-36, 36));
	add(EFFECT_GLOW, at_x, at_y, 30, 3, FIRE, 220, 16);
	add(EFFECT_RING, at_x, at_y, 8, 3.4f, GOLD, 180, 14);
	scatter(EFFECT_STREAK, 2, at_x, at_y, 5, 22, GOLD, 16);
}

void Effects::boss_bursts(float x, float y) {
	add(EFFECT_GLOW, x, y, 200, 12, FIRE, 255, 30);
	add(EFFECT_GLOW, x, y, 120, 4, WHITE, 255, 18);
	add(EFFECT_RING, x, y, 30, 17, WHITE, 240, 26);
	add(EFFECT_RING, x, y, 20, 11, GOLD, 240, 34);
	add(EFFECT_RING, x, y, 10, 7, PINK, 230, 42);
	scatter(EFFECT_STREAK, 26, x, y, 13, 46, GOLD, 40);
	scatter(EFFECT_GLOW, 16, x, y, 6, 40, FIRE, 46);
	scatter(EFFECT_STAR, 12, x, y, 8, 34, WHITE, 44);
}

void Effects::update(DrawList &draw) {
	for (auto &p : particles) {
		if (p.life == 0) {
			continue;
		}
		if (++p.age >= p.life) {
			p.life = 0;
			continue;
		}
		p.x += p.vx;
		p.y += p.vy;
		p.size += p.growth;
		p.angle += p.spin;
		draw.moving(int(p.vx * 16), int(p.vy * 16));
		p.vx *= p.drag;
		p.vy *= p.drag;
		// Fades out faster and faster.
		const float rest = (1 - (float(p.age) / p.life));
		const uint32_t color = rgba(p.rgb, int(p.alpha * rest * (2 - rest)));
		const float height = (p.size * ((p.picture == EFFECT_STREAK) ? 0.3f : 1));
		draw.light(p.picture, p.x, p.y, p.size, height, color, p.angle);
	}
	draw.still();
}
