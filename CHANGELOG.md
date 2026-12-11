# Changelog

Versions follow `TODO.md`: each `2.N.p` heading is one task, and the last one in a milestone is the released version.

## 2.24.1

- **Spindles manual** ([docs/spindles.md](docs/spindles.md)) and a Spindles section in the README. The panel images are 100%-scale previews of the mockup, not Rack screenshots; at 1× the smallest screen text is 11 px and readouts are 13 px.

## 2.23.4

- **Spindles preview** (DESIGN §18.10): click a loop in the browser to hear it in place of the current one. It is sliced on the worker (with its sidecar, if any), then plays at the loaded loop's tempo with the current START QUANT and settings, starting the transport if it was stopped. The row shows a PREVIEW tag and a playhead on its thumbnail. Click it again, press PLAY or close the browser to stop; the loaded loop then picks up again at the next START QUANT point. Double-click loads the file.
- Switching to another file while playing now restarts the slot walk at the next START QUANT point, as a preview does.

## 2.23.3

- **Spindles browser view** (DESIGN §18.10): LOAD is now a toggle that swaps everything below the header for the browser. A toolbar shows the folder and its loop count, DEPTH (0–4), SAVE POINTS and SAVE AS (Acidized WAV export, also in the context menu). The folder tree sits on the left (click the arrow or double-click a name to open it, click a name to list it); the loops are on the right, 25 px rows with the waveform thumbnail, a LOADED tag, the relative folder, a REX, ACID or JSON badge, and bars and BPM. Both scroll with the wheel. Double-click a loop to load it.

## 2.23.2

- **Spindles preview cache** (DESIGN §18.10): each loop in the browser gets a 128-column spectrally coloured thumbnail with its length, stated tempo, meter and embedded slice count. Thumbnails are made on their own background thread, the rows on screen first, and kept in `Spindles/cache/` in the Rack user folder, shared by every Spindles and keyed by path, size and modification time, so an edited file gets a new one. The cache is trimmed to 64 MB, least recently used first.
- Slice-source detection opens files by UTF-8 path on Windows too.

## 2.23.1

- **Spindles browser model** (DESIGN §18.10): folder tree (Home, Rack user folder, filesystem roots and up to five recent folders) and a flat list of the selected folder's loops with DEPTH levels of subfolders folded in, capped at 2000 files. Folders are listed on a background thread. Each file knows whether it has embedded slice points (REX, or an ACID/cue WAV, found from chunk headers alone) and a sidecar. The browser's folder, DEPTH and recent folders are saved with the patch; loading a file selects its folder.

## 2.22.4

- **Spindles current slice** (DESIGN §18.9): two rows under the waveform with SLICE, SLOT (moving it swaps with the neighbouring slot), START OFS, END OFS, DURATION (0–100 %, then 2×, 3×, 4×), ATTACK, DECAY (INF = no fade), FOLLOW, VOLUME, PITCH, FILTER and RES, plus previews of the amp envelope and the filter response. The big knobs follow the current slice; with FOLLOW on the current slice follows the playhead.
- Screen edits are undoable, one step per mouse gesture.

## 2.22.3

- **Spindles waveform** (DESIGN §18.9): the whole loop, spectrally coloured, with each slice's slot number (in the second accent when it was moved), a dot on slices with edited settings, hatching on slots outside FIRST..LAST, the start slot's flag, the playhead, and the current slice outlined with its trim handles and its ring-out tail when DURATION is above 1×. Click a slice to make it current; drag a trim handle to set its START or END OFS (Shift is fine). A ruler underneath marks the grid and labels beats.

## 2.22.2

- **Spindles screen** (DESIGN §18.9): the header (◂ ▸ step through the folder's loops, file name, LOAD, file info, CLOCK, POS, PLAY) and the two rows of loop settings: START OFS, END OFS, BARS, BPM, BPM MIN, BPM MAX, LOOP MODE, START QUANT, GRID, SNAP, STRENGTH, SLICES, FIRST, LAST, SLICE OFS (with the START CV's share) and LENGTH (knob plus CV). Every value is a spinbox: drag up and down or scroll (Shift is fine), click its ◂ ▸, double-click to type, right-click to reset. Read-only values have a dashed outline; changed ones are drawn in the second accent, and an out-of-range BPM in red.

## 2.22.1

- **Spindles panel** (DESIGN §18.8), drawn in NanoVG to match the mockup in light and dark: big knobs for the slice's VOLUME, PITCH, FILTER and RES, the round PLAY button lit while running, small knobs over the P.MOD, START, MULT and LENGTH jacks with the STEP/CONT slide, and the black output box with its LOOP/THRU SOURCE slide.

## 2.21.4

- **Spindles plays**: right-click → *Load file…* loads a loop, which is sliced and played by PLAY or by gates and triggers, with every control and jack working (DESIGN §18.5–18.8). CLOCK, RESET and RUN outputs follow the loop or pass the inputs through (SOURCE). SLICE outputs the playing slice at 1/12 V per slice, TRIG pulses on each slice start. The four big knobs edit the current slice.
- Patch state: file path, settings, slices, slots and per-slice values; the audio is embedded in the patch (up to 5 minutes) unless *Reference file only* is on. Right-click also has *Export Acidized WAV…*, *Re-slice now*, *Clock input* (1, 2, 4 or 24 PPQN) and *Save loop points* (sidecar files).
- The panel is still the placeholder: the screen arrives in 2.22.

## 2.21.3

