#include <cmath>
#include "Page.hpp"
#include "core/edit.hpp"
#include "core/patternopts.hpp"

using namespace spools;
using namespace theme;

namespace {

// The OPTS tab (DESIGN §16.5), below the tab row: the shown pattern's settings in four columns, the operations
// at the right, and the step strip of clip chance, ratchet rate and repeat along the bottom.
constexpr float kTop = 53, kRowH = 16, kOpsW = 120, kStripT = 124, kStripRowH = 22, kStripX = 66;
constexpr int kRows = 4, kCols = 3;
constexpr double kDoubleClick = 0.35;  // s: a click opens its menu only once this passes without a second one

enum class Op { CopyTo, Clear, Reverse, RotateLeft, RotateRight, Shuffle, kCount };

struct OptsPage : Page {
	enum class Hit { None, Setting, Cell, Op };
	struct Target {
		Hit hit = Hit::None;
		int index = 0;  // Opt, ClipRow or Op
		int clip = 0;   // for a cell: index into the pattern's clips
	};
	Target press;
	std::shared_ptr<const Loop> base, result;
	float pressY = 0;
	bool moved = false;
	Opt menuFor = Opt::Grid;
	double menuAt = -1;  // when the pending setting menu was asked for, < 0 for none
	bool secondClick = false;  // the press under way completed a double-click: its release opens no menu

	static float colW(const DisplayContext& ctx) { return (ctx.area.size.x - 2 * kPad - kOpsW - 8) / kCols; }
	static math::Rect settingRect(const DisplayContext& ctx, int o) {
		return math::Rect(Vec(kPad + colW(ctx) * float(o / kRows), kTop + kRowH * float(o % kRows)), Vec(colW(ctx) - 8, kRowH - 2));
	}
	static math::Rect opRect(const DisplayContext& ctx, Op op) {
		const float x = ctx.area.size.x - kPad - kOpsW, half = (kOpsW - 4) / 2;
		switch (op) {
			case Op::CopyTo: return math::Rect(Vec(x, kTop), Vec(kOpsW, kRowH - 2));
			case Op::Clear: return math::Rect(Vec(x, kTop + kRowH), Vec(half, kRowH - 2));
			case Op::Reverse: return math::Rect(Vec(x + half + 4, kTop + kRowH), Vec(half, kRowH - 2));
			case Op::RotateLeft: return math::Rect(Vec(x, kTop + 2 * kRowH), Vec(22, kRowH - 2));
			case Op::RotateRight: return math::Rect(Vec(x + kOpsW - 22, kTop + 2 * kRowH), Vec(22, kRowH - 2));
			default: return math::Rect(Vec(x, kTop + 3 * kRowH), Vec(kOpsW, kRowH - 2));
		}
	}
	struct Strip {
		float x0 = kStripX, x1, w;
		int steps;
		Strip(const DisplayContext& ctx, const Pattern& p) : x1(ctx.area.size.x - kPad), steps(std::max(1, p.steps)) { w = (x1 - x0) / float(steps); }
		float x(int step) const { return x0 + w * float(step); }
		static float y(int row) { return kStripT + kStripRowH * float(row); }
	};

	static int shownIndex(Spools* m) { return m->shownPattern(); }
	static Pattern shown(const DisplayContext& ctx) { return ctx.loop->patterns[size_t(shownIndex(ctx.module))]; }

	Target hitTest(const DisplayContext& ctx, Vec pos) const {
		Target t;
		for (int o = 0; o < kOpts; o++)
			if (settingRect(ctx, o).contains(pos)) return {Hit::Setting, o};
		for (int op = 0; op < int(Op::kCount); op++)
			if (opRect(ctx, Op(op)).contains(pos)) return {Hit::Op, op};
		const Pattern p = shown(ctx);
		const Strip s(ctx, p);
		if (pos.x >= s.x0 && pos.x < s.x1 && pos.y >= kStripT && pos.y < Strip::y(kClipRows)) {
			const int step = int((pos.x - s.x0) / s.w);
			for (size_t i = 0; i < p.clips.size(); i++)
				if (p.clips[i].step == step) return {Hit::Cell, int((pos.y - kStripT) / kStripRowH), int(i)};
		}
		return t;
	}

