# Kingdoms combat

Target `oa-kingdoms-sim-combat`, header `oa/kingdoms/sim/combat.hpp`, namespace `oa::kingdoms::sim::combat`.

Two routines are named and have no body yet: `net_send_unit_death` and `net_send_projectile`, in `announcements.hpp` and `src/sim-combat-01.cpp`. `net_send_unit_death` tells the other players that a unit died. `net_send_projectile` creates the shot on this machine and tells the other players where it started. `not_implemented_routines()` names both. `not_implemented` prints `not implemented:` and the name, then ends the program.

One sweep of a player's units, used when a commander dies, has no name yet and is not declared.

A hit told to the owning seat uses record type `hit_record_type` (8). Kind `hit_healing_kind` (12) restores health. Kind `hit_kept_kind` (13) stays on this machine. Transport already stores the nine-byte length for record type 8.

`kingdoms-sim-combat` prints the two names, checks that list, checks the three hit values, and checks that `not_implemented` ends the program and names what it was given.
