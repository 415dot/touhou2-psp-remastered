// Expected numbers were worked out by hand from the original's code. Uses a
// made-up stage, so no game files are needed.
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <memory>

#include "../src/game/world.hpp"

static int failures = 0;

static void check_equal(int actual, int expected, const char *what) {
	if (actual != expected) {
		std::printf("FAILED: %s is %d, expected %d\n", what, actual, expected);
		failures++;
	}
}

static StageMap map = {};
static StageEnemies enemies = {};
static StageText text = {};

using WorldPointer = std::unique_ptr<World>;

static WorldPointer playing(Rank rank = Rank::NORMAL) {
	const StageData data = { 0, &map, &enemies, &text };
	auto world = std::make_unique<World>(data, rank, 1, 0);
	world->phase = Phase::PLAYING;
	return world;
}

static WorldPointer moved(uint8_t keys, int frames) {
	auto world = playing();
	for (int i = 0; i < frames; i++) {
		world->step(keys);
	}
	return world;
}

static int count_bullets(const World &world) {
	int count = 0;
	for (const auto &bullet : world.bullets) {
		count += (bullet.slot == Slot::ALIVE);
	}
	return count;
}

static void test_maths() {
	check_equal(sin256(0), 0, "sine of 0");
	check_equal(sin256(0x40), 256, "sine of a quarter turn");
	check_equal(cos256(0x80), -256, "cosine of a half turn");
	check_equal(angle_towards(0, 0, 10, 0), 0x00, "angle to the right");
	check_equal(angle_towards(0, 0, 0, 10), 0x40, "angle down");
	check_equal(angle_towards(0, 0, -10, 0), 0x80, "angle to the left");
	check_equal(angle_towards(0, 0, 0, -10), 0xC0, "angle up");
	check_equal(angle_towards(0, 0, -10, -10), 0xA0, "angle up and left");
	Random random(1);
	check_equal(random.next15(), 346, "Borland's first random number for 1");
}

static void test_movement() {
	const auto left = [](uint8_t k, int n) { return moved(k, n)->player.left; };
	const auto top = [](uint8_t k, int n) { return moved(k, n)->player.top; };
	check_equal(left(KEY_LEFT, 1), (208 - 5), "left after 1 frame");
	check_equal(left(KEY_LEFT, 2), (208 - 9), "left after 2 frames");
	check_equal(left(KEY_LEFT, 3), (208 - 14), "left after 3 frames");
	check_equal(top(KEY_UP, 2), (336 - 9), "up");
	check_equal(left((KEY_UP | KEY_RIGHT), 2), (208 + 7), "diagonal x");
	check_equal(top((KEY_UP | KEY_RIGHT), 2), (336 - 7), "diagonal y");
	check_equal(left(KEY_LEFT, 200), 28, "left edge");
	check_equal(left(KEY_RIGHT, 200), 390, "right edge");
	check_equal(top(KEY_UP, 200), 16, "top edge");
	check_equal(top(KEY_DOWN, 200), 344, "bottom edge");
	check_equal(left((KEY_LEFT | KEY_RIGHT), 5), 208, "left and right");
	check_equal(top((KEY_LEFT | KEY_RIGHT | KEY_UP), 5), 336, "three directions");
	check_equal(
		moved((KEY_UP | KEY_RIGHT), 1)->player.sprite, SPRITE_PLAYER_RIGHT, "sprite"
	);
}

static void test_slow_movement() {
	const auto left = [](uint8_t k, int n) {
		return moved((k | KEY_SLOW), n)->player.left;
	};
	check_equal(left(KEY_LEFT, 4), (208 - 9), "slow, 4 frames");
	check_equal(left(KEY_LEFT, 40), (208 - 90), "half as fast as usual");
	check_equal(left((KEY_UP | KEY_LEFT), 40), (208 - 70), "slow diagonal");
	auto world = playing();
	world->player.power = 80;
	world->player_set_shot_level();
	world->step(KEY_SHOT | KEY_SLOW);
	auto usual = playing();
	usual->player.power = 80;
	usual->player_set_shot_level();
	usual->step(KEY_SHOT);
	check_equal(world->shots[4].vx, usual->shots[4].vx, "shots stay the same");
}

static void test_hit_areas() {
	// Counts where a resting bullet hits, one pixel at a time.
	const auto area = [](bool pellet, bool columns) {
		int count = 0;
		for (int i = -30; i <= 30; i++) {
			auto world = playing();
			const Player &p = world->player;
			const int half = (pellet ? 4 : 8);
			const int x = (p.center_x() - half + (columns ? i : 0));
			const int y = (p.dot_y() - half + (columns ? 0 : i));
			world->bullets[0] = {
				Slot::ALIVE, pellet, SPRITE_BULLET_BEIGE, int16_t(x * 16),
				int16_t(y * 16), 0, 0
			};
			world->bullets_update();
			count += world->player.hit;
		}
		return count;
	};
	check_equal(area(true, true), 7, "width that a pellet hits");
	check_equal(area(true, false), 7, "height that a pellet hits");
	check_equal(area(false, true), 15, "width that a bullet hits");
	check_equal(area(false, false), 15, "height that a bullet hits");
}

static void test_late_bomb() {
	const auto bomb_after = [](int frames, int bombs) {
		auto world = playing();
		world->player.bombs = bombs;
		world->player.hit = true;
		for (int i = 0; i < frames; i++) {
			world->step(KEY_LEFT);
		}
		check_equal(world->player.left, 208, "can't move after a hit");
		for (int i = 0; i < 40; i++) {
			world->step(KEY_BOMB);
		}
		return world;
	};
	for (const int frames : { 0, 1, Player::LATE_BOMB_FRAMES }) {
		const auto world = bomb_after(frames, 3);
		check_equal(world->stage_misses, 0, "saved by a late bomb");
		check_equal(world->player.bombs, 2, "the bomb is used up");
	}
	const auto late = bomb_after((Player::LATE_BOMB_FRAMES + 1), 3);
	check_equal(late->stage_misses, 1, "too late for a bomb");
	check_equal(bomb_after(2, 0)->stage_misses, 1, "no bomb left");
}

