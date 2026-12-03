#pragma once
#include "plugin.hpp"

// Panel layout in px (48 HP = 720 x 380), shared by the panel drawing and the controls (DESIGN §16.1).
namespace layout {

constexpr float kWidth = 720, kHeight = 380;

// The display spans the top; it draws its own dark background.
constexpr float kDisplayL = 12, kDisplayT = 32, kDisplayR = kWidth - 12, kDisplayB = 238;
inline math::Rect screen() { return math::Rect(Vec(kDisplayL, kDisplayT), Vec(kDisplayR - kDisplayL, kDisplayB - kDisplayT)); }

// Eight knob-over-jack columns, then INDEX over GATE, then the output box.
constexpr int kColumns = 8;
constexpr float kColumnW = 54, kKnobRadius = 15, kJackRadius = 11;
constexpr float kKnobLabelY = 256, kKnobY = 278, kJackLabelY = 320, kJackY = 342;
inline float columnX(int i) { return 14 + kColumnW * (float(i) + 0.5f); }
constexpr float kIndexX = 14 + kColumnW * (kColumns + 0.5f) + 4;

constexpr float kOutBoxL = kIndexX + 30, kOutBoxR = kWidth - 12, kOutBoxT = 244, kOutBoxB = 370;
inline float outX(int col) { return kOutBoxL + (kOutBoxR - kOutBoxL) / 4 * (float(col) + 0.5f); }

}
