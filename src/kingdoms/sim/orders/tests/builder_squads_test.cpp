// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Builder squads, the gate that starts them, and the reaction to a nearby unit.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/base/game_math.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <initializer_list>
#include <cstdint>
#include <cstring>

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::sim::movement::Motion;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::sim::orders::ActivateReadiness;
using oa::kingdoms::sim::orders::BuilderSquadHooks;
using oa::kingdoms::sim::orders::RepairCollector;
using oa::kingdoms::sim::orders::RepairTargetList;
using oa::kingdoms::sim::orders::UnitRange;
using oa::kingdoms::sim::orders::sim_activate_around_unit;
using oa::kingdoms::sim::orders::sim_activate_gate;
using oa::kingdoms::sim::orders::sim_average_squad_position;
using oa::kingdoms::sim::orders::sim_collect_repair_target;
using oa::kingdoms::sim::orders::sim_count_ready_builders;
using oa::kingdoms::sim::orders::sim_count_squad_class;
using oa::kingdoms::sim::orders::sim_find_empty_squad_slot;
using oa::kingdoms::sim::orders::sim_init_squad_helper;
using oa::kingdoms::sim::orders::sim_jitter_near_unit;
using oa::kingdoms::sim::orders::sim_react_to_nearby_unit;
using oa::kingdoms::sim::orders::sim_sum_squad_footprint_span;
using oa::kingdoms::sim::orders::sim_sum_squad_weapon_field;
using oa::kingdoms::sim::orders::sim_unit_matches_build_class;
using oa::kingdoms::sim::orders::sim_walk_builder_orders;

namespace orders = oa::kingdoms::sim::orders;

namespace {

constexpr uint32_t k_alive = 0x01000000u;
constexpr uint32_t k_held = 0x00001000u;
constexpr uint32_t k_armed = 0x08000000u;

struct World {
    BuilderSquadHooks hooks{};
    KingdomsUnitDef definition{};
    KingdomsWeapon weapon{};
    KingdomsPlayer seat{};
    KingdomsPlayer other_seat{};
    Motion motion{};
    orders::BuildSquadTable table{};
    orders::OrderPiece pieces[8]{};
    uint8_t piece_used[8]{};
    orders::OrderPieceStore store{pieces, piece_used, 8};
    orders::OrderQueueEnv piece_queue{};
    orders::OrderPieceEnv env{};
    orders::KingdomsOrder nodes[8]{};
    uint8_t used[8]{};
    orders::OrderStore orders{nodes, used, 8};
    orders::OrderQueueEnv queue{};
    orders::OrderChoiceHooks choices{};
    orders::OrderChoiceView view{};
    orders::ScriptKind script{};
    uint32_t words[2]{};
    uint32_t empty[2]{};
    UnitRange units{};
    UnitRange seat_range{};
    int32_t ranged_index = -1;
    const char* script_name = nullptr;
    uint8_t script_id = 0x2a;
    int32_t marks[4]{};
    int32_t mark_count = 0;
    int32_t notify_code = -1;
    bool alarmed = false;
    bool sounded = false;
    int32_t sound_checks = 0;
    int32_t set_slot = -1;
    int32_t set_count = 0;
    int32_t worth = 1;
    int32_t in_range_slot = -1;
    int32_t interest = 1;
    int32_t query_methods[6]{};
    int32_t query_count = 0;
    int32_t probe_range = -1;
    uint8_t activity_value = 0;
    uint8_t selected = 0;
    uint8_t query = 0;
    const KingdomsUnit* quiet_interest = nullptr;
    const KingdomsUnit* other_def_unit = nullptr;
    KingdomsUnitDef other_definition{};
    KingdomsUnit* kept_target = nullptr;
};

World* active = nullptr;
KingdomsGame* game = nullptr;

const oa::kingdoms::KingdomsUnitDef* def_of(void*, const KingdomsUnit& unit) {
    if (active->other_def_unit != nullptr && &unit == active->other_def_unit) {
        return &active->other_definition;
    }
    return &active->definition;
}

const KingdomsWeapon* slot_weapon(void*, const KingdomsUnit&, int32_t) {
    return &active->weapon;
}

const KingdomsWeapon* defined_weapon(void*, const KingdomsUnitDef&, int32_t) {
    return &active->weapon;
}

KingdomsPlayer* owner_of(void*, const KingdomsUnit& unit) {
    if (unit.seat_byte == 1) {
        return &active->other_seat;
    }
    return &active->seat;
}

const Motion* motion_of(void*, const KingdomsUnit&) {
    return &active->motion;
}

UnitRange unit_array(void*, const KingdomsGame&) {
    return active->units;
}

UnitRange seat_units(void*, const KingdomsPlayer& seat) {
    if (seat.index == active->ranged_index) {
        return active->seat_range;
    }
    return {};
}

int32_t hud_interest(void*, const KingdomsPlayer*, const KingdomsUnit& unit) {
    if (active->quiet_interest != nullptr && &unit == active->quiet_interest) {
        return 0;
    }
    return active->interest;
}

uint8_t probe_placement(
    void*, const KingdomsUnit&, int32_t, int32_t, int32_t, int32_t range_pair, int32_t, int32_t
) {
    active->probe_range = range_pair;
    return 1;
}

void phase_mark(void*, oa::kingdoms::KingdomsPhaseTimer&, int32_t mark) {
    if (active->mark_count < 4) {
        active->marks[active->mark_count] = mark;
    }
    ++active->mark_count;
}

uint8_t lookup_script(void*, const char* name) {
    if (std::strcmp(name, "GROUND_PICKUP") == 0 || std::strcmp(name, "VTOL_PICKUP") == 0)
        return 0;
    active->script_name = name;
    return active->script_id;
}

void notify_unit(void*, KingdomsUnit&, int32_t code) {
    active->notify_code = code;
}

uint8_t selected_weapon(void*, const KingdomsUnit&) {
    return active->selected;
}

int32_t in_range(void*, const KingdomsUnit&, const KingdomsUnit&, uint32_t slot) {
    if (active->in_range_slot < 0) {
        return 1;
    }
    return static_cast<int32_t>(slot) == active->in_range_slot ? 1 : 0;
}

uint8_t weapon_query(void*, const KingdomsWeapon&, int32_t method) {
    if (active->query_count < 6) {
        active->query_methods[active->query_count] = method;
    }
    ++active->query_count;
    return active->query;
}

int32_t bad_target(void*, const KingdomsUnit&, const KingdomsUnit&, uint32_t) {
    return 0;
}

KingdomsUnit* current_target(void*, const KingdomsUnit&, uint32_t) {
    return active->kept_target;
}

void set_target(void*, KingdomsUnit&, KingdomsUnit&, uint32_t slot) {
    active->set_slot = static_cast<int32_t>(slot);
    ++active->set_count;
}

uint8_t activity_byte(void*, const KingdomsUnit&) {
    return active->activity_value;
}

void play_alarm(void*, KingdomsUnit&) {
    active->alarmed = true;
}

int32_t on_screen(void*, KingdomsUnit&) {
    ++active->sound_checks;
    return 0;
}

void play_unit_sound(void*, KingdomsUnit&) {
    active->sounded = true;
}

void bind(World& world) {
    active = &world;
    game->unit_array_begin = 100;
    world.seat.occupied = 1;
    world.seat.status = 1;
    world.piece_queue.game = game;
    world.piece_queue.orders = &world.store;
    world.env.queue = &world.piece_queue;
    world.hooks.pieces = &world.env;
    world.hooks.owner_table = [](void*, KingdomsPlayer& seat) {
        OA_CHECK(&seat == &active->seat);
        return &active->table;
    };
    world.hooks.order_at = [](void*, uint32_t ref) -> const orders::KingdomsOrder* {
        return &active->nodes[ref];
    };
    world.hooks.category_table = [](void*, uint32_t id) {
        return orders::CategoryTable{id == 1 ? active->words : active->empty, 2};
    };
    world.hooks.queue = &world.queue;
    world.queue.game = game;
    world.queue.unit_count = 2;
    world.queue.orders = &world.orders;
    world.queue.hooks.kind_for_name = lookup_script;
    world.queue.hooks.player_from_ref = [](void*, uint32_t) { return &active->seat; };
    world.queue.hooks.script_at = [](void*, uint8_t) -> const orders::ScriptKind* {
        return &active->script;
    };
    world.queue.hooks.unit_definition = [](void*, uint32_t) -> const KingdomsUnitDef* {
        return &active->definition;
    };
    world.choices.seat_of = owner_of;
    world.choices.definition_of = def_of;
    world.choices.script_index = lookup_script;
    world.choices.selected_slot = [](void*, const KingdomsUnit&) { return 0u; };
    world.choices.weapon_of = [](void*, uint32_t) -> const KingdomsWeapon* {
        return &active->weapon;
    };
    world.choices.weapon_engages = [](void*, const KingdomsWeapon&, const KingdomsUnit&) {
        return 1;
    };
    world.choices.excluded_types = [](void*, const KingdomsUnitDef&) -> const uint32_t* {
        return active->empty;
    };
    world.choices.behavior_hold = world.choices.behavior_stone =
        world.choices.behavior_freeze = [](void*, uint32_t) { return 0u; };
    world.queue.choice_hooks = &world.choices;
    world.queue.choice_view = &world.view;
    world.hooks.unit_definition = def_of;
    world.hooks.slot_weapon = slot_weapon;
    world.hooks.defined_weapon = defined_weapon;
    world.hooks.unit_owner = owner_of;
    world.hooks.unit_motion = motion_of;
    world.hooks.unit_array = unit_array;
    world.hooks.seat_units = seat_units;
    world.hooks.weapon_damage = [](void*, const KingdomsWeapon& weapon, const KingdomsUnit&) {
        OA_CHECK(&weapon == &active->weapon);
        return active->worth;
    };
    world.hooks.hud_interest = hud_interest;
    world.hooks.probe_placement = probe_placement;
    world.hooks.phase_mark = phase_mark;
    world.hooks.notify_unit = notify_unit;
    world.hooks.selected_weapon = selected_weapon;
    world.hooks.in_range = in_range;
    world.hooks.weapon_query = weapon_query;
    world.hooks.bad_target = bad_target;
    world.hooks.current_target = current_target;
    world.hooks.set_target = set_target;
    world.hooks.activity_byte = activity_byte;
    world.hooks.play_alarm = play_alarm;
    world.hooks.on_screen = on_screen;
    world.hooks.play_unit_sound = play_unit_sound;
}

KingdomsUnit living() {
    KingdomsUnit unit{};
    unit.flags = k_alive;
    unit.type_index = 1;
    return unit;
}

using oa::kingdoms::oa_ref32;
using oa::kingdoms::sim::orders::BuildSquad;
using oa::kingdoms::sim::orders::BuildSquadTable;
using oa::kingdoms::sim::orders::KingdomsOrder;
using oa::kingdoms::sim::orders::SquadLinks;
using oa::kingdoms::sim::orders::SquadState;

/// Two units on a squad list, sharing a definition and carrying distinct weapons.
struct SquadSample {
    KingdomsUnit units[2]{};
    KingdomsUnitDef definition{};
    KingdomsOrder order{};
    KingdomsUnit carrier{};
    KingdomsWeapon weapons[2]{};
    KingdomsPlayer seat{};
    oa::kingdoms::sim::map::UnitWindow window{};
    SquadState state{};
    BuildSquad helper{};
    BuilderSquadHooks hooks{};

