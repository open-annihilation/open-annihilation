# Screen widget test index

Run the group and its shared record checks with
`oa-ctest -R '^(kingdoms-ui-gui($|-)|boneyards-kingdoms-(records|routing)$)'`.
Each heading gives a CTest name and the file that uses the cases.
The exact input and expected values are in `cases/<test>.txt` beside that
file: `dialog_test.cpp` reads `cases/dialog_test.txt`. The set column gives
the name of the section there. Search the test for that name to find its
checks: the set `close_window` is `close_window_cases` in the C++ file. For a
shared test driver, follow that use to the checks.

The observations column describes the recorded data available to the check.
**Result** is the return value, **writes** are changes to the supplied records
and **calls** are ordered interactions with other objects. A named field in
that column has its own write flag and final value. Some tests also check that
other fields stay unchanged. A set can cover several paths through one
routine. A passing set says nothing about screen reachability or final pixels.

The access tests cover shared operations and selected screen bindings.
The final tables distinguish those paths. The combined
`kingdoms-ui-gui` program also checks in `gui_test.cpp` that a call the owner
did not supply ends the program. Those checks do not exercise widget behaviour.

## `kingdoms-ui-gui` in `anim_controls_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations |
| --- | --- | ---: | --- | --- |
| `AnimButton::draw` | `button_draw` | 9 | self, widget_state, widget_count, widget_frame, widget_last, widget_start, widget_end, widget_delays, widget_texts, widget_focus, widget_x, widget_y, widget_w, widget_h, widget_brush, widget_font, rows_first, rows_limit, rows_next, rows_stop, rows_cap, rows_second_cap | result, writes, calls |
| `gui_init_control_slots` | `captions` | 1 | self, text, style | calls |
| `gui_bind_user_chat` | `chat` | 6 | self, author, content, span, widget_table, widget_status, widget_stream, stream_table, player_table, player_width, message_table, message_x, message_width, listbox_count | writes, calls |
| `AnimStatic::class_name_is` | `class_name` | 4 | self, label_ptr | result |
| `AnimButton::construct` | `copy_button` | 1 | self, original, widget_period, widget_elapsed, widget_index, widget_last, widget_pressed, source_x, source_y, source_w, source_h, source_accept, source_active, source_label, source_parent, source_count, source_frames, source_texts, source_sounds | result, writes, calls |
| `gui_load_progress_widget` | `copy_static` | 2 | self, original, widget_period, widget_elapsed, widget_index, widget_last, source_x, source_y, source_w, source_h, source_accept, source_active, source_label, source_parent, source_count, source_frames, source_texts, source_sounds | result, writes, calls |
| `AnimStatic::destroy` | `destroy` | 2 | self, widget_state, widget_count, widget_frame, widget_last, widget_start, widget_end, widget_delays, widget_texts, widget_focus, widget_x, widget_y, widget_w, widget_h, widget_brush, widget_font, rows_first, rows_limit, rows_next, rows_stop, rows_cap, rows_second_cap | writes, calls |
| `AnimStatic::set_interval` | `interval` | 4 | self, requested, widget_period | result, writes |
| `AnimButton::construct` | `make_button` | 1 | self, widget_period, widget_elapsed, widget_index, widget_last, widget_pressed | result, writes, calls |
| `AnimStatic::construct` | `make_static` | 1 | self, widget_period, widget_elapsed, widget_index, widget_last | result, writes, calls |
| `AnimStatic::set_frames` | `names` | 4 | self, filename, seq, index, options, widget_count | result, calls |
| `AnimStatic::set_state_frames` | `replace` | 8 | self, slot, filename, seq, options, flags, widget_state, widget_count, widget_frame, widget_last, widget_start, widget_end, widget_delays, widget_texts, widget_focus, widget_x, widget_y, widget_w, widget_h, widget_brush, widget_font, rows_first, rows_limit, rows_next, rows_stop, rows_cap, rows_second_cap | writes, calls |
| `AnimStatic::draw` | `static_draw` | 9 | self, widget_state, widget_count, widget_frame, widget_last, widget_start, widget_end, widget_delays, widget_texts, widget_focus, widget_x, widget_y, widget_w, widget_h, widget_brush, widget_font, rows_first, rows_limit, rows_next, rows_stop, rows_cap, rows_second_cap | result, writes, calls |

## `kingdoms-ui-gui` in `dialog_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations |
| --- | --- | ---: | --- | --- |
| `gui_close_window` | `close_frame` | 5 | window_ref, window_shown, window_parent, window_filled, parent_shown, shown_count, cover_count | writes, shown_count, cover_count |
| `gui_close_window` | `close_window` | 9 | window_ref, window_shown, window_backdrop, shown_count, cover_count | writes, calls, shown_count, cover_count |
| `Dialog::left_down` | `dialog_left` | 5 | self, event, window_calls, table_contains, message_code, message_key, message_x, message_y, message_buttons | result, calls |
| `Dialog::middle_down` | `dialog_middle` | 5 | self, event, window_calls, table_contains, message_code, message_key, message_x, message_y, message_buttons | result, calls |
| `Dialog::right_down` | `dialog_right` | 5 | self, event, window_calls, table_contains, message_code, message_key, message_x, message_y, message_buttons | result, calls |

