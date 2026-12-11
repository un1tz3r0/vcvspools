#pragma once
#include "../filter.hpp"
#include "../sliceplayer.hpp"
#include "loopstate.hpp"

namespace spindles {

// FILTER (DESIGN §18.7): within ±2 % of centre off; below, a low-pass from 20 kHz down to 20 Hz; above, a high-pass
// from 20 Hz up to 20 kHz.
struct FilterSetting { spools::FilterType type = spools::FilterType::Off; float hz = 0; };
FilterSetting bimodalFilter(float filter);

float dbToGain(float db);  // <= -60 dB is silence

// Two voices, so a slice that rings past its slot overlaps the next one (DESIGN §18.7). A third start takes
// the older voice with a 2 ms fade, which is why there are three players.
class Voices {
public:
	static constexpr int kPlayers = 3;

	// Plays one slice of `audio` (the loop). The slice's frames come from `st`, so START/END OFS and DURATION apply:
	// DURATION above 1 plays on into the following audio, up to the end of the loop.
	void trigger(const spools::Audio* audio, const LoopState& st, int slice, float engineRate);
	void setPitchMod(float semitones) { pmod = semitones; }
	void stopAll() { for (auto& v : v) v.p.stop(0.002f); }
	void kill() { for (auto& v : v) v.p.kill(); }
	void process(float& l, float& r);
	int active() const;
	double position(int slice) const;  // newest playing voice of that slice, in loop frames, or -1

private:
	struct Voice {
		spools::SlicePlayer p;
		spools::VoiceFilter f;
		int slice = -1;
		long order = 0;
		double t = 0, length = 0;  // seconds played, seconds to play
		float attack = 0, decay = 0, gain = 1, pitch = 0, rateBase = 1, appliedPmod = 0;
	};
	Voice v[kPlayers];
	long counter = 0;
	float pmod = 0, sampleRate = 48000;
};

}