    SquadSample(int64_t length, uint32_t first_flags, uint32_t last_flags) {
        helper.state = 3;
        state.seat = 4;
        state.units_begin = 40;
        state.units_end = state.units_begin + static_cast<uint32_t>(length);
        units[0].flags = first_flags;
        units[1].flags = last_flags;
        hooks.context = this;
        hooks.links.context = this;
        hooks.links.state_at = [](void* ctx, oa_ref32 ref) {
            OA_CHECK(ref == 3);
            return &static_cast<SquadSample*>(ctx)->state;
        };
        hooks.links.seat_at = [](void* ctx, oa_ref32 ref) {
            OA_CHECK(ref == 4);
            return &static_cast<SquadSample*>(ctx)->seat;
        };
        hooks.links.list_entry = [](void* ctx, oa_ref32 at) -> oa_ref32 {
            const auto& roster = static_cast<SquadSample*>(ctx)->state;
            OA_CHECK(at == 40 || at == 44);
            OA_CHECK(at < roster.units_end);
            return at == 40 ? 10 : 11;
        };
        hooks.links.unit_at = [](void* ctx, oa_ref32 ref) {
            OA_CHECK(ref == 10 || ref == 11);
            return &static_cast<SquadSample*>(ctx)->units[ref == 11 ? 1 : 0];
        };
        hooks.seat_units = [](void* ctx, const KingdomsPlayer& owner) {
            const auto& sample = *static_cast<SquadSample*>(ctx);
            OA_CHECK(&owner == &sample.seat);
            return sample.window;
        };
        hooks.unit_definition = [](void* ctx, const KingdomsUnit& unit) -> const KingdomsUnitDef* {
            OA_CHECK(unit.def == 5);
            return &static_cast<SquadSample*>(ctx)->definition;
        };
        hooks.order_at = [](void* ctx, oa_ref32 ref) -> const KingdomsOrder* {
            OA_CHECK(ref == 6);
            return &static_cast<SquadSample*>(ctx)->order;
        };
        hooks.unit_carrier = [](void* ctx, const KingdomsUnit& unit) {
            OA_CHECK(unit.carrier == 7);
            return &static_cast<SquadSample*>(ctx)->carrier;
        };
        hooks.slot_weapon =
            [](void* ctx, const KingdomsUnit& unit, int32_t slot) -> const KingdomsWeapon* {
            OA_CHECK(slot == 0);
            const auto ref = unit.weapons[0].weapon;
            OA_CHECK(ref == 8 || ref == 9);
            return &static_cast<SquadSample*>(ctx)->weapons[ref == 9 ? 1 : 0];
        };
    }

    void set_sizes(const int16_t first[2], const int16_t last[2]) {
        units[0].footprint_x = first[0];
        units[0].footprint_z = first[1];
        units[1].footprint_x = last[0];
        units[1].footprint_z = last[1];
    }

    static void set_position(KingdomsUnit& unit, const int32_t position[3]) {
        unit.pos_x = position[0];
        unit.pos_y = position[1];
        unit.pos_z = position[2];
    }
};

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/orders/tests/cases/builder_squads_test.txt"
};

enum SquadInitBuffer : int8_t { squad_init_helper, squad_init_table };

struct SquadInitCase {
    oa::test::Ref self{};
    oa::test::Ref table_ref{};
    uint32_t state_ref{};
    uint8_t table_seat_index{};
    /// Index into squad_init_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& squad_init_cases = reference_file.cases<SquadInitCase, 2>("squad_init");
inline const auto& squad_init_changes = reference_file.changes<32>("squad_init");

void check_squad_init() {
    for (const auto& row : squad_init_cases) {
        BuildSquadTable table{};
        table.seat_index = row.table_seat_index;
        SquadLinks links{};
        links.context = &table;
        links.table_at = [](void* ctx, oa_ref32) { return static_cast<BuildSquadTable*>(ctx); };

        constexpr uint32_t fill = 0xa5a5a5a5u;
        BuildSquad helper{0, fill, fill, fill, fill};
        BuildSquad expected = helper;
        expected.operations = 17;
        auto bytes = std::bit_cast<std::array<uint8_t, sizeof(BuildSquad)>>(expected);
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = squad_init_changes[row.first_change + i];
            OA_CHECK(change.buffer == squad_init_helper);
            bytes[change.offset] = change.value;
        }
        expected = std::bit_cast<BuildSquad>(bytes);
        const auto& initialized =
            sim_init_squad_helper(helper, expected.table, row.state_ref, 17, links);
        OA_CHECK(&initialized == &helper);
        OA_CHECK(helper.operations == expected.operations);
        OA_CHECK(helper.table == expected.table);
        OA_CHECK(helper.state == expected.state);
        OA_CHECK(helper.wake_tick == expected.wake_tick);
        OA_CHECK(helper.seat_index == expected.seat_index);

        orders::SquadGroup group{};
        group.table = table;
        orders::Squad squad{};
        orders::SquadHelper binding{};
        binding.helper.wake_tick = fill;
        sim_init_squad_helper(binding, group, squad);
        OA_CHECK(binding.group == &group && binding.squad == &squad);
        OA_CHECK(binding.helper.wake_tick == expected.wake_tick);
        OA_CHECK(binding.helper.seat_index == expected.seat_index);
    }
}

enum BuildClassBuffer : int8_t { build_class_unit, build_class_defn, build_class_order };

struct BuildClassCase {
    oa::test::Ref candidate{};
    int32_t category{};
    uint32_t unit_flags{};
    uint32_t unit_motion{};
    oa::test::Ref unit_node{};
    uint32_t defn_builds{};
    uint32_t defn_cap{};
    uint32_t defn_traits{};
    int16_t defn_depth{};
    uint32_t order_marks{};
    uint8_t result{};
};

inline const auto& build_class_cases = reference_file.cases<BuildClassCase, 42>("build_class");

void check_classes() {
    for (const auto& row : build_class_cases) {
        SquadSample sample(0, row.unit_flags, 0);
        auto& unit = sample.units[0];
        unit.def = 5;
        unit.motion = row.unit_motion;
        unit.node_list = row.unit_node.buffer == build_class_order ? 6 : 0;
        sample.order.marks = row.order_marks;
        sample.definition.build_list_a = row.defn_builds;
        sample.definition.capability_flags = row.defn_cap;
        sample.definition.trait_flags = row.defn_traits;
        sample.definition.min_water_depth = row.defn_depth;
        const auto* candidate = row.candidate.buffer == build_class_unit ? &unit : nullptr;
        OA_CHECK(
            static_cast<uint8_t>(
                sim_unit_matches_build_class(candidate, row.category, sample.hooks)
            ) == row.result
        );
    }
}

enum ReadyBuildersBuffer : int8_t {
    ready_builders_helper,
    ready_builders_state,
    ready_builders_list,
    ready_builders_first,
    ready_builders_last,
    ready_builders_carrier,
    ready_builders_defn
};

struct ReadyBuildersCase {
    oa::test::Ref self{};
    int32_t category{};
    oa::test::Ref state_end{};
    uint32_t first_flags{};
    int16_t first_health{};
    uint32_t first_follow{};
    /// Bit pattern.
    uint32_t first_remaining{};
    uint32_t carrier_flags{};
    uint32_t defn_max_hp{};
    int32_t result{};
};

inline const auto& ready_builders_cases =
    reference_file.cases<ReadyBuildersCase, 18>("ready_builders");

enum SquadCountBuffer : int8_t {
    squad_count_helper,
    squad_count_state,
    squad_count_list,
    squad_count_first,
    squad_count_last
};

struct SquadCountCase {
    oa::test::Ref self{};
    int32_t category{};
    oa::test::Ref state_end{};
    uint32_t first_flags{};
    uint32_t last_flags{};
    int32_t result{};
};

inline const auto& squad_count_cases = reference_file.cases<SquadCountCase, 6>("squad_count");

enum SquadSpanBuffer : int8_t {
    squad_span_helper,
    squad_span_state,
    squad_span_list,
    squad_span_first,
    squad_span_last
};

struct SquadSpanCase {
    oa::test::Ref self{};
    int32_t category{};
    oa::test::Ref state_end{};
    uint32_t first_flags{};
    int16_t first_size[2]{};
    uint32_t last_flags{};
    int16_t last_size[2]{};
    int32_t result{};
};

inline const auto& squad_span_cases = reference_file.cases<SquadSpanCase, 7>("squad_span");

enum SquadDamageBuffer : int8_t {
    squad_damage_helper,
    squad_damage_state,
    squad_damage_list,
    squad_damage_first,
    squad_damage_last,
    squad_damage_primary,
    squad_damage_secondary
};

