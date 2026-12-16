// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Weapon state transitions, unit targets, paralysis orders and received hit effects.
#include "oa/kingdoms/sim/combat.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstdio>
#include <csignal>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>

#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::combat;
namespace calls = oa::kingdoms::sim::script::calls;

// Reference cases, generated: set qsxmvzgkrp, 9 cases. Do not edit by hand.
enum BusyBuffer : int8_t { busy_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BusyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BusyCase {
    BusyRef inunit{};
    uint8_t slot{};
    uint32_t unit_weapon0{};
    uint16_t unit_flags0{};
    uint32_t unit_weapon1{};
    uint16_t unit_flags1{};
    uint32_t unit_weapon2{};
    uint16_t unit_flags2{};
    int16_t unit_id0{};
    uint16_t unit_marker0{};
    int16_t unit_id1{};
    uint16_t unit_marker1{};
    int16_t unit_id2{};
    uint16_t unit_marker2{};
    /// Index into busy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into busy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BusyCase busy_cases[] = {
    {{busy_unit, 0},
     3u,
     1u,
     32785u,
     256u,
     258u,
     2147483648u,
     64251u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     0,
     3,
     0,
     3},
    {{busy_unit, 0},
     3u,
     1u,
     32789u,
     0u,
     258u,
     2147483648u,
     64251u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     3,
     1,
     3,
     1},
    {{busy_unit, 0},
     3u,
     0u,
     32785u,
     0u,
     258u,
     0u,
     64251u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     4,
     0,
     4,
     0},
    {{busy_unit, 0},
     0u,
     1u,
     32785u,
     256u,
     258u,
     2147483648u,
     64251u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     4,
     1,
     4,
     1},
    {{busy_unit, 0},
     1u,
     1u,
     32785u,
     256u,
     258u,
     2147483648u,
     64251u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     5,
     1,
     5,
     1},
    {{busy_unit, 0},
     2u,
     1u,
     32785u,
     256u,
     258u,
     2147483648u,
     64251u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     6,
     1,
     6,
     1},
    {{busy_unit, 0},
     3u,
     1u,
     32789u,
     256u,
     262u,
     2147483648u,
     64255u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     7,
     0,
     7,
     0},
    {{busy_unit, 0},
     3u,
     1u,
     32789u,
     256u,
     258u,
     2147483648u,
     64255u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     7,
     1,
     7,
     1},
    {{busy_unit, 0},
     3u,
     0u,
     32785u,
     256u,
     258u,
     0u,
     64251u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     8,
     1,
     8,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BusyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BusyChange busy_changes[] = {
    {busy_unit, 38, 0x15},
    {busy_unit, 66, 0x06},
    {busy_unit, 94, 0xff},
    {busy_unit, 94, 0xff},
    {busy_unit, 38, 0x15},
    {busy_unit, 66, 0x06},
    {busy_unit, 94, 0xff},
    {busy_unit, 66, 0x06},
    {busy_unit, 66, 0x06},
};

enum BusyCalled : uint8_t { busy_calls_clear };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BusyCall {
    BusyCalled called{};
    uint8_t argument_count{};
    BusyRef arguments[2]{};
    BusyRef result{};
};

inline constexpr BusyCall busy_calls[] = {
    {busy_calls_clear, 2, {{busy_unit, 0}, {-1, 0}}, {-1, 0}},
    {busy_calls_clear, 2, {{busy_unit, 0}, {-1, 1}}, {-1, 0}},
    {busy_calls_clear, 2, {{busy_unit, 0}, {-1, 2}}, {-1, 0}},
    {busy_calls_clear, 2, {{busy_unit, 0}, {-1, 2}}, {-1, 0}},
    {busy_calls_clear, 2, {{busy_unit, 0}, {-1, 0}}, {-1, 0}},
    {busy_calls_clear, 2, {{busy_unit, 0}, {-1, 1}}, {-1, 0}},
    {busy_calls_clear, 2, {{busy_unit, 0}, {-1, 2}}, {-1, 0}},
    {busy_calls_clear, 2, {{busy_unit, 0}, {-1, 1}}, {-1, 0}},
    {busy_calls_clear, 2, {{busy_unit, 0}, {-1, 1}}, {-1, 0}},
};

// End of reference cases qsxmvzgkrp.
// Reference cases, generated: set xjwpwskryy, 9 cases. Do not edit by hand.
enum ReadyBuffer : int8_t { ready_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadyCase {
    ReadyRef inunit{};
    uint8_t slot{};
    uint32_t unit_weapon0{};
    uint16_t unit_flags0{};
    uint32_t unit_weapon1{};
    uint16_t unit_flags1{};
    uint32_t unit_weapon2{};
    uint16_t unit_flags2{};
    int16_t unit_id0{};
    uint16_t unit_marker0{};
    int16_t unit_id1{};
    uint16_t unit_marker1{};
    int16_t unit_id2{};
    uint16_t unit_marker2{};
    /// Index into ready_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ready_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadyCase ready_cases[] = {
    {{ready_unit, 0},
     3u,
     1u,
     32789u,
     256u,
     262u,
     2147483648u,
     64255u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     0,
     3,
     0,
     3},
    {{ready_unit, 0},
     3u,
     1u,
     32785u,
     0u,
     262u,
     2147483648u,
     64255u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     3,
     1,
     3,
     1},
    {{ready_unit, 0},
     3u,
     0u,
     32789u,
     0u,
     262u,
     0u,
     64255u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     4,
     0,
     4,
     0},
    {{ready_unit, 0},
     0u,
     1u,
     32789u,
     256u,
     262u,
     2147483648u,
     64255u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     4,
     1,
     4,
     1},
    {{ready_unit, 0},
     1u,
     1u,
     32789u,
     256u,
     262u,
     2147483648u,
     64255u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     5,
     1,
     5,
     1},
    {{ready_unit, 0},
     2u,
     1u,
     32789u,
     256u,
     262u,
     2147483648u,
     64255u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     6,
     1,
     6,
     1},
    {{ready_unit, 0},
     3u,
     1u,
     32785u,
     256u,
     258u,
     2147483648u,
     64251u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     7,
     0,
     7,
     0},
    {{ready_unit, 0},
     3u,
     1u,
     32785u,
     256u,
     262u,
     2147483648u,
     64251u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     7,
     1,
     7,
     1},
    {{ready_unit, 0},
     3u,
     0u,
     32789u,
     256u,
     262u,
     0u,
     64255u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     8,
     1,
     8,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadyChange ready_changes[] = {
    {ready_unit, 38, 0x11},
    {ready_unit, 66, 0x02},
    {ready_unit, 94, 0xfb},
    {ready_unit, 94, 0xfb},
    {ready_unit, 38, 0x11},
    {ready_unit, 66, 0x02},
    {ready_unit, 94, 0xfb},
    {ready_unit, 66, 0x02},
    {ready_unit, 66, 0x02},
};

enum ReadyCalled : uint8_t { ready_calls_clear };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadyCall {
    ReadyCalled called{};
    uint8_t argument_count{};
    ReadyRef arguments[2]{};
    ReadyRef result{};
};

inline constexpr ReadyCall ready_calls[] = {
    {ready_calls_clear, 2, {{ready_unit, 0}, {-1, 0}}, {-1, 0}},
    {ready_calls_clear, 2, {{ready_unit, 0}, {-1, 1}}, {-1, 0}},
    {ready_calls_clear, 2, {{ready_unit, 0}, {-1, 2}}, {-1, 0}},
    {ready_calls_clear, 2, {{ready_unit, 0}, {-1, 2}}, {-1, 0}},
    {ready_calls_clear, 2, {{ready_unit, 0}, {-1, 0}}, {-1, 0}},
    {ready_calls_clear, 2, {{ready_unit, 0}, {-1, 1}}, {-1, 0}},
    {ready_calls_clear, 2, {{ready_unit, 0}, {-1, 2}}, {-1, 0}},
    {ready_calls_clear, 2, {{ready_unit, 0}, {-1, 1}}, {-1, 0}},
    {ready_calls_clear, 2, {{ready_unit, 0}, {-1, 1}}, {-1, 0}},
};

// End of reference cases xjwpwskryy.
// Reference cases, generated: set smwkmhgzhk, 6 cases. Do not edit by hand.
enum BusyNotifyBuffer : int8_t { busy_notify_unit, busy_notify_definition };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BusyNotifyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BusyNotifyCase {
    BusyNotifyRef inunit{};
    uint8_t slot{};
    uint32_t unit_weapon0{};
    uint16_t unit_flags0{};
    uint32_t unit_weapon1{};
    uint16_t unit_flags1{};
    uint32_t unit_weapon2{};
    uint16_t unit_flags2{};
    int16_t unit_id0{};
    uint16_t unit_marker0{};
    int16_t unit_id1{};
    uint16_t unit_marker1{};
    int16_t unit_id2{};
    uint16_t unit_marker2{};
    BusyNotifyRef unit_definition{};
    uint32_t unit_script{};
    uint32_t definition_traits{};
    /// Index into busy_notify_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into busy_notify_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BusyNotifyCase busy_notify_cases[] = {
    {{busy_notify_unit, 0},
     3u,
     1u,
     32785u,
     256u,
     258u,
     2147483648u,
     64251u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     {busy_notify_definition, 0},
     721u,
     0u,
     0,
     6,
     0,
     3},
    {{busy_notify_unit, 0},
     3u,
     1u,
     32785u,
     256u,
     258u,
     2147483648u,
     64251u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     {busy_notify_definition, 0},
     721u,
     0u,
     6,
     3,
     3,
     0},
    {{busy_notify_unit, 0},
     3u,
     1u,
     32785u,
     256u,
     258u,
     2147483648u,
     64251u,
     96,
     32768u,
     -7,
     42u,
     0,
     0u,
     {busy_notify_definition, 0},
     721u,
     0u,
     9,
     9,
     3,
     3},
    {{busy_notify_unit, 0},
     3u,
     1u,
     32789u,
     0u,
     258u,
     2147483648u,
     64251u,
     96,
     32768u,
     -7,
     42u,
     0,
     0u,
     {busy_notify_definition, 0},
     721u,
     0u,
     18,
     2,
     6,
     1},
    {{busy_notify_unit, 0},
     3u,
     1u,
     32789u,
     256u,
     258u,
     2147483648u,
     64255u,
     96,
     32768u,
     -7,
     42u,
     0,
     0u,
     {busy_notify_definition, 0},
     721u,
     0u,
     20,
     5,
     7,
     1},
    {{busy_notify_unit, 0},
     3u,
     0u,
     32785u,
     256u,
     258u,
     0u,
     64251u,
     96,
     32768u,
     -7,
     42u,
     0,
     0u,
     {busy_notify_definition, 0},
     721u,
     0u,
     25,
     5,
     8,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BusyNotifyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BusyNotifyChange busy_notify_changes[] = {
    {busy_notify_unit, 19, 0x80}, {busy_notify_unit, 38, 0x15}, {busy_notify_unit, 47, 0x80},
    {busy_notify_unit, 66, 0x06}, {busy_notify_unit, 75, 0x80}, {busy_notify_unit, 94, 0xff},
    {busy_notify_unit, 38, 0x15}, {busy_notify_unit, 66, 0x06}, {busy_notify_unit, 94, 0xff},
    {busy_notify_unit, 16, 0x00}, {busy_notify_unit, 38, 0x15}, {busy_notify_unit, 44, 0x00},
    {busy_notify_unit, 45, 0x00}, {busy_notify_unit, 46, 0x00}, {busy_notify_unit, 47, 0x80},
    {busy_notify_unit, 66, 0x06}, {busy_notify_unit, 75, 0x80}, {busy_notify_unit, 94, 0xff},
    {busy_notify_unit, 75, 0x80}, {busy_notify_unit, 94, 0xff}, {busy_notify_unit, 44, 0x00},
    {busy_notify_unit, 45, 0x00}, {busy_notify_unit, 46, 0x00}, {busy_notify_unit, 47, 0x80},
    {busy_notify_unit, 66, 0x06}, {busy_notify_unit, 44, 0x00}, {busy_notify_unit, 45, 0x00},
    {busy_notify_unit, 46, 0x00}, {busy_notify_unit, 47, 0x80}, {busy_notify_unit, 66, 0x06},
};

enum BusyNotifyCalled : uint8_t { busy_notify_calls_notify };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BusyNotifyCall {
    BusyNotifyCalled called{};
    uint8_t argument_count{};
    BusyNotifyRef arguments[9]{};
    BusyNotifyRef result{};
};

inline constexpr BusyNotifyCall busy_notify_calls[] = {
    {busy_notify_calls_notify,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {busy_notify_calls_notify,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {busy_notify_calls_notify,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {busy_notify_calls_notify,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {busy_notify_calls_notify,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {busy_notify_calls_notify,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {busy_notify_calls_notify,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {busy_notify_calls_notify,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {busy_notify_calls_notify,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
};

// End of reference cases smwkmhgzhk.
// Reference cases, generated: set nhhkqspqvn, 6 cases. Do not edit by hand.
enum ReadyNotifyBuffer : int8_t { ready_notify_unit, ready_notify_definition };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadyNotifyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadyNotifyCase {
    ReadyNotifyRef inunit{};
    uint8_t slot{};
    uint32_t unit_weapon0{};
    uint16_t unit_flags0{};
    uint32_t unit_weapon1{};
    uint16_t unit_flags1{};
    uint32_t unit_weapon2{};
    uint16_t unit_flags2{};
    int16_t unit_id0{};
    uint16_t unit_marker0{};
    int16_t unit_id1{};
    uint16_t unit_marker1{};
    int16_t unit_id2{};
    uint16_t unit_marker2{};
    ReadyNotifyRef unit_definition{};
    uint32_t unit_script{};
    uint32_t definition_traits{};
    /// Index into ready_notify_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ready_notify_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadyNotifyCase ready_notify_cases[] = {
    {{ready_notify_unit, 0},
     3u,
     1u,
     32789u,
     256u,
     262u,
     2147483648u,
     64255u,
     0,
     0u,
     0,
     0u,
     0,
     0u,
     {ready_notify_definition, 0},
     721u,
     0u,
     0,
     6,
     0,
     3},
    {{ready_notify_unit, 0},
     3u,
     1u,
     32789u,
     256u,
     262u,
     2147483648u,
     64255u,
     0,
     32768u,
     0,
     32768u,
     0,
     32768u,
     {ready_notify_definition, 0},
     721u,
     0u,
     6,
     3,
     3,
     0},
    {{ready_notify_unit, 0},
     3u,
     1u,
     32789u,
     256u,
     262u,
     2147483648u,
     64255u,
     96,
     32768u,
     -7,
     42u,
     0,
     0u,
     {ready_notify_definition, 0},
     721u,
     0u,
     9,
     9,
     3,
     3},
    {{ready_notify_unit, 0},
     3u,
     1u,
     32785u,
     0u,
     262u,
     2147483648u,
     64255u,
     96,
     32768u,
     -7,
     42u,
     0,
     0u,
     {ready_notify_definition, 0},
     721u,
     0u,
     18,
     2,
     6,
     1},
    {{ready_notify_unit, 0},
     3u,
     1u,
     32785u,
     256u,
     262u,
     2147483648u,
     64251u,
     96,
     32768u,
     -7,
     42u,
     0,
     0u,
     {ready_notify_definition, 0},
     721u,
     0u,
     20,
     5,
     7,
     1},
    {{ready_notify_unit, 0},
     3u,
     0u,
     32789u,
     256u,
     262u,
     0u,
     64255u,
     96,
     32768u,
     -7,
     42u,
     0,
     0u,
     {ready_notify_definition, 0},
     721u,
     0u,
     25,
     5,
     8,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadyNotifyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadyNotifyChange ready_notify_changes[] = {
    {ready_notify_unit, 19, 0x80}, {ready_notify_unit, 38, 0x11}, {ready_notify_unit, 47, 0x80},
    {ready_notify_unit, 66, 0x02}, {ready_notify_unit, 75, 0x80}, {ready_notify_unit, 94, 0xfb},
    {ready_notify_unit, 38, 0x11}, {ready_notify_unit, 66, 0x02}, {ready_notify_unit, 94, 0xfb},
    {ready_notify_unit, 16, 0x00}, {ready_notify_unit, 38, 0x11}, {ready_notify_unit, 44, 0x00},
    {ready_notify_unit, 45, 0x00}, {ready_notify_unit, 46, 0x00}, {ready_notify_unit, 47, 0x80},
    {ready_notify_unit, 66, 0x02}, {ready_notify_unit, 75, 0x80}, {ready_notify_unit, 94, 0xfb},
    {ready_notify_unit, 75, 0x80}, {ready_notify_unit, 94, 0xfb}, {ready_notify_unit, 44, 0x00},
    {ready_notify_unit, 45, 0x00}, {ready_notify_unit, 46, 0x00}, {ready_notify_unit, 47, 0x80},
    {ready_notify_unit, 66, 0x02}, {ready_notify_unit, 44, 0x00}, {ready_notify_unit, 45, 0x00},
    {ready_notify_unit, 46, 0x00}, {ready_notify_unit, 47, 0x80}, {ready_notify_unit, 66, 0x02},
};

enum ReadyNotifyCalled : uint8_t { ready_notify_calls_notify };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadyNotifyCall {
    ReadyNotifyCalled called{};
    uint8_t argument_count{};
    ReadyNotifyRef arguments[9]{};
    ReadyNotifyRef result{};
};

inline constexpr ReadyNotifyCall ready_notify_calls[] = {
    {ready_notify_calls_notify,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ready_notify_calls_notify,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ready_notify_calls_notify,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ready_notify_calls_notify,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ready_notify_calls_notify,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ready_notify_calls_notify,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ready_notify_calls_notify,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ready_notify_calls_notify,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {ready_notify_calls_notify,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
};

// End of reference cases nhhkqspqvn.
// Reference cases, generated: set zwkhhnpvwy, 11 cases. Do not edit by hand.
enum HoldsBuffer : int8_t { holds_unit, holds_other };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HoldsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HoldsCase {
    HoldsRef inunit{};
    HoldsRef inother{};
    int16_t unit_id0{};
    uint16_t unit_mark0{};
    int16_t unit_id1{};
    uint16_t unit_mark1{};
    int16_t unit_id2{};
    uint16_t unit_mark2{};
    uint16_t other_slot{};
    int32_t result{};
};

inline constexpr HoldsCase holds_cases[] = {
    {{holds_unit, 0}, {holds_other, 0}, 0, 32768u, 0, 0u, 0, 0u, 0u, 1},
    {{holds_unit, 0}, {holds_other, 0}, 9, 32768u, 0, 0u, 0, 0u, 9u, 1},
    {{holds_unit, 0}, {holds_other, 0}, 0, 0u, 99, 32768u, 0, 0u, 99u, 1},
    {{holds_unit, 0}, {holds_other, 0}, 0, 0u, 0, 0u, 32767, 32768u, 32767u, 1},
    {{holds_unit, 0}, {holds_other, 0}, 0, 0u, 0, 0u, -1, 32768u, 65535u, 0},
    {{holds_unit, 0}, {holds_other, 0}, (-32767 - 1), 32768u, 0, 0u, 0, 0u, 32768u, 0},
    {{holds_unit, 0}, {holds_other, 0}, 0, 0u, 9, 32767u, 0, 0u, 9u, 0},
    {{holds_unit, 0}, {holds_other, 0}, 0, 0u, 0, 0u, 5, 32769u, 5u, 0},
    {{holds_unit, 0}, {holds_other, 0}, 3, 32768u, 0, 0u, 0, 0u, 4u, 0},
    {{holds_unit, 0}, {holds_other, 0}, 0, 0u, 0, 0u, 4, 32768u, 3u, 0},
    {{holds_unit, 0}, {holds_other, 0}, 0, 0u, 0, 0u, 0, 0u, 0u, 0},
};

// End of reference cases zwkhhnpvwy.
// Reference cases, generated: set qvtswgxngg, 15 cases. Do not edit by hand.
enum ParalyzeBuffer : int8_t { paralyze_unit, paralyze_seat, paralyze_definition, paralyze_order };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ParalyzeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ParalyzeCase {
    const char* name{};
    ParalyzeRef inunit{};
    int32_t ticks{};
    ParalyzeRef unit_head{};
    ParalyzeRef unit_definition{};
    ParalyzeRef unit_owner{};
    uint32_t unit_flags{};
    uint32_t seat_occupied{};
    uint8_t seat_status{};
    uint32_t definition_traits{};
    uint8_t order_kind{};
    int32_t order_count{};
    /// Index into paralyze_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into paralyze_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ParalyzeCase paralyze_cases[] = {
    {"extend",
     {paralyze_unit, 0},
     19,
     {paralyze_order, 0},
     {paralyze_definition, 0},
     {paralyze_seat, 0},
     16777216u,
     1u,
     1u,
     0u,
     8u,
     5,
     0,
     1,
     0,
     1},
    {"wrap",
     {paralyze_unit, 0},
     1,
     {paralyze_order, 0},
     {paralyze_definition, 0},
     {paralyze_seat, 0},
     16777216u,
     1u,
     2u,
     0u,
     8u,
     2147483647,
     1,
     4,
     1,
     1},
    {"negative",
     {paralyze_unit, 0},
     -1,
     {paralyze_order, 0},
     {paralyze_definition, 0},
     {paralyze_seat, 0},
     16777216u,
     1u,
     1u,
     0u,
     8u,
     (-2147483647 - 1),
     5,
     4,
     2,
     1},
    {"empty",
     {paralyze_unit, 0},
     19,
     {-1, 0},
     {paralyze_definition, 0},
     {paralyze_seat, 0},
     16777216u,
     1u,
     1u,
     0u,
     0u,
     5,
     9,
     0,
     3,
     2},
    {"replace",
     {paralyze_unit, 0},
     65535,
     {paralyze_order, 0},
     {paralyze_definition, 0},
     {paralyze_seat, 0},
     16777216u,
     1u,
     1u,
     0u,
     2u,
     5,
     9,
     0,
     5,
     2},
    {"miss",
     {paralyze_unit, 0},
     19,
     {paralyze_order, 0},
     {paralyze_definition, 0},
     {paralyze_seat, 0},
     16777216u,
     1u,
     1u,
     0u,
     8u,
     5,
     9,
     0,
     7,
     1},
    {"dead",
     {paralyze_unit, 0},
     19,
     {paralyze_order, 0},
     {paralyze_definition, 0},
     {paralyze_seat, 0},
     1u,
     1u,
     1u,
     0u,
     8u,
     5,
     9,
     0,
     8,
     0},
    {"held",
     {paralyze_unit, 0},
     19,
     {paralyze_order, 0},
     {paralyze_definition, 0},
     {paralyze_seat, 0},
     16781312u,
     1u,
     1u,
     0u,
     8u,
     5,
     9,
     0,
     8,
     0},
    {"vacant",
     {paralyze_unit, 0},
     19,
     {paralyze_order, 0},
     {paralyze_definition, 0},
     {paralyze_seat, 0},
     16777216u,
     0u,
     1u,
     0u,
     8u,
     5,
     9,
     0,
     8,
     0},
    {"remote",
     {paralyze_unit, 0},
     19,
     {paralyze_order, 0},
     {paralyze_definition, 0},
     {paralyze_seat, 0},
     16777216u,
     1u,
     3u,
     0u,
     8u,
     5,
     9,
     0,
     8,
     0},
    {"inactive",
     {paralyze_unit, 0},
     19,
     {paralyze_order, 0},
     {paralyze_definition, 0},
     {paralyze_seat, 0},
     16777216u,
     1u,
     0u,
     0u,
     8u,
     5,
     9,
     0,
     8,
     0},
    {"immune",
     {paralyze_unit, 0},
     19,
     {paralyze_order, 0},
     {paralyze_definition, 0},
     {paralyze_seat, 0},
     16777216u,
     1u,
     1u,
     67108864u,
     8u,
     5,
     9,
     0,
     8,
     0},
    {"other bits",
     {paralyze_unit, 0},
     19,
     {paralyze_order, 0},
     {paralyze_definition, 0},
     {paralyze_seat, 0},
     16777217u,
     22u,
     1u,
     1u,
     8u,
     5,
     9,
     1,
     8,
     1},
    {"empty negative",
     {paralyze_unit, 0},
     -1,
     {-1, 0},
     {paralyze_definition, 0},
     {paralyze_seat, 0},
     16777216u,
     1u,
     1u,
     0u,
     0u,
     5,
     10,
     0,
     9,
     2},
    {"replace minimum",
     {paralyze_unit, 0},
     (-2147483647 - 1),
     {paralyze_order, 0},
     {paralyze_definition, 0},
     {paralyze_seat, 0},
     16777216u,
     1u,
     1u,
     0u,
     2u,
     5,
     10,
     0,
     11,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ParalyzeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ParalyzeChange paralyze_changes[] = {
    {paralyze_order, 78, 0x18},
    {paralyze_order, 78, 0x00},
    {paralyze_order, 79, 0x00},
    {paralyze_order, 80, 0x00},
    {paralyze_order, 81, 0x80},
    {paralyze_order, 78, 0xff},
    {paralyze_order, 79, 0xff},
    {paralyze_order, 80, 0xff},
    {paralyze_order, 81, 0x7f},
    {paralyze_order, 78, 0x18},
};

enum ParalyzeCalled : uint8_t { paralyze_calls_find, paralyze_calls_issue };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ParalyzeCall {
    ParalyzeCalled called{};
    uint8_t argument_count{};
    ParalyzeRef arguments[11]{};
    ParalyzeRef result{};
};

inline constexpr ParalyzeCall paralyze_calls[] = {
    {paralyze_calls_find, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {paralyze_calls_find, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {paralyze_calls_find, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {paralyze_calls_find, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {paralyze_calls_issue,
     11,
     {{paralyze_unit, 8},
      {-1, 1},
      {paralyze_unit, 0},
      {-1, 0},
      {-1, 0},
      {-1, 19},
      {-1, 0},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {paralyze_calls_find, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {paralyze_calls_issue,
     11,
     {{paralyze_unit, 8},
      {-1, 1},
      {paralyze_unit, 0},
      {-1, 0},
      {-1, 0},
      {-1, 65535},
      {-1, 0},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {paralyze_calls_find, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {paralyze_calls_find, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {paralyze_calls_find, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {paralyze_calls_issue,
     11,
     {{paralyze_unit, 8},
      {-1, 1},
      {paralyze_unit, 0},
      {-1, 0},
      {-1, 0},
      {-1, 4294967295},
      {-1, 0},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {paralyze_calls_find, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {paralyze_calls_issue,
     11,
     {{paralyze_unit, 8},
      {-1, 1},
      {paralyze_unit, 0},
      {-1, 0},
      {-1, 0},
      {-1, 2147483648},
      {-1, 0},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
};

// End of reference cases qvtswgxngg.
// Reference cases, generated: set jnhptpwkwt, 4 cases. Do not edit by hand.
enum EnqueueBuffer : int8_t {
    enqueue_units,
    enqueue_seat,
    enqueue_definition,
    enqueue_orders,
    enqueue_game,
    enqueue_kinds
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EnqueueRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EnqueueCase {
    const char* name{};
    EnqueueRef inunits{};
    int32_t ticks{};
    EnqueueRef units_head{};
    EnqueueRef units_definition{};
    EnqueueRef units_owner{};
    uint32_t units_flags{};
    uint32_t seat_occupied{};
    uint8_t seat_status{};
    uint32_t definition_traits{};
    uint8_t orders_kind{};
    int32_t orders_count{};
    uint8_t orders_added_kind{};
    EnqueueRef orders_added_bound{};
    EnqueueRef orders_added_self{};
    int32_t orders_added_count{};
    uint32_t orders_added_marks{};
    EnqueueRef orders_added_next{};
    EnqueueRef game_units{};
    uint32_t game_unit_base{};
    EnqueueRef game_orders{};
    uint32_t game_order_base{};
    uint32_t game_tick{};
    uint32_t kinds_handler{};
    uint32_t kinds_marks{};
    EnqueueRef game_pointer{};
    EnqueueRef kind_table{};
    EnqueueRef kind_end{};
    /// Index into enqueue_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into enqueue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EnqueueCase enqueue_cases[] = {
    {"empty",
     {enqueue_units, 312},
     19,
     {-1, 0},
     {enqueue_definition, 0},
     {enqueue_seat, 0},
     16777216u,
     1u,
     1u,
     0u,
     0u,
     5,
     0u,
     {-1, 0},
     {-1, 0},
     0,
     0u,
     {-1, 0},
     {enqueue_units, 0},
     939528192u,
     {enqueue_orders, 0},
     939530240u,
     0u,
     0u,
     0u,
     {enqueue_game, 0},
     {enqueue_kinds, 0},
     {-1, 939637473},
     0,
     22,
     0,
     2},
    {"replace",
     {enqueue_units, 312},
     19,
     {enqueue_orders, 114},
     {enqueue_definition, 0},
     {enqueue_seat, 0},
     16777216u,
     1u,
     1u,
     0u,
     2u,
     5,
     0u,
     {-1, 0},
     {-1, 0},
     0,
     0u,
     {-1, 0},
     {enqueue_units, 0},
     939528192u,
     {enqueue_orders, 0},
     939530240u,
     0u,
     0u,
     0u,
     {enqueue_game, 0},
     {enqueue_kinds, 0},
     {-1, 939637473},
     22,
     23,
     2,
     2},
    {"empty negative",
     {enqueue_units, 312},
     -1,
     {-1, 0},
     {enqueue_definition, 0},
     {enqueue_seat, 0},
     16777216u,
     1u,
     1u,
     0u,
     0u,
     5,
     0u,
     {-1, 0},
     {-1, 0},
     0,
     0u,
     {-1, 0},
     {enqueue_units, 0},
     939528192u,
     {enqueue_orders, 0},
     939530240u,
     0u,
     0u,
     0u,
     {enqueue_game, 0},
     {enqueue_kinds, 0},
     {-1, 939637473},
     45,
     25,
     4,
     2},
    {"replace minimum",
     {enqueue_units, 312},
     (-2147483647 - 1),
     {enqueue_orders, 114},
     {enqueue_definition, 0},
     {enqueue_seat, 0},
     16777216u,
     1u,
     1u,
     0u,
     2u,
     5,
     0u,
     {-1, 0},
     {-1, 0},
     0,
     0u,
     {-1, 0},
     {enqueue_units, 0},
     939528192u,
     {enqueue_orders, 0},
     939530240u,
     0u,
     0u,
     0u,
     {enqueue_game, 0},
     {enqueue_kinds, 0},
     {-1, 939637473},
     70,
     23,
     6,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EnqueueChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EnqueueChange enqueue_changes[] = {
    {enqueue_units, 408, 0xe4},  {enqueue_units, 409, 0x18},  {enqueue_units, 411, 0x38},
    {enqueue_orders, 228, 0x14}, {enqueue_orders, 229, 0x28}, {enqueue_orders, 230, 0x5f},
    {enqueue_orders, 232, 0x08}, {enqueue_orders, 238, 0xff}, {enqueue_orders, 239, 0xff},
    {enqueue_orders, 240, 0xff}, {enqueue_orders, 241, 0xff}, {enqueue_orders, 242, 0x38},
    {enqueue_orders, 243, 0x11}, {enqueue_orders, 245, 0x38}, {enqueue_orders, 246, 0xf4},
    {enqueue_orders, 247, 0x31}, {enqueue_orders, 248, 0x5f}, {enqueue_orders, 258, 0xe4},
    {enqueue_orders, 259, 0x18}, {enqueue_orders, 261, 0x38}, {enqueue_orders, 306, 0x13},
    {enqueue_orders, 318, 0x01}, {enqueue_units, 408, 0xe4},  {enqueue_orders, 228, 0x14},
    {enqueue_orders, 229, 0x28}, {enqueue_orders, 230, 0x5f}, {enqueue_orders, 232, 0x08},
    {enqueue_orders, 238, 0xff}, {enqueue_orders, 239, 0xff}, {enqueue_orders, 240, 0xff},
    {enqueue_orders, 241, 0xff}, {enqueue_orders, 242, 0x38}, {enqueue_orders, 243, 0x11},
    {enqueue_orders, 245, 0x38}, {enqueue_orders, 246, 0xf4}, {enqueue_orders, 247, 0x31},
    {enqueue_orders, 248, 0x5f}, {enqueue_orders, 258, 0xe4}, {enqueue_orders, 259, 0x18},
    {enqueue_orders, 261, 0x38}, {enqueue_orders, 306, 0x13}, {enqueue_orders, 318, 0x01},
    {enqueue_orders, 330, 0x72}, {enqueue_orders, 331, 0x18}, {enqueue_orders, 333, 0x38},
    {enqueue_units, 408, 0xe4},  {enqueue_units, 409, 0x18},  {enqueue_units, 411, 0x38},
    {enqueue_orders, 228, 0x14}, {enqueue_orders, 229, 0x28}, {enqueue_orders, 230, 0x5f},
    {enqueue_orders, 232, 0x08}, {enqueue_orders, 238, 0xff}, {enqueue_orders, 239, 0xff},
    {enqueue_orders, 240, 0xff}, {enqueue_orders, 241, 0xff}, {enqueue_orders, 242, 0x38},
    {enqueue_orders, 243, 0x11}, {enqueue_orders, 245, 0x38}, {enqueue_orders, 246, 0xf4},
    {enqueue_orders, 247, 0x31}, {enqueue_orders, 248, 0x5f}, {enqueue_orders, 258, 0xe4},
    {enqueue_orders, 259, 0x18}, {enqueue_orders, 261, 0x38}, {enqueue_orders, 306, 0xff},
    {enqueue_orders, 307, 0xff}, {enqueue_orders, 308, 0xff}, {enqueue_orders, 309, 0xff},
    {enqueue_orders, 318, 0x01}, {enqueue_units, 408, 0xe4},  {enqueue_orders, 228, 0x14},
    {enqueue_orders, 229, 0x28}, {enqueue_orders, 230, 0x5f}, {enqueue_orders, 232, 0x08},
    {enqueue_orders, 238, 0xff}, {enqueue_orders, 239, 0xff}, {enqueue_orders, 240, 0xff},
    {enqueue_orders, 241, 0xff}, {enqueue_orders, 242, 0x38}, {enqueue_orders, 243, 0x11},
    {enqueue_orders, 245, 0x38}, {enqueue_orders, 246, 0xf4}, {enqueue_orders, 247, 0x31},
    {enqueue_orders, 248, 0x5f}, {enqueue_orders, 258, 0xe4}, {enqueue_orders, 259, 0x18},
    {enqueue_orders, 261, 0x38}, {enqueue_orders, 309, 0x80}, {enqueue_orders, 318, 0x01},
    {enqueue_orders, 330, 0x72}, {enqueue_orders, 331, 0x18}, {enqueue_orders, 333, 0x38},
};

enum EnqueueCalled : uint8_t { enqueue_calls_find, enqueue_calls_alloc };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EnqueueCall {
    EnqueueCalled called{};
    uint8_t argument_count{};
    EnqueueRef arguments[2]{};
    EnqueueRef result{};
};

inline constexpr EnqueueCall enqueue_calls[] = {
    {enqueue_calls_find, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {enqueue_calls_alloc, 1, {{-1, 114}}, {enqueue_orders, 228}},
    {enqueue_calls_find, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {enqueue_calls_alloc, 1, {{-1, 114}}, {enqueue_orders, 228}},
    {enqueue_calls_find, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {enqueue_calls_alloc, 1, {{-1, 114}}, {enqueue_orders, 228}},
    {enqueue_calls_find, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {enqueue_calls_alloc, 1, {{-1, 114}}, {enqueue_orders, 228}},
};

// End of reference cases jnhptpwkwt.
// Reference cases, generated: set xzsjyxzrwr, 47 cases. Do not edit by hand.
enum HitBuffer : int8_t {
    hit_record,
    hit_units,
    hit_game,
    hit_seat,
    hit_definition,
    hit_machine,
    hit_settings,
    hit_options,
    hit_order
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HitCase {
    const char* name{};
    HitRef inrecord{};
    uint16_t record_target{};
    uint16_t record_source{};
    int16_t record_amount{};
    uint8_t record_direction{};
    uint8_t record_kind{};
    uint32_t units_outside{};
    uint32_t units_beyond{};
    uint32_t units_reserved{};
    uint8_t units_state{};
    HitRef units_head{};
    uint32_t units_flags{};
    int16_t units_health{};
    /// Bit pattern.
    uint32_t units_build{};
    HitRef units_seat{};
    HitRef units_definition{};
    HitRef units_machine{};
    uint32_t units_script{};
    uint32_t units_credit{};
    uint8_t units_creditseat{};
    HitRef units_secondseat{};
    uint32_t units_attacker{};
    uint8_t units_fromseat{};
    HitRef game_first{};
    uint32_t game_base{};
    HitRef game_last{};
    uint32_t seat_occupied{};
    uint8_t seat_status{};
    uint32_t definition_maximum{};
    uint32_t machine_emitter{};
    HitRef settings_options{};
    uint8_t options_blood{};
    uint8_t order_kind{};
    int32_t order_count{};
    HitRef gameref{};
    HitRef settingsref{};
    /// Index into hit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into hit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HitCase hit_cases[] = {
    {"no target",
     {hit_record, 0},
     0u,
     2u,
     18,
     41u,
     1u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     0,
     0,
     0,
     0},
    {"past end",
     {hit_record, 0},
     3u,
     2u,
     18,
     41u,
     1u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     0,
     0,
     0,
     0},
    {"beyond end",
     {hit_record, 0},
     1u,
     4u,
     18,
     41u,
     1u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     0,
     3,
     0,
     2},
    {"dead target",
     {hit_record, 0},
     1u,
     2u,
     18,
     41u,
     1u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     0u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     3,
     0,
     2,
     0},
    {"held",
     {hit_record, 0},
     1u,
     2u,
     18,
     41u,
     1u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16781312u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     3,
     0,
     2,
     0},
    {"heal",
     {hit_record, 0},
     1u,
     2u,
     18,
     41u,
     12u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     3,
     1,
     2,
     0},
    {"capped",
     {hit_record, 0},
     1u,
     2u,
     30,
     41u,
     12u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     4,
     1,
     2,
     0},
    {"unsigned cap",
     {hit_record, 0},
     1u,
     2u,
     1,
     41u,
     12u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     -10,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     5,
     2,
     2,
     0},
    {"wide heal",
     {hit_record, 0},
     1u,
     2u,
     -1,
     41u,
     12u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     2,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     80000u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     7,
     1,
     2,
     0},
    {"local only",
     {hit_record, 0},
     1u,
     0u,
     18,
     41u,
     13u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     8,
     3,
     2,
     0},
    {"paralyze",
     {hit_record, 0},
     1u,
     2u,
     -1,
     41u,
     4u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {hit_order, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     11,
     8,
     2,
     2},
    {"stone",
     {hit_record, 0},
     1u,
     2u,
     18,
     41u,
     14u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     19,
     8,
     4,
     1},
    {"ice",
     {hit_record, 0},
     1u,
     2u,
     18,
     41u,
     15u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     2u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     27,
     8,
     5,
     1},
    {"remote stone",
     {hit_record, 0},
     1u,
     2u,
     18,
     41u,
     14u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     3u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     35,
     7,
     6,
     1},
    {"vacant ice",
     {hit_record, 0},
     1u,
     2u,
     18,
     41u,
     15u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     0u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     42,
     7,
     7,
     1},
    {"active",
     {hit_record, 0},
     1u,
     2u,
     18,
     41u,
     5u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x3f333333u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     49,
     16,
     8,
     1},
    {"fraction",
     {hit_record, 0},
     1u,
     2u,
     0,
     41u,
     1u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     4,
     0x3f000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     7u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     65,
     10,
     9,
     2},
    {"high seat",
     {hit_record, 0},
     1u,
     2u,
     1,
     41u,
     1u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     1,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     0u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     75,
     7,
     11,
     2},
    {"zero source",
     {hit_record, 0},
     1u,
     0u,
     18,
     41u,
     1u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     82,
     3,
     13,
     2},
    {"first",
     {hit_record, 0},
     1u,
     2u,
     18,
     96u,
     1u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     85,
     7,
     15,
     2},
    {"second",
     {hit_record, 0},
     1u,
     3u,
     18,
     177u,
     2u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     92,
     3,
     17,
     2},
    {"third",
     {hit_record, 0},
     1u,
     2u,
     18,
     222u,
     3u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     0u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     95,
     3,
     19,
     2},
    {"zero kind",
     {hit_record, 0},
     1u,
     2u,
     18,
     41u,
     0u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     98,
     7,
     21,
     1},
    {"other kind",
     {hit_record, 0},
     1u,
     2u,
     18,
     41u,
     6u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     105,
     7,
     22,
     1},
    {"word wrap",
     {hit_record, 0},
     1u,
     2u,
     -1,
     41u,
     2u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     32767,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     112,
     9,
     23,
     1},
    {"below zero",
     {hit_record, 0},
     1u,
     2u,
     100,
     41u,
     2u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     20,
     0x3e99999au,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     121,
     13,
     24,
     1},
    {"zero",
     {hit_record, 0},
     1u,
     2u,
     20,
     41u,
     3u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     20,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     2u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     134,
     8,
     25,
     1},
    {"remote",
     {hit_record, 0},
     1u,
     2u,
     20,
     41u,
     3u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     19,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     3u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     142,
     7,
     26,
     2},
    {"one left",
     {hit_record, 0},
     1u,
     2u,
     20,
     41u,
     2u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     21,
     0x3e4ccccdu,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     149,
     11,
     28,
     2},
    {"unordered",
     {hit_record, 0},
     1u,
     2u,
     18,
     41u,
     13u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x7fc12345u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     160,
     7,
     30,
     0},
    {"negative zero",
     {hit_record, 0},
     1u,
     2u,
     18,
     41u,
     13u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x80000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     167,
     7,
     30,
     0},
    {"negative work",
     {hit_record, 0},
     1u,
     2u,
     18,
     41u,
     13u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0xbf800000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     99u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     174,
     11,
     30,
     0},
    {"signed divisor",
     {hit_record, 0},
     1u,
     2u,
     18,
     41u,
     13u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x3f800000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     4294967292u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     185,
     9,
     30,
     0},
    {"no piece",
     {hit_record, 0},
     1u,
     2u,
     18,
     41u,
     1u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     1u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     194,
     7,
     30,
     3},
    {"new spray",
     {hit_record, 0},
     1u,
     2u,
     18,
     41u,
     1u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     1u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     201,
     9,
     33,
     6},
    {"reuse",
     {hit_record, 0},
     1u,
     2u,
     18,
     41u,
     1u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     27,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     777u,
     {hit_options, 0},
     2u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     210,
     7,
     39,
     4},
    {"over maximum",
     {hit_record, 0},
     1u,
     2u,
     18,
     41u,
     1u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     200,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     1u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     217,
     9,
     43,
     6},
    {"lethal spray",
     {hit_record, 0},
     1u,
     2u,
     80,
     41u,
     1u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     1u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     226,
     11,
     49,
     5},
    {"two sprays",
     {hit_record, 0},
     1u,
     2u,
     78,
     41u,
     1u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     3u,
     100u,
     0u,
     {hit_options, 0},
     1u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     237,
     9,
     54,
     8},
    {"vacant",
     {hit_record, 0},
     1u,
     2u,
     77,
     41u,
     1u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     0u,
     1u,
     100u,
     778u,
     {hit_options, 0},
     1u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     246,
     7,
     62,
     6},
    {"no spray on death",
     {hit_record, 0},
     1u,
     2u,
     77,
     41u,
     1u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     1u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     253,
     8,
     68,
     2},
    {"wide damage",
     {hit_record, 0},
     1u,
     2u,
     -1,
     41u,
     3u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     1,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     261,
     7,
     70,
     2},
    {"no progress",
     {hit_record, 0},
     1u,
     2u,
     0,
     41u,
     1u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     100,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     1u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     268,
     8,
     72,
     6},
    {"floor",
     {hit_record, 0},
     1u,
     2u,
     1,
     41u,
     1u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     2,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     101u,
     0u,
     {hit_options, 0},
     1u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     276,
     9,
     78,
     6},
    {"remote paralyze",
     {hit_record, 0},
     1u,
     2u,
     18,
     41u,
     4u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {hit_order, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     3u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     285,
     6,
     84,
     1},
    {"self",
     {hit_record, 0},
     1u,
     1u,
     18,
     41u,
     13u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     77,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     291,
     7,
     85,
     0},
    {"last slot",
     {hit_record, 0},
     2u,
     1u,
     18,
     41u,
     13u,
     16777216u,
     16777216u,
     16777216u,
     27u,
     {-1, 0},
     16777216u,
     25,
     0x00000000u,
     {hit_seat, 0},
     {hit_definition, 0},
     {hit_machine, 0},
     721u,
     7u,
     9u,
     {hit_seat, 0},
     16777216u,
     11u,
     {hit_units, 0},
     939528448u,
     {hit_units, 624},
     1u,
     1u,
     100u,
     0u,
     {hit_options, 0},
     0u,
     8u,
     141,
     {hit_game, 0},
     {hit_settings, 0},
     298,
     8,
     85,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HitChange hit_changes[] = {
    {hit_units, 580, 0x3b},   {hit_units, 583, 0x01},   {hit_units, 587, 0xf0},
    {hit_units, 580, 0x5f},   {hit_units, 580, 0x64},   {hit_units, 580, 0x64},
    {hit_units, 581, 0x00},   {hit_units, 580, 0x01},   {hit_units, 580, 0x3b},
    {hit_units, 583, 0x0d},   {hit_units, 587, 0xf0},   {hit_units, 560, 0x70},
    {hit_units, 561, 0x13},   {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},
    {hit_units, 583, 0x04},   {hit_units, 587, 0xf0},   {hit_order, 78, 0x8c},
    {hit_order, 80, 0x01},    {hit_units, 560, 0x70},   {hit_units, 561, 0x13},
    {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},   {hit_units, 580, 0x00},
    {hit_units, 583, 0x0e},   {hit_units, 587, 0xf0},   {hit_units, 617, 0x10},
    {hit_units, 560, 0x70},   {hit_units, 561, 0x13},   {hit_units, 563, 0x38},
    {hit_units, 564, 0x0b},   {hit_units, 580, 0x00},   {hit_units, 583, 0x0f},
    {hit_units, 587, 0xf0},   {hit_units, 617, 0x10},   {hit_units, 560, 0x70},
    {hit_units, 561, 0x13},   {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},
    {hit_units, 580, 0x00},   {hit_units, 583, 0x0e},   {hit_units, 587, 0xf0},
    {hit_units, 560, 0x70},   {hit_units, 561, 0x13},   {hit_units, 563, 0x38},
    {hit_units, 564, 0x0b},   {hit_units, 580, 0x00},   {hit_units, 583, 0x0f},
    {hit_units, 587, 0xf0},   {hit_units, 560, 0x70},   {hit_units, 561, 0x13},
    {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},   {hit_units, 576, 0x85},
    {hit_units, 577, 0xeb},   {hit_units, 578, 0xd1},   {hit_units, 579, 0x3e},
    {hit_units, 580, 0x3b},   {hit_units, 583, 0x05},   {hit_units, 587, 0xf0},
    {hit_machine, 17, 0x01},  {hit_machine, 18, 0x01},  {hit_machine, 19, 0x01},
    {hit_machine, 26, 0x80},  {hit_machine, 27, 0x3f},  {hit_units, 560, 0x70},
    {hit_units, 561, 0x13},   {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},
    {hit_units, 576, 0xb7},   {hit_units, 577, 0x6d},   {hit_units, 578, 0xdb},
    {hit_units, 579, 0x3e},   {hit_units, 583, 0x01},   {hit_units, 587, 0xf0},
    {hit_units, 560, 0x70},   {hit_units, 561, 0x13},   {hit_units, 563, 0x38},
    {hit_units, 564, 0x0b},   {hit_units, 580, 0x00},   {hit_units, 583, 0x01},
    {hit_units, 587, 0xf0},   {hit_units, 580, 0x3b},   {hit_units, 583, 0x01},
    {hit_units, 587, 0xf0},   {hit_units, 560, 0x70},   {hit_units, 561, 0x13},
    {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},   {hit_units, 580, 0x3b},
    {hit_units, 583, 0x01},   {hit_units, 587, 0xf0},   {hit_units, 580, 0x3b},
    {hit_units, 583, 0x02},   {hit_units, 587, 0xf0},   {hit_units, 580, 0x3b},
    {hit_units, 583, 0x03},   {hit_units, 587, 0xf0},   {hit_units, 560, 0x70},
    {hit_units, 561, 0x13},   {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},
    {hit_units, 580, 0x3b},   {hit_units, 583, 0x00},   {hit_units, 587, 0xf0},
    {hit_units, 560, 0x70},   {hit_units, 561, 0x13},   {hit_units, 563, 0x38},
    {hit_units, 564, 0x0b},   {hit_units, 580, 0x3b},   {hit_units, 583, 0x06},
    {hit_units, 587, 0xf0},   {hit_units, 560, 0x70},   {hit_units, 561, 0x13},
    {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},   {hit_units, 580, 0x00},
    {hit_units, 581, 0x80},   {hit_units, 583, 0x02},   {hit_units, 587, 0xf0},
    {hit_units, 617, 0x10},   {hit_units, 560, 0x70},   {hit_units, 561, 0x13},
    {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},   {hit_units, 576, 0x66},
    {hit_units, 577, 0x66},   {hit_units, 578, 0xe6},   {hit_units, 579, 0x3f},
    {hit_units, 580, 0xb0},   {hit_units, 581, 0xff},   {hit_units, 583, 0x02},
    {hit_units, 587, 0xf0},   {hit_units, 617, 0x10},   {hit_units, 560, 0x70},
    {hit_units, 561, 0x13},   {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},
    {hit_units, 580, 0x00},   {hit_units, 583, 0x03},   {hit_units, 587, 0xf0},
    {hit_units, 617, 0x10},   {hit_units, 560, 0x70},   {hit_units, 561, 0x13},
    {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},   {hit_units, 580, 0x00},
    {hit_units, 583, 0x03},   {hit_units, 587, 0xf0},   {hit_units, 560, 0x70},
    {hit_units, 561, 0x13},   {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},
    {hit_units, 576, 0xa4},   {hit_units, 577, 0x70},   {hit_units, 578, 0x7d},
    {hit_units, 579, 0x3f},   {hit_units, 580, 0x01},   {hit_units, 583, 0x02},
    {hit_units, 587, 0xf0},   {hit_units, 560, 0x70},   {hit_units, 561, 0x13},
    {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},   {hit_units, 580, 0x3b},
    {hit_units, 583, 0x0d},   {hit_units, 587, 0xf0},   {hit_units, 560, 0x70},
    {hit_units, 561, 0x13},   {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},
    {hit_units, 580, 0x3b},   {hit_units, 583, 0x0d},   {hit_units, 587, 0xf0},
    {hit_units, 560, 0x70},   {hit_units, 561, 0x13},   {hit_units, 563, 0x38},
    {hit_units, 564, 0x0b},   {hit_units, 576, 0x62},   {hit_units, 577, 0xde},
    {hit_units, 578, 0xce},   {hit_units, 579, 0x3e},   {hit_units, 580, 0x3b},
    {hit_units, 583, 0x0d},   {hit_units, 587, 0xf0},   {hit_units, 560, 0x70},
    {hit_units, 561, 0x13},   {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},
    {hit_units, 578, 0x7c},   {hit_units, 579, 0x41},   {hit_units, 580, 0x3b},
    {hit_units, 583, 0x0d},   {hit_units, 587, 0xf0},   {hit_units, 560, 0x70},
    {hit_units, 561, 0x13},   {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},
    {hit_units, 580, 0x3b},   {hit_units, 583, 0x01},   {hit_units, 587, 0xf0},
    {hit_units, 560, 0x70},   {hit_units, 561, 0x13},   {hit_units, 563, 0x38},
    {hit_units, 564, 0x0b},   {hit_units, 580, 0x3b},   {hit_units, 583, 0x01},
    {hit_units, 587, 0xf0},   {hit_machine, 384, 0x78}, {hit_machine, 385, 0x03},
    {hit_units, 560, 0x70},   {hit_units, 561, 0x13},   {hit_units, 563, 0x38},
    {hit_units, 564, 0x0b},   {hit_units, 580, 0x09},   {hit_units, 583, 0x01},
    {hit_units, 587, 0xf0},   {hit_units, 560, 0x70},   {hit_units, 561, 0x13},
    {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},   {hit_units, 580, 0xb6},
    {hit_units, 583, 0x01},   {hit_units, 587, 0xf0},   {hit_machine, 384, 0x78},
    {hit_machine, 385, 0x03}, {hit_units, 560, 0x70},   {hit_units, 561, 0x13},
    {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},   {hit_units, 580, 0xfd},
    {hit_units, 581, 0xff},   {hit_units, 583, 0x01},   {hit_units, 587, 0xf0},
    {hit_units, 617, 0x10},   {hit_machine, 384, 0x78}, {hit_machine, 385, 0x03},
    {hit_units, 560, 0x70},   {hit_units, 561, 0x13},   {hit_units, 563, 0x38},
    {hit_units, 564, 0x0b},   {hit_units, 580, 0x00},   {hit_units, 583, 0x01},
    {hit_units, 587, 0xf0},   {hit_machine, 384, 0x78}, {hit_machine, 385, 0x03},
    {hit_units, 560, 0x70},   {hit_units, 561, 0x13},   {hit_units, 563, 0x38},
    {hit_units, 564, 0x0b},   {hit_units, 580, 0x00},   {hit_units, 583, 0x01},
    {hit_units, 587, 0xf0},   {hit_units, 560, 0x70},   {hit_units, 561, 0x13},
    {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},   {hit_units, 580, 0x00},
    {hit_units, 583, 0x01},   {hit_units, 587, 0xf0},   {hit_units, 617, 0x10},
    {hit_units, 560, 0x70},   {hit_units, 561, 0x13},   {hit_units, 563, 0x38},
    {hit_units, 564, 0x0b},   {hit_units, 580, 0x02},   {hit_units, 583, 0x03},
    {hit_units, 587, 0xf0},   {hit_units, 560, 0x70},   {hit_units, 561, 0x13},
    {hit_units, 563, 0x38},   {hit_units, 564, 0x0b},   {hit_units, 583, 0x01},
    {hit_units, 587, 0xf0},   {hit_machine, 384, 0x78}, {hit_machine, 385, 0x03},
    {hit_units, 560, 0x70},   {hit_units, 561, 0x13},   {hit_units, 563, 0x38},
    {hit_units, 564, 0x0b},   {hit_units, 580, 0x01},   {hit_units, 583, 0x01},
    {hit_units, 587, 0xf0},   {hit_machine, 384, 0x78}, {hit_machine, 385, 0x03},
    {hit_units, 560, 0x70},   {hit_units, 561, 0x13},   {hit_units, 563, 0x38},
    {hit_units, 564, 0x0b},   {hit_units, 583, 0x04},   {hit_units, 587, 0xf0},
    {hit_units, 560, 0x38},   {hit_units, 561, 0x12},   {hit_units, 563, 0x38},
    {hit_units, 564, 0x00},   {hit_units, 580, 0x3b},   {hit_units, 583, 0x0d},
    {hit_units, 587, 0xf0},   {hit_units, 872, 0x38},   {hit_units, 873, 0x12},
    {hit_units, 875, 0x38},   {hit_units, 892, 0xee},   {hit_units, 893, 0xff},
    {hit_units, 895, 0x0d},   {hit_units, 899, 0xf0},   {hit_units, 929, 0x10},
};

enum HitCalled : uint8_t {
    hit_calls_react,
    hit_calls_find,
    hit_calls_query,
    hit_calls_allocate,
    hit_calls_make,
    hit_calls_emit,
    hit_calls_script
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HitCall {
    HitCalled called{};
    uint8_t argument_count{};
    HitRef arguments[9]{};
    HitRef result{};
};

inline constexpr HitCall hit_calls[] = {
    {hit_calls_react, 3, {{-1, 0}, {hit_units, 312}, {-1, 18}}, {-1, 0}},
    {hit_calls_script,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 1}, {-1, 214}, {-1, 338}, {-1, 18}},
     {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 65535}}, {-1, 0}},
    {hit_calls_find, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 18}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 18}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 18}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 18}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 18}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 0}}, {-1, 0}},
    {hit_calls_script,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 1}, {-1, 214}, {-1, 338}, {-1, 0}},
     {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 1}}, {-1, 0}},
    {hit_calls_script,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 1}, {-1, 214}, {-1, 338}, {-1, 1}},
     {-1, 0}},
    {hit_calls_react, 3, {{-1, 0}, {hit_units, 312}, {-1, 18}}, {-1, 0}},
    {hit_calls_script,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 1}, {-1, 214}, {-1, 338}, {-1, 18}},
     {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 18}}, {-1, 0}},
    {hit_calls_script,
     9,
     {{-1, 721},
      {-3, 0},
      {-1, 0},
      {-1, 0},
      {-1, 4},
      {-1, 1},
      {-1, 4294967013},
      {-1, 283},
      {-1, 18}},
     {-1, 0}},
    {hit_calls_react, 3, {{-1, 0}, {hit_units, 312}, {-1, 18}}, {-1, 0}},
    {hit_calls_script,
     9,
     {{-1, 721},
      {-3, 0},
      {-1, 0},
      {-1, 0},
      {-1, 4},
      {-1, 2},
      {-1, 4294967152},
      {-1, 4294966923},
      {-1, 18}},
     {-1, 0}},
    {hit_calls_react, 3, {{-1, 0}, {hit_units, 312}, {-1, 18}}, {-1, 0}},
    {hit_calls_script,
     9,
     {{-1, 721},
      {-3, 0},
      {-1, 0},
      {-1, 0},
      {-1, 4},
      {-1, 3},
      {-1, 269},
      {-1, 4294967000},
      {-1, 18}},
     {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 18}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 18}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 65535}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 100}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 20}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 20}}, {-1, 0}},
    {hit_calls_script,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 3}, {-1, 214}, {-1, 338}, {-1, 20}},
     {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 20}}, {-1, 0}},
    {hit_calls_script,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 2}, {-1, 214}, {-1, 338}, {-1, 20}},
     {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 18}}, {-1, 0}},
    {hit_calls_script,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 1}, {-1, 214}, {-1, 338}, {-1, 18}},
     {-1, 0}},
    {hit_calls_query, 3, {{hit_units, 312}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 18}}, {-1, 0}},
    {hit_calls_script,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 1}, {-1, 214}, {-1, 338}, {-1, 18}},
     {-1, 0}},
    {hit_calls_query, 3, {{hit_units, 312}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {hit_calls_allocate, 1, {{-1, 44}}, {-1, 888}},
    {hit_calls_make, 4, {{-1, 888}, {-1, 50}, {hit_definition, 620}, {-1, 3}}, {-1, 888}},
    {hit_calls_emit, 4, {{-1, 888}, {-1, 10}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 18}}, {-1, 0}},
    {hit_calls_script,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 1}, {-1, 214}, {-1, 338}, {-1, 18}},
     {-1, 0}},
    {hit_calls_query, 3, {{hit_units, 312}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {hit_calls_emit, 4, {{-1, 777}, {-1, 22}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 18}}, {-1, 0}},
    {hit_calls_script,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 1}, {-1, 214}, {-1, 338}, {-1, 18}},
     {-1, 0}},
    {hit_calls_query, 3, {{hit_units, 312}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {hit_calls_allocate, 1, {{-1, 44}}, {-1, 888}},
    {hit_calls_make, 4, {{-1, 888}, {-1, 50}, {hit_definition, 620}, {-1, 3}}, {-1, 888}},
    {hit_calls_emit, 4, {{-1, 888}, {-1, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 80}}, {-1, 0}},
    {hit_calls_query, 3, {{hit_units, 312}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {hit_calls_allocate, 1, {{-1, 44}}, {-1, 888}},
    {hit_calls_make, 4, {{-1, 888}, {-1, 50}, {hit_definition, 620}, {-1, 3}}, {-1, 888}},
    {hit_calls_emit, 4, {{-1, 888}, {-1, 50}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 78}}, {-1, 0}},
    {hit_calls_query, 3, {{hit_units, 312}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {hit_calls_allocate, 1, {{-1, 44}}, {-1, 888}},
    {hit_calls_make, 4, {{-1, 888}, {-1, 50}, {hit_definition, 620}, {-1, 3}}, {-1, 888}},
    {hit_calls_emit, 4, {{-1, 888}, {-1, 50}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {hit_calls_script,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 1}, {-1, 214}, {-1, 338}, {-1, 78}},
     {-1, 0}},
    {hit_calls_query, 3, {{hit_units, 312}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {hit_calls_emit, 4, {{-1, 888}, {-1, 25}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 77}}, {-1, 0}},
    {hit_calls_query, 3, {{hit_units, 312}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {hit_calls_emit, 4, {{-1, 778}, {-1, 50}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {hit_calls_script,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 1}, {-1, 214}, {-1, 338}, {-1, 77}},
     {-1, 0}},
    {hit_calls_query, 3, {{hit_units, 312}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {hit_calls_emit, 4, {{-1, 778}, {-1, 25}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 77}}, {-1, 0}},
    {hit_calls_query, 3, {{hit_units, 312}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 65535}}, {-1, 0}},
    {hit_calls_script,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 3}, {-1, 214}, {-1, 338}, {-1, 65535}},
     {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 0}}, {-1, 0}},
    {hit_calls_script,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 1}, {-1, 214}, {-1, 338}, {-1, 0}},
     {-1, 0}},
    {hit_calls_query, 3, {{hit_units, 312}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {hit_calls_allocate, 1, {{-1, 44}}, {-1, 888}},
    {hit_calls_make, 4, {{-1, 888}, {-1, 50}, {hit_definition, 620}, {-1, 3}}, {-1, 888}},
    {hit_calls_emit, 4, {{-1, 888}, {-1, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 1}}, {-1, 0}},
    {hit_calls_script,
     9,
     {{-1, 721}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 1}, {-1, 214}, {-1, 338}, {-1, 1}},
     {-1, 0}},
    {hit_calls_query, 3, {{hit_units, 312}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {hit_calls_allocate, 1, {{-1, 44}}, {-1, 888}},
    {hit_calls_make, 4, {{-1, 888}, {-1, 50}, {hit_definition, 620}, {-1, 3}}, {-1, 888}},
    {hit_calls_emit, 4, {{-1, 888}, {-1, 25}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {hit_calls_react, 3, {{hit_units, 624}, {hit_units, 312}, {-1, 18}}, {-1, 0}},
};
// End of reference cases xzsjyxzrwr.

/// Applies the changed bytes for a single buffer.
template <class T, class Case, class Change>
void apply_changes(T& before, const Case& row, const Change* changes, int buffer) {
    auto expected = std::as_writable_bytes(std::span(&before, 1));
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& c = changes[row.first_change + i];
        if (c.buffer == buffer) {
            OA_CHECK(c.offset < expected.size());
            if (c.offset < expected.size())
                expected[c.offset] = std::byte{c.value};
        }
    }
}

/// Checks the whole record, including the bytes that no change names.
template <class T, class Case, class Change>
void check_bytes(T before, const T& after, const Case& row, const Change* changes, int buffer) {
    apply_changes(before, row, changes, buffer);
    const auto expected = std::as_bytes(std::span(&before, 1));
    const auto actual = std::as_bytes(std::span(&after, 1));
    for (size_t i = 0; i < actual.size(); ++i) {
        if (expected[i] != actual[i])
            std::fprintf(
                stderr,
                "Buffer %d byte %zu expected %d got %d\n",
                buffer,
                i,
                std::to_integer<int>(expected[i]),
                std::to_integer<int>(actual[i])
            );
        OA_CHECK(expected[i] == actual[i]);
    }
}

struct Clearing {
    KingdomsUnit* expected{};
    bool busy{};
    uint32_t indices[3]{};
    size_t count{};
    uint32_t notified[3]{};
    size_t notifications{};

    static void clear(void* context, KingdomsUnit& unit, uint32_t slot) {
        auto& log = *static_cast<Clearing*>(context);
        OA_CHECK(&unit == log.expected);
        OA_CHECK(log.count < 3 && slot < 3);
        if (log.count < 3 && slot < 3) {
            OA_CHECK(((unit.weapons[slot].flags & 4) != 0) == log.busy);
            log.indices[log.count++] = slot;
            // These units have no traits that restrict TargetCleared to one weapon.
            auto& weapon = unit.weapons[slot];
            WeaponTarget target{};
            std::memcpy(&target, weapon.block_after_weapon, sizeof(target));
            if (target.unit_or_x == 0 && target.marker_or_z == 0x8000)
                return;
            target.unit_or_x = 0;
            target.marker_or_z = 0x8000;
            std::memcpy(weapon.block_after_weapon, &target, sizeof(target));
            log.notified[log.notifications++] = slot;
        }
    }
};

template <class Case, class Change, class Call, class Operation>
void check_transition(
    const Case& row, const Change* changes, const Call* calls_made, Operation operation, bool busy
) {
    KingdomsUnit unit{};
    unit.weapons[0].weapon = row.unit_weapon0;
    unit.weapons[1].weapon = row.unit_weapon1;
    unit.weapons[2].weapon = row.unit_weapon2;
    unit.weapons[0].flags = row.unit_flags0;
    unit.weapons[1].flags = row.unit_flags1;
    unit.weapons[2].flags = row.unit_flags2;
    const WeaponTarget targets[] = {
        {row.unit_id0, row.unit_marker0},
        {row.unit_id1, row.unit_marker1},
        {row.unit_id2, row.unit_marker2}
    };
    for (size_t i = 0; i < 3; ++i)
        std::memcpy(unit.weapons[i].block_after_weapon, &targets[i], sizeof(WeaponTarget));
    if constexpr (requires { row.unit_script; }) {
        OA_CHECK(row.definition_traits == 0);
        unit.def = 1;
        unit.script = row.unit_script;
    }
    const KingdomsUnit before = unit;
    Clearing log{&unit, busy};
    operation(unit, row.slot, TargetHooks{&log, Clearing::clear});
    check_bytes(before, unit, row, changes, row.inunit.buffer);
    if constexpr (requires { row.unit_script; }) {
        OA_CHECK(log.notifications == row.call_count);
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = calls_made[row.first_call + i];
            OA_CHECK(call.argument_count == 9);
            OA_CHECK(call.arguments[0].offset == unit.script);
            OA_CHECK(call.arguments[4].offset == 1);
            OA_CHECK(call.arguments[5].offset == log.notified[i]);
        }
    } else {
        OA_CHECK(log.notifications == 0);
        OA_CHECK(log.count == row.call_count);
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = calls_made[row.first_call + i];
            OA_CHECK(call.argument_count == 2);
            OA_CHECK(call.arguments[0].buffer == row.inunit.buffer);
            OA_CHECK(call.arguments[0].offset == 0);
            OA_CHECK(call.arguments[1].offset == log.indices[i]);
        }
    }
}

// clang-format off
// Reference cases, generated: set tzjtqqxwmv, 9 cases. Do not edit by hand.
enum TargetClearBuffer : int8_t { target_clear_unit, target_clear_definition };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TargetClearRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TargetClearCase {
    TargetClearRef subject{};
    uint32_t slot{};
    uint16_t unit_first0{};
    uint16_t unit_first1{};
    uint16_t unit_first2{};
    uint16_t unit_second0{};
    uint16_t unit_second1{};
    uint16_t unit_second2{};
    TargetClearRef unit_type_ref{};
    uint32_t unit_machine{};
    uint32_t unit_flags{};
    uint32_t definition_traits{};
    /// Index into target_clear_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into target_clear_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr TargetClearCase target_clear_cases[] = {
    {{target_clear_unit, 0}, 0u, 0u, 40472u, 16722u, 32768u, 42118u, 33083u, {target_clear_definition, 0}, 5u, 1436221206u, 1521080418u, 0, 0, 0, 0},
    {{target_clear_unit, 0}, 0u, 7u, 2090u, 42406u, 32768u, 3522u, 46996u, {target_clear_definition, 0}, 29u, 105476220u, 3799226298u, 0, 1, 0, 1},
    {{target_clear_unit, 0}, 1u, 25824u, 9u, 61754u, 25236u, 4u, 7110u, {target_clear_definition, 0}, 2u, 2986858082u, 1278173715u, 1, 3, 1, 0},
    {{target_clear_unit, 0}, 2u, 2694u, 29047u, 0u, 2545u, 6507u, 7u, {target_clear_definition, 0}, 14u, 3945813701u, 1587791926u, 4, 2, 1, 1},
    {{target_clear_unit, 0}, 2u, 60116u, 25311u, 6u, 56790u, 8229u, 3u, {target_clear_definition, 0}, 2u, 471024419u, 590884376u, 6, 3, 2, 1},
    {{target_clear_unit, 0}, 1u, 54199u, 0u, 64436u, 1544u, 32769u, 4829u, {target_clear_definition, 0}, 39u, 1986651332u, 3258693505u, 9, 1, 3, 1},
    {{target_clear_unit, 0}, 2u, 20112u, 34301u, 1u, 43007u, 19136u, 32768u, {target_clear_definition, 0}, 18u, 2150840305u, 1487767674u, 10, 1, 4, 1},
    {{target_clear_unit, 0}, 0u, 0u, 17670u, 56683u, 0u, 13586u, 57097u, {target_clear_definition, 0}, 21u, 2693095244u, 1276603926u, 11, 1, 5, 0},
    {{target_clear_unit, 0}, 1u, 9120u, 0u, 18093u, 33923u, 32768u, 24576u, {target_clear_definition, 0}, 23u, 3948831322u, 934835603u, 12, 0, 5, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TargetClearChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr TargetClearChange target_clear_changes[] = {
    {target_clear_unit, 16, 0x00},
    {target_clear_unit, 44, 0x00},
    {target_clear_unit, 46, 0x00},
    {target_clear_unit, 47, 0x80},
    {target_clear_unit, 74, 0x00},
    {target_clear_unit, 75, 0x80},
    {target_clear_unit, 72, 0x00},
    {target_clear_unit, 74, 0x00},
    {target_clear_unit, 75, 0x80},
    {target_clear_unit, 46, 0x00},
    {target_clear_unit, 72, 0x00},
    {target_clear_unit, 19, 0x80},
};
enum TargetClearCalled : uint8_t { target_clear_calls_notify };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TargetClearCall {
    TargetClearCalled called{};
    uint8_t argument_count{};
    TargetClearRef arguments[9]{};
    TargetClearRef result{};
};
inline constexpr TargetClearCall target_clear_calls[] = {
    {target_clear_calls_notify, 9, {{-1, 29}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {target_clear_calls_notify, 9, {{-1, 14}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {target_clear_calls_notify, 9, {{-1, 2}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {target_clear_calls_notify, 9, {{-1, 39}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {target_clear_calls_notify, 9, {{-1, 18}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases tzjtqqxwmv.
// clang-format on

// clang-format off
// Reference cases, generated: set hqrngjykvm, 20 cases. Do not edit by hand.
enum LiveTargetBuffer : int8_t { live_target_unit, live_target_type, live_target_game, live_target_pool };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LiveTargetRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LiveTargetCase {
    const char* name{};
    LiveTargetRef actor{};
    uint32_t slot{};
    LiveTargetRef unit_type{};
    uint32_t unit_script{};
    uint32_t unit_flags{};
    uint32_t unit_pick0{};
    uint32_t unit_pick1{};
    uint32_t unit_pick2{};
    uint32_t type_traits{};
    LiveTargetRef game_first{};
    LiveTargetRef game_last{};
    uint32_t pool_one{};
    uint32_t pool_two{};
    LiveTargetRef match{};
    LiveTargetRef result{};
    /// Index into live_target_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into live_target_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr LiveTargetCase live_target_cases[] = {
    {"inclusive last", {live_target_unit, 0}, 0u, {live_target_type, 0}, 412u, 32u, 2147483650u, 2147483648u, 2147483648u, 65536u, {live_target_pool, 0}, {live_target_pool, 624}, 16777216u, 16777216u, {live_target_game, 0}, {live_target_pool, 624}, 0, 0, 0, 0},
    {"first live", {live_target_unit, 0}, 0u, {live_target_type, 0}, 412u, 32u, 2147483649u, 2147483648u, 2147483648u, 65536u, {live_target_pool, 0}, {live_target_pool, 624}, 16777216u, 16777216u, {live_target_game, 0}, {live_target_pool, 312}, 0, 0, 0, 0},
    {"second slot", {live_target_unit, 0}, 1u, {live_target_type, 0}, 412u, 1073741856u, 2147483648u, 2147483650u, 2147483648u, 65536u, {live_target_pool, 0}, {live_target_pool, 624}, 16777216u, 16777216u, {live_target_game, 0}, {live_target_pool, 624}, 0, 0, 0, 0},
    {"third slot", {live_target_unit, 0}, 2u, {live_target_type, 0}, 412u, 2147483680u, 2147483648u, 2147483648u, 2147483650u, 65536u, {live_target_pool, 0}, {live_target_pool, 624}, 16777216u, 16777216u, {live_target_game, 0}, {live_target_pool, 624}, 0, 0, 0, 0},
    {"all slots", {live_target_unit, 0}, 1u, {live_target_type, 0}, 412u, 3221225504u, 2147483648u, 2147483650u, 2147483648u, 65536u, {live_target_pool, 0}, {live_target_pool, 624}, 16777216u, 16777216u, {live_target_game, 0}, {live_target_pool, 624}, 0, 0, 0, 0},
    {"independent", {live_target_unit, 0}, 2u, {live_target_type, 0}, 412u, 1073741856u, 2147483648u, 2147483648u, 2147483650u, 0u, {live_target_pool, 0}, {live_target_pool, 624}, 16777216u, 16777216u, {live_target_game, 0}, {live_target_pool, 624}, 0, 0, 0, 0},
    {"other selected", {live_target_unit, 0}, 2u, {live_target_type, 0}, 412u, 1073741856u, 2147483648u, 2147483648u, 2147483650u, 65536u, {live_target_pool, 0}, {live_target_pool, 624}, 16777216u, 16777216u, {live_target_game, 0}, {-1, 0}, 0, 0, 0, 0},
    {"other stale", {live_target_unit, 0}, 1u, {live_target_type, 0}, 412u, 2147483680u, 2147483648u, 2147483650u, 2147483648u, 65536u, {live_target_pool, 0}, {live_target_pool, 624}, 16777216u, 0u, {live_target_game, 0}, {-1, 0}, 0, 0, 0, 0},
    {"empty", {live_target_unit, 0}, 0u, {live_target_type, 0}, 412u, 32u, 2147483648u, 2147483648u, 2147483648u, 65536u, {live_target_pool, 0}, {live_target_pool, 624}, 16777216u, 16777216u, {live_target_game, 0}, {-1, 0}, 0, 0, 0, 0},
    {"ground", {live_target_unit, 0}, 0u, {live_target_type, 0}, 412u, 32u, 2147549186u, 2147483648u, 2147483648u, 65536u, {live_target_pool, 0}, {live_target_pool, 624}, 16777216u, 16777216u, {live_target_game, 0}, {-1, 0}, 0, 0, 0, 0},
    {"negative z", {live_target_unit, 0}, 0u, {live_target_type, 0}, 412u, 32u, 4294901762u, 2147483648u, 2147483648u, 65536u, {live_target_pool, 0}, {live_target_pool, 624}, 16777216u, 16777216u, {live_target_game, 0}, {-1, 0}, 0, 0, 0, 0},
    {"no marker", {live_target_unit, 0}, 0u, {live_target_type, 0}, 412u, 32u, 2u, 2147483648u, 2147483648u, 65536u, {live_target_pool, 0}, {live_target_pool, 624}, 16777216u, 16777216u, {live_target_game, 0}, {-1, 0}, 0, 0, 0, 0},
    {"outside pool", {live_target_unit, 0}, 0u, {live_target_type, 0}, 412u, 32u, 2147483650u, 2147483648u, 2147483648u, 65536u, {live_target_pool, 0}, {live_target_pool, 312}, 16777216u, 16777216u, {live_target_game, 0}, {-1, 0}, 0, 1, 0, 1},
    {"large id", {live_target_unit, 0}, 0u, {live_target_type, 0}, 412u, 32u, 2147549183u, 2147483648u, 2147483648u, 65536u, {live_target_pool, 0}, {live_target_pool, 624}, 16777216u, 16777216u, {live_target_game, 0}, {-1, 0}, 1, 2, 1, 1},
    {"removed", {live_target_unit, 0}, 0u, {live_target_type, 0}, 412u, 32u, 2147483650u, 2147483648u, 2147483648u, 65536u, {live_target_pool, 0}, {live_target_pool, 624}, 16777216u, 0u, {live_target_game, 0}, {-1, 0}, 3, 1, 2, 1},
    {"retiring", {live_target_unit, 0}, 0u, {live_target_type, 0}, 412u, 32u, 2147483650u, 2147483648u, 2147483648u, 65536u, {live_target_pool, 0}, {live_target_pool, 624}, 16777216u, 16781312u, {live_target_game, 0}, {-1, 0}, 4, 1, 3, 1},
    {"neighbor bit", {live_target_unit, 0}, 0u, {live_target_type, 0}, 412u, 32u, 2147483650u, 2147483648u, 2147483648u, 65536u, {live_target_pool, 0}, {live_target_pool, 624}, 16777216u, 16779264u, {live_target_game, 0}, {live_target_pool, 624}, 5, 0, 4, 0},
    {"clear second", {live_target_unit, 0}, 1u, {live_target_type, 0}, 412u, 1073741856u, 2147483648u, 2147483650u, 2147483648u, 65536u, {live_target_pool, 0}, {live_target_pool, 624}, 16777216u, 0u, {live_target_game, 0}, {-1, 0}, 5, 1, 4, 1},
    {"clear third", {live_target_unit, 0}, 2u, {live_target_type, 0}, 412u, 3221225504u, 2147483648u, 2147483648u, 2147483650u, 65536u, {live_target_pool, 0}, {live_target_pool, 624}, 16777216u, 0u, {live_target_game, 0}, {-1, 0}, 6, 1, 5, 1},
    {"unrelated trait", {live_target_unit, 0}, 2u, {live_target_type, 0}, 412u, 1073741856u, 2147483648u, 2147483648u, 2147483650u, 65535u, {live_target_pool, 0}, {live_target_pool, 624}, 16777216u, 0u, {live_target_game, 0}, {-1, 0}, 7, 1, 6, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LiveTargetChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr LiveTargetChange live_target_changes[] = {
    {live_target_unit, 16, 0x00},
    {live_target_unit, 16, 0x00},
    {live_target_unit, 17, 0x00},
    {live_target_unit, 16, 0x00},
    {live_target_unit, 16, 0x00},
    {live_target_unit, 44, 0x00},
    {live_target_unit, 72, 0x00},
    {live_target_unit, 72, 0x00},
};
enum LiveTargetCalled : uint8_t { live_target_calls_script };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LiveTargetCall {
    LiveTargetCalled called{};
    uint8_t argument_count{};
    LiveTargetRef arguments[9]{};
    LiveTargetRef result{};
};
inline constexpr LiveTargetCall live_target_calls[] = {
    {live_target_calls_script, 9, {{-1, 412}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {live_target_calls_script, 9, {{-1, 412}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {live_target_calls_script, 9, {{-1, 412}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {live_target_calls_script, 9, {{-1, 412}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {live_target_calls_script, 9, {{-1, 412}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {live_target_calls_script, 9, {{-1, 412}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {live_target_calls_script, 9, {{-1, 412}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases hqrngjykvm.

// Reference cases, generated: set thrvhqvskn, 25 cases. Do not edit by hand.
enum StoreTargetBuffer : int8_t { store_target_unit, store_target_other, store_target_definition };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StoreTargetRef {
    int8_t buffer{};
    int64_t offset{};
};
struct StoreTargetCase {
    StoreTargetRef caster{};
    StoreTargetRef enemy{};
    uint32_t slot{};
    StoreTargetRef unit_definition{};
    uint32_t unit_flags{};
    uint32_t unit_dirty{};
    uint32_t unit_target0{};
    uint32_t unit_target1{};
    uint32_t unit_target2{};
    uint16_t other_id{};
    uint32_t definition_traits{};
    /// Index into store_target_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr StoreTargetCase store_target_cases[] = {
    {{store_target_unit, 0}, {store_target_other, 0}, 0u, {store_target_definition, 0}, 1073741823u, 4294967295u, 3203347268u, 269488144u, 2244148973u, 4660u, 4294901759u, 0, 6},
    {{store_target_unit, 0}, {store_target_other, 0}, 1u, {store_target_definition, 0}, 1073741823u, 4294967295u, 3203347268u, 269488144u, 2244148973u, 4660u, 4294901759u, 6, 6},
    {{store_target_unit, 0}, {store_target_other, 0}, 2u, {store_target_definition, 0}, 1073741823u, 4294967295u, 3203347268u, 269488144u, 2244148973u, 4660u, 4294901759u, 12, 6},
    {{store_target_unit, 0}, {store_target_other, 0}, 0u, {store_target_definition, 0}, 2147483647u, 4294967295u, 3203347268u, 269488144u, 2244148973u, 32768u, 4294901759u, 18, 6},
    {{store_target_unit, 0}, {store_target_other, 0}, 1u, {store_target_definition, 0}, 2147483647u, 4294967295u, 3203347268u, 269488144u, 2244148973u, 32768u, 4294901759u, 24, 6},
    {{store_target_unit, 0}, {store_target_other, 0}, 2u, {store_target_definition, 0}, 2147483647u, 4294967295u, 3203347268u, 269488144u, 2244148973u, 32768u, 4294901759u, 30, 6},
    {{store_target_unit, 0}, {store_target_other, 0}, 0u, {store_target_definition, 0}, 3221225471u, 4294967295u, 3203347268u, 269488144u, 2244148973u, 65535u, 4294901759u, 36, 6},
    {{store_target_unit, 0}, {store_target_other, 0}, 1u, {store_target_definition, 0}, 3221225471u, 4294967295u, 3203347268u, 269488144u, 2244148973u, 65535u, 4294901759u, 42, 6},
    {{store_target_unit, 0}, {store_target_other, 0}, 2u, {store_target_definition, 0}, 3221225471u, 4294967295u, 3203347268u, 269488144u, 2244148973u, 65535u, 4294901759u, 48, 6},
    {{store_target_unit, 0}, {store_target_other, 0}, 0u, {store_target_definition, 0}, 4294967295u, 4294967295u, 3203347268u, 269488144u, 2244148973u, 0u, 4294901759u, 54, 6},
    {{store_target_unit, 0}, {store_target_other, 0}, 1u, {store_target_definition, 0}, 4294967295u, 4294967295u, 3203347268u, 269488144u, 2244148973u, 0u, 4294901759u, 60, 6},
    {{store_target_unit, 0}, {store_target_other, 0}, 2u, {store_target_definition, 0}, 4294967295u, 4294967295u, 3203347268u, 269488144u, 2244148973u, 0u, 4294901759u, 66, 6},
    {{store_target_unit, 0}, {store_target_other, 0}, 0u, {store_target_definition, 0}, 1073741823u, 4294967295u, 3203347268u, 269488144u, 2244148973u, 4660u, 4294901761u, 72, 6},
    {{store_target_unit, 0}, {store_target_other, 0}, 1u, {store_target_definition, 0}, 1073741823u, 4294967295u, 3203347268u, 269488144u, 2244148973u, 4660u, 4294901761u, 78, 0},
    {{store_target_unit, 0}, {store_target_other, 0}, 2u, {store_target_definition, 0}, 1073741823u, 4294967295u, 3203347268u, 269488144u, 2244148973u, 4660u, 4294901761u, 78, 0},
    {{store_target_unit, 0}, {store_target_other, 0}, 0u, {store_target_definition, 0}, 2147483647u, 32964608u, 3203347268u, 269488144u, 2244148973u, 32768u, 4294901761u, 78, 0},
    {{store_target_unit, 0}, {store_target_other, 0}, 1u, {store_target_definition, 0}, 2147483647u, 32964608u, 3203347268u, 269488144u, 2244148973u, 32768u, 4294901761u, 78, 6},
    {{store_target_unit, 0}, {store_target_other, 0}, 2u, {store_target_definition, 0}, 2147483647u, 32964608u, 3203347268u, 269488144u, 2244148973u, 32768u, 4294901761u, 84, 0},
    {{store_target_unit, 0}, {store_target_other, 0}, 0u, {store_target_definition, 0}, 3221225471u, 2863289685u, 3203347268u, 269488144u, 2244148973u, 65535u, 4294901761u, 84, 0},
    {{store_target_unit, 0}, {store_target_other, 0}, 1u, {store_target_definition, 0}, 3221225471u, 2863289685u, 3203347268u, 269488144u, 2244148973u, 65535u, 4294901761u, 84, 0},
    {{store_target_unit, 0}, {store_target_other, 0}, 2u, {store_target_definition, 0}, 3221225471u, 2863289685u, 3203347268u, 269488144u, 2244148973u, 65535u, 4294901761u, 84, 5},
    {{store_target_unit, 0}, {store_target_other, 0}, 0u, {store_target_definition, 0}, 4294967295u, 0u, 3203347268u, 269488144u, 2244148973u, 0u, 4294901761u, 89, 4},
    {{store_target_unit, 0}, {store_target_other, 0}, 1u, {store_target_definition, 0}, 4294967295u, 0u, 3203347268u, 269488144u, 2244148973u, 0u, 4294901761u, 93, 4},
    {{store_target_unit, 0}, {store_target_other, 0}, 2u, {store_target_definition, 0}, 4294967295u, 0u, 3203347268u, 269488144u, 2244148973u, 0u, 4294901761u, 97, 4},
    {{store_target_unit, 0}, {store_target_other, 0}, 1u, {store_target_definition, 0}, 1073741824u, 4294967295u, 2779096485u, 2147484109u, 2779096485u, 461u, 65536u, 101, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StoreTargetChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr StoreTargetChange store_target_changes[] = {
    {store_target_unit, 16, 0x34},
    {store_target_unit, 17, 0x12},
    {store_target_unit, 18, 0x00},
    {store_target_unit, 19, 0x80},
    {store_target_unit, 210, 0x08},
    {store_target_unit, 211, 0xfe},
    {store_target_unit, 44, 0x34},
    {store_target_unit, 45, 0x12},
    {store_target_unit, 46, 0x00},
    {store_target_unit, 47, 0x80},
    {store_target_unit, 210, 0x08},
    {store_target_unit, 211, 0xfe},
    {store_target_unit, 72, 0x34},
    {store_target_unit, 73, 0x12},
    {store_target_unit, 74, 0x00},
    {store_target_unit, 75, 0x80},
    {store_target_unit, 210, 0x08},
    {store_target_unit, 211, 0xfe},
    {store_target_unit, 16, 0x00},
    {store_target_unit, 17, 0x80},
    {store_target_unit, 18, 0x00},
    {store_target_unit, 19, 0x80},
    {store_target_unit, 210, 0x08},
    {store_target_unit, 211, 0xfe},
    {store_target_unit, 44, 0x00},
    {store_target_unit, 45, 0x80},
    {store_target_unit, 46, 0x00},
    {store_target_unit, 47, 0x80},
    {store_target_unit, 210, 0x08},
    {store_target_unit, 211, 0xfe},
    {store_target_unit, 72, 0x00},
    {store_target_unit, 73, 0x80},
    {store_target_unit, 74, 0x00},
    {store_target_unit, 75, 0x80},
    {store_target_unit, 210, 0x08},
    {store_target_unit, 211, 0xfe},
    {store_target_unit, 16, 0xff},
    {store_target_unit, 17, 0xff},
    {store_target_unit, 18, 0x00},
    {store_target_unit, 19, 0x80},
    {store_target_unit, 210, 0x08},
    {store_target_unit, 211, 0xfe},
    {store_target_unit, 44, 0xff},
    {store_target_unit, 45, 0xff},
    {store_target_unit, 46, 0x00},
    {store_target_unit, 47, 0x80},
    {store_target_unit, 210, 0x08},
    {store_target_unit, 211, 0xfe},
    {store_target_unit, 72, 0xff},
    {store_target_unit, 73, 0xff},
    {store_target_unit, 74, 0x00},
    {store_target_unit, 75, 0x80},
    {store_target_unit, 210, 0x08},
    {store_target_unit, 211, 0xfe},
    {store_target_unit, 16, 0x00},
    {store_target_unit, 17, 0x00},
    {store_target_unit, 18, 0x00},
    {store_target_unit, 19, 0x80},
    {store_target_unit, 210, 0x08},
    {store_target_unit, 211, 0xfe},
    {store_target_unit, 44, 0x00},
    {store_target_unit, 45, 0x00},
    {store_target_unit, 46, 0x00},
    {store_target_unit, 47, 0x80},
    {store_target_unit, 210, 0x08},
    {store_target_unit, 211, 0xfe},
    {store_target_unit, 72, 0x00},
    {store_target_unit, 73, 0x00},
    {store_target_unit, 74, 0x00},
    {store_target_unit, 75, 0x80},
    {store_target_unit, 210, 0x08},
    {store_target_unit, 211, 0xfe},
    {store_target_unit, 16, 0x34},
    {store_target_unit, 17, 0x12},
    {store_target_unit, 18, 0x00},
    {store_target_unit, 19, 0x80},
    {store_target_unit, 210, 0x08},
    {store_target_unit, 211, 0xfe},
    {store_target_unit, 44, 0x00},
    {store_target_unit, 45, 0x80},
    {store_target_unit, 46, 0x00},
    {store_target_unit, 47, 0x80},
    {store_target_unit, 210, 0x00},
    {store_target_unit, 211, 0x00},
    {store_target_unit, 72, 0xff},
    {store_target_unit, 73, 0xff},
    {store_target_unit, 74, 0x00},
    {store_target_unit, 75, 0x80},
    {store_target_unit, 210, 0x08},
    {store_target_unit, 16, 0x00},
    {store_target_unit, 17, 0x00},
    {store_target_unit, 18, 0x00},
    {store_target_unit, 19, 0x80},
    {store_target_unit, 44, 0x00},
    {store_target_unit, 45, 0x00},
    {store_target_unit, 46, 0x00},
    {store_target_unit, 47, 0x80},
    {store_target_unit, 72, 0x00},
    {store_target_unit, 73, 0x00},
    {store_target_unit, 74, 0x00},
    {store_target_unit, 75, 0x80},
    {store_target_unit, 210, 0x08},
    {store_target_unit, 211, 0xfe},
};
// End of reference cases thrvhqvskn.
// clang-format on

template <class Call, auto Notify>
struct TargetNotice {
    std::span<const Call> calls;
    const KingdomsUnit& unit;
    const KingdomsUnit& expected;

    static void
    run(void* data,
        oa_ref32 script,
        const char* name,
        int32_t a,
        int32_t b,
        int32_t c,
        int32_t d,
        int32_t e,
        int32_t f,
        int32_t g) {
        auto& state = *static_cast<TargetNotice*>(data);
        OA_CHECK(!state.calls.empty());
        if (state.calls.empty())
            return;
        const auto call = state.calls.front();
        state.calls = state.calls.subspan(1);
        OA_CHECK(std::memcmp(&state.unit, &state.expected, sizeof(KingdomsUnit)) == 0);
        OA_CHECK(call.called == Notify && call.argument_count == 9);
        OA_CHECK(call.arguments[0].offset == script);
        OA_CHECK(std::string_view(name) == "TargetCleared");
        const int32_t args[] = {a, b, c, d, e, f, g};
        for (std::size_t i = 0; i < std::size(args); ++i)
            OA_CHECK(call.arguments[i + 2].offset == args[i]);
    }
};

void check_store_target() {
    for (const auto& row : store_target_cases) {
        KingdomsUnit unit, other;
        std::memset(&unit, 0xa5, sizeof unit);
        std::memset(&other, 0xa5, sizeof other);
        unit.def = 1;
        unit.flags = row.unit_flags;
        unit.dirty_bits = row.unit_dirty;
        other.slot_index = row.other_id;
        const uint32_t words[] = {row.unit_target0, row.unit_target1, row.unit_target2};
        for (size_t i = 0; i < std::size(words); ++i) {
            auto target = read_target(unit.weapons[i]);
            target.unit_or_x = static_cast<int16_t>(words[i]);
            target.marker_or_z = static_cast<uint16_t>(words[i] >> 16);
            std::memcpy(unit.weapons[i].block_after_weapon, &target, sizeof target);
        }
        KingdomsUnitDef definitions[2]{};
        definitions[1].trait_flags = row.definition_traits;
        ShotEnv env{};
        env.definitions = {definitions, 2};
        const auto before = unit;
        const auto target_before = other;
        sim_set_weapon_target(env, unit, other, row.slot);
        check_bytes(before, unit, row, store_target_changes, store_target_unit);
        check_bytes(target_before, other, row, store_target_changes, store_target_other);
    }
}

void check_clear_target() {
    for (const auto& row : target_clear_cases) {
        KingdomsUnit unit;
        std::memset(&unit, 0xa5, sizeof unit);
        unit.def = 1;
        unit.script = row.unit_machine;
        unit.flags = row.unit_flags;
        const uint16_t first[] = {row.unit_first0, row.unit_first1, row.unit_first2};
        const uint16_t second[] = {row.unit_second0, row.unit_second1, row.unit_second2};
        for (std::size_t i = 0; i < 3; ++i) {
            WeaponTarget target{};
            auto& bytes = unit.weapons[i].block_after_weapon;
            std::memcpy(&target, bytes, sizeof target);
            target.unit_or_x = std::bit_cast<int16_t>(first[i]);
            target.marker_or_z = second[i];
            std::memcpy(bytes, &target, sizeof target);
        }
        auto expected = unit;
        for (const auto& change :
             std::span{target_clear_changes}.subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == target_clear_unit);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        TargetNotice<TargetClearCall, target_clear_calls_notify> notice{
            std::span{target_clear_calls}.subspan(row.first_call, row.call_count), unit, expected
        };
        KingdomsUnitDef defs[2]{};
        defs[1].trait_flags = row.definition_traits;
        ShotEnv env{};
        env.definitions = {defs, 2};
        env.calls.context = &notice;
        env.calls.run_script = decltype(notice)::run;
        sim_clear_weapon_target(env, unit, row.slot);
        OA_CHECK(notice.calls.empty());
        OA_CHECK(std::memcmp(&unit, &expected, sizeof unit) == 0);
        sim_clear_weapon_target({}, unit, row.slot);
        OA_CHECK(std::memcmp(&unit, &expected, sizeof unit) == 0);
    }
}

void check_live_target() {
    for (const auto& row : live_target_cases) {
        KingdomsUnit pool[3]{};
        pool[1].flags = row.pool_one;
        pool[2].flags = row.pool_two;
        KingdomsUnit unit{};
        unit.def = 1;
        unit.script = row.unit_script;
        unit.flags = row.unit_flags;
        const uint32_t picks[] = {row.unit_pick0, row.unit_pick1, row.unit_pick2};
        for (size_t i = 0; i < std::size(picks); ++i) {
            const WeaponTarget target{
                static_cast<int16_t>(picks[i]), static_cast<uint16_t>(picks[i] >> 16)
            };
            std::memcpy(unit.weapons[i].block_after_weapon, &target, sizeof target);
        }
        auto expected = unit;
        for (const auto& change :
             std::span{live_target_changes}.subspan(row.first_change, row.change_count)) {
            OA_CHECK(change.buffer == live_target_unit);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        TargetNotice<LiveTargetCall, live_target_calls_script> notice{
            std::span{live_target_calls}.subspan(row.first_call, row.call_count), unit, expected
        };
        KingdomsUnitDef defs[2]{};
        defs[1].trait_flags = row.type_traits;
        ShotEnv env{};
        env.definitions = {defs, 2};
        env.units = {pool, pool + row.game_last.offset / 312};
        env.calls.context = &notice;
        env.calls.run_script = decltype(notice)::run;
        auto* result = sim_weapon_target(env, unit, row.slot);
        OA_CHECK(
            result ==
            (row.result.buffer == live_target_pool ? pool + row.result.offset / 312 : nullptr)
        );
        OA_CHECK(notice.calls.empty());
        OA_CHECK(std::memcmp(&unit, &expected, sizeof unit) == 0);
    }
}

void check_targets() {
    for (const auto& row : busy_cases)
        check_transition(row, busy_changes, busy_calls, sim_set_weapon_busy, true);
    for (const auto& row : ready_cases)
        check_transition(row, ready_changes, ready_calls, sim_clear_weapon_busy, false);
    for (const auto& row : busy_notify_cases)
        check_transition(row, busy_notify_changes, busy_notify_calls, sim_set_weapon_busy, true);
    for (const auto& row : ready_notify_cases)
        check_transition(
            row, ready_notify_changes, ready_notify_calls, sim_clear_weapon_busy, false
        );
    for (const auto& row : holds_cases) {
        KingdomsUnit unit{}, other{};
        other.slot_index = row.other_slot;
        const WeaponTarget targets[] = {
            {row.unit_id0, row.unit_mark0},
            {row.unit_id1, row.unit_mark1},
            {row.unit_id2, row.unit_mark2}
        };
        for (size_t i = 0; i < 3; ++i)
            std::memcpy(unit.weapons[i].block_after_weapon, &targets[i], sizeof(WeaponTarget));
        OA_CHECK(sim_weapon_slot_holds_id(unit, other) == row.result);
    }
}

struct Match {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    // The last two records are alive but lie beyond the inclusive end of the pool.
    std::array<KingdomsUnit, 5> units{};
    KingdomsUnitDef definition{};
    orders::KingdomsOrder nodes[4]{};
    uint8_t used[4]{};
    orders::OrderStore store{nodes, used, 4, 1};
    orders::ScriptKind script{};
    orders::OrderQueueEnv queue{};
    orders::OrderPieceEnv pieces{};
    orders::BuilderSquadHooks reactions{};
    uint32_t random{};
    uint8_t paralysis{8};
    int finds{};
    int issues{};

    Match() {
        queue.game = game.get();
        queue.units = units.data();
        queue.unit_count = 3;
        queue.random_state = &random;
        queue.orders = &store;
        pieces.queue = &queue;
        reactions.pieces = &pieces;
        game->local_seat = 5;
        game->unit_array_begin = 1000;
        queue.hooks.context = this;
        queue.hooks.unit_definition = [](void* p, oa_ref32 def) -> const KingdomsUnitDef* {
            OA_CHECK(def == 1);
            return &static_cast<Match*>(p)->definition;
        };
        queue.hooks.player_from_ref = [](void* p, oa_ref32 seat) {
            OA_CHECK(seat == 1);
            return &static_cast<Match*>(p)->game->players[0];
        };
        queue.hooks.kind_for_name = [](void* p, const char* name) {
            auto& m = *static_cast<Match*>(p);
            OA_CHECK(std::string_view(name) == "paralyze");
            ++m.finds;
            return m.paralysis;
        };
        queue.hooks.script_at = [](void* p, uint8_t kind) -> const orders::ScriptKind* {
            auto& m = *static_cast<Match*>(p);
            OA_CHECK(kind == m.paralysis);
            ++m.issues;
            return &m.script;
        };
    }
};

void check_paralysis() {
    for (const auto& row : paralyze_cases) {
        Match m{};
        auto& unit = m.units[1];
        unit.flags = row.unit_flags;
        unit.seat = 1;
        unit.def = 1;
        unit.node_list = row.unit_head.buffer == paralyze_order ? 1 : 0;
        m.game->players[0].occupied = row.seat_occupied;
        m.game->players[0].status = row.seat_status;
        m.definition.trait_flags = row.definition_traits;
        m.nodes[1].kind = row.order_kind;
        m.nodes[1].count = row.order_count;
        m.used[1] = static_cast<uint8_t>(unit.node_list);
        if (std::string_view(row.name) == "miss")
            m.paralysis = 0;
        const auto before = m.nodes[1];
        const KingdomsUnit original = unit;
        sim_apply_paralyze(m.queue, unit, row.ticks);
        check_bytes(before, m.nodes[1], row, paralyze_changes, paralyze_order);
        OA_CHECK(m.finds + m.issues == static_cast<int>(row.call_count));
        if (row.call_count) {
            OA_CHECK(m.finds == 1);
            OA_CHECK(paralyze_calls[row.first_call].called == paralyze_calls_find);
        }
        if (row.call_count == 2) {
            const auto& issue = paralyze_calls[row.first_call + 1];
            OA_CHECK(issue.called == paralyze_calls_issue);
            OA_CHECK(m.issues == 1);
            OA_CHECK(unit.node_list == 2);
            const auto& added = m.nodes[2];
            OA_CHECK(added.kind == issue.arguments[0].offset);
            OA_CHECK(added.next == original.node_list);
            OA_CHECK(added.target == issue.arguments[3].offset);
            OA_CHECK(static_cast<uint32_t>(added.count) == issue.arguments[5].offset);
            OA_CHECK(added.extra == issue.arguments[6].offset);
        } else {
            check_bytes(original, unit, row, paralyze_changes, paralyze_unit);
        }
    }
}

/// Checks the writes made when the order queue handles the request itself.
void check_new_orders() {
    for (const auto& row : enqueue_cases) {
        Match m{};
        auto& unit = m.units[1];
        unit.flags = row.units_flags;
        unit.seat = 1;
        unit.def = 1;
        unit.node_list = row.units_head.buffer == enqueue_orders ? 1 : 0;
        m.game->players[0].occupied = row.seat_occupied;
        m.game->players[0].status = row.seat_status;
        m.game->sim_tick = row.game_tick;
        m.definition.trait_flags = row.definition_traits;
        m.script.handler = row.kinds_handler;
        m.script.marks = row.kinds_marks;
        m.nodes[1].kind = row.orders_kind;
        m.nodes[1].count = row.orders_count;
        m.used[1] = static_cast<uint8_t>(unit.node_list);
        std::array<KingdomsUnit, 2> units{m.units[0], unit};
        if (unit.node_list)
            units[1].node_list = row.game_order_base + static_cast<uint32_t>(row.units_head.offset);
        std::array<orders::KingdomsOrder, 3> nodes{m.nodes[0], m.nodes[1], m.nodes[2]};
        apply_changes(units, row, enqueue_changes, enqueue_units);
        apply_changes(nodes, row, enqueue_changes, enqueue_orders);

        sim_apply_paralyze(m.queue, unit, row.ticks);
        OA_CHECK(m.finds == 1 && m.issues == 1);
        OA_CHECK(row.call_count == 2);
        OA_CHECK(enqueue_calls[row.first_call].called == enqueue_calls_find);
        const auto& allocation = enqueue_calls[row.first_call + 1];
        OA_CHECK(allocation.called == enqueue_calls_alloc);
        OA_CHECK(
            allocation.arguments[0].offset == static_cast<int64_t>(sizeof(orders::KingdomsOrder))
        );
        OA_CHECK(allocation.result.buffer == enqueue_orders);
        OA_CHECK(
            allocation.result.offset ==
            static_cast<int64_t>(unit.node_list * sizeof(orders::KingdomsOrder))
        );

        // The store uses slot numbers, and the match supplies the unit pool's base.
        const auto order_slot = [&](uint32_t ref) -> uint32_t {
            if (!ref)
                return 0;
            const uint32_t offset = ref - row.game_order_base;
            OA_CHECK(offset % sizeof(orders::KingdomsOrder) == 0);
            return static_cast<uint32_t>(offset / sizeof(orders::KingdomsOrder));
        };
        units[1].node_list = order_slot(units[1].node_list);
        auto& added = nodes[2];
        added.self = order_slot(added.self);
        added.next = order_slot(added.next);
        added.bound = m.game->unit_array_begin + (added.bound - row.game_unit_base);
        // The queue dispatches directly and leaves both method tokens empty.
        added.method = 0;
        added.callback_method = 0;
        OA_CHECK(std::memcmp(units.data(), m.units.data(), sizeof(units)) == 0);
        OA_CHECK(std::memcmp(nodes.data(), m.nodes, sizeof(nodes)) == 0);
    }
}

struct HitScene {
    Match match{};
    HitEnv env{match.queue, match.reactions};
    calls::PieceMachine machine{};
    calls::ScriptPiece piece{};
    calls::ScriptVertex vertices[2]{{11, 22, -33}, {55, 77, -99}};
    const HitCase& row;
    uint32_t cursor{};

    const HitCall& next(HitCalled expected) {
        if (cursor >= row.call_count) {
            std::fprintf(stderr, "%s unexpected call %d\n", row.name, static_cast<int>(expected));
            OA_CHECK(cursor < row.call_count);
            static constexpr HitCall missing{};
            return missing;
        }
        const auto& call = hit_calls[row.first_call + cursor++];
        OA_CHECK(call.called == expected);
        return call;
    }

    explicit HitScene(const HitCase& input) : row(input) {
        match.units[0].flags = row.units_reserved;
        match.units[3].flags = row.units_outside;
        match.units[4].flags = row.units_beyond;
        match.nodes[1].kind = row.order_kind;
        match.nodes[1].count = row.order_count;
        auto& unit = match.units[1];
        unit.node_list = row.units_head.buffer == hit_order ? 1 : 0;
        match.used[1] = static_cast<uint8_t>(unit.node_list);
        unit.credit_state = row.units_state;
        unit.seat = 1;
        unit.def = 1;
        unit.script_machine = 6;
        unit.script = row.units_script;
        unit.health = row.units_health;
        unit.build_remaining = std::bit_cast<float>(row.units_build);
        unit.flags = row.units_flags;
        unit.credit_unit = row.units_credit;
        unit.credit_seat = row.units_creditseat;
        match.units[2].flags = row.units_attacker;
        match.units[2].seat_byte = row.units_fromseat;
        match.units[2].seat = 1;
        match.game->players[0].occupied = row.seat_occupied;
        match.game->players[0].status = row.seat_status;
        match.definition.max_damage = row.definition_maximum;
        machine.spray_emitter = row.machine_emitter;
        piece.vertices = 12;
        env.blood = row.options_blood;
        match.reactions.context = this;
        match.reactions.notify_unit = [](void* p, KingdomsUnit& self, int32_t code) {
            auto& scene = *static_cast<HitScene*>(p);
            const auto& call = scene.next(hit_calls_react);
            OA_CHECK(code == 16);
            OA_CHECK(&self == &scene.match.units[1]);
            OA_CHECK(self.attach_extra == 240);
            OA_CHECK(self.credit_state == scene.row.units_state);
            OA_CHECK(self.credit_unit == scene.row.units_credit);
            OA_CHECK(call.arguments[1].offset == 312);
            OA_CHECK(call.arguments[2].offset == static_cast<uint16_t>(scene.row.record_amount));
        };
        match.reactions.unit_definition = [](void* p,
                                             const KingdomsUnit&) -> const KingdomsUnitDef* {
            return &static_cast<HitScene*>(p)->match.definition;
        };
        match.reactions.unit_owner = [](void* p, const KingdomsUnit&) {
            return &static_cast<HitScene*>(p)->match.game->players[0];
        };
        env.scripts.context = this;
        env.scripts.start_named_script = [](void* p,
                                            oa_ref32 script,
                                            const char* name,
                                            oa_ref32 callback,
                                            int32_t run,
                                            int32_t count,
                                            int32_t first,
                                            int32_t second,
                                            int32_t third,
                                            int32_t fourth) {
            const auto& call = static_cast<HitScene*>(p)->next(hit_calls_script);
            const auto& args = call.arguments;
            OA_CHECK(script == args[0].offset);
            OA_CHECK(std::string_view(name) == "HitByWeapon");
            OA_CHECK(callback == args[2].offset);
            OA_CHECK(run == args[3].offset);
            OA_CHECK(count == args[4].offset);
            OA_CHECK(first == args[5].offset);
            OA_CHECK(static_cast<uint32_t>(second) == args[6].offset);
            OA_CHECK(static_cast<uint32_t>(third) == args[7].offset);
            OA_CHECK(fourth == args[8].offset);
            return static_cast<int32_t>(call.result.offset);
        };
        env.scripts.query_script = [](void* p,
                                      oa_ref32 script,
                                      const char* name,
                                      int32_t* piece_index,
                                      int32_t* second,
                                      int32_t* third,
                                      int32_t* fourth) {
            auto& scene = *static_cast<HitScene*>(p);
            const auto& call = scene.next(hit_calls_query);
            OA_CHECK(script == scene.row.units_script);
            OA_CHECK(std::string_view(name) == "QueryBlood");
            OA_CHECK(*piece_index == -1 && !second && !third && !fourth);
            if (call.result.offset)
                *piece_index = 0;
            return 1;
        };
        env.scripts.refresh_piece_transforms = [](void* p, KingdomsUnit* self) {
            OA_CHECK(self == &static_cast<HitScene*>(p)->match.units[1]);
        };
        env.scripts.resolve_vertices = [](void* p, oa_ref32 ref) -> const calls::ScriptVertex* {
            OA_CHECK(ref == 12);
            return static_cast<HitScene*>(p)->vertices;
        };
        env.calls.context = this;
        env.calls.model = [](void* p, oa_ref32 ref) {
            auto& scene = *static_cast<HitScene*>(p);
            OA_CHECK(ref == 6);
            return HitModel{&scene.machine, &scene.piece};
        };
        env.effects.context = this;
        env.effects.make_emitter =
            [](void* p, uint32_t capacity, const KingdomsUnitDef& def, uint32_t colours) {
                auto& scene = *static_cast<HitScene*>(p);
                const auto& storage = scene.next(hit_calls_allocate);
                OA_CHECK(storage.arguments[0].offset == 44);
                const auto& call = scene.next(hit_calls_make);
                OA_CHECK(storage.result.offset == call.arguments[0].offset);
                OA_CHECK(capacity == call.arguments[1].offset);
                OA_CHECK(&def == &scene.match.definition);
                OA_CHECK(call.arguments[2].buffer == hit_definition);
                OA_CHECK(call.arguments[2].offset == offsetof(KingdomsUnitDef, blood_1));
                OA_CHECK(colours == call.arguments[3].offset);
                return static_cast<oa_ref32>(call.result.offset);
            };
        env.calls.emit = [](void* p,
                            oa_ref32 emitter,
                            int32_t count,
                            const map::CellPoint& point,
                            const map::CellPoint& direction) {
            auto& scene = *static_cast<HitScene*>(p);
            const auto& call = scene.next(hit_calls_emit);
            OA_CHECK(emitter == scene.machine.spray_emitter);
            OA_CHECK(emitter == call.arguments[0].offset);
            OA_CHECK(count == call.arguments[1].offset);
            OA_CHECK(point.x == 11 && point.y == 22 && point.z == 33);
            OA_CHECK(direction.x == 44 && direction.y == 55 && direction.z == 66);
        };
    }

    void run() {
        const HitRecord record{
            8,
            row.record_target,
            row.record_source,
            row.record_amount,
            row.record_direction,
            row.record_kind
        };
        const auto before = match.units;
        const auto old_machine = machine;
        const auto old_order = match.nodes[1];
        net_handle_weapon_hit(env, record);
        if (match.finds) {
            OA_CHECK(match.finds == 1);
            next(hit_calls_find);
        }
        OA_CHECK(match.issues == 0);
        check_bytes(old_order, match.nodes[1], row, hit_changes, hit_order);
        OA_CHECK(cursor == row.call_count);
        // Stored unit references are one-based in combat. Compare the corresponding pool addresses.
        auto after = match.units;
        for (auto& unit : after) {
            if (unit.credit_unit != 0 && unit.credit_unit <= after.size())
                unit.credit_unit = row.game_base + (unit.credit_unit - 1) * 312;
        }
        check_bytes(before, after, row, hit_changes, hit_units);
        check_bytes(old_machine, machine, row, hit_changes, hit_machine);
    }
};

#ifndef _WIN32
/// Checks the named failure at an invalid match boundary in a child process.
template <class Action>
void check_failure(const char* expected, Action action) {
    int fds[2]{};
    const int opened = pipe(fds);
    OA_CHECK(opened == 0);
    if (opened != 0)
        return;
    std::fflush(nullptr);
    const auto child = fork();
    if (!child) {
        close(fds[0]);
        dup2(fds[1], STDERR_FILENO);
        close(fds[1]);
        action();
        _exit(0);
    }
    close(fds[1]);
    OA_CHECK(child > 0);
    if (child > 0) {
        char text[128]{};
        const auto n = read(fds[0], text, sizeof(text) - 1);
        OA_CHECK(n > 0);
        OA_CHECK(std::string_view(text) == expected);
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    }
    close(fds[0]);
}

void check_missing_state() {
    check_failure("not implemented: order head\n", [] {
        Match m{};
        auto& unit = m.units[1];
        unit.flags = 16777216;
        unit.seat = 1;
        unit.def = 1;
        m.game->players[0].occupied = 1;
        m.game->players[0].status = 1;
        m.store.capacity = 3;
        unit.node_list = 3;
        m.nodes[3].kind = 8;
        sim_apply_paralyze(m.queue, unit, 16);
    });
    check_failure("not implemented: weapon slot\n", [] {
        KingdomsUnit unit{};
        sim_set_weapon_target({}, unit, unit, 3);
    });
    check_failure("not implemented: sim_clear_weapon_target\n", [] {
        KingdomsUnit unit{};
        unit.weapons[1].weapon = 1;
        sim_set_weapon_busy(unit, 1, {});
    });
}
#endif

} // namespace

int main() {
#ifndef _WIN32
    check_missing_state();
#endif
    check_store_target();
    check_clear_target();
    check_live_target();
    check_targets();
    check_paralysis();
    check_new_orders();
    for (const auto& row : hit_cases)
        HitScene(row).run();
    return oa::test::check_exit_status();
}
