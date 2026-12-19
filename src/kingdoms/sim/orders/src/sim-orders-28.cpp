// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choosing and issuing commands, visiting repair targets and looking up damage.
#include "oa/kingdoms/sim/orders/command_dispatch.hpp"

#include "seat_selection.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/orders.hpp"
#include "oa/sim/selection_shared.hpp"

#include <cstdint>

namespace oa::kingdoms::sim::orders {
namespace {

constexpr uint32_t reclaim_excluded = 2;
constexpr double position_scale = 1.0 / 65536.0;
constexpr uint8_t charge_repair = 1;
constexpr int32_t refused = 19;
constexpr int32_t toggle_unit = 15;
constexpr int32_t first_non_order = 17;
constexpr uint8_t plain_order = 1;
constexpr uint32_t selectable = 0x20u;
constexpr uint32_t cycle_visited = 0x40u;
constexpr uint32_t cycle_skipped = 0x80u;
constexpr uint32_t latch_locked = 0x100u;
constexpr uint32_t latched = 0x40u;
constexpr uint32_t repeat_gesture = 4u;
constexpr uint32_t stored_point_armed = 4u;
constexpr uint32_t script_high = 0xffffff00u;

/// Requires the operation on the path that uses it.
template <typename Fn>
Fn require_call(Fn fn, const char* name) {
    if (fn == nullptr)
        not_implemented(name);
    return fn;
}

/// Reads a slot of a table supplied by the match.
template <typename T>
T& entry(std::span<T> records, oa_ref32 index, const char* name) {
    if (index >= records.size())
        not_implemented(name);
    return records[index];
}

using seat_selection::live_free;

/// Accepts zero and unordered build fractions.
bool finished(float fraction) {
    return !(fraction < 0.0f) && !(fraction > 0.0f);
}

/// Subtracts in the position word before widening the signed distance.
double gap(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

/// Clears the selection before the desktop redraws its command panel.
void clear_selection(DispatchEnv& env) {
    (void)env.clear_selected_units(env.game, env.walk);
    require_call(env.hooks.show_desktop, "show_desktop")(env.hooks.context);
}

/// Both a click and a box skip unfinished units and passengers away from an airbase.
bool can_select(const KingdomsUnit& unit, const KingdomsGame& game, const IssueTables& tables) {
    if (!live_free(unit.flags) || (unit.flags & selectable) == 0 ||
        !finished(unit.build_remaining) || unit.occupy_follow != 0)
        return false;
    if (unit.carrier == 0)
        return true;
    const auto& carrier = seat_selection::unit_at(game, tables, unit.carrier);
    return (carrier.flags & OA_KINGDOMS_UNIT_AIRBASE) != 0;
}

/// The shared selection walks update only a unit's flag word.
struct SelectionFlags {
    static uint32_t flags(const KingdomsUnit& unit) noexcept { return unit.flags; }

    static void set_flags(KingdomsUnit& unit, uint32_t flags) noexcept { unit.flags = flags; }
};

/// Start the next selection cycle with the visible local units marked.
void mark_visible(const KingdomsGame& game, const IssueTables& tables) {
    namespace selection = oa::sim::selection_shared;
    if (game.unit_array_begin > game.unit_array_end)
        return;
    auto& first = seat_selection::unit_at(game, tables, game.unit_array_begin);
    const auto& last = seat_selection::unit_at(game, tables, game.unit_array_end);
    const auto count = static_cast<uint32_t>(&last - &first) + 1u;
    selection::clear_flag_bits<KingdomsUnit, SelectionFlags>(
        &first, count, cycle_visited | cycle_skipped, [](const KingdomsUnit& unit) {
            return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0;
        }
    );
    if (game.hot_index <= 0)
        return;
    const auto listed = static_cast<uint32_t>(game.hot_index);
    if (tables.hot_ids == nullptr || listed > tables.hot_capacity)
        not_implemented("hot ids");
    selection::mark_listed<KingdomsUnit, SelectionFlags>(
        tables.hot_ids,
        listed,
        tables.hot_capacity,
        cycle_skipped,
        cycle_visited,
        [&](uint16_t id) { return id != 0 && id < count ? &tables.units[id] : nullptr; },
        [&](const KingdomsUnit& unit) {
            return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && unit.seat_byte == game.local_seat;
        }
    );
}

/// A toggle keeps selected units outside the box. Only a fresh selection speaks.
bool select_in_drag(const OrderGesture& gesture, DispatchEnv& env) {
    auto& game = env.game;
    const auto& tables = env.world.tables;
    int32_t left, right, top, bottom;
    order_drag_rectangle(game, left, right, top, bottom);
    const bool toggle = (gesture.flags & repeat_gesture) != 0;
    const bool fresh = !toggle && env.clear_selected_units(game, env.walk) == 0;
    KingdomsUnit* first = nullptr;
    uint32_t count{};
    (void)seat_selection::seat_run(game, tables, first, count);
    const auto picked = oa::sim::selection_shared::select_where<KingdomsUnit, SelectionFlags>(
        first,
        count,
        toggle,
        k_order_selected,
        [&](const KingdomsUnit& unit) { return can_select(unit, game, tables); },
        [&](const KingdomsUnit& unit) {
            return seat_selection::unit_in_drag_box(game, unit, left, right, top, bottom);
        }
    );
    mark_visible(game, tables);
    if (picked.changed)
        require_call(env.hooks.refresh_selection, "refresh_selection")(env.hooks.context);
    if (picked.selected == 0)
        return false;
    if (fresh) {
        const auto& envs = env.issue.envs;
        if (envs.sound_hooks == nullptr)
            not_implemented("sound_hooks");
        sim_play_order_sound(
            *picked.last,
            toggle_unit,
            envs.sound_override,
            envs.sound_voice,
            std::span(tables.definitions, tables.definition_count),
            *envs.sound_hooks
        );
    }
    return true;
}

/// Issues the command with the stored point for a click or no point for a drag.
void issue(
    DispatchEnv& env, const OrderGesture& gesture, uint32_t command, uint32_t script, bool drag
) {
    auto& game = env.game;
    int32_t point[] = {game.point_x, game.point_z, game.point_y};
    sim_issue_build_or_move(
        game,
        env.world.tables,
        gesture,
        command,
        script,
        drag ? nullptr : point,
        0,
        drag,
        drag,
        env.collected,
        env.local_units,
        env.random_state,
        env.crt_seed,
        env.issue
    );
}

} // namespace

void sim_rebind_if_alive(UnitCallbackNode& node, KingdomsUnit* unit, const RebindHooks& hooks) {
    require_call(hooks.detach, "detach")(hooks.context, node);
    if (unit != nullptr && !live_free(unit->flags))
        unit = nullptr;
    require_call(hooks.attach, "attach")(hooks.context, node, unit);
}

int32_t sim_can_reclaim_target(
    const KingdomsUnit& actor,
    const KingdomsUnit& target,
    std::span<const KingdomsUnitDef> definitions
) {
    if ((entry(definitions, actor.def, "actor definition").capability_flags &
         OA_KINGDOMS_CAP_CAN_RECLAIM) == 0 ||
        (target.flags & k_order_occupancy) == reclaim_excluded ||
        (entry(definitions, target.def, "target definition").capability_flags &
         OA_KINGDOMS_CAP_CAN_CAPTURE) != 0)
        return 0;
    return 1;
}

void sim_visit_repair_target(
    RepairVisit& visit,
    KingdomsUnit& target,
    const OrderCommandWorld& world,
    const RepairVisitHooks& hooks
) {
    auto& actor =
        entry(std::span(world.tables.units, world.tables.unit_count), visit.actor, "repair actor");
    if (actor.type_index == target.type_index || (actor.flags & k_order_occupancy) == 0 ||
        !live_free(target.flags) || !finished(target.build_remaining))
        return;
    const auto& rules = entry(hooks.rules, visit.rules, "area repair");
    const std::span seats(world.players, world.player_count);
    const auto& owner = entry(seats, actor.seat - world.first_player_ref, "repair owner");
    const auto index = entry(seats, target.seat - world.first_player_ref, "target owner").index;
    if (index >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("alliance index");
    if ((owner.allied[index] != 0) == (rules.enemies != 0))
        return;
    if (visit.apply == 0) {
        ++visit.count;
        return;
    }
    const double dz = gap(actor.pos_z, target.pos_z);
    const double dx = gap(actor.pos_x, target.pos_x);
    const double distance = oa::base::game_math::square_root(dx * dx + dz * dz);
    const double ratio = distance * position_scale / rules.radius;
    const double strength = ratio * (1.0 - rules.base) + rules.base;
    const double amount =
        rules.relative != 0 ? (rules.scale - 1.0) * strength + 1.0 : strength * rules.scale;
    const float share = static_cast<float>(amount / static_cast<int32_t>(visit.count));
    (void)require_call(hooks.repair, "sim_apply_scaled_repair")(
        hooks.context, actor, target, share, charge_repair
    );
}

int32_t
sim_best_order_command(uint32_t command, int32_t skip_hover, UnitList selected, DispatchEnv& env) {
    auto& game = env.game;
    KingdomsUnit* target = nullptr;
    if (skip_hover == 0)
        target = require_call(env.issue.hover_unit, "hover_unit")(env.issue.context, game);
    UnitList list{selected.units, 0, selected.capacity};
    require_call(env.hooks.collect, "collect")(env.hooks.context, list);
    if (list.count < 0 || list.count > list.capacity)
        not_implemented("selected units");
    if (target != nullptr) {
        for (int32_t i = 0; i < list.count; ++i) {
            if (list.units[i] == target) {
                list.units[i] = list.units[--list.count];
                break;
            }
        }
    }
    if (list.count != 0) {
        int32_t best = refused;
        for (int32_t i = 0; i < list.count; ++i) {
            const map::CellPoint point{game.point_x, game.point_z, game.point_y};
            const int32_t code = sim_resolve_order_command(
                command,
                *list.units[i],
                target,
                skip_hover == 0 ? &point : nullptr,
                game,
                env.world,
                env.commands
            );
            if (code < best)
                best = code;
        }
        return best;
    }
    if (static_cast<uint8_t>(command) != plain_order || target == nullptr ||
        target->seat_byte != game.local_seat || !can_select(*target, game, env.world.tables))
        return refused;
    return toggle_unit;
}

void sim_latch_command_bit(KingdomsGame& game, uint32_t keep, const DispatchHooks& hooks) {
    if (keep != 0 && (game.command_flags & latch_locked) == 0) {
        game.command_flags |= latched;
        return;
    }
    require_call(hooks.reset, "reset")(hooks.context, game);
}

void sim_issue_or_select(const OrderGesture& gesture, uint32_t script, DispatchEnv& env) {
    const auto& hooks = env.hooks;
    auto& game = env.game;
    if (seat_selection::selected_count(game, env.world.tables) > 0 &&
        order_command_allowed_without_target(game.order_mode, game, env.world, env.commands) != 0) {
        issue(env, gesture, game.order_mode, script & script_high, true);
        sim_latch_command_bit(game, gesture.flags & repeat_gesture, hooks);
        return;
    }
    if (!select_in_drag(gesture, env))
        clear_selection(env);
}

void sim_dispatch_order_command(const OrderGesture& gesture, uint32_t script, DispatchEnv& env) {
    const auto& hooks = env.hooks;
    auto& game = env.game;
    const int32_t cursor = require_call(hooks.cursor, "text_match_resting_cursor")(hooks.context);
    if (cursor == toggle_unit) {
        require_call(hooks.toggle, "toggle")(hooks.context, gesture);
        return;
    }
    if (cursor < first_non_order) {
        issue(env, gesture, game.order_mode, script & script_high, false);
        sim_latch_command_bit(game, gesture.flags & repeat_gesture, hooks);
    } else if (env.world.plain_command_byte == 0 && game.order_mode == plain_order) {
        clear_selection(env);
    }
}

void sim_issue_stored_order(const OrderGesture& gesture, uint32_t script, DispatchEnv& env) {
    if (env.world.plain_command_byte == 0 && (env.game.command_flags & stored_point_armed) != 0)
        issue(env, gesture, plain_order, script & script_high, false);
}

uint32_t
sim_map_lookup_or_word(const KingdomsWeapon& weapon, uint32_t key, const DamageTables& tables) {
    const uint16_t fallback = weapon.damage_default;
    if (weapon.damage == 0)
        return fallback;
    const auto& tree = entry(tables.headers, weapon.damage, "damage header");
    oa_ref32 match = tree.head;
    oa_ref32 cursor = entry(tables.nodes, tree.head, "damage head").parent;
    while (cursor != tree.nil) {
        const auto& node = entry(tables.nodes, cursor, "damage node");
        if (node.hash < key) {
            cursor = node.right;
        } else {
            match = cursor;
            cursor = node.left;
        }
    }
    if (match == tree.head)
        return fallback;
    const auto& found = tables.nodes[match];
    if (key < found.hash)
        return fallback;
    return static_cast<uint32_t>(found.damage);
}

uint32_t sim_lookup_unit_damage(
    const KingdomsWeapon& weapon,
    const KingdomsUnit* unit,
    std::span<const KingdomsUnitDef> definitions,
    const DamageTables& tables
) {
    if (unit == nullptr)
        return 0;
    const auto& definition = entry(definitions, unit->def, "unit definition");
    return sim_map_lookup_or_word(weapon, definition.damage_category, tables);
}

uint32_t sim_lookup_def_word(
    const KingdomsWeapon& weapon, const KingdomsUnit* unit, const DamageTables& tables
) {
    if (unit == nullptr)
        return 0;
    return sim_map_lookup_or_word(weapon, unit->def, tables);
}

} // namespace oa::kingdoms::sim::orders
