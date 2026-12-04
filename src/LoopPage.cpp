#include <cmath>
#include <cstring>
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
constexpr float kRulerT = 130, kPatT = 145;    // step ruler, then the PATTERN lane down to the bottom margin
constexpr float kPatBtn = 18, kPatStep = 21;   // pattern buttons at the right of the tab row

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
math::Rect modeRect(int i) { return math::Rect(Vec(kPad + 42 * float(i), kTabY), Vec(40, kTabH)); }  // EDIT, PLAY
bool playView(const DisplayContext& ctx) { return ctx.module && ctx.module->displayPage == 1; }
bool optsView(const DisplayContext& ctx) { return ctx.module && !playView(ctx) && ctx.module->sliceTab == kSliceTabs; }

// PLAY grid (DESIGN §17.5): a row per slot, a column per pattern, under a row of PAT n labels.
constexpr float kGridT = kTabY + kTabH + 4, kGridHead = 13, kGridNameW = 112;
math::Rect cellRect(const DisplayContext& ctx, int slot, int pattern) {
	const float x0 = kPad + kGridNameW, w = (ctx.area.size.x - kPad - x0) / kPatterns;
	const float top = kGridT + kGridHead, h = (ctx.area.size.y - 4 - top) / Spools::kSlots;
	return math::Rect(Vec(x0 + w * float(pattern) + 1, top + h * float(slot) + 1), Vec(w - 2, h - 2));
}
math::Rect nameRect(const DisplayContext& ctx, int slot) {
	const math::Rect c = cellRect(ctx, slot, 0);
	return math::Rect(Vec(kPad, c.pos.y), Vec(kGridNameW - 4, c.size.y));
}

// The global START quantize in PLAY mode's tab row, in place of the slice tabs (DESIGN §17.5).
constexpr int kStartButtons = 7;
constexpr int kStartIndex[kStartButtons] = {kStartNow, 3, 5, 7, 8, 9, kStartPatternEnd};
const char* const kStartLabels[kStartButtons] = {"NOW", "1/16", "1/4", "BAR", "2 BARS", "4 BARS", "END"};
constexpr float kStartsX = kTabsX + 42;  // after the START label
math::Rect startRect(int i) {
	float x = kStartsX;
	auto width = [](int k) { return 12 + 6.5f * float(std::strlen(kStartLabels[k])); };
	for (int k = 0; k < i; k++) x += width(k) + 4;
	return math::Rect(Vec(x, kTabY), Vec(width(i), kTabH));
}

math::Rect patRect(const DisplayContext& ctx, int i) {
	return math::Rect(Vec(ctx.area.size.x - kPad - kPatStep * kPatterns + 3 + kPatStep * float(i), kTabY), Vec(kPatBtn, kTabH));
}
// SLOT 1–8 in the header, right above the pattern buttons (DESIGN §17.1).
math::Rect slotRect(const DisplayContext& ctx, int i) { return math::Rect(Vec(patRect(ctx, i).pos.x, 3), Vec(kPatBtn, kTabH)); }
constexpr float kSlotLabelW = 36;  // "SLOT" left of the slot buttons

// The PATTERN lane's step grid: whole bars, enough for the pattern (DESIGN §15.2).
struct Steps {
	float x0 = kLaneX, x1, top = kPatT, bottom;
	int shown;
	Steps(const DisplayContext& ctx, const Pattern& p) {
		x1 = ctx.area.size.x - kPad;
		bottom = ctx.area.size.y - 6;
		const int perBar = gridStepsPerBar(p.opt.grid);
		shown = std::min(Pattern::kMaxSteps, std::max(perBar, (p.steps + perBar - 1) / perBar * perBar));
	}
	float w() const { return (x1 - x0) / float(shown); }
	float x(double step) const { return x0 + float(step) * w(); }
	int at(float px) const { return int(std::floor((px - x0) / w())); }
};

// The loop a slice's tail plays: its own points, else the analysed or automatic ones (as the engine finds them).
SlicePlayer::LoopPoints effectiveLoop(const Loop& l, size_t i) {
	SlicePlayer::Span span;
	span.start = double(l.slices[i].start);
	span.end = double(l.sliceEnd(i));
	return loopPoints(l, i, span, VoiceParams(), TailMode::Loop);
}

