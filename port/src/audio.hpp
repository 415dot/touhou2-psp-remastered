#pragma once

#include "mixer.hpp"

// Plays what the mixer gives in a thread of its own. Without sound output the
// game still runs, silently.
namespace audio {

extern Mixer mixer;

void init();

}
