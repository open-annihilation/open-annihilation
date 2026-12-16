# Screen widget test index

Run the group and its shared record checks with
`oa-ctest -R '^(kingdoms-ui-gui($|-)|boneyards-kingdoms-(records|routing)$)'`.
Each heading gives a CTest name and the file that uses the cases.
Find the set ID in that file for the exact input and expected values.
The last column gives the first use of the case array after its definition.
For a shared test driver, follow that call to the checks.

The observations column describes the recorded data available to the check.
**Result** is the return value, **writes** are changes to the supplied records
and **calls** are ordered interactions with other objects. A named field in
that column has its own write flag and final value. Some tests also check that
other fields stay unchanged. A set can cover several paths through one
routine. A passing set says nothing about screen reachability or final pixels.

The access tests cover shared operations and selected screen bindings.
The final tables distinguish those paths. The combined
`kingdoms-ui-gui` program also checks names and diagnostics for unfinished
routines in `gui_test.cpp`. Those checks do not exercise widget behaviour.

## Stream checks outside the tables

`kingdoms-ui-gui-check-box` also runs these checks in `gui-runtime-18_test.cpp`.

- `check_load` reads `6 6` through `check_box_load_from_stream`, checks object
  identity, one gadget read, an inset of 6, exhaustion and the untouched bytes.
- `check_write` checks `check_box_write_to_stream` for the text `1 6 \n`, a
  return value of 60, one gadget write, flushing and failure handling.


## `kingdoms-ui-gui` in `anim_controls_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `draw_dialog_backdrop` | `qqgwxzqnzm` | 6 | self, widget_enabled, widget_brush | result, calls, remaining | 2882 |
| `AnimButton::draw` | `thyrhtntrp` | 9 | self, widget_state, widget_count, widget_frame, widget_last, widget_start, widget_end, widget_delays, widget_texts, widget_focus, widget_x, widget_y, widget_w, widget_h, widget_brush, widget_font, rows_first, rows_limit, rows_next, rows_stop, rows_cap, rows_second_cap | result, writes, calls | 3476 |
| `gui_init_control_slots` | `hrmvxzhxyz` | 1 | self, text, style | calls | 2858 |
| `gui_bind_user_chat` | `jssnmwqnmt` | 6 | self, author, content, span, widget_table, widget_status, widget_stream, stream_table, player_table, player_width, message_table, message_x, message_width, listbox_count | writes, calls | 3395 |
| `AnimStatic::class_name_is` | `ysrpxkhkkj` | 4 | self, label_ptr | result | 2855 |
| `AnimButton::construct` | `htmkhxgrkq` | 1 | self, original, widget_period, widget_elapsed, widget_index, widget_last, widget_pressed, source_x, source_y, source_w, source_h, source_accept, source_active, source_label, source_parent, source_count, source_frames, source_texts, source_sounds | result, writes, calls | 3383 |
| `gui_load_progress_widget` | `rjntznmqhs` | 2 | self, original, widget_period, widget_elapsed, widget_index, widget_last, source_x, source_y, source_w, source_h, source_accept, source_active, source_label, source_parent, source_count, source_frames, source_texts, source_sounds | result, writes, calls | 3375 |
| `AnimStatic::destroy` | `qywgqvyhxq` | 2 | self, widget_state, widget_count, widget_frame, widget_last, widget_start, widget_end, widget_delays, widget_texts, widget_focus, widget_x, widget_y, widget_w, widget_h, widget_brush, widget_font, rows_first, rows_limit, rows_next, rows_stop, rows_cap, rows_second_cap | writes, calls | 3003 |
| `fit_game_desktop` | `rhxhhnxmwg` | 1 | self | result, calls | 2872 |
| `AnimStatic::set_interval` | `kmrqmrvpsy` | 4 | self, requested, widget_period | result, writes | 2846 |
| `AnimButton::construct` | `zwpqyhyhvx` | 1 | self, widget_period, widget_elapsed, widget_index, widget_last, widget_pressed | result, writes, calls | 3370 |
| `AnimStatic::construct` | `xvjvmzyhvx` | 1 | self, widget_period, widget_elapsed, widget_index, widget_last | result, writes, calls | 3365 |
| `AnimStatic::set_frames` | `rpkjtsswvv` | 4 | self, filename, seq, index, options, widget_count | result, calls | 3138 |
| `AnimStatic::set_state_frames` | `npqpmqjymv` | 8 | self, slot, filename, seq, options, flags, widget_state, widget_count, widget_frame, widget_last, widget_start, widget_end, widget_delays, widget_texts, widget_focus, widget_x, widget_y, widget_w, widget_h, widget_brush, widget_font, rows_first, rows_limit, rows_next, rows_stop, rows_cap, rows_second_cap | writes, calls | 2956 |
| `AnimStatic::draw` | `qzwrxmtqxk` | 9 | self, widget_state, widget_count, widget_frame, widget_last, widget_start, widget_end, widget_delays, widget_texts, widget_focus, widget_x, widget_y, widget_w, widget_h, widget_brush, widget_font, rows_first, rows_limit, rows_next, rows_stop, rows_cap, rows_second_cap | result, writes, calls | 3478 |

## `kingdoms-ui-gui` in `child_visibility_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `gui_hide_children` | `smngthtzqg` | 10 | window, parent_children_begin, parent_children_end, slots_child0, slots_child1, slots_child2, slots_child3, child_a_enabled, child_b_enabled, child_c_enabled | writes | 549 |
| `gui_show_children` | `tnkrtpyhwk` | 10 | window, parent_children_begin, parent_children_end, slots_child0, slots_child1, slots_child2, slots_child3, child_a_enabled, child_b_enabled, child_c_enabled | writes | 539 |

## `kingdoms-ui-gui` in `desktop_buttons_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `anim_button_right_up` | `yxnswpvvpx` | 3 | self, message, button_calls, msg_code, msg_x, msg_y | result, calls | 3634 |
| `button_class_name_is` | `ppnnmrjsvy` | 5 | label | result | 3617 |
| `button_state_index_for_name` | `swthrqjthj` | 7 | self, label, button_count | result | 3618 |
| `button_load_from_stream` | `ynkhjzmjww` | 2 | button, stream | result, calls | 3601 |
| `button_state_name` | `mnjqmhjqjg` | 7 | self, index, button_count | result | 3619 |
| `button_handle_release` | `zptktvrrtm` | 6 | self, msg_ref, button_calls, button_parent, button_state, button_count, button_sounds, parent_calls, msg_x, msg_y | result, writes, calls | 3632 |
| `button_write_to_stream` | `gsjqnntswq` | 5 | button, stream, source_state | result, calls | 3608 |
| `gui_desktop_set_capture` | `krnxvrxwsk` | 4 | desktop, target, desk_focus, desk_capture, desk_hover, desk_begin, desk_end, msg_code, msg_x, msg_y | writes | 3246 |
| `gui_last_child_at_point` | `shmvmvgwhq` | 5 | desktop, x, y, desk_focus, desk_capture, desk_hover, desk_begin, desk_end, window_a_calls, window_b_calls, msg_code, msg_x, msg_y | result, calls | 3215 |
| `gui_delete_owned_objects` | `ztvkvjzrzt` | 12 | desktop, desk_begin, desk_end, slots_word0, slots_word1, slots_word2, slots_word3, window_a_calls, window_b_calls | writes, calls | 3166 |
| `core_dispatch_all_entries` | `xzqgzjsqkn` | 3 | desktop, desk_focus, desk_capture, desk_hover, desk_begin, desk_end, msg_code, msg_x, msg_y | calls | 3227 |
| `gui_swap_focus_owner` | `msmnjzmstt` | 4 | desktop, target, desk_focus, desk_capture, desk_hover, desk_begin, desk_end, msg_code, msg_x, msg_y | writes, calls | 3236 |
| `gui_last_window_hit` | `ynmhtzykww` | 11 | desktop, x, y, desk_begin, desk_end, slots_word0, slots_word1, slots_word2, slots_word3, window_a_calls, window_b_calls, methods_destroy_entry | result, calls | 3207 |
| `gui_is_mouse_move` | `tsnvrtnwnw` | 10 | message, msg_code | result | 3309 |
| `gui_notify_button_click` | `krngtkgymk` | 2 | self, button_calls, button_parent, button_state, button_count, button_sounds, parent_calls, msg_x, msg_y | calls | 3633 |
| `gui_is_mouse_button` | `ytqjpmhknx` | 10 | message, msg_code | result | 3316 |
| `radio_button_load_from_stream` | `nytqywrnrn` | 2 | button, stream | result, calls | 3604 |
| `radio_button_write_to_stream` | `gpznshwwrr` | 5 | button, stream, source_state | result, calls | 3610 |
| `radio_button_class_name_is` | `ppkrzjswsm` | 5 | label | result | 3625 |
| `active_radio_button_right_down` | `mnqzzxwztn` | 3 | self, message, button_calls, msg_code, msg_x, msg_y | result, calls | 3635 |
| `gui_set_radio_frames` | `yxshvprzhx` | 5 | self, first, second, third, widget_count, widget_handles | writes, calls | 3614 |
| `radio_button_state_index_for_name` | `rwqkkvktjr` | 7 | self, label, button_count | result | 3626 |
| `radio_button_state_name` | `ppmmrmhtkm` | 7 | self, index, button_count | result | 3627 |
| `gui_set_radio_text` | `kypnsspzrz` | 4 | self, text, style, widget_count, widget_handles | writes, calls | 3615 |
| `active_radio_button_right_up` | `vrzqxvxzmy` | 3 | self, message, button_calls, msg_code, msg_x, msg_y | result, calls | 3636 |
| `gui_dispatch_mouse` | `jxgzpgkhvq` | 16 | desktop, message, desk_focus, desk_capture, desk_hover, desk_begin, desk_end, window_a_calls, window_b_calls, msg_code, msg_x, msg_y | result, writes, calls | 3259 |
| `gui_dispatch_mouse` | `wqwzmjstrj` | 1 | desktop, message, desk_focus, desk_capture, desk_hover, desk_begin, desk_end, window_a_calls, window_b_calls, msg_code, msg_x, msg_y | result, calls | 3287 |

