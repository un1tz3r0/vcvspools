#include <osdialog.h>
#include "Spools.hpp"
#include "Display.hpp"
#include "Layout.hpp"
#include "Settings.hpp"

using namespace layout;

namespace {

struct Ink { NVGcolor text, sub; };
Ink ink() {
	return settings::preferDarkPanels ? Ink{nvgRGB(0xee, 0xf0, 0xf4), nvgRGB(0xa9, 0xad, 0xb8)} : Ink{nvgRGB(0x1c, 0x1c, 0x1e), nvgRGB(0x55, 0x57, 0x5c)};
}

std::shared_ptr<window::Font> panelFont() { return APP->window->loadFont(asset::system("res/fonts/Nunito-Bold.ttf")); }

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
	nvgFillPaint(vg, nvgBoxGradient(vg, x, y + 1.5f, w, h, r, blur * 2, nvgRGBAf(0, 0, 0, alpha), nvgRGBAf(0, 0, 0, 0)));
	nvgFill(vg);
}

// The panel, drawn in NanoVG: background, title, the display's shadow, column rules and the output box.
struct PanelBackground : widget::Widget {
	PanelBackground() { box.size = Vec(kWidth, kHeight); }
	void draw(const DrawArgs& args) override {
		NVGcontext* vg = args.vg;
		const bool dark = settings::preferDarkPanels;
		nvgBeginPath(vg);
		nvgRect(vg, 0, 0, kWidth, kHeight);
		nvgFillColor(vg, dark ? nvgRGB(0x2a, 0x2c, 0x31) : nvgRGB(0xee, 0xee, 0xec));
		nvgFill(vg);

		shadow(vg, kDisplayL, kDisplayT, kDisplayR - kDisplayL, kDisplayB - kDisplayT, 8, 2, dark ? 0.55f : 0.28f);
		shadow(vg, kOutBoxL, kOutBoxT, kOutBoxR - kOutBoxL, kOutBoxB - kOutBoxT, 7, 2, dark ? 0.55f : 0.28f);
		nvgBeginPath(vg);
		nvgRoundedRect(vg, kOutBoxL, kOutBoxT, kOutBoxR - kOutBoxL, kOutBoxB - kOutBoxT, 7);
		nvgFillColor(vg, dark ? nvgRGB(0x14, 0x15, 0x18) : nvgRGB(0x1a, 0x1a, 0x1c));
		nvgFill(vg);

		nvgBeginPath(vg);
		for (int i = 0; i < kColumns; i++) {
			nvgMoveTo(vg, columnX(i), kKnobY + kKnobRadius + 4);
			nvgLineTo(vg, columnX(i), kJackLabelY - 11);
		}
		nvgStrokeColor(vg, ink().sub);
		nvgStrokeWidth(vg, 0.8f);
		nvgStroke(vg);

		std::shared_ptr<window::Font> font = panelFont();
		if (!font) return;
		nvgFontFaceId(vg, font->handle);
		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
		nvgFontSize(vg, 18);
		nvgTextLetterSpacing(vg, 0.5f);
		nvgFillColor(vg, ink().text);
		nvgText(vg, 20, 24, "SPOOLS", nullptr);
		nvgTextAlign(vg, NVG_ALIGN_RIGHT | NVG_ALIGN_BASELINE);
		nvgFontSize(vg, 11);
		nvgTextLetterSpacing(vg, 0);
		nvgFillColor(vg, ink().sub);
		nvgText(vg, kWidth - 20, 24, "un1tz3r0", nullptr);
	}
};

struct Label { float x, y; const char* text; bool onDark = false; };

// Panel text drawn with NanoVG, so it stays crisp at any zoom.
struct PanelLabels : widget::TransparentWidget {
	std::vector<Label> labels;
	void draw(const DrawArgs& args) override {
		std::shared_ptr<window::Font> font = panelFont();
		if (!font) return;
		nvgFontFaceId(args.vg, font->handle);
		nvgFontSize(args.vg, 11.f);
		nvgTextLetterSpacing(args.vg, 0.3f);
		nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_BASELINE);
		for (auto& l : labels) {
			nvgFillColor(args.vg, l.onDark ? nvgRGB(0xf2, 0xf2, 0xf2) : ink().text);
			nvgText(args.vg, l.x, l.y, l.text, nullptr);
		}
	}
};

