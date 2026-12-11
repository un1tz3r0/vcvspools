#include <doctest/doctest.h>
#include "riff.hpp"
#include "spindles/files.hpp"

using namespace spindles;

TEST_CASE("sidecar path and crop") {
	CHECK(sidecarPath("/x/amen.wav") == "/x/amen.wav.spindles.json");
	spools::Audio a;
	a.sampleRate = 48000;
	a.channels = 2;
	a.frames = 10;
	for (int c = 0; c < 2; c++)
		for (int i = 0; i < 10; i++) a.data[c].push_back(float(i + 100 * c));
	auto b = cropAudio(a, Span{3, 7});
	CHECK(b->frames == 4);
	CHECK(b->data[0].front() == 3);
	CHECK(b->data[1].back() == 106);
	CHECK(cropAudio(a, Span{8, 20})->frames == 2);
}

TEST_CASE("Acidized WAV export carries tempo, beats and slice cues") {
	spools::Audio a;
	a.sampleRate = 44100;
	a.channels = 1;
	a.frames = 4000;
	a.data[0].assign(a.frames, 0.25f);
	LoopState st;
	st.setBounds({0, 1000, 2000, 3000, 4000});
	auto bytes = exportAcidWav(a, st, 165, 2, 4);
	spools::LoopMeta m;
	REQUIRE(spools::readWavMeta(bytes.data(), bytes.size(), m));
	CHECK(m.hasAcid);
	CHECK(m.bpm == doctest::Approx(165));
	CHECK(m.beats == 8);
	REQUIRE(m.cues.size() == 4);
	CHECK(m.cues[2].frame == 2000);
	CHECK(m.hasLoop);
	CHECK(m.loopEnd == 4000);
}

TEST_CASE("Debounce waits for a quiet second") {
	Debounce d;
	CHECK_FALSE(d.ready(0));
	d.touch(0);
	CHECK_FALSE(d.ready(0.5));
	d.touch(0.8);
	CHECK_FALSE(d.ready(1.5));
	CHECK(d.ready(1.9));
	CHECK_FALSE(d.ready(3));
}
