#include "Spools.hpp"
#include <cmath>
#include <cstdlib>
#include "core/color.hpp"
#include "core/file.hpp"
#include "core/library.hpp"
#include "core/riff.hpp"
#include "core/slicetabs.hpp"
#include "core/units.hpp"

using namespace spools;

const std::vector<TailChoice>& tailChoices() {
	static const std::vector<TailChoice> choices = {{TailMode::Ring, "Ring"}, {TailMode::Cut, "Cut"}, {TailMode::Loop, "Loop"}, {TailMode::Stretch, "Stretch"}};
	return choices;
}

// Slice-on-load choices: off, onsets, then grids of 1/4 .. 1/32.
static const std::vector<std::string> kSliceLabels = {"Off", "Auto (onsets)", "1/4", "1/8", "1/16", "1/32"};
static const double kSliceGrid[] = {0, 0, 1, 0.5, 0.25, 0.125};

Spools::Spools() {
	config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
	configParam(PITCH_PARAM, -24.f, 24.f, 0.f, "Pitch", " st");
	configSwitch(SLICE_PARAM, 0.f, float(kSliceLabels.size() - 1), 1.f, "Slice on load", kSliceLabels);
	configParam(RATE_PARAM, -2.f, 2.f, 0.f, "Rate", "×", 2.f);
	configSwitch(MULT_PARAM, 0.f, float(kMultSteps - 1), 3.f, "Multiplier", {"×1/8", "×1/4", "×1/2", "×1", "×2", "×4", "×8"});
	configSwitch(PATTERN_PARAM, 0.f, float(kPatterns - 1), 0.f, "Pattern", {"1", "2", "3", "4", "5", "6", "7", "8"});
	configParam(STEP_LENGTH_PARAM, Pattern::kMinLength, Pattern::kMaxLength, 1.f, "Step length", "×");
	configParam(OFFSET_PARAM, -1.f, 1.f, 0.f, "Offset", "% of the pattern", 0.f, 100.f);
	configParam(RATCHET_PARAM, -3.f, 3.f, 0.f, "Ratchet rate shift", " positions");
	configParam(REPEAT_PARAM, -8.f, 8.f, 0.f, "Ratchet repeat shift", " hits");
	getParamQuantity(RATCHET_PARAM)->snapEnabled = true;
	getParamQuantity(REPEAT_PARAM)->snapEnabled = true;
	for (int id = 0; id < PARAMS_LEN; id++)
		if (!paramQuantities[id] || paramQuantities[id]->name.empty()) {
			configParam(id, 0.f, 1.f, 0.f, "Unused");
			paramQuantities[id]->randomizeEnabled = false;
		}

	configInput(VOCT_INPUT, "Pitch (1 V/oct)");
	configInput(GATE_INPUT, "Gate / trigger; unpatched: the pattern's steps");
	configInput(CLOCK_INPUT, "Clock");
	configInput(RESET_INPUT, "Reset (trigger: back to step 1)");
	configInput(INDEX_INPUT, "Slice index (1 V/oct, C4 = slice 1); unpatched: PAT");
	configInput(SLOT_PATTERN_INPUT, "Slot (octaves) and pattern (semitones), 1 V/oct from C4");
	configInput(STEP_LENGTH_INPUT, "Step length CV (1 V = 1.0)");
	configInput(OFFSET_INPUT, "Offset CV (1 V = 20%)");
	configInput(RATCHET_INPUT, "Ratchet rate CV (1 V = 1 position)");
	configInput(REPEAT_INPUT, "Ratchet repeat CV (1 V = 1 hit)");
	for (int id = 0; id < INPUTS_LEN; id++)
		if (!inputInfos[id]) configInput(id, "Unused");
	configOutput(LEFT_OUTPUT, "Left");
	configOutput(RIGHT_OUTPUT, "Right");
	configOutput(SLICE_OUTPUT, "Playing slice index (1 V/oct, C4 = slice 1)");
	configOutput(TRIG_OUTPUT, "Slice start trigger");
	configOutput(END_OUTPUT, "End of pattern");
	configOutput(PAT_OUTPUT, "Pattern slice index (1 V/oct, C4 = slice 1)");
	configOutput(CV_A_OUTPUT, "Playing slice's CV A");
	configOutput(CV_B_OUTPUT, "Playing slice's CV B");
	configOutput(UNUSED_END_OUTPUT, "Unused");
	for (int c = 0; c < kMaxVoices; c++) { playingSlice[c] = -1; playheads[c] = -1.f; }
	paramDivider.setDivision(32);
	paramDivider.clock = 31;  // read the knobs on the first sample
	worker.reset(new Worker);
}

Spools::~Spools() { worker.reset(); }

void Spools::fromJson(json_t* root) {
	// Before 2.17 RATE held BPM (40–300), which the new range would clamp away: read it raw first.
	if (json_t* ps = json_object_get(root, "params")) {
		size_t i;
		json_t* p;
		json_array_foreach(ps, i, p) {
			json_t* id = json_object_get(p, "id");
			json_t* v = json_object_get(p, "value");
			if (id && v && json_integer_value(id) == RATE_PARAM && json_number_value(v) > 2.5) legacyRateBpm = float(json_number_value(v));
		}
	}
	Module::fromJson(root);
}

void Spools::publish(std::shared_ptr<const Loop> l, int slot) {
	Slot& s = slots[slot < 0 ? editSlot : slot];
	s.filled = bool(l);
	if (l)
		for (int i = 0; i < kPatterns; i++) s.starts[i] = l->patterns[size_t(i)].opt.startAt | int(l->patterns[size_t(i)].opt.continuePhase) << 8;
	s.exchange.publish(std::move(l));
	s.generation++;
}

void Spools::queueSlot(int slot) {
	slot = clamp(slot, 0, kSlots - 1);
	editSlot = slot;
	queuedSlot = slot == playSlot ? -1 : slot;
}

void Spools::queuePattern(int pattern) {
	Slot& s = edit();
	pattern = clamp(pattern, 0, kPatterns - 1);
	if (editSlot == playSlot) {
		s.queuedPattern = pattern == s.pattern ? -1 : pattern;
		params[PATTERN_PARAM].setValue(float(pattern));
	}
	else s.pattern = pattern;  // nothing is playing it: switch at once
}

int Spools::shownPattern() {
	Slot& s = edit();
	const int q = s.queuedPattern;
	return clamp(q >= 0 ? q : s.pattern.load(), 0, kPatterns - 1);
}

