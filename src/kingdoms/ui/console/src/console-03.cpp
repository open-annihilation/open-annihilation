// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/console.hpp"

#include "oa/boneyards/operations.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace oa::kingdoms::ui::console {
namespace {

/// Requires a bound operation whenever the dialog or selector reaches it.
template <typename Fn>
Fn need(Fn fn, const char* name) {
    if (fn == nullptr) {
        not_implemented(name);
    }
    return fn;
}

/// Replaces the result byte while preserving the upper bits.
int32_t handled(int32_t value) {
    return (value & ~UINT8_MAX) | 1;
}

/// Folds ASCII capitals in a command name.
unsigned char fold_letter(unsigned char value) {
    if (value >= 'A' && value <= 'Z') {
        return static_cast<unsigned char>(value + 0x20);
    }
    return value;
}

/// Matches a complete command without regard to case.
bool same_text(const char* left, const char* right) {
    while (fold_letter(static_cast<unsigned char>(*left)) ==
           fold_letter(static_cast<unsigned char>(*right))) {
        if (*left == '\0') {
            return true;
        }
        ++left;
        ++right;
    }
    return false;
}

/// Matches a command and its following space without regard to case.
bool prefix_text(const char* text, const char* prefix) {
    const std::size_t count = std::strlen(prefix);
    for (std::size_t index = 0; index < count; ++index) {
        const unsigned char left = static_cast<unsigned char>(text[index]);
        const unsigned char right = static_cast<unsigned char>(prefix[index]);
        if (fold_letter(left) != fold_letter(right)) {
            return false;
        }
    }
    return true;
}

constexpr int32_t line_chars = 0x100;
constexpr int32_t line_bytes = 0x104;
static_assert(line_bytes > line_chars, "A full console line must fit with its terminator.");
constexpr int32_t enter_key = 0x0d;
constexpr int32_t escape_key = 0x1b;
constexpr int32_t space_char = 0x20;
constexpr int32_t plus_char = 0x2b;
constexpr int32_t bottom_margin = 8;
constexpr int32_t window_move_margin = 5;
constexpr int32_t send_kind = 4;
constexpr int32_t send_extra = 0;
constexpr int32_t command_flag = 1;
constexpr int32_t token_start = 1;

constexpr const char* page_word = "page";
constexpr const char* page_letter = "p";
constexpr const char* page_word_prefix = "page ";
constexpr const char* page_letter_prefix = "p ";
constexpr const char* token_space = " ";

} // namespace

int32_t console_create_dialog(const gui::ToolkitStore& store, const DialogHooks& hooks) {
    if (need(hooks.get_dialog, "get_dialog")(hooks.context) != 0) {
        return 0;
    }
    const oa_ref32 storage =
        need(store.allocate, "ToolkitStore::allocate")(store.context, sizeof(ConsoleDialog));
    oa_ref32 slot = 0;
    if (storage != 0) {
        slot = need(hooks.construct_dialog, "construct_dialog")(hooks.context, storage);
    }
    need(hooks.set_dialog, "set_dialog")(hooks.context, slot);
    return need(hooks.finish_window, "finish_window")(hooks.context, slot);
}

void console_destroy_dialog(const gui::ToolkitStore& store, const DialogHooks& hooks) {
    const auto get = need(hooks.get_dialog, "get_dialog");
    const oa_ref32 slot = get(hooks.context);
    if (slot == 0) {
        return;
    }
    need(hooks.detach_dialog, "detach_dialog")(hooks.context, slot);
    const oa_ref32 live = get(hooks.context);
    if (live != 0) {
        need(hooks.destroy_dialog_body, "destroy_dialog_body")(hooks.context, live, 1);
        need(store.release, "ToolkitStore::release")(store.context, live);
    }
    need(hooks.set_dialog, "set_dialog")(hooks.context, 0);
}

