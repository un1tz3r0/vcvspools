#include "file.hpp"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#ifdef _WIN32
#include <windows.h>
#endif

namespace spools {

#ifdef _WIN32
static std::wstring widen(const std::string& s) {
	int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
	std::wstring w(n > 0 ? n - 1 : 0, L'\0');
	if (n > 1) MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
	return w;
}
#endif

static FILE* openUtf8(const std::string& path, const char* mode) {
#ifdef _WIN32
	return _wfopen(widen(path).c_str(), widen(mode).c_str());
#else
	return std::fopen(path.c_str(), mode);
#endif
}

static bool fail(std::string* error, const std::string& what, const std::string& path) {
	if (error) *error = what + " " + path + ": " + std::strerror(errno);
	return false;
}

bool readFile(const std::string& path, std::vector<uint8_t>& out, std::string* error) {
	FILE* f = openUtf8(path, "rb");
	if (!f) return fail(error, "Cannot open", path);
	out.clear();
	uint8_t buf[1 << 16];
	size_t n;
	while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out.insert(out.end(), buf, buf + n);
	bool ok = !std::ferror(f);
	std::fclose(f);
	return ok || fail(error, "Cannot read", path);
}

bool writeFile(const std::string& path, const uint8_t* data, size_t size, std::string* error) {
	FILE* f = openUtf8(path, "wb");
	if (!f) return fail(error, "Cannot create", path);
	bool ok = std::fwrite(data, 1, size, f) == size;
	ok = (std::fclose(f) == 0) && ok;
	return ok || fail(error, "Cannot write", path);
}

std::string fileExtension(const std::string& path) {
	size_t slash = path.find_last_of("/\\"), dot = path.find_last_of('.');
	if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return "";
	std::string ext = path.substr(dot + 1);
	std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return std::tolower(c); });
	return ext;
}

bool writeFileAtomic(const std::string& path, const uint8_t* data, size_t size, std::string* error) {
	const std::string tmp = path + ".tmp";
	if (!writeFile(tmp, data, size, error)) return false;
#ifdef _WIN32
	const bool ok = MoveFileExW(widen(tmp).c_str(), widen(path).c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
	if (!ok) _wremove(widen(tmp).c_str());
#else
	const bool ok = std::rename(tmp.c_str(), path.c_str()) == 0;
	if (!ok) std::remove(tmp.c_str());
#endif
	return ok || fail(error, "Cannot replace", path);
}

FileStamp fileStamp(const std::string& path) {
	FileStamp s;
#ifdef _WIN32
	struct _stat64 st;
	if (_wstat64(widen(path).c_str(), &st) != 0) return s;
#else
	struct stat st;
	if (stat(path.c_str(), &st) != 0) return s;
#endif
	s.size = uint64_t(st.st_size);
	s.mtime = int64_t(st.st_mtime);
	s.ok = true;
	return s;
}

}
