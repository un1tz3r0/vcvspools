#pragma once
#include <functional>
#include <set>
#include <string>
#include <vector>
#include "../library.hpp"

namespace spindles {

// The on-screen file browser's model (DESIGN §18.10): a folder tree and a flat list of loops.

// A folder's subfolders, naturally sorted, without hidden ones.
std::vector<std::string> subfolders(const std::string& dir, const spools::DirLister& list);

struct FileEntry {
	std::string path;
	std::string rel;  // folder relative to the listed one, with a trailing '/', or ""
	std::string name;
};
// The loops in `dir` and, up to `depth` levels down, in its subfolders: files of a folder first, then its
// subfolders', all naturally sorted. Stops at `cap` entries; `more` tells whether there were others.
std::vector<FileEntry> flatList(const std::string& dir, int depth, const spools::DirLister& list, size_t cap = 2000, bool* more = nullptr);

// Where a file's slice points can come from, for the list's badges.
enum class SliceSource { None, Rex, Acid };
// REX by extension; ACID when a WAV has an acid or cue chunk. Reads only the chunk headers.
SliceSource sliceSource(const std::string& path);

struct TreeRoot { std::string name, path; };
struct TreeRow {
	std::string path, name;
	int depth = 0;
	bool open = false;
	bool listed = true;  // children known (false: still being listed)
};
// Rows of the tree: each root, and under each open folder its subfolders. `children` returns a folder's
// subfolders, or null when they are not listed yet.
std::vector<TreeRow> treeRows(const std::vector<TreeRoot>& roots, const std::set<std::string>& open,
	const std::function<const std::vector<std::string>*(const std::string&)>& children);

// Folders from `root` down to `path` (both included) when `path` lies inside `root`, else empty: what to
// open so the tree shows `path`.
std::vector<std::string> pathChain(const std::string& root, const std::string& path);

}
