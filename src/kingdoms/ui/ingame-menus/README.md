# Menus opened during a Kingdoms battle

Target `oa-kingdoms-ui-ingame-menus`, header `oa/kingdoms/ui/ingame_menus.hpp`, namespace `oa::kingdoms::ui::ingame_menus`.

Sixteen routines are named and have no body yet, in `battle_menus.hpp` and `src/ui-ingame-menus-01.cpp`. `not_implemented_routines()` names them. `not_implemented` prints `not implemented:` and the name, then ends the program.

The named screens are the paused banner, the leader board, the battle menu, the game information sheet, the settings rows, diplomacy, multiplayer control, the exit menu, the reject dialogue, and the save and load list. The save list shows the selected save's side, map, game time and radar picture, and it saves, loads, deletes or cancels.

Seven actions on these screens have no engine name yet and are not declared: destroying the battle menu, asking whether its parent is enabled, hiding it, showing it, marking it closed, refreshing the save list, and destroying the save screen.

The notice that a game search is running belongs with the lobby. The player dialogue opened from the campaign book belongs with the campaign screens. Neither is in this library.

The description every Kingdoms save carries is already published by the saved-game library. This library does not repeat it.

`kingdoms-ui-ingame-menus` prints the sixteen names, checks that list, and checks that `not_implemented` ends the program and names what it was given.