void Spools::clearSlot(int slot) {
	Slot& s = slots[clamp(slot, 0, kSlots - 1)];
	s.path.clear();
	s.queuedPattern = -1;
	s.pattern = 0;
	publish(nullptr, slot);
	if (slot == editSlot) refreshFolder(true);
}

std::string Spools::embedName(int slot) { return slot == 0 ? "loop.wav" : string::f("slot%d.wav", slot + 1); }

// Rebuilds `l` with the saved slice map; `wholeFile` when the audio is the embedded crop rather than the original.
static std::shared_ptr<Loop> applySaved(const Loop& l, const SavedLoop& saved, bool wholeFile, SliceSource sliced) {
	const Range crop = wholeFile ? Range{0, l.source->frames} : saved.crop;
	std::vector<size_t> starts;
	for (auto& s : saved.slices) starts.push_back(s.start + crop.start);
	auto r = makeLoop(l.source, crop, saved.bpm, saved.bpmKnown, starts, l.origin, l.sourcePath);
	r->meterNum = saved.meterNum;
	r->meterDen = saved.meterDen;
	for (size_t i = 0; i < r->slices.size() && i < saved.slices.size(); i++) r->slices[i].p = saved.slices[i].p;
	r->patterns = saved.patterns;
	for (auto& p : r->patterns) p.normalize(int(r->slices.size()));
	r->regionStart = std::min(saved.regionStart, r->slices.size() - 1);
	r->regionEnd = std::min(std::max(saved.regionEnd, r->regionStart), r->slices.size() - 1);
	r->sliced = sliced;
	return r;
}

static std::string compactJson(json_t* j) {
	char* c = json_dumps(j, JSON_COMPACT | JSON_SORT_KEYS);
	std::string s = c ? c : "";
	free(c);
	json_decref(j);
	return s;
}

void Spools::load(const std::string& path, std::shared_ptr<SavedLoop> saved, int slot) {
	if (slot < 0) slot = editSlot;
	Slot& st = slots[slot];
	st.loading = true;
	st.path = path;
	std::string embedded = saved ? system::join(getPatchStorageDirectory(), embedName(slot)) : "";
	bool autoSlicing;
	SliceSettings slicing = slicingNow(&autoSlicing);
	worker->post([this, &st, slot, path, saved, embedded, slicing, autoSlicing] {
		std::string err;
		std::shared_ptr<Loop> l = path.empty() ? nullptr : loadLoop(path, &err);
		bool fromEmbed = false;
		if ((!l || (saved && saved->crop.end > l->source->frames)) && !embedded.empty() && system::isFile(embedded)) {
			l = loadLoop(embedded, &err);
			fromEmbed = bool(l);
		}
		if (l && saved && !saved->slices.empty())
			l = applySaved(*l, *saved, fromEmbed, saved->sliced >= 0 ? SliceSource(saved->sliced) : l->sliced);
		else if (l) {
			auto side = readSidecar(path);
			if (side && side->crop.end > l->source->frames) side = nullptr;
			switch (sliceSource(bool(side), l->origin, autoSlicing)) {
				case SliceSource::Sidecar: l = applySaved(*l, *side, false, SliceSource::Sidecar); break;
				case SliceSource::File: if (!l->spls.empty()) applySpls(*l); break;  // a file Spools saved: its slice settings
				case SliceSource::Auto: l = autoSlice(*l, slicing); break;
				default: break;
			}
		}
		if (l) {
			if (fromEmbed) l->sourcePath = path;
			std::string text = compactJson(loopToJson(*l, true));
			// A fresh auto-slice is written out at once; anything else only once it is edited.
			if (l->sliced == SliceSource::Auto && !saved) writeSidecar(st, path, text);
			{
				std::lock_guard<std::mutex> lock(statusMutex);
				st.sidecarText = text;
				status.clear();
			}
			st.sidecarReadOnly = false;
			if (!saved && !tempoSet) { internalBpm = clamp(float(l->bpm), 20.f, 400.f); tempoSet = true; }  // the first loop sets the tempo
			publish(l, slot);
		}
		else setStatus(err);
		st.loading = false;
	});
}

void Spools::refreshFolder(bool force) {
	const std::string& path = edit().path;
	const std::string dir = path.empty() ? "" : system::getDirectory(path);
	if (!force && dir == folderDir) return;
	folderDir = dir;
	std::vector<std::string> names;
	try {
		if (!dir.empty())
			for (auto& e : system::getEntries(dir))
				if (system::isFile(e)) names.push_back(system::getFilename(e));
	}
	catch (...) {}
	folderLoops = loopsIn(std::move(names));
}

int Spools::folderIndex() {
	refreshFolder();
	auto it = std::find(folderLoops.begin(), folderLoops.end(), system::getFilename(edit().path));
	return it == folderLoops.end() ? -1 : int(it - folderLoops.begin());
}

std::string Spools::browseRootOrHome() const {
	if (!browseRoot.empty()) return browseRoot;
	const char* home = std::getenv("HOME");
	if (!home || !*home) home = std::getenv("USERPROFILE");
	return home ? home : "";
}

void Spools::browse(int delta) {
	const std::string path = edit().path;
	if (path.empty()) return;
	const FolderEnd mode = FolderEnd(folderEnd.load());
	const std::string root = browseRootOrHome();
	worker->post([this, path, delta, mode, root] {
		DirLister list = [](const std::string& dir) {
			std::vector<DirEntry> out;
			try {
				for (auto& e : system::getEntries(dir)) out.push_back({system::getFilename(e), system::isDirectory(e)});
			}
			catch (...) {}
			return out;
		};
		std::string next = stepFile(path, delta, mode, root, list);
		std::lock_guard<std::mutex> lock(browseMutex);
		browseTarget = std::move(next);
	});
}

void Spools::takeBrowse() {
	std::string target;
	{
		std::lock_guard<std::mutex> lock(browseMutex);
		target.swap(browseTarget);
	}
	if (!target.empty() && target != edit().path) load(target);
}

