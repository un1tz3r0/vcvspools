#pragma once
#include "../plugin.hpp"

// Spindles: a single-loop player (DESIGN §18).
struct Spindles : Module {
	enum ParamId {
		VOLUME_PARAM, PITCH_PARAM, FILTER_PARAM, RES_PARAM,
		PLAY_PARAM,
		PMOD_ATTEN_PARAM, START_ATTEN_PARAM, MULT_PARAM, MULT_MODE_PARAM, LENGTH_PARAM,
		SOURCE_PARAM,
		PARAMS_LEN
	};
	enum InputId { VOCT_INPUT, GATE_INPUT, CLOCK_INPUT, RESET_INPUT, RUN_INPUT, PMOD_INPUT, START_INPUT, MULT_INPUT, LENGTH_INPUT, INPUTS_LEN };
	enum OutputId { CLOCK_OUTPUT, RESET_OUTPUT, RUN_OUTPUT, L_OUTPUT, R_OUTPUT, SLICE_OUTPUT, TRIG_OUTPUT, OUTPUTS_LEN };
	enum LightId { PLAY_LIGHT, LIGHTS_LEN };

	Spindles();
	void process(const ProcessArgs& args) override;
};
