#pragma once

#include <atomic>
#include <cstdint>

#include "clip.hpp"

// Mixes one song and one sound effect, like the original's music driver.
// render() may run in another thread than the other functions.
class Mixer {
public:
	// Starts from the beginning. nullptr stops.
	void song(const clip::Clip *next) {
		request(song_request, next);
	}
	void effect(const clip::Clip *next) {
		request(effect_request, next);
	}
	// [output] gets [count] pairs of left and right samples.
	void render(int16_t *output, int count);

	// From 0 to 10.
	void volumes(int song, int effect) {
		song_volume.store(((song * FULL_VOLUME) / 10), std::memory_order_relaxed);
		effect_volume.store(((effect * FULL_VOLUME) / 10), std::memory_order_relaxed);
	}

private:
	// Out of 256. Together they rarely reach the limit of 16 bits.
	static constexpr int FULL_VOLUME = 190;

	struct Request {
		std::atomic<const clip::Clip *> clip { nullptr };
		std::atomic<uint32_t> number { 0 };
	};

	struct Voice {
		const clip::Clip *clip = nullptr;
		uint32_t request_seen = 0;
		uint32_t position = 0;
		uint32_t block = UINT32_MAX; // the one in [samples]
		int16_t samples[2][clip::BLOCK_SAMPLES];

		void update(const Request &request);
		void next(int &left, int &right);
	};

	static void request(Request &request, const clip::Clip *next) {
		request.clip.store(next, std::memory_order_relaxed);
		request.number.fetch_add(1, std::memory_order_release);
	}

	Request song_request;
	Request effect_request;
	std::atomic<int> song_volume { FULL_VOLUME };
	std::atomic<int> effect_volume { FULL_VOLUME };
	Voice song_voice;
	Voice effect_voice;
};
