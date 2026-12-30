# The Kingdoms battle display

Target `oa-kingdoms-ui-hud`, header `oa/kingdoms/ui/hud.hpp`, namespace `oa::kingdoms::ui::hud`.

Every routine the parts below declare has a body.

`ui_hud_project_ground` and `ui_hud_project_path_point` place points relative to the camera and the interpolated terrain. `ui_hud_draw_footprint_cells` draws movement, occupancy or sight markings before contours. The owner supplies the palette, view limits, resolved grids and surface operations. When a fill uses an intermediate surface, later strokes use its shifted corners. `ui_hud_pick_end_banner` checks the desktop under the interface lock before scrolling. These routines read the match without updating it.

`kingdoms-ui-hud-footprints` checks projection, the contour triangles, drawing order, lock operations and which windows block scrolling.

| Part | Header | Source |
| --- | --- | --- |
| Ground projection, cell overlays, contours and the scroll gate. | `footprints.hpp` | `src/footprints.cpp` |
| Build menu, command buttons and the progress readout. | `commands.hpp` | `src/commands.cpp` |
| Bottom bar, unit card and the selection display. | `unit_card.hpp` | `src/unit_card.cpp` |
| Frames, radar projection and profile meters. | `radar_frame.hpp` | `src/radar_frame.cpp` |
| The battle view, health bars and selection rings. | `selection.hpp` | `src/selection.cpp` |
| Path, unit and builder probes, traffic rates, percentage bars, selection bands and build previews. | `readout.hpp` | `src/readout.cpp` |
| Unit selection, carry changes, pointer commands, loading progress, view dimensions and shot cleanup. | `desktop.hpp` | `src/desktop.cpp` |
| Build-button actions, shading, the hovered unit's name and the battle's end text. | `battle_widgets.hpp` | `src/battle_widgets.cpp` |
| The message list and the death line. | `messages.hpp` | `src/messages.cpp` |
| The radar's start. | `radar_blips.hpp` | `src/radar_blips.cpp` |

`render_radar_rectangles` in `radar_setup.hpp` sizes the frame and active panel from the
window. It queries the renderer for the tile size, limits both dimensions to 512
and projects the camera using the current picture fit. `kingdoms-ui-hud-radar-rectangles`
checks both layouts and the sequence of renderer calls.

`render_project_widget_to_world` in `radar.hpp` converts the pointer to map pixels
using the fitted picture and its margins. The hover picker and camera each apply
their own limits. `kingdoms-ui-hud-radar-map` checks both directions of projection.

`radar_minimap_source` in `radar.hpp` gives the shared compositor
(`oa/present/drawing/radar.hpp`) the map's picture and the radar's palette indices.

`prime_chapter_minimap` fills the plane beneath a chapter's small map. Where the
file of the last ground picture is short, the plane holds that file, else the tables
of a JPEG decoder. They show as specks in the samples the map's picture leaves out,
as in the game. `kingdoms-app-match-radar` checks the choice and the tables, and
`kingdoms-app-chapter-small-map-data` the finished picture of four chapters.

`render_size_radar_pictures` uses the same panel. It releases the previous textures
and owned images, centers the map and creates the sight and contact layers. Large
panels share one tile buffer between the two texture bindings. The display supplies
the indexed image store, scaled picture draw, renderer and texture operations.
`kingdoms-ui-hud-radar-pictures` checks the selections, fill, scale and binding order.
`release_radar_pictures` also handles partially populated slots at shutdown.

`render_load_effect_palette` in `radar_preview.hpp` captures the compact map for
the saved game chooser. It takes the terrain and effect ramps already bound
to the match. `kingdoms-ui-hud-radar-preview` checks the samples and panel mode.

`render_load_radar_blips` loads the five blip and five highlight sequences and
starts the blinking. The `kingdoms-ui-hud-radar-selection` test checks drag
selection through the order dispatcher and control groups over the local
seat's units. `next_unvisited_unit` finds the local player's first live unit
without either cycle mark, removing the marks from every live unit and
searching once more when all carry one.

`ui_hud_draw_messages` walks the newest entries of the match’s message ring in reading order. The limit counts entries before filtering. The display wraps a private copy of each message, leaves space for a sender logo and advances 18 pixels per nonempty line. The text service supplies the locked interface and font, and the battle display supplies the logo and font slot.

`ui_hud_post_death_text` takes one random draw to choose among consecutive numbered death notices, even when the first is missing. The language table supplies the pattern and the console posts the line for the seat. `kingdoms-ui-hud-messages` checks both routines, including the ring boundary, wrapping, the selection thresholds and the random state.

`not_implemented` prints `not implemented:` and the name it is given, then ends the program.

`kingdoms-ui-hud` checks that calling `not_implemented` ends the program and writes the name it was given.

