# Spools — Design

Spools is a VCV Rack 2 loop player and slicer in the spirit of ReCycle/Dr. Rex. It imports a loop, slices it on onsets or a beat grid, and plays the slices back from V/oct + gate or a free-running transport. Slices follow an external clock: tempo changes move slice *start times* and leave pitch alone.

Status: draft for sign-off. Implementation order lives in `TODO.md`.

## 1. Goals and non-goals

**Goals**
- Import REX2 (`.rx2`, unofficial), WAV, AIFF, FLAC, MP3 and Ogg Vorbis. Read slice and tempo metadata from Acidized WAV (`acid`, `smpl`, `cue `, `LIST/adtl`).
- Crop any region of the source file, by offset+duration in beats (at a BPM), seconds or samples.
- Detect tempo, or take a manual BPM. Slice on onsets, on a beat grid, or both, with adjustable onset sensitivity and grid-snap strength.
- Trigger slices from poly V/oct + gate. C4 (0 V) plays the start slice and each semitone is a slice offset. Each trigger plays `length` slices, timed to the incoming clock.
- Free-running loop mode with RUN, CLOCK, BAR and CONT inputs.
- Per-voice multimode filter, amp and filter ADSRs, and crossfades between overlapping slices.
- Global offsets plus per-slice parameters, edited through the display with multi-selection.
- Tail modes for when a slice's time slot and its audio length differ: cut, ring, loop, auto-loop, granular stretch/squeeze.
- Export as an Acidized WAV with slice markers.
- Large, colourful NanoVG display: waveform, slices, beat grid, playheads, loop region.

**Non-goals**
- Writing REX files. Official REX SDK integration. VCV Library distribution: releases are GitHub binaries only.
- Phase-vocoder time-stretch. Granular stretch is the only stretch algorithm.
- Effects beyond the per-voice filter. Sends are a later milestone (§11).

## 2. Architecture

Two layers:

```
core/   Rack-independent C++17 library: decoding, analysis, slicing, DSP, sequencing.
        Unit-tested on the host with doctest. Depends only on vendored single-header libs.
src/    Rack module, widgets, panel, JSON persistence. Thin glue over core/.
```

The plugin builds with `-std=c++17`, set after `plugin.mk` in the Makefile. `core/` never includes `rack.hpp`, so `make test` builds and runs `tests/` with the host compiler and no SDK.

### Threading

- **Audio thread** (`Module::process`) only reads an immutable `std::shared_ptr<const Loop>`. It never allocates, locks or frees.
- **Worker thread** (one per module, started lazily) handles decoding, resampling of analysis buffers, onset/tempo analysis, slicing, export and patch-storage writes. It builds a new `Loop` and publishes it with `std::atomic_store`. The old `Loop` is handed back over a lock-free SPSC queue so the worker frees it, not the audio thread.
- **UI thread** sends edit commands (slice moves, per-slice params, re-slice requests) over an SPSC command queue. Cheap edits, such as a per-slice param change, mutate a small `SliceParams` array that is double-buffered with an atomic index. Structural edits (adding, removing or moving slices, re-cropping) go through the worker and produce a new `Loop`.
- **Display** reads the current `Loop`, voice playheads and selection through atomics. Waveform min/max mip levels are part of `Loop` and computed on the worker.

## 3. Data model (`core/`)

```cpp
struct Audio {            // planar float, 1-2 channels, native sample rate
  float sampleRate; int channels; std::vector<float> data[2]; size_t frames;
};
struct SliceParams {      // per-slice values, summed with global offsets (§6.7)
  float startTrim = 0, endTrim = 0;   // seconds, ±0.25
  float gain = 0;                     // dB
  float pan = 0;                      // -1..1
  float pitch = 0;                    // semitones
  float cutoff = 0, res = 0;          // octaves, 0..1 offset
  float xfade = 0;                    // seconds offset
  bool  reverse = false;
  TailMode tail = TailMode::Inherit;
};
struct Slice { size_t start; double beat; SliceParams p; };   // end = next slice's start
struct Loop {
  std::shared_ptr<const Audio> source;     // full decoded file
  Range crop;                              // frames into source
  std::shared_ptr<const Audio> audio;      // cropped view, playback buffer
  double bpm; int beatsPerBar; double beats;
  std::vector<Slice> slices;
  Analysis analysis;                       // onset envelope, per-slice transient end, pitch period, loop candidates
  WaveformMips mips;
  std::string sourcePath; Origin origin;   // Rex, Acid, Plain
};
```

Slice beat positions come from the grid (or from REX/Acid metadata). Every timing decision in the sequencer is made in beats.

## 4. Import, crop, export

