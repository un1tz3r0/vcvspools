#include "voice.hpp"
#include <algorithm>
#include <cmath>

namespace spindles {

FilterSetting bimodalFilter(float f) {
	f = std::clamp(f, -1.f, 1.f);
	if (std::fabs(f) <= 0.02f) return {};
	const float x = (std::fabs(f) - 0.02f) / 0.98f;  // 0..1 away from centre
	if (f < 0) return {spools::FilterType::LP12, 20000.f * std::pow(20.f / 20000.f, x)};
	return {spools::FilterType::HP12, 20.f * std::pow(20000.f / 20.f, x)};
}

float dbToGain(float db) { return db <= -60.f ? 0.f : std::pow(10.f, db / 20.f); }

void Voices::trigger(const spools::Audio* audio, const LoopState& st, int slice, float engineRate) {
	if (!audio || slice < 0 || slice >= st.count()) return;
	sampleRate = engineRate;
	int live = 0, oldest = -1, idle = -1;
	for (int i = 0; i < kPlayers; i++) {
		if (!v[i].p.active()) { if (idle < 0) idle = i; continue; }
		if (v[i].p.stopping()) continue;
		live++;
		if (oldest < 0 || v[i].order < v[oldest].order) oldest = i;
	}
	if (live >= 2) v[oldest].p.stop(0.002f);
	if (idle < 0) {
		idle = 0;  // every player busy: reuse the one fading out longest
		for (int i = 1; i < kPlayers; i++)
			if (v[i].order < v[idle].order) idle = i;
		v[idle].p.kill();
	}
	Voice& o = v[idle];
	const SliceValues& sv = st.values[size_t(slice)];
	const Span s = st.sliceSpan(slice);
	const double len = double(s.frames()) * std::max(0.f, sv.duration);
	spools::SlicePlayer::Span span{double(s.start), std::min(double(st.bounds.back()), double(s.start) + std::max(len, 1.0)), false};
	o.slice = slice;
	o.order = ++counter;
	o.pitch = sv.pitch;
	o.appliedPmod = pmod;
	o.rateBase = audio->sampleRate / engineRate;
	const double rate = o.rateBase * std::pow(2.0, (sv.pitch + pmod) / 12.0);
	o.p.start(audio, span, rate, engineRate);
	o.t = 0;
	o.length = (span.end - span.start) / (audio->sampleRate * std::pow(2.0, (sv.pitch + pmod) / 12.0));
	o.attack = sv.attack;
	o.decay = sv.decay;
	o.gain = dbToGain(sv.volume);
	const FilterSetting fs = bimodalFilter(sv.filter);
	o.f.reset();
	if (fs.type != spools::FilterType::Off) o.f.set(fs.type, std::log2(fs.hz / 261.6256f), sv.res, engineRate);
	else o.f.type = spools::FilterType::Off;
	if (sv.duration <= 0) o.p.kill();
}

void Voices::process(float& l, float& r) {
	l = r = 0;
	const double dt = 1.0 / sampleRate;
	for (Voice& o : v) {
		if (!o.p.active()) continue;
		if (o.appliedPmod != pmod) {
			o.appliedPmod = pmod;
			o.p.setRate(o.rateBase * std::pow(2.0, (o.pitch + pmod) / 12.0));
		}
		float a = 0, b = 0;
		if (!o.p.process(a, b)) continue;
		float env = o.gain;
		if (o.attack > 0 && o.t < o.attack) env *= float(o.t / o.attack);
		if (o.decay > 0) {
			const double left = o.length - o.t;
			if (left < o.decay) env *= float(std::max(0.0, left / o.decay));
		}
		o.t += dt;
		l += o.f.process(0, a) * env;
		r += o.f.process(1, b) * env;
	}
}

int Voices::active() const {
	int n = 0;
	for (const Voice& o : v) n += o.p.active();
	return n;
}

double Voices::position(int slice) const {
	const Voice* best = nullptr;
	for (const Voice& o : v)
		if (o.p.active() && o.slice == slice && (!best || o.order > best->order)) best = &o;
	return best ? best->p.position() : -1;
}

}
