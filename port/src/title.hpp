#pragma once

#include <cstdint>

#include "data_file.hpp"
#include "game/world.hpp"
#include "save.hpp"

// The title screen with its pages.
class Title {
public:
	enum class Action { NONE, MOVED, CHANGED, STARTED, STARTED_EXTRA, QUIT };

	explicit Title(save::Data &saved) : saved(saved) {}

	// [pressed] are the buttons that went down just now.
	Action update(uint32_t pressed);
	void draw(const data_file::Picture &picture);

	// Goes back to the first page.
	void open();
	void open_scores(Rank rank, int new_place);

private:
	enum class Page { MAIN, RANK, SHOTTYPE, SCORES, SETTINGS };

	Action change_setting(int by);
	void draw_main() const;
	void draw_shottype() const;
	void draw_scores() const;
	void draw_settings() const;

	save::Data &saved;
	Page page = Page::MAIN;
	int selection = 0;
	int rank = 0; // of the score page
	int new_place = -1;
	bool extra_selected = false;
	unsigned int frame = 0;
};
