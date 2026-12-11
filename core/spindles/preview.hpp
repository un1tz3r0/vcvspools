#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "../audio.hpp"
#include "../loop.hpp"
#include "browse.hpp"

namespace spindles {

// A file's thumbnail for the browser (DESIGN §18.10): a coarse spectrally coloured waveform and what the list
// shows beside it. Stored in a cache shared by every Spindles instance.
struct Preview {
	static constexpr int kColumns = 128;
	struct Column { int8_t lo = 0, hi = 0; uint8_t r = 0, g = 0, b = 0; };
	static_assert(sizeof(Column) == 5, "stored as 5 bytes");
	std::vector<Column> columns;
	double seconds = 0;
	double fileBpm = 0;  // 0: the file states none
	int beatsPerBar = 4;
	int fileSlices = 0;  // slices carried by the file, 0: none
	SliceSource source = SliceSource::None;
};

Preview makePreview(const spools::Audio& a, const spools::WaveformMips& mips);
std::vector<uint8_t> encodePreview(const Preview& p);
bool decodePreview(const uint8_t* data, size_t size, Preview& p);

// The cache file's name for a file of this path, size and modification time.
std::string previewName(const std::string& path, uint64_t size, int64_t mtime);

struct CacheFile { std::string path; uint64_t size = 0; int64_t mtime = 0; };
// The oldest files to delete so the rest fit in `budget` bytes.
std::vector<std::string> cacheEvictions(std::vector<CacheFile> files, uint64_t budget);

}
