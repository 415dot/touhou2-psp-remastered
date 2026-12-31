#pragma once

#include <cstdint>

#include "draw_list.hpp"
#include "effects.hpp"
#include "maths.hpp"
#include "palette.hpp"
#include "playfield.hpp"
#include "sound_effects.hpp"
#include "stage_data.hpp"

// The state of a running stage, and the rules that change it. Translated from
// the original program with the help of the ReC98 project. Each part has a file
// of its own, and stage.cpp runs them in the original's order.

enum Key : uint8_t {
	KEY_UP = (1 << 0),
	KEY_DOWN = (1 << 1),
	KEY_LEFT = (1 << 2),
	KEY_RIGHT = (1 << 3),
	KEY_SHOT = (1 << 4),
	KEY_BOMB = (1 << 5),
	KEY_SLOW = (1 << 6), // not in the original
	KEYS_MOVEMENT = (KEY_UP | KEY_DOWN | KEY_LEFT | KEY_RIGHT),
};

enum class Rank : uint8_t { EASY, NORMAL, HARD, LUNATIC, EXTRA };

// A removed entity keeps its slot until the start of the next frame.
enum class Slot : uint8_t { FREE, ALIVE, REMOVED };

// Colours with a fixed meaning.
constexpr int COLOR_SPARK = 14;
constexpr int COLOR_WHITE = 15;

enum SpriteNumber {
	SPRITE_PLAYER = 0,
	SPRITE_PLAYER_LEFT = 2,
	SPRITE_PLAYER_RIGHT = 3,
	SPRITE_PLAYER_MISS = 4,
	SPRITE_EXPLOSION = 10,
	SPRITE_LASER_CHARGE = 30,
	SPRITE_DIALOGUE_BOX = 34,
	SPRITE_ITEM = 68,
	SPRITE_OPTION = 72,
	SPRITE_SHOT_HIT = 74,
	SPRITE_BULLET_BEIGE = 80,
	SPRITE_BULLET_RED = 81,
	SPRITE_ITEM_1UP = 87,
	SPRITE_BOSS_EXPLOSION = 88,
	SPRITE_LASER_TOP = 91,
	SPRITE_LASER_RED = 103,
	SPRITE_LASER = 111,
	SPRITE_MIDBOSS_1 = 148,
	SPRITE_RIKA = 150,
	SPRITE_BULLET_GREEN = 82,
	SPRITE_BULLET_PURPLE = 83,
	SPRITE_BULLET_CURSE = 84,
	SPRITE_BULLET_STAR = 85,
	SPRITE_BULLET_BALL = 86,
	SPRITE_BALL_RED = 122,
	SPRITE_BALL_PURPLE = 123,
	SPRITE_MIDBOSS_2 = 136,
	SPRITE_MEIRA = 141,
	SPRITE_MIDBOSS_3 = 144,
	SPRITE_STONES = 148,
	SPRITE_MIDBOSS_4 = 148,
	SPRITE_MARISA = 128,
	SPRITE_MARISA_ORB = 138,
	SPRITE_MIMA = 128,
	SPRITE_MIMA_ORB = 137,
	SPRITE_SIGMA = 128,
};

enum SoundNumber {
	SOUND_SHOT = 1,
	SOUND_MISS = 2,
	SOUND_ENEMY_KILLED = 3,
	SOUND_ENEMY_HIT = 4,
	SOUND_MIMA_FLASH = 5,
	SOUND_LASER_CHARGE = 6,
	SOUND_LASER = 7,
	SOUND_EXTEND = 8,
	SOUND_BOMB = 9, // also when a boss gathers strength
	SOUND_SLASH = 10,
	SOUND_SHIELD = 11,
	SOUND_ITEM = 13,
	SOUND_BOSS_EXPLOSION = 14,
	SOUND_BOMB_PARTICLES = 15,
	SOUND_BOMB_END = 16,
	SOUND_BOMB_FLASH = 17,
	SOUND_BOSS_DEFEATED = 18,
};

