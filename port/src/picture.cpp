#include "picture.hpp"

#include <pspgu.h>

#include "layout.hpp"

namespace {

struct PictureVertex {
	float u, v;
	float x, y, z;
};

}

void picture_draw(const data_file::Picture &picture) {
	constexpr float SOURCE_W = 640;
	constexpr float SOURCE_H = 400;
	constexpr float HALF_W = (SOURCE_W / 2);
	constexpr float W = (SOURCE_W * layout::SCREEN_H / SOURCE_H);
	constexpr float LEFT = ((layout::SCREEN_W - W) / 2);
	constexpr float MIDDLE = (layout::SCREEN_W / 2.0f);

	sceGuEnable(GU_TEXTURE_2D);
	sceGuClutMode(GU_PSM_8888, 0, 0xFF, 0);
	sceGuClutLoad(2, picture.palette);
	sceGuTexMode(GU_PSM_T4, 0, 0, GU_TRUE);
	sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
	sceGuTexFilter(GU_LINEAR, GU_LINEAR);
	for (int i = 0; i < 2; i++) {
		const float u = (i ? (data_file::PIECE_W - HALF_W) : 0);
		const float x = (i ? MIDDLE : LEFT);
		auto *v = static_cast<PictureVertex *>(
			sceGuGetMemory(2 * sizeof(PictureVertex))
		);
		v[0] = { u, 0, x, 0, 0 };
		v[1] = { (u + HALF_W), SOURCE_H, (x + (W / 2)), layout::SCREEN_H, 0 };
		sceGuTexImage(0, 512, 512, data_file::PIECE_W, picture.pieces[i]);
		sceGuDrawArray(
			GU_SPRITES,
			(GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_2D),
			2, nullptr, v
		);
	}
	sceGuDisable(GU_TEXTURE_2D);
}
