# Kingdoms menus outside a battle

Target `oa-kingdoms-ui-frontend`, header `oa/kingdoms/ui/frontend.hpp`, namespace `oa::kingdoms::ui::frontend`.

Five groups, each with a header, a source, and a test:

- `frontend/messages.hpp` and `src/ui-frontend-01.cpp` name `ui_open_message_box`, `ui_open_ok_cancel`, `ui_show_matchmaking_wait`, `ui_show_main_menu`, `ui_read_player_options`, `ui_fill_game_summary`, `ui_describe_game_rules`, `ui_show_join_error`, and `ui_handle_game_list_clicks`.
- `frontend/profiles.hpp` and `src/ui-frontend-02.cpp` name `ui_open_map_chooser`, `ui_confirm_delete_profile`, `ui_rename_player`, `ui_handle_player_profile_clicks`, and `ui_handle_campaign_book_clicks`.
- `frontend/screens.hpp` and `src/ui-frontend-03.cpp` name `ui_submit_help_line`, `ui_commit_help_text`, `ui_open_confirm_box`, `ui_fill_key_binding_row`, `ui_handle_leave_match_clicks`, `ui_confirm_surrender`, `ui_return_to_main_menu`, `ui_bind_interface_options`, `ui_set_ingame_chat_off`, and `ui_open_sound_options`.
- `frontend/options.hpp` and `src/ui-frontend-04.cpp` name `ui_bind_visual_options`, `ui_format_screen_size`, `ui_apply_visual_defaults`, `ui_select_visual_page`, `ui_open_options`, and `ui_open_options_section`.
- `frontend/startup.hpp` and `src/ui-frontend-08.cpp` open the menus. `ui_accept_path_character` keeps a drive path. `ui_copy_widget_string` and `ui_replace_widget_text` change a widget line. `ui_set_sound_loader` stores the loader. `ui_boot_frontend` opens the main menu, the logo, the console, or a joined game. `ui_choose_render_device` fills the device list and answers confirm or cancel.

The first four groups name 30 routines, and none of those 30 has a signature yet. The opening group has its bodies, and its list of routines with no body is empty. Routines that are not named yet are not declared. Counting start positions already exists outside this library. Kingdoms cannot call it yet, and this library does not repeat it.

`not_implemented` prints `not implemented:` and the name, then ends the program. `not_implemented_routines` on each group returns that group's names.

`kingdoms-ui-frontend` prints the 30 names and checks that a call ends the program and names what it was given.
