# Placing and clearing map features

Both games keep a feature on the map the same way. The anchor cell names the
feature. The other cells of its footprint are covered cells that hold the way
back to the anchor. A model has a record in the feature pool; a still picture
has none. The steps in `oa/sim/features_shared/placement.hpp` are written once
over an access the game supplies. They own no storage and draw no random
number.

- `clear` removes the feature covering a cell. It releases the record, empties
  the anchor and the cells still covered, and reports the footprint.
- `place` clears the footprint in row order, takes a record for a model,
  writes the anchor and then the covered cells. When a covered feature may not
  be removed, or the pool is full, nothing is placed and the cells cleared so
  far stay empty.
- `replace` swaps a feature for its dead or reclaimed form. The new model
  takes the old one's position and turn, which are read before the old record
  is freed, because the next claim takes that same record.
- `place_wreck` follows the dead forms from a unit's first wreck and places
  the one its level names. A model where the ground is at or below sea level
  sinks and does not smoke. The caller starts the smoke of any other wreck,
  also when the placement was refused.

## What each game supplies

| | Total Annihilation | Kingdoms |
| --- | --- | --- |
| First word that names no definition | `0xfffb` | `0xfffa` |
| Placing seat | plot flag bits 3 to 6 | the plot's metal byte |
| Reclaimed form | the definition's | none |
| Reclaim of an indestructible feature | refused | clears it |
| Before a removal | nothing | retires the anchor's sacred sites |
| After a placement | starts a vent's smoke | adds a sacred site |
| Wreck at rest | nothing | starts its decay |
| A cell, word or slot out of range | gives null, and the step stops | used as it is given |

Total Annihilation's access is in
[feature-runtime](../feature-runtime/src/feature_runtime.cpp), with the wreck's
in [match-runtime](../match-runtime/src/tick_damage.cpp). Kingdoms' is in
[its features module](../../kingdoms/sim/features/README.md).

## Tests

`sim-features-shared-placement` runs the recorded scenes in
`tests/placement_scenes.hpp` over records of its own. `feature-runtime` and
`match-effect-hooks` run them over Total Annihilation's.
