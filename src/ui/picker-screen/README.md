# Picker screen

What the mutator picker (`src/ui/mutator-picker`) and the brain picker (`src/ui/brain-picker`) have in common. Library `oa-ui-picker-screen`, headers `include/oa/ui/picker_screen/`, namespace `oa::ui::picker_screen`. It reads no file, clock, preference or network, and it knows neither picker's model.

- `option.hpp`: an option a player sets (`OptionSpec`) and the values a number offers (`number_values`).
- `window.hpp`: the window's size, rows and columns (`window_size`, `picker_window`), the rows' heights and the badges' sizes, the footer, the widths of a button and a drop-down, all in Settings' sizes, and `draw_picker`.
- `layout.hpp`: the parts both layouts are built from: the texts and controls, the header, the two panes with their scrolling, the footer, a row, an option's control and a fact. `OptionRules` holds what the two pickers size differently. Each picker still writes its own layout, and decides which parts it shows and in which order.
- `state.hpp`: what a screen keeps between layouts (`ScreenState`: the focus, the panes' scrolls, the open drop-down, what is held), and the numbers of the controls both pickers have. A picker numbers its own controls from `controls::first_own`, and its rows' parts between the bands.
- `input.hpp`: what the pointer, a finger, the keys, the wheel and the controller do in the two panes, in the drop-down and in the list. Each function reads where things are from the display list the screen shows. What a press or a key means for the model stays with each picker, and so does everything the two do differently.

## Tests

The two pickers' own tests cover this module. What those tests share is in `tests/`: `picker_checks.hpp` (the synthetic font, finding a control, and the checks a layout's parts are held to), `picker_questions.hpp` (the checks of a question) and `picker_pictures.hpp` (the pictures of the draw tests, in the installed game's fonts).
