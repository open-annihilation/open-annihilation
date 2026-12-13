# Kingdoms visibility

Target `oa-kingdoms-sim-visibility`, header `oa/kingdoms/sim/visibility.hpp`, namespace `oa::kingdoms::sim::visibility`.

Sight cells, the pending sight queue, the shroud, and the markers drawn where the periodic seat can see.

`seat_sees_point` reads the periodic seat's bit in the word grid. `local_seat_sees_point` uses that bit when the per-seat map is off and the seat's byte when the map is on.

`clear_pending_sights` drops the pending count. `refill_sight` fills the sight grid and each kept seat, then the sight record of every alive unit after the first. `fill_sight_record`, `queue_sight_stamp`, `retarget_sight` and `expire_sight_queue` keep those records. `apply_los_setting` stores a line-of-sight command and refills.

`prepare_shroud` stores the shroud coefficients, the side tint and a texture when the device allows one. `bind_shroud_texture` binds that texture. `set_shroud_tint` and `set_shroud_tint_packed` store the tint. `draw_shroud` draws cell quads or the texture shroud. `draw_shroud_cells` builds the quads.

`draw_seen_marker`, `draw_seen_marker_wide` and `draw_seen_marker_near` draw a marker on a visible cell. `draw_seen_span` and `draw_seen_span_wide` draw a one-pixel quad. `draw_visible_effects` and `draw_los_culled_effects` draw an effect list. `draw_timed_effect` and `draw_due_effect` draw one effect.

The sight grid, the per-seat bytes, the unit list and a unit's definition are 32-bit slots on the match records. Callers pass the resolved memory beside those records. The shroud picture and the two screen origins are passed the same way, as `ShroudFrame`.

`not_implemented()` is empty. A named call that has no body prints `not implemented:` and that name, then ends the program. `kingdoms-sim-visibility` checks these routines.
