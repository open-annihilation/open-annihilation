// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The order object and the queue on a unit.

#include "oa/kingdoms/sim/orders.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::sim::orders {

namespace {

[[noreturn]] void list_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::abort();
}

template <typename Fn>
Fn need(Fn fn, const char* name) noexcept {
    if (fn == nullptr) {
        not_implemented(name);
    }
    return fn;
}

[[nodiscard]] uint32_t unit_token(const OrderQueueEnv& env, const KingdomsUnit* unit) noexcept {
    if (unit == nullptr || env.units == nullptr || env.game == nullptr) {
        return 0;
    }
    const auto index = static_cast<uint32_t>(unit - env.units);
    return env.game->unit_array_begin + index * 0x138u;
}

[[nodiscard]] KingdomsUnit* unit_from_token(const OrderQueueEnv& env, uint32_t token) noexcept {
    if (token == 0 || env.units == nullptr || env.game == nullptr ||
        env.game->unit_array_begin == 0) {
        return nullptr;
    }
    if (token < env.game->unit_array_begin) {
        return nullptr;
    }
    const uint32_t delta = token - env.game->unit_array_begin;
    if (delta % 0x138u != 0) {
        return nullptr;
    }
    const uint32_t index = delta / 0x138u;
    if (index >= env.unit_count) {
        return nullptr;
    }
    return env.units + index;
}

[[nodiscard]] uint32_t order_slot(const OrderQueueEnv& env, const KingdomsOrder* order) noexcept {
    if (order == nullptr || env.orders == nullptr || env.orders->orders == nullptr) {
        return 0;
    }
    return static_cast<uint32_t>(order - env.orders->orders);
}

[[nodiscard]] KingdomsOrder* order_from_slot(const OrderQueueEnv& env, uint32_t slot) noexcept {
    if (slot == 0 || env.orders == nullptr || env.orders->orders == nullptr ||
        slot >= env.orders->used) {
        return nullptr;
    }
    return env.orders->orders + slot;
}

[[nodiscard]] KingdomsOrder& take_order(OrderQueueEnv& env) noexcept {
    OrderStore* store = env.orders;
    if (store == nullptr || store->orders == nullptr || store->used == 0 ||
        store->used >= store->capacity) {
        list_full("order");
    }
    KingdomsOrder& order = store->orders[store->used];
    order = KingdomsOrder{};
    ++store->used;
    return order;
}

[[nodiscard]] uint32_t take_goal(GoalStore& store, uint32_t bytes) noexcept {
    const uint32_t aligned = (bytes + 3u) & ~3u;
    if (store.bytes == nullptr || aligned > store.capacity ||
        store.used > store.capacity - aligned) {
        return 0;
    }
    const uint32_t token = store.used + 1u;
    std::memset(store.bytes + store.used, 0, aligned);
    store.used += aligned;
    return token;
}

[[nodiscard]] const char* script_name(const OrderQueueEnv& env, const ScriptKind& kind) noexcept {
    if (env.script_names == nullptr || kind.name >= env.script_name_count) {
        not_implemented("script name");
    }
    return env.script_names[kind.name];
}

[[nodiscard]] const ScriptKind& script_of(const OrderQueueEnv& env, uint8_t kind) noexcept {
    const ScriptKind* found = need(env.hooks.script_at, "script_at")(env.hooks.context, kind);
    if (found == nullptr) {
        not_implemented("script_at");
    }
    return *found;
}

[[nodiscard]] bool names_equal(const char* left, const char* right) noexcept {
    for (;;) {
        const auto a0 = static_cast<unsigned char>(left[0]);
        const auto b0 = static_cast<unsigned char>(right[0]);
        if (a0 != b0) {
            return false;
        }
        if (a0 == 0) {
            return true;
        }
        const auto a1 = static_cast<unsigned char>(left[1]);
        const auto b1 = static_cast<unsigned char>(right[1]);
        if (a1 != b1) {
            return false;
        }
        if (a1 == 0) {
            return true;
        }
        left += 2;
        right += 2;
    }
}

[[nodiscard]] bool
build_script_name(const OrderQueueEnv& env, const KingdomsOrder& order) noexcept {
    const char* name = script_name(env, script_of(env, order.kind));
    if (names_equal(name, "MobileBuild")) {
        return true;
    }
    if (names_equal(name, "VTOL_MobileBuild")) {
        return true;
    }
    return names_equal(name, "BuildingBuild");
}

void link_callback(OrderQueueEnv& env, KingdomsOrder& order, KingdomsUnit* unit) noexcept {
    order.target = 0;
    order.link_next = 0;
    if (unit == nullptr || (unit->flags & 0x01000000u) == 0 || (unit->flags & 0x1000u) != 0) {
        return;
    }
    order.target = unit_token(env, unit);
    order.link_next = unit->callback_list;
    unit->callback_list = order_slot(env, &order);
}

void unlink_callback(OrderQueueEnv& env, KingdomsOrder& order) noexcept {
    KingdomsUnit* unit = unit_from_token(env, order.target);
    if (unit == nullptr) {
        order.target = 0;
        order.link_next = 0;
        return;
    }
    const uint32_t self = order_slot(env, &order);
    uint32_t* link = &unit->callback_list;
    uint32_t cursor = *link;
    while (cursor != self) {
        if (cursor == 0) {
            order.target = 0;
            order.link_next = 0;
            return;
        }
        KingdomsOrder* node = order_from_slot(env, cursor);
        if (node == nullptr) {
            not_implemented("order link");
        }
        link = &node->link_next;
        cursor = node->link_next;
    }
    *link = order.link_next;
    order.target = 0;
    order.link_next = 0;
}

