#include "loopstate.hpp"
#include <algorithm>
#include <numeric>

namespace spindles {

Span loopSpan(size_t sourceFrames, long startOfs, long endOfs) {
	const long n = long(sourceFrames);
	long a = std::clamp(startOfs, 0L, std::max(0L, n - 1));
	long b = std::clamp(n + std::min(endOfs, 0L), a + 1, std::max(n, a + 1));
	return {size_t(a), size_t(b)};
}

std::vector<size_t> boundsFromStarts(const std::vector<size_t>& starts, Span span) {
	std::vector<size_t> b{0};
	for (size_t f : starts)
		if (f > span.start && f < span.end && f - span.start > b.back()) b.push_back(f - span.start);
	b.push_back(span.frames());
	return b;
}

Slicing sliceLoop(const spools::Audio& loop, const spools::OnsetEnvelope& env, const LoopSettings& s, int beatsPerBar,
	double fileBpm, const std::vector<size_t>& fileBounds) {
	Slicing out;
	const double secs = loop.seconds();
	if (s.bars > 0) out.fit = {s.bars, bpmFor(secs, s.bars, beatsPerBar), true};
	else if (fileBpm > 0) {
		int n = barsFromTempo(secs, fileBpm, beatsPerBar);
		out.fit = {n, bpmFor(secs, n, beatsPerBar), true};
	}
	else out.fit = fitBars(secs, beatsPerBar, s.bpmMin, s.bpmMax);
	out.fit.inRange = out.fit.bpm >= std::min(s.bpmMin, s.bpmMax) * 0.999 && out.fit.bpm <= std::max(s.bpmMin, s.bpmMax) * 1.001;
	if (s.fileSlices && fileBounds.size() > 2) {
		out.bounds = fileBounds;
		out.fromFile = true;
	}
	else out.bounds = gridSlice(loop, env, out.fit.bars, beatsPerBar, s.grid);
	return out;
}

void LoopState::setBounds(std::vector<size_t> b) {
	if (b.size() < 2) b = {0, b.empty() ? 1 : std::max<size_t>(b[0], 1)};
	const size_t n = b.size() - 1;
	bounds = std::move(b);
	if (values.size() == n) return;
	values.assign(n, SliceValues{});
	slotOf.resize(n);
	std::iota(slotOf.begin(), slotOf.end(), 0);
	sliceAt = slotOf;
}

bool LoopState::shiftSlot(int slice, int dir) {
	if (slice < 0 || slice >= count()) return false;
	const int from = slotOf[size_t(slice)], to = from + (dir > 0 ? 1 : -1);
	if (to < 0 || to >= count()) return false;
	const int other = sliceAt[size_t(to)];
	std::swap(sliceAt[size_t(from)], sliceAt[size_t(to)]);
	slotOf[size_t(slice)] = to;
	slotOf[size_t(other)] = from;
	return true;
}

void LoopState::setSlotOrder(const std::vector<int>& order) {
	if (int(order.size()) != count()) return;
	std::vector<int> inv(order.size(), -1);
	for (size_t i = 0; i < order.size(); i++) {
		if (order[i] < 0 || order[i] >= count() || inv[size_t(order[i])] >= 0) return;
		inv[size_t(order[i])] = int(i);
	}
	slotOf = order;
	sliceAt = inv;
}

Span LoopState::sliceSpan(int slice) const {
	const SliceValues& v = values[size_t(slice)];
	const long end = long(bounds.back());
	long a = std::clamp(long(bounds[size_t(slice)]) + v.startOfs, 0L, end - 1);
	long b = std::clamp(long(bounds[size_t(slice) + 1]) + v.endOfs, a + 1, end);
	return {size_t(a), size_t(b)};
}

int Window::wrap(int slot) const {
	const int n = size();
	return first + ((slot - first) % n + n) % n;
}

Window window(const LoopSettings& s, int count) {
	count = std::max(1, count);
	Window w;
	w.first = std::clamp(s.first, 0, count - 1);
	w.last = s.last < 0 ? count - 1 : std::clamp(s.last, w.first, count - 1);
	return w;
}

int startSlot(const LoopSettings& s, int count, int offset) {
	Window w = window(s, count);
	return w.wrap(w.first + s.sliceOfs + offset);
}

}
