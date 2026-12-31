#include "ending.hpp"

#include <cstdio>
#include <cstring>

#include <pspctrl.h>
#include <pspgu.h>

#include "game/maths.hpp"
#include "hud.hpp"
#include "layout.hpp"
#include "paint.hpp"

using paint::Align;

namespace {

constexpr float SCALE = 0.75f;
constexpr int PIC_W = 240; // 320 * 0.75
constexpr int PIC_H = 150; // 200 * 0.75
constexpr int PIC_CENTER_X = ((layout::SCREEN_W - PIC_W) / 2); // 120
constexpr int PIC_TOP = 42;
constexpr int LINE_Y = 210;

constexpr int STAFF_PIC_X = 24;
constexpr int STAFF_PIC_Y = PIC_TOP;
constexpr int STAFF_TEXT_X = 282;
constexpr int STAFF_TEXT_Y = 114;
constexpr int ENDFT_X = 294;
constexpr int ENDFT_START_Y = 108;
constexpr int ENDFT_END_Y = 224;
constexpr int MEASURE_FRAMES = 93;

constexpr uint32_t TEXT_WHITE = paint::WHITE;
constexpr uint32_t TEXT_YELLOW = paint::YELLOW;
constexpr uint32_t TEXT_GREEN = 0xFF90F0A0;

enum AltPalette {
	PAL_ED03A = 0,
	PAL_ED06B,
	PAL_ED06C,
	PAL_ED07A,
	PAL_ED07B,
	PAL_ED08A,
	PAL_ED08B,
	PAL_ED08C,
};

struct StaffSlide {
	uint8_t pic;      // 1-based ed0N
	uint8_t quarter;
	int8_t pal;       // -1 default
	int8_t speed;
	uint8_t start;
	int8_t credit;    // -1 keeps previous
};

constexpr StaffSlide STAFF_SLIDES[] = {
	{ 6, 0, -1, 4, 0x29, 0 },
	{ 6, 2, PAL_ED06B, -4, 0x29, -1 },
	{ 6, 3, PAL_ED06C, 4, 0x29, -1 },
	{ 7, 0, PAL_ED07A, -4, 0x29, 1 },
	{ 7, 1, PAL_ED07B, 8, uint8_t(-0x17), -1 },
	{ 7, 2, PAL_ED07B, -8, uint8_t(-0x17), -1 },
	{ 7, 3, PAL_ED07B, 8, uint8_t(-0x17), 2 },
	{ 8, 0, -1, -8, uint8_t(-0x17), -1 },
	{ 8, 1, PAL_ED08A, 12, 0x29, -1 },
	{ 8, 2, PAL_ED08B, -12, 0x29, 3 },
	{ 8, 3, PAL_ED08C, 12, 0x29, -1 },
};
constexpr int STAFF_SLIDE_COUNT = int(sizeof(STAFF_SLIDES) / sizeof(STAFF_SLIDES[0]));

constexpr int ROT_RECTS = 5;
constexpr int ROT_SHRINK = 16;
constexpr int ROT_TOTAL = (ROT_SHRINK + ROT_RECTS - 1);

uint32_t text_color(int color) {
	return ((color == 1) ? TEXT_YELLOW : ((color == 2) ? TEXT_GREEN : TEXT_WHITE));
}

long shown_score(int32_t score, int continues) {
	return ((long(score) * 10) + ((continues > 9) ? 9 : continues));
}

uint32_t with_alpha(uint32_t rgb, int alpha) {
	const int a = ((alpha < 0) ? 0 : ((alpha > 255) ? 255 : alpha));
	return ((rgb & 0x00FFFFFF) | (uint32_t(a) << 24));
}

void draw_rotrect(float cx, float cy, float rad, uint8_t angle, uint32_t color) {
	float x[4];
	float y[4];
	for (int i = 0; i < 4; i++) {
		x[i] = (cx + ((rad * cos256(angle)) / 256.0f));
		y[i] = (cy + ((rad * sin256(angle)) / 256.0f));
		angle = uint8_t(angle + ((i & 1) ? 0x51 : 0x2F));
	}
	for (int i = 0; i < 4; i++) {
		paint::line(x[i], y[i], x[(i + 1) & 3], y[(i + 1) & 3], color);
	}
}

void draw_credit(int group) {
	switch (group) {
	case 0:
		paint::outlined(FONT_SMALL, STAFF_TEXT_X, STAFF_TEXT_Y, TEXT_YELLOW, "Program");
		paint::outlined(FONT_SMALL, STAFF_TEXT_X, (STAFF_TEXT_Y + 18), TEXT_WHITE, "ZUN");
		break;
	case 1:
		paint::outlined(FONT_SMALL, STAFF_TEXT_X, STAFF_TEXT_Y, TEXT_YELLOW, "Graphics");
		paint::outlined(FONT_SMALL, STAFF_TEXT_X, (STAFF_TEXT_Y + 18), TEXT_WHITE, "ZUN");
		paint::outlined(
			FONT_SMALL, STAFF_TEXT_X, (STAFF_TEXT_Y + 36), TEXT_WHITE, "Hinata Takatsuki"
		);
		paint::outlined(
			FONT_SMALL, STAFF_TEXT_X, (STAFF_TEXT_Y + 52), paint::DIM, "(All-Clear Picture)"
		);
		break;
	case 2:
		paint::outlined(FONT_SMALL, STAFF_TEXT_X, STAFF_TEXT_Y, TEXT_YELLOW, "Music");
		paint::outlined(FONT_SMALL, STAFF_TEXT_X, (STAFF_TEXT_Y + 18), TEXT_WHITE, "ZUN");
		break;
	case 3:
		paint::outlined(
			FONT_SMALL, STAFF_TEXT_X, (STAFF_TEXT_Y - 12), TEXT_YELLOW, "Test Players"
		);
		paint::outlined(FONT_SMALL, STAFF_TEXT_X, (STAFF_TEXT_Y + 8), TEXT_WHITE, "Kaoru");
		paint::outlined(FONT_SMALL, STAFF_TEXT_X, (STAFF_TEXT_Y + 24), TEXT_WHITE, "C-W");
		paint::outlined(
			FONT_SMALL, STAFF_TEXT_X, (STAFF_TEXT_Y + 40), TEXT_WHITE, "Keiichiro Yamada"
		);
		paint::outlined(
			FONT_SMALL, STAFF_TEXT_X, (STAFF_TEXT_Y + 56), paint::DIM, "And many others"
		);
		break;
	}
}

}

