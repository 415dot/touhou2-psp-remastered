#include "title.hpp"

#include <cstdio>

#include <pspctrl.h>

#include "hud.hpp"
#include "layout.hpp"
#include "paint.hpp"

using paint::Align;

namespace {

constexpr int MAIN_ITEMS = 4;
constexpr int SETTINGS = 6;
constexpr int MENU_W = 170;

int wrapped(int value, int count) {
	return ((value + count) % count);
}

void item(int x, int y, int w, bool selected, const char *text, uint32_t color) {
	if (selected) {
		paint::rect(x, (y - 6), w, 24, 0x80202CBE);
		paint::rect(x, (y - 6), w, 1, 0xFF5CB2DE);
		paint::rect(x, (y + 17), w, 1, 0xFF5CB2DE);
		paint::icon(paint::Icon::POINTER, (x + 4), (y - 2));
	}
	paint::outlined(FONT_MEDIUM, (x + 26), y, color, text);
}

void hint(const char *text) {
	paint::text(FONT_SMALL, 14, 255, paint::DIM, text);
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
	const bool confirmed = (pressed & (PSP_CTRL_CROSS | PSP_CTRL_START));
	const bool back = (pressed & PSP_CTRL_CIRCLE);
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
			return Action::STARTED;
		}
		if (back) {
			open();
			return Action::MOVED;
		}
		return choose(save::RANKS);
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
	const bool ranks = (page == Page::RANK);
	const int left = ((MENU_W - 150) / 2);
	for (int i = 0; i < 4; i++) {
		const bool selected = (i == selection);
		uint32_t color = (selected ? paint::GOLD : paint::WHITE);
		if (ranks) {
			color = (selected ? hud::rank_color(Rank(i)) : paint::DIM);
		}
		item(
			left, (118 + (i * 30)), 150, selected,
			(ranks ? hud::rank_name(Rank(i)) : ITEMS[i]), color
		);
	}
	hint(ranks ? "Cross: play   Circle: back" : "Cross: choose");
}

void Title::draw_scores() const {
	constexpr int TOP = 100;
	constexpr int ROW = 28;
	paint::menu_background(layout::SCREEN_W);
	paint::outlined(FONT_LARGE, 24, 38, paint::GOLD, "High scores");
	char line[32];
	std::snprintf(line, sizeof(line), "<  %s  >", hud::rank_name(Rank(rank)));
	paint::outlined(
		FONT_MEDIUM, (layout::SCREEN_W - 24), 46, hud::rank_color(Rank(rank)), line,
		Align::RIGHT
	);
	paint::frame(16, 76, (layout::SCREEN_W - 32), 166);
	for (int i = 0; i < save::SCORES; i++) {
		const save::Score &s = saved.scores[rank][i];
		const int y = (TOP - 8 + (i * ROW));
		const bool fresh = (i == new_place);
		if (fresh) {
			paint::rect(22, (y - 7), (layout::SCREEN_W - 44), 26, 0x80202CBE);
		}
		const uint32_t color = (fresh ? paint::GOLD : paint::WHITE);
		paint::number(FONT_MEDIUM, 46, y, paint::GOLD, (i + 1));
		if (!s.score) {
			paint::text(FONT_MEDIUM, 74, y, paint::DIM, "-");
			continue;
		}
		paint::number(
			FONT_MEDIUM, 176, y, color,
			((long(s.score) * 10) + ((s.continues > 9) ? 9 : s.continues))
		);
		paint::text(
			FONT_SMALL, 206, (y + 2), (s.cleared ? 0xFF90E8A0 : paint::DIM),
			(s.cleared ? "Cleared Stage 1" : "Fell in Stage 1")
		);
		if (s.year) {
			std::snprintf(line, sizeof(line), "%04d-%02d-%02d", s.year, s.month, s.day);
			paint::text(
				FONT_SMALL, (layout::SCREEN_W - 34), (y + 2), paint::DIM, line,
				Align::RIGHT
			);
		}
	}
	hint("Left and right: difficulty   Circle: back");
}

void Title::draw_settings() const {
	static constexpr const char *LABELS[SETTINGS] = {
		"Music volume", "Sound volume", "Effects", "Screen shake",
		"Speed numbers", "Back"
	};
	static constexpr const char *EFFECTS[3] = { "Automatic", "Full", "Reduced" };
	const save::Settings &s = saved.settings;
	paint::menu_background(layout::SCREEN_W);
	paint::outlined(FONT_LARGE, 24, 38, paint::GOLD, "Settings");
	for (int i = 0; i < SETTINGS; i++) {
		const int y = (84 + (i * 28));
		const bool selected = (i == selection);
		item(
			20, y, 330, selected, LABELS[i], (selected ? paint::GOLD : paint::WHITE)
		);
		constexpr int VALUE = 200;
		if (i < 2) {
			const int volume = (i ? s.sound_volume : s.music_volume);
			for (int bar = 0; bar < save::VOLUME_MAX; bar++) {
				const int h = (3 + bar);
				paint::rect(
					(VALUE + (bar * 11)), (y + 12 - h), 8, h,
					((bar < volume) ? 0xFF7ED2FF : 0xFF401C50)
				);
			}
			paint::number(FONT_SMALL, 342, (y + 2), paint::DIM, volume);
		} else if (i < 5) {
			const char *value = (
				(i == 2) ? EFFECTS[int(s.effects)] :
				(((i == 3) ? s.shake : s.speed_shown) ? "On" : "Off")
			);
			paint::outlined(FONT_MEDIUM, VALUE, y, paint::WHITE, value);
		}
	}
	hint("Left and right: change   Circle: back");
}

void Title::draw(const data_file::Picture &picture) {
	if (page == Page::SCORES) {
		draw_scores();
		return;
	}
	if (page == Page::SETTINGS) {
		draw_settings();
		return;
	}
	// The picture fills the screen's width and moves aside for the menu.
	paint::picture(picture, 100, -14, 0.75f);
	// Sparkles drift over it.
	for (int i = 0; i < 14; i++) {
		const unsigned int n = (frame + (i * 137));
		const int age = (n % 240);
		const int round = ((n / 240) + (i * 31));
		const int x = (MENU_W + ((round * 97) % 300));
		const int y = (((round * 53) % 200) + ((age * 40) / 240));
		const int light = ((age < 120) ? age : (240 - age));
		paint::effect(
			EFFECT_STAR, x, y, (10 + (i % 3) * 5), rgba(0xFFE8F8, (light * 2)), true
		);
	}
	paint::menu_background(MENU_W);
	paint::rect(MENU_W, 0, 1, layout::SCREEN_H, 0xFF100418);
	paint::rect((MENU_W + 1), 0, 2, layout::SCREEN_H, 0xFF5CB2DE);
	paint::gradient(MENU_W + 3, 0, 1, layout::SCREEN_H, 0xFF100418, 0xFF100418);
	paint::logo(6, 32, 0xFFFFFFFF);
	draw_main();
}
