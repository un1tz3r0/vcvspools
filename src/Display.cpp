#include "Display.hpp"

using namespace theme;

SpoolsDisplay::SpoolsDisplay() : page(makeLoopPage()) {}

DisplayContext SpoolsDisplay::context(NVGcontext* vg) {
	DisplayContext c;
	c.module = module;
	c.loop = module ? module->loop() : nullptr;
	c.vg = vg;
	c.area = math::Rect(Vec(0, 0), box.size);
	return c;
}

void SpoolsDisplay::drawLayer(const DrawArgs& args, int layer) {
	if (layer != 1) return OpaqueWidget::drawLayer(args, layer);
	NVGcontext* vg = args.vg;
	theme::use(module ? module->accent.load() : 0);
	nvgBeginPath(vg);
	nvgRoundedRect(vg, 0, 0, box.size.x, box.size.y, 8);
	nvgFillColor(vg, kBg);
	nvgFill(vg);
	std::shared_ptr<window::Font> font = APP->window->loadFont(asset::system("res/fonts/ShareTechMono-Regular.ttf"));
	if (!font) return;
	nvgFontFaceId(vg, font->handle);
	nvgSave(vg);
	nvgScissor(vg, 0, 0, box.size.x, box.size.y);
	page->draw(context(vg));
	nvgRestore(vg);
}

void SpoolsDisplay::onButton(const ButtonEvent& e) {
	if (e.button == GLFW_MOUSE_BUTTON_RIGHT) {  // the page's own menu, else the module's
		if (e.action == GLFW_PRESS && page->onContextMenu(context(), e.pos)) e.consume(this);
		return;
	}
	if (e.action == GLFW_PRESS) dragPos = e.pos;
	e.consume(this);  // owning the press is what lets this widget receive the drag
	page->onButton(context(), e.pos, e);
}

void SpoolsDisplay::onDragStart(const DragStartEvent& e) {}  // dragPos was set by the press in onButton

void SpoolsDisplay::onDragMove(const DragMoveEvent& e) {
	dragPos = dragPos.plus(e.mouseDelta.div(getAbsoluteZoom()));
	page->onDragMove(context(), dragPos, e);
}

void SpoolsDisplay::onHoverScroll(const HoverScrollEvent& e) {
	if (page->onHoverScroll(context(), e.pos, e)) e.consume(this);
	else OpaqueWidget::onHoverScroll(e);
}

void SpoolsDisplay::onDragEnd(const DragEndEvent& e) { page->onDragEnd(context()); }

void SpoolsDisplay::onDoubleClick(const DoubleClickEvent& e) { page->onDoubleClick(context(), dragPos); }

void SpoolsDisplay::onHoverKey(const HoverKeyEvent& e) {
	if (e.action == GLFW_PRESS && (e.mods & RACK_MOD_MASK) == 0 && page->onKey(context(), e.pos, e.key)) e.consume(this);
	else OpaqueWidget::onHoverKey(e);
}
