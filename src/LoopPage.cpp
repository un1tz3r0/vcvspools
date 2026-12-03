#include <cmath>
#include "Layout.hpp"
#include "Page.hpp"
#include "core/color.hpp"
#include "core/edit.hpp"

using namespace spools;
using namespace theme;

namespace {

constexpr float kFooter = 34;  // slice numbers, then the knob value row

NVGcolor withAlpha(NVGcolor c, float a) { c.a = a; return c; }

// Where things are on the page, in page-area coordinates, for drawing and hit-testing alike.
struct Geometry {
	float top, bottom, x0, x1;
	double frames, viewStart, viewSpan;  // view in fractions of the loop
	Geometry(const DisplayContext& ctx, const Loop& l) {
		top = kHeader + 4;
		bottom = ctx.area.size.y - kFooter;
		x0 = layout::kGutter;
		x1 = ctx.area.size.x - kPad;
		frames = double(l.audio->frames);
		viewSpan = ctx.module ? ctx.module->viewSpan : 1;
		viewStart = ctx.module ? ctx.module->viewStart : 0;
	}
	float x(double frame) const { return x0 + float((frame / frames - viewStart) / viewSpan) * (x1 - x0); }
	double frame(float px) const { return std::clamp((viewStart + double(px - x0) / (x1 - x0) * viewSpan) * frames, 0.0, frames); }
};

constexpr float kGrab = 4;       // px either side of a boundary that picks it up
constexpr float kHandleBand = 9; // px at the top (region) and bottom (trims) of the waveform that hold handles

struct LoopPage : Page {
	enum class Drag { None, Boundary, RegionStart, RegionEnd, TrimStart, TrimEnd, Scroll, CropStart, CropEnd, CropMove };
	Drag drag = Drag::None;
	size_t dragIndex = 0;
	std::shared_ptr<const Loop> dragBase, dragResult;
	float scrollAnchor = 0;
	float nameRight = 0;  // right edge of the file name and its dropdown arrow, as last drawn

	// Crop view: the whole source file, the crop as a bright window with handles. Edits preview here and
	// apply (re-slicing plain audio) when the mouse is released.
	std::shared_ptr<const Audio> mipsSource;
	WaveformMips sourceMips;
	Range cropPreview{0, 0};
	bool previewing = false;
	double grabOffset = 0;

	const WaveformMips& mipsOf(const Loop& l) {
		if (mipsSource != l.source) {
			sourceMips = WaveformMips();
			sourceMips.build(*l.source);
			mipsSource = l.source;
		}
		return sourceMips;
	}

	// The folder browser's ◂ ▸ buttons, left of the file name.
	static math::Rect spinButton(int i) { return math::Rect(Vec(kPad + 18 * float(i), 4), Vec(16, 16)); }
	static constexpr float kNameX = kPad + 40;

	static void triangle(NVGcontext* vg, float cx, float cy, float r, int dir, NVGcolor c) {  // dir: -1 left, 1 right, 0 down
		nvgBeginPath(vg);
		if (dir) {
			nvgMoveTo(vg, cx - dir * r * 0.6f, cy - r);
			nvgLineTo(vg, cx + dir * r * 0.8f, cy);
			nvgLineTo(vg, cx - dir * r * 0.6f, cy + r);
		}
		else {
			nvgMoveTo(vg, cx - r, cy - r * 0.6f);
			nvgLineTo(vg, cx + r, cy - r * 0.6f);
			nvgLineTo(vg, cx, cy + r * 0.8f);
		}
		nvgClosePath(vg);
		nvgFillColor(vg, c);
		nvgFill(vg);
	}

