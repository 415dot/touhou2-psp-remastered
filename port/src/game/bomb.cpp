#include "world.hpp"

namespace {

constexpr int CENTER_X = PLAYFIELD_CENTER_X;
constexpr int CENTER_Y = (PLAYFIELD_TOP + (PLAYFIELD_H / 2));
constexpr int PICTURE_X = 112;
constexpr int PICTURE_Y = 90;
constexpr int FRAME_BACK = 136;
constexpr int FRAME_END = 156;
constexpr uint32_t VEIL_COLOR = 0x180830;
constexpr float VEIL_ALPHA = 130;

}

void World::bomb_start() {
	if (bomb.active || !player.bombs) {
		return;
	}
	player.bombs--;
	player.invincible_through_bomb = true;
	stage_bombs++;
	total_bombs++;
	bomb.active = true;
	bomb.opening = true;
	bomb.frame = 0;
	sounds.play(SOUND_BOMB);
	bullets_clear();
	effects.bomb_starts(player.center_x(), player.center_y());
}

void World::bomb_update() {
	constexpr int CIRCLE_FRAMES = 32;
	if (!bomb.active) {
		return;
	}
	bomb.frame++;
	if (!bomb.opening) {
		const bool done = (
			(shottype == 0) ? bomb_reimu_a() :
			((shottype == 1) ? bomb_reimu_b() : bomb_reimu_c())
		);
		if (done) {
			bomb.active = false;
			player.invincible_through_bomb = false;
			player.invincible_frames = 70;
		}
		return;
	}
	if (bomb.frame > CIRCLE_FRAMES) {
		if (bomb.frame == (CIRCLE_FRAMES + 2)) {
			bomb.opening = false;
			bomb.frame = 0;
		}
		return;
	}
	// Charms gather around the middle.
	const float rest = (1 - (float(bomb.frame) / CIRCLE_FRAMES));
	const int alpha = int(255 * (1 - (rest * 0.6f)));
	draw.veil(
		PLAYFIELD_LEFT, PLAYFIELD_TOP, PLAYFIELD_W, PLAYFIELD_H,
		rgba(VEIL_COLOR, int(VEIL_ALPHA * (1 - rest)))
	);
	for (int i = 0; i < 24; i++) {
		const uint8_t angle = ((bomb.frame * 3) + ((i * 32) / 3));
		const Vector v = polar(angle, int(16 + (240 * rest)));
		draw.light(
			EFFECT_STREAK, (CENTER_X + v.x), (CENTER_Y + v.y), 44, 14,
			rgba(((i & 1) ? 0xFF6080 : 0xFFF0D0), alpha), ((angle + 64) << 8)
		);
	}
	draw.light(
		EFFECT_GLOW, CENTER_X, CENTER_Y, (200 * (1 - rest)), (200 * (1 - rest)),
		rgba(0xB070FF, 200)
	);
}

// Returns true at the end of the bomb. Its length, sounds and slow motion are
// the original's.
bool World::bomb_reimu_a() {
	constexpr int FRAME_PICTURE = 64;
	constexpr int FRAME_FLASH = 86;
	const int frame = bomb.frame;
	if (frame >= FRAME_END) {
		palette.tone = Palette::TONE_NORMAL;
		return true;
	}
	bomb_draw_reimu_a();
	if (frame == 1) {
		shake = 3;
	}
	if ((frame > FRAME_PICTURE) && (frame < FRAME_BACK)) {
		sparks_add(CENTER_X, CENTER_Y, 50, 1, false);
	}
	if (frame == FRAME_FLASH) {
		sounds.play(SOUND_BOMB_FLASH);
	} else if ((frame >= 32) && (frame < FRAME_FLASH) && !(frame & 3)) {
		sounds.play(SOUND_BOMB_PARTICLES);
	}
	if ((frame > FRAME_FLASH) && (frame < FRAME_BACK)) {
		slowdown = ((frame > 111) ? 2 : 1);
		if (!(frame & 7)) {
			shake = 2.5f;
		}
	}
	if (frame == FRAME_BACK) {
		sounds.play(SOUND_BOMB_END);
		slowdown = 1;
		shake = 5;
		bullets_clear();
		effects.bomb_ends(CENTER_X, CENTER_Y);
	}
	if (frame >= FRAME_BACK) {
		palette.tone = (Palette::TONE_NORMAL + ((FRAME_END - frame) * 2));
	}
	return false;
}

