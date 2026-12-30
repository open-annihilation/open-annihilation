// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/match_status/unit_stream.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstring>
#include <memory>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame::match_status;
namespace net = oa::netgame;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/netgame/match-status/tests/cases/unit_stream_test.txt"};

enum UnitReceiverBuffer : int8_t { unit_receiver_game, unit_receiver_defs, unit_receiver_root, unit_receiver_settings, unit_receiver_sender, unit_receiver_units, unit_receiver_motion, unit_receiver_driver, unit_receiver_methods, unit_receiver_stream };

struct UnitReceiverCase {
    const char* name{};
    oa::test::Ref player{};
    oa::test::Ref packet{};
    uint32_t game_count{};
    uint32_t game_bits{};
    oa::test::Ref game_defs{};
    uint32_t defs_trait{};
    oa::test::Ref root_settings{};
    int32_t settings_modulus{};
    uint32_t sender_used{};
    uint32_t sender_tick{};
    oa::test::Ref sender_start{};
    oa::test::Ref sender_last{};
    uint8_t sender_role{};
    uint16_t units_type0{};
    oa::test::Ref units_motion0{};
    oa::test::Ref units_seat0{};
    uint32_t units_flags0{};
    uint16_t units_type1{};
    oa::test::Ref units_motion1{};
    oa::test::Ref units_seat1{};
    uint32_t units_flags1{};
    uint16_t units_type2{};
    oa::test::Ref units_motion2{};
    oa::test::Ref units_seat2{};
    uint32_t units_flags2{};
    oa::test::Ref motion_driver{};
    oa::test::Ref driver_methods{};
    oa::test::Ref methods_apply{};
    uint32_t stream_part0{};
    uint32_t stream_part1{};
    uint32_t stream_part2{};
    uint32_t stream_part3{};
    uint32_t stream_part4{};
    uint32_t stream_part5{};
    oa::test::Ref match{};
    oa::test::Ref holder{};
    /// Index into unit_receiver_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into unit_receiver_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UnitReceiverCalled : uint8_t { unit_receiver_calls_move, unit_receiver_calls_settle, unit_receiver_calls_full, unit_receiver_calls_ground, unit_receiver_calls_fly, unit_receiver_calls_release, unit_receiver_calls_delta };

inline const auto& unit_receiver_cases = reference_file.cases<UnitReceiverCase, 18>("unit_receiver");
inline const auto& unit_receiver_changes = reference_file.changes<16>("unit_receiver");
inline const auto& unit_receiver_calls = reference_file.calls<UnitReceiverCalled, 2, 87>("unit_receiver");

// clang-format on

struct Calls {
    const UnitReceiverCase& row;
    KingdomsUnit* first{};
    uint32_t count{};

    void check(UnitReceiverCalled name, const KingdomsUnit* unit = nullptr) {
        OA_CHECK(count < row.call_count);
        if (count >= row.call_count)
            return;
        const auto& expected = unit_receiver_calls[row.first_call + count++];
        OA_CHECK(name == expected.called);
        if (unit) {
            const auto& arg = expected.arguments[name == unit_receiver_calls_settle ? 0 : 1];
            OA_CHECK(arg.buffer == unit_receiver_units);
            OA_CHECK(arg.offset == (unit - first) * static_cast<int64_t>(sizeof(KingdomsUnit)));
        }
    }
};

Calls& calls(void* context) {
    return *static_cast<Calls*>(context);
}

void check_receiver(const UnitReceiverCase& c) {
    auto game = std::make_unique<KingdomsGame>();
    game->unit_def_count = c.game_count;
    game->type_id_bits = c.game_bits;
    std::array<KingdomsUnitDef, 4> definitions{};
    definitions[2].trait_flags = c.defs_trait;
    std::array<KingdomsUnit, 4> units{};
    auto& player = game->players[0];
    player.occupied = c.sender_used;
    player.status = c.sender_role;
    player.body_tick = c.sender_tick;
    const auto ref = [&units](oa::test::Ref field) -> oa_ref32 {
        if (field.buffer != unit_receiver_units)
            return 0;
        constexpr int64_t stride = sizeof(KingdomsUnit);
        OA_CHECK(field.offset >= 0 && field.offset % stride == 0);
        const auto slot = 1 + field.offset / stride;
        OA_CHECK(slot < static_cast<int64_t>(units.size()));
        return static_cast<oa_ref32>(slot);
    };
    player.units_begin = ref(c.sender_start);
    player.units_end = ref(c.sender_last);
    auto set =
        [&](size_t index, uint16_t type, oa::test::Ref motion, oa::test::Ref seat, uint32_t flags) {
            auto& unit = units[index];
            unit.type_index = type;
            unit.motion = motion.buffer == unit_receiver_motion;
            unit.seat = seat.buffer == unit_receiver_sender;
            unit.flags = flags;
        };
    set(1, c.units_type0, c.units_motion0, c.units_seat0, c.units_flags0);
    set(2, c.units_type1, c.units_motion1, c.units_seat1, c.units_flags1);
    set(3, c.units_type2, c.units_motion2, c.units_seat2, c.units_flags2);
    oa::kingdoms::sim::core::units::UnitEnv world{};
    world.game = game.get();
    world.units = units.data();
    world.unit_count = static_cast<int32_t>(units.size());
    world.defs = definitions.data();
    world.def_count = static_cast<int32_t>(definitions.size());
    KingdomsMatchSettings settings{};
    settings.unit_modulus = c.settings_modulus;
    const uint32_t words[]{
        c.stream_part0,
        c.stream_part1,
        c.stream_part2,
        c.stream_part3,
        c.stream_part4,
        c.stream_part5
    };
    std::array<uint8_t, sizeof words> bytes{};
    for (size_t i = 0; i < std::size(words); ++i)
        oa::base::bytes::store_le32(bytes.data() + i * sizeof(uint32_t), words[i]);
    Calls log{c, units.data() + 1};
    UnitStreamHooks hooks{};
    hooks.context = &log;
    hooks.delta = [](void* ctx, KingdomsUnit& unit, net::BitReader&) {
        OA_CHECK(unit.motion == 1);
        calls(ctx).check(unit_receiver_calls_delta);
    };
    hooks.ground = [](void* ctx, net::BitReader&) { calls(ctx).check(unit_receiver_calls_ground); };
    hooks.flyer = [](void* ctx, net::BitReader&) { calls(ctx).check(unit_receiver_calls_fly); };
    hooks.release_flyer = [](void* ctx) { calls(ctx).check(unit_receiver_calls_release); };
    hooks.move = [](void* ctx, KingdomsUnit& unit) {
        calls(ctx).check(unit_receiver_calls_move, &unit);
    };
    hooks.settle = [](void* ctx, KingdomsUnit& unit) {
        calls(ctx).check(unit_receiver_calls_settle, &unit);
    };
    hooks.full = [](void* ctx, KingdomsUnit& unit, net::BitReader&) {
        calls(ctx).check(unit_receiver_calls_full, &unit);
    };
    auto expected = player;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = unit_receiver_changes[c.first_change + i];
        OA_CHECK(change.buffer == unit_receiver_sender && change.offset < sizeof expected);
        reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
    }
    OA_CHECK(net_apply_unit_state(world, &player, bytes, settings, hooks) == net::WireError::ok);
    OA_CHECK(log.count == c.call_count);
    OA_CHECK(std::memcmp(&player, &expected, sizeof player) == 0);
}

} // namespace

int main() {
    for (const auto& c : unit_receiver_cases)
        check_receiver(c);
    return oa::test::check_exit_status();
}
