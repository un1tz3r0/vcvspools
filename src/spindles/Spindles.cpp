#include "Spindles.hpp"

Spindles::Spindles() {
	config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
	configParam(VOLUME_PARAM, -60.f, 6.f, 0.f, "Slice volume", " dB");
	configParam(PITCH_PARAM, -24.f, 24.f, 0.f, "Slice pitch", " st");
	configParam(FILTER_PARAM, -1.f, 1.f, 0.f, "Slice filter (− low-pass, + high-pass)");
	configParam(RES_PARAM, 0.f, 1.f, 0.f, "Slice resonance", "%", 0.f, 100.f);
	configButton(PLAY_PARAM, "Play");
	configParam(PMOD_ATTEN_PARAM, -1.f, 1.f, 1.f, "Pitch mod amount", "%", 0.f, 100.f);
	configParam(START_ATTEN_PARAM, -1.f, 1.f, 1.f, "Start CV amount", "%", 0.f, 100.f);
	configParam(MULT_PARAM, -2.f, 2.f, 0.f, "Clock multiplier", "×", 2.f);
	configSwitch(MULT_MODE_PARAM, 0.f, 1.f, 1.f, "Multiplier mode", {"Continuous", "Steps"});
	configParam(LENGTH_PARAM, 1.f, 64.f, 8.f, "Length", " slots")->snapEnabled = true;
	configSwitch(SOURCE_PARAM, 0.f, 1.f, 1.f, "Clock/reset/run outputs", {"Through", "Loop"});
	configInput(VOCT_INPUT, "V/oct slot offset");
	configInput(GATE_INPUT, "Gate/trigger");
	configInput(CLOCK_INPUT, "Clock");
	configInput(RESET_INPUT, "Reset");
	configInput(RUN_INPUT, "Run");
	configInput(PMOD_INPUT, "Pitch mod (1 V/oct)");
	configInput(START_INPUT, "Start slot offset (1/12 V per slot)");
	configInput(MULT_INPUT, "Clock multiplier");
	configInput(LENGTH_INPUT, "Length (1/12 V per slot)");
	configOutput(CLOCK_OUTPUT, "Clock");
	configOutput(RESET_OUTPUT, "Reset");
	configOutput(RUN_OUTPUT, "Run");
	configOutput(L_OUTPUT, "Left");
	configOutput(R_OUTPUT, "Right");
	configOutput(SLICE_OUTPUT, "Playing slice (1/12 V per slice)");
	configOutput(TRIG_OUTPUT, "Slice start trigger");
}

void Spindles::process(const ProcessArgs&) {}
