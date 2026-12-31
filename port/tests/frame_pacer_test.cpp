#include <cstdio>
#include "../src/frame_pacer.hpp"
#include "../src/layout.hpp"

int main() {
	// 1000 seconds of display refreshes must yield 1000 seconds of logic.
	FramePacer pacer;
	unsigned int logic = 0, held = 0, longest_hold = 0;
	for (int i = 0; i < 59940; i++) {
		if (pacer.advance_on_vblank()) {
			logic++;
			held = 0;
		} else if (++held > longest_hold) {
			longest_hold = held;
		}
	}
	const bool layout_ok = (int(layout::VIEW_W + 0.5f) == layout::HUD_LEFT);
	std::printf("logic=%u longest_hold=%u layout=%d\n", logic, longest_hold, layout_ok);
	return ((logic == 56423) && (longest_hold == 1) && layout_ok) ? 0 : 1;
}
