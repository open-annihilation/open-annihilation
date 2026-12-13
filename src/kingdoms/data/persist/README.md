# Saved Kingdoms games

Target `oa-kingdoms-data-persist`, header `oa/kingdoms/data/persist.hpp`, namespace `oa::kingdoms::data::persist`.

The shared bank already stores a saved game: accounts, fields, blobs, the block codec and the file read and write. This library adds the description every Kingdoms save carries, `savegame_description`, which is `Kingdoms Saved Game v1`.

One unit, `include/oa/kingdoms/data/persist/bank.hpp` and `src/bank.cpp`. It declares no routine. `not_implemented_routines()` is empty. `not_implemented` prints `not implemented:` and the name, then ends the program.

The command-line save uses the shared description `Generic Game Description` and game id `0x29a`. The sight grid, the directory a command-line save is written into, and the wording of the optional listing beside a save are not supplied here. The list of saved games on the load screen belongs to the front end.

`kingdoms-data-persist` prints how many routines are not implemented, checks the description and those shared values, and checks that a call ends the program and names what was called.