bool Ending::init() {
	char name[16];
	bool ok = true;
	for (int i = 0; i < 9; i++) {
		std::snprintf(name, sizeof(name), "ed0%d", (i + 1));
		pics[i] = data_file::picture(name);
		ok = (ok && (pics[i] != nullptr));
	}
	endft_sheet = data_file::sheet("endft");
	static constexpr const char *PALETTE_NAMES[8] = {
		"ed03a", "ed06b", "ed06c", "ed07a", "ed07b", "ed08a", "ed08b", "ed08c",
	};
	for (int i = 0; i < 8; i++) {
		alt_palettes[i] = data_file::palette(PALETTE_NAMES[i]);
		ok = (ok && (alt_palettes[i] != nullptr));
	}
	text = data_file::ending_text();
	return (ok && endft_sheet && text);
}

void Ending::push(StepKind kind, int a0, int a1, int a2) {
	if (step_count < MAX_STEPS) {
		steps[step_count++] = { kind, int16_t(a0), int16_t(a1), int16_t(a2) };
	}
}

void Ending::build_script(bool good, int shottype) {
	step_count = 0;
	const auto lines = [&](int from, int to, int color = 0, int speed = 2) {
		for (int i = from; i <= to; i++) {
			push(StepKind::LINE, i, color, speed);
		}
	};

	// Common opening for both Good and Bad endings.
	push(StepKind::PIC, 1, 0, -1);
	push(StepKind::FADE_IN, 24);
	push(StepKind::PAUSE, 36);
	push(StepKind::LINE, 0, 0, 2);
	push(StepKind::PAUSE, 20);
	push(StepKind::FADE_OUT, 20);

	if (!good) {
		push(StepKind::PIC, 1, 1, -1);
		push(StepKind::FADE_IN, 20);
		lines(1, 3);
		push(StepKind::PIC, 1, 2, -1);
		lines(4, 5);
		lines(6, 6, 1);
		lines(7, 9);
		lines(10, 10, 1);
		lines(11, 11);
		push(StepKind::PAUSE, 20);
		lines(12, 12);
		push(StepKind::SCROLL_Q23);
		lines(13, 13);
		lines(14, 15, 1);
		lines(16, 17);
		lines(18, 20, 1);
		lines(21, 21);
		lines(22, 22, 1);
		lines(23, 23);
		push(StepKind::FADE_OUT, 24);
		push(StepKind::PIC, 2, ((shottype == 0) ? 0 : ((shottype == 1) ? 2 : 3)), -1);
		push(StepKind::FADE_IN, 24);
		lines(24, 24, 1);
		lines(25, 26);
		if (shottype == 0) {
			lines(27, 28, 1);
			lines(29, 30);
			push(StepKind::PIC, 2, 1, -1);
			lines(31, 31, 1);
			lines(32, 32, 0, 4);
			push(StepKind::LINE_KEEP, 33, 0, 3);
		} else if (shottype == 1) {
			lines(34, 34, 1);
			lines(35, 35);
			lines(36, 36, 1);
			lines(37, 38);
			lines(39, 39, 1);
			lines(40, 40, 0, 4);
			push(StepKind::LINE_KEEP, 41, 0, 3);
		} else {
			lines(42, 42, 1);
			lines(43, 43);
			lines(44, 45, 1);
			lines(46, 47);
			lines(48, 48, 1);
			lines(49, 49, 0, 4);
			push(StepKind::LINE_KEEP, 50, 0, 3);
		}
		return;
	}

	// Good ending.
	push(StepKind::PIC, 3, 0, -1);
	push(StepKind::FADE_IN, 20);
	lines(1, 3);
	push(StepKind::PIC, 3, 1, -1);
	lines(4, 9);
	push(StepKind::PIC, 3, 2, -1);
	lines(10, 11);
	push(StepKind::PIC, 3, 3, -1);
	lines(12, 13);
	push(StepKind::PALETTE, PAL_ED03A);
	lines(14, 15, 2);
	push(StepKind::FADE_OUT, 24);
	push(StepKind::PIC, 4, 0, -1);
	push(StepKind::FADE_IN, 24);
	lines(16, 16);
	lines(17, 17, 2);
	lines(18, 19);
	push(StepKind::PIC, 4, 1, -1);
	lines(20, 21, 2);
	lines(22, 22);
	lines(23, 24, 2);
	lines(25, 25);
	lines(26, 26, 2);
	push(StepKind::PAUSE, 10);
	if (shottype == 0) {
		lines(27, 27, 2);
		push(StepKind::PAUSE, 30);
		push(StepKind::PIC, 4, 2, -1);
		lines(28, 28);
		push(StepKind::PIC, 4, 3, -1);
		lines(29, 29);
		lines(30, 31, 2);
		lines(32, 36);
		lines(37, 38, 2);
		lines(39, 39);
		push(StepKind::FADE_OUT, 24);
		push(StepKind::PIC, 5, 0, -1);
		push(StepKind::FADE_IN, 24);
		lines(40, 46);
		push(StepKind::LINE_KEEP, 47, 0, 4);
	} else if (shottype == 1) {
		lines(48, 49, 2);
		lines(50, 50);
		lines(51, 51, 2);
		push(StepKind::PAUSE, 30);
		push(StepKind::PIC, 4, 2, -1);
		lines(52, 52);
		push(StepKind::PIC, 4, 3, -1);
		lines(53, 53);
		lines(54, 54, 2);
		lines(55, 55);
		lines(56, 56, 2);
		lines(57, 57);
		lines(58, 61, 2);
		lines(62, 66);
		push(StepKind::FADE_OUT, 24);
		push(StepKind::PIC, 5, 1, -1);
		push(StepKind::FADE_IN, 24);
		lines(67, 68);
		lines(69, 69, 0, 4);
		push(StepKind::LINE_KEEP, 70, 0, 4);
	} else {
		lines(71, 71, 2);
		lines(72, 72);
		lines(73, 73, 2);
		push(StepKind::PAUSE, 30);
		push(StepKind::PIC, 4, 2, -1);
		lines(74, 74);
		push(StepKind::PIC, 4, 3, -1);
		lines(75, 75);
		lines(76, 76, 2);
		lines(77, 77);
		lines(78, 78, 2);
		lines(79, 79);
		lines(80, 80, 2);
		lines(81, 81);
		lines(82, 82, 2);
		lines(83, 83);
		push(StepKind::FADE_OUT, 24);
		push(StepKind::PIC, 5, 2, -1);
		push(StepKind::FADE_IN, 24);
		lines(84, 92);
		push(StepKind::LINE_KEEP, 93, 0, 4);
	}
}

