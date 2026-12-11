#include "preview.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "../color.hpp"

namespace spindles {

Preview makePreview(const spools::Audio& a, const spools::WaveformMips& mips) {
	Preview p;
	p.seconds = a.sampleRate > 0 ? double(a.frames) / a.sampleRate : 0;
	if (a.frames == 0) return p;
	auto q = [](float v) { return int8_t(std::lround(std::clamp(v, -1.f, 1.f) * 127.f)); };
	auto b = [](float v) { return uint8_t(std::lround(std::clamp(v, 0.f, 1.f) * 255.f)); };
	for (int i = 0; i < Preview::kColumns; i++) {
		const size_t f0 = a.frames * size_t(i) / Preview::kColumns;
		const size_t f1 = std::max(f0 + 1, a.frames * size_t(i + 1) / Preview::kColumns);
		float lo = 0, hi = 0;
		for (int ch = 0; ch < a.channels; ch++) {
			const auto pk = mips.peak(ch, f0, std::min(f1, a.frames), a);
			lo = std::min(lo, pk.lo);
			hi = std::max(hi, pk.hi);
		}
		const auto e = mips.energy(f0, std::min(f1, a.frames));
		const spools::Rgb c = spools::spectralColour(e.low, e.mid, e.high);
		p.columns.push_back({q(lo), q(hi), b(c.r), b(c.g), b(c.b)});
	}
	return p;
}

static const char kMagic[4] = {'S', 'P', 'V', '1'};

std::vector<uint8_t> encodePreview(const Preview& p) {
	std::vector<uint8_t> out(kMagic, kMagic + 4);
	auto put = [&](const void* v, size_t n) { out.insert(out.end(), (const uint8_t*)v, (const uint8_t*)v + n); };
	const int32_t beats = p.beatsPerBar, slices = p.fileSlices, cols = int32_t(p.columns.size());
	const uint8_t source = uint8_t(p.source);
	put(&p.seconds, 8);
	put(&p.fileBpm, 8);
	put(&beats, 4);
	put(&slices, 4);
	put(&source, 1);
	put(&cols, 4);
	for (const Preview::Column& c : p.columns) put(&c, 5);
	return out;
}

bool decodePreview(const uint8_t* data, size_t size, Preview& p) {
	size_t at = 4;
	auto get = [&](void* v, size_t n) {
		if (at + n > size) return false;
		std::memcpy(v, data + at, n);
		at += n;
		return true;
	};
	int32_t beats, slices, cols;
	uint8_t source;
	if (size < 4 || std::memcmp(data, kMagic, 4) || !get(&p.seconds, 8) || !get(&p.fileBpm, 8) || !get(&beats, 4) ||
		!get(&slices, 4) || !get(&source, 1) || !get(&cols, 4) || cols < 0 || cols > 4096 || source > 2 ||
		size != at + size_t(cols) * 5)
		return false;
	p.beatsPerBar = beats;
	p.fileSlices = slices;
	p.source = SliceSource(source);
	p.columns.resize(size_t(cols));
	for (Preview::Column& c : p.columns) get(&c, 5);
	return true;
}

std::string previewName(const std::string& path, uint64_t size, int64_t mtime) {
	uint64_t h = 14695981039346656037ull;
	auto mix = [&](const void* v, size_t n) {
		for (size_t i = 0; i < n; i++) h = (h ^ ((const uint8_t*)v)[i]) * 1099511628211ull;
	};
	mix(path.data(), path.size());
	mix(&size, 8);
	mix(&mtime, 8);
	char name[24];
	std::snprintf(name, sizeof name, "%016llx.spv", (unsigned long long)h);
	return name;
}

std::vector<std::string> cacheEvictions(std::vector<CacheFile> files, uint64_t budget) {
	std::sort(files.begin(), files.end(), [](const CacheFile& a, const CacheFile& b) { return a.mtime > b.mtime; });
	std::vector<std::string> out;
	uint64_t total = 0;
	for (const CacheFile& f : files) {
		total += f.size;
		if (total > budget) out.push_back(f.path);
	}
	return out;
}

}
