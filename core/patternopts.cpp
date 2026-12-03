#include "patternopts.hpp"
#include <algorithm>
#include <cmath>
#include <random>

namespace spools {

namespace {
const char* kGridNames[kGrids] = {"1 bar", "1/2", "1/4", "1/8", "1/12", "1/16", "1/24", "1/32", "1/64"};
const char* kStartNames[kStarts] = {"now", "1/32", "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars", "pattern end"};
const char* kActionNames[EndPattern1] = {"repeat", "next", "previous", "first", "random", "stop"};
const char* kMultNames[7] = {"×1/8", "×1/4", "×1/2", "×1", "×2", "×4", "×8"};

std::string action(int i) { return i < EndPattern1 ? kActionNames[i] : "pattern " + std::to_string(i - EndPattern1 + 1); }
std::string pct(double v) { return std::to_string(int(std::lround(v * 100))) + "%"; }
std::string fmt(const char* f, double v) {
	char b[32];
	std::snprintf(b, sizeof b, f, v);
	return b;
}
int near(double v) { return int(std::lround(v)); }
}

const char* optName(Opt o) {
	static const char* names[kOpts] = {"GRID", "STEPS", "START AT", "START FROM", "LOOP FROM", "LOOP TO", "LOOPS", "STEP CHANCE",
		"END", "END CHANCE", "ALT", "MULT", "PITCH", "LENGTH", "OFFSET", "RATE"};
	return names[int(o)];
}

// Value lists: chances in 5 % steps, LENGTH in quarter octaves (×1/4..×4), OFFSET in 1/32 cycles, RATE in semitones.
int optCount(const Pattern& p, Opt o) {
	switch (o) {
		case Opt::Grid: return kGrids;
		case Opt::Steps: return Pattern::kMaxSteps;
		case Opt::StartAt: return kStarts;
		case Opt::StartFrom: return 2;
		case Opt::LoopFrom: return p.steps;
		case Opt::LoopTo: return p.steps;
		case Opt::Loops: return 17;
		case Opt::StepChance: return 41;
		case Opt::End:
		case Opt::Alt: return kEndActions;
		case Opt::EndChance: return 21;
		case Opt::Mult: return 7;
		case Opt::Pitch: return 49;
		case Opt::Length: return 17;
		case Opt::Offset: return 65;
		case Opt::Rate: return 49;
		default: return 1;
	}
}

int optIndex(const Pattern& p, Opt o) {
	const PatternOptions& t = p.opt;
	switch (o) {
		case Opt::Grid: return t.grid;
		case Opt::Steps: return p.steps - 1;
		case Opt::StartAt: return t.startAt;
		case Opt::StartFrom: return t.continuePhase;
		case Opt::LoopFrom: return t.loopFrom;
		case Opt::LoopTo: return p.loopEnd();
		case Opt::Loops: return t.loops;
		case Opt::StepChance: return near(t.stepChance * 20);
		case Opt::End: return t.endAction;
		case Opt::EndChance: return near(t.endChance * 20);
		case Opt::Alt: return t.altAction;
		case Opt::Mult: return t.mult + 3;
		case Opt::Pitch: return near(t.pitch) + 24;
		case Opt::Length: return near(std::log2(t.length) * 4) + 8;
		case Opt::Offset: return near(t.offset * 32) + 32;
		case Opt::Rate: return near(t.rate * 12) + 24;
		default: return 0;
	}
}

int optDefault(const Pattern& p, Opt o) {
	Pattern d;
	d.steps = p.steps;
	return o == Opt::Steps ? Pattern{}.steps - 1 : optIndex(d, o);
}

void setOptIndex(Pattern& p, Opt o, int i) {
	i = std::clamp(i, 0, optCount(p, o) - 1);
	PatternOptions& t = p.opt;
	switch (o) {
		case Opt::Grid: t.grid = i; break;
		case Opt::Steps: p.steps = i + 1; break;
		case Opt::StartAt: t.startAt = i; break;
		case Opt::StartFrom: t.continuePhase = i == 1; break;
		case Opt::LoopFrom: t.loopFrom = i; if (t.loopTo >= 0 && t.loopTo < i) t.loopTo = i; break;
		case Opt::LoopTo: t.loopTo = i; t.loopFrom = std::min(t.loopFrom, i); break;
		case Opt::Loops: t.loops = i; break;
		case Opt::StepChance: t.stepChance = i / 20.f; break;
		case Opt::End: t.endAction = i; break;
		case Opt::EndChance: t.endChance = i / 20.f; break;
		case Opt::Alt: t.altAction = i; break;
		case Opt::Mult: t.mult = i - 3; break;
		case Opt::Pitch: t.pitch = float(i - 24); break;
		case Opt::Length: t.length = std::exp2((i - 8) / 4.f); break;
		case Opt::Offset: t.offset = (i - 32) / 32.f; break;
		case Opt::Rate: t.rate = (i - 24) / 12.f; break;
		default: break;
	}
	p.normalize();
}

std::string optLabel(const Pattern& p, Opt o, int i) {
	switch (o) {
		case Opt::Grid: return kGridNames[i];
		case Opt::Steps: return std::to_string(i + 1);
		case Opt::StartAt: return kStartNames[i];
		case Opt::StartFrom: return i ? "continue" : "restart";
		case Opt::LoopFrom: return std::to_string(i + 1);
		case Opt::LoopTo: return i >= p.steps - 1 ? "end" : std::to_string(i + 1);
		case Opt::Loops: return i ? std::to_string(i) + "×" : "forever";
		case Opt::StepChance:
		case Opt::EndChance: return pct(i / 20.0);
		case Opt::End:
		case Opt::Alt: return action(i);
		case Opt::Mult: return kMultNames[i];
		case Opt::Pitch: return i == 24 ? "0 st" : fmt("%+.0f st", i - 24);
		case Opt::Length: return fmt("×%.2f", std::exp2((i - 8) / 4.0));
		case Opt::Offset: return i == 32 ? "0%" : fmt("%+.1f%%", (i - 32) / 32.0 * 100);
		case Opt::Rate: return fmt("×%.2f", std::exp2((i - 24) / 12.0));
		default: return "";
	}
}

const char* clipRowName(ClipRow r) {
	static const char* names[kClipRows] = {"CHANCE", "RATE", "REPEAT"};
	return names[int(r)];
}
int clipRowCount(ClipRow r) { return r == ClipRow::Chance ? 21 : r == ClipRow::Rate ? kRatchetRates : kMaxRepeat; }
int clipRowIndex(const Clip& c, ClipRow r) {
	return r == ClipRow::Chance ? near(c.chance * 20) : r == ClipRow::Rate ? c.rate : c.repeat - 1;
}
void setClipRowIndex(Clip& c, ClipRow r, int i) {
	i = std::clamp(i, 0, clipRowCount(r) - 1);
	if (r == ClipRow::Chance) c.chance = i / 20.f;
	else if (r == ClipRow::Rate) c.rate = i;
	else c.repeat = i + 1;
}
std::string clipRowLabel(ClipRow r, int i) {
	return r == ClipRow::Chance ? pct(i / 20.0) : r == ClipRow::Rate ? "×" + std::to_string(ratchetHits(i)) : std::to_string(i + 1);
}

void clearClips(Pattern& p) { p.clips = {Clip{}}; }

void reverseClips(Pattern& p) {
	std::vector<Clip> out;
	for (size_t i = 0; i < p.clips.size(); i++) {
		Clip c = p.clips[i];
		c.step = p.steps - (p.gapAfter(i) + p.clips[i].step);
		out.push_back(c);
	}
	p.clips = out;
	p.normalize();
}

void rotateClips(Pattern& p, int by) {
	const int n = std::max(1, p.steps);
	by = ((by % n) + n) % n;
	if (!by) return;
	Clip wrap = p.clipAt(n - by);  // the clip sounding over what lands on step 1
	wrap.step = 0;
	for (auto& c : p.clips) c.step = (c.step + by) % n;
	p.clips.insert(p.clips.begin(), wrap);  // placed first, so a clip that lands on step 1 wins
	p.normalize();
}

void shuffleSlices(Pattern& p, uint32_t seed) {
	std::vector<int> slices;
	for (auto& c : p.clips) slices.push_back(c.slice);
	std::shuffle(slices.begin(), slices.end(), std::mt19937(seed));
	for (size_t i = 0; i < p.clips.size(); i++) p.clips[i].slice = slices[i];
}

}
