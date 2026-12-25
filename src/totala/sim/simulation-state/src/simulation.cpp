// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/simulation_state.hpp"

#include "oa/sim/order_scheduler.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace oa::sim::simulation_state {
namespace {
namespace sched = oa::sim::order_scheduler;

constexpr uint32_t height_dirty = OA_UNIT_FLAG_POSITION_DIRTY,
                   can_hover_type = OA_UNIT_DEF_FLAG_CAN_HOVER;
constexpr uint8_t live_multiplayer_game = 1, periodic_enabled = 2;
// Mission kinds whose orders sit on the second list: BuildWeapon and SelfDestruct.
constexpr uint8_t build_weapon_kind = 13, self_destruct_kind = 38;

// This game's order record, list marks, sleep draw and handler results.
constexpr sched::Parameters ta_order_parameters() {
    sched::Parameters settings;
    settings.timer_bit = 1;
    settings.weapon_mask = 0x10000;
    settings.weapon_slots = 3;
    settings.wake_sent = 0xffffffffu;
    settings.sleep_bias = 30;
    settings.wait_bound = 15;
    settings.retry_bound = 30;
    settings.keep_mask = 4;
    settings.secondary_mask = 4;
    settings.detached_mask = 1;
    settings.retry_mask = 0x80;
    settings.result_advance = 1;
    settings.result_keep = 2;
    settings.result_wait = 3;
    settings.result_keep_too = 4;
    settings.result_done = 5;
    settings.result_rotate = 6;
    settings.result_drop = 8;
    settings.result_retry = 9;
    settings.result_stop = 6;
    settings.result_stop_too = 7;
    settings.count_steps = true;
    settings.bound_walks = true;
    settings.report_ended = true;
    settings.walk_budget = default_order_budget;
    return settings;
}

constexpr sched::Parameters ta_order_settings = ta_order_parameters();

const oa::UnitDef* type(oa::World& w, const oa::Unit& u) noexcept {
    return oa::world_unit_def_of(&w, &u);
}

// UnitDef.water_line is read as an unsigned byte.
uint32_t waterline(const oa::UnitDef& t) noexcept {
    return static_cast<uint8_t>(t.water_line);
}

uint32_t position_word(oa::oa_fixed value) noexcept {
    return static_cast<uint32_t>(value);
}

// The order record and the two list heads this game gives the shared scheduler.
struct TaBinder {
    using Order = ::oa::sim::simulation_state::Order;
    // A list head and an order's link hold the next order's address.
    using Link = Order*;

    oa::World* world{};
    OrderQueue* queue{};
    oa::Unit* unit{};
    Host* host{};
    std::size_t budget{};

    const sched::Parameters& parameters() const { return ta_order_settings; }

    std::size_t& step_budget() { return budget; }

    Order*& primary() { return queue->primary; }

    Order*& secondary() { return queue->secondary; }

    Order*& link(Order& order) { return order.next; }

    Order* at(Link link) const { return link; }

    Link of(Order& order) const { return &order; }

    Link empty() const { return nullptr; }

    uint8_t kind(const Order& order) const { return order.kind; }

    uint8_t& phase(Order& order) { return order.phase; }

    uint32_t& wait(Order& order) { return order.wait_events; }

    uint32_t& wake(Order& order) { return order.wake_tick; }

    uint32_t& raised(Order& order) { return order.raised_events; }

    bool kept(const Order& order) const {
        return (static_cast<uint32_t>(order.preserve_flags) & parameters().keep_mask) != 0;
    }

    bool on_secondary(const Order& order) const {
        return (static_cast<uint32_t>(order.flags) & parameters().secondary_mask) != 0;
    }

    void mark_detached(Order& order) {
        order.flags = static_cast<uint8_t>(order.flags | parameters().detached_mask);
    }

    void mark_retry(Order& order) {
        order.flags = static_cast<uint8_t>(order.flags | parameters().retry_mask);
    }

    uint32_t tick() const { return world->game.tick; }

    uint32_t unit_events() const { return unit->events; }

    void clear_unit_events(uint32_t mask) {
        unit->events = static_cast<uint16_t>(unit->events & ~mask);
    }

