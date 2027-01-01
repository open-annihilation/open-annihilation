// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/ai.hpp"
#include "oa/sim/scenario/commander_rules.hpp"
#include "tick_internal.hpp"
#include "enhanced_state.hpp"
#include "oa/data/enhanced_mode.hpp"
#include "oa/sim/features_shared/placement.hpp"
#include "oa/sim/unit_events.hpp"
#include "oa/sim/unit_slots_shared.hpp"
#include "oa/sim/weapon_execution/projectile_pool.hpp"
#include "oa/formats/tdf.hpp"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <functional>

namespace oa::sim::match_runtime {

namespace {
constexpr uint32_t unit_damaged_event = 0x10;  // the damage reaction wakes the watchers with it
constexpr uint32_t attack_notice_category = 2; // sound_announce_if_offscreen
constexpr uint16_t board_pinned_flag = 0x80;   // Game.graphics_flags: kills board held open
constexpr int32_t dead_unit_sight_ticks =
    60; // the kill handler remembers the viewer's dead units this long

/// The match's feature types, ground and placement, for the wreck step both
/// games share. A word past the table gives no form.
struct WreckAccess {
    using Record = sim::feature_runtime::PlacedFeature;
    using Point = FixedVec3;
    using Angles = std::array<int16_t, 3>;
    using Pose = sim::features_shared::Pose<Point, Angles>;
    static constexpr uint16_t first_reserved = OA_PLOT_FEATURE_RESERVED;

    World& world;
    sim::feature_runtime::FeatureHost host;
    bool airborne_wrecks_fall{}; ///< The units.airborne-wrecks-fall rule.

    const FeatureDef* wreck_form(uint16_t word) const noexcept {
        return word < world.feature_def_count ? &world.feature_defs[word] : nullptr;
    }

    sim::features_shared::CellIndex index_at(int32_t x, int32_t z) const noexcept {
        const auto* plot = oa::world_plot(&world, x, z);
        return plot != nullptr ? plot - world.plots : sim::features_shared::off_map;
    }

    int32_t ground_height(const Point& at) const noexcept {
        return sim::feature_runtime::sample_height(world, at.x, at.z);
    }

    int32_t sea_level() const noexcept { return world.game.sea_level; }

    Record* place(
        sim::features_shared::CellIndex anchor, uint16_t word, const Pose& pose, uint8_t seat
    ) const noexcept {
        return sim::feature_runtime::place_feature(
            world,
            host,
            static_cast<std::size_t>(anchor),
            word,
            &pose.position,
            pose.angles.data(),
            seat
        );
    }

    static void sink(Record& record, oa_fixed speed) noexcept {
        record.model.velocity.z = 0;
        record.model.velocity.y = speed;
    }

    /// A wreck model at rest above dry ground starts down when the rule is on,
    /// and gravity takes it from there.
    void rest(Record& record) const noexcept {
        auto& model = record.model;
        if (airborne_wrecks_fall && model.velocity.x == 0 && model.velocity.y == 0 &&
            model.velocity.z == 0)
            model.velocity.y = sim::features_shared::first_fall_speed(
                model.position.y, ground_height(model.position)
            );
    }
};

/// Restarts the unit's damage countdown, as every hit does.
///
/// @param[in,out] unit Unit that was hit.
void restart_damage_countdown(oa::Unit& unit) noexcept {
    unit.damage_countdown = damage_script_countdown;
}

/// Compacts empty ownership slots in stable order before a later operation tick.
template <typename Orders>
void prepare_order_ownership(Orders& orders, OrderOwnershipIndex& index, uint32_t tick) {
    const bool previous_holes = index.begin_tick(tick);
    // At the capacity boundary, retain legacy storage reuse instead of
    // allocating to keep holes. Repeated full-capacity replacement can still
    // take the legacy linear cost; bulk deletion below that boundary cannot.
    const bool recover_capacity = orders.size() == orders.capacity() && index.has_holes();
    if (!previous_holes && !recover_capacity)
        return;
    std::erase_if(orders, [](const auto& entry) { return entry == nullptr; });
    index.compacted();
    for (size_t position = 0; position < orders.size(); ++position)
        (void)index.remember_owner(&orders[position]->order, position);
}

/// Keeps the same bounded chain checks while an indexed certificate covers other heads.
template <typename Record>
void check_observer_chain(const Record* head, const Record& entry, bool targeted) noexcept {
    const auto* cursor = head;
    [[maybe_unused]] size_t seen = 0;
    size_t steps = overlay_order_budget;
    while (cursor != nullptr && steps-- > 0) {
        if (cursor == &entry)
            ++seen;
        cursor = cursor->observer_next;
    }
    if (!targeted)
        assert(seen == 0);
    else if (cursor == nullptr)
        assert(seen == 1);
    else
        assert(seen <= 1);
}

/// Updates the next certified node even when its preceding node is unindexed.
template <typename Record>
void update_observer_previous(
    OrderOwnershipIndex* index,
    Record* next,
    [[maybe_unused]] const void* previous,
    const void* replacement,
    [[maybe_unused]] uint32_t slot
) noexcept {
    if (!index || !next)
        return;
    auto* indexed = index->find(&next->order);
    if (!indexed || indexed->observer_slot == OrderOwnershipIndex::uncertified_observer)
        return;
    assert(indexed->observer_slot == slot);
    assert(indexed->observer_previous == previous);
    indexed->observer_previous = replacement;
}
} // namespace

bool side_commander(const oa::World& world, const oa::Unit& unit) noexcept {
    const auto* owner = oa::world_unit_owner(&world, &unit);
    const auto* info = owner != nullptr ? oa::world_player_info(&world, owner) : nullptr;
    const auto* definition = oa::world_unit_def_of(&world, &unit);
    const oa::Side* side = info != nullptr ? oa::world_side(&world, info->side) : nullptr;
    if (info == nullptr || side == nullptr || definition == nullptr)
        return false;
    return formats::tdf::compare_nocase(side->commander, definition->unit_name) == 0;
}

std::size_t Match::order_bucket(const sim::simulation_state::Order* order) noexcept {
    // The entry picked from the order's address cannot change what a match
    // does: a lookup searches only that entry's list, for the record of this
    // very order, and nothing walks the entries or their lists in turn. Where
    // an order lies in memory changes how long finding its record takes,
    // never which record is found.
    // Fibonacci hashing: the top bits of the address times 2^64 / phi.
    constexpr uint64_t golden_multiplier = 0x9e3779b97f4a7c15ull;
    const auto address = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(order));
    return static_cast<std::size_t>((address * golden_multiplier) >> (64 - order_bucket_bits));
}

