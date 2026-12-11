#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
#include "fit.hpp"
#include "gridslice.hpp"

namespace spindles {

enum class LoopMode : uint8_t { Fwd, Rev, Ping, One };
enum class StartQuant : uint8_t { Now, Sixteenth, Beat, Bar };

// Per-slice settings (DESIGN §18.7).
struct SliceValues {
	static constexpr float kDecayInf = 0;  // decay <= 0: no fade before the end of DURATION
	int startOfs = 0, endOfs = 0;  // frames; positive moves later
	float duration = 1;            // share of the slice's own length, 0..4
	float attack = 0;              // seconds
	float decay = kDecayInf;       // seconds
	float volume = 0;              // dB, <= -60 is silent
	float pitch = 0;               // semitones
	float filter = 0;              // -1 low-pass … 0 off … +1 high-pass
	float res = 0;                 // 0..1
	bool operator==(const SliceValues& o) const {
		return startOfs == o.startOfs && endOfs == o.endOfs && duration == o.duration && attack == o.attack && decay == o.decay &&
			volume == o.volume && pitch == o.pitch && filter == o.filter && res == o.res;
	}
	bool edited() const { return !(*this == SliceValues{}); }
};

// Loop-wide settings above the waveform (DESIGN §18.1–18.5).
struct LoopSettings {
	long startOfs = 0, endOfs = 0;  // frames trimmed from the source's start (>= 0) and end (<= 0)
	int bars = 0;                   // 0 = automatic
	float bpmMin = 85, bpmMax = 170;
	LoopMode mode = LoopMode::Fwd;
	StartQuant quant = StartQuant::Now;
	GridSettings grid;
	bool fileSlices = true;  // use slices embedded in the file while it has them; changing the grid clears it
	int first = 0, last = -1;  // slots, 0-based; last < 0 = the last slot
	int sliceOfs = 0;
};

// [start, end) of the source that the offsets leave, at least 1 frame.
struct Span { size_t start = 0, end = 0; size_t frames() const { return end - start; } };
Span loopSpan(size_t sourceFrames, long startOfs, long endOfs);

// A file's own slice starts (source frames) as boundaries of the loop span: those inside it, plus 0 and its end.
std::vector<size_t> boundsFromStarts(const std::vector<size_t>& starts, Span span);

struct Slicing {
	Fit fit;
	std::vector<size_t> bounds;  // N + 1 frames into the loop span
	bool fromFile = false;
};

// BARS and BPM, then the slices: the file's own while settings allow and it has some, else the snapped grid.
// fileBpm <= 0: the file states no tempo.
Slicing sliceLoop(const spools::Audio& loop, const spools::OnsetEnvelope& env, const LoopSettings& s, int beatsPerBar,
	double fileBpm, const std::vector<size_t>& fileBounds);

// The slices of one loop with their playback order and values (DESIGN §18.3).
struct LoopState {
	std::vector<size_t> bounds;
	std::vector<int> slotOf;   // slice -> slot
	std::vector<int> sliceAt;  // slot -> slice
	std::vector<SliceValues> values;  // per slice

	int count() const { return int(values.size()); }
	// New boundaries; slots go back to identity and values to defaults unless the count is unchanged.
	void setBounds(std::vector<size_t> b);
	// Moves a slice one slot later (+1) or earlier (-1), swapping with the slice there. False at the ends.
	bool shiftSlot(int slice, int dir);
	void setSlotOrder(const std::vector<int>& slotOfSlice);  // ignored unless it is a permutation of 0..N-1

	// Slice frames after the per-slice START/END OFS, clamped to the loop.
	Span sliceSpan(int slice) const;
};

// The FIRST..LAST window, clamped to N slots.
struct Window {
	int first = 0, last = 0;
	int size() const { return last - first + 1; }
	int wrap(int slot) const;  // into [first, last]
};
Window window(const LoopSettings& s, int count);
// FIRST + SLICE OFS + offset (START CV, V/OCT), wrapped into the window.
int startSlot(const LoopSettings& s, int count, int offset);

}
