// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Nearby units, the build drawn from a seat picture, and the cell class.

#include "oa/kingdoms/sim/orders/nearby_units.hpp"

#include "oa/base/game_math.hpp"
#include "oa/test/check.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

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

#ifndef _WIN32
void expect_program_end(const char* expected, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            call();
        }
        _exit(0);
    }
    close(pipe_fds[1]);
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    if (std::strcmp(buffer, expected) != 0)
        std::fprintf(stderr, "expected '%s', got '%s'\n", expected, buffer);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void abort_missing_picture() {
    SeatPicture* seats[11] = {};
    orders::read_picture_build_dword(0, seats);
}

void abort_unset_definition() {
    KingdomsUnit unit = living();
    KingdomsUnit* store[1] = {&unit};
    SeatPicture picture = picture_with(store, 1, &SeatPicture::yard);
    SeatPicture* seats[11] = {&picture};
    NearbyUnitList out{};
    KingdomsUnit* out_store[4] = {};
    out.units = out_store;
    out.capacity = 4;
    WorldPoint point{};
    NearbyHooks hooks{};
    orders::append_yard_units_inside_radius(0, point, 1, out, seats, hooks);
}

void abort_full_list() {
    KingdomsUnit unit = living();
    KingdomsUnit* src[1] = {&unit};
    SeatPicture picture = picture_with(src, 1, &SeatPicture::primary);
    auto storage = std::make_unique<KingdomsUnit*[]>(6000);
    NearbyUnitList out{storage.get(), 5001, 6000};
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
#endif

void check_names() {
    OA_CHECK(orders::nearby_units_not_implemented.empty());
}

// ---------------------------------------------------------------------------------------------
// Cases recorded from the original program.
// ---------------------------------------------------------------------------------------------

// clang-format off
// Reference cases, generated: set gkyznpkkym, 33 cases. Do not edit by hand.
enum AnyUnitInsideRadiusBuffer : int8_t { any_unit_inside_radius_point, any_unit_inside_radius_units, any_unit_inside_radius_weights, any_unit_inside_radius_list, any_unit_inside_radius_picture };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AnyUnitInsideRadiusRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AnyUnitInsideRadiusCase {
    const char* name{};
    uint32_t seat{};
    AnyUnitInsideRadiusRef point_arg{};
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
    AnyUnitInsideRadiusRef list_refs[6]{};
    AnyUnitInsideRadiusRef picture_begin{};
    AnyUnitInsideRadiusRef picture_end{};
    AnyUnitInsideRadiusRef picture_weights{};
    uint8_t result{};
};
inline constexpr AnyUnitInsideRadiusCase any_unit_inside_radius_cases[] = {
    {"one inside", 0u, {any_unit_inside_radius_point, 0}, 5u, 19660800u, 32768000u, 5u, 19857408u, 33030144u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-24, -83, -60, -11, 8, 81, 76, -26, 0, -94, -109, -73, 113, -100, 67, 38}, {{any_unit_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 4}, {any_unit_inside_radius_weights, 0}, 1u},
    {"on the edge", 0u, {any_unit_inside_radius_point, 0}, 5u, 19660800u, 32768000u, 5u, 19857408u, 33030144u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {108, -104, 92, -87, 94, -60, 119, -27, 125, -27, 9, -35, -78, -107, -78, -116}, {{any_unit_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 4}, {any_unit_inside_radius_weights, 0}, 1u},
    {"just outside", 0u, {any_unit_inside_radius_point, 0}, 4u, 19660800u, 32768000u, 5u, 19857408u, 33030144u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-78, 50, 83, 31, -38, -99, -120, 92, 114, -20, 51, 115, 96, 58, 94, -104}, {{any_unit_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 4}, {any_unit_inside_radius_weights, 0}, 0u},
    {"x axis only", 0u, {any_unit_inside_radius_point, 0}, 7u, 19660800u, 32768000u, 6u, 20119552u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-61, 18, 9, -56, 88, 68, 62, -61, -57, 123, 18, -77, 7, 117, -67, -24}, {{any_unit_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 4}, {any_unit_inside_radius_weights, 0}, 1u},
    {"x axis only outside", 0u, {any_unit_inside_radius_point, 0}, 6u, 19660800u, 32768000u, 6u, 20119552u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-41, -100, 49, -42, 17, -38, 100, 49, 13, -15, 97, -76, -109, 9, -16, -57}, {{any_unit_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 4}, {any_unit_inside_radius_weights, 0}, 0u},
    {"z axis only", 0u, {any_unit_inside_radius_point, 0}, 9u, 19660800u, 32768000u, 7u, 19660800u, 32178176u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-85, 96, -116, -50, -127, -36, 72, 21, 21, 85, 38, 125, -126, 28, -101, 109}, {{any_unit_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 4}, {any_unit_inside_radius_weights, 0}, 1u},
    {"z axis only outside", 0u, {any_unit_inside_radius_point, 0}, 8u, 19660800u, 32768000u, 7u, 19660800u, 32178176u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {82, -28, 87, 36, 120, -52, -97, -72, 108, 116, 119, -86, -80, 55, -99, -60}, {{any_unit_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 4}, {any_unit_inside_radius_weights, 0}, 0u},
    {"held", 0u, {any_unit_inside_radius_point, 0}, 50u, 19660800u, 32768000u, 8u, 19660800u, 32768000u, 16781312u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-99, -5, 44, -35, 62, 34, 79, -67, 108, -126, -23, 67, 100, 17, -42, 122}, {{any_unit_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 4}, {any_unit_inside_radius_weights, 0}, 0u},
    {"dead", 0u, {any_unit_inside_radius_point, 0}, 50u, 19660800u, 32768000u, 9u, 19660800u, 32768000u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-32, -16, 54, -101, 88, -6, 22, 96, 120, 85, -62, -32, -37, -30, 114, 76}, {{any_unit_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 4}, {any_unit_inside_radius_weights, 0}, 0u},
    {"zero radius on point", 0u, {any_unit_inside_radius_point, 0}, 0u, 19660800u, 32768000u, 10u, 19660800u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {50, -23, -22, -126, -102, -98, -74, 126, -72, -121, 88, 113, 34, -70, 1, 75}, {{any_unit_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 4}, {any_unit_inside_radius_weights, 0}, 1u},
    {"two inside order", 0u, {any_unit_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 11u, 19726336u, 32768000u, 16777216u, 12u, 19660800u, 32899072u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-92, 119, -19, 120, -20, 43, -114, -74, 85, 3, -72, -81, -52, -121, 27, -112}, {{any_unit_inside_radius_units, 312}, {any_unit_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 8}, {any_unit_inside_radius_weights, 0}, 1u},
    {"only second counted", 0u, {any_unit_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 11u, 19726336u, 32768000u, 16777216u, 12u, 19660800u, 32899072u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-90, -99, -2, 75, -40, 26, 33, -5, -82, -107, 37, 43, 60, -80, 60, 50}, {{any_unit_inside_radius_units, 0}, {any_unit_inside_radius_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 4}, {any_unit_inside_radius_weights, 0}, 1u},
    {"type 14 and 15", 0u, {any_unit_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 14u, 19660800u, 32768000u, 16777216u, 15u, 19660800u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {66, -69, 82, -115, -117, 123, -49, 17, -81, -61, 26, 0, 12, 78, 28, -89}, {{any_unit_inside_radius_units, 0}, {any_unit_inside_radius_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 8}, {any_unit_inside_radius_weights, 0}, 1u},
    {"negative radius", 0u, {any_unit_inside_radius_point, 0}, 4294967295u, 19660800u, 32768000u, 13u, 19791872u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-32, -10, 11, -114, 66, -54, -56, -76, -33, -50, -22, 94, -115, 43, -95, 53}, {{any_unit_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 4}, {any_unit_inside_radius_weights, 0}, 0u},
    {"wrapped", 0u, {any_unit_inside_radius_point, 0}, 0u, 19660800u, 32768000u, 14u, 2167144448u, 2180251648u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-39, -113, 124, 121, 16, 100, 18, -83, -102, -82, 21, -54, 58, -27, 76, -100}, {{any_unit_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 4}, {any_unit_inside_radius_weights, 0}, 1u},
    {"empty list", 0u, {any_unit_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 15u, 19660800u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {28, -23, 109, 111, 18, 6, -39, -29, 7, -87, -38, -84, -27, -120, 61, -42}, {{any_unit_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_weights, 0}, 0u},
    {"inside unit past the end", 0u, {any_unit_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 5u, 22282240u, 32768000u, 16777216u, 6u, 19660800u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-46, 101, 44, 65, -108, -93, 32, 80, -86, 23, -121, -7, 1, 10, -68, -23}, {{any_unit_inside_radius_units, 0}, {any_unit_inside_radius_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 4}, {any_unit_inside_radius_weights, 0}, 0u},
    {"seat 10", 10u, {any_unit_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 1u, 19660800u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3}, {{any_unit_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 4}, {any_unit_inside_radius_weights, 0}, 0u},
    {"seat 9", 9u, {any_unit_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 1u, 19660800u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3}, {{any_unit_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 4}, {any_unit_inside_radius_weights, 0}, 1u},
    {"seat 1 none", 1u, {any_unit_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 1u, 19660800u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3}, {{any_unit_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 4}, {any_unit_inside_radius_weights, 0}, 0u},
    {"seat negative", 4294967295u, {any_unit_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 1u, 19660800u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3}, {{any_unit_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 4}, {any_unit_inside_radius_weights, 0}, 0u},
    {"random 0", 0u, {any_unit_inside_radius_point, 0}, 100u, 19660800u, 32768000u, 0u, 26214400u, 33947648u, 1090523136u, 12u, 19398656u, 32768000u, 0u, 11u, 19726336u, 26214400u, 16777216u, 6u, 20119552u, 26214400u, 3013903109u, 7u, 19726336u, 35192832u, 0u, 3u, 19398656u, 31784960u, 1090519040u, {-52, 7, -11, 81, 76, 59, -67, 98, 33, 110, -9, 56, 96, 78, -113, 76}, {{any_unit_inside_radius_units, 312}, {any_unit_inside_radius_units, 0}, {any_unit_inside_radius_units, 1248}, {any_unit_inside_radius_units, 0}, {any_unit_inside_radius_units, 1560}, {any_unit_inside_radius_units, 312}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 24}, {any_unit_inside_radius_weights, 0}, 1u},
    {"random 1", 0u, {any_unit_inside_radius_point, 0}, 50u, 19660800u, 32768000u, 14u, 19660800u, 32768000u, 16781314u, 14u, 19660800u, 32178176u, 16777218u, 4u, 19070976u, 32571392u, 16777218u, 11u, 20119552u, 32899072u, 16777216u, 10u, 19660800u, 32964608u, 1090523136u, 8u, 19070976u, 31653888u, 16777218u, {-100, 36, -54, -33, -34, -19, 31, -47, -67, -103, 23, -40, 64, -36, 30, -124}, {{any_unit_inside_radius_units, 624}, {any_unit_inside_radius_units, 0}, {any_unit_inside_radius_units, 1248}, {any_unit_inside_radius_units, 1560}, {any_unit_inside_radius_units, 312}, {any_unit_inside_radius_units, 1560}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 20}, {any_unit_inside_radius_weights, 0}, 1u},
    {"random 2", 0u, {any_unit_inside_radius_point, 0}, 76u, 19660800u, 32768000u, 15u, 19726336u, 32768000u, 8u, 14u, 26214400u, 33030144u, 16777216u, 3u, 19660800u, 33030144u, 16777224u, 8u, 19070976u, 35389440u, 16777216u, 10u, 19660800u, 32768000u, 1090523136u, 9u, 13107200u, 33357824u, 1073741824u, {-84, 2, 99, -53, 99, 91, -22, -105, 67, -115, 103, 123, -76, -127, 45, 39}, {{any_unit_inside_radius_units, 624}, {any_unit_inside_radius_units, 312}, {any_unit_inside_radius_units, 0}, {any_unit_inside_radius_units, 312}, {any_unit_inside_radius_units, 1560}, {any_unit_inside_radius_units, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 16}, {any_unit_inside_radius_weights, 0}, 1u},
    {"random 3", 0u, {any_unit_inside_radius_point, 0}, 5u, 19660800u, 32768000u, 12u, 19660800u, 35258368u, 3243207466u, 13u, 19070976u, 26214400u, 1090519040u, 2u, 19660800u, 33030144u, 16777218u, 9u, 19398656u, 33357824u, 0u, 6u, 13107200u, 26214400u, 16777216u, 12u, 20119552u, 32309248u, 1090523136u, {-84, -5, -97, 89, 57, 2, -5, -78, 114, 69, -102, -38, 13, -70, -54, 89}, {{any_unit_inside_radius_units, 0}, {any_unit_inside_radius_units, 936}, {any_unit_inside_radius_units, 936}, {any_unit_inside_radius_units, 0}, {any_unit_inside_radius_units, 1560}, {any_unit_inside_radius_units, 624}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 16}, {any_unit_inside_radius_weights, 0}, 0u},
    {"random 4", 0u, {any_unit_inside_radius_point, 0}, 8u, 19660800u, 32768000u, 5u, 13107200u, 32571392u, 1090519040u, 15u, 19660800u, 32768000u, 16777224u, 4u, 19660800u, 35389440u, 8u, 1u, 19660800u, 26214400u, 1090519040u, 7u, 21626880u, 32768000u, 3727701530u, 8u, 19398656u, 33030144u, 16781314u, {-77, -22, 56, 94, -70, -15, -114, -99, 66, -48, -54, 2, -64, 55, -66, -54}, {{any_unit_inside_radius_units, 0}, {any_unit_inside_radius_units, 624}, {any_unit_inside_radius_units, 936}, {any_unit_inside_radius_units, 312}, {any_unit_inside_radius_units, 312}, {any_unit_inside_radius_units, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 24}, {any_unit_inside_radius_weights, 0}, 1u},
    {"random 5", 0u, {any_unit_inside_radius_point, 0}, 70u, 19660800u, 32768000u, 11u, 19070976u, 32571392u, 16777216u, 5u, 20119552u, 32768000u, 16777216u, 13u, 21626880u, 32309248u, 16777224u, 12u, 19660800u, 32768000u, 16777216u, 7u, 20119552u, 32768000u, 16777218u, 9u, 19398656u, 32309248u, 16781320u, {46, -124, -15, 49, 93, 30, 122, -105, 27, 103, -124, -29, -51, -62, -61, -35}, {{any_unit_inside_radius_units, 936}, {any_unit_inside_radius_units, 936}, {any_unit_inside_radius_units, 312}, {any_unit_inside_radius_units, 936}, {any_unit_inside_radius_units, 1560}, {any_unit_inside_radius_units, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 20}, {any_unit_inside_radius_weights, 0}, 1u},
    {"random 6", 0u, {any_unit_inside_radius_point, 0}, 25u, 19660800u, 32768000u, 4u, 26214400u, 32899072u, 1090519040u, 3u, 19857408u, 33357824u, 1090523136u, 11u, 19857408u, 32309248u, 16781312u, 11u, 19070976u, 32571392u, 16777218u, 11u, 19660800u, 33030144u, 1090519040u, 10u, 19660800u, 32768000u, 16777216u, {-103, 118, -19, 2, 34, -38, -104, 75, -82, 99, 53, 60, -92, 74, -52, -112}, {{any_unit_inside_radius_units, 1560}, {any_unit_inside_radius_units, 0}, {any_unit_inside_radius_units, 1560}, {any_unit_inside_radius_units, 624}, {any_unit_inside_radius_units, 1248}, {any_unit_inside_radius_units, 936}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 12}, {any_unit_inside_radius_weights, 0}, 1u},
    {"random 7", 0u, {any_unit_inside_radius_point, 0}, 25u, 19660800u, 32768000u, 4u, 19660800u, 35389440u, 2u, 15u, 19660800u, 32309248u, 1073741824u, 6u, 19398656u, 33030144u, 16777216u, 8u, 19857408u, 32768000u, 3890577254u, 11u, 19660800u, 32309248u, 16777216u, 7u, 19726336u, 30212096u, 16777224u, {-68, 85, 34, 45, -125, -12, 97, 30, 49, -66, 94, -65, -79, -13, -17, -113}, {{any_unit_inside_radius_units, 624}, {any_unit_inside_radius_units, 312}, {any_unit_inside_radius_units, 624}, {any_unit_inside_radius_units, 624}, {any_unit_inside_radius_units, 1560}, {any_unit_inside_radius_units, 312}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 20}, {any_unit_inside_radius_weights, 0}, 1u},
    {"random 8", 0u, {any_unit_inside_radius_point, 0}, 100u, 19660800u, 32768000u, 9u, 19857408u, 33357824u, 1090519040u, 5u, 19398656u, 33357824u, 16777216u, 7u, 21626880u, 33357824u, 16781312u, 3u, 19660800u, 33030144u, 1090519040u, 10u, 19726336u, 33030144u, 4242192113u, 5u, 13107200u, 32964608u, 16777224u, {35, 65, 24, -28, 12, 6, 56, -95, 7, -95, 127, 98, 57, 66, -15, 106}, {{any_unit_inside_radius_units, 0}, {any_unit_inside_radius_units, 624}, {any_unit_inside_radius_units, 624}, {any_unit_inside_radius_units, 1560}, {any_unit_inside_radius_units, 936}, {any_unit_inside_radius_units, 624}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_weights, 0}, 0u},
    {"random 9", 0u, {any_unit_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 6u, 13107200u, 32571392u, 16781312u, 10u, 19398656u, 26214400u, 16777216u, 10u, 19726336u, 35389440u, 16777216u, 12u, 13107200u, 26214400u, 2922080086u, 9u, 22675456u, 32768000u, 16777218u, 4u, 13107200u, 35389440u, 3293357657u, {78, 32, 40, 6, 46, -53, -114, -9, -87, 72, 36, 23, 83, 52, -120, -1}, {{any_unit_inside_radius_units, 624}, {any_unit_inside_radius_units, 1560}, {any_unit_inside_radius_units, 1560}, {any_unit_inside_radius_units, 936}, {any_unit_inside_radius_units, 1248}, {any_unit_inside_radius_units, 0}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 12}, {any_unit_inside_radius_weights, 0}, 0u},
    {"random 10", 0u, {any_unit_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 11u, 22740992u, 33030144u, 16781312u, 11u, 13107200u, 35389440u, 16777224u, 5u, 20119552u, 33357824u, 16777224u, 4u, 19070976u, 32768000u, 16777224u, 2u, 19857408u, 33030144u, 16777224u, 11u, 19660800u, 35389440u, 16781320u, {48, -61, 96, -42, 125, 89, 14, 46, -24, 87, 59, 26, -38, 54, 59, -49}, {{any_unit_inside_radius_units, 0}, {any_unit_inside_radius_units, 0}, {any_unit_inside_radius_units, 936}, {any_unit_inside_radius_units, 312}, {any_unit_inside_radius_units, 0}, {any_unit_inside_radius_units, 624}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 24}, {any_unit_inside_radius_weights, 0}, 1u},
    {"random 11", 0u, {any_unit_inside_radius_point, 0}, 50u, 19660800u, 32768000u, 2u, 13107200u, 32899072u, 3355395609u, 15u, 20119552u, 33619968u, 16777216u, 10u, 19726336u, 33030144u, 16781320u, 11u, 19005440u, 26214400u, 1991429005u, 3u, 20119552u, 32768000u, 16777216u, 11u, 19070976u, 32768000u, 16777224u, {81, -33, 36, 3, -119, 61, -124, -125, -34, -1, -10, -104, 52, -55, 125, 61}, {{any_unit_inside_radius_units, 624}, {any_unit_inside_radius_units, 936}, {any_unit_inside_radius_units, 0}, {any_unit_inside_radius_units, 936}, {any_unit_inside_radius_units, 936}, {any_unit_inside_radius_units, 1560}}, {any_unit_inside_radius_list, 0}, {any_unit_inside_radius_list, 8}, {any_unit_inside_radius_weights, 0}, 0u},
};
// End of reference cases gkyznpkkym.
// clang-format on

// clang-format off
// Reference cases, generated: set sjgkmwjvnh, 33 cases. Do not edit by hand.
enum SumWeightsInsideRadiusBuffer : int8_t { sum_weights_inside_radius_point, sum_weights_inside_radius_units, sum_weights_inside_radius_weights, sum_weights_inside_radius_list, sum_weights_inside_radius_picture };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SumWeightsInsideRadiusRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SumWeightsInsideRadiusCase {
    const char* name{};
    uint32_t seat{};
    SumWeightsInsideRadiusRef point_arg{};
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
    SumWeightsInsideRadiusRef list_refs[6]{};
    SumWeightsInsideRadiusRef picture_begin{};
    SumWeightsInsideRadiusRef picture_end{};
    SumWeightsInsideRadiusRef picture_weights{};
    int32_t result{};
};
inline constexpr SumWeightsInsideRadiusCase sum_weights_inside_radius_cases[] = {
    {"one inside", 0u, {sum_weights_inside_radius_point, 0}, 5u, 19660800u, 32768000u, 5u, 19857408u, 33030144u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-24, -83, -60, -11, 8, 81, 76, -26, 0, -94, -109, -73, 113, -100, 67, 38}, {{sum_weights_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 4}, {sum_weights_inside_radius_weights, 0}, 81},
    {"on the edge", 0u, {sum_weights_inside_radius_point, 0}, 5u, 19660800u, 32768000u, 5u, 19857408u, 33030144u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {108, -104, 92, -87, 94, -60, 119, -27, 125, -27, 9, -35, -78, -107, -78, -116}, {{sum_weights_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 4}, {sum_weights_inside_radius_weights, 0}, -60},
    {"just outside", 0u, {sum_weights_inside_radius_point, 0}, 4u, 19660800u, 32768000u, 5u, 19857408u, 33030144u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-78, 50, 83, 31, -38, -99, -120, 92, 114, -20, 51, 115, 96, 58, 94, -104}, {{sum_weights_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 4}, {sum_weights_inside_radius_weights, 0}, 0},
    {"x axis only", 0u, {sum_weights_inside_radius_point, 0}, 7u, 19660800u, 32768000u, 6u, 20119552u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-61, 18, 9, -56, 88, 68, 62, -61, -57, 123, 18, -77, 7, 117, -67, -24}, {{sum_weights_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 4}, {sum_weights_inside_radius_weights, 0}, 62},
    {"x axis only outside", 0u, {sum_weights_inside_radius_point, 0}, 6u, 19660800u, 32768000u, 6u, 20119552u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-41, -100, 49, -42, 17, -38, 100, 49, 13, -15, 97, -76, -109, 9, -16, -57}, {{sum_weights_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 4}, {sum_weights_inside_radius_weights, 0}, 0},
    {"z axis only", 0u, {sum_weights_inside_radius_point, 0}, 9u, 19660800u, 32768000u, 7u, 19660800u, 32178176u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-85, 96, -116, -50, -127, -36, 72, 21, 21, 85, 38, 125, -126, 28, -101, 109}, {{sum_weights_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 4}, {sum_weights_inside_radius_weights, 0}, 21},
    {"z axis only outside", 0u, {sum_weights_inside_radius_point, 0}, 8u, 19660800u, 32768000u, 7u, 19660800u, 32178176u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {82, -28, 87, 36, 120, -52, -97, -72, 108, 116, 119, -86, -80, 55, -99, -60}, {{sum_weights_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 4}, {sum_weights_inside_radius_weights, 0}, 0},
    {"held", 0u, {sum_weights_inside_radius_point, 0}, 50u, 19660800u, 32768000u, 8u, 19660800u, 32768000u, 16781312u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-99, -5, 44, -35, 62, 34, 79, -67, 108, -126, -23, 67, 100, 17, -42, 122}, {{sum_weights_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 4}, {sum_weights_inside_radius_weights, 0}, 0},
    {"dead", 0u, {sum_weights_inside_radius_point, 0}, 50u, 19660800u, 32768000u, 9u, 19660800u, 32768000u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-32, -16, 54, -101, 88, -6, 22, 96, 120, 85, -62, -32, -37, -30, 114, 76}, {{sum_weights_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 4}, {sum_weights_inside_radius_weights, 0}, 0},
    {"zero radius on point", 0u, {sum_weights_inside_radius_point, 0}, 0u, 19660800u, 32768000u, 10u, 19660800u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {50, -23, -22, -126, -102, -98, -74, 126, -72, -121, 88, 113, 34, -70, 1, 75}, {{sum_weights_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 4}, {sum_weights_inside_radius_weights, 0}, 88},
    {"two inside order", 0u, {sum_weights_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 11u, 19726336u, 32768000u, 16777216u, 12u, 19660800u, 32899072u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-92, 119, -19, 120, -20, 43, -114, -74, 85, 3, -72, -81, -52, -121, 27, -112}, {{sum_weights_inside_radius_units, 312}, {sum_weights_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 8}, {sum_weights_inside_radius_weights, 0}, -133},
    {"only second counted", 0u, {sum_weights_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 11u, 19726336u, 32768000u, 16777216u, 12u, 19660800u, 32899072u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-90, -99, -2, 75, -40, 26, 33, -5, -82, -107, 37, 43, 60, -80, 60, 50}, {{sum_weights_inside_radius_units, 0}, {sum_weights_inside_radius_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 4}, {sum_weights_inside_radius_weights, 0}, 43},
    {"type 14 and 15", 0u, {sum_weights_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 14u, 19660800u, 32768000u, 16777216u, 15u, 19660800u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {66, -69, 82, -115, -117, 123, -49, 17, -81, -61, 26, 0, 12, 78, 28, -89}, {{sum_weights_inside_radius_units, 0}, {sum_weights_inside_radius_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 8}, {sum_weights_inside_radius_weights, 0}, -61},
    {"negative radius", 0u, {sum_weights_inside_radius_point, 0}, 4294967295u, 19660800u, 32768000u, 13u, 19791872u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-32, -10, 11, -114, 66, -54, -56, -76, -33, -50, -22, 94, -115, 43, -95, 53}, {{sum_weights_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 4}, {sum_weights_inside_radius_weights, 0}, 0},
    {"wrapped", 0u, {sum_weights_inside_radius_point, 0}, 0u, 19660800u, 32768000u, 14u, 2167144448u, 2180251648u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-39, -113, 124, 121, 16, 100, 18, -83, -102, -82, 21, -54, 58, -27, 76, -100}, {{sum_weights_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 4}, {sum_weights_inside_radius_weights, 0}, 76},
    {"empty list", 0u, {sum_weights_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 15u, 19660800u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {28, -23, 109, 111, 18, 6, -39, -29, 7, -87, -38, -84, -27, -120, 61, -42}, {{sum_weights_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_weights, 0}, 0},
    {"inside unit past the end", 0u, {sum_weights_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 5u, 22282240u, 32768000u, 16777216u, 6u, 19660800u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-46, 101, 44, 65, -108, -93, 32, 80, -86, 23, -121, -7, 1, 10, -68, -23}, {{sum_weights_inside_radius_units, 0}, {sum_weights_inside_radius_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 4}, {sum_weights_inside_radius_weights, 0}, 0},
    {"seat 10", 10u, {sum_weights_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 1u, 19660800u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3}, {{sum_weights_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 4}, {sum_weights_inside_radius_weights, 0}, 0},
    {"seat 9", 9u, {sum_weights_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 1u, 19660800u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3}, {{sum_weights_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 4}, {sum_weights_inside_radius_weights, 0}, 3},
    {"seat 1 none", 1u, {sum_weights_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 1u, 19660800u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3}, {{sum_weights_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 4}, {sum_weights_inside_radius_weights, 0}, 0},
    {"seat negative", 4294967295u, {sum_weights_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 1u, 19660800u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3}, {{sum_weights_inside_radius_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 4}, {sum_weights_inside_radius_weights, 0}, 0},
    {"random 0", 0u, {sum_weights_inside_radius_point, 0}, 100u, 19660800u, 32768000u, 0u, 26214400u, 33947648u, 1090523136u, 12u, 19398656u, 32768000u, 0u, 11u, 19726336u, 26214400u, 16777216u, 6u, 20119552u, 26214400u, 3013903109u, 7u, 19726336u, 35192832u, 0u, 3u, 19398656u, 31784960u, 1090519040u, {-52, 7, -11, 81, 76, 59, -67, 98, 33, 110, -9, 56, 96, 78, -113, 76}, {{sum_weights_inside_radius_units, 312}, {sum_weights_inside_radius_units, 0}, {sum_weights_inside_radius_units, 1248}, {sum_weights_inside_radius_units, 0}, {sum_weights_inside_radius_units, 1560}, {sum_weights_inside_radius_units, 312}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 24}, {sum_weights_inside_radius_weights, 0}, 81},
    {"random 1", 0u, {sum_weights_inside_radius_point, 0}, 50u, 19660800u, 32768000u, 14u, 19660800u, 32768000u, 16781314u, 14u, 19660800u, 32178176u, 16777218u, 4u, 19070976u, 32571392u, 16777218u, 11u, 20119552u, 32899072u, 16777216u, 10u, 19660800u, 32964608u, 1090523136u, 8u, 19070976u, 31653888u, 16777218u, {-100, 36, -54, -33, -34, -19, 31, -47, -67, -103, 23, -40, 64, -36, 30, -124}, {{sum_weights_inside_radius_units, 624}, {sum_weights_inside_radius_units, 0}, {sum_weights_inside_radius_units, 1248}, {sum_weights_inside_radius_units, 1560}, {sum_weights_inside_radius_units, 312}, {sum_weights_inside_radius_units, 1560}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 20}, {sum_weights_inside_radius_weights, 0}, -71},
    {"random 2", 0u, {sum_weights_inside_radius_point, 0}, 76u, 19660800u, 32768000u, 15u, 19726336u, 32768000u, 8u, 14u, 26214400u, 33030144u, 16777216u, 3u, 19660800u, 33030144u, 16777224u, 8u, 19070976u, 35389440u, 16777216u, 10u, 19660800u, 32768000u, 1090523136u, 9u, 13107200u, 33357824u, 1073741824u, {-84, 2, 99, -53, 99, 91, -22, -105, 67, -115, 103, 123, -76, -127, 45, 39}, {{sum_weights_inside_radius_units, 624}, {sum_weights_inside_radius_units, 312}, {sum_weights_inside_radius_units, 0}, {sum_weights_inside_radius_units, 312}, {sum_weights_inside_radius_units, 1560}, {sum_weights_inside_radius_units, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 16}, {sum_weights_inside_radius_weights, 0}, -53},
    {"random 3", 0u, {sum_weights_inside_radius_point, 0}, 5u, 19660800u, 32768000u, 12u, 19660800u, 35258368u, 3243207466u, 13u, 19070976u, 26214400u, 1090519040u, 2u, 19660800u, 33030144u, 16777218u, 9u, 19398656u, 33357824u, 0u, 6u, 13107200u, 26214400u, 16777216u, 12u, 20119552u, 32309248u, 1090523136u, {-84, -5, -97, 89, 57, 2, -5, -78, 114, 69, -102, -38, 13, -70, -54, 89}, {{sum_weights_inside_radius_units, 0}, {sum_weights_inside_radius_units, 936}, {sum_weights_inside_radius_units, 936}, {sum_weights_inside_radius_units, 0}, {sum_weights_inside_radius_units, 1560}, {sum_weights_inside_radius_units, 624}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 16}, {sum_weights_inside_radius_weights, 0}, 0},
    {"random 4", 0u, {sum_weights_inside_radius_point, 0}, 8u, 19660800u, 32768000u, 5u, 13107200u, 32571392u, 1090519040u, 15u, 19660800u, 32768000u, 16777224u, 4u, 19660800u, 35389440u, 8u, 1u, 19660800u, 26214400u, 1090519040u, 7u, 21626880u, 32768000u, 3727701530u, 8u, 19398656u, 33030144u, 16781314u, {-77, -22, 56, 94, -70, -15, -114, -99, 66, -48, -54, 2, -64, 55, -66, -54}, {{sum_weights_inside_radius_units, 0}, {sum_weights_inside_radius_units, 624}, {sum_weights_inside_radius_units, 936}, {sum_weights_inside_radius_units, 312}, {sum_weights_inside_radius_units, 312}, {sum_weights_inside_radius_units, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 24}, {sum_weights_inside_radius_weights, 0}, -108},
    {"random 5", 0u, {sum_weights_inside_radius_point, 0}, 70u, 19660800u, 32768000u, 11u, 19070976u, 32571392u, 16777216u, 5u, 20119552u, 32768000u, 16777216u, 13u, 21626880u, 32309248u, 16777224u, 12u, 19660800u, 32768000u, 16777216u, 7u, 20119552u, 32768000u, 16777218u, 9u, 19398656u, 32309248u, 16781320u, {46, -124, -15, 49, 93, 30, 122, -105, 27, 103, -124, -29, -51, -62, -61, -35}, {{sum_weights_inside_radius_units, 936}, {sum_weights_inside_radius_units, 936}, {sum_weights_inside_radius_units, 312}, {sum_weights_inside_radius_units, 936}, {sum_weights_inside_radius_units, 1560}, {sum_weights_inside_radius_units, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 20}, {sum_weights_inside_radius_weights, 0}, -123},
    {"random 6", 0u, {sum_weights_inside_radius_point, 0}, 25u, 19660800u, 32768000u, 4u, 26214400u, 32899072u, 1090519040u, 3u, 19857408u, 33357824u, 1090523136u, 11u, 19857408u, 32309248u, 16781312u, 11u, 19070976u, 32571392u, 16777218u, 11u, 19660800u, 33030144u, 1090519040u, 10u, 19660800u, 32768000u, 16777216u, {-103, 118, -19, 2, 34, -38, -104, 75, -82, 99, 53, 60, -92, 74, -52, -112}, {{sum_weights_inside_radius_units, 1560}, {sum_weights_inside_radius_units, 0}, {sum_weights_inside_radius_units, 1560}, {sum_weights_inside_radius_units, 624}, {sum_weights_inside_radius_units, 1248}, {sum_weights_inside_radius_units, 936}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 12}, {sum_weights_inside_radius_weights, 0}, 106},
    {"random 7", 0u, {sum_weights_inside_radius_point, 0}, 25u, 19660800u, 32768000u, 4u, 19660800u, 35389440u, 2u, 15u, 19660800u, 32309248u, 1073741824u, 6u, 19398656u, 33030144u, 16777216u, 8u, 19857408u, 32768000u, 3890577254u, 11u, 19660800u, 32309248u, 16777216u, 7u, 19726336u, 30212096u, 16777224u, {-68, 85, 34, 45, -125, -12, 97, 30, 49, -66, 94, -65, -79, -13, -17, -113}, {{sum_weights_inside_radius_units, 624}, {sum_weights_inside_radius_units, 312}, {sum_weights_inside_radius_units, 624}, {sum_weights_inside_radius_units, 624}, {sum_weights_inside_radius_units, 1560}, {sum_weights_inside_radius_units, 312}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 20}, {sum_weights_inside_radius_weights, 0}, 291},
    {"random 8", 0u, {sum_weights_inside_radius_point, 0}, 100u, 19660800u, 32768000u, 9u, 19857408u, 33357824u, 1090519040u, 5u, 19398656u, 33357824u, 16777216u, 7u, 21626880u, 33357824u, 16781312u, 3u, 19660800u, 33030144u, 1090519040u, 10u, 19726336u, 33030144u, 4242192113u, 5u, 13107200u, 32964608u, 16777224u, {35, 65, 24, -28, 12, 6, 56, -95, 7, -95, 127, 98, 57, 66, -15, 106}, {{sum_weights_inside_radius_units, 0}, {sum_weights_inside_radius_units, 624}, {sum_weights_inside_radius_units, 624}, {sum_weights_inside_radius_units, 1560}, {sum_weights_inside_radius_units, 936}, {sum_weights_inside_radius_units, 624}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_weights, 0}, 0},
    {"random 9", 0u, {sum_weights_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 6u, 13107200u, 32571392u, 16781312u, 10u, 19398656u, 26214400u, 16777216u, 10u, 19726336u, 35389440u, 16777216u, 12u, 13107200u, 26214400u, 2922080086u, 9u, 22675456u, 32768000u, 16777218u, 4u, 13107200u, 35389440u, 3293357657u, {78, 32, 40, 6, 46, -53, -114, -9, -87, 72, 36, 23, 83, 52, -120, -1}, {{sum_weights_inside_radius_units, 624}, {sum_weights_inside_radius_units, 1560}, {sum_weights_inside_radius_units, 1560}, {sum_weights_inside_radius_units, 936}, {sum_weights_inside_radius_units, 1248}, {sum_weights_inside_radius_units, 0}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 12}, {sum_weights_inside_radius_weights, 0}, 0},
    {"random 10", 0u, {sum_weights_inside_radius_point, 0}, 10u, 19660800u, 32768000u, 11u, 22740992u, 33030144u, 16781312u, 11u, 13107200u, 35389440u, 16777224u, 5u, 20119552u, 33357824u, 16777224u, 4u, 19070976u, 32768000u, 16777224u, 2u, 19857408u, 33030144u, 16777224u, 11u, 19660800u, 35389440u, 16781320u, {48, -61, 96, -42, 125, 89, 14, 46, -24, 87, 59, 26, -38, 54, 59, -49}, {{sum_weights_inside_radius_units, 0}, {sum_weights_inside_radius_units, 0}, {sum_weights_inside_radius_units, 936}, {sum_weights_inside_radius_units, 312}, {sum_weights_inside_radius_units, 0}, {sum_weights_inside_radius_units, 624}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 24}, {sum_weights_inside_radius_weights, 0}, 125},
    {"random 11", 0u, {sum_weights_inside_radius_point, 0}, 50u, 19660800u, 32768000u, 2u, 13107200u, 32899072u, 3355395609u, 15u, 20119552u, 33619968u, 16777216u, 10u, 19726336u, 33030144u, 16781320u, 11u, 19005440u, 26214400u, 1991429005u, 3u, 20119552u, 32768000u, 16777216u, 11u, 19070976u, 32768000u, 16777224u, {81, -33, 36, 3, -119, 61, -124, -125, -34, -1, -10, -104, 52, -55, 125, 61}, {{sum_weights_inside_radius_units, 624}, {sum_weights_inside_radius_units, 936}, {sum_weights_inside_radius_units, 0}, {sum_weights_inside_radius_units, 936}, {sum_weights_inside_radius_units, 936}, {sum_weights_inside_radius_units, 1560}}, {sum_weights_inside_radius_list, 0}, {sum_weights_inside_radius_list, 8}, {sum_weights_inside_radius_weights, 0}, 0},
};
// End of reference cases sjgkmwjvnh.
// clang-format on

// clang-format off
// Reference cases, generated: set xzgjnmpkkj, 30 cases. Do not edit by hand.
enum GatherInsertBuffer : int8_t { gather_insert_point, gather_insert_units, gather_insert_def0, gather_insert_def1, gather_insert_def2, gather_insert_def3, gather_insert_list, gather_insert_list2, gather_insert_list3, gather_insert_list4, gather_insert_picture, gather_insert_store, gather_insert_outvec };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GatherInsertRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GatherInsertCase {
    const char* name{};
    uint32_t seat{};
    GatherInsertRef point_arg{};
    uint32_t radius{};
    uint32_t ignored{};
    GatherInsertRef out_arg{};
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
    GatherInsertRef units_u0_def{};
    uint8_t units_u1_activity{};
    GatherInsertRef units_u1_def{};
    uint8_t units_u2_activity{};
    GatherInsertRef units_u2_def{};
    uint8_t units_u3_activity{};
    GatherInsertRef units_u3_def{};
    uint8_t units_u4_activity{};
    GatherInsertRef units_u4_def{};
    uint8_t units_u5_activity{};
    GatherInsertRef units_u5_def{};
    uint32_t def0_traits{};
    uint32_t def1_traits{};
    uint32_t def2_traits{};
    uint32_t def3_traits{};
    GatherInsertRef list_refs[6]{};
    GatherInsertRef list2_refs[6]{};
    GatherInsertRef list3_refs[6]{};
    GatherInsertRef list4_refs[6]{};
    GatherInsertRef picture_primary_begin{};
    GatherInsertRef picture_primary_end{};
    GatherInsertRef picture_third_begin{};
    GatherInsertRef picture_third_end{};
    GatherInsertRef picture_second_begin{};
    GatherInsertRef picture_second_end{};
    GatherInsertRef picture_yard_begin{};
    GatherInsertRef picture_yard_end{};
    uint32_t picture_flag{};
    GatherInsertRef store_slots[8]{};
    GatherInsertRef outvec_begin{};
    GatherInsertRef outvec_end{};
    GatherInsertRef outvec_cap{};
    /// Index into gather_insert_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr GatherInsertCase gather_insert_cases[] = {
    {"one inside", 0u, {gather_insert_point, 0}, 5u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 5u, 19857408u, 33030144u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 4}, {gather_insert_list2, 0}, {gather_insert_list2, 0}, {gather_insert_list4, 0}, {gather_insert_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 0, 3},
    {"on the edge", 0u, {gather_insert_point, 0}, 5u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 5u, 19857408u, 33030144u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 4}, {gather_insert_list2, 0}, {gather_insert_list2, 0}, {gather_insert_list4, 0}, {gather_insert_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 3, 3},
    {"just outside", 0u, {gather_insert_point, 0}, 4u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 5u, 19857408u, 33030144u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 4}, {gather_insert_list2, 0}, {gather_insert_list2, 0}, {gather_insert_list4, 0}, {gather_insert_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 6, 0},
    {"x only", 0u, {gather_insert_point, 0}, 7u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 6u, 20119552u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 4}, {gather_insert_list2, 0}, {gather_insert_list2, 0}, {gather_insert_list4, 0}, {gather_insert_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 6, 3},
    {"x only outside", 0u, {gather_insert_point, 0}, 6u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 6u, 20119552u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 4}, {gather_insert_list2, 0}, {gather_insert_list2, 0}, {gather_insert_list4, 0}, {gather_insert_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 9, 0},
    {"z only", 0u, {gather_insert_point, 0}, 9u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 7u, 19660800u, 32178176u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 4}, {gather_insert_list2, 0}, {gather_insert_list2, 0}, {gather_insert_list4, 0}, {gather_insert_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 9, 3},
    {"z only outside", 0u, {gather_insert_point, 0}, 8u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 7u, 19660800u, 32178176u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 4}, {gather_insert_list2, 0}, {gather_insert_list2, 0}, {gather_insert_list4, 0}, {gather_insert_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 12, 0},
    {"held", 0u, {gather_insert_point, 0}, 50u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 8u, 19660800u, 32768000u, 16781312u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 4}, {gather_insert_list2, 0}, {gather_insert_list2, 0}, {gather_insert_list4, 0}, {gather_insert_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 12, 0},
    {"dead", 0u, {gather_insert_point, 0}, 50u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 9u, 19660800u, 32768000u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 4}, {gather_insert_list2, 0}, {gather_insert_list2, 0}, {gather_insert_list4, 0}, {gather_insert_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 12, 0},
    {"order kept", 0u, {gather_insert_point, 0}, 10u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 16777216u, 2u, 19660800u, 32899072u, 16777216u, 3u, 19988480u, 33095680u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 624}, {gather_insert_units, 0}, {gather_insert_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 312}, {gather_insert_units, 624}, {gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 624}, {gather_insert_units, 312}, {gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 12}, {gather_insert_list3, 0}, {gather_insert_list3, 12}, {gather_insert_list2, 0}, {gather_insert_list2, 0}, {gather_insert_list4, 0}, {gather_insert_list4, 12}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 12, 9},
    {"one already there", 0u, {gather_insert_point, 0}, 10u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 16777216u, 2u, 19660800u, 32899072u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 312}, {gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 312}, {gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 312}, {gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 8}, {gather_insert_list3, 0}, {gather_insert_list3, 8}, {gather_insert_list2, 0}, {gather_insert_list2, 0}, {gather_insert_list4, 0}, {gather_insert_list4, 8}, 1u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 4}, {-1, 939535136}, 21, 6},
    {"empty lists", 0u, {gather_insert_point, 0}, 10u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 0}, {gather_insert_list3, 0}, {gather_insert_list3, 0}, {gather_insert_list2, 0}, {gather_insert_list2, 0}, {gather_insert_list4, 0}, {gather_insert_list4, 0}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 27, 0},
    {"wrapped", 0u, {gather_insert_point, 0}, 0u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 1u, 2167144448u, 2180251648u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 4}, {gather_insert_list2, 0}, {gather_insert_list2, 0}, {gather_insert_list4, 0}, {gather_insert_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 27, 3},
    {"inside unit past the end", 0u, {gather_insert_point, 0}, 10u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 1u, 22282240u, 32768000u, 16777216u, 2u, 19660800u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 0}, {gather_insert_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {gather_insert_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {gather_insert_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 4}, {gather_insert_list2, 0}, {gather_insert_list2, 0}, {gather_insert_list4, 0}, {gather_insert_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 30, 0},
    {"second used", 0u, {gather_insert_point, 0}, 10u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 16777216u, 2u, 19660800u, 32899072u, 16777216u, 3u, 19660800u, 32833536u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {gather_insert_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 0}, {gather_insert_list2, 0}, {gather_insert_list2, 8}, {gather_insert_list4, 0}, {gather_insert_list4, 0}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 30, 6},
    {"second without flag", 0u, {gather_insert_point, 0}, 10u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 16777216u, 2u, 19660800u, 32899072u, 16777216u, 3u, 19660800u, 32833536u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {gather_insert_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 0}, {gather_insert_list2, 0}, {gather_insert_list2, 8}, {gather_insert_list4, 0}, {gather_insert_list4, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 36, 0},
    {"first found, second skipped", 0u, {gather_insert_point, 0}, 10u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 16777216u, 2u, 19660800u, 32899072u, 16777216u, 3u, 19660800u, 32833536u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 0}, {gather_insert_list2, 0}, {gather_insert_list2, 4}, {gather_insert_list4, 0}, {gather_insert_list4, 0}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 36, 3},
    {"existing entry, second skipped", 0u, {gather_insert_point, 0}, 10u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 16777216u, 2u, 19660800u, 32899072u, 16777216u, 3u, 19660800u, 32833536u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {gather_insert_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 0}, {gather_insert_list2, 0}, {gather_insert_list2, 8}, {gather_insert_list4, 0}, {gather_insert_list4, 0}, 1u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 4}, {-1, 939535136}, 39, 0},
    {"second outside", 0u, {gather_insert_point, 0}, 3u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 1u, 20316160u, 32768000u, 16777216u, 2u, 19660800u, 32833536u, 16777216u, 3u, 19660800u, 32768000u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {gather_insert_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 0}, {gather_insert_list2, 0}, {gather_insert_list2, 8}, {gather_insert_list4, 0}, {gather_insert_list4, 0}, 7u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 39, 4},
    {"second held", 0u, {gather_insert_point, 0}, 10u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 16781312u, 2u, 19660800u, 32833536u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {gather_insert_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 0}, {gather_insert_list3, 0}, {gather_insert_list3, 0}, {gather_insert_list2, 0}, {gather_insert_list2, 8}, {gather_insert_list4, 0}, {gather_insert_list4, 0}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 43, 0},
    {"flag high bit", 0u, {gather_insert_point, 0}, 10u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 16777216u, 2u, 19660800u, 32899072u, 16777216u, 3u, 19660800u, 32833536u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 624}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {gather_insert_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 0}, {gather_insert_list2, 0}, {gather_insert_list2, 8}, {gather_insert_list4, 0}, {gather_insert_list4, 0}, 256u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 43, 6},
    {"seat 10", 10u, {gather_insert_point, 0}, 10u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 16777216u, 2u, 19660800u, 32899072u, 16777216u, 3u, 19660800u, 32833536u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 0}, {gather_insert_list2, 0}, {gather_insert_list2, 0}, {gather_insert_list4, 0}, {gather_insert_list4, 0}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 49, 0},
    {"seat 9", 9u, {gather_insert_point, 0}, 10u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 16777216u, 2u, 19660800u, 32899072u, 16777216u, 3u, 19660800u, 32833536u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 0}, {gather_insert_list2, 0}, {gather_insert_list2, 0}, {gather_insert_list4, 0}, {gather_insert_list4, 0}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 49, 3},
    {"seat 1 none", 1u, {gather_insert_point, 0}, 10u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 16777216u, 2u, 19660800u, 32899072u, 16777216u, 3u, 19660800u, 32833536u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 0}, {gather_insert_list2, 0}, {gather_insert_list2, 0}, {gather_insert_list4, 0}, {gather_insert_list4, 0}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 52, 0},
    {"random 0", 0u, {gather_insert_point, 0}, 25u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 5u, 21626880u, 32899072u, 16777216u, 3u, 19660800u, 35389440u, 16777224u, 2u, 26214400u, 32768000u, 1090519040u, 0u, 21626880u, 35389440u, 0u, 14u, 19398656u, 26214400u, 16777218u, 0u, 19398656u, 32309248u, 16781314u, 1u, {gather_insert_def2, 0}, 0u, {gather_insert_def1, 0}, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 129u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 1560}, {gather_insert_units, 624}, {gather_insert_units, 0}, {gather_insert_units, 936}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 1248}, {gather_insert_units, 312}, {gather_insert_units, 1560}, {gather_insert_units, 1560}, {gather_insert_units, 0}, {gather_insert_units, 1560}}, {{gather_insert_units, 1248}, {gather_insert_units, 936}, {gather_insert_units, 0}, {gather_insert_units, 624}, {gather_insert_units, 624}, {-1, 0}}, {{gather_insert_units, 936}, {gather_insert_units, 936}, {gather_insert_units, 0}, {gather_insert_units, 0}, {gather_insert_units, 1248}, {gather_insert_units, 936}}, {gather_insert_list, 0}, {gather_insert_list, 16}, {gather_insert_list3, 0}, {gather_insert_list3, 20}, {gather_insert_list2, 0}, {gather_insert_list2, 24}, {gather_insert_list4, 0}, {gather_insert_list4, 24}, 5u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 4}, {-1, 939535136}, 52, 0},
    {"random 1", 0u, {gather_insert_point, 0}, 10u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 12u, 20119552u, 32309248u, 3514539419u, 11u, 13107200u, 26214400u, 1090523136u, 14u, 26214400u, 32768000u, 1090519040u, 4u, 19726336u, 32309248u, 8u, 14u, 18677760u, 32571392u, 2u, 2u, 19070976u, 32768000u, 16777216u, 129u, {gather_insert_def2, 0}, 129u, {gather_insert_def3, 0}, 1u, {gather_insert_def1, 0}, 3u, {gather_insert_def2, 0}, 1u, {gather_insert_def3, 0}, 2u, {gather_insert_def3, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 312}, {gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 1248}, {gather_insert_units, 1248}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 1560}, {gather_insert_units, 0}, {gather_insert_units, 1560}, {gather_insert_units, 312}, {gather_insert_units, 1560}, {gather_insert_units, 624}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 8}, {gather_insert_list3, 0}, {gather_insert_list3, 24}, {gather_insert_list2, 0}, {gather_insert_list2, 8}, {gather_insert_list4, 0}, {gather_insert_list4, 0}, 0u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 4}, {-1, 939535136}, 52, 0},
    {"random 2", 0u, {gather_insert_point, 0}, 5u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 9u, 20119552u, 32899072u, 1090519040u, 3u, 19857408u, 32768000u, 16781312u, 2u, 19726336u, 33030144u, 16777218u, 7u, 21626880u, 32768000u, 16777216u, 12u, 19070976u, 26214400u, 16777216u, 15u, 26214400u, 32768000u, 16777224u, 1u, {gather_insert_def1, 0}, 254u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 254u, {gather_insert_def2, 0}, 254u, {gather_insert_def3, 0}, 1u, {gather_insert_def0, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 0}, {gather_insert_units, 312}, {gather_insert_units, 1560}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 936}, {gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 936}, {gather_insert_units, 936}, {gather_insert_units, 1248}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 4}, {gather_insert_list3, 0}, {gather_insert_list3, 8}, {gather_insert_list2, 0}, {gather_insert_list2, 12}, {gather_insert_list4, 0}, {gather_insert_list4, 12}, 0u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 4}, {-1, 939535136}, 52, 0},
    {"random 3", 0u, {gather_insert_point, 0}, 10u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 8u, 19857408u, 26214400u, 16777216u, 1u, 19398656u, 35389440u, 2u, 10u, 19660800u, 33030144u, 0u, 7u, 26214400u, 32768000u, 16781312u, 10u, 19398656u, 26214400u, 1090519040u, 13u, 19660800u, 32309248u, 16777216u, 2u, {gather_insert_def1, 0}, 0u, {gather_insert_def3, 0}, 129u, {gather_insert_def0, 0}, 0u, {gather_insert_def0, 0}, 1u, {gather_insert_def0, 0}, 129u, {gather_insert_def3, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 624}, {gather_insert_units, 1248}, {gather_insert_units, 624}, {gather_insert_units, 936}, {gather_insert_units, 312}, {gather_insert_units, 936}}, {{gather_insert_units, 1560}, {gather_insert_units, 312}, {gather_insert_units, 1560}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 1560}, {gather_insert_units, 1560}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_insert_units, 312}, {gather_insert_units, 936}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 24}, {gather_insert_list3, 0}, {gather_insert_list3, 8}, {gather_insert_list2, 0}, {gather_insert_list2, 12}, {gather_insert_list4, 0}, {gather_insert_list4, 8}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 52, 0},
    {"random 4", 0u, {gather_insert_point, 0}, 10u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 7u, 19070976u, 32899072u, 2u, 11u, 22282240u, 35389440u, 1090519040u, 15u, 26214400u, 33030144u, 16777224u, 12u, 21626880u, 33030144u, 16777224u, 13u, 19660800u, 35389440u, 16777216u, 2u, 22544384u, 30539776u, 16777224u, 1u, {gather_insert_def0, 0}, 129u, {gather_insert_def0, 0}, 254u, {gather_insert_def0, 0}, 0u, {gather_insert_def3, 0}, 254u, {gather_insert_def0, 0}, 2u, {gather_insert_def2, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 312}, {gather_insert_units, 312}, {gather_insert_units, 312}, {gather_insert_units, 624}, {gather_insert_units, 312}, {-1, 0}}, {{gather_insert_units, 0}, {gather_insert_units, 936}, {gather_insert_units, 0}, {gather_insert_units, 1248}, {gather_insert_units, 1560}, {-1, 0}}, {{gather_insert_units, 624}, {gather_insert_units, 1560}, {gather_insert_units, 936}, {gather_insert_units, 1560}, {gather_insert_units, 936}, {gather_insert_units, 936}}, {{gather_insert_units, 312}, {gather_insert_units, 624}, {gather_insert_units, 936}, {gather_insert_units, 0}, {-1, 0}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 20}, {gather_insert_list3, 0}, {gather_insert_list3, 24}, {gather_insert_list2, 0}, {gather_insert_list2, 20}, {gather_insert_list4, 0}, {gather_insert_list4, 16}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 0}, {-1, 939535136}, 52, 0},
    {"random 5", 0u, {gather_insert_point, 0}, 100u, 3735928559u, {gather_insert_outvec, 0}, 19660800u, 32768000u, 1u, 21168128u, 33751040u, 16777216u, 7u, 19660800u, 32571392u, 16777216u, 9u, 19660800u, 26214400u, 2u, 8u, 13107200u, 32899072u, 1073741824u, 7u, 19398656u, 35389440u, 16777218u, 3u, 19726336u, 26214400u, 16777224u, 129u, {gather_insert_def3, 0}, 1u, {gather_insert_def1, 0}, 3u, {gather_insert_def3, 0}, 129u, {gather_insert_def3, 0}, 3u, {gather_insert_def2, 0}, 1u, {gather_insert_def1, 0}, 768u, 256u, 512u, 0u, {{gather_insert_units, 1560}, {gather_insert_units, 936}, {gather_insert_units, 1560}, {gather_insert_units, 1560}, {gather_insert_units, 312}, {-1, 0}}, {{gather_insert_units, 624}, {gather_insert_units, 1248}, {gather_insert_units, 312}, {gather_insert_units, 936}, {gather_insert_units, 312}, {-1, 0}}, {{gather_insert_units, 624}, {gather_insert_units, 936}, {gather_insert_units, 0}, {gather_insert_units, 1248}, {gather_insert_units, 1560}, {-1, 0}}, {{gather_insert_units, 624}, {gather_insert_units, 0}, {gather_insert_units, 0}, {gather_insert_units, 1248}, {gather_insert_units, 312}, {-1, 0}}, {gather_insert_list, 0}, {gather_insert_list, 20}, {gather_insert_list3, 0}, {gather_insert_list3, 20}, {gather_insert_list2, 0}, {gather_insert_list2, 20}, {gather_insert_list4, 0}, {gather_insert_list4, 20}, 1u, {{gather_insert_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_insert_store, 0}, {gather_insert_store, 4}, {-1, 939535136}, 52, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GatherInsertChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr GatherInsertChange gather_insert_changes[] = {
    {gather_insert_store, 1, 0x11},
    {gather_insert_store, 3, 0x38},
    {gather_insert_outvec, 8, 0x04},
    {gather_insert_store, 1, 0x11},
    {gather_insert_store, 3, 0x38},
    {gather_insert_outvec, 8, 0x04},
    {gather_insert_store, 1, 0x11},
    {gather_insert_store, 3, 0x38},
    {gather_insert_outvec, 8, 0x04},
    {gather_insert_store, 1, 0x11},
    {gather_insert_store, 3, 0x38},
    {gather_insert_outvec, 8, 0x04},
    {gather_insert_store, 0, 0x70},
    {gather_insert_store, 1, 0x13},
    {gather_insert_store, 3, 0x38},
    {gather_insert_store, 5, 0x11},
    {gather_insert_store, 7, 0x38},
    {gather_insert_store, 8, 0x38},
    {gather_insert_store, 9, 0x12},
    {gather_insert_store, 11, 0x38},
    {gather_insert_outvec, 8, 0x0c},
    {gather_insert_store, 4, 0x38},
    {gather_insert_store, 5, 0x12},
    {gather_insert_store, 7, 0x38},
    {gather_insert_store, 9, 0x11},
    {gather_insert_store, 11, 0x38},
    {gather_insert_outvec, 8, 0x0c},
    {gather_insert_store, 1, 0x11},
    {gather_insert_store, 3, 0x38},
    {gather_insert_outvec, 8, 0x04},
    {gather_insert_store, 1, 0x11},
    {gather_insert_store, 3, 0x38},
    {gather_insert_store, 4, 0x38},
    {gather_insert_store, 5, 0x12},
    {gather_insert_store, 7, 0x38},
    {gather_insert_outvec, 8, 0x08},
    {gather_insert_store, 1, 0x11},
    {gather_insert_store, 3, 0x38},
    {gather_insert_outvec, 8, 0x04},
    {gather_insert_store, 0, 0x38},
    {gather_insert_store, 1, 0x12},
    {gather_insert_store, 3, 0x38},
    {gather_insert_outvec, 8, 0x04},
    {gather_insert_store, 1, 0x11},
    {gather_insert_store, 3, 0x38},
    {gather_insert_store, 4, 0x38},
    {gather_insert_store, 5, 0x12},
    {gather_insert_store, 7, 0x38},
    {gather_insert_outvec, 8, 0x08},
    {gather_insert_store, 1, 0x11},
    {gather_insert_store, 3, 0x38},
    {gather_insert_outvec, 8, 0x04},
    {gather_insert_store, 4, 0x38},
    {gather_insert_store, 5, 0x12},
    {gather_insert_store, 7, 0x38},
    {gather_insert_outvec, 8, 0x08},
};
// End of reference cases xzgjnmpkkj.
// clang-format on

// clang-format off
// Reference cases, generated: set sznzjqmtsz, 20 cases. Do not edit by hand.
enum GatherThirdBuffer : int8_t { gather_third_point, gather_third_units, gather_third_def0, gather_third_def1, gather_third_def2, gather_third_def3, gather_third_list, gather_third_list2, gather_third_list3, gather_third_list4, gather_third_picture, gather_third_store, gather_third_outvec };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GatherThirdRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GatherThirdCase {
    const char* name{};
    uint32_t seat{};
    GatherThirdRef point_arg{};
    uint32_t radius{};
    uint32_t ignored{};
    GatherThirdRef out_arg{};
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
    GatherThirdRef units_u0_def{};
    uint8_t units_u1_activity{};
    GatherThirdRef units_u1_def{};
    uint8_t units_u2_activity{};
    GatherThirdRef units_u2_def{};
    uint8_t units_u3_activity{};
    GatherThirdRef units_u3_def{};
    uint8_t units_u4_activity{};
    GatherThirdRef units_u4_def{};
    uint8_t units_u5_activity{};
    GatherThirdRef units_u5_def{};
    uint32_t def0_traits{};
    uint32_t def1_traits{};
    uint32_t def2_traits{};
    uint32_t def3_traits{};
    GatherThirdRef list_refs[6]{};
    GatherThirdRef list2_refs[6]{};
    GatherThirdRef list3_refs[6]{};
    GatherThirdRef list4_refs[6]{};
    GatherThirdRef picture_primary_begin{};
    GatherThirdRef picture_primary_end{};
    GatherThirdRef picture_third_begin{};
    GatherThirdRef picture_third_end{};
    GatherThirdRef picture_second_begin{};
    GatherThirdRef picture_second_end{};
    GatherThirdRef picture_yard_begin{};
    GatherThirdRef picture_yard_end{};
    uint32_t picture_flag{};
    GatherThirdRef store_slots[8]{};
    GatherThirdRef outvec_begin{};
    GatherThirdRef outvec_end{};
    GatherThirdRef outvec_cap{};
    /// Index into gather_third_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr GatherThirdCase gather_third_cases[] = {
    {"one inside", 0u, {gather_third_point, 0}, 5u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 5u, 19857408u, 33030144u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 768u, 256u, 512u, 0u, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_list, 0}, {gather_third_list, 4}, {gather_third_list3, 0}, {gather_third_list3, 4}, {gather_third_list2, 0}, {gather_third_list2, 0}, {gather_third_list4, 0}, {gather_third_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 0}, {-1, 939535136}, 0, 3},
    {"on the edge", 0u, {gather_third_point, 0}, 5u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 5u, 19857408u, 33030144u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 768u, 256u, 512u, 0u, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_list, 0}, {gather_third_list, 4}, {gather_third_list3, 0}, {gather_third_list3, 4}, {gather_third_list2, 0}, {gather_third_list2, 0}, {gather_third_list4, 0}, {gather_third_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 0}, {-1, 939535136}, 3, 3},
    {"just outside", 0u, {gather_third_point, 0}, 4u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 5u, 19857408u, 33030144u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 768u, 256u, 512u, 0u, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_list, 0}, {gather_third_list, 4}, {gather_third_list3, 0}, {gather_third_list3, 4}, {gather_third_list2, 0}, {gather_third_list2, 0}, {gather_third_list4, 0}, {gather_third_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 0}, {-1, 939535136}, 6, 0},
    {"x only", 0u, {gather_third_point, 0}, 7u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 6u, 20119552u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 768u, 256u, 512u, 0u, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_list, 0}, {gather_third_list, 4}, {gather_third_list3, 0}, {gather_third_list3, 4}, {gather_third_list2, 0}, {gather_third_list2, 0}, {gather_third_list4, 0}, {gather_third_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 0}, {-1, 939535136}, 6, 3},
    {"x only outside", 0u, {gather_third_point, 0}, 6u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 6u, 20119552u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 768u, 256u, 512u, 0u, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_list, 0}, {gather_third_list, 4}, {gather_third_list3, 0}, {gather_third_list3, 4}, {gather_third_list2, 0}, {gather_third_list2, 0}, {gather_third_list4, 0}, {gather_third_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 0}, {-1, 939535136}, 9, 0},
    {"z only", 0u, {gather_third_point, 0}, 9u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 7u, 19660800u, 32178176u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 768u, 256u, 512u, 0u, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_list, 0}, {gather_third_list, 4}, {gather_third_list3, 0}, {gather_third_list3, 4}, {gather_third_list2, 0}, {gather_third_list2, 0}, {gather_third_list4, 0}, {gather_third_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 0}, {-1, 939535136}, 9, 3},
    {"z only outside", 0u, {gather_third_point, 0}, 8u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 7u, 19660800u, 32178176u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 768u, 256u, 512u, 0u, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_list, 0}, {gather_third_list, 4}, {gather_third_list3, 0}, {gather_third_list3, 4}, {gather_third_list2, 0}, {gather_third_list2, 0}, {gather_third_list4, 0}, {gather_third_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 0}, {-1, 939535136}, 12, 0},
    {"held", 0u, {gather_third_point, 0}, 50u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 8u, 19660800u, 32768000u, 16781312u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 768u, 256u, 512u, 0u, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_list, 0}, {gather_third_list, 4}, {gather_third_list3, 0}, {gather_third_list3, 4}, {gather_third_list2, 0}, {gather_third_list2, 0}, {gather_third_list4, 0}, {gather_third_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 0}, {-1, 939535136}, 12, 0},
    {"dead", 0u, {gather_third_point, 0}, 50u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 9u, 19660800u, 32768000u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 768u, 256u, 512u, 0u, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_list, 0}, {gather_third_list, 4}, {gather_third_list3, 0}, {gather_third_list3, 4}, {gather_third_list2, 0}, {gather_third_list2, 0}, {gather_third_list4, 0}, {gather_third_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 0}, {-1, 939535136}, 12, 0},
    {"order kept", 0u, {gather_third_point, 0}, 10u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 16777216u, 2u, 19660800u, 32899072u, 16777216u, 3u, 19988480u, 33095680u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_third_def0, 0}, 1u, {gather_third_def0, 0}, 1u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 768u, 256u, 512u, 0u, {{gather_third_units, 624}, {gather_third_units, 0}, {gather_third_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 312}, {gather_third_units, 624}, {gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 624}, {gather_third_units, 312}, {gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_list, 0}, {gather_third_list, 12}, {gather_third_list3, 0}, {gather_third_list3, 12}, {gather_third_list2, 0}, {gather_third_list2, 0}, {gather_third_list4, 0}, {gather_third_list4, 12}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 0}, {-1, 939535136}, 12, 9},
    {"one already there", 0u, {gather_third_point, 0}, 10u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 16777216u, 2u, 19660800u, 32899072u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_third_def0, 0}, 1u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 768u, 256u, 512u, 0u, {{gather_third_units, 312}, {gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 312}, {gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 312}, {gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_list, 0}, {gather_third_list, 8}, {gather_third_list3, 0}, {gather_third_list3, 8}, {gather_third_list2, 0}, {gather_third_list2, 0}, {gather_third_list4, 0}, {gather_third_list4, 8}, 1u, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 4}, {-1, 939535136}, 21, 6},
    {"empty lists", 0u, {gather_third_point, 0}, 10u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 768u, 256u, 512u, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_list, 0}, {gather_third_list, 0}, {gather_third_list3, 0}, {gather_third_list3, 0}, {gather_third_list2, 0}, {gather_third_list2, 0}, {gather_third_list4, 0}, {gather_third_list4, 0}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 0}, {-1, 939535136}, 27, 0},
    {"wrapped", 0u, {gather_third_point, 0}, 0u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 1u, 2167144448u, 2180251648u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 768u, 256u, 512u, 0u, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_list, 0}, {gather_third_list, 4}, {gather_third_list3, 0}, {gather_third_list3, 4}, {gather_third_list2, 0}, {gather_third_list2, 0}, {gather_third_list4, 0}, {gather_third_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 0}, {-1, 939535136}, 27, 3},
    {"inside unit past the end", 0u, {gather_third_point, 0}, 10u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 1u, 22282240u, 32768000u, 16777216u, 2u, 19660800u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_third_def0, 0}, 1u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 768u, 256u, 512u, 0u, {{gather_third_units, 0}, {gather_third_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {gather_third_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {gather_third_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_list, 0}, {gather_third_list, 4}, {gather_third_list3, 0}, {gather_third_list3, 4}, {gather_third_list2, 0}, {gather_third_list2, 0}, {gather_third_list4, 0}, {gather_third_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 0}, {-1, 939535136}, 30, 0},
    {"random 0", 0u, {gather_third_point, 0}, 25u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 5u, 21626880u, 32899072u, 16777216u, 3u, 19660800u, 35389440u, 16777224u, 2u, 26214400u, 32768000u, 1090519040u, 0u, 21626880u, 35389440u, 0u, 14u, 19398656u, 26214400u, 16777218u, 0u, 19398656u, 32309248u, 16781314u, 1u, {gather_third_def2, 0}, 0u, {gather_third_def1, 0}, 1u, {gather_third_def0, 0}, 1u, {gather_third_def0, 0}, 1u, {gather_third_def0, 0}, 129u, {gather_third_def0, 0}, 768u, 256u, 512u, 0u, {{gather_third_units, 1560}, {gather_third_units, 624}, {gather_third_units, 0}, {gather_third_units, 936}, {-1, 0}, {-1, 0}}, {{gather_third_units, 1248}, {gather_third_units, 312}, {gather_third_units, 1560}, {gather_third_units, 1560}, {gather_third_units, 0}, {gather_third_units, 1560}}, {{gather_third_units, 1248}, {gather_third_units, 936}, {gather_third_units, 0}, {gather_third_units, 624}, {gather_third_units, 624}, {-1, 0}}, {{gather_third_units, 936}, {gather_third_units, 936}, {gather_third_units, 0}, {gather_third_units, 0}, {gather_third_units, 1248}, {gather_third_units, 936}}, {gather_third_list, 0}, {gather_third_list, 16}, {gather_third_list3, 0}, {gather_third_list3, 20}, {gather_third_list2, 0}, {gather_third_list2, 24}, {gather_third_list4, 0}, {gather_third_list4, 24}, 5u, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 4}, {-1, 939535136}, 30, 0},
    {"random 1", 0u, {gather_third_point, 0}, 10u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 12u, 20119552u, 32309248u, 3514539419u, 11u, 13107200u, 26214400u, 1090523136u, 14u, 26214400u, 32768000u, 1090519040u, 4u, 19726336u, 32309248u, 8u, 14u, 18677760u, 32571392u, 2u, 2u, 19070976u, 32768000u, 16777216u, 129u, {gather_third_def2, 0}, 129u, {gather_third_def3, 0}, 1u, {gather_third_def1, 0}, 3u, {gather_third_def2, 0}, 1u, {gather_third_def3, 0}, 2u, {gather_third_def3, 0}, 768u, 256u, 512u, 0u, {{gather_third_units, 312}, {gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 1248}, {gather_third_units, 1248}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 1560}, {gather_third_units, 0}, {gather_third_units, 1560}, {gather_third_units, 312}, {gather_third_units, 1560}, {gather_third_units, 624}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_list, 0}, {gather_third_list, 8}, {gather_third_list3, 0}, {gather_third_list3, 24}, {gather_third_list2, 0}, {gather_third_list2, 8}, {gather_third_list4, 0}, {gather_third_list4, 0}, 0u, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 4}, {-1, 939535136}, 30, 10},
    {"random 2", 0u, {gather_third_point, 0}, 5u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 9u, 20119552u, 32899072u, 1090519040u, 3u, 19857408u, 32768000u, 16781312u, 2u, 19726336u, 33030144u, 16777218u, 7u, 21626880u, 32768000u, 16777216u, 12u, 19070976u, 26214400u, 16777216u, 15u, 26214400u, 32768000u, 16777224u, 1u, {gather_third_def1, 0}, 254u, {gather_third_def0, 0}, 1u, {gather_third_def0, 0}, 254u, {gather_third_def2, 0}, 254u, {gather_third_def3, 0}, 1u, {gather_third_def0, 0}, 768u, 256u, 512u, 0u, {{gather_third_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 0}, {gather_third_units, 312}, {gather_third_units, 1560}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 936}, {gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 936}, {gather_third_units, 936}, {gather_third_units, 1248}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_list, 0}, {gather_third_list, 4}, {gather_third_list3, 0}, {gather_third_list3, 8}, {gather_third_list2, 0}, {gather_third_list2, 12}, {gather_third_list4, 0}, {gather_third_list4, 12}, 0u, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 4}, {-1, 939535136}, 40, 0},
    {"random 3", 0u, {gather_third_point, 0}, 10u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 8u, 19857408u, 26214400u, 16777216u, 1u, 19398656u, 35389440u, 2u, 10u, 19660800u, 33030144u, 0u, 7u, 26214400u, 32768000u, 16781312u, 10u, 19398656u, 26214400u, 1090519040u, 13u, 19660800u, 32309248u, 16777216u, 2u, {gather_third_def1, 0}, 0u, {gather_third_def3, 0}, 129u, {gather_third_def0, 0}, 0u, {gather_third_def0, 0}, 1u, {gather_third_def0, 0}, 129u, {gather_third_def3, 0}, 768u, 256u, 512u, 0u, {{gather_third_units, 624}, {gather_third_units, 1248}, {gather_third_units, 624}, {gather_third_units, 936}, {gather_third_units, 312}, {gather_third_units, 936}}, {{gather_third_units, 1560}, {gather_third_units, 312}, {gather_third_units, 1560}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 1560}, {gather_third_units, 1560}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_third_units, 312}, {gather_third_units, 936}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_list, 0}, {gather_third_list, 24}, {gather_third_list3, 0}, {gather_third_list3, 8}, {gather_third_list2, 0}, {gather_third_list2, 12}, {gather_third_list4, 0}, {gather_third_list4, 8}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 0}, {-1, 939535136}, 40, 7},
    {"random 4", 0u, {gather_third_point, 0}, 10u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 7u, 19070976u, 32899072u, 2u, 11u, 22282240u, 35389440u, 1090519040u, 15u, 26214400u, 33030144u, 16777224u, 12u, 21626880u, 33030144u, 16777224u, 13u, 19660800u, 35389440u, 16777216u, 2u, 22544384u, 30539776u, 16777224u, 1u, {gather_third_def0, 0}, 129u, {gather_third_def0, 0}, 254u, {gather_third_def0, 0}, 0u, {gather_third_def3, 0}, 254u, {gather_third_def0, 0}, 2u, {gather_third_def2, 0}, 768u, 256u, 512u, 0u, {{gather_third_units, 312}, {gather_third_units, 312}, {gather_third_units, 312}, {gather_third_units, 624}, {gather_third_units, 312}, {-1, 0}}, {{gather_third_units, 0}, {gather_third_units, 936}, {gather_third_units, 0}, {gather_third_units, 1248}, {gather_third_units, 1560}, {-1, 0}}, {{gather_third_units, 624}, {gather_third_units, 1560}, {gather_third_units, 936}, {gather_third_units, 1560}, {gather_third_units, 936}, {gather_third_units, 936}}, {{gather_third_units, 312}, {gather_third_units, 624}, {gather_third_units, 936}, {gather_third_units, 0}, {-1, 0}, {-1, 0}}, {gather_third_list, 0}, {gather_third_list, 20}, {gather_third_list3, 0}, {gather_third_list3, 24}, {gather_third_list2, 0}, {gather_third_list2, 20}, {gather_third_list4, 0}, {gather_third_list4, 16}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 0}, {-1, 939535136}, 47, 0},
    {"random 5", 0u, {gather_third_point, 0}, 100u, 3735928559u, {gather_third_outvec, 0}, 19660800u, 32768000u, 1u, 21168128u, 33751040u, 16777216u, 7u, 19660800u, 32571392u, 16777216u, 9u, 19660800u, 26214400u, 2u, 8u, 13107200u, 32899072u, 1073741824u, 7u, 19398656u, 35389440u, 16777218u, 3u, 19726336u, 26214400u, 16777224u, 129u, {gather_third_def3, 0}, 1u, {gather_third_def1, 0}, 3u, {gather_third_def3, 0}, 129u, {gather_third_def3, 0}, 3u, {gather_third_def2, 0}, 1u, {gather_third_def1, 0}, 768u, 256u, 512u, 0u, {{gather_third_units, 1560}, {gather_third_units, 936}, {gather_third_units, 1560}, {gather_third_units, 1560}, {gather_third_units, 312}, {-1, 0}}, {{gather_third_units, 624}, {gather_third_units, 1248}, {gather_third_units, 312}, {gather_third_units, 936}, {gather_third_units, 312}, {-1, 0}}, {{gather_third_units, 624}, {gather_third_units, 936}, {gather_third_units, 0}, {gather_third_units, 1248}, {gather_third_units, 1560}, {-1, 0}}, {{gather_third_units, 624}, {gather_third_units, 0}, {gather_third_units, 0}, {gather_third_units, 1248}, {gather_third_units, 312}, {-1, 0}}, {gather_third_list, 0}, {gather_third_list, 20}, {gather_third_list3, 0}, {gather_third_list3, 20}, {gather_third_list2, 0}, {gather_third_list2, 20}, {gather_third_list4, 0}, {gather_third_list4, 20}, 1u, {{gather_third_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_third_store, 0}, {gather_third_store, 4}, {-1, 939535136}, 47, 6},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GatherThirdChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr GatherThirdChange gather_third_changes[] = {
    {gather_third_store, 1, 0x11},
    {gather_third_store, 3, 0x38},
    {gather_third_outvec, 8, 0x04},
    {gather_third_store, 1, 0x11},
    {gather_third_store, 3, 0x38},
    {gather_third_outvec, 8, 0x04},
    {gather_third_store, 1, 0x11},
    {gather_third_store, 3, 0x38},
    {gather_third_outvec, 8, 0x04},
    {gather_third_store, 1, 0x11},
    {gather_third_store, 3, 0x38},
    {gather_third_outvec, 8, 0x04},
    {gather_third_store, 0, 0x38},
    {gather_third_store, 1, 0x12},
    {gather_third_store, 3, 0x38},
    {gather_third_store, 4, 0x70},
    {gather_third_store, 5, 0x13},
    {gather_third_store, 7, 0x38},
    {gather_third_store, 9, 0x11},
    {gather_third_store, 11, 0x38},
    {gather_third_outvec, 8, 0x0c},
    {gather_third_store, 4, 0x38},
    {gather_third_store, 5, 0x12},
    {gather_third_store, 7, 0x38},
    {gather_third_store, 9, 0x11},
    {gather_third_store, 11, 0x38},
    {gather_third_outvec, 8, 0x0c},
    {gather_third_store, 1, 0x11},
    {gather_third_store, 3, 0x38},
    {gather_third_outvec, 8, 0x04},
    {gather_third_store, 4, 0x18},
    {gather_third_store, 5, 0x17},
    {gather_third_store, 7, 0x38},
    {gather_third_store, 8, 0x18},
    {gather_third_store, 9, 0x17},
    {gather_third_store, 11, 0x38},
    {gather_third_store, 12, 0x18},
    {gather_third_store, 13, 0x17},
    {gather_third_store, 15, 0x38},
    {gather_third_outvec, 8, 0x10},
    {gather_third_store, 0, 0x18},
    {gather_third_store, 1, 0x17},
    {gather_third_store, 3, 0x38},
    {gather_third_store, 4, 0x18},
    {gather_third_store, 5, 0x17},
    {gather_third_store, 7, 0x38},
    {gather_third_outvec, 8, 0x08},
    {gather_third_store, 5, 0x11},
    {gather_third_store, 7, 0x38},
    {gather_third_store, 8, 0xe0},
    {gather_third_store, 9, 0x15},
    {gather_third_store, 11, 0x38},
    {gather_third_outvec, 8, 0x0c},
};
// End of reference cases sznzjqmtsz.
// clang-format on

// clang-format off
// Reference cases, generated: set rjsvgmhmyw, 23 cases. Do not edit by hand.
enum GatherYardBuffer : int8_t { gather_yard_point, gather_yard_units, gather_yard_def0, gather_yard_def1, gather_yard_def2, gather_yard_def3, gather_yard_list, gather_yard_list2, gather_yard_list3, gather_yard_list4, gather_yard_picture, gather_yard_store, gather_yard_outvec };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GatherYardRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GatherYardCase {
    const char* name{};
    uint32_t seat{};
    GatherYardRef point_arg{};
    uint32_t radius{};
    GatherYardRef out_arg{};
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
    GatherYardRef units_u0_def{};
    uint8_t units_u1_activity{};
    GatherYardRef units_u1_def{};
    uint8_t units_u2_activity{};
    GatherYardRef units_u2_def{};
    uint8_t units_u3_activity{};
    GatherYardRef units_u3_def{};
    uint8_t units_u4_activity{};
    GatherYardRef units_u4_def{};
    uint8_t units_u5_activity{};
    GatherYardRef units_u5_def{};
    uint32_t def0_traits{};
    uint32_t def1_traits{};
    uint32_t def2_traits{};
    uint32_t def3_traits{};
    GatherYardRef list_refs[6]{};
    GatherYardRef list2_refs[6]{};
    GatherYardRef list3_refs[6]{};
    GatherYardRef list4_refs[6]{};
    GatherYardRef picture_primary_begin{};
    GatherYardRef picture_primary_end{};
    GatherYardRef picture_third_begin{};
    GatherYardRef picture_third_end{};
    GatherYardRef picture_second_begin{};
    GatherYardRef picture_second_end{};
    GatherYardRef picture_yard_begin{};
    GatherYardRef picture_yard_end{};
    uint32_t picture_flag{};
    GatherYardRef store_slots[8]{};
    GatherYardRef outvec_begin{};
    GatherYardRef outvec_end{};
    GatherYardRef outvec_cap{};
    /// Index into gather_yard_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr GatherYardCase gather_yard_cases[] = {
    {"one inside", 0u, {gather_yard_point, 0}, 5u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 5u, 19857408u, 33030144u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 768u, 256u, 512u, 0u, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 4}, {gather_yard_list3, 0}, {gather_yard_list3, 4}, {gather_yard_list2, 0}, {gather_yard_list2, 0}, {gather_yard_list4, 0}, {gather_yard_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 0}, {-1, 939535136}, 0, 3},
    {"on the edge", 0u, {gather_yard_point, 0}, 5u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 5u, 19857408u, 33030144u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 768u, 256u, 512u, 0u, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 4}, {gather_yard_list3, 0}, {gather_yard_list3, 4}, {gather_yard_list2, 0}, {gather_yard_list2, 0}, {gather_yard_list4, 0}, {gather_yard_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 0}, {-1, 939535136}, 3, 3},
    {"just outside", 0u, {gather_yard_point, 0}, 4u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 5u, 19857408u, 33030144u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 768u, 256u, 512u, 0u, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 4}, {gather_yard_list3, 0}, {gather_yard_list3, 4}, {gather_yard_list2, 0}, {gather_yard_list2, 0}, {gather_yard_list4, 0}, {gather_yard_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 0}, {-1, 939535136}, 6, 0},
    {"x only", 0u, {gather_yard_point, 0}, 7u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 6u, 20119552u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 768u, 256u, 512u, 0u, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 4}, {gather_yard_list3, 0}, {gather_yard_list3, 4}, {gather_yard_list2, 0}, {gather_yard_list2, 0}, {gather_yard_list4, 0}, {gather_yard_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 0}, {-1, 939535136}, 6, 3},
    {"x only outside", 0u, {gather_yard_point, 0}, 6u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 6u, 20119552u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 768u, 256u, 512u, 0u, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 4}, {gather_yard_list3, 0}, {gather_yard_list3, 4}, {gather_yard_list2, 0}, {gather_yard_list2, 0}, {gather_yard_list4, 0}, {gather_yard_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 0}, {-1, 939535136}, 9, 0},
    {"z only", 0u, {gather_yard_point, 0}, 9u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 7u, 19660800u, 32178176u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 768u, 256u, 512u, 0u, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 4}, {gather_yard_list3, 0}, {gather_yard_list3, 4}, {gather_yard_list2, 0}, {gather_yard_list2, 0}, {gather_yard_list4, 0}, {gather_yard_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 0}, {-1, 939535136}, 9, 3},
    {"z only outside", 0u, {gather_yard_point, 0}, 8u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 7u, 19660800u, 32178176u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 768u, 256u, 512u, 0u, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 4}, {gather_yard_list3, 0}, {gather_yard_list3, 4}, {gather_yard_list2, 0}, {gather_yard_list2, 0}, {gather_yard_list4, 0}, {gather_yard_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 0}, {-1, 939535136}, 12, 0},
    {"held", 0u, {gather_yard_point, 0}, 50u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 8u, 19660800u, 32768000u, 16781312u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 768u, 256u, 512u, 0u, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 4}, {gather_yard_list3, 0}, {gather_yard_list3, 4}, {gather_yard_list2, 0}, {gather_yard_list2, 0}, {gather_yard_list4, 0}, {gather_yard_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 0}, {-1, 939535136}, 12, 3},
    {"dead", 0u, {gather_yard_point, 0}, 50u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 9u, 19660800u, 32768000u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 768u, 256u, 512u, 0u, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 4}, {gather_yard_list3, 0}, {gather_yard_list3, 4}, {gather_yard_list2, 0}, {gather_yard_list2, 0}, {gather_yard_list4, 0}, {gather_yard_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 0}, {-1, 939535136}, 15, 3},
    {"order kept", 0u, {gather_yard_point, 0}, 10u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 16777216u, 2u, 19660800u, 32899072u, 16777216u, 3u, 19988480u, 33095680u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_yard_def0, 0}, 1u, {gather_yard_def0, 0}, 1u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 768u, 256u, 512u, 0u, {{gather_yard_units, 624}, {gather_yard_units, 0}, {gather_yard_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 312}, {gather_yard_units, 624}, {gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 624}, {gather_yard_units, 312}, {gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 12}, {gather_yard_list3, 0}, {gather_yard_list3, 12}, {gather_yard_list2, 0}, {gather_yard_list2, 0}, {gather_yard_list4, 0}, {gather_yard_list4, 12}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 0}, {-1, 939535136}, 18, 9},
    {"one already there", 0u, {gather_yard_point, 0}, 10u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 16777216u, 2u, 19660800u, 32899072u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_yard_def0, 0}, 1u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 768u, 256u, 512u, 0u, {{gather_yard_units, 312}, {gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 312}, {gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 312}, {gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 8}, {gather_yard_list3, 0}, {gather_yard_list3, 8}, {gather_yard_list2, 0}, {gather_yard_list2, 0}, {gather_yard_list4, 0}, {gather_yard_list4, 8}, 1u, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 4}, {-1, 939535136}, 27, 6},
    {"empty lists", 0u, {gather_yard_point, 0}, 10u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 768u, 256u, 512u, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 0}, {gather_yard_list3, 0}, {gather_yard_list3, 0}, {gather_yard_list2, 0}, {gather_yard_list2, 0}, {gather_yard_list4, 0}, {gather_yard_list4, 0}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 0}, {-1, 939535136}, 33, 0},
    {"wrapped", 0u, {gather_yard_point, 0}, 0u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 1u, 2167144448u, 2180251648u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 768u, 256u, 512u, 0u, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 4}, {gather_yard_list3, 0}, {gather_yard_list3, 4}, {gather_yard_list2, 0}, {gather_yard_list2, 0}, {gather_yard_list4, 0}, {gather_yard_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 0}, {-1, 939535136}, 33, 3},
    {"inside unit past the end", 0u, {gather_yard_point, 0}, 10u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 1u, 22282240u, 32768000u, 16777216u, 2u, 19660800u, 32768000u, 16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, {gather_yard_def0, 0}, 1u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 768u, 256u, 512u, 0u, {{gather_yard_units, 0}, {gather_yard_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {gather_yard_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {gather_yard_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 4}, {gather_yard_list3, 0}, {gather_yard_list3, 4}, {gather_yard_list2, 0}, {gather_yard_list2, 0}, {gather_yard_list4, 0}, {gather_yard_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 0}, {-1, 939535136}, 36, 0},
    {"traits both", 0u, {gather_yard_point, 0}, 10u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 0u, 2u, 19660800u, 32833536u, 0u, 3u, 19791872u, 32899072u, 16777216u, 4u, 19726336u, 32833536u, 0u, 5u, 19660800u, 32768000u, 0u, 6u, 19922944u, 32768000u, 0u, 1u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 3u, {gather_yard_def1, 0}, 1u, {gather_yard_def2, 0}, 1u, {gather_yard_def3, 0}, 129u, {gather_yard_def0, 0}, 768u, 256u, 512u, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {gather_yard_units, 312}, {gather_yard_units, 624}, {gather_yard_units, 936}, {gather_yard_units, 1248}, {gather_yard_units, 1560}}, {gather_yard_list, 0}, {gather_yard_list, 0}, {gather_yard_list3, 0}, {gather_yard_list3, 0}, {gather_yard_list2, 0}, {gather_yard_list2, 0}, {gather_yard_list4, 0}, {gather_yard_list4, 24}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 0}, {-1, 939535136}, 36, 6},
    {"activity high bits", 0u, {gather_yard_point, 0}, 10u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 0u, 2u, 19660800u, 32833536u, 0u, 3u, 19791872u, 32899072u, 16777216u, 4u, 19726336u, 32833536u, 0u, 5u, 19660800u, 32768000u, 0u, 6u, 19922944u, 32768000u, 0u, 1u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 3u, {gather_yard_def1, 0}, 1u, {gather_yard_def2, 0}, 1u, {gather_yard_def3, 0}, 129u, {gather_yard_def0, 0}, 768u, 256u, 512u, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 1560}, {gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 0}, {gather_yard_list3, 0}, {gather_yard_list3, 0}, {gather_yard_list2, 0}, {gather_yard_list2, 0}, {gather_yard_list4, 0}, {gather_yard_list4, 8}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 0}, {-1, 939535136}, 42, 6},
    {"not alive kept", 0u, {gather_yard_point, 0}, 10u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 1u, 19726336u, 32768000u, 0u, 2u, 19660800u, 32833536u, 0u, 3u, 19791872u, 32899072u, 16777216u, 4u, 19726336u, 32833536u, 0u, 5u, 19660800u, 32768000u, 0u, 6u, 19922944u, 32768000u, 0u, 1u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 3u, {gather_yard_def1, 0}, 1u, {gather_yard_def2, 0}, 1u, {gather_yard_def3, 0}, 129u, {gather_yard_def0, 0}, 768u, 256u, 512u, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 0}, {gather_yard_list3, 0}, {gather_yard_list3, 0}, {gather_yard_list2, 0}, {gather_yard_list2, 0}, {gather_yard_list4, 0}, {gather_yard_list4, 4}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 0}, {-1, 939535136}, 48, 3},
    {"random 0", 0u, {gather_yard_point, 0}, 25u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 5u, 21626880u, 32899072u, 16777216u, 3u, 19660800u, 35389440u, 16777224u, 2u, 26214400u, 32768000u, 1090519040u, 0u, 21626880u, 35389440u, 0u, 14u, 19398656u, 26214400u, 16777218u, 0u, 19398656u, 32309248u, 16781314u, 1u, {gather_yard_def2, 0}, 0u, {gather_yard_def1, 0}, 1u, {gather_yard_def0, 0}, 1u, {gather_yard_def0, 0}, 1u, {gather_yard_def0, 0}, 129u, {gather_yard_def0, 0}, 768u, 256u, 512u, 0u, {{gather_yard_units, 1560}, {gather_yard_units, 624}, {gather_yard_units, 0}, {gather_yard_units, 936}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 1248}, {gather_yard_units, 312}, {gather_yard_units, 1560}, {gather_yard_units, 1560}, {gather_yard_units, 0}, {gather_yard_units, 1560}}, {{gather_yard_units, 1248}, {gather_yard_units, 936}, {gather_yard_units, 0}, {gather_yard_units, 624}, {gather_yard_units, 624}, {-1, 0}}, {{gather_yard_units, 936}, {gather_yard_units, 936}, {gather_yard_units, 0}, {gather_yard_units, 0}, {gather_yard_units, 1248}, {gather_yard_units, 936}}, {gather_yard_list, 0}, {gather_yard_list, 16}, {gather_yard_list3, 0}, {gather_yard_list3, 20}, {gather_yard_list2, 0}, {gather_yard_list2, 24}, {gather_yard_list4, 0}, {gather_yard_list4, 24}, 5u, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 4}, {-1, 939535136}, 51, 0},
    {"random 1", 0u, {gather_yard_point, 0}, 10u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 12u, 20119552u, 32309248u, 3514539419u, 11u, 13107200u, 26214400u, 1090523136u, 14u, 26214400u, 32768000u, 1090519040u, 4u, 19726336u, 32309248u, 8u, 14u, 18677760u, 32571392u, 2u, 2u, 19070976u, 32768000u, 16777216u, 129u, {gather_yard_def2, 0}, 129u, {gather_yard_def3, 0}, 1u, {gather_yard_def1, 0}, 3u, {gather_yard_def2, 0}, 1u, {gather_yard_def3, 0}, 2u, {gather_yard_def3, 0}, 768u, 256u, 512u, 0u, {{gather_yard_units, 312}, {gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 1248}, {gather_yard_units, 1248}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 1560}, {gather_yard_units, 0}, {gather_yard_units, 1560}, {gather_yard_units, 312}, {gather_yard_units, 1560}, {gather_yard_units, 624}}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 8}, {gather_yard_list3, 0}, {gather_yard_list3, 24}, {gather_yard_list2, 0}, {gather_yard_list2, 8}, {gather_yard_list4, 0}, {gather_yard_list4, 0}, 0u, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 4}, {-1, 939535136}, 51, 0},
    {"random 2", 0u, {gather_yard_point, 0}, 5u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 9u, 20119552u, 32899072u, 1090519040u, 3u, 19857408u, 32768000u, 16781312u, 2u, 19726336u, 33030144u, 16777218u, 7u, 21626880u, 32768000u, 16777216u, 12u, 19070976u, 26214400u, 16777216u, 15u, 26214400u, 32768000u, 16777224u, 1u, {gather_yard_def1, 0}, 254u, {gather_yard_def0, 0}, 1u, {gather_yard_def0, 0}, 254u, {gather_yard_def2, 0}, 254u, {gather_yard_def3, 0}, 1u, {gather_yard_def0, 0}, 768u, 256u, 512u, 0u, {{gather_yard_units, 312}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 0}, {gather_yard_units, 312}, {gather_yard_units, 1560}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 936}, {gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 936}, {gather_yard_units, 936}, {gather_yard_units, 1248}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 4}, {gather_yard_list3, 0}, {gather_yard_list3, 8}, {gather_yard_list2, 0}, {gather_yard_list2, 12}, {gather_yard_list4, 0}, {gather_yard_list4, 12}, 0u, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 4}, {-1, 939535136}, 51, 0},
    {"random 3", 0u, {gather_yard_point, 0}, 10u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 8u, 19857408u, 26214400u, 16777216u, 1u, 19398656u, 35389440u, 2u, 10u, 19660800u, 33030144u, 0u, 7u, 26214400u, 32768000u, 16781312u, 10u, 19398656u, 26214400u, 1090519040u, 13u, 19660800u, 32309248u, 16777216u, 2u, {gather_yard_def1, 0}, 0u, {gather_yard_def3, 0}, 129u, {gather_yard_def0, 0}, 0u, {gather_yard_def0, 0}, 1u, {gather_yard_def0, 0}, 129u, {gather_yard_def3, 0}, 768u, 256u, 512u, 0u, {{gather_yard_units, 624}, {gather_yard_units, 1248}, {gather_yard_units, 624}, {gather_yard_units, 936}, {gather_yard_units, 312}, {gather_yard_units, 936}}, {{gather_yard_units, 1560}, {gather_yard_units, 312}, {gather_yard_units, 1560}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 1560}, {gather_yard_units, 1560}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {{gather_yard_units, 312}, {gather_yard_units, 936}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 24}, {gather_yard_list3, 0}, {gather_yard_list3, 8}, {gather_yard_list2, 0}, {gather_yard_list2, 12}, {gather_yard_list4, 0}, {gather_yard_list4, 8}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 0}, {-1, 939535136}, 51, 0},
    {"random 4", 0u, {gather_yard_point, 0}, 10u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 7u, 19070976u, 32899072u, 2u, 11u, 22282240u, 35389440u, 1090519040u, 15u, 26214400u, 33030144u, 16777224u, 12u, 21626880u, 33030144u, 16777224u, 13u, 19660800u, 35389440u, 16777216u, 2u, 22544384u, 30539776u, 16777224u, 1u, {gather_yard_def0, 0}, 129u, {gather_yard_def0, 0}, 254u, {gather_yard_def0, 0}, 0u, {gather_yard_def3, 0}, 254u, {gather_yard_def0, 0}, 2u, {gather_yard_def2, 0}, 768u, 256u, 512u, 0u, {{gather_yard_units, 312}, {gather_yard_units, 312}, {gather_yard_units, 312}, {gather_yard_units, 624}, {gather_yard_units, 312}, {-1, 0}}, {{gather_yard_units, 0}, {gather_yard_units, 936}, {gather_yard_units, 0}, {gather_yard_units, 1248}, {gather_yard_units, 1560}, {-1, 0}}, {{gather_yard_units, 624}, {gather_yard_units, 1560}, {gather_yard_units, 936}, {gather_yard_units, 1560}, {gather_yard_units, 936}, {gather_yard_units, 936}}, {{gather_yard_units, 312}, {gather_yard_units, 624}, {gather_yard_units, 936}, {gather_yard_units, 0}, {-1, 0}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 20}, {gather_yard_list3, 0}, {gather_yard_list3, 24}, {gather_yard_list2, 0}, {gather_yard_list2, 20}, {gather_yard_list4, 0}, {gather_yard_list4, 16}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 0}, {-1, 939535136}, 51, 3},
    {"random 5", 0u, {gather_yard_point, 0}, 100u, {gather_yard_outvec, 0}, 19660800u, 32768000u, 1u, 21168128u, 33751040u, 16777216u, 7u, 19660800u, 32571392u, 16777216u, 9u, 19660800u, 26214400u, 2u, 8u, 13107200u, 32899072u, 1073741824u, 7u, 19398656u, 35389440u, 16777218u, 3u, 19726336u, 26214400u, 16777224u, 129u, {gather_yard_def3, 0}, 1u, {gather_yard_def1, 0}, 3u, {gather_yard_def3, 0}, 129u, {gather_yard_def3, 0}, 3u, {gather_yard_def2, 0}, 1u, {gather_yard_def1, 0}, 768u, 256u, 512u, 0u, {{gather_yard_units, 1560}, {gather_yard_units, 936}, {gather_yard_units, 1560}, {gather_yard_units, 1560}, {gather_yard_units, 312}, {-1, 0}}, {{gather_yard_units, 624}, {gather_yard_units, 1248}, {gather_yard_units, 312}, {gather_yard_units, 936}, {gather_yard_units, 312}, {-1, 0}}, {{gather_yard_units, 624}, {gather_yard_units, 936}, {gather_yard_units, 0}, {gather_yard_units, 1248}, {gather_yard_units, 1560}, {-1, 0}}, {{gather_yard_units, 624}, {gather_yard_units, 0}, {gather_yard_units, 0}, {gather_yard_units, 1248}, {gather_yard_units, 312}, {-1, 0}}, {gather_yard_list, 0}, {gather_yard_list, 20}, {gather_yard_list3, 0}, {gather_yard_list3, 20}, {gather_yard_list2, 0}, {gather_yard_list2, 20}, {gather_yard_list4, 0}, {gather_yard_list4, 20}, 1u, {{gather_yard_units, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {gather_yard_store, 0}, {gather_yard_store, 4}, {-1, 939535136}, 54, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GatherYardChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr GatherYardChange gather_yard_changes[] = {
    {gather_yard_store, 1, 0x11},
    {gather_yard_store, 3, 0x38},
    {gather_yard_outvec, 8, 0x04},
    {gather_yard_store, 1, 0x11},
    {gather_yard_store, 3, 0x38},
    {gather_yard_outvec, 8, 0x04},
    {gather_yard_store, 1, 0x11},
    {gather_yard_store, 3, 0x38},
    {gather_yard_outvec, 8, 0x04},
    {gather_yard_store, 1, 0x11},
    {gather_yard_store, 3, 0x38},
    {gather_yard_outvec, 8, 0x04},
    {gather_yard_store, 1, 0x11},
    {gather_yard_store, 3, 0x38},
    {gather_yard_outvec, 8, 0x04},
    {gather_yard_store, 1, 0x11},
    {gather_yard_store, 3, 0x38},
    {gather_yard_outvec, 8, 0x04},
    {gather_yard_store, 0, 0x70},
    {gather_yard_store, 1, 0x13},
    {gather_yard_store, 3, 0x38},
    {gather_yard_store, 4, 0x38},
    {gather_yard_store, 5, 0x12},
    {gather_yard_store, 7, 0x38},
    {gather_yard_store, 9, 0x11},
    {gather_yard_store, 11, 0x38},
    {gather_yard_outvec, 8, 0x0c},
    {gather_yard_store, 4, 0x38},
    {gather_yard_store, 5, 0x12},
    {gather_yard_store, 7, 0x38},
    {gather_yard_store, 9, 0x11},
    {gather_yard_store, 11, 0x38},
    {gather_yard_outvec, 8, 0x0c},
    {gather_yard_store, 1, 0x11},
    {gather_yard_store, 3, 0x38},
    {gather_yard_outvec, 8, 0x04},
    {gather_yard_store, 1, 0x11},
    {gather_yard_store, 3, 0x38},
    {gather_yard_store, 4, 0x18},
    {gather_yard_store, 5, 0x17},
    {gather_yard_store, 7, 0x38},
    {gather_yard_outvec, 8, 0x08},
    {gather_yard_store, 0, 0x18},
    {gather_yard_store, 1, 0x17},
    {gather_yard_store, 3, 0x38},
    {gather_yard_store, 5, 0x11},
    {gather_yard_store, 7, 0x38},
    {gather_yard_outvec, 8, 0x08},
    {gather_yard_store, 1, 0x11},
    {gather_yard_store, 3, 0x38},
    {gather_yard_outvec, 8, 0x04},
    {gather_yard_store, 1, 0x11},
    {gather_yard_store, 3, 0x38},
    {gather_yard_outvec, 8, 0x04},
};
// End of reference cases rjsvgmhmyw.
// clang-format on

// clang-format off
// Reference cases, generated: set rhhnpxykrk, 27 cases. Do not edit by hand.
enum BuildTypeWeightBuffer : int8_t { build_type_weight_limits, build_type_weight_counts, build_type_weight_prios, build_type_weight_picture };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildTypeWeightRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BuildTypeWeightCase {
    const char* name{};
    uint32_t seat{};
    uint32_t type_id{};
    int16_t limits_vals[6]{};
    uint8_t counts_vals[6]{};
    int8_t prios_vals[6]{};
    BuildTypeWeightRef picture_limits_ref{};
    BuildTypeWeightRef picture_counts_ref{};
    BuildTypeWeightRef picture_prios_ref{};
    int32_t result{};
    /// Index into build_type_weight_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BuildTypeWeightCase build_type_weight_cases[] = {
    {"plain", 0u, 3u, {0, 0, 0, 15, 0, 0}, {0u, 0u, 0u, 40u, 0u, 0u}, {0, 0, 0, 50, 0, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 20, 0, 1},
    {"negative priority", 0u, 3u, {0, 0, 0, -7, 0, 0}, {0u, 0u, 0u, 40u, 0u, 0u}, {0, 0, 0, -25, 0, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, -10, 1, 1},
    {"count 200", 0u, 4u, {0, 0, 0, 0, 5, 0}, {0u, 0u, 0u, 0u, 200u, 0u}, {0, 0, 0, 0, 100, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 200, 2, 1},
    {"priority 127", 0u, 4u, {0, 0, 0, 0, 9, 0}, {0u, 0u, 0u, 0u, 255u, 0u}, {0, 0, 0, 0, 127, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 323, 3, 1},
    {"limit zero", 0u, 3u, {0, 0, 0, 15, 0, 0}, {0u, 0u, 0u, 40u, 0u, 0u}, {0, 0, 0, 50, 0, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 0, 4, 1},
    {"limit refused wide", 0u, 3u, {0, 0, 0, 15, 0, 0}, {0u, 0u, 0u, 40u, 0u, 0u}, {0, 0, 0, 50, 0, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 20, 5, 1},
    {"limit low byte only", 0u, 3u, {0, 0, 0, 15, 0, 0}, {0u, 0u, 0u, 40u, 0u, 0u}, {0, 0, 0, 50, 0, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 20, 6, 1},
    {"high half of type", 0u, 327682u, {0, 0, 300, 0, 0, 0}, {0u, 0u, 10u, 0u, 0u, 0u}, {0, 0, 10, 0, 0, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 1, 7, 1},
    {"negative limit word", 0u, 5u, {0, 0, 0, 0, 0, (-32767 - 1)}, {0u, 0u, 0u, 0u, 0u, 3u}, {0, 0, 0, 0, 0, 3}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 0, 8, 1},
    {"small product", 0u, 5u, {0, 0, 0, 0, 0, 1}, {0u, 0u, 0u, 0u, 0u, 1u}, {0, 0, 0, 0, 0, 1}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 0, 9, 1},
    {"rounds to zero", 0u, 5u, {0, 0, 0, 0, 0, 1}, {0u, 0u, 0u, 0u, 0u, 99u}, {0, 0, 0, 0, 0, -1}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 0, 10, 1},
    {"exactly one", 0u, 5u, {0, 0, 0, 0, 0, 1}, {0u, 0u, 0u, 0u, 0u, 100u}, {0, 0, 0, 0, 0, 1}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 1, 11, 1},
    {"negative toward zero", 0u, 5u, {0, 0, 0, 0, 0, 1}, {0u, 0u, 0u, 0u, 0u, 99u}, {0, 0, 0, 0, 0, -100}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, -99, 12, 1},
    {"count above 127", 0u, 2u, {0, 0, 1, 0, 0, 0}, {0u, 0u, 144u, 0u, 0u, 0u}, {0, 0, 50, 0, 0, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 72, 13, 1},
    {"limit word 0x7fff", 0u, 1u, {0, 32767, 0, 0, 0, 0}, {0u, 5u, 0u, 0u, 0u, 0u}, {0, 5, 0, 0, 0, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 0, 14, 1},
    {"just under a hundred", 0u, 2u, {0, 0, 1, 0, 0, 0}, {0u, 0u, 101u, 0u, 0u, 0u}, {0, 0, 99, 0, 0, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 99, 15, 1},
    {"just over zero", 0u, 2u, {0, 0, 1, 0, 0, 0}, {0u, 0u, 101u, 0u, 0u, 0u}, {0, 0, 1, 0, 0, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 1, 16, 1},
    {"random 0", 0u, 3u, {0, 0, 0, 1, 0, 0}, {0u, 0u, 0u, 25u, 0u, 0u}, {0, 0, 0, -20, 0, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 0, 17, 1},
    {"random 1", 0u, 1u, {0, 0, 0, 0, 0, 0}, {0u, 180u, 0u, 0u, 0u, 0u}, {0, 26, 0, 0, 0, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 46, 18, 1},
    {"random 2", 0u, 4u, {0, 0, 0, 0, 1, 0}, {0u, 0u, 0u, 0u, 85u, 0u}, {0, 0, 0, 0, -106, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, -90, 19, 1},
    {"random 3", 0u, 0u, {-1, 0, 0, 0, 0, 0}, {162u, 0u, 0u, 0u, 0u, 0u}, {116, 0, 0, 0, 0, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 187, 20, 1},
    {"random 4", 0u, 3420913667u, {0, 0, 0, -1, 0, 0}, {0u, 0u, 0u, 208u, 0u, 0u}, {0, 0, 0, -33, 0, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, -68, 21, 1},
    {"random 5", 0u, 4u, {0, 0, 0, 0, -1, 0}, {0u, 0u, 0u, 0u, 228u, 0u}, {0, 0, 0, 0, -111, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, -253, 22, 1},
    {"random 6", 0u, 5u, {0, 0, 0, 0, 0, 1}, {0u, 0u, 0u, 0u, 0u, 139u}, {0, 0, 0, 0, 0, 3}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 4, 23, 1},
    {"random 7", 0u, 0u, {0, 0, 0, 0, 0, 0}, {35u, 0u, 0u, 0u, 0u, 0u}, {-35, 0, 0, 0, 0, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, -12, 24, 1},
    {"random 8", 0u, 2u, {0, 0, 5, 0, 0, 0}, {0u, 0u, 254u, 0u, 0u, 0u}, {0, 0, -46, 0, 0, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, -116, 25, 1},
    {"random 9", 0u, 4u, {0, 0, 0, 0, -129, 0}, {0u, 0u, 0u, 0u, 11u, 0u}, {0, 0, 0, 0, 94, 0}, {build_type_weight_limits, 0}, {build_type_weight_counts, 0}, {build_type_weight_prios, 0}, 10, 26, 1},
};
enum BuildTypeWeightCalled : uint8_t { build_type_weight_calls_type_limit };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuildTypeWeightCall {
    BuildTypeWeightCalled called{};
    uint8_t argument_count{};
    BuildTypeWeightRef arguments[3]{};
    BuildTypeWeightRef result{};
};
inline constexpr BuildTypeWeightCall build_type_weight_calls[] = {
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 3}, {-1, 15}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 3}, {-1, 4294967289}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 4}, {-1, 5}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 4}, {-1, 9}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 3}, {-1, 15}}, {-1, 0}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 3}, {-1, 15}}, {-1, 256}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 3}, {-1, 15}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 327682}, {-1, 300}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 5}, {-1, 4294934528}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 5}, {-1, 1}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 5}, {-1, 1}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 5}, {-1, 1}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 5}, {-1, 1}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 2}, {-1, 1}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 1}, {-1, 32767}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 2}, {-1, 1}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 2}, {-1, 1}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 3}, {-1, 1}}, {-1, 0}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 4}, {-1, 1}}, {-1, 3527493929}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 0}, {-1, 4294967295}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 3420913667}, {-1, 4294967295}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 4}, {-1, 4294967295}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 5}, {-1, 1}}, {-1, 1}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 0}, {-1, 0}}, {-1, 2643069334}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 2}, {-1, 5}}, {-1, 2878372977}},
    {build_type_weight_calls_type_limit, 3, {{-1, 0}, {-1, 4}, {-1, 4294967167}}, {-1, 2}},
};
// End of reference cases rhhnpxykrk.
// clang-format on