static void test_movement_data() {
	auto world = playing();
	world->pellets_add(200, 100, 0x40, BULLETS_1, 32);
	world->step(KEY_LEFT);
	bool pellet = false;
	bool player = false;
	for (const DrawCommand &c : world->draw) {
		pellet |= ((c.kind == DrawCommand::SMALL) && (c.dy == 32));
		player |= ((c.kind == DrawCommand::SPRITE) && (c.dx == (-5 * 16)));
	}
	check_equal(pellet, true, "a pellet knows its movement");
	check_equal(player, true, "so does the player");
	// Nothing may cover bullets except for the dot.
	const DrawCommand *last = (world->draw.end() - 1);
	check_equal(int(last->kind), int(DrawCommand::TINT), "the dot is on top");
	check_equal(
		int(last[-3].kind), int(DrawCommand::SMALL), "bullets are right below"
	);
}

static void test_scrolling() {
	auto world = playing();
	int frames = 0;
	while (!world->scroll_done && (frames < 100000)) {
		world->player.invincible_frames = 100;
		world->step(0);
		frames++;
		if (frames == 1) check_equal(world->scroll_line, 399, "scroll, frame 1");
		if (frames == 4) check_equal(world->scroll_line, 399, "scroll, frame 4");
		if (frames == 5) check_equal(world->scroll_line, 398, "scroll, frame 5");
		if (frames == 29) check_equal(world->progress, 1, "progress after 8 pixels");
	}
	check_equal(frames, ((2176 * 4) + 1), "frames until the boss");
	check_equal(world->progress, (2176 / 8), "progress at the boss");
	check_equal(int(world->phase), int(Phase::DIALOGUE), "dialogue starts");
}

static void test_shots() {
	auto world = playing();
	world->step(KEY_SHOT);
	const Shot &shot = world->shots[0];
	check_equal(int(shot.slot), int(Slot::ALIVE), "shot");
	check_equal(shot.x, ((208 + 8) * 16), "shot x");
	check_equal(shot.y, (((336 + 32) * 16) - 192), "shot y after its first frame");
	check_equal(world->hits(200, 300, 32, 96), 6, "damage on the lowest level");
	check_equal(world->hits(200, 300, 32, 96), 0, "a shot only hits once");

	world = playing();
	world->player.power = 80;
	world->player_set_shot_level();
	check_equal(world->player.shot_level, 9, "highest level");
	world->step(KEY_SHOT);
	int count = 0;
	for (const auto &s : world->shots) {
		count += (s.slot == Slot::ALIVE);
	}
	check_equal(count, 6, "shots on the highest level");
}

static void test_bullets() {
	auto world = playing();
	world->pellets_add(200, 100, 0x40, BULLETS_1, 32);
	check_equal(world->bullets[0].vy, 32, "speed on Normal");
	check_equal(count_bullets(*world), 1, "one bullet");
	world->pellets_add(200, 100, 0, BULLETS_16_RING, 32);
	check_equal(count_bullets(*world), 17, "ring of 16");

	world = playing();
	world->pellets_add(200, 100, 0x40, BULLETS_4_WIDE, 160);
	const int angles[] = { (0x40 + 15), (0x40 - 15), (0x40 + 45), (0x40 - 45) };
	for (int i = 0; i < 4; i++) {
		check_equal(world->bullets[i].vx, polar(angles[i], 160).x, "spread");
	}

	world = playing(Rank::EASY);
	world->pellets_add(200, 100, 0x40, BULLETS_1, 32);
	check_equal(world->bullets[0].vy, 22, "speed on Easy");
	world = playing(Rank::HARD);
	world->pellets_add(200, 100, 0x40, BULLETS_1, 40);
	check_equal(count_bullets(*world), 2, "a slower copy on Hard");
	check_equal(world->bullets[1].vy, 20, "speed of the slower copy");

	world = playing();
	world->performance = 12;
	world->pellets_add(200, 100, 0x40, BULLETS_1, 32);
	check_equal(world->bullets[0].vy, 40, "speed for a good player");
}