struct SquadDamageCase {
    oa::test::Ref self{};
    int32_t category{};
    oa::test::Ref state_end{};
    uint32_t first_flags{};
    uint32_t last_flags{};
    uint16_t primary_damage{};
    uint16_t primary_reload{};
    uint16_t secondary_damage{};
    uint16_t secondary_reload{};
    int32_t result{};
};

inline const auto& squad_damage_cases = reference_file.cases<SquadDamageCase, 8>("squad_damage");

enum SquadAverageBuffer : int8_t {
    squad_average_helper,
    squad_average_state,
    squad_average_list,
    squad_average_first,
    squad_average_last,
    squad_average_out
};

struct SquadAverageCase {
    oa::test::Ref self{};
    oa::test::Ref point{};
    int32_t category{};
    oa::test::Ref state_end{};
    uint32_t first_flags{};
    int32_t first_position[3]{};
    uint32_t last_flags{};
    int32_t last_position[3]{};
    uint8_t result{};
    /// Index into squad_average_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& squad_average_cases = reference_file.cases<SquadAverageCase, 6>("squad_average");
inline const auto& squad_average_changes = reference_file.changes<44>("squad_average");

void check_sums() {
    for (const auto& row : ready_builders_cases) {
        SquadSample sample(row.state_end.offset, row.first_flags, 0x09000020u);
        sample.definition.max_damage = row.defn_max_hp;
        sample.carrier.flags = row.carrier_flags;
        auto& first = sample.units[0];
        first.def = 5;
        first.carrier = row.carrier_flags != 0 ? 7 : 0;
        first.health = row.first_health;
        first.build_remaining = std::bit_cast<float>(row.first_remaining);
        first.occupy_follow = row.first_follow;
        sample.units[1].def = 5;
        sample.units[1].health = 100;
        OA_CHECK(sim_count_ready_builders(sample.helper, row.category, sample.hooks) == row.result);
        orders::Squad squad{};
        KingdomsUnit* members[] = {&sample.units[0], &sample.units[1]};
        const int32_t count = static_cast<int32_t>(row.state_end.offset / 4);
        squad.units = {count == 0 ? nullptr : members, count, 2};
        orders::SquadHelper binding{};
        binding.squad = &squad;
        OA_CHECK(sim_count_ready_builders(binding, row.category, sample.hooks) == row.result);
    }
    for (const auto& row : squad_count_cases) {
        SquadSample sample(row.state_end.offset, row.first_flags, row.last_flags);
        OA_CHECK(sim_count_squad_class(sample.helper, row.category, sample.hooks) == row.result);
    }
    for (const auto& row : squad_span_cases) {
        SquadSample sample(row.state_end.offset, row.first_flags, row.last_flags);
        sample.set_sizes(row.first_size, row.last_size);
        OA_CHECK(
            sim_sum_squad_footprint_span(sample.helper, row.category, sample.hooks) == row.result
        );
    }
    for (const auto& row : squad_damage_cases) {
        SquadSample sample(row.state_end.offset, row.first_flags, row.last_flags);
        sample.units[0].weapons[0].weapon = 8;
        sample.units[1].weapons[0].weapon = 9;
        sample.weapons[0].damage_default = row.primary_damage;
        sample.weapons[0].reload_time = row.primary_reload;
        sample.weapons[1].damage_default = row.secondary_damage;
        sample.weapons[1].reload_time = row.secondary_reload;
        OA_CHECK(
            sim_sum_squad_weapon_field(sample.helper, row.category, sample.hooks) == row.result
        );
    }
    for (const auto& row : squad_average_cases) {
        SquadSample sample(row.state_end.offset, row.first_flags, row.last_flags);
        SquadSample::set_position(sample.units[0], row.first_position);
        SquadSample::set_position(sample.units[1], row.last_position);
        int32_t position[3] = {-1, -1, -1};
        const bool matched =
            sim_average_squad_position(sample.helper, position, row.category, sample.hooks);
        OA_CHECK(static_cast<uint8_t>(matched) == row.result);
        uint8_t expected[12];
        std::memset(expected, 0xff, sizeof(expected));
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = squad_average_changes[row.first_change + i];
            OA_CHECK(change.buffer == squad_average_out);
            expected[change.offset] = change.value;
        }
        OA_CHECK(std::memcmp(expected, position, sizeof(position)) == 0);
    }
}

// clang-format off
enum WalkBuffer : int8_t { walk_pool, walk_lists, walk_states, walk_helpers, walk_table, walk_seat, walk_game, walk_memory };

struct WalkCase {
    const char* name{};
    oa::test::Ref helper{};
    int32_t destination{};
    int32_t limit{};
    int16_t pool_x0{};
    int16_t pool_z0{};
    uint32_t pool_squad0{};
    uint32_t pool_flags0{};
    int16_t pool_x1{};
    int16_t pool_z1{};
    uint32_t pool_squad1{};
    int16_t pool_x2{};
    int16_t pool_z2{};
    uint32_t pool_squad2{};
    int16_t pool_x3{};
    int16_t pool_z3{};
    uint32_t pool_squad3{};
    uint32_t lists_initial[8]{};
    int32_t states_two{};
    uint32_t states_ours[2]{};
    uint32_t states_theirs[2]{};
    oa::test::Ref match{};
    /// Index into walk_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into walk_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum WalkCalled : uint8_t { walk_calls_reserve, walk_calls_release };

inline const auto& walk_cases = reference_file.cases<WalkCase, 18>("walk");
inline const auto& walk_changes = reference_file.changes<79>("walk");
inline const auto& walk_calls = reference_file.calls<WalkCalled, 1, 19>("walk");

enum OpenSlotBuffer : int8_t { open_slot_slots, open_slot_helpers, open_slot_states, open_slot_lists };

struct OpenSlotCase {
    const char* name{};
    oa::test::Ref table{};
    oa::test::Ref slots_two{};
    oa::test::Ref slots_three{};
    oa::test::Ref slots_last{};
    int32_t result{};
};

inline const auto& open_slot_cases = reference_file.cases<OpenSlotCase, 5>("open_slot");

// clang-format on

using oa::kingdoms::oa_ref32;
using oa::kingdoms::sim::orders::BuildSquad;
using oa::kingdoms::sim::orders::BuildSquadTable;
using oa::kingdoms::sim::orders::SquadState;

struct WalkRecords {
    KingdomsUnit pool[4]{};
    oa_ref32 lists[8]{};
    SquadState states[3]{};
    BuildSquad helpers[3]{};
    BuildSquadTable table{};
};

/// A seat with room for all four units on either squad.
struct WalkFixture {
    WalkRecords records{};
    BuilderSquadHooks hooks{};
    oa_ref32 first_unit{};
    uint32_t pulls{};
    bool seeding{};

    explicit WalkFixture(const WalkCase& c) {
        auto& r = records;
        std::memcpy(r.lists, c.lists_initial, sizeof r.lists);
        first_unit = r.lists[0] != 0 ? r.lists[0] : r.lists[4];
        const int32_t xs[] = {c.pool_x0, c.pool_x1, c.pool_x2, c.pool_x3};
        const int32_t zs[] = {c.pool_z0, c.pool_z1, c.pool_z2, c.pool_z3};
        const uint32_t indices[] = {c.pool_squad0, c.pool_squad1, c.pool_squad2, c.pool_squad3};
        for (int i = 0; i < 4; ++i) {
            r.pool[i].pos_x = xs[i] * 65536;
            r.pool[i].pos_z = zs[i] * 65536;
            r.pool[i].squad_index = indices[i];
            r.pool[i].flags = i == 0 ? c.pool_flags0 : 0x01000000u;
        }
        r.states[1].number = 1;
        r.states[1].units_begin = c.states_ours[0];
        r.states[1].units_end = c.states_ours[1];
        r.states[2].number = c.states_two;
        r.states[2].units_begin = c.states_theirs[0];
        r.states[2].units_end = c.states_theirs[1];
        seeding = c.states_ours[0] == c.states_ours[1];
        for (auto& helper : r.helpers)
            helper.table = 1;
        r.helpers[0].state = 2;
        r.helpers[1].state = 3;
        r.table.squads[1] = 1;
        r.table.squads[2] = 2;

        hooks.context = this;
        hooks.links.context = this;
        hooks.links.table_at = [](void* context, oa_ref32 table) {
            OA_CHECK(table == 1);
            return &static_cast<WalkFixture*>(context)->records.table;
        };
        hooks.links.squad_at = [](void* context, oa_ref32 ref) -> BuildSquad* {
            return ref == 0 ? nullptr
                            : &static_cast<WalkFixture*>(context)->records.helpers[ref - 1];
        };
        hooks.links.state_at = [](void* context, oa_ref32 ref) {
            return &static_cast<WalkFixture*>(context)->records.states[ref - 1];
        };
        hooks.links.list_entry = [](void* context, oa_ref32 position) {
            return static_cast<WalkFixture*>(context)->entry(position);
        };
        hooks.links.unit_at = [](void* context, oa_ref32 ref) {
            auto& fixture = *static_cast<WalkFixture*>(context);
            const auto offset = ref - fixture.first_unit;
            OA_CHECK(offset < sizeof fixture.records.pool && offset % sizeof(KingdomsUnit) == 0);
            return &fixture.records.pool
                        [offset < sizeof fixture.records.pool ? offset / sizeof(KingdomsUnit) : 0];
        };
        hooks.assign_squad = [](void* context, KingdomsUnit& unit, int32_t number) {
            static_cast<WalkFixture*>(context)->assign(unit, number);
        };
    }

    oa_ref32& entry(oa_ref32 position) {
        const auto offset = position - records.states[1].units_begin;
        OA_CHECK(offset < sizeof records.lists && offset % 4 == 0);
        return records.lists[offset < sizeof records.lists ? offset / 4 : 0];
    }

    /// The last entry fills the hole and remains in place past the new end.
    void take_from(SquadState& state, oa_ref32 ref) {
        for (oa_ref32 position = state.units_begin; position < state.units_end; position += 4) {
            if (entry(position) == ref) {
                state.units_end -= 4;
                entry(position) = entry(state.units_end);
                return;
            }
        }
    }

