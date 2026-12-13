# Kingdoms combat records

Weapons and their behaviors, shots, damage categories, explosions, damage
flames, effects and their emitters, and features. These records belong to
Kingdoms. They are separate from the records in `src/core`. This module does
not include that game. The tests include both games' headers and link both.

`combat.h` compiles as C11 and as C++20. In C++ the types live in
`namespace oa::kingdoms`. The struct tags carry a Kingdoms prefix, so one
program can include both games' records. `combat.hpp` includes `combat.h`.
Target `oa-kingdoms-core-combat` is header-only.

| Record | Size |
|---|---|
| `KingdomsWeapon` | `0xd8` |
| `KingdomsMeleeBehavior` | `0x4`. Line-of-sight mind control, turn to stone, turn to frozen, and plain line of sight are this record |
| `KingdomsBallisticBehavior` | `0xc`. A dropped ballistic is this record |
| `KingdomsLightningWeapon` | `0x38` |
| `KingdomsFlameWeapon` | `0x2c` |
| `KingdomsRemoteBehavior` | `0x30`. An earthquake remote is this record |
| `KingdomsHailBehavior` | `0x38`. The remote fields, then hail duration and rate |
| `KingdomsRemoteBolt` | `0x45`. Remote mind control and turn to frozen |
| `KingdomsGuidedBehavior` | `0x8` |
| `KingdomsWanderingBehavior` | `0x1c` |
| `KingdomsDamageHeader` | `0x14` |
| `KingdomsDamageNode` | `0x18` |
| `KingdomsShot` | `0xdc` |
| `KingdomsShotPool` | `300 * 0xdc` (66000). The count of shots in use is kept beside the array |
| `KingdomsExplosionClass` | `0xc` |
| `KingdomsDamageFlame` | `0x4`, one sequence |
| `KingdomsDamageFlamePool` | `0x8`, the count and the list. Three lists: smallflame, mediumflame, largeflame |
| `KingdomsEffect` | `0x65a` |
| `KingdomsEmitterBurst` | `0x34` |
| `KingdomsEmitterLightning` | `0x41` |
| `KingdomsEmitterSpray` | `0x44` |
| `KingdomsFeatureCursor` | `0xc`. A feature holds one for the picture sequence and one for the shadow |
| `KingdomsFeature` | `0x140` |

Every record is packed. Each record's size and each field's offset are
pinned. A '?' at the start of a comment marks a tentative name. Bytes
between named fields stay in the record so the sizes hold.

Tests `kingdoms-core-combat-c` and `kingdoms-core-combat-cpp` include both
games' core headers and check the sizes and a handful of field bytes.
