# Checking a hack in the running game

`tools/check_native_hacks.py` plays a short scene for each standard hack it
knows, once as 3.1c and once with the hack on, and says whether the hack did
what its page says. A person, a script or an agent can run it, and needs
nothing but a build of the game and a Total Annihilation 3.1c folder: no
window, no sound and no input.

## Running it

```sh
python3 tools/check_native_hacks.py --list
python3 tools/check_native_hacks.py --native GAME --game-dir FOLDER
python3 tools/check_native_hacks.py --native GAME --game-dir FOLDER repair.speed ui.grid-build
```

`GAME` is the game's executable, on macOS the one inside
`open-annihilation.app/Contents/MacOS`. With no hack named it plays every
scene, most in a second or two and three at once; `--jobs` changes how many.

| Option | What it does |
| --- | --- |
| `--list` | Lists the scenes, and the hacks that have a unit test instead, with its name. |
| `--json` | Prints one JSON object in place of the lines: `passed`, `failed` (the hack ids) and `results`, each with its `hack`, `about`, `passed`, `seen` and `seconds`. With `--list` it prints the list as JSON. |
| `--keep DIR` | Keeps every run's files in the new folder `DIR`, by hack and then `off` and `on`: the profile (`mod/oamod.yaml`), the stage, the log, the unit trace (`units`), the match export and the last picture (`end.ppm`). |
| `--jobs N` | How many scenes play at once; 3 when left out. |

It ends with 0 when every scene passed and 1 when one failed. `seen` says
what was seen either way, such as
`it repaired 1182 with the hack and 394 without`, so a failure can be read
without playing the scene again.

ctest runs every scene as `native-hacks` where `OA_GAME_DIR` names an
installation.

For Kingdoms, `src/kingdoms/app/tests/check_native_view_hacks.py` plays each
hack of the view off and on. ctest runs it as `native-kingdoms-view-hacks-`
followed by the scene, where `OA_KINGDOMS_GAME_DIR` names an installation.

## What a pass means

Both runs start from the same seed, so what differs between them is the
hack's doing. A scene passes when the run without the hack plays as 3.1c
does and the run with it does what the page says: a hack that does nothing
fails, and so does one that acts while it is off. The judge reads the match
rather than the picture wherever it can: every unit's place, health and order
at each tick, each player's metal, and what the game printed. Hacks that
change only what is drawn are judged by the colours and places of pixels.

It does not check a hack in the Full 3D view, whose pictures need a graphics
card, nor between two machines. Hacks whose effect shows only there have unit
tests, which `--list` names.

## Adding a scene

A scene is one function in the tool, under the `scene` decorator, which holds
the hack's id, the value the profile gives it, one sentence on what should
happen, the map and the [stage](../../src/totala/app/README.md) to play:

```python
@scene("repair.heal-per-second", ticks=300,
       about="A hurt commander (HealTime 27) regains 27 hit points a second with the hack.",
       stage="group c\nplace 0 ARMCOM X+100 Z+100\nhealth c 30\n")
def heal(off, on):
    gain = [run.unit(0)[-1].health - run.unit(0)[0].health for run in (off, on)]
    require(260 <= gain[1] <= 275, f"it regained {gain[1]} in 10 seconds with the hack")
    require(gain[0] < 60, f"it regained {gain[0]} in 10 seconds without the hack")
    return f"it regained {gain[1]} in 10 seconds with the hack and {gain[0]} without"
```

- `X+100` and `Z+100` in a stage are map pixels counted from where the first
  player starts.
- The judge is given both runs. `run.unit(n)` is the trace of the n-th unit
  the stage placed, `run.metal(player)` a player's metal at the end,
  `run.log` what the game printed and `run.picture` its last picture.
- `require` fails the scene with a sentence that says what was seen, and the
  judge returns such a sentence when it passes.
- A gesture a stage has no line for, such as a drag with Alt held, goes in a
  function given as `live`. It is handed a `Player`, whose keys and pointer
  reach the game through the [automation endpoint](../automation.md). A battle
  opens with nothing selected unless `ui.select-commander-at-start` is on;
  `player.select_commander()` selects the commander and opens the build page.

Check the judge both ways before trusting it: give the scene a value under
which the hack should do nothing, and see it fail.
