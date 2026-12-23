# The Kingdoms game runtime

Starts Kingdoms from its installation, mounts its archives, opens the main menu, draws its background picture, its controls and the pointer's cursor into the 16-bit frame, presents that frame in a window through the shell's renderer host, takes the pointer and keys, and says what this start cannot do.

Target `oa-kingdoms-app`, header `oa/kingdoms/app/start.hpp`, namespace `oa::kingdoms::app`.

## The runtime's files

The menu side of the runtime is split by job into files named as the other game's runtime files are: `src/runtime.cpp` (the runtime, its game hooks and the start from a launch), `src/runtime_startup.cpp` (the command line and the options honoured), `src/runtime_present.cpp` (composing and presenting the menu frame), `src/runtime_events.cpp` (the menu's events), `src/runtime_campaign.cpp` (the campaign book and its chapters), `src/runtime_frontend_host.cpp` (the main menu and the screens it calls), `src/runtime_skirmish_host.cpp` (the skirmish setup room), `src/runtime_setup_pickers.cpp` (the battle rooms' mutators and brains for the OA layer's two pickers), `src/runtime_skirmish_start.cpp` (starting or resuming a skirmish), `src/runtime_match_menus.cpp` (the battle's panels and F2 menu), `src/runtime_game_surface.cpp` (Settings, the Library, notices and questions over the game, on the OA layer; `src/runtime_game_surface_none.cpp` in a build without the platform layer), `src/menu_marks.cpp` (the OA buttons' places, focus and keys on each menu), `src/runtime_installed_options.cpp` (the game's own Options and Key bindings pages), `src/runtime_first_run.cpp` (when the welcome tour shows over the main menu, and what it stores), `src/runtime_save_chooser.cpp` (the saved games chooser), `src/runtime_notices.cpp`, `src/runtime_lifecycle.cpp` (create, report, shutdown), `src/runtime_endgame.cpp`, `src/runtime_recordings.cpp`, `src/runtime_netgame.cpp` (the local room, the War Room launch and the run's web links), `src/runtime_play_host.cpp` (entering and leaving a battle), `src/runtime_touch.cpp`, `src/runtime_pad.cpp`, `src/runtime_language.cpp` and `src/runtime_map_side_check.cpp`. The functions more than one of them calls are declared in `src/runtime_calls.hpp`, in the internal namespace `oa::kingdoms::app::runtime_calls`. The window is `src/window.cpp`, its events `src/window_events.cpp`, and the parts both reach `src/window_parts.hpp`.

