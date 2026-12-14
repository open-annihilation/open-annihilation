# The Kingdoms in-game console

Target `oa-kingdoms-ui-console`, header `oa/kingdoms/ui/console.hpp`, namespace `oa::kingdoms::ui::console`.

Kingdoms registers 77 status labels in four blocks: 1 ready, 25 ground, 27 air and 24 orders. Those counts are `ready_label_count`, `ground_label_count`, `air_label_count` and `order_label_count` in `console/labels.hpp`. This module publishes those counts and handles the console dialog and unit selection.

Opening the console screen, and matching the typed phrases that show the phase samples and the frame rate, are not named yet, so they are not declared.

`console_create_dialog`, `console_destroy_dialog`, `console_place_dialog_bottom` and `console_handle_dialog_keys` open, close, position and handle input for the dialog. `console_select_unit_mask` joins the typed tokens with spaces and applies a sixteen-word mask.

`not_implemented_routines()` is empty. `not_implemented` prints `not implemented:` and the name it is given, then ends the program.

`kingdoms-ui-console` prints how many routines have no body yet, checks that the list is empty, checks the four counts and their sum of 77, and checks that calling `not_implemented` ends the program and writes the name it was given.

The game owns the console reference. The GUI store owns dialog blocks. Placement uses the desktop and window movement through `gui::ToolkitAccess`. Command and chat each have ten player recipient bytes.

Pending layout decisions for the selector are `frontend_get_briefing_field` (the token count) and `console_clear_unit_mask` (the selector already clears its mask locally). Neither has a separate declaration here.

`kingdoms-ui-console-dialog` checks the slot and block lifetime, placement with children, key handling, both recipient sets, joined text and all sixteen selection words.
