# Saved Kingdoms games

Target `oa-kingdoms-data-persist`, header `oa/kingdoms/data/persist.hpp`, namespace `oa::kingdoms::data::persist`.

The engine's bank and block codec live in a module of the other game's tier today and have to move before this module can use them. This library names the description every Kingdoms save carries, `savegame_description`, which is `Kingdoms Saved Game v1`.

One unit, `include/oa/kingdoms/data/persist/save-01.hpp` and `src/save-01.cpp`. It declares no routine. `not_implemented_routines()` is empty. `not_implemented` prints `not implemented:` and the name, then ends the program. Both live in `src/persist.cpp`, which this module's umbrella owns.

A command-line save passes the description `Generic Game Description` and game id `0x29a` to the section writer. The directory that save is written into is one of several things still missing. The sight grid and the wording of the optional listing beside a save are not supplied here. The list of saved games on the load screen belongs to `src/kingdoms/ui/ingame-menus`.

`kingdoms-data-persist` prints how many routines are not implemented and checks that a call ends the program and names what was called. `kingdoms-data-persist-saves-data` reads the suite's `kingdoms-saves` resource: `OA_REGRESSION_RESOURCES/kingdoms-saves` when that variable names it, otherwise the sibling of `OA_KINGDOMS_CORPUS_DIR`, otherwise `~/open-annihilation/regression-resources/kingdoms-saves`. It unpacks each save's name pool and checks that description against `savegame_description`. It skips when that folder is not installed.
