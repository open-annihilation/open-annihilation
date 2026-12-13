# Kingdoms menus outside a battle

Target `oa-kingdoms-ui-frontend`, header `oa/kingdoms/ui/frontend.hpp`, namespace `oa::kingdoms::ui::frontend`.

Six groups, each with a header, a source, and a test:

- `frontend/messages.hpp` and `src/ui-frontend-01.cpp` handle messages, matchmaking, the main menu and saved options. `ui_fill_game_summary` lists matching sessions in discovery order. `ui_describe_game_rules` shows the selected game. `ui_handle_game_list_clicks` routes controls and `ui_show_join_error` attempts to join. The game list screen (`GameListScreen`) and the saved settings (`SavedOptionBlocks`) are the game's own records, whose references the screen owner resolves; the description block holds up to 256 sessions. A listed game's published words are the last sixteen bytes of `KingdomsPlayerInfo`. Line breaks in a message use the shared `convert_escaped_newlines`. The name field saves 15 characters and joining keeps 16. The screen owner must supply the GUI, lobby and menu callbacks.
- `frontend/profiles.hpp` and `src/ui-frontend-02.cpp` open the map chooser and handle player selection and the campaign book. The chooser keeps separate selected and original names. Page turns refresh the book even at either end. The group also centres windows and shows a waiting cursor. The host supplies the view size, mission map name, cursors, book and mission nodes and screen services. Missing calls end the program.
- `frontend/screens.hpp` and `src/ui-frontend-03.cpp` name `ui_submit_help_line`, `ui_commit_help_text`, `ui_open_confirm_box`, `ui_fill_key_binding_row`, `ui_handle_leave_match_clicks`, `ui_confirm_surrender`, `ui_return_to_main_menu`, `ui_bind_interface_options`, `ui_set_ingame_chat_off`, and `ui_open_sound_options`.
- `frontend/options.hpp` and `src/ui-frontend-04.cpp` name `ui_bind_visual_options`, `ui_format_screen_size`, `ui_apply_visual_defaults`, `ui_select_visual_page`, `ui_open_options`, and `ui_open_options_section`.
- `frontend/startup.hpp` and `src/ui-frontend-08.cpp` handle startup. `ui_accept_path_character` checks the whole drive path. `ui_boot_frontend` loads saved options, creates the interface and opens the main menu with an optional logo, the console or a joined game. The scheduled callback is not implemented.
- `frontend/reject.hpp` and `src/ui-frontend-09.cpp` keep the interface scroll speed from 1 to 64, press a named child on Enter or Escape, and open the reject dialogue when a seated player runs past the multiplayer timeout. `ui_set_scroll_speed` stores the speed. `ui_activate_named_child_on_enter` presses the child. `ui_open_reject_player` opens the dialogue, and closes it when no seat is late any more. `ui_open_reject_on_timeout` watches the ten seats.

The screen and options groups still list routines without bodies. Routines that are not named yet are not declared. Counting start positions already exists outside this library. Kingdoms cannot call it yet, and this library does not repeat it.

`not_implemented` prints `not implemented:` and the name, then ends the program. `not_implemented_routines` on each group returns that group's names.

`kingdoms-ui-frontend` checks dialog answers, line breaks, search timing, option copies, the session list and join errors, and the version notice with the game's own text when `OA_KINGDOMS_GAME_DIR` names the installed game. It also checks the chooser, player dialogs, campaign book, window placement and sound calls. Missing routines end the program with their names. `kingdoms-ui-frontend-09` checks the scroll speed, Enter and Escape, and the reject dialogue.

- `frontend/objects.hpp` and `src/ui-frontend-05.cpp` open the movie player, clear a blank screen object and the list it carries, arm one button line, and open the menu for one gathering-list row. `ui_init_movie_player`, `ui_alloc_child_once`, `ui_init_blank_object`, `ui_push_button_child`, and `ui_fill_boneyards_lists` have their bodies. This group's list of routines with no body is empty.

`kingdoms-ui-frontend-05` checks those routines.
