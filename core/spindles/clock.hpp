#pragma once
#include <cmath>
#include "../timebase.hpp"
#include "loopstate.hpp"

namespace spindles {

// MULT (DESIGN §18.5): knob in octaves (-2..2) plus CV. Steps: /4 /3 /2 ×1 ×2 ×3 ×4, 1 V per step.
// Continuous: 2^(knob + cv), ×1/4..×4.
double multiplier(float knob, float cv, bool steps);

// Beats between allowed starts: 0 = now.
double quantBeats(StartQuant q, int beatsPerBar);
// The first start point at or after `beat`.
double nextStart(double beat, double grid);

// Transport (DESIGN §18.5): beat position in quarter notes, internal or from CLOCK, scaled by MULT.
class Transport {
	spools::TimeBase tb;
	double beat = 0, lastTb = 0;
	bool running = false, wasRunning = false;

public:
	struct In {
		bool clockPatched = false, clockEdge = false;
		bool runPatched = false, runHigh = false;
		bool playToggle = false, resetEdge = false;
		bool keepTime = false;  // advance even when stopped (a gate is playing)
		double mult = 1, bpm = 120;
		int ppqn = 4;
	};
	struct Out {
		double beat = 0, dBeat = 0;
		bool running = false, started = false, reset = false;
		bool clockTick = false;  // a pulse of the loop's own clock at ppqn, while running
	};
	Out process(const In& in, double dt);
	double bpm(double mult) const { return tb.bpm() * mult; }
	bool externallyClocked() const { return tb.clocked(); }
	bool isRunning() const { return running; }
	void setRunning(bool r) { running = r; }
	double position() const { return beat; }
};

}
