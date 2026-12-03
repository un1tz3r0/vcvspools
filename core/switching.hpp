#pragma once
#include <algorithm>
#include <cmath>
#include "stepclock.hpp"

namespace spools {

// When a queued slot starts (DESIGN §15.4).
enum class LaunchAt : int { PatternEnd, Bar, Beat, Now };

inline bool launchDue(LaunchAt at, const StepClock::Out& st, int stepsPerBar, double beatsPerBar) {
	switch (at) {
		case LaunchAt::Now: return true;
		case LaunchAt::PatternEnd: return st.end;
		case LaunchAt::Bar: return st.edge && st.step % std::max(1, stepsPerBar) == 0;
		case LaunchAt::Beat: {
			const int perBeat = std::max(1, int(std::lround(stepsPerBar / std::max(1.0, beatsPerBar))));
			return st.edge && st.step % perBeat == 0;
		}
	}
	return false;
}

// SLT/PAT (DESIGN §15.4): 1 V/oct from C4 = slot 1, pattern 1. The octave picks the slot (clamped), the semitone
// within it the pattern (G and above stay on 8), and the PATTERN knob adds to the semitone, wrapping.
struct SlotPattern { int slot = 0, pattern = 0; };
inline SlotPattern decodeSlotPattern(float volts, int knobPattern, int slots = 8, int patterns = 8) {
	const int semis = int(std::lround(volts * 12.f));
	const int octave = int(std::floor(semis / 12.0));
	const int within = semis - octave * 12;
	SlotPattern sp;
	sp.slot = std::clamp(octave, 0, slots - 1);
	sp.pattern = (std::min(within, patterns - 1) + std::max(0, knobPattern)) % patterns;
	return sp;
}

// The first filled slot at or above `slot`, wrapping; -1 when every slot is empty.
inline int nextFilled(int slot, const bool* filled, int n) {
	for (int k = 0; k < n; k++) {
		const int s = (slot + k) % n;
		if (filled[s]) return s;
	}
	return -1;
}

}