void World::bomb_draw_reimu_a() {
	const int frame = bomb.frame;
	// From 0 to 1 at the start, and back at the end.
	const float shown = ((frame < 24)
		? (frame / 24.0f)
		: ((frame > FRAME_BACK) ? (float(FRAME_END - frame) / 20) : 1)
	);
	draw.veil(
		PLAYFIELD_LEFT, PLAYFIELD_TOP, PLAYFIELD_W, PLAYFIELD_H,
		rgba(VEIL_COLOR, int(VEIL_ALPHA * ((frame > FRAME_BACK) ? shown : 1)))
	);
	const int turn = (frame * 220);
	const float size = (250 + (110 * shown) + ((sin256(frame * 4) * 8) / 256));
	draw.light(
		EFFECT_GLOW, CENTER_X, CENTER_Y, (size * 1.5f), (size * 1.5f),
		rgba(0x8040E0, int(170 * shown))
	);
	draw.light(
		EFFECT_CIRCLE, CENTER_X, CENTER_Y, size, size,
		rgba(0xE0B0FF, int(150 * shown)), turn
	);
	draw.light(
		EFFECT_CIRCLE, CENTER_X, CENTER_Y, (size * 0.62f), (size * 0.62f),
		rgba(0xFF90B0, int(150 * shown)), (-turn * 2)
	);
	draw.bomb_picture(PICTURE_X, PICTURE_Y, rgba(0xFFFFFF, int(190 * shown)), 0);
	// Four orbs circle around it, and waves of light spread out.
	for (int i = 0; i < 4; i++) {
		const uint8_t angle = ((frame * 3) + (i * 64));
		const Vector v = polar(angle, int(150 * shown));
		const float x = (CENTER_X + v.x);
		const float y = (CENTER_Y + v.y);
		const int alpha = int(230 * shown);
		draw.light(EFFECT_GLOW, x, y, 84, 84, rgba(0xFF5078, alpha));
		draw.tint(EFFECT_DISC, x, y, 40, 40, rgba(0xD01838, alpha));
		draw.tint(EFFECT_YINYANG, x, y, 40, 40, rgba(0xFFFFFF, alpha), (turn * 5));
	}
	for (int i = 0; i < 2; i++) {
		const int age = ((frame + (i * 14)) % 28);
		const float wave = (60 + (age * 16));
		draw.light(
			EFFECT_RING, CENTER_X, CENTER_Y, wave, wave,
			rgba(0xD0A0FF, int((28 - age) * 6 * shown))
		);
	}
}

// Reimu B bomb: expanding seal runes followed by bomb2.pi and shockwaves.
bool World::bomb_reimu_b() {
	constexpr int RUNES_END = 100;
	constexpr int PIC_END = 132;
	constexpr int END_FRAME = 152;
	const int f = bomb.frame;
	if (f >= END_FRAME) {
		slowdown = 1;
		palette.tone = Palette::TONE_NORMAL;
		return true;
	}
	if (f < RUNES_END) {
		const float grow = (float(f) / RUNES_END);
		draw.veil(
			PLAYFIELD_LEFT, PLAYFIELD_TOP, PLAYFIELD_W, PLAYFIELD_H,
			rgba(0x180828, int(160 * (0.4f + (0.6f * grow))))
		);
		// Expanding seal matrix inspired by the original text-mode bomb overlay.
		for (int i = 0; i < 3; i++) {
			const float size = (90 + (grow * 260) + (i * 72));
			draw.light(
				EFFECT_CIRCLE, CENTER_X, CENTER_Y, size, size,
				rgba(((i & 1) ? 0xD060FF : 0xFF4068), int(120 + (60 * grow))),
				((f * 260) * ((i & 1) ? -1 : 1))
			);
		}
		for (int i = 0; i < 12; i++) {
			const uint8_t angle = uint8_t((f * 2) + ((i * 256) / 12));
			const Vector v = polar(angle, int(32 + (grow * 170)));
			draw.light(
				EFFECT_STAR, (CENTER_X + v.x), (CENTER_Y + v.y), 28, 28,
				rgba(0xFF90B8, 190), (f * 320)
			);
		}
		if ((f & 7) == 4) {
			sounds.play(SOUND_BOMB_END);
		}
		sparks_add(CENTER_X, CENTER_Y, 64, 1, false);
		return false;
	}
	if (f < PIC_END) {
		const float alpha = (1.0f - (float(f - RUNES_END) / (PIC_END - RUNES_END)));
		slowdown = 2;
		draw.veil(
			PLAYFIELD_LEFT, PLAYFIELD_TOP, PLAYFIELD_W, PLAYFIELD_H,
			rgba(0x100420, 175)
		);
		draw.light(
			EFFECT_GLOW, CENTER_X, CENTER_Y, 380, 380,
			rgba(0xB060FF, int(190 * alpha))
		);
		draw.bomb_picture(
			PLAYFIELD_LEFT, 84, rgba(0xFFFFFF, int(215 * (0.4f + (0.6f * alpha)))), 1
		);
		for (int i = 0; i < 3; i++) {
			const float wave = (80 + (((f - RUNES_END) + (i * 10)) % 30) * 14);
			draw.light(
				EFFECT_RING, CENTER_X, CENTER_Y, wave, wave,
				rgba(0xFFD0F0, int(180 * alpha))
			);
		}
		if (!(f & 3)) {
			sounds.play(SOUND_BOMB_PARTICLES);
		}
		shake = 3.0f;
		palette.tone = (200 - ((f - RUNES_END) * 3));
		return false;
	}
	if (f == PIC_END) {
		sounds.play(SOUND_BOMB_END);
		slowdown = 1;
		shake = 6.0f;
		bullets_clear();
		effects.bomb_ends(CENTER_X, CENTER_Y);
	}
	palette.tone = (200 - ((f - PIC_END) * 5));
	return false;
}