## `kingdoms-ui-gui` in `text_handler_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations |
| --- | --- | ---: | --- | --- |
| `construct` | `build_table` | 1 | self | result, writes, calls |
| `clear_status_byte` | `clear_status_byte` | 1 | self | writes |
| `gui_copy_indexed_strings` | `copy_image` | 6 | self, index, name_at, caption_at, primary_at, secondary_at, images_live, images_primary, images_secondary, images_caption, images_live_last, images_primary_last, images_secondary_last, images_caption_last | writes, calls |
| `measure_text` | `measure_plain` | 2 | self, font, width_at, height_at, words, table_fonts, fonts_current_font, fonts_base0, fonts_loaded0, fonts_span_a, fonts_extra_a | writes, calls |
| `destroy` | `release_table` | 1 | self, table_methods, table_fonts, table_count0, table_text0, table_style0, table_count1, table_text1, table_style1, table_count_last, table_text_last, table_style_last | writes, calls |

## `kingdoms-ui-gui` in `gui_services_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations |
| --- | --- | ---: | --- | --- |
| `gui_read_frame_id` | `read_frame_id` | 56 | stream, pictures_calls, installed | result, calls |
| `gui_read_text_id` | `read_text_id` | 4 | stream, text_calls, installed | result, calls |

## `kingdoms-ui-gui` in `progress_group_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations |
| --- | --- | ---: | --- | --- |
| `ToolkitAccess::gui_set_top_and_width` | `desktop_extent` | 2 | self, width, height, desk_begin, desk_end, slots_slot, window_calls | writes, calls |
| `group_box_forward_message` | `group_forward` | 3 | self, event, box_parent, parent_calls | calls |
| `progress_class_name_is` | `progress_class` | 3 | self, text, bar_count | result |
| `progress_construct` | `progress_construct` | 1 | self | result, writes, calls |

## `kingdoms-ui-gui` in `slider_list_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations |
| --- | --- | ---: | --- | --- |
| `gui_set_slider_range` | `change_range` | 8 | self, limit, slider_maximum, slider_value | writes, calls |
| `Panel::construct` | `panel_init` | 1 | self | result, calls |
| `thumb_limit` | `thumb_limit` | 4 | self, index, slider_maximum, slider_value | writes |

## `kingdoms-ui-gui-anim-buttons` in `anim_buttons_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations |
| --- | --- | ---: | --- | --- |
| `message_box_on_notify` | `message_box` | 7 | self, notice, box_close, box_result_call, note_source, control_title | writes, calls |
| `anim_progress_bar_class_name_is` | `progress_class_name` | 5 | self, sought | result |
| `anim_progress_bar_construct` | `progress_construct` | 3 | self, source, button_left, button_top, button_width, button_height, child_enabled, child_reverse | result, writes, calls |

## `kingdoms-ui-gui-controls` in `controls_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations |
| --- | --- | ---: | --- | --- |
| `gui_is_checked_up` | `checked_up` | 10 | self, box_state | result |

## `kingdoms-ui-gui-desktop-services` in `desktop_services_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations |
| --- | --- | ---: | --- | --- |
| `gui_load_font_with_color` | `gui_load_font_with_color` | 3 | file, color | result, calls |
| `gui_read_sound_id` | `gui_read_sound_id` | 3 | stream | result, calls |

## `kingdoms-ui-gui-gadget-panel` in `gadget_panel_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations |
| --- | --- | ---: | --- | --- |
| `gui_load_color_stream` | `load_color_stream` | 3 | stream, handler_calls, table_load | result, calls |
| `gui_load_cursor_by_name` | `load_cursor_by_name` | 3 | cursor_name, handler_calls, table_load | result, calls |
| `gui_load_cursor_stream` | `load_cursor_stream` | 3 | stream, handler_calls, table_load | result, calls |
| `gui_load_font_stream` | `load_font_stream` | 3 | stream, handler_calls, table_load | result, calls |
| `panel_load_from_stream` | `panel_load_from_stream` | 2 | panel, stream | result, calls |
| `slider_construct` | `slider_construct` | 1 | slider, store_maximum, store_value, store_step, store_track_start, store_track_end, store_repeat_count, store_repeat_delay | result, writes, calls |