Match::RuntimeOrder* Match::runtime_order(const sim::simulation_state::Order* order) {
    if (order == nullptr)
        return nullptr;
    if (enhanced_ && enhanced_->order_ownership) {
        const auto* indexed = enhanced_->order_ownership->find(order);
        if (indexed && indexed->owner_index != OrderOwnershipIndex::no_owner) {
            const auto position = static_cast<size_t>(indexed->owner_index);
            assert(
                position < orders_.size() && orders_[position] && &orders_[position]->order == order
            );
            if (position < orders_.size() && orders_[position] &&
                &orders_[position]->order == order)
                return orders_[position].get();
        }
    }
    for (auto* entry = order_buckets_[order_bucket(order)]; entry != nullptr;
         entry = entry->bucket_next)
        if (&entry->order == order)
            return entry;
    return nullptr;
}

const Match::RuntimeOrder* Match::runtime_order(const sim::simulation_state::Order* order) const {
    return const_cast<Match*>(this)->runtime_order(order);
}

Match::RuntimeOrder& Match::adopt_order(std::unique_ptr<RuntimeOrder> entry) {
    auto& record = *entry;
    // An order reaching the unit ends its idle stretch (unit_idle).
    if (record.unit)
        bridge_->runtime(record.unit->record).idle_reported = false;
    if (enhanced_ && enhanced_->order_ownership)
        prepare_order_ownership(orders_, *enhanced_->order_ownership, simulation_.tick);
    orders_.push_back(std::move(entry));
    if (enhanced_ && enhanced_->order_ownership)
        (void)enhanced_->order_ownership->remember_owner(&record.order, orders_.size() - 1);
    auto& head = order_buckets_[order_bucket(&record.order)];
    record.bucket_next = head;
    head = &record;
    return record;
}

void Match::drop_order(const RuntimeOrder& record) {
    auto* index = enhanced_ ? enhanced_->order_ownership.get() : nullptr;
    if (index)
        prepare_order_ownership(orders_, *index, simulation_.tick);
    for (auto** link = &order_buckets_[order_bucket(&record.order)]; *link != nullptr;
         link = &(*link)->bucket_next)
        if (*link == &record) {
            *link = record.bucket_next;
            break;
        }
    if (!index) {
        std::erase_if(orders_, [&](const auto& candidate) { return candidate.get() == &record; });
        return;
    }
    size_t position = orders_.size();
    if (const auto* indexed = index->find(&record.order)) {
        assert(
            indexed->observer_slot == OrderOwnershipIndex::no_observer ||
            indexed->observer_slot == OrderOwnershipIndex::uncertified_observer
        );
        assert(indexed->owner_index != OrderOwnershipIndex::no_owner);
        position = indexed->owner_index;
        assert(position < orders_.size() && orders_[position].get() == &record);
    }
    if (position >= orders_.size() || orders_[position].get() != &record) {
        const auto found = std::find_if(orders_.begin(), orders_.end(), [&](const auto& candidate) {
            return candidate.get() == &record;
        });
        position = static_cast<size_t>(found - orders_.begin());
    }
    if (position < orders_.size()) {
        index->forget(&record.order);
        orders_[position].reset();
        index->removed();
    }
}

Match::RuntimeOrder** Match::observer_head(const sim::simulation_state::Unit& unit) noexcept {
    const auto* first = units_.data();
    if (std::less<>{}(&unit, first) || !std::less<>{}(&unit, first + units_.size()))
        return nullptr;
    return &target_observers_[static_cast<std::size_t>(&unit - first)];
}

void Match::wake_target_observers(sim::simulation_state::Unit& unit, uint32_t event) {
    auto* const* head = observer_head(unit);
    if (head == nullptr)
        return;
    for (auto* entry = *head; entry != nullptr; entry = entry->observer_next) {
        // Every order on the list still targets this unit. The walk raises
        // the event on each of them.
        assert(entry->attack.target == &unit);
        entry->order.raised_events |= event;
    }
}

