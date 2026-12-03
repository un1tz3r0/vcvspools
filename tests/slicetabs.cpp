#include <doctest/doctest.h>
#include "slicetabs.hpp"

using namespace spools;

TEST_CASE("slice tabs read, clamp and label their values") {
	SliceParams p;
	CHECK(tabLabel(p, SliceTab::Pitch) == "0");
	CHECK(tabLabel(p, SliceTab::Loop) == "AUTO");
	CHECK(tabLabel(p, SliceTab::Decay) == "100%");
	setTabValue(p, SliceTab::Pitch, 6.6f);
	CHECK(p.pitch == 7);
	setTabValue(p, SliceTab::Pitch, 99);
	CHECK(tabLabel(p, SliceTab::Pitch) == "+24");
	setTabValue(p, SliceTab::Decay, 0.25f);
	CHECK(p.decay == doctest::Approx(-0.75f));
	setTabValue(p, SliceTab::CvA, -20);
	CHECK(p.cvA == -10);
	p.loopStart = 0.1f;
	setTabValue(p, SliceTab::Loop, 0.05f);
	CHECK(p.loopEnd == doctest::Approx(0.15f));
	CHECK(tabLabel(p, SliceTab::Loop) == "50");
	setTabValue(p, SliceTab::Loop, 0);
	CHECK_FALSE(p.hasLoopPoints());
	CHECK_FALSE(p.mute);
}
