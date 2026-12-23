# Kingdoms combat

Target `oa-kingdoms-sim-combat`, header `oa/kingdoms/sim/combat.hpp`, namespace `oa::kingdoms::sim::combat`.

For a seat simulated here, the match sends the death before applying it locally. The Killed script may change its percentage, wreck and kind. An unfinished unit leaves no wreck. When MonarchDeath is on, losing a monarch can remove the rest of the seat's units, including units already dying.

A projectile takes a shot slot before spending mana. Its behavior places it and decides whether the other players hear about it. The RockUnit call follows even when the shot stays local. The unit walk and projectiles deduct mana through the same balance check. The match supplies the slot position, target lookup, mana cost, explosion, local hit effects and network calls through `Announcements`. A missing required call ends the program with its name. The match binds `weapon_damage` to `orders::sim_lookup_unit_damage` with its definitions and damage tables.

A hit told to the owning seat uses record type `hit_record_type` (8). Kind `hit_healing_kind` (12) restores health. Kind `hit_kept_kind` (13) stays on this machine. Transport already stores the nine-byte length for record type 8.

Orders query the spell in the unit's current slot. An empty slot fails the target check and counts as inside minimum range. Positive damage calls the spell's range check and returns its whole result. The minimum check uses horizontal distance alone. `kingdoms-sim-combat-aim` checks the three slots, both boundaries and the order of these calls.

`kingdoms-sim-combat` checks death, the player sweep, hit records, healing, projectile creation, the unit-table cleanup flag and the pending routine list.

The same library also claims shot slots, fires a weapon, and steps a mind, stone or freeze shot. A spread burst and a smoke puff are handed to the picture calls. `kingdoms-sim-combat-shots` checks those results. Calls this module does not own are named on `CombatCalls`; an unset one ends the program and names the call.

When a shot ends, a camera following it holds at its last position for the
spell's hold time. The match releases any attached pictures and effects.
The dead shot stays in the pool until the next compaction.

On removal a unit can cast its normal explosion or its self-destruct spell.
Both use the unit's position and seat and the area hit path. Neither occupies
a slot in the projectile pool.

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
and melee, ballistic, falling and timed launches. A melee shot starts at
the live target, the selected ground point or the caster, in that order.
It starts the same smoke clock as a shot leaving a weapon piece or
travelling along the ground. The shot walk rereads the pool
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
Bind this to `sim_clear_weapon_target` with the match's shot environment.
`sim_weapon_target` reads the selected slot, distinguishes ground points
from unit ids and clears a missing, dead or retiring unit through the same call.
An already cleared target does nothing. A changed target signals TargetCleared
when the unit has no weapon selection restriction or the slot is selected.
The match supplies the script machine, scripts and spray
effects. A missing call ends play when reached. A lethal hit on a remote
unit can spray blood twice, with HitByWeapon between the sprays.
`kingdoms-sim-combat-hits` checks slot order, target ids, order duration,
health, kill credit, construction progress and the order of effects.

During placement, `bind_weapon_slots<clear_target>(calls)` installs both
weapon calls on the unit calls table. The match supplies its target clearing
function with the unit calls context. Each target is cleared silently before
an occupied slot becomes busy. Attaching weapons and setting the maximum
reload time follow placement. `kingdoms-sim-combat-slots` checks both calls.

For each simulation tick, call `sim_step_shot_records` with the match's
`ShotEnv`, the loaded weapons in definition order and `ShotWalkHooks`.
The walk steps new rounds in the same tick and compacts once at the end. The
pool and the burst step are in
[projectiles-shared](../../../sim/projectiles-shared/README.md).
Guided shots turn toward the target's SweetSpot before the common flight
step. A shot that turns only partway keeps its speed. One that turns all
the way uses the full speed of its spell. The model follows the new step.
The match supplies pieces, sound, remote updates, effects and
shot release. `kingdoms-sim-combat-shot-walk` checks dispatch, burst timing,
position, spread, lifetime, call order and changes to the whole pool.

`sim_weapon_accepts_point` asks the equipped spell about a ground destination.
`sim_aim_ground` stores the two map coordinates only for an active slot.
A reserved Z word moves up one so it cannot select a unit.

`sim_weapon_point` samples land or water for a ground target. A live target
uses its SweetSpot piece and motion. `kingdoms-sim-combat-aim` checks the
selection rules, the water floor, wrapping coordinates and the lead time.

`sim_refresh_weapon_aim` measures from QueryWeapon to the resolved point.
The behavior selects direct or led aim and writes the angles. `sim_weapon_ready`
retains the previous angles until the spell passes both tolerances and the
caster faces the requested heading. Only an angle miss spends a retry.

`sim_aim_weapon` checks minimum distance before asking the behavior about
range. A missing target releases the rest heading. A valid target can change
the heading even while an aim is pending. The match announces new angles
after the script runs.

Waves start at the caster, wait for the side's nimbus and place
concentric rings at the target. The rings advance before the area impact
on the strike tick. The match supplies the emitter, its pictures and the
display lock. The pulses test covers launch, cancellation, ring timing,
area damage and expiry. A travelling spell draws its picture until it reaches
the target. Earthquake starts the rings there and repeats the impact at
each shake interval.
