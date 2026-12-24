# Kingdoms map features in a battle

Target `oa-kingdoms-sim-features`, header `oa/kingdoms/sim/features.hpp`, namespace `oa::kingdoms::sim::features`.

A Kingdoms feature-animation record is `feature_anim_bytes` long, 96 bytes. `OA_KINGDOMS_FEATURE_ANIM_COUNT` of those records fill the block the match allocates. A link that ends a list is `feature_link_none`: all ones in the 16-bit link, and all ones in the 32-bit head.

The next link is the record's first 16-bit field and the previous link is the field after it.

The three heads are fields of the match. `active_list` is `KingdomsGame.feature_index`: a taken slot is linked there. `settled_list` is `KingdomsGame.feature_slot`: a slot that has stopped is linked there. `free_list` is `KingdomsGame.feature_extra`: a removed slot is linked back there. The free head is an unsigned word. A move reads and writes it as a signed index.

`FeatureAnimation` is one record: `next` at the first 16-bit field, `prev` at the next, then the bytes the list move does not read. `sim_unlink_feature_slot` takes that record off the list that holds it and pushes it onto the 32-bit head the caller passes. The heads it searches are `active_list`, `settled_list` and `free_list`, in that order. The free head is read and written as a signed index. A slot is indexed as it is given.

`pool_not_implemented` is empty, and `not_implemented_routines()` returns it. `not_implemented` prints `not implemented:` and a name, then ends the program.

`kingdoms-sim-features` prints that empty list and the parameters, checks the record size, the link and the three heads, checks that `not_implemented` ends the program and names what it was given, and checks the list move on hand-built lists.

## Placing and reclaiming features

Target `oa-kingdoms-sim-features-placement` publishes
`oa/kingdoms/sim/features/placement.hpp`. It depends on orders, which in turn
use the animation pool. The pool keeps the links, the decay timer
(`FeatureAnimation::decompose_time`) and the allowed orders together.

- `sim_find_feature_def` searches the match's live definitions in load order.
  `sim_ensure_feature_def` asks the file owner to add a missing name.
  `sim_link_feature_wrecks` follows the dead and burnt replacements, including
  definitions added during the walk. A blocking, indestructible replacement
  prevents decay. The caller supplies room for each distinct index.
- `sim_command_place_feature` uses the cursor cell. `sim_place_mission_features`
  centres models on their mission cells and leaves pictures at their given
  coordinates. Only the command passes an off-map cell on to placement.
- `sim_nearest_open_feature` checks sacred sites in map order and keeps the
  first at the shortest whole distance. `sim_cluster_shore_records` groups the
  starts and sites for one movement class, then groups their shore points.
  Each unassigned point starts a group with the points it can reach directly.
- `sim_order_reclaim_feature` steers a flyer through its approach and repeated
  passes. The match supplies the goal store, random stream and animation pool.
  Each working pass refreshes the animation's decay timer.

The match must bind the file and console readers, chat and effects. Missing
operations end the program when reached. The caller supplies the two load
progress bytes, cursor cell and per-class group lists.

`kingdoms-sim-features-placement` checks names, placement calls and progress,
replacement cycles and growing tables, shore groups and border walks,
and the flyer's goals, random draws, timer and activity changes.

## Feature changes during a battle

The placement target also publishes these headers under
`oa/kingdoms/sim/features/`.

- `objects.hpp` resolves a point to a feature, finds its centre, takes an
  animation slot, clears a footprint and places the new object. The match
  supplies terrain, definitions, the animation pool, sacred site storage,
  movement cost updates and model and effect services.
  Clearing, placing, replacing and leaving a wreck are
  [the steps both games share](../../../sim/features-shared/README.md), over
  the access in `src/placement_access.hpp`.
  A dying unit uses its corpse, stone or frozen definition. Later wrecks
  follow the chain of dead features. The anchor includes the corpse offset
  while the water test uses the unit position. Land models receive a decay
  timer. Underwater models sink unless the unit has the feature trait.
- `events.hpp` handles burning, destruction, reclaim, replacement and damage.
  Lighting a feature, spreading its fire, burning it out, damaging it and
  starting its death pictures are
  [the steps both games share](../../../sim/features-shared/README.md). A
  reclaimed feature shrinks in a slot of Kingdoms' own.
  The match supplies session and seat lookups, message delivery, sequence
  setup and ignition effects. A local feature change uses the six-byte
  match record. A request to the host carries eight bytes.
- `scatter.hpp` supplies `net_send_area_tile_damage` for
  `map::ImpactHooks::scatter_wide`. Bind the impact context to the match's
  `combat::ShotEnv` and its `feature_events` to `FeatureEvents` for the same map.
  The walk is [the one both games share](../../../sim/projectiles-shared/README.md).
  It visits both occupants before the feature. It uses the supplied
  score function when present and combat's damage calculation otherwise.
- `scan.hpp` runs the visible features' sound timers. `update.hpp` advances
  the picture cursors and the active list, including fire, sinking, falling
  and decay. The match resolves sequences, models, effects, sight and audio.
  The effects and simulation random streams advance independently.
- `picture_cursor.hpp` loads, stores, binds and steps a packed picture cursor
  with the shared animation clock. The map features, the world effects and the
  model pictures all use it. The caller passes the resolved sequence.
- `archive.hpp` writes the definition names and three feature lists to the
  saved battle. Loading resolves saved indices, links replacements, then
  places static pictures, animating pictures and models in that order.
  The caller supplies the scratch arrays and the definition file lifetime.
  `saved_features_fit` tells beforehand whether a match can hold the lists
  and whether every feature lies on the map.

Each header but `picture_cursor.hpp` has a matching test in this module; the
tests of the units that play a picture cover that one. The tests check calls and
changes to match records, including a wide impact through the map dispatcher
and restoring a battle with a different definition order.