void Spools::writeSidecar(Slot& s, const std::string& audioPath, std::string text) {
	if (!writeSidecars || audioPath.empty()) return;
	const FileStamp stamp = fileStamp(audioPath);
	if (!stamp.ok) return;  // playing from the embedded copy: the original is gone
	json_t* root = json_object();
	json_object_set_new(root, "version", json_integer(3));  // 2 adds the patterns, 3 their options and ratchets
	json_object_set_new(root, "size", json_integer(json_int_t(stamp.size)));
	json_object_set_new(root, "mtime", json_integer(json_int_t(stamp.mtime)));
	json_object_set_new(root, "loop", json_loads(text.c_str(), 0, nullptr));
	char* c = json_dumps(root, JSON_INDENT(1) | JSON_SORT_KEYS);
	json_decref(root);
	if (!c) return;
	s.sidecarReadOnly = !writeFileAtomic(sidecarPath(audioPath), (const uint8_t*)c, strlen(c));
	free(c);
}

void Spools::syncSidecar() {
	const double now = system::getTime();
	for (Slot& s : slots) {
		auto l = s.loop();
		if (!l || s.loading) continue;
		if (l.get() != s.sidecarSeen) {
			s.sidecarSeen = l.get();
			s.sidecarDue = now + 1;
			continue;
		}
		if (!s.sidecarDue || now < s.sidecarDue) continue;
		s.sidecarDue = 0;
		std::string text = compactJson(loopToJson(*l, true));
		{
			std::lock_guard<std::mutex> lock(statusMutex);
			if (text == s.sidecarText) continue;
			s.sidecarText = text;
		}
		worker->post([this, &s, path = l->sourcePath, text] { writeSidecar(s, path, text); });
	}
}

std::shared_ptr<SavedLoop> readSidecar(const std::string& audioPath) {
	std::vector<uint8_t> bytes;
	if (audioPath.empty() || !readFile(sidecarPath(audioPath), bytes)) return nullptr;
	json_t* root = json_loadb((const char*)bytes.data(), bytes.size(), 0, nullptr);
	if (!root) return nullptr;
	std::shared_ptr<SavedLoop> saved;
	const FileStamp stamp = fileStamp(audioPath);
	auto num = [&](const char* k) { return json_integer_value(json_object_get(root, k)); };
	if (num("version") >= 1 && num("version") <= 3 && stamp.ok && uint64_t(num("size")) == stamp.size && num("mtime") == stamp.mtime)
		saved = savedLoopFromJson(json_object_get(root, "loop"));
	json_decref(root);
	return saved && !saved->slices.empty() ? saved : nullptr;
}

void Spools::postEdit(const char* name, std::function<std::shared_ptr<Loop>(const Loop&)> edit, int sliceBefore, int sliceAfter) {
	auto cur = loop();
	if (!cur) return;
	worker->post([this, slot = editSlot, cur, name, edit, sliceBefore, sliceAfter] {
		std::shared_ptr<const Loop> next = edit(*cur);
		if (!next) return;
		publish(next, slot);
		std::lock_guard<std::mutex> lock(editsMutex);
		finishedEdits.push_back({slot, name, cur, next, sliceBefore, sliceAfter});
	});
}

void Spools::flushHistory() {
	std::vector<FinishedEdit> done;
	{
		std::lock_guard<std::mutex> lock(editsMutex);
		done.swap(finishedEdits);
	}
	for (auto& e : done) commitEdit(e.before, e.after, e.name, false, e.sliceBefore, e.sliceAfter, e.slot);  // already published; this only records it
}

void Spools::ensureFeatures() {
	for (Slot& s : slots) {
		auto cur = s.loop();
		if (!cur || cur->features || s.featuresFor == cur.get()) continue;
		s.featuresFor = cur.get();
		worker->post([&s, cur] {
			auto l = std::make_shared<Loop>(*cur);
			l->features = std::make_shared<const std::vector<SliceFeatures>>(analyzeSlices(*cur));
			s.exchange.replace(cur, l);  // derived data only: no undo step, and dropped if an edit got there first
		});
	}
}

void Spools::sliceEvenly(size_t count) {
	postEdit("slice evenly", [count](const Loop& l) { return spools::sliceEvenly(l, count); });
}

SliceSettings Spools::slicingNow(bool* enabled) {
	const int sel = clamp(int(params[SLICE_PARAM].getValue()), 0, int(kSliceLabels.size() - 1));
	if (enabled) *enabled = sel != 0;
	SliceSettings s = slicing;
	if (sel >= 2) {
		s.mode = SliceMode::Grid;
		s.gridBeats = kSliceGrid[sel];
	}
	else s.mode = SliceMode::Onsets;
	return s;
}

void Spools::reslice(int sliceBefore, int sliceAfter) {
	bool on;
	const SliceSettings s = slicingNow(&on);
	postEdit("re-slice", [s, on](const Loop& cur) {
		auto l = on ? autoSlice(cur, s) : spools::sliceEvenly(cur, 1);
		if (!on) l->sliced = SliceSource::Whole;
		l->regionStart = std::min(cur.regionStart, l->slices.size() - 1);
		l->regionEnd = std::min(std::max(cur.regionEnd, l->regionStart), l->slices.size() - 1);
		return l;
	}, sliceBefore, sliceAfter);
}

void Spools::watchSliceSelector() {
	const int v = int(params[SLICE_PARAM].getValue());
	if (sliceSeen < 0 || edit().loading || !loop()) sliceSeen = v;
	if (v == sliceSeen || APP->event->getDraggedWidget()) return;
	int before = sliceSeen;
	sliceSeen = v;
	// Fold Rack's own "change parameter" step into the re-slice, so turning SLICE is a single undo step.
	if (auto* h = APP->history; h && h->actionIndex > 0) {
		auto* pc = dynamic_cast<history::ParamChange*>(h->actions[h->actionIndex - 1]);
		if (pc && pc->moduleId == id && pc->paramId == SLICE_PARAM) {
			before = int(pc->oldValue);
			if (h->savedIndex == h->actionIndex) h->savedIndex = -1;
			h->actions.erase(h->actions.begin() + --h->actionIndex);
			delete pc;
		}
	}
	reslice(before, v);
}

void Spools::setCrop(Range crop) {
	bool on;
	const SliceSettings s = slicingNow(&on);
	postEdit("crop", [crop, s, on](const Loop& cur) {
		auto l = recrop(cur, crop);
		return on && l->origin == Origin::Plain ? autoSlice(*l, s) : l;
	});
}

void Spools::setLoopBpm(double bpm) {
	if (!(bpm > 0)) return;
	postEdit("loop tempo", [bpm](const Loop& l) { return retempo(l, bpm); });
}

std::vector<size_t>& Spools::selected() {
	auto l = loop();
	if (!l || (selectionOf && selectionOf->slices.size() != l->slices.size())) selection.clear();
	selectionOf = l.get();
	return selection;
}