struct LoopPage : Page {
	enum class Drag { None, Boundary, LoopStart, LoopEnd, Strip, Pick, Clip, End, Scroll, CropStart, CropEnd, CropMove };
	Drag drag = Drag::None;
	size_t dragIndex = 0;
	std::shared_ptr<const Loop> dragBase, dragResult;
	float scrollAnchor = 0, pressY = 0;
	std::vector<size_t> stripSlices;
	std::vector<SliceParams> stripBase;
	// Pattern drags: a slice picked up from the LOOP lane, a clip being moved or lengthened, or the end marker.
	int pickSlice = 0, clipStep = 0, clipMode = 0;  // clipMode: 0 undecided, 1 move, 2 length
	float clipLength = 1, stepW = 1;
	Vec pressPos;
	bool ghost = false, ghostDelete = false;
	int ghostStep = 0, ghostSlice = 0;
	int selSlot = -1, selPattern = -1, selStep = -1;  // the selected clip (DESIGN §17.4)
	float nameRight = 0;  // right edge of the file name and its dropdown arrow, as last drawn
	math::Rect loadButton;  // as last drawn; empty when there was no room
	std::unique_ptr<Page> opts = makeOptsPage();
	bool optsDrag = false;  // the press went to the OPTS page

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

	static math::Rect cropButton(const DisplayContext& ctx) { return math::Rect(Vec(slotRect(ctx, 0).pos.x - kSlotLabelW - 48, 4), Vec(40, 16)); }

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

	static Pattern shown(Spools* m, const Loop& l) { return l.patterns[size_t(m->shownPattern())]; }

	static double framesPerStep(const Loop& l, const Pattern& p) {
		const double stepBeats = double(l.meterNum * 4 / std::max(1, l.meterDen)) / gridStepsPerBar(p.opt.grid);
		return stepBeats * 60.0 / l.bpm * l.audio->sampleRate;
	}

	void selectClip(Spools* m, int step) {
		selSlot = m->editSlot;
		selPattern = m->shownPattern();
		selStep = step;
	}
	// The index of the selected clip in the shown pattern, or -1 when it is gone or another pattern is shown.
	int selectedClip(Spools* m, const Pattern& p) const {
		if (selStep < 0 || selSlot != m->editSlot || selPattern != m->shownPattern()) return -1;
		for (size_t k = 0; k < p.clips.size(); k++)
			if (p.clips[k].step == selStep) return int(k);
		return -1;
	}

	// PLAY mode below the header: the mode switch, START, PAT, and the grid. A cell queues its slot and pattern; an
	// empty slot's name loads a file into it, a filled one's queues the slot.
	bool playPress(const DisplayContext& ctx, Vec pos) {
		Spools* m = ctx.module;
		for (int i = 0; i < 2; i++)
			if (modeRect(i).contains(pos)) m->displayPage = i;
		for (int i = 0; i < kStartButtons; i++)
			if (startRect(i).contains(pos)) m->startAt = kStartIndex[i];
		for (int i = 0; i < kPatterns; i++)
			if (patRect(ctx, i).contains(pos)) m->queuePattern(i);
		for (int i = 0; i < Spools::kSlots; i++) {
			const Slot& s = m->slots[i];
			if (nameRect(ctx, i).contains(pos)) {
				if (s.filled) m->queueSlot(i);
				else if (!s.loading) {
					m->editSlot = i;
					chooseFile(m);
				}
			}
			for (int j = 0; j < kPatterns; j++)
				if (s.filled && cellRect(ctx, i, j).contains(pos)) {
					m->queueSlot(i);
					m->queuePattern(j);
					m->selected().clear();
				}
		}
		return true;
	}

	// The clip whose span covers `step`, as its index, or -1 before the first.
	static int clipIndexAt(const Pattern& p, int step) {
		int k = -1;
		for (size_t i = 0; i < p.clips.size() && p.clips[i].step <= step; i++) k = int(i);
		return k;
	}

