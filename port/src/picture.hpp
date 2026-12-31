#pragma once

#include "data_file.hpp"

// Draws a 640x400 picture whole, at 435x272 in the middle of the screen.
// Call between sceGuStart() and sceGuFinish().
void picture_draw(const data_file::Picture &picture);
