#include "hud.hpp"

#include <cstdio>
#include <cstring>
#include <initializer_list>

#include <pspgu.h>

#include "layout.hpp"
#include "paint.hpp"

using paint::Align;
using paint::Icon;

namespace {

constexpr int VIEW_W = int(layout::VIEW_W);
constexpr int VIEW_CENTER = (VIEW_W / 2);
constexpr int LEFT = layout::HUD_LEFT;
constexpr paint::Hint NEXT[] = { { paint::Button::CIRCLE, "Next" } };

// The score's last digit counts continues, like in the original.
long shown_score(int32_t score, int continues) {
	return ((long(score) * 10) + ((continues > 9) ? 9 : continues));
}

void icons(int y, const char *label, int count, int max, Icon full, Icon empty) {
	paint::text(FONT_MEDIUM, (LEFT + 18), (y + 3), paint::YELLOW, label);
	for (int i = 0; i < max; i++) {
		paint::icon(((i < count) ? full : empty), (LEFT + 84 + (i * 20)), y);
	}
}

void boss_bar(const World &world) {
	constexpr int X = 14;
	constexpr int Y = 9;
	constexpr int W = (VIEW_W - (2 * X));
	constexpr int H = 5;
	const Boss &boss = world.boss;
	if (
		!(world.boss_active || world.midboss_active) || (boss.circle_frame == 0) ||
		boss.defeated
	) {
		return;
	}
	// Fills up while the circle appears.
	const float grown = ((boss.circle_frame < 40) ? (boss.circle_frame / 40.0f) : 1);
	const int filled = int(W * world.boss_health() * grown);
	paint::rect((X - 2), (Y - 2), (W + 4), (H + 4), 0xC0000000);
	paint::rect((X - 1), (Y - 1), (W + 2), (H + 2), paint::EDGE);
	paint::rect(X, Y, W, H, paint::FIELD);
	paint::gradient(X, Y, filled, H, 0xFFFFB0FF, 0xFFC828B8);
	if (world.boss_active) {
		// Where Rika changes her attack.
		for (const int left : { 860, 1560 }) {
			paint::rect((X + ((W * left) / 2260)), (Y - 1), 1, (H + 2), paint::YELLOW);
		}
	}
}

void menu(int y, const char *const *items, int count, int selection) {
	for (int i = 0; i < count; i++) {
		const bool selected = (i == selection);
		const int top = (y + (i * 24));
		if (selected) {
			paint::rect((VIEW_CENTER - 76), (top - 5), 152, 22, paint::CHOSEN);
			paint::icon(Icon::POINTER, (VIEW_CENTER - 72), (top - 2));
		}
		paint::outlined(
			FONT_MEDIUM, VIEW_CENTER, top, (selected ? paint::YELLOW : paint::DIM),
			items[i], Align::CENTER
		);
	}
}

void draw_bonus(const Bonus &bonus) {
	static constexpr const char *LABELS[Bonus::ROWS] = {
		"Difficulty", "Performance", "Bombs saved", "Lives saved", "First bombs",
		"First lives"
	};
	constexpr int X = 26;
	constexpr int RIGHT = (VIEW_W - X);
	constexpr int ROW = 19;
	paint::frame(12, 20, (VIEW_W - 24), 232);
	paint::text(FONT_LARGE, VIEW_CENTER, 34, paint::YELLOW, "Stage Clear", Align::CENTER);
	int y = 74;
	for (int i = 0; i < Bonus::ROWS; i++) {
		paint::text(FONT_SMALL, X, (y + 2), paint::WHITE, LABELS[i]);
		paint::number(FONT_MEDIUM, RIGHT, y, paint::WHITE, bonus.rows[i]);
		y += ROW;
	}
	paint::text(FONT_SMALL, X, (y + 2), paint::WHITE, "Point items");
	paint::number(FONT_MEDIUM, RIGHT, y, paint::WHITE, bonus.point_items);
	paint::text(
		FONT_SMALL, (RIGHT - 44), (y + 2), paint::DIM, "times", Align::RIGHT
	);
	y += ROW;
	paint::rect(X, (y - 2), (RIGHT - X), 1, paint::EDGE);
	paint::text(FONT_MEDIUM, X, (y + 6), paint::YELLOW, "Bonus");
	paint::number(FONT_MEDIUM, RIGHT, (y + 6), paint::YELLOW, bonus.total);
	paint::hints(VIEW_CENTER, 235, NEXT, 1, Align::CENTER);
}

}