    void assign(KingdomsUnit& unit, int32_t number) {
        const auto old = static_cast<int32_t>(unit.squad_index);
        if (old == number || (number != -1 && (unit.flags & (k_alive | k_held)) != k_alive))
            return;
        if (number == 1) {
            if (!seeding)
                ++pulls;
            seeding = false;
        }
        const auto index = static_cast<oa_ref32>(&unit - records.pool);
        const auto ref = first_unit + index * static_cast<oa_ref32>(sizeof(KingdomsUnit));
        if (old > 0)
            take_from(records.states[old], ref);
        if (number > 0) {
            auto& target = records.states[number];
            entry(target.units_end) = ref;
            target.units_end += 4;
        }
        unit.squad_index = static_cast<uint32_t>(number);
    }
};

/// Check both lists, including every slot past each end, and the units' squad numbers.
void check_walk() {
    for (const auto& c : walk_cases) {
        WalkFixture world(c);
        auto& r = world.records;
        WalkRecords expected = r;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = walk_changes[c.first_change + i];
            auto apply = [&](auto& target) {
                OA_CHECK(change.offset < sizeof target);
                reinterpret_cast<unsigned char*>(&target)[change.offset] = change.value;
            };
            switch (change.buffer) {
            case walk_pool:
                apply(expected.pool);
                break;
            case walk_lists:
                apply(expected.lists);
                break;
            case walk_states:
                apply(expected.states);
                break;
            default:
                OA_CHECK(false);
                break;
            }
        }
        sim_walk_builder_orders(r.helpers[0], c.destination, c.limit, world.hooks);
        OA_CHECK(std::memcmp(r.lists, expected.lists, sizeof r.lists) == 0);
        OA_CHECK(std::memcmp(r.states, expected.states, sizeof r.states) == 0);
        OA_CHECK(std::memcmp(r.pool, expected.pool, sizeof r.pool) == 0);
        OA_CHECK(std::memcmp(r.helpers, expected.helpers, sizeof r.helpers) == 0);
        OA_CHECK(std::memcmp(&r.table, &expected.table, sizeof r.table) == 0);

        // These cases remember at most two units. Each addition grows the temporary
        // list by one entry, while the fixed store needs no allocation.
        uint32_t remembered = 0;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = walk_calls[c.first_call + i];
            if (call.called == walk_calls_reserve) {
                ++remembered;
                OA_CHECK(call.arguments[0].offset == 4 * remembered);
            }
        }
        OA_CHECK(world.pulls == remembered);

        // Replay the four-member move through the tick's resolved slots.
        if (&c == &walk_cases[0]) {
            struct Slots {
                WalkFixture fixture{walk_cases[0]};
                orders::SquadGroup group{};
                orders::SquadHelper helpers[2]{};
                orders::Squad squads[2]{};
                KingdomsUnit* members[2][4]{};

                void refresh() {
                    auto& records = fixture.records;
                    for (int i = 0; i < 2; ++i) {
                        const auto& state = records.states[i + 1];
                        auto& roster = squads[i].units;
                        roster.count =
                            static_cast<int32_t>((state.units_end - state.units_begin) / 4);
                        for (int j = 0; j < 4; ++j) {
                            const auto ref = records.lists[4 * i + j];
                            members[i][j] =
                                ref == 0 ? nullptr : fixture.hooks.links.unit_at(&fixture, ref);
                        }
                    }
                }
            } slots;

            for (int i = 0; i < 2; ++i) {
                auto& squad = slots.squads[i];
                squad.index = i + 1;
                squad.units = {slots.members[i], 0, 4};
                sim_init_squad_helper(slots.helpers[i], slots.group, squad);
                slots.group.slots[i + 1] = &slots.helpers[i];
            }
            slots.refresh();
            BuilderSquadHooks hooks{};
            hooks.context = &slots;
            hooks.assign_squad = [](void* ctx, KingdomsUnit& unit, int32_t index) {
                auto& live = *static_cast<Slots*>(ctx);
                live.fixture.assign(unit, index);
                live.refresh();
            };
            sim_walk_builder_orders(slots.helpers[0], c.destination, c.limit, hooks);
            const auto& actual = slots.fixture.records;
            OA_CHECK(std::memcmp(actual.lists, expected.lists, sizeof actual.lists) == 0);
            OA_CHECK(std::memcmp(actual.states, expected.states, sizeof actual.states) == 0);
            OA_CHECK(std::memcmp(actual.pool, expected.pool, sizeof actual.pool) == 0);
        }
    }
}

void check_slots() {
    for (const auto& c : open_slot_cases) {
        WalkFixture world(walk_cases[0]);
        auto& r = world.records;
        for (oa_ref32 i = 0; i < 3; ++i)
            r.helpers[i].state = i + 1;
        r.states[1].units_end = r.states[1].units_begin + 4;
        r.states[2].units_begin = r.states[2].units_end;
        for (int slot = 0; slot <= 21; ++slot)
            r.table.squads[slot] = slot >= 2 && slot <= 20 ? 2 : 1;
        auto helper_ref = [](oa::test::Ref ref) {
            OA_CHECK(ref.buffer == open_slot_helpers);
            return 1u + static_cast<oa_ref32>(ref.offset) / 20u;
        };
        r.table.squads[2] = helper_ref(c.slots_two);
        r.table.squads[3] = helper_ref(c.slots_three);
        r.table.squads[20] = helper_ref(c.slots_last);
        OA_CHECK(sim_find_empty_squad_slot(r.table, world.hooks.links) == c.result);

        orders::SquadGroup group{};
        orders::SquadHelper helpers[3]{};
        orders::Squad squads[3]{};
        KingdomsUnit* list[1]{&r.pool[0]};
        squads[1].units = {list, 1, 1};
        squads[2].units = {list, 0, 1};
        for (int i = 0; i < 3; ++i)
            sim_init_squad_helper(helpers[i], group, squads[i]);
        for (int slot = 0; slot <= 21; ++slot)
            group.slots[slot] = &helpers[r.table.squads[slot] - 1];
        OA_CHECK(sim_find_empty_squad_slot(group) == c.result);
    }
}

void abort_high_slot() {
    WalkFixture world(walk_cases[0]);
    sim_walk_builder_orders(world.records.helpers[0], 99, 1, world.hooks);
}

void abort_null_slot() {
    WalkFixture world(walk_cases[0]);
    world.records.table.squads[2] = 0;
    OA_CHECK(sim_find_empty_squad_slot(world.records.table, world.hooks.links) == 0);
}

void abort_past_end() {
    WalkFixture world(walk_cases[0]);
    for (auto& unit : world.records.pool)
        unit.pos_x = 0;
    sim_walk_builder_orders(world.records.helpers[0], 2, 0, world.hooks);
}

void abort_pull_back() {
    WalkFixture world(walk_cases[0]);
    auto& r = world.records;
    r.states[1].units_end = r.states[1].units_begin + 4;
    r.states[2].units_end = r.states[2].units_begin + 15001 * 4;
    world.hooks.links.list_entry = [](void* context, oa_ref32) {
        return static_cast<WalkFixture*>(context)->first_unit;
    };
    sim_walk_builder_orders(r.helpers[0], 2, 1, world.hooks);
}

enum ReactBuffer : int8_t {
    react_game,
    react_owner,
    react_enemy,
    react_unit,
    react_order,
    react_other,
    react_kept,
    react_definition,
    react_no,
    react_bad,
    react_motion,
    react_weapon,
    react_behavior,
    react_methods,
    react_script
};

struct ReactCase {
    const char* name{};
    oa::test::Ref target{};
    oa::test::Ref self{};
    int32_t unused{};
    uint8_t owner_allied{};
    uint8_t unit_attached{};
    /// Bit pattern.
    uint32_t unit_build{};
    uint8_t unit_activity{};
    uint32_t unit_flags{};
    uint32_t order_marks{};
    uint16_t other_kind{};
    uint32_t definition_cap{};
    uint32_t no_words[2]{};
    uint32_t bad_words[2]{};
    oa::test::Ref game_ptr{};
    /// Index into react_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReactCalled : uint8_t {
    react_calls_notify,
    react_calls_select,
    react_calls_reach,
    react_calls_hold,
    react_calls_stone,
    react_calls_freeze,
    react_calls_capture,
    react_calls_worth,
    react_calls_bad,
    react_calls_current,
    react_calls_set,
    react_calls_playing,
    react_calls_sound,
    react_calls_activity
};

inline const auto& react_cases = reference_file.cases<ReactCase, 8>("react");
inline const auto& react_calls = reference_file.calls<ReactCalled, 3, 37>("react");

/// The order and arguments of the nearby-unit queries, up to the sound check.
struct ReactionTrace {
    const ReactCase& row;
    uint32_t count{};
    KingdomsUnit self{};
    KingdomsUnit target{};
    KingdomsUnit current{};
    KingdomsPlayer owner{};
    KingdomsPlayer enemy{};
    KingdomsUnitDef definition{};
    KingdomsWeapon weapon{};
    orders::KingdomsOrder order{};

    static ReactionTrace& trace(void* context) { return *static_cast<ReactionTrace*>(context); }

    oa::test::Ref ref(const KingdomsUnit& unit) const {
        if (&unit == &self) {
            return row.self;
        }
        if (&unit == &target) {
            return row.target;
        }
        OA_CHECK(&unit == &current);
        return {react_kept, 0};
    }

    oa::test::Ref call(ReactCalled name, std::initializer_list<oa::test::Ref> args) {
        OA_CHECK(count < row.call_count);
        if (count >= row.call_count) {
            return {-1, 0};
        }
        const auto& expected = react_calls[row.first_call + count++];
        OA_CHECK(expected.called == name);
        OA_CHECK(expected.argument_count == args.size());
        uint32_t i = 0;
        for (auto arg : args) {
            const auto& wanted = expected.arguments[i];
            // The two range tests read just the low byte of the slot argument.
            if (i == 2 && (name == react_calls_bad || name == react_calls_reach)) {
                OA_CHECK(arg.offset == static_cast<uint8_t>(wanted.offset));
            } else {
                OA_CHECK(arg.buffer == wanted.buffer);
                OA_CHECK(arg.offset == wanted.offset);
            }
            ++i;
        }
        return expected.result;
    }

