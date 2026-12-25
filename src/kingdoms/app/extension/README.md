# Kingdoms extension table

The versioned table a Kingdoms build fills while Kingdoms is running: its options and folders, the War Room and its session, a lobby launch, a battle hand-over and an end-of-game report.

The public header is [`oa/kingdoms/app/extension.hpp`](../include/oa/kingdoms/app/extension.hpp), namespace `oa::kingdoms::app`, version `OA_KINGDOMS_EXTENSION_API_VERSION`. The game calls the hooks through [`hook_call.hpp`](../include/oa/kingdoms/app/hook_call.hpp). `oa-kingdoms-app` compiles the table (`src/kingdoms/app/src/extensions.cpp`). An extension reaches the header by linking `oa-kingdoms-app-extension` (`oa::kingdoms::app::extension`), which publishes that include. The target adds no sources.

A library registers with [`oa_add_extension`](../../../../cmake/OaExtensions.cmake) and `GAME kingdoms`. `INIT` is `void <init>(oa::kingdoms::app::Extension* table)`. `SHELL_INIT` on that registration fills the shell table, which stays active for the process; the Kingdoms init runs only while Kingdoms is running. The library links `oa-kingdoms-app-extension` and does not link `oa-kingdoms-app`: the game links both, and linking the app from the extension would be a cycle.

## When each hook is called

| Hook | Called |
|---|---|
| `honours_option` | for each command-line option the Kingdoms start does not know itself, before anything opens. An option no extension honours is refused |
| `run_paths` | once, on a full installation, before the main menu, with the installation and player folders. An error ends the start with its message |
| `network_available` | when the player presses the War Room control. Without a true answer the player is asked whether to go on with no connection, and No stays on the connection screen |
| `online_entry` | when the War Room is entered, after that question. `taken` opens it. `refused` keeps the player on the connection screen and shows the reason |
| `online_pump` | every menu frame, with the running clock in milliseconds |
| `online_dialogue` | while the War Room is on screen, each frame and at the player's input. The extension gives the dialogue it shows there ([`war_room_dialogue.hpp`](../../ui/screens/multiplayer/include/oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp)), which the game opens, draws and passes input to |
| `take_war_room_disconnect` | after the pump, to collect a lost connection's message for the game list or the battle room's chat |
| `online_leave` | when the player goes back from the War Room to the connection screen, or the game ends there |
| `shutdown` | once, as the Kingdoms session ends |
| `lobby_launch` | when a lobby is launched |
| `battle_handover` | when a battle is handed over |
| `end_of_game_report` | when a game ends |
| `war_room_battle_started` | on every machine before a launched battle loads, with its settings and players. Only the host starts the score clock |
| `war_room_battle_scores` | on the host's machine, about once a minute while that battle is played, with the scores so far |
| `war_room_launch_ended` | when a battle the War Room launched is over or its room is left, with the scores it reports |
| `war_room_battle_left` | once after that, when the player has left the battle: at once, or when the page of scores is closed |

The [War Room extension](../../../boneyards/kingdoms/warroom/README.md), in builds with `OA_BONEYARDS` on, fills all of these but `lobby_launch`, `battle_handover` and `end_of_game_report`.

With no extension registered, the War Room entry stays on the connection screen. The player is told "The War Room is not in this build." Nothing in such a build reads the network, so the question about the connection comes first. The start activates the table for the menu run ([../README.md](../README.md)).

The test `kingdoms-app-extension` checks the empty build, a test extension called only while the list is running, and the order the hooks are combined. `kingdoms-app-war-room-entry-data` presses the War Room control in the running game, with and without a connection, and with a War Room that cannot open.
