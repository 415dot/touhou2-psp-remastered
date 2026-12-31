#include <cstring>

#include "world.hpp"

namespace {

constexpr int STAGE_TITLE_FRAMES = 160;
constexpr int MUSIC_TITLE_FRAMES = 160;
constexpr int FADE_FRAMES = ((12 + 9) * 2);
constexpr int INVINCIBLE_AFTER_CONTINUE = 200;

template <class T, size_t N> void free_slots(T (&entities)[N]) {
	for (auto &entity : entities) {
		if (entity.slot == Slot::REMOVED) {
			entity.slot = Slot::FREE;
		}
	}
}

}

World::World(const StageData &data, Rank rank, uint32_t seed, int32_t hiscore)
	: data(data), rank(rank), random(seed), hiscore(hiscore)
{
	for (int i = 0; i < 16; i++) {
		const uint32_t color = data.map->palette[i];
		palette.colors[i] = {
			uint8_t(color), uint8_t(color >> 8), uint8_t(color >> 16)
		};
	}
	random.fill_ring();
	sparks_init();
	score_init();
	bullet_stack = ((rank >= Rank::HARD) ? 1 : 0);
	midboss_progress = STAGE_RULES[data.number].midboss_progress;
	player_set_shot_level();
	background_init();
}

World::World(const StageData &data, uint32_t seed, const World &before)
	: World(data, before.rank, seed, before.hiscore)
{
	player.lives = before.player.lives;
	player.bombs = before.player.bombs;
	player.power = before.player.power;
	player.power_overflow = before.player.power_overflow;
	player_set_shot_level();
	score = before.score;
	score_init();
	continues_used = before.continues_used;
	performance = before.performance;
	item_drops = before.item_drops;
	item_big_power_override = before.item_big_power_override;
	hide_tiles = false;
	sprite_bank = SpriteBank::STAGE;
}

void World::background_init() {
	constexpr int ROWS_VISIBLE = (TILE_ROWS - 1);
	for (int row = 0; row < ROWS_VISIBLE; row++) {
		std::memcpy(tiles[ROWS_VISIBLE - 1 - row], data.map->row(row), TILES_X);
	}
	map_row = (ROWS_VISIBLE - 1);
}

void World::set_tile(int x, int vram_y, uint8_t tile) {
	const int column = ((x - PLAYFIELD_LEFT) >> 4);
	const int row = (vram_y >> 4);
	if ((column >= 0) && (column < TILES_X) && (row >= 0) && (row < TILE_ROWS)) {
		tiles[row][column] = tile;
	}
}

// The original scrolls by moving the start of the picture within video memory.
void World::scroll() {
	scrolled = 0;
	const StageRules &rules = STAGE_RULES[data.number];
	if (scroll_done || ((scroll_cycle % rules.scroll_interval) != 0)) {
		scroll_cycle++;
		return;
	}
	scrolled = rules.scroll_speed;
	scroll_line -= scrolled;
	if (scroll_line < 0) {
		scroll_line += SCREEN_ROLL_H;
	}
}

void World::scroll_finish() {
	if (!scrolled) {
		return;
	}
	if (!(scroll_line & 7)) {
		progress++;
		progress_changed = true;
	}
	map_line -= scrolled;
	if (map_line < 0) {
		map_line += TILE_SIZE;
		map_row++;
		if (uint32_t(map_row / ROWS_PER_SECTION) >= data.map->length) {
			scroll_done = true;
			scroll_line = ((scroll_line + 1) % SCREEN_ROLL_H);
			return;
		}
		std::memcpy(tiles[scroll_line >> 4], data.map->row(map_row), TILES_X);
	}
	scroll_cycle++;
}

void World::free_removed() {
	free_slots(shots);
	free_slots(bullets);
	free_slots(sparks);
	free_slots(items);
	free_slots(point_numbers);
	free_slots(enemies);
	free_slots(lasers);
	free_slots(petals);
	free_slots(meira.slashes);
	lasers_charge();
}