- Spindles core: the voice (DESIGN §18.7). Two voices, so a slice ringing past its slot overlaps the next, with a third start fading the oldest over 2 ms. Per slice: START/END OFS, DURATION (above 1× it plays on into the following audio, up to the loop end), ATTACK, DECAY (a fade ending at the end of DURATION), VOLUME, PITCH plus P.MOD, and the two-way FILTER (low-pass down from 20 kHz or high-pass up from 20 Hz, off near the centre) with RES.

## 2.21.2

- Spindles core: the window walker and playback logic (DESIGN §18.4, 18.6). Slots play in slot order through FIRST..LAST in FWD, REV, PING or ONE, timed by each slice's length in beats, with a loop-point mark each time playback returns to the start slot. With GATE unpatched, PLAY plays from the start slot; with it patched, a gate plays from the start slot plus V/OCT until it falls, and a trigger (under 10 ms) plays LENGTH slots. START QUANT delays starts to the next 16th, beat or bar.

## 2.21.1

- Spindles core: the transport (DESIGN §18.5). Beat position from the loop's tempo or the CLOCK input (1, 2, 4 or 24 PPQN), scaled by MULT in steps (/4 … ×4) or continuously; PLAY toggles it, RUN follows a gate, RESET returns to beat 0. START QUANT start points at NOW, 1/16, 1/4 or a bar.

## 2.20.5

- Spindles core: sidecar files `<audio>.spindles.json` with the loop settings, slices, slots and per-slice values, ignored when the audio has changed since (DESIGN §18.11); a one-second write debounce; export of the loop as an Acidized WAV with a cue at every slice.

## 2.20.4

- Spindles core: the loop model (DESIGN §18.3–18.4, 18.7). START/END OFS crop the source; slices embedded in REX and Acidized files are kept until the grid settings change; each slice has a slot (playback order) that swaps with its neighbour, and its own START/END OFS, DURATION, ATTACK, DECAY, VOLUME, PITCH, FILTER and RES. FIRST/LAST set the window and the start slot wraps inside it. All of it reads and writes JSON for the patch and sidecar.

## 2.20.3

- Spindles core: grid slicing (DESIGN §18.2). Boundaries are placed at exact fractions of the loop length, so a loop always gets bars × beats × divisions slices and the last one ends at the loop end. Each inner boundary then snaps to the nearest onset within ±SNAP, with STRENGTH setting how weak an onset may be. This replaces, for Spindles, the Spools slicer's tempo-stepped grid that could lose the last 16th and drift.

## 2.20.2

- Spindles core: a loop's bar count and tempo come from its length and the BPM range (DESIGN §18.1): powers of two first, the faster tempo when both range ends fit, the nearest count with a warning when nothing fits. Files that state a tempo set the bar count from it.

## 2.20.1

- **Spindles**, a second module (DESIGN §18): registered in the plugin with its controls and jacks on a placeholder 48 HP panel. It makes no sound yet. Spools is unchanged.

## 2.19.7

- Manual, README and previews brought up to date for DESIGN §17: SLOT buttons, the PLAY grid with START, the selected clip's loop region and the shorter OPTS tab.

## 2.19.6

- **PLAY grid** (DESIGN §17.5): PLAY mode shows all 64 slot × pattern cells with previews of what each plays, the playing cell with its playhead and queued cells flashing. Clicking a cell queues it; clicking an empty slot's name loads a file. The slot pads are gone.
- **START** in PLAY mode's tab row sets the global start quantize: NOW, 1/16, 1/4, BAR, 2 BARS, 4 BARS or END.

## 2.19.5

- **Selected clip** (DESIGN §17.4): clicking a clip outlines it in white, and the LOOP lane outlines and tints the region of the loop it plays, labelled STEP a-b.

## 2.19.4

- **Queued SLOT and PAT buttons flash** (DESIGN §17.3) at 2 Hz until their start point, then stay lit; the one still playing keeps its second-accent outline until then.

## 2.19.3

- **Patterns follow the loop** (DESIGN §17.2): re-slicing a loop (auto, grid or Re-slice now) replaces its patterns with empty ones, and an empty pattern is as long as the loop in 1/16 steps. Right-click → **Browsing → Patterns in sidecar files** turns pattern saving and loading in sidecars off.

## 2.19.2

- **SLOT 1–8 buttons** (DESIGN §17.1) in the display's header, above PAT 1–8: a click shows the slot and queues it. The display now always shows the slot playing or queued, following SLT/PAT too; there is no separate edited slot.

## 2.19.1

- **Simpler pattern options** (DESIGN §17.6): patterns loop forever. End actions (END, END CHANCE, ALT) and step loops (LOOP FROM, LOOP TO, LOOPS) are gone, and saved ones are ignored.
- **START AT** has a new default, *global*, which follows the new right-click → **Transport → Start new patterns** (at the pattern end by default). Saved START AT choices keep their meaning.

## 2.18.1

- Manual, README and DESIGN brought up to date for the slice-pattern sequencer, with new 48 HP previews (EDIT, PLAY and OPTS, dark and light).
- Legibility pass (DESIGN §8): all display text is 11 px or larger; the second accent is lifted to at least 7:1 contrast on the screen for every hue, and the faint text (empty pads, unchanged strip values) is drawn in the dim colour (8:1) instead.

## 2.17.6

- **OPTS tab** (DESIGN §16.5): the shown pattern's options in four columns (drag, scroll, click for a list, double-click to reset), the operations COPY TO, CLEAR, REVERSE, ROTATE ◀ ▶ and SHUFFLE, and a step strip for each clip's CHANCE, ratchet RATE and REPEAT. Each change is one undo step.

## 2.17.5

- **The panel is 48 HP** (DESIGN §16.1): RATCHET over RAT CV and REPEAT over REP CV join the knob columns after OFFSET; the display widens with the panel, and INDEX/GATE and the outputs move right. Patches keep their cables; the module needs 8 HP more room in the rack.

