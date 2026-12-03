#include <osdialog.h>
#include "Spools.hpp"
#include "Display.hpp"
#include "Layout.hpp"
#include "Settings.hpp"

using namespace layout;

namespace {

NVGcolor ink() { return settings::preferDarkPanels ? nvgRGB(0xe8, 0xe8, 0xe8) : nvgRGB(0x2a, 0x2a, 0x2a); }

void circle(NVGcontext* vg, float x, float y, float r, NVGcolor c) {
	nvgBeginPath(vg);
	nvgCircle(vg, x, y, r);
	nvgFillColor(vg, c);
	nvgFill(vg);
}

// A soft drop shadow under a rounded rect.
void shadow(NVGcontext* vg, float x, float y, float w, float h, float r, float blur, float alpha) {
	nvgBeginPath(vg);
	nvgRect(vg, x - blur * 2, y - blur * 2 + 2, w + blur * 4, h + blur * 4);
	nvgFillPaint(vg, nvgBoxGradient(vg, x, y + 2, w, h, r, blur * 2, nvgRGBAf(0, 0, 0, alpha), nvgRGBAf(0, 0, 0, 0)));
	nvgFill(vg);
}

// The panel, drawn in NanoVG: background, title, LCD bezel, leader lines and the output box.
struct PanelBackground : widget::Widget {
	PanelBackground() { box.size = Vec(kWidth, kHeight); }
	void draw(const DrawArgs& args) override {
		NVGcontext* vg = args.vg;
		const bool dark = settings::preferDarkPanels;
		nvgBeginPath(vg);
		nvgRect(vg, 0, 0, kWidth, kHeight);
		nvgFillColor(vg, dark ? nvgRGB(0x2a, 0x2a, 0x2b) : nvgRGB(0xec, 0xeb, 0xe8));
		nvgFill(vg);
		nvgBeginPath(vg);
		nvgRect(vg, 0.5f, 0.5f, kWidth - 1, kHeight - 1);
		nvgStrokeColor(vg, dark ? nvgRGB(0x3a, 0x3a, 0x3b) : nvgRGB(0xcf, 0xce, 0xcb));
		nvgStrokeWidth(vg, 1);
		nvgStroke(vg);

		// Leader lines: selectors into the LCD's gutter, LCD values down to their knobs.
		nvgBeginPath(vg);
		for (int i = 0; i < kSelectors; i++) {
			nvgMoveTo(vg, kSelX + kSelRadius + 3, selY(i) + 2);
			nvgLineTo(vg, kLcdL, selY(i) + 2);
		}
		for (int i = 0; i < kKnobs; i++) {
			nvgMoveTo(vg, knobX(i), kLcdB);
			nvgLineTo(vg, knobX(i), kLeadEndY);
		}
		nvgStrokeColor(vg, dark ? nvgRGB(0x5a, 0x5a, 0x5c) : nvgRGB(0xa9, 0xa9, 0xa6));
		nvgStrokeWidth(vg, 1);
		nvgStroke(vg);

		shadow(vg, kLcdL, kLcdT, kLcdR - kLcdL, kLcdB - kLcdT, 8, 4, 0.45f);
		nvgBeginPath(vg);
		nvgRoundedRect(vg, kLcdL, kLcdT, kLcdR - kLcdL, kLcdB - kLcdT, 8);
		nvgFillColor(vg, nvgRGB(0x1b, 0x1b, 0x1d));
		nvgFill(vg);

		shadow(vg, kOutBoxL, kOutBoxT, kOutBoxR - kOutBoxL, kOutBoxB - kOutBoxT, 7, 3, 0.35f);
		nvgBeginPath(vg);
		nvgRoundedRect(vg, kOutBoxL, kOutBoxT, kOutBoxR - kOutBoxL, kOutBoxB - kOutBoxT, 7);
		nvgFillColor(vg, dark ? nvgRGB(0x1c, 0x1c, 0x1d) : nvgRGB(0x2b, 0x2b, 0x2d));
		nvgFill(vg);

		std::shared_ptr<window::Font> font = APP->window->loadFont(asset::system("res/fonts/Nunito-Bold.ttf"));
		if (!font) return;
		nvgFontFaceId(vg, font->handle);
		nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE);
		nvgFontSize(vg, 22);
		nvgFillColor(vg, ink());
		nvgText(vg, kWidth / 2, 27, "spools", nullptr);
		nvgFontSize(vg, 11);
		nvgFillColor(vg, dark ? nvgRGB(0x9a, 0x9a, 0x9a) : nvgRGB(0x7a, 0x7a, 0x78));
		nvgText(vg, kWidth / 2, kHeight - 6, "un1tz3r0", nullptr);
	}
};

