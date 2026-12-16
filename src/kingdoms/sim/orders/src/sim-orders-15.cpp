// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The order object and the queue on a unit.

#include "oa/kingdoms/sim/orders.hpp"
#include "unit_callback.hpp"
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"

#include "oa/sim/unit_events.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

namespace oa::kingdoms::sim::orders {

namespace {

/// Move order of a unit that moves only when ordered.
constexpr uint32_t building_started = 0x200000u;
constexpr uint32_t ordered_move_flags = 0x10000u;
/// Fire order of a unit that fires at will.
constexpr uint32_t fire_at_will_flags = 0x80000u;

[[noreturn]] void list_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::abort();
}

[[noreturn]] void stop(const char* what) noexcept {
    std::fprintf(stderr, "order queue: bad %s\n", what);
    std::abort();
}

template <typename Fn>
Fn need(Fn fn, const char* name) noexcept {
    if (fn == nullptr) {
        not_implemented(name);
    }
    return fn;
}

template <typename T>
T& must(T* table, const char* name) noexcept {
    if (table == nullptr) {
        not_implemented(name);
    }
    return *table;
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
        slot >= env.orders->capacity) {
        return nullptr;
    }
    return env.orders->orders + slot;
}

} // namespace

[[nodiscard]] const ScriptKind& order_script_at(const OrderQueueEnv& env, uint8_t kind) noexcept {
    const ScriptKind* found = need(env.hooks.script_at, "script_at")(env.hooks.context, kind);
    if (found == nullptr) {
        not_implemented("script_at");
    }
    return *found;
}

KingdomsOrder& order_store_take(OrderQueueEnv& env) noexcept {
    OrderStore* store = env.orders;
    if (store == nullptr || store->orders == nullptr || store->in_use == nullptr ||
        store->capacity < 2) {
        list_full("order");
    }
    // Slots 1 up to capacity - 1, starting after the cursor and ending on it.
    const uint32_t slots = store->capacity - 1u;
    for (uint32_t step = 1; step <= slots; ++step) {
        const uint32_t slot = (store->cursor + step - 1u) % slots + 1u;
        if (store->in_use[slot] == 0) {
            store->in_use[slot] = 1;
            store->cursor = slot;
            KingdomsOrder& order = store->orders[slot];
            order = KingdomsOrder{};
            return order;
        }
    }
    list_full("order");
}

void order_store_release(OrderQueueEnv& env, const KingdomsOrder& order) noexcept {
    const uint32_t slot = order_slot(env, &order);
    if (slot == 0 || slot >= env.orders->capacity || env.orders->in_use[slot] == 0) {
        stop("order slot");
    }
    env.orders->in_use[slot] = 0;
}