	static void openFolderMenu(Spools* m) {
		m->refreshFolder(true);
		const int cur = m->folderIndex();
		const std::string dir = m->folderDir;
		const std::vector<std::string>& f = m->folderLoops;
		Menu* menu = createMenu();
		menu->addChild(createMenuLabel(f.empty() ? "No loops in this folder" : system::getFilename(dir)));
		auto add = [m, dir, cur](Menu* to, const std::string& name, int i) {
			to->addChild(createCheckMenuItem(name, "", [=] { return i == cur; }, [=] { m->load(system::join(dir, name)); }));
		};
		constexpr size_t kPerMenu = 32;  // longer folders split into submenus, so the list never runs off screen
		if (f.size() <= kPerMenu + 8)
			for (size_t i = 0; i < f.size(); i++) add(menu, f[i], int(i));
		else
			for (size_t a = 0; a < f.size(); a += kPerMenu) {
				const size_t b = std::min(a + kPerMenu, f.size());
				std::vector<std::string> part(f.begin() + a, f.begin() + b);
				const bool here = cur >= int(a) && cur < int(b);
				menu->addChild(createSubmenuItem(part.front() + " … " + part.back(), here ? CHECKMARK_STRING : "", [=](Menu* sub) {
					for (size_t i = 0; i < part.size(); i++) add(sub, part[i], int(a + i));
				}));
			}
	}

	static math::Rect cropButton(const DisplayContext& ctx) { return math::Rect(Vec(ctx.area.size.x - kPad - 40, 4), Vec(40, 16)); }

	Range shownCrop(const Loop& l) const { return previewing ? cropPreview : l.crop; }

	void drawCrop(const DisplayContext& ctx) {
		const Loop& l = *ctx.loop;
		const Audio& src = *l.source;
		const WaveformMips& mips = mipsOf(l);
		const float ax = ctx.area.pos.x, ay = ctx.area.pos.y, h = ctx.area.size.y;
		const float top = ay + kHeader + 4, bottom = ay + h - kFooter, mid = (top + bottom) / 2, amp = (bottom - top) / 2 - 2;
		const float x0 = ax + layout::kGutter, x1 = ax + ctx.area.size.x - kPad;
		auto fx = [&](double f) { return x0 + float(f / double(src.frames)) * (x1 - x0); };
		const Range c = shownCrop(l);

		const float ca = fx(double(c.start)), cb = fx(double(c.end));
		ctx.fillRect(ca, top, cb - ca, bottom - top, nvgRGBA(0xff, 0xc8, 0x57, 0x18));
		for (float x = x0; x < x1; x += 1.f) {
			size_t f0 = size_t(double(x - x0) / (x1 - x0) * src.frames), f1 = std::max(f0 + 1, size_t(double(x + 1 - x0) / (x1 - x0) * src.frames));
			float lo = 0, hi = 0;
			for (int ch = 0; ch < src.channels; ch++) {
				auto pk = mips.peak(ch, f0, f1, src);
				lo = std::min(lo, pk.lo);
				hi = std::max(hi, pk.hi);
			}
			const bool inside = x >= ca && x < cb;
			ctx.fillRect(x, mid - clamp(hi, -1.f, 1.f) * amp, 1.f, std::max(1.f, (hi - lo) * amp), inside ? kWave : withAlpha(kWaveDim, 0.6f));
		}
		if (!previewing)  // the slices belong to the current crop; hide them while it is being changed
			for (auto& s : l.slices) ctx.fillRect(fx(double(s.start + l.crop.start)), top, 1, bottom - top, nvgRGBA(0xff, 0xff, 0xff, 0x40));
		for (float x : {ca, cb}) {
			ctx.fillRect(x - 1, top, 2, bottom - top, kAccent);
			ctx.fillRect(x - 4, top, 8, 8, kAccent);
		}
		ctx.text(x0, bottom + 12, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE, kBody, kDim, "0 s");
		ctx.text(x1, bottom + 12, NVG_ALIGN_RIGHT | NVG_ALIGN_BASELINE, kBody, kDim, string::f("%.2f s", src.seconds()));
	}

	double sourceFrame(const DisplayContext& ctx, const Loop& l, float px) const {
		const float x0 = layout::kGutter, x1 = ctx.area.size.x - kPad;
		return std::clamp(double(px - x0) / (x1 - x0), 0.0, 1.0) * double(l.source->frames);
	}

	bool cropButtonPress(const DisplayContext& ctx, Vec pos) {
		const Loop& l = *ctx.loop;
		const float x0 = layout::kGutter, x1 = ctx.area.size.x - kPad;
		auto fx = [&](double f) { return x0 + float(f / double(l.source->frames)) * (x1 - x0); };
		cropPreview = l.crop;
		const double f = sourceFrame(ctx, l, pos.x);
		if (std::fabs(pos.x - fx(double(l.crop.start))) <= kGrab * 2) drag = Drag::CropStart;
		else if (std::fabs(pos.x - fx(double(l.crop.end))) <= kGrab * 2) drag = Drag::CropEnd;
		else if (f > double(l.crop.start) && f < double(l.crop.end)) { drag = Drag::CropMove; grabOffset = f - double(l.crop.start); }
		return true;
	}