// clang-format off
// Reference cases, generated: set mhnvpkpqyj, 44 cases. Do not edit by hand.
enum DrawBuildEntryBuffer : int8_t { draw_build_entry_factory, draw_build_entry_fdef, draw_build_entry_entries, draw_build_entry_defs, draw_build_entry_game, draw_build_entry_yes, draw_build_entry_sa, draw_build_entry_sb, draw_build_entry_sc, draw_build_entry_sd, draw_build_entry_se, draw_build_entry_sf, draw_build_entry_sg, draw_build_entry_sh, draw_build_entry_si, draw_build_entry_sj, draw_build_entry_sk, draw_build_entry_limits, draw_build_entry_counts, draw_build_entry_prios, draw_build_entry_picture, draw_build_entry_seedbox, draw_build_entry_no };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawBuildEntryRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DrawBuildEntryCase {
    const char* name{};
    uint32_t seat{};
    DrawBuildEntryRef factory_arg{};
    uint32_t yard_selector{};
    DrawBuildEntryRef factory_fdef{};
    int32_t fdef_count{};
    DrawBuildEntryRef fdef_entries{};
    DrawBuildEntryRef fdef_side{};
    uint16_t entries_vals[8]{};
    DrawBuildEntryRef defs_d0_yard{};
    DrawBuildEntryRef defs_d0_side{};
    DrawBuildEntryRef defs_d1_yard{};
    DrawBuildEntryRef defs_d1_side{};
    DrawBuildEntryRef defs_d2_yard{};
    DrawBuildEntryRef defs_d2_side{};
    DrawBuildEntryRef defs_d3_yard{};
    DrawBuildEntryRef defs_d3_side{};
    DrawBuildEntryRef defs_d4_yard{};
    DrawBuildEntryRef defs_d4_side{};
    DrawBuildEntryRef game_defs{};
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
    DrawBuildEntryRef picture_limits_ref{};
    DrawBuildEntryRef picture_counts_ref{};
    DrawBuildEntryRef picture_prios_ref{};
    uint32_t seedbox_state{};
    uint8_t no_mark{};
    uint16_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into draw_build_entry_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DrawBuildEntryCase draw_build_entry_cases[] = {
    {"one entry, no yard", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 1u, true, 16807u, 0, 1},
    {"one entry, yard wanted but none", 0u, {draw_build_entry_factory, 0}, 1u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 0u, false, 0, 1, 1},
    {"one entry, yard wanted", 0u, {draw_build_entry_factory, 0}, 1u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 1u, true, 16807u, 2, 1},
    {"yard bit set, plain wanted", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 0u, false, 0, 3, 1},
    {"null yard byte, plain wanted", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, {draw_build_entry_sa, 0}, {-1, 0}, {draw_build_entry_sa, 0}, {-1, 0}, {draw_build_entry_sa, 0}, {-1, 0}, {draw_build_entry_sa, 0}, {-1, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 1u, true, 16807u, 4, 1},
    {"null yard byte, yard wanted", 0u, {draw_build_entry_factory, 0}, 1u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, {draw_build_entry_sa, 0}, {-1, 0}, {draw_build_entry_sa, 0}, {-1, 0}, {draw_build_entry_sa, 0}, {-1, 0}, {draw_build_entry_sa, 0}, {-1, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 0u, false, 0, 5, 1},
    {"selector high bits", 0u, {draw_build_entry_factory, 0}, 256u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 1u, true, 16807u, 6, 1},
    {"three entries, state 1", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 3, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 2u, 3u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 20u, 30u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 2u, true, 1622650073u, 7, 3},
    {"three entries, state 2", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 3, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 2u, 3u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 20u, 30u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 2u, 127u, 3u, true, 1097816499u, 10, 3},
    {"three entries, state 3", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 3, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 2u, 3u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 20u, 30u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 3u, 127u, 1u, true, 572982925u, 13, 3},
    {"three entries, state 4", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 3, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 2u, 3u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 20u, 30u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 4u, 127u, 3u, true, 48149351u, 16, 3},
    {"three entries, state 5", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 3, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 2u, 3u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 20u, 30u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 5u, 127u, 3u, true, 1670799424u, 19, 3},
    {"three entries, state 6", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 3, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 2u, 3u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 20u, 30u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 6u, 127u, 2u, true, 1145965850u, 22, 3},
    {"three entries, state 7", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 3, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 2u, 3u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 20u, 30u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 7u, 127u, 3u, true, 621132276u, 25, 3},
    {"three entries, state 8", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 3, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 2u, 3u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 20u, 30u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 8u, 127u, 1u, true, 96298702u, 28, 3},
    {"three entries, state 9", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 3, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 2u, 3u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 20u, 30u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 9u, 127u, 1u, true, 1718948775u, 31, 3},
    {"three entries, state 10", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 3, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 2u, 3u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 20u, 30u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 10u, 127u, 3u, true, 1194115201u, 34, 3},
    {"three entries, state 11", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 3, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 2u, 3u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 20u, 30u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 11u, 127u, 2u, true, 669281627u, 37, 3},
    {"three entries, state 12", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 3, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 2u, 3u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 20u, 30u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 12u, 127u, 3u, true, 144448053u, 40, 3},
    {"the second entry wins on a low draw", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 2, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 2u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 1u, 1u, 1u, 1u}, {0, 100, 100, 100, 100}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 16807u, 127u, 1u, true, 282475249u, 43, 2},
    {"weight not positive skipped", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 3, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 2u, 3u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, -50, 0, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 5u, 127u, 3u, true, 84035u, 45, 3},
    {"limit refuses one", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 3, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 2u, 3u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 5u, 127u, 1u, true, 1412376245u, 48, 3},
    {"other side", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sc, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 0u, true, 16807u, 51, 1},
    {"other side", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sc, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 0u, true, 16807u, 52, 1},
    {"side differs in second byte", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sd, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 0u, true, 16807u, 53, 1},
    {"side differs in third byte", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_se, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 0u, true, 16807u, 54, 1},
    {"side differs in first byte only", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sf, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 0u, true, 16807u, 55, 1},
    {"side shorter than factory", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_sb, 0}, {2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sf, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 0u, true, 16807u, 56, 1},
    {"same side", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_sb, 0}, {2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sb, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 2u, true, 16807u, 57, 1},
    {"side starts with byte one, same", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_sh, 0}, {2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sh, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 2u, true, 16807u, 58, 1},
    {"side starts with byte one, second byte differs", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_sh, 0}, {2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_si, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 0u, true, 16807u, 59, 1},
    {"same side of three bytes", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_se, 0}, {2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_se, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 2u, true, 16807u, 60, 1},
    {"side with a byte one in the second place, same", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_sj, 0}, {2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sj, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 2u, true, 16807u, 61, 1},
    {"side with a byte one in the second place, third differs", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_sj, 0}, {2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sk, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 10u, 10u, 10u, 10u}, {0, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 0u, true, 16807u, 62, 1},
    {"no entries", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 0, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 5u, 5u, 5u, 5u}, {0, 40, 40, 40, 40}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 0u, false, 0, 63, 0},
    {"entry zero", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 1, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {10u, 10u, 10u, 10u, 10u}, {50, 50, 50, 50, 50}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 0u, true, 16807u, 63, 1},
    {"weights all zero", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 2, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 2u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 0u, 0u, 0u, 0u}, {0, 0, 0, 0, 0}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 0u, false, 0, 64, 2},
    {"draw equals weight", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 2, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 2u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {0u, 100u, 100u, 0u, 0u}, {0, 1, 1, 0, 0}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1u, 127u, 1u, true, 16807u, 66, 2},
    {"random 0", 0u, {draw_build_entry_factory, 0}, 1u, {draw_build_entry_fdef, 0}, 3, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 4u, 1u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_yes, 0}, {draw_build_entry_sb, 0}, {-1, 0}, {draw_build_entry_sc, 0}, {-1, 0}, {draw_build_entry_sc, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sb, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {64u, 242u, 22u, 22u, 76u}, {-105, 127, 21, -73, -122}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 518587111u, 127u, 0u, false, 0, 68, 3},
    {"random 1", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 5, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 4u, 1u, 2u, 4u, 0u, 0u, 0u}, {draw_build_entry_yes, 0}, {draw_build_entry_sb, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sb, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sb, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sc, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {216u, 88u, 8u, 39u, 6u}, {115, -15, 2, -84, -54}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 936111150u, 127u, 0u, false, 0, 71, 5},
    {"random 2", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 3, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {3u, 3u, 1u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, {draw_build_entry_sc, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sc, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sb, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {55u, 68u, 113u, 148u, 232u}, {-38, 117, -6, 96, 6}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 267079991u, 127u, 0u, false, 0, 76, 3},
    {"random 3", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 3, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {1u, 1u, 4u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, {draw_build_entry_sb, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sc, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sb, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {62u, 175u, 51u, 0u, 188u}, {52, -67, -118, 104, 41}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 957034624u, 127u, 0u, false, 0, 79, 3},
    {"random 4", 0u, {draw_build_entry_factory, 0}, 1u, {draw_build_entry_fdef, 0}, 2, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {4u, 2u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, {draw_build_entry_sc, 0}, {draw_build_entry_no, 0}, {draw_build_entry_sb, 0}, {-1, 0}, {draw_build_entry_sc, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sc, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sb, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {22u, 25u, 0u, 44u, 55u}, {-79, 70, 36, -84, 120}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 533273742u, 127u, 4u, true, 1282522863u, 82, 2},
    {"random 5", 0u, {draw_build_entry_factory, 0}, 0u, {draw_build_entry_fdef, 0}, 3, {draw_build_entry_entries, 0}, {draw_build_entry_sa, 0}, {3u, 1u, 1u, 0u, 0u, 0u, 0u, 0u}, {draw_build_entry_yes, 0}, {draw_build_entry_sc, 0}, {-1, 0}, {draw_build_entry_sa, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sa, 0}, {-1, 0}, {draw_build_entry_sc, 0}, {draw_build_entry_yes, 0}, {draw_build_entry_sb, 0}, {draw_build_entry_defs, 0}, 128u, 65u, 82u, 0u, 0u, 65u, 82u, 0u, 0u, 86u, 82u, 0u, 0u, 65u, 88u, 0u, 0u, 65u, 82u, 81u, 0u, 65u, 0u, 0u, 0u, 65u, 82u, 0u, 0u, 1u, 65u, 0u, 0u, 1u, 66u, 0u, 0u, 65u, 1u, 81u, 0u, 65u, 1u, 82u, 0u, {0, 1, 1, 1, 1}, {56u, 71u, 49u, 145u, 105u}, {-3, 5, -55, -110, -43}, {draw_build_entry_limits, 0}, {draw_build_entry_counts, 0}, {draw_build_entry_prios, 0}, 1933123985u, 127u, 1u, true, 415330374u, 84, 3},
};
enum DrawBuildEntryCalled : uint8_t { draw_build_entry_calls_type_limit };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawBuildEntryCall {
    DrawBuildEntryCalled called{};
    uint8_t argument_count{};
    DrawBuildEntryRef arguments[3]{};
    DrawBuildEntryRef result{};
};
inline constexpr DrawBuildEntryCall draw_build_entry_calls[] = {
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262915}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262915}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262915}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262915}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262915}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262915}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262915}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262915}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262915}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262915}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262915}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262915}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262915}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 0}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262915}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262912}, {-1, 0}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262916}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262916}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262916}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262915}, {-1, 1}}, {-1, 0}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262915}, {-1, 1}}, {-1, 0}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262916}, {-1, 1}}, {-1, 0}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262916}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262914}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262915}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
    {draw_build_entry_calls_type_limit, 3, {{-1, 0}, {-1, 1364262913}, {-1, 1}}, {-1, 1}},
};
// End of reference cases mhnvpkpqyj.
// clang-format on

