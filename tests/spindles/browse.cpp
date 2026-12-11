#include <doctest/doctest.h>
#include <map>
#include "spindles/browse.hpp"

using namespace spindles;

static spools::DirLister fakeFs() {
	static const std::map<std::string, std::vector<spools::DirEntry>> fs = {
		{"/s", {{"breaks", true}, {"notes.txt", false}, {"top.wav", false}, {".hidden", true}}},
		{"/s/breaks", {{"amen 10.wav", false}, {"amen 9.wav", false}, {"cw", true}, {"jungle", true}, {"readme.md", false}}},
		{"/s/breaks/cw", {{"cw_01.wav", false}, {"cw_02.flac", false}, {"deep", true}}},
		{"/s/breaks/cw/deep", {{"x.rx2", false}}},
		{"/s/breaks/jungle", {}},
	};
	return [](const std::string& dir) {
		auto it = fs.find(dir);
		return it == fs.end() ? std::vector<spools::DirEntry>{} : it->second;
	};
}

TEST_CASE("subfolders: sorted, hidden skipped") {
	CHECK(subfolders("/s", fakeFs()) == std::vector<std::string>{"breaks"});
	CHECK(subfolders("/s/breaks", fakeFs()) == std::vector<std::string>{"cw", "jungle"});
}

TEST_CASE("flatList: loops only, natural order, depth and cap") {
	auto names = [](const std::vector<FileEntry>& v) {
		std::vector<std::string> out;
		for (auto& e : v) out.push_back(e.rel + e.name);
		return out;
	};
	CHECK(names(flatList("/s/breaks", 0, fakeFs())) == std::vector<std::string>{"amen 9.wav", "amen 10.wav"});
	CHECK(names(flatList("/s/breaks", 1, fakeFs())) == std::vector<std::string>{"amen 9.wav", "amen 10.wav", "cw/cw_01.wav", "cw/cw_02.flac"});
	CHECK(names(flatList("/s/breaks", 2, fakeFs())).back() == "cw/deep/x.rx2");
	bool more = false;
	auto capped = flatList("/s/breaks", 4, fakeFs(), 3, &more);
	CHECK(capped.size() == 3);
	CHECK(more);
	CHECK(flatList("/s/breaks", 0, fakeFs())[0].path == "/s/breaks/amen 9.wav");
}

TEST_CASE("treeRows open folders and wait for listings") {
	std::map<std::string, std::vector<std::string>> listed = {{"/s", {"breaks"}}, {"/s/breaks", {"cw", "jungle"}}};
	auto children = [&](const std::string& p) -> const std::vector<std::string>* {
		auto it = listed.find(p);
		return it == listed.end() ? nullptr : &it->second;
	};
	std::vector<TreeRoot> roots{{"Home", "/s"}, {"Rack", "/r"}};
	auto rows = treeRows(roots, {}, children);
	REQUIRE(rows.size() == 2);
	CHECK_FALSE(rows[0].open);
	rows = treeRows(roots, {"/s", "/s/breaks", "/r"}, children);
	REQUIRE(rows.size() == 5);
	CHECK(rows[1].name == "breaks");
	CHECK(rows[2].path == "/s/breaks/cw");
	CHECK(rows[2].depth == 2);
	CHECK(rows[4].name == "Rack");
	CHECK_FALSE(rows[4].listed);
}

TEST_CASE("pathChain opens the way down to a folder") {
	CHECK(pathChain("/s", "/s/breaks/cw") == std::vector<std::string>{"/s", "/s/breaks", "/s/breaks/cw"});
	CHECK(pathChain("/s", "/s") == std::vector<std::string>{"/s"});
	CHECK(pathChain("/s", "/elsewhere").empty());
}

#include <cstdio>
#include <fstream>
#include "riff.hpp"

TEST_CASE("sliceSource: REX by name, ACID from chunks") {
	CHECK(sliceSource("/x/loop.RX2") == SliceSource::Rex);
	CHECK(sliceSource("/nope/loop.flac") == SliceSource::None);
	spools::Audio a;
	a.sampleRate = 44100;
	a.channels = 1;
	a.frames = 1001;  // odd data size exercises the pad byte
	a.data[0].assign(a.frames, 0.f);
	auto write = [&](const spools::LoopMeta& meta) {
		const std::string path = "/tmp/spindles_browse_test.wav";
		auto bytes = spools::writeWav(a, meta, spools::SampleFormat::Pcm16);
		std::ofstream(path, std::ios::binary).write((const char*)bytes.data(), std::streamsize(bytes.size()));
		const SliceSource s = sliceSource(path);
		std::remove(path.c_str());
		return s;
	};
	CHECK(write({}) == SliceSource::None);
	spools::LoopMeta cues;
	cues.cues = {{0, ""}, {500, ""}};
	CHECK(write(cues) == SliceSource::Acid);
	spools::LoopMeta acid;
	acid.hasAcid = true;
	acid.bpm = 120;
	CHECK(write(acid) == SliceSource::Acid);
}
