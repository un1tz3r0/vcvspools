#pragma once
#include <algorithm>
#include <array>
#include <vector>

namespace spools {

struct Loop;

// Ratchet rates (DESIGN §16.4): hits per step.
constexpr int kRatchetRates = 6, kMaxRepeat = 16;
inline int ratchetHits(int i) {
	static const int hits[kRatchetRates] = {1, 2, 3, 4, 6, 8};
	return hits[std::clamp(i, 0, kRatchetRates - 1)];
}

// One placed slice on the step grid (DESIGN §15.3). It plays the loop from `slice` onward until the next clip.
struct Clip {
	int step = 0;
	int slice = 0;
	float length = 1;  // multiple of the gap to the next clip, before the LENGTH knob
	float chance = 1;  // 0..1, times the pattern's step chance (DESIGN §16.4)
	int rate = 0;      // ratchet rate, an index for ratchetHits()
	int repeat = 1;    // hits; 1 = no ratchet
	bool operator==(const Clip& o) const {
		return step == o.step && slice == o.slice && length == o.length && chance == o.chance && rate == o.rate && repeat == o.repeat;
	}
};

// Per-pattern settings (DESIGN §16.3); the defaults play as 2.16 did.
constexpr int kGrids = 9;  // step sizes: 1 bar, 1/2 … 1/64
inline int gridStepsPerBar(int i) {
	static const int steps[kGrids] = {1, 2, 4, 8, 12, 16, 24, 32, 64};
	return steps[std::clamp(i, 0, kGrids - 1)];
}
constexpr int kStarts = 10, kStartPatternEnd = kStarts - 1;  // now, 1/32 … 4 bars, pattern end
inline double startBars(int i) {  // 0 = now, -1 = at the pattern end
	static const double bars[kStarts] = {0, 1.0 / 32, 1.0 / 16, 1.0 / 8, 1.0 / 4, 1.0 / 2, 1, 2, 4, -1};
	return bars[std::clamp(i, 0, kStarts - 1)];
}
enum EndAction : int { EndRepeat, EndNext, EndPrevious, EndFirst, EndRandom, EndStop, EndPattern1, kEndActions = EndPattern1 + 8 };

struct PatternOptions {
	int grid = 5;                       // 1/16
	int startAt = kStartPatternEnd;
	bool continuePhase = false;         // Start from: Restart or Continue
	int loopFrom = 0, loopTo = -1;      // step range; loopTo < 0 = the last step
	int loops = 1;                      // times the range plays before going on; 0 = forever
	int endAction = EndRepeat, altAction = EndRepeat;
	float endChance = 1, stepChance = 1;
	float pitch = 0, length = 1, offset = 0, rate = 0;  // added (pitch, offset, rate in octaves) or multiplied (length)
	int mult = 0;                       // MULT steps
	bool operator==(const PatternOptions& o) const {
		return grid == o.grid && startAt == o.startAt && continuePhase == o.continuePhase && loopFrom == o.loopFrom &&
			loopTo == o.loopTo && loops == o.loops && endAction == o.endAction && altAction == o.altAction &&
			endChance == o.endChance && stepChance == o.stepChance && pitch == o.pitch && length == o.length &&
			offset == o.offset && rate == o.rate && mult == o.mult;
	}
};

struct Pattern {
	static constexpr int kMaxSteps = 64;
	static constexpr float kMinLength = 0.25f, kMaxLength = 4;

	int steps = 16;
	std::vector<Clip> clips{Clip{}};  // sorted by step, one per step, always one on step 0
	PatternOptions opt;

	bool operator==(const Pattern& o) const { return steps == o.steps && clips == o.clips && opt == o.opt; }
	int loopEnd() const { return opt.loopTo < 0 ? steps - 1 : opt.loopTo; }  // last step of the loop range
	// The untouched pattern: slice 1 on step 1, so the loop plays straight through.
	bool isDefault() const { return *this == Pattern{}; }

	// Sorts, keeps the last clip given for each step, clamps values and restores step 0. `slices` > 0 also
	// drops clips whose slice no longer exists.
	void normalize(int slices = 0);
	void place(int step, int slice, float length = 1);  // replaces any clip on that step
	void remove(int step);                              // step 0 goes back to slice 0
	void move(int from, int to);                        // replaces any clip on `to`
	void setSteps(int n);                               // drops clips past the end
	// The clip sounding at `step`: the last one at or before it.
	const Clip& clipAt(int step) const;
	// Steps from `clip` to the next clip, or to the pattern end.
	int gapAfter(size_t clip) const;
};

constexpr int kPatterns = 8;
using PatternBank = std::array<Pattern, kPatterns>;

// The pattern an end action moves to from `current`, or -1 for stop. Random picks among the other patterns
// with content (or any other, when none has), using r in [0, 1).
int endTarget(const PatternBank& bank, int current, int action, float r);

// After a slice-map edit, points clips of `to.patterns` (copied from `from`) at the slice of `to` that holds
// the source frame where their old slice started. Clips that fall outside `to`'s crop are dropped.
void carryPatterns(const Loop& from, Loop& to);

}
