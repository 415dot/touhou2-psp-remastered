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
#if SCRIPTED_INPUT == 2
		// Looks at every page first, then plays on Hard.
		{ 180, 0 }, { 185, PSP_CTRL_DOWN }, { 240, 0 }, { 245, PSP_CTRL_CIRCLE },
		{ 420, 0 }, { 425, PSP_CTRL_CROSS }, { 480, 0 }, { 485, PSP_CTRL_DOWN },
		{ 540, 0 }, { 545, PSP_CTRL_CIRCLE }, { 600, 0 }, { 605, PSP_CTRL_LEFT },
		{ 780, 0 }, { 785, PSP_CTRL_CROSS }, { 840, 0 }, { 845, PSP_CTRL_UP },
		{ 850, 0 }, { 855, PSP_CTRL_UP }, { 900, 0 }, { 905, PSP_CTRL_CIRCLE },
		{ 910, 0 }, { 915, PSP_CTRL_DOWN }, { 1080, 0 }, { 1085, PSP_CTRL_CIRCLE },
		{ 1200, 0 }, { 1205, PSP_CTRL_DOWN }, { 1320, 0 }, { 1325, PSP_CTRL_CIRCLE },
		{ 1400, 0 }, { 1405, PSP_CTRL_START }, // pauses
		{ 1580, 0 }, { 1585, PSP_CTRL_DOWN }, { 1760, 0 }, { 1765, PSP_CTRL_UP },
		{ 1800, 0 }, { 1805, PSP_CTRL_CIRCLE }, // resumes
#elif SCRIPTED_INPUT == 3
		// Title -> Extra Start -> Type C -> play.
		{ 120, 0 }, { 125, PSP_CTRL_DOWN },
		{ 180, 0 }, { 185, PSP_CTRL_CIRCLE },
		{ 240, 0 }, { 245, PSP_CTRL_DOWN },
		{ 260, 0 }, { 265, PSP_CTRL_DOWN },
		{ 320, 0 }, { 325, PSP_CTRL_CIRCLE },
#else
		// Start -> Rank -> Shot Type (choose Type B) -> play.
		{ 120, 0 }, { 125, PSP_CTRL_START },
		{ 180, 0 }, { 185, PSP_CTRL_START },
		{ 240, 0 }, { 245, PSP_CTRL_DOWN },
		{ 300, 0 }, { 305, PSP_CTRL_START },
#endif
		{ 0xFFFFFFFF, 0 }, // the test build plays on its own from here
	};
	static unsigned int calls = 0;
	calls++;
	if ((SCRIPTED_INPUT == 2) && (calls > 2200) && ((calls % 200) < 5)) {
		return PSP_CTRL_CIRCLE; // continues after each game over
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
		((buttons & PSP_CTRL_CIRCLE) ? KEY_SHOT : 0) |
		((buttons & PSP_CTRL_CROSS) ? KEY_BOMB : 0) |
		((buttons & (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER)) ? KEY_SLOW : 0)
	);
}
