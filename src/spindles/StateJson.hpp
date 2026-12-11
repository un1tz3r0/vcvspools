#pragma once
#include "../plugin.hpp"
#include "spindles/loopstate.hpp"

// JSON for Spindles' loop settings and slices, shared by the patch and the sidecar (DESIGN §18.11–18.12).
namespace spindles {

json_t* settingsToJson(const LoopSettings& s);
void settingsFromJson(json_t* j, LoopSettings& s);

// Boundaries, slot order and per-slice values.
json_t* slicesToJson(const LoopState& st);
bool slicesFromJson(json_t* j, LoopState& st);  // false when absent or malformed; st is then unchanged

}
