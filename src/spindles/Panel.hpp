#pragma once
#include "../plugin.hpp"

// Spindles' panel drawn in NanoVG (DESIGN §18.8): background, labels, output box and the custom controls.
namespace spindles::panel {

struct Background : widget::Widget {
	Background();
	void draw(const DrawArgs& args) override;
};

// A white cap on a dark ribbed skirt with the pointer on the skirt; radius 14 (big) or 10 (small).
struct Knob : app::Knob {
	float radius = 14;
	Knob();
	void setRadius(float r);
	void draw(const DrawArgs& args) override;
};
struct BigKnob : Knob { BigKnob() { setRadius(14); } };
struct SmallKnob : Knob { SmallKnob() { setRadius(10); } };

// A two-position vertical slide with its two labels to the right; the upper label is the value 1.
struct Slide : app::Switch {
	const char* labels[2] = {"", ""};
	bool onDark = false;
	Slide();
	void draw(const DrawArgs& args) override;
};

// The round PLAY button, lit while the transport runs.
struct PlayButton : app::Switch {
	int lightId = 0;
	PlayButton();
	void draw(const DrawArgs& args) override;
	void drawLayer(const DrawArgs& args, int layer) override;
};

}
