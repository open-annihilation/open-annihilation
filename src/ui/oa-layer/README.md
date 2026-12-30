# The OA layer

The OA layer (`oa/ui/oa_layer`, `oa::ui::oa_layer`, the library
`oa-ui-oa-layer`) is Open Annihilation's own interface over a game: it holds
a stack of screens above the game's picture, hands them the input, lays them
out at the window's density and Interface size, and draws them. It brings
Settings, notices, questions, the UI kit gallery, Arrange overlays, the OA
buttons of the main menu and of the in-match menu, the presence badges, the
badge of an automation client and the keyboard's focus ring. The Library,
the key editor, the mutator picker and the brain picker are screens of the
layer, and over a setup the game reports it draws the buttons that open the
two pickers. The other screens the engine's runtime keeps are pushed onto it
from outside.

It knows no game. It reaches the game through a `GameSurface` and the engine
through an `EngineServices`, the two records of
[The game surface](../../../docs/development/game-surface.md), and nothing
else of the program: its one library of the application layer is
`oa-app-shell-game-surface`, which holds those records and the window helpers
they are used with, and brings the content service's catalogue snapshot and
download queue (`oa-app-content`) the pickers' lists are built from. What the screens do, and how they look in Total
Annihilation, is in [src/totala/app](../../totala/app/README.md#the-oa-layer).

## Entry points

- `oa/ui/oa_layer.hpp`: `OaLayer`, made from the two records; `LayerScreen`,
  what a screen of it is; and the screens it brings, `NoticeScreen`,
  `WorkScreen`, `QuestionScreen` and `GalleryScreen`. On opening or replacing a question,
  the first button has the ring. Tab and the arrows walk the buttons. Enter
  and Space press the marked button. All other keys leave the question open.
  Refreshing progress keeps the chosen button. A game registers
  `overlay_event`, `overlay_tick` and `overlay_draw` as an overlay over its
  screens, calls `present` after it has presented its picture, and
  `destroy_textures` before its renderer goes.
- `oa/ui/oa_layer/front_buttons.hpp`: the main menu's OA buttons
  (`OaLayer::front_buttons`). The game gives their places
  (`GameSurface::front_button_places`), hands them its main menu's input
  (`take_input`, which answers with the screen they ask for) and picture
  (`draw`), which leaves them out while the Library or Settings is open over
  it. In a window larger than the picture `replace_scaled` and
  `draw_sharp` draw them in the window's own pixels.
- `oa/ui/oa_layer/key_editor_screen.hpp`: the key editor (`open_key_editor`)
  and the `KeyEditorHost` a game fills for it: its two records, its
  `KeyResolver`, its Keys folder, and what only it stores. The editor reads
  the installed layouts, resolves its draft over the game's own key table
  (`GameSurface::own_keys`) with the actions the game has
  (`GameSurface::action_use`), writes a save into the Keys folder and has the
  game load its layouts again. A game whose own key table the editor
  changes gives it in `own_table`, writes the changed keys in
  `write_table` and names the file in `table_file`, whose bytes the editor
  puts back when the rest of the save fails.
- `oa/ui/oa_layer/key_use.hpp`: USE on a key layout in the Library, for every
  game. `apply_key_use` does what the question's answer says and returns what
  it changed, `key_use_notice` says where the layout is now used, and
  `undo_key_use` is the notice's Undo. The game is reached through its
  `KeyEditorHost`.
- `oa/ui/oa_layer/key_services.hpp`: what a game answers the layer from its
  `KeyResolver`: the action a key fires on a screen, the latch chips, the
  layout's name and its count of changes, and the keys overlay's bindings and
  place. Both games bind these to the key members of `EngineServices`.
- `oa/ui/oa_layer/keys_overlay_screen.hpp`: the keys overlay over a match
  (`toggle_keys_overlay`) and the `KeysOverlayHost` a game fills for it:
  whether its match is played, a stamp of what the overlay lists, and the way
  to the key editor. Both games open it on `ui.keys-overlay`.
- `oa/ui/oa_layer/key_file_dialog.hpp`: the system's file dialog for the key
  editor's Share and Import, whether anybody would answer it, and the
  keyboard's shape. Both games hand these to the editor's `KeyEditorHost`.
  `pick_file` asks for any other file, by its own title and filters, or for a folder.
  SDL's `SDL_FILE_DIALOG_DRIVER` (`zenity` or `portal`, on Linux) names the
  program that asks, also for a run without a window.
- `oa/ui/oa_layer/window_placement.hpp`: where the windows that move are kept,
  and the class and scale of the in-match Settings. `phone_room` tells a
  phone's room from its size, and `phone_window` is the place Settings and the
  Library take in a match there: the whole safe area (`LayerView::phone`).
- `oa/ui/oa_layer/overlays.hpp`: the places Arrange overlays gives the
  overlays of a match.
- `oa/ui/oa_layer/family_ring.hpp`: the pixels of the kit's focus ring round a
  control that is not the kit's.
- `oa/ui/oa_layer/first_run_screen.hpp`: `FirstRunScreen`, the first-run
  setup and the welcome tour over either game's main menu. The game makes it
  with the walk it opens on and a `Host` that stores the player's choices and
  does the work of the steps only that game has.
- `oa/ui/oa_layer/library_actions.hpp`: what a press in the Library does in
  every game. `act_on_library` carries out Get, Get with, Update, Update all
  and Use on a key layout with their questions, and `ask_first` asks any
  other question before its action. A game queues the downloads, shows the
  questions and says what stops an update through its `LibraryHooks`.
- `oa/ui/oa_layer/library_screen.hpp`: the Library's screen and its one
  host, `LibraryHost`, which serves whichever game is running. Its `replays`
  is that game's replay shelf. The layer only holds the pointer:
  [`oa::ui::replay_shelf`](../replay-shelf/README.md) makes the shelf, fills
  it and frees it. With `match_tabs` set, as Kingdoms sets it, the Library
  opened over a match keeps every tab, at Settings' place and size.
- `oa/ui/oa_layer/registry_screen.hpp` opens the Add registry and Add
  mirror window for either game. The game's `RegistryHost` supplies its
  content service and refreshes the Library after the player confirms.
- `oa/ui/oa_layer/challenge_screen.hpp`: `ChallengeWatch`, the check that the
  player is a person, for either game. A game hands it once a frame its
  download queue (`ChallengeQueue`) and the Library's games, whose demos
  download on their own. It opens one question
  (`engine_settings::challenge_question`) over whichever menu is open,
  refreshes it, and closes it once the registry has the answer. It opens over
  a question that only shows a download's progress, since that download may be
  the one that waits, and behind a notice or a question that asks something.
- `oa/ui/oa_layer/setup_pickers.hpp`: `open_mutator_picker` and
  `open_brain_picker`, which push the two pickers over the game's screen, and
  `keep_setup_pickers`, which `OaLayer::tick` calls to keep a kit button at
  each place `GameSurface::setup_shown` gives. `setup_button_pointed` tells a game that
  draws the buttons itself which one the pointer is on, so that it can light it.
- `oa/ui/oa_layer/picker_lists.hpp`: the one list builder for each picker,
  `build_mutator_inputs` and `list_picker_brains`, which a game's feed calls
  with a sources record; and the two steps between a picker's set and the
  packages a match plays, `resolve_chosen` and `chosen_from_resolved`.

## Sources

| File | What it holds |
|---|---|
| `src/oa_layer.cpp` | the stack, input, drawing, Settings, the notice, work, question and gallery screens, automation |
| `src/arrange.cpp` | Arrange overlays and the overlays' places in effect |
| `src/front_buttons.cpp` | the main menu's OA buttons |
| `src/check_notes.cpp` | the notes of open dialogs a check reads (`OA_NOTE_LIBRARY`) |
| `src/first_run_screen.cpp` | the first-run setup's screen, over the steps of `oa/ui/first_run` |
| `src/key_editor_screen.cpp` | the key editor's screen, its questions and notices over a match, its fill from the game's resolver and its save |
| `src/key_use.cpp` | USE on a key layout, and its Undo |
| `src/library_actions.cpp` | the Library's actions every game shares |
| `src/keys_overlay_screen.cpp` | the keys overlay's screen |
| `src/key_file_dialog.cpp` | the file dialog, and the key editor's Share and Import through it |
| `src/keyboard_shape.cpp`, `src/keyboard_shape_mac.mm` | the keyboard's shape: a guess from the keys that print, and Carbon's on macOS |
| `src/setup_pickers.cpp` | the mutator picker, the brain picker and the setup's buttons |
| `src/picker_lists.cpp` | the lists the two pickers show, and a chosen set as installed packages |
| `src/overlays.cpp`, `src/window_placement.cpp`, `src/family_ring.cpp` | the rules behind the headers of those names, which read no window and no game |

With `OA_NOTE_LIBRARY` set to 1 the layer prints each dialog it places: its
controls, their values, the parts of a strip and the lines of text. It also prints the
sounds handed to the game and the top screen at the time. For an
open Library it prints the installed mods and map packs, the count the tab
shows and the installed keys of the brains, key layouts and mutators, the mods
they are made for, and the rows marked not compatible.

## Invariants

- The layer keeps a copy of each record; their contexts outlive it.
- A null member of a record is handled as its comment says.
- Every call comes on the thread that runs the game's frames.
- Its textures belong to the renderer that made them.

## Tests

- `app-window-placement` and `app-overlay-placement`
  ([testing](../../../docs/development/testing.md)) hold the places of windows
  and overlays, and the focus ring's pixels.
- `app-game-surface` (`src/totala/app/game_surface_test.cpp`) runs the layer over a
  game that is only the two records.
- `app-library-actions` (`tests/library_actions_test.cpp`) presses GET, GET
  WITH, UPDATE, UPDATE ALL and USE on a key layout, with its Undo, over a
  made-up game's queue, preferences and questions.
- `app-key-use` (`tests/key_use_test.cpp`) uses key layouts over a made-up
  game and undoes it: the shared choice, a mod's own, the player's changes and
  the helpers.
- `app-setup-pickers` (`tests/setup_pickers_test.cpp`) runs the setup's
  buttons and the two pickers over a made-up game and its feeds.
- The checks over Total Annihilation are the runtime's:
  `src/totala/app/oa_layer_check.cpp`, `--check-engine-settings` and the checks of
  each screen.
