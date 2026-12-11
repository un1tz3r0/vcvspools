#pragma once

namespace spindles {

// A loop's length in whole bars and the tempo that follows from it (DESIGN §18.1).
struct Fit {
	int bars = 1;
	double bpm = 120;
	bool inRange = true;  // false: no whole bar count fits [minBpm, maxBpm]; bars is the nearest
};

double bpmFor(double seconds, int bars, int beatsPerBar);

// The bar count whose tempo lies in [minBpm, maxBpm] (0.1 % slack for sample rounding): powers of two first,
// then any whole number, the faster one when two fit. With nothing in range, the count nearest the range.
Fit fitBars(double seconds, int beatsPerBar, double minBpm, double maxBpm);

// Bars of a file that states its own tempo, at least 1.
int barsFromTempo(double seconds, double bpm, int beatsPerBar);

}