void Match::react_to_damage(sim::unit_spawn::Slot& target, sim::unit_spawn::Slot* source) {
    wake_target_observers(*target.unit, unit_damaged_event);
    sim::weapon_execution::RetaliationHooks hooks;
    hooks.context = this;
    hooks.rules = rules_view();
    hooks.category_contains = [](void* context, oa::oa_ref32 mask, uint16_t type_index) {
        const auto& masks = static_cast<Match*>(context)->state_.category_masks;
        return mask != 0 && mask <= masks.size() && masks[mask - 1]->contains(type_index);
    };
    hooks.head_order_flags = [](void* context, const oa::Unit& unit, uint32_t* flags) {
        auto& match = *static_cast<Match*>(context);
        const auto* entry = match.runtime_order(match.units_.at(unit.id).primary);
        if (entry == nullptr)
            return false;
        *flags = static_cast<uint32_t>(entry->order.preserve_flags) |
                 static_cast<uint32_t>(entry->extra.command_flags) << 8 |
                 static_cast<uint32_t>(entry->order.flags) << 16;
        return true;
    };
    hooks.queue_attack = [](void* context, oa::Unit& victim, oa::Unit& attacker) {
        return static_cast<Match*>(context)->issue_attack(victim.id, attacker.id, false);
    };
    hooks.random = [](void* context, uint32_t limit) {
        return static_cast<Match*>(context)->random_bounded(limit);
    };
    hooks.computer_alert = [](void* context, oa::Unit& victim, uint32_t tick) {
        auto& match = *static_cast<Match*>(context);
        sim::ai::hold_capturer_builds(match, victim.owner_index, tick);
        TickHost host(match);
        match.note_step(
            sim::simulation_state::clear_orders(match.units_.at(victim.id), false, host)
        );
    };
    oa::Unit* attacker = source != nullptr && source->unit != nullptr ? &source->record : nullptr;
    const auto reaction = sim::weapon_execution::retaliate(state(), target.record, attacker, hooks);
    if (reaction.attack_notice)
        services_.command_sound(target, attack_notice_category);
}

void Match::paralyze(sim::unit_spawn::Slot& target, int16_t amount) {
    auto* head = runtime_order(target.unit->primary);
    const bool head_is_paralyze = head != nullptr && head->order.kind == paralyze_order_kind;
    switch (sim::unit_health::paralyze_action(state(), target.record, head_is_paralyze)) {
    case sim::unit_health::ParalyzeAction::extend:
        head->extra.tolerance += amount;
        break;
    case sim::unit_health::ParalyzeAction::insert:
        (void)insert_ground_order(target.unit_index, paralyze_order_kind, std::nullopt, amount);
        break;
    case sim::unit_health::ParalyzeAction::none:
        break;
    }
}

void Match::apply_damage_event(
    sim::unit_spawn::Slot& target,
    sim::unit_spawn::Slot* source,
    int16_t amount,
    uint8_t kind,
    uint8_t direction
) {
    auto& unit = *target.unit;
    if (!(unit.flags & live_unit_flag) || (unit.flags & death_pending_flag))
        return;
    if (event_wanted<&EventHooks::unit_damaged>()) {
        const auto attacker =
            source != nullptr && source->unit != nullptr ? source->unit_index : uint16_t{};
        emit_event<&EventHooks::unit_damaged>(state(), target.unit_index, attacker, amount, kind);
    }
    if (multiplayer.health_changing != nullptr)
        multiplayer.health_changing(
            multiplayer.context, target.unit_index, static_cast<uint16_t>(amount), kind
        );
    if (kind == healing_kind) {
        if (unit.type)
            unit.health =
                sim::unit_health::healed_health(unit.health, amount, unit.type->maximum_health);
        return;
    }
    restart_damage_countdown(target.record);
    if (kind != non_relayed_kind)
        react_to_damage(target, source);
    unit.record.damage_kind = kind;
    if (source && source->unit) {
        target.record.last_attacker_owner = source->record.owner_index;
        // A dead unit's shot may land after everybody forgot the unit
        // (orders.guard-stale-attacker): its place is not remembered again.
        const bool forgotten = rules().orders.guard_stale_attacker.enabled &&
                               (source->record.flags & live_unit_flag) == 0;
        target.record.last_attacker_id = forgotten ? 0 : source->unit_index;
        if (combat_activity.hit)
            combat_activity.hit(
                combat_activity.context, source->record.owner_index, target.record.owner_index
            );
    }
    if (kind == paralyze_kind) {
        paralyze(target, amount);
        return;
    }
    unit.health =
        static_cast<int16_t>(static_cast<uint16_t>(unit.health) - static_cast<uint16_t>(amount));
    if (unit.health < 1) {
        if (sim::simulation_state::locally_simulated(unit)) {
            unit.flags |= death_pending_flag;
            return;
        }
        unit.health = 0;
    }
    if (kind == weapon_hit_kind) {
        if (auto* instance = this->instance(target.unit_index); instance && instance->script()) {
            const auto heading = static_cast<uint16_t>(static_cast<uint16_t>(direction) << 8);
            const std::array<int32_t, 2> hit{
                sim::unit_movement::cosine_scaled(heading, hit_script_scale),
                sim::unit_movement::sine_scaled(heading, hit_script_scale)
            };
            instance->script()->call(ScriptFunction::hit_by_weapon, hit, false);
            auto percent = 0;
            if (unit.type && unit.type->maximum_health) {
                percent = static_cast<int32_t>(
                    static_cast<uint32_t>(static_cast<int32_t>(unit.health) * 100) /
                    unit.type->maximum_health
                );
                if (percent < 0)
                    percent = 0;
                if (percent > 100)
                    percent = 100;
            }
            const std::array<int32_t, 1> taken{percent};
            instance->script()->call(ScriptFunction::take_damage, taken, false);
        }
    }
}

