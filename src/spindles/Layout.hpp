#pragma once
#include "../plugin.hpp"

// Spindles panel layout in px (48 HP = 720 x 380), shared by the panel drawing and the controls (DESIGN §18.8).
namespace spindles::layout {

constexpr float kWidth = 720, kHeight = 380;
constexpr float kScreenL = 12, kScreenT = 30, kScreenR = kWidth - 12, kScreenB = 274;
inline math::Rect screen() { return math::Rect(Vec(kScreenL, kScreenT), Vec(kScreenR - kScreenL, kScreenB - kScreenT)); }

constexpr float kLabel1Y = kScreenB + 15, kKnobY = kScreenB + 34, kLabel2Y = kScreenB + 63, kJackY = kScreenB + 81;
constexpr float kBigKnobR = 14, kSmallKnobR = 10, kJackR = 11;

constexpr float kSliceX[4] = {38, 89, 140, 191};  // VOLUME PITCH FILTER RES over V/OCT GATE CLOCK RESET
constexpr float kPlayX = 244;                     // PLAY over RUN
constexpr float kCvX[4] = {296, 346, 404, 470};   // P.MOD START MULT LENGTH (label centres)
constexpr float kMultKnobX = 394, kMultSwitchX = 416;
inline float cvKnobX(int i) { return i == 2 ? kMultKnobX : kCvX[i]; }

constexpr float kOutBoxL = 506, kOutBoxR = kWidth - 12, kOutBoxT = kScreenB + 4, kOutBoxB = kHeight - 8;
inline float outX(int col) { return kOutBoxL + (kOutBoxR - kOutBoxL) / 4 * (float(col) + 0.5f); }
inline float sourceSwitchX() { return outX(3) - 20; }

}
