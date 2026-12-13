# Kingdoms definition text

Target `oa-kingdoms-data-tdf`, header `oa/kingdoms/data/tdf.hpp`, namespace `oa::kingdoms::data::tdf`.

The shared reader parses definition text. The section it is on is `oa::formats::tdf::cursor`. How many sections a block holds is `oa::formats::tdf::child_count`. Neither call takes a further parameter.

One routine is named and has no body yet: `tdf_load_quickstart`, in `quickstart.hpp` and `src/tdf-01.cpp`. It loads a quick-start profile. `quickstart::not_implemented_routines()` names it. `not_implemented` prints `not implemented:` and the name, then ends the program.

`src/tdf-02.cpp` (`loads.hpp`) and `src/tdf-03.cpp` (`document.hpp`) register no name. Movement classes, side records, unit definitions, campaign books and the player's account name are not declared here.

`kingdoms-data-tdf` prints how many routines are not implemented and the name, checks that the three lists together are that one name, and checks that calling `not_implemented` ends the program and names it. `kingdoms-data-tdf-loads` checks that its list is empty. `kingdoms-data-tdf-sections` checks that its list is empty and that the shared cursor and child count are called with only a document and a block.
