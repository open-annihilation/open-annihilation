# Interface toolkit

The window, control, scroll and edit bodies that the online client's windows
and Kingdoms' interface both run, and the resource services both draw and
sound through. A caller keeps its own records, pictures, key codes and rules;
the bodies reach them through an access the caller passes.

## Entry points

`oa/ui/toolkit/records.hpp` holds the formulas and
`oa/ui/toolkit/operations.hpp` the window, button, slider, list, edit and
dialog operations that take a caller's record.
`oa/ui/toolkit/routing.hpp` holds the desktop, its routing, the forward
handlers, the class tests, the panel and group box focus scans and the
minimisable frame. The controls, edits, scrolling and drawing are below.

`oa/ui/toolkit/services.hpp` is the set of nine services (images, texts,
fonts, keys, colours, cursors, sounds, frames and the desktop), each a table of
function pointers that a game or a test installs with `services_install`, and
the calls to them that do nothing while none is installed. The desktop's record
belongs to the client that has one.

The library is `oa-ui-toolkit`. Its users are Kingdoms' widgets
([ToolkitAccess](../../kingdoms/ui/gui/README.md)) and the online client's
windows ([boneyards/toolkit](../../boneyards/toolkit/README.md)). Total
Annihilation's own screens have their own controls.

What differs between callers is a parameter: the record access, the key
codes, the message codes, the rectangle span, the desktop margin and the
slider delay, and five rules: how an edit box stores a typed key and
measures its text (`insert_key`, `measure_text`), whether its trim loop
stops at an empty field (`TrimStop`), whether a button notifies before it
plays its sound (`ActivateOrder`), the direction a record that cannot take
focus asks its parent in (`ParentAsk`), and whether a single-line edit
tests its disabled state and a composition (`TextKeyRules`). The online client
passes its own: UTF-8, stop at empty, sound first, the same direction, both
tests. The desktop's caller binds a window's dispatch, hit test, destroy and
pulse, routes keys itself (`route_key`; `desktop_key_to_focus` gives a key to
the focus only), says whether a click may move the focus
(`click_focus_allowed`), and may note pointer messages and focus changes
(`note_pointer`, `focus_leaving`, `focus_arrived`, `focus_changed`). The
online client routes keys through its keyboard navigation, keeps a click's focus
from a disabled face or a window with no name, caption or area, and keeps its
keyboard ring and the window that opened a dialog there. A shown top-level
window marked `modal` holds the desktop until it is answered.

### Standard controls

`oa/ui/toolkit/controls.hpp` shares gadget, label, push button, radio and
check box construction. The caller supplies storage, the base constructor,
the handler table installer and the field setters. Radios use
`ops::button_create` with their own table. Each class uses
`ops::is_class_named`, and the controls with named states, including progress
bars, pass their label tables to `ops::window_plain_state_index` and
`ops::window_plain_state_name`. Both the state count and table length bound the lookup.

The key and pointer handlers take the window, the caller's access and
`ControlRules`. The online client passes moves outside an uncaptured window on,
limits sound and caption slots to the visual state count and writes the
tracked check box face even if unchanged. Callers with fixed slots provide
storage for each slot they use. The stage stores the previous state and
caption through a callback, and radios check the sibling count again after
each selection notice.

### Edit controls

`oa/ui/toolkit/edits.hpp` shares single-line construction, teardown, colours,
selection, caret and word movement, plus edit-box insertion, deletion and
caret height. The caller owns the records and supplies the character lookup,
text storage, scrolling and font measurements. Word Left crosses at most one
space before the word. Word Right crosses all spaces after it.

The online client counts UTF-8 characters and measures the password mask when set.
A byte-based box can measure the existing string and the full key before
testing capacity (`MeasureOrder::before_limit`). Its character count includes
embedded zeroes. Storage must leave room for the terminating byte even at
the character limit.

`boneyards-kingdoms-records` compares the packed edits and their service
calls with the cases in `edit_cases.hpp`. `boneyards-shared-bodies` checks
the native handlers, UTF-8 boundaries and a third cursor layout.

### Lists and sliders

`oa/ui/toolkit/scroll.hpp` shares list construction and teardown, row
insertion, removal, layout and selection, slider tracks, paging, arrow
repeat and pointer handling. `ops::list_add_unique` grows the window array
through the owner and inserts each window at most once.

Pass the record and the owner's access. Its `ScrollRules` give the message
codes, held buttons, release behaviour and layout rules. A range can be a
count of rounded positions or an inclusive maximum with fractional steps.
The online client uses a count, clears repeat on release, unlinks a removed row
and sets the page step from the final layout. A list reserves child zero
for its slider. A row touching the bottom edge stays hidden.

### Widget drawing

`oa/ui/toolkit/drawing.hpp` shares the paints for buttons, labels, sliders,
lists, grids, dock bars, frames, progress bars and both text edits. A radio
uses `button_draw` and a page uses `group_box_draw`. Pass the base window
to these two, `static_draw`, `slider_draw` and `grid_box_draw`. The other
draws take the control itself. Each takes the owner's access last.
`set_outline` stores the proposed dock rectangle. `draw_focus_frame`
takes the service, the rectangle and the function that calls the service.

`DrawRules` selects the state row bounds, when a button reads its caption,
the width beside a check mark, the zero-range fill, the single-line edit's
child draw and the left alignment style. The online client uses the remaining
width beside a check mark and paints a single-line edit's children even
when it is hidden. Its access also handles modern labels, input method
composition and password masks. Kingdoms uses `ToolkitAccess` with
`toolkit_rules::drawing`. Its owner binds the image, text and frame
services, the edit caret slot and the child handlers.

## State

The installed service set, one for the process. Everything else is in the
caller's records.

## Tests

`boneyards-records-shape` runs the formulas on a packed record whose parent,
name and children are 32-bit slots and whose integers are unaligned, and on a
record that keeps native pointers. `boneyards-routing-shape` runs the desktop,
routing, forward, class-test, focus-scan and frame bodies on a made-up record.
`boneyards-kingdoms-routing` runs them over packed Kingdoms records and a
packed desktop, and checks the routing, the focus change, the owned-window
cleanup and the panel's focus scan against reference cases.
`boneyards-kingdoms-records` runs the shared operations over packed Kingdoms
records and checks the edit box, the button activation and the focus fallback
against reference cases. It goes through the GUI's `ToolkitAccess`, so it alone
links the GUI; the library stays independent of it. It also checks the standard
controls and every widget draw: reference rectangles, brushes, strings, child
order, ordered service calls and all changes to the control.
`boneyards-shared-bodies`, in the online client's toolkit, runs the same bodies
on its windows and on further record shapes.

The scroll tests exercise both record layouts, including reversed tracks,
drag rounding, repeat timing, row visibility, selection notices and removal.
