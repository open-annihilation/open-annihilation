# The game surface: what the OA layer needs from a game

The OA layer ([`src/ui/oa-layer`](../../src/ui/oa-layer/README.md)) reaches a
game only through two records, declared in
[`game_surface.hpp`](../../src/app/shell/include/oa/app/shell/game_surface.hpp) and
[`engine_services.hpp`](../../src/app/shell/include/oa/app/shell/engine_services.hpp).
[`runtime_game_surface.cpp`](../../src/totala/app/runtime_game_surface.cpp) fills them
for Total Annihilation, and
[`game_surface_test.cpp`](../../src/totala/app/game_surface_test.cpp) fills them for a
game that is nothing else.

The OA layer is Open Annihilation's own interface over a game: Settings, the
Library, notices, questions, the key editor, Arrange overlays, the UI kit
gallery, the OA buttons on the game's menus, the keyboard focus ring and the
badges. It holds its screens, routes input to them, lays them out at the
window's density and Interface size, and draws them over the game's picture.

## Two records

The layer reaches everything outside itself through two structs of function
pointers and a context, the pattern of
[`GameHooks`](../../src/app/shell/include/oa/app/shell/game_hooks.hpp) and of
every seam ([conventions](conventions.md#seams-between-modules)):

| Record | What it holds | Who writes it |
|---|---|---|
| `GameSurface` | facts only a game can know: where the player is, where its menus leave room for the OA buttons, how its match lies in the window, the rows of Settings that are its own, its sounds, its own screens | **each game** |
| `EngineServices` | what the engine owns whichever game runs: the window and renderer, gamma, touch, text input, key layouts, preferences, the shared settings, the downloads and updates, the Library | **the engine, once**; a game never writes it |

A game binds the shared parts of `EngineServices` with one call each:
`bind_window_services` for the window, `bind_settings_services` for Settings
and `bind_library_services` for the Library. Members that no shared function
serves yet are filled by Total Annihilation's runtime. When one is shared, the
record stays the same, and a game still does not write it.

The check and the copy of a game's files are the engine's for the same reason.
They take the bundles to look for and the folder that holds them, so a game
names its content and writes no check. The options of a mod come from its
profile, which the engine reads; only what an option changes in play is the
game's.

### What a game is started with

The records serve the layer. What the engine does for the game itself is
`GameServices`
([`game_switch.hpp`](../../src/ui/game-switch/include/oa/ui/game_switch/game_switch.hpp)):
the settings in effect, the folders of the games, a restart, what the Library
does to a package, the check and the copy of the game's files, and updates.
Every start is given one by reference (`GameStart::start`), and it lives until
the game has closed. Pass it on to the code that needs it; keep no global for
it. A new service is a pure function there, so the build fails until
`GameLibrary` answers it, and a game never asks whether it is there. The layer
reaches the rows of the games through `EngineServices::games`. An extension of
Kingdoms gets the services with `RunPaths`, and the War Room counts no battle
of a run that names none.

**Which record does a new member belong to?** If two games would answer it
with the same code, it is an engine service. If the answer names one game's
menu, files, rules or art, it is the game surface.

## Lifetime and calls

- The layer is made from one `GameSurface` and one `EngineServices` and keeps
  a copy of each; both contexts must outlive the layer.
- Every member is called on the thread that runs the game's frames, from the
  layer's overlay callbacks (input, tick, draw) and from the layer's members
  the game calls.
- A null member is handled as its comment in the header says. A game leaves
  null only what it does not have.

## The settings dialog is the layer's

The layer owns the open dialog, the fonts and icons it is drawn with, and OK,
Cancel and every choice. A game never
holds a dialog. It takes part at these points, in this order:

| When | What the layer asks the game | What the layer asks the engine |
|---|---|---|
| Settings opens in a match | `match_loaded`, `match_finished`, `game_menu_shown`, then `pause` when its menu does not show | |
| the dialog is made | `apply_game_rows` at `opened`, then `settings_facts` | `settings_taken_live` before `opened`, `settings_opening` between the two, then `fill_settings` and `finish_filling_settings` |
| each frame | | `refresh_settings` |
| a choice moves | | `take_renderer_retry`, `apply_changed_settings`, `apply_access_choices` |
| a button is pressed | `player_folder` for Your files | `open_folder` for that folder, `open_library`, and `take_settings_request` for every other |
| OK | `apply_game_rows` at `closing` | `end_settings_work` first, then `take_renderer_retry`, `keep_settings`, `note_settings_left`, and, once the dialog has gone, `apply_screen_size` and `report_failed_save` |
| Cancel | `apply_game_rows` at `closing`, and at `put_back` once the engine is done | `end_settings_work` first, then `put_back_settings`, and `note_settings_left` last |

The options of a mod are the same dialog with another list of sections. The
engine says whether the mod has any (`mod_options_offered`) and what they are
(`mod_options`); `apply_mod_options` is all a game writes for them.

## One step puts the settings in effect

A change of the settings, in the dialog or outside it, goes through one
function whichever game is running: `apply_settings`
([`settings_sink.hpp`](../../src/app/shell/include/oa/app/shell/settings_sink.hpp)).
It is given the settings that were in effect and the settings chosen.

1. It applies the rows every game shares through setters of `EngineServices`,
   in the order that record lists them: the battle camera, the live camera,
   sticky modifiers, the pointer keys, Hold to confirm, the order wheel, the
   graphics card, the maximum frame rate, enhanced anti-aliasing, the frame
   statistics and their graph, the renderer and hardware acceleration,
   vertical sync, menu and HUD scaling, the rules of Enhanced Mode and
   Developer Mode, the language, the device backups and the key timings. A
   row whose comment says "moved" is applied only when it differs between
   the two settings; the others are applied at every change.
2. It then tells the game once, `apply_game_rows` at `changed`, or at `kept`
   when OK stores the settings next, with the same two settings. The game
   compares them and applies the rows only it has.

The settings' servers call it (`SettingsServices::apply`): `changed` from
`apply_changed_settings`, from `put_back_settings` with the settings the dialog
opened with, and from every change made outside the dialog; `kept` from
`keep_settings`, before it saves. The screen size is not a row of this step:
`apply_screen_size` applies it once the dialog has gone.

## The settings' servers serve every game

The Settings members of `EngineServices` are served by one class whichever
game is running, `SettingsServices`
([`settings_services.hpp`](../../src/app/shell/include/oa/app/shell/settings_services.hpp)).
It holds no game. It keeps the open dialog's session, puts a change in effect
at once, stores what OK keeps and puts back what Cancel leaves, and owns six
shared rows of the apply step: the maximum frame rate, the renderer and
hardware acceleration, menu and HUD scaling, the frame statistics, the
graphics card and the device backups.

A game binds it with one call, `bind_settings_services`, which fills those
members of its `EngineServices` the same way for every game. What the servers
need of the program is one record, `SettingsHost`:

- the run's facts: where the settings in effect and the preferences are kept,
  what the defaults depend on, what the command line holds, the renderer's
  status, the screen sizes the display offers;
- the rows whose work lies outside the shell: the program's own rows of the
  dialog (the game files, the downloads, the updates, the key layout), its
  window's size, the line it tells the player, and what draws or stores each
  of the six rows.

A null member of the host is a row the game does not have, and the header
says what the servers then do. Total Annihilation fills the host in
`Runtime::settings_host`
([`runtime_engine_settings.cpp`](../../src/totala/app/runtime_engine_settings.cpp)).

## The window's members serve every game

`bind_window_services`
([`window_services.hpp`](../../src/app/shell/include/oa/app/shell/window_services.hpp))
fills the members for the window, its renderer, the gamma, the pointer, touch
and text input. The game gives it one function, which returns a `LayerWindow`:
how the window stands now. `layer_window` fills the window, the renderer and
the texture limit from a `GameWindow`. A field of the layer starts the system's
text input, and the system is told the field's place first.

Three members stay the game's, which measures its own drawing for them:
`one_to_one_scale_mode`, `touch_phone_class` and `finger_reach`.

## What a game writes: `GameSurface`

Each row names the member, what it answers, and the `Runtime` code that serves
it for Total Annihilation.

### Where the player is

| Member | What it answers | Total Annihilation |
|---|---|---|
| `place` | front end, main menu or match | `screen_` |
| `screen` | the game's own screen id, which a notice or question keeps | `screen_id(screen_)` |
| `screen_name` | the automation tree's name of that screen | `automation::screen_name` |
| `match_panel_page` | the page of the in-match panel that shows | `match_hud_panel_` while `match_hud_` holds art |
| `match_loaded`, `match_finished` | a match is loaded; it has ended | `match_`, `match_finished_` |
| `match_running`, `clock_held` | the automation badge's state | `match_running()`, `stepped_clock_holds()` |
| `game_menu_shown` | the game's own in-match menu shows with room for Settings beside it | `ingame_menu_column_shown()` |
| `game_modal_shown` | a message box of the game shows | `frontend_dialogs::dialog_count() != 0` |
| `pause` | pauses and shows that menu, unless a panel or box is in the way | `pause_menu_shown()`, `dialog_count()`, `show_match_pause_menu()`, `ingame_menu_column_shown()` |

### The front end

| Member | What it answers | Total Annihilation |
|---|---|---|
| `front_picture_size` | the front end's picture size | `surface_.width`, `surface_.height` |
| `front_buttons_shown` | the OA buttons show on the main menu | `EngineSettingsMenuHost::button_shown` |
| `front_button_places` | where the main menu leaves room for them | `EngineSettingsMenuHost::button_rect`, `settings_button_rect` |
| `presence_badges` | the OA badges of the players the screen shows, each with its dot | the battle room's, from `multiplayer_presence_badges` |

The layer holds the main menu's buttons (`OaLayer::front_buttons`), but the
game decides when they take input and draw, so that its own overlays stay over
them: from an overlay on its main menu it hands them the input (`take_input`)
and the picture (`draw`), and opens the Library or Settings when they ask.

### The setup shown: mutators and brains

| Member | What it answers | Total Annihilation |
|---|---|---|
| `setup_shown` | whether a setup shows and, in a `SetupShown`, which: skirmish, multiplayer or campaign, whether this machine hosts it, its computer seats, its difficulty, and where the layer's buttons stand | the skirmish setup, NEWGAME, Any Mission and the battle room, every place empty |
| `chosen_mutators` | the set the setup will start with, which the mutator picker opens on | the room's list in the host's battle room, otherwise the campaign's or the skirmish's set |
| `set_mutators` | takes the set USE THESE handed | `apply_room_mutators` in the battle room, otherwise `replace_setup_mutators` |
| `set_brain` | takes the choice USE THIS handed for one seat, or for every computer seat | `apply_room_brain_choice` in the battle room, otherwise the skirmish seat or the campaign's computer player |

The mutator picker and the brain picker are the layer's screens
(`oa/ui/oa_layer/setup_pickers.hpp`), the same for every game. Each tick the
layer asks `setup_shown`. For `mutators_button`, and for each seat's `button`,
with a positive width and height it draws a kit button at that place of the
front end's picture, lists it for automation (`oa.mutators`, `oa.brain.<slot>`)
and opens the picker from it: the mutator picker on `chosen_mutators`, read
only when `host` is false or the game has no `set_mutators`; the brain picker
on the seat's `choice`, with the setup's `difficulty`, `level_fixed` and
`level_names`, which a game whose built-in player has no levels leaves empty. USE THESE calls `set_mutators` and USE THIS calls `set_brain`
with the seat's `slot`; CANCEL calls neither. A seat's `slot` is the game's
own number and comes back unchanged, so a game may number a seat by whatever
stays the seat's while the picker is open.

A place without a positive width and height draws no button. A game that
draws its own buttons in its own art, as Total Annihilation does, leaves every
place empty and opens the pickers itself with
`oa::ui::oa_layer::open_mutator_picker` and `open_brain_picker`, handing each
a request whose `used` calls its own setter. Without `setup_shown` the layer
draws no button and opens no picker.

What the pickers list comes from the engine, not from the game: the feeds in
`EngineServices` (`mutator_picker_feed`, `brain_picker_feed`,
`oa/app/shell/picker_feeds.hpp`). A feed builds its list with the layer's one
list builder for each picker, `build_mutator_inputs` and `list_picker_brains`
(`oa/ui/oa_layer/picker_lists.hpp`), from a sources record: the player's
Mutators folder, the mod being played and the base game's id, the catalogue
snapshot and the download queue for mutators; the installed brains, the income
each level difficulty plays at in the game, the mods it lists and the
expansions that are on for brains. A game whose rooms keep resolved mutators
answers `chosen_mutators` with `chosen_from_resolved` and takes a set in
`set_mutators` with `resolve_chosen`, both beside the builders.

### The match

| Member | What it answers | Total Annihilation |
|---|---|---|
| `match_layout` | the match's layout on the window's canvas | `match_layout_` |
| `next_match_layout` | the layout a match would have in the window now | `make_match_layout` over `match_canvas_point()` and `match_chrome_most_scale()` |
| `overlay_area` | where the keys overlay, chat line and latch chips lie | `overlay_area()` |
| `battlefield_text` | the scale and line height of words on the battlefield | `hud_text_scale()`, `match_label_font()`'s line height |
| `match_button_place` | where the OA Settings button stands in the in-match menu | under Resume in the in-game menu's column |
| `match_button_face` | that button drawn in the menu's own look | the menu's button plate, stamp and caption font |

### Settings

| Member | What it answers | Total Annihilation |
|---|---|---|
| `settings_facts` | the skirmish setup's players, the unit limit's end, the mod's hacks and limits, whether the match is shared or replayed, whether the game keeps its own sound rows, whether a match has the keys overlay, the renderers it draws with | `skirmish_settings_`, the mod's profile, `current_extension_state()`, `enhanced_mode_lock()`, `limits_` |
| `player_folder` | the folders Your files opens | the saves, the screenshots and the mods folders |
| `apply_game_rows` | the rows only this game has | the battlefield's zoom and the next game's unit limit, which Cancel puts back; at a change the megamap's minimap picture, SwitchAlt and the next game's unit limit; at OK the skirmish setup's count of players |
| `apply_mod_options` | what an option of the mod being played changes | the view settings and their keys |
| `registered_pages` | the game's own pages, after those the screens registered | none |

### The game's keys

| Member | What it answers | Total Annihilation |
|---|---|---|
| `own_keys` | a `GameKeys`: the game's own key table, and the quick keys and unit categories its menus and panels show | an empty table, and the quick keys of its GUI files |
| `own_keys_generation` | a count that moves when `own_keys` would fill something else | another side's order file, other category letters, the GUI keys gathered again |
| `action_use` | what the game does with an action of the registry under the pointer scheme in use: nothing, reads its default keys itself, or answers the keys a layout gives it | every action answers its bindings, except `ui.quit`, `camera.edge-scroll` and `ui.screen-no`, which no key works, and `pointer.mouse-look` in the right-click interface (`src/totala/app/action_use.hpp`) |
| `key_contexts` | what is open in the game now, which a binding's contexts are tested by | `input_contexts()` |

The table is a layout under the player's
([src/ui/key-bindings](../../src/ui/key-bindings/README.md#the-games-own-table)).
Key resolution applies it after the engine's defaults and before the layout
the player chose. A row that names an action of the engine gives that action
the row's keys. Any other row keeps its keys for the game: no default answers
on them. A key of the table is matched as that key alone, so Shift and the key
is another key. A chosen layout that starts from no base drops the table with
the defaults. A game whose keys are the engine's defaults serves an empty
table, and its keys are then what they are with no table at all.

The registry names every action of either game, and `action_use` says which of
them this one has. The bindings the game plays by, the key editor's draft and
the keys overlay are all resolved with it, so they name the same actions. An
action the game does not have (`ActionUse::none`) is in none of them, and a
layout that names it takes no key. One whose keys the game reads itself
(`ActionUse::fixed`) keeps its default keys under every layout: the editor shows
it locked and does not give its key to another action. Kingdoms answers in
`src/kingdoms/app/src/match_keys.cpp`, and its test presses a key for every
action it says a layout can move.

The game keeps one `KeyResolver` (`oa/ui/key_bindings/resolver.hpp`), which
holds the layouts in use, the kept resolution and the dispatcher. It hands the
resolver `own_keys_generation` with each update, and the resolver asks for
`own_keys` only when it resolves anew. It hands `key_contexts` with each event
it feeds. The layouts come from `load_key_bindings`
(`oa/ui/key_bindings/loader.hpp`), which the game gives the command line's
choice, the stored ids and the listing of the player's Keys folder.

### The key editor

The key editor is a screen of the layer
(`oa/ui/oa_layer/key_editor_screen.hpp`). A game opens it with
`open_key_editor` and a `KeyEditorHost` it fills: its two records, its
`KeyResolver`, its Keys folder, and what only it stores (the pointer scheme,
whether the number keys select groups, the keys a mod keeps outside the
layouts). The editor's draft is resolved over `own_keys`' table, and a save
writes the player's own changes into the Keys folder and has the game load
its layouts again. Total Annihilation fills the host in
`src/totala/app/runtime_key_editor.cpp`, and Kingdoms in
`src/kingdoms/app/src/runtime_game_surface.cpp`.

The system's file dialog for Share and Import, and the keyboard's shape, are
one implementation both games hand to the host
(`oa/ui/oa_layer/key_file_dialog.hpp`). Its `pick_file` takes a title and
filters, and the Library asks for the demo's installer with it.

### The keys panel

The panel that lists the keys of a match is a screen of the layer too
(`oa/ui/oa_layer/keys_overlay_screen.hpp`). A game calls
`toggle_keys_overlay` where `ui.keys-overlay` fires, with a
`KeysOverlayHost`: whether its match is played, a text that changes with what
the panel lists, and its way to the key editor. The panel lists what
`fill_keys_overlay` gives, in `overlay_area`. Kingdoms leaves out the
commands its battles do not have.

A game also calls it for the gamepad action `keys_overlay`, and gives the layer
every other action first (`OaLayer::take_pad_action`), so the open panel pages
by L1 and R1, closes by View and leads to the editor by Y.

### The game's look, sound and screens

| Member | What it answers | Total Annihilation |
|---|---|---|
| `classic_fonts` | the game's own fonts for the Classic look. With `classic_fonts_optional`, as in Kingdoms, a game that lacks them shows its screens in the interface's own | its two dialog fonts |
| `play_sound` | the game's sound when a screen opens, when OK closes it, when it is cancelled or closed, and for a press on a page, a tab, a switch, a drop-down or a button inside Settings and the Library. One press makes one sound: a press that opens another screen has that screen's | `play_ui_sound` with "Options" for the first two, "Previous" and "smlbutton". Kingdoms plays the waves of its own Options screen: `menubutton.wav`, `ok.wav`, `cancel.wav` and `menubutton.wav` |
| `library_facts` | the base the packages name, the mod being played, the stored content choice, the recordings folder and the reader for the game's own recordings | `fill_library_facts`, with no reader |
| `library_facts_generation` | a count that moves when those facts would; the OA button's mark builds the Library again when it moved. Null for facts that hold for the whole run, as Kingdoms' do | the offered-mod generation plus the content service's |
| `library_allowed_here` | whether the Library may open where it otherwise may not, such as a game's own connection screen; null adds no place | null |
| `screen_registry` | the kit screens the layer opens by name | `screens_` |
| `keep_own_screens` | the screens on the layer only this game has | Enhanced Skirmish |
| `automation_controls` | the controls the focus ring is drawn on | `automation::collect_controls` |

## What the engine fills: `EngineServices`

A new game skips this section. Each row says what the engine answers from; the
header says the rest.

| Members | From |
|---|---|
| `window`, `renderer`, `texture_limit`, `one_to_one_scale_mode`, `gamma`, `apply_gamma`, `frame_without_cursor`, `pointer`, `start_text_input`, `stop_text_input` | the window and its renderer, through `bind_window_services` but for `one_to_one_scale_mode` |
| `menu_scaling`, `window_placement` | how a frame is fitted to the window |
| `touch_controls_active`, `touch_phone_class`, `finger_pointer`, `finger_reach` | the touch controls |
| `screen_action_for_key`, `action_events`, `latch_chips`, `fill_keys_overlay`, `keys_overlay_place` | the player's key layout |
| `preferences`, `write_preferences` | the one preferences file |
| `settings_in_effect`, `settings_taken_live`, and the dialog's services above | the settings' servers; `left_click_orders` in them is the orders scheme in use |
| `fill_settings`, `refresh_settings`, `take_settings_request`, `end_settings_work` | the settings' servers and, through their host, the program's own rows: among them the check and the copy of the game's files, over the bundles and the folder the running game names |
| `open_folder` | the settings' servers, through their host: the system's file manager |
| `note_graphics_card_change`, `max_frame_rate_given`, `set_max_frame_rate`, `show_frame_stats`, `apply_render_tier`, `apply_output_mode`, `apply_game_files_backups` | the settings' servers: the six shared rows they own, each drawn or stored by a row of their host |
| `apply_battle_camera`, `apply_live_camera`, `apply_sticky_modifiers`, `apply_pointer_keys`, `cancel_hold_confirm`, `cancel_order_wheel`, `set_unit_supersampling`, `set_frame_graph_seconds`, `apply_vertical_sync`, `apply_hack_overrides`, `set_language_choice`, `apply_graphics_packs`, `apply_key_timings` | what puts each other shared row of Settings in effect, as `apply_settings` asks: the camera, the keys, the frame's graph, the rules played, the language and the graphics packs that are off |
| `mod_options_offered`, `mod_options` | the profile of the mod being played |
| `follow_language_fonts` | the language packs |
| `games` | the rows of the games, from the `GameServices` the game was started with |
| `open_library`, `library_mark`, `library_update_count` | the shared Library host, for every game |
| `connection_badge` | the automation endpoint's connection |
| `note_timing` | the log's timing spans |
| `forget_room_reads`, `keep_setup_screens`, `keep_room_screens` | the interface's own screens over a setup or a network room |
| `mutator_picker_feed`, `brain_picker_feed` | the lists the two pickers show, with the mutator picker's downloads and checks; the engine's own feeds, which a check may replace |
| `downloads` | the download queue, which the mutator picker follows the downloads it queued by |
| `mutator_list_hold`, `brain_list_hold` | what a picker and the engine's list builder share while the picker is open: the catalogue, the rows' pictures and the queued downloads |

## Input, and where notices stand

The layer takes input first, through one overlay over every screen: a latched
key, then the top modal screen, then each screen from the top; in a match also
the OA Settings button, the Settings key and the options key. What it does not
take goes on to the game, and the release of a key that closed a screen does
not. A game needs no member for this: it hands the overlay its events and runs
those that come back.

A notice or a question needs none either. It stands in the middle of what the
layer shows over, the front end's picture or the match, at the size its words
need. One opened over a screen of the front end keeps that `screen` and shows
only there, and the next one waits while `game_modal_shown` is true.

## What a new game writes

One function that fills a `GameSurface` from the game's own state. At the
least:

1. `place`, `screen` and `front_picture_size`, so that Settings, the Library
   and the notices open over its front end;
2. `front_buttons_shown` and `front_button_places`, so that the player can
   reach them. The layer draws the buttons, lists them for automation and
   takes their presses; the game does not draw its own;
3. for a match: `match_loaded`, `match_layout`, `game_menu_shown` and `pause`;
   with `match_button_place` the OA Settings button stands in its in-match
   menu;
4. `settings_facts` and `apply_game_rows` when it has rows of its own;
5. for mutators and brains on its setups: `setup_shown` with the place of
   each button, `chosen_mutators`, `set_mutators` and `set_brain`. The layer
   draws the buttons and runs the pickers; the game keeps the set and the
   seats' choices;
6. `own_keys`, `own_keys_generation` and `key_contexts` when it has keys of
   its own, and `action_use` when it does not have every action of the registry.

Everything else has a default that suits a game without the feature: no rows of
its own, no fonts of its own, no sounds, no screens of its own, no mutator or
brain button.
It writes nothing for the window, gamma, touch, text input, fonts, icons, key
layouts or preferences.
