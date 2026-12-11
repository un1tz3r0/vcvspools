#include "Screen.hpp"
#include "Layout.hpp"
#include "core/color.hpp"

namespace spindles::screen {

namespace {

NVGcolor nvg(spools::Rgb c, float a = 1) { return nvgRGBAf(c.r, c.g, c.b, a); }

// A text entry inside a menu: Enter applies it and closes the menu.
struct MenuTextField : ui::TextField {
	std::function<void(const std::string&)> apply;
	MenuTextField(std::string initial, std::function<void(const std::string&)> f) : apply(std::move(f)) {
		box.size.x = 140;
		text = std::move(initial);
		selectAll();
	}
	void onSelectKey(const SelectKeyEvent& e) override {
		if (e.action == GLFW_PRESS && (e.key == GLFW_KEY_ENTER || e.key == GLFW_KEY_KP_ENTER)) {
			apply(text);
			if (auto* overlay = getAncestorOfType<ui::MenuOverlay>()) overlay->requestDelete();
			e.consume(this);
		}
		if (!e.getTarget()) TextField::onSelectKey(e);
	}
};

constexpr float kArrow = 11;  // width of the ◂ ▸ click zones

}

const Palette& pal() {
	static const Palette p = [] {
		const spools::DisplayTheme t = spools::displayTheme(spools::accentHue(0));
		return Palette{nvg(t.bg), nvg(t.lane), nvg(t.grid), nvg(t.edge), nvg(t.ink), nvg(t.dim), nvg(t.faint), nvg(t.tab), nvg(t.on),
			nvg(t.onInk), nvg(t.alt), nvgRGB(0xff, 0x6a, 0x5a)};
	}();
	return p;
}

void Ctx::text(float x, float y, const std::string& s, NVGcolor c, float size, int align) const {
	nvgFontSize(vg, size);
	nvgTextAlign(vg, align | NVG_ALIGN_BASELINE);
	nvgFillColor(vg, c);
	nvgText(vg, x, y, s.c_str(), nullptr);
}

void Ctx::rect(float x, float y, float w, float h, NVGcolor c, float r) const {
	nvgBeginPath(vg);
	if (r > 0) nvgRoundedRect(vg, x, y, w, h, r);
	else nvgRect(vg, x, y, w, h);
	nvgFillColor(vg, c);
	nvgFill(vg);
}

void Ctx::outline(float x, float y, float w, float h, NVGcolor c, float width, float r, bool dashed) const {
	nvgStrokeColor(vg, c);
	nvgStrokeWidth(vg, width);
	if (!dashed) {
		nvgBeginPath(vg);
		nvgRoundedRect(vg, x, y, w, h, r);
		nvgStroke(vg);
		return;
	}
	nvgBeginPath(vg);
	auto dash = [&](float x0, float y0, float x1, float y1) {
		const float len = std::hypot(x1 - x0, y1 - y0);
		for (float t = 0; t < len; t += 4) {
			const float a = t / len, b = std::min(t + 2, len) / len;
			nvgMoveTo(vg, x0 + (x1 - x0) * a, y0 + (y1 - y0) * a);
			nvgLineTo(vg, x0 + (x1 - x0) * b, y0 + (y1 - y0) * b);
		}
	};
	dash(x, y, x + w, y);
	dash(x + w, y, x + w, y + h);
	dash(x + w, y + h, x, y + h);
	dash(x, y + h, x, y);
	nvgStroke(vg);
}

float Ctx::width(const std::string& s, float size) const {
	nvgFontSize(vg, size);
	return nvgTextBounds(vg, 0, 0, s.c_str(), nullptr, nullptr);
}

// ---- Spin ----

void Spin::draw(const Ctx& c) {
	const Palette& p = pal();
	const bool inl = labelW > 0;
	if (inl) c.text(r.pos.x, r.pos.y + 14, label, p.dim);
	else c.text(r.pos.x + 2, r.pos.y + 10, label, p.dim);
	const float x = r.pos.x + labelW, by = r.pos.y + (inl ? 1 : 13), w = r.size.x - labelW, h = 17;
	const bool sel = selected && selected(c), ro = !step;
	if (ro) c.outline(x + 0.5f, by + 0.5f, w - 1, h - 1, p.grid, 1, 3, true);
	else {
		c.rect(x, by, w, h, sel ? p.on : p.tab, 3);
		nvgBeginPath(c.vg);
		for (int d : {-1, 1}) {
			const float ax = d < 0 ? x + 5.5f : x + w - 5.5f;
			nvgMoveTo(c.vg, ax - d * 1.5f, by + 5);
			nvgLineTo(c.vg, ax + d * 1.5f, by + 8.5f);
			nvgLineTo(c.vg, ax - d * 1.5f, by + 12);
		}
		nvgStrokeColor(c.vg, sel ? p.onInk : p.faint);
		nvgStrokeWidth(c.vg, 1.5f);
		nvgStroke(c.vg);
	}
	if (!always && (!c.m || (!c.loaded() && !ro))) return;
	const std::string v = value ? value(c) : "";
	const NVGcolor ink = sel ? p.onInk : warn && warn(c) ? p.warn : changed && changed(c) ? p.alt : p.ink;
	const std::string extra = cv ? cv(c) : "";
	if (extra.empty()) c.text(x + w / 2, by + 13, v, ink, 13, NVG_ALIGN_CENTER);
	else {
		c.text(x + w / 2 - 3, by + 13, v, ink, 13, NVG_ALIGN_RIGHT);
		c.text(x + w / 2 + 3, by + 13, extra, p.alt, 13, NVG_ALIGN_LEFT);
	}
}

bool Spin::press(const Ctx& c, Vec pos, int button, int mods) {
	if (!step && !reset) return false;
	if (button == GLFW_MOUSE_BUTTON_RIGHT) {
		if (!reset) return false;
		ui::Menu* menu = createMenu();
		menu->addChild(createMenuLabel(label));
		menu->addChild(createMenuItem("Reset", "", [c, f = reset] { f(c); }));
		return true;
	}
	if (!step) return false;
	accum = 0;
	const bool fine = (mods & RACK_MOD_MASK) == GLFW_MOD_SHIFT;
	if (pos.x < r.pos.x + labelW) return false;
	if (pos.x < r.pos.x + labelW + kArrow) step(c, -1, fine);
	else if (pos.x > r.getRight() - kArrow) step(c, +1, fine);
	return true;
}

void Spin::drag(const Ctx& c, Vec, Vec d, int mods) {
	if (!step) return;
	const bool fine = (mods & RACK_MOD_MASK) == GLFW_MOD_SHIFT;
	accum -= d.y;
	const float unit = fine ? 14.f : 6.f;
	while (std::fabs(accum) >= unit) {
		const int dir = accum > 0 ? 1 : -1;
		accum -= dir * unit;
		step(c, dir, fine);
	}
}

bool Spin::scroll(const Ctx& c, Vec, float dy, int mods) {
	if (!step || dy == 0) return false;
	step(c, dy > 0 ? 1 : -1, (mods & RACK_MOD_MASK) == GLFW_MOD_SHIFT);
	return true;
}

void Spin::doubleClick(const Ctx& c, Vec pos) {
	if (!type || pos.x < r.pos.x + labelW + kArrow || pos.x > r.getRight() - kArrow) return;
	ui::Menu* menu = createMenu();
	menu->addChild(createMenuLabel(label));
	menu->addChild(new MenuTextField(value ? value(c) : "", [c, f = type](const std::string& s) { f(c, s); }));
	APP->event->setSelectedWidget(menu->children.back());
}

}

