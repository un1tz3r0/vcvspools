#include <osdialog.h>
#include "Spindles.hpp"
#include "Layout.hpp"
#include "Panel.hpp"
#include "Screen.hpp"

using namespace spindles::layout;

void spindles::screen::chooseFile(Spindles* m) {
	auto cur = m->model();
	std::string dir = cur->loaded ? system::getDirectory(cur->loaded->path) : "";
	osdialog_filters* filters = osdialog_filters_parse("Loops:wav,aif,aiff,aifc,w64,flac,mp3,ogg,rx2;All files:*");
	char* path = osdialog_file(OSDIALOG_OPEN, dir.empty() ? nullptr : dir.c_str(), nullptr, filters);
	osdialog_filters_free(filters);
	if (!path) return;
	m->load(path);
	std::free(path);
}

void spindles::screen::chooseExport(Spindles* m) {
	auto cur = m->model();
	if (!cur->loaded) return;
	std::string dir = system::getDirectory(cur->loaded->path), name = system::getStem(cur->loaded->path) + " (sliced).wav";
	osdialog_filters* filters = osdialog_filters_parse("WAV:wav");
	char* path = osdialog_file(OSDIALOG_SAVE, dir.c_str(), name.c_str(), filters);
	osdialog_filters_free(filters);
	if (!path) return;
	m->exportWav(path);
	std::free(path);
}

struct SpindlesWidget : ModuleWidget {
	SpindlesWidget(Spindles* module) {
		using S = Spindles;
		setModule(module);
		setPanel(new spindles::panel::Background);
		addChild(createWidget<ThemedScrew>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ThemedScrew>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ThemedScrew>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ThemedScrew>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		using namespace spindles::panel;
		auto* screen = new SpindlesScreen;
		screen->module = module;
		addChild(screen);

		const int sliceKnobs[4] = {S::VOLUME_PARAM, S::PITCH_PARAM, S::FILTER_PARAM, S::RES_PARAM};
		const int leftJacks[4] = {S::VOCT_INPUT, S::GATE_INPUT, S::CLOCK_INPUT, S::RESET_INPUT};
		for (int i = 0; i < 4; i++) {
			addParam(createParamCentered<BigKnob>(Vec(kSliceX[i], kKnobY), module, sliceKnobs[i]));
			addInput(createInputCentered<PJ301MPort>(Vec(kSliceX[i], kJackY), module, leftJacks[i]));
		}
		auto* play = createParamCentered<PlayButton>(Vec(kPlayX, kKnobY), module, S::PLAY_PARAM);
		play->lightId = S::PLAY_LIGHT;
		addParam(play);
		addInput(createInputCentered<PJ301MPort>(Vec(kPlayX, kJackY), module, S::RUN_INPUT));
		const int cvKnobs[4] = {S::PMOD_ATTEN_PARAM, S::START_ATTEN_PARAM, S::MULT_PARAM, S::LENGTH_PARAM};
		const int cvJacks[4] = {S::PMOD_INPUT, S::START_INPUT, S::MULT_INPUT, S::LENGTH_INPUT};
		for (int i = 0; i < 4; i++) {
			addParam(createParamCentered<SmallKnob>(Vec(cvKnobX(i), kKnobY), module, cvKnobs[i]));
			addInput(createInputCentered<PJ301MPort>(Vec(cvKnobX(i), kJackY), module, cvJacks[i]));
		}
		auto* multMode = createParam<Slide>(Vec(kMultSwitchX - 4.5f, kKnobY - 13), module, S::MULT_MODE_PARAM);
		multMode->labels[0] = "STEP";
		multMode->labels[1] = "CONT";
		addParam(multMode);
		const int topOuts[3] = {S::CLOCK_OUTPUT, S::RESET_OUTPUT, S::RUN_OUTPUT};
		for (int i = 0; i < 3; i++) addOutput(createOutputCentered<PJ301MPort>(Vec(outX(i), kKnobY), module, topOuts[i]));
		auto* source = createParam<Slide>(Vec(sourceSwitchX() - 4.5f, kKnobY - 13), module, S::SOURCE_PARAM);
		source->labels[0] = "LOOP";
		source->labels[1] = "THRU";
		source->onDark = true;
		addParam(source);
		const int bottomOuts[4] = {S::L_OUTPUT, S::R_OUTPUT, S::SLICE_OUTPUT, S::TRIG_OUTPUT};
		for (int i = 0; i < 4; i++) addOutput(createOutputCentered<PJ301MPort>(Vec(outX(i), kJackY), module, bottomOuts[i]));
	}

	void step() override {
		ModuleWidget::step();
		if (auto* m = getModule<Spindles>()) m->uiStep();
	}

	void appendContextMenu(Menu* menu) override {
		auto* m = getModule<Spindles>();
		if (!m) return;
		menu->addChild(new MenuSeparator);
		menu->addChild(createMenuItem("Load file…", "", [=] { spindles::screen::chooseFile(m); }));
		menu->addChild(createMenuItem("Export Acidized WAV…", "", [=] { spindles::screen::chooseExport(m); }, !m->model()->loaded));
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
