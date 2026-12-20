// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mana, cloak, wind, names, and the game speed. Every expected value is a
// literal. A missing call ends the program and names what it was given.

#include "oa/kingdoms/sim/core/commands.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::core::cache::ObjectCache;
using oa::kingdoms::sim::core::commands::ActivityHooks;
using oa::kingdoms::sim::core::commands::CacheHooks;
using oa::kingdoms::sim::core::commands::ConsoleCommand;
using oa::kingdoms::sim::core::commands::ConsoleHooks;
using oa::kingdoms::sim::core::commands::GameSpeed;
using oa::kingdoms::sim::core::commands::HeadingVector;
using oa::kingdoms::sim::core::commands::util_add_clamped_to_cap;
using oa::kingdoms::sim::core::commands::util_spend_if_covered;
using oa::kingdoms::sim::core::commands::SelectedUnit;
using oa::kingdoms::sim::core::commands::SelectionHooks;
using oa::kingdoms::sim::core::commands::UsageHooks;
using oa::kingdoms::sim::core::commands::sim_command_set_wind;
using oa::kingdoms::sim::core::commands::sim_copy_unit_def_name;
using oa::kingdoms::sim::core::commands::sim_heading_vector_negated;
using oa::kingdoms::sim::core::commands::sim_lower_game_speed;
using oa::kingdoms::sim::core::commands::sim_raise_game_speed;
using oa::kingdoms::sim::core::commands::sim_set_object_cache_scale;
using oa::kingdoms::sim::core::commands::sim_set_selected_experience;
using oa::kingdoms::sim::core::commands::sim_snap_game_speed;
using oa::kingdoms::sim::core::commands::sim_tick_mana_and_cloak;

[[nodiscard]] float bits_to_float(uint32_t pattern) noexcept {
    return std::bit_cast<float>(pattern);
}

[[nodiscard]] uint32_t float_bits(float value) noexcept {
    return std::bit_cast<uint32_t>(value);
}

