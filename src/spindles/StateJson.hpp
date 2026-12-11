#pragma once
#include "../plugin.hpp"
#include "core/spindles/loopstate.hpp"

// JSON for Spindles' loop settings and slices, shared by the patch and the sidecar (DESIGN §18.11–18.12).
namespace spindles {

json_t* settingsToJson(const LoopSettings& s);
void settingsFromJson(json_t* j, LoopSettings& s);

// Boundaries, slot order and per-slice values.
json_t* slicesToJson(const LoopState& st);
bool slicesFromJson(json_t* j, LoopState& st);  // false when absent or malformed; st is then unchanged

}

namespace spindles {

// Sidecar files (DESIGN §18.11). Reading checks the audio's size and mtime, so a stale sidecar is ignored.
bool readSidecar(const std::string& audioPath, LoopSettings& s, LoopState& st);
// Returns false when the file could not be written (read-only folder) or the audio is missing.
bool writeSidecar(const std::string& audioPath, const LoopSettings& s, const LoopState& st);

}
