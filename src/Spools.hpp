#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include "plugin.hpp"
#include "core/patternvoices.hpp"
#include "core/ratchet.hpp"
#include "core/exchange.hpp"
#include "core/stepclock.hpp"
#include "core/switching.hpp"
#include "core/length.hpp"
#include "core/loop.hpp"
#include "core/slicing.hpp"
#include "core/timebase.hpp"
#include "core/transport.hpp"
#include "core/voice.hpp"
#include "core/worker.hpp"

// Slice map and loop settings as saved in the patch, applied once the audio has loaded.
struct SavedLoop {
	spools::Range crop;
	double bpm = 0;
	bool bpmKnown = false;
	int meterNum = 4, meterDen = 4;
	std::vector<spools::Slice> slices;
	size_t regionStart = 0, regionEnd = 0;
	int sliced = -1;  // spools::SliceSource, or -1 when the patch predates 2.13
	spools::PatternBank patterns;
	bool hasPatterns = false;  // the JSON held patterns
};

// One of the eight loop slots (DESIGN §15.4): a loop with its slices and patterns, and its file bookkeeping.
struct Slot {
	spools::Exchange<spools::Loop> exchange;
	std::string path;                          // the file last asked for (UI thread)
	std::atomic<bool> loading{false};
	std::atomic<int> pattern{0};               // pattern being played and edited
	std::atomic<int> queuedPattern{-1};        // starts at the pattern's end (or at once while the slot isn't playing)
	std::atomic<bool> filled{false};           // holds a loop; the audio thread can't ask the exchange
	std::atomic<int> starts[spools::kPatterns]{};  // each pattern's startAt | continuePhase << 8, for the audio thread
	// Sidecar files (DESIGN §14.4): the slice map as last loaded or written, and the pending write (UI thread).
	std::string sidecarText;                   // under Spools::statusMutex
	const spools::Loop* sidecarSeen = nullptr;
	double sidecarDue = 0;
	std::atomic<bool> sidecarReadOnly{false};  // the last write failed
	const spools::Loop* featuresFor = nullptr;
	std::atomic<uint64_t> generation{0};       // bumped on every publish; the embedded copy is rewritten when it moves
	uint64_t savedGeneration = ~0ull;
	std::shared_ptr<const spools::Loop> loop() { return exchange.latest(); }
};

// A loop's slice map without its file path, as the patch and sidecar files store it, with its patterns if asked.
json_t* loopToJson(const spools::Loop& l, bool withPatterns = false);
json_t* patternsToJson(const spools::PatternBank& bank);
void patternsFromJson(json_t* j, spools::PatternBank& bank);
std::shared_ptr<SavedLoop> savedLoopFromJson(json_t* j);
// The sidecar next to `audioPath` (DESIGN §14.4), or null when it is missing, unreadable or older than the audio.
std::shared_ptr<SavedLoop> readSidecar(const std::string& audioPath);

json_t* sliceParamsToJson(const spools::SliceParams& p);
void sliceParamsFromJson(json_t* j, spools::SliceParams& p);
// The `spls` WAV chunk: per-slice settings, as JSON.
std::string splsChunk(const spools::Loop& l);
void applySpls(spools::Loop& l);

// Tail modes offered by the TAIL selector, in order (DESIGN §14.1).
struct TailChoice { spools::TailMode mode; const char* name; };
const std::vector<TailChoice>& tailChoices();

