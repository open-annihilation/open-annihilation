// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Selection endpoints and carets count characters. Only the text access
// converts them to byte positions in a particular control's storage.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "oa/ui/toolkit/operations.hpp"

namespace oa::ui::toolkit::ops {

/// Selects in either direction, clipping the low end at zero and the high end at the length.
/// @param[in,out] edit single-line control
/// @param from anchor in characters
/// @param to other endpoint in characters
/// @param a record access
template <class Edit, class Access>
void single_edit_select(Edit* edit, int32_t from, int32_t to, const Access& a) {
    if (from == to) {
        clear_edit_selection(edit);
        return;
    }
    const int32_t length = a.text_length(edit);
    edit->selection_start = std::max<int32_t>(0, std::min(from, to));
    edit->selection_end = std::min(length, std::max(from, to));
}

/// Deletes forward once per selected character, starting at the low endpoint.
/// @param[in,out] edit single-line control
/// @param a record access and character eraser
template <class Edit, class Access>
void single_edit_erase_selection(Edit* edit, const Access& a) {
    gui_erase_edit_span(edit, [&a](Edit* line, bool forward) { a.erase_char(line, forward); });
}

/// Moves one character left, shortening a selection that starts before the caret.
/// @param[in,out] edit single-line control
/// @param extend whether Shift is held
/// @param a record and scrolling access
template <class Edit, class Access>
void single_edit_move_left(Edit* edit, bool extend, const Access& a) {
    if (gui_move_edit_prev(edit, extend)) {
        a.adjust_view(edit);
    }
}

/// Moves one character right, shortening a selection that ends after the caret.
/// @param[in,out] edit single-line control
/// @param extend whether Shift is held
/// @param a record and scrolling access
template <class Edit, class Access>
void single_edit_move_right(Edit* edit, bool extend, const Access& a) {
    if (gui_move_edit_next(edit, extend, a.text_length(edit))) {
        a.adjust_view(edit);
    }
}

/// Steps over at most one preceding space, then to the beginning of the word.
/// @param[in,out] edit single-line control
/// @param extend whether Shift is held
/// @param a character and scrolling access
template <class Edit, class Access>
void single_edit_move_word_left(Edit* edit, bool extend, const Access& a) {
    if (edit->caret != 0 && a.char_at(edit, edit->caret - 1) == ' ') {
        single_edit_move_left(edit, extend, a);
    }
    while (edit->caret != 0 && a.char_at(edit, edit->caret - 1) != ' ') {
        single_edit_move_left(edit, extend, a);
    }
}

/// Steps over the current word and all its trailing spaces.
/// @param[in,out] edit single-line control
/// @param extend whether Shift is held
/// @param a character and scrolling access
template <class Edit, class Access>
void single_edit_move_word_right(Edit* edit, bool extend, const Access& a) {
    while (edit->caret < a.text_length(edit) && a.char_at(edit, edit->caret) != ' ') {
        single_edit_move_right(edit, extend, a);
    }
    while (edit->caret < a.text_length(edit) && a.char_at(edit, edit->caret) == ' ') {
        single_edit_move_right(edit, extend, a);
    }
}

/// Moves to the beginning, keeping the opposite selection endpoint with Shift.
/// @param[in,out] edit single-line control
/// @param extend whether Shift is held
/// @param a scrolling access
template <class Edit, class Access>
void single_edit_move_home(Edit* edit, bool extend, const Access& a) {
    const int32_t caret = edit->caret;
    if (!extend) {
        clear_edit_selection(edit);
    }
    if (caret == 0) {
        return;
    }
    if (extend) {
        if (edit->selection_start == edit->selection_end) {
            edit->selection_end = caret;
        } else if (edit->selection_end == caret) {
            edit->selection_end = edit->selection_start;
        }
        edit->selection_start = 0;
    }
    edit->caret = 0;
    a.adjust_view(edit);
}

/// Moves to the end, keeping the opposite selection endpoint with Shift.
/// @param[in,out] edit single-line control
/// @param extend whether Shift is held
/// @param a record and scrolling access
template <class Edit, class Access>
void single_edit_move_end(Edit* edit, bool extend, const Access& a) {
    const int32_t caret = edit->caret;
    const int32_t length = a.text_length(edit);
    if (!extend) {
        clear_edit_selection(edit);
    }
    if (caret == length) {
        return;
    }
    if (extend) {
        if (edit->selection_start == edit->selection_end) {
            edit->selection_start = caret;
        } else if (edit->selection_start == caret) {
            edit->selection_start = edit->selection_end;
        }
        edit->selection_end = length;
    }
    edit->caret = length;
    a.adjust_view(edit);
}

/// Replaces the selection brush, releasing even a zero handle.
/// @param[in,out] edit single-line control
/// @param r red channel
/// @param g green channel
/// @param b blue channel
/// @param alpha opacity
/// @param a record and colour access
template <class Edit, class Access>
void single_edit_set_selection_color(
    Edit* edit, uint8_t r, uint8_t g, uint8_t b, uint8_t alpha, const Access& a
) {
    const int32_t old = a.selection_color(edit);
    if (old >= 0) {
        a.release_color(old);
    }
    a.set_selection_color(edit, a.create_color(r, g, b, alpha));
}

/// Replaces the caret brush, releasing even a zero handle.
/// @param[in,out] edit single-line control
/// @param r red channel
/// @param g green channel
/// @param b blue channel
/// @param alpha opacity
/// @param a record and colour access
template <class Edit, class Access>
void single_edit_set_caret_color(
    Edit* edit, uint8_t r, uint8_t g, uint8_t b, uint8_t alpha, const Access& a
) {
    const int32_t old = a.caret_color(edit);
    if (old >= 0) {
        a.release_color(old);
    }
    a.set_caret_color(edit, a.create_color(r, g, b, alpha));
}

/// Builds an empty enabled edit in caller-owned storage.
/// @param[in,out] edit storage for the edit
/// @param a window, text and colour access
/// @return the initialised edit
template <class Edit, class Access>
Edit* single_edit_create(Edit* edit, const Access& a) {
    constexpr int32_t padding = 6;
    constexpr int32_t blink_period = 16;
    constexpr int32_t state_count = 2;
    constexpr int32_t enabled = 1;
    constexpr uint8_t full = 255;
    a.init_edit(edit, padding, blink_period);
    clear_edit_selection(edit);
    edit->caret = 0;
    edit->selection_height = -1;
    edit->focus_frame = 0;
    a.set_selection_color(edit, -1);
    a.set_caret_color(edit, -1);
    a.edit_states(edit, state_count, enabled);
    window_set_color(a.as_window(edit), full, full, full, full, a);
    single_edit_set_selection_color(edit, 0, 0, full, full, a);
    single_edit_set_caret_color(edit, full, full, full, full, a);
    return edit;
}

/// Releases both brushes, then the text and the base window.
/// @param[in,out] edit single-line control
/// @param a handler table and resource access
template <class Edit, class Access>
void single_edit_destroy(Edit* edit, const Access& a) {
    a.install_edit(edit);
    a.release_color(a.selection_color(edit));
    a.release_color(a.caret_color(edit));
    a.release_edit_text(edit);
    a.release_edit_base(edit);
}

/// Chooses whether a full edit box still measures a typed character.
enum class MeasureOrder { before_limit, after_limit };

/// Inserts one character at the caret when the resulting text fits.
/// @param[in,out] box edit box
/// @param key character code
/// @param a storage and font access with the box's measurement order
/// @return true if the character was inserted
template <class Box, class Access>
bool edit_box_insert(Box* box, int32_t key, const Access& a) {
    constexpr int encoded_capacity = 5; // Four UTF-8 bytes and the terminator.
    char encoded[encoded_capacity]{};
    const int32_t count = a.encode(key, encoded);
    int32_t width{};
    if constexpr (Access::measure_order == MeasureOrder::before_limit) {
        width = a.insert_width(box, key, encoded, count);
    }
    const int32_t length = a.text_length(box);
    if (length >= Access::character_limit) {
        a.beep();
        return false;
    }
    const int32_t caret = a.caret(box);
    const int32_t at = a.byte_offset(box, caret);
    const int32_t existing = a.byte_length(box);
    if (existing + count >= Access::storage_bytes) {
        a.beep();
        return false;
    }
    if constexpr (Access::measure_order == MeasureOrder::after_limit) {
        width = a.insert_width(box, key, encoded, count);
    }
    if (a.usable_width(box) < width) {
        a.beep();
        return false;
    }
    char* text = a.writable_text(box, existing + count);
    std::memmove(text + at + count, text + at, static_cast<std::size_t>(existing - at) + 1);
    std::memcpy(text + at, encoded, static_cast<std::size_t>(count));
    a.set_caret(box, caret + 1);
    a.set_text_length(box, length + 1);
    return true;
}

/// Removes the character under the caret or before it, then terminates the shortened text.
/// @param[in,out] box edit box
/// @param forward whether to remove the character under the caret
/// @param a storage and sound access
template <class Box, class Access>
void edit_box_delete(Box* box, bool forward, const Access& a) {
    const int32_t caret = a.caret(box);
    const int32_t length = a.text_length(box);
    if (forward ? caret >= length : caret == 0) {
        a.beep();
        return;
    }
    const int32_t at = forward ? caret : caret - 1;
    const int32_t byte = a.byte_offset(box, at);
    const int32_t count = a.character_bytes(box, byte);
    if (count <= 0) {
        a.beep();
        return;
    }
    const auto size = a.byte_length(box);
    char* text = a.writable_text(box, size - count);
    std::memmove(text + byte, text + byte + count, static_cast<std::size_t>(size - byte - count));
    text[size - count] = '\0';
    if (!forward) {
        a.set_caret(box, at);
    }
    a.set_text_length(box, length - 1);
}

/// Measures the capital I and makes the caret two pixels taller.
/// @param[in,out] box edit box
/// @param a font and record access
template <class Box, class Access>
void edit_box_on_bounds(Box* box, const Access& a) {
    constexpr uint32_t extra_height = 2;
    const auto height = static_cast<uint32_t>(a.text_height(box, "I"));
    a.set_caret_height(box, static_cast<int32_t>(height + extra_height));
}

} // namespace oa::ui::toolkit::ops