## `kingdoms-ui-gui` in `dialog_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `gui_close_window` | `rwtzpjxnps` | 5 | window_ref, window_shown, window_parent, window_filled, parent_shown, shown_count, cover_count | writes, shown_count, cover_count | 1822 |
| `gui_close_window` | `nkyrggpskr` | 9 | window_ref, window_shown, window_backdrop, shown_count, cover_count | writes, calls, shown_count, cover_count | 1774 |
| `gui_cycle_child_control` | `rzrsvsjrqr` | 15 | self, from_window, backwards, dialog_shown, dialog_parent, dialog_begin, dialog_end, slots_a, slots_b, slots_c, table_focus, first_calls, first_shown, second_calls, second_shown, third_calls, third_shown, parent_calls, parent_shown | result, calls | 2221 |
| `Dialog::left_down` | `jntvrmyxrh` | 5 | self, event, window_calls, table_contains, message_code, message_key, message_x, message_y, message_buttons | result, calls | 2404 |
| `Dialog::middle_down` | `zqhqszpqzr` | 5 | self, event, window_calls, table_contains, message_code, message_key, message_x, message_y, message_buttons | result, calls | 2418 |
| `Dialog::right_down` | `mhtthnrjnj` | 5 | self, event, window_calls, table_contains, message_code, message_key, message_x, message_y, message_buttons | result, calls | 2411 |
| `gui_hit_test_children` | `pzvqnyzxrq` | 12 | window_ref, x, y, window_calls, window_children_begin, window_children_end, table_contains, child_table_child_at, child_a_calls, child_b_calls, child_c_calls, slots_s0, slots_s1, slots_s2 | result, writes, calls | 2106 |
| `gui_pump_mouse_messages` | `mtthsjzkmn` | 7 | ui_ref, ui_desktop, ui_input | writes, calls | 1898 |
| `gui_send_left_click` | `xrtjwjzxzm` | 4 | label_ref, found_calls, found_left, found_top, table_down, table_up | calls | 1989 |

## `kingdoms-ui-gui` in `gui-runtime-21_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `apply_with_zero` | `qwqnjrznrg` | 2 | self, words, table_methods | result, writes, calls | 8507 |
| `construct` | `vkrpqnnkvy` | 1 | self | result, writes, calls | 8647 |
| `no_focus_class_name_is` | `wmyhkpjmnt` | 7 | class_name | result | 7979 |
| `clear_status_byte` | `phryvjpjss` | 1 | self | writes | 7983 |
| `gui_copy_indexed_strings` | `phygvzngng` | 6 | self, index, name_at, caption_at, primary_at, secondary_at, images_live, images_primary, images_secondary, images_caption, images_live_last, images_primary_last, images_secondary_last, images_caption_last | writes, calls | 9246 |
| `gui_copy_indexed_string` | `sqwkyxrngm` | 8 | self, index, style_out, table_fonts, table_count0, table_text0, table_style0, table_count_last, table_text_last, table_style_last | result, writes, calls | 9055 |
| `draw_text` | `hzjwynsjjg` | 2 | self, font, x, y, width, height, words, style, table_fonts, fonts_current_font, fonts_base0, fonts_loaded0, fonts_span_a, fonts_extra_a | calls | 8946 |
| `draw_id` | `wtjsynnhzp` | 5 | self, font, x, y, width, height, index, table_fonts, table_count0, table_text0, table_style0, table_count_last, table_text_last, table_style_last, fonts_current_font, fonts_base0, fonts_loaded0, fonts_span_a, fonts_extra_a | calls | 9015 |
| `glyph_extent` | `znqxksyxhq` | 13 | self, font_index, character, fonts_current_font, fonts_base0, fonts_loaded0, fonts_span0, fonts_extra0, fonts_span_a, fonts_extra_a, fonts_base1, fonts_loaded1, fonts_span_b, fonts_extra_b, fonts_base11, fonts_loaded11, fonts_span11, fonts_extra11 | result | 8018 |
| `glyph_span` | `wgrzvqgrtz` | 2 | self, font_index, character, table_fonts, fonts_current_font, fonts_base0, fonts_loaded0, fonts_span_a, fonts_extra_a | result | 8039 |
| `intern_string` | `ssygjtprjx` | 8 | self, words, style, table_methods, table_fonts, table_count0, table_text0, table_style0, table_count1, table_text1, table_style1, table_count_last, table_text_last, table_style_last | result, writes, calls | 8365 |
| `is_key_down` | `tjvwtqktng` | 4 | key | result, calls | 7994 |
| `gui_insert_limited_string` | `rvptntnvrj` | 4 | self, font, source, count, fonts_current_font, fonts_base0, fonts_loaded0, fonts_span_a, fonts_extra_a | result, writes, calls | 8807 |
| `load_from_stream` | `jjsypvjjpz` | 2 | self, stream | result, calls | 8089 |
| `copy_chars` | `gywxnnhzxs` | 2 | self, font, words, count, table_fonts, fonts_current_font, fonts_base0, fonts_loaded0, fonts_span_a, fonts_extra_a | writes, calls | 8915 |
| `measure_text` | `khxqwmwknw` | 2 | self, font, width_at, height_at, words, table_fonts, fonts_current_font, fonts_base0, fonts_loaded0, fonts_span_a, fonts_extra_a | writes, calls | 8977 |
| `measure_id` | `mnrjphmykh` | 6 | self, font, width_at, height_at, index, table_fonts, table_count0, table_text0, table_style0, table_count_last, table_text_last, table_style_last, fonts_current_font, fonts_base0, fonts_loaded0, fonts_span_a, fonts_extra_a | writes, calls | 8842 |
| `copy_string` | `wkqpzqqrsg` | 6 | self, font, index, count, table_fonts, table_count0, table_text0, table_style0, table_count_last, table_text_last, table_style_last, fonts_current_font, fonts_base0, fonts_loaded0, fonts_span_a, fonts_extra_a | result, writes, calls | 8886 |
| `construct` | `yqmgpnpvzn` | 1 | self | result, writes, calls | 8067 |
| `gui_peek_display_message` | `wrqmvzvgrt` | 9 | self, out, watch_seen | result, writes, calls | 8270 |
| `gui_pop_display_message` | `kgyvvxhmpx` | 6 | self, out, watch_seen | result, writes, calls | 8301 |
| `read_string` | `mtnthrnjyq` | 3 | self, stream, table_methods | result, writes, calls | 8535 |
| `destroy` | `yqxrmyjyps` | 1 | self, table_methods, table_fonts, table_count0, table_text0, table_style0, table_count1, table_text1, table_style1, table_count_last, table_text_last, table_style_last | writes, calls | 8687 |
| `release_string` | `qyqptnwsqz` | 7 | self, index, table_count0, table_text0, table_style0, table_count_last, table_text_last, table_style_last | writes, calls | 8450 |
| `gui_replace_text_copies` | `gjgnpmxqhq` | 2 | self, table_methods, table_fonts, table_count0, table_text0, table_style0, table_count1, table_text1, table_style1, table_count_last, table_text_last, table_style_last | writes, calls | 9114 |
| `retain_string` | `yhvnxkntks` | 6 | self, index, table_count0, table_count_last | writes | 9361 |
| `write_to_stream` | `ykprxtknkz` | 4 | self, form, stream_methods, stream_state, stream_buffer, stream_state_at_4, stream_buffer_at_4, adjust_value, box_methods, flush_words_flush | result, calls | 8130 |
| `write_string` | `hnytxjksgq` | 7 | self, stream, index, table_count0, table_text0, table_style0, table_count_last, table_text_last, table_style_last | calls | 8576 |

## `kingdoms-ui-gui` in `gui_services_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `gui_read_frame_id` | `vvxqwyhshr` | 56 | stream, pictures_calls, installed | result, calls | 831 |
| `gui_read_text_id` | `qyxngrznzq` | 4 | stream, text_calls, installed | result, calls | 856 |
| `gui_set_width_and_notify` | `jrtyytsvxj` | 5 | height, installed | calls | 819 |
| `gui_set_top_and_notify` | `hmjtystjxy` | 5 | width, installed | calls | 807 |
| `gui_forward_text_three` | `pppqsrgvwr` | 4 | font, text, last, handler_calls, installed | result, calls | 869 |
| `gui_forward_frame_pair` | `zxwnvzkrgv` | 5 | stream, frame, pictures_calls, installed | calls | 844 |

## `kingdoms-ui-gui` in `item_page_state_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `gui_disable_grid_item` | `jtxxnrsxnr` | 10 | self, key, grid_begin, grid_end, items_first, items_first_state, items_second, items_second_state | writes, calls | 881 |
| `gui_is_disabled` | `mmzytyysxy` | 6 | self, window_state | result | 859 |
| `gui_enable_grid_item` | `vgwjsygpgs` | 10 | self, key, grid_begin, grid_end, items_first, items_first_state, items_second, items_second_state | writes, calls | 872 |
| `gui_has_notify_id` | `tnvwyppnnv` | 10 | self, tab, pages_begin, pages_end | result | 818 |
| `gui_move_dock_outline` | `vkjmwmhkhv` | 11 | self, dx, dy, bar_left, bar_top, bar_width, bar_height | writes, calls | 709 |

