#include "mixer.hpp"

// Out of 256. Together they rarely reach the limit of 16 bits.
constexpr int SONG_VOLUME = 190;
constexpr int EFFECT_VOLUME = 190;

void Mixer::Voice::update(const Request &request) {
	const uint32_t number = request.number.load(std::memory_order_acquire);
	if (number == request_seen) {
		return;
	}
	request_seen = number;
	clip = request.clip.load(std::memory_order_relaxed);
	position = 0;
	block = UINT32_MAX;
}

int Mixer::Voice::next() {
	if (!clip) {
		return 0;
	}
	if (position >= clip->samples) {
		if ((clip->loop_start < 0) || !clip->samples) {
			clip = nullptr;
			return 0;
		}
		position = clip->loop_start;
	}
	const uint32_t wanted = (position / clip::BLOCK_SAMPLES);
	if (wanted != block) {
		block = wanted;
		clip::decode(clip->blocks()[block], samples);
	}
	return samples[position++ % clip::BLOCK_SAMPLES];
}

void Mixer::render(int16_t *output, int count) {
	song_voice.update(song_request);
	effect_voice.update(effect_request);
	for (int i = 0; i < count; i++) {
		int value = (song_voice.next() * SONG_VOLUME);
		value += (effect_voice.next() * EFFECT_VOLUME);
		value >>= 8;
		output[i] = ((value > 32767) ? 32767 : (value < -32768) ? -32768 : value);
	}
}
