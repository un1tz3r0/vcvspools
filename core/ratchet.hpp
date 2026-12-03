#pragma once
#include <algorithm>
#include <cmath>
#include "pattern.hpp"

namespace spools {

// A clip's ratchet (DESIGN §16.4) after RATCHET and REPEAT: `hits` per step, `repeat` in all.
struct RatchetSpec { int hits = 1, repeat = 1; };
inline RatchetSpec ratchetFor(const Clip& c, float rateShift, float repeatShift) {
	return {ratchetHits(c.rate + int(std::lround(rateShift))), std::clamp(c.repeat + int(std::lround(repeatShift)), 1, kMaxRepeat)};
}

// Schedules the hits after a clip's first, in pattern beats. A new clip's launch replaces it.
class Ratchet {
public:
	void start(double beat, double interval, int repeat) {
		gap = std::max(1e-6, interval);
		next = beat + gap;
		left = std::max(0, repeat - 1);
	}
	void cancel() { left = 0; }
	// True when a hit is due at `beat`.
	bool process(double beat) {
		if (left <= 0 || beat < next) return false;
		left--;
		next += gap;
		return true;
	}
	int remaining() const { return left; }  // hits still to come
	double interval() const { return gap; }

private:
	double next = 0, gap = 1;
	int left = 0;
};

}
