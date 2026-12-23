# Shots

`oa/sim/projectiles_shared/area_blast.hpp` spreads the damage of one wide
impact. Both games call `walk_area` with an access to their own units, plots
and features. The module holds no game record.

- The blast covers the cells within `radius / 16 + 1` of its own, clamped to
  the map, in row order. Each cell offers its ground unit, its air unit and
  its feature. The air unit is read after the ground unit is hit.
- A unit is measured from its bounding box, a feature from the point the game
  gives for the visited cell. Damage falls with the square of the distance
  from full strength to the weapon's edge factor.
- A continuation cell damages its footprint's anchor.
- Each blast remembers its first 20 units and 64 features, and damages those
  once. Later ones are damaged at every cell they cover.
- `Rule::centre_always` is on in Kingdoms: a feature in the blast's own cell
  is hit however far away its centre is. Total Annihilation measures it like
  any other.

The walk returns the damage dealt to the shooter's seat and to the others.
Each caller reports the totals itself: `Match::detonate_area` in
[match-runtime](../../totala/sim/match-runtime/README.md) after an interceptor has set off
the shots around it, and `net_send_area_tile_damage` in
[Kingdoms' features](../../kingdoms/sim/features/README.md) at once.

`sim-projectiles-shared` walks Total Annihilation's recorded scenes.
`kingdoms-sim-features-scatter` holds the Kingdoms ones.

## Contact with one cell

`projectile_plot_contact` and `sim_probe_shot_cell` call `probe_cell` in
`oa/sim/projectiles_shared/shot_cell.hpp`. Off the map the shot keeps its
last hit and sample. On the map a linked shot in reach ends the Kingdoms
test immediately. Total Annihilation also tests the plot.

The mean height is sampled before testing the ground unit, then the air
unit. Each game supplies its ground test. Both include the ends of the air
unit's height range. Units-only shots stop testing here.

At the feature top and at ground level, Kingdoms counts equality. Total
Annihilation requires a lower shot and remembers the last feature cell.
A bounce negates a quarter of the vertical step. Kingdoms rounds the quarter
toward zero, Total Annihilation rounds down. Both require a shot strictly
below sea level to hit water.

`weapon-projectile-contact` and `kingdoms-sim-combat-shots` check these
boundaries through the games' own records.

## The pool

`oa/sim/projectiles_shared/shot_pool.hpp` keeps the shots in flight in a
fixed array, those in use first. Both games claim, walk, retire, cancel and
compact through it, each with an access to its own pool.

- `claim` takes the first record past those in use, or none when the pool is
  full.
- `retire` leaves a following camera where the shot ended, ends what the shot
  carries and sets its retired bit. The record keeps its place until the next
  `compact`.
- `compact` moves the live records down in order. The camera follows its shot.
  Only the shots that move have their links repaired. Given room for every
  place it repairs all links and clears those to retired shots, which Total
  Annihilation's enlarged pool uses.
- `Walk` says how far a walk goes. Total Annihilation steps as many records as
  were in use at the start (`started`), so a round sent out on the way first
  flies in the next tick. Kingdoms counts again after every shot (`live`), so
  that round flies at once.
- `Compaction` says when `cancel_shots` compacts for a unit that died. Total
  Annihilation does it after each launcher (`each`), which passes over the
  second of two neighbours. Its enlarged pool does it once, when a launcher
  was found (`if_any`). Kingdoms does it once at the end, always (`at_end`).

## Bursts

`oa/sim/projectiles_shared/burst.hpp` steps a launcher, a shot that stays put
and sends out copies of itself. `step_burst` spends the round, finds the
muzzle again, claims the copy, times it with `burst_round`, turns the launcher
for the next round and retires it after the last. The games do not differ in
it. A full pool still costs the round.

`sim-projectiles-shared-pool` holds the scenes and bursts recorded from Total
Annihilation, `kingdoms-sim-combat-shot-walk` and `kingdoms-sim-combat-shots`
those from Kingdoms.
