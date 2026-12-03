#include "patternvoices.hpp"

namespace spools {

void PatternVoices::reset() {
	for (int v = 0; v < kVoices; v++) {
		voices[v].reset();
		tailLeft[v] = -1;
		busy[v] = false;
		slices[v] = -1;
	}
	seq.reset();
	hasPending = false;
	current = 0;
	mainLeft = -1;
	length = 1;
}

int PatternVoices::freeVoice() const {
	int oldest = -1;
	for (int v = 0; v < kVoices; v++) {
		if (v == current) continue;
		if (!busy[v]) return v;
		if (oldest < 0 || tailOrder[v] < tailOrder[oldest]) oldest = v;
	}
	return oldest;
}

VoiceOut PatternVoices::process(double beat, double slotPeriod, const Loop& l, const VoiceParams& vp, float engineRate) {
	if (hasPending) {
		hasPending = false;
		if (length > 1 && busy[current]) {  // the outgoing clip rings on as a tail
			voices[current].hold(l, vp, 0.f);
			tailLeft[current] = (length - 1) * gap;
			tailOrder[current] = ++tails;
			const int v = freeVoice();
			voices[v].reset();
			tailLeft[v] = -1;
			current = v;
		}
		length = pending.length;
		gap = pending.gapSeconds;
		mainLeft = length < 1 ? std::max(0.0, length * gap - pending.elapsedBeats * slotPeriod) : -1;
		tailLeft[current] = -1;
		seq.launch(pending.semitones, pending.elapsedBeats);
	}

	const float dt = 1.f / engineRate;
	VoiceOut out;
	for (int v = 0; v < kVoices; v++) {
		const SeqEvent e = v == current ? seq.process(beat, l) : SeqEvent{};
		VoiceOut o = voices[v].play(e, slotPeriod, l, vp, engineRate);
		if (v != current && tailLeft[v] >= 0 && (tailLeft[v] -= dt) < 0) {
			voices[v].release(vp);
			tailLeft[v] = -1;
		}
		busy[v] = o.playing;
		slices[v] = o.playing ? o.slice : -1;
		out.left += o.left;
		out.right += o.right;
		if (v == current) {
			out.slice = o.slice;
			out.trig = o.trig;
		}
		out.playing |= o.playing;
	}
	if (mainLeft >= 0 && (mainLeft -= dt) < 0) {
		voices[current].release(vp);
		seq.reset();
		mainLeft = -1;
	}
	return out;
}

}
