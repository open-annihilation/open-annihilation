// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The rows a list selects, the keys a single-line edit takes and the edit's caret.

#include "oa/kingdoms/ui/gui/list_edit.hpp"

#include "oa/base/game_math/wrap.hpp"
#include "oa/base/text/encoding.hpp"
#include "oa/base/text/line_break.hpp"
#include "oa/kingdoms/ui/gui.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/ui/toolkit/edits.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace oa::kingdoms::ui::gui {
using oa::base::game_math::wrap_add;
using oa::base::game_math::wrap_sub;

namespace {

namespace ops = oa::ui::toolkit::ops;

/// Keeps the text and the control's character count together after a change.
void finish_line(KingdomsSingleEdit& edit, int32_t length, int32_t position) {
    edit.text.length = static_cast<uint32_t>(length);
    edit.text_length = length;
    edit.visible_end = length;
    edit.caret = position;
}

/// The fixed buffer of a line: its characters have no share byte in front of them, and
/// the screen that draws the line chooses the part in view.
class LineAccess : public ToolkitAccess {
  public:

    using ToolkitAccess::ToolkitAccess;

    /// Reads a character, or the terminator at the end.
    [[nodiscard]] int32_t char_at(KingdomsSingleEdit* line, int32_t at) const {
        return resolve<unsigned char>(line->text.characters)[at];
    }

    /// Leaves the view to the screen.
    void adjust_view(KingdomsSingleEdit*) const noexcept {}
};

/// The key of the letter U+0000, above every key of a keyboard but the ones without a character.
constexpr int32_t first_letter_key = 0x01000000;
constexpr int32_t last_letter_key = first_letter_key + 0x10ffff;

/// Returns the bytes a letter's key types.
std::string letter_bytes(int32_t key) {
    if (!is_letter_key(key))
        return std::string(1, static_cast<char>(key));
    std::string bytes;
    oa::base::text::append_utf8(bytes, static_cast<char32_t>(key - first_letter_key));
    return bytes;
}

/// Returns the bytes of the character on one side of a place in a text.
int32_t character_bytes(std::string_view text, int32_t place, bool forward) {
    const auto at = std::min(static_cast<std::size_t>(place), text.size());
    if (forward)
        return at < text.size()
                   ? static_cast<int32_t>(oa::base::text::break_character(text.substr(at)).bytes)
                   : 0;
    std::size_t start = 0;
    for (std::size_t next = 0; next < at;) {
        start = next;
        next += oa::base::text::break_character(text.substr(next)).bytes;
    }
    return static_cast<int32_t>(at - start);
}

} // namespace

bool is_letter_key(int32_t key) noexcept {
    return key >= first_letter_key && key <= last_letter_key;
}

bool edits_line(int32_t key) noexcept {
    constexpr auto keys = toolkit_rules::keys();
    return (key >= toolkit_rules::first_typed_key &&
            key <= toolkit_rules::single_edit_last_typed_key) ||
           key == keys.backspace || key == keys.del || key == keys.home || key == keys.end ||
           key == keys.left || key == keys.right || is_letter_key(key);
}

std::vector<int32_t> letter_keys(std::string_view text) {
    constexpr char32_t last_ascii = 0x7e, first_past_controls = 0xa0;
    std::vector<int32_t> keys;
    while (!text.empty()) {
        const auto next = oa::base::text::break_character(text);
        text.remove_prefix(next.bytes);
        if (next.character >= U' ' && next.character <= last_ascii)
            keys.push_back(static_cast<int32_t>(next.character));
        else if (next.bytes > 1 && next.character >= first_past_controls)
            keys.push_back(first_letter_key + static_cast<int32_t>(next.character));
    }
    return keys;
}

void set_edit_line(KingdomsSingleEdit& edit, std::string_view text, const ToolkitStore& store) {
    auto* target = ToolkitAccess(store, {}).resolve<char>(edit.text.characters);
    text = text.substr(0, static_cast<size_t>(edit.length_limit));
    if (!text.empty())
        std::memmove(target, text.data(), text.size());
    target[text.size()] = 0;
    const auto length = static_cast<int32_t>(text.size());
    finish_line(edit, length, length);
    ops::clear_edit_selection(&edit);
}