const char *hud::rank_name(Rank rank) {
	static constexpr const char *NAMES[] = { "Easy", "Normal", "Hard", "Lunatic" };
	return NAMES[int(rank)];
}

uint32_t hud::rank_color(Rank rank) {
	static constexpr uint32_t COLORS[] = {
		0xFF90E8A0, 0xFFF0D890, 0xFF80A8FF, 0xFFE890F0
	};
	return COLORS[int(rank)];
}

void hud::draw_panel(const World &world) {
	constexpr int NUMBER_RIGHT = (LEFT + 178);
	const Player &player = world.player;
	paint::panel(LEFT);

	paint::text(FONT_SMALL, (LEFT + 27), 47, paint::YELLOW, "HI-SCORE");
	paint::number(
		FONT_MEDIUM, NUMBER_RIGHT, 59, paint::WHITE, shown_score(world.hiscore, 0), 8
	);
	paint::text(FONT_SMALL, (LEFT + 27), 89, paint::YELLOW, "SCORE");
	paint::number(
		FONT_MEDIUM, NUMBER_RIGHT, 101, paint::WHITE,
		shown_score(world.score, world.continues_used), 8
	);

	icons(
		128, "Lives", player.lives, Player::LIVES_MAX, Icon::LIFE, Icon::LIFE_GONE
	);
	icons(
		151, "Bombs", player.bombs, Player::BOMBS_MAX, Icon::BOMB, Icon::BOMB_GONE
	);

	constexpr int BAR_X = (LEFT + 84);
	constexpr int BAR_W = 96;
	const bool full = (player.power >= Player::POWER_MAX);
	paint::text(FONT_MEDIUM, (LEFT + 18), 177, paint::YELLOW, "Power");
	paint::rect((BAR_X - 1), 176, (BAR_W + 2), 13, paint::EDGE);
	paint::rect(BAR_X, 177, BAR_W, 11, paint::FIELD);
	paint::gradient(
		BAR_X, 177, ((BAR_W * player.power) / Player::POWER_MAX), 11,
		(full ? 0xFFB0F4FF : 0xFFFFB0FF), (full ? 0xFF20A8F0 : 0xFFC828B8)
	);
	char power[8];
	std::snprintf(power, sizeof(power), "%d", player.power);
	paint::outlined(
		FONT_SMALL, (BAR_X + (BAR_W / 2)), 178, paint::WHITE,
		(full ? "MAX" : power), Align::CENTER
	);

	paint::outlined(
		FONT_LARGE, ((LEFT + layout::SCREEN_W) / 2), 13, rank_color(world.rank),
		rank_name(world.rank), Align::CENTER
	);
}

