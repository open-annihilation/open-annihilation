// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mogrium pool bytes, the three sample figures, gifts and seat setup.

#include "oa/kingdoms/sim/economy.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim::economy::pool;
using sim::ai::profile::ProfileHooks;
using sim::orders::SeatGridHooks;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/economy/tests/cases/pool_test.txt"
};

enum ClearPoolBuffer : int8_t { clear_pool_pool };

struct ClearPoolCase {
    const char* name{};
    oa::test::Ref block{};
    oa::test::Ref result{};
    /// Index into clear_pool_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& clear_pool_cases = reference_file.cases<ClearPoolCase, 1>("clear_pool");
inline const auto& clear_pool_changes = reference_file.changes<400>("clear_pool");

enum RollPoolBuffer : int8_t { roll_pool_pool };

struct RollPoolCase {
    const char* name{};
    oa::test::Ref block{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_cap{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    /// Bit pattern.
    uint32_t pool_produced{};
    /// Bit pattern.
    uint32_t pool_requested{};
    /// Bit pattern.
    uint32_t pool_gate{};
    /// Bit pattern.
    uint64_t pool_total{};
    /// Bit pattern.
    uint64_t pool_wasted{};
    /// Bit pattern.
    uint32_t pool_first[9]{};
    /// Bit pattern.
    uint32_t pool_last[9]{};
    /// Index into roll_pool_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& roll_pool_cases = reference_file.cases<RollPoolCase, 11>("roll_pool");
inline const auto& roll_pool_changes = reference_file.changes<156>("roll_pool");

enum BalanceBuffer : int8_t { balance_pool };

struct BalanceCase {
    const char* name{};
    oa::test::Ref block{};
    /// Bit pattern.
    uint32_t pool_first[9]{};
    /// Bit pattern.
    uint32_t pool_last[9]{};
    /// The 80-bit result's low 64 bits.
    uint64_t result_low{};
    /// Its sign and exponent.
    uint16_t result_high{};
};

inline const auto& balance_cases = reference_file.cases<BalanceCase, 4>("balance");

enum IncomeBuffer : int8_t { income_pool };

struct IncomeCase {
    const char* name{};
    oa::test::Ref block{};
    /// Bit pattern.
    uint32_t pool_first[9]{};
    /// Bit pattern.
    uint32_t pool_last[9]{};
    /// The 80-bit result's low 64 bits.
    uint64_t result_low{};
    /// Its sign and exponent.
    uint16_t result_high{};
};

inline const auto& income_cases = reference_file.cases<IncomeCase, 4>("income");

enum OutgoBuffer : int8_t { outgo_pool };

struct OutgoCase {
    const char* name{};
    oa::test::Ref block{};
    /// Bit pattern.
    uint32_t pool_first[9]{};
    /// Bit pattern.
    uint32_t pool_last[9]{};
    /// The 80-bit result's low 64 bits.
    uint64_t result_low{};
    /// Its sign and exponent.
    uint16_t result_high{};
};

inline const auto& outgo_cases = reference_file.cases<OutgoCase, 4>("outgo");

enum ShareBuffer : int8_t { share_from_seat, share_to_seat, share_source, share_destination };

struct ShareCase {
    const char* name{};
    oa::test::Ref origin{};
    oa::test::Ref target{};
    /// Bit pattern.
    uint32_t amount{};
    uint8_t from_seat_index{};
    oa::test::Ref from_seat_pool{};
    uint32_t to_seat_occupied{};
    uint8_t to_seat_status{};
    uint8_t to_seat_index{};
    oa::test::Ref to_seat_pool{};
    /// Bit pattern.
    uint32_t source_level{};
    /// Bit pattern.
    uint32_t source_requested{};
    /// Bit pattern.
    uint32_t destination_level{};
    /// Bit pattern.
    uint32_t destination_cap{};
    /// Bit pattern.
    uint64_t destination_total{};
    /// Index into share_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into share_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShareCalled : uint8_t { share_calls_send };

using ShareCall = oa::test::Call<ShareCalled, 4>;

inline const auto& share_cases = reference_file.cases<ShareCase, 16>("share");
inline const auto& share_changes = reference_file.changes<71>("share");
inline const auto& share_calls = reference_file.calls<ShareCalled, 4, 2>("share");

enum SetupBuffer : int8_t { setup_pools, setup_game };

struct SetupCase {
    const char* name{};
    uint32_t pools_dirty0{};
    uint32_t pools_dirty1{};
    uint32_t pools_dirty2{};
    uint32_t pools_dirty3{};
    uint32_t pools_dirty4{};
    uint32_t pools_dirty5{};
    uint32_t pools_dirty6{};
    uint32_t pools_dirty7{};
    uint32_t pools_dirty8{};
    uint32_t pools_dirty9{};
    uint32_t game_seat0_occupied{};
    uint8_t game_seat0_status{};
    uint8_t game_seat0_index{};
    uint32_t game_seat1_occupied{};
    uint8_t game_seat1_status{};
    uint8_t game_seat1_index{};
    uint32_t game_seat2_occupied{};
    uint8_t game_seat2_status{};
    uint8_t game_seat2_index{};
    uint32_t game_seat3_occupied{};
    uint8_t game_seat3_status{};
    uint8_t game_seat3_index{};
    uint32_t game_seat4_occupied{};
    uint8_t game_seat4_status{};
    uint8_t game_seat4_index{};
    uint32_t game_seat5_occupied{};
    uint8_t game_seat5_status{};
    uint8_t game_seat5_index{};
    uint32_t game_seat6_occupied{};
    uint8_t game_seat6_status{};
    uint8_t game_seat6_index{};
    uint32_t game_seat7_occupied{};
    uint8_t game_seat7_status{};
    uint8_t game_seat7_index{};
    uint32_t game_seat8_occupied{};
    uint8_t game_seat8_status{};
    uint8_t game_seat8_index{};
    uint32_t game_seat9_occupied{};
    uint8_t game_seat9_status{};
    uint8_t game_seat9_index{};
    uint32_t game_seat10_occupied{};
    uint8_t game_seat10_status{};
    uint8_t game_seat10_index{};
    oa::test::Ref match{};
    /// Index into setup_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into setup_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SetupCalled : uint8_t { setup_calls_allocate, setup_calls_grids, setup_calls_profile };

using SetupCall = oa::test::Call<SetupCalled, 1>;

inline const auto& setup_cases = reference_file.cases<SetupCase, 2>("setup");
inline const auto& setup_changes = reference_file.changes<108>("setup");
inline const auto& setup_calls = reference_file.calls<SetupCalled, 1, 28>("setup");

using Pools = std::array<KingdomsPlayerPool, 10>;

/// Apply the recorded bytes to a copy, so a write anywhere else also fails.
template <class T, class Case, class Change, size_t N>
T after(T before, const Case& c, const Change (&changes)[N], int8_t buffer) {
    auto bytes = std::as_writable_bytes(std::span(&before, 1));
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        if (change.buffer == buffer)
            bytes[change.offset] = std::byte{change.value};
    }
    return before;
}

template <class T>
void check_bytes(const T& actual, const T& expected) {
    OA_CHECK(std::memcmp(&actual, &expected, sizeof(T)) == 0);
}

/// Both ends hold three samples. All intervening slots start empty.
void seed_samples(KingdomsPlayerPool& pool, const auto& c) {
    for (size_t i = 0; i < 3; ++i) {
        const auto sample = [i](const uint32_t* bits) {
            return KingdomsPoolSample{
                std::bit_cast<float>(bits[3 * i]),
                std::bit_cast<float>(bits[3 * i + 1]),
                std::bit_cast<float>(bits[3 * i + 2])
            };
        };
        pool.samples[i] = sample(c.pool_first);
        pool.samples[27 + i] = sample(c.pool_last);
    }
}

void check_clear() {
    for (const auto& c : clear_pool_cases) {
        KingdomsPlayerPool pool{};
        std::memset(&pool, 0xa5, sizeof(pool));
        const auto expected = after(pool, c, clear_pool_changes, clear_pool_pool);
        OA_CHECK(c.block.buffer == clear_pool_pool && c.block.offset == 0);
        OA_CHECK(c.result.buffer == c.block.buffer && c.result.offset == c.block.offset);
        OA_CHECK(sim_clear_resource_block(pool) == &pool);
        check_bytes(pool, expected);
    }
}

void check_roll() {
    for (const auto& c : roll_pool_cases) {
        std::printf("settle %s\n", c.name);
        OA_CHECK(c.block.buffer == roll_pool_pool && c.block.offset == 0);
        KingdomsPlayerPool pool{};
        pool.level = std::bit_cast<float>(c.pool_level);
        pool.cap = std::bit_cast<float>(c.pool_cap);
        pool.ratio = std::bit_cast<float>(c.pool_ratio);
        pool.produced = std::bit_cast<float>(c.pool_produced);
        pool.requested = std::bit_cast<float>(c.pool_requested);
        pool.gate = std::bit_cast<float>(c.pool_gate);
        pool.total = std::bit_cast<double>(c.pool_total);
        pool.wasted = std::bit_cast<double>(c.pool_wasted);
        seed_samples(pool, c);
        const auto expected = after(pool, c, roll_pool_changes, roll_pool_pool);
        sim_roll_resource_sample(pool);
        check_bytes(pool, expected);
    }
}

/// Compare the explicit leading bit, fraction, sign and biased exponent.
/// These sums are all normal doubles or zero.
void check_column(const auto& cases, int8_t buffer, double (*sum)(const KingdomsPlayerPool&)) {
    for (const auto& c : cases) {
        std::printf("sample %s\n", c.name);
        OA_CHECK(c.block.buffer == buffer && c.block.offset == 0);
        KingdomsPlayerPool pool{};
        seed_samples(pool, c);
        const auto before = pool;
        const auto bits = std::bit_cast<uint64_t>(sum(pool));
        const uint64_t exponent = (bits >> 52) & 0x7ffu;
        const uint64_t sign = (bits >> 63) << 15;
        const auto leading = uint64_t{1} << 63;
        OA_CHECK(c.result_low == (exponent ? leading | (bits << 11) : 0));
        OA_CHECK(c.result_high == (sign | (exponent ? exponent + 16383 - 1023 : 0)));
        check_bytes(pool, before);
    }
}

struct Sender {
    std::span<const ShareCall> calls{};
    const KingdomsPlayerPool* giver{};
    float debited{};
    float previous_demand{};
};

void send(void* context, uint8_t source, uint8_t destination, float amount, uint8_t kind) {
    auto& sender = *static_cast<Sender*>(context);
    OA_CHECK(!sender.calls.empty());
    if (sender.calls.empty())
        return;
    const auto& call = sender.calls.front();
    sender.calls = sender.calls.subspan(1);
    OA_CHECK(call.called == share_calls_send && call.argument_count == 4);
    // The two player identifiers are bytes, even when a whole word was supplied.
    OA_CHECK(source == static_cast<uint8_t>(call.arguments[0].offset));
    OA_CHECK(destination == static_cast<uint8_t>(call.arguments[1].offset));
    OA_CHECK(std::bit_cast<uint32_t>(amount) == call.arguments[2].offset);
    OA_CHECK(kind == call.arguments[3].offset);
    OA_CHECK(sender.giver->level == sender.debited);
    OA_CHECK(sender.giver->requested == sender.previous_demand);
}

void check_gifts() {
    for (const auto& c : share_cases) {
        std::printf("gift %s\n", c.name);
        KingdomsPlayer source{}, destination{};
        OA_CHECK(c.origin.buffer == share_from_seat && c.origin.offset == 0);
        OA_CHECK(c.from_seat_pool.buffer == share_source && c.from_seat_pool.offset == 0);
        OA_CHECK(c.to_seat_pool.buffer == share_destination && c.to_seat_pool.offset == 0);
        source.index = c.from_seat_index;
        source.float_object = 10;
        destination.index = c.to_seat_index;
        destination.occupied = c.to_seat_occupied;
        destination.status = c.to_seat_status;
        destination.float_object = 1;
        Pools pools{};
        auto& giver = pools.back();
        auto& receiver = pools.front();
        giver.level = std::bit_cast<float>(c.source_level);
        giver.requested = std::bit_cast<float>(c.source_requested);
        receiver.level = std::bit_cast<float>(c.destination_level);
        receiver.cap = std::bit_cast<float>(c.destination_cap);
        receiver.total = std::bit_cast<double>(c.destination_total);
        const auto expected_source = after(source, c, share_changes, share_from_seat);
        const auto expected_destination = after(destination, c, share_changes, share_to_seat);
        Pools expected = pools;
        expected.back() = after(giver, c, share_changes, share_source);
        expected.front() = after(receiver, c, share_changes, share_destination);
        Sender sender{
            std::span(share_calls).subspan(c.first_call, c.call_count),
            &giver,
            expected.back().level,
            giver.requested
        };
        const auto& target = c.target.buffer == share_from_seat ? source : destination;
        sim_transfer_seat_resource(
            source, target, std::bit_cast<float>(c.amount), pools, {&sender, send}
        );
        OA_CHECK(sender.calls.empty());
        check_bytes(pools, expected);
        check_bytes(source, expected_source);
        check_bytes(destination, expected_destination);
    }
}

/// Observe each allocation through its published reference before the next
/// grid or profile call. Later seats must still be untouched at that point.
struct Setup {
    KingdomsGame game{};
    Pools pools{};
    Pools expected{};
    SightGrids grids{};
    std::span<const SetupCall> calls{};
    size_t ready{};

    void check_until(SetupCalled event) {
        while (!calls.empty() && calls.front().called == setup_calls_allocate) {
            const auto& call = calls.front();
            OA_CHECK(call.argument_count == 1);
            OA_CHECK(call.arguments[0].offset == sizeof(KingdomsPlayerPool));
            OA_CHECK(call.result.buffer == setup_pools);
            OA_CHECK(
                call.result.offset == static_cast<int64_t>(ready * sizeof(KingdomsPlayerPool))
            );
            OA_CHECK(game.players[ready].float_object == ready + 1);
            check_bytes(pools[ready], expected[ready]);
            ++ready;
            calls = calls.subspan(1);
        }
        for (size_t i = ready; i < 10; ++i)
            OA_CHECK(game.players[i].float_object == 0);
        OA_CHECK(!calls.empty() && calls.front().called == event);
    }
};

void prepare_grid(
    KingdomsPlayer& seat,
    const KingdomsGame& game,
    uint8_t* data,
    uint32_t size,
    const SeatGridHooks& hooks
) {
    auto& run = *static_cast<Setup*>(hooks.context);
    run.check_until(setup_calls_grids);
    if (run.calls.empty())
        return;
    const auto& call = run.calls.front();
    OA_CHECK(&game == &run.game);
    OA_CHECK(call.argument_count == 1 && call.arguments[0].buffer == setup_game);
    const auto slot = static_cast<size_t>(&seat - game.players);
    const auto offset = offsetof(KingdomsGame, players) + slot * sizeof(KingdomsPlayer);
    OA_CHECK(static_cast<int64_t>(offset) == call.arguments[0].offset);
    const auto grid = run.grids[slot];
    OA_CHECK(data == grid.data() && size == grid.size());
    run.calls = run.calls.subspan(1);
}

/// The mission lookup starts the actual profile loader. Neither file is present.
const char* mission_string(void* context, oa_ref32, int32_t) {
    auto& run = *static_cast<Setup*>(context);
    run.check_until(setup_calls_profile);
    if (!run.calls.empty()) {
        OA_CHECK(run.calls.front().argument_count == 0);
        run.calls = run.calls.subspan(1);
    }
    return nullptr;
}

void check_setup() {
    for (const auto& c : setup_cases) {
        std::printf("setup %s\n", c.name);
        Setup run{};
        OA_CHECK(c.match.buffer == setup_game && c.match.offset == 0);
        run.calls = std::span(setup_calls).subspan(c.first_call, c.call_count);
        const auto seed = [&](size_t i, uint32_t occupied, uint8_t status, uint8_t index) {
            auto& seat = run.game.players[i];
            seat.occupied = occupied;
            seat.status = status;
            seat.index = index;
        };
        seed(0, c.game_seat0_occupied, c.game_seat0_status, c.game_seat0_index);
        seed(1, c.game_seat1_occupied, c.game_seat1_status, c.game_seat1_index);
        seed(2, c.game_seat2_occupied, c.game_seat2_status, c.game_seat2_index);
        seed(3, c.game_seat3_occupied, c.game_seat3_status, c.game_seat3_index);
        seed(4, c.game_seat4_occupied, c.game_seat4_status, c.game_seat4_index);
        seed(5, c.game_seat5_occupied, c.game_seat5_status, c.game_seat5_index);
        seed(6, c.game_seat6_occupied, c.game_seat6_status, c.game_seat6_index);
        seed(7, c.game_seat7_occupied, c.game_seat7_status, c.game_seat7_index);
        seed(8, c.game_seat8_occupied, c.game_seat8_status, c.game_seat8_index);
        seed(9, c.game_seat9_occupied, c.game_seat9_status, c.game_seat9_index);
        seed(10, c.game_seat10_occupied, c.game_seat10_status, c.game_seat10_index);
        const uint32_t dirty[] = {
            c.pools_dirty0,
            c.pools_dirty1,
            c.pools_dirty2,
            c.pools_dirty3,
            c.pools_dirty4,
            c.pools_dirty5,
            c.pools_dirty6,
            c.pools_dirty7,
            c.pools_dirty8,
            c.pools_dirty9
        };
        uint8_t grids[10][16]{};
        for (size_t i = 0; i < 10; ++i) {
            run.pools[i].samples[29].requested = std::bit_cast<float>(dirty[i]);
            run.grids[i] = grids[i];
        }
        run.expected = after(run.pools, c, setup_changes, setup_pools);
        auto expected_game = after(run.game, c, setup_changes, setup_game);
        // Convert the recorded contiguous blocks to one-based pool slots.
        const auto first = expected_game.players[0].float_object;
        for (size_t i = 0; i < 10; ++i) {
            auto& seat = expected_game.players[i];
            const auto distance = seat.float_object - first;
            OA_CHECK(distance % 400 == 0);
            seat.float_object = distance / 400 + 1;
        }
        ProfileHooks profile{};
        profile.context = &run;
        profile.mission_string = mission_string;
        profile.load_file = [](void*, const char*, int32_t& size) -> const char* {
            size = -1;
            return nullptr;
        };
        profile.apply_weights = [](void*, uint32_t) {};
        profile.apply_limits = [](void*, uint32_t) {};
        SeatGridHooks hooks{};
        hooks.context = &run;
        if (c.game_seat0_occupied)
            sim_alloc_seat_resources(run.game, run.pools, run.grids, hooks, profile, prepare_grid);
        else
            sim_alloc_seat_resources(run.game, run.pools, run.grids, hooks, profile);
        OA_CHECK(run.calls.empty());
        OA_CHECK(run.ready == 10);
        check_bytes(run.game, expected_game);
        check_bytes(run.pools, run.expected);
    }
}

/// A gift is stored either way, and counts as produced unless the rules leave gifts out.
void check_gift_count() {
    for (const bool counted : {true, false}) {
        Pools pools{};
        pools[0].level = pools[1].cap = 100;
        KingdomsPlayer source{}, destination{};
        source.float_object = 1;
        destination.float_object = 2;
        sim_transfer_seat_resource(source, destination, 40, pools, {.gifts_count = counted});
        OA_CHECK(pools[1].level == 40 && pools[1].total == (counted ? 40 : 0));
    }
}

/// An invalid slot or a missing sender must stop play with a diagnostic.
void check_fault(oa_ref32 ref, const char* message) {
    oa::test::expect_abort(message, [&] {
        Pools pools{};
        pools[0].level = 2;
        KingdomsPlayer source{}, destination{};
        source.float_object = ref;
        destination.occupied = 1;
        destination.status = 3;
        sim_transfer_seat_resource(source, destination, 1, pools, {});
    });
}
} // namespace

int main() {
    check_clear();
    check_roll();
    check_column(balance_cases, balance_pool, sim_sum_sample_column_0);
    check_column(income_cases, income_pool, sim_sum_sample_column_1);
    check_column(outgo_cases, outgo_pool, sim_sum_sample_column_2);
    check_gifts();
    check_gift_count();
    check_setup();
    check_fault(11, "invalid player pool\n");
    check_fault(1, "not implemented: net_send_shared_resource\n");
    return oa::test::check_exit_status();
}
