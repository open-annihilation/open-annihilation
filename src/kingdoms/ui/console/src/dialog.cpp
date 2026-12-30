// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/console.hpp"

#include "oa/base/text.hpp"
#include "oa/ui/toolkit/operations.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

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

constexpr int32_t line_chars = 0x100;
constexpr int32_t line_bytes = 0x104;
static_assert(line_bytes > line_chars, "A full console line must fit with its terminator.");
constexpr int32_t enter_key = 0x0d;
constexpr int32_t escape_key = 0x1b;
constexpr int32_t space_char = 0x20;
constexpr int32_t plus_char = 0x2b;
constexpr int32_t send_kind = 4;
constexpr int32_t send_extra = 0;
constexpr int32_t command_flag = 1;
constexpr int32_t token_start = 1;

constexpr std::string_view page_word = "page";
constexpr std::string_view page_letter = "p";
constexpr std::string_view page_word_prefix = "page ";
constexpr std::string_view page_letter_prefix = "p ";
constexpr const char* token_space = " ";

} // namespace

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
        const std::string_view command(body);
        page =
            base::text::iequals(command, page_word) || base::text::iequals(command, page_letter) ||
            base::text::iequals(command.substr(0, page_word_prefix.size()), page_word_prefix) ||
            base::text::iequals(command.substr(0, page_letter_prefix.size()), page_letter_prefix);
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