## `kingdoms-ui-gui-list-edit` in `list_edit_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations |
| --- | --- | ---: | --- | --- |
| `single_edit_caret_colour` | `caret_colour` | 3 | self, edit_colour | result |
| `gui_draw_inset_centered` | `draw_band` | 12 | self, edit_left, edit_top, edit_width, edit_content, edit_font, edit_colour, edit_band, edit_inset | calls |
| `single_edit_class_name_is` | `edit_class` | 5 | self, query, edit_count | result |
| `gui_dispatch_edit_key` | `edit_key` | 17 | self, msg_ref, edit_calls, edit_selection_start, edit_selection_end, edit_notifies_typing, edit_enabled, edit_state, table_changed, table_takes, msg_code, msg_key | result, calls |
| `gui_first_child_hit` | `first_child_hit` | 15 | self, x, y, list_calls, list_begin, list_end, list_enabled, list_parent, list_vt_accept, kids_first, kids_second, child0_calls, child1_calls, child_vt_hit, parent_enabled | result, writes, calls |
| `list_box_on_key` | `list_key` | 24 | self, note, list_calls, list_count, list_top, list_selection, list_page, list_parent, list_vt_choose, message_kind, message_key, parent_calls, parent_vt_handle | result, writes, calls |
| `gui_select_list_index` | `select_row` | 17 | self, index, list_count, list_top, list_selection, list_page | writes, calls |

## `kingdoms-ui-gui-popup` in `chat_popup_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations |
| --- | --- | ---: | --- | --- |
| `gui_disable_pane_whisper_icon` | `pane_state` | 2 | self, pane_control, control_state, control_states | writes |

## `kingdoms-ui-gui-room-lists` in `room_lists_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations |
| --- | --- | ---: | --- | --- |
| `gui_add_slider_child` | `add_slider_child` | 4 | label, list, parent_calls, parent_left, parent_top, parent_width, parent_limit, parent_count, parent_calls_range, slider_calls, slider_calls_bind | writes, calls |

## `kingdoms-ui-gui-runtime-14` in `window_record_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations |
| --- | --- | ---: | --- | --- |
| `window_child_at` | `child_at_point` | 7 | root, x, y, windows_begin, windows_end, windows_branch, windows_branch_end, windows_calls0, windows_calls1, windows_calls2, windows_calls3, windows_parent1, windows_parent2, windows_parent3, windows_enabled0, windows_enabled1, windows_enabled2, windows_enabled3 | result, calls |
| `gui_clamp_widget_in_parent` | `clamp_widget` | 6 | root, x, y, windows_begin, windows_end, windows_parent, windows_child_parent, desk_width, desk_height, desktop | writes |
| `gui_clear_brush` | `clear_brush` | 4 | window_ref, window_brush | writes, calls |
| `window_named` | `find_child_by_name` | 8 | root, query, kind, windows_begin, windows_end, windows_branch, windows_branch_end, windows_calls0, windows_calls1, windows_calls2, windows_calls3, windows_first, windows_last, windows_inner | result, calls |
| `window_focus_target` | `focus_target` | 6 | window_ref, from_ref, backwards, window_calls, window_hittable, window_parent, parent_calls, hooks_focus | result, calls |
| `window_key_down` | `key_down` | 11 | window_ref, message_ref, window_calls, window_parent, parent_calls, self_vt_focus, parent_vt_focus, parent_vt_key, message_code | result, calls |
| `window_hit` | `last_child_hit` | 8 | root, x, y, windows_begin, windows_end, windows_branch, windows_branch_end, windows_calls0, windows_calls1, windows_calls2, windows_calls3, windows_parent1, windows_parent2, windows_parent3, windows_enabled0, windows_enabled1, windows_enabled2, windows_enabled3 | result, calls |
| `window_load_from_stream` | `load_from_stream` | 5 | window_ref, stream_ref, window_left, window_top, window_width, window_height, window_enabled, window_hittable, window_active, window_close, window_brush, window_cursor, window_font, window_name, window_parent, window_state_index, window_state_count, window_frame_begin, window_frame_end, window_frame_cap, window_text_begin, window_text_end, window_text_cap, window_sound_begin, window_sound_end, window_sound_cap, window_help, window_kids, window_kids_end, window_kids_cap | result, writes, calls |
| `gui_set_widget_cursor` | `set_widget_cursor` | 6 | window_ref, first_ref, second_ref, window_cursor | writes, calls |
| `gui_set_widget_font` | `set_widget_font` | 4 | window_ref, first_ref, second_ref, window_font | writes, calls |
| `gui_set_widget_text` | `set_widget_text` | 7 | window_ref, text_ref, window_help | writes, calls |
| `gui_sum_flagged_links` | `sum_flagged_links` | 14 | unit_ref, id, unit_plain, unit_flagged, a_parameter, a_amount, a_marks, a_next, b_parameter, b_amount, b_marks, b_next, c_parameter, c_amount, c_marks, c_next | result |
| `gui_set_state_text` | `window_caption` | 7 | self, state, text, style, window_count, window_begin | writes, calls |
| `gui_set_brush` | `window_colour` | 4 | self, red, green, blue, alpha, window_brush | writes, calls |
| `util_set_active_child` | `window_reparent` | 9 | self, parent, window_font, window_parent, old_font, old_begin, old_end, old_cap, next_font, next_begin, next_end, next_cap | writes, calls |

