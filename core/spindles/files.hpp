#pragma once
#include <memory>
#include <string>
#include <vector>
#include "../audio.hpp"
#include "loopstate.hpp"

namespace spindles {

std::string sidecarPath(const std::string& audioPath);  // "<audio path>.spindles.json" (DESIGN §18.11)

// A copy of `span` of `source`, for playback and analysis.
std::shared_ptr<spools::Audio> cropAudio(const spools::Audio& source, Span span);

// The loop as an Acidized WAV: acid chunk with its tempo and beats, a cue at every slice start, the whole loop looped.
std::vector<uint8_t> exportAcidWav(const spools::Audio& loop, const LoopState& st, double bpm, int bars, int beatsPerBar);

// Holds writes back until changes have been quiet for `delay` seconds.
struct Debounce {
	double delay = 1, due = -1;
	void touch(double now) { due = now + delay; }
	bool ready(double now) {
		if (due < 0 || now < due) return false;
		due = -1;
		return true;
	}
};

}
