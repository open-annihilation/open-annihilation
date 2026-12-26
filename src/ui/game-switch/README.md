# The game switch

What the shell and the running game say to each other about the two games,
with no SDL: a build without the platform layer links it as any other does.

- `SwitchHooks` is what the shell supplies for the duration of one game: the
  request (`OpenRequest`: which game plays, whether both are installed,
  whether the command line chose, where a discovered folder was found), the
  Library's Games rows and a press on one, what the command line asks of
  the window's pixel density (`WindowDensity`), the folder chooser, the
  settings in effect, the shared words in a language as it is chosen
  (`show_language`), the game's copied files (`GameContentHooks`: Settings' Game
  Content, the check at the start and the one before online play), the folder a
  game was found in (`installed`), a new release, from the check to
  the install and the way back, with its windows on the game's own layer
  (`UpdateHooks`, `UpdateScene`), and the package actions. `set_switch_hooks` binds it and an
  empty table detaches it. `switch_hooks` hands the bound table to the
  settings store
  ([settings_store.hpp](../../app/shell/include/oa/app/shell/settings_store.hpp))
  and to the menu's host.
- `current_request` returns the request. `current_games` returns the
  Library's four rows, from the shell or, without one, from the request.
  `press_game` gives an enabled row to the shell and is refused during a
  match, for a run the command line chose and while another row installs.
- `open_menu` returns the OA buttons a menu wears (`Screen`, its `Control`
  marks and what each does, `Action`): Library and Settings on Kingdoms'
  main menu, and Settings alone on a pause menu (`f2_menu`), across from
  Resume. Hit targets are at least
  `minimum_target` points on a side.

- `MenuMarks` (`oa/ui/game_switch/menu_marks.hpp`) keeps the marks of the
  menu on screen: their places, their words, and the one the keys rest on.

The [OA layer](../oa-layer/README.md) draws the marks and hosts the dialogs.
The tests of [src/ui/settings](../settings/README.md) cover this module, and
`kingdoms-app-input` covers `MenuMarks` on Kingdoms' menus.
