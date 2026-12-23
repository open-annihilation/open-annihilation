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
[match-runtime](../match-runtime/README.md) after an interceptor has set off
the shots around it, and `net_send_area_tile_damage` in
[Kingdoms' features](../../kingdoms/sim/features/README.md) at once.

`sim-projectiles-shared` walks Total Annihilation's recorded scenes.
`kingdoms-sim-features-scatter` holds the Kingdoms ones.
