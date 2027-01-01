# Benchmark Suite facts

`oa-app-benchmark-suite` (`oa::app::benchmark_suite`) is `--benchmark-suite`
([the option](../../../docs/command-line.md#--benchmark-suite)): the scenes,
the battle every scaled scene plays, the files and command line of each run,
a run's numbers read back, result schema 1, the machine's description and
the pre-flight, and the runner. `main` calls `run` before it opens a window,
reads a game file or takes the log: the suite's own process only starts the
game again for each run and writes the result.

`full_scenes` is the Full suite in the order it plays: the ticks scenes, the
classic views, the overviews, the fly-overs, the close fight and the idle
match. A scaled scene's name is `KIND-UNITS-RULES`; counts to 10,000 play
`off` and `r1`, 20,000 `r1` only, past Off's 6,553 a side. `quick_scenes` is
the overview and the fly-over at 2,000 and 5,000, `r1`. `choose_scenes`
reads `--benchmark-suite`'s value; Quick plays one run, the rest three,
unless `--benchmark-runs` says otherwise.

`battle_scenes` is the Battle suite, the same four scenes in each game:
1,000 a side seen from straight above by each renderer, and by Full 3D from
a camera that turns once round the map's middle in the span's 750 ticks.
Total Annihilation plays `front_battle_stage(2000)` on Painted Desert, whose
open middle lets the armies meet along their whole front, 50 abreast and
already in reach of each other, where the scaled battle's map has them meet
on two narrow bridges; Kingdoms plays a view that
names its map and the units a side, whose armies its own bench places
(`stage_played_battle`). `read_bench_output` adds the COMBAT line's two
sides together as `battle_shots`, `battle_damage` and `battle_deaths`, so a
battle that stopped fighting shows. Battle waits
`battle_quiet_wait_seconds` for a quiet machine and plays each scene once.
With `offscreen`, each run gets `--bench-offscreen`.

`battle_stage(units)` is the battle definition. Core Prime Industrial Area
is 10,240 map pixels square, and the aligned patrol's 48-pixel grid (the
battle benchmark's footprint-checked placement of 10,000 a side, which
docs/enhanced-mode.md describes) found every light kbot's footprint clear
in nine blocks on ARM's side; CORE's mirror them across the map. Units stand 40 pixels apart in the blocks, which hold 11,160 a side,
the front's centre first, then its ends, the bands nearest the middle, the
outer bands and the rear, each filled before the next. In each block the
rocket kbots take one column in five at the back and the light kbots the
rest, in the rows the block uses, so every count has the same mix. A side
holds half the count, its commander among them; both armies get Fire at
Will, Maneuver and a group patrol through the other, as the aligned patrol
did. The stage is one formation line a type a block: 49 lines at 20,000.

`run_files` writes a run's folder: the stage, the bench view (or nothing,
for a ticks scene, which `run_arguments` plays with `--battle-benchmark`),
the pinned preferences and, for Off, `units.oamod.yaml`, a profile that only
raises the unit limit to 6,553 a side. The classic and idle scenes play
tools/bench's battle, idle stage, views and preferences, built into the
library by cmake/OaEmbedText.cmake; their spans are the frame bench's own.
With `check`, a run plays a tenth of the units, 30 ticks of warm-up and a
30-tick span (60 for a tour, which keeps its keys in proportion).

`read_bench_output` takes a run's numbers from the bench's RESULT, MEASURE,
STAGE, COUNTS, SEGMENT, SEC and DEVICE lines: the SEC lines' fewest and
most frames in a whole second as `fps_min` and `fps_max`, and DEVICE's
video memory the game may use, `vram_mb` and `turned_vram_mb`, with
`unified` for memory the adapter shares with the computer. A run is measured only when its
bench printed RESULT and DONE, no AWAY line, and a PATH line whose fallback
frames are 0; otherwise `reason` says why. `read_battle_report` takes a
ticks run's tick and phase times from the battle report, measured only when
the report completed. Times are milliseconds and rates per second; stage
timers are `stage.NAME`, each run of NAME's characters other than letters,
digits and `_` written as one `_`.
`summarise` takes each metric's median over the measured runs (the mean of
the middle two for an even count), with the least and the most, and a
fly-over's segments as `segment.FROM-TO.METRIC`.

`result_json` writes result schema 1 on one line; `read_result` reads it
back and refuses another schema, another kind, or any member missing or of
the wrong kind, naming it. The writer writes a whole number as one and any
other number to six places. tools/bench/suite_result.py reads the same file.

`read_machine` describes the machine: on macOS from sysctl, on Windows from
the registry and the processor and memory calls, on Linux from
/etc/os-release, /proc/cpuinfo (an Arm processor that names no model by its
maker and part codes, then the architecture) and the DMI or device-tree
model, elsewhere from SDL. Performance and efficiency cores are told apart
where the system does (Apple's performance levels; Windows' efficiency
classes).
`look_at_machine` is one look for the pre-flight: the 1-minute load against
2 for every 8 logical processors (on Windows the processors' busy share
over a second against a quarter), the processes over 20% of a core (ps; on
Windows their processor time over that second), SDL's power state and
battery, and on macOS pmset's low-power mode and thermal warnings, on Linux
the hottest thermal zone.

`read_machine`, `look_at_machine` and `run` use SDL, so a build without the
platform layer (`OA_BUILD_PLATFORM` off, the host oa-tool's) leaves them
out; the rest, which the command line's checks use, builds everywhere.

`run` plays each run in a child process (SDL's process calls), its output
to the run's folder, stopped after 30 minutes (5 for a check). Before each
run it waits up to quiet_wait_seconds for a quiet machine and rests
rest_seconds between runs; a check does neither. It writes the result after
every scene through a `.partial` file renamed over it. The runs' folders,
under the system's temporary folder, are removed when every run measured,
and kept, and named in each reason, when one did not.
