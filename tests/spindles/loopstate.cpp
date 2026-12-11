#include <doctest/doctest.h>
#include "spindles/loopstate.hpp"

using namespace spindles;

TEST_CASE("loopSpan trims both ends and keeps at least a frame") {
	CHECK(loopSpan(1000, 0, 0).start == 0);
	CHECK(loopSpan(1000, 0, 0).end == 1000);
	CHECK(loopSpan(1000, 100, -312).start == 100);
	CHECK(loopSpan(1000, 100, -312).end == 688);
	CHECK(loopSpan(1000, 100, 50).end == 1000);  // positive end offsets count as 0
	Span tiny = loopSpan(1000, 900, -500);
	CHECK(tiny.frames() == 1);
	CHECK(loopSpan(1000, -5, 0).start == 0);
}

TEST_CASE("boundsFromStarts keeps file slices inside the span") {
	auto b = boundsFromStarts({0, 100, 250, 400, 900}, Span{100, 800});
	CHECK(b == std::vector<size_t>{0, 150, 300, 700});
	CHECK(boundsFromStarts({}, Span{0, 50}) == std::vector<size_t>{0, 50});
}

TEST_CASE("slots: swap with the neighbour, identity on new bounds") {
	LoopState st;
	st.setBounds({0, 10, 20, 30, 40});
	CHECK(st.count() == 4);
	CHECK(st.shiftSlot(1, +1));
	CHECK(st.slotOf == std::vector<int>{0, 2, 1, 3});
	CHECK(st.sliceAt == std::vector<int>{0, 2, 1, 3});
	CHECK(st.shiftSlot(1, +1));
	CHECK(st.sliceAt == std::vector<int>{0, 2, 3, 1});
	CHECK_FALSE(st.shiftSlot(1, +1));
	CHECK_FALSE(st.shiftSlot(0, -1));
	st.values[2].pitch = 7;
	st.setBounds({0, 11, 21, 31, 40});  // same count: order and values kept
	CHECK(st.sliceAt == std::vector<int>{0, 2, 3, 1});
	CHECK(st.values[2].pitch == 7);
	st.setBounds({0, 20, 40});
	CHECK(st.sliceAt == std::vector<int>{0, 1});
	CHECK_FALSE(st.values[1].edited());
	st.setSlotOrder({1, 0});
	CHECK(st.sliceAt == std::vector<int>{1, 0});
	st.setSlotOrder({0, 0});  // not a permutation
	CHECK(st.sliceAt == std::vector<int>{1, 0});
}

TEST_CASE("slice spans follow START/END OFS within the loop") {
	LoopState st;
	st.setBounds({0, 100, 200, 300});
	st.values[1].startOfs = 20;
	st.values[1].endOfs = 50;
	CHECK(st.sliceSpan(1).start == 120);
	CHECK(st.sliceSpan(1).end == 250);
	st.values[2].endOfs = 500;
	CHECK(st.sliceSpan(2).end == 300);
	st.values[0].startOfs = 500;
	CHECK(st.sliceSpan(0).start == 299);
	CHECK(st.sliceSpan(0).end == 300);
}

TEST_CASE("window and start slot wrap inside FIRST..LAST") {
	LoopSettings s;
	CHECK(window(s, 32).first == 0);
	CHECK(window(s, 32).last == 31);
	s.first = 0;
	s.last = 27;
	s.sliceOfs = 4;
	CHECK(startSlot(s, 32, 3) == 7);
	CHECK(startSlot(s, 32, 30) == 6);   // 34 wraps in 28 slots
	CHECK(startSlot(s, 32, -5) == 27);  // -1 wraps to the last
	s.first = 40;
	CHECK(window(s, 32).first == 31);
	CHECK(window(s, 32).last == 31);
	s.first = 10;
	s.last = 5;
	CHECK(window(s, 32).last == 10);
}

TEST_CASE("sliceLoop: manual bars, file tempo, file slices") {
	spools::Audio a;
	a.sampleRate = 44100;
	a.channels = 1;
	a.frames = 124517;  // 2 bars at 170
	a.data[0].assign(a.frames, 0.f);
	spools::OnsetEnvelope env;
	LoopSettings s;
	Slicing auto_ = sliceLoop(a, env, s, 4, 0, {});
	CHECK(auto_.fit.bars == 2);
	CHECK(auto_.bounds.size() == 33);
	CHECK_FALSE(auto_.fromFile);
	s.bars = 4;
	Slicing manual = sliceLoop(a, env, s, 4, 0, {});
	CHECK(manual.fit.bpm == doctest::Approx(340).epsilon(0.001));
	CHECK_FALSE(manual.fit.inRange);
	CHECK(manual.bounds.size() == 65);
	s.bars = 0;
	Slicing file = sliceLoop(a, env, s, 4, 85, {0, 40000, 80000, a.frames});
	CHECK(file.fit.bars == 1);
	CHECK(file.fromFile);
	CHECK(file.bounds.size() == 4);
	s.fileSlices = false;
	CHECK(sliceLoop(a, env, s, 4, 85, {0, 40000, a.frames}).bounds.size() == 17);
}
