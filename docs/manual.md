# Spools manual

Spools is a loop player and slicer for VCV Rack 2, in the spirit of Reason's Dr. Octo Rex. Load a REX2, Acidized WAV or plain audio loop and it is sliced and ready to play, in time with your clock. It plays patterns of slices on a step grid.

## Quick start

1. Right-click the module and choose **Load sample…**. Pick a WAV/AIFF/FLAC/MP3/Ogg file or a REX2 loop.
2. REX and Acidized files keep their own slices and tempo. Plain audio is sliced as set in right-click → **Slicing → Slice on load**: *Auto* cuts at the hits, *1/4* to *1/32* cut on a beat grid, and *Off* leaves the loop as one slice. Its tempo is estimated (shown with a `?`). The header's badge says where the slices came from: SIDECAR, REX, ACID or AUTO.
3. It plays at once: the loop runs through on its own pattern (see [Playing patterns](#playing-patterns)).
4. Patch a clock into **CLOCK** and set its resolution in the menu (**Transport → Clock**). Without one, Spools plays at its internal tempo, which the first loaded loop sets. **RATE** scales either.

## Browsing a folder

Click the empty display, or **LOAD** in its header, to pick a file. Once a loop is loaded, ◂ and ▸ load the previous or next loop in natural, case-insensitive order (`amen 9` before `amen 10`). Click the file name (or its ▾) for a list of the folder's loops, with the current one ticked; long folders are split into submenus. After LOAD the header shows the folder, relative to the browse root, and the file's place in it (`breaks/jungle  3/42`).

Right-click → **Browsing → At the end of a folder** decides what ◂ ▸ do past the first or last file:

- **Wrap** (default): go round to the other end of the folder.
- **Stop**: stay on the last file.
- **Walk the tree**: carry on through the whole tree under the browse root, depth-first, with files and subfolders sorted together. ▸ from a folder's last file goes on to the next file after that folder; ◂ from its first file goes back to the last file before it. Folders with no loops are skipped, and the walk wraps at the root's ends.

The browse root is your home folder until you choose **Browsing → Set browse root to this folder**. A file outside the root walks only its own folder.

While a clip is playing, a newly loaded loop waits for the end of the pattern. The screen shows the new loop straight away.

## Panel

![Panel, dark](images/s17-dark-edit.png)

The panel is 48 HP and follows Rack's light or dark panel setting. (The pictures are 100%-scale previews drawn from the design, not Rack screenshots.)

- **Display** across the top: the file row, the loop with its slices, and the slice parameters (DESIGN §15.2). It stays dark on both panel themes and takes its colours from one accent hue: right-click → **Display → Colour** offers the twelve hues of the colour wheel, red by default. The waveform is coloured by its spectrum: red where it is mostly bass (below 250 Hz), green for the mids and blue for the highs (above 4 kHz), mixed in proportion. **Display → Waveform → Per-slice palette** colours whole slices from four hues around the accent instead.
- **Eight knob columns**, each knob above its jack: RATE over CLOCK, MULT over RESET, PATTERN over SLT/PAT, LENGTH over LEN CV, PITCH over V/OCT, OFFSET over OFS CV, RATCHET over RAT CV, and REPEAT over REP CV.
- **INDEX** above **GATE**, beside the columns.
- **Outputs** in the black box: PAT, TRIG, CV A and CV B on top; L, R, SLICE and END below. The dotted line from PAT to INDEX shows the normal, and disappears when INDEX is patched.

Everything else is in the right-click menu.

## Editing slices on the display

The **LOOP** lane shows the whole loop cut into numbered slices.

- **Select**: click a slice to select it, and click it again to deselect it. Shift- or Ctrl-click adds a slice to the selection or removes it. Click the header or the space above the lane to clear the selection.
- **Move an edge**: drag it. It snaps to the slicing grid; hold Alt for free movement. A selected slice shows a handle on each edge.
- **Split and merge**: double-click to split a slice at the pointer (snapped the same way). Ctrl-double-click an edge to merge the slices on either side.
- **Mute**: press M over the display to mute or unmute the selected slices (or the one under the pointer), or right-click a slice. A muted slice is hatched and marked M.
- **Loop points**: a selected slice shows the loop its tail plays as a bracket along the bottom: faint while it is automatic, solid once you set it. Drag the bracket's square handles to set it; right-click → **Reset loop points** goes back to automatic.
- **Zoom and scroll**: the scroll wheel zooms around the pointer, and dragging with the middle button scrolls. A bar above the lane shows where you are.
- Every edit can be undone with Rack's Undo.

### The parameter strip

Under the lane, the strip shows each slice's value for the tab chosen above it: **PITCH** (semitones), **LOOP** (the tail's loop length in ms, or AUTO), **LEVEL** (dB), **DECAY** (100% rings out in full), **CV A** and **CV B** (volts, on the outputs of the same name). Drag a slice's value up or down to change it; Shift drags finely. With several slices selected, dragging any of them moves them all by the same amount. Double-click resets the value.

### Slice edit: the knobs on selected slices

While slices are selected, PITCH edits those slices instead of the whole module. It jumps to the selection's average, and an amber ring shows the range from the lowest to the highest selected slice. Turning it moves every selected slice by the same amount, so their differences are kept. Shift-click it to set all selected slices to their average first. When you clear the selection, it goes back to the global setting. V/OCT always adds to the global setting, and the patch always saves the global value.

### The PATTERN lane

Below the strip, a step ruler and the **PATTERN** lane show the pattern being edited: the one chosen with the **PAT 1–8** buttons at the right of the tab row. The shown pattern is filled; patterns with content are outlined, and while a new one is queued, the one still playing is outlined in the second accent and the queued one flashes until its start point comes, then stays lit. SLOT buttons do the same. The lane always shows whole bars, enough for the whole pattern.

- **Place a clip**: drag a slice down from the LOOP lane and drop it on a step. A dashed outline shows where it lands.
- **Select a clip**: click it. It gets a white outline, its slice is selected, and the LOOP lane outlines and tints the stretch of loop it plays, wrapping round the loop's end, labelled with its steps (STEP 9-11). Clicking an empty part of either lane deselects it.
- **Move or delete a clip**: drag it sideways to another step, or drag it up or down out of the lane to delete it. Step 1 can't be empty: deleting its clip puts slice 1 back.
- **Clip length**: drag a clip up or down (inside the lane) to set its length in quarters from ×0.25 to ×4. Past ×1 the tail is drawn hatched beyond the next clip.
- **Pattern length**: drag the marker on the ruler.
- Each clip shows the loop from its slice on to the next clip, so you see what will play. The white line is the playhead.

### PLAY mode

![PLAY mode](images/s17-dark-play.png)

The **EDIT / PLAY** switch at the left of the tab row swaps the LOOP lane, strip and PATTERN lane for the **PLAY grid**: a row for each slot (number and file name at the left) and a column for each pattern. Each cell shows what that pattern plays in miniature; an empty pattern is a dot and an empty slot's row is blank. The playing cell is outlined in the accent with its playhead, and a queued cell flashes until its start point comes. Click a cell to queue that slot and pattern; click an empty slot's name to load a file into it, or a filled one's to queue the slot. The slot shown above (SLOT 1–8) is marked at the left of its row. In PLAY mode the slice tabs give way to **START**, the global quantize for new patterns and slots: NOW, 1/16 bar, 1/4 bar, BAR, 2 BARS, 4 BARS or END (the pattern end, the default). It is the same setting as right-click → **Transport → Start new patterns**, which also offers 1/32, 1/8 and 1/2 bar.

## Playing patterns

From 2.14 Spools is a slice-pattern sequencer (DESIGN §15). Playback always runs; RESET restarts the pattern at step 1.

- **Steps.** A pattern is 1–64 steps on its own grid, 1/16 by default (1 bar down to 1/64; see *Pattern options*). The base tempo is **CLOCK** when patched, otherwise the **internal tempo** (the first loaded loop's BPM; right-click → **Internal tempo** to type, halve, double or tap it). **RATE** multiplies it smoothly from ×1/4 to ×4 (×1 at the centre) and **MULT** in powers of two from ×1/8 to ×8, with or without CLOCK.
- **Clips.** Each step can hold a clip: a slice to start there. A clip plays the loop from its slice onward, each later slice starting at its own place in the loop, and carries on (wrapping round the loop) until the next clip starts. A new pattern is slice 1 on step 1, as many 1/16 steps long as the loop, so the loop simply plays through.
- **GATE and INDEX.** A rising edge on GATE starts the slice that INDEX picks: C4 (0 V) is slice 1, and each semitone is one slice, wrapping both ways. Unpatched, GATE takes the pattern's own step triggers and INDEX takes **PAT**, the pattern's slice index. Patch INDEX through other modules (a quantizer, sample and hold, a random source) to change which slice each step plays; the step's trigger then waits 1 ms so the chain can answer.
- **Length.** Each clip has a length (1.0 by default), multiplied by **Step length** (0.25–4; LEN CV adds 1.0 per volt). At 1.0 a clip plays until the next one starts; below 1.0 it fades out early. Above 1.0 it rings on under the next clip as a tail: the slice that was sounding loops between its loop points, with a short crossfade, for the extra part of the gap, while the next clip plays normally. Four voices play at once; a fifth clip takes over the oldest tail.
- **Patterns and slots.** Each of the eight slots has its own loop and eight patterns. The **SLOT 1–8** buttons at the top right of the display, above **PAT 1–8**, work like the pattern buttons: a click shows that slot and queues it to play. The display always shows the slot that is playing, or the one queued next, also when SLT/PAT switches it. The **Pattern** knob picks the playing slot's pattern; a new pattern starts at its **Start at** point, or at once on RESET. **SLT/PAT**, when patched, picks both at 1 V/oct from C4: the octave is the slot (C4 slot 1 … C11 slot 8) and the semitone within it the pattern (C = 1 … G = 8, higher notes stay on 8), with the knob added to the semitone. Empty slots are skipped to the next filled one above. A new slot starts at the **Start at** point of the pattern it switches to. An empty slot plays silence but keeps its clock, so END keeps time. Right-click → **Clear slot** empties the slot shown.
- **Pitch is independent of tempo.** PITCH plus V/OCT sets it, and a slice's own pitch adds to that.
- **Muted slices** play silently: TRIG, SLICE and the CV outputs still follow them.
- **OFFSET** (plus OFS CV, 20 % per volt, plus the pattern's own offset) shifts where the pattern reads by up to one whole cycle either way, all the time, so turning it scrubs through the pattern.

### Pattern options

Each pattern has its own options (DESIGN §16.3), set on the **OPTS** tab. The defaults play as before.

- **Grid**: the step size, 1 bar, 1/2, 1/4, 1/8, 1/12, 1/16 (default), 1/24, 1/32 or 1/64.
- **Start at**: when the pattern starts after a switch to it, from the Pattern knob, SLT/PAT or the PLAY grid: *global* (default) follows **START** in PLAY mode, also at right-click → **Transport → Start new patterns** (at the pattern end unless you change it); otherwise *now*, on the next 1/32, 1/16, 1/8, 1/4 or 1/2 bar, on the next 1, 2 or 4 bars, or at the *pattern end*. The incoming pattern's setting decides.
- **Start from**: *Restart* (default) begins at step 1. *Continue* picks up the beat position the outgoing pattern had reached, wrapped to this pattern's length, so you can cut between loops without them starting over. The clip under that point starts with the slice that covers it.
- Patterns loop forever. Nothing moves on by itself: a new pattern or slot starts only when you queue one.
- **Step chance** multiplies every clip's own chance; a clip that doesn't fire leaves the previous one playing.
- **Ratchets.** Each clip has a chance (0–100 %), a ratchet rate (×1, ×2, ×3, ×4, ×6 or ×8 hits per step) and a repeat count (1–16 hits, 1 = no ratchet). Each hit restarts the clip's slice and fires TRIG; the last hit plays on normally until the next clip. Hits that don't fit in the step run on into the following ones, until the next clip that fires. **RATCHET** (plus RAT CV, one position per volt) moves every clip's rate up or down the list, and **REPEAT** (plus REP CV, one hit per volt) adds to every count; both are read as a clip starts.
- **Offsets** to PITCH (semitones, added), LENGTH (multiplied), OFFSET (added), MULT (steps, added) and RATE (octaves, added) apply while the pattern plays.

### The OPTS tab

![The OPTS tab](images/s17-dark-opts.png)

**OPTS**, after CV B in the tab row, swaps the LOOP and PATTERN lanes for the shown pattern's options (it switches the display to EDIT).

- **Settings**, in three columns: GRID, STEPS, START AT, START FROM; STEP CHANCE, MULT, PITCH, LENGTH; OFFSET, RATE. Drag a value up or down, scroll over it, or click it for a list. Double-click resets it. Values away from their default are drawn in the second accent.
- **Operations** at the right: **COPY TO** (any pattern of any loaded slot), **CLEAR** (back to slice 1 on step 1, keeping the options), **REVERSE** (the clips' spans in reverse order), **ROTATE ◀ ▶** (one step, wrapping; step 1 keeps the clip that runs over it) and **SHUFFLE** (which slice sits on each clip step).
- **Step strip** along the bottom: CHANCE, RATE and REPEAT for each clip, as bars with their values where there's room. Drag or scroll a bar to change it; double-click resets it. While the pattern plays, its current step is outlined.

Every change is one undo step.

## Tail modes

Right-click → **Playback → Tail** decides what a slice does when its time slot and its audio differ in length.

- **Ring**: the slice plays to its end, or until the next slice starts.
- **Cut**: the slice stops at the end of its slot, with a short fade.
- **Loop**: the slice plays its attack once, then repeats a loop until its slot ends, so short hits can sustain through long slots. The loop is searched for when the slice is analysed: for pitched sounds its length is a whole number of periods, otherwise lengths from 20 ms up are tried, and both ends sit on rising zero crossings. When nothing good is found, it runs from the transient end to the slice end. Loops play forward with a crossfade (**Loop xfade**, right-click → **Playback**, 10 ms by default). Reversed slices play once without looping.
- **Stretch**: the slice is time-stretched or squeezed to fill its slot exactly, at its original pitch. The attack plays as recorded; the rest plays as overlapping grains, kept in phase for pitched sounds. **Keep attack** and **Stretch tail** (right-click → **Playback**) shape it.

## Crop and tempo

Click **CROP** at the right of the header to see the whole file, with the cropped part bright between two amber handles. Drag a handle to move that edge, or drag inside the window to slide it. The new crop applies when you let go. Click **CROP** again to go back to the slices.

Right-click → **Crop** sets the crop by typing. Type a start and a length and press Enter. A bare number uses the chosen **Units**; a suffix overrides it: `1.5 s`, `250 ms`, `4 b` (beats), `2 bars`, `1000 smp`. Leave the length empty to play to the end, or pick **Whole file**. Cropping plain audio slices it again; REX and Acidized files keep the slices inside the crop.

Right-click → **Loop tempo** sets the loop's own tempo, which fixes where each slice sits in beats. Type a BPM, **Halve** or **Double** it, or click **Tap tempo** on each beat (the menu stays open). A detected tempo shows `?` on the display until you set one.

## Auto-slice

Right-click → **Slicing → Slice on load** picks how plain audio is cut when it loads: *Off* (one slice), *Auto* (at each detected hit) or a 1/4 … 1/32 grid. Changing it re-slices the loaded loop, REX and Acidized files included, as one undo step. Right-click → **Slicing** has **Sensitivity** (higher finds quieter hits), **Grid snap** (moves each hit toward its nearest grid line) and **Re-slice now**, which applies the current settings to the loaded loop, REX and Acidized files included. Re-slicing resets per-slice settings, and replaces every pattern of the loop with an empty one: one clip of slice 1 at step 1, as many steps as the loop is long at 1/16 (up to 64). Moving, adding or removing single slices keeps the patterns.

## Sidecar files

Spools keeps a loop's slices in a small file next to it, named after the audio with `.spools.json` added (`amen.wav.spools.json`). It holds the slice points, per-slice settings, tempo, crop and region, from 2.14.6 the loop's eight patterns, and from 2.17.2 their options, chances and ratchets, so your chops follow the file into other patches. Older sidecars still load. It is written a second after a loop is auto-sliced or its slices are edited (undo included), and the next time that loop loads, from any patch, its slices come from there first. If the audio file has changed since, the sidecar is ignored.

If the folder can't be written to, the header shows **RO** and nothing is saved there; the patch still keeps everything. Right-click → **Engine** → **Write sidecar files** turns writing off. Right-click → **Browsing → Patterns in sidecar files** (on by default) decides whether the eight patterns travel with the loop: turned off, sidecars are written without patterns, and patterns already in them are ignored when a loop loads. The patch keeps its own patterns either way.

## Inputs

The filter, decay, level, start, length and run controls of 2.13 and earlier are gone, and cables to their jacks are dropped from old patches.

| Input | |
|---|---|
| GATE | starts the slice INDEX picks on the rising edge; unpatched: the pattern's steps |
| INDEX | slice, 1 V/oct from C4 = slice 1, wrapping; unpatched: PAT |
| CLOCK | tempo, at the clock resolution set in the menu |
| RESET | restarts the pattern at step 1, starting any queued pattern or slot at once |
| V/OCT | pitch, 1 V/oct, added to PITCH |
| SLT/PAT | slot (octave) and pattern (semitone) from C4 |
| LEN CV | adds 1.0 to LENGTH per volt |
| OFS CV | adds 20 % of a pattern cycle to OFFSET per volt |
| RAT CV | shifts every clip's ratchet rate one position per volt |
| REP CV | adds one ratchet hit per volt |

## Outputs

| Output | |
|---|---|
| L, R | audio, ±5 V; a mono file goes to both |
| PAT | the pattern's slice index, 1 V/oct from C4 = slice 1, normalled into INDEX; changes only on steps that hold a clip |
| SLICE | index of the slice playing (after the INDEX chain), same scale; holds between slices |
| TRIG | 1 ms pulse at each slice start, muted slices included |
| END (takes over EOC's cables) | 1 ms pulse each time the pattern wraps |
| CV A, CV B | the playing slice's own CV values, ±10 V; hold between slices |

## Engine

**Quality** (right-click → **Engine**): *Best* reads audio with 16-tap windowed-sinc interpolation, *Eco* with 8 taps. Both band-limit when a slice is pitched up. The four pattern voices use well under 2 % of one core on a 2.1 GHz server CPU (16 voices measured 3–5 %, see `docs/development.md`); a voice that has been silent for 0.1 s costs almost nothing.

## Saving

The patch stores the slice map and per-slice settings, and they take precedence over a sidecar file. Patches from before 2.12 load with their slices and per-slice settings; settings for controls that no longer exist are dropped. With **Embed audio in patch** on (the default), the cropped loop (up to 5 minutes) is saved inside the patch too, so it opens on another machine without the original file.

From 2.14 Spools has eight loop slots, each with its own file, slices, per-slice settings and eight patterns, and the patch stores all of them with each slot's audio embedded separately. Patches from 2.13 and earlier load into slot 1. Each pattern's options and each clip's chance and ratchet are saved with it, in the patch and in the sidecar.

## Supported files

WAV (16/24/32-bit PCM, 32-bit float, RF64), AIFF/AIFC, Wave64, FLAC, MP3 and Ogg Vorbis. Stereo and mono files play as they are. Files with more channels use the first two. Files longer than 30 minutes are rejected.

### Loop metadata in WAV files

Spools reads Acidized WAV tempo and beat count (`acid`), slice markers (`cue ` points, named by `LIST/adtl/labl`), and the sampler loop and root note (`smpl`). Exports write the same chunks, so slices and tempo survive a round trip through other tools. Per-slice settings go in an extra `spls` chunk, which other software ignores.

### REX files (unofficial)

Spools reads REX2 (`.rx2`) files with its own decoder, built from public reverse-engineering work. It is not made or endorsed by Reason Studios, so please report problems here and not to them. REX1 `.rex`/`.rcy` files are not supported yet. To use one, re-save it as `.rx2`, or export it as WAV with slice markers.