void clear_callback(OrderQueueEnv& env, KingdomsOrder& order) noexcept {
    unlink_callback(env, order);
    link_callback(env, order, nullptr);
}

[[nodiscard]] KingdomsPlayer&
player_of(const OrderQueueEnv& env, const KingdomsUnit& unit) noexcept {
    KingdomsPlayer* player =
        need(env.hooks.player_from_ref, "player_from_ref")(env.hooks.context, unit.seat);
    if (player == nullptr) {
        not_implemented("unit seat");
    }
    return *player;
}

[[nodiscard]] bool seat_accepts(const KingdomsPlayer& player) noexcept {
    if (player.occupied == 0) {
        return false;
    }
    return player.status == 1 || player.status == 2;
}

[[nodiscard]] bool unit_blocks_order(const KingdomsUnit& unit) noexcept {
    return (unit.flags & 0x01000000u) != 0 && (unit.flags & 0x1000u) != 0;
}

[[nodiscard]] uint32_t& selected_head(KingdomsUnit& unit, uint32_t marks) noexcept {
    if ((marks & 0x20000u) != 0) {
        return unit.flagged_node_list;
    }
    return unit.node_list;
}

void release_order(KingdomsOrder& order, OrderQueueEnv& env) noexcept {
    order_destroy(order, env);
}

[[nodiscard]] const KingdomsUnitDef&
definition_of(const OrderQueueEnv& env, const KingdomsUnit& unit) noexcept {
    const KingdomsUnitDef* def =
        need(env.hooks.unit_definition, "unit_definition")(env.hooks.context, unit.def);
    if (def == nullptr) {
        not_implemented("unit_definition");
    }
    return *def;
}

[[nodiscard]] bool can_fly(const OrderQueueEnv& env, const KingdomsOrder& order) noexcept {
    const KingdomsUnit* unit = unit_from_token(env, order.bound);
    if (unit == nullptr) {
        not_implemented("order bound");
    }
    return (definition_of(env, *unit).trait_flags & 0x800u) != 0;
}

void detach_goal(OrderQueueEnv& env, KingdomsOrder& order) noexcept {
    need(env.hooks.replace_goal, "replace_goal")(env.hooks.context, order, 0);
}

struct FeatureHit {
    const KingdomsFeature* def;
    const FeatureAnimGate* anim;
};

[[nodiscard]] const OrderPlot*
continued_plot(const OrderPlot* plot, const KingdomsGame& game) noexcept {
    const uint32_t steps =
        static_cast<uint32_t>(plot->back_z) * static_cast<uint32_t>(game.map_tiles_x) +
        static_cast<uint32_t>(plot->back_x);
    return plot - static_cast<std::ptrdiff_t>(steps);
}

[[nodiscard]] FeatureHit feature_hit(
    const OrderPlot* plot,
    const KingdomsGame& game,
    const KingdomsFeature* defs,
    const FeatureAnimGate* anims,
    uint32_t mark_mask,
    bool mark_is_high_byte
) noexcept {
    FeatureHit hit{nullptr, nullptr};
    if (plot == nullptr) {
        return hit;
    }
    uint16_t feature = plot->feature;
    if (feature < 0xfffau) {
        if (static_cast<int32_t>(feature) < game.feature_def_count && defs != nullptr) {
            hit.def = defs + feature;
        }
    } else if (feature == 0xfffeu) {
        feature = continued_plot(plot, game)->feature;
        if (feature < 0xfffau && defs != nullptr) {
            hit.def = defs + feature;
        }
    }
    const OrderPlot* anim_plot = plot;
    if (plot->feature >= 0xfffau) {
        if (plot->feature != 0xfffeu) {
            anim_plot = nullptr;
        } else {
            anim_plot = continued_plot(plot, game);
        }
    }
    if (anim_plot != nullptr && anim_plot->feature < 0xfffau &&
        static_cast<int32_t>(anim_plot->feature) < game.feature_def_count) {
        const uint32_t marks = anim_plot->marks;
        const bool marked =
            mark_is_high_byte ? ((marks >> 8) & mark_mask) != 0 : (marks & mark_mask) != 0;
        if (marked && anims != nullptr) {
            hit.anim = anims + (anim_plot->back_z | (anim_plot->back_x << 8));
        }
    }
    return hit;
}

[[nodiscard]] int32_t
feature_result(const FeatureHit& hit, uint32_t def_mask, bool def_byte, uint8_t anim_bit) noexcept {
    if (hit.def == nullptr) {
        return 0;
    }
    const uint32_t flags = hit.def->flags;
    const bool allowed = def_byte
                             ? (static_cast<uint8_t>(flags) & static_cast<uint8_t>(def_mask)) != 0
                             : (flags & def_mask) != 0;
    if (!allowed) {
        return 0;
    }
    if (hit.anim != nullptr && (hit.anim->allow & anim_bit) == 0) {
        return 0;
    }
    return 1;
}

void copy_saved(KingdomsOrder& order, const SavedOrder& saved) noexcept {
    order.kind = saved.kind;
    order.state = saved.state;
    order.pieces = saved.pieces;
    order.wake_tick = saved.wake_tick;
    order.pos_x = saved.pos_x;
    order.pos_y = saved.pos_y;
    order.pos_z = saved.pos_z;
    order.mark_x = static_cast<int16_t>(saved.mark);
    order.mark_z = static_cast<int16_t>(saved.mark >> 16);
    order.carried_pair = saved.carried_pair;
    order.span_a = saved.span_a;
    order.span_b = saved.span_b;
    order.span_c = saved.span_c;
    order.span_d = saved.span_d;
    order.span_e = saved.span_e;
    order.span_f = saved.span_f;
    order.count = saved.count;
    order.extra = saved.extra;
    order.limit = saved.limit;
    order.marks = saved.marks;
    order.tail_a = saved.tail_a;
}

