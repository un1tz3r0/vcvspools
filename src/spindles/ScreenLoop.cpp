#include "Screen.hpp"

// The header and the two rows of loop-wide settings (DESIGN §18.9).
namespace spindles::screen {

namespace {

std::string signedInt(long v) { return string::f("%+ld", v); }

// Steps through a list of choices; `index` reads the current one.
template <size_t N>
int cycle(int cur, int dir) { return clamp(cur + dir, 0, int(N) - 1); }

std::string multText(double m) {
	if (std::fabs(m - std::round(m)) < 1e-3) return string::f("×%d", int(std::round(m)));
	if (std::fabs(1 / m - std::round(1 / m)) < 1e-3) return string::f("×1/%d", int(std::round(1 / m)));
	return string::f("×%.2f", m);
}

struct Header : Element {
	math::Rect prev, next, load, play;

	explicit Header(math::Rect area) {
		r = area;
		const float x = r.pos.x, y = r.pos.y, h = r.size.y, right = r.getRight();
		prev = math::Rect(Vec(x, y), Vec(20, h));
		next = math::Rect(Vec(x + 23, y), Vec(20, h));
		load = math::Rect(Vec(x + 162, y), Vec(46, h));
		play = math::Rect(Vec(right - 74, y), Vec(74, h));
	}

	static void button(const Ctx& c, math::Rect b, const std::string& label, bool on) {
		const Palette& p = pal();
		c.rect(b.pos.x, b.pos.y, b.size.x, b.size.y, on ? p.on : p.tab, 3);
		c.text(b.pos.x + b.size.x / 2, b.pos.y + 14, label, on ? p.onInk : p.ink, 13, NVG_ALIGN_CENTER);
	}

	void draw(const Ctx& c) override {
		const Palette& p = pal();
		const float y = r.pos.y;
		button(c, prev, "", false);
		button(c, next, "", false);
		nvgBeginPath(c.vg);
		nvgMoveTo(c.vg, prev.pos.x + 13, y + 5);
		nvgLineTo(c.vg, prev.pos.x + 13, y + 14);
		nvgLineTo(c.vg, prev.pos.x + 6.5f, y + 9.5f);
		nvgClosePath(c.vg);
		nvgMoveTo(c.vg, next.pos.x + 7, y + 5);
		nvgLineTo(c.vg, next.pos.x + 7, y + 14);
		nvgLineTo(c.vg, next.pos.x + 13.5f, y + 9.5f);
		nvgClosePath(c.vg);
		nvgFillColor(c.vg, p.ink);
		nvgFill(c.vg);

		std::string name = "no loop", info;
		if (c.m && c.m->loaded) {
			name = system::getFilename(c.m->loaded->path);
			const auto& a = *c.m->loaded->loop;
			info = string::f("%d bar%s · %.1f kHz · %.2f s", c.m->fit.bars, c.m->fit.bars == 1 ? "" : "s", a.sampleRate / 1000, a.seconds());
		}
		if (c.module->loading) info = "loading…";
		else {
			std::lock_guard<std::mutex> lock(c.module->statusMutex);
			if (!c.module->error.empty()) info = c.module->error;
		}
		if (c.module->sidecarReadOnly) info += "  RO";
		if (name.size() > 18) name = name.substr(0, 17) + "…";
		c.text(r.pos.x + 52, y + 14.5f, name, p.ink, 13);
		button(c, load, "LOAD", c.module->browsing);
		nvgSave(c.vg);
		nvgScissor(c.vg, load.getRight() + 8, y, 236, r.size.y);
		c.text(load.getRight() + 10, y + 14, info, p.dim, 12);
		nvgRestore(c.vg);

		const bool on = c.module->running;
		c.rect(play.pos.x, play.pos.y, play.size.x, play.size.y, on ? p.on : p.tab, 3);
		c.text(play.pos.x + 44, y + 14, on ? "STOP" : "PLAY", on ? p.onInk : p.ink, 13, NVG_ALIGN_CENTER);
		nvgBeginPath(c.vg);
		const float ix = play.pos.x + 12, iy = y + 5;
		if (on) nvgRect(c.vg, ix, iy, 9, 9);
		else {
			nvgMoveTo(c.vg, ix, iy);
			nvgLineTo(c.vg, ix + 9, iy + 4.5f);
			nvgLineTo(c.vg, ix, iy + 9);
			nvgClosePath(c.vg);
		}
		nvgFillColor(c.vg, on ? p.onInk : p.ink);
		nvgFill(c.vg);
		float x = play.pos.x - 10;
		std::string pos = "-.-.-";
		if (c.loaded()) {
			const int bpb = c.m->loaded->beatsPerBar;
			const double len = double(c.m->fit.bars * bpb), b = std::fmod(std::max(0.0, c.module->beat.load()), len);
			pos = string::f("%d.%d.%d", int(b / bpb) + 1, int(std::fmod(b, bpb)) + 1, int(std::fmod(b, 1.0) * 4) + 1);
		}
		c.text(x, y + 14, pos, p.ink, 13, NVG_ALIGN_RIGHT);
		c.text(x - 50, y + 14, "POS", p.dim, 11, NVG_ALIGN_RIGHT);
		x -= 84;
		c.text(x, y + 14, string::f("%s %s", c.module->extClock ? "EXT" : "INT", multText(c.module->mult).c_str()), p.ink, 13, NVG_ALIGN_RIGHT);
		c.text(x - 66, y + 14, "CLOCK", p.dim, 11, NVG_ALIGN_RIGHT);
	}

