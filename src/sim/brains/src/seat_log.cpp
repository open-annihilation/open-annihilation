// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A seat's brain log. One tick is collected in the seat's buffer and handed
// over whole, to wherever the seat's `log` answer names.

#include "oa/sim/brains/detail/internal.hpp"

#include "oa/sim/brains/logs.hpp"
#include "oa/sim/brains/shadow.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>

namespace oa::sim::brains {
namespace {

constexpr uint32_t line_room = 256;

bool log_reserve(Seat& seat, uint32_t extra) noexcept {
    const uint64_t need64 = static_cast<uint64_t>(seat.log_used) + extra + 1u;
    if (need64 > 0xffffffffu)
        return false;
    const auto need = static_cast<uint32_t>(need64);
    if (seat.log_capacity >= need)
        return true;
    uint32_t capacity = seat.log_capacity == 0 ? 256u : seat.log_capacity;
    while (capacity < need) {
        if (capacity > 0x7fffffffu) {
            capacity = need;
            break;
        }
        capacity *= 2u;
    }
    void* fresh = std::realloc(seat.log_text, capacity);
    if (fresh == nullptr)
        return false;
    seat.log_text = static_cast<char*>(fresh);
    seat.log_capacity = capacity;
    return true;
}

void log_append(Seat& seat, const char* text, uint32_t length) noexcept {
    if (!seat.log_open || text == nullptr || length == 0)
        return;
    if (!log_reserve(seat, length))
        return;
    std::memcpy(seat.log_text + seat.log_used, text, length);
    seat.log_used += length;
    seat.log_text[seat.log_used] = '\0';
}

void log_append_written(Seat& seat, const char* storage, int wrote, uint32_t room) noexcept {
    if (wrote <= 0 || static_cast<uint32_t>(wrote) >= room)
        return;
    log_append(seat, storage, static_cast<uint32_t>(wrote));
}

void log_words(
    Seat& seat, const char* kind, const char* name, const int64_t* numbers, uint32_t count
) noexcept {
    if (!seat.log_open || kind == nullptr || name == nullptr)
        return;
    char storage[line_room];
    int wrote = std::snprintf(storage, sizeof storage, "%s %s", kind, name);
    if (wrote < 0 || static_cast<uint32_t>(wrote) >= sizeof storage)
        return;
    for (uint32_t index = 0; index < count; ++index) {
        const int64_t number = numbers != nullptr ? numbers[index] : int64_t{0};
        const int more = std::snprintf(
            storage + wrote,
            sizeof storage - static_cast<std::size_t>(wrote),
            " %lld",
            static_cast<long long>(number)
        );
        if (more < 0 ||
            static_cast<uint32_t>(wrote) + static_cast<uint32_t>(more) >= sizeof storage)
            return;
        wrote += more;
    }
    if (static_cast<uint32_t>(wrote) + 1u >= sizeof storage)
        return;
    storage[wrote] = '\n';
    storage[wrote + 1] = '\0';
    log_append(seat, storage, static_cast<uint32_t>(wrote) + 1u);
}

/// The number of a type an order names by its unit name, or 0 when the game
/// lists no such type.
int32_t type_named(const Seat& seat, const char* name) noexcept {
    if (name == nullptr)
        return 0;
    const auto types = seat.hooks.types;
    for (std::size_t index = 0; index < types.size(); ++index)
        if (types[index].unit_name == name)
            return static_cast<int32_t>(index);
    return 0;
}

/// Writes an order the call log has no line of its own for.
void log_other_order(Seat& seat, const PlayedOrder& order) noexcept {
    const int64_t queued = order.queued ? 1 : 0;
    if (order.has_point) {
        const std::array<int64_t, 5> numbers{order.slot, order.x, order.y, order.z, queued};
        log_order(seat, order.name, numbers.data(), static_cast<uint32_t>(numbers.size()));
    } else if (order.target >= 0) {
        const std::array<int64_t, 3> numbers{order.slot, order.target, queued};
        log_order(seat, order.name, numbers.data(), static_cast<uint32_t>(numbers.size()));
    } else {
        const bool switched = std::string_view(order.name) == "cloak";
        const std::array<int64_t, 2> numbers{
            order.slot, switched ? int64_t{order.flag} : int64_t{order.number}
        };
        const bool has_value = switched || order.number != 0;
        log_order(seat, order.name, numbers.data(), has_value ? 2 : 1);
    }
}

} // namespace

void log_entry(Seat& seat, const LogEntry& entry) noexcept {
    if (!seat.log_open)
        return;
    char storage[192];
    const int wrote = format_call_log_entry(entry, storage, static_cast<uint32_t>(sizeof storage));
    log_append_written(seat, storage, wrote, static_cast<uint32_t>(sizeof storage));
}

void log_begin_turn(Seat& seat, uint32_t tick, bool brain) noexcept {
    seat.log_used = 0;
    seat.log_open = false;
    seat.debug_shapes = 0;
    seat.debug_dropped = 0;
    seat.debug_pauses = 0;
    seat.debug_pauses_dropped = 0;
    if (seat.hooks.log(seat).lines == nullptr)
        return;
    char storage[128];
    const int wrote = format_tick_heading(
        tick, seat.player, brain, storage, static_cast<uint32_t>(sizeof storage)
    );
    seat.log_open = true;
    log_append_written(seat, storage, wrote, static_cast<uint32_t>(sizeof storage));
}

void log_end_turn(Seat& seat) noexcept {
    if (!seat.log_open) {
        seat.log_used = 0;
        return;
    }
    if (seat.debug_dropped > 0) {
        char storage[64];
        const int wrote = std::snprintf(
            storage,
            sizeof storage,
            "debug dropped %lu\n",
            static_cast<unsigned long>(seat.debug_dropped)
        );
        log_append_written(seat, storage, wrote, static_cast<uint32_t>(sizeof storage));
    }
    if (seat.debug_pauses_dropped > 0) {
        char storage[64];
        const int wrote = std::snprintf(
            storage,
            sizeof storage,
            "debug pauses dropped %lu\n",
            static_cast<unsigned long>(seat.debug_pauses_dropped)
        );
        log_append_written(seat, storage, wrote, static_cast<uint32_t>(sizeof storage));
    }
    seat.log_open = false;
    if (seat.log_text != nullptr && seat.log_used > 0) {
        const LogHooks hooks = seat.hooks.log(seat);
        if (hooks.lines != nullptr)
            hooks.lines(hooks.context, std::string_view(seat.log_text, seat.log_used));
    }
    seat.log_used = 0;
}

void log_call(Seat& seat, const char* name, const int64_t* numbers, uint32_t count) noexcept {
    log_words(seat, "call", name, numbers, count);
}

void log_debug(Seat& seat, const char* line, uint32_t length) noexcept {
    if (!seat.log_open || line == nullptr || length == 0)
        return;
    if (seat.debug_shapes >= debug_shapes_per_turn) {
        ++seat.debug_dropped;
        return;
    }
    ++seat.debug_shapes;
    log_append(seat, line, length);
    log_append(seat, "\n", 1);
}

void log_pause(Seat& seat, const char* line, uint32_t length) noexcept {
    if (!seat.log_open || line == nullptr || length == 0)
        return;
    if (seat.debug_pauses >= debug_pauses_per_turn) {
        ++seat.debug_pauses_dropped;
        return;
    }
    ++seat.debug_pauses;
    log_append(seat, line, length);
    log_append(seat, "\n", 1);
}

void log_own_integer(Seat& seat, int64_t low, int64_t high, int64_t value) noexcept {
    if (!seat.log_open)
        return;
    char storage[128];
    const int wrote = std::snprintf(
        storage,
        sizeof storage,
        "own-draw %lld %lld %lld\n",
        static_cast<long long>(low),
        static_cast<long long>(high),
        static_cast<long long>(value)
    );
    log_append_written(seat, storage, wrote, static_cast<uint32_t>(sizeof storage));
}

void log_own_float(Seat& seat, uint64_t bits) noexcept {
    if (!seat.log_open)
        return;
    char storage[64];
    const int wrote = std::snprintf(
        storage, sizeof storage, "own-draw float %016llx\n", static_cast<unsigned long long>(bits)
    );
    log_append_written(seat, storage, wrote, static_cast<uint32_t>(sizeof storage));
}

void log_order(Seat& seat, const char* name, const int64_t* numbers, uint32_t count) noexcept {
    log_words(seat, "order", name, numbers, count);
}

void log_played_order(Seat& seat, const PlayedOrder& order) noexcept {
    if (!seat.log_open || order.name == nullptr)
        return;
    const std::string_view name = order.name;
    LogEntry entry{};
    entry.slot = order.slot;
    entry.x = order.x;
    entry.y = order.y;
    entry.z = order.z;
    entry.flag = order.queued ? 1 : 0;
    if (order.has_point && (name == "move" || name == "patrol")) {
        entry.kind = name == "move" ? LogKind::move : LogKind::patrol;
    } else if (order.has_point && name == "attack_point") {
        entry.kind = LogKind::attack_point;
    } else if (name == "attack" && order.target >= 0) {
        entry.kind = LogKind::attack;
        entry.extra = static_cast<uint16_t>(order.target);
    } else if (name == "activate") {
        entry.kind = LogKind::on;
        entry.flag = order.flag ? 1 : 0;
    } else if (name == "build" || name == "queue") {
        entry.kind = name == "build" ? LogKind::build : LogKind::queue_order;
        entry.extra =
            static_cast<uint16_t>(order.type >= 0 ? order.type : type_named(seat, order.detail));
        entry.count = order.number;
    } else {
        log_other_order(seat, order);
        return;
    }
    log_entry(seat, entry);
}

} // namespace oa::sim::brains