    orders::BuilderSquadHooks hooks() {
        orders::BuilderSquadHooks h{};
        h.context = this;
        h.unit_definition = [](void* p, const KingdomsUnit&) -> const KingdomsUnitDef* {
            return &trace(p).definition;
        };
        h.unit_owner = [](void* p, const KingdomsUnit& u) {
            auto& f = trace(p);
            return &u == &f.self ? &f.owner : &f.enemy;
        };
        h.order_at = [](void* p, uint32_t index) -> const orders::KingdomsOrder* {
            OA_CHECK(index == 1);
            return &trace(p).order;
        };
        h.category_table = [](void* p, uint32_t table) {
            const auto& c = trace(p).row;
            OA_CHECK(table == 1 || table == 2);
            return orders::CategoryTable{table == 1 ? c.no_words : c.bad_words, 2};
        };
        h.notify_unit = [](void* p, KingdomsUnit& u, int32_t code) {
            auto& f = trace(p);
            f.call(react_calls_notify, {f.ref(u), {-1, code}});
        };
        h.activity_byte = [](void* p, const KingdomsUnit& u) {
            auto& f = trace(p);
            OA_CHECK(&u == &f.self && u.node_list == 1);
            const auto script = f.call(react_calls_activity, {{react_order, 4}});
            OA_CHECK(script.buffer == react_script && script.offset == 0);
            return uint8_t{0};
        };
        h.selected_weapon = [](void* p, const KingdomsUnit& u) {
            auto& f = trace(p);
            return static_cast<uint8_t>(f.call(react_calls_select, {f.ref(u)}).offset);
        };
        h.slot_weapon = [](void* p, const KingdomsUnit& u, int32_t slot) -> const KingdomsWeapon* {
            OA_CHECK(&u == &trace(p).self && slot == 0);
            return &trace(p).weapon;
        };
        h.defined_weapon =
            [](void* p, const KingdomsUnitDef& d, int32_t slot) -> const KingdomsWeapon* {
            OA_CHECK(&d == &trace(p).definition && slot == 0);
            return &trace(p).weapon;
        };
        h.weapon_query = [](void* p, const KingdomsWeapon& w, int32_t method) {
            auto& f = trace(p);
            OA_CHECK(&w == &f.weapon);
            OA_CHECK(method == 0x14 || method == 0x1c || method == 0x20 || method == 0x24);
            const auto kind = method == 0x14   ? react_calls_hold
                              : method == 0x1c ? react_calls_stone
                              : method == 0x20 ? react_calls_freeze
                                               : react_calls_capture;
            return static_cast<uint8_t>(f.call(kind, {{react_behavior, 0}}).offset);
        };
        h.weapon_damage = [](void* p, const KingdomsWeapon& weapon, const KingdomsUnit& u) {
            auto& f = trace(p);
            OA_CHECK(&weapon == &f.weapon);
            return static_cast<int32_t>(f.call(react_calls_worth, {f.ref(u)}).offset);
        };
        h.in_range = [](void* p, const KingdomsUnit& a, const KingdomsUnit& b, uint32_t slot) {
            auto& f = trace(p);
            return static_cast<int32_t>(
                f.call(react_calls_reach, {f.ref(a), f.ref(b), {-1, slot}}).offset
            );
        };
        h.bad_target = [](void* p, const KingdomsUnit& a, const KingdomsUnit& b, uint32_t slot) {
            auto& f = trace(p);
            return static_cast<int32_t>(
                f.call(react_calls_bad, {f.ref(a), f.ref(b), {-1, slot}}).offset
            );
        };
        h.current_target = [](void* p, const KingdomsUnit& u, uint32_t slot) {
            auto& f = trace(p);
            const auto result = f.call(react_calls_current, {f.ref(u), {-1, slot}});
            OA_CHECK(result.buffer == react_kept && result.offset == 0);
            return &f.current;
        };
        h.set_target = [](void* p, KingdomsUnit& a, KingdomsUnit& b, uint32_t slot) {
            auto& f = trace(p);
            f.call(react_calls_set, {f.ref(a), f.ref(b), {-1, slot}});
        };
        h.on_screen = [](void* p, KingdomsUnit& u) {
            auto& f = trace(p);
            return static_cast<int32_t>(f.call(react_calls_playing, {f.ref(u)}).offset);
        };
        h.play_unit_sound = [](void* p, KingdomsUnit& u) {
            auto& f = trace(p);
            f.call(react_calls_sound, {f.ref(u)});
        };
        return h;
    }
};

void check_react_cases() {
    game->local_seat = 0;
    for (const auto& c : react_cases) {
        ReactionTrace f{c};
        f.owner.occupied = 1;
        f.owner.status = 1;
        f.owner.units_live = 1;
        f.owner.allied[1] = c.owner_allied;
        f.owner.block_after_allied[1] = c.owner_allied;
        f.enemy.index = 1;
        f.self.motion = 1;
        f.self.credit_seat = 1;
        f.self.flags = c.unit_flags;
        f.self.activity = c.unit_activity;
        f.self.build_remaining = std::bit_cast<float>(c.unit_build);
        f.self.weapons[0].weapon = 1;
        f.self.weapons[0].flags = c.unit_attached;
        f.self.node_list = 1;
        f.definition.capability_flags = c.definition_cap;
        f.definition.maneuver_leash = 10;
        f.definition.no_target = 1;
        f.definition.bad_target_primary = 2;
        f.weapon.range = 2;
        f.target.type_index = c.other_kind;
        f.target.flags = 0x01000001u;
        f.target.pos_x = 10 << 16;
        f.current.type_index = c.other_kind;
        f.current.flags = 0x01000001u;
        f.order.marks = c.order_marks;
        orders::OrderPiece pieces[2]{};
        pieces[1].marks = c.order_marks;
        uint8_t used[2]{0, 1};
        orders::OrderPieceStore store{pieces, used, 2};
        uint32_t seed = 1;
        orders::OrderQueueEnv piece_queue{};
        piece_queue.game = game;
        piece_queue.orders = &store;
        orders::OrderPieceEnv env{};
        env.queue = &piece_queue;
        env.draw_state = &seed;
        auto hooks = f.hooks();
        hooks.pieces = &env;
        const auto before = f.self;
        const auto other_before = f.target;
        orders::sim_react_to_nearby_unit(*game, &f.target, f.self, c.unused, seed, hooks);
        OA_CHECK(f.count == c.call_count);
        OA_CHECK(seed == 1);
        OA_CHECK(std::memcmp(&before, &f.self, sizeof(before)) == 0);
        OA_CHECK(std::memcmp(&other_before, &f.target, sizeof(other_before)) == 0);
        OA_CHECK(f.order.marks == c.order_marks && pieces[1].marks == c.order_marks);
    }
}

enum JitterBuffer : int8_t {
    jitter_game,
    jitter_viewer,
    jitter_table,
    jitter_builder,
    jitter_weapon,
    jitter_motion,
    jitter_definition,
    jitter_pair
};

