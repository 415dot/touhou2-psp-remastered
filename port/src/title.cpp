#include "title.hpp"

#include <cstdio>

#include <pspctrl.h>

#include "hud.hpp"
#include "layout.hpp"
#include "paint.hpp"

using paint::Align;
using paint::Button;

namespace {

constexpr int MAIN_ITEMS = 4;
constexpr int SETTINGS = 6;

int wrapped(int value, int count) {
	return ((value + count) % count);
}

template <int COUNT> void hints(const paint::Hint (&list)[COUNT]) {
	paint::hints(10, 256, list, COUNT);
}

}

void Title::open() {
	page = Page::MAIN;
	selection = 0;
}

void Title::open_scores(Rank of, int place) {
	page = Page::SCORES;
	rank = int(of);
	new_place = place;
}

Title::Action Title::change_setting(int by) {
	save::Settings &s = saved.settings;
	const auto volume = [&](uint8_t &value) {
		const int next = (value + by);
		if ((next < 0) || (next > save::VOLUME_MAX)) {
			return Action::NONE;
		}
		value = next;
		return Action::CHANGED;
	};
	switch (selection) {
	case 0: return volume(s.music_volume);
	case 1: return volume(s.sound_volume);
	case 2: s.effects = save::EffectLevel(wrapped((int(s.effects) + by), 3)); break;
	case 3: s.shake ^= 1; break;
	case 4: s.speed_shown ^= 1; break;
	default: return Action::NONE;
	}
	return Action::CHANGED;
}

Title::Action Title::update(uint32_t pressed) {
	frame++;
	const bool confirmed = (pressed & (PSP_CTRL_CIRCLE | PSP_CTRL_START));
	const bool back = (pressed & PSP_CTRL_CROSS);
	const int vertical = (
		((pressed & PSP_CTRL_DOWN) != 0) - ((pressed & PSP_CTRL_UP) != 0)
	);
	const int horizontal = (
		((pressed & PSP_CTRL_RIGHT) != 0) - ((pressed & PSP_CTRL_LEFT) != 0)
	);
	const auto choose = [&](int count) {
		selection = wrapped((selection + vertical), count);
		return (vertical ? Action::MOVED : Action::NONE);
	};

	switch (page) {
	case Page::MAIN:
		if (confirmed) {
			switch (selection) {
			case 0:
				page = Page::RANK;
				selection = saved.settings.rank;
				break;
			case 1:
				open_scores(Rank(saved.settings.rank), -1);
				break;
			case 2:
				page = Page::SETTINGS;
				selection = 0;
				break;
			default:
				return Action::QUIT;
			}
			return Action::MOVED;
		}
		return choose(MAIN_ITEMS);
	case Page::RANK:
		if (confirmed) {
			saved.settings.rank = selection;
			page = Page::SHOTTYPE;
			selection = saved.settings.shottype;
			return Action::MOVED;
		}
		if (back) {
			open();
			return Action::MOVED;
		}
		return choose(save::RANKS);
	case Page::SHOTTYPE:
		if (confirmed) {
			saved.settings.shottype = selection;
			return Action::STARTED;
		}
		if (back) {
			page = Page::RANK;
			selection = saved.settings.rank;
			return Action::MOVED;
		}
		return choose(3);
	case Page::SCORES:
		if (confirmed || back) {
			open();
			selection = 1;
			return Action::MOVED;
		}
		if (horizontal) {
			rank = wrapped((rank + horizontal), save::RANKS);
			new_place = -1;
			return Action::MOVED;
		}
		return Action::NONE;
	case Page::SETTINGS:
		if (back || (confirmed && (selection == (SETTINGS - 1)))) {
			open();
			selection = 2;
			return Action::MOVED;
		}
		if (horizontal || (confirmed && (selection >= 2))) {
			return change_setting(horizontal ? horizontal : 1);
		}
		return choose(SETTINGS);
	}
	return Action::NONE;
}

void Title::draw_main() const {
	static constexpr const char *ITEMS[MAIN_ITEMS] = {
		"Start", "High scores", "Settings", "Quit"
	};
	static constexpr paint::Hint CHOOSE[] = { { Button::CIRCLE, "Choose" } };
	static constexpr paint::Hint PLAY[] = {
		{ Button::CIRCLE, "Play" }, { Button::CROSS, "Back" }
	};
	// Like in the original: yellow in the middle, and white for the chosen line.
	const bool ranks = (page == Page::RANK);
	for (int i = 0; i < 4; i++) {
		paint::outlined(
			FONT_MEDIUM, (layout::SCREEN_W / 2), (158 + (i * 22)),
			((i == selection) ? paint::WHITE : paint::YELLOW),
			(ranks ? hud::rank_name(Rank(i)) : ITEMS[i]), Align::CENTER
		);
	}
	if (ranks) {
		hints(PLAY);
	} else {
		hints(CHOOSE);
	}
}