	void cropDrag(const DisplayContext& ctx, Vec pos) {
		const Loop& l = *dragBase;
		const double f = sourceFrame(ctx, l, pos.x), total = double(l.source->frames);
		const double minLen = 0.01 * l.source->sampleRate;
		Range c = cropPreview;
		if (drag == Drag::CropStart) c.start = size_t(std::clamp(f, 0.0, double(c.end) - minLen));
		else if (drag == Drag::CropEnd) c.end = size_t(std::clamp(f, double(c.start) + minLen, total));
		else {
			const double len = double(l.crop.length());
			c.start = size_t(std::clamp(f - grabOffset, 0.0, total - len));
			c.end = c.start + l.crop.length();
		}
		cropPreview = c;
		previewing = true;
	}

	static void region(Spools*, const Loop& l, int& r0, int& rn) { PhraseParams().region(l, r0, rn); }

	// Grid snap for edits: the slicing grid at the loop's tempo, off while Alt is held.
	static size_t snap(Spools* m, const Loop& l, double f) {
		if ((APP->window->getMods() & GLFW_MOD_ALT) || !m) return size_t(f);
		double step = m->slicing.gridBeats * 60.0 / l.bpm * l.audio->sampleRate;
		return size_t(std::max(0.0, std::round(f / step) * step));
	}

	// Nearest boundary (index >= 1) within kGrab px, or 0.
	static size_t boundaryAt(const Geometry& g, const Loop& l, float px) {
		size_t best = 0;
		float bestD = kGrab;
		for (size_t i = 1; i < l.slices.size(); i++) {
			float d = std::fabs(g.x(double(l.slices[i].start)) - px);
			if (d <= bestD) { bestD = d; best = i; }
		}
		return best;
	}

	static float trimX(const Geometry& g, const Loop& l, size_t i, bool end) {
		const double sr = l.audio->sampleRate;
		return end ? g.x(double(l.sliceEnd(i)) - l.slices[i].p.endTrim * sr) : g.x(double(l.slices[i].start) + l.slices[i].p.startTrim * sr);
	}

	bool onButton(const DisplayContext& ctx, Vec pos, const widget::Widget::ButtonEvent& e) override {
		Spools* m = ctx.module;
		if (!m || !ctx.loop || e.action != GLFW_PRESS) return false;
		const Loop& l = *ctx.loop;
		Geometry g(ctx, l);
		dragBase = dragResult = ctx.loop;
		drag = Drag::None;
		if (pos.y < kHeader && e.button == GLFW_MOUSE_BUTTON_LEFT) {
			if (cropButton(ctx).contains(pos)) m->cropView = !m->cropView;
			else if (spinButton(0).contains(pos)) m->browse(-1);
			else if (spinButton(1).contains(pos)) m->browse(1);
			else if (pos.x >= kNameX && pos.x < nameRight && !m->cropView) openFolderMenu(m);
			else m->selected().clear();
			return true;
		}
		if (pos.x < g.x0 - 4) return true;  // the selector gutter
		if (m->cropView) return e.button == GLFW_MOUSE_BUTTON_LEFT && cropButtonPress(ctx, pos);
		if (e.button == GLFW_MOUSE_BUTTON_MIDDLE) { drag = Drag::Scroll; scrollAnchor = pos.x; return true; }
		if (e.button != GLFW_MOUSE_BUTTON_LEFT) return false;

		auto& sel = m->selected();
		if (pos.y < g.top || pos.y > g.bottom) { sel.clear(); return true; }  // header or footer: clear

		// Region handles along the top edge.
		int r0, rn;
		region(m, l, r0, rn);
		if (pos.y < g.top + kHandleBand) {
			float ra = g.x(double(l.slices[size_t(r0)].start)), rb = g.x(double(l.sliceEnd(size_t(r0 + rn - 1))));
			if (std::fabs(pos.x - ra) <= kGrab * 2) { drag = Drag::RegionStart; return true; }
			if (std::fabs(pos.x - rb) <= kGrab * 2) { drag = Drag::RegionEnd; return true; }
		}
		// Trim handles of selected slices along the bottom edge.
		if (pos.y > g.bottom - kHandleBand)
			for (size_t i : sel)
				for (bool end : {false, true})
					if (std::fabs(pos.x - trimX(g, l, i, end)) <= kGrab) {
						drag = end ? Drag::TrimEnd : Drag::TrimStart;
						dragIndex = i;
						return true;
					}
		if (size_t b = boundaryAt(g, l, pos.x)) { drag = Drag::Boundary; dragIndex = b; return true; }

		// Selection: click toggles; Shift/Ctrl adds to or removes from the selection.
		size_t i = sliceAt(l, size_t(g.frame(pos.x)));
		bool multi = APP->window->getMods() & (GLFW_MOD_SHIFT | RACK_MOD_CTRL);
		auto it = std::find(sel.begin(), sel.end(), i);
		bool was = it != sel.end();
		if (!multi) sel.clear();
		if (was && multi) sel.erase(it);
		else if (!was) { sel.push_back(i); std::sort(sel.begin(), sel.end()); }
		return true;
	}

