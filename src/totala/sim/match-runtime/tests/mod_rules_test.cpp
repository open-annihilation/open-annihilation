// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Rules a mod turns on in a running match, each beside 3.1c's: regeneration in
// hit points a second, nanoframes that give no sight, aircraft past the map's
// edge, aircraft stacked over a cell, the shot pool, weapons held over land or
// water, the blast of a unit killed while carried and the patrol reclaim
// shares.
#include "combat_fixture.hpp"

#include "oa/sim/match_runtime/rule_state.hpp"
#include "oa/sim/unit_health.hpp"
#include "oa/sim/weapon_execution/projectile_pool.hpp"
#include "oa/sim/weapon_execution/weapon_launch.hpp"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <span>
#include <vector>

namespace {

using namespace combat_fixture;
namespace match_rules = data::match_rules;
namespace runtime = sim::match_runtime;

constexpr uint8_t airborne = 2;

constexpr int32_t fx(int32_t whole) {
    return static_cast<int32_t>(static_cast<uint32_t>(whole) << 16);
}

/// Puts a unit in the air at a point and files it in the map's buckets.
///
/// @param f the fixture
/// @param unit the unit
/// @param x whole world units
/// @param y whole world units
/// @param z whole world units
void fly_to(Fixture& f, sim::unit_spawn::Slot& unit, int32_t x, int32_t y, int32_t z) {
    f.match->place_unit_at(unit.unit_index, fx(x), fx(y), fx(z), airborne);
}

/// Heal time 60 is 2 points a tick at full scale and half of one through a
/// damage modifier of 0.25, whatever the build time, for no energy.
void regeneration_in_hit_points_a_second() {
    for (const bool scaled : {false, true}) {
        Options options;
        options.rules.repair.heal_per_second.enabled = true;
        options.rules.repair.heal_per_second.scaled_by_armour = scaled;
        Fixture f(options);
        f.def.build_time = 100000;
        f.def.build_cost_energy = 1000;
        f.def.damage_modifier_fixed = 0x4000;
        f.types[1].simulation.heal_time = 60;
        f.match->reload_unit_defs();
        auto& unit = f.spawn(0, 64, 64);
        unit.unit->health = 500;
        f.run(30);
        CHECK(unit.unit->health == (scaled ? 515 : 560));
        CHECK(unit.record.economy.energy.requested == 0.0F);
        // Nothing while it is under construction, and never past the maximum.
        unit.record.build_remaining = 0.5F;
        const auto held = unit.unit->health;
        f.run(30);
        CHECK(unit.unit->health == held);
        unit.record.build_remaining = 0.0F;
        unit.unit->health = 999;
        f.run(30);
        CHECK(unit.unit->health == 1000);
        CHECK(f.match->self_heal_remainders()[unit.unit_index] == 0);
        const auto* table = runtime::find_rule_state(f.match->rule_state(), "self-heal-remainders");
        CHECK(table != nullptr && table->digest);
    }
    Fixture plain;
    CHECK(plain.match->self_heal_remainders().empty());
    CHECK(plain.match->rule_state().count == 0);
    std::cout << "regeneration in hit points a second passed\n";
}

/// Counts the sight cells a player sees now.
///
/// @param f the fixture
/// @param player the player
/// @return cells with a count above the unseen base
size_t cells_in_sight(Fixture& f, uint8_t player) {
    size_t seen = 0;
    for (const uint16_t count : f.match->player_coverage(player))
        if (sim::visibility_state::count_in_sight(
                count, sim::visibility_state::SightReading::simulation
            ))
            ++seen;
    return seen;
}

/// A nanoframe gives sight in 3.1c. Under the rule it gives none until it is
/// finished, unless its type has the key; and its death leaves the counts as
/// they were.
void nanoframes_give_no_sight() {
    struct Case {
        bool rule;
        bool key;
        bool sees;
    };

    for (const auto& [rule, key, sees] :
         {Case{false, false, true}, Case{true, false, false}, Case{true, true, true}}) {
        Options options;
        options.rules.intel.nanoframes_give_no_sight.enabled = rule;
        options.unit_type_rules.resize(2);
        options.unit_type_rules[1].nanoframe_sight = key;
        Fixture f(options);
        f.match->state().game.visibility_flags = sim::visibility_state::update_sight_grid;
        f.match->reset_sight_buffers(true);
        const auto before = cells_in_sight(f, 0);
        auto& unit = f.spawn(0, 64, 64);
        unit.record.build_remaining = 0.5F;
        f.match->reset_sight_buffers(true);
        CHECK((cells_in_sight(f, 0) > before) == sees);
        f.run(2);
        CHECK((cells_in_sight(f, 0) > before) == sees);
        unit.record.build_remaining = 0.0F;
        f.run(2);
        CHECK(cells_in_sight(f, 0) > before);
        // An unfinished one that dies takes out only what it put in.
        auto& other = f.spawn(0, 200, 200);
        other.record.build_remaining = 0.5F;
        f.match->reset_sight_buffers(true);
        const auto with_other = cells_in_sight(f, 0);
        kill(f, other, unit);
        f.match->reset_sight_buffers(true);
        CHECK(cells_in_sight(f, 0) <= with_other);
        CHECK(cells_in_sight(f, 0) > before);
    }
    std::cout << "nanoframes give no sight passed\n";
}

/// Returns a shot of player 0 at a point, standing still.
///
/// @param f the fixture
/// @param x whole world units
/// @param y whole world units
/// @param z whole world units
/// @return the shot, in the match's pool
oa::Projectile& shot_at(Fixture& f, int32_t x, int32_t y, int32_t z) {
    auto& world = f.match->state();
    auto& shot = world.projectiles[world.game.projectile_count++];
    shot = {};
    shot.def = oa::oa_ref_from_index(1);
    shot.position = {fx(x), fx(y), fx(z)};
    shot.origin = shot.position;
    shot.owner_index = 0;
    shot.burst_tick = world.game.tick;
    shot.lifetime_tick = world.game.tick + 1000;
    return shot;
}

/// Runs the match's shot pass once, with nothing else of the tick.
///
/// @param f the fixture
void fly_shots(Fixture& f) {
    f.match->update_projectiles();
}

/// A shot across a feature one cell wide: 3.1c misses one between two of its points,
/// stops on a wide one without hurting it, and flies over one whose height passes 255.
/// Under the rule each stops the shot where it meets it and takes the damage, unless it
/// is indestructible; a noexplode shot goes off there and flies on, and a unitsonly shot
/// passes.
void scenery_stops_shots() {
    struct Case {
        int32_t from;   ///< start of the step, whole units
        int32_t end;    ///< its end
        int32_t height; ///< of the shot over the ground
        bool tall;      ///< height 300 in place of 40
        bool indestructible;
        uint32_t weapon; ///< more weapon flags
        bool stops;      ///< 3.1c
        bool hurts;      ///< 3.1c
        bool ruled_stops;
        bool ruled_hurts;
    };

    // The feature covers x 64 to 96, two cells, and its centre is x 80.
    for (
        const auto& [from, end, height, tall, indestructible, weapon, stops, hurts, ruled_stops, ruled_hurts] :
        {Case{60, 100, 20, false, false, 0, false, false, true, true},
         Case{100, 60, 20, false, false, 0, false, false, true, true},
         Case{60, 66, 20, false, false, 0, true, false, true, true},
         Case{60, 100, 40, false, false, 0, false, false, false, false},
         Case{60, 66, 100, true, false, 0, false, false, true, true},
         Case{60, 66, 20, false, true, 0, true, false, true, false},
         Case{60, 100, 20, false, true, 0, false, false, true, false},
         Case{60, 100, 20, false, false, OA_WEAPON_FLAG_NO_EXPLODE, false, false, false, true},
         Case{60, 100, 20, false, false, OA_WEAPON_FLAG_UNITS_ONLY, false, false, false, false}})
        for (const bool rule : {false, true}) {
            constexpr int32_t tall_height = 300;
            constexpr std::size_t side = 16;
            FeatureDef scenery{};
            scenery.footprint_x = scenery.footprint_z = 2;
            scenery.damage = 10;
            scenery.height = static_cast<int8_t>(tall ? tall_height : 40);
            scenery.flags = static_cast<uint16_t>(
                OA_FEATURE_FLAG_BLOCKING | (indestructible ? OA_FEATURE_FLAG_INDESTRUCTIBLE : 0)
            );
            scenery.dead_feature = scenery.burnt_feature = scenery.reclamate_feature = 0xffff;
            Options options;
            options.features = {scenery};
            options.feature_height_high = {static_cast<uint8_t>(tall ? tall_height >> 8 : 0)};
            options.feature_words = {{4 * side + 4, 0}};
            options.rules.weapons.feature_cover.enabled = rule;
            Fixture f(options);
            auto& world = f.match->state();
            world.game.console_flags |= OA_CONSOLE_FLAG_TREE_DEATH;
            auto* gun = oa::world_weapon_def(&world, oa::oa_ref_from_index(1));
            CHECK(gun != nullptr);
            gun->flags |= weapon;
            auto& shot = shot_at(f, from, height, 72);
            shot.velocity.x = fx(end - from);
            fly_shots(f);
            const bool stopped = world.game.projectile_count == 0;
            const bool hurt = world.plots[4 * side + 4].feature != 0;
            CHECK(stopped == (rule ? ruled_stops : stops));
            CHECK(hurt == (rule ? ruled_hurts : hurts));
            if (!stopped && hurt) {
                CHECK(shot.position.x == fx(64));
                fly_shots(f);
                CHECK(shot.position.x == fx(64 + end - from));
            }
        }
    std::cout << "scenery stops shots passed\n";
}

/// Every way a shot flies meets a feature it would step over under the rule, and misses it
/// in 3.1c: a beam or bullet, a shell, a bomb, a meteor, a missile and a torpedo.
void scenery_stops_every_kind_of_shot() {
    constexpr std::size_t side = 16;
    constexpr int32_t pace = 40;
    for (const uint32_t kind :
         {OA_WEAPON_FLAG_LINE_OF_SIGHT,
          OA_WEAPON_FLAG_BALLISTIC,
          OA_WEAPON_FLAG_DROPPED,
          OA_WEAPON_FLAG_METEOR,
          OA_WEAPON_FLAG_SELF_PROP,
          OA_WEAPON_FLAG_SELF_PROP | OA_WEAPON_FLAG_WATER_WEAPON})
        for (const bool rule : {false, true}) {
            FeatureDef scenery{};
            scenery.footprint_x = scenery.footprint_z = 2;
            scenery.damage = 10;
            scenery.height = 40;
            scenery.flags = OA_FEATURE_FLAG_BLOCKING;
            scenery.dead_feature = scenery.burnt_feature = scenery.reclamate_feature = 0xffff;
            Options options;
            options.features = {scenery};
            options.feature_words = {{4 * side + 4, 0}};
            options.rules.weapons.feature_cover.enabled = rule;
            Fixture f(options);
            auto& world = f.match->state();
            world.game.console_flags |= OA_CONSOLE_FLAG_TREE_DEATH;
            auto* gun = oa::world_weapon_def(&world, oa::oa_ref_from_index(1));
            CHECK(gun != nullptr);
            gun->flags = kind;
            gun->weapon_velocity = fx(pace);
            gun->weapon_acceleration = 0;
            auto& shot = shot_at(f, 60, 20, 72);
            shot.velocity.x = fx(pace);
            shot.speed = fx(pace);
            const auto bearing = sim::weapon_execution::bearing_toward(
                {fx(60), fx(20), fx(72)}, {fx(60 + pace), fx(20), fx(72)}
            );
            shot.heading = bearing.heading;
            shot.pitch = bearing.pitch;
            fly_shots(f);
            CHECK((world.game.projectile_count == 0) == rule);
            CHECK((world.plots[4 * side + 4].feature != 0) == rule);
        }
    std::cout << "scenery stops every kind of shot passed\n";
}

/// An aircraft past the edge is out of sight and out of reach in 3.1c; under
/// the rule a shot and a blast hurt it within the margin and not beyond.
void aircraft_past_the_edge_are_hit() {
    for (const int32_t margin : {0, 4}) {
        Options options;
        options.rules.air.off_map_targets.enabled = margin != 0;
        options.rules.air.off_map_targets.margin_cells = margin;
        Fixture f(options);
        auto& plane = f.spawn(1, 128, 128);
        fly_to(f, plane, -24, 60, 128);
        plane.unit->health = 1000;
        (void)shot_at(f, -24, 65, 128);
        fly_shots(f);
        CHECK(plane.unit->health == (margin != 0 ? 990 : 1000));
        CHECK(f.match->state().game.projectile_count == 0);
        // Beyond the margin the shot is only taken off the map.
        fly_to(f, plane, -200, 60, 128);
        plane.unit->health = 1000;
        (void)shot_at(f, -200, 65, 128);
        fly_shots(f);
        CHECK(plane.unit->health == 1000);
        CHECK(f.match->state().game.projectile_count == 0);
        // Its own player's shot passes it by.
        fly_to(f, plane, -24, 60, 128);
        auto& own = shot_at(f, -24, 65, 128);
        own.owner_index = 1;
        fly_shots(f);
        CHECK(plane.unit->health == 1000);
        CHECK(f.match->state().game.projectile_count == 0);
    }
    std::cout << "aircraft past the edge are hit passed\n";
}

/// A shot flies through the unit of a player its owner is allied with only under the
/// rule, on the ground, in the air and past the map's edge. The alliance counts once
/// both players have made it, as it stands when the shot arrives.
void shots_fly_through_allies() {
    struct Place {
        int32_t x;
        int32_t y;
        bool airborne;
    };

    for (const bool rule : {false, true}) {
        Options options;
        options.rules.weapons.allied_pass_through.enabled = rule;
        options.rules.air.off_map_targets.enabled = true;
        options.rules.air.off_map_targets.margin_cells = 4;
        Fixture f(options);
        auto& game = f.match->state().game;
        auto& other = f.spawn(1, 128, 128);
        for (const Place& place : {Place{128, 0, false}, Place{64, 60, true}, Place{-24, 60, true}})
            for (const int rows : {0b01, 0b10, 0b11}) {
                if (place.airborne)
                    fly_to(f, other, place.x, place.y, 128);
                other.unit->health = 1000;
                // Only the shot's owner makes the alliance, only the unit's, or both.
                game.players[0].alliance[1] = (rows & 0b01) != 0 ? 1 : 0;
                game.players[1].alliance[0] = (rows & 0b10) != 0 ? 1 : 0;
                (void)shot_at(f, place.x, place.y + 5, 128);
                fly_shots(f);
                CHECK(other.unit->health == (rule && rows == 0b11 ? 1000 : 990));
                game.projectile_count = 0;
            }
    }
    std::cout << "shots fly through allies passed\n";
}

/// An aircraft past the edge shows while the nearest cell of the map does.
void aircraft_past_the_edge_are_seen() {
    for (const int32_t margin : {0, 4}) {
        Options options;
        options.rules.air.off_map_targets.enabled = margin != 0;
        options.rules.air.off_map_targets.margin_cells = margin;
        Fixture f(options);
        f.match->state().game.visibility_flags = sim::visibility_state::update_sight_grid;
        auto& watcher = f.spawn(0, 16, 128);
        auto& plane = f.spawn(1, 128, 128);
        fly_to(f, plane, -24, 0, 128);
        f.match->reset_sight_buffers(true);
        CHECK(f.match->unit_visible(0, plane.unit_index) == (margin != 0));
        fly_to(f, plane, -200, 0, 128);
        CHECK(!f.match->unit_visible(0, plane.unit_index));
        (void)watcher;
    }
    std::cout << "aircraft past the edge are seen passed\n";
}

/// Three aircraft over one cell: a blast there hurts the one the cell holds in
/// 3.1c, that one and the first of the list with one extra, and all three with
/// six, each once.
void a_blast_reaches_stacked_aircraft() {
    for (const int32_t extra : {0, 1, 6}) {
        Options options;
        options.rules.weapons.stacked_aircraft_damage.enabled = extra != 0;
        options.rules.weapons.stacked_aircraft_damage.extra_per_cell = extra;
        options.per_player_limit = 8;
        Fixture f(options);
        CHECK(
            sim::combat_state::install_weapon_text(
                f.weapons, test_gun_tdf("0.1", "areaofeffect=64;", 50)
            ) == 1
        );
        std::copy(
            f.weapons.records().begin(),
            f.weapons.records().end(),
            std::begin(f.match->state().game.weapon_defs)
        );
        std::vector<sim::unit_spawn::Slot*> planes;
        for (int i = 0; i < 3; ++i) {
            planes.push_back(&f.spawn(1, 40 + static_cast<uint32_t>(i) * 48, 200));
            fly_to(f, *planes.back(), 128, 60, 128);
        }
        f.match->detonate(shot_at(f, 128, 60, 128), nullptr);
        int hurt = 0;
        for (const auto* plane : planes) {
            const int32_t lost = 1000 - plane->unit->health;
            CHECK(lost == 0 || lost == 50);
            hurt += lost != 0;
        }
        // The cell keeps the first that came; it is also the list's first.
        CHECK(hurt == (extra == 6 ? 3 : 1));
    }
    std::cout << "a blast reaches stacked aircraft passed\n";
}

/// The pool holds 300 shots in 3.1c and the rule's count under it.
void the_shot_pool_takes_the_rules_size() {
    Fixture plain;
    CHECK(oa::world_projectile_capacity(&plain.match->state()) == 300);
    Options options;
    options.rules.weapons.projectile_pool.enabled = true;
    options.rules.weapons.projectile_pool.shots = 3000;
    Fixture raised(options);
    auto& world = raised.match->state();
    CHECK(oa::world_projectile_capacity(&world) == 3000);
    // Shots past the 300th fly and are taken out like any other.
    for (int i = 0; i < 900; ++i)
        (void)shot_at(raised, 128, 60, 128);
    CHECK(world.game.projectile_count == 900);
    for (int i = 0; i < 900; ++i)
        world.projectiles[i].lifetime_tick = world.game.tick;
    raised.run(3);
    CHECK(world.game.projectile_count == 0);
    std::cout << "the shot pool takes the rule's size passed\n";
}

/// The east of the map stands above the sea: a weapon with the over-land key
/// fires only in the west, one with the over-water key only in the east.
void surface_keys_hold_a_weapon() {
    for (const bool east : {false, true})
        for (int key = 0; key < 3; ++key) {
            Options options;
            options.high_ground_from = 8;
            options.weapon_rules.resize(OA_WEAPON_DEF_COUNT);
            options.weapon_rules[1].not_over_land = key == 1;
            options.weapon_rules[1].not_over_water = key == 2;
            Fixture f(options);
            const uint32_t x = east ? 200 : 40;
            auto& shooter = f.spawn(0, x, 64);
            auto& target = f.spawn(1, x, 128);
            fly_to(f, shooter, static_cast<int32_t>(x), 90, 64);
            fly_to(f, target, static_cast<int32_t>(x), 90, 128);
            CHECK(f.match->issue_attack(shooter.unit_index, target.unit_index, false));
            f.run(40);
            const bool held = key == (east ? 1 : 2);
            CHECK((f.shots_from(shooter) > 0) == !held);
        }
    std::cout << "surface keys hold a weapon passed\n";
}

/// A carried unit explodes as its type's own key says when its carrier dies
/// under it, and as usual when it dies free or its type names no weapon.
void carried_units_explode_as_their_key_says() {
    for (const bool key : {false, true})
        for (const bool carried : {false, true}) {
            Options options;
            options.per_player_limit = 8;
            options.unit_type_rules.resize(2);
            if (key)
                CHECK(options.unit_type_rules[1].transported_explode_as.assign("SMALLBLAST"));
            Fixture f(options);
            CHECK(
                sim::combat_state::install_weapon_text(
                    f.weapons,
                    test_gun_tdf() + "[BIGBLAST]{id=2; areaofeffect=96; [DAMAGE]{default=70;}}"
                                     "[SMALLBLAST]{id=3; areaofeffect=96; [DAMAGE]{default=30;}}"
                ) == 3
            );
            std::copy(
                f.weapons.records().begin(),
                f.weapons.records().end(),
                std::begin(f.match->state().game.weapon_defs)
            );
            auto& carrier = f.spawn(0, 128, 128);
            auto& cargo = f.spawn(0, 144, 128);
            auto& witness = f.spawn(1, 152, 128);
            if (carried)
                f.match->set_carry_link(cargo.unit_index, carrier.unit_index, 0, 1);
            kill(f, carrier, witness);
            witness.unit->health = 1000;
            f.def.explode_as = "BIGBLAST";
            if (!carried)
                cargo.unit->flags |= OA_UNIT_FLAG_DEATH_PENDING;
            cargo.unit->health = 0;
            f.match->teardown_dead_unit(cargo, {runtime::DeathKind::weapon, 50, 0});
            const int32_t lost = 1000 - witness.unit->health;
            CHECK(lost > 0);
            CHECK((lost <= 30) == (key && carried));
        }
    std::cout << "carried units explode as their key says passed\n";
}

/// A threshold given as a percentage follows its player's storage from tick to
/// tick, until a plain amount takes over; the percentages are saved and not
/// digested. With the rule off a percentage is refused.
void share_thresholds_follow_storage() {
    Fixture plain;
    CHECK(!plain.match->set_share_threshold_percent(0, true, 50));
    CHECK(runtime::find_rule_state(plain.match->rule_state(), "share-percents") == nullptr);
    Options options;
    options.rules.sharing.percent_thresholds.enabled = true;
    Fixture f(options);
    auto& player = f.match->state().game.players[0];
    player.metal_storage = 1000.0F;
    player.energy_storage = 400.0F;
    player.energy_share_threshold = 7.0F;
    const auto digest = f.match->fold_rule_state(0);
    CHECK(!f.match->share_threshold_percent(0, true));
    CHECK(f.match->set_share_threshold_percent(0, true, 40));
    CHECK(f.match->share_threshold_percent(0, true) == 40);
    CHECK(player.metal_share_threshold == 400.0F && player.energy_share_threshold == 7.0F);
    CHECK(!f.match->set_share_threshold_percent(0, true, 101));
    CHECK(f.match->fold_rule_state(0) == digest);
    player.metal_storage = 2000.0F;
    f.match->tick();
    CHECK(player.metal_share_threshold == player.metal_storage * (40.0F / 100.0F));
    CHECK(player.metal_share_threshold != 400.0F && player.energy_share_threshold == 7.0F);
    const auto* table = runtime::find_rule_state(f.match->rule_state(), "share-percents");
    CHECK(table != nullptr && !table->digest);
    const auto kept = table->bytes(table->context);
    const std::vector<uint8_t> saved(kept.begin(), kept.end());
    CHECK(f.match->set_share_threshold_percent(0, true, std::nullopt));
    player.metal_share_threshold = 3.0F;
    f.match->tick();
    CHECK(player.metal_share_threshold == 3.0F);
    CHECK(table->restore(table->context, saved));
    CHECK(f.match->share_threshold_percent(0, true) == 40);
    std::vector<uint8_t> damaged(saved);
    damaged[1] = 102;
    CHECK(!table->restore(table->context, damaged));
}

/// Every player starts at the rule's shares; one player's change is kept for
/// that player, saved and not digested. With the rule off the shares are
/// 3.1c's 20% and cannot be changed.
void patrol_shares_are_each_players() {
    Fixture plain;
    CHECK(plain.match->patrol_reclaim_percent(0, true) == 20);
    CHECK(!plain.match->set_patrol_reclaim_percent(0, true, 50));
    Options options;
    auto& rule = options.rules.orders.patrol_reclaim_thresholds;
    rule.enabled = true;
    rule.metal_percent = 40;
    rule.energy_percent = 10;
    Fixture f(options);
    CHECK(f.match->patrol_reclaim_percent(1, true) == 40);
    CHECK(f.match->patrol_reclaim_percent(1, false) == 10);
    const auto digest = f.match->fold_rule_state(0);
    const auto* table = runtime::find_rule_state(f.match->rule_state(), "patrol-reclaim-shares");
    CHECK(table != nullptr && !table->digest);
    const auto kept = table->bytes(table->context);
    const std::vector<uint8_t> saved(kept.begin(), kept.end());
    CHECK(f.match->set_patrol_reclaim_percent(0, false, 75));
    CHECK(!f.match->set_patrol_reclaim_percent(0, false, 101));
    CHECK(!f.match->set_patrol_reclaim_percent(OA_PLAYER_COUNT, false, 1));
    CHECK(f.match->patrol_reclaim_percent(0, false) == 75);
    CHECK(f.match->patrol_reclaim_percent(1, false) == 10);
    CHECK(f.match->fold_rule_state(0) == digest);
    CHECK(table->restore(table->context, saved));
    CHECK(f.match->patrol_reclaim_percent(0, false) == 10);
    std::vector<uint8_t> damaged(saved);
    damaged[3] = 101;
    CHECK(!table->restore(table->context, damaged));
    std::cout << "patrol shares are each player's passed\n";
}

/// A ground unit's guard of an aircraft ends at once in 3.1c and holds under
/// the rule.
void ground_units_guard_aircraft() {
    for (const bool rule : {false, true}) {
        Options options;
        options.rules.orders.ground_guards_aircraft.enabled = rule;
        Fixture f(options);
        auto& guard = f.spawn(0, 64, 64);
        auto& guarded = f.spawn(0, 96, 96);
        f.match->stop_orders(guard.unit_index);
        (void)f.match->issue_guard(guard.unit_index, guarded.unit_index, false);
        // The fixture has one type: from here on it flies.
        auto& world = f.match->state();
        oa::world_unit_def_of(&world, &guarded.record)->flags |= OA_UNIT_DEF_FLAG_CAN_FLY;
        f.run(5);
        const auto* order = guard.unit->primary;
        const bool guarding = order != nullptr && order->kind == runtime::follow_ground_kind;
        CHECK(guarding == rule);
    }
    std::cout << "ground units guard aircraft passed\n";
}

/// Under the rule a factory still being built can be selected and keeps the
/// orders it is given behind its own construction; 3.1c drops the selection.
void factories_take_orders_early() {
    for (const bool rule : {false, true}) {
        Options options;
        options.rules.orders.factory_prequeue.enabled = rule;
        Fixture f(options);
        auto& factory = f.spawn(0, 64, 64);
        f.match->stop_orders(factory.unit_index);
        auto& world = f.match->state();
        auto* def = oa::world_unit_def_of(&world, &factory.record);
        def->flags |= OA_UNIT_DEF_FLAG_BUILDER;
        factory.record.movement = 0;
        factory.record.build_remaining = 0.5F;
        factory.record.flags |=
            OA_UNIT_FLAG_BUILDING | OA_UNIT_FLAG_SELECTED | OA_UNIT_FLAG_SELECTABLE;
        CHECK(sim::simulation_state::unfinished_factory(world, factory.record));
        CHECK(!sim::simulation_state::unit_selectable(world, factory.record));
        CHECK(sim::simulation_state::unit_selectable(world, factory.record, true));
        // Its construction is an order that a new one does not clear.
        (void)f.match->issue_order(
            factory.unit_index, runtime::get_built_kind, true, factory.unit_index, nullptr, 0, 0
        );
        (void)f.match->issue_queued_command(
            factory.unit_index, runtime::qmove_kind, {fx(200), 0, fx(200)}, false, 0x402
        );
        const auto* head = factory.unit->primary;
        CHECK(head != nullptr && head->kind == runtime::get_built_kind);
        CHECK(head != nullptr && head->next != nullptr && head->next->kind == runtime::qmove_kind);
        f.run(1);
        CHECK(((factory.record.flags & OA_UNIT_FLAG_SELECTED) != 0) == rule);
        // A unit that builds nothing is no factory.
        def->flags &= ~static_cast<uint32_t>(OA_UNIT_DEF_FLAG_BUILDER);
        CHECK(!sim::simulation_state::unit_selectable(world, factory.record, true));
    }
    std::cout << "factories take orders early passed\n";
}

/// The wreck model of a unit that dies in the air over land stays there in
/// 3.1c and comes down under the rule.
void airborne_wrecks_fall() {
    for (const bool rule : {false, true}) {
        FeatureDef corpse{};
        corpse.footprint_x = corpse.footprint_z = 1;
        corpse.dead_feature = 0xffff;
        Options options;
        options.high_ground_from = 0;
        options.features = {corpse};
        options.rules.units.airborne_wrecks_fall.enabled = rule;
        Fixture f(options);
        auto& unit = f.spawn(0, 64, 64);
        f.run(1);
        auto& world = f.match->state();
        oa::world_unit_def_of(&world, &unit.record)->corpse = 0;
        fly_to(f, unit, 64, 200, 64);
        f.match->teardown_dead_unit(unit, {runtime::DeathKind::weapon, 0, 1});
        const auto* wreck = sim::feature_runtime::feature_record(
            world, oa::world_plot(&world, unit.record.cell_x, unit.record.cell_z)->feature_record
        );
        CHECK(wreck != nullptr);
        if (wreck == nullptr)
            continue;
        CHECK(wreck->model.position.y == fx(200));
        CHECK(wreck->model.velocity.y == (rule ? -1 : 0));
        f.run(30);
        CHECK((wreck->model.position.y < fx(200)) == rule);
    }
    std::cout << "airborne wrecks fall passed\n";
}

} // namespace

int main() {
    try {
        regeneration_in_hit_points_a_second();
        nanoframes_give_no_sight();
        aircraft_past_the_edge_are_hit();
        shots_fly_through_allies();
        scenery_stops_shots();
        scenery_stops_every_kind_of_shot();
        aircraft_past_the_edge_are_seen();
        a_blast_reaches_stacked_aircraft();
        the_shot_pool_takes_the_rules_size();
        surface_keys_hold_a_weapon();
        carried_units_explode_as_their_key_says();
        patrol_shares_are_each_players();
        share_thresholds_follow_storage();
        ground_units_guard_aircraft();
        factories_take_orders_early();
        airborne_wrecks_fall();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
