#pragma once

#include <cstdint>

#include "data_file.hpp"
#include "game/world.hpp"

// Ending cutscene (Good/Bad x Shot A/B/C), Staff Roll with rotating-rectangle
// transitions, and the final Verdict screen.
class Ending {
public:
	enum class Phase : uint8_t { CUTSCENE, STAFF_ROLL, VERDICT };
	enum class Action : uint8_t { NONE, PLAY_STAFF_MUSIC, DONE };

	struct Summary {
		int32_t score = 0;
		int continues_used = 0;
		Rank rank = Rank::NORMAL;
		int shottype = 0;
		int start_lives = 3;
		int start_bombs = 3;
		int skill = 0;
		bool best_score = false;
	};

	// Loads ending pictures, alternate palettes, title sheet, and text.
	bool init();

	void start(const Summary &summary);
	Action update(uint32_t buttons, uint32_t pressed);
	void draw() const;

	Phase phase() const { return phase_; }

private:
	enum class StepKind : uint8_t {
		PIC,        // arg0: ed01..ed09 (1..9), arg1: quarter, arg2: palette idx (-1 default)
		PALETTE,    // arg0: palette idx
		LINE,       // arg0: line index, arg1: color (0 white, 1 yellow, 2 green), arg2: frames/char
		LINE_KEEP,  // same, leaves line visible after finishing
		PAUSE,      // arg0: frames
		FADE_IN,    // arg0: frames
		FADE_OUT,   // arg0: frames
		SCROLL_Q23, // scrolls ed01 quarter 2 vertically up to quarter 3
		CLEAR_LINE,
	};

	struct Step {
		StepKind kind;
		int16_t arg0 = 0;
		int16_t arg1 = 0;
		int16_t arg2 = 0;
	};

	void push(StepKind kind, int a0 = 0, int a1 = 0, int a2 = 0);
	void build_script(bool good, int shottype);
	void begin_step();
	void draw_cutscene() const;
	void draw_staff_roll() const;
	void draw_verdict() const;
	void draw_fade() const;

	const data_file::Picture *pics[9] = {};
	const data_file::Sheet *endft_sheet = nullptr;
	const uint32_t *alt_palettes[8] = {};
	const EndingText *text = nullptr;

	Summary summary_;
	bool good_ = false;
	Phase phase_ = Phase::CUTSCENE;

	static constexpr int MAX_STEPS = 160;
	Step steps[MAX_STEPS] = {};
	int step_count = 0;
	int step_at = 0;
	int step_frame = 0;
	int char_count = 0;

	int cur_pic = 0;
	int cur_quarter = 0;
	int cur_pal = -1;
	int shown_line = -1;
	int shown_color = 0;
	int shown_chars = 0;
	bool pic_visible = false;
	int scroll_row = -1; // 0..200 during ed01 q2->q3 scroll

	// Positive fades towards black, negative fades towards white.
	int fade_alpha = 255; // 0..255
	bool fade_white = false;
	int fade_start = 255;
	int fade_target = 0;
	int fade_len = 1;

	// Staff roll state.
	int staff_frame = 0;
	int staff_slide = -1; // -1 intro, 0..10 slides, 11 fade out
	int staff_slide_frame = 0;
	int staff_pic = 0;
	int staff_quarter = 0;
	int staff_pal = -1;
	bool staff_pic_shown = false;
	bool staff_music_sent = false;
	int rotrect_frame = 0;
	int rotrect_speed = 4;
	uint8_t rotrect_start = 0x29;
	int staff_credit_group = -1; // -1 none, 0..3 credit blocks
	int endft_cel = -1;
	int endft_y = 108;
	int staff_title_chars = 0;
	float slide_pic_x = 120;

	// Verdict state.
	int verdict_frame = 0;
	bool verdict_leaving = false;
	int verdict_leave_frame = 0;
};
