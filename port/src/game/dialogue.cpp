#include <cstdio>

#include "world.hpp"

namespace {

constexpr int BOX_H = 64;
constexpr int BOX_TOP = (PLAYFIELD_BOTTOM - BOX_H);
constexpr int SLIDE_SPEED = 16;
constexpr int LINE_LENGTH = 36;
constexpr int CHARACTERS_START = 6;
constexpr int CHARACTERS_END = ((2 * LINE_LENGTH) + 8);

// In the order of StageView's table.
enum Face : uint8_t {
	NEUTRAL, HUSHED, ANGRY, JOY, FROWN, FALL, CRY, SWEAT, GENJII, RIKA, QUESTION,
	FLIRTY, MEIRA, MEIRA_SWEAT, MIMA_SMILE, MIMA_FROWN, MARISA_SMILE,
	MARISA_FROWN
};

constexpr Face STAGE_1_FACES[] = {
	NEUTRAL, GENJII, CRY, GENJII, JOY, GENJII, NEUTRAL, GENJII,
	RIKA, RIKA, FALL, FROWN, RIKA, RIKA, ANGRY, RIKA,

	RIKA, RIKA, SWEAT, GENJII, HUSHED, RIKA, JOY, GENJII,
};
constexpr Face STAGE_2_FACES[] = {
	NEUTRAL, GENJII,
	MEIRA, MEIRA, SWEAT, FLIRTY, MEIRA, MEIRA, FLIRTY, JOY, MEIRA_SWEAT, QUESTION,
	MEIRA, MEIRA, GENJII, QUESTION, MEIRA, FLIRTY, JOY, MEIRA, JOY, MEIRA_SWEAT,
	SWEAT, MEIRA_SWEAT,

	JOY, QUESTION, SWEAT, JOY, GENJII, MEIRA_SWEAT, SWEAT, GENJII, QUESTION,
	GENJII, FROWN,
};
constexpr Face STAGE_3_FACES[] = {
	ANGRY, GENJII, GENJII, FROWN, GENJII, CRY, GENJII, NEUTRAL,

	FROWN, GENJII, FROWN,
};
constexpr Face STAGE_4_FACES[] = {
	// Pre-boss intro (0..7)
	SWEAT, GENJII, GENJII, SWEAT, GENJII, SWEAT, GENJII, SWEAT,
	// Mima (8..23)
	MIMA_SMILE, ANGRY, GENJII, FROWN, ANGRY, ANGRY, MIMA_SMILE, MIMA_SMILE,
	FROWN, GENJII, ANGRY, ANGRY, MIMA_SMILE, MIMA_SMILE, MIMA_SMILE, MIMA_SMILE,
	// Marisa (24..34)
	SWEAT, MARISA_SMILE, ANGRY, MARISA_SMILE, MARISA_SMILE, MARISA_SMILE, ANGRY,
	MARISA_SMILE, GENJII, NEUTRAL, GENJII,
	// Post-boss generic (35..38)
	MARISA_FROWN, NEUTRAL, GENJII, NEUTRAL,
	// Post-boss continued (39..46)
	GENJII, QUESTION, MARISA_SMILE, MARISA_SMILE, FROWN, GENJII, SWEAT,
	MARISA_SMILE,
	// Post-boss not continued (47..51)
	GENJII, GENJII, SWEAT, GENJII, SWEAT,
};

struct Script {
	const Face *faces;
	int before_boss; // number of boxes
	int all;
	// Box at which the boss appears and its music starts, 0 for the first one,
	// when only the music starts.
	int appears_at;
	int boss_x, boss_y, boss_sprite;
};
template <int N> constexpr int boxes(const Face (&)[N]) { return N; }

constexpr Script SCRIPTS[STAGES] = {
	{ STAGE_1_FACES, 16, boxes(STAGE_1_FACES), 0, 0, 0, 0 },
	{ STAGE_2_FACES, 24, boxes(STAGE_2_FACES), 2, 192, 48, SPRITE_MEIRA },
	{ STAGE_3_FACES, 8, boxes(STAGE_3_FACES), -1, 0, 0, 0 },
	{ STAGE_4_FACES, 35, boxes(STAGE_4_FACES), 24, 176, 64, SPRITE_MARISA },
};

// The screen turns white and back.
constexpr int APPEAR_HALF_FRAMES = 17;

}

int World::dialogue_face() const {
	return SCRIPTS[data.number].faces[dialogue.box];
}

