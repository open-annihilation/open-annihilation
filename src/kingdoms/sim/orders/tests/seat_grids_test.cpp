// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat grid setup and release, footprint grades, chain marks, and order sounds. The
// reference cases state what the game does with each input; the checks
// beside them state values that those cases do not carry.

#include "oa/kingdoms/sim/orders/seat_grids.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string_view>

using oa::kingdoms::oa_ref32;
using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::data::defs_movement::MovementClass;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::orders::FootprintGrade;
using oa::kingdoms::sim::orders::OrderSoundHooks;
using oa::kingdoms::sim::orders::SeatGridHooks;
using oa::kingdoms::sim::orders::map_grade_footprint_occupants;
using oa::kingdoms::sim::orders::sim_init_seat_grids;
using oa::kingdoms::sim::orders::sim_play_order_sound;

namespace {

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/orders/tests/cases/seat_grids_test.txt"};

// clang-format on

// clang-format off
enum PlayOrderSoundBuffer : int8_t { play_order_sound_units, play_order_sound_defs, play_order_sound_shell, play_order_sound_voice, play_order_sound_knobs };

struct PlayOrderSoundCase {
    const char* name{};
    oa::test::Ref unit{};
    int32_t command{};
    oa::test::Ref units_definition{};
    uint32_t defs_d0_sound_class{};
    uint32_t defs_d1_sound_class{};
    uint32_t defs_d2_sound_class{};
    oa::test::Ref shell_voice_block{};
    uint8_t voice_voice{};
    int32_t knobs_override{};
    /// Index into play_order_sound_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PlayOrderSoundCalled : uint8_t { play_order_sound_calls_play };
using PlayOrderSoundCall = oa::test::Call<PlayOrderSoundCalled, 4>;

inline const auto& play_order_sound_cases = reference_file.cases<PlayOrderSoundCase, 26>("play_order_sound");
inline const auto& play_order_sound_calls = reference_file.calls<PlayOrderSoundCalled, 4, 24>("play_order_sound");

// clang-format on

// clang-format off
enum GradeFootprintOccupantsBuffer : int8_t { grade_footprint_occupants_game, grade_footprint_occupants_def, grade_footprint_occupants_move, grade_footprint_occupants_plots, grade_footprint_occupants_features, grade_footprint_occupants_units, grade_footprint_occupants_odefs, grade_footprint_occupants_result, grade_footprint_occupants_nodes };

struct GradeFootprintOccupantsCase {
    const char* name{};
    oa::test::Ref def_pointer{};
    uint16_t excluded{};
    int32_t packed{};
    int32_t mode{};
    oa::test::Ref result_pointer{};
    oa::test::Ref game_units_begin{};
    oa::test::Ref game_units_end{};
    int32_t game_map_tiles_x{};
    int32_t game_map_tiles_y{};
    int32_t game_feature_def_count{};
    oa::test::Ref game_features{};
    uint8_t game_sea_level{};
    oa::test::Ref game_plots{};
    int16_t def_footprint_x{};
    int16_t def_footprint_z{};
    oa::test::Ref def_movement{};
    int16_t def_max_water_depth{};
    int16_t def_min_water_depth{};
    int16_t def_bad_max_water_depth{};
    int16_t def_bad_min_water_depth{};
    uint8_t def_max_slope{};
    uint8_t def_max_water_slope{};
    uint8_t def_bmcode{};
    uint8_t move_m0_bad_slope{};
    uint8_t move_m0_bad_water_slope{};
    uint8_t move_m1_bad_slope{};
    uint8_t move_m1_bad_water_slope{};
    uint16_t plots_c0_ground_unit{};
    uint8_t plots_c0_high{};
    uint8_t plots_c0_low{};
    uint16_t plots_c0_feature{};
    uint8_t plots_c0_back_z{};
    uint8_t plots_c0_back_x{};
    uint16_t plots_c0_marks{};
    uint16_t plots_c1_ground_unit{};
    uint8_t plots_c1_high{};
    uint8_t plots_c1_low{};
    uint16_t plots_c1_feature{};
    uint8_t plots_c1_back_z{};
    uint8_t plots_c1_back_x{};
    uint16_t plots_c1_marks{};
    uint16_t plots_c2_ground_unit{};
    uint8_t plots_c2_high{};
    uint8_t plots_c2_low{};
    uint16_t plots_c2_feature{};
    uint8_t plots_c2_back_z{};
    uint8_t plots_c2_back_x{};
    uint16_t plots_c2_marks{};
    uint16_t plots_c4_ground_unit{};
    uint8_t plots_c4_high{};
    uint8_t plots_c4_low{};
    uint16_t plots_c4_feature{};
    uint8_t plots_c4_back_z{};
    uint8_t plots_c4_back_x{};
    uint16_t plots_c4_marks{};
    uint16_t plots_c5_ground_unit{};
    uint8_t plots_c5_high{};
    uint8_t plots_c5_low{};
    uint16_t plots_c5_feature{};
    uint8_t plots_c5_back_z{};
    uint8_t plots_c5_back_x{};
    uint16_t plots_c5_marks{};
    uint16_t plots_c6_ground_unit{};
    uint8_t plots_c6_high{};
    uint8_t plots_c6_low{};
    uint16_t plots_c6_feature{};
    uint8_t plots_c6_back_z{};
    uint8_t plots_c6_back_x{};
    uint16_t plots_c6_marks{};
    uint16_t plots_c8_ground_unit{};
    uint8_t plots_c8_high{};
    uint8_t plots_c8_low{};
    uint16_t plots_c8_feature{};
    uint8_t plots_c8_back_z{};
    uint8_t plots_c8_back_x{};
    uint16_t plots_c8_marks{};
    uint16_t plots_c9_ground_unit{};
    uint8_t plots_c9_high{};
    uint8_t plots_c9_low{};
    uint16_t plots_c9_feature{};
    uint8_t plots_c9_back_z{};
    uint8_t plots_c9_back_x{};
    uint16_t plots_c9_marks{};
    uint16_t plots_c10_ground_unit{};
    uint8_t plots_c10_high{};
    uint8_t plots_c10_low{};
    uint16_t plots_c10_feature{};
    uint8_t plots_c10_back_z{};
    uint8_t plots_c10_back_x{};
    uint16_t plots_c10_marks{};
    uint32_t features_f0_flags{};
    uint32_t features_f1_flags{};
    uint32_t features_f2_flags{};
    uint16_t units_u0_slot_index{};
    oa::test::Ref units_u0_definition{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_slot_index{};
    oa::test::Ref units_u1_definition{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_slot_index{};
    oa::test::Ref units_u2_definition{};
    uint32_t units_u2_flags{};
    uint16_t units_u3_slot_index{};
    oa::test::Ref units_u3_definition{};
    uint32_t units_u3_flags{};
    uint32_t odefs_d0_capability_flags{};
    uint32_t odefs_d1_capability_flags{};
    int32_t result_grade_before{};
    oa::test::Ref result_head1{};
    oa::test::Ref result_nil1{};
    uint8_t result_duplicates1{};
    uint32_t result_count1{};
    oa::test::Ref result_head2{};
    oa::test::Ref result_nil2{};
    uint8_t result_duplicates2{};
    uint32_t result_count2{};
    uint8_t nodes_nil_black{};
    uint8_t nodes_nil_end{};
    oa::test::Ref nodes_head1_left{};
    oa::test::Ref nodes_head1_root{};
    oa::test::Ref nodes_head1_right{};
    oa::test::Ref nodes_head2_left{};
    oa::test::Ref nodes_head2_root{};
    oa::test::Ref nodes_head2_right{};
    oa::test::Ref nodes_pre1_left{};
    oa::test::Ref nodes_pre1_parent{};
    oa::test::Ref nodes_pre1_right{};
    uint16_t nodes_pre1_key{};
    uint8_t nodes_pre1_black{};
    oa::test::Ref nodes_pre2_left{};
    oa::test::Ref nodes_pre2_parent{};
    oa::test::Ref nodes_pre2_right{};
    uint16_t nodes_pre2_key{};
    uint8_t nodes_pre2_black{};
    int32_t result{};
    /// Index into grade_footprint_occupants_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into grade_footprint_occupants_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GradeFootprintOccupantsCalled : uint8_t { grade_footprint_occupants_calls_free, grade_footprint_occupants_calls_alloc };
using GradeFootprintOccupantsCall = oa::test::Call<GradeFootprintOccupantsCalled, 1>;

inline const auto& grade_footprint_occupants_cases = reference_file.cases<GradeFootprintOccupantsCase, 108>("grade_footprint_occupants");
inline const auto& grade_footprint_occupants_changes = reference_file.changes<623>("grade_footprint_occupants");
inline const auto& grade_footprint_occupants_calls = reference_file.calls<GradeFootprintOccupantsCalled, 1, 32>("grade_footprint_occupants");

// clang-format on

/// The byte a case's call left at `offset` of `buffer`, given the byte before it.
template <typename Row>
uint8_t byte_after(
    const Row* rows, uint32_t first, uint32_t count, int8_t buffer, uint32_t offset, uint8_t before
) {
    uint8_t value = before;
    for (uint32_t i = 0; i < count; ++i) {
        const Row& row = rows[first + i];
        if (row.buffer == buffer && row.offset == offset)
            value = row.value;
    }
    return value;
}

/// The index a reference names in an array whose elements are `stride` bytes.
/// A plain number zero names the first element, which stands for a null reference
/// where the case leaves it so.
template <typename Ref>
uint32_t element_of(const Ref& ref, int8_t buffer, std::size_t stride) {
    if (ref.buffer == -1) {
        OA_CHECK(ref.offset == 0);
        return 0;
    }
    OA_CHECK(ref.buffer == buffer);
    OA_CHECK(ref.offset % static_cast<int64_t>(stride) == 0);
    return static_cast<uint32_t>(ref.offset / static_cast<int64_t>(stride));
}

constexpr int k_alloc = 1;
constexpr int k_init = 2;
constexpr int k_fill = 3;
constexpr int k_free_squads = 4;
constexpr int k_release = 5;
constexpr int k_free_orders = 6;

struct Log {
    int n = 0;
    int kind[40]{};
    int64_t a[40]{};
};

Log* logp = nullptr;
KingdomsGame* log_game = nullptr;
bool picture_clears_token = false;

void remember(int kind, int64_t a) {
    OA_CHECK(logp->n < 40);
    if (logp->n >= 40)
        return;
    logp->kind[logp->n] = kind;
    logp->a[logp->n] = a;
    ++logp->n;
}

void on_alloc(void*, KingdomsPlayer& seat) {
    remember(k_alloc, seat.index);
}

oa_ref32 on_init(void*, KingdomsPlayer& seat) {
    remember(k_init, seat.index);
    return 44;
}

void on_fill(void*, uint8_t seat_index) {
    remember(k_fill, seat_index);
}

void on_free_squads(void*, KingdomsPlayer& seat) {
    remember(k_free_squads, &seat - log_game->players);
}

void on_release(void*, uint8_t seat_index) {
    remember(k_release, seat_index);
    if (picture_clears_token)
        log_game->players[0].squad_group = 0;
}

void on_free_orders(void*, oa_ref32 orders) {
    remember(k_free_orders, orders);
}

SeatGridHooks grid_hooks() {
    SeatGridHooks hooks{};
    hooks.alloc_squads = on_alloc;
    hooks.free_squads = on_free_squads;
    hooks.init_seat_orders = on_init;
    hooks.free_seat_orders = on_free_orders;
    hooks.fill_build_picture = on_fill;
    hooks.release_build_picture = on_release;
    return hooks;
}

KingdomsGame& fresh_game() {
    static KingdomsGame stored;
    stored = KingdomsGame{};
    return stored;
}

// clang-format off
enum SeatGridBuffer : int8_t { seat_grid_player, seat_grid_game, seat_grid_grid };

struct SeatGridCase {
    oa::test::Ref player_ref{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    uint8_t player_index{};
    uint32_t player_old_grid{};
    int32_t game_width{};
    int32_t game_height{};
    uint32_t game_tick{};
    oa::test::Ref game_ref{};
    /// Index into seat_grid_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into seat_grid_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SeatGridCalled : uint8_t { seat_grid_calls_release, seat_grid_calls_allocate, seat_grid_calls_squads, seat_grid_calls_orders, seat_grid_calls_picture };
using SeatGridCall = oa::test::Call<SeatGridCalled, 2>;

inline const auto& seat_grid_cases = reference_file.cases<SeatGridCase, 8>("seat_grid");
inline const auto& seat_grid_changes = reference_file.changes<391>("seat_grid");
inline const auto& seat_grid_calls = reference_file.calls<SeatGridCalled, 2, 39>("seat_grid");

// clang-format on

struct GridSetup {
    KingdomsPlayer* seat{};
    KingdomsPlayer expected{};
    std::array<uint8_t, 72> grid{};
    std::array<uint8_t, 72> cleared{};
    std::span<const SeatGridCall> calls;

    SeatGridCall take(SeatGridCalled kind) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }

    static void squads(void* data, KingdomsPlayer& player) {
        auto& self = *static_cast<GridSetup*>(data);
        const auto call = self.take(seat_grid_calls_squads);
        OA_CHECK(call.arguments[0].buffer == seat_grid_player);
        OA_CHECK(&player == self.seat);
        OA_CHECK(self.grid == self.cleared);
        auto before_orders = self.expected;
        before_orders.squad_group = 0xa5a5a5a5u;
        OA_CHECK(std::memcmp(&player, &before_orders, sizeof player) == 0);
    }

    static oa_ref32 orders(void* data, KingdomsPlayer& player) {
        auto& self = *static_cast<GridSetup*>(data);
        OA_CHECK(&player == self.seat);
        const auto allocation = self.take(seat_grid_calls_allocate);
        OA_CHECK(allocation.arguments[0].offset == 423);
        if (!allocation.result.offset)
            return 0;
        const auto call = self.take(seat_grid_calls_orders);
        OA_CHECK(call.arguments[0].offset == allocation.result.offset);
        OA_CHECK(call.arguments[1].buffer == seat_grid_player);
        return static_cast<oa_ref32>(call.result.offset);
    }

    static void picture(void* data, uint8_t index) {
        auto& self = *static_cast<GridSetup*>(data);
        const auto call = self.take(seat_grid_calls_picture);
        OA_CHECK(index == call.arguments[0].offset);
        OA_CHECK(self.seat->squad_group == self.expected.squad_group);
    }
};

void check_grid_setup() {
    for (const auto& c : seat_grid_cases) {
        KingdomsGame& game = fresh_game();
        game.map_tiles_x = c.game_width;
        game.map_tiles_y = c.game_height;
        game.sim_tick = c.game_tick;
        KingdomsPlayer seat;
        std::memset(&seat, 0xa5, sizeof seat);
        seat.occupied = c.player_occupied;
        seat.index = c.player_index;
        seat.status = c.player_status;
        seat.los_bytes = c.player_old_grid;
        GridSetup setup{};
        setup.seat = &seat;
        setup.expected = seat;
        setup.grid.fill(0xdd);
        setup.cleared = setup.grid;
        setup.calls = std::span{seat_grid_calls}.subspan(c.first_call, c.call_count);
        auto* bytes = reinterpret_cast<uint8_t*>(&setup.expected);
        for (const auto& change :
             std::span{seat_grid_changes}.subspan(c.first_change, c.change_count)) {
            if (change.buffer == seat_grid_player)
                bytes[change.offset] = change.value;
            else {
                OA_CHECK(change.buffer == seat_grid_grid);
                setup.cleared.at(change.offset) = change.value;
            }
        }
        const auto release = setup.take(seat_grid_calls_release);
        OA_CHECK(release.arguments[0].offset == seat.los_bytes);
        // Each match keeps its own array of sight slots, one per seat.
        if (setup.expected.los_bytes) {
            const auto allocation = setup.take(seat_grid_calls_allocate);
            OA_CHECK(allocation.result.buffer == seat_grid_grid);
            OA_CHECK(allocation.arguments[0].offset == setup.expected.los_size);
            setup.expected.los_bytes = c.player_index + 1u;
        }
        SeatGridHooks hooks{};
        hooks.context = &setup;
        hooks.alloc_squads = GridSetup::squads;
        hooks.init_seat_orders = GridSetup::orders;
        hooks.fill_build_picture = GridSetup::picture;
        const auto capacity = setup.expected.los_size;
        sim_init_seat_grids(seat, game, capacity ? setup.grid.data() : nullptr, capacity, hooks);
        OA_CHECK(setup.calls.empty());
        OA_CHECK(setup.grid == setup.cleared);
        OA_CHECK(std::memcmp(&seat, &setup.expected, sizeof seat) == 0);
    }
}

struct Played {
    int n = 0;
    int32_t sound = 0;
    int32_t mode = 0;
    int32_t volume = 0;
    char name[16]{};
};

Played* played = nullptr;

void on_play(void*, int32_t sound_class, const char* name, int32_t mode, int32_t volume) {
    ++played->n;
    played->sound = sound_class;
    played->mode = mode;
    played->volume = volume;
    std::snprintf(played->name, sizeof played->name, "%s", name);
}

void check_sound_cases() {
    std::printf("order sound\n");
    for (const PlayOrderSoundCase& c : play_order_sound_cases) {
        std::printf("  %s\n", c.name);
        KingdomsUnitDef defs[3]{};
        defs[0].sound_class = c.defs_d0_sound_class;
        defs[1].sound_class = c.defs_d1_sound_class;
        defs[2].sound_class = c.defs_d2_sound_class;
        KingdomsUnit unit{};
        unit.def = element_of(c.units_definition, play_order_sound_defs, sizeof(KingdomsUnitDef));
        Played seen{};
        played = &seen;
        OrderSoundHooks hooks{};
        hooks.play_named_sound = on_play;
        sim_play_order_sound(unit, c.command, c.knobs_override, c.voice_voice, defs, hooks);
        OA_CHECK(static_cast<uint32_t>(seen.n) == c.call_count);
        if (c.call_count == 1 && seen.n == 1) {
            const PlayOrderSoundCall& call = play_order_sound_calls[c.first_call];
            OA_CHECK(call.argument_count == 4);
            OA_CHECK(seen.sound == call.arguments[0].offset);
            OA_CHECK(call.arguments[1].buffer == -3);
            OA_CHECK(seen.mode == call.arguments[2].offset);
            OA_CHECK(seen.volume == call.arguments[3].offset);
        }
    }
}

/// The cue names are text the reference cases cannot state. These follow the
/// order commands the game's cue table names.
void expect_play(int32_t command, int32_t voice, const char* name) {
    KingdomsUnitDef defs[1]{};
    defs[0].sound_class = 3;
    KingdomsUnit unit{};
    Played seen{};
    played = &seen;
    OrderSoundHooks hooks{};
    hooks.play_named_sound = on_play;
    sim_play_order_sound(unit, command, -1, voice, defs, hooks);
    OA_CHECK(seen.n == 1);
    OA_CHECK(std::strcmp(seen.name, name) == 0);
    OA_CHECK(seen.sound == 3);
    OA_CHECK(seen.mode == 7);
    OA_CHECK(seen.volume == 127);
}

void check_sound_names() {
    std::printf("cue names\n");
    expect_play(1, 1, "attack");
    expect_play(2, 1, "attack");
    expect_play(5, 1, "guard");
    expect_play(6, 1, "guard");
    expect_play(7, 1, "patrol");
    expect_play(14, 1, "move");
    expect_play(15, 1, "select");
    expect_play(0, 1, "default");
    expect_play(3, 1, "default");
    expect_play(4, 1, "default");
    expect_play(8, 1, "default");
    expect_play(13, 1, "default");
    expect_play(16, 1, "default");
    expect_play(1, 0, "default");
    expect_play(15, 0, "default");
}

struct GradeWorld {
    KingdomsUnitDef def{};
    MovementClass classes[2]{};
    MapPlot plots[16]{};
    KingdomsFeature features[3]{};
    /// One more than the span the routine is given: a unit that is alive, read past the
    /// window, would be recorded.
    KingdomsUnit units[5]{};
    KingdomsUnitDef occupant_defs[2]{};
    uint16_t ordinary[16]{};
    uint16_t gates[16]{};
    FootprintGrade result{};
    KingdomsGame* game = nullptr;
};

void set_plot(
    MapPlot& plot,
    uint16_t ground_unit,
    uint8_t high,
    uint8_t low,
    uint16_t feature,
    uint8_t back_z,
    uint8_t back_x,
    uint16_t marks
) {
    plot.ground_unit = ground_unit;
    plot.high_height = high;
    plot.low_height = low;
    plot.feature = feature;
    plot.back_z = back_z;
    plot.back_x = back_x;
    plot.marks = marks;
}

void set_unit(KingdomsUnit& unit, uint16_t slot_index, uint32_t definition, uint32_t flags) {
    unit.slot_index = slot_index;
    unit.def = definition;
    unit.flags = flags;
}

GradeWorld& grade_world() {
    static GradeWorld world;
    world = GradeWorld{};
    static KingdomsGame stored;
    stored = KingdomsGame{};
    world.game = &stored;
    world.result.occupants.slots = world.ordinary;
    world.result.occupants.capacity = 16;
    world.result.gate_occupants.slots = world.gates;
    world.result.gate_occupants.capacity = 16;
    set_unit(world.units[4], 63, 0, 0x01000000u);
    return world;
}

int32_t grade_in(GradeWorld& w, int32_t packed, int32_t mode, uint16_t excluded) {
    return map_grade_footprint_occupants(
        w.def,
        excluded,
        packed,
        mode,
        w.result,
        *w.game,
        w.plots,
        w.features,
        std::span<const KingdomsUnit>(w.units, 4),
        w.occupant_defs,
        w.classes
    );
}

void check_grade_cases() {
    std::printf("footprint grade\n");
    using Row = oa::test::Change;
    for (const GradeFootprintOccupantsCase& c : grade_footprint_occupants_cases) {
        std::printf("  %s\n", c.name);
        GradeWorld& w = grade_world();
        KingdomsGame& game = *w.game;
        game.map_tiles_x = c.game_map_tiles_x;
        game.map_tiles_y = c.game_map_tiles_y;
        game.feature_def_count = c.game_feature_def_count;
        game.sea_level = c.game_sea_level;
        w.def.footprint_x = c.def_footprint_x;
        w.def.footprint_z = c.def_footprint_z;
        w.def.max_water_depth = c.def_max_water_depth;
        w.def.min_water_depth = c.def_min_water_depth;
        w.def.bad_max_water_depth = c.def_bad_max_water_depth;
        w.def.bad_min_water_depth = c.def_bad_min_water_depth;
        w.def.max_slope = c.def_max_slope;
        w.def.max_water_slope = c.def_max_water_slope;
        w.def.bmcode = c.def_bmcode;
        if (c.def_movement.buffer == -1) {
            OA_CHECK(c.def_movement.offset == 0);
            w.def.movement_class = 0;
        } else {
            w.def.movement_class =
                element_of(c.def_movement, grade_footprint_occupants_move, sizeof(MovementClass)) +
                1;
        }
        w.classes[0].bad_slope = c.move_m0_bad_slope;
        w.classes[0].bad_water_slope = c.move_m0_bad_water_slope;
        w.classes[1].bad_slope = c.move_m1_bad_slope;
        w.classes[1].bad_water_slope = c.move_m1_bad_water_slope;
        set_plot(
            w.plots[0],
            c.plots_c0_ground_unit,
            c.plots_c0_high,
            c.plots_c0_low,
            c.plots_c0_feature,
            c.plots_c0_back_z,
            c.plots_c0_back_x,
            c.plots_c0_marks
        );
        set_plot(
            w.plots[1],
            c.plots_c1_ground_unit,
            c.plots_c1_high,
            c.plots_c1_low,
            c.plots_c1_feature,
            c.plots_c1_back_z,
            c.plots_c1_back_x,
            c.plots_c1_marks
        );
        set_plot(
            w.plots[2],
            c.plots_c2_ground_unit,
            c.plots_c2_high,
            c.plots_c2_low,
            c.plots_c2_feature,
            c.plots_c2_back_z,
            c.plots_c2_back_x,
            c.plots_c2_marks
        );
        set_plot(
            w.plots[4],
            c.plots_c4_ground_unit,
            c.plots_c4_high,
            c.plots_c4_low,
            c.plots_c4_feature,
            c.plots_c4_back_z,
            c.plots_c4_back_x,
            c.plots_c4_marks
        );
        set_plot(
            w.plots[5],
            c.plots_c5_ground_unit,
            c.plots_c5_high,
            c.plots_c5_low,
            c.plots_c5_feature,
            c.plots_c5_back_z,
            c.plots_c5_back_x,
            c.plots_c5_marks
        );
        set_plot(
            w.plots[6],
            c.plots_c6_ground_unit,
            c.plots_c6_high,
            c.plots_c6_low,
            c.plots_c6_feature,
            c.plots_c6_back_z,
            c.plots_c6_back_x,
            c.plots_c6_marks
        );
        set_plot(
            w.plots[8],
            c.plots_c8_ground_unit,
            c.plots_c8_high,
            c.plots_c8_low,
            c.plots_c8_feature,
            c.plots_c8_back_z,
            c.plots_c8_back_x,
            c.plots_c8_marks
        );
        set_plot(
            w.plots[9],
            c.plots_c9_ground_unit,
            c.plots_c9_high,
            c.plots_c9_low,
            c.plots_c9_feature,
            c.plots_c9_back_z,
            c.plots_c9_back_x,
            c.plots_c9_marks
        );
        set_plot(
            w.plots[10],
            c.plots_c10_ground_unit,
            c.plots_c10_high,
            c.plots_c10_low,
            c.plots_c10_feature,
            c.plots_c10_back_z,
            c.plots_c10_back_x,
            c.plots_c10_marks
        );
        w.features[0].flags = c.features_f0_flags;
        w.features[1].flags = c.features_f1_flags;
        w.features[2].flags = c.features_f2_flags;
        const std::size_t def_stride = sizeof(KingdomsUnitDef);
        const int8_t defs_buffer = grade_footprint_occupants_odefs;
        set_unit(
            w.units[0],
            c.units_u0_slot_index,
            element_of(c.units_u0_definition, defs_buffer, def_stride),
            c.units_u0_flags
        );
        set_unit(
            w.units[1],
            c.units_u1_slot_index,
            element_of(c.units_u1_definition, defs_buffer, def_stride),
            c.units_u1_flags
        );
        set_unit(
            w.units[2],
            c.units_u2_slot_index,
            element_of(c.units_u2_definition, defs_buffer, def_stride),
            c.units_u2_flags
        );
        set_unit(
            w.units[3],
            c.units_u3_slot_index,
            element_of(c.units_u3_definition, defs_buffer, def_stride),
            c.units_u3_flags
        );
        w.occupant_defs[0].capability_flags = c.odefs_d0_capability_flags;
        w.occupant_defs[1].capability_flags = c.odefs_d1_capability_flags;
        w.result.grade = c.result_grade_before;
        w.result.occupants.allow_duplicates = c.result_duplicates1;
        w.result.occupants.count = static_cast<int32_t>(c.result_count1);
        w.result.gate_occupants.allow_duplicates = c.result_duplicates2;
        w.result.gate_occupants.count = static_cast<int32_t>(c.result_count2);

        const int32_t grade = grade_in(w, c.packed, c.mode, c.excluded);

        // What the program left in the grade word of its result record.
        uint8_t word[4];
        const int32_t before = c.result_grade_before;
        std::memcpy(word, &before, sizeof word);
        for (uint32_t k = 0; k < sizeof word; ++k)
            word[k] = byte_after(
                grade_footprint_occupants_changes,
                c.first_change,
                c.change_count,
                grade_footprint_occupants_result,
                k,
                word[k]
            );
        int32_t stored = 0;
        std::memcpy(&stored, word, sizeof stored);
        OA_CHECK(c.result == stored);
        OA_CHECK(grade == c.result);
        OA_CHECK(w.result.grade == c.result);

        // The program keeps its two lists as trees. A list holds the slots of the nodes
        // it asked for, in order; the list that grew is the one whose root moved.
        bool first_root_moved = false;
        bool second_root_moved = false;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const Row& row = grade_footprint_occupants_changes[c.first_change + i];
            OA_CHECK(
                row.buffer == grade_footprint_occupants_result ||
                row.buffer == grade_footprint_occupants_nodes
            );
            if (row.buffer != grade_footprint_occupants_nodes)
                continue;
            first_root_moved = first_root_moved || (row.offset >= 20 && row.offset < 24);
            second_root_moved = second_root_moved || (row.offset >= 36 && row.offset < 40);
        }
        uint16_t slots[16]{};
        int32_t slot_count = 0;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const GradeFootprintOccupantsCall& call =
                grade_footprint_occupants_calls[c.first_call + i];
            if (call.called != grade_footprint_occupants_calls_alloc)
                continue;
            OA_CHECK(call.result.buffer == grade_footprint_occupants_nodes);
            const uint32_t node = static_cast<uint32_t>(call.result.offset);
            const uint32_t low = byte_after(
                grade_footprint_occupants_changes,
                c.first_change,
                c.change_count,
                grade_footprint_occupants_nodes,
                node + 12,
                0
            );
            const uint32_t high = byte_after(
                grade_footprint_occupants_changes,
                c.first_change,
                c.change_count,
                grade_footprint_occupants_nodes,
                node + 13,
                0
            );
            OA_CHECK(slot_count < 16);
            slots[slot_count++] = static_cast<uint16_t>(low | (high << 8));
        }
        OA_CHECK(slot_count == 0 || first_root_moved != second_root_moved);
        std::sort(slots, slots + slot_count);
        const int32_t want_ordinary = second_root_moved ? 0 : slot_count;
        const int32_t want_gate = second_root_moved ? slot_count : 0;
        OA_CHECK(w.result.occupants.count == want_ordinary);
        OA_CHECK(w.result.gate_occupants.count == want_gate);
        for (int32_t i = 0; i < want_ordinary && i < w.result.occupants.count; ++i)
            OA_CHECK(w.ordinary[i] == slots[i]);
        for (int32_t i = 0; i < want_gate && i < w.result.gate_occupants.count; ++i)
            OA_CHECK(w.gates[i] == slots[i]);
    }
}

void check_grade_lists() {
    std::printf("footprint occupant lists\n");
    GradeWorld& w = grade_world();
    w.game->map_tiles_x = 4;
    w.game->map_tiles_y = 4;
    w.game->sea_level = 20;
    w.game->feature_def_count = 1;
    w.def.bmcode = 1;
    w.def.footprint_x = 3;
    w.def.footprint_z = 1;
    w.def.max_water_depth = 5;
    w.def.min_water_depth = -1;
    w.def.bad_max_water_depth = 10000;
    w.def.bad_min_water_depth = -10000;
    w.def.max_slope = 2;
    w.def.max_water_slope = 2;
    for (MapPlot& plot : w.plots)
        set_plot(plot, 0, 20, 20, 0xffff, 0, 0, 0x8000);
    w.plots[4].ground_unit = 3;
    w.plots[5].ground_unit = 1;
    w.plots[6].ground_unit = 2;
    set_unit(w.units[1], 9, 0, 0x01000000u);
    set_unit(w.units[2], 4, 0, 0x01000000u);
    set_unit(w.units[3], 6, 0, 0x01000000u);
    OA_CHECK(grade_in(w, 0x00010000, 1, 77) == 7);
    OA_CHECK(w.result.occupants.count == 3);
    OA_CHECK(w.ordinary[0] == 4);
    OA_CHECK(w.ordinary[1] == 6);
    OA_CHECK(w.ordinary[2] == 9);

    w.result.occupants.capacity = 3;
    OA_CHECK(grade_in(w, 0x00010000, 1, 77) == 7);
    OA_CHECK(w.result.occupants.count == 3);
}

KingdomsGame* abort_game = nullptr;
KingdomsUnit* abort_units = nullptr;
GradeWorld* abort_world = nullptr;
SeatGridHooks abort_hooks{};

void abort_init() {
    KingdomsPlayer seat{};
    abort_game->map_tiles_x = 4;
    abort_game->map_tiles_y = 4;
    uint8_t short_grid[7]{};
    sim_init_seat_grids(seat, *abort_game, short_grid, sizeof short_grid, abort_hooks);
}

void abort_sound_hook() {
    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    def.sound_class = 1;
    sim_play_order_sound(
        unit, 1, -1, 1, std::span<const KingdomsUnitDef>(&def, 1), OrderSoundHooks{}
    );
}

void abort_sound_definition() {
    KingdomsUnit unit{};
    unit.def = 1;
    KingdomsUnitDef def{};
    sim_play_order_sound(
        unit, 1, -1, 1, std::span<const KingdomsUnitDef>(&def, 1), OrderSoundHooks{}
    );
}

void abort_plots_short() {
    (void)map_grade_footprint_occupants(
        abort_world->def,
        0,
        0x00010001,
        1,
        abort_world->result,
        *abort_world->game,
        std::span<const MapPlot>(abort_world->plots, 5),
        abort_world->features,
        abort_world->units,
        abort_world->occupant_defs,
        abort_world->classes
    );
}

void abort_anchor_before_the_map() {
    abort_world->plots[5].feature = 0xfffe;
    abort_world->plots[5].back_x = 6;
    (void)grade_in(*abort_world, 0x00010001, 1, 0);
}

void abort_features_short() {
    abort_world->game->feature_def_count = 5;
    abort_world->plots[5].feature = 2;
    (void)map_grade_footprint_occupants(
        abort_world->def,
        0,
        0x00010001,
        1,
        abort_world->result,
        *abort_world->game,
        abort_world->plots,
        std::span<const KingdomsFeature>(abort_world->features, 2),
        abort_world->units,
        abort_world->occupant_defs,
        abort_world->classes
    );
}

void abort_occupant_definition() {
    abort_world->plots[5].ground_unit = 2;
    abort_world->units[2].flags = 0x01000000u;
    abort_world->units[2].slot_index = 2;
    abort_world->units[2].def = 2;
    (void)grade_in(*abort_world, 0x00010001, 1, 0);
}

void abort_movement_class() {
    abort_world->def.movement_class = 3;
    (void)grade_in(*abort_world, 0x00010001, 1, 0);
}

void abort_occupants_full() {
    abort_world->result.occupants.capacity = 1;
    abort_world->def.footprint_x = 2;
    abort_world->plots[5].ground_unit = 1;
    abort_world->plots[6].ground_unit = 2;
    abort_world->units[1].flags = 0x01000000u;
    abort_world->units[1].slot_index = 1;
    abort_world->units[2].flags = 0x01000000u;
    abort_world->units[2].slot_index = 2;
    (void)grade_in(*abort_world, 0x00010001, 1, 0);
}

void abort_occupants_none() {
    abort_world->result.occupants.slots = nullptr;
    abort_world->plots[5].ground_unit = 1;
    abort_world->units[1].flags = 0x01000000u;
    abort_world->units[1].slot_index = 1;
    (void)grade_in(*abort_world, 0x00010001, 1, 0);
}

void abort_gates_full() {
    abort_world->result.gate_occupants.capacity = 0;
    abort_world->plots[5].ground_unit = 1;
    abort_world->plots[5].marks = 0x8000 | 0x2000;
    abort_world->occupant_defs[0].capability_flags = 0x40000000u;
    abort_world->units[1].flags = 0x01000000u;
    abort_world->units[1].slot_index = 1;
    (void)grade_in(*abort_world, 0x00010001, 1, 0);
}

GradeWorld& armed_world() {
    GradeWorld& w = grade_world();
    w.game->map_tiles_x = 4;
    w.game->map_tiles_y = 4;
    w.game->sea_level = 20;
    w.game->feature_def_count = 1;
    w.def.bmcode = 1;
    w.def.footprint_x = 1;
    w.def.footprint_z = 1;
    w.def.max_water_depth = 5;
    w.def.min_water_depth = -1;
    w.def.bad_max_water_depth = 10000;
    w.def.bad_min_water_depth = -10000;
    w.def.max_slope = 2;
    w.def.max_water_slope = 2;
    for (MapPlot& plot : w.plots)
        set_plot(plot, 0, 20, 20, 0xffff, 0, 0, 0x8000);
    return w;
}

void check_aborts() {
    std::printf("ends\n");
    KingdomsGame& game = fresh_game();
    Log log{};
    logp = &log;
    log_game = &game;
    abort_game = &game;
    abort_hooks = grid_hooks();
    oa::test::expect_abort("list full: line of sight grid\n", abort_init);

    KingdomsUnit units[3]{};
    abort_units = units;
    oa::test::expect_abort("missing call: play named sound\n", abort_sound_hook);
    oa::test::expect_abort("bad index: unit definitions\n", abort_sound_definition);

    abort_world = &armed_world();
    oa::test::expect_abort("bad index: map plots\n", abort_plots_short);
    abort_world = &armed_world();
    oa::test::expect_abort("bad index: map plots\n", abort_anchor_before_the_map);
    abort_world = &armed_world();
    oa::test::expect_abort("bad index: feature definitions\n", abort_features_short);
    abort_world = &armed_world();
    oa::test::expect_abort("bad index: unit definitions\n", abort_occupant_definition);
    abort_world = &armed_world();
    oa::test::expect_abort("bad index: movement classes\n", abort_movement_class);
    abort_world = &armed_world();
    oa::test::expect_abort("list full: footprint occupants\n", abort_occupants_full);
    abort_world = &armed_world();
    oa::test::expect_abort("list full: footprint occupants\n", abort_occupants_none);
    abort_world = &armed_world();
    oa::test::expect_abort("list full: gate occupants\n", abort_gates_full);
}

} // namespace

int main() {
    check_grid_setup();
    check_sound_cases();
    check_sound_names();
    check_grade_cases();
    check_grade_lists();
    check_aborts();
    if (oa::test::failed_checks() == 0) {
        std::printf("seat grids ok\n");
    }
    return oa::test::check_exit_status();
}