namespace {

template <uint32_t bytes>
[[nodiscard]] uint32_t take_goal(GoalStore* store) noexcept {
    static_assert(bytes <= goal_slot_bytes);
    if (store == nullptr || store->bytes == nullptr || store->in_use == nullptr ||
        store->slot_count == 0) {
        list_full("goal");
    }
    // Every slot, starting after the cursor and ending on it.
    for (uint32_t step = 1; step <= store->slot_count; ++step) {
        const uint32_t slot = (store->cursor + step) % store->slot_count;
        if (store->in_use[slot] == 0) {
            store->in_use[slot] = 1;
            store->cursor = slot;
            std::memset(store->bytes + static_cast<std::size_t>(slot) * goal_slot_bytes, 0, bytes);
            return slot + 1u;
        }
    }
    list_full("goal");
}

void link_callback(OrderQueueEnv& env, KingdomsOrder& order, KingdomsUnit* unit) noexcept {
    movement::AirborneLink link{};
    boneyards_link_object_by_flags(link, order_slot(env, &order), unit, unit_token(env, unit));
    order.target = link.unit;
    order.link_next = link.extra;
}

/// Resolves a link anew after any call that can change the list.
UnitCallbackNode read_link(const OrderQueueEnv& env, oa_ref32 token) noexcept {
    std::span<const KingdomsOrder> orders;
    if (env.orders && env.orders->orders)
        orders = {env.orders->orders, env.orders->capacity};
    return callbacks::read(orders, env.goals, token);
}

/// Writes the two chain words without changing the owning object.
void store_link(OrderQueueEnv& env, oa_ref32 token, const UnitCallbackNode& link) noexcept {
    if (token & callbacks::flying) {
        std::memcpy(callbacks::goal_link(env.goals, token), &link, sizeof link);
    } else {
        auto& order = must(order_from_slot(env, token), "order link");
        order.target = link.unit;
        order.link_next = link.extra;
    }
}

/// Splices out the link from the watched unit, including a goal or order predecessor.
void unlink_callback(OrderQueueEnv& env, oa_ref32 self, UnitCallbackNode& link) noexcept {
    if (!link.unit)
        return;
    if (auto* unit = unit_from_token(env, link.unit)) {
        oa_ref32 previous = 0;
        auto cursor = unit->callback_list;
        while (cursor && cursor != self) {
            previous = cursor;
            cursor = read_link(env, cursor).extra;
        }
        if (cursor) {
            if (previous) {
                auto before = read_link(env, previous);
                before.extra = link.extra;
                store_link(env, previous, before);
            } else {
                unit->callback_list = link.extra;
            }
        }
    }
    link.unit = 0;
    link.extra = 0;
}

/// Detaches the callback kept inside an order.
void unlink_callback(OrderQueueEnv& env, KingdomsOrder& order) noexcept {
    if (!order.target)
        return;
    UnitCallbackNode link{order.callback_method, order.target, order.link_next, order.self};
    unlink_callback(env, order_slot(env, &order), link);
    order.target = link.unit;
    order.link_next = link.extra;
}

void clear_callback(OrderQueueEnv& env, KingdomsOrder& order) noexcept {
    order_rebind_target(order, nullptr, env);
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
    return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && (unit.flags & unit_held) != 0;
}

// A link of an order list: the bytes of the unit's list head or of an order's
// `next` field. Both records are packed and either field may sit at an
// unaligned address, so a link is read and written by copying its four bytes.
using ListLink = unsigned char*;

[[nodiscard]] ListLink link_to(uint32_t* field) noexcept {
    return reinterpret_cast<ListLink>(field);
}

/// The link word of an order, by its byte address.
[[nodiscard]] ListLink next_link(KingdomsOrder* order) noexcept {
    return reinterpret_cast<ListLink>(order) + offsetof(KingdomsOrder, next);
}

[[nodiscard]] uint32_t load_link(ListLink link) noexcept {
    uint32_t value = 0;
    std::memcpy(&value, link, sizeof value);
    return value;
}

void store_link(ListLink link, uint32_t value) noexcept {
    std::memcpy(link, &value, sizeof value);
}

[[nodiscard]] ListLink selected_head(KingdomsUnit& unit, uint32_t marks) noexcept {
    if ((marks & 0x20000u) != 0) {
        return link_to(&unit.flagged_node_list);
    }
    return link_to(&unit.node_list);
}

void release_order(KingdomsOrder& order, OrderQueueEnv& env) noexcept {
    order_destroy(order, env);
    order_store_release(env, order);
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
    return (definition_of(env, *unit).trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
}

void detach_goal(OrderQueueEnv& env, KingdomsOrder& order) noexcept {
    need(env.hooks.replace_goal, "replace_goal")(env.hooks.context, order, 0);
}

using map::MapPlot;
using features::FeatureAnimation;

struct FeatureHit {
    const KingdomsFeature* def{};
    const FeatureAnimation* anim{};
};

[[nodiscard]] const MapPlot*
continued_plot(const MapPlot* plot, const KingdomsGame& game) noexcept {
    const uint32_t steps =
        static_cast<uint32_t>(plot->back_z) * static_cast<uint32_t>(game.map_tiles_x) +
        static_cast<uint32_t>(plot->back_x);
    return plot - static_cast<std::ptrdiff_t>(steps);
}

[[nodiscard]] FeatureHit feature_hit(
    const MapPlot* plot,
    const KingdomsGame& game,
    const KingdomsFeature* defs,
    const FeatureAnimation* anims,
    uint32_t mark_mask,
    bool mark_is_high_byte
) noexcept {
    FeatureHit hit{};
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
    const MapPlot* anim_plot = plot;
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

[[nodiscard]] int32_t footprint_cell(int32_t world, int16_t footprint) noexcept {
    const uint32_t adjusted = static_cast<uint32_t>(world) -
                              (static_cast<uint32_t>(static_cast<int32_t>(footprint)) << 0x13) +
                              0x80000u;
    return static_cast<int16_t>(static_cast<int32_t>(adjusted) >> 0x14);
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

[[nodiscard]] uint8_t choose(
    OrderQueueEnv& env,
    uint32_t command,
    KingdomsUnit& unit,
    KingdomsUnit* target,
    const OrderPoint* point
) noexcept {
    return sim_choose_order_script(
        must(env.choice_hooks, "choice_hooks"),
        *env.game,
        must(env.choice_view, "choice_view"),
        env.assist_mode,
        command,
        unit,
        target,
        point,
        0
    );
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
    KingdomsOrder& order = order_store_take(env);
    order_construct(order, kind, link_unit, position, count, extra, limit, 0, 0, 0, 0, 0, 0, env);
    if (order.kind == 0) {
        release_order(order, env);
        return false;
    }
    order_queue_at_head(unit, &order, env);
    return true;
}

} // namespace

void boneyards_link_object_by_flags(
    movement::AirborneLink& link, oa_ref32 self, KingdomsUnit* unit, oa_ref32 target
) noexcept {
    if (!unit || (unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (unit->flags & unit_held) != 0) {
        link.unit = 0;
        link.extra = 0;
        return;
    }
    link.unit = target;
    link.extra = unit->callback_list;
    unit->callback_list = self;
}

movement::AirborneLink& make_unit_link(
    movement::AirborneLink& link,
    oa_ref32 self,
    KingdomsUnit* unit,
    oa_ref32 target,
    oa_ref32 object
) noexcept {
    // The base callback has no specialised method.
    link.head = 0;
    link.tail = object;
    boneyards_link_object_by_flags(link, self, unit, target);
    return link;
}

void rebind_flying_goal_link(
    OrderQueueEnv& env, oa_ref32 goal, movement::AirborneLink& link, KingdomsUnit* target
) noexcept {
    struct Binding {
        OrderQueueEnv& queue;
        oa_ref32 self;
    } binding{env, callbacks::flying | goal};

    RebindHooks hooks{};
    hooks.context = &binding;
    hooks.detach = [](void* owner, UnitCallbackNode& node) {
        auto& active = *static_cast<Binding*>(owner);
        unlink_callback(active.queue, active.self, node);
    };
    hooks.attach = [](void* owner, UnitCallbackNode& node, KingdomsUnit* unit) {
        auto& active = *static_cast<Binding*>(owner);
        boneyards_link_object_by_flags(node, active.self, unit, unit_token(active.queue, unit));
    };
    sim_rebind_if_alive(link, target, hooks);
}

void unlink_flying_goal(OrderQueueEnv& env, oa_ref32 goal) noexcept {
    const auto token = callbacks::flying | goal;
    auto link = read_link(env, token);
    unlink_callback(env, token, link);
    store_link(env, token, link);
}

StoredFlyingGoal take_flying_goal(GoalStore* store) {
    const auto token = take_goal<goal_slot_bytes>(store);
    auto* bytes = store->bytes + static_cast<std::size_t>(token - 1) * goal_slot_bytes;
    return {*::new (bytes) OrderTarget{}, token};
}

void init_flying_point(
    OrderTarget& goal,
    const KingdomsOrder& order,
    const map::CellPoint& point,
    const movement::GoalHooks& links
) {
    movement::GoalNavigator navigator{};
    navigator.unit = order.bound;
    (void)movement::path_init_vtol_goal_at_point(goal, &navigator, point, links);
    goal.owner = {flying_target_kind, order.self};
}

StoredFlyingGoal air_goal_at_point(
    GoalStore& store,
    const KingdomsOrder& order,
    const map::CellPoint& point,
    const movement::GoalHooks& links
) {
    auto slot = take_flying_goal(&store);
    init_flying_point(slot.goal, order, point, links);
    return slot;
}

void goal_store_release(GoalStore& store, uint32_t token) noexcept {
    if (token == 0 || store.in_use == nullptr || token > store.slot_count ||
        store.in_use[token - 1u] == 0) {
        stop("goal token");
    }
    store.in_use[token - 1u] = 0;
}

int32_t feature_low_byte_mark(
    const MapPlot* plot,
    const KingdomsGame& game,
    const KingdomsFeature* defs,
    const FeatureAnimation* anims
) noexcept {
    const FeatureHit hit = feature_hit(plot, game, defs, anims, 8u, true);
    return feature_result(hit, 0x40u, true, 0x10u);
}

int32_t feature_wide_mark(
    const MapPlot* plot,
    const KingdomsGame& game,
    const KingdomsFeature* defs,
    const FeatureAnimation* anims
) noexcept {
    const FeatureHit hit = feature_hit(plot, game, defs, anims, 8u, true);
    return feature_result(hit, 0x1000u, false, 0x40u);
}

int32_t feature_flight_mark(
    const MapPlot* plot,
    const KingdomsGame& game,
    const KingdomsFeature* defs,
    const FeatureAnimation* anims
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
    order.marks = order_script_at(env, kind).marks;
    order.bound = 0;
    order.next = 0;
    order.tail_b = 0;
    order.link_pad = 0;
    if (link_unit == nullptr || (link_unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0 ||
        (link_unit->flags & unit_held) != 0) {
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

void sim_clear_building(KingdomsOrder& order) noexcept {
    order.marks &= ~building_started;
}

void order_destroy(KingdomsOrder& order, OrderQueueEnv& env) noexcept {
    if (order.kind != 0) {
        if (order.link_pad != 0) {
            need(env.hooks.release_piece, "release_piece")(env.hooks.context, order.link_pad);
        }
        if ((order.pieces & 2u) != 0) {
            const ScriptKind& kind = order_script_at(env, order.kind);
            if (kind.handler == 0) {
                not_implemented("script_piece");
            }
            need(env.hooks.script_piece, "script_piece")(
                env.hooks.context, kind.handler, unit_from_token(env, order.bound), order, 2
            );
        }
        if ((order.marks & building_started) != 0)
            sim_clear_building(order);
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
                    goal_store_release(must(env.goals, "goals"), order.tail_b);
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
    const uint32_t script_marks = order_script_at(env, kind).marks;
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
    ListLink link = selected_head(unit, order->marks);
    uint32_t cursor = load_link(link);
    while (cursor != before_slot) {
        KingdomsOrder* node = order_from_slot(env, cursor);
        if (node == nullptr) {
            not_implemented("order link");
        }
        link = next_link(node);
        cursor = node->next;
    }
    store_link(link, order_slot(env, order));
    order->bound = unit_token(env, &unit);
    order->next = before_slot;
    if (before_slot != 0) {
        KingdomsOrder* following = order_from_slot(env, before_slot);
        order->marks |= following->marks & 0x2000u;
        if ((order->marks & 0x60u) == 0) {
            following->state = 0;
            following->pieces = 0;
            if ((unit.script_bits & 1u) != 0 || (unit.activity & 8u) != 0) {
                net_send_unit_activity(unit, 8, 0, must(env.activity_hooks, "activity_hooks"));
            }
        }
    }
}

void order_unlink_and_destroy(
    KingdomsUnit& unit, KingdomsOrder& order, OrderQueueEnv& env
) noexcept {
    const uint32_t primary = unit.node_list;
    ListLink link = selected_head(unit, order.marks);
    uint32_t cursor = load_link(link);
    if (cursor == 0) {
        return;
    }
    const uint32_t self = order_slot(env, &order);
    while (cursor != self) {
        KingdomsOrder* node = order_from_slot(env, cursor);
        if (node == nullptr) {
            return;
        }
        link = next_link(node);
        cursor = node->next;
        if (cursor == 0) {
            return;
        }
    }
    store_link(link, order.next);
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
    ListLink link = link_to(&unit.node_list);
    uint32_t cursor = load_link(link);
    while (cursor != self) {
        KingdomsOrder* node = order_from_slot(env, cursor);
        if (node == nullptr) {
            not_implemented("order link");
        }
        link = next_link(node);
        cursor = node->next;
    }
    uint32_t rest = order->next;
    store_link(link, rest);
    while (rest != 0) {
        KingdomsOrder* node = order_from_slot(env, rest);
        link = next_link(node);
        rest = node->next;
    }
    store_link(link, self);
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
    KingdomsOrder& parked = order_store_take(env);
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
    ListLink link = link_to(&unit.node_list);
    for (uint32_t cursor = load_link(link); cursor != 0;) {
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
        link = next_link(queued);
        cursor = queued->next;
    }
    order->next = 0;
    store_link(link, order_slot(env, order));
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
    KingdomsOrder& order = order_store_take(env);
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

KingdomsUnit* sim_worker_target(const OrderQueueEnv& env, const KingdomsUnit* worker) noexcept {
    const auto* order = worker ? order_from_slot(env, worker->node_list) : nullptr;
    return order ? unit_from_token(env, order->target) : nullptr;
}

void sim_or_child_flag(KingdomsOrder* order, uint32_t bits) noexcept {
    if (order)
        order->tail_a |= bits;
}

void sim_replace_bound_object(KingdomsOrder& order, uint32_t goal, OrderQueueEnv& env) noexcept {
    auto& hooks = env.hooks;
    const auto& unit = must(unit_from_token(env, order.bound), "order bound");
    if (!unit.motion)
        return;
    const auto navigator = [&] {
        return need(hooks.navigator_of, "navigator_of")(hooks.context, unit.motion);
    };
    if (order.tail_b) {
        const auto path = navigator();
        if (!path)
            stop("goal navigator");
        need(hooks.bind_goal, "bind_goal")(hooks.context, path, 0);
        if (order.tail_b) {
            need(hooks.release_goal, "release_goal")(hooks.context, order.tail_b, 1);
            goal_store_release(must(env.goals, "goals"), order.tail_b);
        }
        order.tail_b = 0;
    }
    if (goal) {
        order.tail_b = goal;
        order.tail_a &= 0xffffc8ffu;
    }
    if (const auto path = navigator())
        need(hooks.bind_goal, "bind_goal")(hooks.context, path, goal);
}

void order_attach_circle(
    KingdomsOrder& order, const int32_t* position, uint32_t extra, OrderQueueEnv& env
) noexcept {
    if (can_fly(env, order)) {
        detach_goal(env, order);
        return;
    }
    const uint32_t storage = take_goal<0x14u>(env.goals);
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
    const uint32_t storage = take_goal<0x18u>(env.goals);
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
    const uint32_t storage = take_goal<0x18u>(env.goals);
    const uint32_t goal =
        need(env.hooks.make_rect, "make_rect")(env.hooks.context, storage, order, first, second);
    need(env.hooks.replace_goal, "replace_goal")(env.hooks.context, order, goal);
}

void order_rebind_target(KingdomsOrder& order, KingdomsUnit* target, OrderQueueEnv& env) noexcept {
    unlink_callback(env, order);
    link_callback(env, order, target);
}

void start_building_script(
    KingdomsUnit& unit, uint16_t word, int32_t mobile, OrderQueueEnv& env
) noexcept {
    const int32_t index =
        need(env.hooks.find_script, "find_script")(env.hooks.context, unit, "StartBuilding");
    need(env.hooks.start_script, "start_script")(
        env.hooks.context, unit, index, 0, 0, 2, word, mobile, 0, 0
    );
    need(env.hooks.send_script_call, "send_script_call")(
        env.hooks.context, unit_token(env, &unit), index, 2, word, mobile, 0, 0
    );
}

void sim_script_start_building(
    KingdomsUnit& unit, KingdomsOrder& order, uint16_t word, OrderQueueEnv& env
) noexcept {
    start_building_script(unit, word, 1, env);
    order.marks |= building_started;
}

void sim_save_unit_type_name(void*, uint16_t, OrderQueueEnv&) noexcept {
    not_implemented("sim_save_unit_type_name");
}

uint32_t sim_lookup_unit_type_name(void*, uint32_t, OrderQueueEnv&) noexcept {
    not_implemented("sim_lookup_unit_type_name");
}

KingdomsOrder&
sim_parse_build_script(KingdomsOrder&, KingdomsUnit*, void*, const char*, OrderQueueEnv&) noexcept {
    not_implemented("sim_parse_build_script");
}

int32_t sim_lookup_build_script(
    KingdomsOrder&, const KingdomsUnit&, void*, const char*, OrderQueueEnv&
) noexcept {
    not_implemented("sim_lookup_build_script");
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
                const uint32_t dx = static_cast<uint32_t>(position[0]) -
                                    static_cast<uint32_t>(queued->pos_x) + 0x100000u;
                const uint32_t dz = static_cast<uint32_t>(position[2]) -
                                    static_cast<uint32_t>(queued->pos_z) + 0x100000u;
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
    bool pickup = kind == ground;
    if (!pickup) {
        const uint8_t vtol =
            need(env.hooks.kind_for_name, "kind_for_name")(env.hooks.context, "VTOL_PICKUP");
        pickup = kind == vtol;
    }
    if (pickup) {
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
    if ((unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) == 0 && engage == 0 && force == 0) {
        return 0;
    }
    if ((unit.flags & OA_KINGDOMS_UNIT_FIRE_ORDER) == 0 && engage == 0) {
        return 0;
    }
    const uint8_t kind = choose(env, 3, unit, &other, nullptr);
    if (kind == 0) {
        return 0;
    }
    const bool maneuver_gate =
        force != 0 ||
        ((unit.flags & OA_KINGDOMS_UNIT_MOVE_ORDER) == ordered_move_flags && engage == 0);
    if (maneuver_gate && unit.motion != 0) {
        const OrderPoint here{unit.pos_x, unit.pos_y, unit.pos_z};
        const uint8_t approach = choose(env, 2, unit, nullptr, &here);
        if (approach == 0) {
            return 0;
        }
        const int32_t at[3] = {unit.pos_x, unit.pos_y, unit.pos_z};
        const int32_t* maneuver_at = position != nullptr ? position : at;
        KingdomsOrder& first = order_store_take(env);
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
        KingdomsOrder& second = order_store_take(env);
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
    if ((unit.flags & OA_KINGDOMS_UNIT_ARMED) == 0 ||
        (unit.flags & OA_KINGDOMS_UNIT_FIRE_ORDER) != fire_at_will_flags) {
        return 0;
    }
    const uint32_t slot = need(env.hooks.weapon_slot, "weapon_slot")(env.hooks.context, unit);
    KingdomsUnit* picked = sim_pick_nearby_slot(
        unit,
        slot,
        0,
        env.seats,
        must(env.gathered, "gathered"),
        must(env.random_state, "random_state"),
        env.block_when_clear,
        must(env.nearby_hooks, "nearby_hooks")
    );
    return unit_token(env, picked);
}

void sim_clear_unit_callbacks(
    OrderQueueEnv& env, KingdomsUnit& unit, void (*notify)(void*, oa_ref32, int32_t)
) {
    constexpr int32_t lost_target = 8;
    while (unit.callback_list) {
        auto token = unit.callback_list;
        if (unit_from_token(env, read_link(env, token).unit) != &unit)
            not_implemented("order callback link");
        oa::sim::unit_events::notify_and_unlink(
            token,
            [&](oa_ref32 current) { return read_link(env, current).unit; },
            [&](oa_ref32 current) {
                const auto object = read_link(env, current).tail;
                if (object)
                    need(notify, "notify order")(env.hooks.context, object, lost_target);
            },
            [&](oa_ref32 current) {
                auto link = read_link(env, current);
                unlink_callback(env, current, link);
                store_link(env, current, link);
            }
        );
    }
}

} // namespace oa::kingdoms::sim::orders

static_assert(oa::kingdoms::sim::orders::order_queue_not_implemented.size() == 4);
