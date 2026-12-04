#include "Settings.hpp"
#include "core/color.hpp"

namespace {

// A choice over a list of values: the option nearest the current value is shown as selected.
template <class T>
Setting choice(const char* group, std::string name, std::vector<std::string> labels, std::vector<T> values,
	std::function<T()> get, std::function<void(T)> set) {
	return {group, std::move(name), std::move(labels),
		[=] {
			T v = get();
			size_t best = 0;
			for (size_t i = 1; i < values.size(); i++)
				if (std::fabs(double(values[i] - v)) < std::fabs(double(values[best] - v))) best = i;
			return best;
		},
		[=](size_t i) { set(values[i]); }};
}

Setting paramChoice(const char* group, std::string name, Spools* m, int id, std::vector<std::string> labels) {
	return {group, std::move(name), std::move(labels),
		[=] { return size_t(m->params[id].getValue()); }, [=](size_t i) { m->params[id].setValue(float(i)); }};
}

}

std::vector<Setting> moduleSettings(Spools* m) {
	std::vector<Setting> s;
	std::vector<std::string> tails;
	for (auto& t : tailChoices()) tails.push_back(t.name);
	s.push_back({"Playback", "Tail", tails, [=] { return size_t(m->tailMode.load()); }, [=](size_t i) { m->tailMode = int(i); }});
	s.push_back({"Playback", "Retrigger", {"Each slice", "Each note"},
		[=] { return size_t(m->retriggerPerNote.load()); }, [=](size_t i) { m->retriggerPerNote = i == 1; }});
	std::vector<std::string> pct = {"0%", "25%", "50%", "75%", "100%"};
	std::vector<float> frac = {0, 0.25f, 0.5f, 0.75f, 1};
	s.push_back(choice<float>("Playback", "Keep attack", pct, frac,
		[=] { return m->transientPreserve.load(); }, [=](float v) { m->transientPreserve = v; }));
	s.push_back(choice<float>("Playback", "Stretch tail", pct, frac, [=] { return m->stretchTail.load(); }, [=](float v) { m->stretchTail = v; }));
	s.push_back(choice<float>("Playback", "Loop xfade", {"Off", "2 ms", "5 ms", "10 ms", "20 ms", "50 ms", "100 ms"},
		{0, 0.002f, 0.005f, 0.01f, 0.02f, 0.05f, 0.1f}, [=] { return m->loopXfade.load(); }, [=](float v) { m->loopXfade = v; }));

	auto reslice = [=] { m->reslice(); };
	s.push_back(paramChoice("Slicing", "Slice on load", m, Spools::SLICE_PARAM, static_cast<SwitchQuantity*>(m->paramQuantities[Spools::SLICE_PARAM])->labels));
	s.push_back(choice<float>("Slicing", "Sensitivity", pct, frac,
		[=] { return m->slicing.sensitivity; }, [=](float v) { m->slicing.sensitivity = v; reslice(); }));
	s.push_back(choice<float>("Slicing", "Grid snap", pct, frac,
		[=] { return m->slicing.snap; }, [=](float v) { m->slicing.snap = v; reslice(); }));

	s.push_back(choice<int>("Transport", "Start new patterns", {"Now", "1/32 bar", "1/16 bar", "1/8 bar", "1/4 bar", "1/2 bar", "Next bar",
		"Next 2 bars", "Next 4 bars", "At the pattern end"}, {1, 2, 3, 4, 5, 6, 7, 8, 9, 10},
		[=] { return m->startAt.load(); }, [=](int v) { m->startAt = v; }));
	s.push_back(choice<int>("Transport", "Clock", {"1 PPQN", "2 PPQN", "4 PPQN", "8 PPQN", "24 PPQN", "48 PPQN", "96 PPQN"},
		{1, 2, 4, 8, 24, 48, 96}, [=] { return m->ppqn.load(); }, [=](int v) { m->ppqn = v; }));
	std::vector<std::string> bars = {"From loop"};
	std::vector<float> beats = {0};
	for (int b : {2, 3, 4, 5, 6, 7, 8, 12, 16}) { bars.push_back(string::f("%d beats", b)); beats.push_back(float(b)); }
	s.push_back(choice<float>("Transport", "Bar length", bars, beats, [=] { return m->barBeats.load(); }, [=](float v) { m->barBeats = v; }));

	s.push_back({"Browsing", "At the end of a folder", {"Wrap", "Stop", "Walk the tree"},
		[=] { return size_t(m->folderEnd.load()); }, [=](size_t i) { m->folderEnd = int(i); }});

	std::vector<std::string> hues;
	for (int i = 0; i < spools::kAccents; i++) hues.push_back(spools::accentName(i));
	s.push_back({"Display", "Colour", hues, [=] { return size_t(m->accent.load()); }, [=](size_t i) { m->accent = int(i); }});
	s.push_back({"Display", "Waveform", {"Spectral", "Per-slice palette"},
		[=] { return size_t(m->waveColour.load()); }, [=](size_t i) { m->waveColour = int(i); }});

	s.push_back({"Engine", "Quality", {"Best", "Eco"}, [=] { return size_t(m->eco.load()); }, [=](size_t i) { m->eco = i == 1; }});
	s.push_back({"Engine", "Embed audio", {"Off", "On"}, [=] { return size_t(m->embedAudio.load()); }, [=](size_t i) { m->embedAudio = i == 1; }});
	s.push_back({"Browsing", "Patterns in sidecar files", {"Off", "On"}, [=] { return size_t(m->sidecarPatterns.load()); },
		[=](size_t i) { m->sidecarPatterns = i == 1; }});
	s.push_back({"Engine", "Write sidecar files", {"Off", "On"}, [=] { return size_t(m->writeSidecars.load()); }, [=](size_t i) { m->writeSidecars = i == 1; }});
	return s;
}

void appendSettingsMenus(ui::Menu* menu, Spools* m) {
	for (const char* group : {"Playback", "Slicing", "Transport", "Browsing", "Display", "Engine"}) {
		menu->addChild(createSubmenuItem(group, "", [=](ui::Menu* sub) {
			for (auto& s : moduleSettings(m))
				if (std::string(s.group) == group) sub->addChild(createIndexSubmenuItem(s.name, s.options, s.get, s.set));
			if (std::string(group) == "Slicing") sub->addChild(createMenuItem("Re-slice now", "", [=] { m->reslice(); }));
			if (std::string(group) == "Browsing") {
				const std::string path = m->edit().path;
				sub->addChild(createMenuLabel("Root: " + m->browseRootOrHome()));
				sub->addChild(createMenuItem("Set browse root to this folder", "", [=] { m->browseRoot = system::getDirectory(path); }, path.empty()));
				sub->addChild(createMenuItem("Reset browse root to home", "", [=] { m->browseRoot.clear(); }, m->browseRoot.empty()));
			}
		}));
	}
}