int32_t console_place_dialog_bottom(ConsoleDialog& dialog, const gui::ToolkitAccess& access) {
    const int32_t height = dialog.window.height;
    const int32_t desktop = access.desktop_height();
    const int32_t y = static_cast<int32_t>(
        static_cast<uint32_t>(desktop) - bottom_margin - static_cast<uint32_t>(height)
    );
    boneyards::ops::window_move_to(&dialog.window, 0, y, window_move_margin, access);
    // The shared move returns void. Preserve the position left by its child walk.
    const oa_ref32 position = access.child_count(&dialog.window) == 0 ? dialog.window.children_begin
                                                                      : dialog.window.children_end;
    return handled(static_cast<int32_t>(position));
}

int32_t console_handle_dialog_keys(
    ConsoleDialog& dialog,
    const ConsoleKeyEvent& event,
    ::oa::kingdoms::KingdomsGame& game,
    const DialogHooks& hooks
) {
    if (event.code != enter_key) {
        if (event.code != escape_key) {
            return need(hooks.other_key, "other_key")(hooks.context, &dialog, &event);
        }
        if (dialog.edit != 0) {
            need(hooks.focus_edit, "focus_edit")(hooks.context, dialog.edit);
        }
        const int32_t closed = need(hooks.close_edit, "close_edit")(hooks.context, &dialog);
        return handled(closed);
    }
    if (dialog.edit == 0) {
        return 1;
    }
    char line[line_bytes];
    const char* characters = need(hooks.edit_text, "edit_text")(hooks.context, dialog.edit);
    const char* source = characters != nullptr ? characters : "";
    int32_t count = 0;
    while (count < line_chars && source[count] != '\0') {
        line[count] = source[count];
        ++count;
    }
    line[count] = '\0';
    if (count == 0) {
        const int32_t closed = need(hooks.close_edit, "close_edit")(hooks.context, &dialog);
        return handled(closed);
    }
    const char* text = line;
    while (*text == static_cast<char>(space_char)) {
        ++text;
    }
    const bool plus = static_cast<unsigned char>(*text) == plus_char;
    bool page = false;
    int32_t command_result = 0;
    if (plus) {
        const char* body = text + 1;
        if (same_text(body, page_word) || same_text(body, page_letter) ||
            prefix_text(body, page_word_prefix) || prefix_text(body, page_letter_prefix)) {
            page = true;
        }
        command_result =
            need(hooks.dispatch_command, "dispatch_command")(hooks.context, body, command_flag);
    }
    if ((game.link_flags & OA_KINGDOMS_LINK_LOCAL_LOST) != 0) {
        return handled(plus ? command_result : 0);
    }
    if (!page) {
        ::oa::kingdoms::KingdomsPlayer* player = &game.players[game.local_seat];
        const std::span<const uint8_t, 10> recipients =
            plus ? dialog.command_recipients : dialog.chat_recipients;
        need(hooks.send_line, "send_line")(
            hooks.context, player, recipients, text, send_kind, send_extra
        );
    }
    const int32_t closed = need(hooks.close_edit, "close_edit")(hooks.context, &dialog);
    return handled(closed);
}

void console_select_unit_mask(
    const void* tokens,
    int32_t add_flag,
    int32_t on_screen,
    const void* names,
    const SelectHooks& hooks
) {
    std::string builder;
    int32_t index = token_start;
    int32_t count = need(hooks.token_count, "token_count")(hooks.context, tokens);
    while (index < count) {
        if (index > token_start) {
            builder += token_space;
        }
        const char* word =
            need(hooks.token_word, "token_word")(hooks.context, tokens, index, names);
        builder += word;
        ++index;
        count = need(hooks.token_count, "token_count")(hooks.context, tokens);
    }
    UnitMask mask{};
    const char* text = builder.c_str();
    if (need(hooks.has_operator, "has_operator")(hooks.context, text) != 0) {
        mask = need(hooks.compile_expression, "compile_expression")(hooks.context, text);
    } else if (
        need(hooks.is_definition, "is_definition")(hooks.context, text) != 0 ||
        need(hooks.is_category, "is_category")(hooks.context, text) != 0
    ) {
        mask = need(hooks.compile_name, "compile_name")(hooks.context, text);
    }
    need(hooks.apply_mask, "apply_mask")(hooks.context, mask, add_flag, on_screen);
}

} // namespace oa::kingdoms::ui::console
