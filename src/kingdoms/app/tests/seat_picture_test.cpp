// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "seat_picture.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <vector>

namespace {

using namespace oa::kingdoms;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/app/tests/cases/seat_picture_test.txt"};

enum SeatStartBuffer : int8_t { seat_start_game, seat_start_types, seat_start_pool, seat_start_weapon, seat_start_seat, seat_start_base, seat_start_live, seat_start_finished, seat_start_priorities, seat_start_percent, seat_start_locked, seat_start_limits, seat_start_limit_locks, seat_start_scores };

struct SeatStartCase {
    int32_t index{};
    int32_t game_columns{};
    int32_t game_rows{};
    int32_t game_count{};
    oa::test::Ref game_defs{};
    uint16_t game_limit0{};
    oa::test::Ref game_pool0{};
    uint16_t game_limit1{};
    oa::test::Ref game_pool1{};
    uint16_t game_limit2{};
    oa::test::Ref game_pool2{};
    uint16_t game_limit3{};
    oa::test::Ref game_pool3{};
    uint16_t game_limit4{};
    oa::test::Ref game_pool4{};
    uint16_t game_limit5{};
    oa::test::Ref game_pool5{};
    uint16_t game_limit6{};
    oa::test::Ref game_pool6{};
    uint16_t game_limit7{};
    oa::test::Ref game_pool7{};
    uint16_t game_limit8{};
    oa::test::Ref game_pool8{};
    uint16_t game_limit9{};
    oa::test::Ref game_pool9{};
    uint8_t types_bm0{};
    uint32_t types_build0{};
    uint32_t types_traits0{};
    uint32_t types_caps0{};
    /// Bit pattern.
    uint32_t types_cost0{};
    int16_t types_depth0{};
    oa::test::Ref types_weapon0{};
    uint8_t types_bm1{};
    uint32_t types_build1{};
    uint32_t types_traits1{};
    uint32_t types_caps1{};
    /// Bit pattern.
    uint32_t types_cost1{};
    int16_t types_depth1{};
    oa::test::Ref types_weapon1{};
    uint8_t types_bm2{};
    uint32_t types_build2{};
    uint32_t types_traits2{};
    uint32_t types_caps2{};
    /// Bit pattern.
    uint32_t types_cost2{};
    int16_t types_depth2{};
    oa::test::Ref types_weapon2{};
    uint8_t types_bm3{};
    uint32_t types_build3{};
    uint32_t types_traits3{};
    uint32_t types_caps3{};
    /// Bit pattern.
    uint32_t types_cost3{};
    int16_t types_depth3{};
    oa::test::Ref types_weapon3{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_cap{};
    /// Bit pattern.
    uint32_t pool_produced{};
    /// Bit pattern.
    uint32_t pool_requested{};
    uint16_t weapon_damage{};
    int32_t weapon_range{};
    oa::test::Ref world{};
    uint32_t random_state{};
    uint32_t slot0{};
    uint32_t slot1{};
    uint32_t slot2{};
    uint32_t slot3{};
    uint32_t slot4{};
    uint32_t slot5{};
    uint32_t slot6{};
    uint32_t slot7{};
    uint32_t slot8{};
    uint32_t slot9{};
    bool random_state_written{};
    uint32_t random_state_after{};
    bool slot0_written{};
    uint32_t slot0_after{};
    bool slot1_written{};
    uint32_t slot1_after{};
    bool slot2_written{};
    uint32_t slot2_after{};
    bool slot3_written{};
    uint32_t slot3_after{};
    bool slot4_written{};
    uint32_t slot4_after{};
    bool slot5_written{};
    uint32_t slot5_after{};
    bool slot6_written{};
    uint32_t slot6_after{};
    bool slot7_written{};
    uint32_t slot7_after{};
    bool slot8_written{};
    uint32_t slot8_after{};
    bool slot9_written{};
    uint32_t slot9_after{};
    /// Index into seat_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into seat_start_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SeatStartCalled : uint8_t { seat_start_calls_reserve, seat_start_calls_release };

inline const auto& seat_start_cases = reference_file.cases<SeatStartCase, 5>("seat_start");
inline const auto& seat_start_changes = reference_file.changes<1470>("seat_start");
inline const auto& seat_start_calls = reference_file.calls<SeatStartCalled, 1, 77>("seat_start");

// clang-format on

constexpr std::byte original{0xa5};

void apply(const SeatStartCase& c, SeatStartBuffer buffer, std::span<std::byte> target) {
    std::fill(target.begin(), target.end(), original);
    for (const auto& write :
         std::span{seat_start_changes}.subspan(c.first_change, c.change_count)) {
        if (write.buffer == buffer) {
            OA_CHECK(write.offset < target.size());
            if (write.offset < target.size())
                target[write.offset] = static_cast<std::byte>(write.value);
        }
    }
}

/// Translate the recorded begin, end and capacity pointers to live, count and room.
sim::map::ListHead unpack(sim::map::ListHead head, int32_t stride) {
    const auto base = head.live;
    head.count = (head.count - base) / stride;
    head.room = (head.room - base) / stride;
    head.live = base != 0;
    return head;
}

void check_record(const SeatStartCase& c, const sim::map::SeatSearch& seat) {
    sim::map::SeatSearch expected{};
    apply(c, seat_start_seat, std::as_writable_bytes(std::span{&expected, 1}));
    OA_CHECK(expected.player_seat != 0);
    expected.player_seat = c.index;
    expected.narrow = unpack(expected.narrow, 1);
    expected.words_first = unpack(expected.words_first, 2);
    expected.words_second = unpack(expected.words_second, 2);
    expected.spare = unpack(expected.spare, 1);
    expected.marks = unpack(expected.marks, 1);
    expected.bytes_hook = unpack(expected.bytes_hook, 1);
    expected.dwords_a = unpack(expected.dwords_a, 4);
    expected.dwords_b = unpack(expected.dwords_b, 4);
    expected.dwords_c = unpack(expected.dwords_c, 4);
    OA_CHECK(std::memcmp(&seat, &expected, sizeof seat) == 0);
}

template <class T>
void check_table(const SeatStartCase& c, SeatStartBuffer buffer, const std::vector<T>& table) {
    std::size_t size = 0;
    for (const auto& call : std::span{seat_start_calls}.subspan(c.first_call, c.call_count))
        if (call.called == seat_start_calls_reserve && call.result.buffer == buffer)
            size = static_cast<std::size_t>(call.arguments[0].offset);
    auto actual = std::as_bytes(std::span{table});
    OA_CHECK(actual.size() == size);
    std::vector<std::byte> expected(size);
    apply(c, buffer, expected);
    if (!std::equal(actual.begin(), actual.end(), expected.begin(), expected.end())) {
        std::fprintf(stderr, "seat case %u, table %d\n", c.first_call, static_cast<int>(buffer));
        OA_CHECK(false);
    }
}

void check_case(const SeatStartCase& c) {
    const auto seat_index = static_cast<uint8_t>(c.index);
    const uint16_t seat_limits[]{
        c.game_limit0,
        c.game_limit1,
        c.game_limit2,
        c.game_limit3,
        c.game_limit4,
        c.game_limit5,
        c.game_limit6,
        c.game_limit7,
        c.game_limit8,
        c.game_limit9
    };
    KingdomsGame game{};
    game.map_tiles_x = c.game_columns;
    game.map_tiles_y = c.game_rows;
    game.unit_def_count = c.game_count;
    game.unit_defs = 1;
    game.players[seat_index].unit_limit = seat_limits[seat_index];
    game.players[seat_index].float_object = 1;
    KingdomsPlayerPool pool{};
    pool.level = std::bit_cast<float>(c.pool_level);
    pool.cap = std::bit_cast<float>(c.pool_cap);
    pool.samples[0].produced = std::bit_cast<float>(c.pool_produced);
    pool.samples[0].requested = std::bit_cast<float>(c.pool_requested);
    std::array<KingdomsWeapon, 2> weapons{};
    weapons[1].range = c.weapon_range;
    weapons[1].damage_default = c.weapon_damage;
    const uint8_t bm[]{c.types_bm0, c.types_bm1, c.types_bm2, c.types_bm3};
    const uint32_t lists[]{c.types_build0, c.types_build1, c.types_build2, c.types_build3};
    const uint32_t traits[]{c.types_traits0, c.types_traits1, c.types_traits2, c.types_traits3};
    const uint32_t caps[]{c.types_caps0, c.types_caps1, c.types_caps2, c.types_caps3};
    const uint32_t costs[]{c.types_cost0, c.types_cost1, c.types_cost2, c.types_cost3};
    const int16_t depths[]{c.types_depth0, c.types_depth1, c.types_depth2, c.types_depth3};
    const oa::test::Ref refs[]{c.types_weapon0, c.types_weapon1, c.types_weapon2, c.types_weapon3};
    std::array<KingdomsUnitDef, 4> types{};
    for (std::size_t i = 0; i < types.size(); ++i) {
        types[i].bmcode = bm[i];
        types[i].build_list_b = lists[i];
        types[i].trait_flags = traits[i];
        types[i].capability_flags = caps[i];
        types[i].build_cost = std::bit_cast<float>(costs[i]);
        types[i].min_water_depth = depths[i];
        types[i].weapon_1 = refs[i].buffer == seat_start_weapon ? 1u : 0u;
    }

    app::SeatPictureStorage storage{};
    auto bytes = std::as_writable_bytes(std::span{&storage.search, 1});
    std::fill(bytes.begin(), bytes.end(), original);
    const auto count = static_cast<std::size_t>(c.game_count);
    const auto prepare = [count](auto& table) {
        table.resize(count);
        auto contents = std::as_writable_bytes(std::span{table});
        std::fill(contents.begin(), contents.end(), original);
    };
    prepare(storage.live);
    prepare(storage.finished);
    prepare(storage.base_weights);
    prepare(storage.weight_percent);
    prepare(storage.weight_locked);
    prepare(storage.limits);
    prepare(storage.limit_locked);
    prepare(storage.scores);
    prepare(storage.priorities);
    uint32_t random_state = c.random_state;
    std::array<sim::orders::SeatPicture*, OA_KINGDOMS_PLAYER_RECORD_COUNT> seats{};
    const auto data = app::open_match_seat_picture(
        game, seat_index, seats, storage, pool, types, weapons, random_state
    );
    const bool written[]{
        c.slot0_written,
        c.slot1_written,
        c.slot2_written,
        c.slot3_written,
        c.slot4_written,
        c.slot5_written,
        c.slot6_written,
        c.slot7_written,
        c.slot8_written,
        c.slot9_written
    };
    for (std::size_t i = 0; i < std::size(written); ++i)
        OA_CHECK(seats[i] == (written[i] ? &storage.picture : nullptr));
    OA_CHECK(data.picture == seats[seat_index]);
    OA_CHECK(&data.player == &game.players[seat_index]);
    OA_CHECK(data.pool == &pool);
    OA_CHECK(data.live.data() == storage.live.data());
    OA_CHECK(data.finished.data() == storage.finished.data());
    OA_CHECK(data.limits.data() == storage.limits.data());
    OA_CHECK(random_state == (c.random_state_written ? c.random_state_after : c.random_state));
    check_record(c, storage.search);
    check_table(c, seat_start_base, storage.base_weights);
    check_table(c, seat_start_percent, storage.weight_percent);
    check_table(c, seat_start_live, storage.live);
    check_table(c, seat_start_finished, storage.finished);
    check_table(c, seat_start_locked, storage.weight_locked);
    check_table(c, seat_start_limits, storage.limits);
    check_table(c, seat_start_limit_locks, storage.limit_locked);
    check_table(c, seat_start_scores, storage.scores);
    check_table(c, seat_start_priorities, storage.priorities);
    for (std::size_t i = 0; i < count; ++i) {
        OA_CHECK(data.weights[i] == static_cast<int8_t>(storage.base_weights[i]));
        OA_CHECK(storage.picture.weights[i] == static_cast<int8_t>(storage.scores[i]));
        OA_CHECK(storage.picture.limits[i] == static_cast<int16_t>(storage.live[i]));
        OA_CHECK(storage.picture.priorities[i] == static_cast<int8_t>(storage.priorities[i]));
        OA_CHECK(storage.picture.limit_counts[i] == storage.weight_percent[i]);
    }
}
} // namespace

int main() {
    for (const auto& item : seat_start_cases)
        check_case(item);
    return oa::test::check_exit_status();
}
