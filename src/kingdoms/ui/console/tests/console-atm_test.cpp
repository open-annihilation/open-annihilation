// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The local seat's pool fills to its cap, and the same gap is added to the total.
#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>

namespace {

// clang-format off
// Reference cases, generated: set sgmtjrgspg, 4 cases. Do not edit by hand.
enum FillLocalPoolBuffer : int8_t { fill_local_pool_game, fill_local_pool_pool };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FillLocalPoolRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FillLocalPoolCase {
    const char* name{};
    uint32_t unused{};
    uint8_t game_local_seat{};
    FillLocalPoolRef game_pool0{};
    FillLocalPoolRef game_pool1{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_cap{};
    /// Bit pattern.
    uint64_t pool_total{};
    FillLocalPoolRef game_ptr{};
    /// Index into fill_local_pool_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr FillLocalPoolCase fill_local_pool_cases[] = {
    {"empty seat", 0u, 0u, {fill_local_pool_pool, 0}, {-1, 0}, 0x00000000u, 0x3f800000u, 0x0000000000000000ull, {fill_local_pool_game, 0}, 0, 4},
    {"already full", 0u, 0u, {fill_local_pool_pool, 0}, {-1, 0}, 0x3f800000u, 0x3f800000u, 0x4014000000000000ull, {fill_local_pool_game, 0}, 4, 0},
    {"partial", 0u, 0u, {fill_local_pool_pool, 0}, {-1, 0}, 0x40600000u, 0x41280000u, 0x0000000000000000ull, {fill_local_pool_game, 0}, 4, 4},
    {"second seat", 0u, 1u, {-1, 0}, {fill_local_pool_pool, 0}, 0x40000000u, 0x41000000u, 0x3ff0000000000000ull, {fill_local_pool_game, 0}, 8, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FillLocalPoolChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FillLocalPoolChange fill_local_pool_changes[] = {
    {fill_local_pool_pool, 2, 0x80},
    {fill_local_pool_pool, 3, 0x3f},
    {fill_local_pool_pool, 30, 0xf0},
    {fill_local_pool_pool, 31, 0x3f},
    {fill_local_pool_pool, 2, 0x28},
    {fill_local_pool_pool, 3, 0x41},
    {fill_local_pool_pool, 30, 0x1c},
    {fill_local_pool_pool, 31, 0x40},
    {fill_local_pool_pool, 3, 0x41},
    {fill_local_pool_pool, 30, 0x1c},
    {fill_local_pool_pool, 31, 0x40},
};
// End of reference cases sgmtjrgspg.
// clang-format on

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayerPool;
using oa::kingdoms::ui::console::CommandContext;
using oa::kingdoms::ui::console::CommandLine;
using oa::kingdoms::ui::console::console_fill_local_pool;

/// The pool reference the case stores for the local seat, or null when that seat has none.
const FillLocalPoolRef* seat_pool(const FillLocalPoolCase& c) {
    if (c.game_local_seat == 0)
        return &c.game_pool0;
    if (c.game_local_seat == 1)
        return &c.game_pool1;
    return nullptr;
}

void check_fill() {
    constexpr std::size_t image_bytes = 32;
    for (const auto& c : fill_local_pool_cases) {
        std::array<uint8_t, image_bytes> image{};
        std::memcpy(image.data(), &c.pool_level, sizeof c.pool_level);
        std::memcpy(image.data() + sizeof c.pool_level, &c.pool_cap, sizeof c.pool_cap);
        std::memcpy(image.data() + 24, &c.pool_total, sizeof c.pool_total);

        KingdomsPlayerPool pool{};
        std::memcpy(&pool, image.data(), image.size());
        auto storage = std::make_unique<KingdomsGame>();
        CommandContext state{*storage};
        std::array<KingdomsPlayerPool, 1> pools{pool};
        state.pools = pools;
        state.game.local_seat = c.game_local_seat;
        const auto* chosen = seat_pool(c);
        if (chosen && chosen->buffer == fill_local_pool_pool)
            state.game.players[c.game_local_seat].float_object = 1;

        CommandLine line{};
        console_fill_local_pool(state, line);

        std::array<uint8_t, image_bytes> after{};
        std::memcpy(after.data(), &state.pools[0], after.size());
        auto expected = image;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = fill_local_pool_changes[c.first_change + i];
            OA_CHECK(change.buffer == fill_local_pool_pool);
            OA_CHECK(change.offset < expected.size());
            expected[change.offset] = change.value;
        }
        for (std::size_t i = 0; i < after.size(); ++i)
            OA_CHECK(after[i] == expected[i]);
    }
}

} // namespace

int main() {
    check_fill();
    return oa::test::check_exit_status();
}
