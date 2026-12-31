# Team Start Positions

<!-- BEGIN GENERATED: facts -->
| Fact | Value |
| --- | --- |
| Hack id | `setup.team-start-positions` |
| Games | Total Annihilation and Kingdoms |
| Area | Game Setup (`setup`) |
| Scope | sim: part of the profile hash; every machine must agree |
| Runs on | The host's machine. |
| Parameters | 1 |
| Status | implemented |
<!-- END GENERATED: facts -->

## Description

Each team takes every *n*-th of the map's start positions, *n* being the number of teams, instead
of players taking positions one after another in slot order (or in a shuffled order) as in 3.1c.
On a map whose start positions alternate between its sides, that puts team-mates on the same side.
On a map that places units for the neutral player, computer players that are alone on their team
start after everyone else.

![Minimap of Acid Foursome at the start of a four-player network game with fixed positions, Alpha and Bravo on team 1 and Charlie and Delta on team 2; the map's positions run top left, bottom right, top right, bottom left. Off, slot order puts Bravo in the bottom right corner, far from Alpha; on, team 1 takes positions 1 and 3, the two top corners, and team 2 the bottom ones](images/setup.team-start-positions.png)

![Kingdoms, the small map of Abnar's Terrace as a skirmish with fixed starts begins; blue and red are team 1, white and green team 2. Left, Kingdoms 4.0BB: blue starts bottom left and red top right, far apart. Right, Open Annihilation with the hack on: blue and red both start on the west side, white and green on the east](images/setup.team-start-positions-kingdoms.png)

*Kingdoms, blue and red on team 1 and white and green on team 2, with random starts off. 4.0BB gives the starts out in seat order, which splits both teams; the hack puts each team on its own side of the map.*

## Configuration example

```yaml
hacks:
  setup.team-start-positions: true
```

The shorthand sets `mode`; `base` keeps 3.1c's assignment while the hack is listed:

```yaml
hacks:
  setup.team-start-positions: team-adjacent   # team-mates start together
```

## Details

### Behaviour

The host works out every player's start position when the game starts, and sends each machine its
position as 3.1c does. With `mode: team-adjacent` the host replaces both of 3.1c's branches, fixed
and random start positions, with this rule:

1. **Teams.** Only seated players that are not watching count. When every counted player is on a
   team (team numbers 0 to 4), each player's team is its team number. Otherwise the players are
   grouped by their alliances: players linked by alliances, directly or through others, form one
   team.
2. **Team-mates together.** When some team has more than one player, team *t* starts at position
   *t* - 1 and its players take every *n*-th position from there, *n* being the number of teams.
   Players are placed in slot order with fixed positions, and in a shuffled order with random
   positions. A position that is already taken, or one past the last slot, is replaced in a second
   pass by the lowest free position.
3. **No teams.** When no team has two players, the players take positions one after another, in
   slot order or shuffled, as in 3.1c.
4. **Neutral-unit maps.** On a map that places units for the neutral player (see
   [setup.map-scripted-units](setup.map-scripted-units.md)), computer players run by the host's
   machine that are alone on their team are placed after the others; when there are more than two
   teams, one fewer team then spreads the positions. Last, the computer player with the highest
   position swaps with the human holding the highest one when the human's position is higher, so a
   computer player takes the last position.

With random positions the shuffle draws from the game's random numbers, and 3.1c's own coin flip is
still drawn once, so the random sequence stays in step with a 3.1c host.

`mode: base` keeps 3.1c's assignment: with fixed positions each counted player takes the next
position in slot order, and with random positions the order is shuffled.

### In a network game

Only the host's machine works the positions out; the other machines receive their positions in the
start records, whose format is unchanged. The hack is part of the profile hash, so every machine
agrees that it is on.

### In Kingdoms

The same rule places the players of a skirmish and of a network game. A map may have no more starts
than it has players, so a player whose turn falls past the number of players takes the lowest start
still free. Computer players are not moved to the end of the order. 4.0BB gives the starts out in
seat order, or shuffled when the room asks for random starts.

### Interactions

- [teams.team-number-alliances](teams.team-number-alliances.md): the team numbers it carries decide
  the teams here, and its in-game `+autoteam` command deals alliances by the start positions this
  hack worked out, so that command needs `mode: team-adjacent`.
- [setup.map-scripted-units](setup.map-scripted-units.md): decides whether the map places units for
  the neutral player.

### Implementation notes

- The rule itself is `team_rules::team_start_positions` in
  `src/ui/team-rules/src/team_rules.cpp`
  (`src/ui/team-rules/include/oa/ui/team_rules.hpp`), which works
  over a plain view of the ten slots so that the battle room and the network match share it.
- The host's start barrier, `barrier_step` in `src/totala/netgame/match/src/net_match.cpp`, calls it when
  `MatchRules::setup.team_start_positions.mode` is `team_adjacent`; `net_match_bind_rules` binds
  the rules and whether the map places neutral units (`src/totala/app/netgame/runtime_net.cpp`).
- In Kingdoms `choose_starts` in `src/kingdoms/app/src/match_load.cpp` asks the same rule, for the
  skirmish's placement (`src/kingdoms/sim/scenario/src/map_script.cpp`) and the host's start records
  (`src/kingdoms/netgame/records/src/delivery.cpp`).
- Tests: `ui-team-rules` (`test_start_positions`, `test_neutral_maps`) and
  `net-match-rules` (`start_positions_keep_team_mates_together`,
  `start_positions_put_computers_last_on_neutral_maps`).
- Limits: in Total Annihilation the hack applies to network games only; a skirmish keeps 3.1c's start positions. The
  engine takes no start order from outside the game, so the teams and alliances in the battle room
  are the first source of the order.

## Full configuration schema

<!-- BEGIN GENERATED: schema -->
Hack id `setup.team-start-positions`, written under the profile's `hacks` block.

| Write | Means |
| --- | --- |
| `setup.team-start-positions: true` | On, every parameter at its default. |
| `setup.team-start-positions: {mode: team-adjacent}` | On, the parameters named set and the rest at their defaults. |
| `setup.team-start-positions: {preset: baseline}` | On, starting from a preset; parameters named beside `preset` replace its values. |
| `setup.team-start-positions: team-adjacent` | On, the shorthand: a bare value sets `mode`. |
| `setup.team-start-positions: false` | Off, the same as leaving it out: 3.1c behaviour. |

### Parameters

| Parameter | Type | Unit | Allowed | Length | Baseline (3.1c) | Default | Adjustable | Scope | Overridden by |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `mode` | `enum` | - | `base`, `team-adjacent` | - | `base` | `team-adjacent` | `fixed` | `sim` | - |

Adjustable: `fixed`: only the profile sets it.

### Presets

| Preset | Values |
| --- | --- |
| `baseline` | `{mode: base}` |

`baseline` sets every parameter to its 3.1c value: the hack is on and plays as 3.1c.

### Shorthand

The hack has one parameter, so a bare value sets `mode`: `setup.team-start-positions: team-adjacent` is `setup.team-start-positions: {mode: team-adjacent}`.

### Every parameter at its default

```yaml
hacks:
  setup.team-start-positions:
    mode: team-adjacent
```
<!-- END GENERATED: schema -->
