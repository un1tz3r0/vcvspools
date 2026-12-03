#pragma once
#include <functional>
#include <string>
#include <vector>
#include "loop.hpp"

namespace spools {

// Browsing a folder of loops and finding a loop's slices (DESIGN §14.3–14.4).

bool isLoopFile(const std::string& name);  // a supported audio or REX file, not hidden
// Case-insensitive, with runs of digits compared as numbers: "amen 9" < "amen 10".
bool naturalLess(const std::string& a, const std::string& b);
std::vector<std::string> loopsIn(std::vector<std::string> names);  // the loop files, naturally sorted
// Index `delta` steps from `cur` in a list of n, wrapping; from -1 (not in the list) +1 is the first, -1 the last.
int stepIndex(int cur, int n, int delta);

// Stepping past the first or last file of a folder (DESIGN §15.5).
enum class FolderEnd : int { Wrap, Stop, Walk };
struct DirEntry { std::string name; bool dir = false; };
using DirLister = std::function<std::vector<DirEntry>(const std::string& dir)>;

std::string parentDir(const std::string& path);  // "" at the top
std::string joinPath(const std::string& dir, const std::string& name);
// Whether `path` is `root` or inside it.
bool within(const std::string& path, const std::string& root);
// The folder of `path` relative to `root` ("breaks/jungle"), or its own name when outside the root.
std::string folderLabel(const std::string& path, const std::string& root);

// The loadable file `delta` (+1 or -1) away from `path`, or "" when there is none. Wrap and Stop stay in the file's
// folder. Walk goes depth-first through `root` (the file's folder if it lies outside), files and subfolders sorted
// together, skipping folders with no loops, and wraps at the root's ends. Folders are listed one at a time, as needed.
std::string stepFile(const std::string& path, int delta, FolderEnd mode, const std::string& root, const DirLister& list);

std::string sidecarPath(const std::string& audioPath);  // "<audio path>.spools.json"

// A valid sidecar wins, then slices the file carries (REX, Acidized WAV), then auto-slicing when enabled.
SliceSource sliceSource(bool validSidecar, Origin origin, bool autoSlicing);

}
