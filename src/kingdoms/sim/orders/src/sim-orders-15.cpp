// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The order object and the queue on a unit.

#include "oa/kingdoms/sim/orders.hpp"
#include "unit_callback.hpp"
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"

#include "oa/base/bytes.hpp"
#include "oa/data/save_orders.hpp"
#include "oa/formats/tdf.hpp"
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

void sim_notify_bound_object(const KingdomsOrder& order, const OrderQueueEnv& env) noexcept {
    if (!order.tail_b)
        return;
    const auto& unit = must(unit_from_token(env, order.bound), "order bound");
    const auto& hooks = env.hooks;
    const auto path = need(hooks.navigator_of, "navigator_of")(hooks.context, unit.motion);
    if (!path)
        stop("goal navigator");
    need(hooks.bind_goal, "bind_goal")(hooks.context, path, order.tail_b);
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

namespace {
namespace saved = oa::data::save_orders;

constexpr saved::TypeTableLayout build_types{
    .stride = sizeof(KingdomsUnitDef),
    .name_at = offsetof(KingdomsUnitDef, unitname),
    .name_bytes = sizeof(KingdomsUnitDef::unitname),
    .skip_at = offsetof(KingdomsUnitDef, trait_flags),
    .skip_bytes = sizeof(KingdomsUnitDef::trait_flags),
    .skip_mask = OA_KINGDOMS_TRAIT_DOWNLOADABLE,
    .id_at = offsetof(KingdomsUnitDef, id)
};
constexpr saved::OrderKeys order_keys{
    .name_suffix = "_name",
    .goal_suffix = "g",
    .type_key_format = "UTYPENAME%4d",
    .name_key_bytes = saved::key_buffer_limit,
    .goal_key_bytes = saved::key_buffer_limit,
    .blob_bytes = sizeof(SavedOrder),
    .name_limit = 31
};

saved::TypeTable type_table(const OrderQueueEnv& env) noexcept {
    const int32_t count = must(env.game, "match").unit_def_count;
    if (count <= 0)
        return {};
    if (!env.unit_defs)
        stop("unit definitions");
    return {reinterpret_cast<const uint8_t*>(env.unit_defs), static_cast<uint32_t>(count)};
}
} // namespace

void sim_save_unit_type_name(
    oa::data::save_bank::Bank& section, uint16_t type_index, const OrderQueueEnv& env
) noexcept {
    saved::write_type_name(type_table(env), build_types, order_keys, &section, type_index);
}

uint16_t sim_lookup_unit_type_name(
    oa::data::save_bank::Bank& section, uint16_t type_index, const OrderQueueEnv& env
) noexcept {
    return saved::resolve_type(
        type_table(env),
        build_types,
        order_keys,
        &section,
        type_index,
        oa::formats::tdf::compare_nocase
    );
}

uint8_t* GoalStore::slot(oa_ref32 token) const noexcept {
    if (!token || token > slot_count || !bytes || !in_use || !in_use[token - 1])
        stop("goal token");
    return bytes + static_cast<std::size_t>(token - 1) * goal_slot_bytes;
}

namespace {

using oa::data::save_bank::Bank;

constexpr saved::OrderRecordLayout saved_order_layout{
    sizeof(SavedOrder),
    offsetof(SavedOrder, unit_slot),
    offsetof(SavedOrder, kind),
    offsetof(SavedOrder, goal_code),
    offsetof(SavedOrder, count)
};
constexpr const char* build_names[]{"MobileBuild", "VTOL_MobileBuild", "BuildingBuild"};

struct SavedLinks {
    OrderQueueEnv& env;
    oa_ref32 token{};
    movement::GoalHooks hooks{};

    explicit SavedLinks(OrderQueueEnv& queue, oa_ref32 slot = 0) : env(queue), token(slot) {
        hooks.context = this;
        hooks.link_make =
            [](void* context, movement::AirborneLink* link, KingdomsUnit* unit, uint32_t extra) {
                auto& active = *static_cast<SavedLinks*>(context);
                make_unit_link(*link, 0, unit, unit_token(active.env, unit), extra);
            };
        hooks.link_unlink = [](void* context, movement::AirborneLink* link) {
            unlink_callback(static_cast<SavedLinks*>(context)->env, 0, *link);
        };
        hooks.link_rebind = [](void* context, movement::AirborneLink* link, KingdomsUnit* target) {
            auto& active = *static_cast<SavedLinks*>(context);
            rebind_flying_goal_link(active.env, active.token, *link, target);
        };
        hooks.unit_from_word = [](void* context, uint32_t word, void* bank) {
            auto& bound = static_cast<SavedLinks*>(context)->env.hooks;
            return need(bound.saved_unit, "saved_unit")(
                bound.context, word, *static_cast<Bank*>(bank)
            );
        };
    }
};

struct OrderSave {
    const KingdomsOrder& order;
    OrderQueueEnv& env;

    static bool matches(uint16_t, const void* unit, void* context) {
        const auto& save = *static_cast<OrderSave*>(context);
        const auto& bound = must(unit_from_token(save.env, save.order.bound), "order bound");
        return bound.slot_index == static_cast<const KingdomsUnit*>(unit)->slot_index;
    }

    static void write_goal(
        const uint8_t*, const uint8_t*, Bank* bank, const char* key, int32_t code, void* context
    ) {
        const auto& save = *static_cast<OrderSave*>(context);
        auto& env = save.env;
        const auto& store = must(env.goals, "goals");
        const oa_ref32 token = save.order.tail_b;
        switch (code) {
        case 2: {
            const auto goal = store.read<movement::VtolGoal>(token);
            SavedLinks links{env};
            (void)movement::path_save_vtol_goal(
                goal,
                unit_from_token(env, goal.unit),
                unit_from_token(env, goal.target),
                bank,
                key,
                links.hooks
            );
            break;
        }
        case 3: {
            PlacementHooks hooks{};
            hooks.context = &env;
            hooks.unit = [](void* owner, oa_ref32 ref) -> const KingdomsUnit& {
                return must(
                    unit_from_token(*static_cast<OrderQueueEnv*>(owner), ref), "sliding unit"
                );
            };
            (void)seek_goal_write(store.read<SeekGoal>(token), *bank, key, hooks);
            break;
        }
        case 4:
            (void)movement::path_save_circle_goal(
                store.read<movement::CircleGoal>(token), bank, key
            );
            break;
        case 5:
            (void)movement::path_save_ring_goal(store.read<movement::RingGoal>(token), bank, key);
            break;
        case 6:
            (void)movement::path_save_rect_goal(store.read<movement::RectGoal>(token), bank, key);
            break;
        default:
            stop("saved goal");
        }
    }

    uint32_t goal_code() const {
        if (!order.tail_b)
            return 0;
        const auto& store = must(env.goals, "goals");
        switch (store.read<OrderTarget::Owner>(order.tail_b).kind) {
        case flying_target_kind:
            return 2;
        case seek_kind:
            return 3;
        case GoalStore::circle:
            return 4;
        case GoalStore::ring:
            return 5;
        case GoalStore::rectangle:
            return 6;
        default:
            stop("movement goal");
        }
    }

    uint16_t live_slot(oa_ref32 token) const {
        const auto* unit = unit_from_token(env, token);
        return unit && (unit->flags & OA_KINGDOMS_UNIT_ALIVE) ? unit->slot_index : 0;
    }

    static void encode(const uint8_t* bytes, uint8_t* blob, void*) {
        using oa::base::bytes::store_le16;
        using oa::base::bytes::store_le32;
        SavedOrder order{};
        std::memcpy(&order, bytes, sizeof order);
        store_le16(blob + offsetof(SavedOrder, unit_slot), order.unit_slot);
        store_le16(blob + offsetof(SavedOrder, target_slot), order.target_slot);
        store_le32(blob + offsetof(SavedOrder, goal_code), order.goal_code);
        blob[offsetof(SavedOrder, kind)] = order.kind;
        blob[offsetof(SavedOrder, state)] = order.state;
        store_le32(blob + offsetof(SavedOrder, pieces), order.pieces);
        store_le32(blob + offsetof(SavedOrder, wake_tick), order.wake_tick);
        store_le32(blob + offsetof(SavedOrder, pos_x), static_cast<uint32_t>(order.pos_x));
        store_le32(blob + offsetof(SavedOrder, pos_y), static_cast<uint32_t>(order.pos_y));
        store_le32(blob + offsetof(SavedOrder, pos_z), static_cast<uint32_t>(order.pos_z));
        store_le32(blob + offsetof(SavedOrder, mark), order.mark);
        store_le32(blob + offsetof(SavedOrder, carried_pair), order.carried_pair);
        store_le32(blob + offsetof(SavedOrder, span_a), static_cast<uint32_t>(order.span_a));
        store_le32(blob + offsetof(SavedOrder, span_b), static_cast<uint32_t>(order.span_b));
        store_le32(blob + offsetof(SavedOrder, span_c), static_cast<uint32_t>(order.span_c));
        store_le32(blob + offsetof(SavedOrder, span_d), static_cast<uint32_t>(order.span_d));
        store_le32(blob + offsetof(SavedOrder, span_e), static_cast<uint32_t>(order.span_e));
        store_le32(blob + offsetof(SavedOrder, span_f), static_cast<uint32_t>(order.span_f));
        store_le32(blob + offsetof(SavedOrder, count), static_cast<uint32_t>(order.count));
        store_le32(blob + offsetof(SavedOrder, extra), static_cast<uint32_t>(order.extra));
        store_le32(blob + offsetof(SavedOrder, limit), static_cast<uint32_t>(order.limit));
        store_le32(blob + offsetof(SavedOrder, marks), order.marks);
        store_le32(blob + offsetof(SavedOrder, tail_a), order.tail_a);
    }
};

template <class Transfer>
saved::SavedOrderCall order_transfer(Transfer& binding) {
    const auto& env = binding.env;
    saved::SavedOrderCall call{};
    call.types = type_table(env);
    call.type_layout = build_types;
    call.keys = order_keys;
    call.record = saved_order_layout;
    call.hooks.context = &binding;
    call.hooks.mission_name = [](uint8_t kind, void* context) {
        auto& hooks = static_cast<Transfer*>(context)->env.hooks;
        return need(hooks.script_name, "script_name")(hooks.context, kind);
    };
    call.hooks.build_names = build_names;
    call.hooks.build_name_count = std::size(build_names);
    return call;
}

struct OrderLoad {
    KingdomsOrder& order;
    OrderQueueEnv& env;
    Bank* section{};
    uint32_t target_word{};
    uint8_t identified{};

    KingdomsUnit* resolve(uint32_t word, Bank& bank) const {
        auto& hooks = env.hooks;
        return need(hooks.saved_unit, "saved_unit")(hooks.context, word, bank);
    }

    static uint8_t identify(const char* label, void* context) {
        auto& load = *static_cast<OrderLoad*>(context);
        auto& hooks = load.env.hooks;
        load.identified = need(hooks.kind_for_name, "kind_for_name")(hooks.context, label);
        return load.identified;
    }

    static void decode(const uint8_t* blob, uint8_t* bytes, void* context) {
        using oa::base::bytes::load_le16;
        using oa::base::bytes::load_le32;
        SavedOrder image{};
        image.unit_slot = load_le16(blob + offsetof(SavedOrder, unit_slot));
        image.target_slot = load_le16(blob + offsetof(SavedOrder, target_slot));
        image.goal_code = load_le32(blob + offsetof(SavedOrder, goal_code));
        image.kind = blob[offsetof(SavedOrder, kind)];
        image.state = blob[offsetof(SavedOrder, state)];
        image.pieces = load_le32(blob + offsetof(SavedOrder, pieces));
        image.wake_tick = load_le32(blob + offsetof(SavedOrder, wake_tick));
        image.pos_x = static_cast<int32_t>(load_le32(blob + offsetof(SavedOrder, pos_x)));
        image.pos_y = static_cast<int32_t>(load_le32(blob + offsetof(SavedOrder, pos_y)));
        image.pos_z = static_cast<int32_t>(load_le32(blob + offsetof(SavedOrder, pos_z)));
        image.mark = load_le32(blob + offsetof(SavedOrder, mark));
        image.carried_pair = load_le32(blob + offsetof(SavedOrder, carried_pair));
        image.span_a = static_cast<int32_t>(load_le32(blob + offsetof(SavedOrder, span_a)));
        image.span_b = static_cast<int32_t>(load_le32(blob + offsetof(SavedOrder, span_b)));
        image.span_c = static_cast<int32_t>(load_le32(blob + offsetof(SavedOrder, span_c)));
        image.span_d = static_cast<int32_t>(load_le32(blob + offsetof(SavedOrder, span_d)));
        image.span_e = static_cast<int32_t>(load_le32(blob + offsetof(SavedOrder, span_e)));
        image.span_f = static_cast<int32_t>(load_le32(blob + offsetof(SavedOrder, span_f)));
        image.count = static_cast<int32_t>(load_le32(blob + offsetof(SavedOrder, count)));
        image.extra = static_cast<int32_t>(load_le32(blob + offsetof(SavedOrder, extra)));
        image.limit = static_cast<int32_t>(load_le32(blob + offsetof(SavedOrder, limit)));
        image.marks = load_le32(blob + offsetof(SavedOrder, marks));
        image.tail_a = load_le32(blob + offsetof(SavedOrder, tail_a));
        static_cast<OrderLoad*>(context)->target_word =
            load_le32(blob + offsetof(SavedOrder, target_slot));
        std::memcpy(bytes, &image, sizeof image);
    }

    KingdomsUnit* live_unit(uint16_t index) const {
        const auto& game = *env.game;
        const auto ref = game.unit_array_begin +
                         static_cast<uint32_t>(index) * static_cast<uint32_t>(sizeof(KingdomsUnit));
        auto* owner = index && ref <= game.unit_array_end ? unit_from_token(env, ref) : nullptr;
        return owner && (owner->flags & OA_KINGDOMS_UNIT_ALIVE) ? owner : nullptr;
    }

    bool accept(uint16_t index, const void* actor) const {
        if (!identified)
            return false;
        auto* owner = live_unit(index);
        if (owner != actor)
            return false;
        order.bound = unit_token(env, owner);
        link_callback(env, order, resolve(target_word, *section));
        return !static_cast<uint16_t>(target_word) || order.target;
    }

    void restore_fields(const SavedOrder& image) const {
        order.kind = image.kind;
        order.state = image.state;
        order.pieces = image.pieces;
        order.wake_tick = image.wake_tick;
        order.pos_x = image.pos_x;
        order.pos_y = image.pos_y;
        order.pos_z = image.pos_z;
        order.mark_x = static_cast<int16_t>(image.mark);
        order.mark_z = static_cast<int16_t>(image.mark >> 16);
        order.carried_pair = image.carried_pair;
        order.span_a = image.span_a;
        order.span_b = image.span_b;
        order.span_c = image.span_c;
        order.span_d = image.span_d;
        order.span_e = image.span_e;
        order.span_f = image.span_f;
        order.count = image.count;
        order.extra = image.extra;
        order.limit = image.limit;
        order.marks = image.marks;
        order.tail_a = image.tail_a;
    }

    void read_goal(const char* key, int32_t code) {
        if (code < 2 || code > 6) {
            order.kind = 0;
            return;
        }
        auto& store = must(env.goals, "goals");
        const auto token = take_goal<goal_slot_bytes>(&store);
        switch (code) {
        case 2: {
            SavedLinks links{env, token};
            movement::VtolGoal goal{};
            (void)movement::path_load_vtol_goal(goal, section, key, links.hooks);
            // The bank reader restores the held unit but leaves its saved slot word.
            // The live navigator follows a packed unit reference, just like the order.
            goal.unit = unit_token(env, live_unit(static_cast<uint16_t>(goal.unit)));
            goal.owner = {flying_target_kind, order.self};
            std::memcpy(store.slot(token), &goal, sizeof goal);
            break;
        }
        case 3: {
            PlacementHooks hooks{};
            hooks.context = this;
            hooks.unit_from_word = [](void* context, uint32_t word, Bank& bank) {
                auto& load = *static_cast<OrderLoad*>(context);
                return unit_token(load.env, load.resolve(word, bank));
            };
            SeekGoal goal{};
            (void)seek_goal_read(goal, order, *section, key, hooks);
            std::memcpy(store.slot(token), &goal, sizeof goal);
            break;
        }
        case 4: {
            movement::CircleGoal goal{};
            movement::GoalNavigator navigator{};
            navigator.unit = order.bound;
            (void)movement::path_load_circle_goal(goal, &navigator, section, key);
            store.put_fixed(token, GoalStore::circle, order.self, goal);
            break;
        }
        case 5: {
            movement::RingGoal goal{};
            movement::GoalNavigator navigator{};
            navigator.unit = order.bound;
            (void)movement::path_load_ring_goal(goal, &navigator, section, key);
            store.put_fixed(token, GoalStore::ring, order.self, goal);
            break;
        }
        case 6: {
            movement::RectGoal goal{};
            (void)movement::path_load_rect_goal(goal, section, key);
            store.put_fixed(token, GoalStore::rectangle, order.self, goal);
            break;
        }
        }
        order.tail_b = token;
    }
};

} // namespace

KingdomsOrder& sim_parse_build_script(
    KingdomsOrder& order, KingdomsUnit* unit, Bank* section, const char* name, OrderQueueEnv& env
) noexcept {
    order = {};
    order.self = order_slot(env, &order);
    order.opened_tick = must(env.game, "match").sim_tick;
    OrderLoad load{order, env, section};
    auto call = order_transfer(load);
    call.hooks.compare = oa::formats::tdf::compare_nocase;
    call.hooks.mission_index = OrderLoad::identify;

    call.hooks.decode = OrderLoad::decode;
    call.hooks.owner_accepted = [](uint16_t index, const void* actor, void* context) {
        return static_cast<OrderLoad*>(context)->accept(index, actor);
    };
    call.hooks.read_goal =
        [](uint8_t* bytes, uint8_t*, Bank*, const char* key, int32_t code, void* context) {
            auto& reader = *static_cast<OrderLoad*>(context);
            SavedOrder image{};
            std::memcpy(&image, bytes, sizeof image);
            reader.restore_fields(image);
            reader.read_goal(key, code);
            return reader.order.tail_b != 0;
        };
    SavedOrder image{};
    if (saved::read_order(call, reinterpret_cast<uint8_t*>(&image), nullptr, unit, section, name) &&
        !image.goal_code)
        load.restore_fields(image);
    return order;
}

int32_t sim_lookup_build_script(
    KingdomsOrder& order,
    const KingdomsUnit& unit,
    Bank* section,
    const char* name,
    OrderQueueEnv& env
) noexcept {
    OrderSave save{order, env};
    auto call = order_transfer(save);
    call.hooks.owner_matches = OrderSave::matches;

    call.hooks.encode = OrderSave::encode;
    call.hooks.write_goal = OrderSave::write_goal;

    const SavedOrder image{
        .unit_slot = save.live_slot(order.bound),
        .target_slot = save.live_slot(order.target),
        .goal_code = save.goal_code(),
        .kind = order.kind,
        .state = order.state,
        .pieces = order.pieces,
        .wake_tick = order.wake_tick,
        .pos_x = order.pos_x,
        .pos_y = order.pos_y,
        .pos_z = order.pos_z,
        .mark = static_cast<uint16_t>(order.mark_x) |
                (static_cast<uint32_t>(static_cast<uint16_t>(order.mark_z)) << 16),
        .carried_pair = order.carried_pair,
        .span_a = order.span_a,
        .span_b = order.span_b,
        .span_c = order.span_c,
        .span_d = order.span_d,
        .span_e = order.span_e,
        .span_f = order.span_f,
        .count = order.count,
        .extra = order.extra,
        .limit = order.limit,
        .marks = order.marks,
        .tail_a = order.tail_a
    };
    return saved::write_order(
        call, reinterpret_cast<const uint8_t*>(&image), nullptr, &unit, section, name
    );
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

static_assert(oa::kingdoms::sim::orders::order_queue_not_implemented.empty());
