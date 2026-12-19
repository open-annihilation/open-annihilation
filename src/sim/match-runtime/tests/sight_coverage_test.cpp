// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Changing one visibility rule at a time, and overlapping remembered stamps.
#include "combat_fixture.hpp"
#include "oa/test/check.hpp"

namespace {
namespace visibility = oa::sim::visibility_state;

void check_rule_change() {
    combat_fixture::Fixture f;
    auto& game = f.match->state().game;
    game.visibility_flags = 2;
    f.spawn(0, 64, 64);
    f.spawn(1, 192, 192);
    auto& grid = f.match->sight_mutable();
    f.match->reset_sight_buffers(true);
    OA_CHECK(grid.player_bits.front() == 0xffff && grid.player_bits.back() == 0xffff);
    OA_CHECK(grid.coverage[18] == 1 && grid.coverage[54] == 0);
    OA_CHECK(f.match->player_coverage(1)[54] == 1);
    game.visibility_flags = 1;
    f.match->reset_sight_buffers(true);
    OA_CHECK(grid.player_bits.front() == 0 && grid.player_bits.back() == 0);
    OA_CHECK(grid.coverage[0] == 1 && grid.coverage[54] == 1);
    OA_CHECK(f.match->player_coverage(1)[0] == 1);
    OA_CHECK(f.match->player_coverage(9)[0] == 0);
    grid.player_bits.back() = 0x400;
    f.match->reset_sight_buffers(false);
    OA_CHECK(grid.player_bits.back() == 0x400);
}

void check_overlapping_stamps() {
    combat_fixture::Fixture f;
    auto& grid = f.match->sight_mutable();
    visibility::SightContext context{};
    context.grid = &grid;
    context.coverage[0] = grid.coverage;
    context.masks = f.masks;
    context.visibility_flags = 2;
    visibility::EyeballMemory memory;
    for (int i = 0; i < 20; ++i)
        visibility::remember_sight(memory, {}, 160, 1, i, 100, context);
    OA_CHECK(memory.count == 20 && grid.coverage[0] == 20);
    OA_CHECK(!visibility::remembered_sight_expired(memory.slots[19], 119));
    OA_CHECK(visibility::remembered_sight_expired(memory.slots[19], 120));
    visibility::expire_remembered_sight(memory, 119, false, context);
    OA_CHECK(memory.count == 1 && grid.coverage[0] == 1 && memory.slots[0].expiry == 119);
    OA_CHECK(visibility::compact_remembered_sight(memory, 119) == 1);
    OA_CHECK(visibility::compact_remembered_sight(memory, 120) == 0);
    visibility::expire_remembered_sight(memory, 120, true, context);
    OA_CHECK(memory.count == 0 && grid.coverage[0] == 0);
    // An empty queue may still contain a stamp whose deadline has not passed.
    OA_CHECK(visibility::compact_remembered_sight(memory, 119) == 0);
    memory.count = -1;
    visibility::expire_remembered_sight(memory, 120, false, context);
    OA_CHECK(memory.count == -1);
    visibility::expire_remembered_sight(memory, 120, true, context);
    OA_CHECK(memory.count == 0);
}

// Another player's coverage is made the first time a stamp counts for that
// player, or a refill fills an active player's grid; until then the player
// reads zero counts, and a player that never plays has no grid.
void check_coverage_made_when_counted() {
    combat_fixture::Fixture f;
    auto& game = f.match->state().game;
    game.visibility_flags = 2;
    const auto cells = f.match->sight().coverage.size();
    const auto grid_bytes = cells * sizeof(uint16_t);
    // Only the zero grid the players without a grid read.
    OA_CHECK(f.match->coverage_grid_bytes() == grid_bytes);
    const auto unmade = f.match->player_coverage(1);
    OA_CHECK(unmade.size() == cells);
    bool zero = true;
    for (const auto count : unmade)
        zero = zero && count == 0;
    OA_CHECK(zero);
    f.spawn(0, 64, 64);
    f.spawn(1, 192, 192);
    f.match->reset_sight_buffers(true);
    OA_CHECK(f.match->coverage_grid_bytes() == 2 * grid_bytes);
    OA_CHECK(f.match->player_coverage(1)[54] == 1);
    OA_CHECK(f.match->player_coverage(1).data() != f.match->player_coverage(9).data());
    OA_CHECK(f.match->player_coverage(9)[54] == 0);
    // The viewpoint's counts are the sight grid's own.
    OA_CHECK(f.match->player_coverage(0).data() == f.match->sight().coverage.data());
}

} // namespace

int main() {
    check_rule_change();
    check_overlapping_stamps();
    check_coverage_made_when_counted();
    return oa::test::check_exit_status();
}
