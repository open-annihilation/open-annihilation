// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The unit pool, the tallest ground along a line, a kill record, and the
// tick on which a seat's god is due. Expected values are the reference cases
// below, stated as literals.

#include "oa/kingdoms/sim/core.hpp"
#include "oa/kingdoms/sim/core/pool.hpp"
#include "oa/kingdoms/sim/core/units.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <span>
#include <type_traits>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsMatchSettings;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::core::pool::DeathHooks;
using oa::kingdoms::sim::core::pool::GodSchedule;
using oa::kingdoms::sim::core::pool::KillRecord;
using oa::kingdoms::sim::core::pool::PoolStorage;
using oa::kingdoms::sim::core::pool::SeatOrderHooks;
using oa::kingdoms::sim::core::pool::net_handle_unit_death;
using oa::kingdoms::sim::core::pool::sim_allocate_unit_pool;
using oa::kingdoms::sim::core::pool::sim_compare_seat_for_pool;
using oa::kingdoms::sim::core::pool::sim_free_unit_pool;
using oa::kingdoms::sim::core::pool::sim_kill_every_live_unit;
using oa::kingdoms::sim::core::pool::sim_kill_live_units_of_type;
using oa::kingdoms::sim::core::pool::sim_kill_units_on_playing_seats;
using oa::kingdoms::sim::core::pool::sim_max_height_along_line;
using oa::kingdoms::sim::core::pool::sim_once_at_marked_tick;
using oa::kingdoms::sim::map::MapPlot;
namespace units = oa::kingdoms::sim::core::units;
namespace pool = oa::kingdoms::sim::core::pool;

/// Bytes of one unit record, as the reference cases lay units out.
constexpr uint32_t unit_bytes = 0x138;

/// Bytes of one seat record, and where the seats start in the match.
constexpr uint32_t seat_bytes = 0x110;
constexpr uint32_t seats_at = 0x2404;

/// Where the reference cases place their buffers: the first at 0x38001000,
/// each next one after the size of the one before, rounded up with a gap.
constexpr uint32_t first_buffer = 0x38001000u;

constexpr uint32_t next_buffer(uint32_t at, uint32_t size) {
    return at + ((size + 0x10fu) & ~0xffu);
}

static_assert(sizeof(KingdomsUnit) == unit_bytes);
static_assert(sizeof(KingdomsPlayer) == seat_bytes);

/// A match is too large for the stack.
std::unique_ptr<KingdomsGame> fresh_game() {
    return std::make_unique<KingdomsGame>();
}

std::byte* bytes_of(void* object) {
    return static_cast<std::byte*>(object);
}

uint32_t read32(const std::byte* at) {
    uint32_t value = 0;
    std::memcpy(&value, at, sizeof value);
    return value;
}

void write32(std::byte* at, uint32_t value) {
    std::memcpy(at, &value, sizeof value);
}

void write16(std::byte* at, uint16_t value) {
    std::memcpy(at, &value, sizeof value);
}

/// One call the routine made, in the reference cases' form: which routine,
/// each argument as a buffer and offset (or -1 and a plain number), and the
/// value returned.
struct Seen {
    int called = -1;
    int count = 0;
    int8_t buffer[9]{};
    int64_t offset[9]{};
};

struct SeenLog {
    Seen calls[64]{};
    int count = 0;

    Seen& add(int called) {
        if (count >= 64) {
            std::fprintf(stderr, "call log full\n");
            std::abort();
        }
        Seen& seen = calls[count++];
        seen.called = called;
        return seen;
    }
};

void put(Seen& seen, int8_t buffer, int64_t offset) {
    seen.buffer[seen.count] = buffer;
    seen.offset[seen.count] = offset;
    ++seen.count;
}

void put_number(Seen& seen, uint32_t value) {
    put(seen, -1, static_cast<int64_t>(value));
}

/// Checks the log against the recorded calls. Arguments of the program's
/// own data (the callback names) are not compared.
template <typename Call>
void expect_calls(const SeenLog& log, std::span<const Call> want, const char* name) {
    OA_CHECK(log.count == static_cast<int>(want.size()));
    if (log.count != static_cast<int>(want.size())) {
        std::fprintf(stderr, "  %s: %d calls, want %zu\n", name, log.count, want.size());
        return;
    }
    for (std::size_t k = 0; k < want.size(); ++k) {
        const Seen& seen = log.calls[k];
        const Call& call = want[k];
        bool same = seen.called == static_cast<int>(call.called) &&
                    seen.count == static_cast<int>(call.argument_count);
        for (int a = 0; same && a < seen.count; ++a) {
            if (call.arguments[a].buffer == -3) {
                continue;
            }
            same = seen.buffer[a] == call.arguments[a].buffer &&
                   seen.offset[a] == call.arguments[a].offset;
        }
        OA_CHECK(same);
        if (!same) {
            std::fprintf(stderr, "  %s: call %zu differs\n", name, k);
        }
    }
}

/// The recorded call results of one routine, handed out in order.
template <typename Call>
struct Answers {
    std::span<const Call> calls{};
    int called = -1;
    std::size_t next = 0;

    int64_t take() {
        while (next < calls.size() && static_cast<int>(calls[next].called) != called) {
            ++next;
        }
        if (next >= calls.size()) {
            return 0;
        }
        return calls[next++].result.offset;
    }
};

template <typename Change>
void apply_changes(std::byte* image, int8_t buffer, std::span<const Change> changes) {
    for (const Change& change : changes) {
        if (change.buffer == buffer) {
            image[change.offset] = static_cast<std::byte>(change.value);
        }
    }
}

template <typename Change>
bool changed_any(int8_t buffer, uint32_t from, uint32_t size, std::span<const Change> changes) {
    for (const Change& change : changes) {
        if (change.buffer == buffer && change.offset >= from && change.offset < from + size) {
            return true;
        }
    }
    return false;
}

// The god gate ------------------------------------------------------------

