// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "blast_targets.hpp"
#include "tick_internal.hpp"
#include "oa/sim/projectiles_shared/area_blast.hpp"
#include "oa/sim/projectiles_shared/burst.hpp"
#include "oa/sim/projectiles_shared/shot_pool.hpp"
#include "oa/sim/weapon_execution/interceptor.hpp"
#include "oa/sim/weapon_execution/projectile_contact.hpp"
#include "oa/sim/weapon_execution/projectile_pool.hpp"
#include "oa/sim/weapon_execution/weapon_keys.hpp"
#include "oa/sim/unit_movement/terrain.hpp"

#include <cstring>
#include <limits>
#include <optional>
#include <span>

namespace oa::sim::match_runtime {

namespace {

/// Tells whether a burst spawner's target field holds the point it was aimed
/// at. A mirrored player's ballistic or dropped shot, which apply_shot
/// launches without its aim (the constructors picked in apply_shot's order),
/// keeps an earlier shot's point there.
///
/// @param world the match's world
/// @param shot the spawner
/// @param flags its weapon's flags
/// @return false for such a shot
bool spawner_keeps_aim(const oa::World& world, const oa::Projectile& shot, uint32_t flags) {
    const auto* owner = oa::world_player(&world, shot.owner_index);
    if (owner == nullptr || owner->in_use == 0 || owner->status != OA_PLAYER_STATUS_MIRRORED)
        return true;
    if ((flags & OA_WEAPON_FLAG_BALLISTIC) != 0)
        return false;
    if ((flags &
         (OA_WEAPON_FLAG_VLAUNCH | OA_WEAPON_FLAG_LINE_OF_SIGHT | OA_WEAPON_FLAG_SELF_PROP)) != 0)
        return true;
    return (flags & OA_WEAPON_FLAG_DROPPED) == 0;
}

/// Finds the height of the feature the shot contact test finds under a plot:
/// a direct feature word only within the FeatureDef table, a continuation
/// through its footprint origin's word without that check.
///
/// The height is FeatureDef.height; a match given no table reads the origin
/// plot's (plot_feature_height), which names no feature and so is zero.
///
/// @param world World whose FeatureDef table names the features.
/// @param spatial The match's spatial state, whose canonical plots hold the words.
/// @param index Plot to test.
/// @param height_high What to add to the table's heights, in 256s by feature index; may be empty.
/// @param[out] height The feature's height, set only on success.
/// @return True when the plot holds a feature with a height.
bool plot_feature_height(
    const oa::World& world,
    const sim::spatial_state::World& spatial,
    std::size_t index,
    std::span<const uint8_t> height_high,
    int32_t& height
) {
    const bool table = world.feature_defs != nullptr;
    auto origin = index;
    auto word = sim::spatial_state::plot_feature_word(spatial, index);
    if (word < sim::spatial_state::first_reserved_feature) {
        if (table && static_cast<int32_t>(word) >= world.game.feature_def_count)
            return false;
    } else {
        if (word != sim::spatial_state::feature_continuation)
            return false;
        const auto back =
            static_cast<std::size_t>(sim::spatial_state::plot_feature_back_z(spatial, index)) *
                spatial.terrain_width +
            sim::spatial_state::plot_feature_back_x(spatial, index);
        if (back > index)
            return false;
        origin = index - back;
        word = sim::spatial_state::plot_feature_word(spatial, origin);
        if (word >= sim::spatial_state::first_reserved_feature)
            return false;
    }
    if (!table) {
        height = sim::spatial_state::plot_feature_height(spatial, origin);
        return true;
    }
    // A continuation's word outside the table names no feature.
    if (word >= world.feature_def_count)
        return false;
    constexpr int32_t high_step = 256;
    height = static_cast<uint8_t>(world.feature_defs[word].height);
    if (word < height_high.size())
        height += height_high[word] * high_step;
    return true;
}

/// Tells whether a ballistic shell explodes when its weapontimer runs out.
///
/// 3.1c explodes it only when the weapon has burnblow; under
/// weapons.timed-shell-detonation's not-noautorange rule it explodes unless the
/// weapon has noautorange. Otherwise it goes out in a light puff.
///
/// @param flags WeaponDef.flags
/// @param timed the hack's rules
/// @return true when the shell explodes
bool timed_shell_explodes(
    uint32_t flags, const data::match_rules::WeaponsTimedShellDetonation& timed
) noexcept {
    if (timed.enabled &&
        timed.rule == data::match_rules::WeaponsTimedShellDetonationRule::not_noautorange)
        return (flags & OA_WEAPON_FLAG_NO_AUTO_RANGE) == 0;
    return (flags & OA_WEAPON_FLAG_BURN_BLOW) != 0;
}

} // namespace

class ProjectileDamageHost final : public sim::unit_health::DamageHost {
    Match& match;