void Ending::start(const Summary &summary) {
	summary_ = summary;
	good_ = (summary.continues_used == 0);
	phase_ = Phase::CUTSCENE;
	step_at = 0;
	step_frame = 0;
	char_count = 0;
	cur_pic = 0;
	cur_quarter = 0;
	cur_pal = -1;
	shown_line = -1;
	shown_color = 0;
	shown_chars = 0;
	pic_visible = false;
	scroll_row = -1;
	fade_alpha = 255;
	fade_white = false;
	fade_start = 255;
	fade_target = 0;
	fade_len = 1;

	staff_frame = 0;
	staff_slide = -1;
	staff_slide_frame = 0;
	staff_pic = 0;
	staff_quarter = 0;
	staff_pal = -1;
	staff_pic_shown = false;
	staff_music_sent = false;
	rotrect_frame = 0;
	staff_credit_group = -1;
	endft_cel = -1;
	endft_y = ENDFT_START_Y;
	staff_title_chars = 0;
	slide_pic_x = float(PIC_CENTER_X);

	verdict_frame = 0;
	verdict_leaving = false;
	verdict_leave_frame = 0;

	build_script(good_, summary.shottype);
	begin_step();
}

void Ending::begin_step() {
	step_frame = 0;
	while (step_at < step_count) {
		const Step &s = steps[step_at];
		switch (s.kind) {
		case StepKind::PIC:
			cur_pic = (s.arg0 - 1);
			cur_quarter = s.arg1;
			cur_pal = s.arg2;
			pic_visible = true;
			scroll_row = -1;
			step_at++;
			continue;
		case StepKind::PALETTE:
			cur_pal = s.arg0;
			step_at++;
			continue;
		case StepKind::CLEAR_LINE:
			shown_line = -1;
			shown_chars = 0;
			step_at++;
			continue;
		case StepKind::FADE_IN:
			fade_white = false;
			fade_start = 255;
			fade_target = 0;
			fade_len = ((s.arg0 > 0) ? s.arg0 : 1);
			fade_alpha = 255;
			return;
		case StepKind::FADE_OUT:
			fade_white = false;
			fade_start = 0;
			fade_target = 255;
			fade_len = ((s.arg0 > 0) ? s.arg0 : 1);
			fade_alpha = 0;
			return;
		case StepKind::LINE:
		case StepKind::LINE_KEEP: {
			const char *line = (good_ ? text->good[s.arg0] : text->bad[s.arg0]);
			char_count = int(std::strlen(line));
			shown_line = s.arg0;
			shown_color = s.arg1;
			shown_chars = 0;
			return;
		}
		case StepKind::SCROLL_Q23:
			scroll_row = 0;
			return;
		case StepKind::PAUSE:
			return;
		}
	}
}

