#include "hud.hpp"

#include <cstring>

#include <pspgu.h>
#include <pspkernel.h>

#include "gu_text.hpp"
#include "layout.hpp"

namespace {

constexpr unsigned int WHITE = 0xFFFFFFFF;
constexpr unsigned int YELLOW = 0xFF00FFFF;
constexpr unsigned int GREEN = 0xFF00FF00;
constexpr unsigned int CYAN = 0xFFFFFF00;
constexpr unsigned int MAGENTA = 0xFFFF00FF;
constexpr unsigned int BLUE = 0xFFFF0000;
constexpr unsigned int RED = 0xFF0000FF;
constexpr unsigned int BLACK = 0xFF000000;

constexpr int GLYPH = 16;
constexpr int LETTER = 6; // width of small letters
constexpr int VIEW_CENTER = (int(layout::VIEW_W) / 2);
constexpr int SIDE_CENTER = ((layout::HUD_LEFT + layout::SCREEN_W) / 2);
constexpr int MESSAGE_LINE = 12;

// Characters in the game's font.
enum Glyph : uint8_t {
	G_LIFE = 0x02,
	G_BOMB = 0x03,
	G_BAR = 0x30,
	G_BAR_MAX = 0x40,
	G_DIGIT = 0xA0,
	G_LETTER = 0xAA,
	G_SCORE = 0xC4,
	G_POWER = 0xC7,
	G_PLAYER = 0xC9,
	G_SPACE = 0xCB,
	G_BOMBS = 0xCC,
	G_HI = 0xCE,
	G_NOTES = 0xD8,
	G_QUESTION = 0xDD,
};

struct GlyphVertex {
	short u, v;
	unsigned int color;
	short x, y, z;
	short padding;
};

const data_file::Sheet *font = nullptr;
unsigned int __attribute__((aligned(64))) font_palette[16];

void glyphs(int x, int y, const uint8_t *codes, int count, unsigned int color) {
	auto *v = static_cast<GlyphVertex *>(
		sceGuGetMemory(count * 2 * sizeof(GlyphVertex))
	);
	for (int i = 0; i < count; i++) {
		const short u = ((codes[i] % 16) * GLYPH);
		const short t = ((codes[i] / 16) * GLYPH);
		const short left = (x + (i * GLYPH));
		v[(i * 2) + 0] = { u, t, color, left, short(y), 0, 0 };
		v[(i * 2) + 1] = {
			short(u + GLYPH), short(t + GLYPH), color, short(left + GLYPH),
			short(y + GLYPH), 0, 0
		};
	}
	sceGuEnable(GU_TEXTURE_2D);
	sceGuEnable(GU_ALPHA_TEST);
	sceGuAlphaFunc(GU_GREATER, 0, 0xFF);
	sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
	sceGuClutLoad(2, font_palette);
	sceGuTexMode(GU_PSM_T4, 0, 0, GU_TRUE);
	sceGuTexImage(0, 256, 256, data_file::SHEET_W, font->pixels());
	sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
	sceGuTexFilter(GU_NEAREST, GU_NEAREST);
	sceGuDrawArray(
		GU_SPRITES,
		(GU_TEXTURE_16BIT | GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D),
		(count * 2), nullptr, v
	);
	sceGuDisable(GU_ALPHA_TEST);
	sceGuDisable(GU_TEXTURE_2D);
}

// Consecutive characters that form a picture together.
void glyph_run(int x, int y, uint8_t first, int count, unsigned int color) {
	uint8_t codes[16];
	for (int i = 0; i < count; i++) {
		codes[i] = (first + i);
	}
	glyphs(x, y, codes, count, color);
}

// Capital letters, digits and question marks.
void big_text(int center, int y, const char *text, unsigned int color) {
	uint8_t codes[24];
	int count = 0;
	for (; *text && (count < int(sizeof(codes))); text++) {
		const char c = *text;
		uint8_t code = G_SPACE;
		if ((c >= '0') && (c <= '9')) {
			code = (G_DIGIT + (c - '0'));
		} else if ((c >= 'A') && (c <= 'Z')) {
			code = (G_LETTER + (c - 'A'));
			// These two are swapped in the game's font.
			code += ((c == 'M') - (c == 'N'));
		} else if (c == '?') {
			code = G_QUESTION;
		}
		codes[count++] = code;
	}
	glyphs((center - ((count * GLYPH) / 2)), y, codes, count, color);
}

void big_number(int x, int y, long value, int digits, unsigned int color) {
	uint8_t codes[10];
	for (int i = (digits - 1); i >= 0; i--) {
		codes[i] = (G_DIGIT + (value % 10));
		value /= 10;
	}
	glyphs(x, y, codes, digits, color);
}

// With a black outline, for the bright playfield.
void small_text(int x, int y, unsigned int color, const char *text, int length) {
	for (int i = 0; i < 4; i++) {
		static constexpr int8_t OFFSETS[4][2] = {
			{ -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 }
		};
		gu_text::print_at(
			(x + OFFSETS[i][0]), (y + OFFSETS[i][1]), LETTER, BLACK, text, length
		);
	}
	gu_text::print_at(x, y, LETTER, color, text, length);
}

void small_text_centered(
	int center, int y, unsigned int color, const char *text
) {
	const int length = std::strlen(text);
	small_text((center - ((length * LETTER) / 2)), y, color, text, length);
}

void menu(int y, const char *const (&items)[2], int selection) {
	for (int i = 0; i < 2; i++) {
		big_text(
			VIEW_CENTER, (y + (i * 24)), items[i],
			((i == selection) ? YELLOW : 0xFF909090)
		);
	}
}

void draw_bonus(const Bonus &bonus) {
	static constexpr const char *LABELS[Bonus::ROWS] = {
		"Difficulty", "Performance", "Bombs saved", "Lives saved", "First bombs",
		"First lives"
	};
	constexpr int LEFT = 24;
	constexpr int VALUE_LEFT = 160;
	constexpr int TOP = 64;
	constexpr int ROW = 20;
	big_text(VIEW_CENTER, 28, "STAGE CLEAR", WHITE);
	for (int i = 0; i < Bonus::ROWS; i++) {
		const int y = (TOP + (i * ROW));
		small_text(LEFT, (y + 4), WHITE, LABELS[i], std::strlen(LABELS[i]));
		big_number(VALUE_LEFT, y, bonus.rows[i], 5, WHITE);
	}
	const int y = (TOP + (Bonus::ROWS * ROW) + 8);
	small_text(LEFT, (y + 4), WHITE, "x Point items", 13);
	big_number(VALUE_LEFT, y, bonus.point_items, 5, WHITE);
	small_text(LEFT, (y + ROW + 4), YELLOW, "Bonus", 5);
	big_number((VALUE_LEFT - GLYPH), (y + ROW), bonus.total, 6, YELLOW);
}

}

