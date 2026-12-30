// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/console/message_ring.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>

namespace {

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/ui/console/tests/cases/message_ring_test.txt"};

enum RingResetBuffer : int8_t { ring_reset_game };

struct RingResetCase {
    uint16_t game_write{};
    uint16_t game_read{};
    oa::test::Ref world{};
    /// Index into ring_reset_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& ring_reset_cases = reference_file.cases<RingResetCase, 6>("ring_reset");
inline const auto& ring_reset_changes = reference_file.changes<9>("ring_reset");

// clang-format on

void reset_cursors() {
    using oa::kingdoms::KingdomsGame;
    for (const auto& c : ring_reset_cases) {
        std::array<uint8_t, sizeof(KingdomsGame)> bytes{};
        bytes.fill(0xa5);
        auto game = std::bit_cast<KingdomsGame>(bytes);
        game.ring_write = c.game_write;
        game.ring_read = c.game_read;
        std::memcpy(bytes.data(), &game, bytes.size());
        for (const auto& change :
             std::span{ring_reset_changes}.subspan(c.first_change, c.change_count))
            bytes[change.offset] = change.value;
        oa::kingdoms::ui::console::clear_message_ring(game);
        OA_CHECK(std::memcmp(&game, bytes.data(), bytes.size()) == 0);
    }
}

} // namespace

int main() {
    reset_cursors();
    return oa::test::check_exit_status();
}