struct Player {
	static constexpr int W = 32;
	static constexpr int H = 48;
	static constexpr int LEFT_START = (PLAYFIELD_CENTER_X - (W / 2));
	static constexpr int TOP_START = (PLAYFIELD_BOTTOM - H);
	static constexpr int POWER_MAX = 80;
	static constexpr int LIVES_MAX = 5;
	static constexpr int BOMBS_MAX = 5;
	static constexpr int SHOT_LEVEL_MAX = 9;

	int left = LEFT_START;
	int top = TOP_START;
	int left_before = LEFT_START; // in the previous frame
	int top_before = TOP_START;
	int option_left = 0; // of the left option
	int option_top = 0;
	int option_left_before = 0;
	int option_top_before = 0;
	int sprite = SPRITE_PLAYER;
	uint8_t frame = 0; // counts to 4

	int lives = 2; // not counting the current one
	int bombs = 3;
	int power = 1;
	int power_overflow = 0;
	int shot_level = 0;

	// Not in the original: a bomb right after being hit still saves her.
	static constexpr int LATE_BOMB_FRAMES = 8;
	int hit_frames = 0;

	bool hit = false;
	bool missing = false; // from being hit until respawning is over
	int miss_frame = 0;
	int invincible_frames = 0;
	bool invincible_through_bomb = false;

	uint8_t volley_a = 0xFF, volley_b = 0xFF;
	uint8_t volley_a_wait = 0, volley_b_wait = 0;
	int8_t shot_focus = 0;

	int center_x() const { return (left + (W / 2)); }
	int center_y() const { return (top + (H / 2)); }
	// The dot that bullets must not touch.
	int dot_y() const { return (center_y() - 3); }
};

struct Shot {
	Slot slot;
	uint8_t hit;
	uint8_t sprite;
	uint8_t blink;
	bool option = false;
	int16_t x, y, vx, vy;
};

struct Bomb {
	bool active = false;
	bool opening = false; // the circle that every bomb starts with
	int frame = 0;
};

struct Bullet {
	Slot slot;
	bool pellet;
	uint8_t sprite;
	int16_t x, y, vx, vy;
	uint8_t motion = 0; // one of the special motions below, or 0
	uint8_t turns = 0;
	uint8_t angle = 0;
	uint8_t speed = 0;
};

// Patterns that a single request can turn into.
enum BulletGroup : uint8_t {
	BULLETS_3_MEDIUM_AIMED = 0x0B,
	BULLETS_4_MEDIUM = 0x0E,
	BULLETS_4_WIDE = 0x0F,
	BULLETS_4_WIDE_AIMED = 0x12,
	BULLETS_1_AIMED = 0x19,
	BULLETS_RANDOM_ANGLE_AND_SPEED = 0x1C,
	BULLETS_1 = 0x20,
	BULLETS_16_RING = 0x25,

	// Special motions of a single 16x16 bullet.
	MOTIONS = 0x80,
	MOTION_CHASE = 0x80, // accelerates towards the player
	MOTION_DECELERATE_TURN = 0x82, // slows to a stop, then aims at the player
	MOTION_GRAVITY = 0x83, // pulled down each frame; ignores difficulty tuning
	MOTION_DRIFT_ANGLE_AND_SPEED = 0x84,
	MOTION_DRIFT_ANGLE_CHASE = 0x85,
	MOTION_BOUNCE = 0x87, // off all four edges
	MOTION_BOUNCE_TOP_BOTTOM = 0x88, // off top and bottom edges
	MOTION_1 = 0xFF, // single straight 16x16 bullet
};

struct Spark {
	Slot slot;
	bool sprite;
	bool default_sprite;
	uint8_t age;
	uint8_t angle;
	uint8_t speed;
	int16_t x, y, vx, vy;
};

enum class ItemType : uint8_t { POWER, POINT, BOMB, BIG_POWER, EXTRA_LIFE };

struct Item {
	Slot slot;
	ItemType type;
	int16_t left, top; // [top] is in subpixels
	int16_t vx, vy;
};

