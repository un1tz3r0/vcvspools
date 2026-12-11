#include <doctest/doctest.h>
#include "spindles/clock.hpp"

using namespace spindles;

TEST_CASE("multiplier: steps and continuous") {
	CHECK(multiplier(0, 0, true) == 1);
	CHECK(multiplier(0, 1, true) == 2);
	CHECK(multiplier(0, 2, true) == 3);
	CHECK(multiplier(0, -3, true) == doctest::Approx(0.25));
	CHECK(multiplier(0, -2, true) == doctest::Approx(1.0 / 3));
	CHECK(multiplier(0, 9, true) == 4);
	CHECK(multiplier(1.55f, 0, true) == 3);  // ×2.93 is nearest ×3
	CHECK(multiplier(1, 0, false) == doctest::Approx(2));
	CHECK(multiplier(0.5f, 0.5f, false) == doctest::Approx(2));
	CHECK(multiplier(2, 3, false) == doctest::Approx(4));
}

TEST_CASE("start quantization") {
	CHECK(quantBeats(StartQuant::Now, 4) == 0);
	CHECK(quantBeats(StartQuant::Bar, 3) == 3);
	CHECK(nextStart(5.1, 0) == doctest::Approx(5.1));
	CHECK(nextStart(5.1, 0.25) == doctest::Approx(5.25));
	CHECK(nextStart(5.0, 1) == doctest::Approx(5));
	CHECK(nextStart(5.01, 4) == doctest::Approx(8));
}

TEST_CASE("transport: internal tempo, play toggle, mult, reset") {
	Transport t;
	Transport::In in;
	in.bpm = 120;
	const double dt = 1.0 / 1000;
	for (int i = 0; i < 500; i++) t.process(in, dt);
	CHECK(t.position() == 0);  // stopped
	in.playToggle = true;
	auto o = t.process(in, dt);
	in.playToggle = false;
	CHECK(o.started);
	CHECK(o.running);
	int ticks = o.clockTick;
	for (int i = 0; i < 998; i++) ticks += t.process(in, dt).clockTick;
	CHECK(ticks == 8);  // 4 PPQN: a pulse at the start and every 16th up to just before beat 2
	t.process(in, dt);
	CHECK(t.position() == doctest::Approx(2).epsilon(0.01));  // 1 s at 120 BPM
	in.mult = 2;
	for (int i = 0; i < 1000; i++) t.process(in, dt);
	CHECK(t.position() == doctest::Approx(6).epsilon(0.01));
	in.resetEdge = true;
	CHECK(t.process(in, dt).reset);
	in.resetEdge = false;
	CHECK(t.position() < 0.01);
	in.runPatched = true;
	in.runHigh = false;
	t.process(in, dt);
	CHECK_FALSE(t.isRunning());
	in.keepTime = true;
	double p = t.position();
	for (int i = 0; i < 100; i++) t.process(in, dt);
	CHECK(t.position() > p);
}

TEST_CASE("transport follows an external clock at 4 PPQN") {
	Transport t;
	Transport::In in;
	in.clockPatched = true;
	in.runPatched = true;
	in.runHigh = true;
	const double dt = 1.0 / 1000;
	// pulses every 125 ms = 16ths at 120 BPM
	for (int i = 0; i < 4000; i++) {
		in.clockEdge = i % 125 == 0;
		t.process(in, dt);
	}
	CHECK(t.externallyClocked());
	CHECK(t.bpm(1) == doctest::Approx(120).epsilon(0.01));
	CHECK(t.position() == doctest::Approx(8).epsilon(0.02));
}
