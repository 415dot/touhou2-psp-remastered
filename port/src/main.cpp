// Title screen, then the stages.
#include <cstdio>
#include <memory>
#include <utility>

#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspkernel.h>
#include <psppower.h>
#include <psprtc.h>

#include "assets.hpp"
#include "audio.hpp"
#include "button_gate.hpp"
#include "data_file.hpp"
#include "ending.hpp"
#include "frame_pacer.hpp"
#include "gu_text.hpp"
#include "hud.hpp"
#include "input.hpp"
#include "layout.hpp"
#include "paint.hpp"
#include "save.hpp"
#include "stage_view.hpp"
#include "title.hpp"

PSP_MODULE_INFO("TH02_PSP", PSP_MODULE_USER, 0, 1);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
// Leave 4 MB outside the heap for thread stacks and file buffers. Newer SDKs
// only honour the threshold; older ones only honour the negative size.
PSP_HEAP_SIZE_KB(-4096);
PSP_HEAP_THRESHOLD_SIZE_KB(4096);

namespace {

constexpr int BUILD = 18;
constexpr int BUFFER_W = 512;
constexpr unsigned int WHITE = 0xFFFFFFFF;
constexpr unsigned int RED = 0xFF4040FF;

constexpr int CONTINUES_MAX = 3;
constexpr const char *SAVE_FILE = "TH02.SAV";

enum class Scene { TITLE, STAGE, ENDING, DATA_ERROR };

// Things that stop the stage and wait for the player.
struct Menu {
	bool paused = false;
	int game_over_frames = 0;
	int selection = 0;
	int best_place = -1; // at the end
};

// Measures how many pictures appear each second, and the work for one.
struct Meter {
	static constexpr int REFRESHES = 60;

	int refreshes = 0;
	int pictures = 0;
	float work_ms = 0; // the longest so far
	float shown_fps = 0;
	float shown_ms = 0;
	int bad_seconds = 0;

	// Returns true after three seconds in a row with missing pictures.
	bool picture(int refreshes_passed, float ms) {
		refreshes += refreshes_passed;
		pictures++;
		work_ms = ((ms > work_ms) ? ms : work_ms);
		if (refreshes < REFRESHES) {
			return false;
		}
		shown_fps = ((pictures * 59.94f) / refreshes);
		shown_ms = work_ms;
		bad_seconds = ((pictures < (refreshes - 4)) ? (bad_seconds + 1) : 0);
		refreshes = pictures = 0;
		work_ms = 0;
		return (bad_seconds >= 3);
	}
};

volatile bool running = true;
unsigned int __attribute__((aligned(16))) display_list[65536];

int on_exit(int, int, void *) {
	running = false;
	return 0;
}

int callback_thread(SceSize, void *) {
	sceKernelRegisterExitCallback(
		sceKernelCreateCallback("exit", on_exit, nullptr)
	);
	sceKernelSleepThreadCB();
	return 0;
}

void graphics_init() {
	const int frame_bytes = (BUFFER_W * layout::SCREEN_H * 4);
	sceGuInit();
	sceGuStart(GU_DIRECT, display_list);
	sceGuDrawBuffer(GU_PSM_8888, nullptr, BUFFER_W);
	sceGuDispBuffer(
		layout::SCREEN_W, layout::SCREEN_H,
		reinterpret_cast<void *>(frame_bytes), BUFFER_W
	);
	sceGuOffset(2048 - (layout::SCREEN_W / 2), 2048 - (layout::SCREEN_H / 2));
	sceGuViewport(2048, 2048, layout::SCREEN_W, layout::SCREEN_H);
	sceGuScissor(0, 0, layout::SCREEN_W, layout::SCREEN_H);
	sceGuEnable(GU_SCISSOR_TEST);
	sceGuDisable(GU_DEPTH_TEST);
	sceGuDisable(GU_TEXTURE_2D);
	sceGuFinish();
	sceGuSync(0, 0);
	sceDisplayWaitVblankStart();
	sceGuDisplay(GU_TRUE);
}

// Everything that can be heard.
struct Sounds {
	const clip::Clip *title = nullptr;
	const clip::Clip *stage = nullptr;
	const clip::Clip *boss = nullptr;
	const clip::Clip *effects[SoundEffects::COUNT] = {};

