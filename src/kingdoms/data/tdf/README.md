# Kingdoms definition text

Target `oa-kingdoms-data-tdf`, header `oa/kingdoms/data/tdf.hpp`, namespace `oa::kingdoms::data::tdf`.

The shared reader parses definition text. How many sections a block holds is `oa::formats::tdf::child_count`. That call takes the block and nothing else.

No routine of this module is named. `quickstart::not_implemented_routines()`, `loads::not_implemented_routines()` and `document::not_implemented_routines()` are empty. `not_implemented` prints `not implemented:` and the name it is given, then ends the program.

Movement classes, side records, unit definitions, campaign books and the player's account name are not named here.

`kingdoms-data-tdf` prints how many routines are not implemented, checks that the three lists are empty, and checks that calling `not_implemented` ends the program and prints the name it was given. `kingdoms-data-tdf-loads` checks that its list is empty. `kingdoms-data-tdf-sections` checks that its list is empty and that `child_count` is called with only a block.