    uint32_t draw(uint32_t bound) { return host->random_bounded(bound); }

    uint32_t dispatch(Order& order, uint32_t events) {
        return host->dispatch_mission(*world, *unit, order, events);
    }

    void destroy(Order& order) { host->destroy_order(*unit, order); }

    void clear_weapon(uint32_t slot) { host->clear_weapon_target(*unit, slot); }

    void report(const Order& order, bool done) {
        if (host->order_ends.ended != nullptr)
            host->order_ends.ended(host->order_ends.context, *unit, order, done);
    }

    sched::Fault on_idle() {
        if (locally_simulated(*world, *unit)) {
            const auto* def = type(*world, *unit);
            if (!def)
                return sched::Fault::no_type;
            if (def->default_mission_type != 0)
                host->queue_default_mission(*world, *unit);
        }
        return sched::Fault::none;
    }

    // Asked only when a caller guards the pass. This game does not.
    sched::Guard guard() { return sched::Guard::stop; }
};

StepFault as_step(sched::Fault fault) noexcept {
    switch (fault) {
    case sched::Fault::none:
        return StepFault::none;
    case sched::Fault::budget_spent:
        return StepFault::order_budget_spent;
    case sched::Fault::not_queued:
        return StepFault::order_not_queued;
    case sched::Fault::no_type:
        return StepFault::untyped_unit;
    }
    return StepFault::none;
}
} // namespace

uint8_t lowest_unused_player_mark(const oa::World& w) noexcept {
    for (int32_t mark = 1; mark <= 10; ++mark) {
        bool found = false;
        for (const auto& player : w.game.players)
            if (player_active(player) && static_cast<int32_t>(player.machine_group) == mark)
                found = true;
        if (!found)
            return static_cast<uint8_t>(mark);
    }
    return 0;
}

oa::Unit* nearest_candidate_unit(
    oa::World& w,
    std::span<const uint8_t> relation,
    int32_t x,
    int32_t z,
    const CandidateFilter& filter
) noexcept {
    // The occupancy bit set in states 2 and 3, and the move-rate bit set in tiers 2 and 3.
    constexpr uint32_t occupancy_upper_states = 0x2u;
    constexpr uint32_t move_rate_upper_tiers = 0x8u;
    constexpr uint32_t widened_skip =
        occupancy_upper_states | move_rate_upper_tiers | OA_UNIT_FLAG_NOT_SELECTABLE;
    // Unit.last_occupy_code of a unit fully under water.
    constexpr uint32_t submerged_occupy_code = 3;
    oa::Unit* best = nullptr;
    auto best_metric = static_cast<int32_t>(0x7fffffff);
    for (uint8_t index = 0; index < OA_PLAYER_COUNT; ++index) {
        const auto& player = w.game.players[index];
        if (!player_slot_active(index, player) || relation[player.index] != 0)
            continue;
        uint32_t count = 0;
        auto* units = oa::world_player_units(&w, &player, &count);
        for (uint32_t i = 0; i < count; ++i) {
            auto& unit = units[i];
            const auto flags = unit.flags;
            if ((flags & OA_UNIT_FLAG_LIVE) == 0 || (unit.state_flags & OA_UNIT_STATE_CLOAKED) != 0)
                continue;
            if (filter.skip_dying &&
                ((flags & OA_UNIT_FLAG_DEATH_PENDING) != 0 || unit.health <= 0))
                continue;
            if (filter.widened_flags) {
                if ((flags & widened_skip) != 0)
                    continue;
            } else if (
                (flags & OA_UNIT_FLAG_OCCUPANCY_MASK) == 2 ||
                (flags & OA_UNIT_FLAG_NOT_SELECTABLE) != 0
            ) {
                continue;
            }
            if (filter.skip_submerged) {
                uint32_t occupy_code = 0;
                std::memcpy(&occupy_code, unit.last_occupy_code, sizeof occupy_code);
                if (occupy_code == submerged_occupy_code)
                    continue;
            }
            const auto dx =
                static_cast<int32_t>(static_cast<uint32_t>(x) - position_word(unit.position.x));
            const auto dz =
                static_cast<int32_t>(static_cast<uint32_t>(z) - position_word(unit.position.z));
            const auto x_high = static_cast<uint32_t>(
                static_cast<uint64_t>(static_cast<int64_t>(dx) * static_cast<int64_t>(dx)) >> 32
            );
            const auto z_high = static_cast<uint32_t>(
                static_cast<uint64_t>(static_cast<int64_t>(dz) * static_cast<int64_t>(dz)) >> 32
            );
            const auto metric = static_cast<int32_t>(x_high + z_high);
            if (metric < best_metric) {
                best = &unit;
                best_metric = metric;
            }
        }
    }
    return best;
}

