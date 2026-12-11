#include "Spindles.hpp"
#include "StateJson.hpp"
#include "core/file.hpp"
#include "core/riff.hpp"
#include "core/library.hpp"

using namespace spindles;
using LoopModel = spindles::Model;  // rack::Model is the other Model in scope

namespace {

// Settings whose change needs a new crop, or new slices.
bool cropChanged(const LoopSettings& a, const LoopSettings& b) { return a.startOfs != b.startOfs || a.endOfs != b.endOfs; }
bool sliceChanged(const LoopSettings& a, const LoopSettings& b) {
	return a.bars != b.bars || a.bpmMin != b.bpmMin || a.bpmMax != b.bpmMax || a.grid.perBeat != b.grid.perBeat ||
		a.grid.snapBeats != b.grid.snapBeats || a.grid.strength != b.grid.strength || a.fileSlices != b.fileSlices;
}

// A new file keeps the player's preferences but not the previous loop's crop, bars and window.
LoopSettings forNewFile(LoopSettings s) {
	s.startOfs = s.endOfs = 0;
	s.bars = 0;
	s.fileSlices = true;
	s.first = 0;
	s.last = -1;
	s.sliceOfs = 0;
	return s;
}

}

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
	for (int i : {VOLUME_PARAM, PITCH_PARAM, FILTER_PARAM, RES_PARAM}) getParamQuantity(i)->randomizeEnabled = false;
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
	worker.reset(new spools::Worker);
	exchange.publish(std::make_shared<const LoopModel>());
}

Spindles::~Spindles() { worker.reset(); }

void Spindles::onReset() {
	{
		std::lock_guard<std::mutex> lock(editMutex);
		publishLocked(std::make_shared<LoopModel>());
	}
	follow = savePoints = referenceOnly = false;
	currentSlice = 0;
	ppqnIndex = 2;
}

// ---- audio thread ----