namespace {
// Undo/redo of a slice-map edit: both versions share their audio, so this costs only the slice lists.
struct LoopEditAction : history::ModuleAction {
	std::shared_ptr<const Loop> before, after;
	int slot = 0, sliceBefore = -1, sliceAfter = -1;
	void apply(std::shared_ptr<const Loop> l, int slice) {
		auto* m = dynamic_cast<Spools*>(APP->engine->getModule(moduleId));
		if (!m) return;
		m->publish(l, slot);
		if (slice >= 0) m->params[Spools::SLICE_PARAM].setValue(float(m->sliceSeen = slice));
	}
	void undo() override { apply(before, sliceBefore); }
	void redo() override { apply(after, sliceAfter); }
};
}

void Spools::commitEdit(std::shared_ptr<const Loop> before, std::shared_ptr<const Loop> after, const std::string& name, bool publishIt,
	int sliceBefore, int sliceAfter, int slot) {
	if (!after) return;
	if (slot < 0) slot = editSlot;
	if (publishIt) publish(after, slot);
	if (!before || before == after) return;
	if (!APP->history) return;
	auto* h = new LoopEditAction;
	h->moduleId = id;
	h->name = name;
	h->before = before;
	h->after = after;
	h->slot = slot;
	h->sliceBefore = sliceBefore;
	h->sliceAfter = sliceAfter;
	APP->history->push(h);
}

void Spools::onReset(const ResetEvent& e) {
	Module::onReset(e);
	internalBpm = 120;
	tempoSet = false;
	ppqn = 1;
	eco = false;
	embedAudio = true;
	writeSidecars = true;
	retriggerPerNote = false;
	loopXfade = 0.01f;
	transientPreserve = 1;
	stretchTail = 1;
	barBeats = 0;
	tailMode = 0;
	accent = 0;
	waveColour = 0;
	slicing = {};
	cropUnit = CropSpec::Seconds;
	selection.clear();
	knobsOnSelection = false;
}

