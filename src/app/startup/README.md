# Start

What every start of the program does before a game runs, and between two
games: it finds or locates a game, sets one up, shows progress and reads the
settings a window needs. [src/app/game-files](../game-files/README.md) holds the
files' side of it, without a window. Each function reads the command line as
`StartOptions` ([shell](../shell)), the part of it that every game shares.

- `run_games.hpp` runs the games of one launch, one after another
  (`oa-app-startup-run`, below).
- `setup_before_game.hpp` is the first set-up: language, the games and the
  copying, in the window that then becomes the game's.
- `game_locate.hpp` has a row for each game with what differs between them as a
  start looks for its files, and `locate_game`, which asks the player.
- `game_content_rows.hpp` fills Settings › Game Content.
- `library_demo_download.hpp` brings a demo in for the Library and the set-up.
- `long_work.hpp` runs work beside a progress dialog.
- `launch_window.hpp` draws the frame a window shows while it has nothing else.
- `window_handover.hpp` keeps a window open from one part to the next.
- `start_settings.hpp` reads the settings a window opens with, and
  `graphics_card.hpp` asks the system for the graphics card they name.
- `mod_install_watch.hpp` catches the files the system opens in the game.

## The run of the games

`run_games` decides which game a launch plays, runs the first set-up and the
picker (`game_picker_window.hpp`) before it, and starts one game after another
in one process until the player quits. What differs between the games' turns is
a `RunRow`: how a game's menus are bound, which folder it plays and its start.
Kingdoms' is `kingdoms_turn.cpp`. The program gives the usual game's, Total
Annihilation's, in the `RunRequest`, with what only the program can make: the
renderer of a battle and network play's options.

The games themselves are listed once, by `known_games()` in
[`identity.hpp`](../../platform/preferences/include/oa/platform/preferences/identity.hpp).
`GameId` is a game's place in that list and the index of every table here. The
ids, the preference keys and the Library's slots come from it.

- `game_library.hpp` (`GameLibrary`) holds the installed games and demos across
  the turns. It is the `GameServices` both games are started with
  ([src/ui/game-switch](../../ui/game-switch/README.md)).
- `host_display.hpp` (`HostDisplay`) opens the window and its renderer for a
  screen that shows before a game's own runtime.
- `opened_files.hpp` hands the files a start carries to a copy already running,
  or keeps the instance lock, and registers the file types once a process.
- `player_folder.hpp` finds the player's own folder and settles what a stopped
  install left there.
- `setup_script.hpp` reads the presses an `--input-events` file gives the
  picker and the set-up.

## Game folder

`find_game_directory` (`game_directory_dialog.cpp`) resolves the folder through
[src/app/game-files](../game-files/README.md), which also holds the
checks of a folder, the copy and the installers.

A place to copy a game from is always asked for in the in-engine locator
(`locate_game` in `game_locate.cpp`): the system's folder dialog marks no disk
image and no installer. For a folder to play, where the locator is offered, it
asks instead of opening the system's folder dialog (`folder_chooser_screen.*`, over the model in
src/ui/folder-chooser). The player browses places, found installs, volumes
and launcher prefixes, and the column says what each folder or file is.
Touch, a pointer, the keys or a gamepad drive it. On the desktop the system's
dialog stays a button on that screen. Steam's Game Mode does not offer the
button and never opens the dialog. Like the Game files screen, the chooser is laid out, hit
tested and focused by the UI kit, so every OA screen is one UI stack, and it
reads the window, shows its frame and reads the pointer through the same
window-pixel code (`window_pixels.*`, below); its gamepad handling is its
own. `folder_chooser_offered` says whether it may show, and
`run_folder_chooser_until_resolved` runs it before the Game files screen. Resolution looks for folders where Steam, Heroic and Lutris
put Total Annihilation (the module in src/platform/game-installs)
after the remembered folder; one usable folder is used and remembered
(`GameDirectorySource::found`), and the main menu says once where it was
found (`found_install_notice` of src/platform/game-installs). A folder the chooser picks is inspected by
`take_chosen_folder`.

## Game files screen

Where the platform brings game files into the game's own storage (on a
phone or a tablet, whose apps cannot read the player's installation where
it is), it installs `GameFilesHooks` (`game_files_hooks.hpp`, in
`oa-app-shell-input`): its file picker, listing and copying the chosen
files, free space, time to finish a copy away from the screen, device
backups and its own words. The desktop installs none, so
`game_files_import_offered` is false there and nothing below runs. Where
they are installed, resolution reports a missing folder in
`GameFilesNeeded` instead of a notice, and the Game files screen opens on
the game's window ([docs/game-files.md](../../../docs/game-files.md)).

- `game_files_screen.cpp` runs the screen's loop and controller over the
  model of [src/ui/game-files](../../ui/game-files/README.md);
  `game_files_paint.cpp` paints its layout with the touch controls' painter
  and the bundled fonts; `game_files_dialog.cpp` hosts the Language
  settings over it, placed by the OA layer's rule over the screen's
  viewport (`kit::layer_viewport`): the scale the Interface size in effect
  chooses, or the Auto scale, held to what fits Compact's dialog, the size
  class of the points left over, centred.
- `game_files_check.cpp` is `--check-game-files`: scripted hooks, the route
  driven by taps and keys, pictures of each step and the verdict line.
- `window_pixels.hpp` holds the rest of the window-pixel path the Game files
  screen and the folder chooser share: `read_window_viewport` reads the
  window's canvas (its pixels, the pixels a window point holds and the safe
  area), `WindowFrame` shows a painted frame on the window in its own pixels
  through a texture it keeps, and `read_pointer` reads fingers, the pointer
  and the wheel as one press in canvas pixels (`WindowPress`), with
  `touch_screen`, `press_scrolls` (a press over the rows that becomes a
  scroll), `canvas_point` and the drag and wheel distances. What a press
  does, and which touch devices a screen takes, stay each screen's.
