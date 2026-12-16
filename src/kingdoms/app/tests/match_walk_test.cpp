// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_keys.hpp"
#include "match_walk.hpp"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/script/machine.hpp"
#include "oa/test/check.hpp"

#include <array>

using namespace oa::kingdoms;

namespace {

// Reference cases, generated: set thwxkjrkyh, 1 case. Do not edit by hand.
enum MeleeQueryBuffer : int8_t { melee_query_object };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MeleeQueryRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MeleeQueryCase {
    const char* name{};
    MeleeQueryRef behavior{};
    uint8_t result{};
};

inline constexpr MeleeQueryCase melee_query_cases[] = {
    {"melee", {melee_query_object, 0}, 1u},
};
// End of reference cases thwxkjrkyh.

// Reference cases, generated: set jkvzgyxmtt, 15 cases. Do not edit by hand.
enum RangedQueryBuffer : int8_t { ranged_query_object };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RangedQueryRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RangedQueryCase {
    const char* name{};
    RangedQueryRef behavior{};
    uint8_t result{};
};

inline constexpr RangedQueryCase ranged_query_cases[] = {
    {"ballistic", {ranged_query_object, 0}, 0u},
    {"lightning", {ranged_query_object, 0}, 0u},
    {"fire", {ranged_query_object, 0}, 0u},
    {"guided", {ranged_query_object, 0}, 0u},
    {"remote", {ranged_query_object, 0}, 0u},
    {"hail", {ranged_query_object, 0}, 0u},
    {"wandering", {ranged_query_object, 0}, 0u},
    {"remote frozen", {ranged_query_object, 0}, 0u},
    {"remote mind", {ranged_query_object, 0}, 0u},
    {"earthquake", {ranged_query_object, 0}, 0u},
    {"line", {ranged_query_object, 0}, 0u},
    {"line frozen", {ranged_query_object, 0}, 0u},
    {"line stone", {ranged_query_object, 0}, 0u},
    {"line mind", {ranged_query_object, 0}, 0u},
    {"dropped", {ranged_query_object, 0}, 0u},
};
// End of reference cases jkvzgyxmtt.

void check_behavior(const app::MatchWalk& state) {
    using enum data::defs_units::BehaviorKind;
    constexpr std::array kinds{
        ballistic,
        lightning,
        fire,
        guided,
        remote_other,
        hail,
        wandering,
        remote_frozen,
        remote_mind,
        earthquake,
        line_other,
        line_frozen,
        line_stone,
        line_mind,
        dropped
    };
    static_assert(kinds.size() == std::size(ranged_query_cases));
    auto& weapons = state.types.weapons;
    weapons.resize(kinds.size() + 1);
    weapons.front().assets.kind = melee;
    for (const auto& c : melee_query_cases)
        OA_CHECK(state.melee_spell(1) == c.result);
    for (size_t i = 0; i < kinds.size(); ++i) {
        weapons[i + 1].assets.kind = kinds[i];
        OA_CHECK(state.melee_spell(static_cast<oa_ref32>(i + 2)) == ranged_query_cases[i].result);
    }
    weapons.clear();
}

void check_area_effects(app::MatchWalk& state) {
    namespace walk = sim::core::walk;
    auto& env = state.env;
    auto& game = *env.game;
    game.unit_grid_x = game.unit_grid_y = 1;
    sim::map::GridCell cell{};
    cell.head = 2;
    std::array<KingdomsUnit, 3> units{};
    env.units = units.data();
    env.unit_count = 3;
    env.map.game = &game;
    env.map.units = env.units;
    env.map.units_end = &units.back();
    env.map.world_grid = &cell;
    walk::WalkHooks hooks{};
    state.bind(hooks);

    auto& source = units[1];
    source.slot_index = 1;
    source.type_index = 1;
    source.seat = 1;
    source.flags = 2;
    auto& target = units[2];
    target.slot_index = 2;
    target.type_index = 2;
    target.seat = 2;
    target.flags = 16777216;
    target.pos_z = 131072;
    target.armor_work = target.attack_work = 1.0f;
    game.players[1].index = 1;
    KingdomsAdjust rule{};
    rule.adjustment = 4.0f;
    rule.radius = 2;
    rule.affects_enemy = 1;
    walk::AreaQuery query{walk::AreaKind::armor, &source, &rule};
    const std::array<int32_t, 3> origin{};
    hooks.visit_area(hooks.context, origin.data(), 131072, &query);
    OA_CHECK(target.armor_work == 4.0f && target.attack_work == 1.0f);
    query.kind = walk::AreaKind::attack;
    hooks.visit_area(hooks.context, origin.data(), 131072, &query);
    OA_CHECK(target.armor_work == 4.0f && target.attack_work == 4.0f);

    source.type_index = 3;
    source.flags = 1;
    source.pos_x = 196608;
    source.pos_z = -262144;
    target.type_index = 4;
    target.pos_z = 0;
    game.players[0].allied[3] = 1;
    game.players[1].index = 3;
    rule.adjustment = 3.5f;
    rule.edge_effectiveness = 0.25f;
    rule.radius = 8;
    rule.affects_enemy = 0;
    query.kind = walk::AreaKind::joy;
    query.found = 3;
    const std::array<int32_t, 3> center{196608, 0, -262144};
    hooks.visit_area(hooks.context, center.data(), 524288, &query);
    OA_CHECK(query.found == 4);
}
} // namespace