Ending::Action Ending::update(uint32_t buttons, uint32_t pressed) {
	const bool fast = ((buttons & (PSP_CTRL_CIRCLE | PSP_CTRL_CROSS)) != 0);
	const int ticks = (fast ? 4 : 1);

	if (phase_ == Phase::CUTSCENE) {
		for (int t = 0; t < ticks; t++) {
			if (step_at >= step_count) {
				phase_ = Phase::STAFF_ROLL;
				staff_frame = 0;
				staff_slide = -1;
				staff_pic = cur_pic;
				staff_quarter = cur_quarter;
				staff_pal = cur_pal;
				staff_pic_shown = true;
				slide_pic_x = float(PIC_CENTER_X);
				fade_white = true;
				fade_alpha = 0;
				shown_line = -1;
				break;
			}
			const Step &s = steps[step_at];
			step_frame++;
			switch (s.kind) {
			case StepKind::FADE_IN:
			case StepKind::FADE_OUT:
				if (step_frame >= fade_len) {
					fade_alpha = fade_target;
					if (s.kind == StepKind::FADE_OUT) {
						shown_line = -1;
					}
					step_at++;
					begin_step();
				} else {
					fade_alpha = (
						fade_start + (((fade_target - fade_start) * step_frame) / fade_len)
					);
				}
				break;
			case StepKind::PAUSE:
				if (step_frame >= s.arg0) {
					step_at++;
					begin_step();
				}
				break;
			case StepKind::SCROLL_Q23:
				scroll_row = (step_frame * 2);
				if (scroll_row >= 200) {
					scroll_row = -1;
					cur_quarter = 3;
					step_at++;
					begin_step();
				}
				break;
			case StepKind::LINE:
			case StepKind::LINE_KEEP: {
				const int speed = ((s.arg2 > 0) ? s.arg2 : 2);
				const int hold = (fast ? 16 : 64);
				shown_chars = (step_frame / speed);
				if (shown_chars > char_count) {
					shown_chars = char_count;
				}
				if (step_frame >= ((char_count * speed) + hold)) {
					if (s.kind == StepKind::LINE) {
						shown_line = -1;
						shown_chars = 0;
					}
					step_at++;
					begin_step();
				}
				break;
			}
			default:
				step_at++;
				begin_step();
				break;
			}
		}
		return Action::NONE;
	}

	if (phase_ == Phase::STAFF_ROLL) {
		Action action = Action::NONE;
		for (int t = 0; t < ticks; t++) {
			if (staff_slide == -1) {
				staff_frame++;
				if (staff_frame <= 20) {
					fade_white = true;
					fade_alpha = ((staff_frame * 255) / 20);
				} else if (staff_frame == 21) {
					if (!staff_music_sent) {
						staff_music_sent = true;
						action = Action::PLAY_STAFF_MUSIC;
					}
				} else if (staff_frame <= 45) {
					fade_white = true;
					fade_alpha = (((45 - staff_frame) * 255) / 24);
				} else if (staff_frame <= 95) {
					fade_alpha = 0;
				} else if (staff_frame <= 143) {
					const float p = (float(staff_frame - 95) / 48.0f);
					slide_pic_x = (PIC_CENTER_X + ((STAFF_PIC_X - PIC_CENTER_X) * p));
				} else if (staff_frame <= 187) {
					slide_pic_x = float(STAFF_PIC_X);
					endft_cel = ((staff_frame - 144) / 4);
					if (endft_cel > 10) {
						endft_cel = 10;
					}
				} else if (staff_frame <= 235) {
					endft_cel = 10;
				} else if (staff_frame <= 283) {
					const float p = (float(staff_frame - 235) / 48.0f);
					endft_y = int(ENDFT_START_Y + ((ENDFT_END_Y - ENDFT_START_Y) * p));
				} else if (staff_frame <= 360) {
					endft_y = ENDFT_END_Y;
					staff_title_chars = ((staff_frame - 283) / 4);
				} else if (staff_frame >= 420) {
					staff_slide = 0;
					staff_slide_frame = 0;
					rotrect_frame = 0;
					rotrect_speed = STAFF_SLIDES[0].speed;
					rotrect_start = STAFF_SLIDES[0].start;
					staff_credit_group = STAFF_SLIDES[0].credit;
					staff_title_chars = 0;
				}
			} else if (staff_slide < STAFF_SLIDE_COUNT) {
				staff_slide_frame++;
				if (rotrect_frame < ROT_TOTAL) {
					rotrect_frame++;
					if (rotrect_frame == ROT_TOTAL) {
						const StaffSlide &sl = STAFF_SLIDES[staff_slide];
						staff_pic = (sl.pic - 1);
						staff_quarter = sl.quarter;
						staff_pal = sl.pal;
						staff_pic_shown = true;
						fade_white = true;
						fade_alpha = 200;
					}
				} else if (fade_alpha > 0) {
					fade_alpha = ((fade_alpha > 16) ? (fade_alpha - 16) : 0);
				}
				if (staff_slide_frame >= (MEASURE_FRAMES * 4)) {
					staff_slide++;
					staff_slide_frame = 0;
					if (staff_slide < STAFF_SLIDE_COUNT) {
						const StaffSlide &sl = STAFF_SLIDES[staff_slide];
						rotrect_frame = 0;
						rotrect_speed = sl.speed;
						rotrect_start = sl.start;
						if (sl.credit >= 0) {
							staff_credit_group = sl.credit;
						}
					} else {
						fade_white = false;
						fade_alpha = 0;
					}
				}
			} else {
				staff_slide_frame++;
				fade_white = false;
				fade_alpha = ((staff_slide_frame * 255) / 60);
				if (fade_alpha >= 255) {
					fade_alpha = 255;
					phase_ = Phase::VERDICT;
					verdict_frame = 0;
					verdict_leaving = false;
					verdict_leave_frame = 0;
					break;
				}
			}
		}
		return action;
	}

	// Verdict screen.
	if (verdict_leaving) {
		verdict_leave_frame++;
		fade_white = false;
		fade_alpha = ((verdict_leave_frame * 255) / 36);
		if (fade_alpha >= 255) {
			return Action::DONE;
		}
		return Action::NONE;
	}

	verdict_frame += ticks;
	if (verdict_frame <= 40) {
		fade_white = false;
		fade_alpha = (((40 - verdict_frame) * 255) / 40);
	} else {
		fade_alpha = 0;
	}
	if ((verdict_frame >= 440) && (pressed & (PSP_CTRL_CIRCLE | PSP_CTRL_START))) {
		verdict_leaving = true;
		verdict_leave_frame = 0;
	}
	return Action::NONE;
}

