#include <doctest/doctest.h>
#include <vector>
#include "patternvoices.hpp"

using namespace spools;

// 4 slices of 0.25 s at 48 kHz (1 beat at 240 BPM); slice i holds a constant 0.1*(i+1).
static std::shared_ptr<Loop> levels() {
	auto a = std::make_shared<Audio>();
	a->sampleRate = 48000;
	a->channels = 1;
	a->frames = 48000;
	for (size_t i = 0; i < 48000; i++) a->data[0].push_back(0.1f * float(i / 12000 + 1));
	return sliceEvenly(*makeLoop(a, {0, 48000}, 240, true, {}), 4);
}

// Renders `seconds`, launching each {time, launch} at its sample; returns the left channel.
static std::vector<float> render(PatternVoices& pv, const Loop& l, std::vector<std::pair<double, PatternVoices::Launch>> launches, double seconds) {
	std::vector<float> out;
	const double period = 0.25;  // seconds per beat
	for (size_t i = 0; i < size_t(seconds * 48000); i++) {
		const double t = i / 48000.0;
		for (auto& [at, launch] : launches)
			if (size_t(at * 48000) == i) pv.launch(launch);
		out.push_back(pv.process(t / period, period, l, {}, 48000).left);
	}
	return out;
}

static float at(const std::vector<float>& v, double t) { return v[size_t(t * 48000)]; }

TEST_CASE("a clip longer than 1 rings on as a looped tail under the next clip, on its own voice") {
	auto l = levels();
	PatternVoices pv;
	auto out = render(pv, *l, {{0, {0, 2, 0.25, 0}}, {0.25, {3, 1, 0.25, 0}}}, 0.7);
	CHECK(at(out, 0.1) == doctest::Approx(0.1).epsilon(0.02));
	CHECK(at(out, 0.4) == doctest::Approx(0.5).epsilon(0.02));  // slice 4 plus slice 1's tail
	CHECK(at(out, 0.6) == doctest::Approx(0.1).epsilon(0.02));  // tail gone; the clip wrapped on to slice 1
	CHECK(pv.main() != 0);
}

TEST_CASE("a clip shorter than 1 stops early; at 1 it plays until the next launch") {
	auto l = levels();
	PatternVoices pv;
	auto out = render(pv, *l, {{0, {1, 0.5, 0.25, 0}}}, 0.3);
	CHECK(at(out, 0.05) == doctest::Approx(0.2).epsilon(0.02));
	CHECK(at(out, 0.2) == doctest::Approx(0));
	PatternVoices full;
	out = render(full, *l, {{0, {1, 1, 0.25, 0}}}, 0.6);
	CHECK(at(out, 0.2) == doctest::Approx(0.2).epsilon(0.02));
	CHECK(at(out, 0.4) == doctest::Approx(0.3).epsilon(0.02));
	CHECK(full.main() == 0);
}

TEST_CASE("tails beyond the voice count steal the oldest") {
	auto l = levels();
	PatternVoices pv;
	std::vector<std::pair<double, PatternVoices::Launch>> launches;
	for (int k = 0; k < 6; k++) launches.push_back({k * 0.05, {k % 4, 8, 0.05, 0}});
	render(pv, *l, launches, 0.27);
	int sounding = 0;
	for (int v = 0; v < PatternVoices::kVoices; v++) sounding += pv.playing(v);
	CHECK(sounding == PatternVoices::kVoices);
}