int main() {
    static KingdomsGame game{};
    static sim::scenario::mission_state::Mission mission{};
    static sim::scenario::ActiveMapScript map{};
    map.kind = sim::scenario::MapScriptKind::plain;
    sim::core::pool::GodSchedule gods{};
    std::array<KingdomsUnit, 2> units{};
    std::array<KingdomsUnitDef, 2> definitions{};
    std::array<KingdomsModelObject, 1> models{};
    std::array<KingdomsPlayerInfo, 1> info{};
    KingdomsPlayerPool pool{};
    data::defs_units::UnitTable types{};
    types.units.resize(2);
    sim::features::FeatureTable features{game};
    sim::script::UnitScripts scripts{};
    scripts.definitions = definitions;
    scripts.objects = models;
    data::defs_effects::AnimationCache animations{};
    sim::core::units::UnitEnv env{};
    env.game = &game;
    env.units = units.data();
    env.unit_count = 2;
    env.defs = definitions.data();
    env.def_count = 2;
    env.pools = &pool;
    env.pool_count = 1;
    app::MatchWalk state{env, scripts, info, mission, gods, map, features, types, animations};
    check_behavior(state);
    namespace walk = sim::core::walk;
    using Kind = walk::RecordKind;
    walk::WalkHooks hooks{};
    app::BattleKeyboard keyboard{};
    state.keyboard = &keyboard;
    state.bind(hooks);
    OA_CHECK(!hooks.world.flyers);

    // Placement supplies the grids and the inclusive unit window after loading.
    std::array<sim::map::MapPlot, 12> plots{};
    game.map_tiles_x = 4;
    game.map_tiles_y = 3;
    uint32_t generator = 9;
    env.plots = plots;
    env.map.plots = plots.data();
    env.map.units = units.data();
    env.map.units_end = &units.back();
    env.map.definitions = definitions.data();
    env.map.definition_count = env.def_count;
    env.map.random_state = &generator;
    state.bind(hooks);
    auto& flyers = *hooks.world.flyers;
    OA_CHECK(flyers.units.begin == &units.front() && flyers.units.end == &units.back());
    OA_CHECK(flyers.definitions.items == definitions.data() && flyers.definitions.count == 2);
    OA_CHECK(flyers.random_state == &generator);
    OA_CHECK(flyers.plots.size() == plots.size());
    auto& airborne = units.back();
    airborne.slot_index = 1;
    airborne.flags = 0x01000002u;
    airborne.footprint_x = 1;
    airborne.footprint_z = 1;
    airborne.cell[0] = 2;
    airborne.cell[1] = 1;
    sim::movement::sim_step_flyers_second(airborne, game, flyers);
    OA_CHECK(plots[6].air_unit == airborne.slot_index);
    sim::movement::sim_step_flyers_first(airborne, game, true, flyers);
    OA_CHECK(plots[6].air_unit == 0);
    airborne = {};

    // The cloak update publishes its change through the placement seat and order hooks.
    OA_CHECK(!hooks.world.activity.send);

    struct Sender {
        KingdomsPlayer seat{};
        sim::orders::ActivityNotice notice{};
        uint32_t from{};
    } sender;

    sender.seat.occupied = sender.seat.status = 1;
    sender.seat.directplay_id = 52;
    sim::orders::IssueOrderHooks activity{};
    activity.context = &sender;
    activity.player_from_ref = [](void* context, oa_ref32 ref) -> KingdomsPlayer* {
        return ref == 1 ? &static_cast<Sender*>(context)->seat : nullptr;
    };
    activity.send_notice =
        [](void* context, uint32_t from, const sim::orders::ActivityNotice& notice) {
            auto& target = *static_cast<Sender*>(context);
            target.from = from;
            target.notice = notice;
        };
    env.activity = &activity;
    state.bind(hooks);
    auto& caster = units.front();
    caster.flags = OA_KINGDOMS_UNIT_ALIVE;
    caster.seat = 1;
    caster.slot_index = 7;
    caster.activity = 5;
    sim::core::commands::sim_tick_mana_and_cloak(
        caster, definitions[1], game, hooks.world.activity
    );
    OA_CHECK(caster.activity == 1);
    OA_CHECK(sender.from == 52);
    OA_CHECK(sender.notice.kind == 0x11 && sender.notice.slot == 7 && sender.notice.activity == 1);

    keyboard.update(0x400000e1, true);
    OA_CHECK(hooks.key_held(hooks.context, 408) == 1);
    keyboard.update(0x400000e1, false);
    OA_CHECK(hooks.key_held(hooks.context, 408) == 0);
    auto record = [&](Kind kind, oa_ref32 ref = 1) {
        return hooks.record_at(hooks.context, kind, ref);
    };
    game.unit_array_begin = 1;
    game.unit_array_end = 1 + sizeof(KingdomsUnit);
    game.unit_defs = 1;
    OA_CHECK(record(Kind::unit_position) == &units[0]);
    OA_CHECK(record(Kind::carrier, game.unit_array_end) == &units[1]);
    OA_CHECK(record(Kind::seat_index) == &units[1]);
    OA_CHECK(record(Kind::definition) == &definitions[1]);
    OA_CHECK(record(Kind::definitions) == definitions.data());
    OA_CHECK(record(Kind::player) == &game.players[0]);
    OA_CHECK(record(Kind::player_info) == info.data());
    OA_CHECK(record(Kind::model) == &models[0]);
    OA_CHECK(record(Kind::pool) == &pool);

    std::array<sim::movement::Navigator, 2> paths{};
    std::array<sim::movement::RemotePath, 2> mirrored{};
    std::array<sim::movement::LocalFlyer, 2> flight{};
    std::array<sim::movement::RemoteFlyer, 2> peer_flight{};
    env.motion.paths = paths;
    env.motion.local_flyers = flight;
    OA_CHECK(record(Kind::navigator, 0) == nullptr);
    OA_CHECK(record(Kind::navigator, 1) == &paths[0]);
    OA_CHECK(record(Kind::navigator, 2) == &paths[1]);
    OA_CHECK(record(Kind::navigator, 3) == &flight[0]);
    OA_CHECK(record(Kind::navigator, 4) == &flight[1]);
    env.motion.remote_paths = mirrored;
    env.motion.remote_flyers = peer_flight;
    OA_CHECK(record(Kind::navigator, 3) == &mirrored[0]);
    OA_CHECK(record(Kind::navigator, 4) == &mirrored[1]);
    OA_CHECK(record(Kind::navigator, 5) == &flight[0]);
    OA_CHECK(record(Kind::navigator, 6) == &flight[1]);
    OA_CHECK(record(Kind::navigator, 7) == &peer_flight[0]);
    OA_CHECK(record(Kind::navigator, 8) == &peer_flight[1]);
    auto& def = definitions[1];
    def.id = 1;
    def.experience = 25;
    types.units[1].assets.show_range = data::defs_units::ShowRange::armor;
    OA_CHECK(hooks.show_range(hooks.context, def) == &def.adjust_armor);
    auto& live = units[1];
    live.def = live.seat = live.script_machine = 1;
    live.experience = 140;
    OA_CHECK(hooks.veteran_level(hooks.context, live) == 5);
    state.veteran_limit = 3;
    OA_CHECK(hooks.veteran_level(hooks.context, live) == 3);
    mission.water_does_damage = 1;
    mission.water_damage = 24;
    const auto water = hooks.mission_water(hooks.context, game);
    OA_CHECK(water.gate == 1 && water.argument == 24);
    hooks.present_unit(hooks.context, live);
    hooks.start_wind_change(hooks.context, live);

    // Start a deferred wind callback through the same owner the walk ticks.
    namespace vm = oa::sim::script_vm;
    std::array<oa::formats::cob::CobProgram, 1> images{};
    auto& image = images[0];
    image.scripts.push_back({"WindChange", 0});
    image.entry_points.push_back(0);
    image.code.push_back(vm::opcode::return_);
    std::array<const char*, 1> names{};
    std::array<sim::script::UnitScriptSlot, 1> machines{};
    scripts.images = images;
    scripts.names = names;
    scripts.slots = machines;
    def.script = live.script = 1;
    def.trait_flags = OA_KINGDOMS_TRAIT_WIND;
    auto& machine = machines[0]
                        .owner
                        .emplace(
                            "windmill",
                            vm::Vm(
                                vm::Program{image.code, image.entry_points},
                                sim::script::machine::profile(30, {})
                            )
                        )
                        .machine;
    OA_CHECK(record(Kind::script) == &machine);
    hooks.start_wind_change(hooks.context, live);
    OA_CHECK(machine.active_count() == 0);
    game.wind_changed = OA_KINGDOMS_WIND_CHANGED_BIT;
    hooks.start_wind_change(hooks.context, live);
    OA_CHECK(machine.active_count() == 1);
    hooks.step_script(hooks.context, record(Kind::script), 1);
    OA_CHECK(machine.active_count() == 0);

    // Only the selected spell ticks. The match supplies the caster and its live slot.
    sim::combat::Announcements announcements{env};
    sim::combat::ShotEnv shots{};
    std::array<KingdomsWeapon, 4> spells{};
    shots.weapons = {spells.data(), 4};
    env.shots = &shots;
    state.announcements = &announcements;
    state.bind(hooks);
    KingdomsUnit monarch{};
    monarch.def = 1;
    monarch.flags = 1231351927u;
    def.trait_flags = 65536;
    for (uint32_t i = 0; i < 3; ++i) {
        monarch.weapons[i].weapon = i + 1;
        monarch.weapons[i].flags = static_cast<uint16_t>(i);
        spells[i + 1].behavior = i + 1;
    }
    monarch.weapons[1].switch_reload = 1;
    monarch.weapons[2].switch_reload = 65535;
    int calls{};
    announcements.calls.context = &calls;
    announcements.calls.aim =
        [](void* context, oa_ref32 behavior, KingdomsUnit& unit, KingdomsWeaponSlot& slot) {
            ++*static_cast<int*>(context);
            OA_CHECK(behavior == 2 && &slot == &unit.weapons[1]);
            OA_CHECK(slot.switch_reload == 0);
            return false;
        };
    hooks.step_weapons(hooks.context, monarch);
    OA_CHECK(calls == 1 && monarch.weapons[1].switch_reload == 0);
    OA_CHECK(monarch.weapons[2].switch_reload == 65535);

    // An occupied seat with no live units still rolls the current sample.
    auto& seat = game.players[0];
    seat.occupied = 1;
    seat.status = 1;
    seat.units_begin = seat.units_end = seat.float_object = 1;
    pool.level = 8;
    walk::sim_step_units_and_send_state(game, hooks);
    OA_CHECK(pool.level == 1 && pool.wasted == 7);
    check_area_effects(state);
    return oa::test::check_exit_status();
}