struct PointNumber {
	Slot slot;
	uint8_t age;
	int16_t left, top;
	uint16_t points;
};

struct Enemy {
	Slot slot;
	uint8_t kind;
	uint8_t script_at;
	uint8_t age;
	bool killed, leaves_vertically, hidden, harmless;
	uint8_t group, bullet_speed;
	int8_t vx, vy;
	int16_t x, y;
	int16_t frame;
	int16_t cel, cel_mode;
	int16_t angle;
	int16_t counter;
	int16_t damage;
	bool left_half;
};

struct Laser {
	Slot slot;
	uint8_t state;
	uint8_t charge_cel;
	uint8_t sprite;
	int16_t x, y;
	int16_t wait, duration;
};

struct Petal {
	Slot slot;
	uint8_t speed;
	int16_t x, y;
};

// Shared by the midboss and the boss, as in the original.
struct Boss {
	int x = 0, y = 0;
	int frame = 0;
	int damage = 0;
	int sprite = 0;
	int state = 0;
	int pattern_frame = 0;
	uint8_t angle = 0;
	bool defeated = false;
	int explosion_frame = 0;
	int ring_frame = 0; // how long its health has been shown
	int emblem_frames = 0; // for so many frames, its emblem is shown
	float emblem = 0; // from 0 to 1, how much of it can be seen
	int x_before = 0, y_before = 0;
};

// One piece of the trail that Meira's sword leaves. It turns into a bullet.
struct Slash {
	Slot slot;
	uint8_t group, speed; // of the bullet
	uint8_t wait; // frames until it bursts
	uint8_t burst_frame;
	int16_t x, y;
	int16_t from_x, from_y; // where the piece before it was
};

struct Meira {
	int phase = 0;
	int attack = 0;
	bool mirrored = false; // moves to the right first
	uint8_t slash_group = 0;
	uint8_t slash_speed = 0;
	uint8_t slash_wait = 0;
	uint8_t slashes_done = 0;
	int last_slash = 0;
	int bullet_speed = 0;
	int from_x = 0, from_y = 0, to_x = 0, to_y = 0;
	int shadow_x[3] = {}, shadow_y[3] = {}; // oldest first
	Slash slashes[40] = {};
};

struct Midboss3 {
	static constexpr int COUNT = 2;
	enum class State : uint8_t { ALIVE, KILL_ANIM, REMOVED };
	struct Unit {
		State state = State::ALIVE;
		int x = 0, y = 0;
		int x_before = 0, y_before = 0;
		int damage = 0;
		int kill_frame = 0;
		int ring_frame = 0;
		uint8_t angle = 0;
	};
	Unit units[COUNT] = {};
	int loops = 0;
};

struct Stones {
	static constexpr int COUNT = 5;
	static constexpr int INNER_WEST = 0;
	static constexpr int INNER_EAST = 1;
	static constexpr int OUTER_WEST = 2;
	static constexpr int OUTER_EAST = 3;
	static constexpr int NORTH = 4;
	enum class State : uint8_t { DORMANT, ACTIVE, KILL_ANIM, REMOVE, REMOVED };
	struct Stone {
		State state = State::DORMANT;
		int x = 0, y = 0;
		int sprite = SPRITE_STONES;
		int damage = 0;
		int kill_frame = 0;
		int ring_frame = 0;
		bool hit = false;
	};
	Stone stone[COUNT] = {};
	int phase = 0;
	int attack = 0;
	uint32_t timer = 0;
	int barrier_vram_y = 0;
	uint8_t barrier_pending[TILES_X] = {};
	int barrier_stage = 0;
	int barrier_col = 0;
	int barrier_done = 0;
	int barrier_tiles[3] = {};
	uint8_t inner_spread = 0;
	uint8_t spiral_ring = 0;
	uint8_t random_ring = 0;
	int gravity_first = 0;
	uint8_t fan_angle = 0;
	uint8_t pincer_angle = 0;
	uint8_t spiral_angle = 0;
	uint8_t aim_angles[COUNT] = {};
	int laser_x = 0;
	int laser_state = 0;
};

