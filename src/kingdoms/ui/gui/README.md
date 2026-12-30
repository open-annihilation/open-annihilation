# Kingdoms screen widgets

Target `oa-kingdoms-ui-gui`, header `oa/kingdoms/ui/gui.hpp`, namespace `oa::kingdoms::ui::gui`.

`desktop_services.hpp` and `src/desktop_services.cpp` load a font with a color and read a
control's sound. An absent handler returns -1. An installed handler requires the requested
operation. `kingdoms-ui-gui-desktop-services` checks calls and results with and without
each handler.

`window_record.cpp` handles window parenting and stacking, focus, keys, names, placement,
point searches, brushes, fonts, cursors, state resources and saved layouts. The window
routines declared in `desktop_routing.hpp` share those definitions. Layouts use the
screen's record store for names, children and state handles. The unit owner supplies
the link values used to total a unit's marked amounts.

The desktop processes pending input before pulsing window trees and the cursor
on the display clock. It catches up by at most five pulses per frame and removes
closed windows even when the clock stands still.

The dialog routines in `src/dialog.cpp` handle the three pointer buttons, close a window and
pulse the desktop. A shown dialog keeps a miss. Closing a filled window tests visibility
again before updating the covering count. `kingdoms-ui-gui` checks the records and call
order.

Animated labels advance on their own frame delay. Sequences repeat or hold the last
picture and notify the parent, which can change the active state before the next delay
is read. A progress bar keeps its previous value for requests outside its range.

`progress_group.hpp` covers the construction, value and class name of a progress bar and the
events a group box passes to its parent. `kingdoms-ui-gui` checks the records and call
order.

The parts below each have a header, a source and a test.

| Part | Header | Source |
| --- | --- | --- |
| The message box's answers and the animated progress bar. | `anim_buttons.hpp` | `src/anim_buttons.cpp` |
| Animated controls and chat rows. | `anim_controls.hpp` | `src/anim_controls.cpp` |
| The scroll button's release and drag. | `button_edit.hpp` | `src/button_edit.cpp` |
| The request that asks a pane's control for state 2. | `chat_popup.hpp` | `src/chat_popup.cpp` |
| Check box state. | `controls.hpp` | `src/controls.cpp` |
| Dialog presses, closing a window and the desktop's pulse. | `dialog.hpp`, `window.hpp` | `src/dialog.cpp` |
| Fonts, brushes and cursors of a panel, and the panel load. | `gadget_panel.hpp` | `src/gadget_panel.cpp` |
| Image information and the activity labels. | `gui_host.hpp` | `src/window.cpp`, `src/gui_host.cpp` |
| Picture and text requests. | `gui_services.hpp` | `src/gui_services.cpp` |
| List rows and single-line edits. | `list_edit.hpp` | `src/list_edit.cpp` |
| Progress bars and group boxes. | `progress_group.hpp` | `src/progress_group.cpp` |
| Panels and slider ranges. | `slider_list.hpp` | `src/slider_list.cpp` |
| The text table, image names and text widths. | `text_handler.hpp` | `src/text_handler.cpp` |
| Windows: construction, release, pointer moves and the console static. | `window.hpp` | `src/window.cpp`, `src/gui_host.cpp` |
| Window records: names, brushes, focus and the stream loader. | `window_record.hpp` | `src/window_record.cpp` |

A list makes a newly selected row the first visible row, pulling the page back at the end.
Home, End and the vertical arrows ask the list to choose a row. Page Up and Page Down select
directly. The first child to accept a point wins, otherwise an enabled list under the pointer
returns itself. The screen supplies `DesktopRecords` for the child slots, window handlers
and single-line edit keys. A disabled edit still accepts typing through `ToolkitSingleEditAccess`.
Player and save names share `set_edit_line` and `edit_line_key` over a fixed buffer.
`edits_line` names the keys the line takes: a character, Backspace, Delete, Left, Right, Home
and End. Every other key stays with the screen. Shift with a caret key marks text for replacement,
and Control with Left or Right moves by a word.
The edit draws a two-pixel caret when the run fits, including an exact fit.
`kingdoms-ui-gui-list-edit` checks these behaviours, the active byte and the caret colour.

