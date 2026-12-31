#pragma once

// Fixed-width 8x8 text drawn by the Graphics Engine from a 4-bit palette
// texture, using the public font data that ships with PSPSDK.
namespace gu_text {
void init();
// Call between sceGuStart() and sceGuFinish(). [column] and [row] count
// 8-pixel cells from the top-left corner of the screen.
void print(int column, int row, unsigned int color, const char *format, ...)
	__attribute__((format(printf, 4, 5)));

// Draws at a position in pixels. Letters are [advance] pixels apart.
void print_at(
	int x, int y, int advance, unsigned int color, const char *text, int length
);
}
