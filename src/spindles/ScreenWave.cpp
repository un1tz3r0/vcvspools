#include "Screen.hpp"
#include "core/color.hpp"

// The waveform with its slices, window, start flag, playhead and current slice, and the beat ruler (DESIGN §18.9).
namespace spindles::screen {

namespace {

constexpr float kRuler = 14;

struct Wave : Element {
	enum class Grab { None, Start, End } grab = Grab::None;
	float grabX = 0;
	int grabValue = 0;

	explicit Wave(math::Rect area) { r = area; }

	float top() const { return r.pos.y; }
	float height() const { return r.size.y - kRuler - 2; }
	double framesPerPx(const Ctx& c) const { return double(c.m->st.bounds.back()) / r.size.x; }
	float fx(const Ctx& c, double frame) const { return r.pos.x + float(frame / framesPerPx(c)); }
	int sliceAt(const Ctx& c, float x) const {
		const double f = (x - r.pos.x) * framesPerPx(c);
		const auto& b = c.m->st.bounds;
		auto it = std::upper_bound(b.begin(), b.end(), size_t(std::max(0.0, f)));
		return clamp(int(it - b.begin()) - 1, 0, c.m->st.count() - 1);
	}

	void hatch(const Ctx& c, float x0, float x1, float y0, float y1, NVGcolor col) const {
		nvgSave(c.vg);
		nvgIntersectScissor(c.vg, x0, y0, x1 - x0, y1 - y0);
		nvgBeginPath(c.vg);
		for (float x = x0 - (y1 - y0); x < x1; x += 5) {
			nvgMoveTo(c.vg, x, y1);
			nvgLineTo(c.vg, x + (y1 - y0), y0);
		}
		nvgStrokeColor(c.vg, col);
		nvgStrokeWidth(c.vg, 1.4f);
		nvgStroke(c.vg);
		nvgRestore(c.vg);
	}