	bool onButton(const DisplayContext& ctx, Vec pos, const widget::Widget::ButtonEvent& e) override {
		Spools* m = ctx.module;
		if (m && e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT)
			for (int i = 0; i < Spools::kSlots; i++)
				if (slotRect(ctx, i).contains(pos)) {
					m->queueSlot(i);
					m->selected().clear();
					return true;
				}
		if (m && playView(ctx) && pos.y >= kTabY && !(ctx.loop && m->cropView) && e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT)
			return playPress(ctx, pos);
		if (m && !ctx.loop && e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT) {
			if (pos.y >= kTabY && pos.y < kTabY + kTabH) {  // an empty slot: the mode switch still works
				for (int i = 0; i < 2; i++)
					if (modeRect(i).contains(pos)) m->displayPage = i;
			}
			else if (!m->edit().loading) chooseFile(m);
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
			for (int i = 0; i <= kSliceTabs; i++)
				if (tabRect(i).contains(pos)) {
					m->sliceTab = i;
					if (i == kSliceTabs) m->displayPage = 0;  // OPTS belongs to EDIT mode
				}
			for (int i = 0; i < kPatterns; i++)
				if (patRect(ctx, i).contains(pos)) m->queuePattern(i);
			for (int i = 0; i < 2; i++)
				if (modeRect(i).contains(pos)) {
					m->displayPage = i;
					if (i == 1 && m->sliceTab == kSliceTabs) m->sliceTab = 0;
				}
			return true;
		}
		if (optsView(ctx)) return optsDrag = opts->onButton(ctx, pos, e);
		pressPos = pos;
		if (pos.y >= kRulerT && pos.x >= kLaneX) {
			const Pattern p = shown(m, l);
			const Steps st(ctx, p);
			stepW = st.w();
			if (pos.y < kPatT) {  // the ruler: the end marker sets the pattern's length
				if (std::fabs(pos.x - st.x(p.steps)) <= 8) drag = Drag::End;
				return true;
			}
			const int k = clipIndexAt(p, st.at(pos.x));
			selStep = -1;
			if (k < 0 || st.at(pos.x) >= p.steps) return true;
			const Clip c = p.clips[size_t(k)];
			selectClip(m, c.step);
			clipStep = c.step;
			clipLength = c.length;
			clipMode = 0;
			drag = Drag::Clip;
			m->selected() = {size_t(c.slice)};
			return true;
		}
		if (pos.x < g.x0) return true;  // the gutter
		auto& sel = m->selected();
		const size_t at = sliceAt(l, size_t(g.frame(pos.x)));
		if (pos.y >= g.top && pos.y < g.bottom) selStep = -1;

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

		// Selection: click toggles; Shift/Ctrl adds to or removes from the selection. Dragging on down into the
		// PATTERN lane places the slice there.
		drag = Drag::Pick;
		pickSlice = int(at);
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
		if (optsDrag) return opts->onDragMove(ctx, pos, e);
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
			case Drag::Pick: {
				const Pattern base = shown(m, l);
				const Steps st(ctx, base);
				ghost = pos.y >= kPatT - 4 && !playView(ctx);
				ghostDelete = false;
				ghostStep = clamp(st.at(pos.x), 0, base.steps - 1);
				ghostSlice = pickSlice;
				if (!ghost) {
					if (dragResult != dragBase) m->publish(dragResult = dragBase);
					return true;
				}
				Pattern p = base;
				p.place(ghostStep, pickSlice);
				dragResult = setPattern(l, m->shownPattern(), p);
				break;
			}
			case Drag::Clip: {
				const Pattern base = shown(m, l);
				const Steps st(ctx, base);
				const Vec d = pos.minus(pressPos);
				if (!clipMode && std::max(std::fabs(d.x), std::fabs(d.y)) > 3) clipMode = std::fabs(d.x) >= std::fabs(d.y) ? 1 : 2;
				Pattern p = base;
				auto it = std::find_if(p.clips.begin(), p.clips.end(), [&](const Clip& c) { return c.step == clipStep; });
				if (it == p.clips.end() || !clipMode) return true;
				if (clipMode == 2) it->length = snapClipLength(clipLength * std::exp2(-d.y / 30.f));
				else {
					ghostDelete = pos.y < st.top - 10 || pos.y > st.bottom + 10;
					ghost = true;
					ghostSlice = it->slice;
					ghostStep = clamp(clipStep + int(std::round(d.x / stepW)), 0, base.steps - 1);
					if (ghostDelete) p.remove(clipStep);
					else p.move(clipStep, ghostStep);
					selStep = ghostDelete ? -1 : ghostStep;
				}
				dragResult = setPattern(l, m->shownPattern(), p);
				break;
			}
			case Drag::End: {
				Pattern p = shown(m, l);
				p.setSteps(clamp(int(std::round((pos.x - kLaneX) / stepW)), 1, Pattern::kMaxSteps));
				dragResult = setPattern(l, m->shownPattern(), p);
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
		if (optsDrag) {
			optsDrag = false;
			return opts->onDragEnd(ctx);
		}
		if (ctx.module && previewing && dragBase && (cropPreview.start != dragBase->crop.start || cropPreview.end != dragBase->crop.end))
			ctx.module->setCrop(cropPreview);
		previewing = false;
		static const char* names[] = {"", "move slice", "move loop point", "move loop point", "edit slices", "place clip",
			"edit clip", "set pattern length"};
		const char* name = drag == Drag::Clip && ghostDelete ? "delete clip" : drag == Drag::Clip && clipMode == 2 ? "clip length" : names[std::min(int(drag), 7)];
		if (ctx.module && dragResult && dragResult != dragBase && drag >= Drag::Boundary && drag <= Drag::End)
			ctx.module->commitEdit(dragBase, dragResult, name);
		ghost = ghostDelete = false;
		drag = Drag::None;
		dragBase = dragResult = nullptr;
	}

	// Lane: double-click splits; Ctrl-double-click on an edge merges. Strip: double-click resets the value.
	void onDoubleClick(const DisplayContext& ctx, Vec pos) override {
		Spools* m = ctx.module;
		if (!m || !ctx.loop || pos.y < kLaneT || m->cropView) return;
		if (optsView(ctx)) return opts->onDoubleClick(ctx, pos);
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
		if (!m || !ctx.loop || key != GLFW_KEY_M || m->cropView || optsView(ctx) || playView(ctx)) return false;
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
		if (!m || !ctx.loop || m->cropView || optsView(ctx) || playView(ctx) || pos.y < kLaneT || pos.y >= kStripB) return false;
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
		if (!m || !ctx.loop || e.scrollDelta.y == 0 || m->cropView || playView(ctx)) return false;
		if (optsView(ctx)) return pos.y >= kLaneT && opts->onHoverScroll(ctx, pos, e);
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
		Spools* m = ctx.module;
		const SliceTab t = tab(m);
		nvgBeginPath(ctx.vg);
		nvgRoundedRect(ctx.vg, kPad - 1.5f, kTabY - 1.5f, 85, kTabH + 3, 3);
		nvgStrokeColor(ctx.vg, kEdge);
		nvgStrokeWidth(ctx.vg, 1);
		nvgStroke(ctx.vg);
		button(ctx, modeRect(0), "EDIT", !playView(ctx));
		button(ctx, modeRect(1), "PLAY", playView(ctx));
		if (playView(ctx)) {
			ctx.text(kTabsX, kTabY + 13, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE, 12, kDim, "START");
			for (int i = 0; i < kStartButtons; i++) button(ctx, startRect(i), kStartLabels[i], m->startAt == kStartIndex[i]);
		}
		else {
			for (int i = 0; i < kSliceTabs; i++) button(ctx, tabRect(i), tabSpec(SliceTab(i)).name, int(t) == i && !optsView(ctx));
			button(ctx, tabRect(kSliceTabs), "OPTS", optsView(ctx));
		}
		const math::Rect s0 = slotRect(ctx, 0);
		ctx.text(s0.pos.x - 6, s0.pos.y + 13, NVG_ALIGN_RIGHT | NVG_ALIGN_BASELINE, 12, kDim, "SLOT");
		const bool slotQueued = m->queuedSlot >= 0;
		for (int i = 0; i < Spools::kSlots; i++)
			selector(ctx, slotRect(ctx, i), i, i == m->editSlot, i == m->queuedSlot, i == m->playSlot, m->slots[i].filled);
		const math::Rect r0 = patRect(ctx, 0);
		ctx.text(r0.pos.x - 6, kTabY + 13, NVG_ALIGN_RIGHT | NVG_ALIGN_BASELINE, 12, kDim, "PAT");
		const int cur = m->shownPattern(), playing = m->edit().pattern, queued = m->edit().queuedPattern;
		const bool slotStarting = slotQueued && m->editSlot == m->queuedSlot;
		for (int i = 0; i < kPatterns; i++) {
			const bool content = ctx.loop && !ctx.loop->patterns[size_t(i)].isDefault();
			selector(ctx, patRect(ctx, i), i, i == cur, i == queued || (slotStarting && i == cur), i == playing && !slotStarting, content);
		}
	}

	// A SLOT or PAT button: the shown one is filled, one with content is outlined, and the one still playing while
	// another is queued is outlined in the second accent. A queued one flashes between filled and that playing look
	// at 2 Hz until it starts (DESIGN §17.3).
	static void selector(const DisplayContext& ctx, const math::Rect& r, int i, bool shown, bool queued, bool playing, bool content) {
		const bool dark = queued && std::fmod(system::getTime(), 0.5) >= 0.25;
		button(ctx, r, string::f("%d", i + 1), shown && !dark);
		if (shown && !dark) return;
		if (!(dark || playing || content)) return;
		nvgBeginPath(ctx.vg);
		nvgRoundedRect(ctx.vg, r.pos.x + 0.5f, r.pos.y + 0.5f, r.size.x - 1, r.size.y - 1, 2);
		nvgStrokeColor(ctx.vg, dark || playing ? kAlt : kOn);
		nvgStrokeWidth(ctx.vg, 1);
		nvgStroke(ctx.vg);
	}

	// One waveform column over frames [f0, f1), coloured as the LOOP lane colours it.
	static void column(const DisplayContext& ctx, const Loop& l, size_t f0, size_t f1, size_t slice, float x, float mid, float amp, float alpha) {
		const Audio& a = *l.audio;
		float lo = 0, hi = 0;
		for (int c = 0; c < a.channels; c++) {
			auto pk = l.mips->peak(c, f0, f1, a);
			lo = std::min(lo, pk.lo);
			hi = std::max(hi, pk.hi);
		}
		Rgb rgb = slicePalette(accentHue(ctx.module->accent), slice);
		if (ctx.module->waveColour == 0) {
			const auto e = l.mips->energy(f0, f1);
			rgb = spectralColour(e.low, e.mid, e.high);
		}
		const float yt = mid - clamp(hi, -1.f, 1.f) * amp, yb = mid - clamp(lo, -1.f, 1.f) * amp;
		ctx.fillRect(x, yt, 1, std::max(1.f, yb - yt), nvg(rgb, alpha));
	}

	// What a clip plays, as waveform columns over [xa, xb): the loop from its slice on for `span` frames, wrapping.
	static void clipWave(const DisplayContext& ctx, const Loop& l, int slice, double span, float xa, float xb, float mid, float amp) {
		const double frames = double(l.audio->frames), from = double(l.slices[size_t(slice)].start), w = double(xb - xa);
		size_t si = size_t(slice);
		for (float x = xa; x < xb; x += 1.f) {
			const size_t f0 = size_t(std::fmod(from + double(x - xa) / w * span, frames));
			const size_t f1 = std::min(size_t(frames), f0 + std::max<size_t>(1, size_t(span / w)));
			while (si + 1 < l.slices.size() && l.slices[si + 1].start <= f0) si++;
			if (si > 0 && l.slices[si].start > f0) si = sliceAt(l, f0);
			column(ctx, l, f0, f1, si, x, mid, amp, l.slices[si].p.mute ? 0.25f : 0.8f);
		}
	}

	// The step ruler with the end marker, and the PATTERN lane: each clip shows the loop from its slice on to the
	// next clip, with its tail hatched past it.
	void drawPattern(const DisplayContext& ctx) {
		NVGcontext* vg = ctx.vg;
		Spools* m = ctx.module;
		const Loop& l = *ctx.loop;
		const int pi = m->shownPattern();
		const Pattern& p = l.patterns[size_t(pi)];
		const int perBar = gridStepsPerBar(p.opt.grid);
		const Steps st(ctx, p);
		const int perBeat = std::max(1, perBar / std::max(1, l.meterNum * 4 / std::max(1, l.meterDen)));

		for (int s = 0; s <= st.shown; s++) {
			const float x = std::round(st.x(s));
			const bool beat = s % perBeat == 0;
			ctx.fillRect(x, kRulerT + (beat ? 2 : 8), 1, beat ? 11 : 5, beat ? kEdge : kGrid);
			if (s < st.shown && (beat || st.w() >= 18))
				ctx.text(x + 3, kRulerT + 10, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE, 11, beat ? kText : kDim, string::f("%d", s + 1));
		}
		{  // end marker
			const float ex = st.x(p.steps);
			nvgBeginPath(vg);
			nvgMoveTo(vg, ex, kRulerT + 13);
			nvgLineTo(vg, ex - 5, kRulerT + 3);
			nvgLineTo(vg, ex + 5, kRulerT + 3);
			nvgClosePath(vg);
			nvgFillColor(vg, kAlt);
			nvgFill(vg);
		}

		gutter(ctx, st.top, st.bottom - st.top, kAlt, string::f("PAT %d", pi + 1).c_str());
		ctx.fillRect(st.x0, st.top, st.x1 - st.x0, st.bottom - st.top, kLane);
		nvgSave(vg);
		nvgIntersectScissor(vg, st.x0, st.top, st.x1 - st.x0, st.bottom - st.top);
		for (int s = 0; s <= st.shown; s++) ctx.fillRect(std::round(st.x(s)), st.top, 1, st.bottom - st.top, s % perBeat ? kGrid : withAlpha(kEdge, 0.6f));
		if (p.steps < st.shown) ctx.fillRect(st.x(p.steps), st.top, st.x1 - st.x(p.steps), st.bottom - st.top, withAlpha(kBg, 0.6f));

		const double perStep = framesPerStep(l, p);
		const int sel = selectedClip(m, p);
		const float wTop = st.top + 13, mid = (wTop + st.bottom - 2) / 2, amp = (st.bottom - 2 - wTop) / 2;
		for (size_t k = 0; k < p.clips.size(); k++) {
			const Clip& c = p.clips[k];
			const int gap = p.gapAfter(k);
			const float xa = st.x(c.step), xb = st.x(c.step + gap);
			if (size_t(c.slice) >= l.slices.size()) continue;
			clipWave(ctx, l, c.slice, gap * perStep, xa + 2, xb - 2, mid, amp);
			nvgBeginPath(vg);
			nvgRoundedRect(vg, xa + 1, st.top + 1, xb - xa - 2, st.bottom - st.top - 2, 2);
			nvgStrokeColor(vg, int(k) == sel ? kText : kEdge);
			nvgStrokeWidth(vg, int(k) == sel ? 2.f : 1.3f);
			nvgStroke(vg);
			std::string label = string::f("S%d", c.slice + 1);
			if (c.length != 1) label += string::f(" ×%g", double(c.length));
			ctx.text(xa + 4, st.top + 11, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE, 11, kText, label);
			const float length = c.length * float(m->params[Spools::STEP_LENGTH_PARAM].getValue());
			if (length > 1) {  // the tail rings on past the next clip
				const float tx1 = std::min(st.x(c.step + gap * length), st.x1);
				ctx.fillRect(xb, st.bottom - 15, tx1 - xb, 13, withAlpha(kAlt, 0.18f));
				nvgBeginPath(vg);
				nvgRect(vg, xb + 0.5f, st.bottom - 14.5f, tx1 - xb - 1, 12);
				nvgStrokeColor(vg, kAlt);
				nvgStrokeWidth(vg, 1);
				nvgStroke(vg);
				if (tx1 - xb > 24) ctx.text(xb + 3, st.bottom - 5, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE, 11, kAlt, "tail");
			}
		}

		// The playhead, when this is the pattern playing.
		if (m->editSlot == m->playSlot && pi == m->edit().pattern) {
			const float x = st.x(double(m->playStep) + double(m->playFrac));
			nvgBeginPath(vg);
			nvgMoveTo(vg, x, st.top);
			nvgLineTo(vg, x, st.bottom);
			glowStroke(vg, nvgRGB(0xff, 0xff, 0xff), 1.5f);
		}

		// A slice or clip being dragged: a dashed outline where it will land.
		if (ghost) {
			const float gx = st.x(ghostStep), gw = st.w();
			nvgBeginPath(vg);
			nvgRoundedRect(vg, gx + 1, st.top + 6, std::max(gw - 2, 14.f), st.bottom - st.top - 12, 2);
			nvgFillColor(vg, withAlpha(ghostDelete ? kAccent : kText, 0.14f));
			nvgFill(vg);
			nvgStrokeColor(vg, ghostDelete ? kAccent : kText);
			nvgStrokeWidth(vg, 1.2f);
			nvgStroke(vg);
			ctx.text(gx + std::max(gw, 16.f) / 2, (st.top + st.bottom) / 2 + 4, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, 11,
				ghostDelete ? kAccent : kText, ghostDelete ? "×" : string::f("S%d", ghostSlice + 1));
		}
		nvgRestore(vg);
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
			if (playView(ctx)) {
				drawTabs(ctx);
				return drawGrid(ctx);
			}
			std::string msg = !module ? "SPOOLS" : module->edit().loading ? "LOADING..." : "CLICK TO LOAD A SAMPLE";
			const float cx = (kPad + w - kPad) / 2;
			const float my = h / 2 - 4;
			if (module) msg = string::f("SLOT %d: ", module->editSlot + 1) + msg;
			ctx.text(cx, my, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, kTitle, kText, msg);
			if (module) {
				std::string err = module->getStatus();
				if (!err.empty()) ctx.text(cx, my + 20, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE, kBody, kAccent, err);
			}
			if (module) drawTabs(ctx);
			return;
		}
		drawHeader(ctx);
		if (module->cropView) return drawCrop(ctx);
		drawTabs(ctx);
		if (optsView(ctx)) return opts->draw(ctx);
		if (playView(ctx)) return drawGrid(ctx);
		drawLane(ctx);
		drawStrip(ctx);
		drawPattern(ctx);
	}

