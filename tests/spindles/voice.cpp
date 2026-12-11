#include <doctest/doctest.h>
#include <cmath>
#include "spindles/voice.hpp"

using namespace spindles;

static spools::Audio tone(size_t frames, float sr = 48000) {
	spools::Audio a;
	a.sampleRate = sr;
	a.channels = 1;
	a.frames = frames;
	for (size_t i = 0; i < frames; i++) a.data[0].push_back(0.5f * std::sin(float(i) * 0.05f));
	return a;
}

// Runs until silent; returns the number of samples that were not.
static int run(Voices& vs, int max = 200000) {
	int n = 0;
	for (int i = 0; i < max && vs.active(); i++, n++) {
		float l, r;
		vs.process(l, r);
	}
	return n;
}

TEST_CASE("bimodal filter and gain") {
	CHECK(bimodalFilter(0).type == spools::FilterType::Off);
	CHECK(bimodalFilter(0.015f).type == spools::FilterType::Off);
	CHECK(bimodalFilter(-1).type == spools::FilterType::LP12);
	CHECK(bimodalFilter(-1).hz == doctest::Approx(20));
	CHECK(bimodalFilter(-0.021f).hz == doctest::Approx(20000).epsilon(0.01));
	CHECK(bimodalFilter(1).type == spools::FilterType::HP12);
	CHECK(bimodalFilter(1).hz == doctest::Approx(20000));
	CHECK(bimodalFilter(0.51f).hz == doctest::Approx(std::sqrt(20.f * 20000.f)).epsilon(0.01));
	CHECK(dbToGain(-60) == 0);
	CHECK(dbToGain(0) == 1);
	CHECK(dbToGain(6) == doctest::Approx(1.995).epsilon(0.01));
}

TEST_CASE("duration sets how long a slice plays, up to the loop end") {
	spools::Audio a = tone(4800);
	LoopState st;
	st.setBounds({0, 1200, 2400, 3600, 4800});
	Voices vs;
	vs.trigger(&a, st, 0, 48000);
	CHECK(run(vs) == doctest::Approx(1200).epsilon(0.05));
	st.values[0].duration = 0.5f;
	vs.trigger(&a, st, 0, 48000);
	CHECK(run(vs) == doctest::Approx(600).epsilon(0.08));
	st.values[0].duration = 3;  // rings on through slices 1 and 2
	vs.trigger(&a, st, 0, 48000);
	CHECK(run(vs) == doctest::Approx(3600).epsilon(0.05));
	st.values[3].duration = 4;  // clamped at the loop end
	vs.trigger(&a, st, 3, 48000);
	CHECK(run(vs) == doctest::Approx(1200).epsilon(0.05));
	st.values[1].pitch = 12;  // an octave up plays twice as fast
	vs.trigger(&a, st, 1, 48000);
	CHECK(run(vs) == doctest::Approx(600).epsilon(0.08));
	st.values[2].duration = 0;
	vs.trigger(&a, st, 2, 48000);
	CHECK(run(vs) == 0);
}

TEST_CASE("two voices overlap; a third start fades the oldest") {
	spools::Audio a = tone(48000);
	LoopState st;
	st.setBounds({0, 12000, 24000, 36000, 48000});
	Voices vs;
	vs.trigger(&a, st, 0, 48000);
	vs.trigger(&a, st, 1, 48000);
	CHECK(vs.active() == 2);
	vs.trigger(&a, st, 2, 48000);
	CHECK(vs.active() == 3);  // slice 0 is fading out
	for (int i = 0; i < 200; i++) {
		float l, r;
		vs.process(l, r);
	}
	CHECK(vs.active() == 2);
	CHECK(vs.position(0) < 0);
	CHECK(vs.position(2) > 24000);
}

TEST_CASE("attack, decay and volume shape the level") {
	spools::Audio a;
	a.sampleRate = 48000;
	a.channels = 1;
	a.frames = 9600;
	a.data[0].assign(a.frames, 1.f);
	LoopState st;
	st.setBounds({0, 4800, 9600});
	st.values[0].attack = 0.05f;
	st.values[0].decay = 0.02f;
	st.values[0].volume = -6;
	Voices vs;
	vs.trigger(&a, st, 0, 48000);
	std::vector<float> out;
	for (int i = 0; i < 4900; i++) {
		float l, r;
		vs.process(l, r);
		out.push_back(l);
	}
	CHECK(out[1200] == doctest::Approx(0.5f * 0.501f).epsilon(0.05));  // halfway up the attack
	CHECK(out[2900] == doctest::Approx(0.501f).epsilon(0.02));         // full level
	CHECK(out[4320] == doctest::Approx(0.501f * 0.5f).epsilon(0.08));  // halfway down the decay
}
