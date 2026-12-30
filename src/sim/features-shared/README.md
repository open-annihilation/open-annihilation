# Placing, clearing and burning map features

Both games keep a feature on the map the same way. The anchor cell names the
feature. The other cells of its footprint are covered cells that hold the way
back to the anchor. A model has a record in the feature pool; a still picture
has none until it burns or plays the pictures that end it. The steps in
`oa/sim/features_shared/placement.hpp` and `burning.hpp` are written once
over an access the game supplies. They own no storage. The placement steps
draw no random number, and the fire draws through the access.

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

`burning.hpp` holds the fire, the damage and the end.

- `light` gives a feature with burning pictures a record that plays them. The
  fire spreads once, after half its spark time plus a draw below that half.
  A fire lit on another machine does not spread from here and is not
  announced.
- `spread_fire` tries every other cell of the seven by seven square around
  the fire in row order, then each new cell reached in five steps of twice
  the wind. A flammable feature with no record draws below 100 and is lit
  when the draw is under its spread chance. No other cell draws. The burning
  feature's weapon fires last.
- `burn_out` clears a feature whose fire has ended and places its burnt form.
- `start_ending` starts the pictures of a destroyed or reclaimed picture in a
  new record. A feature without such pictures, and every model, is replaced
  at once.
- `damage` adds a hit to a feature's damage, or lights a flammable feature
  when the hit starts fires. A feature with no record keeps its damage in its
  cell's slot word, and a model keeps it in its record. The feature ends when
  the damage reaches its hit points.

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
| Pictures of a reclaimed feature | the definition's | none: the feature shrinks in a record of the game's own |
| Start of burning pictures | the sequence and its shadow | the picture, then two flames, or a shadow without flames |
| Sound of a fire | `treeburn` at the cell | none |
| Burn weapon | fired by the match | the match's ignition effect |
| Feature damage switched off | the tree death console flag | the match's damage switch |
| A hit in a network game | the match decides who settles it | a guest sends it to the host |
| Announcing a destruction | the match | only in a network game |

Total Annihilation's access is in
[feature-runtime](../../totala/sim/feature-runtime/src/feature_runtime.cpp), with the wreck's
in [match-runtime](../../totala/sim/match-runtime/src/tick_damage.cpp). Kingdoms' is in
[its features module](../../kingdoms/sim/features/README.md).

## Active features

`tick.hpp` saves the next slot before an update can move the current one.
A moving model samples the mean ground height after moving, stops at the
floor and sinks by 11468 in 16.16 units per tick below sea level. Kingdoms
also starts a fade when the floor under a sinking model is zero. Every third
tick a burning picture places smoke using two draws and the current frame,
before the sprite clock advances.

## Tests

`sim-features-shared-placement` runs the recorded scenes in
`tests/placement_scenes.hpp` over the cells and records of
`tests/scene_map.hpp`. `feature-runtime` and `match-effect-hooks` run them
over Total Annihilation's.

`sim-features-shared-burning` runs the recorded fires, hits and ends in
`tests/burning_scenes.hpp` the same way, and `feature-runtime` runs them over
Total Annihilation's. A scene's draws are answered with the values it
recorded. `kingdoms-sim-features-events` runs Kingdoms' own recorded cases
through the same steps.