void Match::capture_unit(sim::unit_spawn::Slot& original, sim::unit_spawn::Slot& capturer) {
    if (!original.unit || !capturer.unit || capturer.unit->owner == nullptr)
        return;
    hand_over(original.unit_index, capturer.record.owner_index, nullptr, false);
}

void Match::transfer_unit(uint16_t unit, uint8_t new_owner, const TransferredUnit* carried) {
    hand_over(unit, new_owner, carried, rules().sharing.keep_unit_states.enabled);
}

namespace {

/// @return true for a building that builds units: a factory
bool factory(const oa::World& world, const oa::Unit& unit) noexcept {
    const auto* def = oa::world_unit_def_of(&world, &unit);
    return def != nullptr && (def->flags & OA_UNIT_DEF_FLAG_BUILDER) != 0 &&
           (unit.flags & OA_UNIT_FLAG_BUILDING) != 0;
}

} // namespace

void Match::hand_over(
    uint16_t unit, uint8_t new_owner, const TransferredUnit* carried, bool keep_settings
) {
    auto& original = slots_.at(unit);
    if (!original.unit || new_owner >= simulation_.players.size())
        return;
    // Read before the captured event or the copy can change the record. A
    // metal maker that rests, here or on its owner's machine, is switched on,
    // and is handed over as such.
    const auto states_before_handover = static_cast<uint8_t>(
        metal_maker_resting(unit)
            ? (original.record.state_flags & ~OA_UNIT_STATE_RESTING) | OA_UNIT_STATE_ACTIVE
            : original.record.state_flags
    );
    const uint8_t from = original.record.owner_index;
    auto& receiver = simulation_.players[new_owner];
    if (original.unit->owner == &receiver)
        return;
    if (!(original.unit->flags & live_unit_flag) || (original.unit->flags & death_pending_flag))
        return;
    if (!receiver.present)
        return;
    constexpr auto captured = static_cast<uint8_t>(DeathKind::captured);
    // The captured event is dispatched with the captured unit (owner 1)
    // before the transfer destroys it.
    scenario_unit_captured(original);
    const bool simulated_here = sim::simulation_state::locally_simulated(*original.unit);
    // The unit's own settings, or those its machine sent with it: this machine's copy of a
    // unit simulated elsewhere need not hold them.
    std::optional<UnitSettings> settings;
    if (keep_settings && carried != nullptr)
        settings = carried->settings;
    else if (keep_settings)
        settings =
            UnitSettings{original.unit->flags & unit_settings_order_mask, states_before_handover};
    if (settings && !standing_orders_valid(settings->orders))
        settings.reset();
    if (simulated_here && receiver.status == OA_PLAYER_STATUS_MIRRORED) {
        // The receiving player's machine creates the unit; here it dies.
        constexpr uint32_t handed_over_cooldown = 150; // ticks it cannot be selected
        original.unit->flags &= ~OA_UNIT_FLAG_SELECTED;
        original.unit->capture_cooldown = handed_over_cooldown;
        if (multiplayer.unit_transferred != nullptr)
            multiplayer.unit_transferred(
                multiplayer.context, unit, new_owner, settings ? &*settings : nullptr
            );
        emit_event<&EventHooks::unit_given>(state(), unit, uint16_t{0}, from, new_owner);
        TickHost(*this).scaled_damage(nullptr, original, lethal_damage, captured);
        return;
    }
    if (receiver.status != OA_PLAYER_STATUS_LOCAL && receiver.status != OA_PLAYER_STATUS_COMPUTER)
        return;
    if (!original.unit->record.type_index)
        return;
    sim::unit_spawn::Request request;
    request.player = new_owner;
    request.type = original.unit->record.type_index;
    request.position = original.unit->position;
    request.finished = true;
    request.state = original.unit->flags & OA_UNIT_FLAG_OCCUPANCY_MASK;
    // A building handed over keeps its facing (units.build-rotation).
    request.facing = unit_build_facing(original.record);
    auto* copy = create(request);
    if (!copy || !copy->unit)
        return;
    // The copy drops the standing move and fire orders it was created with, unless it keeps
    // the old unit's settings, or is a factory that hands its own on to what it builds.
    if (settings)
        copy->unit->flags = (copy->unit->flags & ~unit_settings_order_mask) | settings->orders;
    else if (!rules().orders.factory_standing_orders.enabled || !factory(state(), copy->record))
        copy->unit->flags &= ~(OA_UNIT_FLAG_MOVE_ORDER_MASK | OA_UNIT_FLAG_FIRE_ORDER_MASK);
    emit_event<&EventHooks::unit_given>(state(), unit, copy->unit_index, from, new_owner);
    if (carried != nullptr) {
        // The unit's own machine kills the old unit and shares its death.
        copy->unit->health = carried->health;
        copy->record.build_remaining = carried->build_remaining;
        copy->record.bank = carried->bank;
        copy->yaw = carried->heading;
        copy->record.pitch = carried->pitch;
        for (std::size_t i = 0; i < OA_UNIT_WEAPON_COUNT; ++i)
            if (copy->record.weapons[i].flags & OA_UNIT_WEAPON_ENABLED)
                copy->record.weapons[i].stockpile = carried->stockpiles[i];
    } else {
        copy->unit->health = original.unit->health;
        copy->record.build_remaining = original.record.build_remaining;
        copy->record.bank = original.record.bank;
        copy->yaw = original.yaw;
        copy->record.pitch = original.record.pitch;
        for (std::size_t i = 0; i < OA_UNIT_WEAPON_COUNT; ++i)
            if (copy->record.weapons[i].flags & OA_UNIT_WEAPON_ENABLED)
                copy->record.weapons[i].stockpile = original.record.weapons[i].stockpile;
        TickHost(*this).scaled_damage(nullptr, original, lethal_damage, captured);
    }
    const uint8_t state = settings ? settings->state_flags : states_before_handover;
    set_activation(*copy, state, true);
    set_activation(*copy, static_cast<uint8_t>(~state), false);
}

