#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace spools {

struct Rgb { float r, g, b; };  // sRGB, 0..1

// OKLCH (lightness 0..1, chroma, hue in turns) to gamma-encoded sRGB, clipped to gamut (Björn Ottosson, 2020).
inline Rgb oklch(float L, float C, float hTurns) {
	const float h = hTurns * 6.2831853f, a = C * std::cos(h), b = C * std::sin(h);
	float l = L + 0.3963377774f * a + 0.2158037573f * b;
	float m = L - 0.1055613458f * a - 0.0638541728f * b;
	float s = L - 0.0894841775f * a - 1.2914855480f * b;
	l = l * l * l; m = m * m * m; s = s * s * s;
	auto enc = [](float x) {
		x = std::clamp(x, 0.f, 1.f);
		return x <= 0.0031308f ? 12.92f * x : 1.055f * std::pow(x, 1 / 2.4f) - 0.055f;
	};
	return {enc(4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s),
		enc(-1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s),
		enc(-0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s)};
}

// Slice i of n: hues spread evenly around the circle, alternating halves so neighbours differ strongly.
inline float sliceHue(size_t i, size_t n) {
	n = std::max<size_t>(n, 1);
	size_t k = (i % 2) ? (n + 1) / 2 + i / 2 : i / 2;
	return float(k) / float(n);
}

// HSL (hue in degrees, saturation and lightness in percent) to sRGB.
inline Rgb hsl(float hDeg, float sPct, float lPct) {
	const float s = sPct / 100, l = lPct / 100, a = s * std::min(l, 1 - l);
	auto f = [&](float n) {
		const float k = std::fmod(n + hDeg / 30 + 1200, 12.f);
		return l - a * std::max(-1.f, std::min({k - 3, 9 - k, 1.f}));
	};
	return {f(0), f(8), f(4)};
}

// WCAG relative luminance and contrast ratio.
inline float luminance(Rgb c) {
	auto lin = [](float x) { return x <= 0.04045f ? x / 12.92f : std::pow((x + 0.055f) / 1.055f, 2.4f); };
	return 0.2126f * lin(c.r) + 0.7152f * lin(c.g) + 0.0722f * lin(c.b);
}
inline float contrast(Rgb a, Rgb b) {
	const float x = luminance(a), y = luminance(b);
	return (std::max(x, y) + 0.05f) / (std::min(x, y) + 0.05f);
}

// The twelve hues of the colour wheel the display can take its accent from (DESIGN §15.2); red is the default.
constexpr int kAccents = 12;
inline const char* accentName(int i) {
	static const char* names[kAccents] = {"Red", "Red-orange", "Orange", "Yellow-orange", "Yellow", "Yellow-green",
		"Green", "Blue-green", "Blue", "Blue-violet", "Violet", "Red-violet"};
	return names[std::clamp(i, 0, kAccents - 1)];
}
inline float accentHue(int i) {
	static const float deg[kAccents] = {355, 15, 30, 42, 55, 85, 130, 175, 215, 255, 280, 320};
	return deg[std::clamp(i, 0, kAccents - 1)];
}

// The display's colours, all from one accent hue. The display is dark on both panel themes.
struct DisplayTheme {
	Rgb bg, lane, grid, edge, ink, dim, faint, tab, on, onInk, alt, accent;
};
inline DisplayTheme displayTheme(float h) {
	DisplayTheme t{hsl(h, 38, 9), hsl(h, 34, 13), hsl(h, 24, 24), hsl(h, 30, 46), hsl(h, 40, 95), hsl(h, 22, 72),
		hsl(h, 16, 46), hsl(h, 28, 19), hsl(h, 72, 44), {1, 1, 1}, {}, hsl(h, 80, 66)};
	if (contrast(t.onInk, t.on) < contrast(t.bg, t.on)) t.onInk = t.bg;  // yellows and greens take dark text
	float l = 62;  // lift the second accent until it reads on the background (blue-violets are dark)
	do t.alt = hsl(h + 30, 85, l); while (contrast(t.alt, t.bg) < 4.5f && (l += 2) < 90);
	return t;
}

// A waveform column's colour from its band energies: red for low, green for mid, blue for high, mixed by
// amplitude. Mid and high are weighted up, as they carry far less energy in typical material.
inline Rgb spectralColour(float low, float mid, float high) {
	const float l = std::sqrt(low), m = 1.6f * std::sqrt(mid), h = 3.f * std::sqrt(high), top = std::max({l, m, h, 1e-12f});
	auto lift = [&](float x) { return 0.22f + 0.78f * x / top; };  // never darker than a dim grey on the display
	return {lift(l), lift(m), lift(h)};
}

// The per-slice palette: four hues around the accent, alternating so neighbours differ.
inline Rgb slicePalette(float accentDeg, size_t slice) {
	static const float offset[4] = {0, 40, -40, 180};
	return hsl(accentDeg + offset[slice % 4], 75, 66);
}

}