	void commit(const DisplayContext& ctx, const Pattern& p, const char* name) {
		ctx.module->commitEdit(ctx.loop, setPattern(*ctx.loop, shownIndex(ctx.module), p), name);
	}

	// A copy of the shown pattern to any pattern of any filled slot, as one undo step in that slot.
	static void copyMenu(Spools* m, const Pattern& p) {
		Menu* menu = createMenu();
		menu->addChild(createMenuLabel("Copy this pattern to"));
		for (int s = 0; s < Spools::kSlots; s++) {
			auto target = m->slots[s].loop();
			if (!target) continue;
			const std::string name = string::f("Slot %d: ", s + 1) + system::getFilename(target->sourcePath);
			menu->addChild(createSubmenuItem(name, "", [=](Menu* sub) {
				for (int i = 0; i < kPatterns; i++) {
					const bool same = s == m->editSlot && i == m->shownPattern();
					sub->addChild(createMenuItem(string::f("Pattern %d", i + 1), target->patterns[size_t(i)].isDefault() ? "" : "has clips",
						[=] { m->commitEdit(target, setPattern(*target, i, p), "copy pattern", true, -1, -1, s); }, same));
				}
			}));
		}
	}

	void runOp(const DisplayContext& ctx, Op op) {
		Pattern p = shown(ctx);
		switch (op) {
			case Op::CopyTo: copyMenu(ctx.module, p); return;
			case Op::Clear: clearClips(p); commit(ctx, p, "clear pattern"); return;
			case Op::Reverse: reverseClips(p); commit(ctx, p, "reverse pattern"); return;
			case Op::RotateLeft: rotateClips(p, -1); commit(ctx, p, "rotate pattern"); return;
			case Op::RotateRight: rotateClips(p, 1); commit(ctx, p, "rotate pattern"); return;
			default: shuffleSlices(p, random::u32()); commit(ctx, p, "shuffle pattern"); return;
		}
	}

	void openMenu(const DisplayContext& ctx, Opt o) {
		Spools* m = ctx.module;
		auto l = ctx.loop;
		const int pi = shownIndex(m);
		const Pattern p = l->patterns[size_t(pi)];
		const int n = optCount(p, o), cur = optIndex(p, o);
		Menu* menu = createMenu();
		menu->addChild(createMenuLabel(optName(o)));
		auto add = [=](Menu* to, int i) {
			to->addChild(createCheckMenuItem(optLabel(p, o, i), i == optDefault(p, o) ? "default" : "", [=] { return i == cur; }, [=] {
				Pattern q = p;
				setOptIndex(q, o, i);
				m->commitEdit(l, setPattern(*l, pi, q), "pattern option");
			}));
		};
		constexpr int kPerMenu = 16;  // long lists split into submenus
		if (n <= kPerMenu + 8)
			for (int i = 0; i < n; i++) add(menu, i);
		else
			for (int a = 0; a < n; a += kPerMenu) {
				const int b = std::min(a + kPerMenu, n);
				menu->addChild(createSubmenuItem(optLabel(p, o, a) + " … " + optLabel(p, o, b - 1), cur >= a && cur < b ? CHECKMARK_STRING : "",
					[=](Menu* sub) { for (int i = a; i < b; i++) add(sub, i); }));
			}
	}

	bool onButton(const DisplayContext& ctx, Vec pos, const widget::Widget::ButtonEvent& e) override {
		if (e.button != GLFW_MOUSE_BUTTON_LEFT) return false;
		press = hitTest(ctx, pos);
		base = result = ctx.loop;
		pressY = pos.y;
		moved = false;
		if (press.hit == Hit::Op) runOp(ctx, Op(press.index));
		return true;
	}