struct Label { float x, y; const char* text; int align = NVG_ALIGN_CENTER; bool onDark = false; };

// Panel text drawn with NanoVG, so it stays crisp at any zoom.
struct PanelLabels : widget::TransparentWidget {
	std::vector<Label> labels;
	void draw(const DrawArgs& args) override {
		std::shared_ptr<window::Font> font = APP->window->loadFont(asset::system("res/fonts/Nunito-Bold.ttf"));
		if (!font) return;
		nvgFontFaceId(args.vg, font->handle);
		nvgFontSize(args.vg, 11.f);
		nvgTextLetterSpacing(args.vg, 0.3f);
		for (auto& l : labels) {
			nvgTextAlign(args.vg, l.align | NVG_ALIGN_BASELINE);
			nvgFillColor(args.vg, l.onDark ? nvgRGB(0xee, 0xee, 0xee) : ink());
			nvgText(args.vg, l.x, l.y, l.text, nullptr);
		}
	}
};

// A knob with a dark rim and a coloured cap, drawn in NanoVG like the author's other modules.
struct PastelKnob : app::Knob {
	NVGcolor cap = nvgRGB(0xe9, 0xe9, 0xe6);
	float radius = kKnobRadius;
	PastelKnob() {
		minAngle = -0.83f * M_PI;
		maxAngle = 0.83f * M_PI;
		setRadius(radius);
	}
	void setRadius(float r) {
		radius = r;
		box.size = Vec(2 * r + 6, 2 * r + 6);
	}
	void draw(const DrawArgs& args) override {
		NVGcontext* vg = args.vg;
		const Vec c = box.size.div(2);
		const float r = radius;
		nvgBeginPath(vg);
		nvgCircle(vg, c.x, c.y + 2, r + 3);
		nvgFillPaint(vg, nvgRadialGradient(vg, c.x, c.y + 2, r * 0.7f, r + 3, nvgRGBAf(0, 0, 0, 0.4f), nvgRGBAf(0, 0, 0, 0)));
		nvgFill(vg);
		circle(vg, c.x, c.y, r, nvgRGB(0x16, 0x16, 0x17));
		const float rc = r - std::max(2.5f, r * 0.2f);
		circle(vg, c.x, c.y, rc, cap);
		nvgBeginPath(vg);
		nvgCircle(vg, c.x, c.y, rc);
		nvgFillPaint(vg, nvgRadialGradient(vg, c.x - rc * 0.3f, c.y - rc * 0.35f, 0, rc, nvgRGBAf(1, 1, 1, 0.22f), nvgRGBAf(1, 1, 1, 0)));
		nvgFill(vg);
		ParamQuantity* q = getParamQuantity();
		const float a = minAngle + (q ? q->getScaledValue() : 0.5f) * (maxAngle - minAngle) - float(M_PI) / 2;
		nvgBeginPath(vg);
		nvgMoveTo(vg, c.x + std::cos(a) * rc * 0.3f, c.y + std::sin(a) * rc * 0.3f);
		nvgLineTo(vg, c.x + std::cos(a) * (rc - 1.5f), c.y + std::sin(a) * (rc - 1.5f));
		nvgStrokeColor(vg, nvgRGB(0x1b, 0x1b, 0x1c));
		nvgStrokeWidth(vg, r > 12 ? 2.4f : 2.f);
		nvgLineCap(vg, NVG_ROUND);
		nvgStroke(vg);
	}
};

