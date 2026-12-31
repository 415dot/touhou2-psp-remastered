#include "hud.hpp"

#include <cstdio>
#include <cstring>

#include <pspgu.h>

#include "layout.hpp"
#include "paint.hpp"

using paint::Align;
using paint::Icon;

namespace {

constexpr int VIEW_W = int(layout::VIEW_W);
constexpr int VIEW_CENTER = (VIEW_W / 2);
constexpr int LEFT = layout::HUD_LEFT;
// Of the empty space above the logo in its texture.
constexpr int LOGO_EDGE = 5;
constexpr uint32_t LABEL_COLOR = 0xFF80DCFF;
constexpr int VALUE_RIGHT = (LEFT + 184);
constexpr paint::Hint NEXT[] = { { paint::Button::CIRCLE, "Next" } };

// The score's last digit counts continues, like in the original.
long shown_score(int32_t score, int continues) {
	return ((long(score) * 10) + ((continues > 9) ? 9 : continues));
}

void icons(int y, int count, int max, Icon full, Icon empty) {
	for (int i = 0; i < max; i++) {
		paint::icon(
			((i < count) ? full : empty), (VALUE_RIGHT - 16 - ((max - 1 - i) * 18)),
			(y - 2)
		);
	}
}

void menu(int y, const char *const *items, int count, int selection) {
	for (int i = 0; i < count; i++) {
		paint::outlined(
			FONT_MEDIUM, VIEW_CENTER, (y + (i * 24)),
			((i == selection) ? paint::WHITE : paint::FADED), items[i],
			Align::CENTER
		);
	}
}

void veil() {
	paint::rect(0, 0, LEFT, layout::SCREEN_H, paint::VEIL);
}

void draw_bonus(const Bonus &bonus) {
	static constexpr const char *LABELS[Bonus::ROWS] = {
		"Difficulty", "Performance", "Bombs saved", "Lives saved", "First bombs",
		"First lives"
	};
	static constexpr const char *EXTRA_LABELS[4] = {
		"Extra clear", "Lives saved", "Bombs saved", "Time bonus"
	};
	constexpr int X = 34;
	constexpr int RIGHT = (VIEW_W - X);
	constexpr int ROW = 20;
	veil();
	paint::outlined(
		FONT_LARGE, VIEW_CENTER, 24, paint::YELLOW,
		(bonus.is_extra ? "Extra Clear" : "Stage Clear"), Align::CENTER
	);
	int y = (bonus.is_extra ? 78 : 66);
	for (int i = 0; i < bonus.row_count; i++) {
		paint::outlined(
			FONT_SMALL, X, (y + 2), paint::DIM,
			(bonus.is_extra ? EXTRA_LABELS[i] : LABELS[i])
		);
		paint::number(FONT_MEDIUM, RIGHT, y, paint::WHITE, bonus.rows[i]);
		y += ROW;
	}
	paint::outlined(FONT_SMALL, X, (y + 2), paint::DIM, "Point items");
	paint::number(FONT_MEDIUM, RIGHT, y, paint::WHITE, bonus.point_items);
	paint::outlined(
		FONT_SMALL, (RIGHT - 44), (y + 2), paint::DIM, "times", Align::RIGHT
	);
	y += (ROW + 10);
	paint::outlined(FONT_MEDIUM, X, y, paint::YELLOW, "Bonus");
	paint::number(FONT_MEDIUM, RIGHT, y, paint::YELLOW, bonus.total);
	paint::hints(VIEW_CENTER, 246, NEXT, 1, Align::CENTER);
}

}

const char *hud::rank_name(Rank rank) {
	static constexpr const char *NAMES[] = {
		"Easy", "Normal", "Hard", "Lunatic", "Extra"
	};
	return NAMES[int(rank)];
}

uint32_t hud::rank_color(Rank rank) {
	static constexpr uint32_t COLORS[] = {
		0xFF90E8A0, 0xFFF0D890, 0xFF80A8FF, 0xFFE890F0, 0xFFFF8880
	};
	return COLORS[int(rank)];
}

