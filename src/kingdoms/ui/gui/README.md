# Kingdoms screen widgets

Target `oa-kingdoms-ui-gui`, header `oa/kingdoms/ui/gui.hpp`, namespace `oa::kingdoms::ui::gui`.

`desktop_services.hpp` and `src/gui-runtime-07.cpp` handle desktop hit testing, font loads
with a color, and sound references, notifications and stream entries. The caller supplies
the installed records and `DesktopServiceHooks`. An absent handler returns zero for a hit
or -1 for a slot and skips notifications and writes. An installed handler requires the
requested operation. `kingdoms-ui-gui-desktop-services` checks calls and results with
and without each handler.

[Widget drawing and scrolling](include/oa/kingdoms/ui/gui/widget_draw.hpp) covers message box
teardown, page and panel sliders, and the house screen overlay.
The two views store scroll distances in pixels. Even one pixel of overflow shows the slider,
whose steps each cover three pixels. The screen owner supplies window, slider and drawing
services. A missing operation stops the program when used. `kingdoms-ui-gui-widgets` checks the
packed records, drawing order, lock lifetime and scroll boundaries with stand-in services, against
cases recorded from the original program. The house overlay asks whether its dialog is shown through
the toolkit's shared test, over the records `WidgetDrawHooks::records` resolves.

`desktop_buttons.hpp` handles desktop drawing, focus, capture and hit testing, button
events and streams, and radio pictures and captions. Desktop cleanup detaches each window
through `util_destroy_node`, runs its delete handler and restarts at the first slot.
A vacant first slot leaves the pointer height as the deep hit until a window wins.
The menu uses the desktop routing calls for plain button presses,
moves and releases. The desktop button unit keeps its pending entries until it binds its slots.
`kingdoms-ui-gui` checks the call order, record changes and stream errors.

`grid_page.hpp` and `src/gui-runtime-23.cpp` hold the grid box, dock bar, page control and frame
routines: their saves and loads over text streams, the cell and page lists, and their pointer, key
and focus handlers. The lists are the records' own vectors in the screen owner's store
(`GridPageHooks::records`); a full vector moves to a larger block from the owner, and a block the
owner refuses ends the program naming the list. The dock bar's right and middle buttons, the class
tests, a page control's tab events and a frame's focus scan, minimise, drag and Enter key call the
toolkit's shared bodies through `ToolkitAccess`. The dock bar's pointer move and the grid box's
construction and cell fill wait on the toolkit's desktop and routing bodies, and the page control's
draw on its widget draws. `kingdoms-ui-gui-grid-page` checks every routine against cases recorded
from the original program.

`gui-runtime-14.cpp` handles window parenting and stacking, focus, keys, names, placement,
point searches, brushes, fonts, cursors, state resources and saved layouts. The window
routines declared in `desktop_routing.hpp` share those definitions. Layouts use the
screen's record store for names, children and state handles. The unit owner supplies
the link values used to total a unit's marked amounts.

The desktop processes pending input before pulsing window trees and the cursor
on the display clock. It catches up by at most five pulses per frame and removes
closed windows even when the clock stands still.

The dialog routines in `src/dialog.cpp` cycle focus, handle the three pointer buttons,
close a window, pump messages, send a named left click and hit-test children. A shown
dialog keeps a miss and the last child hit wins. A hidden dialog asks its parent
for focus forwards. Closing a filled window tests visibility again before updating
the covering count. `kingdoms-ui-gui` checks the records and call order.

Animated labels advance on their own frame delay. Sequences repeat or hold the last
picture and notify the parent, which can change the active state before the next delay
is read. A progress bar keeps its previous value for requests outside its range.

`progress_group.hpp` covers progress bar construction and states, desktop sizing, text streams,
group box drawing, hit testing, focus and notifications, and desktop window lookup, ordering
and destruction. The desktop owner releases the window list after the last child is gone.
`kingdoms-ui-gui` checks the records, stream text, flush failures and call order.

12 routines are named and have no body yet. 21 parts each have a header, a source and a test.
Each source registers its names. Routines that are not named yet are absent from these lists.

