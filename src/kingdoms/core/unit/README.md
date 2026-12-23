# Kingdoms unit records

The live unit, the unit definition, and the adjustment stored in a
definition. A weapon slot and a definition refer to a weapon with a 32-bit
slot. The weapon record itself is kept with the combat records. These
records belong to Kingdoms. They are separate from the records in
`src/totala/core`. This module does not include that game. The tests include both
games' headers and link both.

`unit.h` compiles as C11 and as C++20. In C++ the types live in
`namespace oa::kingdoms`. The struct tags carry a Kingdoms prefix, so one
program can include both games' records. `unit.hpp` includes `unit.h`.
Target `oa-kingdoms-core-unit` is header-only. Size and offset checks come
from `oa/base/layout.h`.

| Record | Size |
|---|---|
| `KingdomsUnit` | `0x138` |
| `KingdomsUnitDef` | `0x2a4` |
| `KingdomsAdjust` | `0x14`, three inline in the definition |
| `KingdomsWeaponSlot` | `0x1c`, three in `KingdomsUnit.weapons` |
| `KingdomsSight` | `0x20`, `KingdomsUnit.sight` |

Every record is packed. Each record's size and each field's offset are
pinned. A '?' at the start of a comment marks a tentative name. Bytes
between named fields stay in the record so the sizes hold. The movement
class is not laid out here.

The research rows `weaponN_object`, `weaponN_switch_reload` and
`weaponN_flags` are `weapons[N].weapon`, `weapons[N].switch_reload` and
`weapons[N].flags` for N of 0, 1 and 2.

Tests `kingdoms-core-unit-c` and `kingdoms-core-unit-cpp` include both
games' core headers and check the sizes and a handful of field bytes.