## `kingdoms-ui-gui-runtime-22` in `button_edit_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations |
| --- | --- | ---: | --- | --- |
| `sbutton_track_pointer` | `scroll_drag` | 5 | self, event, button_table, button_parent, button_state, button_count, note_x, note_y, note_buttons, table_contains, table_notify, owner_table | result, writes, calls |
| `sbutton_track_pointer` | `scroll_move` | 4 | self, event, button_parent, button_state, button_count, note_x, note_y, note_buttons | result, calls |
| `sbutton_handle_release` | `scroll_release` | 4 | self, event, button_parent, button_state, button_count | result, writes, calls |

## `kingdoms-ui-gui-runtime-24` in `gui_host_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations |
| --- | --- | ---: | --- | --- |
| `gui_label_activity_level` | `label_activity` | 11 | object, level, divisor, region, marker_frames, marker_dividend, frames_count | result, calls |
| `gui_load_console_static` | `load_from_window` | 1 | object, prototype, window_methods | calls |

## `kingdoms-ui-gui-ticker` in `text_ticker_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations |
| --- | --- | ---: | --- | --- |
| `click_text_ticker` | `click` | 11 | self, unused, ticker_n, ticker_m, ticker_kind, ticker_speed, ticker_time, thread_seed, line_owners | result, writes, calls |
| `queue_ticker_line` | `enqueue` | 9 | self, mode, input, ticker_n, thread_seed, message_word0, message_word1, line_owners | result, writes, calls |
| `save_ticker_announcement` | `publish` | 8 | mode, input, ticker_n, thread_seed, message_word0, message_word1, line_owners, global0_kind, global0_length, global1_kind | result, writes, calls, total |
| `gui_layout_text_line` | `pulse_plays_0` | 50 | self, ticker_width, ticker_n, ticker_m, ticker_kind, ticker_speed, ticker_time, ticker_style, ticker_length, ticker_capacity, ticker_w, ticker_h, ticker_x, ticker_y, ticker_sound, ticker_alert, ticker_hold, ticker_enabled, thread_seed, line_owners, queue0_kind, queue0_style, global0_kind, global1_kind | writes, calls, plays |
| `gui_layout_text_line` | `pulse_plays_1` | 6 | self, ticker_width, ticker_n, ticker_m, ticker_kind, ticker_speed, ticker_time, ticker_style, ticker_length, ticker_capacity, ticker_w, ticker_h, ticker_x, ticker_y, ticker_sound, ticker_alert, ticker_hold, ticker_enabled, thread_seed, line_owners, queue0_kind, queue0_style, global0_kind, global1_kind | writes, calls, plays |
| `gui_layout_text_line` | `pulse_plays_2` | 4 | self, ticker_width, ticker_n, ticker_m, ticker_kind, ticker_speed, ticker_time, ticker_style, ticker_length, ticker_capacity, ticker_w, ticker_h, ticker_x, ticker_y, ticker_sound, ticker_alert, ticker_hold, ticker_enabled, thread_seed, line_owners, queue0_kind, queue0_style, global0_kind, global1_kind | writes, calls, plays |

