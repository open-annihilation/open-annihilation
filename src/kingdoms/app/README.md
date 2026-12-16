# The Kingdoms game runtime

Starts Kingdoms from its installation, mounts its archives, opens the main menu, draws its background picture, its controls and the pointer's cursor into the 16-bit frame, presents that frame in a window through the shell's renderer host, takes the pointer and keys, and says what this start cannot do.

Target `oa-kingdoms-app`, header `oa/kingdoms/app/start.hpp`, namespace `oa::kingdoms::app`.

## Full game

For the single-archive edition, see [Kingdoms demo](#kingdoms-demo).

The module registers its start with `oa_add_game_start` ([cmake/OaGameStarts.cmake](../../../cmake/OaGameStarts.cmake)), so `open-annihilation --game kingdoms` calls `start_from_command_line`. That start takes only the options `honoured_options` lists: `--game`, `--game-dir`, `--skip-intro`, `--mute`, `--preferences-file`, `--headless-check`, `--frames`, `--snapshot`, `--input-events`, `--terrain` and `--match-ticks`. The first other option the command line gives ends the start before anything is read: standard error names it and the exit status is 2. So does `--frames 0`, and `--snapshot` with a window but without `--frames`. Otherwise the folder and the run's options go to `run`.

For a ground texture snapshot, run with the installation set in `OA_KINGDOMS_GAME_DIR` or pass `--game-dir`.

```sh
open-annihilation --game kingdoms --skip-intro --mute --headless-check --terrain Castle --snapshot castle.ppm
```

`--terrain NAME` takes the stem of a built-in map under `maps/`, such as `Castle` or `"Iapur Narrows"`. A terrain-only run needs a headless snapshot of one frame without input events. The view covers up to 40 by 30 whole tiles (1280 by 960 pixels), centred on the tile containing the OTA's `StartPos1` and kept inside the map. `src/terrain.cpp` reads the Kingdoms TNT texture grids and asks the [terrain cache](../present/terrain-cache/README.md) for just those tiles, drawn in the 256 colours of the map's kingdom (`palettes/<kingdom>.pcx`, named by the OTA's `kingdom`) as the game draws its ground. The report gives the view's top left in map pixels and the colour file. This draws the ground layer alone. It skips the menu and starts no match. Map packages, features, water effects, units, fog and the game camera are outside this view. The `native-kingdoms-terrain-` checks pin five installed views and check refused starts.

To check the inputs for a two-seat skirmish, add `--match-ticks N`. Use zero for match start alone. The snapshot is optional and still shows only the ground.

While this check loads the map and definitions, `LoadDialog` opens the installed loading screen and updates its captions, main bar and animation. The report names the first and last loading percentages and the final movie picture, counting from one. The check stops before the match starts. It leaves the last loading picture in the frame unless a terrain snapshot was requested.

```sh
open-annihilation --game kingdoms --skip-intro --mute --headless-check --terrain "Abnar's Terrace" --match-ticks 200
```

This check uses the battle room's Aramon player and Taros computer, standard units, 150 slots per seat, line of sight, a hidden map and defeat on monarch death. It turns off random starts to use `StartPos1` then `StartPos2`. Choose a built-in map without a scenario.

`src/skirmish.cpp` loads sides, movement classes, unit definitions and the map's feature definitions. The simulation core opens the unit pool for all ten seats and the spare slot. The report gives each occupied seat's slot range, marker coordinates in cells and 16.16 world units, commander definition and maximum health. The setup SHA-256 covers the map dimensions, sea level, height and feature grids, key rules, seat and slot assignments and the two commander inputs. It checks for regressions before play. Definition numbers refer to the loaded directory order. In particular, the Taros commander loads at 125 here and appears at 59 in a running game. Use the unit name to compare them.

The command exits with status 2 and lists pending calls. No match has started. The loading path must prepare the seats, initialise the mission and sight, and open the loaded gate before a fresh skirmish calls `place_match_starts`. Until then there are no placed units, live health, facing or tick digests to report.

`run` drives the shell's `GameSession`. Its create hook mounts the archives, opens the main menu and draws the menu's background: the picture its first control names for the state it opens in, a frame of a sequence in a picture list under `anims/` (`oa-formats-tsf`), whose JPEG layers are decoded (`oa-formats-jpeg`), stored as 16-bit samples as the game stores them (`oa::kingdoms::present::core::store_picture`) and drawn into a frame of the menu's size through the shared drawing code (`draw_picture`). A layer of another kind, or one placed by an anchor, is not drawn and ends the start with its reason. Then the menu's controls are drawn over it, in the file's order (`src/menu_controls.cpp`). A control's picture is the frame its screen file names for the state it opens in: a frame of a sequence of a picture file under `anims/` (`oa-formats-gaf`, Kingdoms' frame formats), in the colours `oa::formats::fnt::picture_palette` finds for that file (its sibling colour map, else a sibling colour file, else `palettes/guipal.pal`), stored as an interface picture (`oa::kingdoms::present::palette::expand_interface`) and copied into the frame without its transparent samples (`oa::present::drawing::copy_surface_keyed`), its origin at the control's corner. A static control then draws its caption for that state in its font under `fonts/` through the [font handler](../ui/text/README.md). The picture cache keeps each font's slot, glyph pictures and kerning table across frames. `gui_draw_wrapped_text` places each line according to its style, wrapping at spaces when requested. The same keyed copy places each glyph's raw origin at the pen. The main menu shows `v4.0BB` on its Version control. PlayStory, PlayPlayer, PlayComputer and Credits are the main menu's movie buttons: they draw nothing at rest. A picture or font that is missing or cannot be read ends the start with its reason. Then, unless the run is headless, it opens the window (`src/window.cpp`): SDL's video, a window that defaults to the menu’s size, and its renderer made by `oa::app::RendererHost::create`, which walks SDL's render drivers as the other game does. While that menu runs, the start activates the Kingdoms extension table ([extension/README.md](extension/README.md)). No extension is registered in this build, so the War Room entry stays closed and the printed report does not name it.

On both main menus the books open [Library on Games](../../../docs/library.md#games)
and the gear opens [Settings](../../../docs/settings.md#settings-in-kingdoms)
in Kingdoms colours. Both sit on the map at the top right. The lower-left
arrows appear when both full games are ready and the command line leaves
switching unlocked. They ask before changing games, with Cancel selected.
Play closes Kingdoms and starts Total Annihilation in the same process.
Settings keeps accepted choices only for this run of Kingdoms. They are
not yet applied to the game or saved.

Tab, Right and D-pad Right cycle through arrows, books and gear. Left
reverses the order. Each gold face is 32 points across and accepts a
click or tap in a 44-point square. Hover and focus use the original
`HelpText` line. Enter, Space or A activates the mark. Escape or B
dismisses the dialog and returns focus to its mark.

The startup report and screen reader use the same controls, in order.

| Report ID | Name | Hit area in menu points |
| --- | --- | --- |
| `oa.game-switch` | Play Total Annihilation | 6,384 to 49,427 |
| `oa.library` | Library / Games | 542,60 to 585,103 |
| `oa.settings` | Open Annihilation settings | 590,60 to 633,103 |

The shell honours `--resolution` for the window and OA dialogs.
The main menu retains its own canvas. With a window the renderer fits
it to the requested size. A headless menu snapshot keeps the original
dimensions until a dialog opens.

F2 or Start previews a pause menu. Hover Play the Machine for skirmish or Play an Opponent for multiplayer. Otherwise the single-player menu opens. Its OA medallion beside Resume opens Games with all actions locked. Resume, Escape and B return to the main menu. These are the installed dialogs, but this start cannot play a match yet.

The menu's pointer and keys (`src/menu_input.cpp`): the menu's controls are built as the core's window records (`KingdomsUiBlock` for the desktop, the frontend's `HelpPrefix` for the menu's panel, one `KingdomsWindow` per control with its rectangle, flags, name, state, sound row and help caption) in a small store of their own, and each event is routed through the toolkit's shared `ops::desktop_route` over the gui module's `ToolkitAccess`, reached through the gui module's plain calls (`oa/kingdoms/ui/gui/desktop_routing.hpp`), since the start may not use the toolkit's headers itself: the deepest window under the pointer becomes the hover (`window_hit`), a press goes to the window the panel's `window_child_at` reports, the focus moves by `window_focus_target`, and a window other than a plain button takes the pointer through `gui_is_hit_or_manager`.

Options and Exit use the GUI's plain button calls. `press_button` takes capture, shows the pressed face and plays the press sound. A disabled button plays only its disabled sound. While held, `track_button` shows state 1 over the button and state 2 outside. `release_button` drops capture and activates a pressed button only under the pointer, playing its activation sound before the panel hears the click. A pointer event requests a repaint only if the face or help text changes.

PlayStory, PlayPlayer, PlayComputer and Credits are movie buttons that take the pointer only inside their own hit boxes and act when pressed. A key goes to the focus; the panel's key is the frontend's `activate_help_key`, which clicks the control the menu's help text names for Enter or Escape (the main menu names none, so they do nothing) and passes the key on. The help line (`HelpText`) shows the help caption of the hovered control when it is the panel or inside it, centred and wrapped to the line's width regardless of the stored alignment, the game's "to Windows" reading "to the system". Exit ends the game. Credits plays over the menu, which resumes when playback ends. Other unavailable controls are reported after the frame. The menu records button sounds. Movie audio plays through the shared output device unless muted or headless. The cursor is the first frame of `cursornormal` in `anims/cursors.gaf` in that file's colours, drawn with its origin at the pointer over each frame; the pointer rests at 0,0 until it moves.

`--input-events` names a file of device events (`src/input_script.cpp`): a JSON object whose `steps` list holds, for each frame counted from 1, the events of the automation endpoint's input request (`oa::app::automation::decode_input_events`). With a window they are made SDL events in the window (`oa/app/automation` `device_events.hpp`, as the endpoint makes them) and pushed before that frame, so they go the way a device's do; without one, points in the game's space, fingers, pad buttons and keys with their key code go to the menu directly. The optional `menu` field selects `mainmenu` or `mainmenu1` (the default). [The switch checks](tests/check_native_switch.py) exercise both menus and all three pause menus with keys, the pad and touch.

Each frame takes the window's events (closing the window ends the run; a lost graphics device makes the renderer and the texture again; the pointer's moves, the left button and the keys with a character code, placed in the frame by `oa::app::convert_event_to_frame`, go to the menu), redraws the menu when a control's state or the help line changed and the cursor when the pointer moved, then presents the frame as the other game presents a 640x480 screen in the standard tier: the frame fills a texture of the host's opaque-layer format (`convert_xrgb`, or `convert_rgb565` on a 16-bit window) only when it changed or the texture was made again, `oa::app::set_frame_presentation` holds it as the Menu scaling setting's default asks, the bars are cleared black, and `oa::app::draw_frame` draws it with the filter `render_policy::frame_filter` picks. The run ends when the window is asked to close, when Exit is clicked, after `--frames` frames, or, headless, after one frame or `--frames` frames. A run with a window that ends before the last of `--frames` frames says so and writes no snapshot.

At the first frame `run` prints the game's name, the number of archives it mounted, `main menu` and the menu's controls, the picture drawn and the frame's size, one line for each control (its name, kind, rectangle, state, the picture it names for that state, a static control's font and text, and what of it is drawn), then the limits of this start: whether the frame is presented in a window and which game modes are available. Unless `--skip-intro` is set, the startup logo plays after MainMenu1 is created. A character interrupts the movie and clears the screen. The app presents the menu again on return. With `--snapshot` the picture the run ends on is written as a binary PPM: with a window, read back from the renderer over the whole window on the last of `--frames` frames; without one, the frame in the window's colours (`write_snapshot`). The runtime uses the default Graphics settings. The shell reads the remembered game and updates it after a switch.

The folder is `Launch::folder` when that is set, and otherwise `OA_KINGDOMS_GAME_DIR`. A folder that does not exist, or that holds no Kingdoms `data.hpi`, does not start. A build without the platform layer opens no window (`src/window_none.cpp`), and only a headless run draws there.

The test `kingdoms-app` checks a start that does not reach the menu, the options a start refuses, a stand-in archive whose menu names no picture, a stand-in folder whose menu's picture is drawn headless and in a window on SDL's dummy driver to the same snapshot, each reason a picture is not drawn, a stand-in folder whose controls (a picture file, a font) are drawn over that picture, and each reason a control's picture or font is not drawn. The test `kingdoms-app-controls` checks font loading across frames, wrapped help and keyed glyph placement, and that a run draws exactly the frames it is given. With the platform layer it also checks the window itself, on SDL's dummy driver: what it presents, read back from its renderer, an unchanged frame not filled again, a reset device's texture made and filled again, black bars, a snapshot that cannot be written, and the close request and quit that end its events. The test `kingdoms-app-data` checks a headless start of an installation when `OA_KINGDOMS_GAME_DIR` names one, and that same stand-in archive when it does not. With an installation, [tests/check_native_start.py](tests/check_native_start.py) runs the game with a HOME of its own: `native-kingdoms-main-menu` opens the window on SDL's dummy drivers, presents three frames and requires exit status 0, the whole report on standard output, nothing on standard error, and a 640x480 snapshot of a pinned SHA-256: the background with Options, Exit, the version text, the books and the gear; `native-kingdoms-main-menu-folder` requires the same picture from a headless start with `--game-dir` and no `OA_KINGDOMS_GAME_DIR`; and `native-kingdoms-refuses-match` requires that a seeded match with a trace is refused with status 2, by name, and writes no trace.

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
mission lists and profile entries. The menu reports what loaded. It cannot
run a match or advance a chapter yet.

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