static void test_bullet_motions() {
	auto world = playing();
	// Starts at rest, left of and above the player.
	world->bullets[0] = {
		Slot::ALIVE, false, SPRITE_BULLET_CURSE, (100 * 16), (100 * 16), 0, 0,
		MOTION_CHASE, 0
	};
	world->bullets_update();
	world->bullets_update();
	check_equal(world->bullets[0].vx, 2, "chases to the right");
	check_equal(world->bullets[0].vy, 2, "chases down");

	world = playing();
	world->bullet_turns_max = 2;
	world->player.invincible_frames = 255;
	world->bullets_add(200, 100, 0x40, MOTION_BOUNCE, 64, SPRITE_BALL_RED);
	check_equal(count_bullets(*world), 1, "one ball");
	int turns = 0;
	int vy = world->bullets[0].vy;
	for (int i = 0; (i < 2000) && (world->bullets[0].slot == Slot::ALIVE); i++) {
		world->bullets_update();
		turns += ((world->bullets[0].vy < 0) != (vy < 0));
		vy = world->bullets[0].vy;
	}
	check_equal(turns, 3, "times that it bounces");
	check_equal((world->bullets[0].slot == Slot::ALIVE), false, "leaves at last");

	// Decelerate then turn aimed: halves every 8th stage frame, then re-aims.
	world = playing();
	world->bullet_turns_max = 1;
	world->bullets_add(200, 100, 0x40, MOTION_DECELERATE_TURN, 32, SPRITE_BULLET_GREEN);
	check_equal(world->bullets[0].vy, 32, "decelerate starts moving down");
	world->stage_frame = 8;
	world->bullets_update();
	check_equal(world->bullets[0].vy, 16, "decelerate halves on frame 8");
	for (int i = 0; i < 6; i++) {
		world->bullets_update();
	}
	check_equal(world->bullets[0].motion, 0, "decelerate clears motion after turning");

	// Gravity: accelerates down and ignores rank/performance speed tuning.
	world = playing(Rank::EASY);
	world->performance = 12;
	world->bullets_add(200, 100, 0x00, MOTION_GRAVITY, 32, SPRITE_BULLET_GREEN);
	check_equal(world->bullets[0].vx, 32, "gravity ignores speed tuning");
	world->bullets_update();
	check_equal(world->bullets[0].vy, 1, "gravity adds downward velocity");

	// Stack multiplier controls extra layers on Hard and Lunatic.
	world = playing(Rank::HARD);
	world->bullets_set_stack_multiplier(0);
	world->pellets_add(200, 100, 0x40, BULLETS_1, 40);
	check_equal(count_bullets(*world), 1, "stack 0 disables extra Hard layer");
	world->bullets_set_stack_multiplier(1);
	world->pellets_add(200, 100, 0x40, BULLETS_1, 40);
	check_equal(count_bullets(*world), 3, "stack 1 re-enables extra Hard layer");

	// Drift angle and speed turns the bullet each frame until drift_frames.
	world = playing();
	world->bullet_drift_angle = 4;
	world->bullet_drift_speed = 2;
	world->bullet_drift_frames = 2;
	world->bullets_add(200, 100, 0x40, MOTION_DRIFT_ANGLE_AND_SPEED, 32, SPRITE_BULLET_STAR);
	world->bullets_update();
	check_equal(world->bullets[0].angle, 0x44, "drift angle increments");
	check_equal(world->bullets[0].speed, 34, "drift speed increments");
	world->bullets_update();
	world->bullets_update();
	check_equal(world->bullets[0].motion, 0, "drift clears after drift_frames");

	// Drift angle chase adjusts angle and chases the player.
	world = playing();
	world->bullet_drift_angle = 2;
	world->bullet_drift_speed = 3;
	world->bullet_drift_frames = 1;
	world->bullets_add(100, 100, 0x00, MOTION_DRIFT_ANGLE_CHASE, 32, SPRITE_BULLET_STAR);
	world->bullets_update();
	check_equal(world->bullets[0].angle, 0x02, "drift chase increments angle");
	check_equal((world->bullets[0].vx > polar(0x02, 32).x), true, "drift chase pulls toward player");
	world->bullets_update();
	check_equal(world->bullets[0].motion, 0, "drift chase clears after drift_frames");
}

static void test_stage4_scroll_and_dialogue() {
	const StageData stage4 = { 3, &map, &enemies, &text };
	auto world = std::make_unique<World>(stage4, Rank::NORMAL, 1, 0);
	world->phase = Phase::PLAYING;
	world->scroll();
	world->scroll_finish();
	check_equal(world->scrolled, 2, "stage 4 scrolls 2 pixels per frame");
	check_equal(world->scroll_line, 398, "stage 4 scroll_line after frame 1");
	for (int i = 0; i < 3; i++) {
		world->scroll();
		world->scroll_finish();
	}
	check_equal(world->progress, 1, "stage 4 advances progress every 4 frames");

	// Post-boss branching without continues skips boxes 39..46.
	world->continues_used = 0;
	world->dialogue_start(Dialogue::Mode::AFTER_BOSS);
	world->dialogue.part = Dialogue::Part::PRESS;
	world->dialogue.box = 38;
	world->dialogue_update(KEY_SHOT);
	check_equal(world->dialogue.box, 47, "no continues skips to box 47");

	// With continues, box 42 formats continues_used into line 0.
	world->continues_used = 3;
	world->dialogue_start(Dialogue::Mode::AFTER_BOSS);
	check_equal(world->dialogue.sequence_end, 47, "continued ends at box 47");
	world->dialogue.box = 42;
	char line[sizeof(StageText::title)];
	world->dialogue_line(0, line, sizeof(line));
	check_equal(std::strcmp(line, "3 times already!!"), 0, "formats continue count");
}

static void test_stage3_sky() {
	const StageData stage3 = { 2, &map, &enemies, &text };
	auto world = std::make_unique<World>(stage3, Rank::NORMAL, 1, 0);
	world->phase = Phase::PLAYING;
	for (int i = 0; i < 0xA8; i++) {
		world->stage3_sky_update();
	}
	check_equal(world->sound_started, SoundEffects::NONE, "sky sound queued");
	world->stage3_sky_update();
	check_equal(world->slowdown, 3, "sky flash slows down");
	for (int i = 0; i < 0x20; i++) {
		world->stage3_sky_update();
	}
	check_equal(world->slowdown, 1, "sky restores normal speed");
	check_equal(world->palette.tone, Palette::TONE_NORMAL, "sky restores tone");
}

static void test_next_stage() {
	auto world = playing(Rank::HARD);
	world->player.lives = 1;
	world->player.bombs = 4;
	world->player.power = 40;
	world->player.left = 50;
	world->score = 123456;
	world->continues_used = 2;
	world->stage_misses = 3;
	const StageData second = { 1, &map, &enemies, &text };
	const World next(second, 5, *world);
	check_equal(next.data.number, 1, "stage");
	check_equal(int(next.rank), int(Rank::HARD), "difficulty in the next stage");
	check_equal(next.player.lives, 1, "lives in the next stage");
	check_equal(next.player.bombs, 4, "bombs in the next stage");
	check_equal(next.player.power, 40, "power in the next stage");
	check_equal(next.score, 123456, "score in the next stage");
	check_equal(next.continues_used, 2, "continues in the next stage");
	check_equal(next.stage_misses, 0, "misses in the next stage");
	check_equal(next.player.left, 208, "place in the next stage");
}