void Spindles::process(const ProcessArgs& args) {
	const LoopModel* main = exchange.acquire();
	const LoopModel* pv = previewExchange.acquire();
	const bool previewNow = previewOn && pv && pv->loaded;
	const LoopModel* m = previewNow ? pv : main;
	const bool gatePatched = inputs[GATE_INPUT].isConnected();
	bool restart = false, startRun = false;
	if (m != current) {
		if (!m || !current || m->loaded != current->loaded) voices.kill();
		restart = m && current && m->loaded && current->loaded && m->loaded->path != current->loaded->path;
		current = m;
	}
	if (previewNow != previewWas) {  // a preview starts the transport if it was stopped, and stops it again
		previewWas = previewNow;
		restart = true;
		if (previewNow && !transport.isRunning() && !gatePatched) startRun = previewStartedRun = true;
		else if (!previewNow && previewStartedRun) {
			previewStartedRun = false;
			transport.setRunning(false);
			voices.stopAll();
		}
	}
	const bool hasLoop = m && m->loaded && m->st.count() > 0 && m->framesPerBeat() > 0;
	const bool mainLoop = main && main->loaded && main->fit.bpm > 0;

	Transport::In ti;
	ti.clockPatched = inputs[CLOCK_INPUT].isConnected();
	ti.clockEdge = clockIn.process(inputs[CLOCK_INPUT].getVoltage(), 0.1f, 1.f);
	ti.runPatched = inputs[RUN_INPUT].isConnected();
	ti.runHigh = inputs[RUN_INPUT].getVoltage() >= 1.f;
	ti.playToggle = playButton.process(params[PLAY_PARAM].getValue()) || playRequest.exchange(false) || startRun;
	ti.resetEdge = resetIn.process(inputs[RESET_INPUT].getVoltage(), 0.1f, 1.f);
	ti.keepTime = keepTime;
	ti.mult = multiplier(params[MULT_PARAM].getValue(), inputs[MULT_INPUT].getVoltage(), params[MULT_MODE_PARAM].getValue() > 0.5f);
	ti.bpm = previewNow && mainLoop ? main->fit.bpm : hasLoop ? m->fit.bpm : 120;  // a preview plays at the loop's tempo
	ti.ppqn = kPpqnChoices[clamp(ppqnIndex.load(), 0, 3)];
	const bool wasRunning = transport.isRunning();
	const Transport::Out t = transport.process(ti, args.sampleTime);
	if (previewStartedRun && !transport.isRunning()) previewStartedRun = false;
	if (hasLoop) {
		Playback::In pi;
		pi.gatePatched = gatePatched;
		pi.gateHigh = inputs[GATE_INPUT].getVoltage() >= 1.f;
		const int startCv = int(std::lround(inputs[START_INPUT].getVoltage() * 12.f * params[START_ATTEN_PARAM].getValue()));
		pi.offset = startCv;
		if (gatePatched) pi.offset += int(std::lround(inputs[VOCT_INPUT].getVoltage() * 12.f));
		const int lengthCv = int(std::lround(inputs[LENGTH_INPUT].getVoltage() * 12.f));
		pi.length = clamp(int(params[LENGTH_PARAM].getValue()) + lengthCv, 1, 64);
		startCvSlots = startCv;
		lengthCvSlots = pi.length - int(params[LENGTH_PARAM].getValue());
		lengthSlots = pi.length;
		pi.beatsPerBar = m->loaded->beatsPerBar;
		pi.dt = args.sampleTime;
		pi.restart = restart;
		pi.t = t;
		const Walker::Event e = playback.process(pi, m->st, m->s, m->framesPerBeat());
		if (e.slot >= 0) {
			const int slice = m->st.sliceAt[size_t(e.slot)];
			voices.trigger(m->loaded->loop.get(), m->st, slice, args.sampleRate);
			trigPulse.trigger(1e-3f);
			sliceVolts = slice / 12.f;
			playingSlice = slice;
			playingSlot = e.slot;
		}
		if (e.wrapped) resetPulse.trigger(1e-3f);
		if (e.ended && !gatePatched) transport.setRunning(false);
		keepTime = gatePatched && playback.needsTime();
		if (!gatePatched && wasRunning && !transport.isRunning()) voices.stopAll();
	}
	else keepTime = false;
	if (t.reset) resetPulse.trigger(1e-3f);
	if (t.clockTick) clockPulse.trigger(1e-3f);

	voices.setPitchMod(inputs[PMOD_INPUT].getVoltage() * 12.f * params[PMOD_ATTEN_PARAM].getValue());
	float l = 0, r = 0;
	voices.process(l, r);
	outputs[L_OUTPUT].setVoltage(5.f * l);
	outputs[R_OUTPUT].setVoltage(5.f * r);
	outputs[SLICE_OUTPUT].setVoltage(sliceVolts);
	outputs[TRIG_OUTPUT].setVoltage(trigPulse.process(args.sampleTime) ? 10.f : 0.f);

	const bool thru = params[SOURCE_PARAM].getValue() < 0.5f;
	const float gen[3] = {clockPulse.process(args.sampleTime) ? 10.f : 0.f, resetPulse.process(args.sampleTime) ? 10.f : 0.f,
		transport.isRunning() ? 10.f : 0.f};
	const int ins[3] = {CLOCK_INPUT, RESET_INPUT, RUN_INPUT}, outs[3] = {CLOCK_OUTPUT, RESET_OUTPUT, RUN_OUTPUT};
	for (int i = 0; i < 3; i++)
		outputs[outs[i]].setVoltage(thru && inputs[ins[i]].isConnected() ? inputs[ins[i]].getVoltage() : gen[i]);
	lights[PLAY_LIGHT].setBrightness(transport.isRunning() ? 1.f : 0.f);

	if (!voices.active() && !playback.needsTime()) playingSlice = playingSlot = -1;
	playFrame = playingSlice >= 0 ? voices.position(playingSlice) : -1.0;
	beat = t.beat;
	tempo = transport.bpm(ti.mult);
	mult = ti.mult;
	running = transport.isRunning();
	extClock = transport.externallyClocked() && ti.clockPatched;
}

// ---- UI thread and worker ----

void Spindles::publishLocked(std::shared_ptr<LoopModel> m) { exchange.publish(std::move(m)); }