bool locally_simulated(const oa::World& w, const oa::Unit& u) noexcept {
    const auto* owner = oa::world_unit_owner(&w, &u);
    return owner && owner->in_use && (owner->status == 1 || owner->status == 2);
}

bool unfinished_factory(const oa::World& w, const oa::Unit& u) noexcept {
    constexpr uint32_t states =
        OA_UNIT_FLAG_LIVE | OA_UNIT_FLAG_BUILDING | OA_UNIT_FLAG_DEATH_PENDING;
    const auto* def = oa::world_unit_def_of(&w, &u);
    return def != nullptr && (def->flags & OA_UNIT_DEF_FLAG_BUILDER) != 0 && u.movement == 0 &&
           u.health > 0 && u.build_remaining > 0 &&
           (u.flags & states) == (OA_UNIT_FLAG_LIVE | OA_UNIT_FLAG_BUILDING);
}

bool unit_selectable(const oa::World& w, const oa::Unit& u, bool unfinished_factories) {
    const auto unfinished = u.build_remaining;
    if (unfinished_factories && u.capture_cooldown == 0 && u.attach_parent == 0 &&
        unfinished_factory(w, u))
        return true;
    // The float compare accepts unordered as well as equal.
    if (!(u.flags & OA_UNIT_FLAG_SELECTABLE) || (unfinished != 0 && !std::isnan(unfinished)) ||
        u.capture_cooldown)
        return false;
    const auto parent = oa::oa_unit_slot_from_ref(u.attach_parent);
    if (parent >= w.unit_slot_count)
        return false;
    return !parent || (w.units[parent].flags & OA_UNIT_FLAG_AIR_BASE) != 0;
}

StepFault remove_order(OrderQueue& queue, oa::Unit& unit, Order& order, Host& host) {
    TaBinder binder;
    binder.queue = &queue;
    binder.unit = &unit;
    binder.host = &host;
    return as_step(sched::remove_order(binder, order));
}

StepFault rotate_primary(OrderQueue& queue, Order& order) {
    TaBinder binder;
    binder.queue = &queue;
    return as_step(sched::rotate_primary(binder, order));
}

StepFault clear_orders(OrderQueue& queue, oa::Unit& unit, bool all, Host& host) {
    TaBinder binder;
    binder.queue = &queue;
    binder.unit = &unit;
    binder.host = &host;
    return as_step(sched::clear_orders(binder, all));
}

StepFault primary_orders(
    oa::World& world, OrderQueue& queue, oa::Unit& unit, Host& host, std::size_t budget
) {
    TaBinder binder;
    binder.world = &world;
    binder.queue = &queue;
    binder.unit = &unit;
    binder.host = &host;
    binder.budget = budget;
    return as_step(sched::primary_orders(binder));
}

StepFault secondary_orders(
    oa::World& world, OrderQueue& queue, oa::Unit& unit, Host& host, std::size_t budget
) {
    TaBinder binder;
    binder.world = &world;
    binder.queue = &queue;
    binder.unit = &unit;
    binder.host = &host;
    binder.budget = budget;
    return as_step(sched::secondary_orders(binder));
}

Order* find_order(const OrderQueue& queue, uint8_t kind) noexcept {
    struct Find {
        using Order = ::oa::sim::simulation_state::Order;
        using Link = Order*;
        const OrderQueue& queue;

        Order* list_for_kind(uint8_t sought) const {
            if (sought == build_weapon_kind || sought == self_destruct_kind)
                return queue.secondary;
            return queue.primary;
        }

        Order* next_of(const Order& order) const { return order.next; }

        Order* at(Link link) const { return link; }

        uint8_t kind(const Order& order) const { return order.kind; }
    };

    Find finder{queue};
    return sched::find_order(finder, kind);
}

