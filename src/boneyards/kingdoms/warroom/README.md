# Kingdoms War Room

The Kingdoms War Room extension opens and drives the player's online session from the multiplayer connection screen.

Target `oa-boneyards-kingdoms-warroom`, header `oa/boneyards/kingdoms_warroom.hpp`, namespace `oa::boneyards::kingdoms_warroom`.

## What the player sees

- When built with `OA_BONEYARDS` on, selecting the War Room control on Kingdoms' multiplayer connection screen opens the War Room's first console (`byupdateconsole`) and starts a session on the shared Rover client with the Kingdoms profile (yard master port 9120 and the `HousesManager` service).
- Without a network connection, the player is first asked whether to go on. Yes opens the War Room and No stays on the connection screen. The check is the one Total Annihilation's Enter Boneyards makes.
- If the War Room cannot start, the player stays on the connection screen and reads why. The control can be pressed again.
- Each frame pumps the session so login progress, dossier replies and logout confirmations are delivered while the War Room is open. Waits are measured on the game's clock, not in frames.
- Leaving the War Room (pressing Escape or Cancel back to the connection screen, or closing multiplayer) sends logout when logged in and shuts the session down cleanly.
- When built with `OA_BONEYARDS` off, no extension fills the War Room entry hook, so the connection screen stays open and tells the player "The War Room is not in this build."

## Entry points

- `oa_extension_init_kingdoms_warroom` (`GAME kingdoms`): fills `oa::kingdoms::app::Extension` (`honours_option`, `run_paths`, `network_available`, `online_entry`, `online_pump`, `online_leave`, `shutdown`).
- `oa_extension_init_kingdoms_warroom_shell` (`SHELL_INIT`): reads `--boneyards-replay` and `--boneyards-server` on the shell table and leaves them for Total Annihilation's extension to take.
- `WarRoomSession`: owns the session lifecycle (`configure`, `open`, `login`, `pump`, `leave`, `shutdown`).

## Options

- `--boneyards-server` names a server list file, or the yard master's host. The host may be followed by `:9120`, the port Kingdoms' Rover dials. Any other port is refused, Total Annihilation's 9110 among them, so a command line that may start either game names the host alone.
- `--boneyards-replay` names a Rover replay file that answers in place of the server, for offline checks.
- Either option is checked as Kingdoms starts. One that cannot be used ends the start with the reason.

## Tests

- `boneyards-kingdoms-warroom`: exercises `WarRoomSession` and both extension tables over a recorded Rover replay (login, dossier, pump, the three-second sector wait, leave with logout confirmation and shutdown), the server's port, bad options, the network check, and a client that cannot be loaded, attached or started.
- `native-kingdoms-warroom-entry`: starts `open-annihilation --game kingdoms --headless-check --skip-intro --mute --boneyards-replay ...`, opens the connection screen, presses the War Room control, verifies the Kingdoms session opens and logs in from the replay with `byupdateconsole` shown, and leaves to verify the session closes with the replay's logout request received. A replay file that does not exist must end the start.

## Known limitations

- Only the session lifecycle and first console entry are active here. The interactive login console, chat rooms, battles, houses, profiles and Darien Crusades screens follow in their own modules.
