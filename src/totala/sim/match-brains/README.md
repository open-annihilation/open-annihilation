# Match brains

This module binds a Total Annihilation match to the [shared brain host](../../../sim/brains/README.md).
It owns the live seats, delivers events and turns, watches recorded players and
handles saves, reloads, reports and shadow comparisons. Link `oa-sim-match-brains`
for these entry points.

`match_seat_hooks` fills the same table that Kingdoms fills for a tool seat.
The table points at the seat so logging and shadow recording can replace the
computer player's callbacks after binding. A bare world uses `world_seat_hooks`
without the live match's contacts, reporting or replay state.

The binder reads units, definitions and terrain in place. Movement regions
belong to the seat that asked for them. The Lua host owns argument checks,
work charges and the lifetime of the sandbox.
