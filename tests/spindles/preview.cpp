#include <doctest/doctest.h>
#include <cmath>
#include "spindles/preview.hpp"

using namespace spindles;

TEST_CASE("preview: columns follow the audio and survive a round trip") {
	spools::Audio a;
	a.sampleRate = 48000;
	a.channels = 1;
	a.frames = 48000;
	for (size_t i = 0; i < a.frames; i++) a.data[0].push_back(i < a.frames / 2 ? 0.5f * float(std::sin(i * 0.05)) : 0.f);
	spools::WaveformMips mips;
	mips.build(a);
	Preview p = makePreview(a, mips);
	p.fileBpm = 128;
	p.fileSlices = 16;
	p.source = SliceSource::Acid;
	REQUIRE(p.columns.size() == size_t(Preview::kColumns));
	CHECK(p.seconds == doctest::Approx(1.0));
	CHECK(p.columns[10].hi == doctest::Approx(64).epsilon(0.05));
	CHECK(p.columns[10].lo == doctest::Approx(-64).epsilon(0.05));
	CHECK(p.columns[100].hi == 0);

	auto bytes = encodePreview(p);
	Preview q;
	REQUIRE(decodePreview(bytes.data(), bytes.size(), q));
	CHECK(q.fileBpm == 128);
	CHECK(q.fileSlices == 16);
	CHECK(q.source == SliceSource::Acid);
	CHECK(q.columns[10].hi == p.columns[10].hi);
	CHECK(q.columns[10].g == p.columns[10].g);
	CHECK_FALSE(decodePreview(bytes.data(), bytes.size() - 1, q));
	bytes[0] = 'X';
	CHECK_FALSE(decodePreview(bytes.data(), bytes.size(), q));
}

TEST_CASE("preview cache: names change with the file, evictions drop the oldest") {
	CHECK(previewName("/a.wav", 10, 1) == previewName("/a.wav", 10, 1));
	CHECK(previewName("/a.wav", 10, 1) != previewName("/a.wav", 10, 2));
	CHECK(previewName("/a.wav", 10, 1) != previewName("/b.wav", 10, 1));
	CHECK(previewName("/a.wav", 10, 1).size() == 20);
	std::vector<CacheFile> files = {{"old", 40, 1}, {"new", 40, 3}, {"mid", 40, 2}};
	CHECK(cacheEvictions(files, 100) == std::vector<std::string>{"old"});
	CHECK(cacheEvictions(files, 120).empty());
	CHECK(cacheEvictions(files, 0).size() == 3);
}
