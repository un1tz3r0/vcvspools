# Spools

Spools is a VCV Rack 2 slice-pattern sequencer for big drum-loop collections.
It is in development; [CHANGELOG.md](CHANGELOG.md) lists what each release
adds. Licensed GPL-3.0-or-later.

![Spools panel, dark theme](docs/images/s17-dark-edit.png)

Load a loop and it is sliced; arrange the slices on a step grid and it plays
them in time with your clock, in the spirit of Reason's Dr. Octo Rex.

- Loads REX2 (unofficial decoder), Acidized WAV, AIFF, FLAC, MP3 and Ogg, and
  slices plain audio on its hits or a beat grid, with tempo estimation. Slice
  maps follow the file in a sidecar.
- Eight slots, each with a loop and eight patterns of up to 64 steps. Switch
  patterns and slots from the panel, the display's PLAY grid or one 1 V/oct CV,
  quantized per pattern, restarting or carrying on from where the last left off.
- Per-pattern grid (1 bar to 1/64), start quantize and offsets to the panel
  values; per-step chance and ratchets with knobs and CV.
- Edit on the display: split, merge and mute slices, set per-slice pitch, loop
  points, level, decay and two CV outputs, and drag clips into the pattern.
- Tails ring, cut, loop (searched, pitch-period loops) or stretch granularly at
  the original pitch; RATE scales the clock or internal tempo, PITCH is separate.

The [manual](docs/manual.md) covers all of it.

## Spindles

The plugin's second module is a much simpler loop player. Load one loop and it
works out the bars and tempo from its length, slices it on an exact 16th-note
grid (snapped to the hits) or on the file's own REX/ACID slices, and plays it in
time with your clock. Every setting is on its screen at once, and LOAD opens an
on-screen browser with waveform thumbnails where a click previews a loop in time
and a double-click loads it. See the [Spindles manual](docs/spindles.md).

![Spindles panel, dark theme](docs/images/s18-dark.png)
[DESIGN.md](DESIGN.md) is the plan, [TODO.md](TODO.md) tracks progress, and
[docs/development.md](docs/development.md) has the code layout, tests and
benchmarks. The panel image is a 100%-scale preview, not a Rack screenshot.

## Building

Download and unpack the [Rack 2 SDK](https://vcvrack.com/manual/Building)
for your platform. Install a C++ compiler, GNU Make, `jq`, GNU tar and `zstd`,
then build and package the plugin:

```sh
make RACK_DIR=/path/to/Rack-SDK
make dist RACK_DIR=/path/to/Rack-SDK
```

The package is written to `dist/`. Run the core unit tests with `make test`
and the CPU benchmark with `make bench` (no SDK required for either). CI builds Linux x64, Windows x64, macOS x64,
and macOS ARM64 with the Rack 2.6.6 SDK. On Windows use the MSYS2 MinGW64
toolchain; on macOS ensure GNU tar is on `PATH`.

## Contributions and releases

Work on a new branch and open a pull request against `main`. Bump the
`plugin.json` version for every change requiring a plugin rebuild. Versions
must increase and use the Rack 2 format `2.minor.patch`. After all builds pass
on `main`, a version increase creates a `v<version>` tag and a GitHub release
with all four packages and notes taken from `CHANGELOG.md`. Documentation-only
changes do not need a version bump, and CI skips the builds for them. CI fails
a pull request that changes code without raising the version.

## Repository settings

Branch protection is a GitHub repository setting, not a file in this project.
An administrator must configure a rule or ruleset for `main` to block force
pushes (including administrator bypass), require pull requests, and preferably
require the build checks to pass. Verify the rule is active in Settings →
Branches or Settings → Rules → Rulesets; adding these instructions alone does
not enable protection.
