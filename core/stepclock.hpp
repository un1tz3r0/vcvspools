#pragma once
#include <algorithm>
#include <cmath>

namespace spools {

// MULT positions (DESIGN §15.1): ×1/8 .. ×8 in powers of two.
constexpr int kMultSteps = 7;
inline double multFactor(int index) { return std::ldexp(1.0, std::clamp(index, 0, kMultSteps - 1) - 3); }
// RATE (DESIGN §16.2): -2..2 octaves of tempo, ×1/4 … ×4, always applied on top of CLOCK or the internal tempo.
inline double rateFactor(float octaves) { return std::exp2(std::clamp(double(octaves), -2.0, 2.0)); }

// Pattern step counter (DESIGN §15.3). Follows the TimeBase beat, so call it after TimeBase::process on the
// same sample. Position is advanced by beat deltas, so changing MULT or the grid never jumps the step.
class StepClock {
public:
	struct Settings {
		int stepsPerBar = 16;    // grid divisions
		double beatsPerBar = 4;  // quarter notes
		double mult = 1;         // MULT factor
		int patternSteps = 16;
	};
	struct Out {
		int step = 0;
		bool edge = false;  // a new step started on this sample
		bool end = false;   // the pattern wrapped back to step 0 on this sample (END)
		double frac = 0;    // 0..1 through the current step
		double stepBeats = 0.25;
	};

	Out process(double beat, bool reset, const Settings& s) {
		Out o;
		o.stepBeats = s.beatsPerBar / std::max(1, s.stepsPerBar) / std::max(1e-6, s.mult);
		const int steps = std::max(1, s.patternSteps);
		if (!started || reset) {
			started = true;
			pos = 0;
			step = 0;
			o.edge = true;
		}
		else {
			pos += std::max(0.0, beat - lastBeat) / o.stepBeats;
			if (pos >= 1) {
				const long whole = long(std::floor(pos));
				pos -= double(whole);
				const long next = step + whole;
				o.end = next >= steps;
				step = int(next % steps);
				o.edge = true;
			}
			else if (step >= steps) {  // the pattern got shorter under us
				step = 0;
				o.end = o.edge = true;
			}
		}
		lastBeat = beat;
		o.step = step;
		o.frac = pos;
		return o;
	}

	void restart() { started = false; }
	int current() const { return step; }

private:
	bool started = false;
	double pos = 0, lastBeat = 0;
	int step = 0;
};

}
