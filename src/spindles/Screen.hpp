#pragma once
#include <functional>
#include <memory>
#include <vector>
#include "Spindles.hpp"

// Spindles' screen (DESIGN §18.9–18.10): one view with every setting, made of elements that draw themselves
// and take their own mouse events.
namespace spindles::screen {

using LoopModel = spindles::Model;

// What an element sees while drawing or handling an event.
struct Ctx {
	Spindles* module = nullptr;
	std::shared_ptr<const LoopModel> m;
	NVGcontext* vg = nullptr;
	int slice = 0;  // the current slice, clamped
	bool loaded() const { return m && m->loaded && m->st.count() > 0; }

	// Drawing, in the display's palette.
	void text(float x, float y, const std::string& s, NVGcolor c, float size = 11, int align = NVG_ALIGN_LEFT) const;
	void rect(float x, float y, float w, float h, NVGcolor c, float r = 0) const;
	void outline(float x, float y, float w, float h, NVGcolor c, float width = 1, float r = 0, bool dashed = false) const;
	float width(const std::string& s, float size = 11) const;
	// An undoable edit; edits during one mouse gesture undo together.
	void edit(const std::function<void(LoopModel&)>& f) const {
		module->beginGesture();
		module->edit(f);
		module->endGesture();
	}
};

// The display palette (DESIGN §15.2), shared with Spools.
struct Palette { NVGcolor bg, lane, grid, edge, ink, dim, faint, tab, on, onInk, alt, warn; };
const Palette& pal();

struct Element {
	math::Rect r;
	virtual ~Element() = default;
	virtual void draw(const Ctx&) = 0;
	// Positions are in screen px. Return true to take the event (a press taken here also gets the drag).
	virtual bool press(const Ctx&, Vec, int /*button*/, int /*mods*/) { return false; }
	virtual void drag(const Ctx&, Vec /*pos*/, Vec /*delta*/, int /*mods*/) {}
	virtual void release(const Ctx&) {}
	virtual bool scroll(const Ctx&, Vec, float /*dy*/, int /*mods*/) { return false; }
	virtual void doubleClick(const Ctx&, Vec) {}
};

// A labelled value: drag up/down, scroll, click ◂ ▸, double-click to type, right-click to reset (DESIGN §18.9).
struct Spin : Element {
	std::string label;
	std::function<std::string(const Ctx&)> value;
	std::function<std::string(const Ctx&)> cv;     // a CV's share, drawn in the second accent
	std::function<bool(const Ctx&)> changed;      // differs from its default
	std::function<bool(const Ctx&)> warn;         // out of range
	std::function<bool(const Ctx&)> selected;     // drawn lit
	std::function<void(const Ctx&, int dir, bool fine)> step;  // null = read-only
	std::function<void(const Ctx&, const std::string&)> type;
	std::function<void(const Ctx&)> reset;
	float labelW = 0;     // > 0: the label sits left of the box, this wide, instead of above it
	bool always = false;  // drawn with a value even when no loop is loaded
	float accum = 0;

	void draw(const Ctx& c) override;
	bool press(const Ctx& c, Vec p, int button, int mods) override;
	void drag(const Ctx& c, Vec p, Vec d, int mods) override;
	bool scroll(const Ctx& c, Vec p, float dy, int mods) override;
	void doubleClick(const Ctx& c, Vec p) override;
};

void chooseFile(Spindles* module);    // the system file dialog
void chooseExport(Spindles* module);  // the system save dialog, then an Acidized WAV export

// The element factories, one per part of the screen. Coordinates are screen px.
std::unique_ptr<Element> makeHeader(math::Rect r);
std::vector<std::unique_ptr<Element>> makeLoopRows(float y);
std::vector<std::unique_ptr<Element>> makeSliceRows(float y);
std::unique_ptr<Element> makeWave(math::Rect r);
std::vector<std::unique_ptr<Element>> makeBrowser(math::Rect r);  // the file browser, below the header

}

// The screen widget: dark, lit, and routing events to its elements.
struct SpindlesScreen : widget::OpaqueWidget {
	Spindles* module = nullptr;
	std::unique_ptr<spindles::screen::Element> header;
	std::vector<std::unique_ptr<spindles::screen::Element>> main, browser;  // below the header, one at a time
	spindles::screen::Element* grabbed = nullptr;
	Vec dragPos;

	SpindlesScreen();
	spindles::screen::Ctx ctx(NVGcontext* vg = nullptr) const;
	const std::vector<std::unique_ptr<spindles::screen::Element>>& view() const;
	spindles::screen::Element* at(Vec p) const;
	void drawLayer(const DrawArgs& args, int layer) override;
	void onButton(const ButtonEvent& e) override;
	void onDragStart(const DragStartEvent& e) override {}
	void onDragMove(const DragMoveEvent& e) override;
	void onDragEnd(const DragEndEvent& e) override;
	void onHoverScroll(const HoverScrollEvent& e) override;
	void onDoubleClick(const DoubleClickEvent& e) override;
};