## `kingdoms-ui-gui` in `progress_group_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `ToolkitAccess::gui_set_top_and_width` | `mnwrhxqkpt` | 2 | self, width, height, desk_begin, desk_end, slots_slot, window_calls | writes, calls | 3272 |
| `destroy_child_windows` | `qgvyymjhhm` | 6 | self, desktop_windows_begin, desktop_windows_end, desktop_windows_cap, slots_s0, window_calls | writes, calls | 3808 |
| `find_window_by_name` | `pmgkhypzvr` | 15 | self, title, group, desktop_windows_begin, desktop_windows_end, desktop_windows_cap, slots_s0, slots_s1, window_a_calls, window_b_calls | result, calls | 3875 |
| `group_box_child_at_point` | `stnnpnjwqx` | 11 | self, x, y, box_calls, box_children_begin, box_children_end, slots_s0, slots_s1, slots_s2, child_a_calls, child_b_calls | result, calls | 3789 |
| `group_box_class_name_is` | `xtsjpznmgw` | 5 | self, text | result | 3652 |
| `group_box_cycle_focus` | `mhnqwhmzpq` | 10 | self, origin, backwards, box_parent, box_begin, box_end, parent_calls, first_calls, middle_calls, last_calls | result, calls | 3679 |
| `group_box_draw` | `qxtwhxkqvq` | 11 | self, box_calls, box_left, box_top, box_width, box_height, box_brush, box_font, box_state, box_frames, box_texts, frames_a, frames_b, texts_a, texts_b | calls | 3710 |
| `group_box_forward_message` | `nzsgvnmryz` | 3 | self, event, box_parent, parent_calls | calls | 3657 |
| `group_box_hit_test_children` | `xmggrmntyt` | 15 | self, x, y, box_calls, box_children_begin, box_children_end, slots_s0, slots_s1, slots_s2 | result, calls | 3765 |
| `group_box_write` | `ztjgmvhxxr` | 3 | self, out, stream_calls, stream_state, stream_buffer, vt_adjust, bufobj_calls | calls | 3558 |
| `group_box_load` | `qmrxmyxntz` | 1 | self, file | result, calls | 3447 |
| `progress_class_name_is` | `hrsyhprwks` | 3 | self, text, bar_count | result | 3248 |
| `progress_construct` | `xshwgyppzv` | 1 | self | result, writes, calls | 3333 |
| `progress_load` | `hythnzpgxm` | 5 | self, file, stream_number, stream_direction | result, writes, calls | 3407 |
| `progress_state_name` | `gqvykkgtnn` | 7 | self, index, bar_count | result | 3259 |
| `progress_write` | `jzgztqknyk` | 4 | self, out, progress_value, progress_block_after_value, progress_range, progress_reverse, stream_calls, stream_state, stream_buffer, vt_adjust, bufobj_calls, facet_table | writes, calls | 3517 |
| `progress_state_index_for_name` | `qjgjszvktw` | 7 | self, text, bar_count | result | 3253 |
| `property_name` | `vkwjywrhnw` | 16 | index | result | 3325 |
| `raise_window` | `mhvyghwzrq` | 7 | self, window, desktop_windows_begin, desktop_windows_end, desktop_windows_cap, slots_s0, slots_s1, slots_s2 | writes | 3844 |

## `kingdoms-ui-gui` in `slider_list_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `gui_set_slider_range` | `kmznmpxtky` | 8 | self, limit, slider_maximum, slider_value | writes, calls | 441 |
| `gui_list_box_stream_read` | `yqwrpwwwzt` | 4 | self, input, stream_word | result, writes, calls | 599 |
| `Panel::construct` | `nhggxzjhwr` | 1 | self | result, calls | 392 |
| `thumb_limit` | `jsjyzxjjyr` | 4 | self, index, slider_maximum, slider_value | writes | 430 |

## `kingdoms-ui-gui-anim-buttons` in `gui-runtime-13_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `anim_button_handle_release` | `zkzmqnwvwq` | 8 | self, msg_ref, button_calls, button_parent, button_state, button_count, button_sounds, table_contains, parent_calls, ptable_notify, msg_x, msg_y | result, writes, calls | 4540 |
| `anim_button_class_name_is` | `sgqhkvhskv` | 5 | self, sought | result | 4315 |
| `anim_button_press` | `vxwthhghgs` | 5 | self, ignored, button_state_index, button_state_count, button_sound_begin | result, writes, calls | 4447 |
| `bink_anim_button_activate` | `hspryjwknv` | 4 | self, ignored, button_state_index, button_state_count, button_sound_begin | result, writes, calls | 4485 |
| `bink_anim_button_construct` | `jmksnkxgrs` | 1 | self, original, button_hot, button_shown, button_x, button_y, button_width, button_height, source_parent, source_sounds | result, writes, calls | 5837 |
| `active_radio_button_construct` | `xnqmvqgqgn` | 1 | self, original, source_parent, source_frames, source_table, handles_value | result, writes, calls | 5930 |
| `button_base` | `vyzjznwkvs` | 1 | self | result, writes, calls | 5867 |
| `gui_clear_hittable` | `xjwmmrrwyw` | 4 | owner, window, node_hittable, node_children_begin, node_children_end, child_hittable, child_children_begin, child_children_end, kids_first | writes | 4779 |
| `bink_anim_button_destroy` | `nsnqyyzhpn` | 1 | self | writes, calls | 5544 |
| `bink_anim_button_contains_point` | `mgsgpnxkjz` | 11 | self, x, y, button_left, button_top, button_width, button_height, button_hit_left, button_hit_top, button_hit_width, button_hit_height | result | 4291 |
| `anim_button_destroy` | `prxhjshtzq` | 2 | self, button_rows, button_end, button_capacity, button_flags, button_flags_end, button_flags_cap | writes, calls | 5428 |
| `anim_button_enter_hover` | `jywgpmsmnr` | 6 | self, button_state_index, button_state_count, button_sound_begin, button_hovering | writes, calls | 4504 |
| `help_text_static_destroy` | `nyzjnthgjg` | 3 | self, reload | writes, calls, reload | 5167 |
| `group_box_hit_self` | `xxqpnsmymk` | 6 | self, x, y, button_calls, button_enabled | result, calls | 4595 |
| `anim_button_leave_hover` | `tzwqznvpxj` | 5 | self, button_state_index, button_state_count, button_sound_begin, button_hovering | writes, calls | 4522 |
| `message_box_on_notify` | `xvmszpsrzn` | 7 | self, notice, box_close, box_result_call, note_source, control_title | writes, calls | 4713 |
| `group_box_notify_parent` | `ysgysrthtv` | 3 | self, ignored, button_parent, parent_calls | result, calls | 4652 |
| `group_box_notify_parent_secondary` | `hjjwqzshkk` | 2 | self, ignored, button_parent, parent_calls | result, calls | 4659 |
| `panel_release_text` | `nypkwztspy` | 4 | self, flag, panel_lower, panel_lower_size, panel_lower_cap, panel_upper, panel_upper_size, panel_upper_cap, first_share, last_share | result, writes, calls | 5479 |
| `gui_panels_are_open` | `xvzzgxkxhq` | 5 | presence | result, presence | 4274 |
| `anim_progress_bar_class_name_is` | `htgtjhrgwp` | 5 | self, sought | result | 4317 |
| `anim_progress_bar_construct` | `vtsyhmyznt` | 3 | self, source, button_left, button_top, button_width, button_height, child_enabled, child_reverse | result, writes, calls | 5059 |
| `active_radio_button_press` | `pnwwmgzxmz` | 5 | self, ignored, button_state_index, button_state_count, button_sound_begin | result, writes, calls | 4466 |
| `active_radio_button_left_up` | `gpykghrnjj` | 8 | self, message, button_table, button_state, button_count, event_x, event_y, desk_captured, desktop | result, writes, calls | 5578 |
| `help_text_static_refresh` | `snwmmqrrht` | 16 | self, widget_parent, widget_table, owner_table, owner_name, under_name, under_parent, under_state, under_help, desk_hover, game_mode, middle_parent, remaining, reload, desktop, world | calls, remaining, reload | 5641 |
| `group_box_relay_command` | `pwqskyyjxs` | 3 | self, message, button_parent, parent_calls, note_code, note_source, note_value | writes, calls | 4673 |
| `gui_replace_row_ids` | `tnvhgjkytp` | 9 | self, index, original, indexed, param, flag, button_rows, button_end, button_capacity, button_flags, button_flags_end, button_flags_cap, button_count | writes, calls | 5403 |
| `gui_set_cursor_on_children` | `pnjqgrwhgp` | 5 | owner, window, group, cursor, node_hittable, node_children_begin, node_children_end, child_hittable, child_children_begin, child_children_end, kids_first | calls | 4834 |
| `anim_button_set_state_frames` | `kvpnmpyrjx` | 5 | self, title, second, third, frame, button_state_count | result, calls | 5447 |
| `bink_anim_button_show_hot` | `qqvgrjzgww` | 4 | self, button_state_index, button_state_count, button_sound_begin, button_hot, button_shown | writes, calls | 4895 |
| `gui_snapshot_open_panel_count` | `rvyymqhvxg` | 5 | snapshot, current | snapshot, current | 4281 |
| `anim_button_state_index_for_name` | `krgxxrznpk` | 13 | self, sought, button_state_count | result | 4322 |
| `anim_button_state_name` | `qwvnmktgtk` | 13 | self, index, button_state_count | result | 4330 |
| `bink_anim_button_sync_movie` | `mrmjqktrzx` | 11 | self, button_state_index, button_state_count, button_sound_begin, button_hot, button_shown | writes, calls | 4935 |

## `kingdoms-ui-gui-check-box` in `gui-runtime-18_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `check_box_left_double` | `pjysghjzmh` | 1 | box, message, widget_calls, table_press | calls | 641 |
| `check_box_right_double` | `xpygrgkygg` | 2 | box, message, widget_calls, table_forward | calls | 540 |
| `check_box_right_down` | `ypvqwhnnnt` | 1 | box, message, widget_calls, table_press | calls | 666 |
| `check_box_right_up` | `xxjhtwgkwt` | 1 | box, message, widget_calls, table_release | calls | 691 |
| `check_box_set_four_frames` | `svghrvqrzh` | 3 | box, down, checked, clear, up | calls | 472 |

## `kingdoms-ui-gui-controls` in `gui-runtime-09_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `gui_is_checked_up` | `ttqqwkrrpx` | 10 | self, box_state | result | 102 |
| `gui_update_desktop` | `rpmqvpktyh` | 2 | self | calls | 132 |

## `kingdoms-ui-gui-desktop-services` in `gui-runtime-07_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `gui_add_sound_ref` | `qwmhtvhwgx` | 3 | sound | calls | 385 |
| `gui_desktop_window_at` | `nkhntzyzkh` | 3 | x, y | result, calls | 350 |
| `gui_load_font_with_color` | `yzgssxwptm` | 3 | file, color | result, calls | 367 |
| `gui_notify_sound` | `tsmmnqpztr` | 3 | sound | calls | 400 |
| `gui_read_sound_id` | `gsgqwszkkw` | 3 | stream | result, calls | 415 |
| `gui_write_sound_id` | `gjrytrkkqv` | 3 | stream, sound | calls | 431 |

