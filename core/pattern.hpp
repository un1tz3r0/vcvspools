#pragma once
#include <array>
#include <vector>

namespace spools {

struct Loop;

// One placed slice on the step grid (DESIGN §15.3). It plays the loop from `slice` onward until the next clip.
struct Clip {
	int step = 0;
	int slice = 0;
	float length = 1;  // multiple of the gap to the next clip, before the LENGTH knob
	bool operator==(const Clip& o) const { return step == o.step && slice == o.slice && length == o.length; }
};

struct Pattern {
	static constexpr int kMaxSteps = 64;
	static constexpr float kMinLength = 0.25f, kMaxLength = 4;

	int steps = 16;
	std::vector<Clip> clips{Clip{}};  // sorted by step, one per step, always one on step 0

	bool operator==(const Pattern& o) const { return steps == o.steps && clips == o.clips; }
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

// After a slice-map edit, points clips of `to.patterns` (copied from `from`) at the slice of `to` that holds
// the source frame where their old slice started. Clips that fall outside `to`'s crop are dropped.
void carryPatterns(const Loop& from, Loop& to);

}
