# Replay index

`oa-app-replay-index-shared` (`oa::app::replay_index_shared`) is the part of a
recording's timeline that every game shares: where Director looks, and the
pass that writes the timeline. How a recording is indexed is in
[docs/replays.md](../../../docs/replays.md).

## Entry points

- `oa/app/replay_index/director.hpp`: `director_view`, `battle_aim` and
  `director_opening`. The same rules for every game. `fight_weight` is how
  one fight outweighs another, and the index of a game uses it too.
- `oa/app/replay_index/pass.hpp`: `launch_index_pass` starts one hidden pass
  of this program. The caller names `--game` when the recording is not this
  program's own. A `.tkd` or `.cgr1` file is played by Kingdoms.
- `oa/app/replay_index/pump.hpp`: `pump_index` is the shelf's one pass at a
  time. The caller names the next row, the mod folder and the game.

## Rules

- Director is a pure function of the timeline and the moment on show.
- The pass runs at low priority, with a preferences file of its own, and
  writes the timeline only when the recording can be replayed.
