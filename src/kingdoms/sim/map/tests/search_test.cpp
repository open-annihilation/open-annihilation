// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat search lists, the sight bit, the cell search, the open-list seed, the
// search grid, the sea level and the shroud tint, against reference
// cases: the inputs, the result, every byte the call changed, and
// every call it made with what each returned.

#include "oa/kingdoms/sim/map.hpp"
#include "oa/kingdoms/sim/map/path_heap.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <span>
#include <vector>

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::map::ListHead;
using oa::kingdoms::sim::map::PathHeap;
using oa::kingdoms::sim::map::PathNodes;
using oa::kingdoms::sim::map::PathSearch;
using oa::kingdoms::sim::map::SearchCell;
using oa::kingdoms::sim::map::SearchHooks;
using oa::kingdoms::sim::map::SearchNode;
using oa::kingdoms::sim::map::SeatSearch;
using oa::kingdoms::sim::map::SightWindow;
using oa::kingdoms::sim::map::map_command_set_sea_level;
using oa::kingdoms::sim::map::map_init_seat_search_state;
using oa::kingdoms::sim::map::map_set_tint_rgb;
using oa::kingdoms::sim::map::map_sight_bit_set;
using oa::kingdoms::sim::map::path_alloc_search_grid;
using oa::kingdoms::sim::map::path_seed_search_node;
using oa::kingdoms::sim::map::path_step_cell_search;
using oa::kingdoms::sim::visibility::Shroud;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/map/tests/cases/search_test.txt"
};

enum SightBuffer : int8_t { sight_view, sight_game, sight_sight };