// Numbers that differ between the stages.
struct StageRules {
	int midboss_progress; // when it appears
	int midboss_hp;
	int boss_hp;
	int boss_attack_changes[2]; // damage
	int scroll_speed; // lines per scroll step
	int scroll_interval; // frames per scroll step
};
constexpr int STAGES = 6;
extern const StageRules STAGE_RULES[STAGES];

enum class SpriteBank : uint8_t { STAGE, MIMA_SEAL, MARISA, MIMA_1, MIMA_2, SIGMA };

struct Midboss4 {
	int phase = 0; // 0 = fly-in, 1 = fight
	int dir = 0; // 0 before first encounter, +1 right, -1 left
	int attack = 0;
	int passes = 0;
	int kill_frame = 0;
	bool active_flag = false;
};

struct MarisaOrb {
	int state = 2; // 0 = alive, 1 = exploding, 2 = gone
	int x = 0, y = 0;
	int x_before = 0, y_before = 0;
	int radius = 0;
	int angular_speed = 0;
	uint8_t angle = 0;
	uint8_t shoot_offset = 0;
	int damage = 0;
	bool hit = false;
	int kill_frame = 0;
	int ring_frame = 0;
};

struct MarisaStar {
	uint8_t state = 0; // 0 = free, 1 = active, 2 = removing
	uint8_t angle = 0;
	uint8_t speed = 0;
	uint8_t length = 0;
	int16_t x = 0, y = 0;
};

struct Marisa {
	int phase = 0;
	int attack = 0;
	int cycles = 0;
	int rand_count = 0;
	int sub_step = 0;
	bool first_attack = true;
	uint8_t vulnerable = 0;
	int orb_state_sum = 8;
	uint8_t sweep_angle = 0;
	uint8_t star_angle = 0;
	uint8_t spiral_angle = 0;
	uint8_t ring_angle = 0;
	uint8_t rain_count = 0;
	uint8_t sweep_dir = 0;
	int drift_sign_1 = 2;
	int drift_sign_2 = 1;
	int move_dx = 0, move_dy = 0;
	int orbit_dir = 1;
	int orbit_cx = 0, orbit_cy = 0;
	uint8_t orbit_angle = 0;
	int star_color_idx = 0;
	int star_color = 9;
	int star_speed_step = 4;
	int star_init_speed = 24;
	int star_stage_len = 24;
	int star_angle_drift = 0;
	uint8_t spread_a = 0, spread_b = 0, rain_group = 0, rain_count_max = 0;
	int explode_frame = 0;
	MarisaOrb orbs[4] = {};
	MarisaStar stars[30] = {};
};

struct MimaOrb {
	int state = 0; // 0 = free, 1 = alive, 2 = removing
	int x = 0, y = 0;
	int x_before = 0, y_before = 0;
};

struct Mima {
	int phase = 0; // 0..10
	int attack = 0;
	int attack_count = 0;
	int vulnerable = 0;
	int phase_hp = 600;
	int min_attacks = 2;
	int max_attacks = 10;
	int attacks_count = 3;
	int vertical_step = 0;
	bool enraged = false;
	bool hit = false;
	uint8_t hit_flash = 0;

	// Swirling vortex background state.
	uint8_t bg_outer_r = 0;
	uint8_t bg_inner_r = 0;
	uint8_t bg_inner_base = 0;
	uint8_t bg_pulse = 0;
	uint8_t bg_phase = 0;
	uint8_t bg_ring_r = 0;
	uint8_t bg_color_bright = 13;
	uint8_t bg_color_dim = 12;
	uint8_t bg_circle_color = 3;

	// Rank-dependent bullet group tables.
	uint8_t group_sweep = 0x25;
	uint8_t group_aimed = 0x17;
	uint8_t group_enraged = 0x27;
	uint8_t group_spiral = 0x21;
	uint8_t form2_fan_step = 6;

