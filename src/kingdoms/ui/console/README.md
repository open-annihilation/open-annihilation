# The Kingdoms in-game console

Target `oa-kingdoms-ui-console`, header `oa/kingdoms/ui/console.hpp`, namespace `oa::kingdoms::ui::console`.

Kingdoms registers 77 status labels in four blocks: 1 ready, 25 ground, 27 air and 24 orders. Those counts are `ready_label_count`, `ground_label_count`, `air_label_count` and `order_label_count` in `console/labels.hpp`. This module publishes those counts. It declares no routine.

Opening the console screen, and matching the typed phrases that show the phase samples and the frame rate, are not named yet, so they are not declared.

`not_implemented_routines()` is empty. `not_implemented` prints `not implemented:` and the name it is given, then ends the program.

`kingdoms-ui-console` prints how many routines have no body yet, checks that the list is empty, checks the four counts and their sum of 77, and checks that calling `not_implemented` ends the program and writes the name it was given.