// ---- the widget ----

using namespace spindles::screen;

SpindlesScreen::SpindlesScreen() {
	box = spindles::layout::screen();
	const float w = box.size.x;
	header = makeHeader(math::Rect(Vec(8, 6), Vec(w - 16, 19)));
	main = makeLoopRows(29);
	main.push_back(makeWave(math::Rect(Vec(8, 95), Vec(w - 16, 80))));
	for (auto& e : makeSliceRows(176)) main.push_back(std::move(e));
	browser = makeBrowser(math::Rect(Vec(8, 29), Vec(w - 16, box.size.y - 31)));
}

Ctx SpindlesScreen::ctx(NVGcontext* vg) const {
	Ctx c;
	c.module = module;
	c.vg = vg;
	if (module) {
		c.m = module->model();
		c.slice = clamp(module->currentSlice.load(), 0, std::max(0, c.m->st.count() - 1));
	}
	return c;
}

const std::vector<std::unique_ptr<Element>>& SpindlesScreen::view() const {
	return module && module->browsing ? browser : main;
}

Element* SpindlesScreen::at(Vec p) const {
	if (header->r.contains(p)) return header.get();
	for (auto& e : view())
		if (e->r.contains(p)) return e.get();
	return nullptr;
}

void SpindlesScreen::drawLayer(const DrawArgs& args, int layer) {
	if (layer != 1) return OpaqueWidget::drawLayer(args, layer);
	NVGcontext* vg = args.vg;
	nvgBeginPath(vg);
	nvgRoundedRect(vg, 0, 0, box.size.x, box.size.y, 8);
	nvgFillColor(vg, pal().bg);
	nvgFill(vg);
	std::shared_ptr<window::Font> font = APP->window->loadFont(asset::system("res/fonts/ShareTechMono-Regular.ttf"));
	if (!font) return;
	nvgFontFaceId(vg, font->handle);
	nvgSave(vg);
	nvgScissor(vg, 0, 0, box.size.x, box.size.y);
	const Ctx c = ctx(vg);
	if (module)  // the module browser's preview shows the bare screen
	{
		header->draw(c);
		for (auto& e : view()) e->draw(c);
	}
	nvgRestore(vg);
}

void SpindlesScreen::onButton(const ButtonEvent& e) {
	if (e.action != GLFW_PRESS || !module) return;
	dragPos = e.pos;
	Element* el = at(e.pos);
	if (e.button == GLFW_MOUSE_BUTTON_LEFT) module->beginGesture();  // ends with the drag, so a drag undoes as one step
	if (el && el->press(ctx(), e.pos, e.button, e.mods)) {
		grabbed = e.button == GLFW_MOUSE_BUTTON_LEFT ? el : nullptr;
		e.consume(this);
	}
	else if (e.button == GLFW_MOUSE_BUTTON_LEFT) e.consume(this);
}

void SpindlesScreen::onDragMove(const DragMoveEvent& e) {
	const Vec d = e.mouseDelta.div(getAbsoluteZoom());
	dragPos = dragPos.plus(d);
	if (grabbed && module) grabbed->drag(ctx(), dragPos, d, APP->window->getMods());
}

void SpindlesScreen::onDragEnd(const DragEndEvent& e) {
	if (e.button != GLFW_MOUSE_BUTTON_LEFT || !module) return;
	if (grabbed) grabbed->release(ctx());
	grabbed = nullptr;
	module->endGesture();
}

void SpindlesScreen::onHoverScroll(const HoverScrollEvent& e) {
	Element* el = module ? at(e.pos) : nullptr;
	if (el && el->scroll(ctx(), e.pos, e.scrollDelta.y, APP->window->getMods())) e.consume(this);
	else OpaqueWidget::onHoverScroll(e);
}

void SpindlesScreen::onDoubleClick(const DoubleClickEvent&) {
	if (Element* el = module ? at(dragPos) : nullptr) el->doubleClick(ctx(), dragPos);
}
