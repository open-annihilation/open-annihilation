// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mission dispatch, start numbers, seat lists and storage ownership.
#include "oa/kingdoms/sim/scenario.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <span>
#include <string_view>

// The script also places multiplayer starts. Its sight operation has no
// definition yet and must never be reached by a unit creation event.
namespace oa::kingdoms::sim::visibility {
void refill_sight(
    KingdomsGame&,
    const KingdomsMatchSettings&,
    KingdomsUnit*,
    KingdomsUnit*,
    const SightBuffers&,
    SightQueue&,
    const SightHooks&
) {
    scenario::not_implemented("unexpected sight refill");
}
} // namespace oa::kingdoms::sim::visibility

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::scenario::mission_state;
namespace map_events = oa::kingdoms::sim::scenario::map_script;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/scenario/tests/cases/mission_state_test.txt"
};

enum ClearSlotsBuffer : int8_t { clear_slots_table };

struct ClearSlotsCase {
    oa::test::Ref self{};
    oa::test::Ref result{};
    /// Index into clear_slots_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& clear_slots_cases = reference_file.cases<ClearSlotsCase, 1>("clear_slots");
inline const auto& clear_slots_changes = reference_file.changes<130>("clear_slots");

enum ClaimBuffer : int8_t { claim_game, claim_table };

struct ClaimCase {
    uint32_t game_seats{};
    oa::test::Ref world{};
    /// Index into claim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into claim_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ClaimCalled : uint8_t { claim_calls_reserve };

inline const auto& claim_cases = reference_file.cases<ClaimCase, 2>("claim");
inline const auto& claim_changes = reference_file.changes<135>("claim");
inline const auto& claim_calls = reference_file.calls<ClaimCalled, 1, 2>("claim");

enum ShuffleBuffer : int8_t { shuffle_values, shuffle_stream };

struct ShuffleCase {
    oa::test::Ref first{};
    oa::test::Ref last{};
    uint32_t unused{};
    uint32_t values_items[10]{};
    uint32_t stream_seed{};
    /// Index into shuffle_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into shuffle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ShuffleCalled : uint8_t { shuffle_calls_stream };

inline const auto& shuffle_cases = reference_file.cases<ShuffleCase, 4>("shuffle");
inline const auto& shuffle_changes = reference_file.changes<31>("shuffle");
inline const auto& shuffle_calls = reference_file.calls<ShuffleCalled, 1, 17>("shuffle");

enum ForwardBuffer : int8_t { forward_holder, forward_script, forward_unit };

struct ForwardCase {
    oa::test::Ref self{};
    oa::test::Ref created{};
    oa::test::Ref holder_script{};
    uint32_t unit_flags{};
    uint16_t unit_slot{};
    uint8_t unit_seat{};
    /// Index into forward_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into forward_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ForwardCalled : uint8_t { forward_calls_invoke };

using ForwardCall = oa::test::Call<ForwardCalled, 9>;

inline const auto& forward_cases = reference_file.cases<ForwardCase, 2>("forward");
inline const auto& forward_changes = reference_file.changes<1>("forward");
inline const auto& forward_calls = reference_file.calls<ForwardCalled, 9, 1>("forward");

enum SweepBuffer : int8_t { sweep_game, sweep_tokens, sweep_unit };

struct SweepCase {
    oa::test::Ref input{};
    uint32_t game_end{};
    oa::test::Ref game_all_units[2]{};
    uint16_t game_limit{};
    oa::test::Ref game_window[2]{};
    int32_t tokens_count{};
    uint32_t unit_flags{};
    oa::test::Ref unit_seat{};
    oa::test::Ref world{};
    /// Index into sweep_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sweep_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SweepCalled : uint8_t {
    sweep_calls_stop,
    sweep_calls_read,
    sweep_calls_explode,
    sweep_calls_disable
};

using SweepCall = oa::test::Call<SweepCalled, 3>;

inline const auto& sweep_cases = reference_file.cases<SweepCase, 3>("sweep");
inline const auto& sweep_changes = reference_file.changes<3>("sweep");
inline const auto& sweep_calls = reference_file.calls<SweepCalled, 3, 8>("sweep");

/// Checks the whole output, including the bytes that must stay unchanged.
void check_bytes(
    const auto& test,
    const auto& changes,
    int buffer,
    auto before,
    const auto& after,
    uint32_t origin = 0
) {
    static_assert(sizeof before == sizeof after);
    auto bytes = std::as_writable_bytes(std::span(&before, 1));
    for (const auto& change : std::span(changes).subspan(test.first_change, test.change_count)) {
        if (change.buffer == buffer && change.offset >= origin &&
            change.offset - origin < bytes.size())
            bytes[change.offset - origin] = static_cast<std::byte>(change.value);
    }
    OA_CHECK(std::memcmp(&before, &after, sizeof after) == 0);
}

/// Selects the calls made by one case.
auto calls(const auto& test, const auto& all) {
    return std::span(all).subspan(test.first_call, test.call_count);
}

/// The test stores references as byte positions in the case's arena.
constexpr uint32_t first_buffer = 0x38001000;
constexpr uint32_t after_game = 0x3801b000;

oa_ref32 address(const auto& ref, uint32_t base) {
    return (ref.buffer < 0 ? 0u : base) + static_cast<uint32_t>(ref.offset);
}

SeatSlots filled_slots() {
    std::array<uint8_t, 160> fill{};
    fill.fill(0xa5);
    return std::bit_cast<SeatSlots>(fill);
}

void check_tables() {
    for (const auto& test : clear_slots_cases) {
        auto slots = filled_slots();
        const auto result = sim_clear_seat_slots(slots, address(test.self, first_buffer));
        OA_CHECK(result == address(test.result, first_buffer));
        check_bytes(test, clear_slots_changes, clear_slots_table, filled_slots(), slots);
    }
    for (const auto& test : claim_cases) {
        KingdomsGame game{};
        game.seat_objects = test.game_seats;
        const auto before = game;
        const auto reserve = calls(test, claim_calls).front();
        OA_CHECK(reserve.arguments[0].offset == sizeof(SeatSlots));
        SeatStore store{};
        store.available = address(reserve.result, after_game);
        store.table = filled_slots();
        sim_alloc_seat_objects(game, store);
        OA_CHECK(store.available == 0);
        check_bytes(test, claim_changes, claim_game, before, game);
        check_bytes(test, claim_changes, claim_table, filled_slots(), store.table);
    }
}

void check_shuffle() {
    for (const auto& test : shuffle_cases) {
        auto values = std::bit_cast<std::array<int32_t, 10>>(test.values_items);
        const auto before = values;
        auto seed = test.stream_seed;
        const auto count =
            static_cast<size_t>(test.last.offset - test.first.offset) / sizeof(int32_t);
        sim_shuffle_dword_span(std::span(values).first(count), seed);
        check_bytes(test, shuffle_changes, shuffle_values, before, values);
        check_bytes(test, shuffle_changes, shuffle_stream, test.stream_seed, seed, 20);
        OA_CHECK(calls(test, shuffle_calls).size() == count - 1);
    }
    // One nonzero number at each side of the fifteen-bit boundary and two beyond.
    std::array<int32_t, 32771> wide{};
    wide[32767] = 1;
    wide[32768] = 2;
    wide[32769] = 3;
    wide[32770] = 4;
    uint32_t seed = 1234;
    sim_shuffle_dword_span(wide, seed);
    OA_CHECK(seed == 0x2f7189dcu);
    OA_CHECK(wide[421] == 3 && wide[8477] == 4 && wide[12951] == 1 && wide[32767] == 2);
    OA_CHECK(std::ranges::count(wide, 0) == 32767);
}

void check_forward() {
    for (const auto& test : forward_cases) {
        map_events::MapScriptHolder holder{};
        KingdomsUnit unit{};
        unit.flags = test.unit_flags;
        unit.slot_index = test.unit_slot;
        unit.seat_byte = test.unit_seat;
        const auto before = unit;

        struct Invocation {
            map_events::MapScript& script;
            std::span<const ForwardCall> expected;
            size_t count{};
        } state{holder.script, calls(test, forward_calls)};

        map_events::MapScriptHooks hooks{};
        hooks.context = &state;
        hooks.invoke = [](void* context,
                          map_events::MapScript& target,
                          const char* name,
                          int32_t a,
                          int32_t b,
                          int32_t c,
                          int32_t d,
                          int32_t e,
                          int32_t f,
                          int32_t g) {
            auto& invocation = *static_cast<Invocation*>(context);
            OA_CHECK(&target == &invocation.script);
            OA_CHECK(std::string_view(name) == "UnitCreated");
            OA_CHECK(invocation.count < invocation.expected.size());
            if (invocation.count >= invocation.expected.size())
                return;
            const auto& call = invocation.expected[invocation.count++];
            OA_CHECK(call.arguments[0].buffer == forward_script);
            const int32_t args[] = {a, b, c, d, e, f, g};
            for (size_t i = 0; i < std::size(args); ++i)
                OA_CHECK(args[i] == call.arguments[i + 2].offset);
        };
        sim_forward_unit_created(holder, unit, hooks);
        OA_CHECK(state.count == state.expected.size());
        check_bytes(test, forward_changes, forward_unit, before, unit);
    }
}

void check_commands() {
    for (const auto& test : sweep_cases) {
        KingdomsGame game{};
        game.mission_end = test.game_end;
        std::array<KingdomsUnit, 2> units{};
        auto& target = units[1];
        target.flags = test.unit_flags;
        target.seat = 4;
        const auto before = target;
        auto& player = game.players[3];
        player.units_begin = 1;
        player.units_end = 1;
        player.unit_limit = test.game_limit;
        ai::profile::ProfileTokens tokens{};
        tokens.count = test.tokens_count;
        core::units::UnitEnv env{};
        env.game = &game;
        env.units = units.data();
        env.unit_count = 2;
        combat::Announcements match{env};

        struct Sweep {
            std::span<const SweepCall> expected;
            KingdomsUnit& unit;
            const ai::profile::ProfileTokens& tokens;
            size_t cursor{};

            const SweepCall& take(SweepCalled kind) {
                OA_CHECK(cursor < expected.size());
                const auto& call = expected[cursor++];
                OA_CHECK(call.called == kind);
                return call;
            }

            void operation(SweepCalled kind, KingdomsUnit& victim, int32_t value) {
                const auto& call = take(kind);
                OA_CHECK(&victim == &unit);
                OA_CHECK(call.arguments[0].buffer == sweep_unit);
                OA_CHECK(call.arguments[1].offset == value);
            }
        } state{calls(test, sweep_calls), target, tokens};

        match.death.context = &state;
        match.death.stop_orders = [](void* context, KingdomsUnit& unit, int32_t which) {
            static_cast<Sweep*>(context)->operation(sweep_calls_stop, unit, which);
            unit.flags = 0;
        };
        match.death.announce_death = [](void*, KingdomsUnit& unit, int32_t) {
            // An already removed unit sends no death notice.
            OA_CHECK(unit.flags == 0);
        };
        match.calls.context = &state;
        match.calls.explode = [](void* context, KingdomsUnit& unit, int32_t kind) {
            auto& sweep = *static_cast<Sweep*>(context);
            sweep.operation(sweep_calls_explode, unit, kind);
            unit.flags = 0;
        };
        CommandHooks hooks{};
        hooks.context = &state;
        hooks.token_int = [](void* context,
                             const ai::profile::ProfileTokens& words,
                             int32_t index,
                             int32_t fallback) {
            auto& sweep = *static_cast<Sweep*>(context);
            const auto& call = sweep.take(sweep_calls_read);
            OA_CHECK(&words == &sweep.tokens);
            OA_CHECK(call.arguments[1].offset == index);
            OA_CHECK(call.arguments[2].offset == fallback);
            return static_cast<int32_t>(call.result.offset);
        };
        hooks.disable_end = [](void* context, oa_ref32 end) {
            auto& sweep = *static_cast<Sweep*>(context);
            OA_CHECK(sweep.take(sweep_calls_disable).arguments[0].offset == end);
        };
        sim_command_kill_side(match, tokens, hooks);
        OA_CHECK(state.cursor == state.expected.size());
        check_bytes(test, sweep_changes, sweep_unit, before, target);
    }
}

// clang-format off
enum PruneSlotsBuffer : int8_t { prune_slots_game, prune_slots_manager, prune_slots_refs, prune_slots_objects, prune_slots_methods };

struct PruneSlotsCase {
    const char* name{};
    oa::test::Ref game_layers{};
    oa::test::Ref manager_begin{};
    oa::test::Ref manager_end{};
    oa::test::Ref manager_tail{};
    oa::test::Ref manager_stop{};
    oa::test::Ref refs_a{};
    oa::test::Ref refs_b{};
    oa::test::Ref refs_c{};
    oa::test::Ref refs_d{};
    oa::test::Ref objects_a{};
    oa::test::Ref objects_b{};
    oa::test::Ref objects_c{};
    oa::test::Ref objects_d{};
    uint32_t methods_release{};
    uint32_t methods_step{};
    uint32_t methods_expired{};
    oa::test::Ref world{};
    /// Index into prune_slots_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into prune_slots_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PruneSlotsCalled : uint8_t { prune_slots_calls_release, prune_slots_calls_step, prune_slots_calls_expired };

inline const auto& prune_slots_cases = reference_file.cases<PruneSlotsCase, 7>("prune_slots");
inline const auto& prune_slots_changes = reference_file.changes<11>("prune_slots");
inline const auto& prune_slots_calls = reference_file.calls<PruneSlotsCalled, 2, 28>("prune_slots");

// clang-format on

void check_pruning(const PruneSlotsCase& row) {
    KingdomsGame game{};
    game.seat_objects = 1;
    SeatStore store{};
    auto& first = store.table.seats[0].objects;
    auto& last = store.table.seats[OA_KINGDOMS_PLAYER_COUNT - 1].objects;
    first.begin = static_cast<uint32_t>(row.manager_begin.offset);
    first.end = static_cast<uint32_t>(row.manager_end.offset);
    last.begin = static_cast<uint32_t>(row.manager_tail.offset);
    last.end = static_cast<uint32_t>(row.manager_stop.offset);
    std::array<oa_ref32, 4> objects{1, 2, 3, 4};
    store.objects[0] = std::span{objects}.first(3);
    store.objects[OA_KINGDOMS_PLAYER_COUNT - 1] = std::span{objects}.last(1);
    auto expected = store.table;
    std::array<uint32_t, 4> refs{
        static_cast<uint32_t>(row.refs_a.offset),
        static_cast<uint32_t>(row.refs_b.offset),
        static_cast<uint32_t>(row.refs_c.offset),
        static_cast<uint32_t>(row.refs_d.offset)
    };
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& c = prune_slots_changes[row.first_change + i];
        auto* target = c.buffer == prune_slots_manager ? reinterpret_cast<uint8_t*>(&expected)
                                                       : reinterpret_cast<uint8_t*>(refs.data());
        target[c.offset] = c.value;
    }