StepFault update_height(oa::World& w, oa::Unit& u, Host& h) {
    const auto flags = u.flags;
    const auto* def = type(w, u);
    if (!def)
        return StepFault::untyped_unit;
    const auto& t = *def;
    if (!(flags & height_dirty) && !(t.flags & can_hover_type))
        return StepFault::none;
    u.flags &= ~height_dirty;
    if (!u.movement || (flags & OA_UNIT_FLAG_OCCUPANCY_MASK) != 1)
        return StepFault::none;
    if (t.flags & OA_UNIT_DEF_FLAG_UPRIGHT) {
        int32_t height;
        if (!(t.flags & can_hover_type))
            height = h.terrain_height_under(u);
        else {
            height = static_cast<int32_t>(w.game.sea_level) - static_cast<int32_t>(waterline(t));
            if (height < h.terrain_height_under(u))
                height = h.terrain_height_under(u);
        }
        u.position.y = static_cast<oa::oa_fixed>(static_cast<uint32_t>(height) << 16);
    } else if (t.flags & OA_UNIT_DEF_FLAG_FLOATER) {
        u.position.y = static_cast<oa::oa_fixed>((waterline(t) * 0xffffu + w.game.sea_level) << 16);
    } else
        h.settle_on_ground(u);
    return StepFault::none;
}

bool self_heal_due(
    const data::match_rules::RepairHealtimeSelfHeal& rule,
    int16_t heal_time,
    int16_t health,
    uint32_t maximum_health,
    float build_remaining,
    uint32_t tick
) noexcept {
    constexpr uint32_t base_cadence_mask = 7;
    constexpr uint32_t heal_time_mask_bits = 0xff;
    if (heal_time == 0 || static_cast<uint32_t>(static_cast<int32_t>(health)) >= maximum_health)
        return false;
    if (rule.skip_under_construction && std::bit_cast<uint32_t>(build_remaining) != 0)
        return false;
    if (rule.cadence == data::match_rules::RepairHealtimeSelfHealCadence::healtime_mask)
        return (tick & (static_cast<uint32_t>(static_cast<uint16_t>(heal_time)) &
                        heal_time_mask_bits)) == 0;
    return (tick & base_cadence_mask) == 0;
}

bool heal_per_second_due(
    int16_t heal_time, int16_t health, uint32_t maximum_health, float build_remaining
) noexcept {
    return heal_time > 0 && health > 0 && static_cast<uint32_t>(health) < maximum_health &&
           std::bit_cast<uint32_t>(build_remaining) == 0;
}

float self_heal_rate(
    const data::match_rules::RepairHealtimeSelfHeal& rule, int16_t heal_time
) noexcept {
    constexpr int64_t work_per_heal_time = 8;
    constexpr int64_t ticks_per_worker_second = 30;
    const int64_t multiplier = rule.work_multiplier;
    if (rule.cadence == data::match_rules::RepairHealtimeSelfHealCadence::healtime_mask) {
        const int64_t work = static_cast<int64_t>(heal_time) * work_per_heal_time * multiplier;
        return static_cast<float>(static_cast<int32_t>(work / ticks_per_worker_second));
    }
    const auto work = static_cast<uint64_t>(static_cast<uint16_t>(heal_time)) *
                      static_cast<uint64_t>(work_per_heal_time) * static_cast<uint64_t>(multiplier);
    return static_cast<float>(
        static_cast<uint32_t>(work / static_cast<uint64_t>(ticks_per_worker_second))
    );
}

