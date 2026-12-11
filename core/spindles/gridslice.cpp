#include "gridslice.hpp"
#include <algorithm>
#include <cmath>

namespace spindles {

int sliceCount(int bars, int beatsPerBar, const GridSettings& g) { return std::max(1, bars * beatsPerBar * g.perBeat); }

std::vector<size_t> gridBoundaries(size_t frames, int slices) {
	slices = std::max(1, slices);
	std::vector<size_t> b(size_t(slices) + 1);
	for (int i = 0; i <= slices; i++) b[size_t(i)] = size_t(std::llround(double(i) * double(frames) / slices));
	return b;
}

std::vector<size_t> snapBoundaries(std::vector<size_t> b, const std::vector<size_t>& onsets, size_t window) {
	if (window == 0 || b.size() < 3) return b;
	for (size_t i = 1; i + 1 < b.size(); i++) {
		const size_t g = b[i];
		auto it = std::lower_bound(onsets.begin(), onsets.end(), g > window ? g - window : 0);
		size_t best = g, dist = window + 1;
		for (; it != onsets.end() && *it <= g + window; ++it) {
			size_t d = *it > g ? *it - g : g - *it;
			if (d < dist) { dist = d; best = *it; }
		}
		b[i] = best;
	}
	return b;
}

std::vector<size_t> gridSlice(const spools::Audio& audio, const spools::OnsetEnvelope& env, int bars, int beatsPerBar,
	const GridSettings& g) {
	const int n = sliceCount(bars, beatsPerBar, g);
	std::vector<size_t> b = gridBoundaries(audio.frames, n);
	if (g.strength <= 0 || g.snapBeats <= 0) return b;
	const double framesPerBeat = double(audio.frames) / (double(bars) * beatsPerBar);
	// a window must stay under half a grid step so neighbouring boundaries can never cross
	const double step = framesPerBeat / g.perBeat;
	const size_t window = size_t(std::min(g.snapBeats * framesPerBeat, step * 0.45));
	spools::OnsetOptions o;
	o.sensitivity = std::clamp(g.strength, 0.f, 1.f);
	o.minGap = 0.02;
	return snapBoundaries(std::move(b), spools::pickOnsets(env, audio, o), window);
}

}