struct SightCase {
    const char* name{};
    oa::test::Ref view_ref{};
    uint8_t seat{};
    uint32_t x{};
    uint32_t y{};
    int16_t view_origin_x{};
    int16_t view_origin_y{};
    uint32_t view_extent_x{};
    uint32_t view_extent_y{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    oa::test::Ref game_sight{};
    uint16_t sight_words[48]{};
    int32_t result{};
};

inline const auto& sight_cases = reference_file.cases<SightCase, 19>("sight");

enum SeaLevelBuffer : int8_t { sea_level_command, sea_level_game };

struct SeaLevelCase {
    const char* name{};
    oa::test::Ref command_ref{};
    uint8_t game_sea_level{};
    /// Index into sea_level_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sea_level_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SeaLevelCalled : uint8_t { sea_level_calls_token };

using SeaLevelCall = oa::test::Call<SeaLevelCalled, 3>;

inline const auto& sea_level_cases = reference_file.cases<SeaLevelCase, 5>("sea_level");
inline const auto& sea_level_changes = reference_file.changes<5>("sea_level");
inline const auto& sea_level_calls = reference_file.calls<SeaLevelCalled, 3, 5>("sea_level");

enum TintBuffer : int8_t { tint_command, tint_shroud };

struct TintCase {
    const char* name{};
    oa::test::Ref command_ref{};
    int32_t command_count{};
    uint8_t shroud_tint[3]{};
    /// Index into tint_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into tint_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TintCalled : uint8_t { tint_calls_token };

using TintCall = oa::test::Call<TintCalled, 3>;

inline const auto& tint_cases = reference_file.cases<TintCase, 7>("tint");
inline const auto& tint_changes = reference_file.changes<12>("tint");
inline const auto& tint_calls = reference_file.calls<TintCalled, 3, 12>("tint");

enum GridBuffer : int8_t { grid_search, grid_cells, grid_touched, grid_game };

struct GridCase {
    const char* name{};
    oa::test::Ref search_ref{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    uint32_t game_units_0{};
    uint32_t game_units_1{};
    uint32_t game_units_2{};
    uint32_t game_units_3{};
    uint32_t game_units_4{};
    uint32_t game_units_5{};
    uint32_t game_units_6{};
    uint32_t game_units_7{};
    uint32_t game_units_8{};
    uint32_t game_units_9{};
    uint32_t game_units_10{};
    oa::test::Ref result{};
    /// Index into grid_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into grid_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GridCalled : uint8_t { grid_calls_release, grid_calls_cell_block, grid_calls_touched_block };

using GridCall = oa::test::Call<GridCalled, 2>;

inline const auto& grid_cases = reference_file.cases<GridCase, 6>("grid");
inline const auto& grid_changes = reference_file.changes<3170>("grid");
inline const auto& grid_calls = reference_file.calls<GridCalled, 2, 18>("grid");

enum SeatBuffer : int8_t { seat_seat, seat_game };

struct SeatCase {
    const char* name{};
    oa::test::Ref seat_ref{};
    uint32_t word{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    int32_t game_def_count{};
    oa::test::Ref result{};
    /// Index into seat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into seat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SeatCalled : uint8_t {
    seat_calls_patrol,
    seat_calls_rows,
    seat_calls_insert_bytes,
    seat_calls_insert_words,
    seat_calls_resize_bytes,
    seat_calls_resize_dwords
};

using SeatCall = oa::test::Call<SeatCalled, 4>;

inline const auto& seat_cases = reference_file.cases<SeatCase, 5>("seat");
inline const auto& seat_changes = reference_file.changes<1230>("seat");
inline const auto& seat_calls = reference_file.calls<SeatCalled, 4, 46>("seat");

enum StepBuffer : int8_t {
    step_search,
    step_cells,
    step_touched,
    step_unit,
    step_definition,
    step_game
};

struct StepCase {
    const char* name{};
    oa::test::Ref search_ref{};
    oa::test::Ref search_cells{};
    int32_t search_width{};
    int32_t search_height{};
    int32_t search_cell_count{};
    oa::test::Ref search_touched{};
    int16_t search_start_x{};
    int16_t search_start_y{};
    int32_t search_goal_x{};
    int32_t search_goal_y{};
    int32_t search_work_spent{};
    int32_t search_near{};
    int32_t search_beyond{};
    oa::test::Ref search_unit{};
    int32_t search_phase{};
    int32_t search_best{};
    int32_t search_cur_x{};
    int32_t search_cur_y{};
    int32_t search_class4{};
    int32_t search_other{};
    int32_t search_class7{};
    int32_t search_probes{};
    int32_t search_probe_budget{};
    int32_t search_follow_x{};
    int32_t search_follow_y{};
    int32_t search_wall_x{};
    int32_t search_wall_y{};
    int32_t search_saved_x{};
    int32_t search_saved_y{};
    int32_t search_wall_dir{};
    int32_t search_wall_back{};
    int32_t search_wall_moved{};
    int32_t search_work_budget{};
    uint8_t cells_goal_0{};
    uint8_t cells_goal_1{};
    uint8_t cells_goal_2{};
    uint8_t cells_goal_3{};
    uint16_t unit_heading{};
    oa::test::Ref unit_definition{};
    uint8_t definition_speed{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    oa::test::Ref game_ref{};
    int32_t result{};
    /// Index into step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into step_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StepCalled : uint8_t { step_calls_pass, step_calls_held };

using StepCall = oa::test::Call<StepCalled, 4>;

inline const auto& step_cases = reference_file.cases<StepCase, 64>("step");
inline const auto& step_changes = reference_file.changes<686>("step");
inline const auto& step_calls = reference_file.calls<StepCalled, 4, 360>("step");

enum SeedBuffer : int8_t {
    seed_search,
    seed_cells,
    seed_touched,
    seed_unit,
    seed_definition,
    seed_game,
    seed_nodes,
    seed_heap,
    seed_navigator,
    seed_goal
};

struct SeedCase {
    const char* name{};
    oa::test::Ref search_ref{};
    oa::test::Ref search_cells{};
    int32_t search_width{};
    int32_t search_height{};
    int32_t search_cell_count{};
    oa::test::Ref search_touched{};
    int16_t search_start_x{};
    int16_t search_start_y{};
    int32_t search_goal_x{};
    int32_t search_goal_y{};
    int32_t search_work_spent{};
    int32_t search_near{};
    int32_t search_beyond{};
    oa::test::Ref search_unit{};
    int32_t search_phase{};
    int32_t search_best{};
    int32_t search_cur_x{};
    int32_t search_cur_y{};
    int32_t search_class4{};
    int32_t search_other{};
    int32_t search_class7{};
    int32_t search_probes{};
    int32_t search_probe_budget{};
    int32_t search_follow_x{};
    int32_t search_follow_y{};
    int32_t search_wall_x{};
    int32_t search_wall_y{};
    int32_t search_saved_x{};
    int32_t search_saved_y{};
    int32_t search_wall_dir{};
    int32_t search_wall_back{};
    int32_t search_wall_moved{};
    int32_t search_work_budget{};
    oa::test::Ref search_nodes{};
    oa::test::Ref search_heap{};
    int32_t search_free_head{};
    int32_t search_high_water{};
    int32_t search_capacity{};
    int32_t search_heap_count{};
    int32_t search_root_pending{};
    int32_t search_weight{};
    int32_t search_stage{};
    oa::test::Ref search_goal_slot{};
    oa::test::Ref search_navigator{};
    uint32_t search_footprint{};
    int32_t search_start_distance{};
    int32_t search_expand_limit{};
    int32_t search_expand_count{};
    int32_t search_seed_count{};
    int32_t search_retry{};
    uint32_t search_node_base{};
    uint8_t cells_goal_0{};
    uint8_t cells_goal_1{};
    uint8_t cells_goal_2{};
    uint8_t cells_goal_3{};
    uint16_t unit_heading{};
    oa::test::Ref unit_definition{};
    uint8_t definition_speed{};
    int32_t game_tiles_x{};
    int32_t game_tiles_y{};
    oa::test::Ref game_ref{};
    /// Index into seed_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into seed_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SeedCalled : uint8_t {
    seed_calls_pass,
    seed_calls_held,
    seed_calls_mark,
    seed_calls_walk,
    seed_calls_release,
    seed_calls_empty_path,
    seed_calls_block,
    seed_calls_free_block
};

using SeedCall = oa::test::Call<SeedCalled, 4>;

inline const auto& seed_cases = reference_file.cases<SeedCase, 14>("seed");
inline const auto& seed_changes = reference_file.changes<417>("seed");
inline const auto& seed_calls = reference_file.calls<SeedCalled, 4, 43>("seed");

/// Bytes of a record.
template <typename T>
[[nodiscard]] std::vector<uint8_t> bytes_of(const T& value) {
    std::vector<uint8_t> out(sizeof(T));
    std::memcpy(out.data(), &value, sizeof(T));
    return out;
}

/// Applies the recorded changes of one buffer to its bytes before the call.
template <typename Change>
void apply_changes(
    std::vector<uint8_t>& bytes,
    const Change* changes,
    uint32_t first,
    uint32_t count,
    int8_t buffer,
    std::size_t base = 0
) {
    for (uint32_t index = first; index < first + count; index += 1) {
        const Change& change = changes[index];
        if (change.buffer != buffer || change.offset < base) {
            continue;
        }
        const std::size_t at = change.offset - base;
        if (at < bytes.size()) {
            bytes[at] = change.value;
        }
    }
}

/// Where the program wrote a null pointer over a slot, the slot is 0: the
/// recorded rows name only the bytes of the address that changed.
template <typename Change>
void null_slot(
    std::vector<uint8_t>& bytes,
    const Change* changes,
    uint32_t first,
    uint32_t count,
    int8_t buffer,
    std::size_t offset
) {
    bool written = false;
    bool null = true;
    for (uint32_t index = first; index < first + count; index += 1) {
        const Change& change = changes[index];
        if (change.buffer == buffer && change.offset >= offset && change.offset < offset + 4) {
            written = true;
            null = null && change.value == 0;
        }
    }
    if (written && null) {
        std::memset(bytes.data() + offset, 0, 4);
    }
}

/// Compares two byte images and names the first difference.
[[nodiscard]] bool same_bytes(
    const char* routine,
    const char* name,
    const char* what,
    const std::vector<uint8_t>& got,
    const std::vector<uint8_t>& want
) {
    for (std::size_t index = 0; index < got.size() && index < want.size(); index += 1) {
        if (got[index] != want[index]) {
            std::printf(
                "%s [%s] %s byte %zu: got %u, want %u\n",
                routine,
                name,
                what,
                index,
                static_cast<unsigned>(got[index]),
                static_cast<unsigned>(want[index])
            );
            return false;
        }
    }
    return got.size() == want.size();
}

/// Answers the routine's calls from the recorded ones, in order.
template <typename Call>
struct Replay {
    const char* routine{};
    const char* name{};
    const Call* calls{};
    uint32_t next{};
    uint32_t end{};
    bool ok = true;

    /// The next recorded call, when it is `want`; otherwise null.
    template <typename Called>
    const Call* take(Called want) {
        if (next >= end || calls[next].called != want) {
            if (ok) {
                std::printf("%s [%s] call %u is not the recorded one\n", routine, name, next);
            }
            ok = false;
            return nullptr;
        }
        return &calls[next++];
    }

    /// Whether argument `index` of `call` is the plain number `value`.
    bool number(const Call* call, int index, uint32_t value) {
        const bool same = call != nullptr && call->arguments[index].buffer == -1 &&
                          call->arguments[index].offset == static_cast<int64_t>(value);
        if (!same && ok) {
            std::printf("%s [%s] call %u argument %d differs\n", routine, name, next, index);
        }
        ok = ok && same;
        return same;
    }

    /// Whether argument `index` of `call` points at `buffer`, `offset`.
    bool points(const Call* call, int index, int8_t buffer, int64_t offset) {
        const bool same = call != nullptr && call->arguments[index].buffer == buffer &&
                          call->arguments[index].offset == offset;
        if (!same && ok) {
            std::printf(
                "%s [%s] call %u argument %d points elsewhere\n", routine, name, next, index
            );
        }
        ok = ok && same;
        return same;
    }

    /// The recorded result of `call`, or 0.
    [[nodiscard]] static uint32_t result(const Call* call) {
        return call == nullptr ? 0u : static_cast<uint32_t>(call->result.offset);
    }

    /// Every call made, and no call past the recorded ones.
    [[nodiscard]] bool finished() const {
        if (ok && next != end) {
            std::printf("%s [%s] made %u of %u calls\n", routine, name, next, end);
        }
        return ok && next == end;
    }
};

[[nodiscard]] std::unique_ptr<KingdomsGame> new_game() {
    return std::make_unique<KingdomsGame>();
}

// ---------------------------------------------------------------- sight

void check_sight() {
    auto game = new_game();
    for (const SightCase& c : sight_cases) {
        game->map_tiles_x = c.game_tiles_x;
        game->map_tiles_y = c.game_tiles_y;
        SightWindow window{};
        window.origin_x = c.view_origin_x;
        window.origin_y = c.view_origin_y;
        window.extent_x = c.view_extent_x;
        window.extent_y = c.view_extent_y;
        const int32_t got = map_sight_bit_set(window, *game, c.seat, c.x, c.y, c.sight_words);
        if (got != c.result) {
            std::printf("sight [%s]: got %d, want %d\n", c.name, got, c.result);
        }
        OA_CHECK(got == c.result);
    }
}

// ---------------------------------------------------------------- the two commands

template <typename Call, typename Called>
struct TokenFake {
    Replay<Call> replay;
    Called token{};
    int8_t command{};
};

template <typename Fake>
int32_t token_from(void* context, int32_t index, int32_t fallback) {
    auto* fake = static_cast<Fake*>(context);
    const auto* call = fake->replay.take(fake->token);
    fake->replay.points(call, 0, fake->command, 0);
    fake->replay.number(call, 1, static_cast<uint32_t>(index));
    fake->replay.number(call, 2, static_cast<uint32_t>(fallback));
    return static_cast<int32_t>(decltype(fake->replay)::result(call));
}

void check_commands() {
    auto game = new_game();
    using SeaFake = TokenFake<SeaLevelCall, SeaLevelCalled>;
    for (const SeaLevelCase& c : sea_level_cases) {
        SeaFake fake{
            {"sea level", c.name, sea_level_calls, c.first_call, c.first_call + c.call_count}
        };
        fake.token = sea_level_calls_token;
        fake.command = sea_level_command;
        SearchHooks hooks{};
        hooks.context = &fake;
        hooks.token_int = token_from<SeaFake>;
        game->sea_level = c.game_sea_level;
        map_command_set_sea_level(*game, hooks);
        std::vector<uint8_t> want{c.game_sea_level};
        apply_changes(
            want, sea_level_changes, c.first_change, c.change_count, sea_level_game, 0x19ef8
        );
        OA_CHECK(fake.replay.finished());
        OA_CHECK(same_bytes("sea level", c.name, "level", {game->sea_level}, want));
    }
    using TintFake = TokenFake<TintCall, TintCalled>;
    for (const TintCase& c : tint_cases) {
        TintFake fake{{"tint", c.name, tint_calls, c.first_call, c.first_call + c.call_count}};
        fake.token = tint_calls_token;
        fake.command = tint_command;
        SearchHooks hooks{};
        hooks.context = &fake;
        hooks.token_int = token_from<TintFake>;
        Shroud shroud{};
        shroud.flag_third = 0x5a;
        shroud.red = c.shroud_tint[0];
        shroud.green = c.shroud_tint[1];
        shroud.blue = c.shroud_tint[2];
        Shroud before = shroud;
        map_set_tint_rgb(c.command_count, shroud, hooks);
        std::vector<uint8_t> want = bytes_of(before);
        apply_changes(want, tint_changes, c.first_change, c.change_count, tint_shroud, 0x8000);
        OA_CHECK(fake.replay.finished());
        OA_CHECK(same_bytes("tint", c.name, "shroud", bytes_of(shroud), want));
    }
}

// ---------------------------------------------------------------- the grid

void check_grid() {
    auto game = new_game();
    constexpr std::size_t cell_bytes = 272 * 4 + 64;
    for (const GridCase& c : grid_cases) {
        game->map_tiles_x = c.game_tiles_x;
        game->map_tiles_y = c.game_tiles_y;
        const uint32_t units[11] = {
            c.game_units_0,
            c.game_units_1,
            c.game_units_2,
            c.game_units_3,
            c.game_units_4,
            c.game_units_5,
            c.game_units_6,
            c.game_units_7,
            c.game_units_8,
            c.game_units_9,
            c.game_units_10,
        };
        for (int index = 0; index < 11; index += 1) {
            game->players[index].units_begin = units[index];
        }
        PathSearch search;
        std::memset(static_cast<void*>(&search), 0xa5, sizeof search);
        std::vector<SearchCell> cells(cell_bytes / 4);
        std::memset(static_cast<void*>(cells.data()), 0x5a, cell_bytes);
        std::vector<uint32_t> touched(4);
        std::memset(touched.data(), 0x77, 16);
        const std::vector<uint8_t> search_before = bytes_of(search);
        PathSearch& back = path_alloc_search_grid(search, *game, cells, touched);
        OA_CHECK(&back == &search);
        OA_CHECK(c.result.buffer == grid_search && c.result.offset == 0);

        std::vector<uint8_t> want = search_before;
        apply_changes(want, grid_changes, c.first_change, c.change_count, grid_search);
        // The program stores the two blocks' addresses; the search holds slots.
        PathSearch slots;
        std::memcpy(&slots, want.data(), sizeof slots);
        slots.cells_slot = 1;
        slots.touched_slot = 1;
        OA_CHECK(same_bytes("grid", c.name, "search", bytes_of(search), bytes_of(slots)));

        std::vector<uint8_t> cells_want(cell_bytes, 0x5a);
        apply_changes(cells_want, grid_changes, c.first_change, c.change_count, grid_cells);
        std::vector<uint8_t> cells_got(cell_bytes);
        std::memcpy(cells_got.data(), cells.data(), cell_bytes);
        OA_CHECK(same_bytes("grid", c.name, "cells", cells_got, cells_want));

        std::vector<uint8_t> touched_want(16, 0x77);
        apply_changes(touched_want, grid_changes, c.first_change, c.change_count, grid_touched);
        std::vector<uint8_t> touched_got(16);
        std::memcpy(touched_got.data(), touched.data(), 16);
        OA_CHECK(same_bytes("grid", c.name, "touched", touched_got, touched_want));

        // The blocks the program asks for: four bytes a cell, four bytes a mark word.
        Replay<GridCall> replay{
            "grid", c.name, grid_calls, c.first_call, c.first_call + c.call_count
        };
        const GridCall* release = replay.take(grid_calls_release);
        replay.number(release, 0, 0);
        const GridCall* cell_block = replay.take(grid_calls_cell_block);
        replay.number(cell_block, 0, static_cast<uint32_t>(search.cell_count) * 4u);
        const GridCall* touched_block = replay.take(grid_calls_touched_block);
        replay.number(
            touched_block, 1, static_cast<uint32_t>((search.cell_count + 255) / 256) * 4u
        );
        OA_CHECK(replay.finished());
    }
}

// ---------------------------------------------------------------- the seat lists

/// The patrol distances the recorded patrol call writes over the seat's patrol words.
constexpr uint8_t k_patrol[24] = {
    0x0b, 0x00, 0x16, 0x00, 0x21, 0x00, 0x2c, 0x00, 0x06, 0x00, 0x00, 0x00,
    0x37, 0x00, 0x42, 0x00, 0x4d, 0x00, 0x58, 0x00, 0x09, 0x00, 0x00, 0x00,
};

struct SeatFake {
    Replay<SeatCall> replay;
    int32_t want_count{};
    bool patrol_seen = false;
    bool rows_seen = false;
};

/// The list heads the definition count resizes, by offset in the seat.
constexpr std::size_t k_grown_lists[] = {0x65, 0x81, 0x91, 0xb1, 0xc1, 0xd1, 0xe1, 0xf1};

[[nodiscard]] const ListHead& head_at(const SeatSearch& seat, std::size_t offset) {
    return *reinterpret_cast<const ListHead*>(reinterpret_cast<const uint8_t*>(&seat) + offset);
}

void seat_patrol(void* context, SeatSearch& seat) {
    auto* fake = static_cast<SeatFake*>(context);
    const SeatCall* call = fake->replay.take(seat_calls_patrol);
    fake->replay.points(call, 0, seat_seat, 0);
    fake->patrol_seen = true;
    for (std::size_t offset : k_grown_lists) {
        const ListHead& head = head_at(seat, offset);
        OA_CHECK(head.live == 0 && head.count == 0 && head.room == 0);
    }
    OA_CHECK(static_cast<uint32_t>(seat.pending) == 0xa5a5a5a5u);
    std::memcpy(reinterpret_cast<uint8_t*>(&seat) + 0x105, k_patrol, sizeof k_patrol);
}

void seat_rows(void* context, SeatSearch& seat) {
    auto* fake = static_cast<SeatFake*>(context);
    // The program grows the lists between the two calls; each grown list
    // names its head and the count. The rows see every list grown.
    while (fake->replay.next < fake->replay.end &&
           fake->replay.calls[fake->replay.next].called != seat_calls_rows) {
        const SeatCall& grow = fake->replay.calls[fake->replay.next];
        const bool insert =
            grow.called == seat_calls_insert_bytes || grow.called == seat_calls_insert_words;
        const int64_t count = insert ? grow.arguments[2].offset : grow.arguments[1].offset;
        OA_CHECK(grow.arguments[0].buffer == seat_seat);
        OA_CHECK(count == fake->want_count);
        const ListHead& head = head_at(seat, static_cast<std::size_t>(grow.arguments[0].offset));
        OA_CHECK(head.count == count);
        OA_CHECK(head.live == (count > 0 ? 1 : 0));
        OA_CHECK(head.room == count);
        fake->replay.next += 1;
    }
    const SeatCall* call = fake->replay.take(seat_calls_rows);
    fake->replay.points(call, 0, seat_seat, 0);
    fake->rows_seen = true;
}

void check_seat() {
    auto game = new_game();
    for (const SeatCase& c : seat_cases) {
        game->map_tiles_x = c.game_tiles_x;
        game->map_tiles_y = c.game_tiles_y;
        game->unit_def_count = c.game_def_count;
        SeatSearch seat;
        std::memset(static_cast<void*>(&seat), 0xa5, sizeof seat);
        const std::vector<uint8_t> before = bytes_of(seat);
        std::vector<uint8_t> narrow(64, 0xa5);
        std::vector<uint16_t> words_first(64, 0xa5a5);
        std::vector<uint16_t> words_second(64, 0xa5a5);
        std::vector<uint8_t> marks(64, 0xa5);
        std::vector<uint8_t> byte_words(64, 0xa5);
        std::vector<uint32_t> dword_a(64, 0xa5a5a5a5u);
        std::vector<uint32_t> dword_b(64, 0xa5a5a5a5u);
        std::vector<uint32_t> dword_c(64, 0xa5a5a5a5u);
        SeatFake fake{
            {"seat lists", c.name, seat_calls, c.first_call, c.first_call + c.call_count}
        };
        fake.want_count = c.game_def_count;
        SearchHooks hooks{};
        hooks.context = &fake;
        hooks.seed_patrol = seat_patrol;
        hooks.fill_def_rows = seat_rows;
        SeatSearch& back = map_init_seat_search_state(
            seat,
            *game,
            c.word,
            narrow,
            words_first,
            words_second,
            marks,
            byte_words,
            dword_a,
            dword_b,
            dword_c,
            hooks
        );
        OA_CHECK(&back == &seat);
        OA_CHECK(c.result.buffer == seat_seat && c.result.offset == 0);
        OA_CHECK(fake.patrol_seen && fake.rows_seen);
        OA_CHECK(fake.replay.finished());

        // The program stores the seat's address where the search keeps its
        // index, and its list calls leave the heads' counts to the list
        // routines: the engine's heads hold what those calls asked for.
        std::vector<uint8_t> want = before;
        apply_changes(want, seat_changes, c.first_change, c.change_count, seat_seat);
        SeatSearch expected;
        std::memcpy(&expected, want.data(), sizeof expected);
        expected.player_seat = static_cast<int32_t>(c.word & 0xffu);
        for (uint32_t index = c.first_call; index < c.first_call + c.call_count; index += 1) {
            const SeatCall& grow = seat_calls[index];
            if (grow.called == seat_calls_patrol || grow.called == seat_calls_rows) {
                continue;
            }
            const bool insert =
                grow.called == seat_calls_insert_bytes || grow.called == seat_calls_insert_words;
            const int32_t count =
                static_cast<int32_t>(insert ? grow.arguments[2].offset : grow.arguments[1].offset);
            auto* head = reinterpret_cast<ListHead*>(
                reinterpret_cast<uint8_t*>(&expected) + grow.arguments[0].offset
            );
            head->live = count > 0 ? 1 : 0;
            head->count = count;
            head->room = count;
        }
        OA_CHECK(same_bytes("seat lists", c.name, "seat", bytes_of(seat), bytes_of(expected)));
        const auto count = static_cast<std::size_t>(c.game_def_count);
        for (std::size_t index = 0; index < 64; index += 1) {
            const bool grown = index < count;
            OA_CHECK(narrow[index] == (grown ? 0 : 0xa5));
            OA_CHECK(words_first[index] == (grown ? 0 : 0xa5a5));
            OA_CHECK(words_second[index] == (grown ? 0 : 0xa5a5));
            OA_CHECK(marks[index] == (grown ? 0 : 0xa5));
            OA_CHECK(byte_words[index] == (grown ? 0 : 0xa5));
            OA_CHECK(dword_a[index] == (grown ? 0u : 0xa5a5a5a5u));
            OA_CHECK(dword_b[index] == (grown ? 0u : 0xa5a5a5a5u));
            OA_CHECK(dword_c[index] == (grown ? 0u : 0xa5a5a5a5u));
        }
    }
}

// ---------------------------------------------------------------- the cell search and the seed

/// Grid width of every recorded search, and its goal cells.
constexpr int32_t k_width = 64;
constexpr int32_t k_goal_cells[4][2] = {{35, 32}, {40, 32}, {32, 36}, {28, 30}};

/// Builds the search a recorded case starts from. A slot is 1 where the
/// program held a block's address.
template <typename Case>
void fill_search(PathSearch& search, const Case& c) {
    search.cells_slot = 1;
    search.width = c.search_width;
    search.height = c.search_height;
    search.cell_count = c.search_cell_count;
    search.touched_slot = 1;
    search.start_x = c.search_start_x;
    search.start_y = c.search_start_y;
    search.goal_x = c.search_goal_x;
    search.goal_y = c.search_goal_y;
    search.work_spent = c.search_work_spent;
    search.class5_near_start = c.search_near;
    search.class5_beyond_start = c.search_beyond;
    search.unit_slot = 1;
    search.cell_search_phase = c.search_phase;
    search.best_distance = c.search_best;
    search.cur_x = c.search_cur_x;
    search.cur_y = c.search_cur_y;
    search.class4_steps = c.search_class4;
    search.other_steps = c.search_other;
    search.class7_steps = c.search_class7;
    search.probe_count = c.search_probes;
    search.probe_budget = c.search_probe_budget;
    search.follow_x = c.search_follow_x;
    search.follow_y = c.search_follow_y;
    search.wall_x = c.search_wall_x;
    search.wall_y = c.search_wall_y;
    search.saved_x = c.search_saved_x;
    search.saved_y = c.search_saved_y;
    search.wall_dir = c.search_wall_dir;
    search.wall_back = c.search_wall_back;
    search.wall_moved = c.search_wall_moved;
    search.work_budget = c.search_work_budget;
}

/// The search's calls answered from the recorded ones.
template <typename Call, typename Called>
struct SearchFake {
    Replay<Call> replay;
    Called pass{};
    Called held{};
    int8_t search_buffer{};
    PathSearch* search{};
    uint8_t navigator[0x80]{};
};

template <typename Fake>
uint32_t fake_pass(void* context, PathSearch& search, int32_t x, int32_t y, int32_t direction) {
    auto* fake = static_cast<Fake*>(context);
    OA_CHECK(&search == fake->search);
    const auto* call = fake->replay.take(fake->pass);
    fake->replay.points(call, 0, fake->search_buffer, 0);
    fake->replay.number(call, 1, static_cast<uint32_t>(x));
    fake->replay.number(call, 2, static_cast<uint32_t>(y));
    fake->replay.number(call, 3, static_cast<uint32_t>(direction));
    return decltype(fake->replay)::result(call);
}

template <typename Fake>
uint32_t fake_held(void* context, void* held, uint32_t first, uint32_t second) {
    auto* fake = static_cast<Fake*>(context);
    OA_CHECK(held == fake->navigator);
    const auto* call = fake->replay.take(fake->held);
    fake->replay.points(call, 0, fake->search_buffer, 0);
    fake->replay.number(call, 1, first);
    fake->replay.number(call, 2, second);
    return decltype(fake->replay)::result(call);
}

/// Cells, touched words, unit and definition of a recorded case.
struct SearchWorld {
    std::vector<SearchCell> cells = std::vector<SearchCell>(k_width * k_width);
    std::vector<uint32_t> touched = std::vector<uint32_t>(k_width * k_width / 256);
    KingdomsUnit unit{};
    KingdomsUnitDef def{};

    template <typename Case>
    explicit SearchWorld(const Case& c) {
        const uint8_t goals[4] = {c.cells_goal_0, c.cells_goal_1, c.cells_goal_2, c.cells_goal_3};
        for (int index = 0; index < 4; index += 1) {
            cells[k_goal_cells[index][1] * k_width + k_goal_cells[index][0]].mark = goals[index];
        }
        unit.heading = c.unit_heading;
        def.speed_byte = c.definition_speed;
    }

    template <typename Change>
    void check(
        const char* routine,
        const char* name,
        const Change* changes,
        uint32_t first,
        uint32_t count,
        int8_t cells_buffer,
        int8_t touched_buffer,
        const SearchWorld& before
    ) const {
        std::vector<uint8_t> want(cells.size() * 4);
        std::memcpy(want.data(), before.cells.data(), want.size());
        apply_changes(want, changes, first, count, cells_buffer);
        std::vector<uint8_t> got(cells.size() * 4);
        std::memcpy(got.data(), cells.data(), got.size());
        OA_CHECK(same_bytes(routine, name, "cells", got, want));
        std::vector<uint8_t> touched_want(touched.size() * 4, 0);
        apply_changes(touched_want, changes, first, count, touched_buffer);
        std::vector<uint8_t> touched_got(touched.size() * 4);
        std::memcpy(touched_got.data(), touched.data(), touched_got.size());
        OA_CHECK(same_bytes(routine, name, "touched", touched_got, touched_want));
    }
};

void check_step() {
    auto game = new_game();
    using Fake = SearchFake<StepCall, StepCalled>;
    for (const StepCase& c : step_cases) {
        game->map_tiles_x = c.game_tiles_x;
        game->map_tiles_y = c.game_tiles_y;
        PathSearch search{};
        fill_search(search, c);
        const std::vector<uint8_t> before = bytes_of(search);
        SearchWorld world(c);
        const SearchWorld start = world;
        Fake fake{{"cell search", c.name, step_calls, c.first_call, c.first_call + c.call_count}};
        fake.pass = step_calls_pass;
        fake.held = step_calls_held;
        fake.search_buffer = step_search;
        fake.search = &search;
        SearchHooks hooks{};
        hooks.context = &fake;
        hooks.held = fake.navigator;
        hooks.held_call = fake_held<Fake>;
        hooks.cell_passability = fake_pass<Fake>;
        const int32_t got = path_step_cell_search(
            search, *game, world.cells, world.touched, &world.unit, &world.def, hooks
        );
        if (got != c.result) {
            std::printf("cell search [%s]: got %d, want %d\n", c.name, got, c.result);
        }
        OA_CHECK(got == c.result);
        OA_CHECK(fake.replay.finished());
        std::vector<uint8_t> want = before;
        apply_changes(want, step_changes, c.first_change, c.change_count, step_search);
        OA_CHECK(same_bytes("cell search", c.name, "search", bytes_of(search), want));
        world.check(
            "cell search",
            c.name,
            step_changes,
            c.first_change,
            c.change_count,
            step_cells,
            step_touched,
            start
        );
    }
}

using SeedFake = SearchFake<SeedCall, SeedCalled>;

void seed_mark(void* context, void* held, uint32_t flag) {
    auto* fake = static_cast<SeedFake*>(context);
    OA_CHECK(held == fake->navigator);
    const SeedCall* call = fake->replay.take(seed_calls_mark);
    fake->replay.points(call, 0, seed_navigator, 0);
    fake->replay.number(call, 1, flag);
    // The mark reads the navigator's second word and, when it is not null,
    // ORs the flag into a flag word of what it points to.
    uint32_t target = 0;
    std::memcpy(&target, fake->navigator + 4, sizeof target);
    OA_CHECK(target == 0);
}

void seed_walk(void* context, PathSearch& search, uint32_t flag) {
    auto* fake = static_cast<SeedFake*>(context);
    OA_CHECK(&search == fake->search);
    const SeedCall* call = fake->replay.take(seed_calls_walk);
    fake->replay.points(call, 0, seed_search, 0);
    fake->replay.number(call, 1, flag);
}

void seed_release(void* context, PathSearch& search) {
    auto* fake = static_cast<SeedFake*>(context);
    OA_CHECK(&search == fake->search);
    const SeedCall* call = fake->replay.take(seed_calls_release);
    fake->replay.points(call, 0, seed_search, 0);
    search.unit_slot = 0;
    search.footprint = 0;
}

void seed_empty_path(void* context, PathSearch& search, int32_t first, int32_t second) {
    auto* fake = static_cast<SeedFake*>(context);
    OA_CHECK(&search == fake->search);
    const SeedCall* call = fake->replay.take(seed_calls_empty_path);
    fake->replay.points(call, 0, seed_goal, 0);
    fake->replay.number(call, 1, static_cast<uint32_t>(first));
    fake->replay.number(call, 2, static_cast<uint32_t>(second));
}

void check_seed() {
    auto game = new_game();
    for (const SeedCase& c : seed_cases) {
        game->map_tiles_x = c.game_tiles_x;
        game->map_tiles_y = c.game_tiles_y;
        PathSearch search{};
        fill_search(search, c);
        search.node_slot = 1;
        search.heap_slot = 1;
        search.free_head = c.search_free_head;
        search.node_high_water = c.search_high_water;
        search.node_capacity = c.search_capacity;
        search.heap_count = c.search_heap_count;
        search.root_pending = c.search_root_pending;
        search.distance_weight = c.search_weight;
        search.stage = c.search_stage;
        search.goal_slot = 1;
        search.navigator = 1;
        search.footprint = c.search_footprint;
        search.start_distance = c.search_start_distance;
        search.expand_limit = c.search_expand_limit;
        search.expand_count = c.search_expand_count;
        search.seed_count = c.search_seed_count;
        search.retry = c.search_retry;
        const std::vector<uint8_t> before = bytes_of(search);
        SearchWorld world(c);
        const SearchWorld start = world;
        std::vector<SearchNode> nodes(16);
        std::memset(static_cast<void*>(nodes.data()), 0x5a, 16 * sizeof(SearchNode));
        std::vector<int32_t> heap(16, -1);
        SeedFake fake{{"seed", c.name, seed_calls, c.first_call, c.first_call + c.call_count}};
        fake.pass = seed_calls_pass;
        fake.held = seed_calls_held;
        fake.search_buffer = seed_search;
        fake.search = &search;
        SearchHooks hooks{};
        hooks.context = &fake;
        hooks.held = fake.navigator;
        hooks.held_call = fake_held<SeedFake>;
        hooks.cell_passability = fake_pass<SeedFake>;
        hooks.mark_mover = seed_mark;
        hooks.walk_path = seed_walk;
        hooks.clear_path = seed_release;
        hooks.close_waypoints = seed_empty_path;
        path_seed_search_node(
            search, *game, world.cells, world.touched, nodes, heap, &world.unit, &world.def, hooks
        );
        OA_CHECK(fake.replay.finished());
        std::vector<uint8_t> want = before;
        apply_changes(want, seed_changes, c.first_change, c.change_count, seed_search);
        null_slot(want, seed_changes, c.first_change, c.change_count, seed_search, 0x58);
        OA_CHECK(same_bytes("seed", c.name, "search", bytes_of(search), want));
        world.check(
            "seed",
            c.name,
            seed_changes,
            c.first_change,
            c.change_count,
            seed_cells,
            seed_touched,
            start
        );
        std::vector<uint8_t> nodes_want(16 * sizeof(SearchNode), 0x5a);
        apply_changes(nodes_want, seed_changes, c.first_change, c.change_count, seed_nodes);
        std::vector<uint8_t> nodes_got(nodes_want.size());
        std::memcpy(nodes_got.data(), nodes.data(), nodes_got.size());
        OA_CHECK(same_bytes("seed", c.name, "nodes", nodes_got, nodes_want));
        std::vector<uint8_t> expected_heap(16 * sizeof(uint32_t));
        apply_changes(expected_heap, seed_changes, c.first_change, c.change_count, seed_heap);
        std::vector<uint8_t> actual_heap(expected_heap.size());
        for (std::size_t i = 0; i < heap.size(); ++i) {
            const uint32_t word =
                heap[i] == -1 ? 0 : c.search_node_base + static_cast<uint32_t>(heap[i]) * 20u;
            std::memcpy(actual_heap.data() + i * sizeof word, &word, sizeof word);
        }
        OA_CHECK(same_bytes("seed", c.name, "heap", actual_heap, expected_heap));
    }
}

void check_ends() {
    // A point past the sign bit with a row inside the map reads before the
    // sight words.
    oa::test::expect_not_implemented("sight grid", [] {
        auto game = new_game();
        game->map_tiles_x = 8;
        game->map_tiles_y = 8;
        SightWindow window{};
        window.extent_x = 0xffffffffu;
        window.extent_y = 0xffffffffu;
        const uint16_t words[16] = {};
        static_cast<void>(map_sight_bit_set(window, *game, 0, 0x80000000u, 0, words));
    });
    // Seat 10 is the last player record; a seat byte of 11 has none.
    oa::test::expect_not_implemented("player seat", [] {
        auto game = new_game();
        SeatSearch seat{};
        SearchHooks hooks{};
        static_cast<void>(
            map_init_seat_search_state(seat, *game, 11u, {}, {}, {}, {}, {}, {}, {}, {}, hooks)
        );
    });
    // The first insert needs space for sixteen nodes.
    oa::test::expect_abort("list full: path_nodes\n", [] {
        auto game = new_game();
        game->map_tiles_x = 64;
        game->map_tiles_y = 64;
        PathSearch search{};
        search.width = 64;
        search.height = 64;
        search.start_x = 32;
        search.start_y = 32;
        search.cell_search_phase = 2;
        search.best_distance = 0;
        search.work_budget = 1;
        std::vector<SearchCell> cells(64 * 64);
        std::vector<uint32_t> touched(16);
        std::vector<SearchNode> nodes(15);
        std::vector<int32_t> heap(16);
        KingdomsUnit unit{};
        uint8_t navigator[8] = {};
        SearchHooks hooks{};
        hooks.held = navigator;
        hooks.mark_mover = [](void*, void*, uint32_t) {};
        path_seed_search_node(search, *game, cells, touched, nodes, heap, &unit, nullptr, hooks);
    });
}

enum SiftUpBuffer : int8_t { sift_up_search, sift_up_nodes, sift_up_heap };

struct SiftUpCase {
    oa::test::Ref object{};
    int32_t index{};
    oa::test::Ref search_pool{};
    uint32_t search_base{};
    oa::test::Ref search_order{};
    uint32_t search_order_base{};
    int32_t search_head{};
    int32_t search_high{};
    int32_t search_capacity{};
    int32_t search_used{};
    int32_t search_pending{};
    uint32_t nodes_words[35]{};
    oa::test::Ref heap_refs[7]{};
    /// Index into sift_up_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& sift_up_cases = reference_file.cases<SiftUpCase, 7>("sift_up");
inline const auto& sift_up_changes = reference_file.changes<18>("sift_up");

enum SiftDownBuffer : int8_t { sift_down_search, sift_down_nodes, sift_down_heap };

struct SiftDownCase {
    oa::test::Ref object{};
    int32_t index{};
    oa::test::Ref search_pool{};
    uint32_t search_base{};
    oa::test::Ref search_order{};
    uint32_t search_order_base{};
    int32_t search_head{};
    int32_t search_high{};
    int32_t search_capacity{};
    int32_t search_used{};
    int32_t search_pending{};
    uint32_t nodes_words[35]{};
    oa::test::Ref heap_refs[7]{};
    /// Index into sift_down_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& sift_down_cases = reference_file.cases<SiftDownCase, 10>("sift_down");
inline const auto& sift_down_changes = reference_file.changes<34>("sift_down");

enum GrowBuffer : int8_t { grow_search, grow_nodes, grow_heap, grow_larger, grow_indexes };

struct GrowCase {
    oa::test::Ref object{};
    int32_t index{};
    oa::test::Ref search_pool{};
    uint32_t search_base{};
    oa::test::Ref search_order{};
    uint32_t search_order_base{};
    int32_t search_head{};
    int32_t search_high{};
    int32_t search_capacity{};
    int32_t search_used{};
    int32_t search_pending{};
    uint32_t nodes_words[35]{};
    oa::test::Ref heap_refs[7]{};
    /// Index into grow_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into grow_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GrowCalled : uint8_t { grow_calls_acquire, grow_calls_release };

inline const auto& grow_cases = reference_file.cases<GrowCase, 10>("grow");
inline const auto& grow_changes = reference_file.changes<367>("grow");
inline const auto& grow_calls = reference_file.calls<GrowCalled, 1, 40>("grow");

/// Heap references in the cases are relative to the first node. The
/// owner stores the corresponding indexes and never stores host pointers.
struct OpenCase {
    PathSearch search{};
    SearchNode nodes[7]{};
    int32_t order[7]{};

    template <class Case>
    explicit OpenCase(const Case& c) {
        search.node_slot = c.search_base;
        search.heap_slot = c.search_order_base;
        search.free_head = c.search_head;
        search.node_high_water = c.search_high;
        search.node_capacity = c.search_capacity;
        search.heap_count = c.search_used;
        search.root_pending = c.search_pending;
        std::memcpy(static_cast<void*>(nodes), c.nodes_words, sizeof nodes);
        for (unsigned i = 0; i < 7; ++i) {
            const auto ref = c.heap_refs[i];
            OA_CHECK(ref.buffer == c.search_pool.buffer);
            order[i] = static_cast<int32_t>(ref.offset / 20);
        }
    }

    template <class Case, class Change>
    void sift(const Case& c, const Change* changes, bool up) {
        const PathSearch before = search;
        auto expected = bytes_of(nodes);
        apply_changes(expected, changes, c.first_change, c.change_count, c.search_pool.buffer);
        uint32_t refs[7]{};
        for (unsigned i = 0; i < 7; ++i)
            refs[i] = c.search_base + static_cast<uint32_t>(c.heap_refs[i].offset);
        auto expected_order = bytes_of(refs);
        apply_changes(
            expected_order, changes, c.first_change, c.change_count, c.search_order.buffer
        );
        PathHeap open({search, nodes, order});
        if (up)
            open.path_sift_heap_up(static_cast<std::size_t>(c.index));
        else
            open.path_sift_heap_down(static_cast<std::size_t>(c.index));
        OA_CHECK(bytes_of(search) == bytes_of(before));
        OA_CHECK(bytes_of(nodes) == expected);
        for (unsigned i = 0; i < 7; ++i)
            refs[i] = c.search_base + static_cast<uint32_t>(order[i]) * 20u;
        OA_CHECK(bytes_of(refs) == expected_order);
    }
};

void check_growth(const GrowCase& c) {
    OpenCase state(c);
    PathSearch want = state.search;
    auto result = bytes_of(want);
    apply_changes(result, grow_changes, c.first_change, c.change_count, grow_search);
    std::memcpy(&want, result.data(), sizeof want);
    const auto capacity = static_cast<std::size_t>(want.node_capacity);
    // The two allocations and releases become a single capacity change
    // within the owner's arrays. Check both extents and identities.
    OA_CHECK(c.call_count == 4);
    for (unsigned part = 0; part < 2; ++part) {
        const auto& take = grow_calls[c.first_call + 2 * part];
        const auto& drop = grow_calls[c.first_call + 2 * part + 1];
        OA_CHECK(take.called == grow_calls_acquire && take.argument_count == 1);
        OA_CHECK(take.arguments[0].buffer == -1);
        OA_CHECK(take.arguments[0].offset == want.node_capacity * (part == 0 ? 20 : 4));
        OA_CHECK(take.result.buffer == (part == 0 ? grow_larger : grow_indexes));
        OA_CHECK(take.result.offset == 0);
        OA_CHECK(drop.called == grow_calls_release && drop.argument_count == 1);
        OA_CHECK(drop.arguments[0].buffer == (part == 0 ? grow_nodes : grow_heap));
        OA_CHECK(drop.arguments[0].offset == 0);
        OA_CHECK(drop.result.buffer == -1 && drop.result.offset == 0);
    }
    std::vector<SearchNode> nodes(65537);
    std::vector<int32_t> order(65537);
    std::memcpy(nodes.data(), state.nodes, sizeof state.nodes);
    std::memcpy(order.data(), state.order, sizeof state.order);
    PathHeap open({state.search, nodes, order});
    if (capacity > 65536) {
        oa::test::expect_abort("list full: path_nodes\n", [&] {
            (void)open.path_grow_node_heap(c.index);
        });
        return;
    }
    OA_CHECK(open.path_grow_node_heap(c.index));
    // A node on the free chain is copied too. Only the active order
    // entries are rebased, even when the high-water mark is higher.
    std::vector<uint8_t> copied(sizeof state.nodes);
    std::vector<uint8_t> indexes(sizeof state.order);
    apply_changes(copied, grow_changes, c.first_change, c.change_count, grow_larger);
    apply_changes(indexes, grow_changes, c.first_change, c.change_count, grow_indexes);
    OA_CHECK(
        std::memcmp(nodes.data(), copied.data(), static_cast<std::size_t>(c.search_high) * 20) == 0
    );
    for (int32_t i = 0; i < c.search_used; ++i) {
        uint32_t address{};
        const auto pos = static_cast<std::size_t>(i);
        std::memcpy(&address, indexes.data() + pos * 4, 4);
        OA_CHECK(address == want.node_slot + static_cast<uint32_t>(order[pos]) * 20u);
    }
    OA_CHECK(std::memcmp(nodes.data(), state.nodes, sizeof state.nodes) == 0);
    OA_CHECK(std::memcmp(order.data(), state.order, sizeof state.order) == 0);
    want.node_slot = c.search_base;
    want.heap_slot = c.search_order_base;
    OA_CHECK(bytes_of(state.search) == bytes_of(want));
}

void check_open_list() {
    for (const auto& c : sift_up_cases)
        OpenCase(c).sift(c, sift_up_changes, true);
    for (const auto& c : sift_down_cases)
        OpenCase(c).sift(c, sift_down_changes, false);
    for (const auto& c : grow_cases)
        check_growth(c);

    PathSearch search{};
    std::vector<SearchNode> nodes(65537);
    std::vector<int32_t> heap(65537);
    PathHeap open({search, nodes, heap});
    open.reset();
    OA_CHECK(open.path_grow_node_heap(65536));
    OA_CHECK(search.node_slot == 1 && search.heap_slot == 1);
    // Equal scores stay in insertion order up to the last addressable cell.
    for (uint32_t i = 0; i < 65536; ++i)
        OA_CHECK(open.insert({}) == i);
    OA_CHECK(search.node_high_water == 65536 && search.heap_count == 65536);
    OA_CHECK(heap[65535] == 65535 && nodes[65535].heap_slot == 65535);
    PathHeap exact({search, std::span(nodes).first(65536), std::span(heap).first(65536)});
    OA_CHECK(exact.path_grow_node_heap(65536));
    oa::test::expect_abort("list full: path_nodes\n", [&] { (void)open.insert({}); });
    PathNodes store{search, nodes, heap};
    oa::test::expect_abort("list full: path_nodes\n", [&] { (void)store.append_node(); });
    oa::test::expect_abort("list full: path_nodes\n", [&] { (void)store.at(65536); });
    oa::test::expect_abort("list full: path_nodes\n", [&] { (void)store.node(65536); });
    PathNodes small{search, std::span(nodes).first(2), std::span(heap).first(2)};
    oa::test::expect_abort("list full: path_nodes\n", [&] { (void)small.node(2); });
    oa::test::expect_abort("list full: path_nodes\n", [&] { (void)small.at(2); });
    oa::test::expect_abort("list full: path_nodes\n", [&] {
        search.node_high_water = 2;
        (void)small.append_node();
    });
    oa::test::expect_abort("list full: path_nodes\n", [&] {
        PathHeap short_order({search, nodes, std::span(heap).first(65535)});
        (void)short_order.path_grow_node_heap(65536);
    });
    open.reset();
    OA_CHECK(search.node_high_water == 0 && search.free_head == -1);
    OA_CHECK(search.heap_count == 0 && search.root_pending == 0 && search.node_capacity == 65536);
}

} // namespace

int main() {
    check_sight();
    check_commands();
    check_grid();
    check_seat();
    check_step();
    check_seed();
    check_open_list();
    check_ends();
    return oa::test::check_exit_status();
}
