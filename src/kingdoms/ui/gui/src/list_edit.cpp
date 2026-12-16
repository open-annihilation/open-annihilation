// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// List rows, a slider's stored numbers, and a single-line edit.

#include "oa/kingdoms/ui/gui/list_edit.hpp"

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

} // namespace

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
    KingdomsSingleEdit& edit, const WindowMessage& message, const ToolkitStore& store, bool shift
) {
    struct Input {
        ToolkitAccess access;
        bool shift;
        bool changed{};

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
    } input{ToolkitAccess(store, {}), shift};

    DesktopRecords records{};
    records.store = store;
    auto& hooks = records.hooks;
    hooks.context = &input;
    hooks.key_is_down = [](void* owner, int32_t key) {
        return key == toolkit_rules::keys().shift && static_cast<Input*>(owner)->shift;
    };
    hooks.edit_insert_character = [](void* owner, oa_ref32 slot, int32_t key) {
        auto& state = *static_cast<Input*>(owner);
        auto& line = *state.access.resolve<KingdomsSingleEdit>(slot);
        if (line.text_length >= line.length_limit)
            return;
        auto* target = state.access.resolve<char>(line.text.characters) + line.caret;
        std::memmove(target + 1, target, static_cast<size_t>(line.text_length - line.caret) + 1);
        *target = static_cast<char>(key);
        finish_line(line, line.text_length + 1, line.caret + 1);
        state.changed = true;
    };
    hooks.edit_erase_character = [](void* owner, oa_ref32 slot, bool forward) {
        auto& state = *static_cast<Input*>(owner);
        state.erase(state.access.resolve<KingdomsSingleEdit>(slot), forward);
    };
    hooks.edit_erase_selection = [](void* owner, oa_ref32 slot) {
        auto& state = *static_cast<Input*>(owner);
        ops::gui_erase_edit_span(
            state.access.resolve<KingdomsSingleEdit>(slot),
            [&state](KingdomsSingleEdit* line, bool forward) { state.erase(line, forward); }
        );
    };
    hooks.edit_move_left = [](void* owner, oa_ref32 slot, bool extend) {
        auto& state = *static_cast<Input*>(owner);
        (void)ops::gui_move_edit_prev(state.access.resolve<KingdomsSingleEdit>(slot), extend);
    };
    hooks.edit_move_right = [](void* owner, oa_ref32 slot, bool extend) {
        auto& state = *static_cast<Input*>(owner);
        auto* line = state.access.resolve<KingdomsSingleEdit>(slot);
        (void)ops::gui_move_edit_next(line, extend, line->text_length);
    };
    (void)gui_dispatch_edit_key(edit, &message, records);
    return input.changed;
}

std::span<const std::string_view> not_implemented_list_edit() noexcept {
    return {};
}

} // namespace oa::kingdoms::ui::gui
