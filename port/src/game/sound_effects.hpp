#pragma once

#include <cstdint>

// Only one sound effect plays at a time. A new one replaces it if it is at
// least as important.
class SoundEffects {
public:
	static constexpr int NONE = -1;
	static constexpr int COUNT = 19;

	void play(int effect) {
		static constexpr uint8_t PRIORITIES[COUNT] = {
			0, 0, 32, 9, 2, 16, 5, 6, 48, 8, 9, 5, 16, 10, 17, 12, 32, 32, 16
		};
		if (playing == NONE) {
			playing = effect;
		} else if (PRIORITIES[playing] <= PRIORITIES[effect]) {
			playing = effect;
			frame = 0;
		}
	}

	// Call once per frame. Returns the effect to start now, or NONE.
	int update() {
		static constexpr uint8_t FRAMES[COUNT] = {
			0, 0, 36, 16, 4, 16, 8, 10, 48, 80, 24, 17, 11, 4, 80, 16, 48, 74, 32
		};
		if (playing == NONE) {
			return NONE;
		}
		const int started = ((frame == 0) ? playing : NONE);
		frame++;
		if (FRAMES[playing] < frame) {
			frame = 0;
			playing = NONE;
		}
		return started;
	}

private:
	int playing = NONE;
	int frame = 0;
};
