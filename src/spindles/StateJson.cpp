#include "StateJson.hpp"
#include <algorithm>

namespace spindles {

namespace {

double num(json_t* o, const char* key, double fallback) {
	json_t* v = json_object_get(o, key);
	return json_is_number(v) ? json_number_value(v) : fallback;
}

}

json_t* settingsToJson(const LoopSettings& s) {
	json_t* j = json_object();
	json_object_set_new(j, "startOfs", json_integer(s.startOfs));
	json_object_set_new(j, "endOfs", json_integer(s.endOfs));
	json_object_set_new(j, "bars", json_integer(s.bars));
	json_object_set_new(j, "bpmMin", json_real(s.bpmMin));
	json_object_set_new(j, "bpmMax", json_real(s.bpmMax));
	json_object_set_new(j, "mode", json_integer(int(s.mode)));
	json_object_set_new(j, "quant", json_integer(int(s.quant)));
	json_object_set_new(j, "grid", json_integer(s.grid.perBeat));
	json_object_set_new(j, "snap", json_real(s.grid.snapBeats));
	json_object_set_new(j, "strength", json_real(s.grid.strength));
	json_object_set_new(j, "fileSlices", json_boolean(s.fileSlices));
	json_object_set_new(j, "first", json_integer(s.first));
	json_object_set_new(j, "last", json_integer(s.last));
	json_object_set_new(j, "sliceOfs", json_integer(s.sliceOfs));
	return j;
}

void settingsFromJson(json_t* j, LoopSettings& s) {
	if (!json_is_object(j)) return;
	s.startOfs = long(num(j, "startOfs", double(s.startOfs)));
	s.endOfs = long(num(j, "endOfs", double(s.endOfs)));
	s.bars = int(num(j, "bars", s.bars));
	s.bpmMin = float(num(j, "bpmMin", s.bpmMin));
	s.bpmMax = float(num(j, "bpmMax", s.bpmMax));
	s.mode = LoopMode(std::clamp(int(num(j, "mode", int(s.mode))), 0, 3));
	s.quant = StartQuant(std::clamp(int(num(j, "quant", int(s.quant))), 0, 3));
	s.grid.perBeat = std::clamp(int(num(j, "grid", s.grid.perBeat)), 1, 8);
	s.grid.snapBeats = std::clamp(num(j, "snap", s.grid.snapBeats), 0.0, 0.25);
	s.grid.strength = std::clamp(float(num(j, "strength", s.grid.strength)), 0.f, 1.f);
	if (json_t* f = json_object_get(j, "fileSlices")) s.fileSlices = json_is_true(f);
	s.first = int(num(j, "first", s.first));
	s.last = int(num(j, "last", s.last));
	s.sliceOfs = int(num(j, "sliceOfs", s.sliceOfs));
}

json_t* slicesToJson(const LoopState& st) {
	json_t* j = json_object();
	json_t* b = json_array();
	for (size_t f : st.bounds) json_array_append_new(b, json_integer(json_int_t(f)));
	json_object_set_new(j, "bounds", b);
	json_t* slots = json_array();
	for (int s : st.slotOf) json_array_append_new(slots, json_integer(s));
	json_object_set_new(j, "slots", slots);
	json_t* vals = json_array();
	for (const SliceValues& v : st.values) {
		json_t* o = json_object();
		const SliceValues d;
		auto put = [&](const char* k, double x, double def) { if (x != def) json_object_set_new(o, k, json_real(x)); };
		put("startOfs", v.startOfs, d.startOfs);
		put("endOfs", v.endOfs, d.endOfs);
		put("duration", v.duration, d.duration);
		put("attack", v.attack, d.attack);
		put("decay", v.decay, d.decay);
		put("volume", v.volume, d.volume);
		put("pitch", v.pitch, d.pitch);
		put("filter", v.filter, d.filter);
		put("res", v.res, d.res);
		json_array_append_new(vals, o);
	}
	json_object_set_new(j, "values", vals);
	return j;
}

bool slicesFromJson(json_t* j, LoopState& st) {
	json_t* b = json_object_get(j, "bounds");
	if (!json_is_array(b) || json_array_size(b) < 2) return false;
	std::vector<size_t> bounds;
	for (size_t i = 0; i < json_array_size(b); i++) {
		json_t* v = json_array_get(b, i);
		if (!json_is_integer(v) || json_integer_value(v) < 0) return false;
		size_t f = size_t(json_integer_value(v));
		if (!bounds.empty() && f <= bounds.back()) return false;
		bounds.push_back(f);
	}
	LoopState next;
	next.setBounds(std::move(bounds));
	json_t* vals = json_object_get(j, "values");
	for (size_t i = 0; json_is_array(vals) && i < json_array_size(vals) && int(i) < next.count(); i++) {
		json_t* o = json_array_get(vals, i);
		SliceValues& v = next.values[i];
		v.startOfs = int(num(o, "startOfs", v.startOfs));
		v.endOfs = int(num(o, "endOfs", v.endOfs));
		v.duration = std::clamp(float(num(o, "duration", v.duration)), 0.f, 4.f);
		v.attack = std::clamp(float(num(o, "attack", v.attack)), 0.f, 0.5f);
		v.decay = std::clamp(float(num(o, "decay", v.decay)), 0.f, 2.f);
		v.volume = std::clamp(float(num(o, "volume", v.volume)), -60.f, 6.f);
		v.pitch = std::clamp(float(num(o, "pitch", v.pitch)), -24.f, 24.f);
		v.filter = std::clamp(float(num(o, "filter", v.filter)), -1.f, 1.f);
		v.res = std::clamp(float(num(o, "res", v.res)), 0.f, 1.f);
	}
	json_t* slots = json_object_get(j, "slots");
	if (json_is_array(slots)) {
		std::vector<int> order;
		for (size_t i = 0; i < json_array_size(slots); i++) order.push_back(int(json_integer_value(json_array_get(slots, i))));
		next.setSlotOrder(order);
	}
	st = std::move(next);
	return true;
}

}