struct JitterCase {
    const char* name{};
    oa::test::Ref group{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    oa::test::Ref self{};
    uint32_t motion_gate{};
    uint32_t pair_flags{};
    uint8_t pair_activity{};
    /// Bit pattern.
    uint32_t pair_build{};
    int16_t pair_other_x{};
    oa::test::Ref game_ptr{};
    uint32_t seed{};
    oa::test::Ref result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into jitter_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum JitterCalled : uint8_t { jitter_calls_worth, jitter_calls_interest, jitter_calls_probe };

inline const auto& jitter_cases = reference_file.cases<JitterCase, 6>("jitter");
inline const auto& jitter_calls = reference_file.calls<JitterCalled, 6, 16>("jitter");

/// One seat with two candidates. The second can overtake the first after the draws.
struct JitterTrace {
    const JitterCase& row;
    uint32_t count{};
    KingdomsPlayer viewer{};
    KingdomsUnit pair[2]{};
    KingdomsUnitDef definition{};
    KingdomsWeapon weapon{};
    Motion motion{};

    static JitterTrace& trace(void* context) { return *static_cast<JitterTrace*>(context); }

    int32_t call(JitterCalled name, const KingdomsUnit& unit) {
        OA_CHECK(count < row.call_count);
        if (count >= row.call_count) {
            return 0;
        }
        const auto& expected = jitter_calls[row.first_call + count++];
        OA_CHECK(expected.called == name);
        if (name == jitter_calls_interest) {
            OA_CHECK(expected.argument_count == 2);
            OA_CHECK(
                expected.arguments[0].buffer == jitter_viewer && expected.arguments[0].offset == 0
            );
        } else {
            OA_CHECK(expected.argument_count == 1);
        }
        const auto& candidate = expected.arguments[name == jitter_calls_interest ? 1 : 0];
        OA_CHECK(candidate.buffer == jitter_pair);
        OA_CHECK(&unit == (candidate.offset == 0 ? &pair[0] : &pair[1]));
        return static_cast<int32_t>(expected.result.offset);
    }

    orders::BuilderSquadHooks hooks() {
        orders::BuilderSquadHooks h{};
        h.context = this;
        h.links.context = this;
        h.links.seat_at = [](void* p, uint32_t seat) {
            OA_CHECK(seat == 1);
            return &trace(p).viewer;
        };
        h.unit_owner = [](void* p, const KingdomsUnit&) { return &trace(p).viewer; };
        h.seat_units = [](void* p, const KingdomsPlayer& seat) {
            OA_CHECK(&seat == &game->players[0]);
            auto& f = trace(p);
            return oa::kingdoms::sim::map::UnitWindow{f.pair, f.pair + 1};
        };
        h.unit_definition = [](void* p, const KingdomsUnit&) -> const KingdomsUnitDef* {
            return &trace(p).definition;
        };
        h.slot_weapon = [](void* p, const KingdomsUnit&, int32_t slot) -> const KingdomsWeapon* {
            OA_CHECK(slot == 0);
            return &trace(p).weapon;
        };
        h.unit_motion = [](void* p, const KingdomsUnit&) -> const Motion* {
            return &trace(p).motion;
        };
        h.weapon_damage = [](void* p, const KingdomsWeapon& weapon, const KingdomsUnit& u) {
            OA_CHECK(&weapon == &trace(p).weapon);
            return trace(p).call(jitter_calls_worth, u);
        };
        h.probe_placement = [](void* p,
                               const KingdomsUnit& builder,
                               int32_t origin,
                               int32_t footprint,
                               int32_t target,
                               int32_t range,
                               int32_t one,
                               int32_t water) {
            auto& f = trace(p);
            OA_CHECK(f.count < f.row.call_count);
            if (f.count >= f.row.call_count)
                return uint8_t{0};
            const auto& call = jitter_calls[f.row.first_call + f.count++];
            OA_CHECK(builder.motion == 1);
            OA_CHECK(call.called == jitter_calls_probe && call.argument_count == 6);
            const int32_t args[] = {origin, footprint, target, range, one, water};
            for (int i = 0; i < 6; ++i)
                OA_CHECK(args[i] == call.arguments[i].offset);
            return static_cast<uint8_t>(call.result.offset);
        };
        h.hud_interest = [](void* p, const KingdomsPlayer* viewer_seat, const KingdomsUnit& u) {
            OA_CHECK(viewer_seat == &trace(p).viewer);
            return trace(p).call(jitter_calls_interest, u);
        };
        return h;
    }
};

void check_jitter_cases() {
    for (auto& seat : game->players) {
        seat = {};
    }
    game->players[0].occupied = 1;
    game->players[0].status = 1;
    game->players[0].unit_limit = 20;
    game->units_per_player = 20;
    game->phase_timer.phase_marks = 0;
    for (const auto& c : jitter_cases) {
        JitterTrace f{c};
        f.definition.capability_flags = 0x80000000u;
        f.weapon.range = 16;
        f.motion.movement_class = c.motion_gate;
        for (auto& candidate : f.pair) {
            candidate.flags = c.pair_flags;
            candidate.activity = c.pair_activity;
            candidate.build_remaining = std::bit_cast<float>(c.pair_build);
        }
        f.pair[1].pos_x = static_cast<int32_t>(c.pair_other_x) << 16;
        KingdomsUnit builder{};
        builder.flags = 0x09000000u;
        builder.motion = 1;
        builder.weapons[0].weapon = 1;
        builder.pos_x = c.x;
        orders::BuildSquadTable group{};
        group.seat = 1;
        uint32_t seed = c.seed;
        const auto before = builder;
        const KingdomsUnit previous[] = {f.pair[0], f.pair[1]};
        const auto* chosen =
            orders::sim_jitter_near_unit(*game, group, c.x, c.y, c.z, builder, seed, f.hooks());
        OA_CHECK(f.count == c.call_count);
        OA_CHECK(seed == (c.seed_written ? c.seed_after : c.seed));
        const auto* expected =
            c.result.buffer == jitter_pair
                ? &f.pair[c.result.offset / static_cast<int64_t>(sizeof(KingdomsUnit))]
                : nullptr;
        OA_CHECK(chosen == expected);
        OA_CHECK(std::memcmp(&builder, &before, sizeof(before)) == 0);
        OA_CHECK(std::memcmp(previous, f.pair, sizeof(previous)) == 0);
    }
}

enum GateBuffer : int8_t { gate_group, gate_seat, gate_settings, gate_first, gate_second };

struct GateCase {
    const char* name{};
    oa::test::Ref table{};
    uint8_t group_fallback{};
    uint32_t seat_occupied{};
    uint8_t seat_status{};
    uint8_t first_primary{};
    uint8_t second_secondary{};
    oa::test::Ref global_settings{};
    uint8_t result{};
};

inline const auto& gate_cases = reference_file.cases<GateCase, 7>("gate");

enum CollectBuffer : int8_t {
    collect_collector,
    collect_list,
    collect_items,
    collect_seat,
    collect_unit,
    collect_targetdef,
    collect_carrier,
    collect_definition,
    collect_game
};

struct CollectCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref candidate{};
    oa::test::Ref collector_carrier{};
    uint32_t unit_flags{};
    uint8_t unit_credit{};
    uint8_t unit_state{};
    int16_t unit_health{};
    /// Bit pattern.
    uint32_t unit_build{};
    oa::test::Ref global_game{};
    /// Index into collect_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& collect_cases = reference_file.cases<CollectCase, 10>("collect");
inline const auto& collect_changes = reference_file.changes<9>("collect");

enum ActivateBuffer : int8_t {
    activate_game,
    activate_units,
    activate_motion,
    activate_plots,
    activate_script
};

struct ActivateCase {
    const char* name{};
    oa::test::Ref unit{};
    int16_t units_x{};
    int16_t units_z{};
    uint8_t units_seat{};
    uint8_t units_active{};
    int16_t units_other_x{};
    int16_t units_other_z{};
    int16_t units_width{};
    int16_t units_height{};
    uint8_t units_other_seat{};
    uint32_t units_flags{};
    int32_t motion_speed{};
    uint16_t plots_ground{};
    uint16_t plots_inside{};
    uint16_t plots_right{};
    uint16_t plots_below{};
    uint8_t script_kind{};
    oa::test::Ref global_game{};
    /// Index into activate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ActivateCalled : uint8_t { activate_calls_lookup, activate_calls_issue };

inline const auto& activate_cases = reference_file.cases<ActivateCase, 11>("activate");
inline const auto& activate_calls = reference_file.calls<ActivateCalled, 10, 6>("activate");

void check_gate() {
    for (const auto& c : gate_cases) {
        KingdomsPlayer seat{};
        seat.occupied = c.seat_occupied;
        seat.status = c.seat_status;
        BuildSquadTable table{};
        table.seat = 3;
        table.gate_fallback = c.group_fallback;
        SquadLinks links{};
        links.context = &seat;
        links.seat_at = [](void* context, oa_ref32 id) {
            OA_CHECK(id == 3);
            return static_cast<KingdomsPlayer*>(context);
        };
        OA_CHECK(
            sim_activate_gate(table, {c.second_secondary, c.first_primary}, links) == c.result
        );
        orders::ActivateGate gate{&seat, c.group_fallback};
        OA_CHECK(sim_activate_gate(gate, {c.second_secondary, c.first_primary}) == c.result);
    }
}

struct RepairSample {
    World world{};
    KingdomsUnit candidate{};
    KingdomsUnit carrier{};
    RepairTargetList list{0, 40, 40, 48};
    oa_ref32 items[2]{};
    RepairCollector collector{0, 1, 2, 3};

    RepairSample(const CollectCase& c) {
        bind(world);
        world.seat.index = 2;
        world.seat.allied[2] = 1;
        world.seat.block_after_allied[2] = 1;
        world.definition.capability_flags = 0x400;
        world.definition.trait_flags = 0x100;
        carrier.motion = 1;
        world.other_def_unit = &candidate;
        world.other_definition.max_damage = 100;
        candidate.flags = c.unit_flags;
        candidate.credit_seat = c.unit_credit;
        candidate.credit_state = c.unit_state;
        candidate.health = c.unit_health;
        candidate.build_remaining = std::bit_cast<float>(c.unit_build);
        if (c.collector_carrier.buffer == collect_unit)
            collector.carrier = 4;
        auto& hooks = world.hooks;
        hooks.context = this;
        hooks.links.context = this;
        hooks.links.unit_at = [](void* p, oa_ref32 id) {
            OA_CHECK(id == 3 || id == 4);
            auto& f = *static_cast<RepairSample*>(p);
            return id == 3 ? &f.carrier : &f.candidate;
        };
        hooks.links.seat_at = [](void* p, oa_ref32 id) {
            OA_CHECK(id == 1);
            return &static_cast<RepairSample*>(p)->world.seat;
        };
        hooks.repair_list = [](void* p, oa_ref32 id) {
            OA_CHECK(id == 2);
            return &static_cast<RepairSample*>(p)->list;
        };
        hooks.repair_storage = [](void* p, oa_ref32 id) -> std::span<oa_ref32> {
            OA_CHECK(id == 40);
            return static_cast<RepairSample*>(p)->items;
        };
    }
};

void check_collect() {
    for (const auto& c : collect_cases) {
        RepairSample sample(c);
        const auto before = sample.candidate;
        sim_collect_repair_target(sample.collector, 4, sample.world.hooks);
        uint32_t end_change = 0;
        uint32_t item = 0;
        for (uint32_t n = 0; n < c.change_count; ++n) {
            const auto& change = collect_changes[c.first_change + n];
            if (change.buffer == collect_list) {
                OA_CHECK(change.offset == 8);
                end_change = change.value;
            } else {
                OA_CHECK(change.buffer == collect_items && change.offset < 4);
                item |= static_cast<uint32_t>(change.value) << (change.offset * 8);
            }
        }
        OA_CHECK(sample.list.end == 40 + end_change);
        OA_CHECK(sample.list.begin == 40 && sample.list.limit == 48);
        OA_CHECK(sample.items[0] == (item == 0 ? 0u : 4u));
        OA_CHECK(sample.items[1] == 0);
        OA_CHECK(std::memcmp(&sample.candidate, &before, sizeof before) == 0);
    }
}

void check_activate() {
    for (const auto& c : activate_cases) {
        World w;
        bind(w);
        KingdomsUnit pool[2]{};
        auto& self = pool[0];
        auto& other = pool[1];
        self.cell[0] = c.units_x;
        self.cell[1] = c.units_z;
        self.seat_byte = c.units_seat;
        self.activity = c.units_active;
        other.cell[0] = c.units_other_x;
        other.cell[1] = c.units_other_z;
        other.footprint_x = c.units_width;
        other.footprint_z = c.units_height;
        other.seat_byte = c.units_other_seat;
        other.flags = c.units_flags;
        other.motion = 1;
        w.motion.speed = c.motion_speed;
        w.script_id = c.script_kind;
        game->map_tiles_x = 5;
        game->map_tiles_y = 5;
        oa::kingdoms::sim::map::MapPlot plots[25]{};
        plots[6].ground_unit = c.plots_ground;
        plots[12].marks = c.plots_inside;
        plots[13].marks = c.plots_right;
        plots[17].marks = c.plots_below;
        w.hooks.plots = plots;
        w.queue.units = pool;
        // The ground index is just outside this shorter window.
        if (&c == &activate_cases[0]) {
            w.units = {pool, pool};
            sim_activate_around_unit(*game, self, w.hooks);
            OA_CHECK(w.script_name == nullptr && self.node_list == 0);
        }
        w.units = {pool, pool + 1};
        sim_activate_around_unit(*game, self, w.hooks);
        if (c.call_count == 0) {
            OA_CHECK(w.script_name == nullptr && self.node_list == 0 && w.orders.cursor == 0);
            continue;
        }
        OA_CHECK(c.call_count == 2 && activate_calls[c.first_call].called == activate_calls_lookup);
        const auto& issue = activate_calls[c.first_call + 1];
        OA_CHECK(issue.called == activate_calls_issue && issue.argument_count == 10);
        OA_CHECK(
            w.script_name != nullptr &&
            std::strcmp(w.script_name, c.units_active == 0 ? "Activate" : "Deactivate") == 0
        );
        OA_CHECK(self.node_list == 1 && w.orders.cursor == 1 && w.used[1] == 1);
        const auto& node = w.nodes[1];
        OA_CHECK(node.kind == static_cast<uint8_t>(issue.arguments[0].offset));
        OA_CHECK(node.bound == game->unit_array_begin && node.marks == 1);
        OA_CHECK(
            node.count == issue.arguments[6].offset && node.extra == issue.arguments[7].offset
        );
        OA_CHECK(node.target == 0 && node.pos_x == 0 && node.pos_y == 0 && node.pos_z == 0);
        sim_activate_around_unit(*game, self, w.hooks);
        OA_CHECK(self.node_list == 1 && w.orders.cursor == 1);
    }
}

void check_jitter() {
    World world;
    bind(world);
    KingdomsUnit builder = living();
    builder.flags = k_alive | k_armed;
    builder.motion = 1;
    world.motion.movement_class = 0;
    world.weapon.range = 16;
    world.definition.capability_flags = 0x80000000u;
    game->units_per_player = 0x14;
    game->phase_timer.phase_marks = 1;
    game->players[0].occupied = 1;
    game->players[0].status = 1;
    game->players[0].index = 0;
    game->players[0].unit_limit = 0x14;
    KingdomsUnit candidate = living();
    candidate.flags = k_alive | 0x1u;
    candidate.activity = 1;
    candidate.build_remaining = 0.0f;
    world.ranged_index = 0;
    world.seat_range = {&candidate, &candidate};
    uint32_t state = 1;
    KingdomsUnit* found =
        sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    OA_CHECK(found == &candidate);
    OA_CHECK(world.mark_count == 2);
    OA_CHECK(world.marks[0] == 0x21 && world.marks[1] == 0x22);
    uint32_t armed_preview = 1;
    oa::base::game_math::random_bounded(armed_preview, 3);
    OA_CHECK(state == armed_preview);
    world.mark_count = 0;
    game->phase_timer.phase_marks = 0;
    found = sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    OA_CHECK(found == &candidate);
    OA_CHECK(world.mark_count == 0);
    builder.flags = k_alive;
    OA_CHECK(
        sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks) == nullptr
    );
    builder.flags = k_alive | k_armed;
    game->players[0].occupied = 0;
    game->players[10].occupied = 1;
    game->players[10].status = 1;
    game->players[10].index = 4;
    world.ranged_index = 4;
    OA_CHECK(
        sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks) == nullptr
    );
    game->players[9].occupied = 1;
    game->players[9].status = 3;
    game->players[9].index = 4;
    game->players[9].unit_limit = 0x14;
    found = sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    OA_CHECK(found == &candidate);

    game->players[9].occupied = 0;
    game->players[10].occupied = 0;
    game->players[0].occupied = 1;
    game->players[0].status = 1;
    game->players[0].index = 0;
    game->players[0].unit_limit = 0x14;
    game->units_per_player = 0x14;
    game->phase_timer.phase_marks = 0;
    world.ranged_index = 0;
    world.motion.movement_class = 0;
    world.interest = 0;
    world.definition.capability_flags = 0x80000000u;
    candidate.flags = k_alive | 0x1u | k_armed;
    candidate.activity = 1;
    candidate.build_remaining = 0.0f;
    state = 1;
    OA_CHECK(
        sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks) == &candidate
    );
    uint32_t interest_preview = 1;
    oa::base::game_math::random_bounded(interest_preview, 10);
    oa::base::game_math::random_bounded(interest_preview, 10);
    OA_CHECK(state == interest_preview);