// The dotted line from PAT to INDEX: the normal that feeds the pattern's slice index back in. Hidden while
// INDEX is patched.
struct NormalLine : widget::TransparentWidget {
	Spools* module = nullptr;
	void draw(const DrawArgs& args) override {
		if (module && module->inputs[Spools::INDEX_INPUT].isConnected()) return;
		NVGcontext* vg = args.vg;
		const float h = spools::accentHue(module ? module->accent.load() : 0);
		const NVGcolor c = theme::nvg(settings::preferDarkPanels ? spools::hsl(h, 80, 66) : spools::hsl(h, 75, 42));
		const float x0 = outX(0) - kJackRadius - 2, x1 = kIndexX + kJackRadius + 2;
		nvgBeginPath(vg);
		for (float x = x0; x > x1 + 6; x -= 5.5f) {
			nvgMoveTo(vg, x, kKnobY);
			nvgLineTo(vg, std::max(x - 3, x1 + 6), kKnobY);
		}
		nvgStrokeColor(vg, c);
		nvgStrokeWidth(vg, 1.4f);
		nvgStroke(vg);
		nvgBeginPath(vg);
		nvgMoveTo(vg, x1, kKnobY);
		nvgLineTo(vg, x1 + 6, kKnobY - 3.5f);
		nvgLineTo(vg, x1 + 6, kKnobY + 3.5f);
		nvgClosePath(vg);
		nvgFillColor(vg, c);
		nvgFill(vg);
	}
};

