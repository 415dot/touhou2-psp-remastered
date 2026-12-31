#include "mixer.hpp"

static int16_t limited(int value) {
	return ((value > 32767) ? 32767 : (value < -32768) ? -32768 : value);
}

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

void Mixer::Voice::next(int &left, int &right) {
	left = right = 0;
	if (!clip) {
		return;
	}
	if (position >= clip->samples) {
		if ((clip->loop_start < 0) || !clip->samples) {
			clip = nullptr;
			return;
		}
		position = clip->loop_start;
	}
	const uint32_t wanted = (position / clip::BLOCK_SAMPLES);
	if (wanted != block) {
		block = wanted;
		for (uint32_t i = 0; i < clip->channels; i++) {
			clip::decode(clip->blocks()[(block * clip->channels) + i], samples[i]);
		}
	}
	const uint32_t at = (position++ % clip::BLOCK_SAMPLES);
	left = samples[0][at];
	right = samples[clip->channels - 1][at];
}

void Mixer::render(int16_t *output, int count) {
	const bool pausing = paused.load(std::memory_order_relaxed);
	song_voice.update(song_request);
	song_number.store(song_voice.request_seen, std::memory_order_release);
	effect_voice.update(effect_request);
	const int song = song_volume.load(std::memory_order_relaxed);
	const int effect = effect_volume.load(std::memory_order_relaxed);
	for (int i = 0; i < count; i++) {
		gain += ((pausing ? (gain > 0) : (gain < FULL_GAIN)) * (pausing ? -1 : 1));
		if (!gain) {
			output[(i * 2) + 0] = output[(i * 2) + 1] = 0;
			continue;
		}
		int song_left, song_right, effect_left, effect_right;
		song_voice.next(song_left, song_right);
		effect_voice.next(effect_left, effect_right);
		output[(i * 2) + 0] = limited(
			((((song_left * song) + (effect_left * effect)) >> 8) * gain) / FULL_GAIN
		);
		output[(i * 2) + 1] = limited(
			((((song_right * song) + (effect_right * effect)) >> 8) * gain) / FULL_GAIN
		);
	}
}