`src/button_edit.cpp` handles the scroll button's release and drag through `ToolkitAccess`.
A disabled scroll button releases capture and calls the window's own move handler, which
handles even a miss. A drag sends the message reference to the parent.
`kingdoms-ui-gui-runtime-22` checks these calls and the changed bytes.

`gui_label_activity_level` paints an activity label. `gui_load_console_static` uses
`load_window_from_control` to copy the console label. The caller supplies the picture
services and the control reader and writer. `kingdoms-ui-gui-runtime-24` checks the label
and the control text.

Panel loading reads a font, a brush, a cursor and a picture through the handler the caller
supplies.

The caller supplies the picture handler or the text handler to `gui_read_frame_id` and
`gui_read_text_id`. With no handler supplied, the id is -1. An unset call ends the program
and names it.

`gui_is_checked_up` reads the current state of a `KingdomsCheckBox`. Only a checked,
released box qualifies. `kingdoms-ui-gui-controls` checks it.

`src/window.cpp` initializes dialogs, handles mouse moves and queries image
information. The desktop supplies the capture, the hit test and the cursors through
`WindowHooks` and image services through `ImageInfoHooks`. A missing operation stops the
program when first needed. A mouse move is handled even if it misses the window.
`kingdoms-ui-gui-window` checks these operations and, when available, the shared toolkit.

`Panel::construct` sets up a panel in an existing window. `gui_set_slider_range` divides
the value by the old maximum before scaling it. These operations use the packed controls
and require the host to supply `SliderListHooks`. `kingdoms-ui-gui` checks the resulting
records and the thumb request.

`panel_parts.hpp` and `src/panel_parts.cpp` hold what every installed panel shares, over a parsed
screen file: finding and captioning controls, typing in an entry, radio buttons, menus, the control
under a point, and the slider and the list box. `kingdoms-ui-gui-panel-parts` checks them.

Most window, slider, list, button, and desktop behaviour lives in the shared toolkit,
over that toolkit's own records. This module does not copy those routines.

`not_implemented` prints `not implemented:` and the name it is given, then ends the program.

`kingdoms-ui-gui` checks that a call the owner did not supply ends the program and writes
its name.

## Check boxes

The screen binds the seven shared check box operations through its `ToolkitAccess`
as follows.

- `access.check_box_create(&box)` builds the gadget, clears the inset and installs
  the check box table. It allocates five states, selects 3 and sets the inset to 6.
- `access.check_box_set_caption(&box, text, style)` replaces states 0 through 4 in
  order, including a clear.
- `ops::check_box_notify` sends the parent code 1 with value 1 only for state 4,
  and value 0 otherwise.
- `ops::window_plain_state_index` and `ops::window_plain_state_name` use the five
  case-sensitive names Disabled, Unchecked Down, Checked Down, Unchecked Up and
  Checked Up. Both respect a shorter state count. A missing name gives -1 and
  an invalid index gives null.
- `ops::check_box_mouse_move` tracks captured presses with mask 0x13, moving
  between 3 and 1 or 4 and 2 only on transitions. A miss is handled.
- `ops::check_box_key_down` toggles on Enter and Space, mapping 2 or 4 to 3 and
  1 or 3 to 4. A disabled box still notifies. Other keys go to the window.

Use `&box.window`, `toolkit_rules::controls` and the same access for notification,
tracking and keys, and the same rules for `ops::check_box_left_down` and
`ops::check_box_left_up`.

The animated controls use `KingdomsWindow` and caller-owned picture lists. Each state
starts with one missing picture. Changing state restarts the sequence and clears its
completion bits. Buttons move state 1 text one pixel right and down. Animated labels
draw their children after the focus frame. The shared toolkit supplies the desktop,
images, text and drawing. The host supplies `AnimHooks` for window operations,
resource lookup and chat rows. The tests check those calls,
state changes and chat column widths.

