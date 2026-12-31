// Checks that a button that closes a menu doesn't reach the game.
#include <cstdio>

#include "../src/button_gate.hpp"

int main() {
	constexpr uint32_t CROSS = 1, LEFT = 2;
	ButtonGate gate;
	bool ok = (gate.pass(CROSS) == CROSS);
	gate.block(CROSS);
	ok &= (gate.pass(CROSS) == 0);
	ok &= (gate.pass(CROSS | LEFT) == LEFT);
	ok &= (gate.pass(LEFT) == LEFT); // released
	ok &= (gate.pass(CROSS) == CROSS);
	std::printf("button_gate: %s\n", ok ? "ok" : "FAILED");
	return !ok;
}