void Spools::process(const ProcessArgs& args) {
	Slot& ps = slots[playSlot];
	// A different file waits for the pattern's end while a clip plays (DESIGN §15.4); edits apply at once.
	const Loop* acquired = ps.exchange.acquire([&](const Loop* cur, const Loop* next) {
		return cur && next->source != cur->source && patternVoices.playing(patternVoices.main()) && !patternEnded;
	});
	const Loop* l = ps.filled ? acquired : nullptr;  // a cleared slot plays silence
	patternEnded = false;

	static const Pattern kEmpty;  // an empty slot keeps the clock running on a plain 16-step bar
	auto patternOf = [&](int i) -> const Pattern& { return l ? l->patterns[size_t(clamp(i, 0, kPatterns - 1))] : kEmpty; };
	const Pattern* pat = &patternOf(ps.pattern);

	const bool clockConnected = inputs[CLOCK_INPUT].isConnected();
	const bool edge = clockTrigger.process(inputs[CLOCK_INPUT].getVoltage(), 0.1f, 1.f);
	timebase.setPpqn(ppqn);
	timebase.setFallbackBpm(internalBpm);
	timebase.process(clockConnected, edge, args.sampleTime);
	const double mult = multFactor(int(params[MULT_PARAM].getValue()) + pat->opt.mult) * rateFactor(params[RATE_PARAM].getValue() + pat->opt.rate);
	currentBpm = float(timebase.bpm() * mult);
	const double beat = timebase.phase(), dBeat = beat - lastBeat, prevPatternBeat = patternBeat;
	lastBeat = beat;
	const double pBeat = dBeat > 0 && dBeat < 1 ? dBeat * mult : 0;
	patternBeat += pBeat;
	const bool reset = resetTrigger.process(inputs[RESET_INPUT].getVoltage(), 0.1f, 1.f);
	activeChannels = PatternVoices::kVoices;
	for (int id = 0; id < OUTPUTS_LEN; id++) outputs[id].setChannels(1);

	// Slot and pattern requests (DESIGN §15.4): SLT/PAT when patched, otherwise the PATTERN knob.
	const int knobPattern = clamp(int(params[PATTERN_PARAM].getValue()), 0, kPatterns - 1);
	if (inputs[SLOT_PATTERN_INPUT].isConnected()) {
		bool filled[kSlots];
		for (int i = 0; i < kSlots; i++) filled[i] = slots[i].filled;
		const SlotPattern sp = decodeSlotPattern(inputs[SLOT_PATTERN_INPUT].getVoltage(), knobPattern, kSlots, kPatterns);
		const int target = nextFilled(sp.slot, filled, kSlots);
		if (target >= 0) {
			queuedSlot = target == playSlot ? -1 : target;
			slots[target].queuedPattern = sp.pattern == slots[target].pattern ? -1 : sp.pattern;
		}
	}
	else if (knobPattern != lastKnobPattern) {
		if (lastKnobPattern >= 0) ps.queuedPattern = knobPattern == ps.pattern ? -1 : knobPattern;
		lastKnobPattern = knobPattern;
	}

	// Pattern steps (DESIGN §15.3, §16.3).
	const double beatsPerBar = l ? 4.0 * l->meterNum / std::max(1, l->meterDen) : 4.0;
	const float offset = clamp(params[OFFSET_PARAM].getValue() + inputs[OFFSET_INPUT].getVoltage() * 0.2f + pat->opt.offset, -1.f, 1.f);
	if (reset) {
		stopped = false;
		restartBeats = 0;
		patternBeat = 0;
	}
	auto restart = [&] {  // begins the current pattern at restartBeats, wrapped to its length
		const double sb = stepBeats(*pat, beatsPerBar);
		patternClock.start(std::fmod(restartBeats, std::max(1, pat->steps) * sb) / sb);
		restartBeats = -1;
	};
	if (restartBeats >= 0) restart();
	PatternClock::Out st = patternClock.process(pBeat, *pat, beatsPerBar, offset);
	// Where a pattern taking over now begins: the old pattern's position with Continue, else its start.
	auto carried = [&](bool cont) { return cont ? patternClock.position() * st.stepBeats : 0.0; };
	if (st.end) { endPulse.trigger(1e-3f); patternEnded = true; }

	const int q = queuedSlot;
	bool slotSwitch = false;
	if (q >= 0 && q != playSlot) {
		Slot& ns = slots[q];
		const int incoming = ns.queuedPattern >= 0 ? ns.queuedPattern.load() : ns.pattern.load();
		const int opts = ns.starts[clamp(incoming, 0, kPatterns - 1)];
		if (reset || startDue(opts & 0xff, prevPatternBeat, patternBeat, beatsPerBar, st.end)) {
			ns.pattern = incoming;
			ns.queuedPattern = -1;
			playSlot = q;
			queuedSlot = -1;
			stopped = false;
			restartBeats = reset ? 0 : carried(opts >> 8);  // the new slot's loop arrives on the next sample
			l = nullptr;
			slotSwitch = true;
		}
	}
	if (!slotSwitch && ps.queuedPattern >= 0) {
		const Pattern& next = patternOf(ps.queuedPattern);
		if (reset || !l || startDue(next.opt.startAt, prevPatternBeat, patternBeat, beatsPerBar, st.end)) {
			restartBeats = reset ? 0 : carried(next.opt.continuePhase);
			ps.pattern = ps.queuedPattern.load();
			ps.queuedPattern = -1;
			stopped = false;
		}
	}
	else if (st.end && l && !stopped) {  // end actions (DESIGN §16.3)
		const int action = random::uniform() < pat->opt.endChance ? pat->opt.endAction : pat->opt.altAction;
		const int target = endTarget(l->patterns, ps.pattern, action, random::uniform());
		if (target < 0) {
			stopped = true;
			patternVoices.reset();
			ratchet.cancel();
		}
		else if (target != ps.pattern) {
			restartBeats = carried(patternOf(target).opt.continuePhase);
			ps.pattern = target;
		}
	}
	if (l && restartBeats >= 0) {  // a pattern switch inside the slot starts on this very sample
		pat = &patternOf(ps.pattern);
		restart();
		st = patternClock.process(0, *pat, beatsPerBar, offset);
	}
	playStep = st.step;
	playFrac = float(st.frac);
	if (!l) {
		for (int id = 0; id < OUTPUTS_LEN; id++) outputs[id].setVoltage(0.f);
		outputs[END_OUTPUT].setVoltage(endPulse.process(args.sampleTime) ? 10.f : 0.f);
		patternVoices.reset();
		internalDelay = -1;
		heldSlice = -1;
		ratchet.cancel();
		for (int v = 0; v < PatternVoices::kVoices; v++) { playheads[v] = -1.f; playingSlice[v] = -1; }
		return;
	}
	const PatternOptions& po = pat->opt;
	bool stepTrig = false;
	if (st.edge && !stopped) {  // a clip on this step fires by its chance; a fresh start also picks up the clip under it
		const Clip& c = pat->clipAt(st.step);
		if (c.step == st.step ? random::uniform() < c.chance * po.stepChance : st.start) {
			internalSlice = c.slice;
			startElapsed = st.start ? (st.step - c.step + st.frac) * st.stepBeats : 0;
			stepTrig = true;
		}
	}

	// GATE and INDEX, normalled to the pattern's own trigger and PAT.
	const bool indexPatched = inputs[INDEX_INPUT].isConnected();
	bool launch = false;
	if (inputs[GATE_INPUT].isConnected()) {
		launch = gateTrigger.process(inputs[GATE_INPUT].getVoltage(), 0.1f, 1.f);
		if (launch) startElapsed = 0;
	}
	else {
		if (stepTrig) {
			if (indexPatched) internalDelay = kIndexSettle;
			else launch = true;
		}
		if (internalDelay >= 0.f && (internalDelay -= args.sampleTime) < 0.f) launch = true;
	}
	if (launch) {  // the clip sounding at this step sets the length and the time to the next one
		const Clip& c = pat->clipAt(st.step);
		size_t ci = 0;
		while (ci + 1 < pat->clips.size() && pat->clips[ci].step != c.step) ci++;
		PatternVoices::Launch pl;
		pl.semitones = indexPatched ? voltsToSemitones(inputs[INDEX_INPUT].getVoltage()) : internalSlice;
		pl.gapSeconds = pat->gapAfter(ci) * st.stepBeats * timebase.beatPeriod() / mult;
		pl.length = clamp(c.length * po.length * (params[STEP_LENGTH_PARAM].getValue() + inputs[STEP_LENGTH_INPUT].getVoltage()),
			Pattern::kMinLength, Pattern::kMaxLength);
		pl.elapsedBeats = startElapsed;
		ratchet.cancel();
		const RatchetSpec rs = ratchetFor(c, params[RATCHET_PARAM].getValue() + inputs[RATCHET_INPUT].getVoltage(),
			params[REPEAT_PARAM].getValue() + inputs[REPEAT_INPUT].getVoltage());
		if (rs.repeat > 1 && startElapsed == 0) {  // hits up to the last play once each; the last plays on as the clip
			const double interval = st.stepBeats / rs.hits;
			ratchet.start(patternBeat, interval, rs.repeat);
			ratchetLaunch = pl;
			pl.gapSeconds = interval * timebase.beatPeriod() / mult;
			ratchetGap = ratchetLaunch.gapSeconds - (rs.repeat - 1) * pl.gapSeconds;  // what the last hit has left
			pl.length = std::min(pl.length, 1.f);
		}
		startElapsed = 0;
		patternVoices.launch(pl);
	}
	else if (ratchet.process(patternBeat)) {
		PatternVoices::Launch pl = ratchetLaunch;
		const double gap = ratchet.interval() * timebase.beatPeriod() / mult;
		if (ratchet.remaining() > 0) {
			pl.gapSeconds = gap;
			pl.length = std::min(pl.length, 1.f);
		}
		else pl.gapSeconds = std::max(gap, ratchetGap);
		patternVoices.launch(pl);
	}

	if (paramDivider.process()) {  // knob-only values change slowly
		VoiceParams& g = globalParams;
		g.tail = tailChoices()[std::min(size_t(tailMode.load()), tailChoices().size() - 1)].mode;
		g.quality = eco ? &SincTable::eco() : &SincTable::hq();
		g.filter = FilterType::Off;
		g.retriggerPerNote = retriggerPerNote;
		g.loopXfade = loopXfade;
		g.transientPreserve = transientPreserve;
		g.stretchTail = stretchTail;
	}
	VoiceParams vp = globalParams;
	vp.pitch = knob(PITCH_PARAM) + inputs[VOCT_INPUT].getVoltage() * 12.f + po.pitch;
	vp.gain = 0.f;
	vp.decay = 1.f;

	const VoiceOut o = patternVoices.process(patternBeat, timebase.beatPeriod() / mult, *l, vp, args.sampleRate);
	if (o.trig) trigPulse.trigger(1e-3f);
	const bool trig = trigPulse.process(args.sampleTime), end = endPulse.process(args.sampleTime);
	if (o.slice >= 0) heldSlice = o.slice;
	if (size_t(heldSlice) >= l->slices.size()) heldSlice = -1;  // the slices were edited away
	const SliceParams none;
	const SliceParams& sp = heldSlice >= 0 ? l->slices[size_t(heldSlice)].p : none;
	outputs[LEFT_OUTPUT].setVoltage(5.f * o.left);
	outputs[RIGHT_OUTPUT].setVoltage(5.f * o.right);
	outputs[SLICE_OUTPUT].setVoltage(semitonesToVolts(std::max(heldSlice, 0)));
	outputs[PAT_OUTPUT].setVoltage(semitonesToVolts(internalSlice));
	outputs[TRIG_OUTPUT].setVoltage(trig ? 10.f : 0.f);
	outputs[END_OUTPUT].setVoltage(end ? 10.f : 0.f);
	outputs[CV_A_OUTPUT].setVoltage(clamp(sp.cvA, -10.f, 10.f));
	outputs[CV_B_OUTPUT].setVoltage(clamp(sp.cvB, -10.f, 10.f));
	for (int v = 0; v < PatternVoices::kVoices; v++) {
		const bool on = patternVoices.playing(v);
		playingSlice[v] = on ? patternVoices.slice(v) : -1;
		playheads[v] = on ? float(patternVoices.voice(v).player().position()) : -1.f;
	}
}

