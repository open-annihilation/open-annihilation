// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// List rows, a slider's stored numbers, and a single-line edit.

#include "oa/kingdoms/ui/gui/list_edit.hpp"

#include "oa/boneyards/edits.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include <cstring>

namespace oa::kingdoms::ui::gui {
namespace {

namespace ops = oa::boneyards::ops;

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

} // namespace

bool edits_line(int32_t key) noexcept {
    constexpr auto keys = toolkit_rules::keys();
    return (key >= toolkit_rules::first_typed_key &&
            key <= toolkit_rules::single_edit_last_typed_key) ||
           key == keys.backspace || key == keys.del || key == keys.home || key == keys.end ||
           key == keys.left || key == keys.right;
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

        /// Removes the byte on either side of the caret, keeping the terminator.
        void erase(KingdomsSingleEdit* line, bool forward) {
            const int32_t index = line->caret - (forward ? 0 : 1);
            if (index < 0 || index >= line->text_length)
                return;
            auto* target = access.resolve<char>(line->text.characters) + index;
            std::memmove(target, target + 1, static_cast<size_t>(line->text_length - index));
            finish_line(*line, line->text_length - 1, index);
            changed = true;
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
        auto& line = *state.line(slot);
        if (line.text_length >= line.length_limit)
            return;
        auto* text = state.access.resolve<char>(line.text.characters);
        if (state.fits) {
            std::string longer(text, static_cast<size_t>(line.text_length));
            longer.insert(static_cast<size_t>(line.caret), 1, static_cast<char>(key));
            if (!state.fits(longer))
                return;
        }
        auto* target = text + line.caret;
        std::memmove(target + 1, target, static_cast<size_t>(line.text_length - line.caret) + 1);
        *target = static_cast<char>(key);
        finish_line(line, line.text_length + 1, line.caret + 1);
        state.changed = true;
    };
    // The answer tells the caller about a change.
    hooks.edit_changed = [](void*, oa_ref32) {};
    hooks.edit_erase_character = [](void* owner, oa_ref32 slot, bool forward) {
        auto& state = Input::of(owner);
        state.erase(state.line(slot), forward);
    };
    hooks.edit_erase_selection = [](void* owner, oa_ref32 slot) {
        auto& state = Input::of(owner);
        ops::gui_erase_edit_span(
            state.line(slot),
            [&state](KingdomsSingleEdit* line, bool forward) { state.erase(line, forward); }
        );
    };
    hooks.edit_move_left = [](void* owner, oa_ref32 slot, bool extend) {
        const auto& state = Input::of(owner);
        ops::single_edit_move_left(state.line(slot), extend, state.access);
    };
    hooks.edit_move_right = [](void* owner, oa_ref32 slot, bool extend) {
        const auto& state = Input::of(owner);
        ops::single_edit_move_right(state.line(slot), extend, state.access);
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
    (void)gui_dispatch_edit_key(edit, &message, records);
    return input.changed;
}

std::span<const std::string_view> not_implemented_list_edit() noexcept {
    return {};
}

} // namespace oa::kingdoms::ui::gui
