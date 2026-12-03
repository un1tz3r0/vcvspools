#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include "loop.hpp"

namespace spools {

// The display's per-slice parameter tabs (DESIGN §15.2): what each shows and how a drag changes it.
enum class SliceTab : int { Pitch, Loop, Level, Decay, CvA, CvB };
constexpr int kSliceTabs = 6;

struct TabSpec {
	const char* name;
	float min, max, def, perPx;  // perPx: change per pixel of vertical drag
};

inline const TabSpec& tabSpec(SliceTab t) {
	static const TabSpec specs[kSliceTabs] = {
		{"PITCH", -24, 24, 0, 0.1f},
		{"LOOP", 0, 4, 0, 0.002f},  // loop length in seconds; 0 = automatic
		{"LEVEL", -36, 12, 0, 0.25f},
		{"DECAY", 0, 1, 1, 0.01f},  // 1 = the slice rings out in full
		{"CV A", -10, 10, 0, 0.05f},
		{"CV B", -10, 10, 0, 0.05f},
	};
	return specs[std::clamp(int(t), 0, kSliceTabs - 1)];
}

inline float tabValue(const SliceParams& p, SliceTab t) {
	switch (t) {
		case SliceTab::Pitch: return p.pitch;
		case SliceTab::Loop: return p.hasLoopPoints() ? p.loopEnd - p.loopStart : 0.f;
		case SliceTab::Level: return p.gain;
		case SliceTab::Decay: return 1.f + p.decay;
		case SliceTab::CvA: return p.cvA;
		case SliceTab::CvB: return p.cvB;
	}
	return 0;
}

// Clamped; pitch snaps to semitones. A loop length keeps the loop start; 0 returns to automatic loop points.
inline void setTabValue(SliceParams& p, SliceTab t, float v) {
	const TabSpec& s = tabSpec(t);
	v = std::clamp(v, s.min, s.max);
	switch (t) {
		case SliceTab::Pitch: p.pitch = std::round(v); break;
		case SliceTab::Loop:
			if (v < 0.002f) p.loopStart = p.loopEnd = 0;
			else p.loopEnd = p.loopStart + v;
			break;
		case SliceTab::Level: p.gain = v; break;
		case SliceTab::Decay: p.decay = v - 1.f; break;
		case SliceTab::CvA: p.cvA = v; break;
		case SliceTab::CvB: p.cvB = v; break;
	}
}

inline std::string tabLabel(const SliceParams& p, SliceTab t) {
	const float v = tabValue(p, t);
	char b[24];
	switch (t) {
		case SliceTab::Pitch: std::snprintf(b, sizeof b, v ? "%+.0f" : "0", double(v)); break;
		case SliceTab::Loop: if (v <= 0) return "AUTO"; std::snprintf(b, sizeof b, "%.0f", double(v * 1000)); break;
		case SliceTab::Level: std::snprintf(b, sizeof b, v ? "%+.1f" : "0", double(v)); break;
		case SliceTab::Decay: std::snprintf(b, sizeof b, "%.0f%%", double(v * 100)); break;
		default: std::snprintf(b, sizeof b, v ? "%+.1f" : "0", double(v)); break;
	}
	return b;
}

}