static void test_miss() {
	auto world = playing();
	world->player.power = 40;
	world->player_set_shot_level();
	world->player.hit = true;
	// Being hit in one frame counts in the next one.
	int frames = 0;
	while (world->player.hit && (frames < 1000)) {
		world->step(0);
		frames++;
		if (frames == (24 + 8)) {
			check_equal(world->player.power, 32, "power after a miss");
			int items = 0;
			for (const auto &item : world->items) {
				items += (item.slot == Slot::ALIVE);
			}
			check_equal(items, 5, "items after a miss");
		}
	}
	check_equal(frames, (68 + 8), "frames of a miss");
	check_equal(world->player.lives, 1, "lives after a miss");
	check_equal(world->player.bombs, 3, "bombs after a miss");
	check_equal(world->player.top, 318, "position after a miss");
	check_equal(world->stage_misses, 1, "counted misses");

	world->player.lives = 0;
	world->player.invincible_frames = 0;
	world->player.hit = true;
	for (int i = 0; i < (30 + 8); i++) {
		world->step(0);
	}
	check_equal(int(world->phase), int(Phase::GAME_OVER), "game over");
	world->continue_game();
	check_equal(world->player.lives, 2, "lives after continuing");
	check_equal(int(world->phase), int(Phase::ENTERING), "goes on");
}

static void test_bomb() {
	auto world = playing();
	world->pellets_add(200, 100, 0x40, BULLETS_1, 32);
	int frames = 0;
	do {
		world->step(KEY_BOMB);
		frames++;
		if (frames == 1) check_equal(count_bullets(*world), 0, "bullets cleared");
	} while (world->bomb.active && (frames < 1000));
	check_equal(frames, (34 + 156), "frames of a bomb");
	check_equal(world->player.bombs, 2, "bombs left");
	check_equal(world->palette.tone, 100, "brightness after a bomb");
	check_equal(world->slowdown, 1, "speed after a bomb");
}

static void test_items_and_score() {
	auto world = playing();
	world->score_delta = 3200;
	world->score_update();
	check_equal(world->score, 100, "first part of the score");
	for (int i = 0; i < 31; i++) {
		world->score_update();
	}
	check_equal(world->score, 3200, "whole score");
	world->score = 99999;
	world->score_delta = 32;
	world->score_update();
	check_equal(world->player.lives, 3, "extra life");

	Item item = { Slot::ALIVE, ItemType::POINT, 100, 0, 0, 0 };
	world->score_delta = 0;
	world->item_collect(item, 64);
	check_equal(world->score_delta, 5120, "point item at the top");
	world->score_delta = 0;
	world->item_collect(item, 100);
	check_equal(world->score_delta, 2100, "point item further down");
}

static void test_enemies() {
	// One enemy in column 10 that moves down 2 pixels per frame for 3 frames,
	// fires, then leaves.
	enemies.template_count = 1;
	enemies.wave_count = 1;
	EnemyTemplate &t = enemies.templates[0];
	t = {};
	t.spawn_top = 64;
	t.sprite = 18;
	t.hp = 10;
	t.score_low = 100;
	t.drop = (2 + int(ItemType::BOMB));
	const uint8_t script[] = { 0x01, 3, 0, 2, 0x25, 0x20, 40, 0x21, 0x40, 0x10 };
	std::memcpy(t.script, script, sizeof(script));
	enemies.waves[0].progress = 1;
	std::memset(enemies.waves[0].templates, 0xFF, 48);
	enemies.waves[0].templates[9] = 0;

	auto world = playing();
	const Enemy *enemy = &world->enemies[0];
	for (int i = 0; i < 29; i++) {
		world->step(0);
	}
	check_equal(int(enemy->slot), int(Slot::FREE), "not there yet");
	world->step(0);
	check_equal(enemy->x, 96, "enemy x");
	check_equal(enemy->y, 66, "enemy y");
	world->step(0);
	world->step(0);
	check_equal(enemy->y, 70, "enemy y after 3 frames");
	world->step(0);
	check_equal(count_bullets(*world), 1, "enemy fires");
	check_equal(int(enemy->slot), int(Slot::REMOVED), "enemy leaves");

	world = playing();
	enemy = &world->enemies[0];
	for (int i = 0; i < 30; i++) {
		world->step(0);
	}
	Shot &shot = world->shots[0];
	shot = { Slot::ALIVE, 0, 52, 0, false, int16_t(100 * 16), int16_t(80 * 16), 0, 0 };
	world->step(0);
	check_equal(enemy->damage, 6, "enemy damage");
	shot = { Slot::ALIVE, 0, 52, 0, false, int16_t(100 * 16), int16_t(80 * 16), 0, 0 };
	world->step(0);
	check_equal(enemy->killed, true, "enemy is killed");
	check_equal(int(world->items[0].type), int(ItemType::BOMB), "dropped item");
	enemies = {};
}

static void test_sounds() {
	SoundEffects sounds;
	sounds.play(SOUND_ENEMY_KILLED);
	sounds.play(SOUND_ENEMY_HIT);
	check_equal(sounds.update(), SOUND_ENEMY_KILLED, "more important sound");
	check_equal(sounds.update(), SoundEffects::NONE, "started only once");
	sounds.play(SOUND_BOMB);
	check_equal(sounds.update(), SoundEffects::NONE, "less important sound");
	sounds.play(SOUND_MISS);
	check_equal(sounds.update(), SOUND_MISS, "interrupting sound");
}