void Match::spawn_corpse(sim::unit_spawn::Slot& slot, uint8_t wreck_level, bool smoke) {
    constexpr int32_t wreck_smoke_interval = 15;
    constexpr int32_t wreck_smoke_duration = 900;
    auto& world = state();
    auto& unit = slot.record;
    const auto* def = oa::world_unit_def_of(&world, &unit);
    if (def == nullptr)
        return;
    WreckAccess access{world, feature_host(), rules().units.airborne_wrecks_fall.enabled};
    const auto wreck = sim::features_shared::place_wreck(
        access,
        static_cast<uint16_t>(def->corpse),
        wreck_level,
        unit.cell_x,
        unit.cell_z,
        {unit.position, {unit.bank, static_cast<int16_t>(unit.heading), unit.pitch}},
        unit.owner_index,
        (def->flags & OA_UNIT_DEF_FLAG_IS_FEATURE) == 0
    );
    if (wreck.anchor == sim::features_shared::off_map)
        return;
    // unit_died has already fired, and the dead unit's record still holds
    // its position. A placement that returns no feature leaves no wreck.
    if (wreck.record != nullptr)
        emit_event<&EventHooks::wreck_placed>(
            world, slot.unit_index, wreck.word, static_cast<uint32_t>(wreck.anchor)
        );
    if (world.plots[wreck.anchor].feature == wreck.word)
        wrecks_.push_back(
            {wreck.word,
             slot.unit->position,
             unit.bank,
             slot.yaw,
             unit.pitch,
             static_cast<int32_t>(unit.cell_x),
             static_cast<int32_t>(unit.cell_z)}
        );
    // Flying debris shares this layer. Its puffs and sparks can push the
    // whole column out of the queue before the last puff is due.
    if (smoke && wreck.smokes)
        sim::effect_particles::spawn_smoke_column(
            effects(),
            world.game,
            effect_host(),
            unit.position,
            wreck_smoke_interval,
            wreck_smoke_duration,
            sim::effect_particles::layer_smoke
        );
}

void Match::record_death_statistics(
    sim::unit_spawn::Slot& slot, DeathKind death, sim::unit_spawn::Slot* killer
) {
    constexpr uint8_t no_player = 10;
    auto& world = state();
    Player* owner = world_player(&world, slot.record.owner_index);
    const auto killer_player = slot.record.last_attacker_owner;
    const bool finished = std::bit_cast<uint32_t>(slot.record.build_remaining) == 0;
    const auto* definition = fields(slot).definition;
    const bool commander = side_commander(world, slot.record);
    bool counted = false;
    if (death == DeathKind::self_destruct) {
        // Own losses only, unless the local player's row marks the owner.
        const Player* local = world_player(&world, world.game.local_player_index);
        if (owner != nullptr &&
            !(local != nullptr && owner->index < sizeof(local->economy_processed) &&
              local->economy_processed[owner->index] != 0)) {
            counted = true;
            ++owner->losses;
            if (commander)
                ++owner->commanders_lost;
        }
    } else if (
        death == DeathKind::weapon || death == DeathKind::cargo ||
        (death == DeathKind::reclaim && killer_player != no_player &&
         killer_player != slot.record.owner_index)
    ) {
        if (owner != nullptr) {
            counted = true;
            ++owner->losses;
            Player* scorer =
                killer_player != no_player ? world_player(&world, killer_player) : nullptr;
            if (scorer != nullptr && finished && slot.record.owner_index != killer_player)
                ++scorer->kills;
            if (commander) {
                if (scorer != nullptr)
                    ++scorer->commanders_killed;
                ++owner->commanders_lost;
            }
            if (killer != nullptr && finished && slot.record.owner_index != killer_player)
                ++killer->record.veteran_level;
            if (combat_activity.kill)
                combat_activity.kill(combat_activity.context, killer_player);
        }
    }
    // Skirmish and multiplayer games rank the killer on the kills board.
    if (counted && killer_player != no_player) {
        Player* scorer = world_player(&world, killer_player);
        if (scorer != nullptr && !campaign_outcomes_ &&
            sim::simulation_state::player_active(*scorer) &&
            sim::scenario::promote_on_kill_board(world, *scorer) && kill_board.took_lead)
            kill_board.took_lead(
                kill_board.context, killer_player, sim::scenario::board_score(world.game, *scorer)
            );
        if ((world.game.graphics_flags & board_pinned_flag) != 0 && kill_board.flash)
            kill_board.flash(kill_board.context, killer_player, owner->index);
    }
    // Reclaiming credits the unbuilt share of the metal cost.
    if (death == DeathKind::reclaim && killer != nullptr && definition != nullptr) {
        const auto credit =
            (1.0F - slot.record.build_remaining) * static_cast<float>(definition->build_cost_metal);
        credit_metal(killer->record, credit);
    }
}

