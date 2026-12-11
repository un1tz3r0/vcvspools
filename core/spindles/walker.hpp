#pragma once
#include "clock.hpp"
#include "loopstate.hpp"

namespace spindles {

// Walks slots through the FIRST..LAST window in beat time, following LOOP MODE (DESIGN §18.4).
class Walker {
	int cur = -1, start = 0, dir = 1, played = 0, limit = 0;
	double slotEnd = 0, at = 0;
	bool pending = false;

	int step(const Window& w, LoopMode mode);

public:
	// Starts at `slot` once the beat reaches `beat`, for `count` slots (0 = until stopped).
	void begin(int slot, double beat, int count);
	void setLimit(int count) { limit = count; }
	void stop() { cur = -1; pending = false; }
	bool active() const { return cur >= 0 || pending; }
	bool waiting() const { return pending; }
	int slot() const { return cur; }
	int slotsPlayed() const { return played; }

	struct Event {
		int slot = -1;           // the slot that starts now, or -1
		double beats = 0;        // its length in beats
		double lateBeats = 0;    // how far past its start the beat already is
		bool wrapped = false;    // back at the start slot (the loop point)
		bool ended = false;      // stopped by LENGTH or ONE
	};
	// Moves to `beat`. framesPerBeat converts slice lengths in loop frames to beats.
	Event advance(double beat, const LoopState& st, const LoopSettings& s, double framesPerBeat);
};

// Tells gates from triggers (DESIGN §18.6): a pulse shorter than 10 ms is a trigger.
struct GateTracker {
	static constexpr double kTrigger = 0.010;
	bool high = false;
	double heldFor = 0;
	struct Edge { bool rise = false, trigger = false, release = false; };
	Edge process(bool gate, double dt) {
		Edge e;
		if (gate && !high) { e.rise = true; heldFor = 0; }
		if (!gate && high) (heldFor < kTrigger ? e.trigger : e.release) = true;
		if (gate) heldFor += dt;
		high = gate;
		return e;
	}
};

// Decides when playback starts and stops: PLAY with GATE unpatched, gates and triggers with it patched (DESIGN §18.6).
class Playback {
	Walker w;
	GateTracker gate;

public:
	struct In {
		bool gatePatched = false, gateHigh = false;
		int offset = 0;  // START CV slots, plus V/OCT semitones for gates
		int length = 8;  // slots a trigger plays
		int beatsPerBar = 4;
		double dt = 0;
		bool restart = false;  // another loop took over: start again at the next START QUANT point
		Transport::Out t;
	};
	Walker::Event process(const In& in, const LoopState& st, const LoopSettings& s, double framesPerBeat);
	bool needsTime() const { return w.active(); }
	const Walker& walker() const { return w; }
	void stop() { w.stop(); }
};

}