static void test_stage5_mima_and_bounce() {
	// MOTION_BOUNCE_TOP_BOTTOM bounces vertically and ignores left/right edges.
	auto world = playing();
	world->bullet_turns_max = 1;
	world->bullets[0] = {
		Slot::ALIVE, false, SPRITE_BULLET_STAR,
		int16_t(100 * 16), int16_t(20 * 16), 0, int16_t(-4 * 16),
		MOTION_BOUNCE_TOP_BOTTOM, 0, 0, 64
	};
	world->bullets_update();
	check_equal((world->bullets[0].vy > 0), 1, "bounce_top_bottom flips vy at top");
	check_equal(world->bullets[0].turns, 1, "bounce_top_bottom counts turn");

	world->bullets[0] = {
		Slot::ALIVE, false, SPRITE_BULLET_STAR,
		int16_t(30 * 16), int16_t(180 * 16), int16_t(-4 * 16), 0,
		MOTION_BOUNCE_TOP_BOTTOM, 0, 0, 64
	};
	world->bullets_update();
	check_equal((world->bullets[0].vx < 0), 1, "bounce_top_bottom ignores left edge");
	check_equal(world->bullets[0].turns, 0, "bounce_top_bottom no horizontal turn");

	// Stage 5 has no midboss.
	const StageData stage5 = { 4, &map, &enemies, &text };
	auto mima = std::make_unique<World>(stage5, Rank::NORMAL, 1, 0);
	check_equal(mima->midboss_progress, -1, "stage 5 has no midboss");

	// Pre-boss without continues skips boxes 4..25 and appears at box 43.
	mima->continues_used = 0;
	mima->dialogue_start(Dialogue::Mode::BEFORE_BOSS);
	check_equal(int(mima->sprite_bank), int(SpriteBank::MIMA_SEAL), "stage 5 starts sealed");
	mima->dialogue.part = Dialogue::Part::PRESS;
	mima->dialogue.box = 3;
	mima->dialogue_update(KEY_SHOT);
	check_equal(mima->dialogue.box, 26, "stage 5 no continues skips to 26");
	mima->dialogue.part = Dialogue::Part::PRESS;
	mima->dialogue.box = 42;
	mima->dialogue_update(KEY_SHOT);
	check_equal(int(mima->dialogue.part), int(Dialogue::Part::BOSS_APPEARS), "stage 5 box 43 appears");
	for (int i = 0; i < 40; i++) {
		mima->dialogue_update(0);
	}
	check_equal(int(mima->sprite_bank), int(SpriteBank::MIMA_1), "stage 5 switches to MIMA_1");
	check_equal(int(mima->music), int(Music::BOSS), "stage 5 starts boss music");

	// Pre-boss with continues skips boxes 26..42 straight to box 43 appear.
	mima->continues_used = 1;
	mima->dialogue_start(Dialogue::Mode::BEFORE_BOSS);
	mima->dialogue.part = Dialogue::Part::PRESS;
	mima->dialogue.box = 25;
	mima->dialogue_update(KEY_SHOT);
	check_equal(mima->dialogue.box, 43, "stage 5 continued jumps to 43");
	check_equal(int(mima->dialogue.part), int(Dialogue::Part::BOSS_APPEARS), "stage 5 continued appears");

	// Form 1 defeat with continues: boxes 44..48, +50000 score, finishes without BONUS.
	mima->score = 0;
	mima->score_init();
	mima->continues_used = 2;
	mima->dialogue_start(Dialogue::Mode::MID_BOSS);
	check_equal(mima->dialogue.box, 44, "form 1 continued starts at 44");
	check_equal(mima->dialogue.sequence_end, 49, "form 1 continued ends at 49");
	mima->dialogue.box = 48;
	mima->dialogue.part = Dialogue::Part::SLIDE_OUT;
	mima->dialogue.box_left = (PLAYFIELD_LEFT - PLAYFIELD_W);
	mima->step(0);
	check_equal(int(mima->phase), int(Phase::LEAVING), "form 1 continued skips bonus");
	check_equal(int(mima->score), 50000, "form 1 continued awards 50000");

	// Form 1 defeat without continues: boxes 49..52, switches to Form 2 (MIMA_2, phase 9).
	mima = std::make_unique<World>(stage5, Rank::NORMAL, 1, 0);
	mima->continues_used = 0;
	mima->dialogue_start(Dialogue::Mode::MID_BOSS);
	check_equal(mima->dialogue.box, 49, "form 1 no continue starts at 49");
	check_equal(mima->dialogue.sequence_end, 53, "form 1 no continue ends at 53");
	mima->dialogue.box = 52;
	mima->dialogue.part = Dialogue::Part::SLIDE_OUT;
	mima->dialogue.box_left = (PLAYFIELD_LEFT - PLAYFIELD_W);
	mima->step(0);
	check_equal(int(mima->phase), int(Phase::PLAYING), "form 1 no continue resumes play");
	check_equal(int(mima->sprite_bank), int(SpriteBank::MIMA_2), "form 2 loads MIMA_2");
	check_equal(mima->mima.phase, 9, "form 2 enters phase 9");

	// Form 2 defeat: boxes 53..56 with flashes, +100000 score, finishes without BONUS.
	mima->score = 0;
	mima->score_init();
	mima->dialogue_start(Dialogue::Mode::AFTER_BOSS);
	check_equal(mima->dialogue.box, 53, "form 2 post-boss starts at 53");
	check_equal(mima->dialogue.sequence_end, 57, "form 2 post-boss ends at 57");
	mima->dialogue.part = Dialogue::Part::PRESS;
	mima->dialogue.box = 53;
	mima->dialogue_update(KEY_SHOT);
	check_equal(int(mima->dialogue.part), int(Dialogue::Part::FLASH), "post-boss flashes after box 53");
	for (int i = 0; i < 60; i++) {
		mima->dialogue_update(0);
	}
	check_equal(mima->palette.tone, Palette::TONE_NORMAL, "flash restores tone");
	mima->dialogue.box = 56;
	mima->dialogue.part = Dialogue::Part::SLIDE_OUT;
	mima->dialogue.box_left = (PLAYFIELD_LEFT - PLAYFIELD_W);
	mima->step(0);
	check_equal(int(mima->phase), int(Phase::LEAVING), "form 2 post-boss skips bonus");
	check_equal(int(mima->score), 100000, "form 2 awards 100000");
}