| Part | Header | Source | Names |
| --- | --- | --- | --- |
| KingdomsGroupBox, AnimButton, BinkAnimButton, AnimProgressBar. | `anim_buttons.hpp` | `src/gui-runtime-13.cpp` | 0 |
| Animated controls, dialog backdrop, chat rows and desktop sizing. | `anim_controls.hpp` | `src/anim_controls.cpp` | 0 |
| Window, SingleEdit, PageControl, SButton. | `button_edit.hpp` | `src/button_edit.cpp` | 0 |
| Moving text, help popup, consoles, pane control. | `chat_popup.hpp` | `src/gui-runtime-04.cpp` | 0 |
| CheckBox. | `check_box.hpp` | `src/check_box.cpp`, `src/gui-runtime-18.cpp` | 1 |
| Show and hide children. | `child_visibility.hpp` | `src/child_visibility.cpp` | 0 |
| Check box state and desktop updates. | `controls.hpp` | `src/gui-runtime-09.cpp` | 0 |
| Desktop, Button, RadioButton. | `desktop_buttons.hpp` | `src/desktop_buttons.cpp` | 9 |
| Dialog and window events. | `dialog.hpp`, `window.hpp` | `src/dialog.cpp` | 0 |
| Gadget, Panel. | `gadget_panel.hpp` | `src/gadget_panel.cpp` | 0 |
| GridBox, DockBar, PageControl, IWindow. | `grid_page.hpp` | `src/grid_page.cpp` | 1 |
| Kingdoms_UI. | `gui_host.hpp` | `src/gui_host.cpp` | 0 |
| Desktop, picture and text forwards. | `gui_services.hpp` | `src/gui_services.cpp` | 0 |
| Button state, floating dock outlines, grid items and tabs. | `item_page_state.hpp` | `src/item_page_state.cpp` | 0 |
| ListBox, SingleEdit. | `list_edit.hpp` | `src/list_edit.cpp`, `src/gui-runtime-17.cpp` | 0 |
| Progress, GroupBox. | `progress_group.hpp` | `src/progress_group.cpp` | 0 |
| Panel, Slider, ListBox. | `slider_list.hpp` | `src/slider_list.cpp` | 0 |
| NoFocusBtn, InputHandler, FontHandler, TextHandler. | `text_handler.hpp` | `src/gui-runtime-21.cpp` | 0 |
| Named helpers. | `widget_stream_load.hpp` | `src/widget_stream_load.cpp` | 1 |
| Dialog. | `window.hpp` | `src/window.cpp` | 0 |
| Window. | `window_record.hpp` | `src/window_record.cpp` | 0 |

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
`kingdoms-ui-gui-list-edit` checks these behaviours, the active byte and caret colour, and the
slider, list and label saves, including the selection brush and failed stream positions.

`src/gui-runtime-22.cpp` builds windows, grids, page controls, single-line edits, scroll
buttons, stage buttons and edit boxes. The screen supplies `WidgetConstructionHooks` for
the base records and streams. Its `ToolkitStore` owns the controls and the edit text.
Scroll release, pointer forwarding, edit keys and captions use `ToolkitAccess`. A disabled
scroll button releases capture and calls the window's own move handler, which handles
even a miss. A drag sends the message reference to the parent. `kingdoms-ui-gui-runtime-22`
checks these calls, the dock class name, the streams and the changed bytes. Stage tracking
and keys, the edit class test and caret height await shared toolkit operations.

`gui_label_activity_level` paints an activity label. `kingdoms_ui_destroy` shuts the interface
down. `gui_load_console_static` uses `load_window_from_control` to copy the console label.
`gui_edit_state_word` reads the frame id of the window's current state.
The caller supplies the picture services, the interface call tables and handlers, the
control reader and writer, and the store for the frame array. `kingdoms-ui-gui-runtime-24`
checks the label, shutdown order, control text and signed frame selection.

Gadget and panel loading reads a font, a brush, a cursor and a picture through the handler
the caller supplies, reads an anchor layer's place and file name, and links those
layers from a head the caller owns. Drawing a gadget or a panel and constructing a
slider call the toolkit's shared bodies through `ToolkitAccess`, over the records the
owner's `ToolkitStore` resolves (`GadgetPanelHooks`): a window under a hidden parent
paints nothing. The slider's gadget part and the paints are the screen's routines.

The caller supplies the desktop, the picture handler or the text handler. The part stores a
desktop width or height, reads or writes a picture id, and reads a text id or a text width.
With no handler supplied, a picture or text id is -1 and a text width is 0. A stream and a
text reference are passed through to the call the screen supplies. An unset call ends the
program and names it.

`gui_is_checked_up` reads the current state of a `KingdomsCheckBox`. Only a checked,
released box qualifies. `gui_update_desktop` removes closed windows before pulsing and
drawing the surviving windows. The desktop owner must supply all three operations.
`kingdoms-ui-gui-controls` checks those two calls. The shared control bindings are described below.

`src/gui-runtime-06.cpp` initializes dialogs, searches descendants, handles mouse moves,
loads state frames and queries image information. The desktop supplies window references
and image services through `WindowHooks` and `ImageInfoHooks`. A missing operation stops
the program when first needed. A mouse move is handled even if it misses the window.
`kingdoms-ui-gui-window` checks these operations and, when available, the shared toolkit.

