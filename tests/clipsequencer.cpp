#include <doctest/doctest.h>
#include <vector>
#include "clipsequencer.hpp"

using namespace spools;

// 2 s at 1 kHz and 120 BPM: four beats in four one-beat slices.
static std::shared_ptr<Loop> fourBeats() {
	auto a = std::make_shared<Audio>();
	a->sampleRate = 1000;
	a->channels = 1;
	a->frames = 2000;
	a->data[0].assign(2000, 0.f);
	return sliceEvenly(*makeLoop(a, {0, 2000}, 120, true, {}), 4);
}

TEST_CASE("INDEX semitones wrap onto the slices both ways") {
	CHECK(wrapSlice(0, 4) == 0);
	CHECK(wrapSlice(5, 4) == 1);
	CHECK(wrapSlice(-1, 4) == 3);
	CHECK(wrapSlice(3, 0) == 0);
}

TEST_CASE("a launched slice plays on through the loop, wrapping, until the next launch") {
	auto l = fourBeats();
	ClipSequencer c;
	std::vector<std::pair<double, int>> starts;
	auto step = [&](double from, double to) {
		for (double b = from; b < to - 1e-9; b += 0.01) {
			auto e = c.process(b, *l);
			if (e.slice >= 0) starts.push_back({b, e.slice});
		}
	};
	step(0, 1);
	CHECK(starts.empty());
	c.launch(2);
	step(1, 4.5);
	REQUIRE(starts.size() == 4);
	CHECK(starts[0].second == 2);
	CHECK(starts[1].second == 3);
	CHECK(starts[1].first == doctest::Approx(2).epsilon(0.01));
	CHECK(starts[2].second == 0);
	CHECK(starts[3].second == 1);
	starts.clear();
	c.launch(-1 + 4 * 3);  // semitone 11 = slice 4
	step(4.5, 5);
	REQUIRE(starts.size() == 1);
	CHECK(starts[0].second == 3);
}

TEST_CASE("muted slices still start, silently") {
	auto l = std::const_pointer_cast<Loop>(std::shared_ptr<const Loop>(fourBeats()));
	l->slices[1].p.mute = true;
	ClipSequencer c;
	c.launch(1);
	auto e = c.process(0, *l);
	CHECK(e.slice == 1);
	CHECK(e.gain == 0);
	CHECK(e.phraseStart);
	e = c.process(1, *l);
	CHECK(e.slice == 2);
	CHECK(e.gain == 1);
	CHECK_FALSE(e.phraseStart);
}

TEST_CASE("a late launch starts the slice under that point, and the next one on time") {
	auto l = fourBeats();
	ClipSequencer c;
	c.launch(0, 2.5);  // halfway through slice 3
	auto e = c.process(10, *l);
	CHECK(e.slice == 2);
	CHECK(c.process(10.49, *l).slice < 0);
	CHECK(c.process(10.5, *l).slice == 3);
	c.launch(1, 6.5);  // wraps: 2.5 beats on from slice 2 is slice 4
	CHECK(c.process(20, *l).slice == 3);
}