    sim::unit_spawn::Slot& slot(const sim::unit_health::Unit& u) {
        return match.spawn_slot(u.identity);
    }

  public:

    explicit ProjectileDamageHost(Match& world) : match(world) { rules = world.rules_view(); }

    bool target_is_live(const sim::unit_health::Unit& u) override {
        return unit_is_live_target(slot(u).unit->flags);
    }

    void apply_health_event(
        sim::unit_health::Unit& target,
        const sim::unit_health::Unit* source,
        const sim::unit_health::HealthEvent& event
    ) override {
        match.apply_damage_event(
            slot(target),
            source ? &slot(*source) : nullptr,
            event.amount,
            event.kind,
            event.direction
        );
    }

    bool target_owner_present(const sim::unit_health::Unit& u) override {
        return slot(u).unit->owner && slot(u).unit->owner->present;
    }

    uint8_t target_owner_status(const sim::unit_health::Unit& u) override {
        return slot(u).unit->owner ? slot(u).unit->owner->status : 0;
    }

    sim::unit_health::RouteIdentity source_owner_route(const sim::unit_health::Unit& u) override {
        const auto& multiplayer = match.multiplayer;
        if (multiplayer.health_route)
            return multiplayer.health_route(multiplayer.context, u.identity);
        match.note_fault("health event route without a multiplayer handler");
        return {};
    }

    sim::unit_health::RouteIdentity fallback_route() override {
        const auto& multiplayer = match.multiplayer;
        if (multiplayer.health_route)
            return multiplayer.health_route(multiplayer.context, 0);
        match.note_fault("health event fallback route without a multiplayer handler");
        return {};
    }

