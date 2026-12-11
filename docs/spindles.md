# Spindles manual

Spindles plays one drum loop, sliced on a 16th-note grid, in time with your
patch. It works out the bars and tempo from the loop's length, so loading a
loop and pressing PLAY is all it takes. Everything else is on the screen.

![Spindles, dark panel](images/s18-dark.png)

## Quick start

1. Press **LOAD** on the screen to open the browser, pick a folder on the left,
   and click a loop to hear it. Double-click to load it.
2. Press **PLAY**. The loop plays at its own tempo, or at your clock's tempo
   when **CLOCK** is patched (one pulse per 16th by default).
3. Click a slice on the waveform and turn the big knobs to change its
   volume, pitch, filter and resonance.

## How a loop is sliced

A loop is a whole number of bars. Spindles picks the bar count whose tempo
falls between **BPM MIN** and **BPM MAX** (85–170 by default), preferring 1, 2,
4, 8… bars. Files that state a tempo (REX, Acidized WAV) use it instead. BPM is
always derived from the length, never guessed from the audio.

The loop is then cut into exactly **BARS × 16** slices (with GRID on 1/16):
boundaries sit at equal fractions of the loop, so the grid cannot drift. **SNAP**
moves each boundary to the nearest hit within ±1/64 note, and **STRENGTH** sets
how weak a hit may be and still count (0% keeps the pure grid). REX files and
WAVs with cue markers keep their own slices; GRID, SNAP and STRENGTH show `FILE`
until you change one of them.

If the bar count is wrong, turn **BARS** by hand, or trim the loop with
**START OFS** and **END OFS** (in samples).

## Playing

- **PLAY** starts and stops the loop. **RUN**, when patched, follows its gate
  instead. **RESET** goes back to the first beat and the start slot.
- **START QUANT** (NOW, 1/16, 1/4, BAR) sets when PLAY, a gate or a preview
  starts.
- **FIRST** and **LAST** bound the slots that play; the others are hatched.
  **SLICE OFS** and the **START** CV (1/12 V per slot) move the start slot,
  marked with a flag. **LOOP MODE** is FWD, REV, PING or ONE (play once, stop).
- With **GATE** patched nothing sounds until a gate arrives. It starts at the
  start slot plus **V/OCT** semitones above 0 V. A held gate plays until it
  falls; a trigger (shorter than 10 ms) plays **LENGTH** slots. The LENGTH CV
  adds to its knob.
- **MULT** scales the tempo: on **STEP** it snaps to /4, /3, /2, ×1, ×2, ×3, ×4
  (1 V per step); on **CONT** it is continuous (1 V = ×2). Pitch never follows
  tempo.

## Slots

Each slice has a **SLOT**, its place in playback order. Raising a slice's SLOT
swaps it with the next one, lowering it with the previous one. Moved slices show
their slot number in the second accent colour.

## Editing a slice

Click a slice on the waveform to make it current. The rows below the waveform
and the four big knobs edit it:

| Setting | What it does |
|---|---|
| START OFS, END OFS | trim the slice (drag the handles on the waveform; Shift is fine) |
| DURATION | how much of the slice plays; 2×, 3× and 4× let it ring on into the following audio on a second voice |
| ATTACK, DECAY | fade in, and fade out ending at the end of DURATION (INF = no fade) |
| VOLUME, PITCH | level in dB, pitch in semitones; **P.MOD** adds 1 V/oct through its attenuverter |
| FILTER, RES | left of centre is a low-pass closing down, right of centre a high-pass opening up; centre is off |

With **FOLLOW** on, the current slice follows the playhead and the knobs jump to
each slice as it plays.

Every value on the screen is a spinbox: drag up and down or scroll (Shift is
fine), click its arrows, double-click to type, right-click to reset. Dashed
boxes are read-only. Values that differ from their default are drawn in the
second accent. Edits are undoable.

## The browser

![The browser](images/s18-dark-browse.png)

**LOAD** swaps the screen for a folder tree and a list of loops. Click a
folder's arrow (or double-click its name) to open it, and click its name to list
its loops. **DEPTH** also lists loops in subfolders, up to 4 levels down.

Each row shows a waveform thumbnail, the name, the bars and tempo, and a badge
for where its slices come from: **REX**, **ACID** (cue markers in the WAV) or
**JSON** (saved loop points). Thumbnails are cached in `Spindles/cache/` in the
Rack user folder (64 MB at most), so a folder opens quickly the second time.

**Click** a loop to preview it: it plays in place of the loaded one, at the same
tempo and START QUANT. Click it again, press PLAY or close the browser to stop.
**Double-click** loads it.

**SAVE POINTS** writes your loop settings and slices to
`<loop>.spindles.json` next to the audio whenever they change, so the loop
comes back the same way in any patch. **SAVE AS** exports the loop as an
Acidized WAV with a cue marker at each slice.

## Outputs

- **L**, **R**: audio, ±5 V.
- **SLICE**: the playing slice's number, 1/12 V per slice. **TRIG**: a pulse at
  each slice.
- **CLOCK**, **RESET**, **RUN**: with **SOURCE** on **LOOP**, Spindles' own
  clock (at the chosen PPQN), a pulse each time playback returns to the start
  slot, and high while playing. On **THRU** they pass the inputs on.

## Right-click menu

*Load file…* (the system dialog), *Export Acidized WAV…*, *Re-slice now*
(throws away the file's own slices and slices on the grid), *Clock input*
(1, 2, 4 or 24 PPQN), *Save loop points* and *Reference file only* (by default
the patch embeds the loop, up to 5 minutes, so it travels with the patch).
