#pragma once
#include <algorithm>
#include <cmath>
#include "pattern.hpp"

namespace spools {

// MULT positions (DESIGN §15.1): ×1/8 .. ×8 in powers of two.
constexpr int kMultSteps = 7;
inline double multFactor(int index) { return std::ldexp(1.0, std::clamp(index, 0, kMultSteps - 1) - 3); }
// RATE (DESIGN §16.2): -2..2 octaves of tempo, ×1/4 … ×4, always applied on top of CLOCK or the internal tempo.
inline double rateFactor(float octaves) { return std::exp2(std::clamp(double(octaves), -2.0, 2.0)); }

inline double stepBeats(const Pattern& p, double beatsPerBar) { return beatsPerBar / gridStepsPerBar(p.opt.grid); }

// Whether a pattern with start setting `startAt` (DESIGN §16.3) may begin now: at once, when pattern time
// crossed a multiple of its start grid between `prev` and `now` (beats), or when the playing pattern ended.
inline bool startDue(int startAt, double prev, double now, double beatsPerBar, bool patternEnd) {
	const double bars = startBars(startAt);
	if (bars < 0) return patternEnd;
	if (bars == 0) return true;
	const double period = bars * beatsPerBar;
	return std::floor(now / period) != std::floor(prev / period);
}

// Pattern step counter (DESIGN §15.3, §16.3). Advanced by pattern beats, so changing MULT, RATE or the grid
// never jumps the step. Plays the step loop range `loops` times, then on to the end. OFFSET shifts where it
// reads by up to one pattern cycle either way.
class PatternClock {
public:
	struct Out {
		int step = 0;
		bool edge = false;   // a new step started on this sample
		bool start = false;  // the first sample after start(): the clip under the step should sound
		bool end = false;    // the pattern wrapped (END)
		double frac = 0;     // 0..1 through the current step
		double stepBeats = 0.25;
	};

	Out process(double dBeat, const Pattern& p, double beatsPerBar, float offset) {
		Out o;
		o.stepBeats = stepBeats(p, beatsPerBar);
		const int steps = std::max(1, p.steps);
		if (fresh) {
			fresh = false;
			o.start = o.edge = true;
		}
		else {
			const double was = pos;
			pos += std::max(0.0, dBeat) / o.stepBeats;
			o.edge = std::floor(pos) != std::floor(was);
			const int from = std::clamp(p.opt.loopFrom, 0, steps - 1), back = std::clamp(p.loopEnd(), from, steps - 1) + 1;
			if (was < back && pos >= back && (p.opt.loops == 0 || loopsDone + 1 < p.opt.loops)) {
				pos -= back - from;
				loopsDone++;
				o.edge = true;
			}
			if (pos >= steps) {
				pos = std::fmod(pos, double(steps));
				loopsDone = 0;
				o.end = o.edge = true;
			}
		}
		double r = std::fmod(pos + std::clamp(offset, -1.f, 1.f) * steps, double(steps));
		if (r < 0) r += steps;
		o.step = std::min(int(r), steps - 1);
		o.frac = r - o.step;
		o.edge |= o.step != last;
		last = o.step;
		return o;
	}

	// Starts over at `steps` (fractional) into the pattern on the next sample.
	void start(double steps = 0) {
		pos = std::max(0.0, steps);
		loopsDone = 0;
		fresh = true;
	}
	double position() const { return pos; }  // steps, before OFFSET

private:
	bool fresh = true;
	double pos = 0;
	int loopsDone = 0, last = -1;
};

}