    void share_health_event(
        sim::unit_health::RouteIdentity route, const sim::unit_health::HealthEvent& event
    ) override {
        const auto& multiplayer = match.multiplayer;
        if (multiplayer.health_shared) {
            multiplayer.health_shared(multiplayer.context, route, event);
            return;
        }
        match.note_fault("health event shared without a multiplayer handler");
    }
};

void Match::explode_unit(sim::unit_spawn::Slot& slot, bool self_destruct, bool carried) {
    const auto& definition = *fields(slot).definition;
    const auto* weapon =
        input_.weapons.find(self_destruct ? definition.self_destruct_as : definition.explode_as);
    if (carried) {
        const auto view = rules_view();
        const auto& own = view.unit_type(slot.record.type_index);
        const auto& name =
            self_destruct ? own.transported_self_destruct_as : own.transported_explode_as;
        // A name no weapon has leaves the usual blast.
        if (name.size != 0)
            if (const auto* blast = input_.weapons.find(name.view()))
                weapon = blast;
    }
    if (!weapon)
        return;
    // The stand-in fills only the weapon, both positions and the owner.
    oa::Projectile blast{};
    blast.def = oa::oa_ref_from_index(weapon->registry_index);
    blast.position = slot.record.position;
    blast.origin = slot.record.position;
    blast.owner_index = slot.record.owner_index;
    detonate(blast, nullptr);
}

int32_t
Match::apply_projectile_damage(oa::Projectile& shot, sim::unit_spawn::Slot& target, float scale) {
    const auto* definition = projectile_weapon(shot);
    if (!definition) {
        fault_.note("projectile has no weapon definition");
        return 0;
    }
    // The DAMAGE entry for the target's UNITNAME, else the default.
    const auto* target_definition = fields(target).definition;
    const auto base =
        target_definition
            ? sim::combat_state::damage_against(*definition, target_definition->unit_name)
            : static_cast<int32_t>(definition->default_damage);
    auto* source = projectile_source(shot);
    const auto amount = sim::weapon_execution::projectile_damage(
        base, scale, source ? &source->record : nullptr, state().game, rules_view()
    );
    const auto direction = sim::weapon_execution::impact_direction(
        {shot.position.x, 0, shot.position.z}, target.record
    );
    const auto kind = 1u + ((definition->flags & sim::combat_state::weapon_paralyzer_flag) != 0);
    sim::unit_health::UnitType type{
        fields(target).definition->damage_modifier_fixed,
        static_cast<float>(fields(target).definition->build_cost_energy),
        fields(target).definition->build_time,
        target.unit->type->maximum_health
    };
    sim::unit_health::Unit projected{
        target.unit_index,
        target.record.state_flags,
        target.record.veteran_level,
        target.unit->health,
        &type
    };
    projected.type_index = target.record.type_index;
    sim::unit_health::Unit source_projected{};
    const sim::unit_health::Unit* source_ptr = nullptr;
    if (source) {
        source_projected = {
            source->unit_index,
            source->record.state_flags,
            source->record.veteran_level,
            source->unit->health,
            &type
        };
        source_ptr = &source_projected;
    }
    ProjectileDamageHost damage(*this);
    sim::unit_health::submit_damage(source_ptr, projected, amount, kind, damage, direction);
    return amount;
}

int32_t Match::strike_unit(oa::Projectile& shot, sim::unit_spawn::Slot& target) {
    const auto amount = apply_projectile_damage(shot, target);
    if (auto* source = projectile_source(shot)) {
        if (shot.owner_index != target.record.owner_index)
            record_shot_reaction(*source, amount, 0);
        else
            record_shot_reaction(*source, 0, amount);
    }
    return amount;
}

void Match::record_shot_reaction(sim::unit_spawn::Slot& source, int32_t enemy, int32_t friendly) {
    // The reaction is the high byte of Unit.events.
    auto reaction = static_cast<uint8_t>(source.record.events >> 8);
    sim::unit_health::record_hit_reaction(reaction, enemy, friendly);
    source.record.events = static_cast<uint16_t>(
        (source.record.events & 0x00ffu) | (static_cast<uint16_t>(reaction) << 8)
    );
}

sim::unit_spawn::Slot* Match::projectile_source(const oa::Projectile& shot) {
    const auto index = oa::oa_unit_slot_from_ref(shot.source);
    return index != 0 && index < slots_.size() ? &slots_[index] : nullptr;
}

void Match::detonate(oa::Projectile& shot, sim::unit_spawn::Slot* direct, bool struck_feature) {
    auto& world = state();
    if (event_wanted<&EventHooks::shot_detonated>()) {
        const auto struck = direct != nullptr ? direct->unit_index : uint16_t{};
        emit_event<&EventHooks::shot_detonated>(world, shot, struck);
    }
    const auto* definition = projectile_weapon(shot);
    const auto* weapon = oa::world_weapon_def(&world, shot.def);
    if (!definition || !weapon) {
        sim::weapon_execution::retire_projectile(world, shot);
        return;
    }
    // A noexplode shot stays live through its blasts; the retired bit also
    // keeps a chained blast from detonating this shot again.
    if ((weapon->flags & OA_WEAPON_FLAG_NO_EXPLODE) == 0)
        sim::weapon_execution::retire_projectile(world, shot);
    // A shot a nosealeveltrigger sea swallows is retired even when noexplode,
    // and neither sounds nor damages.
    if (!spawn_weapon_explosion(*weapon, fixed_words(shot.position), direct != nullptr)) {
        sim::weapon_execution::retire_projectile(world, shot);
        return;
    }
    // A mirrored player's shot damages nothing here; its own machine applies
    // the damage and shares it.
    if (const auto* owner = oa::world_player(&world, shot.owner_index);
        owner != nullptr && owner->in_use != 0 && owner->status == OA_PLAYER_STATUS_MIRRORED)
        return;
    if (direct != nullptr && definition->areaofeffect < 0x11)
        strike_unit(shot, *direct);
    else if (!sim::weapon_execution::silent_ownerless_shot(
                 shot, *weapon, rules_view().weapon(oa::oa_weapon_def_id(weapon))
             ))
        detonate_area(shot, *definition, *weapon, struck_feature);
}

/// The match's records, as the blast walk reads them.
struct Match::BlastAccess {
    using Cell = std::size_t; ///< Index into the plots.
    using Victim = sim::unit_spawn::Slot;
    using Vector = sim::projectiles_shared::Vector;
    using Layer = sim::projectiles_shared::Layer;
    using Box = sim::projectiles_shared::Box;
    using BackStep = sim::projectiles_shared::BackStep;

