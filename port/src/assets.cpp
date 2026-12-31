#include "assets.hpp"

#include <pspgu.h>
#include <pspkernel.h>

#define EMBED(name, file) \
	asm( \
		".section .rodata\n.balign 64\n.global asset_" name "\n" \
		"asset_" name ":\n.incbin \"" file "\"\n.balign 64\n.previous\n" \
	)

EMBED("effects", ASSETS_DIR "/effects.bin");
EMBED("fonts", ASSETS_DIR "/fonts.bin");
EMBED("icons", ASSETS_DIR "/icons.bin");
EMBED("panel", ASSETS_DIR "/panel.bin");
#ifdef LOGO_FILE
EMBED("logo", LOGO_FILE);
EMBED("panel_logo", PANEL_LOGO_FILE);
#endif

namespace assets {

#ifdef LOGO_FILE
extern const uint8_t LOGO_PIXELS[] asm("asset_logo");
const uint8_t *const LOGO = LOGO_PIXELS;
extern const uint8_t PANEL_LOGO_PIXELS[] asm("asset_panel_logo");
const uint8_t *const PANEL_LOGO = PANEL_LOGO_PIXELS;
#else
const uint8_t *const LOGO = nullptr;
const uint8_t *const PANEL_LOGO = nullptr;
#endif

}

namespace {

unsigned int __attribute__((aligned(64))) levels_256[256];
unsigned int __attribute__((aligned(64))) levels_16[16];

}

void assets::init() {
	for (unsigned int i = 0; i < 256; i++) {
		levels_256[i] = ((i << 24) | 0xFFFFFF);
	}
	for (unsigned int i = 0; i < 16; i++) {
		levels_16[i] = (((i * 17) << 24) | 0xFFFFFF);
	}
	sceKernelDcacheWritebackAll();
}

void assets::use_effects() {
	sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
	sceGuClutLoad((256 / 8), levels_256);
	sceGuTexMode(GU_PSM_T8, 0, 0, GU_TRUE);
	sceGuTexImage(0, 256, 512, 256, EFFECTS);
	sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
	sceGuTexFilter(GU_LINEAR, GU_LINEAR);
}

void assets::use_fonts() {
	sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
	sceGuClutLoad((16 / 8), levels_16);
	sceGuTexMode(GU_PSM_T4, 0, 0, GU_TRUE);
	sceGuTexImage(0, 512, 512, 512, FONTS);
	sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
	sceGuTexFilter(GU_NEAREST, GU_NEAREST);
}
