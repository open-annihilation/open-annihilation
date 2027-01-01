# The frame bench

The frame bench measures how fast the game draws a big battle in the Full
tier's turned 3D view, the same way on every build, so that a change to the
renderer can be measured against the build before it. The game runs it
itself with `--bench VIEW` ([the option](../../docs/command-line.md#--bench));
the files here set up the battle, run the game in a real window and turn
the runs into tables.

| File | What it is |
|---|---|
| `battle.stage` | The battle: about 550 units on Lava Highground's central plateau, armies patrolling into each other with reinforcements, factories with long queues, builders and aircraft. |
| `idle.stage` | The same match with nothing added: the two commanders. |
| `low-across.bench`, `turning.bench`, `far-out.bench`, `close.bench`, `idle.bench` | The views: low across the battle with the camera still, the same view turning 6 degrees a second, the farthest the view zooms out, zoom 2, and the low view over the idle match. |
| `preferences.conf` | The preferences every run starts from: the Full tier at 4x anti-aliasing, Full 3D Mode and Unlocked camera on, the +stats overlay shown, a unit limit of 1000, and a two-player skirmish on Lava Highground, Arm against a computer Core, the game going on after a commander's death. |
| `run.sh` | One run in a window, in a folder of its own. |
| `campaign.sh` | Runs of several builds back to back, each view in turn. |
| `summarise.py` | The runs as Markdown tables. |
| `suite_result.py` | A Benchmark Suite result file (`--benchmark-suite`, [the option](../../docs/command-line.md#--benchmark-suite)) checked, as tables, a battle's renderers side by side, or two builds compared. The suite plays this folder's battle, views and preferences, built into the game, for its classic and idle scenes. |
| `windowid.swift` | On macOS, finds the game's window for the screenshot. |

## Battles in both games

The Benchmark Suite's Battle suite plays 1,000 units against 1,000 in either
game, from straight above with each renderer and from a camera that turns
with Full 3D, in about five minutes a game:

```sh
GAME=build/open-annihilation.app/Contents/MacOS/open-annihilation
$GAME --game totala --game-dir "$OA_GAME_DIR" --benchmark-suite battle --benchmark-out ta.json
$GAME --game kingdoms --game-dir "$OA_KINGDOMS_GAME_DIR" --benchmark-suite battle --benchmark-out kingdoms.json
tools/bench/suite_result.py ta.json
tools/bench/suite_result.py before.json after.json
```

The first table sets the renderers side by side and the second command two
builds. Keep the window in front: a run that loses the keyboard is not
measured. `--benchmark-offscreen` plays without a window and the result says
so; compare such results only with each other. `--benchmark-shots DIR`
leaves a picture of each scene.

## Kingdoms

With a build that includes the native checks and a graphics device, run
all three Full 3D views from the project root. On macOS use

```sh
python3 tools/check_native_bench.py --native build/open-annihilation.app/Contents/MacOS/open-annihilation --game-dir "$OA_KINGDOMS_GAME_DIR" --kingdoms measure
```

On Linux use `--native build/open-annihilation` with an offscreen Vulkan
device available. Each run starts a fresh two-player skirmish on Abnar's
Terrace at 1512×917 with seed 7 and the whole map revealed. Two armies of
ten ranks each face each other across the centre. The 280 Skeleton Archers and
Fire Mages open with a volley of Fire Swirl spells against 280 Archers and
Cannoneers. Each unit has an attack order against its opposite number.

One warm-up frame precedes 28 pictures at two ticks each, ticks 4 through
58. The camera looks down at yaw 20° so it still uses the turned renderer,
then low at yaw 20° and pitch −53°, then turns from 0° at 6° per game
second at that same pitch. `CROWD` counts distinct visible living units
from the recorded models, including how many attack a live enemy or are
under attack. Each view needs at least 400 survivors, 200 fighters in
view every frame, 200 distinct visible shooters across the run, and a
visible spell and explosion together. `--kingdoms check` runs the short
four-frame native check on the dummy driver without the cumulative
shooter or graphics device requirements.

Read `RESULT` for frames per second including simulation, drawing and
readback, excluding checks and file output. This is offscreen throughput.
It omits window presentation and pacing. A measured run refuses the
processor fallback. A software Vulkan device still counts as a device.
The same `STAGE` lines as the windowed bench give mean milliseconds per
picture. In Kingdoms `ds_plan` covers the desktop walk, including model
layers and recording the scene. `ds_live` covers the turned draw. Stages
with no separate timer in this path read zero. Parallel passes overlap.

## Running it

Build the game, then run one view (`OA_GAME_DIR` names the TA 3.1c
installation):

```sh
tools/bench/run.sh build/open-annihilation.app tools/bench/turning.bench runs/turning-1
```

The game opens its window and brings it to the front, plays the main menu
for a second, starts the skirmish, plays the stage into it, warms up to
tick 600 and measures. It prints a line each second and closes when it is
done. `runs/turning-1` then holds `bench.txt`, the bench's lines, the
game's `log.txt` and, on macOS, `shot.png`, the window halfway through.
Keep the machine otherwise idle while it runs, and leave the window
uncovered and in front: a covered window's frames wait for the window
system (on macOS about a second each), and a span with frames drawn
without the focus prints an `AWAY` line.

To compare builds, give each a name; the views run in turn, the builds back
to back, two rounds unless `--runs` says otherwise:

```sh
tools/bench/campaign.sh runs before=old/build/open-annihilation.app after=build/open-annihilation.app
```

and to see the runs again, with the stage timers and the scene's counts:

```sh
tools/bench/summarise.py --stages --counts runs
```

## What it reports

The bench's lines are described with [the option](../../docs/command-line.md#--bench).
In short: the frame rate and the 1% low frame rate (the frame rate of the
slowest 1% of the frames), the frame's time at its median, 95th and 99th
percentiles, how long each part of the frame took (the stage timers), and
what the slowest 1% of the frames were made of (the `SLOW` lines); a view
with `frame_log 1` adds every frame's stage times.
The low, far-out, close and idle views measure the same 750 match ticks of
the battle on every build, however long they take; the turning view
measures 25 seconds. The stage timers' names stay the same from one release
to the next, so that runs of different builds compare. They cost nothing in
an ordinary game: they measure only during a bench, and a view with
`stage_timers 0` measures the frames with them off.
