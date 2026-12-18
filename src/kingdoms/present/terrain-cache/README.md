# Kingdoms terrain kept ready to draw

Graphic units of Kingdoms terrain, decoded when the view asks for them and kept in a cache sized for the machine.

Target `oa-kingdoms-present-terrain-cache`, header `oa/kingdoms/present/terrain_cache.hpp`, namespace `oa::kingdoms::present::terrain_cache`.

A graphic unit is 32 by 32 pixels. The map names a JPEG for each unit (`terrain/%08x.jpg`) and where in that picture the unit sits. `Cache` reserves a fixed number of slots, one platform budget from [the Kingdoms budgets](../../../../docs/development/kingdoms-budgets.md). A drawn match keeps at most `slots_for` graphic units of ground. One uploaded section is `graphic_units_per_section` (64) of those units, and a section the camera has not asked for is not decoded. The Windows XP and Pi 2 row keep 2,048, a Raspberry Pi 4 keeps 4,096, an iPhone or iPad keeps 8,192, and a desktop keeps 16,384. The ground-only snapshot asks for the cells in its view, which is inside every one of those rows. A unit that is already kept is not decoded again. One request decodes each missing JPEG once, stores the 16-bit samples of the units that JPEG covers (`picture_sample`), and drops the JPEG. A request that gives the map's palette (768 bytes of red, green, blue) has each JPEG drawn in those 256 colours with Floyd-Steinberg dithering over the whole picture, as the game draws a map's ground, and keeps the samples of those colours. A cache serves one palette. A full cache drops the units least recently asked for.

The slots are reserved when the cache is created. `reserved_bytes` is that reservation. `resident_bytes` is the samples of the units currently kept. A 16-bit picture of the whole of `castle.tnt` is `castle_whole_picture_bytes` (151,519,232). Every platform's cache ceiling is below that.

`kingdoms-present-terrain-cache` checks samples, reuse, eviction and slot sizing. The two `kingdoms-terrain-cache-castle` data tests measure cold decode, warm lookup and peak process memory on the same window with 4,096 and 16,384 slots. The budgets page separates these measurements from whole-frame and battle targets.