    world.interest = 1;
    world.definition.capability_flags = 0;
    state = 1;
    (void)sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    uint32_t yard_preview = 1;
    oa::base::game_math::random_bounded(yard_preview, 5);
    oa::base::game_math::random_bounded(yard_preview, 5);
    OA_CHECK(state == yard_preview);

    world.definition.capability_flags = 0x80000000u;
    candidate.build_remaining = 1.0f;
    state = 1;
    (void)sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    uint32_t build_preview = 1;
    oa::base::game_math::random_bounded(build_preview, 3);
    OA_CHECK(state == build_preview);

    candidate.build_remaining = 0.0f;
    game->players[0].unit_limit = 1;
    game->units_per_player = 100;
    state = 1;
    (void)sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    uint32_t floor_preview = 1;
    oa::base::game_math::random_bounded(floor_preview, 5);
    OA_CHECK(state == floor_preview);

    game->players[0].unit_limit = 0x14;
    game->units_per_player = 420;
    state = 1;
    (void)sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    uint32_t cap_preview = 1;
    oa::base::game_math::random_bounded(cap_preview, 0x14);
    OA_CHECK(state == cap_preview);

    candidate.pos_x = 16 << 16;
    game->units_per_player = 0x14;
    state = 1;
    (void)sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    uint32_t reach_preview = 1;
    oa::base::game_math::random_bounded(reach_preview, 2);
    oa::base::game_math::random_bounded(reach_preview, 2);
    oa::base::game_math::random_bounded(reach_preview, 8);
    oa::base::game_math::random_bounded(reach_preview, 8);
    OA_CHECK(state == reach_preview);

    candidate.pos_x = 0;
    world.motion.movement_class = 1;
    world.weapon.range = 32;
    builder.motion = 1;
    state = 1;
    world.probe_range = -1;
    (void)sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    OA_CHECK(world.probe_range == (2 | (2 << 16)));
    world.weapon.range = 0;
    state = 1;
    (void)sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
    OA_CHECK(world.probe_range == (1 | (1 << 16)));
}

enum CommanderBuffer : int8_t {
    commander_game,
    commander_owner,
    commander_unit,
    commander_order,
    commander_definition,
    commander_table
};

