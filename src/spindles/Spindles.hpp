#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include "../plugin.hpp"
#include "Browser.hpp"
#include "Model.hpp"
#include "core/exchange.hpp"
#include "core/worker.hpp"
#include "core/spindles/clock.hpp"
#include "core/spindles/files.hpp"
#include "core/spindles/voice.hpp"
#include "core/spindles/walker.hpp"

// Spindles: a single-loop player (DESIGN §18).
struct Spindles : Module {
	// Ids are saved in patches: append only.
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

	static constexpr int kPpqnChoices[4] = {1, 2, 4, 24};
	static constexpr double kMaxEmbedSeconds = 5 * 60;

	Spindles();
	~Spindles() override;
	void process(const ProcessArgs& args) override;
	void onReset() override;
	json_t* dataToJson() override;
	void dataFromJson(json_t* root) override;
	void onSave(const SaveEvent& e) override;

	// ---- UI thread ----
	std::shared_ptr<const spindles::Model> model() { return exchange.latest(); }
	// Loads a file on the worker; its sidecar wins over its own slices and the grid (DESIGN §18.11).
	void load(const std::string& path);
	// Applies `f` to a copy of the current model and publishes it. Re-slices or re-crops on the worker when the
	// settings that decide the slices or the crop changed.
	void edit(const std::function<void(spindles::Model&)>& f);
	void setCurrentSlice(int slice);
	// Undo: edits between begin and end (nested calls count once) become one history step.
	void beginGesture();
	void endGesture();
	void restore(std::shared_ptr<const spindles::Model> m);  // publishes a model from the history
	void exportWav(const std::string& path);
	void uiStep();  // called from the widget's step(): knobs <-> current slice, FOLLOW, sidecar writes

	// Settings that live outside the model.
	std::atomic<int> ppqnIndex{2};
	std::atomic<bool> follow{false}, savePoints{false}, referenceOnly{false};
	std::atomic<int> currentSlice{0};
	std::atomic<bool> loading{false}, sidecarReadOnly{false};
	std::string error;  // last load error, under statusMutex
	std::mutex statusMutex;

	// Published by the audio thread for the display.
	std::atomic<int> playingSlice{-1}, playingSlot{-1};
	std::atomic<double> playFrame{-1}, beat{0}, tempo{0}, mult{1};
	std::atomic<bool> running{false}, extClock{false};
	std::atomic<int> startCvSlots{0}, lengthSlots{8}, lengthCvSlots{0};
	std::atomic<bool> playRequest{false};  // the screen's PLAY, taken by the audio thread

	spindles::Browser browser;  // UI thread
	bool browsing = false;      // the screen shows the browser, UI thread
	std::string listPick;       // the browser row last clicked, UI thread
	std::atomic<bool> relist{false};  // a file was written: list the browser's folders again

	// Browser preview (DESIGN §18.10): plays `path` in place of the loop; the same path again stops it.
	void preview(const std::string& path);
	void stopPreview();
	std::shared_ptr<const spindles::Model> previewModel() { return previewExchange.latest(); }
	std::string previewPath() { std::lock_guard<std::mutex> lock(statusMutex); return previewing; }
	std::atomic<bool> previewOn{false};

	// The previous (-1) or next (+1) loop in the current file's folder, wrapping.
	void stepFile(int delta);

private:
	spools::Exchange<spindles::Model> exchange;
	spools::Exchange<spindles::Model> previewExchange;
	std::string previewing;  // the file being previewed or prepared, under statusMutex
	std::mutex editMutex;  // serialises publishers (UI edits, worker results)
	std::unique_ptr<spools::Worker> worker;

	// audio thread
	const spindles::Model* current = nullptr;
	spindles::Transport transport;
	spindles::Playback playback;
	spindles::Voices voices;
	dsp::SchmittTrigger clockIn, resetIn, playButton;
	dsp::PulseGenerator clockPulse, resetPulse, trigPulse;
	float sliceVolts = 0;
	bool keepTime = false;
	bool previewWas = false, previewStartedRun = false;

	// UI thread
	float knobSeen[4] = {};
	int knobSlice = -1;
	int gestureDepth = 0;
	std::shared_ptr<const spindles::Model> gestureBefore;
	const spindles::Model* sidecarSeen = nullptr;
	std::string loadedPath;  // the last loaded file the browser was told about
	spindles::Debounce sidecarDue;
	std::shared_ptr<const spools::Audio> embeddedSource;  // the audio in patch storage, under statusMutex

	void publishLocked(std::shared_ptr<spindles::Model> m);
	void postReslice(const spindles::Model& m);
	void postRecrop(const spindles::Model& m);
	void syncKnobs(const spindles::Model& m, int slice);
};
