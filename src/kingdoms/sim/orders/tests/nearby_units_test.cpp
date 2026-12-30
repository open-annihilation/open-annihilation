// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Nearby units, the build drawn from a seat picture, and the cell class.

#include "oa/kingdoms/sim/orders/nearby_units.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/orders/builder_squads.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

namespace {

namespace orders = oa::kingdoms::sim::orders;
namespace map = oa::kingdoms::sim::map;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
using orders::ActivateGate;
using orders::ActivateReadiness;
using orders::CellSearch;
using orders::NearbyHooks;
using orders::NearbyUnitList;
using orders::SearchGrid;
using orders::SearchProbe;
using orders::SearchViews;
using orders::SeatPicture;
using orders::WorldPoint;

constexpr uint32_t k_alive = 0x01000000u;

/// Bytes between two units of the program's pool.
constexpr int64_t k_unit_bytes = 0x138;

/// Where the recording placed the buffer of units: the first buffer after the point. A pointer
/// the gathers wrote is this address plus the unit's offset.
constexpr uint32_t k_recorded_units_base = 0x38001100u;

/// Index of the unit a recorded reference names, or -1 for a plain number.
template <typename Ref>
int unit_of(const Ref& ref) {
    return ref.buffer < 0 ? -1 : static_cast<int>(ref.offset / k_unit_bytes);
}

// ---------------------------------------------------------------------------------------------
// Hand-built worlds for the checks that the recorded cases cannot make.
// ---------------------------------------------------------------------------------------------

struct World {
    KingdomsUnitDef def{};
    uint8_t yard_byte = 0;
    int refresh_calls = 0;
    int priority_calls = 0;
    SeatPicture* priority_arg = nullptr;
    int init_calls = 0;
    SeatPicture* init_return = nullptr;
    NearbyHooks hooks{};

    World() { bind(); }

    void bind() {
        hooks.context = this;
        hooks.unit_definition = &World::on_def;
        hooks.refresh_counts = &World::on_refresh;
        hooks.init_picture = &World::on_init;
        hooks.write_priorities = &World::on_priority;
    }

    static const KingdomsUnitDef* on_def(void* ctx, const KingdomsUnit&) {
        return &static_cast<World*>(ctx)->def;
    }

    static void on_refresh(void* ctx, SeatPicture&) {
        static_cast<World*>(ctx)->refresh_calls += 1;
    }

    static SeatPicture* on_init(void* ctx, SeatPicture&, int32_t) {
        auto* self = static_cast<World*>(ctx);
        self->init_calls += 1;
        return self->init_return;
    }