void hud::draw_messages(const World &world) {
	const StageText &text = *world.data.text;
	// Cuts off what doesn't fit next to the playfield.
	sceGuScissor(0, 0, LEFT, layout::SCREEN_H);
	if (world.phase == Phase::PLAYING) {
		boss_bar(world);
		if (world.stage_title_shown) {
			// Appears and disappears softly.
			const int n = world.stage_frame;
			const int alpha = ((n < 20) ? (n * 12) : ((n > 140) ? ((160 - n) * 12) : 240));
			if (alpha > 0) {
				const uint32_t a = (uint32_t(alpha) << 24);
				paint::gradient(0, 104, VIEW_W, 30, 0x00481030, ((a / 4 * 3) & 0xFF000000) | 0x481030);
				paint::gradient(0, 134, VIEW_W, 30, ((a / 4 * 3) & 0xFF000000) | 0x481030, 0x00481030);
				paint::text(
					FONT_LARGE, VIEW_CENTER, 112, ((paint::YELLOW & 0xFFFFFF) | a),
					"Stage 1", Align::CENTER
				);
				paint::text(
					FONT_SMALL, VIEW_CENTER, 144, ((paint::WHITE & 0xFFFFFF) | a),
					text.title, Align::CENTER
				);
			}
		}
		if (world.music_title_frames) {
			const char *title = text.music_titles[world.music == Music::BOSS];
			// Where the original shows it, after sliding in.
			const int n = world.music_title_frames;
			const int x = (116 + ((n < 16) ? ((16 - n) * (16 - n)) : 0));
			paint::music_note(x, 251);
			paint::outlined(FONT_SMALL, (x + 20), 256, paint::WHITE, title);
		}
	} else if (world.phase == Phase::DIALOGUE) {
		if (
			(world.dialogue.part != Dialogue::Part::SLIDE_IN) &&
			(world.dialogue.part != Dialogue::Part::SLIDE_OUT)
		) {
			paint::text(
				FONT_SMALL, 52, 226, paint::YELLOW, world.dialogue_speaker()
			);
			for (int line = 0; line < 2; line++) {
				paint::text(
					FONT_SMALL, 52, (241 + (line * 14)), paint::WHITE,
					text.dialogue[world.dialogue.box][line], Align::LEFT,
					world.dialogue.text_length[line]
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
	paint::rect(0, 0, LEFT, layout::SCREEN_H, 0x90180810);
	paint::frame((VIEW_CENTER - 92), 48, 184, 164);
	paint::text(FONT_LARGE, VIEW_CENTER, 62, paint::YELLOW, "Pause", Align::CENTER);
	menu(106, ITEMS, PAUSE_ITEMS, selection);
	static constexpr paint::Hint MENU[] = {
		{ paint::Button::CIRCLE, "Choose" }, { paint::Button::CROSS, "Resume" }
	};
	static constexpr paint::Hint PLAY[] = {
		{ paint::Button::CIRCLE, "Shoot" }, { paint::Button::CROSS, "Bomb" },
		{ paint::Button::L, nullptr }, { paint::Button::R, "Slow" }
	};
	paint::hints(VIEW_CENTER, 191, MENU, 2, Align::CENTER);
	paint::hints(VIEW_CENTER, 228, PLAY, 4, Align::CENTER);
}

void hud::draw_game_over(const World &world, bool asking, int selection) {
	static constexpr const char *ITEMS[2] = { "Yes", "No" };
	paint::rect(0, 0, LEFT, layout::SCREEN_H, 0x90180810);
	if (!asking) {
		paint::outlined(
			FONT_LARGE, VIEW_CENTER, 122, paint::YELLOW, "Game Over", Align::CENTER
		);
		return;
	}
	paint::frame((VIEW_CENTER - 92), 48, 184, 164);
	paint::text(FONT_LARGE, VIEW_CENTER, 62, paint::YELLOW, "Continue?", Align::CENTER);
	menu(106, ITEMS, 2, selection);
	static constexpr paint::Hint MENU[] = { { paint::Button::CIRCLE, "Choose" } };
	paint::hints(VIEW_CENTER, 191, MENU, 1, Align::CENTER);
	char credits[24];
	std::snprintf(credits, sizeof(credits), "%d left", (3 - world.continues_used));
	paint::text(FONT_SMALL, VIEW_CENTER, 160, paint::DIM, credits, Align::CENTER);
}

void hud::draw_end(const World &world, bool best) {
	paint::frame(20, 70, (VIEW_W - 40), 132);
	paint::text(FONT_LARGE, VIEW_CENTER, 86, paint::YELLOW, "To be continued", Align::CENTER);
	paint::text(
		FONT_SMALL, VIEW_CENTER, 124, paint::WHITE, "Later stages are not ported yet.",
		Align::CENTER
	);
	char line[40];
	std::snprintf(
		line, sizeof(line), "%s%ld", (best ? "New best score: " : "Score: "),
		shown_score(world.score, world.continues_used)
	);
	paint::text(
		FONT_SMALL, VIEW_CENTER, 146, (best ? paint::YELLOW : paint::WHITE), line,
		Align::CENTER
	);
	paint::hints(VIEW_CENTER, 180, NEXT, 1, Align::CENTER);
}

void hud::draw_speed(float fps, float work_ms) {
	char line[32];
	std::snprintf(
		line, sizeof(line), "%.1f fps  %.1f ms", double(fps), double(work_ms)
	);
	paint::text(FONT_SMALL, (layout::SCREEN_W - 8), 259, paint::DIM, line, Align::RIGHT);
}
