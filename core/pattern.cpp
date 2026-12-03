#include "pattern.hpp"
#include <algorithm>
#include "edit.hpp"
#include "loop.hpp"

namespace spools {

void Pattern::normalize(int slices) {
	steps = std::clamp(steps, 1, kMaxSteps);
	std::vector<Clip> out;
	for (auto it = clips.rbegin(); it != clips.rend(); ++it) {  // later clips win
		Clip c = *it;
		if (c.step < 0 || c.step >= steps || c.slice < 0 || (slices > 0 && c.slice >= slices)) continue;
		if (std::any_of(out.begin(), out.end(), [&](const Clip& o) { return o.step == c.step; })) continue;
		c.length = std::clamp(c.length, kMinLength, kMaxLength);
		out.push_back(c);
	}
	std::sort(out.begin(), out.end(), [](const Clip& a, const Clip& b) { return a.step < b.step; });
	if (out.empty() || out[0].step != 0) out.insert(out.begin(), Clip{});
	clips = std::move(out);
}

void Pattern::place(int step, int slice, float length) {
	clips.push_back({step, slice, length});
	normalize();
}

void Pattern::remove(int step) {
	clips.erase(std::remove_if(clips.begin(), clips.end(), [&](const Clip& c) { return c.step == step; }), clips.end());
	normalize();
}

void Pattern::move(int from, int to) {
	auto it = std::find_if(clips.begin(), clips.end(), [&](const Clip& c) { return c.step == from; });
	if (it == clips.end() || from == to || to < 0 || to >= steps) return;
	Clip c = *it;
	clips.erase(it);
	c.step = to;
	clips.push_back(c);
	normalize();
}

void Pattern::setSteps(int n) {
	steps = n;
	normalize();
}

const Clip& Pattern::clipAt(int step) const {
	auto it = std::upper_bound(clips.begin(), clips.end(), step, [](int s, const Clip& c) { return s < c.step; });
	return it == clips.begin() ? clips.front() : *(it - 1);
}

int Pattern::gapAfter(size_t i) const {
	return (i + 1 < clips.size() ? clips[i + 1].step : steps) - clips[i].step;
}

void carryPatterns(const Loop& from, Loop& to) {
	to.patterns = from.patterns;
	const size_t lo = to.crop.start, hi = to.crop.end;
	for (auto& p : to.patterns) {
		for (auto& c : p.clips) {
			if (size_t(c.slice) >= from.slices.size()) { c.slice = -1; continue; }
			const size_t f = from.slices[c.slice].start + from.crop.start;
			c.slice = f < lo || f >= hi ? -1 : int(sliceAt(to, f - lo));
		}
		p.normalize(int(to.slices.size()));
	}
}

}
