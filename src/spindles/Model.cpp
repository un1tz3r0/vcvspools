#include "Model.hpp"
#include "core/spindles/files.hpp"

namespace spindles {

std::shared_ptr<Loaded> makeLoaded(const Loaded& file, Span span) {
	auto l = std::make_shared<Loaded>(file);
	l->span = span;
	auto loop = cropAudio(*file.source, span);
	l->loop = loop;
	l->env = std::make_shared<const spools::OnsetEnvelope>(spools::onsetEnvelope(*loop));
	auto mips = std::make_shared<spools::WaveformMips>();
	mips->build(*loop);
	l->mips = mips;
	return l;
}

std::shared_ptr<Loaded> loadFile(const std::string& path, std::string* error, const std::string& readFrom) {
	auto loop = spools::loadLoop(readFrom.empty() ? path : readFrom, error);
	if (!loop) return nullptr;
	Loaded f;
	f.path = path;
	f.source = loop->audio;
	f.origin = loop->origin;
	f.beatsPerBar = std::max(1, loop->meterNum);
	f.fileBpm = loop->bpmKnown ? loop->bpm : 0;
	if (loop->origin != spools::Origin::Plain)
		for (const spools::Slice& s : loop->slices) f.fileStarts.push_back(s.start);
	return makeLoaded(f, Span{0, f.source->frames});
}

void reslice(Model& m) {
	if (!m.loaded) return;
	const Loaded& l = *m.loaded;
	Slicing sl = sliceLoop(*l.loop, *l.env, m.s, l.beatsPerBar, l.fileBpm, boundsFromStarts(l.fileStarts, l.span));
	m.fit = sl.fit;
	m.fromFile = sl.fromFile;
	m.st.setBounds(std::move(sl.bounds));
}

}