	void draw(const Ctx& c) override {
		const Palette& p = pal();
		const float x0 = r.pos.x, y0 = top(), h = height(), w = r.size.x;
		c.rect(x0, y0, w, h, p.lane, 3);
		if (!c.loaded()) {
			c.text(x0 + w / 2, y0 + h / 2 + 5, c.module->loading ? "loading…" : "LOAD a loop to start", p.dim, 13, NVG_ALIGN_CENTER);
			return;
		}
		const LoopModel& m = *c.m;
		const spools::Audio& a = *m.loaded->loop;
		const spools::WaveformMips& mips = *m.loaded->mips;
		const LoopState& st = m.st;
		const Window win = window(m.s, st.count());
		const int n = st.count();
		auto inWindow = [&](int slice) { const int slot = st.slotOf[size_t(slice)]; return slot >= win.first && slot <= win.last; };

		// waveform, spectrally coloured, under the slice numbers
		const float wy = y0 + 15, wh = h - 16, mid = wy + wh / 2, amp = wh / 2 - 1;
		int slice = 0;
		for (float x = 0; x < w; x += 1) {
			const size_t f0 = size_t(double(x) * framesPerPx(c)), f1 = std::max(f0 + 1, size_t(double(x + 1) * framesPerPx(c)));
			while (slice + 1 < n && st.bounds[size_t(slice) + 1] <= f0) slice++;
			float lo = 0, hi = 0;
			for (int ch = 0; ch < a.channels; ch++) {
				auto pk = mips.peak(ch, f0, std::min(f1, a.frames), a);
				lo = std::min(lo, pk.lo);
				hi = std::max(hi, pk.hi);
			}
			const auto e = mips.energy(f0, std::min(f1, a.frames));
			const spools::Rgb rgb = spools::spectralColour(e.low, e.mid, e.high);
			c.rect(x0 + x, mid - clamp(hi, -1.f, 1.f) * amp, 1.05f, std::max(1.f, (clamp(hi, -1.f, 1.f) - clamp(lo, -1.f, 1.f)) * amp),
				nvgRGBAf(rgb.r, rgb.g, rgb.b, inWindow(slice) ? 1.f : 0.35f));
		}

		// slices: outside the window hatched, boundaries, slot numbers, edited dots
		const double fpb = m.framesPerBeat();
		for (int i = 0; i < n; i++) {
			const float a0 = fx(c, double(st.bounds[size_t(i)])), a1 = fx(c, double(st.bounds[size_t(i) + 1]));
			if (!inWindow(i)) hatch(c, a0, a1, y0, y0 + h, nvgTransRGBAf(p.ink, 0.16f));
			if (i) {
				const double beats = st.bounds[size_t(i)] / fpb;
				const bool onBeat = std::fabs(beats - std::round(beats)) < 0.02;
				c.rect(a0 - (onBeat ? 0.7f : 0.4f), y0, onBeat ? 1.4f : 0.8f, h, p.edge);
			}
			const int slot = st.slotOf[size_t(i)];
			const float sw = a1 - a0;
			if (sw >= 14 || (sw >= 7 && i % 2 == 0) || i % 4 == 0)
				c.text((a0 + a1) / 2, y0 + 12, std::to_string(slot + 1), slot != i ? p.alt : inWindow(i) ? p.ink : p.faint, 11, NVG_ALIGN_CENTER);
			if (st.values[size_t(i)].edited()) {
				nvgBeginPath(c.vg);
				nvgCircle(c.vg, (a0 + a1) / 2, y0 + 17, 1.8f);
				nvgFillColor(c.vg, p.alt);
				nvgFill(c.vg);
			}
		}

		// the start slot's flag
		const int startSlice = st.sliceAt[size_t(startSlot(m.s, n, c.module->startCvSlots))];
		const float fxs = fx(c, double(st.bounds[size_t(startSlice)]));
		c.rect(fxs - 1.25f, y0, 2.5f, h, p.on);
		nvgBeginPath(c.vg);
		nvgMoveTo(c.vg, fxs, y0 + h - 13);
		nvgLineTo(c.vg, fxs + 13, y0 + h - 13);
		nvgLineTo(c.vg, fxs + 9, y0 + h - 6.5f);
		nvgLineTo(c.vg, fxs + 13, y0 + h);
		nvgLineTo(c.vg, fxs, y0 + h);
		nvgClosePath(c.vg);
		nvgFillColor(c.vg, p.on);
		nvgFill(c.vg);

		// the current slice: outline, trim handles, ring-out tail
		{
			const int s = c.slice;
			const float a0 = fx(c, double(st.bounds[size_t(s)])), a1 = fx(c, double(st.bounds[size_t(s) + 1]));
			c.outline(a0 + 0.75f, y0 + 0.75f, a1 - a0 - 1.5f, h - 1.5f, p.ink, 2, 1);
			const Span sp = st.sliceSpan(s);
			for (int k = 0; k < 2; k++) {
				const float x = fx(c, double(k ? sp.end : sp.start)), d = k ? -1.f : 1.f;
				nvgBeginPath(c.vg);
				nvgMoveTo(c.vg, x, y0 + 20);
				nvgLineTo(c.vg, x, y0 + h - 3);
				nvgLineTo(c.vg, x + d * 5, y0 + h - 7);
				nvgLineTo(c.vg, x, y0 + h - 11);
				nvgStrokeColor(c.vg, p.alt);
				nvgStrokeWidth(c.vg, 1.4f);
				nvgStroke(c.vg);
				nvgFillColor(c.vg, p.alt);
				nvgFill(c.vg);
			}
			const float dur = st.values[size_t(s)].duration;
			if (dur > 1) {
				const double end = std::min(double(st.bounds.back()), sp.start + double(sp.frames()) * dur);
				const float t0 = fx(c, double(sp.end)), t1 = fx(c, end);
				hatch(c, t0, t1, y0 + h - 12, y0 + h - 2, p.alt);
				c.outline(t0, y0 + h - 12, t1 - t0, 10, p.alt, 1, 0, true);
			}
		}

		const double play = c.module->playFrame;
		if (play >= 0) {
			const float x = fx(c, play);
			c.rect(x - 2, y0, 4, h, nvgRGBAf(1, 1, 1, 0.25f));
			c.rect(x - 0.75f, y0, 1.5f, h, nvgRGB(0xff, 0xff, 0xff));
		}

		// ruler: a tick per grid step, labels on beats (or bars when beats are too close)
		const float ry = y0 + h + 2;
		const int bpb = m.loaded->beatsPerBar, perBeat = std::max(1, m.s.grid.perBeat), beats = m.fit.bars * bpb;
		const float beatPx = float(fpb / framesPerPx(c));
		for (int k = 0; k <= beats * perBeat; k++) {
			const float x = x0 + k * beatPx / perBeat;
			const bool beat = k % perBeat == 0;
			c.rect(x - 0.5f, ry, 1, beat ? 7.f : 3.f, beat ? p.edge : p.faint);
			const int b = k / perBeat;
			if (beat && b < beats && (beatPx >= 30 || b % bpb == 0))
				c.text(x + 3, ry + 12, string::f("%d.%d", b / bpb + 1, b % bpb + 1), b % bpb ? p.dim : p.ink, 11);
		}
	}

	bool press(const Ctx& c, Vec pos, int button, int) override {
		if (button != GLFW_MOUSE_BUTTON_LEFT || !c.loaded() || pos.y > top() + height()) return false;
		grab = Grab::None;
		const Span sp = c.m->st.sliceSpan(c.slice);
		const SliceValues& v = c.m->st.values[size_t(c.slice)];
		if (pos.y > top() + 18) {
			if (std::fabs(pos.x - fx(c, double(sp.start))) <= 5) { grab = Grab::Start; grabValue = v.startOfs; }
			else if (std::fabs(pos.x - fx(c, double(sp.end))) <= 5) { grab = Grab::End; grabValue = v.endOfs; }
		}
		grabX = pos.x;
		if (grab == Grab::None) {
			c.module->follow = false;
			c.module->setCurrentSlice(sliceAt(c, pos.x));
		}
		return true;
	}

	void drag(const Ctx& c, Vec pos, Vec, int mods) override {
		if (grab == Grab::None || !c.loaded()) return;
		const double scale = (mods & RACK_MOD_MASK) == GLFW_MOD_SHIFT ? 0.1 : 1.0;
		const int frames = grabValue + int(std::lround((pos.x - grabX) * framesPerPx(c) * scale));
		const int slice = c.slice;
		const bool start = grab == Grab::Start;
		c.edit([&](LoopModel& m) {
			if (slice >= m.st.count()) return;
			(start ? m.st.values[size_t(slice)].startOfs : m.st.values[size_t(slice)].endOfs) = frames;
		});
	}

	void release(const Ctx&) override { grab = Grab::None; }
};

}

std::unique_ptr<Element> makeWave(math::Rect r) { return std::make_unique<Wave>(r); }

}
