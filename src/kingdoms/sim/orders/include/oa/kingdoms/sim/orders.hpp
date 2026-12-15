// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Orders given to Kingdoms units. Each unit lists the routines that are not
// implemented yet. This header publishes those names. Ground orders, builder
// squads, the VTOL formation orders, the landing orders, the piece queue, nearby-unit gathering, and
// the order queue, and the VTOL build orders declare their routines; the other units only name them.
#pragma once

#include "oa/kingdoms/sim/orders/ground_orders.hpp"
#include "oa/kingdoms/sim/orders/chase_orders.hpp"
#include "oa/kingdoms/sim/orders/reclaim_orders.hpp"
#include "oa/kingdoms/sim/orders/builder_squads.hpp"
#include "oa/kingdoms/sim/orders/builder_tick.hpp"
#include "oa/kingdoms/sim/orders/build_sites.hpp"
#include "oa/kingdoms/sim/orders/build_queue.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"
#include "oa/kingdoms/sim/orders/vtol_formation.hpp"
#include "oa/kingdoms/sim/orders/vtol_flight.hpp"
#include "oa/kingdoms/sim/orders/landing_orders.hpp"
#include "oa/kingdoms/sim/orders/air_patrol.hpp"
#include "oa/kingdoms/sim/orders/air_strike.hpp"
#include "oa/kingdoms/sim/orders/vtol_build.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/order_commands.hpp"
#include "oa/kingdoms/sim/orders/order_choice.hpp"
#include "oa/kingdoms/sim/orders/placement.hpp"
#include "oa/kingdoms/sim/orders/squad_slots.hpp"
#include "oa/kingdoms/sim/orders/order_text.hpp"
#include "oa/kingdoms/sim/orders/formation_span.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/order_reach.hpp"
#include "oa/kingdoms/sim/orders/construction_orders.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/kingdoms/sim/orders/seat_orders.hpp"
#include "oa/kingdoms/sim/orders/seat_grids.hpp"
#include "oa/kingdoms/sim/orders/command_dispatch.hpp"

#include <array>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Orders shared by several handlers that still need a home in this module.
inline constexpr std::array<std::string_view, 6> unassigned_order_calls{
    "sim_advance_build_remaining",
    "sim_mark_unless_script_bit",
    "sim_find_named_index",
    "sim_named_record_at",
    "sim_replace_bound_object",
    "sim_send_local_unit_chat",
};

/// Named routines of this module that have no body yet.
inline constexpr std::size_t not_implemented_count =
    ground_orders_not_implemented.size() + chase_orders_not_implemented.size() +
    reclaim_orders_not_implemented.size() + builder_squads_not_implemented.size() +
    builder_tick_not_implemented.size() + build_sites_not_implemented.size() +
    build_queue_not_implemented.size() + nearby_units_not_implemented.size() +
    vtol_formation_not_implemented.size() + vtol_flight_not_implemented.size() +
    landing_orders_not_implemented.size() + air_patrol_not_implemented.size() +
    air_strike_not_implemented.size() + vtol_build_not_implemented.size() +
    order_queue_not_implemented.size() + order_commands_not_implemented.size() +
    order_choice_not_implemented.size() + placement_not_implemented.size() +
    squad_slots_not_implemented.size() + order_text_not_implemented.size() +
    formation_span_not_implemented.size() + issue_orders_not_implemented.size() +
    order_reach_not_implemented.size() + construction_orders_not_implemented.size() +
    order_pieces_not_implemented.size() + seat_orders_not_implemented.size() +
    seat_grids_not_implemented.size() + dispatch_not_implemented.size() +
    unassigned_order_calls.size();

static_assert(not_implemented_count == 18);

/// Names of the routines declared here and not implemented yet, in unit order.
[[nodiscard]] inline std::span<const std::string_view> not_implemented_routines() noexcept {
    static const auto names = [] {
        std::array<std::string_view, not_implemented_count> out{};
        std::size_t n = 0;
        auto add = [&](const auto& part) {
            for (const std::string_view name : part)
                out[n++] = name;
        };
        add(ground_orders_not_implemented);
        add(chase_orders_not_implemented);
        add(reclaim_orders_not_implemented);
        add(builder_squads_not_implemented);
        add(builder_tick_not_implemented);
        add(build_sites_not_implemented);
        add(build_queue_not_implemented);
        add(nearby_units_not_implemented);
        add(vtol_formation_not_implemented);
        add(vtol_flight_not_implemented);
        add(landing_orders_not_implemented);
        add(air_patrol_not_implemented);
        add(air_strike_not_implemented);
        add(vtol_build_not_implemented);
        add(order_queue_not_implemented);
        add(order_commands_not_implemented);
        add(order_choice_not_implemented);
        add(placement_not_implemented);
        add(squad_slots_not_implemented);
        add(order_text_not_implemented);
        add(formation_span_not_implemented);
        add(issue_orders_not_implemented);
        add(order_reach_not_implemented);
        add(construction_orders_not_implemented);
        add(order_pieces_not_implemented);
        add(seat_orders_not_implemented);
        add(seat_grids_not_implemented);
        add(dispatch_not_implemented);
        add(unassigned_order_calls);
        return out;
    }();
    return names;
}

/// Prints `not implemented:` and the routine name, then ends the program.
[[noreturn]] inline void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::sim::orders
