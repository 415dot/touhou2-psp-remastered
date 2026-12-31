#include "world.hpp"

namespace {

constexpr int BOX_H = 64;
constexpr int BOX_TOP = (PLAYFIELD_BOTTOM - BOX_H);
constexpr int SLIDE_SPEED = 16;
constexpr int LINE_LENGTH = 36;
constexpr int CHARACTERS_START = 6;
constexpr int CHARACTERS_END = ((2 * LINE_LENGTH) + 8);

// Faces of the first stage, as the order in which the converter stores them.
enum Face : uint8_t {
	NEUTRAL, HUSHED, ANGRY, JOY, FROWN, FALL, CRY, SWEAT, GENJII, RIKA
};
constexpr int BOXES_BEFORE_BOSS = 16;
constexpr Face FACES[] = {
	NEUTRAL, GENJII, CRY, GENJII, JOY, GENJII, NEUTRAL, GENJII,
	RIKA, RIKA, FALL, FROWN, RIKA, RIKA, ANGRY, RIKA,

	RIKA, RIKA, SWEAT, GENJII, HUSHED, RIKA, JOY, GENJII,
};
constexpr int BOXES = (sizeof(FACES) / sizeof(FACES[0]));

}

int World::dialogue_face() const {
	return FACES[dialogue.box];
}

const char *World::dialogue_speaker() const {
	switch (dialogue_face()) {
	case GENJII: return "Genjii";
	case RIKA: return "Rika";
	default: return "Reimu";
	}
}

void World::dialogue_start(bool after_boss) {
	phase = Phase::DIALOGUE;
	palette.tone = Palette::TONE_NORMAL;
	shake = 0;
	slowdown = 1;
	score_add_bonus();
	dialogue.part = Dialogue::Part::SLIDE_IN;
	dialogue.after_boss = after_boss;
	dialogue.box_left = (PLAYFIELD_RIGHT - SLIDE_SPEED);
	dialogue.box = (after_boss ? BOXES_BEFORE_BOSS : 0);
	dialogue.sequence_end = (after_boss ? BOXES : BOXES_BEFORE_BOSS);
	dialogue.characters = CHARACTERS_START;
	dialogue.loops = 0;
	dialogue.text_length[0] = dialogue.text_length[1] = 0;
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
			if (d.box < d.sequence_end) {
				d.part = Dialogue::Part::TYPE;
			} else {
				d.box--;
				d.part = Dialogue::Part::SLIDE_OUT;
			}
		}
		break;
	case Dialogue::Part::SLIDE_OUT:
		d.box_left -= SLIDE_SPEED;
		if (d.box_left < (PLAYFIELD_LEFT - PLAYFIELD_W)) {
			draw.truncate(d.scene_commands);
			return true;
		}
		break;
	}

	draw.truncate(d.scene_commands);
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
	if (
		(d.part != Dialogue::Part::SLIDE_IN) && (d.part != Dialogue::Part::SLIDE_OUT)
	) {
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
