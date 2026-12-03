# Spools manual

Spools is a loop player and slicer for VCV Rack 2, in the spirit of Reason's Dr. Octo Rex. Load a REX2, Acidized WAV or plain audio loop and it is sliced and ready to play, in time with your clock. It plays patterns of slices on a step grid.

## Quick start

1. Right-click the module and choose **Load sample…**. Pick a WAV/AIFF/FLAC/MP3/Ogg file or a REX2 loop.
2. REX and Acidized files keep their own slices and tempo. Plain audio is sliced with the **SLICE** selector: *Auto* cuts at the hits, *1/4* to *1/32* cut on a beat grid, and *Off* leaves the loop as one slice. Its tempo is estimated (shown with a `?`). The header's badge says where the slices came from: SIDECAR, REX, ACID or AUTO.
3. It plays at once: the loop runs through on its own pattern (see [Playing patterns](#playing-patterns)).
4. Patch a clock into **CLOCK** and set its resolution in the menu (**Transport → Clock**). Without one, Spools plays at the loop's own tempo.

## Browsing a folder

Once a loop is loaded, ◂ and ▸ in the screen's header load the previous or next loop in the same folder, wrapping at the ends. Click the file name (or its ▾) for a list of the folder's loops, with the current one ticked; long folders are split into submenus. Every supported format is listed, in natural order (`amen 9` before `amen 10`).

While a clip is playing, a newly loaded loop waits for the end of the pattern. The screen shows the new loop straight away.

## Panel

![Panel](images/v3-dark.png)

The panel is 32 HP and follows Rack's light or dark panel setting.

- **Screen**: a black LCD in a bezel.
  - The header shows the ◂ ▸ folder buttons, the file name with its ▾ folder list, the file's place in its folder (3/42), where the slices came from (SIDECAR, REX, ACID or AUTO), the slice count (or the selected slice), the current BPM in amber (a `?` means it was guessed) and the **CROP** button.
  - The left gutter shows each selector's setting at the end of its line.
  - The middle shows the loop with beat and bar lines. Each slice's waveform is outlined in cyan; the slice now playing turns amber, slices outside the region are dimmed, and playheads are white. Slice numbers run underneath.
  - The bottom row shows each knob's value above it, in the knob's colour. With slices selected, it shows the selection's values.
- **Selectors** (the left column; each value shows on the screen at the end of its line): MODE (Note or Loop), TAIL (Ring, Cut, Loop, Stretch), DIR (forward, reverse, ping-pong, random), SLICE (Off, Auto, 1/4 … 1/32) and FILTER (off, low-pass, band-pass, high-pass).
- **Knobs**, each with a CV amount (the small black knob) and a CV jack beneath it: START (start slice), LENGTH (slices per phrase), PITCH, DECAY, CUTOFF, RES and LEVEL.
- **Inputs**: V/OCT, GATE, CLOCK, RUN and RESET. **Outputs**: L, R, SLICE, TRIG and EOC.

Everything else is in the right-click menu.

## Editing slices on the display

- **Select**: click a slice to select it, and click it again to deselect it. Shift- or Ctrl-click adds a slice to the selection or removes it. Click the header or the slice numbers to clear the selection.
- **Move a boundary**: drag it. It snaps to the slicing grid; hold Alt for free movement.
- **Add or delete**: double-click to add a slice (snapped the same way). Ctrl-double-click a boundary to delete it.
- **Trim**: a selected slice shows two white triangles along its bottom edge. Drag them to set the slice's own start and end trim.
- **Region**: drag the amber tabs at the top corners of the bracket to choose which slices are reachable.
- **Zoom and scroll**: the scroll wheel zooms around the pointer, and dragging with the middle button scrolls. A bar along the bottom shows where you are.
- Every edit can be undone with Rack's Undo.

### Slice edit: the knobs on selected slices

While slices are selected, PITCH, DECAY, CUTOFF, RES and LEVEL edit those slices instead of the whole module. Each knob jumps to the selection's average, and an amber ring shows the range from the lowest to the highest selected slice. Turning a knob moves every selected slice by the same amount, so their differences are kept. Shift-click a knob to set all selected slices to their average first. When you clear the selection, the knobs go back to their global settings. CV always modulates the global settings, and the patch always saves the global values.

## Playing patterns

From 2.14 Spools is a slice-pattern sequencer (DESIGN §15). Playback always runs; RESET restarts the pattern at step 1.

- **Steps.** A pattern is 1–64 steps on a grid of 16 per bar (right-click → **Transport → Grid**: 8, 12, 16, 24 or 32). The tempo is the **Rate** (it starts at the loop's own tempo) or **CLOCK** when patched, times the **Multiplier** (×1/8 … ×8). Rate and Multiplier get panel knobs in 2.15; until then they are set from their parameter tooltips.
- **Clips.** Each step can hold a clip: a slice to start there. A clip plays the loop from its slice onward, each later slice starting at its own place in the loop, and carries on (wrapping round the loop) until the next clip starts. A new pattern is slice 1 on step 1, so the loop simply plays through. The pattern editor arrives in 2.16.
- **GATE and INDEX.** A rising edge on GATE starts the slice that INDEX picks: C4 (0 V) is slice 1, and each semitone is one slice, wrapping both ways. Unpatched, GATE takes the pattern's own step triggers and INDEX takes **PAT**, the pattern's slice index. Patch INDEX through other modules (a quantizer, sample and hold, a random source) to change which slice each step plays; the step's trigger then waits 1 ms so the chain can answer.
- **Length.** Each clip has a length (1.0 by default), multiplied by **Step length** (0.25–4; LEN CV adds 1.0 per volt). At 1.0 a clip plays until the next one starts; below 1.0 it fades out early. Above 1.0 it rings on under the next clip as a tail: the slice that was sounding loops between its loop points, with a short crossfade, for the extra part of the gap, while the next clip plays normally. **Loop** (and LOOP CV, 20 % per volt) slides every tail's loop window by up to its own length either way. Four voices play at once; a fifth clip takes over the oldest tail.
- **Patterns and slots.** Each of the eight slots has its own loop and eight patterns. The **Pattern** knob picks the playing slot's pattern; a new pattern starts when the current one ends, or at once on RESET. **SLT/PAT**, when patched, picks both at 1 V/oct from C4: the octave is the slot (C4 slot 1 … C11 slot 8) and the semitone within it the pattern (C = 1 … G = 8, higher notes stay on 8), with the knob added to the semitone. Empty slots are skipped to the next filled one above. A new slot starts at the point set in right-click → **Transport → Start a new slot**: at the pattern end (default), on the next bar, on the next beat, or immediately. An empty slot plays silence but keeps its clock, so END keeps time. Right-click → **Clear slot** empties the slot being edited. The slot pads and pattern buttons arrive with the display in 2.16.
- **Pitch is independent of tempo.** DECAY, level, cutoff and resonance work as before, and a slice's own settings add to them.
- **Muted slices** play silently: TRIG, SLICE and the CV outputs still follow them.

## Tail modes

The **TAIL** selector decides what a slice does when its time slot and its audio differ in length.

- **Ring**: the slice plays to its end, or until the next slice starts.
- **Cut**: the slice stops at the end of its slot, with a short fade.
- **Loop**: the slice plays its attack once, then repeats a loop until its slot ends, so short hits can sustain through long slots. The loop is searched for when the slice is analysed: for pitched sounds its length is a whole number of periods, otherwise lengths from 20 ms up are tried, and both ends sit on rising zero crossings. When nothing good is found, it runs from the transient end to the slice end. Loops play forward with a crossfade (**Loop xfade**, right-click → **Playback**, 10 ms by default). Reversed slices play once without looping.
- **Stretch**: the slice is time-stretched or squeezed to fill its slot exactly, at its original pitch. The attack plays as recorded; the rest plays as overlapping grains, kept in phase for pitched sounds. **Keep attack** and **Stretch tail** (right-click → **Playback**) shape it.

## Crop and tempo

Click **CROP** at the right of the header to see the whole file, with the cropped part bright between two amber handles. Drag a handle to move that edge, or drag inside the window to slide it. The new crop applies when you let go. Click **CROP** again to go back to the slices.

Right-click → **Crop** sets the crop by typing. Type a start and a length and press Enter. A bare number uses the chosen **Units**; a suffix overrides it: `1.5 s`, `250 ms`, `4 b` (beats), `2 bars`, `1000 smp`. Leave the length empty to play to the end, or pick **Whole file**. Cropping plain audio slices it again; REX and Acidized files keep the slices inside the crop.

Right-click → **Loop tempo** sets the loop's own tempo, which fixes where each slice sits in beats. Type a BPM, **Halve** or **Double** it, or click **Tap tempo** on each beat (the menu stays open). A detected tempo shows `?` on the display until you set one.

## Auto-slice

The **SLICE** selector picks how plain audio is cut when it loads: *Off* (one slice), *Auto* (at each detected hit) or a 1/4 … 1/32 grid. Turning it re-slices the loaded loop, REX and Acidized files included, as one undo step. Right-click → **Slicing** has **Sensitivity** (higher finds quieter hits), **Grid snap** (moves each hit toward its nearest grid line) and **Re-slice now**, which applies the current settings to the loaded loop, REX and Acidized files included. Re-slicing resets per-slice settings.

## Sidecar files

Spools keeps a loop's slices in a small file next to it, named after the audio with `.spools.json` added (`amen.wav.spools.json`). It holds the slice points, per-slice settings, tempo, crop and region, and from 2.14.6 the loop's eight patterns, so your chops follow the file into other patches. Sidecars from 2.13 still load. It is written a second after a loop is auto-sliced or its slices are edited (undo included), and the next time that loop loads, from any patch, its slices come from there first. If the audio file has changed since, the sidecar is ignored.

If the folder can't be written to, the header shows **RO** and nothing is saved there; the patch still keeps everything. Right-click → **Engine** → **Write sidecar files** turns writing off.

## Inputs

Each knob's CV jack is scaled by the small knob beside it. The 2.13 panel's V/OCT, RUN, START and LENGTH jacks do nothing from 2.14.3; INDEX, PAT, CV A, CV B and the new jacks appear on the panel in 2.15.

| Input | |
|---|---|
| GATE | starts the slice INDEX picks on the rising edge; unpatched: the pattern's steps |
| INDEX | slice, 1 V/oct from C4 = slice 1, wrapping; unpatched: PAT |
| CLOCK | tempo, at the clock resolution set in the menu |
| RESET | restarts the pattern at step 1 |
| PITCH | 1 V/oct |
| DECAY | 10 V spans the whole range |
| CUTOFF, RES | 1 V/oct; 10 V = full resonance |
| LEVEL | 10 V adds +2 to the level knob's 0..1 range |

## Outputs

| Output | |
|---|---|
| L, R | audio, ±5 V |
| PAT | the pattern's slice index at 1/12 V per slice, normalled into INDEX |
| SLICE | index of the playing slice at 1/12 V per slice |
| TRIG | 1 ms pulse at each slice start |
| END (EOC on the 2.13 panel) | 1 ms pulse each time the pattern wraps |
| CV A, CV B | the playing slice's own CV values, ±10 V |

## Engine

**Quality** (right-click → **Engine**): *Best* reads audio with 16-tap windowed-sinc interpolation, *Eco* with 8 taps. Both band-limit when a slice is pitched up. Sixteen voices use about 3–5 % of one core on a 2.1 GHz server CPU (see `docs/development.md`); a voice that has been silent for 0.1 s costs almost nothing.

## Saving

The patch stores the slice map and per-slice settings, and they take precedence over a sidecar file. Patches from before 2.12 load with their slices and per-slice settings; settings for controls that no longer exist are dropped. With **Embed audio in patch** on (the default), the cropped loop (up to 5 minutes) is saved inside the patch too, so it opens on another machine without the original file.

From 2.14 Spools has eight loop slots, each with its own file, slices, per-slice settings and eight patterns, and the patch stores all of them with each slot's audio embedded separately. Slots, patterns and their controls arrive over 2.14–2.16 (DESIGN §15); until then the panel shows and plays slot 1. Patches from 2.13 and earlier load into slot 1.

## Supported files

WAV (16/24/32-bit PCM, 32-bit float, RF64), AIFF/AIFC, Wave64, FLAC, MP3 and Ogg Vorbis. Stereo and mono files play as they are. Files with more channels use the first two. Files longer than 30 minutes are rejected.

### Loop metadata in WAV files

Spools reads Acidized WAV tempo and beat count (`acid`), slice markers (`cue ` points, named by `LIST/adtl/labl`), and the sampler loop and root note (`smpl`). Exports write the same chunks, so slices and tempo survive a round trip through other tools. Per-slice settings go in an extra `spls` chunk, which other software ignores.

### REX files (unofficial)

Spools reads REX2 (`.rx2`) files with its own decoder, built from public reverse-engineering work. It is not made or endorsed by Reason Studios, so please report problems here and not to them. REX1 `.rex`/`.rcy` files are not supported yet. To use one, re-save it as `.rx2`, or export it as WAV with slice markers.
