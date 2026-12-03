#pragma once
#include <cstdint>
#include <string>
#include "pattern.hpp"

namespace spools {

// The OPTS tab's settings (DESIGN §16.5), each a list of values picked by index, so dragging, the menu and
// double-click all work the same way.
enum class Opt : int { Grid, Steps, StartAt, StartFrom, LoopFrom, LoopTo, Loops, StepChance, End, EndChance, Alt, Mult,
	Pitch, Length, Offset, Rate, kCount };
constexpr int kOpts = int(Opt::kCount);

const char* optName(Opt o);
int optCount(const Pattern& p, Opt o);
int optIndex(const Pattern& p, Opt o);
int optDefault(const Pattern& p, Opt o);
void setOptIndex(Pattern& p, Opt o, int index);  // clamps and normalizes
std::string optLabel(const Pattern& p, Opt o, int index);

// The step strip's rows (DESIGN §16.5): a clip's chance (0..20 = 0..100 %), ratchet rate and repeat count.
enum class ClipRow : int { Chance, Rate, Repeat, kCount };
constexpr int kClipRows = int(ClipRow::kCount);
const char* clipRowName(ClipRow r);
int clipRowCount(ClipRow r);
int clipRowIndex(const Clip& c, ClipRow r);
void setClipRowIndex(Clip& c, ClipRow r, int index);
std::string clipRowLabel(ClipRow r, int index);

// Pattern operations (DESIGN §16.5). Options and length are kept.
void clearClips(Pattern& p);
void reverseClips(Pattern& p);            // the clips' spans in reverse order
void rotateClips(Pattern& p, int by);     // by steps, wrapping; step 1 gets the clip that wraps over it
void shuffleSlices(Pattern& p, uint32_t seed);  // which slice sits on each clip step

}
