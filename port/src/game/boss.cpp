#include <initializer_list>

#include "world.hpp"

// What all midbosses and bosses share.

const StageRules STAGE_RULES[STAGES] = {
	{ 0x74, 300, 2260, { 700, 1400 }, 1, 4 }, // midboss, Rika
	{ 0x50, 380, 2400, { 700, 1500 }, 1, 4 }, // midboss, Meira
	{ 0x67, 280, 930, { 500, 0 }, 1, 4 }, // midbosses, Five Magic Stones
	{ 0x3B0, 400, 900, { 0, 0 }, 2, 1 }, // midboss, Marisa
	{ -1, 0, 600, { 0, 0 }, 1, 1 }, // no midboss, Mima
	{ 0xC8, 0, 1800, { 0, 0 }, 1, 2 }, // Extra midboss (timed), Evil Eye Sigma
};

float World::boss_health() const {
	if (boss.defeated) {
		return 0;
	}
	const StageRules &rules = STAGE_RULES[data.number];
	const int hp = (boss_active ? rules.boss_hp : rules.midboss_hp);
	const int left = (hp - boss.damage);
	return ((left < 0) ? 0 : (float(left) / hp));
}

void World::midboss_update() {
	switch (data.number) {
	case 0: stage1_midboss_update(); break;
	case 1: stage2_midboss_update(); break;
	case 2: stage3_midboss_update(); break;
	case 3: stage4_midboss_update(); break;
	case 5: stage6_midboss_update(); break;
	}
}

void World::boss_start() {
	homing_x = -1;
	homing_y = -1;
	switch (data.number) {
	case 0: rika_start(); break;
	case 1: meira_start(); break;
	case 2: stones_start(); break;
	case 3: marisa_start(); break;
	case 4: mima_start(); break;
	case 5: sigma_start(); break;
	}
}

bool World::boss_update() {
	switch (data.number) {
	case 0: return rika_update();
	case 1: return meira_update();
	case 2: return stones_update();
	case 3: return marisa_update();
	case 4: return mima_update();
	case 5: return sigma_update();
	}
	return true;
}

// Something of its own behind each boss, only while it attacks. Midbosses have
// none.
void World::boss_draw_emblem(int center_x, int center_y) {
	constexpr float STEP = (1 / 24.0f);
	const bool shown = (boss.emblem_frames > 0);
	boss.emblem_frames -= shown;
	boss.emblem += (shown ? STEP : -STEP);
	boss.emblem = ((boss.emblem < 0) ? 0 : ((boss.emblem > 1) ? 1 : boss.emblem));
	if (boss.emblem == 0) {
		return;
	}
	const float strength = boss.emblem;
	draw.tint(
		EFFECT_GLOW, center_x, center_y, 250, 250, rgba(0x180018, int(120 * strength))
	);
	// Grows out of the boss, and goes on growing while it disappears.
	const float size = (shown ? (90 + (120 * strength)) : (250 - (40 * strength)));
	const int turn = int(stage_frame * 150);
	switch (data.number) {
	case 0: {
		// Rika builds machines: a large cogwheel that drives a small one.
		constexpr float RATIO = 0.5f;
		const float reach = (size * 0.66f);
		const auto wheel = [&](float x, float y, float w, int angle) {
			draw.tint(
				EFFECT_COGWHEEL, x, y, w, w, rgba(0x6A3808, int(190 * strength)), angle
			);
			draw.light(
				EFFECT_COGWHEEL, x, y, w, w, rgba(0xE8A040, int(130 * strength)), angle
			);
		};
		wheel(center_x, center_y, size, turn);
		for (const int side : { -1, 1 }) {
			wheel(
				(center_x + (side * reach * 0.86f)), (center_y + (reach * 0.5f)),
				(size * RATIO), int(-turn / RATIO)
			);
		}
		break;
	}
	case 1:
		// Meira is a samurai: blades that turn around a flower.
		draw.tint(
			EFFECT_BLADES, center_x, center_y, size, size,
			rgba(0x5018A0, int(220 * strength)), (-turn * 2)
		);
		draw.light(
			EFFECT_BLADES, center_x, center_y, size, size,
			rgba(0xC8A0FF, int(170 * strength)), (-turn * 2)
		);
		break;
	case 2:
		// Five linked crystals for the Five Magic Stones.
		draw.tint(
			EFFECT_CRYSTALS, center_x, center_y, size, size,
			rgba(0x2828A8, int(210 * strength)), turn
		);
		draw.light(
			EFFECT_CRYSTALS, center_x, center_y, size, size,
			rgba(0x88D0FF, int(160 * strength)), turn
		);
		break;
	case 3:
		// A faceted star and orbiting little stars for Marisa.
		draw.tint(
			EFFECT_STARS, center_x, center_y, size, size,
			rgba(0xA02070, int(210 * strength)), turn
		);
		draw.light(
			EFFECT_STARS, center_x, center_y, size, size,
			rgba(0xFFD060, int(170 * strength)), turn
		);
		break;
	case 4:
		// A crescent moon for Mima, shifting crimson-violet in Form 2.
		if (mima.phase >= 9) {
			draw.tint(
				EFFECT_MOON, center_x, center_y, size, size,
				rgba(0x981038, int(220 * strength)), (-turn * 2)
			);
			draw.light(
				EFFECT_MOON, center_x, center_y, size, size,
				rgba(0xFF90B8, int(180 * strength)), (-turn * 2)
			);
		} else {
			draw.tint(
				EFFECT_MOON, center_x, center_y, size, size,
				rgba(0x481898, int(210 * strength)), -turn
			);
			draw.light(
				EFFECT_MOON, center_x, center_y, size, size,
				rgba(0xB8C8FF, int(175 * strength)), -turn
			);
		}
		break;
	case 5: {
		// An open mechanical eye for Evil Eye Sigma, shifting crimson-gold in Phase 9.
		const int sway = int((sin256(stage_frame) * 8));
		if (sigma.phase >= 9) {
			draw.tint(
				EFFECT_EYE, center_x, center_y, size, size,
				rgba(0xB01818, int(225 * strength)), sway
			);
			draw.light(
				EFFECT_EYE, center_x, center_y, size, size,
				rgba(0xFFD060, int(185 * strength)), sway
			);
		} else {
			draw.tint(
				EFFECT_EYE, center_x, center_y, size, size,
				rgba(0x881028, int(215 * strength)), sway
			);
			draw.light(
				EFFECT_EYE, center_x, center_y, size, size,
				rgba(0xFF7090, int(180 * strength)), sway
			);
		}
		break;
	}
	}
}

