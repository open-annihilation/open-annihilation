// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Resolving a command into an order.
//
// Two blocks of cases come first. Each case holds the memory a routine of the
// game was given, what it answered and every call it made to another routine,
// as the game computed them. The tests below build the engine's records from
// a case, run the engine's routine, and compare the result and the calls.
//
// The plain-unit searches, plot, feature and build checks run directly.
// The repair and load hooks replay the recorded answers and check both units.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <span>

using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::orders::feature_flight_mark;
using oa::kingdoms::sim::orders::feature_low_byte_mark;
using oa::kingdoms::sim::orders::feature_wide_mark;
using oa::kingdoms::sim::orders::IssueTables;
using oa::kingdoms::sim::orders::OrderCommandHooks;
using oa::kingdoms::sim::orders::OrderCommandWorld;
using oa::kingdoms::sim::orders::OrderPoint;
using oa::kingdoms::sim::orders::order_command_allowed_without_target;
using oa::kingdoms::sim::orders::selection_has_reclaim_or_animate;
using oa::kingdoms::sim::orders::selection_has_weapon;
using oa::kingdoms::sim::orders::selection_is_single_transport;
using oa::kingdoms::sim::orders::sim_resolve_order_command;

namespace {

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/orders/tests/cases/order_commands_test.txt"};

enum AllowedBuffer : int8_t { allowed_game, allowed_command_object, allowed_command_inner, allowed_units, allowed_defs };

struct AllowedCase {
    const char* name{};
    uint32_t command{};
    uint8_t game_local_seat{};
    uint8_t game_periodic_seat{};
    oa::test::Ref game_unit_array_begin{};
    oa::test::Ref game_unit_array_end{};
    uint32_t game_command_flags{};
    int32_t game_map_tiles_x{};
    int32_t game_map_tiles_y{};
    int32_t game_feature_def_count{};
    oa::test::Ref game_feature_defs{};
    oa::test::Ref game_sight_grid{};
    uint8_t game_sea_level{};
    oa::test::Ref game_seat0_units_begin{};
    oa::test::Ref game_seat0_units_end{};
    oa::test::Ref game_seat3_units_begin{};
    oa::test::Ref game_seat3_units_end{};
    oa::test::Ref command_object_inner{};
    uint8_t command_inner_plain{};
    uint32_t units_u1_motion{};
    oa::test::Ref units_u1_weapon0{};
    oa::test::Ref units_u1_weapon1{};
    oa::test::Ref units_u1_weapon2{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    /// Bit pattern.
    uint32_t units_u1_mana_current{};
    /// Bit pattern.
    uint32_t units_u1_build_remaining{};
    uint8_t units_u1_activity{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_type_index{};
    uint32_t units_u2_motion{};
    int32_t units_u2_pos_y{};
    oa::test::Ref units_u2_carrier{};
    oa::test::Ref units_u2_def{};
    oa::test::Ref units_u2_seat{};
    uint8_t units_u2_seat_byte{};
    uint32_t units_u2_occupy_follow{};
    /// Bit pattern.
    uint32_t units_u2_build_remaining{};
    int16_t units_u2_health{};
    uint8_t units_u2_activity{};
    uint32_t units_u2_flags{};
    oa::test::Ref units_u3_def{};
    uint32_t units_u3_flags{};
    oa::test::Ref units_u4_def{};
    uint32_t units_u4_flags{};
    oa::test::Ref units_u5_def{};
    uint32_t units_u5_flags{};
    oa::test::Ref units_u6_def{};
    uint32_t units_u6_flags{};
    oa::test::Ref defs_d1_no_target{};
    uint32_t defs_d1_build_list_a{};
    uint32_t defs_d1_build_list_b{};
    int32_t defs_d1_extent{};
    int16_t defs_d1_max_water_depth{};
    int16_t defs_d1_min_water_depth{};
    uint32_t defs_d1_max_damage{};
    uint16_t defs_d1_transport_size{};
    uint16_t defs_d1_transport_capacity{};
    uint16_t defs_d1_transport_size_capacity{};
    uint16_t defs_d1_transported_size{};
    uint32_t defs_d1_trait{};
    uint32_t defs_d1_cap{};
    uint32_t defs_d1_special{};
    oa::test::Ref defs_d2_no_target{};
    uint32_t defs_d2_build_list_a{};
    uint32_t defs_d2_build_list_b{};
    int32_t defs_d2_extent{};
    int16_t defs_d2_max_water_depth{};
    int16_t defs_d2_min_water_depth{};
    uint32_t defs_d2_max_damage{};
    uint16_t defs_d2_transport_size{};
    uint16_t defs_d2_transport_capacity{};
    uint16_t defs_d2_transport_size_capacity{};
    uint16_t defs_d2_transported_size{};
    uint32_t defs_d2_trait{};
    uint32_t defs_d2_cap{};
    uint32_t defs_d2_special{};
    uint32_t defs_d3_cap{};
    uint32_t defs_d4_cap{};
    uint32_t defs_d5_cap{};
    oa::test::Ref game_pointer{};
    oa::test::Ref object_pointer{};
    int32_t result{};
    /// Index into allowed_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AllowedCalled : uint8_t { allowed_calls_plain_attack, allowed_calls_plain_reclaim, allowed_calls_plain_load };
using AllowedCall = oa::test::Call<AllowedCalled, 1>;

inline const auto& allowed_cases = reference_file.cases<AllowedCase, 5>("allowed");
inline const auto& allowed_calls = reference_file.calls<AllowedCalled, 1, 6>("allowed");

// clang-format on

// clang-format off
enum ResolveBuffer : int8_t { resolve_game, resolve_command_object, resolve_command_inner, resolve_units, resolve_defs, resolve_players, resolve_weapons, resolve_behaviors, resolve_behavior_table, resolve_point, resolve_sight, resolve_type_bits, resolve_plots, resolve_feature_defs };

struct ResolveCase {
    const char* name{};
    uint32_t command{};
    oa::test::Ref unit{};
    oa::test::Ref target{};
    oa::test::Ref point_arg{};
    uint8_t game_local_seat{};
    uint8_t game_periodic_seat{};
    oa::test::Ref game_unit_array_begin{};
    oa::test::Ref game_unit_array_end{};
    uint32_t game_command_flags{};
    int32_t game_map_tiles_x{};
    int32_t game_map_tiles_y{};
    int32_t game_feature_def_count{};
    oa::test::Ref game_feature_defs{};
    oa::test::Ref game_sight_grid{};
    uint8_t game_sea_level{};
    oa::test::Ref game_seat0_units_begin{};
    oa::test::Ref game_seat0_units_end{};
    oa::test::Ref game_seat3_units_begin{};
    oa::test::Ref game_seat3_units_end{};
    oa::test::Ref command_object_inner{};
    uint8_t command_inner_plain{};
    uint32_t units_u1_motion{};
    oa::test::Ref units_u1_weapon0{};
    oa::test::Ref units_u1_weapon1{};
    oa::test::Ref units_u1_weapon2{};
    oa::test::Ref units_u1_def{};
    oa::test::Ref units_u1_seat{};
    /// Bit pattern.
    uint32_t units_u1_mana_current{};
    /// Bit pattern.
    uint32_t units_u1_build_remaining{};
    uint8_t units_u1_activity{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_type_index{};
    uint32_t units_u2_motion{};
    int32_t units_u2_pos_y{};
    oa::test::Ref units_u2_carrier{};
    oa::test::Ref units_u2_def{};
    oa::test::Ref units_u2_seat{};
    uint8_t units_u2_seat_byte{};
    uint32_t units_u2_occupy_follow{};
    /// Bit pattern.
    uint32_t units_u2_build_remaining{};
    int16_t units_u2_health{};
    uint8_t units_u2_activity{};
    uint32_t units_u2_flags{};
    oa::test::Ref units_u3_def{};
    uint32_t units_u3_flags{};
    oa::test::Ref units_u4_def{};
    uint32_t units_u4_flags{};
    oa::test::Ref units_u5_def{};
    uint32_t units_u5_flags{};
    oa::test::Ref units_u6_def{};
    uint32_t units_u6_flags{};
    oa::test::Ref defs_d1_no_target{};
    uint32_t defs_d1_build_list_a{};
    uint32_t defs_d1_build_list_b{};
    int32_t defs_d1_extent{};
    int16_t defs_d1_max_water_depth{};
    int16_t defs_d1_min_water_depth{};
    uint32_t defs_d1_max_damage{};
    uint16_t defs_d1_transport_size{};
    uint16_t defs_d1_transport_capacity{};
    uint16_t defs_d1_transport_size_capacity{};
    uint16_t defs_d1_transported_size{};
    uint32_t defs_d1_trait{};
    uint32_t defs_d1_cap{};
    uint32_t defs_d1_special{};
    oa::test::Ref defs_d2_no_target{};
    uint32_t defs_d2_build_list_a{};
    uint32_t defs_d2_build_list_b{};
    int32_t defs_d2_extent{};
    int16_t defs_d2_max_water_depth{};
    int16_t defs_d2_min_water_depth{};
    uint32_t defs_d2_max_damage{};
    uint16_t defs_d2_transport_size{};
    uint16_t defs_d2_transport_capacity{};
    uint16_t defs_d2_transport_size_capacity{};
    uint16_t defs_d2_transported_size{};
    uint32_t defs_d2_trait{};
    uint32_t defs_d2_cap{};
    uint32_t defs_d2_special{};
    uint32_t defs_d3_cap{};
    uint32_t defs_d4_cap{};
    uint32_t defs_d5_cap{};
    uint32_t players_p1_occupied{};
    uint32_t players_p1_los_pitch{};
    uint32_t players_p1_los_rows{};
    uint8_t players_p1_units_live{};
    uint8_t players_p1_status{};
    uint8_t players_p1_index{};
    uint32_t players_p2_occupied{};
    uint32_t players_p2_los_pitch{};
    uint32_t players_p2_los_rows{};
    uint8_t players_p2_units_live{};
    uint8_t players_p2_status{};
    uint8_t players_p2_index{};
    uint8_t players_p1_allied[11]{};
    uint8_t players_p2_allied[11]{};
    oa::test::Ref weapons_w1_behavior{};
    uint32_t weapons_w1_flags{};
    /// Bit pattern.
    uint32_t weapons_w1_mana_per_shot{};
    oa::test::Ref weapons_w2_behavior{};
    uint32_t weapons_w2_flags{};
    /// Bit pattern.
    uint32_t weapons_w2_mana_per_shot{};
    oa::test::Ref weapons_w3_behavior{};
    uint32_t weapons_w3_flags{};
    /// Bit pattern.
    uint32_t weapons_w3_mana_per_shot{};
    oa::test::Ref behaviors_b0_table{};
    oa::test::Ref behaviors_b1_table{};
    oa::test::Ref behaviors_b2_table{};
    oa::test::Ref behaviors_b3_table{};
    uint32_t behavior_table_ground{};
    uint32_t behavior_table_stone{};
    uint32_t behavior_table_freeze{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    uint16_t sight_words[64]{};
    uint32_t type_bits_words[16]{};
    uint16_t plots_c0_feature{};
    uint8_t plots_c0_back_z{};
    uint8_t plots_c0_back_x{};
    uint16_t plots_c0_marks{};
    uint16_t plots_c1_feature{};
    uint8_t plots_c1_back_z{};
    uint8_t plots_c1_back_x{};
    uint16_t plots_c1_marks{};
    uint16_t plots_c2_feature{};
    uint8_t plots_c2_back_z{};
    uint8_t plots_c2_back_x{};
    uint16_t plots_c2_marks{};
    uint16_t plots_c3_feature{};
    uint8_t plots_c3_back_z{};
    uint8_t plots_c3_back_x{};
    uint16_t plots_c3_marks{};
    uint16_t plots_c4_feature{};
    uint8_t plots_c4_back_z{};
    uint8_t plots_c4_back_x{};
    uint16_t plots_c4_marks{};
    uint16_t plots_c5_feature{};
    uint8_t plots_c5_back_z{};
    uint8_t plots_c5_back_x{};
    uint16_t plots_c5_marks{};
    uint16_t plots_c6_feature{};
    uint8_t plots_c6_back_z{};
    uint8_t plots_c6_back_x{};
    uint16_t plots_c6_marks{};
    uint16_t plots_c7_feature{};
    uint8_t plots_c7_back_z{};
    uint8_t plots_c7_back_x{};
    uint16_t plots_c7_marks{};
    uint32_t feature_defs_f0_flags{};
    uint32_t feature_defs_f1_flags{};
    uint32_t feature_defs_f2_flags{};
    uint32_t feature_defs_f3_flags{};
    uint32_t feature_defs_f4_flags{};
    uint32_t feature_defs_f5_flags{};
    uint32_t feature_defs_f6_flags{};
    uint32_t feature_defs_f7_flags{};
    oa::test::Ref game_pointer{};
    oa::test::Ref object_pointer{};
    uint16_t mana_load{};
    uint32_t mana_offset{};
    uint16_t mana_return{};
    uint8_t mana_return_tail{};
    int32_t result{};
    /// Index into resolve_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ResolveCalled : uint8_t { resolve_calls_plain_attack, resolve_calls_plain_reclaim, resolve_calls_plain_load, resolve_calls_feature_under, resolve_calls_feature_resurrect, resolve_calls_feature_animate, resolve_calls_feature_reclaim, resolve_calls_weapon_choice, resolve_calls_behavior_ground, resolve_calls_behavior_stone, resolve_calls_behavior_freeze, resolve_calls_weapon_accepts, resolve_calls_reach_point, resolve_calls_reach_point_again, resolve_calls_reach_target, resolve_calls_reach_target_last, resolve_calls_can_repair, resolve_calls_can_continue_build, resolve_calls_can_load };
using ResolveCall = oa::test::Call<ResolveCalled, 3>;

inline const auto& resolve_cases = reference_file.cases<ResolveCase, 57>("resolve");
inline const auto& resolve_calls = reference_file.calls<ResolveCalled, 3, 97>("resolve");

// clang-format on

// Where unit 0 of a case sits in the game's unit space. Any value does: the
// unit ranges of the seats are offsets from it.
constexpr uint32_t unit_base = 4096u;
constexpr uint32_t unit_count = 8u;
constexpr uint32_t definition_count = 6u;
constexpr uint32_t player_count = 3u;
constexpr uint32_t weapon_count = 4u;
constexpr uint32_t feature_count = 8u;
constexpr uint32_t plot_count = 64u;
constexpr uint32_t sight_count = 64u;
constexpr uint32_t type_word_count = 16u;
constexpr int64_t plot_bytes = sizeof(MapPlot);

float as_float(uint32_t bits) {
    float value = 0.f;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

template <typename Ref>
uint32_t index_of(const Ref& ref, uint32_t stride) {
    return ref.buffer < 0 ? 0u : static_cast<uint32_t>(ref.offset / stride);
}

template <typename Ref>
uint32_t address_of(const Ref& ref) {
    return ref.buffer < 0 ? 0u : unit_base + static_cast<uint32_t>(ref.offset);
}

/// The engine's records for one case.
struct Sandbox {
    KingdomsGame game{};
    KingdomsUnit units[unit_count]{};
    KingdomsUnitDef defs[definition_count]{};
    KingdomsPlayer players[player_count]{};
    KingdomsWeapon weapons[weapon_count]{};
    KingdomsFeature feature_defs[feature_count]{};
    MapPlot plots[plot_count]{};
    uint16_t sight[sight_count]{};
    uint32_t type_bits[type_word_count]{};
    OrderPoint point{};
    OrderCommandWorld world{};
    OrderCommandHooks hooks{};
};

template <typename Case>
void fill_unit_one(KingdomsUnit& unit, const Case& c) {
    unit.motion = c.units_u1_motion;
    unit.weapons[0].weapon = index_of(c.units_u1_weapon0, sizeof(KingdomsWeapon));
    unit.weapons[1].weapon = index_of(c.units_u1_weapon1, sizeof(KingdomsWeapon));
    unit.weapons[2].weapon = index_of(c.units_u1_weapon2, sizeof(KingdomsWeapon));
    unit.def = index_of(c.units_u1_def, sizeof(KingdomsUnitDef));
    unit.seat = index_of(c.units_u1_seat, sizeof(KingdomsPlayer));
    unit.mana_current = as_float(c.units_u1_mana_current);
    unit.build_remaining = as_float(c.units_u1_build_remaining);
    unit.activity = c.units_u1_activity;
    unit.flags = c.units_u1_flags;
}

template <typename Case>
void fill_unit_two(KingdomsUnit& unit, const Case& c) {
    unit.type_index = c.units_u2_type_index;
    unit.motion = c.units_u2_motion;
    unit.pos_y = c.units_u2_pos_y;
    unit.carrier = address_of(c.units_u2_carrier);
    unit.def = index_of(c.units_u2_def, sizeof(KingdomsUnitDef));
    unit.seat = index_of(c.units_u2_seat, sizeof(KingdomsPlayer));
    unit.seat_byte = c.units_u2_seat_byte;
    unit.occupy_follow = c.units_u2_occupy_follow;
    unit.build_remaining = as_float(c.units_u2_build_remaining);
    unit.health = c.units_u2_health;
    unit.activity = c.units_u2_activity;
    unit.flags = c.units_u2_flags;
}

template <typename Case>
void fill_definition(KingdomsUnitDef& def, const Case& c, int which) {
    const bool one = which == 1;
    def.no_target = (one ? c.defs_d1_no_target.buffer : c.defs_d2_no_target.buffer) < 0 ? 0u : 1u;
    def.build_list_a = one ? c.defs_d1_build_list_a : c.defs_d2_build_list_a;
    def.build_list_b = one ? c.defs_d1_build_list_b : c.defs_d2_build_list_b;
    def.extent_or_model = one ? c.defs_d1_extent : c.defs_d2_extent;
    def.max_water_depth = one ? c.defs_d1_max_water_depth : c.defs_d2_max_water_depth;
    def.min_water_depth = one ? c.defs_d1_min_water_depth : c.defs_d2_min_water_depth;
    def.max_damage = one ? c.defs_d1_max_damage : c.defs_d2_max_damage;
    def.transport_size = one ? c.defs_d1_transport_size : c.defs_d2_transport_size;
    def.transport_capacity = one ? c.defs_d1_transport_capacity : c.defs_d2_transport_capacity;
    def.transport_size_capacity =
        one ? c.defs_d1_transport_size_capacity : c.defs_d2_transport_size_capacity;
    def.transported_size = one ? c.defs_d1_transported_size : c.defs_d2_transported_size;
    def.trait_flags = one ? c.defs_d1_trait : c.defs_d2_trait;
    def.capability_flags = one ? c.defs_d1_cap : c.defs_d2_cap;
    def.special_flags = one ? c.defs_d1_special : c.defs_d2_special;
}

/// What both routines read: the match, the units, the definitions, the plain byte.
template <typename Case>
void fill_common(Sandbox& s, const Case& c) {
    s.game.local_seat = c.game_local_seat;
    s.game.periodic_seat = c.game_periodic_seat;
    s.game.unit_array_begin = address_of(c.game_unit_array_begin);
    s.game.unit_array_end = address_of(c.game_unit_array_end);
    s.game.command_flags = c.game_command_flags;
    s.game.map_tiles_x = c.game_map_tiles_x;
    s.game.map_tiles_y = c.game_map_tiles_y;
    s.game.feature_def_count = c.game_feature_def_count;
    s.game.sea_level = c.game_sea_level;
    s.game.players[0].units_begin = address_of(c.game_seat0_units_begin);
    s.game.players[0].units_end = address_of(c.game_seat0_units_end);
    s.game.players[3].units_begin = address_of(c.game_seat3_units_begin);
    s.game.players[3].units_end = address_of(c.game_seat3_units_end);
    fill_unit_one(s.units[1], c);
    fill_unit_two(s.units[2], c);
    s.units[3].flags = c.units_u3_flags;
    s.units[4].def = index_of(c.units_u4_def, sizeof(KingdomsUnitDef));
    s.units[4].flags = c.units_u4_flags;
    s.units[5].def = index_of(c.units_u5_def, sizeof(KingdomsUnitDef));
    s.units[5].flags = c.units_u5_flags;
    s.units[6].def = index_of(c.units_u6_def, sizeof(KingdomsUnitDef));
    s.units[6].flags = c.units_u6_flags;
    fill_definition(s.defs[1], c, 1);
    fill_definition(s.defs[2], c, 2);
    s.defs[3].capability_flags = c.defs_d3_cap;
    s.defs[4].capability_flags = c.defs_d4_cap;
    s.defs[5].capability_flags = c.defs_d5_cap;
    s.world.plain_command_byte = c.command_inner_plain;
    s.world.tables.units = s.units;
    s.world.tables.unit_count = unit_count;
    s.world.tables.definitions = s.defs;
    s.world.tables.definition_count = definition_count;
}

void set_plot(MapPlot& plot, uint16_t feature, uint8_t back_z, uint8_t back_x, uint16_t marks) {
    plot.feature = feature;
    plot.back_z = back_z;
    plot.back_x = back_x;
    plot.marks = marks;
}

void set_weapon(KingdomsWeapon& weapon, uint32_t flags, uint32_t mana_bits) {
    weapon.behavior = 1;
    weapon.flags = flags;
    weapon.mana_per_shot = as_float(mana_bits);
}

void set_player(
    KingdomsPlayer& player,
    uint32_t occupied,
    uint32_t pitch,
    uint32_t rows,
    uint8_t live,
    uint8_t status,
    uint8_t index,
    const uint8_t (&allied)[11]
) {
    player.occupied = occupied;
    player.los_pitch = pitch;
    player.los_rows = rows;
    player.units_live = live;
    player.status = status;
    player.index = index;
    std::memcpy(player.allied, allied, sizeof allied);
}

void fill_resolve(Sandbox& s, const ResolveCase& c) {
    fill_common(s, c);
    set_player(
        s.players[1],
        c.players_p1_occupied,
        c.players_p1_los_pitch,
        c.players_p1_los_rows,
        c.players_p1_units_live,
        c.players_p1_status,
        c.players_p1_index,
        c.players_p1_allied
    );
    set_player(
        s.players[2],
        c.players_p2_occupied,
        c.players_p2_los_pitch,
        c.players_p2_los_rows,
        c.players_p2_units_live,
        c.players_p2_status,
        c.players_p2_index,
        c.players_p2_allied
    );
    set_weapon(s.weapons[1], c.weapons_w1_flags, c.weapons_w1_mana_per_shot);
    set_weapon(s.weapons[2], c.weapons_w2_flags, c.weapons_w2_mana_per_shot);
    set_weapon(s.weapons[3], c.weapons_w3_flags, c.weapons_w3_mana_per_shot);
    set_plot(
        s.plots[0], c.plots_c0_feature, c.plots_c0_back_z, c.plots_c0_back_x, c.plots_c0_marks
    );
    set_plot(
        s.plots[1], c.plots_c1_feature, c.plots_c1_back_z, c.plots_c1_back_x, c.plots_c1_marks
    );
    set_plot(
        s.plots[2], c.plots_c2_feature, c.plots_c2_back_z, c.plots_c2_back_x, c.plots_c2_marks
    );
    set_plot(
        s.plots[3], c.plots_c3_feature, c.plots_c3_back_z, c.plots_c3_back_x, c.plots_c3_marks
    );
    set_plot(
        s.plots[4], c.plots_c4_feature, c.plots_c4_back_z, c.plots_c4_back_x, c.plots_c4_marks
    );
    set_plot(
        s.plots[5], c.plots_c5_feature, c.plots_c5_back_z, c.plots_c5_back_x, c.plots_c5_marks
    );
    set_plot(
        s.plots[6], c.plots_c6_feature, c.plots_c6_back_z, c.plots_c6_back_x, c.plots_c6_marks
    );
    set_plot(
        s.plots[7], c.plots_c7_feature, c.plots_c7_back_z, c.plots_c7_back_x, c.plots_c7_marks
    );
    s.feature_defs[0].flags = c.feature_defs_f0_flags;
    s.feature_defs[1].flags = c.feature_defs_f1_flags;
    s.feature_defs[2].flags = c.feature_defs_f2_flags;
    s.feature_defs[3].flags = c.feature_defs_f3_flags;
    s.feature_defs[4].flags = c.feature_defs_f4_flags;
    s.feature_defs[5].flags = c.feature_defs_f5_flags;
    s.feature_defs[6].flags = c.feature_defs_f6_flags;
    s.feature_defs[7].flags = c.feature_defs_f7_flags;
    for (uint32_t i = 0; i < sight_count; ++i)
        s.sight[i] = c.sight_words[i];
    for (uint32_t i = 0; i < type_word_count; ++i)
        s.type_bits[i] = c.type_bits_words[i];
    s.point.x = c.point_x;
    s.point.y = c.point_y;
    s.point.z = c.point_z;
    s.world.sight_words = s.sight;
    s.world.sight_word_count = sight_count;
    s.world.feature_defs = s.feature_defs;
    s.world.feature_def_limit = feature_count;
    s.world.plots = std::span<const MapPlot>(s.plots, plot_count);
    s.world.players = s.players;
    s.world.player_count = player_count;
    s.world.weapons = s.weapons;
    s.world.weapon_count = weapon_count;
}

// ---- the combat calls and table lookups the engine leaves to hooks ----------------------------------

/// A call the engine made to a hook, in the form a case lists it.
struct Seen {
    ResolveCalled called{};
    uint8_t argument_count{};
    oa::test::Ref arguments[3]{};
};

constexpr uint32_t seen_limit = 32;

struct Replay {
    Sandbox* sandbox = nullptr;
    const ResolveCase* current = nullptr;
    uint32_t cursor[resolve_calls_can_load + 1]{};
    Seen seen[seen_limit]{};
    uint32_t seen_count = 0;
    bool unexpected = false;
};

bool hooked(ResolveCalled called) {
    switch (called) {
    case resolve_calls_can_repair:
    case resolve_calls_can_load:
    case resolve_calls_weapon_choice:
    case resolve_calls_behavior_ground:
    case resolve_calls_behavior_stone:
    case resolve_calls_behavior_freeze:
    case resolve_calls_weapon_accepts:
    case resolve_calls_reach_point:
    case resolve_calls_reach_point_again:
    case resolve_calls_reach_target:
    case resolve_calls_reach_target_last:
        return true;
    default:
        return false;
    }
}

oa::test::Ref unit_ref(void* context, const KingdomsUnit& unit) {
    auto* replay = static_cast<Replay*>(context);
    return {resolve_units, (&unit - replay->sandbox->units) * static_cast<int64_t>(sizeof unit)};
}

oa::test::Ref number_ref(int64_t value) {
    return {-1, value};
}

/// The next listed call of this kind that the engine has not yet matched, which gives the answer.
const ResolveCall* answer_for(void* context, ResolveCalled called, Seen*& slot) {
    auto* replay = static_cast<Replay*>(context);
    if (replay->seen_count >= seen_limit) {
        replay->unexpected = true;
        return nullptr;
    }
    slot = &replay->seen[replay->seen_count++];
    slot->called = called;
    const ResolveCase& c = *replay->current;
    uint32_t& at = replay->cursor[called];
    while (at < c.call_count) {
        const ResolveCall& call = resolve_calls[c.first_call + at];
        ++at;
        if (call.called == called)
            return &call;
    }
    replay->unexpected = true;
    return nullptr;
}

uint32_t listed_value(const ResolveCall* call) {
    return call == nullptr ? 0u : static_cast<uint32_t>(call->result.offset);
}

uint32_t selected_weapon(void* context, const KingdomsUnit& unit) {
    Seen* seen = nullptr;
    const ResolveCall* call = answer_for(context, resolve_calls_weapon_choice, seen);
    if (seen != nullptr) {
        seen->argument_count = 1;
        seen->arguments[0] = unit_ref(context, unit);
    }
    return listed_value(call);
}

uint8_t behavior_answer(void* context, ResolveCalled called, const KingdomsWeapon& weapon) {
    auto* replay = static_cast<Replay*>(context);
    Seen* seen = nullptr;
    const ResolveCall* call = answer_for(context, called, seen);
    if (seen != nullptr) {
        const uint32_t slot = static_cast<uint32_t>(&weapon - replay->sandbox->weapons);
        seen->argument_count = 1;
        seen->arguments[0] = {resolve_behaviors, static_cast<int64_t>(slot) * 16};
    }
    return static_cast<uint8_t>(listed_value(call));
}

uint8_t behavior_ground(void* context, const KingdomsWeapon& weapon) {
    return behavior_answer(context, resolve_calls_behavior_ground, weapon);
}

uint8_t behavior_stone(void* context, const KingdomsWeapon& weapon) {
    return behavior_answer(context, resolve_calls_behavior_stone, weapon);
}

uint8_t behavior_freeze(void* context, const KingdomsWeapon& weapon) {
    return behavior_answer(context, resolve_calls_behavior_freeze, weapon);
}

int32_t weapon_accepts(void* context, const KingdomsWeapon& weapon, const KingdomsUnit& target) {
    auto* replay = static_cast<Replay*>(context);
    Seen* seen = nullptr;
    const ResolveCall* call = answer_for(context, resolve_calls_weapon_accepts, seen);
    if (seen != nullptr) {
        const int64_t slot = &weapon - replay->sandbox->weapons;
        seen->argument_count = 2;
        seen->arguments[0] = {resolve_weapons, slot * static_cast<int64_t>(sizeof weapon)};
        seen->arguments[1] = unit_ref(context, target);
    }
    return static_cast<int32_t>(listed_value(call));
}

/// The weapon's own mana cost, as the call the game's routine makes reads it.
double special_mana_cost(void*, const KingdomsWeapon& weapon, const KingdomsUnit&) {
    return weapon.mana_per_shot;
}

int32_t reach_point_call(
    void* context,
    ResolveCalled called,
    const KingdomsUnit& unit,
    const OrderPoint* point,
    uint32_t index
) {
    auto* replay = static_cast<Replay*>(context);
    Seen* seen = nullptr;
    const ResolveCall* call = answer_for(context, called, seen);
    if (seen != nullptr) {
        seen->argument_count = 3;
        seen->arguments[0] = unit_ref(context, unit);
        seen->arguments[1] =
            point == &replay->sandbox->point ? oa::test::Ref{resolve_point, 0} : number_ref(-1);
        seen->arguments[2] = number_ref(index);
    }
    return static_cast<int32_t>(listed_value(call));
}

int32_t
reach_point(void* context, const KingdomsUnit& unit, const OrderPoint* point, uint32_t index) {
    return reach_point_call(context, resolve_calls_reach_point, unit, point, index);
}

int32_t reach_point_again(
    void* context, const KingdomsUnit& unit, const OrderPoint* point, uint32_t index
) {
    return reach_point_call(context, resolve_calls_reach_point_again, unit, point, index);
}

int32_t reach_target_call(
    void* context,
    ResolveCalled called,
    const KingdomsUnit& unit,
    const KingdomsUnit& target,
    uint32_t index
) {
    Seen* seen = nullptr;
    const ResolveCall* call = answer_for(context, called, seen);
    if (seen != nullptr) {
        seen->argument_count = 3;
        seen->arguments[0] = unit_ref(context, unit);
        seen->arguments[1] = unit_ref(context, target);
        seen->arguments[2] = number_ref(index);
    }
    return static_cast<int32_t>(listed_value(call));
}

int32_t
reach_target(void* context, const KingdomsUnit& unit, const KingdomsUnit& target, uint32_t index) {
    return reach_target_call(context, resolve_calls_reach_target, unit, target, index);
}

int32_t reach_target_last(
    void* context, const KingdomsUnit& unit, const KingdomsUnit& target, uint32_t index
) {
    return reach_target_call(context, resolve_calls_reach_target_last, unit, target, index);
}

std::span<const uint32_t> no_target_words(void* context, uint32_t stored) {
    auto* replay = static_cast<Replay*>(context);
    OA_CHECK(stored != 0);
    return std::span<const uint32_t>(replay->sandbox->type_bits, type_word_count);
}

std::span<const int16_t> build_ids(void*, uint32_t) {
    OA_CHECK(false); // no case gives the actor a limited build list
    return {};
}

template <ResolveCalled check_kind>
int32_t target_answer(void* context, const KingdomsUnit& actor, const KingdomsUnit& target) {
    Seen* seen = nullptr;
    const ResolveCall* call = answer_for(context, check_kind, seen);
    if (seen != nullptr) {
        seen->argument_count = 2;
        seen->arguments[0] = unit_ref(context, actor);
        seen->arguments[1] = unit_ref(context, target);
    }
    return static_cast<int32_t>(listed_value(call));
}

void bind(OrderCommandHooks& hooks) {
    hooks.selected_weapon = selected_weapon;
    hooks.behavior_ground = behavior_ground;
    hooks.behavior_stone = behavior_stone;
    hooks.behavior_freeze = behavior_freeze;
    hooks.weapon_accepts = weapon_accepts;
    hooks.special_mana_cost = special_mana_cost;
    hooks.reach_point = reach_point;
    hooks.reach_point_again = reach_point_again;
    hooks.reach_target = reach_target;
    hooks.reach_target_last = reach_target_last;
    hooks.no_target_words = no_target_words;
    hooks.build_ids = build_ids;
    hooks.can_repair = target_answer<resolve_calls_can_repair>;
    hooks.can_load = target_answer<resolve_calls_can_load>;
}

// ---- checking the answers the game's stubs gave against the engine's own routines ----------------------------

const MapPlot* plot_of(const Sandbox& s, const oa::test::Ref& ref) {
    if (ref.buffer < 0)
        return nullptr;
    return &s.plots[ref.offset / plot_bytes];
}

bool plot_is(const Sandbox& s, const MapPlot* plot, const oa::test::Ref& ref) {
    if (plot == nullptr)
        return ref.buffer < 0;
    return ref.buffer == resolve_plots && ref.offset == (plot - s.plots) * plot_bytes;
}

const KingdomsUnit& unit_in(const Sandbox& s, const oa::test::Ref& ref) {
    return s.units[ref.offset / sizeof(KingdomsUnit)];
}

const KingdomsUnitDef& definition_in(const Sandbox& s, const KingdomsUnit& unit) {
    return s.defs[unit.def];
}

const KingdomsPlayer& seat_in(const Sandbox& s, const KingdomsUnit& unit) {
    return s.players[unit.seat];
}

/// Whether the engine's routine for the called one gives the answer the case lists.
bool engine_agrees(const Sandbox& s, const ResolveCall& call) {
    const IssueTables& tables = s.world.tables;
    const int64_t listed = call.result.offset;
    switch (call.called) {
    case resolve_calls_plain_attack:
        return selection_has_weapon(s.game, tables) == listed;
    case resolve_calls_plain_reclaim:
        return selection_has_reclaim_or_animate(s.game, tables) == listed;
    case resolve_calls_plain_load:
        return selection_is_single_transport(
                   s.game, tables, static_cast<int32_t>(call.arguments[0].offset)
               ) == listed;
    case resolve_calls_feature_under:
        return plot_is(
            s,
            oa::kingdoms::sim::map::map_plot_cell_at_world(s.game, s.world.plots, s.point),
            call.result
        );
    case resolve_calls_feature_resurrect:
        return feature_flight_mark(
                   plot_of(s, call.arguments[0]), s.game, s.feature_defs, nullptr
               ) == listed;
    case resolve_calls_feature_animate:
        return feature_wide_mark(plot_of(s, call.arguments[0]), s.game, s.feature_defs, nullptr) ==
               listed;
    case resolve_calls_feature_reclaim:
        return feature_low_byte_mark(
                   plot_of(s, call.arguments[0]), s.game, s.feature_defs, nullptr
               ) == listed;
    case resolve_calls_can_continue_build: {
        const KingdomsUnit& actor = unit_in(s, call.arguments[0]);
        const KingdomsUnit& target = unit_in(s, call.arguments[1]);
        return oa::kingdoms::sim::orders::unfinished_build_target(
                   actor,
                   definition_in(s, actor),
                   seat_in(s, actor),
                   &target,
                   &seat_in(s, target),
                   std::span<const int16_t>()
               ) == listed;
    }
    default:
        return true;
    }
}

bool same_ref(const oa::test::Ref& a, const oa::test::Ref& b) {
    return a.buffer == b.buffer && a.offset == b.offset;
}

void check(bool ok, const char* name, const char* what) {
    if (!ok)
        std::printf("case '%s': %s\n", name, what);
    OA_CHECK(ok);
}

/// Checks each command with byte ranges and with the live match's slot ranges.
void run_resolve_case(const ResolveCase& c, bool seat_slots) {
    auto sandbox = std::make_unique<Sandbox>();
    fill_resolve(*sandbox, c);
    if (seat_slots) {
        auto& player = sandbox->game.players[sandbox->game.local_seat];
        const auto base = sandbox->game.unit_array_begin;
        constexpr uint32_t stride = sizeof(KingdomsUnit);
        player.units_begin = (player.units_begin - base) / stride;
        player.units_end = (player.units_end - base) / stride;
        sandbox->world.tables.seat_slots = true;
        sandbox->world.players = sandbox->players + 1;
        sandbox->world.player_count = player_count - 1;
        sandbox->world.first_player_ref = 1;
    }
    bind(sandbox->hooks);
    auto state = std::make_unique<Replay>();
    state->sandbox = sandbox.get();
    state->current = &c;
    sandbox->hooks.context = state.get();

    for (uint32_t i = 0; i < c.call_count; ++i) {
        const ResolveCall& call = resolve_calls[c.first_call + i];
        if (!hooked(call.called))
            check(
                engine_agrees(*sandbox, call), c.name, "the engine's routine answers differently"
            );
    }
    const KingdomsUnit* target =
        c.target.buffer < 0 ? nullptr : &sandbox->units[c.target.offset / sizeof(KingdomsUnit)];
    const OrderPoint* point = c.point_arg.buffer < 0 ? nullptr : &sandbox->point;
    const int32_t got = sim_resolve_order_command(
        c.command,
        sandbox->units[c.unit.offset / sizeof(KingdomsUnit)],
        target,
        point,
        sandbox->game,
        sandbox->world,
        sandbox->hooks
    );
    check(got == c.result, c.name, "the result differs");

    uint32_t matched = 0;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const ResolveCall& call = resolve_calls[c.first_call + i];
        if (!hooked(call.called))
            continue;
        if (matched >= state->seen_count) {
            check(false, c.name, "the engine made fewer calls");
            break;
        }
        const Seen& seen = state->seen[matched++];
        bool same = seen.called == call.called && seen.argument_count == call.argument_count;
        for (uint32_t k = 0; same && k < call.argument_count; ++k)
            same = same_ref(seen.arguments[k], call.arguments[k]);
        check(same, c.name, "a call differs from the game's");
    }
    check(matched == state->seen_count && !state->unexpected, c.name, "the engine made more calls");
}

void run_allowed_case(const AllowedCase& c) {
    auto sandbox = std::make_unique<Sandbox>();
    fill_common(*sandbox, c);
    const IssueTables& tables = sandbox->world.tables;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const AllowedCall& call = allowed_calls[c.first_call + i];
        const int64_t listed = call.result.offset;
        bool agrees = true;
        if (call.called == allowed_calls_plain_attack)
            agrees = selection_has_weapon(sandbox->game, tables) == listed;
        else if (call.called == allowed_calls_plain_reclaim)
            agrees = selection_has_reclaim_or_animate(sandbox->game, tables) == listed;
        else
            agrees = selection_is_single_transport(
                         sandbox->game, tables, static_cast<int32_t>(call.arguments[0].offset)
                     ) == listed;
        check(agrees, c.name, "the engine's search answers differently");
    }
    const int32_t got = order_command_allowed_without_target(
        c.command, sandbox->game, sandbox->world, sandbox->hooks
    );
    check(got == c.result, c.name, "the result differs");
}

const ResolveCase& case_named(const char* name) {
    for (const ResolveCase& c : resolve_cases) {
        if (std::strcmp(c.name, name) == 0)
            return c;
    }
    OA_CHECK(false);
    return resolve_cases[0];
}

/// Resolves the named case after `change` has altered what the engine was given.
template <typename Change>
int32_t resolve_changed(const char* name, bool give_target, bool give_point, Change change) {
    const ResolveCase& c = case_named(name);
    auto sandbox = std::make_unique<Sandbox>();
    fill_resolve(*sandbox, c);
    bind(sandbox->hooks);
    auto state = std::make_unique<Replay>();
    state->sandbox = sandbox.get();
    state->current = &c;
    sandbox->hooks.context = state.get();
    change(*sandbox);
    const KingdomsUnit* target = give_target ? &sandbox->units[2] : nullptr;
    const OrderPoint* point = give_point ? &sandbox->point : nullptr;
    return sim_resolve_order_command(
        c.command, sandbox->units[1], target, point, sandbox->game, sandbox->world, sandbox->hooks
    );
}

// An eligible cargo unit alone does not turn a move into a load.
void test_move_without_selection() {
    const int32_t result = resolve_changed("move loads", true, false, [](Sandbox& s) {
        s.game.players[0].units_end = unit_base + 936;
    });
    OA_CHECK(result == 14);
}

uint32_t choice_past_the_third_weapon(void*, const KingdomsUnit&) {
    return 3;
}

void test_impossible_states() {
    oa::test::expect_abort("impossible state: unit seat\n", [] {
        resolve_changed("move repairs an ally", true, false, [](Sandbox& s) {
            s.players[1].index = 11;
        });
    });
    oa::test::expect_abort("impossible state: unit definition\n", [] {
        resolve_changed("attack: dropped first weapon", false, true, [](Sandbox& s) {
            s.units[1].def = definition_count;
        });
    });
    oa::test::expect_not_implemented("unit pool", [] {
        resolve_changed("plain: carried unit is not own", true, false, [](Sandbox& s) {
            s.units[2].carrier = s.game.unit_array_end + sizeof(KingdomsUnit);
        });
    });
    oa::test::expect_abort("impossible state: no-target table\n", [] {
        resolve_changed("target: type table refuses", true, false, [](Sandbox& s) {
            s.units[2].type_index = type_word_count * 32;
        });
    });
    oa::test::expect_not_implemented("selected weapon", [] {
        resolve_changed("attack: dropped first weapon", false, true, [](Sandbox& s) {
            s.hooks.selected_weapon = nullptr;
        });
    });
    oa::test::expect_abort("impossible state: weapon slot\n", [] {
        resolve_changed("attack: dropped first weapon", false, true, [](Sandbox& s) {
            s.hooks.selected_weapon = choice_past_the_third_weapon;
        });
    });
    oa::test::expect_abort("impossible state: command point\n", [] {
        resolve_changed("reclaim a feature", true, false, [](Sandbox& s) {
            s.units[2].flags = 0x01000000u;
            s.units[2].def = 2;
            s.units[2].seat = 1;
        });
    });
    // The point at cell (1, 1) on an 8-wide grid is index 9: a grid that
    // ends at 9 words, or no grid at all, ends the program by name.
    oa::test::expect_abort("impossible state: sight grid\n", [] {
        resolve_changed("reclaim a feature", false, true, [](Sandbox& s) {
            s.point.x = 32 << 16;
            s.point.y = 0;
            s.point.z = 32 << 16;
            s.world.sight_word_count = 9;
        });
    });
    oa::test::expect_abort("impossible state: sight grid\n", [] {
        resolve_changed("reclaim a feature", false, true, [](Sandbox& s) {
            s.point.x = 32 << 16;
            s.point.y = 0;
            s.point.z = 32 << 16;
            s.world.sight_words = nullptr;
        });
    });
}
} // namespace

int main() {
    test_move_without_selection();
    for (const ResolveCase& c : resolve_cases) {
        run_resolve_case(c, false);
        run_resolve_case(c, true);
    }
    for (const AllowedCase& c : allowed_cases)
        run_allowed_case(c);
    test_impossible_states();
    return oa::test::check_exit_status();
}