	// Per-attack state.
	uint8_t beam_angle = 0;
	uint8_t beam_tone = 100;
	bool orb_burst_mode = false;
	int orb_cx = 0, orb_cy = 0;
	int orb_vx = 0, orb_vy = 0;
	int orb_radius = 0;
	uint8_t orb_angle = 0;
	int8_t orb_r_step = -1;
	bool orb_bursting = false;
	uint8_t spiral_angle = 0;
	uint8_t spiral_speed = 20;
	uint8_t sym_angle = 0;
	uint8_t bounce_angle = 0;
	int8_t bounce_dir = 1;
	uint8_t dual_angle = 0;
	uint8_t form2_angle = 0;
	uint8_t form2_ring_r = 30;
	MimaOrb orbs[8] = {};
};

struct MidbossX {
	struct Tile {
		uint8_t state = 0;
		uint8_t frame = 0;
		int16_t x = 0, y = 0; // VRAM y (0..399)
		uint8_t group = 0;
		uint8_t angle = 0;
		uint8_t speed = 0;
	};
	Tile tiles[30] = {};
	uint8_t offset = 0;
};

struct SigmaBlast {
	uint8_t state = 0; // 0 free, 1 charging, 2 pending trigger, 3 lethal sphere, 4 dissipating
	uint8_t frame = 0;
	int16_t x = 0, y = 0;
	int16_t max_radius = 0;
	uint8_t sprite = 0;
	uint8_t radius = 0;
};

struct Sigma {
	int phase = 0; // 0..9
	int attack = 0;
	int phase_hp = 1800;
	int fight_frames = 0; // used for Extra clear time bonus (20000 - fight_frames)
	uint8_t bg_radius = 0;
	uint8_t blast_step_mask = 7;
	int8_t blast_margin = 4;
	// Per-attack state
	uint8_t rain_spread = 0;
	int8_t rain_dir = 1;
	int8_t tri_dir = 1;
	int8_t sweep_dir = 2;
	int ring_x = 0, ring_y = 0;
	uint8_t ring_angle = 0;
	int ball_x = 0;
	uint8_t ball_color = 0;
	int laser_idx = 0;
	int trail_vx = 0, trail_vy = 0, trail_vx2 = 0;
	int trail_x1 = 0, trail_x2 = 0, trail_y = 0;
	uint8_t spiral_angle = 0;
	// Death beam state
	int beam_half = 8;
	int beam_left = 0, beam_right = 0;
	SigmaBlast blasts[16] = {};
};

enum class Phase : uint8_t {
	ENTERING, PLAYING, DIALOGUE, BONUS, LEAVING, FINISHED, GAME_OVER
};

struct Dialogue {
	enum class Mode : uint8_t { BEFORE_BOSS, MID_BOSS, AFTER_BOSS };
	enum class Part : uint8_t {
		SLIDE_IN, TYPE, RELEASE, PRESS, MIMA_APPEARS, BOSS_APPEARS, FLASH, SLIDE_OUT
	};

	Part part = Part::SLIDE_IN;
	Mode mode = Mode::BEFORE_BOSS;
	int box_left = 0;
	int box = 0; // of all boxes in the stage
	int sequence_end = 0;
	int characters = 0;
	int loops = 0;
	int scene_commands = 0;
	int text_length[2] = {};
	int appear_frame = 0;
	int mima_frame = 0;
	int flash_frame = 0;
	int flash_remaining = 0;
	int delay_frames = 0;

	bool text_shown() const {
		return (
			(part != Part::SLIDE_IN) && (part != Part::SLIDE_OUT) &&
			(part != Part::MIMA_APPEARS) && (part != Part::BOSS_APPEARS) &&
			(part != Part::FLASH)
		);
	}
};

struct Bonus {
	static constexpr int ROWS = 6;

	int rows[ROWS] = {};
	int sum = 0;
	int point_items = 0;
	int total = 0;
	bool released = false;
	bool is_extra = false;
	int row_count = ROWS;
};

enum class Music : uint8_t { NONE, STAGE, BOSS };

struct World {
	World(
		const StageData &data, Rank rank, uint32_t seed, int32_t hiscore,
		int shottype = 0
	);

