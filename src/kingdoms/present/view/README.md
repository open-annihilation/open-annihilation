# The Kingdoms camera and what it shows

Use `oa/kingdoms/present/view.hpp` and target `oa-kingdoms-present-view`.
The namespace is `oa::kingdoms::present::view`.

| Header | Source | Responsibility |
| --- | --- | --- |
| `start_and_cursor.hpp` | `src/render-view-01.cpp` | Starting view and cursor visibility |
| `camera.hpp` | `src/render-view-02.cpp` | Camera placement, reset, saved views, screenshot requests and order outlines |
| `projection.hpp` | `src/render-view-03.cpp` | Particle and sprite positions, picking units and features, tiled screenshots and timers |

The starting view uses the first mission entry of kind 1 and index 0,
without a glide. Both games search the ordered markers and subtract half
the visible width and height. No match leaves the view unchanged.
`render_set_view_or_target`
uses the shared camera operations in `oa/base/geometry/camera.hpp`.
An immediate move clamps the origin, updates the radar through
`ViewRadarHooks`, then copies the resulting position to the target.
A glide changes only the target. A negative coordinate always clamps to
zero, even if the view is larger than the map. A nonnegative coordinate
can clamp to a negative limit on a small map. The
`kingdoms-present-view-placement` test checks both moves and both clamps.
The interface toolkit handles cursor visibility. Without a cursor service,
show and hide leave visibility unchanged.
`render_center_view_on_last_report` glides the view to the unit of the
oldest report not yet visited, skipping reports with no unit, a unit beyond
the pool or a dead unit, and marks that report visited and current. Once
every report is visited it starts them again. The view goes to the unit's
pixel column and row without its height. `kingdoms-present-view-02` checks
both routines.
The camera uses the match's origin and target, two focus references and a
temporary hold position. Each tick it follows a held point, a tracked
shot or a live unit, in that order. The camera moves halfway toward
its target on each axis for gaps up to 320 pixels. For larger gaps it
moves 320 pixels. Unless the player disables shake, an impact starts
a shake for its full duration. A second impact adds its amplitude,
averages the durations and restarts the timer. An active shake
draws two samples from the match's 15-bit stream before the
view is clamped and projected onto the radar. The
`kingdoms-present-view-focus` test checks the timer, references, camera
coordinates, random state and radar calls.

Held arrows and the screen edges share one scroll step per axis. A modal
window blocks both. Manual movement refreshes the radar and clears focus
even when the map boundary clamps the move back to the current origin.

Ctrl+F5 through Ctrl+F8 store the visible origin in one of four slots.
F5 through F8 recall the corresponding position and stop tracking. An
empty slot sounds the selection cue and leaves the view alone.

The four presets keep an origin and a used flag each. The Camera account saves only occupied slots. Loading an unused
slot clears its used flag and keeps its coordinates. Reset clears the
entire camera state, including the presets.

Particle centers use the signed whole parts of world coordinates. The
height contribution rounds down, and points keep their screen coordinates
even outside the inclusive playfield. Sprites use the current animation
frame or the fraction of a circle's lifetime already elapsed. Ground effects
sample the terrain starting on their due tick.

Unit picking caches the model on its definition and tests the rotated
lower face. Feature picking writes the command flags, world point, cell
and feature under the pointer. The caller supplies the playfield rectangle,
the picked cell and the radar operations. Tiled pictures temporarily hide
the clock, messages and fog, then restore the settings and camera and redraw.
The picture writer needs the display, unit list and immediate camera move
operations from the running match. The tiles are walked by the shared
`drawing::poster_tiles`; `detail::PosterScene` is this game's side of it:
every view is written to its place in the 24-bit file as it is drawn.

The screenshot command centres a crop on the view or takes the whole
map with `all`. The caller supplies the visible cell counts, the command
reader, directory creation and the tiled bitmap writer. Order rectangles
report their midpoint even when neither endpoint is visible. Each visible
side has an inset line. Drawing needs the screen bounds, point visibility,
unit lookup and renderer operations. Missing operations stop the program
when reached.

Order rectangles and the HUD selection band use `clipped_outline`. It
classifies corners with `drawing::clip_outcode` before clipping endpoints,
then emits each outer line followed by its inset in the second colour.

`kingdoms-present-view` prints the combined list of pending routines,
including camera movement and order overlays. The unit tests cover the
starting view, cursor calls and drawing, the camera step limit, reset
and presets, screenshot requests, clipped rectangle vertices, and timer
allocation and removal.
The projection cases check clipping, animation frames, unit and terrain
picking, display calls and complete bitmap files. Centering on a message
or commander is still pending. The playfield list uses the shared selection
walk. It clips live models against the inclusive view and tests the viewer's
sight before publishing each other seat's unit slots.