void fill_saved(
    SavedOrder& saved,
    const KingdomsOrder& order,
    uint16_t unit_slot,
    uint16_t target_slot,
    uint32_t goal
) noexcept {
    saved = SavedOrder{};
    saved.unit_slot = unit_slot;
    saved.target_slot = target_slot;
    saved.goal_code = goal;
    saved.kind = order.kind;
    saved.state = order.state;
    saved.pieces = order.pieces;
    saved.wake_tick = order.wake_tick;
    saved.pos_x = order.pos_x;
    saved.pos_y = order.pos_y;
    saved.pos_z = order.pos_z;
    saved.mark = static_cast<uint32_t>(static_cast<uint16_t>(order.mark_x)) |
                 (static_cast<uint32_t>(static_cast<uint16_t>(order.mark_z)) << 16);
    saved.carried_pair = order.carried_pair;
    saved.span_a = order.span_a;
    saved.span_b = order.span_b;
    saved.span_c = order.span_c;
    saved.span_d = order.span_d;
    saved.span_e = order.span_e;
    saved.span_f = order.span_f;
    saved.count = order.count;
    saved.extra = order.extra;
    saved.limit = order.limit;
    saved.marks = order.marks;
    saved.tail_a = order.tail_a;
}

[[nodiscard]] uint32_t live_slot(const KingdomsUnit* unit) noexcept {
    if (unit == nullptr || (unit->flags & 0x01000000u) == 0) {
        return 0;
    }
    return unit->slot_index;
}

[[nodiscard]] int32_t footprint_cell(int32_t world, int16_t footprint) noexcept {
    const int32_t adjusted = world - (static_cast<int32_t>(footprint) << 0x13) + 0x80000;
    return static_cast<int16_t>(adjusted >> 0x14);
}

[[nodiscard]] bool footprints_overlap(
    int32_t ax,
    int32_t az,
    int16_t afx,
    int16_t afz,
    int32_t bx,
    int32_t bz,
    int16_t bfx,
    int16_t bfz
) noexcept {
    const int32_t acx = footprint_cell(ax, afx);
    const int32_t acz = footprint_cell(az, afz);
    const int32_t bcx = footprint_cell(bx, bfx);
    const int32_t bcz = footprint_cell(bz, bfz);
    if (acx >= static_cast<int32_t>(bfx) + bcx) {
        return false;
    }
    if (static_cast<int32_t>(afx) + acx <= bcx) {
        return false;
    }
    if (acz >= static_cast<int32_t>(bfz) + bcz) {
        return false;
    }
    return static_cast<int32_t>(afz) + acz > bcz;
}

void queue_built(
    KingdomsOrder& order,
    KingdomsUnit& unit,
    int32_t drop_gate,
    int32_t queue_mode,
    int32_t rectangle,
    OrderQueueEnv& env
) noexcept {
    if (order.kind == 0) {
        release_order(order, env);
        return;
    }
    if (drop_gate == 0 && (order.marks & 0x40u) == 0) {
        need(env.hooks.drop_marked_orders, "drop_marked_orders")(env.hooks.context, unit, 0);
    }
    if ((order.marks & 0x20000u) == 0) {
        uint32_t head = unit.node_list;
        while (head != 0) {
            KingdomsOrder* queued = order_from_slot(env, head);
            if (queued == nullptr || (queued->marks & 0x2000u) == 0) {
                break;
            }
            order_unlink_and_destroy(unit, *queued, env);
            head = unit.node_list;
        }
    }
    const uint32_t saved = order.marks;
    order.marks = saved | 1u;
    if (rectangle != 0) {
        order.marks = saved | 0x800001u;
    }
    if ((order.marks & 0x20020u) == 0 && queue_mode == 0) {
        order_queue_interrupt(unit, &order, env);
        return;
    }
    order_queue_at_head(unit, &order, env);
}

[[nodiscard]] uint32_t chosen_limit(const KingdomsUnit& unit, const OrderQueueEnv& env) noexcept {
    const KingdomsUnitDef& def = definition_of(env, unit);
    return def.maneuver_leash;
}

[[nodiscard]] bool queue_new(
    KingdomsUnit& unit,
    uint8_t kind,
    KingdomsUnit* link_unit,
    const int32_t* position,
    int32_t count,
    int32_t extra,
    int32_t limit,
    OrderQueueEnv& env
) noexcept {
    KingdomsOrder& order = take_order(env);
    order_construct(order, kind, link_unit, position, count, extra, limit, 0, 0, 0, 0, 0, 0, env);
    if (order.kind == 0) {
        release_order(order, env);
        return false;
    }
    order_queue_at_head(unit, &order, env);
    return true;
}

} // namespace

int32_t feature_low_byte_mark(
    const OrderPlot* plot,
    const KingdomsGame& game,
    const KingdomsFeature* defs,
    const FeatureAnimGate* anims
) noexcept {
    const FeatureHit hit = feature_hit(plot, game, defs, anims, 8u, true);
    return feature_result(hit, 0x40u, true, 0x10u);
}

int32_t feature_wide_mark(
    const OrderPlot* plot,
    const KingdomsGame& game,
    const KingdomsFeature* defs,
    const FeatureAnimGate* anims
) noexcept {
    const FeatureHit hit = feature_hit(plot, game, defs, anims, 8u, true);
    return feature_result(hit, 0x1000u, false, 0x40u);
}

int32_t feature_flight_mark(
    const OrderPlot* plot,
    const KingdomsGame& game,
    const KingdomsFeature* defs,
    const FeatureAnimGate* anims
) noexcept {
    const FeatureHit hit = feature_hit(plot, game, defs, anims, 0x800u, false);
    return feature_result(hit, 0x800u, false, 0x20u);
}