static void test_skill_calculation() {
	auto world = playing(Rank::NORMAL);
	check_equal(world->calculate_skill(), 80, "normal perfect without items");

	world->rank = Rank::LUNATIC;
	world->item_skill = 30;
	check_equal(world->calculate_skill(), 100, "skill clamps at 100");

	world->rank = Rank::EASY;
	world->continues_used = 2;
	world->total_misses = 3;
	world->total_bombs = 4;
	world->item_skill = -5; // clamps to 0
	check_equal(world->calculate_skill(), (0 + 4 + 37 + 0), "easy with penalties");

	world->continues_used = 5;
	world->total_misses = 20;
	world->total_bombs = 20;
	world->item_skill = 0;
	check_equal(world->calculate_skill(), 0, "skill clamps at 0");

	// Item skill accumulation: 32 collect_skill -> +1 item_skill.
	world = playing(Rank::NORMAL);
	for (int i = 0; i < 4; i++) {
		world->items[0] = { Slot::ALIVE, ItemType::POINT, 100, 0, 0, 0 };
		world->item_collect(world->items[0], (PLAYFIELD_TOP + 16));
	}
	check_equal(world->item_skill, 1, "four high point items add 1 item_skill");

	// Dropping 16 items subtracts 1 item_skill.
	for (int i = 0; i < 16; i++) {
		world->items[0] = {
			Slot::ALIVE, ItemType::POWER, 100, int16_t(PLAYFIELD_BOTTOM * 16), 0, 16
		};
		world->items_update();
	}
	check_equal(world->item_skill, 0, "16 dropped items subtract 1 item_skill");

	// Carry-over between stages.
	world->total_misses = 2;
	world->total_bombs = 3;
	world->item_skill = 7;
	world->collect_skill = 12;
	world->item_drop_cycle = 5;
	world->shottype = 2;
	const StageData next_stage = { 1, &map, &enemies, &text };
	auto next = std::make_unique<World>(next_stage, 2, *world);
	check_equal(next->total_misses, 2, "carries total_misses");
	check_equal(next->total_bombs, 3, "carries total_bombs");
	check_equal(next->item_skill, 7, "carries item_skill");
	check_equal(next->collect_skill, 12, "carries collect_skill");
	check_equal(next->item_drop_cycle, 5, "carries item_drop_cycle");
	check_equal(next->shottype, 2, "carries shottype");

	// Verdict title index thresholds including special 77 ("Vanilla Harmony!").
	check_equal(World::verdict_title_index(100), 0, "verdict 100");
	check_equal(World::verdict_title_index(90), 1, "verdict 90");
	check_equal(World::verdict_title_index(80), 2, "verdict 80");
	check_equal(World::verdict_title_index(77), 3, "verdict 77");
	check_equal(World::verdict_title_index(76), 4, "verdict 76");
	check_equal(World::verdict_title_index(60), 5, "verdict 60");
	check_equal(World::verdict_title_index(50), 6, "verdict 50");
	check_equal(World::verdict_title_index(40), 7, "verdict 40");
	check_equal(World::verdict_title_index(30), 8, "verdict 30");
	check_equal(World::verdict_title_index(20), 9, "verdict 20");
	check_equal(World::verdict_title_index(10), 10, "verdict 10");
	check_equal(World::verdict_title_index(9), 11, "verdict 9");
}

static void test_shottypes_and_bombs() {
	// Per-shottype movement speeds (Type A: 4.5, Type B: 4, Type C: 3).
	const StageData data = { 0, &map, &enemies, &text };
	const auto move_dx = [&](int shottype, uint8_t keys, int frames) {
		auto w = std::make_unique<World>(data, Rank::NORMAL, 1, 0, shottype);
		w->phase = Phase::PLAYING;
		const int start = w->player.left;
		for (int i = 0; i < frames; i++) {
			w->step(keys);
		}
		return (w->player.left - start);
	};
	check_equal(move_dx(1, KEY_RIGHT, 10), 40, "shot B aligned speed 4");
	check_equal(move_dx(1, (KEY_RIGHT | KEY_SLOW), 10), 20, "shot B slow speed 2");
	check_equal(move_dx(2, KEY_RIGHT, 10), 30, "shot C aligned speed 3");
	check_equal(move_dx(2, (KEY_RIGHT | KEY_SLOW), 10), 15, "shot C slow speed 1.5");

	// Shot B spawns main + option shots at level >= 2 and homes at level 9.
	auto wb = std::make_unique<World>(data, Rank::NORMAL, 1, 0, 1);
	wb->phase = Phase::PLAYING;
	wb->player.power = 80;
	wb->player_set_shot_level();
	wb->homing_x = 320;
	wb->homing_y = 100;
	wb->shots_add(0x34, 0x37);
	int b_main = 0;
	int b_opt = 0;
	bool b_homing_right = false;
	for (const auto &s : wb->shots) {
		if (s.slot != Slot::ALIVE) {
			continue;
		}
		if (s.option) {
			b_opt++;
		} else {
			b_main++;
			if ((s.sprite == 0x32) && (s.vx > 0)) {
				b_homing_right = true;
			}
		}
	}
	check_equal(b_main, 4, "shot B level 9 main count");
	check_equal(b_opt, 6, "shot B level 9 option count");
	check_equal(b_homing_right ? 1 : 0, 1, "shot B level 9 aims at homing target");
	check_equal(wb->option_shots_active, 1, "shot B sets option_shots_active");

	// Option shots accelerate upward for B and deal multi-frame damage.
	wb->shots[10] = {
		Slot::ALIVE, 1, 0x37, 0, true, int16_t(100 * 16), int16_t(100 * 16), 0, -4
	};
	wb->shots_update();
	check_equal(wb->shots[10].vy, -8, "shot B option accelerates upward");
	const int dmg1 = wb->hits(96, 96, 32, 32);
	check_equal((dmg1 > 0) ? 1 : 0, 1, "shot B option hits");
	check_equal(wb->shots[10].hit, 2, "shot B option shifts to lingering hit");

	// Shot C spawns large rockets (0x7C) and level 9 piercing red lasers (0x31).
	auto wc = std::make_unique<World>(data, Rank::NORMAL, 1, 0, 2);
	wc->phase = Phase::PLAYING;
	wc->player.power = 80;
	wc->player_set_shot_level();
	wc->shot_c_cycle = 2; // increments to 3 (% 3 == 0)
	wc->shots_add(0x7D, 0x3B);
	int c_large = 0;
	int c_laser = 0;
	for (const auto &s : wc->shots) {
		if ((s.slot == Slot::ALIVE) && !s.option) {
			c_large += (s.sprite == 0x7C);
			c_laser += (s.sprite == 0x31);
		}
	}
	check_equal(c_large, 1, "shot C level 9 fires 0x7C rocket");
	check_equal(c_laser, 4, "shot C level 9 fires 4 piercing lasers");
	// Laser (sprite 0x31 < 50) pierces through targets without setting hit.
	wc->shots[1] = {
		Slot::ALIVE, 0, 0x31, 0, false, int16_t(100 * 16), int16_t(100 * 16), 0, -16
	};
	wc->hits(96, 96, 32, 32);
	check_equal(wc->shots[1].hit, 0, "shot C laser pierces");

	// Bomb B & C durations, picture indices, slowdown, and tone cleanup.
	for (const int st : { 1, 2 }) {
		auto w = std::make_unique<World>(data, Rank::NORMAL, 1, 0, st);
		w->phase = Phase::PLAYING;
		w->player.bombs = 1;
		w->bomb_start();
		bool saw_pic = false;
		int frames = 0;
		while (w->bomb.active && (frames < 300)) {
			w->draw.truncate(0);
			w->bomb_update();
			for (const auto &cmd : w->draw) {
				if ((cmd.kind == DrawCommand::BOMB_PICTURE) && (cmd.value == st)) {
					saw_pic = true;
				}
			}
			frames++;
		}
		check_equal(w->bomb.active ? 1 : 0, 0, "bomb finishes");
		check_equal(saw_pic ? 1 : 0, 1, "bomb draws its own picture");
		check_equal(w->slowdown, 1, "bomb restores slowdown");
		check_equal(w->palette.tone, Palette::TONE_NORMAL, "bomb restores tone");
	}
}

