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
each. Movement and order overlays still need access to Kingdoms records
in the engine's camera and drawing code.

The library lists 15 routines awaiting implementation. Only
`render_zero_camera_block(KingdomsGame&)` has a callable interface.
Calling it prints the missing name and ends the program. No view is drawn yet.

`kingdoms-present-view` prints the combined list. The three unit tests
check each list, starting view parameters, cursor calls and drawing,
the camera step limit, and timer allocation and removal. The camera test
also checks the diagnostic and termination on systems with fork.