// clang-format off
// Reference cases, generated: set mmtjmvtsrk, 5 cases. Do not edit by hand.
enum GodTickBuffer : int8_t { god_tick_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GodTickRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GodTickCase {
    const char* name{};
    uint32_t seat{};
    uint32_t game_sim_tick{};
    GodTickRef match{};
    uint8_t mark0{};
    uint8_t mark1{};
    uint8_t mark2{};
    uint8_t mark3{};
    uint8_t mark4{};
    uint8_t mark5{};
    uint8_t mark6{};
    uint8_t mark7{};
    uint8_t mark8{};
    uint8_t mark9{};
    uint16_t second{};
    uint8_t result{};
    bool mark0_written{};
    uint8_t mark0_after{};
    bool mark1_written{};
    uint8_t mark1_after{};
    bool mark2_written{};
    uint8_t mark2_after{};
    bool mark3_written{};
    uint8_t mark3_after{};
    bool mark4_written{};
    uint8_t mark4_after{};
    bool mark5_written{};
    uint8_t mark5_after{};
    bool mark6_written{};
    uint8_t mark6_after{};
    bool mark7_written{};
    uint8_t mark7_after{};
    bool mark8_written{};
    uint8_t mark8_after{};
    bool mark9_written{};
    uint8_t mark9_after{};
    bool second_written{};
    uint16_t second_after{};
};
inline constexpr GodTickCase god_tick_cases[] = {
    {"second 255 at its tick", 3u, 7650u, {god_tick_game, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 255u, 1u, false, 0, false, 0, false, 0, true, 1u, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0},
    {"second 0", 2u, 0u, {god_tick_game, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0},
    {"one tick early", 9u, 1199u, {god_tick_game, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 40u, 0u, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0},
    {"seat 10 low byte set", 10u, 15390u, {god_tick_game, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 513u, 0u, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0},
    {"second 1", 0u, 30u, {god_tick_game, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, true, 1u, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0},
};
// End of reference cases mmtjmvtsrk.
// clang-format on

/// The schedule each case started from: the second, then the ten marks.
struct GodInput {
    uint16_t second{};
    uint8_t marks[10]{};
};

constexpr GodInput god_inputs[] = {
    {255u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}},
    {0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}},
    {40u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}},
    {513u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}},
    {1u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}},
};

constexpr bool GodTickCase::* god_mark_written[10] = {
    &GodTickCase::mark0_written,
    &GodTickCase::mark1_written,
    &GodTickCase::mark2_written,
    &GodTickCase::mark3_written,
    &GodTickCase::mark4_written,
    &GodTickCase::mark5_written,
    &GodTickCase::mark6_written,
    &GodTickCase::mark7_written,
    &GodTickCase::mark8_written,
    &GodTickCase::mark9_written
};
constexpr uint8_t GodTickCase::* god_mark_after[10] = {
    &GodTickCase::mark0_after,
    &GodTickCase::mark1_after,
    &GodTickCase::mark2_after,
    &GodTickCase::mark3_after,
    &GodTickCase::mark4_after,
    &GodTickCase::mark5_after,
    &GodTickCase::mark6_after,
    &GodTickCase::mark7_after,
    &GodTickCase::mark8_after,
    &GodTickCase::mark9_after
};

void check_god() {
    static_assert(std::size(god_inputs) == std::size(god_tick_cases));
    std::unique_ptr<KingdomsGame> game = fresh_game();
    for (std::size_t k = 0; k < std::size(god_tick_cases); ++k) {
        const GodTickCase& c = god_tick_cases[k];
        const GodInput& in = god_inputs[k];
        game->sim_tick = c.game_sim_tick;
        GodSchedule schedule{};
        std::memcpy(schedule.placed, in.marks, sizeof schedule.placed);
        schedule.second = in.second;
        const uint8_t result =
            sim_once_at_marked_tick(*game, schedule, static_cast<uint8_t>(c.seat));
        OA_CHECK(result == c.result);
        for (int mark = 0; mark < 10; ++mark) {
            const uint8_t want =
                c.*god_mark_written[mark] ? c.*god_mark_after[mark] : in.marks[mark];
            OA_CHECK(schedule.placed[mark] == want);
        }
        // A recorded second states only the byte the call wrote; the other byte reads 0.
        for (int shift = 0; shift < 16; shift += 8) {
            const auto written = static_cast<uint8_t>(c.second_after >> shift);
            const auto was = static_cast<uint8_t>(in.second >> shift);
            const auto now = static_cast<uint8_t>(schedule.second >> shift);
            OA_CHECK(now == (c.second_written && written != 0 ? written : was));
        }
    }
}

// The seat order ------------------------------------------------------------

// clang-format off
// Reference cases, generated: set mgyxwqypyy, 3 cases. Do not edit by hand.
enum SeatOrderBuffer : int8_t { seat_order_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SeatOrderRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SeatOrderCase {
    const char* name{};
    SeatOrderRef left{};
    SeatOrderRef right{};
    uint32_t game_id0{};
    uint32_t game_id1{};
    uint32_t game_id2{};
    uint32_t game_id3{};
    uint32_t game_id4{};
    uint32_t game_id5{};
    uint32_t game_id6{};
    uint32_t game_id7{};
    uint32_t game_id8{};
    uint32_t game_id9{};
    uint32_t game_id10{};
    SeatOrderRef match{};
    uint8_t result{};
    /// Index into seat_order_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SeatOrderCase seat_order_cases[] = {
    {"mode 3 smaller id", {seat_order_game, 9220}, {seat_order_game, 9492}, 5u, 9u, 5u, 4294967295u, 0u, 2147483648u, 7u, 7u, 1u, 2u, 3u, {seat_order_game, 0}, 1u, 0, 1},
    {"mode 4 first and last", {seat_order_game, 9220}, {seat_order_game, 11940}, 5u, 9u, 5u, 4294967295u, 0u, 2147483648u, 7u, 7u, 1u, 2u, 3u, {seat_order_game, 0}, 1u, 1, 1},
    {"drawn 9", {seat_order_game, 11124}, {seat_order_game, 11124}, 5u, 0u, 5u, 0u, 5u, 4294967295u, 638019485u, 5u, 5u, 0u, 4294967295u, {seat_order_game, 0}, 0u, 2, 1},
};
enum SeatOrderCalled : uint8_t { seat_order_calls_mode };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SeatOrderCall {
    SeatOrderCalled called{};
    uint8_t argument_count{};
    SeatOrderRef arguments[1]{};
    SeatOrderRef result{};
};
inline constexpr SeatOrderCall seat_order_calls[] = {
    {seat_order_calls_mode, 1, {{-1, 0}}, {-1, 3}},
    {seat_order_calls_mode, 1, {{-1, 0}}, {-1, 4}},
    {seat_order_calls_mode, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases mgyxwqypyy.
// clang-format on

struct ModeAnswer {
    int32_t mode = 0;
    int calls = 0;
};

int32_t answer_mode(void* context) {
    auto& answer = *static_cast<ModeAnswer*>(context);
    ++answer.calls;
    return answer.mode;
}

constexpr uint32_t SeatOrderCase::* seat_order_ids[11] = {
    &SeatOrderCase::game_id0,
    &SeatOrderCase::game_id1,
    &SeatOrderCase::game_id2,
    &SeatOrderCase::game_id3,
    &SeatOrderCase::game_id4,
    &SeatOrderCase::game_id5,
    &SeatOrderCase::game_id6,
    &SeatOrderCase::game_id7,
    &SeatOrderCase::game_id8,
    &SeatOrderCase::game_id9,
    &SeatOrderCase::game_id10
};

void check_compare() {
    std::unique_ptr<KingdomsGame> game = fresh_game();
    for (const SeatOrderCase& c : seat_order_cases) {
        for (int row = 0; row < 11; ++row) {
            game->players[row].directplay_id = c.*seat_order_ids[row];
        }
        ModeAnswer answer{};
        answer.mode = static_cast<int32_t>(seat_order_calls[c.first_call].result.offset);
        const SeatOrderHooks hooks{&answer, answer_mode};
        const auto left = static_cast<std::size_t>((c.left.offset - seats_at) / seat_bytes);
        const auto right = static_cast<std::size_t>((c.right.offset - seats_at) / seat_bytes);
        const bool first =
            sim_compare_seat_for_pool(*game, game->players[left], game->players[right], hooks);
        OA_CHECK((first ? 1u : 0u) == c.result);
        OA_CHECK(answer.calls == static_cast<int>(c.call_count));
    }
}

// The line ------------------------------------------------------------------

// clang-format off
// Reference cases, generated: set sqhxrnnxqz, 8 cases. Do not edit by hand.
enum LineHeightBuffer : int8_t { line_height_game, line_height_features, line_height_units, line_height_defs, line_height_plots };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LineHeightRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LineHeightCase {
    const char* name{};
    uint32_t x0{};
    uint32_t y0{};
    uint32_t z0{};
    uint32_t x1{};
    uint32_t y1{};
    uint32_t z1{};
    LineHeightRef game_begin{};
    LineHeightRef game_end{};
    LineHeightRef game_features{};
    uint8_t features_h0{};
    uint8_t features_h1{};
    uint8_t features_h2{};
    uint8_t features_h3{};
    uint8_t features_h4{};
    uint8_t features_h5{};
    uint8_t features_h6{};
    uint8_t features_h7{};
    uint32_t units_u0_flags{};
    LineHeightRef units_u0_def{};
    uint32_t units_u0_y{};
    uint32_t units_u1_flags{};
    LineHeightRef units_u1_def{};
    uint32_t units_u1_y{};
    uint32_t units_u2_flags{};
    LineHeightRef units_u2_def{};
    uint32_t units_u2_y{};
    uint32_t units_u3_flags{};
    LineHeightRef units_u3_def{};
    uint32_t units_u3_y{};
    uint32_t units_u4_flags{};
    LineHeightRef units_u4_def{};
    uint32_t units_u4_y{};
    uint32_t units_u5_flags{};
    LineHeightRef units_u5_def{};
    uint32_t units_u5_y{};
    uint32_t units_u6_flags{};
    LineHeightRef units_u6_def{};
    uint32_t units_u6_y{};
    uint32_t units_u7_flags{};
    LineHeightRef units_u7_def{};
    uint32_t units_u7_y{};
    uint32_t defs_extent0{};
    uint32_t defs_extent1{};
    LineHeightRef match{};
    int32_t result{};
    /// Index into line_height_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr LineHeightCase line_height_cases[] = {
    {"flat line along x", 3145728u, 0u, 5242880u, 20971520u, 0u, 5242880u, {line_height_units, 0}, {line_height_units, 1560}, {line_height_features, 0}, 10u, 20u, 30u, 40u, 50u, 60u, 70u, 80u, 16777216u, {line_height_defs, 0}, 1048576u, 16777216u, {line_height_defs, 1024}, 327680u, 16777216u, {line_height_defs, 0}, 0u, 16777216u, {line_height_defs, 1024}, 2097152u, 16777216u, {line_height_defs, 0}, 8323072u, 16777216u, {line_height_defs, 1024}, 65536u, 0u, {line_height_defs, 0}, 0u, 0u, {line_height_defs, 0}, 0u, 65536u, 131072u, {line_height_game, 0}, 279, 0, 19},
    {"long line ending on the map", 3222274047u, 0u, 5242880u, 1048576u, 0u, 9437184u, {line_height_units, 0}, {line_height_units, 1560}, {line_height_features, 0}, 10u, 20u, 30u, 40u, 50u, 60u, 70u, 80u, 16777216u, {line_height_defs, 0}, 1048576u, 16777216u, {line_height_defs, 1024}, 327680u, 16777216u, {line_height_defs, 0}, 0u, 16777216u, {line_height_defs, 1024}, 2097152u, 16777216u, {line_height_defs, 0}, 8323072u, 16777216u, {line_height_defs, 1024}, 65536u, 0u, {line_height_defs, 0}, 0u, 0u, {line_height_defs, 0}, 0u, 65536u, 131072u, {line_height_game, 0}, 239, 19, 1026},
    {"tall unit just past the pool", 1048576u, 0u, 1048576u, 26214400u, 0u, 12582912u, {line_height_units, 0}, {line_height_units, 312}, {line_height_features, 0}, 10u, 20u, 30u, 40u, 50u, 60u, 70u, 80u, 16777216u, {line_height_defs, 0}, 0u, 16777216u, {line_height_defs, 0}, 0u, 16777216u, {line_height_defs, 0}, 2130706432u, 16777216u, {line_height_defs, 0}, 0u, 16777216u, {line_height_defs, 0}, 0u, 16777216u, {line_height_defs, 0}, 0u, 16777216u, {line_height_defs, 0}, 0u, 16777216u, {line_height_defs, 0}, 0u, 65536u, 131072u, {line_height_game, 0}, 296, 1045, 26},
    {"seven cells down", 4194304u, 0u, 41943040u, 9437184u, 0u, 34603008u, {line_height_units, 0}, {line_height_units, 1560}, {line_height_features, 0}, 10u, 20u, 30u, 40u, 50u, 60u, 70u, 80u, 16777216u, {line_height_defs, 0}, 1048576u, 16777216u, {line_height_defs, 1024}, 327680u, 16777216u, {line_height_defs, 0}, 0u, 16777216u, {line_height_defs, 1024}, 2097152u, 16777216u, {line_height_defs, 0}, 8323072u, 16777216u, {line_height_defs, 1024}, 65536u, 0u, {line_height_defs, 0}, 0u, 0u, {line_height_defs, 0}, 0u, 65536u, 131072u, {line_height_game, 0}, 301, 1071, 9},
    {"drawn 0", 63077938u, 3992199464u, 62147316u, 71446275u, 417103020u, 32072651u, {line_height_units, 0}, {line_height_units, 936}, {line_height_features, 0}, 0u, 127u, 0u, 0u, 0u, 128u, 0u, 127u, 0u, {line_height_defs, 0}, 48602303u, 3536244534u, {line_height_defs, 0}, 0u, 16777216u, {line_height_defs, 0}, 897803921u, 16777216u, {line_height_defs, 0}, 6554490u, 0u, {line_height_defs, 0}, 0u, 0u, {line_height_defs, 0}, 0u, 0u, {line_height_defs, 0}, 0u, 0u, {line_height_defs, 0}, 0u, 2849307u, 0u, {line_height_game, 0}, 13742, 1080, 30},
    {"drawn 3", 4290741002u, 1864308075u, 55574528u, 4283762222u, 3921420895u, 82370434u, {line_height_units, 0}, {line_height_units, 1248}, {line_height_features, 0}, 128u, 0u, 0u, 128u, 0u, 128u, 0u, 127u, 16777216u, {line_height_defs, 1024}, 0u, 16777216u, {line_height_defs, 1024}, 0u, 0u, {line_height_defs, 0}, 3023042165u, 0u, {line_height_defs, 0}, 0u, 2130648683u, {line_height_defs, 0}, 1838828u, 0u, {line_height_defs, 0}, 0u, 0u, {line_height_defs, 0}, 0u, 0u, {line_height_defs, 0}, 0u, 1131807662u, 726774u, {line_height_game, 0}, 0, 1110, 27},
    {"drawn 4", 1433768u, 2717456036u, 7352006u, 4277706085u, 173276852u, 4277010824u, {line_height_units, 0}, {line_height_units, 312}, {line_height_features, 0}, 255u, 0u, 128u, 0u, 0u, 0u, 0u, 0u, 0u, {line_height_defs, 1024}, 0u, 16777216u, {line_height_defs, 1024}, 0u, 0u, {line_height_defs, 0}, 0u, 0u, {line_height_defs, 0}, 0u, 0u, {line_height_defs, 0}, 0u, 0u, {line_height_defs, 0}, 0u, 0u, {line_height_defs, 0}, 0u, 0u, {line_height_defs, 0}, 0u, 883265u, 2147418112u, {line_height_game, 0}, 252, 1137, 26},
    {"drawn 26", 32502520u, 676322413u, 29681766u, 22955880u, 4269815445u, 29681766u, {line_height_units, 0}, {line_height_units, 312}, {line_height_features, 0}, 127u, 127u, 128u, 255u, 127u, 0u, 0u, 0u, 16777216u, {line_height_defs, 1024}, 0u, 0u, {line_height_defs, 1024}, 0u, 0u, {line_height_defs, 0}, 0u, 0u, {line_height_defs, 0}, 0u, 0u, {line_height_defs, 0}, 0u, 0u, {line_height_defs, 0}, 0u, 0u, {line_height_defs, 0}, 0u, 0u, {line_height_defs, 0}, 0u, 939493018u, 2147418112u, {line_height_game, 0}, 352, 1163, 11},
};
enum LineHeightCalled : uint8_t { line_height_calls_plot };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LineHeightCall {
    LineHeightCalled called{};
    uint8_t argument_count{};
    LineHeightRef arguments[2]{};
    LineHeightRef result{};
};
inline constexpr LineHeightCall line_height_calls[] = {
    {line_height_calls_plot, 2, {{-1, 3}, {-1, 5}}, {line_height_plots, 0}},
    {line_height_calls_plot, 2, {{-1, 3}, {-1, 5}}, {line_height_plots, 0}},
    {line_height_calls_plot, 2, {{-1, 4}, {-1, 5}}, {line_height_plots, 16}},
    {line_height_calls_plot, 2, {{-1, 5}, {-1, 5}}, {line_height_plots, 32}},
    {line_height_calls_plot, 2, {{-1, 6}, {-1, 5}}, {line_height_plots, 48}},
    {line_height_calls_plot, 2, {{-1, 7}, {-1, 5}}, {line_height_plots, 64}},
    {line_height_calls_plot, 2, {{-1, 8}, {-1, 5}}, {line_height_plots, 80}},
    {line_height_calls_plot, 2, {{-1, 9}, {-1, 5}}, {line_height_plots, 96}},
    {line_height_calls_plot, 2, {{-1, 10}, {-1, 5}}, {line_height_plots, 112}},
    {line_height_calls_plot, 2, {{-1, 11}, {-1, 5}}, {line_height_plots, 128}},
    {line_height_calls_plot, 2, {{-1, 12}, {-1, 5}}, {line_height_plots, 144}},
    {line_height_calls_plot, 2, {{-1, 13}, {-1, 5}}, {line_height_plots, 160}},
    {line_height_calls_plot, 2, {{-1, 14}, {-1, 5}}, {line_height_plots, 176}},
    {line_height_calls_plot, 2, {{-1, 15}, {-1, 5}}, {line_height_plots, 192}},
    {line_height_calls_plot, 2, {{-1, 16}, {-1, 5}}, {line_height_plots, 208}},
    {line_height_calls_plot, 2, {{-1, 17}, {-1, 5}}, {line_height_plots, 224}},
    {line_height_calls_plot, 2, {{-1, 18}, {-1, 5}}, {line_height_plots, 240}},
    {line_height_calls_plot, 2, {{-1, 19}, {-1, 5}}, {line_height_plots, 256}},
    {line_height_calls_plot, 2, {{-1, 19}, {-1, 5}}, {line_height_plots, 256}},
    {line_height_calls_plot, 2, {{-1, 4294966273}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966274}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966275}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966276}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966277}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966278}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966279}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966280}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966281}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966282}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966283}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966284}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966285}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966286}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966287}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966288}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966289}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966290}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966291}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966292}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966293}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966294}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966295}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966296}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966297}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966298}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966299}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966300}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966301}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966302}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966303}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966304}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966305}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966306}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966307}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966308}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966309}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966310}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966311}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966312}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966313}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966314}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966315}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966316}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966317}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966318}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966319}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966320}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966321}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966322}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966323}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966324}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966325}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966326}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966327}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966328}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966329}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966330}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966331}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966332}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966333}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966334}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966335}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966336}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966337}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966338}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966339}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966340}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966341}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966342}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966343}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966344}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966345}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966346}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966347}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966348}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966349}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966350}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966351}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966352}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966353}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966354}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966355}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966356}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966357}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966358}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966359}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966360}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966361}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966362}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966363}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966364}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966365}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966366}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966367}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966368}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966369}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966370}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966371}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966372}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966373}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966374}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966375}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966376}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966377}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966378}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966379}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966380}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966381}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966382}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966383}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966384}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966385}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966386}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966387}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966388}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966389}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966390}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966391}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966392}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966393}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966394}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966395}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966396}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966397}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966398}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966399}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966400}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966401}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966402}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966403}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966404}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966405}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966406}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966407}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966408}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966409}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966410}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966411}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966412}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966413}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966414}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966415}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966416}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966417}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966418}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966419}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966420}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966421}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966422}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966423}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966424}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966425}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966426}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966427}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966428}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966429}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966430}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966431}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966432}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966433}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966434}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966435}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966436}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966437}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966438}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966439}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966440}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966441}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966442}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966443}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966444}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966445}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966446}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966447}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966448}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966449}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966450}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966451}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966452}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966453}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966454}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966455}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966456}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966457}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966458}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966459}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966460}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966461}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966462}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966463}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966464}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966465}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966466}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966467}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966468}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966469}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966470}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966471}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966472}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966473}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966474}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966475}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966476}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966477}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966478}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966479}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966480}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966481}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966482}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966483}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966484}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966485}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966486}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966487}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966488}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966489}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966490}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966491}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966492}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966493}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966494}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966495}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966496}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966497}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966498}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966499}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966500}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966501}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966502}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966503}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966504}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966505}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966506}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966507}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966508}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966509}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966510}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966511}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966512}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966513}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966514}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966515}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966516}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966517}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966518}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966519}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966520}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966521}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966522}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966523}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966524}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966525}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966526}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966527}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966528}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966529}, {-1, 5}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966530}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966531}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966532}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966533}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966534}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966535}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966536}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966537}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966538}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966539}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966540}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966541}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966542}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966543}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966544}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966545}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966546}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966547}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966548}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966549}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966550}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966551}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966552}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966553}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966554}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966555}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966556}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966557}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966558}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966559}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966560}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966561}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966562}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966563}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966564}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966565}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966566}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966567}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966568}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966569}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966570}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966571}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966572}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966573}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966574}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966575}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966576}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966577}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966578}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966579}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966580}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966581}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966582}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966583}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966584}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966585}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966586}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966587}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966588}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966589}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966590}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966591}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966592}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966593}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966594}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966595}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966596}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966597}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966598}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966599}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966600}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966601}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966602}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966603}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966604}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966605}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966606}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966607}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966608}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966609}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966610}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966611}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966612}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966613}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966614}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966615}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966616}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966617}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966618}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966619}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966620}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966621}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966622}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966623}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966624}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966625}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966626}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966627}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966628}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966629}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966630}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966631}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966632}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966633}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966634}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966635}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966636}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966637}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966638}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966639}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966640}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966641}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966642}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966643}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966644}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966645}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966646}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966647}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966648}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966649}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966650}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966651}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966652}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966653}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966654}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966655}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966656}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966657}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966658}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966659}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966660}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966661}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966662}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966663}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966664}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966665}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966666}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966667}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966668}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966669}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966670}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966671}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966672}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966673}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966674}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966675}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966676}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966677}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966678}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966679}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966680}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966681}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966682}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966683}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966684}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966685}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966686}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966687}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966688}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966689}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966690}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966691}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966692}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966693}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966694}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966695}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966696}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966697}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966698}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966699}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966700}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966701}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966702}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966703}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966704}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966705}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966706}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966707}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966708}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966709}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966710}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966711}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966712}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966713}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966714}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966715}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966716}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966717}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966718}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966719}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966720}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966721}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966722}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966723}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966724}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966725}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966726}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966727}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966728}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966729}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966730}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966731}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966732}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966733}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966734}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966735}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966736}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966737}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966738}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966739}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966740}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966741}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966742}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966743}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966744}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966745}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966746}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966747}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966748}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966749}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966750}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966751}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966752}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966753}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966754}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966755}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966756}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966757}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966758}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966759}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966760}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966761}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966762}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966763}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966764}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966765}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966766}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966767}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966768}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966769}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966770}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966771}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966772}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966773}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966774}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966775}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966776}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966777}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966778}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966779}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966780}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966781}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966782}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966783}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966784}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966785}, {-1, 6}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966786}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966787}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966788}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966789}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966790}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966791}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966792}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966793}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966794}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966795}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966796}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966797}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966798}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966799}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966800}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966801}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966802}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966803}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966804}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966805}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966806}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966807}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966808}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966809}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966810}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966811}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966812}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966813}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966814}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966815}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966816}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966817}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966818}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966819}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966820}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966821}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966822}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966823}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966824}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966825}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966826}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966827}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966828}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966829}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966830}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966831}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966832}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966833}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966834}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966835}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966836}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966837}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966838}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966839}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966840}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966841}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966842}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966843}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966844}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966845}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966846}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966847}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966848}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966849}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966850}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966851}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966852}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966853}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966854}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966855}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966856}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966857}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966858}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966859}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966860}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966861}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966862}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966863}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966864}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966865}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966866}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966867}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966868}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966869}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966870}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966871}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966872}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966873}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966874}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966875}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966876}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966877}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966878}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966879}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966880}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966881}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966882}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966883}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966884}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966885}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966886}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966887}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966888}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966889}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966890}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966891}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966892}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966893}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966894}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966895}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966896}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966897}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966898}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966899}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966900}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966901}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966902}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966903}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966904}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966905}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966906}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966907}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966908}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966909}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966910}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966911}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966912}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966913}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966914}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966915}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966916}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966917}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966918}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966919}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966920}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966921}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966922}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966923}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966924}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966925}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966926}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966927}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966928}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966929}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966930}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966931}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966932}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966933}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966934}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966935}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966936}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966937}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966938}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966939}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966940}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966941}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966942}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966943}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966944}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966945}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966946}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966947}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966948}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966949}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966950}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966951}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966952}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966953}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966954}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966955}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966956}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966957}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966958}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966959}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966960}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966961}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966962}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966963}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966964}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966965}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966966}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966967}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966968}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966969}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966970}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966971}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966972}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966973}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966974}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966975}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966976}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966977}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966978}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966979}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966980}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966981}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966982}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966983}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966984}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966985}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966986}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966987}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966988}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966989}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966990}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966991}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966992}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966993}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966994}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966995}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966996}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966997}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966998}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294966999}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967000}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967001}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967002}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967003}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967004}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967005}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967006}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967007}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967008}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967009}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967010}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967011}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967012}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967013}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967014}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967015}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967016}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967017}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967018}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967019}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967020}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967021}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967022}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967023}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967024}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967025}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967026}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967027}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967028}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967029}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967030}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967031}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967032}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967033}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967034}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967035}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967036}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967037}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967038}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967039}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967040}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967041}, {-1, 7}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967042}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967043}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967044}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967045}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967046}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967047}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967048}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967049}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967050}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967051}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967052}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967053}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967054}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967055}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967056}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967057}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967058}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967059}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967060}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967061}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967062}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967063}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967064}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967065}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967066}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967067}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967068}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967069}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967070}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967071}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967072}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967073}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967074}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967075}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967076}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967077}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967078}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967079}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967080}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967081}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967082}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967083}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967084}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967085}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967086}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967087}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967088}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967089}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967090}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967091}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967092}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967093}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967094}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967095}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967096}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967097}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967098}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967099}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967100}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967101}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967102}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967103}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967104}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967105}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967106}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967107}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967108}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967109}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967110}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967111}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967112}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967113}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967114}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967115}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967116}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967117}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967118}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967119}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967120}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967121}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967122}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967123}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967124}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967125}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967126}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967127}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967128}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967129}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967130}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967131}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967132}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967133}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967134}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967135}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967136}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967137}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967138}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967139}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967140}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967141}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967142}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967143}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967144}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967145}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967146}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967147}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967148}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967149}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967150}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967151}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967152}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967153}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967154}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967155}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967156}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967157}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967158}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967159}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967160}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967161}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967162}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967163}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967164}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967165}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967166}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967167}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967168}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967169}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967170}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967171}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967172}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967173}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967174}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967175}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967176}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967177}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967178}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967179}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967180}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967181}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967182}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967183}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967184}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967185}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967186}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967187}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967188}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967189}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967190}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967191}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967192}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967193}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967194}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967195}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967196}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967197}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967198}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967199}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967200}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967201}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967202}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967203}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967204}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967205}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967206}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967207}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967208}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967209}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967210}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967211}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967212}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967213}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967214}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967215}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967216}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967217}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967218}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967219}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967220}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967221}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967222}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967223}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967224}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967225}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967226}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967227}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967228}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967229}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967230}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967231}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967232}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967233}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967234}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967235}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967236}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967237}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967238}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967239}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967240}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967241}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967242}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967243}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967244}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967245}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967246}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967247}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967248}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967249}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967250}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967251}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967252}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967253}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967254}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967255}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967256}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967257}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967258}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967259}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967260}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967261}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967262}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967263}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967264}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967265}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967266}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967267}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967268}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967269}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967270}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967271}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967272}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967273}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967274}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967275}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967276}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967277}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967278}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967279}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967280}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967281}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967282}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967283}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967284}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967285}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967286}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967287}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967288}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967289}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967290}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967291}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967292}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967293}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967294}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967295}, {-1, 8}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 0}, {-1, 8}}, {line_height_plots, 0}},
    {line_height_calls_plot, 2, {{-1, 0}, {-1, 8}}, {line_height_plots, 0}},
    {line_height_calls_plot, 2, {{-1, 1}, {-1, 8}}, {line_height_plots, 16}},
    {line_height_calls_plot, 2, {{-1, 1}, {-1, 1}}, {line_height_plots, 0}},
    {line_height_calls_plot, 2, {{-1, 1}, {-1, 1}}, {line_height_plots, 0}},
    {line_height_calls_plot, 2, {{-1, 2}, {-1, 1}}, {line_height_plots, 16}},
    {line_height_calls_plot, 2, {{-1, 3}, {-1, 2}}, {line_height_plots, 32}},
    {line_height_calls_plot, 2, {{-1, 4}, {-1, 2}}, {line_height_plots, 48}},
    {line_height_calls_plot, 2, {{-1, 5}, {-1, 3}}, {line_height_plots, 64}},
    {line_height_calls_plot, 2, {{-1, 6}, {-1, 3}}, {line_height_plots, 80}},
    {line_height_calls_plot, 2, {{-1, 7}, {-1, 4}}, {line_height_plots, 96}},
    {line_height_calls_plot, 2, {{-1, 8}, {-1, 4}}, {line_height_plots, 112}},
    {line_height_calls_plot, 2, {{-1, 9}, {-1, 4}}, {line_height_plots, 128}},
    {line_height_calls_plot, 2, {{-1, 10}, {-1, 5}}, {line_height_plots, 144}},
    {line_height_calls_plot, 2, {{-1, 11}, {-1, 5}}, {line_height_plots, 160}},
    {line_height_calls_plot, 2, {{-1, 12}, {-1, 6}}, {line_height_plots, 176}},
    {line_height_calls_plot, 2, {{-1, 13}, {-1, 6}}, {line_height_plots, 192}},
    {line_height_calls_plot, 2, {{-1, 14}, {-1, 7}}, {line_height_plots, 208}},
    {line_height_calls_plot, 2, {{-1, 15}, {-1, 7}}, {line_height_plots, 224}},
    {line_height_calls_plot, 2, {{-1, 16}, {-1, 8}}, {line_height_plots, 240}},
    {line_height_calls_plot, 2, {{-1, 17}, {-1, 8}}, {line_height_plots, 256}},
    {line_height_calls_plot, 2, {{-1, 18}, {-1, 8}}, {line_height_plots, 272}},
    {line_height_calls_plot, 2, {{-1, 19}, {-1, 9}}, {line_height_plots, 288}},
    {line_height_calls_plot, 2, {{-1, 20}, {-1, 9}}, {line_height_plots, 304}},
    {line_height_calls_plot, 2, {{-1, 21}, {-1, 10}}, {line_height_plots, 320}},
    {line_height_calls_plot, 2, {{-1, 22}, {-1, 10}}, {line_height_plots, 336}},
    {line_height_calls_plot, 2, {{-1, 23}, {-1, 11}}, {line_height_plots, 352}},
    {line_height_calls_plot, 2, {{-1, 24}, {-1, 11}}, {line_height_plots, 368}},
    {line_height_calls_plot, 2, {{-1, 24}, {-1, 11}}, {line_height_plots, 368}},
    {line_height_calls_plot, 2, {{-1, 4}, {-1, 40}}, {line_height_plots, 0}},
    {line_height_calls_plot, 2, {{-1, 4}, {-1, 39}}, {line_height_plots, 16}},
    {line_height_calls_plot, 2, {{-1, 5}, {-1, 38}}, {line_height_plots, 32}},
    {line_height_calls_plot, 2, {{-1, 5}, {-1, 37}}, {line_height_plots, 48}},
    {line_height_calls_plot, 2, {{-1, 6}, {-1, 36}}, {line_height_plots, 64}},
    {line_height_calls_plot, 2, {{-1, 7}, {-1, 35}}, {line_height_plots, 80}},
    {line_height_calls_plot, 2, {{-1, 7}, {-1, 34}}, {line_height_plots, 96}},
    {line_height_calls_plot, 2, {{-1, 8}, {-1, 33}}, {line_height_plots, 112}},
    {line_height_calls_plot, 2, {{-1, 9}, {-1, 33}}, {line_height_plots, 128}},
    {line_height_calls_plot, 2, {{-1, 60}, {-1, 59}}, {line_height_plots, 0}},
    {line_height_calls_plot, 2, {{-1, 60}, {-1, 58}}, {line_height_plots, 16}},
    {line_height_calls_plot, 2, {{-1, 60}, {-1, 57}}, {line_height_plots, 32}},
    {line_height_calls_plot, 2, {{-1, 60}, {-1, 56}}, {line_height_plots, 48}},
    {line_height_calls_plot, 2, {{-1, 61}, {-1, 55}}, {line_height_plots, 64}},
    {line_height_calls_plot, 2, {{-1, 61}, {-1, 54}}, {line_height_plots, 80}},
    {line_height_calls_plot, 2, {{-1, 61}, {-1, 53}}, {line_height_plots, 96}},
    {line_height_calls_plot, 2, {{-1, 62}, {-1, 52}}, {line_height_plots, 112}},
    {line_height_calls_plot, 2, {{-1, 62}, {-1, 51}}, {line_height_plots, 128}},
    {line_height_calls_plot, 2, {{-1, 62}, {-1, 50}}, {line_height_plots, 144}},
    {line_height_calls_plot, 2, {{-1, 62}, {-1, 49}}, {line_height_plots, 160}},
    {line_height_calls_plot, 2, {{-1, 63}, {-1, 48}}, {line_height_plots, 176}},
    {line_height_calls_plot, 2, {{-1, 63}, {-1, 47}}, {line_height_plots, 192}},
    {line_height_calls_plot, 2, {{-1, 63}, {-1, 46}}, {line_height_plots, 208}},
    {line_height_calls_plot, 2, {{-1, 64}, {-1, 45}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 64}, {-1, 44}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 64}, {-1, 43}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 64}, {-1, 42}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 65}, {-1, 41}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 65}, {-1, 40}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 65}, {-1, 39}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 65}, {-1, 38}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 66}, {-1, 37}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 66}, {-1, 36}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 66}, {-1, 35}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 67}, {-1, 34}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 67}, {-1, 33}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 67}, {-1, 32}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 67}, {-1, 31}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 68}, {-1, 30}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967292}, {-1, 53}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967292}, {-1, 53}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967292}, {-1, 54}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967292}, {-1, 55}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967291}, {-1, 56}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967291}, {-1, 57}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967291}, {-1, 58}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967291}, {-1, 59}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967290}, {-1, 60}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967290}, {-1, 61}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967290}, {-1, 62}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967290}, {-1, 63}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967289}, {-1, 64}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967289}, {-1, 65}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967289}, {-1, 66}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967289}, {-1, 67}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967288}, {-1, 68}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967288}, {-1, 69}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967288}, {-1, 70}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967288}, {-1, 71}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967287}, {-1, 72}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967287}, {-1, 73}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967287}, {-1, 74}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967287}, {-1, 75}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967286}, {-1, 76}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967286}, {-1, 77}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967286}, {-1, 78}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 1}, {-1, 7}}, {line_height_plots, 0}},
    {line_height_calls_plot, 2, {{-1, 0}, {-1, 6}}, {line_height_plots, 16}},
    {line_height_calls_plot, 2, {{-1, 0}, {-1, 5}}, {line_height_plots, 32}},
    {line_height_calls_plot, 2, {{-1, 0}, {-1, 4}}, {line_height_plots, 48}},
    {line_height_calls_plot, 2, {{-1, 4294967295}, {-1, 3}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967294}, {-1, 2}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967294}, {-1, 1}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967293}, {-1, 0}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967292}, {-1, 0}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967291}, {-1, 4294967295}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967291}, {-1, 4294967294}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967290}, {-1, 4294967293}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967289}, {-1, 4294967292}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967289}, {-1, 4294967291}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967288}, {-1, 4294967290}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967287}, {-1, 4294967289}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967286}, {-1, 4294967288}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967286}, {-1, 4294967287}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967285}, {-1, 4294967286}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967284}, {-1, 4294967285}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967284}, {-1, 4294967284}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967283}, {-1, 4294967283}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967282}, {-1, 4294967282}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967281}, {-1, 4294967281}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967281}, {-1, 4294967280}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 4294967280}, {-1, 4294967279}}, {-1, 0}},
    {line_height_calls_plot, 2, {{-1, 30}, {-1, 28}}, {line_height_plots, 0}},
    {line_height_calls_plot, 2, {{-1, 30}, {-1, 28}}, {line_height_plots, 0}},
    {line_height_calls_plot, 2, {{-1, 29}, {-1, 28}}, {line_height_plots, 16}},
    {line_height_calls_plot, 2, {{-1, 28}, {-1, 28}}, {line_height_plots, 32}},
    {line_height_calls_plot, 2, {{-1, 27}, {-1, 28}}, {line_height_plots, 48}},
    {line_height_calls_plot, 2, {{-1, 26}, {-1, 28}}, {line_height_plots, 64}},
    {line_height_calls_plot, 2, {{-1, 25}, {-1, 28}}, {line_height_plots, 80}},
    {line_height_calls_plot, 2, {{-1, 24}, {-1, 28}}, {line_height_plots, 96}},
    {line_height_calls_plot, 2, {{-1, 23}, {-1, 28}}, {line_height_plots, 112}},
    {line_height_calls_plot, 2, {{-1, 22}, {-1, 28}}, {line_height_plots, 128}},
    {line_height_calls_plot, 2, {{-1, 21}, {-1, 28}}, {line_height_plots, 144}},
};
// End of reference cases sqhxrnnxqz.
// clang-format on

/// The seed of each case's map. Cell (x, z) of a 64 by 64 map holds height
/// `(x*7 + z*13 + seed*29) & 0xff`, feature `(x + z*3 + seed) & 7`, and, when
/// `(x*3 + z + seed) % 4` is 0, ground slot `(x*5 + z*3 + seed) % (n + 2)`
/// for a pool of n slots.
constexpr int line_seeds[] = {
    1,
    20,
    31,
    17,
    100,
    103,
    104,
    126,
};

constexpr int32_t line_map_cells = 64;

struct LineFields {
    uint8_t LineHeightCase::* height[8]{};
    uint32_t LineHeightCase::* flags[8]{};
    LineHeightRef LineHeightCase::* def[8]{};
    uint32_t LineHeightCase::* y[8]{};
};

constexpr LineFields line_fields{
    {&LineHeightCase::features_h0,
     &LineHeightCase::features_h1,
     &LineHeightCase::features_h2,
     &LineHeightCase::features_h3,
     &LineHeightCase::features_h4,
     &LineHeightCase::features_h5,
     &LineHeightCase::features_h6,
     &LineHeightCase::features_h7},
    {&LineHeightCase::units_u0_flags,
     &LineHeightCase::units_u1_flags,
     &LineHeightCase::units_u2_flags,
     &LineHeightCase::units_u3_flags,
     &LineHeightCase::units_u4_flags,
     &LineHeightCase::units_u5_flags,
     &LineHeightCase::units_u6_flags,
     &LineHeightCase::units_u7_flags},
    {&LineHeightCase::units_u0_def,
     &LineHeightCase::units_u1_def,
     &LineHeightCase::units_u2_def,
     &LineHeightCase::units_u3_def,
     &LineHeightCase::units_u4_def,
     &LineHeightCase::units_u5_def,
     &LineHeightCase::units_u6_def,
     &LineHeightCase::units_u7_def},
    {&LineHeightCase::units_u0_y,
     &LineHeightCase::units_u1_y,
     &LineHeightCase::units_u2_y,
     &LineHeightCase::units_u3_y,
     &LineHeightCase::units_u4_y,
     &LineHeightCase::units_u5_y,
     &LineHeightCase::units_u6_y,
     &LineHeightCase::units_u7_y},
};

void fill_line_map(std::span<MapPlot> plots, int seed, int slots) {
    for (int z = 0; z < line_map_cells; ++z) {
        for (int x = 0; x < line_map_cells; ++x) {
            MapPlot& plot = plots[static_cast<std::size_t>(z * line_map_cells + x)];
            plot = MapPlot{};
            plot.height = static_cast<uint8_t>((x * 7 + z * 13 + seed * 29) & 0xff);
            plot.feature = static_cast<uint16_t>((x + z * 3 + seed) & 7);
            if ((x * 3 + z + seed) % 4 == 0) {
                plot.ground_unit = static_cast<uint16_t>((x * 5 + z * 3 + seed) % (slots + 2));
            }
        }
    }
}

