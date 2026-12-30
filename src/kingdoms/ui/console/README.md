# The Kingdoms in-game console

Target `oa-kingdoms-ui-console`, header `oa/kingdoms/ui/console.hpp`, namespace `oa::kingdoms::ui::console`.

Kingdoms registers 77 status labels in four blocks: 1 ready, 25 ground, 27 air and 24 orders. Those counts are `ready_label_count`, `ground_label_count`, `air_label_count` and `order_label_count` in `console/labels.hpp`. `console_insert_status_labels` appends each block and sorts the live table with the shared label table. Each entry pairs a script kind with its display text key, overlay and options. The unit card uses the first queued order’s kind to choose the action in the current language. An empty queue uses the ready label. `sim_named_record_at` gives an order kind's label, whose options are the kind's drawing bits and whose script code is its cursor; the marks of queued orders read both. The name and handler tokens start at one in registration order. A repeated handler keeps its first token.

`console_choose_recipients` fills the recipients for commands and for chat from the ten seats. A battle that has no console screen also uses it for the diplomacy dialog's Chat boxes. The owner supplies the player setup lookup.

`console_handle_display_key` matches `+showprofile` and `+showframerate` as the player types. Each toggles its own display. After either phrase the cycle key steps from neither display to frame rate, then phase samples, then neither.

`console_handle_dialog_keys` handles the dialog's keys and `console_dialog_bottom_y` gives the row it opens at. `console_select_unit_mask` joins the typed tokens with spaces and applies a sixteen-word mask.

`core_register_status_labels` registers the four blocks and calls `core_add_debug_vars`, which adds the plan, weight and limit directives to the match's command table. The battle calls it when it binds the computer players' profile. `core_set_quality_match_flag` enables profile updates.

`not_implemented` prints `not implemented:` and the name it is given, then ends the program.

`kingdoms-ui-console` checks all 77 labels in name order, ties around the sort cutoff, profile registrations, the display keys and the recipients.

Command and chat each have ten player recipient bytes.

`kingdoms-ui-console-dialog` checks placement with children, key handling, both recipient sets, joined text and all sixteen selection words.

## Match commands

`console/startup.hpp` gives the match one `MatchCommands` object for the unit keys
and the three lists of typed commands. Call `register_unit_commands` on
`state.table`, then `core_register_startup_hooks` on the same owner. The latter
resets the delivery session's traffic counters, registers 49 option, 10 cheat
and 55 developer entries, then sets the developer fallback to try unit names
and command files. The page shortcut shares the handler for page. The three
effect reload commands belong to the developer list but use the option mask.

`core_register_startup_hooks` stores a body for each match command that has
one, then sets the developer fallback. After the unit rows exist, the battle
attaches its own bodies to those rows by command name. A command whose
handler is missing does nothing, and the match plays on. The `kingdoms-ui-console-startup` test
checks traffic, all 158 bindings, handler sharing and fallback dispatch.

`console/registration.hpp` holds the sorted command rows. `command_lower_bound` and `command_insert_sorted` find and insert them, and `command_dispatch_choice` chooses the handler from the row or the fallback. Registration inserts before names that match without regard to case and updates an exact first match. The caller owns the name, handler and row storage. A zero name ends a registration list. Dispatch looks up one row and runs the body that row names. `CommandDesktop` lends the battle desktop to the commands a key or a typed line runs, and takes it back when they end.

`console/unit_commands.hpp` adds 44 names to the match table. The 43 handlers follow the order of `unit_command_names()` with one shared slot for Facing and FacingQueue. The first 33 names use mask 16. The debug and clipboard commands use mask 4.

`tdf_load_keys` clears the previous bindings. A loose Keys.tdf with a CUSTOMKEYS section takes precedence over GameData/Keys.tdf. Empty commands bind nothing. The key map keeps the full code, including modifiers. The two unit command tests check registration, file selection, all 335 available key codes and the 152 active keys in the installed game.

`console_exec_key_binding` looks up a complete key code and executes its comma-separated commands without changing command history. A comma always ends a command, even inside quotes. `console_effective_cheats` reads the match's cheat switch only when a mission is active and it is outside the campaign.

The SelectUnits and SelectUnitsAdd commands apply a unit type or category mask to the local seat. The on-screen variants limit selection to visible units. Without a filter they use the desktop's visible list directly.

`console_apply_unit_command` resolves the active desktop before asking the unit menu to click the named button. `console_select_all_units` covers the local seat's full roster, including units outside the view. Even an empty roster resets the current order and refreshes the selection.

## Commands

`console_exec_typed_line` and `console_exec_script` run commands against a
`CommandContext`. A line has 128 word slots and 128 bytes of text. A hash
ends the line. Scripts substitute percent arguments from the enclosing line
before checking for a double-slash comment. Keep enclosing lines alive until
dispatch returns. Dropping even part of a line clears the count.

The owner supplies command names, handlers and space for the sorted rows.
Registration replaces an exact match at the first case-insensitive match.
A different spelling goes before that row. An unavailable command can still
reach the fallback. `command_dispatch_choice` returns the whole mask of the
handler that ran.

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