## 2.17.4

- **Ratchets** (DESIGN §16.4): a clip with a repeat count above 1 hits that many times at its rate (×1–×8 per step), each hit restarting its slice and firing TRIG, the last playing on to the next clip. Hits run on past the step until the next clip fires.
- **RATCHET** and **REPEAT** with **RAT CV** and **REP CV** shift every clip's rate and count; they get their panel places in 2.17.5.

## 2.17.3

- **Patterns play their options** (DESIGN §16.3): each pattern's own grid; **Start at** (now, 1/32 … 4 bars, or the pattern end) decides when a pattern or slot switched to it begins, replacing **Transport → Grid** and **Start a new slot**; **Continue** carries the beat position over from the outgoing pattern and starts mid-clip at the slice under it; the step loop range plays its count before going on; end actions (repeat, next, previous, first, random, pattern 1–8, stop) fire with their chance, else the alternate action; clip chance times step chance gates each clip; and the PITCH, LENGTH, OFFSET, MULT and RATE offsets apply.
- **OFFSET** replaces LOOP on the same knob and jack (cables carry over): it shifts the pattern's read position by up to one cycle either way. Tails loop between each slice's own loop points.

## 2.17.2

- Patterns carry their options (DESIGN §16.3): grid, start point and mode, loop range and count, end and alternate actions with their chance, step chance, and offsets to PITCH, LENGTH, OFFSET, MULT and RATE. Clips carry a chance, a ratchet rate and a repeat count (§16.4). Nothing plays them yet; that arrives in 2.17.3–2.17.4.
- Saved in the patch and in sidecar version 3; versions 1 and 2 still load.

## 2.17.1

- **RATE is now a tempo multiplier** (DESIGN §16.2), ×1/4 … ×4 with ×1 at the centre, applied on top of CLOCK or the internal tempo, never ignored.
- **Internal tempo** (right-click): the tempo while CLOCK is unpatched. The first loaded loop sets it; type, halve, double or tap it.
- Patches from 2.14–2.16 move their RATE BPM into the internal tempo and set RATE to ×1.

## 2.16.6

- **PLAY mode** (DESIGN §15.2): the EDIT/PLAY switch in the tab row swaps the PATTERN lane for eight slot pads with mini waveforms. Playing, queued (NEXT), edited and empty slots each look different; a click queues the slot and opens it for editing.
- An empty slot can still be switched to PLAY and back, and its pads clicked.

## 2.16.5

- **PATTERN lane** (DESIGN §15.2): drag a slice from the LOOP lane onto a step to place a clip; drag a clip sideways to move it or out of the lane to delete it; drag it vertically to set its length; drag the ruler's end marker to set the pattern length. Clips preview the audio they play, with tails hatched past the next clip, and the playhead runs along the lane.
- **Pattern buttons** PAT 1–8 in the tab row choose (and queue) the pattern to play and edit.
- Every pattern edit is one undo step. The lane always fits the whole pattern, so it needs no scrolling.

## 2.16.4

- **The display's new layout** (DESIGN §15.2): file row, tab row, the **LOOP** lane and the **parameter strip**. The region bracket and trim handles of §14 are gone from the display (saved values still apply).
- **LOOP lane**: numbered slices over the coloured waveform; split by double-click, merge with Ctrl-double-click, drag edges, M (or right-click) to mute, and drag the selected slice's loop-point bracket.
- **Parameter strip** with six tabs, PITCH, LOOP, LEVEL, DECAY, CV A and CV B: drag a value to edit it (the whole selection moves together), double-click to reset.

## 2.16.3

- **File row** (DESIGN §15.5): a **LOAD** button beside the file name, and the folder (relative to the browse root) with the file's place in it. Clicking an empty display opens the file chooser too.
- **Browsing → At the end of a folder**: *Wrap* (default), *Stop* or *Walk the tree*, which steps depth-first through the tree under the **browse root** (home by default; **Set browse root to this folder** in the same menu), skipping folders with no loops. The search runs on the worker thread, one folder at a time.

## 2.16.2

- **Spectral waveform** (DESIGN §15.6): each column of the waveform mixes red, green and blue by its energy below 250 Hz, between 250 Hz and 4 kHz, and above 4 kHz. The bands are computed once per crop on the worker, alongside the peaks.
- **Display → Waveform → Per-slice palette** colours whole slices from four hues around the accent instead.
- The playing slice glows; slices outside the region are dimmed.

## 2.16.1

- **Display colour**: the display's palette now comes from one accent hue. Right-click → **Display → Colour** picks one of the twelve colour-wheel hues; red is the default. The display stays dark on both panel themes, and every hue keeps its text above 7:1 contrast. The PAT → INDEX line on the panel follows the accent.

## 2.15.3

- **SLICE**, **CV A** and **CV B** now hold the last slice's values between slices and after a clip fades, instead of dropping to 0 V (DESIGN §15.1). An empty slot resets them.
- The output table in the manual gives each jack's scale and behaviour.

## 2.15.2

- **New 40 HP panel** (DESIGN §15.1): the display across the top; six columns of a knob over its jack (RATE/CLOCK, MULT/RESET, PATTERN/SLT/PAT, LENGTH/LEN CV, PITCH/V/OCT, LOOP/LOOP CV); INDEX over GATE; and the black output box with PAT, TRIG, CV A, CV B, L, R, SLICE and END.
- White knobs on dark ribbed skirts, silver jacks, and a dotted PAT → INDEX line that hides while INDEX is patched.
- Patches saved with the 32 HP panel take more room; move neighbouring modules if they overlap.

## 2.15.1