// Reimu C bomb: sweeping crimson curtains followed by full-screen bomb3.pi.
bool World::bomb_reimu_c() {
	constexpr int SMEAR_END = 68;
	constexpr int PIC_END = 80;
	constexpr int END_FRAME = 96;
	const int f = bomb.frame;
	if (f >= END_FRAME) {
		slowdown = 1;
		palette.tone = Palette::TONE_NORMAL;
		return true;
	}
	if (f == 1) {
		sounds.play(SOUND_BOMB_FLASH);
	}
	if (f < SMEAR_END) {
		const float t = (float(f) / SMEAR_END);
		draw.veil(
			PLAYFIELD_LEFT, PLAYFIELD_TOP, PLAYFIELD_W, PLAYFIELD_H,
			rgba(0x280410, int(150 + (40 * t)))
		);
		for (int i = 0; i < 16; i++) {
			const float x = (PLAYFIELD_LEFT + 12 + (i * 24));
			const float len = (80 + ((sin256((f * 5) + (i * 23)) + 256) * 0.55f));
			const float y = (PLAYFIELD_TOP + (t * PLAYFIELD_H) - (i & 3) * 24);
			draw.light(
				EFFECT_STREAK, x, y, len, 14,
				rgba(((i & 1) ? 0xFF3850 : 0xFFA040), int(150 + (80 * t))), 0x4000
			);
		}
		if (f >= 48) {
			slowdown = 2;
			shake = 2.5f;
			palette.tone = (Palette::TONE_NORMAL + ((f - 48) * 5));
		}
		sparks_add(CENTER_X, CENTER_Y, 72, 1, false);
		return false;
	}
	if (f < PIC_END) {
		if (f & 1) {
			sounds.play(SOUND_BOMB_END);
		}
		draw.veil(
			PLAYFIELD_LEFT, PLAYFIELD_TOP, PLAYFIELD_W, PLAYFIELD_H,
			rgba(0x200008, 175)
		);
		draw.bomb_picture(
			PLAYFIELD_LEFT, PLAYFIELD_TOP, rgba(0xFFFFFF, 225), 2
		);
		for (int i = 0; i < 8; i++) {
			const uint8_t angle = uint8_t((i * 32) + (f * 6));
			const Vector v = polar(angle, 140);
			draw.light(
				EFFECT_STREAK, (CENTER_X + v.x), (CENTER_Y + v.y), 120, 12,
				rgba(0xFFD060, 180), (angle << 8)
			);
		}
		palette.tone = (Palette::TONE_NORMAL + ((PIC_END - f) * 7));
		shake = 4.0f;
		return false;
	}
	if (f == PIC_END) {
		slowdown = 1;
		shake = 6.0f;
		bullets_clear();
		effects.bomb_ends(CENTER_X, CENTER_Y);
	}
	palette.tone = (200 - ((f - PIC_END) * 5));
	return false;
}
