# Toolkit

Windows, rows, edits, the bitmap faces and the modern chat line.

## Entry points

`oa/boneyards/toolkit.hpp`. Formulas, and the window, button, slider, list,
edit and dialog operations that take a caller's record, are
`oa/boneyards/records.hpp` and `oa/boneyards/operations.hpp`; the desktop,
its routing, the forward handlers, the class tests, the panel and group box
focus scans and the minimisable frame are `oa/boneyards/routing.hpp`; all in
the header library `oa-boneyards-toolkit-records` (no further dependency). The toolkit library is
`oa-boneyards-toolkit`. The chat line that calls the engine is
`oa-boneyards-toolkit-chat` (`src/modern_chat_engine.cpp`), which the toolkit
library does not compile.

What differs between callers is a parameter: the record access, the key
codes, the message codes, the rectangle span, the desktop margin and the
slider delay, and five rules: how an edit box stores a typed key and
measures its text (`insert_key`, `measure_text`), whether its trim loop
stops at an empty field (`TrimStop`), whether a button notifies before it
plays its sound (`ActivateOrder`), the direction a record that cannot take
focus asks its parent in (`ParentAsk`), and whether a single-line edit
tests its disabled state and a composition (`TextKeyRules`). The toolkit
passes its own: UTF-8, stop at empty, sound first, the same direction, both
tests. The desktop's caller binds a window's dispatch, hit test, destroy and
pulse, routes keys itself (`route_key`; `desktop_key_to_focus` gives a key to
the focus only), says whether a click may move the focus
(`click_focus_allowed`), and may note pointer messages and focus changes
(`note_pointer`, `focus_leaving`, `focus_arrived`, `focus_changed`). The
toolkit routes keys through its keyboard navigation, keeps a click's focus
from a disabled face or a window with no name, caption or area, and keeps its
keyboard ring and the window that opened a dialog there. A shown top-level
window marked `modal` holds the desktop until it is answered.

### Standard controls

`oa/boneyards/controls.hpp` shares gadget, label, push button, radio and
check box construction. The caller supplies storage, the base constructor,
the handler table installer and the field setters. Radios use
`ops::button_create` with their own table. Each class uses
`ops::is_class_named`, and the controls with named states, including progress
bars, pass their label tables to `ops::window_plain_state_index` and
`ops::window_plain_state_name`. Both the state count and table length bound the lookup.

The key and pointer handlers take the window, the caller's access and
`ControlRules`. The toolkit passes moves outside an uncaptured window on,
limits sound and caption slots to the visual state count and writes the
tracked check box face even if unchanged. Callers with fixed slots provide
storage for each slot they use. The stage stores the previous state and
caption through a callback, and radios check the sibling count again after
each selection notice.

### Edit controls

`oa/boneyards/edits.hpp` shares single-line construction, teardown, colours,
selection, caret and word movement, plus edit-box insertion, deletion and
caret height. The caller owns the records and supplies the character lookup,
text storage, scrolling and font measurements. Word Left crosses at most one
space before the word. Word Right crosses all spaces after it.

The toolkit counts UTF-8 characters and measures the password mask when set.
A byte-based box can measure the existing string and the full key before
testing capacity (`MeasureOrder::before_limit`). Its character count includes
embedded zeroes. Storage must leave room for the terminating byte even at
the character limit.

`boneyards-kingdoms-records` compares the packed edits and their service
calls with the cases in `edit_cases.hpp`. `boneyards-shared-bodies` checks
the native handlers, UTF-8 boundaries and a third cursor layout.

### Lists and sliders

`oa/boneyards/scroll.hpp` shares list construction and teardown, row
insertion, removal, layout and selection, slider tracks, paging, arrow
repeat and pointer handling. `ops::list_add_unique` grows the window array
through the owner and inserts each window at most once.

Pass the record and the owner's access. Its `ScrollRules` give the message
codes, held buttons, release behaviour and layout rules. A range can be a
count of rounded positions or an inclusive maximum with fractional steps.
The toolkit uses a count, clears repeat on release, unlinks a removed row
and sets the page step from the final layout. A list reserves child zero
for its slider. A row touching the bottom edge stays hidden.

### Widget drawing

`oa/boneyards/drawing.hpp` shares the paints for buttons, labels, sliders,
lists, grids, dock bars, frames, progress bars and both text edits. A radio
uses `button_draw` and a page uses `group_box_draw`. Pass the base window
to these two, `static_draw`, `slider_draw` and `grid_box_draw`. The other
draws take the control itself. Each takes the owner's access last.
`set_outline` stores the proposed dock rectangle. `draw_focus_frame`
takes the service, the rectangle and the function that calls the service.

`DrawRules` selects the state row bounds, when a button reads its caption,
the width beside a check mark, the zero-range fill, the single-line edit's
child draw and the left alignment style. The toolkit uses the remaining
width beside a check mark and paints a single-line edit's children even
when it is hidden. Its access also handles modern labels, input method
composition and password masks. Kingdoms uses `ToolkitAccess` with
`toolkit_rules::drawing`. Its owner binds the image, text and frame
services, the edit caret slot and the child handlers.

## State

Reads the installed services and the font atlases. Writes the windows'
pixels. The chat line reads the engine's modern faces when modern fonts
are on.

## Invariants

Release options are compile definitions on this library, all off. The chat
engine is not part of the toolkit archive, so a test that wants it links
`oa-boneyards-toolkit-chat`.

## Tests

`boneyards-font-atlases`, `boneyards-modern-chat`, `boneyards-records-shape`,
`boneyards-kingdoms-records`, and the window, edit and resource checks.
Names that contained the word "test" drop that word.
`boneyards-records-shape` runs the shared formulas on a packed record whose
parent, name and children are 32-bit slots and whose integers are unaligned,
and on a record that keeps native pointers. It links `oa-boneyards-toolkit-records`
only. `boneyards-kingdoms-records` instantiates the shared operations over
packed Kingdoms records and links that header library plus the Kingdoms
record headers, and checks the edit box, the button activation and the
focus fallback against reference cases.
`boneyards-kingdoms-routing` runs the desktop, routing, forward, class-test,
focus-scan and frame bodies over packed Kingdoms records and a packed desktop,
and checks the routing, the focus change, the owned-window cleanup and the
panel's focus scan against reference cases. `boneyards-routing-shape` runs the
same bodies on a made-up record shape. Both link the header library only. `boneyards-shared-bodies` runs the
same bodies on the toolkit's own windows. `boneyards-window` also walks a
tree whose pulse and draw slots remove a later sibling.

The standard control cases in `boneyards-kingdoms-records` run through the
GUI's `ToolkitAccess` and check the records and ordered service calls.
The test links the GUI target for that access. The shared header library
remains independent of the GUI.
`boneyards-shared-bodies` exercises the toolkit's control tables, a radio
group that grows during notification, and state operations on a third shape.

The same tests exercise every widget draw. The toolkit test checks the
ordered paints through the actual control tables and a progress bar with
a different record layout. The packed test checks reference rectangles,
brushes, strings, child order and all changes to the control.

The scroll tests exercise both record layouts, including reversed tracks,
drag rounding, repeat timing, row visibility, selection notices and removal.
The packed cases check changed bytes and calls. A third layout adds a child
during a state change to check that the walk visits it.

## Limitations

The modern chat faces are the engine's extension faces. They are not safe to
use from two threads at once; the engine locks its own calls.
