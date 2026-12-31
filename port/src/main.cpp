// Title picture, then Stage 1.
#include <cstdio>
#include <memory>

#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspgu.h>
#include <pspkernel.h>
#include <psppower.h>
#include <psprtc.h>

#include "audio.hpp"
#include "data_file.hpp"
#include "frame_pacer.hpp"
#include "gu_text.hpp"
#include "hud.hpp"
#include "input.hpp"
#include "layout.hpp"
#include "picture.hpp"
#include "stage_view.hpp"

PSP_MODULE_INFO("TH02_PSP", PSP_MODULE_USER, 0, 1);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
// Leave 4 MB outside the heap for thread stacks and file buffers. Newer SDKs
// only honour the threshold; older ones only honour the negative size.
PSP_HEAP_SIZE_KB(-4096);
PSP_HEAP_THRESHOLD_SIZE_KB(4096);

namespace {

constexpr int BUILD = 8;
constexpr int BUFFER_W = 512;
constexpr unsigned int WHITE = 0xFFFFFFFF;
constexpr unsigned int GREY = 0xFFB0B0B0;
constexpr unsigned int RED = 0xFF4040FF;

constexpr int CONTINUES_MAX = 3;

enum class Scene { TITLE, STAGE, DATA_ERROR };

// Things that stop the stage and wait for the player.
struct Menu {
	bool paused = false;
	int game_over_frames = 0;
	int selection = 0;
};

// Measures the game's speed while it is running, and the work per refresh.
struct Meter {
	u64 started = 0;
	unsigned int frames = 0;
	float fps = 0;
	float work_ms_max = 0;
};

volatile bool running = true;
unsigned int __attribute__((aligned(16))) display_list[32768];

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
		stage = data_file::clip("song.stage0");
		boss = data_file::clip("song.boss1");
		bool complete = (title && stage && boss);
		for (int i = 0; i < SoundEffects::COUNT; i++) {
			char name[24];
			std::snprintf(name, sizeof(name), "effect%d", i);
			effects[i] = data_file::clip(name);
			complete = (complete && effects[i]);
		}
		return complete;
	}
};

void readout_draw(const Meter &meter) {
	gu_text::print(37, 31, 0xFF808080, "Build %d", BUILD);
	gu_text::print(
		37, 32, 0xFF808080, "%5.2f fps %5.2f ms", double(meter.fps),
		double(meter.work_ms_max)
	);
}

