#include <doctest/doctest.h>
#include "patternopts.hpp"

using namespace spools;

static Pattern threeClips() {  // slices 0, 1, 2 on steps 0, 4, 10 of 16
	Pattern p;
	p.place(4, 1);
	p.place(10, 2);
	return p;
}

TEST_CASE("every option round-trips through its index, and defaults match a new pattern") {
	Pattern p;
	for (int o = 0; o < kOpts; o++) {
		const Opt opt = Opt(o);
		CHECK(optIndex(p, opt) == optDefault(p, opt));
		for (int i = 0; i < optCount(p, opt); i++) {
			Pattern q;
			setOptIndex(q, opt, i);
			CHECK(optIndex(q, opt) == i);
			CHECK_FALSE(optLabel(q, opt, i).empty());
		}
	}
	setOptIndex(p, Opt::LoopTo, 3);
	setOptIndex(p, Opt::LoopFrom, 6);
	CHECK(p.opt.loopTo == 6);
	CHECK(optLabel(p, Opt::Length, 8) == "×1.00");
	CHECK(optLabel(p, Opt::End, EndPattern1 + 2) == "pattern 3");
}

TEST_CASE("clip rows: chance, ratchet rate and repeat") {
	Clip c;
	setClipRowIndex(c, ClipRow::Chance, 10);
	CHECK(c.chance == 0.5f);
	setClipRowIndex(c, ClipRow::Rate, 99);
	CHECK(clipRowLabel(ClipRow::Rate, clipRowIndex(c, ClipRow::Rate)) == "×8");
	setClipRowIndex(c, ClipRow::Repeat, 2);
	CHECK(c.repeat == 3);
}

TEST_CASE("reverse plays the clips' spans backwards") {
	Pattern p = threeClips();
	reverseClips(p);
	REQUIRE(p.clips.size() == 3);
	CHECK(p.clips[0].step == 0);
	CHECK(p.clips[0].slice == 2);
	CHECK(p.clips[1].step == 6);
	CHECK(p.clips[1].slice == 1);
	CHECK(p.clips[2].step == 12);
	CHECK(p.clips[2].slice == 0);
}

TEST_CASE("rotate wraps, and step 1 keeps sounding the clip that runs over it") {
	Pattern p = threeClips();
	rotateClips(p, 2);
	REQUIRE(p.clips.size() == 4);
	CHECK(p.clips[0].slice == 2);
	CHECK(p.clips[1].step == 2);
	CHECK(p.clips[3].step == 12);
	p = threeClips();
	rotateClips(p, -4);
	CHECK(p.clips[0].slice == 1);
	CHECK(p.clips.back().step == 12);
	CHECK(p.clips.back().slice == 0);
}

TEST_CASE("shuffle moves slices between clip steps and keeps the steps") {
	Pattern p = threeClips();
	shuffleSlices(p, 7);
	REQUIRE(p.clips.size() == 3);
	CHECK(p.clips[1].step == 4);
	int sum = 0;
	for (auto& c : p.clips) sum += c.slice;
	CHECK(sum == 3);
	clearClips(p);
	CHECK(p.clips.size() == 1);
	CHECK(p.steps == 16);
}
