#pragma once
#include <memory>
#include <string>
#include <vector>
#include "core/analysis.hpp"
#include "core/loop.hpp"
#include "core/spindles/loopstate.hpp"

namespace spindles {

// A loaded file, immutable: the audio between START/END OFS with its analysis (DESIGN §18.1).
struct Loaded {
	std::string path;
	std::shared_ptr<const spools::Audio> source;  // the file's audio (a REX file's loop region)
	std::shared_ptr<const spools::Audio> loop;    // source between START OFS and END OFS
	Span span;
	spools::Origin origin = spools::Origin::Plain;
	std::vector<size_t> fileStarts;  // slice starts carried by the file, in source frames
	double fileBpm = 0;              // tempo the file states, or 0
	int beatsPerBar = 4;
	std::shared_ptr<const spools::OnsetEnvelope> env;
	std::shared_ptr<const spools::WaveformMips> mips;
};

// Everything the audio thread and the display read, immutable once published. Every edit publishes a new one.
struct Model {
	std::shared_ptr<const Loaded> loaded;  // null: nothing loaded
	LoopSettings s;
	LoopState st;
	Fit fit;
	bool fromFile = false;
	double framesPerBeat() const {
		return loaded && fit.bars > 0 ? double(loaded->loop->frames) / (double(fit.bars) * loaded->beatsPerBar) : 0;
	}
};

// Builds the loop audio and analysis for `span` of a decoded file.
std::shared_ptr<Loaded> makeLoaded(const Loaded& file, Span span);
// Decodes `path` (or the bytes of an embedded copy) into a Loaded covering the whole file.
std::shared_ptr<Loaded> loadFile(const std::string& path, std::string* error, const std::string& readFrom = "");

// The slicing for `m`'s settings: BARS, BPM and boundaries.
void reslice(Model& m);

}
