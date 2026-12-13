# Kingdoms screen widgets

Target `oa-kingdoms-ui-gui`, header `oa/kingdoms/ui/gui.hpp`, namespace `oa::kingdoms::ui::gui`.

[Widget drawing and scrolling](include/oa/kingdoms/ui/gui/widget_draw.hpp) covers message box
teardown, page and panel sliders, and the house screen overlay.
The two views store scroll distances in pixels. Even one pixel of overflow shows the slider,
whose steps each cover three pixels. The screen owner supplies window, slider and drawing
services. A missing operation stops the program when used. `kingdoms-ui-gui-widgets` checks the
packed records, drawing order, lock lifetime and scroll boundaries with stand-in services, against
cases recorded from the original program.

154 routines are named and have no body yet. 20 parts each have a header, a source and a test.
Each source registers its names. Routines that are not named yet are absent from these lists.

| Part | Header | Source | Names |
| --- | --- | --- | --- |
| KingdomsGroupBox, AnimButton, BinkAnimButton, AnimProgressBar. | `anim_buttons.hpp` | `src/anim_buttons.cpp` | 28 |
| AnimButton, AnimStatic. | `anim_controls.hpp` | `src/anim_controls.cpp` | 4 |
| Window, SingleEdit, PageControl, SButton. | `button_edit.hpp` | `src/button_edit.cpp` | 14 |
| CheckBox. | `check_box.hpp` | `src/check_box.cpp` | 5 |
| Named helpers. | `child_visibility.hpp` | `src/child_visibility.cpp` | 2 |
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
| Panel. | `slider_list.hpp` | `src/slider_list.cpp` | 2 |
| NoFocusBtn, InputHandler, FontHandler, TextHandler. | `text_handler.hpp` | `src/text_handler.cpp` | 20 |
| Named helpers. | `widget_stream_load.hpp` | `src/widget_stream_load.cpp` | 2 |
| Dialog. | `window.hpp` | `src/window.cpp` | 1 |
| Window. | `window_record.hpp` | `src/window_record.cpp` | 10 |

Most window, slider, list, button, and desktop behaviour already lives in the shared toolkit,
over that toolkit's own records. This module passes no parameters into it
(`supplied_parameters()` is empty) and does not copy those routines.

`not_implemented` prints `not implemented:` and the name it is given, then ends the program.

`kingdoms-ui-gui` prints every registered name, checks each part's list, checks that no
parameters are supplied, and checks that calling `not_implemented` ends the program and
writes the name it was given. Each part's test checks that part's list.