KingdomsOrder& order_construct(
    KingdomsOrder& order,
    uint8_t kind,
    KingdomsUnit* link_unit,
    const int32_t* position,
    int32_t count,
    int32_t extra,
    int32_t limit,
    int32_t span_a,
    int32_t span_b,
    int32_t span_c,
    int32_t span_d,
    int32_t span_e,
    int32_t span_f,
    OrderQueueEnv& env
) noexcept {
    order = KingdomsOrder{};
    order.kind = kind;
    order.self = 0;
    link_callback(env, order, link_unit);
    order.mark_x = 0;
    order.mark_z = 0;
    order.carried_pair = 0;
    order.span_a = span_a;
    order.span_b = span_b;
    order.span_c = span_c;
    order.span_d = span_d;
    order.span_e = span_e;
    order.span_f = span_f;
    order.count = count;
    order.extra = extra;
    order.limit = limit;
    order.opened_tick = env.game->sim_tick;
    if (order.span_d < order.span_a) {
        const int32_t held = order.span_a;
        order.span_a = order.span_d;
        order.span_d = held;
    }
    if (order.span_f < order.span_c) {
        const int32_t held = order.span_c;
        order.span_c = order.span_f;
        order.span_f = held;
    }
    order.self = order_slot(env, &order);
    order.state = 0;
    order.pieces = 0;
    order.tail_a = 0;
    order.wake_tick = 0xffffffffu;
    if (position == nullptr) {
        order.pos_x = 0;
        order.pos_y = 0;
        order.pos_z = 0;
    } else {
        order.pos_x = position[0];
        order.pos_y = position[1];
        order.pos_z = position[2];
    }
    order.marks = script_of(env, kind).marks;
    order.bound = 0;
    order.next = 0;
    order.tail_b = 0;
    order.link_pad = 0;
    if (link_unit == nullptr || (link_unit->flags & 0x01000000u) == 0 ||
        (link_unit->flags & 0x1000u) != 0) {
        order.marks &= 0xfffffdffu;
    }
    if (position == nullptr) {
        order.marks &= 0xfffffbffu;
    }
    if ((order.marks & 0x200u) == 0) {
        clear_callback(env, order);
    }
    return order;
}

void order_destroy(KingdomsOrder& order, OrderQueueEnv& env) noexcept {
    if (order.kind != 0) {
        if (order.link_pad != 0) {
            need(env.hooks.release_piece, "release_piece")(env.hooks.context, order.link_pad);
        }
        if ((order.pieces & 2u) != 0) {
            const ScriptKind& kind = script_of(env, order.kind);
            if (kind.handler == 0) {
                not_implemented("script_piece");
            }
            need(env.hooks.script_piece, "script_piece")(
                env.hooks.context, kind.handler, unit_from_token(env, order.bound), order, 2
            );
        }
        if ((order.marks & 0x200000u) != 0) {
            need(env.hooks.clear_building, "clear_building")(
                env.hooks.context, unit_from_token(env, order.bound), order
            );
        }
    }
    if (order.bound != 0) {
        KingdomsUnit* unit = unit_from_token(env, order.bound);
        if (unit == nullptr) {
            not_implemented("order bound");
        }
        if (unit->motion != 0) {
            const uint32_t goal =
                need(env.hooks.motion_goal, "motion_goal")(env.hooks.context, *unit);
            if (goal == 0 || goal != order.tail_b) {
                if (order.tail_b != 0) {
                    need(env.hooks.release_goal, "release_goal")(
                        env.hooks.context, order.tail_b, 1
                    );
                }
                order.tail_b = 0;
            } else {
                detach_goal(env, order);
            }
        }
        if ((order.marks & 0x8000u) == 0) {
            need(env.hooks.signal_effect, "signal_effect")(env.hooks.context, *unit, 3);
        }
    }
    unlink_callback(env, order);
}

void order_set_kind(KingdomsOrder& order, uint8_t kind, OrderQueueEnv& env) noexcept {
    order.kind = kind;
    const uint32_t script_marks = script_of(env, kind).marks;
    order.marks = (order.marks & 0x600u) | (script_marks & 0xfffff9ffu);
}

void order_insert_in_queue(
    KingdomsUnit& unit, KingdomsOrder* order, KingdomsOrder* before, OrderQueueEnv& env
) noexcept {
    const KingdomsPlayer& player = player_of(env, unit);
    if (!seat_accepts(player)) {
        if (order != nullptr) {
            release_order(*order, env);
        }
        return;
    }
    if (order == nullptr) {
        return;
    }
    if (order->kind == 0 || unit_blocks_order(unit)) {
        release_order(*order, env);
        return;
    }
    uint32_t before_slot = order_slot(env, before);
    if (before_slot != 0 && (order->marks & 0x20020u) == 0 && (unit.activity & 0x10u) != 0) {
        before_slot = order_from_slot(env, before_slot)->next;
    }
    uint32_t* link = &selected_head(unit, order->marks);
    uint32_t cursor = *link;
    while (cursor != before_slot) {
        KingdomsOrder* node = order_from_slot(env, cursor);
        if (node == nullptr) {
            not_implemented("order link");
        }
        link = &node->next;
        cursor = node->next;
    }
    *link = order_slot(env, order);
    order->bound = unit_token(env, &unit);
    order->next = before_slot;
    if (before_slot != 0) {
        KingdomsOrder* following = order_from_slot(env, before_slot);
        order->marks |= following->marks & 0x2000u;
        if ((order->marks & 0x60u) == 0) {
            following->state = 0;
            following->pieces = 0;
            if ((unit.script_bits & 1u) != 0 || (unit.activity & 8u) != 0) {
                need(env.hooks.send_unit_activity, "send_unit_activity")(
                    env.hooks.context, unit, 8, 0
                );
            }
        }
    }
}