void Spools::onSave(const SaveEvent& e) {
	if (!embedAudio) return;
	for (int i = 0; i < kSlots; i++) saveSlot(i);
}

void Spools::saveSlot(int i) {
	Slot& s = slots[i];
	auto l = s.loop();
	if (s.generation == s.savedGeneration) return;
	if (!l) {
		const std::string old = system::join(getPatchStorageDirectory(), embedName(i));
		if (system::isFile(old)) system::remove(old);
		s.savedGeneration = s.generation;
		return;
	}
	std::string dir = createPatchStorageDirectory(), path = system::join(dir, embedName(i));
	if (l->audio->seconds() > kMaxEmbedSeconds) {
		system::remove(path);
		s.savedGeneration = s.generation;
		return;
	}
	LoopMeta meta;
	meta.hasAcid = true;
	meta.bpm = l->bpm;
	meta.beats = uint32_t(std::lround(l->beats()));
	meta.meterNum = uint16_t(l->meterNum);
	meta.meterDen = uint16_t(l->meterDen);
	for (auto& s : l->slices) meta.cues.push_back({uint32_t(s.start), ""});
	meta.spls = splsChunk(*l);
	auto bytes = writeWav(*l->audio, meta, SampleFormat::Float32);
	if (spools::writeFile(path, bytes.data(), bytes.size())) s.savedGeneration = s.generation;
}

json_t* sliceParamsToJson(const SliceParams& p) {
	json_t* j = json_object();
	auto num = [&](const char* k, float v) { if (v != 0.f) json_object_set_new(j, k, json_real(v)); };
	num("startTrim", p.startTrim);
	num("endTrim", p.endTrim);
	num("gain", p.gain);
	num("pan", p.pan);
	num("pitch", p.pitch);
	num("cutoff", p.cutoff);
	num("res", p.res);
	num("xfade", p.xfade);
	num("decay", p.decay);
	num("loopStart", p.loopStart);
	num("loopEnd", p.loopEnd);
	num("cvA", p.cvA);
	num("cvB", p.cvB);
	if (p.mute) json_object_set_new(j, "mute", json_true());
	if (p.pingPong) json_object_set_new(j, "pingPong", json_true());
	if (p.reverse) json_object_set_new(j, "reverse", json_true());
	if (p.tail != TailMode::Inherit) json_object_set_new(j, "tail", json_integer(int(p.tail)));
	return j;
}

void sliceParamsFromJson(json_t* j, SliceParams& p) {
	auto num = [&](const char* k, float& v) { if (json_t* x = json_object_get(j, k)) v = float(json_number_value(x)); };
	num("startTrim", p.startTrim);
	num("endTrim", p.endTrim);
	num("gain", p.gain);
	num("pan", p.pan);
	num("pitch", p.pitch);
	num("cutoff", p.cutoff);
	num("res", p.res);
	num("xfade", p.xfade);
	num("decay", p.decay);
	num("loopStart", p.loopStart);
	num("loopEnd", p.loopEnd);
	num("cvA", p.cvA);
	num("cvB", p.cvB);
	p.mute = json_is_true(json_object_get(j, "mute"));
	p.pingPong = json_is_true(json_object_get(j, "pingPong"));
	p.reverse = json_is_true(json_object_get(j, "reverse"));
	if (json_t* t = json_object_get(j, "tail")) p.tail = TailMode(clamp(int(json_integer_value(t)), 0, int(TailMode::Stretch)));
}

std::string splsChunk(const Loop& l) {
	json_t* root = json_object();
	json_object_set_new(root, "version", json_integer(1));
	json_t* slices = json_array();
	for (auto& s : l.slices) json_array_append_new(slices, sliceParamsToJson(s.p));
	json_object_set_new(root, "slices", slices);
	char* text = json_dumps(root, JSON_COMPACT);
	std::string out = text ? text : "";
	free(text);
	json_decref(root);
	return out;
}

void applySpls(Loop& l) {
	if (l.spls.empty()) return;
	json_error_t err;
	json_t* root = json_loads(l.spls.c_str(), 0, &err);
	if (!root) return;
	size_t i;
	json_t* js;
	json_array_foreach(json_object_get(root, "slices"), i, js)
		if (i < l.slices.size()) sliceParamsFromJson(js, l.slices[i].p);
	json_decref(root);
}