struct Spools : Module {
	// Ids are saved in patches (param values, cables), so removed controls keep their slots as UNUSED_*
	// and new ones are appended.
	enum ParamId {
		UNUSED_START_PARAM, UNUSED_LENGTH_PARAM, UNUSED_START_TRIM_PARAM, UNUSED_END_TRIM_PARAM, PITCH_PARAM, UNUSED_VOLUME_PARAM,
		UNUSED_OVERLAP_PARAM, UNUSED_DURATION_PARAM, UNUSED_QUANTIZE_PARAM, UNUSED_BPM_PARAM,
		UNUSED_REGION_START_PARAM, UNUSED_REGION_END_PARAM,
		UNUSED_LOOP_COUNT_PARAM, UNUSED_DIRECTION_PARAM, UNUSED_TAIL_PARAM,
		UNUSED_START_ATT_PARAM, UNUSED_LENGTH_ATT_PARAM, UNUSED_START_TRIM_ATT_PARAM, UNUSED_END_TRIM_ATT_PARAM, UNUSED_PITCH_ATT_PARAM,
		UNUSED_VOLUME_ATT_PARAM, UNUSED_OVERLAP_ATT_PARAM, UNUSED_QUANTIZE_ATT_PARAM,
		UNUSED_FILTER_TYPE_PARAM, UNUSED_CUTOFF_PARAM, UNUSED_RES_PARAM, UNUSED_CUTOFF_ATT_PARAM, UNUSED_RES_ATT_PARAM,
		UNUSED_FILTER_ENV_AMOUNT_PARAM, UNUSED_FILTER_A_PARAM, UNUSED_FILTER_D_PARAM, UNUSED_FILTER_S_PARAM, UNUSED_FILTER_R_PARAM,
		UNUSED_AMP_A_PARAM, UNUSED_AMP_D_PARAM, UNUSED_AMP_S_PARAM, UNUSED_AMP_R_PARAM,
		UNUSED_DECAY_PARAM, UNUSED_DECAY_ATT_PARAM, UNUSED_MODE_PARAM, SLICE_PARAM,
		RATE_PARAM, MULT_PARAM, PATTERN_PARAM, STEP_LENGTH_PARAM, OFFSET_PARAM, RATCHET_PARAM, REPEAT_PARAM,
		PARAMS_LEN
	};
	enum InputId {
		VOCT_INPUT, GATE_INPUT, CLOCK_INPUT,
		UNUSED_START_INPUT, UNUSED_LENGTH_INPUT, UNUSED_START_TRIM_INPUT, UNUSED_END_TRIM_INPUT, UNUSED_PITCH_INPUT, UNUSED_VOLUME_INPUT,
		UNUSED_OVERLAP_INPUT, UNUSED_QUANTIZE_INPUT, UNUSED_CUTOFF_INPUT, UNUSED_RES_INPUT, UNUSED_RUN_INPUT, UNUSED_CONT_INPUT, UNUSED_BAR_INPUT,
		UNUSED_DECAY_INPUT, RESET_INPUT,
		INDEX_INPUT, SLOT_PATTERN_INPUT, STEP_LENGTH_INPUT, OFFSET_INPUT, RATCHET_INPUT, REPEAT_INPUT,
		INPUTS_LEN
	};
	// END keeps the old EOC id so end-of-cycle cables carry over.
	enum OutputId { LEFT_OUTPUT, RIGHT_OUTPUT, SLICE_OUTPUT, TRIG_OUTPUT, END_OUTPUT, PAT_OUTPUT, CV_A_OUTPUT, CV_B_OUTPUT, UNUSED_END_OUTPUT,
		OUTPUTS_LEN };
	enum LightId { LIGHTS_LEN };

	static constexpr int kMaxVoices = 16;
	static constexpr double kMaxEmbedSeconds = 5 * 60;

	static constexpr int kSlots = 8;
	Slot slots[kSlots];
	int editSlot = 0;                // slot shown and edited on the display (UI thread)
	std::atomic<int> playSlot{0};    // slot the audio thread plays
	std::atomic<int> queuedSlot{-1}; // slot to start at the next launch point
	std::atomic<int> startAt{spools::kStartPatternEnd};  // global START (DESIGN §17.5); patterns set to "global" follow it
	int lastKnobPattern = -1;        // audio thread
	void queueSlot(int slot);        // UI: a SLOT button or grid click (DESIGN §17.1)
	void followPlay();               // UI: the display shows the slot playing or queued, also when CV switches it
	int followed = -1;               // UI: the slot followPlay() last saw
	void queuePattern(int pattern);  // UI: a pattern button, for the edited slot
	int shownPattern();              // UI: the edited slot's pattern on the display (a queued one already)
	void clearSlot(int slot);        // UI: empties the slot
	Slot& edit() { return slots[editSlot]; }
	spools::TimeBase timebase;
	// Pattern engine (DESIGN §15.3, audio thread).
	spools::PatternClock patternClock;
	spools::PatternVoices patternVoices;
	spools::Ratchet ratchet;
	spools::PatternVoices::Launch ratchetLaunch;  // the clip being ratcheted; its last hit gets `ratchetGap`
	double ratchetGap = 0;
	double lastBeat = 0, patternBeat = 0;  // TimeBase beat last sample; pattern time (beats x MULT)
	int internalSlice = 0;                 // slice of the last clip the pattern reached (PAT out)
	int heldSlice = -1;                    // last slice the main voice played: SLICE and CV A/B hold it
	float internalDelay = -1;              // seconds until a pattern step triggers, while INDEX is patched
	bool patternEnded = false;
	double restartBeats = -1;              // >= 0: start the pattern this far in (beats) on the next sample
	double startElapsed = 0;               // pattern beats into the clip at a mid-clip start
	dsp::SchmittTrigger gateTrigger;
	dsp::PulseGenerator trigPulse, endPulse;
	static constexpr float kIndexSettle = 0.001f;  // lets an INDEX chain answer PAT before the step triggers
	std::atomic<int> playStep{0};          // display feedback
	std::atomic<float> playFrac{0};        // of the way through playStep
	spools::Voice voices[kMaxVoices];
	spools::Transport transport;
	spools::Transport::Out transportState;
	dsp::SchmittTrigger runTrigger, resetTrigger;
	dsp::SchmittTrigger clockTrigger, gateTriggers[kMaxVoices];
	dsp::PulseGenerator trigPulses[kMaxVoices], eocPulses[kMaxVoices];
	dsp::ClockDivider paramDivider;
	spools::VoiceParams globalParams;