void Ending::draw_cutscene() const {
	if (pic_visible) {
		const uint32_t *pal = ((cur_pal >= 0) ? alt_palettes[cur_pal] : nullptr);
		if (scroll_row >= 0) {
			const int remaining = (200 - scroll_row);
			if (remaining > 0) {
				paint::picture_quarter(
					*pics[0], 2, PIC_CENTER_X, (PIC_TOP + (scroll_row * SCALE)), SCALE,
					pal, 0, remaining
				);
			}
			if (scroll_row > 0) {
				paint::picture_quarter(
					*pics[0], 3, PIC_CENTER_X, PIC_TOP, SCALE, pal, remaining, scroll_row
				);
			}
		} else {
			paint::picture_quarter(
				*pics[cur_pic], cur_quarter, PIC_CENTER_X, PIC_TOP, SCALE, pal
			);
		}
	}
	if (shown_line >= 0) {
		const char *line = (good_ ? text->good[shown_line] : text->bad[shown_line]);
		paint::outlined(
			FONT_SMALL, (layout::SCREEN_W / 2), LINE_Y, text_color(shown_color),
			line, Align::CENTER, shown_chars
		);
	}
}

void Ending::draw_staff_roll() const {
	if (staff_pic_shown && (rotrect_frame >= ROT_TOTAL || staff_slide == -1)) {
		const uint32_t *pal = ((staff_pal >= 0) ? alt_palettes[staff_pal] : nullptr);
		paint::picture_quarter(
			*pics[staff_pic], staff_quarter, slide_pic_x, STAFF_PIC_Y, SCALE, pal
		);
		if (staff_slide >= 0) {
			const float x0 = (STAFF_PIC_X - 2);
			const float y0 = (STAFF_PIC_Y - 2);
			const float x1 = (STAFF_PIC_X + PIC_W + 2);
			const float y1 = (STAFF_PIC_Y + PIC_H + 2);
			paint::line(x0, y0, x1, y0, TEXT_WHITE);
			paint::line(x1, y0, x1, y1, TEXT_WHITE);
			paint::line(x1, y1, x0, y1, TEXT_WHITE);
			paint::line(x0, y1, x0, y0, TEXT_WHITE);
		}
	}
	if ((staff_slide >= 0) && (rotrect_frame < ROT_TOTAL)) {
		// Clip strictly to the left half so the transition never overlaps credits.
		sceGuScissor(0, 0, 276, layout::SCREEN_H);
		const float cx = (STAFF_PIC_X + (PIC_W * 0.5f));
		const float cy = (STAFF_PIC_Y + (PIC_H * 0.5f));
		const float rad_target = 144.0f;
		for (int j = (ROT_RECTS - 1); j >= 0; j--) {
			const int step = (rotrect_frame - j);
			if ((step < 0) || (step >= ROT_SHRINK)) {
				continue;
			}
			const float rad = (rad_target + ((ROT_SHRINK - 1 - step) * 3.0f));
			const uint8_t angle = uint8_t(rotrect_start + (step * rotrect_speed));
			const int alpha = ((j == 0) ? 255 : (210 - (j * 40)));
			const uint32_t color = ((j == 0)
				? TEXT_WHITE
				: with_alpha(0xFFB060D0, alpha)
			);
			draw_rotrect(cx, cy, rad, angle, color);
		}
		sceGuScissor(0, 0, layout::SCREEN_W, layout::SCREEN_H);
	}
	if (endft_cel >= 0) {
		paint::endft(endft_cel, ENDFT_X, endft_y, SCALE);
		if (endft_cel >= 10) {
			paint::outlined(
				FONT_SMALL, (ENDFT_X + 66), (endft_y + 6), TEXT_WHITE, "ver 1.00"
			);
		}
	}
	if (staff_title_chars > 0) {
		paint::outlined(
			FONT_SMALL, STAFF_TEXT_X, STAFF_TEXT_Y, TEXT_WHITE,
			"Touhou 2  STAFF", Align::LEFT, staff_title_chars
		);
	}
	if (staff_credit_group >= 0) {
		draw_credit(staff_credit_group);
	}
}

