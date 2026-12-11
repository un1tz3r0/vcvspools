#include "fit.hpp"
#include <algorithm>
#include <cmath>

namespace spindles {

double bpmFor(double seconds, int bars, int beatsPerBar) {
	return seconds > 0 ? 60.0 * beatsPerBar * bars / seconds : 0;
}

Fit fitBars(double seconds, int beatsPerBar, double minBpm, double maxBpm) {
	constexpr double kSlack = 1e-3;
	if (minBpm > maxBpm) std::swap(minBpm, maxBpm);
	const double barsPerBpm = seconds / (60.0 * beatsPerBar);  // bars = bpm * barsPerBpm
	const int lo = std::max(1, int(std::ceil(minBpm * (1 - kSlack) * barsPerBpm)));
	const int hi = int(std::floor(maxBpm * (1 + kSlack) * barsPerBpm));
	auto fit = [&](int n, bool in) { return Fit{n, bpmFor(seconds, n, beatsPerBar), in}; };
	for (int n = hi; n >= lo; n--)
		if ((n & (n - 1)) == 0) return fit(n, true);
	if (hi >= lo) return fit(hi, true);
	const int nearest = int(std::lround(std::sqrt(minBpm * maxBpm) * barsPerBpm));
	return fit(std::max(1, nearest), false);
}

int barsFromTempo(double seconds, double bpm, int beatsPerBar) {
	return std::max(1, int(std::lround(seconds * bpm / (60.0 * beatsPerBar))));
}

}