// A knob that can edit the selected slices: Shift-click first sets them all to their mean, and a ring
// shows the spread of the selection's values.
template <class TBase>
struct SliceKnob : TBase {
	void onButton(const widget::Widget::ButtonEvent& e) override {
		auto* m = dynamic_cast<Spools*>(this->module);
		if (m && e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT && (e.mods & RACK_MOD_MASK) == GLFW_MOD_SHIFT)
			m->flattenSelection(this->paramId);
		TBase::onButton(e);
	}
	void drawLayer(const widget::Widget::DrawArgs& args, int layer) override {
		TBase::drawLayer(args, layer);
		auto* m = dynamic_cast<Spools*>(this->module);
		float lo, hi;
		if (layer != 1 || !m || !m->selectionSpread(this->paramId, lo, hi)) return;
		ParamQuantity* q = this->getParamQuantity();
		auto angle = [&](float v) {
			float t = (v - q->getMinValue()) / (q->getMaxValue() - q->getMinValue());
			return float(this->minAngle + t * (this->maxAngle - this->minAngle) - M_PI / 2);
		};
		const Vec c = this->box.size.div(2);
		nvgBeginPath(args.vg);
		nvgArc(args.vg, c.x, c.y, c.x + 2.5f, angle(lo), std::max(angle(hi), angle(lo) + 0.08f), NVG_CW);
		nvgStrokeColor(args.vg, nvgRGB(0xff, 0xc8, 0x57));
		nvgStrokeWidth(args.vg, 2.5f);
		nvgStroke(args.vg);
	}
};

bool editsSlices(int id) {
	for (int p : {Spools::PITCH_PARAM, Spools::DECAY_PARAM, Spools::VOLUME_PARAM, Spools::CUTOFF_PARAM, Spools::RES_PARAM})
		if (p == id) return true;
	return false;
}

void chooseFile(Spools* module) {
	auto l = module->loop();
	std::string dir = l && !l->sourcePath.empty() ? system::getDirectory(l->sourcePath) : "";
	osdialog_filters* filters = osdialog_filters_parse("Audio and loops:wav,aif,aiff,aifc,w64,flac,mp3,ogg,rx2,rex,rcy;All files:*");
	char* path = osdialog_file(OSDIALOG_OPEN, dir.empty() ? nullptr : dir.c_str(), nullptr, filters);
	osdialog_filters_free(filters);
	if (!path) return;
	module->load(path);
	std::free(path);
}

