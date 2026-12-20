# Unit slot layout and choice

`oa-sim-unit-slots-shared` (`oa/sim/unit_slots_shared.hpp`, namespace
`oa::sim::unit_slots_shared`) holds the unit-pool steps both games play the
same way. Each game supplies its own records and its own test for an occupied
slot, so a step is written once over both.

- `pool_slot_count` is the pool size: one window per seat, plus the spare
  slot 0.
- `slot_window` is one seat's inclusive window: window `rank` starts at
  `rank * per_player + 1`. Each game lays its windows out in its own seat
  order and stamps its own fields on the slots.
- `seat_before` is one seat's order test: by id the smaller id comes first,
  compared unsigned; otherwise the seat that sits earlier comes first. Equal
  keys are not before each other.
- `order_seats` orders seats in place on that test. Equal seats keep the
  order they were in.
- `count_matching` counts the slots in a window that the caller's test
  accepts. Each game supplies its own test.
- `explicit_slot` takes the slot an exact request names when it lies in the
  window and in the pool and is free.
- `clear_slot` empties a dead unit's slot: it sets the type index to 0, clears
  the flag bits the game names and points the unit at the first type record.
- `release_from_owner` takes one unit off its owner's count and says whether
  it was the last.
- `nth_free_slot` takes the free slot at one place among the window's free
  slots. A place of 0 is the first free slot; a game that picks a free slot
  by a draw supplies the place its draw gives.

These steps are shared, with each game's own part kept as a parameter:

- Opening the pool. Both games size and clear the same three stores (the
  units, the hot units at 20 bytes each, and the hot radar at 100 bytes
  each), collect the ten seats, order them on the shared test, then cut the
  windows by rank with `slot_window`. One game gives a seat whose window
  does not fit no range; the other ends the program. Each game stamps its
  own fields on the slots and keeps the stores the caller supplies.
- The count against a type's build limit. Both games walk the seat's window
  before they choose a slot and count the matching slots with
  `count_matching`. One game counts a slot by its type alone; the other
  counts a live unit of that type that is not held.
- A dead unit's slot becoming free, the last step of a unit's removal. Both
  games clear the slot with `clear_slot` (the type index, the live bit and the
  two flag bits 0x30; the unit then points at the first type record) and take
  the unit off its owner's count with `release_from_owner`. The live bit is
  0x10000000 in one game and 0x01000000 in the other, which also clears its
  dying bit, 0x10000000; the first also clears its pending death, sets the
  health to 0 and notes the tick for a mod's reuse delay. When the count
  reaches zero, each game makes its own calls. One game leaves a count that is
  already zero alone; the other takes one off it all the same.

These stay in each game, because the routines differ:

- The draw itself, and what counts as occupied. One game picks a free slot
  by a 15-bit draw and counts a slot with no live unit; the other takes the
  first free slot and counts a slot with no type, and a mod's rules may hold
  a slot back after a death.
- Closing the pool. Both games end every unit, then free and clear the same
  three stores; one game also clears one more field. That routine has no
  body in one game's engine module, so there is nothing there to fold.
- Ending every unit. Both games walk the whole pool. One game calls one
  kill with kind 8 for each slot that holds a type; the other stops each
  live unit's orders, then removes a dying unit or announces the death with
  kind 10.
- The motion record a unit that moves receives. Both games allocate a record,
  construct it, and store it on the unit. One game then copies a 16-bit field
  of the type, its build angle, onto the unit as its heading; the other copies
  nothing. How the record is held afterwards is each game's own storage.
