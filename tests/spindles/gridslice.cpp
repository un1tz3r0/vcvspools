#include <doctest/doctest.h>
#include <cmath>
#include "spindles/gridslice.hpp"

using namespace spindles;

// A loop of `bars` 4/4 bars with a decaying noise burst on every 16th, each `offsets[k]` frames late.
static spools::Audio clicks(size_t frames, int bars, const std::vector<long>& offsets = {}) {
	spools::Audio a;
	a.sampleRate = 44100;
	a.channels = 1;
	a.frames = frames;
	a.data[0].assign(frames, 0.f);
	const int n = bars * 16;
	uint32_t rng = 1;
	for (int k = 0; k < n; k++) {
		long start = long(std::llround(double(k) * frames / n)) + (size_t(k) < offsets.size() ? offsets[size_t(k)] : 0);
		for (long i = 0; i < 2000 && start + i < long(frames); i++) {
			if (start + i < 0) continue;
			rng = rng * 1664525u + 1013904223u;
			float noise = float(rng >> 8) / float(1u << 24) * 2.f - 1.f;
			a.data[0][size_t(start + i)] = (k % 4 == 0 ? 0.9f : 0.5f) * noise * std::exp(-float(i) / 400.f);
		}
	}
	return a;
}

TEST_CASE("gridBoundaries: always N slices ending exactly at the loop end") {
	for (size_t frames : {44100ul, 124517ul, 124518ul, 352800ul, 1000003ul})
		for (int n : {16, 32, 64, 128}) {
			auto b = gridBoundaries(frames, n);
			REQUIRE(b.size() == size_t(n) + 1);
			CHECK(b.front() == 0);
			CHECK(b.back() == frames);
			for (int i = 0; i < n; i++) {
				CHECK(b[size_t(i) + 1] > b[size_t(i)]);
				CHECK(std::fabs(double(b[size_t(i)]) - double(i) * frames / n) <= 0.5);
			}
		}
}

TEST_CASE("sliceCount follows bars, meter and grid") {
	CHECK(sliceCount(2, 4, GridSettings{}) == 32);
	CHECK(sliceCount(1, 3, GridSettings{}) == 12);
	CHECK(sliceCount(4, 4, GridSettings{8, 1.0 / 16, 0.5f}) == 128);
	CHECK(sliceCount(1, 4, GridSettings{2, 1.0 / 16, 0.5f}) == 8);
}

TEST_CASE("snapBoundaries moves to the nearest onset in the window only") {
	std::vector<size_t> b{0, 1000, 2000, 3000};
	auto s = snapBoundaries(b, {950, 1030, 1900, 2600}, 60);
	CHECK(s == std::vector<size_t>{0, 1030, 2000, 3000});
	CHECK(snapBoundaries(b, {0, 2999}, 60) == b);  // the ends never move
	CHECK(snapBoundaries(b, {1010}, 0) == b);
}

TEST_CASE("gridSlice: exact count, no drift, snaps onto late hits") {
	// 2 bars at a tempo whose 16ths are not whole frames
	const size_t frames = 124517;
	std::vector<long> late(32, 0);
	late[5] = 150;   // within ±1/64 note (1/16 beat, ~973 frames here)
	late[9] = -120;
	late[20] = 1300;  // outside the window: stays on the grid
	spools::Audio a = clicks(frames, 2, late);
	auto env = spools::onsetEnvelope(a);
	GridSettings g;
	g.strength = 0.9f;
	auto b = gridSlice(a, env, 2, 4, g);
	REQUIRE(b.size() == 33);
	CHECK(b.front() == 0);
	CHECK(b.back() == frames);
	const double step = double(frames) / 32, window = step / 4;
	for (size_t i = 0; i < b.size(); i++) CHECK(std::fabs(double(b[i]) - double(i) * step) <= window + 1);
	CHECK(std::fabs(double(b[5]) - (5 * step + 150)) < 40);
	CHECK(std::fabs(double(b[9]) - (9 * step - 120)) < 40);
	CHECK(std::fabs(double(b[20]) - 20 * step) < 40);

	GridSettings off = g;
	off.strength = 0;
	CHECK(gridSlice(a, env, 2, 4, off) == gridBoundaries(frames, 32));
}

TEST_CASE("gridSlice never drifts over long loops") {
	for (int bars : {1, 2, 4, 8}) {
		const size_t frames = size_t(std::llround(bars * 4 * 60.0 / 171.3 * 44100));  // a tempo that is not a whole frame count
		spools::Audio a = clicks(frames, bars);
		auto env = spools::onsetEnvelope(a);
		auto b = gridSlice(a, env, bars, 4, GridSettings{});
		REQUIRE(b.size() == size_t(bars * 16 + 1));
		CHECK(b.back() == frames);
		const double step = double(frames) / (bars * 16);
		double worst = 0;
		for (size_t i = 0; i < b.size(); i++) worst = std::max(worst, std::fabs(double(b[i]) - double(i) * step));
		CHECK(worst <= step / 4 + 1);
	}
}
