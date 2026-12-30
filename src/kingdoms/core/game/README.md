# Kingdoms match records

The match state, its message ring, seats and sides, the match settings, and the
blocks a seat points at. These records belong to Kingdoms. They are separate
from the records in `src/totala/core`. This module does not include that game. The
tests include both games' headers and link both.

`game.h` compiles as C11 and as C++20. In C++ the types live in
`namespace oa::kingdoms`. The struct tags carry a Kingdoms prefix, so one
program can include both games' records. `game.hpp` includes `game.h`.
Target `oa-kingdoms-core-game` is header-only. Size and offset checks come
from `oa/base/layout.h`.

| Record | Size |
|---|---|
| `KingdomsGame` | `0x19f98` |
| `KingdomsSide` | `0xe0`, sixteen inline |
| `KingdomsPlayer` | `0x110`, eleven inline, ten walked |
| `KingdomsPlayerInfo` | `0x9c`, through `player_info` |
| `KingdomsPlayerPool` | `0x190`, through `float_object` |
| `KingdomsMatchSettings` | `0x25`, its own record |
| `KingdomsMessage` | `0x132`, thirty inline |
| `KingdomsPhaseTimer` | `0x1f0c`, embedded in the match state |

The terrain records in `oa/kingdoms/core/game/terrain.h` connect the map loader,
the picture cache and the ground quads. `KingdomsTerrainLoad` (0x3c) holds the
map dimensions and the joined texture grids. Each `KingdomsGraphicCell` (8 bytes)
selects a 32-pixel square in a source picture by column and row. The match
keeps a `KingdomsTerrainTileSet` (0x10) with one `KingdomsTerrainTile` (0x10)
per texture section, stored by row and column. A `KingdomsTerrainTexel` (4 bytes)
selects the section and square to draw for each graphic cell.
`kingdoms-core-terrain-layout` checks the records and their match fields.

Every record is packed. Each record's size and each field's offset are
pinned. A '?' at the start of a comment marks a tentative name. Bytes
between named fields stay in the record so the sizes hold.

Tests `kingdoms-core-game-c` and `kingdoms-core-game-cpp` include both
games' core headers and check the sizes and a handful of field bytes.