	bool onDragMove(const DisplayContext& ctx, Vec pos, const widget::Widget::DragMoveEvent& e) override {
		Spools* m = ctx.module;
		if (!m || !dragBase || drag == Drag::None) return false;
		const Loop& l = *dragBase;
		Geometry g(ctx, l);
		const double f = g.frame(pos.x), sr = l.audio->sampleRate;
		switch (drag) {
			case Drag::CropStart:
			case Drag::CropEnd:
			case Drag::CropMove:
				cropDrag(ctx, pos);
				return true;
			case Drag::Scroll: {
				float dx = pos.x - scrollAnchor;
				scrollAnchor = pos.x;
				m->viewStart = std::clamp(m->viewStart - dx / (g.x1 - g.x0) * m->viewSpan, 0.f, 1.f - m->viewSpan);
				return true;
			}
			case Drag::Boundary:
				dragResult = moveBoundary(l, dragIndex, snap(m, l, f));
				break;
			case Drag::RegionStart:
			case Drag::RegionEnd: {
				size_t i = sliceAt(l, size_t(f + (drag == Drag::RegionEnd ? 0 : sr * 0.001)));
				int r0, rn;
				region(m, l, r0, rn);
				size_t a = drag == Drag::RegionStart ? i : size_t(r0), b = drag == Drag::RegionEnd ? i : size_t(r0 + rn - 1);
				if (a > b) std::swap(a, b);
				auto next = std::make_shared<Loop>(l);
				next->regionStart = a;
				next->regionEnd = b;
				dragResult = next;
				break;
			}
			case Drag::TrimStart:
			case Drag::TrimEnd: {
				SliceParams p = l.slices[dragIndex].p;
				const double len = double(l.sliceEnd(dragIndex) - l.slices[dragIndex].start) / sr;
				if (drag == Drag::TrimStart) p.startTrim = float(std::clamp((f - double(l.slices[dragIndex].start)) / sr, -0.25, len - 0.002));
				else p.endTrim = float(std::clamp((double(l.sliceEnd(dragIndex)) - f) / sr, -0.25, len - 0.002));
				dragResult = setSliceParams(l, {dragIndex}, {p});
				break;
			}
			default: return false;
		}
		m->publish(dragResult);
		return true;
	}

	void onDragEnd(const DisplayContext& ctx) override {
		if (ctx.module && previewing && dragBase && (cropPreview.start != dragBase->crop.start || cropPreview.end != dragBase->crop.end))
			ctx.module->setCrop(cropPreview);
		previewing = false;
		static const char* names[] = {"", "move slice", "move region", "move region", "trim slice", "trim slice"};
		if (ctx.module && dragResult && dragResult != dragBase && drag >= Drag::Boundary && drag <= Drag::TrimEnd)
			ctx.module->commitEdit(dragBase, dragResult, names[int(drag)]);
		drag = Drag::None;
		dragBase = dragResult = nullptr;
	}

