// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/console/message_ring.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>

namespace {

// clang-format off
// Reference cases, generated: set rqmmprsyhk, 6 cases. Do not edit by hand.
enum RingResetBuffer : int8_t { ring_reset_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RingResetRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RingResetCase {
    uint16_t game_write{};
    uint16_t game_read{};
    RingResetRef world{};
    /// Index into ring_reset_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr RingResetCase ring_reset_cases[] = {
    {0u, 0u, {ring_reset_game, 0}, 0, 0},
    {0u, 29u, {ring_reset_game, 0}, 0, 1},
    {29u, 0u, {ring_reset_game, 0}, 1, 1},
    {8u, 18u, {ring_reset_game, 0}, 2, 2},
    {21u, 21u, {ring_reset_game, 0}, 4, 2},
    {65535u, 256u, {ring_reset_game, 0}, 6, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RingResetChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RingResetChange ring_reset_changes[] = {
    {ring_reset_game, 12396, 0x00},
    {ring_reset_game, 12394, 0x00},
    {ring_reset_game, 12394, 0x00},
    {ring_reset_game, 12396, 0x00},
    {ring_reset_game, 12394, 0x00},
    {ring_reset_game, 12396, 0x00},
    {ring_reset_game, 12394, 0x00},
    {ring_reset_game, 12395, 0x00},
    {ring_reset_game, 12397, 0x00},
};
// End of reference cases rqmmprsyhk.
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