const char *World::dialogue_speaker() const {
	switch (dialogue_face()) {
	case GENJII: return "Genjii";
	case RIKA: return "Rika";
	case MEIRA:
	case MEIRA_SWEAT: return "Meira";
	case MIMA_SMILE:
	case MIMA_FROWN: return "Mima";
	case MARISA_SMILE:
	case MARISA_FROWN: return "Marisa";
	default: return "Reimu";
	}
}

void World::dialogue_line(int line, char *out, int size) const {
	if ((data.number == 3) && (dialogue.box == 42) && (line == 0)) {
		std::snprintf(out, size, "%d times already!!", continues_used);
		return;
	}
	std::snprintf(out, size, "%s", data.text->dialogue[dialogue.box][line]);
}

void World::dialogue_start(bool after_boss) {
	const Script &script = SCRIPTS[data.number];
	phase = Phase::DIALOGUE;
	if (!after_boss && (script.appears_at == 0)) {
		music = Music::BOSS;
	}
	palette.tone = Palette::TONE_NORMAL;
	shake = 0;
	slowdown = 1;
	score_add_bonus();
	dialogue.part = Dialogue::Part::SLIDE_IN;
	dialogue.after_boss = after_boss;
	dialogue.box_left = (PLAYFIELD_RIGHT - SLIDE_SPEED);
	dialogue.box = (after_boss ? script.before_boss : 0);
	dialogue.sequence_end = (after_boss ? script.all : script.before_boss);
	dialogue.characters = CHARACTERS_START;
	dialogue.loops = 0;
	dialogue.text_length[0] = dialogue.text_length[1] = 0;
	if (data.number == 3) {
		if (!after_boss) {
			hide_tiles = true;
			draw.truncate(0);
			sprite_bank = SpriteBank::MIMA_SEAL;
		} else {
			dialogue.box = 35;
			dialogue.sequence_end = (continues_used ? 47 : 52);
		}
	}
	// Everything outside the box stays as it was in the last frame.
	dialogue.scene_commands = draw.count();
}

