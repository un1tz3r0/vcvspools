#pragma once
#include "loop.hpp"
#include "sequencer.hpp"

namespace spools {

// Index into `slices` for an INDEX semitone (C4 = slice 1), wrapping both ways.
inline int wrapSlice(int semitones, int slices) { return slices > 0 ? ((semitones % slices) + slices) % slices : 0; }

// Plays the loop on from a launched slice (DESIGN §15.3): each later slice starts when its place in the loop
// comes round, and after the last slice it goes on with the first, until the next launch.
// `beat` is the pattern's own time in quarter notes (the TimeBase beat scaled by MULT).
class ClipSequencer {
public:
	void launch(int slice) { pending = slice; }
	void reset() { pending = slice = -1; }
	bool playing() const { return slice >= 0; }
	int current() const { return slice; }

	SeqEvent process(double beat, const Loop& l) {
		SeqEvent e;
		const int n = int(l.slices.size());
		if (n == 0) { reset(); return e; }
		if (pending >= 0) {
			slice = wrapSlice(pending, n);
			pending = -1;
			next = beat;
			e.phraseStart = true;
		}
		else if (slice < 0 || beat < next) return e;
		else slice = (slice + 1) % n;
		e.slice = slice;
		e.sliceBeats = l.sliceBeats(size_t(slice));
		next += e.sliceBeats;
		if (next <= beat) next = beat + e.sliceBeats;  // fell behind (tempo jump): don't burst through slices
		if (l.slices[size_t(slice)].p.mute) e.gain = 0;
		return e;
	}

private:
	int pending = -1, slice = -1;
	double next = 0;
};

}
