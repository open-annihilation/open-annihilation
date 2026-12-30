// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms network records. Each unit is declared in its own header. This header publishes the
// lengths and phases a Kingdoms match accepts.
#pragma once

#include "oa/kingdoms/netgame/records/delivery.hpp"
#include "oa/kingdoms/netgame/records/directed_records.hpp"
#include "oa/kingdoms/netgame/records/map_tiles.hpp"
#include "oa/kingdoms/netgame/records/session_records.hpp"
#include "oa/kingdoms/netgame/records/setup_records.hpp"
#include "oa/kingdoms/netgame/records/status_records.hpp"
#include "oa/kingdoms/netgame/records/transfer_records.hpp"
#include "oa/kingdoms/netgame/records/unit_records.hpp"

#include "oa/netgame/transport/wire.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace oa::kingdoms::netgame::records {

/// One slot per type byte.
inline constexpr std::size_t record_slot_count = 0x2f;

/// Lengths, phases, and the accepted type range.
using RecordNumbers = oa::netgame::RecordLayout;
static_assert(record_slot_count == oa::netgame::record_layout_count);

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

/// Prints `not implemented:` and the name, then ends the program.
[[noreturn]] inline void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::netgame::records
