# Kingdoms visibility

Target `oa-kingdoms-sim-visibility`, header `oa/kingdoms/sim/visibility.hpp`, namespace `oa::kingdoms::sim::visibility`.

Sight cells, the pending sight queue, the shroud, and the markers drawn where the periodic seat can see.

`seat_sees_point` reads the periodic seat's bit in the word grid. `local_seat_sees_point` uses that bit when the per-seat map is off and the seat's byte when the map is on. `feature_in_sight` tests the near and diagonally opposite corners of a 16-unit plot footprint. Cell projection, mapped-bit testing and the footprint corner walk come from [shared sight](../../../sim/sight/README.md).

`ui_hud_format_unit_number` checks ownership and the four corners of an active unit against the viewer’s sight cells. The same corner walk serves both games.

`clear_pending_sights` drops the pending count. `fill_sight_record`, `queue_sight_stamp` and `retarget_sight` use the same one-based player references as units. The queue holds twenty `KingdomsSight` records. A full queue or a live retarget removes the old player’s sight disk through the map module, using `SightHooks::buffers` and `SightHooks::area_sight`. `apply_los_setting` toggles sight or compares the whole command word with “Off” and “On” ignoring ASCII case. It requests a refill before refreshing settings.

`prepare_shroud` locks the device to create a texture from the complete minimap picture. It stores the shroud coefficients, the side tint and a texture when the device allows one. `bind_shroud_texture` binds that texture. `set_shroud_tint` and `set_shroud_tint_packed` store the tint. `draw_shroud` draws cell quads or passes the picture and minimap device to `map_draw_minimap`. `draw_shroud_cells` builds the quads.

`draw_seen_marker`, `draw_seen_marker_wide` and `draw_seen_marker_near` draw a marker on a visible cell. `draw_seen_span` and `draw_seen_span_wide` draw a one-pixel quad. `draw_visible_effects` and `draw_los_culled_effects` draw an effect list. `draw_timed_effect` and `draw_due_effect` draw one effect.

The sight grid, the per-seat bytes, the unit list and a unit's definition are 32-bit slots on the match records. Callers pass the resolved memory beside those records. The shroud picture and the two screen origins are passed the same way, as `ShroudFrame`.

The pinned marker and span records use the high words of the map point. Both spans pass a four-coordinate rectangle. Shot draws use `KingdomsShot`, the resolved `KingdomsWeapon` and the terrain plots. The timed draw samples the ground before testing for a shadow and again when the shadow is visible. Sprite and link calls receive byte spans within the original record. The caller resolves nonzero node references. The three frame triples (divisor, start, end) are (15, 64, 8), (22, 128, 16) and (22, 200, 32). Each frame conversion keeps the low 32 bits of a truncated 64-bit integer.

`refill_sight` refills the mapped bytes and occupied seats’ coverage, rebuilds live units’ records, clears the queue and requests a display refresh. `expire_sight_queue` removes due disks and closes the gaps in order. Both use [shared sight](../../../sim/sight/README.md) and are the default `SightHooks` bindings for the clock and command. An unset call prints `not implemented:` and its name, then ends the program. `kingdoms-sim-visibility` checks the available routines.
