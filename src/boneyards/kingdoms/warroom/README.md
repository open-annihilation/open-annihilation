# Kingdoms War Room

The Kingdoms War Room extension opens and drives the player's online session from the multiplayer connection screen.

Target `oa-boneyards-kingdoms-warroom`, header `oa/boneyards/kingdoms_warroom.hpp`, namespace `oa::boneyards::kingdoms_warroom`.

## What the player sees

- When built with `OA_BONEYARDS` on, selecting the War Room control on Kingdoms' multiplayer connection screen opens the War Room's first console (`byupdateconsole`) and starts a session on the shared Rover client with the Kingdoms profile (yard master port 9120 and the `HousesManager` service).
- Without a network connection, the player is first asked whether to go on. Yes opens the War Room and No stays on the connection screen. The check is the one Total Annihilation's Enter Boneyards makes.
- If the War Room cannot start, the player stays on the connection screen and reads why. The control can be pressed again.
- The update console plays its placeholder pass and opens the login console ([`by-shell`](../ui/screens/by-shell/README.md)). The player types a name and a password and presses Okay; nothing is sent before that. A refused password is told in the login console's list and can be tried again. When the dossier comes, the War Room console takes the login console's place. Cancel or Escape on either console leaves the War Room.
- The name and BetaLoginUX (0 or 1) of the last login are kept with what else the Boneyards remember (`warroom.conf`, below); the next login console fills the name in.
- Each frame pumps the session so login progress, dossier replies and logout confirmations are delivered while the War Room is open. Waits are measured on the game's clock, not in frames.
- On open, the Darien territory map is loaded from the installation; the Crusades service is asked for nothing. `enter_crusades` enters the Crusades and, once the entry is confirmed, asks for the overview; a refused entry asks for nothing, and the player's notice stands in the session's status. `leave_crusades` leaves them and keeps the War Room open. `select_territory` and `request_territory` ask for a territory's status, history, map information or recon. The answers refresh the held map while the session pumps, and owner letters repaint it. The Crusades button of the War Room console opens the [meta console](../ui/screens/by-meta/README.md), which `dialogue` then shows. The meta console's Crusades Room, or a territory's Go to Battles, reopens the War Room console on the Crusades' panels in the territory's chat area, and its Public War Room reopens it on the public ones. What the Boneyards remember between sessions (the last war entered, the territory selected or entered last, whether the selected territory stays lit, the help boxes read, whether the player has been told of the Crusades, and whether the Crusades' leave box is shown) is kept in `warroom.conf` in the player's folder, through `boneyards_value` and `store_boneyards_value`.
- The first War Room console a player opens tells them of the Crusades in a box, once.
- Viewing a player's profile, editing one's own and changing the registration open over the War Room ([`by-profile`](../ui/screens/by-profile/README.md)). Leaving closes them.
- The console's Battles tab shows the area's battles ([`by-battles`](../ui/screens/by-battles/README.md)): the list, hosting, joining, a locked battle's password and a battle in progress. A profile opens over them.
- Leaving the War Room (pressing Escape or Cancel back to the connection screen, or closing multiplayer) sends logout when logged in and shuts the session down cleanly.
- When built with `OA_BONEYARDS` off, no extension fills the War Room entry hook, so the connection screen stays open and tells the player "The War Room is not in this build."

## Entry points

- `oa_extension_init_kingdoms_warroom` (`GAME kingdoms`): fills `oa::kingdoms::app::Extension` (`honours_option`, `run_paths`, `network_available`, `online_entry`, `online_pump`, `online_dialogue`, `online_leave`, `shutdown`).
- `oa_extension_init_kingdoms_warroom_shell` (`SHELL_INIT`): reads `--boneyards-replay` and `--boneyards-server` on the shell table and leaves them for Total Annihilation's extension to take.
- `WarRoomSession`: owns the session lifecycle (`configure`, `open`, `login`, `pump`, `leave`, `shutdown`), and the [War Room console](../ui/screens/by-war/README.md), which opens when the dossier arrives and receives the areas, gatherings, members, lines and alerts the client reports. It also owns the [battles](../ui/screens/by-battles/README.md), listed from the dossier on and shown in the console's Battles tab, and the profile dialogues (`profiles`): a console opens them with `profiles().view(user_id)`, as the War Room console's menu does, and `profiles().edit()`. The console opens the [gathering, locator and Quick Play dialogues](../ui/screens/by-gatherings/README.md), which the session keeps for it. `dialogue` puts the update and login consoles in front, then the profiles over the gathering dialogues, those over the battles and all of them over the console, in `FrontDialogue`s: the one dialogue the game's multiplayer screens show.

