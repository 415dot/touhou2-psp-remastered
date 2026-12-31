#pragma once

#include <cstdint>

// The buttons held right now, as PSP_CTRL_* values. The analog stick is merged
// into the D-pad directions.
uint32_t input_read();

// Converts held buttons to the game's keys.
uint8_t input_keys(uint32_t buttons);