#include "core/file.hpp"
#include "core/spindles/files.hpp"

namespace spindles {

static constexpr int kSidecarVersion = 1;

bool readSidecar(const std::string& audioPath, LoopSettings& s, LoopState& st) {
	std::vector<uint8_t> bytes;
	if (audioPath.empty() || !spools::readFile(sidecarPath(audioPath), bytes)) return false;
	json_t* root = json_loadb((const char*)bytes.data(), bytes.size(), 0, nullptr);
	if (!root) return false;
	const spools::FileStamp stamp = spools::fileStamp(audioPath);
	auto integer = [&](const char* k) { return json_integer_value(json_object_get(root, k)); };
	bool ok = integer("version") == kSidecarVersion && stamp.ok && uint64_t(integer("size")) == stamp.size && integer("mtime") == stamp.mtime;
	LoopState next;
	ok = ok && slicesFromJson(json_object_get(root, "slices"), next);
	if (ok) {
		settingsFromJson(json_object_get(root, "settings"), s);
		st = std::move(next);
	}
	json_decref(root);
	return ok;
}

bool writeSidecar(const std::string& audioPath, const LoopSettings& s, const LoopState& st) {
	const spools::FileStamp stamp = spools::fileStamp(audioPath);
	if (!stamp.ok) return false;
	json_t* root = json_object();
	json_object_set_new(root, "version", json_integer(kSidecarVersion));
	json_object_set_new(root, "size", json_integer(json_int_t(stamp.size)));
	json_object_set_new(root, "mtime", json_integer(json_int_t(stamp.mtime)));
	json_object_set_new(root, "settings", settingsToJson(s));
	json_object_set_new(root, "slices", slicesToJson(st));
	char* c = json_dumps(root, JSON_INDENT(1) | JSON_SORT_KEYS);
	json_decref(root);
	if (!c) return false;
	bool ok = spools::writeFileAtomic(sidecarPath(audioPath), (const uint8_t*)c, strlen(c));
	free(c);
	return ok;
}

}
