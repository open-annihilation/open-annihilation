# War Room battles

The War Room's battles window and the dialogues it opens: hosting a battle,
hosting one in the Darien Crusades, a battle that is forming, its password, and a battle in progress.

Target `oa-boneyards-kingdoms-ui-screens-by-battles`, header
`oa/boneyards/kingdoms_ui_screens_by_battles.hpp`, namespace
`oa::boneyards::kingdoms_ui_screens_by_battles`.

## What the player sees

- The battles window lists every battle of the gathering in one list: those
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
  `rank_pictures`. A score the service has yet to report reads `-1`. Under
  one minute the time reads as much of "Game Time: Not Available" as fits
  the time label.
- The host panel offers For Fun, Duel, Winner Takes All and Clash of
  Nations, and each type allows its own numbers of players. A name and a
  password hold 63 characters.
- In the Darien Crusades the host panel is their own: a name, a password and
  two or four players. The battle's type is always the Crusades', and with The
  Iron Plague the panel also has the Creon box, ticked.
- A refused battle shows the service's reason: the shared
  `launch_message` texts, with Kingdoms' own wording for the few that
  differ.
- The forming panel is the page `Boneyards/Templates/gameform.htm`, and in the
  Crusades' war room `MGgameform.htm`, which also shows the battle's name.
- The battles window is the Battles tab of the War Room console. A second click
  on a row opens the battle: the forming dialogue, or the battle in progress.
  Okay in the forming dialogue joins, and asks for the password of a locked
  battle first. The password is shown as asterisks. The console can hold a join
  back until the player has a [side](../by-war/README.md).
- The battles are those of the gathering the player is in. The service takes
  the gathering's number where its requests have an area. Entering another
  gathering leaves the old one's battles and asks for the new one's.
- A battle the locator found can be in another area. It opens on the same
  dialogues without joining the list, and joining it sends its own area. Join
  Battle on its menu asks for the password at once.
- The host dialogue asks for a name and says "You must enter a game name"
  without one. Escape closes the dialogue in front.

## How it is put together

- `BattleDialogues` is the one `WarRoomDialogue`
  ([`war_room_dialogue.hpp`](../../../../../kingdoms/ui/screens/multiplayer/include/oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp))
  of all six panels. Kingdoms' multiplayer screens load the installed
  panels, and run their lists, entries, buttons and keys with the game's GUI
  toolkit. `BattleDialogues` gives them the rows and answers the presses.
- `battle_list_rules()` gives the shared `BattleList` Kingdoms' types and
  window rules; `host_rules()` gives the shared `GameSetupPanel` its types
  and on-death codes, and `meta_host_rules()` those of the Crusades, whose
  request names the players and nothing else the panel does not ask.
- `battle_row_view`, `forming_view`, `progress_view` and `rank_pictures`
  give what each panel shows for a battle record.
- `progress_show_rank` puts a player's rank, from the player's profile, on
  the row that names the player.
- The [War Room session](../../../warroom/README.md) owns the dialogues and hands
  them the service's battle events. The [console](../by-war/README.md) shows
  the window and passes it its presses.

## Tests

- `boneyards-kingdoms-ui-screens-by-battles` checks rows, the forming and
  in-progress panels, its eight player lines and the rank pictures against
  stored cases, the shared list's order, panel swap and removal, and the
  shared host panel's type choices and host requests.
- `boneyards-kingdoms-warroom-battles` runs the dialogues over a Rover
  replay and checks the requests as the service receives them.
- `kingdoms-warroom-battles-data`, with its `marks` and `lists` parts, plays
  them in the running game, and `native-kingdoms-warroom-entry` in the
  installed program. `native-kingdoms-warroom-crusades` hosts a battle from
  the Crusades' war room and checks its request, and opens one that is forming
  there.

## Known limitations

- The launch itself is in [its own module](../../../launch/README.md), and the
  battle room is the Kingdoms application's.
- A battle hosted in the Crusades is asked for in the gathering the player is in,
  not in the territory chosen on the map.
- In the Crusades the host's rank picture comes from the battle's own record.