void Title::draw_shottype() const {
	static constexpr const char *NAMES[3] = {
		"Type A  -  Mobility",
		"Type B  -  Balanced",
		"Type C  -  Power",
	};
	static constexpr const char *DESCS[3] = {
		"Fastest movement, wide spread without orb power.",
		"Balanced speed, homing spread and strong bomb.",
		"Slowest movement, heavy missiles and high power.",
	};
	static constexpr paint::Hint PLAY[] = {
		{ Button::CIRCLE, "Play" }, { Button::CROSS, "Back" }
	};
	constexpr int CENTER = (layout::SCREEN_W / 2);
	paint::outlined(FONT_LARGE, CENTER, 48, paint::YELLOW, "Shot Type", Align::CENTER);
	for (int i = 0; i < 3; i++) {
		paint::outlined(
			FONT_MEDIUM, CENTER, (104 + (i * 28)),
			((i == selection) ? paint::WHITE : paint::FADED), NAMES[i], Align::CENTER
		);
	}
	paint::outlined(FONT_SMALL, CENTER, 200, paint::DIM, DESCS[selection], Align::CENTER);
	hints(PLAY);
}

void Title::draw_scores() const {
	constexpr int TOP = 86;
	constexpr int ROW = 31;
	paint::outlined(FONT_LARGE, 24, 28, paint::YELLOW, "High scores");
	char line[32];
	std::snprintf(line, sizeof(line), "<  %s  >", hud::rank_name(Rank(rank)));
	paint::outlined(
		FONT_MEDIUM, (layout::SCREEN_W - 24), 36, hud::rank_color(Rank(rank)), line,
		Align::RIGHT
	);
	for (int i = 0; i < save::SCORES; i++) {
		const save::Score &s = saved.scores[rank][i];
		const int y = (TOP + (i * ROW));
		const bool fresh = (i == new_place);
		paint::number(FONT_MEDIUM, 38, y, paint::YELLOW, (i + 1));
		if (!s.score) {
			paint::outlined(FONT_MEDIUM, 176, y, paint::FADED, "-", Align::RIGHT);
			continue;
		}
		paint::number(
			FONT_MEDIUM, 176, y, (fresh ? paint::YELLOW : paint::WHITE),
			((long(s.score) * 10) + ((s.continues > 9) ? 9 : s.continues))
		);
		std::snprintf(
			line, sizeof(line), (s.cleared ? "Cleared Stage %d" : "Fell in Stage %d"),
			(s.stage + 1)
		);
		paint::outlined(
			FONT_SMALL, 214, (y + 3), (s.cleared ? 0xFF90E8A0 : paint::DIM), line
		);
		if (s.year) {
			std::snprintf(line, sizeof(line), "%04d-%02d-%02d", s.year, s.month, s.day);
			paint::outlined(
				FONT_SMALL, (layout::SCREEN_W - 24), (y + 3), paint::DIM, line,
				Align::RIGHT
			);
		}
	}
	static constexpr paint::Hint HINTS[] = {
		{ Button::DPAD, "Difficulty" }, { Button::CROSS, "Back" }
	};
	hints(HINTS);
}

void Title::draw_settings() const {
	static constexpr const char *LABELS[SETTINGS] = {
		"Music volume", "Sound volume", "Effects", "Screen shake",
		"Speed numbers", "Back"
	};
	static constexpr const char *EFFECTS[3] = { "Automatic", "Full", "Reduced" };
	const save::Settings &s = saved.settings;
	paint::outlined(FONT_LARGE, 24, 28, paint::YELLOW, "Settings");
	for (int i = 0; i < SETTINGS; i++) {
		const int y = (78 + (i * 28));
		const uint32_t color = ((i == selection) ? paint::WHITE : paint::FADED);
		paint::outlined(FONT_MEDIUM, 40, y, color, LABELS[i]);
		char volume[8];
		const char *value = volume;
		switch (i) {
		case 0:
		case 1:
			std::snprintf(
				volume, sizeof(volume), "%d%%",
				(((i ? s.sound_volume : s.music_volume) * 100) / save::VOLUME_MAX)
			);
			break;
		case 2: value = EFFECTS[int(s.effects)]; break;
		case 3: value = (s.shake ? "On" : "Off"); break;
		case 4: value = (s.speed_shown ? "On" : "Off"); break;
		default: continue;
		}
		paint::outlined(FONT_MEDIUM, 220, y, color, value);
	}
	static constexpr paint::Hint HINTS[] = {
		{ Button::DPAD, "Change" }, { Button::CROSS, "Back" }
	};
	hints(HINTS);
}

void Title::draw(const data_file::Picture &picture) {
	// Fills the screen's width. The parts above and below don't fit.
	paint::picture(picture, 0, -8, 0.75f);
	// Sparkles drift over it.
	for (int i = 0; i < 14; i++) {
		const unsigned int n = (frame + (i * 137));
		const int age = (n % 240);
		const int round = ((n / 240) + (i * 31));
		const int x = ((round * 97) % layout::SCREEN_W);
		const int y = (((round * 53) % 200) + ((age * 40) / 240));
		const int light = ((age < 120) ? age : (240 - age));
		paint::effect(
			EFFECT_STAR, x, y, (10 + (i % 3) * 5), rgba(0xFFE8F8, (light * 2)), true
		);
	}
	if ((page == Page::SHOTTYPE) || (page == Page::SCORES) || (page == Page::SETTINGS)) {
		paint::rect(0, 0, layout::SCREEN_W, layout::SCREEN_H, 0xC8300818);
		if (page == Page::SHOTTYPE) {
			draw_shottype();
		} else if (page == Page::SCORES) {
			draw_scores();
		} else {
			draw_settings();
		}
		return;
	}
	paint::logo(116, 3, 0xFFFFFFFF);
	draw_main();
}