void order_unlink_and_destroy(
    KingdomsUnit& unit, KingdomsOrder& order, OrderQueueEnv& env
) noexcept {
    const uint32_t primary = unit.node_list;
    uint32_t* link = &selected_head(unit, order.marks);
    uint32_t cursor = *link;
    if (cursor == 0) {
        return;
    }
    const uint32_t self = order_slot(env, &order);
    while (cursor != self) {
        KingdomsOrder* node = order_from_slot(env, cursor);
        if (node == nullptr) {
            return;
        }
        link = &node->next;
        cursor = node->next;
        if (cursor == 0) {
            return;
        }
    }
    *link = order.next;
    if (self != primary) {
        order.marks |= 0x8000u;
    }
    release_order(order, env);
}

void order_move_to_queue_tail(
    KingdomsUnit& unit, KingdomsOrder* order, OrderQueueEnv& env
) noexcept {
    if (order == nullptr || order->kind == 0) {
        return;
    }
    const uint32_t self = order_slot(env, order);
    uint32_t* link = &unit.node_list;
    uint32_t cursor = *link;
    while (cursor != self) {
        KingdomsOrder* node = order_from_slot(env, cursor);
        if (node == nullptr) {
            not_implemented("order link");
        }
        link = &node->next;
        cursor = node->next;
    }
    uint32_t rest = order->next;
    *link = rest;
    while (rest != 0) {
        KingdomsOrder* node = order_from_slot(env, rest);
        link = &node->next;
        rest = node->next;
    }
    *link = self;
    order->next = 0;
}

void order_ensure_parked(KingdomsUnit& unit, KingdomsOrder& order, OrderQueueEnv& env) noexcept {
    for (uint32_t cursor = unit.node_list; cursor != 0;) {
        KingdomsOrder* queued = order_from_slot(env, cursor);
        if (queued == nullptr) {
            break;
        }
        if ((queued->marks & 0x4000u) != 0) {
            order.marks |= 0x4000u;
            return;
        }
        cursor = queued->next;
    }
    if (order.kind == 0) {
        return;
    }
    KingdomsOrder& parked = take_order(env);
    const int32_t position[3] = {unit.pos_x, unit.pos_y, unit.pos_z};
    order_construct(parked, order.kind, nullptr, position, 0, 0, 0, 0, 0, 0, 0, 0, 0, env);
    if (parked.kind == 0) {
        release_order(parked, env);
        return;
    }
    order_queue_front_or_drop(unit, &parked, env);
    order.marks |= 0x4000u;
}

void order_queue_at_head(KingdomsUnit& unit, KingdomsOrder* order, OrderQueueEnv& env) noexcept {
    if (order == nullptr) {
        return;
    }
    if (order->kind == 0) {
        release_order(*order, env);
        return;
    }
    KingdomsOrder* before = nullptr;
    if ((order->marks & 0x20000u) != 0) {
        before = order_from_slot(env, unit.flagged_node_list);
    } else {
        before = order_from_slot(env, unit.node_list);
    }
    order_insert_in_queue(unit, order, before, env);
}

void order_queue_front_or_drop(
    KingdomsUnit& unit, KingdomsOrder* order, OrderQueueEnv& env
) noexcept {
    if (order == nullptr) {
        return;
    }
    if (order->kind == 0) {
        release_order(*order, env);
        return;
    }
    order_insert_in_queue(unit, order, nullptr, env);
}

void order_queue_interrupt(KingdomsUnit& unit, KingdomsOrder* order, OrderQueueEnv& env) noexcept {
    const KingdomsPlayer& player = player_of(env, unit);
    if (!seat_accepts(player)) {
        if (order != nullptr) {
            release_order(*order, env);
        }
        return;
    }
    if (order == nullptr) {
        return;
    }
    if (order->kind == 0 || unit_blocks_order(unit)) {
        release_order(*order, env);
        return;
    }
    order->bound = unit_token(env, &unit);
    order->marks |= 0x1000u;
    uint32_t* link = &unit.node_list;
    for (uint32_t cursor = *link; cursor != 0;) {
        KingdomsOrder* queued = order_from_slot(env, cursor);
        if (queued == nullptr) {
            break;
        }
        if ((queued->marks & 0x1000u) != 0) {
            queued->marks &= 0xffffefffu;
            order->bound = unit_token(env, &unit);
            order->next = queued->next;
            queued->next = order_slot(env, order);
            return;
        }
        link = &queued->next;
        cursor = queued->next;
    }
    order->next = 0;
    *link = order_slot(env, order);
}

void order_issue_built(
    uint8_t kind,
    int32_t drop_gate,
    KingdomsUnit& queue_unit,
    KingdomsUnit* link_unit,
    const int32_t* position,
    int32_t count,
    int32_t extra,
    int32_t queue_mode,
    int32_t rectangle,
    const int32_t* span_from,
    const int32_t* span_to,
    OrderQueueEnv& env
) noexcept {
    if (kind == 0) {
        return;
    }
    int32_t span_a = 0;
    int32_t span_b = 0;
    int32_t span_c = 0;
    int32_t span_d = 0;
    int32_t span_e = 0;
    int32_t span_f = 0;
    if (rectangle != 0) {
        if (span_from == nullptr || span_to == nullptr) {
            return;
        }
        span_a = span_from[0];
        span_b = span_from[1];
        span_c = span_from[2];
        span_d = span_to[0];
        span_e = span_to[1];
        span_f = span_to[2];
    }
    KingdomsOrder& order = take_order(env);
    order_construct(
        order,
        kind,
        link_unit,
        position,
        count,
        extra,
        0,
        span_a,
        span_b,
        span_c,
        span_d,
        span_e,
        span_f,
        env
    );
    queue_built(order, queue_unit, drop_gate, queue_mode, rectangle, env);
}