void Match::release_target_observers(sim::simulation_state::Unit& target) {
    if (enhanced_ != nullptr &&
        enhanced_features_.has(data::enhanced_mode::Feature::ai_strike_retarget))
        enhanced_->ai_retarget.lose_target(
            static_cast<uint16_t>(oa::world_unit_slot(&state(), &target.record))
        );
    auto** head = observer_head(target);
    if (head == nullptr)
        return;
    auto* entry = *head;
    auto* index = enhanced_ ? enhanced_->order_ownership.get() : nullptr;
    std::size_t steps = index ? index->active_count(orders_.size()) : orders_.size();
    while (entry != nullptr && steps-- > 0) {
        auto* next = entry->observer_next;
        if (index) {
            if (auto* indexed = index->find(&entry->order);
                indexed && indexed->observer_slot != OrderOwnershipIndex::uncertified_observer) {
                assert(
                    indexed->observer_slot == static_cast<uint32_t>(head - target_observers_.get())
                );
                indexed->observer_slot = OrderOwnershipIndex::no_observer;
                indexed->observer_previous = nullptr;
            }
        }
        lose_target(*entry, target);
        entry = next;
    }
    *head = nullptr;
}

void Match::forget_attacker(uint16_t dead) {
    for (auto& slot : slots_)
        if (slot.record.last_attacker_id == dead)
            slot.record.last_attacker_id = 0;
}

void Match::lose_target(RuntimeOrder& entry, const sim::simulation_state::Unit& target) {
    constexpr uint32_t target_lost_event = 0x08;
    sim::unit_events::notify_and_unlink(
        entry.attack,
        &AttackOrderState::target,
        [&](AttackOrderState&) { entry.order.raised_events |= target_lost_event; },
        [&](AttackOrderState& attack) {
            if (attack.target == &target)
                attack.target = nullptr;
            if (entry.construction.target == &target)
                entry.construction.target = nullptr;
            entry.observer_next = nullptr;
        }
    );
}

void Match::link_target_observer(RuntimeOrder& entry, sim::simulation_state::Unit* target) {
    // Drop the order from the unit it watches now, so that unit's list no
    // longer reaches it once the order points somewhere else.
    unlink_target_observer(entry);
    auto** head =
        target != nullptr && target->record.type_index != 0 ? observer_head(*target) : nullptr;
    if (head == nullptr) {
        entry.attack.target = nullptr;
        entry.observer_next = nullptr;
        check_target_observer(entry);
        return;
    }
    entry.attack.target = target;
    entry.observer_next = *head;
    auto* index = enhanced_ ? enhanced_->order_ownership.get() : nullptr;
    update_observer_previous(
        index,
        entry.observer_next,
        nullptr,
        &entry.order,
        static_cast<uint32_t>(head - target_observers_.get())
    );
    *head = &entry;
    if (index) {
        if (auto* indexed = index->find(&entry.order);
            indexed && indexed->observer_slot != OrderOwnershipIndex::uncertified_observer) {
            assert(indexed->observer_slot == OrderOwnershipIndex::no_observer);
            assert(indexed->observer_previous == nullptr);
            indexed->observer_slot = static_cast<uint32_t>(head - target_observers_.get());
        }
    }
    check_target_observer(entry);
}

