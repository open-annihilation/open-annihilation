// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/ui/hud.hpp"

#include "oa/base/rand15.hpp"
#include "oa/base/text.hpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace oa::kingdoms::ui::hud {
namespace {

constexpr uint8_t kind_mask = 0x0f;
constexpr uint8_t always_visible = 8;
constexpr int32_t left_margin = 10;
constexpr int32_t text_beside_logo = 31;
constexpr int32_t right_margin = 138;
constexpr int32_t first_logo_y = 20;
constexpr int32_t first_text_y = 23;
constexpr int32_t line_spacing = 18;
constexpr int32_t draw_limit = 512;

constexpr uint8_t death_kind = 4;
constexpr uint16_t death_code = 0;
constexpr int32_t random_range = oa::base::rand15::kRand15Max + 1;
constexpr size_t key_bytes = 16;
constexpr size_t notice_bytes = 256;

using present::core::require_hook;

/// Allows a language entry to format one name, with optional padding and precision.
bool valid_notice(const char* pattern) {
    bool has_name = false;
    for (const char* p = pattern; *p; ++p) {
        if (*p != '%')
            continue;
        ++p;
        if (*p == '%')
            continue;
        if (has_name)
            return false;
        if (*p == '-')
            ++p;
        constexpr char digits[] = "0123456789";
        p += std::strspn(p, digits);
        if (*p == '.') {
            ++p;
            p += std::strspn(p, digits);
        }
        if (*p != 's')
            return false;
        has_name = true;
    }
    return true;
}

} // namespace

MessageLog kingdoms_message_log(int32_t view_width, int32_t view_height) noexcept {
    constexpr int32_t side_panel = 128;
    constexpr int32_t bottom_bar = 48;
    return {
        {0, 0, view_width - side_panel, view_height - bottom_bar},
        {left_margin, first_logo_y},
        line_spacing
    };
}

