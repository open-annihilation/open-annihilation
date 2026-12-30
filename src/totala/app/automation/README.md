# src/totala/app/automation

Total Annihilation as the automation endpoint
([src/app/automation](../../../app/automation/README.md)) serves it:
`oa-game`'s extension `oa-app-automation`, which the engine builds and
registers in every build, after network play's. It takes the endpoint's
options and those of the status lines, reads the game the endpoint reports,
and learns the events it sends.

## The game's table

`TotalaGame` (`totala_game.cpp`) fills the endpoint's table
(`ServedGameHooks`) from the check host (`check_host.hpp`), the automation
host (`automation_host.hpp`), which gives the running match's world and its
digest, and the multiplayer screens' own lobby (`multiplayer_lobby()`), and
reaches no `Runtime` member and nothing of network play's extension. The
extension never changes the simulation: it leaves null the hooks that could
take over a simulation step, resources, a departing player or a
close request, and the one that tells the session's kind. Nothing of it
goes to other machines, and it has no request that reads or writes files,
starts programs or reaches the network.

## The shared core

`oa-app-automation-core` holds what the endpoint and the MCP server
([src/totala/app/mcp](../mcp/README.md)) share of Total Annihilation: the
control listing, the screens' names, and the
events learned by comparing what the game holds from frame to frame. It
links `oa-app-automation-endpoint`, whose input pushing and frame limits the
MCP server uses too. A `--fark` answer is still the handler's, and gains
nothing but `screen`'s `hovered`.

`screen_name` (`screen.cpp`) is the name both give a screen. The MCP server
reads the listing through `screen_object` and `tree_object` (`view.cpp`),
and clicks a control at the centre `control_centre` gives. `chord_events`
and `action_events` (`chords.cpp`) turn a chord or an action id into key
events. An action uses the first key the action registry gives it. A mouse,
wheel or pad binding is refused. When the registry gives no chord, the five
chords `input`'s `action` uses stand in: `order.attack` A, `order.stop` S,
`select.builders` Ctrl+B, `select.all` Ctrl+A, `select.commander` Ctrl+C.
That is the registry's default, not the keys a player has laid out.
`DriveInput` (in `input.cpp`) pushes those events on its own hold, beside
the endpoint's, so `--mcp` and `--fark` do not share a pending request.
`ShotBuffer` (`shots.cpp`) encodes a presented or composed frame as a PNG,
whole or a region, scaled by an integer percent or limited by a width.
None of the tree, the chords or a picture is written into a `--fark` answer.

## Sources

| File | Holds |
|---|---|
| `extension.cpp` | the hooks and `oa_extension_init_automation` |
| `options.cpp` | `--fark`, `--fark-address`, `--fark-file`, `--status-stdout`, `--status-file` and `--quit-after-game`, their checks, the options a run with the endpoint refuses |
| `status.cpp` | the events Total Annihilation sends to the status lines (`oa-app-automation-status`) |
| `controls.cpp` | Total Annihilation's controls: the automation host's controls, the multiplayer screens' from their panel with Open Annihilation's own screens over them, the windows extensions show, and a screen package's windows when it reports any (`oa-app-automation-core`) |
| `screen.cpp` | the name both servers give a screen (`include/oa/app/automation/screen.hpp`) |
| `view.cpp` | the screen object, the control tree as JSON, and the point a named control is clicked at (`include/oa/app/automation/view.hpp`) |
| `input.cpp` | `DriveInput`, the MCP server's own hold (`oa-app-automation-core`) |
| `chords.cpp` | a chord or an action id as key events (`include/oa/app/automation/chords.hpp`) |
| `shots.cpp` | a PNG of a presented or composed frame, for the MCP server (`include/oa/app/automation/shots.hpp`) |
| `reports.cpp` | what `match` and `room` answer, from a match's world and the lobby (`oa-app-automation-reports`) |
| `events.cpp` | the watch that learns a Total Annihilation match's and battle room's events (`oa-app-automation-core`) |
| `totala_game.cpp` | Total Annihilation as the endpoint serves it: its table, `match` and `room`, and the events of a frame, a load and a match's end (`oa-app-automation`) |

## Tests

The checks of the endpoint in a running game are listed in
[src/app/automation](../../../app/automation/README.md#tests).

- `automation-options` parses `--fark`, `--fark-address` and `--fark-file`
  through `oa-game`'s command line, with the addresses and combinations it
  refuses and the engine options a run with the endpoint cannot be used
  with, and checks the token. It also parses `--status-stdout`,
  `--status-file` and `--quit-after-game`, which need no `--fark` and do
  not mark the run remoted.
- `automation-status` checks the status lines: hello, one screen line and
  one exit line, each flushed, and a game that ended, whose `game_over`
  line sits between hello and an exit of 0. It also checks a player who
  left, a lost connection, and the same line written to a file.
- `automation-reports` writes the `match` and `room` answers and runs the
  event watch over a match world and a lobby it builds: every member, the
  outcome and winner, a player's name that is not UTF-8 given as the marker
  and its base64, each kind of event as what it follows changes, only
  the kinds wanted, and the game's bytes unchanged by any of it. It also
  checks how a match ended for each seat: two players, a team, a player
  who left, and a draw. `game_over` keeps this
  machine's own winner. The ended `match` line carries the shared winner.
  Neither line carries a digest of the match.
- `automation-tree` checks each control's parent (an extension's window, a
  screen package's window, a dialog, the screen package) and the tree: an
  extension's window as a root, a dialog and a package's window grouped
  under the screen, and the control under the pointer where a dialog covers
  the screen.
- `automation-chords` checks a tap of A, Ctrl+A, a press that stays down,
  a chord and a repeat that cannot be pressed, `order.attack` and
  `select.all` from the registry's defaults, a mouse binding refused, and
  an unknown action.
