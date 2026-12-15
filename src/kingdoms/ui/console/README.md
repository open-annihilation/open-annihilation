# The Kingdoms in-game console

Target `oa-kingdoms-ui-console`, header `oa/kingdoms/ui/console.hpp`, namespace `oa::kingdoms::ui::console`.

Kingdoms registers 77 status labels in four blocks: 1 ready, 25 ground, 27 air and 24 orders. Those counts are `ready_label_count`, `ground_label_count`, `air_label_count` and `order_label_count` in `console/labels.hpp`. This module publishes those counts and handles the console dialog and unit selection.

Opening the console screen, and matching the typed phrases that show the phase samples and the frame rate, are not named yet, so they are not declared.

`console_create_dialog`, `console_destroy_dialog`, `console_place_dialog_bottom` and `console_handle_dialog_keys` open, close, position and handle input for the dialog. `console_select_unit_mask` joins the typed tokens with spaces and applies a sixteen-word mask.

`not_implemented_routines()` lists `core_register_startup_hooks`. The startup command lists still need a common initializer for the two games. `not_implemented` prints `not implemented:` and the name it is given, then ends the program.

`kingdoms-ui-console` prints how many routines have no body yet, checks the pending name, checks the four counts and their sum of 77, and checks that calling `not_implemented` ends the program and writes the name it was given.

The game owns the console reference. The GUI store owns dialog blocks. Placement uses the desktop and window movement through `gui::ToolkitAccess`. Command and chat each have ten player recipient bytes.

Pending layout decisions for the selector are `frontend_get_briefing_field` (the token count) and `console_clear_unit_mask` (the selector already clears its mask locally). Neither has a separate declaration here.

`kingdoms-ui-console-dialog` checks the slot and block lifetime, placement with children, key handling, both recipient sets, joined text and all sixteen selection words.

## Commands

`console_exec_typed_line` and `console_exec_script` run commands against a
`CommandContext`. A line has 128 word slots and 128 bytes of text. A hash
ends the line. Scripts substitute percent arguments from the enclosing line
before checking for a double-slash comment. Keep enclosing lines alive until
dispatch returns. Dropping even part of a line clears the count.

The owner supplies command names, handlers and space for the sorted rows.
Registration replaces an exact match at the first case-insensitive match.
A different spelling goes before that row. An unavailable command can still
reach the fallback. Dispatch returns the whole mask of the chosen handler.

`kingdoms-ui-console-commands` exercises parsing, registration, scripts, keys,
view and display settings, profiling, movie settings, AI directives, unit
naming and placement, mana, and outgoing compression. The match owns the
players and the build point. The settings owner supplies the live interface
and visual options. The host supplies file, diagnostic and battle panel
services, plus access to the movie and compression flags. Missing services
stop execution on use.

At match start, `clear_message_ring` resets both cursors and keeps the
contents of all 30 slots. `net_handle_chat` stores incoming lines and local
notices in that same ring. A zero line limit silences both. The match
supplies sound playback for remote messages and a desktop for the battle
menu. Escape uses the desktop to refresh the selection or cancel an order.