## `kingdoms-ui-gui-toolkit-access` in `toolkit_access_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations |
| --- | --- | ---: | --- | --- |
| `anim_button_release` | `anim_button_release` | 5 | self, msg_ref, button_calls, button_parent, button_state, button_count, button_sounds, table_contains, parent_calls, ptable_notify, msg_x, msg_y | result, writes, calls |
| `button_release` | `button_release` | 3 | self, msg_ref, button_calls, button_parent, button_state, button_count, button_sounds, table_contains, parent_calls, ptable_notify, msg_x, msg_y | result, writes, calls |
| `check_box_right_up` | `check_box_right_up` | 1 | box, message, widget_calls, table_release | calls |
| `desktop_destroy_owned` | `desktop_destroy_owned` | 4 | self, desk_begin, desk_end, wa_table, wa_owned, wb_table, wb_owned, wc_table, wc_owned, table_destroy_slot | writes, calls |
| `desktop_route` | `desktop_route` | 5 | self, message, desk_focus, desk_capture, desk_hover, msg_code, msg_key, msg_x, msg_y, wa_table, wb_table, table_focus_slot, table_enter_slot, table_leave_slot | result, writes, calls |
| `desktop_set_focus` | `desktop_set_focus` | 5 | self, window, desk_focus, desk_capture, desk_hover | writes, calls |
| `dialog_class_name` | `dialog_class_name` | 8 | class_name | result |
| `dialog_click` | `dialog_click` | 2 | self, msg_ref, dialog_calls, table_contains, msg_x, msg_y | result, calls |
| `dialog_focus_target` | `dialog_focus_target` | 6 | self, from, backwards, dialog_calls, dialog_enabled, dialog_hittable, dialog_parent, dialog_children_begin, dialog_children_end, a_calls, b_calls, c_calls, parent_calls, parent_enabled, atable_focus, btable_focus, ctable_focus, ptable_focus | result, calls |
| `draw_background` | `draw_background` | 4 | self, window_visible, window_brush, window_count, window_images, window_parent, frames_id, parent_visible | result, calls |
| `edit_box_caption` | `edit_box_caption` | 4 | self, text, box_width, box_text, box_length, box_caret, box_inset | writes, calls |
| `edit_box_key` | `edit_box_key` | 6 | self, msg_ref, box_width, box_text, box_length, box_caret, box_inset, msg_code, msg_key | result, calls |
| `frame_drag` | `frame_drag` | 3 | self, msg_ref, frame_calls, frame_dragging, frame_anchor_x, frame_anchor_y, table_contains, msg_x, msg_y | result, writes, calls |
| `frame_minimize` | `frame_minimize` | 2 | self, frame_left, frame_top, frame_width, frame_height, frame_state, frame_count, frame_filled | writes, calls |
| `frame_release` | `frame_release` | 2 | self, frame_dragging, frame_anchor_x | result, writes, calls |
| `frame_restore` | `frame_restore` | 2 | self, frame_left, frame_top, frame_width, frame_height, frame_state, frame_count, frame_filled | writes, calls |
| `key_down` | `key_down` | 6 | self, event, box_state, box_states, box_maximum, box_value, box_step, box_press, box_count, box_delay, msg_code, msg_key, msg_x, msg_y, msg_buttons | result, calls |
| `page_for` | `page_for` | 6 | self, tab, pages_begin, pages_end | result |
| `panel_focus` | `panel_focus` | 3 | self, from, backwards, panel_begin, panel_end, first_table, second_table, third_table, table_focus_slot | result, calls |
| `select_page` | `select_page` | 3 | self, new_page, pages_selected, first_visible, second_visible | writes |
| `select_state` | `select_state` | 6 | self, index, window_current, window_count | writes |
| `shown` | `shown` | 8 | self, window_visible, window_parent, parent_visible, parent_parent, root_visible | result |
| `single_edit_key` | `single_edit_key` | 12 | self, msg_ref, edit_calls, edit_selection_start, edit_selection_end, edit_notifies_typing, table_changed, table_takes, msg_code, msg_key | result, calls |
| `single_edit_takes` | `single_edit_takes` | 5 | self, key | result |
| `slider_construct` | `slider_construct` | 1 | slider, store_maximum, store_value, store_step, store_track_start, store_track_end, store_repeat_count, store_repeat_delay | result, writes, calls |
| `state_text` | `state_text` | 6 | self, state, text, style, window_count, window_texts | writes, calls |
| `window_default_key` | `window_default_key` | 3 | self, msg_ref, window_calls, window_parent, parent_calls, table_focus, table_key_down, msg_code, msg_key | result, calls |
| `window_dispatch` | `window_dispatch` | 22 | self, event, window_table, message_code, ops_draw, ops_reserved_2, ops_reserved_3, ops_focus_gained, ops_focus_lost, ops_key_down, ops_key_up, ops_mouse_move, ops_left_down, ops_left_up, ops_left_double, ops_right_down, ops_right_up, ops_right_double, ops_middle_down, ops_middle_up, ops_middle_double, ops_wheel | result, calls |
| `desktop_capture` | `desktop_capture` | 3 | Desktop and target or null | capture slot or unchanged marker |
| `desktop_focus` | `desktop_focus` | 3 | Desktop and target or null | resulting focus and dispatch |
| `desktop_pulse` | `desktop_pulse` | 1 | Two windows separated by a gap | pulse order and targets |
| `desktop_tick` | `desktop_tick` | 1 | Two windows separated by a gap | tick order and targets |
| `edit_box_label` | `edit_box_label` | 6 | Exact, mismatched or null text | class match |
| `gui_desktop_captured_window` | `gui_desktop_captured_window` | 2 | Distinct focus, capture and hover | captured window or null, intact record |
| `gui_desktop_height` | `gui_desktop_height` | 2 | Desktop present or absent | height and intact record |
| `gui_desktop_hover_window` | `gui_desktop_hover_window` | 2 | Distinct focus, capture and hover | hovered window or null, intact record |
| `gui_desktop_release_capture` | `gui_desktop_release_capture` | 2 | Desktop present or absent | complete record after release |
| `gui_desktop_width` | `gui_desktop_width` | 2 | Desktop present or absent | width and intact record |
| `index_read` | `index_read` | 3 | Maximum and current value | signed index |
| `iwindow_label` | `iwindow_label` | 6 | Exact, mismatched or null text | class match |
| `listbox_name` | `listbox_name` | 6 | Exact, mismatched or null text | class match |
| `panel_label` | `panel_label` | 6 | Exact, mismatched or null text | class match |
| `pressed` | `pressed` | 6 | Signed state | pressed flag |
| `scroll_class` | `scroll_class` | 5 | Exact, mismatched or null text | class match |
| `send_notice` | `send_notice` | 2 | Parent or null | receiver, notification fields and count |
| `slider_name` | `slider_name` | 6 | Exact, mismatched or null text | class match |
| `page_control_on_notify` | `page_notify` | 5 | Event, tab, pages and parent | writes, calls |
| `iwnd_focus_target` | `iwnd_focus` | 6 | Asking window, direction, children, parent and frame state | result, calls, intact records |
| `iwnd_on_notify` | `iwnd_minimize` | 5 | Event, its sender's name and frame state | minimised frame or intact record |
| `iwnd_mouse_move` | `drag` | 6 | Pointer, drag state, frame rectangle and state | result, writes |
| `iwnd_key_down` | `handle_enter` | 5 | Key and frame state | result, calls, restored frame or intact record |
| `group_box_focus_target` | `group_cycle` | 10 | Asking window, direction, children and parent | result, calls, intact records |
| `dialog_focus_target` | `cycle_child` | 15 | Asking window, direction, children, parent and visibility | result, calls, intact records |
| `desktop_draw` | `draw_all` | 3 | Windows with and without a gap | calls, intact records |