static void test_extra_stage() {
	StageData extra = { 5, &map, &enemies, &text };
	auto w = std::make_unique<World>(extra, Rank::EXTRA, 1, 0, 0);
	check_equal(w->player.lives, 2, "extra starts with 2 lives");
	check_equal(w->player.bombs, 1, "extra starts with 1 bomb");
	check_equal(w->bullet_stack, 0, "extra has no bullet stack");
	w->bullets_set_stack_multiplier(2);
	check_equal(w->bullet_stack, 0, "extra bullet stack stays 0");
	check_equal(STAGE_RULES[5].midboss_progress, 0xC8, "extra midboss progress");
	check_equal(STAGE_RULES[5].scroll_speed, 1, "extra scroll speed");
	check_equal(STAGE_RULES[5].scroll_interval, 2, "extra scroll interval");

	// Enemy fire interval is not halved on Extra.
	enemies.template_count = 1;
	enemies.templates[0] = {};
	enemies.templates[0].hp = 100;
	enemies.templates[0].fire_frames = 20;
	w->enemies[0] = {};
	w->enemies[0].slot = Slot::ALIVE;
	w->enemies[0].kind = 0;
	w->enemies[0].x = 200;
	w->enemies[0].y = 100;
	w->enemies[0].age = 10;
	w->bullets_clear();
	w->free_removed();
	w->enemies_update();
	int fired = 0;
	for (const auto &b : w->bullets) {
		fired += (b.slot == Slot::ALIVE);
	}
	check_equal(fired, 0, "extra does not halve enemy fire interval");
	enemies.template_count = 0;

	// Item points get x8 multiplier on Extra.
	w->score = 0;
	w->score_delta = 0;
	Item pt = { Slot::ALIVE, ItemType::POINT, 100, 100, 0, 0 };
	w->item_collect(pt, 100);
	check_equal(int(w->score_delta), 16800, "extra item multiplier x8");

	// Respawning on Extra resets bombs to 1 (3 on last life).
	w->player.lives = 2;
	w->player.bombs = 0;
	w->player.hit = true;
	w->player.missing = true;
	w->player.miss_frame = 42;
	w->player_miss_update();
	check_equal(w->player.bombs, 1, "extra respawn restores 1 bomb");
	w->player.lives = 1;
	w->player.bombs = 0;
	w->player.miss_frame = 42;
	w->player_miss_update();
	check_equal(w->player.bombs, 3, "extra last life respawn gives 3 bombs");

	// Extra midboss spawns tile waves and finishes cleanly after 420 frames.
	auto wm = std::make_unique<World>(extra, Rank::EXTRA, 1, 0, 0);
	wm->midboss_active = true;
	int spawned_tiles = 0;
	for (int f = 0; f < 425 && wm->midboss_active; f++) {
		wm->stage6_midboss_update();
		for (const auto &t : wm->midbossx.tiles) {
			if (t.state != 0) {
				spawned_tiles++;
			}
		}
	}
	check_equal(wm->midboss_active ? 1 : 0, 0, "extra midboss ends after 420f");
	check_equal((spawned_tiles > 0) ? 1 : 0, 1, "extra midboss spawns tile waves");

	// Evil Eye Sigma blasts, phase transitions, defeat, death beam, and Extra Clear bonus.
	auto ws = std::make_unique<World>(extra, Rank::EXTRA, 1, 0, 0);
	ws->boss_active = true;
	ws->sigma_start();
	check_equal(ws->hide_tiles ? 1 : 0, 1, "sigma hides tiles");
	check_equal(int(ws->sprite_bank), int(SpriteBank::SIGMA), "sigma sprite bank");

	// Blast lifecycle: 1 -> 2 -> 3 -> 4 -> 0.
	check_equal(ws->sigma_blast_add(200, 200, 48) ? 1 : 0, 0, "sigma blast added");
	int seen_states = 0;
	for (int f = 0; f < 220; f++) {
		ws->sigma_blasts_trigger();
		ws->sigma_blasts_update();
		seen_states |= (1 << ws->sigma.blasts[0].state);
		ws->stage_frame++;
	}
	check_equal((seen_states & (1 << 1)) != 0, 1, "sigma blast charging");
	check_equal((seen_states & (1 << 3)) != 0, 1, "sigma blast lethal sphere");
	check_equal((seen_states & (1 << 4)) != 0, 1, "sigma blast dissipating");
	check_equal(ws->sigma.blasts[0].state, 0, "sigma blast freed");

	// Phase 9 defeat (+300000 score) and 224-frame death beam.
	ws->sigma.phase = 9;
	ws->boss.damage = 1300;
	ws->score_delta = 0;
	bool done = ws->sigma_update();
	check_equal(ws->boss.defeated ? 1 : 0, 1, "sigma defeated at 1300 in phase 9");
	check_equal(int(ws->score_delta), 300000, "sigma defeat grants +300000");
	int beam_frames = 0;
	while (!done && (beam_frames < 260)) {
		done = ws->sigma_update();
		beam_frames++;
	}
	check_equal(done ? 1 : 0, 1, "sigma death beam finishes");
	check_equal(ws->slowdown, 1, "sigma restores slowdown");

	// Extra Clear bonus calculation.
	ws->stage_misses = 2;
	ws->stage_bombs = 1;
	ws->sigma.fight_frames = 1234;
	ws->point_items = 10;
	ws->bonus_start();
	check_equal(ws->bonus.is_extra ? 1 : 0, 1, "extra bonus flag set");
	check_equal(ws->bonus.row_count, 4, "extra bonus has 4 rows");
	check_equal(ws->bonus.rows[0], 10000, "extra bonus row 0");
	check_equal(ws->bonus.rows[1], 12000, "extra bonus row 1");
	check_equal(ws->bonus.rows[2], 16000, "extra bonus row 2");
	check_equal(ws->bonus.rows[3], 18760, "extra bonus row 3 rounded to 10");
	check_equal(ws->bonus.total, 567600, "extra bonus total");
}