// clang-format off
// Reference cases, generated: set wkjktjhyjv, 15 cases. Do not edit by hand.
enum CopyPictureAnchorMirroredBuffer : int8_t { copy_picture_anchor_mirrored_out, copy_picture_anchor_mirrored_game, copy_picture_anchor_mirrored_picture };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CopyPictureAnchorMirroredRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CopyPictureAnchorMirroredCase {
    const char* name{};
    uint32_t seat{};
    uint32_t ignored{};
    CopyPictureAnchorMirroredRef out_arg{};
    uint32_t game_width{};
    uint32_t picture_ax{};
    uint32_t picture_ay{};
    uint32_t picture_az{};
    /// Index into copy_picture_anchor_mirrored_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr CopyPictureAnchorMirroredCase copy_picture_anchor_mirrored_cases[] = {
    {"width 0x0", 0u, 4660u, {copy_picture_anchor_mirrored_out, 0}, 0u, 1924031766u, 3158990782u, 0u, 0, 12},
    {"width 0x1", 0u, 4660u, {copy_picture_anchor_mirrored_out, 0}, 1u, 0u, 3742362991u, 0u, 12, 12},
    {"width 0x3", 0u, 4660u, {copy_picture_anchor_mirrored_out, 0}, 3u, 2535431982u, 698045087u, 4294901760u, 24, 12},
    {"width 0x200", 0u, 4660u, {copy_picture_anchor_mirrored_out, 0}, 512u, 1148104648u, 3021596628u, 327542468u, 36, 11},
    {"width 0x1000", 0u, 4660u, {copy_picture_anchor_mirrored_out, 0}, 4096u, 0u, 1865634373u, 0u, 47, 12},
    {"width 0xffff", 0u, 4660u, {copy_picture_anchor_mirrored_out, 0}, 65535u, 2526139117u, 1627491535u, 4294901760u, 59, 12},
    {"width 0x10000", 0u, 4660u, {copy_picture_anchor_mirrored_out, 0}, 65536u, 131072u, 1632231207u, 0u, 71, 12},
    {"width 0x8000", 0u, 4660u, {copy_picture_anchor_mirrored_out, 0}, 32768u, 0u, 3980376324u, 160848594u, 83, 12},
    {"width 0xffff8000", 0u, 4660u, {copy_picture_anchor_mirrored_out, 0}, 4294934528u, 0u, 4091455734u, 2194529800u, 95, 12},
    {"random 0", 0u, 3090441227u, {copy_picture_anchor_mirrored_out, 0}, 14087u, 3830586303u, 1097656802u, 205188367u, 107, 12},
    {"random 1", 0u, 2108457876u, {copy_picture_anchor_mirrored_out, 0}, 114186u, 497408411u, 3160557596u, 3803759289u, 119, 12},
    {"random 2", 0u, 261571607u, {copy_picture_anchor_mirrored_out, 0}, 61632u, 3964152491u, 2605303244u, 1807338923u, 131, 12},
    {"random 3", 0u, 3610752607u, {copy_picture_anchor_mirrored_out, 0}, 109541u, 2782438470u, 4087334995u, 3799681079u, 143, 12},
    {"random 4", 0u, 429478801u, {copy_picture_anchor_mirrored_out, 0}, 17024u, 2361052334u, 1211473014u, 3922589340u, 155, 12},
    {"random 5", 0u, 2356321084u, {copy_picture_anchor_mirrored_out, 0}, 74576u, 2013696615u, 921433560u, 2166126834u, 167, 12},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CopyPictureAnchorMirroredChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CopyPictureAnchorMirroredChange copy_picture_anchor_mirrored_changes[] = {
    {copy_picture_anchor_mirrored_out, 0, 0xea},
    {copy_picture_anchor_mirrored_out, 1, 0x9a},
    {copy_picture_anchor_mirrored_out, 2, 0x51},
    {copy_picture_anchor_mirrored_out, 3, 0x8d},
    {copy_picture_anchor_mirrored_out, 4, 0x00},
    {copy_picture_anchor_mirrored_out, 5, 0x00},
    {copy_picture_anchor_mirrored_out, 6, 0x00},
    {copy_picture_anchor_mirrored_out, 7, 0x00},
    {copy_picture_anchor_mirrored_out, 8, 0x00},
    {copy_picture_anchor_mirrored_out, 9, 0x00},
    {copy_picture_anchor_mirrored_out, 10, 0x00},
    {copy_picture_anchor_mirrored_out, 11, 0x00},
    {copy_picture_anchor_mirrored_out, 0, 0x00},
    {copy_picture_anchor_mirrored_out, 1, 0x00},
    {copy_picture_anchor_mirrored_out, 2, 0x01},
    {copy_picture_anchor_mirrored_out, 3, 0x00},
    {copy_picture_anchor_mirrored_out, 4, 0x00},
    {copy_picture_anchor_mirrored_out, 5, 0x00},
    {copy_picture_anchor_mirrored_out, 6, 0x00},
    {copy_picture_anchor_mirrored_out, 7, 0x00},
    {copy_picture_anchor_mirrored_out, 8, 0x00},
    {copy_picture_anchor_mirrored_out, 9, 0x00},
    {copy_picture_anchor_mirrored_out, 10, 0x01},
    {copy_picture_anchor_mirrored_out, 11, 0x00},
    {copy_picture_anchor_mirrored_out, 0, 0xd2},
    {copy_picture_anchor_mirrored_out, 1, 0x60},
    {copy_picture_anchor_mirrored_out, 2, 0xe3},
    {copy_picture_anchor_mirrored_out, 3, 0x68},
    {copy_picture_anchor_mirrored_out, 4, 0x00},
    {copy_picture_anchor_mirrored_out, 5, 0x00},
    {copy_picture_anchor_mirrored_out, 6, 0x00},
    {copy_picture_anchor_mirrored_out, 7, 0x00},
    {copy_picture_anchor_mirrored_out, 8, 0x00},
    {copy_picture_anchor_mirrored_out, 9, 0x00},
    {copy_picture_anchor_mirrored_out, 10, 0x04},
    {copy_picture_anchor_mirrored_out, 11, 0x00},
    {copy_picture_anchor_mirrored_out, 0, 0x38},
    {copy_picture_anchor_mirrored_out, 1, 0x50},
    {copy_picture_anchor_mirrored_out, 2, 0x91},
    {copy_picture_anchor_mirrored_out, 3, 0xbd},
    {copy_picture_anchor_mirrored_out, 4, 0x00},
    {copy_picture_anchor_mirrored_out, 5, 0x00},
    {copy_picture_anchor_mirrored_out, 6, 0x00},
    {copy_picture_anchor_mirrored_out, 7, 0x00},
    {copy_picture_anchor_mirrored_out, 8, 0x3c},
    {copy_picture_anchor_mirrored_out, 9, 0x19},
    {copy_picture_anchor_mirrored_out, 10, 0x7a},
    {copy_picture_anchor_mirrored_out, 0, 0x00},
    {copy_picture_anchor_mirrored_out, 1, 0x00},
    {copy_picture_anchor_mirrored_out, 2, 0x00},
    {copy_picture_anchor_mirrored_out, 3, 0x10},
    {copy_picture_anchor_mirrored_out, 4, 0x00},
    {copy_picture_anchor_mirrored_out, 5, 0x00},
    {copy_picture_anchor_mirrored_out, 6, 0x00},
    {copy_picture_anchor_mirrored_out, 7, 0x00},
    {copy_picture_anchor_mirrored_out, 8, 0x00},
    {copy_picture_anchor_mirrored_out, 9, 0x00},
    {copy_picture_anchor_mirrored_out, 10, 0x00},
    {copy_picture_anchor_mirrored_out, 11, 0x10},
    {copy_picture_anchor_mirrored_out, 0, 0x13},
    {copy_picture_anchor_mirrored_out, 1, 0x2d},
    {copy_picture_anchor_mirrored_out, 2, 0x6d},
    {copy_picture_anchor_mirrored_out, 3, 0x69},
    {copy_picture_anchor_mirrored_out, 4, 0x00},
    {copy_picture_anchor_mirrored_out, 5, 0x00},
    {copy_picture_anchor_mirrored_out, 6, 0x00},
    {copy_picture_anchor_mirrored_out, 7, 0x00},
    {copy_picture_anchor_mirrored_out, 8, 0x00},
    {copy_picture_anchor_mirrored_out, 9, 0x00},
    {copy_picture_anchor_mirrored_out, 10, 0x00},
    {copy_picture_anchor_mirrored_out, 11, 0x00},
    {copy_picture_anchor_mirrored_out, 0, 0x00},
    {copy_picture_anchor_mirrored_out, 1, 0x00},
    {copy_picture_anchor_mirrored_out, 2, 0xfe},
    {copy_picture_anchor_mirrored_out, 3, 0xff},
    {copy_picture_anchor_mirrored_out, 4, 0x00},
    {copy_picture_anchor_mirrored_out, 5, 0x00},
    {copy_picture_anchor_mirrored_out, 6, 0x00},
    {copy_picture_anchor_mirrored_out, 7, 0x00},
    {copy_picture_anchor_mirrored_out, 8, 0x00},
    {copy_picture_anchor_mirrored_out, 9, 0x00},
    {copy_picture_anchor_mirrored_out, 10, 0x00},
    {copy_picture_anchor_mirrored_out, 11, 0x00},
    {copy_picture_anchor_mirrored_out, 0, 0x00},
    {copy_picture_anchor_mirrored_out, 1, 0x00},
    {copy_picture_anchor_mirrored_out, 2, 0x00},
    {copy_picture_anchor_mirrored_out, 3, 0x80},
    {copy_picture_anchor_mirrored_out, 4, 0x00},
    {copy_picture_anchor_mirrored_out, 5, 0x00},
    {copy_picture_anchor_mirrored_out, 6, 0x00},
    {copy_picture_anchor_mirrored_out, 7, 0x00},
    {copy_picture_anchor_mirrored_out, 8, 0x2e},
    {copy_picture_anchor_mirrored_out, 9, 0xa5},
    {copy_picture_anchor_mirrored_out, 10, 0x69},
    {copy_picture_anchor_mirrored_out, 11, 0x76},
    {copy_picture_anchor_mirrored_out, 0, 0x00},
    {copy_picture_anchor_mirrored_out, 1, 0x00},
    {copy_picture_anchor_mirrored_out, 2, 0x00},
    {copy_picture_anchor_mirrored_out, 3, 0x80},
    {copy_picture_anchor_mirrored_out, 4, 0x00},
    {copy_picture_anchor_mirrored_out, 5, 0x00},
    {copy_picture_anchor_mirrored_out, 6, 0x00},
    {copy_picture_anchor_mirrored_out, 7, 0x00},
    {copy_picture_anchor_mirrored_out, 8, 0xf8},
    {copy_picture_anchor_mirrored_out, 9, 0x21},
    {copy_picture_anchor_mirrored_out, 10, 0x32},
    {copy_picture_anchor_mirrored_out, 11, 0xfd},
    {copy_picture_anchor_mirrored_out, 0, 0x41},
    {copy_picture_anchor_mirrored_out, 1, 0xe4},
    {copy_picture_anchor_mirrored_out, 2, 0xb4},
    {copy_picture_anchor_mirrored_out, 3, 0x52},
    {copy_picture_anchor_mirrored_out, 4, 0x00},
    {copy_picture_anchor_mirrored_out, 5, 0x00},
    {copy_picture_anchor_mirrored_out, 6, 0x00},
    {copy_picture_anchor_mirrored_out, 7, 0x00},
    {copy_picture_anchor_mirrored_out, 8, 0xf1},
    {copy_picture_anchor_mirrored_out, 9, 0x12},
    {copy_picture_anchor_mirrored_out, 10, 0xcc},
    {copy_picture_anchor_mirrored_out, 11, 0x2a},
    {copy_picture_anchor_mirrored_out, 0, 0x65},
    {copy_picture_anchor_mirrored_out, 1, 0x26},
    {copy_picture_anchor_mirrored_out, 2, 0x64},
    {copy_picture_anchor_mirrored_out, 3, 0xa0},
    {copy_picture_anchor_mirrored_out, 4, 0x00},
    {copy_picture_anchor_mirrored_out, 5, 0x00},
    {copy_picture_anchor_mirrored_out, 6, 0x00},
    {copy_picture_anchor_mirrored_out, 7, 0x00},
    {copy_picture_anchor_mirrored_out, 8, 0x47},
    {copy_picture_anchor_mirrored_out, 9, 0x3d},
    {copy_picture_anchor_mirrored_out, 10, 0x51},
    {copy_picture_anchor_mirrored_out, 11, 0xdb},
    {copy_picture_anchor_mirrored_out, 0, 0x55},
    {copy_picture_anchor_mirrored_out, 1, 0xd5},
    {copy_picture_anchor_mirrored_out, 2, 0x77},
    {copy_picture_anchor_mirrored_out, 3, 0x04},
    {copy_picture_anchor_mirrored_out, 4, 0x00},
    {copy_picture_anchor_mirrored_out, 5, 0x00},
    {copy_picture_anchor_mirrored_out, 6, 0x00},
    {copy_picture_anchor_mirrored_out, 7, 0x00},
    {copy_picture_anchor_mirrored_out, 8, 0x55},
    {copy_picture_anchor_mirrored_out, 9, 0x32},
    {copy_picture_anchor_mirrored_out, 10, 0x06},
    {copy_picture_anchor_mirrored_out, 11, 0x85},
    {copy_picture_anchor_mirrored_out, 0, 0xba},
    {copy_picture_anchor_mirrored_out, 1, 0x5b},
    {copy_picture_anchor_mirrored_out, 2, 0x0c},
    {copy_picture_anchor_mirrored_out, 3, 0x06},
    {copy_picture_anchor_mirrored_out, 4, 0x00},
    {copy_picture_anchor_mirrored_out, 5, 0x00},
    {copy_picture_anchor_mirrored_out, 6, 0x00},
    {copy_picture_anchor_mirrored_out, 7, 0x00},
    {copy_picture_anchor_mirrored_out, 8, 0xc9},
    {copy_picture_anchor_mirrored_out, 9, 0x77},
    {copy_picture_anchor_mirrored_out, 10, 0x6a},
    {copy_picture_anchor_mirrored_out, 11, 0xc9},
    {copy_picture_anchor_mirrored_out, 0, 0x52},
    {copy_picture_anchor_mirrored_out, 1, 0x33},
    {copy_picture_anchor_mirrored_out, 2, 0xc5},
    {copy_picture_anchor_mirrored_out, 3, 0xb5},
    {copy_picture_anchor_mirrored_out, 4, 0x00},
    {copy_picture_anchor_mirrored_out, 5, 0x00},
    {copy_picture_anchor_mirrored_out, 6, 0x00},
    {copy_picture_anchor_mirrored_out, 7, 0x00},
    {copy_picture_anchor_mirrored_out, 8, 0x64},
    {copy_picture_anchor_mirrored_out, 9, 0x09},
    {copy_picture_anchor_mirrored_out, 10, 0xb2},
    {copy_picture_anchor_mirrored_out, 11, 0x58},
    {copy_picture_anchor_mirrored_out, 0, 0x99},
    {copy_picture_anchor_mirrored_out, 1, 0x6d},
    {copy_picture_anchor_mirrored_out, 2, 0x49},
    {copy_picture_anchor_mirrored_out, 3, 0xab},
    {copy_picture_anchor_mirrored_out, 4, 0x00},
    {copy_picture_anchor_mirrored_out, 5, 0x00},
    {copy_picture_anchor_mirrored_out, 6, 0x00},
    {copy_picture_anchor_mirrored_out, 7, 0x00},
    {copy_picture_anchor_mirrored_out, 8, 0x0e},
    {copy_picture_anchor_mirrored_out, 9, 0x87},
    {copy_picture_anchor_mirrored_out, 10, 0x33},
    {copy_picture_anchor_mirrored_out, 11, 0xa2},
};
// End of reference cases wkjktjhyjv.
// clang-format on

// clang-format off
// Reference cases, generated: set wkjyttwzqm, 3 cases. Do not edit by hand.
enum CopyPictureAnchorBuffer : int8_t { copy_picture_anchor_out, copy_picture_anchor_picture };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CopyPictureAnchorRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CopyPictureAnchorCase {
    const char* name{};
    uint32_t seat{};
    CopyPictureAnchorRef out_arg{};
    uint32_t picture_ax{};
    uint32_t picture_ay{};
    uint32_t picture_az{};
    /// Index into copy_picture_anchor_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr CopyPictureAnchorCase copy_picture_anchor_cases[] = {
    {"distinct words", 0u, {copy_picture_anchor_out, 0}, 286331153u, 572662306u, 858993459u, 0, 12},
    {"negative", 0u, {copy_picture_anchor_out, 0}, 4294967295u, 2147483648u, 1u, 12, 12},
    {"zero", 0u, {copy_picture_anchor_out, 0}, 0u, 0u, 0u, 24, 12},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CopyPictureAnchorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CopyPictureAnchorChange copy_picture_anchor_changes[] = {
    {copy_picture_anchor_out, 0, 0x11},
    {copy_picture_anchor_out, 1, 0x11},
    {copy_picture_anchor_out, 2, 0x11},
    {copy_picture_anchor_out, 3, 0x11},
    {copy_picture_anchor_out, 4, 0x22},
    {copy_picture_anchor_out, 5, 0x22},
    {copy_picture_anchor_out, 6, 0x22},
    {copy_picture_anchor_out, 7, 0x22},
    {copy_picture_anchor_out, 8, 0x33},
    {copy_picture_anchor_out, 9, 0x33},
    {copy_picture_anchor_out, 10, 0x33},
    {copy_picture_anchor_out, 11, 0x33},
    {copy_picture_anchor_out, 0, 0xff},
    {copy_picture_anchor_out, 1, 0xff},
    {copy_picture_anchor_out, 2, 0xff},
    {copy_picture_anchor_out, 3, 0xff},
    {copy_picture_anchor_out, 4, 0x00},
    {copy_picture_anchor_out, 5, 0x00},
    {copy_picture_anchor_out, 6, 0x00},
    {copy_picture_anchor_out, 7, 0x80},
    {copy_picture_anchor_out, 8, 0x01},
    {copy_picture_anchor_out, 9, 0x00},
    {copy_picture_anchor_out, 10, 0x00},
    {copy_picture_anchor_out, 11, 0x00},
    {copy_picture_anchor_out, 0, 0x00},
    {copy_picture_anchor_out, 1, 0x00},
    {copy_picture_anchor_out, 2, 0x00},
    {copy_picture_anchor_out, 3, 0x00},
    {copy_picture_anchor_out, 4, 0x00},
    {copy_picture_anchor_out, 5, 0x00},
    {copy_picture_anchor_out, 6, 0x00},
    {copy_picture_anchor_out, 7, 0x00},
    {copy_picture_anchor_out, 8, 0x00},
    {copy_picture_anchor_out, 9, 0x00},
    {copy_picture_anchor_out, 10, 0x00},
    {copy_picture_anchor_out, 11, 0x00},
};
// End of reference cases wkjyttwzqm.
// clang-format on

// clang-format off
// Reference cases, generated: set vqqvzqnmxk, 3 cases. Do not edit by hand.
enum ReadPictureBuildDwordBuffer : int8_t { read_picture_build_dword_picture };
struct ReadPictureBuildDwordCase {
    const char* name{};
    uint32_t seat{};
    uint32_t picture_v{};
    int32_t result{};
};
inline constexpr ReadPictureBuildDwordCase read_picture_build_dword_cases[] = {
    {"value", 0u, 305419896u, 305419896},
    {"negative", 0u, 4294967288u, -8},
    {"neighbours differ", 0u, 7u, 7},
};
// End of reference cases vqqvzqnmxk.
// clang-format on

// clang-format off
// Reference cases, generated: set zjsswjtjgv, 3 cases. Do not edit by hand.
enum ReadPictureStoredDwordBuffer : int8_t { read_picture_stored_dword_picture };
struct ReadPictureStoredDwordCase {
    const char* name{};
    uint32_t seat{};
    uint32_t picture_v{};
    int32_t result{};
};
inline constexpr ReadPictureStoredDwordCase read_picture_stored_dword_cases[] = {
    {"value", 0u, 305419896u, 305419896},
    {"negative", 0u, 4294967288u, -8},
    {"neighbours differ", 0u, 7u, 7},
};
// End of reference cases zjsswjtjgv.
// clang-format on

// clang-format off
// Reference cases, generated: set jmpgggjwrv, 3 cases. Do not edit by hand.
enum ReadPictureSecondListFlagBuffer : int8_t { read_picture_second_list_flag_picture };
struct ReadPictureSecondListFlagCase {
    const char* name{};
    uint32_t seat{};
    uint32_t picture_v{};
    int32_t result{};
};
inline constexpr ReadPictureSecondListFlagCase read_picture_second_list_flag_cases[] = {
    {"value", 0u, 305419896u, 305419896},
    {"negative", 0u, 4294967288u, -8},
    {"neighbours differ", 0u, 7u, 7},
};
// End of reference cases jmpgggjwrv.
// clang-format on

// clang-format off
// Reference cases, generated: set mypntmsmww, 14 cases. Do not edit by hand.
enum SnapBuildCellBuffer : int8_t { snap_build_cell_def, snap_build_cell_yardmap, snap_build_cell_picture, snap_build_cell_written, snap_build_cell_out };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SnapBuildCellRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SnapBuildCellCase {
    const char* name{};
    uint32_t seat{};
    uint32_t packed{};
    uint32_t cell{};
    SnapBuildCellRef definition{};
    SnapBuildCellRef out_arg{};
    int16_t def_footprint_x{};
    int16_t def_footprint_z{};
    SnapBuildCellRef def_yard{};
    uint8_t yardmap_mark{};
    uint32_t written_cell{};
    /// Index into snap_build_cell_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into snap_build_cell_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SnapBuildCellCase snap_build_cell_cases[] = {
    {"no yard", 0u, 458755u, 327682u, {snap_build_cell_def, 0}, {snap_build_cell_out, 0}, 3, 9, {-1, 0}, 0u, 720909u, 0, 8, 0, 1},
    {"yard bit set", 0u, 458755u, 327682u, {snap_build_cell_def, 0}, {snap_build_cell_out, 0}, 3, 9, {snap_build_cell_yardmap, 0}, 128u, 720909u, 8, 8, 1, 1},
    {"yard byte without the bit", 0u, 4294901760u, 327682u, {snap_build_cell_def, 0}, {snap_build_cell_out, 0}, -2, -5, {snap_build_cell_yardmap, 0}, 127u, 720909u, 16, 8, 2, 1},
    {"yard byte with other bits", 0u, 458755u, 327682u, {snap_build_cell_def, 0}, {snap_build_cell_out, 0}, 3, 9, {snap_build_cell_yardmap, 0}, 255u, 720909u, 24, 8, 3, 1},
    {"refused", 0u, 458755u, 327682u, {snap_build_cell_def, 0}, {snap_build_cell_out, 0}, 3, 9, {-1, 0}, 0u, 720909u, 32, 0, 4, 1},
    {"refused with the low byte clear", 0u, 458755u, 327682u, {snap_build_cell_def, 0}, {snap_build_cell_out, 0}, 3, 9, {snap_build_cell_yardmap, 0}, 128u, 720909u, 32, 0, 5, 1},
    {"accepted with a high byte", 0u, 458755u, 327682u, {snap_build_cell_def, 0}, {snap_build_cell_out, 0}, 3, 9, {-1, 0}, 0u, 720909u, 32, 8, 6, 1},
    {"negative cell words", 0u, 458755u, 327682u, {snap_build_cell_def, 0}, {snap_build_cell_out, 0}, 1, 2, {-1, 0}, 0u, 4294836219u, 40, 8, 7, 1},
    {"negative footprint", 0u, 458755u, 327682u, {snap_build_cell_def, 0}, {snap_build_cell_out, 0}, -7, -9, {-1, 0}, 0u, 131075u, 48, 8, 8, 1},
    {"packed word does not matter", 0u, 2147450879u, 327682u, {snap_build_cell_def, 0}, {snap_build_cell_out, 0}, 3, 9, {-1, 0}, 0u, 720909u, 56, 8, 9, 1},
    {"cell words wide", 0u, 458755u, 327682u, {snap_build_cell_def, 0}, {snap_build_cell_out, 0}, 300, -300, {-1, 0}, 0u, 2147450880u, 64, 8, 10, 1},
    {"shift wraps", 0u, 458755u, 327682u, {snap_build_cell_def, 0}, {snap_build_cell_out, 0}, 32767, 32766, {-1, 0}, 0u, 1073758208u, 72, 8, 11, 1},
    {"zero cell", 0u, 458755u, 327682u, {snap_build_cell_def, 0}, {snap_build_cell_out, 0}, 0, 0, {-1, 0}, 0u, 0u, 80, 8, 12, 1},
    {"out stays when refused on yard path", 0u, 458755u, 327682u, {snap_build_cell_def, 0}, {snap_build_cell_out, 0}, 3, 9, {snap_build_cell_yardmap, 0}, 128u, 720909u, 88, 0, 13, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SnapBuildCellChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SnapBuildCellChange snap_build_cell_changes[] = {
    {snap_build_cell_out, 0, 0x00},
    {snap_build_cell_out, 1, 0x00},
    {snap_build_cell_out, 2, 0xe8},
    {snap_build_cell_out, 3, 0x00},
    {snap_build_cell_out, 8, 0x00},
    {snap_build_cell_out, 9, 0x00},
    {snap_build_cell_out, 10, 0xf8},
    {snap_build_cell_out, 11, 0x00},
    {snap_build_cell_out, 0, 0x00},
    {snap_build_cell_out, 1, 0x00},
    {snap_build_cell_out, 2, 0xe8},
    {snap_build_cell_out, 3, 0x00},
    {snap_build_cell_out, 8, 0x00},
    {snap_build_cell_out, 9, 0x00},
    {snap_build_cell_out, 10, 0xf8},
    {snap_build_cell_out, 11, 0x00},
    {snap_build_cell_out, 0, 0x00},
    {snap_build_cell_out, 1, 0x00},
    {snap_build_cell_out, 2, 0xc0},
    {snap_build_cell_out, 3, 0x00},
    {snap_build_cell_out, 8, 0x00},
    {snap_build_cell_out, 9, 0x00},
    {snap_build_cell_out, 10, 0x88},
    {snap_build_cell_out, 11, 0x00},
    {snap_build_cell_out, 0, 0x00},
    {snap_build_cell_out, 1, 0x00},
    {snap_build_cell_out, 2, 0xe8},
    {snap_build_cell_out, 3, 0x00},
    {snap_build_cell_out, 8, 0x00},
    {snap_build_cell_out, 9, 0x00},
    {snap_build_cell_out, 10, 0xf8},
    {snap_build_cell_out, 11, 0x00},
    {snap_build_cell_out, 0, 0x00},
    {snap_build_cell_out, 1, 0x00},
    {snap_build_cell_out, 2, 0xe8},
    {snap_build_cell_out, 3, 0x00},
    {snap_build_cell_out, 8, 0x00},
    {snap_build_cell_out, 9, 0x00},
    {snap_build_cell_out, 10, 0xf8},
    {snap_build_cell_out, 11, 0x00},
    {snap_build_cell_out, 0, 0x00},
    {snap_build_cell_out, 1, 0x00},
    {snap_build_cell_out, 2, 0xb8},
    {snap_build_cell_out, 3, 0xff},
    {snap_build_cell_out, 8, 0x00},
    {snap_build_cell_out, 9, 0x00},
    {snap_build_cell_out, 10, 0xe0},
    {snap_build_cell_out, 11, 0xff},
    {snap_build_cell_out, 0, 0x00},
    {snap_build_cell_out, 1, 0x00},
    {snap_build_cell_out, 2, 0xf8},
    {snap_build_cell_out, 3, 0xff},
    {snap_build_cell_out, 8, 0x00},
    {snap_build_cell_out, 9, 0x00},
    {snap_build_cell_out, 10, 0xd8},
    {snap_build_cell_out, 11, 0xff},
    {snap_build_cell_out, 0, 0x00},
    {snap_build_cell_out, 1, 0x00},
    {snap_build_cell_out, 2, 0xe8},
    {snap_build_cell_out, 3, 0x00},
    {snap_build_cell_out, 8, 0x00},
    {snap_build_cell_out, 9, 0x00},
    {snap_build_cell_out, 10, 0xf8},
    {snap_build_cell_out, 11, 0x00},
    {snap_build_cell_out, 0, 0x00},
    {snap_build_cell_out, 1, 0x00},
    {snap_build_cell_out, 2, 0x60},
    {snap_build_cell_out, 3, 0x09},
    {snap_build_cell_out, 8, 0x00},
    {snap_build_cell_out, 9, 0x00},
    {snap_build_cell_out, 10, 0x90},
    {snap_build_cell_out, 11, 0xf6},
    {snap_build_cell_out, 0, 0x00},
    {snap_build_cell_out, 1, 0x00},
    {snap_build_cell_out, 2, 0xf8},
    {snap_build_cell_out, 3, 0xff},
    {snap_build_cell_out, 8, 0x00},
    {snap_build_cell_out, 9, 0x00},
    {snap_build_cell_out, 10, 0xf0},
    {snap_build_cell_out, 11, 0xff},
    {snap_build_cell_out, 0, 0x00},
    {snap_build_cell_out, 1, 0x00},
    {snap_build_cell_out, 2, 0x00},
    {snap_build_cell_out, 3, 0x00},
    {snap_build_cell_out, 8, 0x00},
    {snap_build_cell_out, 9, 0x00},
    {snap_build_cell_out, 10, 0x00},
    {snap_build_cell_out, 11, 0x00},
};
enum SnapBuildCellCalled : uint8_t { snap_build_cell_calls_feature_cell, snap_build_cell_calls_yard_cell };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SnapBuildCellCall {
    SnapBuildCellCalled called{};
    uint8_t argument_count{};
    SnapBuildCellRef arguments[5]{};
    SnapBuildCellRef result{};
};
inline constexpr SnapBuildCellCall snap_build_cell_calls[] = {
    {snap_build_cell_calls_yard_cell, 5, {{snap_build_cell_picture, 0}, {snap_build_cell_def, 0}, {-1, 458755}, {-1, 327682}, {-2, 0}}, {-1, 1}},
    {snap_build_cell_calls_feature_cell, 5, {{snap_build_cell_picture, 0}, {snap_build_cell_def, 0}, {-1, 458755}, {-1, 327682}, {-2, 0}}, {-1, 1}},
    {snap_build_cell_calls_yard_cell, 5, {{snap_build_cell_picture, 0}, {snap_build_cell_def, 0}, {-1, 4294901760}, {-1, 327682}, {-2, 0}}, {-1, 1}},
    {snap_build_cell_calls_feature_cell, 5, {{snap_build_cell_picture, 0}, {snap_build_cell_def, 0}, {-1, 458755}, {-1, 327682}, {-2, 0}}, {-1, 1}},
    {snap_build_cell_calls_yard_cell, 5, {{snap_build_cell_picture, 0}, {snap_build_cell_def, 0}, {-1, 458755}, {-1, 327682}, {-2, 0}}, {-1, 256}},
    {snap_build_cell_calls_feature_cell, 5, {{snap_build_cell_picture, 0}, {snap_build_cell_def, 0}, {-1, 458755}, {-1, 327682}, {-2, 0}}, {-1, 65280}},
    {snap_build_cell_calls_yard_cell, 5, {{snap_build_cell_picture, 0}, {snap_build_cell_def, 0}, {-1, 458755}, {-1, 327682}, {-2, 0}}, {-1, 511}},
    {snap_build_cell_calls_yard_cell, 5, {{snap_build_cell_picture, 0}, {snap_build_cell_def, 0}, {-1, 458755}, {-1, 327682}, {-2, 0}}, {-1, 1}},
    {snap_build_cell_calls_yard_cell, 5, {{snap_build_cell_picture, 0}, {snap_build_cell_def, 0}, {-1, 458755}, {-1, 327682}, {-2, 0}}, {-1, 1}},
    {snap_build_cell_calls_yard_cell, 5, {{snap_build_cell_picture, 0}, {snap_build_cell_def, 0}, {-1, 2147450879}, {-1, 327682}, {-2, 0}}, {-1, 1}},
    {snap_build_cell_calls_yard_cell, 5, {{snap_build_cell_picture, 0}, {snap_build_cell_def, 0}, {-1, 458755}, {-1, 327682}, {-2, 0}}, {-1, 1}},
    {snap_build_cell_calls_yard_cell, 5, {{snap_build_cell_picture, 0}, {snap_build_cell_def, 0}, {-1, 458755}, {-1, 327682}, {-2, 0}}, {-1, 1}},
    {snap_build_cell_calls_yard_cell, 5, {{snap_build_cell_picture, 0}, {snap_build_cell_def, 0}, {-1, 458755}, {-1, 327682}, {-2, 0}}, {-1, 1}},
    {snap_build_cell_calls_feature_cell, 5, {{snap_build_cell_picture, 0}, {snap_build_cell_def, 0}, {-1, 458755}, {-1, 327682}, {-2, 0}}, {-1, 0}},
};
// End of reference cases mypntmsmww.
// clang-format on

// clang-format off
// Reference cases, generated: set swmttwykhg, 107 cases. Do not edit by hand.
enum ClassifySearchCellBuffer : int8_t { classify_search_cell_search, classify_search_cell_grid, classify_search_cell_classes, classify_search_cell_probe, classify_search_cell_sight, classify_search_cell_plots, classify_search_cell_pool, classify_search_cell_gdef, classify_search_cell_head, classify_search_cell_squad, classify_search_cell_ready_a, classify_search_cell_ready_b, classify_search_cell_ready, classify_search_cell_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClassifySearchCellRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ClassifySearchCellCase {
    const char* name{};
    ClassifySearchCellRef search_arg{};
    uint32_t cell_x{};
    uint32_t cell_z{};
    int16_t search_origin_x{};
    int16_t search_origin_z{};
    ClassifySearchCellRef search_probe{};
    ClassifySearchCellRef search_grid{};
    uint8_t search_seat{};
    int32_t search_depth{};
    int16_t grid_span_x{};
    int16_t grid_span_z{};
    uint32_t grid_width{};
    uint32_t grid_height{};
    ClassifySearchCellRef grid_classes{};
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
    ClassifySearchCellRef pool_u0_def{};
    uint32_t pool_u1_flags{};
    uint8_t pool_u1_seat{};
    ClassifySearchCellRef pool_u1_def{};
    uint32_t pool_u2_flags{};
    uint8_t pool_u2_seat{};
    ClassifySearchCellRef pool_u2_def{};
    uint32_t pool_u3_flags{};
    uint8_t pool_u3_seat{};
    ClassifySearchCellRef pool_u3_def{};
    uint32_t pool_u4_flags{};
    uint8_t pool_u4_seat{};
    ClassifySearchCellRef pool_u4_def{};
    uint32_t pool_u5_flags{};
    uint8_t pool_u5_seat{};
    ClassifySearchCellRef pool_u5_def{};
    uint32_t gdef_caps{};
    uint32_t head_occupied{};
    uint8_t head_status{};
    ClassifySearchCellRef squad_head{};
    uint8_t squad_fallback{};
    uint8_t ready_a_primary{};
    uint8_t ready_b_secondary{};
    ClassifySearchCellRef ready_a{};
    ClassifySearchCellRef ready_b{};
    int32_t game_width{};
    int32_t game_height{};
    ClassifySearchCellRef game_sight{};
    ClassifySearchCellRef game_plots{};
    ClassifySearchCellRef game_pool_begin{};
    ClassifySearchCellRef game_pool_end{};
    ClassifySearchCellRef game_squad0{};
    ClassifySearchCellRef game_squad1{};
    ClassifySearchCellRef game_squad2{};
    uint32_t result{};
    /// Index into classify_search_cell_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ClassifySearchCellCase classify_search_cell_cases[] = {
    {"x at width", {classify_search_cell_search, 0}, 16u, 0u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 0u, 0, 0},
    {"z at height", {classify_search_cell_search, 0}, 0u, 16u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 0u, 0, 0},
    {"x negative", {classify_search_cell_search, 0}, 4294967295u, 0u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 0u, 0, 0},
    {"z negative", {classify_search_cell_search, 0}, 0u, 4294967295u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 0u, 0, 0},
    {"x at width less one", {classify_search_cell_search, 0}, 15u, 0u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 5u, 0, 0},
    {"narrow width", {classify_search_cell_search, 0}, 9u, 0u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 8u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 0u, 0, 0},
    {"narrow height", {classify_search_cell_search, 0}, 0u, 9u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 8u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 16u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 0u, 0, 0},
    {"margin: both outside", {classify_search_cell_search, 0}, 3u, 3u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 4096u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 5u, 0, 0},
    {"margin: x just inside low", {classify_search_cell_search, 0}, 7u, 0u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 1u, 0, 0},
    {"margin: x just outside low", {classify_search_cell_search, 0}, 6u, 0u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 5u, 0, 0},
    {"margin: x just inside high", {classify_search_cell_search, 0}, 10u, 0u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 1u, 0, 0},
    {"margin: x just outside high", {classify_search_cell_search, 0}, 11u, 0u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 5u, 0, 0},
    {"margin: z just inside low", {classify_search_cell_search, 0}, 0u, 7u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {268435456u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 1u, 0, 0},
    {"margin: z just outside low", {classify_search_cell_search, 0}, 0u, 6u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {16777216u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 5u, 0, 0},
    {"margin: z just inside high", {classify_search_cell_search, 0}, 0u, 10u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 256u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 1u, 0, 0},
    {"margin: z just outside high", {classify_search_cell_search, 0}, 0u, 11u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 4096u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 5u, 0, 0},
    {"margin: both inside", {classify_search_cell_search, 0}, 8u, 8u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 1u, 0, 0},
    {"margin with seen bit", {classify_search_cell_search, 0}, 3u, 3u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 4096u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 1u, 0, 0},
    {"sight bit other seat", {classify_search_cell_search, 0}, 3u, 3u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 4096u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 5u, 0, 0},
    {"sight bit seat 2", {classify_search_cell_search, 0}, 3u, 3u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 2u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 4096u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 1u, 0, 0},
    {"sight word 15", {classify_search_cell_search, 0}, 3u, 3u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 15u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 4096u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 32768u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 1u, 0, 0},
    {"class 0", {classify_search_cell_search, 0}, 9u, 9u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 0u, 0, 0},
    {"class 1", {classify_search_cell_search, 0}, 9u, 9u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 16u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 1u, 0, 0},
    {"class 4", {classify_search_cell_search, 0}, 9u, 9u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 64u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"class 5", {classify_search_cell_search, 0}, 9u, 9u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 80u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 5u, 0, 0},
    {"class 6", {classify_search_cell_search, 0}, 9u, 9u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 96u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 6u, 0, 0},
    {"class 7", {classify_search_cell_search, 0}, 9u, 9u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 112u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 7u, 0, 0},
    {"class 6 row 0 nibble 0", {classify_search_cell_search, 0}, 9u, 0u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 6u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 6u, 0, 0},
    {"class 5 nibble 3", {classify_search_cell_search, 0}, 9u, 3u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 20480u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 5u, 0, 0},
    {"class 7 nibble 7", {classify_search_cell_search, 0}, 9u, 7u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1879048192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 7u, 0, 0},
    {"class row 1", {classify_search_cell_search, 0}, 9u, 12u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 262144u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"class high bit of nibble ignored", {classify_search_cell_search, 0}, 9u, 2u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3072u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"class 3 deep", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 2, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"class 3 depth 1 no squad", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {-1, 0}, {-1, 0}, {-1, 0}, 3u, 0, 0},
    {"class 3 depth 0 closed gate", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 0, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"class 3 depth negative", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, -5, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"class 3 gate fallback open", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 1u, 1u, 0u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"class 3 gate secondary clear", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 0u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"class 3 gate primary clear", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 0u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"class 3 gate status 2", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 2u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"class 3 gate not occupied", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 0u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"class 3 gate status 0 fallback 0x80", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 0u, {classify_search_cell_head, 0}, 128u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"class 3 span differs", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"class 3 span zero", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 0, 0, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"class 3 span negative", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, -2, -2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 5u, 0, 0},
    {"class 3 other seat squad", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 1u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 1u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"gate walk 3x3 at +0,+0", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"gate walk 3x3 at +1,+0", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"gate walk 3x3 at +2,+0", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"gate walk 3x3 at +0,+1", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"gate walk 3x3 at +1,+1", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"gate walk 3x3 at +2,+1", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"gate walk 3x3 at +0,+2", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"gate walk 3x3 at +1,+2", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"gate walk 3x3 at +2,+2", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"gate walk other seat", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 3u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"gate walk not alive", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"gate walk no gate mark", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"gate walk low mark byte", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 255u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"gate walk other mark bits", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 57343u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"gate walk ground zero", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"gate walk unit at pool end", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 624}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"gate walk unit past pool end", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 3u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 624}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"gate walk unit 4 in pool", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 4u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"gate walk unit lacks the gate capability", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"gate walk: row cell before column cell, other seat first", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 3u, {classify_search_cell_gdef, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"gate walk: row cell before column cell, same seat first", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 16777216u, 3u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"gate walk off map", {classify_search_cell_search, 0}, 0u, 0u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"gate walk at map edge", {classify_search_cell_search, 0}, 15u, 15u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 805306368u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"gate walk span 1", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 1, 1, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"gate walk span 1 second cell", {classify_search_cell_search, 0}, 5u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 1, 1, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 3u, 0, 0},
    {"gate walk x below z", {classify_search_cell_search, 0}, 4u, 5u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 3145728u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"gate walk x above z", {classify_search_cell_search, 0}, 5u, 4u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 196608u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 8192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 16777216u, 0u, {classify_search_cell_gdef, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 0, 0},
    {"class 2 deep", {classify_search_cell_search, 0}, 9u, 9u, 8, 8, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 2, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 2u, 0, 0},
    {"class 2 deep negative depth", {classify_search_cell_search, 0}, 9u, 9u, 0, 0, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, -1, 0, 0, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 32u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 7u, 0, 1},
    {"class 2 x low edge", {classify_search_cell_search, 0}, 1u, 5u, 10, 100, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 2097152u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 13, 20, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 2u, 1, 0},
    {"class 2 x below low edge", {classify_search_cell_search, 0}, 0u, 5u, 10, 100, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {2097152u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 13, 20, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 6u, 1, 1},
    {"class 2 x high edge", {classify_search_cell_search, 0}, 14u, 5u, 4, 100, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2097152u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 13, 20, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 2u, 2, 0},
    {"class 2 x past high edge", {classify_search_cell_search, 0}, 15u, 5u, 4, 100, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2097152u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 13, 20, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 6u, 2, 1},
    {"class 2 z low edge", {classify_search_cell_search, 0}, 5u, 1u, 100, 10, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 32u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 13, 20, {0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 2u, 3, 0},
    {"class 2 z below low edge", {classify_search_cell_search, 0}, 5u, 0u, 100, 10, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 13, 20, {0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 6u, 3, 1},
    {"class 2 z high edge", {classify_search_cell_search, 0}, 5u, 14u, 100, 4, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 33554432u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 13, 20, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 2u, 4, 0},
    {"class 2 z past high edge", {classify_search_cell_search, 0}, 5u, 15u, 100, 4, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 536870912u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 13, 20, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 6u, 4, 1},
    {"class 2 deep, outside the margin", {classify_search_cell_search, 0}, 12u, 12u, 0, 0, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 2, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 131072u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 2u, 5, 0},
    {"class 2 depth one, outside the margin", {classify_search_cell_search, 0}, 12u, 12u, 0, 0, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 131072u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 6u, 5, 1},
    {"class 2 high x edge", {classify_search_cell_search, 0}, 15u, 0u, 5, 0, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 2u, 6, 0},
    {"class 2 past high x edge", {classify_search_cell_search, 0}, 15u, 0u, 4, 0, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 2u, 6, 0},
    {"class 2 high z edge", {classify_search_cell_search, 0}, 0u, 15u, 0, 5, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 536870912u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 2u, 6, 0},
    {"class 2 past high z edge", {classify_search_cell_search, 0}, 0u, 15u, 0, 4, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 536870912u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 2u, 6, 0},
    {"class 2 span wider", {classify_search_cell_search, 0}, 0u, 15u, 0, 0, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 10, 10, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 536870912u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 2u, 6, 0},
    {"class 2 outside, result 6", {classify_search_cell_search, 0}, 12u, 12u, 0, 0, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 131072u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 6u, 6, 1},
    {"class 2 outside, result 0", {classify_search_cell_search, 0}, 12u, 12u, 0, 0, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 131072u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 0u, 7, 1},
    {"class 2 outside, result high bits", {classify_search_cell_search, 0}, 12u, 12u, 0, 0, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 131072u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 19088743u, 8, 1},
    {"class 2 outside, negative probe", {classify_search_cell_search, 0}, 12u, 12u, 0, 0, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 131072u, 0u, 0u, 0u}, -3, -5, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 6u, 9, 1},
    {"class 2 outside, probe large", {classify_search_cell_search, 0}, 15u, 14u, 0, 0, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 33554432u}, 1000, -1000, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 6u, 10, 1},
    {"class 2 outside, origin negative", {classify_search_cell_search, 0}, 12u, 12u, -20, -20, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 131072u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 6u, 11, 1},
    {"class 2 seen", {classify_search_cell_search, 0}, 12u, 12u, 0, 0, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 3u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 131072u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 6u, 12, 1},
    {"random 0", {classify_search_cell_search, 0}, 6u, 3u, 6, 7, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 1u, 2, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 20480u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 1u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 5u, 13, 0},
    {"random 1", {classify_search_cell_search, 0}, 7u, 14u, 3, 0, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 2u, 0, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 100663296u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 1u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 6u, 13, 0},
    {"random 2", {classify_search_cell_search, 0}, 14u, 15u, 7, 4, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 2u, 0, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 805306368u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 5u, 13, 0},
    {"random 3", {classify_search_cell_search, 0}, 12u, 4u, 1, 14, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 1u, 0, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 196608u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 1u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 5u, 13, 0},
    {"random 4", {classify_search_cell_search, 0}, 13u, 5u, 11, 13, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 0, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2097152u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 1u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 2u, 13, 0},
    {"random 5", {classify_search_cell_search, 0}, 5u, 8u, 15, 14, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 0, 1, 1, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 1u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 5u, 13, 0},
    {"random 6", {classify_search_cell_search, 0}, 5u, 0u, 12, 4, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 0u, 0, 1, 1, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 5u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 7u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 1u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 5u, 13, 0},
    {"random 7", {classify_search_cell_search, 0}, 8u, 5u, 1, 12, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 2u, 2, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 4194304u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 5u, 13, 0},
    {"random 8", {classify_search_cell_search, 0}, 8u, 7u, 14, 10, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 2u, 2, 3, 3, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1610612736u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 0u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 5u, 13, 0},
    {"random 9", {classify_search_cell_search, 0}, 13u, 15u, 7, 9, {classify_search_cell_probe, 0}, {classify_search_cell_grid, 0}, 2u, 1, 2, 2, 16u, 16u, {classify_search_cell_classes, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1073741824u, 0u, 0u}, 3, 4, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 7u, 0u}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1073741824u, 1u, 1u, {classify_search_cell_head, 0}, 1u, 1u, 1u, {classify_search_cell_ready_a, 0}, {classify_search_cell_ready_b, 0}, 16, 16, {classify_search_cell_sight, 0}, {classify_search_cell_plots, 0}, {classify_search_cell_pool, 0}, {classify_search_cell_pool, 1560}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, {classify_search_cell_squad, 0}, 4u, 13, 0},
};
enum ClassifySearchCellCalled : uint8_t { classify_search_cell_calls_occupied };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ClassifySearchCellCall {
    ClassifySearchCellCalled called{};
    uint8_t argument_count{};
    ClassifySearchCellRef arguments[4]{};
    ClassifySearchCellRef result{};
};
inline constexpr ClassifySearchCellCall classify_search_cell_calls[] = {
    {classify_search_cell_calls_occupied, 4, {{classify_search_cell_probe, 0}, {-1, 11010048}, {-1, 0}, {-1, 11534336}}, {-1, 7}},
    {classify_search_cell_calls_occupied, 4, {{classify_search_cell_probe, 0}, {-1, 6815744}, {-1, 0}, {-1, 15728640}}, {-1, 6}},
    {classify_search_cell_calls_occupied, 4, {{classify_search_cell_probe, 0}, {-1, 22544384}, {-1, 0}, {-1, 15728640}}, {-1, 6}},
    {classify_search_cell_calls_occupied, 4, {{classify_search_cell_probe, 0}, {-1, 12058624}, {-1, 0}, {-1, 10485760}}, {-1, 6}},
    {classify_search_cell_calls_occupied, 4, {{classify_search_cell_probe, 0}, {-1, 12058624}, {-1, 0}, {-1, 26214400}}, {-1, 6}},
    {classify_search_cell_calls_occupied, 4, {{classify_search_cell_probe, 0}, {-1, 14155776}, {-1, 0}, {-1, 14680064}}, {-1, 6}},
    {classify_search_cell_calls_occupied, 4, {{classify_search_cell_probe, 0}, {-1, 14155776}, {-1, 0}, {-1, 14680064}}, {-1, 6}},
    {classify_search_cell_calls_occupied, 4, {{classify_search_cell_probe, 0}, {-1, 14155776}, {-1, 0}, {-1, 14680064}}, {-1, 0}},
    {classify_search_cell_calls_occupied, 4, {{classify_search_cell_probe, 0}, {-1, 14155776}, {-1, 0}, {-1, 14680064}}, {-1, 19088743}},
    {classify_search_cell_calls_occupied, 4, {{classify_search_cell_probe, 0}, {-1, 11010048}, {-1, 0}, {-1, 9961472}}, {-1, 6}},
    {classify_search_cell_calls_occupied, 4, {{classify_search_cell_probe, 0}, {-1, 540016640}, {-1, 0}, {-1, 3785359360}}, {-1, 6}},
    {classify_search_cell_calls_occupied, 4, {{classify_search_cell_probe, 0}, {-1, 14155776}, {-1, 0}, {-1, 14680064}}, {-1, 6}},
    {classify_search_cell_calls_occupied, 4, {{classify_search_cell_probe, 0}, {-1, 14155776}, {-1, 0}, {-1, 14680064}}, {-1, 6}},
};
// End of reference cases swmttwykhg.
// clang-format on

// clang-format off
// Reference cases, generated: set ktmspzjyjj, 90 cases. Do not edit by hand.
enum SimPickNearbySlotBuffer : int8_t { sim_pick_nearby_slot_units, sim_pick_nearby_slot_motion, sim_pick_nearby_slot_adef, sim_pick_nearby_slot_tdef0, sim_pick_nearby_slot_tdef1, sim_pick_nearby_slot_wdef0, sim_pick_nearby_slot_wdef1, sim_pick_nearby_slot_wlive0, sim_pick_nearby_slot_wlive1, sim_pick_nearby_slot_beh, sim_pick_nearby_slot_vt, sim_pick_nearby_slot_owner, sim_pick_nearby_slot_cat, sim_pick_nearby_slot_catself, sim_pick_nearby_slot_cat1, sim_pick_nearby_slot_glist, sim_pick_nearby_slot_rdy, sim_pick_nearby_slot_rdyp, sim_pick_nearby_slot_seedbox, sim_pick_nearby_slot_point };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimPickNearbySlotRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SimPickNearbySlotCase {
    const char* name{};
    SimPickNearbySlotRef unit_arg{};
    uint32_t slot{};
    uint32_t use_range{};
    SimPickNearbySlotRef units_u0_motion{};
    SimPickNearbySlotRef units_u0_live0{};
    SimPickNearbySlotRef units_u0_live1{};
    uint32_t units_u0_x{};
    uint32_t units_u0_z{};
    uint16_t units_u0_heading{};
    SimPickNearbySlotRef units_u0_def{};
    SimPickNearbySlotRef units_u0_owner{};
    uint8_t units_u0_seat{};
    uint32_t units_u0_flags{};
    uint16_t units_u1_type{};
    uint32_t units_u1_x{};
    uint32_t units_u1_z{};
    SimPickNearbySlotRef units_u1_def{};
    /// Bit pattern.
    uint32_t units_u1_build{};
    uint16_t units_u1_activity{};
    uint32_t units_u1_flags{};
    uint16_t units_u2_type{};
    uint32_t units_u2_x{};
    uint32_t units_u2_z{};
    SimPickNearbySlotRef units_u2_def{};
    /// Bit pattern.
    uint32_t units_u2_build{};
    uint16_t units_u2_activity{};
    uint32_t units_u2_flags{};
    uint16_t units_u3_type{};
    uint32_t units_u3_x{};
    uint32_t units_u3_z{};
    SimPickNearbySlotRef units_u3_def{};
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
    SimPickNearbySlotRef adef_cat0{};
    SimPickNearbySlotRef adef_cat1{};
    SimPickNearbySlotRef adef_cat_self{};
    SimPickNearbySlotRef adef_weapon0{};
    SimPickNearbySlotRef adef_weapon1{};
    uint32_t tdef0_traits{};
    uint32_t tdef0_caps{};
    uint32_t tdef0_special{};
    uint32_t tdef1_traits{};
    uint32_t tdef1_caps{};
    uint32_t tdef1_special{};
    SimPickNearbySlotRef wdef0_beh{};
    uint32_t wdef0_flags{};
    SimPickNearbySlotRef wdef1_beh{};
    uint32_t wdef1_flags{};
    SimPickNearbySlotRef wlive0_beh{};
    uint32_t wlive0_flags{};
    SimPickNearbySlotRef wlive1_beh{};
    uint32_t wlive1_flags{};
    SimPickNearbySlotRef beh_vt{};
    uint32_t vt_extra{};
    uint32_t vt_stone{};
    uint32_t vt_freeze{};
    uint32_t vt_hold{};
    uint32_t owner_occupied{};
    uint8_t owner_status{};
    uint32_t cat_w[4]{};
    uint32_t catself_w[4]{};
    uint32_t cat1_w[4]{};
    SimPickNearbySlotRef glist_refs[3]{};
    uint8_t rdy_block{};
    SimPickNearbySlotRef rdyp_p{};
    uint32_t seedbox_state{};
    SimPickNearbySlotRef result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into sim_pick_nearby_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SimPickNearbySlotCase sim_pick_nearby_slot_cases[] = {
    {"probe: second of two", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 0, 20},
    {"three targets, state 2", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 2u, {sim_pick_nearby_slot_units, 312}, true, 768218109u, 20, 28},
    {"three targets, state 5", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 5u, {sim_pick_nearby_slot_units, 312}, true, 846803449u, 48, 28},
    {"three targets, state 13", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 13u, {sim_pick_nearby_slot_units, 624}, true, 1772192238u, 76, 28},
    {"three targets, divisor 7", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 44u, {sim_pick_nearby_slot_units, 312}, true, 1868412869u, 104, 28},
    {"fire at will", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 16777216u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 132, 20},
    {"fire at will, divisor 3", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 16777216u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 77u, {sim_pick_nearby_slot_units, 624}, true, 585367962u, 152, 28},
    {"extra draws, ground targets", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777217u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777217u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 312}, true, 1793193459u, 180, 18},
    {"extra draws, air target rejected", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777218u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777217u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 407145426u, 198, 15},
    {"extra high bits ignored", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 213, 20},
    {"no shoot-me trait, no computer, no block", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 0u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {-1, 0}, true, 168070u, 233, 4},
    {"no shoot-me, block byte set", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 0u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 1u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 237, 20},
    {"no shoot-me, computer", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 0u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 2u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 257, 20},
    {"no shoot-me, status 2 not occupied", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 0u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 0u, 2u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {-1, 0}, true, 168070u, 277, 4},
    {"kamikaze skips damage", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 268435456u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 281, 16},
    {"damage zero rejects", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {-1, 0}, true, 168070u, 297, 8},
    {"extra skips damage", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {-1, 0}, true, 168070u, 305, 12},
    {"own category bit", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 3u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 5u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {8u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 1194115201u, 317, 14},
    {"own category bit 33", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 33u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 5u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 2u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 1194115201u, 331, 14},
    {"slot category winner", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {6u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 345, 20},
    {"slot category loses to ordinary", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {2u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 365, 20},
    {"slot one category and weapon", {sim_pick_nearby_slot_units, 0}, 1u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {4u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {2u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 385, 20},
    {"slot word with high bits", {sim_pick_nearby_slot_units, 0}, 4609u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {2u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 405, 20},
    {"stone with build zero", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 425, 20},
    {"stone, build under way", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x3f000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 1194115201u, 445, 15},
    {"stone, cannot be stoned", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 2u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {-1, 0}, true, 168070u, 460, 10},
    {"freeze, cannot be frozen", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 4u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {-1, 0}, true, 168070u, 470, 12},
    {"freeze, build under way", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x40000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 1194115201u, 482, 16},
    {"hold, immune", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 1048576u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {-1, 0}, true, 168070u, 498, 14},
    {"hold, build under way", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x3f800000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 1194115201u, 512, 17},
    {"not a number build fraction", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x7fc00000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 529, 20},
    {"negative build fraction", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0xbf800000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 1194115201u, 549, 15},
    {"paralyzer immune", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 67141632u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 4u, {sim_pick_nearby_slot_beh, 0}, 4u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {-1, 0}, true, 168070u, 564, 14},
    {"paralyzer flag nibble 5", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 67141632u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 5u, {sim_pick_nearby_slot_beh, 0}, 5u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 578, 20},
    {"paralyzer already paralysed", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 16u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 4u, {-1, 0}, 4u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 1194115201u, 598, 17},
    {"paralyzer activity other bit", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 32u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 4u, {-1, 0}, 4u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 615, 20},
    {"needs air, ground target", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777217u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777218u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 16384u, {-1, 0}, 16384u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 1194115201u, 635, 17},
    {"needs air, flag 3", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777219u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777218u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 16384u, {-1, 0}, 16384u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 1194115201u, 652, 17},
    {"low weapon bit only, ground targets", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777217u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777217u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 1u, {-1, 0}, 1u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 669, 20},
    {"low weapon bit only, air targets", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777218u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777218u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 1u, {-1, 0}, 1u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 689, 20},
    {"refuses air", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777218u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777217u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 32768u, {-1, 0}, 32768u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 1194115201u, 709, 17},
    {"min range without motion rejects", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {-1, 0}, true, 168070u, 726, 16},
    {"min range with motion scales", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 742, 22},
    {"build under way scales", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x3e800000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x3e800000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 764, 20},
    {"build under way, one target", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x3e800000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 784, 20},
    {"range then sight larger", {sim_pick_nearby_slot_units, 0}, 0u, 0u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 20, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 3u, {sim_pick_nearby_slot_units, 312}, true, 1284843143u, 804, 20},
    {"range larger than sight", {sim_pick_nearby_slot_units, 0}, 0u, 0u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 11010048u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 20, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 3u, {sim_pick_nearby_slot_units, 624}, true, 1284843143u, 824, 21},
    {"sight equals range", {sim_pick_nearby_slot_units, 0}, 0u, 0u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 20, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 3u, {sim_pick_nearby_slot_units, 312}, true, 1284843143u, 845, 21},
    {"null weapon", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {-1, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {-1, 0}, false, 0, 866, 0},
    {"divisor zero rejects", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {-1, 0}, true, 168070u, 866, 18},
    {"no targets", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 2u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{-1, 0}, {-1, 0}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {-1, 0}, false, 0, 884, 4},
    {"distance bound wide", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 125829120u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 4185915392u, 125829120u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 888, 20},
    {"heading: no marks, no scaling", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 1024u, 0u, 0u, 0u, 0, 100u, 196608, 196608, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 3u, {sim_pick_nearby_slot_units, 624}, true, 222729126u, 908, 31},
    {"heading: low mark bit, no scaling", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 1u, 0u, 0u, 0u, 0, 100u, 196608, 196608, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 3u, {sim_pick_nearby_slot_units, 624}, true, 222729126u, 939, 31},
    {"heading: high mark bit, no scaling", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 8192u, 0u, 0u, 0u, 0, 100u, 196608, 196608, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 3u, {sim_pick_nearby_slot_units, 624}, true, 222729126u, 970, 31},
    {"heading: road scaling", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2048u, 0u, 0u, 0u, 0, 100u, 0, 196608, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 3u, {sim_pick_nearby_slot_units, 312}, true, 78585340u, 1001, 31},
    {"heading: water scaling", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 4096u, 0u, 0u, 0u, 0, 100u, 196608, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 3u, {sim_pick_nearby_slot_units, 312}, true, 78585340u, 1032, 31},
    {"heading: turn zero raised to one", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 3u, {sim_pick_nearby_slot_units, 624}, true, 222729126u, 1063, 31},
    {"heading: scaled turn keeps its low sixteen bits", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2048u, 0u, 0u, 0u, 0, 65535u, 0, 65541, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 3u, {sim_pick_nearby_slot_units, 312}, true, 222729126u, 1094, 31},
    {"heading: scaled turn low bits, wide divisor", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2048u, 0u, 0u, 0u, 0, 65535u, 0, 65541, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 3u, {sim_pick_nearby_slot_units, 312}, true, 78585340u, 1125, 31},
    {"paralyzer weapon, target not immune", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 4u, {sim_pick_nearby_slot_beh, 0}, 4u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 1156, 20},
    {"paralyzer activity bit one only", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 1u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 4u, {-1, 0}, 4u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 1176, 20},
    {"hold, low capability bit only", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 1u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 10u, {sim_pick_nearby_slot_units, 624}, true, 703671065u, 1196, 20},
    {"category tie keeps the first", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {6u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 1u, {sim_pick_nearby_slot_units, 624}, true, 16807u, 1216, 20},
    {"two category targets, state 4", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 1u, 8912896u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {6u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 4u, {sim_pick_nearby_slot_units, 936}, true, 1536436218u, 1236, 28},
    {"two category targets, state 9", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 1u, 8912896u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {6u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 9u, {sim_pick_nearby_slot_units, 936}, true, 235756020u, 1264, 28},
    {"two category targets, state 31", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 1u, 8912896u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {6u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 31u, {sim_pick_nearby_slot_units, 936}, true, 96220631u, 1292, 28},
    {"heading turn 100 marks None road 0x0 water 0x0", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 100u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 105u, {sim_pick_nearby_slot_units, 624}, true, 603003253u, 1320, 28},
    {"heading turn 100 marks 0 road 0x0 water 0x0", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 100u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 105u, {sim_pick_nearby_slot_units, 312}, true, 1353068469u, 1348, 31},
    {"heading turn 100 marks 2048 road 0x20000 water 0x10000", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2048u, 0u, 0u, 0u, 0, 100u, 65536, 131072, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 105u, {sim_pick_nearby_slot_units, 312}, true, 1353068469u, 1379, 31},
    {"heading turn 100 marks 4096 road 0x20000 water 0x10000", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 4096u, 0u, 0u, 0u, 0, 100u, 65536, 131072, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 105u, {sim_pick_nearby_slot_units, 312}, true, 1353068469u, 1410, 31},
    {"heading turn 100 marks 6144 road 0x20000 water 0x10000", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 6144u, 0u, 0u, 0u, 0, 100u, 65536, 131072, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 105u, {sim_pick_nearby_slot_units, 312}, true, 1353068469u, 1441, 31},
    {"heading turn 100 marks 2048 road 0x8000 water 0x30000", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 100u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2048u, 0u, 0u, 0u, 0, 100u, 196608, 32768, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 105u, {sim_pick_nearby_slot_units, 936}, true, 1353068469u, 1472, 31},
    {"heading turn 1000 marks 0 road 0x0 water 0x0", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 1000u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 1005u, {sim_pick_nearby_slot_units, 312}, true, 556285136u, 1503, 28},
    {"heading turn 999 marks 0 road 0x0 water 0x0", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 999u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 1004u, {sim_pick_nearby_slot_units, 624}, true, 1525570170u, 1531, 31},
    {"heading turn 0 marks 0 road 0x0 water 0x0", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 5u, {sim_pick_nearby_slot_units, 624}, true, 371215210u, 1562, 31},
    {"heading turn 1 marks 0 road 0x0 water 0x0", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 1u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 6u, {sim_pick_nearby_slot_units, 312}, true, 445458252u, 1593, 31},
    {"heading turn 65535 marks 0 road 0x0 water 0x0", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 65535u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 65540u, {sim_pick_nearby_slot_units, 312}, true, 1704121796u, 1624, 28},
    {"heading turn 100 marks 2048 road 0x7fffffff water 0x0", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2048u, 0u, 0u, 0u, 0, 100u, 0, 2147483647, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 105u, {sim_pick_nearby_slot_units, 624}, true, 603003253u, 1652, 28},
    {"heading turn 3000 marks 2048 road 0x10000 water 0x0", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2048u, 0u, 0u, 0u, 0, 3000u, 0, 65536, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 3005u, {sim_pick_nearby_slot_units, 312}, true, 2122732157u, 1680, 28},
    {"heading turn 300 marks 2048 road 0x40000 water 0x0", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 61440u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2048u, 0u, 0u, 0u, 0, 300u, 0, 262144, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 305u, {sim_pick_nearby_slot_units, 312}, true, 115402861u, 1708, 28},
    {"heading turn 100 marks 1024 road 0x20000 water 0x20000", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 1024u, 0u, 0u, 0u, 0, 100u, 131072, 131072, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 105u, {sim_pick_nearby_slot_units, 312}, true, 1353068469u, 1736, 31},
    {"heading wraps negative", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 20000u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 50u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 7u, {sim_pick_nearby_slot_units, 312}, true, 519701294u, 1767, 31},
    {"heading gap max", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 6815744u, 8650752u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 10485760u, 7340032u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 50u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 7u, {sim_pick_nearby_slot_units, 312}, true, 519701294u, 1798, 31},
    {"heading with fire at will", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 7340032u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 16777216u, 0u, 0, 40u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 7u, {sim_pick_nearby_slot_units, 624}, true, 1621510873u, 1829, 22},
    {"two equal scores keep the first", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 1u, {sim_pick_nearby_slot_units, 624}, true, 16807u, 1851, 20},
    {"score ten times twice", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {sim_pick_nearby_slot_motion, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x3f000000u, 0u, 16777216u, 2u, 9437184u, 8388608u, {sim_pick_nearby_slot_tdef0, 0}, 0x3f000000u, 0u, 16777216u, 3u, 0u, 0u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 9u, {sim_pick_nearby_slot_units, 312}, true, 1707045782u, 1871, 22},
    {"random pair, state 11", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 4714963u, 9520730u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 4395935u, 5363341u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 9289498u, 10543106u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 87109u, {sim_pick_nearby_slot_units, 936}, true, 486666357u, 1893, 28},
    {"random pair, state 12", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 5801555u, 11056644u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 11919145u, 4199558u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 7760390u, 7691566u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 95028u, {sim_pick_nearby_slot_units, 936}, true, 335682967u, 1921, 28},
    {"random pair, state 13", {sim_pick_nearby_slot_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_wlive0, 0}, {sim_pick_nearby_slot_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_adef, 0}, {sim_pick_nearby_slot_owner, 0}, 0u, 16777216u, 1u, 5237943u, 7085260u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 2u, 10841312u, 8973820u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 3u, 5608109u, 12133818u, {sim_pick_nearby_slot_tdef0, 0}, 0x00000000u, 0u, 16777216u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_cat, 0}, {sim_pick_nearby_slot_cat1, 0}, {sim_pick_nearby_slot_catself, 0}, {sim_pick_nearby_slot_wdef0, 0}, {sim_pick_nearby_slot_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {sim_pick_nearby_slot_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_units, 312}, {sim_pick_nearby_slot_units, 624}, {sim_pick_nearby_slot_units, 936}}, 0u, {sim_pick_nearby_slot_rdy, 0}, 102947u, {sim_pick_nearby_slot_units, 624}, true, 184699577u, 1949, 28},
};
enum SimPickNearbySlotCalled : uint8_t { sim_pick_nearby_slot_calls_gather, sim_pick_nearby_slot_calls_range, sim_pick_nearby_slot_calls_damage, sim_pick_nearby_slot_calls_min_range, sim_pick_nearby_slot_calls_divisor, sim_pick_nearby_slot_calls_heading, sim_pick_nearby_slot_calls_release, sim_pick_nearby_slot_calls_extra, sim_pick_nearby_slot_calls_stone, sim_pick_nearby_slot_calls_freeze, sim_pick_nearby_slot_calls_hold };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SimPickNearbySlotCall {
    SimPickNearbySlotCalled called{};
    uint8_t argument_count{};
    SimPickNearbySlotRef arguments[5]{};
    SimPickNearbySlotRef result{};
};
inline constexpr SimPickNearbySlotCall sim_pick_nearby_slot_calls[] = {
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 7}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 7}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 7}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 3}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 3}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 3}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 256}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 256}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 256}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 1}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 1}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 1}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 1}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 1}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 1}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 1}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 4609}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 4609}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 4609}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 4609}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 4609}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 4609}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 4609}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 20}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 30}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 60}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 60}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 20}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 60}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 60}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 30000}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 30000}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 1040}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 1040}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 1040}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 1040}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 1040}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 125}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 125}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 1040}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 125}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 10}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 10}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 1040}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 10}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 50}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 50}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 50}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 1040}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2147483647}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2147483647}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 1040}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 1040}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 1040}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 1040}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 30000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 1040}}, {-1, 30000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 30000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 1040}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 1040}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 300}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 300}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 1040}}, {-1, 300}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 1040}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 1000}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 4294947296}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 1040}}, {-1, 4294947296}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 4294947296}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 4294934528}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 1040}}, {-1, 4294934528}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 4294934528}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 3}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 1200}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 3}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 1200}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 2147483647}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 2147483647}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 728}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_heading, 2, {{sim_pick_nearby_slot_units, 104}, {sim_pick_nearby_slot_units, 416}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 3}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 3}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 3}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_range, 2, {{sim_pick_nearby_slot_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 936}}, {-1, 5}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 312}}, {-1, 5}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_extra, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_damage, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_calls_stone, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_freeze, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_hold, 1, {{sim_pick_nearby_slot_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_divisor, 1, {{sim_pick_nearby_slot_units, 624}}, {-1, 5}},
    {sim_pick_nearby_slot_calls_min_range, 3, {{sim_pick_nearby_slot_units, 0}, {sim_pick_nearby_slot_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_calls_release, 1, {{sim_pick_nearby_slot_glist, 0}}, {-1, 0}},
};
// End of reference cases ktmspzjyjj.
// clang-format on

// clang-format off
// Reference cases, generated: set mqkqwtxqkp, 1 case. Do not edit by hand.
enum SimPickNearbySlotCrowdBuffer : int8_t { sim_pick_nearby_slot_crowd_units, sim_pick_nearby_slot_crowd_motion, sim_pick_nearby_slot_crowd_adef, sim_pick_nearby_slot_crowd_tdef0, sim_pick_nearby_slot_crowd_tdef1, sim_pick_nearby_slot_crowd_wdef0, sim_pick_nearby_slot_crowd_wdef1, sim_pick_nearby_slot_crowd_wlive0, sim_pick_nearby_slot_crowd_wlive1, sim_pick_nearby_slot_crowd_beh, sim_pick_nearby_slot_crowd_vt, sim_pick_nearby_slot_crowd_owner, sim_pick_nearby_slot_crowd_cat, sim_pick_nearby_slot_crowd_catself, sim_pick_nearby_slot_crowd_cat1, sim_pick_nearby_slot_crowd_glist, sim_pick_nearby_slot_crowd_rdy, sim_pick_nearby_slot_crowd_rdyp, sim_pick_nearby_slot_crowd_seedbox, sim_pick_nearby_slot_crowd_point };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimPickNearbySlotCrowdRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SimPickNearbySlotCrowdCase {
    const char* name{};
    SimPickNearbySlotCrowdRef unit_arg{};
    uint32_t slot{};
    uint32_t use_range{};
    SimPickNearbySlotCrowdRef units_u0_motion{};
    SimPickNearbySlotCrowdRef units_u0_live0{};
    SimPickNearbySlotCrowdRef units_u0_live1{};
    uint32_t units_u0_x{};
    uint32_t units_u0_z{};
    uint16_t units_u0_heading{};
    SimPickNearbySlotCrowdRef units_u0_def{};
    SimPickNearbySlotCrowdRef units_u0_owner{};
    uint8_t units_u0_seat{};
    uint32_t units_u0_flags{};
    SimPickNearbySlotCrowdRef units_u1_def{};
    uint32_t units_u1_flags{};
    SimPickNearbySlotCrowdRef units_u2_def{};
    uint32_t units_u2_flags{};
    SimPickNearbySlotCrowdRef units_u3_def{};
    uint32_t units_u3_flags{};
    SimPickNearbySlotCrowdRef units_u4_def{};
    uint32_t units_u4_flags{};
    SimPickNearbySlotCrowdRef units_u5_def{};
    uint32_t units_u5_flags{};
    SimPickNearbySlotCrowdRef units_u6_def{};
    uint32_t units_u6_flags{};
    SimPickNearbySlotCrowdRef units_u7_def{};
    uint32_t units_u7_flags{};
    SimPickNearbySlotCrowdRef units_u8_def{};
    uint32_t units_u8_flags{};
    SimPickNearbySlotCrowdRef units_u9_def{};
    uint32_t units_u9_flags{};
    SimPickNearbySlotCrowdRef units_u10_def{};
    uint32_t units_u10_flags{};
    SimPickNearbySlotCrowdRef units_u11_def{};
    uint32_t units_u11_flags{};
    SimPickNearbySlotCrowdRef units_u12_def{};
    uint32_t units_u12_flags{};
    SimPickNearbySlotCrowdRef units_u13_def{};
    uint32_t units_u13_flags{};
    SimPickNearbySlotCrowdRef units_u14_def{};
    uint32_t units_u14_flags{};
    SimPickNearbySlotCrowdRef units_u15_def{};
    uint32_t units_u15_flags{};
    SimPickNearbySlotCrowdRef units_u16_def{};
    uint32_t units_u16_flags{};
    SimPickNearbySlotCrowdRef units_u17_def{};
    uint32_t units_u17_flags{};
    SimPickNearbySlotCrowdRef units_u18_def{};
    uint32_t units_u18_flags{};
    SimPickNearbySlotCrowdRef units_u19_def{};
    uint32_t units_u19_flags{};
    SimPickNearbySlotCrowdRef units_u20_def{};
    uint32_t units_u20_flags{};
    SimPickNearbySlotCrowdRef units_u21_def{};
    uint32_t units_u21_flags{};
    SimPickNearbySlotCrowdRef units_u22_def{};
    uint32_t units_u22_flags{};
    SimPickNearbySlotCrowdRef units_u23_def{};
    uint32_t units_u23_flags{};
    SimPickNearbySlotCrowdRef units_u24_def{};
    uint32_t units_u24_flags{};
    SimPickNearbySlotCrowdRef units_u25_def{};
    uint32_t units_u25_flags{};
    SimPickNearbySlotCrowdRef units_u26_def{};
    uint32_t units_u26_flags{};
    SimPickNearbySlotCrowdRef units_u27_def{};
    uint32_t units_u27_flags{};
    SimPickNearbySlotCrowdRef units_u28_def{};
    uint32_t units_u28_flags{};
    SimPickNearbySlotCrowdRef units_u29_def{};
    uint32_t units_u29_flags{};
    SimPickNearbySlotCrowdRef units_u30_def{};
    uint32_t units_u30_flags{};
    SimPickNearbySlotCrowdRef units_u31_def{};
    uint32_t units_u31_flags{};
    SimPickNearbySlotCrowdRef units_u32_def{};
    uint32_t units_u32_flags{};
    SimPickNearbySlotCrowdRef units_u33_def{};
    uint32_t units_u33_flags{};
    SimPickNearbySlotCrowdRef units_u34_def{};
    uint32_t units_u34_flags{};
    SimPickNearbySlotCrowdRef units_u35_def{};
    uint32_t units_u35_flags{};
    SimPickNearbySlotCrowdRef units_u36_def{};
    uint32_t units_u36_flags{};
    SimPickNearbySlotCrowdRef units_u37_def{};
    uint32_t units_u37_flags{};
    SimPickNearbySlotCrowdRef units_u38_def{};
    uint32_t units_u38_flags{};
    SimPickNearbySlotCrowdRef units_u39_def{};
    uint32_t units_u39_flags{};
    SimPickNearbySlotCrowdRef units_u40_def{};
    uint32_t units_u40_flags{};
    SimPickNearbySlotCrowdRef units_u41_def{};
    uint32_t units_u41_flags{};
    SimPickNearbySlotCrowdRef units_u42_def{};
    uint32_t units_u42_flags{};
    SimPickNearbySlotCrowdRef units_u43_def{};
    uint32_t units_u43_flags{};
    SimPickNearbySlotCrowdRef units_u44_def{};
    uint32_t units_u44_flags{};
    SimPickNearbySlotCrowdRef units_u45_def{};
    uint32_t units_u45_flags{};
    SimPickNearbySlotCrowdRef units_u46_def{};
    uint32_t units_u46_flags{};
    SimPickNearbySlotCrowdRef units_u47_def{};
    uint32_t units_u47_flags{};
    SimPickNearbySlotCrowdRef units_u48_def{};
    uint32_t units_u48_flags{};
    SimPickNearbySlotCrowdRef units_u49_def{};
    uint32_t units_u49_flags{};
    SimPickNearbySlotCrowdRef units_u50_def{};
    uint32_t units_u50_flags{};
    SimPickNearbySlotCrowdRef units_u51_def{};
    uint32_t units_u51_flags{};
    uint16_t motion_marks{};
    uint32_t adef_traits{};
    uint32_t adef_caps{};
    uint32_t adef_special{};
    int16_t adef_sight{};
    uint16_t adef_turn{};
    int32_t adef_water{};
    int32_t adef_road{};
    SimPickNearbySlotCrowdRef adef_cat0{};
    SimPickNearbySlotCrowdRef adef_cat1{};
    SimPickNearbySlotCrowdRef adef_cat_self{};
    SimPickNearbySlotCrowdRef adef_weapon0{};
    SimPickNearbySlotCrowdRef adef_weapon1{};
    uint32_t tdef0_traits{};
    uint32_t tdef0_caps{};
    uint32_t tdef0_special{};
    uint32_t tdef1_traits{};
    uint32_t tdef1_caps{};
    uint32_t tdef1_special{};
    SimPickNearbySlotCrowdRef wdef0_beh{};
    uint32_t wdef0_flags{};
    SimPickNearbySlotCrowdRef wdef1_beh{};
    uint32_t wdef1_flags{};
    SimPickNearbySlotCrowdRef wlive0_beh{};
    uint32_t wlive0_flags{};
    SimPickNearbySlotCrowdRef wlive1_beh{};
    uint32_t wlive1_flags{};
    SimPickNearbySlotCrowdRef beh_vt{};
    uint32_t vt_extra{};
    uint32_t vt_stone{};
    uint32_t vt_freeze{};
    uint32_t vt_hold{};
    uint32_t owner_occupied{};
    uint8_t owner_status{};
    uint32_t cat_w[4]{};
    uint32_t catself_w[4]{};
    uint32_t cat1_w[4]{};
    SimPickNearbySlotCrowdRef glist_refs[64]{};
    uint8_t rdy_block{};
    SimPickNearbySlotCrowdRef rdyp_p{};
    uint32_t seedbox_state{};
    SimPickNearbySlotCrowdRef result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into sim_pick_nearby_slot_crowd_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SimPickNearbySlotCrowdCase sim_pick_nearby_slot_crowd_cases[] = {
    {"fifty-one candidates, none scored", {sim_pick_nearby_slot_crowd_units, 0}, 0u, 1u, {-1, 0}, {sim_pick_nearby_slot_crowd_wlive0, 0}, {sim_pick_nearby_slot_crowd_wlive1, 0}, 8388608u, 8388608u, 0u, {sim_pick_nearby_slot_crowd_adef, 0}, {sim_pick_nearby_slot_crowd_owner, 0}, 0u, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, {sim_pick_nearby_slot_crowd_tdef0, 0}, 16777216u, 0u, 0u, 0u, 0u, 0, 0u, 0, 0, {sim_pick_nearby_slot_crowd_cat, 0}, {sim_pick_nearby_slot_crowd_cat1, 0}, {sim_pick_nearby_slot_crowd_catself, 0}, {sim_pick_nearby_slot_crowd_wdef0, 0}, {sim_pick_nearby_slot_crowd_wdef1, 0}, 32768u, 0u, 0u, 32768u, 0u, 0u, {sim_pick_nearby_slot_crowd_beh, 0}, 0u, {sim_pick_nearby_slot_crowd_beh, 0}, 0u, {-1, 0}, 0u, {-1, 0}, 0u, {sim_pick_nearby_slot_crowd_vt, 0}, 4198656u, 4198672u, 4198688u, 4198704u, 1u, 1u, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u}, {{sim_pick_nearby_slot_crowd_units, 312}, {sim_pick_nearby_slot_crowd_units, 624}, {sim_pick_nearby_slot_crowd_units, 936}, {sim_pick_nearby_slot_crowd_units, 1248}, {sim_pick_nearby_slot_crowd_units, 1560}, {sim_pick_nearby_slot_crowd_units, 1872}, {sim_pick_nearby_slot_crowd_units, 2184}, {sim_pick_nearby_slot_crowd_units, 2496}, {sim_pick_nearby_slot_crowd_units, 2808}, {sim_pick_nearby_slot_crowd_units, 3120}, {sim_pick_nearby_slot_crowd_units, 3432}, {sim_pick_nearby_slot_crowd_units, 3744}, {sim_pick_nearby_slot_crowd_units, 4056}, {sim_pick_nearby_slot_crowd_units, 4368}, {sim_pick_nearby_slot_crowd_units, 4680}, {sim_pick_nearby_slot_crowd_units, 4992}, {sim_pick_nearby_slot_crowd_units, 5304}, {sim_pick_nearby_slot_crowd_units, 5616}, {sim_pick_nearby_slot_crowd_units, 5928}, {sim_pick_nearby_slot_crowd_units, 6240}, {sim_pick_nearby_slot_crowd_units, 6552}, {sim_pick_nearby_slot_crowd_units, 6864}, {sim_pick_nearby_slot_crowd_units, 7176}, {sim_pick_nearby_slot_crowd_units, 7488}, {sim_pick_nearby_slot_crowd_units, 7800}, {sim_pick_nearby_slot_crowd_units, 8112}, {sim_pick_nearby_slot_crowd_units, 8424}, {sim_pick_nearby_slot_crowd_units, 8736}, {sim_pick_nearby_slot_crowd_units, 9048}, {sim_pick_nearby_slot_crowd_units, 9360}, {sim_pick_nearby_slot_crowd_units, 9672}, {sim_pick_nearby_slot_crowd_units, 9984}, {sim_pick_nearby_slot_crowd_units, 10296}, {sim_pick_nearby_slot_crowd_units, 10608}, {sim_pick_nearby_slot_crowd_units, 10920}, {sim_pick_nearby_slot_crowd_units, 11232}, {sim_pick_nearby_slot_crowd_units, 11544}, {sim_pick_nearby_slot_crowd_units, 11856}, {sim_pick_nearby_slot_crowd_units, 12168}, {sim_pick_nearby_slot_crowd_units, 12480}, {sim_pick_nearby_slot_crowd_units, 12792}, {sim_pick_nearby_slot_crowd_units, 13104}, {sim_pick_nearby_slot_crowd_units, 13416}, {sim_pick_nearby_slot_crowd_units, 13728}, {sim_pick_nearby_slot_crowd_units, 14040}, {sim_pick_nearby_slot_crowd_units, 14352}, {sim_pick_nearby_slot_crowd_units, 14664}, {sim_pick_nearby_slot_crowd_units, 14976}, {sim_pick_nearby_slot_crowd_units, 15288}, {sim_pick_nearby_slot_crowd_units, 15600}, {sim_pick_nearby_slot_crowd_units, 15912}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 0u, {sim_pick_nearby_slot_crowd_rdy, 0}, 1u, {-1, 0}, true, 937186357u, 0, 354},
};
enum SimPickNearbySlotCrowdCalled : uint8_t { sim_pick_nearby_slot_crowd_calls_gather, sim_pick_nearby_slot_crowd_calls_range, sim_pick_nearby_slot_crowd_calls_damage, sim_pick_nearby_slot_crowd_calls_min_range, sim_pick_nearby_slot_crowd_calls_divisor, sim_pick_nearby_slot_crowd_calls_heading, sim_pick_nearby_slot_crowd_calls_release, sim_pick_nearby_slot_crowd_calls_extra, sim_pick_nearby_slot_crowd_calls_stone, sim_pick_nearby_slot_crowd_calls_freeze, sim_pick_nearby_slot_crowd_calls_hold };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SimPickNearbySlotCrowdCall {
    SimPickNearbySlotCrowdCalled called{};
    uint8_t argument_count{};
    SimPickNearbySlotCrowdRef arguments[5]{};
    SimPickNearbySlotCrowdRef result{};
};
inline constexpr SimPickNearbySlotCrowdCall sim_pick_nearby_slot_crowd_calls[] = {
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_range, 2, {{sim_pick_nearby_slot_crowd_units, 0}, {-1, 0}}, {-1, 100}},
    {sim_pick_nearby_slot_crowd_calls_gather, 5, {{-1, 0}, {sim_pick_nearby_slot_crowd_units, 104}, {-1, 100}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 9048}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 9048}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 9048}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 15600}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 15600}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 15600}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 9672}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 9672}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 9672}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 8424}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 8424}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 8424}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 3120}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 3120}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 3120}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 2808}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 2808}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 2808}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 7800}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 7800}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 7800}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 7176}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 7176}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 7176}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 13416}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 13416}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 13416}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 624}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 624}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 624}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 7488}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 7488}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 7488}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 1872}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 1872}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 1872}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 14040}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 14040}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 14040}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 3432}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 3432}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 3432}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 6864}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 6864}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 6864}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 3744}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 3744}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 3744}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 936}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 936}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 936}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 11232}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 11232}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 11232}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 9984}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 9984}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 9984}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 6552}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 6552}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 6552}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 15288}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 15288}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 15288}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 6240}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 6240}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 6240}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 13728}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 13728}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 13728}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 11544}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 11544}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 11544}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 15912}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 15912}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 15912}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 8112}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 8112}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 8112}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 12168}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 12168}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 12168}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 2184}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 2184}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 2184}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 2496}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 2496}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 2496}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 10608}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 10608}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 10608}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 1560}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 1560}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 1560}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 12792}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 12792}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 12792}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 13104}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 13104}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 13104}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 5928}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 5928}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 5928}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 14664}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 14664}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 14664}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 5616}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 5616}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 5616}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 10296}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 10296}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 10296}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 4992}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 4992}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 4992}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 4368}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 4368}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 4368}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 5304}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 5304}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 5304}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 14976}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 14976}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 14976}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 10920}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 10920}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 10920}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 4056}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 4056}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 4056}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 312}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 312}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 312}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 8736}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 8736}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 8736}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 12480}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 12480}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 12480}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 1248}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 1248}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 1248}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 4680}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 4680}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 4680}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 11856}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 11856}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 11856}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_extra, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_damage, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 14352}, {-1, 0}}, {-1, 1}},
    {sim_pick_nearby_slot_crowd_calls_stone, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_freeze, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_hold, 1, {{sim_pick_nearby_slot_crowd_beh, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_min_range, 3, {{sim_pick_nearby_slot_crowd_units, 0}, {sim_pick_nearby_slot_crowd_units, 14352}, {-1, 0}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_divisor, 1, {{sim_pick_nearby_slot_crowd_units, 14352}}, {-1, 0}},
    {sim_pick_nearby_slot_crowd_calls_release, 1, {{sim_pick_nearby_slot_crowd_glist, 0}}, {-1, 0}},
};
// End of reference cases mqkqwtxqkp.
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

void check_sum_weight_cases() {
    for (const auto& c : sum_weights_inside_radius_cases) {
        UnitScene scene(c);
        KingdomsUnit* primary[6] = {};
        SeatPicture picture{};
        load_list(picture.primary, primary, scene, c.list_refs, c.picture_begin, c.picture_end);
        picture.weights = c.weights_w;
        SeatPicture* seats[11] = {};
        seats[0] = &picture;
        seats[9] = &picture;
        seats[10] = &picture;
        const WorldPoint point{static_cast<int32_t>(c.point_x), 0, static_cast<int32_t>(c.point_z)};
        const int32_t sum =
            orders::sum_weights_inside_radius(static_cast<int32_t>(c.seat), point, c.radius, seats);
        OA_CHECK(sum == c.result);
        if (sum != c.result)
            std::fprintf(stderr, "sum_weights_inside_radius: %s\n", c.name);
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

/// Definitions of a yard case: the recorded traits, picked by the buffer a unit's definition
/// reference names.
struct YardWorld {
    KingdomsUnitDef defs[4]{};
    const KingdomsUnit* units = nullptr;
    int8_t unit_def[6]{};
    NearbyHooks hooks{};

    static const KingdomsUnitDef* on_def(void* ctx, const KingdomsUnit& unit) {
        auto* self = static_cast<YardWorld*>(ctx);
        return &self->defs[self->unit_def[&unit - self->units]];
    }
};

void check_yard_gather_cases() {
    for (const auto& c : gather_yard_cases) {
        GatherScene scene(c);
        YardWorld world;
        world.units = scene.units;
        world.hooks.context = &world;
        world.hooks.unit_definition = &YardWorld::on_def;
        const uint32_t traits[4] = {c.def0_traits, c.def1_traits, c.def2_traits, c.def3_traits};
        for (int def = 0; def < 4; ++def)
            world.defs[def].trait_flags = traits[def];
        const uint8_t activities[6] = OA_SIX(c, activity);
        const int8_t def_buffers[6] = {
            c.units_u0_def.buffer,
            c.units_u1_def.buffer,
            c.units_u2_def.buffer,
            c.units_u3_def.buffer,
            c.units_u4_def.buffer,
            c.units_u5_def.buffer
        };
        for (int unit = 0; unit < 6; ++unit) {
            scene.units[unit].activity = activities[unit];
            world.unit_def[unit] = static_cast<int8_t>(def_buffers[unit] - gather_yard_def0);
        }
        SeatPicture* seats[11] = {&scene.picture};
        seats[10] = &scene.picture;
        const WorldPoint point{static_cast<int32_t>(c.point_x), 0, static_cast<int32_t>(c.point_z)};
        orders::append_yard_units_inside_radius(
            static_cast<int32_t>(c.seat),
            point,
            static_cast<int32_t>(c.radius),
            scene.out,
            seats,
            world.hooks
        );
        check_gather_outcome(
            "append_yard_units_inside_radius", c, gather_yard_changes, gather_yard_store, scene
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
    for (const auto& c : read_picture_stored_dword_cases) {
        picture.stored_dword = static_cast<int32_t>(c.picture_v);
        OA_CHECK(orders::read_picture_stored_dword(0, seats) == c.result);
    }
    for (const auto& c : read_picture_second_list_flag_cases) {
        picture.second_list_flag = static_cast<int32_t>(c.picture_v);
        OA_CHECK(orders::read_picture_second_list_flag(0, seats) == c.result);
    }
    for (const auto& c : copy_picture_anchor_cases) {
        picture.anchor = WorldPoint{
            static_cast<int32_t>(c.picture_ax),
            static_cast<int32_t>(c.picture_ay),
            static_cast<int32_t>(c.picture_az)
        };
        WorldPoint out{1, 2, 3};
        orders::copy_picture_anchor(0, out, seats);
        // The recording wrote the three words into a buffer that started as 0xee bytes.
        uint8_t bytes[12];
        std::memset(bytes, 0xee, sizeof bytes);
        for (uint32_t index = 0; index < c.change_count; ++index) {
            const auto& change = copy_picture_anchor_changes[c.first_change + index];
            bytes[change.offset] = change.value;
        }
        WorldPoint expected{};
        std::memcpy(&expected, bytes, sizeof bytes);
        OA_CHECK(out.x == expected.x && out.y == expected.y && out.z == expected.z);
    }
    auto game = std::make_unique<KingdomsGame>();
    for (const auto& c : copy_picture_anchor_mirrored_cases) {
        picture.anchor = WorldPoint{
            static_cast<int32_t>(c.picture_ax),
            static_cast<int32_t>(c.picture_ay),
            static_cast<int32_t>(c.picture_az)
        };
        game->map_pixels_x = static_cast<int32_t>(c.game_width);
        WorldPoint out{
            static_cast<int32_t>(0xeeeeeeeeu),
            static_cast<int32_t>(0xeeeeeeeeu),
            static_cast<int32_t>(0xeeeeeeeeu)
        };
        orders::copy_picture_anchor_mirrored(0, static_cast<int32_t>(c.ignored), out, seats, *game);
        uint8_t bytes[12];
        std::memset(bytes, 0xee, sizeof bytes);
        for (uint32_t index = 0; index < c.change_count; ++index) {
            const auto& change = copy_picture_anchor_mirrored_changes[c.first_change + index];
            bytes[change.offset] = change.value;
        }
        WorldPoint expected{};
        std::memcpy(&expected, bytes, sizeof bytes);
        OA_CHECK(out.x == expected.x && out.y == expected.y && out.z == expected.z);
    }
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
    uint32_t asked_packed = 0;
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

    static uint8_t
    on_feature(void* ctx, SeatPicture&, const KingdomsUnitDef&, uint32_t packed, uint32_t& cell) {
        auto* self = static_cast<SnapWorld*>(ctx);
        self->feature_calls += 1;
        self->asked_packed = packed;
        self->asked_cell = cell;
        cell = self->written;
        return static_cast<uint8_t>(self->accept);
    }

    static uint8_t
    on_yard_cell(void* ctx, SeatPicture&, const KingdomsUnitDef&, uint32_t packed, uint32_t& cell) {
        auto* self = static_cast<SnapWorld*>(ctx);
        self->yard_calls += 1;
        self->asked_packed = packed;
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
        orders::snap_build_cell(
            static_cast<int32_t>(c.seat), c.packed, c.cell, definition, out, seats, world.hooks
        );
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
        OA_CHECK(world.asked_packed == static_cast<uint32_t>(call.arguments[2].offset));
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
    orders::append_yard_units_inside_radius(0, origin, 100, out, seats, world.hooks);
    OA_CHECK(out.count == 0);
    OA_CHECK(orders::any_unit_inside_radius(0, origin, 100, seats) == 0);
    OA_CHECK(orders::sum_weights_inside_radius(0, origin, 100, seats) == 0);
}

void check_limit_room() {
    KingdomsUnit unit = living();
    KingdomsUnit* src[1] = {&unit};
    SeatPicture picture = picture_with(src, 1, &SeatPicture::primary);
    auto storage = std::make_unique<KingdomsUnit*[]>(6000);
    NearbyUnitList out{storage.get(), 5000, 6000};
    SeatPicture* seats[11] = {&picture};
    WorldPoint origin{};
    orders::sim_insert_sorted(0, origin, 1, 0, out, seats);
    OA_CHECK(out.count == 5001);
    OA_CHECK(storage[5000] == &unit);
}

} // namespace

int main() {
    check_names();
    check_any_unit_cases();
    check_sum_weight_cases();
    check_insert_sorted_cases();
    check_third_list_cases();
    check_yard_gather_cases();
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
#ifndef _WIN32
    expect_program_end("missing: seat picture\n", abort_missing_picture);
    expect_program_end("not implemented: unit_definition\n", abort_unset_definition);
    expect_program_end("list full: nearby units\n", abort_full_list);
    expect_program_end("missing: player\n", abort_player);
    expect_program_end("missing: player\n", abort_player_after_last);
    expect_program_end("missing: search classes\n", abort_short_classes);
    expect_program_end("missing: seat picture\n", abort_seat_ten_picture);
    expect_program_end("missing: seat picture\n", abort_open_seat_ten);
    expect_program_end("missing: seat picture\n", abort_close_seat_ten);
    expect_program_end("list full: nearby units\n", abort_full_capacity);
    expect_program_end("list full: nearby units\n", abort_negative_count);
    expect_program_end("list full: nearby units\n", abort_no_store);
#endif
    return oa::test::check_exit_status();
}