bool World::dialogue_update(uint8_t keys) {
	Dialogue &d = dialogue;
	switch (d.part) {
	case Dialogue::Part::SLIDE_IN:
		d.box_left -= SLIDE_SPEED;
		if (d.box_left <= PLAYFIELD_LEFT) {
			d.part = Dialogue::Part::TYPE;
		}
		break;
	case Dialogue::Part::TYPE:
		// Holding any key shows the rest at once.
		do {
			for (int line = 0; line < 2; line++) {
				const int length = (d.characters - (line * LINE_LENGTH));
				if ((length > 0) && (length <= LINE_LENGTH)) {
					d.text_length[line] = length;
				}
			}
			d.loops++;
			if (keys || ((d.loops % 3) == 0)) {
				d.characters += 2;
			}
		} while (keys && (d.characters <= CHARACTERS_END));
		if (d.characters > CHARACTERS_END) {
			d.part = Dialogue::Part::RELEASE;
		}
		break;
	case Dialogue::Part::RELEASE:
		if (!keys) {
			d.part = Dialogue::Part::PRESS;
		}
		break;
	case Dialogue::Part::PRESS:
		if (keys) {
			d.text_length[0] = d.text_length[1] = 0;
			d.characters = CHARACTERS_START;
			d.loops = 0;
			d.box++;
			if ((data.number == 3) && !d.after_boss && (d.box == 8)) {
				d.mima_frame = 0;
				d.part = Dialogue::Part::MIMA_APPEARS;
			} else if (d.box == SCRIPTS[data.number].appears_at) {
				d.appear_frame = 0;
				d.part = Dialogue::Part::BOSS_APPEARS;
			} else {
				if ((data.number == 3) && d.after_boss && (d.box == 39) && !continues_used) {
					d.box = 47;
				}
				if (d.box < d.sequence_end) {
					d.part = Dialogue::Part::TYPE;
				} else {
					d.box--;
					d.part = Dialogue::Part::SLIDE_OUT;
				}
			}
		}
		break;
	case Dialogue::Part::MIMA_APPEARS: {
		const int n = ++d.mima_frame;
		if (n == 1) {
			sounds.play(SOUND_BOMB);
		}
		if (n == 150) {
			draw.truncate(0);
			for (int row = 0; row < 8; row++) {
				for (int col = 0; col < 8; col++) {
					draw.sprite(
						(96 + (col * 32)), (row * 32), (128 + (row * 8) + col)
					);
				}
			}
			d.scene_commands = draw.count();
		} else if (n < 150) {
			palette.tone = (Palette::TONE_NORMAL + (((n - 1) / 3) * 2));
		} else if (n < 180) {
			palette.tone = (200 - (((n - 150) * 10) / 3));
		} else {
			palette.tone = Palette::TONE_NORMAL;
			d.part = Dialogue::Part::TYPE;
		}
		break;
	}
	case Dialogue::Part::BOSS_APPEARS: {
		const int n = ++d.appear_frame;
		if (n == APPEAR_HALF_FRAMES) {
			const Script &script = SCRIPTS[data.number];
			if (data.number == 3) {
				sprite_bank = SpriteBank::MARISA;
				draw.truncate(0);
				draw.sprite(script.boss_x, script.boss_y, script.boss_sprite);
				draw.sprite((script.boss_x + 48), script.boss_y, (script.boss_sprite + 1));
				sounds.play(SOUND_SLASH);
			} else {
				draw.truncate(d.scene_commands);
				draw.sprite(script.boss_x, script.boss_y, script.boss_sprite);
			}
			d.scene_commands = draw.count();
			music = Music::BOSS;
		}
		const int white = ((n <= APPEAR_HALF_FRAMES) ? n : ((2 * APPEAR_HALF_FRAMES) - n));
		palette.tone = (Palette::TONE_NORMAL + (white * 6));
		if (n == (2 * APPEAR_HALF_FRAMES)) {
			palette.tone = Palette::TONE_NORMAL;
			d.part = Dialogue::Part::TYPE;
		}
		break;
	}
	case Dialogue::Part::SLIDE_OUT:
		d.box_left -= SLIDE_SPEED;
		if (d.box_left < (PLAYFIELD_LEFT - PLAYFIELD_W)) {
			draw.truncate(d.scene_commands);
			return true;
		}
		break;
	}

	draw.truncate(d.scene_commands);
	if ((d.part == Dialogue::Part::MIMA_APPEARS) && (d.mima_frame < 150)) {
		const int radius = (151 - d.mima_frame);
		draw.light(
			EFFECT_GLOW, 224, 144, (radius * 2.2f), (radius * 2.2f),
			rgba(0x9070FF, 190)
		);
		draw.light(
			EFFECT_RING, 224, 144, float((radius % 50) * 8), float((radius % 50) * 8),
			rgba(0xB898FF, 200)
		);
		draw.light(
			EFFECT_RING, 224, 144, float((radius % 30) * 14), float((radius % 30) * 14),
			rgba(0xFFFFFF, 210)
		);
	}
	// She may have been blinking in the last frame.
	draw.sprite(player.left, player.top, SPRITE_PLAYER);
	constexpr uint32_t EDGE = 0xD682EC;
	const int left = ((d.box_left < PLAYFIELD_LEFT)
		? PLAYFIELD_LEFT
		: d.box_left
	);
	const int right = (d.box_left + PLAYFIELD_W);
	const int w = (((right > PLAYFIELD_RIGHT) ? PLAYFIELD_RIGHT : right) - left);
	if (w > 0) {
		draw.veil(left, (BOX_TOP - 4), w, (BOX_H + 4), rgba(0x260838, 222));
		draw.veil(left, (BOX_TOP - 4), w, 2, rgba(EDGE, 255));
		draw.veil(left, (BOX_TOP - 1), w, 1, rgba(EDGE, 120));
	}
	if (d.text_shown()) {
		draw.veil(
			(PLAYFIELD_LEFT + 6), (BOX_TOP + 6), 52, 52, rgba(EDGE, 255)
		);
		draw.face((PLAYFIELD_LEFT + 8), (BOX_TOP + 8), dialogue_face());
	}
	return false;
}

void World::bonus_start() {
	constexpr int SUM_MAX = 25600;
	constexpr int START_BOMBS = 3;
	constexpr int START_LIVES = 2;
	const auto at_least_0 = [](int value) { return ((value < 0) ? 0 : value); };
	phase = Phase::BONUS;
	phase_frame = 0;
	palette.tone = 62;
	bonus.rows[0] = (int(rank) * 2000);
	bonus.rows[1] = ((performance + 16) * 200);
	bonus.rows[2] = at_least_0(2500 - (stage_bombs * 500));
	bonus.rows[3] = at_least_0(3000 - (stage_misses * 1000));
	bonus.rows[4] = ((4 - START_BOMBS) * 800);
	bonus.rows[5] = ((4 - START_LIVES) * 1000);
	bonus.sum = 0;
	for (const int row : bonus.rows) {
		bonus.sum += (row / 10);
	}
	if (bonus.sum > SUM_MAX) {
		bonus.sum = SUM_MAX;
	}
	bonus.point_items = point_items;
	bonus.total = (bonus.sum * 10 * point_items);
	bonus.released = false;
	score_delta += (bonus.total / 10);
	score_add_bonus();
	sounds = {};
}