void order_attach_circle(
    KingdomsOrder& order, const int32_t* position, uint32_t extra, OrderQueueEnv& env
) noexcept {
    if (can_fly(env, order)) {
        detach_goal(env, order);
        return;
    }
    const uint32_t storage = take_goal(*env.goals, 0x14u);
    if (storage == 0) {
        detach_goal(env, order);
        return;
    }
    const uint32_t goal = need(env.hooks.make_circle, "make_circle")(
        env.hooks.context, storage, order, position[0], position[2], extra
    );
    need(env.hooks.replace_goal, "replace_goal")(env.hooks.context, order, goal);
}

void order_attach_ring(
    KingdomsOrder& order,
    const int32_t* position,
    uint32_t radius,
    uint32_t extra,
    OrderQueueEnv& env
) noexcept {
    if (can_fly(env, order)) {
        detach_goal(env, order);
        return;
    }
    const uint32_t storage = take_goal(*env.goals, 0x18u);
    if (storage == 0) {
        detach_goal(env, order);
        return;
    }
    const uint32_t goal = need(env.hooks.make_ring, "make_ring")(
        env.hooks.context, storage, order, position[0], position[2], radius, extra
    );
    need(env.hooks.replace_goal, "replace_goal")(env.hooks.context, order, goal);
}

void order_attach_rect(
    KingdomsOrder& order, uint32_t first, uint32_t second, OrderQueueEnv& env
) noexcept {
    if (can_fly(env, order)) {
        detach_goal(env, order);
        return;
    }
    const uint32_t storage = take_goal(*env.goals, 0x18u);
    if (storage == 0) {
        detach_goal(env, order);
        return;
    }
    const uint32_t goal =
        need(env.hooks.make_rect, "make_rect")(env.hooks.context, storage, order, first, second);
    need(env.hooks.replace_goal, "replace_goal")(env.hooks.context, order, goal);
}

void sim_script_start_building(
    uint32_t unit_token, KingdomsOrder& order, uint16_t word, OrderQueueEnv& env
) noexcept {
    const int32_t index =
        need(env.hooks.find_script, "find_script")(env.hooks.context, "StartBuilding");
    need(env.hooks.start_script, "start_script")(env.hooks.context, index, 0, 0, 2, word, 1, 0, 0);
    need(env.hooks.send_script_call, "send_script_call")(
        env.hooks.context, unit_token, index, 2, word, 1, 0, 0
    );
    order.marks |= 0x200000u;
}

void sim_save_unit_type_name(void* section, uint16_t type_index, OrderQueueEnv& env) noexcept {
    char key[128];
    std::snprintf(key, sizeof key, "UTYPENAME%4d", static_cast<unsigned>(type_index));
    const int32_t present =
        need(env.hooks.key_exists, "key_exists")(env.hooks.context, section, key);
    if (present == 0 && type_index != 0 &&
        static_cast<int32_t>(type_index) < env.game->unit_def_count) {
        need(env.hooks.store_string, "store_string")(
            env.hooks.context, section, key, env.unit_defs[type_index].unitname
        );
    }
}

uint32_t
sim_lookup_unit_type_name(void* section, uint32_t type_index, OrderQueueEnv& env) noexcept {
    const uint32_t sought = type_index & 0xffffu;
    char key[128];
    std::snprintf(key, sizeof key, "UTYPENAME%4d", sought);
    if (need(env.hooks.key_exists, "key_exists")(env.hooks.context, section, key) != 0) {
        const char* text =
            need(env.hooks.read_string, "read_string")(env.hooks.context, section, key);
        return need(env.hooks.type_from_name, "type_from_name")(env.hooks.context, text);
    }
    const int32_t count = env.game->unit_def_count;
    if (count <= 1) {
        return 0;
    }
    uint32_t eligible = 0;
    uint32_t ordinal = 0;
    for (int32_t index = 1; index < count; ++index) {
        const uint8_t trait = static_cast<uint8_t>(env.unit_defs[index].trait_flags);
        if ((trait & 0x80u) == 0) {
            if (static_cast<uint16_t>(eligible) == static_cast<uint16_t>(sought)) {
                return ordinal;
            }
            ++eligible;
        }
        ++ordinal;
    }
    return 0;
}

