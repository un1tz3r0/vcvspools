#include <doctest/doctest.h>
#include "edit.hpp"
#include "pattern.hpp"

using namespace spools;

static std::shared_ptr<Loop> evenLoop(size_t slices) {
	auto a = std::make_shared<Audio>();
	a->sampleRate = 48000;
	a->channels = 1;
	a->frames = 48000;
	a->data[0].assign(48000, 0.f);
	return sliceEvenly(*makeLoop(a, {0, 48000}, 120, true, {}), slices);
}

TEST_CASE("a new pattern plays slice 1 from step 1 for 16 steps") {
	Pattern p;
	CHECK(p.isDefault());
	CHECK(p.steps == 16);
	REQUIRE(p.clips.size() == 1);
	CHECK(p.clips[0] == Clip{0, 0, 1});
	CHECK(p.clipAt(15).slice == 0);
	CHECK(p.gapAfter(0) == 16);
	CHECK(Loop{}.patterns.size() == 8);
}

TEST_CASE("placing, moving and removing clips keeps one sorted clip per step and step 1 filled") {
	Pattern p;
	p.place(8, 3);
	p.place(4, 6, 1.5f);
	p.place(8, 2);  // replaces
	REQUIRE(p.clips.size() == 3);
	CHECK(p.clips[1] == Clip{4, 6, 1.5f});
	CHECK(p.clips[2] == Clip{8, 2, 1});
	CHECK(p.clipAt(7).slice == 6);
	CHECK(p.gapAfter(1) == 4);
	CHECK(p.gapAfter(2) == 8);
	p.move(4, 8);
	REQUIRE(p.clips.size() == 2);
	CHECK(p.clips[1] == Clip{8, 6, 1.5f});
	p.place(0, 5);
	p.remove(0);
	CHECK(p.clips[0] == Clip{0, 0, 1});
	p.place(12, 1, 9.f);
	CHECK(p.clips.back().length == Pattern::kMaxLength);
	p.setSteps(10);
	CHECK(p.clips.back().step == 8);
	p.place(40, 1);
	CHECK(p.clips.back().step == 8);  // past the end
	CHECK_FALSE(p.isDefault());
}

TEST_CASE("normalize drops slices that no longer exist and fixes the step count") {
	Pattern p;
	p.steps = 200;
	p.clips = {{3, 9, 1}, {0, 2, 0.1f}, {3, 1, 1}};
	p.normalize(4);
	CHECK(p.steps == Pattern::kMaxSteps);
	REQUIRE(p.clips.size() == 2);
	CHECK(p.clips[0] == Clip{0, 2, Pattern::kMinLength});
	CHECK(p.clips[1] == Clip{3, 1, 1});
}

TEST_CASE("slice edits carry clips to the slice holding their old start") {
	auto l = std::const_pointer_cast<Loop>(std::shared_ptr<const Loop>(evenLoop(4)));
	l->patterns[2].place(4, 3);
	l->patterns[2].place(8, 1);
	auto split = addSlice(*l, 6000);  // inside slice 0: later slices shift up
	CHECK(split->patterns[2].clips[1].slice == 4);
	CHECK(split->patterns[2].clips[2].slice == 2);
	auto merged = removeSlice(*l, 1);  // slice 1 merges into 0
	CHECK(merged->patterns[2].clips[1].slice == 2);
	CHECK(merged->patterns[2].clips[2].slice == 0);
	auto cropped = recrop(*l, {24000, 48000});  // keeps slices 2 and 3 only
	REQUIRE(cropped->patterns[2].clips.size() == 2);
	CHECK(cropped->patterns[2].clips[1] == Clip{4, 1, 1});
	auto even = sliceEvenly(*l, 2);
	CHECK(even->patterns[2].clips[1].slice == 1);
	CHECK(even->patterns[2].clips[2].slice == 0);
	CHECK(moveBoundary(*l, 1, 15000)->patterns[2] == l->patterns[2]);
}

TEST_CASE("slices start unmuted with zero CV") {
	SliceParams p;
	CHECK_FALSE(p.mute);
	CHECK(p.cvA == 0);
	CHECK(p.cvB == 0);
}

TEST_CASE("pattern options clamp, and end actions pick the next pattern") {
	Pattern p;
	p.opt.loopFrom = 20;
	p.opt.loopTo = 99;
	p.opt.stepChance = 5;
	p.clips[0].repeat = 40;
	p.normalize();
	CHECK(p.opt.loopFrom == 15);
	CHECK(p.opt.loopTo == -1);
	CHECK(p.loopEnd() == 15);
	CHECK(p.opt.stepChance == 2);
	CHECK(p.clips[0].repeat == kMaxRepeat);
	CHECK_FALSE(p.isDefault());
	CHECK(gridStepsPerBar(PatternOptions{}.grid) == 16);
	CHECK(startBars(kStartPatternEnd) < 0);
	CHECK(ratchetHits(4) == 6);

	PatternBank bank;
	CHECK(endTarget(bank, 7, EndNext, 0) == 0);
	CHECK(endTarget(bank, 0, EndPrevious, 0) == 7);
	CHECK(endTarget(bank, 3, EndStop, 0) == -1);
	CHECK(endTarget(bank, 3, EndPattern1 + 5, 0) == 5);
	bank[6].place(4, 1);
	CHECK(endTarget(bank, 3, EndRandom, 0.99f) == 6);
	CHECK(endTarget(bank, 6, EndRandom, 0.5f) != 6);
}