void hud::draw_panel(const World &world) {
	// The same distance between all lines, the difficulty and the logo.
	constexpr int TOP = 21;
	constexpr int ROW = 30;
	static constexpr const char *LABELS[] = {
		"Hi-Score", "Score", "Lives", "Bombs", "Power"
	};
	const Player &player = world.player;
	paint::panel(LEFT);
	for (int i = 0; i < 5; i++) {
		paint::outlined(
			FONT_MEDIUM, (LEFT + 14), (TOP + (i * ROW)), LABEL_COLOR, LABELS[i]
		);
	}
	paint::number(
		FONT_MEDIUM, VALUE_RIGHT, TOP, paint::DIM, shown_score(world.hiscore, 0)
	);
	paint::number(
		FONT_MEDIUM, VALUE_RIGHT, (TOP + ROW), paint::WHITE,
		shown_score(world.score, world.continues_used)
	);
	icons(
		(TOP + (2 * ROW)), player.lives, Player::LIVES_MAX, Icon::LIFE,
		Icon::LIFE_GONE
	);
	icons(
		(TOP + (3 * ROW)), player.bombs, Player::BOMBS_MAX, Icon::BOMB,
		Icon::BOMB_GONE
	);
	const bool full = (player.power >= Player::POWER_MAX);
	char power[16];
	std::snprintf(power, sizeof(power), "%d / %d", player.power, Player::POWER_MAX);
	paint::outlined(
		FONT_MEDIUM, VALUE_RIGHT, (TOP + (4 * ROW)),
		(full ? paint::YELLOW : 0xFFC8B4FF), (full ? "Max" : power), Align::RIGHT
	);
	paint::outlined(
		FONT_MEDIUM, ((LEFT + layout::SCREEN_W) / 2), (TOP + (5 * ROW)),
		rank_color(world.rank), rank_name(world.rank), Align::CENTER
	);
	paint::panel_logo((LEFT + 1), (TOP + (6 * ROW) - LOGO_EDGE));
}

void hud::draw_messages(const World &world) {
	const StageText &text = *world.data.text;
	// Cuts off what doesn't fit next to the playfield.
	sceGuScissor(0, 0, LEFT, layout::SCREEN_H);
	if (world.phase == Phase::PLAYING) {
		if (world.stage_title_shown) {
			// Appears and disappears softly.
			const int n = world.stage_frame;
			const int alpha = ((n < 20) ? (n * 12) : ((n > 140) ? ((160 - n) * 12) : 240));
			if (alpha > 0) {
				const uint32_t a = (uint32_t(alpha) << 24);
				char stage[24];
				if (world.data.number == 5) {
					std::snprintf(stage, sizeof(stage), "Extra Stage");
				} else {
					std::snprintf(stage, sizeof(stage), "Stage %d", (world.data.number + 1));
				}
				paint::outlined(
					FONT_LARGE, VIEW_CENTER, 104, ((paint::YELLOW & 0xFFFFFF) | a),
					stage, Align::CENTER
				);
				paint::outlined(
					FONT_MEDIUM, VIEW_CENTER, 140, ((paint::WHITE & 0xFFFFFF) | a),
					text.title, Align::CENTER
				);
			}
		}
		if (world.music_title_frames) {
			const char *title = text.music_titles[world.music == Music::BOSS];
			// Every title ends at the right edge, after sliding in.
			constexpr int NOTE_W = 20;
			const int n = world.music_title_frames;
			const int x = (
				(VIEW_W - 8 - paint::width(FONT_SMALL, title) - NOTE_W)
				+ ((n < 16) ? ((16 - n) * (16 - n)) : 0)
			);
			paint::music_note(x, 251);
			paint::outlined(FONT_SMALL, (x + NOTE_W), 256, paint::WHITE, title);
		}
	} else if (world.phase == Phase::DIALOGUE) {
		if (world.dialogue.text_shown()) {
			const char *speaker = world.dialogue_speaker();
			paint::text(FONT_SMALL, 50, 226, paint::YELLOW, speaker);
			for (int line = 0; line < 2; line++) {
				char words[sizeof(text.title)];
				world.dialogue_line(line, words, sizeof(words));
				if (words[0] == StageText::INTRODUCTION) {
					// "Old Turtle of Wisdom", next to the name.
					paint::text(
						FONT_SMALL, (50 + paint::width(FONT_SMALL, speaker) + 10), 226,
						paint::DIM, (words + 1)
					);
					continue;
				}
				paint::text(
					FONT_SMALL, 50, (241 + (line * 14)), paint::WHITE, words,
					Align::LEFT, world.dialogue.text_length[line]
				);
			}
		}
	} else if (world.phase == Phase::BONUS) {
		draw_bonus(world.bonus);
	}
	sceGuScissor(0, 0, layout::SCREEN_W, layout::SCREEN_H);
}

