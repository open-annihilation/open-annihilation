// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Queues a brain's order on the match. The play callback in brain_play.cpp
// is the caller a running match uses.
#include "oa/kingdoms/app/brain_order.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/sim/orders/order_text.hpp"

#include <cstring>

namespace oa::kingdoms::app {
namespace {

constexpr const char* special_attack = "AttackSpecial";

/// A mobile build, a flying build, or a factory queue. The order's count is
/// the unit to build, as the match's own build orders store it.
bool build_command(const char* command) {
    return std::strcmp(command, "MobileBuild") == 0 ||
           std::strcmp(command, "VTOL_MobileBuild") == 0 ||
           std::strcmp(command, "BuildingBuild") == 0;
}

/// A factory queue: the build menu's count change, not an order at a point.
bool factory_command(const char* command) {
    return std::strcmp(command, "BuildingBuild") == 0;
}

/// The definition index a build order stores in its count.
///
/// A positive `type` is that index. Otherwise `detail` is the unit name, matched
/// the way the match finds a unit by name: the definition's id, and never the
/// empty first slot. Zero means the type is not in the table.
int32_t build_type_index(const BrainOrderRequest& order) {
    if (order.type > 0) {
        if (order.def_count > 0 && order.type >= order.def_count)
            return 0;
        if (order.defs == nullptr || order.type >= order.def_count)
            return order.type;
        const KingdomsUnitDef def = order.defs[order.type];
        const uint16_t id = def.id;
        return id != 0 ? static_cast<int32_t>(id) : order.type;
    }
    if (order.detail == nullptr || order.detail[0] == '\0' || order.defs == nullptr)
        return 0;
    const int count = order.def_count > 0 ? order.def_count : 0;
    for (int index = 1; index < count; ++index) {
        const KingdomsUnitDef def = order.defs[index];
        const uint16_t id = def.id;
        if (id == 0)
            continue;
        char key[0x21];
        std::memcpy(key, def.unitname, 0x20);
        key[0x20] = '\0';
        if (oa::formats::tdf::compare_nocase(key, order.detail) != 0)
            continue;
        return static_cast<int32_t>(id);
    }
    return 0;
}

/// Whether the builder's build menu holds `id`, read the way the match's
/// build orders read it. A list the table does not hold refuses the build.
bool on_build_menu(const BrainOrderRequest& order, int32_t id) {
    if (order.builder == nullptr)
        return false;
    const KingdomsUnitDef& def = *order.builder;
    const std::size_t first = static_cast<std::size_t>(def.build_list_b) - 1u;
    if (def.build_list_b == 0 || first >= order.products.size() ||
        def.build_list_a > order.products.size() - first)
        return false;
    const std::span<const uint16_t> menu = order.products.subspan(first, def.build_list_a);
    const std::span<const int16_t> ids{reinterpret_cast<const int16_t*>(menu.data()), menu.size()};
    return sim::orders::build_list_has_type(def, ids, id) != 0;
}

/// The kind the build menu changes for this unit: a factory's building
/// build, or a builder's mobile build, flying or not.
const char* build_menu_command(const KingdomsUnit& unit, const KingdomsUnitDef& def) {
    if (unit.motion == 0)
        return "BuildingBuild";
    return (def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0 ? "VTOL_MobileBuild" : "MobileBuild";
}

} // namespace

bool has_special_weapon(const KingdomsUnit& unit, const KingdomsUnitDef& definition) {
    constexpr uint32_t special_slot = 2;
    constexpr uint32_t selected_shift = 30;
    const uint32_t selected = unit.flags & OA_KINGDOMS_UNIT_WEAPON_SELECT;
    const bool selects = (definition.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) != 0 &&
                         selected < OA_KINGDOMS_UNIT_WEAPON_SELECT;
    return unit.weapons[selects ? selected >> selected_shift : special_slot].weapon != 0;
}

bool issue_brain_order(
    sim::orders::OrderQueueEnv& queue,
    KingdomsUnit* units,
    int unit_count,
    int player,
    const BrainOrderRequest& order
) {
    if (player < 0 || player >= OA_KINGDOMS_PLAYER_COUNT)
        return false;
    if (units == nullptr || order.unit_slot < 0 || order.unit_slot >= unit_count)
        return false;
    if (order.command == nullptr)
        return false;
    KingdomsUnit& unit = units[order.unit_slot];
    if (unit.seat != static_cast<oa_ref32>(player + 1))
        return false;
    if (queue.hooks.kind_for_name == nullptr)
        return false;
    const char* command = order.command;
    int32_t count = order.value;
    int32_t extra = 0;
    if (build_command(command)) {
        count = build_type_index(order);
        if (count == 0 || !on_build_menu(order, count))
            return false;
        if (factory_command(command)) {
            // The build menu's count change, on the kind its button changes.
            // A unit still being built has no build menu.
            if (order.pieces == nullptr || order.value == 0 || unit.build_remaining != 0)
                return false;
            const uint8_t changed = queue.hooks.kind_for_name(
                queue.hooks.context, build_menu_command(unit, *order.builder)
            );
            if (changed == 0)
                return false;
            sim::orders::sim_adjust_piece_count(
                unit, changed, static_cast<uint32_t>(count), order.value, *order.pieces
            );
            return true;
        }
        // One mobile build is a single unit, and its facing stays out of the
        // count: the count is the type. A flying builder builds as it flies.
        if ((order.builder->trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0)
            command = "VTOL_MobileBuild";
        extra = 1;
    }
    if (std::strcmp(command, special_attack) == 0 &&
        (order.builder == nullptr || !has_special_weapon(unit, *order.builder)))
        return false;
    const uint8_t kind = queue.hooks.kind_for_name(queue.hooks.context, command);
    if (kind == 0)
        return false;
    KingdomsUnit* target = nullptr;
    if (order.has_target && order.target_slot >= 0 && order.target_slot < unit_count)
        target = &units[order.target_slot];
    int32_t where[3] = {order.x, order.y, order.z};
    sim::orders::order_issue_built(
        kind,
        0,
        unit,
        target,
        order.has_point ? where : nullptr,
        count,
        extra,
        1,
        0,
        nullptr,
        nullptr,
        queue
    );
    return true;
}

} // namespace oa::kingdoms::app
