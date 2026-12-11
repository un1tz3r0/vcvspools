# Spools — TODO

Each top-level item is a minor version (`2.N.0`) and one PR to `main`. Each second-level item is a patch bump (`2.N.p`) and one commit. Per task: tests → code → run tests → fix → update `docs/` and `CHANGELOG.md` → check off here. See `DESIGN.md` for the details behind each item.

- [x] **2.1 Foundation and import**
  - [x] 2.1.1 Scaffolding: `core/` library, C++17, vendored doctest, `make test`, CI test job, `LICENSE` (GPL-3.0-or-later), `docs/`, `CHANGELOG.md`
  - [x] 2.1.2 Audio decoding: dr_wav (WAV/AIFF/W64), dr_flac, dr_mp3, stb_vorbis → `Audio`; fixture generator `tools/make_fixtures.py`
  - [x] 2.1.3 RIFF metadata: read/write `acid`, `cue `, `LIST/adtl/labl`, `smpl`, `spls`; Acidized WAV exporter; round-trip tests
  - [x] 2.1.4 REX2 import: C++ IFF + DWOP decoder from the schwung-rex spec; slices, PPQ→beats, tempo, signature; licence/attribution; "unofficial" docs
  - [x] 2.1.5 `Loop` model: crop (beats/seconds/samples), slice map, waveform mips, worker thread, atomic publish, deferred free

- [x] **2.2 Playback proof of concept**
  - [x] 2.2.1 Time base: CLOCK + PPQN, smoothing, manual/loop BPM fallback, beat-phase accumulator
  - [x] 2.2.2 `SlicePlayer`: windowed-sinc interpolation (16/8 tap), pitch, start/end trims, reverse, declick
  - [x] 2.2.3 Note-mode sequencer: V/oct offset with wrap, region, length, phrase timing in beats, gate repeat with loop count, direction (fwd/rev/ping-pong/random), launch quantize, retrigger
  - [x] 2.2.4 Voice: two players, equal-power overlap crossfade, duration, gain/pan, 16-voice poly; SLICE/TRIG/EOC outputs
  - [x] 2.2.5 Module glue: params, inputs, outputs, file-load menu, JSON persistence, patch-storage embedding (≤5 min) with *Reference file only* option
  - [x] 2.2.6 Minimal display (waveform, slices, playheads) on a placeholder 36 HP panel

- [x] **2.3 Analysis and slicing**
  - [x] 2.3.1 STFT + spectral-flux onset envelope (in-house FFT)
  - [x] 2.3.2 Onset picking: adaptive threshold, sensitivity, minimum gap, zero-crossing refinement
  - [x] 2.3.3 Tempo estimation (autocorrelation + prior + comb), bar-fit nudge, grid phase (halve/double/tap move to 2.3.5)
  - [x] 2.3.4 Slicing modes (onsets/grid/hybrid) with grid-snap strength; re-slice on the worker when settings change
  - [x] 2.3.5 Context-menu crop and BPM text fields (plus halve/double/tap)

- [x] **2.4 Tone shaping and parameter resolution**
  - [x] 2.4.1 TPT SVF (LP/BP/HP/notch 12 dB) + 24 dB LP, V/oct cutoff
  - [x] 2.4.2 Amp and filter ADSR, bipolar amount, per-slice/per-note retrigger, AMP/FILT ENV outputs
  - [x] 2.4.3 Global + CV×attenuverter + per-slice parameter resolution, smoothing of continuous params

- [x] **2.5 Loop mode and transport**
  - [x] 2.5.1 RUN, CONT, BAR inputs; bar length; bars per cycle with automatic CONT
  - [x] 2.5.2 Loop-mode transport voice with direction/count and V/oct slice offset

- [x] **2.6 Panel and display**
  - [x] 2.6.1 Final 36 HP panel SVG and control layout
  - [x] 2.6.2 Page framework: tab row, `Page`/`DisplayContext`, Loop and Settings pages
  - [x] 2.6.3 Loop page drawing: OKLCH slice hues, grid, region, playheads, readouts, REX badge, light layer
  - [x] 2.6.4 Mouse editing: select/deselect/multi-select, drag boundaries and trims, add/delete slices, region handles, zoom/scroll, undo history
  - [x] 2.6.5 Selection editing: knob retargeting to the selection mean, relative multi-edit, shift-click = set to mean, spread ring
  - [x] 2.6.6 Crop view with handles

- [x] **2.7 Tail modes**
  - [x] 2.7.1 Per-slice features: transient end, YIN fundamental period with confidence
  - [x] 2.7.2 Cut and Ring modes
  - [x] 2.7.3 Manual Loop mode (forward/ping-pong, crossfade) + Slice page with loop-point handles
  - [x] 2.7.4 Auto-loop point search (period multiples, coherence score, zero-crossing snap)
  - [x] 2.7.5 Granular stretch/squeeze with transient preserve and tail %