	// The stage after [before]. What the player has is carried over.
	World(const StageData &data, uint32_t seed, const World &before);

	// Runs one frame of the original's 56.4 per second.
	void step(uint8_t keys);

	// Goes on after a game over.
	void continue_game();

	StageData data;
	Rank rank;
	Random random;
	Phase phase = Phase::ENTERING;
	int phase_frame = 0;

	// Background
	int scroll_line = 0;
	static constexpr int FRAMES_PER_SCROLL = 4;
	int scroll_cycle = 0;
	int scrolled = 0; // pixels in this frame
	bool scroll_done = false;
	int map_row = 0; // topmost one
	int map_line = 0; // topmost pixel within that row
	uint8_t tiles[TILE_ROWS][TILES_X] = {};
	int progress = 0;
	bool progress_changed = false;
	int midboss_progress = 0;
	bool hide_tiles = false;
	SpriteBank sprite_bank = SpriteBank::STAGE;

	uint32_t stage_frame = 0;
	int slowdown = 1; // screen refreshes per frame
	float shake = 0; // largest distance in pixels

	Palette palette;
	DrawList draw;
	Effects effects;
	SoundEffects sounds;
	int sound_started = SoundEffects::NONE;
	Music music = Music::STAGE;
	bool stage_title_shown = true;
	int music_title_frames = 0; // so far, 0 hides it

	Player player;
	Shot shots[38] = {};
	uint8_t option_shots_active = 0;
	uint8_t shot_c_cycle = 0;
	int homing_x = -1;
	int homing_y = -1;
	Bomb bomb;
	Bullet bullets[150] = {};
	uint8_t bullet_slow_cycle = 0;
	uint8_t bullet_stack = 0;
	int bullet_gravity_speed = 1;
	int bullet_drift_angle = 0;
	int bullet_drift_speed = 64;
	int bullet_drift_frames = 0;
	int bullet_turns_max = 1; // bullets that bounce do it once more than this
	int bomb_hit_mask = 1;
	Spark sparks[64] = {};
	uint8_t spark_next = 0;
	int spark_accel_x = 0;
	Item items[20] = {};
	uint8_t item_next = 0;
	uint8_t item_drops = 0;
	int item_big_power_override = 0;
	PointNumber point_numbers[20] = {};

	Enemy enemies[25] = {};
	uint32_t wave = 0;
	Laser lasers[12] = {};
	Petal petals[50] = {};
	int sky_frame = 0; // Stage 1: the change of colours that starts with the midboss
	int sky_ring_radius = 0;
	uint8_t sky_ring_angle = 0;
	int lightning_frame = 0;
	int lightning_at = 0;

	Boss boss;
	Meira meira;
	Midboss3 midboss3;
	Stones stones;
	Midboss4 midboss4;
	Marisa marisa;
	Mima mima;
	MidbossX midbossx;
	Sigma sigma;
	bool midboss_active = false;
	bool boss_active = false;
	bool boss_cleared = false;

	Dialogue dialogue;
	Bonus bonus;
	bool continued = false;

	int performance = 0; // how well the player does, makes bullets faster
	int32_t score = 0;
	int32_t score_delta = 0; // still to be added
	int score_step = 0;
	int32_t hiscore = 0;
	unsigned int extends = 0;
	int continues_used = 0;
	int point_items = 0;
	int stage_misses = 0;
	int stage_bombs = 0;
	int total_misses = 0;
	int total_bombs = 0;
	int item_skill = 0;
	int collect_skill = 0;
	uint8_t item_drop_cycle = 0;
	int shottype = 0; // 0 = A, 1 = B, 2 = C

	// stage.cpp
	void background_init();
	void scroll();
	void scroll_finish();
	void set_tile(int x, int vram_y, uint8_t tile);
	void play_frame(uint8_t keys);
	void finish_frame();
	void free_removed();
	int performance_max() const { return ((rank == Rank::EASY) ? 4 : 16); }
	int calculate_skill() const;
	static int verdict_title_index(int skill);