## Text ticker

`text_ticker.hpp` and `src/text_ticker.cpp` handle the text ticker.
`queue_ticker_line` puts tips behind pending lines and announcements in front.
`prepend_ticker_tip` puts an installed tip in front of the others. A fixed
path uses no random draw and keeps its given pause.
`save_ticker_announcement` compares only the first saved line. A click requests a tip
or speeds up the current one. `gui_layout_text_line` advances one pulse, including
the pause at the centre and both sound cues. The largest random draw can choose
the sentinel or a fifth movement style that stays still.

The screen gives `TickerState` its three sentinel nodes and nothing more: the node and string
stores are vectors that grow when no slot is free, up to `ticker_store_limit` slots each, and
past that the engine ends the program naming the store. Each list starts with a distinct
sentinel linked to itself. Pictures, text and sounds go through the toolkit's image, text
and sound services, and the random choices through the shared random stream; the screen
only supplies `TickerHooks`: the visibility test, the window's font and the release of the
window itself. `kingdoms-ui-gui-ticker` installs services of its own and checks each routine
against stored cases: the click, queueing a line, saving an announcement
and the pulse (movement, refills and sound limits), and how the stores grow.

## A pane's control

`chat_popup.hpp` and `src/chat_popup.cpp` handle the request that asks the pane's
control for state 2. A control with two states or fewer ignores it. The caller binds
`PopupHooks`; no screen binds them yet. `kingdoms-ui-gui-popup` checks the request.

## Room lists and a list's slider

`room_lists.hpp` and `src/room_lists.cpp` load a control from another one and add a
slider to a list. `load_window_from_control` writes the source's type code in decimal, then
a space, then the source, and the destination reads what follows the type code. The text
store holds 1283 bytes, the largest of those records with the slider it already holds. Rows
are attached to the copy after the write. A larger write ends the program and names the
control text.

The slider asks for 0x79 bytes. It is placed at the list's left and top, with the list's
width and a height of 20. The label is bound with mode 1, and the list range becomes the
item count after the slider is attached, minus one. When no storage is available the
slider is still placed, and the program ends, naming the slider, before the label is bound.

The screen that owns the controls binds `RoomListHooks` and `SliderChildHooks`. An unset
operation ends the program and names the call. `kingdoms-ui-gui-room-lists` checks the
loads and the slider against stored cases.

## Text and input

`text_handler.hpp` and `src/text_handler.cpp` manage the 1,500 text slots, measure
glyphs and text prefixes and copy image names. Glyph widths use the text module's named
font fields. The desktop supplies the text spans, method references and `TextHooks` for
resolving records and looking up names. A missing operation stops the program when used.
A text slot keeps its style after the last release. `TextHooks` also reads the fields
inside the text and image records. `kingdoms-ui-gui` checks these operations, including
the slot limits.

## Message boxes and progress children

`anim_buttons.hpp` covers message box answers and progress children. The screen supplies
`WidgetHooks` with the record store and the child's construction.
`kingdoms-ui-gui-anim-buttons` checks these operations, their notifications and the changed
records.

## Calling the toolkit

The interface toolkit's shared bodies (`oa::ui::toolkit::ops`, in `oa/ui/toolkit/operations.hpp`,
`oa/ui/toolkit/controls.hpp` and `oa/ui/toolkit/routing.hpp`) take an access that reads and writes a game's records. The Kingdoms one
is `ToolkitAccess` in [toolkit_access.hpp](include/oa/kingdoms/ui/gui/toolkit_access.hpp); use it
instead of writing another. It reads the core's records (`KingdomsWindow` and the controls that
begin with one; the desktop is `KingdomsUiBlock`) and holds no pointer to them.

1. Include `oa/kingdoms/ui/gui/toolkit_access.hpp` in your source. Link
   `oa-kingdoms-ui-gui`, which brings `oa-ui-toolkit`.