void Match::unlink_target_observer(RuntimeOrder& entry) {
    auto* index = enhanced_ ? enhanced_->order_ownership.get() : nullptr;
    auto* indexed = index ? index->find(&entry.order) : nullptr;
    const bool certified =
        indexed && indexed->observer_slot != OrderOwnershipIndex::uncertified_observer;
    if (entry.attack.target != nullptr) {
        if (auto** link = observer_head(*entry.attack.target)) {
            auto** head = link;
            RuntimeOrder* previous = nullptr;
            if (certified) {
                assert(
                    indexed->observer_slot == static_cast<uint32_t>(head - target_observers_.get())
                );
                if (indexed->observer_previous) {
                    previous = runtime_order(
                        static_cast<const sim::simulation_state::Order*>(indexed->observer_previous)
                    );
                    assert(previous && previous->attack.target == entry.attack.target);
                    if (previous)
                        link = &previous->observer_next;
                }
                assert(*link == &entry);
            } else {
                // Overflow records retain the original bounded chain walk.
                std::size_t steps = index ? index->active_count(orders_.size()) : orders_.size();
                while (*link != nullptr && *link != &entry && steps-- > 0) {
                    previous = *link;
                    link = &(*link)->observer_next;
                }
            }
            if (*link == &entry) {
                update_observer_previous(
                    index,
                    entry.observer_next,
                    &entry.order,
                    previous ? &previous->order : nullptr,
                    static_cast<uint32_t>(head - target_observers_.get())
                );
                *link = entry.observer_next;
            }
#ifndef NDEBUG
            if (certified)
                check_observer_chain(*head, entry, false);
#endif
        } else if (certified) {
            assert(false && "indexed observer target is outside the unit pool");
        }
        entry.attack.target = nullptr;
        entry.observer_next = nullptr;
        if (certified) {
            indexed->observer_slot = OrderOwnershipIndex::no_observer;
            indexed->observer_previous = nullptr;
        }
    } else if (certified) {
        assert(indexed->observer_slot == OrderOwnershipIndex::no_observer);
        assert(indexed->observer_previous == nullptr);
    }
    check_target_observer(entry);
}

void Match::check_target_observer(const RuntimeOrder& entry) const noexcept {
#ifndef NDEBUG
    auto* target = entry.attack.target;
    if (enhanced_ && enhanced_->order_ownership) {
        const auto* indexed = enhanced_->order_ownership->find(&entry.order);
        if (indexed && indexed->observer_slot != OrderOwnershipIndex::uncertified_observer) {
            if (target == nullptr) {
                assert(indexed->observer_slot == OrderOwnershipIndex::no_observer);
                assert(indexed->observer_previous == nullptr);
                assert(entry.observer_next == nullptr);
                return;
            }
            auto* const* head = const_cast<Match*>(this)->observer_head(*target);
            assert(head != nullptr);
            assert(indexed->observer_slot == static_cast<uint32_t>(head - target_observers_.get()));
            if (indexed->observer_previous) {
                const auto* previous = runtime_order(
                    static_cast<const sim::simulation_state::Order*>(indexed->observer_previous)
                );
                assert(
                    previous && previous->attack.target == target &&
                    previous->observer_next == &entry
                );
            } else {
                assert(*head == &entry);
            }
            check_observer_chain(*head, entry, true);
            return;
        }
    }
    for (std::size_t index = 0; index < units_.size(); ++index) {
        const auto* unit = &units_[index];
        auto* cursor = target_observers_[index];
        int seen = 0;
        std::size_t steps = overlay_order_budget;
        while (cursor != nullptr && steps-- > 0) {
            if (cursor == &entry)
                ++seen;
            cursor = cursor->observer_next;
        }
        if (unit != target)
            assert(seen == 0);
        else if (cursor == nullptr)
            assert(seen == 1);
        else
            assert(seen <= 1);
    }
    if (target != nullptr)
        assert(const_cast<Match*>(this)->observer_head(*target) != nullptr);
#else
    (void)entry;
#endif
}

void Match::release_air_driver(uint16_t unit) {
    auto& driver = air_drivers_.at(unit);
    if (!driver.local)
        mirrored_air_goals_.at(unit) = {};
    driver = {};
}

void Match::teardown_dead_unit(sim::unit_spawn::Slot& slot) {
    teardown_dead_unit(slot, {static_cast<DeathKind>(slot.record.damage_kind)});
}

void Match::teardown_dead_unit(sim::unit_spawn::Slot& slot, const KillOutcome& outcome) {
    teardown_dead_unit(slot, outcome, false);
}

