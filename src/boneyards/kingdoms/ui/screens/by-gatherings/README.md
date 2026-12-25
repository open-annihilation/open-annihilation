# War Room gatherings, the locator and Quick Play

The dialogues the [war console](../by-war/README.md) opens: creating and viewing a gathering, entering one with a password, finding a player or a battle, and Quick Play.

Target `oa-boneyards-kingdoms-ui-screens-by-gatherings`, header `oa/boneyards/kingdoms_ui_screens_by_gatherings.hpp`, namespace `oa::boneyards::kingdoms_ui_screens_by_gatherings`.

## Entry points

`Gatherings` is a `WarRoomDialogue` ([`war_room_dialogue.hpp`](../../../../../kingdoms/ui/screens/multiplayer/include/oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp)) and holds behaviour only. Kingdoms' multiplayer screens load the installed panels, draw them and take the player's input. The war console calls `begin` when it opens, then `create`, `view`, `ask_password`, `locate` or `quick_play` for the dialogue the player asks for, `pump` each frame, and `end` when it closes.

| Screen | Installed file | Opened by |
|---|---|---|
| `bygatheringcreatedialogue` | the same | Create a Gathering |
| `byviewgatheringdialogue` | the same, with `Boneyards/Templates/gathering.htm` | View Gathering in a gathering's menu |
| `oa_by_gathering_password` | `entergamepassword` | entering a gathering that needs a password |
| `bylocatordialogue` | the same | Find Player/Game, on the console's locator window |
| `oa_by_quickplay`, `oa_by_quickplay_searching` | `bybattlehostdialogue` | Quick Play, for Admin and Beta Tester accounts |
| `oa_by_quickplay_map` | `choosemap` | Favourite map, on the Quick Play card |

The rows of the locator window (`bywarfinderwindow`) are this module's list. A person's name follows their rank's picture and a battle's name its own, as in the console's lists. The window itself stands on the console, which opens the menu `quick_access` gives a found person's or battle's name. `find_named` looks for the battle a found person is in.

## State and invariants

- The console keeps the chat and the gatherings. `GatheringHost` lends its chat, which makes a gathering, and goes to one the player chose.
- `set_gathering_rules` sets the shared chat's Kingdoms rules: gatherings are made in area 0x1001, with a name and a password of 63 characters.
- The shared [locator and Quick Play models](../../../../screens/README.md) hold the search and the card.
- The card's players and On Monarch's Death go out as `players` and `on_death`, with the numbers a hosted battle sends: 1 player for three or more, 1 for a death that ends the battle and 2 for one that does not.
- The favourite map is the session's own. Any map sends none.
- The locator window's menus go with its rows: a new search forgets them.
- A list's `revision` changes with its rows, so the screens fill it again only then.
- A password keeps the letters typed. The screens draw asterisks for it.
- The gathering's page is drawn by the profiles' `ProfilePage`.
- `OA_BONEYARDS_QUICKPLAY_RELEASED` opens Quick Play to every account. Without it other accounts read "Quick Play (Coming Soon)".

## Tests

- `boneyards-kingdoms-ui-screens-by-gatherings`: refusals, late answers and limits, on a scripted service.
- `boneyards-kingdoms-ui-screens-by-gatherings-rules`: what a game sets on the shared chat, locator and release rules, and their standard behaviour.
- `kingdoms-ui-screens-by-gatherings-navigation-data`: every control, on the game's multiplayer screens under a Rover replay, with recorded cases for when Okay is raised.
- `native-kingdoms-warroom-gatherings`: the same screens in the running game.

## Limitations

- An offered battle is declined.
- The favourite map is not kept from one visit to the next.