	// Settings (UI thread writes, audio thread reads).
	std::atomic<int> ppqn{1};
	std::atomic<bool> eco{false};
	std::atomic<bool> embedAudio{true};
	std::atomic<bool> writeSidecars{true};
	std::atomic<bool> sidecarPatterns{true};  // patterns travel in sidecar files (DESIGN §17.2)
	std::atomic<bool> retriggerPerNote{false};
	std::atomic<float> loopXfade{0.01f};  // seconds
	std::atomic<float> transientPreserve{1}, stretchTail{1};  // Stretch tail, 0..1
	bool phraseEnded = false;  // audio thread: some voice ended a phrase pass on the last sample
	spools::LoopSequencer loopSeqs[kMaxVoices];
	std::atomic<float> barBeats{0};      // 0 = from the loop's meter
	std::atomic<int> tailMode{0};  // index into tailChoices()
	std::atomic<int> accent{0};    // display hue, an index into the colour wheel (core/color.hpp)
	std::atomic<int> waveColour{0};  // 0 spectral, 1 per-slice palette
	std::atomic<int> sliceTab{0};    // the display's parameter tab, spools::SliceTab, or kSliceTabs for OPTS
	// Display state (UI thread).
	int displayPage = 0;  // 0 EDIT, 1 PLAY (DESIGN §15.2)
	float viewStart = 0, viewSpan = 1;  // visible part of the loop, as fractions of its length
	bool cropView = false;              // LOOP page shows the whole source file with crop handles
	std::vector<size_t> selection;      // sorted slice indices
	const spools::Loop* selectionOf = nullptr;
	// The selection, emptied when the slice list it refers to has changed shape.
	std::vector<size_t>& selected();
	// Selection editing (DESIGN §8): while slices are selected, the per-slice knobs show and edit the selection,
	// and the audio thread reads the global values set aside in `globalStash`.
	std::atomic<bool> knobsOnSelection{false};
	std::atomic<float> globalStash[PARAMS_LEN];
	float knob(int id) { return knobsOnSelection ? globalStash[id].load(std::memory_order_relaxed) : params[id].getValue(); }
	void syncSelectionKnobs();                  // UI thread, every frame
	void flattenSelection(int paramId);         // sets every selected slice to the selection's mean
	bool selectionSpread(int paramId, float& lo, float& hi);  // knob values of the lowest and highest selected slice
	json_t* paramsToJson() override;
	std::vector<size_t> shownFor;
	const spools::Loop* shownLoop = nullptr;
	float shown[PARAMS_LEN] = {};
	// Publishes an edited loop and records it for undo; `before` is what undo goes back to.
	// `sliceBefore`/`sliceAfter`, when set, are SLICE selector positions that undo and redo restore with the loop.
	void commitEdit(std::shared_ptr<const spools::Loop> before, std::shared_ptr<const spools::Loop> after, const std::string& name,
		bool publishIt = true, int sliceBefore = -1, int sliceAfter = -1, int slot = -1);
	// Runs a slow edit (re-slice, crop, ...) on the worker; it becomes undoable once flushHistory() sees it.
	void postEdit(const char* name, std::function<std::shared_ptr<spools::Loop>(const spools::Loop&)> edit,
		int sliceBefore = -1, int sliceAfter = -1);
	void flushHistory();  // UI thread
	// Analyses slices for the tail modes in the background whenever a slot's slice list changes (UI thread).
	void ensureFeatures();
	struct FinishedEdit { int slot; const char* name; std::shared_ptr<const spools::Loop> before, after; int sliceBefore, sliceAfter; };
	std::mutex editsMutex;
	std::vector<FinishedEdit> finishedEdits;    // automatic CONT every N bars; 0 = never
	spools::SliceSettings slicing;  // UI thread only; workers get a copy. Mode and grid follow the SLICE selector.
	// The slicing settings with the SLICE selector applied; `enabled` is false when it is OFF.
	spools::SliceSettings slicingNow(bool* enabled = nullptr);
	int sliceSeen = -1;  // SLICE selector position last acted on (UI thread)
	void watchSliceSelector();  // UI thread: turning SLICE re-slices the loop
	spools::CropSpec::Unit cropUnit = spools::CropSpec::Seconds;  // unit shown in the crop fields
	spools::TapTempo tapTempo;