    static void on_priority(void* ctx, SeatPicture* picture) {
        auto* self = static_cast<World*>(ctx);
        self->priority_calls += 1;
        self->priority_arg = picture;
    }
};

KingdomsUnit living() {
    KingdomsUnit unit{};
    unit.flags = k_alive;
    return unit;
}

SeatPicture picture_with(KingdomsUnit** units, int32_t count, NearbyUnitList SeatPicture::* list) {
    SeatPicture picture{};
    (picture.*list).units = units;
    (picture.*list).count = count;
    (picture.*list).capacity = count;
    return picture;
}

void abort_missing_picture() {
    SeatPicture* seats[11] = {};
    orders::read_picture_build_dword(0, seats);
}

void abort_full_list() {
    KingdomsUnit unit = living();
    KingdomsUnit* src[1] = {&unit};
    SeatPicture picture = picture_with(src, 1, &SeatPicture::primary);
    auto storage = std::make_unique<KingdomsUnit*[]>(16000);
    NearbyUnitList out{storage.get(), 15001, 16000};
    SeatPicture* seats[11] = {&picture};
    WorldPoint point{};
    orders::sim_insert_sorted(0, point, 1, 99, out, seats);
}

void abort_short_classes() {
    World world;
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = 4;
    game->map_tiles_y = 4;
    SearchGrid grid{};
    grid.width = 4;
    grid.height = 16;
    grid.classes = 1;
    CellSearch search{};
    search.grid = 1;
    search.depth = 1;
    const SearchProbe probe{};
    // Cell (0, 8) is in the second row of words, which this span does not hold.
    const uint32_t classes[4] = {};
    const uint16_t sight[4] = {1u, 1u, 1u, 1u};
    const SearchViews views{classes, {}, sight};
    KingdomsUnit pool[1]{};
    const ActivateGate squad{};
    const ActivateReadiness ready{};
    (void)orders::classify_search_cell(
        search, grid, probe, views, 0, 8, 0, *game, squad, ready, pool, pool, world.hooks
    );
}

void abort_seat_ten_picture() {
    SeatPicture picture{};
    SeatPicture* seats[11] = {};
    seats[10] = &picture;
    orders::read_picture_build_dword(10, seats);
}

void abort_open_seat_ten() {
    World world;
    SeatPicture storage{};
    SeatPicture* seats[11] = {};
    orders::open_seat_picture(10, &storage, seats, world.hooks);
}

void abort_close_seat_ten() {
    SeatPicture* seats[11] = {};
    orders::close_seat_picture(10, seats);
}

void abort_full_capacity() {
    KingdomsUnit unit = living();
    KingdomsUnit* src[1] = {&unit};
    SeatPicture picture = picture_with(src, 1, &SeatPicture::primary);
    KingdomsUnit* store[2] = {};
    NearbyUnitList out{store, 2, 2};
    SeatPicture* seats[11] = {&picture};
    WorldPoint point{};
    orders::sim_insert_sorted(0, point, 1, 0, out, seats);
}

void abort_negative_count() {
    KingdomsUnit unit = living();
    KingdomsUnit* src[1] = {&unit};
    SeatPicture picture = picture_with(src, 1, &SeatPicture::primary);
    KingdomsUnit* store[2] = {};
    NearbyUnitList out{store, -1, 2};
    SeatPicture* seats[11] = {&picture};
    WorldPoint point{};
    orders::sim_insert_sorted(0, point, 1, 0, out, seats);
}

void abort_no_store() {
    KingdomsUnit unit = living();
    KingdomsUnit* src[1] = {&unit};
    SeatPicture picture = picture_with(src, 1, &SeatPicture::primary);
    NearbyUnitList out{nullptr, 0, 2};
    SeatPicture* seats[11] = {&picture};
    WorldPoint point{};
    orders::sim_insert_sorted(0, point, 1, 0, out, seats);
}

void abort_player_after_last() {
    World world;
    auto game = std::make_unique<KingdomsGame>();
    SearchGrid grid{};
    grid.width = 1;
    grid.height = 1;
    grid.span_x = 1;
    grid.span_z = 1;
    grid.classes = 1;
    CellSearch search{};
    search.grid = 1;
    search.seat = 11;
    search.depth = 1;
    const SearchProbe probe{};
    const uint32_t classes[1] = {3u};
    const uint16_t sight[1] = {1u};
    const SearchViews views{classes, {}, sight};
    KingdomsUnit pool[1]{};
    const ActivateGate squad{};
    const ActivateReadiness ready{};
    (void)orders::classify_search_cell(
        search, grid, probe, views, 0, 0, 0, *game, squad, ready, pool, pool, world.hooks
    );
}

void abort_player() {
    World world;
    auto game = std::make_unique<KingdomsGame>();
    SearchGrid grid{};
    grid.width = 1;
    grid.height = 1;
    grid.span_x = 1;
    grid.span_z = 1;
    grid.classes = 1;
    CellSearch search{};
    search.grid = 1;
    search.seat = 255;
    search.depth = 1;
    const SearchProbe probe{};
    const uint32_t classes[1] = {3u};
    const uint16_t sight[1] = {1u};
    const SearchViews views{classes, {}, sight};
    KingdomsUnit pool[1]{};
    const ActivateGate squad{};
    const ActivateReadiness ready{};
    (void)orders::classify_search_cell(
        search, grid, probe, views, 0, 0, 0, *game, squad, ready, pool, pool, world.hooks
    );
}

// ---------------------------------------------------------------------------------------------
// Reference cases.
// ---------------------------------------------------------------------------------------------

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/orders/tests/cases/nearby_units_test.txt"};

enum AnyUnitInsideRadiusBuffer : int8_t { any_unit_inside_radius_point, any_unit_inside_radius_units, any_unit_inside_radius_weights, any_unit_inside_radius_list, any_unit_inside_radius_picture };

struct AnyUnitInsideRadiusCase {
    const char* name{};
    uint32_t seat{};
    oa::test::Ref point_arg{};
    uint32_t radius{};
    uint32_t point_x{};
    uint32_t point_z{};
    uint16_t units_u0_type{};
    uint32_t units_u0_x{};
    uint32_t units_u0_z{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_type{};
    uint32_t units_u1_x{};
    uint32_t units_u1_z{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_type{};
    uint32_t units_u2_x{};
    uint32_t units_u2_z{};
    uint32_t units_u2_flags{};
    uint16_t units_u3_type{};
    uint32_t units_u3_x{};
    uint32_t units_u3_z{};
    uint32_t units_u3_flags{};
    uint16_t units_u4_type{};
    uint32_t units_u4_x{};
    uint32_t units_u4_z{};
    uint32_t units_u4_flags{};
    uint16_t units_u5_type{};
    uint32_t units_u5_x{};
    uint32_t units_u5_z{};
    uint32_t units_u5_flags{};
    int8_t weights_w[16]{};
    oa::test::Ref list_refs[6]{};
    oa::test::Ref picture_begin{};
    oa::test::Ref picture_end{};
    oa::test::Ref picture_weights{};
    oa::test::Ref seat0{};
    oa::test::Ref seat1{};
    oa::test::Ref seat9{};
    uint8_t result{};
};

inline const auto& any_unit_inside_radius_cases = reference_file.cases<AnyUnitInsideRadiusCase, 3>("any_unit_inside_radius");

// clang-format on

// clang-format off
enum GatherInsertBuffer : int8_t { gather_insert_point, gather_insert_units, gather_insert_def0, gather_insert_def1, gather_insert_def2, gather_insert_def3, gather_insert_list, gather_insert_list2, gather_insert_list3, gather_insert_list4, gather_insert_picture, gather_insert_store, gather_insert_outvec };

struct GatherInsertCase {
    const char* name{};
    uint32_t seat{};
    oa::test::Ref point_arg{};
    uint32_t radius{};
    uint32_t ignored{};
    oa::test::Ref out_arg{};
    uint32_t point_x{};
    uint32_t point_z{};
    uint16_t units_u0_type{};
    uint32_t units_u0_x{};
    uint32_t units_u0_z{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_type{};
    uint32_t units_u1_x{};
    uint32_t units_u1_z{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_type{};
    uint32_t units_u2_x{};
    uint32_t units_u2_z{};
    uint32_t units_u2_flags{};
    uint16_t units_u3_type{};
    uint32_t units_u3_x{};
    uint32_t units_u3_z{};
    uint32_t units_u3_flags{};
    uint16_t units_u4_type{};
    uint32_t units_u4_x{};
    uint32_t units_u4_z{};
    uint32_t units_u4_flags{};
    uint16_t units_u5_type{};
    uint32_t units_u5_x{};
    uint32_t units_u5_z{};
    uint32_t units_u5_flags{};
    uint8_t units_u0_activity{};
    oa::test::Ref units_u0_def{};
    uint8_t units_u1_activity{};
    oa::test::Ref units_u1_def{};
    uint8_t units_u2_activity{};
    oa::test::Ref units_u2_def{};
    uint8_t units_u3_activity{};
    oa::test::Ref units_u3_def{};
    uint8_t units_u4_activity{};
    oa::test::Ref units_u4_def{};
    uint8_t units_u5_activity{};
    oa::test::Ref units_u5_def{};
    uint32_t def0_traits{};
    uint32_t def1_traits{};
    uint32_t def2_traits{};
    uint32_t def3_traits{};
    oa::test::Ref list_refs[6]{};
    oa::test::Ref list2_refs[6]{};
    oa::test::Ref list3_refs[6]{};
    oa::test::Ref list4_refs[6]{};
    oa::test::Ref picture_primary_begin{};
    oa::test::Ref picture_primary_end{};
    oa::test::Ref picture_third_begin{};
    oa::test::Ref picture_third_end{};
    oa::test::Ref picture_second_begin{};
    oa::test::Ref picture_second_end{};
    oa::test::Ref picture_yard_begin{};
    oa::test::Ref picture_yard_end{};
    uint32_t picture_flag{};
    oa::test::Ref store_slots[8]{};
    oa::test::Ref outvec_begin{};
    oa::test::Ref outvec_end{};
    oa::test::Ref outvec_cap{};
    oa::test::Ref seat0{};
    oa::test::Ref seat1{};
    oa::test::Ref seat9{};
    /// Index into gather_insert_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& gather_insert_cases = reference_file.cases<GatherInsertCase, 4>("gather_insert");
inline const auto& gather_insert_changes = reference_file.changes<12>("gather_insert");

// clang-format on

// clang-format off
enum GatherThirdBuffer : int8_t { gather_third_point, gather_third_units, gather_third_def0, gather_third_def1, gather_third_def2, gather_third_def3, gather_third_list, gather_third_list2, gather_third_list3, gather_third_list4, gather_third_picture, gather_third_store, gather_third_outvec };

struct GatherThirdCase {
    const char* name{};
    uint32_t seat{};
    oa::test::Ref point_arg{};
    uint32_t radius{};
    uint32_t ignored{};
    oa::test::Ref out_arg{};
    uint32_t point_x{};
    uint32_t point_z{};
    uint16_t units_u0_type{};
    uint32_t units_u0_x{};
    uint32_t units_u0_z{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_type{};
    uint32_t units_u1_x{};
    uint32_t units_u1_z{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_type{};
    uint32_t units_u2_x{};
    uint32_t units_u2_z{};
    uint32_t units_u2_flags{};
    uint16_t units_u3_type{};
    uint32_t units_u3_x{};
    uint32_t units_u3_z{};
    uint32_t units_u3_flags{};
    uint16_t units_u4_type{};
    uint32_t units_u4_x{};
    uint32_t units_u4_z{};
    uint32_t units_u4_flags{};
    uint16_t units_u5_type{};
    uint32_t units_u5_x{};
    uint32_t units_u5_z{};
    uint32_t units_u5_flags{};
    uint8_t units_u0_activity{};
    oa::test::Ref units_u0_def{};
    uint8_t units_u1_activity{};
    oa::test::Ref units_u1_def{};
    uint8_t units_u2_activity{};
    oa::test::Ref units_u2_def{};
    uint8_t units_u3_activity{};
    oa::test::Ref units_u3_def{};
    uint8_t units_u4_activity{};
    oa::test::Ref units_u4_def{};
    uint8_t units_u5_activity{};
    oa::test::Ref units_u5_def{};
    uint32_t def0_traits{};
    uint32_t def1_traits{};
    uint32_t def2_traits{};
    uint32_t def3_traits{};
    oa::test::Ref list_refs[6]{};
    oa::test::Ref list2_refs[6]{};
    oa::test::Ref list3_refs[6]{};
    oa::test::Ref list4_refs[6]{};
    oa::test::Ref picture_primary_begin{};
    oa::test::Ref picture_primary_end{};
    oa::test::Ref picture_third_begin{};
    oa::test::Ref picture_third_end{};
    oa::test::Ref picture_second_begin{};
    oa::test::Ref picture_second_end{};
    oa::test::Ref picture_yard_begin{};
    oa::test::Ref picture_yard_end{};
    uint32_t picture_flag{};
    oa::test::Ref store_slots[8]{};
    oa::test::Ref outvec_begin{};
    oa::test::Ref outvec_end{};
    oa::test::Ref outvec_cap{};
    oa::test::Ref seat0{};
    oa::test::Ref seat1{};
    oa::test::Ref seat9{};
    /// Index into gather_third_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& gather_third_cases = reference_file.cases<GatherThirdCase, 2>("gather_third");
inline const auto& gather_third_changes = reference_file.changes<3>("gather_third");

// clang-format on

// clang-format off
enum BuildTypeWeightBuffer : int8_t { build_type_weight_limits, build_type_weight_counts, build_type_weight_prios, build_type_weight_picture };

struct BuildTypeWeightCase {
    const char* name{};
    uint32_t seat{};
    uint32_t type_id{};
    int16_t limits_vals[6]{};
    uint8_t counts_vals[6]{};
    int8_t prios_vals[6]{};
    oa::test::Ref picture_limits_ref{};
    oa::test::Ref picture_counts_ref{};
    oa::test::Ref picture_prios_ref{};
    oa::test::Ref seat0{};
    int32_t result{};
    /// Index into build_type_weight_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BuildTypeWeightCalled : uint8_t { build_type_weight_calls_type_limit };

inline const auto& build_type_weight_cases = reference_file.cases<BuildTypeWeightCase, 9>("build_type_weight");
inline const auto& build_type_weight_calls = reference_file.calls<BuildTypeWeightCalled, 3, 9>("build_type_weight");

// clang-format on

// clang-format off
enum DrawBuildEntryBuffer : int8_t { draw_build_entry_factory, draw_build_entry_fdef, draw_build_entry_entries, draw_build_entry_defs, draw_build_entry_game, draw_build_entry_yes, draw_build_entry_sa, draw_build_entry_sb, draw_build_entry_sc, draw_build_entry_sd, draw_build_entry_se, draw_build_entry_sf, draw_build_entry_sg, draw_build_entry_sh, draw_build_entry_si, draw_build_entry_sj, draw_build_entry_sk, draw_build_entry_limits, draw_build_entry_counts, draw_build_entry_prios, draw_build_entry_picture, draw_build_entry_seedbox, draw_build_entry_no };

struct DrawBuildEntryCase {
    const char* name{};
    uint32_t seat{};
    oa::test::Ref factory_arg{};
    uint32_t yard_selector{};
    oa::test::Ref factory_fdef{};
    int32_t fdef_count{};
    oa::test::Ref fdef_entries{};
    oa::test::Ref fdef_side{};
    uint16_t entries_vals[8]{};
    oa::test::Ref defs_d0_yard{};
    oa::test::Ref defs_d0_side{};
    oa::test::Ref defs_d1_yard{};
    oa::test::Ref defs_d1_side{};
    oa::test::Ref defs_d2_yard{};
    oa::test::Ref defs_d2_side{};
    oa::test::Ref defs_d3_yard{};
    oa::test::Ref defs_d3_side{};
    oa::test::Ref defs_d4_yard{};
    oa::test::Ref defs_d4_side{};
    oa::test::Ref game_defs{};
    uint8_t yes_mark{};
    uint8_t sa_b0{};
    uint8_t sa_b1{};
    uint8_t sa_b2{};
    uint8_t sa_b3{};
    uint8_t sb_b0{};
    uint8_t sb_b1{};
    uint8_t sb_b2{};
    uint8_t sb_b3{};
    uint8_t sc_b0{};
    uint8_t sc_b1{};
    uint8_t sc_b2{};
    uint8_t sc_b3{};
    uint8_t sd_b0{};
    uint8_t sd_b1{};
    uint8_t sd_b2{};
    uint8_t sd_b3{};
    uint8_t se_b0{};
    uint8_t se_b1{};
    uint8_t se_b2{};
    uint8_t se_b3{};
    uint8_t sf_b0{};
    uint8_t sf_b1{};
    uint8_t sf_b2{};
    uint8_t sf_b3{};
    uint8_t sg_b0{};
    uint8_t sg_b1{};
    uint8_t sg_b2{};
    uint8_t sg_b3{};
    uint8_t sh_b0{};
    uint8_t sh_b1{};
    uint8_t sh_b2{};
    uint8_t sh_b3{};
    uint8_t si_b0{};
    uint8_t si_b1{};
    uint8_t si_b2{};
    uint8_t si_b3{};
    uint8_t sj_b0{};
    uint8_t sj_b1{};
    uint8_t sj_b2{};
    uint8_t sj_b3{};
    uint8_t sk_b0{};
    uint8_t sk_b1{};
    uint8_t sk_b2{};
    uint8_t sk_b3{};
    int16_t limits_vals[5]{};
    uint8_t counts_vals[5]{};
    int8_t prios_vals[5]{};
    oa::test::Ref picture_limits_ref{};
    oa::test::Ref picture_counts_ref{};
    oa::test::Ref picture_prios_ref{};
    uint32_t seedbox_state{};
    uint8_t no_mark{};
    oa::test::Ref seat0{};
    oa::test::Ref gamep{};
    uint32_t seed{};
    uint16_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into draw_build_entry_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DrawBuildEntryCalled : uint8_t { draw_build_entry_calls_type_limit };

inline const auto& draw_build_entry_cases = reference_file.cases<DrawBuildEntryCase, 13>("draw_build_entry");
inline const auto& draw_build_entry_calls = reference_file.calls<DrawBuildEntryCalled, 3, 22>("draw_build_entry");

// clang-format on

// clang-format off
enum ReadPictureBuildDwordBuffer : int8_t { read_picture_build_dword_picture };

struct ReadPictureBuildDwordCase {
    const char* name{};
    uint32_t seat{};
    uint32_t picture_v{};
    oa::test::Ref seat0{};
    int32_t result{};
};

inline const auto& read_picture_build_dword_cases = reference_file.cases<ReadPictureBuildDwordCase, 3>("read_picture_build_dword");

// clang-format on

// clang-format off
enum SnapBuildCellBuffer : int8_t { snap_build_cell_def, snap_build_cell_yardmap, snap_build_cell_picture, snap_build_cell_written, snap_build_cell_out, snap_build_cell_origin };

struct SnapBuildCellCase {
    const char* name{};
    uint32_t seat{};
    oa::test::Ref center{};
    uint32_t cell{};
    oa::test::Ref definition{};
    oa::test::Ref out_arg{};
    int16_t def_footprint_x{};
    int16_t def_footprint_z{};
    oa::test::Ref def_yard{};
    uint8_t yardmap_mark{};
    uint32_t written_cell{};
    int32_t origin_x{};
    int32_t origin_y{};
    int32_t origin_z{};
    oa::test::Ref seat0{};
    uint8_t result{};
    /// Index into snap_build_cell_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into snap_build_cell_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SnapBuildCellCalled : uint8_t { snap_build_cell_calls_feature_cell, snap_build_cell_calls_yard_cell };

inline const auto& snap_build_cell_cases = reference_file.cases<SnapBuildCellCase, 14>("snap_build_cell");
inline const auto& snap_build_cell_changes = reference_file.changes<88>("snap_build_cell");
inline const auto& snap_build_cell_calls = reference_file.calls<SnapBuildCellCalled, 5, 14>("snap_build_cell");

// clang-format on

// clang-format off
enum ClassifySearchCellBuffer : int8_t { classify_search_cell_search, classify_search_cell_grid, classify_search_cell_classes, classify_search_cell_probe, classify_search_cell_sight, classify_search_cell_plots, classify_search_cell_pool, classify_search_cell_gdef, classify_search_cell_head, classify_search_cell_squad, classify_search_cell_ready_a, classify_search_cell_ready_b, classify_search_cell_ready, classify_search_cell_game };

struct ClassifySearchCellCase {
    const char* name{};
    oa::test::Ref search_arg{};
    uint32_t cell_x{};
    uint32_t cell_z{};
    int16_t search_origin_x{};
    int16_t search_origin_z{};
    oa::test::Ref search_probe{};
    oa::test::Ref search_grid{};
    uint8_t search_seat{};
    int32_t search_depth{};
    int16_t grid_span_x{};
    int16_t grid_span_z{};
    uint32_t grid_width{};
    uint32_t grid_height{};
    oa::test::Ref grid_classes{};
    uint32_t classes_words[32]{};
    int16_t probe_cell_x{};
    int16_t probe_cell_z{};
    uint16_t sight_words[64]{};
    uint16_t plots_c0_0_ground{};
    uint16_t plots_c0_0_marks{};
    uint16_t plots_c1_0_ground{};
    uint16_t plots_c1_0_marks{};
    uint16_t plots_c2_0_ground{};
    uint16_t plots_c2_0_marks{};
    uint16_t plots_c3_0_ground{};
    uint16_t plots_c3_0_marks{};
    uint16_t plots_c4_0_ground{};
    uint16_t plots_c4_0_marks{};
    uint16_t plots_c5_0_ground{};
    uint16_t plots_c5_0_marks{};
    uint16_t plots_c6_0_ground{};
    uint16_t plots_c6_0_marks{};
    uint16_t plots_c7_0_ground{};
    uint16_t plots_c7_0_marks{};
    uint16_t plots_c0_1_ground{};
    uint16_t plots_c0_1_marks{};
    uint16_t plots_c1_1_ground{};
    uint16_t plots_c1_1_marks{};
    uint16_t plots_c2_1_ground{};
    uint16_t plots_c2_1_marks{};
    uint16_t plots_c3_1_ground{};
    uint16_t plots_c3_1_marks{};
    uint16_t plots_c4_1_ground{};
    uint16_t plots_c4_1_marks{};
    uint16_t plots_c5_1_ground{};
    uint16_t plots_c5_1_marks{};
    uint16_t plots_c6_1_ground{};
    uint16_t plots_c6_1_marks{};
    uint16_t plots_c7_1_ground{};
    uint16_t plots_c7_1_marks{};
    uint16_t plots_c0_2_ground{};
    uint16_t plots_c0_2_marks{};
    uint16_t plots_c1_2_ground{};
    uint16_t plots_c1_2_marks{};
    uint16_t plots_c2_2_ground{};
    uint16_t plots_c2_2_marks{};
    uint16_t plots_c3_2_ground{};
    uint16_t plots_c3_2_marks{};
    uint16_t plots_c4_2_ground{};
    uint16_t plots_c4_2_marks{};
    uint16_t plots_c5_2_ground{};
    uint16_t plots_c5_2_marks{};
    uint16_t plots_c6_2_ground{};
    uint16_t plots_c6_2_marks{};
    uint16_t plots_c7_2_ground{};
    uint16_t plots_c7_2_marks{};
    uint16_t plots_c0_3_ground{};
    uint16_t plots_c0_3_marks{};
    uint16_t plots_c1_3_ground{};
    uint16_t plots_c1_3_marks{};
    uint16_t plots_c2_3_ground{};
    uint16_t plots_c2_3_marks{};
    uint16_t plots_c3_3_ground{};
    uint16_t plots_c3_3_marks{};
    uint16_t plots_c4_3_ground{};
    uint16_t plots_c4_3_marks{};
    uint16_t plots_c5_3_ground{};
    uint16_t plots_c5_3_marks{};
    uint16_t plots_c6_3_ground{};
    uint16_t plots_c6_3_marks{};
    uint16_t plots_c7_3_ground{};
    uint16_t plots_c7_3_marks{};
    uint16_t plots_c0_4_ground{};
    uint16_t plots_c0_4_marks{};
    uint16_t plots_c1_4_ground{};
    uint16_t plots_c1_4_marks{};
    uint16_t plots_c2_4_ground{};
    uint16_t plots_c2_4_marks{};
    uint16_t plots_c3_4_ground{};
    uint16_t plots_c3_4_marks{};
    uint16_t plots_c4_4_ground{};
    uint16_t plots_c4_4_marks{};
    uint16_t plots_c5_4_ground{};
    uint16_t plots_c5_4_marks{};
    uint16_t plots_c6_4_ground{};
    uint16_t plots_c6_4_marks{};
    uint16_t plots_c7_4_ground{};
    uint16_t plots_c7_4_marks{};
    uint16_t plots_c0_5_ground{};
    uint16_t plots_c0_5_marks{};
    uint16_t plots_c1_5_ground{};
    uint16_t plots_c1_5_marks{};
    uint16_t plots_c2_5_ground{};
    uint16_t plots_c2_5_marks{};
    uint16_t plots_c3_5_ground{};
    uint16_t plots_c3_5_marks{};
    uint16_t plots_c4_5_ground{};
    uint16_t plots_c4_5_marks{};
    uint16_t plots_c5_5_ground{};
    uint16_t plots_c5_5_marks{};
    uint16_t plots_c6_5_ground{};
    uint16_t plots_c6_5_marks{};
    uint16_t plots_c7_5_ground{};
    uint16_t plots_c7_5_marks{};
    uint16_t plots_c0_6_ground{};
    uint16_t plots_c0_6_marks{};
    uint16_t plots_c1_6_ground{};
    uint16_t plots_c1_6_marks{};
    uint16_t plots_c2_6_ground{};
    uint16_t plots_c2_6_marks{};
    uint16_t plots_c3_6_ground{};
    uint16_t plots_c3_6_marks{};
    uint16_t plots_c4_6_ground{};
    uint16_t plots_c4_6_marks{};
    uint16_t plots_c5_6_ground{};
    uint16_t plots_c5_6_marks{};
    uint16_t plots_c6_6_ground{};
    uint16_t plots_c6_6_marks{};
    uint16_t plots_c7_6_ground{};
    uint16_t plots_c7_6_marks{};
    uint16_t plots_c0_7_ground{};
    uint16_t plots_c0_7_marks{};
    uint16_t plots_c1_7_ground{};
    uint16_t plots_c1_7_marks{};
    uint16_t plots_c2_7_ground{};
    uint16_t plots_c2_7_marks{};
    uint16_t plots_c3_7_ground{};
    uint16_t plots_c3_7_marks{};
    uint16_t plots_c4_7_ground{};
    uint16_t plots_c4_7_marks{};
    uint16_t plots_c5_7_ground{};
    uint16_t plots_c5_7_marks{};
    uint16_t plots_c6_7_ground{};
    uint16_t plots_c6_7_marks{};
    uint16_t plots_c7_7_ground{};
    uint16_t plots_c7_7_marks{};
    uint32_t pool_u0_flags{};
    uint8_t pool_u0_seat{};
    oa::test::Ref pool_u0_def{};
    uint32_t pool_u1_flags{};
    uint8_t pool_u1_seat{};
    oa::test::Ref pool_u1_def{};
    uint32_t pool_u2_flags{};
    uint8_t pool_u2_seat{};
    oa::test::Ref pool_u2_def{};
    uint32_t pool_u3_flags{};
    uint8_t pool_u3_seat{};
    oa::test::Ref pool_u3_def{};
    uint32_t pool_u4_flags{};
    uint8_t pool_u4_seat{};
    oa::test::Ref pool_u4_def{};
    uint32_t pool_u5_flags{};
    uint8_t pool_u5_seat{};
    oa::test::Ref pool_u5_def{};
    uint32_t gdef_caps{};
    uint32_t head_occupied{};
    uint8_t head_status{};
    oa::test::Ref squad_head{};
    uint8_t squad_fallback{};
    uint8_t ready_a_primary{};
    uint8_t ready_b_secondary{};
    oa::test::Ref ready_a{};
    oa::test::Ref ready_b{};
    int32_t game_width{};
    int32_t game_height{};
    oa::test::Ref game_sight{};
    oa::test::Ref game_plots{};
    oa::test::Ref game_pool_begin{};
    oa::test::Ref game_pool_end{};
    oa::test::Ref game_squad0{};
    oa::test::Ref game_squad1{};
    oa::test::Ref game_squad2{};
    oa::test::Ref gamep{};
    oa::test::Ref readyp{};
    uint32_t result{};
    /// Index into classify_search_cell_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ClassifySearchCellCalled : uint8_t { classify_search_cell_calls_occupied };

inline const auto& classify_search_cell_cases = reference_file.cases<ClassifySearchCellCase, 33>("classify_search_cell");
inline const auto& classify_search_cell_calls = reference_file.calls<ClassifySearchCellCalled, 4, 5>("classify_search_cell");

// clang-format on

// clang-format off
enum SimPickNearbySlotBuffer : int8_t { sim_pick_nearby_slot_units, sim_pick_nearby_slot_motion, sim_pick_nearby_slot_adef, sim_pick_nearby_slot_tdef0, sim_pick_nearby_slot_tdef1, sim_pick_nearby_slot_wdef0, sim_pick_nearby_slot_wdef1, sim_pick_nearby_slot_wlive0, sim_pick_nearby_slot_wlive1, sim_pick_nearby_slot_beh, sim_pick_nearby_slot_vt, sim_pick_nearby_slot_owner, sim_pick_nearby_slot_cat, sim_pick_nearby_slot_catself, sim_pick_nearby_slot_cat1, sim_pick_nearby_slot_glist, sim_pick_nearby_slot_rdy, sim_pick_nearby_slot_rdyp, sim_pick_nearby_slot_seedbox, sim_pick_nearby_slot_point };

struct SimPickNearbySlotCase {
    const char* name{};
    oa::test::Ref unit_arg{};
    uint32_t slot{};
    uint32_t use_range{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_live0{};
    oa::test::Ref units_u0_live1{};
    uint32_t units_u0_x{};
    uint32_t units_u0_z{};
    uint16_t units_u0_heading{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_owner{};
    uint8_t units_u0_seat{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_type{};
    uint32_t units_u1_x{};
    uint32_t units_u1_z{};
    oa::test::Ref units_u1_def{};
    /// Bit pattern.
    uint32_t units_u1_build{};
    uint16_t units_u1_activity{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_type{};
    uint32_t units_u2_x{};
    uint32_t units_u2_z{};
    oa::test::Ref units_u2_def{};
    /// Bit pattern.
    uint32_t units_u2_build{};
    uint16_t units_u2_activity{};
    uint32_t units_u2_flags{};
    uint16_t units_u3_type{};
    uint32_t units_u3_x{};
    uint32_t units_u3_z{};
    oa::test::Ref units_u3_def{};
    /// Bit pattern.
    uint32_t units_u3_build{};
    uint16_t units_u3_activity{};
    uint32_t units_u3_flags{};
    uint16_t motion_marks{};
    uint32_t adef_traits{};
    uint32_t adef_caps{};
    uint32_t adef_special{};
    int16_t adef_sight{};
    uint16_t adef_turn{};
    int32_t adef_water{};
    int32_t adef_road{};
    oa::test::Ref adef_cat0{};
    oa::test::Ref adef_cat1{};
    oa::test::Ref adef_cat_self{};
    oa::test::Ref adef_weapon0{};
    oa::test::Ref adef_weapon1{};
    uint32_t tdef0_traits{};
    uint32_t tdef0_caps{};
    uint32_t tdef0_special{};
    uint32_t tdef1_traits{};
    uint32_t tdef1_caps{};
    uint32_t tdef1_special{};
    oa::test::Ref wdef0_beh{};
    uint32_t wdef0_flags{};
    oa::test::Ref wdef1_beh{};
    uint32_t wdef1_flags{};
    oa::test::Ref wlive0_beh{};
    uint32_t wlive0_flags{};
    oa::test::Ref wlive1_beh{};
    uint32_t wlive1_flags{};
    oa::test::Ref beh_vt{};
    uint32_t vt_extra{};
    uint32_t vt_stone{};
    uint32_t vt_freeze{};
    uint32_t vt_hold{};
    uint32_t owner_occupied{};
    uint8_t owner_status{};
    uint32_t cat_w[4]{};
    uint32_t catself_w[4]{};
    uint32_t cat1_w[4]{};
    oa::test::Ref glist_refs[3]{};
    uint8_t rdy_block{};
    oa::test::Ref rdyp_p{};
    uint32_t seedbox_state{};
    oa::test::Ref readyp{};
    uint32_t seed{};
    oa::test::Ref result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into sim_pick_nearby_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SimPickNearbySlotCalled : uint8_t { sim_pick_nearby_slot_calls_gather, sim_pick_nearby_slot_calls_range, sim_pick_nearby_slot_calls_damage, sim_pick_nearby_slot_calls_min_range, sim_pick_nearby_slot_calls_divisor, sim_pick_nearby_slot_calls_heading, sim_pick_nearby_slot_calls_release, sim_pick_nearby_slot_calls_extra, sim_pick_nearby_slot_calls_stone, sim_pick_nearby_slot_calls_freeze, sim_pick_nearby_slot_calls_hold };

inline const auto& sim_pick_nearby_slot_cases = reference_file.cases<SimPickNearbySlotCase, 35>("sim_pick_nearby_slot");
inline const auto& sim_pick_nearby_slot_calls = reference_file.calls<SimPickNearbySlotCalled, 5, 725>("sim_pick_nearby_slot");

// clang-format on

// clang-format off
enum SimPickNearbySlotCrowdBuffer : int8_t { sim_pick_nearby_slot_crowd_units, sim_pick_nearby_slot_crowd_motion, sim_pick_nearby_slot_crowd_adef, sim_pick_nearby_slot_crowd_tdef0, sim_pick_nearby_slot_crowd_tdef1, sim_pick_nearby_slot_crowd_wdef0, sim_pick_nearby_slot_crowd_wdef1, sim_pick_nearby_slot_crowd_wlive0, sim_pick_nearby_slot_crowd_wlive1, sim_pick_nearby_slot_crowd_beh, sim_pick_nearby_slot_crowd_vt, sim_pick_nearby_slot_crowd_owner, sim_pick_nearby_slot_crowd_cat, sim_pick_nearby_slot_crowd_catself, sim_pick_nearby_slot_crowd_cat1, sim_pick_nearby_slot_crowd_glist, sim_pick_nearby_slot_crowd_rdy, sim_pick_nearby_slot_crowd_rdyp, sim_pick_nearby_slot_crowd_seedbox, sim_pick_nearby_slot_crowd_point };

struct SimPickNearbySlotCrowdCase {
    const char* name{};
    oa::test::Ref unit_arg{};
    uint32_t slot{};
    uint32_t use_range{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_live0{};
    oa::test::Ref units_u0_live1{};
    uint32_t units_u0_x{};
    uint32_t units_u0_z{};
    uint16_t units_u0_heading{};
    oa::test::Ref units_u0_def{};
    oa::test::Ref units_u0_owner{};
    uint8_t units_u0_seat{};
    uint32_t units_u0_flags{};
    oa::test::Ref units_u1_def{};
    uint32_t units_u1_flags{};
    oa::test::Ref units_u2_def{};
    uint32_t units_u2_flags{};
    oa::test::Ref units_u3_def{};
    uint32_t units_u3_flags{};
    oa::test::Ref units_u4_def{};
    uint32_t units_u4_flags{};
    oa::test::Ref units_u5_def{};
    uint32_t units_u5_flags{};
    oa::test::Ref units_u6_def{};
    uint32_t units_u6_flags{};
    oa::test::Ref units_u7_def{};
    uint32_t units_u7_flags{};
    oa::test::Ref units_u8_def{};
    uint32_t units_u8_flags{};
    oa::test::Ref units_u9_def{};
    uint32_t units_u9_flags{};
    oa::test::Ref units_u10_def{};
    uint32_t units_u10_flags{};
    oa::test::Ref units_u11_def{};
    uint32_t units_u11_flags{};
    oa::test::Ref units_u12_def{};
    uint32_t units_u12_flags{};
    oa::test::Ref units_u13_def{};
    uint32_t units_u13_flags{};
    oa::test::Ref units_u14_def{};
    uint32_t units_u14_flags{};
    oa::test::Ref units_u15_def{};
    uint32_t units_u15_flags{};
    oa::test::Ref units_u16_def{};
    uint32_t units_u16_flags{};
    oa::test::Ref units_u17_def{};
    uint32_t units_u17_flags{};
    oa::test::Ref units_u18_def{};
    uint32_t units_u18_flags{};
    oa::test::Ref units_u19_def{};
    uint32_t units_u19_flags{};
    oa::test::Ref units_u20_def{};
    uint32_t units_u20_flags{};
    oa::test::Ref units_u21_def{};
    uint32_t units_u21_flags{};
    oa::test::Ref units_u22_def{};
    uint32_t units_u22_flags{};
    oa::test::Ref units_u23_def{};
    uint32_t units_u23_flags{};
    oa::test::Ref units_u24_def{};
    uint32_t units_u24_flags{};
    oa::test::Ref units_u25_def{};
    uint32_t units_u25_flags{};
    oa::test::Ref units_u26_def{};
    uint32_t units_u26_flags{};
    oa::test::Ref units_u27_def{};
    uint32_t units_u27_flags{};
    oa::test::Ref units_u28_def{};
    uint32_t units_u28_flags{};
    oa::test::Ref units_u29_def{};
    uint32_t units_u29_flags{};
    oa::test::Ref units_u30_def{};
    uint32_t units_u30_flags{};
    oa::test::Ref units_u31_def{};
    uint32_t units_u31_flags{};
    oa::test::Ref units_u32_def{};
    uint32_t units_u32_flags{};
    oa::test::Ref units_u33_def{};
    uint32_t units_u33_flags{};
    oa::test::Ref units_u34_def{};
    uint32_t units_u34_flags{};
    oa::test::Ref units_u35_def{};
    uint32_t units_u35_flags{};
    oa::test::Ref units_u36_def{};
    uint32_t units_u36_flags{};
    oa::test::Ref units_u37_def{};
    uint32_t units_u37_flags{};
    oa::test::Ref units_u38_def{};
    uint32_t units_u38_flags{};
    oa::test::Ref units_u39_def{};
    uint32_t units_u39_flags{};
    oa::test::Ref units_u40_def{};
    uint32_t units_u40_flags{};
    oa::test::Ref units_u41_def{};
    uint32_t units_u41_flags{};
    oa::test::Ref units_u42_def{};
    uint32_t units_u42_flags{};
    oa::test::Ref units_u43_def{};
    uint32_t units_u43_flags{};
    oa::test::Ref units_u44_def{};
    uint32_t units_u44_flags{};
    oa::test::Ref units_u45_def{};
    uint32_t units_u45_flags{};
    oa::test::Ref units_u46_def{};
    uint32_t units_u46_flags{};
    oa::test::Ref units_u47_def{};
    uint32_t units_u47_flags{};
    oa::test::Ref units_u48_def{};
    uint32_t units_u48_flags{};
    oa::test::Ref units_u49_def{};
    uint32_t units_u49_flags{};
    oa::test::Ref units_u50_def{};
    uint32_t units_u50_flags{};
    oa::test::Ref units_u51_def{};
    uint32_t units_u51_flags{};
    uint16_t motion_marks{};
    uint32_t adef_traits{};
    uint32_t adef_caps{};
    uint32_t adef_special{};
    int16_t adef_sight{};
    uint16_t adef_turn{};
    int32_t adef_water{};
    int32_t adef_road{};
    oa::test::Ref adef_cat0{};
    oa::test::Ref adef_cat1{};
    oa::test::Ref adef_cat_self{};
    oa::test::Ref adef_weapon0{};
    oa::test::Ref adef_weapon1{};
    uint32_t tdef0_traits{};
    uint32_t tdef0_caps{};
    uint32_t tdef0_special{};
    uint32_t tdef1_traits{};
    uint32_t tdef1_caps{};
    uint32_t tdef1_special{};
    oa::test::Ref wdef0_beh{};
    uint32_t wdef0_flags{};
    oa::test::Ref wdef1_beh{};
    uint32_t wdef1_flags{};
    oa::test::Ref wlive0_beh{};
    uint32_t wlive0_flags{};
    oa::test::Ref wlive1_beh{};
    uint32_t wlive1_flags{};
    oa::test::Ref beh_vt{};
    uint32_t vt_extra{};
    uint32_t vt_stone{};
    uint32_t vt_freeze{};
    uint32_t vt_hold{};
    uint32_t owner_occupied{};
    uint8_t owner_status{};
    uint32_t cat_w[4]{};
    uint32_t catself_w[4]{};
    uint32_t cat1_w[4]{};
    oa::test::Ref glist_refs[64]{};
    uint8_t rdy_block{};
    oa::test::Ref rdyp_p{};
    uint32_t seedbox_state{};
    oa::test::Ref result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into sim_pick_nearby_slot_crowd_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SimPickNearbySlotCrowdCalled : uint8_t { sim_pick_nearby_slot_crowd_calls_gather, sim_pick_nearby_slot_crowd_calls_range, sim_pick_nearby_slot_crowd_calls_damage, sim_pick_nearby_slot_crowd_calls_min_range, sim_pick_nearby_slot_crowd_calls_divisor, sim_pick_nearby_slot_crowd_calls_heading, sim_pick_nearby_slot_crowd_calls_release, sim_pick_nearby_slot_crowd_calls_extra, sim_pick_nearby_slot_crowd_calls_stone, sim_pick_nearby_slot_crowd_calls_freeze, sim_pick_nearby_slot_crowd_calls_hold };

inline const auto& sim_pick_nearby_slot_crowd_cases = reference_file.cases<SimPickNearbySlotCrowdCase, 1>("sim_pick_nearby_slot_crowd");
inline const auto& sim_pick_nearby_slot_crowd_calls = reference_file.calls<SimPickNearbySlotCrowdCalled, 5, 354>("sim_pick_nearby_slot_crowd");

// clang-format on

// ---------------------------------------------------------------------------------------------
// Units listed on a seat's picture, and the walks over them.
// ---------------------------------------------------------------------------------------------

#define OA_SIX(c, field)                                                                           \
    {(c).units_u0_##field,                                                                         \
     (c).units_u1_##field,                                                                         \
     (c).units_u2_##field,                                                                         \
     (c).units_u3_##field,                                                                         \
     (c).units_u4_##field,                                                                         \
     (c).units_u5_##field}

/// Six units the way a recorded case puts them.
template <typename Case>
struct UnitScene {
    KingdomsUnit units[6]{};

    explicit UnitScene(const Case& c) {
        const uint16_t types[6] = OA_SIX(c, type);
        const uint32_t xs[6] = OA_SIX(c, x);
        const uint32_t zs[6] = OA_SIX(c, z);
        const uint32_t flags[6] = OA_SIX(c, flags);
        for (int index = 0; index < 6; ++index) {
            units[index].type_index = types[index];
            units[index].pos_x = static_cast<int32_t>(xs[index]);
            units[index].pos_z = static_cast<int32_t>(zs[index]);
            units[index].flags = flags[index];
        }
    }
};

/// Entries between a list's two recorded ends.
template <typename Ref>
int32_t listed_count(const Ref& begin, const Ref& end) {
    if (begin.buffer < 0)
        return 0;
    return static_cast<int32_t>((end.offset - begin.offset) / 4);
}

/// One recorded list as the engine holds it: pointers to the scene's units.
template <typename Scene, typename Ref>
void load_list(
    NearbyUnitList& list,
    KingdomsUnit** storage,
    Scene& scene,
    const Ref* refs,
    const Ref& begin,
    const Ref& end
) {
    // Every recorded entry is kept, so one past the count is a real unit when the program's list
    // had one there.
    for (int32_t index = 0; index < 6; ++index) {
        const int unit = unit_of(refs[index]);
        storage[index] = unit < 0 ? nullptr : &scene.units[unit];
    }
    list.units = storage;
    list.count = listed_count(begin, end);
    list.capacity = 6;
}

void check_any_unit_cases() {
    for (const auto& c : any_unit_inside_radius_cases) {
        UnitScene scene(c);
        KingdomsUnit* primary[6] = {};
        SeatPicture picture{};
        load_list(picture.primary, primary, scene, c.list_refs, c.picture_begin, c.picture_end);
        SeatPicture* seats[11] = {};
        seats[0] = &picture;
        seats[9] = &picture;
        seats[10] = &picture;
        const WorldPoint point{static_cast<int32_t>(c.point_x), 0, static_cast<int32_t>(c.point_z)};
        const int32_t found =
            orders::any_unit_inside_radius(static_cast<int32_t>(c.seat), point, c.radius, seats);
        OA_CHECK(static_cast<uint8_t>(found) == c.result);
        if (static_cast<uint8_t>(found) != c.result)
            std::fprintf(stderr, "any_unit_inside_radius: %s\n", c.name);
    }
}

/// What a gather appended, read from the bytes the recording changed in the output store.
template <typename Case, typename Change>
std::vector<int>
recorded_appended(const Case& c, const Change* changes, int8_t store_buffer, int32_t already) {
    uint8_t bytes[32] = {};
    for (int slot = 0; slot < already; ++slot) {
        const uint32_t address =
            k_recorded_units_base + static_cast<uint32_t>(c.store_slots[slot].offset);
        std::memcpy(bytes + 4 * slot, &address, 4);
    }
    for (uint32_t index = 0; index < c.change_count; ++index) {
        const Change& change = changes[c.first_change + index];
        if (change.buffer == store_buffer && change.offset < 32)
            bytes[change.offset] = change.value;
    }
    std::vector<int> appended;
    for (int slot = already; slot < 8; ++slot) {
        uint32_t address = 0;
        std::memcpy(&address, bytes + 4 * slot, 4);
        if (address == 0)
            break;
        const uint32_t from_base = address - k_recorded_units_base;
        OA_CHECK(from_base % k_unit_bytes == 0);
        appended.push_back(static_cast<int>(from_base / k_unit_bytes));
    }
    return appended;
}

/// The picture of a recorded gather case: four lists over six units, with the program's list
/// offsets: primary, then third, second and yard.
template <typename Case>
struct GatherScene : UnitScene<Case> {
    KingdomsUnit* store[4][6]{};
    SeatPicture picture{};
    KingdomsUnit* out_store[8]{};
    NearbyUnitList out{};
    int32_t already = 0;

    explicit GatherScene(const Case& c) : UnitScene<Case>(c) {
        load_list(
            picture.primary,
            store[0],
            *this,
            c.list_refs,
            c.picture_primary_begin,
            c.picture_primary_end
        );
        load_list(
            picture.third, store[1], *this, c.list3_refs, c.picture_third_begin, c.picture_third_end
        );
        load_list(
            picture.second,
            store[2],
            *this,
            c.list2_refs,
            c.picture_second_begin,
            c.picture_second_end
        );
        load_list(
            picture.yard, store[3], *this, c.list4_refs, c.picture_yard_begin, c.picture_yard_end
        );
        picture.second_list_flag = static_cast<int32_t>(c.picture_flag);
        already = listed_count(c.outvec_begin, c.outvec_end);
        for (int32_t slot = 0; slot < already; ++slot)
            out_store[slot] = &this->units[unit_of(c.store_slots[slot])];
        out = NearbyUnitList{out_store, already, 8};
    }
};

template <typename Case, typename Change>
void check_gather_outcome(
    const char* routine,
    const Case& c,
    const Change* changes,
    int8_t store_buffer,
    GatherScene<Case>& scene
) {
    const std::vector<int> expected = recorded_appended(c, changes, store_buffer, scene.already);
    bool same = scene.out.count == scene.already + static_cast<int32_t>(expected.size());
    OA_CHECK(same);
    for (std::size_t index = 0; same && index < expected.size(); ++index) {
        const KingdomsUnit* appended = scene.out_store[scene.already + static_cast<int32_t>(index)];
        same = appended == &scene.units[expected[index]];
        OA_CHECK(same);
    }
    if (!same)
        std::fprintf(stderr, "%s: %s\n", routine, c.name);
}

void check_insert_sorted_cases() {
    for (const auto& c : gather_insert_cases) {
        GatherScene scene(c);
        SeatPicture* seats[11] = {};
        seats[0] = &scene.picture;
        seats[9] = &scene.picture;
        const WorldPoint point{static_cast<int32_t>(c.point_x), 0, static_cast<int32_t>(c.point_z)};
        orders::sim_insert_sorted(
            static_cast<int32_t>(c.seat), point, static_cast<int32_t>(c.radius), 7, scene.out, seats
        );
        check_gather_outcome(
            "sim_insert_sorted", c, gather_insert_changes, gather_insert_store, scene
        );
    }
}

void check_third_list_cases() {
    for (const auto& c : gather_third_cases) {
        GatherScene scene(c);
        SeatPicture* seats[11] = {};
        seats[0] = &scene.picture;
        seats[9] = &scene.picture;
        const WorldPoint point{static_cast<int32_t>(c.point_x), 0, static_cast<int32_t>(c.point_z)};
        orders::append_third_list_inside_radius(
            static_cast<int32_t>(c.seat), point, static_cast<int32_t>(c.radius), 7, scene.out, seats
        );
        check_gather_outcome(
            "append_third_list_inside_radius", c, gather_third_changes, gather_third_store, scene
        );
    }
}

void check_reader_cases() {
    SeatPicture picture{};
    SeatPicture* seats[11] = {&picture};
    for (const auto& c : read_picture_build_dword_cases) {
        picture.build_dword = static_cast<int32_t>(c.picture_v);
        OA_CHECK(orders::read_picture_build_dword(0, seats) == c.result);
    }
    auto game = std::make_unique<KingdomsGame>();
}

// ---------------------------------------------------------------------------------------------
// Build weights, the build drawn from a list, and the snapped cell.
// ---------------------------------------------------------------------------------------------

/// Answers the limit call as the recording's stub did, in the order of the recorded calls, and
/// keeps what it was asked.
struct LimitReplay {
    const int64_t* results = nullptr;
    const uint32_t* seats = nullptr;
    int32_t total = 0;
    int32_t next = 0;
    uint32_t asked_seat[16]{};
    uint32_t asked_type[16]{};
    uint32_t asked_limit[16]{};
    NearbyHooks hooks{};

    LimitReplay() {
        hooks.context = this;
        hooks.type_limit = &LimitReplay::on_limit;
    }

    static int32_t on_limit(void* ctx, int32_t seat, uint32_t type_id, int32_t limit_word) {
        auto* self = static_cast<LimitReplay*>(ctx);
        if (self->next >= 16 || self->next >= self->total)
            return 0x5a5a5a5a;
        const int32_t at = self->next++;
        self->asked_seat[at] = static_cast<uint32_t>(seat);
        self->asked_type[at] = type_id;
        self->asked_limit[at] = static_cast<uint32_t>(limit_word);
        return static_cast<int32_t>(self->results[at]);
    }
};

void check_build_weight_cases() {
    for (const auto& c : build_type_weight_cases) {
        int16_t limits[6]{};
        uint8_t counts[6]{};
        int8_t priorities[6]{};
        for (int index = 0; index < 6; ++index) {
            limits[index] = c.limits_vals[index];
            counts[index] = c.counts_vals[index];
            priorities[index] = c.prios_vals[index];
        }
        SeatPicture picture{};
        picture.limits = limits;
        picture.limit_counts = counts;
        picture.priorities = priorities;
        SeatPicture* seats[11] = {&picture};
        int64_t results[16]{};
        LimitReplay replay;
        replay.results = results;
        replay.total = static_cast<int32_t>(c.call_count);
        for (uint32_t call = 0; call < c.call_count; ++call)
            results[call] = build_type_weight_calls[c.first_call + call].result.offset;
        const int32_t weight =
            orders::build_type_weight(static_cast<int32_t>(c.seat), c.type_id, seats, replay.hooks);
        OA_CHECK(weight == c.result);
        OA_CHECK(replay.next == 1 && c.call_count == 1);
        const auto& asked = build_type_weight_calls[c.first_call];
        OA_CHECK(replay.asked_seat[0] == static_cast<uint32_t>(asked.arguments[0].offset));
        OA_CHECK(replay.asked_type[0] == static_cast<uint32_t>(asked.arguments[1].offset));
        OA_CHECK(replay.asked_limit[0] == static_cast<uint32_t>(asked.arguments[2].offset));
        if (weight != c.result)
            std::fprintf(stderr, "build_type_weight: %s\n", c.name);
    }
}

/// A factory, five definitions and the lists the build draw reads, as a recorded case has them.
struct DrawWorld {
    KingdomsUnitDef factory_def{};
    KingdomsUnitDef defs[5]{};
    uint16_t entries[8]{};
    int entries_calls = 0;
    uint8_t yes_mark = 0;
    uint8_t no_mark = 0;
    char sides[11][4]{};
    int8_t def_yard[5]{};
    int8_t def_side[5]{};
    int8_t factory_side = 0;
    LimitReplay replay;

    DrawWorld() {
        replay.hooks.unit_definition = &DrawWorld::on_def;
        replay.hooks.build_entries = &DrawWorld::on_entries;
        replay.hooks.yard_mark = &DrawWorld::on_yard;
        replay.hooks.side_text = &DrawWorld::on_side;
        replay.hooks.context = this;
        replay.hooks.type_limit = &DrawWorld::on_limit;
    }

    static const KingdomsUnitDef* on_def(void* ctx, const KingdomsUnit&) {
        return &static_cast<DrawWorld*>(ctx)->factory_def;
    }

    static const uint16_t* on_entries(void* ctx, const KingdomsUnitDef&) {
        static_cast<DrawWorld*>(ctx)->entries_calls += 1;
        return static_cast<DrawWorld*>(ctx)->entries;
    }

    static const uint8_t* on_yard(void* ctx, const KingdomsUnitDef& definition) {
        auto* self = static_cast<DrawWorld*>(ctx);
        const int index = static_cast<int>(&definition - self->defs);
        if (self->def_yard[index] == 1)
            return &self->yes_mark;
        if (self->def_yard[index] == 2)
            return &self->no_mark;
        return nullptr;
    }

    static const char* on_side(void* ctx, const KingdomsUnitDef& definition) {
        auto* self = static_cast<DrawWorld*>(ctx);
        if (&definition == &self->factory_def)
            return self->sides[self->factory_side];
        return self->sides[self->def_side[&definition - self->defs]];
    }

    static int32_t on_limit(void* ctx, int32_t seat, uint32_t type_id, int32_t limit_word) {
        return LimitReplay::on_limit(
            &static_cast<DrawWorld*>(ctx)->replay, seat, type_id, limit_word
        );
    }
};

void check_build_draw_cases() {
    for (const auto& c : draw_build_entry_cases) {
        DrawWorld world;
        const uint8_t side_bytes[11][4] = {
            {c.sa_b0, c.sa_b1, c.sa_b2, c.sa_b3},
            {c.sb_b0, c.sb_b1, c.sb_b2, c.sb_b3},
            {c.sc_b0, c.sc_b1, c.sc_b2, c.sc_b3},
            {c.sd_b0, c.sd_b1, c.sd_b2, c.sd_b3},
            {c.se_b0, c.se_b1, c.se_b2, c.se_b3},
            {c.sf_b0, c.sf_b1, c.sf_b2, c.sf_b3},
            {c.sg_b0, c.sg_b1, c.sg_b2, c.sg_b3},
            {c.sh_b0, c.sh_b1, c.sh_b2, c.sh_b3},
            {c.si_b0, c.si_b1, c.si_b2, c.si_b3},
            {c.sj_b0, c.sj_b1, c.sj_b2, c.sj_b3},
            {c.sk_b0, c.sk_b1, c.sk_b2, c.sk_b3}
        };
        for (int side = 0; side < 11; ++side)
            for (int byte = 0; byte < 4; ++byte)
                world.sides[side][byte] = static_cast<char>(side_bytes[side][byte]);
        const int8_t yard_buffers[5] = {
            c.defs_d0_yard.buffer,
            c.defs_d1_yard.buffer,
            c.defs_d2_yard.buffer,
            c.defs_d3_yard.buffer,
            c.defs_d4_yard.buffer
        };
        const int8_t side_buffers[5] = {
            c.defs_d0_side.buffer,
            c.defs_d1_side.buffer,
            c.defs_d2_side.buffer,
            c.defs_d3_side.buffer,
            c.defs_d4_side.buffer
        };
        for (int def = 0; def < 5; ++def) {
            world.def_yard[def] = yard_buffers[def] == draw_build_entry_yes  ? 1
                                  : yard_buffers[def] == draw_build_entry_no ? 2
                                                                             : 0;
            world.def_side[def] = static_cast<int8_t>(side_buffers[def] - draw_build_entry_sa);
        }
        world.factory_side = static_cast<int8_t>(c.fdef_side.buffer - draw_build_entry_sa);
        world.yes_mark = c.yes_mark;
        world.no_mark = c.no_mark;
        for (int entry = 0; entry < 8; ++entry)
            world.entries[entry] = c.entries_vals[entry];
        world.factory_def.build_list_a = static_cast<uint32_t>(c.fdef_count);
        int16_t limits[5]{};
        uint8_t counts[5]{};
        int8_t priorities[5]{};
        for (int index = 0; index < 5; ++index) {
            limits[index] = c.limits_vals[index];
            counts[index] = c.counts_vals[index];
            priorities[index] = c.prios_vals[index];
        }
        SeatPicture picture{};
        picture.limits = limits;
        picture.limit_counts = counts;
        picture.priorities = priorities;
        SeatPicture* seats[11] = {&picture};
        int64_t results[16]{};
        world.replay.results = results;
        world.replay.total = static_cast<int32_t>(c.call_count);
        for (uint32_t call = 0; call < c.call_count && call < 16; ++call)
            results[call] = draw_build_entry_calls[c.first_call + call].result.offset;
        uint32_t state = c.seedbox_state;
        const KingdomsUnit factory{};
        const int32_t drawn = orders::draw_build_entry(
            static_cast<int32_t>(c.seat),
            factory,
            static_cast<int32_t>(c.yard_selector),
            world.defs,
            seats,
            state,
            world.replay.hooks
        );
        OA_CHECK(static_cast<uint16_t>(drawn) == c.result);
        OA_CHECK(state == (c.seed_written ? c.seed_after : c.seedbox_state));
        OA_CHECK(world.replay.next == static_cast<int32_t>(c.call_count));
        // The program reads the entry list only when the factory has entries.
        OA_CHECK(world.entries_calls == (c.fdef_count > 0 ? 1 : 0));
        for (int32_t call = 0; call < world.replay.next; ++call) {
            const auto& asked = draw_build_entry_calls[c.first_call + static_cast<uint32_t>(call)];
            OA_CHECK(
                world.replay.asked_seat[call] == static_cast<uint32_t>(asked.arguments[0].offset)
            );
            OA_CHECK(
                (world.replay.asked_type[call] & 0xffffu) ==
                (static_cast<uint32_t>(asked.arguments[1].offset) & 0xffffu)
            );
            OA_CHECK(
                world.replay.asked_limit[call] == static_cast<uint32_t>(asked.arguments[2].offset)
            );
        }
        if (static_cast<uint16_t>(drawn) != c.result)
            std::fprintf(stderr, "draw_build_entry: %s\n", c.name);
    }
}

/// Answers the cell searches with the cell the recording had the stub write, and keeps what they
/// were asked.
struct SnapWorld {
    uint8_t mark = 0;
    bool has_yard = false;
    int64_t accept = 0;
    uint32_t written = 0;
    int feature_calls = 0;
    int yard_calls = 0;
    const WorldPoint* asked_origin{};
    uint32_t asked_cell = 0;
    NearbyHooks hooks{};

    SnapWorld() {
        hooks.context = this;
        hooks.yard_mark = &SnapWorld::on_yard;
        hooks.feature_cell = &SnapWorld::on_feature;
        hooks.yard_cell = &SnapWorld::on_yard_cell;
    }

    static const uint8_t* on_yard(void* ctx, const KingdomsUnitDef&) {
        auto* self = static_cast<SnapWorld*>(ctx);
        return self->has_yard ? &self->mark : nullptr;
    }

    static uint8_t on_feature(
        void* ctx, SeatPicture&, const KingdomsUnitDef&, const WorldPoint& origin, uint32_t& cell
    ) {
        auto* self = static_cast<SnapWorld*>(ctx);
        self->feature_calls += 1;
        self->asked_origin = &origin;
        self->asked_cell = cell;
        cell = self->written;
        return static_cast<uint8_t>(self->accept);
    }

    static uint8_t on_yard_cell(
        void* ctx, SeatPicture&, const KingdomsUnitDef&, const WorldPoint& origin, uint32_t& cell
    ) {
        auto* self = static_cast<SnapWorld*>(ctx);
        self->yard_calls += 1;
        self->asked_origin = &origin;
        self->asked_cell = cell;
        cell = self->written;
        return static_cast<uint8_t>(self->accept);
    }
};

void check_snap_cases() {
    for (const auto& c : snap_build_cell_cases) {
        SnapWorld world;
        world.has_yard = c.def_yard.buffer >= 0;
        world.mark = c.yardmap_mark;
        world.written = c.written_cell;
        const auto& call = snap_build_cell_calls[c.first_call];
        world.accept = call.result.offset;
        KingdomsUnitDef definition{};
        definition.footprint_x = c.def_footprint_x;
        definition.footprint_z = c.def_footprint_z;
        SeatPicture picture{};
        SeatPicture* seats[11] = {&picture};
        // The recorded output buffer started as 0xee bytes.
        WorldPoint out{
            static_cast<int32_t>(0xeeeeeeeeu),
            static_cast<int32_t>(0xeeeeeeeeu),
            static_cast<int32_t>(0xeeeeeeeeu)
        };
        const WorldPoint origin{c.origin_x, c.origin_y, c.origin_z};
        const auto result = orders::snap_build_cell(
            static_cast<int32_t>(c.seat), origin, c.cell, definition, out, seats, world.hooks
        );
        OA_CHECK(result == c.result);
        uint8_t bytes[12];
        std::memset(bytes, 0xee, sizeof bytes);
        for (uint32_t index = 0; index < c.change_count; ++index) {
            const auto& change = snap_build_cell_changes[c.first_change + index];
            bytes[change.offset] = change.value;
        }
        WorldPoint expected{};
        std::memcpy(&expected, bytes, sizeof bytes);
        OA_CHECK(out.x == expected.x && out.y == expected.y && out.z == expected.z);
        OA_CHECK(c.call_count == 1);
        const bool feature = call.called == snap_build_cell_calls_feature_cell;
        OA_CHECK(world.feature_calls == (feature ? 1 : 0));
        OA_CHECK(world.yard_calls == (feature ? 0 : 1));
        OA_CHECK(world.asked_origin == &origin);
        OA_CHECK(call.arguments[2].buffer == c.center.buffer);
        OA_CHECK(call.arguments[2].offset == c.center.offset);
        OA_CHECK(world.asked_cell == static_cast<uint32_t>(call.arguments[3].offset));
        if (out.x != expected.x || out.z != expected.z)
            std::fprintf(stderr, "snap_build_cell: %s\n", c.name);
    }
}

// ---------------------------------------------------------------------------------------------
// The class of one search cell.
// ---------------------------------------------------------------------------------------------

#define OA_PLOT_AT(c, plots, x, z)                                                                 \
    {                                                                                              \
        plots[16 * (z) + (x)].ground_unit = static_cast<uint16_t>((c).plots_c##x##_##z##_ground);  \
        plots[16 * (z) + (x)].marks = static_cast<uint16_t>((c).plots_c##x##_##z##_marks);         \
    }
#define OA_PLOT_ROW(c, plots, z)                                                                   \
    OA_PLOT_AT(c, plots, 0, z)                                                                     \
    OA_PLOT_AT(c, plots, 1, z)                                                                     \
    OA_PLOT_AT(c, plots, 2, z)                                                                     \
    OA_PLOT_AT(c, plots, 3, z)                                                                     \
    OA_PLOT_AT(c, plots, 4, z)                                                                     \
    OA_PLOT_AT(c, plots, 5, z)                                                                     \
    OA_PLOT_AT(c, plots, 6, z)                                                                     \
    OA_PLOT_AT(c, plots, 7, z)

/// Answers the definition of any pool unit with the recorded capability bits, and the occupied
/// cell probe with the recorded reply.
struct ClassifyWorld {
    KingdomsUnitDef gate_def{};
    int64_t occupied_reply = 0;
    int occupied_calls = 0;
    int32_t asked_x = 0;
    int32_t asked_y = -1;
    int32_t asked_z = 0;
    const SearchProbe* asked_probe = nullptr;
    NearbyHooks hooks{};

    ClassifyWorld() {
        hooks.context = this;
        hooks.unit_definition = &ClassifyWorld::on_def;
        hooks.occupied_cell = &ClassifyWorld::on_occupied;
    }

    static const KingdomsUnitDef* on_def(void* ctx, const KingdomsUnit&) {
        return &static_cast<ClassifyWorld*>(ctx)->gate_def;
    }

    static int32_t
    on_occupied(void* ctx, const SearchProbe& probe, int32_t x, int32_t y, int32_t z) {
        auto* self = static_cast<ClassifyWorld*>(ctx);
        self->occupied_calls += 1;
        self->asked_probe = &probe;
        self->asked_x = x;
        self->asked_y = y;
        self->asked_z = z;
        return static_cast<int32_t>(self->occupied_reply);
    }
};

void check_classify_cases() {
    auto game = std::make_unique<KingdomsGame>();
    for (const auto& c : classify_search_cell_cases) {
        ClassifyWorld world;
        world.gate_def.capability_flags = c.gdef_caps;
        if (c.call_count > 0)
            world.occupied_reply = classify_search_cell_calls[c.first_call].result.offset;
        CellSearch search{};
        search.origin_x = c.search_origin_x;
        search.origin_z = c.search_origin_z;
        search.probe = c.search_probe.buffer >= 0 ? 1u : 0u;
        search.grid = c.search_grid.buffer >= 0 ? 1u : 0u;
        search.seat = c.search_seat;
        search.depth = c.search_depth;
        SearchGrid grid{};
        grid.span_x = c.grid_span_x;
        grid.span_z = c.grid_span_z;
        grid.width = c.grid_width;
        grid.height = c.grid_height;
        grid.classes = c.grid_classes.buffer >= 0 ? 1u : 0u;
        SearchProbe probe{};
        probe.cell_x = c.probe_cell_x;
        probe.cell_z = c.probe_cell_z;
        map::MapPlot plots[256]{};
        OA_PLOT_ROW(c, plots, 0)
        OA_PLOT_ROW(c, plots, 1)
        OA_PLOT_ROW(c, plots, 2)
        OA_PLOT_ROW(c, plots, 3)
        OA_PLOT_ROW(c, plots, 4)
        OA_PLOT_ROW(c, plots, 5)
        OA_PLOT_ROW(c, plots, 6)
        OA_PLOT_ROW(c, plots, 7)
        const SearchViews views{c.classes_words, plots, c.sight_words};
        KingdomsUnit pool[6]{};
        const uint32_t pool_flags[6] = {
            c.pool_u0_flags,
            c.pool_u1_flags,
            c.pool_u2_flags,
            c.pool_u3_flags,
            c.pool_u4_flags,
            c.pool_u5_flags
        };
        const uint8_t pool_seats[6] = {
            c.pool_u0_seat,
            c.pool_u1_seat,
            c.pool_u2_seat,
            c.pool_u3_seat,
            c.pool_u4_seat,
            c.pool_u5_seat
        };
        for (int unit = 0; unit < 6; ++unit) {
            pool[unit].flags = pool_flags[unit];
            pool[unit].seat_byte = pool_seats[unit];
        }
        KingdomsUnit* pool_end = pool + unit_of(c.game_pool_end);
        game->map_tiles_x = c.game_width;
        game->map_tiles_y = c.game_height;
        game->players[0].squad_group = c.game_squad0.buffer >= 0 ? 1u : 0u;
        game->players[1].squad_group = c.game_squad1.buffer >= 0 ? 1u : 0u;
        game->players[2].squad_group = c.game_squad2.buffer >= 0 ? 1u : 0u;
        KingdomsPlayer head{};
        head.occupied = c.head_occupied;
        head.status = c.head_status;
        const ActivateGate squad{c.squad_head.buffer >= 0 ? &head : nullptr, c.squad_fallback};
        const ActivateReadiness ready{c.ready_b_secondary, c.ready_a_primary};
        const int32_t found = orders::classify_search_cell(
            search,
            grid,
            probe,
            views,
            static_cast<int32_t>(c.cell_x),
            static_cast<int32_t>(c.cell_z),
            77,
            *game,
            squad,
            ready,
            pool,
            pool_end,
            world.hooks
        );
        OA_CHECK(static_cast<uint32_t>(found) == c.result);
        OA_CHECK(world.occupied_calls == static_cast<int>(c.call_count));
        if (c.call_count == 1) {
            const auto& asked = classify_search_cell_calls[c.first_call];
            OA_CHECK(world.asked_probe == &probe);
            OA_CHECK(
                static_cast<uint32_t>(world.asked_x) ==
                static_cast<uint32_t>(asked.arguments[1].offset)
            );
            OA_CHECK(world.asked_y == 0);
            OA_CHECK(
                static_cast<uint32_t>(world.asked_z) ==
                static_cast<uint32_t>(asked.arguments[3].offset)
            );
        }
        if (static_cast<uint32_t>(found) != c.result)
            std::fprintf(stderr, "classify_search_cell: %s\n", c.name);
    }
}

// ---------------------------------------------------------------------------------------------
// The target picker.
// ---------------------------------------------------------------------------------------------

/// The routines the recording stubbed, in the order the description lists them.
enum PickCalled : int {
    pick_gather,
    pick_range,
    pick_damage,
    pick_min_range,
    pick_divisor,
    pick_heading,
    pick_release,
    pick_extra,
    pick_stone,
    pick_freeze,
    pick_hold,
    pick_kinds
};

static_assert(static_cast<int>(sim_pick_nearby_slot_calls_gather) == pick_gather);
static_assert(static_cast<int>(sim_pick_nearby_slot_calls_hold) == pick_hold);
static_assert(static_cast<int>(sim_pick_nearby_slot_crowd_calls_gather) == pick_gather);
static_assert(static_cast<int>(sim_pick_nearby_slot_crowd_calls_hold) == pick_hold);

/// One question asked of the picker's hooks: which, about which units, and the slot word.
struct PickEvent {
    int kind = 0;
    int first = -1;
    int second = -1;
    int64_t slot = -1;

    bool operator==(const PickEvent&) const = default;
};

/// The picker's surroundings. The hooks answer as the recording's stubs did, in order, and keep
/// what they were asked.
struct PickWorld {
    KingdomsUnit units[64]{};
    KingdomsUnitDef attacker_def{};
    KingdomsUnitDef target_defs[2]{};
    int8_t target_def[64]{};
    KingdomsWeapon defined[2]{};
    KingdomsWeapon live[2]{};
    bool has_weapon[2]{true, true};
    KingdomsPlayer owner{};
    uint32_t words[4][4]{};
    uint16_t marks = 0;
    std::vector<int64_t> replies[pick_kinds];
    std::size_t used[pick_kinds]{};
    std::vector<PickEvent> trace;
    NearbyHooks hooks{};

    PickWorld() {
        hooks.context = this;
        hooks.unit_definition = &PickWorld::on_def;
        hooks.defined_weapon = &PickWorld::on_defined;
        hooks.slot_weapon = &PickWorld::on_slot;
        hooks.unit_owner = &PickWorld::on_owner;
        hooks.motion_marks = &PickWorld::on_marks;
        hooks.category_words = &PickWorld::on_categories;
        hooks.behavior_extra = &PickWorld::on_extra;
        hooks.behavior_stone = &PickWorld::on_stone;
        hooks.behavior_freeze = &PickWorld::on_freeze;
        hooks.behavior_hold = &PickWorld::on_hold;
        hooks.weapon_range = &PickWorld::on_range;
        hooks.weapon_damage = &PickWorld::on_damage;
        hooks.weapon_min_range = &PickWorld::on_min_range;
        hooks.damage_divisor = &PickWorld::on_divisor;
        hooks.heading_between = &PickWorld::on_heading;
    }

    int index_of(const KingdomsUnit& unit) const { return static_cast<int>(&unit - units); }

    int64_t reply(int kind) {
        if (used[kind] >= replies[kind].size()) {
            OA_CHECK(false);
            return 0;
        }
        return replies[kind][used[kind]++];
    }

    static const KingdomsUnitDef* on_def(void* ctx, const KingdomsUnit& unit) {
        auto* self = static_cast<PickWorld*>(ctx);
        const int index = self->index_of(unit);
        return index == 0 ? &self->attacker_def : &self->target_defs[self->target_def[index]];
    }

    static const KingdomsWeapon* on_defined(void* ctx, const KingdomsUnitDef&, int32_t slot) {
        auto* self = static_cast<PickWorld*>(ctx);
        return slot >= 0 && slot < 2 && self->has_weapon[slot] ? &self->defined[slot] : nullptr;
    }

    static const KingdomsWeapon* on_slot(void* ctx, const KingdomsUnit&, int32_t slot) {
        return &static_cast<PickWorld*>(ctx)->live[slot & 1];
    }

    static KingdomsPlayer* on_owner(void* ctx, const KingdomsUnit&) {
        return &static_cast<PickWorld*>(ctx)->owner;
    }

    static uint16_t on_marks(void* ctx, const KingdomsUnit&) {
        return static_cast<PickWorld*>(ctx)->marks;
    }

    static const uint32_t* on_categories(void* ctx, const KingdomsUnitDef&, int32_t which) {
        auto* self = static_cast<PickWorld*>(ctx);
        // Lists 0 and 1 are the weapons', 3 is the unit's own; any other asks for words nobody set.
        const int row = which == 3 ? 2 : (which == 0 || which == 1 ? which : 3);
        return self->words[row];
    }

    static uint8_t behavior(void* ctx, int kind) {
        auto* self = static_cast<PickWorld*>(ctx);
        self->trace.push_back(PickEvent{kind, -1, -1, -1});
        return static_cast<uint8_t>(self->reply(kind));
    }

    static uint8_t on_extra(void* ctx, const KingdomsWeapon&) { return behavior(ctx, pick_extra); }

    static uint8_t on_stone(void* ctx, const KingdomsWeapon&) { return behavior(ctx, pick_stone); }

    static uint8_t on_freeze(void* ctx, const KingdomsWeapon&) {
        return behavior(ctx, pick_freeze);
    }

    static uint8_t on_hold(void* ctx, const KingdomsWeapon&) { return behavior(ctx, pick_hold); }

    static int32_t on_range(void* ctx, const KingdomsUnit& unit, uint32_t slot) {
        auto* self = static_cast<PickWorld*>(ctx);
        self->trace.push_back(PickEvent{pick_range, self->index_of(unit), -1, slot});
        return static_cast<int32_t>(self->reply(pick_range));
    }

    static int32_t
    on_damage(void* ctx, const KingdomsUnit& unit, const KingdomsUnit& target, uint32_t slot) {
        auto* self = static_cast<PickWorld*>(ctx);
        self->trace.push_back(
            PickEvent{pick_damage, self->index_of(unit), self->index_of(target), slot}
        );
        return static_cast<int32_t>(self->reply(pick_damage));
    }

    static int32_t
    on_min_range(void* ctx, const KingdomsUnit& unit, const KingdomsUnit& target, uint32_t slot) {
        auto* self = static_cast<PickWorld*>(ctx);
        self->trace.push_back(
            PickEvent{pick_min_range, self->index_of(unit), self->index_of(target), slot}
        );
        return static_cast<int32_t>(self->reply(pick_min_range));
    }

    static int32_t on_divisor(void* ctx, const KingdomsWeapon&, const KingdomsUnit& target) {
        auto* self = static_cast<PickWorld*>(ctx);
        self->trace.push_back(PickEvent{pick_divisor, self->index_of(target), -1, -1});
        return static_cast<int32_t>(self->reply(pick_divisor));
    }

    static int16_t on_heading(void* ctx, const WorldPoint&, const WorldPoint&) {
        auto* self = static_cast<PickWorld*>(ctx);
        self->trace.push_back(PickEvent{pick_heading, -1, -1, -1});
        return static_cast<int16_t>(self->reply(pick_heading));
    }
};

/// The recorded calls to the stubbed routines: the answers they gave and the questions the
/// picker asked, in order. The gather and the release are not hooks of the engine.
template <typename Call>
void load_recorded_calls(
    PickWorld& world,
    const Call* calls,
    uint32_t first,
    uint32_t count,
    std::vector<PickEvent>& expected
) {
    for (uint32_t index = 0; index < count; ++index) {
        const Call& call = calls[first + index];
        const int kind = static_cast<int>(call.called);
        if (kind == pick_gather || kind == pick_release)
            continue;
        world.replies[kind].push_back(call.result.offset);
        PickEvent event{kind, -1, -1, -1};
        if (kind == pick_range) {
            event.first = unit_of(call.arguments[0]);
            event.slot = call.arguments[1].offset;
        } else if (kind == pick_damage || kind == pick_min_range) {
            event.first = unit_of(call.arguments[0]);
            event.second = unit_of(call.arguments[1]);
            event.slot = call.arguments[2].offset;
        } else if (kind == pick_divisor) {
            event.first = unit_of(call.arguments[0]);
        }
        expected.push_back(event);
    }
}

/// Runs the picker over the units already placed in `world` and compares it with the recording.
void run_picker_case(
    const char* name,
    PickWorld& world,
    int attacker_count,
    const std::vector<PickEvent>& expected,
    uint32_t slot,
    uint32_t use_range,
    uint8_t block,
    uint32_t state_before,
    bool state_written,
    uint32_t state_after,
    int expected_unit
) {
    KingdomsUnit* primary[64] = {};
    int32_t listed = 0;
    for (int unit = 1; unit < attacker_count; ++unit)
        primary[listed++] = &world.units[unit];
    SeatPicture picture{};
    picture.primary = NearbyUnitList{primary, listed, 64};
    SeatPicture* seats[11] = {&picture};
    // The caller's list starts with stale entries; the picker empties it first.
    KingdomsUnit* store[64] = {};
    for (KingdomsUnit*& entry : store)
        entry = &world.units[0];
    NearbyUnitList gathered{store, 3, 64};
    uint32_t state = state_before;
    const KingdomsUnit* chosen = orders::sim_pick_nearby_slot(
        world.units[0],
        slot,
        static_cast<int32_t>(use_range),
        seats,
        gathered,
        state,
        block,
        world.hooks
    );
    const KingdomsUnit* want = expected_unit < 0 ? nullptr : &world.units[expected_unit];
    OA_CHECK(chosen == want);
    OA_CHECK(state == (state_written ? state_after : state_before));
    OA_CHECK(gathered.count == 0);
    const bool same = world.trace == expected;
    OA_CHECK(same);
    if (chosen != want || !same || state != (state_written ? state_after : state_before))
        std::fprintf(stderr, "sim_pick_nearby_slot: %s\n", name);
}

float float_of_bits(uint32_t bits) {
    float value = 0.0f;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

void check_pick_cases() {
    for (const auto& c : sim_pick_nearby_slot_cases) {
        PickWorld world;
        std::vector<PickEvent> expected;
        load_recorded_calls(
            world, sim_pick_nearby_slot_calls, c.first_call, c.call_count, expected
        );
        KingdomsUnit& attacker = world.units[0];
        attacker.pos_x = static_cast<int32_t>(c.units_u0_x);
        attacker.pos_z = static_cast<int32_t>(c.units_u0_z);
        attacker.heading = c.units_u0_heading;
        attacker.seat_byte = c.units_u0_seat;
        attacker.flags = c.units_u0_flags;
        attacker.motion = c.units_u0_motion.buffer >= 0 ? 1u : 0u;
        const uint16_t types[4] = {0, c.units_u1_type, c.units_u2_type, c.units_u3_type};
        const uint32_t xs[4] = {0, c.units_u1_x, c.units_u2_x, c.units_u3_x};
        const uint32_t zs[4] = {0, c.units_u1_z, c.units_u2_z, c.units_u3_z};
        const uint32_t builds[4] = {0, c.units_u1_build, c.units_u2_build, c.units_u3_build};
        const uint16_t activities[4] = {
            0, c.units_u1_activity, c.units_u2_activity, c.units_u3_activity
        };
        const uint32_t flags[4] = {0, c.units_u1_flags, c.units_u2_flags, c.units_u3_flags};
        const int8_t defs[4] = {
            0, c.units_u1_def.buffer, c.units_u2_def.buffer, c.units_u3_def.buffer
        };
        for (int unit = 1; unit < 4; ++unit) {
            KingdomsUnit& target = world.units[unit];
            target.type_index = types[unit];
            target.pos_x = static_cast<int32_t>(xs[unit]);
            target.pos_z = static_cast<int32_t>(zs[unit]);
            target.build_remaining = float_of_bits(builds[unit]);
            target.activity = static_cast<uint8_t>(activities[unit]);
            target.flags = flags[unit];
            world.target_def[unit] = defs[unit] == sim_pick_nearby_slot_tdef1 ? 1 : 0;
        }
        KingdomsUnitDef& adef = world.attacker_def;
        adef.trait_flags = c.adef_traits;
        adef.capability_flags = c.adef_caps;
        adef.special_flags = c.adef_special;
        adef.sight_distance = c.adef_sight;
        adef.turn_rate = c.adef_turn;
        adef.water_multiplier = c.adef_water;
        adef.road_multiplier = c.adef_road;
        world.target_defs[0].trait_flags = c.tdef0_traits;
        world.target_defs[0].capability_flags = c.tdef0_caps;
        world.target_defs[0].special_flags = c.tdef0_special;
        world.target_defs[1].trait_flags = c.tdef1_traits;
        world.target_defs[1].capability_flags = c.tdef1_caps;
        world.target_defs[1].special_flags = c.tdef1_special;
        world.has_weapon[0] = c.adef_weapon0.buffer >= 0;
        world.has_weapon[1] = c.adef_weapon1.buffer >= 0;
        world.defined[0].flags = c.wdef0_flags;
        world.defined[1].flags = c.wdef1_flags;
        world.live[0].flags = c.wlive0_flags;
        world.live[1].flags = c.wlive1_flags;
        world.owner.occupied = c.owner_occupied;
        world.owner.status = c.owner_status;
        world.marks = c.motion_marks;
        for (int word = 0; word < 4; ++word) {
            world.words[0][word] = c.cat_w[word];
            world.words[1][word] = c.cat1_w[word];
            world.words[2][word] = c.catself_w[word];
        }
        int listed = 1;
        for (const auto& ref : c.glist_refs)
            if (ref.buffer >= 0)
                listed += 1;
        run_picker_case(
            c.name,
            world,
            listed,
            expected,
            c.slot,
            c.use_range,
            c.rdy_block,
            c.seedbox_state,
            c.seed_written,
            c.seed_after,
            unit_of(c.result)
        );
    }
}

void check_pick_crowd_cases() {
    for (const auto& c : sim_pick_nearby_slot_crowd_cases) {
        PickWorld world;
        std::vector<PickEvent> expected;
        load_recorded_calls(
            world, sim_pick_nearby_slot_crowd_calls, c.first_call, c.call_count, expected
        );
        KingdomsUnit& attacker = world.units[0];
        attacker.pos_x = static_cast<int32_t>(c.units_u0_x);
        attacker.pos_z = static_cast<int32_t>(c.units_u0_z);
        attacker.flags = c.units_u0_flags;
        int listed = 1;
        for (const auto& ref : c.glist_refs)
            if (ref.buffer >= 0)
                listed += 1;
        // The recording's stubbed gather returned every unit; here every target stands on the
        // attacker so the gather keeps them all.
        for (int unit = 1; unit < listed; ++unit) {
            world.units[unit].pos_x = attacker.pos_x;
            world.units[unit].pos_z = attacker.pos_z;
            world.units[unit].flags = k_alive;
        }
        world.target_defs[0].trait_flags = c.tdef0_traits;
        world.defined[0].flags = c.wdef0_flags;
        world.owner.occupied = c.owner_occupied;
        world.owner.status = c.owner_status;
        run_picker_case(
            c.name,
            world,
            listed,
            expected,
            c.slot,
            c.use_range,
            c.rdy_block,
            c.seedbox_state,
            c.seed_written,
            c.seed_after,
            unit_of(c.result)
        );
    }
}

// ---------------------------------------------------------------------------------------------
// Pictures kept, opened and dropped.
// ---------------------------------------------------------------------------------------------

void check_open_close() {
    World world;
    SeatPicture storage{};
    SeatPicture replacement{};
    world.init_return = &replacement;
    SeatPicture* open_seats[11] = {&storage};
    orders::open_seat_picture(0, &storage, open_seats, world.hooks);
    OA_CHECK(open_seats[0] == &replacement);
    OA_CHECK(world.init_calls == 1);
    OA_CHECK(world.priority_calls == 1);
    OA_CHECK(world.priority_arg == &replacement);
    open_seats[1] = &storage;
    orders::open_seat_picture(1, nullptr, open_seats, world.hooks);
    OA_CHECK(open_seats[1] == nullptr);
    OA_CHECK(world.priority_arg == nullptr);
    orders::refresh_picture_counts(0, open_seats, world.hooks);
    OA_CHECK(world.refresh_calls == 1);
    orders::refresh_picture_counts(2, open_seats, world.hooks);
    OA_CHECK(world.refresh_calls == 1);

    KingdomsUnit unit = living();
    KingdomsUnit* one[1] = {&unit};
    SeatPicture closing{};
    closing.primary = NearbyUnitList{one, 4, 4};
    closing.second = NearbyUnitList{one, 3, 3};
    closing.third = NearbyUnitList{one, 2, 2};
    closing.yard = NearbyUnitList{one, 1, 1};
    open_seats[10] = &storage;
    orders::refresh_picture_counts(10, open_seats, world.hooks);
    OA_CHECK(world.refresh_calls == 1);
    open_seats[10] = nullptr;
    open_seats[3] = &closing;
    orders::close_seat_picture(3, open_seats);
    OA_CHECK(open_seats[3] == nullptr);
    OA_CHECK(closing.primary.count == 0);
    OA_CHECK(closing.second.count == 0);
    OA_CHECK(closing.third.count == 0);
    OA_CHECK(closing.yard.count == 0);
    orders::close_seat_picture(4, open_seats);
    OA_CHECK(open_seats[4] == nullptr);
}

void check_lists_without_storage() {
    World world;
    SeatPicture picture{};
    picture.primary.count = 3;
    picture.second.count = 3;
    picture.third.count = 3;
    picture.yard.count = 3;
    picture.second_list_flag = 1;
    int8_t weights[2] = {5, 5};
    picture.weights = weights;
    SeatPicture* seats[11] = {&picture};
    KingdomsUnit* store[4] = {};
    NearbyUnitList out{store, 0, 4};
    const WorldPoint origin{};
    orders::sim_insert_sorted(0, origin, 100, 0, out, seats);
    OA_CHECK(out.count == 0);
    orders::append_third_list_inside_radius(0, origin, 100, 0, out, seats);
    OA_CHECK(out.count == 0);
    OA_CHECK(orders::any_unit_inside_radius(0, origin, 100, seats) == 0);
}

void check_limit_room() {
    KingdomsUnit unit = living();
    KingdomsUnit* src[1] = {&unit};
    SeatPicture picture = picture_with(src, 1, &SeatPicture::primary);
    auto storage = std::make_unique<KingdomsUnit*[]>(16000);
    NearbyUnitList out{storage.get(), 15000, 16000};
    SeatPicture* seats[11] = {&picture};
    WorldPoint origin{};
    orders::sim_insert_sorted(0, origin, 1, 0, out, seats);
    OA_CHECK(out.count == 15001);
    OA_CHECK(storage[15000] == &unit);
}

} // namespace

int main() {
    check_any_unit_cases();
    check_insert_sorted_cases();
    check_third_list_cases();
    check_reader_cases();
    check_build_weight_cases();
    check_build_draw_cases();
    check_snap_cases();
    check_classify_cases();
    check_pick_cases();
    check_pick_crowd_cases();
    check_open_close();
    check_lists_without_storage();
    check_limit_room();
    oa::test::expect_abort("missing: seat picture\n", abort_missing_picture);
    oa::test::expect_abort("list full: nearby units\n", abort_full_list);
    oa::test::expect_abort("missing: player\n", abort_player);
    oa::test::expect_abort("missing: player\n", abort_player_after_last);
    oa::test::expect_abort("missing: search classes\n", abort_short_classes);
    oa::test::expect_abort("missing: seat picture\n", abort_seat_ten_picture);
    oa::test::expect_abort("missing: seat picture\n", abort_open_seat_ten);
    oa::test::expect_abort("missing: seat picture\n", abort_close_seat_ten);
    oa::test::expect_abort("list full: nearby units\n", abort_full_capacity);
    oa::test::expect_abort("list full: nearby units\n", abort_negative_count);
    oa::test::expect_abort("list full: nearby units\n", abort_no_store);
    return oa::test::check_exit_status();
}