// The same for all bosses.
void World::boss_draw_health(int center_x, int center_y) {
	// The midboss is close to the top of the screen, where a larger one would be
	// cut off.
	boss_draw_health_at(
		center_x, center_y, boss_health(), boss.ring_frame,
		(boss_active ? 148 : 108), boss_active
	);
}

void World::boss_draw_health_at(
	int center_x, int center_y, float health, int &ring_frame, float size,
	bool show_ticks
) {
	constexpr int FRAMES_TO_APPEAR = 40;
	ring_frame += (ring_frame < FRAMES_TO_APPEAR);
	const float grown = (float(ring_frame) / FRAMES_TO_APPEAR);
	// What is left of its health. Fills up at first, and then empties clockwise from the top.
	const float ring_line = (size * 0.465f); // from the center to the line
	draw.health_ring(
		center_x, center_y, size, (health * grown), int(255 * grown)
	);
	if (show_ticks) {
		// Where the boss changes its attack.
		const int hp = STAGE_RULES[data.number].boss_hp;
		for (const int damage : STAGE_RULES[data.number].boss_attack_changes) {
			if (damage <= 0) {
				continue;
			}
			const float angle = ((damage * 6.2831853f) / hp);
			const float x = (center_x + (ring_line * __builtin_sinf(angle)));
			const float y = (center_y - (ring_line * __builtin_cosf(angle)));
			// A line across the ring. Dots would look like bullets.
			draw.tint(
				EFFECT_STREAK, x, y, 18, 7, rgba(0xFFF050, int(255 * grown)),
				int(((damage * 65536) / hp) + (65536 / 4))
			);
		}
	}
}

// Keeps the original's timing, sounds and slow motion.
void World::boss_explosion(int center_x, int center_y, int frame) {
	constexpr int FRAMES_GATHER = 32;
	if (frame < FRAMES_GATHER) {
		if (frame == 1) {
			sounds.play(SOUND_BOSS_DEFEATED);
		}
		const float rest = (float(FRAMES_GATHER - frame) / FRAMES_GATHER);
		const int alpha = int(230 * (1 - rest));
		draw.light(
			EFFECT_RING, center_x, center_y, (460 * rest), (460 * rest),
			rgba(0xFFC860, alpha)
		);
		draw.light(
			EFFECT_RING, center_x, center_y, (330 * rest), (330 * rest),
			rgba(0xFF5078, alpha)
		);
		draw.light(
			EFFECT_GLOW, center_x, center_y, (60 + (120 * (1 - rest))),
			(60 + (120 * (1 - rest))), rgba(0xFFFFFF, alpha)
		);
		return;
	}
	frame -= FRAMES_GATHER;
	if (frame >= 26) {
		return;
	}
	if (frame == 0) {
		sounds.play(SOUND_BOSS_EXPLOSION);
		effects.boss_bursts(center_x, center_y);
		shake = 6;
	}
	slowdown = ((frame >= 24) ? 1 : ((frame <= 20) ? 3 : 2));
	// One soft flash instead of flickering.
	palette.tone = (Palette::TONE_NORMAL + ((frame < 20) ? ((20 - frame) * 2) : 0));
}
