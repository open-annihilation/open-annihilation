# Kingdoms unit definitions

Reads every `units/*.fbi` file, and every `unitscb/*.fbi` file when Crusades Balance is selected, into unit definitions and weapon records.

Slot 0 is the empty definition, named None. A file whose copyright sentence does not match, or whose version is 2 or higher, is left out, and a later definition may move into its slot. The year in that sentence is compared as 0000. With no unit section the per-key defaults are not applied and the definition is left out.

Each definition keeps the names of pictures, models, sounds, features and categories the file wrote. The unit's name and description are stored as written. The game shows those two in the player's language, and a caller that shows them looks the wording up. Those references stay unresolved here. A weapon's behavior numbers and its damage categories are stored with the weapon. Adjustment sections are read under the unit section. A short yard repeats its last recognised mark. A footprint of more than 1048576 cells stores no yard, and the rest of the definition still loads.

Target `oa-kingdoms-data-defs-units`, header `oa/kingdoms/data/defs_units.hpp`, namespace `oa::kingdoms::data::defs_units`.

`load_text` parses one file and does not open one. `load_installed` reads one of the two directories. The test `kingdoms-data-defs-units` checks the field rules, and `kingdoms-data-defs-units-data` checks both installed directories.