- [x] **2.8 Performance and polish**
  - [x] 2.8.1 `make bench`; eco interpolation; skip idle voices; reach the CPU target
  - [x] 2.8.2 User manual in `docs/`, panel screenshots, README update

- [x] **2.9 Slice remap sequencer (Pattern mode)**
  - [x] 2.9.1 Pattern model and step playback: order, length/nudge, duration, reverse, pitch
  - [x] 2.9.2 Ratchets with rate curve and velocity ramps; pattern loop/count/direction
  - [x] 2.9.3 Pattern page editor and menu actions; persistence in JSON and `spls`

- [x] **2.10 Per-slice sends and CV**
  - [x] 2.10.1 FX send A/B outputs with per-slice levels
  - [x] 2.10.2 Per-slice CV A/B outputs

- [x] **2.11 Resizable panel**
  - [x] 2.11.1 NanoVG-drawn panel, resize handle, display that grows with width

- [x] **2.12 Redesign: simpler panel and hardware-style LCD** (DESIGN §14)
  - [x] 2.12.1 Remove Pattern mode, sends/CV outputs, the envelopes (replaced by DECAY), trims, region/transport extras and the SLICE/PATTERN/SETTINGS pages; load old patches
  - [x] 2.12.2 32 HP NanoVG panel: selector column, seven CV knobs, I/O, leader lines, light/dark
  - [x] 2.12.3 LCD restyle: bezel, ShareTechMono, glow, selector gutter, value row, slice-edit readout

- [x] **2.13 Loading: auto-slice, sidecars, folder browser** (DESIGN §14.3–14.4)
  - [x] 2.13.1 Load order (sidecar, file metadata, SLICE selector, whole loop); re-slice when SLICE is turned
  - [x] 2.13.2 Sidecar files: read with staleness check; debounced atomic writes on auto-slice and edits; read-only handling
  - [x] 2.13.3 Folder browser: ◂ ▸ spin buttons and ▾ dropdown, swap at the next phrase start

- [x] **2.14 Slots, patterns and the step sequencer** (DESIGN §15.3–15.4, 15.8)
  - [x] 2.14.1 Slot model: eight slots, each with a loop, per-slice values (pitch, loop points, level, decay, CV A/B, mute) and eight patterns; patch JSON; 2.13 patches load into slot 1
  - [x] 2.14.2 Pattern model and step clock: grid divisions, pattern length, clips (step, slice, length), the default pattern; RATE/MULT/CLOCK time base, RESET, END
  - [x] 2.14.3 Clip playback: play from the slice onward until the next clip; GATE samples INDEX; internal normals (PAT → INDEX, step trigger → GATE); held gate
  - [x] 2.14.4 Tails: clip length × LENGTH, tail looping between loop points with crossfade, LOOP offset, four voices with oldest-tail stealing
  - [x] 2.14.5 Switching: pattern changes at pattern end, slot launch at the chosen point (pattern end, bar, beat, immediately), SLT/PAT CV (octave = slot, semitone = pattern), file swap in a playing slot; *Clear slot*
  - [x] 2.14.6 Sidecar format v2 with patterns; read v1

- [x] **2.15 Panel and I/O** (DESIGN §15.1, 15.9)
  - [x] 2.15.1 Remove the §14 selectors, filter, START/DECAY/CUTOFF/RES/LEVEL knobs, RUN and EOC; new param and port ids; old patches keep their cables where a jack survives
  - [x] 2.15.2 40 HP NanoVG panel: six knob-over-jack columns, INDEX/GATE, the black output box, the PAT → INDEX normal line, light/dark
  - [x] 2.15.3 Outputs: PAT, TRIG, SLICE, CV A, CV B, END, L, R

- [x] **2.16 Display** (DESIGN §15.2, 15.5, 15.6)
  - [x] 2.16.1 Display theme: accent hue tokens, twelve accents in the menu, dark display on both panels
  - [x] 2.16.2 Spectral colouring: 3-band energy per mip bin on the worker; per-slice palette option
  - [x] 2.16.3 File row: ◀ ▶ with end-of-folder modes (wrap, stop, walk the tree), browse root, file popup, LOAD
  - [x] 2.16.4 LOOP lane editing: split, merge, edge drag, mute, loop-point handles; parameter strip with its six tabs
  - [x] 2.16.5 PATTERN lane: drag a slice onto a step, move and delete clips, clip length drag, end marker, scrolling, pattern buttons, playheads
  - [x] 2.16.6 PLAY mode: EDIT/PLAY toggle, eight slot pads with previews, playing and queued states

