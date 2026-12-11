#include <doctest/doctest.h>
#include <vector>
#include "spindles/walker.hpp"

using namespace spindles;

static LoopState evenLoop(int n, size_t framesPerSlice = 100) {
	LoopState st;
	std::vector<size_t> b;
	for (int i = 0; i <= n; i++) b.push_back(size_t(i) * framesPerSlice);
	st.setBounds(b);
	return st;
}

// Steps the walker in 1/100-beat increments and lists the slots it starts. 100 frames per slice = 1/4 beat.
static std::vector<int> walk(Walker& w, const LoopState& st, const LoopSettings& s, double beats, double from = 0) {
	std::vector<int> slots;
	for (double b = from; b < from + beats - 1e-9; b += 0.01) {
		auto e = w.advance(b, st, s, 400);
		if (e.slot >= 0) slots.push_back(e.slot);
	}
	return slots;
}

TEST_CASE("walker: forward wraps in the window and marks the loop point") {
	LoopState st = evenLoop(8);
	LoopSettings s;
	s.first = 2;
	s.last = 5;
	Walker w;
	w.begin(4, 0, 0);
	std::vector<int> slots;
	int wraps = 0;
	for (double b = 0; b < 2.5 - 1e-9; b += 0.01) {
		auto e = w.advance(b, st, s, 400);
		if (e.slot >= 0) slots.push_back(e.slot);
		wraps += e.wrapped;
	}
	CHECK(slots == std::vector<int>{4, 5, 2, 3, 4, 5, 2, 3, 4, 5});
	CHECK(wraps == 2);
}

TEST_CASE("walker: reverse, ping-pong, one-shot and LENGTH") {
	LoopState st = evenLoop(4);
	LoopSettings s;
	Walker w;
	s.mode = LoopMode::Rev;
	w.begin(1, 0, 0);
	CHECK(walk(w, st, s, 1.5) == std::vector<int>{1, 0, 3, 2, 1, 0});
	s.mode = LoopMode::Ping;
	w.begin(0, 0, 0);
	CHECK(walk(w, st, s, 2.5) == std::vector<int>{0, 1, 2, 3, 2, 1, 0, 1, 2, 3});
	s.mode = LoopMode::One;
	w.begin(2, 0, 0);
	CHECK(walk(w, st, s, 3) == std::vector<int>{2, 3, 0, 1});
	CHECK_FALSE(w.active());
	s.mode = LoopMode::Fwd;
	w.begin(3, 0, 3);
	CHECK(walk(w, st, s, 3) == std::vector<int>{3, 0, 1});
}

TEST_CASE("walker: slots follow the slot order and slice lengths") {
	LoopState st;
	st.setBounds({0, 100, 300, 400});  // slice 1 is twice as long
	st.shiftSlot(1, +1);                // play order: slice 0, slice 2, slice 1
	LoopSettings s;
	Walker w;
	w.begin(0, 0, 0);
	std::vector<double> starts;
	for (double b = 0; b < 1.05; b += 0.01) {
		auto e = w.advance(b, st, s, 400);
		if (e.slot >= 0) starts.push_back(b - e.lateBeats);
	}
	REQUIRE(starts.size() >= 4);
	CHECK(starts[1] == doctest::Approx(0.25));
	CHECK(starts[2] == doctest::Approx(0.5));
	CHECK(starts[3] == doctest::Approx(1.0).epsilon(0.02));  // slice 1 lasts half a beat
}

TEST_CASE("gate tracker tells triggers from gates") {
	GateTracker g;
	CHECK(g.process(true, 0.001).rise);
	CHECK(g.process(false, 0.001).trigger);
	g.process(true, 0.001);
	for (int i = 0; i < 20; i++) g.process(true, 0.001);
	auto e = g.process(false, 0.001);
	CHECK(e.release);
	CHECK_FALSE(e.trigger);
}

TEST_CASE("playback: PLAY plays the window, gates and triggers when GATE is patched") {
	LoopState st = evenLoop(8);
	LoopSettings s;
	s.sliceOfs = 2;
	Playback p;
	Playback::In in;
	in.dt = 0.001;
	in.t.running = true;
	in.t.started = true;
	in.t.beat = 0;
	auto e = p.process(in, st, s, 400);
	CHECK(e.slot == 2);
	in.t.started = false;

	// trigger: plays LENGTH slots from start slot + V/OCT
	Playback g;
	in.gatePatched = true;
	in.offset = 3;
	in.length = 2;
	std::vector<int> slots;
	for (int i = 0; i < 300; i++) {
		in.t.beat = i * 0.01;
		in.gateHigh = i < 2;
		auto ev = g.process(in, st, s, 400);
		if (ev.slot >= 0) slots.push_back(ev.slot);
	}
	CHECK(slots == std::vector<int>{5, 6});

	// held gate: plays until release; START QUANT waits for the next beat
	Playback h;
	s.quant = StartQuant::Beat;
	slots.clear();
	in.offset = 0;
	for (int i = 0; i < 300; i++) {
		in.t.beat = 0.3 + i * 0.01;
		in.gateHigh = i < 120;
		auto ev = h.process(in, st, s, 400);
		if (ev.slot >= 0) slots.push_back(ev.slot);
	}
	CHECK(slots == std::vector<int>{2, 3});  // starts at beat 1; released at 1.5, before slot 4
}

TEST_CASE("playback: a restart begins again at the next START QUANT point") {
	LoopState st = evenLoop(8);
	LoopSettings s;
	s.quant = StartQuant::Beat;
	Playback p;
	Playback::In in;
	in.dt = 0.001;
	in.t.running = true;
	std::vector<std::pair<int, int>> starts;  // (step, slot)
	for (int i = 0; i < 260; i++) {
		in.t.started = i == 0;
		in.restart = i == 130;
		in.t.beat = i * 0.01;
		auto e = p.process(in, st, s, 400);
		if (e.slot >= 0) starts.push_back({i, e.slot});
	}
	// slots every quarter beat from 0; restarted at beat 1.3, back at slot 0 on beat 2
	REQUIRE(starts.size() >= 7);
	CHECK(starts[5] == std::pair<int, int>{125, 5});
	CHECK(starts[6] == std::pair<int, int>{200, 0});
}
