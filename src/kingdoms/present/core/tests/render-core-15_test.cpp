// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Display factory, texture formats, cursor lifetime, mode changes, frame copies and bitmap capture.
#include "oa/kingdoms/present/core.hpp"
#include "oa/base/bytes.hpp"
#include "oa/present/drawing/bitmap.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <span>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif
namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present::core;

// clang-format off
// Reference cases, generated: set gsmsxmytkr, 15 cases. Do not edit by hand.
enum ChangeFlagBuffer : int8_t { change_flag_backend, change_flag_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChangeFlagRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ChangeFlagCase {
    ChangeFlagRef self{};
    uint32_t flag{};
    ChangeFlagRef backend_table{};
    uint32_t backend_instance{};
    uint32_t backend_window{};
    uint32_t backend_width{};
    uint32_t backend_height{};
    uint32_t backend_depth{};
    uint8_t backend_full{};
    uint32_t backend_mode{};
    uint8_t backend_extended{};
    uint32_t backend_cursor{};
    uint32_t exchange_fn{};
    uint32_t signal_fn{};
    uint32_t wait_fn{};
    uint32_t owner{};
    uint32_t event{};
    uint32_t result{};
    /// Index into change_flag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into change_flag_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ChangeFlagCase change_flag_cases[] = {
    {{change_flag_backend, 0}, 0u, {change_flag_table, 0}, 57u, 74u, 800u, 600u, 16u, 0u, 15u, 118u, 57u, 132608u, 132640u, 132672u, 0u, 83u, 4864u, 0, 2, 0, 8},
    {{change_flag_backend, 0}, 1u, {change_flag_table, 0}, 57u, 74u, 800u, 600u, 16u, 0u, 15u, 118u, 58u, 132608u, 132640u, 132672u, 0u, 83u, 4864u, 2, 2, 8, 8},
    {{change_flag_backend, 0}, 2u, {change_flag_table, 0}, 57u, 74u, 800u, 600u, 16u, 0u, 15u, 118u, 59u, 132608u, 132640u, 132672u, 0u, 83u, 1u, 4, 0, 16, 0},
    {{change_flag_backend, 0}, 3u, {change_flag_table, 0}, 57u, 74u, 800u, 600u, 16u, 0u, 15u, 118u, 60u, 132608u, 132640u, 132672u, 0u, 83u, 0u, 4, 0, 16, 0},
    {{change_flag_backend, 0}, 4294967295u, {change_flag_table, 0}, 57u, 74u, 800u, 600u, 16u, 0u, 15u, 118u, 61u, 132608u, 132640u, 132672u, 0u, 83u, 0u, 4, 0, 16, 0},
    {{change_flag_backend, 0}, 0u, {change_flag_table, 0}, 57u, 74u, 800u, 600u, 16u, 1u, 15u, 118u, 62u, 132608u, 132640u, 132672u, 4660u, 83u, 4864u, 4, 2, 16, 6},
    {{change_flag_backend, 0}, 1u, {change_flag_table, 0}, 57u, 74u, 800u, 600u, 16u, 1u, 15u, 118u, 63u, 132608u, 132640u, 132672u, 4660u, 83u, 1u, 6, 0, 22, 0},
    {{change_flag_backend, 0}, 2u, {change_flag_table, 0}, 57u, 74u, 800u, 600u, 16u, 1u, 15u, 118u, 64u, 132608u, 132640u, 132672u, 4660u, 83u, 4864u, 6, 2, 22, 6},
    {{change_flag_backend, 0}, 3u, {change_flag_table, 0}, 57u, 74u, 800u, 600u, 16u, 1u, 15u, 118u, 65u, 132608u, 132640u, 132672u, 4660u, 83u, 0u, 8, 0, 28, 0},
    {{change_flag_backend, 0}, 4294967295u, {change_flag_table, 0}, 57u, 74u, 800u, 600u, 16u, 1u, 15u, 118u, 66u, 132608u, 132640u, 132672u, 4660u, 83u, 0u, 8, 0, 28, 0},
    {{change_flag_backend, 0}, 0u, {change_flag_table, 0}, 57u, 74u, 800u, 600u, 16u, 5u, 15u, 118u, 67u, 132608u, 132640u, 132672u, 11u, 83u, 4864u, 8, 2, 28, 10},
    {{change_flag_backend, 0}, 1u, {change_flag_table, 0}, 57u, 74u, 800u, 600u, 16u, 5u, 15u, 118u, 68u, 132608u, 132640u, 132672u, 11u, 83u, 1u, 10, 0, 38, 0},
    {{change_flag_backend, 0}, 2u, {change_flag_table, 0}, 57u, 74u, 800u, 600u, 16u, 5u, 15u, 118u, 69u, 132608u, 132640u, 132672u, 11u, 83u, 4864u, 10, 2, 38, 10},
    {{change_flag_backend, 0}, 3u, {change_flag_table, 0}, 57u, 74u, 800u, 600u, 16u, 5u, 15u, 118u, 70u, 132608u, 132640u, 132672u, 11u, 83u, 0u, 12, 0, 48, 0},
    {{change_flag_backend, 0}, 4294967295u, {change_flag_table, 0}, 57u, 74u, 800u, 600u, 16u, 5u, 15u, 118u, 71u, 132608u, 132640u, 132672u, 11u, 83u, 0u, 12, 0, 48, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ChangeFlagChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ChangeFlagChange change_flag_changes[] = {
    {change_flag_backend, 320, 0x02},
    {change_flag_backend, 328, 0x00},
    {change_flag_backend, 320, 0x02},
    {change_flag_backend, 328, 0x00},
    {change_flag_backend, 320, 0x02},
    {change_flag_backend, 328, 0x00},
    {change_flag_backend, 320, 0x02},
    {change_flag_backend, 328, 0x00},
    {change_flag_backend, 320, 0x02},
    {change_flag_backend, 328, 0x00},
    {change_flag_backend, 320, 0x02},
    {change_flag_backend, 328, 0x00},
};
enum ChangeFlagCalled : uint8_t { change_flag_calls_exchange, change_flag_calls_signal, change_flag_calls_wait, change_flag_calls_init, change_flag_calls_resize, change_flag_calls_free_block };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ChangeFlagCall {
    ChangeFlagCalled called{};
    uint8_t argument_count{};
    ChangeFlagRef arguments[8]{};
    ChangeFlagRef result{};
};
inline constexpr ChangeFlagCall change_flag_calls[] = {
    {change_flag_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 57}}, {-1, 0}},
    {change_flag_calls_init, 8, {{change_flag_backend, 0}, {-1, 57}, {-1, 74}, {-1, 0}, {-1, 800}, {-1, 600}, {-1, 16}, {-1, 1}}, {-1, 4864}},
    {change_flag_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {change_flag_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {change_flag_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 58}}, {-1, 0}},
    {change_flag_calls_init, 8, {{change_flag_backend, 0}, {-1, 57}, {-1, 74}, {-1, 0}, {-1, 800}, {-1, 600}, {-1, 16}, {-1, 1}}, {-1, 4864}},
    {change_flag_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {change_flag_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {change_flag_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 4660}},
    {change_flag_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 62}}, {-1, 0}},
    {change_flag_calls_init, 8, {{change_flag_backend, 0}, {-1, 57}, {-1, 74}, {-1, 0}, {-1, 800}, {-1, 600}, {-1, 16}, {-1, 0}}, {-1, 4864}},
    {change_flag_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 4660}},
    {change_flag_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 64}}, {-1, 0}},
    {change_flag_calls_init, 8, {{change_flag_backend, 0}, {-1, 57}, {-1, 74}, {-1, 0}, {-1, 800}, {-1, 600}, {-1, 16}, {-1, 0}}, {-1, 4864}},
    {change_flag_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 11}},
    {change_flag_calls_wait, 2, {{-1, 83}, {-1, 4294967295}}, {-1, 0}},
    {change_flag_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 67}}, {-1, 0}},
    {change_flag_calls_init, 8, {{change_flag_backend, 0}, {-1, 57}, {-1, 74}, {-1, 0}, {-1, 800}, {-1, 600}, {-1, 16}, {-1, 0}}, {-1, 4864}},
    {change_flag_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {change_flag_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {change_flag_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 11}},
    {change_flag_calls_wait, 2, {{-1, 83}, {-1, 4294967295}}, {-1, 0}},
    {change_flag_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_flag_calls_free_block, 1, {{-1, 69}}, {-1, 0}},
    {change_flag_calls_init, 8, {{change_flag_backend, 0}, {-1, 57}, {-1, 74}, {-1, 0}, {-1, 800}, {-1, 600}, {-1, 16}, {-1, 0}}, {-1, 4864}},
    {change_flag_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {change_flag_calls_signal, 1, {{-1, 83}}, {-1, 1}},
};
// End of reference cases gsmsxmytkr.
// Reference cases, generated: set rxhprpjnvv, 12 cases. Do not edit by hand.
enum ChangeSizeBuffer : int8_t { change_size_backend, change_size_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChangeSizeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ChangeSizeCase {
    ChangeSizeRef self{};
    uint32_t width{};
    uint32_t height{};
    uint32_t depth{};
    ChangeSizeRef backend_table{};
    uint32_t backend_instance{};
    uint32_t backend_window{};
    uint32_t backend_width{};
    uint32_t backend_height{};
    uint32_t backend_depth{};
    uint8_t backend_full{};
    uint32_t backend_mode{};
    uint8_t backend_extended{};
    uint32_t backend_cursor{};
    uint32_t exchange_fn{};
    uint32_t signal_fn{};
    uint32_t wait_fn{};
    uint32_t owner{};
    uint32_t event{};
    uint32_t result{};
    /// Index into change_size_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into change_size_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ChangeSizeCase change_size_cases[] = {
    {{change_size_backend, 0}, 800u, 600u, 16u, {change_size_table, 0}, 57u, 74u, 800u, 600u, 16u, 0u, 15u, 118u, 57u, 132608u, 132640u, 132672u, 0u, 83u, 1u, 0, 0, 0, 0},
    {{change_size_backend, 0}, 640u, 600u, 16u, {change_size_table, 0}, 57u, 74u, 800u, 600u, 16u, 0u, 15u, 118u, 58u, 132608u, 132640u, 132672u, 0u, 83u, 4864u, 0, 2, 0, 8},
    {{change_size_backend, 0}, 800u, 480u, 16u, {change_size_table, 0}, 57u, 74u, 800u, 600u, 16u, 0u, 15u, 118u, 59u, 132608u, 132640u, 132672u, 0u, 83u, 4864u, 2, 2, 8, 8},
    {{change_size_backend, 0}, 800u, 600u, 32u, {change_size_table, 0}, 57u, 74u, 800u, 600u, 16u, 0u, 15u, 118u, 60u, 132608u, 132640u, 132672u, 0u, 83u, 4864u, 4, 2, 16, 8},
    {{change_size_backend, 0}, 800u, 600u, 16u, {change_size_table, 0}, 57u, 74u, 800u, 600u, 16u, 1u, 15u, 118u, 61u, 132608u, 132640u, 132672u, 4660u, 83u, 1u, 6, 0, 24, 0},
    {{change_size_backend, 0}, 640u, 600u, 16u, {change_size_table, 0}, 57u, 74u, 800u, 600u, 16u, 1u, 15u, 118u, 62u, 132608u, 132640u, 132672u, 4660u, 83u, 4864u, 6, 2, 24, 6},
    {{change_size_backend, 0}, 800u, 480u, 16u, {change_size_table, 0}, 57u, 74u, 800u, 600u, 16u, 1u, 15u, 118u, 63u, 132608u, 132640u, 132672u, 4660u, 83u, 4864u, 8, 2, 30, 6},
    {{change_size_backend, 0}, 800u, 600u, 32u, {change_size_table, 0}, 57u, 74u, 800u, 600u, 16u, 1u, 15u, 118u, 64u, 132608u, 132640u, 132672u, 4660u, 83u, 4864u, 10, 2, 36, 6},
    {{change_size_backend, 0}, 800u, 600u, 16u, {change_size_table, 0}, 57u, 74u, 800u, 600u, 16u, 5u, 15u, 118u, 65u, 132608u, 132640u, 132672u, 11u, 83u, 1u, 12, 0, 42, 0},
    {{change_size_backend, 0}, 640u, 600u, 16u, {change_size_table, 0}, 57u, 74u, 800u, 600u, 16u, 5u, 15u, 118u, 66u, 132608u, 132640u, 132672u, 11u, 83u, 4864u, 12, 2, 42, 10},
    {{change_size_backend, 0}, 800u, 480u, 16u, {change_size_table, 0}, 57u, 74u, 800u, 600u, 16u, 5u, 15u, 118u, 67u, 132608u, 132640u, 132672u, 11u, 83u, 4864u, 14, 2, 52, 10},
    {{change_size_backend, 0}, 800u, 600u, 32u, {change_size_table, 0}, 57u, 74u, 800u, 600u, 16u, 5u, 15u, 118u, 68u, 132608u, 132640u, 132672u, 11u, 83u, 4864u, 16, 2, 62, 10},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ChangeSizeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ChangeSizeChange change_size_changes[] = {
    {change_size_backend, 320, 0x02},
    {change_size_backend, 328, 0x00},
    {change_size_backend, 320, 0x02},
    {change_size_backend, 328, 0x00},
    {change_size_backend, 320, 0x02},
    {change_size_backend, 328, 0x00},
    {change_size_backend, 320, 0x02},
    {change_size_backend, 328, 0x00},
    {change_size_backend, 320, 0x02},
    {change_size_backend, 328, 0x00},
    {change_size_backend, 320, 0x02},
    {change_size_backend, 328, 0x00},
    {change_size_backend, 320, 0x02},
    {change_size_backend, 328, 0x00},
    {change_size_backend, 320, 0x02},
    {change_size_backend, 328, 0x00},
    {change_size_backend, 320, 0x02},
    {change_size_backend, 328, 0x00},
};
enum ChangeSizeCalled : uint8_t { change_size_calls_exchange, change_size_calls_signal, change_size_calls_wait, change_size_calls_init, change_size_calls_resize, change_size_calls_free_block };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ChangeSizeCall {
    ChangeSizeCalled called{};
    uint8_t argument_count{};
    ChangeSizeRef arguments[8]{};
    ChangeSizeRef result{};
};
inline constexpr ChangeSizeCall change_size_calls[] = {
    {change_size_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 58}}, {-1, 0}},
    {change_size_calls_init, 8, {{change_size_backend, 0}, {-1, 57}, {-1, 74}, {-1, 0}, {-1, 640}, {-1, 600}, {-1, 16}, {-1, 0}}, {-1, 4864}},
    {change_size_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {change_size_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {change_size_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 59}}, {-1, 0}},
    {change_size_calls_init, 8, {{change_size_backend, 0}, {-1, 57}, {-1, 74}, {-1, 0}, {-1, 800}, {-1, 480}, {-1, 16}, {-1, 0}}, {-1, 4864}},
    {change_size_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {change_size_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {change_size_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 60}}, {-1, 0}},
    {change_size_calls_init, 8, {{change_size_backend, 0}, {-1, 57}, {-1, 74}, {-1, 0}, {-1, 800}, {-1, 600}, {-1, 32}, {-1, 0}}, {-1, 4864}},
    {change_size_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {change_size_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {change_size_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 4660}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 62}}, {-1, 0}},
    {change_size_calls_init, 8, {{change_size_backend, 0}, {-1, 57}, {-1, 74}, {-1, 0}, {-1, 640}, {-1, 600}, {-1, 16}, {-1, 1}}, {-1, 4864}},
    {change_size_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 4660}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 63}}, {-1, 0}},
    {change_size_calls_init, 8, {{change_size_backend, 0}, {-1, 57}, {-1, 74}, {-1, 0}, {-1, 800}, {-1, 480}, {-1, 16}, {-1, 1}}, {-1, 4864}},
    {change_size_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 4660}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 64}}, {-1, 0}},
    {change_size_calls_init, 8, {{change_size_backend, 0}, {-1, 57}, {-1, 74}, {-1, 0}, {-1, 800}, {-1, 600}, {-1, 32}, {-1, 1}}, {-1, 4864}},
    {change_size_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 11}},
    {change_size_calls_wait, 2, {{-1, 83}, {-1, 4294967295}}, {-1, 0}},
    {change_size_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 66}}, {-1, 0}},
    {change_size_calls_init, 8, {{change_size_backend, 0}, {-1, 57}, {-1, 74}, {-1, 0}, {-1, 640}, {-1, 600}, {-1, 16}, {-1, 5}}, {-1, 4864}},
    {change_size_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {change_size_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {change_size_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 11}},
    {change_size_calls_wait, 2, {{-1, 83}, {-1, 4294967295}}, {-1, 0}},
    {change_size_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 67}}, {-1, 0}},
    {change_size_calls_init, 8, {{change_size_backend, 0}, {-1, 57}, {-1, 74}, {-1, 0}, {-1, 800}, {-1, 480}, {-1, 16}, {-1, 5}}, {-1, 4864}},
    {change_size_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {change_size_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {change_size_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 11}},
    {change_size_calls_wait, 2, {{-1, 83}, {-1, 4294967295}}, {-1, 0}},
    {change_size_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {change_size_calls_free_block, 1, {{-1, 68}}, {-1, 0}},
    {change_size_calls_init, 8, {{change_size_backend, 0}, {-1, 57}, {-1, 74}, {-1, 0}, {-1, 800}, {-1, 600}, {-1, 32}, {-1, 5}}, {-1, 4864}},
    {change_size_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {change_size_calls_signal, 1, {{-1, 83}}, {-1, 1}},
};
// End of reference cases rxhprpjnvv.
// Reference cases, generated: set hqsvkvvwhx, 12 cases. Do not edit by hand.
enum CreateFullBuffer : int8_t { create_full_factory, create_full_table, create_full_backend, create_full_methods };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CreateFullRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CreateFullCase {
    CreateFullRef self{};
    uint32_t instance{};
    uint32_t window{};
    uint32_t width{};
    uint32_t height{};
    uint32_t depth{};
    CreateFullRef extra{};
    CreateFullRef factory_table{};
    uint32_t factory_index{};
    CreateFullRef backend_table{};
    CreateFullRef result{};
    /// Index into create_full_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CreateFullCase create_full_cases[] = {
    {{create_full_factory, 0}, 67u, 89u, 640u, 480u, 16u, {-1, 33}, {create_full_table, 0}, 2u, {create_full_methods, 0}, {-1, 0}, 0, 7},
    {{create_full_factory, 0}, 67u, 89u, 640u, 480u, 16u, {-1, 33}, {create_full_table, 0}, 2u, {create_full_methods, 0}, {create_full_backend, 0}, 7, 6},
    {{create_full_factory, 0}, 67u, 89u, 640u, 480u, 16u, {-1, 33}, {create_full_table, 0}, 2u, {create_full_methods, 0}, {-1, 0}, 13, 7},
    {{create_full_factory, 0}, 67u, 89u, 640u, 480u, 16u, {-1, 33}, {create_full_table, 0}, 2u, {create_full_methods, 0}, {create_full_backend, 0}, 20, 6},
    {{create_full_factory, 0}, 67u, 89u, 640u, 480u, 16u, {-1, 33}, {create_full_table, 0}, 2u, {create_full_methods, 0}, {-1, 0}, 26, 7},
    {{create_full_factory, 0}, 67u, 89u, 640u, 480u, 16u, {-1, 33}, {create_full_table, 0}, 2u, {create_full_methods, 0}, {create_full_backend, 0}, 33, 6},
    {{create_full_factory, 0}, 67u, 89u, 640u, 480u, 16u, {-1, 33}, {create_full_table, 0}, 2u, {create_full_methods, 0}, {-1, 0}, 39, 7},
    {{create_full_factory, 0}, 67u, 89u, 640u, 480u, 16u, {-1, 33}, {create_full_table, 0}, 2u, {create_full_methods, 0}, {create_full_backend, 0}, 46, 6},
    {{create_full_factory, 0}, 67u, 89u, 640u, 480u, 16u, {create_full_backend, 0}, {create_full_table, 0}, 2u, {create_full_methods, 0}, {-1, 0}, 52, 5},
    {{create_full_factory, 0}, 67u, 89u, 640u, 480u, 16u, {create_full_backend, 0}, {create_full_table, 0}, 2u, {create_full_methods, 0}, {create_full_backend, 0}, 57, 4},
    {{create_full_factory, 0}, 67u, 89u, 640u, 480u, 16u, {create_full_backend, 0}, {create_full_table, 0}, 2u, {create_full_methods, 0}, {-1, 0}, 61, 5},
    {{create_full_factory, 0}, 67u, 89u, 640u, 480u, 16u, {create_full_backend, 0}, {create_full_table, 0}, 2u, {create_full_methods, 0}, {create_full_backend, 0}, 66, 4},
};
enum CreateFullCalled : uint8_t { create_full_calls_kind, create_full_calls_flags, create_full_calls_text, create_full_calls_allocate, create_full_calls_software, create_full_calls_wide, create_full_calls_card, create_full_calls_screen, create_full_calls_init, create_full_calls_destroy };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CreateFullCall {
    CreateFullCalled called{};
    uint8_t argument_count{};
    CreateFullRef arguments[9]{};
    CreateFullRef result{};
};
inline constexpr CreateFullCall create_full_calls[] = {
    {create_full_calls_kind, 1, {{create_full_factory, 0}}, {-1, 1}},
    {create_full_calls_allocate, 1, {{-1, 572}}, {create_full_backend, 0}},
    {create_full_calls_software, 1, {{create_full_backend, 0}}, {create_full_backend, 0}},
    {create_full_calls_flags, 1, {{create_full_factory, 0}}, {-1, 5}},
    {create_full_calls_text, 1, {{create_full_factory, 0}}, {-1, 382}},
    {create_full_calls_init, 9, {{create_full_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {-1, 33}, {-1, 0}}, {-1, 0}},
    {create_full_calls_destroy, 2, {{create_full_backend, 0}, {-1, 1}}, {create_full_backend, 0}},
    {create_full_calls_kind, 1, {{create_full_factory, 0}}, {-1, 1}},
    {create_full_calls_allocate, 1, {{-1, 572}}, {create_full_backend, 0}},
    {create_full_calls_software, 1, {{create_full_backend, 0}}, {create_full_backend, 0}},
    {create_full_calls_flags, 1, {{create_full_factory, 0}}, {-1, 5}},
    {create_full_calls_text, 1, {{create_full_factory, 0}}, {-1, 382}},
    {create_full_calls_init, 9, {{create_full_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {-1, 33}, {-1, 0}}, {-1, 256}},
    {create_full_calls_kind, 1, {{create_full_factory, 0}}, {-1, 2}},
    {create_full_calls_allocate, 1, {{-1, 572}}, {create_full_backend, 0}},
    {create_full_calls_wide, 1, {{create_full_backend, 0}}, {create_full_backend, 0}},
    {create_full_calls_flags, 1, {{create_full_factory, 0}}, {-1, 6}},
    {create_full_calls_text, 1, {{create_full_factory, 0}}, {-1, 382}},
    {create_full_calls_init, 9, {{create_full_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {-1, 33}, {-1, 1}}, {-1, 0}},
    {create_full_calls_destroy, 2, {{create_full_backend, 0}, {-1, 1}}, {create_full_backend, 0}},
    {create_full_calls_kind, 1, {{create_full_factory, 0}}, {-1, 2}},
    {create_full_calls_allocate, 1, {{-1, 572}}, {create_full_backend, 0}},
    {create_full_calls_wide, 1, {{create_full_backend, 0}}, {create_full_backend, 0}},
    {create_full_calls_flags, 1, {{create_full_factory, 0}}, {-1, 6}},
    {create_full_calls_text, 1, {{create_full_factory, 0}}, {-1, 382}},
    {create_full_calls_init, 9, {{create_full_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {-1, 33}, {-1, 1}}, {-1, 256}},
    {create_full_calls_kind, 1, {{create_full_factory, 0}}, {-1, 3}},
    {create_full_calls_allocate, 1, {{-1, 139}}, {create_full_backend, 0}},
    {create_full_calls_card, 1, {{create_full_backend, 0}}, {create_full_backend, 0}},
    {create_full_calls_flags, 1, {{create_full_factory, 0}}, {-1, 7}},
    {create_full_calls_text, 1, {{create_full_factory, 0}}, {-1, 382}},
    {create_full_calls_init, 9, {{create_full_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {-1, 33}, {-1, 1}}, {-1, 0}},
    {create_full_calls_destroy, 2, {{create_full_backend, 0}, {-1, 1}}, {create_full_backend, 0}},
    {create_full_calls_kind, 1, {{create_full_factory, 0}}, {-1, 3}},
    {create_full_calls_allocate, 1, {{-1, 139}}, {create_full_backend, 0}},
    {create_full_calls_card, 1, {{create_full_backend, 0}}, {create_full_backend, 0}},
    {create_full_calls_flags, 1, {{create_full_factory, 0}}, {-1, 7}},
    {create_full_calls_text, 1, {{create_full_factory, 0}}, {-1, 382}},
    {create_full_calls_init, 9, {{create_full_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {-1, 33}, {-1, 1}}, {-1, 256}},
    {create_full_calls_kind, 1, {{create_full_factory, 0}}, {-1, 4}},
    {create_full_calls_allocate, 1, {{-1, 508}}, {create_full_backend, 0}},
    {create_full_calls_screen, 1, {{create_full_backend, 0}}, {create_full_backend, 0}},
    {create_full_calls_flags, 1, {{create_full_factory, 0}}, {-1, 8}},
    {create_full_calls_text, 1, {{create_full_factory, 0}}, {-1, 382}},
    {create_full_calls_init, 9, {{create_full_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {-1, 33}, {-1, 0}}, {-1, 0}},
    {create_full_calls_destroy, 2, {{create_full_backend, 0}, {-1, 1}}, {create_full_backend, 0}},
    {create_full_calls_kind, 1, {{create_full_factory, 0}}, {-1, 4}},
    {create_full_calls_allocate, 1, {{-1, 508}}, {create_full_backend, 0}},
    {create_full_calls_screen, 1, {{create_full_backend, 0}}, {create_full_backend, 0}},
    {create_full_calls_flags, 1, {{create_full_factory, 0}}, {-1, 8}},
    {create_full_calls_text, 1, {{create_full_factory, 0}}, {-1, 382}},
    {create_full_calls_init, 9, {{create_full_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {-1, 33}, {-1, 0}}, {-1, 256}},
    {create_full_calls_kind, 1, {{create_full_factory, 0}}, {-1, 0}},
    {create_full_calls_flags, 1, {{create_full_factory, 0}}, {-1, 4}},
    {create_full_calls_text, 1, {{create_full_factory, 0}}, {-1, 382}},
    {create_full_calls_init, 9, {{create_full_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {create_full_backend, 0}, {-1, 0}}, {-1, 0}},
    {create_full_calls_destroy, 2, {{create_full_backend, 0}, {-1, 1}}, {create_full_backend, 0}},
    {create_full_calls_kind, 1, {{create_full_factory, 0}}, {-1, 0}},
    {create_full_calls_flags, 1, {{create_full_factory, 0}}, {-1, 4}},
    {create_full_calls_text, 1, {{create_full_factory, 0}}, {-1, 382}},
    {create_full_calls_init, 9, {{create_full_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {create_full_backend, 0}, {-1, 0}}, {-1, 256}},
    {create_full_calls_kind, 1, {{create_full_factory, 0}}, {-1, 5}},
    {create_full_calls_flags, 1, {{create_full_factory, 0}}, {-1, 9}},
    {create_full_calls_text, 1, {{create_full_factory, 0}}, {-1, 382}},
    {create_full_calls_init, 9, {{create_full_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {create_full_backend, 0}, {-1, 0}}, {-1, 0}},
    {create_full_calls_destroy, 2, {{create_full_backend, 0}, {-1, 1}}, {create_full_backend, 0}},
    {create_full_calls_kind, 1, {{create_full_factory, 0}}, {-1, 5}},
    {create_full_calls_flags, 1, {{create_full_factory, 0}}, {-1, 9}},
    {create_full_calls_text, 1, {{create_full_factory, 0}}, {-1, 382}},
    {create_full_calls_init, 9, {{create_full_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {create_full_backend, 0}, {-1, 0}}, {-1, 256}},
};
// End of reference cases hqsvkvvwhx.
// Reference cases, generated: set qtqjmgqjzs, 12 cases. Do not edit by hand.
enum CreateSizedBuffer : int8_t { create_sized_factory, create_sized_table, create_sized_backend, create_sized_methods };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CreateSizedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CreateSizedCase {
    CreateSizedRef self{};
    uint32_t instance{};
    uint32_t window{};
    uint32_t width{};
    uint32_t height{};
    CreateSizedRef depth{};
    CreateSizedRef factory_table{};
    uint32_t factory_index{};
    CreateSizedRef backend_table{};
    CreateSizedRef result{};
    /// Index into create_sized_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CreateSizedCase create_sized_cases[] = {
    {{create_sized_factory, 0}, 67u, 89u, 640u, 480u, {-1, 16}, {create_sized_table, 0}, 2u, {create_sized_methods, 0}, {-1, 0}, 0, 7},
    {{create_sized_factory, 0}, 67u, 89u, 640u, 480u, {-1, 16}, {create_sized_table, 0}, 2u, {create_sized_methods, 0}, {create_sized_backend, 0}, 7, 6},
    {{create_sized_factory, 0}, 67u, 89u, 640u, 480u, {-1, 16}, {create_sized_table, 0}, 2u, {create_sized_methods, 0}, {-1, 0}, 13, 7},
    {{create_sized_factory, 0}, 67u, 89u, 640u, 480u, {-1, 16}, {create_sized_table, 0}, 2u, {create_sized_methods, 0}, {create_sized_backend, 0}, 20, 6},
    {{create_sized_factory, 0}, 67u, 89u, 640u, 480u, {-1, 16}, {create_sized_table, 0}, 2u, {create_sized_methods, 0}, {-1, 0}, 26, 7},
    {{create_sized_factory, 0}, 67u, 89u, 640u, 480u, {-1, 16}, {create_sized_table, 0}, 2u, {create_sized_methods, 0}, {create_sized_backend, 0}, 33, 6},
    {{create_sized_factory, 0}, 67u, 89u, 640u, 480u, {-1, 16}, {create_sized_table, 0}, 2u, {create_sized_methods, 0}, {-1, 0}, 39, 7},
    {{create_sized_factory, 0}, 67u, 89u, 640u, 480u, {-1, 16}, {create_sized_table, 0}, 2u, {create_sized_methods, 0}, {create_sized_backend, 0}, 46, 6},
    {{create_sized_factory, 0}, 67u, 89u, 640u, 480u, {create_sized_backend, 0}, {create_sized_table, 0}, 2u, {create_sized_methods, 0}, {-1, 0}, 52, 5},
    {{create_sized_factory, 0}, 67u, 89u, 640u, 480u, {create_sized_backend, 0}, {create_sized_table, 0}, 2u, {create_sized_methods, 0}, {create_sized_backend, 0}, 57, 4},
    {{create_sized_factory, 0}, 67u, 89u, 640u, 480u, {create_sized_backend, 0}, {create_sized_table, 0}, 2u, {create_sized_methods, 0}, {-1, 0}, 61, 5},
    {{create_sized_factory, 0}, 67u, 89u, 640u, 480u, {create_sized_backend, 0}, {create_sized_table, 0}, 2u, {create_sized_methods, 0}, {create_sized_backend, 0}, 66, 4},
};
enum CreateSizedCalled : uint8_t { create_sized_calls_kind, create_sized_calls_flags, create_sized_calls_text, create_sized_calls_allocate, create_sized_calls_software, create_sized_calls_wide, create_sized_calls_card, create_sized_calls_screen, create_sized_calls_init, create_sized_calls_destroy };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CreateSizedCall {
    CreateSizedCalled called{};
    uint8_t argument_count{};
    CreateSizedRef arguments[8]{};
    CreateSizedRef result{};
};
inline constexpr CreateSizedCall create_sized_calls[] = {
    {create_sized_calls_kind, 1, {{create_sized_factory, 0}}, {-1, 1}},
    {create_sized_calls_allocate, 1, {{-1, 572}}, {create_sized_backend, 0}},
    {create_sized_calls_software, 1, {{create_sized_backend, 0}}, {create_sized_backend, 0}},
    {create_sized_calls_flags, 1, {{create_sized_factory, 0}}, {-1, 5}},
    {create_sized_calls_text, 1, {{create_sized_factory, 0}}, {-1, 382}},
    {create_sized_calls_init, 8, {{create_sized_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {create_sized_calls_destroy, 2, {{create_sized_backend, 0}, {-1, 1}}, {create_sized_backend, 0}},
    {create_sized_calls_kind, 1, {{create_sized_factory, 0}}, {-1, 1}},
    {create_sized_calls_allocate, 1, {{-1, 572}}, {create_sized_backend, 0}},
    {create_sized_calls_software, 1, {{create_sized_backend, 0}}, {create_sized_backend, 0}},
    {create_sized_calls_flags, 1, {{create_sized_factory, 0}}, {-1, 5}},
    {create_sized_calls_text, 1, {{create_sized_factory, 0}}, {-1, 382}},
    {create_sized_calls_init, 8, {{create_sized_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {-1, 0}}, {-1, 256}},
    {create_sized_calls_kind, 1, {{create_sized_factory, 0}}, {-1, 2}},
    {create_sized_calls_allocate, 1, {{-1, 572}}, {create_sized_backend, 0}},
    {create_sized_calls_wide, 1, {{create_sized_backend, 0}}, {create_sized_backend, 0}},
    {create_sized_calls_flags, 1, {{create_sized_factory, 0}}, {-1, 6}},
    {create_sized_calls_text, 1, {{create_sized_factory, 0}}, {-1, 382}},
    {create_sized_calls_init, 8, {{create_sized_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {-1, 1}}, {-1, 0}},
    {create_sized_calls_destroy, 2, {{create_sized_backend, 0}, {-1, 1}}, {create_sized_backend, 0}},
    {create_sized_calls_kind, 1, {{create_sized_factory, 0}}, {-1, 2}},
    {create_sized_calls_allocate, 1, {{-1, 572}}, {create_sized_backend, 0}},
    {create_sized_calls_wide, 1, {{create_sized_backend, 0}}, {create_sized_backend, 0}},
    {create_sized_calls_flags, 1, {{create_sized_factory, 0}}, {-1, 6}},
    {create_sized_calls_text, 1, {{create_sized_factory, 0}}, {-1, 382}},
    {create_sized_calls_init, 8, {{create_sized_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {-1, 1}}, {-1, 256}},
    {create_sized_calls_kind, 1, {{create_sized_factory, 0}}, {-1, 3}},
    {create_sized_calls_allocate, 1, {{-1, 139}}, {create_sized_backend, 0}},
    {create_sized_calls_card, 1, {{create_sized_backend, 0}}, {create_sized_backend, 0}},
    {create_sized_calls_flags, 1, {{create_sized_factory, 0}}, {-1, 7}},
    {create_sized_calls_text, 1, {{create_sized_factory, 0}}, {-1, 382}},
    {create_sized_calls_init, 8, {{create_sized_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {-1, 1}}, {-1, 0}},
    {create_sized_calls_destroy, 2, {{create_sized_backend, 0}, {-1, 1}}, {create_sized_backend, 0}},
    {create_sized_calls_kind, 1, {{create_sized_factory, 0}}, {-1, 3}},
    {create_sized_calls_allocate, 1, {{-1, 139}}, {create_sized_backend, 0}},
    {create_sized_calls_card, 1, {{create_sized_backend, 0}}, {create_sized_backend, 0}},
    {create_sized_calls_flags, 1, {{create_sized_factory, 0}}, {-1, 7}},
    {create_sized_calls_text, 1, {{create_sized_factory, 0}}, {-1, 382}},
    {create_sized_calls_init, 8, {{create_sized_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {-1, 1}}, {-1, 256}},
    {create_sized_calls_kind, 1, {{create_sized_factory, 0}}, {-1, 4}},
    {create_sized_calls_allocate, 1, {{-1, 508}}, {create_sized_backend, 0}},
    {create_sized_calls_screen, 1, {{create_sized_backend, 0}}, {create_sized_backend, 0}},
    {create_sized_calls_flags, 1, {{create_sized_factory, 0}}, {-1, 8}},
    {create_sized_calls_text, 1, {{create_sized_factory, 0}}, {-1, 382}},
    {create_sized_calls_init, 8, {{create_sized_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {-1, 0}}, {-1, 0}},
    {create_sized_calls_destroy, 2, {{create_sized_backend, 0}, {-1, 1}}, {create_sized_backend, 0}},
    {create_sized_calls_kind, 1, {{create_sized_factory, 0}}, {-1, 4}},
    {create_sized_calls_allocate, 1, {{-1, 508}}, {create_sized_backend, 0}},
    {create_sized_calls_screen, 1, {{create_sized_backend, 0}}, {create_sized_backend, 0}},
    {create_sized_calls_flags, 1, {{create_sized_factory, 0}}, {-1, 8}},
    {create_sized_calls_text, 1, {{create_sized_factory, 0}}, {-1, 382}},
    {create_sized_calls_init, 8, {{create_sized_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {-1, 16}, {-1, 0}}, {-1, 256}},
    {create_sized_calls_kind, 1, {{create_sized_factory, 0}}, {-1, 0}},
    {create_sized_calls_flags, 1, {{create_sized_factory, 0}}, {-1, 4}},
    {create_sized_calls_text, 1, {{create_sized_factory, 0}}, {-1, 382}},
    {create_sized_calls_init, 8, {{create_sized_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {create_sized_backend, 0}, {-1, 0}}, {-1, 0}},
    {create_sized_calls_destroy, 2, {{create_sized_backend, 0}, {-1, 1}}, {create_sized_backend, 0}},
    {create_sized_calls_kind, 1, {{create_sized_factory, 0}}, {-1, 0}},
    {create_sized_calls_flags, 1, {{create_sized_factory, 0}}, {-1, 4}},
    {create_sized_calls_text, 1, {{create_sized_factory, 0}}, {-1, 382}},
    {create_sized_calls_init, 8, {{create_sized_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {create_sized_backend, 0}, {-1, 0}}, {-1, 256}},
    {create_sized_calls_kind, 1, {{create_sized_factory, 0}}, {-1, 5}},
    {create_sized_calls_flags, 1, {{create_sized_factory, 0}}, {-1, 9}},
    {create_sized_calls_text, 1, {{create_sized_factory, 0}}, {-1, 382}},
    {create_sized_calls_init, 8, {{create_sized_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {create_sized_backend, 0}, {-1, 0}}, {-1, 0}},
    {create_sized_calls_destroy, 2, {{create_sized_backend, 0}, {-1, 1}}, {create_sized_backend, 0}},
    {create_sized_calls_kind, 1, {{create_sized_factory, 0}}, {-1, 5}},
    {create_sized_calls_flags, 1, {{create_sized_factory, 0}}, {-1, 9}},
    {create_sized_calls_text, 1, {{create_sized_factory, 0}}, {-1, 382}},
    {create_sized_calls_init, 8, {{create_sized_backend, 0}, {-1, 67}, {-1, 89}, {-1, 382}, {-1, 640}, {-1, 480}, {create_sized_backend, 0}, {-1, 0}}, {-1, 256}},
};
// End of reference cases qtqjmgqjzs.
// Reference cases, generated: set gyzqqqwmgn, 2 cases. Do not edit by hand.
enum EndSoftwareBuffer : int8_t { end_software_backend };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EndSoftwareRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EndSoftwareCase {
    EndSoftwareRef self{};
    uint8_t backend_stop{};
    uint32_t sleep_fn{};
    /// Index into end_software_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into end_software_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr EndSoftwareCase end_software_cases[] = {
    {{end_software_backend, 0}, 0u, 132608u, 0, 4, 0, 21},
    {{end_software_backend, 0}, 0u, 132608u, 4, 3, 21, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EndSoftwareChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr EndSoftwareChange end_software_changes[] = {
    {end_software_backend, 0, 0xb0},
    {end_software_backend, 1, 0x63},
    {end_software_backend, 2, 0x5f},
    {end_software_backend, 324, 0x01},
    {end_software_backend, 0, 0xb0},
    {end_software_backend, 1, 0x63},
    {end_software_backend, 2, 0x5f},
};
enum EndSoftwareCalled : uint8_t { end_software_calls_sleep, end_software_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EndSoftwareCall {
    EndSoftwareCalled called{};
    uint8_t argument_count{};
    EndSoftwareRef arguments[1]{};
    EndSoftwareRef result{};
};
inline constexpr EndSoftwareCall end_software_calls[] = {
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_release, 1, {{end_software_backend, 0}}, {-1, 0}},
    {end_software_calls_sleep, 1, {{-1, 1}}, {-1, 0}},
    {end_software_calls_release, 1, {{end_software_backend, 0}}, {-1, 0}},
};
// End of reference cases gyzqqqwmgn.
// Reference cases, generated: set zjmqmrsttv, 2 cases. Do not edit by hand.
enum MakeSoftwareBuffer : int8_t { make_software_backend };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MakeSoftwareRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MakeSoftwareCase {
    MakeSoftwareRef self{};
    uint8_t backend_prefix[60]{};
    MakeSoftwareRef result{};
    /// Index into make_software_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into make_software_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MakeSoftwareCase make_software_cases[] = {
    {{make_software_backend, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {make_software_backend, 0}, 0, 114, 0, 1},
    {{make_software_backend, 0}, {165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u, 165u}, {make_software_backend, 0}, 114, 162, 1, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MakeSoftwareChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MakeSoftwareChange make_software_changes[] = {
    {make_software_backend, 0, 0xc8},
    {make_software_backend, 1, 0x64},
    {make_software_backend, 2, 0x5f},
    {make_software_backend, 29, 0x01},
    {make_software_backend, 60, 0x40},
    {make_software_backend, 61, 0x0a},
    {make_software_backend, 62, 0x5b},
    {make_software_backend, 65, 0x0b},
    {make_software_backend, 66, 0x5b},
    {make_software_backend, 68, 0xe0},
    {make_software_backend, 70, 0x5b},
    {make_software_backend, 73, 0x0b},
    {make_software_backend, 74, 0x5b},
    {make_software_backend, 76, 0x10},
    {make_software_backend, 77, 0x16},
    {make_software_backend, 78, 0x5b},
    {make_software_backend, 80, 0xd0},
    {make_software_backend, 82, 0x5b},
    {make_software_backend, 84, 0x30},
    {make_software_backend, 85, 0x1c},
    {make_software_backend, 86, 0x5b},
    {make_software_backend, 88, 0xd0},
    {make_software_backend, 90, 0x5b},
    {make_software_backend, 92, 0xe0},
    {make_software_backend, 94, 0x5b},
    {make_software_backend, 97, 0x0b},
    {make_software_backend, 98, 0x5b},
    {make_software_backend, 100, 0xe0},
    {make_software_backend, 102, 0x5b},
    {make_software_backend, 105, 0x0b},
    {make_software_backend, 106, 0x5b},
    {make_software_backend, 108, 0x10},
    {make_software_backend, 109, 0x16},
    {make_software_backend, 110, 0x5b},
    {make_software_backend, 112, 0xd0},
    {make_software_backend, 114, 0x5b},
    {make_software_backend, 116, 0x30},
    {make_software_backend, 117, 0x1c},
    {make_software_backend, 118, 0x5b},
    {make_software_backend, 120, 0xd0},
    {make_software_backend, 122, 0x5b},
    {make_software_backend, 124, 0xe0},
    {make_software_backend, 126, 0x5b},
    {make_software_backend, 129, 0x0b},
    {make_software_backend, 130, 0x5b},
    {make_software_backend, 132, 0xe0},
    {make_software_backend, 134, 0x5b},
    {make_software_backend, 137, 0x0b},
    {make_software_backend, 138, 0x5b},
    {make_software_backend, 140, 0x10},
    {make_software_backend, 141, 0x16},
    {make_software_backend, 142, 0x5b},
    {make_software_backend, 144, 0xd0},
    {make_software_backend, 146, 0x5b},
    {make_software_backend, 148, 0x30},
    {make_software_backend, 149, 0x1c},
    {make_software_backend, 150, 0x5b},
    {make_software_backend, 152, 0xd0},
    {make_software_backend, 154, 0x5b},
    {make_software_backend, 156, 0xe0},
    {make_software_backend, 158, 0x5b},
    {make_software_backend, 161, 0x0b},
    {make_software_backend, 162, 0x5b},
    {make_software_backend, 164, 0xe0},
    {make_software_backend, 166, 0x5b},
    {make_software_backend, 169, 0x0b},
    {make_software_backend, 170, 0x5b},
    {make_software_backend, 172, 0x10},
    {make_software_backend, 173, 0x16},
    {make_software_backend, 174, 0x5b},
    {make_software_backend, 176, 0xd0},
    {make_software_backend, 178, 0x5b},
    {make_software_backend, 180, 0x30},
    {make_software_backend, 181, 0x1c},
    {make_software_backend, 182, 0x5b},
    {make_software_backend, 184, 0xd0},
    {make_software_backend, 186, 0x5b},
    {make_software_backend, 188, 0xe0},
    {make_software_backend, 190, 0x5b},
    {make_software_backend, 193, 0x0b},
    {make_software_backend, 194, 0x5b},
    {make_software_backend, 196, 0xe0},
    {make_software_backend, 198, 0x5b},
    {make_software_backend, 201, 0x0b},
    {make_software_backend, 202, 0x5b},
    {make_software_backend, 204, 0x10},
    {make_software_backend, 205, 0x16},
    {make_software_backend, 206, 0x5b},
    {make_software_backend, 208, 0xd0},
    {make_software_backend, 210, 0x5b},
    {make_software_backend, 212, 0x30},
    {make_software_backend, 213, 0x1c},
    {make_software_backend, 214, 0x5b},
    {make_software_backend, 216, 0xd0},
    {make_software_backend, 218, 0x5b},
    {make_software_backend, 220, 0xe0},
    {make_software_backend, 222, 0x5b},
    {make_software_backend, 225, 0x0b},
    {make_software_backend, 226, 0x5b},
    {make_software_backend, 228, 0xe0},
    {make_software_backend, 230, 0x5b},
    {make_software_backend, 233, 0x0b},
    {make_software_backend, 234, 0x5b},
    {make_software_backend, 236, 0x10},
    {make_software_backend, 237, 0x16},
    {make_software_backend, 238, 0x5b},
    {make_software_backend, 240, 0xd0},
    {make_software_backend, 242, 0x5b},
    {make_software_backend, 244, 0x30},
    {make_software_backend, 245, 0x1c},
    {make_software_backend, 246, 0x5b},
    {make_software_backend, 248, 0xd0},
    {make_software_backend, 250, 0x5b},
    {make_software_backend, 320, 0x02},
    {make_software_backend, 0, 0xc8},
    {make_software_backend, 1, 0x64},
    {make_software_backend, 2, 0x5f},
    {make_software_backend, 3, 0x00},
    {make_software_backend, 4, 0x00},
    {make_software_backend, 5, 0x00},
    {make_software_backend, 6, 0x00},
    {make_software_backend, 7, 0x00},
    {make_software_backend, 8, 0x00},
    {make_software_backend, 9, 0x00},
    {make_software_backend, 10, 0x00},
    {make_software_backend, 11, 0x00},
    {make_software_backend, 12, 0x00},
    {make_software_backend, 13, 0x00},
    {make_software_backend, 14, 0x00},
    {make_software_backend, 15, 0x00},
    {make_software_backend, 16, 0x00},
    {make_software_backend, 17, 0x00},
    {make_software_backend, 18, 0x00},
    {make_software_backend, 19, 0x00},
    {make_software_backend, 20, 0x00},
    {make_software_backend, 21, 0x00},
    {make_software_backend, 22, 0x00},
    {make_software_backend, 23, 0x00},
    {make_software_backend, 24, 0x00},
    {make_software_backend, 25, 0x00},
    {make_software_backend, 26, 0x00},
    {make_software_backend, 27, 0x00},
    {make_software_backend, 28, 0x00},
    {make_software_backend, 29, 0x01},
    {make_software_backend, 30, 0x00},
    {make_software_backend, 31, 0x00},
    {make_software_backend, 32, 0x00},
    {make_software_backend, 33, 0x00},
    {make_software_backend, 34, 0x00},
    {make_software_backend, 35, 0x00},
    {make_software_backend, 36, 0x00},
    {make_software_backend, 37, 0x00},
    {make_software_backend, 38, 0x00},
    {make_software_backend, 39, 0x00},
    {make_software_backend, 40, 0x00},
    {make_software_backend, 41, 0x00},
    {make_software_backend, 42, 0x00},
    {make_software_backend, 43, 0x00},
    {make_software_backend, 44, 0x00},
    {make_software_backend, 45, 0x00},
    {make_software_backend, 46, 0x00},
    {make_software_backend, 47, 0x00},
    {make_software_backend, 48, 0x00},
    {make_software_backend, 49, 0x00},
    {make_software_backend, 50, 0x00},
    {make_software_backend, 51, 0x00},
    {make_software_backend, 60, 0x40},
    {make_software_backend, 61, 0x0a},
    {make_software_backend, 62, 0x5b},
    {make_software_backend, 65, 0x0b},
    {make_software_backend, 66, 0x5b},
    {make_software_backend, 68, 0xe0},
    {make_software_backend, 70, 0x5b},
    {make_software_backend, 73, 0x0b},
    {make_software_backend, 74, 0x5b},
    {make_software_backend, 76, 0x10},
    {make_software_backend, 77, 0x16},
    {make_software_backend, 78, 0x5b},
    {make_software_backend, 80, 0xd0},
    {make_software_backend, 82, 0x5b},
    {make_software_backend, 84, 0x30},
    {make_software_backend, 85, 0x1c},
    {make_software_backend, 86, 0x5b},
    {make_software_backend, 88, 0xd0},
    {make_software_backend, 90, 0x5b},
    {make_software_backend, 92, 0xe0},
    {make_software_backend, 94, 0x5b},
    {make_software_backend, 97, 0x0b},
    {make_software_backend, 98, 0x5b},
    {make_software_backend, 100, 0xe0},
    {make_software_backend, 102, 0x5b},
    {make_software_backend, 105, 0x0b},
    {make_software_backend, 106, 0x5b},
    {make_software_backend, 108, 0x10},
    {make_software_backend, 109, 0x16},
    {make_software_backend, 110, 0x5b},
    {make_software_backend, 112, 0xd0},
    {make_software_backend, 114, 0x5b},
    {make_software_backend, 116, 0x30},
    {make_software_backend, 117, 0x1c},
    {make_software_backend, 118, 0x5b},
    {make_software_backend, 120, 0xd0},
    {make_software_backend, 122, 0x5b},
    {make_software_backend, 124, 0xe0},
    {make_software_backend, 126, 0x5b},
    {make_software_backend, 129, 0x0b},
    {make_software_backend, 130, 0x5b},
    {make_software_backend, 132, 0xe0},
    {make_software_backend, 134, 0x5b},
    {make_software_backend, 137, 0x0b},
    {make_software_backend, 138, 0x5b},
    {make_software_backend, 140, 0x10},
    {make_software_backend, 141, 0x16},
    {make_software_backend, 142, 0x5b},
    {make_software_backend, 144, 0xd0},
    {make_software_backend, 146, 0x5b},
    {make_software_backend, 148, 0x30},
    {make_software_backend, 149, 0x1c},
    {make_software_backend, 150, 0x5b},
    {make_software_backend, 152, 0xd0},
    {make_software_backend, 154, 0x5b},
    {make_software_backend, 156, 0xe0},
    {make_software_backend, 158, 0x5b},
    {make_software_backend, 161, 0x0b},
    {make_software_backend, 162, 0x5b},
    {make_software_backend, 164, 0xe0},
    {make_software_backend, 166, 0x5b},
    {make_software_backend, 169, 0x0b},
    {make_software_backend, 170, 0x5b},
    {make_software_backend, 172, 0x10},
    {make_software_backend, 173, 0x16},
    {make_software_backend, 174, 0x5b},
    {make_software_backend, 176, 0xd0},
    {make_software_backend, 178, 0x5b},
    {make_software_backend, 180, 0x30},
    {make_software_backend, 181, 0x1c},
    {make_software_backend, 182, 0x5b},
    {make_software_backend, 184, 0xd0},
    {make_software_backend, 186, 0x5b},
    {make_software_backend, 188, 0xe0},
    {make_software_backend, 190, 0x5b},
    {make_software_backend, 193, 0x0b},
    {make_software_backend, 194, 0x5b},
    {make_software_backend, 196, 0xe0},
    {make_software_backend, 198, 0x5b},
    {make_software_backend, 201, 0x0b},
    {make_software_backend, 202, 0x5b},
    {make_software_backend, 204, 0x10},
    {make_software_backend, 205, 0x16},
    {make_software_backend, 206, 0x5b},
    {make_software_backend, 208, 0xd0},
    {make_software_backend, 210, 0x5b},
    {make_software_backend, 212, 0x30},
    {make_software_backend, 213, 0x1c},
    {make_software_backend, 214, 0x5b},
    {make_software_backend, 216, 0xd0},
    {make_software_backend, 218, 0x5b},
    {make_software_backend, 220, 0xe0},
    {make_software_backend, 222, 0x5b},
    {make_software_backend, 225, 0x0b},
    {make_software_backend, 226, 0x5b},
    {make_software_backend, 228, 0xe0},
    {make_software_backend, 230, 0x5b},
    {make_software_backend, 233, 0x0b},
    {make_software_backend, 234, 0x5b},
    {make_software_backend, 236, 0x10},
    {make_software_backend, 237, 0x16},
    {make_software_backend, 238, 0x5b},
    {make_software_backend, 240, 0xd0},
    {make_software_backend, 242, 0x5b},
    {make_software_backend, 244, 0x30},
    {make_software_backend, 245, 0x1c},
    {make_software_backend, 246, 0x5b},
    {make_software_backend, 248, 0xd0},
    {make_software_backend, 250, 0x5b},
    {make_software_backend, 320, 0x02},
};
enum MakeSoftwareCalled : uint8_t { make_software_calls_worker };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MakeSoftwareCall {
    MakeSoftwareCalled called{};
    uint8_t argument_count{};
    MakeSoftwareRef arguments[3]{};
    MakeSoftwareRef result{};
};
inline constexpr MakeSoftwareCall make_software_calls[] = {
    {make_software_calls_worker, 3, {{-3, 0}, {-1, 0}, {make_software_backend, 0}}, {-1, 1}},
    {make_software_calls_worker, 3, {{-3, 0}, {-1, 0}, {make_software_backend, 0}}, {-1, 1}},
};
// End of reference cases zjmqmrsttv.
// Reference cases, generated: set skqgjmvsys, 3 cases. Do not edit by hand.
enum MaskModeBuffer : int8_t { mask_mode_factory };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MaskModeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MaskModeCase {
    MaskModeRef self{};
    uint32_t mask{};
    uint32_t factory_mask{};
    int32_t factory_index{};
    /// Index into mask_mode_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr MaskModeCase mask_mode_cases[] = {
    {{mask_mode_factory, 0}, 2163474723u, 53u, 0, 0, 8},
    {{mask_mode_factory, 0}, 0u, 53u, 511, 8, 4},
    {{mask_mode_factory, 0}, 53u, 53u, -1, 12, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MaskModeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MaskModeChange mask_mode_changes[] = {
    {mask_mode_factory, 4, 0x23},
    {mask_mode_factory, 5, 0x01},
    {mask_mode_factory, 6, 0xf4},
    {mask_mode_factory, 7, 0x80},
    {mask_mode_factory, 28, 0xff},
    {mask_mode_factory, 29, 0xff},
    {mask_mode_factory, 30, 0xff},
    {mask_mode_factory, 31, 0xff},
    {mask_mode_factory, 4, 0x00},
    {mask_mode_factory, 29, 0xff},
    {mask_mode_factory, 30, 0xff},
    {mask_mode_factory, 31, 0xff},
};
// End of reference cases skqgjmvsys.
// Reference cases, generated: set vknpgpyhhm, 6 cases. Do not edit by hand.
enum ReleaseDeviceBuffer : int8_t { release_device_backend, release_device_table, release_device_driver, release_device_device, release_device_primary, release_device_back };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseDeviceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReleaseDeviceCase {
    ReleaseDeviceRef self{};
    uint32_t backend_window{};
    uint8_t backend_full{};
    uint32_t backend_dc{};
    uint32_t backend_memory{};
    ReleaseDeviceRef backend_driver{};
    ReleaseDeviceRef backend_device{};
    ReleaseDeviceRef backend_primary{};
    ReleaseDeviceRef backend_back{};
    uint32_t backend_bitmap{};
    uint32_t backend_frame{};
    uint32_t backend_allocation{};
    uint32_t backend_cursor[4]{};
    uint32_t backend_blend_enabled{};
    uint32_t backend_weighted_blend{};
    uint8_t backend_key_enabled{};
    uint8_t backend_index_key{};
    uint16_t backend_sample_key{};
    int32_t backend_clip_left{};
    uint32_t backend_last_count{};
    uint32_t bitmap_fn{};
    uint32_t dc_fn{};
    uint32_t release_dc_fn{};
    /// Index into release_device_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_device_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ReleaseDeviceCase release_device_cases[] = {
    {{release_device_backend, 0}, 77u, 0u, 101u, 102u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 103u, 104u, 105u, {12u, 13u, 14u, 15u}, 0u, 0u, 0u, 0u, 0u, 0, 0u, 132608u, 132640u, 132672u, 0, 4, 0, 7},
    {{release_device_backend, 0}, 77u, 1u, 101u, 102u, {release_device_driver, 0}, {release_device_device, 0}, {release_device_primary, 0}, {release_device_back, 0}, 103u, 104u, 105u, {12u, 13u, 14u, 15u}, 0u, 0u, 0u, 0u, 0u, 0, 0u, 132608u, 132640u, 132672u, 4, 14, 7, 13},
    {{release_device_backend, 0}, 77u, 0u, 101u, 102u, {release_device_driver, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 103u, 104u, 105u, {12u, 13u, 14u, 15u}, 0u, 0u, 0u, 0u, 0u, 0, 0u, 132608u, 132640u, 132672u, 18, 6, 20, 8},
    {{release_device_backend, 0}, 77u, 1u, 101u, 102u, {-1, 0}, {release_device_device, 0}, {release_device_primary, 0}, {release_device_back, 0}, 103u, 0u, 105u, {12u, 13u, 14u, 15u}, 0u, 0u, 0u, 0u, 0u, 0, 0u, 132608u, 132640u, 132672u, 24, 4, 28, 7},
    {{release_device_backend, 0}, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u, {0u, 0u, 0u, 0u}, 0u, 0u, 0u, 0u, 0u, 0, 0u, 132608u, 132640u, 132672u, 28, 0, 35, 4},
    {{release_device_backend, 0}, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 162u, {0u, 0u, 0u, 0u}, 1u, 1u, 1u, 78u, 23964u, 123, 93u, 132608u, 132640u, 132672u, 28, 0, 39, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleaseDeviceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ReleaseDeviceChange release_device_changes[] = {
    {release_device_backend, 328, 0x00},
    {release_device_backend, 332, 0x00},
    {release_device_backend, 336, 0x00},
    {release_device_backend, 340, 0x00},
    {release_device_backend, 261, 0x00},
    {release_device_backend, 263, 0x00},
    {release_device_backend, 265, 0x00},
    {release_device_backend, 267, 0x00},
    {release_device_backend, 269, 0x00},
    {release_device_backend, 271, 0x00},
    {release_device_backend, 273, 0x00},
    {release_device_backend, 275, 0x00},
    {release_device_backend, 284, 0x00},
    {release_device_backend, 288, 0x00},
    {release_device_backend, 328, 0x00},
    {release_device_backend, 332, 0x00},
    {release_device_backend, 336, 0x00},
    {release_device_backend, 340, 0x00},
    {release_device_backend, 261, 0x00},
    {release_device_backend, 263, 0x00},
    {release_device_backend, 328, 0x00},
    {release_device_backend, 332, 0x00},
    {release_device_backend, 336, 0x00},
    {release_device_backend, 340, 0x00},
    {release_device_backend, 328, 0x00},
    {release_device_backend, 332, 0x00},
    {release_device_backend, 336, 0x00},
    {release_device_backend, 340, 0x00},
};
enum ReleaseDeviceCalled : uint8_t { release_device_calls_bitmap, release_device_calls_dc, release_device_calls_release_dc, release_device_calls_release, release_device_calls_normal, release_device_calls_free_frame, release_device_calls_free_block };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseDeviceCall {
    ReleaseDeviceCalled called{};
    uint8_t argument_count{};
    ReleaseDeviceRef arguments[3]{};
    ReleaseDeviceRef result{};
};
inline constexpr ReleaseDeviceCall release_device_calls[] = {
    {release_device_calls_bitmap, 1, {{-1, 103}}, {-1, 1}},
    {release_device_calls_dc, 1, {{-1, 102}}, {-1, 1}},
    {release_device_calls_release_dc, 2, {{-1, 77}, {-1, 101}}, {-1, 1}},
    {release_device_calls_free_block, 1, {{-1, 13}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 14}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 15}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 12}}, {-1, 0}},
    {release_device_calls_free_frame, 1, {{-1, 105}}, {-1, 0}},
    {release_device_calls_release, 1, {{release_device_back, 0}}, {-1, 0}},
    {release_device_calls_release, 1, {{release_device_primary, 0}}, {-1, 0}},
    {release_device_calls_normal, 3, {{release_device_device, 0}, {-1, 77}, {-1, 12}}, {-1, 0}},
    {release_device_calls_release, 1, {{release_device_device, 0}}, {-1, 0}},
    {release_device_calls_release, 1, {{release_device_driver, 0}}, {-1, 0}},
    {release_device_calls_bitmap, 1, {{-1, 103}}, {-1, 1}},
    {release_device_calls_dc, 1, {{-1, 102}}, {-1, 1}},
    {release_device_calls_release_dc, 2, {{-1, 77}, {-1, 101}}, {-1, 1}},
    {release_device_calls_free_block, 1, {{-1, 13}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 14}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 15}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 12}}, {-1, 0}},
    {release_device_calls_release, 1, {{release_device_driver, 0}}, {-1, 0}},
    {release_device_calls_bitmap, 1, {{-1, 103}}, {-1, 1}},
    {release_device_calls_dc, 1, {{-1, 102}}, {-1, 1}},
    {release_device_calls_release_dc, 2, {{-1, 77}, {-1, 101}}, {-1, 1}},
    {release_device_calls_free_block, 1, {{-1, 13}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 14}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 15}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 12}}, {-1, 0}},
    {release_device_calls_bitmap, 1, {{-1, 103}}, {-1, 1}},
    {release_device_calls_dc, 1, {{-1, 102}}, {-1, 1}},
    {release_device_calls_release_dc, 2, {{-1, 77}, {-1, 101}}, {-1, 1}},
    {release_device_calls_free_block, 1, {{-1, 13}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 14}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 15}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 12}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {release_device_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases vknpgpyhhm.
// Reference cases, generated: set ryhgqmngjp, 3 cases. Do not edit by hand.
enum ResetModeBuffer : int8_t { reset_mode_factory };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ResetModeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ResetModeCase {
    ResetModeRef self{};
    uint32_t factory_mask{};
    int32_t factory_index{};
    /// Index into reset_mode_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ResetModeCase reset_mode_cases[] = {
    {{reset_mode_factory, 0}, 53u, 0, 0, 4},
    {{reset_mode_factory, 0}, 53u, 511, 4, 3},
    {{reset_mode_factory, 0}, 53u, -1, 7, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ResetModeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ResetModeChange reset_mode_changes[] = {
    {reset_mode_factory, 28, 0xff},
    {reset_mode_factory, 29, 0xff},
    {reset_mode_factory, 30, 0xff},
    {reset_mode_factory, 31, 0xff},
    {reset_mode_factory, 29, 0xff},
    {reset_mode_factory, 30, 0xff},
    {reset_mode_factory, 31, 0xff},
};
// End of reference cases ryhgqmngjp.
// Reference cases, generated: set pztxxzwpzw, 1 case. Do not edit by hand.
enum ResetSoftwareBuffer : int8_t { reset_software_backend };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ResetSoftwareRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ResetSoftwareCase {
    ResetSoftwareRef self{};
    /// Index into reset_software_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ResetSoftwareCase reset_software_cases[] = {
    {{reset_software_backend, 0}, 0, 269},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ResetSoftwareChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ResetSoftwareChange reset_software_changes[] = {
    {reset_software_backend, 252, 0x00},
    {reset_software_backend, 253, 0x00},
    {reset_software_backend, 254, 0x00},
    {reset_software_backend, 255, 0x00},
    {reset_software_backend, 256, 0x00},
    {reset_software_backend, 257, 0x00},
    {reset_software_backend, 258, 0x00},
    {reset_software_backend, 259, 0x00},
    {reset_software_backend, 260, 0x00},
    {reset_software_backend, 261, 0x00},
    {reset_software_backend, 262, 0x00},
    {reset_software_backend, 263, 0x00},
    {reset_software_backend, 264, 0x00},
    {reset_software_backend, 265, 0x00},
    {reset_software_backend, 266, 0x00},
    {reset_software_backend, 267, 0x00},
    {reset_software_backend, 268, 0x00},
    {reset_software_backend, 269, 0x00},
    {reset_software_backend, 270, 0x00},
    {reset_software_backend, 271, 0x00},
    {reset_software_backend, 272, 0x00},
    {reset_software_backend, 273, 0x00},
    {reset_software_backend, 274, 0x00},
    {reset_software_backend, 275, 0x00},
    {reset_software_backend, 276, 0x00},
    {reset_software_backend, 277, 0x00},
    {reset_software_backend, 278, 0x00},
    {reset_software_backend, 279, 0x00},
    {reset_software_backend, 280, 0x00},
    {reset_software_backend, 281, 0x00},
    {reset_software_backend, 282, 0x00},
    {reset_software_backend, 283, 0x00},
    {reset_software_backend, 284, 0x00},
    {reset_software_backend, 285, 0x00},
    {reset_software_backend, 286, 0x00},
    {reset_software_backend, 287, 0x00},
    {reset_software_backend, 288, 0x00},
    {reset_software_backend, 289, 0x00},
    {reset_software_backend, 290, 0x00},
    {reset_software_backend, 291, 0x00},
    {reset_software_backend, 292, 0x00},
    {reset_software_backend, 293, 0x00},
    {reset_software_backend, 294, 0x00},
    {reset_software_backend, 295, 0x00},
    {reset_software_backend, 296, 0x00},
    {reset_software_backend, 297, 0x00},
    {reset_software_backend, 298, 0x00},
    {reset_software_backend, 299, 0x00},
    {reset_software_backend, 300, 0x00},
    {reset_software_backend, 301, 0x00},
    {reset_software_backend, 302, 0x00},
    {reset_software_backend, 303, 0x00},
    {reset_software_backend, 320, 0x02},
    {reset_software_backend, 321, 0x00},
    {reset_software_backend, 322, 0x00},
    {reset_software_backend, 323, 0x00},
    {reset_software_backend, 324, 0x00},
    {reset_software_backend, 328, 0x00},
    {reset_software_backend, 329, 0x00},
    {reset_software_backend, 330, 0x00},
    {reset_software_backend, 331, 0x00},
    {reset_software_backend, 332, 0x00},
    {reset_software_backend, 333, 0x00},
    {reset_software_backend, 334, 0x00},
    {reset_software_backend, 335, 0x00},
    {reset_software_backend, 336, 0x00},
    {reset_software_backend, 337, 0x00},
    {reset_software_backend, 338, 0x00},
    {reset_software_backend, 339, 0x00},
    {reset_software_backend, 340, 0x00},
    {reset_software_backend, 341, 0x00},
    {reset_software_backend, 342, 0x00},
    {reset_software_backend, 343, 0x00},
    {reset_software_backend, 352, 0x00},
    {reset_software_backend, 353, 0x00},
    {reset_software_backend, 354, 0x00},
    {reset_software_backend, 355, 0x00},
    {reset_software_backend, 380, 0x00},
    {reset_software_backend, 381, 0x00},
    {reset_software_backend, 382, 0x00},
    {reset_software_backend, 383, 0x00},
    {reset_software_backend, 384, 0x00},
    {reset_software_backend, 385, 0x00},
    {reset_software_backend, 386, 0x00},
    {reset_software_backend, 387, 0x00},
    {reset_software_backend, 388, 0x00},
    {reset_software_backend, 389, 0x00},
    {reset_software_backend, 390, 0x00},
    {reset_software_backend, 391, 0x00},
    {reset_software_backend, 392, 0x00},
    {reset_software_backend, 393, 0x00},
    {reset_software_backend, 394, 0x00},
    {reset_software_backend, 395, 0x00},
    {reset_software_backend, 396, 0x00},
    {reset_software_backend, 397, 0x00},
    {reset_software_backend, 398, 0x00},
    {reset_software_backend, 399, 0x00},
    {reset_software_backend, 400, 0x00},
    {reset_software_backend, 401, 0x00},
    {reset_software_backend, 402, 0x00},
    {reset_software_backend, 403, 0x00},
    {reset_software_backend, 404, 0x00},
    {reset_software_backend, 405, 0x00},
    {reset_software_backend, 406, 0x00},
    {reset_software_backend, 407, 0x00},
    {reset_software_backend, 408, 0x00},
    {reset_software_backend, 409, 0x00},
    {reset_software_backend, 410, 0x00},
    {reset_software_backend, 411, 0x00},
    {reset_software_backend, 412, 0x00},
    {reset_software_backend, 413, 0x00},
    {reset_software_backend, 414, 0x00},
    {reset_software_backend, 415, 0x00},
    {reset_software_backend, 416, 0x00},
    {reset_software_backend, 417, 0x00},
    {reset_software_backend, 418, 0x00},
    {reset_software_backend, 419, 0x00},
    {reset_software_backend, 420, 0x00},
    {reset_software_backend, 421, 0x00},
    {reset_software_backend, 422, 0x00},
    {reset_software_backend, 423, 0x00},
    {reset_software_backend, 424, 0x00},
    {reset_software_backend, 425, 0x00},
    {reset_software_backend, 426, 0x00},
    {reset_software_backend, 427, 0x00},
    {reset_software_backend, 428, 0x00},
    {reset_software_backend, 429, 0x00},
    {reset_software_backend, 430, 0x00},
    {reset_software_backend, 431, 0x00},
    {reset_software_backend, 432, 0x00},
    {reset_software_backend, 433, 0x00},
    {reset_software_backend, 434, 0x00},
    {reset_software_backend, 435, 0x00},
    {reset_software_backend, 436, 0x00},
    {reset_software_backend, 437, 0x00},
    {reset_software_backend, 438, 0x00},
    {reset_software_backend, 439, 0x00},
    {reset_software_backend, 440, 0x00},
    {reset_software_backend, 441, 0x00},
    {reset_software_backend, 442, 0x00},
    {reset_software_backend, 443, 0x00},
    {reset_software_backend, 444, 0x00},
    {reset_software_backend, 445, 0x00},
    {reset_software_backend, 446, 0x00},
    {reset_software_backend, 447, 0x00},
    {reset_software_backend, 448, 0x00},
    {reset_software_backend, 449, 0x00},
    {reset_software_backend, 450, 0x00},
    {reset_software_backend, 451, 0x00},
    {reset_software_backend, 452, 0x00},
    {reset_software_backend, 453, 0x00},
    {reset_software_backend, 454, 0x00},
    {reset_software_backend, 455, 0x00},
    {reset_software_backend, 456, 0x00},
    {reset_software_backend, 457, 0x00},
    {reset_software_backend, 458, 0x00},
    {reset_software_backend, 459, 0x00},
    {reset_software_backend, 460, 0x00},
    {reset_software_backend, 461, 0x00},
    {reset_software_backend, 462, 0x00},
    {reset_software_backend, 463, 0x00},
    {reset_software_backend, 464, 0x00},
    {reset_software_backend, 465, 0x00},
    {reset_software_backend, 466, 0x00},
    {reset_software_backend, 467, 0x00},
    {reset_software_backend, 468, 0x00},
    {reset_software_backend, 469, 0x00},
    {reset_software_backend, 470, 0x00},
    {reset_software_backend, 471, 0x00},
    {reset_software_backend, 472, 0x00},
    {reset_software_backend, 473, 0x00},
    {reset_software_backend, 474, 0x00},
    {reset_software_backend, 475, 0x00},
    {reset_software_backend, 476, 0x00},
    {reset_software_backend, 477, 0x00},
    {reset_software_backend, 478, 0x00},
    {reset_software_backend, 479, 0x00},
    {reset_software_backend, 480, 0x00},
    {reset_software_backend, 481, 0x00},
    {reset_software_backend, 482, 0x00},
    {reset_software_backend, 483, 0x00},
    {reset_software_backend, 484, 0x00},
    {reset_software_backend, 485, 0x00},
    {reset_software_backend, 486, 0x00},
    {reset_software_backend, 487, 0x00},
    {reset_software_backend, 488, 0x00},
    {reset_software_backend, 489, 0x00},
    {reset_software_backend, 490, 0x00},
    {reset_software_backend, 491, 0x00},
    {reset_software_backend, 492, 0x00},
    {reset_software_backend, 493, 0x00},
    {reset_software_backend, 494, 0x00},
    {reset_software_backend, 495, 0x00},
    {reset_software_backend, 496, 0x00},
    {reset_software_backend, 497, 0x00},
    {reset_software_backend, 498, 0x00},
    {reset_software_backend, 499, 0x00},
    {reset_software_backend, 500, 0x00},
    {reset_software_backend, 501, 0x00},
    {reset_software_backend, 502, 0x00},
    {reset_software_backend, 503, 0x00},
    {reset_software_backend, 504, 0x00},
    {reset_software_backend, 505, 0x00},
    {reset_software_backend, 506, 0x00},
    {reset_software_backend, 507, 0x00},
    {reset_software_backend, 508, 0x00},
    {reset_software_backend, 509, 0x00},
    {reset_software_backend, 510, 0x00},
    {reset_software_backend, 511, 0x00},
    {reset_software_backend, 512, 0x00},
    {reset_software_backend, 513, 0x00},
    {reset_software_backend, 514, 0x00},
    {reset_software_backend, 515, 0x00},
    {reset_software_backend, 516, 0x00},
    {reset_software_backend, 517, 0x00},
    {reset_software_backend, 518, 0x00},
    {reset_software_backend, 519, 0x00},
    {reset_software_backend, 520, 0x00},
    {reset_software_backend, 521, 0x00},
    {reset_software_backend, 522, 0x00},
    {reset_software_backend, 523, 0x00},
    {reset_software_backend, 524, 0x00},
    {reset_software_backend, 525, 0x00},
    {reset_software_backend, 526, 0x00},
    {reset_software_backend, 527, 0x00},
    {reset_software_backend, 528, 0x00},
    {reset_software_backend, 529, 0x00},
    {reset_software_backend, 530, 0x00},
    {reset_software_backend, 531, 0x00},
    {reset_software_backend, 532, 0x00},
    {reset_software_backend, 533, 0x00},
    {reset_software_backend, 534, 0x00},
    {reset_software_backend, 535, 0x00},
    {reset_software_backend, 536, 0x00},
    {reset_software_backend, 537, 0x00},
    {reset_software_backend, 538, 0x00},
    {reset_software_backend, 539, 0x00},
    {reset_software_backend, 540, 0x00},
    {reset_software_backend, 541, 0x00},
    {reset_software_backend, 542, 0x00},
    {reset_software_backend, 543, 0x00},
    {reset_software_backend, 544, 0x00},
    {reset_software_backend, 545, 0x00},
    {reset_software_backend, 546, 0x00},
    {reset_software_backend, 547, 0x00},
    {reset_software_backend, 548, 0x00},
    {reset_software_backend, 549, 0x00},
    {reset_software_backend, 550, 0x00},
    {reset_software_backend, 551, 0x00},
    {reset_software_backend, 552, 0x00},
    {reset_software_backend, 553, 0x00},
    {reset_software_backend, 554, 0x00},
    {reset_software_backend, 555, 0x00},
    {reset_software_backend, 556, 0x00},
    {reset_software_backend, 557, 0x00},
    {reset_software_backend, 558, 0x00},
    {reset_software_backend, 559, 0x00},
    {reset_software_backend, 560, 0x00},
    {reset_software_backend, 561, 0x00},
    {reset_software_backend, 562, 0x00},
    {reset_software_backend, 563, 0x00},
    {reset_software_backend, 564, 0x00},
    {reset_software_backend, 565, 0x00},
    {reset_software_backend, 566, 0x00},
    {reset_software_backend, 567, 0x00},
    {reset_software_backend, 568, 0x00},
    {reset_software_backend, 569, 0x00},
    {reset_software_backend, 570, 0x00},
    {reset_software_backend, 571, 0x00},
};
// End of reference cases pztxxzwpzw.
// Reference cases, generated: set xgqnrgszjn, 6 cases. Do not edit by hand.
enum ResizeBuffer : int8_t { resize_backend, resize_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ResizeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ResizeCase {
    ResizeRef self{};
    uint32_t width{};
    uint32_t height{};
    ResizeRef backend_table{};
    uint32_t backend_instance{};
    uint32_t backend_window{};
    uint32_t backend_width{};
    uint32_t backend_height{};
    uint32_t backend_depth{};
    uint8_t backend_full{};
    uint32_t backend_mode{};
    uint8_t backend_extended{};
    uint32_t backend_cursor{};
    uint32_t exchange_fn{};
    uint32_t signal_fn{};
    uint32_t wait_fn{};
    uint32_t owner{};
    uint32_t event{};
    uint32_t result{};
    /// Index into resize_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into resize_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ResizeCase resize_cases[] = {
    {{resize_backend, 0}, 800u, 600u, {resize_table, 0}, 57u, 74u, 800u, 600u, 16u, 0u, 15u, 118u, 57u, 132608u, 132640u, 132672u, 0u, 83u, 1u, 0, 0, 0, 0},
    {{resize_backend, 0}, 640u, 480u, {resize_table, 0}, 57u, 74u, 800u, 600u, 16u, 0u, 15u, 118u, 58u, 132608u, 132640u, 132672u, 0u, 83u, 4864u, 0, 2, 0, 8},
    {{resize_backend, 0}, 800u, 600u, {resize_table, 0}, 57u, 74u, 800u, 600u, 16u, 1u, 15u, 118u, 59u, 132608u, 132640u, 132672u, 4660u, 83u, 1u, 2, 0, 8, 0},
    {{resize_backend, 0}, 640u, 480u, {resize_table, 0}, 57u, 74u, 800u, 600u, 16u, 1u, 15u, 118u, 60u, 132608u, 132640u, 132672u, 4660u, 83u, 4864u, 2, 2, 8, 6},
    {{resize_backend, 0}, 800u, 600u, {resize_table, 0}, 57u, 74u, 800u, 600u, 16u, 5u, 15u, 118u, 61u, 132608u, 132640u, 132672u, 11u, 83u, 1u, 4, 0, 14, 0},
    {{resize_backend, 0}, 640u, 480u, {resize_table, 0}, 57u, 74u, 800u, 600u, 16u, 5u, 15u, 118u, 62u, 132608u, 132640u, 132672u, 11u, 83u, 4864u, 4, 2, 14, 10},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ResizeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ResizeChange resize_changes[] = {
    {resize_backend, 320, 0x02},
    {resize_backend, 328, 0x00},
    {resize_backend, 320, 0x02},
    {resize_backend, 328, 0x00},
    {resize_backend, 320, 0x02},
    {resize_backend, 328, 0x00},
};
enum ResizeCalled : uint8_t { resize_calls_exchange, resize_calls_signal, resize_calls_wait, resize_calls_init, resize_calls_resize, resize_calls_free_block };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ResizeCall {
    ResizeCalled called{};
    uint8_t argument_count{};
    ResizeRef arguments[8]{};
    ResizeRef result{};
};
inline constexpr ResizeCall resize_calls[] = {
    {resize_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {resize_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {resize_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {resize_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {resize_calls_free_block, 1, {{-1, 58}}, {-1, 0}},
    {resize_calls_init, 8, {{resize_backend, 0}, {-1, 57}, {-1, 74}, {-1, 0}, {-1, 640}, {-1, 480}, {-1, 16}, {-1, 0}}, {-1, 4864}},
    {resize_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {resize_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {resize_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 4660}},
    {resize_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {resize_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {resize_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {resize_calls_free_block, 1, {{-1, 60}}, {-1, 0}},
    {resize_calls_init, 8, {{resize_backend, 0}, {-1, 57}, {-1, 74}, {-1, 0}, {-1, 640}, {-1, 480}, {-1, 16}, {-1, 1}}, {-1, 4864}},
    {resize_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 11}},
    {resize_calls_wait, 2, {{-1, 83}, {-1, 4294967295}}, {-1, 0}},
    {resize_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {resize_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {resize_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {resize_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {resize_calls_free_block, 1, {{-1, 62}}, {-1, 0}},
    {resize_calls_init, 8, {{resize_backend, 0}, {-1, 57}, {-1, 74}, {-1, 0}, {-1, 640}, {-1, 480}, {-1, 16}, {-1, 5}}, {-1, 4864}},
    {resize_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {resize_calls_signal, 1, {{-1, 83}}, {-1, 1}},
};
// End of reference cases xgqnrgszjn.
// Reference cases, generated: set smmtsyqpzp, 19 cases. Do not edit by hand.
enum ShowFrameBuffer : int8_t { show_frame_backend, show_frame_screen, show_frame_page, show_frame_table, show_frame_methods, show_frame_saved, show_frame_frame, show_frame_target };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShowFrameRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ShowFrameCase {
    ShowFrameRef self{};
    uint32_t backend_window{};
    uint32_t backend_width{};
    uint32_t backend_height{};
    uint8_t backend_full{};
    uint8_t backend_mark{};
    uint32_t backend_words[7]{};
    uint32_t backend_memory{};
    ShowFrameRef backend_primary{};
    ShowFrameRef backend_back{};
    uint32_t backend_convert{};
    ShowFrameRef backend_frame{};
    uint8_t backend_phase{};
    ShowFrameRef backend_cursor[4]{};
    uint32_t backend_next[7]{};
    uint16_t frame_pixels[8]{};
    uint32_t exchange_fn{};
    uint32_t signal_fn{};
    uint32_t wait_fn{};
    uint32_t get_dc_fn{};
    uint32_t blit_fn{};
    uint32_t error_fn{};
    uint32_t message_fn{};
    uint32_t release_dc_fn{};
    uint32_t rect_fn{};
    uint32_t position_fn{};
    uint32_t owner{};
    uint32_t event{};
    /// Index into show_frame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into show_frame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ShowFrameCase show_frame_cases[] = {
    {{show_frame_backend, 0}, 42u, 4u, 2u, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, 911u, {show_frame_screen, 0}, {-1, 0}, 0u, {show_frame_frame, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 31u, 4660u, 32819u, 43981u, 65535u, 32768u, 31744u}, 132608u, 132640u, 132672u, 132704u, 132736u, 132768u, 132800u, 132832u, 132864u, 132896u, 0u, 83u, 0, 0, 0, 8},
    {{show_frame_backend, 0}, 42u, 4u, 2u, 0u, 0u, {31u, 1u, 1u, 8u, 5u, 26u, 15u}, 911u, {show_frame_screen, 0}, {-1, 0}, 0u, {show_frame_frame, 0}, 1u, {{-1, 13}, {-1, 14}, {-1, 15}, {-1, 16}}, {43u, 2u, 2u, 4u, 9u, 71u, 87u}, {1u, 31u, 4660u, 32819u, 43981u, 65535u, 32768u, 31744u}, 132608u, 132640u, 132672u, 132704u, 132736u, 132768u, 132800u, 132832u, 132864u, 132896u, 0u, 83u, 0, 0, 8, 6},
    {{show_frame_backend, 0}, 42u, 4u, 2u, 0u, 1u, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, 911u, {show_frame_screen, 0}, {-1, 0}, 0u, {show_frame_frame, 0}, 1u, {{-1, 13}, {-1, 14}, {-1, 15}, {-1, 16}}, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 31u, 4660u, 32819u, 43981u, 65535u, 32768u, 31744u}, 132608u, 132640u, 132672u, 132704u, 132736u, 132768u, 132800u, 132832u, 132864u, 132896u, 0u, 83u, 0, 0, 14, 6},
    {{show_frame_backend, 0}, 42u, 4u, 2u, 0u, 1u, {31u, 1u, 1u, 8u, 5u, 26u, 15u}, 911u, {show_frame_screen, 0}, {-1, 0}, 1u, {show_frame_frame, 0}, 1u, {{-1, 13}, {-1, 14}, {-1, 15}, {-1, 16}}, {43u, 2u, 2u, 4u, 9u, 71u, 87u}, {1u, 31u, 4660u, 32819u, 43981u, 65535u, 32768u, 31744u}, 132608u, 132640u, 132672u, 132704u, 132736u, 132768u, 132800u, 132832u, 132864u, 132896u, 0u, 83u, 0, 29, 20, 19},
    {{show_frame_backend, 0}, 42u, 4u, 2u, 0u, 1u, {43u, 2u, 2u, 8u, 5u, 26u, 15u}, 911u, {show_frame_screen, 0}, {-1, 0}, 1u, {show_frame_frame, 0}, 1u, {{-1, 13}, {show_frame_saved, 0}, {-1, 15}, {-1, 16}}, {43u, 2u, 2u, 4u, 9u, 71u, 87u}, {1u, 31u, 4660u, 32819u, 43981u, 65535u, 32768u, 31744u}, 132608u, 132640u, 132672u, 132704u, 132736u, 132768u, 132800u, 132832u, 132864u, 132896u, 0u, 83u, 29, 12, 39, 10},
    {{show_frame_backend, 0}, 42u, 4u, 2u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, 911u, {show_frame_screen, 0}, {-1, 0}, 0u, {show_frame_frame, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 31u, 4660u, 32819u, 43981u, 65535u, 32768u, 31744u}, 132608u, 132640u, 132672u, 132704u, 132736u, 132768u, 132800u, 132832u, 132864u, 132896u, 0u, 83u, 41, 16, 49, 6},
    {{show_frame_backend, 0}, 42u, 4u, 2u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, 911u, {show_frame_screen, 0}, {-1, 0}, 1u, {show_frame_frame, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 31u, 4660u, 32819u, 43981u, 65535u, 32768u, 31744u}, 132608u, 132640u, 132672u, 132704u, 132736u, 132768u, 132800u, 132832u, 132864u, 132896u, 0u, 83u, 57, 16, 55, 6},
    {{show_frame_backend, 0}, 42u, 4u, 2u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, 911u, {show_frame_screen, 0}, {show_frame_page, 0}, 0u, {show_frame_frame, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 31u, 4660u, 32819u, 43981u, 65535u, 32768u, 31744u}, 132608u, 132640u, 132672u, 132704u, 132736u, 132768u, 132800u, 132832u, 132864u, 132896u, 0u, 83u, 73, 16, 61, 7},
    {{show_frame_backend, 0}, 42u, 4u, 2u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, 911u, {show_frame_screen, 0}, {show_frame_page, 0}, 1u, {show_frame_frame, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 31u, 4660u, 32819u, 43981u, 65535u, 32768u, 31744u}, 132608u, 132640u, 132672u, 132704u, 132736u, 132768u, 132800u, 132832u, 132864u, 132896u, 0u, 83u, 89, 16, 68, 7},
    {{show_frame_backend, 0}, 42u, 4u, 2u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, 911u, {show_frame_screen, 0}, {-1, 0}, 0u, {show_frame_frame, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 31u, 4660u, 32819u, 43981u, 65535u, 32768u, 31744u}, 132608u, 132640u, 132672u, 132704u, 132736u, 132768u, 132800u, 132832u, 132864u, 132896u, 0u, 83u, 105, 0, 75, 5},
    {{show_frame_backend, 0}, 42u, 4u, 2u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, 911u, {show_frame_screen, 0}, {show_frame_page, 0}, 0u, {show_frame_frame, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 31u, 4660u, 32819u, 43981u, 65535u, 32768u, 31744u}, 132608u, 132640u, 132672u, 132704u, 132736u, 132768u, 132800u, 132832u, 132864u, 132896u, 0u, 83u, 105, 0, 80, 6},
    {{show_frame_backend, 0}, 42u, 4u, 2u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, 911u, {show_frame_screen, 0}, {-1, 0}, 0u, {show_frame_frame, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 31u, 4660u, 32819u, 43981u, 65535u, 32768u, 31744u}, 132608u, 132640u, 132672u, 132704u, 132736u, 132768u, 132800u, 132832u, 132864u, 132896u, 0u, 83u, 105, 0, 86, 5},
    {{show_frame_backend, 0}, 42u, 4u, 2u, 0u, 1u, {43u, 2u, 2u, 8u, 5u, 26u, 15u}, 911u, {show_frame_screen, 0}, {-1, 0}, 0u, {show_frame_frame, 0}, 1u, {{-1, 13}, {show_frame_saved, 0}, {-1, 15}, {-1, 16}}, {83u, 2u, 2u, 2147483649u, 2147483647u, 71u, 87u}, {1u, 31u, 4660u, 32819u, 43981u, 65535u, 32768u, 31744u}, 132608u, 132640u, 132672u, 132704u, 132736u, 132768u, 132800u, 132832u, 132864u, 132896u, 0u, 83u, 105, 21, 91, 11},
    {{show_frame_backend, 0}, 42u, 4u, 2u, 0u, 1u, {43u, 2u, 2u, 8u, 5u, 26u, 15u}, 911u, {show_frame_screen, 0}, {-1, 0}, 1u, {show_frame_frame, 0}, 1u, {{-1, 13}, {show_frame_saved, 0}, {-1, 15}, {-1, 16}}, {0u, 2u, 2u, 4u, 9u, 71u, 87u}, {1u, 31u, 4660u, 32819u, 43981u, 65535u, 32768u, 31744u}, 132608u, 132640u, 132672u, 132704u, 132736u, 132768u, 132800u, 132832u, 132864u, 132896u, 0u, 83u, 126, 12, 102, 10},
    {{show_frame_backend, 0}, 42u, 4u, 2u, 0u, 1u, {0u, 2u, 1u, 8u, 5u, 26u, 15u}, 911u, {show_frame_screen, 0}, {-1, 0}, 1u, {show_frame_frame, 0}, 1u, {{-1, 13}, {-1, 14}, {-1, 15}, {-1, 16}}, {34u, 2u, 2u, 4u, 9u, 71u, 87u}, {1u, 31u, 4660u, 32819u, 43981u, 65535u, 32768u, 31744u}, 132608u, 132640u, 132672u, 132704u, 132736u, 132768u, 132800u, 132832u, 132864u, 132896u, 0u, 83u, 138, 28, 112, 19},
    {{show_frame_backend, 0}, 42u, 4u, 2u, 0u, 1u, {43u, 1u, 2u, 8u, 5u, 26u, 15u}, 911u, {show_frame_screen, 0}, {-1, 0}, 0u, {show_frame_frame, 0}, 1u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {37u, 2u, 2u, 4u, 9u, 71u, 87u}, {1u, 31u, 4660u, 32819u, 43981u, 65535u, 32768u, 31744u}, 132608u, 132640u, 132672u, 132704u, 132736u, 132768u, 132800u, 132832u, 132864u, 132896u, 0u, 83u, 166, 27, 131, 15},
    {{show_frame_backend, 0}, 42u, 4u, 2u, 0u, 1u, {43u, 2u, 2u, 8u, 5u, 26u, 15u}, 911u, {show_frame_screen, 0}, {-1, 0}, 0u, {show_frame_frame, 0}, 1u, {{-1, 13}, {show_frame_saved, 0}, {-1, 15}, {-1, 16}}, {0u, 2u, 2u, 4u, 9u, 71u, 87u}, {1u, 31u, 4660u, 32819u, 43981u, 65535u, 32768u, 31744u}, 132608u, 132640u, 132672u, 132704u, 132736u, 132768u, 132800u, 132832u, 132864u, 132896u, 0u, 83u, 193, 12, 146, 10},
    {{show_frame_backend, 0}, 42u, 4u, 2u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, 911u, {show_frame_screen, 0}, {-1, 0}, 0u, {show_frame_frame, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 31u, 4660u, 32819u, 43981u, 65535u, 32768u, 31744u}, 132608u, 132640u, 132672u, 132704u, 132736u, 132768u, 132800u, 132832u, 132864u, 132896u, 0u, 83u, 205, 16, 156, 6},
    {{show_frame_backend, 0}, 42u, 4u, 2u, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, 911u, {show_frame_screen, 0}, {show_frame_page, 0}, 1u, {show_frame_frame, 0}, 0u, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 31u, 4660u, 32819u, 43981u, 65535u, 32768u, 31744u}, 132608u, 132640u, 132672u, 132704u, 132736u, 132768u, 132800u, 132832u, 132864u, 132896u, 0u, 83u, 221, 16, 162, 7},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShowFrameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ShowFrameChange show_frame_changes[] = {
    {show_frame_backend, 32, 0x2b},
    {show_frame_backend, 36, 0x02},
    {show_frame_backend, 40, 0x02},
    {show_frame_backend, 44, 0x04},
    {show_frame_backend, 48, 0x09},
    {show_frame_backend, 52, 0x47},
    {show_frame_backend, 56, 0x57},
    {show_frame_backend, 325, 0x00},
    {show_frame_backend, 328, 0x93},
    {show_frame_backend, 329, 0x01},
    {show_frame_backend, 332, 0x00},
    {show_frame_backend, 333, 0x17},
    {show_frame_backend, 335, 0x38},
    {show_frame_backend, 336, 0x91},
    {show_frame_backend, 337, 0x01},
    {show_frame_backend, 340, 0x92},
    {show_frame_backend, 341, 0x01},
    {show_frame_backend, 344, 0x05},
    {show_frame_backend, 348, 0xfe},
    {show_frame_backend, 349, 0xff},
    {show_frame_backend, 350, 0xff},
    {show_frame_backend, 351, 0xff},
    {show_frame_saved, 0, 0x41},
    {show_frame_saved, 2, 0xdf},
    {show_frame_saved, 3, 0xff},
    {show_frame_saved, 4, 0x8d},
    {show_frame_saved, 5, 0x57},
    {show_frame_saved, 6, 0x54},
    {show_frame_saved, 7, 0x24},
    {show_frame_backend, 344, 0x05},
    {show_frame_backend, 348, 0xfe},
    {show_frame_backend, 349, 0xff},
    {show_frame_backend, 350, 0xff},
    {show_frame_backend, 351, 0xff},
    {show_frame_saved, 0, 0x41},
    {show_frame_saved, 2, 0xdf},
    {show_frame_saved, 3, 0xff},
    {show_frame_saved, 4, 0x8d},
    {show_frame_saved, 5, 0x57},
    {show_frame_saved, 6, 0x54},
    {show_frame_saved, 7, 0x24},
    {show_frame_target, 0, 0x01},
    {show_frame_target, 1, 0x00},
    {show_frame_target, 2, 0x1f},
    {show_frame_target, 3, 0x00},
    {show_frame_target, 4, 0x34},
    {show_frame_target, 5, 0x12},
    {show_frame_target, 6, 0x33},
    {show_frame_target, 7, 0x80},
    {show_frame_target, 12, 0xcd},
    {show_frame_target, 13, 0xab},
    {show_frame_target, 14, 0xff},
    {show_frame_target, 15, 0xff},
    {show_frame_target, 16, 0x00},
    {show_frame_target, 17, 0x80},
    {show_frame_target, 18, 0x00},
    {show_frame_target, 19, 0x7c},
    {show_frame_target, 0, 0x01},
    {show_frame_target, 1, 0x00},
    {show_frame_target, 2, 0x1f},
    {show_frame_target, 3, 0x00},
    {show_frame_target, 4, 0x54},
    {show_frame_target, 5, 0x24},
    {show_frame_target, 6, 0x53},
    {show_frame_target, 7, 0x00},
    {show_frame_target, 12, 0x8d},
    {show_frame_target, 13, 0x57},
    {show_frame_target, 14, 0xdf},
    {show_frame_target, 15, 0xff},
    {show_frame_target, 16, 0x00},
    {show_frame_target, 17, 0x00},
    {show_frame_target, 18, 0x00},
    {show_frame_target, 19, 0xf8},
    {show_frame_target, 0, 0x01},
    {show_frame_target, 1, 0x00},
    {show_frame_target, 2, 0x1f},
    {show_frame_target, 3, 0x00},
    {show_frame_target, 4, 0x34},
    {show_frame_target, 5, 0x12},
    {show_frame_target, 6, 0x33},
    {show_frame_target, 7, 0x80},
    {show_frame_target, 12, 0xcd},
    {show_frame_target, 13, 0xab},
    {show_frame_target, 14, 0xff},
    {show_frame_target, 15, 0xff},
    {show_frame_target, 16, 0x00},
    {show_frame_target, 17, 0x80},
    {show_frame_target, 18, 0x00},
    {show_frame_target, 19, 0x7c},
    {show_frame_target, 0, 0x01},
    {show_frame_target, 1, 0x00},
    {show_frame_target, 2, 0x1f},
    {show_frame_target, 3, 0x00},
    {show_frame_target, 4, 0x54},
    {show_frame_target, 5, 0x24},
    {show_frame_target, 6, 0x53},
    {show_frame_target, 7, 0x00},
    {show_frame_target, 12, 0x8d},
    {show_frame_target, 13, 0x57},
    {show_frame_target, 14, 0xdf},
    {show_frame_target, 15, 0xff},
    {show_frame_target, 16, 0x00},
    {show_frame_target, 17, 0x00},
    {show_frame_target, 18, 0x00},
    {show_frame_target, 19, 0xf8},
    {show_frame_backend, 32, 0x53},
    {show_frame_backend, 44, 0x01},
    {show_frame_backend, 47, 0x80},
    {show_frame_backend, 48, 0xff},
    {show_frame_backend, 49, 0xff},
    {show_frame_backend, 50, 0xff},
    {show_frame_backend, 51, 0x7f},
    {show_frame_backend, 52, 0x47},
    {show_frame_backend, 56, 0x57},
    {show_frame_backend, 344, 0x05},
    {show_frame_backend, 348, 0xfe},
    {show_frame_backend, 349, 0xff},
    {show_frame_backend, 350, 0xff},
    {show_frame_backend, 351, 0xff},
    {show_frame_saved, 0, 0x21},
    {show_frame_saved, 2, 0xff},
    {show_frame_saved, 3, 0xff},
    {show_frame_saved, 4, 0xcd},
    {show_frame_saved, 5, 0xab},
    {show_frame_saved, 6, 0x34},
    {show_frame_saved, 7, 0x12},
    {show_frame_backend, 344, 0x05},
    {show_frame_backend, 348, 0xfe},
    {show_frame_backend, 349, 0xff},
    {show_frame_backend, 350, 0xff},
    {show_frame_backend, 351, 0xff},
    {show_frame_saved, 0, 0x41},
    {show_frame_saved, 2, 0xdf},
    {show_frame_saved, 3, 0xff},
    {show_frame_saved, 4, 0x8d},
    {show_frame_saved, 5, 0x57},
    {show_frame_saved, 6, 0x54},
    {show_frame_saved, 7, 0x24},
    {show_frame_backend, 32, 0x22},
    {show_frame_backend, 40, 0x02},
    {show_frame_backend, 44, 0x04},
    {show_frame_backend, 48, 0x09},
    {show_frame_backend, 52, 0x47},
    {show_frame_backend, 56, 0x57},
    {show_frame_backend, 325, 0x00},
    {show_frame_backend, 328, 0x93},
    {show_frame_backend, 329, 0x01},
    {show_frame_backend, 332, 0x00},
    {show_frame_backend, 333, 0x17},
    {show_frame_backend, 335, 0x38},
    {show_frame_backend, 336, 0x91},
    {show_frame_backend, 337, 0x01},
    {show_frame_backend, 340, 0x92},
    {show_frame_backend, 341, 0x01},
    {show_frame_backend, 344, 0x05},
    {show_frame_backend, 348, 0xfe},
    {show_frame_backend, 349, 0xff},
    {show_frame_backend, 350, 0xff},
    {show_frame_backend, 351, 0xff},
    {show_frame_saved, 0, 0x41},
    {show_frame_saved, 2, 0xdf},
    {show_frame_saved, 3, 0xff},
    {show_frame_saved, 4, 0x8d},
    {show_frame_saved, 5, 0x57},
    {show_frame_saved, 6, 0x54},
    {show_frame_saved, 7, 0x24},
    {show_frame_backend, 32, 0x25},
    {show_frame_backend, 36, 0x02},
    {show_frame_backend, 44, 0x04},
    {show_frame_backend, 48, 0x09},
    {show_frame_backend, 52, 0x47},
    {show_frame_backend, 56, 0x57},
    {show_frame_backend, 325, 0x00},
    {show_frame_backend, 328, 0x93},
    {show_frame_backend, 329, 0x01},
    {show_frame_backend, 333, 0x17},
    {show_frame_backend, 335, 0x38},
    {show_frame_backend, 336, 0x91},
    {show_frame_backend, 337, 0x01},
    {show_frame_backend, 340, 0x92},
    {show_frame_backend, 341, 0x01},
    {show_frame_backend, 344, 0x05},
    {show_frame_backend, 348, 0xfe},
    {show_frame_backend, 349, 0xff},
    {show_frame_backend, 350, 0xff},
    {show_frame_backend, 351, 0xff},
    {show_frame_saved, 0, 0x21},
    {show_frame_saved, 2, 0xff},
    {show_frame_saved, 3, 0xff},
    {show_frame_saved, 4, 0xcd},
    {show_frame_saved, 5, 0xab},
    {show_frame_saved, 6, 0x34},
    {show_frame_saved, 7, 0x12},
    {show_frame_backend, 344, 0x05},
    {show_frame_backend, 348, 0xfe},
    {show_frame_backend, 349, 0xff},
    {show_frame_backend, 350, 0xff},
    {show_frame_backend, 351, 0xff},
    {show_frame_saved, 0, 0x21},
    {show_frame_saved, 2, 0xff},
    {show_frame_saved, 3, 0xff},
    {show_frame_saved, 4, 0xcd},
    {show_frame_saved, 5, 0xab},
    {show_frame_saved, 6, 0x34},
    {show_frame_saved, 7, 0x12},
    {show_frame_target, 0, 0x01},
    {show_frame_target, 1, 0x00},
    {show_frame_target, 2, 0x1f},
    {show_frame_target, 3, 0x00},
    {show_frame_target, 4, 0x34},
    {show_frame_target, 5, 0x12},
    {show_frame_target, 6, 0x33},
    {show_frame_target, 7, 0x80},
    {show_frame_target, 12, 0xcd},
    {show_frame_target, 13, 0xab},
    {show_frame_target, 14, 0xff},
    {show_frame_target, 15, 0xff},
    {show_frame_target, 16, 0x00},
    {show_frame_target, 17, 0x80},
    {show_frame_target, 18, 0x00},
    {show_frame_target, 19, 0x7c},
    {show_frame_target, 0, 0x01},
    {show_frame_target, 1, 0x00},
    {show_frame_target, 2, 0x1f},
    {show_frame_target, 3, 0x00},
    {show_frame_target, 4, 0x54},
    {show_frame_target, 5, 0x24},
    {show_frame_target, 6, 0x53},
    {show_frame_target, 7, 0x00},
    {show_frame_target, 12, 0x8d},
    {show_frame_target, 13, 0x57},
    {show_frame_target, 14, 0xdf},
    {show_frame_target, 15, 0xff},
    {show_frame_target, 16, 0x00},
    {show_frame_target, 17, 0x00},
    {show_frame_target, 18, 0x00},
    {show_frame_target, 19, 0xf8},
};
enum ShowFrameCalled : uint8_t { show_frame_calls_exchange, show_frame_calls_signal, show_frame_calls_wait, show_frame_calls_get_dc, show_frame_calls_blit, show_frame_calls_error, show_frame_calls_message, show_frame_calls_release_dc, show_frame_calls_rect, show_frame_calls_position, show_frame_calls_lost, show_frame_calls_restore, show_frame_calls_lock, show_frame_calls_unlock, show_frame_calls_flip, show_frame_calls_allocate, show_frame_calls_free_block, show_frame_calls_prepare, show_frame_calls_save, show_frame_calls_paint };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShowFrameCall {
    ShowFrameCalled called{};
    uint8_t argument_count{};
    ShowFrameRef arguments[9]{};
    ShowFrameRef result{};
};
inline constexpr ShowFrameCall show_frame_calls[] = {
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {show_frame_calls_get_dc, 1, {{-1, 42}}, {-1, 610}},
    {show_frame_calls_blit, 9, {{-1, 610}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 2}, {-1, 911}, {-1, 0}, {-1, 0}, {-1, 13369376}}, {-1, 0}},
    {show_frame_calls_error, 0, {}, {-1, 18}},
    {show_frame_calls_message, 7, {{-1, 4096}, {-1, 0}, {-1, 18}, {-1, 0}, {-2, 0}, {-1, 256}, {-1, 0}}, {-1, 0}},
    {show_frame_calls_release_dc, 2, {{-1, 42}, {-1, 610}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {show_frame_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {show_frame_calls_get_dc, 1, {{-1, 42}}, {-1, 610}},
    {show_frame_calls_blit, 9, {{-1, 610}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 2}, {-1, 911}, {-1, 0}, {-1, 0}, {-1, 13369376}}, {-1, 1}},
    {show_frame_calls_release_dc, 2, {{-1, 42}, {-1, 610}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {show_frame_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {show_frame_calls_get_dc, 1, {{-1, 42}}, {-1, 610}},
    {show_frame_calls_blit, 9, {{-1, 610}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 2}, {-1, 911}, {-1, 0}, {-1, 0}, {-1, 13369376}}, {-1, 1}},
    {show_frame_calls_release_dc, 2, {{-1, 42}, {-1, 610}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {show_frame_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {show_frame_calls_free_block, 1, {{-1, 14}}, {-1, 0}},
    {show_frame_calls_free_block, 1, {{-1, 15}}, {-1, 0}},
    {show_frame_calls_free_block, 1, {{-1, 16}}, {-1, 0}},
    {show_frame_calls_allocate, 1, {{-1, 8}}, {show_frame_saved, 0}},
    {show_frame_calls_allocate, 1, {{-1, 8}}, {-1, 401}},
    {show_frame_calls_allocate, 1, {{-1, 8}}, {-1, 402}},
    {show_frame_calls_free_block, 1, {{-1, 13}}, {-1, 0}},
    {show_frame_calls_allocate, 1, {{-1, 8}}, {-1, 403}},
    {show_frame_calls_prepare, 1, {{show_frame_backend, 0}}, {-1, 0}},
    {show_frame_calls_rect, 2, {{-1, 42}, {-2, 0}}, {-1, 1}},
    {show_frame_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {show_frame_calls_save, 4, {{show_frame_backend, 0}, {show_frame_saved, 0}, {show_frame_frame, 0}, {-1, 4}}, {-1, 0}},
    {show_frame_calls_paint, 8, {{show_frame_backend, 0}, {-1, 0}, {show_frame_frame, 0}, {-1, 1}, {-1, 4294967285}, {-1, 4}, {-1, 2}, {-1, 4}}, {-1, 0}},
    {show_frame_calls_get_dc, 1, {{-1, 42}}, {-1, 610}},
    {show_frame_calls_blit, 9, {{-1, 610}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 2}, {-1, 911}, {-1, 0}, {-1, 0}, {-1, 13369376}}, {-1, 1}},
    {show_frame_calls_release_dc, 2, {{-1, 42}, {-1, 610}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {show_frame_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {show_frame_calls_rect, 2, {{-1, 42}, {-2, 0}}, {-1, 1}},
    {show_frame_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {show_frame_calls_save, 4, {{show_frame_backend, 0}, {show_frame_saved, 0}, {show_frame_frame, 0}, {-1, 4}}, {-1, 0}},
    {show_frame_calls_paint, 8, {{show_frame_backend, 0}, {-1, 0}, {show_frame_frame, 0}, {-1, 4294967293}, {-1, 4294967289}, {-1, 4}, {-1, 2}, {-1, 4}}, {-1, 0}},
    {show_frame_calls_get_dc, 1, {{-1, 42}}, {-1, 610}},
    {show_frame_calls_blit, 9, {{-1, 610}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 2}, {-1, 911}, {-1, 0}, {-1, 0}, {-1, 13369376}}, {-1, 1}},
    {show_frame_calls_release_dc, 2, {{-1, 42}, {-1, 610}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {show_frame_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {show_frame_calls_lost, 1, {{show_frame_screen, 0}}, {-1, 0}},
    {show_frame_calls_lock, 5, {{show_frame_screen, 0}, {-1, 0}, {-2, 0}, {-1, 33}, {-1, 0}}, {-1, 1}},
    {show_frame_calls_unlock, 2, {{show_frame_screen, 0}, {-1, 0}}, {-1, 0}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {show_frame_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {show_frame_calls_lost, 1, {{show_frame_screen, 0}}, {-1, 0}},
    {show_frame_calls_lock, 5, {{show_frame_screen, 0}, {-1, 0}, {-2, 0}, {-1, 33}, {-1, 0}}, {-1, 1}},
    {show_frame_calls_unlock, 2, {{show_frame_screen, 0}, {-1, 0}}, {-1, 0}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {show_frame_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {show_frame_calls_lost, 1, {{show_frame_screen, 0}}, {-1, 0}},
    {show_frame_calls_lock, 5, {{show_frame_page, 0}, {-1, 0}, {-2, 0}, {-1, 33}, {-1, 0}}, {-1, 1}},
    {show_frame_calls_unlock, 2, {{show_frame_page, 0}, {-1, 0}}, {-1, 0}},
    {show_frame_calls_flip, 3, {{show_frame_screen, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {show_frame_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {show_frame_calls_lost, 1, {{show_frame_screen, 0}}, {-1, 0}},
    {show_frame_calls_lock, 5, {{show_frame_page, 0}, {-1, 0}, {-2, 0}, {-1, 33}, {-1, 0}}, {-1, 1}},
    {show_frame_calls_unlock, 2, {{show_frame_page, 0}, {-1, 0}}, {-1, 0}},
    {show_frame_calls_flip, 3, {{show_frame_screen, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {show_frame_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {show_frame_calls_lost, 1, {{show_frame_screen, 0}}, {-1, 2289435074}},
    {show_frame_calls_restore, 1, {{show_frame_screen, 0}}, {-1, 2289435211}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {show_frame_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {show_frame_calls_lost, 1, {{show_frame_screen, 0}}, {-1, 2289435074}},
    {show_frame_calls_restore, 1, {{show_frame_screen, 0}}, {-1, 0}},
    {show_frame_calls_lock, 5, {{show_frame_page, 0}, {-1, 0}, {-2, 0}, {-1, 33}, {-1, 0}}, {-1, 4294967295}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {show_frame_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {show_frame_calls_lost, 1, {{show_frame_screen, 0}}, {-1, 0}},
    {show_frame_calls_lock, 5, {{show_frame_screen, 0}, {-1, 0}, {-2, 0}, {-1, 33}, {-1, 0}}, {-1, 4294967295}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {show_frame_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {show_frame_calls_prepare, 1, {{show_frame_backend, 0}}, {-1, 0}},
    {show_frame_calls_rect, 2, {{-1, 42}, {-2, 0}}, {-1, 1}},
    {show_frame_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {show_frame_calls_save, 4, {{show_frame_backend, 0}, {show_frame_saved, 0}, {show_frame_frame, 0}, {-1, 4}}, {-1, 0}},
    {show_frame_calls_paint, 8, {{show_frame_backend, 0}, {-1, 0}, {show_frame_frame, 0}, {-1, 2147483652}, {-1, 2147483647}, {-1, 4}, {-1, 2}, {-1, 4}}, {-1, 0}},
    {show_frame_calls_get_dc, 1, {{-1, 42}}, {-1, 610}},
    {show_frame_calls_blit, 9, {{-1, 610}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 2}, {-1, 911}, {-1, 0}, {-1, 0}, {-1, 13369376}}, {-1, 1}},
    {show_frame_calls_release_dc, 2, {{-1, 42}, {-1, 610}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {show_frame_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {show_frame_calls_rect, 2, {{-1, 42}, {-2, 0}}, {-1, 1}},
    {show_frame_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {show_frame_calls_save, 4, {{show_frame_backend, 0}, {show_frame_saved, 0}, {show_frame_frame, 0}, {-1, 4}}, {-1, 0}},
    {show_frame_calls_paint, 8, {{show_frame_backend, 0}, {-1, 0}, {show_frame_frame, 0}, {-1, 4294967293}, {-1, 4294967289}, {-1, 4}, {-1, 2}, {-1, 4}}, {-1, 0}},
    {show_frame_calls_get_dc, 1, {{-1, 42}}, {-1, 610}},
    {show_frame_calls_blit, 9, {{-1, 610}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 2}, {-1, 911}, {-1, 0}, {-1, 0}, {-1, 13369376}}, {-1, 1}},
    {show_frame_calls_release_dc, 2, {{-1, 42}, {-1, 610}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {show_frame_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {show_frame_calls_free_block, 1, {{-1, 14}}, {-1, 0}},
    {show_frame_calls_free_block, 1, {{-1, 15}}, {-1, 0}},
    {show_frame_calls_free_block, 1, {{-1, 16}}, {-1, 0}},
    {show_frame_calls_allocate, 1, {{-1, 8}}, {show_frame_saved, 0}},
    {show_frame_calls_allocate, 1, {{-1, 8}}, {-1, 401}},
    {show_frame_calls_allocate, 1, {{-1, 8}}, {-1, 402}},
    {show_frame_calls_free_block, 1, {{-1, 13}}, {-1, 0}},
    {show_frame_calls_allocate, 1, {{-1, 8}}, {-1, 403}},
    {show_frame_calls_prepare, 1, {{show_frame_backend, 0}}, {-1, 0}},
    {show_frame_calls_rect, 2, {{-1, 42}, {-2, 0}}, {-1, 1}},
    {show_frame_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {show_frame_calls_save, 4, {{show_frame_backend, 0}, {show_frame_saved, 0}, {show_frame_frame, 0}, {-1, 4}}, {-1, 0}},
    {show_frame_calls_paint, 8, {{show_frame_backend, 0}, {-1, 0}, {show_frame_frame, 0}, {-1, 1}, {-1, 4294967285}, {-1, 4}, {-1, 2}, {-1, 4}}, {-1, 0}},
    {show_frame_calls_get_dc, 1, {{-1, 42}}, {-1, 610}},
    {show_frame_calls_blit, 9, {{-1, 610}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 2}, {-1, 911}, {-1, 0}, {-1, 0}, {-1, 13369376}}, {-1, 1}},
    {show_frame_calls_release_dc, 2, {{-1, 42}, {-1, 610}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {show_frame_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {show_frame_calls_allocate, 1, {{-1, 8}}, {show_frame_saved, 0}},
    {show_frame_calls_allocate, 1, {{-1, 8}}, {-1, 401}},
    {show_frame_calls_allocate, 1, {{-1, 8}}, {-1, 402}},
    {show_frame_calls_allocate, 1, {{-1, 8}}, {-1, 403}},
    {show_frame_calls_prepare, 1, {{show_frame_backend, 0}}, {-1, 0}},
    {show_frame_calls_rect, 2, {{-1, 42}, {-2, 0}}, {-1, 1}},
    {show_frame_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {show_frame_calls_save, 4, {{show_frame_backend, 0}, {show_frame_saved, 0}, {show_frame_frame, 0}, {-1, 4}}, {-1, 0}},
    {show_frame_calls_paint, 8, {{show_frame_backend, 0}, {-1, 0}, {show_frame_frame, 0}, {-1, 1}, {-1, 4294967285}, {-1, 4}, {-1, 2}, {-1, 4}}, {-1, 0}},
    {show_frame_calls_get_dc, 1, {{-1, 42}}, {-1, 610}},
    {show_frame_calls_blit, 9, {{-1, 610}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 2}, {-1, 911}, {-1, 0}, {-1, 0}, {-1, 13369376}}, {-1, 1}},
    {show_frame_calls_release_dc, 2, {{-1, 42}, {-1, 610}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {show_frame_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {show_frame_calls_rect, 2, {{-1, 42}, {-2, 0}}, {-1, 1}},
    {show_frame_calls_position, 1, {{-2, 0}}, {-1, 1}},
    {show_frame_calls_save, 4, {{show_frame_backend, 0}, {show_frame_saved, 0}, {show_frame_frame, 0}, {-1, 4}}, {-1, 0}},
    {show_frame_calls_paint, 8, {{show_frame_backend, 0}, {-1, 0}, {show_frame_frame, 0}, {-1, 4294967293}, {-1, 4294967289}, {-1, 4}, {-1, 2}, {-1, 4}}, {-1, 0}},
    {show_frame_calls_get_dc, 1, {{-1, 42}}, {-1, 610}},
    {show_frame_calls_blit, 9, {{-1, 610}, {-1, 0}, {-1, 0}, {-1, 4}, {-1, 2}, {-1, 911}, {-1, 0}, {-1, 0}, {-1, 13369376}}, {-1, 1}},
    {show_frame_calls_release_dc, 2, {{-1, 42}, {-1, 610}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {show_frame_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {show_frame_calls_lost, 1, {{show_frame_screen, 0}}, {-1, 0}},
    {show_frame_calls_lock, 5, {{show_frame_screen, 0}, {-1, 0}, {-2, 0}, {-1, 33}, {-1, 0}}, {-1, 0}},
    {show_frame_calls_unlock, 2, {{show_frame_screen, 0}, {-1, 0}}, {-1, 0}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {show_frame_calls_signal, 1, {{-1, 83}}, {-1, 1}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {show_frame_calls_lost, 1, {{show_frame_screen, 0}}, {-1, 0}},
    {show_frame_calls_lock, 5, {{show_frame_page, 0}, {-1, 0}, {-2, 0}, {-1, 33}, {-1, 0}}, {-1, 0}},
    {show_frame_calls_unlock, 2, {{show_frame_page, 0}, {-1, 0}}, {-1, 0}},
    {show_frame_calls_flip, 3, {{show_frame_screen, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {show_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {show_frame_calls_signal, 1, {{-1, 83}}, {-1, 1}},
};
// End of reference cases smmtsyqpzp.
// clang-format on

/// Applies the recorded byte changes to the complete factory, including the bytes after the index.
template <class Case, class Changes>
void check_factory_reset(const Case& c, const Changes& changes) {
    KingdomsRendererFactory factory{};
    std::memset(&factory, 0xa5, sizeof(factory));
    factory.mask = c.factory_mask;
    factory.mode_index = c.factory_index;
    uint8_t expected[36];
    std::memcpy(expected, &factory, sizeof(expected));
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        OA_CHECK(change.buffer == c.self.buffer);
        expected[change.offset] = change.value;
    }
    if constexpr (requires { c.mask; })
        RendererFactory::set_mask(factory, c.mask);
    else
        RendererFactory::reset_mode_index(factory);
    OA_CHECK(std::memcmp(&factory, expected, sizeof(expected)) == 0);
}

/// Exercises both creation paths with the mode table and the backend selected by each case.
template <class Call>
struct FactoryRun {
    std::span<const Call> calls{};
    KingdomsRendererFactory factory{};
    KingdomsDrawPrefix fallback{};
    KingdomsDrawPrefix* object{};
    std::unique_ptr<KingdomsSoftwareBackend> software{};
    std::unique_ptr<KingdomsCardBackend> card{};
    std::unique_ptr<KingdomsFullScreenBackend> screen{};
    uint32_t types[4]{};
    uint32_t flags[4]{};
    oa_ref32 texts[4]{};

    /// Maps the two sets of buffer references to the same handles.
    static uint32_t value(auto ref) {
        if (ref.buffer == -1)
            return static_cast<uint32_t>(ref.offset);
        OA_CHECK(ref.offset == 0);
        return 100u + static_cast<uint32_t>(ref.buffer);
    }

    static constexpr uint32_t factory_handle = 100;
    static constexpr uint32_t backend_handle = 102;

    /// Checks a call in order, then supplies the reply recorded for it.
    uint32_t match(CreateFullCalled operation, std::initializer_list<uint32_t> arguments) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return 0;
        const auto& call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(static_cast<uint8_t>(call.called) == static_cast<uint8_t>(operation));
        OA_CHECK(call.argument_count == arguments.size());
        std::size_t i = 0;
        for (uint32_t argument : arguments) {
            if (i < call.argument_count)
                OA_CHECK(value(call.arguments[i]) == argument);
            ++i;
        }
        return value(call.result);
    }

    /// Resolves the selected mode's three tables or the existing backend.
    static uint8_t* resolve(void* context, oa_ref32 handle) {
        auto& run = *static_cast<FactoryRun*>(context);
        const auto index = run.factory.mode_index;
        if (handle == run.factory.mode_types) {
            run.types[index] = run.match(create_full_calls_kind, {factory_handle});
            return reinterpret_cast<uint8_t*>(run.types);
        }
        if (handle == run.factory.mode_flags) {
            run.flags[index] = run.match(create_full_calls_flags, {factory_handle});
            return reinterpret_cast<uint8_t*>(run.flags);
        }
        if (handle == run.factory.mode_texts) {
            run.texts[index] = run.match(create_full_calls_text, {factory_handle});
            return reinterpret_cast<uint8_t*>(run.texts);
        }
        OA_CHECK(handle == backend_handle);
        run.object = &run.fallback;
        return reinterpret_cast<uint8_t*>(run.object);
    }

    /// Adopts each allocation in the corresponding typed owner.
    template <class Backend>
    void construct(Backend& backend, CreateFullCalled operation, std::unique_ptr<Backend>& owner) {
        OA_CHECK(!object);
        object = &backend.draw;
        owner.reset(&backend);
        OA_CHECK(match(create_full_calls_allocate, {sizeof(Backend)}) == backend_handle);
        OA_CHECK(match(operation, {backend_handle}) == backend_handle);
        if (operation == create_full_calls_software)
            OA_CHECK(object->calls == fallback.calls);
        else
            object->calls = fallback.calls;
    }

    void run(const auto& c) {
        OA_CHECK(value(c.self) == factory_handle);
        factory.mode_index = static_cast<int32_t>(c.factory_index);
        factory.mode_types = 11;
        factory.mode_flags = 13;
        factory.mode_texts = 17;
        factory.calls = value(c.factory_table);
        fallback.calls = value(c.backend_table);
        const auto before = factory;

        FactoryHooks hooks{};
        hooks.context = this;
        hooks.access.context = this;
        hooks.access.resolve = resolve;
        hooks.software.context = this;
        hooks.software.draw_calls = 73;
        hooks.software.software_calls = fallback.calls;
        hooks.software.start_worker =
            [](void* context, KingdomsSoftwareBackend& backend, uint32_t stack) {
                auto& test = *static_cast<FactoryRun*>(context);
                OA_CHECK(fullscreen(backend) == 1);
                OA_CHECK(stack == 0);
                test.construct(backend, create_full_calls_software, test.software);
            };
        hooks.wide = [](void* context, KingdomsSoftwareBackend& backend) {
            auto& test = *static_cast<FactoryRun*>(context);
            test.construct(backend, create_full_calls_wide, test.software);
        };
        hooks.card = [](void* context, KingdomsCardBackend& backend) {
            auto& test = *static_cast<FactoryRun*>(context);
            test.construct(backend, create_full_calls_card, test.card);
        };
        hooks.screen = [](void* context, KingdomsFullScreenBackend& backend) {
            auto& test = *static_cast<FactoryRun*>(context);
            test.construct(backend, create_full_calls_screen, test.screen);
        };
        hooks.destroy = [](void* context, KingdomsDrawPrefix& draw, uint32_t release) {
            auto& test = *static_cast<FactoryRun*>(context);
            OA_CHECK(&draw == test.object);
            OA_CHECK(
                test.match(create_full_calls_destroy, {backend_handle, release}) == backend_handle
            );
            test.software.reset();
            test.card.reset();
            test.screen.reset();
            test.object = nullptr;
        };
        KingdomsDrawPrefix* result{};
        const auto width = static_cast<int32_t>(c.width);
        const auto height = static_cast<int32_t>(c.height);
        if constexpr (requires { c.extra; }) {
            hooks.init = [](void* context,
                            KingdomsDrawPrefix& draw,
                            oa_ref32 instance,
                            oa_ref32 window,
                            oa_ref32 text,
                            int32_t w,
                            int32_t h,
                            int32_t depth,
                            oa_ref32 extra,
                            uint32_t full) {
                auto& test = *static_cast<FactoryRun*>(context);
                OA_CHECK(&draw == test.object);
                return test.match(
                    create_full_calls_init,
                    {backend_handle,
                     instance,
                     window,
                     text,
                     static_cast<uint32_t>(w),
                     static_cast<uint32_t>(h),
                     static_cast<uint32_t>(depth),
                     extra,
                     full}
                );
            };
            result = RendererFactory::create_backend(
                factory,
                hooks,
                c.instance,
                c.window,
                width,
                height,
                static_cast<int32_t>(c.depth),
                value(c.extra)
            );
        } else {
            hooks.init_sized = [](void* context,
                                  KingdomsDrawPrefix& draw,
                                  oa_ref32 instance,
                                  oa_ref32 window,
                                  oa_ref32 text,
                                  int32_t w,
                                  int32_t h,
                                  int32_t depth,
                                  uint32_t full) {
                auto& test = *static_cast<FactoryRun*>(context);
                OA_CHECK(&draw == test.object);
                return test.match(
                    create_full_calls_init,
                    {backend_handle,
                     instance,
                     window,
                     text,
                     static_cast<uint32_t>(w),
                     static_cast<uint32_t>(h),
                     static_cast<uint32_t>(depth),
                     full}
                );
            };
            result = RendererFactory::create_sized(
                factory,
                hooks,
                c.instance,
                c.window,
                width,
                height,
                static_cast<int32_t>(value(c.depth))
            );
        }
        OA_CHECK(calls.empty());
        OA_CHECK(result == object);
        OA_CHECK((result ? backend_handle : 0) == value(c.result));
        OA_CHECK(std::memcmp(&factory, &before, sizeof(factory)) == 0);
    }
};

void check_factory() {
    for (const auto& c : mask_mode_cases)
        check_factory_reset(c, mask_mode_changes);
    for (const auto& c : reset_mode_cases)
        check_factory_reset(c, reset_mode_changes);
    for (const auto& c : create_full_cases) {
        FactoryRun<CreateFullCall> test{
            std::span(create_full_calls).subspan(c.first_call, c.call_count)
        };
        test.run(c);
    }
    for (const auto& c : create_sized_cases) {
        FactoryRun<CreateSizedCall> test{
            std::span(create_sized_calls).subspan(c.first_call, c.call_count)
        };
        test.run(c);
    }
}

/// Gives device references distinct handles with the same occupied bytes as the case.
oa_ref32 release_handle(ReleaseDeviceRef ref) {
    if (ref.buffer < 0)
        return static_cast<oa_ref32>(ref.offset);
    return 0x01000000u | (static_cast<oa_ref32>(ref.buffer) << 8);
}

struct ReleaseEvent {
    ReleaseDeviceCalled called{};
    oa_ref32 object{};
    oa_ref32 window{};
    uint32_t flags{};

    bool operator==(const ReleaseEvent&) const = default;
};

/// Provides owned storage while tracing the order in which resources are returned.
struct ReleaseTrace {
    oa_ref32 allocation{};
    std::vector<ReleaseEvent> events;

    void bind(SoftwareHooks& h) {
        h.context = this;
        h.access.context = this;
        h.access.resolve = [](void* context, PictureReference ref) -> uint8_t* {
            if (!ref)
                return nullptr;
            auto& trace = *static_cast<ReleaseTrace*>(context);
            trace.events.push_back(
                {ref == trace.allocation ? release_device_calls_free_frame
                                         : release_device_calls_free_block,
                 ref}
            );
            return new uint8_t[1]{};
        };
        h.release = [](void* context, oa_ref32 object) {
            static_cast<ReleaseTrace*>(context)->events.push_back(
                {release_device_calls_release, object}
            );
        };
        h.normal = [](void* context, oa_ref32 device, oa_ref32 window, uint32_t flags) {
            static_cast<ReleaseTrace*>(context)->events.push_back(
                {release_device_calls_normal, device, window, flags}
            );
        };
        h.delete_bitmap = [](void* context, oa_ref32 bitmap) {
            static_cast<ReleaseTrace*>(context)->events.push_back(
                {release_device_calls_bitmap, bitmap}
            );
        };
        h.delete_dc = [](void* context, oa_ref32 dc) {
            static_cast<ReleaseTrace*>(context)->events.push_back({release_device_calls_dc, dc});
        };
        h.release_dc = [](void* context, oa_ref32 window, oa_ref32 dc) {
            static_cast<ReleaseTrace*>(context)->events.push_back(
                {release_device_calls_release_dc, window, dc}
            );
        };
    }
};

/// Supplies both complete draw blocks before exercising a display operation.
void prepare_display(
    KingdomsSoftwareBackend& backend, const DrawSettings& settings, DrawFlags flags = {}
) {
    std::memcpy(backend.draw.block_before_marks, &settings, sizeof settings);
    std::memcpy(backend.draw.block_between_marks, &flags, sizeof flags);
}

/// Checks the complete backend after teardown and each release in order.
void check_release() {
    for (const auto& c : release_device_cases) {
        KingdomsSoftwareBackend backend{};
        DrawSettings settings{};
        settings.window = c.backend_window;
        prepare_display(backend, settings, {c.backend_full, 0});
        SoftwareFields fields{};
        fields.display.window_dc = c.backend_dc;
        fields.display.memory_dc = c.backend_memory;
        fields.display.driver = release_handle(c.backend_driver);
        fields.display.device = release_handle(c.backend_device);
        fields.display.primary = release_handle(c.backend_primary);
        fields.display.back = release_handle(c.backend_back);
        fields.display.bitmap = c.backend_bitmap;
        fields.display.frame = c.backend_frame;
        fields.display.allocation = c.backend_allocation;
        fields.frame.clip.x1 = c.backend_clip_left;
        fields.frame.counts[5][7] = c.backend_last_count;
        backend.blend_enabled = c.backend_blend_enabled;
        backend.weighted_blend = c.backend_weighted_blend;
        backend.key_enabled = c.backend_key_enabled;
        backend.index_key = c.backend_index_key;
        backend.sample_key = c.backend_sample_key;
        fields.frame.cursor = c.backend_cursor[0];
        for (size_t i = 0; i < 3; ++i)
            fields.frame.saved[i] = c.backend_cursor[i + 1];
        set_software_fields(backend, fields);
        std::array<uint8_t, sizeof backend> expected{};
        std::memcpy(expected.data(), &backend, expected.size());
        for (const auto& change :
             std::span(release_device_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == release_device_backend);
            expected[change.offset] = change.value;
        }

        std::vector<ReleaseEvent> events;
        for (const auto& call :
             std::span(release_device_calls).subspan(c.first_call, c.call_count)) {
            const auto first = release_handle(call.arguments[0]);
            // Discarding a null block requires no address lookup.
            if (call.called == release_device_calls_free_block && !first)
                continue;
            events.push_back(
                {call.called,
                 first,
                 call.argument_count > 1 ? release_handle(call.arguments[1]) : 0u,
                 call.argument_count > 2 ? release_handle(call.arguments[2]) : 0u}
            );
        }
        ReleaseTrace trace{};
        trace.allocation = c.backend_allocation;
        SoftwareHooks hooks{};
        trace.bind(hooks);
        render_log_blend_mode(backend, hooks);
        OA_CHECK(std::memcmp(&backend, expected.data(), expected.size()) == 0);
        OA_CHECK(backend.blend_enabled == c.backend_blend_enabled);
        OA_CHECK(backend.weighted_blend == c.backend_weighted_blend);
        OA_CHECK(backend.key_enabled == c.backend_key_enabled);
        OA_CHECK(backend.index_key == c.backend_index_key);
        OA_CHECK(backend.sample_key == c.backend_sample_key);
        OA_CHECK(trace.events == events);
    }
}

/// Each display operation has the same platform events, with a separate call list.
struct SizingEvents {
    uint8_t exchange{};
    uint8_t signal{};
    uint8_t wait{};
    uint8_t init{};
    uint8_t free_block{};
};

template <class Call>
struct SizingHost {
    SizingEvents events{};
    std::span<const Call> pending{};
    uint32_t event{};
    KingdomsSoftwareBackend& object;
    const KingdomsSoftwareBackend& expected;
    PaletteLock& lock;
    uint32_t expected_owner{};
    oa_ref32 cursor{};

    static uint8_t* resolve(void* context, oa_ref32 ref) {
        auto& host = *static_cast<SizingHost*>(context);
        // The saved backgrounds are empty, but the cursor image is still owned.
        for (int i = 0; i < 3; ++i) {
            const auto& release = host.take(host.events.free_block);
            OA_CHECK(release.arguments[0].offset == 0);
        }
        const auto& release = host.take(host.events.free_block);
        OA_CHECK(ref == host.cursor);
        OA_CHECK(release.arguments[0].offset == ref);
        OA_CHECK(host.lock.owner.load() == 4660);
        return new uint8_t[1]{};
    }

    const Call& take(uint8_t kind) {
        OA_CHECK(!pending.empty());
        if (pending.empty())
            std::abort();
        const auto& call = pending.front();
        pending = pending.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }

    static uint32_t exchange(void* context, uint32_t value) {
        auto& host = *static_cast<SizingHost*>(context);
        const auto& call = host.take(host.events.exchange);
        OA_CHECK(value == call.arguments[1].offset);
        if (value == 0) {
            OA_CHECK(host.lock.owner.load() == 0);
            host.expected_owner = 0;
        }
        return static_cast<uint32_t>(call.result.offset);
    }

    static void wait(void* context) {
        auto& host = *static_cast<SizingHost*>(context);
        const auto& call = host.take(host.events.wait);
        OA_CHECK(host.event == call.arguments[0].offset);
        OA_CHECK(host.lock.owner.load() == host.expected_owner);
    }

    static void signal(void* context) {
        auto& host = *static_cast<SizingHost*>(context);
        const auto& call = host.take(host.events.signal);
        OA_CHECK(host.event == call.arguments[0].offset);
        OA_CHECK(host.lock.owner.load() == 0);
    }

    static uint32_t rebuild(
        void* context,
        KingdomsSoftwareBackend& backend,
        oa_ref32 instance,
        oa_ref32 window,
        oa_ref32 text,
        int32_t width,
        int32_t height,
        int32_t depth,
        uint32_t full
    ) {
        auto& host = *static_cast<SizingHost*>(context);
        const auto& call = host.take(host.events.init);
        OA_CHECK(&host.object == &backend);
        OA_CHECK(host.lock.owner.load() == 4660);
        OA_CHECK(std::memcmp(&backend, &host.expected, sizeof backend) == 0);
        OA_CHECK(instance == call.arguments[1].offset);
        OA_CHECK(window == call.arguments[2].offset);
        OA_CHECK(text == call.arguments[3].offset);
        OA_CHECK(width == call.arguments[4].offset);
        OA_CHECK(height == call.arguments[5].offset);
        OA_CHECK(depth == call.arguments[6].offset);
        OA_CHECK(full == call.arguments[7].offset);
        return static_cast<uint32_t>(call.result.offset);
    }
};

template <class Case, class Change, class Call, class Invoke>
void check_size_request(
    const Case& c, const Change* changes, const Call* calls, SizingEvents events, Invoke invoke
) {
    KingdomsSoftwareBackend backend{};
    backend.draw.calls = static_cast<oa_ref32>(c.backend_table.buffer);
    DrawSettings settings{};
    settings.instance = c.backend_instance;
    settings.window = c.backend_window;
    settings.width = static_cast<int32_t>(c.backend_width);
    settings.height = static_cast<int32_t>(c.backend_height);
    settings.depth = static_cast<int32_t>(c.backend_depth);
    prepare_display(backend, settings, {c.backend_full, c.backend_extended});
    SoftwareFields fields{};
    fields.frame.mode = c.backend_mode;
    fields.frame.cursor = c.backend_cursor;
    set_software_fields(backend, fields);
    auto expected = backend;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto change = changes[c.first_change + i];
        OA_CHECK(change.buffer == c.self.buffer);
        reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
    }
    SoftwareHooks hooks{};
    using Host = SizingHost<Call>;
    Host host{
        events,
        {calls + c.first_call, c.call_count},
        c.event,
        backend,
        expected,
        hooks.lock,
        c.owner
    };
    hooks.context = &host;
    host.cursor = c.backend_cursor;
    hooks.access.context = &host;
    hooks.access.resolve = Host::resolve;
    hooks.lock.owner.store(c.owner);
    hooks.lock.hooks = {&host, Host::exchange, Host::wait, Host::signal};
    hooks.rebuild = Host::rebuild;
    OA_CHECK(invoke(backend, hooks) == c.result);
    OA_CHECK(host.pending.empty());
    OA_CHECK(hooks.lock.owner.load() == host.expected_owner);
    OA_CHECK(std::memcmp(&backend, &expected, sizeof backend) == 0);
}

void check_sizing() {
    for (const auto& c : change_flag_cases)
        check_size_request(
            c,
            change_flag_changes,
            change_flag_calls,
            {change_flag_calls_exchange,
             change_flag_calls_signal,
             change_flag_calls_wait,
             change_flag_calls_init,
             change_flag_calls_free_block},
            [&](auto& backend, auto& hooks) {
                return SoftwareBackend::set_mode_flag(backend, hooks, c.flag);
            }
        );
    for (const auto& c : change_size_cases)
        check_size_request(
            c,
            change_size_changes,
            change_size_calls,
            {change_size_calls_exchange,
             change_size_calls_signal,
             change_size_calls_wait,
             change_size_calls_init,
             change_size_calls_free_block},
            [&](auto& backend, auto& hooks) {
                return SoftwareBackend::set_size(
                    backend,
                    hooks,
                    static_cast<int32_t>(c.width),
                    static_cast<int32_t>(c.height),
                    static_cast<int32_t>(c.depth)
                );
            }
        );
    for (const auto& c : resize_cases)
        check_size_request(
            c,
            resize_changes,
            resize_calls,
            {resize_calls_exchange,
             resize_calls_signal,
             resize_calls_wait,
             resize_calls_init,
             resize_calls_free_block},
            [&](auto& backend, auto& hooks) {
                return SoftwareBackend::resize(
                    backend, hooks, static_cast<int32_t>(c.width), static_cast<int32_t>(c.height)
                );
            }
        );
}

/// Applies a case's byte changes to a copy of the input, retaining untouched bytes.
template <class Case, class Changes>
KingdomsSoftwareBackend
expected_backend(KingdomsSoftwareBackend backend, const Case& c, const Changes& changes) {
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count))
        if (change.buffer == c.self.buffer)
            reinterpret_cast<uint8_t*>(&backend)[change.offset] = change.value;
    return backend;
}

void check_lifetime() {
    for (const auto& c : reset_software_cases) {
        KingdomsSoftwareBackend backend{};
        std::memset(&backend, 0xa5, sizeof backend);
        const auto expected = expected_backend(backend, c, reset_software_changes);
        SoftwareBackend::reset_fields(backend);
        OA_CHECK(std::memcmp(&backend, &expected, sizeof backend) == 0);
    }
    for (const auto& c : make_software_cases) {
        KingdomsSoftwareBackend backend{};
        static_assert(sizeof backend.draw == sizeof c.backend_prefix);
        std::memcpy(&backend.draw, c.backend_prefix, sizeof backend.draw);
        const auto expected = expected_backend(backend, c, make_software_changes);
        const auto display = software_fields(expected).display;
        SoftwareHooks hooks{};
        hooks.draw_calls = 73;
        hooks.software_calls = expected.draw.calls;
        hooks.copy_indexed = display.spans[0][0];
        hooks.sample_span = display.spans[0][1];
        hooks.blend_span = display.spans[0][2];
        hooks.indexed_span = display.spans[0][4];
        hooks.skip_span = display.spans[0][5];
        hooks.scaled_span = display.spans[0][6];

        struct Start {
            KingdomsSoftwareBackend& object;
            const KingdomsSoftwareBackend& expected;
            std::span<const MakeSoftwareCall> calls;
        };

        Start start{
            backend, expected, std::span(make_software_calls).subspan(c.first_call, c.call_count)
        };
        hooks.context = &start;
        hooks.start_worker = [](void* ctx, KingdomsSoftwareBackend& object, uint32_t stack) {
            auto& h = *static_cast<Start*>(ctx);
            const auto& call = h.calls.front();
            OA_CHECK(call.called == make_software_calls_worker);
            OA_CHECK(call.arguments[1].offset == stack);
            OA_CHECK(&h.object == &object);
            OA_CHECK(std::memcmp(&object.draw, &h.expected.draw, sizeof object.draw) == 0);
            OA_CHECK(software_fields(object).frame.mode == 2);
            OA_CHECK(software_fields(object).display.spans[0][0] == 0);
            h.calls = h.calls.subspan(1);
        };
        auto& result = SoftwareBackend::construct(backend, hooks);
        OA_CHECK(c.result.buffer == c.self.buffer && &result == &backend);
        OA_CHECK(start.calls.empty());
        OA_CHECK(std::memcmp(&backend, &expected, sizeof backend) == 0);
    }
    for (const auto& c : end_software_cases) {
        KingdomsSoftwareBackend backend{};
        const auto expected = expected_backend(backend, c, end_software_changes);
        SoftwareHooks hooks{};
        hooks.draw_calls = expected.draw.calls;
        hooks.software_calls = 87;

        struct Stop {
            std::span<const EndSoftwareCall> calls;
            bool acknowledge{};
        };

        Stop stop{
            std::span(end_software_calls).subspan(c.first_call, c.call_count), c.first_call != 0
        };
        hooks.context = &stop;
        hooks.sleep = [](void* ctx, KingdomsSoftwareBackend& object, uint32_t ms) {
            auto& h = *static_cast<Stop*>(ctx);
            OA_CHECK(!h.calls.empty());
            if (h.calls.empty())
                std::abort();
            const auto call = h.calls.front();
            h.calls = h.calls.subspan(1);
            OA_CHECK(call.called == end_software_calls_sleep && call.arguments[0].offset == ms);
            OA_CHECK(object.draw.calls == 87);
            auto fields = software_fields(object);
            OA_CHECK(fields.frame.stop == 1);
            if (h.acknowledge) {
                fields.frame.stop = 0;
                set_software_fields(object, fields);
            }
        };
        SoftwareBackend::destroy(backend, hooks);
        OA_CHECK(stop.calls.size() == 1 && stop.calls.front().called == end_software_calls_release);
        OA_CHECK(std::memcmp(&backend, &expected, sizeof backend) == 0);
    }
}

/// Uses distinct handles for the display surfaces, input frame and temporary buffers.
struct FrameHost {
    std::span<const ShowFrameCall> calls;
    KingdomsSoftwareBackend& backend;
    std::array<uint8_t, 16> frame{};
    std::array<uint8_t, 24> target{};
    std::array<uint8_t, 10> saved{};
    std::vector<std::unique_ptr<uint8_t[]>> planes;
    oa_ref32 saved_handle{};
    uint8_t* background{saved.data()};

    static uint32_t value(ShowFrameRef ref) {
        if (ref.buffer < 0)
            return static_cast<uint32_t>(ref.offset);
        return 100u + static_cast<uint32_t>(ref.buffer);
    }

    /// Passes over the recorded save under the cursor and the recorded
    /// cursor paint, which the display no longer asks a hook for: it calls
    /// the shared save and paint itself.
    void pass_cursor_drawing() {
        while (!calls.empty() && (calls.front().called == show_frame_calls_save ||
                                  calls.front().called == show_frame_calls_paint))
            calls = calls.subspan(1);
    }

    /// Writes what the recorded run's stand-in for the save left in the
    /// kept pixels. In every recorded case the cursor's rows lie off the
    /// frame, so the shared save writes none of them.
    static void stand_in_save(uint8_t* kept) {
        oa::base::bytes::store_le32(kept, 0xffff0021);
        oa::base::bytes::store_le32(kept + 4, 0x1234abcd);
    }

    const ShowFrameCall& take(ShowFrameCalled kind) {
        pass_cursor_drawing();
        OA_CHECK(!calls.empty());
        if (calls.empty())
            std::abort();
        const auto& call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }

    static FrameHost& host(void* ctx) { return *static_cast<FrameHost*>(ctx); }

    void bind(SoftwareHooks& hooks) {
        hooks.context = this;
        hooks.lock.hooks.context = this;
        hooks.lock.hooks.exchange = [](void* ctx, uint32_t token) {
            const auto& call = host(ctx).take(show_frame_calls_exchange);
            OA_CHECK(call.arguments[1].offset == token);
            return value(call.result);
        };
        hooks.lock.hooks.signal = [](void* ctx) { host(ctx).take(show_frame_calls_signal); };
        hooks.access.context = this;
        hooks.access.resolve = [](void* ctx, oa_ref32 ref) -> uint8_t* {
            auto& h = host(ctx);
            if (ref == 100 + show_frame_frame)
                return h.frame.data();
            if (ref == 100 + show_frame_target)
                return h.target.data();
            if (ref == h.saved_handle)
                return h.background;
            const auto& call = h.take(show_frame_calls_free_block);
            OA_CHECK(value(call.arguments[0]) == ref);
            return new uint8_t[2]{};
        };
        hooks.access.refer = [](void* ctx, const void* data) {
            auto& h = host(ctx);
            const auto& call = h.take(show_frame_calls_allocate);
            auto* plane = const_cast<uint8_t*>(static_cast<const uint8_t*>(data));
            h.planes.emplace_back(plane);
            if (call.result.buffer == show_frame_saved) {
                h.background = plane;
                stand_in_save(plane);
                return h.saved_handle;
            }
            return value(call.result);
        };
        hooks.store_cursor = [](void*, KingdomsDrawPrefix& draw, CursorShape shape) {
            std::memcpy(draw.stored_words, &shape, sizeof shape);
        };
        hooks.prepare = [](void* ctx, KingdomsSoftwareBackend& object) {
            auto& h = host(ctx);
            h.take(show_frame_calls_prepare);
            OA_CHECK(&object == &h.backend);
            const auto fields = software_fields(object);
            OA_CHECK(
                std::memcmp(
                    object.draw.stored_words, &fields.frame.next, sizeof fields.frame.next
                ) == 0
            );
        };
        hooks.origin = [](void* ctx, oa_ref32 window, int32_t& left, int32_t& top) {
            const auto& call = host(ctx).take(show_frame_calls_rect);
            OA_CHECK(value(call.arguments[0]) == window);
            left = 10;
            top = 60;
        };
        hooks.position = [](void* ctx, int32_t& x, int32_t& y) {
            host(ctx).take(show_frame_calls_position);
            x = 15;
            y = 58;
        };
        // No recorded case draws a cursor of any extent, so none asks for
        // the cursor's picture, and `picture` stays unset.
        hooks.get_dc = [](void* ctx, oa_ref32 window) {
            const auto& call = host(ctx).take(show_frame_calls_get_dc);
            OA_CHECK(window == value(call.arguments[0]));
            return value(call.result);
        };
        hooks.blit =
            [](
                void* ctx, oa_ref32 dc, int32_t width, int32_t height, oa_ref32 bitmap, uint32_t op
            ) {
                const auto& call = host(ctx).take(show_frame_calls_blit);
                OA_CHECK(dc == value(call.arguments[0]));
                OA_CHECK(width == call.arguments[3].offset);
                OA_CHECK(height == call.arguments[4].offset);
                OA_CHECK(bitmap == value(call.arguments[5]));
                OA_CHECK(op == value(call.arguments[8]));
                return value(call.result);
            };
        hooks.format_error = [](void* ctx, uint32_t flags, std::span<char> output) {
            host(ctx).take(show_frame_calls_error);
            const auto& call = host(ctx).take(show_frame_calls_message);
            OA_CHECK(flags == value(call.arguments[0]));
            OA_CHECK(output.size() == value(call.arguments[5]));
        };
        hooks.release_dc = [](void* ctx, oa_ref32 window, oa_ref32 dc) {
            const auto& call = host(ctx).take(show_frame_calls_release_dc);
            OA_CHECK(window == value(call.arguments[0]) && dc == value(call.arguments[1]));
        };
        hooks.lost = [](void* ctx, oa_ref32 primary) {
            const auto& call = host(ctx).take(show_frame_calls_lost);
            OA_CHECK(primary == value(call.arguments[0]));
            return value(call.result);
        };
        hooks.restore = [](void* ctx, oa_ref32 primary) {
            const auto& call = host(ctx).take(show_frame_calls_restore);
            OA_CHECK(primary == value(call.arguments[0]));
            return value(call.result);
        };
        hooks.lock_surface =
            [](void* ctx, oa_ref32 page, SurfaceDescription& surface, uint32_t flags) {
                const auto& call = host(ctx).take(show_frame_calls_lock);
                OA_CHECK(page == value(call.arguments[0]));
                OA_CHECK(flags == value(call.arguments[3]));
                SurfaceDescription blank{};
                blank.size = 108;
                OA_CHECK(std::memcmp(&surface, &blank, sizeof surface) == 0);
                const auto result = static_cast<int32_t>(value(call.result));
                if (result >= 0) {
                    surface.width = 4;
                    surface.height = 2;
                    surface.pitch = 12;
                    surface.pixels = 100 + show_frame_target;
                }
                return result;
            };
        hooks.unlock = [](void* ctx, oa_ref32 page) {
            const auto& call = host(ctx).take(show_frame_calls_unlock);
            OA_CHECK(page == value(call.arguments[0]));
        };
        hooks.flip = [](void* ctx, oa_ref32 primary, uint32_t flags) {
            const auto& call = host(ctx).take(show_frame_calls_flip);
            OA_CHECK(primary == value(call.arguments[0]));
            OA_CHECK(flags == value(call.arguments[2]));
        };
    }
};

void check_presentation() {
    for (const auto& c : show_frame_cases) {
        KingdomsSoftwareBackend backend{};
        DrawSettings settings{};
        settings.window = c.backend_window;
        settings.width = static_cast<int32_t>(c.backend_width);
        settings.height = static_cast<int32_t>(c.backend_height);
        prepare_display(backend, settings, {c.backend_full, 0});
        backend.draw.draw_mark = c.backend_mark;
        std::memcpy(backend.draw.stored_words, c.backend_words, sizeof c.backend_words);
        SoftwareFields fields{};
        fields.display.memory_dc = c.backend_memory;
        fields.display.primary = FrameHost::value(c.backend_primary);
        fields.display.back = FrameHost::value(c.backend_back);
        fields.display.convert = c.backend_convert;
        fields.display.frame = FrameHost::value(c.backend_frame);
        fields.frame.phase = c.backend_phase;
        fields.frame.cursor = FrameHost::value(c.backend_cursor[0]);
        for (size_t i = 0; i < 3; ++i)
            fields.frame.saved[i] = FrameHost::value(c.backend_cursor[i + 1]);
        std::memcpy(static_cast<void*>(&fields.frame.next), c.backend_next, sizeof c.backend_next);
        set_software_fields(backend, fields);
        auto expected = expected_backend(backend, c, show_frame_changes);
        const auto calls = std::span(show_frame_calls).subspan(c.first_call, c.call_count);
        // The recorded paint names the cursor's left edge. The save the
        // recorded run stood a stub in for marks the background saved when
        // any column of the cursor lies on the frame, whichever rows do.
        bool saves{};
        for (const auto& call : calls) {
            if (call.called != show_frame_calls_paint)
                continue;
            saves = true;
            CursorShape shape{};
            std::memcpy(&shape, expected.draw.stored_words, sizeof shape);
            const auto left = static_cast<int32_t>(FrameHost::value(call.arguments[3]));
            const int64_t right = int64_t{left} + shape.width;
            if (left < settings.width && right > 0) {
                auto marked = software_fields(expected);
                marked.frame.phase = 1;
                set_software_fields(expected, marked);
            }
        }
        FrameHost host{calls, backend, {}, {}, {}, {}};
        host.saved_handle = software_fields(expected).frame.saved[0];
        host.target.fill(0xa5);
        host.saved[8] = 0xff;
        host.saved[9] = 0xff;
        std::memcpy(host.frame.data(), c.frame_pixels, sizeof c.frame_pixels);
        auto target = host.target;
        auto saved = host.saved;
        for (const auto& change :
             std::span(show_frame_changes).subspan(c.first_change, c.change_count)) {
            if (change.buffer == show_frame_target)
                target[change.offset] = change.value;
            if (change.buffer == show_frame_saved)
                saved[change.offset] = change.value;
        }
        if (saves)
            FrameHost::stand_in_save(host.saved.data());
        SoftwareHooks hooks{};
        host.bind(hooks);
        SoftwareBackend::present(backend, hooks);
        host.pass_cursor_drawing();
        OA_CHECK(host.calls.empty());
        OA_CHECK(std::memcmp(&backend, &expected, sizeof backend) == 0);
        OA_CHECK(host.target == target);
        OA_CHECK(std::memcmp(host.frame.data(), c.frame_pixels, sizeof c.frame_pixels) == 0);
        OA_CHECK(
            std::memcmp(host.background, saved.data(), host.planes.empty() ? saved.size() : 8) == 0
        );
    }
}

#ifndef _WIN32
/// Checks that a full mode list stops before touching its first unavailable slot.
void check_mode_limit() {
    std::fflush(nullptr);
    const auto child = fork();
    OA_CHECK(child >= 0);
    if (child == 0) {
        DisplayMode storage[2]{};
        uint32_t count = 1;
        render_append_sized_mode(std::span(storage).first(1), count, 320, 240, 307200);
        _exit(0);
    }
    if (child > 0) {
        int status = 0;
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    }
}
#endif
// Reference cases, generated: set hsywzkhnzn, 8 cases. Do not edit by hand.
enum DisplayModeBuffer : int8_t {
    display_mode_records,
    display_mode_used,
    display_mode_surface,
    display_mode_list
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DisplayModeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DisplayModeCase {
    DisplayModeRef surface_ref{};
    DisplayModeRef list_ref{};
    uint32_t used_count{};
    uint32_t surface_width{};
    uint32_t surface_height{};
    DisplayModeRef list_modes{};
    DisplayModeRef list_used{};
    uint32_t list_budget{};
    int32_t result{};
    /// Index into display_mode_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr DisplayModeCase display_mode_cases[] = {
    {{display_mode_surface, 0},
     {display_mode_list, 0},
     0u,
     5u,
     3u,
     {display_mode_records, 0},
     {display_mode_used, 0},
     60u,
     1,
     0,
     0},
    {{display_mode_surface, 0},
     {display_mode_list, 0},
     1u,
     5u,
     3u,
     {display_mode_records, 0},
     {display_mode_used, 0},
     59u,
     1,
     0,
     0},
    {{display_mode_surface, 0},
     {display_mode_list, 0},
     2u,
     5u,
     3u,
     {display_mode_records, 0},
     {display_mode_used, 0},
     61u,
     1,
     0,
     4},
    {{display_mode_surface, 0},
     {display_mode_list, 0},
     0u,
     536870912u,
     1u,
     {display_mode_records, 0},
     {display_mode_used, 0},
     1u,
     1,
     4,
     0},
    {{display_mode_surface, 0},
     {display_mode_list, 0},
     1u,
     1073741825u,
     3u,
     {display_mode_records, 0},
     {display_mode_used, 0},
     13u,
     1,
     4,
     5},
    {{display_mode_surface, 0},
     {display_mode_list, 0},
     2u,
     5u,
     3u,
     {display_mode_records, 0},
     {display_mode_used, 0},
     4294967295u,
     1,
     9,
     4},
    {{display_mode_surface, 0},
     {display_mode_list, 0},
     0u,
     0u,
     4u,
     {display_mode_records, 0},
     {display_mode_used, 0},
     0u,
     1,
     13,
     0},
    {{display_mode_surface, 0},
     {display_mode_list, 0},
     1u,
     0u,
     4u,
     {display_mode_records, 0},
     {display_mode_used, 0},
     1u,
     1,
     13,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DisplayModeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DisplayModeChange display_mode_changes[] = {
    {display_mode_records, 24, 0x05},
    {display_mode_records, 28, 0x03},
    {display_mode_records, 32, 0x10},
    {display_mode_used, 0, 0x03},
    {display_mode_records, 12, 0x01},
    {display_mode_records, 15, 0x40},
    {display_mode_records, 16, 0x03},
    {display_mode_records, 20, 0x10},
    {display_mode_used, 0, 0x02},
    {display_mode_records, 24, 0x05},
    {display_mode_records, 28, 0x03},
    {display_mode_records, 32, 0x10},
    {display_mode_used, 0, 0x03},
    {display_mode_records, 16, 0x04},
    {display_mode_records, 20, 0x10},
    {display_mode_used, 0, 0x02},
};

// End of reference cases hsywzkhnzn.
// Reference cases, generated: set yxsqrrsxjt, 9 cases. Do not edit by hand.
enum ListModesBuffer : int8_t {
    list_modes_records,
    list_modes_backend,
    list_modes_device,
    list_modes_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ListModesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ListModesCase {
    ListModesRef backend_ref{};
    ListModesRef records_ref{};
    uint32_t backend_width{};
    uint32_t backend_height{};
    uint8_t backend_fullscreen{};
    ListModesRef backend_device{};
    ListModesRef metrics_fn{};
    int32_t result{};
    /// Index into list_modes_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into list_modes_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ListModesCase list_modes_cases[] = {
    {{list_modes_backend, 0},
     {list_modes_records, 0},
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 131328},
     8,
     0,
     34,
     0,
     2},
    {{list_modes_backend, 0},
     {list_modes_records, 0},
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 131328},
     3,
     34,
     13,
     2,
     2},
    {{list_modes_backend, 0},
     {list_modes_records, 0},
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 131328},
     0,
     47,
     0,
     4,
     2},
    {{list_modes_backend, 0},
     {list_modes_records, 0},
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 131328},
     1,
     47,
     4,
     6,
     2},
    {{list_modes_backend, 0},
     {list_modes_records, 0},
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 131328},
     7,
     51,
     29,
     8,
     2},
    {{list_modes_backend, 0},
     {list_modes_records, 0},
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 131328},
     0,
     80,
     0,
     10,
     2},
    {{list_modes_backend, 0},
     {list_modes_records, 0},
     101u,
     103u,
     2u,
     {list_modes_device, 0},
     {-1, 131328},
     2,
     80,
     6,
     12,
     2},
    {{list_modes_backend, 0},
     {list_modes_records, 0},
     101u,
     103u,
     2u,
     {list_modes_device, 0},
     {-1, 131328},
     0,
     86,
     6,
     14,
     2},
    {{list_modes_backend, 0},
     {list_modes_records, 0},
     101u,
     103u,
     2u,
     {list_modes_device, 0},
     {-1, 131328},
     2,
     92,
     6,
     16,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ListModesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ListModesChange list_modes_changes[] = {
    {list_modes_records, 0, 0x40},  {list_modes_records, 1, 0x01},  {list_modes_records, 4, 0xf0},
    {list_modes_records, 8, 0x10},  {list_modes_records, 13, 0x02}, {list_modes_records, 16, 0x80},
    {list_modes_records, 17, 0x01}, {list_modes_records, 20, 0x10}, {list_modes_records, 24, 0x80},
    {list_modes_records, 25, 0x02}, {list_modes_records, 28, 0xe0}, {list_modes_records, 29, 0x01},
    {list_modes_records, 32, 0x10}, {list_modes_records, 36, 0x20}, {list_modes_records, 37, 0x03},
    {list_modes_records, 40, 0x58}, {list_modes_records, 41, 0x02}, {list_modes_records, 44, 0x10},
    {list_modes_records, 48, 0xc0}, {list_modes_records, 49, 0x03}, {list_modes_records, 52, 0xd0},
    {list_modes_records, 53, 0x02}, {list_modes_records, 56, 0x10}, {list_modes_records, 61, 0x04},
    {list_modes_records, 65, 0x03}, {list_modes_records, 68, 0x10}, {list_modes_records, 73, 0x05},
    {list_modes_records, 77, 0x04}, {list_modes_records, 80, 0x10}, {list_modes_records, 84, 0x40},
    {list_modes_records, 85, 0x06}, {list_modes_records, 88, 0xb0}, {list_modes_records, 89, 0x04},
    {list_modes_records, 92, 0x10}, {list_modes_records, 0, 0x40},  {list_modes_records, 1, 0x01},
    {list_modes_records, 4, 0xf0},  {list_modes_records, 8, 0x10},  {list_modes_records, 13, 0x02},
    {list_modes_records, 16, 0x80}, {list_modes_records, 17, 0x01}, {list_modes_records, 20, 0x10},
    {list_modes_records, 24, 0x80}, {list_modes_records, 25, 0x02}, {list_modes_records, 28, 0xe0},
    {list_modes_records, 29, 0x01}, {list_modes_records, 32, 0x10}, {list_modes_records, 0, 0x40},
    {list_modes_records, 1, 0x01},  {list_modes_records, 4, 0xf0},  {list_modes_records, 8, 0x10},
    {list_modes_records, 0, 0x40},  {list_modes_records, 1, 0x01},  {list_modes_records, 4, 0xf0},
    {list_modes_records, 8, 0x10},  {list_modes_records, 13, 0x02}, {list_modes_records, 16, 0x80},
    {list_modes_records, 17, 0x01}, {list_modes_records, 20, 0x10}, {list_modes_records, 24, 0x80},
    {list_modes_records, 25, 0x02}, {list_modes_records, 28, 0xe0}, {list_modes_records, 29, 0x01},
    {list_modes_records, 32, 0x10}, {list_modes_records, 36, 0x20}, {list_modes_records, 37, 0x03},
    {list_modes_records, 40, 0x58}, {list_modes_records, 41, 0x02}, {list_modes_records, 44, 0x10},
    {list_modes_records, 48, 0xc0}, {list_modes_records, 49, 0x03}, {list_modes_records, 52, 0xd0},
    {list_modes_records, 53, 0x02}, {list_modes_records, 56, 0x10}, {list_modes_records, 61, 0x04},
    {list_modes_records, 65, 0x03}, {list_modes_records, 68, 0x10}, {list_modes_records, 73, 0x05},
    {list_modes_records, 77, 0x04}, {list_modes_records, 80, 0x10}, {list_modes_records, 0, 0x05},
    {list_modes_records, 4, 0x03},  {list_modes_records, 8, 0x10},  {list_modes_records, 12, 0x03},
    {list_modes_records, 16, 0x05}, {list_modes_records, 20, 0x10}, {list_modes_records, 0, 0x05},
    {list_modes_records, 4, 0x03},  {list_modes_records, 8, 0x10},  {list_modes_records, 12, 0x03},
    {list_modes_records, 16, 0x05}, {list_modes_records, 20, 0x10}, {list_modes_records, 0, 0x05},
    {list_modes_records, 4, 0x03},  {list_modes_records, 8, 0x10},  {list_modes_records, 12, 0x03},
    {list_modes_records, 16, 0x05}, {list_modes_records, 20, 0x10},
};

enum ListModesCalled : uint8_t {
    list_modes_calls_metric,
    list_modes_calls_memory,
    list_modes_calls_enumerate
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ListModesCall {
    ListModesCalled called{};
    uint8_t argument_count{};
    ListModesRef arguments[5]{};
    ListModesRef result{};
};

inline constexpr ListModesCall list_modes_calls[] = {
    {list_modes_calls_metric, 1, {{-1, 1}}, {-1, 1200}},
    {list_modes_calls_metric, 1, {{-1, 0}}, {-1, 1600}},
    {list_modes_calls_metric, 1, {{-1, 1}}, {-1, 480}},
    {list_modes_calls_metric, 1, {{-1, 0}}, {-1, 640}},
    {list_modes_calls_metric, 1, {{-1, 1}}, {-1, 239}},
    {list_modes_calls_metric, 1, {{-1, 0}}, {-1, 320}},
    {list_modes_calls_metric, 1, {{-1, 1}}, {-1, 240}},
    {list_modes_calls_metric, 1, {{-1, 0}}, {-1, 320}},
    {list_modes_calls_metric, 1, {{-1, 1}}, {-1, 1199}},
    {list_modes_calls_metric, 1, {{-1, 0}}, {-1, 1600}},
    {list_modes_calls_metric, 1, {{-1, 1}}, {-1, 16384}},
    {list_modes_calls_metric, 1, {{-1, 0}}, {-1, 32768}},
    {list_modes_calls_memory, 4, {{list_modes_device, 0}, {-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {list_modes_calls_enumerate,
     5,
     {{list_modes_device, 0}, {-1, 0}, {-2, 0}, {-2, 0}, {-3, 0}},
     {-1, 0}},
    {list_modes_calls_memory, 4, {{list_modes_device, 0}, {-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {list_modes_calls_enumerate,
     5,
     {{list_modes_device, 0}, {-1, 0}, {-2, 0}, {-2, 0}, {-3, 0}},
     {-1, 4294967295}},
    {list_modes_calls_memory, 4, {{list_modes_device, 0}, {-2, 0}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {list_modes_calls_enumerate,
     5,
     {{list_modes_device, 0}, {-1, 0}, {-2, 0}, {-2, 0}, {-3, 0}},
     {-1, 1}},
};

// End of reference cases yxsqrrsxjt.
// Reference cases, generated: set jvxxmmwqnn, 8 cases. Do not edit by hand.
enum SizedModeBuffer : int8_t { sized_mode_records, sized_mode_used };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SizedModeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SizedModeCase {
    SizedModeRef records_ref{};
    SizedModeRef used_ref{};
    uint32_t width{};
    uint32_t height{};
    uint32_t budget{};
    uint32_t used_count{};
    /// Index into sized_mode_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SizedModeCase sized_mode_cases[] = {
    {{sized_mode_records, 0}, {sized_mode_used, 0}, 5u, 3u, 60u, 0u, 0, 4},
    {{sized_mode_records, 0}, {sized_mode_used, 0}, 5u, 3u, 59u, 1u, 4, 0},
    {{sized_mode_records, 0}, {sized_mode_used, 0}, 5u, 3u, 61u, 2u, 4, 4},
    {{sized_mode_records, 0}, {sized_mode_used, 0}, 536870912u, 1u, 1u, 0u, 8, 4},
    {{sized_mode_records, 0}, {sized_mode_used, 0}, 1073741825u, 3u, 13u, 1u, 12, 5},
    {{sized_mode_records, 0}, {sized_mode_used, 0}, 5u, 3u, 4294967295u, 2u, 17, 0},
    {{sized_mode_records, 0}, {sized_mode_used, 0}, 0u, 4u, 0u, 0u, 17, 3},
    {{sized_mode_records, 0}, {sized_mode_used, 0}, 0u, 4u, 1u, 1u, 20, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SizedModeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SizedModeChange sized_mode_changes[] = {
    {sized_mode_records, 0, 0x05},  {sized_mode_records, 4, 0x03},  {sized_mode_records, 8, 0x10},
    {sized_mode_used, 0, 0x01},     {sized_mode_records, 24, 0x05}, {sized_mode_records, 28, 0x03},
    {sized_mode_records, 32, 0x10}, {sized_mode_used, 0, 0x03},     {sized_mode_records, 3, 0x20},
    {sized_mode_records, 4, 0x01},  {sized_mode_records, 8, 0x10},  {sized_mode_used, 0, 0x01},
    {sized_mode_records, 12, 0x01}, {sized_mode_records, 15, 0x40}, {sized_mode_records, 16, 0x03},
    {sized_mode_records, 20, 0x10}, {sized_mode_used, 0, 0x02},     {sized_mode_records, 4, 0x04},
    {sized_mode_records, 8, 0x10},  {sized_mode_used, 0, 0x01},     {sized_mode_records, 16, 0x04},
    {sized_mode_records, 20, 0x10}, {sized_mode_used, 0, 0x02},
};

// End of reference cases jvxxmmwqnn.
// Reference cases, generated: set hyyxxgvvzx, 15 cases. Do not edit by hand.
struct TextureLimitCase {
    int32_t query{};
    int32_t result{};
};

inline constexpr TextureLimitCase texture_limit_cases[] = {
    {-1, 0},
    {0, 0},
    {1, 0},
    {2, 0},
    {3, 1},
    {4, 0},
    {5, 1},
    {6, 1},
    {7, 2147483647},
    {8, 2147483647},
    {9, 1},
    {10, 1},
    {11, 2147483647},
    {12, 0},
    {259, 0},
};
// End of reference cases hyyxxgvvzx.

using ModeArray = std::array<DisplayMode, 8>;

template <class Case, class Change>
void check_mode_entry(
    const Case& c, const Change* changes, const ModeArray& modes, uint32_t count
) {
    ModeArray expected{};
    uint32_t expected_count = c.used_count;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto change = changes[c.first_change + i];
        auto* bytes = change.buffer == 0 ? reinterpret_cast<uint8_t*>(expected.data())
                                         : reinterpret_cast<uint8_t*>(&expected_count);
        bytes[change.offset] = change.value;
    }
    OA_CHECK(count == expected_count);
    OA_CHECK(std::memcmp(modes.data(), expected.data(), 96) == 0);
}

struct ModeDevice {
    uint32_t next_call{};
    uint32_t end_call{};
    DisplayMode* output{};

    const ListModesCall& take(ListModesCalled kind) {
        OA_CHECK(next_call < end_call);
        if (next_call >= end_call)
            std::abort();
        const auto& call = list_modes_calls[next_call++];
        OA_CHECK(call.called == kind);
        return call;
    }

    static int32_t metric(void* context, int32_t selector) {
        const auto& call = static_cast<ModeDevice*>(context)->take(list_modes_calls_metric);
        OA_CHECK(selector == call.arguments[0].offset);
        return static_cast<int32_t>(call.result.offset);
    }

    static int32_t
    memory(void* context, oa_ref32 device, uint32_t caps, uint32_t& total, uint32_t& available) {
        const auto& call = static_cast<ModeDevice*>(context)->take(list_modes_calls_memory);
        OA_CHECK(device == static_cast<uint32_t>(call.arguments[0].buffer));
        OA_CHECK(caps == 268452352);
        OA_CHECK(total == 0 && available == 0);
        total = 10000;
        available = 1700;
        return static_cast<int32_t>(call.result.offset);
    }

    static int32_t enumerate(
        void* context,
        oa_ref32 device,
        uint32_t flags,
        const SurfaceDescription& filter,
        std::span<DisplayMode> modes,
        uint32_t& count,
        uint32_t budget,
        decltype(&render_enum_display_modes) accept
    ) {
        auto& host = *static_cast<ModeDevice*>(context);
        const auto& call = host.take(list_modes_calls_enumerate);
        OA_CHECK(device == static_cast<uint32_t>(call.arguments[0].buffer));
        OA_CHECK(flags == call.arguments[1].offset);
        OA_CHECK(host.output == modes.data());
        OA_CHECK(count == 0);
        OA_CHECK(budget == 0x7856);
        SurfaceDescription expected{};
        expected.size = 108;
        expected.flags = 0x1021;
        expected.back_buffers = 1;
        expected.format_size = 32;
        expected.format_flags = 0x40;
        expected.bit_count = 16;
        expected.caps = 0x4218;
        OA_CHECK(std::memcmp(&filter, &expected, 108) == 0);
        SurfaceDescription surface{};
        surface.width = 5;
        surface.height = 3;
        OA_CHECK(accept(surface, modes, count, budget) == 1);
        surface.width = 3;
        surface.height = 5;
        OA_CHECK(accept(surface, modes, count, budget) == 1);
        return static_cast<int32_t>(call.result.offset);
    }
};

void check_modes() {
    for (const auto& c : texture_limit_cases)
        OA_CHECK(SoftwareBackend::query_value(c.query) == c.result);
    for (const auto& c : sized_mode_cases) {
        ModeArray modes{};
        uint32_t count = c.used_count;
        render_append_sized_mode(modes, count, c.width, c.height, static_cast<int32_t>(c.budget));
        check_mode_entry(c, sized_mode_changes, modes, count);
    }
    for (const auto& c : display_mode_cases) {
        ModeArray modes{};
        uint32_t count = c.used_count;
        SurfaceDescription surface{};
        surface.width = c.surface_width;
        surface.height = c.surface_height;
        OA_CHECK(render_enum_display_modes(surface, modes, count, c.list_budget) == c.result);
        check_mode_entry(c, display_mode_changes, modes, count);
    }
    for (const auto& c : list_modes_cases) {
        KingdomsSoftwareBackend backend{};
        DrawSettings settings{};
        settings.width = static_cast<int32_t>(c.backend_width);
        settings.height = static_cast<int32_t>(c.backend_height);
        prepare_display(backend, settings, {c.backend_fullscreen, 0});
        SoftwareFields fields{};
        if (c.backend_device.buffer >= 0)
            fields.display.device = static_cast<oa_ref32>(c.backend_device.buffer);
        set_software_fields(backend, fields);
        ModeArray modes{};
        ModeDevice host{c.first_call, c.first_call + c.call_count, modes.data()};
        const ModeHooks hooks{&host, ModeDevice::metric, ModeDevice::memory, ModeDevice::enumerate};
        const auto saved = backend;
        OA_CHECK(
            SoftwareBackend::enum_modes(backend, modes, hooks) == static_cast<uint32_t>(c.result)
        );
        OA_CHECK(host.next_call == host.end_call);
        OA_CHECK(std::memcmp(&saved, &backend, sizeof backend) == 0);
        std::array<uint8_t, 96> expected{};
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = list_modes_changes[c.first_change + i];
            OA_CHECK(change.buffer == list_modes_records);
            expected[change.offset] = change.value;
        }
        OA_CHECK(std::memcmp(modes.data(), expected.data(), expected.size()) == 0);
    }
}

// clang-format off
// Reference cases, generated: set wrxnxsmqvr, 14 cases. Do not edit by hand.
enum TextureBuildBuffer : int8_t { texture_build_texture, texture_build_source, texture_build_owned };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TextureBuildRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TextureBuildCase {
    TextureBuildRef texture_ref{};
    TextureBuildRef source_ref{};
    uint32_t format{};
    uint32_t width{};
    uint32_t height{};
    uint32_t palette{};
    uint8_t copy_pixels{};
    uint8_t source_samples[18]{};
    TextureBuildRef result{};
    /// Index into texture_build_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into texture_build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr TextureBuildCase texture_build_cases[] = {
    {{texture_build_texture, 0}, {texture_build_source, 0}, 2u, 5u, 7u, 0u, 0u, {255u, 255u, 0u, 1u, 32u, 0u, 223u, 127u, 18u, 52u, 213u, 143u, 31u, 128u, 1u, 15u, 139u, 220u}, {texture_build_texture, 0}, 0, 25, 0, 0},
    {{texture_build_texture, 0}, {texture_build_source, 0}, 4u, 9u, 11u, 2309737967u, 0u, {255u, 255u, 0u, 1u, 32u, 0u, 223u, 127u, 18u, 52u, 213u, 143u, 31u, 128u, 1u, 15u, 139u, 220u}, {texture_build_texture, 0}, 25, 25, 0, 0},
    {{texture_build_texture, 0}, {texture_build_source, 0}, 0u, 3u, 3u, 919u, 2u, {255u, 255u, 0u, 1u, 32u, 0u, 223u, 127u, 18u, 52u, 213u, 143u, 31u, 128u, 1u, 15u, 139u, 220u}, {texture_build_texture, 0}, 50, 32, 0, 1},
    {{texture_build_texture, 0}, {texture_build_source, 0}, 5u, 7u, 1u, 21u, 255u, {255u, 255u, 0u, 1u, 32u, 0u, 223u, 127u, 18u, 52u, 213u, 143u, 31u, 128u, 1u, 15u, 139u, 220u}, {texture_build_texture, 0}, 82, 30, 1, 1},
    {{texture_build_texture, 0}, {texture_build_source, 0}, 1u, 3u, 3u, 0u, 1u, {255u, 255u, 0u, 1u, 32u, 0u, 223u, 127u, 18u, 52u, 213u, 143u, 31u, 128u, 1u, 15u, 139u, 220u}, {texture_build_texture, 0}, 112, 40, 2, 1},
    {{texture_build_texture, 0}, {texture_build_source, 0}, 2u, 3u, 3u, 0u, 1u, {255u, 255u, 0u, 1u, 32u, 0u, 223u, 127u, 18u, 52u, 213u, 143u, 31u, 128u, 1u, 15u, 139u, 220u}, {texture_build_texture, 0}, 152, 41, 3, 1},
    {{texture_build_texture, 0}, {texture_build_source, 0}, 3u, 3u, 3u, 0u, 1u, {255u, 255u, 0u, 1u, 32u, 0u, 223u, 127u, 18u, 52u, 213u, 143u, 31u, 128u, 1u, 15u, 139u, 220u}, {texture_build_texture, 0}, 193, 41, 4, 1},
    {{texture_build_texture, 0}, {texture_build_source, 0}, 4u, 3u, 3u, 0u, 1u, {255u, 255u, 0u, 1u, 32u, 0u, 223u, 127u, 18u, 52u, 213u, 143u, 31u, 128u, 1u, 15u, 139u, 220u}, {texture_build_texture, 0}, 234, 40, 5, 1},
    {{texture_build_texture, 0}, {texture_build_source, 0}, 0u, 3u, 3u, 0u, 1u, {255u, 255u, 0u, 1u, 32u, 0u, 223u, 127u, 18u, 52u, 213u, 143u, 31u, 128u, 1u, 15u, 139u, 220u}, {texture_build_texture, 0}, 274, 25, 6, 1},
    {{texture_build_texture, 0}, {texture_build_source, 0}, 5u, 3u, 3u, 0u, 1u, {255u, 255u, 0u, 1u, 32u, 0u, 223u, 127u, 18u, 52u, 213u, 143u, 31u, 128u, 1u, 15u, 139u, 220u}, {texture_build_texture, 0}, 299, 25, 7, 1},
    {{texture_build_texture, 0}, {texture_build_source, 0}, 1u, 0u, 13u, 0u, 1u, {255u, 255u, 0u, 1u, 32u, 0u, 223u, 127u, 18u, 52u, 213u, 143u, 31u, 128u, 1u, 15u, 139u, 220u}, {texture_build_texture, 0}, 324, 25, 8, 1},
    {{texture_build_texture, 0}, {texture_build_source, 0}, 3u, 2147483650u, 2u, 0u, 1u, {255u, 255u, 0u, 1u, 32u, 0u, 223u, 127u, 18u, 52u, 213u, 143u, 31u, 128u, 1u, 15u, 139u, 220u}, {texture_build_texture, 0}, 349, 31, 9, 1},
    {{texture_build_texture, 0}, {texture_build_source, 0}, 2u, 2147483651u, 1u, 0u, 1u, {255u, 255u, 0u, 1u, 32u, 0u, 223u, 127u, 18u, 52u, 213u, 143u, 31u, 128u, 1u, 15u, 139u, 220u}, {texture_build_texture, 0}, 380, 29, 10, 1},
    {{texture_build_texture, 0}, {texture_build_source, 0}, 4u, 2147483651u, 1u, 0u, 1u, {255u, 255u, 0u, 1u, 32u, 0u, 223u, 127u, 18u, 52u, 213u, 143u, 31u, 128u, 1u, 15u, 139u, 220u}, {texture_build_texture, 0}, 409, 25, 11, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TextureBuildChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr TextureBuildChange texture_build_changes[] = {
    {texture_build_texture, 0, 0x05},
    {texture_build_texture, 1, 0x00},
    {texture_build_texture, 2, 0x00},
    {texture_build_texture, 3, 0x00},
    {texture_build_texture, 4, 0x07},
    {texture_build_texture, 5, 0x00},
    {texture_build_texture, 6, 0x00},
    {texture_build_texture, 7, 0x00},
    {texture_build_texture, 8, 0x02},
    {texture_build_texture, 9, 0x00},
    {texture_build_texture, 10, 0x00},
    {texture_build_texture, 11, 0x00},
    {texture_build_texture, 12, 0x00},
    {texture_build_texture, 13, 0x11},
    {texture_build_texture, 14, 0x00},
    {texture_build_texture, 15, 0x38},
    {texture_build_texture, 16, 0x00},
    {texture_build_texture, 17, 0x00},
    {texture_build_texture, 18, 0x00},
    {texture_build_texture, 19, 0x00},
    {texture_build_texture, 20, 0x00},
    {texture_build_texture, 21, 0x00},
    {texture_build_texture, 22, 0x00},
    {texture_build_texture, 23, 0x00},
    {texture_build_texture, 24, 0x00},
    {texture_build_texture, 0, 0x09},
    {texture_build_texture, 1, 0x00},
    {texture_build_texture, 2, 0x00},
    {texture_build_texture, 3, 0x00},
    {texture_build_texture, 4, 0x0b},
    {texture_build_texture, 5, 0x00},
    {texture_build_texture, 6, 0x00},
    {texture_build_texture, 7, 0x00},
    {texture_build_texture, 8, 0x04},
    {texture_build_texture, 9, 0x00},
    {texture_build_texture, 10, 0x00},
    {texture_build_texture, 11, 0x00},
    {texture_build_texture, 12, 0x00},
    {texture_build_texture, 13, 0x00},
    {texture_build_texture, 14, 0x00},
    {texture_build_texture, 15, 0x00},
    {texture_build_texture, 16, 0x00},
    {texture_build_texture, 17, 0x11},
    {texture_build_texture, 18, 0x00},
    {texture_build_texture, 19, 0x38},
    {texture_build_texture, 20, 0x00},
    {texture_build_texture, 21, 0xef},
    {texture_build_texture, 22, 0xcd},
    {texture_build_texture, 23, 0xab},
    {texture_build_texture, 24, 0x89},
    {texture_build_texture, 0, 0x03},
    {texture_build_texture, 1, 0x00},
    {texture_build_texture, 2, 0x00},
    {texture_build_texture, 3, 0x00},
    {texture_build_texture, 4, 0x03},
    {texture_build_texture, 5, 0x00},
    {texture_build_texture, 6, 0x00},
    {texture_build_texture, 7, 0x00},
    {texture_build_texture, 8, 0x00},
    {texture_build_texture, 9, 0x00},
    {texture_build_texture, 10, 0x00},
    {texture_build_texture, 11, 0x00},
    {texture_build_texture, 12, 0x00},
    {texture_build_texture, 13, 0x00},
    {texture_build_texture, 14, 0x00},
    {texture_build_texture, 15, 0x00},
    {texture_build_texture, 16, 0x00},
    {texture_build_texture, 17, 0x12},
    {texture_build_texture, 18, 0x00},
    {texture_build_texture, 19, 0x38},
    {texture_build_texture, 20, 0x01},
    {texture_build_texture, 21, 0x97},
    {texture_build_texture, 22, 0x03},
    {texture_build_texture, 23, 0x00},
    {texture_build_texture, 24, 0x00},
    {texture_build_owned, 0, 0xff},
    {texture_build_owned, 1, 0xff},
    {texture_build_owned, 3, 0x01},
    {texture_build_owned, 4, 0x20},
    {texture_build_owned, 6, 0xdf},
    {texture_build_owned, 7, 0x7f},
    {texture_build_owned, 8, 0x12},
    {texture_build_texture, 0, 0x07},
    {texture_build_texture, 1, 0x00},
    {texture_build_texture, 2, 0x00},
    {texture_build_texture, 3, 0x00},
    {texture_build_texture, 4, 0x01},
    {texture_build_texture, 5, 0x00},
    {texture_build_texture, 6, 0x00},
    {texture_build_texture, 7, 0x00},
    {texture_build_texture, 8, 0x05},
    {texture_build_texture, 9, 0x00},
    {texture_build_texture, 10, 0x00},
    {texture_build_texture, 11, 0x00},
    {texture_build_texture, 12, 0x00},
    {texture_build_texture, 13, 0x00},
    {texture_build_texture, 14, 0x00},
    {texture_build_texture, 15, 0x00},
    {texture_build_texture, 16, 0x00},
    {texture_build_texture, 17, 0x12},
    {texture_build_texture, 18, 0x00},
    {texture_build_texture, 19, 0x38},
    {texture_build_texture, 20, 0x01},
    {texture_build_texture, 21, 0x15},
    {texture_build_texture, 22, 0x00},
    {texture_build_texture, 23, 0x00},
    {texture_build_texture, 24, 0x00},
    {texture_build_owned, 0, 0xff},
    {texture_build_owned, 1, 0xff},
    {texture_build_owned, 3, 0x01},
    {texture_build_owned, 4, 0x20},
    {texture_build_owned, 6, 0xdf},
    {texture_build_texture, 0, 0x03},
    {texture_build_texture, 1, 0x00},
    {texture_build_texture, 2, 0x00},
    {texture_build_texture, 3, 0x00},
    {texture_build_texture, 4, 0x03},
    {texture_build_texture, 5, 0x00},
    {texture_build_texture, 6, 0x00},
    {texture_build_texture, 7, 0x00},
    {texture_build_texture, 8, 0x01},
    {texture_build_texture, 9, 0x00},
    {texture_build_texture, 10, 0x00},
    {texture_build_texture, 11, 0x00},
    {texture_build_texture, 12, 0x00},
    {texture_build_texture, 13, 0x12},
    {texture_build_texture, 14, 0x00},
    {texture_build_texture, 15, 0x38},
    {texture_build_texture, 16, 0x00},
    {texture_build_texture, 17, 0x00},
    {texture_build_texture, 18, 0x00},
    {texture_build_texture, 19, 0x00},
    {texture_build_texture, 20, 0x01},
    {texture_build_texture, 21, 0x00},
    {texture_build_texture, 22, 0x00},
    {texture_build_texture, 23, 0x00},
    {texture_build_texture, 24, 0x00},
    {texture_build_owned, 0, 0xff},
    {texture_build_owned, 1, 0x7f},
    {texture_build_owned, 2, 0x80},
    {texture_build_owned, 6, 0xff},
    {texture_build_owned, 7, 0x3f},
    {texture_build_owned, 8, 0x12},
    {texture_build_owned, 9, 0x1a},
    {texture_build_owned, 10, 0xf5},
    {texture_build_owned, 11, 0x47},
    {texture_build_owned, 12, 0x1f},
    {texture_build_owned, 13, 0x40},
    {texture_build_owned, 14, 0x81},
    {texture_build_owned, 15, 0x07},
    {texture_build_owned, 16, 0x4b},
    {texture_build_owned, 17, 0x6e},
    {texture_build_texture, 0, 0x03},
    {texture_build_texture, 1, 0x00},
    {texture_build_texture, 2, 0x00},
    {texture_build_texture, 3, 0x00},
    {texture_build_texture, 4, 0x03},
    {texture_build_texture, 5, 0x00},
    {texture_build_texture, 6, 0x00},
    {texture_build_texture, 7, 0x00},
    {texture_build_texture, 8, 0x02},
    {texture_build_texture, 9, 0x00},
    {texture_build_texture, 10, 0x00},
    {texture_build_texture, 11, 0x00},
    {texture_build_texture, 12, 0x00},
    {texture_build_texture, 13, 0x12},
    {texture_build_texture, 14, 0x00},
    {texture_build_texture, 15, 0x38},
    {texture_build_texture, 16, 0x00},
    {texture_build_texture, 17, 0x00},
    {texture_build_texture, 18, 0x00},
    {texture_build_texture, 19, 0x00},
    {texture_build_texture, 20, 0x01},
    {texture_build_texture, 21, 0x00},
    {texture_build_texture, 22, 0x00},
    {texture_build_texture, 23, 0x00},
    {texture_build_texture, 24, 0x00},
    {texture_build_owned, 0, 0xff},
    {texture_build_owned, 1, 0xff},
    {texture_build_owned, 3, 0x01},
    {texture_build_owned, 4, 0x20},
    {texture_build_owned, 6, 0xdf},
    {texture_build_owned, 7, 0x7f},
    {texture_build_owned, 8, 0x12},
    {texture_build_owned, 9, 0x34},
    {texture_build_owned, 10, 0xd5},
    {texture_build_owned, 11, 0x8f},
    {texture_build_owned, 12, 0x1f},
    {texture_build_owned, 13, 0x80},
    {texture_build_owned, 14, 0x01},
    {texture_build_owned, 15, 0x0f},
    {texture_build_owned, 16, 0x8b},
    {texture_build_owned, 17, 0xdc},
    {texture_build_texture, 0, 0x03},
    {texture_build_texture, 1, 0x00},
    {texture_build_texture, 2, 0x00},
    {texture_build_texture, 3, 0x00},
    {texture_build_texture, 4, 0x03},
    {texture_build_texture, 5, 0x00},
    {texture_build_texture, 6, 0x00},
    {texture_build_texture, 7, 0x00},
    {texture_build_texture, 8, 0x03},
    {texture_build_texture, 9, 0x00},
    {texture_build_texture, 10, 0x00},
    {texture_build_texture, 11, 0x00},
    {texture_build_texture, 12, 0x00},
    {texture_build_texture, 13, 0x12},
    {texture_build_texture, 14, 0x00},
    {texture_build_texture, 15, 0x38},
    {texture_build_texture, 16, 0x00},
    {texture_build_texture, 17, 0x00},
    {texture_build_texture, 18, 0x00},
    {texture_build_texture, 19, 0x00},
    {texture_build_texture, 20, 0x01},
    {texture_build_texture, 21, 0x00},
    {texture_build_texture, 22, 0x00},
    {texture_build_texture, 23, 0x00},
    {texture_build_texture, 24, 0x00},
    {texture_build_owned, 0, 0xde},
    {texture_build_owned, 1, 0xfb},
    {texture_build_owned, 3, 0x08},
    {texture_build_owned, 4, 0x80},
    {texture_build_owned, 6, 0x5e},
    {texture_build_owned, 7, 0x7b},
    {texture_build_owned, 8, 0x44},
    {texture_build_owned, 9, 0x20},
    {texture_build_owned, 10, 0x4a},
    {texture_build_owned, 11, 0xfb},
    {texture_build_owned, 12, 0x5e},
    {texture_build_owned, 13, 0x80},
    {texture_build_owned, 14, 0x02},
    {texture_build_owned, 15, 0x78},
    {texture_build_owned, 16, 0x16},
    {texture_build_owned, 17, 0xe2},
    {texture_build_texture, 0, 0x03},
    {texture_build_texture, 1, 0x00},
    {texture_build_texture, 2, 0x00},
    {texture_build_texture, 3, 0x00},
    {texture_build_texture, 4, 0x03},
    {texture_build_texture, 5, 0x00},
    {texture_build_texture, 6, 0x00},
    {texture_build_texture, 7, 0x00},
    {texture_build_texture, 8, 0x04},
    {texture_build_texture, 9, 0x00},
    {texture_build_texture, 10, 0x00},
    {texture_build_texture, 11, 0x00},
    {texture_build_texture, 12, 0x00},
    {texture_build_texture, 13, 0x12},
    {texture_build_texture, 14, 0x00},
    {texture_build_texture, 15, 0x38},
    {texture_build_texture, 16, 0x00},
    {texture_build_texture, 17, 0x00},
    {texture_build_texture, 18, 0x00},
    {texture_build_texture, 19, 0x00},
    {texture_build_texture, 20, 0x01},
    {texture_build_texture, 21, 0x00},
    {texture_build_texture, 22, 0x00},
    {texture_build_texture, 23, 0x00},
    {texture_build_texture, 24, 0x00},
    {texture_build_owned, 0, 0x98},
    {texture_build_owned, 1, 0xf3},
    {texture_build_owned, 2, 0x98},
    {texture_build_owned, 3, 0xf3},
    {texture_build_owned, 5, 0x80},
    {texture_build_owned, 6, 0x08},
    {texture_build_owned, 7, 0x80},
    {texture_build_owned, 9, 0x90},
    {texture_build_owned, 11, 0x80},
    {texture_build_owned, 12, 0x98},
    {texture_build_owned, 13, 0xe3},
    {texture_build_owned, 14, 0x98},
    {texture_build_owned, 15, 0xb3},
    {texture_build_owned, 16, 0x10},
    {texture_build_owned, 17, 0x82},
    {texture_build_texture, 0, 0x03},
    {texture_build_texture, 1, 0x00},
    {texture_build_texture, 2, 0x00},
    {texture_build_texture, 3, 0x00},
    {texture_build_texture, 4, 0x03},
    {texture_build_texture, 5, 0x00},
    {texture_build_texture, 6, 0x00},
    {texture_build_texture, 7, 0x00},
    {texture_build_texture, 8, 0x00},
    {texture_build_texture, 9, 0x00},
    {texture_build_texture, 10, 0x00},
    {texture_build_texture, 11, 0x00},
    {texture_build_texture, 12, 0x00},
    {texture_build_texture, 13, 0x12},
    {texture_build_texture, 14, 0x00},
    {texture_build_texture, 15, 0x38},
    {texture_build_texture, 16, 0x00},
    {texture_build_texture, 17, 0x00},
    {texture_build_texture, 18, 0x00},
    {texture_build_texture, 19, 0x00},
    {texture_build_texture, 20, 0x01},
    {texture_build_texture, 21, 0x00},
    {texture_build_texture, 22, 0x00},
    {texture_build_texture, 23, 0x00},
    {texture_build_texture, 24, 0x00},
    {texture_build_texture, 0, 0x03},
    {texture_build_texture, 1, 0x00},
    {texture_build_texture, 2, 0x00},
    {texture_build_texture, 3, 0x00},
    {texture_build_texture, 4, 0x03},
    {texture_build_texture, 5, 0x00},
    {texture_build_texture, 6, 0x00},
    {texture_build_texture, 7, 0x00},
    {texture_build_texture, 8, 0x05},
    {texture_build_texture, 9, 0x00},
    {texture_build_texture, 10, 0x00},
    {texture_build_texture, 11, 0x00},
    {texture_build_texture, 12, 0x00},
    {texture_build_texture, 13, 0x12},
    {texture_build_texture, 14, 0x00},
    {texture_build_texture, 15, 0x38},
    {texture_build_texture, 16, 0x00},
    {texture_build_texture, 17, 0x00},
    {texture_build_texture, 18, 0x00},
    {texture_build_texture, 19, 0x00},
    {texture_build_texture, 20, 0x01},
    {texture_build_texture, 21, 0x00},
    {texture_build_texture, 22, 0x00},
    {texture_build_texture, 23, 0x00},
    {texture_build_texture, 24, 0x00},
    {texture_build_texture, 0, 0x00},
    {texture_build_texture, 1, 0x00},
    {texture_build_texture, 2, 0x00},
    {texture_build_texture, 3, 0x00},
    {texture_build_texture, 4, 0x0d},
    {texture_build_texture, 5, 0x00},
    {texture_build_texture, 6, 0x00},
    {texture_build_texture, 7, 0x00},
    {texture_build_texture, 8, 0x01},
    {texture_build_texture, 9, 0x00},
    {texture_build_texture, 10, 0x00},
    {texture_build_texture, 11, 0x00},
    {texture_build_texture, 12, 0x00},
    {texture_build_texture, 13, 0x12},
    {texture_build_texture, 14, 0x00},
    {texture_build_texture, 15, 0x38},
    {texture_build_texture, 16, 0x00},
    {texture_build_texture, 17, 0x00},
    {texture_build_texture, 18, 0x00},
    {texture_build_texture, 19, 0x00},
    {texture_build_texture, 20, 0x01},
    {texture_build_texture, 21, 0x00},
    {texture_build_texture, 22, 0x00},
    {texture_build_texture, 23, 0x00},
    {texture_build_texture, 24, 0x00},
    {texture_build_texture, 0, 0x02},
    {texture_build_texture, 1, 0x00},
    {texture_build_texture, 2, 0x00},
    {texture_build_texture, 3, 0x80},
    {texture_build_texture, 4, 0x02},
    {texture_build_texture, 5, 0x00},
    {texture_build_texture, 6, 0x00},
    {texture_build_texture, 7, 0x00},
    {texture_build_texture, 8, 0x03},
    {texture_build_texture, 9, 0x00},
    {texture_build_texture, 10, 0x00},
    {texture_build_texture, 11, 0x00},
    {texture_build_texture, 12, 0x00},
    {texture_build_texture, 13, 0x12},
    {texture_build_texture, 14, 0x00},
    {texture_build_texture, 15, 0x38},
    {texture_build_texture, 16, 0x00},
    {texture_build_texture, 17, 0x00},
    {texture_build_texture, 18, 0x00},
    {texture_build_texture, 19, 0x00},
    {texture_build_texture, 20, 0x01},
    {texture_build_texture, 21, 0x00},
    {texture_build_texture, 22, 0x00},
    {texture_build_texture, 23, 0x00},
    {texture_build_texture, 24, 0x00},
    {texture_build_owned, 0, 0xde},
    {texture_build_owned, 1, 0xfb},
    {texture_build_owned, 3, 0x08},
    {texture_build_owned, 4, 0x80},
    {texture_build_owned, 6, 0x5e},
    {texture_build_owned, 7, 0x7b},
    {texture_build_texture, 0, 0x03},
    {texture_build_texture, 1, 0x00},
    {texture_build_texture, 2, 0x00},
    {texture_build_texture, 3, 0x80},
    {texture_build_texture, 4, 0x01},
    {texture_build_texture, 5, 0x00},
    {texture_build_texture, 6, 0x00},
    {texture_build_texture, 7, 0x00},
    {texture_build_texture, 8, 0x02},
    {texture_build_texture, 9, 0x00},
    {texture_build_texture, 10, 0x00},
    {texture_build_texture, 11, 0x00},
    {texture_build_texture, 12, 0x00},
    {texture_build_texture, 13, 0x12},
    {texture_build_texture, 14, 0x00},
    {texture_build_texture, 15, 0x38},
    {texture_build_texture, 16, 0x00},
    {texture_build_texture, 17, 0x00},
    {texture_build_texture, 18, 0x00},
    {texture_build_texture, 19, 0x00},
    {texture_build_texture, 20, 0x01},
    {texture_build_texture, 21, 0x00},
    {texture_build_texture, 22, 0x00},
    {texture_build_texture, 23, 0x00},
    {texture_build_texture, 24, 0x00},
    {texture_build_owned, 0, 0xff},
    {texture_build_owned, 1, 0xff},
    {texture_build_owned, 3, 0x01},
    {texture_build_owned, 4, 0x20},
    {texture_build_texture, 0, 0x03},
    {texture_build_texture, 1, 0x00},
    {texture_build_texture, 2, 0x00},
    {texture_build_texture, 3, 0x80},
    {texture_build_texture, 4, 0x01},
    {texture_build_texture, 5, 0x00},
    {texture_build_texture, 6, 0x00},
    {texture_build_texture, 7, 0x00},
    {texture_build_texture, 8, 0x04},
    {texture_build_texture, 9, 0x00},
    {texture_build_texture, 10, 0x00},
    {texture_build_texture, 11, 0x00},
    {texture_build_texture, 12, 0x00},
    {texture_build_texture, 13, 0x12},
    {texture_build_texture, 14, 0x00},
    {texture_build_texture, 15, 0x38},
    {texture_build_texture, 16, 0x00},
    {texture_build_texture, 17, 0x00},
    {texture_build_texture, 18, 0x00},
    {texture_build_texture, 19, 0x00},
    {texture_build_texture, 20, 0x01},
    {texture_build_texture, 21, 0x00},
    {texture_build_texture, 22, 0x00},
    {texture_build_texture, 23, 0x00},
    {texture_build_texture, 24, 0x00},
};
enum TextureBuildCalled : uint8_t { texture_build_calls_make_texture };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TextureBuildCall {
    TextureBuildCalled called{};
    uint8_t argument_count{};
    TextureBuildRef arguments[2]{};
    TextureBuildRef result{};
};
inline constexpr TextureBuildCall texture_build_calls[] = {
    {texture_build_calls_make_texture, 2, {{-3, 0}, {-1, 9}}, {texture_build_owned, 0}},
    {texture_build_calls_make_texture, 2, {{-3, 0}, {-1, 7}}, {texture_build_owned, 0}},
    {texture_build_calls_make_texture, 2, {{-3, 0}, {-1, 18}}, {texture_build_owned, 0}},
    {texture_build_calls_make_texture, 2, {{-3, 0}, {-1, 18}}, {texture_build_owned, 0}},
    {texture_build_calls_make_texture, 2, {{-3, 0}, {-1, 18}}, {texture_build_owned, 0}},
    {texture_build_calls_make_texture, 2, {{-3, 0}, {-1, 18}}, {texture_build_owned, 0}},
    {texture_build_calls_make_texture, 2, {{-3, 0}, {-1, 18}}, {texture_build_owned, 0}},
    {texture_build_calls_make_texture, 2, {{-3, 0}, {-1, 18}}, {texture_build_owned, 0}},
    {texture_build_calls_make_texture, 2, {{-3, 0}, {-1, 0}}, {texture_build_owned, 0}},
    {texture_build_calls_make_texture, 2, {{-3, 0}, {-1, 8}}, {texture_build_owned, 0}},
    {texture_build_calls_make_texture, 2, {{-3, 0}, {-1, 6}}, {texture_build_owned, 0}},
    {texture_build_calls_make_texture, 2, {{-3, 0}, {-1, 6}}, {texture_build_owned, 0}},
};
// End of reference cases wrxnxsmqvr.
// Reference cases, generated: set pgsnkjrtrp, 3 cases. Do not edit by hand.
enum TexturePaletteBuffer : int8_t { texture_palette_texture };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TexturePaletteRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TexturePaletteCase {
    TexturePaletteRef texture_ref{};
    uint32_t palette{};
    /// Index into texture_palette_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr TexturePaletteCase texture_palette_cases[] = {
    {{texture_palette_texture, 0}, 0u, 0, 4},
    {{texture_palette_texture, 0}, 305419896u, 4, 4},
    {{texture_palette_texture, 0}, 4294967295u, 8, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TexturePaletteChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr TexturePaletteChange texture_palette_changes[] = {
    {texture_palette_texture, 21, 0x00},
    {texture_palette_texture, 22, 0x00},
    {texture_palette_texture, 23, 0x00},
    {texture_palette_texture, 24, 0x00},
    {texture_palette_texture, 21, 0x78},
    {texture_palette_texture, 22, 0x56},
    {texture_palette_texture, 23, 0x34},
    {texture_palette_texture, 24, 0x12},
    {texture_palette_texture, 21, 0xff},
    {texture_palette_texture, 22, 0xff},
    {texture_palette_texture, 23, 0xff},
    {texture_palette_texture, 24, 0xff},
};
// End of reference cases pgsnkjrtrp.
// Reference cases, generated: set ypszvzgtsm, 5 cases. Do not edit by hand.
enum TextureReleaseBuffer : int8_t { texture_release_texture };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TextureReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TextureReleaseCase {
    TextureReleaseRef texture_ref{};
    uint32_t texture_samples{};
    uint32_t texture_indices{};
    uint8_t texture_owner{};
    /// Index into texture_release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr TextureReleaseCase texture_release_cases[] = {
    {{texture_release_texture, 0}, 54u, 23u, 0u, 0, 0},
    {{texture_release_texture, 0}, 54u, 23u, 1u, 0, 2},
    {{texture_release_texture, 0}, 54u, 0u, 2u, 2, 1},
    {{texture_release_texture, 0}, 0u, 23u, 255u, 3, 1},
    {{texture_release_texture, 0}, 0u, 0u, 1u, 4, 0},
};
enum TextureReleaseCalled : uint8_t { texture_release_calls_free_texture };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TextureReleaseCall {
    TextureReleaseCalled called{};
    uint8_t argument_count{};
    TextureReleaseRef arguments[1]{};
    TextureReleaseRef result{};
};
inline constexpr TextureReleaseCall texture_release_calls[] = {
    {texture_release_calls_free_texture, 1, {{-1, 23}}, {-1, 0}},
    {texture_release_calls_free_texture, 1, {{-1, 54}}, {-1, 0}},
    {texture_release_calls_free_texture, 1, {{-1, 54}}, {-1, 0}},
    {texture_release_calls_free_texture, 1, {{-1, 23}}, {-1, 0}},
};
// End of reference cases ypszvzgtsm.
// clang-format on

/// Supplies the two planes and records which references the renderer used.
struct TexturePlanes {
    static constexpr oa_ref32 source = 0x38001100;
    static constexpr oa_ref32 owned = 0x38001200;
    uint8_t input[18]{};
    const uint8_t* output{};
    uint32_t registrations{};
    uint32_t releases{};

    static uint8_t* resolve(void* context, oa_ref32 reference) {
        auto& planes = *static_cast<TexturePlanes*>(context);
        if (reference == owned) {
            ++planes.releases;
            return const_cast<uint8_t*>(planes.output);
        }
        OA_CHECK(reference == source);
        return planes.input;
    }

    static oa_ref32 refer(void* context, const void* pixels) {
        auto& planes = *static_cast<TexturePlanes*>(context);
        planes.output = static_cast<const uint8_t*>(pixels);
        ++planes.registrations;
        return owned;
    }
};

/// Compares each texture and all bytes of its copy, including the last partial group.
void check_texture_builds() {
    for (const auto& c : texture_build_cases) {
        TexturePlanes planes{};
        std::memcpy(planes.input, c.source_samples, sizeof(planes.input));
        const PictureAccess access{&planes, TexturePlanes::resolve, TexturePlanes::refer};
        uint8_t expected[25];
        std::memset(expected, 0xa5, sizeof(expected));
        SoftwareTexture texture{};
        std::memcpy(&texture, expected, sizeof(texture));
        uint8_t samples[18]{};
        for (const auto& change :
             std::span(texture_build_changes).subspan(c.first_change, c.change_count)) {
            if (change.buffer == texture_build_texture)
                expected[change.offset] = change.value;
            else {
                OA_CHECK(change.buffer == texture_build_owned);
                samples[change.offset] = change.value;
            }
        }

        OA_CHECK(c.source_ref.buffer == texture_build_source && c.source_ref.offset == 0);
        const auto& result = render_build_texture(
            texture,
            access,
            TexturePlanes::source,
            c.format,
            c.width,
            c.height,
            c.palette,
            c.copy_pixels
        );
        const std::unique_ptr<const uint8_t[]> output(planes.output);
        OA_CHECK(c.result.buffer == texture_build_texture && c.result.offset == 0);
        OA_CHECK(&result == &texture);
        OA_CHECK(std::memcmp(&texture, expected, sizeof(expected)) == 0);
        OA_CHECK(std::memcmp(planes.input, c.source_samples, sizeof(planes.input)) == 0);
        OA_CHECK(planes.registrations == c.call_count);
        for (const auto& call :
             std::span(texture_build_calls).subspan(c.first_call, c.call_count)) {
            OA_CHECK(call.called == texture_build_calls_make_texture);
            OA_CHECK(call.argument_count == 2 && call.arguments[0].buffer == -3);
            OA_CHECK(call.result.buffer == texture_build_owned && call.result.offset == 0);
            OA_CHECK(output != nullptr);
            const auto bytes = static_cast<std::size_t>(call.arguments[1].offset);
            if (output)
                OA_CHECK(std::memcmp(output.get(), samples, bytes) == 0);
        }

        // Use the same samples through the display's texture operations.
        TexturePlanes store{};
        std::memcpy(store.input, c.source_samples, sizeof(store.input));
        KingdomsSoftwareBackend record{};
        present::surface::Frame frame{1, 1};
        ImageBuffers buffers{};
        TextureCounts counts{};
        SoftwareBackend backend{record, frame, buffers, counts};
        backend.hooks.pixels = {&store, TexturePlanes::resolve, TexturePlanes::refer};
        auto handle = c.copy_pixels ? backend.track_create(
                                          int32_t(c.format),
                                          int32_t(c.width),
                                          int32_t(c.height),
                                          TexturePlanes::source,
                                          0,
                                          c.palette
                                      )
                                    : backend.bind_surface(
                                          int32_t(c.format),
                                          int32_t(c.width),
                                          int32_t(c.height),
                                          TexturePlanes::source,
                                          c.palette
                                      );
        OA_CHECK(std::memcmp(buffers.bytes(handle).data(), expected, sizeof(expected)) == 0);
        OA_CHECK(store.registrations == c.call_count);
        if (store.output) {
            const auto& call = texture_build_calls[c.first_call];
            const auto bytes = static_cast<std::size_t>(call.arguments[1].offset);
            OA_CHECK(std::memcmp(store.output, samples, bytes) == 0);
        }
        backend.release_surface(handle);
        OA_CHECK(handle == 0 && store.releases == c.call_count);
    }
}

/// Returns each owned plane for deletion in the order the renderer requests it.
struct TextureReleases {
    std::unique_ptr<uint8_t[]> indices = std::make_unique<uint8_t[]>(1);
    std::unique_ptr<uint8_t[]> samples = std::make_unique<uint8_t[]>(2);
    std::vector<oa_ref32> references{};

    static uint8_t* resolve(void* context, oa_ref32 reference) {
        auto& releases = *static_cast<TextureReleases*>(context);
        releases.references.push_back(reference);
        if (reference == 23)
            return releases.indices.release();
        OA_CHECK(reference == 54);
        return releases.samples.release();
    }
};

void check_textures() {
    check_texture_builds();
    for (const auto& c : texture_release_cases) {
        TextureReleases releases{};
        const PictureAccess access{&releases, TextureReleases::resolve, nullptr};
        SoftwareTexture texture{};
        uint8_t initial[25];
        std::memset(initial, 0xa5, sizeof(initial));
        std::memcpy(&texture, initial, sizeof(texture));
        texture.indices = c.texture_indices;
        texture.samples = c.texture_samples;
        texture.owns_pixels = c.texture_owner;
        const auto before = texture;
        render_release_flagged_pair(texture, access);
        OA_CHECK(std::memcmp(&texture, &before, sizeof(texture)) == 0);
        OA_CHECK(releases.references.size() == c.call_count);
        const auto calls = std::span(texture_release_calls).subspan(c.first_call, c.call_count);
        for (std::size_t i = 0; i < calls.size() && i < releases.references.size(); ++i) {
            OA_CHECK(calls[i].called == texture_release_calls_free_texture);
            OA_CHECK(calls[i].argument_count == 1);
            OA_CHECK(releases.references[i] == calls[i].arguments[0].offset);
        }
    }
    for (const auto& c : texture_palette_cases) {
        uint8_t expected[25];
        std::memset(expected, 0xa5, sizeof(expected));
        SoftwareTexture texture{};
        std::memcpy(&texture, expected, sizeof(texture));
        for (const auto& change :
             std::span(texture_palette_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == texture_palette_texture);
            expected[change.offset] = change.value;
        }
        render_set_texture_palette(texture, c.palette);
        OA_CHECK(std::memcmp(&texture, expected, sizeof(expected)) == 0);
    }
}

// Reference cases, generated: set xjxvgzrsgp, 3 cases. Do not edit by hand.
enum BitmapOutputBuffer : int8_t {
    bitmap_output_draw,
    bitmap_output_source,
    bitmap_output_path,
    bitmap_output_line
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BitmapOutputRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BitmapOutputCase {
    BitmapOutputRef draw_ref{};
    BitmapOutputRef path_ref{};
    int32_t draw_width{};
    int32_t draw_height{};
    BitmapOutputRef draw_frame{};
    uint16_t source_samples[16]{};
    uint32_t result{};
    /// Index into bitmap_output_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bitmap_output_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BitmapOutputCase bitmap_output_cases[] = {
    {{bitmap_output_draw, 0},
     {bitmap_output_path, 0},
     3,
     3,
     {bitmap_output_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     0u,
     0,
     0,
     0,
     1},
    {{bitmap_output_draw, 0},
     {bitmap_output_path, 0},
     3,
     3,
     {bitmap_output_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     1u,
     0,
     9,
     1,
     13},
    {{bitmap_output_draw, 0},
     {bitmap_output_path, 0},
     4,
     2,
     {bitmap_output_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     1u,
     9,
     12,
     14,
     12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BitmapOutputChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BitmapOutputChange bitmap_output_changes[] = {
    {bitmap_output_line, 0, 0x00}, {bitmap_output_line, 1, 0x00},  {bitmap_output_line, 2, 0x00},
    {bitmap_output_line, 3, 0xf8}, {bitmap_output_line, 4, 0xf8},  {bitmap_output_line, 5, 0xf8},
    {bitmap_output_line, 6, 0xf8}, {bitmap_output_line, 7, 0x00},  {bitmap_output_line, 8, 0x00},
    {bitmap_output_line, 0, 0x00}, {bitmap_output_line, 1, 0x00},  {bitmap_output_line, 2, 0x00},
    {bitmap_output_line, 3, 0xf8}, {bitmap_output_line, 4, 0xf8},  {bitmap_output_line, 5, 0xf8},
    {bitmap_output_line, 6, 0xf8}, {bitmap_output_line, 7, 0x00},  {bitmap_output_line, 8, 0x00},
    {bitmap_output_line, 9, 0x00}, {bitmap_output_line, 10, 0xf8}, {bitmap_output_line, 11, 0x00},
};

enum BitmapOutputCalled : uint8_t {
    bitmap_output_calls_open,
    bitmap_output_calls_write,
    bitmap_output_calls_tell,
    bitmap_output_calls_allocate,
    bitmap_output_calls_seek,
    bitmap_output_calls_release,
    bitmap_output_calls_close
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BitmapOutputCall {
    BitmapOutputCalled called{};
    uint8_t argument_count{};
    BitmapOutputRef arguments[4]{};
    BitmapOutputRef result{};
};

inline constexpr BitmapOutputCall bitmap_output_calls[] = {
    {bitmap_output_calls_open, 2, {{bitmap_output_path, 0}, {-3, 0}}, {-1, 0}},
    {bitmap_output_calls_open, 2, {{bitmap_output_path, 0}, {-3, 0}}, {-1, 123}},
    {bitmap_output_calls_write, 4, {{-2, 0}, {-1, 14}, {-1, 1}, {-1, 123}}, {-1, 1}},
    {bitmap_output_calls_write, 4, {{-2, 0}, {-1, 40}, {-1, 1}, {-1, 123}}, {-1, 1}},
    {bitmap_output_calls_tell, 1, {{-1, 123}}, {-1, 54}},
    {bitmap_output_calls_allocate, 1, {{-1, 9}}, {bitmap_output_line, 0}},
    {bitmap_output_calls_write, 4, {{bitmap_output_line, 0}, {-1, 3}, {-1, 3}, {-1, 123}}, {-1, 1}},
    {bitmap_output_calls_write, 4, {{bitmap_output_line, 0}, {-1, 3}, {-1, 3}, {-1, 123}}, {-1, 1}},
    {bitmap_output_calls_write, 4, {{bitmap_output_line, 0}, {-1, 3}, {-1, 3}, {-1, 123}}, {-1, 1}},
    {bitmap_output_calls_tell, 1, {{-1, 123}}, {-1, 81}},
    {bitmap_output_calls_seek, 3, {{-1, 123}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {bitmap_output_calls_write, 4, {{-2, 0}, {-1, 14}, {-1, 1}, {-1, 123}}, {-1, 1}},
    {bitmap_output_calls_release, 1, {{bitmap_output_line, 0}}, {-1, 0}},
    {bitmap_output_calls_close, 1, {{-1, 123}}, {-1, 0}},
    {bitmap_output_calls_open, 2, {{bitmap_output_path, 0}, {-3, 0}}, {-1, 123}},
    {bitmap_output_calls_write, 4, {{-2, 0}, {-1, 14}, {-1, 1}, {-1, 123}}, {-1, 1}},
    {bitmap_output_calls_write, 4, {{-2, 0}, {-1, 40}, {-1, 1}, {-1, 123}}, {-1, 1}},
    {bitmap_output_calls_tell, 1, {{-1, 123}}, {-1, 54}},
    {bitmap_output_calls_allocate, 1, {{-1, 12}}, {bitmap_output_line, 0}},
    {bitmap_output_calls_write, 4, {{bitmap_output_line, 0}, {-1, 3}, {-1, 4}, {-1, 123}}, {-1, 1}},
    {bitmap_output_calls_write, 4, {{bitmap_output_line, 0}, {-1, 3}, {-1, 4}, {-1, 123}}, {-1, 1}},
    {bitmap_output_calls_tell, 1, {{-1, 123}}, {-1, 78}},
    {bitmap_output_calls_seek, 3, {{-1, 123}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {bitmap_output_calls_write, 4, {{-2, 0}, {-1, 14}, {-1, 1}, {-1, 123}}, {-1, 1}},
    {bitmap_output_calls_release, 1, {{bitmap_output_line, 0}}, {-1, 0}},
    {bitmap_output_calls_close, 1, {{-1, 123}}, {-1, 0}},
};
// End of reference cases xjxvgzrsgp.

// Reference cases, generated: set kjpkznkrwp, 11 cases. Do not edit by hand.
enum CopySurfaceBuffer : int8_t {
    copy_surface_draw,
    copy_surface_source,
    copy_surface_target,
    copy_surface_surface
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CopySurfaceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CopySurfaceCase {
    CopySurfaceRef draw_ref{};
    CopySurfaceRef surface_ref{};
    int32_t draw_width{};
    int32_t draw_height{};
    CopySurfaceRef draw_frame{};
    uint16_t source_samples[16]{};
    uint32_t surface_rows{};
    int32_t surface_pitch{};
    CopySurfaceRef surface_pixels{};
    /// Index into copy_surface_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CopySurfaceCase copy_surface_cases[] = {
    {{copy_surface_draw, 0},
     {copy_surface_surface, 0},
     8,
     0,
     {copy_surface_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     2u,
     21,
     {copy_surface_target, 0},
     0,
     32},
    {{copy_surface_draw, 0},
     {copy_surface_surface, 0},
     16,
     0,
     {copy_surface_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     1u,
     32,
     {copy_surface_target, 0},
     32,
     32},
    {{copy_surface_draw, 0},
     {copy_surface_surface, 0},
     5,
     0,
     {copy_surface_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     3u,
     12,
     {copy_surface_target, 1},
     64,
     30},
    {{copy_surface_draw, 0},
     {copy_surface_surface, 0},
     3,
     0,
     {copy_surface_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     2u,
     7,
     {copy_surface_target, 0},
     94,
     12},
    {{copy_surface_draw, 0},
     {copy_surface_surface, 0},
     8,
     0,
     {copy_surface_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     0u,
     16,
     {copy_surface_target, 0},
     106,
     0},
    {{copy_surface_draw, 0},
     {copy_surface_surface, 0},
     8,
     0,
     {copy_surface_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     1u,
     16,
     {copy_surface_source, 8},
     106,
     15},
    {{copy_surface_draw, 0},
     {copy_surface_surface, 0},
     8,
     0,
     {copy_surface_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     1u,
     16,
     {copy_surface_source, 4},
     121,
     15},
    {{copy_surface_draw, 0},
     {copy_surface_surface, 0},
     6,
     0,
     {copy_surface_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     1u,
     12,
     {copy_surface_source, 8},
     136,
     11},
    {{copy_surface_draw, 0},
     {copy_surface_surface, 0},
     8,
     0,
     {copy_surface_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     1u,
     16,
     {copy_surface_source, 1},
     147,
     14},
    {{copy_surface_draw, 0},
     {copy_surface_surface, 0},
     9,
     0,
     {copy_surface_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     1u,
     18,
     {copy_surface_source, 8},
     161,
     17},
    {{copy_surface_draw, 0},
     {copy_surface_surface, 0},
     3,
     0,
     {copy_surface_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     1u,
     6,
     {copy_surface_source, 1},
     178,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CopySurfaceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CopySurfaceChange copy_surface_changes[] = {
    {copy_surface_target, 0, 0x00},  {copy_surface_target, 1, 0x80},
    {copy_surface_target, 2, 0xff},  {copy_surface_target, 3, 0x7f},
    {copy_surface_target, 4, 0x1f},  {copy_surface_target, 5, 0x00},
    {copy_surface_target, 6, 0xe0},  {copy_surface_target, 7, 0x03},
    {copy_surface_target, 8, 0x00},  {copy_surface_target, 9, 0x7c},
    {copy_surface_target, 10, 0xaa}, {copy_surface_target, 11, 0xaa},
    {copy_surface_target, 12, 0x55}, {copy_surface_target, 13, 0x55},
    {copy_surface_target, 14, 0x80}, {copy_surface_target, 15, 0x80},
    {copy_surface_target, 21, 0xfd}, {copy_surface_target, 22, 0xff},
    {copy_surface_target, 23, 0xfd}, {copy_surface_target, 24, 0x11},
    {copy_surface_target, 25, 0x80}, {copy_surface_target, 26, 0x97},
    {copy_surface_target, 27, 0x20}, {copy_surface_target, 28, 0xf1},
    {copy_surface_target, 29, 0xee}, {copy_surface_target, 30, 0xf3},
    {copy_surface_target, 31, 0xa3}, {copy_surface_target, 32, 0x99},
    {copy_surface_target, 33, 0xee}, {copy_surface_target, 34, 0xbd},
    {copy_surface_target, 35, 0xf7}, {copy_surface_target, 36, 0x00},
    {copy_surface_target, 0, 0x00},  {copy_surface_target, 1, 0x80},
    {copy_surface_target, 2, 0xff},  {copy_surface_target, 3, 0x7f},
    {copy_surface_target, 4, 0x1f},  {copy_surface_target, 5, 0x00},
    {copy_surface_target, 6, 0xe0},  {copy_surface_target, 7, 0x03},
    {copy_surface_target, 8, 0x00},  {copy_surface_target, 9, 0x7c},
    {copy_surface_target, 10, 0xaa}, {copy_surface_target, 11, 0xaa},
    {copy_surface_target, 12, 0x55}, {copy_surface_target, 13, 0x55},
    {copy_surface_target, 14, 0x80}, {copy_surface_target, 15, 0x80},
    {copy_surface_target, 16, 0xfd}, {copy_surface_target, 17, 0xff},
    {copy_surface_target, 18, 0xfd}, {copy_surface_target, 19, 0x11},
    {copy_surface_target, 20, 0x80}, {copy_surface_target, 21, 0x97},
    {copy_surface_target, 22, 0x20}, {copy_surface_target, 23, 0xf1},
    {copy_surface_target, 24, 0xee}, {copy_surface_target, 25, 0xf3},
    {copy_surface_target, 26, 0xa3}, {copy_surface_target, 27, 0x99},
    {copy_surface_target, 28, 0xee}, {copy_surface_target, 29, 0xbd},
    {copy_surface_target, 30, 0xf7}, {copy_surface_target, 31, 0x00},
    {copy_surface_target, 1, 0x00},  {copy_surface_target, 2, 0x80},
    {copy_surface_target, 3, 0xff},  {copy_surface_target, 4, 0x7f},
    {copy_surface_target, 5, 0x1f},  {copy_surface_target, 6, 0x00},
    {copy_surface_target, 7, 0xe0},  {copy_surface_target, 8, 0x03},
    {copy_surface_target, 9, 0x00},  {copy_surface_target, 10, 0x7c},
    {copy_surface_target, 13, 0xaa}, {copy_surface_target, 14, 0xaa},
    {copy_surface_target, 15, 0x55}, {copy_surface_target, 16, 0x55},
    {copy_surface_target, 17, 0x80}, {copy_surface_target, 18, 0x80},
    {copy_surface_target, 19, 0xfd}, {copy_surface_target, 20, 0xff},
    {copy_surface_target, 21, 0xfd}, {copy_surface_target, 22, 0x11},
    {copy_surface_target, 25, 0x80}, {copy_surface_target, 26, 0x97},
    {copy_surface_target, 27, 0x20}, {copy_surface_target, 28, 0xf1},
    {copy_surface_target, 29, 0xee}, {copy_surface_target, 30, 0xf3},
    {copy_surface_target, 31, 0xa3}, {copy_surface_target, 32, 0x99},
    {copy_surface_target, 33, 0xee}, {copy_surface_target, 34, 0xbd},
    {copy_surface_target, 0, 0x00},  {copy_surface_target, 1, 0x80},
    {copy_surface_target, 2, 0xff},  {copy_surface_target, 3, 0x7f},
    {copy_surface_target, 4, 0x1f},  {copy_surface_target, 5, 0x00},
    {copy_surface_target, 7, 0xe0},  {copy_surface_target, 8, 0x03},
    {copy_surface_target, 9, 0x00},  {copy_surface_target, 10, 0x7c},
    {copy_surface_target, 11, 0xaa}, {copy_surface_target, 12, 0xaa},
    {copy_surface_source, 9, 0x80},  {copy_surface_source, 10, 0xff},
    {copy_surface_source, 11, 0x7f}, {copy_surface_source, 12, 0x1f},
    {copy_surface_source, 13, 0x00}, {copy_surface_source, 14, 0xe0},
    {copy_surface_source, 15, 0x03}, {copy_surface_source, 16, 0x00},
    {copy_surface_source, 17, 0x7c}, {copy_surface_source, 18, 0xaa},
    {copy_surface_source, 19, 0xaa}, {copy_surface_source, 20, 0x55},
    {copy_surface_source, 21, 0x55}, {copy_surface_source, 22, 0x80},
    {copy_surface_source, 23, 0x80}, {copy_surface_source, 4, 0x00},
    {copy_surface_source, 5, 0x80},  {copy_surface_source, 6, 0xff},
    {copy_surface_source, 7, 0x7f},  {copy_surface_source, 9, 0x80},
    {copy_surface_source, 10, 0xff}, {copy_surface_source, 11, 0x7f},
    {copy_surface_source, 12, 0x00}, {copy_surface_source, 13, 0x80},
    {copy_surface_source, 14, 0xff}, {copy_surface_source, 15, 0x7f},
    {copy_surface_source, 16, 0x00}, {copy_surface_source, 17, 0x80},
    {copy_surface_source, 18, 0xff}, {copy_surface_source, 19, 0x7f},
    {copy_surface_source, 9, 0x80},  {copy_surface_source, 10, 0xff},
    {copy_surface_source, 11, 0x7f}, {copy_surface_source, 12, 0x1f},
    {copy_surface_source, 13, 0x00}, {copy_surface_source, 14, 0xe0},
    {copy_surface_source, 15, 0x03}, {copy_surface_source, 16, 0x00},
    {copy_surface_source, 17, 0x80}, {copy_surface_source, 18, 0xff},
    {copy_surface_source, 19, 0x7f}, {copy_surface_source, 1, 0x00},
    {copy_surface_source, 2, 0x80},  {copy_surface_source, 3, 0xff},
    {copy_surface_source, 4, 0x7f},  {copy_surface_source, 5, 0x7f},
    {copy_surface_source, 6, 0x00},  {copy_surface_source, 7, 0xe0},
    {copy_surface_source, 8, 0x03},  {copy_surface_source, 9, 0x03},
    {copy_surface_source, 10, 0x7c}, {copy_surface_source, 12, 0xaa},
    {copy_surface_source, 13, 0xaa}, {copy_surface_source, 14, 0x55},
    {copy_surface_source, 16, 0x80}, {copy_surface_source, 9, 0x80},
    {copy_surface_source, 10, 0xff}, {copy_surface_source, 11, 0x7f},
    {copy_surface_source, 12, 0x1f}, {copy_surface_source, 13, 0x00},
    {copy_surface_source, 14, 0xe0}, {copy_surface_source, 15, 0x03},
    {copy_surface_source, 16, 0x00}, {copy_surface_source, 17, 0x80},
    {copy_surface_source, 18, 0xff}, {copy_surface_source, 19, 0x7f},
    {copy_surface_source, 20, 0x1f}, {copy_surface_source, 21, 0x00},
    {copy_surface_source, 22, 0xe0}, {copy_surface_source, 23, 0x03},
    {copy_surface_source, 24, 0x00}, {copy_surface_source, 25, 0x80},
    {copy_surface_source, 1, 0x00},  {copy_surface_source, 2, 0x80},
    {copy_surface_source, 3, 0xff},  {copy_surface_source, 4, 0x7f},
    {copy_surface_source, 5, 0x7f},  {copy_surface_source, 6, 0x7f},
};
// End of reference cases kjpkznkrwp.

// Reference cases, generated: set pwwmqwwwgs, 6 cases. Do not edit by hand.
enum ExpandSurfaceBuffer : int8_t {
    expand_surface_draw,
    expand_surface_source,
    expand_surface_target,
    expand_surface_surface
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ExpandSurfaceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ExpandSurfaceCase {
    ExpandSurfaceRef draw_ref{};
    ExpandSurfaceRef surface_ref{};
    int32_t draw_width{};
    int32_t draw_height{};
    ExpandSurfaceRef draw_frame{};
    uint16_t source_samples[16]{};
    uint32_t surface_rows{};
    int32_t surface_pitch{};
    ExpandSurfaceRef surface_pixels{};
    uint8_t paired{};
    /// Index into expand_surface_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ExpandSurfaceCase expand_surface_cases[] = {
    {{expand_surface_draw, 0},
     {expand_surface_surface, 0},
     8,
     0,
     {expand_surface_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     2u,
     19,
     {expand_surface_target, 0},
     1u,
     0,
     32},
    {{expand_surface_draw, 0},
     {expand_surface_surface, 0},
     7,
     0,
     {expand_surface_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     2u,
     15,
     {expand_surface_target, 1},
     0u,
     32,
     24},
    {{expand_surface_draw, 0},
     {expand_surface_surface, 0},
     2,
     0,
     {expand_surface_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     2u,
     5,
     {expand_surface_target, 0},
     0u,
     56,
     8},
    {{expand_surface_draw, 0},
     {expand_surface_surface, 0},
     4,
     0,
     {expand_surface_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     0u,
     10,
     {expand_surface_target, 0},
     1u,
     64,
     0},
    {{expand_surface_draw, 0},
     {expand_surface_surface, 0},
     4,
     0,
     {expand_surface_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     1u,
     8,
     {expand_surface_source, 4},
     1u,
     64,
     7},
    {{expand_surface_draw, 0},
     {expand_surface_surface, 0},
     4,
     0,
     {expand_surface_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     1u,
     8,
     {expand_surface_source, 4},
     0u,
     71,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ExpandSurfaceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ExpandSurfaceChange expand_surface_changes[] = {
    {expand_surface_target, 0, 0x00},  {expand_surface_target, 1, 0x00},
    {expand_surface_target, 2, 0xdf},  {expand_surface_target, 3, 0xff},
    {expand_surface_target, 4, 0x1f},  {expand_surface_target, 5, 0x00},
    {expand_surface_target, 6, 0xc0},  {expand_surface_target, 7, 0x07},
    {expand_surface_target, 8, 0x00},  {expand_surface_target, 9, 0xf8},
    {expand_surface_target, 10, 0x4a}, {expand_surface_target, 11, 0x55},
    {expand_surface_target, 12, 0x95}, {expand_surface_target, 13, 0xaa},
    {expand_surface_target, 14, 0x00}, {expand_surface_target, 15, 0x01},
    {expand_surface_target, 19, 0xdd}, {expand_surface_target, 20, 0xff},
    {expand_surface_target, 21, 0xdd}, {expand_surface_target, 22, 0x23},
    {expand_surface_target, 23, 0x00}, {expand_surface_target, 24, 0x2f},
    {expand_surface_target, 25, 0x40}, {expand_surface_target, 26, 0xe2},
    {expand_surface_target, 27, 0xce}, {expand_surface_target, 28, 0xe7},
    {expand_surface_target, 29, 0x43}, {expand_surface_target, 30, 0x33},
    {expand_surface_target, 31, 0xce}, {expand_surface_target, 32, 0x7b},
    {expand_surface_target, 33, 0xd7}, {expand_surface_target, 34, 0x01},
    {expand_surface_target, 1, 0x00},  {expand_surface_target, 2, 0x00},
    {expand_surface_target, 3, 0xdf},  {expand_surface_target, 4, 0xff},
    {expand_surface_target, 5, 0x1f},  {expand_surface_target, 6, 0x00},
    {expand_surface_target, 7, 0xc0},  {expand_surface_target, 8, 0x07},
    {expand_surface_target, 9, 0x00},  {expand_surface_target, 10, 0xf8},
    {expand_surface_target, 11, 0x4a}, {expand_surface_target, 12, 0x55},
    {expand_surface_target, 16, 0x00}, {expand_surface_target, 17, 0x01},
    {expand_surface_target, 18, 0xdd}, {expand_surface_target, 19, 0xff},
    {expand_surface_target, 20, 0xdd}, {expand_surface_target, 21, 0x23},
    {expand_surface_target, 22, 0x00}, {expand_surface_target, 23, 0x2f},
    {expand_surface_target, 24, 0x40}, {expand_surface_target, 25, 0xe2},
    {expand_surface_target, 26, 0xce}, {expand_surface_target, 27, 0xe7},
    {expand_surface_target, 0, 0x00},  {expand_surface_target, 1, 0x00},
    {expand_surface_target, 2, 0xdf},  {expand_surface_target, 3, 0xff},
    {expand_surface_target, 5, 0x1f},  {expand_surface_target, 6, 0x00},
    {expand_surface_target, 7, 0xc0},  {expand_surface_target, 8, 0x07},
    {expand_surface_source, 4, 0x00},  {expand_surface_source, 6, 0xdf},
    {expand_surface_source, 7, 0xff},  {expand_surface_source, 8, 0x1f},
    {expand_surface_source, 9, 0x00},  {expand_surface_source, 10, 0xc0},
    {expand_surface_source, 11, 0x07}, {expand_surface_source, 4, 0x00},
    {expand_surface_source, 6, 0xdf},  {expand_surface_source, 7, 0xff},
    {expand_surface_source, 9, 0x00},  {expand_surface_source, 10, 0x9f},
    {expand_surface_source, 11, 0xff},
};
// End of reference cases pwwmqwwwgs.

// Reference cases, generated: set pjwzyvrqtm, 8 cases. Do not edit by hand.
enum FetchRectangleBuffer : int8_t {
    fetch_rectangle_draw,
    fetch_rectangle_source,
    fetch_rectangle_target
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FetchRectangleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FetchRectangleCase {
    FetchRectangleRef draw_ref{};
    int32_t x{};
    int32_t y{};
    uint32_t columns{};
    int32_t rows{};
    FetchRectangleRef target_ref{};
    int32_t draw_width{};
    int32_t draw_height{};
    FetchRectangleRef draw_frame{};
    uint16_t source_samples[16]{};
    /// Index into fetch_rectangle_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr FetchRectangleCase fetch_rectangle_cases[] = {
    {{fetch_rectangle_draw, 0},
     1,
     1,
     3u,
     2,
     {fetch_rectangle_target, 0},
     4,
     0,
     {fetch_rectangle_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     0,
     12},
    {{fetch_rectangle_draw, 0},
     2,
     0,
     1u,
     4,
     {fetch_rectangle_target, 0},
     4,
     0,
     {fetch_rectangle_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     12,
     8},
    {{fetch_rectangle_draw, 0},
     0,
     0,
     4u,
     1,
     {fetch_rectangle_target, 0},
     3,
     0,
     {fetch_rectangle_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     20,
     8},
    {{fetch_rectangle_draw, 0},
     0,
     0,
     0u,
     3,
     {fetch_rectangle_target, 0},
     4,
     0,
     {fetch_rectangle_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     28,
     0},
    {{fetch_rectangle_draw, 0},
     0,
     1,
     2u,
     0,
     {fetch_rectangle_target, 0},
     4,
     0,
     {fetch_rectangle_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     28,
     0},
    {{fetch_rectangle_draw, 0},
     1,
     0,
     1u,
     -1,
     {fetch_rectangle_target, 0},
     4,
     0,
     {fetch_rectangle_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     28,
     0},
    {{fetch_rectangle_draw, 0},
     -1,
     2,
     2u,
     1,
     {fetch_rectangle_target, 0},
     4,
     0,
     {fetch_rectangle_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     28,
     4},
    {{fetch_rectangle_draw, 0},
     0,
     0,
     2147483650u,
     1,
     {fetch_rectangle_target, 0},
     4,
     0,
     {fetch_rectangle_source, 0},
     {32768u,
      32767u,
      31u,
      992u,
      31744u,
      43690u,
      21845u,
      32896u,
      65533u,
      4605u,
      38784u,
      61728u,
      62446u,
      39331u,
      48622u,
      247u},
     32,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FetchRectangleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FetchRectangleChange fetch_rectangle_changes[] = {
    {fetch_rectangle_target, 0, 0xaa},  {fetch_rectangle_target, 1, 0xaa},
    {fetch_rectangle_target, 2, 0x55},  {fetch_rectangle_target, 3, 0x55},
    {fetch_rectangle_target, 4, 0x80},  {fetch_rectangle_target, 5, 0x80},
    {fetch_rectangle_target, 6, 0xfd},  {fetch_rectangle_target, 7, 0x11},
    {fetch_rectangle_target, 8, 0x80},  {fetch_rectangle_target, 9, 0x97},
    {fetch_rectangle_target, 10, 0x20}, {fetch_rectangle_target, 11, 0xf1},
    {fetch_rectangle_target, 0, 0x1f},  {fetch_rectangle_target, 1, 0x00},
    {fetch_rectangle_target, 2, 0x55},  {fetch_rectangle_target, 3, 0x55},
    {fetch_rectangle_target, 4, 0x80},  {fetch_rectangle_target, 5, 0x97},
    {fetch_rectangle_target, 6, 0xee},  {fetch_rectangle_target, 7, 0xbd},
    {fetch_rectangle_target, 0, 0x00},  {fetch_rectangle_target, 1, 0x80},
    {fetch_rectangle_target, 2, 0xff},  {fetch_rectangle_target, 3, 0x7f},
    {fetch_rectangle_target, 4, 0x1f},  {fetch_rectangle_target, 5, 0x00},
    {fetch_rectangle_target, 6, 0xe0},  {fetch_rectangle_target, 7, 0x03},
    {fetch_rectangle_target, 0, 0x80},  {fetch_rectangle_target, 1, 0x80},
    {fetch_rectangle_target, 2, 0xfd},  {fetch_rectangle_target, 3, 0xff},
    {fetch_rectangle_target, 0, 0x00},  {fetch_rectangle_target, 1, 0x80},
    {fetch_rectangle_target, 2, 0xff},  {fetch_rectangle_target, 3, 0x7f},
};
// End of reference cases pjwzyvrqtm.

const std::vector<uint8_t> bitmap_files[] = {
    {0x42, 0x4d, 0x51, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x00, 0x00, 0x00,
     0x28, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x01, 0x00,
     0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1b, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa8, 0x50,
     0xa8, 0x00, 0x20, 0x00, 0xe8, 0xf8, 0xf8, 0x00, 0xf8, 0x00, 0x00, 0x00, 0xf8, 0x50,
     0xa8, 0x50, 0x00, 0x00, 0x00, 0xf8, 0xf8, 0xf8, 0xf8, 0x00, 0x00},
    {0x42, 0x4d, 0x4e, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x00, 0x00, 0x00, 0x28, 0x00,
     0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x01, 0x00, 0x18, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xf8, 0x50, 0xa8, 0x50, 0xa8, 0x50, 0xa8, 0x00,
     0x20, 0x00, 0x00, 0x00, 0x00, 0xf8, 0xf8, 0xf8, 0xf8, 0x00, 0x00, 0x00, 0xf8, 0x00},
};

/// Builds the packed samples used for each row or file check.
struct RowInput {
    KingdomsSoftwareBackend backend{};
    std::array<uint8_t, 48> source{};
    std::array<uint8_t, 64> target{};

    explicit RowInput(const auto& c) {
        DrawSettings settings{};
        settings.width = c.draw_width;
        settings.height = c.draw_height;
        prepare_display(backend, settings);
        for (size_t i = 0; i < std::size(c.source_samples); ++i)
            oa::base::bytes::store_le16(source.data() + 2 * i, c.source_samples[i]);
        target.fill(0xa5);
    }

    /// Compares the complete source and destination, including unchanged pitch padding.
    void check(const auto& c, const auto& changes) const {
        RowInput expected(c);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = changes[c.first_change + i];
            if (change.buffer == c.draw_frame.buffer)
                expected.source[change.offset] = change.value;
            else
                expected.target[change.offset] = change.value;
        }
        OA_CHECK(source == expected.source);
        OA_CHECK(target == expected.target);
    }
};

/// Exercises both separate and overlapping locks to check the order of group reads.
void check_surface_rows(const auto& c, const auto& changes, auto operation) {
    RowInput input(c);
    SurfaceDescription surface{};
    surface.height = c.surface_rows;
    surface.pitch = c.surface_pitch;
    const auto start = static_cast<uint32_t>(c.surface_pixels.offset);
    surface.pixels = 64u + start;
    auto buffer = c.surface_pixels.buffer == c.draw_frame.buffer ? std::span<uint8_t>(input.source)
                                                                 : std::span<uint8_t>(input.target);
    operation(input.backend, input.source, surface, buffer.subspan(start));
    input.check(c, changes);
}

/// Checks the complete bitmap, including its file size and unpadded rows.
void check_bitmaps() {
    const auto folder = oa::test::make_scratch_directory("software-frame");
    size_t written = 0;
    for (const auto& c : bitmap_output_cases) {
        const auto calls = std::span(bitmap_output_calls).subspan(c.first_call, c.call_count);
        const auto path =
            calls.front().result.offset ? folder / "screen.bmp" : folder / "missing" / "screen.bmp";
        std::ofstream output(path, std::ios::binary);
        OA_CHECK(output.is_open() == (c.result != 0));
        if (!c.result) {
            OA_CHECK(!std::filesystem::exists(path));
            continue;
        }
        using namespace oa::present::drawing;
        const BitmapWriter<BitmapLayout::packed_bgr> writer{c.draw_width, c.draw_height};
        OA_CHECK(writer.begin(output));
        OA_CHECK(writer.rows(
            output,
            output.tellp(),
            {0, 0, c.draw_width, c.draw_height},
            c.source_samples,
            c.draw_width
        ));
        output.close();
        std::ifstream file(path, std::ios::binary);
        const std::vector<uint8_t> data(std::istreambuf_iterator<char>(file), {});
        OA_CHECK(data == bitmap_files[written]);
        ++written;
        size_t row_bytes = 0;
        for (const auto& call : calls) {
            if (call.called == bitmap_output_calls_allocate)
                row_bytes = static_cast<size_t>(call.arguments[0].offset);
        }
        std::vector<uint8_t> last_row(row_bytes, 0x99);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = bitmap_output_changes[c.first_change + i];
            last_row[change.offset] = change.value;
        }
        OA_CHECK(
            data.size() >= row_bytes &&
            std::equal(last_row.rbegin(), last_row.rend(), data.rbegin())
        );
    }
    std::filesystem::remove_all(folder);
}

/// Checks packed rectangle reads, surface transfer, color expansion and screenshots.
void check_rows() {
    for (const auto& c : fetch_rectangle_cases) {
        RowInput input(c);
        SoftwareBackend::read_rect(
            input.backend, input.source, c.x, c.y, c.columns, c.rows, input.target
        );
        input.check(c, fetch_rectangle_changes);
    }
    for (const auto& c : copy_surface_cases)
        check_surface_rows(c, copy_surface_changes, SoftwareBackend::copy_rows);
    for (const auto& c : expand_surface_cases) {
        check_surface_rows(
            c,
            expand_surface_changes,
            [&](const auto& backend, const auto& source, const auto& surface, auto target) {
                SoftwareBackend::convert_rows(backend, source, surface, target, c.paired != 0);
            }
        );
    }
    check_bitmaps();
}

} // namespace

void check_render_core_15() {
    OA_CHECK(oa::kingdoms::present::core::pending_render_core_15().empty());
    check_factory();
    check_lifetime();
    check_release();
    check_sizing();
    check_presentation();
    check_modes();
#ifndef _WIN32
    check_mode_limit();
#endif
    check_textures();
    check_rows();
}
