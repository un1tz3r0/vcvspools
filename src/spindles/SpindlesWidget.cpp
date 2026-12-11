#include "Spindles.hpp"
#include "Layout.hpp"

using namespace spindles::layout;

namespace {

struct SpindlesPanel : widget::Widget {
	SpindlesPanel() { box.size = Vec(kWidth, kHeight); }
	void draw(const DrawArgs& args) override {
		NVGcontext* vg = args.vg;
		const bool dark = settings::preferDarkPanels;
		nvgBeginPath(vg);
		nvgRect(vg, 0, 0, kWidth, kHeight);
		nvgFillColor(vg, dark ? nvgRGB(0x2a, 0x2c, 0x31) : nvgRGB(0xee, 0xee, 0xec));
		nvgFill(vg);
		std::shared_ptr<window::Font> font = APP->window->loadFont(asset::system("res/fonts/Nunito-Bold.ttf"));
		if (!font) return;
		nvgFontFaceId(vg, font->handle);
		nvgFontSize(vg, 17);
		nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_BASELINE);
		nvgFillColor(vg, dark ? nvgRGB(0xee, 0xf0, 0xf4) : nvgRGB(0x1c, 0x1c, 0x1e));
		nvgText(vg, 20, 22, "SPINDLES", nullptr);
	}
};

}

struct SpindlesWidget : ModuleWidget {
	SpindlesWidget(Spindles* module) {
		using S = Spindles;
		setModule(module);
		setPanel(new SpindlesPanel);
		addChild(createWidget<ThemedScrew>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ThemedScrew>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ThemedScrew>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ThemedScrew>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		const int sliceKnobs[4] = {S::VOLUME_PARAM, S::PITCH_PARAM, S::FILTER_PARAM, S::RES_PARAM};
		const int leftJacks[4] = {S::VOCT_INPUT, S::GATE_INPUT, S::CLOCK_INPUT, S::RESET_INPUT};
		for (int i = 0; i < 4; i++) {
			addParam(createParamCentered<RoundBlackKnob>(Vec(kSliceX[i], kKnobY), module, sliceKnobs[i]));
			addInput(createInputCentered<ThemedPJ301MPort>(Vec(kSliceX[i], kJackY), module, leftJacks[i]));
		}
		addParam(createLightParamCentered<VCVLightBezel<RedLight>>(Vec(kPlayX, kKnobY), module, S::PLAY_PARAM, S::PLAY_LIGHT));
		addInput(createInputCentered<ThemedPJ301MPort>(Vec(kPlayX, kJackY), module, S::RUN_INPUT));
		const int cvKnobs[4] = {S::PMOD_ATTEN_PARAM, S::START_ATTEN_PARAM, S::MULT_PARAM, S::LENGTH_PARAM};
		const int cvJacks[4] = {S::PMOD_INPUT, S::START_INPUT, S::MULT_INPUT, S::LENGTH_INPUT};
		for (int i = 0; i < 4; i++) {
			addParam(createParamCentered<Trimpot>(Vec(cvKnobX(i), kKnobY), module, cvKnobs[i]));
			addInput(createInputCentered<ThemedPJ301MPort>(Vec(cvKnobX(i), kJackY), module, cvJacks[i]));
		}
		addParam(createParamCentered<CKSS>(Vec(kMultSwitchX, kKnobY), module, S::MULT_MODE_PARAM));
		const int topOuts[3] = {S::CLOCK_OUTPUT, S::RESET_OUTPUT, S::RUN_OUTPUT};
		for (int i = 0; i < 3; i++) addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(outX(i), kKnobY), module, topOuts[i]));
		addParam(createParamCentered<CKSS>(Vec(sourceSwitchX(), kKnobY), module, S::SOURCE_PARAM));
		const int bottomOuts[4] = {S::L_OUTPUT, S::R_OUTPUT, S::SLICE_OUTPUT, S::TRIG_OUTPUT};
		for (int i = 0; i < 4; i++) addOutput(createOutputCentered<ThemedPJ301MPort>(Vec(outX(i), kJackY), module, bottomOuts[i]));
	}
};

Model* modelSpindles = createModel<Spindles, SpindlesWidget>("Spindles");