## `kingdoms-ui-gui-window` in `window_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations |
| --- | --- | ---: | --- | --- |
| `background` | `background` | 4 | self, window_visible, window_brush, window_count, window_images, frames_id | result, calls |
| `clear_flag` | `clear_flag` | 1 | self, ui_handler, draw_flag | writes |
| `close_owned` | `close_owned` | 2 | self, window_begin, window_end, slots_first, child_table, child_close | calls |
| `Window::destroy` | `release_window` | 4 | window, rows, handles, name and children | writes, calls |
| `detach` | `detach` | 1 | self, window_table | calls |
| `Dialog::construct` | `dialog` | 1 | self | result, writes, calls |
| `dispatch` | `dispatch` | 5 | self, event, window_table, message_code | result, calls |
| `draw_children` | `draw_children` | 1 | self, window_table, window_begin, window_end, child_table, sibling_table | calls |
| `equal` | `equal` | 12 | left, right | result |
| `height` | `height` | 2 | self, high, window_table | writes, calls |
| `image` | `image` | 4 | self, index, handle, window_count, window_begin | writes, calls |
| `gui_copy_image_info` | `image_info` | 2 | self, index, file, label, tag, kind, ui_images | writes, calls |
| `initialize` | `initialize` | 1 | self | result, writes, calls |
| `gui_is_hit_or_manager` | `motion` | 5 | self, event, window_table, window_cursor, message_x, message_y | result, calls |
| `move` | `move` | 6 | self, dx, dy, window_parent | writes, calls |
| `named` | `named` | 12 | self, right, window_label | result |
| `plain_draw` | `plain_draw` | 1 | — | result |
| `pulse` | `pulse` | 1 | self, window_table, window_begin, window_end, child_table, sibling_table | calls |
| `rect` | `rect` | 2 | self, bounds, window_table | writes, calls |
| `release` | `release` | 1 | self, window_color, window_font, window_help | writes, calls |
| `rename` | `rename` | 3 | self, label, window_label | writes, calls |
| `resize` | `resize` | 3 | self, count, window_count | writes, calls |
| `select_state` | `select_state` | 6 | self, index, window_current, window_count | writes |
| `set_flag` | `set_flag` | 1 | self, ui_handler, draw_flag | writes |
| `shown` | `shown` | 8 | self, window_visible, window_parent, parent_visible, parent_parent, root_visible | result |
| `size` | `size` | 2 | self, wide, high, window_table | writes, calls |
| `sound` | `sound` | 4 | self, index, handle, window_count, window_begin | writes, calls |
| `state_index` | `state_index` | 6 | self, label, window_count | result |
| `state_name` | `state_name` | 6 | self, index, window_count | result |
| `width` | `width` | 2 | self, wide, window_table | writes, calls |

## Shared widget checks

The tables below follow each set to its checks. The shared control drivers
`create`, `captions`, `labels` and `replay` perform the comparisons.
The control sets of `kingdoms_records_test.cpp` are declared in
`control_cases.hpp` beside it and read from `cases/control_cases.txt`.
Only `button_activate_notify_first` is in `cases/kingdoms_records_test.txt`.

- **Binding** runs the screen-facing desktop or button function.
- **Access** runs the shared operation over Kingdoms records using
  `ToolkitAccess`, or calls the access method directly.
- **Operation** checks a shared function independently of a screen binding.
  Class comparisons supply the class label explicitly. The activation test
  checks the order of events through the toolkit's record fixture.

The child cleanup check observes the destroy hook that combines detach
and destruction. Its paired toolkit fixture checks both calls individually.
None of these tests establishes that a live screen reached the operation.