	// Double-click adds a slice; Ctrl-double-click on a boundary removes it.
	void onDoubleClick(const DisplayContext& ctx, Vec pos) override {
		Spools* m = ctx.module;
		if (!m || !ctx.loop || pos.y < kHeader || m->cropView) return;
		const Loop& l = *ctx.loop;
		Geometry g(ctx, l);
		if (APP->window->getMods() & RACK_MOD_CTRL) {
			if (size_t b = boundaryAt(g, l, pos.x)) m->commitEdit(ctx.loop, removeSlice(l, b), "delete slice");
			return;
		}
		auto next = addSlice(l, snap(m, l, g.frame(pos.x)));
		if (next->slices.size() != l.slices.size()) m->commitEdit(ctx.loop, next, "add slice");
	}

	// Scroll zooms around the pointer.
	bool onHoverScroll(const DisplayContext& ctx, Vec pos, const widget::Widget::HoverScrollEvent& e) override {
		Spools* m = ctx.module;
		if (!m || !ctx.loop || e.scrollDelta.y == 0 || m->cropView) return false;
		Geometry g(ctx, *ctx.loop);
		float at = m->viewStart + (pos.x - g.x0) / (g.x1 - g.x0) * m->viewSpan;
		float span = std::clamp(m->viewSpan * std::pow(0.85f, e.scrollDelta.y / 50.f), 0.002f, 1.f);
		m->viewStart = std::clamp(at - (pos.x - g.x0) / (g.x1 - g.x0) * span, 0.f, 1.f - span);
		m->viewSpan = span;
		return true;
	}

	// A line with a soft glow: a wide faint stroke under a thin bright one.
	static void glowStroke(NVGcontext* vg, NVGcolor c, float width) {
		nvgStrokeColor(vg, withAlpha(c, c.a * 0.22f));
		nvgStrokeWidth(vg, width + 2.5f);
		nvgStroke(vg);
		nvgStrokeColor(vg, c);
		nvgStrokeWidth(vg, width);
		nvgStroke(vg);
	}

	// The knob values as the LCD's bottom row shows them, one per knob column (DESIGN §14.1).
	static std::string knobValue(Spools* m, const Loop* l, int knob) {
		auto v = [&](int id) { return m->params[id].getValue(); };
		switch (knob) {
			case 0: {
				int r0 = 0, rn = 1;
				if (l) region(m, *l, r0, rn);
				return string::f("%d", r0 + int(std::lround(clamp(v(Spools::START_PARAM), 0.f, 1.f) * float(rn - 1))) + 1);
			}
			case 1: return string::f("%d", int(v(Spools::LENGTH_PARAM)));
			case 2: return string::f("%+.1f", v(Spools::PITCH_PARAM));
			case 3: {
				if (v(Spools::DECAY_PARAM) >= 1.f) return "FULL";
				const float s = decayEnvelope(v(Spools::DECAY_PARAM)).d;
				return s < 1.f ? string::f("%.0fms", s * 1000.f) : string::f("%.2fs", s);
			}
			case 4: {
				const float hz = 261.6256f * std::exp2(v(Spools::CUTOFF_PARAM));
				return hz >= 1000.f ? string::f("%.1fk", hz / 1000.f) : string::f("%.0f", hz);
			}
			case 5: return string::f("%.2f", v(Spools::RES_PARAM));
			default: {
				const float g = v(Spools::VOLUME_PARAM);
				return g < 0.001f ? "-inf" : string::f("%+.0fdB", 20.f * std::log10(g));
			}
		}
	}

