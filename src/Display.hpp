#pragma once
#include <memory>
#include <vector>
#include "Page.hpp"

void chooseFile(Spools* module);  // the file chooser (LOAD)

// The module's LCD. Drawn on the light layer so it stays lit in a dimmed room.
struct SpoolsDisplay : widget::OpaqueWidget {
	Spools* module = nullptr;
	std::unique_ptr<Page> page;

	SpoolsDisplay();
	void drawLayer(const DrawArgs& args, int layer) override;
	void onButton(const ButtonEvent& e) override;
	void onDragStart(const DragStartEvent& e) override;
	void onDragMove(const DragMoveEvent& e) override;
	void onHoverScroll(const HoverScrollEvent& e) override;
	void onDragEnd(const DragEndEvent& e) override;
	void onDoubleClick(const DoubleClickEvent& e) override;
	void onHoverKey(const HoverKeyEvent& e) override;

private:
	Vec dragPos;
	DisplayContext context(NVGcontext* vg = nullptr);
};