// A white cap on a dark ribbed skirt, with the pointer on the skirt.
struct PanelKnob : app::Knob {
	PanelKnob() {
		minAngle = -0.83f * M_PI;
		maxAngle = 0.83f * M_PI;
		box.size = Vec(2 * kKnobRadius + 6, 2 * kKnobRadius + 6);
	}
	void draw(const DrawArgs& args) override {
		NVGcontext* vg = args.vg;
		const Vec c = box.size.div(2);
		const float r = kKnobRadius, rc = r * 0.66f;
		nvgBeginPath(vg);
		nvgCircle(vg, c.x, c.y + 1.5f, r + 2.5f);
		nvgFillPaint(vg, nvgRadialGradient(vg, c.x, c.y + 1.5f, r * 0.8f, r + 2.5f, nvgRGBAf(0, 0, 0, 0.45f), nvgRGBAf(0, 0, 0, 0)));
		nvgFill(vg);
		nvgBeginPath(vg);
		nvgCircle(vg, c.x, c.y, r);
		nvgFillPaint(vg, nvgLinearGradient(vg, 0, c.y - r, 0, c.y + r, nvgRGB(0x3b, 0x3b, 0x3e), nvgRGB(0x18, 0x18, 0x1a)));
		nvgFill(vg);
		nvgBeginPath(vg);
		for (int i = 0; i < 24; i++) {
			const float a = float(i) / 24 * 2 * float(M_PI);
			nvgMoveTo(vg, c.x + std::cos(a) * (r - 1), c.y + std::sin(a) * (r - 1));
			nvgLineTo(vg, c.x + std::cos(a) * (r - 3.2f), c.y + std::sin(a) * (r - 3.2f));
		}
		nvgStrokeColor(vg, nvgRGB(0x4a, 0x4a, 0x4e));
		nvgStrokeWidth(vg, 1);
		nvgStroke(vg);
		nvgBeginPath(vg);
		nvgCircle(vg, c.x, c.y, rc);
		nvgFillPaint(vg, nvgRadialGradient(vg, c.x - rc * 0.1f, c.y - rc * 0.24f, 0, rc * 1.4f, nvgRGB(0xff, 0xff, 0xff), nvgRGB(0xdc, 0xdc, 0xdc)));
		nvgFill(vg);
		ParamQuantity* q = getParamQuantity();
		const float a = minAngle + (q ? q->getScaledValue() : 0.5f) * (maxAngle - minAngle) - float(M_PI) / 2;
		nvgBeginPath(vg);
		nvgMoveTo(vg, c.x + std::cos(a) * r * 0.7f, c.y + std::sin(a) * r * 0.7f);
		nvgLineTo(vg, c.x + std::cos(a) * (r - 1.2f), c.y + std::sin(a) * (r - 1.2f));
		nvgStrokeColor(vg, nvgRGB(0xff, 0xff, 0xff));
		nvgStrokeWidth(vg, 2.4f);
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
	std::function<void(double)> set;
	double bpm = 0;
	void onAction(const ActionEvent& e) override {
		bpm = m->tapTempo.tap(system::getTime());
		if (bpm > 0) set(bpm);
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

// A BPM: typed, halved, doubled or tapped.
void bpmMenu(Menu* menu, Spools* m, std::string label, double bpm, std::function<void(double)> set) {
	menu->addChild(createMenuLabel(label));
	menu->addChild(new MenuTextField(string::f("%.2f", bpm), [=](const std::string& t) {
		char* end = nullptr;
		double v = std::strtod(t.c_str(), &end);
		if (end != t.c_str()) set(v);
	}));
	menu->addChild(createMenuItem("Halve", string::f("%.2f", bpm / 2), [=] { set(bpm / 2); }));
	menu->addChild(createMenuItem("Double", string::f("%.2f", bpm * 2), [=] { set(bpm * 2); }));
	TapItem* tap = createMenuItem<TapItem>("Tap tempo");
	tap->m = m;
	tap->set = set;
	menu->addChild(tap);
}

void tempoMenu(Menu* menu, Spools* m) {
	auto l = m->loop();
	if (!l) return;
	bpmMenu(menu, m, l->bpmKnown ? "Loop BPM" : "Loop BPM (estimated)", l->bpm, [=](double v) { m->setLoopBpm(v); });
}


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
		auto jack = [&](float x, float y, int id, bool out) {
			if (out) addOutput(createOutputCentered<PJ301MPort>(Vec(x, y), module, id));
			else addInput(createInputCentered<PJ301MPort>(Vec(x, y), module, id));
		};

		const struct { int knob, input; const char *knobLabel, *jackLabel; } cols[kColumns] = {
			{S::RATE_PARAM, S::CLOCK_INPUT, "RATE", "CLOCK"},
			{S::MULT_PARAM, S::RESET_INPUT, "MULT", "RESET"},
			{S::PATTERN_PARAM, S::SLOT_PATTERN_INPUT, "PATTERN", "SLT/PAT"},
			{S::STEP_LENGTH_PARAM, S::STEP_LENGTH_INPUT, "LENGTH", "LEN CV"},
			{S::PITCH_PARAM, S::VOCT_INPUT, "PITCH", "V/OCT"},
			{S::OFFSET_PARAM, S::OFFSET_INPUT, "OFFSET", "OFS CV"},
			{S::RATCHET_PARAM, S::RATCHET_INPUT, "RATCHET", "RAT CV"},
			{S::REPEAT_PARAM, S::REPEAT_INPUT, "REPEAT", "REP CV"},
		};
		for (int i = 0; i < kColumns; i++) {
			const float x = columnX(i);
			const Vec at(x, kKnobY);
			addParam(cols[i].knob == S::PITCH_PARAM ? createParamCentered<SliceKnob<PanelKnob>>(at, module, cols[i].knob)
				: createParamCentered<PanelKnob>(at, module, cols[i].knob));
			jack(x, kJackY, cols[i].input, false);
			labels->labels.push_back({x, kKnobLabelY, cols[i].knobLabel});
			labels->labels.push_back({x, kJackLabelY, cols[i].jackLabel});
		}
		jack(kIndexX, kKnobY, S::INDEX_INPUT, false);
		jack(kIndexX, kJackY, S::GATE_INPUT, false);
		labels->labels.push_back({kIndexX, kKnobLabelY, "INDEX"});
		labels->labels.push_back({kIndexX, kJackLabelY, "GATE"});

		auto* normal = new NormalLine;
		normal->module = module;
		normal->box.size = box.size;
		addChild(normal);

		const struct { int id; const char* label; } outs[2][4] = {
			{{S::PAT_OUTPUT, "PAT"}, {S::TRIG_OUTPUT, "TRIG"}, {S::CV_A_OUTPUT, "CV A"}, {S::CV_B_OUTPUT, "CV B"}},
			{{S::LEFT_OUTPUT, "L"}, {S::RIGHT_OUTPUT, "R"}, {S::SLICE_OUTPUT, "SLICE"}, {S::END_OUTPUT, "END"}},
		};
		for (int r = 0; r < 2; r++)
			for (int c = 0; c < 4; c++) {
				jack(outX(c), r ? kJackY : kKnobY, outs[r][c].id, true);
				labels->labels.push_back({outX(c), r ? kJackLabelY : kKnobLabelY, outs[r][c].label, true});
			}
		addChild(labels);
	}

	void step() override {
		if (auto* m = getModule<Spools>()) {
			m->followPlay();
			m->takeBrowse();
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
		if (m)
			menu->addChild(createSubmenuItem("Internal tempo", string::f("%.1f BPM", m->internalBpm.load()), [=](Menu* sub) {
				bpmMenu(sub, m, "BPM while CLOCK is unpatched", m->internalBpm, [=](double v) { m->internalBpm = clamp(float(v), 20.f, 400.f); });
			}));
		menu->addChild(new MenuSeparator);
		appendSettingsMenus(menu, m);
	}
};

Model* modelSpools = createModel<Spools, SpoolsWidget>("Spools");