	// Gutter (selector values at the ends of their leader lines) and the knob value row.
	static void drawFrame(const DisplayContext& ctx) {
		NVGcontext* vg = ctx.vg;
		const float w = ctx.area.size.x, h = ctx.area.size.y, gx = layout::kGutter - 4;
		const math::Rect scr = layout::screen();
		nvgBeginPath(vg);
		nvgMoveTo(vg, gx + 0.5f, kHeader + 4);
		nvgLineTo(vg, gx + 0.5f, h - kFooter + 14);
		nvgMoveTo(vg, kPad, kHeader + 0.5f);
		nvgLineTo(vg, w - kPad, kHeader + 0.5f);
		nvgMoveTo(vg, gx, h - 20.5f);
		nvgLineTo(vg, w - kPad, h - 20.5f);
		nvgStrokeColor(vg, nvgRGBA(0xff, 0xff, 0xff, 0x28));
		nvgStrokeWidth(vg, 1);
		nvgStroke(vg);
		Spools* m = ctx.module;
		static const std::vector<std::vector<std::string>> names = {
			{"NOTE", "LOOP"}, {"RING", "CUT", "LOOP", "STRETCH"}, {"FWD", "REV", "PING", "RAND"},
			{"OFF", "AUTO", "1/4", "1/8", "1/16", "1/32"}, {"OFF", "LP", "BP", "HP"}};
		static const int ids[] = {Spools::MODE_PARAM, Spools::TAIL_PARAM, Spools::DIRECTION_PARAM, Spools::SLICE_PARAM, Spools::FILTER_TYPE_PARAM};
		for (int i = 0; i < layout::kSelectors; i++) {
			const size_t k = m ? size_t(clamp(int(m->params[ids[i]].getValue()), 0, int(names[i].size()) - 1)) : 0;
			ctx.text(kPad, layout::selY(i) + 2 - scr.pos.y + 5, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE, kReadout, kAccent, names[i][k]);
		}
		if (!m) return;
		for (int i = 0; i < layout::kKnobs; i++)
			ctx.text(layout::knobX(i) - scr.pos.x, h - 6, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, kReadout, layout::accent(i).text,
				knobValue(m, ctx.loop.get(), i));
	}

	void drawHeader(const DisplayContext& ctx) {
		NVGcontext* vg = ctx.vg;
		Spools* module = ctx.module;
		const Loop& loop = *ctx.loop;
		const float hy = 17;
		const math::Rect cb = cropButton(ctx);
		const bool on = module->cropView;
		nvgBeginPath(vg);
		nvgRoundedRect(vg, cb.pos.x + 0.5f, cb.pos.y + 0.5f, cb.size.x - 1, cb.size.y - 1, 3);
		if (on) { nvgFillColor(vg, kAccent); nvgFill(vg); }
		nvgStrokeColor(vg, on ? kAccent : kDim);
		nvgStrokeWidth(vg, 1);
		nvgStroke(vg);
		ctx.text(cb.pos.x + cb.size.x / 2, hy - 1, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, kBody, on ? kBg : kText, "CROP");

		float right = cb.pos.x - 8;
		auto item = [&](const std::string& s, float size, NVGcolor c) {
			nvgFontSize(vg, size);
			ctx.text(right, hy, NVG_ALIGN_RIGHT | NVG_ALIGN_BASELINE, size, c, s);
			right -= nvgTextBounds(vg, 0, 0, s.c_str(), nullptr, nullptr) + 8;
		};
		item(string::f("%.1f%s", module->currentBpm.load(), loop.bpmKnown ? "" : "?"), kTitle, kAccent);
		const size_t n = loop.slices.size(), nsel = module->selected().size();
		if (nsel == 1) item(string::f("SLICE %zu", module->selected()[0] + 1), kReadout, kAccent);
		else if (nsel > 1) item(string::f("%zu SEL", nsel), kReadout, kAccent);
		else item(string::f("%zu SL", n), kReadout, kDim);
		static const char* badges[] = {"SIDECAR", nullptr, "AUTO", nullptr};
		const char* badge = loop.sliced == SliceSource::File ? (loop.origin == Origin::Rex ? "REX" : "ACID") : badges[int(loop.sliced)];
		if (badge) item(badge, kReadout, kDim);
		if (module->edit().sidecarReadOnly) item("RO", kReadout, kAccent);
		const int at = module->folderIndex();
		if (at >= 0) item(string::f("%d/%zu", at + 1, module->folderLoops.size()), kReadout, kDim);

		for (int i = 0; i < 2; i++) {
			const math::Rect b = spinButton(i);
			nvgBeginPath(vg);
			nvgRoundedRect(vg, b.pos.x + 0.5f, b.pos.y + 0.5f, b.size.x - 1, b.size.y - 1, 3);
			nvgStrokeColor(vg, kDim);
			nvgStrokeWidth(vg, 1);
			nvgStroke(vg);
			triangle(vg, b.pos.x + b.size.x / 2, b.pos.y + b.size.y / 2, 4, i ? 1 : -1, kText);
		}

		std::string left = system::getFilename(loop.sourcePath);
		if (left.empty()) left = "untitled";
		if (on) {
			const Range c = shownCrop(loop);
			const double sr = loop.source->sampleRate;
			left = string::f("CROP %.3f-%.3f s", c.start / sr, c.end / sr);
		}
		std::string err = module->getStatus();
		if (!err.empty()) left = "! " + err;
		const float clip = right - 16;
		nvgFontSize(vg, kTitle);
		const float end = std::min(kNameX + nvgTextBounds(vg, 0, 0, left.c_str(), nullptr, nullptr), clip);
		nvgSave(vg);
		nvgIntersectScissor(vg, kNameX, 0, clip - kNameX, kHeader);
		ctx.text(kNameX, hy, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE, kTitle, err.empty() ? kText : kAccent, left);
		nvgRestore(vg);
		nameRight = end + 14;
		if (!on) triangle(vg, end + 7, hy - 5, 4, 0, kDim);
	}

