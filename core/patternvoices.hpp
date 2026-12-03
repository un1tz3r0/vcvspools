#pragma once
#include "clipsequencer.hpp"
#include "voice.hpp"

namespace spools {

// The pattern engine's voices (DESIGN §15.3). One voice plays the current clip; a clip longer than 1.0 leaves
// its voice sounding as a looped tail under the next clip, which takes a free voice or the oldest tail.
class PatternVoices {
public:
	static constexpr int kVoices = 4;

	struct Launch {
		int semitones = 0;        // INDEX
		float length = 1;         // the clip's length times LENGTH: a multiple of `gapSeconds`
		double gapSeconds = 0;    // time to the next clip
		double elapsedBeats = 0;  // pattern beats since the clip's step, when starting mid-clip (Continue)
	};

	void launch(const Launch& l) { pending = l; hasPending = true; }
	// `beat` is pattern time (beats x MULT); `slotPeriod` the seconds per pattern beat.
	VoiceOut process(double beat, double slotPeriod, const Loop& l, const VoiceParams& vp, float engineRate);
	void reset();

	int main() const { return current; }
	bool playing(int v) const { return busy[v]; }
	bool isTail(int v) const { return tailLeft[v] >= 0; }
	const Voice& voice(int v) const { return voices[v]; }
	int slice(int v) const { return slices[v]; }

private:
	Voice voices[kVoices];
	ClipSequencer seq;
	Launch pending;
	bool hasPending = false;
	int current = 0;
	float length = 1;                     // of the clip on the main voice
	double gap = 0;
	double mainLeft = -1;                 // seconds until a short clip is released, < 0 when not counting
	double tailLeft[kVoices] = {-1, -1, -1, -1};  // seconds left on each tail, < 0 for none
	long tailOrder[kVoices] = {};
	long tails = 0;
	bool busy[kVoices] = {};
	int slices[kVoices] = {-1, -1, -1, -1};

	int freeVoice() const;
};

}
