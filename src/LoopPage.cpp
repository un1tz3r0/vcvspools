#include <cmath>
#include "Layout.hpp"
#include "Display.hpp"
#include "core/color.hpp"
#include "core/edit.hpp"
#include "core/library.hpp"
#include "core/slicetabs.hpp"
#include "core/voice.hpp"

using namespace spools;
using namespace theme;

namespace {

// Rows of the display, top to bottom, in display px (DESIGN §15.2).
constexpr float kFooter = 16;                  // crop view: the time labels
constexpr float kTabY = 27, kTabH = 18;        // EDIT/PLAY, the slice tabs, the pattern buttons
constexpr float kTabsX = 100, kTabW = 42, kTabStep = 46;
constexpr float kLaneT = 51, kLaneB = 105;     // LOOP lane
constexpr float kStripT = 108, kStripB = 128;  // parameter strip
constexpr float kLaneX = 26;                   // left of the lanes; the gutter is to its left

NVGcolor withAlpha(NVGcolor c, float a) { c.a = a; return c; }

// Where things are in the LOOP lane and the strip under it, for drawing and hit-testing alike.
struct Geometry {
	float top = kLaneT, bottom = kLaneB, x0 = kLaneX, x1;
	double frames, viewStart, viewSpan;  // view in fractions of the loop
	Geometry(const DisplayContext& ctx, const Loop& l) {
		x1 = ctx.area.size.x - kPad;
		frames = double(l.audio->frames);
		viewSpan = ctx.module ? ctx.module->viewSpan : 1;
		viewStart = ctx.module ? ctx.module->viewStart : 0;
	}
	float x(double frame) const { return x0 + float((frame / frames - viewStart) / viewSpan) * (x1 - x0); }
	double frame(float px) const { return std::clamp((viewStart + double(px - x0) / (x1 - x0) * viewSpan) * frames, 0.0, frames); }
};

constexpr float kGrab = 4;        // px either side of a boundary that picks it up
constexpr float kHandleBand = 10; // px at the bottom of the lane that hold the loop-point handles

math::Rect tabRect(int i) { return math::Rect(Vec(kTabsX + kTabStep * float(i), kTabY), Vec(kTabW, kTabH)); }

// The loop a slice's tail plays: its own points, else the analysed or automatic ones (as the engine finds them).
SlicePlayer::LoopPoints effectiveLoop(const Loop& l, size_t i) {
	SlicePlayer::Span span;
	span.start = double(l.slices[i].start);
	span.end = double(l.sliceEnd(i));
	return loopPoints(l, i, span, VoiceParams(), TailMode::Loop);
}

struct LoopPage : Page {
	enum class Drag { None, Boundary, LoopStart, LoopEnd, Strip, Scroll, CropStart, CropEnd, CropMove };
	Drag drag = Drag::None;
	size_t dragIndex = 0;
	std::shared_ptr<const Loop> dragBase, dragResult;
	float scrollAnchor = 0, pressY = 0;
	std::vector<size_t> stripSlices;
	std::vector<SliceParams> stripBase;
	float nameRight = 0;  // right edge of the file name and its dropdown arrow, as last drawn
	math::Rect loadButton;  // as last drawn; empty when there was no room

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
		const float x0 = ax + kPad, x1 = ax + ctx.area.size.x - kPad;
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
		const float x0 = kPad, x1 = ctx.area.size.x - kPad;
		return std::clamp(double(px - x0) / (x1 - x0), 0.0, 1.0) * double(l.source->frames);
	}

