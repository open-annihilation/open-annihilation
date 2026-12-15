// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/visibility.hpp"
#include "oa/sim/sight.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::visibility {
namespace {

/// Removes the selected player's sight disk without marking explored ground.
void stamp_sight(KingdomsSight& sight, const KingdomsGame& game, const SightHooks& hooks) {
    const uint32_t index = sight.selected_seat - 1u;
    if (index >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("selected sight player");
    const auto& buffers = hooks.buffers;
    map::stamp_sight_disk(
        sight,
        game.players[index],
        buffers.los[index],
        game,
        buffers.grid,
        buffers.heights,
        0,
        0,
        hooks.area_sight
    );
}

} // namespace

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

std::span<const std::string_view> not_implemented() noexcept {
    return {};
}

void queue_sight_stamp(
    KingdomsUnit& unit,
    int32_t delay,
    const KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    SightQueue& queue,
    const SightHooks& hooks
) {
    if (settings.los_on == 0)
        return;
    if (queue.count < pending_sight_limit) {
        const int32_t index = queue.count;
        queue.count = queue.count + 1;
        queue.entries[index] = unit.sight;
        queue.entries[index].deadline = oa::sim::sight::deadline(game.sim_tick, delay);
        unit.sight.live = 0;
        return;
    }
    stamp_sight(unit.sight, game, hooks);
}

void expire_sight_queue(SightQueue& queue, const KingdomsGame& game, const SightHooks& hooks) {
    oa::sim::sight::expire(
        queue.entries,
        queue.count,
        game.sim_tick,
        false,
        [](const KingdomsSight& sight) { return sight.deadline; },
        [&](KingdomsSight& sight) { stamp_sight(sight, game, hooks); }
    );
}

void retarget_sight(
    KingdomsSight& sight, oa_ref32 selected_seat, const KingdomsGame& game, const SightHooks& hooks
) {
    if (sight.live != 0)
        stamp_sight(sight, game, hooks);
    sight.selected_seat = selected_seat;
}

} // namespace oa::kingdoms::sim::visibility