On a resized battle desktop, `ui_hud_align_unit_menu` moves both panels and their children before fitting the build grid into the remaining playfield. `ui_hud_align_unit_info_group` centres the bottom bar's unit-info group and then moves it clear of the end cap, shifting every child of the group together. `kingdoms-ui-hud-commands` checks battle-screen suspension and restoration, progress bars, build-button placement and removal, the selection summary, button states, keyboard shortcuts and order dispatch.

The commands use the core's match, unit and window records. The screen owner supplies the GUI store, lock, cursor and image services. Layout and single-unit updates call the battle display through `BuildMenuHooks`. Opening a menu saves four bytes of state. The selection combines commands across units, requiring every unit to allow healing or clearing before showing that command.

`kingdoms-ui-hud-plates` checks the radar projection of world coordinates.
`kingdoms-ui-hud-radar` checks tile uploads, the camera outline, message logos and
the optional timing display. The radar borrows the renderer's tile and texture
handles. The message logo uses the sender's side and colour. The timing display
reads the match phase clock and stamps it while profiling is enabled. The match
supplies the drawing and text services in `ProfileHooks`.

The unit and builder probes share the previous panel bottom. Losing the
selected unit clears that probe's switch and slot. The path display shows
only seats with work waiting. All three measure A through the installed text
handler under the display lock. The two probes add three pixels per row.
The selection band uses the desktop drag threshold and clips each edge
independently. A build preview checks the playfield instead and keeps the
model instance between frames.

`ui_hud_format_bandwidth` draws the shared traffic readout three pixels
from the left and 95 pixels above the bottom of the view. Kingdoms rounds
half tenths up, so 250 and 1,250 bytes per second read 0.3 and 1.3 K/s.
The bars use the unrounded rates. The game does not bind `BattleFrameHooks::traffic`
yet, so a battle does not show this readout. `kingdoms-ui-hud-readout` checks the
labels, sample updates, rectangle edges, model and drawing calls.

`kingdoms-ui-hud-desktop` checks the inclusive local unit range, screen ids, type masks, squad recall, clicks, cursor changes and release order. The desktop takes the full unit pool and the visible id list from the match. A Shift click toggles one unit. An ordinary click clears the previous selection and plays the selection cue. A drag starts at 25 ticks or 32 whole map units along either axis. The loading percentage counts terrain three times and units twice.

The battle widgets handle build orders, shading, hover names and end-of-match text. `BuildControls` uses the desktop's
unit pool and placement model, the drag latch and the match's order store.
A factory portrait shows the sum of its queued orders for that unit type.
A repeating order shows `+++`. Mobile builders hide ordinary counts.
The screen owner supplies `BattleDisplay`. A missing operation stops the program when
needed. `kingdoms-ui-hud-battle-widgets` checks the controls, including command modifiers
and captured releases.

## Unit card and selection

The bottom bar copies a loaded panel and replaces health and mana labels with animated controls.
The card remembers its last picture type. The same part of the display handles resource help,
the unit information dialog and the drag marker. It uses the GUI desktop store for window references.
The owning screen supplies command actions, resource lookups and drawing operations.
An absent operation stops the program when requested.

`kingdoms-ui-hud-03` checks the control changes, captions, drawing and selection order with
window records and stored cases.

`ui_hud_refresh_ingame_desktop` draws terrain, the selection, overlays, text and panel fills.
`ui_hud_refresh_selection` groups live units by row in the view's scratch space and marks tall
features for a second pass. Both use the match's unit, player and plot records. The owner
supplies resolved tables, the display settings and the drawing services through `BattleView`.
The cell overlay follows terrain even when units are hidden. The periodic seat's sight
controls visible effects and the shroud. The installed text handler measures the clock,
lag notice and diagnostics. With no handler their extents stay unchanged.
The selection test checks cell edges, visible frames, shroud texels, row order, vertices,
health colours, text and the calls made with and without units.

The battle map uses one packed panel for the camera, sight refresh and
blinking marker. Moving the view projects its origin through both margins.
A marked update samples the viewer's half-resolution map and coverage,
leaves the outside margins intact and submits only the mapped texture.

## The marks of queued orders

`order_marks.hpp` draws the marks of a unit's queued orders while Shift is
held, over the shared order marks (`oa/ui/order_marks.hpp`) and range rings
(`oa/ui/range_rings.hpp`) and a `MarkView` of the match's services.
`render_draw_weapon_overlay` marks an order's target with its kind's
cursor, keeping where a target unit was last seen; `render_draw_cursor_path`
adds the pips sliding towards it, skipping a pip outside the view without
advancing the frame; `render_draw_target_ring` draws a red flattened ring;
`render_draw_range_ring` draws a circle lifted onto the ground, segment
pairs with either end on the battlefield, and its label.
`render_draw_range_rings` draws a unit's cloak circle and pulsing blast and
`sim_load_unit_ranges` its labelled ranges, in the game's 32-bit colours.
`kingdoms-ui-hud-order-marks` checks each against stored cases.
