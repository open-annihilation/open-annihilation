# First-run setup

The welcome a player sees at the first main menu: a language, what online features do, and where the Library and Settings buttons are. Before a game is there, the same screen asks which games to set up and copies them.

## Entry points

`decide` says whether the setup shows. `lay_out`, `key`, `pointer` and `draw` are one step. `place_coaches` keeps the two coach marks off the OA buttons. `setup_scale_percent` and `setup_frame` give the scale and the room the hosts lay a window out in: the room holds at most `setup_room`, Regular's 960 by 540, and a larger window draws it larger. `step_before` and `step_after` give a walk's order. The preference keys are `open-annihilation.first-run` and, for Kingdoms' welcome, `open-annihilation.kingdoms.first-run`; `done` means the player finished it or pressed Skip.

## State

A `Session` holds the `Model` (the step, the language cards, the online-features choice, the button rectangles and whether the game runs in a window), the carousel's place and the focus. The game step shows `Model::games`: each `GameOffer` is one game, with how it is set up (`How`) and the places it can be copied from. The host says which are offered and applies `Ask::choose_how`; `offer_ready` and `games_ready` say when Next can be pressed. The host fills the model. Nothing here reads a preference, a clock or the network.

## Invariants

- `--first-run` shows the setup even when the preference is `done` and even in an automated run. Every other automated run leaves it hidden.
- Next is disabled while a language pack is downloading or being checked.
- Escape does nothing on the language step or over a question. On the other steps it is Back.
- The coach marks never cover either OA button. A short side flips the card.
- The picture well draws the Library's Games page: `Model::sample_games`, the player's own, and `Model::sample_engine`, the version that is running. No picture file is shipped.
- Wherever Next takes no press, the line `missing_id` beside it says why, in two lines at the most. `next_missing` in `screen.cpp` has every case.
- The setup counts four steps, whether the game is copied or not: copying is part of the game step's count. `Walk::located` is its last two steps after a game that needed no copy, with no Back on the first.
- Every word the player reads is in `interface_words.hpp`.
- Only the chosen language card is marked: the focus follows it as the carousel turns, the carousel rings it, and it alone is drawn Active while the step speaks its language. The language in use is not marked while another card is chosen.
- In a window the header leaves out the mark and "Open Annihilation". Full screen keeps them.
- The setup's words, buttons and cards grow together with a window larger than 960 by 540 points; below that the room is the window's own points.
- Nothing a step draws reaches past the footer's top but that line. On a low window the language cards give up height for it, and at Compact the side cards show their names alone. The game step's places and the copying step's bundles scroll when they do not fit: clipped to the room above the button that asks for a place on the game step, and inside the panel above the two lines at the band's foot on the copying step, each with a scroll bar. Until the player scrolls a list (the wheel, Page Up, Page Down, Home and End, Up and Down on the copying step, or dragging the list or its bar), it follows its row: the place focused or chosen, the bundle being copied (then the first that differs, the first with a note, or the last done). Choosing a place follows again, and the copying list follows again each time its step opens (`reset_copy_continue`).
- The line that says where the copies go sits under the list on both steps and meets nothing else.
- The copying step has a place for every line it can say, and leaves it empty until there is something to say, so nothing on it moves from the first byte to the end of the check. The host counts bytes alone (`copy_progress.hpp`): the line, the bar and each part's bar are the same number. The step moves by itself while the place opens (`moves_by_itself`), and the host redraws it then.
- With two games the button that asks for a place lies on the game's card. The kit gives a press to the first control under it, so the card's own ends where the button begins.
- With one game offered the step is about that game, and offers no **Not now**. With two, each has a card with a square box that ticks it, and its ways show while it is ticked. A way is marked once the game has what it needs; copying is marked as soon as it is chosen. `Model::check` puts the check a demo waits for over the step, and its buttons answer as `Ask::answer_check`.
- `Walk::install` has the game and copying alone, and nothing before them, so Back is disabled and Escape on the game step leaves.
- The left footer button says **Quit**, **Skip** or **Cancel** for the whole walk, whichever the host set on the model. It does not change from step to step. Copying does not relabel it Cancel. Escape on that step still returns to the game step.
- While the copy names archives a changed install holds at other sizes, of the base game and of expansions in one list, the copying step draws `changed_question` over itself, under a dim: the kit's question, centred, naming each archive with what it is from and both sizes (past `changed_files_shown` it names one fewer and counts the rest), with **Choose another place** (back to the game step) and the walk's **Quit** or **Skip**. Only its buttons take the keys and the pointer, and the step's title stays under the dim. Both questions mark the first button. Tab and the arrows move the mark. Enter and Space answer.
- On the language step, a built-in or installed language in the middle shows that step's words in itself. A pack that is not installed yet leaves them in the language in use, and nothing is downloaded to preview it. The other steps stay in the language in use until the player chooses.

## Tests

`ui-first-run` checks the line beside Next at every step, the walk after a located game, the check a demo waits for, the language step on a phone, the gate and the coach marks at Compact, Regular and Large, the chosen card's mark as the carousel turns, the header in a window, the Locate step and the setup's scale. `ui-first-run-sizes` lays every step with a header out on 640x480, 1280x720, 1920x1080, 2560x1080 and 1920x1117 at 2x windows, and on the first, third and fourth at an Interface size of 100% and 200% too, and the language step on a phone, draws it in the bundled fonts, and checks the footer's buttons and the body text against their stated sizes, that nothing overlaps in English, German, French and Chinese, that the line beside Next takes two lines at the most, that nothing is drawn past the footer's top with five places on the game step and seven bundles on the copying step, that the line saying where the copies go meets nothing, that the buttons step's card and the two that name the buttons are clear of each other and of the buttons, the header's mark and name, that the button that asks for a place holds its words in every language, that both games fit the game step at once, each with its fullest place, and that the question a changed install asks, with archives of the base game and of expansions together and with more than it names, lies in the window with none of its text cut and nothing in it overlapping, in English, German, French, Spanish, Italian and Chinese. `ui-first-run` also checks that nothing on the copying step moves from its first byte to its end, how the two lists scroll and follow, and that the changed install's question names each archive with what it is from and both sizes, counts the archives past those it names, and takes the keys and the pointer alone. `zh-Hans-setup.tdf` is the Chinese pack's words for it. The native check `--check-first-run` walks the steps in the running game. `oa-ui-first-run-pictures DIRECTORY [INTERFACE_TDF LANGUAGE]` writes the manual's pictures, in one of the engine's languages when one is named; it is not a test.

## Limitations

The spotlight is drawn here, because the kit's spotlight has one cut-out and the main menu has two OA buttons. Show again lives on Settings › System, which this module does not draw.
