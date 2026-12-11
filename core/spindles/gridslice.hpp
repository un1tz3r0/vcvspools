#pragma once
#include <cstddef>
#include <vector>
#include "../analysis.hpp"

namespace spindles {

// Grid slicing with peak snap (DESIGN §18.2).
struct GridSettings {
	int perBeat = 4;          // GRID: 2 = 1/8, 4 = 1/16, 8 = 1/32
	double snapBeats = 1.0 / 16;  // SNAP window either side, in beats: 0 = off, 1/32 = ±1/128, 1/16 = ±1/64, 1/8 = ±1/32
	float strength = 0.6f;    // STRENGTH 0..1: how weak an onset may be and still pull a boundary; 0 = pure grid
};

int sliceCount(int bars, int beatsPerBar, const GridSettings& g);

// N + 1 boundaries b[i] = round(i * frames / N): b[0] = 0, b[N] = frames.
std::vector<size_t> gridBoundaries(size_t frames, int slices);

// Each inner boundary moves to the onset nearest to it within `window` frames, if there is one.
// Every boundary stays within the window of its grid position, so the order and the count never change.
std::vector<size_t> snapBoundaries(std::vector<size_t> b, const std::vector<size_t>& onsets, size_t window);

// The whole pipeline: grid boundaries for `bars`, snapped to onsets picked from `env` at `strength`.
std::vector<size_t> gridSlice(const spools::Audio& audio, const spools::OnsetEnvelope& env, int bars, int beatsPerBar,
	const GridSettings& g);

}