## `kingdoms-ui-gui-gadget-panel` in `gui-runtime-16_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `gui_forward_color_pair` | `rzkrnjxpgp` | 3 | stream, brush, handler_calls, table_write | calls | 1272 |
| `gui_forward_draw` | `qwnzxmvqms` | 3 | first, second, third, fourth, handler_calls, table_draw | calls | 2305 |
| `gui_forward_draw_next` | `qmzrvnqrjg` | 3 | first, second, third, fourth, handler_calls, table_fill | calls | 2306 |
| `gadget_draw` | `mxpwmqzwjr` | 3 | window, gadget_left, gadget_top, gadget_width, gadget_height, gadget_color, gadget_state, gadget_frames, pictures_image | calls | 1852 |
| `gadget_draw` | `mqxkxpwrts` | 1 | window, gadget_left, gadget_top, gadget_width, gadget_height, gadget_visible, gadget_color, gadget_kids_begin, gadget_kids_end, gadget_state, gadget_frames, pictures_image | calls | 1948 |
| `gadget_draw` | `mghrmnjzkx` | 5 | window, child_left, child_top, child_width, child_height, child_visible, child_color, child_parent, child_state, child_frames, parent_visible, parent_parent, grand_visible, pictures_image | calls | 1916 |
| `gui_load_color_stream` | `vvzhtnhmtv` | 3 | stream, handler_calls, table_load | result, calls | 1258 |
| `gui_load_cursor_by_name` | `tmsknygzpq` | 3 | cursor_name, handler_calls, table_load | result, calls | 1294 |
| `gui_load_cursor_stream` | `tzgtwpyqwq` | 3 | stream, handler_calls, table_load | result, calls | 1310 |
| `gui_load_font_stream` | `swnnhywgpw` | 3 | stream, handler_calls, table_load | result, calls | 1244 |
| `panel_draw` | `tmkhttymht` | 3 | window, panel_left, panel_top, panel_width, panel_height, panel_color, panel_state, panel_frames, pictures_image | calls | 1873 |
| `panel_draw` | `wyzkvsvtxr` | 5 | window, child_left, child_top, child_width, child_height, child_visible, child_color, child_parent, child_state, child_frames, parent_visible, parent_parent, grand_visible, pictures_image | calls | 1928 |
| `panel_load_from_stream` | `tnxwkswsns` | 2 | panel, stream | result, calls | 2121 |
| `gui_read_anchor_keys` | `mqkrkthpqk` | 4 | record, section, layer_anchor_x, layer_anchor_y, layer_color, layer_characters, layer_length, layer_capacity | writes, calls | 1387 |
| `gui_read_delay_and_layer` | `wyysytmsqj` | 2 | list, document, list_store_head, list_store_count, list_store_delay | writes, calls | 1524 |
| `slider_construct` | `yttyvxkyyw` | 1 | slider, store_maximum, store_value, store_step, store_track_start, store_track_end, store_repeat_count, store_repeat_delay | result, writes, calls | 2016 |

## `kingdoms-ui-gui-grid-page` in `gui-runtime-23_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `gui_append_named_frames` | `ynwxknpxmz` | 4 | grid, cell_name, path_a, path_b, extra, box_cells_begin, box_cells_end, box_cells_cap | writes, calls | 3247 |
| `gui_append_grid_node` | `qsggzjvgvh` | 6 | grid, cell_name, path_a, path_b, box_cells_begin, box_cells_end, box_cells_cap | writes, calls | 3199 |
| `gui_append_page_pair` | `qqmzyphwvt` | 6 | page, first, second, control_pages_begin, control_pages_end, control_pages_cap, existing_page_id | writes, calls | 3681 |
| `iwnd_begin_drag` | `spyqqrtzsg` | 3 | self, msg_ref, frame_calls, frame_dragging, frame_anchor_x, frame_anchor_y, table_contains, msg_x, msg_y | result, writes, calls | 4158 |
| `page_control_cycle_focus` | `qghqrqjzvg` | 9 | page, child, flag, control_parent, control_children_begin, control_children_end, child_a_calls, child_b_calls, parent_obj_calls, methods_focus | result, calls | 3787 |
| `dock_bar_write_to_stream` | `rgvvgggyyq` | 2 | bar, stream, dock_spare_lead, dock_place_sent, dock_place_stored, dock_draw_frame, dock_rect_left, dock_rect_top, dock_rect_width, dock_rect_height, dock_spare_first, dock_spare_second, dock_spare_third, dock_spare_fourth, dock_point_x, dock_point_y, dock_child_gap, source_calls, source_state, source_shifted_state, source_buffer, source_shifted_buffer, adjust_adjustment, buf_calls, bufcalls_position | result, calls | 3483 |
| `dock_bar_middle_down` | `yvrjsgmkkx` | 2 | self, msg_ref, dock_calls, table_slot | result, calls | 3580 |
| `dock_bar_middle_up` | `tghzgprxjn` | 2 | self, msg_ref, dock_calls, table_slot | result, calls | 3582 |
| `dock_bar_right_down` | `kxxywsvmnk` | 2 | self, msg_ref, dock_calls, table_slot | result, calls | 3576 |
| `dock_bar_right_up` | `kznhhsqyxh` | 2 | self, msg_ref, dock_calls, table_slot | result, calls | 3578 |
| `iwnd_drag` | `zppsspxygy` | 6 | self, msg_ref, frame_left, frame_top, frame_width, frame_height, frame_minimized, frame_dragging, frame_anchor_x, frame_anchor_y, msg_x, msg_y | result, writes, calls | 4205 |
| `grid_box_class_name_is` | `jzshyjrsxp` | 6 | class_name | result | 3335 |
| `grid_box_load_from_stream` | `tyxpkhytqh` | 2 | grid, stream, box_cells_begin, box_cells_end, box_cells_cap | result, writes, calls | 3436 |
| `grid_box_write_to_stream` | `tvjxypmjxk` | 3 | grid, stream, box_cell_width, box_cell_height, box_cells_begin, box_cells_end, box_row_count, box_column_count, box_cell_spare, box_frame, box_sound_first, box_sound_second, box_sound_third, node_name, node_value, node_later_frame, node_second, node_first, source_calls, source_state, source_shifted_state, source_buffer, source_shifted_buffer, adjust_adjustment, buf_calls, bufcalls_position | result, calls | 3355 |
| `gui_contains_object` | `vjtxgpxhxy` | 6 | control, object, page_pages_begin, page_pages_end, pair0_page_id, pair1_page_id | result | 3659 |
| `gui_init_blank_mainframe` | `zrmjzsjmsm` | 2 | record | result, writes | 4283 |
| `iwnd_handle_enter` | `svwyxwwytn` | 5 | self, msg_ref, frame_minimized, msg_key | result, calls | 4245 |
| `iwindow_load_from_stream` | `vqrpzwqmmy` | 1 | window, stream | result, writes, calls | 3977 |
| `iwnd_class_name_is` | `strmgqvvgv` | 6 | class_name | result | 3337 |
| `iwnd_cycle_focus` | `vpvgggqmqj` | 6 | self, from, flag, frame_shown, frame_focusable, frame_parent, frame_children_begin, frame_children_end, frame_minimized, kid_a_calls, kid_b_calls, parent_obj_calls, table_focus | result, calls | 4087 |
| `iwnd_load_from_stream` | `svspwrphnq` | 1 | window, stream | result, writes, calls | 4007 |
| `iwnd_minimize` | `hzjhjvmmjq` | 5 | self, note_ref, frame_minimized, source_name, note_code, note_source | calls | 4127 |
| `iwnd_write_to_stream` | `krtnktwtwp` | 2 | window, stream, wnd_dragging, wnd_anchor_x, wnd_anchor_y, source_calls, source_state, source_shifted_state, source_buffer, source_shifted_buffer, adjust_adjustment, buf_calls, bufcalls_position | result, calls | 4037 |
| `page_control_class_name_is` | `rxtprnjwht` | 6 | class_name | result | 3336 |
| `page_control_construct` | `kwqwmxyvpv` | 2 | page | result, writes, calls | 3590 |
| `page_control_destroy` | `ksxyrwsnvk` | 2 | page, control_current_page, control_pages_begin, control_pages_end, control_pages_cap | result, writes, calls | 3619 |
| `page_control_load_from_stream` | `jzztzhswnq` | 2 | page, stream, control_children_begin, control_pages_begin, control_pages_end, control_pages_cap | result, writes, calls | 3829 |
| `page_control_select_notified_page` | `yxnrwnssms` | 5 | self, note_ref, control_parent, control_current_page, control_pages_begin, control_pages_end, pair_page, pair_tab, page_a_shown, page_b_shown, note_code, note_source, parent_obj_calls, table_notify | writes, calls | 3752 |
| `page_control_write_to_stream` | `knztjhwtny` | 4 | page, stream, control_children_begin, control_children_end, control_current_page, control_pages_begin, control_pages_end, source_calls, source_state, source_shifted_state, source_buffer, source_shifted_buffer, adjust_adjustment, buf_calls, bufcalls_position, pair_page, pair_tab | result, writes, calls | 3888 |
| `gui_release_named_frame` | `yshssqykzj` | 4 | grid, wanted, box_cells_begin, box_cells_end, node_name | unchanged records | 3297 |
| `gui_remove_page` | `rvwtggnnxx` | 4 | page, object, control_pages_begin, control_pages_end, pair_page_id | unchanged records | 3721 |
| `gui_replace_page_child_id` | `hqxzkqwtqv` | 6 | grid, index, sound_name, box_children_begin, box_children_end, box_sound_first, box_sound_second, box_sound_third | writes, calls | 3157 |
| `gui_replace_frame_id` | `rpkrjkkmjv` | 5 | grid, first, second, box_frame | writes, calls | 3116 |

