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

static bool isSep(char c) { return c == '/' || c == '\\'; }

static std::string trimSep(std::string p) {
	while (p.size() > 1 && isSep(p.back())) p.pop_back();
	return p;
}

std::string parentDir(const std::string& path) {
	const std::string p = trimSep(path);
	size_t i = p.size();
	while (i > 0 && !isSep(p[i - 1])) i--;
	if (i == 0) return "";
	return i == 1 ? p.substr(0, 1) : p.substr(0, i - 1);
}

std::string joinPath(const std::string& dir, const std::string& name) {
	if (dir.empty()) return name;
	return isSep(dir.back()) ? dir + name : dir + "/" + name;
}

static std::string baseName(const std::string& path) {
	const std::string p = trimSep(path);
	size_t i = p.size();
	while (i > 0 && !isSep(p[i - 1])) i--;
	return p.substr(i);
}

bool within(const std::string& path, const std::string& root) {
	const std::string r = trimSep(root), p = trimSep(path);
	if (r.empty() || p.size() < r.size() || p.compare(0, r.size(), r)) return false;
	return p.size() == r.size() || isSep(p[r.size()]) || isSep(r.back());
}

std::string folderLabel(const std::string& path, const std::string& root) {
	const std::string dir = parentDir(path), r = trimSep(root);
	if (!within(dir, r) || trimSep(dir) == r) return baseName(dir);
	std::string rel = trimSep(dir).substr(r.size() + (isSep(r.back()) ? 0 : 1));
	std::replace(rel.begin(), rel.end(), '\\', '/');
	return rel;
}

namespace {

struct Walker {
	const DirLister& list;
	int depth = 0;

	// Sorted entries worth visiting: loop files and visible folders.
	std::vector<DirEntry> entries(const std::string& dir) const {
		std::vector<DirEntry> e = list(dir);
		e.erase(std::remove_if(e.begin(), e.end(), [](const DirEntry& d) {
			return d.name.empty() || d.name[0] == '.' || (!d.dir && !isLoopFile(d.name));
		}), e.end());
		std::sort(e.begin(), e.end(), [](const DirEntry& a, const DirEntry& b) { return naturalLess(a.name, b.name); });
		return e;
	}

	// The first (delta > 0) or last loop in `dir`'s subtree.
	std::string edge(const std::string& dir, int delta) {
		if (depth > 32) return "";
		const auto e = entries(dir);
		for (size_t k = 0; k < e.size(); k++) {
			const DirEntry& d = e[delta > 0 ? k : e.size() - 1 - k];
			const std::string p = joinPath(dir, d.name);
			if (!d.dir) return p;
			depth++;
			std::string f = edge(p, delta);
			depth--;
			if (!f.empty()) return f;
		}
		return "";
	}

	// The next loop after the entry `name` in `dir`, then after `dir` itself, up to `root`.
	std::string after(std::string dir, std::string name, int delta, const std::string& root) {
		for (int up = 0; up < 64; up++) {
			const auto e = entries(dir);
			auto it = std::find_if(e.begin(), e.end(), [&](const DirEntry& d) { return d.name == name; });
			long k = it == e.end() ? (delta > 0 ? -1 : long(e.size())) : long(it - e.begin());
			for (k += delta; k >= 0 && k < long(e.size()); k += delta) {
				const std::string p = joinPath(dir, e[size_t(k)].name);
				if (!e[size_t(k)].dir) return p;
				const std::string f = edge(p, delta);
				if (!f.empty()) return f;
			}
			if (trimSep(dir) == trimSep(root) || parentDir(dir).empty()) return edge(root, delta);
			name = baseName(dir);
			dir = parentDir(dir);
		}
		return "";
	}
};

}

std::string stepFile(const std::string& path, int delta, FolderEnd mode, const std::string& root, const DirLister& list) {
	const std::string dir = parentDir(path), name = baseName(path);
	Walker w{list};
	if (mode == FolderEnd::Walk) return w.after(dir, name, delta, within(dir, root) ? root : dir);
	std::vector<std::string> files;
	for (auto& e : w.entries(dir))
		if (!e.dir) files.push_back(e.name);
	auto it = std::find(files.begin(), files.end(), name);
	const int cur = it == files.end() ? -1 : int(it - files.begin()), n = int(files.size());
	if (mode == FolderEnd::Stop && cur >= 0 && (cur + delta < 0 || cur + delta >= n)) return "";
	const int i = stepIndex(cur, n, delta);
	return i < 0 ? "" : joinPath(dir, files[size_t(i)]);
}

std::string sidecarPath(const std::string& audioPath) { return audioPath + ".spools.json"; }

SliceSource sliceSource(bool validSidecar, Origin origin, bool autoSlicing) {
	if (validSidecar) return SliceSource::Sidecar;
	if (origin != Origin::Plain) return SliceSource::File;
	return autoSlicing ? SliceSource::Auto : SliceSource::Whole;
}

}