	// player.cpp
	void player_control(uint8_t keys);
	void player_update();
	void player_miss_update();
	void player_shoot(uint8_t keys);
	void player_draw(int sprite);
	void player_draw_dot();
	void player_set_shot_level();

	// shots.cpp
	void shots_add(int sprite, int option_sprite = 0x3F);
	void shots_add_a(int sprite);
	void shots_add_b(int sprite, int option_sprite);
	void shots_add_c(int sprite, int option_sprite);
	void shots_update();
	// Returns the damage that shots and bombs do to an area.
	int hits(int left, int top, int w, int h);

	// bomb.cpp
	void bomb_start();
	void bomb_update();
	bool bomb_reimu_a();
	bool bomb_reimu_b();
	bool bomb_reimu_c();
	void bomb_draw_reimu_a();

	// bullets.cpp
	void bullets_add(
		int left, int top, uint8_t angle, uint8_t group, int speed, int sprite
	);
	void pellets_add(
		int left, int top, uint8_t angle, uint8_t group, int speed
	) {
		bullets_add(left, top, angle, group, speed, 0);
	}
	void bullet_move_specially(Bullet &bullet);
	void bullets_set_stack_multiplier(uint8_t v);
	void bullets_update();
	void bullets_draw();
	void bullets_clear();

	// sparks.cpp
	void sparks_init();
	void sparks_add(int left, int top, int speed, int count, bool sprite);
	void sparks_update();

	// items.cpp
	void items_add(int left, int top, ItemType type);
	void items_add_random(int left, int top);
	void items_add_miss(bool game_over);
	void items_update();
	void item_collect(Item &item, int top);
	void point_numbers_add(int left, int top, int points);
	void point_numbers_update();

	// score.cpp
	void score_init();
	void score_update();
	void score_commit();
	void score_add_bonus();
	void score_check_extend(bool as_bomb);

	// enemies.cpp
	void enemies_spawn();
	void enemies_update();
	void enemy_draw(const Enemy &enemy, bool hit);
	void enemy_fire(const Enemy &enemy, uint8_t angle);
	int enemy_script(Enemy &enemy); // returns one of the values below
	static constexpr int SCRIPT_DONE = 0;
	static constexpr int SCRIPT_AGAIN = 1;
	static constexpr int SCRIPT_SKIP_ENEMY = 2;

	// lasers.cpp
	void lasers_add(int x, int y, int wait, int duration, int sprite);
	void lasers_charge();
	void lasers_update();

	// sky.cpp
	void sky_update();
	void stage1_sky_update();
	void stage2_sky_update();
	void stage3_sky_update();
	void petals_add();
	void petals_update(bool rain);
	void lightning_update();

	// boss.cpp, which picks the functions of the current stage
	void midboss_update();
	void boss_start();
	bool boss_update(); // returns true once it is defeated
	void boss_draw_emblem(int center_x, int center_y);
	void boss_draw_health(int center_x, int center_y);
	void boss_draw_health_at(
		int center_x, int center_y, float health, int &ring_frame, float size,
		bool show_ticks
	);
	// Of the midboss or boss, from 0 to 1.
	float boss_health() const;

	void boss_explosion(int center_x, int center_y, int frame);

	// stage1_midboss.cpp, stage1_rika.cpp
	void stage1_midboss_update();
	void rika_start();
	bool rika_update();
	void rika_move();
	void rika_attack();
	bool rika_explode();

	// stage2_midboss.cpp, stage2_meira.cpp
	void stage2_midboss_update();
	void meira_start();
	bool meira_update();
	void meira_attack();
	void meira_dash(int dx, int dy); // leaves a slash behind
	bool meira_explode();
	void slashes_draw();
	void slashes_update();