void Spindles::edit(const std::function<void(LoopModel&)>& f) {
	std::shared_ptr<LoopModel> next;
	std::shared_ptr<const LoopModel> before;
	{
		std::lock_guard<std::mutex> lock(editMutex);
		before = exchange.latest();
		next = std::make_shared<LoopModel>(*before);
		f(*next);
		publishLocked(next);
	}
	if (!next->loaded) return;
	if (cropChanged(before->s, next->s)) postRecrop(*next);
	else if (sliceChanged(before->s, next->s)) postReslice(*next);
}

// Results are published only if the settings they were computed for are still the latest.
void Spindles::postReslice(const LoopModel& m) {
	worker->post([this, m] {
		LoopModel r = m;
		reslice(r);
		std::lock_guard<std::mutex> lock(editMutex);
		auto latest = exchange.latest();
		if (latest->loaded != m.loaded || sliceChanged(latest->s, m.s) || cropChanged(latest->s, m.s)) return;
		auto next = std::make_shared<LoopModel>(*latest);
		next->fit = r.fit;
		next->fromFile = r.fromFile;
		next->st.setBounds(r.st.bounds);
		publishLocked(next);
	});
}

void Spindles::postRecrop(const LoopModel& m) {
	worker->post([this, m] {
		LoopModel r = m;
		r.loaded = makeLoaded(*m.loaded, loopSpan(m.loaded->source->frames, m.s.startOfs, m.s.endOfs));
		reslice(r);
		std::lock_guard<std::mutex> lock(editMutex);
		auto latest = exchange.latest();
		if (latest->loaded != m.loaded || sliceChanged(latest->s, m.s) || cropChanged(latest->s, m.s)) return;
		auto next = std::make_shared<LoopModel>(*latest);
		next->loaded = r.loaded;
		next->fit = r.fit;
		next->fromFile = r.fromFile;
		next->st.setBounds(r.st.bounds);
		publishLocked(next);
	});
}

// A freshly loaded file's model: its sidecar's settings and slices if it has one, else `base`.
static std::shared_ptr<LoopModel> modelFor(std::shared_ptr<Loaded> file, const LoopSettings& base) {
	auto m = std::make_shared<LoopModel>();
	m->s = base;
	LoopState saved;
	const bool side = readSidecar(file->path, m->s, saved);
	m->loaded = m->s.startOfs || m->s.endOfs ? makeLoaded(*file, loopSpan(file->source->frames, m->s.startOfs, m->s.endOfs)) : file;
	reslice(*m);
	if (side && saved.bounds.back() == m->loaded->loop->frames) m->st = saved;
	return m;
}

void Spindles::preview(const std::string& path) {
	{
		std::lock_guard<std::mutex> lock(statusMutex);
		if (path == previewing) {
			previewing.clear();
			previewOn = false;
			return;
		}
		previewing = path;
	}
	const LoopSettings base = forNewFile(model()->s);
	worker->post([this, path, base] {
		auto still = [&] {
			std::lock_guard<std::mutex> lock(statusMutex);
			return previewing == path;
		};
		if (!still()) return;
		std::string err;
		auto file = loadFile(path, &err);
		auto m = file ? modelFor(file, base) : nullptr;
		std::lock_guard<std::mutex> lock(statusMutex);
		if (previewing != path) return;
		if (!m) {
			previewing.clear();
			previewOn = false;
			error = err;
			return;
		}
		previewExchange.publish(m);
		previewOn = true;
	});
}

void Spindles::stopPreview() {
	std::lock_guard<std::mutex> lock(statusMutex);
	previewing.clear();
	previewOn = false;
}

void Spindles::load(const std::string& path) {
	if (path.empty()) return;
	loading = true;
	const LoopSettings base = forNewFile(model()->s);
	worker->post([this, path, base] {
		std::string err;
		auto file = loadFile(path, &err);
		if (!file) {
			std::lock_guard<std::mutex> lock(statusMutex);
			error = err;
			loading = false;
			return;
		}
		auto m = modelFor(file, base);
		{
			std::lock_guard<std::mutex> lock(editMutex);
			publishLocked(m);
		}
		{
			std::lock_guard<std::mutex> lock(statusMutex);
			error.clear();
		}
		currentSlice = 0;
		loading = false;
	});
}

