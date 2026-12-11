#include <osdialog.h>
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

	void step() override {
		ModuleWidget::step();
		if (auto* m = getModule<Spindles>()) m->uiStep();
	}

	void appendContextMenu(Menu* menu) override {
		auto* m = getModule<Spindles>();
		if (!m) return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Load file…", "", [=] {
			auto cur = m->model();
			std::string dir = cur->loaded ? system::getDirectory(cur->loaded->path) : "";
			osdialog_filters* filters = osdialog_filters_parse("Loops:wav,aif,aiff,flac,mp3,ogg,rx2");
			char* path = osdialog_file(OSDIALOG_OPEN, dir.empty() ? nullptr : dir.c_str(), nullptr, filters);
			osdialog_filters_free(filters);
			if (path) {
				m->load(path);
				std::free(path);
			}
		}));
		menu->addChild(createMenuItem("Export Acidized WAV…", "", [=] {
			auto cur = m->model();
			if (!cur->loaded) return;
			std::string dir = system::getDirectory(cur->loaded->path), name = system::getStem(cur->loaded->path) + " (sliced).wav";
			osdialog_filters* filters = osdialog_filters_parse("WAV:wav");
			char* path = osdialog_file(OSDIALOG_SAVE, dir.c_str(), name.c_str(), filters);
			osdialog_filters_free(filters);
			if (path) {
				m->exportWav(path);
				std::free(path);
			}
		}, !m->model()->loaded));
		menu->addChild(createMenuItem("Re-slice now", "", [=] {
			m->edit([](spindles::Model& n) {
				n.s.fileSlices = false;
				spindles::reslice(n);
			});
		}, !m->model()->loaded));
		menu->addChild(createIndexSubmenuItem("Clock input", {"1 PPQN", "2 PPQN", "4 PPQN (16ths)", "24 PPQN"},
			[=] { return m->ppqnIndex.load(); }, [=](size_t i) { m->ppqnIndex = int(i); }));
		menu->addChild(createBoolMenuItem("Save loop points (sidecar files)", "", [=] { return m->savePoints.load(); }, [=](bool v) { m->savePoints = v; }));
		menu->addChild(createBoolMenuItem("Reference file only (don't embed audio)", "", [=] { return m->referenceOnly.load(); },
			[=](bool v) { m->referenceOnly = v; }));
	}
};

Model* modelSpindles = createModel<Spindles, SpindlesWidget>("Spindles");