// A text entry inside a menu: Enter applies it and closes the menu.
struct MenuTextField : ui::TextField {
	std::function<void(const std::string&)> apply;
	MenuTextField(std::string initial, std::function<void(const std::string&)> f) : apply(std::move(f)) {
		box.size.x = 160;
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

// Stays open, so you can click along with the loop.
struct TapItem : ui::MenuItem {
	Spools* m;
	double bpm = 0;
	void onAction(const ActionEvent& e) override {
		bpm = m->tapTempo.tap(system::getTime());
		if (bpm > 0) m->setLoopBpm(bpm);
		e.context->consumed = false;
	}
	void step() override {
		rightText = bpm > 0 ? string::f("%.1f", bpm) : "click on each beat";
		MenuItem::step();
	}
};

void cropMenu(Menu* menu, Spools* m) {
	auto l = m->loop();
	if (!l) return;
	const double sr = l->source->sampleRate, bpm = l->bpm;
	menu->addChild(createIndexSubmenuItem("Units", {"Samples", "Seconds", "Beats"},
		[=] { return size_t(m->cropUnit); }, [=](size_t i) { m->cropUnit = spools::CropSpec::Unit(i); }));
	menu->addChild(createMenuLabel("Start (e.g. 1.5 s, 250 ms, 4 b, 2 bars)"));
	menu->addChild(new MenuTextField(spools::formatLength(l->crop.start, m->cropUnit, sr, bpm), [=](const std::string& t) {
		if (auto v = spools::parseLength(t, m->cropUnit, l->meterNum)) {
			size_t s = size_t(std::clamp(std::llround(v->frames(sr, bpm)), 0LL, (long long)l->source->frames - 1));
			m->setCrop({s, std::min(l->source->frames, s + l->crop.length())});
		}
	}));
	menu->addChild(createMenuLabel("Length (empty = to the end)"));
	menu->addChild(new MenuTextField(spools::formatLength(l->crop.length(), m->cropUnit, sr, bpm), [=](const std::string& t) {
		auto v = spools::parseLength(t, m->cropUnit, l->meterNum);
		size_t e = !v ? l->source->frames : l->crop.start + size_t(std::max(1LL, std::llround(v->frames(sr, bpm))));
		if (v || t.find_first_not_of(" ") == std::string::npos) m->setCrop({l->crop.start, std::min(e, l->source->frames)});
	}));
	menu->addChild(createMenuItem("Whole file", "", [=] { m->setCrop({0, l->source->frames}); }));
}

void tempoMenu(Menu* menu, Spools* m) {
	auto l = m->loop();
	if (!l) return;
	menu->addChild(createMenuLabel(l->bpmKnown ? "Loop BPM" : "Loop BPM (estimated)"));
	menu->addChild(new MenuTextField(string::f("%.2f", l->bpm), [=](const std::string& t) {
		char* end = nullptr;
		double v = std::strtod(t.c_str(), &end);
		if (end != t.c_str()) m->setLoopBpm(v);
	}));
	menu->addChild(createMenuItem("Halve", string::f("%.2f", l->bpm / 2), [=] { m->setLoopBpm(l->bpm / 2); }));
	menu->addChild(createMenuItem("Double", string::f("%.2f", l->bpm * 2), [=] { m->setLoopBpm(l->bpm * 2); }));
	TapItem* tap = createMenuItem<TapItem>("Tap tempo");
	tap->m = m;
	menu->addChild(tap);
}


}

struct SpoolsWidget : ModuleWidget {
	SpoolsWidget(Spools* module) {
		setModule(module);
		setPanel(new PanelBackground);
		addChild(createWidget<ThemedScrew>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ThemedScrew>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ThemedScrew>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ThemedScrew>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		auto* display = new SpoolsDisplay;
		display->module = module;
		display->box = screen();
		addChild(display);

		auto* labels = new PanelLabels;
		labels->box.size = box.size;
		using S = Spools;

		const int selectors[kSelectors] = {S::MODE_PARAM, S::TAIL_PARAM, S::DIRECTION_PARAM, S::SLICE_PARAM, S::FILTER_TYPE_PARAM};
		const char* selectorNames[kSelectors] = {"MODE", "TAIL", "DIR", "SLICE", "FILTER"};
		for (int i = 0; i < kSelectors; i++) {
			auto* k = createParamCentered<PastelKnob>(Vec(kSelX, selY(i)), module, selectors[i]);
			k->setRadius(kSelRadius);
			k->box.pos = Vec(kSelX, selY(i)).minus(k->box.size.div(2));
			addParam(k);
			labels->labels.push_back({kSelLabelX, selY(i) - 4, selectorNames[i], NVG_ALIGN_RIGHT});
		}

		struct Column { int param, att, input; const char* label; };
		const Column cols[kKnobs] = {
			{S::START_PARAM, S::START_ATT_PARAM, S::START_INPUT, "START"},
			{S::LENGTH_PARAM, S::LENGTH_ATT_PARAM, S::LENGTH_INPUT, "LENGTH"},
			{S::PITCH_PARAM, S::PITCH_ATT_PARAM, S::PITCH_INPUT, "PITCH"},
			{S::DECAY_PARAM, S::DECAY_ATT_PARAM, S::DECAY_INPUT, "DECAY"},
			{S::CUTOFF_PARAM, S::CUTOFF_ATT_PARAM, S::CUTOFF_INPUT, "CUTOFF"},
			{S::RES_PARAM, S::RES_ATT_PARAM, S::RES_INPUT, "RES"},
			{S::VOLUME_PARAM, S::VOLUME_ATT_PARAM, S::VOLUME_INPUT, "LEVEL"},
		};
		for (int i = 0; i < kKnobs; i++) {
			const Vec at(knobX(i), kKnobY);
			PastelKnob* k = editsSlices(cols[i].param) ? createParamCentered<SliceKnob<PastelKnob>>(at, module, cols[i].param)
				: createParamCentered<PastelKnob>(at, module, cols[i].param);
			k->cap = accent(i).cap;
			addParam(k);
			labels->labels.push_back({knobX(i), kKnobLabelY, cols[i].label});
			addParam(createParamCentered<Trimpot>(Vec(knobX(i) - 13, kCvY), module, cols[i].att));
			addInput(createInputCentered<ThemedPJ301MPort>(Vec(knobX(i) + 11, kCvY), module, cols[i].input));
		}

		const struct { int id; const char* label; Vec at; } ins[] = {
			{S::VOCT_INPUT, "V/OCT", Vec(40, 240)}, {S::GATE_INPUT, "GATE", Vec(40, 286)},
			{S::CLOCK_INPUT, "CLOCK", Vec(30, kBottomY)}, {S::RESET_INPUT, "RESET", Vec(74, kBottomY)}, {S::RUN_INPUT, "RUN", Vec(118, kBottomY)},
		};
		for (auto& in : ins) {
			addInput(createInputCentered<ThemedPJ301MPort>(in.at, module, in.id));
			labels->labels.push_back({in.at.x, in.at.y - 20, in.label});
		}
		const int outs[] = {S::LEFT_OUTPUT, S::RIGHT_OUTPUT, S::TRIG_OUTPUT, S::SLICE_OUTPUT, S::EOC_OUTPUT};
		const char* outLabels[] = {"L", "R", "TRIG", "SLICE", "EOC"};
		for (int i = 0; i < 5; i++) {
			const float x = kOutBoxL + 30 + (kOutBoxR - kOutBoxL - 60) / 4 * float(i);
			addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(x, kBottomY), module, outs[i]));
			labels->labels.push_back({x, kBottomLabelY, outLabels[i], NVG_ALIGN_CENTER, true});
		}
		addChild(labels);
	}