void Ending::draw_verdict() const {
	paint::picture(*pics[8], 0, -8, SCALE);
	paint::rect(0, 0, layout::SCREEN_W, layout::SCREEN_H, 0x70140418);

	const auto row_alpha = [&](int start) {
		if (verdict_frame <= start) {
			return 0;
		}
		const int a = ((verdict_frame - start) * 14);
		return ((a > 255) ? 255 : a);
	};

	constexpr int X = 26;
	constexpr int VAL_RIGHT = 258;
	if (const int a = row_alpha(45)) {
		paint::outlined(
			FONT_LARGE, X, 22, with_alpha(TEXT_YELLOW, a), "Thank you for playing"
		);
	}
	if (const int a = row_alpha(95)) {
		paint::outlined(FONT_SMALL, X, 70, with_alpha(paint::DIM, a), "Final score");
		paint::number(
			FONT_MEDIUM, VAL_RIGHT, 65,
			with_alpha((summary_.best_score ? TEXT_YELLOW : TEXT_WHITE), a),
			shown_score(summary_.score, summary_.continues_used)
		);
	}
	if (const int a = row_alpha(140)) {
		paint::outlined(FONT_SMALL, X, 94, with_alpha(paint::DIM, a), "Continues");
		paint::number(
			FONT_MEDIUM, VAL_RIGHT, 89, with_alpha(TEXT_WHITE, a),
			summary_.continues_used
		);
	}
	if (const int a = row_alpha(185)) {
		paint::outlined(FONT_SMALL, X, 118, with_alpha(paint::DIM, a), "Difficulty");
		paint::outlined(
			FONT_MEDIUM, VAL_RIGHT, 113,
			with_alpha(hud::rank_color(summary_.rank), a),
			hud::rank_name(summary_.rank), Align::RIGHT
		);
	}
	if (const int a = row_alpha(230)) {
		paint::outlined(FONT_SMALL, X, 142, with_alpha(paint::DIM, a), "Starting lives");
		paint::number(
			FONT_MEDIUM, VAL_RIGHT, 137, with_alpha(TEXT_WHITE, a),
			summary_.start_lives
		);
	}
	if (const int a = row_alpha(275)) {
		paint::outlined(FONT_SMALL, X, 166, with_alpha(paint::DIM, a), "Starting bombs");
		paint::number(
			FONT_MEDIUM, VAL_RIGHT, 161, with_alpha(TEXT_WHITE, a),
			summary_.start_bombs
		);
	}
	if (const int a = row_alpha(325)) {
		paint::outlined(FONT_SMALL, X, 193, with_alpha(paint::DIM, a), "Skill");
		paint::number(
			FONT_MEDIUM, VAL_RIGHT, 188, with_alpha(TEXT_YELLOW, a), summary_.skill
		);
		paint::outlined(
			FONT_SMALL, X, 213, with_alpha(TEXT_WHITE, a),
			text->verdict[World::verdict_title_index(summary_.skill)]
		);
	}
	if (const int a = row_alpha(385)) {
		paint::outlined(
			FONT_SMALL, X, 239, with_alpha(paint::DIM, a),
			"1997 ZUN (Amusement Makers)"
		);
	}
	if (verdict_frame >= 440) {
		static constexpr paint::Hint NEXT[] = { { paint::Button::CIRCLE, "Next" } };
		paint::hints((layout::SCREEN_W - 14), 236, NEXT, 1, Align::RIGHT);
	}
}

void Ending::draw_fade() const {
	if (fade_alpha <= 0) {
		return;
	}
	const uint32_t rgb = (fade_white ? 0x00FFFFFF : 0x00000000);
	paint::rect(0, 0, layout::SCREEN_W, layout::SCREEN_H, with_alpha(rgb, fade_alpha));
}

void Ending::draw() const {
	sceGuClearColor(0xFF000000);
	sceGuClear(GU_COLOR_BUFFER_BIT);
	switch (phase_) {
	case Phase::CUTSCENE: draw_cutscene(); break;
	case Phase::STAFF_ROLL: draw_staff_roll(); break;
	case Phase::VERDICT: draw_verdict(); break;
	}
	draw_fade();
}
