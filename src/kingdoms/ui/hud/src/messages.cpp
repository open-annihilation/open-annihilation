// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/hud.hpp"

#include "oa/base/rand15.hpp"
#include "oa/base/text.hpp"

#include <cstdio>
#include <cstring>

namespace oa::kingdoms::ui::hud {
namespace {

constexpr std::string_view k_pending[] = {
    "ui_hud_query_desktop_slot", // Closes the chat entry line.
};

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

/// Requires each service only on the path that uses it.
template <class Function>
Function require(Function function, const char* name) {
    if (!function)
        not_implemented(name);
    return function;
}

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

void ui_hud_draw_messages(
    const KingdomsGame& game,
    int32_t limit,
    bool show_all,
    int32_t view_width,
    const MessageDrawHooks& hooks
) {
    if (limit == 0)
        return;
    int32_t index = game.ring_write;
    for (int32_t count = 0; count < limit && index != game.ring_read; ++count) {
        if (--index < 0)
            index = OA_KINGDOMS_MESSAGE_COUNT - 1;
    }

    const auto lock = require(hooks.text_lock, "text_get_lock_singleton");
    const auto display =
        require(hooks.acquire, "text_acquire_thread_lock")(hooks.context, lock(hooks.context));
    if (display.texts) {
        int32_t width{}, height{};
        gui::measure_text(*display.texts, -1, &width, &height, "Ig", display.text_hooks);
    }

    int32_t y = 0;
    while (index != game.ring_write) {
        const KingdomsMessage& message = game.messages[index];
        if (show_all || (message.tag & kind_mask) == always_visible) {
            int32_t x = left_margin;
            const auto seat = static_cast<uint8_t>(message.seat);
            if (seat != OA_KINGDOMS_PLAYER_COUNT) {
                require(hooks.logo, "draw sender logo")(
                    hooks.context, game.players[seat], x, y + first_logo_y
                );
                x = text_beside_logo;
            }

            char text_copy[OA_KINGDOMS_MESSAGE_TEXT_BYTES];
            oa::base::text::copy_terminated(text_copy, {message.text, sizeof message.text});
            const auto font = require(hooks.font_slot, "message font slot");
            const auto available =
                static_cast<int32_t>(static_cast<uint32_t>(view_width) - x - right_margin);
            (void)text::fonts::text_wrap_font_line(
                display.font, display.store, available, text_copy, font(hooks.context)
            );

            // Skip runs of separators, including those already in the message.
            char* line = text_copy;
            while (*line) {
                line += std::strspn(line, "\n");
                if (!*line)
                    break;
                char* next = std::strchr(line, '\n');
                if (next)
                    *next++ = '\0';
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
                if (!next)
                    break;
                line = next;
            }
        }
        if (++index == OA_KINGDOMS_MESSAGE_COUNT)
            index = 0;
    }
    require(hooks.release, "text_release_thread_lock")(hooks.context, lock(hooks.context));
}

void ui_hud_post_death_text(
    const KingdomsPlayer& player, uint32_t& random_state, const DeathTextHooks& hooks
) {
    const auto lookup = require(hooks.lookup, "lookup death notice");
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
    require(hooks.post, "net_handle_chat")(
        hooks.context, line, death_kind, death_code, player.index
    );
}

std::span<const std::string_view> not_implemented_messages() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::hud