	// The PLAY grid (DESIGN §17.5): each cell previews what its pattern plays, an empty pattern is a dot and an empty
	// slot's row is blank. The playing cell is outlined in the accent with its playhead; a queued cell flashes into
	// that look at 2 Hz until it starts, outlined in the second accent between flashes.
	void drawGrid(const DisplayContext& ctx) {
		NVGcontext* vg = ctx.vg;
		Spools* m = ctx.module;
		const int playSlot = m->playSlot, playPat = m->slots[playSlot].pattern;
		int qSlot = m->queuedSlot, qPat = qSlot >= 0 ? m->slots[qSlot].pattern.load() : -1;
		if (qSlot < 0 && m->slots[playSlot].queuedPattern >= 0) {
			qSlot = playSlot;
			qPat = m->slots[playSlot].queuedPattern;
		}
		const bool flash = std::fmod(system::getTime(), 0.5) < 0.25;
		for (int j = 0; j < kPatterns; j++) {
			const math::Rect c = cellRect(ctx, 0, j);
			ctx.text(c.pos.x + c.size.x / 2, kGridT + 10, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, 11, kDim, string::f("PAT %d", j + 1));
		}
		for (int i = 0; i < Spools::kSlots; i++) {
			Slot& s = m->slots[i];
			const auto l = s.filled ? s.loop() : nullptr;
			const math::Rect n = nameRect(ctx, i);
			if (i == m->editSlot) ctx.fillRect(n.pos.x, n.pos.y + 2, 2, n.size.y - 4, kOn);
			const std::string name = l ? system::getStem(l->sourcePath.empty() ? s.path : l->sourcePath) : s.loading ? "loading..." : "empty";
			nvgSave(vg);
			nvgIntersectScissor(vg, n.pos.x, n.pos.y, n.size.x, n.size.y);
			ctx.text(n.pos.x + 6, n.pos.y + n.size.y - 3, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE, 12, l ? kText : kDim, string::f("%d %s", i + 1, name.c_str()));
			nvgRestore(vg);
			for (int j = 0; j < kPatterns; j++) {
				const math::Rect r = cellRect(ctx, i, j);
				const bool playing = i == playSlot && j == playPat, queued = i == qSlot && j == qPat, lit = playing || (queued && flash);
				nvgBeginPath(vg);
				nvgRoundedRect(vg, r.pos.x, r.pos.y, r.size.x, r.size.y, 2);
				nvgFillColor(vg, kLane);
				nvgFill(vg);
				if (lit) ctx.fillRect(r.pos.x, r.pos.y, r.size.x, r.size.y, withAlpha(kOn, 0.22f));
				const Pattern* p = l ? &l->patterns[size_t(j)] : nullptr;
				const float x0 = r.pos.x + 2, stepW = p ? (r.size.x - 4) / float(std::max(1, p->steps)) : 0, mid = r.pos.y + r.size.y / 2;
				if (p && p->isDefault()) ctx.fillRect(r.pos.x + r.size.x / 2 - 1, mid - 1, 2, 2, kDim);
				else if (p) {
					const double perStep = framesPerStep(*l, *p);
					for (size_t k = 0; k < p->clips.size(); k++) {
						const Clip& c = p->clips[k];
						const int gap = p->gapAfter(k);
						if (size_t(c.slice) < l->slices.size())
							clipWave(ctx, *l, c.slice, gap * perStep, x0 + stepW * float(c.step), x0 + stepW * float(c.step + gap), mid, r.size.y / 2 - 2);
					}
				}
				if (playing && p) ctx.fillRect(x0 + stepW * (float(m->playStep) + m->playFrac), r.pos.y + 1, 1.3f, r.size.y - 2, nvgRGB(0xff, 0xff, 0xff));
				if (!(lit || queued)) continue;
				nvgBeginPath(vg);
				nvgRoundedRect(vg, r.pos.x + 0.75f, r.pos.y + 0.75f, r.size.x - 1.5f, r.size.y - 1.5f, 2);
				nvgStrokeColor(vg, lit ? kOn : kAlt);
				nvgStrokeWidth(vg, 1.6f);
				nvgStroke(vg);
			}
		}
	}

