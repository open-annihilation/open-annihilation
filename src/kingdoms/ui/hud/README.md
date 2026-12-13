# The Kingdoms battle display

Target `oa-kingdoms-ui-hud`, header `oa/kingdoms/ui/hud.hpp`, namespace `oa::kingdoms::ui::hud`.

62 routines are named and have no body yet. Ten parts each have a header, a source and a test. Each source registers its names. Routines that are not named yet are absent from these lists.

| Part | Header | Source | Names |
| --- | --- | --- | --- |
| Footprint cells, contour spans and the end-of-match banner | `footprints.hpp` | `src/footprints.cpp` | 6 |
| Build menu, command buttons and the progress readout | `commands.hpp` | `src/commands.cpp` | 13 |
| Bottom bar, unit card and the desktop that holds them | `unit_card.hpp` | `src/unit_card.cpp` | 14 |
| Overlay mesh, composite buffer and submitted quads | `overlay.hpp` | `src/overlay.cpp` | 5 |
| Overlay picture: projection and pixel fill | `picture.hpp` | `src/picture.cpp` | 1 |
| Frames, plates, the scene node and the profile meters | `plates.hpp` | `src/plates.cpp` | 7 |
| Desktop refresh, the selection plate and the magic-death mark | `selection.hpp` | `src/selection.cpp` | 5 |
| Debug readouts and the selected model | `readout.hpp` | `src/readout.cpp` | 5 |
| Desktop root query and the command-mode bytes around it | `desktop.hpp` | `src/desktop.cpp` | 1 |
| Radar blob and overlay span fill | `radar.hpp` | `src/radar.cpp` | 5 |

`not_implemented` prints `not implemented:` and the name it is given, then ends the program.

`kingdoms-ui-hud` prints every registered name, checks each part's list, and checks that calling `not_implemented` ends the program and writes the name it was given. Each part's test checks that part's list.