`gui_is_disabled` tests the window state. `gui_move_dock_outline` fits the drag rectangle to
the desktop, checking the near edge first on each axis. `gui_enable_grid_item` and
`gui_disable_grid_item` change the first exact name match and refresh the page even when
the state is unchanged. `gui_has_notify_id` recognises a tab even if it has no page.
The screen owner must supply desktop dimensions, list and record access, and grid refresh
through `ItemPageHooks`. The tests check the changed bytes of the packed records, the order of
desktop queries and the state that the grid displays at refresh.

`Panel::construct` sets up a panel in an existing window. `gui_set_slider_range` divides
the value by the old maximum before scaling it. `gui_list_box_stream_read` restores the
selection colours and visible rows before reading the gadget. These operations use the
packed controls and require the host to supply `SliderListHooks`. The widget tests check
the resulting records, the thumb request and the brush and gadget calls.

Most window, slider, list, button, and desktop behaviour already lives in the shared toolkit,
over that toolkit's own records. This module passes no parameters into it
(`supplied_parameters()` is empty) and does not copy those routines.

`not_implemented` prints `not implemented:` and the name it is given, then ends the program.

`kingdoms-ui-gui` prints every registered name, checks each part's list, checks that no
parameters are supplied, and checks that calling `not_implemented` ends the program and
writes the name it was given. Each part's test checks that part's list.

## Check boxes

`check_box.hpp` and `src/gui-runtime-18.cpp` store four picture names, forward
pointer presses, and load and save a check box. The picture names go to states
1, 2, 3 and 4, including a null or empty name. A left double-click and a right
press forward to the press answer. A right release forwards to the release
answer. A right double-click forwards to the right-press handler. A load reads
one integer, discards it, reads the caption inset, then loads the gadget. A
save writes a count, a space, the caption inset, another space and a line end,
flushes, then writes the gadget. The screen supplies `CheckBoxHooks` and
`CheckBoxPressAccess` and does not bind them yet. A missing operation ends the
program. `kingdoms-ui-gui-check-box` checks each operation against cases
recorded from the program. The screen can bind the seven shared check box operations
through its `ToolkitAccess` as follows.

- `access.check_box_create(&box)` builds the gadget, clears the inset and installs
  the check box table. It allocates five states, selects 3 and sets the inset to 6.
- `access.check_box_set_caption(&box, text, style)` replaces states 0 through 4 in
  order, including a clear. This supplies the pending `CheckBox::set_state_texts` slot.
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
tracking and keys. The screen's `CheckBoxPressAccess` press and release slots
correspond to `ops::check_box_left_down` and `ops::check_box_left_up` with those rules.

The animated controls use `KingdomsWindow` and caller-owned picture lists. Each state
starts with one missing picture. Changing state restarts the sequence and clears its
completion bits. Buttons move state 1 text one pixel right and down. Animated labels
draw their children after the focus frame. The shared toolkit supplies the desktop,
images, text and drawing. The host supplies `AnimHooks` for window operations,
resource lookup and chat rows. The tests check those calls,
state changes, chat column widths and which dialog paints the backdrop.

## Text ticker

`text_ticker.hpp` and `src/gui-runtime-02.cpp` handle the text ticker.
`queue_ticker_line` puts tips behind pending lines and announcements in front.
`prepend_ticker_tip` builds the list of installed tips in file order. A fixed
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
against cases recorded from the program: drawing, closing, the click, queueing a line,
saving an announcement and the pulse (movement, refills and sound limits), and how the
stores grow.

## Moving text and help popups

`chat_popup.hpp` and `src/gui-runtime-04.cpp` handle moving text, help popup
construction, registration and update console painting (one backdrop routine, `draw_console_backdrop`,
for every console of this shape), and the request that asks the pane's control for state 2
(ignored by a control with two states or fewer). The text list is circular. Only a change in whole ticks after
the delay moves a line, even when several ticks elapse at once. A timed popup
starts centred and preserves an existing mouse capture.

The caller supplies the list and slider storage and binds `PopupHooks` to the
widget, desktop, drawing and text services. The screens do not bind these
services yet. `kingdoms-ui-gui-popup` checks the records and drawing order.

## Room lists and a list's slider

`room_lists.hpp` and `src/gui-runtime-12.cpp` load a chat-room list, a battle list and a
locator list from another control, and add a slider to a list. The three loads share
`load_window_from_control`: the source's type code is written in decimal, then a space,
then the source, and the destination reads what follows the type code. The text store
holds 1283 bytes, the largest of those template records with the slider they
already hold. Rows are attached to the copy after the write. A larger write
ends the program and names the control text.

The slider asks for 0x79 bytes. It is placed at the list's left and top, with the list's
width and a height of 20. The label is bound with mode 1, and the list range becomes the
item count after the slider is attached, minus one. When no storage is available the
slider is still placed, and the program ends, naming the slider, before the label is bound.