void Match::teardown_dead_unit(
    sim::unit_spawn::Slot& slot, const KillOutcome& outcome, bool settled_elsewhere
) {
    auto& unit = *slot.unit;
    if (!(unit.flags & live_unit_flag))
        return;
    emit_event<&EventHooks::unit_died>(state(), slot.unit_index, outcome, settled_elsewhere);
    // The kill handler first leaves the viewer seeing where its own unit died.
    const auto* sight_def = oa::world_unit_def_of(&state(), &slot.record);
    const auto* sight_owner = oa::world_unit_owner(&state(), &slot.record);
    const bool gives_sight = unit_gives_sight(slot.record);
    if (sight_def != nullptr && sight_owner != nullptr && gives_sight &&
        sight_owner->index == sight_.viewpoint_player) {
        auto context = sight_context();
        sim::visibility_state::remember_sight(
            remembered_sight_,
            slot.record.position,
            sight_def->sight_distance,
            static_cast<uint8_t>(static_cast<uint32_t>(sight_def->model_height) >> 16U),
            dead_unit_sight_ticks,
            simulation_.tick,
            context
        );
    }
    // A carried unit leaves its carrier; units it carries die with
    // it, as self-destruct when it self-destructed and as cargo deaths
    // otherwise, and are set down where they hang.
    const auto death = outcome.kind;
    sim::unit_spawn::Slot* killer = nullptr;
    if (slot.record.last_attacker_id != 0 && slot.record.last_attacker_id < slots_.size() &&
        slots_[slot.record.last_attacker_id].unit)
        killer = &slots_[slot.record.last_attacker_id];
    const auto cargo_kind = static_cast<uint8_t>(
        death == DeathKind::self_destruct ? DeathKind::self_destruct : DeathKind::cargo
    );
    const bool carried =
        link_parent(slot.record) != 0 || (carried_deaths_ && carried_deaths_[slot.unit_index] != 0);
    if (carried_deaths_)
        carried_deaths_[slot.unit_index] = 0;
    if (link_parent(slot.record))
        set_carry_link(slot.unit_index, 0, -1, 1);
    while (const auto child = link_first_child(slot.record)) {
        auto& cargo = slots_.at(child);
        if (cargo.unit)
            TickHost(*this).scaled_damage(killer, cargo, lethal_damage, cargo_kind);
        // It explodes on its own turn, after its carrier let it go.
        if (carried_deaths_)
            carried_deaths_[child] = 1;
        set_carry_link(child, 0, -1, 1);
        // A link that does not let go ends the loop.
        if (link_first_child(slot.record) == child)
            break;
    }
    // A death settled on another player's machine plays the unit's Killed
    // script for its flying pieces; the wreck level it picks is not read.
    if (settled_elsewhere && outcome.killed_percent > 0)
        if (auto* instance = this->instance(slot.unit_index); instance && instance->script()) {
            const std::array<int32_t, 1> percent{outcome.killed_percent};
            (void)instance->script()->call(ScriptFunction::killed, percent, true);
        }
    record_death_statistics(slot, death, killer);
    if (speech_hooks_.withdraw != nullptr)
        speech_hooks_.withdraw(speech_hooks_.context, slot.unit_index);
    assign_squad(slot, 0xffffffffu);

    scenario_unit_destroyed(slot);
    sim::weapon_execution::cancel_burst_spawners(
        state(), oa::world_unit_ref(&state(), &slot.record), state_.projectile_compaction
    );
    // Every dead unit's footprint is cleared, buildings included, and the
    // unit leaves its bucket chain.
    auto& projected = begin_spatial_change(slot);
    spatial_.tick = simulation_.tick;
    const auto removed = sim::spatial_state::remove_unit(projected, spatial_, map_listeners_);
    end_spatial_change(true);
    if (removed != sim::spatial_state::Error::none) {
        fault_.note("death occupancy removal rejected spatial state");
        return;
    }
    if (auto* ground = ground_runtime(slot.unit_index))
        ground->project_slot();
    // Then, under line of sight, its own stamp leaves its owner's coverage.
    if ((state().game.visibility_flags & sim::visibility_state::update_sight_grid) != 0 &&
        sight_def != nullptr && sight_owner != nullptr &&
        !sim::visibility_state::unit_unseeing(slot.record)) {
        auto context = sight_context();
        sim::visibility_state::clear_unit_sight(slot.record, *sight_def, *sight_owner, context);
    }
    release_target_observers(*slot.unit);
    const bool finished = std::bit_cast<uint32_t>(slot.record.build_remaining) == 0;
    if (outcome.killed_percent > 0 && finished)
        explode_unit(slot, death == DeathKind::self_destruct, carried);
    if (outcome.wreck_level != 0) {
        spawn_corpse(slot, outcome.wreck_level, death != DeathKind::dismissed);
    }
    if (rules().orders.guard_stale_attacker.enabled)
        forget_attacker(slot.unit_index);
    bridge_->runtime(slot).instance.reset();
    if (self_heal_remainders_)
        self_heal_remainders_[slot.unit_index] = 0;
    unit.object_present = false;
    unit.script_present = false;
    sim::unit_slots_shared::clear_slot(
        slot.record,
        live_unit_flag | death_pending_flag | death_clear_mask,
        world_.types.empty() ? slot.record.def : oa::oa_ref_from_index(dummy_type_index)
    );
    unit.health = 0;
    // The slot waits before a local creation takes it again (units.id-reuse-delay).
    sim::unit_spawn::record_slot_death(state(), state_.tables, slot.record);
    slot.movement_object = 0;
    if (auto* ground = movement_.at(slot.unit_index).get();
        ground != nullptr && !ground->mirrored_driver)
        sim::ground_orders::release_navigation(search_.controller, ground->navigation);
    movement_.at(slot.unit_index).reset();
    release_air_driver(slot.unit_index);
    // A match that has never held an air goal has no air target pointers
    // to clear. Once a flying driver or air goal exists, keep every sweep:
    // an arrived copy can outlive the driver's current goal.
    if (!enhanced_ || !indexes_searches(enhanced_features_) ||
        enhanced_->air_goal_cleanup_required) {
        for (auto& order : orders_)
            if (order)
                sim::air::air_goal_unlink(&order->air_goal, &slot.record);
        for (auto& goal : mirrored_air_goals_)
            sim::air::air_goal_unlink(&goal, &slot.record);
        for (auto& driver : air_drivers_)
            sim::air::air_goal_unlink(&driver.arrived, &slot.record);
    }
    auto& player = world_.players.at(slot.record.owner_index);
    if (player.current_count) {
        const auto count = sim::unit_slots_shared::release_from_owner(player.current_count);
        player.current_count = count.left;
        if (count.last && last_unit.lost != nullptr)
            last_unit.lost(last_unit.context, slot.record.owner_index);
    }
}

} // namespace oa::sim::match_runtime