2. Build the access from three things the screen that owns the records gives you: a `ToolkitStore`
   (resolves a reference to its bytes and back, allocates and frees blocks, keeps names), a
   `ToolkitHooks` with the hooks your body reaches (a window's own handlers such as `dispatch`,
   `handle`, `focus_target`, `contains`, and the services: images, text, sound, keys), and the
   desktop's reference: `const ToolkitAccess access(store, hooks, desktop);`, or
   `ToolkitAccess(store, hooks)` for a body that needs no desktop. An unset hook ends the program and names
   it, so bind only what your body calls. A unit that must not include the toolkit's headers in
   its own header carries the store alone (`toolkit_store.hpp`), as `WidgetHooks` does.
3. Call the body with the record and the Kingdoms values from `toolkit_rules`, never the toolkit's:
   `ops::button_left_up(&button, &message, toolkit_rules::anim_button_press_rule, access)`,
   `ops::single_edit_key_down(&edit, &message, toolkit_rules::keys(),
   toolkit_rules::single_edit_no_disabled_state, toolkit_rules::single_edit_key_rules, edit_access)`
   (a single-line edit types one key fewer than an edit box, so its keys take
   `ToolkitSingleEditAccess`),
   `ops::desktop_route(&desktop, &message, ToolkitAccess::codes(), access)`. The message is
   `WindowMessage`; an event to a parent is `WindowNotify`. A stage button builds its access
   without `const` and sets `access.activate_order = toolkit_rules::stage_activate_order`
   before its release. `Dialog::construct` calls `Window::construct` with the plain window
   table and desktop records before installing the dialog table. The store supplies allocation
   and byte lookup, and the owner creates the brush. The window test checks all three state
   rows and the brush.
   `Window::destroy` releases remaining children, the name, brush, font, per-state handles
   and help text before dropping the sound, text, image and child vectors. A store
   supplies `adopt_name` for individually allocated names or `copy_name` for names in an
   arena. Clearing a menu name drops the reference and leaves the bytes in the arena.
   Bodies the access does not serve: `iwindow_init_fields` and `iwnd_on_bounds` (the Kingdoms
   records keep no creation serial, and the frame's button is not bound). For `gui_is_hit_or_manager`, pass `toolkit_rules::controls.miss` as the fourth
   argument to `ops::window_default_mouse_move`. This selects `MoveMiss::handle` for a miss
   without capture. Hits and captured moves call `apply_cursor`.
   For standard controls the owner binds `construct_window` to initialise the plain window
   and `control_table` to return its table for each `ControlTable` class. The access builds
   the gadget first, then installs the label, button, radio or check box table. Its caption
   operations use the store's text row and the owner's `create_text` and `release_text` hooks.
4. Test it the way `tests/toolkit_access_test.cpp` does: put the case's buffers in a small store,
   set the case's fields by name, script the hooks with the case's calls (each hook checks
   its arguments and answers the case's result), call your routine, and compare the bytes with
   the case's changes. `kingdoms-ui-gui-toolkit-access` runs one shared body of each family
   this way.
5. A caller in a later layer, which may not use the toolkit's headers (the game's start, for one),
   binds the same store and hooks (`ToolkitHooks` and `WindowNotify` are in
   [toolkit_hooks.hpp](include/oa/kingdoms/ui/gui/toolkit_hooks.hpp), apart from the access) and
   calls the plain functions of [desktop_routing.hpp](include/oa/kingdoms/ui/gui/desktop_routing.hpp)
   (`src/desktop_routing.cpp`): `route_desktop_message`, `press_button`, `track_button`,
   `release_button`, `activate_button`,
   `play_window_sound`, `window_hit`, `window_child_at`, `window_contains`,
   `window_focus_target`, `window_named`, `window_key_down`, `window_key_up` and the desktop's
   capture and hover. Each builds the access from a `DesktopRecords` and calls the shared body
   with `toolkit_rules`' values. `kingdoms-app-input` drives them through the main menu.
