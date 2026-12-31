// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The local seat's pool fills to its cap, and the same gap is added to the total.
#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>

namespace {

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/ui/console/tests/cases/console-atm_test.txt"};

enum FillLocalPoolBuffer : int8_t { fill_local_pool_game, fill_local_pool_pool };

struct FillLocalPoolCase {
    const char* name{};
    uint32_t unused{};
    uint8_t game_local_seat{};
    oa::test::Ref game_pool0{};
    oa::test::Ref game_pool1{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_cap{};
    /// Bit pattern.
    uint64_t pool_total{};
    oa::test::Ref game_ptr{};
    /// Index into fill_local_pool_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& fill_local_pool_cases = reference_file.cases<FillLocalPoolCase, 4>("fill_local_pool");
inline const auto& fill_local_pool_changes = reference_file.changes<11>("fill_local_pool");

// clang-format on

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayerPool;
using oa::kingdoms::ui::console::CommandContext;
using oa::kingdoms::ui::console::CommandLine;
using oa::kingdoms::ui::console::console_fill_local_pool;

/// The pool reference the case stores for the local seat, or null when that seat has none.
const oa::test::Ref* seat_pool(const FillLocalPoolCase& c) {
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

// Under console.atm-amount the command gives its amount, and no more than the room left.
void check_amount() {
    oa::data::match_rules::MatchRules rules{};
    rules.console.atm_amount.enabled = true;
    rules.console.atm_amount.amount = 1000;
    auto storage = std::make_unique<KingdomsGame>();
    CommandContext state{*storage};
    std::array<KingdomsPlayerPool, 1> pools{};
    pools[0].cap = 1500;
    state.pools = pools;
    state.rules = &rules;
    state.game.players[0].float_object = 1;
    CommandLine line{};
    console_fill_local_pool(state, line);
    OA_CHECK(pools[0].level == 1000 && pools[0].total == 1000);
    console_fill_local_pool(state, line);
    OA_CHECK(pools[0].level == 1500 && pools[0].total == 1500);
}

} // namespace

int main() {
    check_fill();
    check_amount();
    return oa::test::check_exit_status();
}