void Spindles::stepFile(int delta) {
	auto m = model();
	if (!m->loaded || m->loaded->path.empty()) return;
	const std::string path = m->loaded->path;
	worker->post([this, path, delta] {
		spools::DirLister list = [](const std::string& dir) {
			std::vector<spools::DirEntry> out;
			try {
				for (auto& e : system::getEntries(dir)) out.push_back({system::getFilename(e), system::isDirectory(e)});
			}
			catch (...) {}
			return out;
		};
		const std::string next = spools::stepFile(path, delta, spools::FolderEnd::Wrap, system::getDirectory(path), list);
		if (!next.empty() && next != path) load(next);
	});
}

namespace {

struct ModelChange : history::ModuleAction {
	std::shared_ptr<const LoopModel> before, after;
	void apply(const std::shared_ptr<const LoopModel>& m) {
		if (auto* s = dynamic_cast<Spindles*>(APP->engine->getModule(moduleId))) s->restore(m);
	}
	void undo() override { apply(before); }
	void redo() override { apply(after); }
};

}

void Spindles::beginGesture() {
	if (gestureDepth++ == 0) gestureBefore = model();
}

void Spindles::endGesture() {
	if (gestureDepth == 0 || --gestureDepth > 0) return;
	auto after = model();
	if (!gestureBefore || after == gestureBefore) return;
	auto* a = new ModelChange;
	a->moduleId = id;
	a->name = "edit Spindles loop";
	a->before = std::move(gestureBefore);
	a->after = after;
	APP->history->push(a);
}

void Spindles::restore(std::shared_ptr<const LoopModel> m) {
	std::shared_ptr<const LoopModel> before;
	{
		std::lock_guard<std::mutex> lock(editMutex);
		before = exchange.latest();
		exchange.publish(m);
	}
	if (!m->loaded || m->loaded != before->loaded) return;
	if (cropChanged(before->s, m->s)) postRecrop(*m);
	else if (sliceChanged(before->s, m->s)) postReslice(*m);
}

void Spindles::setCurrentSlice(int slice) {
	auto m = model();
	currentSlice = clamp(slice, 0, std::max(0, m->st.count() - 1));
}

void Spindles::exportWav(const std::string& path) {
	auto m = model();
	if (!m->loaded) return;
	worker->post([this, m, path] {
		auto bytes = exportAcidWav(*m->loaded->loop, m->st, m->fit.bpm, m->fit.bars, m->loaded->beatsPerBar);
		if (spools::writeFileAtomic(path, bytes.data(), bytes.size())) relist = true;
	});
}

void Spindles::syncKnobs(const LoopModel& m, int slice) {
	const int ids[4] = {VOLUME_PARAM, PITCH_PARAM, FILTER_PARAM, RES_PARAM};
	auto field = [](SliceValues& v, int i) -> float& { return i == 0 ? v.volume : i == 1 ? v.pitch : i == 2 ? v.filter : v.res; };
	SliceValues v = m.st.values[size_t(slice)];
	if (slice != knobSlice) {
		knobSlice = slice;
		for (int i = 0; i < 4; i++) {
			params[ids[i]].setValue(field(v, i));
			knobSeen[i] = params[ids[i]].getValue();
		}
		return;
	}
	for (int i = 0; i < 4; i++) {
		const float p = params[ids[i]].getValue();
		if (p != knobSeen[i]) {  // turned by hand
			knobSeen[i] = p;
			edit([&](LoopModel& n) {
				if (slice < n.st.count()) field(n.st.values[size_t(slice)], i) = p;
			});
		}
		else if (field(v, i) != knobSeen[i]) {  // changed on the screen
			params[ids[i]].setValue(field(v, i));
			knobSeen[i] = params[ids[i]].getValue();
		}
	}
}

void Spindles::uiStep() {
	if (relist.exchange(false)) browser.refresh();
	auto m = model();
	if (m->loaded && m->loaded->path != loadedPath) {
		loadedPath = m->loaded->path;
		if (system::isFile(loadedPath)) browser.remember(loadedPath);
	}
	if (!m->loaded || m->st.count() == 0) {
		knobSlice = -1;
		return;
	}
	if (follow && playingSlice >= 0 && !previewOn) currentSlice = playingSlice.load();
	const int slice = clamp(currentSlice.load(), 0, m->st.count() - 1);
	syncKnobs(*m, slice);

	m = model();
	const double now = system::getTime();
	if (m.get() != sidecarSeen) {
		if (sidecarSeen) sidecarDue.touch(now);
		sidecarSeen = m.get();
	}
	if (sidecarDue.ready(now) && savePoints) {
		worker->post([this, m] {
			sidecarReadOnly = !writeSidecar(m->loaded->path, m->s, m->st) && system::isFile(m->loaded->path);
		});
	}
}