	// The stretch of loop the selected clip plays (DESIGN §17.4): from its slice for its span of steps, wrapping
	// round the loop's end, tinted and outlined in the second accent and labelled with its steps.
	void drawClipRegion(const DisplayContext& ctx, const Geometry& g) {
		const Loop& l = *ctx.loop;
		const Pattern& p = l.patterns[size_t(ctx.module->shownPattern())];
		const int k = selectedClip(ctx.module, p);
		if (k < 0 || size_t(p.clips[size_t(k)].slice) >= l.slices.size()) return;
		const Clip& c = p.clips[size_t(k)];
		const int gap = p.gapAfter(size_t(k));
		const double frames = double(l.audio->frames), from = double(l.slices[size_t(c.slice)].start);
		const double to = from + std::min(frames, gap * framesPerStep(l, p));
		const auto region = [&](double a, double b) {
			const float xa = g.x(a), xb = g.x(b);
			ctx.fillRect(xa, g.top, xb - xa, g.bottom - g.top, withAlpha(kAlt, 0.16f));
			nvgBeginPath(ctx.vg);
			nvgRect(ctx.vg, xa + 0.75f, g.top + 0.75f, xb - xa - 1.5f, g.bottom - g.top - 1.5f);
			nvgStrokeColor(ctx.vg, kAlt);
			nvgStrokeWidth(ctx.vg, 1.5f);
			nvgStroke(ctx.vg);
		};
		region(from, std::min(to, frames));
		if (to > frames) region(0, to - frames);
		const std::string label = gap > 1 ? string::f("STEP %d-%d", c.step + 1, c.step + gap) : string::f("STEP %d", c.step + 1);
		ctx.text(g.x(from) + 4, g.bottom - 5, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE, 11, kAlt, label);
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

		drawClipRegion(ctx, g);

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
				ctx.text(cx, top + 12, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, 11, v == def ? kDim : kText, s);
		}
		nvgRestore(vg);
	}
};

}

std::unique_ptr<Page> makeLoopPage() { return std::make_unique<LoopPage>(); }