    Match& match;
    oa::World& world;
    oa::Projectile& shot;
    const sim::combat_state::WeaponDefinition& definition;
    const oa::WeaponDef& weapon;
    const Victim* source{};
    uint32_t blast_number{}; ///< Counts blasts while they reach stacked aircraft.

    int32_t width() const { return static_cast<int32_t>(match.spatial_.terrain_width); }

    int32_t depth() const { return static_cast<int32_t>(match.spatial_.terrain_height); }

    std::optional<Cell> cells(int32_t x, int32_t z, int32_t count) const {
        const auto* plot = oa::world_plot(&world, x, z);
        if (plot == nullptr)
            return std::nullopt;
        const auto index = static_cast<std::size_t>(plot - world.plots);
        if (index + static_cast<std::size_t>(count) > match.spatial_.plots.size())
            return std::nullopt;
        return index;
    }

    Vector centre() const { return {shot.position.x, shot.position.y, shot.position.z}; }

    float edge() const { return weapon.edge_effectiveness; }

    Victim* occupant(Cell cell, Layer layer) const {
        const auto& plot = match.spatial_.plots[cell];
        const uint16_t id = layer == Layer::ground ? plot.ground : plot.air;
        if (id == 0 || id >= match.slots_.size() || match.slots_[id].unit == nullptr)
            return nullptr;
        auto& unit = match.slots_[id];
        return &unit == source ? nullptr : &unit;
    }

    /// A unit whose type has no bounds is a point.
    Box box(const Victim& unit) const {
        const auto& at = unit.record.position;
        const auto* bounds = match.bounds_for(*unit.unit);
        if (bounds == nullptr)
            return {{at.x, at.y, at.z}, {at.x, at.y, at.z}};
        return {
            {wrap_add(at.x, bounds->bounds_min_x),
             wrap_add(at.y, bounds->bounds_min_y),
             wrap_add(at.z, bounds->bounds_min_z)},
            {wrap_add(at.x, bounds->bounds_max_x),
             wrap_add(at.y, bounds->model_height),
             wrap_add(at.z, bounds->bounds_max_z)}
        };
    }

    bool own(const Victim& unit) const { return unit.record.owner_index == shot.owner_index; }

    int32_t damage(Victim& unit, float scale) const {
        return match.apply_projectile_damage(shot, unit, scale);
    }

    bool skips_features() const {
        return (definition.flags & sim::combat_state::weapon_ground_skip_flag) != 0;
    }

    uint16_t feature(Cell cell) const { return world.plots[cell].feature; }

    BackStep back(Cell cell) const {
        const uint16_t steps = world.plots[cell].feature_record;
        return {steps >> 8, steps & 0xff};
    }

    /// Only the origin cell of a record-bearing feature measures from the
    /// record's position (PlacedFeature.model.position, whatever bytes a
    /// sprite record keeps there). Every other cell measures from the
    /// footprint centre feature placement uses at that cell.
    std::optional<Vector> feature_position(Cell cell, int32_t x, int32_t z, Cell anchor) const {
        const uint16_t word = world.plots[anchor].feature;
        if (word >= OA_PLOT_FEATURE_RESERVED || word >= world.feature_def_count)
            return std::nullopt;
        const auto& plot = world.plots[cell];
        FixedVec3 point{};
        if ((plot.flags & OA_PLOT_FLAG_ANIMATING_FEATURE) != 0) {
            const auto* record = sim::feature_runtime::feature_record(world, plot.feature_record);
            if (record == nullptr)
                return std::nullopt;
            std::memcpy(&point, &record->model.position, sizeof point);
        } else {
            point = sim::feature_runtime::feature_center(
                world, static_cast<int16_t>(x), static_cast<int16_t>(z), world.feature_defs[word]
            );
        }
        return Vector{point.x, point.y, point.z};
    }

    void damage_feature(Cell anchor, int32_t x, int32_t z) const {
        sim::feature_runtime::damage_feature(world, match.feature_host(), anchor, x, z, weapon);
    }

    int32_t stacked_most() const {
        return match.rules().weapons.stacked_aircraft_damage.extra_per_cell;
    }

    /// Prepares the marks and the aircraft list weapons.stacked-aircraft-damage uses.
    void begin() {
        if (stacked_most() <= 0)
            return;
        blast_number = match.begin_blast_visits();
        match.list_stacked_aircraft();
    }

