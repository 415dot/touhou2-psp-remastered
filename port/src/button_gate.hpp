#pragma once

#include <cstdint>

// Keeps the button press that closed a menu from reaching the game. A blocked
// button counts again once it was released.
class ButtonGate {
public:
	void block(uint32_t held) { blocked = held; }

	// Call this with every new state of the buttons.
	uint32_t pass(uint32_t buttons) {
		blocked &= buttons;
		return (buttons & ~blocked);
	}

private:
	uint32_t blocked = 0;
};
