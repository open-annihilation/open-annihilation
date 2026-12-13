# The Kingdoms in-game console

Target `oa-kingdoms-ui-console`, header `oa/kingdoms/ui/console.hpp`, namespace `oa::kingdoms::ui::console`.

Kingdoms registers 77 status labels in four blocks: 1 ready, 25 ground, 27 air and 24 orders. Those counts are `ready_label_count`, `ground_label_count`, `air_label_count` and `order_label_count` in `console/labels.hpp`.

The module also holds the console dialog, the unit-mask selector, and the status report:

- `console_create_dialog`, `console_destroy_dialog`, `console_place_dialog_bottom` and `console_handle_dialog_keys` open, close, place and type into the dialog.
- `console_select_unit_mask` joins the typed tokens and applies the sixteen-word mask.
- `console_append_uicd`, `console_report_code_checksum`, `console_scan_frame_matches` and `console_build_module_report` build the status text: the `UICD` line, the `cs:` checksum line, the `F` and `Fs` hits, and the `Runtuad.` / `Ru95uad.` lines.

The list-box destructor and the graphics error text are not in this library. An unset call ends the program: `not_implemented` prints `not implemented:` and the name it is given. `not_implemented_routines()` is empty.

`kingdoms-ui-console` checks the empty list, the four counts and their sum of 77, and that `not_implemented` ends the program. `kingdoms-ui-console-dialog` checks the dialog, the mask, the token, the checksum, the section window and the report.
