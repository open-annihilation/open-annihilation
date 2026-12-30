// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The unit pool, a kill record, and the tick on which a seat's god is due. Expected values are
// reference cases.

#include "oa/kingdoms/sim/core.hpp"
#include "oa/kingdoms/sim/core/pool.hpp"
#include "oa/kingdoms/sim/core/units.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <span>
#include <type_traits>

namespace {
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
using oa::kingdoms::sim::core::pool::sim_once_at_marked_tick;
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
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/core/tests/cases/pool_test.txt"};

enum GodTickBuffer : int8_t { god_tick_game };

struct GodTickCase {
    const char* name{};
    uint32_t seat{};
    uint32_t game_sim_tick{};
    oa::test::Ref match{};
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

inline const auto& god_tick_cases = reference_file.cases<GodTickCase, 5>("god_tick");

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
    static_assert(std::size(god_inputs) == oa::test::row_count<decltype(god_tick_cases)>);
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
enum SeatOrderBuffer : int8_t { seat_order_game };

struct SeatOrderCase {
    const char* name{};
    oa::test::Ref left{};
    oa::test::Ref right{};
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
    oa::test::Ref match{};
    uint8_t result{};
    /// Index into seat_order_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SeatOrderCalled : uint8_t { seat_order_calls_mode };

inline const auto& seat_order_cases = reference_file.cases<SeatOrderCase, 3>("seat_order");
inline const auto& seat_order_calls = reference_file.calls<SeatOrderCalled, 1, 3>("seat_order");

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

// clang-format on

// The three walks and the close ------------------------------------------------

// clang-format off
enum KillTypeBuffer : int8_t { kill_type_game, kill_type_units, kill_type_players };

struct KillTypeCase {
    const char* name{};
    uint32_t type{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    uint32_t game_hot_ids{};
    uint32_t game_plot_buffer{};
    uint32_t game_hot_index{};
    uint16_t units_u0_type{};
    uint32_t units_u0_flags{};
    oa::test::Ref units_u0_seat{};
    uint16_t units_u1_type{};
    uint32_t units_u1_flags{};
    oa::test::Ref units_u1_seat{};
    uint16_t units_u2_type{};
    uint32_t units_u2_flags{};
    oa::test::Ref units_u2_seat{};
    uint16_t units_u3_type{};
    uint32_t units_u3_flags{};
    oa::test::Ref units_u3_seat{};
    uint16_t units_u4_type{};
    uint32_t units_u4_flags{};
    oa::test::Ref units_u4_seat{};
    uint16_t units_u5_type{};
    uint32_t units_u5_flags{};
    oa::test::Ref units_u5_seat{};
    uint16_t units_u6_type{};
    uint32_t units_u6_flags{};
    oa::test::Ref units_u6_seat{};
    uint16_t units_u7_type{};
    uint32_t units_u7_flags{};
    oa::test::Ref units_u7_seat{};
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
    oa::test::Ref match{};
    /// Index into kill_type_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum KillTypeCalled : uint8_t { kill_type_calls_stop, kill_type_calls_remove, kill_type_calls_announce, kill_type_calls_free };
using KillTypeCall = oa::test::Call<KillTypeCalled, 2>;

inline const auto& kill_type_cases = reference_file.cases<KillTypeCase, 4>("kill_type");
inline const auto& kill_type_calls = reference_file.calls<KillTypeCalled, 2, 8>("kill_type");

// clang-format on

// clang-format off
enum KillEveryBuffer : int8_t { kill_every_game, kill_every_units, kill_every_players };

struct KillEveryCase {
    const char* name{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    uint32_t game_hot_ids{};
    uint32_t game_plot_buffer{};
    uint32_t game_hot_index{};
    uint16_t units_u0_type{};
    uint32_t units_u0_flags{};
    oa::test::Ref units_u0_seat{};
    uint16_t units_u1_type{};
    uint32_t units_u1_flags{};
    oa::test::Ref units_u1_seat{};
    uint16_t units_u2_type{};
    uint32_t units_u2_flags{};
    oa::test::Ref units_u2_seat{};
    uint16_t units_u3_type{};
    uint32_t units_u3_flags{};
    oa::test::Ref units_u3_seat{};
    uint16_t units_u4_type{};
    uint32_t units_u4_flags{};
    oa::test::Ref units_u4_seat{};
    uint16_t units_u5_type{};
    uint32_t units_u5_flags{};
    oa::test::Ref units_u5_seat{};
    uint16_t units_u6_type{};
    uint32_t units_u6_flags{};
    oa::test::Ref units_u6_seat{};
    uint16_t units_u7_type{};
    uint32_t units_u7_flags{};
    oa::test::Ref units_u7_seat{};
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
    oa::test::Ref match{};
    /// Index into kill_every_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum KillEveryCalled : uint8_t { kill_every_calls_stop, kill_every_calls_remove, kill_every_calls_announce, kill_every_calls_free };
using KillEveryCall = oa::test::Call<KillEveryCalled, 2>;

inline const auto& kill_every_cases = reference_file.cases<KillEveryCase, 2>("kill_every");
inline const auto& kill_every_calls = reference_file.calls<KillEveryCalled, 2, 2>("kill_every");

// clang-format on

// clang-format off
enum KillSeatsBuffer : int8_t { kill_seats_game, kill_seats_units, kill_seats_players };

struct KillSeatsCase {
    const char* name{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    uint32_t game_hot_ids{};
    uint32_t game_plot_buffer{};
    uint32_t game_hot_index{};
    uint16_t units_u0_type{};
    uint32_t units_u0_flags{};
    oa::test::Ref units_u0_seat{};
    uint16_t units_u1_type{};
    uint32_t units_u1_flags{};
    oa::test::Ref units_u1_seat{};
    uint16_t units_u2_type{};
    uint32_t units_u2_flags{};
    oa::test::Ref units_u2_seat{};
    uint16_t units_u3_type{};
    uint32_t units_u3_flags{};
    oa::test::Ref units_u3_seat{};
    uint16_t units_u4_type{};
    uint32_t units_u4_flags{};
    oa::test::Ref units_u4_seat{};
    uint16_t units_u5_type{};
    uint32_t units_u5_flags{};
    oa::test::Ref units_u5_seat{};
    uint16_t units_u6_type{};
    uint32_t units_u6_flags{};
    oa::test::Ref units_u6_seat{};
    uint16_t units_u7_type{};
    uint32_t units_u7_flags{};
    oa::test::Ref units_u7_seat{};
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
    oa::test::Ref match{};
    /// Index into kill_seats_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum KillSeatsCalled : uint8_t { kill_seats_calls_stop, kill_seats_calls_remove, kill_seats_calls_announce, kill_seats_calls_free };
using KillSeatsCall = oa::test::Call<KillSeatsCalled, 2>;

inline const auto& kill_seats_cases = reference_file.cases<KillSeatsCase, 4>("kill_seats");
inline const auto& kill_seats_calls = reference_file.calls<KillSeatsCalled, 2, 10>("kill_seats");

// clang-format on

// clang-format off
enum FreePoolBuffer : int8_t { free_pool_game, free_pool_units, free_pool_players };

struct FreePoolCase {
    const char* name{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
    uint32_t game_hot_ids{};
    uint32_t game_plot_buffer{};
    uint32_t game_hot_index{};
    uint16_t units_u0_type{};
    uint32_t units_u0_flags{};
    oa::test::Ref units_u0_seat{};
    uint16_t units_u1_type{};
    uint32_t units_u1_flags{};
    oa::test::Ref units_u1_seat{};
    uint16_t units_u2_type{};
    uint32_t units_u2_flags{};
    oa::test::Ref units_u2_seat{};
    uint16_t units_u3_type{};
    uint32_t units_u3_flags{};
    oa::test::Ref units_u3_seat{};
    uint16_t units_u4_type{};
    uint32_t units_u4_flags{};
    oa::test::Ref units_u4_seat{};
    uint16_t units_u5_type{};
    uint32_t units_u5_flags{};
    oa::test::Ref units_u5_seat{};
    uint16_t units_u6_type{};
    uint32_t units_u6_flags{};
    oa::test::Ref units_u6_seat{};
    uint16_t units_u7_type{};
    uint32_t units_u7_flags{};
    oa::test::Ref units_u7_seat{};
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
    oa::test::Ref match{};
    /// Index into free_pool_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into free_pool_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FreePoolCalled : uint8_t { free_pool_calls_stop, free_pool_calls_remove, free_pool_calls_announce, free_pool_calls_free };
using FreePoolCall = oa::test::Call<FreePoolCalled, 2>;

inline const auto& free_pool_cases = reference_file.cases<FreePoolCase, 1>("free_pool");
inline const auto& free_pool_changes = reference_file.changes<8>("free_pool");
inline const auto& free_pool_calls = reference_file.calls<FreePoolCalled, 2, 9>("free_pool");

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
    check_walk_cases<FreePoolCase, FreePoolCall, oa::test::Change>(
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
enum UnitDeathBuffer : int8_t { unit_death_units, unit_death_game, unit_death_record, unit_death_machines, unit_death_scripts, unit_death_motions, unit_death_objects, unit_death_table };

struct UnitDeathCase {
    const char* name{};
    oa::test::Ref record_ref{};
    uint32_t local{};
    uint32_t units_u0_flags{};
    uint16_t units_u0_slot{};
    oa::test::Ref units_u0_chain{};
    oa::test::Ref units_u0_script{};
    oa::test::Ref units_u0_machine{};
    oa::test::Ref units_u0_motion{};
    oa::test::Ref units_u0_credit{};
    uint32_t units_u1_flags{};
    uint16_t units_u1_slot{};
    oa::test::Ref units_u1_chain{};
    oa::test::Ref units_u1_script{};
    oa::test::Ref units_u1_machine{};
    oa::test::Ref units_u1_motion{};
    oa::test::Ref units_u1_credit{};
    uint32_t units_u2_flags{};
    uint16_t units_u2_slot{};
    oa::test::Ref units_u2_chain{};
    oa::test::Ref units_u2_script{};
    oa::test::Ref units_u2_machine{};
    oa::test::Ref units_u2_motion{};
    oa::test::Ref units_u2_credit{};
    uint32_t units_u3_flags{};
    uint16_t units_u3_slot{};
    oa::test::Ref units_u3_chain{};
    oa::test::Ref units_u3_script{};
    oa::test::Ref units_u3_machine{};
    oa::test::Ref units_u3_motion{};
    oa::test::Ref units_u3_credit{};
    uint32_t units_u4_flags{};
    uint16_t units_u4_slot{};
    oa::test::Ref units_u4_chain{};
    oa::test::Ref units_u4_script{};
    oa::test::Ref units_u4_machine{};
    oa::test::Ref units_u4_motion{};
    oa::test::Ref units_u4_credit{};
    uint32_t units_u5_flags{};
    uint16_t units_u5_slot{};
    oa::test::Ref units_u5_chain{};
    oa::test::Ref units_u5_script{};
    oa::test::Ref units_u5_machine{};
    oa::test::Ref units_u5_motion{};
    oa::test::Ref units_u5_credit{};
    uint32_t units_u6_flags{};
    uint16_t units_u6_slot{};
    oa::test::Ref units_u6_chain{};
    oa::test::Ref units_u6_script{};
    oa::test::Ref units_u6_machine{};
    oa::test::Ref units_u6_motion{};
    oa::test::Ref units_u6_credit{};
    uint32_t units_u7_flags{};
    uint16_t units_u7_slot{};
    oa::test::Ref units_u7_chain{};
    oa::test::Ref units_u7_script{};
    oa::test::Ref units_u7_machine{};
    oa::test::Ref units_u7_motion{};
    oa::test::Ref units_u7_credit{};
    oa::test::Ref game_begin{};
    oa::test::Ref game_end{};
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
    oa::test::Ref motions_block0{};
    oa::test::Ref motions_block1{};
    oa::test::Ref motions_block2{};
    oa::test::Ref motions_block3{};
    oa::test::Ref motions_block4{};
    oa::test::Ref motions_block5{};
    oa::test::Ref motions_block6{};
    oa::test::Ref motions_block7{};
    oa::test::Ref objects_table0{};
    oa::test::Ref objects_table1{};
    oa::test::Ref objects_table2{};
    oa::test::Ref objects_table3{};
    oa::test::Ref objects_table4{};
    oa::test::Ref objects_table5{};
    oa::test::Ref objects_table6{};
    oa::test::Ref objects_table7{};
    uint32_t table_stop{};
    oa::test::Ref match{};
    /// Index into unit_death_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into unit_death_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UnitDeathCalled : uint8_t { unit_death_calls_credit, unit_death_calls_mark, unit_death_calls_detach, unit_death_calls_reparent, unit_death_calls_squad, unit_death_calls_stop, unit_death_calls_motion, unit_death_calls_run, unit_death_calls_find, unit_death_calls_callbacks, unit_death_calls_remove };
using UnitDeathCall = oa::test::Call<UnitDeathCalled, 9>;

inline const auto& unit_death_cases = reference_file.cases<UnitDeathCase, 18>("unit_death");
inline const auto& unit_death_changes = reference_file.changes<150>("unit_death");
inline const auto& unit_death_calls = reference_file.calls<UnitDeathCalled, 9, 185>("unit_death");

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
    oa::test::Ref UnitDeathCase::* credit[8]{};
    uint32_t UnitDeathCase::* flags[8]{};
    uint16_t UnitDeathCase::* slot[8]{};
    oa::test::Ref UnitDeathCase::* chain[8]{};
    oa::test::Ref UnitDeathCase::* motion[8]{};
    uint8_t UnitDeathCase::* hold[8]{};
    oa::test::Ref UnitDeathCase::* block[8]{};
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
        dying.chain = death_units_at + 4 * unit_bytes;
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
    const std::span<const oa::test::Change> changes{
        unit_death_changes + c.first_change, static_cast<std::size_t>(c.change_count)
    };
    DeathMatch match{};
    match.units_buffer = unit_death_units;
    bind_removal(match);
    match.env.calls.context = &match;
    match.env.calls.mission_removed = death_mission;
    match.game->periodic_seat = 5;
    match.game->unit_array_begin = death_units_at;
    match.input = death_inputs[k];
    match.credit = {calls, unit_death_calls_credit};
    match.find = {calls, unit_death_calls_find};
    match.run = {calls, unit_death_calls_run};
    for (int u = 0; u < 8; ++u) {
        KingdomsUnit& unit = match.units[u];
        unit.flags = c.*death_fields.flags[u];
        unit.slot_index = c.*death_fields.slot[u];
        const oa::test::Ref chain = c.*death_fields.chain[u];
        unit.chain = chain.buffer < 0 ? 0u : death_units_at + static_cast<uint32_t>(chain.offset);
        const oa::test::Ref motion = c.*death_fields.motion[u];
        if (motion.buffer >= 0) {
            const auto id = static_cast<uint32_t>(motion.offset / 8) + 1u;
            unit.motion = id;
            const oa::test::Ref object = c.*death_fields.block[id - 1];
            match.motion_blocks[id - 1].navigator = object.buffer < 0 ? 0u : 1u;
        }
        const oa::test::Ref credit = c.*death_fields.credit[u];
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
        write32(image + 0xf8, placed_ref(before[u].credit_unit));
        const auto from = static_cast<uint32_t>(u) * unit_bytes;
        for (const oa::test::Change& change : changes) {
            if (change.buffer == unit_death_units && change.offset >= from &&
                change.offset < from + unit_bytes) {
                image[change.offset - from] = static_cast<std::byte>(change.value);
            }
        }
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
        for (const oa::test::Change& change : changes) {
            if (change.buffer == unit_death_machines &&
                change.offset == static_cast<uint32_t>(u) * 0x40 + 0x13) {
                hold = change.value;
            }
        }
        OA_CHECK(match.holds[u] == hold);
    }
}

void check_death() {
    static_assert(std::size(death_inputs) == oa::test::row_count<decltype(unit_death_cases)>);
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
enum OpenPoolBuffer : int8_t { open_pool_units, open_pool_game, open_pool_app, open_pool_settings, open_pool_hot, open_pool_radar };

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
    oa::test::Ref app_settings{};
    uint32_t settings_each{};
    oa::test::Ref match{};
    oa::test::Ref application{};
    /// Index into open_pool_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_pool_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum OpenPoolCalled : uint8_t { open_pool_calls_alloc, open_pool_calls_mode };
using OpenPoolCall = oa::test::Call<OpenPoolCalled, 2>;

inline const auto& open_pool_cases = reference_file.cases<OpenPoolCase, 2>("open_pool");
inline const auto& open_pool_changes = reference_file.changes<509>("open_pool");
inline const auto& open_pool_calls = reference_file.calls<OpenPoolCalled, 2, 47>("open_pool");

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
        const std::span<const oa::test::Change> changes{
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

void call_wrapped_count() {
    // 65537 a seat keeps 1 as a 16-bit count: 11 slots, and a first window
    // that runs past them.
    open_short(65537, 11, 65537u * 20u, 65537u * 100u);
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
} // namespace

int main() {
    check_god();
    check_compare();
    check_walks();
    check_death();
    check_credit_reaches_killer();
    check_open();
    oa::test::expect_not_implemented("god_marks", call_god_past_end);
    oa::test::expect_abort("list full: units\n", call_short_units);
    oa::test::expect_abort("list full: units\n", call_zero_units);
    oa::test::expect_abort("list full: hot_units\n", call_short_hot);
    oa::test::expect_abort("list full: hot_radar\n", call_short_radar);
    oa::test::expect_not_implemented("order_mode", call_no_order_mode);
    oa::test::expect_not_implemented("seat", call_foreign_seat);
    oa::test::expect_not_implemented("credit_seat", call_no_credit);
    oa::test::expect_not_implemented("chain", call_bad_chain);
    oa::test::expect_not_implemented("seat", call_no_seat);
    oa::test::expect_abort("list full: units\n", call_wrapped_count);
    oa::test::expect_not_implemented("unit motion", call_bad_motion);
    oa::test::expect_not_implemented("stop_orders", call_no_stop);
    oa::test::expect_not_implemented("announce_death", call_no_announce);
    return oa::test::check_exit_status();
}