	bool press(const Ctx& c, Vec pos, int button, int) override {
		if (button != GLFW_MOUSE_BUTTON_LEFT) return false;
		if (prev.contains(pos)) c.module->stepFile(-1);
		else if (next.contains(pos)) c.module->stepFile(+1);
		else if (load.contains(pos)) {
			c.module->browsing = !c.module->browsing;
			if (!c.module->browsing) c.module->stopPreview();
		}
		else if (play.contains(pos)) {
			if (!c.module->previewPath().empty()) c.module->stopPreview();  // PLAY ends a preview first
			else c.module->playRequest = true;
		}
		else return false;
		return true;
	}
};

// One cell of a row: column `col` of `cols` across the screen's inner width.
std::unique_ptr<Spin> cell(float y, int col, int cols, const char* label) {
	auto s = std::make_unique<Spin>();
	const float iw = 680, cw = iw / cols;
	s->r = math::Rect(Vec(8 + col * cw + 2, y), Vec(cw - 4, 30));
	s->label = label;
	return s;
}

const char* const kModes[] = {"FWD", "REV", "PING", "ONE"};
const char* const kQuants[] = {"NOW", "1/16", "1/4", "BAR"};
const int kGrids[] = {2, 4, 8};
const char* const kGridNames[] = {"1/8", "1/16", "1/32"};
const double kSnaps[] = {0, 1.0 / 32, 1.0 / 16, 1.0 / 8};
const char* const kSnapNames[] = {"OFF", "±1/128", "±1/64", "±1/32"};

int gridIndex(int perBeat) { return perBeat <= 2 ? 0 : perBeat <= 4 ? 1 : 2; }
int snapIndex(double s) {
	int best = 0;
	for (int i = 1; i < 4; i++)
		if (std::fabs(kSnaps[i] - s) < std::fabs(kSnaps[best] - s)) best = i;
	return best;
}

}

std::unique_ptr<Element> makeHeader(math::Rect r) { return std::make_unique<Header>(r); }

std::vector<std::unique_ptr<Element>> makeLoopRows(float y) {
	std::vector<std::unique_ptr<Element>> out;
	const LoopSettings def;
	auto add = [&](std::unique_ptr<Spin> s) { out.push_back(std::move(s)); };
	auto intType = [](std::function<void(LoopModel&, long)> set) {
		return [set](const Ctx& c, const std::string& t) {
			char* end = nullptr;
			const long v = std::strtol(t.c_str(), &end, 10);
			if (end != t.c_str()) c.edit([&](LoopModel& m) { set(m, v); });
		};
	};

	// row 1: crop, bars and tempo, loop mode, start quantize
	auto s = cell(y, 0, 8, "START OFS");
	s->value = [](const Ctx& c) { return signedInt(c.m->s.startOfs); };
	s->changed = [](const Ctx& c) { return c.m->s.startOfs != 0; };
	s->step = [](const Ctx& c, int d, bool fine) { c.edit([&](LoopModel& m) { m.s.startOfs = std::max(0L, m.s.startOfs + d * (fine ? 1 : 64)); }); };
	s->type = intType([](LoopModel& m, long v) { m.s.startOfs = std::max(0L, v); });
	s->reset = [](const Ctx& c) { c.edit([](LoopModel& m) { m.s.startOfs = 0; }); };
	add(std::move(s));

	s = cell(y, 1, 8, "END OFS");
	s->value = [](const Ctx& c) { return signedInt(c.m->s.endOfs); };
	s->changed = [](const Ctx& c) { return c.m->s.endOfs != 0; };
	s->step = [](const Ctx& c, int d, bool fine) { c.edit([&](LoopModel& m) { m.s.endOfs = std::min(0L, m.s.endOfs + d * (fine ? 1 : 64)); }); };
	s->type = intType([](LoopModel& m, long v) { m.s.endOfs = std::min(0L, v); });
	s->reset = [](const Ctx& c) { c.edit([](LoopModel& m) { m.s.endOfs = 0; }); };
	add(std::move(s));

	s = cell(y, 2, 8, "BARS");
	s->value = [](const Ctx& c) { return std::to_string(c.m->fit.bars); };
	s->changed = [](const Ctx& c) { return c.m->s.bars > 0; };
	s->step = [](const Ctx& c, int d, bool) { c.edit([&](LoopModel& m) { m.s.bars = clamp(m.fit.bars + d, 1, 64); }); };
	s->type = intType([](LoopModel& m, long v) { m.s.bars = clamp(int(v), 0, 64); });
	s->reset = [](const Ctx& c) { c.edit([](LoopModel& m) { m.s.bars = 0; }); };
	add(std::move(s));

	s = cell(y, 3, 8, "BPM");
	s->value = [](const Ctx& c) { return string::f("%.1f", c.m->fit.bpm); };
	s->warn = [](const Ctx& c) { return !c.m->fit.inRange; };
	add(std::move(s));

	for (int which = 0; which < 2; which++) {
		s = cell(y, 4 + which, 8, which ? "BPM MAX" : "BPM MIN");
		auto field = [which](LoopSettings& st) -> float& { return which ? st.bpmMax : st.bpmMin; };
		const float d0 = which ? def.bpmMax : def.bpmMin;
		s->value = [which](const Ctx& c) { return string::f("%g", which ? c.m->s.bpmMax : c.m->s.bpmMin); };
		s->changed = [which, d0](const Ctx& c) { return (which ? c.m->s.bpmMax : c.m->s.bpmMin) != d0; };
		s->step = [field](const Ctx& c, int d, bool fine) {
			c.edit([&](LoopModel& m) { field(m.s) = clamp(std::round((field(m.s) + d * (fine ? 0.1f : 1.f)) * 10) / 10, 20.f, 400.f); });
		};
		s->type = [field](const Ctx& c, const std::string& t) {
			const float v = std::atof(t.c_str());
			if (v > 0) c.edit([&](LoopModel& m) { field(m.s) = clamp(v, 20.f, 400.f); });
		};
		s->reset = [field, d0](const Ctx& c) { c.edit([&](LoopModel& m) { field(m.s) = d0; }); };
		add(std::move(s));
	}

	s = cell(y, 6, 8, "LOOP MODE");
	s->value = [](const Ctx& c) { return std::string(kModes[int(c.m->s.mode)]); };
	s->changed = [](const Ctx& c) { return c.m->s.mode != LoopMode::Fwd; };
	s->step = [](const Ctx& c, int d, bool) { c.edit([&](LoopModel& m) { m.s.mode = LoopMode(cycle<4>(int(m.s.mode), d)); }); };
	s->reset = [](const Ctx& c) { c.edit([](LoopModel& m) { m.s.mode = LoopMode::Fwd; }); };
	add(std::move(s));

	s = cell(y, 7, 8, "START QUANT");
	s->value = [](const Ctx& c) { return std::string(kQuants[int(c.m->s.quant)]); };
	s->changed = [](const Ctx& c) { return c.m->s.quant != StartQuant::Now; };
	s->step = [](const Ctx& c, int d, bool) { c.edit([&](LoopModel& m) { m.s.quant = StartQuant(cycle<4>(int(m.s.quant), d)); }); };
	s->reset = [](const Ctx& c) { c.edit([](LoopModel& m) { m.s.quant = StartQuant::Now; }); };
	add(std::move(s));

	// row 2: slicing, window, start
	y += 31;
	s = cell(y, 0, 8, "GRID");
	s->value = [](const Ctx& c) { return std::string(c.m->fromFile ? "FILE" : kGridNames[gridIndex(c.m->s.grid.perBeat)]); };
	s->changed = [](const Ctx& c) { return c.m->fromFile || c.m->s.grid.perBeat != 4; };
	s->step = [](const Ctx& c, int d, bool) {
		c.edit([&](LoopModel& m) {
			m.s.grid.perBeat = kGrids[cycle<3>(gridIndex(m.s.grid.perBeat), m.fromFile ? 0 : d)];
			m.s.fileSlices = false;
		});
	};
	s->reset = [](const Ctx& c) { c.edit([](LoopModel& m) { m.s.grid.perBeat = 4; m.s.fileSlices = false; }); };
	add(std::move(s));

	s = cell(y, 1, 8, "SNAP");
	s->value = [](const Ctx& c) { return std::string(c.m->fromFile ? "FILE" : kSnapNames[snapIndex(c.m->s.grid.snapBeats)]); };
	s->changed = [](const Ctx& c) { return c.m->fromFile || snapIndex(c.m->s.grid.snapBeats) != 2; };
	s->step = [](const Ctx& c, int d, bool) {
		c.edit([&](LoopModel& m) {
			m.s.grid.snapBeats = kSnaps[cycle<4>(snapIndex(m.s.grid.snapBeats), m.fromFile ? 0 : d)];
			m.s.fileSlices = false;
		});
	};
	s->reset = [](const Ctx& c) { c.edit([](LoopModel& m) { m.s.grid.snapBeats = 1.0 / 16; m.s.fileSlices = false; }); };
	add(std::move(s));

	s = cell(y, 2, 8, "STRENGTH");
	s->value = [](const Ctx& c) { return c.m->fromFile ? std::string("FILE") : string::f("%d%%", int(std::round(c.m->s.grid.strength * 100))); };
	s->changed = [def](const Ctx& c) { return c.m->fromFile || c.m->s.grid.strength != def.grid.strength; };
	s->step = [](const Ctx& c, int d, bool fine) {
		c.edit([&](LoopModel& m) {
			if (!m.fromFile) m.s.grid.strength = clamp(std::round(m.s.grid.strength * 100 + d * (fine ? 1 : 5)) / 100.f, 0.f, 1.f);
			m.s.fileSlices = false;
		});
	};
	s->type = intType([](LoopModel& m, long v) { m.s.grid.strength = clamp(v / 100.f, 0.f, 1.f); m.s.fileSlices = false; });
	s->reset = [def](const Ctx& c) { c.edit([&](LoopModel& m) { m.s.grid.strength = def.grid.strength; m.s.fileSlices = false; }); };
	add(std::move(s));

	s = cell(y, 3, 8, "SLICES");
	s->value = [](const Ctx& c) { return std::to_string(c.m->st.count()); };
	add(std::move(s));

	s = cell(y, 4, 8, "FIRST");
	s->value = [](const Ctx& c) { return std::to_string(window(c.m->s, c.m->st.count()).first + 1); };
	s->changed = [](const Ctx& c) { return c.m->s.first != 0; };
	s->step = [](const Ctx& c, int d, bool) {
		c.edit([&](LoopModel& m) {
			const Window w = window(m.s, m.st.count());
			m.s.first = clamp(w.first + d, 0, w.last);
		});
	};
	s->type = intType([](LoopModel& m, long v) { m.s.first = clamp(int(v) - 1, 0, window(m.s, m.st.count()).last); });
	s->reset = [](const Ctx& c) { c.edit([](LoopModel& m) { m.s.first = 0; }); };
	add(std::move(s));

	s = cell(y, 5, 8, "LAST");
	s->value = [](const Ctx& c) { return std::to_string(window(c.m->s, c.m->st.count()).last + 1); };
	s->changed = [](const Ctx& c) { return c.m->s.last >= 0 && c.m->s.last < c.m->st.count() - 1; };
	s->step = [](const Ctx& c, int d, bool) {
		c.edit([&](LoopModel& m) {
			const Window w = window(m.s, m.st.count());
			m.s.last = clamp(w.last + d, w.first, std::max(0, m.st.count() - 1));
			if (m.s.last == m.st.count() - 1) m.s.last = -1;
		});
	};
	s->type = intType([](LoopModel& m, long v) { m.s.last = clamp(int(v) - 1, window(m.s, m.st.count()).first, std::max(0, m.st.count() - 1)); });
	s->reset = [](const Ctx& c) { c.edit([](LoopModel& m) { m.s.last = -1; }); };
	add(std::move(s));

	s = cell(y, 6, 8, "SLICE OFS");
	s->value = [](const Ctx& c) { return std::to_string(c.m->s.sliceOfs); };
	s->cv = [](const Ctx& c) { const int v = c.module->startCvSlots; return v ? signedInt(v) : std::string(); };
	s->changed = [](const Ctx& c) { return c.m->s.sliceOfs != 0; };
	s->step = [](const Ctx& c, int d, bool) { c.edit([&](LoopModel& m) { m.s.sliceOfs = clamp(m.s.sliceOfs + d, -256, 256); }); };
	s->type = intType([](LoopModel& m, long v) { m.s.sliceOfs = clamp(int(v), -256, 256); });
	s->reset = [](const Ctx& c) { c.edit([](LoopModel& m) { m.s.sliceOfs = 0; }); };
	add(std::move(s));

	s = cell(y, 7, 8, "LENGTH");
	s->value = [](const Ctx& c) { return std::to_string(c.module->lengthSlots - c.module->lengthCvSlots); };
	s->cv = [](const Ctx& c) { const int v = c.module->lengthCvSlots; return v ? signedInt(v) : std::string(); };
	add(std::move(s));
	return out;
}

}
