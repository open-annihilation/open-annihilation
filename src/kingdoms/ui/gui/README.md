# Kingdoms screen widgets

Target `oa-kingdoms-ui-gui`, header `oa/kingdoms/ui/gui.hpp`, namespace `oa::kingdoms::ui::gui`.

[Widget drawing and scrolling](include/oa/kingdoms/ui/gui/widget_draw.hpp) covers message box
teardown, page and panel sliders, and the house screen overlay.
The two views store scroll distances in pixels. Even one pixel of overflow shows the slider,
whose steps each cover three pixels. The screen owner supplies window, slider and drawing
services. A missing operation stops the program when used. `kingdoms-ui-gui-widgets` checks the
packed records, drawing order, lock lifetime and scroll boundaries with stand-in services, against
cases recorded from the original program.

150 routines are named and have no body yet. 21 parts each have a header, a source and a test.
Each source registers its names. Routines that are not named yet are absent from these lists.

| Part | Header | Source | Names |
| --- | --- | --- | --- |
| KingdomsGroupBox, AnimButton, BinkAnimButton, AnimProgressBar. | `anim_buttons.hpp` | `src/anim_buttons.cpp` | 28 |
| AnimButton, AnimStatic. | `anim_controls.hpp` | `src/anim_controls.cpp` | 4 |
| Window, SingleEdit, PageControl, SButton. | `button_edit.hpp` | `src/button_edit.cpp` | 14 |
| Moving text, help popup, consoles, pane control. | `chat_popup.hpp` | `src/gui-runtime-04.cpp` | 0 |
| CheckBox. | `check_box.hpp` | `src/check_box.cpp` | 5 |
| Show and hide children. | `child_visibility.hpp` | `src/child_visibility.cpp` | 0 |
| Named helpers. | `controls.hpp` | `src/controls.cpp` | 1 |
| Button, RadioButton. | `desktop_buttons.hpp` | `src/desktop_buttons.cpp` | 6 |
| Named helpers. | `dialog.hpp` | `src/dialog.cpp` | 3 |
| Gadget, Panel. | `gadget_panel.hpp` | `src/gadget_panel.cpp` | 10 |
| GridBox, DockBar, PageControl, IWindow. | `grid_page.hpp` | `src/grid_page.cpp` | 22 |
| Kingdoms_UI. | `gui_host.hpp` | `src/gui_host.cpp` | 2 |
| Named helpers. | `gui_services.hpp` | `src/gui_services.cpp` | 3 |
| Named helpers. | `item_page_state.hpp` | `src/item_page_state.cpp` | 2 |
| ListBox, SingleEdit. | `list_edit.hpp` | `src/list_edit.cpp` | 6 |
| Progress, GroupBox. | `progress_group.hpp` | `src/progress_group.cpp` | 11 |
| Panel, Slider, ListBox. | `slider_list.hpp` | `src/slider_list.cpp` | 0 |
| NoFocusBtn, InputHandler, FontHandler, TextHandler. | `text_handler.hpp` | `src/text_handler.cpp` | 20 |
| Named helpers. | `widget_stream_load.hpp` | `src/widget_stream_load.cpp` | 2 |
| Dialog. | `window.hpp` | `src/window.cpp` | 1 |
| Window. | `window_record.hpp` | `src/window_record.cpp` | 10 |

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