- Removed the §14 controls (DESIGN §15.9): the MODE, DIR and FILTER selectors, the START, LENGTH, DECAY, CUTOFF, RES and LEVEL knobs with their CV amounts and jacks, RUN, and the Loop count and Bars per cycle settings. Cables to removed jacks are dropped from old patches.
- **TAIL** and **SLICE** move to the menu: Playback → Tail and Slicing → Slice on load. Old patches keep their setting.
- **V/OCT** is now the pitch input, added to PITCH.
- **END** takes over the EOC jack's id, so old EOC cables carry on as end-of-pattern.

## 2.14.6

- Sidecar files are now version 2 and carry the loop's patterns, so a file's chops follow it into other patches. Version 1 sidecars still load.

## 2.14.5

- **Switching patterns and slots** (DESIGN §15.4). The **Pattern** knob queues a pattern for the playing slot; it starts at the pattern's end, or at once on RESET.
- **SLT/PAT** input: 1 V/oct from C4, the octave picks the slot and the semitone the pattern (C–G = 1–8), plus the Pattern knob. Empty slots are skipped to the next filled one above.
- A queued slot starts at the point chosen in **Transport → Start a new slot**: the pattern end (default), the next bar, the next beat, or immediately.
- **Clear slot** in the context menu empties the edited slot. An empty slot plays silence and keeps its clock, so END keeps time.
- A new file in a playing slot still waits for the pattern's end.

## 2.14.4

- **Clip lengths and tails** (DESIGN §15.3): a clip's length times **Step length** (0.25–4, plus LEN CV) decides how long it plays, as a multiple of the time to the next clip. Below 1.0 it fades out early. Above 1.0 its sounding slice keeps going under the next clip as a tail, looping between its loop points, and **Loop** (plus LOOP CV) slides the tail's loop window.
- Four voices: the next clip takes a free voice or the oldest tail.
- A slice that has only just ended can still become a tail; it comes back inside its loop instead of replaying its attack.

## 2.14.3

Playback is now the pattern engine (DESIGN §15.3). Note mode, Loop mode and polyphony are gone.