| Format | Library |
|---|---|
| WAV, AIFF, W64 | `dr_wav` (vendored, public domain/MIT-0) |
| FLAC | `dr_flac` |
| MP3 | `dr_mp3` |
| Ogg Vorbis | `stb_vorbis` |
| REX2 (`.rx2`) | `core/rex.cpp`: our own C++ port of the reverse-engineered IFF + DWOP description in [schwung-rex](https://github.com/charlesvestal/schwung-rex) (MIT), with full 24-bit precision. Labelled *unofficial* in the UI and docs. REX1 `.rex`/`.rcy` use a different, undocumented layout and are not supported yet. |

- **REX import** keeps the decoded audio, the slice positions, the tempo, the bar/beat signature and the loop length. Slice beat positions come from the REX PPQ positions. Ignored: REX envelope settings, transient-stretch settings, and anything else the decoder can't recover.
- **Acidized WAV import** reads the `acid` chunk (tempo, beats, root note, one-shot flag), `cue ` points with `LIST/adtl/labl` as slices, and `smpl` loops as the loop region. Without `acid`, beats are derived from analysis.
- **Crop** is non-destructive: `Loop.crop` is a range into `source`. Units are beats@BPM, seconds or samples. Offsets and durations are typed into context-menu text fields, or set by dragging the crop handles in *Crop view* (§8). Re-cropping keeps slices inside the new range and clips the rest.
- **Export** writes the cropped audio (32-bit float or 24-bit PCM) with `acid` (tempo/beats), `cue `+`LIST/adtl/labl` (one per slice) and `smpl` (loop region). Per-slice params go in an `spls` RIFF chunk (JSON) that other tools ignore. Spools re-imports its own exports losslessly.

## 5. Analysis (`core/analysis/`)

Runs on the worker after import or crop, and again when the sensitivity, grid or BPM settings change. Analysis is cached per crop, so re-slicing reuses the onset envelope.

1. **Onset envelope**: mono mix, STFT (1024/256, Hann, in-house radix-2 FFT), log-magnitude spectral flux, half-wave rectified, then high-pass filtered.
2. **Onset picking**: adaptive threshold = median over ±N frames + `δ`. `δ` is driven by the *Onset sensitivity* control. A minimum inter-onset gap applies. Each onset is refined to a local energy rise, then to the nearest preceding zero crossing.
3. **Tempo**: autocorrelation of the onset envelope, weighted by a log-normal prior centred on 120 BPM over 60–200, then a comb-filter bank to pick the octave. If crop duration × BPM is within 1.5 % of a whole number of bars, BPM is nudged to exactly fit (so loops loop). Manual BPM overrides this. *Halve*, *double* and *tap* are menu actions.
4. **Beat grid**: phase found by cross-correlating an impulse train with the onset envelope, or set to crop start when the crop is bar-aligned (the default).
5. **Slicing modes**: *Onsets*, *Grid* (1/4, 1/8, 1/16, 1/32, triplets), *Hybrid* (grid points plus strong onsets). *Grid snap strength* (0–100%) moves each onset toward its nearest grid line: `pos = lerp(onset, grid, s)`. Each slice's `beat` is its (snapped) position in beats.
6. **Per-slice features** for tail modes:
   - *Transient end*: the first frame after the attack peak where flux falls below a fraction of its peak and the envelope slope flattens.
   - *Fundamental period*: YIN over the post-transient region, with a confidence value.
   - *Auto-loop candidates* (§6.5).

## 6. Playback engine

### 6.1 Time base

- `beatPeriod` (seconds per quarter note) comes from CLOCK edges ÷ PPQN (1, 2, 4, 8, 24, 48, 96). It is smoothed with a short median, and jumps immediately on a large change. With no clock patched, it comes from the manual BPM or the loop BPM.
- A beat-phase accumulator advances by `dt / beatPeriod`. All sequencing runs on it, so tempo changes apply mid-slice.
- *Bar length* (beats per bar, from the loop by default) and *bars per cycle* (1–64 or ∞) define when an automatic CONT fires (§6.3).

### 6.2 Note mode (default)

- **Region**: `[loopStart, loopEnd]` in slice indices. Start-slice, offsets and phrases all wrap inside it.
- **Trigger**: on a gate rising edge per poly channel, `offset = round(12 · V/oct)` and `first = wrap(startSlice + offset)`. Negative offsets play earlier slices. Rising edges are delayed to the next *launch quantize* division (off, 1/32 … 1 bar) when that is enabled.
- **Phrase**: slices `first … first+length-1` (wrapping), in *direction* order. Slice *k* starts `Σ beatLen` beats after the trigger, where `beatLen = slice[k+1].beat - slice[k].beat`. A gate that falls before the first slice ends counts as a trigger and plays the phrase once. A gate still high at the first slice boundary is a held gate: it repeats the phrase at its end, up to *loop count* times (∞ allowed). When the gate falls, the current slice finishes and the voice releases.
- **Retrigger** on the same channel cuts the old phrase with the crossfade.
- **Poly**: up to 16 channels, following the V/oct/GATE channel count. Each channel is an independent voice.

### 6.3 Loop mode

- One transport voice plays the region continuously, with direction and count. RUN gates the transport, and its rising edge resets to the start slice.
- **CONT** (trigger): resets to `startSlice` and aligns the beat phase to the next clock edge. It is also injected automatically every *bars per cycle* bars, unless that is set to ∞.
- **BAR** (trigger): realigns the bar phase without resetting the slice position. Use it when an external sequencer loops at a bar boundary.
- V/oct in loop mode adds an offset to the slice position (beat-repeat/chop effects). The GATE input is ignored.

### 6.4 Direction and reverse

Phrase/sequence direction: *forward*, *reverse*, *ping-pong* (alternate passes forward and backward), *random* (a random slice of the phrase each step). Per-slice `reverse` plays the slice's audio backwards from its end trim, independent of the sequence direction.

### 6.5 Slice voice and tail modes

Each voice owns two `SlicePlayer`s, so an outgoing and an incoming slice can overlap during a crossfade. A `SlicePlayer` reads `audio` with 16-tap windowed-sinc interpolation (8-tap in eco mode) at rate `2^(pitch/12) · srcRate / engineRate`.

The slot is `beatLen · beatPeriod · duration`, where *duration* is a fraction 0.05–1 of the slice's slot (gate length). The audio is `(end - start) / rate`, trims included. The *tail mode* decides what happens when the two differ:

| Mode | slot > audio | slot < audio |
|---|---|---|
| **Cut** | silence after the audio | fade out at slot end (xfade time) |
| **Ring** | audio plays to its end; the amp env handles release | as Cut |
| **Loop** | post-transient region loops (fwd or ping-pong) with crossfade, from loop points set on the display | as Cut |
| **Auto-loop** | as Loop, with loop points chosen automatically (below) | as Cut |
| **Stretch** | post-transient region is granularly stretched to fill the slot | post-transient region is granularly squeezed; the transient keeps its original timing |

- **Auto-loop point search** (offline, per slice): candidate lengths are integer multiples of the fundamental period (or, if YIN confidence is low, lengths from an envelope-flatness search). Each candidate is scored by normalized cross-correlation of the windows at loop start and end, plus RMS and spectral-centroid continuity. The best one wins, then both ends snap to matching-slope zero crossings.
- **Granular stretch/squeeze**: the transient segment (onset → transient end, with a *transient preserve* control 0–100% that scales it) plays at native timing. The remainder plays as overlapping Hann grains. Grain size is about 2–4 periods (or 40 ms when no pitch is found), and grain hop is set so the result fits the slot. A small random position jitter reduces phasing. The *tail percentage* control limits how much of the slice may be stretched.

### 6.6 Per-voice DSP chain

`SlicePlayer ×2 (overlapping) → gain/pan → filter → amp VCA → L/R`

- **Crossfade**: the *overlap* control (0–50 ms, plus the per-slice xfade offset) sets how long the outgoing slice fades out, with a raised-cosine curve, under the incoming one. The incoming slice keeps its attack: it only gets the 1 ms declick, so transients stay sharp.
- **Filter**: TPT/ZDF state-variable filter, 12 dB LP/BP/HP/Notch, plus a 24 dB LP (two cascaded SVFs with resonance compensation). Cutoff is in V/oct around 261.6 Hz (C4), with 10 octaves of range. Coefficients are updated every 4 samples.
- **Envelopes**: amp ADSR and filter ADSR with a bipolar amount (±5 octaves), exponential segments. *Retrigger* is per slice (default) or per note.

### 6.7 Parameter resolution

`effective = clamp(global_knob + cv·attenuverter + slice.p.x)` for every per-slice parameter. Global-only parameters (envelopes, filter type, clock settings, region, length) use only knob + CV. This is evaluated at slice start, except pitch, cutoff, resonance and volume, which are also smoothed and updated every 32 samples.

## 7. Module I/O (40 HP, resizable)

**Inputs** (P = polyphonic)

| Jack | |
|---|---|
| V/OCT (P), GATE (P) | slice offset; trigger/gate |
| CLOCK, RUN, CONT, BAR | transport |
| CV: START SLICE, LENGTH, START TRIM, END TRIM, PITCH (P), CUTOFF (P), RES, VOL (P), XFADE, QUANT | each has a small attenuverter |

**Outputs**: L, R (P); SLICE (P, 1/12 V per slice index, so it can be patched straight back into V/OCT); TRIG (P, 1 ms on each slice start); EOC (P, end of phrase/cycle); AMP ENV (P), FILT ENV (P), both 0–10 V.

**Knobs**: start slice, length (1–64), start trim, end trim, pitch (±24 st), cutoff, resonance, volume, xfade overlap, duration, launch quantize, grid snap, onset sensitivity, BPM (manual; fully counter-clockwise = auto), loop start, loop end, loop count, amp ADSR, filter ADSR + amount.

**On the display** (Settings page and per-page toolbars, to save panel space): mode (note/loop/pattern), direction, tail mode, filter type, slicing mode/grid, PPQN, bar length, bars per cycle, retrigger mode, interpolation quality, transient preserve, tail %.

The panel was 36 HP until 2.10.1, when the per-slice outputs took a column on the right and it became 40 HP. From 2.11.1 it is drawn in NanoVG and can be dragged from 40 to 120 HP; extra width goes to the display.

## 8. Display and interaction

Drawn with NanoVG in `drawLayer(1)`, so it stays lit when the room lights are dimmed. The background is dark neutral and the content colour is light.

- **Legibility at 100% zoom** is a hard requirement. Rack draws 1 panel px = 1 screen px at 100% (a 36 HP panel is 540 px wide). Minimum sizes, in NanoVG px: 11 for display body text, 13 for tabs and readouts, 16+ for the main BPM/slice readout. Display text has ≥ 7:1 contrast on its background. Panel labels are ≥ 2.6 mm cap height in the SVG (about 10 px). Fine detail such as grid ticks can be thin, but never text. Every UI change is checked with a 100%-zoom screenshot before it is committed.
- **Pages**: a tab row across the top of the display picks the page.
  - **Loop**: the default page. It shows the cropped loop with slices, the region and playheads. A *Crop* toggle switches to the whole source file with crop handles.
  - **Slice**: a zoomed editor for the selected slice. It shows start/end trims, the transient-end marker, loop points (manual or auto), and the tail mode, with per-slice parameters as numeric fields.
  - **Pattern**: the remap sequencer (§11). It appears only once that milestone lands.
  - **Settings**: global options that don't fit on the panel (the list in §7).
- Pages are `Page` subclasses sharing a `DisplayContext` (the current `Loop`, the selection, the voice state and a param-edit API). Adding a page doesn't touch the others.
- **Drawing**: waveform from min/max mips (a level is chosen per pixel). Slices are filled with hues spread evenly around OKLCH. Beat and bar grid lines, the loop region shaded, one playhead per active voice tinted with its slice's hue, selected slices outlined, BPM/beats/slice count/selection readout, and an *unofficial REX* badge when relevant.
- **Mouse**:
  - Click a slice to select it, and click it again to deselect.
  - Shift/Ctrl-click adds to or removes from the selection. Click empty space to clear it.
  - Drag a slice boundary to move it (with grid snap unless Alt is held). Drag a trim handle for per-slice start/end trim. Drag the loop handles to set the region.
  - Double-click to add a slice. Ctrl-double-click a boundary to delete it.
  - Scroll to zoom, and drag with the middle button to scroll the view.
  - Right-click opens the context menu: load, export, crop fields, BPM tools, re-slice, reset slice params.
- **Selection editing**:
  - With no selection, the knobs are global offsets.
  - With a selection, the per-slice knobs (start/end trim, gain, pan, pitch, cutoff, res, xfade) edit the selected slices. On selection change each knob jumps to the mean of the selection (global value kept aside), and a ring on the knob shows the selection's spread.
  - Turning a knob applies the delta to every selected slice, so relative differences are kept. Shift-click on a knob first sets every selected slice to the mean, then adjusts absolutely.
  - Clearing the selection restores the global knob values.
  - CV always modulates the global offsets.
  - Every edit is undoable through Rack's history (`history::ModuleChange` with JSON snapshots of slice params).

## 9. Persistence

`dataToJson` stores the source path and origin, the crop, BPM and grid settings, slicing and analysis settings, the slices (position, beat, params), the mode and transport settings, and the view zoom. Selection is not saved.

By default the cropped audio is also written to the module's patch storage directory as `loop.wav`, using the exporter (§4). Patches therefore load without the original file. The audio cap is 5 minutes at the source rate. Menu option *Reference file only* skips embedding. Load order: patch storage, then source path, then "missing file" shown on the display with the slice map kept.

## 10. Testing and tooling

- `tests/`: doctest, one file per core area (decoders, rex, acid chunks, analysis, slicing, sequencer timing, tail modes, filter, envelopes, export round-trip). `make test` builds and runs them with the host compiler and no Rack SDK.
- Fixtures: `tools/make_fixtures.py` (numpy + stdlib `wave`) generates small synthetic loops: click trains at known BPM, sine+noise drums, chords for pitch/loop tests, and Acidized WAVs. Its output is committed so CI doesn't need Python. REX tests use small `.rx2` files from a permissively licensed source in `tests/fixtures/rex/`, and are skipped when none is present.
- DSP tests check behaviour: timing to ±1 sample, filter response at test frequencies, loop-point continuity, no allocation in `process` (via an allocation-counting hook in test builds).
- CI: a `test` job (Linux host) runs before the four platform builds.
- Benchmarks (`make bench`, not in CI): 16 voices, sinc16, stretch mode. Target under 3% of one core at 48 kHz on a modern x86.

## 11. Later milestones (designed for, not in the proof of concept)

- **Slice remap sequencer (Pattern mode)**: a second sequencer that plays slices in any order, for jungle/DnB-style re-chopping. It becomes a third mode next to note and loop, and is clocked by the same time base and transport.
  - A pattern has up to 64 steps. Each step holds: slice index (or rest), length in grid ticks (1/32 … 1 bar) plus a ± nudge, ratchet count (1–8) with a ratchet-rate curve, velocity with a ramp across the ratchets, duration (gate fraction), reverse and pitch offset.
  - Pattern-level loop start/end and count, plus a direction setting.
  - V/oct offsets the slice index of every step, as in loop mode.
  - Editing happens on the Pattern page. Steps are drawn as blocks tinted with their slice's hue. Drag vertically to change the slice, drag an edge to change the length, scroll for ratchets, and Alt-drag for velocity. *Init from loop* (identity order), *shuffle* and *reverse* are menu actions.
  - Patterns are saved in the patch JSON and in the exported `spls` chunk.
- Per-slice FX send A/B (poly outputs) and per-slice CV A/B outputs, edited like other per-slice params.
- Resizable panel: the panel is drawn in NanoVG, the display grows with width, and controls stay in a fixed-width column.
- Expanders, if the panel runs out of room.

## 12. Licensing and dependencies

- Spools: GPL-3.0-or-later (`LICENSE` added in the first code milestone).
- Vendored: dr_wav/dr_flac/dr_mp3 (public domain/MIT-0), stb_vorbis (public domain/MIT), pffft (BSD-like, from Rack's SDK), doctest (MIT, tests only), schwung-rex format description and reference decoder (MIT; attribution in `vendor/README.md`).
- REX support is unofficial and unaffiliated with Reason Studios. Docs say so, and bugs go to this repo.

## 13. Risks

- **REX decoder coverage**: REX1 `.rex`/`.rcy` don't decode, and the decoder has only been checked against an independent encoder, not against ReCycle-made files. Mitigation: the `RexReader` interface, a clear error on the display, and the Acid WAV path as a fallback.
- **CPU**: 16 voices × 2 players × sinc16 + stretch. Mitigation: an eco interpolation option, voices that skip silence, and benchmarks per milestone.
- **Knob retargeting** fights Rack's param model (the knob shows the selection value while CV modulates the global value). Mitigation: global values live in module state, and the knobs hold only the "current target" value.
- **Panel space** at 36 HP (§7).

## 14. Redesign (2.12 onward)

Status: implemented in 2.12–2.13, superseded by §15. §14.3–14.4 (load order, sidecars) still apply.

Spools has grown more knobs and pages than anyone uses. The redesign brings it back toward Reason's Dr. Octo Rex: load a loop, it is sliced, it plays, and the few things you change while playing are on the panel. Rarely used settings stay in the right-click menu, and some features go entirely.

![Panel mock, dark](docs/images/v3-dark.png)
![Panel mock, light](docs/images/v3-light.png)

### 14.1 Panel (32 HP, fixed width)

The panel is drawn in NanoVG in the style of the author's other modules (orbit, marionette): a title at the top and a maker line at the bottom, screws, pastel knobs with dark rims, and leader lines from the LCD to the controls. Light and dark follow Rack's panel theme. Resizing is removed.

- **Selectors** (left column): stepped knobs whose value is shown in the LCD's left gutter at the end of each knob's leader line.
  - MODE: NOTE, LOOP
  - TAIL: RING, CUT, LOOP, STRETCH. LOOP uses manual loop points when a slice has them and searches for points otherwise (the old Auto-loop).
  - DIR: FWD, REV, PING, RAND
  - SLICE: OFF, AUTO (onsets), 1/4, 1/8, 1/16, 1/32. This is how a loop without slice data is cut on load. Turning it re-slices the current loop as one undo step.
  - FILTER: OFF, LP, BP, HP
- **Knobs**, each with an attenuverter and a CV jack: START, LENGTH, PITCH, DECAY, CUTOFF, RES, LEVEL. Their values sit in the LCD's bottom row, colour-matched, with a leader line to each knob. DECAY replaces both ADSRs: it is the amp decay of each slice (FULL at the top lets the slice play out). The amp attack is a fixed 1 ms declick.
- **Slice edit**: with slices selected on the LCD, PITCH, DECAY, CUTOFF, RES and LEVEL edit the selected slices, as Dr. Octo Rex's slice edit does. The value row then shows the selection's values with a `SLICE n` tag. CV still offsets the global values.
- **Inputs**: V/OCT, GATE, CLOCK, RESET, RUN.
- **Outputs** (in a dark box): L, R, TRIG, SLICE, EOC.

### 14.2 LCD

A black screen in a dark bezel, with Rack's ShareTechMono (the Fundamental LCD font) at 13 px and above. Lines and the playhead have a soft glow.

- **Header**: ◂ ▸ spin buttons, then the file name with a ▾ dropdown, a source badge (REX, ACID, SIDECAR, AUTO), the BPM in amber, and the file's position in its folder (3/42).
- **Waveform**: one slice per column band, outlined and lightly filled. The playing slice is amber, slices outside START/LENGTH are dimmed, and playheads are white. Slice numbers run along the bottom.
- **Mouse**: as before. Click to select, Shift/Ctrl-click to extend, drag a boundary to move it, double-click to add a slice, Ctrl-double-click to delete one, and scroll to zoom.

### 14.3 Loading and browsing

- **Browse the folder**: ◂ and ▸ load the previous or next loop in the current file's folder, wrapping at the ends. The ▾ dropdown lists the folder's loops (all supported extensions, natural sort) with the current one marked. The folder is listed when a file loads and again when the dropdown opens. While the transport runs, a new loop swaps in at the next phrase start.
- **Where slices come from**, in order:
  1. a sidecar file next to the audio (§14.4);
  2. slices in the file itself (REX, Acidized WAV markers);
  3. auto-slicing with the SLICE selector, unless it is OFF;
  4. otherwise, one slice for the whole loop.

### 14.4 Sidecar files

`<file name>.spools.json` sits next to the audio file, for example `amen.wav.spools.json`. It holds:
- a format version;
- the source file's size and modification time, so a stale sidecar is ignored;
- BPM and crop;
- the slices, with their per-slice settings.

It is written after auto-slicing and after every slice edit. Writes are debounced by 1 s and happen on the worker thread, by writing a temporary file and renaming it. If the folder is read-only, the write is skipped and the header shows a small `RO` mark. A menu item, *Write sidecar files*, turns this off; it is on by default.

### 14.5 Removed

- Panel: IN/OUT trims, XFADE, DUR, QUANT, BPM knob, FROM/TO, the filter envelope and both ADSRs, F.ENV, the CONT and BAR inputs, and the AENV, FENV, SEND A/B and CV A/B outputs.
- Display: the SLICE, PATTERN and SETTINGS pages.
- Features: Pattern mode, per-slice sends and CV, the resizable panel.

### 14.6 Kept, in the right-click menu

Clock PPQN, quality, embed audio, onset sensitivity, crop, loop tempo tools, slice evenly, export, retrigger, and *Write sidecar files*.

Patches from 2.11 and earlier load with their slices and per-slice settings. Settings for removed controls are dropped.

## 15. Slice-pattern sequencer (2.14 onward)

Status: draft for sign-off. Where this section and §1–§14 disagree, this section wins.

Spools becomes a slice-pattern sequencer with eight loop slots. Each loop is sliced on load. You rearrange its slices by dragging them onto a step grid, keep eight such patterns per loop, and switch loops from pads. The look follows the Concrète reference: a large display with lanes and a tab row, white knobs over their CV jacks, and outputs in a black box. Red is the default accent to set it apart from the reference.

![Edit mode, dark](docs/images/s15-dark-edit.png)
![Edit mode, light](docs/images/s15-light-edit.png)
![Play mode, dark](docs/images/s15-dark-play.png)
![Play mode, light](docs/images/s15-light-play.png)
![Blue accent option](docs/images/s15-dark-edit-blue-option.png)

The mockups are rendered from `mock.html` in the project's `spools-redesign-v3/` folder, at 600 × 380 px (100% zoom) and 2×.

### 15.1 Panel (40 HP, fixed width)

NanoVG-drawn. The title SPOOLS is top left, `un1tz3r0` top right, with screws in the corners. Panel labels use Inter SemiBold at 11 px or more, and display text a monospace face at 11 px or more. Light and dark follow Rack's panel theme.

| Control | Type | Range, default | CV jack below it |
|---|---|---|---|
| RATE | knob | 40–300 BPM, default the loop's tempo. Ignored while CLOCK is patched. | CLOCK (PPQN in the menu, default 4) |
| MULT | stepped knob | ×1/8, ×1/4, ×1/2, ×1, ×2, ×4, ×8; default ×1. Applies to RATE and to CLOCK. | RESET |
| PATTERN | stepped knob | 1–8 | SLT/PAT, 1 V/oct: octaves pick the slot, semitones the pattern (§15.4) |
| LENGTH | knob | 0.25–4.0, default 1.0. Multiplies each step's own length. | LEN CV, 1 V = 1.0 |
| PITCH | knob | ±24 semitones | V/OCT |
| LOOP | knob | Slides every slice's tail loop window by ±100% of its size | LOOP CV, 1 V = 20% |

Beside the knob columns are INDEX above and GATE below. To their right is the black output box: PAT, TRIG, CV A and CV B on top, and L, R, SLICE and END below. A dotted line on the panel runs from PAT to INDEX to show the normal.

| Jack | Signal | Unpatched |
|---|---|---|
| GATE in | gate or trigger. A rising edge launches. | normalled to the sequencer's step trigger |
| INDEX in | 1 V/oct, one semitone per slice, C4 = slice 1, wraps both ways | normalled to PAT out |
| PAT out | the sequencer's index, same scale. It changes only on steps that hold a clip. | — |
| TRIG out | 1 ms trigger at every slice start, from any voice | — |
| SLICE out | index of the slice actually playing (after the INDEX chain), same scale | — |
| CV A, CV B out | the playing slice's per-slice values, ±10 V, holding between slices | — |
| END out | trigger at the end of the pattern | — |
| L, R out | audio, ±5 V. A mono file goes to both. | — |

### 15.2 Display

The display is always dark with bright ink, on both the light and the dark panel, so it stands out from either one. Colours come from one accent hue. The context menu offers the twelve hues of the colour wheel (red, red-orange, orange, yellow-orange, yellow, yellow-green, green, blue-green, blue, blue-violet, violet, red-violet), with red as the default.

From top to bottom:

1. **File row**: ◀ ▶ (previous and next file, §15.5), the file name with ▾ (a popup listing the folder's loadable files, current one marked), LOAD (the file chooser), the folder and position (`breaks/jungle 3/42`), then the slot number, loop BPM and MULT.
2. **Tab row**: an EDIT/PLAY toggle, then the per-slice tabs PITCH, LOOP, LEVEL, DECAY, CV A and CV B, then `PAT` and the eight pattern buttons. The current pattern is filled; patterns with content are outlined.
3. **LOOP lane**: the whole loop in slice bands, numbered, with the waveform coloured (§15.6). The selected slice is outlined with drag handles on its edges and shows its loop points as a bracket. A muted slice is hatched with an M. The playhead is drawn on top.
4. **Parameter strip**: the active tab's value for each slice, as a number and a small bar.
5. **EDIT mode**: a step ruler and the PATTERN lane. Each clip shows the loop from its slice onward up to the next clip, labelled `S7` (and `×1.5` when its length is not 1). A tail past the next clip is drawn as an accent-coloured hatch.
5. **PLAY mode**: the ruler and the PATTERN lane give way to eight slot pads in two rows of four. Each pad shows the slot number, file name and a mini waveform. The playing pad is outlined and marked ▶, with its playhead. A queued pad has a dashed outline and NEXT. An empty pad says *empty*.

Mouse:

- LOOP lane: click selects, Shift/Ctrl-click extends, dragging an edge moves it, double-click splits at the pointer, Ctrl-double-click on an edge merges the slices on either side, M or the slice's context menu toggles mute, and dragging the bracket handles sets loop points. Scroll zooms. Every edit is one undo step.
- Parameter strip: vertical drag edits. With several slices selected they all move together. Double-click resets.
- PATTERN lane: drag a slice from the LOOP lane and drop it on a step to place a clip there. Drag a clip to move it, drag it off the lane to delete it, and drag vertically on a clip to set its length. Step 1 can't be left empty: deleting its clip puts slice 1 back.
- Pads: a click queues that slot (§15.4) and makes it the slot being edited.

### 15.3 Patterns and playback

- **Grid**: 16 steps per bar by default; the menu offers 8, 12, 16, 24 and 32. A pattern is 1–64 steps long (default 16), set in the menu or by dragging the end marker on the ruler. The lane scrolls when a pattern is longer than 32 steps.
- **Clip**: a step, a slice and a length (default 1.0). A clip plays the loop from its slice's start and carries on through later slices until the next clip starts, so the default pattern (slice 1 on step 1) plays the loop straight through.
- **Launch**: on a rising GATE, INDEX is sampled and that slice starts. With both unpatched, the sequencer drives GATE and INDEX, so a pattern plays its clips. Patching INDEX alone lets an outside chain (a quantizer, a sample and hold, a random source) change which slice each step plays. A held gate keeps playing on through the loop.
- **Length and tails**: a clip's length is its own value times LENGTH (plus LEN CV). At 1.0 it plays until the next clip. Above 1.0 it keeps sounding past the next clip: its tail loops between its slice's loop points with a short crossfade, on top of the next clip, which plays normally. Below 1.0 it stops early, with the usual declick.
- **Voices**: 4, each with its own slice player. A new clip takes a free voice, or else steals the oldest tail. Only one voice is ever playing a clip's main body; the others are tails.
- **Pitch**: PITCH + V/OCT + the slice's own pitch, independent of tempo, using the existing sinc resampler.
- **Mute**: a muted slice is silent wherever it plays. TRIG and SLICE still fire.
- **Tempo**: one step lasts 1/16 bar at the effective tempo (RATE or CLOCK, times MULT). Slices aren't stretched; they start on time and are cut or overlap by their lengths.
- **Switching**: a new pattern (buttons, the PATTERN knob, SLT/PAT) starts when the current one ends. RESET restarts the current pattern at step 1 and applies a pending switch at once.

### 15.4 Slots

Eight slots. Each holds a file, its slices and per-slice settings, its eight patterns, and its own BPM. The file row, tabs, LOOP lane and PATTERN lane always show the slot being edited.

- A pad click queues its slot. It starts at the next launch point, set in the menu: *Pattern end* (default), *Bar*, *Beat* or *Immediately*. The playing slot keeps going until then.
- **SLT/PAT** jack, 1 V/oct from C4 = slot 1, pattern 1. The whole octave picks the slot (C4 slot 1 … C11 slot 8, clamped), and the semitone within it picks the pattern (C pattern 1 … G pattern 8; G♯–B stay on 8). The PATTERN knob adds to the semitone, wrapping within 1–8. A change queues the slot or pattern exactly as a pad or pattern button would, so it takes effect at the next launch point or pattern end. While the jack is patched, it decides the playing slot, and the pads only choose which slot is being edited. Empty slots are skipped to the next filled one above.
- ◀ ▶, the file popup and LOAD load into the slot being edited. While that slot is playing, the new file swaps in at the next launch point, as in 2.13.
- *Clear slot* in the context menu empties the slot being edited and stops it if it is playing. An empty slot plays silence and still runs its clock, so END and the pattern timing keep going.
- Patches from 2.13 and earlier load into slot 1, with a single default pattern.

### 15.5 File browsing

- ◀ and ▶ load the previous or next loadable file in the current file's folder, in natural, case-insensitive order (`amen_2` before `amen_10`).
- *At the end of a folder* (menu): *Wrap* (default), *Stop*, or *Walk the tree*. *Walk the tree* moves through the whole tree in depth-first order, with files and subfolders sorted together. ▶ from a folder's last file goes on to the next file found after that folder. ◀ from the first file goes back to the last file found before it, climbing as many levels as needed. Folders with no loadable files are skipped.
- The walk never climbs above the *browse root*. *Set browse root to this folder* in the menu sets it; by default it is the user's home folder. At the root's first or last file, ◀ or ▶ wraps.
- The ▾ popup lists the current folder's loadable files. It is read on the worker thread when the popup opens and when a file loads. Large trees are walked lazily, one folder at a time, never on the audio thread.

### 15.6 Waveform colour

The worker computes a 3-band spectrum (below 250 Hz, 250 Hz–4 kHz, above 4 kHz) for each waveform mip bin, alongside the existing peaks. Each column's colour mixes red (low), green (mid) and blue (high) by band energy, as in Traktor's waveform. On the light display the colours are darkened for contrast. The menu offers a second scheme, *Per-slice palette*, which colours whole slices from four alternating accent-related hues.

### 15.7 Context menu

Clock PPQN, grid divisions, pattern length, launch point, end-of-folder mode, browse root, accent colour, waveform colour, auto-slice sensitivity, crop and tempo tools, quality, embed audio, *Write sidecar files*, export, and *Clear slot*.

### 15.8 State

The patch stores all eight slots: file path or embedded audio (the 5 min cap applies to each slot), slices and per-slice values (pitch, loop points, level, decay, CV A, CV B, mute), the eight patterns, the current pattern, the slot being edited and the one playing, and the menu settings. The sidecar format gets a version 2 that also holds the patterns, so a file's chops follow it into other patches.

### 15.9 Removed

The §14 selectors (MODE, TAIL, DIR, SLICE, FILTER), the filter, the START, DECAY, CUTOFF, RES and LEVEL knobs, the RUN input, and the EOC output. Slice level and decay live on as per-slice tabs. Auto-slicing settings and tail behaviour move to the menu. Note mode (V/oct with a phrase length) is replaced by GATE + INDEX.

## 16. Pattern options, ratchets and tempo (2.17 onward)

Status: signed off 2026-12-03. Where this section and §15 disagree, this section wins.

### 16.1 Panel (48 HP, fixed width)

Two columns join the six, so the panel grows to 48 HP (720 × 380 px). The display widens with it; INDEX/GATE and the output box move right. The columns, left to right:

| Knob | Range, default | Jack below it |
|---|---|---|
| RATE | ×1/4 … ×4, exponential, default ×1 (centre) | CLOCK |
| MULT | ×1/8 … ×8 in powers of 2 | RESET |
| PATTERN | 1–8 | SLT/PAT |
| LENGTH | 0.25–4.0 | LEN CV |
| PITCH | ±24 st | V/OCT |
| OFFSET | ±1 pattern cycle, default 0 | OFS CV, 1 V = 20 % |
| RATCHET | ±3 rate positions, default 0 | RAT CV, 1 V = 1 position |
| REPEAT | ±8 hits, default 0 | REP CV, 1 V = 1 hit |

OFFSET takes over LOOP's parameter and jack ids, so old cables carry over. The tail loop window is then set per slice only (its loop points in the LOOP lane).

### 16.2 Tempo

The base tempo is CLOCK when it is patched, or else the internal tempo: the loop's BPM when the first file loads, changed in the context menu (**Internal tempo**: type, halve, double or tap). RATE then multiplies it, and MULT on top, whether or not CLOCK is patched. Nothing ignores RATE. Patches from 2.16 move their RATE BPM into the internal tempo and set RATE to ×1.

### 16.3 Per-pattern options

Each pattern carries these options. The defaults reproduce 2.16's behaviour.

- **Grid**: the step size, from 1 bar down to 1/64 (1, 1/2, 1/4, 1/8, 1/12, 1/16, 1/24, 1/32, 1/64), default 1/16. It replaces the global **Transport → Grid**. (Patterns only existed in unreleased builds, so old values are not carried over.)
- **Steps**: 1–64, as now.
- **Start at**: when this pattern starts after a switch to it (pattern or slot): *now*, 1/32, 1/16, 1/8, 1/4, 1/2, 1 bar, 2 bars, 4 bars, or *pattern end* (default). The incoming pattern's setting decides. It replaces **Transport → Start a new slot**.
- **Start from**: *Restart* (default) begins at step 1. *Continue* takes the beat position the outgoing pattern had reached, wrapped to this pattern's length. The clip under that step starts part-way through, at the matching point, so you can cut between loops without them starting over.
- **Offset**: OFFSET (knob plus CV, and a per-pattern offset) shifts the read position forward or back by up to one whole pattern cycle. It applies all the time, so moving it scrubs through the pattern.
- **Loop**: a step range (default: the whole pattern) and a count (1–16 or ∞, default 1). Play runs from step 1. At the loop's end it jumps back to the loop's start until the range has played *count* times, then plays on to the pattern end.
- **End action**: what happens at the pattern end. The choices are *repeat* (default), *next*, *previous*, *first*, *random*, *pattern 1–8* and *stop*. It fires with **End chance** (default 100 %); otherwise the **Alternate action** fires (default *none*, meaning repeat). END pulses at every pattern end either way.
- **Step chance**: a multiplier, 0–200 %, default 100 %, on every clip's own chance (§16.4).
- **Offsets to panel values**: PITCH (±24 st), LENGTH (× 0.25–4), OFFSET (±1 cycle), MULT (±3 steps) and RATE (× 1/4–4). They are added to, or multiplied with, the knob and CV values while this pattern plays.

### 16.4 Per-step chance and ratchets

Each clip gets three more values:

- **Chance**: 0–100 %, default 100 %, times the pattern's step chance. A clip that doesn't fire leaves the previous clip playing on.
- **Ratchet rate**: hits per step: ×1, ×2, ×3, ×4, ×6 or ×8. The default is ×1.
- **Repeat**: the number of hits, 1–16, default 1 (no ratchet). A hit restarts the clip's slice; the last hit plays on normally until the next clip. If there are more hits than fit in a step, they run on into the following steps, so count and rate together set the ratchet's duration.

RATCHET (plus RAT CV) moves every clip's rate up or down the list, and REPEAT (plus REP CV) adds to every clip's count. Both are read when a clip launches. TRIG fires on every hit.

### 16.5 OPTS tab

A seventh tab, **OPTS**, sits after CV B. The slice tabs narrow to fit beside the pattern buttons. In EDIT mode, OPTS swaps the LOOP lane, strip and PATTERN lane for the shown pattern's options page:

- **Settings** in four columns of name and value: GRID, STEPS, START AT, START FROM; LOOP FROM, LOOP TO, LOOPS, STEP CHANCE; END, END CHANCE, ALT, MULT; PITCH, LENGTH, OFFSET, RATE. Values that differ from the default show in the second accent. Drag a value vertically or click it for a menu. Double-click resets.
- **Step strip**: the pattern's steps with three rows, CHANCE, RATE and REPEAT, edited like the parameter strip.
- **Operations**: COPY TO… (any pattern of any slot), CLEAR, REVERSE, ROTATE ◀ ▶ and SHUFFLE (shuffles which slices sit on the clip steps). Each is one undo step.

Previews as built (2.18):

![Edit mode, dark](docs/images/s16-dark-edit.png)
![Edit mode, light](docs/images/s16-light-edit.png)
![OPTS tab, dark](docs/images/s16-dark-opts.png)
![OPTS tab, light](docs/images/s16-light-opts.png)

### 16.6 State

Pattern options and the clips' chance, rate and repeat are stored in the patch and in sidecar version 3. Version 1 and 2 sidecars still load.

## 17. Simpler slots, patterns and play view (2.19 onward)

Status: signed off 2026-12-04 (PR #11). Where this section and §15–§16 disagree, this section wins.

![Edit mode: SLOT buttons, a queued slot and pattern lit, the selected clip's loop region](docs/images/s17-dark-edit.png)
![PLAY mode: the 64-cell grid and the global START](docs/images/s17-dark-play.png)
![PLAY mode, light panel](docs/images/s17-light-play.png)

### 17.1 One current slot

Eight slots, each with one loop and eight patterns. The header gets **SLOT 1–8** buttons directly above the **PAT 1–8** buttons, replacing the "SLOT n" text. Both rows work the same way: a click shows that slot or pattern on the display and queues it to play. The display always shows the current slot, the one playing or queued, so there is no separate "edited slot" any more. Lit = playing; outlined = has content. The slot pads of §15.2 go away (the PLAY grid replaces them).

### 17.2 Patterns follow the loop

Patterns already travel in the loop's sidecar (version 3). Right-click → **Browsing → Patterns in sidecar files** (default on) can turn that off. Off: patterns are kept in the patch only, and a loop loaded elsewhere brings its slices but not its patterns.

Re-slicing a loop (Slice on load, Re-slice now, or a crop that re-slices plain audio) replaces every non-empty pattern with an empty one. Hand edits to slices (split, merge, moving an edge) keep the patterns, mapped onto the new slices as now. An empty pattern is slice 1 on step 1, as long as the loop: its length in 1/16 steps, 1–64. New and reset patterns use that length too.

### 17.3 Queued items flash

A queued SLOT, PAT or grid cell flashes at about 2 Hz in the playing style until its start point comes, then stays lit. The one it replaces stays lit until then.

### 17.4 The selected clip's loop region

Clicking a clip in the PATTERN lane selects it (white outline). The LOOP lane then outlines and tints, in the second accent, the stretch of loop that clip plays: from its slice for the clip's span of steps, wrapping round the loop's end, labelled with its steps (STEP 9–11).

### 17.5 PLAY grid

PLAY mode swaps the LOOP lane, strip and PATTERN lane for an 8 × 8 grid: rows are slots (number and file name at the left), columns are patterns 1–8. Each cell shows a mini preview of what that pattern plays; an empty pattern shows a dot, and an empty slot's row is blank. The playing cell is outlined in the accent with its playhead; a queued cell flashes. Clicking a cell queues that slot and pattern. Clicking an empty slot's name loads a file into it.

In PLAY mode the tab row's slice tabs give way to the global **START** quantize: NOW, 1/16, 1/4, BAR, 2 BARS, 4 BARS, END (pattern end, the default).

### 17.6 Pattern options, simplified

Patterns loop forever. A new pattern or slot starts when the current pattern ends or at the next start point, and nothing else moves on by itself. Removed:

- **END**, **END CHANCE** and **ALT** (end actions);
- **LOOP FROM**, **LOOP TO** and **LOOPS** (step loop ranges).

**START AT** gains a first choice, **global** (the default), which follows the START setting above; the other choices still override it per pattern. The OPTS settings that remain are GRID, STEPS, START AT, START FROM, STEP CHANCE and the PITCH, LENGTH, OFFSET, MULT and RATE offsets. The operations and the step strip stay. Saved end actions and step loops in patches and sidecars are ignored.

## 18. Spindles: a simple single-loop player (2.20 onward)

Status: signed off 2026-12-11 (PR #13). Spindles is a **second module** in the plugin (slug `Spindles`), designed from scratch. Spools and §1–§17 are unchanged, and existing patches keep loading. Spindles borrows Spools' look and reuses its decoders, REX/RIFF code, sinc slice player, SVF filter and onset envelope from `core/`. Everything else is new.

![Main screen, dark panel](docs/images/s18-dark.png)
![Main screen, light panel](docs/images/s18-light.png)
![File browser (LOAD on)](docs/images/s18-dark-browse.png)

Scope: one loop, no patterns, no sequencing, no pages. Every setting is on the screen at once, in text that is legible at 100% zoom (§8 rules apply).

### 18.1 Loop length and tempo

A loop is one or more whole bars (4/4, or the file's meter). The loop is the audio between **START OFS** and **END OFS** (both in samples, END OFS ≤ 0 counts back from the file's end).

- **BARS** is chosen automatically: the bar count *n* whose tempo `bpm = 60 · beatsPerBar · n / seconds` falls in **[BPM MIN, BPM MAX]** (with 0.1% slack for sample rounding), preferring powers of two. The default range is 85–170. A 2:1 range always contains a power of two; when both ends fit (a 2-bar loop at exactly 170 is also 1 bar at 85), the faster tempo wins. If no power of two fits, the largest whole *n* that fits is used. If none fits, the nearest *n* is used and the BPM readout turns to the warning colour, meaning the range needs adjusting.
- Turning BARS by hand overrides the choice until the loop or its offsets change.
- **BPM** is read-only. It is always derived from length and bars, never estimated.
- REX and Acidized files that carry a tempo set BARS from it: `n = round(seconds · bpm / 60 / beatsPerBar)`.

### 18.2 Slicing

**SLICES** (read-only) = BARS × beats per bar × divisions per beat, where **GRID** is 1/8, 1/16 (default) or 1/32. Slice boundaries are computed from the loop length, never stepped from a tempo:

```
b[i] = round(i · L / N)   for i = 0 … N,   L = loop frames, N = SLICES
```

so there are always exactly N slices, b[0] = 0 and b[N] = L, and the grid cannot drift. (Spools' slicer stepped the grid from an estimated BPM and dropped boundaries near the end, so it often produced one slice too few and drifted by up to a sixteenth across the loop. Spindles does not reuse that code.)

**SNAP** (OFF, ±1/128, ±1/64 default, ±1/32, as note values) then moves each inner boundary to the onset nearest to it within that window. Onsets come from Spools' picker (spectral flux, refined to the start of the attack and back to a zero crossing). **STRENGTH** (0–100%) sets how weak an onset may be and still pull a boundary: 0% leaves the pure grid, 100% lets every bump count. Windows are capped at 45% of a grid step, so boundaries stay in order. b[0] and b[N] never move.

Files with embedded slices (REX, Acidized WAV markers) keep those slices. SLICES then shows their count, and GRID, SNAP and STRENGTH show `FILE` until one of them is changed, which re-slices on the grid.

### 18.3 Slots

Each slice has a **slot**: its position in playback order. Slots are a permutation of 1…N, initially equal to the slice number. Playback walks slots, not slices. Raising a slice's SLOT swaps it with the slice in the next slot; lowering swaps it with the previous one. On the waveform, a slice whose slot differs from its position shows its slot number in the second accent.

### 18.4 Window, start slot and loop modes

- **FIRST** and **LAST** (slots) bound the playback window. Slots outside it are hatched.
- The **start slot** = FIRST + **SLICE OFS** + START CV (1/12 V per slot, scaled by the START attenuverter), wrapped into the window. A red flag marks it.
- **LOOP MODE**: FWD, REV, PING (ping-pong) or ONE (one-shot: the window plays once, then stops).

### 18.5 Transport and clock

- The **internal clock** runs at the loop's BPM. When **CLOCK** is patched, its pulses set the tempo instead (right-click → *Clock input*: 1 pulse per 16th by default, or 1, 2, 4 or 24 PPQN). Slices start on the clock grid. Pitch is independent of tempo.
- **MULT** scales the tempo. The knob is the base value and the MULT CV adds to it. With the slide switch on **STEP**, the result snaps to /4, /3, /2, ×1, ×2, ×3, ×4 (1 V per step). On **CONT** it is continuous, ×1/4 to ×4 (1 V = ×2).
- **PLAY** (panel button, also on screen) starts and stops the transport. **RUN** in, when patched, follows the gate level instead. **RESET** in returns the transport to beat 0 and the playhead to the start slot. The transport's own clock output pulses at the chosen PPQN, including on the first beat when it starts.
- **START QUANT** (on screen: NOW, 1/16, 1/4, BAR; default NOW) sets when a press of PLAY, a gate, or a browser preview starts playing.

### 18.6 Gate and V/oct

- **GATE unpatched**: PLAY plays the window from the start slot, following LOOP MODE.
- **GATE patched**: the transport keeps time and drives the clock outputs, but nothing sounds until a gate arrives. A rising edge starts playback (after START QUANT) at the start slot + the semitones of **V/OCT** above C4 (0 V), wrapped into the window.
  - A **gate** (high for 10 ms or more) keeps playing, following LOOP MODE, until it falls.
  - A **trigger** (high for less than 10 ms) plays **LENGTH** slots and stops. LENGTH is a knob (1–64 slots). The LENGTH CV, when patched, adds to the knob (1/12 V per slot).
- A new gate or trigger restarts from its own start slot.
- START QUANT applies while the transport runs. With the transport stopped, a gate starts at once and keeps time at the current tempo by itself.
- With GATE unpatched and LOOP MODE on ONE, the transport stops when the window has played.

### 18.7 Voice

Mono, stereo out, with **two voices** so a slice ringing past its slot can overlap the next one. A third overlapping slice takes the older voice with a 2 ms fade.

Per slice (edited below the waveform and by the four big knobs):

| Setting | Range | Meaning |
|---|---|---|
| START OFS, END OFS | samples | trims the slice's audio |
| DURATION | 0–100%, then 2×, 3×, 4× | how long the slice plays, as a share of its own length. Above 1× it rings on into the following audio, on the second voice |
| ATTACK | 0–500 ms | fade-in |
| DECAY | 1 ms–2 s, or ∞ | fade-out ending at the end of DURATION |
| VOLUME | −∞ to +6 dB | |
| PITCH | ±24 semitones | plus P.MOD (1 V/oct, scaled by its attenuverter) |
| FILTER | −1 … 0 … +1 | 0 = off; negative = low-pass sweeping down from 20 kHz to 20 Hz; positive = high-pass sweeping up from 20 Hz to 20 kHz (12 dB SVF, exponential). Within ±2% of centre the filter is bypassed |
| RES | 0–100% | filter resonance |

### 18.8 Panel (48 HP)

- **Big knobs**: VOLUME, PITCH, FILTER, RES. They edit the **current slice**. When the current slice changes, the knobs jump to its values.
- **PLAY** button with light. **RUN** input under it.
- **Inputs**: V/OCT, GATE, CLOCK, RESET, RUN, and four CV columns with small knobs: **P.MOD** (attenuverter), **START** (attenuverter), **MULT** (base value, with the STEP/CONT switch), **LENGTH** (base value).
- **Output box**: CLOCK, RESET, RUN, with a **SOURCE** switch. **LOOP** drives them from the loop's own transport: clock at the chosen PPQN, a reset pulse each time playback wraps to the start slot, run high while playing. **THRU** passes the inputs through, falling back to LOOP for any input that isn't patched. Also **L**, **R**, **SLICE** (the playing slot's slice number, 1/12 V per slice, 0 V = slice 1) and **TRIG** (1 ms on each slice start).

### 18.9 Screen: main view

- **Header**: ◂ ▸ step through the folder's loops; file name; LOAD (toggles the browser, §18.10); file info; CLOCK (INT or EXT, with the effective multiplier); POS (bar.beat.16th); PLAY.
- **Loop settings**, two rows: START OFS, END OFS, BARS, BPM, BPM MIN, BPM MAX, LOOP MODE, START QUANT / GRID, SNAP, STRENGTH, SLICES, FIRST, LAST, SLICE OFS (with the START CV's share in the second accent), LENGTH (read-only: knob + CV).
- **Waveform**: the whole loop, spectrally coloured, with slice numbers (slot numbers), dots on slices with edited settings, hatched slots outside the window, the start flag, the playhead, and the current slice outlined with its trim handles and ring-out tail. A bar.beat ruler sits underneath, with grid ticks so snapped boundaries read against the grid.
- **Current slice**, two rows: SLICE, SLOT, START OFS, END OFS, DURATION, ATTACK, DECAY, FOLLOW / VOLUME, PITCH, FILTER, RES, plus small amp-envelope and filter-response previews.
- **Spinboxes**: drag vertically or use the scroll wheel (Shift = fine), click ◂ ▸ to step, double-click to type a value, right-click for *Reset*. Read-only values have a dashed outline and no arrows. Values that differ from their default are drawn in the second accent.
- **Selecting**: click a slice to make it current. Drag its trim handles to set START/END OFS. **FOLLOW** on: the current slice follows the playhead, the knobs jump to each playing slice's values, and turning a knob edits the slice that is playing.
- Every edit is undoable (Rack history).

### 18.10 Screen: file browser

**LOAD** is a toggle. While it is on, the browser replaces everything below the header; turning it off returns to the main view.

- **Tree** (left third): folders, expandable, rooted at the home folder, the Rack user folder, drive roots on Windows, and recently used folders. The current loop's folder is open and selected.
- **File list** (right): the loadable files (WAV, AIFF, FLAC, MP3, Ogg, REX2) of the selected folder. **DEPTH** (0–4, default 0) also lists files in subfolders up to that depth, flattened, with their relative folder shown. Each row shows a waveform preview, the name, the folder, bars and BPM, and a badge for where its slices come from: `REX`, `ACID` (embedded markers), `JSON` (a sidecar, §18.11) or none (grid-sliced on load).
- **Click** a file to preview it: it is loaded and sliced on the worker, then plays in place of the current loop at the current tempo, START QUANT and settings, with its playhead on the row. Click it again, press PLAY or close the browser to stop; a preview that started the transport stops it again. Its sidecar is used if it has one. **Double-click** loads it, replacing the current loop.
- **Waveform cache**: previews are computed on a background thread, visible rows first, and kept in `<Rack user folder>/Spindles/cache/`, keyed by path, size and modification time. The cache is shared by every Spindles instance and kept under 64 MB (least recently used first out).
- Folder listing runs on a background thread. Lists stop at 2000 files with a "more…" row.
- Header controls in browse mode: **SAVE POINTS** toggle (§18.11) and **SAVE AS**, which exports the current loop as an Acidized WAV with its slices as cue markers. REX files cannot be written.

### 18.11 Sidecar files

When SAVE POINTS is on (off by default, a module setting saved in the patch), `<audio file>.spindles.json` is written next to the audio whenever the loop's settings or slices change. Writes are debounced by 1 s, happen on the worker, and use write-then-rename. It holds a format version, the source's size and modification time (a stale sidecar is ignored), START/END OFS, BARS, GRID, SNAP, STRENGTH, FIRST, LAST, the slice boundaries, slots and per-slice settings. A valid sidecar is always read on load, whatever the toggle, and wins over embedded slices and grid slicing. A read-only folder skips the write and shows `RO` in the header.

### 18.12 Patch state and menu

The patch stores the source path, every on-screen setting, the slices with their slots and per-slice settings, FOLLOW, SAVE POINTS, the browser's folder and DEPTH, and the clock PPQN. As in Spools (§9), the cropped audio is embedded in patch storage (5 minutes at most) unless *Reference file only* is set.

Right-click menu: *Load file…*, *Export Acidized WAV…*, *Re-slice now*, Clock input PPQN, *Save loop points* and *Reference file only*. (The display uses Spools' default accent; there is no hue setting.)

### 18.13 Code

New code lives in `core/spindles/` (Rack-independent, tested with doctest like the rest of `core/`) and `src/spindles/`:

- `fit`: BARS/BPM from length and range.
- `gridslice`: §18.2 boundaries and snapping. Its tests check, over many lengths, tempos and grids, that there are exactly N slices, the last ends at L, and every boundary is within the snap window of `i · L / N`.
- `loopstate`: settings, slots, per-slice values, sidecar JSON.
- `clock`, `player`: transport, MULT, START QUANT, window walking, gate/trigger/LENGTH, two voices with duration, envelope and bimodal filter.
- `browser`: directory tree and flat listing with depth, the preview cache.
