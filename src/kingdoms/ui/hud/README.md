# The Kingdoms battle display

Target `oa-kingdoms-ui-hud`, header `oa/kingdoms/ui/hud.hpp`, namespace `oa::kingdoms::ui::hud`.

45 routines are named and have no body yet. Ten parts each have a header, a source and a test. Three of those parts have no named routine yet. Each source that has names registers them. Routines that are not named yet are absent from these lists.

| Part | Header | Source | Names |
| --- | --- | --- | --- |
| Footprint cells, contour spans and the scroll gate. | `footprints.hpp` | `src/footprints.cpp` | 5 |
| Build menu, command buttons and the progress readout. | `commands.hpp` | `src/commands.cpp` | 13 |
| Bottom bar, unit card and the selection display. | `unit_card.hpp` | `src/unit_card.cpp` | 14 |
| Tiled picture layers, frames and the profile meters. | `plates.hpp` | `src/plates.cpp` | 4 |
| The battle view frame, the health bar and the selection redraw. | `selection.hpp` | `src/selection.cpp` | 4 |
| Debug readouts, the builder probe and the drag rectangle. | `readout.hpp` | `src/readout.cpp` | 4 |
| The selection-display reset. | `desktop.hpp` | `src/desktop.cpp` | 1 |
| Build-button actions, the cursor holder and the radar picture widget. | `battle_widgets.hpp` | `src/battle_widgets.cpp` | 0 |
| The message list and the death line. | `messages.hpp` | `src/messages.cpp` | 0 |
| Playfield helpers that stay with the battle display. | `playfield.hpp` | `src/playfield.cpp` | 0 |

`not_implemented` prints `not implemented:` and the name it is given, then ends the program.

`kingdoms-ui-hud` prints every registered name, checks each part's list, and checks that calling `not_implemented` ends the program and writes the name it was given. Each part's test checks that part's list.