## `kingdoms-ui-gui-list-edit` in `gui-runtime-17_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `single_edit_caret_colour` | `hrqgvvrqrv` | 3 | self, edit_colour | result | 2427 |
| `gui_draw_inset_centered` | `nvmqshhgyn` | 12 | self, edit_left, edit_top, edit_width, edit_content, edit_font, edit_colour, edit_band, edit_inset | calls | 2719 |
| `single_edit_class_name_is` | `pxpsrhtphs` | 5 | self, query, edit_count | result | 2390 |
| `single_edit_state_index_for_name` | `vqqzgtngpn` | 7 | self, query, edit_count | result | 2395 |
| `gui_dispatch_edit_key` | `hjnvwjvrjz` | 17 | self, msg_ref, edit_calls, edit_selection_start, edit_selection_end, edit_notifies_typing, edit_enabled, edit_state, table_changed, table_takes, msg_code, msg_key | result, calls | 2671 |
| `single_edit_state_name` | `tpsjtzsykg` | 6 | self, index, edit_count, first, second | result | 2402 |
| `gui_first_child_hit` | `wnktqhsgjp` | 15 | self, x, y, list_calls, list_begin, list_end, list_enabled, list_parent, list_vt_accept, kids_first, kids_second, child0_calls, child1_calls, child_vt_hit, parent_enabled | result, writes, calls | 2518 |
| `single_edit_focus_byte` | `qnynzkyrkh` | 4 | self, eax, edit_active | result | 2418 |
| `list_box_on_key` | `xtszptkrmr` | 24 | self, note, list_calls, list_count, list_top, list_selection, list_page, list_parent, list_vt_choose, message_kind, message_key, parent_calls, parent_vt_handle | result, writes, calls | 2598 |
| `gui_write_widget_type_and_fields` | `zphtxzgnkh` | 4 | self, out, widget_count, widget_top, widget_selection, widget_page, widget_brush, stream_calls, stream_state, stream_buffer, held_vt, slot_put | calls | 2938 |
| `gui_select_list_index` | `mhtyzkhqpq` | 17 | self, index, list_count, list_top, list_selection, list_page | writes, calls | 2436 |
| `gui_write_widget_fields` | `wjsmyqsvyz` | 3 | self, out, widget_a, widget_b, widget_c, widget_d, widget_e, stream_calls, stream_state, stream_buffer, held_vt, slot_put | calls | 2912 |
| `gui_write_stream_type_tag` | `pqswynnhrp` | 3 | self, out, stream_calls, stream_state, stream_buffer, held_vt, slot_put | calls | 2893 |

## `kingdoms-ui-gui-popup` in `gui-runtime-04_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `advance_moving_lines` | `xhgknrxhmt` | 3 | self, elapsed, display_enabled, display_head, nodes_head_next, nodes_head_line, nodes_one_next, nodes_one_line, line_mode, line_remaining, line_delay, line_x, line_y, line_step_x, line_step_y | writes | 2280 |
| `draw_moving_lines` | `ptwrykvxpp` | 4 | self, elapsed, display_enabled, display_first, display_second, display_third, display_head, nodes_head_next, nodes_head_line, nodes_one_next, nodes_one_line, line_mode, line_remaining, line_delay, line_x, line_y, line_step_x, line_step_y, controls_calls0, controls_width0, controls_calls1, controls_width1, controls_calls2, controls_width2, table_draw | writes, calls | 2302 |
| `gui_load_chat_line` | `wzzgpqrpwy` | 5 | self, text, x, y, width, forward, timed, renderer_calls, rtable_property, rtable_surface | result, writes, calls | 2566 |
| `gui_disable_pane_whisper_icon` | `mhhttnwvgx` | 2 | self, pane_control, control_state, control_states | writes | 2480 |
| `draw_registration_console` | `zgmqmjvpsy` | 2 | self, console_child, console_brush, control_calls, control_enabled, table_draw | writes, calls | 2452 |
| `draw_update_console` | `jkgnxyxwsg` | 2 | self, console_child, console_brush, control_calls, control_enabled, table_draw | writes, calls | 2462 |

## `kingdoms-ui-gui-room-lists` in `gui-runtime-12_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `gui_add_slider_child` | `hnjwvstjwn` | 4 | label, list, parent_calls, parent_left, parent_top, parent_width, parent_limit, parent_count, parent_calls_range, slider_calls, slider_calls_bind | writes, calls | 907 |
| `dialog_class_name_is` | `gpnwjwwjvz` | 8 | class_name | result | 1062 |
| `gui_load_battle_list` | `ytvzkksghp` | 1 | self, source, window_calls, slots_load | calls | 881 |
| `gui_load_chat_room_list` | `rnnjwsmxkm` | 1 | self, source, window_calls, slots_load | calls | 865 |
| `gui_load_locator_list` | `xstmqznwts` | 1 | self, source, window_calls, slots_load | calls | 890 |
| `write_control_stream` | `mmvvjtktxx` | 1 | out, source, stream_calls, stream_calls_adjust, origin_calls, origin_calls_write_record, origin_calls_type_code | result, calls | 855 |

## `kingdoms-ui-gui-runtime-14` in `gui-runtime-14_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `window_child_at` | `typxqpphgt` | 7 | root, x, y, windows_begin, windows_end, windows_branch, windows_branch_end, windows_calls0, windows_calls1, windows_calls2, windows_calls3, windows_parent1, windows_parent2, windows_parent3, windows_enabled0, windows_enabled1, windows_enabled2, windows_enabled3 | result, calls | 4571 |
| `gui_clamp_widget_in_parent` | `qrhpkyrghr` | 6 | root, x, y, windows_begin, windows_end, windows_parent, windows_child_parent, desk_width, desk_height, desktop | writes | 4577 |
| `gui_clear_brush` | `mgxqhjkqhs` | 4 | window_ref, window_brush | writes, calls | 5478 |
| `window_named` | `gzmtkskxhr` | 8 | root, query, kind, windows_begin, windows_end, windows_branch, windows_branch_end, windows_calls0, windows_calls1, windows_calls2, windows_calls3, windows_first, windows_last, windows_inner | result, calls | 4574 |
| `gui_find_id_for_name` | `hxygykmmjv` | 14 | query_ref, catalog_begin, catalog_end, pairs_id0, pairs_name0, pairs_id1, pairs_name1, pairs_id2, pairs_name2, pairs_id3, pairs_name3, catalog_global | result | 5449 |
| `window_focus_target` | `pstpxxhsrj` | 6 | window_ref, from_ref, backwards, window_calls, window_hittable, window_parent, parent_calls, hooks_focus | result, calls | 3090 |
| `window_key_down` | `skhggwwnqt` | 11 | window_ref, message_ref, window_calls, window_parent, parent_calls, self_vt_focus, parent_vt_focus, parent_vt_key, message_code | result, calls | 3130 |
| `window_hit` | `rkxpyqxxyn` | 8 | root, x, y, windows_begin, windows_end, windows_branch, windows_branch_end, windows_calls0, windows_calls1, windows_calls2, windows_calls3, windows_parent1, windows_parent2, windows_parent3, windows_enabled0, windows_enabled1, windows_enabled2, windows_enabled3 | result, calls | 4568 |
| `window_load_from_stream` | `grpvngpmpt` | 5 | window_ref, stream_ref, window_left, window_top, window_width, window_height, window_enabled, window_hittable, window_active, window_close, window_brush, window_cursor, window_font, window_name, window_parent, window_state_index, window_state_count, window_frame_begin, window_frame_end, window_frame_cap, window_text_begin, window_text_end, window_text_cap, window_sound_begin, window_sound_end, window_sound_cap, window_help, window_kids, window_kids_end, window_kids_cap | result, writes, calls | 5847 |
| `window_raise` | `pjyvyynzys` | 5 | window_ref, child_parent, parent_calls, parent_begin, parent_end, parent_cap, hooks_raise, kids_k0, kids_k1, kids_k2, kids_k3 | writes, calls | 3209 |
| `gui_set_named_state_frame` | `zxmjjzwjxv` | 9 | window_ref, name_ref, text_ref, extra, window_calls, window_count, window_begin, hooks_state | writes, calls | 5590 |
| `gui_set_named_state_text` | `nnjhyxsvkh` | 8 | window_ref, name_ref, text_ref, extra, window_calls, window_count, window_begin, hooks_state | writes, calls | 5634 |
| `gui_set_state_sample` | `njhsrtprys` | 9 | window_ref, index, sample_ref, window_state_count, window_sound_begin, sounds_s0, sounds_s1 | writes, calls | 5563 |
| `gui_set_widget_cursor` | `grnspzhxny` | 6 | window_ref, first_ref, second_ref, window_cursor | writes, calls | 5492 |
| `gui_set_widget_font` | `jrpgvwpwyk` | 4 | window_ref, first_ref, second_ref, window_font | writes, calls | 5520 |
| `gui_set_widget_text` | `wqmvsqknnh` | 7 | window_ref, text_ref, window_help | writes, calls | 5541 |
| `gui_sum_flagged_links` | `zxksqkxppw` | 14 | unit_ref, id, unit_plain, unit_flagged, a_parameter, a_amount, a_marks, a_next, b_parameter, b_amount, b_marks, b_next, c_parameter, c_amount, c_marks, c_next | result | 5412 |
| `gui_set_state_text` | `kxmmvypmmw` | 7 | self, state, text, style, window_count, window_begin | writes, calls | 5382 |
| `window_class_name_is` | `rgywyhjtjs` | 6 | asked | result | 4562 |
| `gui_set_brush` | `ymqjgktxmr` | 4 | self, red, green, blue, alpha, window_brush | writes, calls | 5348 |
| `util_set_handle_ref` | `pwpjkmvmnp` | 6 | self, font, window_font | writes, calls | 5364 |
| `util_set_active_child` | `smksryqqkk` | 9 | self, parent, window_font, window_parent, old_font, old_begin, old_end, old_cap, next_font, next_begin, next_end, next_cap | writes, calls | 5308 |

