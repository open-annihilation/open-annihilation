// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_keys.hpp"
#include "match_walk.hpp"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/combat/hits.hpp"
#include "oa/kingdoms/sim/script/machine.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstring>
#include <vector>

using namespace oa::kingdoms;

namespace {

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/app/tests/cases/match_walk_test.txt"
};

enum MeleeQueryBuffer : int8_t { melee_query_object };

struct MeleeQueryCase {
    const char* name{};
    oa::test::Ref behavior{};
    uint8_t result{};
};

inline const auto& melee_query_cases = reference_file.cases<MeleeQueryCase, 1>("melee_query");

enum RangedQueryBuffer : int8_t { ranged_query_object };

struct RangedQueryCase {
    const char* name{};
    oa::test::Ref behavior{};
    uint8_t result{};
};

inline const auto& ranged_query_cases = reference_file.cases<RangedQueryCase, 15>("ranged_query");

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
    static_assert(kinds.size() == oa::test::row_count<decltype(ranged_query_cases)>);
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

enum WaterDamageBuffer : int8_t { water_damage_units, water_damage_player, water_damage_game };

struct WaterDamageCase {
    uint32_t source{};
    oa::test::Ref target{};
    int32_t amount{};
    uint32_t kind{};
    uint32_t direction{};
    uint16_t units_slot{};
    oa::test::Ref units_seat{};
    uint8_t units_credit{};
    int16_t units_health{};
    uint32_t units_flags{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    oa::test::Ref match{};
    /// Index into water_damage_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& water_damage_cases = reference_file.cases<WaterDamageCase, 2>("water_damage");
inline const auto& water_damage_changes = reference_file.changes<8>("water_damage");

/// Drive the match's hit binding through the same handler as received hits.
void check_water(app::MatchWalk state) {
    namespace walk = sim::core::walk;
    auto& env = state.env;
    auto& game = *env.game;
    auto& seat = game.players[0];
    auto& unit = env.units[1];
    auto& def = state.scripts.definitions[1];
    sim::orders::OrderQueueEnv queue{};
    queue.game = &game;
    queue.units = env.units;
    queue.unit_count = 2;
    queue.hooks.context = &game;
    queue.hooks.player_from_ref = [](void* context, oa_ref32 ref) {
        return &static_cast<KingdomsGame*>(context)->players[ref - 1];
    };
    sim::orders::BuilderSquadHooks reactions{};
    sim::combat::HitEnv hits{queue, reactions};

    struct Damage {
        sim::combat::HitEnv& hits;
        sim::combat::HitRecord record{};
        int count{};
    } damage{hits};

    sim::combat::Announcements announcements{env};
    state.announcements = &announcements;
    auto& calls = announcements.calls;
    calls.context = &damage;
    calls.apply_hit = [](void* context, const sim::combat::HitRecord& hit) {
        auto& applied = *static_cast<Damage*>(context);
        applied.record = hit;
        ++applied.count;
        sim::combat::net_handle_weapon_hit(applied.hits, hit);
    };
    walk::WalkHooks hooks{};
    state.bind(hooks);
    state.mission.water_does_damage = 1;
    for (const auto& c : water_damage_cases) {
        seat.occupied = c.player_occupied;
        seat.status = c.player_status;
        unit = {};
        unit.seat = 1;
        unit.slot_index = c.units_slot;
        unit.health = c.units_health;
        unit.credit_seat = c.units_credit;
        unit.flags = c.units_flags;
        state.mission.water_damage = c.amount;
        const auto water = hooks.mission_water(hooks.context, game);
        auto expected = unit;
        auto bytes = std::as_writable_bytes(std::span{&expected, 1});
        for (const auto& change :
             std::span{water_damage_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == water_damage_units);
            bytes[change.offset - static_cast<size_t>(c.target.offset)] =
                static_cast<std::byte>(change.value);
        }
        damage.count = 0;
        OA_CHECK(hooks.water_hit);
        if (!hooks.water_hit)
            return;
        hooks.water_hit(hooks.context, 0, unit, water.argument, static_cast<int32_t>(c.kind), 0);
        OA_CHECK(damage.count == 1);
        OA_CHECK(damage.record.target == c.units_slot && damage.record.source == c.source);
        OA_CHECK(damage.record.kind == c.kind && damage.record.direction == c.direction);
        OA_CHECK(damage.record.amount == c.amount);
        OA_CHECK(std::memcmp(&unit, &expected, sizeof unit) == 0);
    }

    // At sea level it is the ability to hover that protects the unit.
    sim::orders::KingdomsOrder order{};
    uint8_t used{};
    sim::orders::OrderStore store{&order, &used, 1};
    queue.orders = &store;
    sim::orders::OrderPieceEnv pieces{&queue};
    pieces.hooks.context = &state;
    pieces.hooks.definition = [](void* context, oa_ref32 ref) -> const KingdomsUnitDef* {
        return &static_cast<app::MatchWalk*>(context)->env.defs[ref];
    };
    pieces.hooks.player_for_seat = [](void* context, oa_ref32 ref) -> const KingdomsPlayer* {
        return &static_cast<app::MatchWalk*>(context)->env.game->players[ref - 1];
    };
    hooks.world.orders = &pieces;
    hooks.world.activity.send = [](void*, KingdomsUnit&, uint8_t, int32_t) noexcept {};
    game.sea_level = 56;
    state.mission.water_damage = 100;
    def = {};
    def.max_damage = 500;
    const auto visit = [&](uint32_t traits, int32_t height, uint8_t status, bool hurt) {
        seat.status = status;
        def.trait_flags = traits;
        unit = {};
        unit.seat = unit.def = unit.script_machine = unit.slot_index = 1;
        unit.flags = OA_KINGDOMS_UNIT_ALIVE;
        unit.pos_y = height;
        unit.health = 500;
        unit.credit_seat = 2;
        damage.count = 0;
        for (uint32_t tick = 1; tick <= 61; ++tick) {
            game.sim_tick = tick;
            walk::sim_apply_unit_effects(game, unit, hooks);
            const int hits_so_far = !hurt || tick < 30 ? 0 : tick < 60 ? 1 : 2;
            OA_CHECK(damage.count == hits_so_far);
            OA_CHECK(unit.health == (hits_so_far == 0 ? 500 : hits_so_far == 1 ? 400 : 300));
            OA_CHECK(unit.credit_state == (hits_so_far == 0 ? 0 : 13));
            OA_CHECK(unit.credit_seat == 2);
        }
    };
    visit(0, 56 << 16, 1, true);
    visit(0, (57 << 16) - 1, 1, true);
    visit(0, 57 << 16, 1, false);
    visit(OA_KINGDOMS_TRAIT_FLOATER, 56 << 16, 2, true);
    visit(OA_KINGDOMS_TRAIT_CAN_FLY, 57 << 16, 1, false);
    visit(OA_KINGDOMS_TRAIT_CAN_FLY, 56 << 16, 1, true);
    visit(OA_KINGDOMS_TRAIT_CAN_HOVER, 0, 1, false);
    visit(OA_KINGDOMS_TRAIT_AMPHIBIOUS, 0, 1, true);
    visit(0, -65536, 1, true);
    visit(0, 0, 3, false);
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
    game.players[0].block_after_allied[3] = 1;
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
    app::MatchWalk state{
        env,
        scripts,
        info,
        mission,
        gods,
        map,
        features,
        types,
        animations,
        oa::data::match_rules::baseline_match_rules
    };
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
    // Functions that end early: one that never sleeps and counts its rounds, two divisions, more
    // values taken than given, a place past the statics, and a mission command.
    constexpr uint32_t least = 0x80000000u, minus_one = 0xffffffffu,
                       push = vm::opcode::push_constant;
    const std::array<std::vector<uint32_t>, 6> stopped{{
        {vm::opcode::push_static,
         0,
         push,
         1,
         vm::opcode::add,
         vm::opcode::pop_static,
         0,
         vm::opcode::jump,
         1},
        {push, 1, push, 0, vm::opcode::divide},
        {push, least, push, minus_one, vm::opcode::divide},
        {vm::opcode::add},
        {vm::opcode::push_static, 60000},
        {sim::script::machine::mission_command, 0, 0},
    }};
    for (const auto& function : stopped) {
        image.entry_points.push_back(static_cast<uint32_t>(image.code.size()));
        image.code.insert(image.code.end(), function.begin(), function.end());
    }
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
                                vm::Program{image.code, image.entry_points, 1},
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
    // Each ends alone. The unit's other scripts run on the next step.
    for (uint32_t function = 1; function <= stopped.size(); ++function) {
        OA_CHECK(machine.start(function).ok() && machine.start(0).ok());
        hooks.step_script(hooks.context, record(Kind::script), 1);
        OA_CHECK(machine.active_count() == 1);
        hooks.step_script(hooks.context, record(Kind::script), 1);
        OA_CHECK(machine.active_count() == 0);
    }

    // A record can start the endless one again and again. All starts of a tick share one count of
    // instructions, and a unit whose turn comes after it is used up still runs a few.
    namespace limits = sim::script::machine;
    constexpr uint32_t starts = 200, round = 5;
    OA_CHECK(machine.set_static(0, 0));
    ++game.sim_tick;
    for (uint32_t start = 0; start < starts; ++start) {
        OA_CHECK(machine.start(1).ok());
        state.step_script(machine, 0);
        OA_CHECK(machine.active_count() == 0);
    }
    const auto rounds = static_cast<std::size_t>(*machine.static_value(0));
    OA_CHECK(rounds * round <= limits::tick_instructions + starts * limits::least_instructions);
    OA_CHECK(rounds * round >= limits::tick_instructions);
    // The next tick has a whole count again.
    ++game.sim_tick;
    OA_CHECK(machine.set_static(0, 0));
    OA_CHECK(machine.start(1).ok());
    state.step_script(machine, 0);
    OA_CHECK(
        static_cast<std::size_t>(*machine.static_value(0)) ==
        (limits::step_instructions + 1) / round
    );

    // A question whose function stops, or never answers, leaves nothing running.
    for (int32_t function = 1; function <= static_cast<int32_t>(stopped.size()); ++function) {
        int32_t answer = 7;
        OA_CHECK(
            limits::query_script(
                machine, function, {&answer, nullptr, nullptr, nullptr}, state.script_allowance()
            )
        );
        OA_CHECK(machine.active_count() == 0);
    }
    OA_CHECK(!limits::query_script(machine, -1, {}, state.script_allowance()));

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
    check_water(state);
    check_area_effects(state);
    return oa::test::check_exit_status();
}