### `kingdoms-ui-gui-toolkit-access` in `toolkit_access_test.cpp`

| Operation | Set | Path | Input → check |
| --- | --- | --- | --- |
| `window_draw_background` | `draw_background` | Access | Visible window, brush and image rows → drawing calls and return value |
| `window_set_state` | `select_state` | Access | Initial state, count and requested state → resulting window bytes |
| `window_dispatch` | `window_dispatch` | Access | Message code → handler, arguments and handled flag |
| `window_is_shown` | `shown` | Access | Visibility across ancestors → shown flag |
| `ToolkitAccess::desktop_width` | `gui_desktop_width` | Access | Desktop present or absent → width and intact record |
| `ToolkitAccess::desktop_height` | `gui_desktop_height` | Access | Desktop present or absent → height and intact record |
| `ToolkitAccess::desktop_focus` | `desktop_focus` | Access | Desktop and target or null → resulting focus and dispatch |
| `desktop_capture` | `desktop_capture` | Binding | Desktop and target or null → capture slot or unchanged marker |
| `ToolkitAccess::release_capture` | `gui_desktop_release_capture` | Binding | Desktop present or absent → complete record after release |
| `desktop_captured` | `gui_desktop_captured_window` | Binding | Distinct focus, capture and hover → captured window or null, intact record |
| `desktop_hover` | `gui_desktop_hover_window` | Binding | Distinct focus, capture and hover → hovered window or null, intact record |
| `is_class_named` | `panel_label` | Operation | Exact, mismatched or null text → class match |
| `panel_focus_target` | `panel_focus` | Access | Children, starting point and direction → focus calls and target |
| `ToolkitAccess::slider_index` | `index_read` | Access | Maximum and current value → signed index |
| `is_class_named` | `slider_name` | Operation | Exact, mismatched or null text → class match |
| `slider_key_down` | `key_down` | Access | State, key and step → value requests and handled flag |
| `window_notify_parent` | `send_notice` | Access | Parent or null → receiver, notification fields and count |
| `is_class_named` | `listbox_name` | Operation | Exact, mismatched or null text → class match |
| `desktop_tick` | `desktop_tick` | Access | Two windows separated by a gap → tick order and targets |
| `desktop_pulse` | `desktop_pulse` | Access | Two windows separated by a gap → pulse order and targets |
| `desktop_destroy_owned` | `desktop_destroy_owned` | Access | Ownership flags and slots → destroy order and remaining count |
| `is_class_named` | `scroll_class` | Operation | Exact, mismatched or null text → class match |
| `window_is_pressed` | `pressed` | Access | Signed state → pressed flag |
| `is_class_named` | `edit_box_label` | Operation | Exact, mismatched or null text → class match |
| `page_control_page_for` | `page_for` | Access | Page list and identifier → page reference |
| `page_control_select` | `select_page` | Access | Page list and selection → visibility bytes and current page |
| `iwindow_restore` | `frame_restore` | Access | Stored dimensions and state → refresh sequence and frame bytes |
| `iwindow_minimize` | `frame_minimize` | Access | Stored dimensions and state → refresh sequence and frame bytes |
| `is_class_named` | `iwindow_label` | Operation | Exact, mismatched or null text → class match |
| `iwnd_left_up` | `frame_release` | Access | Drag state → handled flag, capture release and frame bytes |
| `page_control_on_notify` | `page_notify` | Access | Event, pages and parent → shown page, or the event passed to the parent |
| `iwnd_focus_target` | `iwnd_focus` | Access | Open or minimised frame, starting point and direction → focus calls and target |
| `iwnd_on_notify` | `iwnd_minimize` | Access | Sender's name, event code and state → minimised frame or no change |
| `iwnd_mouse_move` | `drag` | Access | Pointer, drag state and desktop size → handled flag and frame bytes |
| `iwnd_key_down` | `handle_enter` | Access | Key and state → restored frame or default key call, and handled flag |
| `group_box_focus_target` | `group_cycle` | Access | Children, parent, starting point and direction → focus calls and target |
| `dialog_focus_target` | `cycle_child` | Access | Children, starting point, direction and visibility → focus calls and target |
| `desktop_draw` | `draw_all` | Access | Windows with and without a gap → draw order and message |

### `kingdoms-ui-gui-window` in `window_test.cpp`