// ---- patch state ----

json_t* Spindles::dataToJson() {
	json_t* root = json_object();
	auto m = model();
	if (m->loaded) {
		json_object_set_new(root, "path", json_string(m->loaded->path.c_str()));
		json_object_set_new(root, "slices", slicesToJson(m->st));
	}
	json_object_set_new(root, "settings", settingsToJson(m->s));
	json_object_set_new(root, "ppqn", json_integer(ppqnIndex));
	json_object_set_new(root, "follow", json_boolean(follow));
	json_object_set_new(root, "savePoints", json_boolean(savePoints));
	json_object_set_new(root, "referenceOnly", json_boolean(referenceOnly));
	json_object_set_new(root, "currentSlice", json_integer(currentSlice));
	json_object_set_new(root, "browser", browser.toJson());
	return root;
}

void Spindles::dataFromJson(json_t* root) {
	if (json_t* j = json_object_get(root, "ppqn")) ppqnIndex = clamp(int(json_integer_value(j)), 0, 3);
	follow = json_is_true(json_object_get(root, "follow"));
	savePoints = json_is_true(json_object_get(root, "savePoints"));
	referenceOnly = json_is_true(json_object_get(root, "referenceOnly"));
	currentSlice = std::max(0, int(json_integer_value(json_object_get(root, "currentSlice"))));
	browser.fromJson(json_object_get(root, "browser"));
	LoopSettings s;
	settingsFromJson(json_object_get(root, "settings"), s);
	LoopState saved;
	const bool hasSlices = slicesFromJson(json_object_get(root, "slices"), saved);
	json_t* p = json_object_get(root, "path");
	const std::string path = json_is_string(p) ? json_string_value(p) : "";
	if (path.empty()) {
		edit([&](LoopModel& m) { m.s = s; });
		return;
	}
	const std::string embedded = system::join(getPatchStorageDirectory(), "loop.wav");
	loading = true;
	worker->post([this, path, embedded, s, saved, hasSlices] {
		std::string err;
		auto file = system::isFile(path) ? loadFile(path, &err) : nullptr;
		if (!file && system::isFile(embedded)) file = loadFile(path, &err, embedded);
		if (!file) {
			std::lock_guard<std::mutex> lock(statusMutex);
			error = "Missing: " + path;
			loading = false;
			return;
		}
		auto m = std::make_shared<LoopModel>();
		m->s = s;
		m->loaded = s.startOfs || s.endOfs ? makeLoaded(*file, loopSpan(file->source->frames, s.startOfs, s.endOfs)) : file;
		reslice(*m);
		if (hasSlices && saved.bounds.back() == m->loaded->loop->frames) m->st = saved;
		{
			std::lock_guard<std::mutex> lock(statusMutex);
			embeddedSource = m->loaded->source;  // patch storage already holds this audio
		}
		std::lock_guard<std::mutex> lock(editMutex);
		publishLocked(m);
		loading = false;
	});
}

void Spindles::onSave(const SaveEvent&) {
	auto m = model();
	const std::string path = system::join(getPatchStorageDirectory(), "loop.wav");
	if (referenceOnly || !m->loaded || m->loaded->source->seconds() > kMaxEmbedSeconds) {
		if (system::isFile(path)) system::remove(path);
		std::lock_guard<std::mutex> lock(statusMutex);
		embeddedSource = nullptr;
		return;
	}
	{
		std::lock_guard<std::mutex> lock(statusMutex);
		if (embeddedSource == m->loaded->source && system::isFile(path)) return;  // a re-crop keeps the source
		embeddedSource = m->loaded->source;
	}
	auto bytes = spools::writeWav(*m->loaded->source, spools::LoopMeta{});
	createPatchStorageDirectory();
	spools::writeFileAtomic(path, bytes.data(), bytes.size());
}