## `kingdoms-ui-gui-runtime-22` in `gui-runtime-22_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `dock_bar_class_name_is` | `sxrjtyvjpg` | 4 | asked | result | 4087 |
| `edit_box_on_key` | `twmyzpmxjh` | 18 | self, event, box_parent, box_length, box_caret, note_key | result, writes, calls | 4325 |
| `edit_box_set_text` | `xsptgyvjpr` | 4 | self, source, box_width, box_text, box_length, box_caret, box_inset | writes, calls | 4258 |
| `edit_box_construct` | `qzwqsnpvtw` | 2 | self | result, writes, calls | 3439 |
| `edit_box_destroy` | `nwsstmvjrr` | 2 | self, storage_text | writes, calls | 3478 |
| `edit_box_load_from_stream` | `yhpyqvjxkq` | 2 | self, out | result, writes, calls | 3556 |
| `edit_box_on_key` | `xpryhjjpjn` | 4 | self, event, box_parent, box_length, box_caret, note_key, owner_table, table_key, table_focus | result, calls | 4351 |
| `edit_box_set_text` | `yynzmrpqvz` | 1 | self, source, box_width, box_text, box_length, box_caret, box_inset | writes, calls | 4298 |
| `edit_box_write_to_stream` | `vxjtxypxnw` | 2 | self, out, box_text, box_limit_index, box_moving_index, box_pixel_measure, box_inset, stream_calls, stream_state, stream_buffer, head_adjust, held_vt, slot_put | calls | 3778 |
| `sbutton_left_double` | `ywrknzyzps` | 2 | self, event, object_table, table_slot | result, calls | 4120 |
| `grid_box_create` | `vyvjxxxjtq` | 3 | ecx | result, writes, calls | 3338 |
| `page_control_create` | `sqrshmntpt` | 3 | ecx | result, writes, calls | 3359 |
| `sbutton_construct` | `yszyxsjvyk` | 1 | self | result, writes, calls | 3379 |
| `sbutton_load_from_stream` | `ysytnyzhtx` | 2 | self, out | result, calls | 3509 |
| `sbutton_write_to_stream` | `hsnwwrvwsy` | 8 | self, out, stream_calls, stream_state, stream_buffer, stream_state_at_8, stream_buffer_at_44, head_adjust, held_vt, slot_put | calls | 3700 |
| `sbutton_track_pointer` | `qsvygpwhrx` | 5 | self, event, button_table, button_parent, button_state, button_count, note_x, note_y, note_buttons, table_contains, table_notify, owner_table | result, writes, calls | 4208 |
| `sbutton_track_pointer` | `vypxthnryr` | 4 | self, event, button_parent, button_state, button_count, note_x, note_y, note_buttons | result, calls | 4167 |
| `sbutton_handle_release` | `qgrvtvhszk` | 4 | self, event, button_parent, button_state, button_count | result, writes, calls | 4133 |
| `single_edit_create` | `rwymmytzrp` | 3 | ecx | result, writes, calls | 3313 |
| `stage_button_construct` | `spykxzgvkx` | 1 | self | result, writes, calls | 3410 |
| `stage_button_left_double` | `wnswtmkgns` | 2 | self, event, object_table, table_slot | result, calls | 4122 |
| `stage_button_load_state` | `qxynyrjmjq` | 3 | self, out | result, writes, calls | 3529 |
| `stage_button_right_double` | `hvghwxpqkq` | 2 | self, event, object_table, table_slot | result, calls | 4128 |
| `stage_button_right_down` | `qkxwwhknwt` | 2 | self, event, object_table, table_slot | result, calls | 4124 |
| `stage_button_right_up` | `ntxxrhyzxy` | 2 | self, event, object_table, table_slot | result, calls | 4126 |
| `stage_button_save_state` | `xjwskwprvn` | 3 | self, out, button_latched_state, button_latched_text, stream_calls, stream_state, stream_buffer, head_adjust, held_vt, slot_put | calls | 3738 |
| `edit_box_state_index_for_name` | `vwvwxhmxjt` | 11 | self, label, box_state_count | result | 3634 |
| `edit_box_state_name` | `knmnksrvjy` | 8 | self, index, box_state_count | result | 3668 |
| `window_create` | `gmvzwxznjw` | 4 | ecx | result, writes, calls | 3288 |

## `kingdoms-ui-gui-runtime-24` in `gui-runtime-24_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `gui_edit_state_word` | `jgwzphhrgj` | 5 | object, window_state_index, window_rows | result | 541 |
| `kingdoms_ui_destroy` | `wvyhqmzkkt` | 2 | interface, host_cursor_handle, host_font_handle, host_children, host_surface, host_image, host_font, host_text, host_input, host_cursor, host_sound, host_brush, host_graphics, font_methods, cursor_methods, text_methods, image_methods, input_methods, brush_methods, sound_methods, graphics_methods, surface_methods | writes, calls | 494 |
| `gui_label_activity_level` | `xvvyknxvtq` | 11 | object, level, divisor, region, marker_frames, marker_dividend, frames_count | result, calls | 371 |
| `gui_load_console_static` | `knxwhyqrjg` | 1 | object, prototype, window_methods | calls | 567 |

## `kingdoms-ui-gui-ticker` in `gui-runtime-02_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `click_text_ticker` | `grvqttgtqp` | 11 | self, unused, ticker_n, ticker_m, ticker_kind, ticker_speed, ticker_time, thread_seed, line_owners | result, writes, calls | 3128 |
| `draw_text_ticker` | `krnsmmyvpq` | 4 | self, ticker_kind, ticker_text, ticker_back, ticker_corners, ticker_enabled | result, calls | 3113 |
| `queue_ticker_line` | `rjqrwxqqhq` | 9 | self, mode, input, ticker_n, thread_seed, message_word0, message_word1, line_owners | result, writes, calls | 3129 |
| `save_ticker_announcement` | `grmktqvgsp` | 8 | mode, input, ticker_n, thread_seed, message_word0, message_word1, line_owners, global0_kind, global0_length, global1_kind | result, writes, calls, total | 3130 |
| `gui_layout_text_line` | `qnzjpzvgmx` | 50 | self, ticker_width, ticker_n, ticker_m, ticker_kind, ticker_speed, ticker_time, ticker_style, ticker_length, ticker_capacity, ticker_w, ticker_h, ticker_x, ticker_y, ticker_sound, ticker_alert, ticker_hold, ticker_enabled, thread_seed, line_owners, queue0_kind, queue0_style, global0_kind, global1_kind | writes, calls, plays | 3131 |
| `gui_layout_text_line` | `hssjkrqkyt` | 6 | self, ticker_width, ticker_n, ticker_m, ticker_kind, ticker_speed, ticker_time, ticker_style, ticker_length, ticker_capacity, ticker_w, ticker_h, ticker_x, ticker_y, ticker_sound, ticker_alert, ticker_hold, ticker_enabled, thread_seed, line_owners, queue0_kind, queue0_style, global0_kind, global1_kind | writes, calls, plays | 3132 |
| `gui_layout_text_line` | `zyzxkntkzp` | 4 | self, ticker_width, ticker_n, ticker_m, ticker_kind, ticker_speed, ticker_time, ticker_style, ticker_length, ticker_capacity, ticker_w, ticker_h, ticker_x, ticker_y, ticker_sound, ticker_alert, ticker_hold, ticker_enabled, thread_seed, line_owners, queue0_kind, queue0_style, global0_kind, global1_kind | writes, calls, plays | 3133 |
| `destroy_text_ticker` | `njvzzyxrhm` | 2 | self, ticker_back, ticker_corners, ticker_sound, ticker_alert | calls | 3114 |

## `kingdoms-ui-gui-toolkit-access` in `toolkit_access_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `anim_button_release` | `qzvrngyntn` | 5 | self, msg_ref, button_calls, button_parent, button_state, button_count, button_sounds, table_contains, parent_calls, ptable_notify, msg_x, msg_y | result, writes, calls | 2397 |
| `button_release` | `kkzqmvkywx` | 3 | self, msg_ref, button_calls, button_parent, button_state, button_count, button_sounds, table_contains, parent_calls, ptable_notify, msg_x, msg_y | result, writes, calls | 2404 |
| `check_box_right_up` | `xxjhtwgkwt` | 1 | box, message, widget_calls, table_release | calls | 2948 |
| `desktop_destroy_owned` | `tvkwsssmtp` | 4 | self, desk_begin, desk_end, wa_table, wa_owned, wb_table, wb_owned, wc_table, wc_owned, table_destroy_slot | writes, calls | 2898 |
| `desktop_route` | `rzknygsqmm` | 5 | self, message, desk_focus, desk_capture, desk_hover, msg_code, msg_key, msg_x, msg_y, wa_table, wb_table, table_focus_slot, table_enter_slot, table_leave_slot | result, writes, calls | 2782 |
| `desktop_set_focus` | `jwqynktzjj` | 5 | self, window, desk_focus, desk_capture, desk_hover | writes, calls | 2865 |
| `dialog_class_name` | `gpnwjwwjvz` | 8 | class_name | result | 2974 |
| `dialog_click` | `vgyymwhrww` | 2 | self, msg_ref, dialog_calls, table_contains, msg_x, msg_y | result, calls | 2749 |
| `dialog_focus_target` | `ngtqknjrvy` | 6 | self, from, backwards, dialog_calls, dialog_enabled, dialog_hittable, dialog_parent, dialog_children_begin, dialog_children_end, a_calls, b_calls, c_calls, parent_calls, parent_enabled, atable_focus, btable_focus, ctable_focus, ptable_focus | result, calls | 2711 |
| `draw_background` | `xpmhwtnpqp` | 4 | self, window_visible, window_brush, window_count, window_images, window_parent, frames_id, parent_visible | result, calls | 2296 |
| `edit_box_caption` | `qhpqkmvvyw` | 4 | self, text, box_width, box_text, box_length, box_caret, box_inset | writes, calls | 2614 |
| `edit_box_key` | `nxjktthvwq` | 6 | self, msg_ref, box_width, box_text, box_length, box_caret, box_inset, msg_code, msg_key | result, calls | 3358 |
| `frame_drag` | `wtqqnshwps` | 3 | self, msg_ref, frame_calls, frame_dragging, frame_anchor_x, frame_anchor_y, table_contains, msg_x, msg_y | result, writes, calls | 3290 |
| `frame_minimize` | `mwzyqxhgsy` | 2 | self, frame_left, frame_top, frame_width, frame_height, frame_state, frame_count, frame_filled | writes, calls | 3282 |
| `frame_release` | `hqmpptjxpj` | 2 | self, frame_dragging, frame_anchor_x | result, writes, calls | 2988 |
| `frame_restore` | `qgrqstzgws` | 2 | self, frame_left, frame_top, frame_width, frame_height, frame_state, frame_count, frame_filled | writes, calls | 3285 |
| `key_down` | `hgmprsvqmz` | 6 | self, event, box_state, box_states, box_maximum, box_value, box_step, box_press, box_count, box_delay, msg_code, msg_key, msg_x, msg_y, msg_buttons | result, calls | 2479 |
| `page_for` | `vjwqyynhnr` | 6 | self, tab, pages_begin, pages_end | result | 3334 |
| `panel_focus` | `vtgxyzvkpm` | 3 | self, from, backwards, panel_begin, panel_end, first_table, second_table, third_table, table_focus_slot | result, calls | 3015 |
| `select_page` | `rgrkgggpnz` | 3 | self, new_page, pages_selected, first_visible, second_visible | writes | 3056 |
| `select_state` | `kgywmwtxhv` | 6 | self, index, window_current, window_count | writes | 2217 |
| `shown` | `kvyktyxxzm` | 8 | self, window_visible, window_parent, parent_visible, parent_parent, root_visible | result | 2236 |
| `single_edit_key` | `wwppzvkxqr` | 12 | self, msg_ref, edit_calls, edit_selection_start, edit_selection_end, edit_notifies_typing, table_changed, table_takes, msg_code, msg_key | result, calls | 2524 |
| `single_edit_takes` | `mxrzxgrkmz` | 5 | self, key | result | 2520 |
| `slider_construct` | `yttyvxkyyw` | 1 | slider, store_maximum, store_value, store_step, store_track_start, store_track_end, store_repeat_count, store_repeat_delay | result, writes, calls | 2415 |
| `state_text` | `ythrqysjkm` | 6 | self, state, text, style, window_count, window_texts | writes, calls | 2258 |
| `window_default_key` | `rkjnmtsmzw` | 3 | self, msg_ref, window_calls, window_parent, parent_calls, table_focus, table_key_down, msg_code, msg_key | result, calls | 2681 |
| `window_dispatch` | `xypqzshzgs` | 22 | self, event, window_table, message_code, ops_draw, ops_reserved_2, ops_reserved_3, ops_focus_gained, ops_focus_lost, ops_key_down, ops_key_up, ops_mouse_move, ops_left_down, ops_left_up, ops_left_double, ops_right_down, ops_right_up, ops_right_double, ops_middle_down, ops_middle_up, ops_middle_double, ops_wheel | result, calls | 3203 |
| `desktop_capture` | `tvwvjzrpvy` | 3 | Desktop and target or null | capture slot or unchanged marker | 3814 |
| `desktop_focus` | `qkpxsmhmmz` | 3 | Desktop and target or null | resulting focus and dispatch | 4223 |
| `desktop_pulse` | `mmgtwmsynr` | 1 | Two windows separated by a gap | pulse order and targets | 4288 |
| `desktop_tick` | `rqhkhttxzh` | 1 | Two windows separated by a gap | tick order and targets | 4287 |
| `edit_box_label` | `srgsggtkmt` | 6 | Exact, mismatched or null text | class match | 4193 |
| `gui_desktop_captured_window` | `nkjywvvvwy` | 2 | Distinct focus, capture and hover | captured window or null, intact record | 3807 |
| `gui_desktop_height` | `ykvszrskgm` | 2 | Desktop present or absent | height and intact record | 3805 |
| `gui_desktop_hover_window` | `tzpqmmrmqn` | 2 | Distinct focus, capture and hover | hovered window or null, intact record | 3809 |
| `gui_desktop_release_capture` | `wwgvsqjthj` | 2 | Desktop present or absent | complete record after release | 3811 |
| `gui_desktop_width` | `yxkhkkqkpj` | 2 | Desktop present or absent | width and intact record | 3803 |
| `index_read` | `jznhjrqymp` | 3 | Maximum and current value | signed index | 4167 |
| `iwindow_label` | `mzkqvztnnq` | 6 | Exact, mismatched or null text | class match | 4194 |
| `listbox_name` | `twzvjrhrmw` | 6 | Exact, mismatched or null text | class match | 4191 |
| `panel_label` | `gymqvhqqnw` | 6 | Exact, mismatched or null text | class match | 4192 |
| `pressed` | `trphghvxzq` | 6 | Signed state | pressed flag | 4173 |
| `scroll_class` | `nkkpppyxwn` | 5 | Exact, mismatched or null text | class match | 4195 |
| `send_notice` | `qvrhyjpmvh` | 2 | Parent or null | receiver, notification fields and count | 4202 |
| `slider_name` | `gmvywxkpzn` | 6 | Exact, mismatched or null text | class match | 4190 |