	// Display feedback from the audio thread.
	std::atomic<int> playingSlice[kMaxVoices];
	std::atomic<float> playheads[kMaxVoices];  // source frame, < 0 when idle
	std::atomic<int> activeChannels{0};
	std::atomic<float> currentBpm{120};
	std::atomic<float> internalBpm{120};  // tempo when CLOCK is unpatched (DESIGN §16.2)
	bool tempoSet = false;                // the first loaded file sets internalBpm, later ones don't
	float legacyRateBpm = 0;              // RATE's BPM from a pre-2.17 patch, while loading it
	void fromJson(json_t* root) override;

	// Load state (UI thread).
	std::mutex statusMutex;
	std::string status;  // last load error, shown on the display
	void setStatus(std::string s) { std::lock_guard<std::mutex> lock(statusMutex); status = std::move(s); }
	std::string getStatus() { std::lock_guard<std::mutex> lock(statusMutex); return status; }
	void syncSidecar();                        // UI thread, every frame, for every slot
	void writeSidecar(Slot& s, const std::string& audioPath, std::string text);  // on the worker

	std::unique_ptr<spools::Worker> worker;  // last member: joined first on destruction

	Spools();
	~Spools() override;

	void process(const ProcessArgs& args) override;
	void onSave(const SaveEvent& e) override;
	void saveSlot(int slot);  // embeds the slot's audio in patch storage if it changed
	void onReset(const ResetEvent& e) override;
	json_t* dataToJson() override;
	void dataFromJson(json_t* root) override;

	// Loads into `slot` (default: the edited one) in the background. `saved`, if given, replaces the file's own slice map.
	void load(const std::string& path, std::shared_ptr<SavedLoop> saved = nullptr, int slot = -1);
	void publish(std::shared_ptr<const spools::Loop> loop, int slot = -1);
	std::shared_ptr<const spools::Loop> loop() { return edit().loop(); }
	static std::string embedName(int slot);  // the slot's audio file in patch storage
	void sliceEvenly(size_t count);
	void reslice(int sliceBefore = -1, int sliceAfter = -1);  // re-slices with the SLICE selector; OFF leaves one slice
	void setCrop(spools::Range crop);  // plain audio is re-sliced, other files keep their slices inside the crop
	void setLoopBpm(double bpm);

	// Folder browsing (DESIGN §14.3, UI thread): the loops beside the edited slot's file.
	std::string folderDir;
	std::vector<std::string> folderLoops;
	void refreshFolder(bool force = false);  // lists the folder again if it changed, or always with `force`
	int folderIndex();                       // of the current file in folderLoops, or -1
	// ◀ ▶ (DESIGN §15.5): finds the file on the worker; the widget's step() loads it via takeBrowse().
	void browse(int delta);
	void takeBrowse();
	std::atomic<int> folderEnd{0};           // spools::FolderEnd
	std::string browseRoot;                  // empty: the home folder
	std::string browseRootOrHome() const;
	std::mutex browseMutex;
	std::string browseTarget;
};
