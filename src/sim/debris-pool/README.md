# Flying-piece pool

The hundred whole pieces an explode throws. Both games keep a pool of that
size and the same flag bits. The piece record supplies the stride and the
position of every field the step reads. The caller supplies the gravity,
whether a landing bounces, and what a landing or a splash plays.

## Entry points

`oa::sim::debris_pool` is header-only.

- `find_free_slot` returns the first slot whose live flag is clear, or -1.
- `claim_slot` copies the caller's whole record into that slot. A flag mask
  the caller passes refuses a piece, which is how a shattering piece stays
  out of the pool. The unit, the model and any emitter are fields of that
  record; the pool does not read them.
- `settle_piece` counts the lifetime down, moves a piece that is still clear
  of the ground, and ends one that has landed or gone under the sea line.
  The caller says whether the piece is above the sea and whether the ground
  is still clear, because those comparisons read the caller's own records.
  A caller that bounces halves the horizontal velocity and reflects half the
  fall, and keeps the piece while the reflected rise is above `rest_speed`.
  A caller that does not bounce ends the flight on contact. `on_land` and
  `on_water` play the effect. `on_moved` runs after a piece that was clear
  of the ground has moved, so a caller can step an emitter it stored.
- `settle_slots` settles every live piece in order and clears each spent one.
- `release_slot` and `release_all` clear live slots after the caller drops
  what the piece owned.

The spin words take the rates one axis along: the first word takes the
second rate, the second word the third rate, and the third word the first
rate.

## Callers

The effect particles pass their own piece record, bounce a landing, and
play the landing explosion or the splash from the functions they pass.
Another caller passes its own piece type, its own field positions, and its
own choice of bounce and effects. No record size is fixed here.

## Tests

`debris-pool` runs the pool on two made-up piece records whose sizes and
field positions differ, including a velocity and position type whose axes
sit at different offsets. The same moves come out of both.