void hud::draw_pause(int selection) {
	static constexpr const char *ITEMS[PAUSE_ITEMS] = {
		"Resume", "Start again", "Quit to title"
	};
	veil();
	paint::outlined(FONT_LARGE, VIEW_CENTER, 62, paint::YELLOW, "Pause", Align::CENTER);
	menu(108, ITEMS, PAUSE_ITEMS, selection);
	static constexpr paint::Hint MENU[] = {
		{ paint::Button::CIRCLE, "Choose" }, { paint::Button::CROSS, "Resume" }
	};
	static constexpr paint::Hint PLAY[] = {
		{ paint::Button::CIRCLE, "Shoot" }, { paint::Button::CROSS, "Bomb" },
		{ paint::Button::L, nullptr }, { paint::Button::R, "Slow" }
	};
	paint::hints(VIEW_CENTER, 200, MENU, 2, Align::CENTER);
	paint::hints(VIEW_CENTER, 226, PLAY, 4, Align::CENTER);
}

void hud::draw_game_over(const World &world, bool asking, int selection) {
	static constexpr const char *ITEMS[2] = { "Yes", "No" };
	veil();
	if (!asking) {
		paint::outlined(
			FONT_LARGE, VIEW_CENTER, 122, paint::YELLOW, "Game Over", Align::CENTER
		);
		return;
	}
	paint::outlined(
		FONT_LARGE, VIEW_CENTER, 62, paint::YELLOW, "Continue?", Align::CENTER
	);
	menu(108, ITEMS, 2, selection);
	static constexpr paint::Hint MENU[] = { { paint::Button::CIRCLE, "Choose" } };
	paint::hints(VIEW_CENTER, 200, MENU, 1, Align::CENTER);
	char credits[24];
	std::snprintf(credits, sizeof(credits), "%d left", (3 - world.continues_used));
	paint::outlined(FONT_SMALL, VIEW_CENTER, 166, paint::DIM, credits, Align::CENTER);
}

void hud::draw_ending_pause(int selection) {
	static constexpr const char *ITEMS[2] = { "Resume", "Skip to title" };
	constexpr int CENTER = (layout::SCREEN_W / 2);
	paint::rect(0, 0, layout::SCREEN_W, layout::SCREEN_H, paint::VEIL);
	paint::outlined(FONT_LARGE, CENTER, 62, paint::YELLOW, "Pause", Align::CENTER);
	for (int i = 0; i < 2; i++) {
		paint::outlined(
			FONT_MEDIUM, CENTER, (112 + (i * 26)),
			((i == selection) ? paint::WHITE : paint::FADED), ITEMS[i], Align::CENTER
		);
	}
	static constexpr paint::Hint MENU[] = {
		{ paint::Button::CIRCLE, "Choose" }, { paint::Button::CROSS, "Resume" }
	};
	paint::hints(CENTER, 200, MENU, 2, Align::CENTER);
}

void hud::draw_speed(float fps, float work_ms) {
	char line[32];
	std::snprintf(
		line, sizeof(line), "%.1f fps  %.1f ms", double(fps), double(work_ms)
	);
	paint::text(FONT_SMALL, (layout::SCREEN_W - 8), 259, paint::DIM, line, Align::RIGHT);
}