	// stage3_midboss.cpp, stage3_stones.cpp
	void stage3_midboss_update();
	void stage3_midboss_attack(int i);
	void stage3_midboss_explode(int i);
	void stones_start();
	bool stones_update();
	void stones_check_hits();
	void stones_draw();
	void stones_explode(int i);
	bool stones_wake(int i);
	bool stones_sleep_north();
	bool stones_barrier_step(const int tiles[3]);
	void stones_attack_inner();
	void stones_attack_outer(int removed);
	void stones_attack_laser_walls();
	void stones_attack_symmetric_fan();
	void stones_attack_aimed_lasers();
	void stones_attack_pincer_pellets();
	void stones_attack_closing_lasers();
	void stones_attack_gravity();
	void stones_attack_accelerating_rings();
	void stones_attack_random_lasers();
	void stones_attack_aimed_pincers();
	void stones_attack_dual_spiral();
	void stones_attack_laser_barrage();

	// stage4_midboss.cpp, stage4_marisa.cpp
	void stage4_midboss_update();
	void stage4_midboss_explode();
	void marisa_start();
	bool marisa_update();
	void marisa_check_hits();
	void marisa_check_orbs();
	void marisa_draw();
	void marisa_draw_orbs();
	bool marisa_explode();
	void marisa_orb_explode(int i);
	void marisa_orbs_orbit();
	void marisa_stars_add(int x, int y, uint8_t angle);
	void marisa_stars_update();
	void marisa_drift_move();
	void marisa_wand_anim();
	void marisa_wand_anim_at(int start);
	void marisa_attack_spiral_stream();
	void marisa_attack_aimed_spreads();
	void marisa_attack_drift_stars();
	void marisa_attack_summon_orbs();
	void marisa_attack_pendulum();
	void marisa_attack_orb_ring_pulse();
	void marisa_attack_orb_fan_burst();
	void marisa_attack_orb_spirals();
	void marisa_attack_star_rain();
	void marisa_attack_orb_wave();

	// stage5_mima.cpp
	void mima_start();
	void mima_start_form2();
	bool mima_update();
	void mima_bg_draw();
	void mima_check_hits();
	void mima_orbs_update();
	void mima_draw();
	void mima_drop_items();
	void mima_advance();
	void mima_attack_sweep();
	void mima_attack_beam();
	void mima_attack_orbs(int *vx, int *vy);
	void mima_attack_orbs_bounce();
	void mima_attack_spiral();
	void mima_attack_symmetric();
	void mima_attack_orbs_burst();
	void mima_attack_bounce_stars();
	void mima_attack_dual_spread();
	void mima_attack_pinwheel();
	void mima_attack_form2_fan();
	void mima_attack_form2_chaos();
	void mima_attack_form2_aimed();

	// stage6_midboss.cpp, stage6_sigma.cpp
	void stage6_midboss_update();
	void midbossx_add(int x, int y, uint8_t group, uint8_t angle, uint8_t speed);
	void midbossx_update_tiles();
	void sigma_start();
	bool sigma_update();
	bool sigma_blast_add(int x, int y, int max_radius);
	void sigma_blasts_trigger();
	void sigma_blasts_update();
	void sigma_bg_draw();
	void sigma_draw(int sprite);
	void sigma_check_hits();
	bool sigma_explode();
	bool sigma_move_triangle();
	bool sigma_move_sweep();
	void sigma_attack_rain();
	void sigma_attack_twin_blasts();
	void sigma_attack_tri_rings();
	void sigma_attack_ring_blasts();
	void sigma_attack_tri_rings16();
	void sigma_attack_billiard_lasers();
	void sigma_attack_tri_billiard_fan();
	void sigma_attack_seeking_blasts();
	void sigma_attack_tri_targeted_blasts();
	void sigma_attack_sweep_blasts_spread();
	void sigma_attack_sweep_ball_spiral();
	void sigma_attack_sweep_blasts_rings();
	void sigma_step_phase(int attack_count);

	// dialogue.cpp
	void dialogue_start(Dialogue::Mode mode);
	bool dialogue_update(uint8_t keys); // returns true at its end
	int dialogue_face() const;
	const char *dialogue_speaker() const;
	void dialogue_line(int line, char *out, int size) const;
	void bonus_start();
};