| Operation | Set | Path | Input → check |
| --- | --- | --- | --- |
| `destroy_owned_children` | `close_owned` | Access | Child ownership → destruction target and surviving child count |
| `window_set_name` | `rename` | Access | Old and replacement text → copied name and null handling |
| `window_set_width` | `width` | Access | Width → window bytes at refresh, target and count |
| `window_set_height` | `height` | Access | Height → window bytes at refresh, target and count |
| `window_set_size` | `size` | Access | Dimensions → window bytes at refresh, target and count |
| `window_set_rect` | `rect` | Access | Edges → position and raw spans at refresh, target and count |
| `window_move_by` | `move` | Access | Position, parent or desktop and delta → clamped left and top |
| `window_is_named` | `named` | Access | Stored and requested names → equality |
| `names_equal` | `equal` | Operation | Nullable string pair → equality |
| `window_draw_children` | `draw_children` | Access | Child slots → draw order and number of visits |
| `window_plain_draw` | `plain_draw` | Operation | Plain window → draw result |
| `window_plain_state_index` | `state_index` | Access | Name and row length → state index |
| `window_plain_state_name` | `state_name` | Access | Index and row length → label or null |
| `window_set_state_count` | `resize` | Access | Old and new counts → allocation sizes and resulting count |
| `window_set_state_image` | `image` | Access | Image slot and handle → row values and release and retain calls |
| `window_set_state_sound` | `sound` | Access | Sound slot and handle → row values and release call |

### `boneyards-kingdoms-records` in `kingdoms_records_test.cpp`

| Operation | Set | Path | Input → check |
| --- | --- | --- | --- |
| `ToolkitAccess::gadget_create` | `gadget_create` | Access | Initial record → identity, table, allocations and final bytes |
| `is_class_named` | `gadget_is_class` | Operation | Exact, mismatched or null text → class match |
| `ToolkitAccess::static_create` | `static_create` | Access | Initial record → identity, table, allocations and final bytes |
| `is_class_named` | `static_is_class` | Operation | Exact, mismatched or null text → class match |
| `ToolkitAccess::static_set_caption` | `static_set_caption` | Access | Text and style → released handles, created rows and caption slots |
| `ToolkitAccess::check_box_create` | `check_box_create` | Access | Initial record → identity, table, allocations and final bytes |
| `is_class_named` | `check_box_is_class` | Operation | Exact, mismatched or null text → class match |
| `ToolkitAccess::check_box_set_caption` | `check_box_set_caption` | Access | Text and style → released handles, created rows and caption slots |
| `check_box_notify` | `check_box_notify` | Access | Control state, capture and event → calls, control and desktop bytes |
| `window_plain_state_index` | `check_box_state_index` | Access | Label and count → state index |
| `window_plain_state_name` | `check_box_state_name` | Access | Index and count → label or null |
| `check_box_left_down` | `check_box_left_down` | Access | Control state, capture and event → calls, control and desktop bytes |
| `check_box_left_up` | `check_box_left_up` | Access | Control state, capture and event → calls, control and desktop bytes |
| `check_box_mouse_move` | `check_box_mouse_move` | Access | Control state, capture and event → calls, control and desktop bytes |
| `check_box_key_down` | `check_box_key_down` | Access | Control state, capture and event → calls, control and desktop bytes |
| `ToolkitAccess::button_create` | `button_create` | Access | Initial record → identity, table, allocations and final bytes |
| `ToolkitAccess::button_set_caption` | `button_set_caption` | Access | Text and style → released handles, created rows and caption slots |
| `press_button` | `button_left_down` | Binding | Control state, capture and event → calls, control and desktop bytes |
| `track_button` | `button_mouse_move` | Binding | Control state, capture and event → calls, control and desktop bytes |
| `button_key_down` | `button_key_down` | Access | Control state, capture and event → calls, control and desktop bytes |
| `ToolkitAccess::radio_button_create` | `radio_button_create` | Access | Initial record → identity, table, allocations and final bytes |
| `radio_select` | `radio_select` | Access | Control state, capture and event → calls, control and desktop bytes |
| `radio_on_notify` | `radio_on_notify` | Access | State and sibling event → complete window bytes |
| `button_left_down` | `radio_left_down` | Access | Control state, capture and event → calls, control and desktop bytes |
| `radio_left_up` | `radio_left_up` | Access | Control state, capture and event → calls, control and desktop bytes |
| `button_mouse_move` | `radio_mouse_move` | Access | Control state, capture and event → calls, control and desktop bytes |
| `radio_key_down` | `radio_key_down` | Access | Control state, capture and event → calls, control and desktop bytes |
| `is_class_named` | `stage_is_class` | Operation | Exact, mismatched or null text → class match |
| `button_activate` | `button_activate_notify_first` | Operation | Parent and sounds → notification before sound, arguments |
| `window_plain_state_index` | `stage_state_index` | Access | Label and count → state index |
| `window_plain_state_name` | `stage_state_name` | Access | Index and count → label or null |
| `stage_left_down` | `stage_left_down` | Access | Control state, capture and event → calls, control and desktop bytes |
| `stage_left_up` | `stage_left_up` | Access | Control state, capture and event → calls, control and desktop bytes |
| `stage_mouse_move` | `stage_mouse_move` | Access | Control state, capture and event → calls, control and desktop bytes |
| `stage_key_down` | `stage_key_down` | Access | Control state, capture and event → calls, control and desktop bytes |