bool hud::init() {
	font = data_file::sheet("font");
	for (int i = 1; i < 16; i++) {
		font_palette[i] = WHITE;
	}
	sceKernelDcacheWritebackRange(font_palette, sizeof(font_palette));
	return (font && (font->count == 256));
}

const char *hud::rank_name(Rank rank) {
	static constexpr const char *NAMES[] = { "EASY", "NORMAL", "HARD", "LUNATIC" };
	return NAMES[int(rank)];
}

void hud::draw_sidebar(const World &world) {
	constexpr int DIGITS = 7;
	constexpr int SCORE_LEFT = (SIDE_CENTER - (((DIGITS + 1) * GLYPH) / 2));
	constexpr int LABEL_LEFT = (layout::HUD_LEFT + 18);
	constexpr int VALUE_LEFT = (LABEL_LEFT + 60);
	constexpr int POWER_GLYPHS = 5;
	static constexpr unsigned int POWER_COLORS[Player::SHOT_LEVEL_MAX] = {
		RED, RED, RED, MAGENTA, MAGENTA, BLUE, GREEN, CYAN, YELLOW
	};
	const Player &player = world.player;
	const uint8_t continues = (
		G_DIGIT + ((world.continues_used < 9) ? world.continues_used : 9)
	);

	glyph_run((SIDE_CENTER - 32), 8, G_HI, 1, YELLOW);
	glyph_run((SIDE_CENTER - 16), 8, G_SCORE, 3, YELLOW);
	big_number(SCORE_LEFT, 26, world.hiscore, DIGITS, WHITE);
	glyph_run((SCORE_LEFT + (DIGITS * GLYPH)), 26, G_DIGIT, 1, WHITE);
	glyph_run((SIDE_CENTER - 24), 50, G_SCORE, 3, YELLOW);
	big_number(SCORE_LEFT, 68, world.score, DIGITS, WHITE);
	glyph_run((SCORE_LEFT + (DIGITS * GLYPH)), 68, continues, 1, WHITE);

	glyph_run(LABEL_LEFT, 104, G_PLAYER, 2, YELLOW);
	glyph_run(LABEL_LEFT, 128, G_BOMBS, 2, YELLOW);
	glyph_run(LABEL_LEFT, 152, G_POWER, 2, YELLOW);
	uint8_t codes[POWER_GLYPHS];
	std::memset(codes, G_LIFE, sizeof(codes));
	if (player.lives > 0) {
		glyphs(VALUE_LEFT, 104, codes, player.lives, WHITE);
	}
	std::memset(codes, G_BOMB, sizeof(codes));
	if (player.bombs > 0) {
		glyphs(VALUE_LEFT, 128, codes, player.bombs, WHITE);
	}
	if (player.shot_level == Player::SHOT_LEVEL_MAX) {
		glyph_run(VALUE_LEFT, 152, G_BAR_MAX, POWER_GLYPHS, WHITE);
	} else {
		int count = 0;
		for (int rest = player.power; rest > 0; rest -= GLYPH) {
			codes[count++] = (G_BAR + (((rest > GLYPH) ? GLYPH : rest) - 1));
		}
		glyphs(VALUE_LEFT, 152, codes, count, POWER_COLORS[player.shot_level]);
	}

	static constexpr unsigned int RANK_COLORS[] = { GREEN, CYAN, MAGENTA, RED };
	big_text(
		SIDE_CENTER, 188, rank_name(world.rank), RANK_COLORS[int(world.rank)]
	);
}

