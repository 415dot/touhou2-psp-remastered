#include "input.hpp"

#include <pspctrl.h>

#include "game/world.hpp"

#ifdef SCRIPTED_INPUT
// Test build: plays fixed button presses instead of reading the console.
uint32_t input_read() {
	struct Step {
		unsigned int until_call;
		uint32_t buttons;
	};
	static constexpr Step STEPS[] = {
		{ 60, 0 },
#if SCRIPTED_INPUT == 2
		{ 65, PSP_CTRL_RIGHT }, // to Hard
		{ 180, 0 },
#endif
		{ 185, PSP_CTRL_START },
#if SCRIPTED_INPUT == 2
		{ 400, 0 },
		{ 405, PSP_CTRL_START }, // pauses
		{ 580, 0 },
		{ 585, PSP_CTRL_DOWN },
		{ 760, 0 },
		{ 765, PSP_CTRL_UP },
		{ 800, 0 },
		{ 805, PSP_CTRL_CROSS }, // resumes
#endif
		{ 0xFFFFFFFF, 0 }, // the test build plays on its own from here
	};
	static unsigned int calls = 0;
	calls++;
	if ((SCRIPTED_INPUT == 2) && (calls > 1200) && ((calls % 200) < 5)) {
		return PSP_CTRL_CROSS; // continues after each game over
	}
	for (const auto &step : STEPS) {
		if (calls <= step.until_call) {
			return step.buttons;
		}
	}
	return 0;
}
#else
uint32_t input_read() {
	constexpr int DEADZONE = 48;
	SceCtrlData pad = {};
	sceCtrlPeekBufferPositive(&pad, 1);
	uint32_t buttons = pad.Buttons;
	const int x = (pad.Lx - 128);
	const int y = (pad.Ly - 128);
	if (x < -DEADZONE) buttons |= PSP_CTRL_LEFT;
	if (x > +DEADZONE) buttons |= PSP_CTRL_RIGHT;
	if (y < -DEADZONE) buttons |= PSP_CTRL_UP;
	if (y > +DEADZONE) buttons |= PSP_CTRL_DOWN;
	return buttons;
}
#endif

uint8_t input_keys(uint32_t buttons) {
	return (
		((buttons & PSP_CTRL_UP) ? KEY_UP : 0) |
		((buttons & PSP_CTRL_DOWN) ? KEY_DOWN : 0) |
		((buttons & PSP_CTRL_LEFT) ? KEY_LEFT : 0) |
		((buttons & PSP_CTRL_RIGHT) ? KEY_RIGHT : 0) |
		((buttons & PSP_CTRL_CROSS) ? KEY_SHOT : 0) |
		((buttons & PSP_CTRL_CIRCLE) ? KEY_BOMB : 0)
	);
}