void ui_hud_draw_messages(
    const KingdomsGame& game,
    int32_t limit,
    bool show_all,
    int32_t view_width,
    const MessageDrawHooks& hooks,
    const oa::ui::message_log::MessageLogPlace* place
) {
    using oa::ui::message_log::MessageLogPart;
    if (limit == 0)
        return;
    int32_t index = game.ring_write;
    for (int32_t count = 0; count < limit && index != game.ring_read; ++count) {
        if (--index < 0)
            index = OA_KINGDOMS_MESSAGE_COUNT - 1;
    }

    const auto lock = require_hook(hooks.text_lock, "text_get_lock_singleton", not_implemented);
    const auto display = require_hook(hooks.acquire, "text_acquire_thread_lock", not_implemented)(
        hooks.context, lock(hooks.context)
    );
    if (display.texts) {
        int32_t width{}, height{};
        gui::measure_text(*display.texts, -1, &width, &height, "Ig", display.text_hooks);
    }

    const int32_t moved_x = place ? place->corner.x - left_margin : 0;
    const int32_t moved_y = place ? place->corner.y - first_logo_y : 0;
    const auto shown = [&](const KingdomsMessage& message) {
        const bool chat = (message.tag & kind_mask) == always_visible;
        if (!show_all && !chat)
            return false;
        return !place || place->part == MessageLogPart::all ||
               chat == (place->part == MessageLogPart::chat);
    };
    const auto text_column = [](const KingdomsMessage& message) {
        const bool from_a_player = static_cast<uint8_t>(message.seat) != OA_KINGDOMS_PLAYER_COUNT;
        return from_a_player ? text_beside_logo : left_margin;
    };
    // The message as it is wrapped, in the font asked for before each use.
    const auto wrapped = [&](const KingdomsMessage& message) {
        char kept[OA_KINGDOMS_MESSAGE_TEXT_BYTES];
        oa::base::text::copy_terminated(kept, {message.text, sizeof message.text});
        std::string text_copy(kept);
        const auto font = require_hook(hooks.font_slot, "message font slot", not_implemented);
        const auto available = static_cast<int32_t>(
            static_cast<uint32_t>(view_width) - moved_x - text_column(message) - right_margin
        );
        (void)text::fonts::break_text(
            display.font, display.store, available, text_copy, font(hooks.context)
        );
        return text_copy;
    };
    // Calls each row of a wrapped message, skipping runs of separators, including those
    // already in the message.
    const auto each_row = [](std::string& text_copy, auto&& row) {
        char* line = text_copy.data();
        while (*line) {
            line += std::strspn(line, "\n");
            if (!*line)
                break;
            char* next = std::strchr(line, '\n');
            if (next)
                *next++ = '\0';
            row(line);
            if (!next)
                break;
            line = next;
        }
    };

    int32_t y = moved_y;
    if (place && (place->most_rows > 0 || place->grow_up)) {
        // Past the most rows, the oldest messages go first; the newest stays.
        std::vector<int32_t> rows;
        int32_t total = 0;
        for (int32_t at = index; at != game.ring_write;
             at = at + 1 == OA_KINGDOMS_MESSAGE_COUNT ? 0 : at + 1) {
            int32_t taken = 0;
            if (shown(game.messages[at])) {
                auto text_copy = wrapped(game.messages[at]);
                each_row(text_copy, [&](const char*) { ++taken; });
            }
            rows.push_back(taken);
            total += taken;
        }
        for (size_t first = 0;
             place->most_rows > 0 && total > place->most_rows && first + 1 < rows.size();
             ++first) {
            total -= rows[first];
            if (++index == OA_KINGDOMS_MESSAGE_COUNT)
                index = 0;
        }
        if (place->grow_up && total > 0)
            y -= (total - 1) * line_spacing;
    }
    while (index != game.ring_write) {
        const KingdomsMessage& message = game.messages[index];
        if (shown(message)) {
            const int32_t x = moved_x + text_column(message);
            const auto seat = static_cast<uint8_t>(message.seat);
            if (seat != OA_KINGDOMS_PLAYER_COUNT)
                require_hook(hooks.logo, "draw sender logo", not_implemented)(
                    hooks.context, game.players[seat], moved_x + left_margin, y + first_logo_y
                );
            auto text_copy = wrapped(message);
            const auto font = require_hook(hooks.font_slot, "message font slot", not_implemented);
            each_row(text_copy, [&](const char* line) {
                text::startup::text_draw_glyphs(
                    display.ui,
                    x,
                    y + first_text_y,
                    line,
                    font(hooks.context),
                    draw_limit,
                    display.glyphs
                );
                y += line_spacing;
            });
        }
        if (++index == OA_KINGDOMS_MESSAGE_COUNT)
            index = 0;
    }
    require_hook(hooks.release, "text_release_thread_lock", not_implemented)(
        hooks.context, lock(hooks.context)
    );
}

void ui_hud_post_death_text(
    const KingdomsPlayer& player, uint32_t& random_state, const DeathTextHooks& hooks
) {
    const auto lookup = require_hook(hooks.lookup, "lookup death notice", not_implemented);
    char key[key_bytes];
    uint32_t count = 0;
    for (;;) {
        std::snprintf(key, sizeof key, "DEATH%u", count + 1);
        if (std::strcmp(key, lookup(hooks.context, key)) == 0)
            break;
        ++count;
    }

    const int64_t draw = oa::base::rand15::rand15_step(&random_state);
    const uint32_t choice = static_cast<uint32_t>(draw * count / random_range) + 1;
    std::snprintf(key, sizeof key, "DEATH%u", choice);
    const char* pattern = lookup(hooks.context, key);
    char line[notice_bytes]{};
    if (valid_notice(pattern))
        std::snprintf(line, sizeof line, pattern, player.name);
    else
        oa::base::text::copy_terminated(line, pattern);
    require_hook(hooks.post, "net_handle_chat", not_implemented)(
        hooks.context, line, death_kind, death_code, player.index
    );
}

} // namespace oa::kingdoms::ui::hud