- [x] **2.17 Pattern options, ratchets and tempo** (DESIGN §16)
  - [x] 2.17.1 Tempo: RATE as a ×1/4–×4 multiplier on CLOCK or the internal tempo; right-click → Internal tempo; old RATE values migrate
  - [x] 2.17.2 Pattern options and clip chance/rate/repeat in the model; patch JSON and sidecar v3
  - [x] 2.17.3 Engine: per-pattern grid, start quantize, Restart/Continue, OFFSET (from LOOP's ids), step loop and count, end actions with chance and alternate, step chance, per-pattern offsets
  - [x] 2.17.4 Ratchets: rate and repeat per clip, RATCHET/REPEAT knobs and CV
  - [x] 2.17.5 48 HP panel with the RATCHET and REPEAT columns
  - [x] 2.17.6 OPTS tab: settings, the step strip, and the pattern operations

- [x] **2.18 Docs and checks**
  - [x] 2.18.1 Manual, README and panel screenshots for §15–§16; legibility check at 100% zoom (DESIGN §8)

- [x] **2.19 Simpler slots, patterns and play view** (DESIGN §17)
  - [x] 2.19.1 Pattern options simplified: end actions and step loops removed; START AT "global" and the global START setting
  - [x] 2.19.2 One current slot: SLOT 1–8 buttons above PAT 1–8, click shows and queues; slot pads removed
  - [x] 2.19.3 Patterns follow the loop: sidecar pattern toggle; re-slicing resets non-empty patterns; empty pattern = loop length in steps
  - [x] 2.19.4 Queued SLOT, PAT and grid cells flash until they start
  - [x] 2.19.5 The selected clip outlines and tints its region of the loop
  - [x] 2.19.6 PLAY grid: 8 × 8 slot-pattern cells with previews, playhead and queueing; global START in the tab row
  - [x] 2.19.7 Manual, README and previews for §17

- [x] **2.20 Spindles: loop model and slicing** (DESIGN §18.1–18.3, 18.11, 18.13)
  - [x] 2.20.1 Second module `Spindles` in `plugin.json`; `core/spindles/` and `src/spindles/` in the build and test makefiles; empty 48 HP module that loads
  - [x] 2.20.2 `fit`: BARS and BPM from length, meter and BPM range (powers of two first, warning when nothing fits); file tempo → BARS
  - [x] 2.20.3 `gridslice`: boundaries at i·L/N, peak snap within ±SNAP above the STRENGTH threshold, zero-crossing refine; slice-count and no-drift tests
  - [x] 2.20.4 `loopstate`: loop settings, embedded slices kept, slots with swap, per-slice values, FIRST/LAST window and start slot; patch JSON
  - [x] 2.20.5 Sidecar `.spindles.json` read/write (debounced, write-then-rename, stale check, RO); Acidized WAV export of the current loop

- [ ] **2.21 Spindles: playback** (DESIGN §18.4–18.7)
  - [x] 2.21.1 Clock: internal tempo, CLOCK input with PPQN, MULT step/continuous with CV, PLAY/RUN/RESET, START QUANT
  - [ ] 2.21.2 Window walker: start slot (SLICE OFS + START CV), loop modes FWD/REV/PING/ONE, gate vs trigger, V/OCT offset, LENGTH knob + CV
  - [ ] 2.21.3 Voice: two voices with stealing, DURATION (incl. ring-out above 1×), ATTACK/DECAY, VOLUME, PITCH + P.MOD, bimodal FILTER and RES
  - [ ] 2.21.4 Module glue: params and ports, CLOCK/RESET/RUN outputs with SOURCE (LOOP/THRU), SLICE and TRIG outputs, L/R, embedded audio, menu

- [ ] **2.22 Spindles: panel and main screen** (DESIGN §18.8–18.9)
  - [ ] 2.22.1 48 HP NanoVG panel, light/dark: big knobs, PLAY, CV columns with the STEP/CONT switch, output box with SOURCE
  - [ ] 2.22.2 Spinbox widget (drag, wheel, arrows, type-in, reset, read-only, changed colour) and the two loop-settings rows with the header
  - [ ] 2.22.3 Waveform view: spectral colour, slot numbers, edited dots, window hatching, start flag, playhead, ruler, current slice with trim handles and tail
  - [ ] 2.22.4 Current-slice rows, envelope and filter previews, knob retargeting and FOLLOW; undo

- [ ] **2.23 Spindles: file browser** (DESIGN §18.10)
  - [ ] 2.23.1 Directory model on a background thread: roots, tree, flat list with DEPTH, slice-source badges, 2000-file cap
  - [ ] 2.23.2 Persistent waveform preview cache (shared, keyed by path/size/mtime, 64 MB LRU)
  - [ ] 2.23.3 Browser view: LOAD toggle, tree, file rows with previews, scrolling, SAVE POINTS and SAVE AS
  - [ ] 2.23.4 Click to preview at the current tempo and START QUANT; double-click to load; ◂ ▸ in the header

- [ ] **2.24 Spindles: docs and checks**
  - [ ] 2.24.1 Spindles manual, README and panel screenshots; legibility check at 100% zoom (DESIGN §8)