// Meira's line: every piece starts where the one before it ended, and no piece
// bursts before an older one, so the line never has a gap.
static void test_meira_line() {
	const StageData stage2 = { 1, &map, &enemies, &text };
	for (const int attack : { 1, 2, 5 }) {
		auto w = std::make_unique<World>(stage2, Rank::NORMAL, 1, 0, 0);
		w->phase = Phase::PLAYING;
		w->boss_active = true;
		w->meira_start();
		w->boss.y += ((attack == 1) ? 240 : 0);
		w->meira.phase = (attack / 4);
		w->meira.attack = (attack % 4);
		w->boss.frame = 0;
		int pieces = 0, gaps = 0, early = 0;
		int last_x = 0, last_y = 0, last_wait = 0;
		const Slash *last = nullptr;
		for (int f = 0; f < 400; f++) {
			bool was_free[std::size(w->meira.slashes)];
			for (size_t i = 0; i < std::size(w->meira.slashes); i++) {
				was_free[i] = (w->meira.slashes[i].slot != Slot::ALIVE);
			}
			w->player.invincible_frames = 100;
			w->boss.frame++;
			w->meira_attack();
			for (size_t i = 0; i < std::size(w->meira.slashes); i++) {
				const Slash &s = w->meira.slashes[i];
				if (!was_free[i] || (s.slot != Slot::ALIVE)) {
					continue;
				}
				if (last && (last->slot == Slot::ALIVE)) {
					gaps += ((s.from_x != last_x) || (s.from_y != last_y));
					last_wait = last->wait;
					early += (s.wait < last_wait);
				}
				last = &s;
				last_x = s.x;
				last_y = s.y;
				pieces++;
			}
			if (w->boss.frame == 0) {
				break;
			}
			w->draw.truncate(0);
			w->free_removed();
			w->slashes_update();
		}
		check_equal((pieces > 20) ? 1 : 0, 1, "Meira draws a long line");
		check_equal(gaps, 0, "gaps in Meira's line");
		check_equal(early, 0, "pieces that burst before older ones");
	}
}

// The target must still be there when the shots are fired in the next frame.
static void test_homing_in_play() {
	const StageData data = { 0, &map, &enemies, &text };
	enemies.template_count = 1;
	enemies.templates[0] = {};
	enemies.templates[0].hp = 1000;
	auto w = std::make_unique<World>(data, Rank::NORMAL, 1, 0, 1);
	w->phase = Phase::PLAYING;
	const int tops[] = { 60, 140, 100 };
	for (int i = 0; i < 3; i++) {
		w->enemies[i] = {};
		w->enemies[i].slot = Slot::ALIVE;
		w->enemies[i].x = (100 + (i * 80));
		w->enemies[i].y = tops[i];
	}
	w->enemies_update();
	check_equal(w->homing_x, 188, "homing finds the lowest enemy");
	check_equal(w->homing_y, 148, "homing height");
	w->player.power = 80;
	w->player_set_shot_level();
	w->player.left = 380;
	bool homed = false;
	for (int i = 0; i < 12; i++) {
		w->enemies[1].slot = Slot::ALIVE;
		w->step(KEY_SHOT);
		for (const auto &s : w->shots) {
			homed |= ((s.slot == Slot::ALIVE) && (s.sprite == 0x32) && (s.vx < -40));
		}
	}
	check_equal(homed, 1, "shot B homes while playing");
	enemies.template_count = 0;
}

int main() {
	map.length = 20;
	test_maths();
	test_movement();
	test_slow_movement();
	test_hit_areas();
	test_late_bomb();
	test_movement_data();
	test_scrolling();
	test_shots();
	test_bullets();
	test_bullet_motions();
	test_next_stage();
	test_miss();
	test_bomb();
	test_items_and_score();
	test_enemies();
	test_sounds();
	test_stage3_sky();
	test_stage4_scroll_and_dialogue();
	test_stage5_mima_and_bounce();
	test_skill_calculation();
	test_shottypes_and_bombs();
	test_extra_stage();
	test_meira_line();
	test_homing_in_play();
	std::printf("game: %s\n", failures ? "FAILED" : "ok");
	return (failures != 0);
}