	bool onDragMove(const DisplayContext& ctx, Vec pos, const widget::Widget::DragMoveEvent&) override {
		if (!base || (press.hit != Hit::Setting && press.hit != Hit::Cell)) return false;
		const float dy = pressY - pos.y;
		if (!moved && std::fabs(dy) < 3) return true;
		moved = true;
		Pattern p = base->patterns[size_t(shownIndex(ctx.module))];
		if (press.hit == Hit::Setting) {
			const Opt o = Opt(press.index);
			setOptIndex(p, o, optIndex(base->patterns[size_t(shownIndex(ctx.module))], o) + int(std::lround(dy / 6)));
		}
		else {
			if (size_t(press.clip) >= p.clips.size()) return true;
			const ClipRow r = ClipRow(press.index);
			Clip& c = p.clips[size_t(press.clip)];
			setClipRowIndex(c, r, clipRowIndex(c, r) + int(std::lround(dy / (r == ClipRow::Rate ? 10 : 5))));
		}
		result = setPattern(*base, shownIndex(ctx.module), p);
		ctx.module->publish(result);
		return true;
	}

	void onDragEnd(const DisplayContext& ctx) override {
		if (ctx.module && moved && result != base) ctx.module->commitEdit(base, result, press.hit == Hit::Cell ? "step value" : "pattern option");
		else if (!moved && press.hit == Hit::Setting && !secondClick) {  // a click: the menu, unless a double-click follows
			menuFor = Opt(press.index);
			menuAt = system::getTime();
		}
		base = result = nullptr;
		moved = secondClick = false;
	}

	void onDoubleClick(const DisplayContext& ctx, Vec pos) override {
		menuAt = -1;
		secondClick = true;
		const Target t = hitTest(ctx, pos);
		Pattern p = shown(ctx);
		if (t.hit == Hit::Setting) {
			setOptIndex(p, Opt(t.index), optDefault(p, Opt(t.index)));
			commit(ctx, p, "reset pattern option");
		}
		else if (t.hit == Hit::Cell) {
			Clip& c = p.clips[size_t(t.clip)];
			setClipRowIndex(c, ClipRow(t.index), clipRowIndex(Clip{}, ClipRow(t.index)));
			commit(ctx, p, "reset step value");
		}
	}

	bool onHoverScroll(const DisplayContext& ctx, Vec pos, const widget::Widget::HoverScrollEvent& e) override {
		const Target t = hitTest(ctx, pos);
		if (e.scrollDelta.y == 0 || (t.hit != Hit::Setting && t.hit != Hit::Cell)) return t.hit != Hit::None;
		const int d = e.scrollDelta.y > 0 ? 1 : -1;
		Pattern p = shown(ctx);
		if (t.hit == Hit::Setting) setOptIndex(p, Opt(t.index), optIndex(p, Opt(t.index)) + d);
		else {
			Clip& c = p.clips[size_t(t.clip)];
			setClipRowIndex(c, ClipRow(t.index), clipRowIndex(c, ClipRow(t.index)) + d);
		}
		commit(ctx, p, t.hit == Hit::Cell ? "step value" : "pattern option");
		return true;
	}

	static void box(const DisplayContext& ctx, math::Rect r, NVGcolor fill) {
		nvgBeginPath(ctx.vg);
		nvgRoundedRect(ctx.vg, r.pos.x, r.pos.y, r.size.x, r.size.y, 2);
		nvgFillColor(ctx.vg, fill);
		nvgFill(ctx.vg);
	}
	static void arrow(NVGcontext* vg, Vec c, int dir, NVGcolor col) {
		nvgBeginPath(vg);
		nvgMoveTo(vg, c.x - dir * 2.4f, c.y - 4);
		nvgLineTo(vg, c.x + dir * 3.2f, c.y);
		nvgLineTo(vg, c.x - dir * 2.4f, c.y + 4);
		nvgClosePath(vg);
		nvgFillColor(vg, col);
		nvgFill(vg);
	}

