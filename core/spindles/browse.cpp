#include "browse.hpp"
#include "../file.hpp"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <memory>

namespace spindles {

std::vector<std::string> subfolders(const std::string& dir, const spools::DirLister& list) {
	std::vector<std::string> names;
	for (const spools::DirEntry& e : list(dir))
		if (e.dir && !e.name.empty() && e.name[0] != '.') names.push_back(e.name);
	std::sort(names.begin(), names.end(), spools::naturalLess);
	return names;
}

static void collect(const std::string& dir, const std::string& rel, int depth, const spools::DirLister& list, size_t cap,
	std::vector<FileEntry>& out, bool& more) {
	std::vector<std::string> files, dirs;
	for (const spools::DirEntry& e : list(dir)) {
		if (e.name.empty() || e.name[0] == '.') continue;
		if (e.dir) dirs.push_back(e.name);
		else if (spools::isLoopFile(e.name)) files.push_back(e.name);
	}
	std::sort(files.begin(), files.end(), spools::naturalLess);
	std::sort(dirs.begin(), dirs.end(), spools::naturalLess);
	for (const std::string& f : files) {
		if (out.size() >= cap) { more = true; return; }
		out.push_back({spools::joinPath(dir, f), rel, f});
	}
	if (depth <= 0) return;
	for (const std::string& d : dirs) {
		if (out.size() >= cap) { more = true; return; }
		collect(spools::joinPath(dir, d), rel + d + "/", depth - 1, list, cap, out, more);
	}
}

std::vector<FileEntry> flatList(const std::string& dir, int depth, const spools::DirLister& list, size_t cap, bool* more) {
	std::vector<FileEntry> out;
	bool m = false;
	collect(dir, "", depth, list, cap, out, m);
	if (more) *more = m;
	return out;
}

static std::string lowerExt(const std::string& path) {
	const size_t dot = path.rfind('.');
	std::string e = dot == std::string::npos ? "" : path.substr(dot + 1);
	for (char& c : e) c = char(std::tolower((unsigned char)c));
	return e;
}

SliceSource sliceSource(const std::string& path) {
	const std::string ext = lowerExt(path);
	if (ext == "rx2") return SliceSource::Rex;
	if (ext != "wav") return SliceSource::None;
	std::unique_ptr<FILE, int (*)(FILE*)> f(spools::openFile(path, "rb"), std::fclose);
	if (!f) return SliceSource::None;
	char head[12];
	if (std::fread(head, 1, 12, f.get()) != 12 || std::memcmp(head, "RIFF", 4) || std::memcmp(head + 8, "WAVE", 4)) return SliceSource::None;
	for (int i = 0; i < 64; i++) {
		unsigned char h[8];
		if (std::fread(h, 1, 8, f.get()) != 8) break;
		const uint32_t size = h[4] | h[5] << 8 | h[6] << 16 | uint32_t(h[7]) << 24;
		if (!std::memcmp(h, "acid", 4) || !std::memcmp(h, "cue ", 4)) return SliceSource::Acid;
		if (std::fseek(f.get(), long(size + (size & 1)), SEEK_CUR)) break;
	}
	return SliceSource::None;
}

std::vector<TreeRow> treeRows(const std::vector<TreeRoot>& roots, const std::set<std::string>& open,
	const std::function<const std::vector<std::string>*(const std::string&)>& children) {
	std::vector<TreeRow> rows;
	std::function<void(const std::string&, const std::string&, int)> add = [&](const std::string& path, const std::string& name, int depth) {
		TreeRow r{path, name, depth, open.count(path) > 0, true};
		const std::vector<std::string>* kids = r.open ? children(path) : nullptr;
		r.listed = !r.open || kids;
		rows.push_back(r);
		if (kids)
			for (const std::string& k : *kids) add(spools::joinPath(path, k), k, depth + 1);
	};
	for (const TreeRoot& root : roots) add(root.path, root.name, 0);
	return rows;
}

std::vector<std::string> pathChain(const std::string& root, const std::string& path) {
	if (!spools::within(path, root)) return {};
	std::vector<std::string> chain;
	for (std::string p = path; !p.empty(); p = spools::parentDir(p)) {
		chain.push_back(p);
		if (p == root) break;
	}
	std::reverse(chain.begin(), chain.end());
	return chain;
}

}
