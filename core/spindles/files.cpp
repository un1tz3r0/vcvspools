#include "files.hpp"
#include <algorithm>
#include "../riff.hpp"

namespace spindles {

std::string sidecarPath(const std::string& audioPath) { return audioPath + ".spindles.json"; }

std::shared_ptr<spools::Audio> cropAudio(const spools::Audio& source, Span span) {
	auto a = std::make_shared<spools::Audio>();
	a->sampleRate = source.sampleRate;
	a->channels = source.channels;
	span.end = std::min(span.end, source.frames);
	span.start = std::min(span.start, span.end);
	a->frames = span.frames();
	for (int c = 0; c < source.channels; c++)
		a->data[c].assign(source.data[c].begin() + long(span.start), source.data[c].begin() + long(span.end));
	return a;
}

std::vector<uint8_t> exportAcidWav(const spools::Audio& loop, const LoopState& st, double bpm, int bars, int beatsPerBar) {
	spools::LoopMeta m;
	m.hasAcid = true;
	m.bpm = bpm;
	m.beats = uint32_t(bars * beatsPerBar);
	m.meterNum = uint16_t(beatsPerBar);
	for (size_t i = 0; i + 1 < st.bounds.size(); i++) m.cues.push_back({uint32_t(st.bounds[i]), "Slice " + std::to_string(i + 1)});
	m.hasLoop = true;
	m.loopStart = 0;
	m.loopEnd = uint32_t(loop.frames);
	return spools::writeWav(loop, m, spools::SampleFormat::Pcm24);
}

}
