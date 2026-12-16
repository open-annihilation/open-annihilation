// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/script/machine.hpp"

#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/sim/script_state.hpp"
#include "oa/sim/script_vm.hpp"
#include "oa/sim/unit_script.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <vector>

namespace {

namespace machine = oa::kingdoms::sim::script::machine;
namespace us = oa::sim::unit_script;
namespace vm = oa::sim::script_vm;
namespace state = oa::sim::script_state;

// Reference cases, generated: set xhhqkgznxq, 5 cases. Do not edit by hand.
enum LookupBuffer : int8_t {
    lookup_machine,
    lookup_program,
    lookup_entries,
    lookup_names,
    lookup_text,
    lookup_code
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LookupRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LookupCase {
    LookupRef self{};
    LookupRef query{};
    uint32_t machine_active{};
    int32_t result{};
};

inline constexpr LookupCase lookup_cases[] = {
    {{lookup_machine, 0}, {lookup_text, 0}, 0u, 0},
    {{lookup_machine, 0}, {lookup_text, 12}, 0u, 1},
    {{lookup_machine, 0}, {lookup_text, 24}, 0u, 0},
    {{lookup_machine, 0}, {lookup_text, 36}, 0u, -1},
    {{lookup_machine, 0}, {lookup_text, 48}, 0u, -1},
};

// End of reference cases xhhqkgznxq.
// Reference cases, generated: set ypksrtxgmt, 3 cases. Do not edit by hand.
enum ClaimNameBuffer : int8_t {
    claim_name_machine,
    claim_name_program,
    claim_name_entries,
    claim_name_names,
    claim_name_text,
    claim_name_code
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClaimNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClaimNameCase {
    ClaimNameRef self{};
    ClaimNameRef query{};
    ClaimNameRef machine_program{};
    uint32_t machine_active{};
    int32_t result{};
    /// Index into claim_name_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClaimNameCase claim_name_cases[] = {
    {{claim_name_machine, 0}, {claim_name_text, 12}, {claim_name_program, 0}, 15u, 15, 0, 8},
    {{claim_name_machine, 0}, {claim_name_text, 36}, {claim_name_program, 0}, 0u, -1, 8, 0},
    {{claim_name_machine, 0}, {claim_name_text, 0}, {-1, 0}, 0u, -1, 8, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClaimNameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClaimNameChange claim_name_changes[] = {
    {claim_name_machine, 2495, 0x01},
    {claim_name_machine, 2496, 0x01},
    {claim_name_machine, 2500, 0xff},
    {claim_name_machine, 2501, 0xff},
    {claim_name_machine, 2502, 0xff},
    {claim_name_machine, 2503, 0xff},
    {claim_name_machine, 2520, 0x01},
    {claim_name_machine, 2656, 0x10},
};

// End of reference cases ypksrtxgmt.
// Reference cases, generated: set rttwpqwwvn, 5 cases. Do not edit by hand.
enum ClaimIndexBuffer : int8_t {
    claim_index_machine,
    claim_index_program,
    claim_index_entries,
    claim_index_names,
    claim_index_text,
    claim_index_code
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClaimIndexRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClaimIndexCase {
    ClaimIndexRef self{};
    int32_t index{};
    uint32_t machine_active{};
    int32_t result{};
    /// Index into claim_index_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClaimIndexCase claim_index_cases[] = {
    {{claim_index_machine, 0}, 1, 0u, 0, 0, 8},
    {{claim_index_machine, 0}, 0, 15u, 15, 8, 7},
    {{claim_index_machine, 0}, 0, 16u, -1, 15, 0},
    {{claim_index_machine, 0}, -1, 0u, -1, 15, 0},
    {{claim_index_machine, 0}, 3, 0u, -1, 15, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClaimIndexChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClaimIndexChange claim_index_changes[] = {
    {claim_index_machine, 35, 0x01},
    {claim_index_machine, 36, 0x01},
    {claim_index_machine, 40, 0xff},
    {claim_index_machine, 41, 0xff},
    {claim_index_machine, 42, 0xff},
    {claim_index_machine, 43, 0xff},
    {claim_index_machine, 60, 0x01},
    {claim_index_machine, 2656, 0x01},
    {claim_index_machine, 2495, 0x01},
    {claim_index_machine, 2500, 0xff},
    {claim_index_machine, 2501, 0xff},
    {claim_index_machine, 2502, 0xff},
    {claim_index_machine, 2503, 0xff},
    {claim_index_machine, 2520, 0x01},
    {claim_index_machine, 2656, 0x10},
};

// End of reference cases rttwpqwwvn.
// Reference cases, generated: set znzwjgsxxw, 3 cases. Do not edit by hand.
enum StartNameBuffer : int8_t {
    start_name_machine,
    start_name_program,
    start_name_entries,
    start_name_names,
    start_name_text,
    start_name_code
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StartNameCase {
    StartNameRef self{};
    StartNameRef query{};
    uint32_t callback{};
    uint32_t immediate{};
    uint32_t machine_active{};
    int32_t result{};
    /// Index into start_name_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr StartNameCase start_name_cases[] = {
    {{start_name_machine, 0}, {start_name_text, 12}, 0u, 0u, 0u, 1, 0, 8},
    {{start_name_machine, 0}, {start_name_text, 12}, 0u, 1u, 1u, 1, 8, 8},
    {{start_name_machine, 0}, {start_name_text, 36}, 0u, 1u, 0u, 0, 16, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StartNameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StartNameChange start_name_changes[] = {
    {start_name_machine, 35, 0x01},
    {start_name_machine, 36, 0x01},
    {start_name_machine, 40, 0xff},
    {start_name_machine, 41, 0xff},
    {start_name_machine, 42, 0xff},
    {start_name_machine, 43, 0xff},
    {start_name_machine, 60, 0x01},
    {start_name_machine, 2656, 0x01},
    {start_name_machine, 35, 0x00},
    {start_name_machine, 200, 0x01},
    {start_name_machine, 204, 0xff},
    {start_name_machine, 205, 0xff},
    {start_name_machine, 206, 0xff},
    {start_name_machine, 207, 0xff},
    {start_name_machine, 224, 0x01},
    {start_name_machine, 2656, 0x00},
};

// End of reference cases znzwjgsxxw.
// Reference cases, generated: set gqxvhzrxyk, 3 cases. Do not edit by hand.
enum StartIndexBuffer : int8_t {
    start_index_machine,
    start_index_program,
    start_index_entries,
    start_index_names,
    start_index_text,
    start_index_code
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartIndexRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StartIndexCase {
    StartIndexRef self{};
    int32_t index{};
    uint32_t callback{};
    uint32_t immediate{};
    uint32_t machine_active{};
    int32_t result{};
    /// Index into start_index_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr StartIndexCase start_index_cases[] = {
    {{start_index_machine, 0}, 1, 0u, 0u, 0u, 1, 0, 8},
    {{start_index_machine, 0}, 1, 0u, 1u, 1u, 1, 8, 8},
    {{start_index_machine, 0}, 3, 0u, 1u, 0u, 0, 16, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StartIndexChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StartIndexChange start_index_changes[] = {
    {start_index_machine, 35, 0x01},
    {start_index_machine, 36, 0x01},
    {start_index_machine, 40, 0xff},
    {start_index_machine, 41, 0xff},
    {start_index_machine, 42, 0xff},
    {start_index_machine, 43, 0xff},
    {start_index_machine, 60, 0x01},
    {start_index_machine, 2656, 0x01},
    {start_index_machine, 35, 0x00},
    {start_index_machine, 200, 0x01},
    {start_index_machine, 204, 0xff},
    {start_index_machine, 205, 0xff},
    {start_index_machine, 206, 0xff},
    {start_index_machine, 207, 0xff},
    {start_index_machine, 224, 0x01},
    {start_index_machine, 2656, 0x00},
};

// End of reference cases gqxvhzrxyk.
// Reference cases, generated: set hszvtrpqnm, 2 cases. Do not edit by hand.
enum InvokeNameBuffer : int8_t {
    invoke_name_machine,
    invoke_name_program,
    invoke_name_entries,
    invoke_name_names,
    invoke_name_text,
    invoke_name_code
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InvokeNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InvokeNameCase {
    InvokeNameRef self{};
    InvokeNameRef query{};
    uint32_t callback{};
    uint32_t immediate{};
    uint32_t count{};
    int32_t local0{};
    int32_t local1{};
    int32_t local2{};
    int32_t local3{};
    uint32_t machine_active{};
    int32_t result{};
    /// Index into invoke_name_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr InvokeNameCase invoke_name_cases[] = {
    {{invoke_name_machine, 0}, {invoke_name_text, 12}, 0u, 0u, 2u, 12, -25, 42, 91, 0u, 1, 0, 12},
    {{invoke_name_machine, 0}, {invoke_name_text, 0}, 0u, 1u, 4u, 12, -25, 42, 91, 0u, 1, 12, 9},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct InvokeNameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr InvokeNameChange invoke_name_changes[] = {
    {invoke_name_machine, 35, 0x01}, {invoke_name_machine, 36, 0x01},
    {invoke_name_machine, 40, 0x01}, {invoke_name_machine, 60, 0x01},
    {invoke_name_machine, 68, 0x0c}, {invoke_name_machine, 72, 0xe7},
    {invoke_name_machine, 73, 0xff}, {invoke_name_machine, 74, 0xff},
    {invoke_name_machine, 75, 0xff}, {invoke_name_machine, 76, 0x2a},
    {invoke_name_machine, 80, 0x5b}, {invoke_name_machine, 2656, 0x01},
    {invoke_name_machine, 40, 0x03}, {invoke_name_machine, 60, 0x01},
    {invoke_name_machine, 68, 0x0c}, {invoke_name_machine, 72, 0xe7},
    {invoke_name_machine, 73, 0xff}, {invoke_name_machine, 74, 0xff},
    {invoke_name_machine, 75, 0xff}, {invoke_name_machine, 76, 0x2a},
    {invoke_name_machine, 80, 0x5b},
};

// End of reference cases hszvtrpqnm.
// Reference cases, generated: set jqxxyktmym, 2 cases. Do not edit by hand.
enum InvokeIndexBuffer : int8_t {
    invoke_index_machine,
    invoke_index_program,
    invoke_index_entries,
    invoke_index_names,
    invoke_index_text,
    invoke_index_code
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InvokeIndexRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InvokeIndexCase {
    InvokeIndexRef self{};
    int32_t index{};
    uint32_t callback{};
    uint32_t immediate{};
    uint32_t count{};
    int32_t local0{};
    int32_t local1{};
    int32_t local2{};
    int32_t local3{};
    uint32_t machine_active{};
    int32_t result{};
    /// Index into invoke_index_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr InvokeIndexCase invoke_index_cases[] = {
    {{invoke_index_machine, 0}, 1, 0u, 0u, 2u, 12, -25, 42, 91, 0u, 1, 0, 12},
    {{invoke_index_machine, 0}, 0, 0u, 1u, 4u, 12, -25, 42, 91, 0u, 1, 12, 9},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct InvokeIndexChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr InvokeIndexChange invoke_index_changes[] = {
    {invoke_index_machine, 35, 0x01}, {invoke_index_machine, 36, 0x01},
    {invoke_index_machine, 40, 0x01}, {invoke_index_machine, 60, 0x01},
    {invoke_index_machine, 68, 0x0c}, {invoke_index_machine, 72, 0xe7},
    {invoke_index_machine, 73, 0xff}, {invoke_index_machine, 74, 0xff},
    {invoke_index_machine, 75, 0xff}, {invoke_index_machine, 76, 0x2a},
    {invoke_index_machine, 80, 0x5b}, {invoke_index_machine, 2656, 0x01},
    {invoke_index_machine, 40, 0x03}, {invoke_index_machine, 60, 0x01},
    {invoke_index_machine, 68, 0x0c}, {invoke_index_machine, 72, 0xe7},
    {invoke_index_machine, 73, 0xff}, {invoke_index_machine, 74, 0xff},
    {invoke_index_machine, 75, 0xff}, {invoke_index_machine, 76, 0x2a},
    {invoke_index_machine, 80, 0x5b},
};

// End of reference cases jqxxyktmym.
// Reference cases, generated: set grqmzjvsgq, 2 cases. Do not edit by hand.
enum QueryNameBuffer : int8_t {
    query_name_machine,
    query_name_program,
    query_name_entries,
    query_name_names,
    query_name_text,
    query_name_code,
    query_name_values
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct QueryNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct QueryNameCase {
    QueryNameRef self{};
    QueryNameRef query{};
    QueryNameRef a{};
    QueryNameRef b{};
    QueryNameRef c{};
    QueryNameRef d{};
    uint32_t machine_active{};
    int32_t values_words[4]{};
    int32_t result{};
    /// Index into query_name_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr QueryNameCase query_name_cases[] = {
    {{query_name_machine, 0},
     {query_name_text, 0},
     {query_name_values, 0},
     {-1, 0},
     {query_name_values, 8},
     {query_name_values, 12},
     0u,
     {15, 22, 81, -9},
     1,
     0,
     11},
    {{query_name_machine, 0},
     {query_name_text, 36},
     {query_name_values, 0},
     {-1, 0},
     {query_name_values, 8},
     {query_name_values, 12},
     0u,
     {15, 22, 81, -9},
     0,
     11,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct QueryNameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr QueryNameChange query_name_changes[] = {
    {query_name_machine, 36, 0x08},
    {query_name_machine, 40, 0x03},
    {query_name_machine, 60, 0x01},
    {query_name_machine, 76, 0x6b},
    {query_name_machine, 80, 0xf7},
    {query_name_machine, 81, 0xff},
    {query_name_machine, 82, 0xff},
    {query_name_machine, 83, 0xff},
    {query_name_machine, 84, 0x6b},
    {query_name_values, 0, 0x00},
    {query_name_values, 8, 0x6b},
};

// End of reference cases grqmzjvsgq.
// Reference cases, generated: set jjnhjrwnvg, 2 cases. Do not edit by hand.
enum QueryIndexBuffer : int8_t {
    query_index_machine,
    query_index_program,
    query_index_entries,
    query_index_names,
    query_index_text,
    query_index_code,
    query_index_values
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct QueryIndexRef {
    int8_t buffer{};
    int64_t offset{};
};

struct QueryIndexCase {
    QueryIndexRef self{};
    int32_t index{};
    QueryIndexRef a{};
    QueryIndexRef b{};
    QueryIndexRef c{};
    QueryIndexRef d{};
    uint32_t machine_active{};
    int32_t values_words[4]{};
    int32_t result{};
    /// Index into query_index_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr QueryIndexCase query_index_cases[] = {
    {{query_index_machine, 0},
     0,
     {query_index_values, 0},
     {-1, 0},
     {query_index_values, 8},
     {query_index_values, 12},
     0u,
     {15, 22, 81, -9},
     1,
     0,
     11},
    {{query_index_machine, 0},
     3,
     {query_index_values, 0},
     {-1, 0},
     {query_index_values, 8},
     {query_index_values, 12},
     0u,
     {15, 22, 81, -9},
     0,
     11,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct QueryIndexChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr QueryIndexChange query_index_changes[] = {
    {query_index_machine, 36, 0x08},
    {query_index_machine, 40, 0x03},
    {query_index_machine, 60, 0x01},
    {query_index_machine, 76, 0x6b},
    {query_index_machine, 80, 0xf7},
    {query_index_machine, 81, 0xff},
    {query_index_machine, 82, 0xff},
    {query_index_machine, 83, 0xff},
    {query_index_machine, 84, 0x6b},
    {query_index_values, 0, 0x00},
    {query_index_values, 8, 0x6b},
};

// End of reference cases jjnhjrwnvg.
// Reference cases, generated: set hrvznpzrqy, 2 cases. Do not edit by hand.
enum ScheduleBuffer : int8_t {
    schedule_machine,
    schedule_program,
    schedule_entries,
    schedule_names,
    schedule_text,
    schedule_code
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScheduleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScheduleCase {
    ScheduleRef self{};
    uint32_t elapsed{};
    uint32_t machine_active{};
    /// Index into schedule_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ScheduleCase schedule_cases[] = {
    {{schedule_machine, 0}, 3u, 16u, 0, 17},
    {{schedule_machine, 0}, 3u, 0u, 17, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScheduleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ScheduleChange schedule_changes[] = {
    {schedule_machine, 35, 0x00},
    {schedule_machine, 199, 0x00},
    {schedule_machine, 363, 0x00},
    {schedule_machine, 527, 0x00},
    {schedule_machine, 691, 0x00},
    {schedule_machine, 855, 0x00},
    {schedule_machine, 1019, 0x00},
    {schedule_machine, 1183, 0x00},
    {schedule_machine, 1347, 0x00},
    {schedule_machine, 1511, 0x00},
    {schedule_machine, 1675, 0x00},
    {schedule_machine, 1839, 0x00},
    {schedule_machine, 2003, 0x00},
    {schedule_machine, 2167, 0x00},
    {schedule_machine, 2331, 0x00},
    {schedule_machine, 2495, 0x00},
    {schedule_machine, 2656, 0x00},
};

// End of reference cases hrvznpzrqy.
// Reference cases, generated: set nwrpkhzvgt, 3 cases. Do not edit by hand.
enum ExecuteBuffer : int8_t {
    execute_machine,
    execute_program,
    execute_entries,
    execute_names,
    execute_text,
    execute_code,
    execute_table,
    execute_strings
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ExecuteRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ExecuteCase {
    ExecuteRef self{};
    uint32_t thread{};
    uint32_t elapsed{};
    uint32_t machine_active{};
    uint32_t code_words[28]{};
    /// Index into execute_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into execute_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ExecuteCase execute_cases[] = {
    {{execute_machine, 0},
     15u,
     0u,
     16u,
     {268570625u, 4294967283u, 268570625u, 33u,        268668928u, 268570625u, 34u,
      268673024u, 268570625u,  4u,         268677120u, 268472320u, 2u,         268476416u,
      1u,         268570625u,  75u,        268902400u, 1u,         268906496u, 0u,
      2u,         268910592u,  2u,         1u,         268914688u, 1u,         268849152u},
     0,
     9,
     0,
     6},
    {{execute_machine, 0},
     15u,
     0u,
     16u,
     {536866816u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,         0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     9,
     2,
     6,
     0},
    {{execute_machine, 0},
     15u,
     0u,
     16u,
     {268570625u, 155u, 268513280u, 268849152u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,         0u,   0u,         0u,         0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     11,
     5,
     6,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ExecuteChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ExecuteChange execute_changes[] = {
    {execute_machine, 2495, 0x00},
    {execute_machine, 2496, 0x1b},
    {execute_machine, 2500, 0x00},
    {execute_machine, 2501, 0x00},
    {execute_machine, 2502, 0x00},
    {execute_machine, 2503, 0x00},
    {execute_machine, 2528, 0x52},
    {execute_machine, 2532, 0x2f},
    {execute_machine, 2656, 0x0f},
    {execute_machine, 2495, 0x00},
    {execute_machine, 2656, 0x0f},
    {execute_machine, 2494, 0x40},
    {execute_machine, 2495, 0x02},
    {execute_machine, 2496, 0x03},
    {execute_machine, 2504, 0x04},
    {execute_machine, 2528, 0x9b},
};

enum ExecuteCalled : uint8_t {
    execute_calls_flag,
    execute_calls_sound,
    execute_calls_mission,
    execute_calls_caption,
    execute_calls_piece
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ExecuteCall {
    ExecuteCalled called{};
    uint8_t argument_count{};
    ExecuteRef arguments[4]{};
    ExecuteRef result{};
};

inline constexpr ExecuteCall execute_calls[] = {
    {execute_calls_flag, 3, {{execute_machine, 0}, {-1, 2}, {-1, 1}}, {-1, 0}},
    {execute_calls_flag, 3, {{execute_machine, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {execute_calls_sound, 3, {{execute_machine, 0}, {-1, 222}, {-1, 75}}, {-1, 47}},
    {execute_calls_mission, 4, {{execute_machine, 0}, {-1, 111}, {-1, 2}, {-2, 0}}, {-1, 82}},
    {execute_calls_caption, 3, {{execute_machine, 0}, {-1, 2}, {-1, 222}}, {-1, 0}},
    {execute_calls_piece, 2, {{execute_machine, 0}, {-1, 1}}, {-1, 99}},
};

// End of reference cases nwrpkhzvgt.
// Reference cases, generated: set hmjjnxyjvg, 3 cases. Do not edit by hand.
enum MotionBuffer : int8_t {
    motion_machine,
    motion_program,
    motion_entries,
    motion_names,
    motion_text,
    motion_code,
    motion_table,
    motion_moves
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MotionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MotionCase {
    MotionRef self{};
    uint32_t elapsed{};
    uint32_t machine_active{};
    /// Index into motion_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into motion_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MotionCase motion_cases[] = {
    {{motion_machine, 0}, 0u, 0u, 0, 0, 0, 0},
    {{motion_machine, 0}, 2u, 0u, 0, 1, 0, 4},
    {{motion_machine, 0}, 5u, 0u, 1, 4, 4, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MotionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MotionChange motion_changes[] = {
    {motion_moves, 40, 0x03},
    {motion_machine, 28, 0x00},
    {motion_moves, 0, 0x00},
    {motion_moves, 16, 0x00},
    {motion_moves, 40, 0x00},
};

enum MotionCalled : uint8_t {
    motion_calls_position,
    motion_calls_move,
    motion_calls_angle,
    motion_calls_turn
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MotionCall {
    MotionCalled called{};
    uint8_t argument_count{};
    MotionRef arguments[4]{};
    MotionRef result{};
};

inline constexpr MotionCall motion_calls[] = {
    {motion_calls_position, 3, {{motion_machine, 0}, {-1, 0}, {-1, 0}}, {-1, 11}},
    {motion_calls_move, 4, {{motion_machine, 0}, {-1, 0}, {-1, 0}, {-1, 17}}, {-1, 0}},
    {motion_calls_angle, 3, {{motion_machine, 0}, {-1, 0}, {-1, 0}}, {-1, 65530}},
    {motion_calls_turn, 4, {{motion_machine, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {motion_calls_position, 3, {{motion_machine, 0}, {-1, 0}, {-1, 0}}, {-1, 11}},
    {motion_calls_move, 4, {{motion_machine, 0}, {-1, 0}, {-1, 0}, {-1, 20}}, {-1, 0}},
    {motion_calls_angle, 3, {{motion_machine, 0}, {-1, 0}, {-1, 0}}, {-1, 65530}},
    {motion_calls_turn, 4, {{motion_machine, 0}, {-1, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
};

// End of reference cases hmjjnxyjvg.
// Reference cases, generated: set mpwjzwqzkt, 1 case. Do not edit by hand.
enum SaveMachineBuffer : int8_t {
    save_machine_machine,
    save_machine_program,
    save_machine_entries,
    save_machine_names,
    save_machine_text,
    save_machine_code,
    save_machine_table,
    save_machine_moves,
    save_machine_statics,
    save_machine_stream,
    save_machine_payload
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveMachineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveMachineCase {
    SaveMachineRef self{};
    SaveMachineRef stream_arg{};
    uint32_t machine_active{};
    uint32_t stream_size{};
    /// Index into save_machine_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into save_machine_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveMachineCase save_machine_cases[] = {
    {{save_machine_machine, 0}, {save_machine_stream, 0}, 16u, 2744u, 0, 124, 0, 9},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SaveMachineChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SaveMachineChange save_machine_changes[] = {
    {save_machine_payload, 0, 0x09},    {save_machine_payload, 1, 0x03},
    {save_machine_payload, 7, 0x01},    {save_machine_payload, 12, 0xff},
    {save_machine_payload, 13, 0xff},   {save_machine_payload, 14, 0xff},
    {save_machine_payload, 15, 0xff},   {save_machine_payload, 32, 0x01},
    {save_machine_payload, 171, 0x01},  {save_machine_payload, 176, 0xff},
    {save_machine_payload, 177, 0xff},  {save_machine_payload, 178, 0xff},
    {save_machine_payload, 179, 0xff},  {save_machine_payload, 196, 0x01},
    {save_machine_payload, 335, 0x01},  {save_machine_payload, 340, 0xff},
    {save_machine_payload, 341, 0xff},  {save_machine_payload, 342, 0xff},
    {save_machine_payload, 343, 0xff},  {save_machine_payload, 360, 0x01},
    {save_machine_payload, 499, 0x01},  {save_machine_payload, 504, 0xff},
    {save_machine_payload, 505, 0xff},  {save_machine_payload, 506, 0xff},
    {save_machine_payload, 507, 0xff},  {save_machine_payload, 524, 0x01},
    {save_machine_payload, 663, 0x01},  {save_machine_payload, 668, 0xff},
    {save_machine_payload, 669, 0xff},  {save_machine_payload, 670, 0xff},
    {save_machine_payload, 671, 0xff},  {save_machine_payload, 688, 0x01},
    {save_machine_payload, 827, 0x01},  {save_machine_payload, 832, 0xff},
    {save_machine_payload, 833, 0xff},  {save_machine_payload, 834, 0xff},
    {save_machine_payload, 835, 0xff},  {save_machine_payload, 852, 0x01},
    {save_machine_payload, 991, 0x01},  {save_machine_payload, 996, 0xff},
    {save_machine_payload, 997, 0xff},  {save_machine_payload, 998, 0xff},
    {save_machine_payload, 999, 0xff},  {save_machine_payload, 1016, 0x01},
    {save_machine_payload, 1155, 0x01}, {save_machine_payload, 1160, 0xff},
    {save_machine_payload, 1161, 0xff}, {save_machine_payload, 1162, 0xff},
    {save_machine_payload, 1163, 0xff}, {save_machine_payload, 1180, 0x01},
    {save_machine_payload, 1319, 0x01}, {save_machine_payload, 1324, 0xff},
    {save_machine_payload, 1325, 0xff}, {save_machine_payload, 1326, 0xff},
    {save_machine_payload, 1327, 0xff}, {save_machine_payload, 1344, 0x01},
    {save_machine_payload, 1483, 0x01}, {save_machine_payload, 1488, 0xff},
    {save_machine_payload, 1489, 0xff}, {save_machine_payload, 1490, 0xff},
    {save_machine_payload, 1491, 0xff}, {save_machine_payload, 1508, 0x01},
    {save_machine_payload, 1647, 0x01}, {save_machine_payload, 1652, 0xff},
    {save_machine_payload, 1653, 0xff}, {save_machine_payload, 1654, 0xff},
    {save_machine_payload, 1655, 0xff}, {save_machine_payload, 1672, 0x01},
    {save_machine_payload, 1811, 0x01}, {save_machine_payload, 1816, 0xff},
    {save_machine_payload, 1817, 0xff}, {save_machine_payload, 1818, 0xff},
    {save_machine_payload, 1819, 0xff}, {save_machine_payload, 1836, 0x01},
    {save_machine_payload, 1975, 0x01}, {save_machine_payload, 1980, 0xff},
    {save_machine_payload, 1981, 0xff}, {save_machine_payload, 1982, 0xff},
    {save_machine_payload, 1983, 0xff}, {save_machine_payload, 2000, 0x01},
    {save_machine_payload, 2139, 0x01}, {save_machine_payload, 2144, 0xff},
    {save_machine_payload, 2145, 0xff}, {save_machine_payload, 2146, 0xff},
    {save_machine_payload, 2147, 0xff}, {save_machine_payload, 2164, 0x01},
    {save_machine_payload, 2303, 0x01}, {save_machine_payload, 2308, 0xff},
    {save_machine_payload, 2309, 0xff}, {save_machine_payload, 2310, 0xff},
    {save_machine_payload, 2311, 0xff}, {save_machine_payload, 2328, 0x01},
    {save_machine_payload, 2467, 0x01}, {save_machine_payload, 2468, 0x01},
    {save_machine_payload, 2492, 0x01}, {save_machine_payload, 2500, 0x49},
    {save_machine_payload, 2628, 0x10}, {save_machine_payload, 2632, 0x7b},
    {save_machine_payload, 2636, 0x01}, {save_machine_payload, 2640, 0x02},
    {save_machine_payload, 2644, 0x03}, {save_machine_payload, 2648, 0x04},
    {save_machine_payload, 2652, 0x05}, {save_machine_payload, 2656, 0x06},
    {save_machine_payload, 2660, 0x07}, {save_machine_payload, 2664, 0x08},
    {save_machine_payload, 2668, 0x09}, {save_machine_payload, 2672, 0x0a},
    {save_machine_payload, 2676, 0x0b}, {save_machine_payload, 2680, 0x0c},
    {save_machine_payload, 2684, 0x0d}, {save_machine_payload, 2688, 0x0e},
    {save_machine_payload, 2692, 0x0f}, {save_machine_payload, 2696, 0x10},
    {save_machine_payload, 2700, 0x11}, {save_machine_payload, 2704, 0x12},
    {save_machine_payload, 2708, 0x0b}, {save_machine_payload, 2712, 0x0c},
    {save_machine_payload, 2716, 0x0d}, {save_machine_payload, 2720, 0x0e},
    {save_machine_payload, 2724, 0x0f}, {save_machine_payload, 2728, 0x10},
    {save_machine_payload, 2732, 0x01}, {save_machine_payload, 2740, 0x01},
};

enum SaveMachineCalled : uint8_t {
    save_machine_calls_visible,
    save_machine_calls_cached,
    save_machine_calls_shaded,
    save_machine_calls_position,
    save_machine_calls_angle
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveMachineCall {
    SaveMachineCalled called{};
    uint8_t argument_count{};
    SaveMachineRef arguments[3]{};
    SaveMachineRef result{};
};

inline constexpr SaveMachineCall save_machine_calls[] = {
    {save_machine_calls_visible, 2, {{save_machine_machine, 0}, {-1, 0}}, {-1, 1}},
    {save_machine_calls_cached, 2, {{save_machine_machine, 0}, {-1, 0}}, {-1, 0}},
    {save_machine_calls_shaded, 2, {{save_machine_machine, 0}, {-1, 0}}, {-1, 1}},
    {save_machine_calls_position, 3, {{save_machine_machine, 0}, {-1, 0}, {-1, 0}}, {-1, 11}},
    {save_machine_calls_angle, 3, {{save_machine_machine, 0}, {-1, 0}, {-1, 0}}, {-1, 14}},
    {save_machine_calls_position, 3, {{save_machine_machine, 0}, {-1, 0}, {-1, 1}}, {-1, 12}},
    {save_machine_calls_angle, 3, {{save_machine_machine, 0}, {-1, 0}, {-1, 1}}, {-1, 15}},
    {save_machine_calls_position, 3, {{save_machine_machine, 0}, {-1, 0}, {-1, 2}}, {-1, 13}},
    {save_machine_calls_angle, 3, {{save_machine_machine, 0}, {-1, 0}, {-1, 2}}, {-1, 16}},
};

// End of reference cases mpwjzwqzkt.
// Reference cases, generated: set xvrssrmxgx, 4 cases. Do not edit by hand.
enum LoadMachineBuffer : int8_t {
    load_machine_machine,
    load_machine_program,
    load_machine_entries,
    load_machine_names,
    load_machine_text,
    load_machine_code,
    load_machine_table,
    load_machine_moves,
    load_machine_statics,
    load_machine_stream,
    load_machine_payload,
    load_machine_scratch
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadMachineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadMachineCase {
    LoadMachineRef self{};
    LoadMachineRef stream_arg{};
    uint32_t machine_active{};
    uint32_t stream_size{};
    uint32_t payload_token{};
    int32_t result{};
    /// Index into load_machine_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_machine_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadMachineCase load_machine_cases[] = {
    {{load_machine_machine, 0}, {load_machine_stream, 0}, 0u, 2744u, 777u, 1, 0, 116, 0, 11},
    {{load_machine_machine, 0}, {load_machine_stream, 0}, 0u, 2743u, 777u, 0, 116, 0, 11, 0},
    {{load_machine_machine, 0}, {load_machine_stream, 0}, 0u, 2745u, 777u, 0, 116, 0, 11, 0},
    {{load_machine_machine, 0}, {load_machine_stream, 0}, 0u, 2744u, 778u, 0, 116, 0, 11, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadMachineChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadMachineChange load_machine_changes[] = {
    {load_machine_machine, 28, 0x01},   {load_machine_machine, 35, 0x01},
    {load_machine_machine, 40, 0xff},   {load_machine_machine, 41, 0xff},
    {load_machine_machine, 42, 0xff},   {load_machine_machine, 43, 0xff},
    {load_machine_machine, 60, 0x01},   {load_machine_machine, 199, 0x01},
    {load_machine_machine, 204, 0xff},  {load_machine_machine, 205, 0xff},
    {load_machine_machine, 206, 0xff},  {load_machine_machine, 207, 0xff},
    {load_machine_machine, 224, 0x01},  {load_machine_machine, 363, 0x01},
    {load_machine_machine, 368, 0xff},  {load_machine_machine, 369, 0xff},
    {load_machine_machine, 370, 0xff},  {load_machine_machine, 371, 0xff},
    {load_machine_machine, 388, 0x01},  {load_machine_machine, 527, 0x01},
    {load_machine_machine, 532, 0xff},  {load_machine_machine, 533, 0xff},
    {load_machine_machine, 534, 0xff},  {load_machine_machine, 535, 0xff},
    {load_machine_machine, 552, 0x01},  {load_machine_machine, 691, 0x01},
    {load_machine_machine, 696, 0xff},  {load_machine_machine, 697, 0xff},
    {load_machine_machine, 698, 0xff},  {load_machine_machine, 699, 0xff},
    {load_machine_machine, 716, 0x01},  {load_machine_machine, 855, 0x01},
    {load_machine_machine, 860, 0xff},  {load_machine_machine, 861, 0xff},
    {load_machine_machine, 862, 0xff},  {load_machine_machine, 863, 0xff},
    {load_machine_machine, 880, 0x01},  {load_machine_machine, 1019, 0x01},
    {load_machine_machine, 1024, 0xff}, {load_machine_machine, 1025, 0xff},
    {load_machine_machine, 1026, 0xff}, {load_machine_machine, 1027, 0xff},
    {load_machine_machine, 1044, 0x01}, {load_machine_machine, 1183, 0x01},
    {load_machine_machine, 1188, 0xff}, {load_machine_machine, 1189, 0xff},
    {load_machine_machine, 1190, 0xff}, {load_machine_machine, 1191, 0xff},
    {load_machine_machine, 1208, 0x01}, {load_machine_machine, 1347, 0x01},
    {load_machine_machine, 1352, 0xff}, {load_machine_machine, 1353, 0xff},
    {load_machine_machine, 1354, 0xff}, {load_machine_machine, 1355, 0xff},
    {load_machine_machine, 1372, 0x01}, {load_machine_machine, 1511, 0x01},
    {load_machine_machine, 1516, 0xff}, {load_machine_machine, 1517, 0xff},
    {load_machine_machine, 1518, 0xff}, {load_machine_machine, 1519, 0xff},
    {load_machine_machine, 1536, 0x01}, {load_machine_machine, 1675, 0x01},
    {load_machine_machine, 1680, 0xff}, {load_machine_machine, 1681, 0xff},
    {load_machine_machine, 1682, 0xff}, {load_machine_machine, 1683, 0xff},
    {load_machine_machine, 1700, 0x01}, {load_machine_machine, 1839, 0x01},
    {load_machine_machine, 1844, 0xff}, {load_machine_machine, 1845, 0xff},
    {load_machine_machine, 1846, 0xff}, {load_machine_machine, 1847, 0xff},
    {load_machine_machine, 1864, 0x01}, {load_machine_machine, 2003, 0x01},
    {load_machine_machine, 2008, 0xff}, {load_machine_machine, 2009, 0xff},
    {load_machine_machine, 2010, 0xff}, {load_machine_machine, 2011, 0xff},
    {load_machine_machine, 2028, 0x01}, {load_machine_machine, 2167, 0x01},
    {load_machine_machine, 2172, 0xff}, {load_machine_machine, 2173, 0xff},
    {load_machine_machine, 2174, 0xff}, {load_machine_machine, 2175, 0xff},
    {load_machine_machine, 2192, 0x01}, {load_machine_machine, 2331, 0x01},
    {load_machine_machine, 2336, 0xff}, {load_machine_machine, 2337, 0xff},
    {load_machine_machine, 2338, 0xff}, {load_machine_machine, 2339, 0xff},
    {load_machine_machine, 2356, 0x01}, {load_machine_machine, 2495, 0x01},
    {load_machine_machine, 2496, 0x01}, {load_machine_machine, 2520, 0x01},
    {load_machine_machine, 2528, 0x49}, {load_machine_machine, 2656, 0x10},
    {load_machine_moves, 0, 0x01},      {load_machine_moves, 4, 0x01},
    {load_machine_moves, 8, 0x02},      {load_machine_moves, 12, 0x03},
    {load_machine_moves, 16, 0x04},     {load_machine_moves, 20, 0x05},
    {load_machine_moves, 24, 0x06},     {load_machine_moves, 28, 0x07},
    {load_machine_moves, 32, 0x08},     {load_machine_moves, 36, 0x09},
    {load_machine_moves, 40, 0x0a},     {load_machine_moves, 44, 0x0b},
    {load_machine_moves, 48, 0x0c},     {load_machine_moves, 52, 0x0d},
    {load_machine_moves, 56, 0x0e},     {load_machine_moves, 60, 0x0f},
    {load_machine_moves, 64, 0x10},     {load_machine_moves, 68, 0x11},
    {load_machine_moves, 72, 0x12},     {load_machine_statics, 0, 0x7b},
};

enum LoadMachineCalled : uint8_t {
    load_machine_calls_reserve,
    load_machine_calls_visible,
    load_machine_calls_cached,
    load_machine_calls_shaded,
    load_machine_calls_position,
    load_machine_calls_angle,
    load_machine_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadMachineCall {
    LoadMachineCalled called{};
    uint8_t argument_count{};
    LoadMachineRef arguments[4]{};
    LoadMachineRef result{};
};

inline constexpr LoadMachineCall load_machine_calls[] = {
    {load_machine_calls_reserve, 2, {{-3, 0}, {-1, 108}}, {load_machine_scratch, 0}},
    {load_machine_calls_visible, 3, {{load_machine_machine, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {load_machine_calls_cached, 3, {{load_machine_machine, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {load_machine_calls_shaded, 3, {{load_machine_machine, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {load_machine_calls_position,
     4,
     {{load_machine_machine, 0}, {-1, 0}, {-1, 0}, {-1, 11}},
     {-1, 0}},
    {load_machine_calls_angle, 4, {{load_machine_machine, 0}, {-1, 0}, {-1, 0}, {-1, 14}}, {-1, 0}},
    {load_machine_calls_position,
     4,
     {{load_machine_machine, 0}, {-1, 0}, {-1, 1}, {-1, 12}},
     {-1, 0}},
    {load_machine_calls_angle, 4, {{load_machine_machine, 0}, {-1, 0}, {-1, 1}, {-1, 15}}, {-1, 0}},
    {load_machine_calls_position,
     4,
     {{load_machine_machine, 0}, {-1, 0}, {-1, 2}, {-1, 13}},
     {-1, 0}},
    {load_machine_calls_angle, 4, {{load_machine_machine, 0}, {-1, 0}, {-1, 2}, {-1, 16}}, {-1, 0}},
    {load_machine_calls_release, 1, {{load_machine_scratch, 0}}, {-1, 0}},
};

// End of reference cases xvrssrmxgx.
// Reference cases, generated: set tksvmkgwrt, 2 cases. Do not edit by hand.
enum FailedStartBuffer : int8_t {
    failed_start_machine,
    failed_start_program,
    failed_start_entries,
    failed_start_names,
    failed_start_text,
    failed_start_code,
    failed_start_receiver,
    failed_start_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FailedStartRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FailedStartCase {
    FailedStartRef self{};
    int32_t index{};
    FailedStartRef callback{};
    uint32_t immediate{};
    uint32_t count{};
    uint32_t local0{};
    uint32_t local1{};
    uint32_t local2{};
    uint32_t local3{};
    uint32_t machine_active{};
    int32_t result{};
    /// Index into failed_start_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FailedStartCase failed_start_cases[] = {
    {{failed_start_machine, 0},
     -1,
     {failed_start_receiver, 0},
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     1},
    {{failed_start_machine, 0},
     1,
     {failed_start_receiver, 0},
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     16u,
     0,
     1,
     1},
};

enum FailedStartCalled : uint8_t { failed_start_calls_notify };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FailedStartCall {
    FailedStartCalled called{};
    uint8_t argument_count{};
    FailedStartRef arguments[2]{};
    FailedStartRef result{};
};

inline constexpr FailedStartCall failed_start_calls[] = {
    {failed_start_calls_notify, 2, {{failed_start_receiver, 0}, {-1, 0}}, {-1, 0}},
    {failed_start_calls_notify, 2, {{failed_start_receiver, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases tksvmkgwrt.

constexpr const char* names[] = {"Walk", "WalkFast", "Walk"};
constexpr char queries[][12] = {"Walk", "WalkFast", "Walk", "walk", "Wal"};

// clang-format off
// Reference cases, generated: set nxmgjkpnyq, 5 cases. Do not edit by hand.
enum ScriptEventBuffer : int8_t { script_event_unit, script_event_machine, script_event_program, script_event_entries, script_event_names, script_event_text, script_event_code };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScriptEventRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ScriptEventCase {
    ScriptEventRef actor{};
    ScriptEventRef query{};
    uint32_t machine_active{};
    /// Index into script_event_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ScriptEventCase script_event_cases[] = {
    {{script_event_unit, 0}, {script_event_text, 0}, 0u, 0, 1},
    {{script_event_unit, 0}, {script_event_text, 12}, 0u, 1, 1},
    {{script_event_unit, 0}, {script_event_text, 24}, 0u, 2, 1},
    {{script_event_unit, 0}, {script_event_text, 36}, 0u, 3, 1},
    {{script_event_unit, 0}, {script_event_text, 48}, 0u, 4, 1},
};
enum ScriptEventCalled : uint8_t { script_event_calls_send };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScriptEventCall {
    ScriptEventCalled called{};
    uint8_t argument_count{};
    ScriptEventRef arguments[7]{};
    ScriptEventRef result{};
};
inline constexpr ScriptEventCall script_event_calls[] = {
    {script_event_calls_send, 7, {{script_event_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {script_event_calls_send, 7, {{script_event_unit, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {script_event_calls_send, 7, {{script_event_unit, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {script_event_calls_send, 7, {{script_event_unit, 0}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {script_event_calls_send, 7, {{script_event_unit, 0}, {-1, 4294967295}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases nxmgjkpnyq.
// clang-format on

/// Checks the complete script announcement, including absent and duplicate names.
void check_script_events() {
    struct Sent {
        uint32_t count{};
        uint32_t actor{};
        int32_t words[6]{};
    };

    for (const auto& row : script_event_cases) {
        Sent sent{};
        oa::kingdoms::sim::orders::OrderQueueHooks hooks{};
        hooks.context = &sent;
        hooks.send_script_call = [](void* context,
                                    uint32_t actor,
                                    int32_t index,
                                    int32_t count,
                                    int32_t a,
                                    int32_t b,
                                    int32_t c,
                                    int32_t d) {
            auto& out = *static_cast<Sent*>(context);
            out = {out.count + 1, actor, {index, count, a, b, c, d}};
        };
        constexpr uint32_t unit = 73;
        const auto query = static_cast<size_t>(row.query.offset) / sizeof(queries[0]);
        machine::post_script_event(
            unit + static_cast<uint32_t>(row.actor.offset), names, queries[query], hooks
        );
        OA_CHECK(sent.count == row.call_count);
        const auto& call = script_event_calls[row.first_call];
        OA_CHECK(call.called == script_event_calls_send);
        OA_CHECK(call.argument_count == std::size(sent.words) + 1);
        OA_CHECK(call.arguments[0].buffer == script_event_unit);
        OA_CHECK(sent.actor == unit + call.arguments[0].offset);
        for (size_t i = 0; i < std::size(sent.words); ++i)
            OA_CHECK(static_cast<uint32_t>(sent.words[i]) == call.arguments[i + 1].offset);
    }
}

constexpr uint32_t entries[] = {0, 1, 0};
constexpr uint32_t returns[] = {0x10065000, 0x10065000};
constexpr state::MachineLayout layout{machine::thread_count};
constexpr std::size_t core_bytes = 2632;
constexpr std::size_t live_threads_begin = 32;
constexpr std::size_t live_motion_flag = 28;
constexpr std::size_t live_axis_data = 4;

using Bytes = std::vector<uint8_t>;

/// Encodes the current state with the same layout used for a saved script.
Bytes encode_machine(const state::State& saved) {
    Bytes bytes(core_bytes + saved.statics.size() * 4 + saved.pieces.size() * 108);
    OA_CHECK(
        state::encode_layout(
            bytes,
            saved.script_identity_token,
            saved.contexts,
            saved.active_context_count,
            saved.statics,
            saved.pieces,
            layout
        ) == state::LayoutStatus::ok
    );
    return bytes;
}

/// Sets up the occupied prefix and the zero-filled free slots of a case.
state::State initial_state(uint32_t active) {
    state::State initial;
    initial.contexts.resize(16);
    initial.active_context_count = active;
    for (std::size_t i = 0; i < 16; ++i) {
        auto& thread = initial.contexts[i];
        if (i < active) {
            thread.execution_state = 0x01000000;
            thread.signal_mask = 1;
        } else {
            thread.stack_pointer = 0;
        }
    }
    return initial;
}

/// Places a live thread or active-count byte in the saved layout.
void set_thread_byte(Bytes& expected, uint32_t offset, uint8_t value) {
    expected.at(offset - live_threads_begin + state::layout::contexts_offset) = value;
}

/// Checks the entire thread bank, including stopped threads and unused locals.
void check_threads(
    const vm::Vm& instance, const auto& test, const auto& changes, std::span<int32_t> locals = {}
) {
    auto expected = encode_machine(initial_state(test.machine_active));
    for (const auto& change : std::span(changes).subspan(test.first_change, test.change_count)) {
        if (change.buffer == test.self.buffer) {
            set_thread_byte(expected, change.offset, change.value);
        } else {
            auto& word = locals[change.offset / 4];
            const auto shift = 8 * (change.offset % 4);
            word = vm::as_signed(
                (vm::as_unsigned(word) & ~(255U << shift)) | (uint32_t(change.value) << shift)
            );
        }
    }
    const auto saved = instance.export_state(0);
    OA_CHECK(saved.ok());
    if (saved.ok())
        OA_CHECK(encode_machine(*saved.state) == expected);
}

/// Looks up the requested name or uses the supplied index directly.
int32_t script_index(const auto& test) {
    if constexpr (requires { test.query; })
        return vm::find_script(
            names, queries[static_cast<std::size_t>(test.query.offset) / sizeof(queries[0])]
        );
    else
        return test.index;
}

/// Checks allocation, four-local calls, immediate execution and synchronous writeback.
void check_start(const auto& cases, const auto& changes) {
    constexpr uint32_t query_code[] = {
        0x10021002, 1, 0x10023002, 0, 0x10021001, 107, 0x10023002, 2, 0x10065000
    };
    for (const auto& test : cases) {
        vm::Program program{returns, entries};
        if constexpr (requires { test.values_words; })
            program.code = query_code;
        if constexpr (requires { test.machine_program; }) {
            if (test.machine_program.buffer < 0)
                program = {};
        }
        vm::Vm instance(program, machine::profile(30, {}));
        OA_CHECK(!instance.import_state(initial_state(test.machine_active)));
        const auto index = static_cast<uint32_t>(script_index(test));
        if constexpr (requires { test.values_words; }) {
            auto values = std::to_array(test.values_words);
            auto expected = values;
            const auto pointer = [&](const auto& ref) -> int32_t* {
                return ref.buffer < 0 ? nullptr
                                      : &values.at(static_cast<std::size_t>(ref.offset) / 4);
            };
            const auto result = instance.query(
                index, {pointer(test.a), pointer(test.b), pointer(test.c), pointer(test.d)}
            );
            OA_CHECK(result.ok() == (test.result != 0));
            check_threads(instance, test, changes, expected);
            OA_CHECK(values == expected);
        } else {
            const auto result = [&] {
                if constexpr (requires { test.count; })
                    return instance.start_parameterized(
                        index, {test.local0, test.local1, test.local2, test.local3}, test.count
                    );
                else
                    return instance.start(index);
            }();
            if constexpr (requires { test.immediate; }) {
                OA_CHECK(result.ok() == (test.result != 0));
                if (result.ok() && test.immediate != 0)
                    OA_CHECK(instance.tick(0).ok());
            } else {
                OA_CHECK((result.ok() ? static_cast<int32_t>(result.context) : -1) == test.result);
            }
            check_threads(instance, test, changes);
        }
    }
}

/// Supplies the two slots used to attach the interpreter to a Kingdoms unit.
struct ScriptUnits {
    oa::kingdoms::KingdomsUnit* units{};
    uint32_t unit_slot_count{};
};

/// Checks that a missing function and an occupied final slot each notify the caller once.
void check_failed_starts() {
    for (const auto& test : failed_start_cases) {
        vm::Vm instance(vm::Program{returns, entries}, machine::profile(30, {}));
        const auto initial = initial_state(test.machine_active);
        OA_CHECK(!instance.import_state(initial));
        oa::kingdoms::KingdomsUnit units[2]{};
        ScriptUnits world{units, 2};
        OA_CHECK(us::unit_script_attach(&world, &units[1], &instance, names, {}, vm::find_script));
        const us::ScriptArgs args{
            {vm::as_signed(test.local0),
             vm::as_signed(test.local1),
             vm::as_signed(test.local2),
             vm::as_signed(test.local3)},
            test.count
        };
        std::vector<int32_t> results;
        const auto run = test.immediate != 0 ? us::ScriptRun::immediate : us::ScriptRun::deferred;
        const auto status = us::unit_script_call_index<vm::Vm>(
            &world, &units[1], test.index, args, run, [&](int32_t value) {
                results.push_back(value);
            }
        );
        us::unit_script_detach(&world, &units[1], &instance);
        OA_CHECK((status == us::ScriptCallStatus::started) == (test.result != 0));
        OA_CHECK(results.size() == test.call_count);
        for (std::size_t i = 0; i < test.call_count; ++i) {
            const auto& call = failed_start_calls[test.first_call + i];
            OA_CHECK(call.called == failed_start_calls_notify);
            OA_CHECK(call.arguments[0].buffer == test.callback.buffer);
            OA_CHECK(results.at(i) == call.arguments[1].offset);
        }
        const auto saved = instance.export_state(0);
        OA_CHECK(saved.ok() && *saved.state == initial);
    }
}

/// Exercises a full machine and a tick with no active threads.
void check_schedule() {
    for (const auto& test : schedule_cases) {
        vm::Vm instance(vm::Program{returns, entries}, machine::profile(30, {}));
        OA_CHECK(!instance.import_state(initial_state(test.machine_active)));
        OA_CHECK(instance.tick(test.elapsed).ok());
        check_threads(instance, test, schedule_changes);
    }
}

enum class Op {
    reserve,
    flag,
    sound,
    mission,
    caption,
    piece,
    position,
    move,
    angle,
    turn,
    visible,
    cached,
    shaded
};

struct Event {
    Op op{};
    std::vector<int64_t> args{};
    int64_t result{};
};

/// Checks the order, operands and results of the operations on the host.
void check_events(
    const std::vector<Event>& seen,
    const auto& calls,
    const auto& test,
    std::initializer_list<Op> operations,
    std::size_t skip = 0
) {
    OA_CHECK(seen.size() + 2 * skip == test.call_count);
    if (seen.size() + 2 * skip != test.call_count)
        return;
    for (std::size_t i = 0; i < seen.size(); ++i) {
        const auto& call = calls[test.first_call + skip + i];
        const auto& event = seen[i];
        OA_CHECK(call.arguments[0].buffer == test.self.buffer);
        OA_CHECK(event.op == operations.begin()[call.called]);
        OA_CHECK(event.result == call.result.offset);
        OA_CHECK(event.args.size() + 1 == call.argument_count);
        for (std::size_t j = 0; j < event.args.size() && j + 1 < call.argument_count; ++j)
            OA_CHECK(event.args[j] == call.arguments[j + 1].offset);
    }
}

struct PieceHost final : vm::Host {
    mutable std::vector<Event> events{};
    state::PieceRecord piece{};

    int32_t piece_position(uint32_t p, uint32_t axis) const override {
        const auto value = piece.axes.at(axis).position;
        events.push_back({Op::position, {p, axis}, value});
        return value;
    }

    int32_t piece_angle(uint32_t p, uint32_t axis) const override {
        const auto value = piece.axes.at(axis).angle;
        events.push_back({Op::angle, {p, axis}, value});
        return vm::as_signed(value);
    }

    uint32_t piece_visible(uint32_t p) const override {
        events.push_back({Op::visible, {p}, piece.visible});
        return piece.visible;
    }

    uint32_t piece_cached(uint32_t p) const override {
        events.push_back({Op::cached, {p}, piece.cached});
        return piece.cached;
    }

    uint32_t piece_shaded(uint32_t p) const override {
        events.push_back({Op::shaded, {p}, piece.shaded});
        return piece.shaded;
    }

    void set_piece_position(uint32_t p, uint32_t axis, int32_t value) override {
        events.push_back({Op::move, {p, axis, value}});
        piece.axes.at(axis).position = value;
    }

    void set_piece_angle(uint32_t p, uint32_t axis, uint32_t value) override {
        events.push_back({Op::turn, {p, axis, value}});
        piece.axes.at(axis).angle = value;
    }

    void set_piece_visible(uint32_t p, uint32_t value) override {
        events.push_back({Op::visible, {p, value}});
        piece.visible = value;
    }

    void set_piece_cached(uint32_t p, uint32_t value) override {
        events.push_back({Op::cached, {p, value}});
        piece.cached = value;
    }

    void set_piece_shaded(uint32_t p, uint32_t value) override {
        events.push_back({Op::shaded, {p, value}});
        piece.shaded = value;
    }

    void dont_shadow(uint32_t p) override { events.push_back({Op::flag, {p, 0}}); }

    void emit_sfx(uint32_t, int32_t) override { OA_CHECK(false); }

    void explode(uint32_t, int32_t) override { OA_CHECK(false); }

    int32_t get_unit_value(int32_t, int32_t, int32_t, int32_t, int32_t) override {
        OA_CHECK(false);
        return 0;
    }

    void set_unit_value(int32_t, int32_t) override { OA_CHECK(false); }

    void attach_unit(int32_t, int32_t, int32_t) override { OA_CHECK(false); }

    void drop_unit(int32_t) override { OA_CHECK(false); }

    void ignored_piece_op(uint32_t, uint32_t, uint32_t) override { OA_CHECK(false); }

    uint32_t is_carrying_unit(uint32_t) override {
        OA_CHECK(false);
        return 0;
    }

    uint32_t carrier_unit_id() override {
        OA_CHECK(false);
        return 0;
    }

    uint32_t random_bounded(uint32_t) override {
        OA_CHECK(false);
        return 0;
    }
};

constexpr std::array<int32_t, 2> strings{111, 222};

/// Runs the extra instructions, a bad word and a timed sleep in the final thread.
void check_execution() {
    for (const auto& test : execute_cases) {
        PieceHost host;
        vm::MachineHooks hooks;
        hooks.context = &host;
        hooks.set_piece_flag = [](void* context, uint32_t piece, int32_t on) {
            static_cast<PieceHost*>(context)->events.push_back({Op::flag, {piece, on}});
        };
        hooks.play_sound = [](void* context, uint32_t sound, int32_t volume) -> int32_t {
            static_cast<PieceHost*>(context)->events.push_back(
                {Op::sound, {strings.at(sound), volume}, 47}
            );
            return 47;
        };
        hooks.mission_command = [](void* context,
                                   uint32_t command,
                                   const uint32_t* args,
                                   std::size_t count) -> int32_t {
            OA_CHECK(count == 2);
            if (count == 2) {
                OA_CHECK(vm::as_signed(args[0]) == -3);
                OA_CHECK(args[1] == 47);
            }
            static_cast<PieceHost*>(context)->events.push_back(
                {Op::mission, {strings.at(command), static_cast<int64_t>(count), 0}, 82}
            );
            return 82;
        };
        hooks.piece_and_string = [](void* context, uint32_t piece, uint32_t string) {
            static_cast<PieceHost*>(context)->events.push_back(
                {Op::caption, {piece, strings.at(string)}}
            );
        };
        hooks.piece_query = [](void* context, uint32_t piece) -> int32_t {
            static_cast<PieceHost*>(context)->events.push_back({Op::piece, {piece}, 99});
            return 99;
        };
        vm::Vm instance(vm::Program{test.code_words, entries}, host, machine::profile(30, hooks));
        OA_CHECK(!instance.import_state(initial_state(test.machine_active)));
        OA_CHECK(instance.tick_context(test.thread, test.elapsed).ok());
        check_events(
            host.events,
            execute_calls,
            test,
            {Op::flag, Op::sound, Op::mission, Op::caption, Op::piece}
        );
        check_threads(instance, test, execute_changes);
    }
}

/// Checks positions, wrapped angles and speed changes for a moving piece.
void check_motion() {
    for (const auto& test : motion_cases) {
        PieceHost host;
        auto initial = initial_state(test.machine_active);
        initial.pieces.resize(1);
        auto& axis = initial.pieces[0].axes[0];
        axis = {20, 3, 4, 2, 5, 1, 11, 65530};
        vm::Vm instance(vm::Program{returns, entries, 0, 1}, host, machine::profile(30, {}));
        OA_CHECK(!instance.import_state(initial));
        host.events.clear();
        OA_CHECK(instance.tick(test.elapsed).ok());
        check_events(
            host.events, motion_calls, test, {Op::position, Op::move, Op::angle, Op::turn}
        );
        auto expected = encode_machine(initial);
        bool active = true;
        for (const auto& change :
             std::span(motion_changes).subspan(test.first_change, test.change_count)) {
            if (change.buffer == motion_machine || change.offset == 0) {
                active = change.value != 0;
            } else {
                expected.at(core_bytes + change.offset - live_axis_data) = change.value;
            }
        }
        const auto saved = instance.export_state(0);
        OA_CHECK(saved.ok());
        if (!saved.ok())
            continue;
        const auto actual = encode_machine(*saved.state);
        constexpr auto motion_bytes = 18 * 4;
        OA_CHECK(
            std::equal(
                expected.begin() + core_bytes,
                expected.begin() + core_bytes + motion_bytes,
                actual.begin() + core_bytes
            )
        );
        const auto& after = saved.state->pieces[0].axes[0];
        OA_CHECK((after.move_speed_per_tick != 0 || after.turn_speed_per_tick != 0) == active);
    }
}

/// Reconstructs the recorded payload, with zeroes in every unwritten byte.
Bytes saved_bytes(const SaveMachineCase& test) {
    Bytes bytes(test.stream_size);
    for (const auto& change :
         std::span(save_machine_changes).subspan(test.first_change, test.change_count)) {
        OA_CHECK(change.buffer == save_machine_payload);
        bytes.at(change.offset) = change.value;
    }
    return bytes;
}

/// Saves a live thread with a callback, a static and all three piece axes.
void check_save() {
    for (const auto& test : save_machine_cases) {
        PieceHost host;
        vm::Vm instance(vm::Program{returns, entries, 1, 1}, host, machine::profile(30, {}));
        auto initial = initial_state(15);
        initial.statics = {123};
        initial.pieces.resize(1);
        auto& piece = initial.pieces[0];
        piece.visible = 1;
        piece.shaded = 1;
        piece.axes[0] = {1, 4, 7, 10, 13, 16, 11, 14};
        piece.axes[1] = {2, 5, 8, 11, 14, 17, 12, 15};
        piece.axes[2] = {3, 6, 9, 12, 15, 18, 13, 16};
        OA_CHECK(!instance.import_state(initial));
        host.events.clear();
        constexpr int32_t args[] = {73};
        OA_CHECK(instance.start(1, args, [](int32_t) { OA_CHECK(false); }).context == 15);
        const auto saved = instance.export_state(777);
        OA_CHECK(saved.ok());
        check_events(
            host.events,
            save_machine_calls,
            test,
            {Op::visible, Op::cached, Op::shaded, Op::position, Op::angle}
        );
        if (!saved.ok())
            continue;
        OA_CHECK(saved.state->active_context_count == test.machine_active);
        OA_CHECK(encode_machine(*saved.state) == saved_bytes(test));
    }
}

/// Checks length and identity rejection, discarded callbacks and the restored piece.
void check_load() {
    for (const auto& test : load_machine_cases) {
        auto input = saved_bytes(save_machine_cases[0]);
        input.resize(test.stream_size);
        for (unsigned i = 0; i < 4; ++i)
            input.at(i) = static_cast<uint8_t>(test.payload_token >> (8 * i));
        const auto callback =
            state::layout::context_word_offset(15, state::layout::ContextWord::return_callback);
        input.at(callback) = 99;
        auto decoded = initial_state(0);
        decoded.statics.resize(1);
        decoded.pieces.resize(1);
        const auto status = state::decode_layout(
            input,
            777,
            decoded.script_identity_token,
            decoded.contexts,
            decoded.active_context_count,
            decoded.statics,
            decoded.pieces,
            layout
        );
        OA_CHECK((status == state::LayoutStatus::ok) == (test.result != 0));
        if (status != state::LayoutStatus::ok) {
            OA_CHECK(test.change_count == 0 && test.call_count == 0);
            continue;
        }
        PieceHost host;
        vm::Vm instance(vm::Program{returns, entries, 1, 1}, host, machine::profile(30, {}));
        OA_CHECK(!instance.import_state(decoded));
        // The outer two calls acquire and release temporary storage.
        check_events(
            host.events,
            load_machine_calls,
            test,
            {Op::reserve, Op::visible, Op::cached, Op::shaded, Op::move, Op::turn},
            1
        );
        const auto restored = instance.export_state(777);
        OA_CHECK(restored.ok());
        if (!restored.ok())
            continue;
        const auto bytes = encode_machine(*restored.state);
        OA_CHECK(bytes == saved_bytes(save_machine_cases[0]));
        for (const auto& change :
             std::span(load_machine_changes).subspan(test.first_change, test.change_count)) {
            if (change.buffer == load_machine_machine && change.offset != live_motion_flag) {
                OA_CHECK(
                    bytes.at(change.offset - live_threads_begin + state::layout::contexts_offset) ==
                    change.value
                );
            } else if (
                change.buffer == load_machine_statics ||
                (change.buffer == load_machine_moves && change.offset != 0)
            ) {
                OA_CHECK(bytes.at(core_bytes + change.offset) == change.value);
            } else {
                host.events.clear();
                OA_CHECK(instance.tick(1).ok());
                OA_CHECK((!host.events.empty()) == (change.value != 0));
            }
        }
    }
}

} // namespace

void check_machine() {
    check_script_events();
    OA_CHECK(machine::not_implemented_routines().empty());
    const auto settings = machine::profile(30, {});
    OA_CHECK(settings.thread_count == 16);
    OA_CHECK(settings.time_scale == 30);
    OA_CHECK(settings.last_unit_value == 46);
    OA_CHECK(machine::piece_flag == 0x10009000U);
    OA_CHECK(machine::shift_left == 0x10039000U);
    OA_CHECK(machine::arithmetic_shift_right == 0x1003a000U);
    OA_CHECK(machine::signed_remainder == 0x1003b000U);
    OA_CHECK(machine::play_sound == 0x10072000U);
    OA_CHECK(machine::mission_command == 0x10073000U);
    OA_CHECK(machine::piece_string == 0x10074000U);
    OA_CHECK(machine::piece_query == 0x10075000U);
    for (const auto& test : lookup_cases)
        OA_CHECK(script_index(test) == test.result);
    check_start(claim_name_cases, claim_name_changes);
    check_start(claim_index_cases, claim_index_changes);
    check_start(start_name_cases, start_name_changes);
    check_start(start_index_cases, start_index_changes);
    check_start(invoke_name_cases, invoke_name_changes);
    check_start(invoke_index_cases, invoke_index_changes);
    check_start(query_name_cases, query_name_changes);
    check_start(query_index_cases, query_index_changes);
    check_failed_starts();
    check_schedule();
    check_execution();
    check_motion();
    check_save();
    check_load();
}
