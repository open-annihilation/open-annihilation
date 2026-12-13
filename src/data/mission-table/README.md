# Mission tables

The leading `MISSION` blocks of a campaign document, used by both games. The list runs from `MISSION0` and stops at the first gap or at the caller's table size. A mission's shown name is the language word joined to `missionname` when that field is present, otherwise `missionname`, otherwise "Error -- Unnamed Mission".

Target `oa-data-mission-table`, header `oa/data/mission_table.hpp`, namespace `oa::data::mission_table`.

`count_missions` counts the list. `mission_title` and `mission_file` read one block. The test `data-mission-table` checks the gap, the language name and the unnamed sentence.
