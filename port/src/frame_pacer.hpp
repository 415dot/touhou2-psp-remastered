#pragma once
#include <cstdint>

// Decides on each PSP vblank whether the game logic should advance.
// The original runs at 56.423 fps; the PSP refreshes at about 59.94 Hz.
class FramePacer {
public:
	static constexpr uint32_t LOGIC_MILLIHZ = 56423;
	static constexpr uint32_t DISPLAY_MILLIHZ = 59940;

	bool advance_on_vblank() {
		accumulated += LOGIC_MILLIHZ;
		if (accumulated < DISPLAY_MILLIHZ) {
			return false;
		}
		accumulated -= DISPLAY_MILLIHZ;
		return true;
	}

	// How much of the time until the next frame of the game has passed.
	float passed() const {
		return (float(accumulated) / DISPLAY_MILLIHZ);
	}

private:
	uint32_t accumulated = 0;
};
