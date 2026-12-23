# Kingdoms unit definitions

Reads every `units/*.fbi` file, and every `unitscb/*.fbi` file when Crusades Balance is selected, into unit definitions and weapon records.

Slot 0 is the empty definition, named None. A file whose copyright sentence does not match, or whose version is 2 or higher, is left out, and a later definition may move into its slot. The year in that sentence is compared as 0000. With no unit section the per-key defaults are not applied and the definition is left out.

Each definition keeps the names of pictures, models, sounds, features and categories the file wrote. The unit's name and description are stored as written. The game shows those two in the player's language, and a caller that shows them looks the wording up. Those references stay unresolved here. A weapon's behavior numbers and its damage categories are stored with the weapon. Adjustment sections are read under the unit section. A short yard repeats its last recognised mark. A footprint of more than 1048576 cells stores no yard, and the rest of the definition still loads.

Target `oa-kingdoms-data-defs-units`, header `oa/kingdoms/data/defs_units.hpp`, namespace `oa::kingdoms::data::defs_units`.

`load_text` parses one file and does not open one. `load_installed` reads one of the two directories. The test `kingdoms-data-defs-units` checks the field rules, and `kingdoms-data-defs-units-data` checks both installed directories.

The match overload of `load_installed` uses `net_filter_unit_names` in
`oa/kingdoms/data/defs_units/unit_filter.hpp` before assigning type numbers. It keeps the
available files in stem order. A skirmish with side filtering enabled keeps
the active sides and Monghoul. For a saved game, the match owner supplies
`ui_saved_player_name` to read the saved prefixes. It also supplies
`sim_mission_first_dword` for the game type and resolves player info.

`oa/kingdoms/data/defs_units/mission_units.hpp` exposes the two steps of match setup.
`defs_reload_unit_fbi` refreshes the packed definition table when missing,
marked for reload or switching balance sets after the first check.
`defs_select_mission_units` opens the unit list from mission string five.
It keeps slot zero and enables the first matching definition for each
section name and each side's commander. It leaves the table alone when
there is no list. A list that does not parse or cannot be read ends the
program.

`not_implemented_routines()` lists the player name and mission lookup
required from the match. `kingdoms-data-defs-units-mission` checks
the reload decision, list selection and snapshot order.

The match saves a read-only view of the active packed definitions with
`store_unit_snapshot`. Each byte includes its position in the whole table,
wrapping at 256. Before changing the definitions, `discard_unit_snapshot`
drops the view and resets the check time. The match owns the reservation.
`kingdoms-data-defs-units-snapshot` checks both operations.

`defs_compile_category_mask` in `oa/kingdoms/data/defs_units/expression.hpp`
evaluates category expressions against the active unit and category tables.
Each mask holds sixteen words. A literal space separates words. The parser
groups parentheses first and expands subtraction into intersection with
the complement. It evaluates NOT, AND, XOR and OR in that order, then joins
adjacent operands. Ordinary operands use the empty key after their text is
cleared. Complements use the separate ALL category. The test
`kingdoms-data-defs-units-expression` checks both lookup paths.

The match binds the four target links after assigning the final unit ids.
The 64-byte masks use bit zero of each word for the lowest id in that
group of 32. Names are case insensitive. Equal expressions share a slot
until resolution. That slot remains live after the expression index is
cleared. The definition reader supplies the ALL token for each unit.
