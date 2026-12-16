// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_motion.hpp"

#include "oa/kingdoms/sim/orders.hpp"

#include <bit>

namespace oa::kingdoms::app {
namespace {
MatchFormations& match_rows(void* context) {
    return *static_cast<MatchFormations*>(context);
}
} // namespace

sim::movement::Navigator* MatchFormations::waypoint(oa_ref32 ref) const {
    auto& store = env.motion;
    if (ref && ref <= store.paths.size())
        return &store.paths[ref - 1];
    // Remote ground paths and both flyer pools have no waypoint marks.
    const auto last = store.paths.size() + store.remote_paths.size() + store.local_flyers.size() +
                      store.remote_flyers.size();
    if (!ref || ref > last)
        sim::orders::not_implemented("formation navigator");
    return nullptr;
}

void MatchFormations::scan() {
    // The same packed rows have different names in the two interfaces.
    // Preserve cross-seat changes until both walks have finished.
    for (std::size_t i = 0; i < seats; ++i)
        movement[i] = std::bit_cast<sim::orders::FormationSlots>(membership[i]);
    sim::orders::FormationHooks hooks{};
    hooks.context = this;
    hooks.units = [](void* context, const KingdomsPlayer& seat) -> sim::map::UnitWindow {
        auto& world = match_rows(context).env;
        if (seat.units_begin > seat.units_end || (!seat.units_begin && !seat.units_end))
            return {};
        if (seat.units_end >= static_cast<oa_ref32>(world.unit_count))
            sim::orders::not_implemented("formation unit window");
        return {world.units + seat.units_begin, world.units + seat.units_end};
    };
    hooks.player = [](void* context, oa_ref32 ref) -> const KingdomsPlayer* {
        return ref && ref <= seats ? &match_rows(context).env.game->players[ref - 1] : nullptr;
    };
    hooks.slots = [](void* context, oa_ref32 ref) -> sim::orders::FormationSlots* {
        if (!ref || (ref - 1) % sizeof(Squads))
            return nullptr;
        const auto index = (ref - 1) / sizeof(Squads);
        return index < seats ? &match_rows(context).movement[index] : nullptr;
    };
    hooks.definition = [](void* context, oa_ref32 ref) -> const KingdomsUnitDef* {
        const auto& world = match_rows(context).env;
        return ref < static_cast<oa_ref32>(world.def_count) ? world.defs + ref : nullptr;
    };
    hooks.order = [](void* context, oa_ref32 ref) -> const sim::orders::KingdomsOrder* {
        return match_rows(context).order(ref);
    };
    hooks.motion = [](void* context, oa_ref32 ref) -> const sim::movement::Motion* {
        auto& store = match_rows(context).env.motion;
        return ref && ref <= static_cast<oa_ref32>(store.capacity) ? store.blocks + (ref - 1)
                                                                   : nullptr;
    };
    hooks.navigator = [](void* context, oa_ref32 ref) -> sim::movement::Navigator* {
        return match_rows(context).waypoint(ref);
    };
    sim::orders::sim_scan_live_units(*env.game, hooks);
    for (std::size_t i = 0; i < seats; ++i)
        membership[i] = std::bit_cast<Squads>(movement[i]);
}

} // namespace oa::kingdoms::app
