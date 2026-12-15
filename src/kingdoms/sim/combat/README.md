# Kingdoms combat

Target `oa-kingdoms-sim-combat`, header `oa/kingdoms/sim/combat.hpp`, namespace `oa::kingdoms::sim::combat`.

For a seat simulated here, the match sends the death before applying it locally. The Killed script may change its percentage, wreck and kind. An unfinished unit leaves no wreck. When MonarchDeath is on, losing a monarch can remove the rest of the seat's units, including units already dying.

A projectile takes a shot slot before spending mana. Its behavior places it and decides whether the other players hear about it. The RockUnit call follows even when the shot stays local. The match supplies the slot position, target lookup, mana calls, explosion, local hit effects and network calls through `Announcements`. A missing required call ends the program with its name. The pending `weapon_damage` lookup supplies the damage against one unit.

A hit told to the owning seat uses record type `hit_record_type` (8). Kind `hit_healing_kind` (12) restores health. Kind `hit_kept_kind` (13) stays on this machine. Transport already stores the nine-byte length for record type 8.

`kingdoms-sim-combat` checks death, the player sweep, hit records, healing, projectile creation, the unit-table cleanup flag and the pending routine list.

The same library also claims shot slots, fires a weapon, and steps a mind, stone or freeze shot. A spread burst and a smoke puff are handed to the picture calls. `kingdoms-sim-combat-shots` checks those results. Calls this module does not own are named on `CombatCalls`; an unset one ends the program and names the call.

A lightning shot takes the first effect whose name matches exactly. A flame
shot predicts its destination on the first tick, then emits one particle per
tick from the current weapon piece. Impact stops movement, but emission
continues until expiry. A trail already in flight can outlive its owner.
`kingdoms-sim-combat-trails` checks these paths, the selected slot, the
hovered unit's kill credit and the launch of a flying piece. Lightning uses
the timed launch even without an effect name. Its owner must remain alive
and unflagged on every tick for the shot to keep turning. The match supplies
picture and emitter calls through `FlightHooks` and `TrailHooks`.

`flight.hpp` covers the shot walk, melee footprint, ballistic range, aiming,
and ballistic, falling and timed launches. The shot walk rereads the pool
count after each slot. A timed shot adds the owner's heading on the launch
tick. Contact stops the shot while its particles finish. The launch site
lists sides in load order. Each one-based side slot supplies the side and
a reference to its palette member. A missing slot, side or palette reference
ends play.
`FlightHooks` supplies weapon dispatch, the nimbus picture and the particle
grid. `kingdoms-sim-combat-flight` checks the paths through launch, contact,
expiry and release, including picture order and changes to aim and shot records.

`pulses.hpp` covers hail, conversion and freeze beams, and wandering shots.
Hail can still strike for twenty ticks after the last burst. A beam revisits
the area every five ticks, picking a point near its owner when no foreign unit
qualifies. A wandering shot moves before changing direction, and keeps moving
while its last picture plays. The match supplies the hail list, picture calls
and map visits. Missing calls end play. `kingdoms-sim-combat-pulses` checks
the clocks, draw order, impact handlers and changes to the shot and emitter.

`hits.hpp` handles received hits, paralysis orders and weapon targets.
A change in a weapon's busy bit calls `TargetHooks::clear_weapon_target`.
The match must supply target clearing, the script machine, scripts and spray
effects. A missing call ends play when reached. A lethal hit on a remote
unit can spray blood twice, with HitByWeapon between the sprays.
`kingdoms-sim-combat-hits` checks slot order, target ids, order duration,
health, kill credit, construction progress and the order of effects.
