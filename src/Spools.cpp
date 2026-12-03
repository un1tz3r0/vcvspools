#include "Spools.hpp"
#include <cmath>
#include "core/file.hpp"
#include "core/library.hpp"
#include "core/riff.hpp"
#include "core/units.hpp"

using namespace spools;

const std::vector<TailChoice>& tailChoices() {
	static const std::vector<TailChoice> choices = {{TailMode::Ring, "Ring"}, {TailMode::Cut, "Cut"}, {TailMode::Loop, "Loop"}, {TailMode::Stretch, "Stretch"}};
	return choices;
}

static std::vector<std::string> tailNames() {
	std::vector<std::string> names;
	for (auto& t : tailChoices()) names.push_back(t.name);
	return names;
}

// SLICE selector positions: OFF, AUTO (onsets), then grids of 1/4 .. 1/32.
static const std::vector<std::string> kSliceLabels = {"Off", "Auto (onsets)", "1/4", "1/8", "1/16", "1/32"};
static const double kSliceGrid[] = {0, 0, 1, 0.5, 0.25, 0.125};

// DECAY knob 0..1, shown as the time to silence.
struct DecayQuantity : ParamQuantity {
	std::string getDisplayValueString() override {
		const float v = getValue();
		if (v >= 1.f) return "Full";
		const float s = decayEnvelope(v).d;
		return s < 1.f ? string::f("%.0f ms", s * 1000.f) : string::f("%.2f s", s);
	}
};

Spools::Spools() {
	config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
	configParam(START_PARAM, 0.f, 1.f, 0.f, "Start slice", "%", 0.f, 100.f);
	configParam(LENGTH_PARAM, 1.f, 64.f, 1.f, "Length", " slices")->snapEnabled = true;
	configParam(PITCH_PARAM, -24.f, 24.f, 0.f, "Pitch", " st");
	configParam(VOLUME_PARAM, 0.f, 2.f, 1.f, "Level", " dB", -10.f, 20.f);
	configParam<DecayQuantity>(DECAY_PARAM, 0.f, 1.f, 1.f, "Decay");
	configSwitch(FILTER_TYPE_PARAM, 0.f, 3.f, 0.f, "Filter", {"Off", "Low-pass", "Band-pass", "High-pass"});
	configParam(CUTOFF_PARAM, -4.f, 6.f, 6.f, "Cutoff", " Hz", 2.f, 261.6256f);
	configParam(RES_PARAM, 0.f, 1.f, 0.f, "Resonance", "%", 0.f, 100.f);
	configSwitch(MODE_PARAM, 0.f, 1.f, 0.f, "Mode", {"Note", "Loop"});
	configSwitch(TAIL_PARAM, 0.f, float(tailChoices().size() - 1), 0.f, "Tail", tailNames());
	configSwitch(DIRECTION_PARAM, 0.f, 3.f, 0.f, "Direction", {"Forward", "Reverse", "Ping-pong", "Random"});
	configSwitch(SLICE_PARAM, 0.f, float(kSliceLabels.size() - 1), 1.f, "Slice on load", kSliceLabels);
	configParam(LOOP_COUNT_PARAM, 0.f, 16.f, 0.f, "Loop count (0 = forever)")->snapEnabled = true;
	struct { int att, knob; } atts[] = {{START_ATT_PARAM, START_PARAM}, {LENGTH_ATT_PARAM, LENGTH_PARAM}, {PITCH_ATT_PARAM, PITCH_PARAM},
		{DECAY_ATT_PARAM, DECAY_PARAM}, {CUTOFF_ATT_PARAM, CUTOFF_PARAM}, {RES_ATT_PARAM, RES_PARAM}, {VOLUME_ATT_PARAM, VOLUME_PARAM}};
	for (auto a : atts) configParam(a.att, -1.f, 1.f, 0.f, paramQuantities[a.knob]->name + " CV amount", "%", 0.f, 100.f);
	for (int id = 0; id < PARAMS_LEN; id++)
		if (!paramQuantities[id] || paramQuantities[id]->name.empty()) {
			configParam(id, 0.f, 1.f, 0.f, "Unused");
			paramQuantities[id]->randomizeEnabled = false;
		}

	configInput(VOCT_INPUT, "Slice offset (1 V/oct, C4 = start slice)");
	configInput(GATE_INPUT, "Gate / trigger");
	configInput(CLOCK_INPUT, "Clock");
	configInput(RESET_INPUT, "Reset (trigger: restart at the start slice on the next clock)");
	configInput(RUN_INPUT, "Run (gate; unpatched = always running)");
	configInput(START_INPUT, "Start slice CV");
	configInput(LENGTH_INPUT, "Length CV");
	configInput(PITCH_INPUT, "Pitch CV (1 V/oct)");
	configInput(DECAY_INPUT, "Decay CV (10 V = full range)");
	configInput(CUTOFF_INPUT, "Cutoff CV (1 V/oct at 100%)");
	configInput(RES_INPUT, "Resonance CV (10 V = 100%)");
	configInput(VOLUME_INPUT, "Level CV");
	configOutput(LEFT_OUTPUT, "Left");
	configOutput(RIGHT_OUTPUT, "Right");
	configOutput(SLICE_OUTPUT, "Slice index (1/12 V per slice)");
	configOutput(TRIG_OUTPUT, "Slice start trigger");
	configOutput(EOC_OUTPUT, "End of phrase");
	for (int c = 0; c < kMaxVoices; c++) { playingSlice[c] = -1; playheads[c] = -1.f; }
	paramDivider.setDivision(32);
	paramDivider.clock = 31;  // read the knobs on the first sample
	worker.reset(new Worker);
}

