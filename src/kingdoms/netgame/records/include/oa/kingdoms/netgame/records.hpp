// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms network records. Each unit is declared in its own header. This
// header publishes the lengths and phases a Kingdoms match accepts, and the
// names of the routines that are not implemented yet.
#pragma once

#include "oa/kingdoms/netgame/records/delivery.hpp"
#include "oa/kingdoms/netgame/records/directed_records.hpp"
#include "oa/kingdoms/netgame/records/directory_walk.hpp"
#include "oa/kingdoms/netgame/records/feature_rows.hpp"
#include "oa/kingdoms/netgame/records/lobby_lists.hpp"
#include "oa/kingdoms/netgame/records/map_tiles.hpp"
#include "oa/kingdoms/netgame/records/session_records.hpp"
#include "oa/kingdoms/netgame/records/setup_records.hpp"
#include "oa/kingdoms/netgame/records/status_records.hpp"
#include "oa/kingdoms/netgame/records/transfer_records.hpp"
#include "oa/kingdoms/netgame/records/unit_records.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <string_view>

namespace oa::kingdoms::netgame::records {

/// Named routines of this module that have no body yet.
inline constexpr std::size_t not_implemented_count =
    map_tile_not_implemented.size() + feature_row_not_implemented.size() +
    lobby_list_not_implemented.size() + setup_not_implemented.size() +
    session_not_implemented.size() + status_not_implemented.size() +
    directed_not_implemented.size() + unit_record_not_implemented.size() +
    directory_not_implemented.size() + delivery_not_implemented.size();

static_assert(not_implemented_count == 13);

/// One slot per type byte.
inline constexpr std::size_t record_slot_count = 0x2f;

/// Lengths, phases, and the accepted type range.
struct RecordNumbers {
    uint16_t length[record_slot_count]{};
    uint8_t phase[record_slot_count]{};
    uint8_t first_type{};
    uint8_t last_type{};
    uint8_t self_sized_first{};
    uint8_t self_sized_last{};
};

/// Lengths and phases a Kingdoms match accepts: types 0x02..0x2e, self-sized 0x2c..0x2e.
[[nodiscard]] constexpr RecordNumbers kingdoms_record_layout() noexcept {
    constexpr uint16_t lengths[] = {
        0, 0, 9, 3, 0,  299, 31,  7,  9, 11, 35, 14, 6,  8, 22, 6, 4, 4,  5, 21, 1, 2, 2, 2,
        3, 6, 5, 9, 51, 5,   157, 10, 6, 10, 5,  17, 26, 3, 3,  5, 6, 15, 2, 0,  3, 3, 4,
    };
    constexpr uint8_t phases[] = {
        0, 0, 3, 3, 0, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 2, 3, 3,
        3, 3, 3, 3, 1, 1, 3, 3, 3, 3, 1, 3, 3, 3, 3, 3, 2, 2, 2, 0, 2, 1, 1,
    };
    static_assert(sizeof lengths / sizeof lengths[0] == record_slot_count);
    static_assert(sizeof phases / sizeof phases[0] == record_slot_count);
    RecordNumbers layout{};
    layout.first_type = 0x02;
    layout.last_type = 0x2e;
    layout.self_sized_first = 0x2c;
    layout.self_sized_last = 0x2e;
    for (std::size_t type = 0; type < record_slot_count; ++type) {
        layout.length[type] = lengths[type];
        layout.phase[type] = phases[type];
    }
    return layout;
}

/// Names of the routines declared here and not implemented yet, in unit order.
[[nodiscard]] inline std::span<const std::string_view> not_implemented_routines() noexcept {
    static const auto names = [] {
        std::array<std::string_view, not_implemented_count> out{};
        std::size_t n = 0;
        auto add = [&](const auto& part) {
            for (const std::string_view name : part)
                out[n++] = name;
        };
        add(map_tile_not_implemented);
        add(feature_row_not_implemented);
        add(lobby_list_not_implemented);
        add(setup_not_implemented);
        add(session_not_implemented);
        add(status_not_implemented);
        add(directed_not_implemented);
        add(unit_record_not_implemented);
        add(directory_not_implemented);
        add(delivery_not_implemented);
        return out;
    }();
    return names;
}

/// Prints `not implemented:` and the name, then ends the program.
[[noreturn]] inline void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::netgame::records