KingdomsOrder& sim_parse_build_script(
    KingdomsOrder& order, KingdomsUnit* unit, void* section, const char* name, OrderQueueEnv& env
) noexcept {
    order = KingdomsOrder{};
    order.kind = 0;
    order.self = order_slot(env, &order);
    clear_callback(env, order);
    order.next = 0;
    order.tail_b = 0;
    order.link_pad = 0;
    order.opened_tick = env.game->sim_tick;
    order.bound = 0;
    order.kind = 0;
    if (section == nullptr || name == nullptr) {
        return order;
    }
    std::size_t length = 0;
    while (name[length] != '\0') {
        ++length;
    }
    if (length > 0x1fu) {
        return order;
    }
    need(env.hooks.open_section, "open_section")(env.hooks.context, section, name);
    need(env.hooks.seek_section, "seek_section")(env.hooks.context, section, 0);
    SavedOrder saved{};
    const int32_t got =
        need(env.hooks.read_section, "read_section")(env.hooks.context, section, &saved, 0x52);
    if (got != 0x52) {
        return order;
    }
    char name_key[128];
    std::snprintf(name_key, sizeof name_key, "%s%s", name, "_name");
    const char* saved_name =
        need(env.hooks.read_string, "read_string")(env.hooks.context, section, name_key);
    if (saved_name == nullptr) {
        return order;
    }
    const uint8_t kind =
        need(env.hooks.kind_for_name, "kind_for_name")(env.hooks.context, saved_name);
    if (kind == 0) {
        return order;
    }
    saved.kind = kind;
    KingdomsUnit* saved_unit = nullptr;
    if (saved.unit_slot != 0) {
        const uint32_t index = saved.unit_slot;
        const uint32_t begin = env.game->unit_array_begin;
        const uint32_t address = begin + index * 0x138u;
        if (address != 0 && address >= begin && address <= env.game->unit_array_end) {
            KingdomsUnit* candidate = unit_from_token(env, address);
            if (candidate != nullptr && (candidate->flags & 0x01000000u) != 0) {
                saved_unit = candidate;
            }
        }
    }
    if (saved_unit != unit) {
        return order;
    }
    order.bound = unit_token(env, unit);
    const uint32_t packed = static_cast<uint32_t>(saved.target_slot) |
                            (static_cast<uint32_t>(static_cast<uint16_t>(saved.goal_code)) << 16);
    KingdomsUnit* linked =
        need(env.hooks.unit_from_saved, "unit_from_saved")(env.hooks.context, packed, section);
    unlink_callback(env, order);
    link_callback(env, order, linked);
    if (saved.target_slot != 0 && order.target == 0) {
        return order;
    }
    copy_saved(order, saved);
    if (build_script_name(env, order)) {
        const uint32_t resolved = sim_lookup_unit_type_name(
            section, static_cast<uint32_t>(static_cast<uint16_t>(order.count)), env
        );
        order.count = static_cast<int32_t>(resolved & 0xffffu);
    }
    char goal_key[33];
    std::snprintf(goal_key, sizeof goal_key, "%s%s", name, "g");
    const uint32_t goal_code = saved.goal_code;
    if (goal_code == 0) {
        order.tail_b = 0;
        return order;
    }
    if (goal_code > 6u || goal_code == 1u) {
        order.tail_b = 0;
        order.kind = 0;
        return order;
    }
    uint32_t bytes = 0x18u;
    if (goal_code == 2u) {
        bytes = 0x36u;
    } else if (goal_code == 3u) {
        bytes = 0x2cu;
    } else if (goal_code == 4u) {
        bytes = 0x14u;
    }
    const uint32_t storage = take_goal(*env.goals, bytes);
    if (storage == 0) {
        order.tail_b = 0;
        return order;
    }
    order.tail_b = need(env.hooks.restore_goal, "restore_goal")(
        env.hooks.context, static_cast<int32_t>(goal_code), storage, bytes, order, section, goal_key
    );
    return order;
}

int32_t sim_lookup_build_script(
    KingdomsOrder& order,
    const KingdomsUnit& unit,
    void* section,
    const char* name,
    OrderQueueEnv& env
) noexcept {
    KingdomsUnit* bound = unit_from_token(env, order.bound);
    if (bound == nullptr) {
        not_implemented("order bound");
    }
    if (bound->slot_index != unit.slot_index) {
        return 0;
    }
    if (section == nullptr || name == nullptr) {
        return 0;
    }
    std::size_t length = 0;
    while (name[length] != '\0') {
        ++length;
    }
    if (length > 0x1fu) {
        return 0;
    }
    KingdomsUnit* linked = unit_from_token(env, order.target);
    int32_t goal = 0;
    if (order.tail_b != 0) {
        goal = need(env.hooks.goal_code, "goal_code")(env.hooks.context, order.tail_b);
    }
    SavedOrder saved{};
    fill_saved(
        saved,
        order,
        static_cast<uint16_t>(live_slot(bound)),
        static_cast<uint16_t>(live_slot(linked)),
        static_cast<uint32_t>(goal)
    );
    need(env.hooks.open_section, "open_section")(env.hooks.context, section, name);
    need(env.hooks.seek_section, "seek_section")(env.hooks.context, section, 0);
    need(env.hooks.write_section, "write_section")(env.hooks.context, section, &saved, 0x52);
    char name_key[128];
    std::snprintf(name_key, sizeof name_key, "%s%s", name, "_name");
    const char* script = script_name(env, script_of(env, order.kind));
    need(env.hooks.store_string, "store_string")(env.hooks.context, section, name_key, script);
    if (build_script_name(env, order)) {
        sim_save_unit_type_name(section, static_cast<uint16_t>(order.count), env);
    }
    if (goal != 0) {
        char goal_key[33];
        std::snprintf(goal_key, sizeof goal_key, "%s%s", name, "g");
        need(env.hooks.save_goal, "save_goal")(
            env.hooks.context, order.tail_b, order, section, goal_key
        );
    }
    return 1;
}