#ifdef SCRIPTED_INPUT
// Test builds: 1 plays the stage by itself, faster, and never loses a life.
// 2 shows the menus and stands still until it loses its last life.
constexpr int STEPS_PER_FRAME = ((SCRIPTED_INPUT == 2) ? 1 : 4);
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
	const bool boss = (world.boss_active || world.midboss_active);
	const int target = (boss ? (world.boss.x + 16) : (208 + sin256(frames / 2) / 2));
	const int x = world.player.left;
	return (
		KEY_SHOT | ((x < (target - 4)) ? KEY_RIGHT : 0) |
		((x > (target + 4)) ? KEY_LEFT : 0) |
		(((world.stage_frame == 1200) || (world.stage_frame == 5000)) ? KEY_BOMB : 0)
	);
}
#else
constexpr int STEPS_PER_FRAME = 1;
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
	graphics_init();

	data_file::Status status = data_file::load("TH02.DAT");
	const auto *title = data_file::picture("title");
	StageData stage_data;
	Sounds sounds;
	StageView view;
	Scene scene = Scene::TITLE;
	if (
		!title || !data_file::stage(stage_data) ||
		!sounds.load() || !view.init() || !hud::init()
	) {
		scene = Scene::DATA_ERROR;
		if (status == data_file::Status::OK) {
			status = data_file::Status::DAMAGED;
		}
	}

	audio::init();
	if (scene == Scene::TITLE) {
		audio::mixer.song(sounds.title);
	}

	std::unique_ptr<World> world;
	Rank rank = Rank::NORMAL;
	int32_t hiscore = 0;
	Menu menu;
	int slowdown_wait = 0;
	unsigned int loops = 0;
	uint32_t buttons_before = 0;
	void *draw_buffer = nullptr;
	FramePacer pacer;
	Meter meter;
	const float ticks_per_second = sceRtcGetTickResolution();

	const auto restart_meter = [&](u64 now) {
		meter.frames = 0;
		meter.work_ms_max = 0;
		meter.started = now;
	};
	const auto leave_stage = [&] {
		hiscore = ((world->score > hiscore) ? world->score : hiscore);
		scene = Scene::TITLE;
		audio::mixer.effect(nullptr);
		audio::mixer.song(sounds.title);
	};

	while (running) {
		u64 work_start, now;
		sceRtcGetCurrentTick(&work_start);

		loops++;
		const uint32_t buttons = input_read();
		const uint32_t pressed = (buttons & ~buttons_before);
		buttons_before = buttons;
		const bool confirmed = (pressed & (PSP_CTRL_START | PSP_CTRL_CROSS));
		const bool moved = (pressed & (PSP_CTRL_UP | PSP_CTRL_DOWN));
		const bool advance = pacer.advance_on_vblank();

		if (scene == Scene::TITLE) {
			if (pressed & PSP_CTRL_RIGHT) {
				rank = Rank((int(rank) + 1) % 4);
			} else if (pressed & PSP_CTRL_LEFT) {
				rank = Rank((int(rank) + 3) % 4);
			}
			if (confirmed) {
				// The original seeds its random numbers from a running counter, too.
				world = std::make_unique<World>(stage_data, rank, loops, hiscore);
				menu = {};
				slowdown_wait = 0;
				restart_meter(work_start);
				scene = Scene::STAGE;
				audio::mixer.song(sounds.stage);
			}
		} else if (scene == Scene::STAGE) {
			if (menu.paused) {
				if (moved) {
					menu.selection ^= 1;
				}
				if ((pressed & PSP_CTRL_START) || (confirmed && !menu.selection)) {
					menu.paused = false;
					restart_meter(work_start);
				} else if (confirmed) {
					leave_stage();
				}
			} else if (world->phase == Phase::GAME_OVER) {
				constexpr int FRAMES_BEFORE_PROMPT = 40;
				const bool may_continue = (world->continues_used < CONTINUES_MAX);
				if (menu.game_over_frames < FRAMES_BEFORE_PROMPT) {
					menu.game_over_frames++;
				} else if (menu.game_over_frames == FRAMES_BEFORE_PROMPT) {
					menu.game_over_frames += (pressed != 0);
				} else if (!may_continue || (confirmed && menu.selection)) {
					leave_stage();
				} else if (confirmed) {
					menu = {};
					hiscore = ((world->score > hiscore) ? world->score : hiscore);
					world->continue_game();
				} else if (moved) {
					menu.selection ^= 1;
				}
			} else if (world->phase == Phase::FINISHED) {
				if (confirmed) {
					leave_stage();
				}
			} else if ((pressed & PSP_CTRL_START) &&
				(world->phase == Phase::PLAYING)) {
				menu = {};
				menu.paused = true;
			} else if (advance) {
				// Slow moments of the original last several screen refreshes.
				if (slowdown_wait > 0) {
					slowdown_wait--;
				} else {
					for (int i = 0; i < STEPS_PER_FRAME; i++) {
						const Music music_before = world->music;
						world->step(stage_keys(*world, buttons));
						if (world->music != music_before) {
							audio::mixer.song(sounds.boss);
						}
						if (world->sound_started != SoundEffects::NONE) {
							audio::mixer.effect(sounds.effects[world->sound_started]);
						}
					}
					slowdown_wait = (world->slowdown - 1);
				}
				meter.frames++;
			}
		}

		sceGuStart(GU_DIRECT, display_list);
		if (scene == Scene::STAGE) {
			view.draw(*world, draw_buffer);
			// The playfield covers its own part of the screen completely.
			sceGuScissor(
				layout::HUD_LEFT, 0, layout::SCREEN_W, layout::SCREEN_H
			);
			sceGuClearColor(0xFF000000);
			sceGuClear(GU_COLOR_BUFFER_BIT);
			sceGuScissor(0, 0, layout::SCREEN_W, layout::SCREEN_H);
			hud::draw_sidebar(*world);
			hud::draw_messages(*world);
			if (menu.paused) {
				hud::draw_pause(menu.selection);
			} else if (world->phase == Phase::GAME_OVER) {
				hud::draw_game_over(
					*world, (menu.game_over_frames > 40), menu.selection
				);
			} else if (world->phase == Phase::FINISHED) {
				gu_text::print(5, 15, WHITE, "End of the test version.");
				gu_text::print(5, 17, GREY, "Press Start or Cross.");
			}
			readout_draw(meter);
		} else {
			sceGuClearColor(0xFF000000);
			sceGuClear(GU_COLOR_BUFFER_BIT);
			if (scene == Scene::TITLE) {
				picture_draw(*title);
				gu_text::print(
					22, 31, WHITE, "Start: play    < %s >", hud::rank_name(rank)
				);
			} else {
				data_error_draw(status);
			}
		}
		sceGuFinish();
		sceGuSync(0, 0);

		sceRtcGetCurrentTick(&now);
		const float work_ms = ((now - work_start) * 1000.0f / ticks_per_second);
		if (work_ms > meter.work_ms_max) {
			meter.work_ms_max = work_ms;
		}
		const float seconds = ((now - meter.started) / ticks_per_second);
		if (!menu.paused && (seconds >= 1.0f)) {
			meter.fps = (meter.frames / seconds);
		}

		sceDisplayWaitVblankStart();
		draw_buffer = sceGuSwapBuffers();
	}

	sceGuTerm();
	sceKernelExitGame();
	return 0;
}
