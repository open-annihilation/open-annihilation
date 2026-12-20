# War Room battles: the shared battle data and its formatters

Kingdoms' rules for the shared battle list and host panel, and what the
battle rows, the forming panel, the battle in progress panel and the rank
strip show.

Target `oa-boneyards-kingdoms-ui-screens-by-battles`, header
`oa/boneyards/kingdoms_ui_screens_by_battles.hpp`, namespace
`oa::boneyards::kingdoms_ui_screens_by_battles`.

## What the player sees

- The battles window lists every battle of the area in one list: those
  forming first, the latest reported foremost, then those in progress. A
  row shows the battle's name and an icon. In the Darien Crusades the icon
  also tells a battle for two from one for four, and the name takes the
  host's side's colour. A battle for Creon's race is grey without the Iron
  Plague.
- The forming panel shows the battle's name, type, what a monarch's death
  does, the number of players reported in it once there are any, the host,
  and "Required" for a locked battle.
- The battle in progress panel shows the time, the name, and each player's
  name, kills and losses in eight rows, with the rank pictures named by
  `rank_pictures`.
- The host panel offers For Fun, Duel, Winner Takes All and Clash of
  Nations, and each type allows its own numbers of players. A name and a
  password hold 63 characters.
- A refused battle shows the service's reason: the shared
  `launch_message` texts, with Kingdoms' own wording for the few that
  differ.

## How it is put together

- `battle_list_rules()` gives the shared `BattleList` Kingdoms' types and
  window rules; `host_rules()` gives the shared `GameSetupPanel` its types
  and on-death codes.
- `battle_row_view`, `forming_view`, `progress_view` and `rank_pictures`
  give what each panel shows for a battle record.
- `progress_show_rank` puts a player's rank, from the player's profile, on
  the row that names the player.
- The War Room session (`src/boneyards/kingdoms/warroom`) keeps the shared
  list with these rules, binds the service's battle events to it and keeps
  the launch refusal's text from `launch_refusal_text` beside its result. The
  row, forming, in-progress and rank formatters are for the dialogues that
  draw the panels, which are built on the Kingdoms GUI toolkit separately.

## Tests

- `boneyards-kingdoms-ui-screens-by-battles` checks rows, the forming and
  in-progress panels, its eight player lines and the rank pictures against
  recorded cases, the shared list's order, panel swap and removal, and the
  shared host panel's type choices and host requests.
- `boneyards-kingdoms-warroom-battles` runs the War Room session over a
  Rover replay and checks the requests as the service receives them.