- **Clips** play the loop from their slice onward, each later slice at its own place in the loop and wrapping, until the next clip starts. The default pattern just plays the loop through.
- **GATE + INDEX**: a rising edge starts the slice INDEX picks (C4 = slice 1, one semitone per slice, wrapping). Unpatched, GATE takes the pattern's step triggers and INDEX takes the new **PAT** output; when INDEX is patched, the step trigger waits 1 ms so an outside chain can answer.
- **Rate** (40–300 BPM, starting at the loop's tempo) and **Multiplier** (×1/8 … ×8) set the pattern speed; CLOCK overrides Rate. **Grid** in Transport sets the steps per bar.
- New outputs **PAT**, **END**, **CV A** and **CV B**; EOC now fires at the end of the pattern. New inputs **INDEX** and the 2.14.4–2.14.5 jacks. None of them, nor Rate and Multiplier, have panel controls until 2.15.
- Muted slices play silently.
- Patches from 2.13 set Rate to their loop's tempo.

## 2.14.2

- Step clock for patterns (DESIGN §15.3): 16 steps per bar by default (8, 12, 16, 24 or 32), scaled by MULT from ×1/8 to ×8, following CLOCK or the RATE tempo. RESET goes back to step 1, and END fires each time the pattern wraps. Changing MULT or the grid never jumps the step. It drives playback from 2.14.3.

## 2.14.1

The start of the slice-pattern sequencer (DESIGN §15). Nothing changes on the panel yet.

- **Eight loop slots.** Each holds its own file, slices, per-slice settings, patterns and embedded audio (`loop.wav` for slot 1, `slot2.wav` … `slot8.wav`). The panel still shows and plays slot 1. Undo, sidecar writes and slice analysis follow the slot they belong to.
- **Patterns.** Each loop carries eight patterns of clips (step, slice, length) on a grid of 1–64 steps. A new pattern is slice 1 on step 1, so the loop plays straight through. Splitting, merging, cropping and re-slicing keep each clip on the slice that holds its old start; clips whose audio was cropped away are dropped.
- **Per-slice CV A, CV B and mute** values, saved with the other per-slice settings (patch, sidecar and `spls` chunk).
- Patches from 2.13 and earlier load into slot 1.

## 2.13.3

- Folder browser in the screen's header: ◂ ▸ load the previous or next loop in the folder, and the file name opens a list of the folder's loops (natural order, split into submenus when long). The header shows the file's place in the folder.
- While anything plays, a newly loaded file waits for the next phrase start (a gate in Note mode, the end of a pass in Loop mode). Slice edits still apply at once.

## 2.13.2

- Sidecar files: a loop's slices, per-slice settings, tempo, crop and region are written to `<file>.spools.json` a second after auto-slicing or any slice edit. Writes are atomic and skipped when nothing changed.
- Loading checks the sidecar first and ignores it when the audio's size or modification time has changed. A patch's own slice map still wins.
- The header shows SIDECAR when the slices came from one, and RO when the folder can't be written. *Write sidecar files* (Engine menu) turns writing off.

## 2.13.1

- Slices come from the file (REX, Acidized WAV), then the SLICE selector, then one slice for the whole loop.
- Turning SLICE re-slices the loaded loop as a single undo step; undo also turns the selector back. *Off* leaves one slice.
- The header badge shows where the slices came from: REX, ACID or AUTO.

## 2.12.3

- The screen is restyled as a hardware LCD: black in a bezel, Rack's ShareTechMono font, and glowing lines. The waveform is drawn as per-slice outlines in cyan, the playing slice in amber, playheads in white.
- The left gutter shows the five selectors' settings at the ends of their leader lines, and the bottom row shows the seven knob values above their knobs in matching colours. With slices selected, those are the selection's values and the header names the slice.
- The tab row is gone; CROP is a button in the header.

## 2.12.2

- New 32 HP panel, drawn in NanoVG: title and maker line, screws, a bezelled LCD, the five selectors down the left with leader lines into the screen, seven pastel knobs each with a CV amount and jack, V/OCT and GATE on the left, CLOCK/RESET/RUN along the bottom and the outputs in a dark box. Light and dark follow Rack's panel setting.
- The resizable panel is gone.

## 2.12.1

The start of the redesign (DESIGN §14): fewer controls, closer to Reason's Dr. Octo Rex.

- **Removed**: Pattern mode and the PATTERN page; the SLICE and SETTINGS pages; the SEND A/B and CV A/B outputs; the filter envelope, both ADSRs and the AENV/FENV outputs; the IN/OUT trim, XFADE, DUR, QUANT, BPM and FROM/TO knobs; the CONT and BAR inputs.
- **DECAY** replaces the envelopes: each slice fades to silence over 20 ms to 5 s, or plays out at *Full*. Each slice can add its own decay (slice edit). Note-offs fade over a fixed short overlap.
- **MODE**, **TAIL**, **DIR**, **SLICE** and **FILTER** are panel selectors instead of menu settings. SLICE *Off* leaves plain audio unsliced on load. FILTER offers off, low-pass (24 dB), band-pass and high-pass.
- **Loop** tail now uses the searched loop when a slice has no manual points; *Auto-loop* is gone as a separate mode.
- **RESET** input replaces CONT. The region is the loop's own and is dragged on the display.
- The panel layout is interim until 2.12.2.
- Patches from 2.11 and earlier load with their slices and per-slice settings. Removed controls keep their ids so cables and knob values land in the right places; their settings are ignored. A global tail saved as Auto-loop comes back as Stretch.

## 2.11.1

- Resizable panel: drag the grip on the right edge to widen Spools from 40 to 120 HP, in whole HP. The display grows with the width; the controls keep their places, and the per-slice outputs stay at the right edge. The width is saved in the patch.
- The panel is drawn in NanoVG, so the panel SVGs are gone.

## 2.10.2

- **CV A** and **CV B** outputs: each voice's playing slice sets a voltage (±10 V, 0 by default) on the SLICE page. It steps when a slice starts, holds after the slice ends, and is saved in the patch and the `spls` chunk.
- Documentation images show the 40 HP panel.

## 2.10.1

- **SEND A** and **SEND B** outputs: each voice's mono mix, after its filter and amp envelope, scaled by the playing slice's Send A or Send B level (0 by default), polyphonic. Levels are set on the SLICE page, glide when slices change, and are saved in the patch and the `spls` chunk.
- The panel is now 40 HP, with a column on the right for the per-slice outputs, and the display is 576 px wide.
- The SLICE page shows its fields in three rows.

## 2.9.3

- **PATTERN** page:
  - steps drawn as blocks sized by length and tinted by slice;
  - drag a step to change its slice, Alt-drag for velocity, drag its edge for length, scroll for ratchets;
  - drag tabs to set the play range;
  - double-click to duplicate or add a step, Ctrl-double-click to delete;
  - fields for every step setting;
  - a marker under each step that a voice is playing.
- Right-click → **Pattern**: Init from loop, Shuffle slices, Reverse steps, Add rest, Delete step, Play every step, Direction and Loop count.
- The pattern now belongs to the loop. Pattern edits go through the same publish and undo path as slice edits. The pattern is saved in the patch and, with per-slice settings, in the embedded WAV's `spls` chunk, which is read back on load. Before this, the manual said per-slice settings went into `spls`, but nothing wrote them.

## 2.9.2

- Ratchets: a pattern step can play its slice 1–8 times within its length. The ratchet curve spaces the hits evenly (0), as a roll that speeds up (> 0) or one that slows down (< 0). Each hit is gated for its own share of the step.
- Velocity: each step sets a level for its first hit, and a ramp moves later hits up or down from it. The level follows into the voice's gain without breaking the per-slice level glide.
- A random pass picks a step once per slot, so all its ratchet hits play the same step.

## 2.9.1

- **Pattern mode** (SETTINGS → Mode → Pattern), the third play mode, runs on the loop-mode transport. A pattern (`core/pattern.hpp`) has steps, each with:
  - a slice or a rest;
  - a length in 1/32-note ticks and a ± nudge;
  - a gate length, reverse and a pitch offset.

  Each pattern also has a loop range, a loop count and a direction.
- `PatternSequencer` sets its position from the transport's loop beat, like loop mode. V/OCT shifts every step's slice. Reverse and ping-pong passes play the steps, and their lengths, backwards. Random picks each slot's step. Rests release the voice.
- A step's gate length, pitch and reverse are added to the slice's own settings, and the pitch keeps following knob changes.
- A pattern is made from the loop, one step per slice, whenever a new file loads. The editor and saving come in 2.9.3.

## 2.8.2

- Manual:
  - an introduction;
  - an Inputs table with every CV scaling;
  - a Tail modes section covering all five modes;
  - an Engine section on interpolation quality and CPU use;
  - pictures of the panel and the SLICE page.
- README: a feature summary and images of the panel and the three display pages. The images are 100%-scale previews rendered from the layout code, not Rack screenshots yet. `make bench` is now in the build notes.

## 2.8.1

- `make bench`: 16 voices at 48 kHz in Ring, Auto-loop and Stretch modes, best and eco quality, with and without a filter, plus an idle case. It uses Rack's optimisation flags and reports % of one core and ns per voice-sample (results in docs/development.md).
- About twice as fast as 2.7.5:
  - one sinc kernel lookup per frame instead of one per channel, with the cutoff band cached per rate and fixed-size dot products;
  - envelope, glide and filter coefficients recomputed only when their inputs change;
  - a Hann table for grains;
  - voices that have been silent for 0.1 s skip everything but their envelopes.
- On the 2.1 GHz development VM, Ring uses 3.2 % of one core and Stretch about 4.5–5 %, which is just over the 3 % target. It hasn't been measured on a desktop CPU yet.

## 2.7.5

- **Stretch** tail: granular time-stretch and squeeze that fits each slice to its gate at the original pitch (DESIGN §6.5). The attack keeps its timing, and the rest plays as 50 %-overlapping Hann grains. For pitched slices, grains are about three periods long and start a whole number of periods from the grain they overlap, so they reinforce instead of beating. Unpitched slices use 40 ms grains with jitter. The first and last grains join the plain playback at full level.
- SETTINGS gains **Keep attack** (transient preserve) and **Stretch tail** (tail %), both saved with the patch. The SETTINGS rows are 17 px so all 17 options fit.
- The SLICE page shades the stretched region and shows the grain size.

## 2.7.4

- **Auto-loop** tail: each slice's analysis now searches its post-attack audio for a seamless loop (DESIGN §6.5). Candidate lengths are whole pitch periods (or 20 ms upward when the pitch is unclear). They are scored by the correlation, level match and zero-crossing-rate match of the windows before the loop end and start, with a slight preference for longer loops, and snapped to rising zero crossings.
- The SLICE page shows the found loop and its score. Dragging a loop flag in Auto-loop switches the slice to Loop with manual points.

## 2.7.3

- **Loop** tail: after its attack, a slice repeats a loop region until its gate ends. The region is set by hand or found automatically (transient end to slice end). Loops play forward with a raised-cosine crossfade into the audio before the loop start (SETTINGS → **Loop xfade**, 10 ms by default), or ping-pong. Reversed slices don't loop.
- New **SLICE** page: a close-up of one slice with its trims, transient end and draggable loop flags, plus its per-slice settings as fields (drag numbers, click choices). The ‹ › buttons in the tab row step through slices.
- Loop points and the ping-pong flag are saved with the patch.

## 2.7.2

- Cut and Ring follow DESIGN §6.5 and have tests for both cases. When the slot is longer than the audio, the slice plays once with no click. When it is shorter, the slice fades at the slot end over the overlap time.
- Every tail mode except Ring is gated at DURATION × slot, now clamped to 5–100 %. The tail modes come from one table shared by the TAIL switch, the SETTINGS page and the menu, ready for Loop, Auto-loop and Stretch.

## 2.7.1

- Per-slice features for the tail modes (`core/features.hpp`): the transient end (where the short-term level has fallen below half its peak and flattened) and a YIN fundamental-period estimate of the part after it, with a confidence value. In tests the period is within 0.5 % from 55 Hz to 1 kHz.
- Features are computed on the worker whenever the slice list changes and stored with the loop. Slice edits that move boundaries clear them.
- `Exchange::replace` publishes a derived result only if nothing newer was published in the meantime, so background analysis never overwrites an edit.

## 2.6.6

- Crop view: the **CROP** toggle in the LOOP page's toolbar (the tab row) shows the whole source file with the crop as a bright window. Drag either edge, or drag the window to slide it. The crop applies on release, and plain audio is re-sliced. The source waveform's mips are built once, the first time the view opens for a file.
- Pages can put controls in the tab row (`drawToolbar`/`onToolbarButton`).
- Slow edits (crop, re-slice, slice evenly, loop tempo) now run on the worker and land in Rack's undo history when they finish.

## 2.6.5

- Selection editing: while slices are selected, IN, OUT, PITCH, LEVEL, XFADE, CUTOFF and RES show the selection's mean and edit its slices. Turning a knob moves every selected slice by the same amount, in the slice's own units (seconds, semitones, dB, octaves). Shift-click sets the selection to its mean, as one undo step. An amber ring shows the selection's spread.
- The global knob values are set aside while editing. The audio thread and the saved patch both use them, and they come back when the selection is cleared.
- The LOOP header shows how many slices are selected.

## 2.6.4

- Mouse editing on the LOOP page: select, deselect and multi-select slices; drag boundaries with grid snap (Alt for free); double-click to add a slice and Ctrl-double-click to delete one; drag per-slice trim handles; drag region handles, which set FROM/TO; scroll-wheel zoom around the pointer; middle-drag to scroll, with a position bar.
- Slice-map edits (`core/edit.hpp`: move, add, remove, region, per-slice settings) return a new loop that shares the audio, waveform mips and analysis of the old one. The mips are now shared between loops, so undo history costs only the slice lists.
- Undo and redo through Rack's history for every edit, including region drags.
- View zoom and position are saved with the patch. The selection is not saved.
- Right-clicks on the display open the module menu again.

## 2.6.3

- LOOP page drawing: slice colours are evenly spaced OKLCH hues at equal lightness, with alternate slices on opposite halves of the circle so neighbours never look alike (`core/color.hpp`). Beat and bar grid at the loop's own tempo. The region gets an amber bracket and the slices outside it are dimmed. Each playhead and its slice marker take that slice's colour.
- Header: a 16 px BPM readout, the slice count and length, outlined LOOP MODE and REX badges, and the file name clipped to the space that is left.

## 2.6.2

- Display page framework: a tab row (13 px) picks a `Page`; pages share a `DisplayContext` (module, loop, drawing helpers, page area) and get clicks, drags and scrolls in page coordinates. The chosen page is saved with the patch.
- LOOP page: the existing waveform view, moved into its own file.
- SETTINGS page: all 14 global options in three columns; clicking a row opens its choices.
- One settings table (`src/Settings.cpp`) feeds both the page and the context menu, which now groups the options as Playback, Slicing, Transport and Engine.

## 2.6.1

- Final 36 HP layout: taller display (136 px, room for the page tabs), a shaded tone strip with filter and envelope controls, the main knob row with a CV amount and jack under each, and boxed input and output rows. Checked against a 100 %-scale render in light and dark: all labels are 12 px Nunito Bold, no overlaps.
- Grid snap, onset sensitivity and loop count go on the display's Settings page (2.6.2) instead of panel knobs. DESIGN §7 left the exact layout to this milestone; the panel has no room for them without shrinking the main knobs.

## 2.5.2

- Loop mode (right-click → **Mode**): the region plays continuously from the start slice, positioned straight from the transport's loop beat, so CONT, BAR and tempo changes never drift. Direction and loop count apply per pass, and the slot timing always follows the region's own slices.
- V/oct in loop mode offsets which slice sounds in each slot (wrapping in the region). Each poly V/OCT channel is a separate transport voice. GATE is ignored.
- `Voice::play` takes events from either sequencer. Switching modes silences all voices. The display header shows LOOP in loop mode.

## 2.5.1

- Loop transport (`core/transport.hpp`): RUN gate (unpatched = running, rising edge restarts), CONT (restarts on the next clock edge, or at once when free-running), BAR (realigns the bar phase only), and an automatic CONT every *bars per cycle* bars at exact bar multiples.
- RUN, CONT and BAR inputs. **Transport** menu with bar length (from the loop's meter by default) and bars per cycle (1–64 or ∞), saved in the patch. Loop mode uses them in 2.5.2.
- Panel (interim until 2.6.1): FROM/TO moved under DUR and BPM. Direction, tail and loop count moved to a **Playback** menu, as DESIGN §7 puts them on the display.

## 2.4.3

- Parameter resolution in one place: knob + CV·amount + per-slice offset, clamped per parameter (`core/params.hpp`).
- Pitch, level, cutoff and resonance glide (5 ms one-pole) toward targets re-resolved every 32 samples, on a 4-sample control tick. Level changes now reach a slice that is already playing, and each of the two overlapping players keeps the level of its own slice. A new slice starts at its own pitch without gliding in.
- Knob-only values (envelopes, filter type, tail, quality) are read every 32 samples instead of every sample.

## 2.4.2

- Amp and filter ADSR envelopes with exponential segments (0–10 s), a ±5 octave filter envelope amount, and AENV/FENV outputs (0–10 V, polyphonic).
- Each of a voice's two slice players has its own amp envelope, so a new slice can attack from silence while the previous one keeps its level as it fades out.
- *Envelope retrigger* menu: each slice (default) or each note. The setting is saved in the patch.
- A long amp release lets a slice ring past the end of its note. The player stops once the release reaches −60 dB.
- Bottom row re-spaced to fit the two new outputs (temporary until 2.6.1).

## 2.4.1

- Per-voice stereo filter: zero-delay-feedback state-variable filter with 12 dB low-pass, band-pass (unity at the peak), high-pass and notch, plus a 24 dB low-pass made of two stages tuned as a 4-pole Butterworth, with resonance on the second stage. Coefficients are updated every 4 samples.
- Cutoff in V/oct around C4 (16 Hz to 16.7 kHz on the knob, 10 Hz to 0.49 × sample rate with CV), resonance 0–100 %. Per-slice cutoff and resonance offsets are added.
- FILTER, CUTOFF and RES controls with CV in a strip under the display, which is now shorter. This layout is temporary until the final panel (2.6.1).

## 2.3.5

- **Crop** submenu: start and length text fields that accept `s`, `ms`, `b`, `bars` and `smp` suffixes, a default-unit choice, and *Whole file*. Plain audio is re-sliced and its tempo re-estimated after a crop.
- **Loop tempo** submenu: BPM text field, halve, double and tap tempo (averages up to 8 taps; the menu stays open while tapping).
- A detected tempo is now kept as an estimate, so the display shows `?` until the tempo comes from the file or from you.

## 2.3.4

- Auto-slicing modes: Onsets, Grid (1/4 to 1/32 and triplets) and Hybrid (grid plus strong off-grid hits), with grid-snap strength and sensitivity.
- The grid is aligned to the median offset of detected hits, so flux-envelope latency no longer shifts it by a few ms. Slices shorter than the minimum gap at the end are dropped.
- Plain audio files are sliced and tempo-estimated on load. The onset envelope is cached on the loop, so re-slicing only re-picks.
- Context menu **Auto-slice** submenu; each change re-slices on the worker. Settings are saved in the patch.

## 2.3.3

- Tempo estimation: autocorrelation of the onset envelope scored over four lag multiples (comb), with a log-normal prior centred on 120 BPM between 60 and 200 BPM, plus a confidence value.
- Loops within 1.5 % of a whole number of bars snap to the exact tempo with a zero grid phase. Otherwise the grid phase is found by correlating a beat comb with the envelope.

## 2.3.2

- Onset picking: local maxima of the envelope above a 0.2 s running median plus a sensitivity-controlled delta, with a minimum gap that merges flams. Each onset is refined in the waveform to where the hit starts rising, within about 2 ms in tests, then moved back to the preceding zero crossing.

## 2.3.1

- Onset envelope: Hann STFT (1024/256) of the mono mix, log-compressed magnitudes, half-wave rectified spectral flux, and a ~0.1 s moving-average high-pass.
- Built on a small in-house radix-2 FFT instead of pffft. Analysis runs offline on the worker, so this keeps `core/` dependency-free.

## 2.2.6

- 36 HP panel with light and dark themes. Labels are drawn with NanoVG at 12 px (≈3 mm caps) so they stay legible at 100% zoom.
- Display drawn on the light layer, so it stays lit with the room lights dimmed. It shows the file name, live BPM, slice count, length and an "unofficial REX" tag, a waveform coloured per slice, slice numbers, region shading, and one playhead per voice with its slice highlighted. It also shows the load status and errors.

## 2.2.5

- First playable module. It loads a file from the context menu on a background thread and plays 16 poly voices from V/OCT and GATE, locked to CLOCK (1–96 PPQN, menu) or the manual/loop BPM.
- Controls: start slice, length, start/end trims, pitch, volume, overlap, duration, launch quantize, manual BPM, region start/end, loop count, direction and tail (Ring/Cut). CV inputs with attenuverters for start, length, trims, pitch, volume, overlap and quantize.
- Outputs: L, R, SLICE (1/12 V per slice), TRIG and EOC, all polyphonic.
- The patch saves the slice map with per-slice params. The cropped audio is embedded in patch storage as an Acidized WAV (up to 5 minutes; menu toggle), and is used when the original file is missing.
- Menu: *Slice evenly* (until analysis lands), eco interpolation.
- A clearer error for REX1 `.rex`/`.rcy` files.

## 2.2.4

- `Voice`: a phrase sequencer driving two slice players. The outgoing slice fades out with a raised cosine over the overlap time while the incoming slice keeps its attack.
- Tail modes so far: Ring (the slice plays out) and Cut (gated at `duration` × its slot).
- Global and per-slice trims, gain, pan, pitch and reverse are summed (reverse is XORed). Mono uses equal-power pan and stereo uses balance. Pitch changes take effect mid-slice.
- Reports slice index, trigger and end-of-phrase for the SLICE/TRIG/EOC outputs. Swapping the loop hard-stops players that point at the old audio.

## 2.2.3

- Note-mode `NoteSequencer`: V/oct semitones offset the start slice and wrap both ways inside the region. Each trigger plays `length` slices, scheduled in beats, so clock tempo changes rescale their start times. Directions are forward, reverse, ping-pong (alternating passes) and random within the phrase.
- A gate held past the first slice repeats the phrase up to the loop count (0 = forever). Releasing it finishes the current slice. A shorter gate counts as a trigger and plays the whole phrase.
- Launch quantize to the next beat division, retrigger, end-of-phrase and release events.

## 2.2.2

- `SlicePlayer`: plays a span of a loop at any rate with Blackman-windowed sinc interpolation, 16 taps or 8 in eco mode. Cutoff tables band-limit reads faster than 1:1.
- Forward or reverse playback, start/end trims in seconds clamped to the audio, 1 ms declick ramps that end exactly at the span edge, and `stop()` with any fade time.

## 2.2.1

- `TimeBase`: a beat clock in quarter notes. Tempo comes from CLOCK pulses at 1–96 PPQN, with a median-of-three filter that rejects jitter and follows real tempo jumps at once. The phase locks to pulses and never runs past a late pulse. With no clock patched it falls back to the manual or loop BPM.

## 2.1.5

- `Loop` model: a non-destructive crop of the source file, a sorted slice map with beat positions and per-slice parameters, the loop region, and a min/max waveform pyramid for drawing.
- Crop by samples, seconds or beats at a BPM, clamped to the file.
- `loadLoop` builds a loop from REX2 (slices and native tempo), Acidized WAV (tempo, cue slices, smpl loop as the region) or plain audio. `recrop` keeps slices and their parameters, and `sliceEvenly` makes equal slices.
- `Exchange<T>`: lock-free handoff of immutable objects to the audio thread. Retired objects are freed on the producer side.
- `Worker`: a background job thread. Both are clean under ASan, UBSan and TSan.

## 2.1.4

- Unofficial REX2 (`.rx2`) import: IFF container and DWOP lossless decoder, mono and L/delta stereo, 16- and 24-bit at full precision. Reads slices (transient markers are dropped), tempo, meter, and bars/beats. The native tempo is derived from the loop length. Bounds-checked and safe on corrupt input.
- Bit-exact against fixtures made with schwung-rex's encoder.
- REX1 `.rex`/`.rcy` are not supported yet.

## 2.1.3

- Reads WAV loop metadata: `acid` (tempo, beats, meter, root note, one-shot), `cue ` points with `LIST/adtl/labl` labels, the `smpl` loop and root note, and the Spools `spls` chunk. Parsing is bounds-checked against truncated files.
- Acidized WAV writer (16-bit, 24-bit or 32-bit float) that emits the same chunks. Output is verified with ffmpeg and Python's `wave` module.

## 2.1.2

- Audio decoding into planar float: WAV (PCM, float, RF64), AIFF/AIFC, Wave64, FLAC, MP3 and Ogg Vorbis, via vendored dr_libs and stb_vorbis. Files with more than two channels keep the first two. Files over 30 minutes are refused.
- Format detection from file contents, falling back to the file extension.
- UTF-8 file paths on Windows.
- `tools/make_fixtures.py` generates the test fixtures.

## 2.1.1

- Rack-independent `core/` library with host unit tests (`make test`, doctest, ASan/UBSan).
- CI: `Test` job ahead of the platform builds, version-bump check on PRs, skipping builds for docs-only changes, release notes from this file, Rack SDK caching.
- License: GPL-3.0-or-later.
- `plugin.json`: license, brand, URLs and module tags.