// Reference cases, generated: set kxwqrsrnzk, 41 cases. Do not edit by hand.
enum RechargeBuffer : int8_t { recharge_pair };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RechargeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RechargeCase {
    const char* name{};
    RechargeRef owner{};
    /// Bit pattern.
    uint32_t amount{};
    /// Bit pattern.
    uint32_t pair_current{};
    /// Bit pattern.
    uint32_t pair_cap{};
    /// Index into recharge_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RechargeCase recharge_cases[] = {
    {"zero pair", {recharge_pair, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 0, 0},
    {"under", {recharge_pair, 0}, 0x40000000u, 0x40a00000u, 0x41200000u, 0, 1},
    {"equal", {recharge_pair, 0}, 0x40a00000u, 0x40a00000u, 0x41200000u, 1, 2},
    {"over", {recharge_pair, 0}, 0x40e00000u, 0x40c00000u, 0x41200000u, 3, 2},
    {"negative", {recharge_pair, 0}, 0xc0000000u, 0x40a00000u, 0x41200000u, 5, 1},
    {"both negative", {recharge_pair, 0}, 0xc0a00000u, 0xc0800000u, 0xc1000000u, 6, 2},
    {"below zero", {recharge_pair, 0}, 0xc0800000u, 0xc0a00000u, 0xc0c00000u, 8, 2},
    {"positive and negative zero",
     {recharge_pair, 0},
     0x80000000u,
     0x00000000u,
     0x80000000u,
     10,
     0},
    {"both signed zeros", {recharge_pair, 0}, 0x80000000u, 0x80000000u, 0x41200000u, 10, 0},
    {"signed zero limit", {recharge_pair, 0}, 0x00000000u, 0x3f800000u, 0x80000000u, 10, 2},
    {"positive infinity", {recharge_pair, 0}, 0x3f800000u, 0x7f800000u, 0x41200000u, 12, 2},
    {"negative infinity", {recharge_pair, 0}, 0x3f800000u, 0xff800000u, 0x41200000u, 14, 0},
    {"infinite amount", {recharge_pair, 0}, 0x7f800000u, 0x40000000u, 0x41200000u, 14, 2},
    {"negative infinite amount", {recharge_pair, 0}, 0xff800000u, 0x40000000u, 0x41200000u, 16, 2},
    {"two positive infinities", {recharge_pair, 0}, 0x7f800000u, 0x7f800000u, 0x41200000u, 18, 2},
    {"two negative infinities", {recharge_pair, 0}, 0xff800000u, 0xff800000u, 0x41200000u, 20, 0},
    {"opposite infinities", {recharge_pair, 0}, 0xff800000u, 0x7f800000u, 0x41200000u, 20, 2},
    {"infinite limit", {recharge_pair, 0}, 0x40000000u, 0x40000000u, 0xff800000u, 22, 2},
    {"quiet balance", {recharge_pair, 0}, 0x3f800000u, 0x7fc00037u, 0x41200000u, 24, 0},
    {"signalling balance", {recharge_pair, 0}, 0x3f800000u, 0x7f800013u, 0x41200000u, 24, 1},
    {"quiet cost", {recharge_pair, 0}, 0xffc00370u, 0x40000000u, 0x41200000u, 25, 4},
    {"signalling cost", {recharge_pair, 0}, 0xff800018u, 0x40000000u, 0x41200000u, 29, 3},
    {"unordered cap", {recharge_pair, 0}, 0x40000000u, 0x40800000u, 0x7fc00800u, 32, 1},
    {"two payloads", {recharge_pair, 0}, 0xffc01122u, 0x7fc00010u, 0x41200000u, 33, 3},
    {"smaller payload", {recharge_pair, 0}, 0xffc00001u, 0x7fc00010u, 0x41200000u, 36, 0},
    {"equal payloads", {recharge_pair, 0}, 0xffc00010u, 0x7fc00010u, 0x41200000u, 36, 0},
    {"equal payloads reversed", {recharge_pair, 0}, 0x7fc00010u, 0xffc00010u, 0x41200000u, 36, 1},
    {"two signalling payloads", {recharge_pair, 0}, 0xff800001u, 0x7f808080u, 0x41200000u, 37, 1},
    {"quiet smaller", {recharge_pair, 0}, 0x7f803211u, 0x7fc00001u, 0x41200000u, 38, 0},
    {"signalling larger", {recharge_pair, 0}, 0x7fc00001u, 0x7f803211u, 0x41200000u, 38, 3},
    {"quiet larger", {recharge_pair, 0}, 0x7f800001u, 0x7fc03211u, 0x41200000u, 41, 0},
    {"signalling smaller", {recharge_pair, 0}, 0x7fc03211u, 0x7f800001u, 0x41200000u, 41, 3},
    {"lowest payload", {recharge_pair, 0}, 0x00000000u, 0x7f800001u, 0x41200000u, 44, 1},
    {"lowest negative payload", {recharge_pair, 0}, 0x00000000u, 0xff800001u, 0x41200000u, 45, 1},
    {"adjacent payloads", {recharge_pair, 0}, 0x7fc00010u, 0xffc00011u, 0x41200000u, 46, 0},
    {"tiny", {recharge_pair, 0}, 0x00000001u, 0x00000001u, 0x00000001u, 46, 0},
    {"subnormal difference", {recharge_pair, 0}, 8388607u, 0x00800000u, 0x41200000u, 46, 3},
    {"half ulp tie", {recharge_pair, 0}, 0x33800000u, 0x3f800000u, 0x41200000u, 49, 0},
    {"half ulp odd", {recharge_pair, 0}, 0x33800000u, 0x3f800001u, 0x41200000u, 49, 1},
    {"largest finite", {recharge_pair, 0}, 0x7f7fffffu, 0x7f7fffffu, 0x7f7fffffu, 50, 0},
    {"overflow to infinity", {recharge_pair, 0}, 0xff7fffffu, 0x7f7fffffu, 0x7f800000u, 50, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RechargeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RechargeChange recharge_changes[] = {
    {recharge_pair, 2, 0xe0}, {recharge_pair, 2, 0x20}, {recharge_pair, 3, 0x41},
    {recharge_pair, 2, 0x20}, {recharge_pair, 3, 0x41}, {recharge_pair, 2, 0x40},
    {recharge_pair, 2, 0x10}, {recharge_pair, 3, 0xc1}, {recharge_pair, 2, 0x10},
    {recharge_pair, 3, 0xc1}, {recharge_pair, 2, 0x00}, {recharge_pair, 3, 0x80},
    {recharge_pair, 2, 0x20}, {recharge_pair, 3, 0x41}, {recharge_pair, 2, 0x20},
    {recharge_pair, 3, 0x41}, {recharge_pair, 2, 0x80}, {recharge_pair, 3, 0xff},
    {recharge_pair, 2, 0x20}, {recharge_pair, 3, 0x41}, {recharge_pair, 2, 0xc0},
    {recharge_pair, 3, 0xff}, {recharge_pair, 2, 0x80}, {recharge_pair, 3, 0xff},
    {recharge_pair, 2, 0xc0}, {recharge_pair, 0, 0x70}, {recharge_pair, 1, 0x03},
    {recharge_pair, 2, 0xc0}, {recharge_pair, 3, 0xff}, {recharge_pair, 0, 0x18},
    {recharge_pair, 2, 0xc0}, {recharge_pair, 3, 0xff}, {recharge_pair, 2, 0xc0},
    {recharge_pair, 0, 0x22}, {recharge_pair, 1, 0x11}, {recharge_pair, 3, 0xff},
    {recharge_pair, 3, 0x7f}, {recharge_pair, 2, 0xc0}, {recharge_pair, 0, 0x01},
    {recharge_pair, 1, 0x00}, {recharge_pair, 2, 0xc0}, {recharge_pair, 0, 0x11},
    {recharge_pair, 1, 0x32}, {recharge_pair, 2, 0xc0}, {recharge_pair, 2, 0xc0},
    {recharge_pair, 2, 0xc0}, {recharge_pair, 0, 0xff}, {recharge_pair, 1, 0xff},
    {recharge_pair, 2, 0xff}, {recharge_pair, 0, 0x02}, {recharge_pair, 0, 0x00},
    {recharge_pair, 1, 0x00}, {recharge_pair, 2, 0x00}, {recharge_pair, 3, 0x00},
};
// End of reference cases kxwqrsrnzk.

// Reference cases, generated: set rppspxhyrm, 41 cases. Do not edit by hand.
enum SpendBuffer : int8_t { spend_pair };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpendRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SpendCase {
    const char* name{};
    SpendRef owner{};
    /// Bit pattern.
    uint32_t amount{};
    /// Bit pattern.
    uint32_t pair_current{};
    /// Bit pattern.
    uint32_t pair_cap{};
    uint8_t result{};
    /// Index into spend_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SpendCase spend_cases[] = {
    {"zero pair", {spend_pair, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 1u, 0, 0},
    {"under", {spend_pair, 0}, 0x40000000u, 0x40a00000u, 0x41200000u, 1u, 0, 1},
    {"equal", {spend_pair, 0}, 0x40a00000u, 0x40a00000u, 0x41200000u, 1u, 1, 2},
    {"over", {spend_pair, 0}, 0x40e00000u, 0x40c00000u, 0x41200000u, 0u, 3, 0},
    {"negative", {spend_pair, 0}, 0xc0000000u, 0x40a00000u, 0x41200000u, 1u, 3, 1},
    {"both negative", {spend_pair, 0}, 0xc0a00000u, 0xc0800000u, 0xc1000000u, 1u, 4, 1},
    {"below zero", {spend_pair, 0}, 0xc0800000u, 0xc0a00000u, 0xc0c00000u, 0u, 5, 0},
    {"positive and negative zero",
     {spend_pair, 0},
     0x80000000u,
     0x00000000u,
     0x80000000u,
     1u,
     5,
     0},
    {"both signed zeros", {spend_pair, 0}, 0x80000000u, 0x80000000u, 0x41200000u, 1u, 5, 1},
    {"signed zero limit", {spend_pair, 0}, 0x00000000u, 0x3f800000u, 0x80000000u, 1u, 6, 0},
    {"positive infinity", {spend_pair, 0}, 0x3f800000u, 0x7f800000u, 0x41200000u, 1u, 6, 0},
    {"negative infinity", {spend_pair, 0}, 0x3f800000u, 0xff800000u, 0x41200000u, 0u, 6, 0},
    {"infinite amount", {spend_pair, 0}, 0x7f800000u, 0x40000000u, 0x41200000u, 0u, 6, 0},
    {"negative infinite amount", {spend_pair, 0}, 0xff800000u, 0x40000000u, 0x41200000u, 1u, 6, 2},
    {"two positive infinities", {spend_pair, 0}, 0x7f800000u, 0x7f800000u, 0x41200000u, 1u, 8, 2},
    {"two negative infinities", {spend_pair, 0}, 0xff800000u, 0xff800000u, 0x41200000u, 1u, 10, 1},
    {"opposite infinities", {spend_pair, 0}, 0xff800000u, 0x7f800000u, 0x41200000u, 1u, 11, 0},
    {"infinite limit", {spend_pair, 0}, 0x40000000u, 0x40000000u, 0xff800000u, 1u, 11, 1},
    {"quiet balance", {spend_pair, 0}, 0x3f800000u, 0x7fc00037u, 0x41200000u, 1u, 12, 0},
    {"signalling balance", {spend_pair, 0}, 0x3f800000u, 0x7f800013u, 0x41200000u, 1u, 12, 1},
    {"quiet cost", {spend_pair, 0}, 0xffc00370u, 0x40000000u, 0x41200000u, 1u, 13, 4},
    {"signalling cost", {spend_pair, 0}, 0xff800018u, 0x40000000u, 0x41200000u, 1u, 17, 3},
    {"unordered cap", {spend_pair, 0}, 0x40000000u, 0x40800000u, 0x7fc00800u, 1u, 20, 1},
    {"two payloads", {spend_pair, 0}, 0xffc01122u, 0x7fc00010u, 0x41200000u, 1u, 21, 3},
    {"smaller payload", {spend_pair, 0}, 0xffc00001u, 0x7fc00010u, 0x41200000u, 1u, 24, 0},
    {"equal payloads", {spend_pair, 0}, 0xffc00010u, 0x7fc00010u, 0x41200000u, 1u, 24, 0},
    {"equal payloads reversed", {spend_pair, 0}, 0x7fc00010u, 0xffc00010u, 0x41200000u, 1u, 24, 1},
    {"two signalling payloads", {spend_pair, 0}, 0xff800001u, 0x7f808080u, 0x41200000u, 1u, 25, 1},
    {"quiet smaller", {spend_pair, 0}, 0x7f803211u, 0x7fc00001u, 0x41200000u, 1u, 26, 0},
    {"signalling larger", {spend_pair, 0}, 0x7fc00001u, 0x7f803211u, 0x41200000u, 1u, 26, 3},
    {"quiet larger", {spend_pair, 0}, 0x7f800001u, 0x7fc03211u, 0x41200000u, 1u, 29, 0},
    {"signalling smaller", {spend_pair, 0}, 0x7fc03211u, 0x7f800001u, 0x41200000u, 1u, 29, 3},
    {"lowest payload", {spend_pair, 0}, 0x00000000u, 0x7f800001u, 0x41200000u, 1u, 32, 1},
    {"lowest negative payload", {spend_pair, 0}, 0x00000000u, 0xff800001u, 0x41200000u, 1u, 33, 1},
    {"adjacent payloads", {spend_pair, 0}, 0x7fc00010u, 0xffc00011u, 0x41200000u, 1u, 34, 0},
    {"tiny", {spend_pair, 0}, 0x00000001u, 0x00000001u, 0x00000001u, 1u, 34, 1},
    {"subnormal difference", {spend_pair, 0}, 8388607u, 0x00800000u, 0x41200000u, 1u, 35, 2},
    {"half ulp tie", {spend_pair, 0}, 0x33800000u, 0x3f800000u, 0x41200000u, 1u, 37, 3},
    {"half ulp odd", {spend_pair, 0}, 0x33800000u, 0x3f800001u, 0x41200000u, 1u, 40, 1},
    {"largest finite", {spend_pair, 0}, 0x7f7fffffu, 0x7f7fffffu, 0x7f7fffffu, 1u, 41, 4},
    {"overflow to infinity", {spend_pair, 0}, 0xff7fffffu, 0x7f7fffffu, 0x7f800000u, 1u, 45, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SpendChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SpendChange spend_changes[] = {
    {spend_pair, 2, 0x40}, {spend_pair, 2, 0x00}, {spend_pair, 3, 0x00}, {spend_pair, 2, 0xe0},
    {spend_pair, 3, 0x3f}, {spend_pair, 3, 0x00}, {spend_pair, 2, 0x80}, {spend_pair, 3, 0x7f},
    {spend_pair, 2, 0xc0}, {spend_pair, 3, 0xff}, {spend_pair, 2, 0xc0}, {spend_pair, 3, 0x00},
    {spend_pair, 2, 0xc0}, {spend_pair, 0, 0x70}, {spend_pair, 1, 0x03}, {spend_pair, 2, 0xc0},
    {spend_pair, 3, 0xff}, {spend_pair, 0, 0x18}, {spend_pair, 2, 0xc0}, {spend_pair, 3, 0xff},
    {spend_pair, 2, 0x00}, {spend_pair, 0, 0x22}, {spend_pair, 1, 0x11}, {spend_pair, 3, 0xff},
    {spend_pair, 3, 0x7f}, {spend_pair, 2, 0xc0}, {spend_pair, 0, 0x01}, {spend_pair, 1, 0x00},
    {spend_pair, 2, 0xc0}, {spend_pair, 0, 0x11}, {spend_pair, 1, 0x32}, {spend_pair, 2, 0xc0},
    {spend_pair, 2, 0xc0}, {spend_pair, 2, 0xc0}, {spend_pair, 0, 0x00}, {spend_pair, 0, 0x01},
    {spend_pair, 2, 0x00}, {spend_pair, 0, 0xff}, {spend_pair, 1, 0xff}, {spend_pair, 2, 0x7f},
    {spend_pair, 0, 0x00}, {spend_pair, 0, 0x00}, {spend_pair, 1, 0x00}, {spend_pair, 2, 0x00},
    {spend_pair, 3, 0x00}, {spend_pair, 0, 0x00}, {spend_pair, 1, 0x00}, {spend_pair, 2, 0x80},
};
// End of reference cases rppspxhyrm.

/// The balance and cap are adjacent floats in the packed unit.
template <class Row, class Change, class Action>
void check_balance(const Row& row, std::span<const Change> changes, Action apply) {
    KingdomsUnit unit{};
    unit.mana_current = bits_to_float(row.pair_current);
    unit.mana_max = bits_to_float(row.pair_cap);
    auto expected = std::bit_cast<std::array<uint8_t, sizeof(unit)>>(unit);
    for (const auto& change : changes.subspan(row.first_change, row.change_count)) {
        OA_CHECK(change.buffer == row.owner.buffer);
        OA_CHECK(change.offset < 8);
        expected.at(offsetof(KingdomsUnit, mana_current) + change.offset) = change.value;
    }
    apply(unit, bits_to_float(row.amount));
    OA_CHECK(std::memcmp(&unit, expected.data(), expected.size()) == 0);
}

void check_balances() {
    for (const auto& row : recharge_cases)
        check_balance(
            row, std::span<const RechargeChange>(recharge_changes), util_add_clamped_to_cap
        );
    for (const auto& row : spend_cases)
        check_balance(
            row, std::span<const SpendChange>(spend_changes), [&](KingdomsUnit& unit, float cost) {
                OA_CHECK(util_spend_if_covered(unit, cost) == row.result);
            }
        );
}

struct ActivityLog {
    int count = 0;
    uint8_t bits[4]{};
    int32_t modes[4]{};
};

void send_activity(void* context, KingdomsUnit& unit, uint8_t bit, int32_t mode) noexcept {
    auto* log = static_cast<ActivityLog*>(context);
    if (log->count < 4) {
        log->bits[log->count] = bit;
        log->modes[log->count] = mode;
    }
    log->count += 1;
    if (mode == 0)
        unit.activity = static_cast<uint8_t>(unit.activity & static_cast<uint8_t>(~bit));
    else
        unit.activity = static_cast<uint8_t>(unit.activity | bit);
}

struct ManaWorld {
    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    KingdomsGame game{};
    ActivityLog activity{};
};

void run_mana(ManaWorld& world) {
    ActivityHooks activity{};
    activity.context = &world.activity;
    activity.send = send_activity;
    sim_tick_mana_and_cloak(world.unit, world.definition, world.game, activity);
}

void check_recharge(uint32_t build_bits, int adds) {
    ManaWorld world{};
    world.unit.flags = 0x01000000u;
    world.unit.build_remaining = bits_to_float(build_bits);
    world.unit.mana_current = 1.0f;
    world.unit.mana_max = 10.0f;
    world.definition.mana_recharge = 0.25f;
    run_mana(world);
    OA_CHECK(world.activity.count == 1);
    OA_CHECK(world.activity.bits[0] == 4);
    OA_CHECK(world.activity.modes[0] == 0);
    if (adds == 1) {
        OA_CHECK(world.unit.mana_current == 1.25f);
    } else {
        OA_CHECK(world.unit.mana_current == 1.0f);
    }
}

void check_mana() {
    check_recharge(0x00000000u, 1);
    check_recharge(0x80000000u, 1);
    check_recharge(0x7fc00000u, 1);
    check_recharge(0x7f800001u, 1);
    check_recharge(0xff800001u, 1);
    check_recharge(0x00000001u, 0);
    check_recharge(0x7f800000u, 0);
    check_recharge(0xff800000u, 0);
    check_recharge(0x3f800000u, 0);
    check_recharge(0xbf800000u, 0);

    ManaWorld clamped{};
    clamped.unit.flags = 0x01000000u;
    clamped.unit.build_remaining = 0.0f;
    clamped.unit.mana_current = 9.5f;
    clamped.unit.mana_max = 10.0f;
    clamped.definition.mana_recharge = 1.0f;
    run_mana(clamped);
    OA_CHECK(clamped.unit.mana_current == 10.0f);

    ManaWorld standing{};
    standing.unit.flags = 0x01000200u;
    standing.unit.build_remaining = 1.0f;
    standing.unit.mana_current = 10.0f;
    standing.definition.cloak_cost = 3.0f;
    standing.definition.cloak_cost_moving = 9.0f;
    standing.unit.callback_cleared = 4;
    standing.game.sim_tick = 4;
    run_mana(standing);
    OA_CHECK(standing.unit.mana_current == 7.0f);
    OA_CHECK(standing.unit.callback_cleared == 4);
    OA_CHECK(standing.activity.count == 1);
    OA_CHECK(standing.activity.bits[0] == 4);
    OA_CHECK(standing.activity.modes[0] == 1);
    OA_CHECK(standing.unit.activity == 4);

    for (uint32_t flags : {0x01000204u, 0x01000208u, 0x0100020cu}) {
        ManaWorld moving{};
        moving.unit.flags = flags;
        moving.unit.build_remaining = 1.0f;
        moving.unit.mana_current = 10.0f;
        moving.definition.cloak_cost = 3.0f;
        moving.definition.cloak_cost_moving = 9.0f;
        moving.game.sim_tick = 1;
        run_mana(moving);
        OA_CHECK(moving.unit.mana_current == 1.0f);
        OA_CHECK(moving.activity.modes[0] == 1);
    }

    ManaWorld occupy{};
    occupy.unit.flags = 0x01000203u;
    occupy.unit.build_remaining = 1.0f;
    occupy.unit.mana_current = 10.0f;
    occupy.definition.cloak_cost = 3.0f;
    occupy.definition.cloak_cost_moving = 9.0f;
    occupy.game.sim_tick = 1;
    run_mana(occupy);
    OA_CHECK(occupy.unit.mana_current == 7.0f);

    ManaWorld low_bit{};
    low_bit.unit.flags = 0x01000201u;
    low_bit.unit.build_remaining = 1.0f;
    low_bit.unit.mana_current = 10.0f;
    low_bit.definition.cloak_cost = 3.0f;
    low_bit.definition.cloak_cost_moving = 9.0f;
    low_bit.game.sim_tick = 1;
    run_mana(low_bit);
    OA_CHECK(low_bit.unit.mana_current == 7.0f);
    OA_CHECK(low_bit.activity.modes[0] == 1);

    ManaWorld equal{};
    equal.unit.flags = 0x01000200u;
    equal.unit.build_remaining = 1.0f;
    equal.unit.mana_current = 4.0f;
    equal.definition.cloak_cost = 4.0f;
    equal.game.sim_tick = 1;
    run_mana(equal);
    OA_CHECK(equal.unit.mana_current == 0.0f);
    OA_CHECK(equal.activity.modes[0] == 1);

    ManaWorld unordered{};
    unordered.unit.flags = 0x01000200u;
    unordered.unit.build_remaining = 1.0f;
    unordered.unit.mana_current = 10.0f;
    unordered.definition.cloak_cost = bits_to_float(0x7fc00000u);
    unordered.game.sim_tick = 1;
    run_mana(unordered);
    OA_CHECK(float_bits(unordered.unit.mana_current) == 0x7fc00000u);
    OA_CHECK(unordered.activity.modes[0] == 1);
    OA_CHECK(unordered.activity.count == 1);

    ManaWorld unpaid{};
    unpaid.unit.flags = 0x01000200u;
    unpaid.unit.build_remaining = 1.0f;
    unpaid.unit.mana_current = 1.0f;
    unpaid.definition.cloak_cost = 5.0f;
    unpaid.game.sim_tick = 10;
    unpaid.unit.callback_cleared = 0;
    run_mana(unpaid);
    OA_CHECK(unpaid.unit.callback_cleared == 100);
    OA_CHECK(unpaid.activity.modes[0] == 0);
    OA_CHECK(unpaid.activity.bits[0] == 4);
    OA_CHECK(unpaid.unit.mana_current == 1.0f);

    ManaWorld later{};
    later.unit.flags = 0x01000200u;
    later.unit.build_remaining = 1.0f;
    later.unit.mana_current = 1.0f;
    later.definition.cloak_cost = 5.0f;
    later.game.sim_tick = 10;
    later.unit.callback_cleared = 1000;
    run_mana(later);
    OA_CHECK(later.unit.callback_cleared == 1000);
    OA_CHECK(later.activity.modes[0] == 0);

    ManaWorld wrapped{};
    wrapped.unit.flags = 0x01000200u;
    wrapped.unit.build_remaining = 1.0f;
    wrapped.unit.mana_current = 1.0f;
    wrapped.definition.cloak_cost = 5.0f;
    wrapped.game.sim_tick = 0xfffffffa;
    wrapped.unit.callback_cleared = 0;
    run_mana(wrapped);
    OA_CHECK(wrapped.unit.callback_cleared == 0x54u);

    ManaWorld wrapped_kept{};
    wrapped_kept.unit.flags = 0x01000200u;
    wrapped_kept.unit.build_remaining = 1.0f;
    wrapped_kept.unit.mana_current = 1.0f;
    wrapped_kept.definition.cloak_cost = 5.0f;
    wrapped_kept.game.sim_tick = 0xfffffffa;
    wrapped_kept.unit.callback_cleared = 200;
    run_mana(wrapped_kept);
    OA_CHECK(wrapped_kept.unit.callback_cleared == 200);

    ManaWorld waiting{};
    waiting.unit.flags = 0x01000200u;
    waiting.unit.build_remaining = 1.0f;
    waiting.unit.mana_current = 10.0f;
    waiting.definition.cloak_cost = 3.0f;
    waiting.game.sim_tick = 50;
    waiting.unit.callback_cleared = 100;
    run_mana(waiting);
    OA_CHECK(waiting.unit.mana_current == 10.0f);
    OA_CHECK(waiting.unit.callback_cleared == 100);
    OA_CHECK(waiting.activity.modes[0] == 0);

    ManaWorld held{};
    held.unit.flags = 0x01000600u;
    held.unit.build_remaining = 1.0f;
    held.unit.mana_current = 10.0f;
    held.definition.cloak_cost = 3.0f;
    held.game.sim_tick = 1;
    run_mana(held);
    OA_CHECK(held.unit.mana_current == 10.0f);
    OA_CHECK(held.activity.modes[0] == 0);

    ManaWorld open{};
    open.unit.flags = 0x01000000u;
    open.unit.build_remaining = 1.0f;
    open.unit.activity = 4;
    open.unit.mana_current = 4.0f;
    run_mana(open);
    OA_CHECK(open.unit.mana_current == 4.0f);
    OA_CHECK(open.activity.modes[0] == 0);
    OA_CHECK(open.unit.activity == 0);

    ManaWorld dead{};
    dead.unit.flags = 0;
    dead.unit.build_remaining = 0.0f;
    dead.unit.mana_current = 2.0f;
    dead.definition.mana_recharge = 1.0f;
    run_mana(dead);
    OA_CHECK(dead.activity.count == 0);
    OA_CHECK(dead.unit.mana_current == 2.0f);

    ManaWorld marked{};
    marked.unit.flags = 0x00000001u;
    marked.unit.build_remaining = 0.0f;
    marked.unit.mana_current = 2.0f;
    marked.unit.mana_max = 10.0f;
    marked.definition.mana_recharge = 1.0f;
    run_mana(marked);
    OA_CHECK(marked.activity.count == 0);
    OA_CHECK(marked.unit.mana_current == 2.0f);

    ManaWorld far{};
    far.unit.flags = 0x01000200u;
    far.unit.build_remaining = 1.0f;
    far.unit.mana_current = 1.0f;
    far.definition.cloak_cost = 5.0f;
    far.game.sim_tick = 0x7ffffff0u;
    far.unit.callback_cleared = 5;
    run_mana(far);
    OA_CHECK(far.unit.callback_cleared == 0x8000004au);
    OA_CHECK(far.activity.modes[0] == 0);

    ManaWorld recharged{};
    recharged.unit.flags = 0x01000200u;
    recharged.unit.mana_current = 2.0f;
    recharged.unit.mana_max = 10.0f;
    recharged.definition.mana_recharge = 1.0f;
    recharged.definition.cloak_cost = 3.0f;
    recharged.game.sim_tick = 1;
    run_mana(recharged);
    OA_CHECK(recharged.unit.mana_current == 0.0f);
    OA_CHECK(recharged.activity.modes[0] == 1);
    OA_CHECK(recharged.unit.callback_cleared == 0);
}

void check_heading(uint16_t heading, int32_t magnitude, int32_t x, int32_t z) {
    const HeadingVector vector = sim_heading_vector_negated(heading, magnitude);
    OA_CHECK(vector.x == x);
    OA_CHECK(vector.y == 0);
    OA_CHECK(vector.z == z);
}

void check_heading() {
    check_heading(0, 65536, 0, -65536);
    check_heading(0x4000, 65536, -65536, 0);
    check_heading(0x8000, 65536, 0, 65536);
    check_heading(0xc000, 65536, 65536, 0);
    check_heading(0x2000, 65536, -46344, -46344);
    check_heading(0x1234, -80000, 34209, 72314);
}

struct FloatTokens {
    double values[4]{};
    int calls = 0;
    int32_t index = -1;
    double fallback = -1.0;
};

struct CacheLog {
    int calls = 0;
    const ObjectCache* object_cache = nullptr;
    bool held_when_reported = false;
};

double
token_float(void* context, const ConsoleCommand& command, int32_t index, double fallback) noexcept {
    auto* tokens = static_cast<FloatTokens*>(context);
    tokens->calls += 1;
    tokens->index = index;
    tokens->fallback = fallback;
    if (index < 0 || index >= command.count)
        return fallback;
    return tokens->values[index];
}

void report_cache_size(void* context) noexcept {
    auto* log = static_cast<CacheLog*>(context);
    log->calls += 1;
    log->held_when_reported = log->object_cache != nullptr && log->object_cache->held != 0;
}

void check_scale(int32_t count, double parsed, uint32_t want, int parses) {
    FloatTokens tokens{};
    tokens.values[0] = 4.0;
    tokens.values[1] = parsed;
    ConsoleCommand command{};
    command.count = count;
    ConsoleHooks console{};
    console.context = &tokens;
    console.token_float = token_float;
    ObjectCache object_cache{};
    object_cache.capacity = 0;
    object_cache.held = 0x444;
    CacheLog cache_log{};
    cache_log.object_cache = &object_cache;
    CacheHooks cache{};
    cache.context = &cache_log;
    cache.report_cache_size = report_cache_size;
    float scale = bits_to_float(0x3e800000u);
    sim_set_object_cache_scale(command, scale, object_cache, console, cache);
    OA_CHECK(float_bits(scale) == want);
    OA_CHECK(tokens.calls == parses);
    if (parses == 1) {
        OA_CHECK(tokens.index == 1);
        OA_CHECK(tokens.fallback == 0.0);
    }
    OA_CHECK(cache_log.calls == 1);
    OA_CHECK(cache_log.held_when_reported);
    OA_CHECK(object_cache.held == 0);
}

void check_scale() {
    check_scale(2, 0.5, 0x3f000000u, 1);
    check_scale(2, bits_to_float(0x3effffffu), 0x3f000000u, 1);
    check_scale(2, 0.0, 0x3f000000u, 1);
    check_scale(2, -1.0, 0x3f000000u, 1);
    check_scale(2, bits_to_float(0x7fc00000u), 0x3f000000u, 1);
    check_scale(2, 2.0, 0x40000000u, 1);
    check_scale(2, bits_to_float(0x7f800000u), 0x7f800000u, 1);
    check_scale(0, 0.25, 0x3f800000u, 0);
    check_scale(1, 0.25, 0x3f800000u, 0);
    check_scale(3, 0.25, 0x3f800000u, 0);
}

struct IntTokens {
    int32_t values[4]{};
    int calls = 0;
    int32_t indices[4]{};
    int32_t fallbacks[4]{};
};

struct UsageLog {
    int calls = 0;
    char text[64]{};
    int32_t second = -1;
    int32_t third = -1;
    int32_t fourth = -1;
};

int32_t
token_int(void* context, const ConsoleCommand& command, int32_t index, int32_t fallback) noexcept {
    auto* tokens = static_cast<IntTokens*>(context);
    if (tokens->calls < 4) {
        tokens->indices[tokens->calls] = index;
        tokens->fallbacks[tokens->calls] = fallback;
    }
    tokens->calls += 1;
    if (index < 0 || index >= command.count)
        return fallback;
    return tokens->values[index];
}

void print_line(
    void* context, const char* text, int32_t second, int32_t third, int32_t fourth
) noexcept {
    auto* log = static_cast<UsageLog*>(context);
    log->calls += 1;
    log->second = second;
    log->third = third;
    log->fourth = fourth;
    std::snprintf(log->text, sizeof log->text, "%s", text == nullptr ? "" : text);
}

struct Pick {
    SelectedUnit items[4]{};
    int count = 0;
    int cursor = 0;
    int saw_prior = 0;
    int32_t prior = 7;
};

bool next_selected(void* context, SelectedUnit& out) noexcept {
    auto* pick = static_cast<Pick*>(context);
    if (pick->cursor == 1 && pick->items[0].unit != nullptr &&
        pick->items[0].unit->experience == pick->prior)
        pick->saw_prior = 1;
    if (pick->cursor >= pick->count)
        return false;
    out = pick->items[pick->cursor];
    pick->cursor += 1;
    return true;
}

void prepare_unit(KingdomsUnit& unit, KingdomsUnitDef& definition, uint32_t step, uint32_t flags) {
    unit.experience = 7;
    unit.level_override = 0.0f;
    definition.experience = step;
    definition.special_flags = flags;
}

void check_level(int32_t count, int32_t token, int32_t cap, int32_t want) {
    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    prepare_unit(unit, definition, 100, 0);
    IntTokens tokens{};
    tokens.values[0] = 99;
    tokens.values[1] = token;
    tokens.values[2] = 8;
    ConsoleCommand command{};
    command.count = count;
    ConsoleHooks console{};
    console.context = &tokens;
    console.token_int = token_int;
    Pick pick{};
    pick.count = 1;
    pick.items[0].unit = &unit;
    pick.items[0].definition = &definition;
    SelectionHooks selection{};
    selection.context = &pick;
    selection.next_selected = next_selected;
    SelectedUnit store[2]{};
    std::size_t stored = 99;
    sim_set_selected_experience(command, cap, store, stored, console, selection);
    OA_CHECK(stored == 1);
    OA_CHECK(store[0].unit == &unit);
    OA_CHECK(unit.experience == want);
    if (count >= 2) {
        OA_CHECK(tokens.calls == 1);
        OA_CHECK(tokens.indices[0] == 1);
        OA_CHECK(tokens.fallbacks[0] == 0);
    } else {
        OA_CHECK(tokens.calls == 0);
    }
}

void check_experience() {
    check_level(1, 4, 10, 1050);
    check_level(0, 4, 10, 1050);
    check_level(2, 4, 10, 450);
    check_level(3, 4, 10, 450);
    check_level(2, -5, 10, 50);
    check_level(2, 40, 10, 1050);
    check_level(2, 10, 10, 1050);
    check_level(1, 4, -3, -250);
    check_level(2, 0, 10, 50);

    KingdomsUnit first{};
    KingdomsUnit second{};
    KingdomsUnit third{};
    KingdomsUnitDef first_def{};
    KingdomsUnitDef second_def{};
    KingdomsUnitDef third_def{};
    prepare_unit(first, first_def, 100, 0);
    prepare_unit(second, second_def, 10, 0);
    prepare_unit(third, third_def, 100, 0);
    second.level_override = bits_to_float(0x3f800000u);
    IntTokens tokens{};
    tokens.values[1] = 4;
    ConsoleCommand command{};
    command.count = 2;
    ConsoleHooks console{};
    console.context = &tokens;
    console.token_int = token_int;
    Pick pick{};
    pick.count = 3;
    pick.items[0].unit = &first;
    pick.items[0].definition = &first_def;
    pick.items[1].unit = &second;
    pick.items[1].definition = &second_def;
    pick.items[2].unit = &third;
    pick.items[2].definition = &third_def;
    SelectionHooks selection{};
    selection.context = &pick;
    selection.next_selected = next_selected;
    SelectedUnit store[4]{};
    std::size_t stored = 0;
    sim_set_selected_experience(command, 10, store, stored, console, selection);
    OA_CHECK(stored == 3);
    OA_CHECK(pick.saw_prior == 1);
    OA_CHECK(first.experience == 450);
    OA_CHECK(second.experience == 7);
    OA_CHECK(third.experience == 450);

    KingdomsUnit kept{};
    KingdomsUnitDef kept_def{};
    prepare_unit(kept, kept_def, 100, 0x10u);
    Pick kept_pick{};
    kept_pick.count = 1;
    kept_pick.items[0].unit = &kept;
    kept_pick.items[0].definition = &kept_def;
    selection.context = &kept_pick;
    stored = 0;
    sim_set_selected_experience(command, 10, store, stored, console, selection);
    OA_CHECK(kept.experience == 7);
}

void check_wind_usage(int32_t count) {
    UsageLog usage_log{};
    UsageHooks usage{};
    usage.context = &usage_log;
    usage.print_line = print_line;
    ConsoleHooks console{};
    console.token_int = token_int;
    KingdomsGame game{};
    game.wind_speed = 7;
    game.wind_dir = 9;
    game.wind_x = 11;
    game.wind_y = 13;
    game.wind_next = 15;
    game.wind_changed = 0xab00;
    game.sim_tick = 1000;
    uint32_t generator = 577304129u;
    ConsoleCommand command{};
    command.count = count;
    sim_command_set_wind(command, game, generator, console, usage);
    OA_CHECK(usage_log.calls == 1);
    OA_CHECK(std::strcmp(usage_log.text, "usage : wind speed direction") == 0);
    OA_CHECK(usage_log.second == 2);
    OA_CHECK(usage_log.third == 0);
    OA_CHECK(usage_log.fourth == 10);
    OA_CHECK(game.wind_speed == 7);
    OA_CHECK(game.wind_dir == 9);
    OA_CHECK(game.wind_x == 11);
    OA_CHECK(game.wind_y == 13);
    OA_CHECK(game.wind_next == 15);
    OA_CHECK(game.wind_changed == 0xab00);
    OA_CHECK(generator == 577304129u);
}

void check_wind_store(
    uint32_t seed,
    int32_t speed,
    int32_t direction,
    int32_t want_x,
    int32_t want_y,
    int16_t want_dir,
    uint32_t tick,
    uint32_t want_next,
    uint32_t want_seed
) {
    IntTokens tokens{};
    tokens.values[0] = 99;
    tokens.values[1] = speed;
    tokens.values[2] = direction;
    ConsoleCommand command{};
    command.count = 3;
    ConsoleHooks console{};
    console.context = &tokens;
    console.token_int = token_int;
    UsageLog usage_log{};
    UsageHooks usage{};
    usage.context = &usage_log;
    usage.print_line = print_line;
    KingdomsGame game{};
    game.sim_tick = tick;
    game.wind_changed = 0xab00;
    uint32_t generator = seed;
    sim_command_set_wind(command, game, generator, console, usage);
    OA_CHECK(usage_log.calls == 0);
    OA_CHECK(tokens.calls == 2);
    OA_CHECK(tokens.indices[0] == 1);
    OA_CHECK(tokens.indices[1] == 2);
    OA_CHECK(tokens.fallbacks[0] == 0);
    OA_CHECK(tokens.fallbacks[1] == 0);
    OA_CHECK(game.wind_speed == speed);
    OA_CHECK(game.wind_dir == want_dir);
    OA_CHECK(game.wind_x == want_x);
    OA_CHECK(game.wind_y == want_y);
    OA_CHECK(game.wind_next == want_next);
    OA_CHECK(game.wind_changed == 0xab01);
    OA_CHECK(generator == want_seed);
}

void check_wind() {
    check_wind_usage(2);
    check_wind_usage(0);
    check_wind_usage(-1);
    check_wind_store(577304129u, 65536, 0x4000, 65536, 0, 0x4000, 1000, 1360, 1561853952u);
    check_wind_store(577304129u, 65536, 0, 0, 65536, 0, 1000, 1210, 1561853952u);
    check_wind_store(577304129u, 65536, 0x2000, 46344, 46344, 0x2000, 1000, 1360, 1561853952u);
    check_wind_store(
        577304129u, 65536, 0xc000, -65536, 0, static_cast<int16_t>(0xc000), 1000, 1210, 1561853952u
    );
    check_wind_store(
        577304129u, 65536, 0x8000, 0, -65536, static_cast<int16_t>(0x8000), 1000, 1210, 1561853952u
    );
    check_wind_store(577304129u, 0x100000, 0, 0, 0x100000, 0, 1000, 1210, 1561853952u);
    check_wind_store(577304129u, 100, 0x1ffff, 0, 100, -1, 1000, 1210, 1561853952u);
    check_wind_store(1691272428u, 65536, 0x4000, 65536, 0, 0x4000, 1000, 1150, 214761471u);
    check_wind_store(511833665u, 65536, 0x4000, 65536, 0, 0x4000, 1000, 1180, 214761472u);
    check_wind_store(3782276673u, 65536, 0x4000, 65536, 0, 0x4000, 1000, 1300, 1073741824u);
    check_wind_store(4028364353u, 65536, 0x4000, 65536, 0, 0x4000, 1000, 1420, 2147418112u);
    check_wind_store(577304129u, 65536, 0x4000, 65536, 0, 0x4000, 0xfffffff0u, 344, 1561853952u);
    check_wind_store(
        577304129u, 1600000001, 0x6000, 1131445313, -1131445313, 0x6000, 1000, 1360, 1561853952u
    );
}

struct NameStore {
    char destination[32]{};
    char canary = 'Q';
};

void check_one_name(const KingdomsUnitDef* table, uint32_t index, const char* want) {
    NameStore store{};
    std::memset(store.destination, 'Z', sizeof store.destination);
    sim_copy_unit_def_name(store.destination, table, index);
    OA_CHECK(std::strcmp(store.destination, want) == 0);
    OA_CHECK(store.destination[31] == '\0');
    OA_CHECK(store.canary == 'Q');
}

void check_names_copied() {
    KingdomsUnitDef table[2]{};
    std::snprintf(table[0].unitname, sizeof table[0].unitname, "Archer");
    std::snprintf(table[1].unitname, sizeof table[1].unitname, "Mage");
    check_one_name(table, 0, "Archer");
    check_one_name(table, 1, "Mage");
    check_one_name(table, 0x10000u, "Archer");
    check_one_name(table, 0x10001u, "Mage");

    std::snprintf(table[1].unitname, sizeof table[1].unitname, "Mage");
    std::memset(table[1].unitname + 5, 'q', 27);
    NameStore padded{};
    std::memset(padded.destination, 'Z', sizeof padded.destination);
    sim_copy_unit_def_name(padded.destination, table, 1);
    const char padded_want[32] = "Mage";
    OA_CHECK(std::memcmp(padded.destination, padded_want, 32) == 0);

    std::memset(table[0].unitname, 'A', sizeof table[0].unitname);
    table[0].description[0] = 'X';
    NameStore full{};
    std::memset(full.destination, 'Z', sizeof full.destination);
    sim_copy_unit_def_name(full.destination, table, 0);
    OA_CHECK(full.destination[30] == 'A');
    OA_CHECK(full.destination[31] == '\0');
    OA_CHECK(full.canary == 'Q');
    OA_CHECK(std::strlen(full.destination) == 31);
}

void check_speed() {
    GameSpeed speed{};
    KingdomsGame game{};
    speed.target = 4;
    speed.live = 1;
    game.clock_accum = bits_to_float(0x7fc00000u);
    sim_snap_game_speed(speed, game, 3);
    OA_CHECK(speed.target == 10);
    OA_CHECK(speed.live == 10);
    OA_CHECK(float_bits(game.clock_accum) == 0);

    speed.target = 7;
    speed.live = 2;
    game.clock_accum = 4.0f;
    sim_snap_game_speed(speed, game, 4);
    OA_CHECK(speed.target == 7);
    OA_CHECK(speed.live == 7);
    OA_CHECK(game.clock_accum == 0.0f);

    speed.target = 7;
    speed.live = 2;
    sim_snap_game_speed(speed, game, 2);
    OA_CHECK(speed.target == 7);
    OA_CHECK(speed.live == 7);

    speed.live = 6;
    speed.target = 7;
    sim_raise_game_speed(speed);
    OA_CHECK(speed.live == 7);
    sim_raise_game_speed(speed);
    OA_CHECK(speed.live == 7);
    speed.live = 9;
    sim_raise_game_speed(speed);
    OA_CHECK(speed.live == 9);
    speed.live = -1;
    speed.target = 0;
    sim_raise_game_speed(speed);
    OA_CHECK(speed.live == 0);
    speed.live = -2147483648;
    speed.target = -2147483647;
    sim_raise_game_speed(speed);
    OA_CHECK(speed.live == -2147483647);

    speed.live = 1;
    sim_lower_game_speed(speed);
    OA_CHECK(speed.live == 0);
    sim_lower_game_speed(speed);
    OA_CHECK(speed.live == 0);
    speed.live = -1;
    sim_lower_game_speed(speed);
    OA_CHECK(speed.live == -1);
    speed.live = -2147483648;
    sim_lower_game_speed(speed);
    OA_CHECK(speed.live == -2147483648);

    speed.live = -5;
    speed.target = -5;
    sim_raise_game_speed(speed);
    OA_CHECK(speed.live == -5);
    speed.live = 0;
    speed.target = 0;
    sim_raise_game_speed(speed);
    OA_CHECK(speed.live == 0);
}

void check_routine_names() {
    const auto names = oa::kingdoms::sim::core::commands::not_implemented_routines();
    std::printf("not implemented %zu\n", names.size());
    OA_CHECK(names.empty());
    OA_CHECK(oa::kingdoms::sim::core::commands::commands_not_implemented.empty());
}

#ifndef _WIN32
void call_missing_activity() {
    KingdomsUnit unit{};
    unit.flags = 0x01000000u;
    unit.build_remaining = 1.0f;
    KingdomsUnitDef definition{};
    KingdomsGame game{};
    ActivityHooks activity{};
    sim_tick_mana_and_cloak(unit, definition, game, activity);
}

void call_full_selection() {
    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    Pick pick{};
    pick.count = 2;
    pick.items[0].unit = &unit;
    pick.items[0].definition = &definition;
    pick.items[1] = pick.items[0];
    SelectionHooks selection{};
    selection.context = &pick;
    selection.next_selected = next_selected;
    ConsoleCommand command{};
    command.count = 1;
    ConsoleHooks console{};
    SelectedUnit store[1]{};
    std::size_t stored = 0;
    sim_set_selected_experience(command, 10, store, stored, console, selection);
}

void call_unset_selection() {
    ConsoleCommand command{};
    command.count = 1;
    ConsoleHooks console{};
    SelectionHooks selection{};
    SelectedUnit store[1]{};
    std::size_t stored = 0;
    sim_set_selected_experience(command, 10, store, stored, console, selection);
}

void call_unset_usage() {
    ConsoleCommand command{};
    command.count = 1;
    KingdomsGame game{};
    uint32_t generator = 1;
    ConsoleHooks console{};
    UsageHooks usage{};
    sim_command_set_wind(command, game, generator, console, usage);
}

void call_unset_token_int() {
    ConsoleCommand command{};
    command.count = 3;
    KingdomsGame game{};
    uint32_t generator = 1;
    ConsoleHooks console{};
    UsageHooks usage{};
    sim_command_set_wind(command, game, generator, console, usage);
}

void call_unset_token_float() {
    ConsoleCommand command{};
    command.count = 2;
    float scale = 0;
    ObjectCache object_cache{};
    ConsoleHooks console{};
    CacheHooks cache{};
    sim_set_object_cache_scale(command, scale, object_cache, console, cache);
}

void call_unset_cache_size() {
    ConsoleCommand command{};
    command.count = 1;
    float scale = 0;
    ObjectCache object_cache{};
    ConsoleHooks console{};
    CacheHooks cache{};
    sim_set_object_cache_scale(command, scale, object_cache, console, cache);
}

void expect_program_end(const char* expected, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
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
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

} // namespace

int main() {
    check_routine_names();
    check_balances();
    check_mana();
    check_heading();
    check_scale();
    check_experience();
    check_wind();
    check_names_copied();
    check_speed();
#ifndef _WIN32
    expect_program_end("not implemented: net_send_unit_activity\n", call_missing_activity);
    expect_program_end("list full: selected units\n", call_full_selection);
    expect_program_end("not implemented: ui_hud_append_selected_units\n", call_unset_selection);
    expect_program_end("not implemented: net_handle_chat\n", call_unset_usage);
    expect_program_end("not implemented: console_get_token_int\n", call_unset_token_int);
    expect_program_end("not implemented: console_get_token_float\n", call_unset_token_float);
    expect_program_end("not implemented: object cache size\n", call_unset_cache_size);
#endif
    std::printf("commands checked\n");
    return oa::test::check_exit_status();
}
