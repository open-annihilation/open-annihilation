# Game files

The player's game files, for both games: the folder a game plays from and the
checks of it, the copy in the game's own storage with the installers it reads,
and which Kingdoms folder a start plays. The module has no SDL. The windows
that ask the player are in [src/app/startup](../startup/README.md).

## Game folder

`game_directory.cpp` finds the installation: `--game-dir`, else the
platform's default folder while it is usable (`PlatformHooks`'
`default_game_folder`; a platform's folders may move, so it ranks above
the remembered one and is never remembered itself), else the folder
remembered in the preferences, else the folder dialog
(`game_directory_dialog.cpp` in src/app/startup) until the player picks a usable folder, which
is then remembered. A build without the folder dialog
(`OA_NATIVE_FOLDER_DIALOG` off) never asks: it tells the player which
folders it looked at, why each cannot be played, and the platform's advice
(`missing_game_folder_advice`), else the `--game-dir` advice. A folder that holds no game archives but holds the
installer of the Total Annihilation demo (1997) is usable too:
`demo_installer.cpp` recognises the installer by its size and SHA-256, never
by its name, and unpacks the game data archive it carries, checked by its
SHA-256, into `Games/totala-demo` in the player's Open Annihilation folder
(`--data-dir` names another folder only when the player's folder is not
known), with its `.oa-content` record, where later starts check it and use
it again. An earlier unpack in `demo-1997` of the per-user data folder is
copied from once, sharing disk blocks where the volume can, and left there.
While the archive passes that check the installer is recognised by its size
alone, since only unpacking
reads it. That folder is the installation, with the checked archive as its
only archive whatever else the folder holds, and the folder the player chose
is the one remembered. Temporary files an unpacking that stopped part way
left there are removed on a later start. The installer is only read, never
run; any other program in the folder is refused with a message saying it is
not the release the engine recognises, and a failed unpacking or a full disk
is reported the same way.
`DemoRelease` holds everything that identifies the release, in one place, so
that the tests (`demo_installer_test.cpp`) substitute a synthetic one.

## The copy

- `game_files_import.hpp` (`oa-app-game-files`, no SDL) is the import:
  `game_files_import.cpp` (the files left out, the name check, the plan,
  the space a copy needs, what is installed), `game_files_scan.cpp`
  (listing a source and the `SourceScan` worker), `game_files_run.cpp`
  (the chunked copy and the `ImportRun` worker) and `game_files_state.cpp`
  (the state file, the commit, recovery at the next start, adopting copied
  files, backups). `game_files_import_test.cpp` tests it.
- `content_copy.hpp` keeps the managed copy of a base game and its expansions,
  and names the reader each installer implements: `windows_installer.cpp`,
  `macos_installer.cpp` and `disk_image_source.cpp`.

## Kingdoms

`oa-app-game-files-kingdoms` finds the folder Kingdoms plays and opens the Game files
screen when there is none (`kingdoms_start.hpp`), says what that screen shows of
the game (`kingdoms_screen.hpp`) and drives its check (`kingdoms_check.hpp`).
