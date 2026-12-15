# The Kingdoms camera and what it shows

Use `oa/kingdoms/present/view.hpp` and target `oa-kingdoms-present-view`.
The namespace is `oa::kingdoms::present::view`.

| Header | Source | Responsibility |
| --- | --- | --- |
| `start_and_cursor.hpp` | `src/render-view-01.cpp` | Starting view and cursor visibility |
| `camera.hpp` | `src/render-view-02.cpp` | Camera reset, saved views, screenshot requests and order outlines |
| `projection.hpp` | `src/render-view-03.cpp` | Particle and sprite positions, picking units and features, tiled screenshots and timers |

The starting view uses the first mission entry of kind 1 and index 0,
without a glide. Camera placement still needs a shared routine that
accepts the Kingdoms mission and view.
The interface toolkit handles cursor visibility. Without a cursor service,
show and hide leave visibility unchanged.
The camera uses the match's origin and target, two focus references and a
temporary hold position. Its four presets keep an origin and a used flag
each. The Camera account saves only occupied slots. Loading an unused
slot clears its used flag and keeps its coordinates. Reset clears the
entire camera state, including the presets.

The screenshot command centres a crop on the view or takes the whole
map with `all`. The caller supplies the visible cell counts, the command
reader, directory creation and the tiled bitmap writer. Order rectangles
report their midpoint even when neither endpoint is visible. Each visible
side has an inset line. Drawing needs the screen bounds, point visibility,
unit lookup, edge codes and renderer operations. Missing operations stop
the program when reached.

`kingdoms-present-view` prints the combined list of pending routines,
including camera movement and order overlays. The unit tests cover the
starting view, cursor calls and drawing, the camera step limit, reset
and presets, screenshot requests, clipped rectangle vertices, and timer
allocation and removal.