void hud::draw_messages(const World &world) {
	const StageText &text = *world.data.text;
	// Cuts off what doesn't fit next to the playfield.
	sceGuScissor(0, 0, layout::HUD_LEFT, layout::SCREEN_H);
	if ((world.phase == Phase::PLAYING) || (world.phase == Phase::ENTERING)) {
		if (world.stage_title_shown && (world.phase == Phase::PLAYING)) {
			big_text(VIEW_CENTER, 124, "STAGE 1", YELLOW);
			small_text_centered(VIEW_CENTER, 146, WHITE, text.title);
		}
		if (world.music_title_frames) {
			const char *title = text.music_titles[world.music == Music::BOSS];
			const int length = std::strlen(title);
			const int x = (layout::HUD_LEFT - 8 - (length * LETTER));
			glyph_run((x - 20), 250, G_NOTES, 1, YELLOW);
			small_text(x, 254, WHITE, title, length);
		}
	} else if (world.phase == Phase::DIALOGUE) {
		constexpr int LEFT = 60;
		constexpr int TOP = 238;
		for (int line = 0; line < 2; line++) {
			const char *line_text = text.dialogue[world.dialogue.box][line];
			int length = std::strlen(line_text);
			if (length > world.dialogue.text_length[line]) {
				length = world.dialogue.text_length[line];
			}
			gu_text::print_at(
				LEFT, (TOP + (line * MESSAGE_LINE)), LETTER, WHITE, line_text, length
			);
		}
	} else if (world.phase == Phase::BONUS) {
		draw_bonus(world.bonus);
	}
	sceGuScissor(0, 0, layout::SCREEN_W, layout::SCREEN_H);
}

void hud::draw_pause(int selection) {
	static constexpr const char *ITEMS[2] = { "RESUME", "QUIT" };
	big_text(VIEW_CENTER, 80, "PAUSE", WHITE);
	menu(120, ITEMS, selection);
}

void hud::draw_game_over(const World &world, bool asking, int selection) {
	static constexpr const char *ITEMS[2] = { "YES", "NO" };
	if (!asking) {
		big_text(VIEW_CENTER, 124, "GAME OVER", WHITE);
		return;
	}
	big_text(VIEW_CENTER, 80, "CONTINUE?", WHITE);
	menu(120, ITEMS, selection);
	char credits[] = "CREDIT 0";
	credits[7] = ('0' + (3 - world.continues_used));
	big_text(VIEW_CENTER, 190, credits, GREEN);
}