## Options

- `--boneyards-server` names a server list file, or the yard master's host. The host may be followed by `:9120`, the port Kingdoms' Rover dials. Any other port is refused, Total Annihilation's 9110 among them, so a command line that may start either game names the host alone.
- `--boneyards-replay` names a Rover replay file that answers in place of the server, for offline checks.
- Either option is checked as Kingdoms starts. One that cannot be used ends the start with the reason.

## Tests

- `boneyards-kingdoms-warroom`: exercises `WarRoomSession` and both extension tables over a recorded Rover replay (the update and login consoles in front, the typed login, a refused password tried again, the kept name and BetaLoginUX, login, dossier, pump, the three-second sector wait, leave with logout confirmation and shutdown), the server's port, bad options, the network check, and a client that cannot be loaded, attached or started. It also loads a made-up territory install and checks that replayed answers and owner letters refresh the held map live, what each result of the Crusades' entry confirmation tells the player and asks for, and a war's end followed by its replay through the game's hooks.
- `kingdoms-warroom-profiles-data`: plays the running game without a window over a recorded session: a profile's page on the screen, the changes the server receives, the sentences the player reads, a password shown as asterisks, and the question a house member is asked.
- `boneyards-kingdoms-warroom-battles`: the battle dialogues over a recorded Rover session, with the requests as the service receives them.
- `kingdoms-warroom-battles-data`, `kingdoms-warroom-battles-marks-data` and `kingdoms-warroom-battles-lists-data`: play the running game without a window over recorded battles. The first checks the requests of hosting and joining, and the refusal. The second checks the password's asterisks on the screen. The third checks the battle in progress with its rank pictures, and a list longer than its box.
- `kingdoms-warroom-houses-data`: the [house screens](../ui/screens/by-houses/README.md) on the multiplayer screens, entered through the Crusades' war room over recorded sessions of a leader, a member and players in no house, with the requests as the service receives them. Over a service of the test's own it covers late answers, the crest of a new house, the ways back from its texts, and the texts of a house that has them. It also invites a person of the war room, and changes a player's side from their own profile.
- `native-kingdoms-houses`: the leader's recording in the game: the route in, the four pages, a member booted and everyone who waits accepted, and a person of the war room invited. In a second recording a player with no side hosts a battle, chooses one, is refused, and goes on with the next. In a third a player in no house makes a crest with a slider, a lock and a shield, is refused the crest and the name, and creates the house.
- `kingdoms-warroom-movies-data`: plays the running game without a window to the end of a Crusades war: the end-of-war line alone on black, then the war's replay from the war's address with its map in the viewer, and the console again after Okay. The test enters the Crusades itself instead of through their console.
- `native-kingdoms-warroom-entry`: starts `open-annihilation --game kingdoms --headless-check --skip-intro --mute --boneyards-replay ...`, opens the connection screen, presses the War Room control, verifies the Kingdoms session opens, `byupdateconsole` plays its pass into `byloginconsole`, and a name and password typed key by key and one Okay log in from the replay into the War Room console; it leaves to verify the session closes with the replay's logout request received. Further runs read the frame: the update list and bar as the pass runs, the server list, a refused password and the second try, two passwords of one length looking the same, and the kept name on a second start. Another run joins a locked battle with a wrong password, reads the refusal, looks at a battle in progress and hosts one. A replay file that does not exist must end the start.

## Known limitations

- The launch of a battle and the battle room follow in their own module.
- The registration form in the game is answered here and sends nothing: Core Prime takes registrations on its web page only.
- Creating a house, its orders and its crest follow in their own modules. No console opens one's own profile for editing yet.
