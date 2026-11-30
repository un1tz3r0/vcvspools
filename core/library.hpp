#pragma once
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

std::string sidecarPath(const std::string& audioPath);  // "<audio path>.spools.json"

// A valid sidecar wins, then slices the file carries (REX, Acidized WAV), then auto-slicing when enabled.
SliceSource sliceSource(bool validSidecar, Origin origin, bool autoSlicing);

}
