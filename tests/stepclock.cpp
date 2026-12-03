#include <doctest/doctest.h>
#include <vector>
#include "stepclock.hpp"

using namespace spools;

// Runs `beats` quarter notes in `n` samples and returns the steps that started, with END flags.
struct Run {
	std::vector<int> steps;
	int ends = 0;
};
static Run run(StepClock& c, double& beat, double beats, int n, const StepClock::Settings& s, bool resetFirst = false) {
	Run r;
	for (int i = 0; i < n; i++) {
		auto o = c.process(beat, resetFirst && i == 0, s);
		if (o.edge) r.steps.push_back(o.step);
		r.ends += o.end;
		beat += beats / n;
	}
	return r;
}

TEST_CASE("MULT positions are powers of two from 1/8 to 8") {
	CHECK(multFactor(0) == 0.125);
	CHECK(multFactor(3) == 1);
	CHECK(multFactor(6) == 8);
	CHECK(multFactor(99) == 8);
	CHECK(rateFactor(0) == 1);
	CHECK(rateFactor(-2) == 0.25);
	CHECK(rateFactor(9) == 4);
}

TEST_CASE("sixteen steps per bar, wrapping with END") {
	StepClock c;
	StepClock::Settings s;
	double beat = 0;
	auto r = run(c, beat, 4.0, 4000, s);  // one bar
	REQUIRE(r.steps.size() == 16);
	CHECK(r.steps.front() == 0);
	CHECK(r.steps.back() == 15);
	CHECK(r.ends == 0);
	r = run(c, beat, 0.5, 500, s);
	CHECK(r.steps == std::vector<int>{0, 1});
	CHECK(r.ends == 1);
}

TEST_CASE("MULT and the grid scale the step length") {
	StepClock c;
	StepClock::Settings s;
	s.mult = 2;
	double beat = 0;
	CHECK(run(c, beat, 4.0, 4000, s).steps.size() == 32);
	s.mult = 1;
	s.stepsPerBar = 8;
	CHECK(run(c, beat, 4.0, 4000, s).steps.size() == 8);
	s.stepsPerBar = 16;
	s.mult = 0.5;
	CHECK(c.process(beat, false, s).stepBeats == 0.5);
}

TEST_CASE("RESET restarts at step 0, and a shorter pattern wraps at once") {
	StepClock c;
	StepClock::Settings s;
	double beat = 0;
	run(c, beat, 1.3, 1300, s);
	CHECK(c.current() == 5);
	auto o = c.process(beat, true, s);
	CHECK(o.step == 0);
	CHECK(o.edge);
	CHECK_FALSE(o.end);
	run(c, beat, 2.6, 2600, s);
	s.patternSteps = 8;
	o = c.process(beat, false, s);
	CHECK(o.step == 0);
	CHECK(o.end);
	CHECK(o.frac >= 0);
	CHECK(o.frac < 1);
}
