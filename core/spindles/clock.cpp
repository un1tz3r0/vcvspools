#include "clock.hpp"
#include <algorithm>

namespace spindles {

double multiplier(float knob, float cv, bool steps) {
	if (!steps) return std::pow(2.0, std::clamp(double(knob) + cv, -2.0, 2.0));
	static constexpr double kSteps[7] = {0.25, 1.0 / 3, 0.5, 1, 2, 3, 4};
	const double want = std::pow(2.0, double(knob));
	int best = 3;
	for (int i = 0; i < 7; i++)
		if (std::fabs(std::log(kSteps[i] / want)) < std::fabs(std::log(kSteps[best] / want))) best = i;
	return kSteps[std::clamp(best + int(std::lround(cv)), 0, 6)];
}

double quantBeats(StartQuant q, int beatsPerBar) {
	switch (q) {
		case StartQuant::Sixteenth: return 0.25;
		case StartQuant::Beat: return 1;
		case StartQuant::Bar: return beatsPerBar;
		default: return 0;
	}
}

double nextStart(double beat, double grid) {
	if (grid <= 0) return beat;
	const double k = std::ceil(beat / grid - 1e-9);
	return k * grid;
}

Transport::Out Transport::process(const In& in, double dt) {
	Out o;
	if (in.runPatched) running = in.runHigh;
	else if (in.playToggle) running = !running;
	if (in.resetEdge) {
		tb.reset();
		lastTb = 0;
		beat = 0;
		o.reset = true;
	}
	tb.setPpqn(in.ppqn);
	tb.setFallbackBpm(in.bpm);
	if (running && !wasRunning) o.started = true;
	wasRunning = running;
	const double before = beat;
	tb.process(in.clockPatched, in.clockEdge, dt);
	double d = tb.phase() - lastTb;
	lastTb = tb.phase();
	if (d < 0) d = 0;
	if (running || in.keepTime) beat += d * in.mult;
	o.beat = beat;
	o.dBeat = beat - before;
	o.running = running;
	const double pb = before * in.ppqn;
	const bool onPulse = std::fabs(pb - std::round(pb)) < 1e-9;
	o.clockTick = running && (std::floor(beat * in.ppqn + 1e-9) > std::floor(pb + 1e-9) || (o.started && onPulse));
	return o;
}

}
