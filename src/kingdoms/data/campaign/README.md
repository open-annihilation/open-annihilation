# Kingdoms campaign tables and mission unit lists

A campaign file in `camps/` lists missions from `MISSION0` upward and stops at the first missing number. Each mission keeps the name the chapter list shows and the mission file it opens. The table holds 64 missions and the unit list holds 256 names. Both sizes are the engine's: the game sizes its mission list from the count, keeps no unit-name list, and the installed files reach 48 missions and 203 unit names. A file past either table fails to load. The mission count and the shown name come from the shared list (`oa/data/mission_table.hpp`); the other game's table holds 256 missions. The header's campaign side is not part of this table. A per-language mission file, and each side's commander, are not added here. A mission unit file in `missions/` names the units that mission allows, one block per unit, in file order.

Target `oa-kingdoms-data-campaign`, header `oa/kingdoms/data/campaign.hpp`, namespace `oa::kingdoms::data::campaign`.

`load_campaign` reads a campaign table. `load_mission_units` reads a mission's unit names. The test `kingdoms-data-campaign` checks both. `kingdoms-data-campaign-tables-data` reads every campaign and every mission unit list in the Kingdoms installation.
