# Piece query

A piece's position in the model, that position added to the unit, the centre
of a piece's vertex box, the piece's facing added to the unit's, and the piece
a query script names. Target `oa-sim-piece-query`, header
`oa/sim/piece_query.hpp`, namespace `oa::sim::piece_query`.

The functions are templates over the caller's records. A piece table provides
the piece count, each parent, the offset and the script translation, and the
three angle words. A vertex record provides `x`, `y` and `z` at whatever
offsets that record uses. Piece angles and unit angles are separate types, so
a unit record need not match a piece record. A query takes the caller's own
function: this module names no script.

`model_position` adds a piece's offset and translation, then each ancestor
turns that sum and adds its own through `place_in_parent`. The root's angle
words gain the unit's only when that ancestor has no parent. Z is negated
last. A missing piece is the origin. `world_point` adds the unit position.
`box_center` is the centre of a box the caller already has.
`vertex_box_center` starts a box at the origin and grows it with `grow_box`
over the vertices it is given, without turning them. `piece_direction` adds
the three angle words, wrapping at 16 bits.

The model instance reads its own piece and object records and calls
`model_position`, `place_in_parent`, `turn_point`, `negate` and `grow_box`.
A rebuild that asks for checked integer rotation prepares each ancestor's
three turns once, with `prepare_turns`, and places every point through the
prepared `place_in_parent`. That step leaves the same integers as the plain
one. The match calls `world_point`, `box_center`, `piece_direction` and the
query functions with its own unit.

The test `piece-query` runs the walk, the box and the facing on two record
shapes whose strides and field offsets differ, and checks the query choices.
