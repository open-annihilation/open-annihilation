// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/visibility.hpp"
#include "oa/sim/sight.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::visibility {

void refill_sight(
    KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    KingdomsUnit* units_begin,
    KingdomsUnit* units_end,
    const SightBuffers& buffers,
    SightQueue& queue,
    const SightHooks& hooks
) {
    // Four tiles share a mapped word. An odd tile count can leave a final byte.
    const auto tiles =
        static_cast<uint32_t>(game.map_tiles_x) * static_cast<uint32_t>(game.map_tiles_y);
    const auto bytes = (tiles * uint32_t{sizeof(uint16_t)}) / 4u;
    const auto count = units_end ? static_cast<std::size_t>(units_end - units_begin) + 1 : 0;
    oa::sim::sight::refill(
        {reinterpret_cast<std::byte*>(buffers.grid), bytes},
        settings.mapping_on != 0,
        settings.los_on != 0,
        std::span{game.players, OA_KINGDOMS_PLAYER_COUNT},
        [&](std::size_t index, const KingdomsPlayer& seat) -> std::span<uint8_t> {
            if (!seat.occupied || seat.status < 1 || seat.status > 3 ||
                seat.index == OA_KINGDOMS_PLAYER_COUNT)
                return {};
            return {buffers.los[index], seat.los_size};
        },
        std::span{units_begin, count},
        [](const KingdomsUnit& unit) { return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0; },
        [&](std::size_t, KingdomsUnit& unit) {
            if (!hooks.definition)
                not_implemented("definition");
            const auto* def = hooks.definition(hooks.context, unit.def);
            if (!def)
                not_implemented("definition");
            fill_sight_record(unit, *def, game, hooks);
        }
    );
    clear_pending_sights(queue);
    const auto make = [&]() -> SightRefreshObject& {
        if (!hooks.make_object)
            not_implemented("make_object");
        auto* object = hooks.make_object(hooks.context);
        if (!object)
            not_implemented("make_object");
        return *object;
    };
    make().mark = sight_refresh_mark;
    auto& second = make();
    if (!hooks.arm_object)
        not_implemented("arm_object");
    hooks.arm_object(hooks.context, second);
    auto& third = make();
    if (!hooks.finish_object)
        not_implemented("finish_object");
    hooks.finish_object(hooks.context, third);
}

} // namespace oa::kingdoms::sim::visibility