struct CommanderCase {
    const char* name{};
    uint32_t target{};
    oa::test::Ref self{};
    int32_t unused{};
    uint32_t game_tick{};
    uint32_t owner_occupied{};
    oa::test::Ref owner_table{};
    uint8_t owner_status{};
    oa::test::Ref unit_node{};
    oa::test::Ref unit_definition{};
    oa::test::Ref unit_owner{};
    uint8_t unit_credit{};
    uint32_t order_marks{};
    uint32_t definition_cap{};
    uint32_t table_ready{};
    oa::test::Ref game_ptr{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into commander_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into commander_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CommanderCalled : uint8_t {
    commander_calls_notify,
    commander_calls_drop,
    commander_calls_alarm
};

inline const auto& commander_cases = reference_file.cases<CommanderCase, 4>("commander");
inline const auto& commander_changes = reference_file.changes<7>("commander");
inline const auto& commander_calls = reference_file.calls<CommanderCalled, 2, 8>("commander");

void check_commander() {
    for (const auto& c : commander_cases) {
        World world;
        bind(world);
        KingdomsUnit self{};
        self.credit_seat = c.unit_credit;
        self.node_list = 1;
        world.nodes[1].marks = world.pieces[1].marks = c.order_marks;
        world.piece_used[1] = 1;
        world.definition.capability_flags = c.definition_cap;
        world.seat.occupied = c.owner_occupied;
        world.seat.status = c.owner_status;
        world.table.ready_tick = c.table_ready;
        game->sim_tick = c.game_tick;
        game->local_seat = 0;
        auto expected = world.table;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = commander_changes[c.first_change + i];
            OA_CHECK(change.buffer == commander_table && change.offset < sizeof expected);
            reinterpret_cast<unsigned char*>(&expected)[change.offset] = change.value;
        }
        uint32_t seed = c.seed;
        sim_react_to_nearby_unit(*game, nullptr, self, c.unused, seed, world.hooks);
        OA_CHECK(seed == c.seed_after);
        OA_CHECK(std::memcmp(&world.table, &expected, sizeof expected) == 0);
        const auto& notify = commander_calls[c.first_call];
        OA_CHECK(notify.called == commander_calls_notify);
        OA_CHECK(world.notify_code == notify.arguments[1].offset);
        bool drop = false, alarm = false;
        for (uint32_t i = 1; i < c.call_count; ++i) {
            const auto& call = commander_calls[c.first_call + i];
            OA_CHECK(call.arguments[0].buffer == commander_unit);
            if (call.called == commander_calls_drop) {
                OA_CHECK(!alarm && call.arguments[1].offset == 0);
                drop = true;
            } else {
                OA_CHECK(call.called == commander_calls_alarm);
                alarm = true;
            }
        }
        OA_CHECK(self.node_list == (drop ? 0u : 1u) && world.piece_used[1] == (drop ? 0 : 1));
        OA_CHECK(world.alarmed == alarm && !world.sounded);
    }
}

/// The hack leaves a hit monarch's building time, its order and the match's draws alone.
void check_commander_keeps_orders() {
    for (const bool keeps : {false, true}) {
        World world;
        bind(world);
        KingdomsUnit self{};
        self.node_list = 1;
        constexpr uint32_t clear_mark = 0x8;
        world.nodes[1].marks = world.pieces[1].marks = clear_mark;
        world.piece_used[1] = 1;
        world.definition.capability_flags = OA_KINGDOMS_CAP_COMMANDER;
        world.seat.occupied = 1;
        world.seat.status = 2;
        world.table.ready_tick = 7;
        world.hooks.commander_keeps_orders = keeps;
        uint32_t seed = 1;
        sim_react_to_nearby_unit(*game, nullptr, self, 0, seed, world.hooks);
        OA_CHECK((world.table.ready_tick == 7) == keeps);
        OA_CHECK((seed == 1) == keeps);
        OA_CHECK((self.node_list == 1) == keeps);
    }
}

void check_react() {
    World world;
    bind(world);
    KingdomsUnit pool[2] = {living(), living()};
    auto& self = pool[0];
    auto& other = pool[1];
    world.queue.units = pool;
    uint32_t state = 1;
    self.node_list = 1;
    self.credit_seat = 1;
    world.pieces[1].marks = 0x80;
    world.piece_used[1] = 1;
    sim_react_to_nearby_unit(*game, nullptr, self, 0, state, world.hooks);
    OA_CHECK(world.notify_code == 0x10);
    OA_CHECK(!world.alarmed && !world.sounded);
    world.pieces[1] = {};
    world.piece_used[1] = 0;

    world.seat.occupied = 1;
    world.seat.status = 1;
    world.definition.capability_flags = 0x00000020u;
    self.node_list = 0;
    self.activity = 1;
    self.build_remaining = 0.0f;
    self.seat_byte = 0;
    game->local_seat = 0;
    self.credit_seat = 1;
    self.flags = k_alive | k_armed | 0x00060000u;
    self.weapons[0].weapon = 1;
    world.definition.trait_flags = 0x10000000u;
    other.seat_byte = 1;
    world.other_seat.index = 1;
    world.other_seat.occupied = 1;
    world.seat.allied[1] = 0;
    world.seat.block_after_allied[1] = 0;
    world.in_range_slot = -1;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(self.node_list == 1 && world.nodes[1].kind == 42 && world.nodes[1].extra == 1);
    OA_CHECK(world.sounded);
    OA_CHECK(world.query_count == 4);
    OA_CHECK(world.query_methods[0] == 0x1c);
    OA_CHECK(world.query_methods[1] == 0x20);
    OA_CHECK(world.query_methods[2] == 0x24);
    OA_CHECK(world.query_methods[3] == 0x14);

    self.node_list = 0;
    world.sounded = false;
    world.definition.capability_flags = 0;
    self.flags = k_alive | k_armed | 0x000c0000u;
    world.in_range_slot = 2;
    self.weapons[0].weapon = 1;
    self.weapons[1].weapon = 1;
    self.weapons[2].weapon = 1;
    self.weapons[0].flags = 0x0004u;
    self.weapons[1].flags = 0x0004u;
    self.weapons[2].flags = 0x0004u;

    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(world.set_slot == 2);
    OA_CHECK(world.set_count == 1);

    world.set_count = 0;
    world.in_range_slot = -1;
    world.definition.trait_flags = 0x00010000u;
    self.flags = k_alive | k_armed | 0x000c0000u | 0xc0000000u;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(world.set_count == 3);
    OA_CHECK(world.set_slot == 2);

    world.set_count = 0;
    world.set_slot = -1;
    self.flags = k_alive | k_armed | 0x000c0000u | 0x40000000u;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(world.set_count == 1);
    OA_CHECK(world.set_slot == 1);

    KingdomsUnit kept = living();
    kept.type_index = 1;
    world.kept_target = &kept;
    world.definition.trait_flags = 0;
    world.definition.bad_target_primary = 1;
    world.words[0] = 2;
    world.set_count = 0;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(world.set_count == 1);
    kept.type_index = 32;
    world.definition.bad_target_primary = 1u;
    world.set_count = 0;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(world.set_count == 0);
    world.kept_target = nullptr;
    world.definition.bad_target_primary = 0;

    self.node_list = 0;
    world.definition.capability_flags = 0x00000020u;
    world.definition.trait_flags = 0;
    self.node_list = 1;
    self.motion = 0;
    self.activity = 0;
    self.flags = k_alive | k_armed;
    world.nodes[1].marks = 1;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(self.node_list == 1 && world.orders.cursor == 1);
    self.motion = 1;
    self.flags = k_alive | k_armed | 0x00080000u;
    world.activity_value = 7;
    world.definition.capability_flags = 0x00000120u;
    world.nodes[1].marks = 0;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(self.node_list == 3 && world.nodes[3].next == 2 && world.nodes[2].extra == 1);

    self.node_list = 0;
    world.query = 1;
    other.pos_x = 9 << 16;
    self.flags = k_alive | k_armed | 0x000a0000u;
    world.in_range_slot = 1;
    world.activity_value = 0;
    self.node_list = 0;
    self.motion = 1;
    world.definition.maneuver_leash = 10;
    other.flags = k_alive | 0x1u;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(self.node_list == 0);
    other.pos_x = 8 << 16;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(self.node_list == 4);

    world.sounded = false;
    self.credit_seat = 0;
    self.seat_byte = 0;
    self.credit_state = 1;
    game->local_seat = 0;
    sim_react_to_nearby_unit(*game, &other, self, 0, state, world.hooks);
    OA_CHECK(world.sounded);
}

KingdomsUnit* pick_two(
    World& world, KingdomsUnit& first, KingdomsUnit& second, uint32_t state_in, int32_t reach
) {
    for (int32_t seat = 0; seat < 11; ++seat) {
        game->players[seat].occupied = 0;
    }
    KingdomsUnit builder = living();
    builder.flags = k_alive | k_armed;
    builder.motion = 1;
    world.motion.movement_class = 0;
    world.weapon.range = 16;
    game->phase_timer.phase_marks = 0;
    game->players[0].occupied = 1;
    game->players[0].status = 1;
    game->players[0].index = 0;
    world.ranged_index = 0;
    world.seat_range = {&first, &second};
    first.pos_x = second.pos_x = reach << 16;
    world.interest = 1;
    uint32_t state = state_in;
    return sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks);
}

void check_score_bounds() {
    World world;
    bind(world);
    KingdomsUnit pair[2] = {living(), living()};
    pair[0].flags = k_alive | 0x1u | k_armed;
    pair[1].flags = k_alive | 0x1u | k_armed;
    pair[0].build_remaining = 0.0f;
    pair[1].build_remaining = 0.0f;
    world.definition.capability_flags = 0x80000000u;
    game->players[0].unit_limit = 0x14;
    game->units_per_player = 0x14;

    world.quiet_interest = &pair[0];
    OA_CHECK(pick_two(world, pair[0], pair[1], 80, 0) == &pair[0]);

    world.quiet_interest = nullptr;
    world.definition.capability_flags = 0;
    world.other_definition.capability_flags = 0x80000000u;
    world.other_def_unit = &pair[1];
    OA_CHECK(pick_two(world, pair[0], pair[1], 5, 0) == &pair[0]);
    world.other_def_unit = nullptr;
    world.definition.capability_flags = 0x80000000u;

    pair[0].build_remaining = 1.0f;
    OA_CHECK(pick_two(world, pair[0], pair[1], 3, 0) == &pair[0]);
    pair[0].build_remaining = 0.0f;

    pair[0].flags = k_alive | 0x1u;
    OA_CHECK(pick_two(world, pair[0], pair[1], 3, 0) == &pair[0]);
    pair[0].flags = k_alive | 0x1u | k_armed;

    game->players[0].unit_limit = 1;
    game->units_per_player = 100;
    OA_CHECK(pick_two(world, pair[0], pair[1], 1, 0) == &pair[0]);

    game->players[0].unit_limit = 0x14;
    game->units_per_player = 420;
    OA_CHECK(pick_two(world, pair[0], pair[1], 5, 0) == &pair[1]);

    game->players[0].unit_limit = 0x14;
    game->units_per_player = 0x14;
    OA_CHECK(pick_two(world, pair[0], pair[1], 5, 16) == &pair[1]);
    OA_CHECK(pick_two(world, pair[0], pair[1], 1, 32) == &pair[1]);

    world.seat_range = {&pair[0], &pair[0]};
    uint32_t state = 1;
    pair[0].pos_x = 4 << 16;
    KingdomsUnit builder = living();
    builder.flags = k_alive | k_armed;
    builder.motion = 1;
    OA_CHECK(
        sim_jitter_near_unit(*game, world.seat, 0, 0, 0, builder, state, world.hooks) == &pair[0]
    );
    uint32_t half_preview = 1;
    oa::base::game_math::random_bounded(half_preview, 2);
    oa::base::game_math::random_bounded(half_preview, 2);
    OA_CHECK(state == half_preview);
}

void abort_definition() {
    KingdomsUnit unit = living();
    unit.motion = 1;
    OA_CHECK(sim_unit_matches_build_class(&unit, 2, {}));
}

void abort_repair_limit() {
    RepairSample sample(collect_cases[0]);
    sample.list.limit = 40;
    sim_collect_repair_target(sample.collector, 4, sample.world.hooks);
}

void abort_repair_storage() {
    RepairSample sample(collect_cases[0]);
    sample.list.end = 48;
    sample.list.limit = 52;
    sim_collect_repair_target(sample.collector, 4, sample.world.hooks);
}

} // namespace

int main() {
    static KingdomsGame match{};
    game = &match;
    check_classes();
    check_gate();
    check_slots();
    check_squad_init();
    check_react_cases();
    check_jitter_cases();
    check_sums();
    check_collect();
    check_activate();
    check_jitter();
    check_score_bounds();
    check_commander();
    check_commander_keeps_orders();
    check_react();
    check_walk();
    oa::test::expect_abort("invalid index: squad_slot\n", abort_high_slot);
    oa::test::expect_abort("null squad_slot\n", abort_null_slot);
    oa::test::expect_not_implemented("unit_definition", abort_definition);
    oa::test::expect_abort("invalid iterator: squad_units\n", abort_past_end);
    oa::test::expect_abort("list full: repair_targets\n", abort_repair_limit);
    oa::test::expect_abort("list full: repair_targets\n", abort_repair_storage);
    oa::test::expect_abort("list full: pull_back\n", abort_pull_back);
    return oa::test::check_exit_status();
}
