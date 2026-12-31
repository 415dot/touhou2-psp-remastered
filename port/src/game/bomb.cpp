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
		if (bomb_reimu_a()) {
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
	draw.bomb_picture(PICTURE_X, PICTURE_Y, rgba(0xFFFFFF, int(190 * shown)));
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
