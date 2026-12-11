#pragma once
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace spools {

// UTF-8 paths on every platform.
FILE* openFile(const std::string& path, const char* mode);
bool readFile(const std::string& path, std::vector<uint8_t>& out, std::string* error = nullptr);
bool writeFile(const std::string& path, const uint8_t* data, size_t size, std::string* error = nullptr);
std::string fileExtension(const std::string& path);  // lowercase, without the dot
// Writes to a temporary file beside `path`, then renames it over `path`, so readers never see half a file.
bool writeFileAtomic(const std::string& path, const uint8_t* data, size_t size, std::string* error = nullptr);

// Size and modification time, to tell whether a file changed since it was last seen.
struct FileStamp {
	uint64_t size = 0;
	int64_t mtime = 0;  // seconds since the epoch
	bool ok = false;
	bool operator==(const FileStamp& o) const { return ok && o.ok && size == o.size && mtime == o.mtime; }
};
FileStamp fileStamp(const std::string& path);

}