## `kingdoms-ui-gui-widgets` in `gui-runtime-01_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `draw_house_console` | `svwysnvrhw` | 32 | object, console_overlay, console_brush | result, calls | 1341 |
| `destroy_message_box` | `hsgjkhmgnr` | 5 | object, box_draw_flag_on_close | writes, calls | 1276 |
| `update_page_scroll` | `vpmkxtwmkh` | 28 | object, content, view_slider_link, view_visible_height | writes, calls | 1531 |
| `update_panel_scroll` | `mtzwjzhmjm` | 28 | object, content, view_slider_link, view_visible_height | writes, calls | 1539 |

## `kingdoms-ui-gui-window` in `gui-runtime-06_test.cpp`

| Routine or case group | Set | Cases | Input fields | Observations | Use |
| --- | --- | ---: | --- | --- | ---: |
| `background` | `ttvpqjmrhq` | 4 | self, window_visible, window_brush, window_count, window_images, frames_id | result, calls | 2674 |
| `clear_flag` | `rsypstxnnr` | 1 | self, ui_handler, draw_flag | writes | 2580 |
| `close_owned` | `vtjmrzmrtk` | 2 | self, window_begin, window_end, slots_first, child_table, child_close | calls | 2767 |
| `gui_has_descendant` | `sjrpwxwrhr` | 9 | self, target, window_begin, window_end, branch_begin, branch_end | result | 671 |
| `util_destroy_node` | `wjnzsysjgn` | 6 | window, parent and child slots, desktop holds | writes, calls | 1404 |
| `Window::destroy` | `xpjnvhwkpx` | 4 | window, rows, handles, name and children | writes, calls | 1738 |
| `detach` | `ynvpwwzqgg` | 1 | self, window_table | calls | 2892 |
| `Dialog::construct` | `rwvnztkzjt` | 1 | self, window_count | result, writes, calls | 640 |
| `dispatch` | `hpwstmjqsx` | 5 | self, event, window_table, message_code | result, calls | 2832 |
| `draw_children` | `rmvrwqxzkm` | 1 | self, window_table, window_begin, window_end, child_table, sibling_table | calls | 2756 |
| `equal` | `mpphpgwxqm` | 12 | left, right | result | 2238 |
| `gui_set_slot_string` | `nhkvmyrjhm` | 9 | self, index, path, option, window_count, window_frames | writes, calls | 766 |
| `height` | `rnkjkgrjtn` | 2 | self, high, window_table | writes, calls | 2422 |
| `image` | `vjnhvhtwnv` | 4 | self, index, handle, window_count, window_begin | writes, calls | 2603 |
| `gui_copy_image_info` | `zxzzspzggm` | 2 | self, index, file, label, tag, kind, ui_images | writes, calls | 587 |
| `initialize` | `zxgjwwrnjv` | 1 | self | result, writes, calls | 2921 |
| `gui_is_hit_or_manager` | `qhqskkxsgy` | 5 | self, event, window_table, window_cursor, message_x, message_y | result, calls | 724 |
| `move` | `wxjhzkykxs` | 6 | self, dx, dy, window_parent | writes, calls | 2496 |
| `named` | `ntzgwyxmwz` | 12 | self, right, window_label | result | 2247 |
| `plain_draw` | `jphyxpnjjy` | 1 | — | result | 2827 |
| `pulse` | `khptnjwttx` | 1 | self, window_table, window_begin, window_end, child_table, sibling_table | calls | 2857 |
| `rect` | `rnvjsvyqps` | 2 | self, bounds, window_table | writes, calls | 2429 |
| `release` | `wzstygmnrj` | 1 | self, window_color, window_font, window_help | writes, calls | 2984 |
| `rename` | `zzwmnsxzhj` | 3 | self, label, window_label | writes, calls | 2264 |
| `resize` | `yytkrpsmwn` | 3 | self, count, window_count | writes, calls | 2781 |
| `select_state` | `kgywmwtxhv` | 6 | self, index, window_current, window_count | writes | 2321 |
| `set_flag` | `hphqhpzqns` | 1 | self, ui_handler, draw_flag | writes | 2585 |
| `shown` | `kvyktyxxzm` | 8 | self, window_visible, window_parent, parent_visible, parent_parent, root_visible | result | 2293 |
| `size` | `vgkzmgwmkt` | 2 | self, wide, high, window_table | writes, calls | 2426 |
| `sound` | `wnnghkwpyt` | 4 | self, index, handle, window_count, window_begin | writes, calls | 2635 |
| `state_index` | `qynmqywtzz` | 6 | self, label, window_count | result | 2332 |
| `state_name` | `hzwzqvjzpy` | 6 | self, index, window_count | result | 2344 |
| `width` | `znqsvsvszt` | 2 | self, wide, window_table | writes, calls | 2418 |

## Shared widget checks

The tables below follow each case to its checks. Each number identifies
the line that passes the case array to the test. The shared control drivers
`create`, `captions`, `labels` and `replay` perform the comparisons.
The control cases are in `control_cases.hpp` beside that test.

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