	bool load() {
		title = data_file::clip("song.title");
		bool complete = (title != nullptr);
		for (int i = 0; i < SoundEffects::COUNT; i++) {
			char name[24];
			std::snprintf(name, sizeof(name), "effect%d", i);
			effects[i] = data_file::clip(name);
			complete = (complete && effects[i]);
		}
		return complete;
	}

	// Without its songs, a stage is played in silence.
	void load_stage(int number) {
		stage = boss = nullptr;
		audio::mixer.song(nullptr);
		// Without sound output, nobody ever takes the request.
		for (int i = 0; (i < 10) && !audio::mixer.song_changed(); i++) {
			sceDisplayWaitVblankStart();
		}
		if (data_file::load_songs(number)) {
			char name[24];
			std::snprintf(name, sizeof(name), "song%d.stage", number);
			stage = data_file::clip(name);
			std::snprintf(name, sizeof(name), "song%d.boss", number);
			boss = data_file::clip(name);
		}
	}

	void load_ending_song(int slot) {
		audio::mixer.song(nullptr);
		for (int i = 0; (i < 10) && !audio::mixer.song_changed(); i++) {
			sceDisplayWaitVblankStart();
		}
		if (data_file::load_songs(slot)) {
			const char *name = ((slot == 9) ? "song9.staff" : "song8.end1");
			audio::mixer.song(data_file::clip(name));
		}
	}
};

save::Score score_of(const World &world) {
	save::Score score = {};
	score.score = world.score;
	score.continues = world.continues_used;
	score.cleared = world.boss_cleared;
	score.stage = world.data.number;
	ScePspDateTime now;
	if (sceRtcGetCurrentClockLocalTime(&now) >= 0) {
		score.year = now.year;
		score.month = now.month;
		score.day = now.day;
	}
	return score;
}

#ifdef SCRIPTED_INPUT
// Test builds: 1 plays the stage by itself, faster, and never loses a life.
// 2 shows the menus and stands still until it loses its last life.
constexpr int STEPS_PER_FRAME = ((SCRIPTED_INPUT == 2) ? 1 : 4);
constexpr bool SPEED_ALWAYS_SHOWN = true;
uint8_t stage_keys(World &world, uint32_t) {
	static unsigned int frames = 0;
	frames++;
	if (SCRIPTED_INPUT == 2) {
		world.player.lives = 0;
		return 0;
	}
	if (world.phase == Phase::BONUS) {
		return ((frames & 1024) ? KEY_SHOT : 0); // leaves time for a picture
	}
	if (world.phase != Phase::PLAYING) {
		return ((frames & 32) ? KEY_SHOT : 0);
	}
	if (world.player.invincible_frames < 5) {
		world.player.invincible_frames = 5;
	}
	const bool boss = (
		world.boss_active || (world.midboss_active && (world.data.number != 5))
	);
	const int offset = ((((world.data.number == 4) || (world.data.number == 5)) && world.boss_active)
		? 64
		: (((world.data.number == 3) && world.boss_active) ? 32 : 16)
	);
	const int target = (boss ? (world.boss.x + offset) : (208 + sin256(frames / 2) / 2));
	const int x = world.player.left;
	return (
		KEY_SHOT | ((x < (target - 4)) ? KEY_RIGHT : 0) |
		((x > (target + 4)) ? KEY_LEFT : 0) |
		(((world.stage_frame == 1200) || (world.stage_frame == 5000)) ? KEY_BOMB : 0)
	);
}
#else
constexpr int STEPS_PER_FRAME = 1;
constexpr bool SPEED_ALWAYS_SHOWN = false;
uint8_t stage_keys(World &, uint32_t buttons) {
	return input_keys(buttons);
}
#endif

void data_error_draw(data_file::Status status) {
	gu_text::print(13, 14, RED, (status == data_file::Status::MISSING)
		? "TH02.DAT is missing."
		: "TH02.DAT is damaged or from another version."
	);
	gu_text::print(13, 16, WHITE, "Run the converter again and copy the");
	gu_text::print(13, 17, WHITE, "new file next to EBOOT.PBP.");
}

}

