#include "audio.hpp"

#include <pspaudio.h>
#include <pspkernel.h>

namespace {

// 12 ms. A sound starts at most two of these after it was asked for.
constexpr int BUFFER_SAMPLES = 512;
constexpr int PRIORITY = 0x12; // before the game's main thread, which has 0x20

int channel = -1;
int16_t __attribute__((aligned(64))) buffers[2][BUFFER_SAMPLES * 2];

int audio_thread(SceSize, void *) {
	for (int buffer = 0;; buffer ^= 1) {
		audio::mixer.render(buffers[buffer], BUFFER_SAMPLES);
		sceAudioOutputBlocking(channel, PSP_AUDIO_VOLUME_MAX, buffers[buffer]);
	}
	return 0;
}

}

Mixer audio::mixer;

void audio::init() {
	channel = sceAudioChReserve(
		PSP_AUDIO_NEXT_CHANNEL, BUFFER_SAMPLES, PSP_AUDIO_FORMAT_STEREO
	);
	if (channel < 0) {
		return;
	}
	const int thread = sceKernelCreateThread(
		"audio", audio_thread, PRIORITY, 0x2000, PSP_THREAD_ATTR_USER, nullptr
	);
	if (thread >= 0) {
		sceKernelStartThread(thread, 0, nullptr);
	}
}
