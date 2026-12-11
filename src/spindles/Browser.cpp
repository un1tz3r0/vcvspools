#include "Browser.hpp"
#include <algorithm>
#include <cstdlib>
#include "core/spindles/files.hpp"

namespace spindles {

spools::DirLister systemLister() {
	return [](const std::string& dir) {
		std::vector<spools::DirEntry> out;
		try {
			for (auto& e : system::getEntries(dir)) out.push_back({system::getFilename(e), system::isDirectory(e)});
		}
		catch (...) {}
		return out;
	};
}

Browser::Browser() : worker(new spools::Worker) {}
Browser::~Browser() { worker.reset(); }

std::vector<TreeRoot> Browser::roots() const {
	std::vector<TreeRoot> r;
	const char* home = std::getenv("HOME");
#if defined ARCH_WIN
	if (!home) home = std::getenv("USERPROFILE");
#endif
	if (home) r.push_back({"Home", home});
	r.push_back({"Rack user folder", asset::user("")});
#if defined ARCH_WIN
	for (char d = 'C'; d <= 'Z'; d++) {
		const std::string root = std::string(1, d) + ":\\";
		if (system::isDirectory(root)) r.push_back({root, root});
	}
#else
	r.push_back({"/", "/"});
#endif
	for (const std::string& f : recent) r.push_back({"Recent: " + system::getFilename(f), f});
	return r;
}

std::vector<TreeRow> Browser::rows() {
	std::lock_guard<std::mutex> lock(mutex);
	auto kids = [&](const std::string& p) -> const std::vector<std::string>* {
		auto it = children.find(p);
		if (it != children.end()) return &it->second;
		if (listing_.insert(p).second)
			worker->post([this, p] {
				auto names = subfolders(p, systemLister());
				std::lock_guard<std::mutex> l(mutex);
				children[p] = std::move(names);
				listing_.erase(p);
			});
		return nullptr;
	};
	return treeRows(roots(), open, kids);
}

std::shared_ptr<const Browser::Listing> Browser::listing() {
	std::lock_guard<std::mutex> lock(mutex);
	if (!dir.empty() && (dir != wantDir || depth != wantDepth)) {
		wantDir = dir;
		wantDepth = depth;
		worker->post([this, d = dir, depth = depth] {
			auto l = std::make_shared<Listing>();
			l->dir = d;
			l->depth = depth;
			l->files = flatList(d, depth, systemLister(), 2000, &l->more);
			for (const FileEntry& f : l->files) {
				l->sidecar.push_back(system::isFile(sidecarPath(f.path)));
				l->source.push_back(sliceSource(f.path));
			}
			std::lock_guard<std::mutex> lk(mutex);
			if (d == wantDir && depth == wantDepth) files = l;
		});
	}
	return files;
}

void Browser::select(const std::string& folder) {
	if (folder != dir) listScroll = 0;
	dir = folder;
	for (const TreeRoot& r : roots())
		for (const std::string& p : pathChain(r.path, spools::parentDir(folder).empty() ? folder : spools::parentDir(folder))) open.insert(p);
}

void Browser::toggle(const std::string& folder) {
	if (!open.erase(folder)) open.insert(folder);
}

void Browser::remember(const std::string& file) {
	const std::string folder = system::getDirectory(file);
	recent.erase(std::remove(recent.begin(), recent.end(), folder), recent.end());
	recent.insert(recent.begin(), folder);
	if (recent.size() > 5) recent.resize(5);
	select(folder);
}

void Browser::refresh() {
	std::lock_guard<std::mutex> lock(mutex);
	children.clear();
	wantDepth = -1;
}

json_t* Browser::toJson() const {
	json_t* j = json_object();
	json_object_set_new(j, "dir", json_string(dir.c_str()));
	json_object_set_new(j, "depth", json_integer(depth));
	json_t* r = json_array();
	for (const std::string& f : recent) json_array_append_new(r, json_string(f.c_str()));
	json_object_set_new(j, "recent", r);
	return j;
}

void Browser::fromJson(json_t* j) {
	if (!json_is_object(j)) return;
	if (json_t* d = json_object_get(j, "depth")) depth = clamp(int(json_integer_value(d)), 0, 4);
	recent.clear();
	json_t* r = json_object_get(j, "recent");
	for (size_t i = 0; json_is_array(r) && i < json_array_size(r); i++)
		if (json_is_string(json_array_get(r, i))) recent.push_back(json_string_value(json_array_get(r, i)));
	if (json_t* d = json_object_get(j, "dir"))
		if (json_is_string(d) && *json_string_value(d)) select(json_string_value(d));
}

}
