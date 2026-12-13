# The Kingdoms game runtime

Starts Kingdoms from its installation, mounts its archives, opens the main menu and says what this start cannot do.

Target `oa-kingdoms-app`, header `oa/kingdoms/app/start.hpp`, namespace `oa::kingdoms::app`.

The module registers its start with `oa_add_game_start` ([cmake/OaGameStarts.cmake](../../../cmake/OaGameStarts.cmake)), so `open-annihilation --game kingdoms` calls `start_from_command_line`. That start takes only the options `honoured_options` lists: `--game`, `--game-dir`, `--skip-intro`, `--mute` and `--preferences-file`. The first other option the command line gives ends the start before anything is read: standard error names it and the exit status is 2. Otherwise the folder goes to `run`.

`run` prints the game's name, the number of archives it mounted, then `main menu` and the menu's controls, then the limits of this start: the intro is not played, the menu is not drawn, and no skirmish, campaign, saved game, sound or network game can be started. It does not open a window. The intro stays unplayed whether or not `--skip-intro` was given, no audio device is opened, and no preferences file is read or written.

The folder is `Launch::folder` when that is set, and otherwise `OA_KINGDOMS_GAME_DIR`. A folder that does not exist, or that holds no Kingdoms `data.hpi`, does not start.

The test `kingdoms-app` checks a start that does not reach the menu, the options a start refuses, and a stand-in archive that reaches the menu. The test `kingdoms-app-data` checks an installation when `OA_KINGDOMS_GAME_DIR` names one, and that same stand-in archive when it does not. With an installation, `native-kingdoms-main-menu` runs the game and requires exit status 0, the whole report on standard output and nothing on standard error; `native-kingdoms-main-menu-folder` requires the same with `--game-dir` and no `OA_KINGDOMS_GAME_DIR`; and `native-kingdoms-refuses-match` requires that a seeded match with a trace is refused with status 2, by name, and writes no trace. Both run [tests/check_native_start.py](tests/check_native_start.py) with a HOME of their own.