Spools::~Spools() { worker.reset(); }

void Spools::publish(std::shared_ptr<const Loop> l, int slot) {
	Slot& s = slots[slot < 0 ? editSlot : slot];
	s.exchange.publish(std::move(l));
	s.generation++;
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
			std::string text = compactJson(loopToJson(*l));
			// A fresh auto-slice is written out at once; anything else only once it is edited.
			if (l->sliced == SliceSource::Auto && !saved) writeSidecar(st, path, text);
			{
				std::lock_guard<std::mutex> lock(statusMutex);
				st.sidecarText = text;
				status.clear();
			}
			st.sidecarReadOnly = false;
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

void Spools::browse(int delta) {
	refreshFolder(true);
	const int i = stepIndex(folderIndex(), int(folderLoops.size()), delta);
	if (i >= 0) load(system::join(folderDir, folderLoops[i]));
}

void Spools::writeSidecar(Slot& s, const std::string& audioPath, std::string text) {
	if (!writeSidecars || audioPath.empty()) return;
	const FileStamp stamp = fileStamp(audioPath);
	if (!stamp.ok) return;  // playing from the embedded copy: the original is gone
	json_t* root = json_object();
	json_object_set_new(root, "version", json_integer(1));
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
		std::string text = compactJson(loopToJson(*l));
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
	if (num("version") == 1 && stamp.ok && uint64_t(num("size")) == stamp.size && num("mtime") == stamp.mtime)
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
	ppqn = 1;
	eco = false;
	embedAudio = true;
	writeSidecars = true;
	retriggerPerNote = false;
	loopXfade = 0.01f;
	transientPreserve = 1;
	stretchTail = 1;
	barBeats = 0;
	barsPerCycle = 0;
	slicing = {};
	cropUnit = CropSpec::Seconds;
	selection.clear();
	knobsOnSelection = false;
}

void Spools::process(const ProcessArgs& args) {
	// A different file waits for the next phrase start while anything plays (DESIGN §14.3); edits apply at once.
	const Loop* l = slots[playSlot].exchange.acquire([&](const Loop* cur, const Loop* next) {
		if (!cur || next->source == cur->source || phraseEnded) return false;
		bool busy = false;
		for (int c = 0; c < kMaxVoices; c++) {
			busy |= playheads[c] >= 0.f;
			if (int(params[MODE_PARAM].getValue()) == kNoteMode && !gateTriggers[c].isHigh() && inputs[GATE_INPUT].getVoltage(c) >= 1.f) return false;
		}
		return busy;
	});
	phraseEnded = false;
	const bool clockConnected = inputs[CLOCK_INPUT].isConnected();
	const bool edge = clockTrigger.process(inputs[CLOCK_INPUT].getVoltage(), 0.1f, 1.f);
	timebase.setPpqn(ppqn);
	timebase.setFallbackBpm(l ? l->bpm : 120.0);
	timebase.process(clockConnected, edge, args.sampleTime);
	currentBpm = float(timebase.bpm());
	{
		Transport::In in;
		in.runConnected = inputs[RUN_INPUT].isConnected();
		runTrigger.process(inputs[RUN_INPUT].getVoltage(), 0.1f, 1.f);
		in.run = runTrigger.isHigh();
		in.cont = resetTrigger.process(inputs[RESET_INPUT].getVoltage(), 0.1f, 1.f);
		in.clocked = clockConnected;
		in.clockEdge = edge;
		float bb = barBeats;
		double bar = bb > 0 ? bb : l ? 4.0 * l->meterNum / std::max(1, l->meterDen) : 4.0;
		transportState = transport.process(timebase.phase(), in, bar, barsPerCycle);
	}

	const int mode = int(params[MODE_PARAM].getValue());
	const bool transported = mode == kLoopMode;
	if (mode != wasMode) {  // switching modes: silence everything and start clean
		for (int c = 0; c < kMaxVoices; c++) { voices[c].reset(); loopSeqs[c].reset(); }
		wasMode = mode;
	}
	// Loop mode: one transport voice per V/oct channel (each with its own offset); GATE is ignored.
	const int channels = transported ? std::max(1, inputs[VOCT_INPUT].getChannels())
		: std::max({1, inputs[VOCT_INPUT].getChannels(), inputs[GATE_INPUT].getChannels()});
	for (int id = 0; id < OUTPUTS_LEN; id++) outputs[id].setChannels(channels);
	activeChannels = channels;
	if (!l) {
		for (int id = 0; id < OUTPUTS_LEN; id++)
			for (int c = 0; c < channels; c++) outputs[id].setVoltage(0.f, c);
		return;
	}

	auto cv = [&](int input, int att, int c) { return inputs[input].getPolyVoltage(c) * params[att].getValue(); };
	PhraseParams phrase;
	phrase.regionStart = phrase.regionEnd = -1;  // the file's own region
	phrase.direction = Direction(int(params[DIRECTION_PARAM].getValue()));
	phrase.loopCount = int(params[LOOP_COUNT_PARAM].getValue());

	if (paramDivider.process()) {  // knob-only values change slowly; per-voice CV is read every sample below
		VoiceParams& g = globalParams;
		g.tail = tailChoices()[std::min(size_t(params[TAIL_PARAM].getValue()), tailChoices().size() - 1)].mode;
		g.quality = eco ? &SincTable::eco() : &SincTable::hq();
		static const FilterType filters[] = {FilterType::Off, FilterType::LP24, FilterType::BP12, FilterType::HP12};
		g.filter = filters[clamp(int(params[FILTER_TYPE_PARAM].getValue()), 0, 3)];
		g.retriggerPerNote = retriggerPerNote;
		g.loopXfade = loopXfade;
		g.transientPreserve = transientPreserve;
		g.stretchTail = stretchTail;
	}
	VoiceParams vp = globalParams;

	const double beat = timebase.phase(), period = timebase.beatPeriod();
	for (int c = 0; c < channels; c++) {
		float startFrac = params[START_PARAM].getValue() + cv(START_INPUT, START_ATT_PARAM, c) * 0.1f;
		int r0, rn;
		phrase.region(*l, r0, rn);
		phrase.startSlice = r0 + int(std::lround(clamp(startFrac, 0.f, 1.f) * float(rn - 1)));
		phrase.length = int(clamp(std::round(params[LENGTH_PARAM].getValue() + cv(LENGTH_INPUT, LENGTH_ATT_PARAM, c) * 6.4f), 1.f, 64.f));
		vp.pitch = knob(PITCH_PARAM) + cv(PITCH_INPUT, PITCH_ATT_PARAM, c) * 12.f;
		float vol = std::max(0.f, knob(VOLUME_PARAM) + cv(VOLUME_INPUT, VOLUME_ATT_PARAM, c) * 0.2f);
		vp.gain = 20.f * std::log10(std::max(vol, 1e-5f));
		vp.cutoff = knob(CUTOFF_PARAM) + cv(CUTOFF_INPUT, CUTOFF_ATT_PARAM, c);
		vp.res = clamp(knob(RES_PARAM) + cv(RES_INPUT, RES_ATT_PARAM, c) * 0.1f, 0.f, 1.f);
		vp.decay = clamp(knob(DECAY_PARAM) + cv(DECAY_INPUT, DECAY_ATT_PARAM, c) * 0.1f, 0.f, 1.f);

		float gateV = inputs[GATE_INPUT].getVoltage(c);
		bool rising = gateTriggers[c].process(gateV, 0.1f, 1.f);
		bool gate = gateTriggers[c].isHigh();
		int semis = voltsToSemitones(inputs[VOCT_INPUT].getVoltage(c));

		const auto& ts = transportState;
		VoiceOut o = transported ? voices[c].play(loopSeqs[c].process(ts.loopBeat, ts.running, ts.reset, semis, *l, phrase), period, *l, vp, args.sampleRate)
			: voices[c].process(beat, period, gate, rising, semis, *l, phrase, vp, args.sampleRate);
		if (o.trig) trigPulses[c].trigger(1e-3f);
		if (o.eoc) { eocPulses[c].trigger(1e-3f); phraseEnded = true; }
		outputs[LEFT_OUTPUT].setVoltage(5.f * o.left, c);
		outputs[RIGHT_OUTPUT].setVoltage(5.f * o.right, c);
		outputs[SLICE_OUTPUT].setVoltage(o.slice >= 0 ? semitonesToVolts(o.slice) : 0.f, c);
		outputs[TRIG_OUTPUT].setVoltage(trigPulses[c].process(args.sampleTime) ? 10.f : 0.f, c);
		outputs[EOC_OUTPUT].setVoltage(eocPulses[c].process(args.sampleTime) ? 10.f : 0.f, c);
		playingSlice[c] = o.playing ? o.slice : -1;
		playheads[c] = o.playing ? float(voices[c].player().position()) : -1.f;
	}
	for (int c = channels; c < kMaxVoices; c++) {
		if (playheads[c] >= 0.f) { voices[c].reset(); playheads[c] = -1.f; playingSlice[c] = -1; }
		loopSeqs[c].reset();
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
	json_object_set_new(root, "barsPerCycle", json_integer(barsPerCycle));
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
		for (auto& c : p.clips) json_array_append_new(clips, json_pack("[iif]", c.step, c.slice, double(c.length)));
		json_object_set_new(jp, "clips", clips);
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
		json_array_foreach(json_object_get(jp, "clips"), k, jc)
			p.clips.push_back({int(json_integer_value(json_array_get(jc, 0))), int(json_integer_value(json_array_get(jc, 1))),
				float(json_number_value(json_array_get(jc, 2)))});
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
	// Before 2.12 the mode was a setting rather than a panel selector.
	if (json_t* x = json_object_get(root, "mode")) params[MODE_PARAM].setValue(json_integer_value(x) == kLoopMode ? 1.f : 0.f);
	if (json_t* x = json_object_get(root, "barsPerCycle")) barsPerCycle = clamp(int(json_integer_value(x)), 0, 64);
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
	else restore(json_object_get(root, "loop"), 0);  // before 2.14: one loop
	editSlot = clamp(int(json_integer_value(json_object_get(root, "editSlot"))), 0, kSlots - 1);
	playSlot = clamp(int(json_integer_value(json_object_get(root, "playSlot"))), 0, kSlots - 1);
}