	void step() override {
		if (auto* m = getModule<Spools>()) {
			m->watchSliceSelector();
			m->flushHistory();
			m->syncSidecar();
			m->ensureFeatures();
			m->syncSelectionKnobs();
		}
		ModuleWidget::step();
	}

	void appendContextMenu(Menu* menu) override {
		auto* m = getModule<Spools>();
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Load sample…", "", [=] { chooseFile(m); }));
		if (m) menu->addChild(createMenuItem(string::f("Clear slot %d", m->editSlot + 1), "", [=] { m->clearSlot(m->editSlot); }, !m->loop()));
		menu->addChild(createSubmenuItem("Slice evenly", "", [=](Menu* sub) {
			for (int n : {1, 2, 4, 8, 16, 32, 64})
				sub->addChild(createMenuItem(string::f("%d slices", n), "", [=] { m->sliceEvenly(size_t(n)); }));
		}));
		menu->addChild(createSubmenuItem("Crop", "", [=](Menu* sub) { cropMenu(sub, m); }));
		menu->addChild(createSubmenuItem("Loop tempo", "", [=](Menu* sub) { tempoMenu(sub, m); }));
		menu->addChild(new MenuSeparator);
		appendSettingsMenus(menu, m);
	}
};

Model* modelSpools = createModel<Spools, SpoolsWidget>("Spools");
