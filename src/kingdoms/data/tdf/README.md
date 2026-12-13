# Kingdoms definition text

Target `oa-kingdoms-data-tdf`, header `oa/kingdoms/data/tdf.hpp`, namespace `oa::kingdoms::data::tdf`.

The shared reader parses definition text. How many sections a block holds is `oa::formats::tdf::child_count`. That call takes the block and nothing else.

`document::cut_path_at_last_dot` cuts a path at its last dot, in the caller's buffer. `quickstart::not_implemented_routines()`, `loads::not_implemented_routines()` and `document::not_implemented_routines()` are empty. `not_implemented` prints `not implemented:` and the name it is given, then ends the program.

Movement classes, side records, unit definitions, campaign books and the player's account name are not named here.

`lists::make_wide_node_list` stores a counted string, a mark and that mark's high byte, then an empty list whose head is one 72-byte node linked to itself. `lists::make_narrow_node_list` stores a counted string and the high byte of that string's capacity, then an empty list whose head is one 44-byte node linked to itself, and clears the spare dword. Both release the source string. A share count below 254 keeps the same buffer; 254 and 255 are copied, and release frees a buffer whose count is 0 or 255. `lists::tdf_copy_four_strings` copies four counted strings and does not release them, so a shared buffer's count stays one higher. `lists::not_implemented_routines()` is empty. An unset unlink hook ends the program and names `unlink_wide_node` or `unlink_narrow_node`.

`kingdoms-data-tdf` prints how many routines are not implemented, checks that the three lists are empty, and checks that calling `not_implemented` ends the program and prints the name it was given. `kingdoms-data-tdf-loads` checks that its list is empty. `kingdoms-data-tdf-sections` checks that its list is empty, that `child_count` is called with only a block, and that a path is cut at its last dot. `kingdoms-data-tdf-lists` checks the empty list, a sole buffer, a shared buffer, a copy at share 254 (a 33-byte block), a freed buffer at share 255, an empty wide string, the mark's high byte, the capacity's high byte, the 72-byte and 44-byte heads, and the four-string copy.

`reader::load_campaign_book` loads one campaign book, shows its file name, and advances the selected mission from the saved Victory key. `reader::open_path` reads one definition file. `reader::checksum_body` folds a body. `reader::clear_string_list` and `reader::clear_nested_lists` clear the book screen's string lists. `reader::start_unit_catalogue` starts the unit-catalogue load. `reader::not_implemented_routines()` is empty. An unset call ends the program and names that call. `kingdoms-data-tdf-reader` checks these.