    bool marks_units() const { return stacked_most() > 0; }

    bool mark(const Victim& unit) const {
        return match.note_blast_visit(blast_number, unit.unit_index);
    }

    template <class Strike>
    void more_units(int32_t x, int32_t z, Strike&& strike) const {
        if (stacked_most() > 0)
            match.strike_stacked_aircraft(x, z, [&](uint16_t index) { offer(index, strike); });
    }

    template <class Strike>
    void units_off_the_map(Strike&& strike) const {
        if (match.rules().air.off_map_targets.margin_cells <= 0)
            return;
        match.visit_off_map_aircraft([&](Victim& slot) {
            offer(slot.unit_index, strike);
            return true;
        });
    }

  private:

    template <class Strike>
    void offer(uint16_t index, Strike& strike) const {
        auto& unit = match.slots_[index];
        if (unit.unit != nullptr && &unit != source)
            strike(unit);
    }
};

void Match::detonate_area(
    oa::Projectile& shot,
    const sim::combat_state::WeaponDefinition& definition,
    const oa::WeaponDef& weapon,
    bool struck_feature
) {
    namespace blast = sim::projectiles_shared;
    auto& world = state();
    auto* source = projectile_source(shot);

    BlastAccess access{*this, world, shot, definition, weapon, source};
    access.begin();

    const auto dealt = blast::walk_area(
        access,
        static_cast<int32_t>(definition.areaofeffect >> 1),
        {.centre_always = struck_feature}
    );
    // An interceptor's blast detonates every other live shot inside it, and
    // shares each one it set off once it has gone off here.
    if ((definition.flags & OA_WEAPON_FLAG_INTERCEPTOR) != 0) {
        const auto reach = static_cast<uint32_t>(definition.areaofeffect) * definition.areaofeffect;
        for (int32_t index = 0; index < world.game.projectile_count &&
                                index < static_cast<int32_t>(world_projectile_capacity(&world));
             ++index) {
            auto& other = world.projectiles[index];
            if (&other == &shot || (other.flags & OA_PROJECTILE_FLAG_RETIRED) != 0)
                continue;
            const auto dx = wrap_sub(shot.position.x, other.position.x);
            const auto dy = wrap_sub(shot.position.y, other.position.y);
            const auto dz = wrap_sub(shot.position.z, other.position.z);
            if (base::game_math::squared_magnitude_high(dx, dy, dz) >= static_cast<int32_t>(reach))
                continue;
            detonate(other, nullptr);
            if (multiplayer.shot_intercepted != nullptr)
                multiplayer.shot_intercepted(multiplayer.context, other, shot);
        }
    }
    if (source)
        record_shot_reaction(*source, dealt.other, dealt.own);
}

std::optional<std::size_t> Match::plot_index_under(int32_t x, int32_t z) const {
    const auto width = static_cast<int32_t>(spatial_.terrain_width);
    int32_t cell_x = 0, cell_z = 0;
    if (!sim::spatial_state::position_to_cell(
            x, z, width, static_cast<int32_t>(spatial_.terrain_height), cell_x, cell_z
        ))
        return std::nullopt;
    const auto index = static_cast<std::size_t>(cell_z) * static_cast<std::size_t>(width) +
                       static_cast<std::size_t>(cell_x);
    if (index >= spatial_.plots.size() || index >= spatial_.map_plots.size())
        return std::nullopt;
    return index;
}

bool Match::shot_feature_height(std::size_t index, int32_t& height) const {
    const auto high = input_.feature_height_high;
    return plot_feature_height(
        state(),
        spatial_,
        index,
        rules().weapons.feature_cover.enabled ? high : high.first(0),
        height
    );
}

bool Match::strike_feature_in_step(oa::Projectile& shot, const oa::FixedVec3& from) {
    // A retired shot has gone off.
    const auto* weapon = oa::world_weapon_def(&state(), shot.def);
    if (weapon == nullptr || (weapon->flags & OA_WEAPON_FLAG_UNITS_ONLY) != 0 ||
        (shot.flags & OA_PROJECTILE_FLAG_RETIRED) != 0)
        return false;
    const auto top = [](void* context, int32_t cell_x, int32_t cell_z) {
        const auto& match = *static_cast<const Match*>(context);
        constexpr auto none = std::numeric_limits<int32_t>::min();
        const auto width = static_cast<int32_t>(match.spatial_.terrain_width);
        const auto depth = static_cast<int32_t>(match.spatial_.terrain_height);
        if (cell_x < 0 || cell_z < 0 || cell_x >= width || cell_z >= depth)
            return none;
        const auto index = static_cast<std::size_t>(cell_z) * static_cast<std::size_t>(width) +
                           static_cast<std::size_t>(cell_x);
        int32_t height = 0;
        if (index >= match.spatial_.map_plots.size() || !match.shot_feature_height(index, height))
            return none;
        return sim::spatial_state::plot_low_height(match.spatial_, index) + height;
    };
    const auto met = sim::weapon_execution::feature_in_step(shot, from, this, top);
    if (!met)
        return false;
    // A noexplode shot flies on from the feature at its next step.
    shot.position = met->position;
    shot.feature_cell_x = met->cell_x;
    shot.feature_cell_z = met->cell_z;
    detonate(shot, nullptr, true);
    return true;
}

void Match::resolve_projectile_contact(oa::Projectile& shot) {
    auto& world = state();
    sim::weapon_execution::ContactPlot cell;
    const sim::weapon_execution::ContactPlot* under = nullptr;
    const auto index = plot_index_under(shot.position.x, shot.position.z);
    if (!index && strike_off_map_aircraft(shot, false))
        return;
    if (index) {
        const auto& plot = spatial_.plots[*index];
        cell.ground_unit = plot.ground;
        cell.air_unit = plot.air;
        cell.high_height = sim::spatial_state::plot_high_height(spatial_, *index);
        cell.low_height = sim::spatial_state::plot_low_height(spatial_, *index);
        cell.has_feature = shot_feature_height(*index, cell.feature_height);
        under = &cell;
    }
    const auto contact = sim::weapon_execution::projectile_plot_contact(
        world, shot, under, false, rules().weapons.allied_pass_through.enabled
    );
    if (contact.intercepted)
        detonate(shot, nullptr);
    switch (contact.kind) {
    case sim::weapon_execution::ContactKind::none:
    case sim::weapon_execution::ContactKind::bounce:
        // An aircraft that hangs over the edge is in no cell, even one it covers.
        if ((shot.flags & OA_PROJECTILE_FLAG_RETIRED) == 0)
            (void)strike_off_map_aircraft(shot, true);
        return;
    case sim::weapon_execution::ContactKind::off_map:
        sim::weapon_execution::retire_projectile(world, shot);
        return;
    case sim::weapon_execution::ContactKind::unit: {
        const auto slot = oa::oa_unit_slot_from_ref(contact.unit);
        detonate(shot, slot < slots_.size() ? &slots_[slot] : nullptr);
        return;
    }
    case sim::weapon_execution::ContactKind::feature:
        detonate(shot, nullptr, rules().weapons.feature_cover.enabled);
        return;
    case sim::weapon_execution::ContactKind::ground:
    case sim::weapon_execution::ContactKind::water:
        detonate(shot, nullptr);
        return;
    }
}

void Match::update_projectiles() {
    namespace shared = sim::projectiles_shared;
    auto& world = state();

    /// One burst spawner of the match, as the shared burst reads it.
    struct Launcher {
        using Shot = oa::Projectile;

        Match& match;
        oa::World& world;
        Shot& shot;
        const oa::WeaponDef& weapon;

        shared::BurstClock clock() const { return {shot.burst_remaining, shot.burst_tick}; }

        void set_clock(shared::BurstClock clock) {
            shot.burst_remaining = clock.left;
            shot.burst_tick = clock.tick;
        }

        shared::Aim aim() const {
            return {
                static_cast<uint32_t>(shot.distance),
                static_cast<uint32_t>(shot.speed),
                shot.heading,
                shot.pitch
            };
        }

        void find_muzzle() {
            const auto* source = match.projectile_source(shot);
            auto* launcher = source != nullptr ? match.instance(source->unit_index) : nullptr;
            if (launcher == nullptr)
                return;
            const auto muzzle = launcher->piece_world(shot.query_piece);
            shot.position = {
                signed_word(muzzle[0]), signed_word(muzzle[1]), signed_word(muzzle[2])
            };
        }

        Shot* claim() {
            return sim::weapon_execution::allocate_projectile(
                world, &match.state_.projectile_usage
            );
        }

        void copy(Shot& child, uint32_t now) {
            child = shot;
            child.burst_remaining = 0;
            child.burst_tick = now;
        }

        void sound() {
            const auto* definition = match.projectile_weapon(shot);
            if ((weapon.flags & OA_WEAPON_FLAG_SOUND_TRIGGER) != 0 && definition != nullptr)
                match.play_sound_at(definition->soundstart.c_str(), shot.position);
        }

        uint32_t random(uint32_t bound) { return match.random_bounded(bound); }

        void turn(int32_t x, int32_t z) {
            shot.velocity.x = x;
            shot.velocity.z = z;
        }

        void launched(Shot& child, uint32_t expiry) {
            child.lifetime_tick = expiry;
            if (!match.event_wanted<&EventHooks::shot_placed>())
                return;
            const auto aimed_unit = oa::oa_unit_slot_from_ref(child.target_unit);
            match.emit_event<&EventHooks::shot_placed>(
                world,
                child,
                ShotSource::burst,
                spawner_keeps_aim(world, child, weapon.flags) ? &child.target : nullptr,
                aimed_unit < match.slots_.size() ? static_cast<uint16_t>(aimed_unit) : uint16_t{}
            );
        }

        void retire() { sim::weapon_execution::retire_projectile(world, shot); }
    };

    const auto tick = world.game.tick;
    const auto gravity = world.game.gravity;
    const auto sea = static_cast<int16_t>(world.game.sea_level);
    const auto feature_cover = rules().weapons.feature_cover.enabled;
    const auto surface = [](void* context, int32_t x, int32_t z) {
        return static_cast<int32_t>(
            sim::unit_movement::surface_height(static_cast<Match*>(context)->terrain_, x, z)
        );
    };
    // Shots retired earlier in the pass still fly and collide. A unit's death
    // inside the pass compacts the pool and shifts later records.
    sim::weapon_execution::ProjectilePool pool{world};
    shared::walk_shots(pool, shared::Walk::started, [&](oa::Projectile& shot) {
        const auto* weapon = oa::world_weapon_def(&world, shot.def);
        if (weapon == nullptr) {
            sim::weapon_execution::retire_projectile(world, shot);
            return;
        }
        const auto flags = weapon->flags;
        const auto from = shot.position;
        // A record with burst shots left is a spawner. It does not fly.
        if (shot.burst_remaining != 0) {
            Launcher launcher{*this, world, shot, *weapon};
            const shared::BurstWeapon burst{
                static_cast<uint16_t>(weapon->burst_rate),
                static_cast<uint16_t>(weapon->weapon_timer),
                static_cast<uint16_t>(weapon->random_decay),
                static_cast<uint16_t>(weapon->spray_angle),
                weapon->weapon_velocity
            };
            shared::step_burst(launcher, burst, tick);
            return;
        }
        const auto previous_height =
            static_cast<int16_t>(static_cast<uint32_t>(shot.position.y) >> 16);
        const auto move = [&shot]() {
            shot.position.x = wrap_add(shot.position.x, shot.velocity.x);
            shot.position.y = wrap_add(shot.position.y, shot.velocity.y);
            shot.position.z = wrap_add(shot.position.z, shot.velocity.z);
        };
        const auto fall_with_wind = [&]() {
            move();
            shot.position.x = wrap_add(shot.position.x, environment_wind_.vector_x);
            shot.position.z = wrap_add(shot.position.z, environment_wind_.vector_z);
            shot.velocity.y = wrap_sub(shot.velocity.y, gravity);
        };
        auto collides = true;
        switch (sim::weapon_execution::flight_mode(*weapon)) {
        case sim::weapon_execution::FlightMode::inert:
            collides = false;
            break;
        case sim::weapon_execution::FlightMode::line:
            if (shot.lifetime_tick <= tick) {
                sim::weapon_execution::retire_projectile(world, shot);
                collides = false;
                break;
            }
            move();
            if ((flags & OA_WEAPON_FLAG_BEAM_WEAPON) != 0) {
                // The beam's tail starts following its head after `duration`.
                if ((shot.flags & OA_PROJECTILE_FLAG_BEAM_TAIL) == 0) {
                    if (static_cast<uint32_t>(static_cast<uint16_t>(weapon->duration)) +
                            shot.burst_tick <
                        tick)
                        shot.flags =
                            static_cast<uint16_t>(shot.flags | OA_PROJECTILE_FLAG_BEAM_TAIL);
                } else {
                    shot.origin.x = wrap_add(shot.origin.x, shot.velocity.x);
                    shot.origin.y = wrap_add(shot.origin.y, shot.velocity.y);
                    shot.origin.z = wrap_add(shot.origin.z, shot.velocity.z);
                }
            }
            break;
        case sim::weapon_execution::FlightMode::ballistic:
            if (weapon->weapon_timer == 0 || tick < shot.lifetime_tick) {
                fall_with_wind();
                break;
            }
            if (timed_shell_explodes(flags, rules().weapons.timed_shell_detonation)) {
                detonate(shot, nullptr);
            } else {
                // A timed shell that does not explode goes out in a light puff.
                spawn_light_puff(shot.position);
                sim::weapon_execution::retire_projectile(world, shot);
            }
            collides = false;
            break;
        case sim::weapon_execution::FlightMode::dropped:
            fall_with_wind();
            break;
        case sim::weapon_execution::FlightMode::meteor:
            move();
            break;
        case sim::weapon_execution::FlightMode::self_propelled:
            if (tick < shot.lifetime_tick) {
                // A water weapon's shot above sea level falls, unless it
                // has the surface-fire key.
                if ((flags & OA_WEAPON_FLAG_WATER_WEAPON) == 0 || previous_height < sea ||
                    rules_view().weapon(oa::oa_weapon_def_id(weapon)).surface_fire) {
                    shot.speed = sim::combat_state::accelerate_projectile(
                        shot.speed, weapon->weapon_velocity, weapon->weapon_acceleration
                    );
                    const bool guided = (flags & OA_WEAPON_FLAG_TWO_PHASE) != 0
                                            ? (shot.flags & OA_PROJECTILE_PHASE_MASK) != 0
                                            : (flags & OA_WEAPON_FLAG_GUIDANCE) != 0;
                    if (guided) {
                        const auto aim =
                            sim::weapon_execution::projectile_aim_point(world, shot, surface, this);
                        const auto desired = sim::weapon_execution::bearing_toward(
                            {shot.position.x, shot.position.y, shot.position.z},
                            {aim.x, aim.y, aim.z}
                        );
                        uint16_t heading = shot.heading;
                        uint16_t pitch = shot.pitch;
                        const bool steered = sim::weapon_execution::steer_projectile(
                            heading, pitch, desired, *weapon
                        );
                        shot.heading = heading;
                        shot.pitch = pitch;
                        if (!steered)
                            detonate(shot, nullptr);
                    }
                    const auto velocity =
                        sim::unit_movement::aim_velocity(shot.heading, shot.pitch, shot.speed);
                    shot.velocity = {velocity[0], velocity[1], velocity[2]};
                } else {
                    shot.velocity.y = wrap_sub(shot.velocity.y, gravity);
                    shot.pitch = 0;
                }
            } else if ((flags & OA_WEAPON_FLAG_BURN_BLOW) == 0) {
                shot.velocity.y = wrap_sub(shot.velocity.y, gravity);
                // Two-phase: the first expiry starts the second, guided phase.
                if ((flags & OA_WEAPON_FLAG_TWO_PHASE) != 0 &&
                    (shot.flags & OA_PROJECTILE_PHASE_MASK) == 0) {
                    shot.lifetime_tick =
                        static_cast<uint32_t>(static_cast<uint16_t>(weapon->flight_time)) + tick;
                    shot.flags = static_cast<uint16_t>(
                        (shot.flags & ~OA_PROJECTILE_PHASE_MASK) | OA_PROJECTILE_PHASE_STEP
                    );
                    if ((flags & OA_WEAPON_FLAG_TRACKS) == 0) {
                        shot.intercept_target = 0;
                        shot.target_unit = 0;
                    }
                }
            } else
                detonate(shot, nullptr);
            move();
            break;
        }
        if (collides && !(feature_cover && strike_feature_in_step(shot, from)))
            resolve_projectile_contact(shot);
        // The trail tail runs for every flying record the pass has not retired.
        if ((shot.flags & OA_PROJECTILE_FLAG_RETIRED) == 0)
            projectile_trail_effects(shot, previous_height);
    });
    sim::weapon_execution::compact_projectiles(world, state_.projectile_compaction);
}

} // namespace oa::sim::match_runtime
