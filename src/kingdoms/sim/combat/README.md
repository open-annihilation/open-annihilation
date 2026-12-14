# Kingdoms combat

Target `oa-kingdoms-sim-combat`, header `oa/kingdoms/sim/combat.hpp`, namespace `oa::kingdoms::sim::combat`.

Three routines are named and have no body yet. The network calls are `net_send_unit_death` and `net_send_projectile`. `net_send_unit_death` tells the other players that a unit died. `net_send_projectile` creates the shot on this machine and tells the other players where it started. The pending `weapon_damage` lookup supplies the damage against one unit. `not_implemented_routines()` lists all three. `not_implemented` prints `not implemented:` and the name, then ends the program.

One sweep of a player's units, used when a commander dies, has no name yet and is not declared.

A hit told to the owning seat uses record type `hit_record_type` (8). Kind `hit_healing_kind` (12) restores health. Kind `hit_kept_kind` (13) stays on this machine. Transport already stores the nine-byte length for record type 8.

`kingdoms-sim-combat` prints the three names, checks that list, checks the three hit values, and checks that `not_implemented` ends the program and names what it was given.

The same library also claims shot slots, fires a weapon, and steps a mind, stone or freeze shot. A spread burst and a smoke puff are handed to the picture calls. `kingdoms-sim-combat-shots` checks those results. Calls this module does not own are named on `CombatCalls`; an unset one ends the program and names the call.