The battle is split the same way. Files named `src/match_*.cpp` bind the Kingdoms simulation: `src/match_setup.cpp` (the match's storage and rules), `src/match_story.cpp` (the mission script), `src/match_load.cpp` (the chapter, tables, seats and unit pool), `src/match_unit_hooks.cpp` (what the simulation asks about a unit), `src/match_models.cpp`, `src/match_sound.cpp`, `src/match_ground.cpp`, `src/match_paths.cpp`, `src/match_orders.cpp`, `src/match_construction.cpp`, `src/match_ground_order.cpp`, `src/match_owner_stream.cpp` (the unit states players exchange), `src/match_death.cpp`, `src/match_victory.cpp`, `src/match_playback.cpp` (recorded matches), `src/match_start.cpp` (`bind_start`, which calls the binders of `src/match_start_world.cpp`, `src/match_start_services.cpp`, `src/match_start_terrain.cpp` and `src/match_start_session.cpp` in that order), `src/match_sides.cpp` (the types the sides use) and `src/match_live.cpp` (the battle as the menus reach it). The jobs the other game's runtime files do keep their names: `src/runtime_effects.cpp`, `src/runtime_radar.cpp`, `src/runtime_pointer_roles.cpp`, `src/runtime_match_render.cpp`, `src/runtime_order_overlays.cpp`, `src/runtime_hud.cpp`, `src/runtime_messages.cpp`, `src/runtime_console.cpp`, `src/runtime_saveload.cpp`, `src/runtime_loading.cpp`, `src/runtime_checks.cpp` (scripted orders and their reports), `src/runtime_pointer.cpp`, `src/runtime_hotkeys.cpp`, `src/runtime_match_view.cpp`, `src/runtime_frame_stats.cpp` and `src/runtime_mutators.cpp`. `check_match`, which loads and plays the match any start asks for, is in `src/runtime_skirmish_start.cpp`. The records and functions these files share are declared in `src/match_setup.hpp`, in the internal namespace `oa::kingdoms::app::match_calls`; `src/skirmish.hpp` stays the battle's public header.

`src/runtime_frame_stats.cpp` gives the shell's performance statistics panel (`oa/app/shell/frame_stats_panel.hpp`) this game's figures and paints it into the battle's picture. The panel sits in the battlefield's top right corner, below the rows the game's own frame-rate meter, clock and leader board take, and every dialog lies over it. Settings › Developer › Show performance statistics shows it, and so does `+stats`: bare, it toggles the panel and stores the choice under this game's own key; `+stats 1` and `+stats 0` hold for the run, Settings then opens with the state on screen, and OK stores it only when the row was moved. The panel's ground darkens the battlefield: where the card draws that, the panel's blends are kept beside the frame (`BattleShown::shades`) and laid over the card's picture. The original lists `stats` too, as a developer command that switches its unit statistics; the word keeps that meaning in the console's developer mode, and is Open Annihilation's everywhere else. The last row counts the textures the loaded models use and how many of those are animated. `native-kingdoms-skirmish-console-stats` drives all of it with input events, and `app-shell-frame-stats-panel` tests the corner.

## Full game

For the single-archive edition, see [Kingdoms demo](#kingdoms-demo).

The module registers its start with `oa_add_game_start` ([cmake/OaGameStarts.cmake](../../../cmake/OaGameStarts.cmake)), so `open-annihilation --game kingdoms` calls `start_program`, which names the budget row as below and calls `start_from_command_line`. That start takes only the options `honoured_options` lists: `--game`, `--game-dir`, `--skip-intro`, `--mute`, `--preferences-file`, `--headless-check`, `--frames`, `--snapshot`, `--input-events`, `--terrain`, `--match-ticks`, `--seed`, `--trace-digest`, `--give-orders`, `--resolution`, `--play-demo`, `--mutator`, `--no-mutators`, `--user-folder`, `--host`, `--join`, `--player-name`, `--game-name`, `--game-password`, `--mod`, `--mod-dir`, `--check-map-side`, `--brain-match`, `--brain-levels`, `--brain-sides`, `--brain-map` and `--language`. The first other option the command line gives ends the start before anything is read: standard error names it and the exit status is 2. `--language WORD` chooses a language this game can show, including one a pack adds. So does `--frames 0`, and `--snapshot` with a window but without `--frames`. Menu and match options go to `run`. Before that, `start_program` names the machine's row of budgets on standard error (`open-annihilation: device budget: Steam Deck (terrain cache 196608 units)`, [terrain cache](../present/terrain-cache/README.md)), so a run shows that the Pi, Deck or XP was recognised, and how many 32-pixel squares of a map's ground it keeps. `--mod` names a profile file. `--mod-dir` layers a folder over the game data before units, maps and menus are read; without it the stored Kingdoms mod folder is used. `--check-map-side` needs `--headless-check` and a mod folder, and reports whether the map picker keeps a map past 1280 cells. `--user-folder` names the folder this run keeps the player's files in: the Load and Save choosers and the campaign's player profiles use its `Saves` folder; the demo keeps its saves in its own folder.

Play an Opponent opens the installed `selectgame` screen. Main Menu and Escape return. Host Game listens on all IPv4 interfaces. Either player can set `OA_KINGDOMS_BIND_ADDRESS` to use a particular interface, including `127.0.0.1` for local play only. A player whose own address the others cannot reach, such as a game inside a container behind forwarded ports, sets `OA_KINGDOMS_ADVERTISE_ADDRESS` to the address they can reach; the game writes it into its messages in place of its own. Clock records go out alone, each in a datagram of its own, as the original sends them. On the guest choose Find Game Using IP Address, type the host’s LAN address and click OK, or leave the field blank to search the local networks. Cancel keeps the previous listing. Update searches the selected address, defaulting to `OA_KINGDOMS_JOIN_ADDRESS` or loopback. Join uses the selected instance, searching first if necessary. Both peers see the installed battle room with live player names and ready marks. The host can open Select Map, click an installed map or use Up and Down, then choose OK or Cancel. Both players need the chosen map installed. Select Map shows the highlighted terrain picture. The guest can inspect the current choice with View Map and return with OK or Escape. The guest clicks the ready box beside their name or presses Play. Clearing the box lets the guest change sides again. The host presses Play once the guest is ready. Both machines check the map, announce loading and select the installed units. They compare the unit lists and acknowledge the checksums. When both machines run Open Annihilation, which each tells from the other's short player name (`OA:` and the long name the game shows), they also agree on what they play: in the battle room the host sends its mod, mod profile and mutators, alone in a frame of their own that only the other Open Annihilation machine receives, and the guest builds the host's mutators from its own Mutators folder and plays them instead of its own. A guest whose mod or profile differs, or that lacks one of the mutators or has another release, is refused with a sentence that names it, before loading. After the unit lists agree, the two machines compare a digest of every unit and weapon value they loaded, and refuse to play when it differs. Against the original game nothing new is sent; a host that plays mutators or a mod profile refuses to start with it. A match save records the mod and profile in a Mod account beside the Mutators account; a resume refuses a save played with a mod this run does not play, naming it. Both loaders wait for the loaded flags and the host’s starting positions. Each player places a commander and receives the other commander. The mirrored commander has completed construction and awaits its first health update from its owner. With scripted room inputs and a positive `--match-ticks` count, both peers exchange owner updates after placement. Both random streams and the final commander rows agree in a 300-tick idle game. The full state hashes differ.

When playing by hand the host can wait for a guest and both players can take time to choose sides and press Play. The network keeps processing messages while they wait. If one player leaves, the other returns to the connection screen when the departure arrives. A headless run reports a broken connection as a failure.

A battle played by hand never waits for the other machine. Each frame applies what is due and plays on. The records of one datagram fall due over the ticks since that player's last one, at most 30, so a player's units move an update at a time however many updates travel together. A datagram that comes before the last one is used up brings what is left of it due at once. Once a player's updates are 120 ticks behind, the clock slows, and from 450 ticks the battle names the player it is slowing down for above the bottom bar. A player who stays silent for the game's `MultiTimeOutSecs` option (30 to 150 seconds, 60 unless set) is counted down for 20 seconds in the installed `reject` window, in the middle of the play area over a picture at half strength, and then dropped, with their units. The rejection still goes out to them; `CanDropPlayer` turns this off. A player who leaves the session is dropped at once. The battle plays on, its usual result check decides it from tick 900, and it runs for about four seconds more under the result. A headless match with `--match-ticks` instead waits for the other machine's update of each tick, so both stay together at any speed. Owner updates travel as single datagrams that nobody sends again, as the original's do, so one that has not come after a second is taken as lost and the match plays on without it. `native-kingdoms-lan-failure` plays both cases to the end.

The headless network start exercises the opening exchange. By default both processes bind to loopback. For a directed LAN connection set `OA_KINGDOMS_BIND_ADDRESS` to the local interface address on each machine and use the host’s address after `--join`. Set `OA_KINGDOMS_GAME_DIR` to the full game folder. Run the first command, then the second in another shell within 30 seconds of `Kingdoms host listening`.

```sh
open-annihilation --game kingdoms --skip-intro --mute --headless-check --host
open-annihilation --game kingdoms --skip-intro --mute --headless-check --join 127.0.0.1
```

The game is Capture on Abnar's Terrace, with Host and Join as the players, unless `--player-name` and `--game-name` give other names. A joiner given `--game-name` joins only that game; otherwise it joins the first compatible game it finds. The guest requests colour zero twice and then any free colour. Each process prints its local and remote player IDs, outgoing frames before and after compression and sealing, and the frames decoded from the peer. The host assigns colours and machine groups. The guest adopts the host map and readies after the host publishes both seats. Both processes print their room roster and stop before loading a match. The same session services drive the installed connection and battle screens.

**Play the Adventure** opens the player dialog over the campaign book. Enter a name, select a book with the pointer or Up and Down, then choose OK. The chooser greys out The Iron Plague when it is unavailable. The arrows turn earned pages. Left and Right also preview locked chapters with Play disabled. Click the chapter picture or press B to read the orders. Escape closes the orders, then leaves the book.

The name lasts for this visit. Browsing later chapters does not unlock them. Play on chapter one takes its map, placements and scenario program through the shared match loader. The report shows the mission description, objectives, map triggers and live units. Darien starts with 61 placements and the script adds Emen. The Iron Plague starts with 22 units. In a headless run with recorded menu input, `--match-ticks` advances the mission from Start. Optional `--seed` and `--trace-digest` use the same clock and trace as skirmish. With `--give-orders`, the first tick runs the opening orders, then the local unit named by a MoveUnitToRadius objective gets a movement order to its centre. The run reports an error if no such order is possible. A run with a tick budget and a snapshot draws the mission through the skirmish desktop and the selected renderer. Escape returns to the book. The final roster and each condition’s query count, satisfaction and celebration flags are reported before the match closes. Let the chapter movie finish or skip it with Escape. After loading, press Enter to play, click a unit to select it and click the ground to move. The result stays on screen until the battle clock passes its 90-tick deadline. Defeat returns to the same chapter. Escort Emen to the well to win the first Darien mission and open the second, Victims, Not Victors. Choose Play and press Enter to command the new party. Progress is held by player and book for this session. Persistent chapter unlocks are still pending. Events from releasing units when the run ends do not count as a mission result.

A headless menu input recording can also set `--seed` without `--match-ticks` to play one live tick per frame. To direct units by slot in a run with `--match-ticks`, omit `--give-orders` and put a `moves` array beside `steps` in the input file. For example, `{"tick":30,"slot":5,"x":82,"z":104}` gives local slot 5 a move to cell (82,104) after 30 ticks. Use the slots printed at Start with the same seed. List moves in tick order, up to the input event limit. The last order needs at least one tick left to run. The unit must be alive and selectable when the order is given.

In a network match, `--give-orders` is a test order set: after the opening move, at tick 60 each machine orders its own monarch to attack the monarch of the next player in the room's player-ID order (the first player after the last), through the same order queue as a click on an enemy, and prints `ATTACK slot S <script> target slot T`. Abnar's Terrace puts its two starts about 3,700 pixels apart, so the monarchs meet only after about a thousand ticks.

For a ground texture snapshot, run with the installation set in `OA_KINGDOMS_GAME_DIR` or pass `--game-dir`.

```sh
open-annihilation --game kingdoms --skip-intro --mute --headless-check --terrain Castle --snapshot castle.ppm
```

`--terrain NAME` takes the stem of a built-in map under `maps/`, such as `Castle` or `"Iapur Narrows"`. If the description is absent, it looks for the name under `kmap/` in the installation's `.kmp` packages. For example, `--terrain "Three Jewels"` reads the description and terrain from the same package. A terrain-only run needs a headless snapshot of one frame without input events. The view covers up to 40 by 30 whole tiles (1280 by 960 pixels), centred on the tile containing the OTA's `StartPos1` and kept inside the map. `src/terrain.cpp` reads the Kingdoms TNT texture grids and reads just those tiles through the [terrain source](../present/scene/README.md#the-terrain-source), drawn in the 256 colours of the map's kingdom (`palettes/<kingdom>.pcx`, named by the OTA's `kingdom`) as the game draws its ground. The report gives the view's top left in map pixels and the colour file. This draws the ground layer alone. It skips the menu and starts no match. Features, water effects, units, fog and the game camera are outside this view. The `native-kingdoms-terrain-` checks pin five installed views and check refused starts.

To load a two-seat skirmish, add `--match-ticks N`. Use zero for match start alone. With a match, `--seed N` selects the initial seed of both generators. A blocked start reports the request and leaves any `--trace-digest FILE` untouched. A snapshot is optional. The battle frame defaults to the map preview size, up to 1280×960. Use `--resolution` to set its size between 640×480 and 2048×2048. The play area must fit the map.

```sh
open-annihilation --game kingdoms --skip-intro --mute --headless-check --terrain "Abnar's Terrace" --resolution 640x480 --match-ticks 0 --seed 7 --snapshot start.ppm
open-annihilation --game kingdoms --skip-intro --mute --headless-check --terrain "Abnar's Terrace" --resolution 640x480 --match-ticks 100 --seed 7 --give-orders --snapshot moved.ppm
```

A match snapshot with an explicit resolution accepts `--input-events` with pointer moves in game space on frame 1. For example, `{"steps":[{"frame":1,"events":[{"kind":"pointer_move","x":563,"y":432}]}]}` leaves the pointer over the resource crystal. Without a move the headless picture has no pointer.

For an observer view, add `"view_unit":285` to the input object alongside `"steps":[]`. The last frame centres on the live slot and uses the owning seat's sight and mapped radar. The local player retains control. A missing or inactive slot fails the capture. On Abnar's Terrace with seed 7 and no orders, the Taros castle is under construction at tick 594 and complete at tick 1684. Its particles use the side's true-colour animation archive.

Set `"show_damage":true` in the input object for the viewer's damage bars. The battle display selects a row of the health texture from each live unit's current and maximum health.

Set `"tile_edges":true` with `--check-live-renderer` for the pixels of the turned view beside an edge of the ground's 32-pixel tiles. The report then has a `Tile edges:` line for each row of the picture, a digit for four pixels, the leftmost in its highest bit.

Set `"from_above":true` with `--check-live-renderer` to leave the view unturned. With `SDL_VIDEO_DRIVER=offscreen` the run then reaches a graphics card, and a graphics pack's shader draws its units in the view from above. The report names that picture on its `View from above:` line, as it names a turned one on `Turned view:`.

A timed move can name a product to order construction at the cell. For example,
`{"steps":[],"moves":[{"tick":1,"slot":127,"x":42,"z":190,"build":"ARAWALL"}]}`
asks the local builder to place a wall. The unit must offer the product in its
current build menu. Movement and placement still run during the match.
For a completed factory, the same order adds one product to its queue.
The cell must be on the map. The factory chooses the production point.
A timed entry such as `{"tick":1200,"slot":52,"self_destruct":true}` queues the
self-destruct order on a completed local unit. It takes no coordinates.
An entry such as `{"tick":10,"x":15,"z":63,"light":true}` names no unit. It
lights the feature anchored at the cell as a fire weapon's hit does, and the
report names the feature. A cell without a feature that burns fails the run.
Each burning feature drawn in the snapshot has a line with the frames its
flames have reached.

To choose both seats, pass an input file with `{"steps":[],"sides":{"player":"Veruna","computer":"Zhon"}}` to `--input-events` with `--terrain` and `--match-ticks`. Names match the installed side table without regard to case. Only sides with a commander can play. Creon needs the Iron Plague files. Omit `sides` for Aramon against Taros.

To capture the selection rectangle during a drag, send a left `button_down` with coordinates in the playfield, then a `pointer_move` in that frame. The input ends with the button held. On subsequent frames input runs before the corresponding match tick. A left release completes a selection or gives an order. A skirmish can also take the same timed `moves` as a chapter. For example, `{"steps":[],"view_unit":127,"moves":[{"tick":1,"slot":127,"x":195,"z":42}]}` follows the local commander on Abnar's Terrace with seed 7.

The input object `{"steps":[],"select_visible":true,"show_damage":true}` adds the player's visible units to the selection on the last frame. Their rotating rings are drawn behind their bodies in world order. For a single builder, the build panel shows the available units in definition order. Its buttons use the installed portraits and the grid dimensions of the active desktop. This snapshot input does not click the buttons.

The application’s `campaign_load_session_state` reads the Summary limit, players, camera, features, plots, sight, units and mission conditions in the same order as the shared match reader. It requires the prepared map and the owners of the live records. The unit resolver places missing actors, restores linked units and both order queues, and activates the first ordinary goal before reading the script machine. The match still needs to supply the complete session and restore the controller when loading from the menu.

The account writer `sim_write_scenario_summary` stores the side as text and the radar as two-byte pixels. In play it includes the map and player accounts, conditions and the active COB controller. Between missions it asks the book to advance before it records the new mission name. The writer needs the match’s image capture, script and order services. Its test opens the packed bank again and checks the accounts.

Chapter snapshots accept the same observer, damage and selection settings alongside the menu steps. In the first chapter of the Book of Darien with seed 7, set `"view_unit":110` to follow Emen at the requested tick. The chapter still starts through the book.

The battle draws with the renderer the player chose, or with `--renderer`. Software replays the frame the walk recorded. Hardware 2D shows that same frame as one texture. Full 3D hands the record to the shared card scene, which draws the battlefield at the battle's own size, and the panels lie over it (`src/match_card.hpp`). A unit whose model an installed graphics pack gives is drawn from that model in each of them: the packs are bound before the walk, for the renderer the player chose (`bind_model_replacements`), and Software draws such a unit through the shared raster (`draw_pack_model`, `draw_pack_shadow` in `src/match_models.cpp`). Add `--check-renderer-ladder` to compare every renderer with Software: Hardware 2D pixel for pixel, Full 3D by the [blend rule](../../../docs/kingdoms/rendering.md#the-blend-rule). Use `--renderer=hardware-2d` or `--renderer=full-3d` to compare one. All of them keep the same simulation trace.

The card scene draws the view from above at any zoom. While the view is turned, `src/match_turned.hpp` has the live picture both games share draw the same record, and the card lays that picture down. In a window on a graphics device the picture stays there: the window presents through that device while the view is turned (`Window::Parts::follow_card`), and the picture is read back only where it cannot. `--check-live-renderer` turns the view of a snapshot's last frame that no input has turned. Its report counts what the turned view drew, and names anything the walk recorded without a place on the map, which that view leaves out. What the walk's drawing routines know of their lines' and pictures' places reaches the record through one optional hook, `places` or `place`, beside each one's own drawing hook.

The match binds indexed animation frames to the palette selected when the archive opened. Row coverage keeps a literal key index distinct from a skipped pixel.

The battle image is partial. The play area leaves 128 pixels on the right for the radar and orders and 48 below for the status bar. The desktop refresh draws the terrain, available world pictures, shroud and radar. The final picture includes the two side-specific panels. Before the first sight update the shroud covers the play area. The report gives projected bounds for visible unit models and counts mixed shroud cells. The commander uses the indexed layer painter and a projected shadow. Full 3D draws the same models as posed triangles with their side colours and texture frames. The message ring shows the latest notices in the installed language with the sender’s side and colour. The local crystal and rates reflect the economy samples. Over the playfield the help box shows the mana reserve and capacity or the passenger count. The selected units supply available commands, stance and spell icons. Their mana determines which spells are ready. Hover over a command or stance for its localised caption, a spell for its name or a build portrait for its cost. The primary card shows the name and portrait with level and kill indicators. A visible unit takes priority over scenery under the pointer. The scenery description takes the place of a single selection until the pointer leaves it. For a unit owned by the viewing seat the bar shows the current action in the installed language and the second card shows its target. Both cards show health and, where available, mana. The live desktop advances the gauge pictures and pointer on the display clock. The installed progress controls cover the missing amount from the right. On larger displays the panels sit at the bottom corners. The build grid fits the available play area.

After terrain loading the match rebuilds movement classes, category masks and build menus. It sizes the object cache from the client area and reads unit programs into the same image slots used on placement. The installed-data check also exercises this stage separately.

The live-unit scan reads the two inclusive seat windows and writes movement tallies back to the squad tables. Each local ground motion owns a separate path. The current single-order store has one active entry per slot, two temporaries and slot zero. The scan test changes which seat holds an order, then removes one unit from the scan.

The bounded local replay requires an open loading gate, normal speed, a complete unit walk and the match services. Without a snapshot it updates the simulation, radar and playfield list without drawing the desktop. A snapshot or movie recording also requires the desktop services. It locks the display interval to one step, keeps keyboard dispatch quiet and restores the previous lock settings afterward. A pause, a nonlocal session or a stalled frame ends the replay. The core tests exercise this clock path separately. The installed checks cover the opening desktop, a move through arrival and a 200-tick battle at the default size.

The headless report prints each live unit at placement (`LIVE`) and after the last requested update (`FINAL`). Both rows give the slot, type name and index, raw 16.16 world coordinates in XYZ order, heading and health. The final rows include construction since placement. On Abnar's Terrace with seed 7, the installed checks cover a 100-tick start with and without a move, the computer's completed castle at tick 1,700 and the two units it has produced by tick 3,000. The separate menu check selects the local king, orders a move, waits for arrival and starts a second match from setup.

The tick observer samples after the clock advances and before each live-unit scan, including multiple iterations in one frame. Its OAT1 stream opens on the first tick. The header retains the initial seed. Each tick has one tick record followed by total, units, projectiles, players and runtime random sections. Every hundred ticks the report prints the combined state fold and live counts. The stream tests cover the byte layout and the observer tests cover the sampling point. A blocked match has no tick records.

The Inner Circle flight and hit checks replay the same six moves with seed 7.
The last order turns the local monarch away at tick 3050. At 3136 the spell is
between the monarchs. At 3141 the impact lights the target and its health falls
from 13617 to 12671. Both checks compare the trace, picture, model
positions and all four renderer outputs.

While this check loads the map and definitions, `LoadDialog` opens the installed loading screen and updates its captions, main bar and animation. The report names the first and last loading percentages and the final movie picture, counting from one. After loading, a zero-tick check reports placement. A positive tick count advances the match. Play in the setup dialog hands the loaded match to the same frame loop as a campaign chapter.

```sh
open-annihilation --game kingdoms --skip-intro --mute --headless-check --terrain "Abnar's Terrace" --match-ticks 200
```

This check uses the battle room's Aramon player and Taros computer, standard units, 150 slots per seat, line of sight, a hidden map and defeat on monarch death. The battle room draws for random starts before assigning unit slots. On Abnar’s Terrace, seed 7 keeps the two markers in order and places the monarchs in slots 127 and 244. Seed 2 swaps the markers. To play with fixed starts, use `{"steps":[],"random_start_locations":false}` with `--input-events`. This also changes which slots a script must target. Choose a built-in map without a scenario.

`check_match` in `src/runtime_skirmish_start.cpp` loads sides, movement classes, unit definitions and the map's feature definitions. The simulation core opens the unit pool for all ten seats and the spare slot. The report gives each occupied seat's slot range, marker coordinates in cells and 16.16 world units, commander definition and maximum health. The setup SHA-256 covers the map dimensions, sea level, height and feature grids, key rules, seat and slot assignments and the two commander inputs. It checks for regressions before play. The first list uses the installed directory order. The match then selects the two sides' files and assigns new type numbers. On Abnar's Terrace this leaves 70 types, with ARAKING at 14 and TARNECRO at 59. The directory digest remains a separate check.

The map’s `AIProfile` selects the computer player’s build weights and limits. The match looks for the profile in `ai`, preferring a nonempty copy with the current language suffix. A map with no profile uses `default.txt`. The computer player also tries the default file if the named profile is missing.

The match owns the player data, clock, unit pool, script slots and map cells. The start markers go through the scenario's point lookup. The HUD sets the play area from the menu display or the headless terrain view. An immediate camera move projects the clamped origin onto the same radar that receives sight updates. The ground heights are terrain samples, before any unit has settled. Loading prepares both acknowledgement lists and starts the timed mission load. The display and scripts use 30 ticks per second. The fixed setup uses the default interface options. The message ring reads its delay of 10 from the same record as the game speed. The loader seeds the generators, resets the message ring, opens the map script, loads unit textures and feature files, resets the shoreline lists, creates smoke and splash rings and loads damage flames. It then allocates the seat objects, clears world sprites, loads explosion and sound classes and opens the shot pool. The terrain reader uses the mounted mission path and the map's climate fields. It joins the graphic and attribute grids, binds the kingdom palette and grey table and loads the terrain sections. On Abnar's Terrace the gate opens, the game enters phase three and both commanders are placed. The live scan prints their slots, names, positions including height, facings and health. Missing services are reported with status 2 before the first tick. The headless match check requires a living commander of the selected type in each player’s own slot range, including for a zero tick budget. A replay samples the requested ticks or stops at the local victory or defeat. Orders scheduled after the result are left unissued.

The match plays with the show-blood choice of the Visual page, on by default except in German. With it on, a blood hit asks the unit's script for its blood piece and sprays drops from it on the tick's stream: fifty when the hit kills, otherwise a share of twenty-five that grows as health falls. A piece thrown off by a script sprays a hundred. Each model and flying piece keeps one spray of its own. The drops fall under the match's gravity with the unit steps and leave spots in the match's spot list where they land above the sea. Both are drawn as points: the drops with the model, the spots at the start of the world pass. With the choice off no hit asks for the blood piece, nothing is sprayed and nothing is drawn. A picture report names the blood drops and ground spots it drew.

`run` drives the shell's `GameSession`. Its create hook mounts the archives, opens the main menu and draws the menu's background: the picture its first control names for the state it opens in, a frame of a sequence in a picture list under `anims/` (`oa-formats-tsf`), whose JPEG layers are decoded (`oa-formats-jpeg`), stored as 16-bit samples as the game stores them (`oa::kingdoms::present::core::store_picture`) and drawn into a frame of the menu's size through the shared drawing code (`draw_picture`). A layer of another kind, or one placed by an anchor, is not drawn and ends the start with its reason. Then the menu's controls are drawn over it, in the file's order (`src/menu_controls.cpp`). A control's picture is the frame its screen file names for the state it opens in: a frame of a sequence of a picture file under `anims/` (`oa-formats-gaf`, Kingdoms' frame formats), in the colours `oa::formats::fnt::picture_palette` finds for that file (its sibling colour map, else a sibling colour file, else `palettes/guipal.pal`), stored as an interface picture (`oa::kingdoms::present::palette::expand_interface`) and copied into the frame without its transparent samples (`oa::present::drawing::copy_surface_keyed`), its origin at the control's corner. A static control then draws its caption for that state in its font under `fonts/` through the [font handler](../ui/text/README.md). The picture cache keeps each font's slot, glyph pictures and kerning table across frames. Before a battle loads, it lets go of every picture file but the fonts (`PictureCache::release_pictures`) and the movie buttons close their clips; the menu or book reads them again when it is next drawn. `gui_draw_wrapped_text` places each line according to its style, wrapping at spaces when requested. The same keyed copy places each glyph's raw origin at the pen. The main menu shows `v4.0BB` on its Version control. PlayStory, PlayPlayer, PlayComputer and Credits are the main menu's movie buttons: they draw nothing at rest. A picture or font that is missing or cannot be read ends the start with its reason. Then, unless the run is headless, it opens the window (`src/window.cpp`): SDL's video, a window that defaults to the menu’s size, and its renderer made by `oa::app::RendererHost::create`, which walks SDL's render drivers as the other game does. While that menu runs, the start activates the Kingdoms extension table ([extension/README.md](extension/README.md)). A build with `OA_BONEYARDS` on registers the [War Room extension](../../boneyards/kingdoms/warroom/README.md), which opens the War Room from the connection screen. A build without it registers none, and the entry tells the player that the War Room is not in this build. The printed report names neither until the player presses the entry.

The game plays the logo at startup unless asked to skip it. A character key
interrupts playback. The shell can announce a newly discovered folder
and offer to show it. With a profile the game remembers which folders
have already shown the missing expansion notice.

On both main menus the books open [Library on Games](../../../docs/library.md#games)
and the gear opens [Settings](../../../docs/settings.md#settings-in-kingdoms)
in Kingdoms colours. Both sit on the map at the top right. The lower-left
arrows appear when both full games are ready and the command line leaves
switching unlocked. They ask before changing games, with Cancel selected.
Play closes Kingdoms and starts Total Annihilation in the same process.
Settings writes accepted Kingdoms preferences to the current profile.
The six pages use the shared dialog. Escape can open the game menu when
enabled in Controls. Games can change the installation, or locate the other
game. Language changes the shared interface. Graphics controls the window,
scaling, frame limit and vertical sync. Density applies on the next start.
The main menu's Options button opens the installed Options dialog
on Interface. On the F1 battle menu,
Options opens that same installed dialog over the battle, and OK applies the
sound, the order button and the blood to the battle under way. The OA icon
opens Settings on both menus. OK and Cancel return to the battle menu.
Solo play stays paused there. A multiplayer game continues while either dialog is open.
Changing the renderer takes effect on the next battle frame, even while paused.
In Controls, scroll past Unit speech and turn off
Left-click orders to give orders with the right button. The change takes
effect on OK, even during a battle. The instructions below use the default
left-click orders. Some shared settings still have no effect in Kingdoms.

Play an Opponent opens the installed `selectgame` connection screen. The players are named Host and Join unless `--player-name` and `--game-name` give the names. The battle room seats up to eight players, the most a local network game takes; each machine lists its own player first and the others as they arrive, and a player can join until the host starts. The host gives every player a colour and a machine group, and starts once every guest is ready. A click on the name of an empty row seats a computer player there, as in the battle room of a single game, with the next of the installed computer names and the next free colour; a click on that name removes it. The host and every guest can seat computers. The machine that seats one runs it, chooses its side and team, and shares its machine group with it. A change of players clears the ready mark of the guest who made it. The host chooses the map and drags the Units slider, which ends at the unit limit in Settings, or at 500 while a seated player runs the original game. The host draws each player's start, at random when Random Start Locations is set, and every machine places each player at the start the host drew. Main Menu and Escape return to the menu. The demo keeps its full-game notice.

A battle the War Room launches ([launch](../../boneyards/kingdoms/launch/README.md)) meets in the installed online battle room (`bybattlemenumulti`) instead. The joiner looks for its host while the War Room stays in use, and leaving the War Room cancels the search. In the room the players type in the chat field and press Enter to send a line, as in the plain battle room (`take_room_line` in `src/runtime_netgame.cpp`). Its chat list has no row of its own to copy, so the lines are broken into rows by the routine that fills the War Room's lists (`fill_list` of [the multiplayer screens](../ui/screens/multiplayer/README.md)); the wheel scrolls the list. The guest presses Ready or Play, the host presses Play, and only a run with `--match-ticks` makes ready and starts by itself. Main Menu and Escape, a lost connection and the end of the battle all return to the War Room. The list of people gathering and the whisper field stay empty.

Play the Machine opens the installed `battlemenusingle` screen. The initial game is Aramon against Taros on Abnar's Terrace when that map is installed. Click either side name to cycle through the installed commanders, and a seat's colour or team to change it. The Units slider sets how many units each side may have, up to the unit limit in Settings (`settings_unit_ceiling`). The room shows the selected map's overview. Click a map name or use Up and Down to select an installed map. The list includes maps inside separate packages. Returning from a match keeps the selection. Play places the selected commanders and starts the shared battle clock and desktop. The arrow keys pan the view. Click a local unit or drag a box around a group to select it. Click open ground to move or an enemy to attack. Select a builder and click a building portrait to preview it. A red cross marks a refused site. Click a clear site to begin construction. Right-click cancels placement or clears the selection. Hold an arrow or move to a screen edge to scroll. Right-click or drag on the minimap to centre the view. Left-click there to send selected units to a destination. The right panel shows the selected units’ commands and available spells. Press and release over a button to issue its command, or drag off to cancel. The installed keys include Ctrl+A for the local roster, A for attack, M for move, G for guard, P for patrol, S for stop and Pause to stop or resume the clock. F1, F2 and Start open the battle menu. Resume, F1, F2 and Escape restore the previous pause state. Exit opens a second dialog. Choose Exit Battle to return to the main menu, Restart to reload the selected map or chapter, or Exit Program to confirm surrender and close the application. Cancel returns to the paused menu. Options opens the installed Options dialog. Game Info needs the briefing service. In a campaign, open Save Game, enter a name and press Enter. Choose Load Game from the book or the pause menu to resume the active player’s saved battle. The game opens the book and chapter named in the save, even when you were browsing a different page. The menu holds the battle clock until Resume. Skirmish and network games require a save session supplied by the launcher. Escape during play returns to setup or the campaign book. Previous or Cancel returns to the main menu. Edit the seats, teams, colours and rules before starting. The headings use the English entries of `translate/gui_text.tdf`.

Clear **Random Start Locations** to use the map’s fixed positions. Use **Map Revealed** to uncover the terrain and **Line of Sight** to control visibility beyond your units’ sight. Check **Monarch Expendable** to keep playing if your monarch dies while you still have other units. Select **Crusades Balance** to play with the alternate unit set. Changing maps or restarting keeps these choices.

Tab, Right and D-pad Right cycle through the game switch, the Library and
Settings. Left reverses the order. They are the other game's menu icon
buttons, 48 points on a side, at the places it uses in its menu's corners;
the Library and Settings take the top corner, since Options has the bottom
one. The Library's corner counts the packages the player added. Hover and focus use the original
`HelpText` line. Enter, Space or A activates the button. Escape or B
dismisses the dialog and returns focus to its button. Ctrl+comma or
Command+comma opens Settings from the menu.

The startup report and screen reader use the same controls, in order.

| Report ID | Name | Hit area in menu points |
| --- | --- | --- |
| `oa.game-switch` | Play Total Annihilation | 12,420 to 59,467 |
| `oa.library` | Library / Games | 520,12 to 567,59 |
| `oa.settings` | Open Annihilation settings | 580,12 to 627,59 |

The window opens at the size the player chose, in the TAK Options' Visual page or in Settings, and at the place it was left. Both games share the size and the place (`open-annihilation.screen-size`, `open-annihilation.window-place`). With nothing stored it is 640x480. A new size applies to the window at once and to the next battle, never to one under way. Desktop leaves the window as it is, and Alt+Enter switches to full screen.
`--resolution` takes the place of the stored size for one run and stores nothing. The report prints `Battle frame: WxH` when the size a battle is drawn at changes (`src/runtime_screen_size.cpp`).
The window's start, the battle's frame and the sizes `--resolution` takes are the shell's frame policy (`oa::app::FramePolicy`, [frame_policy.hpp](../../app/shell/include/oa/app/shell/frame_policy.hpp)) over what this game supplies (`kingdoms_frame_policy`): the canvas of its menus and its battle's interface (640x480), no battle frame smaller, none longer than the largest texture the window's renderer takes (2048 for a scripted battle), and a phone's battle at its own size. The window opens at the display's own pixel density by the rule and the command line the other game's window opens with (`oa::app::decide_window_density`).
`native-kingdoms-display` ([tests/check_native_display.py](tests/check_native_display.py)) chooses sizes and renderers on both pages, plays a battle with each, and goes to the other game and back.
`native-kingdoms-card-battle` runs the same script with `--card`: a skirmish at 1280x1024 in Full 3D, whose report must say that the card scene drew it at that size.
By hand, `--video-driver` and `--render-driver` run either on a machine's graphics card: `--video-driver offscreen --render-driver opengl` on Linux needs no screen.
Larger windows scale the battle to fit the 2048-pixel texture limit.
The main menu retains its own canvas. With a window the renderer fits
it to the requested size. A headless menu snapshot keeps the original
dimensions until a dialog opens.

Settings, the Library, the welcome tour, notices and questions are screens of
the [OA layer](../../ui/oa-layer/README.md), which hosts them for both games.
`OaScreens` (`src/runtime_game_surface.hpp`) hands the layer this game's two
records (`GameSurface`, `EngineServices`), gives it input before the game
(`take_first`) and carries out what its screens ask. With a window they are
not part of the menu's or the battle's picture: the window has the layer draw
over it in its own pixels (`Window::draw_over`), and draws the cursor over
them. The OA icons on the menus stay in the menu's picture. A run without a
window draws the screens into its snapshot (`OaScreens::draw`).
`native-kingdoms-game-surface` ([tests/check_native_settings.py](tests/check_native_settings.py))
works Settings over the main menu, a battle's menu, its exit panel and the
menu looked at before a game.

The pointer's cursor is drawn by the game or by the system. `cursor_set`
(`runtime_present.cpp`) gives the cursors of `anims/cursors.gaf` as the shared
cursor drawing reads them (`oa/present/drawing/cursor.hpp`): a cursor's number
is its sequence's place in that file, and a frame is its 1-5-5-5 samples with
the colour key of a clear sample and its hot spot. `present_pointer_cursor`
is called by the menu's `draw_pointer` and by every cursor branch of the
battle's `step_game`, with the sequence and frame the pointer shows: the
resting cursor's first frame on a menu or under a dialog, and in a battle
the cursor and frame `battle_cursor` and `battle_cursor_frame` chose. With
the installed game's hardware-cursor option on (Hardware cursor in Settings is
the same option, and an open Options page's own box counts while it is open)
it hands that frame to the window (`Window::show_cursor`, over the shell's
`oa::app::set_hardware_cursor`),
which keeps one system cursor for each frame of each cursor until the window
closes, and the game draws none; when the system refuses, or the option is
off, the system's pointer is hidden and the game draws the cursor into its
frame. With `OA_KINGDOMS_POINTER_CURSOR` set to `1` a run in a window writes
`Cursor picture <sequence> frame <n>` whenever the battle's cursor picture
changes and `System pointer shown|hidden, a game cursor|the default cursor`
whenever the system's answer changes; `native-kingdoms-hardware-cursor`
reads both.

F2 or Start at the main menu previews a pause menu. Hover Play the Machine for skirmish or Play an Opponent for multiplayer. Otherwise the single-player menu opens. The OA icon at the bottom left of the panel, across from Resume, opens Settings with match restrictions. Exit opens the [battle exit dialog](../ui/screens/ingame-menus/README.md). Escape and B dismiss one level.

The native battle desktop handles Resume, Exit, Options and Settings. Ctrl+comma or Command+comma opens Settings over either the pause or exit panel. The remaining buttons require the caller's dialog services. `Launch::live_menus` supplies them for the current game, rules and mission. An external match can supply its desktop through `Launch::battle_menus`.

In a battle every key follows the installed key table, under the player's key layout. `--keys` and `--keys-reset` choose the layout for one run (`src/run_keys.hpp`, opened by `open_run_keys` in `src/runtime.cpp`), and a layout that cannot be used ends the start with status 2. The Library's Use puts an installed one in effect through the layer's `apply_key_use`. F1 opens the battle menu, and Start runs the same installed command. Escape takes back one thing a press: it closes the diplomacy dialog, else cancels an armed order and keeps the selection, else drops the selection, and with nothing left it opens the battle menu while Escape opens the game menu is on (the shared `escape_step`). A held Escape counts once, and only the menu's Exit leaves a battle. F2 is the briefing key: in a campaign chapter it covers the battle with the chapter's game information, open on the briefing, and closing it returns to the same battle; a skirmish has no briefing, and a network game shows it only while map scripts are off. F4 turns the scorecard on and off: while it is on outside a campaign, the installed leader board (`src/leader_board.cpp`) lists the players by score, 128 pixels in from the right edge, with each side's logo in the player's colour. While a recording plays, F1 or Start opens the playback menu, and so does Escape as in any battle. `--play-demo` and Watch on the Library's Replays tab start the same battle: the recorded players are on the loading screen at 100%, and their records reach the frame pump at the ticks they were sent on ([session demo](../session/demo/README.md)). The watcher has no units, hears the recorded chat, and can change the speed until the recording changes it. The battle pauses with a notice at the last record. Stop watching, on that menu, returns to the recording in the Library when Watch started the battle, and otherwise to the main menu. With `--match-ticks`, `--play-demo` plays that many ticks without a window and lists the units. D opens Diplomacy in a network battle (`src/diplomacy.cpp`, over the installed screen in `src/widget_desk.cpp`); other battles have none. Its check boxes change when pressed, and Ok applies the rows: Chat sets the console's recipients, ShareUnits gives the selected units, AutoShareMana sets the share row, and ShareMapAndLOS sets the sight row and, for a remote player, sends the directed team record, which the other engine applies.

Enter opens the console line on the bottom edge and dims the battle behind it. Enter sends the line and Escape closes it. A plain line is chat; a line that starts with `+` is also a command, and the cheats among them need Power Codes. `+MakePoster` draws the world without fog, clock, messages or selection rings and writes `BIGSHOT0001.bmp`, or the next free number, to the player's Screenshots folder. A poster is drawn a view at a time; where its last row of views meets the lower edge of the map, that row starts from the top of the view, as in the original. `+Radar` marks every living unit on the radar. `+nameunit` gives the selected units a name, which their card shows and the other players of a network battle receive. `+showprofile` draws a bar for each part of a frame; the clock behind them counts nanoseconds, is rolled once a frame, and starts without the original's one-second wait because its rate is known.

The menu's pointer and keys (`src/menu_input.cpp`): the menu's controls are built as the core's window records (`KingdomsUiBlock` for the desktop, the frontend's `HelpPrefix` for the menu's panel, one `KingdomsWindow` per control with its rectangle, flags, name, state, sound row and help caption) in a small store of their own, and each event is routed through the toolkit's shared `ops::desktop_route` over the gui module's `ToolkitAccess`, reached through the gui module's plain calls (`oa/kingdoms/ui/gui/desktop_routing.hpp`), since the start may not use the toolkit's headers itself: the deepest window under the pointer becomes the hover (`window_hit`), a press goes to the window the panel's `window_child_at` reports, the focus moves by `window_focus_target`, and a window other than a plain button takes the pointer through `gui_is_hit_or_manager`.

Options and Exit use the GUI's plain button calls. `press_button` takes capture, shows the pressed face and plays the press sound. A disabled button plays only its disabled sound. While held, `track_button` shows state 1 over the button and state 2 outside. `release_button` drops capture and activates a pressed button only under the pointer, playing its activation sound before the panel hears the click. A pointer event requests a repaint only if the face or help text changes.

PlayStory, PlayPlayer, PlayComputer and Credits are movie buttons that take the pointer only inside their own hit boxes and act when pressed. A key goes to the focus; the panel's key is the frontend's `activate_help_key`, which clicks the control the menu's help text names for Enter or Escape (the main menu names none, so they do nothing) and passes the key on. The help line (`HelpText`) shows the help caption of the hovered control when it is the panel or inside it, centred and wrapped to the line's width regardless of the stored alignment, the game's "to Windows" reading "to the system". The [main menu](../ui/screens/mainmenu/README.md) opens the selected panel or movie and ends the game for Exit. Play the Machine opens skirmish setup. PlayPlayer opens connection selection. Credits plays over the menu, which resumes when playback ends. Escape returns from a panel. The first Adventure visit plays the story intro, then the book asks for a player or campaign. The main menu, command panel, builder panel and pause menu play their control sounds on the session mixer. Movie audio plays through the shared output device unless muted or headless. The cursor is the first frame of `cursornormal` in `anims/cursors.gaf` in that file's colours, drawn with its origin at the pointer over each frame; the pointer rests at 0,0 until it moves.

`--input-events` names a file of device events (`src/input_script.cpp`): a JSON object whose `steps` list holds, for each frame counted from 1, the events of the automation endpoint's input request (`oa::app::automation::decode_input_events`). With a window they are made SDL events in the window (`oa/app/automation` `device_events.hpp`, as the endpoint makes them) and pushed before that frame, so they go the way a device's do; without one, points in the game's space, fingers, pad buttons and keys with their key code go to the menu directly. The optional `menu` field selects `mainmenu` or `mainmenu1` (the default). [The switch checks](tests/check_native_switch.py) exercise both menus and all three pause menus with keys, the pad and touch. A gamepad button on a menu (`src/pad_menus.cpp`) means what it means on Total Annihilation's menus, read through the shared pad controls' menus layer: the D-pad and the bumpers walk the screen's buttons, check boxes, sliders, lists (a column of same-named rows the screen fills counts as one list) and text lines in the screen file's order, then the Library and Settings marks, and bring the pointer onto the focused one; A clicks it (with none focused, it focuses the first), B is Escape and Start is Enter. A list takes Up and Down, a slider Left and Right. The battle keeps its own pad handling, and so do the open Library and Settings. `native-kingdoms-pad-menus` ([tests/check_native_pad_menus.py](tests/check_native_pad_menus.py)) goes from the main menu into the skirmish setup, back out with B, in again and into a started battle with Start, with pad buttons alone, and checks the budget line.

Each frame takes the window's events (closing the window ends the run; a lost graphics device makes the renderer and the texture again; the pointer's moves, the left button and the keys with a character code, placed in the frame by `oa::app::convert_event_to_frame`, go to the menu), redraws the menu when a control's state or the help line changed and the cursor when the pointer moved, then presents the frame as the other game presents a 640x480 screen in the standard tier: the frame fills a texture of the host's opaque-layer format (the shell's `convert_frame_xrgb_rect` with the frame's format `rgb1555_display`, or `convert_frame_rgb565_rect` with `rgb1555_rgb565` on a 16-bit window) only when it changed or the texture was made again, `oa::app::set_frame_presentation` holds it as the Menu scaling setting's default asks, the bars are cleared black, and `oa::app::draw_frame` draws it with the filter `render_policy::frame_filter` picks. The run ends when the window is asked to close, when Exit is clicked, after `--frames` frames, or, headless, after one frame or `--frames` frames. A run with a window that ends before the last of `--frames` frames says so and writes no snapshot.

At the first frame `run` prints the game's name, the number of archives it mounted, `main menu` and the menu's controls, the picture drawn and the frame's size, one line for each control (its name, kind, rectangle, state, the picture it names for that state, a static control's font and text, and what of it is drawn), then the limits of this start: whether the frame is presented in a window and which game modes are available. Unless `--skip-intro` is set, the startup logo plays after MainMenu1 is created. A character interrupts the movie and clears the screen. The app presents the menu again on return. With `--snapshot` the picture the run ends on is written as a binary PPM: with a window, read back from the renderer over the whole window on the last of `--frames` frames; without one, the frame in the window's colours (`write_snapshot` in `oa-kingdoms-present-output`), or the battle's finished picture (`write_picture`), written by `oa::present::output::write_ppm_snapshot`. The runtime reads the saved Graphics settings. The shell reads the remembered game and updates it after a switch.

The folder is `Launch::folder` when that is set, and otherwise `OA_KINGDOMS_GAME_DIR`. A folder that does not exist, or that holds no Kingdoms `data.hpi`, does not start. A build without the platform layer opens no window (`src/window_none.cpp`), and only a headless run draws there.

The test `kingdoms-app` checks a start that does not reach the menu, the options a start refuses, a stand-in archive whose menu names no picture, a stand-in folder whose menu's picture is drawn headless and in a window on SDL's dummy driver to the same snapshot, each reason a picture is not drawn, a stand-in folder whose controls (a picture file, a font) are drawn over that picture, and each reason a control's picture or font is not drawn. The test `kingdoms-app-controls` checks font loading across frames, wrapped help and keyed glyph placement, and that a run draws exactly the frames it is given. With the platform layer it also checks the window itself, on SDL's dummy driver: what it presents, read back from its renderer, an unchanged frame not filled again, a reset device's texture made and filled again, black bars, a snapshot that cannot be written, and the close request and quit that end its events. The test `kingdoms-app-data` checks a headless start of an installation when `OA_KINGDOMS_GAME_DIR` names one, and that same stand-in archive when it does not. With an installation, [tests/check_native_start.py](tests/check_native_start.py) runs the game with a HOME of its own: `native-kingdoms-main-menu` opens the window on SDL's dummy drivers, presents three frames and requires exit status 0, the whole report on standard output, nothing on standard error but the budget line, and a 640x480 snapshot of a pinned SHA-256: the background with Options, Exit, the version text, the books and the gear; `native-kingdoms-main-menu-folder` requires the same picture from a headless start with `--game-dir` and no `OA_KINGDOMS_GAME_DIR`; and `native-kingdoms-refuses-match` requires that a seeded match with a trace is refused with status 2, by name, and writes no trace.

### Mutators and brains of a battle room

`src/runtime_setup_pickers.cpp` tells the OA layer which battle room shows and where its buttons stand, in the room's 640x480 pixels: Mutators over the player rows, and Brains left of the name of each computer player. A dialog over the room hides them, and the online battle room has none. The room of Play the Machine offers both; the network room and the room a finished skirmish returns to offer the mutators alone. No seat has a Brains button while no brain is installed. The Brains folder is listed as a room opens. The pad and Tab reach the buttons after the room's own controls, and A or Enter presses one. `native-kingdoms-pickers` ([tests/check_native_pickers.py](tests/check_native_pickers.py)) makes the choices with the pointer and plays them, alone and between two machines.

The next match of a room plays the mutators chosen there, in place of the ones `--mutator` or `--no-mutators` gave. A campaign keeps those, and so does a battle the online game launches. A set that cannot be read leaves the room's as it was, and standard output says why. The host of a network room sends a changed set to the guests already seated: each builds it and answers again before the host can start, and an answer to an earlier set does not count. A guest can look at the host's set and not change it.

A seat keeps the brain, level and options chosen for it until its row is cleared. The match writes them as it starts (`brain match: seat 2 option hold true`), also without `--match-ticks`. A saved game does not keep a seat's brain.

## Kingdoms demo

Give `--game kingdoms --game-dir` the folder containing `demo.hpi`. The
full game takes precedence when `data.hpi` is also installed. Each start
leaves the other edition's archive out. The demo uses the same screen,
picture, input and font readers, displays `v2.0 Demo` and leaves online
extensions inactive. Play an Opponent explains on the help line what the
full game adds. Moving the pointer restores the usual help.

Play the Machine opens the loose map under `maps/`. Play the Adventure
opens the Book of Darien in chapter order, including chapters whose map
header has `ismission=0`. Both read the standard units, sides, movement
classes, build menus, map descriptions, terrain and computer profiles.
The available sides have a loaded commander. Only loaded units count in
mission lists and profile entries. The menu reports what loaded. The book does not
advance a chapter yet.

Options shows the demo language and the number of demo saves. Only the
demo reads `kingdoms-demo/preferences.conf` under the preferences folder
and lists `kingdoms-demo/Saves` under the player folder. Neither the menu
nor the checks write settings or saved games into those player folders.
The demo has no save writer or resume action yet.

Set `OA_KINGDOMS_DEMO_DIR` when configuring tests to the folder holding
`demo.hpi` or its distribution with `files/TA_Kingdoms_Demo` inside.
`kingdoms-app-demo` checks missing and damaged files with a small map
and a one-chapter campaign. `kingdoms-app-demo-data` checks the selections,
the four chapters, absent units, the separate player files in a scratch
home and the other archives left out. `native-kingdoms-demo` checks the installed archive's size and
digest, starts the game headless and compares the menu before and after
the opponent button is pressed.

### Match terrain

`load_match_terrain` reads the selected mission's TNT through the archive
owner. It joins the texture and plot grids, sets the climate and dimensions,
copies both supplied radar pictures, places the terrain and mission features
and prepares the buckets, heights, playable edges, sight words and sort rows.
Each height pair belongs to a 32-pixel square. A bucket spans eight plots.
The plot and sight vectors remain with the match and can be sized in advance.
After LOS texture allocation, 171 pairs of draws from the same stream used by
feature placement set the phase and speed tables for water.

The picture store, palette and grey table, terrain sections, feature pool
and definition loading and LOS texture must be supplied by their
owners. Missing calls stop at first use. The running match uses the loaded
buckets for unit placement and the height grid for sight. The ground
preview reads the terrain without starting the simulation.

### Match radar

`MatchRadar` retains the terrain planes and the blip archive. Its picture
store resolves the encoded rows, composite children and radar surfaces for
the HUD. Connect a live renderer and the terrain tile set before sizing the
battle panel. Release the panel while the renderer is active.
`kingdoms-app-match-radar` checks the map copy, scaled and clipped terrain, colour keys, raw blips and
alternating runs using the same picture references.

### Seat build picture

`open_match_seat_picture` initializes the search and scoring records of an
occupied seat. The match supplies its existing definition, weapon and pool
storage and a synchronized random stream. The returned knowledge and the
nearby-unit picture share live counts and priorities. Threat scores and base
weights are separate arrays. To refresh after units enter the match the
caller binds the player and match unit windows and the visibility operations.

## Terrain renderer checks

A terrain-only start takes the renderer flags too. To draw the ground with every renderer and compare each with Software, run

```sh
open-annihilation --game kingdoms --skip-intro --mute --headless-check --terrain "Abnar's Terrace" --check-renderer-ladder --snapshot ground.ppm
```

Full 3D draws a frame that records nothing, so only the map's terrain source shows. A run with no window draws on SDL's software renderer, for the texture and for the card.

For games started through Play, pass `--renderer=software`, `--renderer=hardware-2d` or `--renderer=full-3d`. The first battle frame reports the renderer that drew it, and a change of renderer in Settings reaches the battle at its next frame. The card is opened and tested when a battle first asks for it (`src/renderer_ladder.hpp` holds the comparison, `src/match_picture.cpp` the choice). When it lacks something the scene needs, has no room or fails while drawing, the battle goes on in Software from the same frame and the player is told; `--fail-full-3d-check` is that failure. A zoomed view is drawn whole by Software and scaled, in every renderer. Turning the view (`pointer.camera-orbit`) is refused in the report.

### Sound in a session

The installed interface music list starts with the menu. A match supplies its shuffled side or mission list and the menu resumes on return. The shared music device reads the selected loose wave file. Match samples use the mounted archives and the selected language. The shared mixer keeps the interface channels across menus and releases the match samples when the battle closes. Unit replies and alerts play at the centre. The local seat’s sight and camera determine the level and pan for a shot or impact.

The start reads SoundVolume, SoundMode and SpeechFXOn from SoundOptions and MusicVolume and MusicOn from MusicOptions. Choosing OK in Settings applies effects, music and speech to the active session. Changing levels keeps the current track playing. A muted start keeps the gate closed. For a headless sound check set SDL_AUDIO_DRIVER to dummy. With installed data, kingdoms-app-sound-data follows the menu into a skirmish and observes the wave requests and advancing music on that driver.
