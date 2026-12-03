#include "library.hpp"
#include <algorithm>
#include <cctype>
#include "file.hpp"

namespace spools {

bool isLoopFile(const std::string& name) {
	if (name.empty() || name[0] == '.') return false;
	static const char* exts[] = {"wav", "aif", "aiff", "aifc", "w64", "flac", "mp3", "ogg", "rx2"};
	const std::string ext = fileExtension(name);
	return std::any_of(std::begin(exts), std::end(exts), [&](const char* e) { return ext == e; });
}

bool naturalLess(const std::string& a, const std::string& b) {
	size_t i = 0, j = 0;
	while (i < a.size() && j < b.size()) {
		if (std::isdigit((unsigned char)a[i]) && std::isdigit((unsigned char)b[j])) {
			size_t i1 = i, j1 = j;
			while (i1 < a.size() && a[i1] == '0') i1++;
			while (j1 < b.size() && b[j1] == '0') j1++;
			size_t i2 = i1, j2 = j1;
			while (i2 < a.size() && std::isdigit((unsigned char)a[i2])) i2++;
			while (j2 < b.size() && std::isdigit((unsigned char)b[j2])) j2++;
			if (i2 - i1 != j2 - j1) return i2 - i1 < j2 - j1;
			const int c = a.compare(i1, i2 - i1, b, j1, j2 - j1);
			if (c) return c < 0;
			i = i2;
			j = j2;
			continue;
		}
		const int ca = std::tolower((unsigned char)a[i]), cb = std::tolower((unsigned char)b[j]);
		if (ca != cb) return ca < cb;
		i++;
		j++;
	}
	return a.size() - i < b.size() - j;
}

std::vector<std::string> loopsIn(std::vector<std::string> names) {
	names.erase(std::remove_if(names.begin(), names.end(), [](const std::string& n) { return !isLoopFile(n); }), names.end());
	std::sort(names.begin(), names.end(), naturalLess);
	return names;
}

int stepIndex(int cur, int n, int delta) {
	if (n <= 0) return -1;
	if (cur < 0 || cur >= n) return delta >= 0 ? 0 : n - 1;
	return ((cur + delta) % n + n) % n;
}

std::string sidecarPath(const std::string& audioPath) { return audioPath + ".spools.json"; }

SliceSource sliceSource(bool validSidecar, Origin origin, bool autoSlicing) {
	if (validSidecar) return SliceSource::Sidecar;
	if (origin != Origin::Plain) return SliceSource::File;
	return autoSlicing ? SliceSource::Auto : SliceSource::Whole;
}

}