StepFault update_unit(oa::World& w, OrderQueue& q, oa::Unit& u, Host& h) {
    if (u.script)
        h.tick_script(u, 1);
    if (u.damage_countdown)
        --u.damage_countdown;
    if (u.capture_cooldown)
        --u.capture_cooldown;
    if ((u.flags & OA_UNIT_FLAG_SELECTED) &&
        !unit_selectable(w, u, h.rules.rules().orders.factory_prequeue.enabled))
        u.flags &= ~OA_UNIT_FLAG_SELECTED;
    const auto* def = type(w, u);
    if (w.game.tick % 30 == 0) {
        if (!def)
            return StepFault::untyped_unit;
        const auto maximum = def->max_damage;
        // The division treats the sign-extended health*100 as an unsigned word.
        // A type with no maximum health takes a quotient of 0.
        const auto quotient =
            maximum != 0 ? static_cast<uint32_t>(static_cast<int32_t>(u.health) * 100) / maximum
                         : 0u;
        const auto percent = std::clamp(std::bit_cast<int32_t>(quotient), 0, 100);
        u.previous_health_percent = u.health_percent;
        u.health_percent = static_cast<uint8_t>(percent);
    }
    if (locally_simulated(w, u)) {
        if (!def)
            return StepFault::untyped_unit;
        if (w.environment_enabled && w.environment_damage && w.game.tick % 30 == 0 &&
            std::bit_cast<int16_t>(static_cast<uint16_t>(position_word(u.position.y) >> 16)) <=
                w.game.sea_level &&
            !(def->flags & can_hover_type))
            h.apply_scaled_damage(u, w.environment_damage, 11);
        // The regeneration test reads the type again, after the damage.
        def = type(w, u);
        if (!def)
            return StepFault::untyped_unit;
        const auto& repair = h.rules.rules().repair;
        const bool heals =
            repair.heal_per_second.enabled
                ? heal_per_second_due(def->heal_time, u.health, def->max_damage, u.build_remaining)
                : self_heal_due(
                      repair.healtime_self_heal,
                      def->heal_time,
                      u.health,
                      def->max_damage,
                      u.build_remaining,
                      w.game.tick
                  );
        if (heals)
            h.regenerate_health(u);
        if (const auto fault = primary_orders(w, q, u, h); fault != StepFault::none)
            return fault;
        if (const auto fault = secondary_orders(w, q, u, h); fault != StepFault::none)
            return fault;
        if (u.movement) {
            h.movement_tick(u);
            if (const auto fault = update_height(w, u, h); fault != StepFault::none)
                return fault;
        }
    }
    if (u.flags & OA_UNIT_FLAG_DEATH_PENDING)
        h.kill_unit(u, u.damage_kind);
    return StepFault::none;
}

StepFault update_units(oa::World& w, std::span<OrderQueue> orders, Host& h) {
    if (orders.size() != w.unit_slot_count)
        return StepFault::orders_short;
    w.game.active_unit_count = 0;
    // A unit's fault ends that unit's update only; the pass goes on with the
    // other units and returns the first fault.
    auto first_fault = StepFault::none;
    for (auto& p : w.game.players) {
        if (!player_active(p))
            continue;
        uint32_t count = 0;
        auto* units = oa::world_player_units(&w, &p, &count);
        for (uint32_t i = 0; i < count; ++i) {
            auto& u = units[i];
            if (u.type_index) {
                ++w.game.active_unit_count;
                h.update_wind_generator(u);
                if (p.in_use && (p.status == 1 || p.status == 2))
                    h.tick_weapon_aim(u);
                const auto fault = update_unit(w, orders[oa::world_unit_slot(&w, &u)], u, h);
                if (first_fault == StepFault::none)
                    first_fault = fault;
            }
        }
        if ((w.game.session_flags & live_multiplayer_game) && p.in_use &&
            (p.status == 1 || p.status == 2))
            h.local_player_ticked(p);
    }
    if ((w.game.periodic_flags & periodic_enabled) && !h.is_key_down(0xf9)) {
        w.game.periodic_countdown = std::bit_cast<int16_t>(
            static_cast<uint16_t>(static_cast<uint16_t>(w.game.periodic_countdown) - 1u)
        );
        if (w.game.periodic_countdown < 1) {
            w.game.periodic_countdown = 90;
            h.select_next_viewpoint_unit();
            h.follow_next_selected(0);
        }
    }
    return first_fault;
}
} // namespace oa::sim::simulation_state