	bool cropButtonPress(const DisplayContext& ctx, Vec pos) {
		const Loop& l = *ctx.loop;
		const float x0 = kPad, x1 = ctx.area.size.x - kPad;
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

	static SliceTab tab(Spools* m) { return SliceTab(clamp(m->sliceTab.load(), 0, kSliceTabs - 1)); }

	// The slices an edit at slice i applies to: the selection when i is in it, else i alone (now selected).
	static std::vector<size_t> editTargets(Spools* m, size_t i) {
		auto& sel = m->selected();
		if (std::find(sel.begin(), sel.end(), i) != sel.end()) return sel;
		sel = {i};
		return sel;
	}

	static void toggleMute(Spools* m, const std::shared_ptr<const Loop>& l, std::vector<size_t> slices) {
		if (slices.empty()) return;
		const bool mute = !l->slices[slices[0]].p.mute;
		std::vector<SliceParams> ps;
		for (size_t i : slices) { ps.push_back(l->slices[i].p); ps.back().mute = mute; }
		m->commitEdit(l, setSliceParams(*l, slices, ps), mute ? "mute slice" : "unmute slice");
	}

	static void resetLoop(Spools* m, const std::shared_ptr<const Loop>& l, std::vector<size_t> slices) {
		std::vector<SliceParams> ps;
		for (size_t i : slices) { ps.push_back(l->slices[i].p); ps.back().loopStart = ps.back().loopEnd = 0; }
		m->commitEdit(l, setSliceParams(*l, slices, ps), "reset loop points");
	}

	bool onButton(const DisplayContext& ctx, Vec pos, const widget::Widget::ButtonEvent& e) override {
		Spools* m = ctx.module;
		if (m && !ctx.loop && e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT && !m->edit().loading) {
			chooseFile(m);
			return true;
		}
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
			else if (loadButton.contains(pos) && !m->cropView) chooseFile(m);
			else m->selected().clear();
			return true;
		}
		if (m->cropView) return e.button == GLFW_MOUSE_BUTTON_LEFT && cropButtonPress(ctx, pos);
		if (e.button == GLFW_MOUSE_BUTTON_MIDDLE) { drag = Drag::Scroll; scrollAnchor = pos.x; return true; }
		if (e.button != GLFW_MOUSE_BUTTON_LEFT) return false;

		if (pos.y >= kTabY && pos.y < kTabY + kTabH) {
			for (int i = 0; i < kSliceTabs; i++)
				if (tabRect(i).contains(pos)) m->sliceTab = i;
			return true;
		}
		if (pos.x < g.x0) return true;  // the gutter
		auto& sel = m->selected();
		const size_t at = sliceAt(l, size_t(g.frame(pos.x)));

		if (pos.y >= kStripT && pos.y < kStripB) {  // the strip: vertical drag edits the tab's value
			stripSlices = editTargets(m, at);
			stripBase.clear();
			for (size_t i : stripSlices) stripBase.push_back(l.slices[i].p);
			pressY = pos.y;
			drag = Drag::Strip;
			return true;
		}
		if (pos.y < g.top || pos.y >= g.bottom) { sel.clear(); return true; }

		// Loop-point handles of the selected slices, along the bottom of the lane.
		if (pos.y > g.bottom - kHandleBand)
			for (size_t i : sel) {
				if (i >= l.slices.size()) continue;
				const auto lp = effectiveLoop(l, i);
				for (bool end : {false, true})
					if (std::fabs(pos.x - g.x(end ? lp.end : lp.start)) <= kGrab * 1.5f) {
						drag = end ? Drag::LoopEnd : Drag::LoopStart;
						dragIndex = i;
						return true;
					}
			}
		if (size_t b = boundaryAt(g, l, pos.x)) { drag = Drag::Boundary; dragIndex = b; return true; }

		// Selection: click toggles; Shift/Ctrl adds to or removes from the selection.
		bool multi = APP->window->getMods() & (GLFW_MOD_SHIFT | RACK_MOD_CTRL);
		auto it = std::find(sel.begin(), sel.end(), at);
		bool was = it != sel.end();
		if (!multi) sel.clear();
		if (was && multi) sel.erase(it);
		else if (!was) { sel.push_back(at); std::sort(sel.begin(), sel.end()); }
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
			case Drag::LoopStart:
			case Drag::LoopEnd: {
				SliceParams p = l.slices[dragIndex].p;
				const double s0 = double(l.slices[dragIndex].start), len = (double(l.sliceEnd(dragIndex)) - s0) / sr;
				if (!p.hasLoopPoints()) {  // take over the automatic points first
					const auto lp = effectiveLoop(l, dragIndex);
					p.loopStart = float((lp.start - s0) / sr);
					p.loopEnd = float((lp.end - s0) / sr);
				}
				const double t = (f - s0) / sr;
				if (drag == Drag::LoopStart) p.loopStart = float(std::clamp(t, 0.0, double(p.loopEnd) - 0.002));
				else p.loopEnd = float(std::clamp(t, double(p.loopStart) + 0.002, len));
				dragResult = setSliceParams(l, {dragIndex}, {p});
				break;
			}
			case Drag::Strip: {
				const SliceTab t = tab(m);
				const float scale = (APP->window->getMods() & GLFW_MOD_SHIFT) ? 0.1f : 1.f;
				const float delta = (pressY - pos.y) * tabSpec(t).perPx * scale;
				std::vector<SliceParams> ps = stripBase;
				for (auto& p : ps) setTabValue(p, t, tabValue(p, t) + delta);
				dragResult = setSliceParams(l, stripSlices, ps);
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
		static const char* names[] = {"", "move slice", "move loop point", "move loop point", "edit slices"};
		if (ctx.module && dragResult && dragResult != dragBase && drag >= Drag::Boundary && drag <= Drag::Strip)
			ctx.module->commitEdit(dragBase, dragResult, names[int(drag)]);
		drag = Drag::None;
		dragBase = dragResult = nullptr;
	}

	// Lane: double-click splits; Ctrl-double-click on an edge merges. Strip: double-click resets the value.
	void onDoubleClick(const DisplayContext& ctx, Vec pos) override {
		Spools* m = ctx.module;
		if (!m || !ctx.loop || pos.y < kLaneT || m->cropView) return;
		const Loop& l = *ctx.loop;
		Geometry g(ctx, l);
		if (pos.x < g.x0) return;
		if (pos.y >= kStripT && pos.y < kStripB) {
			const auto slices = editTargets(m, sliceAt(l, size_t(g.frame(pos.x))));
			const SliceTab t = tab(m);
			std::vector<SliceParams> ps;
			for (size_t i : slices) { ps.push_back(l.slices[i].p); setTabValue(ps.back(), t, tabSpec(t).def); }
			m->commitEdit(ctx.loop, setSliceParams(l, slices, ps), "reset slices");
			return;
		}
		if (pos.y >= kLaneB) return;
		if (APP->window->getMods() & RACK_MOD_CTRL) {
			if (size_t b = boundaryAt(g, l, pos.x)) m->commitEdit(ctx.loop, removeSlice(l, b), "merge slices");
			return;
		}
		auto next = addSlice(l, snap(m, l, g.frame(pos.x)));
		if (next->slices.size() != l.slices.size()) m->commitEdit(ctx.loop, next, "split slice");
	}

	// M mutes or unmutes the selection, or the slice under the pointer.
	bool onKey(const DisplayContext& ctx, Vec pos, int key) override {
		Spools* m = ctx.module;
		if (!m || !ctx.loop || key != GLFW_KEY_M || m->cropView) return false;
		Geometry g(ctx, *ctx.loop);
		auto slices = m->selected();
		if (slices.empty()) {
			if (pos.y < kLaneT || pos.y >= kStripB || pos.x < g.x0) return false;
			slices = {sliceAt(*ctx.loop, size_t(g.frame(pos.x)))};
		}
		toggleMute(m, ctx.loop, slices);
		return true;
	}

	bool onContextMenu(const DisplayContext& ctx, Vec pos) override {
		Spools* m = ctx.module;
		if (!m || !ctx.loop || m->cropView || pos.y < kLaneT || pos.y >= kStripB) return false;
		Geometry g(ctx, *ctx.loop);
		if (pos.x < g.x0) return false;
		auto l = ctx.loop;
		const auto slices = editTargets(m, sliceAt(*l, size_t(g.frame(pos.x))));
		const bool muted = l->slices[slices[0]].p.mute;
		Menu* menu = createMenu();
		menu->addChild(createMenuLabel(slices.size() == 1 ? string::f("Slice %zu", slices[0] + 1) : string::f("%zu slices", slices.size())));
		menu->addChild(createMenuItem(muted ? "Unmute" : "Mute", "M", [=] { toggleMute(m, l, slices); }));
		menu->addChild(createMenuItem("Reset loop points", "", [=] { resetLoop(m, l, slices); }));
		return true;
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

	static void button(const DisplayContext& ctx, math::Rect r, const std::string& label, bool on) {
		NVGcontext* vg = ctx.vg;
		nvgBeginPath(vg);
		nvgRoundedRect(vg, r.pos.x, r.pos.y, r.size.x, r.size.y, 2);
		nvgFillColor(vg, on ? kOn : kTab);
		nvgFill(vg);
		ctx.text(r.pos.x + r.size.x / 2, r.pos.y + r.size.y / 2 + 4, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, 12, on ? kOnText : kDim, label);
	}

	// A coloured bar left of a lane, with its name written upwards.
	static void gutter(const DisplayContext& ctx, float y, float h, NVGcolor c, const char* label) {
		NVGcontext* vg = ctx.vg;
		nvgBeginPath(vg);
		nvgRoundedRect(vg, kPad, y, 3, h, 1.5f);
		nvgFillColor(vg, c);
		nvgFill(vg);
		if (!label) return;
		nvgSave(vg);
		nvgTranslate(vg, kPad + 11, y + h / 2);
		nvgRotate(vg, -float(M_PI) / 2);
		ctx.text(0, 4, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, 11, kDim, label);
		nvgRestore(vg);
	}

	void drawTabs(const DisplayContext& ctx) {
		const SliceTab t = tab(ctx.module);
		for (int i = 0; i < kSliceTabs; i++) button(ctx, tabRect(i), tabSpec(SliceTab(i)).name, int(t) == i);
	}

	// The rule under the header.
	static void drawFrame(const DisplayContext& ctx) {
		NVGcontext* vg = ctx.vg;
		nvgBeginPath(vg);
		nvgMoveTo(vg, kPad, kHeader + 0.5f);
		nvgLineTo(vg, ctx.area.size.x - kPad, kHeader + 0.5f);
		nvgStrokeColor(vg, withAlpha(kGrid, 0.8f));
		nvgStrokeWidth(vg, 1);
		nvgStroke(vg);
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
		item(string::f("%.1f%s BPM", module->currentBpm.load(), loop.bpmKnown ? "" : "?"), kReadout, kText);
		item(string::f("SLOT %d", module->editSlot + 1), kReadout, kText);
		const size_t n = loop.slices.size(), nsel = module->selected().size();
		if (nsel == 1) item(string::f("SLICE %zu", module->selected()[0] + 1), kReadout, kAccent);
		else if (nsel > 1) item(string::f("%zu SEL", nsel), kReadout, kAccent);
		else item(string::f("%zu SL", n), kReadout, kDim);
		static const char* badges[] = {"SIDECAR", nullptr, "AUTO", nullptr};
		const char* badge = loop.sliced == SliceSource::File ? (loop.origin == Origin::Rex ? "REX" : "ACID") : badges[int(loop.sliced)];
		if (badge) item(badge, kReadout, kDim);
		if (module->edit().sidecarReadOnly) item("RO", kReadout, kAccent);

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
		if (on) return;
		triangle(vg, end + 7, hy - 5, 4, 0, kDim);

		// LOAD, then the folder (relative to the browse root) and the file's place in it.
		loadButton = math::Rect(Vec(nameRight + 4, 4), Vec(40, 16));
		if (loadButton.pos.x + loadButton.size.x > clip) { loadButton = {}; return; }
		nvgBeginPath(vg);
		nvgRoundedRect(vg, loadButton.pos.x + 0.5f, loadButton.pos.y + 0.5f, loadButton.size.x - 1, loadButton.size.y - 1, 3);
		nvgFillColor(vg, kTab);
		nvgFill(vg);
		ctx.text(loadButton.pos.x + loadButton.size.x / 2, hy - 1, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, kBody, kText, "LOAD");
		const float fx = loadButton.pos.x + loadButton.size.x + 8;
		std::string where = folderLabel(module->edit().path, module->browseRootOrHome());
		const int at = module->folderIndex();
		if (at >= 0) where += string::f("  %d/%zu", at + 1, module->folderLoops.size());
		nvgSave(vg);
		nvgIntersectScissor(vg, fx, 0, std::max(0.f, clip + 16 - fx), kHeader);
		ctx.text(fx, hy, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE, kReadout, kDim, where);
		nvgRestore(vg);
	}

	void draw(const DisplayContext& ctx) override {
		NVGcontext* vg = ctx.vg;
		const float w = ctx.area.size.x, h = ctx.area.size.y;
		Spools* module = ctx.module;
		const auto& loop = ctx.loop;
		drawFrame(ctx);
		if (!loop) {
			std::string msg = !module ? "SPOOLS" : module->edit().loading ? "LOADING..." : "CLICK TO LOAD A SAMPLE";
			const float cx = (kPad + w - kPad) / 2;
			ctx.text(cx, h / 2 - 4, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, kTitle, kText, msg);
			if (module) {
				std::string err = module->getStatus();
				if (!err.empty()) ctx.text(cx, h / 2 + 16, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, kBody, kAccent, err);
			}
			return;
		}
		drawHeader(ctx);
		if (module->cropView) return drawCrop(ctx);
		drawTabs(ctx);
		drawLane(ctx);
		drawStrip(ctx);
	}

	void drawLane(const DisplayContext& ctx) {
		NVGcontext* vg = ctx.vg;
		Spools* module = ctx.module;
		const auto& loop = ctx.loop;
		const Audio& a = *loop->audio;
		const size_t n = loop->slices.size();
		const Geometry g(ctx, *loop);
		const float top = g.top, bottom = g.bottom, x0 = g.x0, x1 = g.x1;
		const float wTop = top + 13, mid = (wTop + bottom) / 2, amp = (bottom - wTop) / 2 - 1;  // the numbers sit above the wave
		auto frameX = [&](double f) { return g.x(f); };

		gutter(ctx, top, bottom - top, kOn, "LOOP");
		ctx.fillRect(x0, top, x1 - x0, bottom - top, kLane);
		nvgSave(vg);
		nvgIntersectScissor(vg, x0, top, x1 - x0, bottom - top);

		std::vector<bool> playing(n, false);
		for (int c = 0; c < module->activeChannels; c++) {
			const int s = module->playingSlice[c];
			if (s >= 0 && size_t(s) < n && module->playheads[c] >= 0.f) playing[size_t(s)] = true;
		}

		// Beat and bar grid at the loop's own tempo.
		const double framesPerBeat = a.sampleRate * 60.0 / loop->bpm;
		const int beatsPerBar = std::max(1, loop->meterNum * 4 / std::max(1, loop->meterDen));
		if (frameX(framesPerBeat) - frameX(0) >= 4)
			for (int b = 1; b * framesPerBeat < a.frames; b++)
				ctx.fillRect(std::round(frameX(b * framesPerBeat)), top, 1, bottom - top, withAlpha(kGrid, b % beatsPerBar ? 0.5f : 1.f));

		// Waveform columns, coloured by their spectrum or by slice (DESIGN §15.6); a playing slice glows.
		const bool spectral = module->waveColour == 0;
		const float hue = accentHue(module->accent);
		size_t si = 0;
		for (float x = std::max(x0, frameX(0)); x < std::min(x1, frameX(g.frames)); x += 1.f) {
			size_t f0 = size_t(g.frame(x)), f1 = std::max(f0 + 1, size_t(g.frame(x + 1)));
			while (si + 1 < n && loop->slices[si + 1].start <= f0) si++;
			float lo = 0, hi = 0;
			for (int c = 0; c < a.channels; c++) {
				auto pk = loop->mips->peak(c, f0, f1, a);
				lo = std::min(lo, pk.lo);
				hi = std::max(hi, pk.hi);
			}
			Rgb rgb = slicePalette(hue, si);
			if (spectral) {
				const auto e = loop->mips->energy(f0, f1);
				rgb = spectralColour(e.low, e.mid, e.high);
			}
			const float yt = mid - clamp(hi, -1.f, 1.f) * amp, yb = mid - clamp(lo, -1.f, 1.f) * amp;
			if (playing[si]) ctx.fillRect(x - 1, yt - 1, 3, yb - yt + 2, nvg(rgb, 0.25f));
			ctx.fillRect(x, yt, 1, std::max(1.f, yb - yt), nvg(rgb, playing[si] ? 1.f : 0.85f));
		}

		// Slice edges and numbers; muted slices are hatched with an M.
		for (size_t i = 0; i < n; i++) {
			const float x = frameX(double(loop->slices[i].start)), next = frameX(double(loop->sliceEnd(i)));
			if (next < x0 || x > x1) continue;
			if (loop->slices[i].p.mute) {
				ctx.fillRect(x, top, next - x, bottom - top, withAlpha(kLane, 0.72f));
				nvgSave(vg);
				nvgIntersectScissor(vg, x, top, next - x, bottom - top);
				nvgBeginPath(vg);
				for (float hx = x - (bottom - top); hx < next; hx += 5) {
					nvgMoveTo(vg, hx, bottom);
					nvgLineTo(vg, hx + (bottom - top), top);
				}
				nvgStrokeColor(vg, withAlpha(kText, 0.18f));
				nvgStrokeWidth(vg, 1.4f);
				nvgStroke(vg);
				nvgRestore(vg);
				if (next - x >= 12) ctx.text((x + next) / 2, mid + 5, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, 13, kText, "M");
			}
			ctx.fillRect(std::round(x), top, 1, bottom - top, kEdge);
			if (next - x >= 14) ctx.text(x + 3, top + 11, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE, 11, playing[i] ? kAccent : kText, string::f("%zu", i + 1));
		}

		// Selected slices: an outline with edge handles, and the tail's loop as a bracket along the bottom.
		for (size_t i : module->selected()) {
			if (i >= n) continue;
			const float xa = frameX(double(loop->slices[i].start)), xb = frameX(double(loop->sliceEnd(i)));
			nvgBeginPath(vg);
			nvgRect(vg, xa + 0.75f, top + 0.75f, xb - xa - 1.5f, bottom - top - 1.5f);
			nvgStrokeColor(vg, kText);
			nvgStrokeWidth(vg, 1.5f);
			nvgStroke(vg);
			const float hy = (top + bottom) / 2 - 7;
			if (i) ctx.fillRect(xa + 1, hy, 4, 14, kText);
			if (i + 1 < n) ctx.fillRect(xb - 5, hy, 4, 14, kText);
			const auto lp = effectiveLoop(*loop, i);
			const float la = frameX(lp.start), lb = frameX(lp.end);
			const bool own = loop->slices[i].p.hasLoopPoints();
			ctx.fillRect(la, bottom - 8, lb - la, 4, withAlpha(kAlt, own ? 1.f : 0.5f));
			nvgBeginPath(vg);
			for (float lx : {la, lb})
				for (float y = top + 13; y < bottom - 4; y += 4) {
					nvgMoveTo(vg, lx, y);
					nvgLineTo(vg, lx, std::min(y + 2, bottom - 4));
				}
			nvgStrokeColor(vg, kAlt);
			nvgStrokeWidth(vg, 1.2f);
			nvgStroke(vg);
			for (float lx : {la, lb}) ctx.fillRect(lx - 3, bottom - kHandleBand, 6, 6, kAlt);
		}

		// Playheads.
		for (int c = 0; c < module->activeChannels; c++) {
			const float pos = module->playheads[c];
			if (pos < 0 || module->playingSlice[c] < 0) continue;
			nvgBeginPath(vg);
			nvgMoveTo(vg, frameX(pos), top);
			nvgLineTo(vg, frameX(pos), bottom);
			glowStroke(vg, nvgRGB(0xff, 0xff, 0xff), 1.5f);
		}
		nvgRestore(vg);

		// Zoomed: a scroll bar along the top of the lane shows which part is visible.
		if (g.viewSpan < 1) {
			ctx.fillRect(x0, top - 3, x1 - x0, 2, kTab);
			ctx.fillRect(x0 + float(g.viewStart) * (x1 - x0), top - 3, float(g.viewSpan) * (x1 - x0), 2, kDim);
		}
	}

	// Each slice's value on the current tab, as a number and a bar.
	void drawStrip(const DisplayContext& ctx) {
		NVGcontext* vg = ctx.vg;
		Spools* module = ctx.module;
		const Loop& l = *ctx.loop;
		const Geometry g(ctx, l);
		const float top = kStripT, bottom = kStripB;
		const SliceTab t = tab(module);
		const TabSpec& spec = tabSpec(t);
		const bool signedBar = spec.min < 0;
		gutter(ctx, top, bottom - top, kOn, nullptr);
		ctx.fillRect(g.x0, top, g.x1 - g.x0, bottom - top, kLane);
		nvgSave(vg);
		nvgIntersectScissor(vg, g.x0, top, g.x1 - g.x0, bottom - top);
		const auto& sel = module->selected();
		nvgFontSize(vg, 11);
		for (size_t i = 0; i < l.slices.size(); i++) {
			const float xa = g.x(double(l.slices[i].start)), xb = g.x(double(l.sliceEnd(i))), cx = (xa + xb) / 2, wd = xb - xa - 6;
			if (xb < g.x0 || xa > g.x1) continue;
			if (std::find(sel.begin(), sel.end(), i) != sel.end()) ctx.fillRect(xa, top, xb - xa, bottom - top, kTab);
			ctx.fillRect(std::round(xa), top, 1, bottom - top, kGrid);
			const SliceParams& p = l.slices[i].p;
			const float v = tabValue(p, t), def = spec.def;
			if (wd > 2) {
				if (signedBar) {
					const float frac = v / std::max(spec.max, -spec.min) / 2;
					ctx.fillRect(frac > 0 ? cx : cx + frac * wd, bottom - 4, std::fabs(frac) * wd, 3, kAlt);
				}
				else if (t == SliceTab::Loop) {
					const float len = float(double(l.sliceEnd(i) - l.slices[i].start) / l.audio->sampleRate);
					if (v > 0) ctx.fillRect(xa + 3, bottom - 4, std::min(1.f, v / std::max(len, 1e-3f)) * wd, 3, kAlt);
				}
				else ctx.fillRect(xa + 3, bottom - 4, (v - spec.min) / (spec.max - spec.min) * wd, 3, v == def ? kGrid : kAlt);
			}
			const std::string s = tabLabel(p, t);
			if (nvgTextBounds(vg, 0, 0, s.c_str(), nullptr, nullptr) + 4 < xb - xa)
				ctx.text(cx, top + 12, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, 11, v == def ? kFaint : kText, s);
		}
		nvgRestore(vg);
	}
};

}

std::unique_ptr<Page> makeLoopPage() { return std::make_unique<LoopPage>(); }