int main() {
	const int thread = sceKernelCreateThread(
		"callbacks", callback_thread, 0x11, 0xFA0, 0, nullptr
	);
	if (thread >= 0) {
		sceKernelStartThread(thread, 0, nullptr);
	}
	scePowerSetClockFrequency(333, 333, 166);
	sceCtrlSetSamplingCycle(0);
	sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
	gu_text::init();
	assets::init();
	graphics_init();

	data_file::Status status = data_file::load("TH02.DAT");
	const auto *picture = data_file::picture("title");
	StageData stages[STAGES];
	Sounds sounds;
	StageView view;
	Ending ending;
	Scene scene = Scene::TITLE;
	bool complete = (picture && sounds.load() && view.init() && ending.init());
	for (int i = 0; i < STAGES; i++) {
		complete = (complete && data_file::stage(i, stages[i]) && view.set_stage(i));
	}
	if (!complete) {
		scene = Scene::DATA_ERROR;
		if (status == data_file::Status::OK) {
			status = data_file::Status::DAMAGED;
		}
	}

	save::Data saved;
	save::load(saved, SAVE_FILE);
#ifdef SCRIPTED_INPUT
	if (SCRIPTED_INPUT == 3) {
		saved.settings.cleared_shots = 0x07;
	}
#endif
	bool unsaved = false;
	const save::Settings &settings = saved.settings;
	const auto apply_volume = [&] {
		audio::mixer.volumes(settings.music_volume, settings.sound_volume);
	};
	const auto write_save = [&] {
		if (unsaved) {
			save::store(saved, SAVE_FILE);
			unsaved = false;
		}
	};

	apply_volume();
	audio::init();
	if (scene == Scene::TITLE) {
		audio::mixer.song(sounds.title);
	}

	Title title(saved);
	std::unique_ptr<World> world;
	Menu menu;
	int slowdown_wait = 0;
	int slowdown = 1;
	float passed = 1; // of the time until the game's next frame
	bool too_slow = false;
	unsigned int loops = 0;
	uint32_t buttons_before = 0;
	ButtonGate gate;
	void *draw_buffer = nullptr;
	FramePacer pacer;
	Meter meter;
	unsigned int refresh_before = sceDisplayGetVcount();
	const float ticks_per_second = sceRtcGetTickResolution();

	const auto enter_stage = [&](std::unique_ptr<World> entered) {
		world = std::move(entered);
		const int number = world->data.number;
		view.set_stage(number);
		menu = {};
		audio::mixer.pause(false);
		// The screen is black at this point of the original, too.
		sceGuStart(GU_DIRECT, display_list);
		sceGuClearColor(0xFF000000);
		sceGuClear(GU_COLOR_BUFFER_BIT);
		paint::outlined(
			FONT_SMALL, (layout::SCREEN_W - 16), 248, paint::DIM, "Loading...",
			paint::Align::RIGHT
		);
		sceGuFinish();
		sceGuSync(0, 0);
		sceDisplayWaitVblankStart();
		draw_buffer = sceGuSwapBuffers();
		sounds.load_stage(number);
		refresh_before = sceDisplayGetVcount();
		slowdown_wait = 0;
		slowdown = 1;
		scene = Scene::STAGE;
		audio::mixer.effect(nullptr);
		audio::mixer.song(sounds.stage);
	};
	const auto start_stage = [&](Rank rank) {
		// The original seeds its random numbers from a running counter, too.
		enter_stage(std::make_unique<World>(
			stages[0], rank, loops, saved.scores[int(rank)][0].score,
			settings.shottype
		));
	};
	const auto start_extra = [&] {
		enter_stage(std::make_unique<World>(
			stages[5], Rank::EXTRA, loops, saved.scores[int(Rank::EXTRA)][0].score,
			settings.shottype
		));
	};
	// Every run counts, also one that goes on after a game over.
	const auto keep_score = [&] {
		const int place = save::add(saved, int(world->rank), score_of(*world));
		unsaved |= (place >= 0);
		write_save();
		return place;
	};
	const auto leave_stage = [&] {
		scene = Scene::TITLE;
		audio::mixer.pause(false);
		audio::mixer.effect(nullptr);
		audio::mixer.song(sounds.title);
	};
	const auto game_frame = [&](uint32_t buttons) {
		for (int i = 0; i < STEPS_PER_FRAME; i++) {
			const Music music_before = world->music;
			world->step(stage_keys(*world, buttons));
			if (world->music != music_before) {
				audio::mixer.song(
					(world->music == Music::BOSS)
						? sounds.boss
						: ((world->music == Music::STAGE) ? sounds.stage : nullptr)
				);
			}
			if (world->sound_started != SoundEffects::NONE) {
				audio::mixer.effect(sounds.effects[world->sound_started]);
			}
		}
		if (world->phase == Phase::FINISHED) {
			if (world->data.number < 4) {
				enter_stage(std::make_unique<World>(
					stages[world->data.number + 1], loops, *world
				));
				return;
			}
			if (world->data.number == 5) {
				saved.settings.cleared_shots |= uint8_t(1 << (3 + world->shottype));
				unsaved = true;
				title.open_scores(Rank::EXTRA, keep_score());
				leave_stage();
				return;
			}
			if (world->continues_used == 0) {
				saved.settings.cleared_shots |= uint8_t(1 << world->shottype);
				unsaved = true;
			}
			const int place = keep_score();
			menu = {};
			menu.best_place = place;
			const Ending::Summary summary = {
				world->score, world->continues_used, world->rank, world->shottype,
				3, 3, world->calculate_skill(), (place == 0)
			};
			ending.start(summary);
			audio::mixer.pause(false);
			audio::mixer.effect(nullptr);
			sounds.load_ending_song(8);
			scene = Scene::ENDING;
			refresh_before = sceDisplayGetVcount();
			return;
		}
		slowdown = world->slowdown;
		slowdown_wait = (slowdown - 1);
	};

	while (running) {
		u64 work_start, now;
		sceRtcGetCurrentTick(&work_start);

		// If pictures take too long, the game itself still keeps its speed.
		const unsigned int refresh = sceDisplayGetVcount();
		int refreshes = (refresh - refresh_before);
		refresh_before = refresh;
		refreshes = ((refreshes < 1) ? 1 : ((refreshes > 3) ? 3 : refreshes));
		int frames_due = 0;
		for (int i = 0; i < refreshes; i++) {
			frames_due += pacer.advance_on_vblank();
		}

		loops++;
		const uint32_t buttons = input_read();
		const uint32_t pressed = (buttons & ~buttons_before);
		buttons_before = buttons;
		const uint32_t game_buttons = gate.pass(buttons);
		// Closing a menu must not fire a shot or a bomb. Moving may go on.
		const auto back_to_game = [&] {
			gate.block(buttons & (PSP_CTRL_CIRCLE | PSP_CTRL_CROSS));
		};
		const bool confirmed = (pressed & (PSP_CTRL_START | PSP_CTRL_CIRCLE));
		const int moved = (
			((pressed & PSP_CTRL_DOWN) != 0) - ((pressed & PSP_CTRL_UP) != 0)
		);
		const auto choose = [&](int count) {
			menu.selection = ((menu.selection + moved + count) % count);
		};

		if (scene == Scene::TITLE) {
			switch (title.update(pressed)) {
			case Title::Action::NONE:
				break;
			case Title::Action::CHANGED:
				unsaved = true;
				apply_volume();
				audio::mixer.effect(sounds.effects[SOUND_ITEM]);
				break;
			case Title::Action::MOVED:
				write_save();
				audio::mixer.effect(sounds.effects[SOUND_ITEM]);
				break;
			case Title::Action::STARTED:
				unsaved = true;
				write_save();
				start_stage(Rank(settings.rank));
				break;
			case Title::Action::STARTED_EXTRA:
				unsaved = true;
				write_save();
				start_extra();
				break;
			case Title::Action::QUIT:
				running = false;
				break;
			}
		} else if (scene == Scene::STAGE) {
			if (menu.paused) {
				choose(hud::PAUSE_ITEMS);
				if (
					(pressed & (PSP_CTRL_START | PSP_CTRL_CROSS)) ||
					(confirmed && !menu.selection)
				) {
					menu.paused = false;
					back_to_game();
					audio::mixer.pause(false);
				} else if (confirmed && (menu.selection == 1)) {
					keep_score();
					if (world->rank == Rank::EXTRA) {
						start_extra();
					} else {
						start_stage(world->rank);
					}
				} else if (confirmed) {
					keep_score();
					title.open();
					leave_stage();
				}
			} else if (world->phase == Phase::GAME_OVER) {
				constexpr int FRAMES_BEFORE_PROMPT = 40;
				const bool may_continue = (
					(world->rank != Rank::EXTRA) && (world->continues_used < CONTINUES_MAX)
				);
				if (menu.game_over_frames < FRAMES_BEFORE_PROMPT) {
					menu.game_over_frames++;
				} else if (menu.game_over_frames == FRAMES_BEFORE_PROMPT) {
					menu.game_over_frames += (pressed != 0);
				} else if (!may_continue || (confirmed && menu.selection)) {
					title.open_scores(world->rank, keep_score());
					leave_stage();
				} else if (confirmed) {
					keep_score();
					menu = {};
					world->continue_game();
					back_to_game();
				} else {
					choose(2);
				}
			} else if (
				(pressed & PSP_CTRL_START) && (world->phase == Phase::PLAYING)
			) {
				menu = {};
				menu.paused = true;
				audio::mixer.pause(true);
			} else {
				world->effects.reduced = (
					(settings.effects == save::EffectLevel::REDUCED) ||
					((settings.effects == save::EffectLevel::AUTOMATIC) && too_slow)
				);
				for (int i = 0; i < frames_due; i++) {
					// Slow moments of the original last several screen refreshes.
					if (slowdown_wait > 0) {
						slowdown_wait--;
					} else {
						game_frame(game_buttons);
						if (scene != Scene::STAGE) {
							break;
						}
					}
				}
				// Only play has movement to show between two frames.
				passed = ((world->phase == Phase::PLAYING)
					? (((slowdown - 1 - slowdown_wait) + pacer.passed()) / slowdown)
					: 1
				);
			}
		} else if (scene == Scene::ENDING) {
			if (menu.paused) {
				choose(2);
				if (
					(pressed & (PSP_CTRL_START | PSP_CTRL_CROSS)) ||
					(confirmed && !menu.selection)
				) {
					menu.paused = false;
					back_to_game();
					audio::mixer.pause(false);
				} else if (confirmed) {
					title.open_scores(world->rank, menu.best_place);
					leave_stage();
				}
			} else if (pressed & PSP_CTRL_START) {
				menu.paused = true;
				menu.selection = 0;
				audio::mixer.pause(true);
			} else {
				uint32_t end_buttons = game_buttons;
				uint32_t end_pressed = pressed;
#ifdef SCRIPTED_INPUT
				static int verdict_ticks = 0;
				if (SCRIPTED_INPUT == 1) {
					if (ending.phase() != Ending::Phase::VERDICT) {
						verdict_ticks = 0;
						end_buttons |= PSP_CTRL_CIRCLE;
					} else if ((++verdict_ticks >= 480) && ((verdict_ticks % 30) == 0)) {
						end_pressed |= PSP_CTRL_CIRCLE;
					}
				}
#endif
				const Ending::Action action = ending.update(end_buttons, end_pressed);
				if (action == Ending::Action::PLAY_STAFF_MUSIC) {
					sounds.load_ending_song(9);
					refresh_before = sceDisplayGetVcount();
				} else if (action == Ending::Action::DONE) {
					title.open_scores(world->rank, menu.best_place);
					leave_stage();
				}
			}
		}

		sceGuStart(GU_DIRECT, display_list);
		if (scene == Scene::STAGE) {
			view.draw(*world, draw_buffer, passed, (settings.shake && !menu.paused));
			hud::draw_panel(*world);
			hud::draw_messages(*world);
			if (menu.paused) {
				hud::draw_pause(menu.selection);
			} else if (world->phase == Phase::GAME_OVER) {
				hud::draw_game_over(
					*world, (menu.game_over_frames > 40), menu.selection
				);
			}
			if (settings.speed_shown || SPEED_ALWAYS_SHOWN) {
				hud::draw_speed(meter.shown_fps, meter.shown_ms);
			}
		} else if (scene == Scene::ENDING) {
			ending.draw();
			if (menu.paused) {
				hud::draw_ending_pause(menu.selection);
			}
			if (settings.speed_shown || SPEED_ALWAYS_SHOWN) {
				hud::draw_speed(meter.shown_fps, meter.shown_ms);
			}
		} else {
			sceGuClearColor(0xFF000000);
			sceGuClear(GU_COLOR_BUFFER_BIT);
			if (scene == Scene::TITLE) {
				title.draw(*picture);
				paint::number(
					FONT_SMALL, (layout::SCREEN_W - 6), 259, 0x80FFFFFF, BUILD
				);
			} else {
				data_error_draw(status);
			}
		}
		sceGuFinish();
		sceGuSync(0, 0);

		sceRtcGetCurrentTick(&now);
		const float work_ms = ((now - work_start) * 1000.0f / ticks_per_second);
		too_slow |= meter.picture(refreshes, work_ms);

		sceDisplayWaitVblankStart();
		draw_buffer = sceGuSwapBuffers();
	}

	sceGuTerm();
	sceKernelExitGame();
	return 0;
}
