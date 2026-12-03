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
		c.chance = std::clamp(c.chance, 0.f, 1.f);
		c.rate = std::clamp(c.rate, 0, kRatchetRates - 1);
		c.repeat = std::clamp(c.repeat, 1, kMaxRepeat);
		out.push_back(c);
	}
	std::sort(out.begin(), out.end(), [](const Clip& a, const Clip& b) { return a.step < b.step; });
	if (out.empty() || out[0].step != 0) out.insert(out.begin(), Clip{});
	clips = std::move(out);
	PatternOptions& o = opt;
	o.grid = std::clamp(o.grid, 0, kGrids - 1);
	o.startAt = std::clamp(o.startAt, 0, kStarts - 1);
	o.loopFrom = std::clamp(o.loopFrom, 0, steps - 1);
	if (o.loopTo >= steps - 1) o.loopTo = -1;
	if (o.loopTo >= 0) o.loopTo = std::max(o.loopTo, o.loopFrom);
	o.loops = std::clamp(o.loops, 0, 16);
	o.endAction = std::clamp(o.endAction, 0, kEndActions - 1);
	o.altAction = std::clamp(o.altAction, 0, kEndActions - 1);
	o.endChance = std::clamp(o.endChance, 0.f, 1.f);
	o.stepChance = std::clamp(o.stepChance, 0.f, 2.f);
	o.pitch = std::clamp(o.pitch, -24.f, 24.f);
	o.length = std::clamp(o.length, kMinLength, kMaxLength);
	o.offset = std::clamp(o.offset, -1.f, 1.f);
	o.rate = std::clamp(o.rate, -2.f, 2.f);
	o.mult = std::clamp(o.mult, -3, 3);
}

void Pattern::place(int step, int slice, float length) {
	Clip c;
	c.step = step;
	c.slice = slice;
	c.length = length;
	clips.push_back(c);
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

int endTarget(const PatternBank& bank, int current, int action, float r) {
	switch (action) {
		case EndRepeat: return current;
		case EndNext: return (current + 1) % kPatterns;
		case EndPrevious: return (current + kPatterns - 1) % kPatterns;
		case EndFirst: return 0;
		case EndStop: return -1;
		case EndRandom: {
			std::vector<int> pick;
			for (int i = 0; i < kPatterns; i++)
				if (i != current && !bank[size_t(i)].isDefault()) pick.push_back(i);
			if (pick.empty())
				for (int i = 0; i < kPatterns; i++)
					if (i != current) pick.push_back(i);
			return pick[std::min(pick.size() - 1, size_t(std::max(0.f, r) * float(pick.size())))];
		}
		default: return std::clamp(action - EndPattern1, 0, kPatterns - 1);
	}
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