The screen that owns the controls binds `RoomListHooks` and `SliderChildHooks`. An unset
operation ends the program and names the call. `kingdoms-ui-gui-room-lists` checks the
recorded results.

## Text and input

`text_handler.hpp` and `src/gui-runtime-21.cpp` manage the 1,500 text slots, measure
glyphs and text prefixes, draw labels, copy image names and save and load text and
focus-free buttons. Glyph widths use the text module’s named font fields.
The desktop supplies the text spans, method references
and `TextHooks` for resolving records, looking up names, drawing, button operations
and polling input. A missing operation stops the program when used. A text slot
keeps its style after the last release. Peeking and taking a `WindowMessage` both
prefer mouse input to keys and keys to changes in the display sample. Only taking
the sample updates the generation. The screen still needs to supply the fields
inside the text, input and image records. `kingdoms-ui-gui` checks these operations,
including stream errors, slot limits and the shared button class test.
`TextHandler::retain_string` adds a reference to any of the 1,500 slots whose count is
not zero.

## Animated buttons and help text

`anim_buttons.hpp` covers group box notices, message box answers, animated buttons,
movie buttons, active radios, progress children, hover help and child cursor changes.
The screen supplies `WidgetHooks` with the desktop, record store and resource handlers.
The button uses the same `AnimButton` and picture rows as the drawing code. Each row
must have space for its longest sequence, including one entry for a missing picture.
The last extension of the file name gives way to the state number. States 1 and 6 loop.

A release in state 1 or 3 selects state 4 and activates only on a hit. The shared
toolkit handles the release through `ToolkitAccess`. The screen still owns control
construction, attachment and teardown. `kingdoms-ui-gui-anim-buttons` checks these
operations, their notifications and the changed records.

## Calling the toolkit

The interface toolkit's shared bodies (`oa::boneyards::ops`, in `oa/boneyards/operations.hpp`,
`oa/boneyards/controls.hpp` and `oa/boneyards/routing.hpp`) take an access that reads and writes a game's records. The Kingdoms one
is `ToolkitAccess` in [toolkit_access.hpp](include/oa/kingdoms/ui/gui/toolkit_access.hpp); use it
instead of writing another. It reads the core's records (`KingdomsWindow` and the controls that
begin with one; the desktop is `KingdomsUiBlock`) and holds no pointer to them.

1. Include `oa/kingdoms/ui/gui/toolkit_access.hpp` in your source. Its target links
   `oa-boneyards-toolkit`; the gui library and its tests do.
2. Build the access from three things the screen that owns the records gives you: a `ToolkitStore`
   (resolves a reference to its bytes and back, allocates and frees blocks, keeps names), a
   `ToolkitHooks` with the hooks your body reaches (a window's own handlers such as `dispatch`,
   `handle`, `focus_target`, `contains`, and the services: images, text, sound, keys), and the
   desktop's reference: `const ToolkitAccess access(store, hooks, desktop);`, or
   `ToolkitAccess(store, hooks)` for a body that needs no desktop. An unset hook ends the program and names
   it, so bind only what your body calls. A unit that must not include the toolkit's headers in
   its own header carries the store alone (`toolkit_store.hpp`), as `WidgetDrawHooks` does.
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
   `util_destroy_node` detaches a window through the shared `window_destroy` walk.
   Its owner supplies the closing handler, the delete handler for detached children and
   desktop removal. The caller still owns the detached window and its parent reference.
   `Window::destroy` releases remaining children, the name, brush, font, per-state handles
   and help text before dropping the sound, text, image and child vectors. A store
   supplies `adopt_name` for individually allocated names or `copy_name` for names in an
   arena. Clearing a menu name drops the reference and leaves the bytes in the arena.
   A frame's notify handler takes `ToolkitFrameAccess`. Bodies the access does not serve yet:
   `iwindow_init_fields` and
   `iwnd_on_bounds` (the Kingdoms records keep no creation serial, and the frame's button is not
   bound). For `gui_is_hit_or_manager`, pass `toolkit_rules::controls.miss` as the fourth
   argument to `ops::window_default_mouse_move`. This selects `MoveMiss::handle` for a miss
   without capture. Hits and captured moves call `apply_cursor`.
   For standard controls the owner binds `construct_window` to initialise the plain window
   and `control_table` to return its table for each `ControlTable` class. The access builds
   the gadget first, then installs the label, button, radio or check box table. Its caption
   operations use the store's text row and the owner's `create_text` and `release_text` hooks.
4. Test it the way `tests/toolkit_access_test.cpp` does: put the case's buffers in a small store,
   set the recorded fields by name, script the hooks with the recorded calls (each hook checks
   its arguments and answers the recorded result), call your routine, and compare the bytes with
   the recorded changes. Record a new case with `oa-record-cases` only where none exists.
   `kingdoms-ui-gui-toolkit-access` runs one shared body of each family this way.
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
