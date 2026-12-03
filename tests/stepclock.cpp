#include <doctest/doctest.h>
#include <vector>
#include "stepclock.hpp"

using namespace spools;

// Runs `beats` pattern beats in `n` samples and returns the steps that started, with END flags.
struct Run {
	std::vector<int> steps;
	int ends = 0;
};
static Run run(PatternClock& c, const Pattern& p, double beats, int n = 4000, float offset = 0) {
	Run r;
	for (int i = 0; i < n; i++) {
		auto o = c.process(beats / n, p, 4, offset);
		if (o.edge) r.steps.push_back(o.step);
		r.ends += o.end;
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

TEST_CASE("sixteen steps per bar, wrapping with END; the grid sets the step size") {
	PatternClock c;
	Pattern p;
	auto r = run(c, p, 4.0);
	REQUIRE(r.steps.size() == 16);
	CHECK(r.steps.front() == 0);
	CHECK(r.steps.back() == 15);
	CHECK(r.ends == 0);
	r = run(c, p, 0.5, 500);
	CHECK(r.steps == std::vector<int>{0, 1});
	CHECK(r.ends == 1);
	p.opt.grid = 3;  // 1/8
	CHECK(run(c, p, 4.0).steps.size() == 8);
	CHECK(c.process(0, p, 4, 0).stepBeats == 0.5);
}

TEST_CASE("start() begins at a step, and a shorter pattern wraps at once") {
	PatternClock c;
	Pattern p;
	run(c, p, 1.3);
	c.start(6.5);
	auto o = c.process(0.001, p, 4, 0);
	CHECK(o.start);
	CHECK(o.step == 6);
	p.setSteps(4);
	o = c.process(0.001, p, 4, 0);
	CHECK(o.end);
	CHECK(o.step == 2);
}

TEST_CASE("the step loop range plays `loops` times before going on") {
	PatternClock c;
	Pattern p;
	p.setSteps(8);
	p.opt.loopFrom = 2;
	p.opt.loopTo = 3;
	p.opt.loops = 3;
	auto r = run(c, p, 2.5, 5000);  // ten steps of 1/16
	CHECK(r.steps == std::vector<int>{0, 1, 2, 3, 2, 3, 2, 3, 4, 5});
	r = run(c, p, 1.0, 2000);
	CHECK(r.steps == std::vector<int>{6, 7, 0, 1});
	CHECK(r.ends == 1);
	p.opt.loops = 0;  // forever
	r = run(c, p, 2.0, 4000);
	CHECK(r.steps == std::vector<int>{2, 3, 2, 3, 2, 3, 2, 3});
}

TEST_CASE("OFFSET shifts the read position by up to a cycle") {
	PatternClock c;
	Pattern p;
	c.process(0, p, 4, 0);
	CHECK(c.process(0.3, p, 4, 0.25f).step == 5);
	CHECK(c.process(0, p, 4, -0.25f).step == 13);
	CHECK(c.process(0, p, 4, 1.f).step == 1);
}

TEST_CASE("start points: now, on a grid, or at the pattern end") {
	CHECK(startDue(0, 1.2, 1.21, 4, false));
	CHECK(startDue(kStartPatternEnd, 1.2, 1.21, 4, true));
	CHECK_FALSE(startDue(kStartPatternEnd, 1.2, 1.21, 4, false));
	CHECK(startDue(4, 0.99, 1.01, 4, false));        // 1/4 bar = 1 beat
	CHECK_FALSE(startDue(4, 1.01, 1.5, 4, false));
	CHECK(startDue(6, 3.99, 4.01, 4, false));        // 1 bar
	CHECK_FALSE(startDue(6, 1.99, 2.01, 4, false));
	CHECK(startDue(1, 0.124, 0.126, 4, false));      // 1/32 bar = 1/8 beat
}