bool edit_line_key(
    KingdomsSingleEdit& edit,
    const WindowMessage& message,
    const ToolkitStore& store,
    LineModifiers held,
    const std::function<bool(const std::string& text)>& fits
) {
    // The other keys are the screen's: the line has no window to pass them to.
    if (!edits_line(message.key))
        return false;
    // A letter, digit or mark pressed with Control is a command and has no character.
    if (held.control && message.key > toolkit_rules::first_typed_key &&
        message.key <= toolkit_rules::single_edit_last_typed_key)
        return false;

    struct Input {
        LineAccess access;
        LineModifiers held;
        const std::function<bool(const std::string& text)>& fits;
        bool changed{};

        /// The state of one key press, from a handler's context.
        static Input& of(void* owner) { return *static_cast<Input*>(owner); }

        /// The line a handler is asked about.
        KingdomsSingleEdit* line(oa_ref32 slot) const {
            return access.resolve<KingdomsSingleEdit>(slot);
        }

        /// All the text of a line; empty for one without a buffer.
        std::string_view text(const KingdomsSingleEdit& line) const {
            if (line.text.characters == 0)
                return {};
            return {
                access.resolve<char>(line.text.characters), static_cast<size_t>(line.text_length)
            };
        }

        /// Removes some bytes on either side of the caret, keeping the terminator.
        void erase(KingdomsSingleEdit* line, bool forward, int32_t bytes) {
            const int32_t index = line->caret - (forward ? 0 : bytes);
            if (bytes == 0 || index < 0 || index + bytes > line->text_length)
                return;
            auto* target = access.resolve<char>(line->text.characters) + index;
            std::memmove(
                target, target + bytes, static_cast<size_t>(line->text_length - index - bytes) + 1
            );
            finish_line(*line, line->text_length - bytes, index);
            changed = true;
        }

        /// Removes the marked text.
        void erase_marked(KingdomsSingleEdit* line) {
            ops::gui_erase_edit_span(line, [this](KingdomsSingleEdit* marked, bool forward) {
                erase(marked, forward, 1);
            });
        }

        /// Puts a whole character at the caret when the line has room for it.
        void insert(KingdomsSingleEdit& line, std::string_view letter) {
            const auto bytes = static_cast<int32_t>(letter.size());
            if (line.text_length + bytes > line.length_limit)
                return;
            if (fits) {
                std::string longer(text(line));
                longer.insert(static_cast<size_t>(line.caret), letter);
                if (!fits(longer))
                    return;
            }
            auto* target = access.resolve<char>(line.text.characters) + line.caret;
            std::memmove(
                target + bytes, target, static_cast<size_t>(line.text_length - line.caret) + 1
            );
            std::memcpy(target, letter.data(), letter.size());
            finish_line(line, line.text_length + bytes, line.caret + bytes);
            changed = true;
        }

        /// How many bytes the caret passes with the whole character on one side of it. At an
        /// end of the line it still takes one step, which clears what is marked.
        int32_t steps(const KingdomsSingleEdit& line, bool forward) const {
            return std::max(1, character_bytes(text(line), line.caret, forward));
        }
    } input{LineAccess(store, {}), held, fits};

    DesktopRecords records{};
    records.store = store;
    auto& hooks = records.hooks;
    hooks.context = &input;
    hooks.key_is_down = [](void* owner, int32_t key) {
        constexpr auto keys = toolkit_rules::keys();
        const auto& held = Input::of(owner).held;
        return (key == keys.shift && held.shift) || (key == keys.control && held.control);
    };
    hooks.edit_insert_character = [](void* owner, oa_ref32 slot, int32_t key) {
        auto& state = Input::of(owner);
        state.insert(*state.line(slot), letter_bytes(key));
    };
    // The answer tells the caller about a change.
    hooks.edit_changed = [](void*, oa_ref32) {};
    hooks.edit_erase_character = [](void* owner, oa_ref32 slot, bool forward) {
        auto& state = Input::of(owner);
        auto* line = state.line(slot);
        state.erase(line, forward, character_bytes(state.text(*line), line->caret, forward));
    };
    hooks.edit_erase_selection = [](void* owner, oa_ref32 slot) {
        auto& state = Input::of(owner);
        state.erase_marked(state.line(slot));
    };
    hooks.edit_move_left = [](void* owner, oa_ref32 slot, bool extend) {
        const auto& state = Input::of(owner);
        auto* line = state.line(slot);
        for (int32_t left = state.steps(*line, false); left > 0; --left)
            ops::single_edit_move_left(line, extend, state.access);
    };
    hooks.edit_move_right = [](void* owner, oa_ref32 slot, bool extend) {
        const auto& state = Input::of(owner);
        auto* line = state.line(slot);
        for (int32_t left = state.steps(*line, true); left > 0; --left)
            ops::single_edit_move_right(line, extend, state.access);
    };
    hooks.edit_move_word_left = [](void* owner, oa_ref32 slot, bool extend) {
        const auto& state = Input::of(owner);
        ops::single_edit_move_word_left(state.line(slot), extend, state.access);
    };
    hooks.edit_move_word_right = [](void* owner, oa_ref32 slot, bool extend) {
        const auto& state = Input::of(owner);
        ops::single_edit_move_word_right(state.line(slot), extend, state.access);
    };
    hooks.edit_move_home = [](void* owner, oa_ref32 slot, bool extend) {
        const auto& state = Input::of(owner);
        ops::single_edit_move_home(state.line(slot), extend, state.access);
    };
    hooks.edit_move_end = [](void* owner, oa_ref32 slot, bool extend) {
        const auto& state = Input::of(owner);
        ops::single_edit_move_end(state.line(slot), extend, state.access);
    };
    if (is_letter_key(message.key)) {
        if (edit.selection_start != edit.selection_end)
            input.erase_marked(&edit);
        input.insert(edit, letter_bytes(message.key));
    } else
        (void)gui_dispatch_edit_key(edit, &message, records);
    return input.changed;
}

