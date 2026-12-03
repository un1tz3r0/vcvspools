#pragma once
#include "core/color.hpp"
#include <memory>
#include "Spools.hpp"

// Shared state for drawing and editing a display page (DESIGN §8). `area` is the page's rect in display px.
struct DisplayContext {
	Spools* module = nullptr;
	std::shared_ptr<const spools::Loop> loop;
	NVGcontext* vg = nullptr;  // null outside drawing
	math::Rect area;

	void text(float x, float y, int align, float size, NVGcolor c, const std::string& s) const {
		nvgFontSize(vg, size);
		nvgTextAlign(vg, align);
		nvgFillColor(vg, c);
		nvgText(vg, x, y, s.c_str(), nullptr);
	}
	void fillRect(float x, float y, float w, float h, NVGcolor c) const {
		nvgBeginPath(vg);
		nvgRect(vg, x, y, w, h);
		nvgFillColor(vg, c);
		nvgFill(vg);
	}
};

namespace theme {
// The display's colours (DESIGN §15.2). Set from the module's accent by use() before each draw.
inline NVGcolor kBg, kLane, kGrid, kEdge, kText, kDim, kFaint, kTab, kOn, kOnText, kAlt, kAccent, kWave, kWaveDim;
inline NVGcolor nvg(spools::Rgb c, float a = 1) { return nvgRGBAf(c.r, c.g, c.b, a); }
inline void use(int accent) {
	const spools::DisplayTheme t = spools::displayTheme(spools::accentHue(accent));
	kBg = nvg(t.bg); kLane = nvg(t.lane); kGrid = nvg(t.grid); kEdge = nvg(t.edge); kText = nvg(t.ink); kDim = nvg(t.dim);
	kFaint = nvg(t.faint); kTab = nvg(t.tab); kOn = nvg(t.on); kOnText = nvg(t.onInk); kAlt = nvg(t.alt); kAccent = nvg(t.accent);
	kWave = kDim;
	kWaveDim = nvg(t.edge);
}
constexpr float kPad = 8, kHeader = 24;
constexpr float kBody = 13, kReadout = 13, kTitle = 15;  // px; DESIGN §8 minimums are 11 and 13
}

struct Page {
	virtual ~Page() = default;
	virtual void draw(const DisplayContext& ctx) = 0;
	// Positions are relative to the page area. Return true when the event was used.
	virtual bool onButton(const DisplayContext&, Vec, const widget::Widget::ButtonEvent&) { return false; }
	virtual bool onDragMove(const DisplayContext&, Vec, const widget::Widget::DragMoveEvent&) { return false; }
	virtual bool onHoverScroll(const DisplayContext&, Vec, const widget::Widget::HoverScrollEvent&) { return false; }
	virtual void onDragEnd(const DisplayContext&) {}
	virtual void onDoubleClick(const DisplayContext&, Vec) {}
	virtual bool onKey(const DisplayContext&, Vec, int /*key*/) { return false; }  // while hovered
	virtual bool onContextMenu(const DisplayContext&, Vec) { return false; }       // right-click; false leaves the module menu
};

std::unique_ptr<Page> makeLoopPage();
std::unique_ptr<Page> makeOptsPage();  // the OPTS tab, drawn and run by the loop page