json_t* Spools::dataToJson() {
	json_t* root = json_object();
	json_object_set_new(root, "ppqn", json_integer(ppqn));
	json_object_set_new(root, "eco", json_boolean(eco));
	json_object_set_new(root, "embedAudio", json_boolean(embedAudio));
	json_object_set_new(root, "writeSidecars", json_boolean(writeSidecars));
	json_object_set_new(root, "retriggerPerNote", json_boolean(retriggerPerNote));
	json_object_set_new(root, "loopXfade", json_real(loopXfade));
	json_object_set_new(root, "transientPreserve", json_real(transientPreserve));
	json_object_set_new(root, "stretchTail", json_real(stretchTail));
	json_object_set_new(root, "barBeats", json_real(barBeats));
	json_object_set_new(root, "tail", json_integer(tailMode));
	json_object_set_new(root, "internalBpm", json_real(internalBpm));
	json_object_set_new(root, "accent", json_integer(accent));
	json_object_set_new(root, "folderEnd", json_integer(folderEnd));
	if (!browseRoot.empty()) json_object_set_new(root, "browseRoot", json_string(browseRoot.c_str()));
	json_object_set_new(root, "waveColour", json_integer(waveColour));
	json_object_set_new(root, "sliceTab", json_integer(sliceTab));
	json_object_set_new(root, "displayPage", json_integer(displayPage));
	json_object_set_new(root, "viewStart", json_real(viewStart));
	json_object_set_new(root, "viewSpan", json_real(viewSpan));
	json_t* js = json_object();
	json_object_set_new(js, "mode", json_integer(int(slicing.mode)));
	json_object_set_new(js, "gridBeats", json_real(slicing.gridBeats));
	json_object_set_new(js, "sensitivity", json_real(slicing.sensitivity));
	json_object_set_new(js, "snap", json_real(slicing.snap));
	json_object_set_new(root, "slicing", js);
	json_object_set_new(root, "cropUnit", json_integer(int(cropUnit)));
	json_t* slotsJ = json_array();
	for (Slot& s : slots) {
		auto l = s.loop();
		json_t* j = json_null();
		if (l) {
			j = loopToJson(*l, true);
			json_object_set_new(j, "path", json_string(l->sourcePath.c_str()));
			json_object_set_new(j, "pattern", json_integer(s.pattern));
		}
		json_array_append_new(slotsJ, j);
	}
	json_object_set_new(root, "slots", slotsJ);
	json_object_set_new(root, "editSlot", json_integer(editSlot));
	json_object_set_new(root, "playSlot", json_integer(playSlot));
	return root;
}

json_t* patternsToJson(const PatternBank& bank) {
	json_t* a = json_array();
	for (auto& p : bank) {
		json_t* jp = json_object();
		json_object_set_new(jp, "steps", json_integer(p.steps));
		json_t* clips = json_array();
		for (auto& c : p.clips)
			json_array_append_new(clips, json_pack("[iififi]", c.step, c.slice, double(c.length), double(c.chance), c.rate, c.repeat));
		json_object_set_new(jp, "clips", clips);
		const PatternOptions& o = p.opt;
		json_object_set_new(jp, "opt", json_pack("{si si sb si si si si si sf sf sf sf sf sf si}", "grid", o.grid, "startAt", o.startAt,
			"continue", o.continuePhase, "loopFrom", o.loopFrom, "loopTo", o.loopTo, "loops", o.loops, "end", o.endAction,
			"alt", o.altAction, "endChance", double(o.endChance), "stepChance", double(o.stepChance), "pitch", double(o.pitch),
			"length", double(o.length), "offset", double(o.offset), "rate", double(o.rate), "mult", o.mult));
		json_array_append_new(a, jp);
	}
	return a;
}

void patternsFromJson(json_t* j, PatternBank& bank) {
	size_t i;
	json_t* jp;
	json_array_foreach(j, i, jp) {
		if (i >= bank.size()) break;
		Pattern p;
		p.steps = int(json_integer_value(json_object_get(jp, "steps")));
		p.clips.clear();
		size_t k;
		json_t* jc;
		json_array_foreach(json_object_get(jp, "clips"), k, jc) {
			Clip c;
			c.step = int(json_integer_value(json_array_get(jc, 0)));
			c.slice = int(json_integer_value(json_array_get(jc, 1)));
			c.length = float(json_number_value(json_array_get(jc, 2)));
			if (json_array_size(jc) >= 6) {
				c.chance = float(json_number_value(json_array_get(jc, 3)));
				c.rate = int(json_integer_value(json_array_get(jc, 4)));
				c.repeat = int(json_integer_value(json_array_get(jc, 5)));
			}
			p.clips.push_back(c);
		}
		if (json_t* jo = json_object_get(jp, "opt")) {
			PatternOptions& o = p.opt;
			auto num = [&](const char* key, float def) { json_t* x = json_object_get(jo, key); return x ? float(json_number_value(x)) : def; };
			auto integer = [&](const char* key, int def) { json_t* x = json_object_get(jo, key); return x ? int(json_integer_value(x)) : def; };
			o.grid = integer("grid", o.grid);
			o.startAt = integer("startAt", o.startAt);
			o.continuePhase = json_is_true(json_object_get(jo, "continue"));
			o.loopFrom = integer("loopFrom", o.loopFrom);
			o.loopTo = integer("loopTo", o.loopTo);
			o.loops = integer("loops", o.loops);
			o.endAction = integer("end", o.endAction);
			o.altAction = integer("alt", o.altAction);
			o.endChance = num("endChance", o.endChance);
			o.stepChance = num("stepChance", o.stepChance);
			o.pitch = num("pitch", o.pitch);
			o.length = num("length", o.length);
			o.offset = num("offset", o.offset);
			o.rate = num("rate", o.rate);
			o.mult = integer("mult", o.mult);
		}
		p.normalize();
		bank[i] = p;
	}
}

json_t* loopToJson(const Loop& l, bool withPatterns) {
	json_t* j = json_object();
	json_object_set_new(j, "cropStart", json_integer(json_int_t(l.crop.start)));
	json_object_set_new(j, "cropEnd", json_integer(json_int_t(l.crop.end)));
	json_object_set_new(j, "bpm", json_real(l.bpm));
	json_object_set_new(j, "bpmKnown", json_boolean(l.bpmKnown));
	json_object_set_new(j, "meterNum", json_integer(l.meterNum));
	json_object_set_new(j, "meterDen", json_integer(l.meterDen));
	json_object_set_new(j, "regionStart", json_integer(json_int_t(l.regionStart)));
	json_object_set_new(j, "regionEnd", json_integer(json_int_t(l.regionEnd)));
	json_object_set_new(j, "sliced", json_integer(int(l.sliced)));
	json_t* slices = json_array();
	for (auto& s : l.slices) {
		json_t* js = sliceParamsToJson(s.p);
		json_object_set_new(js, "start", json_integer(json_int_t(s.start)));
		json_array_append_new(slices, js);
	}
	json_object_set_new(j, "slices", slices);
	if (withPatterns && !std::all_of(l.patterns.begin(), l.patterns.end(), [](const Pattern& p) { return p.isDefault(); }))
		json_object_set_new(j, "patterns", patternsToJson(l.patterns));
	return j;
}

