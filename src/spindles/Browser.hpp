#pragma once
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>
#include "../plugin.hpp"
#include "core/worker.hpp"
#include "core/spindles/browse.hpp"

namespace spindles {

// The browser's state and its background listing (DESIGN §18.10). UI thread, except where noted.
class Browser {
public:
	struct Listing {
		std::string dir;
		int depth = 0;
		std::vector<FileEntry> files;
		std::vector<bool> sidecar;          // a .spindles.json sits next to the file
		std::vector<SliceSource> source;   // embedded slice points
		bool more = false;
	};

	std::string dir;  // the folder whose loops are listed
	int depth = 0;    // DEPTH: subfolder levels flattened into the list
	std::set<std::string> open;
	std::vector<std::string> recent;  // folders loops were loaded from, newest first
	float treeScroll = 0, listScroll = 0;  // rows

	Browser();
	~Browser();
	std::vector<TreeRoot> roots() const;
	// The tree's rows; asks for listings of open folders not listed yet.
	std::vector<TreeRow> rows();
	// The list for `dir` and `depth`, or the previous one while a new listing runs (null before the first).
	std::shared_ptr<const Listing> listing();
	void select(const std::string& folder);  // list it and open the tree down to it
	void toggle(const std::string& folder);
	void remember(const std::string& loadedFile);  // a loaded file's folder becomes recent and selected
	void refresh();                                // list everything again

	json_t* toJson() const;
	void fromJson(json_t* j);

	spools::Worker& background() { return *worker; }  // also runs the preview cache

private:
	std::mutex mutex;
	std::map<std::string, std::vector<std::string>> children;  // under mutex
	std::set<std::string> listing_;                            // folders being listed, under mutex
	std::shared_ptr<const Listing> files;                      // under mutex
	std::string wantDir;
	int wantDepth = -1;
	std::unique_ptr<spools::Worker> worker;
};

spools::DirLister systemLister();

}
