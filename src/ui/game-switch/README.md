# The game switch

What the shell and the running game say to each other about the two games,
with no SDL: a build without the platform layer links it as any other does.

- `GameServices` is what the engine does for the game that runs, whichever game
  that is. The game's start is given one as a reference and hands it on to
  whatever needs it; there is no global to ask. It holds a few values (the
  request, `OpenRequest`, and the settings in effect, which Kingdoms keeps in
  step with what it stores). The rest are functions, and a class that leaves
  one out does not compile. The header says what each does. The program has one implementation,
  `GameLibrary` ([src/app/startup](../../app/startup/README.md)), whose
  `updates` are `ShellUpdates` ([src/app/update](../../app/update/README.md)).
  Tests give a game `oa::test::QuietGameServices`, and `game-boundary` refuses
  that one, or a second implementation, outside them.
- `games` returns the Library's four rows, and `requested_games` those a
  request alone tells of. `press_game` gives an enabled row to the shell and is refused during a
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
