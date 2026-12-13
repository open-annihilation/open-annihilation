# Kingdoms screen widgets

Target `oa-kingdoms-ui-gui`, header `oa/kingdoms/ui/gui.hpp`, namespace `oa::kingdoms::ui::gui`.

21 routines are named and have no body yet. Nine parts each have a header, a source and a test.
Each source registers its names. Routines that are not named yet are absent from these lists.

| Part | Header | Source | Names |
| --- | --- | --- | --- |
| Drawing a control and stepping a slider button. | `widget_draw.hpp` | `src/widget_draw.cpp` | 2 |
| Laying out one line of ticking text. | `text_ticker.hpp` | `src/text_ticker.cpp` | 1 |
| The chat-line popup and a pane widget value. | `chat_popup.hpp` | `src/chat_popup.cpp` | 2 |
| Animated buttons and labels, and the user-chat row. | `anim_controls.hpp` | `src/anim_controls.cpp` | 6 |
| Dialog construction, pointer hits, and a frame-slot string. | `window.hpp` | `src/window.cpp` | 3 |
| Panel construction and reading a list box. | `slider_list.hpp` | `src/slider_list.cpp` | 2 |
| Whether a check box is checked and up. | `controls.hpp` | `src/controls.cpp` | 1 |
| Disabled controls and notify ids. | `item_page_state.hpp` | `src/item_page_state.cpp` | 2 |
| Showing and hiding a window's children. | `child_visibility.hpp` | `src/child_visibility.cpp` | 2 |

Most window, slider, list, button, and desktop behaviour already lives in the shared toolkit,
over that toolkit's own records. This module passes no parameters into it
(`supplied_parameters()` is empty) and does not copy those routines.

`not_implemented` prints `not implemented:` and the name it is given, then ends the program.

`kingdoms-ui-gui` prints every registered name, checks each part's list, checks that no
parameters are supplied, and checks that calling `not_implemented` ends the program and
writes the name it was given. Each part's test checks that part's list.
