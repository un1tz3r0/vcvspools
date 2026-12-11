#include "walker.hpp"

namespace spindles {

void Walker::begin(int slot, double beat, int count) {
	start = slot;
	at = beat;
	limit = count;
	pending = true;
	cur = -1;
	dir = 1;
	played = 0;
}

int Walker::step(const Window& w, LoopMode mode) {
	switch (mode) {
		case LoopMode::Rev: return w.wrap(cur - 1);
		case LoopMode::Ping: {
			if (w.size() == 1) return cur;
			int next = cur + dir;
			if (next > w.last || next < w.first) {
				dir = -dir;
				next = cur + dir;
			}
			return next;
		}
		default: return w.wrap(cur + 1);
	}
}

Walker::Event Walker::advance(double beat, const LoopState& st, const LoopSettings& s, double framesPerBeat) {
	Event e;
	if (st.count() == 0 || framesPerBeat <= 0) return e;
	const Window w = window(s, st.count());
	auto enter = [&](int slot, double from) {
		cur = w.wrap(slot);
		const int slice = st.sliceAt[size_t(cur)];
		e.slot = cur;
		e.beats = double(st.bounds[size_t(slice) + 1] - st.bounds[size_t(slice)]) / framesPerBeat;
		e.lateBeats = beat - from;
		slotEnd = from + e.beats;
		played++;
	};
	if (pending) {
		if (beat < at) return e;
		pending = false;
		dir = s.mode == LoopMode::Rev ? -1 : 1;
		enter(start, at);
		return e;
	}
	if (cur < 0 || beat < slotEnd) return e;
	const int oneShot = s.mode == LoopMode::One ? w.size() : 0;
	const int cap = limit > 0 && oneShot > 0 ? std::min(limit, oneShot) : limit > 0 ? limit : oneShot;
	if (cap > 0 && played >= cap) {
		cur = -1;
		e.ended = true;
		return e;
	}
	const double from = slotEnd;
	const int next = step(w, s.mode);
	enter(next, from);
	e.wrapped = cur == w.wrap(start);
	return e;
}

Walker::Event Playback::process(const In& in, const LoopState& st, const LoopSettings& s, double framesPerBeat) {
	const double q = in.t.running ? quantBeats(s.quant, in.beatsPerBar) : 0;
	if (!in.gatePatched) {
		gate = GateTracker{};
		if (!in.t.running) w.stop();
		else if (in.t.started || in.t.reset || in.restart || (!w.active() && s.mode != LoopMode::One))
			w.begin(startSlot(s, st.count(), in.offset), nextStart(in.t.beat, q), 0);
	}
	else {
		GateTracker::Edge g = gate.process(in.gateHigh, in.dt);
		if (in.restart && w.active()) w.begin(startSlot(s, st.count(), in.offset), nextStart(in.t.beat, q), 0);
		if (g.rise) w.begin(startSlot(s, st.count(), in.offset), nextStart(in.t.beat, q), 0);
		if (g.trigger) w.setLimit(in.length);
		if (g.release) w.stop();
	}
	return w.advance(in.t.beat, st, s, framesPerBeat);
}

}
