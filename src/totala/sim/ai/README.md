# Computer player

The built-in computer player. It sorts a player's units into squads, runs
one task per squad, and chooses what a builder makes from the AI profile
and the match's strategic strengths. A seat that chose a brain does not
run this player. Match rules select any changes to the built-in player.

## Entry points

`oa/sim/ai.hpp` (namespace `oa::sim::ai`):

- `ComputerPlayers` is one match's computer players: the profile text, the
  build-list runs, the plan flag and each type's list.
- `computer_players_configure` stores the profile text and the build-list
  runs. `computer_players_initialize` prepares a placement record, and its
  eight draws, for every occupied seat except a mirrored remote one, in seat
  order, and gives a controller only to a computer seat. Commander placement
  draws those records before a commander's opening random value. The opening
  load pass draws them only when that placement did not, so a restored
  opening keyframe of a match that still owes them draws again. A later load
  pass keeps the records already prepared.
- `computer_profile_apply` applies `plan`, `weight` and `limit` lines.
  `computer_apply_weight` and `computer_apply_limit` apply one line.
- `computer_profile_lines` walks a profile with the shared line split
  (`oa/data/profile_lines.hpp`) and reports each line that has a word. This
  walk keeps 20 words. It does not apply the line. A `plan` line still
  decides which later lines the player applies. The words are valid only
  while the visit runs. See the grammar below.
- `computer_profile_line_lacks_number` tells apart a `weight` or `limit`
  line that names something and gives no number.
  `computer_profile_line_skipped` tells which of those the player skips.
  The game logs each such line once a run, as skipped or as applying as 0.
- `computer_player_tick_orders` runs one computer player's orders.
- `computer_player_refresh_strike_targets` updates only the selected members
  of a cohort strike. It neither recruits nor changes the native task deadline.
- `match_computer_players` returns the match's computer players, creating
  them on first use. `configure_match_computer_players` stores the profile,
  the runs and whether a campaign may build downloadable types.
  `prepare_match_computer_players` is the match's set-up point: whoever
  starts a match calls it once the seats and the profile are settled and
  before the first unit (the commanders' start, a skirmish's start, a
  mission's start, the load of a saved game), so every occupied seat's build
  grids take the first draws. A match none of these started draws them on its
  first tick. Creating a unit does not draw them.
- `computer_write_report` writes the weights report.

## State

`ComputerPlayers` is owned by the match. The profile text and the build-list
runs are copies. The plan flag starts matched and is kept from one profile
pass to the next.

## Invariants

- The tokenizer is the one `computer_profile_apply` uses. A line ends at
  `\n`. Words are separated by space, tab, `\r`, `\n`, `\v` or `\f`. `#`
  ends the line, even inside a word. A line keeps at most 20 words, and
  those words share 126 bytes.
- A `plan` matches when a word after `plan` is present and either the first
  of those words is `any` or one of them is the difficulty keyword. A later
  `any` counts for nothing. Lines before the first `plan` apply.
- A weight's factor is `static_cast<float>(std::strtod)` of the third word,
  or 0 when that word is missing. A limit's count is
  `static_cast<int32_t>(std::strtol)` base 10. `-1` is unlimited. A third
  word they read nothing from counts as 0 too, as in 3.1c.
- A weight or limit line whose third word gives no number, whose later word
  gives one, read the same way, and whose second word is no type's unit name
  is skipped. It writes a name with a space in it: `Limit ARM DECOM 4` in
  Core Contingency's `ai/Krogoth.txt` is ARMDECOM. 3.1c limits the whole
  category ARM to 0 there, and an Arm computer player builds only the types
  the profile names on their own. A line whose second word is a unit's name,
  such as `Weight ARMCA MP 0`, keeps 3.1c's reading.
- A builder's list comes from the configured runs: a count, then that many
  ids, from type 0. A type gets a list only when it is not type 0 and it is
  a builder. An id that is 0 or not below the type count is skipped. The
  list keeps `build_list_kept` plus one entries.
- Downloadable types are skipped when the campaign flag is set.
- With the Enhanced Mode feature `wide_strike_recruits`, a strike task
  admits at most 1,024 new members per dispatch, including the first member
  of an empty squad. The remaining source members keep their squads and
  existing orders until a later dispatch recruits them. Existing strike
  members and the native straggler-shedding order are unchanged. Without it
  the limit of 5,000 recruits plus an optional first member stays. This uses
  canonical membership and keeps no pending queue or extra saved state.
- With the Enhanced Mode feature `paced_cohort_targets`, each attacking
  land or naval strike is divided into at most eight spatial groups: four
  bands along the squad's larger horizontal extent and two along the
  smaller. Each group chooses from the current
  canonical enemy records, with the ordinary alliance, cloak, occupancy and
  water filters and positive live health. A target's squared whole-world
  distance, plus one, is multiplied by one plus the number of earlier groups
  assigned to it. Nearby alternatives can therefore receive separate groups.
  Equal weighted distances choose the lower unit slot. A dispatched member keeps
  that group's target unless its squared distance exceeds the nearest already
  selected front's by more than 25% (`4 * own > 5 * nearest`). Equal nearest
  fronts choose the lower unit slot; the exact threshold keeps the group target.
  This lets a member at a group's edge use a closer front without another enemy
  search. The three member walks, at most eight enemy walks and at most eight
  selected-front comparisons per dispatched member use bounded local arrays,
  no new random draws and no retained target handles. A masked refresh still
  commands only its selected sources. Attack callbacks remain in unit-slot order.
  A call starts at most 256 chases for members that have none; the match's
  cohort refresh orders the rest a few ticks later. With
  `dispatch_cohort_retention` as well, a group whose verified majority already
  chases one target keeps it at the strike's periodic dispatch while it costs
  within 12.5% of the best. Without these features the strike keeps the
  whole-squad nearest-enemy command.
- A pick whose unit name holds `MAKENUKE` or `MAKEANTI` is a round for the
  builder's first weapon. The structures task queues it with `order_factory`,
  and so does the construction task, which places no site for it: the match
  stockpiles the round. In 3.1c the construction task places such a pick as a
  unit of the round's type, which has no MaxDamage to read its health by.

## Tests

`ai-computer-player` builds and scores with the fixture profiles.
`computer_profile_lines` is checked by `sim-brains-profile`, including one
pass over every installed `ai/*.txt` file.

## Limitations

The line walk does not apply weights or limits, and it does not repeat a
downloadable type's own lines. The built-in player does both. The strategic
strengths belong to the match: this module reads them and does not refresh
them.

The wide recruitment bound can take more strike dispatches to gather a very
large army. It does not cap the existing squad's attack commands when a
target changes, or the cost of examining and shedding its stragglers.

Spatial attack groups do not test ground reachability or line of fire, and
retain the strike search's existing visibility policy. Their target choices
do not guarantee a route or a firing position. Recruitment and the ordinary
300-tick strike deadline remain unchanged.

