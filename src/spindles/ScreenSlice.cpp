#include "Screen.hpp"
#include "core/spindles/voice.hpp"

// The current slice's two rows and the envelope and filter previews (DESIGN §18.9).
namespace spindles::screen {

namespace {

const float kDurations[] = {0, .05f, .1f, .15f, .2f, .25f, .3f, .35f, .4f, .45f, .5f, .55f, .6f, .65f, .7f, .75f, .8f, .85f, .9f, .95f, 1, 2, 3, 4};
const float kAttacks[] = {0, .001f, .002f, .005f, .01f, .02f, .05f, .1f, .2f, .5f};
const float kDecays[] = {0, .001f, .002f, .005f, .01f, .02f, .05f, .1f, .18f, .25f, .5f, 1, 2};  // 0 = ∞

template <size_t N>
int nearest(const float (&list)[N], float v) {
	int best = 0;
	for (int i = 1; i < int(N); i++)
		if (std::fabs(list[i] - v) < std::fabs(list[best] - v)) best = i;
	return best;
}
template <size_t N>
float stepList(const float (&list)[N], float v, int dir) { return list[clamp(nearest(list, v) + dir, 0, int(N) - 1)]; }

std::string ms(float s) { return s >= 1 ? string::f("%g s", s) : string::f("%g ms", std::round(s * 1000)); }
std::string durationText(float d) { return d > 1 ? string::f("%g×", d) : string::f("%d%%", int(std::round(d * 100))); }

std::string filterText(float f) {
	const FilterSetting fs = bimodalFilter(f);
	if (fs.type == spools::FilterType::Off) return "OFF";
	const char* kind = fs.type == spools::FilterType::LP12 ? "LP" : "HP";
	return fs.hz >= 1000 ? string::f("%s %.1fk", kind, fs.hz / 1000) : string::f("%s %d", kind, int(fs.hz));
}

std::unique_ptr<Spin> cell(float y, int col, const char* label) {
	auto s = std::make_unique<Spin>();
	const float cw = 680.f / 8;
	s->r = math::Rect(Vec(8 + col * cw + 2, y), Vec(cw - 4, 30));
	s->label = label;
	return s;
}

// A per-slice value: read and write one field of the current slice.
using Field = std::function<float&(SliceValues&)>;
std::unique_ptr<Spin> sliceCell(float y, int col, const char* label, Field field, std::function<std::string(float)> text,
	std::function<float(float, int, bool)> next) {
	auto s = cell(y, col, label);
	s->value = [field, text](const Ctx& c) { SliceValues v = c.m->st.values[size_t(c.slice)]; return text(field(v)); };
	s->changed = [field](const Ctx& c) { SliceValues v = c.m->st.values[size_t(c.slice)], d; return field(v) != field(d); };
	s->step = [field, next](const Ctx& c, int dir, bool fine) {
		const int slice = c.slice;
		c.edit([&](LoopModel& m) {
			if (slice < m.st.count()) field(m.st.values[size_t(slice)]) = next(field(m.st.values[size_t(slice)]), dir, fine);
		});
	};
	s->reset = [field](const Ctx& c) {
		const int slice = c.slice;
		c.edit([&](LoopModel& m) {
			SliceValues d;
			if (slice < m.st.count()) field(m.st.values[size_t(slice)]) = field(d);
		});
	};
	s->type = [field, next](const Ctx& c, const std::string& t) {
		char* end = nullptr;
		const float v = std::strtof(t.c_str(), &end);
		if (end == t.c_str()) return;
		const int slice = c.slice;
		c.edit([&](LoopModel& m) {
			if (slice < m.st.count()) field(m.st.values[size_t(slice)]) = next(v, 0, false);  // clamped or snapped
		});
	};
	return s;
}

struct Preview : Element {
	bool filter;
	Preview(math::Rect area, bool isFilter) : filter(isFilter) { r = area; }