    struct Log {
        uint32_t index, end;

        int32_t check(PruneSlotsCalled type, oa_ref32 item, uint32_t flag = 0) {
            OA_CHECK(index < end);
            if (index >= end)
                return 0;
            const auto& event = prune_slots_calls[index++];
            OA_CHECK(event.called == type);
            OA_CHECK(event.arguments[0].buffer == prune_slots_objects);
            OA_CHECK(event.arguments[0].offset == (item - 1) * 4u);
            if (event.argument_count == 2)
                OA_CHECK(event.arguments[1].offset == flag);
            return static_cast<int32_t>(event.result.offset);
        }
    } log{row.first_call, row.first_call + row.call_count};

    EffectSteps hooks{};
    hooks.lifetime.context = &log;
    hooks.lifetime.destroy = [](void* context, oa_ref32 item, uint32_t flag) {
        static_cast<Log*>(context)->check(prune_slots_calls_release, item, flag);
    };
    hooks.advance = [](void* context, oa_ref32 item) {
        static_cast<Log*>(context)->check(prune_slots_calls_step, item);
    };
    hooks.expired = [](void* context, oa_ref32 item) {
        return static_cast<Log*>(context)->check(prune_slots_calls_expired, item);
    };
    render_forward_effect_prune(game, store, hooks);
    OA_CHECK(log.index == log.end);
    OA_CHECK(!std::memcmp(&store.table, &expected, sizeof(expected)));
    for (size_t i = 0; i < refs.size(); ++i)
        OA_CHECK((objects[i] - 1) * 4u == refs[i]);
}

/// An expired object that nothing can destroy ends the program.
void check_missing_destroy() {
    oa::test::expect_not_implemented("destroy seat object", [] {
        KingdomsGame game{};
        game.seat_objects = 1;
        SeatStore store{};
        std::array<oa_ref32, 1> objects{1};
        store.objects[0] = objects;
        store.table.seats[0].objects.end = sizeof(objects);
        EffectSteps hooks{};
        hooks.expired = [](void*, oa_ref32) { return 1; };
        render_forward_effect_prune(game, store, hooks);
    });
}
} // namespace

int main() {
    for (const auto& row : prune_slots_cases)
        check_pruning(row);
    check_missing_destroy();
    check_tables();
    check_shuffle();
    check_forward();
    check_commands();
    return oa::test::check_exit_status();
}
