# Kingdoms terrain kept ready to draw

Kingdoms' ground sections, loaded as they are drawn and kept within the machine's terrain budget.

Target `oa-kingdoms-present-terrain-cache`, header `oa/kingdoms/present/terrain_cache.hpp`, namespace `oa::kingdoms::present::terrain_cache`.

A section is 256 by 256 palette indices, 65,536 bytes. `SectionCache` works on the map's own section list, whose entries the game draws from. The owner's hooks load a section's texture and release it. `keep` holds a section until the next view, so a view larger than the budget stays whole. A section without a picture gives no texture, and the first one of a map is named on the error stream. `borrow` loads one to be read at once. When the next section would pass the budget, the cache drops the one used longest ago that the view does not hold. The match keeps its display's textures this way and the bare map view keeps decoded planes. A map whose sections all fit is loaded whole at the start of a match.

The budget is the shared terrain budget, `oa::present::gpu_world::terrain_budget` ([terrain_pictures.hpp](../../../present/gpu-world/include/oa/present/gpu_world/terrain_pictures.hpp)), and `machine_terrain_budget` gives it for the machine the game runs on. The table of machines (`budget_for`, `host_platform`) holds the [frame time and process memory](../../../../docs/development/kingdoms-budgets.md) each allows a battle.

`kingdoms-present-terrain-cache` checks which sections are loaded, held and dropped, and the table. `kingdoms-terrain-cache-castle-data` measures a cold window of `castle.tnt`, a second pass over it and peak process memory.