	void draw(const Ctx& c) override {
		const Palette& p = pal();
		const float x = r.pos.x, y = r.pos.y, w = r.size.x, h = r.size.y;
		c.rect(x, y, w, h, p.lane, 3);
		c.text(filter ? x + 5 : x + w - 5, y + 12, filter ? "FILTER" : "AMP ENV", p.dim, 11, filter ? NVG_ALIGN_LEFT : NVG_ALIGN_RIGHT);
		if (!c.loaded()) return;
		const SliceValues& v = c.m->st.values[size_t(c.slice)];
		const float base = y + h - 3, top = y + 6;
		nvgBeginPath(c.vg);
		if (!filter) {
			// time axis: the slice's own length is 60 % of the width, so a 1.5× tail still fits
			const Span sp = c.m->st.sliceSpan(c.slice);
			const double secs = sp.frames() / double(c.m->loaded->loop->sampleRate);
			const float full = (w - 8) * 0.6f, len = std::min(w - 8, full * std::max(v.duration, 0.f));
			auto tx = [&](double s) { return x + 4 + float(s / std::max(secs, 1e-6)) * full; };
			const float dotted = x + 4 + full;
			c.rect(dotted, y + 3, 1, h - 5, p.faint);
			const float ax = std::min(tx(v.attack), x + 4 + len), dx = v.decay > 0 ? std::max(ax, x + 4 + len - (tx(v.decay) - x - 4)) : x + 4 + len;
			nvgMoveTo(c.vg, x + 4, base);
			nvgLineTo(c.vg, ax, top);
			nvgLineTo(c.vg, dx, top);
			nvgLineTo(c.vg, x + 4 + len, base);
		}
		else {
			const FilterSetting fs = bimodalFilter(v.filter);
			const float q = 1 / (2 * (1 - 0.985f * v.res));
			for (int i = 0; i <= int(w - 8); i += 2) {
				const float f = 20 * std::pow(1000.f, i / (w - 8)), rr = f / std::max(fs.hz, 1.f);
				float g = 1;
				if (fs.type != spools::FilterType::Off) {
					const float mag = 1 / std::sqrt((1 - rr * rr) * (1 - rr * rr) + (rr / q) * (rr / q));
					g = fs.type == spools::FilterType::LP12 ? mag : mag * rr * rr;
				}
				const float yy = base - clamp(g * 0.5f, 0.f, 1.f) * (h - 10);
				if (i) nvgLineTo(c.vg, x + 4 + i, yy);
				else nvgMoveTo(c.vg, x + 4, yy);
			}
		}
		nvgStrokeColor(c.vg, p.alt);
		nvgStrokeWidth(c.vg, 2);
		nvgLineJoin(c.vg, NVG_ROUND);
		nvgStroke(c.vg);
	}
};

}

std::vector<std::unique_ptr<Element>> makeSliceRows(float y) {
	std::vector<std::unique_ptr<Element>> out;
	auto s = cell(y, 0, "SLICE");
	s->value = [](const Ctx& c) { return std::to_string(c.slice + 1); };
	s->selected = [](const Ctx& c) { return c.loaded(); };
	s->step = [](const Ctx& c, int d, bool) {
		c.module->follow = false;
		c.module->setCurrentSlice(c.slice + d);
	};
	s->type = [](const Ctx& c, const std::string& t) {
		c.module->follow = false;
		c.module->setCurrentSlice(std::atoi(t.c_str()) - 1);
	};
	out.push_back(std::move(s));

	s = cell(y, 1, "SLOT");
	s->value = [](const Ctx& c) { return std::to_string(c.m->st.slotOf[size_t(c.slice)] + 1); };
	s->changed = [](const Ctx& c) { return c.m->st.slotOf[size_t(c.slice)] != c.slice; };
	s->step = [](const Ctx& c, int d, bool) {
		const int slice = c.slice;
		c.edit([&](LoopModel& m) { m.st.shiftSlot(slice, d); });
	};
	out.push_back(std::move(s));

	auto offsetCell = [&](int col, const char* label, bool end) {
		auto o = cell(y, col, label);
		auto get = [end](const SliceValues& v) { return end ? v.endOfs : v.startOfs; };
		auto set = [end](SliceValues& v, int x) { (end ? v.endOfs : v.startOfs) = x; };
		o->value = [get](const Ctx& c) { return string::f("%+d", get(c.m->st.values[size_t(c.slice)])); };
		o->changed = [get](const Ctx& c) { return get(c.m->st.values[size_t(c.slice)]) != 0; };
		o->step = [get, set](const Ctx& c, int d, bool fine) {
			const int slice = c.slice;
			c.edit([&](LoopModel& m) { if (slice < m.st.count()) set(m.st.values[size_t(slice)], get(m.st.values[size_t(slice)]) + d * (fine ? 1 : 16)); });
		};
		o->type = [set](const Ctx& c, const std::string& t) {
			const int slice = c.slice, v = std::atoi(t.c_str());
			c.edit([&](LoopModel& m) { if (slice < m.st.count()) set(m.st.values[size_t(slice)], v); });
		};
		o->reset = [set](const Ctx& c) {
			const int slice = c.slice;
			c.edit([&](LoopModel& m) { if (slice < m.st.count()) set(m.st.values[size_t(slice)], 0); });
		};
		out.push_back(std::move(o));
	};
	offsetCell(2, "START OFS", false);
	offsetCell(3, "END OFS", true);

	out.push_back(sliceCell(y, 4, "DURATION", [](SliceValues& v) -> float& { return v.duration; }, durationText,
		[](float v, int d, bool) { return stepList(kDurations, v, d); }));
	out.push_back(sliceCell(y, 5, "ATTACK", [](SliceValues& v) -> float& { return v.attack; }, ms,
		[](float v, int d, bool) { return stepList(kAttacks, v, d); }));
	out.push_back(sliceCell(y, 6, "DECAY", [](SliceValues& v) -> float& { return v.decay; },
		[](float v) { return v <= 0 ? std::string("INF") : ms(v); }, [](float v, int d, bool) { return stepList(kDecays, v, d); }));

	s = cell(y, 7, "FOLLOW");
	s->value = [](const Ctx& c) { return std::string(c.module->follow ? "ON" : "OFF"); };
	s->changed = [](const Ctx& c) { return c.module->follow.load(); };
	s->step = [](const Ctx& c, int, bool) { c.module->follow = !c.module->follow; };
	s->reset = [](const Ctx& c) { c.module->follow = false; };
	out.push_back(std::move(s));

	y += 31;
	out.push_back(sliceCell(y, 0, "VOLUME", [](SliceValues& v) -> float& { return v.volume; },
		[](float v) { return v <= -60 ? std::string("-INF dB") : string::f("%+.1f dB", v); },
		[](float v, int d, bool fine) { return clamp(v + d * (fine ? 0.1f : 0.5f), -60.f, 6.f); }));
	out.push_back(sliceCell(y, 1, "PITCH", [](SliceValues& v) -> float& { return v.pitch; },
		[](float v) { return std::fabs(v - std::round(v)) < 1e-3f ? string::f("%+d st", int(std::round(v))) : string::f("%+.1f st", v); },
		[](float v, int d, bool fine) { return clamp(std::round((v + d * (fine ? 0.1f : 1.f)) * 10) / 10, -24.f, 24.f); }));
	out.push_back(sliceCell(y, 2, "FILTER", [](SliceValues& v) -> float& { return v.filter; }, filterText,
		[](float v, int d, bool fine) { return clamp(v + d * (fine ? 0.005f : 0.02f), -1.f, 1.f); }));
	out.push_back(sliceCell(y, 3, "RES", [](SliceValues& v) -> float& { return v.res; },
		[](float v) { return string::f("%d%%", int(std::round(v * 100))); },
		[](float v, int d, bool fine) { return clamp(std::round(v * 100 + d * (fine ? 1 : 5)) / 100.f, 0.f, 1.f); }));
	const float cw = 680.f / 8;
	out.push_back(std::make_unique<Preview>(math::Rect(Vec(8 + 4 * cw + 2, y), Vec(2 * cw - 4, 30)), false));
	out.push_back(std::make_unique<Preview>(math::Rect(Vec(8 + 6 * cw + 2, y), Vec(2 * cw - 4, 30)), true));
	return out;
}

}