int32_t sim_issue_pickup(
    uint8_t kind,
    int32_t search,
    int32_t queue_mode,
    KingdomsUnit& queue_unit,
    KingdomsUnit* target,
    const int32_t* position,
    int32_t type_index,
    int32_t extra,
    int32_t keep,
    int32_t footprint,
    OrderQueueEnv& env
) noexcept {
    if (kind == 0) {
        return 0;
    }
    if (search != 0) {
        const uint32_t head = queue_unit.node_list;
        for (uint32_t cursor = head; cursor != 0;) {
            KingdomsOrder* queued = order_from_slot(env, cursor);
            if (queued == nullptr) {
                break;
            }
            const uint32_t next = queued->next;
            bool matched = queued->kind == kind;
            if (matched && target != nullptr && queued->target != unit_token(env, target)) {
                matched = false;
            }
            if (matched && position != nullptr) {
                const auto dx = static_cast<uint32_t>(position[0] - queued->pos_x) + 0x100000u;
                const auto dz = static_cast<uint32_t>(position[2] - queued->pos_z) + 0x100000u;
                if (dx > 0x200000u || dz > 0x200000u) {
                    matched = false;
                }
            }
            if (matched) {
                if (keep != 0) {
                    return 0;
                }
                order_unlink_and_destroy(queue_unit, *queued, env);
                return 1;
            }
            cursor = next;
        }
        if (footprint != 0 && position != nullptr) {
            const KingdomsUnitDef& fresh = env.unit_defs[type_index];
            uint32_t cursor = head;
            while (cursor != 0) {
                KingdomsOrder* queued = order_from_slot(env, cursor);
                if (queued == nullptr) {
                    break;
                }
                if (queued->kind != kind) {
                    cursor = queued->next;
                    continue;
                }
                const KingdomsUnitDef& queued_def = env.unit_defs[queued->count];
                const bool overlap = footprints_overlap(
                    position[0],
                    position[2],
                    fresh.footprint_x,
                    fresh.footprint_z,
                    queued->pos_x,
                    queued->pos_z,
                    queued_def.footprint_x,
                    queued_def.footprint_z
                );
                if (!overlap) {
                    cursor = queued->next;
                    continue;
                }
                if (keep != 0) {
                    return 0;
                }
                order_unlink_and_destroy(queue_unit, *queued, env);
                cursor = queue_unit.node_list;
            }
        }
    }
    order_issue_built(
        kind,
        search,
        queue_unit,
        target,
        position,
        type_index,
        extra,
        queue_mode,
        0,
        nullptr,
        nullptr,
        env
    );
    const uint8_t ground =
        need(env.hooks.kind_for_name, "kind_for_name")(env.hooks.context, "GROUND_PICKUP");
    const uint8_t vtol =
        need(env.hooks.kind_for_name, "kind_for_name")(env.hooks.context, "VTOL_PICKUP");
    if (kind == ground || kind == vtol) {
        const uint8_t seek =
            need(env.hooks.kind_for_name, "kind_for_name")(env.hooks.context, "Move_Seek_Pickup");
        if (target == nullptr) {
            not_implemented("pickup target");
        }
        order_issue_built(
            seek, 0, *target, &queue_unit, nullptr, 0, 0, 0, 0, nullptr, nullptr, env
        );
    }
    return 0;
}

int32_t sim_queue_chosen_order(
    KingdomsUnit& unit,
    KingdomsUnit& other,
    int32_t engage,
    const int32_t* position,
    int32_t counted,
    int32_t force,
    OrderQueueEnv& env
) noexcept {
    if (&unit == &other) {
        return 0;
    }
    if ((unit.flags & 0x30000u) == 0 && engage == 0 && force == 0) {
        return 0;
    }
    if ((unit.flags & 0xc0000u) == 0 && engage == 0) {
        return 0;
    }
    const uint8_t kind = need(env.hooks.choose_script, "choose_script")(
        env.hooks.context, 3, unit, &other, nullptr, 0
    );
    if (kind == 0) {
        return 0;
    }
    const bool maneuver_gate = force != 0 || ((unit.flags & 0x30000u) == 0x10000u && engage == 0);
    if (maneuver_gate && unit.motion != 0) {
        const int32_t* at = &unit.pos_x;
        const uint8_t approach = need(env.hooks.choose_script, "choose_script")(
            env.hooks.context, 2, unit, nullptr, at, 0
        );
        if (approach == 0) {
            return 0;
        }
        const int32_t* maneuver_at = position != nullptr ? position : at;
        KingdomsOrder& first = take_order(env);
        order_construct(
            first,
            approach,
            nullptr,
            maneuver_at,
            0,
            position != nullptr ? 1 : 0,
            0,
            0,
            0,
            0,
            0,
            0,
            0,
            env
        );
        if (first.kind == 0) {
            release_order(first, env);
            return 0;
        }
        order_queue_at_head(unit, &first, env);
        KingdomsOrder& second = take_order(env);
        order_construct(
            second,
            kind,
            &other,
            nullptr,
            0,
            counted != 0 ? 1 : 0,
            static_cast<int32_t>(chosen_limit(unit, env)),
            0,
            0,
            0,
            0,
            0,
            0,
            env
        );
        if (second.kind == 0) {
            release_order(second, env);
            return 0;
        }
        if (position != nullptr) {
            second.mark_x = static_cast<int16_t>(static_cast<uint32_t>(position[0]) >> 16);
            second.mark_z = static_cast<int16_t>(static_cast<uint32_t>(position[2]) >> 16);
        } else {
            second.mark_x = static_cast<int16_t>(static_cast<uint32_t>(unit.pos_x) >> 16);
            second.mark_z = static_cast<int16_t>(static_cast<uint32_t>(unit.pos_z) >> 16);
        }
        order_queue_at_head(unit, &second, env);
        return 1;
    }
    if (!queue_new(unit, kind, &other, nullptr, 0, counted != 0 ? 1 : 0, 0, env)) {
        return 0;
    }
    return 1;
}

uint32_t order_pick_nearby_builder(KingdomsUnit& unit, OrderQueueEnv& env) noexcept {
    if ((unit.flags & 0x8000000u) == 0 || (unit.flags & 0xc0000u) != 0x80000u) {
        return 0;
    }
    const uint32_t slot = need(env.hooks.weapon_slot, "weapon_slot")(env.hooks.context, unit, 0);
    return need(env.hooks.pick_nearby_slot, "pick_nearby_slot")(env.hooks.context, unit, slot, 0);
}

} // namespace oa::kingdoms::sim::orders

static_assert(oa::kingdoms::sim::orders::order_queue_not_implemented.size() == 0);
