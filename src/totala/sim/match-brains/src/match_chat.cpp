// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// brain.say, and the lines a seat has heard since its last turn. Hearing a
// line only queues it. The seat's turn delivers it.

#include "oa/sim/match_brains/detail/match_internal.hpp"

#include "oa/sim/brains/detail/handles_internal.hpp"

#include "oa/sim/brains/chat.hpp"
#include "oa/sim/match_runtime.hpp"

#include "oa/core/game_state.h"
#include "oa/core/player.h"
#include "oa/data/script_host/script_host.hpp"

#include "lua.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string_view>

namespace oa::sim::brains {
namespace {
/// Bytes of `words` that fit in `limit`, ending on a whole character.
std::size_t whole_characters(std::string_view words, std::size_t limit) noexcept {
    const std::size_t available = words.size() < limit ? words.size() : limit;
    std::size_t accepted = 0;
    std::size_t index = 0;
    while (index < available) {
        const auto lead = static_cast<unsigned char>(words[index]);
        std::size_t need = 1;
        if (lead < 0x80U)
            need = 1;
        else if ((lead & 0xE0U) == 0xC0U)
            need = 2;
        else if ((lead & 0xF0U) == 0xE0U)
            need = 3;
        else if ((lead & 0xF8U) == 0xF0U)
            need = 4;
        else
            break;
        if (index + need > words.size() || index + need > limit)
            break;
        bool whole = true;
        for (std::size_t extra = 1; extra < need; ++extra) {
            const auto cont = static_cast<unsigned char>(words[index + extra]);
            if ((cont & 0xC0U) != 0x80U) {
                whole = false;
                break;
            }
        }
        if (!whole)
            break;
        index += need;
        accepted = index;
    }
    return accepted;
}

Brains* brains_of(match_runtime::Match& match) noexcept {
    auto& held = match.seat_state();
    if (!held)
        return nullptr;
    return static_cast<Brains*>(held.get());
}

const Brains* brains_of(const match_runtime::Match& match) noexcept {
    const std::shared_ptr<void>& held = const_cast<match_runtime::Match&>(match).seat_state();
    if (!held)
        return nullptr;
    return static_cast<const Brains*>(held.get());
}

} // namespace

uint8_t match_say(void* context, std::string_view words, uint8_t mode, uint8_t target) {
    auto* seat = static_cast<Seat*>(context);
    if (seat->binding->calls.refuse) {
        seat->binding->calls.refuse(&seat->binding->calls.host, "say", 0);
        return 0;
    }
    Brains* brains = brains_of(*seat->match);
    if (!brains || !brains->chat.say)
        return 6;
    return brains->chat.say(brains->chat.context, seat->player, words, mode, target);
}

void set_chat_hooks(match_runtime::Match& match, ChatHooks hooks) noexcept {
    auto& held = match.seat_state();
    if (!held) {
        Brains* created = nullptr;
        try {
            created = new Brains;
        } catch (const std::bad_alloc&) {
            return;
        }
        try {
            held.reset(created, [](void* pointer) { delete static_cast<Brains*>(pointer); });
        } catch (...) {
            // A reset that throws has already passed `created` to the deleter.
            return;
        }
    }
    static_cast<Brains*>(held.get())->chat = hooks;
}

void hear_chat(
    match_runtime::Match& match, uint8_t seat, uint8_t from, uint8_t mode, std::string_view words
) noexcept {
    if (seat >= OA_PLAYER_COUNT)
        return;
    Brains* brains = brains_of(match);
    if (brains == nullptr)
        return;
    Seat* playing = brains->seats[seat].get();
    if (playing == nullptr)
        return;
    ChatQueue& queue = playing->chat_incoming;
    if (queue.count >= max_chat_lines) {
        ++playing->dropped_chat;
        return;
    }
    ChatLine& line = queue.lines[queue.count];
    line = ChatLine{};
    line.from = from;
    line.mode = mode;
    const std::size_t kept = whole_characters(words, chat_line_bytes);
    for (std::size_t index = 0; index < kept; ++index)
        line.words[index] = words[index];
    line.length = static_cast<uint16_t>(kept);
    ++queue.count;
}

uint32_t dropped_chat_lines(const match_runtime::Match& match, uint8_t seat) noexcept {
    if (seat >= OA_PLAYER_COUNT)
        return 0;
    const Brains* brains = brains_of(match);
    if (brains == nullptr)
        return 0;
    const Seat* playing = brains->seats[seat].get();
    if (playing == nullptr)
        return 0;
    return playing->dropped_chat;
}

} // namespace oa::sim::brains
