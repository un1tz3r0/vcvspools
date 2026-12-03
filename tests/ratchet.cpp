#include <doctest/doctest.h>
#include <vector>
#include "ratchet.hpp"

using namespace spools;

TEST_CASE("RATCHET and REPEAT shift a clip's rate and count, clamped") {
	Clip c;
	c.rate = 1;
	c.repeat = 3;
	auto r = ratchetFor(c, 0, 0);
	CHECK(r.hits == 2);
	CHECK(r.repeat == 3);
	r = ratchetFor(c, 2.4f, -5);
	CHECK(r.hits == 4);
	CHECK(r.repeat == 1);
	CHECK(ratchetFor(c, 9, 40).hits == 8);
	CHECK(ratchetFor(c, 9, 40).repeat == kMaxRepeat);
}

TEST_CASE("ratchet hits follow the first at the interval, and run past the step") {
	Ratchet r;
	r.start(0, 0.25 / 3, 5);  // x3 on a 1/16 step: hits 2-5 run into the next step
	std::vector<double> at;
	for (double b = 0; b < 1; b += 0.001)
		if (r.process(b)) at.push_back(b);
	REQUIRE(at.size() == 4);
	CHECK(at[0] == doctest::Approx(0.0833).epsilon(0.02));
	CHECK(at[3] == doctest::Approx(0.3333).epsilon(0.01));
	CHECK(r.remaining() == 0);
	r.start(0, 0.1, 3);
	r.cancel();
	CHECK_FALSE(r.process(1));
}
