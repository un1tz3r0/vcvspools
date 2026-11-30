#pragma once
#include "plugin.hpp"

// Panel layout in px (32 HP = 480 x 380), shared by the panel drawing, the controls and the LCD (DESIGN §14).
namespace layout {

constexpr float kWidth = 480, kHeight = 380;

// The LCD: a dark bezel, and the screen inside it where the display widget sits.
constexpr float kLcdL = 96, kLcdT = 38, kLcdR = 468, kLcdB = 198, kBezel = 4;
inline math::Rect screen() { return math::Rect(Vec(kLcdL + kBezel, kLcdT + kBezel), Vec(kLcdR - kLcdL - 2 * kBezel, kLcdB - kLcdT - 2 * kBezel)); }

// Selector column on the left; each value shows in the LCD's left gutter at the end of its leader line.
constexpr int kSelectors = 5;
constexpr float kSelX = 26, kSelRadius = 11, kSelLabelX = 90, kGutter = 62;
inline float selY(int i) { return 78 + 26 * float(i); }

// Knob row under the LCD; each knob's value shows on the LCD's bottom row above it.
constexpr int kKnobs = 7;
constexpr float kKnobRadius = 16, kLeadEndY = 212, kKnobLabelY = 224, kKnobY = 246, kCvY = 284;
inline float knobX(int i) { return 162 + 47 * float(i); }

// Bottom row: transport inputs on the left, outputs in a dark box.
constexpr float kBottomLabelY = 318, kBottomY = 338;
constexpr float kOutBoxL = 172, kOutBoxR = 468, kOutBoxT = 304, kOutBoxB = 356;

// Knob caps and the matching LCD value colours.
struct Accent { NVGcolor cap, text; };
inline const Accent& accent(int knob) {
	static const Accent sand{nvgRGB(0xf1, 0xcf, 0x94), nvgRGB(0xf5, 0xd7, 0x9c)}, sage{nvgRGB(0xb9, 0xdb, 0xa4), nvgRGB(0xc3, 0xe6, 0xae)},
		teal{nvgRGB(0x9f, 0xdc, 0xd2), nvgRGB(0xa6, 0xe6, 0xdb)}, salmon{nvgRGB(0xf2, 0xa5, 0x9a), nvgRGB(0xf6, 0xab, 0x9f)},
		lav{nvgRGB(0xb4, 0xb8, 0xf0), nvgRGB(0xbc, 0xc0, 0xff)};
	static const Accent* byKnob[kKnobs] = {&sand, &sand, &sage, &teal, &salmon, &salmon, &lav};
	return *byKnob[clamp(knob, 0, kKnobs - 1)];
}

}