| Operation | Case group | Set | Path | Input → check | Use |
| --- | --- | --- | --- | --- | ---: |
| `window_draw_background` | `draw_background` | `xpmhwtnpqp` | Access | Visible window, brush and image rows → drawing calls and return value | 2296 |
| `window_set_state` | `select_state` | `kgywmwtxhv` | Access | Initial state, count and requested state → resulting window bytes | 2217 |
| `window_dispatch` | `window_dispatch` | `xypqzshzgs` | Access | Message code → handler, arguments and handled flag | 3203 |
| `window_is_shown` | `shown` | `kvyktyxxzm` | Access | Visibility across ancestors → shown flag | 2236 |
| `ToolkitAccess::desktop_width` | `gui_desktop_width` | `yxkhkkqkpj` | Access | Desktop present or absent → width and intact record | 3803 |
| `ToolkitAccess::desktop_height` | `gui_desktop_height` | `ykvszrskgm` | Access | Desktop present or absent → height and intact record | 3805 |
| `ToolkitAccess::desktop_focus` | `desktop_focus` | `qkpxsmhmmz` | Access | Desktop and target or null → resulting focus and dispatch | 4223 |
| `desktop_capture` | `desktop_capture` | `tvwvjzrpvy` | Binding | Desktop and target or null → capture slot or unchanged marker | 3814 |
| `ToolkitAccess::release_capture` | `gui_desktop_release_capture` | `wwgvsqjthj` | Binding | Desktop present or absent → complete record after release | 3811 |
| `desktop_captured` | `gui_desktop_captured_window` | `nkjywvvvwy` | Binding | Distinct focus, capture and hover → captured window or null, intact record | 3807 |
| `desktop_hover` | `gui_desktop_hover_window` | `tzpqmmrmqn` | Binding | Distinct focus, capture and hover → hovered window or null, intact record | 3809 |
| `is_class_named` | `panel_label` | `gymqvhqqnw` | Operation | Exact, mismatched or null text → class match | 4192 |
| `panel_focus_target` | `panel_focus` | `vtgxyzvkpm` | Access | Children, starting point and direction → focus calls and target | 3015 |
| `ToolkitAccess::slider_index` | `index_read` | `jznhjrqymp` | Access | Maximum and current value → signed index | 4167 |
| `is_class_named` | `slider_name` | `gmvywxkpzn` | Operation | Exact, mismatched or null text → class match | 4190 |
| `slider_key_down` | `key_down` | `hgmprsvqmz` | Access | State, key and step → value requests and handled flag | 2479 |
| `window_notify_parent` | `send_notice` | `qvrhyjpmvh` | Access | Parent or null → receiver, notification fields and count | 4202 |
| `is_class_named` | `listbox_name` | `twzvjrhrmw` | Operation | Exact, mismatched or null text → class match | 4191 |
| `desktop_tick` | `desktop_tick` | `rqhkhttxzh` | Access | Two windows separated by a gap → tick order and targets | 4287 |
| `desktop_pulse` | `desktop_pulse` | `mmgtwmsynr` | Access | Two windows separated by a gap → pulse order and targets | 4288 |
| `desktop_destroy_owned` | `desktop_destroy_owned` | `tvkwsssmtp` | Access | Ownership flags and slots → destroy order and remaining count | 2898 |
| `is_class_named` | `scroll_class` | `nkkpppyxwn` | Operation | Exact, mismatched or null text → class match | 4195 |
| `window_is_pressed` | `pressed` | `trphghvxzq` | Access | Signed state → pressed flag | 4173 |
| `is_class_named` | `edit_box_label` | `srgsggtkmt` | Operation | Exact, mismatched or null text → class match | 4193 |
| `page_control_page_for` | `page_for` | `vjwqyynhnr` | Access | Page list and identifier → page reference | 3334 |
| `page_control_select` | `select_page` | `rgrkgggpnz` | Access | Page list and selection → visibility bytes and current page | 3056 |
| `iwindow_restore` | `frame_restore` | `qgrqstzgws` | Access | Stored dimensions and state → refresh sequence and frame bytes | 3285 |
| `iwindow_minimize` | `frame_minimize` | `mwzyqxhgsy` | Access | Stored dimensions and state → refresh sequence and frame bytes | 3282 |
| `is_class_named` | `iwindow_label` | `mzkqvztnnq` | Operation | Exact, mismatched or null text → class match | 4194 |
| `iwnd_left_up` | `frame_release` | `hqmpptjxpj` | Access | Drag state → handled flag, capture release and frame bytes | 2988 |

### `kingdoms-ui-gui-window` in `gui-runtime-06_test.cpp`

| Operation | Case group | Set | Path | Input → check | Use |
| --- | --- | --- | --- | --- | ---: |
| `destroy_owned_children` | `close_owned` | `vtjmrzmrtk` | Access | Child ownership → destruction target and surviving child count | 2767 |
| `window_set_name` | `rename` | `zzwmnsxzhj` | Access | Old and replacement text → copied name and null handling | 2264 |
| `window_set_width` | `width` | `znqsvsvszt` | Access | Width → window bytes at refresh, target and count | 2418 |
| `window_set_height` | `height` | `rnkjkgrjtn` | Access | Height → window bytes at refresh, target and count | 2422 |
| `window_set_size` | `size` | `vgkzmgwmkt` | Access | Dimensions → window bytes at refresh, target and count | 2426 |
| `window_set_rect` | `rect` | `rnvjsvyqps` | Access | Edges → position and raw spans at refresh, target and count | 2429 |
| `window_move_by` | `move` | `wxjhzkykxs` | Access | Position, parent or desktop and delta → clamped left and top | 2496 |
| `window_is_named` | `named` | `ntzgwyxmwz` | Access | Stored and requested names → equality | 2247 |
| `names_equal` | `equal` | `mpphpgwxqm` | Operation | Nullable string pair → equality | 2238 |
| `window_draw_children` | `draw_children` | `rmvrwqxzkm` | Access | Child slots → draw order and number of visits | 2756 |
| `window_plain_draw` | `plain_draw` | `jphyxpnjjy` | Operation | Plain window → draw result | 2827 |
| `window_plain_state_index` | `state_index` | `qynmqywtzz` | Access | Name and row length → state index | 2332 |
| `window_plain_state_name` | `state_name` | `hzwzqvjzpy` | Access | Index and row length → label or null | 2344 |
| `window_set_state_count` | `resize` | `yytkrpsmwn` | Access | Old and new counts → allocation sizes and resulting count | 2781 |
| `window_set_state_image` | `image` | `vjnhvhtwnv` | Access | Image slot and handle → row values and release and retain calls | 2603 |
| `window_set_state_sound` | `sound` | `wnnghkwpyt` | Access | Sound slot and handle → row values and release call | 2635 |

### `boneyards-kingdoms-records` in `kingdoms_records_test.cpp`

| Operation | Case group | Set | Path | Input → check | Use |
| --- | --- | --- | --- | --- | ---: |
| `ToolkitAccess::gadget_create` | `gadget_create` | `rmwsyspjwg` | Access | Initial record → identity, table, allocations and final bytes | 3683 |
| `is_class_named` | `gadget_is_class` | `jgwrwxxkqp` | Operation | Exact, mismatched or null text → class match | 3216 |
| `ToolkitAccess::static_create` | `static_create` | `xzgjynkrxs` | Access | Initial record → identity, table, allocations and final bytes | 3684 |
| `is_class_named` | `static_is_class` | `tyyjrhnmrz` | Operation | Exact, mismatched or null text → class match | 3221 |
| `ToolkitAccess::static_set_caption` | `static_set_caption` | `wkpmhjmnvq` | Access | Text and style → released handles, created rows and caption slots | 3685 |
| `ToolkitAccess::check_box_create` | `check_box_create` | `zxryyttrxx` | Access | Initial record → identity, table, allocations and final bytes | 3691 |
| `is_class_named` | `check_box_is_class` | `shrvytmkys` | Operation | Exact, mismatched or null text → class match | 3217 |
| `ToolkitAccess::check_box_set_caption` | `check_box_set_caption` | `yymvyzzprq` | Access | Text and style → released handles, created rows and caption slots | 3692 |
| `check_box_notify` | `check_box_notify` | `hpxyjyryzg` | Access | Control state, capture and event → calls, control and desktop bytes | 3753 |
| `window_plain_state_index` | `check_box_state_index` | `mghjgwytgz` | Access | Label and count → state index | 3243 |
| `window_plain_state_name` | `check_box_state_name` | `vtkttxxkpj` | Access | Index and count → label or null | 3243 |
| `check_box_left_down` | `check_box_left_down` | `wzswsrmgnx` | Access | Control state, capture and event → calls, control and desktop bytes | 3728 |
| `check_box_left_up` | `check_box_left_up` | `kyjwkvrrwk` | Access | Control state, capture and event → calls, control and desktop bytes | 3736 |
| `check_box_mouse_move` | `check_box_mouse_move` | `wjpsgyshmh` | Access | Control state, capture and event → calls, control and desktop bytes | 3745 |
| `check_box_key_down` | `check_box_key_down` | `tzqrzgppyv` | Access | Control state, capture and event → calls, control and desktop bytes | 3719 |
| `ToolkitAccess::button_create` | `button_create` | `qtvsykmypz` | Access | Initial record → identity, table, allocations and final bytes | 3686 |
| `ToolkitAccess::button_set_caption` | `button_set_caption` | `ngwyznkjjm` | Access | Text and style → released handles, created rows and caption slots | 3687 |
| `press_button` | `button_left_down` | `yjrgmqpkjn` | Binding | Control state, capture and event → calls, control and desktop bytes | 3703 |
| `track_button` | `button_mouse_move` | `tgvwqgkjrt` | Binding | Control state, capture and event → calls, control and desktop bytes | 3711 |
| `button_key_down` | `button_key_down` | `vpvnnpjwqy` | Access | Control state, capture and event → calls, control and desktop bytes | 3694 |
| `ToolkitAccess::radio_button_create` | `radio_button_create` | `jtzrgxzwmy` | Access | Initial record → identity, table, allocations and final bytes | 3689 |
| `radio_select` | `radio_select` | `tzvvnvsrjz` | Access | Control state, capture and event → calls, control and desktop bytes | 3796 |
| `radio_on_notify` | `radio_on_notify` | `tvkmnqkxzm` | Access | State and sibling event → complete window bytes | 3663 |
| `button_left_down` | `radio_left_down` | `tyhrknvzjy` | Access | Control state, capture and event → calls, control and desktop bytes | 3771 |
| `radio_left_up` | `radio_left_up` | `xpxrzyykth` | Access | Control state, capture and event → calls, control and desktop bytes | 3779 |
| `button_mouse_move` | `radio_mouse_move` | `gqypxvzyrx` | Access | Control state, capture and event → calls, control and desktop bytes | 3788 |
| `radio_key_down` | `radio_key_down` | `qhsxtvpjmw` | Access | Control state, capture and event → calls, control and desktop bytes | 3762 |
| `is_class_named` | `stage_is_class` | `jvnkvgvxpv` | Operation | Exact, mismatched or null text → class match | 3220 |
| `button_activate` | `button_activate_notify_first` | `qkxhszkpyt` | Operation | Parent and sounds → notification before sound, arguments | 2358 |
| `window_plain_state_index` | `stage_state_index` | `tkwstzsjrr` | Access | Label and count → state index | 3244 |
| `window_plain_state_name` | `stage_state_name` | `rmptzgnzkg` | Access | Index and count → label or null | 3244 |
| `stage_left_down` | `stage_left_down` | `qtzvgwxpph` | Access | Control state, capture and event → calls, control and desktop bytes | 3814 |
| `stage_left_up` | `stage_left_up` | `trhspmmgyq` | Access | Control state, capture and event → calls, control and desktop bytes | 3827 |
| `stage_mouse_move` | `stage_mouse_move` | `ssnrznqvjx` | Access | Control state, capture and event → calls, control and desktop bytes | 3836 |
| `stage_key_down` | `stage_key_down` | `sxrkwkssnv` | Access | Control state, capture and event → calls, control and desktop bytes | 3805 |
