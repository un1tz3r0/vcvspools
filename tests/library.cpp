#include <doctest/doctest.h>
#include <cstdio>
#include "file.hpp"
#include "library.hpp"

using namespace spools;

TEST_CASE("a folder's loops: supported files only, in natural order") {
	auto l = loopsIn({"b10.wav", "notes.txt", "B2.WAV", "a.rx2", ".hidden.wav", "kick.aiff", "x.spools.json", "loop.flac"});
	REQUIRE(l.size() == 5);
	CHECK(l[0] == "a.rx2");
	CHECK(l[1] == "B2.WAV");
	CHECK(l[2] == "b10.wav");
	CHECK(l[3] == "kick.aiff");
	CHECK(l[4] == "loop.flac");
	CHECK(naturalLess("amen 9.wav", "amen 10.wav"));
	CHECK_FALSE(naturalLess("amen 10.wav", "amen 9.wav"));
	CHECK(naturalLess("loop.wav", "loop1.wav"));
}

TEST_CASE("stepping through a folder wraps at both ends") {
	CHECK(stepIndex(0, 5, -1) == 4);
	CHECK(stepIndex(4, 5, 1) == 0);
	CHECK(stepIndex(2, 5, 1) == 3);
	CHECK(stepIndex(-1, 5, 1) == 0);  // current file not in the list: start at the first
	CHECK(stepIndex(-1, 5, -1) == 4);
	CHECK(stepIndex(0, 0, 1) == -1);
}

TEST_CASE("where a loaded loop's slices come from") {
	CHECK(sliceSource(true, Origin::Rex, true) == SliceSource::Sidecar);
	CHECK(sliceSource(false, Origin::Rex, true) == SliceSource::File);
	CHECK(sliceSource(false, Origin::Acid, false) == SliceSource::File);
	CHECK(sliceSource(false, Origin::Plain, true) == SliceSource::Auto);
	CHECK(sliceSource(false, Origin::Plain, false) == SliceSource::Whole);
	CHECK(sidecarPath("/a/b/amen.wav") == "/a/b/amen.wav.spools.json");
}

TEST_CASE("file stamps and atomic writes") {
	const std::string path = "build/host/stamp-test.bin";
	const uint8_t a[] = {1, 2, 3};
	REQUIRE(writeFileAtomic(path, a, sizeof a));
	FileStamp s = fileStamp(path);
	CHECK(s.ok);
	CHECK(s.size == 3);
	const uint8_t b[] = {4, 5, 6, 7, 8};
	REQUIRE(writeFileAtomic(path, b, sizeof b));  // replaces an existing file
	std::vector<uint8_t> back;
	REQUIRE(readFile(path, back));
	CHECK(back.size() == 5);
	CHECK(fileStamp(path).size == 5);
	CHECK_FALSE(fileStamp("build/host/no-such-file").ok);
	CHECK_FALSE(writeFileAtomic("build/host/no-such-dir/x.bin", a, sizeof a));
	std::remove(path.c_str());
}
