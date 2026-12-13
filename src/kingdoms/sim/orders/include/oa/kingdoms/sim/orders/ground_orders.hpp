// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Standing, cloak, park, and ground move orders.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Standing, cloak, park, and ground move orders. Not implemented yet.
inline constexpr std::array<std::string_view, 22> ground_orders_not_implemented = {
    "sim_try_vtol_land_if_can",
    "sim_order_be_carried",
    "sim_order_make_selectable",
    "sim_order_wait_for_attack",
    "sim_order_wait",
    "sim_order_build_weapon_and_self_destruct",
    "sim_order_stop",
    "sim_order_self_destruct_fg",
    "sim_order_paralyze",
    "sim_order_get_built",
    "sim_order_attack_no_move",
    "sim_order_activate",
    "sim_order_deactivate",
    "sim_order_cloak_on",
    "sim_order_cloak_off",
    "sim_order_standing_move_order",
    "sim_order_standing_fire_order",
    "sim_order_attack_kamikaze",
    "sim_order_standby_wander_and_move_ground_formation",
    "sim_order_move_ground_formation_standby",
    "sim_order_move_ground",
    "sim_order_park",
};

} // namespace oa::kingdoms::sim::orders
