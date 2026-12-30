# Kingdoms extension table

The versioned table a library fills for Kingdoms alone: the options it honours and the War Room, handed over as one record. What an extension does at the start, in each frame and at the end of a run it registers in the shell's table, whose session hooks are the same for both games.

The public header is [`oa/kingdoms/app/extension.hpp`](../include/oa/kingdoms/app/extension.hpp), namespace `oa::kingdoms::app`, version `OA_KINGDOMS_EXTENSION_API_VERSION`. The War Room's record is `WarRoomHooks`, in [`war_room_hooks.hpp`](../include/oa/kingdoms/app/war_room_hooks.hpp). The game calls the hooks through [`hook_call.hpp`](../include/oa/kingdoms/app/hook_call.hpp). `oa-kingdoms-app` combines the extensions (`src/kingdoms/app/src/extensions.cpp`). An extension reaches the header by linking `oa-kingdoms-app-extension` (`oa::kingdoms::app::extension`), which publishes that include. The target adds no sources.

A library registers with [`oa_add_extension`](../../../../cmake/OaExtensions.cmake) and `GAME kingdoms`. `INIT` is `void <init>(oa::kingdoms::app::Extension* table)`. `SHELL_INIT` on that registration fills the shell table, which stays active for the process ([`oa/app/shell/extension.hpp`](../../../app/shell/include/oa/app/shell/extension.hpp)); the Kingdoms init runs only while Kingdoms is running. The library links `oa-kingdoms-app-extension` and does not link `oa-kingdoms-app`: the game links both, and linking the app from the extension would be a cycle.

## When each hook is called

The table's one hook, and the shell's session hooks in a run of Kingdoms:

| Hook | Called |
|---|---|
| `honours_option` | for each command-line option the Kingdoms start does not know itself, before anything opens. An option no extension honours is refused |
| `startup` | once, on a full installation, before the mods are listed and the window opens. `session_paths` gives the installation and player folders, the store of the game being played, content and services. An error ends the start with its message |
| `ready` | once, when the first screen stands |
| `frame` | in every frame: before the input is read, before the frame's step and after it is shown |
| `shutdown` | once, as the last step of a run that opened its first screen, with or without a window |
| `release_runtime` | once for each `startup`, also when the run ended with an error |

The Kingdoms demo plays without extensions. The hooks of the War Room's record, `Extension::war_room`:

| Hook | Called |
|---|---|
| `network_available` | when the player presses the War Room control. Without a true answer the player is asked whether to go on with no connection, and No stays on the connection screen |
| `enter` | when the War Room is entered, after that question. `taken` opens it. `refused` keeps the player on the connection screen and shows the reason |
| `pump` | every menu frame and while a launched battle loads, with the running clock in milliseconds |
| `dialogue` | while the War Room is on screen, each frame and at the player's input. The extension gives the dialogue it shows there ([`war_room_dialogue.hpp`](../../ui/screens/multiplayer/include/oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp)), which the game opens, draws and passes input to |
| `take_disconnect` | after the pump, to collect a lost connection's message for the game list or the battle room's chat |
| `take_launch` | while the player is in the War Room and no battle room is open, to collect a battle the War Room was told to launch. The game hosts or joins it in its own room |
| `launch_notice` | while the player is in the War Room, to collect the sentence shown when a launched battle's relay cannot be reached |
| `session_named` | when a scripted match decides whether the connection screen must open: true when the command line names a War Room session |
| `leave` | when the player goes back from the War Room to the connection screen, or the game ends there |
| `battle_started` | on every machine before a launched battle loads, with its settings and players. Only the host starts the score clock |
| `battle_scores` | on the host's machine, about once a minute while that battle is played, with the scores so far |
| `launch_ended` | when a battle the War Room launched is over or its room is left, with the scores it reports |
| `battle_left` | once after that, when the player has left the battle: at once, or when the page of scores is closed |

The [War Room extension](../../../boneyards/kingdoms/warroom/README.md), in builds with `OA_BONEYARDS` on, fills all of these but `ready`, `frame` and `release_runtime`. One extension at most may hand over a War Room. A second one stops the start with a message naming both.

With no extension registered, the War Room entry stays on the connection screen. The player is told "The War Room is not in this build." Nothing in such a build reads the network, so the question about the connection comes first. The start activates the list for the run ([../README.md](../README.md)).

The test `kingdoms-app-extension` checks the empty build, a test extension called only while the list is running, the order of `honours_option`, the refusal of a second War Room, and `session_paths`. `hook-calls` (`tools/check_hook_calls.py`) fails when the game calls one of these hooks nowhere. `kingdoms-app-war-room-entry-data` presses the War Room control in the running game, with and without a connection, and with a War Room that cannot open.