void check_line() {
    static_assert(std::size(line_seeds) == std::size(line_height_cases));
    std::unique_ptr<KingdomsGame> game = fresh_game();
    game->map_tiles_x = line_map_cells;
    game->map_tiles_y = line_map_cells;
    auto plots = std::make_unique<MapPlot[]>(line_map_cells * line_map_cells);
    const std::span<MapPlot> map{
        plots.get(), static_cast<std::size_t>(line_map_cells * line_map_cells)
    };
    for (std::size_t k = 0; k < std::size(line_height_cases); ++k) {
        const LineHeightCase& c = line_height_cases[k];
        const int slots = static_cast<int>(c.game_end.offset / unit_bytes) + 1;
        fill_line_map(map, line_seeds[k], slots);
        KingdomsFeature features[8]{};
        for (int f = 0; f < 8; ++f) {
            features[f].height = c.*line_fields.height[f];
        }
        KingdomsUnitDef defs[2]{};
        defs[0].extent_or_model = static_cast<int32_t>(c.defs_extent0);
        defs[1].extent_or_model = static_cast<int32_t>(c.defs_extent1);
        KingdomsUnit pool_units[8]{};
        for (int u = 0; u < 8; ++u) {
            pool_units[u].flags = c.*line_fields.flags[u];
            pool_units[u].def = static_cast<uint32_t>((c.*line_fields.def[u]).offset / 0x400);
            pool_units[u].pos_y = static_cast<int32_t>(c.*line_fields.y[u]);
        }
        units::UnitEnv env{};
        env.game = game.get();
        env.units = pool_units;
        env.unit_count = slots;
        env.defs = defs;
        env.def_count = 2;
        const int32_t result = sim_max_height_along_line(
            env,
            map,
            features,
            static_cast<int32_t>(c.x0),
            static_cast<int32_t>(c.z0),
            static_cast<int32_t>(c.x1),
            static_cast<int32_t>(c.z1)
        );
        // Each cell the routine asked for is on this map exactly when the
        // recorded answer was a plot.
        for (const LineHeightCall& call :
             std::span<const LineHeightCall>{line_height_calls + c.first_call, c.call_count}) {
            const auto x = static_cast<int32_t>(call.arguments[0].offset);
            const auto z = static_cast<int32_t>(call.arguments[1].offset);
            const bool on_map = x >= 0 && z >= 0 && x < line_map_cells && z < line_map_cells;
            OA_CHECK(on_map == (call.result.buffer == line_height_plots));
        }
        OA_CHECK(result == c.result);
        if (result != c.result) {
            std::fprintf(stderr, "  line %s: %d, want %d\n", c.name, result, c.result);
        }
    }
}

// The three walks and the close ------------------------------------------------