namespace {

constexpr int32_t k_caret_width = 2;
constexpr int32_t k_font_trim = 2;

/// Names a missing operation at the point where the control needs it.
template <class Function>
Function required(Function operation, const char* name) {
    if (operation == nullptr) {
        not_implemented(name);
    }
    return operation;
}

/// Counts both endpoints of the visible page.
int32_t page_size(const KingdomsListBox& list) noexcept {
    return wrap_add(wrap_sub(list.last_visible, list.first_visible), 1);
}

} // namespace

bool single_edit_class_name_is(const char* name) {
    return ops::is_class_named(name, "SingleEdit");
}

uint32_t single_edit_caret_colour(const KingdomsSingleEdit& edit) noexcept {
    return static_cast<uint32_t>(edit.colour);
}

void gui_select_list_index(KingdomsListBox& list, int32_t index, const ListSelectHooks& hooks) {
    index = std::max(index, 0);
    const auto count = list.item_count;
    if (index >= count) {
        index = wrap_sub(count, 1);
    }
    if (list.selection == index) {
        return;
    }
    const auto span = page_size(list);
    list.selection = index;
    list.first_visible = wrap_add(index, span) > count ? wrap_sub(count, span) : index;
    required(hooks.layout_slider, "list slider layout")(hooks.context, list);
    required(hooks.notice_selection, "list selection notice")(hooks.context, list);
}

oa_ref32 gui_first_child_hit(
    const KingdomsListBox& list, int32_t x, int32_t y, const DesktopRecords& records
) {
    const ToolkitAccess access(records.store, records.hooks);
    const auto& window = list.window;
    if (!access.contains(&window, x, y) || !ops::window_is_shown(&window, access)) {
        return 0;
    }
    // A child's hit handler can shorten the list before the next slot.
    for (int32_t i = 0; i < access.child_count(&window); ++i) {
        auto* child = access.child_at(&window, i);
        if (child != nullptr) {
            if (auto* hit = access.hit_test(child, x, y)) {
                return access.reference(hit);
            }
        }
    }
    return access.reference(&window);
}

bool list_box_on_key(
    KingdomsListBox& list,
    const WindowMessage* message,
    const ListSelectHooks& hooks,
    const DesktopRecords& records
) {
    if (message == nullptr) {
        return false;
    }
    if (message->code != toolkit_rules::dispatch_codes().key_down) {
        return window_key_down(records, list.window, *message);
    }
    const auto choose = [&](int32_t row) {
        required(hooks.choose, "list chooses row")(hooks.context, list, row);
    };
    constexpr auto keys = toolkit_rules::keys();
    switch (message->key) {
    case keys.home:
        choose(0);
        break;
    case keys.end:
        choose(wrap_sub(list.item_count, 1));
        break;
    case keys.page_up:
        gui_select_list_index(list, wrap_sub(list.selection, page_size(list)), hooks);
        break;
    case keys.page_down:
        gui_select_list_index(list, wrap_add(list.selection, page_size(list)), hooks);
        break;
    case keys.up:
        if (list.selection > 0) {
            choose(wrap_sub(list.selection, 1));
        }
        break;
    case keys.down:
        if (list.selection < wrap_sub(list.item_count, 1)) {
            choose(wrap_add(list.selection, 1));
        }
        break;
    default:
        return window_key_down(records, list.window, *message);
    }
    return true;
}

bool gui_dispatch_edit_key(
    KingdomsSingleEdit& edit, const WindowMessage* message, const DesktopRecords& records
) {
    const ToolkitSingleEditAccess access(records.store, records.hooks, records.desktop);
    return ops::single_edit_key_down(
        &edit,
        message,
        toolkit_rules::keys(),
        toolkit_rules::single_edit_no_disabled_state,
        toolkit_rules::single_edit_key_rules,
        access
    );
}

void gui_draw_inset_centered(const KingdomsSingleEdit& edit, const EditDrawHooks& hooks) {
    const auto run = required(hooks.text_width, "edit text width")(hooks.context, edit);
    auto height = edit.text_size;
    if (height == -1) {
        const auto line =
            required(hooks.font_line, "font line height")(hooks.context, edit.window.font_id);
        height = wrap_sub(line, k_font_trim);
    }
    const auto inset = edit.inset;
    if (run > wrap_sub(edit.window.width, wrap_add(inset, inset))) {
        return;
    }
    const auto y = wrap_add(edit.window.top, wrap_sub(edit.window.height, height) / 2);
    const auto x = wrap_sub(wrap_add(wrap_add(edit.window.left, inset), run), k_caret_width);
    required(hooks.draw_run, "draw centered run")(
        hooks.context, x, y, k_caret_width, height, single_edit_caret_colour(edit)
    );
}

} // namespace oa::kingdoms::ui::gui
