#include <doctest/doctest.h>
#include "switching.hpp"

using namespace spools;

TEST_CASE("SLT/PAT: octaves pick the slot, semitones the pattern, plus the knob") {
	auto sp = decodeSlotPattern(0.f, 0);
	CHECK(sp.slot == 0);
	CHECK(sp.pattern == 0);
	sp = decodeSlotPattern(2.f + 3.f / 12, 0);  // E6: slot 3, pattern 4
	CHECK(sp.slot == 2);
	CHECK(sp.pattern == 3);
	sp = decodeSlotPattern(1.f + 10.f / 12, 0);  // A#5: pattern 8
	CHECK(sp.pattern == 7);
	sp = decodeSlotPattern(1.f + 6.f / 12, 3);  // F#5 + 3: wraps to pattern 2
	CHECK(sp.pattern == 1);
	CHECK(decodeSlotPattern(-1.f, 0).slot == 0);
	CHECK(decodeSlotPattern(12.f, 0).slot == 7);
}

TEST_CASE("empty slots are skipped to the next filled one above") {
	bool filled[8] = {true, false, false, true, false, false, false, false};
	CHECK(nextFilled(0, filled, 8) == 0);
	CHECK(nextFilled(1, filled, 8) == 3);
	CHECK(nextFilled(4, filled, 8) == 0);
	bool none[8] = {};
	CHECK(nextFilled(2, none, 8) == -1);
}

TEST_CASE("launch points") {
	StepClock::Out st;
	st.edge = true;
	st.step = 4;
	CHECK(launchDue(LaunchAt::Now, {}, 16, 4));
	CHECK(launchDue(LaunchAt::Beat, st, 16, 4));
	CHECK_FALSE(launchDue(LaunchAt::Bar, st, 16, 4));
	CHECK_FALSE(launchDue(LaunchAt::PatternEnd, st, 16, 4));
	st.step = 16;
	CHECK(launchDue(LaunchAt::Bar, st, 16, 4));
	st.step = 5;
	CHECK_FALSE(launchDue(LaunchAt::Beat, st, 16, 4));
	st.step = 0;
	st.end = true;
	CHECK(launchDue(LaunchAt::PatternEnd, st, 16, 4));
	st.edge = false;
	st.step = 4;
	CHECK_FALSE(launchDue(LaunchAt::Beat, st, 16, 4));
}
