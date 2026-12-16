// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit values, service calls and the flying-piece shutdown walk.
#include "oa/kingdoms/sim/script.hpp"

#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/sim/debris_pool.hpp"
#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <span>
#include <string_view>

namespace {

namespace script = oa::kingdoms::sim::script;
namespace values = script::values;
namespace map = oa::kingdoms::sim::map;
namespace movement = oa::kingdoms::sim::movement;
namespace orders = oa::kingdoms::sim::orders;
namespace calls = script::calls;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using script::calls::FlyingSlot;

// Reference cases, generated: set wvyqwmgzqy, 52 cases. Do not edit by hand.
enum ReadValueBuffer : int8_t {
    read_value_machine,
    read_value_table,
    read_value_unit,
    read_value_definition,
    read_value_world,
    read_value_units,
    read_value_point
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadValueRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadValueCase {
    ReadValueRef self{};
    int32_t selector{};
    int32_t first{};
    int32_t second{};
    int32_t third{};
    int32_t fourth{};
    uint8_t unit_activity{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    uint16_t unit_heading{};
    int16_t unit_health{};
    /// Bit pattern.
    uint32_t unit_remaining{};
    uint32_t definition_maximum{};
    int32_t definition_height{};
    int32_t units_x{};
    int32_t units_y{};
    int32_t units_z{};
    uint32_t units_flags{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    ReadValueRef game{};
    int32_t result{};
    /// Index into read_value_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadValueCase read_value_cases[] = {
    {{read_value_machine, 0},
     0,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     0,
     0},
    {{read_value_machine, 0},
     1,
     0,
     0,
     0,
     0,
     131u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     1,
     0,
     0},
    {{read_value_machine, 0},
     2,
     0,
     0,
     0,
     0,
     0u,
     0u,
     372047872u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     1,
     0,
     0},
    {{read_value_machine, 0},
     3,
     0,
     0,
     0,
     0,
     0u,
     0u,
     372047872u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     3,
     0,
     0},
    {{read_value_machine, 0},
     4,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     -89,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     -27,
     0,
     0},
    {{read_value_machine, 0},
     5,
     0,
     0,
     0,
     0,
     0u,
     175u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     1,
     0,
     0},
    {{read_value_machine, 0},
     6,
     0,
     0,
     0,
     0,
     0u,
     175u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     1,
     0,
     0},
    {{read_value_machine, 0},
     18,
     0,
     0,
     0,
     0,
     0u,
     175u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     1,
     0,
     0},
    {{read_value_machine, 0},
     19,
     0,
     0,
     0,
     0,
     0u,
     175u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     1,
     0,
     0},
    {{read_value_machine, 0},
     20,
     0,
     0,
     0,
     0,
     131u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     1,
     0,
     0},
    {{read_value_machine, 0},
     21,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     0,
     0},
    {{read_value_machine, 0},
     22,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     0,
     0},
    {{read_value_machine, 0},
     23,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     0,
     0},
    {{read_value_machine, 0},
     26,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     0,
     0},
    {{read_value_machine, 0},
     31,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     0,
     0},
    {{read_value_machine, 0},
     35,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     0,
     0},
    {{read_value_machine, 0},
     36,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     0,
     0},
    {{read_value_machine, 0},
     37,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     0,
     0},
    {{read_value_machine, 0},
     38,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     0,
     0},
    {{read_value_machine, 0},
     39,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     0,
     0},
    {{read_value_machine, 0},
     47,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     0,
     0},
    {{read_value_machine, 0},
     99,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     0,
     0},
    {{read_value_machine, 0},
     1,
     0,
     0,
     0,
     0,
     128u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     0,
     0},
    {{read_value_machine, 0},
     2,
     0,
     0,
     0,
     0,
     0u,
     0u,
     4294311936u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     2,
     0,
     0},
    {{read_value_machine, 0},
     3,
     0,
     0,
     0,
     0,
     0u,
     0u,
     4294311936u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     1,
     0,
     0},
    {{read_value_machine, 0},
     4,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     257,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     78,
     0,
     0},
    {{read_value_machine, 0},
     5,
     0,
     0,
     0,
     0,
     0u,
     240u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     0,
     0},
    {{read_value_machine, 0},
     6,
     0,
     0,
     0,
     0,
     0u,
     240u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     0,
     0},
    {{read_value_machine, 0},
     18,
     0,
     0,
     0,
     0,
     0u,
     240u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     0,
     0},
    {{read_value_machine, 0},
     19,
     0,
     0,
     0,
     0,
     0u,
     240u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     0,
     0},
    {{read_value_machine, 0},
     20,
     0,
     0,
     0,
     0,
     128u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     0,
     0},
    {{read_value_machine, 0},
     7,
     5,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     1164413355,
     1234567,
     -65537,
     {read_value_world, 0},
     1164378110,
     0,
     1},
    {{read_value_machine, 0},
     8,
     5,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     1164413355,
     1234567,
     -65537,
     {read_value_world, 0},
     1234567,
     1,
     1},
    {{read_value_machine, 0},
     9,
     305397761,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     305419896,
     -7654321,
     -123456,
     16777216u,
     0,
     0,
     0,
     {read_value_world, 0},
     305397758,
     2,
     0},
    {{read_value_machine, 0},
     10,
     305397761,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     305419896,
     -7654321,
     -123456,
     16777216u,
     0,
     0,
     0,
     {read_value_world, 0},
     -7654321,
     2,
     0},
    {{read_value_machine, 0},
     11,
     305397761,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     305419896,
     -7654321,
     -123456,
     16777216u,
     0,
     0,
     0,
     {read_value_world, 0},
     1193046,
     2,
     0},
    {{read_value_machine, 0},
     9,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     305419896,
     -7654321,
     -123456,
     16777216u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     2,
     0},
    {{read_value_machine, 0},
     9,
     2,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     305419896,
     -7654321,
     -123456,
     16777216u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     2,
     0},
    {{read_value_machine, 0},
     10,
     1,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     305419896,
     -7654321,
     -123456,
     268435456u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     2,
     0},
    {{read_value_machine, 0},
     11,
     1,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     305419896,
     -7654321,
     -123456,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     2,
     0},
    {{read_value_machine, 0},
     12,
     196604,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     62004u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     8192,
     2,
     1},
    {{read_value_machine, 0},
     13,
     196604,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     327680,
     3,
     0},
    {{read_value_machine, 0},
     13,
     65534,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     146542,
     3,
     0},
    {{read_value_machine, 0},
     14,
     1234,
     -4321,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     4660,
     3,
     1},
    {{read_value_machine, 0},
     15,
     -5000,
     10001,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     11181,
     4,
     0},
    {{read_value_machine, 0},
     15,
     2147483647,
     2147483647,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     -1257966798,
     4,
     0},
    {{read_value_machine, 0},
     16,
     196604,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     -1507328,
     4,
     1},
    {{read_value_machine, 0},
     17,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     0,
     5,
     0},
    {{read_value_machine, 0},
     17,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x3f000000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     50,
     5,
     0},
    {{read_value_machine, 0},
     17,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x3f800000u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     100,
     5,
     0},
    {{read_value_machine, 0},
     17,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x38d1b717u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     1,
     5,
     0},
    {{read_value_machine, 0},
     17,
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x3f7d70a4u,
     327u,
     1193046,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     {read_value_world, 0},
     99,
     5,
     0},
};

enum ReadValueCalled : uint8_t {
    read_value_calls_piece,
    read_value_calls_heading,
    read_value_calls_ground
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadValueCall {
    ReadValueCalled called{};
    uint8_t argument_count{};
    ReadValueRef arguments[3]{};
    ReadValueRef result{};
};

inline constexpr ReadValueCall read_value_calls[] = {
    {read_value_calls_piece, 3, {{-2, 0}, {read_value_unit, 0}, {-1, 5}}, {read_value_point, 0}},
    {read_value_calls_piece, 3, {{-2, 0}, {read_value_unit, 0}, {-1, 5}}, {read_value_point, 0}},
    {read_value_calls_heading, 2, {{-1, 196608}, {-1, 4294705152}}, {-1, 4660}},
    {read_value_calls_heading, 2, {{-1, 1234}, {-1, 4294962975}}, {-1, 4660}},
    {read_value_calls_ground, 1, {{-2, 0}}, {-1, 4294967273}},
};
// End of reference cases wvyqwmgzqy.

struct World {
    KingdomsUnit units[3]{};
    KingdomsUnitDef definitions[2]{};
};

/// Checks the kind and order of each GET service call before supplying its result.
struct ReadServices {
    const ReadValueCase& row;
    World& world;
    const values::ValueWorld& services;
    static inline ReadServices* active{};
    uint32_t count{};

    const ReadValueCall* next(ReadValueCalled kind) {
        OA_CHECK(count < row.call_count);
        if (count >= row.call_count)
            return nullptr;
        const auto& call = read_value_calls[row.first_call + count++];
        OA_CHECK(call.called == kind);
        return &call;
    }

    static script::calls::WorldVec
    piece(const KingdomsUnit& unit, const calls::PieceTable& table, int32_t index) noexcept {
        auto& service = *active;
        OA_CHECK(&table == &service.services.table);
        OA_CHECK(&unit == &service.world.units[0]);
        if (const auto* call = service.next(read_value_calls_piece)) {
            OA_CHECK(call->argument_count == 3);
            OA_CHECK(call->arguments[0].buffer == -2);
            OA_CHECK(call->arguments[1].buffer == read_value_unit);
            OA_CHECK(call->arguments[2].offset == static_cast<uint32_t>(index));
            OA_CHECK(call->result.buffer == read_value_point);
        }
        return {service.row.point_x, service.row.point_y, service.row.point_z};
    }

    static uint16_t heading(int32_t x, int32_t z) noexcept {
        auto& service = *active;
        const auto* call = service.next(read_value_calls_heading);
        if (!call)
            return 0;
        OA_CHECK(call->argument_count == 2);
        OA_CHECK(call->arguments[0].offset == static_cast<uint32_t>(x));
        OA_CHECK(call->arguments[1].offset == static_cast<uint32_t>(z));
        return static_cast<uint16_t>(call->result.offset);
    }

    static int32_t
    ground(const KingdomsGame& game, std::span<const map::MapPlot>, const map::CellPoint& point) {
        auto& service = *active;
        OA_CHECK(&game == service.services.grid.game);
        const auto* call = service.next(read_value_calls_ground);
        if (!call)
            return 0;
        OA_CHECK(call->argument_count == 1);
        OA_CHECK(call->arguments[0].buffer == -2);
        OA_CHECK(point.x == 196608);
        OA_CHECK(point.z == -262144);
        return static_cast<int32_t>(call->result.offset);
    }
};

/// Checks all twenty common selectors and the unused selector ranges.
void check_reads() {
    for (const auto& row : read_value_cases) {
        World world{};
        auto& unit = world.units[0];
        unit.activity = row.unit_activity;
        unit.flags = row.unit_flags;
        unit.script_bits = row.unit_bits;
        unit.heading = row.unit_heading;
        unit.health = row.unit_health;
        unit.build_remaining = std::bit_cast<float>(row.unit_remaining);
        world.definitions[1].max_damage = row.definition_maximum;
        world.definitions[1].extent_or_model = row.definition_height;
        unit.def = 1;
        auto& target = world.units[1];
        target.def = 1;
        // A live record beyond the inclusive end must never supply a position.
        world.units[2].flags = 0x01000000;
        world.units[2].pos_x = 65536;
        target.pos_x = row.units_x;
        target.pos_y = row.units_y;
        target.pos_z = row.units_z;
        target.flags = row.units_flags;
        const auto before = world;
        KingdomsGame game{};
        values::ValueWorld services{};
        services.grid = {
            .game = &game,
            .units = world.units,
            .units_end = world.units + 1,
            .definitions = world.definitions,
            .definition_count = 2
        };
        ReadServices calls{row, world, services};
        ReadServices::active = &calls;
        services.piece_world = ReadServices::piece;
        services.direction = ReadServices::heading;
        services.ground = ReadServices::ground;
        const auto result =
            values::cob_query_unit_value(services, unit, row.selector, row.first, row.second);
        ReadServices::active = nullptr;
        OA_CHECK(result == row.result);
        OA_CHECK(calls.count == row.call_count);
        OA_CHECK(std::memcmp(&before, &world, sizeof world) == 0);
    }
}

// Reference cases, generated: set jwgvwmwvgx, 18 cases. Do not edit by hand.
enum WriteValueBuffer : int8_t { write_value_machine, write_value_table, write_value_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteValueRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WriteValueCase {
    WriteValueRef self{};
    int32_t selector{};
    int32_t value{};
    uint8_t unit_bits{};
    uint32_t unit_dirty{};
    uint32_t unit_flags{};
    uint16_t unit_first{};
    uint16_t unit_second{};
    uint16_t unit_third{};
    /// Index into write_value_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into write_value_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WriteValueCase write_value_cases[] = {
    {{write_value_machine, 0},
     1,
     1,
     159u,
     2147549216u,
     16909060u,
     44027u,
     47618u,
     52481u,
     0,
     1,
     0,
     1},
    {{write_value_machine, 0},
     1,
     0,
     159u,
     2147549216u,
     16909060u,
     44027u,
     47618u,
     52481u,
     1,
     1,
     1,
     1},
    {{write_value_machine, 0},
     20,
     1,
     159u,
     2147549216u,
     16909060u,
     44027u,
     47618u,
     52481u,
     2,
     1,
     2,
     1},
    {{write_value_machine, 0},
     20,
     0,
     159u,
     2147549216u,
     16909060u,
     44027u,
     47618u,
     52481u,
     3,
     1,
     3,
     1},
    {{write_value_machine, 0},
     5,
     1,
     159u,
     2147549216u,
     16909060u,
     44027u,
     47618u,
     52481u,
     4,
     1,
     4,
     0},
    {{write_value_machine, 0},
     5,
     2,
     159u,
     2147549216u,
     16909060u,
     44027u,
     47618u,
     52481u,
     5,
     2,
     4,
     0},
    {{write_value_machine, 0},
     5,
     3,
     254u,
     2147549216u,
     16909060u,
     44027u,
     47618u,
     52481u,
     7,
     2,
     4,
     0},
    {{write_value_machine, 0},
     6,
     2,
     159u,
     2147549216u,
     16909060u,
     44027u,
     47618u,
     52481u,
     9,
     2,
     4,
     0},
    {{write_value_machine, 0},
     6,
     3,
     129u,
     2147549216u,
     16909060u,
     44027u,
     47618u,
     52481u,
     11,
     2,
     4,
     0},
    {{write_value_machine, 0},
     18,
     2,
     159u,
     2147549216u,
     16909060u,
     44027u,
     47618u,
     52481u,
     13,
     1,
     4,
     1},
    {{write_value_machine, 0},
     18,
     -1,
     159u,
     2147549216u,
     16909060u,
     44027u,
     47618u,
     52481u,
     14,
     1,
     5,
     1},
    {{write_value_machine, 0},
     19,
     0,
     159u,
     2147549216u,
     16909060u,
     44027u,
     47618u,
     52481u,
     15,
     2,
     6,
     0},
    {{write_value_machine, 0},
     19,
     1,
     240u,
     2147549216u,
     16909060u,
     44027u,
     47618u,
     52481u,
     17,
     2,
     6,
     0},
    {{write_value_machine, 0},
     0,
     1,
     159u,
     2147549216u,
     16909060u,
     44027u,
     47618u,
     52481u,
     19,
     1,
     6,
     0},
    {{write_value_machine, 0},
     4,
     1,
     159u,
     2147549216u,
     16909060u,
     44027u,
     47618u,
     52481u,
     20,
     1,
     6,
     0},
    {{write_value_machine, 0},
     46,
     7,
     159u,
     2147549216u,
     16909060u,
     44027u,
     47618u,
     52481u,
     21,
     1,
     6,
     0},
    {{write_value_machine, 0},
     47,
     5,
     159u,
     2147549216u,
     16909060u,
     44027u,
     47618u,
     52481u,
     22,
     1,
     6,
     0},
    {{write_value_machine, 0}, 99, 1, 0u, 65540u, 16909060u, 44027u, 47618u, 52481u, 23, 0, 6, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WriteValueChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WriteValueChange write_value_changes[] = {
    {write_value_unit, 208, 0x24}, {write_value_unit, 208, 0x24}, {write_value_unit, 208, 0x24},
    {write_value_unit, 208, 0x24}, {write_value_unit, 208, 0x24}, {write_value_unit, 208, 0x24},
    {write_value_unit, 303, 0x9e}, {write_value_unit, 208, 0x24}, {write_value_unit, 303, 0xff},
    {write_value_unit, 208, 0x24}, {write_value_unit, 303, 0x9d}, {write_value_unit, 208, 0x24},
    {write_value_unit, 303, 0x83}, {write_value_unit, 208, 0x24}, {write_value_unit, 208, 0x24},
    {write_value_unit, 208, 0x24}, {write_value_unit, 303, 0x97}, {write_value_unit, 208, 0x24},
    {write_value_unit, 303, 0xf8}, {write_value_unit, 208, 0x24}, {write_value_unit, 208, 0x24},
    {write_value_unit, 208, 0x24}, {write_value_unit, 208, 0x24},
};

enum WriteValueCalled : uint8_t { write_value_calls_activity, write_value_calls_yard };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WriteValueCall {
    WriteValueCalled called{};
    uint8_t argument_count{};
    WriteValueRef arguments[3]{};
    WriteValueRef result{};
};

inline constexpr WriteValueCall write_value_calls[] = {
    {write_value_calls_activity, 3, {{write_value_unit, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {write_value_calls_activity, 3, {{write_value_unit, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {write_value_calls_activity, 3, {{write_value_unit, 0}, {-1, 2}, {-1, 1}}, {-1, 0}},
    {write_value_calls_activity, 3, {{write_value_unit, 0}, {-1, 2}, {-1, 0}}, {-1, 0}},
    {write_value_calls_yard, 2, {{write_value_unit, 0}, {-1, 2}}, {-1, 0}},
    {write_value_calls_yard, 2, {{write_value_unit, 0}, {-1, 4294967295}}, {-1, 0}},
};
// End of reference cases jwgvwmwvgx.

/// Builds the complete expected record so that unrelated writes also fail the check.
template <class Record, class Change, size_t N, class Case>
Record changed(Record before, const Change (&changes)[N], const Case& row, int8_t buffer) {
    auto bytes = std::as_writable_bytes(std::span{&before, 1});
    for (const auto& change : std::span{changes}.subspan(row.first_change, row.change_count)) {
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < bytes.size());
            if (change.offset < bytes.size())
                bytes[change.offset] = static_cast<std::byte>(change.value);
        }
    }
    return before;
}

/// Sets up a unit with different flags in all three slots.
KingdomsUnit writing_unit(const auto& row) {
    KingdomsUnit unit{};
    unit.script_bits = row.unit_bits;
    unit.dirty_bits = row.unit_dirty;
    unit.flags = row.unit_flags;
    unit.weapons[0].flags = row.unit_first;
    unit.weapons[1].flags = row.unit_second;
    unit.weapons[2].flags = row.unit_third;
    unit.script_machine = 1;
    return unit;
}

/// Checks activity calls and the raw yard request before SET marks its owner.
/// A blocked yard leaves only the change bit for these cases.
void check_writes() {
    for (const auto& row : write_value_cases) {
        values::ValueWorld world{};
        auto unit = writing_unit(row);
        const auto expected = changed(unit, write_value_changes, row, write_value_unit);
        uint32_t count = 0;
        auto observe =
            [&](WriteValueCalled kind, const KingdomsUnit& owner, uint32_t value, uint32_t mask) {
                OA_CHECK(&owner == &unit);
                OA_CHECK(owner.dirty_bits == row.unit_dirty);
                OA_CHECK(count < row.call_count);
                if (count >= row.call_count)
                    return;
                const auto& call = write_value_calls[row.first_call + count++];
                OA_CHECK(call.called == kind);
                OA_CHECK(call.arguments[0].buffer == write_value_unit);
                if (kind == write_value_calls_activity) {
                    OA_CHECK(call.argument_count == 3);
                    OA_CHECK(call.arguments[1].offset == mask);
                    OA_CHECK(call.arguments[2].offset == value);
                } else {
                    OA_CHECK(call.argument_count == 2);
                    OA_CHECK(call.arguments[1].offset == value);
                }
            };
        world.orders.context = &observe;
        world.activity = [](KingdomsUnit& owner,
                            uint32_t mask,
                            uint32_t enabled,
                            const orders::IssueOrderHooks& hooks) {
            (*static_cast<decltype(observe)*>(hooks.context))(
                write_value_calls_activity, owner, enabled, mask
            );
        };
        world.footprint.context = &observe;
        world.clear = [](const KingdomsUnit& owner,
                         int32_t request,
                         const map::MapWorld&,
                         const map::FootprintHooks& hooks) {
            (*static_cast<decltype(observe)*>(hooks.context))(
                write_value_calls_yard, owner, static_cast<uint32_t>(request), 0
            );
            return 0;
        };
        values::cob_set_unit_value(world, unit, row.selector, row.value);
        OA_CHECK(count == row.call_count);
        OA_CHECK(std::memcmp(&unit, &expected, sizeof unit) == 0);
    }
}

// Reference cases, generated: set mrkqqsmqgv, 38 cases. Do not edit by hand.
enum ReadExtraBuffer : int8_t {
    read_extra_machine,
    read_extra_table,
    read_extra_unit,
    read_extra_definition,
    read_extra_world,
    read_extra_units,
    read_extra_point,
    read_extra_motion,
    read_extra_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadExtraRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadExtraCase {
    ReadExtraRef self{};
    int32_t selector{};
    int32_t first{};
    int32_t second{};
    int32_t third{};
    int32_t fourth{};
    uint8_t unit_activity{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    uint16_t unit_heading{};
    int16_t unit_health{};
    /// Bit pattern.
    uint32_t unit_remaining{};
    ReadExtraRef unit_motion{};
    uint32_t definition_maximum{};
    int32_t definition_height{};
    int32_t world_wind{};
    uint16_t world_direction{};
    int32_t units_x{};
    int32_t units_y{};
    int32_t units_z{};
    uint32_t units_flags{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    uint16_t motion_flags{};
    ReadExtraRef game{};
    int32_t result{};
    /// Index into read_extra_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadExtraCase read_extra_cases[] = {
    {{read_extra_machine, 0},
     24,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     62004u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     -61983,
     0,
     0},
    {{read_extra_machine, 0},
     25,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     -19744,
     0,
     0},
    {{read_extra_machine, 0},
     27,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     62004u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     62004,
     0,
     0},
    {{read_extra_machine, 0},
     28,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     1,
     0,
     0},
    {{read_extra_machine, 0},
     29,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     95,
     0,
     1},
    {{read_extra_machine, 0},
     30,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     -52,
     1,
     1},
    {{read_extra_machine, 0},
     32,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     4,
     2,
     1},
    {{read_extra_machine, 0},
     33,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     63,
     3,
     1},
    {{read_extra_machine, 0},
     34,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     1,
     4,
     0},
    {{read_extra_machine, 0},
     40,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     43981,
     4,
     1},
    {{read_extra_machine, 0},
     41,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     43981,
     5,
     1},
    {{read_extra_machine, 0},
     42,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     43981,
     6,
     1},
    {{read_extra_machine, 0},
     43,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     -123456,
     7,
     1},
    {{read_extra_machine, 0},
     44,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     -123456,
     8,
     1},
    {{read_extra_machine, 0},
     45,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     -123456,
     9,
     1},
    {{read_extra_machine, 0},
     46,
     7,
     0,
     0,
     0,
     0u,
     0u,
     372047872u,
     0u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     2,
     10,
     0},
    {{read_extra_machine, 0},
     28,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     {-1, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     0u,
     {read_extra_world, 0},
     0,
     10,
     0},
    {{read_extra_machine, 0},
     29,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     {-1, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     0u,
     {read_extra_world, 0},
     0,
     10,
     0},
    {{read_extra_machine, 0},
     30,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     {-1, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     0u,
     {read_extra_world, 0},
     0,
     10,
     0},
    {{read_extra_machine, 0},
     33,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     {-1, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     0u,
     {read_extra_world, 0},
     0,
     10,
     0},
    {{read_extra_machine, 0},
     34,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     {-1, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     0u,
     {read_extra_world, 0},
     0,
     10,
     0},
    {{read_extra_machine, 0},
     28,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     62004u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     2048u,
     {read_extra_world, 0},
     0,
     10,
     0},
    {{read_extra_machine, 0},
     34,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     62004u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     2048u,
     {read_extra_world, 0},
     1,
     10,
     0},
    {{read_extra_machine, 0},
     28,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     62004u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     4096u,
     {read_extra_world, 0},
     1,
     10,
     0},
    {{read_extra_machine, 0},
     34,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     62004u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     4096u,
     {read_extra_world, 0},
     0,
     10,
     0},
    {{read_extra_machine, 0},
     28,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     62004u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     59391u,
     {read_extra_world, 0},
     0,
     10,
     0},
    {{read_extra_machine, 0},
     34,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     62004u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     59391u,
     {read_extra_world, 0},
     0,
     10,
     0},
    {{read_extra_machine, 0},
     24,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     1u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     65534u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     65533,
     10,
     0},
    {{read_extra_machine, 0},
     25,
     7,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     2059198192,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     -1412567296,
     10,
     0},
    {{read_extra_machine, 0},
     46,
     7,
     0,
     0,
     0,
     0u,
     0u,
     4291821567u,
     0u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     0,
     10,
     0},
    {{read_extra_machine, 0},
     46,
     7,
     0,
     0,
     0,
     0u,
     0u,
     1048576u,
     0u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     1,
     10,
     0},
    {{read_extra_machine, 0},
     46,
     7,
     0,
     0,
     0,
     0u,
     0u,
     3145728u,
     0u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     3,
     10,
     0},
    {{read_extra_machine, 0},
     40,
     2,
     5,
     0,
     0,
     0u,
     0u,
     0u,
     62004u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     43981,
     10,
     1},
    {{read_extra_machine, 0},
     41,
     2,
     5,
     0,
     0,
     0u,
     0u,
     0u,
     62004u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     43981,
     11,
     1},
    {{read_extra_machine, 0},
     42,
     2,
     5,
     0,
     0,
     0u,
     0u,
     0u,
     62004u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     43981,
     12,
     1},
    {{read_extra_machine, 0},
     43,
     2,
     5,
     0,
     0,
     0u,
     0u,
     0u,
     62004u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     -123456,
     13,
     1},
    {{read_extra_machine, 0},
     44,
     2,
     5,
     0,
     0,
     0u,
     0u,
     0u,
     62004u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     -123456,
     14,
     1},
    {{read_extra_machine, 0},
     45,
     2,
     5,
     0,
     0,
     0u,
     0u,
     0u,
     62004u,
     0,
     0x00000000u,
     {read_extra_motion, 0},
     327u,
     1193046,
     -1234,
     21u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     6144u,
     {read_extra_world, 0},
     -123456,
     15,
     1},
};

enum ReadExtraCalled : uint8_t {
    read_extra_calls_speed,
    read_extra_calls_signed_speed,
    read_extra_calls_turn,
    read_extra_calls_level,
    read_extra_calls_position,
    read_extra_calls_angle
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadExtraCall {
    ReadExtraCalled called{};
    uint8_t argument_count{};
    ReadExtraRef arguments[3]{};
    ReadExtraRef result{};
};

inline constexpr ReadExtraCall read_extra_calls[] = {
    {read_extra_calls_speed, 2, {{read_extra_motion, 0}, {read_extra_unit, 0}}, {-1, 95}},
    {read_extra_calls_signed_speed,
     2,
     {{read_extra_motion, 0}, {read_extra_unit, 0}},
     {-1, 4294967244}},
    {read_extra_calls_level, 1, {{read_extra_unit, 0}}, {-1, 4}},
    {read_extra_calls_turn, 2, {{read_extra_motion, 0}, {read_extra_unit, 0}}, {-1, 63}},
    {read_extra_calls_angle, 3, {{read_extra_machine, 0}, {-1, 7}, {-1, 0}}, {-1, 43981}},
    {read_extra_calls_angle, 3, {{read_extra_machine, 0}, {-1, 7}, {-1, 1}}, {-1, 43981}},
    {read_extra_calls_angle, 3, {{read_extra_machine, 0}, {-1, 7}, {-1, 2}}, {-1, 43981}},
    {read_extra_calls_position, 3, {{read_extra_machine, 0}, {-1, 7}, {-1, 0}}, {-1, 4294843840}},
    {read_extra_calls_position, 3, {{read_extra_machine, 0}, {-1, 7}, {-1, 1}}, {-1, 4294843840}},
    {read_extra_calls_position, 3, {{read_extra_machine, 0}, {-1, 7}, {-1, 2}}, {-1, 4294843840}},
    {read_extra_calls_angle, 3, {{read_extra_machine, 0}, {-1, 2}, {-1, 0}}, {-1, 43981}},
    {read_extra_calls_angle, 3, {{read_extra_machine, 0}, {-1, 2}, {-1, 1}}, {-1, 43981}},
    {read_extra_calls_angle, 3, {{read_extra_machine, 0}, {-1, 2}, {-1, 2}}, {-1, 43981}},
    {read_extra_calls_position, 3, {{read_extra_machine, 0}, {-1, 2}, {-1, 0}}, {-1, 4294843840}},
    {read_extra_calls_position, 3, {{read_extra_machine, 0}, {-1, 2}, {-1, 1}}, {-1, 4294843840}},
    {read_extra_calls_position, 3, {{read_extra_machine, 0}, {-1, 2}, {-1, 2}}, {-1, 4294843840}},
};
// End of reference cases mrkqqsmqgv.

// Reference cases, generated: set tvgnwsynvq, 10 cases. Do not edit by hand.
enum WriteExtraBuffer : int8_t { write_extra_machine, write_extra_table, write_extra_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteExtraRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WriteExtraCase {
    WriteExtraRef self{};
    int32_t selector{};
    int32_t value{};
    uint8_t unit_bits{};
    uint32_t unit_dirty{};
    uint32_t unit_flags{};
    uint16_t unit_first{};
    uint16_t unit_second{};
    uint16_t unit_third{};
    /// Index into write_extra_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr WriteExtraCase write_extra_cases[] = {
    {{write_extra_machine, 0}, 21, 0, 159u, 2147549216u, 16909060u, 44027u, 47618u, 52481u, 0, 2},
    {{write_extra_machine, 0}, 22, 1, 159u, 2147549216u, 16909060u, 44027u, 47618u, 52481u, 2, 2},
    {{write_extra_machine, 0}, 23, 2, 159u, 2147549216u, 16909060u, 44027u, 47618u, 52481u, 4, 2},
    {{write_extra_machine, 0}, 26, 0, 159u, 2147549216u, 16909060u, 44027u, 47618u, 52481u, 6, 2},
    {{write_extra_machine, 0}, 31, 0, 159u, 2147549216u, 16909060u, 44027u, 47618u, 52481u, 8, 6},
    {{write_extra_machine, 0}, 21, 1, 159u, 4u, 16909060u, 65287u, 65535u, 16385u, 14, 1},
    {{write_extra_machine, 0}, 22, 2, 159u, 4u, 16909060u, 65287u, 65535u, 16385u, 15, 1},
    {{write_extra_machine, 0}, 23, 0, 159u, 4u, 16909060u, 65287u, 65535u, 16385u, 16, 1},
    {{write_extra_machine, 0},
     26,
     0,
     159u,
     2147549216u,
     4294967295u,
     44027u,
     47618u,
     52481u,
     17,
     1},
    {{write_extra_machine, 0}, 23, 2, 159u, 2147549216u, 16909060u, 44027u, 47618u, 27136u, 18, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WriteExtraChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WriteExtraChange write_extra_changes[] = {
    {write_extra_unit, 38, 0x03},  {write_extra_unit, 208, 0x24}, {write_extra_unit, 66, 0x0a},
    {write_extra_unit, 208, 0x24}, {write_extra_unit, 94, 0x11},  {write_extra_unit, 208, 0x24},
    {write_extra_unit, 208, 0x24}, {write_extra_unit, 307, 0x21}, {write_extra_table, 17, 0x01},
    {write_extra_table, 18, 0x01}, {write_extra_table, 19, 0x01}, {write_extra_table, 26, 0x80},
    {write_extra_table, 27, 0x3f}, {write_extra_unit, 208, 0x24}, {write_extra_unit, 66, 0x07},
    {write_extra_unit, 94, 0x09},  {write_extra_unit, 38, 0x17},  {write_extra_unit, 208, 0x24},
    {write_extra_unit, 94, 0x10},  {write_extra_unit, 208, 0x24},
};
// End of reference cases tvgnwsynvq.

// Reference cases, generated: set zkkwgrszhg, 6 cases. Do not edit by hand.
enum YardBuffer : int8_t { yard_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct YardRef {
    int8_t buffer{};
    int64_t offset{};
};

struct YardCase {
    YardRef owner{};
    int32_t value{};
    uint32_t unit_cell{};
    uint32_t unit_extent{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    /// Index into yard_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into yard_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr YardCase yard_cases[] = {
    {{yard_unit, 0}, 1, 196610u, 131073u, 145u, 50331713u, 0, 0, 0, 1},
    {{yard_unit, 0}, 1, 196610u, 131073u, 145u, 50331713u, 0, 2, 1, 3},
    {{yard_unit, 0}, 0, 196610u, 131073u, 149u, 50331713u, 2, 2, 4, 3},
    {{yard_unit, 0}, 2, 196610u, 131073u, 149u, 50331713u, 4, 2, 7, 3},
    {{yard_unit, 0}, 3, 196610u, 131073u, 149u, 50331713u, 6, 1, 10, 3},
    {{yard_unit, 0}, 2, 131073u, 196613u, 255u, 32769u, 7, 2, 13, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct YardChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr YardChange yard_changes[] = {
    {yard_unit, 303, 0x95},
    {yard_unit, 306, 0x80},
    {yard_unit, 303, 0x91},
    {yard_unit, 306, 0x80},
    {yard_unit, 303, 0x91},
    {yard_unit, 306, 0x80},
    {yard_unit, 306, 0x80},
    {yard_unit, 303, 0xfb},
    {yard_unit, 306, 0x80},
};

enum YardCalled : uint8_t { yard_calls_clear, yard_calls_stamp, yard_calls_refresh };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct YardCall {
    YardCalled called{};
    uint8_t argument_count{};
    YardRef arguments[2]{};
    YardRef result{};
};

inline constexpr YardCall yard_calls[] = {
    {yard_calls_clear, 2, {{yard_unit, 0}, {-1, 1}}, {-1, 0}},
    {yard_calls_clear, 2, {{yard_unit, 0}, {-1, 1}}, {-1, 1}},
    {yard_calls_stamp, 1, {{yard_unit, 0}}, {-1, 0}},
    {yard_calls_refresh, 2, {{-1, 196610}, {-1, 131073}}, {-1, 0}},
    {yard_calls_clear, 2, {{yard_unit, 0}, {-1, 0}}, {-1, 1}},
    {yard_calls_stamp, 1, {{yard_unit, 0}}, {-1, 0}},
    {yard_calls_refresh, 2, {{-1, 196610}, {-1, 131073}}, {-1, 0}},
    {yard_calls_clear, 2, {{yard_unit, 0}, {-1, 2}}, {-1, 1}},
    {yard_calls_stamp, 1, {{yard_unit, 0}}, {-1, 0}},
    {yard_calls_refresh, 2, {{-1, 196610}, {-1, 131073}}, {-1, 0}},
    {yard_calls_clear, 2, {{yard_unit, 0}, {-1, 3}}, {-1, 1}},
    {yard_calls_stamp, 1, {{yard_unit, 0}}, {-1, 0}},
    {yard_calls_refresh, 2, {{-1, 196610}, {-1, 131073}}, {-1, 0}},
    {yard_calls_clear, 2, {{yard_unit, 0}, {-1, 2}}, {-1, 1}},
    {yard_calls_stamp, 1, {{yard_unit, 0}}, {-1, 0}},
    {yard_calls_refresh, 2, {{-1, 131073}, {-1, 196613}}, {-1, 0}},
};
// End of reference cases zkkwgrszhg.

// Reference cases, generated: set znvzgwxgtr, 6 cases. Do not edit by hand.
enum YardSetBuffer : int8_t { yard_set_machine, yard_set_table, yard_set_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct YardSetRef {
    int8_t buffer{};
    int64_t offset{};
};

struct YardSetCase {
    YardSetRef self{};
    int32_t selector{};
    int32_t value{};
    uint32_t unit_cell{};
    uint32_t unit_extent{};
    uint8_t unit_bits{};
    uint32_t unit_flags{};
    uint32_t unit_dirty{};
    /// Index into yard_set_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into yard_set_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr YardSetCase yard_set_cases[] = {
    {{yard_set_machine, 0}, 18, 1, 196610u, 131073u, 145u, 50331713u, 0u, 0, 1, 0, 1},
    {{yard_set_machine, 0}, 18, 1, 196610u, 131073u, 145u, 50331713u, 0u, 1, 3, 1, 3},
    {{yard_set_machine, 0}, 18, 0, 196610u, 131073u, 149u, 50331713u, 0u, 4, 3, 4, 3},
    {{yard_set_machine, 0}, 18, 2, 196610u, 131073u, 149u, 50331713u, 0u, 7, 3, 7, 3},
    {{yard_set_machine, 0}, 18, 3, 196610u, 131073u, 149u, 50331713u, 0u, 10, 2, 10, 3},
    {{yard_set_machine, 0}, 18, 2, 131073u, 196613u, 255u, 32769u, 0u, 12, 3, 13, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct YardSetChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr YardSetChange yard_set_changes[] = {
    {yard_set_unit, 208, 0x04},
    {yard_set_unit, 208, 0x04},
    {yard_set_unit, 303, 0x95},
    {yard_set_unit, 306, 0x80},
    {yard_set_unit, 208, 0x04},
    {yard_set_unit, 303, 0x91},
    {yard_set_unit, 306, 0x80},
    {yard_set_unit, 208, 0x04},
    {yard_set_unit, 303, 0x91},
    {yard_set_unit, 306, 0x80},
    {yard_set_unit, 208, 0x04},
    {yard_set_unit, 306, 0x80},
    {yard_set_unit, 208, 0x04},
    {yard_set_unit, 303, 0xfb},
    {yard_set_unit, 306, 0x80},
};

enum YardSetCalled : uint8_t { yard_set_calls_clear, yard_set_calls_stamp, yard_set_calls_refresh };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct YardSetCall {
    YardSetCalled called{};
    uint8_t argument_count{};
    YardSetRef arguments[2]{};
    YardSetRef result{};
};

inline constexpr YardSetCall yard_set_calls[] = {
    {yard_set_calls_clear, 2, {{yard_set_unit, 0}, {-1, 1}}, {-1, 0}},
    {yard_set_calls_clear, 2, {{yard_set_unit, 0}, {-1, 1}}, {-1, 1}},
    {yard_set_calls_stamp, 1, {{yard_set_unit, 0}}, {-1, 0}},
    {yard_set_calls_refresh, 2, {{-1, 196610}, {-1, 131073}}, {-1, 0}},
    {yard_set_calls_clear, 2, {{yard_set_unit, 0}, {-1, 0}}, {-1, 1}},
    {yard_set_calls_stamp, 1, {{yard_set_unit, 0}}, {-1, 0}},
    {yard_set_calls_refresh, 2, {{-1, 196610}, {-1, 131073}}, {-1, 0}},
    {yard_set_calls_clear, 2, {{yard_set_unit, 0}, {-1, 2}}, {-1, 1}},
    {yard_set_calls_stamp, 1, {{yard_set_unit, 0}}, {-1, 0}},
    {yard_set_calls_refresh, 2, {{-1, 196610}, {-1, 131073}}, {-1, 0}},
    {yard_set_calls_clear, 2, {{yard_set_unit, 0}, {-1, 3}}, {-1, 1}},
    {yard_set_calls_stamp, 1, {{yard_set_unit, 0}}, {-1, 0}},
    {yard_set_calls_refresh, 2, {{-1, 196610}, {-1, 131073}}, {-1, 0}},
    {yard_set_calls_clear, 2, {{yard_set_unit, 0}, {-1, 2}}, {-1, 1}},
    {yard_set_calls_stamp, 1, {{yard_set_unit, 0}}, {-1, 0}},
    {yard_set_calls_refresh, 2, {{-1, 131073}, {-1, 196613}}, {-1, 0}},
};
// End of reference cases znvzgwxgtr.

/// Logs each call at the map boundary. Clearance uses actual occupied plots.
/// Stamping stops at its entry so the footprint flag is still visible.
struct YardRun {
    KingdomsUnit& unit;
    const KingdomsUnit& stamped;
    std::span<const YardCall> calls;
    std::span<const YardSetCall> outer;
    size_t count{};

    const YardCall* next(YardCalled kind, YardSetCalled service, uint8_t arguments) {
        OA_CHECK(count < calls.size() && count < outer.size());
        if (count >= calls.size() || count >= outer.size())
            return nullptr;
        const auto& request = outer[count];
        const auto& call = calls[count++];
        OA_CHECK(call.called == kind && request.called == service);
        OA_CHECK(call.argument_count == arguments && request.argument_count == arguments);
        if (kind != yard_calls_refresh) {
            OA_CHECK(call.arguments[0].buffer == yard_unit);
            OA_CHECK(request.arguments[0].buffer == yard_set_unit);
            OA_CHECK(call.arguments[0].offset == 0 && request.arguments[0].offset == 0);
        }
        return &call;
    }

    static int32_t clear(
        const KingdomsUnit& owner,
        int32_t value,
        const map::MapWorld& grid,
        const map::FootprintHooks& hooks
    ) {
        auto& run = *static_cast<YardRun*>(hooks.context);
        OA_CHECK(&owner == &run.unit);
        const auto result = map::map_footprint_clear_of_units(owner, value, grid, hooks);
        if (const auto* call = run.next(yard_calls_clear, yard_set_calls_clear, 2)) {
            OA_CHECK(call->arguments[1].offset == static_cast<uint32_t>(value));
            OA_CHECK(call->result.offset == result);
            const auto& request = run.outer[run.count - 1];
            OA_CHECK(request.arguments[1].offset == static_cast<uint32_t>(value));
            OA_CHECK(request.result.offset == result);
        }
        return result;
    }

    static void stamp(KingdomsUnit& owner, const map::MapWorld&, const map::FootprintHooks& hooks) {
        auto& run = *static_cast<YardRun*>(hooks.context);
        OA_CHECK(&owner == &run.unit);
        OA_CHECK(std::memcmp(&owner, &run.stamped, sizeof owner) == 0);
        run.next(yard_calls_stamp, yard_set_calls_stamp, 1);
    }

    static void refresh(void* context, uint32_t origin, uint32_t extent) {
        auto& run = *static_cast<YardRun*>(context);
        if (const auto* call = run.next(yard_calls_refresh, yard_set_calls_refresh, 2)) {
            OA_CHECK(call->arguments[0].offset == origin);
            OA_CHECK(call->arguments[1].offset == extent);
            const auto& request = run.outer[run.count - 1];
            OA_CHECK(request.arguments[0].offset == origin);
            OA_CHECK(request.arguments[1].offset == extent);
        }
    }
};

void check_yard_service() {
    KingdomsGame game{};
    game.map_tiles_x = 8;
    game.map_tiles_y = 8;
    map::MapPlot plots[64]{};
    KingdomsUnit units[2]{};
    units[1].flags = 0x01000000;
    values::ValueWorld world{};
    world.grid = {.game = &game, .plots = plots, .units = units, .units_end = units + 1};
    OA_CHECK(world.clear == map::map_footprint_clear_of_units);
    OA_CHECK(world.stamp == map::map_stamp_footprint);
    world.clear = YardRun::clear;
    world.stamp = YardRun::stamp;
    world.footprint.refresh_window = YardRun::refresh;
    world.footprint.yard_bytes = [](void*, const KingdomsUnit&) -> const uint8_t* {
        static constexpr uint8_t yard[15] = {2, 4};
        return yard;
    };
    // Only the first attempt has another live unit in the yard.
    plots[26].ground_unit = 1;
    // Pair the yard service at stamp time with the complete SET at return.
    static_assert(std::size(yard_cases) == std::size(yard_set_cases));
    for (size_t i = 0; i < std::size(yard_cases); ++i) {
        const auto& row = yard_cases[i];
        const auto& request = yard_set_cases[i];
        OA_CHECK(request.value == row.value);
        OA_CHECK(request.unit_cell == row.unit_cell && request.unit_extent == row.unit_extent);
        OA_CHECK(request.unit_bits == row.unit_bits && request.unit_flags == row.unit_flags);
        auto& unit = units[0];
        unit.dirty_bits = request.unit_dirty;
        unit.script_bits = row.unit_bits;
        unit.flags = row.unit_flags;
        unit.cell[0] = static_cast<int16_t>(row.unit_cell);
        unit.cell[1] = static_cast<int16_t>(row.unit_cell >> 16);
        unit.footprint_x = static_cast<int16_t>(row.unit_extent);
        unit.footprint_z = static_cast<int16_t>(row.unit_extent >> 16);
        const auto stamped = changed(unit, yard_changes, row, yard_unit);
        const auto expected = changed(unit, yard_set_changes, request, yard_set_unit);
        YardRun run{
            unit,
            stamped,
            std::span{yard_calls}.subspan(row.first_call, row.call_count),
            std::span{yard_set_calls}.subspan(request.first_call, request.call_count)
        };
        world.footprint.context = &run;
        values::cob_set_unit_value(world, unit, request.selector, request.value);
        OA_CHECK(run.count == row.call_count);
        OA_CHECK(run.count == request.call_count);
        OA_CHECK(std::memcmp(&unit, &expected, sizeof unit) == 0);
        plots[26].ground_unit = 0;
    }
}

/// Each service supplies the recorded reply only after checking the observed
/// receiver, arguments and call order. The match functions have no context slot.
struct ExtraRun {
    const ReadExtraCase& row;
    const KingdomsUnit& unit;
    const values::ValueWorld& world;
    const movement::Motion& motion;
    uint32_t count{};
    static inline ExtraRun* active{};

    int32_t observe(ReadExtraCalled kind, std::initializer_list<ReadExtraRef> args) {
        OA_CHECK(count < row.call_count);
        if (count >= row.call_count)
            return 0;
        const auto& call = read_extra_calls[row.first_call + count++];
        OA_CHECK(call.called == kind);
        OA_CHECK(call.argument_count == args.size());
        size_t i = 0;
        for (const auto& arg : args) {
            OA_CHECK(call.arguments[i].buffer == arg.buffer);
            OA_CHECK(call.arguments[i].offset == arg.offset);
            ++i;
        }
        return static_cast<int32_t>(call.result.offset);
    }

    template <ReadExtraCalled Kind>
    static int32_t percent(
        const movement::Motion& state, const KingdomsUnit& owner, const movement::UnitLinks& links
    ) {
        OA_CHECK(&state == &active->motion);
        OA_CHECK(&owner == &active->unit);
        OA_CHECK(&links == &active->world.links);
        return active->observe(Kind, {{read_extra_motion, 0}, {read_extra_unit, 0}});
    }

    static int32_t level(void* context, const KingdomsUnit& owner) {
        OA_CHECK(context == active);
        OA_CHECK(&owner == &active->unit);
        return active->observe(read_extra_calls_level, {{read_extra_unit, 0}});
    }

    template <ReadExtraCalled Kind>
    static int32_t piece(const calls::PieceTable& table, uint32_t index, uint32_t axis) noexcept {
        OA_CHECK(&table == &active->world.table);
        return active->observe(Kind, {{read_extra_machine, 0}, {-1, index}, {-1, axis}});
    }
};

void check_extra_selectors() {
    values::ValueWorld world{};
    KingdomsGame game{};
    movement::Motion motion{};
    world.grid.game = &game;
    world.links.motion = &motion;
    OA_CHECK(world.speed == movement::sim_speed_percent);
    OA_CHECK(world.signed_speed == movement::sim_signed_speed_percent);
    OA_CHECK(world.turn == movement::sim_turn_rate_percent);
    OA_CHECK(world.angle == values::cob_read_script_short);
    OA_CHECK(world.position == values::cob_read_static_var);
    world.speed = ExtraRun::percent<read_extra_calls_speed>;
    world.signed_speed = ExtraRun::percent<read_extra_calls_signed_speed>;
    world.turn = ExtraRun::percent<read_extra_calls_turn>;
    world.veteran_level = ExtraRun::level;
    world.angle = ExtraRun::piece<read_extra_calls_angle>;
    world.position = ExtraRun::piece<read_extra_calls_position>;
    for (const auto& row : read_extra_cases) {
        KingdomsUnit unit{};
        unit.heading = row.unit_heading;
        unit.flags = row.unit_flags;
        unit.motion = row.unit_motion.buffer == read_extra_motion ? 1u : 0u;
        motion.flags = row.motion_flags;
        game.wind_speed = row.world_wind;
        game.wind_dir = static_cast<int16_t>(row.world_direction);
        const auto before = unit;
        ExtraRun run{row, unit, world, motion};
        ExtraRun::active = &run;
        world.health_context = &run;
        const auto result =
            values::cob_query_unit_value(world, unit, row.selector, row.first, row.second);
        ExtraRun::active = nullptr;
        OA_CHECK(result == row.result);
        OA_CHECK(run.count == row.call_count);
        OA_CHECK(std::memcmp(&unit, &before, sizeof unit) == 0);
    }
    for (const auto& row : write_extra_cases) {
        auto unit = writing_unit(row);
        calls::PieceMachine table{};
        world.machines = {&table, 1};
        const auto expected_unit = changed(unit, write_extra_changes, row, write_extra_unit);
        const auto expected_table = changed(table, write_extra_changes, row, write_extra_table);
        values::cob_set_unit_value(world, unit, row.selector, row.value);
        OA_CHECK(std::memcmp(&unit, &expected_unit, sizeof unit) == 0);
        OA_CHECK(std::memcmp(&table, &expected_table, sizeof table) == 0);
    }
}

// Reference cases, generated: set zjprwsjyns, 4 cases. Do not edit by hand.
enum PiecePositionBuffer : int8_t { piece_position_machine, piece_position_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PiecePositionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PiecePositionCase {
    PiecePositionRef self{};
    int32_t piece{};
    int32_t axis{};
    uint32_t table_valid{};
    uint32_t table_refresh{};
    int32_t table_x{};
    int32_t table_y{};
    int32_t table_z{};
    uint16_t table_pitch{};
    uint16_t table_heading{};
    uint16_t table_bank{};
    uint16_t table_marker{};
    uint16_t table_flags{};
    int32_t result{};
};

inline constexpr PiecePositionCase piece_position_cases[] = {
    {{piece_position_machine, 0},
     0,
     0,
     0u,
     0u,
     305419896,
     -987654321,
     16909060,
     43981u,
     32768u,
     65535u,
     0u,
     0u,
     0},
    {{piece_position_machine, 0},
     1,
     0,
     0u,
     0u,
     305419896,
     -987654321,
     16909060,
     43981u,
     32768u,
     65535u,
     0u,
     0u,
     305419896},
    {{piece_position_machine, 0},
     1,
     1,
     0u,
     0u,
     305419896,
     -987654321,
     16909060,
     43981u,
     32768u,
     65535u,
     0u,
     0u,
     -987654321},
    {{piece_position_machine, 0},
     1,
     2,
     0u,
     0u,
     305419896,
     -987654321,
     16909060,
     43981u,
     32768u,
     65535u,
     0u,
     0u,
     16909060},
};
// End of reference cases zjprwsjyns.

// Reference cases, generated: set zsrkphsrym, 4 cases. Do not edit by hand.
enum PieceAngleBuffer : int8_t { piece_angle_machine, piece_angle_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PieceAngleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PieceAngleCase {
    PieceAngleRef self{};
    int32_t piece{};
    int32_t axis{};
    uint32_t table_valid{};
    uint32_t table_refresh{};
    int32_t table_x{};
    int32_t table_y{};
    int32_t table_z{};
    uint16_t table_pitch{};
    uint16_t table_heading{};
    uint16_t table_bank{};
    uint16_t table_marker{};
    uint16_t table_flags{};
    int32_t result{};
};

inline constexpr PieceAngleCase piece_angle_cases[] = {
    {{piece_angle_machine, 0},
     0,
     0,
     0u,
     0u,
     305419896,
     -987654321,
     16909060,
     43981u,
     32768u,
     65535u,
     0u,
     0u,
     0},
    {{piece_angle_machine, 0},
     1,
     0,
     0u,
     0u,
     305419896,
     -987654321,
     16909060,
     43981u,
     32768u,
     65535u,
     0u,
     0u,
     43981},
    {{piece_angle_machine, 0},
     1,
     1,
     0u,
     0u,
     305419896,
     -987654321,
     16909060,
     43981u,
     32768u,
     65535u,
     0u,
     0u,
     32768},
    {{piece_angle_machine, 0},
     1,
     2,
     0u,
     0u,
     305419896,
     -987654321,
     16909060,
     43981u,
     32768u,
     65535u,
     0u,
     0u,
     65535},
};
// End of reference cases zsrkphsrym.

// Reference cases, generated: set gkkmwtwmzq, 6 cases. Do not edit by hand.
enum MovePieceBuffer : int8_t { move_piece_machine, move_piece_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MovePieceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MovePieceCase {
    MovePieceRef self{};
    int32_t piece{};
    int32_t axis{};
    int32_t value{};
    uint32_t table_valid{};
    uint32_t table_refresh{};
    int32_t table_x{};
    int32_t table_y{};
    int32_t table_z{};
    uint16_t table_pitch{};
    uint16_t table_heading{};
    uint16_t table_bank{};
    uint16_t table_marker{};
    uint16_t table_flags{};
    /// Index into move_piece_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr MovePieceCase move_piece_cases[] = {
    {{move_piece_machine, 0},
     1,
     0,
     305419896,
     1u,
     0u,
     305419896,
     -987654321,
     16909060,
     43981u,
     32768u,
     65535u,
     43981u,
     2u,
     0,
     0},
    {{move_piece_machine, 0},
     1,
     0,
     0,
     1u,
     0u,
     305419896,
     -987654321,
     16909060,
     43981u,
     32768u,
     65535u,
     43981u,
     4u,
     0,
     7},
    {{move_piece_machine, 0},
     1,
     1,
     -111111,
     1u,
     0u,
     305419896,
     -987654321,
     16909060,
     43981u,
     32768u,
     65535u,
     43981u,
     2u,
     7,
     8},
    {{move_piece_machine, 0},
     1,
     2,
     -1,
     1u,
     0u,
     305419896,
     -987654321,
     16909060,
     43981u,
     32768u,
     65535u,
     43981u,
     3u,
     15,
     8},
    {{move_piece_machine, 0},
     1,
     0,
     0,
     1u,
     0u,
     305419896,
     -987654321,
     16909060,
     43981u,
     32768u,
     65535u,
     43981u,
     1u,
     23,
     7},
    {{move_piece_machine, 0},
     1,
     1,
     -111111,
     4294967295u,
     123u,
     305419896,
     -987654321,
     16909060,
     43981u,
     32768u,
     65535u,
     43981u,
     2u,
     30,
     11},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MovePieceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MovePieceChange move_piece_changes[] = {
    {move_piece_table, 8, 0x01},   {move_piece_table, 520, 0x00}, {move_piece_table, 521, 0x00},
    {move_piece_table, 522, 0x00}, {move_piece_table, 523, 0x00}, {move_piece_table, 556, 0x00},
    {move_piece_table, 557, 0x00}, {move_piece_table, 4, 0x00},   {move_piece_table, 8, 0x01},
    {move_piece_table, 524, 0xf9}, {move_piece_table, 525, 0x4d}, {move_piece_table, 526, 0xfe},
    {move_piece_table, 527, 0xff}, {move_piece_table, 556, 0x00}, {move_piece_table, 557, 0x00},
    {move_piece_table, 4, 0x00},   {move_piece_table, 8, 0x01},   {move_piece_table, 528, 0xff},
    {move_piece_table, 529, 0xff}, {move_piece_table, 530, 0xff}, {move_piece_table, 531, 0xff},
    {move_piece_table, 556, 0x00}, {move_piece_table, 557, 0x00}, {move_piece_table, 8, 0x01},
    {move_piece_table, 520, 0x00}, {move_piece_table, 521, 0x00}, {move_piece_table, 522, 0x00},
    {move_piece_table, 523, 0x00}, {move_piece_table, 556, 0x00}, {move_piece_table, 557, 0x00},
    {move_piece_table, 4, 0x00},   {move_piece_table, 5, 0x00},   {move_piece_table, 6, 0x00},
    {move_piece_table, 7, 0x00},   {move_piece_table, 8, 0x01},   {move_piece_table, 524, 0xf9},
    {move_piece_table, 525, 0x4d}, {move_piece_table, 526, 0xfe}, {move_piece_table, 527, 0xff},
    {move_piece_table, 556, 0x00}, {move_piece_table, 557, 0x00},
};
// End of reference cases gkkmwtwmzq.

/// Two consecutive pieces follow their existing machine prefix.
struct PieceFixture {
    calls::PieceMachine machine{};
    calls::ScriptPiece pieces[2]{};
};

static_assert(sizeof(PieceFixture) == 572);

PieceFixture piece_fixture(const auto& row) {
    PieceFixture fixture{};
    fixture.machine.draw_count = row.table_valid;
    fixture.machine.transform_dirty = row.table_refresh;
    auto& piece = fixture.pieces[1];
    piece.offset = {row.table_x, row.table_y, row.table_z};
    piece.pitch = static_cast<int16_t>(row.table_pitch);
    piece.heading = static_cast<int16_t>(row.table_heading);
    piece.bank = static_cast<int16_t>(row.table_bank);
    piece.transform_stamp = row.table_marker;
    piece.flags = row.table_flags;
    return fixture;
}

void check_piece_values() {
    for (const auto& row : piece_position_cases) {
        const auto fixture = piece_fixture(row);
        OA_CHECK(
            values::cob_read_static_var(
                {fixture.pieces}, static_cast<uint32_t>(row.piece), static_cast<uint32_t>(row.axis)
            ) == row.result
        );
    }
    for (const auto& row : piece_angle_cases) {
        const auto fixture = piece_fixture(row);
        OA_CHECK(
            values::cob_read_script_short(
                {fixture.pieces}, static_cast<uint32_t>(row.piece), static_cast<uint32_t>(row.axis)
            ) == row.result
        );
    }
    for (const auto& row : move_piece_cases) {
        auto fixture = piece_fixture(row);
        const auto expected = changed(fixture, move_piece_changes, row, move_piece_table);
        values::cob_write_static_var(
            fixture.machine,
            fixture.pieces,
            static_cast<uint32_t>(row.piece),
            static_cast<uint32_t>(row.axis),
            row.value
        );
        OA_CHECK(std::memcmp(&fixture, &expected, sizeof fixture) == 0);
    }
}

// Reference cases, generated: set jjkxqmzmng, 4 cases. Do not edit by hand.
enum FlushBuffer : int8_t { flush_pool };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlushRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FlushCase {
    FlushRef owner{};
    uint32_t pool_storage{};
    uint32_t pool_first{};
    uint32_t pool_middle{};
    uint32_t pool_last{};
    uint32_t pool_past{};
    /// Index into flush_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into flush_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FlushCase flush_cases[] = {
    {{flush_pool, 0}, 0u, 0u, 0u, 0u, 41u, 0, 0, 0, 1},
    {{flush_pool, 0}, 3456u, 11u, 22u, 33u, 44u, 0, 2, 1, 5},
    {{flush_pool, 0}, 65535u, 0u, 0u, 17u, 0u, 2, 2, 6, 3},
    {{flush_pool, 0}, 1u, 1u, 0u, 0u, 55u, 4, 1, 9, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FlushChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FlushChange flush_changes[] = {
    {flush_pool, 11112, 0x00},
    {flush_pool, 11113, 0x00},
    {flush_pool, 11112, 0x00},
    {flush_pool, 11113, 0x00},
    {flush_pool, 11112, 0x00},
};

enum FlushCalled : uint8_t { flush_calls_release, flush_calls_free };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FlushCall {
    FlushCalled called{};
    uint8_t argument_count{};
    FlushRef arguments[2]{};
    FlushRef result{};
};

inline constexpr FlushCall flush_calls[] = {
    {flush_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {flush_calls_release, 2, {{flush_pool, 0}, {-1, 0}}, {-1, 0}},
    {flush_calls_release, 2, {{flush_pool, 0}, {-1, 7}}, {-1, 0}},
    {flush_calls_release, 2, {{flush_pool, 0}, {-1, 99}}, {-1, 0}},
    {flush_calls_free, 1, {{-1, 3456}}, {-1, 0}},
    {flush_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {flush_calls_release, 2, {{flush_pool, 0}, {-1, 99}}, {-1, 0}},
    {flush_calls_free, 1, {{-1, 65535}}, {-1, 0}},
    {flush_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {flush_calls_release, 2, {{flush_pool, 0}, {-1, 0}}, {-1, 0}},
    {flush_calls_free, 1, {{-1, 1}}, {-1, 0}},
    {flush_calls_free, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases jjkxqmzmng.

/// Observes the bounded store at each release, including the last null reference.
struct ShutdownStore : calls::FlyingStore {
    std::span<const FlushCall> expected_calls;
    size_t count{};

    const FlushCall* next(FlushCalled kind, uint8_t arguments) {
        OA_CHECK(count < expected_calls.size());
        if (count >= expected_calls.size())
            return nullptr;
        const auto& call = expected_calls[count++];
        OA_CHECK(call.called == kind);
        OA_CHECK(call.argument_count == arguments);
        return &call;
    }

    static void
    slot(calls::FlyingStore store, int32_t index, const calls::FlyingHooks& hooks) noexcept {
        auto& owner = *static_cast<ShutdownStore*>(hooks.context);
        OA_CHECK(&store.pool == &owner.pool);
        OA_CHECK(store.pool.slots[index] != 0);
        if (const auto* call = owner.next(flush_calls_release, 2)) {
            OA_CHECK(call->arguments[0].buffer == flush_pool);
            OA_CHECK(call->arguments[0].offset == 0);
            OA_CHECK(call->arguments[1].offset == index);
        }
    }

    void release_storage(oa::kingdoms::oa_ref32 storage) noexcept {
        OA_CHECK(pool.storage == storage);
        OA_CHECK(bytes.empty() == (storage == 0));
        if (const auto* call = next(flush_calls_free, 1))
            OA_CHECK(call->arguments[0].offset == storage);
        FlyingStore::release_storage(storage);
    }
};

void check_shutdown() {
    uint8_t cache[100000]{};
    for (const auto& row : flush_cases) {
        calls::FlyingPool pool{};
        pool.storage = row.pool_storage;
        pool.slots[0] = row.pool_first;
        pool.slots[7] = row.pool_middle;
        pool.slots[99] = row.pool_last;
        const auto expected = changed(pool, flush_changes, row, flush_pool);
        ShutdownStore store{
            {pool, row.pool_storage ? std::span<uint8_t>{cache} : std::span<uint8_t>{}},
            std::span{flush_calls}.subspan(row.first_call, row.call_count)
        };
        values::cob_flush_script_slots(store, {.context = &store}, ShutdownStore::slot);
        OA_CHECK(store.count == row.call_count);
        OA_CHECK(store.bytes.empty());
        OA_CHECK(std::memcmp(&pool, &expected, sizeof pool) == 0);
    }

    // Run the actual slot release with a block in the last slot.
    calls::FlyingPool pool{};
    pool.storage = 65535;
    pool.slots[99] = 17;
    calls::FlyingStore store{pool, cache};
    uint32_t surfaces = 0;
    calls::FlyingHooks hooks{.context = &surfaces};
    hooks.free_surface = [](void* context, calls::PieceSurface&) {
        ++*static_cast<uint32_t*>(context);
    };
    values::cob_flush_script_slots(store, hooks);
    OA_CHECK(surfaces == 2);
    OA_CHECK(pool.slots[99] == 0);
    OA_CHECK(pool.storage == 0);
    OA_CHECK(store.bytes.empty());
}

void check_release_occupied() {
    namespace pool = oa::sim::debris_pool;
    FlyingSlot slots[100];
    for (int32_t index = 0; index < 100; ++index) {
        slots[index].live = false;
        slots[index].block = 0x5a5a0000u + static_cast<uint32_t>(index);
    }
    slots[0].live = true;
    slots[0].block = 11;
    slots[7].live = true;
    slots[7].block = 22;
    slots[99].live = true;
    slots[99].block = 33;

    uint32_t seen[3] = {};
    int32_t count = 0;
    pool::release_all(slots, 100, &FlyingSlot::live, [&](FlyingSlot& slot) {
        OA_CHECK(slot.live);
        OA_CHECK(count < 3);
        if (count < 3)
            seen[count] = slot.block;
        count += 1;
    });
    OA_CHECK(count == 3);
    OA_CHECK(seen[0] == 11);
    OA_CHECK(seen[1] == 22);
    OA_CHECK(seen[2] == 33);
    OA_CHECK(slots[0].live == false);
    OA_CHECK(slots[7].live == false);
    OA_CHECK(slots[99].live == false);
    OA_CHECK(slots[0].block == 11);
    OA_CHECK(slots[1].live == false);
    OA_CHECK(slots[1].block == 0x5a5a0001);
    OA_CHECK(slots[98].live == false);
    OA_CHECK(slots[98].block == 0x5a5a0062);

    FlyingSlot full[100];
    for (int32_t index = 0; index < 100; ++index) {
        full[index].live = true;
        full[index].block = static_cast<uint32_t>(index);
    }
    uint32_t order[100] = {};
    int32_t walked = 0;
    pool::release_all(full, 100, &FlyingSlot::live, [&](FlyingSlot& slot) {
        OA_CHECK(slot.live);
        OA_CHECK(walked < 100);
        if (walked < 100)
            order[walked] = slot.block;
        walked += 1;
    });
    OA_CHECK(walked == 100);
    OA_CHECK(order[0] == 0);
    OA_CHECK(order[50] == 50);
    OA_CHECK(order[99] == 99);
    OA_CHECK(full[0].live == false);
    OA_CHECK(full[99].live == false);
    std::printf("flying slots released=%d walked=%d\n", count, walked);
}

} // namespace

/// Checks the Kingdoms unit values, piece state and shutdown.
void check_values() {
    OA_CHECK(values::last_unit_value == 46);
    OA_CHECK(values::not_implemented_routines().empty());
    check_piece_values();
    check_reads();
    check_writes();
    check_extra_selectors();
    check_yard_service();
    check_shutdown();
    check_release_occupied();
}