void World::play_frame(uint8_t keys) {
	sound_started = sounds.update();
	if (stage_title_shown && (stage_frame == STAGE_TITLE_FRAMES)) {
		stage_title_shown = false;
		music_title_frames = 1;
	}
	if (music_title_frames && (++music_title_frames >= MUSIC_TITLE_FRAMES)) {
		music_title_frames = 0;
	}
	draw.truncate(0);
	free_removed();
	if (progress_changed && !boss_active) {
		enemies_spawn();
	}
	progress_changed = false;

	sky_update();
	if (progress == midboss_progress) {
		midboss_active = true;
	}
	scroll();
	player_control(keys);
	bomb_update();
	bool boss_finished = false;
	if (boss_active) {
		boss_finished = boss_update();
		if (phase == Phase::DIALOGUE) {
			return;
		}
	} else {
		enemies_update();
	}
	if (midboss_active) {
		midboss_update();
	}
	player_update();
	// Effects stay behind everything that can hit the player.
	sparks_update();
	effects.update(draw);
	items_update();
	lasers_update();
	bullets_update();
	bullets_draw();
	player_draw_dot();
	shake *= 0.9f;
	scroll_finish();

	if (phase == Phase::GAME_OVER) {
		return;
	}
	if (scroll_done && !boss_active) {
		boss_active = true;
		for (auto &enemy : enemies) {
			enemy.slot = Slot::FREE;
		}
		scroll_cycle = -1;
		music_title_frames = 0;
		dialogue_start(Dialogue::Mode::BEFORE_BOSS);
		return;
	}
	if (boss_finished) {
		boss_cleared = true;
		dialogue_start(Dialogue::Mode::AFTER_BOSS);
		return;
	}
	finish_frame();
}

void World::finish_frame() {
	stage_frame++;
	if (((stage_frame % 1800) == 1500) && (performance < performance_max())) {
		performance++;
	}
	score_update();
}

void World::step(uint8_t keys) {
	if (phase != Phase::PLAYING) {
		keys &= ~KEY_SLOW; // "any key" only means the original's
	}
	sound_started = SoundEffects::NONE;
	switch (phase) {
	case Phase::ENTERING:
		if (++phase_frame >= FADE_FRAMES) {
			phase = Phase::PLAYING;
		}
		break;
	case Phase::PLAYING:
		play_frame(keys);
		break;
	case Phase::DIALOGUE:
		if (!dialogue_update(keys)) {
			break;
		}
		if (dialogue.mode == Dialogue::Mode::BEFORE_BOSS) {
			boss_start();
			music_title_frames = 1;
			phase = Phase::PLAYING;
			finish_frame();
		} else if (dialogue.mode == Dialogue::Mode::MID_BOSS) {
			if (continues_used) {
				score_delta += 50000;
				score_add_bonus();
				boss_cleared = true;
				music = Music::NONE;
				phase = Phase::LEAVING;
				phase_frame = 0;
				palette.tone = Palette::TONE_NORMAL;
			} else {
				mima_start_form2();
				phase = Phase::PLAYING;
				finish_frame();
			}
		} else if (data.number == 4) {
			score_delta += 100000;
			score_add_bonus();
			phase = Phase::LEAVING;
			phase_frame = 0;
			palette.tone = Palette::TONE_NORMAL;
		} else {
			bonus_start();
		}
		break;
	case Phase::BONUS:
		if (!keys) {
			bonus.released = true;
		} else if (bonus.released) {
			phase = Phase::LEAVING;
			phase_frame = 0;
			palette.tone = Palette::TONE_NORMAL;
		}
		break;
	case Phase::LEAVING:
		if (++phase_frame >= FADE_FRAMES) {
			phase = Phase::FINISHED;
		}
		break;
	case Phase::FINISHED:
	case Phase::GAME_OVER:
		break;
	}
}

void World::continue_game() {
	player = {};
	player.invincible_frames = INVINCIBLE_AFTER_CONTINUE;
	player.power_overflow = 10;
	player_set_shot_level();
	continues_used++;
	score = 0;
	score_init();
	score_step = 0;
	item_big_power_override = (data.number + 2);
	bullets_clear();
	draw.truncate(0);
	palette.tone = Palette::TONE_NORMAL;
	effects.clear();
	shake = 0;
	continued = true;
	phase = Phase::ENTERING;
	phase_frame = 0;
}