// clang-format off
// Reference cases, generated: set ynvxqhzrhn, 4 cases. Do not edit by hand.
enum KillTypeBuffer : int8_t { kill_type_game, kill_type_units, kill_type_players };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct KillTypeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct KillTypeCase {
    const char* name{};
    uint32_t type{};
    KillTypeRef game_begin{};
    KillTypeRef game_end{};
    uint32_t game_hot_ids{};
    uint32_t game_plot_buffer{};
    uint32_t game_hot_index{};
    uint16_t units_u0_type{};
    uint32_t units_u0_flags{};
    KillTypeRef units_u0_seat{};
    uint16_t units_u1_type{};
    uint32_t units_u1_flags{};
    KillTypeRef units_u1_seat{};
    uint16_t units_u2_type{};
    uint32_t units_u2_flags{};
    KillTypeRef units_u2_seat{};
    uint16_t units_u3_type{};
    uint32_t units_u3_flags{};
    KillTypeRef units_u3_seat{};
    uint16_t units_u4_type{};
    uint32_t units_u4_flags{};
    KillTypeRef units_u4_seat{};
    uint16_t units_u5_type{};
    uint32_t units_u5_flags{};
    KillTypeRef units_u5_seat{};
    uint16_t units_u6_type{};
    uint32_t units_u6_flags{};
    KillTypeRef units_u6_seat{};
    uint16_t units_u7_type{};
    uint32_t units_u7_flags{};
    KillTypeRef units_u7_seat{};
    uint32_t players_p0_occupied{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint8_t players_p1_status{};
    uint32_t players_p2_occupied{};
    uint8_t players_p2_status{};
    uint32_t players_p3_occupied{};
    uint8_t players_p3_status{};
    uint32_t players_p4_occupied{};
    uint8_t players_p4_status{};
    uint32_t players_p5_occupied{};
    uint8_t players_p5_status{};
    uint32_t players_p6_occupied{};
    uint8_t players_p6_status{};
    uint32_t players_p7_occupied{};
    uint8_t players_p7_status{};
    uint32_t players_p8_occupied{};
    uint8_t players_p8_status{};
    uint32_t players_p9_occupied{};
    uint8_t players_p9_status{};
    uint32_t players_p10_occupied{};
    uint8_t players_p10_status{};
    KillTypeRef match{};
    /// Index into kill_type_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr KillTypeCase kill_type_cases[] = {
    {"live unit past the last slot", 1u, {kill_type_units, 0}, {kill_type_units, 1560}, 805310464u, 805310720u, 7u, 1u, 16777216u, {kill_type_players, 0}, 1u, 16777216u, {kill_type_players, 272}, 1u, 16777216u, {kill_type_players, 544}, 1u, 0u, {kill_type_players, 816}, 1u, 0u, {kill_type_players, 1088}, 1u, 0u, {kill_type_players, 1360}, 1u, 16777216u, {kill_type_players, 0}, 1u, 285212672u, {kill_type_players, 272}, 1u, 1u, 1u, 2u, 1u, 3u, 0u, 1u, 1u, 0u, 7u, 2u, 1u, 255u, 0u, 2u, 1u, 4u, 1u, 1u, 1u, 2u, {kill_type_game, 0}, 0, 6},
    {"pool of one slot, dying", 1u, {kill_type_units, 0}, {kill_type_units, 0}, 805310464u, 805310720u, 7u, 1u, 285212672u, {kill_type_players, 0}, 1u, 16777216u, {kill_type_players, 272}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1u, 1u, 1u, 2u, 1u, 3u, 0u, 1u, 1u, 0u, 7u, 2u, 1u, 255u, 0u, 2u, 1u, 4u, 1u, 1u, 1u, 2u, {kill_type_game, 0}, 6, 2},
    {"closed pool", 1u, {-1, 0}, {kill_type_units, 1560}, 805310464u, 805310720u, 7u, 1u, 16777216u, {kill_type_players, 0}, 1u, 16777216u, {kill_type_players, 272}, 1u, 16777216u, {kill_type_players, 544}, 1u, 16777216u, {kill_type_players, 816}, 1u, 16777216u, {kill_type_players, 1088}, 1u, 16777216u, {kill_type_players, 1360}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1u, 1u, 1u, 2u, 1u, 3u, 0u, 1u, 1u, 0u, 7u, 2u, 1u, 255u, 0u, 2u, 1u, 4u, 1u, 1u, 1u, 2u, {kill_type_game, 0}, 8, 0},
    {"drawn 4", 0u, {kill_type_units, 0}, {kill_type_units, 2184}, 805310464u, 805310720u, 7u, 2u, 4118523409u, {kill_type_players, 2720}, 32769u, 601615019u, {kill_type_players, 1360}, 65535u, 4012391454u, {kill_type_players, 1360}, 3u, 2876791905u, {kill_type_players, 816}, 1u, 1667842900u, {kill_type_players, 816}, 1u, 594676820u, {kill_type_players, 0}, 65535u, 275474948u, {kill_type_players, 544}, 0u, 1667089191u, {kill_type_players, 1632}, 1643031607u, 255u, 1354510888u, 2u, 0u, 2u, 0u, 255u, 1u, 4u, 1u, 255u, 0u, 255u, 583605123u, 3u, 0u, 2u, 1u, 0u, 0u, 3u, {kill_type_game, 0}, 8, 0},
};
enum KillTypeCalled : uint8_t { kill_type_calls_stop, kill_type_calls_remove, kill_type_calls_announce, kill_type_calls_free };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct KillTypeCall {
    KillTypeCalled called{};
    uint8_t argument_count{};
    KillTypeRef arguments[2]{};
    KillTypeRef result{};
};
inline constexpr KillTypeCall kill_type_calls[] = {
    {kill_type_calls_stop, 2, {{kill_type_units, 0}, {-1, 1}}, {-1, 0}},
    {kill_type_calls_announce, 2, {{kill_type_units, 0}, {-1, 10}}, {-1, 0}},
    {kill_type_calls_stop, 2, {{kill_type_units, 312}, {-1, 1}}, {-1, 0}},
    {kill_type_calls_announce, 2, {{kill_type_units, 312}, {-1, 10}}, {-1, 0}},
    {kill_type_calls_stop, 2, {{kill_type_units, 624}, {-1, 1}}, {-1, 0}},
    {kill_type_calls_announce, 2, {{kill_type_units, 624}, {-1, 10}}, {-1, 0}},
    {kill_type_calls_stop, 2, {{kill_type_units, 0}, {-1, 1}}, {-1, 0}},
    {kill_type_calls_remove, 1, {{kill_type_units, 0}}, {-1, 0}},
};
// End of reference cases ynvxqhzrhn.
// clang-format on

// clang-format off
// Reference cases, generated: set vzvmhmxpzj, 2 cases. Do not edit by hand.
enum KillEveryBuffer : int8_t { kill_every_game, kill_every_units, kill_every_players };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct KillEveryRef {
    int8_t buffer{};
    int64_t offset{};
};
struct KillEveryCase {
    const char* name{};
    KillEveryRef game_begin{};
    KillEveryRef game_end{};
    uint32_t game_hot_ids{};
    uint32_t game_plot_buffer{};
    uint32_t game_hot_index{};
    uint16_t units_u0_type{};
    uint32_t units_u0_flags{};
    KillEveryRef units_u0_seat{};
    uint16_t units_u1_type{};
    uint32_t units_u1_flags{};
    KillEveryRef units_u1_seat{};
    uint16_t units_u2_type{};
    uint32_t units_u2_flags{};
    KillEveryRef units_u2_seat{};
    uint16_t units_u3_type{};
    uint32_t units_u3_flags{};
    KillEveryRef units_u3_seat{};
    uint16_t units_u4_type{};
    uint32_t units_u4_flags{};
    KillEveryRef units_u4_seat{};
    uint16_t units_u5_type{};
    uint32_t units_u5_flags{};
    KillEveryRef units_u5_seat{};
    uint16_t units_u6_type{};
    uint32_t units_u6_flags{};
    KillEveryRef units_u6_seat{};
    uint16_t units_u7_type{};
    uint32_t units_u7_flags{};
    KillEveryRef units_u7_seat{};
    uint32_t players_p0_occupied{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint8_t players_p1_status{};
    uint32_t players_p2_occupied{};
    uint8_t players_p2_status{};
    uint32_t players_p3_occupied{};
    uint8_t players_p3_status{};
    uint32_t players_p4_occupied{};
    uint8_t players_p4_status{};
    uint32_t players_p5_occupied{};
    uint8_t players_p5_status{};
    uint32_t players_p6_occupied{};
    uint8_t players_p6_status{};
    uint32_t players_p7_occupied{};
    uint8_t players_p7_status{};
    uint32_t players_p8_occupied{};
    uint8_t players_p8_status{};
    uint32_t players_p9_occupied{};
    uint8_t players_p9_status{};
    uint32_t players_p10_occupied{};
    uint8_t players_p10_status{};
    KillEveryRef match{};
    /// Index into kill_every_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr KillEveryCase kill_every_cases[] = {
    {"closed pool", {-1, 0}, {kill_every_units, 1560}, 805310464u, 805310720u, 7u, 1u, 16777216u, {kill_every_players, 0}, 1u, 16777216u, {kill_every_players, 272}, 1u, 16777216u, {kill_every_players, 544}, 1u, 16777216u, {kill_every_players, 816}, 1u, 16777216u, {kill_every_players, 1088}, 1u, 16777216u, {kill_every_players, 1360}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1u, 1u, 1u, 2u, 1u, 3u, 0u, 1u, 1u, 0u, 7u, 2u, 1u, 255u, 0u, 2u, 1u, 4u, 1u, 1u, 1u, 2u, {kill_every_game, 0}, 0, 0},
    {"drawn 12", {kill_every_units, 0}, {kill_every_units, 0}, 805310464u, 805310720u, 7u, 32769u, 2076892503u, {kill_every_players, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1u, 0u, 1560370465u, 1u, 2868571134u, 3u, 1u, 255u, 2500687382u, 2u, 1u, 2u, 1u, 1u, 0u, 4u, 1u, 4u, 1u, 2u, 1u, 255u, {kill_every_game, 0}, 0, 2},
};
enum KillEveryCalled : uint8_t { kill_every_calls_stop, kill_every_calls_remove, kill_every_calls_announce, kill_every_calls_free };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct KillEveryCall {
    KillEveryCalled called{};
    uint8_t argument_count{};
    KillEveryRef arguments[2]{};
    KillEveryRef result{};
};
inline constexpr KillEveryCall kill_every_calls[] = {
    {kill_every_calls_stop, 2, {{kill_every_units, 0}, {-1, 1}}, {-1, 0}},
    {kill_every_calls_remove, 1, {{kill_every_units, 0}}, {-1, 0}},
};
// End of reference cases vzvmhmxpzj.
// clang-format on

// clang-format off
// Reference cases, generated: set hmjsrpnqyr, 4 cases. Do not edit by hand.
enum KillSeatsBuffer : int8_t { kill_seats_game, kill_seats_units, kill_seats_players };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct KillSeatsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct KillSeatsCase {
    const char* name{};
    KillSeatsRef game_begin{};
    KillSeatsRef game_end{};
    uint32_t game_hot_ids{};
    uint32_t game_plot_buffer{};
    uint32_t game_hot_index{};
    uint16_t units_u0_type{};
    uint32_t units_u0_flags{};
    KillSeatsRef units_u0_seat{};
    uint16_t units_u1_type{};
    uint32_t units_u1_flags{};
    KillSeatsRef units_u1_seat{};
    uint16_t units_u2_type{};
    uint32_t units_u2_flags{};
    KillSeatsRef units_u2_seat{};
    uint16_t units_u3_type{};
    uint32_t units_u3_flags{};
    KillSeatsRef units_u3_seat{};
    uint16_t units_u4_type{};
    uint32_t units_u4_flags{};
    KillSeatsRef units_u4_seat{};
    uint16_t units_u5_type{};
    uint32_t units_u5_flags{};
    KillSeatsRef units_u5_seat{};
    uint16_t units_u6_type{};
    uint32_t units_u6_flags{};
    KillSeatsRef units_u6_seat{};
    uint16_t units_u7_type{};
    uint32_t units_u7_flags{};
    KillSeatsRef units_u7_seat{};
    uint32_t players_p0_occupied{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint8_t players_p1_status{};
    uint32_t players_p2_occupied{};
    uint8_t players_p2_status{};
    uint32_t players_p3_occupied{};
    uint8_t players_p3_status{};
    uint32_t players_p4_occupied{};
    uint8_t players_p4_status{};
    uint32_t players_p5_occupied{};
    uint8_t players_p5_status{};
    uint32_t players_p6_occupied{};
    uint8_t players_p6_status{};
    uint32_t players_p7_occupied{};
    uint8_t players_p7_status{};
    uint32_t players_p8_occupied{};
    uint8_t players_p8_status{};
    uint32_t players_p9_occupied{};
    uint8_t players_p9_status{};
    uint32_t players_p10_occupied{};
    uint8_t players_p10_status{};
    KillSeatsRef match{};
    /// Index into kill_seats_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr KillSeatsCase kill_seats_cases[] = {
    {"every slot alive, half dying", {kill_seats_units, 0}, {kill_seats_units, 1560}, 805310464u, 805310720u, 7u, 1u, 16777216u, {kill_seats_players, 0}, 1u, 285212672u, {kill_seats_players, 272}, 1u, 16777216u, {kill_seats_players, 544}, 1u, 285212672u, {kill_seats_players, 816}, 1u, 16777216u, {kill_seats_players, 1088}, 1u, 285212672u, {kill_seats_players, 1360}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1u, 1u, 1u, 2u, 1u, 3u, 0u, 1u, 1u, 0u, 7u, 2u, 1u, 255u, 0u, 2u, 1u, 4u, 1u, 1u, 1u, 2u, {kill_seats_game, 0}, 0, 6},
    {"live unit in the last slot", {kill_seats_units, 0}, {kill_seats_units, 1560}, 805310464u, 805310720u, 7u, 1u, 0u, {kill_seats_players, 0}, 1u, 0u, {kill_seats_players, 0}, 1u, 0u, {kill_seats_players, 0}, 1u, 0u, {kill_seats_players, 0}, 1u, 0u, {kill_seats_players, 0}, 1u, 16777216u, {kill_seats_players, 2720}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1u, 1u, 1u, 2u, 1u, 3u, 0u, 1u, 1u, 0u, 7u, 2u, 1u, 255u, 0u, 2u, 1u, 4u, 1u, 1u, 1u, 2u, {kill_seats_game, 0}, 6, 2},
    {"pool of one slot", {kill_seats_units, 0}, {kill_seats_units, 0}, 805310464u, 805310720u, 7u, 1u, 16777216u, {kill_seats_players, 0}, 1u, 16777216u, {kill_seats_players, 272}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1u, 1u, 1u, 2u, 1u, 3u, 0u, 1u, 1u, 0u, 7u, 2u, 1u, 255u, 0u, 2u, 1u, 4u, 1u, 1u, 1u, 2u, {kill_seats_game, 0}, 8, 2},
    {"closed pool", {-1, 0}, {kill_seats_units, 1560}, 805310464u, 805310720u, 7u, 1u, 16777216u, {kill_seats_players, 0}, 1u, 16777216u, {kill_seats_players, 272}, 1u, 16777216u, {kill_seats_players, 544}, 1u, 16777216u, {kill_seats_players, 816}, 1u, 16777216u, {kill_seats_players, 1088}, 1u, 16777216u, {kill_seats_players, 1360}, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, 1u, 1u, 1u, 2u, 1u, 3u, 0u, 1u, 1u, 0u, 7u, 2u, 1u, 255u, 0u, 2u, 1u, 4u, 1u, 1u, 1u, 2u, {kill_seats_game, 0}, 10, 0},
};
enum KillSeatsCalled : uint8_t { kill_seats_calls_stop, kill_seats_calls_remove, kill_seats_calls_announce, kill_seats_calls_free };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct KillSeatsCall {
    KillSeatsCalled called{};
    uint8_t argument_count{};
    KillSeatsRef arguments[2]{};
    KillSeatsRef result{};
};
inline constexpr KillSeatsCall kill_seats_calls[] = {
    {kill_seats_calls_stop, 2, {{kill_seats_units, 0}, {-1, 1}}, {-1, 0}},
    {kill_seats_calls_announce, 2, {{kill_seats_units, 0}, {-1, 10}}, {-1, 0}},
    {kill_seats_calls_stop, 2, {{kill_seats_units, 312}, {-1, 1}}, {-1, 0}},
    {kill_seats_calls_remove, 1, {{kill_seats_units, 312}}, {-1, 0}},
    {kill_seats_calls_stop, 2, {{kill_seats_units, 1560}, {-1, 1}}, {-1, 0}},
    {kill_seats_calls_remove, 1, {{kill_seats_units, 1560}}, {-1, 0}},
    {kill_seats_calls_stop, 2, {{kill_seats_units, 1560}, {-1, 1}}, {-1, 0}},
    {kill_seats_calls_announce, 2, {{kill_seats_units, 1560}, {-1, 10}}, {-1, 0}},
    {kill_seats_calls_stop, 2, {{kill_seats_units, 0}, {-1, 1}}, {-1, 0}},
    {kill_seats_calls_announce, 2, {{kill_seats_units, 0}, {-1, 10}}, {-1, 0}},
};
// End of reference cases hmjsrpnqyr.
// clang-format on

// clang-format off
// Reference cases, generated: set tnysgnhxkt, 1 case. Do not edit by hand.
enum FreePoolBuffer : int8_t { free_pool_game, free_pool_units, free_pool_players };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FreePoolRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FreePoolCase {
    const char* name{};
    FreePoolRef game_begin{};
    FreePoolRef game_end{};
    uint32_t game_hot_ids{};
    uint32_t game_plot_buffer{};
    uint32_t game_hot_index{};
    uint16_t units_u0_type{};
    uint32_t units_u0_flags{};
    FreePoolRef units_u0_seat{};
    uint16_t units_u1_type{};
    uint32_t units_u1_flags{};
    FreePoolRef units_u1_seat{};
    uint16_t units_u2_type{};
    uint32_t units_u2_flags{};
    FreePoolRef units_u2_seat{};
    uint16_t units_u3_type{};
    uint32_t units_u3_flags{};
    FreePoolRef units_u3_seat{};
    uint16_t units_u4_type{};
    uint32_t units_u4_flags{};
    FreePoolRef units_u4_seat{};
    uint16_t units_u5_type{};
    uint32_t units_u5_flags{};
    FreePoolRef units_u5_seat{};
    uint16_t units_u6_type{};
    uint32_t units_u6_flags{};
    FreePoolRef units_u6_seat{};
    uint16_t units_u7_type{};
    uint32_t units_u7_flags{};
    FreePoolRef units_u7_seat{};
    uint32_t players_p0_occupied{};
    uint8_t players_p0_status{};
    uint32_t players_p1_occupied{};
    uint8_t players_p1_status{};
    uint32_t players_p2_occupied{};
    uint8_t players_p2_status{};
    uint32_t players_p3_occupied{};
    uint8_t players_p3_status{};
    uint32_t players_p4_occupied{};
    uint8_t players_p4_status{};
    uint32_t players_p5_occupied{};
    uint8_t players_p5_status{};
    uint32_t players_p6_occupied{};
    uint8_t players_p6_status{};
    uint32_t players_p7_occupied{};
    uint8_t players_p7_status{};
    uint32_t players_p8_occupied{};
    uint8_t players_p8_status{};
    uint32_t players_p9_occupied{};
    uint8_t players_p9_status{};
    uint32_t players_p10_occupied{};
    uint8_t players_p10_status{};
    FreePoolRef match{};
    /// Index into free_pool_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into free_pool_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FreePoolCase free_pool_cases[] = {
    {"live unit past the last slot", {free_pool_units, 0}, {free_pool_units, 1560}, 805310464u, 805310720u, 7u, 1u, 16777216u, {free_pool_players, 0}, 1u, 16777216u, {free_pool_players, 272}, 1u, 16777216u, {free_pool_players, 544}, 1u, 0u, {free_pool_players, 816}, 1u, 0u, {free_pool_players, 1088}, 1u, 0u, {free_pool_players, 1360}, 1u, 16777216u, {free_pool_players, 0}, 1u, 285212672u, {free_pool_players, 272}, 1u, 1u, 1u, 2u, 1u, 3u, 0u, 1u, 1u, 0u, 7u, 2u, 1u, 255u, 0u, 2u, 1u, 4u, 1u, 1u, 1u, 2u, {free_pool_game, 0}, 0, 8, 0, 9},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FreePoolChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FreePoolChange free_pool_changes[] = {
    {free_pool_game, 85637, 0x00},
    {free_pool_game, 85638, 0x00},
    {free_pool_game, 85639, 0x00},
    {free_pool_game, 85645, 0x00},
    {free_pool_game, 85647, 0x00},
    {free_pool_game, 85649, 0x00},
    {free_pool_game, 85651, 0x00},
    {free_pool_game, 85652, 0x00},
};
enum FreePoolCalled : uint8_t { free_pool_calls_stop, free_pool_calls_remove, free_pool_calls_announce, free_pool_calls_free };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FreePoolCall {
    FreePoolCalled called{};
    uint8_t argument_count{};
    FreePoolRef arguments[2]{};
    FreePoolRef result{};
};
inline constexpr FreePoolCall free_pool_calls[] = {
    {free_pool_calls_stop, 2, {{free_pool_units, 0}, {-1, 1}}, {-1, 0}},
    {free_pool_calls_announce, 2, {{free_pool_units, 0}, {-1, 10}}, {-1, 0}},
    {free_pool_calls_stop, 2, {{free_pool_units, 312}, {-1, 1}}, {-1, 0}},
    {free_pool_calls_announce, 2, {{free_pool_units, 312}, {-1, 10}}, {-1, 0}},
    {free_pool_calls_stop, 2, {{free_pool_units, 624}, {-1, 1}}, {-1, 0}},
    {free_pool_calls_announce, 2, {{free_pool_units, 624}, {-1, 10}}, {-1, 0}},
    {free_pool_calls_free, 1, {{-1, 805310720}}, {-1, 0}},
    {free_pool_calls_free, 1, {{-1, 805310464}}, {-1, 0}},
    {free_pool_calls_free, 1, {{free_pool_units, 0}}, {-1, 0}},
};
// End of reference cases tnysgnhxkt.
// clang-format on

KingdomsUnitDef* removal_definitions() {
    static KingdomsUnitDef defs[8]{};
    return defs;
}

uint32_t* on_removal_grid(void* context, KingdomsUnit&);

void on_removal_grids(void*, KingdomsUnit&) {
}

/// A test match whose units the walks and removals reach.
struct Match {
    std::unique_ptr<KingdomsGame> game = fresh_game();
    KingdomsUnit units[8]{};
    units::UnitMotion motion_blocks[8]{};
    int32_t motion_free[8]{};
    units::UnitEnv env{};
    SeenLog log{};
    int stop_called = 0;
    int announce_called = 0;
    int remove_called = 0;
    int8_t units_buffer = 0;
    KingdomsMatchSettings settings{};
    oa::kingdoms::sim::visibility::SightQueue queue{};
    oa::kingdoms::sim::visibility::SightHooks sight{};
    oa::kingdoms::sim::map::UnitGridCell grid{};
    uint32_t grid_link = 0;
    uint8_t los_byte = 0;
    uint16_t sight_word = 0;

    Match() {
        env.game = game.get();
        env.units = units;
        env.unit_count = 8;
        env.motion.blocks = motion_blocks;
        env.motion.free_ids = motion_free;
        env.motion.capacity = 8;
        env.settings = &settings;
        env.sight_queue = &queue;
        env.sight = &sight;
        env.footprint.context = this;
        env.los_bytes = &los_byte;
        env.sight_words = &sight_word;
        env.defs = removal_definitions();
        env.def_count = 8;
        env.map.game = game.get();
        env.map.unit_grid = &grid;
        env.map.definitions = removal_definitions();
        env.map.definition_count = 8;
        env.footprint.grid_link = on_removal_grid;
        env.footprint.stamp_class_grids = on_removal_grids;
        game->local_seat = 0;
        for (KingdomsPlayer& player : game->players) {
            player.unit_limit = 100;
        }
    }

    [[nodiscard]] int64_t unit_offset(const KingdomsUnit& unit) const {
        return static_cast<int64_t>(&unit - units) * unit_bytes;
    }
};

uint32_t* on_removal_grid(void* context, KingdomsUnit&) {
    return &static_cast<Match*>(context)->grid_link;
}

void log_remove(Match& match, KingdomsUnit& unit) {
    Seen& seen = match.log.add(match.remove_called);
    put(seen, match.units_buffer, match.unit_offset(unit));
}

void on_game_unit(void* context, KingdomsGame&, KingdomsUnit& unit) {
    log_remove(*static_cast<Match*>(context), unit);
}

void on_unit(void*, KingdomsUnit&) {
}

void on_feature(void*, KingdomsUnit&, int32_t, int32_t, int32_t, int32_t) {
}

void on_activity(void*, KingdomsUnit&, int32_t) {
}

void on_release_navigator(void*, oa::kingdoms::oa_ref32, int32_t) {
}

/// Binds every call a removal makes. A removal is logged once, at its first call.
void bind_removal(Match& match) {
    units::UnitCalls& calls = match.env.calls;
    calls.context = &match;
    calls.mission_removed = on_game_unit;
    calls.notify_removed = on_unit;
    calls.place_feature = on_feature;
    calls.notify_activity = on_activity;
    calls.release_navigator = on_release_navigator;
}

void walk_stop(void* context, KingdomsUnit& unit, int32_t which) {
    auto& match = *static_cast<Match*>(context);
    Seen& seen = match.log.add(match.stop_called);
    put(seen, match.units_buffer, match.unit_offset(unit));
    put_number(seen, static_cast<uint32_t>(which));
}

void walk_announce(void* context, KingdomsUnit& unit, int32_t kind) {
    auto& match = *static_cast<Match*>(context);
    Seen& seen = match.log.add(match.announce_called);
    put(seen, match.units_buffer, match.unit_offset(unit));
    put_number(seen, static_cast<uint32_t>(kind));
}

template <typename Case>
struct WalkFields {
    using Ref = std::remove_cvref_t<decltype(Case{}.game_begin)>;
    uint16_t Case::* type[8]{};
    uint32_t Case::* flags[8]{};
    Ref Case::* seat[8]{};
    uint32_t Case::* occupied[11]{};
    uint8_t Case::* status[11]{};
};

/// Where the walks' units sit in the reference cases: after the match.
constexpr uint32_t walk_units_at = next_buffer(first_buffer, 0x14ea0);

enum class Walk { type, every, seats, close };

/// The walks change nothing the cases record.
struct NoChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

template <typename Case, typename Call, typename Change>
void check_walk_cases(
    std::span<const Case> cases,
    std::span<const Call> calls,
    std::span<const Change> changes,
    const WalkFields<Case>& fields,
    Walk walk,
    int stop_called,
    int remove_called,
    int announce_called,
    int free_called,
    int8_t units_buffer,
    int8_t game_buffer
) {
    for (const Case& c : cases) {
        Match match{};
        match.units_buffer = units_buffer;
        match.stop_called = stop_called;
        match.remove_called = remove_called;
        match.announce_called = announce_called;
        bind_removal(match);
        KingdomsGame& game = *match.game;
        for (int row = 0; row < 11; ++row) {
            game.players[row].occupied = c.*fields.occupied[row];
            game.players[row].status = c.*fields.status[row];
        }
        for (int u = 0; u < 8; ++u) {
            KingdomsUnit& unit = match.units[u];
            unit.slot_index = static_cast<uint16_t>(u);
            unit.type_index = c.*fields.type[u];
            unit.flags = c.*fields.flags[u];
            const auto& seat = c.*fields.seat[u];
            unit.seat = seat.buffer < 0 ? 0u : static_cast<uint32_t>(seat.offset / seat_bytes) + 1u;
        }
        const bool closed = c.game_begin.buffer < 0;
        const int slots = static_cast<int>(c.game_end.offset / unit_bytes) + 1;
        match.env.units = closed ? nullptr : match.units;
        match.env.unit_count = slots;
        game.unit_array_begin = closed ? 0u : walk_units_at;
        game.unit_array_end = walk_units_at + static_cast<uint32_t>(c.game_end.offset);
        game.hot_ids = c.game_hot_ids;
        game.plot_buffer = c.game_plot_buffer;
        game.hot_index = static_cast<int32_t>(c.game_hot_index);
        std::byte before[0x14];
        std::memcpy(before, bytes_of(&game) + 0x14e84, sizeof before);

        DeathHooks hooks{};
        hooks.context = &match;
        hooks.stop_orders = walk_stop;
        hooks.announce_death = walk_announce;
        if constexpr (requires { c.type; }) {
            sim_kill_live_units_of_type(match.env, static_cast<int16_t>(c.type), hooks);
        } else if (walk == Walk::every) {
            sim_kill_every_live_unit(match.env, hooks);
        } else if (walk == Walk::seats) {
            sim_kill_units_on_playing_seats(match.env, hooks);
        } else {
            sim_free_unit_pool(match.env, hooks);
        }

        // The releases of the close are the caller's: its storage stays.
        Call kept[64]{};
        std::size_t kept_count = 0;
        for (const Call& call : calls.subspan(c.first_call, c.call_count)) {
            if (static_cast<int>(call.called) != free_called && kept_count < 64) {
                kept[kept_count++] = call;
            }
        }
        expect_calls(match.log, std::span<const Call>{kept, kept_count}, c.name);

        if constexpr (requires { c.first_change; }) {
            std::byte want[0x14];
            std::memcpy(want, before, sizeof want);
            for (const Change& change : changes.subspan(c.first_change, c.change_count)) {
                if (change.buffer == game_buffer && change.offset >= 0x14e84 &&
                    change.offset < 0x14e84 + sizeof want) {
                    want[change.offset - 0x14e84] = static_cast<std::byte>(change.value);
                }
                OA_CHECK(
                    change.buffer == game_buffer && change.offset >= 0x14e84 &&
                    change.offset < 0x14e84 + sizeof want
                );
            }
            OA_CHECK(std::memcmp(want, bytes_of(&game) + 0x14e84, sizeof want) == 0);
            OA_CHECK(match.env.unit_count == 0);
            OA_CHECK(match.env.units == nullptr);
        }
    }
}

constexpr WalkFields<KillTypeCase> kill_type_fields{
    {&KillTypeCase::units_u0_type,
     &KillTypeCase::units_u1_type,
     &KillTypeCase::units_u2_type,
     &KillTypeCase::units_u3_type,
     &KillTypeCase::units_u4_type,
     &KillTypeCase::units_u5_type,
     &KillTypeCase::units_u6_type,
     &KillTypeCase::units_u7_type},
    {&KillTypeCase::units_u0_flags,
     &KillTypeCase::units_u1_flags,
     &KillTypeCase::units_u2_flags,
     &KillTypeCase::units_u3_flags,
     &KillTypeCase::units_u4_flags,
     &KillTypeCase::units_u5_flags,
     &KillTypeCase::units_u6_flags,
     &KillTypeCase::units_u7_flags},
    {&KillTypeCase::units_u0_seat,
     &KillTypeCase::units_u1_seat,
     &KillTypeCase::units_u2_seat,
     &KillTypeCase::units_u3_seat,
     &KillTypeCase::units_u4_seat,
     &KillTypeCase::units_u5_seat,
     &KillTypeCase::units_u6_seat,
     &KillTypeCase::units_u7_seat},
    {&KillTypeCase::players_p0_occupied,
     &KillTypeCase::players_p1_occupied,
     &KillTypeCase::players_p2_occupied,
     &KillTypeCase::players_p3_occupied,
     &KillTypeCase::players_p4_occupied,
     &KillTypeCase::players_p5_occupied,
     &KillTypeCase::players_p6_occupied,
     &KillTypeCase::players_p7_occupied,
     &KillTypeCase::players_p8_occupied,
     &KillTypeCase::players_p9_occupied,
     &KillTypeCase::players_p10_occupied},
    {&KillTypeCase::players_p0_status,
     &KillTypeCase::players_p1_status,
     &KillTypeCase::players_p2_status,
     &KillTypeCase::players_p3_status,
     &KillTypeCase::players_p4_status,
     &KillTypeCase::players_p5_status,
     &KillTypeCase::players_p6_status,
     &KillTypeCase::players_p7_status,
     &KillTypeCase::players_p8_status,
     &KillTypeCase::players_p9_status,
     &KillTypeCase::players_p10_status},
};

constexpr WalkFields<KillEveryCase> kill_every_fields{
    {&KillEveryCase::units_u0_type,
     &KillEveryCase::units_u1_type,
     &KillEveryCase::units_u2_type,
     &KillEveryCase::units_u3_type,
     &KillEveryCase::units_u4_type,
     &KillEveryCase::units_u5_type,
     &KillEveryCase::units_u6_type,
     &KillEveryCase::units_u7_type},
    {&KillEveryCase::units_u0_flags,
     &KillEveryCase::units_u1_flags,
     &KillEveryCase::units_u2_flags,
     &KillEveryCase::units_u3_flags,
     &KillEveryCase::units_u4_flags,
     &KillEveryCase::units_u5_flags,
     &KillEveryCase::units_u6_flags,
     &KillEveryCase::units_u7_flags},
    {&KillEveryCase::units_u0_seat,
     &KillEveryCase::units_u1_seat,
     &KillEveryCase::units_u2_seat,
     &KillEveryCase::units_u3_seat,
     &KillEveryCase::units_u4_seat,
     &KillEveryCase::units_u5_seat,
     &KillEveryCase::units_u6_seat,
     &KillEveryCase::units_u7_seat},
    {&KillEveryCase::players_p0_occupied,
     &KillEveryCase::players_p1_occupied,
     &KillEveryCase::players_p2_occupied,
     &KillEveryCase::players_p3_occupied,
     &KillEveryCase::players_p4_occupied,
     &KillEveryCase::players_p5_occupied,
     &KillEveryCase::players_p6_occupied,
     &KillEveryCase::players_p7_occupied,
     &KillEveryCase::players_p8_occupied,
     &KillEveryCase::players_p9_occupied,
     &KillEveryCase::players_p10_occupied},
    {&KillEveryCase::players_p0_status,
     &KillEveryCase::players_p1_status,
     &KillEveryCase::players_p2_status,
     &KillEveryCase::players_p3_status,
     &KillEveryCase::players_p4_status,
     &KillEveryCase::players_p5_status,
     &KillEveryCase::players_p6_status,
     &KillEveryCase::players_p7_status,
     &KillEveryCase::players_p8_status,
     &KillEveryCase::players_p9_status,
     &KillEveryCase::players_p10_status},
};

constexpr WalkFields<KillSeatsCase> kill_seats_fields{
    {&KillSeatsCase::units_u0_type,
     &KillSeatsCase::units_u1_type,
     &KillSeatsCase::units_u2_type,
     &KillSeatsCase::units_u3_type,
     &KillSeatsCase::units_u4_type,
     &KillSeatsCase::units_u5_type,
     &KillSeatsCase::units_u6_type,
     &KillSeatsCase::units_u7_type},
    {&KillSeatsCase::units_u0_flags,
     &KillSeatsCase::units_u1_flags,
     &KillSeatsCase::units_u2_flags,
     &KillSeatsCase::units_u3_flags,
     &KillSeatsCase::units_u4_flags,
     &KillSeatsCase::units_u5_flags,
     &KillSeatsCase::units_u6_flags,
     &KillSeatsCase::units_u7_flags},
    {&KillSeatsCase::units_u0_seat,
     &KillSeatsCase::units_u1_seat,
     &KillSeatsCase::units_u2_seat,
     &KillSeatsCase::units_u3_seat,
     &KillSeatsCase::units_u4_seat,
     &KillSeatsCase::units_u5_seat,
     &KillSeatsCase::units_u6_seat,
     &KillSeatsCase::units_u7_seat},
    {&KillSeatsCase::players_p0_occupied,
     &KillSeatsCase::players_p1_occupied,
     &KillSeatsCase::players_p2_occupied,
     &KillSeatsCase::players_p3_occupied,
     &KillSeatsCase::players_p4_occupied,
     &KillSeatsCase::players_p5_occupied,
     &KillSeatsCase::players_p6_occupied,
     &KillSeatsCase::players_p7_occupied,
     &KillSeatsCase::players_p8_occupied,
     &KillSeatsCase::players_p9_occupied,
     &KillSeatsCase::players_p10_occupied},
    {&KillSeatsCase::players_p0_status,
     &KillSeatsCase::players_p1_status,
     &KillSeatsCase::players_p2_status,
     &KillSeatsCase::players_p3_status,
     &KillSeatsCase::players_p4_status,
     &KillSeatsCase::players_p5_status,
     &KillSeatsCase::players_p6_status,
     &KillSeatsCase::players_p7_status,
     &KillSeatsCase::players_p8_status,
     &KillSeatsCase::players_p9_status,
     &KillSeatsCase::players_p10_status},
};

constexpr WalkFields<FreePoolCase> free_pool_fields{
    {&FreePoolCase::units_u0_type,
     &FreePoolCase::units_u1_type,
     &FreePoolCase::units_u2_type,
     &FreePoolCase::units_u3_type,
     &FreePoolCase::units_u4_type,
     &FreePoolCase::units_u5_type,
     &FreePoolCase::units_u6_type,
     &FreePoolCase::units_u7_type},
    {&FreePoolCase::units_u0_flags,
     &FreePoolCase::units_u1_flags,
     &FreePoolCase::units_u2_flags,
     &FreePoolCase::units_u3_flags,
     &FreePoolCase::units_u4_flags,
     &FreePoolCase::units_u5_flags,
     &FreePoolCase::units_u6_flags,
     &FreePoolCase::units_u7_flags},
    {&FreePoolCase::units_u0_seat,
     &FreePoolCase::units_u1_seat,
     &FreePoolCase::units_u2_seat,
     &FreePoolCase::units_u3_seat,
     &FreePoolCase::units_u4_seat,
     &FreePoolCase::units_u5_seat,
     &FreePoolCase::units_u6_seat,
     &FreePoolCase::units_u7_seat},
    {&FreePoolCase::players_p0_occupied,
     &FreePoolCase::players_p1_occupied,
     &FreePoolCase::players_p2_occupied,
     &FreePoolCase::players_p3_occupied,
     &FreePoolCase::players_p4_occupied,
     &FreePoolCase::players_p5_occupied,
     &FreePoolCase::players_p6_occupied,
     &FreePoolCase::players_p7_occupied,
     &FreePoolCase::players_p8_occupied,
     &FreePoolCase::players_p9_occupied,
     &FreePoolCase::players_p10_occupied},
    {&FreePoolCase::players_p0_status,
     &FreePoolCase::players_p1_status,
     &FreePoolCase::players_p2_status,
     &FreePoolCase::players_p3_status,
     &FreePoolCase::players_p4_status,
     &FreePoolCase::players_p5_status,
     &FreePoolCase::players_p6_status,
     &FreePoolCase::players_p7_status,
     &FreePoolCase::players_p8_status,
     &FreePoolCase::players_p9_status,
     &FreePoolCase::players_p10_status},
};

void check_walks() {
    check_walk_cases<KillTypeCase, KillTypeCall, NoChange>(
        kill_type_cases,
        kill_type_calls,
        {},
        kill_type_fields,
        Walk::type,
        kill_type_calls_stop,
        kill_type_calls_remove,
        kill_type_calls_announce,
        kill_type_calls_free,
        kill_type_units,
        kill_type_game
    );
    check_walk_cases<KillEveryCase, KillEveryCall, NoChange>(
        kill_every_cases,
        kill_every_calls,
        {},
        kill_every_fields,
        Walk::every,
        kill_every_calls_stop,
        kill_every_calls_remove,
        kill_every_calls_announce,
        kill_every_calls_free,
        kill_every_units,
        kill_every_game
    );
    check_walk_cases<KillSeatsCase, KillSeatsCall, NoChange>(
        kill_seats_cases,
        kill_seats_calls,
        {},
        kill_seats_fields,
        Walk::seats,
        kill_seats_calls_stop,
        kill_seats_calls_remove,
        kill_seats_calls_announce,
        kill_seats_calls_free,
        kill_seats_units,
        kill_seats_game
    );
    check_walk_cases<FreePoolCase, FreePoolCall, FreePoolChange>(
        free_pool_cases,
        free_pool_calls,
        free_pool_changes,
        free_pool_fields,
        Walk::close,
        free_pool_calls_stop,
        free_pool_calls_remove,
        free_pool_calls_announce,
        free_pool_calls_free,
        free_pool_units,
        free_pool_game
    );
}

// The kill record ---------------------------------------------------------------

// clang-format off
// Reference cases, generated: set knmnnngzwk, 18 cases. Do not edit by hand.
enum UnitDeathBuffer : int8_t { unit_death_units, unit_death_game, unit_death_record, unit_death_machines, unit_death_scripts, unit_death_motions, unit_death_objects, unit_death_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnitDeathRef {
    int8_t buffer{};
    int64_t offset{};
};
struct UnitDeathCase {
    const char* name{};
    UnitDeathRef record_ref{};
    uint32_t local{};
    uint32_t units_u0_flags{};
    uint16_t units_u0_slot{};
    UnitDeathRef units_u0_chain{};
    UnitDeathRef units_u0_script{};
    UnitDeathRef units_u0_machine{};
    UnitDeathRef units_u0_motion{};
    UnitDeathRef units_u0_credit{};
    uint32_t units_u1_flags{};
    uint16_t units_u1_slot{};
    UnitDeathRef units_u1_chain{};
    UnitDeathRef units_u1_script{};
    UnitDeathRef units_u1_machine{};
    UnitDeathRef units_u1_motion{};
    UnitDeathRef units_u1_credit{};
    uint32_t units_u2_flags{};
    uint16_t units_u2_slot{};
    UnitDeathRef units_u2_chain{};
    UnitDeathRef units_u2_script{};
    UnitDeathRef units_u2_machine{};
    UnitDeathRef units_u2_motion{};
    UnitDeathRef units_u2_credit{};
    uint32_t units_u3_flags{};
    uint16_t units_u3_slot{};
    UnitDeathRef units_u3_chain{};
    UnitDeathRef units_u3_script{};
    UnitDeathRef units_u3_machine{};
    UnitDeathRef units_u3_motion{};
    UnitDeathRef units_u3_credit{};
    uint32_t units_u4_flags{};
    uint16_t units_u4_slot{};
    UnitDeathRef units_u4_chain{};
    UnitDeathRef units_u4_script{};
    UnitDeathRef units_u4_machine{};
    UnitDeathRef units_u4_motion{};
    UnitDeathRef units_u4_credit{};
    uint32_t units_u5_flags{};
    uint16_t units_u5_slot{};
    UnitDeathRef units_u5_chain{};
    UnitDeathRef units_u5_script{};
    UnitDeathRef units_u5_machine{};
    UnitDeathRef units_u5_motion{};
    UnitDeathRef units_u5_credit{};
    uint32_t units_u6_flags{};
    uint16_t units_u6_slot{};
    UnitDeathRef units_u6_chain{};
    UnitDeathRef units_u6_script{};
    UnitDeathRef units_u6_machine{};
    UnitDeathRef units_u6_motion{};
    UnitDeathRef units_u6_credit{};
    uint32_t units_u7_flags{};
    uint16_t units_u7_slot{};
    UnitDeathRef units_u7_chain{};
    UnitDeathRef units_u7_script{};
    UnitDeathRef units_u7_machine{};
    UnitDeathRef units_u7_motion{};
    UnitDeathRef units_u7_credit{};
    UnitDeathRef game_begin{};
    UnitDeathRef game_end{};
    uint8_t record_kind{};
    uint16_t record_slot{};
    uint32_t record_credit_word{};
    uint16_t record_killer{};
    int8_t record_severity{};
    uint8_t record_wreck{};
    uint8_t machines_hold0{};
    uint8_t machines_hold1{};
    uint8_t machines_hold2{};
    uint8_t machines_hold3{};
    uint8_t machines_hold4{};
    uint8_t machines_hold5{};
    uint8_t machines_hold6{};
    uint8_t machines_hold7{};
    UnitDeathRef motions_block0{};
    UnitDeathRef motions_block1{};
    UnitDeathRef motions_block2{};
    UnitDeathRef motions_block3{};
    UnitDeathRef motions_block4{};
    UnitDeathRef motions_block5{};
    UnitDeathRef motions_block6{};
    UnitDeathRef motions_block7{};
    UnitDeathRef objects_table0{};
    UnitDeathRef objects_table1{};
    UnitDeathRef objects_table2{};
    UnitDeathRef objects_table3{};
    UnitDeathRef objects_table4{};
    UnitDeathRef objects_table5{};
    UnitDeathRef objects_table6{};
    UnitDeathRef objects_table7{};
    uint32_t table_stop{};
    UnitDeathRef match{};
    /// Index into unit_death_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into unit_death_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr UnitDeathCase unit_death_cases[] = {
    {"dying runs and returns 0", {unit_death_record, 0}, 0u, 16777216u, 0u, {-1, 0}, {unit_death_scripts, 0}, {unit_death_machines, 0}, {-1, 0}, {-1, 0}, 16777216u, 1u, {-1, 0}, {unit_death_scripts, 64}, {unit_death_machines, 64}, {-1, 0}, {-1, 0}, 16777216u, 2u, {-1, 0}, {unit_death_scripts, 128}, {unit_death_machines, 128}, {-1, 0}, {-1, 0}, 16777216u, 3u, {-1, 0}, {unit_death_scripts, 192}, {unit_death_machines, 192}, {-1, 0}, {-1, 0}, 16777216u, 4u, {-1, 0}, {unit_death_scripts, 256}, {unit_death_machines, 256}, {-1, 0}, {-1, 0}, 16777216u, 5u, {-1, 0}, {unit_death_scripts, 320}, {unit_death_machines, 320}, {-1, 0}, {-1, 0}, 16777216u, 6u, {-1, 0}, {unit_death_scripts, 384}, {unit_death_machines, 384}, {-1, 0}, {-1, 0}, 16777216u, 7u, {-1, 0}, {unit_death_scripts, 448}, {unit_death_machines, 448}, {-1, 0}, {-1, 0}, {unit_death_units, 0}, {unit_death_units, 1560}, 1u, 2u, 305419896u, 3u, 5, 19u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, 5447369u, {unit_death_game, 0}, 0, 8, 0, 10},
    {"killer one past the last slot", {unit_death_record, 0}, 0u, 16777216u, 0u, {-1, 0}, {unit_death_scripts, 0}, {unit_death_machines, 0}, {-1, 0}, {-1, 0}, 16777216u, 1u, {-1, 0}, {unit_death_scripts, 64}, {unit_death_machines, 64}, {-1, 0}, {-1, 0}, 16777216u, 2u, {-1, 0}, {unit_death_scripts, 128}, {unit_death_machines, 128}, {-1, 0}, {-1, 0}, 16777216u, 3u, {-1, 0}, {unit_death_scripts, 192}, {unit_death_machines, 192}, {-1, 0}, {-1, 0}, 16777216u, 4u, {-1, 0}, {unit_death_scripts, 256}, {unit_death_machines, 256}, {-1, 0}, {-1, 0}, 16777216u, 5u, {-1, 0}, {unit_death_scripts, 320}, {unit_death_machines, 320}, {-1, 0}, {-1, 0}, 16777216u, 6u, {-1, 0}, {unit_death_scripts, 384}, {unit_death_machines, 384}, {-1, 0}, {-1, 0}, 16777216u, 7u, {-1, 0}, {unit_death_scripts, 448}, {unit_death_machines, 448}, {-1, 0}, {-1, 0}, {unit_death_units, 0}, {unit_death_units, 1560}, 1u, 2u, 305419896u, 6u, 5, 19u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, 5447369u, {unit_death_game, 0}, 8, 5, 10, 10},
    {"killer 0", {unit_death_record, 0}, 0u, 16777216u, 0u, {-1, 0}, {unit_death_scripts, 0}, {unit_death_machines, 0}, {-1, 0}, {-1, 0}, 16777216u, 1u, {-1, 0}, {unit_death_scripts, 64}, {unit_death_machines, 64}, {-1, 0}, {-1, 0}, 16777216u, 2u, {-1, 0}, {unit_death_scripts, 128}, {unit_death_machines, 128}, {-1, 0}, {-1, 0}, 16777216u, 3u, {-1, 0}, {unit_death_scripts, 192}, {unit_death_machines, 192}, {-1, 0}, {-1, 0}, 16777216u, 4u, {-1, 0}, {unit_death_scripts, 256}, {unit_death_machines, 256}, {-1, 0}, {-1, 0}, 16777216u, 5u, {-1, 0}, {unit_death_scripts, 320}, {unit_death_machines, 320}, {-1, 0}, {-1, 0}, 16777216u, 6u, {-1, 0}, {unit_death_scripts, 384}, {unit_death_machines, 384}, {-1, 0}, {-1, 0}, 16777216u, 7u, {-1, 0}, {unit_death_scripts, 448}, {unit_death_machines, 448}, {-1, 0}, {-1, 0}, {unit_death_units, 0}, {unit_death_units, 1560}, 1u, 2u, 305419896u, 0u, 5, 19u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, 5447369u, {unit_death_game, 0}, 13, 5, 20, 10},
    {"slot one past the last slot", {unit_death_record, 0}, 0u, 16777216u, 0u, {-1, 0}, {unit_death_scripts, 0}, {unit_death_machines, 0}, {-1, 0}, {-1, 0}, 16777216u, 1u, {-1, 0}, {unit_death_scripts, 64}, {unit_death_machines, 64}, {-1, 0}, {-1, 0}, 16777216u, 2u, {-1, 0}, {unit_death_scripts, 128}, {unit_death_machines, 128}, {-1, 0}, {-1, 0}, 16777216u, 3u, {-1, 0}, {unit_death_scripts, 192}, {unit_death_machines, 192}, {-1, 0}, {-1, 0}, 16777216u, 4u, {-1, 0}, {unit_death_scripts, 256}, {unit_death_machines, 256}, {-1, 0}, {-1, 0}, 16777216u, 5u, {-1, 0}, {unit_death_scripts, 320}, {unit_death_machines, 320}, {-1, 0}, {-1, 0}, 16777216u, 6u, {-1, 0}, {unit_death_scripts, 384}, {unit_death_machines, 384}, {-1, 0}, {-1, 0}, 16777216u, 7u, {-1, 0}, {unit_death_scripts, 448}, {unit_death_machines, 448}, {-1, 0}, {-1, 0}, {unit_death_units, 0}, {unit_death_units, 1560}, 1u, 6u, 305419896u, 3u, 5, 19u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, 5447369u, {unit_death_game, 0}, 18, 0, 30, 0},
    {"slot 0", {unit_death_record, 0}, 0u, 16777216u, 0u, {-1, 0}, {unit_death_scripts, 0}, {unit_death_machines, 0}, {-1, 0}, {-1, 0}, 16777216u, 1u, {-1, 0}, {unit_death_scripts, 64}, {unit_death_machines, 64}, {-1, 0}, {-1, 0}, 16777216u, 2u, {-1, 0}, {unit_death_scripts, 128}, {unit_death_machines, 128}, {-1, 0}, {-1, 0}, 16777216u, 3u, {-1, 0}, {unit_death_scripts, 192}, {unit_death_machines, 192}, {-1, 0}, {-1, 0}, 16777216u, 4u, {-1, 0}, {unit_death_scripts, 256}, {unit_death_machines, 256}, {-1, 0}, {-1, 0}, 16777216u, 5u, {-1, 0}, {unit_death_scripts, 320}, {unit_death_machines, 320}, {-1, 0}, {-1, 0}, 16777216u, 6u, {-1, 0}, {unit_death_scripts, 384}, {unit_death_machines, 384}, {-1, 0}, {-1, 0}, 16777216u, 7u, {-1, 0}, {unit_death_scripts, 448}, {unit_death_machines, 448}, {-1, 0}, {-1, 0}, {unit_death_units, 0}, {unit_death_units, 1560}, 1u, 0u, 305419896u, 3u, 5, 19u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, 5447369u, {unit_death_game, 0}, 18, 0, 30, 0},
    {"wreck 0xa0 removes at once", {unit_death_record, 0}, 0u, 16777216u, 0u, {-1, 0}, {unit_death_scripts, 0}, {unit_death_machines, 0}, {-1, 0}, {-1, 0}, 16777216u, 1u, {-1, 0}, {unit_death_scripts, 64}, {unit_death_machines, 64}, {-1, 0}, {-1, 0}, 16777216u, 2u, {-1, 0}, {unit_death_scripts, 128}, {unit_death_machines, 128}, {-1, 0}, {-1, 0}, 16777216u, 3u, {-1, 0}, {unit_death_scripts, 192}, {unit_death_machines, 192}, {-1, 0}, {-1, 0}, 16777216u, 4u, {-1, 0}, {unit_death_scripts, 256}, {unit_death_machines, 256}, {-1, 0}, {-1, 0}, 16777216u, 5u, {-1, 0}, {unit_death_scripts, 320}, {unit_death_machines, 320}, {-1, 0}, {-1, 0}, 16777216u, 6u, {-1, 0}, {unit_death_scripts, 384}, {unit_death_machines, 384}, {-1, 0}, {-1, 0}, 16777216u, 7u, {-1, 0}, {unit_death_scripts, 448}, {unit_death_machines, 448}, {-1, 0}, {-1, 0}, {unit_death_units, 0}, {unit_death_units, 1560}, 1u, 2u, 305419896u, 3u, 5, 160u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, 5447369u, {unit_death_game, 0}, 18, 6, 30, 8},
    {"severity 0 and hold 1", {unit_death_record, 0}, 0u, 16777216u, 0u, {-1, 0}, {unit_death_scripts, 0}, {unit_death_machines, 0}, {-1, 0}, {-1, 0}, 16777216u, 1u, {-1, 0}, {unit_death_scripts, 64}, {unit_death_machines, 64}, {-1, 0}, {-1, 0}, 16777216u, 2u, {-1, 0}, {unit_death_scripts, 128}, {unit_death_machines, 128}, {-1, 0}, {-1, 0}, 16777216u, 3u, {-1, 0}, {unit_death_scripts, 192}, {unit_death_machines, 192}, {-1, 0}, {-1, 0}, 16777216u, 4u, {-1, 0}, {unit_death_scripts, 256}, {unit_death_machines, 256}, {-1, 0}, {-1, 0}, 16777216u, 5u, {-1, 0}, {unit_death_scripts, 320}, {unit_death_machines, 320}, {-1, 0}, {-1, 0}, 16777216u, 6u, {-1, 0}, {unit_death_scripts, 384}, {unit_death_machines, 384}, {-1, 0}, {-1, 0}, 16777216u, 7u, {-1, 0}, {unit_death_scripts, 448}, {unit_death_machines, 448}, {-1, 0}, {-1, 0}, {unit_death_units, 0}, {unit_death_units, 1560}, 1u, 2u, 305419896u, 3u, 0, 128u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, 5447369u, {unit_death_game, 0}, 24, 7, 38, 5},
    {"dying absent and hold 0", {unit_death_record, 0}, 0u, 16777216u, 0u, {-1, 0}, {unit_death_scripts, 0}, {unit_death_machines, 0}, {-1, 0}, {-1, 0}, 16777216u, 1u, {-1, 0}, {unit_death_scripts, 64}, {unit_death_machines, 64}, {-1, 0}, {-1, 0}, 16777216u, 2u, {-1, 0}, {unit_death_scripts, 128}, {unit_death_machines, 128}, {-1, 0}, {-1, 0}, 16777216u, 3u, {-1, 0}, {unit_death_scripts, 192}, {unit_death_machines, 192}, {-1, 0}, {-1, 0}, 16777216u, 4u, {-1, 0}, {unit_death_scripts, 256}, {unit_death_machines, 256}, {-1, 0}, {-1, 0}, 16777216u, 5u, {-1, 0}, {unit_death_scripts, 320}, {unit_death_machines, 320}, {-1, 0}, {-1, 0}, 16777216u, 6u, {-1, 0}, {unit_death_scripts, 384}, {unit_death_machines, 384}, {-1, 0}, {-1, 0}, 16777216u, 7u, {-1, 0}, {unit_death_scripts, 448}, {unit_death_machines, 448}, {-1, 0}, {-1, 0}, {unit_death_units, 0}, {unit_death_units, 1560}, 1u, 2u, 305419896u, 3u, 5, 19u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, 5447369u, {unit_death_game, 0}, 31, 6, 43, 8},
    {"severity 127 wreck 0xff", {unit_death_record, 0}, 0u, 16777216u, 0u, {-1, 0}, {unit_death_scripts, 0}, {unit_death_machines, 0}, {-1, 0}, {-1, 0}, 16777216u, 1u, {-1, 0}, {unit_death_scripts, 64}, {unit_death_machines, 64}, {-1, 0}, {-1, 0}, 16777216u, 2u, {-1, 0}, {unit_death_scripts, 128}, {unit_death_machines, 128}, {-1, 0}, {-1, 0}, 16777216u, 3u, {-1, 0}, {unit_death_scripts, 192}, {unit_death_machines, 192}, {-1, 0}, {-1, 0}, 16777216u, 4u, {-1, 0}, {unit_death_scripts, 256}, {unit_death_machines, 256}, {-1, 0}, {-1, 0}, 16777216u, 5u, {-1, 0}, {unit_death_scripts, 320}, {unit_death_machines, 320}, {-1, 0}, {-1, 0}, 16777216u, 6u, {-1, 0}, {unit_death_scripts, 384}, {unit_death_machines, 384}, {-1, 0}, {-1, 0}, 16777216u, 7u, {-1, 0}, {unit_death_scripts, 448}, {unit_death_machines, 448}, {-1, 0}, {-1, 0}, {unit_death_units, 0}, {unit_death_units, 1560}, 1u, 2u, 305419896u, 3u, 127, 255u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, 5447369u, {unit_death_game, 0}, 37, 8, 51, 10},
    {"carried, detach keeps the link", {unit_death_record, 0}, 0u, 16777216u, 0u, {-1, 0}, {unit_death_scripts, 0}, {unit_death_machines, 0}, {-1, 0}, {-1, 0}, 16777216u, 1u, {-1, 0}, {unit_death_scripts, 64}, {unit_death_machines, 64}, {-1, 0}, {-1, 0}, 16777216u, 2u, {unit_death_units, 1248}, {unit_death_scripts, 128}, {unit_death_machines, 128}, {-1, 0}, {-1, 0}, 16777216u, 3u, {-1, 0}, {unit_death_scripts, 192}, {unit_death_machines, 192}, {-1, 0}, {-1, 0}, 16777216u, 4u, {-1, 0}, {unit_death_scripts, 256}, {unit_death_machines, 256}, {-1, 0}, {-1, 0}, 16777216u, 5u, {-1, 0}, {unit_death_scripts, 320}, {unit_death_machines, 320}, {-1, 0}, {-1, 0}, 16777216u, 6u, {-1, 0}, {unit_death_scripts, 384}, {unit_death_machines, 384}, {-1, 0}, {-1, 0}, 16777216u, 7u, {-1, 0}, {unit_death_scripts, 448}, {unit_death_machines, 448}, {-1, 0}, {-1, 0}, {unit_death_units, 0}, {unit_death_units, 1560}, 1u, 2u, 305419896u, 3u, 5, 19u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, 5447369u, {unit_death_game, 0}, 45, 16, 61, 18},
    {"carried unit is the last slot", {unit_death_record, 0}, 0u, 16777216u, 0u, {-1, 0}, {unit_death_scripts, 0}, {unit_death_machines, 0}, {-1, 0}, {-1, 0}, 16777216u, 1u, {-1, 0}, {unit_death_scripts, 64}, {unit_death_machines, 64}, {-1, 0}, {-1, 0}, 16777216u, 2u, {unit_death_units, 1560}, {unit_death_scripts, 128}, {unit_death_machines, 128}, {-1, 0}, {-1, 0}, 16777216u, 3u, {-1, 0}, {unit_death_scripts, 192}, {unit_death_machines, 192}, {-1, 0}, {-1, 0}, 16777216u, 4u, {-1, 0}, {unit_death_scripts, 256}, {unit_death_machines, 256}, {-1, 0}, {-1, 0}, 16777216u, 5u, {-1, 0}, {unit_death_scripts, 320}, {unit_death_machines, 320}, {-1, 0}, {-1, 0}, 16777216u, 6u, {-1, 0}, {unit_death_scripts, 384}, {unit_death_machines, 384}, {-1, 0}, {-1, 0}, 16777216u, 7u, {-1, 0}, {unit_death_scripts, 448}, {unit_death_machines, 448}, {-1, 0}, {-1, 0}, {unit_death_units, 0}, {unit_death_units, 1560}, 1u, 2u, 305419896u, 3u, 5, 19u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, 5447369u, {unit_death_game, 0}, 61, 16, 79, 18},
    {"motion record without object", {unit_death_record, 0}, 0u, 16777216u, 0u, {-1, 0}, {unit_death_scripts, 0}, {unit_death_machines, 0}, {-1, 0}, {-1, 0}, 16777216u, 1u, {-1, 0}, {unit_death_scripts, 64}, {unit_death_machines, 64}, {-1, 0}, {-1, 0}, 16777216u, 2u, {-1, 0}, {unit_death_scripts, 128}, {unit_death_machines, 128}, {unit_death_motions, 16}, {-1, 0}, 16777216u, 3u, {-1, 0}, {unit_death_scripts, 192}, {unit_death_machines, 192}, {-1, 0}, {-1, 0}, 16777216u, 4u, {-1, 0}, {unit_death_scripts, 256}, {unit_death_machines, 256}, {-1, 0}, {-1, 0}, 16777216u, 5u, {-1, 0}, {unit_death_scripts, 320}, {unit_death_machines, 320}, {-1, 0}, {-1, 0}, 16777216u, 6u, {-1, 0}, {unit_death_scripts, 384}, {unit_death_machines, 384}, {-1, 0}, {-1, 0}, 16777216u, 7u, {-1, 0}, {unit_death_scripts, 448}, {unit_death_machines, 448}, {-1, 0}, {-1, 0}, {unit_death_units, 0}, {unit_death_units, 1560}, 1u, 2u, 305419896u, 3u, 5, 19u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, 5447369u, {unit_death_game, 0}, 77, 8, 97, 10},
    {"motion record is the last block", {unit_death_record, 0}, 0u, 16777216u, 0u, {-1, 0}, {unit_death_scripts, 0}, {unit_death_machines, 0}, {-1, 0}, {-1, 0}, 16777216u, 1u, {-1, 0}, {unit_death_scripts, 64}, {unit_death_machines, 64}, {-1, 0}, {-1, 0}, 16777216u, 2u, {-1, 0}, {unit_death_scripts, 128}, {unit_death_machines, 128}, {unit_death_motions, 56}, {-1, 0}, 16777216u, 3u, {-1, 0}, {unit_death_scripts, 192}, {unit_death_machines, 192}, {-1, 0}, {-1, 0}, 16777216u, 4u, {-1, 0}, {unit_death_scripts, 256}, {unit_death_machines, 256}, {-1, 0}, {-1, 0}, 16777216u, 5u, {-1, 0}, {unit_death_scripts, 320}, {unit_death_machines, 320}, {-1, 0}, {-1, 0}, 16777216u, 6u, {-1, 0}, {unit_death_scripts, 384}, {unit_death_machines, 384}, {-1, 0}, {-1, 0}, 16777216u, 7u, {-1, 0}, {unit_death_scripts, 448}, {unit_death_machines, 448}, {-1, 0}, {-1, 0}, {unit_death_units, 0}, {unit_death_units, 1560}, 1u, 2u, 305419896u, 3u, 5, 19u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {unit_death_objects, 56}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, 5447369u, {unit_death_game, 0}, 85, 8, 107, 11},
    {"flags with the drop bit and low bits", {unit_death_record, 0}, 0u, 16777216u, 0u, {-1, 0}, {unit_death_scripts, 0}, {unit_death_machines, 0}, {-1, 0}, {-1, 0}, 16777216u, 1u, {-1, 0}, {unit_death_scripts, 64}, {unit_death_machines, 64}, {-1, 0}, {-1, 0}, 2701131793u, 2u, {-1, 0}, {unit_death_scripts, 128}, {unit_death_machines, 128}, {-1, 0}, {-1, 0}, 16777216u, 3u, {-1, 0}, {unit_death_scripts, 192}, {unit_death_machines, 192}, {-1, 0}, {-1, 0}, 16777216u, 4u, {-1, 0}, {unit_death_scripts, 256}, {unit_death_machines, 256}, {-1, 0}, {-1, 0}, 16777216u, 5u, {-1, 0}, {unit_death_scripts, 320}, {unit_death_machines, 320}, {-1, 0}, {-1, 0}, 16777216u, 6u, {-1, 0}, {unit_death_scripts, 384}, {unit_death_machines, 384}, {-1, 0}, {-1, 0}, 16777216u, 7u, {-1, 0}, {unit_death_scripts, 448}, {unit_death_machines, 448}, {-1, 0}, {-1, 0}, {unit_death_units, 0}, {unit_death_units, 1560}, 1u, 2u, 305419896u, 3u, 5, 19u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, 5447369u, {unit_death_game, 0}, 93, 8, 118, 9},
    {"stale credit, killer not alive", {unit_death_record, 0}, 0u, 16777216u, 0u, {-1, 0}, {unit_death_scripts, 0}, {unit_death_machines, 0}, {-1, 0}, {-1, 0}, 16777216u, 1u, {-1, 0}, {unit_death_scripts, 64}, {unit_death_machines, 64}, {-1, 0}, {-1, 0}, 16777216u, 2u, {-1, 0}, {unit_death_scripts, 128}, {unit_death_machines, 128}, {-1, 0}, {unit_death_units, 312}, 16777216u, 3u, {-1, 0}, {unit_death_scripts, 192}, {unit_death_machines, 192}, {-1, 0}, {-1, 0}, 0u, 4u, {-1, 0}, {unit_death_scripts, 256}, {unit_death_machines, 256}, {-1, 0}, {-1, 0}, 16777216u, 5u, {-1, 0}, {unit_death_scripts, 320}, {unit_death_machines, 320}, {-1, 0}, {-1, 0}, 16777216u, 6u, {-1, 0}, {unit_death_scripts, 384}, {unit_death_machines, 384}, {-1, 0}, {-1, 0}, 16777216u, 7u, {-1, 0}, {unit_death_scripts, 448}, {unit_death_machines, 448}, {-1, 0}, {-1, 0}, {unit_death_units, 0}, {unit_death_units, 1560}, 1u, 2u, 305419896u, 4u, 5, 19u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, 5447369u, {unit_death_game, 0}, 101, 8, 127, 10},
    {"severity 1", {unit_death_record, 0}, 0u, 16777216u, 0u, {-1, 0}, {unit_death_scripts, 0}, {unit_death_machines, 0}, {-1, 0}, {-1, 0}, 16777216u, 1u, {-1, 0}, {unit_death_scripts, 64}, {unit_death_machines, 64}, {-1, 0}, {-1, 0}, 16777216u, 2u, {-1, 0}, {unit_death_scripts, 128}, {unit_death_machines, 128}, {-1, 0}, {-1, 0}, 16777216u, 3u, {-1, 0}, {unit_death_scripts, 192}, {unit_death_machines, 192}, {-1, 0}, {-1, 0}, 16777216u, 4u, {-1, 0}, {unit_death_scripts, 256}, {unit_death_machines, 256}, {-1, 0}, {-1, 0}, 16777216u, 5u, {-1, 0}, {unit_death_scripts, 320}, {unit_death_machines, 320}, {-1, 0}, {-1, 0}, 16777216u, 6u, {-1, 0}, {unit_death_scripts, 384}, {unit_death_machines, 384}, {-1, 0}, {-1, 0}, 16777216u, 7u, {-1, 0}, {unit_death_scripts, 448}, {unit_death_machines, 448}, {-1, 0}, {-1, 0}, {unit_death_units, 0}, {unit_death_units, 1560}, 1u, 2u, 305419896u, 3u, 1, 49u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, 5447369u, {unit_death_game, 0}, 109, 8, 137, 10},
    {"carried unit held", {unit_death_record, 0}, 0u, 16777216u, 0u, {-1, 0}, {unit_death_scripts, 0}, {unit_death_machines, 0}, {-1, 0}, {-1, 0}, 16777216u, 1u, {-1, 0}, {unit_death_scripts, 64}, {unit_death_machines, 64}, {-1, 0}, {-1, 0}, 16777216u, 2u, {unit_death_units, 1248}, {unit_death_scripts, 128}, {unit_death_machines, 128}, {-1, 0}, {-1, 0}, 16777216u, 3u, {-1, 0}, {unit_death_scripts, 192}, {unit_death_machines, 192}, {-1, 0}, {-1, 0}, 16777216u, 4u, {-1, 0}, {unit_death_scripts, 256}, {unit_death_machines, 256}, {-1, 0}, {-1, 0}, 16777216u, 5u, {-1, 0}, {unit_death_scripts, 320}, {unit_death_machines, 320}, {-1, 0}, {-1, 0}, 16777216u, 6u, {-1, 0}, {unit_death_scripts, 384}, {unit_death_machines, 384}, {-1, 0}, {-1, 0}, 16777216u, 7u, {-1, 0}, {unit_death_scripts, 448}, {unit_death_machines, 448}, {-1, 0}, {-1, 0}, {unit_death_units, 0}, {unit_death_units, 1560}, 1u, 2u, 305419896u, 3u, 5, 19u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, 5447369u, {unit_death_game, 0}, 117, 17, 147, 18},
    {"motion and carried", {unit_death_record, 0}, 0u, 16777216u, 0u, {-1, 0}, {unit_death_scripts, 0}, {unit_death_machines, 0}, {-1, 0}, {-1, 0}, 16777216u, 1u, {-1, 0}, {unit_death_scripts, 64}, {unit_death_machines, 64}, {-1, 0}, {-1, 0}, 16777216u, 2u, {unit_death_units, 936}, {unit_death_scripts, 128}, {unit_death_machines, 128}, {unit_death_motions, 16}, {-1, 0}, 16777216u, 3u, {-1, 0}, {unit_death_scripts, 192}, {unit_death_machines, 192}, {unit_death_motions, 24}, {-1, 0}, 16777216u, 4u, {-1, 0}, {unit_death_scripts, 256}, {unit_death_machines, 256}, {-1, 0}, {-1, 0}, 16777216u, 5u, {-1, 0}, {unit_death_scripts, 320}, {unit_death_machines, 320}, {-1, 0}, {-1, 0}, 16777216u, 6u, {-1, 0}, {unit_death_scripts, 384}, {unit_death_machines, 384}, {-1, 0}, {-1, 0}, 16777216u, 7u, {-1, 0}, {unit_death_scripts, 448}, {unit_death_machines, 448}, {-1, 0}, {-1, 0}, {unit_death_units, 0}, {unit_death_units, 1560}, 1u, 2u, 305419896u, 3u, 5, 19u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {unit_death_objects, 16}, {unit_death_objects, 24}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, {unit_death_table, 0}, 5447369u, {unit_death_game, 0}, 134, 16, 165, 20},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UnitDeathChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr UnitDeathChange unit_death_changes[] = {
    {unit_death_units, 872, 0xa8},
    {unit_death_units, 873, 0x13},
    {unit_death_units, 875, 0x38},
    {unit_death_units, 876, 0x0a},
    {unit_death_units, 901, 0x05},
    {unit_death_units, 902, 0x13},
    {unit_death_units, 929, 0x10},
    {unit_death_units, 931, 0x11},
    {unit_death_units, 876, 0x0a},
    {unit_death_units, 901, 0x05},
    {unit_death_units, 902, 0x13},
    {unit_death_units, 929, 0x10},
    {unit_death_units, 931, 0x11},
    {unit_death_units, 876, 0x0a},
    {unit_death_units, 901, 0x05},
    {unit_death_units, 902, 0x13},
    {unit_death_units, 929, 0x10},
    {unit_death_units, 931, 0x11},
    {unit_death_units, 872, 0xa8},
    {unit_death_units, 873, 0x13},
    {unit_death_units, 875, 0x38},
    {unit_death_units, 876, 0x0a},
    {unit_death_units, 901, 0x05},
    {unit_death_units, 902, 0xa0},
    {unit_death_units, 872, 0xa8},
    {unit_death_units, 873, 0x13},
    {unit_death_units, 875, 0x38},
    {unit_death_units, 876, 0x0a},
    {unit_death_units, 902, 0x80},
    {unit_death_units, 929, 0x10},
    {unit_death_units, 931, 0x11},
    {unit_death_units, 872, 0xa8},
    {unit_death_units, 873, 0x13},
    {unit_death_units, 875, 0x38},
    {unit_death_units, 876, 0x0a},
    {unit_death_units, 901, 0x05},
    {unit_death_units, 902, 0x13},
    {unit_death_units, 872, 0xa8},
    {unit_death_units, 873, 0x13},
    {unit_death_units, 875, 0x38},
    {unit_death_units, 876, 0x0a},
    {unit_death_units, 901, 0x7f},
    {unit_death_units, 902, 0xff},
    {unit_death_units, 929, 0x10},
    {unit_death_units, 931, 0x11},
    {unit_death_units, 796, 0x00},
    {unit_death_units, 797, 0x00},
    {unit_death_units, 799, 0x00},
    {unit_death_units, 872, 0xa8},
    {unit_death_units, 873, 0x13},
    {unit_death_units, 875, 0x38},
    {unit_death_units, 876, 0x0a},
    {unit_death_units, 901, 0x05},
    {unit_death_units, 902, 0x13},
    {unit_death_units, 929, 0x10},
    {unit_death_units, 931, 0x11},
    {unit_death_units, 1496, 0xa8},
    {unit_death_units, 1497, 0x13},
    {unit_death_units, 1499, 0x38},
    {unit_death_units, 1500, 0x0a},
    {unit_death_units, 1526, 0x80},
    {unit_death_units, 796, 0x00},
    {unit_death_units, 797, 0x00},
    {unit_death_units, 799, 0x00},
    {unit_death_units, 872, 0xa8},
    {unit_death_units, 873, 0x13},
    {unit_death_units, 875, 0x38},
    {unit_death_units, 876, 0x0a},
    {unit_death_units, 901, 0x05},
    {unit_death_units, 902, 0x13},
    {unit_death_units, 929, 0x10},
    {unit_death_units, 931, 0x11},
    {unit_death_units, 1808, 0xa8},
    {unit_death_units, 1809, 0x13},
    {unit_death_units, 1811, 0x38},
    {unit_death_units, 1812, 0x0a},
    {unit_death_units, 1838, 0x80},
    {unit_death_units, 872, 0xa8},
    {unit_death_units, 873, 0x13},
    {unit_death_units, 875, 0x38},
    {unit_death_units, 876, 0x0a},
    {unit_death_units, 901, 0x05},
    {unit_death_units, 902, 0x13},
    {unit_death_units, 929, 0x10},
    {unit_death_units, 931, 0x11},
    {unit_death_units, 872, 0xa8},
    {unit_death_units, 873, 0x13},
    {unit_death_units, 875, 0x38},
    {unit_death_units, 876, 0x0a},
    {unit_death_units, 901, 0x05},
    {unit_death_units, 902, 0x13},
    {unit_death_units, 929, 0x10},
    {unit_death_units, 931, 0x11},
    {unit_death_units, 872, 0xa8},
    {unit_death_units, 873, 0x13},
    {unit_death_units, 875, 0x38},
    {unit_death_units, 876, 0x0a},
    {unit_death_units, 901, 0x05},
    {unit_death_units, 902, 0x13},
    {unit_death_units, 929, 0x10},
    {unit_death_units, 931, 0x91},
    {unit_death_units, 872, 0x00},
    {unit_death_units, 873, 0x00},
    {unit_death_units, 875, 0x00},
    {unit_death_units, 876, 0x0a},
    {unit_death_units, 901, 0x05},
    {unit_death_units, 902, 0x13},
    {unit_death_units, 929, 0x10},
    {unit_death_units, 931, 0x11},
    {unit_death_units, 872, 0xa8},
    {unit_death_units, 873, 0x13},
    {unit_death_units, 875, 0x38},
    {unit_death_units, 876, 0x0a},
    {unit_death_units, 901, 0x01},
    {unit_death_units, 902, 0x31},
    {unit_death_units, 929, 0x10},
    {unit_death_units, 931, 0x11},
    {unit_death_units, 796, 0x00},
    {unit_death_units, 797, 0x00},
    {unit_death_units, 799, 0x00},
    {unit_death_units, 872, 0xa8},
    {unit_death_units, 873, 0x13},
    {unit_death_units, 875, 0x38},
    {unit_death_units, 876, 0x0a},
    {unit_death_units, 901, 0x05},
    {unit_death_units, 902, 0x13},
    {unit_death_units, 929, 0x10},
    {unit_death_units, 931, 0x11},
    {unit_death_units, 1496, 0xa8},
    {unit_death_units, 1497, 0x13},
    {unit_death_units, 1499, 0x38},
    {unit_death_units, 1500, 0x0a},
    {unit_death_units, 1526, 0x80},
    {unit_death_machines, 275, 0x00},
    {unit_death_units, 796, 0x00},
    {unit_death_units, 797, 0x00},
    {unit_death_units, 799, 0x00},
    {unit_death_units, 872, 0xa8},
    {unit_death_units, 873, 0x13},
    {unit_death_units, 875, 0x38},
    {unit_death_units, 876, 0x0a},
    {unit_death_units, 901, 0x05},
    {unit_death_units, 902, 0x13},
    {unit_death_units, 929, 0x10},
    {unit_death_units, 931, 0x11},
    {unit_death_units, 1184, 0xa8},
    {unit_death_units, 1185, 0x13},
    {unit_death_units, 1187, 0x38},
    {unit_death_units, 1188, 0x0a},
    {unit_death_units, 1214, 0x80},
};
enum UnitDeathCalled : uint8_t { unit_death_calls_credit, unit_death_calls_mark, unit_death_calls_detach, unit_death_calls_reparent, unit_death_calls_squad, unit_death_calls_stop, unit_death_calls_motion, unit_death_calls_run, unit_death_calls_find, unit_death_calls_callbacks, unit_death_calls_remove };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UnitDeathCall {
    UnitDeathCalled called{};
    uint8_t argument_count{};
    UnitDeathRef arguments[9]{};
    UnitDeathRef result{};
};
inline constexpr UnitDeathCall unit_death_calls[] = {
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 624}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 624}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 624}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 3}, {-1, 5}, {-1, 3}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_remove, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 624}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 624}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 624}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 3}, {-1, 5}, {-1, 3}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_remove, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 624}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 624}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 624}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 3}, {-1, 5}, {-1, 3}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_remove, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 624}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 624}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 624}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 3}, {-1, 5}, {-1, 0}, {-1, 10}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_remove, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 624}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 624}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 624}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 624}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 624}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 624}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 3}, {-1, 5}, {-1, 3}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 4294967295}},
    {unit_death_calls_remove, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 624}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 624}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 624}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 3}, {-1, 127}, {-1, 15}, {-1, 15}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 0}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 0}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 15}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_remove, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 624}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 1248}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 1248}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 1248}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 1248}}, {-1, 0}},
    {unit_death_calls_remove, 1, {{unit_death_units, 1248}}, {-1, 0}},
    {unit_death_calls_detach, 5, {{unit_death_units, 936}, {unit_death_units, 1248}, {-1, 30000}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_reparent, 5, {{unit_death_units, 1248}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 624}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 624}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 3}, {-1, 5}, {-1, 3}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_remove, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 624}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 1560}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 1560}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 1560}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 1560}}, {-1, 0}},
    {unit_death_calls_remove, 1, {{unit_death_units, 1560}}, {-1, 0}},
    {unit_death_calls_detach, 5, {{unit_death_units, 936}, {unit_death_units, 1560}, {-1, 30000}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_reparent, 5, {{unit_death_units, 1560}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 624}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 624}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 3}, {-1, 5}, {-1, 3}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_remove, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 624}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 624}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 624}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 3}, {-1, 5}, {-1, 3}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_remove, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 624}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 624}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 624}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_motion, 2, {{unit_death_objects, 56}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 3}, {-1, 5}, {-1, 3}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_remove, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 624}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 624}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 624}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 3}, {-1, 5}, {-1, 3}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 624}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 624}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 624}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 3}, {-1, 5}, {-1, 3}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_remove, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 624}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 624}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 624}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 3}, {-1, 1}, {-1, 1}, {-1, 3}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 2}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 2}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 3}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_remove, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 624}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 1248}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 1248}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 1248}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 1248}}, {-1, 0}},
    {unit_death_calls_remove, 1, {{unit_death_units, 1248}}, {-1, 0}},
    {unit_death_calls_detach, 5, {{unit_death_units, 936}, {unit_death_units, 1248}, {-1, 30000}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_reparent, 5, {{unit_death_units, 1248}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 624}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 624}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 3}, {-1, 5}, {-1, 3}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_remove, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 624}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_credit, 1, {{-1, 305419896}}, {-1, 10}},
    {unit_death_calls_mark, 2, {{unit_death_units, 936}, {-1, 1}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 936}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 936}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_motion, 2, {{unit_death_objects, 24}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 936}}, {-1, 0}},
    {unit_death_calls_remove, 1, {{unit_death_units, 936}}, {-1, 0}},
    {unit_death_calls_detach, 5, {{unit_death_units, 936}, {unit_death_units, 936}, {-1, 30000}, {-1, 8}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_reparent, 5, {{unit_death_units, 936}, {-1, 0}, {-1, 4294967295}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_squad, 2, {{unit_death_units, 624}, {-1, 4294967295}}, {-1, 0}},
    {unit_death_calls_stop, 2, {{unit_death_units, 624}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_motion, 2, {{unit_death_objects, 16}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 3}, {-1, 5}, {-1, 3}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_callbacks, 1, {{unit_death_units, 624}}, {-1, 0}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_find, 2, {{unit_death_scripts, 128}, {-3, 0}}, {-1, 3}},
    {unit_death_calls_run, 9, {{unit_death_scripts, 128}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unit_death_calls_remove, 1, {{unit_death_units, 624}}, {-1, 0}},
};
// End of reference cases knmnnngzwk.
// clang-format on

/// What the detach and the reparent wrote in each case, on the dying unit's
/// carry link: nothing, a link to slot 4, or 0.
enum class StubWrite : uint8_t { none, to_unit_four, clear };

struct DeathInput {
    StubWrite detach{};
    StubWrite reparent{};
};

constexpr DeathInput death_inputs[] = {
    {StubWrite::none, StubWrite::none},
    {StubWrite::none, StubWrite::none},
    {StubWrite::none, StubWrite::none},
    {StubWrite::none, StubWrite::none},
    {StubWrite::none, StubWrite::none},
    {StubWrite::none, StubWrite::none},
    {StubWrite::none, StubWrite::none},
    {StubWrite::none, StubWrite::none},
    {StubWrite::none, StubWrite::none},
    {StubWrite::none, StubWrite::clear},
    {StubWrite::none, StubWrite::clear},
    {StubWrite::none, StubWrite::none},
    {StubWrite::none, StubWrite::none},
    {StubWrite::none, StubWrite::none},
    {StubWrite::none, StubWrite::none},
    {StubWrite::none, StubWrite::none},
    {StubWrite::none, StubWrite::clear},
    {StubWrite::none, StubWrite::clear},
};

struct DeathFields {
    UnitDeathRef UnitDeathCase::* credit[8]{};
    uint32_t UnitDeathCase::* flags[8]{};
    uint16_t UnitDeathCase::* slot[8]{};
    UnitDeathRef UnitDeathCase::* chain[8]{};
    UnitDeathRef UnitDeathCase::* motion[8]{};
    uint8_t UnitDeathCase::* hold[8]{};
    UnitDeathRef UnitDeathCase::* block[8]{};
};

constexpr DeathFields death_fields{
    {&UnitDeathCase::units_u0_credit,
     &UnitDeathCase::units_u1_credit,
     &UnitDeathCase::units_u2_credit,
     &UnitDeathCase::units_u3_credit,
     &UnitDeathCase::units_u4_credit,
     &UnitDeathCase::units_u5_credit,
     &UnitDeathCase::units_u6_credit,
     &UnitDeathCase::units_u7_credit},
    {&UnitDeathCase::units_u0_flags,
     &UnitDeathCase::units_u1_flags,
     &UnitDeathCase::units_u2_flags,
     &UnitDeathCase::units_u3_flags,
     &UnitDeathCase::units_u4_flags,
     &UnitDeathCase::units_u5_flags,
     &UnitDeathCase::units_u6_flags,
     &UnitDeathCase::units_u7_flags},
    {&UnitDeathCase::units_u0_slot,
     &UnitDeathCase::units_u1_slot,
     &UnitDeathCase::units_u2_slot,
     &UnitDeathCase::units_u3_slot,
     &UnitDeathCase::units_u4_slot,
     &UnitDeathCase::units_u5_slot,
     &UnitDeathCase::units_u6_slot,
     &UnitDeathCase::units_u7_slot},
    {&UnitDeathCase::units_u0_chain,
     &UnitDeathCase::units_u1_chain,
     &UnitDeathCase::units_u2_chain,
     &UnitDeathCase::units_u3_chain,
     &UnitDeathCase::units_u4_chain,
     &UnitDeathCase::units_u5_chain,
     &UnitDeathCase::units_u6_chain,
     &UnitDeathCase::units_u7_chain},
    {&UnitDeathCase::units_u0_motion,
     &UnitDeathCase::units_u1_motion,
     &UnitDeathCase::units_u2_motion,
     &UnitDeathCase::units_u3_motion,
     &UnitDeathCase::units_u4_motion,
     &UnitDeathCase::units_u5_motion,
     &UnitDeathCase::units_u6_motion,
     &UnitDeathCase::units_u7_motion},
    {&UnitDeathCase::machines_hold0,
     &UnitDeathCase::machines_hold1,
     &UnitDeathCase::machines_hold2,
     &UnitDeathCase::machines_hold3,
     &UnitDeathCase::machines_hold4,
     &UnitDeathCase::machines_hold5,
     &UnitDeathCase::machines_hold6,
     &UnitDeathCase::machines_hold7},
    {&UnitDeathCase::motions_block0,
     &UnitDeathCase::motions_block1,
     &UnitDeathCase::motions_block2,
     &UnitDeathCase::motions_block3,
     &UnitDeathCase::motions_block4,
     &UnitDeathCase::motions_block5,
     &UnitDeathCase::motions_block6,
     &UnitDeathCase::motions_block7},
};

/// Units sit first in the kill record's cases.
constexpr uint32_t death_units_at = first_buffer;

struct DeathMatch : Match {
    uint8_t holds[8]{};
    bool removed[8]{};
    uint16_t dying_slot = 0;
    DeathInput input{};
    Answers<UnitDeathCall> credit{};
    Answers<UnitDeathCall> find{};
    Answers<UnitDeathCall> run{};
};

DeathMatch& death_of(void* context) {
    return *static_cast<DeathMatch*>(context);
}

int index_of(const DeathMatch& match, const KingdomsUnit& unit) {
    return static_cast<int>(&unit - match.units);
}

void put_unit(Seen& seen, const DeathMatch& match, const KingdomsUnit* unit) {
    if (unit == nullptr) {
        put_number(seen, 0);
    } else {
        put(seen, unit_death_units, match.unit_offset(*unit));
    }
}

uint8_t death_credit(void* context, uint32_t word) {
    DeathMatch& match = death_of(context);
    put_number(match.log.add(unit_death_calls_credit), word);
    return static_cast<uint8_t>(match.credit.take());
}

void death_mark(void* context, KingdomsUnit& unit, int32_t which) {
    DeathMatch& match = death_of(context);
    Seen& seen = match.log.add(unit_death_calls_mark);
    put_unit(seen, match, &unit);
    put_number(seen, static_cast<uint32_t>(which));
}

void death_clear_hold(void* context, KingdomsUnit& carried) {
    DeathMatch& match = death_of(context);
    match.holds[index_of(match, carried)] = 0;
}

int8_t death_hold(void* context, const KingdomsUnit& unit) {
    DeathMatch& match = death_of(context);
    return static_cast<int8_t>(match.holds[index_of(match, unit)]);
}

void write_link(DeathMatch& match, StubWrite write) {
    KingdomsUnit& dying = match.units[match.dying_slot];
    if (write == StubWrite::to_unit_four) {
        dying.chain = 5;
    } else if (write == StubWrite::clear) {
        dying.chain = 0;
    }
}

void death_detach(
    void* context,
    KingdomsUnit* killer,
    KingdomsUnit& carried,
    int32_t limit,
    int32_t kind,
    int32_t rest
) {
    DeathMatch& match = death_of(context);
    Seen& seen = match.log.add(unit_death_calls_detach);
    put_unit(seen, match, killer);
    put_unit(seen, match, &carried);
    put_number(seen, static_cast<uint32_t>(limit));
    put_number(seen, static_cast<uint32_t>(kind));
    put_number(seen, static_cast<uint32_t>(rest));
    write_link(match, match.input.detach);
}

void death_reparent(
    void* context,
    KingdomsUnit* carried,
    int32_t first,
    int32_t second,
    int32_t third,
    int32_t fourth
) {
    DeathMatch& match = death_of(context);
    Seen& seen = match.log.add(unit_death_calls_reparent);
    put_unit(seen, match, carried);
    put_number(seen, static_cast<uint32_t>(first));
    put_number(seen, static_cast<uint32_t>(second));
    put_number(seen, static_cast<uint32_t>(third));
    put_number(seen, static_cast<uint32_t>(fourth));
    write_link(match, match.input.reparent);
}

void death_squad(void* context, KingdomsUnit& unit, int32_t squad) {
    DeathMatch& match = death_of(context);
    Seen& seen = match.log.add(unit_death_calls_squad);
    put_unit(seen, match, &unit);
    put_number(seen, static_cast<uint32_t>(squad));
}

void death_stop(void* context, KingdomsUnit& unit, int32_t which) {
    DeathMatch& match = death_of(context);
    Seen& seen = match.log.add(unit_death_calls_stop);
    put_unit(seen, match, &unit);
    put_number(seen, static_cast<uint32_t>(which));
}

void death_motion(void* context, KingdomsUnit& unit, units::UnitMotion& block, int32_t argument) {
    DeathMatch& match = death_of(context);
    Seen& seen = match.log.add(unit_death_calls_motion);
    OA_CHECK(&block == &match.motion_blocks[unit.motion - 1]);
    // The cases keep motion record k's object at offset 8 * k of the objects.
    put(seen, unit_death_objects, static_cast<int64_t>(unit.motion - 1) * 8);
    put_number(seen, static_cast<uint32_t>(argument));
}

void put_script(Seen& seen, const DeathMatch& match, const KingdomsUnit& unit) {
    put(seen, unit_death_scripts, static_cast<int64_t>(index_of(match, unit)) * 0x40);
}

void death_killed(
    void* context,
    KingdomsUnit& unit,
    const char* name,
    int32_t callback,
    int32_t run_now,
    int32_t argc,
    int32_t severity,
    uint8_t low,
    uint8_t high,
    int32_t tail
) {
    DeathMatch& match = death_of(context);
    OA_CHECK(std::strcmp(name, "Killed") == 0);
    Seen& seen = match.log.add(unit_death_calls_run);
    put_script(seen, match, unit);
    put(seen, -3, 0);
    for (const int32_t value : {callback, run_now, argc, severity}) {
        put_number(seen, static_cast<uint32_t>(value));
    }
    put_number(seen, low);
    put_number(seen, high);
    put_number(seen, static_cast<uint32_t>(tail));
    match.run.take();
}

void death_callbacks(void* context, KingdomsUnit& unit) {
    DeathMatch& match = death_of(context);
    put_unit(match.log.add(unit_death_calls_callbacks), match, &unit);
}

int32_t death_find(void* context, KingdomsUnit& unit, const char* name) {
    DeathMatch& match = death_of(context);
    OA_CHECK(std::strcmp(name, "Dying") == 0);
    Seen& seen = match.log.add(unit_death_calls_find);
    put_script(seen, match, unit);
    put(seen, -3, 0);
    return static_cast<int32_t>(match.find.take());
}

int32_t death_dying(
    void* context,
    KingdomsUnit& unit,
    const char* name,
    int32_t callback,
    int32_t run_now,
    int32_t argc,
    uint8_t high,
    int32_t pad0,
    int32_t pad1,
    int32_t pad2
) {
    DeathMatch& match = death_of(context);
    OA_CHECK(std::strcmp(name, "Dying") == 0);
    Seen& seen = match.log.add(unit_death_calls_run);
    put_script(seen, match, unit);
    put(seen, -3, 0);
    for (const int32_t value : {callback, run_now, argc}) {
        put_number(seen, static_cast<uint32_t>(value));
    }
    put_number(seen, high);
    for (const int32_t value : {pad0, pad1, pad2}) {
        put_number(seen, static_cast<uint32_t>(value));
    }
    return static_cast<int32_t>(match.run.take());
}

void death_removed(DeathMatch& match, KingdomsUnit& unit) {
    match.removed[index_of(match, unit)] = true;
    put_unit(match.log.add(unit_death_calls_remove), match, &unit);
}

void death_mission(void* context, KingdomsGame&, KingdomsUnit& unit) {
    death_removed(death_of(context), unit);
}

DeathHooks death_hooks(DeathMatch& match) {
    DeathHooks hooks{};
    hooks.context = &match;
    hooks.credit_seat = death_credit;
    hooks.mark_death = death_mark;
    hooks.clear_hold = death_clear_hold;
    hooks.hold = death_hold;
    hooks.detach_carried = death_detach;
    hooks.reparent = death_reparent;
    hooks.assign_squad = death_squad;
    hooks.stop_orders = death_stop;
    hooks.stop_motion = death_motion;
    hooks.run_killed = death_killed;
    hooks.clear_callbacks = death_callbacks;
    hooks.find_dying = death_find;
    hooks.run_dying = death_dying;
    hooks.announce_death = nullptr;
    return hooks;
}

/// A unit reference in the reference cases' form: the unit's place, or 0.
uint32_t placed_ref(uint32_t ref) {
    return ref == 0 ? 0u : death_units_at + (ref - 1u) * unit_bytes;
}

/// The engine's 1-based reference of a placed unit, or 0.
uint32_t engine_ref(uint32_t placed) {
    return placed == 0 ? 0u : (placed - death_units_at) / unit_bytes + 1u;
}

/// Offsets of a unit the removal itself rewrites.
bool removal_field(uint32_t offset) {
    return offset < 2 || (offset >= 8 && offset < 12) || (offset >= 0xb4 && offset < 0xb8) ||
           (offset >= 0x130 && offset < 0x134);
}

void check_death_case(std::size_t k) {
    const UnitDeathCase& c = unit_death_cases[k];
    const std::span<const UnitDeathCall> calls{
        unit_death_calls + c.first_call, static_cast<std::size_t>(c.call_count)
    };
    const std::span<const UnitDeathChange> changes{
        unit_death_changes + c.first_change, static_cast<std::size_t>(c.change_count)
    };
    DeathMatch match{};
    match.units_buffer = unit_death_units;
    bind_removal(match);
    match.env.calls.context = &match;
    match.env.calls.mission_removed = death_mission;
    match.game->periodic_seat = 5;
    match.input = death_inputs[k];
    match.credit = {calls, unit_death_calls_credit};
    match.find = {calls, unit_death_calls_find};
    match.run = {calls, unit_death_calls_run};
    for (int u = 0; u < 8; ++u) {
        KingdomsUnit& unit = match.units[u];
        unit.flags = c.*death_fields.flags[u];
        unit.slot_index = c.*death_fields.slot[u];
        const UnitDeathRef chain = c.*death_fields.chain[u];
        unit.chain = chain.buffer < 0 ? 0u : static_cast<uint32_t>(chain.offset / unit_bytes) + 1u;
        const UnitDeathRef motion = c.*death_fields.motion[u];
        if (motion.buffer >= 0) {
            const auto id = static_cast<uint32_t>(motion.offset / 8) + 1u;
            unit.motion = id;
            const UnitDeathRef object = c.*death_fields.block[id - 1];
            match.motion_blocks[id - 1].navigator = object.buffer < 0 ? 0u : 1u;
        }
        const UnitDeathRef credit = c.*death_fields.credit[u];
        unit.credit_unit =
            credit.buffer < 0 ? 0u : static_cast<uint32_t>(credit.offset / unit_bytes) + 1u;
        unit.seat = 1;
        // These cases stop at the removal call. Keep its kill tally out of
        // the death record comparison. check_credit_reaches_killer covers it.
        unit.build_remaining = 1.0f;
        match.holds[u] = c.*death_fields.hold[u];
    }
    match.env.unit_count = static_cast<int32_t>(c.game_end.offset / unit_bytes) + 1;
    KillRecord record{};
    record.kind = c.record_kind;
    record.slot = c.record_slot;
    record.credit_word = c.record_credit_word;
    record.killer_slot = c.record_killer;
    record.severity = c.record_severity;
    record.wreck = c.record_wreck;
    match.dying_slot = record.slot;
    KingdomsUnit before[8];
    std::memcpy(before, match.units, sizeof before);
    uint8_t holds_before[8];
    std::memcpy(holds_before, match.holds, sizeof holds_before);

    net_handle_unit_death(match.env, record, static_cast<int32_t>(c.local), death_hooks(match));

    expect_calls(match.log, calls, c.name);
    for (int u = 0; u < 8; ++u) {
        std::byte image[unit_bytes];
        std::memcpy(image, &before[u], unit_bytes);
        write32(image + 0xac, placed_ref(before[u].chain));
        write32(image + 0xf8, placed_ref(before[u].credit_unit));
        const auto from = static_cast<uint32_t>(u) * unit_bytes;
        for (const UnitDeathChange& change : changes) {
            if (change.buffer == unit_death_units && change.offset >= from &&
                change.offset < from + unit_bytes) {
                image[change.offset - from] = static_cast<std::byte>(change.value);
            }
        }
        write32(image + 0xac, engine_ref(read32(image + 0xac)));
        write32(image + 0xf8, engine_ref(read32(image + 0xf8)));
        const std::byte* const now = bytes_of(&match.units[u]);
        bool same = true;
        for (uint32_t offset = 0; offset < unit_bytes; ++offset) {
            if (match.removed[u] && removal_field(offset)) {
                continue;
            }
            same = same && image[offset] == now[offset];
        }
        OA_CHECK(same);
        if (!same) {
            std::fprintf(stderr, "  death %s: unit %d differs\n", c.name, u);
        }
        uint8_t hold = holds_before[u];
        for (const UnitDeathChange& change : changes) {
            if (change.buffer == unit_death_machines &&
                change.offset == static_cast<uint32_t>(u) * 0x40 + 0x13) {
                hold = change.value;
            }
        }
        OA_CHECK(match.holds[u] == hold);
    }
}

void check_death() {
    static_assert(std::size(death_inputs) == std::size(unit_death_cases));
    for (std::size_t k = 0; k < std::size(unit_death_cases); ++k) {
        check_death_case(k);
    }
}

/// A kill recorded with a live killer is counted for that killer when the
/// unit is removed, and for nobody else.
void check_credit_reaches_killer() {
    DeathMatch match{};
    match.units_buffer = unit_death_units;
    bind_removal(match);
    match.env.calls.context = &match;
    match.env.calls.mission_removed = death_mission;
    KingdomsGame& game = *match.game;
    game.periodic_seat = 5;
    KingdomsUnitDef defs[2]{};
    oa::kingdoms::KingdomsPlayerPool pools[1]{};
    match.env.defs = defs;
    match.env.def_count = 2;
    match.env.pools = pools;
    match.env.pool_count = 1;
    game.players[2].float_object = 1;
    for (int u = 0; u < 6; ++u) {
        match.units[u].flags = 0x01000000u;
        match.units[u].slot_index = static_cast<uint16_t>(u);
        match.units[u].seat = 1;
        match.units[u].def = 1;
    }
    match.env.unit_count = 6;
    UnitDeathCall answers[1]{};
    answers[0].called = unit_death_calls_credit;
    answers[0].result.offset = 2;
    match.credit = {answers, unit_death_calls_credit};
    KillRecord record{};
    record.slot = 4;
    record.killer_slot = 3;
    record.severity = 0;
    record.wreck = 0x10;
    match.dying_slot = record.slot;
    net_handle_unit_death(match.env, record, 1, death_hooks(match));
    OA_CHECK(match.removed[4]);
    OA_CHECK(match.units[4].credit_unit == 4u);
    for (int u = 0; u < 6; ++u) {
        OA_CHECK(match.units[u].kill_count == (u == 3 ? 1u : 0u));
    }
}

// The pool --------------------------------------------------------------------------

// clang-format off
// Reference cases, generated: set sqqtykkhyg, 2 cases. Do not edit by hand.
enum OpenPoolBuffer : int8_t { open_pool_units, open_pool_game, open_pool_app, open_pool_settings, open_pool_hot, open_pool_radar };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenPoolRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OpenPoolCase {
    const char* name{};
    uint16_t game_per_player{};
    uint16_t game_slot_count{};
    uint16_t game_plot_pad{};
    uint32_t game_gate{};
    uint32_t game_unit_defs{};
    uint32_t game_mode_object{};
    uint32_t game_id0{};
    uint8_t game_index0{};
    uint32_t game_id1{};
    uint8_t game_index1{};
    uint32_t game_id2{};
    uint8_t game_index2{};
    uint32_t game_id3{};
    uint8_t game_index3{};
    uint32_t game_id4{};
    uint8_t game_index4{};
    uint32_t game_id5{};
    uint8_t game_index5{};
    uint32_t game_id6{};
    uint8_t game_index6{};
    uint32_t game_id7{};
    uint8_t game_index7{};
    uint32_t game_id8{};
    uint8_t game_index8{};
    uint32_t game_id9{};
    uint8_t game_index9{};
    OpenPoolRef app_settings{};
    uint32_t settings_each{};
    OpenPoolRef match{};
    OpenPoolRef application{};
    /// Index into open_pool_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_pool_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OpenPoolCase open_pool_cases[] = {
    {"one each, mode 3 reversed ids", 4369u, 8738u, 48879u, 4294967295u, 305419896u, 119u, 10u, 0u, 9u, 1u, 8u, 2u, 7u, 3u, 6u, 4u, 5u, 5u, 4u, 6u, 3u, 7u, 2u, 8u, 1u, 9u, {open_pool_settings, 0}, 1u, {open_pool_game, 0}, {open_pool_app, 0}, 0, 232, 0, 12},
    {"two each, mode 3 equal ids", 4369u, 8738u, 48879u, 3u, 0u, 119u, 5u, 9u, 5u, 8u, 9u, 7u, 4294967295u, 6u, 0u, 5u, 5u, 4u, 9u, 3u, 2147483648u, 2u, 1u, 1u, 5u, 0u, {open_pool_settings, 0}, 2u, {open_pool_game, 0}, {open_pool_app, 0}, 232, 277, 12, 35},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpenPoolChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OpenPoolChange open_pool_changes[] = {
    {open_pool_units, 180, 0x78},
    {open_pool_units, 181, 0x56},
    {open_pool_units, 182, 0x34},
    {open_pool_units, 183, 0x12},
    {open_pool_units, 253, 0xff},
    {open_pool_units, 314, 0x01},
    {open_pool_units, 492, 0x78},
    {open_pool_units, 493, 0x56},
    {open_pool_units, 494, 0x34},
    {open_pool_units, 495, 0x12},
    {open_pool_units, 496, 0x94},
    {open_pool_units, 497, 0x7e},
    {open_pool_units, 499, 0x38},
    {open_pool_units, 512, 0xff},
    {open_pool_units, 513, 0xff},
    {open_pool_units, 514, 0xff},
    {open_pool_units, 515, 0xff},
    {open_pool_units, 565, 0x09},
    {open_pool_units, 626, 0x02},
    {open_pool_units, 804, 0x78},
    {open_pool_units, 805, 0x56},
    {open_pool_units, 806, 0x34},
    {open_pool_units, 807, 0x12},
    {open_pool_units, 808, 0x84},
    {open_pool_units, 809, 0x7d},
    {open_pool_units, 811, 0x38},
    {open_pool_units, 824, 0xff},
    {open_pool_units, 825, 0xff},
    {open_pool_units, 826, 0xff},
    {open_pool_units, 827, 0xff},
    {open_pool_units, 877, 0x08},
    {open_pool_units, 938, 0x03},
    {open_pool_units, 1116, 0x78},
    {open_pool_units, 1117, 0x56},
    {open_pool_units, 1118, 0x34},
    {open_pool_units, 1119, 0x12},
    {open_pool_units, 1120, 0x74},
    {open_pool_units, 1121, 0x7c},
    {open_pool_units, 1123, 0x38},
    {open_pool_units, 1136, 0xff},
    {open_pool_units, 1137, 0xff},
    {open_pool_units, 1138, 0xff},
    {open_pool_units, 1139, 0xff},
    {open_pool_units, 1189, 0x07},
    {open_pool_units, 1250, 0x04},
    {open_pool_units, 1428, 0x78},
    {open_pool_units, 1429, 0x56},
    {open_pool_units, 1430, 0x34},
    {open_pool_units, 1431, 0x12},
    {open_pool_units, 1432, 0x64},
    {open_pool_units, 1433, 0x7b},
    {open_pool_units, 1435, 0x38},
    {open_pool_units, 1448, 0xff},
    {open_pool_units, 1449, 0xff},
    {open_pool_units, 1450, 0xff},
    {open_pool_units, 1451, 0xff},
    {open_pool_units, 1501, 0x06},
    {open_pool_units, 1562, 0x05},
    {open_pool_units, 1740, 0x78},
    {open_pool_units, 1741, 0x56},
    {open_pool_units, 1742, 0x34},
    {open_pool_units, 1743, 0x12},
    {open_pool_units, 1744, 0x54},
    {open_pool_units, 1745, 0x7a},
    {open_pool_units, 1747, 0x38},
    {open_pool_units, 1760, 0xff},
    {open_pool_units, 1761, 0xff},
    {open_pool_units, 1762, 0xff},
    {open_pool_units, 1763, 0xff},
    {open_pool_units, 1813, 0x05},
    {open_pool_units, 1874, 0x06},
    {open_pool_units, 2052, 0x78},
    {open_pool_units, 2053, 0x56},
    {open_pool_units, 2054, 0x34},
    {open_pool_units, 2055, 0x12},
    {open_pool_units, 2056, 0x44},
    {open_pool_units, 2057, 0x79},
    {open_pool_units, 2059, 0x38},
    {open_pool_units, 2072, 0xff},
    {open_pool_units, 2073, 0xff},
    {open_pool_units, 2074, 0xff},
    {open_pool_units, 2075, 0xff},
    {open_pool_units, 2125, 0x04},
    {open_pool_units, 2186, 0x07},
    {open_pool_units, 2364, 0x78},
    {open_pool_units, 2365, 0x56},
    {open_pool_units, 2366, 0x34},
    {open_pool_units, 2367, 0x12},
    {open_pool_units, 2368, 0x34},
    {open_pool_units, 2369, 0x78},
    {open_pool_units, 2371, 0x38},
    {open_pool_units, 2384, 0xff},
    {open_pool_units, 2385, 0xff},
    {open_pool_units, 2386, 0xff},
    {open_pool_units, 2387, 0xff},
    {open_pool_units, 2437, 0x03},
    {open_pool_units, 2498, 0x08},
    {open_pool_units, 2676, 0x78},
    {open_pool_units, 2677, 0x56},
    {open_pool_units, 2678, 0x34},
    {open_pool_units, 2679, 0x12},
    {open_pool_units, 2680, 0x24},
    {open_pool_units, 2681, 0x77},
    {open_pool_units, 2683, 0x38},
    {open_pool_units, 2696, 0xff},
    {open_pool_units, 2697, 0xff},
    {open_pool_units, 2698, 0xff},
    {open_pool_units, 2699, 0xff},
    {open_pool_units, 2749, 0x02},
    {open_pool_units, 2810, 0x09},
    {open_pool_units, 2988, 0x78},
    {open_pool_units, 2989, 0x56},
    {open_pool_units, 2990, 0x34},
    {open_pool_units, 2991, 0x12},
    {open_pool_units, 2992, 0x14},
    {open_pool_units, 2993, 0x76},
    {open_pool_units, 2995, 0x38},
    {open_pool_units, 3008, 0xff},
    {open_pool_units, 3009, 0xff},
    {open_pool_units, 3010, 0xff},
    {open_pool_units, 3011, 0xff},
    {open_pool_units, 3061, 0x01},
    {open_pool_units, 3122, 0x0a},
    {open_pool_units, 3300, 0x78},
    {open_pool_units, 3301, 0x56},
    {open_pool_units, 3302, 0x34},
    {open_pool_units, 3303, 0x12},
    {open_pool_units, 3304, 0x04},
    {open_pool_units, 3305, 0x75},
    {open_pool_units, 3307, 0x38},
    {open_pool_units, 3320, 0xff},
    {open_pool_units, 3321, 0xff},
    {open_pool_units, 3322, 0xff},
    {open_pool_units, 3323, 0xff},
    {open_pool_game, 9336, 0x30},
    {open_pool_game, 9337, 0x1c},
    {open_pool_game, 9339, 0x38},
    {open_pool_game, 9340, 0x30},
    {open_pool_game, 9341, 0x1c},
    {open_pool_game, 9343, 0x38},
    {open_pool_game, 9344, 0x0a},
    {open_pool_game, 9346, 0x0a},
    {open_pool_game, 9608, 0xf8},
    {open_pool_game, 9609, 0x1a},
    {open_pool_game, 9611, 0x38},
    {open_pool_game, 9612, 0xf8},
    {open_pool_game, 9613, 0x1a},
    {open_pool_game, 9615, 0x38},
    {open_pool_game, 9616, 0x09},
    {open_pool_game, 9618, 0x09},
    {open_pool_game, 9880, 0xc0},
    {open_pool_game, 9881, 0x19},
    {open_pool_game, 9883, 0x38},
    {open_pool_game, 9884, 0xc0},
    {open_pool_game, 9885, 0x19},
    {open_pool_game, 9887, 0x38},
    {open_pool_game, 9888, 0x08},
    {open_pool_game, 9890, 0x08},
    {open_pool_game, 10152, 0x88},
    {open_pool_game, 10153, 0x18},
    {open_pool_game, 10155, 0x38},
    {open_pool_game, 10156, 0x88},
    {open_pool_game, 10157, 0x18},
    {open_pool_game, 10159, 0x38},
    {open_pool_game, 10160, 0x07},
    {open_pool_game, 10162, 0x07},
    {open_pool_game, 10424, 0x50},
    {open_pool_game, 10425, 0x17},
    {open_pool_game, 10427, 0x38},
    {open_pool_game, 10428, 0x50},
    {open_pool_game, 10429, 0x17},
    {open_pool_game, 10431, 0x38},
    {open_pool_game, 10432, 0x06},
    {open_pool_game, 10434, 0x06},
    {open_pool_game, 10696, 0x18},
    {open_pool_game, 10697, 0x16},
    {open_pool_game, 10699, 0x38},
    {open_pool_game, 10700, 0x18},
    {open_pool_game, 10701, 0x16},
    {open_pool_game, 10703, 0x38},
    {open_pool_game, 10704, 0x05},
    {open_pool_game, 10706, 0x05},
    {open_pool_game, 10968, 0xe0},
    {open_pool_game, 10969, 0x14},
    {open_pool_game, 10971, 0x38},
    {open_pool_game, 10972, 0xe0},
    {open_pool_game, 10973, 0x14},
    {open_pool_game, 10975, 0x38},
    {open_pool_game, 10976, 0x04},
    {open_pool_game, 10978, 0x04},
    {open_pool_game, 11240, 0xa8},
    {open_pool_game, 11241, 0x13},
    {open_pool_game, 11243, 0x38},
    {open_pool_game, 11244, 0xa8},
    {open_pool_game, 11245, 0x13},
    {open_pool_game, 11247, 0x38},
    {open_pool_game, 11248, 0x03},
    {open_pool_game, 11250, 0x03},
    {open_pool_game, 11512, 0x70},
    {open_pool_game, 11513, 0x12},
    {open_pool_game, 11515, 0x38},
    {open_pool_game, 11516, 0x70},
    {open_pool_game, 11517, 0x12},
    {open_pool_game, 11519, 0x38},
    {open_pool_game, 11520, 0x02},
    {open_pool_game, 11522, 0x02},
    {open_pool_game, 11784, 0x38},
    {open_pool_game, 11785, 0x11},
    {open_pool_game, 11787, 0x38},
    {open_pool_game, 11788, 0x38},
    {open_pool_game, 11789, 0x11},
    {open_pool_game, 11791, 0x38},
    {open_pool_game, 11792, 0x01},
    {open_pool_game, 11794, 0x01},
    {open_pool_game, 85628, 0x01},
    {open_pool_game, 85629, 0x00},
    {open_pool_game, 85630, 0x0b},
    {open_pool_game, 85631, 0x00},
    {open_pool_game, 85637, 0x10},
    {open_pool_game, 85639, 0x38},
    {open_pool_game, 85640, 0x30},
    {open_pool_game, 85641, 0x1c},
    {open_pool_game, 85643, 0x38},
    {open_pool_game, 85645, 0xc9},
    {open_pool_game, 85646, 0x01},
    {open_pool_game, 85647, 0x38},
    {open_pool_game, 85649, 0xcc},
    {open_pool_game, 85650, 0x01},
    {open_pool_game, 85651, 0x38},
    {open_pool_game, 85660, 0x00},
    {open_pool_game, 85661, 0x00},
    {open_pool_game, 85664, 0xfe},
    {open_pool_units, 253, 0xff},
    {open_pool_units, 314, 0x01},
    {open_pool_units, 496, 0x44},
    {open_pool_units, 497, 0x79},
    {open_pool_units, 499, 0x38},
    {open_pool_units, 512, 0xff},
    {open_pool_units, 513, 0xff},
    {open_pool_units, 514, 0xff},
    {open_pool_units, 515, 0xff},
    {open_pool_units, 565, 0x05},
    {open_pool_units, 626, 0x02},
    {open_pool_units, 808, 0x44},
    {open_pool_units, 809, 0x79},
    {open_pool_units, 811, 0x38},
    {open_pool_units, 824, 0xff},
    {open_pool_units, 825, 0xff},
    {open_pool_units, 826, 0xff},
    {open_pool_units, 827, 0xff},
    {open_pool_units, 877, 0x05},
    {open_pool_units, 938, 0x03},
    {open_pool_units, 1120, 0x84},
    {open_pool_units, 1121, 0x7d},
    {open_pool_units, 1123, 0x38},
    {open_pool_units, 1136, 0xff},
    {open_pool_units, 1137, 0xff},
    {open_pool_units, 1138, 0xff},
    {open_pool_units, 1139, 0xff},
    {open_pool_units, 1189, 0x01},
    {open_pool_units, 1250, 0x04},
    {open_pool_units, 1432, 0x84},
    {open_pool_units, 1433, 0x7d},
    {open_pool_units, 1435, 0x38},
    {open_pool_units, 1448, 0xff},
    {open_pool_units, 1449, 0xff},
    {open_pool_units, 1450, 0xff},
    {open_pool_units, 1451, 0xff},
    {open_pool_units, 1501, 0x01},
    {open_pool_units, 1562, 0x05},
    {open_pool_units, 1744, 0x04},
    {open_pool_units, 1745, 0x75},
    {open_pool_units, 1747, 0x38},
    {open_pool_units, 1760, 0xff},
    {open_pool_units, 1761, 0xff},
    {open_pool_units, 1762, 0xff},
    {open_pool_units, 1763, 0xff},
    {open_pool_units, 1813, 0x09},
    {open_pool_units, 1874, 0x06},
    {open_pool_units, 2056, 0x04},
    {open_pool_units, 2057, 0x75},
    {open_pool_units, 2059, 0x38},
    {open_pool_units, 2072, 0xff},
    {open_pool_units, 2073, 0xff},
    {open_pool_units, 2074, 0xff},
    {open_pool_units, 2075, 0xff},
    {open_pool_units, 2125, 0x09},
    {open_pool_units, 2186, 0x07},
    {open_pool_units, 2368, 0x14},
    {open_pool_units, 2369, 0x76},
    {open_pool_units, 2371, 0x38},
    {open_pool_units, 2384, 0xff},
    {open_pool_units, 2385, 0xff},
    {open_pool_units, 2386, 0xff},
    {open_pool_units, 2387, 0xff},
    {open_pool_units, 2437, 0x08},
    {open_pool_units, 2498, 0x08},
    {open_pool_units, 2680, 0x14},
    {open_pool_units, 2681, 0x76},
    {open_pool_units, 2683, 0x38},
    {open_pool_units, 2696, 0xff},
    {open_pool_units, 2697, 0xff},
    {open_pool_units, 2698, 0xff},
    {open_pool_units, 2699, 0xff},
    {open_pool_units, 2749, 0x08},
    {open_pool_units, 2810, 0x09},
    {open_pool_units, 2992, 0x54},
    {open_pool_units, 2993, 0x7a},
    {open_pool_units, 2995, 0x38},
    {open_pool_units, 3008, 0xff},
    {open_pool_units, 3009, 0xff},
    {open_pool_units, 3010, 0xff},
    {open_pool_units, 3011, 0xff},
    {open_pool_units, 3061, 0x04},
    {open_pool_units, 3122, 0x0a},
    {open_pool_units, 3304, 0x54},
    {open_pool_units, 3305, 0x7a},
    {open_pool_units, 3307, 0x38},
    {open_pool_units, 3320, 0xff},
    {open_pool_units, 3321, 0xff},
    {open_pool_units, 3322, 0xff},
    {open_pool_units, 3323, 0xff},
    {open_pool_units, 3373, 0x04},
    {open_pool_units, 3434, 0x0b},
    {open_pool_units, 3616, 0x94},
    {open_pool_units, 3617, 0x7e},
    {open_pool_units, 3619, 0x38},
    {open_pool_units, 3632, 0xff},
    {open_pool_units, 3633, 0xff},
    {open_pool_units, 3634, 0xff},
    {open_pool_units, 3635, 0xff},
    {open_pool_units, 3746, 0x0c},
    {open_pool_units, 3928, 0x94},
    {open_pool_units, 3929, 0x7e},
    {open_pool_units, 3931, 0x38},
    {open_pool_units, 3944, 0xff},
    {open_pool_units, 3945, 0xff},
    {open_pool_units, 3946, 0xff},
    {open_pool_units, 3947, 0xff},
    {open_pool_units, 4058, 0x0d},
    {open_pool_units, 4240, 0x24},
    {open_pool_units, 4241, 0x77},
    {open_pool_units, 4243, 0x38},
    {open_pool_units, 4256, 0xff},
    {open_pool_units, 4257, 0xff},
    {open_pool_units, 4258, 0xff},
    {open_pool_units, 4259, 0xff},
    {open_pool_units, 4309, 0x07},
    {open_pool_units, 4370, 0x0e},
    {open_pool_units, 4552, 0x24},
    {open_pool_units, 4553, 0x77},
    {open_pool_units, 4555, 0x38},
    {open_pool_units, 4568, 0xff},
    {open_pool_units, 4569, 0xff},
    {open_pool_units, 4570, 0xff},
    {open_pool_units, 4571, 0xff},
    {open_pool_units, 4621, 0x07},
    {open_pool_units, 4682, 0x0f},
    {open_pool_units, 4864, 0x64},
    {open_pool_units, 4865, 0x7b},
    {open_pool_units, 4867, 0x38},
    {open_pool_units, 4880, 0xff},
    {open_pool_units, 4881, 0xff},
    {open_pool_units, 4882, 0xff},
    {open_pool_units, 4883, 0xff},
    {open_pool_units, 4933, 0x03},
    {open_pool_units, 4994, 0x10},
    {open_pool_units, 5176, 0x64},
    {open_pool_units, 5177, 0x7b},
    {open_pool_units, 5179, 0x38},
    {open_pool_units, 5192, 0xff},
    {open_pool_units, 5193, 0xff},
    {open_pool_units, 5194, 0xff},
    {open_pool_units, 5195, 0xff},
    {open_pool_units, 5245, 0x03},
    {open_pool_units, 5306, 0x11},
    {open_pool_units, 5488, 0x74},
    {open_pool_units, 5489, 0x7c},
    {open_pool_units, 5491, 0x38},
    {open_pool_units, 5504, 0xff},
    {open_pool_units, 5505, 0xff},
    {open_pool_units, 5506, 0xff},
    {open_pool_units, 5507, 0xff},
    {open_pool_units, 5557, 0x02},
    {open_pool_units, 5618, 0x12},
    {open_pool_units, 5800, 0x74},
    {open_pool_units, 5801, 0x7c},
    {open_pool_units, 5803, 0x38},
    {open_pool_units, 5816, 0xff},
    {open_pool_units, 5817, 0xff},
    {open_pool_units, 5818, 0xff},
    {open_pool_units, 5819, 0xff},
    {open_pool_units, 5869, 0x02},
    {open_pool_units, 5930, 0x13},
    {open_pool_units, 6112, 0x34},
    {open_pool_units, 6113, 0x78},
    {open_pool_units, 6115, 0x38},
    {open_pool_units, 6128, 0xff},
    {open_pool_units, 6129, 0xff},
    {open_pool_units, 6130, 0xff},
    {open_pool_units, 6131, 0xff},
    {open_pool_units, 6181, 0x06},
    {open_pool_units, 6242, 0x14},
    {open_pool_units, 6424, 0x34},
    {open_pool_units, 6425, 0x78},
    {open_pool_units, 6427, 0x38},
    {open_pool_units, 6440, 0xff},
    {open_pool_units, 6441, 0xff},
    {open_pool_units, 6442, 0xff},
    {open_pool_units, 6443, 0xff},
    {open_pool_units, 6493, 0x06},
    {open_pool_game, 9336, 0x18},
    {open_pool_game, 9337, 0x16},
    {open_pool_game, 9339, 0x38},
    {open_pool_game, 9340, 0x50},
    {open_pool_game, 9341, 0x17},
    {open_pool_game, 9343, 0x38},
    {open_pool_game, 9344, 0x05},
    {open_pool_game, 9346, 0x06},
    {open_pool_game, 9608, 0x88},
    {open_pool_game, 9609, 0x18},
    {open_pool_game, 9611, 0x38},
    {open_pool_game, 9612, 0xc0},
    {open_pool_game, 9613, 0x19},
    {open_pool_game, 9615, 0x38},
    {open_pool_game, 9616, 0x07},
    {open_pool_game, 9618, 0x08},
    {open_pool_game, 9880, 0xd8},
    {open_pool_game, 9881, 0x1f},
    {open_pool_game, 9883, 0x38},
    {open_pool_game, 9884, 0x10},
    {open_pool_game, 9885, 0x21},
    {open_pool_game, 9887, 0x38},
    {open_pool_game, 9888, 0x0d},
    {open_pool_game, 9890, 0x0e},
    {open_pool_game, 10152, 0x28},
    {open_pool_game, 10153, 0x27},
    {open_pool_game, 10155, 0x38},
    {open_pool_game, 10156, 0x60},
    {open_pool_game, 10157, 0x28},
    {open_pool_game, 10159, 0x38},
    {open_pool_game, 10160, 0x13},
    {open_pool_game, 10162, 0x14},
    {open_pool_game, 10424, 0x38},
    {open_pool_game, 10425, 0x11},
    {open_pool_game, 10427, 0x38},
    {open_pool_game, 10428, 0x70},
    {open_pool_game, 10429, 0x12},
    {open_pool_game, 10431, 0x38},
    {open_pool_game, 10432, 0x01},
    {open_pool_game, 10434, 0x02},
    {open_pool_game, 10696, 0xf8},
    {open_pool_game, 10697, 0x1a},
    {open_pool_game, 10699, 0x38},
    {open_pool_game, 10700, 0x30},
    {open_pool_game, 10701, 0x1c},
    {open_pool_game, 10703, 0x38},
    {open_pool_game, 10704, 0x09},
    {open_pool_game, 10706, 0x0a},
    {open_pool_game, 10968, 0x48},
    {open_pool_game, 10969, 0x22},
    {open_pool_game, 10971, 0x38},
    {open_pool_game, 10972, 0x80},
    {open_pool_game, 10973, 0x23},
    {open_pool_game, 10975, 0x38},
    {open_pool_game, 10976, 0x0f},
    {open_pool_game, 10978, 0x10},
    {open_pool_game, 11240, 0xb8},
    {open_pool_game, 11241, 0x24},
    {open_pool_game, 11243, 0x38},
    {open_pool_game, 11244, 0xf0},
    {open_pool_game, 11245, 0x25},
    {open_pool_game, 11247, 0x38},
    {open_pool_game, 11248, 0x11},
    {open_pool_game, 11250, 0x12},
    {open_pool_game, 11512, 0xa8},
    {open_pool_game, 11513, 0x13},
    {open_pool_game, 11515, 0x38},
    {open_pool_game, 11516, 0xe0},
    {open_pool_game, 11517, 0x14},
    {open_pool_game, 11519, 0x38},
    {open_pool_game, 11520, 0x03},
    {open_pool_game, 11522, 0x04},
    {open_pool_game, 11784, 0x68},
    {open_pool_game, 11785, 0x1d},
    {open_pool_game, 11787, 0x38},
    {open_pool_game, 11788, 0xa0},
    {open_pool_game, 11789, 0x1e},
    {open_pool_game, 11791, 0x38},
    {open_pool_game, 11792, 0x0b},
    {open_pool_game, 11794, 0x0c},
    {open_pool_game, 85628, 0x02},
    {open_pool_game, 85629, 0x00},
    {open_pool_game, 85630, 0x15},
    {open_pool_game, 85631, 0x00},
    {open_pool_game, 85637, 0x10},
    {open_pool_game, 85639, 0x38},
    {open_pool_game, 85640, 0x60},
    {open_pool_game, 85641, 0x28},
    {open_pool_game, 85643, 0x38},
    {open_pool_game, 85645, 0xc9},
    {open_pool_game, 85646, 0x01},
    {open_pool_game, 85647, 0x38},
    {open_pool_game, 85649, 0xcc},
    {open_pool_game, 85650, 0x01},
    {open_pool_game, 85651, 0x38},
    {open_pool_game, 85660, 0x00},
    {open_pool_game, 85661, 0x00},
    {open_pool_game, 85664, 0x02},
};
enum OpenPoolCalled : uint8_t { open_pool_calls_alloc, open_pool_calls_mode };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenPoolCall {
    OpenPoolCalled called{};
    uint8_t argument_count{};
    OpenPoolRef arguments[2]{};
    OpenPoolRef result{};
};
inline constexpr OpenPoolCall open_pool_calls[] = {
    {open_pool_calls_alloc, 2, {{-3, 0}, {-1, 3432}}, {open_pool_units, 0}},
    {open_pool_calls_alloc, 2, {{-3, 0}, {-1, 20}}, {open_pool_hot, 0}},
    {open_pool_calls_alloc, 2, {{-3, 0}, {-1, 100}}, {open_pool_radar, 0}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_alloc, 2, {{-3, 0}, {-1, 6552}}, {open_pool_units, 0}},
    {open_pool_calls_alloc, 2, {{-3, 0}, {-1, 40}}, {open_pool_hot, 0}},
    {open_pool_calls_alloc, 2, {{-3, 0}, {-1, 200}}, {open_pool_radar, 0}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
    {open_pool_calls_mode, 1, {{-1, 119}}, {-1, 3}},
};
// End of reference cases sqqtykkhyg.
// clang-format on

/// Buffers of the pool's cases, in order: units, match, application,
/// settings, hot units, hot radar.
constexpr uint32_t open_units_at = first_buffer;
constexpr uint32_t open_game_at = next_buffer(open_units_at, 0x4000);
constexpr uint32_t open_app_at = next_buffer(open_game_at, 0x175e0);
constexpr uint32_t open_settings_at = next_buffer(open_app_at, 0x10);
constexpr uint32_t open_hot_at = next_buffer(open_settings_at, 0x10);
constexpr uint32_t open_radar_at = next_buffer(open_hot_at, 0x200);

constexpr std::size_t open_unit_slots = 0x4000 / unit_bytes;

constexpr uint32_t OpenPoolCase::* open_pool_ids[10] = {
    &OpenPoolCase::game_id0,
    &OpenPoolCase::game_id1,
    &OpenPoolCase::game_id2,
    &OpenPoolCase::game_id3,
    &OpenPoolCase::game_id4,
    &OpenPoolCase::game_id5,
    &OpenPoolCase::game_id6,
    &OpenPoolCase::game_id7,
    &OpenPoolCase::game_id8,
    &OpenPoolCase::game_id9
};
constexpr uint8_t OpenPoolCase::* open_pool_indexes[10] = {
    &OpenPoolCase::game_index0,
    &OpenPoolCase::game_index1,
    &OpenPoolCase::game_index2,
    &OpenPoolCase::game_index3,
    &OpenPoolCase::game_index4,
    &OpenPoolCase::game_index5,
    &OpenPoolCase::game_index6,
    &OpenPoolCase::game_index7,
    &OpenPoolCase::game_index8,
    &OpenPoolCase::game_index9
};

void check_open() {
    for (const OpenPoolCase& c : open_pool_cases) {
        const std::span<const OpenPoolCall> calls{
            open_pool_calls + c.first_call, static_cast<std::size_t>(c.call_count)
        };
        const std::span<const OpenPoolChange> changes{
            open_pool_changes + c.first_change, static_cast<std::size_t>(c.change_count)
        };
        std::unique_ptr<KingdomsGame> game = fresh_game();
        std::byte* const raw = bytes_of(game.get());
        write16(raw + 0x14e7c, c.game_per_player);
        write16(raw + 0x14e7e, c.game_slot_count);
        write16(raw + 0x14e9c, c.game_plot_pad);
        write32(raw + 0x14ea0, c.game_gate);
        write32(raw + 0x175c4, c.game_unit_defs);
        write32(raw + 0x175dc, c.game_mode_object);
        for (int row = 0; row < 10; ++row) {
            game->players[row].directplay_id = c.*open_pool_ids[row];
            game->players[row].index = c.*open_pool_indexes[row];
        }
        auto image = std::make_unique<std::byte[]>(sizeof(KingdomsGame));
        std::memcpy(image.get(), raw, sizeof(KingdomsGame));

        auto storage_units = std::make_unique<KingdomsUnit[]>(open_unit_slots);
        // The slots the pool opens start dirty: the pool clears them.
        std::memset(
            static_cast<void*>(storage_units.get()),
            0xee,
            (c.settings_each * 10u + 1u) * sizeof(KingdomsUnit)
        );
        auto hot = std::make_unique<std::byte[]>(c.settings_each * pool::hot_unit_bytes);
        auto radar = std::make_unique<std::byte[]>(c.settings_each * pool::hot_radar_bytes);
        PoolStorage storage{};
        storage.units = {storage_units.get(), open_unit_slots};
        storage.units_ref = open_units_at;
        storage.hot_units = {hot.get(), c.settings_each * pool::hot_unit_bytes};
        storage.hot_units_ref = open_hot_at;
        storage.hot_radar = {radar.get(), c.settings_each * pool::hot_radar_bytes};
        storage.hot_radar_ref = open_radar_at;
        ModeAnswer answer{};
        for (const OpenPoolCall& call : calls) {
            if (call.called == open_pool_calls_mode) {
                answer.mode = static_cast<int32_t>(call.result.offset);
            }
        }
        units::UnitEnv env{};
        env.game = game.get();
        sim_allocate_unit_pool(
            env,
            static_cast<int32_t>(c.settings_each),
            storage,
            SeatOrderHooks{&answer, answer_mode}
        );

        // The three stores asked for, in order, and the seat order's calls.
        int modes = 0;
        int stores = 0;
        for (const OpenPoolCall& call : calls) {
            if (call.called == open_pool_calls_mode) {
                ++modes;
                continue;
            }
            const auto size = static_cast<uint64_t>(call.arguments[1].offset);
            if (stores == 0) {
                OA_CHECK(static_cast<uint64_t>(env.unit_count) * unit_bytes == size);
            } else if (stores == 1) {
                OA_CHECK(c.settings_each * pool::hot_unit_bytes == size);
            } else {
                OA_CHECK(c.settings_each * pool::hot_radar_bytes == size);
            }
            ++stores;
        }
        OA_CHECK(stores == 3);
        OA_CHECK(answer.calls == modes);
        OA_CHECK(env.units == storage_units.get());

        // The match: the program's bytes, with each window's two references
        // read as slot indexes.
        apply_changes(image.get(), open_pool_game, changes);
        for (int row = 0; row < 10; ++row) {
            const uint32_t at = seats_at + static_cast<uint32_t>(row) * seat_bytes + 0x74;
            for (uint32_t end = 0; end < 8; end += 4) {
                if (changed_any(open_pool_game, at + end, 4, changes)) {
                    const uint32_t placed = read32(image.get() + at + end);
                    write32(image.get() + at + end, (placed - open_units_at) / unit_bytes);
                }
            }
        }
        OA_CHECK(std::memcmp(image.get(), raw, sizeof(KingdomsGame)) == 0);

        // The units: each seat reference read as 1 plus the seat's row, and
        // the match's definition reference as definition 0.
        const std::size_t unit_image_bytes = open_unit_slots * unit_bytes;
        auto unit_image = std::make_unique<std::byte[]>(unit_image_bytes);
        apply_changes(unit_image.get(), open_pool_units, changes);
        for (std::size_t slot = 0; slot < open_unit_slots; ++slot) {
            std::byte* const unit = unit_image.get() + slot * unit_bytes;
            const auto from = static_cast<uint32_t>(slot * unit_bytes);
            if (changed_any(open_pool_units, from + 0xb8, 4, changes)) {
                const uint32_t placed = read32(unit + 0xb8);
                write32(unit + 0xb8, (placed - open_game_at - seats_at) / seat_bytes + 1u);
            }
            if (read32(unit + 0xb4) == c.game_unit_defs) {
                write32(unit + 0xb4, 0);
            }
        }
        OA_CHECK(std::memcmp(unit_image.get(), storage_units.get(), unit_image_bytes) == 0);
    }
}

// The program ends ------------------------------------------------------------------

#ifndef _WIN32
void expect_program_end(const char* expected, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0) {
        return;
    }
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        call();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void call_god_past_end() {
    std::unique_ptr<KingdomsGame> game = fresh_game();
    GodSchedule schedule{};
    schedule.second = 4;
    game->sim_tick = 120;
    sim_once_at_marked_tick(*game, schedule, 12);
}

/// Opens a pool of `each` slots a seat with `slots` units of storage.
void open_short(int32_t each, std::size_t slots, std::size_t hot_bytes, std::size_t radar_bytes) {
    std::unique_ptr<KingdomsGame> game = fresh_game();
    auto storage_units = std::make_unique<KingdomsUnit[]>(slots);
    auto hot = std::make_unique<std::byte[]>(hot_bytes + 1);
    auto radar = std::make_unique<std::byte[]>(radar_bytes + 1);
    PoolStorage storage{};
    storage.units = {storage_units.get(), slots};
    storage.hot_units = {hot.get(), hot_bytes};
    storage.hot_radar = {radar.get(), radar_bytes};
    ModeAnswer answer{};
    units::UnitEnv env{};
    env.game = game.get();
    sim_allocate_unit_pool(env, each, storage, SeatOrderHooks{&answer, answer_mode});
}

void call_short_units() {
    open_short(2, 20, 40, 200);
}

void call_zero_units() {
    open_short(0, 21, 0, 0);
}

void call_short_hot() {
    open_short(2, 21, 39, 200);
}

void call_short_radar() {
    open_short(2, 21, 40, 199);
}

void call_no_order_mode() {
    std::unique_ptr<KingdomsGame> game = fresh_game();
    sim_compare_seat_for_pool(*game, game->players[0], game->players[1], SeatOrderHooks{});
}

void call_foreign_seat() {
    std::unique_ptr<KingdomsGame> game = fresh_game();
    KingdomsPlayer stranger{};
    ModeAnswer answer{};
    sim_compare_seat_for_pool(
        *game, game->players[0], stranger, SeatOrderHooks{&answer, answer_mode}
    );
}

void call_no_credit() {
    DeathMatch match{};
    match.units[2].flags = 0x01000000u;
    match.env.unit_count = 6;
    KillRecord record{};
    record.slot = 2;
    net_handle_unit_death(match.env, record, 0, DeathHooks{});
}

void call_bad_chain() {
    DeathMatch match{};
    match.units[2].flags = 0x01000000u;
    match.units[2].chain = 7;
    match.env.unit_count = 6;
    KillRecord record{};
    record.slot = 2;
    net_handle_unit_death(match.env, record, 0, death_hooks(match));
}

void call_no_seat() {
    Match match{};
    match.units[3].flags = 0x01000000u;
    sim_kill_units_on_playing_seats(match.env, DeathHooks{});
}

void call_bad_feature() {
    std::unique_ptr<KingdomsGame> game = fresh_game();
    game->map_tiles_x = 2;
    game->map_tiles_y = 2;
    MapPlot plots[4]{};
    plots[0].feature = 2;
    KingdomsFeature features[2]{};
    units::UnitEnv env{};
    env.game = game.get();
    sim_max_height_along_line(env, plots, features, 0, 0, 0, 0);
}

void call_bad_def() {
    std::unique_ptr<KingdomsGame> game = fresh_game();
    game->map_tiles_x = 2;
    game->map_tiles_y = 2;
    MapPlot plots[4]{};
    plots[0].ground_unit = 1;
    KingdomsFeature features[1]{};
    KingdomsUnit pool_units[2]{};
    pool_units[1].flags = 0x01000000u;
    pool_units[1].def = 2;
    KingdomsUnitDef defs[2]{};
    units::UnitEnv env{};
    env.game = game.get();
    env.units = pool_units;
    env.unit_count = 2;
    env.defs = defs;
    env.def_count = 2;
    sim_max_height_along_line(env, plots, features, 0, 0, 0, 0);
}

void call_wrapped_count() {
    // 65537 a seat keeps 1 as a 16-bit count: 11 slots, and a first window
    // that runs past them.
    open_short(65537, 11, 65537u * 20u, 65537u * 100u);
}

void call_no_game() {
    MapPlot plots[1]{};
    KingdomsFeature features[1]{};
    units::UnitEnv env{};
    sim_max_height_along_line(env, plots, features, 0, 0, 0, 0);
}

void call_no_defs() {
    std::unique_ptr<KingdomsGame> game = fresh_game();
    game->map_tiles_x = 2;
    game->map_tiles_y = 2;
    MapPlot plots[4]{};
    plots[0].ground_unit = 1;
    KingdomsFeature features[1]{};
    KingdomsUnit pool_units[2]{};
    pool_units[1].flags = 0x01000000u;
    units::UnitEnv env{};
    env.game = game.get();
    env.units = pool_units;
    env.unit_count = 2;
    env.def_count = 2;
    sim_max_height_along_line(env, plots, features, 0, 0, 0, 0);
}

void call_bad_motion() {
    DeathMatch match{};
    match.units[2].flags = 0x01000000u;
    match.units[2].motion = 9;
    match.env.unit_count = 6;
    KillRecord record{};
    record.slot = 2;
    net_handle_unit_death(match.env, record, 0, death_hooks(match));
}

void call_no_stop() {
    Match match{};
    match.units[1].flags = 0x01000000u;
    sim_kill_every_live_unit(match.env, DeathHooks{});
}

void call_no_announce() {
    Match match{};
    match.units[1].flags = 0x01000000u;
    DeathHooks hooks{};
    hooks.context = &match;
    hooks.stop_orders = walk_stop;
    sim_kill_every_live_unit(match.env, hooks);
}
#endif

void check_names() {
    OA_CHECK(pool::not_implemented_routines().empty());
}

} // namespace

int main() {
    check_names();
    check_god();
    check_compare();
    check_line();
    check_walks();
    check_death();
    check_credit_reaches_killer();
    check_open();
#ifndef _WIN32
    expect_program_end("not implemented: god_marks\n", call_god_past_end);
    expect_program_end("list full: units\n", call_short_units);
    expect_program_end("list full: units\n", call_zero_units);
    expect_program_end("list full: hot_units\n", call_short_hot);
    expect_program_end("list full: hot_radar\n", call_short_radar);
    expect_program_end("not implemented: order_mode\n", call_no_order_mode);
    expect_program_end("not implemented: seat\n", call_foreign_seat);
    expect_program_end("not implemented: credit_seat\n", call_no_credit);
    expect_program_end("not implemented: chain\n", call_bad_chain);
    expect_program_end("not implemented: seat\n", call_no_seat);
    expect_program_end("not implemented: feature_defs\n", call_bad_feature);
    expect_program_end("not implemented: unit_def\n", call_bad_def);
    expect_program_end("list full: units\n", call_wrapped_count);
    expect_program_end("not implemented: game\n", call_no_game);
    expect_program_end("not implemented: unit_def\n", call_no_defs);
    expect_program_end("not implemented: unit motion\n", call_bad_motion);
    expect_program_end("not implemented: stop_orders\n", call_no_stop);
    expect_program_end("not implemented: announce_death\n", call_no_announce);
#endif
    return oa::test::check_exit_status();
}
