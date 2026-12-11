#include <doctest/doctest.h>
#include <initializer_list>
#include "spindles/fit.hpp"

using namespace spindles;

static double secondsOf(int bars, double bpm, int bpb = 4) { return 60.0 * bpb * bars / bpm; }

TEST_CASE("fitBars finds the power-of-two bar count in range") {
	for (double bpm : {86.0, 100.0, 120.0, 140.0, 165.0, 169.5})
		for (int bars : {1, 2, 4, 8, 16}) {
			Fit f = fitBars(secondsOf(bars, bpm), 4, 85, 170);
			CHECK(f.bars == bars);
			CHECK(f.bpm == doctest::Approx(bpm));
			CHECK(f.inRange);
		}
	// a 1-bar loop at 70 BPM is the same audio as 2 bars at 140, which is in range
	Fit slow = fitBars(secondsOf(1, 70), 4, 85, 170);
	CHECK(slow.bars == 2);
	CHECK(slow.bpm == doctest::Approx(140));
}

TEST_CASE("fitBars at the range ends prefers the faster tempo") {
	Fit f = fitBars(secondsOf(2, 170), 4, 85, 170);  // also 1 bar at 85
	CHECK(f.bars == 2);
	CHECK(f.bpm == doctest::Approx(170));
	// sample rounding leaves the length a hair off; it still fits
	Fit g = fitBars(124517.0 / 44100.0, 4, 85, 170);
	CHECK(g.bars == 2);
	CHECK(g.inRange);
}

TEST_CASE("fitBars falls back to other whole bar counts, then to the nearest") {
	Fit three = fitBars(secondsOf(3, 100), 4, 120, 160);  // powers of two give 66.7, 133.3: 133.3 fits
	CHECK(three.bars == 4);
	Fit narrow = fitBars(secondsOf(3, 100), 4, 95, 105);  // only 3 bars fits
	CHECK(narrow.bars == 3);
	CHECK(narrow.inRange);
	Fit none = fitBars(secondsOf(3, 100), 4, 101, 102);
	CHECK_FALSE(none.inRange);
	CHECK(none.bars == 3);
	CHECK(fitBars(0.01, 4, 85, 170).bars == 1);
	CHECK_FALSE(fitBars(0.01, 4, 85, 170).inRange);
}

TEST_CASE("meter and file tempo") {
	CHECK(fitBars(secondsOf(2, 120, 3), 3, 85, 170).bars == 2);
	CHECK(barsFromTempo(secondsOf(4, 136), 136, 4) == 4);
	CHECK(barsFromTempo(secondsOf(4, 136) * 1.01, 136, 4) == 4);
	CHECK(barsFromTempo(0.1, 136, 4) == 1);
	CHECK(bpmFor(secondsOf(2, 165), 2, 4) == doctest::Approx(165));
}