	void draw(const DisplayContext& ctx) override {
		if (menuAt >= 0 && system::getTime() - menuAt > kDoubleClick) {
			menuAt = -1;
			if (ctx.loop) openMenu(ctx, menuFor);
		}
		if (!ctx.loop) return;
		Spools* m = ctx.module;
		const Pattern p = shown(ctx);
		const bool dragging = base && moved;

		for (int o = 0; o < kOpts; o++) {
			const math::Rect r = settingRect(ctx, o);
			const int i = optIndex(p, Opt(o));
			const bool changed = i != optDefault(p, Opt(o)), active = dragging && press.hit == Hit::Setting && press.index == o;
			if (active) box(ctx, r, kTab);
			ctx.text(r.pos.x + 4, r.pos.y + 11, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE, 11, kDim, optName(Opt(o)));
			ctx.text(r.pos.x + r.size.x - 4, r.pos.y + 11, NVG_ALIGN_RIGHT | NVG_ALIGN_BASELINE, 12, changed ? kAlt : kText, optLabel(p, Opt(o), i));
		}

		static const char* names[] = {"COPY TO", "CLEAR", "REVERSE", "", "", "SHUFFLE"};
		for (int op = 0; op < int(Op::kCount); op++) {
			const math::Rect r = opRect(ctx, Op(op));
			box(ctx, r, kTab);
			if (Op(op) == Op::RotateLeft || Op(op) == Op::RotateRight)
				arrow(ctx.vg, r.getCenter(), Op(op) == Op::RotateLeft ? -1 : 1, kText);
			else ctx.text(r.getCenter().x, r.pos.y + 11, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, 11, kText, names[op]);
		}
		const math::Rect rl = opRect(ctx, Op::RotateLeft);
		ctx.text(ctx.area.size.x - kPad - kOpsW / 2, rl.pos.y + 11, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, 11, kDim, "ROTATE");

		// The step strip: a bar for each clip's value, its text where the step is wide enough; the playing step
		// is marked while this pattern plays.
		const Strip s(ctx, p);
		const bool playing = m->playSlot == m->editSlot && m->edit().pattern == shownIndex(m);
		for (int row = 0; row < kClipRows; row++) {
			const ClipRow r = ClipRow(row);
			const float y = Strip::y(row), h = kStripRowH - 3;
			ctx.text(kPad, y + 14, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE, 11, kDim, clipRowName(r));
			ctx.fillRect(s.x0, y, s.x1 - s.x0, h, kLane);
			for (int st = 1; st < s.steps; st++) ctx.fillRect(std::round(s.x(st)), y, 1, h, kGrid);
			for (size_t i = 0; i < p.clips.size(); i++) {
				const Clip& c = p.clips[i];
				const int v = clipRowIndex(c, r), n = clipRowCount(r);
				const float x = s.x(c.step) + 1, w = std::max(1.f, s.w - 2), frac = r == ClipRow::Chance ? v / float(n - 1) : (v + 1) / float(n);
				const bool active = dragging && press.hit == Hit::Cell && press.clip == int(i) && press.index == row;
				ctx.fillRect(x, y + h * (1 - frac), w, std::max(1.f, h * frac), active ? kOn : withAlpha(kOn, 0.55f));
				if (s.w >= 24) ctx.text(x + w / 2, y + 13, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE, 11, kText, clipRowLabel(r, v));
			}
		}
		if (playing) {
			const float x = s.x(m->playStep), y = Strip::y(0), h = Strip::y(kClipRows) - y - 3;
			nvgBeginPath(ctx.vg);
			nvgRect(ctx.vg, x + 0.5f, y - 0.5f, s.w - 1, h + 1);
			nvgStrokeColor(ctx.vg, kAccent);
			nvgStrokeWidth(ctx.vg, 1);
			nvgStroke(ctx.vg);
		}
	}

	static NVGcolor withAlpha(NVGcolor c, float a) { c.a = a; return c; }
};

}

std::unique_ptr<Page> makeOptsPage() { return std::make_unique<OptsPage>(); }