std::shared_ptr<SavedLoop> savedLoopFromJson(json_t* j) {
	if (!json_is_object(j)) return nullptr;
	auto saved = std::make_shared<SavedLoop>();
	auto integer = [&](const char* k, size_t def) { json_t* x = json_object_get(j, k); return x ? size_t(std::max<json_int_t>(0, json_integer_value(x))) : def; };
	saved->crop = {integer("cropStart", 0), integer("cropEnd", 0)};
	saved->bpm = json_number_value(json_object_get(j, "bpm"));
	saved->bpmKnown = json_is_true(json_object_get(j, "bpmKnown"));
	saved->meterNum = int(integer("meterNum", 4));
	saved->meterDen = int(integer("meterDen", 4));
	saved->regionStart = integer("regionStart", 0);
	saved->regionEnd = integer("regionEnd", 0);
	if (json_t* x = json_object_get(j, "sliced")) saved->sliced = clamp(int(json_integer_value(x)), 0, int(SliceSource::Whole));
	size_t i;
	json_t* js;
	json_array_foreach(json_object_get(j, "slices"), i, js) {
		Slice s;
		s.start = size_t(std::max<json_int_t>(0, json_integer_value(json_object_get(js, "start"))));
		sliceParamsFromJson(js, s.p);
		saved->slices.push_back(s);
	}
	patternsFromJson(json_object_get(j, "patterns"), saved->patterns);
	return saved;
}

void Spools::dataFromJson(json_t* root) {
	if (json_t* x = json_object_get(root, "ppqn")) ppqn = clamp(int(json_integer_value(x)), 1, 96);
	if (json_t* x = json_object_get(root, "eco")) eco = json_is_true(x);
	if (json_t* x = json_object_get(root, "embedAudio")) embedAudio = json_is_true(x);
	if (json_t* x = json_object_get(root, "writeSidecars")) writeSidecars = json_is_true(x);
	if (json_t* x = json_object_get(root, "retriggerPerNote")) retriggerPerNote = json_is_true(x);
	if (json_t* x = json_object_get(root, "loopXfade")) loopXfade = float(json_number_value(x));
	if (json_t* x = json_object_get(root, "transientPreserve")) transientPreserve = float(json_number_value(x));
	if (json_t* x = json_object_get(root, "stretchTail")) stretchTail = float(json_number_value(x));
	if (json_t* x = json_object_get(root, "barBeats")) barBeats = clamp(float(json_number_value(x)), 0.f, 64.f);
	if (json_t* x = json_object_get(root, "displayPage")) displayPage = int(json_integer_value(x));
	if (json_t* x = json_object_get(root, "viewSpan")) viewSpan = clamp(float(json_number_value(x)), 0.001f, 1.f);
	if (json_t* x = json_object_get(root, "viewStart")) viewStart = clamp(float(json_number_value(x)), 0.f, 1.f - viewSpan);
	// Before 2.15 the tail mode was a panel selector.
	json_t* tail = json_object_get(root, "tail");
	tailMode = clamp(tail ? int(json_integer_value(tail)) : int(params[UNUSED_TAIL_PARAM].getValue()), 0, int(tailChoices().size()) - 1);
	if (json_t* x = json_object_get(root, "sliceTab")) sliceTab = clamp(int(json_integer_value(x)), 0, kSliceTabs);
	if (json_t* x = json_object_get(root, "waveColour")) waveColour = clamp(int(json_integer_value(x)), 0, 1);
	if (json_t* x = json_object_get(root, "folderEnd")) folderEnd = clamp(int(json_integer_value(x)), 0, int(FolderEnd::Walk));
	if (json_t* x = json_object_get(root, "browseRoot")) browseRoot = json_string_value(x) ? json_string_value(x) : "";
	if (json_t* x = json_object_get(root, "accent")) accent = clamp(int(json_integer_value(x)), 0, kAccents - 1);
	if (json_t* js = json_object_get(root, "slicing")) {
		slicing.mode = SliceMode(clamp(int(json_integer_value(json_object_get(js, "mode"))), 0, 2));
		if (json_t* x = json_object_get(js, "gridBeats")) slicing.gridBeats = std::min(std::max(json_number_value(x), 1.0 / 64), 4.0);
		if (json_t* x = json_object_get(js, "sensitivity")) slicing.sensitivity = clamp(float(json_number_value(x)), 0.f, 1.f);
		if (json_t* x = json_object_get(js, "snap")) slicing.snap = clamp(float(json_number_value(x)), 0.f, 1.f);
	}
	if (json_t* x = json_object_get(root, "cropUnit")) cropUnit = CropSpec::Unit(clamp(int(json_integer_value(x)), 0, 2));
	auto restore = [&](json_t* j, int slot) {
		if (!json_is_object(j)) return;
		Slot& s = slots[slot];
		s.pattern = clamp(int(json_integer_value(json_object_get(j, "pattern"))), 0, kPatterns - 1);
		json_t* path = json_object_get(j, "path");
		load(path ? json_string_value(path) : "", savedLoopFromJson(j), slot);
		s.savedGeneration = s.generation + 1;  // the embedded file on disk already matches what we are loading
	};
	if (json_t* a = json_object_get(root, "slots")) {
		size_t i;
		json_t* j;
		json_array_foreach(a, i, j) if (i < size_t(kSlots)) restore(j, int(i));
	}
	else if (json_t* j = json_object_get(root, "loop")) {  // before 2.14: one loop, played at its own tempo
		restore(j, 0);
		if (json_t* bpm = json_object_get(j, "bpm")) legacyRateBpm = float(json_number_value(bpm));
	}
	// Before 2.17 RATE was the tempo in BPM; it becomes the internal tempo and RATE goes to ×1.
	if (json_t* x = json_object_get(root, "internalBpm")) internalBpm = clamp(float(json_number_value(x)), 20.f, 400.f);
	else if (legacyRateBpm > 0) {
		internalBpm = clamp(legacyRateBpm, 20.f, 400.f);
		params[RATE_PARAM].setValue(0.f);
	}
	tempoSet = true;
	legacyRateBpm = 0;
	editSlot = clamp(int(json_integer_value(json_object_get(root, "editSlot"))), 0, kSlots - 1);
	playSlot = clamp(int(json_integer_value(json_object_get(root, "playSlot"))), 0, kSlots - 1);
}