	void draw(const DisplayContext& ctx) override {
		NVGcontext* vg = ctx.vg;
		const float w = ctx.area.size.x, h = ctx.area.size.y;
		Spools* module = ctx.module;
		const auto& loop = ctx.loop;
		drawFrame(ctx);
		if (!loop) {
			std::string msg = !module ? "SPOOLS" : module->edit().loading ? "LOADING..." : "RIGHT-CLICK > LOAD SAMPLE";
			const float cx = (layout::kGutter + w - kPad) / 2;
			ctx.text(cx, h / 2 - 4, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, kTitle, kText, msg);
			if (module) {
				std::string err = module->getStatus();
				if (!err.empty()) ctx.text(cx, h / 2 + 16, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, kBody, kAccent, err);
			}
			return;
		}
		drawHeader(ctx);
		if (module->cropView) return drawCrop(ctx);
		const Audio& a = *loop->audio;
		const size_t n = loop->slices.size();

		const Geometry g(ctx, *loop);
		const float top = g.top, bottom = g.bottom, mid = (top + bottom) / 2, amp = (bottom - top) / 2 - 2;
		const float x0 = g.x0, x1 = g.x1;
		auto frameX = [&](double f) { return g.x(f); };
		nvgSave(vg);
		nvgIntersectScissor(vg, x0, 0, x1 - x0, h);

		int r0 = 0, rn = int(n);
		region(module, *loop, r0, rn);
		auto inRegion = [&](size_t i) { return int(i) >= r0 && int(i) < r0 + rn; };
		std::vector<bool> playing(n, false);
		for (int c = 0; c < module->activeChannels; c++) {
			const int s = module->playingSlice[c];
			if (s >= 0 && size_t(s) < n && module->playheads[c] >= 0.f) playing[size_t(s)] = true;
		}
		auto colour = [&](size_t i) { return playing[i] ? kAccent : inRegion(i) ? kWave : kWaveDim; };

		// Beat and bar grid at the loop's own tempo.
		const double framesPerBeat = a.sampleRate * 60.0 / loop->bpm;
		const int beatsPerBar = std::max(1, loop->meterNum * 4 / std::max(1, loop->meterDen));
		if (frameX(framesPerBeat) - frameX(0) >= 4)
			for (int b = 1; b * framesPerBeat < a.frames; b++)
				ctx.fillRect(std::round(frameX(b * framesPerBeat)), top, 1, bottom - top, nvgRGBA(0xff, 0xff, 0xff, b % beatsPerBar ? 0x0c : 0x20));

		// Waveform per slice: a faint fill, and its upper and lower edges as glowing lines.
		struct Column { float x, hi, lo; };
		std::vector<Column> cols;
		size_t si = 0;
		auto flush = [&](size_t slice) {
			if (cols.empty()) return;
			const NVGcolor c = colour(slice);
			nvgBeginPath(vg);
			nvgMoveTo(vg, cols[0].x, cols[0].hi);
			for (auto& k : cols) nvgLineTo(vg, k.x, k.hi);
			for (size_t j = cols.size(); j-- > 0;) nvgLineTo(vg, cols[j].x, cols[j].lo);
			nvgClosePath(vg);
			nvgFillColor(vg, withAlpha(c, 0.22f));
			nvgFill(vg);
			for (bool upper : {true, false}) {
				nvgBeginPath(vg);
				nvgMoveTo(vg, cols[0].x, upper ? cols[0].hi : cols[0].lo);
				for (auto& k : cols) nvgLineTo(vg, k.x, upper ? k.hi : k.lo);
				glowStroke(vg, c, 1.f);
			}
			cols.clear();
		};
		for (float x = x0; x < x1; x += 1.f) {
			size_t f0 = size_t(g.frame(x)), f1 = std::max(f0 + 1, size_t(g.frame(x + 1)));
			size_t s = si;
			while (s + 1 < n && loop->slices[s + 1].start <= f0) s++;
			if (s != si) { flush(si); si = s; }
			float lo = 0, hi = 0;
			for (int c = 0; c < a.channels; c++) {
				auto pk = loop->mips->peak(c, f0, f1, a);
				lo = std::min(lo, pk.lo);
				hi = std::max(hi, pk.hi);
			}
			cols.push_back({x + 0.5f, mid - clamp(hi, -1.f, 1.f) * amp, mid - clamp(lo, -1.f, 1.f) * amp});
		}
		flush(si);

		// Slice boundaries, and slice numbers under the waveform.
		for (size_t i = 0; i < n; i++) {
			const float x = frameX(double(loop->slices[i].start)), next = frameX(double(loop->sliceEnd(i)));
			if (i) ctx.fillRect(std::round(x), top, 1, bottom - top, nvgRGBA(0xff, 0xff, 0xff, 0x30));
			if (next - x >= 16)
				ctx.text((x + next) / 2, bottom + 12, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, kBody,
					playing[i] ? kAccent : inRegion(i) ? kDim : withAlpha(kDim, 0.55f), string::f("%zu", i + 1));
		}

		// Region bracket, with grab tabs at its top corners.
		{
			const float ra = frameX(double(loop->slices[size_t(r0)].start)), rb = frameX(double(loop->sliceEnd(size_t(r0 + rn - 1))));
			const NVGcolor c = withAlpha(kAccent, rn < int(n) ? 0.85f : 0.4f);
			for (float x : {ra, rb - 1}) ctx.fillRect(x, top - 2, 1, bottom - top + 4, c);
			ctx.fillRect(ra, top - 2, 6, 5, c);
			ctx.fillRect(rb - 6, top - 2, 6, 5, c);
		}

		// Selected slices: a bright outline, and trim handles along the bottom.
		for (size_t i : module->selected()) {
			if (i >= n) continue;
			const float xa = frameX(double(loop->slices[i].start)), xb = frameX(double(loop->sliceEnd(i)));
			nvgBeginPath(vg);
			nvgRoundedRect(vg, xa + 1.5f, top + 0.5f, xb - xa - 3, bottom - top - 1, 2);
			glowStroke(vg, kText, 1.f);
			for (bool end : {false, true}) {
				const float tx = trimX(g, *loop, i, end);
				nvgBeginPath(vg);
				nvgMoveTo(vg, tx, bottom - kHandleBand);
				nvgLineTo(vg, tx, bottom);
				nvgLineTo(vg, end ? tx - 7 : tx + 7, bottom);
				nvgClosePath(vg);
				nvgFillColor(vg, kText);
				nvgFill(vg);
			}
		}

		// Playheads.
		for (int c = 0; c < module->activeChannels; c++) {
			const float pos = module->playheads[c];
			if (pos < 0 || module->playingSlice[c] < 0) continue;
			nvgBeginPath(vg);
			nvgMoveTo(vg, frameX(pos), top);
			nvgLineTo(vg, frameX(pos), bottom);
			glowStroke(vg, kText, 1.5f);
		}
		nvgRestore(vg);

		// Zoomed: a scroll bar along the top of the waveform shows which part is visible.
		if (g.viewSpan < 1) {
			ctx.fillRect(x0, kHeader + 1, x1 - x0, 2, nvgRGBA(0xff, 0xff, 0xff, 0x20));
			ctx.fillRect(x0 + float(g.viewStart) * (x1 - x0), kHeader + 1, float(g.viewSpan) * (x1 - x0), 2, kDim);
		}
	}
};

}

std::unique_ptr<Page> makeLoopPage() { return std::make_unique<LoopPage>(); }
