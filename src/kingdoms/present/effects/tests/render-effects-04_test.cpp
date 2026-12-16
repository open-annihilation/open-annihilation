// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// World sprites, explosion and energy lifetimes, order previews and ring drawing.
#include "oa/kingdoms/present/effects.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/range_rings.hpp"

#include <algorithm>
#include <bit>
#include <cstdlib>
#include <cstring>
#include <new>
#include <vector>

namespace {
struct ReleaseTrace {
    const void* pointers[5]{};
    uint32_t ids[5]{};
    uint32_t released[5]{};
    size_t used{};
};

ReleaseTrace* releases{};

struct ManagerTrace {
    const void* expected{};
    uint32_t releases{};
    bool matched{};
};

ManagerTrace* manager_trace{};
} // namespace

void* operator new(std::size_t bytes) {
    if (auto* data = std::malloc(bytes ? bytes : 1))
        return data;
    throw std::bad_alloc{};
}

void operator delete(void* data) noexcept {
    if (manager_trace && data) {
        ++manager_trace->releases;
        manager_trace->matched = data == manager_trace->expected;
    }
    std::free(data);
}

void operator delete(void* data, std::size_t) noexcept {
    ::operator delete(data);
}

void* operator new[](std::size_t bytes) {
    if (auto* data = std::malloc(bytes ? bytes : 1))
        return data;
    throw std::bad_alloc{};
}

void operator delete[](void* data) noexcept {
    if (releases && data) {
        for (size_t i = 0; i < std::size(releases->pointers); ++i) {
            if (data == releases->pointers[i]) {
                releases->released[releases->used++] = releases->ids[i];
                releases->pointers[i] = nullptr;
                break;
            }
        }
    }
    std::free(data);
}

void operator delete[](void* data, std::size_t) noexcept {
    ::operator delete[](data);
}

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present::effects;
using oa::formats::gaf::Sequence;
using oa::formats::gaf::Frame;

// Reference cases, generated: set mvgvytyynq, 5 cases. Do not edit by hand.
enum AdvanceBuffer : int8_t { advance_nodes, advance_seq };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AdvanceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AdvanceCase {
    AdvanceRef nodes_first{};
    AdvanceRef nodes_last{};
    AdvanceRef nodes_second{};
    AdvanceRef nodes_prev{};
    AdvanceRef nodes_end{};
    AdvanceRef nodes_back{};
    AdvanceRef nodes_a{};
    AdvanceRef nodes_b{};
    uint16_t nodes_time{};
    uint16_t nodes_frame{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    AdvanceRef head{};
    uint32_t count{};
    bool count_written{};
    uint32_t count_after{};
    /// Index into advance_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into advance_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AdvanceCase advance_cases[] = {
    {{advance_nodes, 32},
     {advance_nodes, 64},
     {advance_nodes, 64},
     {advance_nodes, 0},
     {advance_nodes, 0},
     {advance_nodes, 32},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     2u,
     3u,
     987u,
     12u,
     5u,
     {advance_nodes, 0},
     2u,
     true,
     0u,
     0,
     3,
     0,
     2},
    {{advance_nodes, 0},
     {advance_nodes, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     2u,
     3u,
     987u,
     12u,
     5u,
     {advance_nodes, 0},
     0u,
     false,
     0,
     3,
     0,
     2,
     0},
    {{advance_nodes, 32},
     {advance_nodes, 64},
     {advance_nodes, 64},
     {advance_nodes, 0},
     {advance_nodes, 0},
     {advance_nodes, 32},
     {advance_seq, 0},
     {advance_seq, 0},
     2u,
     1u,
     2u,
     3u,
     987u,
     12u,
     5u,
     {advance_nodes, 0},
     2u,
     true,
     1u,
     3,
     6,
     2,
     1},
    {{advance_nodes, 32},
     {advance_nodes, 64},
     {advance_nodes, 64},
     {advance_nodes, 0},
     {advance_nodes, 0},
     {advance_nodes, 32},
     {-1, 0},
     {advance_seq, 0},
     0u,
     0u,
     2u,
     3u,
     987u,
     12u,
     5u,
     {advance_nodes, 0},
     2u,
     true,
     1u,
     9,
     4,
     3,
     1},
    {{advance_nodes, 32},
     {advance_nodes, 64},
     {advance_nodes, 64},
     {advance_nodes, 0},
     {advance_nodes, 0},
     {advance_nodes, 32},
     {advance_seq, 0},
     {advance_seq, 0},
     1u,
     0u,
     2u,
     3u,
     987u,
     12u,
     5u,
     {advance_nodes, 0},
     2u,
     false,
     0,
     13,
     4,
     4,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AdvanceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AdvanceChange advance_changes[] = {
    {advance_nodes, 0, 0x00},
    {advance_nodes, 4, 0x00},
    {advance_nodes, 68, 0x00},
    {advance_nodes, 4, 0x20},
    {advance_nodes, 32, 0x00},
    {advance_nodes, 54, 0x01},
    {advance_nodes, 84, 0x02},
    {advance_nodes, 93, 0x00},
    {advance_nodes, 95, 0x00},
    {advance_nodes, 0, 0x40},
    {advance_nodes, 68, 0x00},
    {advance_nodes, 84, 0x01},
    {advance_nodes, 86, 0x05},
    {advance_nodes, 52, 0x01},
    {advance_nodes, 54, 0x05},
    {advance_nodes, 84, 0x01},
    {advance_nodes, 86, 0x05},
};

enum AdvanceCalled : uint8_t { advance_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AdvanceCall {
    AdvanceCalled called{};
    uint8_t argument_count{};
    AdvanceRef arguments[1]{};
    AdvanceRef result{};
};

inline constexpr AdvanceCall advance_calls[] = {
    {advance_calls_release, 1, {{advance_nodes, 32}}, {-1, 0}},
    {advance_calls_release, 1, {{advance_nodes, 64}}, {-1, 0}},
    {advance_calls_release, 1, {{advance_nodes, 64}}, {-1, 0}},
    {advance_calls_release, 1, {{advance_nodes, 32}}, {-1, 0}},
};

// End of reference cases mvgvytyynq.
// Reference cases, generated: set ttxxtkpkgs, 4 cases. Do not edit by hand.
enum BurstBuffer : int8_t {
    burst_emitter,
    burst_nodes,
    burst_stream,
    burst_seq,
    burst_unit,
    burst_model,
    burst_defs,
    burst_side,
    burst_alternate
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BurstRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BurstCase {
    BurstRef model_ref{};
    uint32_t direction{};
    BurstRef sequence{};
    BurstRef emitter_head{};
    uint32_t emitter_live{};
    uint32_t emitter_capacity{};
    BurstRef emitter_owner{};
    int32_t emitter_radius{};
    int32_t emitter_span{};
    BurstRef nodes_first{};
    BurstRef nodes_last{};
    BurstRef nodes_next{};
    BurstRef nodes_after{};
    BurstRef nodes_more{};
    BurstRef nodes_tailnext{};
    BurstRef nodes_tailprev{};
    uint32_t stream_seed{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    int32_t unit_height{};
    BurstRef unit_definition{};
    BurstRef model_emitter{};
    BurstRef model_unit{};
    BurstRef defs_side{};
    BurstRef side_sparkle{};
    uint16_t alternate_frames{};
    uint16_t alternate_repeat{};
    uint32_t alternate_picture{};
    uint16_t alternate_duration{};
    uint16_t alternate_second{};
    BurstRef free_nodes{};
    /// Index into burst_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into burst_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BurstCase burst_cases[] = {
    {{burst_model, 0},
     1u,
     {-1, 0},
     {burst_nodes, 0},
     0u,
     0u,
     {burst_unit, 0},
     194555,
     93999,
     {burst_nodes, 0},
     {burst_nodes, 0},
     {burst_nodes, 88},
     {burst_nodes, 132},
     {burst_nodes, 176},
     {-1, 0},
     {-1, 0},
     2u,
     2u,
     3u,
     987u,
     12u,
     5u,
     792,
     {burst_defs, 0},
     {burst_emitter, 0},
     {burst_unit, 0},
     {burst_side, 0},
     {burst_alternate, 0},
     2u,
     3u,
     987u,
     17u,
     5u,
     {burst_nodes, 44},
     0,
     0,
     0,
     0},
    {{burst_model, 0},
     0u,
     {-1, 0},
     {burst_nodes, 0},
     0u,
     3u,
     {burst_unit, 0},
     194555,
     93999,
     {burst_nodes, 0},
     {burst_nodes, 0},
     {burst_nodes, 88},
     {burst_nodes, 132},
     {burst_nodes, 176},
     {-1, 0},
     {-1, 0},
     23u,
     2u,
     3u,
     987u,
     12u,
     5u,
     792,
     {burst_defs, 0},
     {burst_emitter, 0},
     {burst_unit, 0},
     {burst_side, 0},
     {burst_alternate, 0},
     2u,
     3u,
     987u,
     17u,
     5u,
     {burst_nodes, 44},
     0,
     31,
     0,
     2},
    {{burst_model, 0},
     1u,
     {-1, 0},
     {burst_nodes, 0},
     0u,
     2u,
     {burst_unit, 0},
     194555,
     93999,
     {burst_nodes, 0},
     {burst_nodes, 0},
     {burst_nodes, 88},
     {burst_nodes, 132},
     {burst_nodes, 176},
     {-1, 0},
     {-1, 0},
     3u,
     2u,
     3u,
     987u,
     12u,
     5u,
     792,
     {burst_defs, 0},
     {-1, 0},
     {burst_unit, 0},
     {burst_side, 0},
     {burst_alternate, 0},
     2u,
     3u,
     987u,
     17u,
     5u,
     {burst_nodes, 44},
     31,
     0,
     2,
     0},
    {{burst_model, 0},
     1u,
     {burst_seq, 0},
     {burst_nodes, 0},
     0u,
     2u,
     {burst_unit, 0},
     194555,
     93999,
     {burst_nodes, 0},
     {burst_nodes, 0},
     {burst_nodes, 88},
     {burst_nodes, 132},
     {burst_nodes, 176},
     {-1, 0},
     {-1, 0},
     0u,
     2u,
     3u,
     987u,
     12u,
     5u,
     792,
     {burst_defs, 0},
     {burst_emitter, 0},
     {burst_unit, 0},
     {burst_side, 0},
     {burst_alternate, 0},
     2u,
     3u,
     987u,
     17u,
     5u,
     {burst_nodes, 44},
     31,
     26,
     2,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BurstChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BurstChange burst_changes[] = {
    {burst_emitter, 12, 0x01}, {burst_nodes, 0, 0x2c},    {burst_nodes, 4, 0x2c},
    {burst_nodes, 44, 0x00},   {burst_nodes, 49, 0x11},   {burst_nodes, 51, 0x38},
    {burst_nodes, 53, 0x14},   {burst_nodes, 55, 0x38},   {burst_nodes, 56, 0x5a},
    {burst_nodes, 57, 0xed},   {burst_nodes, 58, 0xff},   {burst_nodes, 59, 0xff},
    {burst_nodes, 60, 0x2f},   {burst_nodes, 61, 0x6f},   {burst_nodes, 62, 0x01},
    {burst_nodes, 64, 0x34},   {burst_nodes, 65, 0x08},   {burst_nodes, 66, 0xfd},
    {burst_nodes, 67, 0xff},   {burst_nodes, 68, 0xb0},   {burst_nodes, 69, 0x70},
    {burst_nodes, 70, 0xfe},   {burst_nodes, 71, 0xff},   {burst_nodes, 78, 0x11},
    {burst_nodes, 80, 0x03},   {burst_nodes, 85, 0x1c},   {burst_nodes, 87, 0x38},
    {burst_stream, 20, 0x49},  {burst_stream, 21, 0xe7},  {burst_stream, 22, 0xd4},
    {burst_stream, 23, 0x63},  {burst_emitter, 12, 0x01}, {burst_nodes, 0, 0x2c},
    {burst_nodes, 4, 0x2c},    {burst_nodes, 44, 0x00},   {burst_nodes, 49, 0x11},
    {burst_nodes, 51, 0x38},   {burst_nodes, 53, 0x14},   {burst_nodes, 55, 0x38},
    {burst_nodes, 64, 0x05},   {burst_nodes, 65, 0x08},   {burst_nodes, 66, 0xfd},
    {burst_nodes, 67, 0xff},   {burst_nodes, 68, 0x9c},   {burst_nodes, 69, 0x78},
    {burst_nodes, 70, 0x02},   {burst_nodes, 72, 0x47},   {burst_nodes, 73, 0x72},
    {burst_nodes, 74, 0x01},   {burst_nodes, 78, 0x0c},   {burst_nodes, 80, 0x03},
    {burst_nodes, 85, 0x13},   {burst_nodes, 87, 0x38},   {burst_stream, 20, 0x7a},
    {burst_stream, 21, 0x8e},  {burst_stream, 22, 0x27},  {burst_stream, 23, 0x1e},
};

enum BurstCalled : uint8_t { burst_calls_thread };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BurstCall {
    BurstCalled called{};
    uint8_t argument_count{};
    BurstRef arguments[1]{};
    BurstRef result{};
};

inline constexpr BurstCall burst_calls[] = {
    {burst_calls_thread, 0, {}, {burst_stream, 0}},
    {burst_calls_thread, 0, {}, {burst_stream, 0}},
    {burst_calls_thread, 0, {}, {burst_stream, 0}},
    {burst_calls_thread, 0, {}, {burst_stream, 0}},
};

// End of reference cases ttxxtkpkgs.
// Reference cases, generated: set wgzhyyvshq, 8 cases. Do not edit by hand.
enum ChooseBuffer : int8_t { choose_table, choose_items, choose_stream };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChooseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ChooseCase {
    int32_t index{};
    ChooseRef table_name_a{};
    int32_t table_count_a{};
    ChooseRef table_array_a{};
    ChooseRef table_name_b{};
    int32_t table_count_b{};
    ChooseRef table_array_b{};
    uint32_t items_ids[4]{};
    uint32_t stream_seed{};
    ChooseRef classes{};
    ChooseRef result{};
    /// Index into choose_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into choose_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ChooseCase choose_cases[] = {
    {0,
     {-1, 0},
     1,
     {choose_items, 12},
     {-1, 0},
     4,
     {choose_items, 0},
     {72u, 93u, 251u, 89u},
     4028364353u,
     {choose_table, 0},
     {-1, 89},
     0,
     4,
     0,
     1},
    {0,
     {-1, 0},
     1,
     {choose_items, 0},
     {-1, 0},
     4,
     {choose_items, 0},
     {72u, 93u, 251u, 89u},
     4028364353u,
     {choose_table, 0},
     {-1, 72},
     4,
     4,
     1,
     1},
    {1,
     {-1, 0},
     1,
     {choose_items, 12},
     {-1, 0},
     4,
     {choose_items, 0},
     {72u, 93u, 251u, 89u},
     2708534849u,
     {choose_table, 0},
     {-1, 72},
     8,
     4,
     2,
     1},
    {1,
     {-1, 0},
     1,
     {choose_items, 12},
     {-1, 0},
     4,
     {choose_items, 0},
     {72u, 93u, 251u, 89u},
     270267969u,
     {choose_table, 0},
     {-1, 72},
     12,
     4,
     3,
     1},
    {1,
     {-1, 0},
     1,
     {choose_items, 12},
     {-1, 0},
     4,
     {choose_items, 0},
     {72u, 93u, 251u, 89u},
     1097922113u,
     {choose_table, 0},
     {-1, 93},
     16,
     4,
     4,
     1},
    {1,
     {-1, 0},
     1,
     {choose_items, 12},
     {-1, 0},
     4,
     {choose_items, 0},
     {72u, 93u, 251u, 89u},
     3782276673u,
     {choose_table, 0},
     {-1, 251},
     20,
     4,
     5,
     1},
    {1,
     {-1, 0},
     1,
     {choose_items, 12},
     {-1, 0},
     4,
     {choose_items, 0},
     {72u, 93u, 251u, 89u},
     2171663937u,
     {choose_table, 0},
     {-1, 89},
     24,
     4,
     6,
     1},
    {1,
     {-1, 0},
     1,
     {choose_items, 12},
     {-1, 0},
     4,
     {choose_items, 0},
     {72u, 93u, 251u, 89u},
     4028364353u,
     {choose_table, 0},
     {-1, 89},
     28,
     4,
     7,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ChooseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ChooseChange choose_changes[] = {
    {choose_stream, 20, 0x00}, {choose_stream, 21, 0x00}, {choose_stream, 22, 0xff},
    {choose_stream, 23, 0x7f}, {choose_stream, 20, 0x00}, {choose_stream, 21, 0x00},
    {choose_stream, 22, 0xff}, {choose_stream, 23, 0x7f}, {choose_stream, 20, 0x00},
    {choose_stream, 21, 0x00}, {choose_stream, 22, 0x00}, {choose_stream, 23, 0x00},
    {choose_stream, 20, 0x00}, {choose_stream, 21, 0x00}, {choose_stream, 22, 0xff},
    {choose_stream, 23, 0x1f}, {choose_stream, 20, 0x00}, {choose_stream, 21, 0x00},
    {choose_stream, 22, 0x00}, {choose_stream, 23, 0x20}, {choose_stream, 20, 0x00},
    {choose_stream, 21, 0x00}, {choose_stream, 22, 0x00}, {choose_stream, 23, 0x40},
    {choose_stream, 20, 0x00}, {choose_stream, 21, 0x00}, {choose_stream, 22, 0x00},
    {choose_stream, 23, 0x60}, {choose_stream, 20, 0x00}, {choose_stream, 21, 0x00},
    {choose_stream, 22, 0xff}, {choose_stream, 23, 0x7f},
};

enum ChooseCalled : uint8_t { choose_calls_thread };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ChooseCall {
    ChooseCalled called{};
    uint8_t argument_count{};
    ChooseRef arguments[1]{};
    ChooseRef result{};
};

inline constexpr ChooseCall choose_calls[] = {
    {choose_calls_thread, 0, {}, {choose_stream, 0}},
    {choose_calls_thread, 0, {}, {choose_stream, 0}},
    {choose_calls_thread, 0, {}, {choose_stream, 0}},
    {choose_calls_thread, 0, {}, {choose_stream, 0}},
    {choose_calls_thread, 0, {}, {choose_stream, 0}},
    {choose_calls_thread, 0, {}, {choose_stream, 0}},
    {choose_calls_thread, 0, {}, {choose_stream, 0}},
    {choose_calls_thread, 0, {}, {choose_stream, 0}},
};

// End of reference cases wgzhyyvshq.
// Reference cases, generated: set tzzxmkynqy, 3 cases. Do not edit by hand.
enum CirclesBuffer : int8_t {
    circles_order,
    circles_unit,
    circles_defs,
    circles_blast,
    circles_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CirclesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CirclesCase {
    uint32_t view{};
    CirclesRef order_ref{};
    CirclesRef order_owner{};
    CirclesRef unit_definition{};
    uint32_t unit_motion{};
    uint8_t unit_activity{};
    int16_t defs_cloak{};
    uint32_t defs_flags{};
    CirclesRef defs_explode{};
    uint16_t defs_reach{};
    int16_t defs_sight{};
    uint16_t blast_area{};
    uint32_t game_tick{};
    uint8_t game_sea{};
    CirclesRef world{};
    /// Index into circles_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CirclesCase circles_cases[] = {
    {471u,
     {circles_order, 0},
     {circles_unit, 0},
     {circles_defs, 0},
     0u,
     4u,
     75,
     268435456u,
     {circles_blast, 0},
     41000u,
     -17,
     87u,
     0u,
     0u,
     {circles_game, 0},
     0,
     3},
    {471u,
     {circles_order, 0},
     {circles_unit, 0},
     {circles_defs, 0},
     1u,
     4u,
     75,
     268435456u,
     {circles_blast, 0},
     41000u,
     -17,
     87u,
     61u,
     0u,
     {circles_game, 0},
     3,
     3},
    {471u,
     {circles_order, 0},
     {circles_unit, 0},
     {circles_defs, 0},
     1u,
     4u,
     75,
     268435456u,
     {circles_blast, 0},
     41000u,
     -17,
     87u,
     37u,
     0u,
     {circles_game, 0},
     6,
     3},
};

enum CirclesCalled : uint8_t { circles_calls_circle };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CirclesCall {
    CirclesCalled called{};
    uint8_t argument_count{};
    CirclesRef arguments[6]{};
    CirclesRef result{};
};

inline constexpr CirclesCall circles_calls[] = {
    {circles_calls_circle,
     6,
     {{-1, 471}, {circles_unit, 104}, {-1, 75}, {-1, 4294967295}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circles_calls_circle,
     6,
     {{-1, 471}, {circles_unit, 104}, {-1, 8}, {-1, 4294901760}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circles_calls_circle,
     6,
     {{-1, 471}, {circles_unit, 104}, {-1, 4294967279}, {-1, 4294901760}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circles_calls_circle,
     6,
     {{-1, 471}, {circles_unit, 104}, {-1, 75}, {-1, 4294967295}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circles_calls_circle,
     6,
     {{-1, 471}, {circles_unit, 104}, {-1, 8}, {-1, 4294901760}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circles_calls_circle,
     6,
     {{-1, 471}, {circles_unit, 104}, {-1, 41000}, {-1, 4294901760}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circles_calls_circle,
     6,
     {{-1, 471}, {circles_unit, 104}, {-1, 75}, {-1, 4294967295}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circles_calls_circle,
     6,
     {{-1, 471}, {circles_unit, 104}, {-1, 43}, {-1, 4294901760}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circles_calls_circle,
     6,
     {{-1, 471}, {circles_unit, 104}, {-1, 41000}, {-1, 4294901760}, {-1, 0}, {-1, 0}},
     {-1, 0}},
};

// End of reference cases tzzxmkynqy.
// Reference cases, generated: set mtjstqzhnj, 2 cases. Do not edit by hand.
enum CreateBuffer : int8_t { create_pool };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CreateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CreateCase {
    CreateRef pool_active{};
    CreateRef pool_free_head{};
    CreateRef pool_next{};
    CreateRef manager{};
    /// Index into create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CreateCase create_cases[] = {
    {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0, 1},
    {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1, 2},
};

enum CreateCalled : uint8_t { create_calls_allocate, create_calls_init };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CreateCall {
    CreateCalled called{};
    uint8_t argument_count{};
    CreateRef arguments[1]{};
    CreateRef result{};
};

inline constexpr CreateCall create_calls[] = {
    {create_calls_allocate, 1, {{-1, 11836}}, {-1, 0}},
    {create_calls_allocate, 1, {{-1, 11836}}, {create_pool, 0}},
    {create_calls_init, 1, {{create_pool, 0}}, {create_pool, 0}},
};

// End of reference cases mtjstqzhnj.
// Reference cases, generated: set jrkqyshvtz, 2 cases. Do not edit by hand.
enum DestroyBuffer : int8_t { destroy_pool };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DestroyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DestroyCase {
    DestroyRef pool_active{};
    DestroyRef pool_free_head{};
    DestroyRef pool_next{};
    DestroyRef manager{};
    /// Index into destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DestroyCase destroy_cases[] = {
    {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0, 0},
    {{-1, 0}, {-1, 0}, {-1, 0}, {destroy_pool, 0}, 0, 2},
};

enum DestroyCalled : uint8_t { destroy_calls_flush, destroy_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DestroyCall {
    DestroyCalled called{};
    uint8_t argument_count{};
    DestroyRef arguments[1]{};
    DestroyRef result{};
};

inline constexpr DestroyCall destroy_calls[] = {
    {destroy_calls_flush, 1, {{destroy_pool, 0}}, {-1, 0}},
    {destroy_calls_release, 1, {{destroy_pool, 0}}, {-1, 0}},
};

// End of reference cases jrkqyshvtz.
// Reference cases, generated: set gqyzpskrvh, 2 cases. Do not edit by hand.
enum DrawBuffer : int8_t { draw_nodes, draw_list };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DrawCase {
    DrawRef list_ref{};
    DrawRef nodes_first{};
    DrawRef nodes_last{};
    DrawRef nodes_second{};
    DrawRef nodes_prev{};
    DrawRef nodes_end{};
    DrawRef nodes_back{};
    DrawRef list_head{};
    uint32_t list_count{};
    /// Index into draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DrawCase draw_cases[] = {
    {{draw_list, 0},
     {draw_nodes, 38},
     {draw_nodes, 76},
     {draw_nodes, 76},
     {draw_nodes, 0},
     {draw_nodes, 0},
     {draw_nodes, 38},
     {draw_nodes, 0},
     2u,
     0,
     6},
    {{draw_list, 0},
     {draw_nodes, 0},
     {draw_nodes, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {draw_nodes, 0},
     0u,
     6,
     4},
};

enum DrawCalled : uint8_t {
    draw_calls_holder,
    draw_calls_acquire,
    draw_calls_leave,
    draw_calls_sprite
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawCall {
    DrawCalled called{};
    uint8_t argument_count{};
    DrawRef arguments[1]{};
    DrawRef result{};
};

inline constexpr DrawCall draw_calls[] = {
    {draw_calls_holder, 0, {}, {-1, 712}},
    {draw_calls_acquire, 1, {{-1, 712}}, {-1, 751}},
    {draw_calls_sprite, 1, {{draw_nodes, 46}}, {-1, 0}},
    {draw_calls_sprite, 1, {{draw_nodes, 84}}, {-1, 0}},
    {draw_calls_holder, 0, {}, {-1, 712}},
    {draw_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {draw_calls_holder, 0, {}, {-1, 712}},
    {draw_calls_acquire, 1, {{-1, 712}}, {-1, 751}},
    {draw_calls_holder, 0, {}, {-1, 712}},
    {draw_calls_leave, 1, {{-1, 712}}, {-1, 0}},
};

// End of reference cases gqyzpskrvh.
// Reference cases, generated: set qztymqpyxw, 8 cases. Do not edit by hand.
enum EnergyBuffer : int8_t { energy_particle, energy_seq };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EnergyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EnergyCase {
    EnergyRef particle_ref{};
    int32_t particle_y{};
    int32_t particle_step{};
    int32_t particle_limit{};
    EnergyRef particle_sequence{};
    uint16_t particle_time{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    uint8_t result{};
    /// Index into energy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr EnergyCase energy_cases[] = {
    {{energy_particle, 0}, 0, -1, 4, {energy_seq, 0}, 1u, 2u, 3u, 987u, 12u, 5u, 0u, 0, 0},
    {{energy_particle, 0}, -1, -1, -4, {energy_seq, 0}, 2u, 2u, 3u, 987u, 12u, 5u, 0u, 0, 0},
    {{energy_particle, 0}, 1, -5, 0, {energy_seq, 0}, 0u, 2u, 3u, 987u, 12u, 5u, 1u, 0, 6},
    {{energy_particle, 0}, 3, 0, 3, {energy_seq, 0}, 2u, 2u, 3u, 987u, 12u, 5u, 1u, 6, 1},
    {{energy_particle, 0}, 4, 0, 3, {energy_seq, 0}, 1u, 2u, 3u, 987u, 12u, 5u, 0u, 7, 0},
    {{energy_particle, 0}, 7, 1, 7, {energy_seq, 0}, 2u, 2u, 3u, 987u, 12u, 5u, 1u, 7, 2},
    {{energy_particle, 0}, 8, 5, 7, {energy_seq, 0}, 3u, 2u, 3u, 987u, 12u, 5u, 0u, 9, 0},
    {{energy_particle, 0},
     2147483647,
     1,
     2147483647,
     {energy_seq, 0},
     2u,
     2u,
     3u,
     987u,
     12u,
     5u,
     1u,
     9,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EnergyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EnergyChange energy_changes[] = {
    {energy_particle, 8, 0xfc},
    {energy_particle, 9, 0xff},
    {energy_particle, 10, 0xff},
    {energy_particle, 11, 0xff},
    {energy_particle, 24, 0x01},
    {energy_particle, 26, 0x05},
    {energy_particle, 26, 0x01},
    {energy_particle, 8, 0x08},
    {energy_particle, 26, 0x01},
    {energy_particle, 8, 0x00},
    {energy_particle, 9, 0x00},
    {energy_particle, 10, 0x00},
    {energy_particle, 11, 0x80},
    {energy_particle, 26, 0x01},
};

// End of reference cases qztymqpyxw.
// Reference cases, generated: set ymgtwpyght, 7 cases. Do not edit by hand.
enum ExpireBuffer : int8_t { expire_pool, expire_seq, expire_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ExpireRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ExpireCase {
    ExpireRef pool_ref{};
    ExpireRef pool_active{};
    ExpireRef pool_free_head{};
    uint32_t pool_start0{};
    int32_t pool_light0{};
    uint8_t pool_timed0{};
    ExpireRef pool_link0{};
    ExpireRef pool_seq0{};
    uint16_t pool_frame0{};
    uint32_t pool_start1{};
    int32_t pool_light1{};
    uint8_t pool_timed1{};
    ExpireRef pool_link1{};
    ExpireRef pool_seq1{};
    uint16_t pool_frame1{};
    uint32_t pool_start2{};
    int32_t pool_light2{};
    uint8_t pool_timed2{};
    ExpireRef pool_link2{};
    ExpireRef pool_seq2{};
    uint16_t pool_frame2{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    uint32_t game_tick{};
    uint8_t game_sea{};
    ExpireRef world{};
    /// Index into expire_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into expire_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ExpireCase expire_cases[] = {
    {{expire_pool, 0},
     {expire_pool, 0},
     {expire_pool, 111},
     4294967286u,
     0,
     1u,
     {expire_pool, 37},
     {-1, 0},
     0u,
     4294967279u,
     1,
     1u,
     {expire_pool, 74},
     {-1, 0},
     0u,
     4294967279u,
     2,
     1u,
     {-1, 0},
     {-1, 0},
     0u,
     2u,
     3u,
     987u,
     12u,
     5u,
     5u,
     0u,
     {expire_game, 0},
     0,
     0,
     0,
     1},
    {{expire_pool, 0},
     {expire_pool, 0},
     {expire_pool, 111},
     4294967285u,
     0,
     1u,
     {expire_pool, 37},
     {-1, 0},
     0u,
     4294967279u,
     1,
     1u,
     {expire_pool, 74},
     {-1, 0},
     0u,
     4294967278u,
     2,
     1u,
     {-1, 0},
     {-1, 0},
     0u,
     2u,
     3u,
     987u,
     12u,
     5u,
     5u,
     0u,
     {expire_game, 0},
     0,
     10,
     1,
     1},
    {{expire_pool, 0},
     {expire_pool, 0},
     {expire_pool, 111},
     4294967285u,
     0,
     1u,
     {expire_pool, 37},
     {-1, 0},
     0u,
     4294967278u,
     1,
     1u,
     {expire_pool, 74},
     {-1, 0},
     0u,
     4294967278u,
     2,
     1u,
     {-1, 0},
     {-1, 0},
     0u,
     2u,
     3u,
     987u,
     12u,
     5u,
     5u,
     0u,
     {expire_game, 0},
     10,
     11,
     2,
     1},
    {{expire_pool, 0},
     {expire_pool, 0},
     {expire_pool, 111},
     4294967286u,
     0,
     1u,
     {expire_pool, 37},
     {-1, 0},
     0u,
     4294967278u,
     1,
     1u,
     {expire_pool, 74},
     {-1, 0},
     0u,
     4294967279u,
     2,
     1u,
     {-1, 0},
     {-1, 0},
     0u,
     2u,
     3u,
     987u,
     12u,
     5u,
     5u,
     0u,
     {expire_game, 0},
     21,
     4,
     3,
     1},
    {{expire_pool, 0},
     {expire_pool, 0},
     {expire_pool, 111},
     4294967287u,
     0,
     1u,
     {expire_pool, 37},
     {-1, 0},
     0u,
     4294967280u,
     1,
     1u,
     {expire_pool, 74},
     {-1, 0},
     0u,
     4294967280u,
     2,
     1u,
     {-1, 0},
     {-1, 0},
     0u,
     2u,
     3u,
     987u,
     12u,
     5u,
     5u,
     0u,
     {expire_game, 0},
     25,
     0,
     4,
     1},
    {{expire_pool, 0},
     {expire_pool, 0},
     {-1, 0},
     0u,
     0,
     0u,
     {expire_pool, 37},
     {expire_seq, 0},
     0u,
     0u,
     0,
     0u,
     {expire_pool, 74},
     {expire_seq, 0},
     1u,
     9u,
     0,
     1u,
     {-1, 0},
     {-1, 0},
     0u,
     2u,
     3u,
     987u,
     12u,
     5u,
     8u,
     0u,
     {expire_game, 0},
     25,
     18,
     5,
     1},
    {{expire_pool, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0,
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0,
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     2u,
     3u,
     987u,
     12u,
     5u,
     0u,
     0u,
     {expire_game, 0},
     43,
     0,
     6,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ExpireChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ExpireChange expire_changes[] = {
    {expire_pool, 32, 0x00},    {expire_pool, 33, 0x6f},    {expire_pool, 70, 0x00},
    {expire_pool, 71, 0x00},    {expire_pool, 73, 0x00},    {expire_pool, 106, 0x00},
    {expire_pool, 108, 0x10},   {expire_pool, 110, 0x38},   {expire_pool, 11100, 0x25},
    {expire_pool, 11104, 0x4a}, {expire_pool, 32, 0x00},    {expire_pool, 33, 0x6f},
    {expire_pool, 69, 0x00},    {expire_pool, 70, 0x00},    {expire_pool, 106, 0x00},
    {expire_pool, 107, 0x25},   {expire_pool, 108, 0x10},   {expire_pool, 110, 0x38},
    {expire_pool, 11101, 0x00}, {expire_pool, 11103, 0x00}, {expire_pool, 11104, 0x4a},
    {expire_pool, 33, 0x4a},    {expire_pool, 69, 0x00},    {expire_pool, 70, 0x6f},
    {expire_pool, 11104, 0x25}, {expire_pool, 0, 0x01},     {expire_pool, 2, 0x05},
    {expire_pool, 33, 0x00},    {expire_pool, 34, 0x00},    {expire_pool, 36, 0x00},
    {expire_pool, 37, 0x02},    {expire_pool, 46, 0x00},    {expire_pool, 48, 0x00},
    {expire_pool, 70, 0x00},    {expire_pool, 71, 0x00},    {expire_pool, 73, 0x00},
    {expire_pool, 106, 0x00},   {expire_pool, 107, 0x25},   {expire_pool, 108, 0x10},
    {expire_pool, 110, 0x38},   {expire_pool, 11104, 0x4a}, {expire_pool, 11105, 0x10},
    {expire_pool, 11107, 0x38},
};

enum ExpireCalled : uint8_t { expire_calls_settle };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ExpireCall {
    ExpireCalled called{};
    uint8_t argument_count{};
    ExpireRef arguments[1]{};
    ExpireRef result{};
};

inline constexpr ExpireCall expire_calls[] = {
    {expire_calls_settle, 1, {{expire_pool, 0}}, {-1, 0}},
    {expire_calls_settle, 1, {{expire_pool, 0}}, {-1, 0}},
    {expire_calls_settle, 1, {{expire_pool, 0}}, {-1, 0}},
    {expire_calls_settle, 1, {{expire_pool, 0}}, {-1, 0}},
    {expire_calls_settle, 1, {{expire_pool, 0}}, {-1, 0}},
    {expire_calls_settle, 1, {{expire_pool, 0}}, {-1, 0}},
    {expire_calls_settle, 1, {{expire_pool, 0}}, {-1, 0}},
};

// End of reference cases ymgtwpyght.
// Reference cases, generated: set vszvnpxvtx, 2 cases. Do not edit by hand.
enum ForwardBuffer : int8_t {
    forward_pool,
    forward_point,
    forward_table,
    forward_items,
    forward_seq,
    forward_stream,
    forward_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ForwardRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ForwardCase {
    ForwardRef point_ref{};
    int32_t kind{};
    int32_t light{};
    ForwardRef pool_free_head{};
    ForwardRef pool_next{};
    uint8_t pool_timed{};
    uint32_t pool_sequence{};
    uint16_t pool_frame{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    ForwardRef table_name_a{};
    int32_t table_count_a{};
    ForwardRef table_array_a{};
    ForwardRef table_name_b{};
    int32_t table_count_b{};
    ForwardRef table_array_b{};
    ForwardRef items_ids{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    uint32_t stream_seed{};
    uint32_t game_tick{};
    uint8_t game_sea{};
    ForwardRef world{};
    ForwardRef classes{};
    ForwardRef manager{};
    /// Index into forward_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into forward_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ForwardCase forward_cases[] = {
    {{forward_point, 0},
     1,
     2,
     {forward_pool, 0},
     {forward_pool, 37},
     5u,
     601u,
     8u,
     -12,
     13172736,
     39103,
     {-1, 0},
     0,
     {-1, 0},
     {-1, 0},
     1,
     {forward_items, 0},
     {forward_seq, 0},
     2u,
     3u,
     987u,
     12u,
     5u,
     5u,
     815u,
     200u,
     {forward_game, 0},
     {forward_table, 0},
     {forward_pool, 0},
     0,
     26,
     0,
     2},
    {{forward_point, 0},
     1,
     -1,
     {forward_pool, 0},
     {forward_pool, 37},
     5u,
     601u,
     8u,
     -12,
     -65536,
     39103,
     {-1, 0},
     0,
     {-1, 0},
     {-1, 0},
     1,
     {forward_items, 0},
     {forward_seq, 0},
     2u,
     3u,
     987u,
     12u,
     5u,
     5u,
     815u,
     200u,
     {forward_game, 0},
     {forward_table, 0},
     {forward_pool, 0},
     26,
     24,
     2,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ForwardChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ForwardChange forward_changes[] = {
    {forward_pool, 0, 0x00},     {forward_pool, 2, 0x0c},     {forward_pool, 4, 0x03},
    {forward_pool, 8, 0x00},     {forward_pool, 9, 0x42},     {forward_pool, 11, 0x38},
    {forward_pool, 12, 0xf4},    {forward_pool, 13, 0xff},    {forward_pool, 14, 0xff},
    {forward_pool, 15, 0xff},    {forward_pool, 18, 0xc9},    {forward_pool, 20, 0xbf},
    {forward_pool, 21, 0x98},    {forward_pool, 24, 0x2f},    {forward_pool, 25, 0x03},
    {forward_pool, 28, 0x02},    {forward_pool, 32, 0x01},    {forward_pool, 33, 0x00},
    {forward_pool, 34, 0x00},    {forward_pool, 36, 0x00},    {forward_pool, 11101, 0x10},
    {forward_pool, 11103, 0x38}, {forward_pool, 11104, 0x25}, {forward_stream, 20, 0xb4},
    {forward_stream, 21, 0xf2},  {forward_stream, 22, 0x36},  {forward_pool, 0, 0x00},
    {forward_pool, 2, 0x0c},     {forward_pool, 4, 0x03},     {forward_pool, 8, 0x00},
    {forward_pool, 9, 0x42},     {forward_pool, 11, 0x38},    {forward_pool, 12, 0xf4},
    {forward_pool, 13, 0xff},    {forward_pool, 14, 0xff},    {forward_pool, 15, 0xff},
    {forward_pool, 18, 0xff},    {forward_pool, 19, 0xff},    {forward_pool, 20, 0xbf},
    {forward_pool, 21, 0x98},    {forward_pool, 32, 0x00},    {forward_pool, 33, 0x00},
    {forward_pool, 34, 0x00},    {forward_pool, 36, 0x00},    {forward_pool, 11101, 0x10},
    {forward_pool, 11103, 0x38}, {forward_pool, 11104, 0x25}, {forward_stream, 20, 0xb4},
    {forward_stream, 21, 0xf2},  {forward_stream, 22, 0x36},
};

enum ForwardCalled : uint8_t { forward_calls_thread, forward_calls_smoke };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ForwardCall {
    ForwardCalled called{};
    uint8_t argument_count{};
    ForwardRef arguments[4]{};
    ForwardRef result{};
};

inline constexpr ForwardCall forward_calls[] = {
    {forward_calls_thread, 0, {}, {forward_stream, 0}},
    {forward_calls_smoke, 4, {{forward_point, 0}, {-1, 7}, {-1, 15}, {-1, 9}}, {-1, 0}},
    {forward_calls_thread, 0, {}, {forward_stream, 0}},
};

// End of reference cases vszvnpxvtx.
// Reference cases, generated: set nkpgmjyyhq, 8 cases. Do not edit by hand.
enum HeadingsBuffer : int8_t {
    headings_emitter,
    headings_nodes,
    headings_stream,
    headings_seq,
    headings_unit,
    headings_model,
    headings_defs,
    headings_side,
    headings_alternate
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HeadingsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HeadingsCase {
    HeadingsRef emitter_ref{};
    uint32_t amount{};
    HeadingsRef sequence{};
    uint32_t direction{};
    HeadingsRef emitter_head{};
    uint32_t emitter_live{};
    uint32_t emitter_capacity{};
    HeadingsRef emitter_owner{};
    int32_t emitter_radius{};
    int32_t emitter_span{};
    HeadingsRef nodes_first{};
    HeadingsRef nodes_last{};
    HeadingsRef nodes_next{};
    HeadingsRef nodes_after{};
    HeadingsRef nodes_more{};
    HeadingsRef nodes_tailnext{};
    HeadingsRef nodes_tailprev{};
    uint32_t stream_seed{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    int32_t unit_height{};
    HeadingsRef unit_definition{};
    HeadingsRef model_emitter{};
    HeadingsRef model_unit{};
    HeadingsRef defs_side{};
    HeadingsRef side_sparkle{};
    uint16_t alternate_frames{};
    uint16_t alternate_repeat{};
    uint32_t alternate_picture{};
    uint16_t alternate_duration{};
    uint16_t alternate_second{};
    HeadingsRef free_nodes{};
    /// Index into headings_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into headings_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HeadingsCase headings_cases[] = {
    {{headings_emitter, 0},
     4u,
     {headings_seq, 0},
     1u,
     {headings_nodes, 0},
     0u,
     3u,
     {headings_unit, 0},
     194555,
     93999,
     {headings_nodes, 0},
     {headings_nodes, 0},
     {headings_nodes, 88},
     {headings_nodes, 132},
     {headings_nodes, 176},
     {-1, 0},
     {-1, 0},
     1u,
     2u,
     3u,
     987u,
     12u,
     5u,
     792,
     {headings_defs, 0},
     {headings_emitter, 0},
     {headings_unit, 0},
     {headings_side, 0},
     {headings_alternate, 0},
     2u,
     3u,
     987u,
     17u,
     5u,
     {headings_nodes, 44},
     0,
     70,
     0,
     6},
    {{headings_emitter, 0},
     1u,
     {headings_seq, 0},
     1u,
     {headings_nodes, 0},
     0u,
     0u,
     {headings_unit, 0},
     194555,
     93999,
     {headings_nodes, 0},
     {headings_nodes, 0},
     {headings_nodes, 88},
     {headings_nodes, 132},
     {headings_nodes, 176},
     {-1, 0},
     {-1, 0},
     2u,
     2u,
     3u,
     987u,
     12u,
     5u,
     792,
     {headings_defs, 0},
     {headings_emitter, 0},
     {headings_unit, 0},
     {headings_side, 0},
     {headings_alternate, 0},
     2u,
     3u,
     987u,
     17u,
     5u,
     {headings_nodes, 44},
     70,
     0,
     6,
     0},
    {{headings_emitter, 0},
     1u,
     {headings_seq, 0},
     0u,
     {headings_nodes, 0},
     0u,
     3u,
     {headings_unit, 0},
     194555,
     93999,
     {headings_nodes, 0},
     {headings_nodes, 0},
     {headings_nodes, 88},
     {headings_nodes, 132},
     {headings_nodes, 176},
     {-1, 0},
     {-1, 0},
     23u,
     2u,
     3u,
     987u,
     12u,
     5u,
     792,
     {headings_defs, 0},
     {headings_emitter, 0},
     {headings_unit, 0},
     {headings_side, 0},
     {headings_alternate, 0},
     2u,
     3u,
     987u,
     17u,
     5u,
     {headings_nodes, 44},
     70,
     31,
     6,
     2},
    {{headings_emitter, 0},
     2u,
     {headings_seq, 0},
     2u,
     {headings_nodes, 0},
     0u,
     3u,
     {headings_unit, 0},
     194555,
     93999,
     {headings_nodes, 0},
     {headings_nodes, 0},
     {headings_nodes, 88},
     {headings_nodes, 132},
     {headings_nodes, 176},
     {-1, 0},
     {-1, 0},
     601u,
     2u,
     3u,
     987u,
     12u,
     5u,
     792,
     {headings_defs, 0},
     {headings_emitter, 0},
     {headings_unit, 0},
     {headings_side, 0},
     {headings_alternate, 0},
     2u,
     3u,
     987u,
     17u,
     5u,
     {headings_nodes, 44},
     101,
     51,
     8,
     4},
    {{headings_emitter, 0},
     0u,
     {headings_seq, 0},
     0u,
     {headings_nodes, 0},
     0u,
     2u,
     {headings_unit, 0},
     194555,
     93999,
     {headings_nodes, 0},
     {headings_nodes, 0},
     {headings_nodes, 88},
     {headings_nodes, 132},
     {headings_nodes, 176},
     {-1, 0},
     {-1, 0},
     45u,
     2u,
     3u,
     987u,
     12u,
     5u,
     792,
     {headings_defs, 0},
     {headings_emitter, 0},
     {headings_unit, 0},
     {headings_side, 0},
     {headings_alternate, 0},
     2u,
     3u,
     987u,
     17u,
     5u,
     {headings_nodes, 44},
     152,
     0,
     12,
     0},
    {{headings_emitter, 0},
     1u,
     {headings_seq, 0},
     1u,
     {headings_nodes, 0},
     0u,
     2u,
     {headings_unit, 0},
     194555,
     93999,
     {headings_nodes, 0},
     {headings_nodes, 0},
     {headings_nodes, 88},
     {headings_nodes, 132},
     {headings_nodes, 176},
     {-1, 0},
     {-1, 0},
     0u,
     2u,
     3u,
     987u,
     12u,
     5u,
     792,
     {headings_defs, 0},
     {headings_emitter, 0},
     {headings_unit, 0},
     {headings_side, 0},
     {headings_alternate, 0},
     2u,
     3u,
     987u,
     17u,
     5u,
     {headings_nodes, 44},
     152,
     26,
     12,
     2},
    {{headings_emitter, 0},
     4u,
     {headings_seq, 0},
     1u,
     {headings_nodes, 0},
     1u,
     1u,
     {headings_unit, 0},
     194555,
     93999,
     {headings_nodes, 176},
     {headings_nodes, 176},
     {headings_nodes, 88},
     {headings_nodes, 132},
     {-1, 0},
     {headings_nodes, 0},
     {headings_nodes, 0},
     1u,
     2u,
     3u,
     987u,
     12u,
     5u,
     792,
     {headings_defs, 0},
     {headings_emitter, 0},
     {headings_unit, 0},
     {headings_side, 0},
     {headings_alternate, 0},
     2u,
     3u,
     987u,
     17u,
     5u,
     {headings_nodes, 44},
     178,
     0,
     14,
     0},
    {{headings_emitter, 0},
     4u,
     {headings_seq, 0},
     1u,
     {headings_nodes, 0},
     1u,
     2u,
     {headings_unit, 0},
     194555,
     93999,
     {headings_nodes, 176},
     {headings_nodes, 176},
     {headings_nodes, 88},
     {headings_nodes, 132},
     {-1, 0},
     {headings_nodes, 0},
     {headings_nodes, 0},
     1u,
     2u,
     3u,
     987u,
     12u,
     5u,
     792,
     {headings_defs, 0},
     {headings_emitter, 0},
     {headings_unit, 0},
     {headings_side, 0},
     {headings_alternate, 0},
     2u,
     3u,
     987u,
     17u,
     5u,
     {headings_nodes, 44},
     178,
     27,
     14,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HeadingsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HeadingsChange headings_changes[] = {
    {headings_emitter, 12, 0x03}, {headings_nodes, 0, 0x2c},    {headings_nodes, 4, 0x84},
    {headings_nodes, 49, 0x11},   {headings_nodes, 51, 0x38},   {headings_nodes, 53, 0x14},
    {headings_nodes, 55, 0x38},   {headings_nodes, 64, 0x05},   {headings_nodes, 65, 0x08},
    {headings_nodes, 66, 0xfd},   {headings_nodes, 67, 0xff},   {headings_nodes, 68, 0x8c},
    {headings_nodes, 69, 0x20},   {headings_nodes, 70, 0x01},   {headings_nodes, 72, 0x47},
    {headings_nodes, 73, 0x72},   {headings_nodes, 74, 0x01},   {headings_nodes, 78, 0x0c},
    {headings_nodes, 80, 0x03},   {headings_nodes, 85, 0x13},   {headings_nodes, 87, 0x38},
    {headings_nodes, 92, 0x2c},   {headings_nodes, 93, 0x11},   {headings_nodes, 95, 0x38},
    {headings_nodes, 97, 0x14},   {headings_nodes, 99, 0x38},   {headings_nodes, 100, 0x9c},
    {headings_nodes, 101, 0x37},  {headings_nodes, 102, 0xfd},  {headings_nodes, 103, 0xff},
    {headings_nodes, 108, 0x3b},  {headings_nodes, 109, 0xf7},  {headings_nodes, 110, 0xfe},
    {headings_nodes, 111, 0xff},  {headings_nodes, 112, 0x10},  {headings_nodes, 113, 0x9e},
    {headings_nodes, 114, 0x01},  {headings_nodes, 116, 0x47},  {headings_nodes, 117, 0x72},
    {headings_nodes, 118, 0x01},  {headings_nodes, 122, 0x0c},  {headings_nodes, 124, 0x03},
    {headings_nodes, 129, 0x13},  {headings_nodes, 131, 0x38},  {headings_nodes, 132, 0x00},
    {headings_nodes, 136, 0x58},  {headings_nodes, 137, 0x11},  {headings_nodes, 139, 0x38},
    {headings_nodes, 141, 0x14},  {headings_nodes, 143, 0x38},  {headings_nodes, 144, 0xae},
    {headings_nodes, 145, 0x7e},  {headings_nodes, 146, 0x01},  {headings_nodes, 152, 0xa2},
    {headings_nodes, 153, 0x90},  {headings_nodes, 154, 0x02},  {headings_nodes, 156, 0xb0},
    {headings_nodes, 157, 0xf5},  {headings_nodes, 158, 0x02},  {headings_nodes, 160, 0x47},
    {headings_nodes, 161, 0x72},  {headings_nodes, 162, 0x01},  {headings_nodes, 166, 0x0c},
    {headings_nodes, 168, 0x03},  {headings_nodes, 173, 0x13},  {headings_nodes, 175, 0x38},
    {headings_stream, 20, 0x37},  {headings_stream, 21, 0x10},  {headings_stream, 22, 0x6c},
    {headings_stream, 23, 0x3d},  {headings_emitter, 12, 0x01}, {headings_nodes, 0, 0x2c},
    {headings_nodes, 4, 0x2c},    {headings_nodes, 44, 0x00},   {headings_nodes, 49, 0x11},
    {headings_nodes, 51, 0x38},   {headings_nodes, 53, 0x14},   {headings_nodes, 55, 0x38},
    {headings_nodes, 56, 0x5a},   {headings_nodes, 57, 0xed},   {headings_nodes, 58, 0xff},
    {headings_nodes, 59, 0xff},   {headings_nodes, 60, 0x2f},   {headings_nodes, 61, 0x6f},
    {headings_nodes, 62, 0x01},   {headings_nodes, 64, 0x34},   {headings_nodes, 65, 0x08},
    {headings_nodes, 66, 0xfd},   {headings_nodes, 67, 0xff},   {headings_nodes, 68, 0xb0},
    {headings_nodes, 69, 0x70},   {headings_nodes, 70, 0xfe},   {headings_nodes, 71, 0xff},
    {headings_nodes, 78, 0x0c},   {headings_nodes, 80, 0x03},   {headings_nodes, 85, 0x13},
    {headings_nodes, 87, 0x38},   {headings_stream, 20, 0x49},  {headings_stream, 21, 0xe7},
    {headings_stream, 22, 0xd4},  {headings_stream, 23, 0x63},  {headings_emitter, 12, 0x02},
    {headings_nodes, 0, 0x2c},    {headings_nodes, 4, 0x58},    {headings_nodes, 49, 0x11},
    {headings_nodes, 51, 0x38},   {headings_nodes, 53, 0x14},   {headings_nodes, 55, 0x38},
    {headings_nodes, 56, 0xca},   {headings_nodes, 57, 0xe5},   {headings_nodes, 58, 0xfe},
    {headings_nodes, 59, 0xff},   {headings_nodes, 64, 0x62},   {headings_nodes, 65, 0x3e},
    {headings_nodes, 66, 0xfd},   {headings_nodes, 67, 0xff},   {headings_nodes, 68, 0xdc},
    {headings_nodes, 69, 0xbe},   {headings_nodes, 70, 0x02},   {headings_nodes, 72, 0x47},
    {headings_nodes, 73, 0x72},   {headings_nodes, 74, 0x01},   {headings_nodes, 78, 0x0c},
    {headings_nodes, 80, 0x03},   {headings_nodes, 85, 0x13},   {headings_nodes, 87, 0x38},
    {headings_nodes, 88, 0x00},   {headings_nodes, 92, 0x2c},   {headings_nodes, 93, 0x11},
    {headings_nodes, 95, 0x38},   {headings_nodes, 97, 0x14},   {headings_nodes, 99, 0x38},
    {headings_nodes, 100, 0x14},  {headings_nodes, 101, 0x26},  {headings_nodes, 102, 0xfd},
    {headings_nodes, 103, 0xff},  {headings_nodes, 108, 0xb4},  {headings_nodes, 109, 0xd3},
    {headings_nodes, 112, 0xa0},  {headings_nodes, 113, 0xd7},  {headings_nodes, 114, 0x02},
    {headings_nodes, 116, 0x47},  {headings_nodes, 117, 0x72},  {headings_nodes, 118, 0x01},
    {headings_nodes, 122, 0x0c},  {headings_nodes, 124, 0x03},  {headings_nodes, 129, 0x13},
    {headings_nodes, 131, 0x38},  {headings_stream, 20, 0xed},  {headings_stream, 21, 0xae},
    {headings_stream, 22, 0xe8},  {headings_stream, 23, 0x35},  {headings_emitter, 12, 0x01},
    {headings_nodes, 0, 0x2c},    {headings_nodes, 4, 0x2c},    {headings_nodes, 44, 0x00},
    {headings_nodes, 49, 0x11},   {headings_nodes, 51, 0x38},   {headings_nodes, 53, 0x14},
    {headings_nodes, 55, 0x38},   {headings_nodes, 64, 0x05},   {headings_nodes, 65, 0x08},
    {headings_nodes, 66, 0xfd},   {headings_nodes, 67, 0xff},   {headings_nodes, 68, 0x9c},
    {headings_nodes, 69, 0x78},   {headings_nodes, 70, 0x02},   {headings_nodes, 72, 0x47},
    {headings_nodes, 73, 0x72},   {headings_nodes, 74, 0x01},   {headings_nodes, 78, 0x0c},
    {headings_nodes, 80, 0x03},   {headings_nodes, 85, 0x13},   {headings_nodes, 87, 0x38},
    {headings_stream, 20, 0x7a},  {headings_stream, 21, 0x8e},  {headings_stream, 22, 0x27},
    {headings_stream, 23, 0x1e},  {headings_emitter, 12, 0x02}, {headings_nodes, 4, 0x2c},
    {headings_nodes, 44, 0x00},   {headings_nodes, 48, 0xb0},   {headings_nodes, 49, 0x11},
    {headings_nodes, 51, 0x38},   {headings_nodes, 53, 0x14},   {headings_nodes, 55, 0x38},
    {headings_nodes, 64, 0x05},   {headings_nodes, 65, 0x08},   {headings_nodes, 66, 0xfd},
    {headings_nodes, 67, 0xff},   {headings_nodes, 68, 0x8c},   {headings_nodes, 69, 0x20},
    {headings_nodes, 70, 0x01},   {headings_nodes, 72, 0x47},   {headings_nodes, 73, 0x72},
    {headings_nodes, 74, 0x01},   {headings_nodes, 78, 0x0c},   {headings_nodes, 80, 0x03},
    {headings_nodes, 85, 0x13},   {headings_nodes, 87, 0x38},   {headings_nodes, 176, 0x2c},
    {headings_stream, 20, 0x83},  {headings_stream, 21, 0xf6},  {headings_stream, 22, 0x23},
    {headings_stream, 23, 0xc8},
};

enum HeadingsCalled : uint8_t { headings_calls_thread };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HeadingsCall {
    HeadingsCalled called{};
    uint8_t argument_count{};
    HeadingsRef arguments[1]{};
    HeadingsRef result{};
};

inline constexpr HeadingsCall headings_calls[] = {
    {headings_calls_thread, 0, {}, {headings_stream, 0}},
    {headings_calls_thread, 0, {}, {headings_stream, 0}},
    {headings_calls_thread, 0, {}, {headings_stream, 0}},
    {headings_calls_thread, 0, {}, {headings_stream, 0}},
    {headings_calls_thread, 0, {}, {headings_stream, 0}},
    {headings_calls_thread, 0, {}, {headings_stream, 0}},
    {headings_calls_thread, 0, {}, {headings_stream, 0}},
    {headings_calls_thread, 0, {}, {headings_stream, 0}},
    {headings_calls_thread, 0, {}, {headings_stream, 0}},
    {headings_calls_thread, 0, {}, {headings_stream, 0}},
    {headings_calls_thread, 0, {}, {headings_stream, 0}},
    {headings_calls_thread, 0, {}, {headings_stream, 0}},
    {headings_calls_thread, 0, {}, {headings_stream, 0}},
    {headings_calls_thread, 0, {}, {headings_stream, 0}},
    {headings_calls_thread, 0, {}, {headings_stream, 0}},
    {headings_calls_thread, 0, {}, {headings_stream, 0}},
};

// End of reference cases nkpgmjyyhq.
// Reference cases, generated: set vqnkhgkywg, 2 cases. Do not edit by hand.
enum LeaveBuffer : int8_t { leave_nodes, leave_seq };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LeaveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LeaveCase {
    LeaveRef nodes_first{};
    LeaveRef nodes_last{};
    LeaveRef nodes_second{};
    LeaveRef nodes_prev{};
    LeaveRef nodes_end{};
    LeaveRef nodes_back{};
    LeaveRef nodes_a{};
    LeaveRef nodes_b{};
    uint16_t nodes_time{};
    uint16_t nodes_frame{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    LeaveRef head{};
    uint32_t count{};
    bool count_written{};
    uint32_t count_after{};
    /// Index into leave_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into leave_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LeaveCase leave_cases[] = {
    {{leave_nodes, 32},
     {leave_nodes, 64},
     {leave_nodes, 64},
     {leave_nodes, 0},
     {leave_nodes, 0},
     {leave_nodes, 32},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     2u,
     3u,
     987u,
     12u,
     5u,
     {leave_nodes, 0},
     2u,
     true,
     0u,
     0,
     3,
     0,
     2},
    {{leave_nodes, 0},
     {leave_nodes, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     2u,
     3u,
     987u,
     12u,
     5u,
     {leave_nodes, 0},
     0u,
     false,
     0,
     3,
     0,
     2,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LeaveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LeaveChange leave_changes[] = {
    {leave_nodes, 0, 0x00},
    {leave_nodes, 4, 0x00},
    {leave_nodes, 68, 0x00},
};

enum LeaveCalled : uint8_t { leave_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LeaveCall {
    LeaveCalled called{};
    uint8_t argument_count{};
    LeaveRef arguments[1]{};
    LeaveRef result{};
};

inline constexpr LeaveCall leave_calls[] = {
    {leave_calls_release, 1, {{leave_nodes, 32}}, {-1, 0}},
    {leave_calls_release, 1, {{leave_nodes, 64}}, {-1, 0}},
};

// End of reference cases vqnkhgkywg.
// Reference cases, generated: set smvmrqhrhx, 2 cases. Do not edit by hand.
enum LoadingBuffer : int8_t { loading_nodes, loading_seq };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadingCase {
    LoadingRef nodes_first{};
    LoadingRef nodes_last{};
    LoadingRef nodes_second{};
    LoadingRef nodes_prev{};
    LoadingRef nodes_end{};
    LoadingRef nodes_back{};
    LoadingRef nodes_a{};
    LoadingRef nodes_b{};
    uint16_t nodes_time{};
    uint16_t nodes_frame{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    LoadingRef head{};
    uint32_t count{};
    bool count_written{};
    uint32_t count_after{};
    /// Index into loading_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into loading_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadingCase loading_cases[] = {
    {{loading_nodes, 32},
     {loading_nodes, 64},
     {loading_nodes, 64},
     {loading_nodes, 0},
     {loading_nodes, 0},
     {loading_nodes, 32},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     2u,
     3u,
     987u,
     12u,
     5u,
     {loading_nodes, 0},
     2u,
     true,
     0u,
     0,
     3,
     0,
     2},
    {{loading_nodes, 0},
     {loading_nodes, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     2u,
     3u,
     987u,
     12u,
     5u,
     {loading_nodes, 0},
     0u,
     false,
     0,
     3,
     0,
     2,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadingChange loading_changes[] = {
    {loading_nodes, 0, 0x00},
    {loading_nodes, 4, 0x00},
    {loading_nodes, 68, 0x00},
};

enum LoadingCalled : uint8_t { loading_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadingCall {
    LoadingCalled called{};
    uint8_t argument_count{};
    LoadingRef arguments[1]{};
    LoadingRef result{};
};

inline constexpr LoadingCall loading_calls[] = {
    {loading_calls_release, 1, {{loading_nodes, 32}}, {-1, 0}},
    {loading_calls_release, 1, {{loading_nodes, 64}}, {-1, 0}},
};

// End of reference cases smvmrqhrhx.
// Reference cases, generated: set tphvmtxgwj, 8 cases. Do not edit by hand.
enum PiecesBuffer : int8_t {
    pieces_orders,
    pieces_kinds,
    pieces_unit,
    pieces_defs,
    pieces_game,
    pieces_prefs,
    pieces_frame
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PiecesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PiecesCase {
    PiecesRef unit_ref{};
    uint32_t mask{};
    PiecesRef frame_ref{};
    uint32_t style{};
    int32_t extra{};
    PiecesRef orders_next{};
    uint8_t orders_kind{};
    uint8_t orders_other{};
    int32_t orders_a{};
    int32_t orders_b{};
    int32_t orders_type{};
    uint32_t orders_target{};
    int32_t orders_x{};
    uint32_t kinds_bits{};
    uint32_t kinds_other{};
    PiecesRef unit_orders{};
    PiecesRef unit_definition{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint32_t game_toggle{};
    PiecesRef game_rows{};
    PiecesRef prefs_flags{};
    uint8_t prefs_left{};
    uint8_t prefs_right{};
    int32_t frame_x{};
    int32_t frame_z{};
    PiecesRef world{};
    PiecesRef settings{};
    PiecesRef scripts{};
    /// Index into pieces_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PiecesCase pieces_cases[] = {
    {{pieces_unit, 0},
     63u,
     {pieces_frame, 0},
     32u,
     0,
     {pieces_orders, 114},
     1u,
     2u,
     20,
     50,
     0,
     0u,
     0,
     63u,
     31u,
     {pieces_orders, 0},
     {pieces_defs, 0},
     42,
     -5,
     97,
     0u,
     {-1, 0},
     {pieces_prefs, 8},
     0u,
     0u,
     0,
     0,
     {pieces_game, 0},
     {pieces_prefs, 0},
     {pieces_kinds, 0},
     0,
     21},
    {{pieces_unit, 0},
     10u,
     {pieces_frame, 0},
     32u,
     0,
     {pieces_orders, 114},
     1u,
     2u,
     20,
     50,
     0,
     0u,
     0,
     63u,
     63u,
     {pieces_orders, 0},
     {pieces_defs, 0},
     42,
     -5,
     97,
     0u,
     {-1, 0},
     {pieces_prefs, 8},
     0u,
     0u,
     0,
     0,
     {pieces_game, 0},
     {pieces_prefs, 0},
     {pieces_kinds, 0},
     21,
     16},
    {{pieces_unit, 0},
     16u,
     {pieces_frame, 0},
     32u,
     1,
     {pieces_orders, 114},
     1u,
     2u,
     20,
     50,
     0,
     0u,
     0,
     0u,
     16u,
     {pieces_orders, 0},
     {pieces_defs, 0},
     42,
     -5,
     97,
     1u,
     {-1, 0},
     {pieces_prefs, 8},
     1u,
     1u,
     0,
     0,
     {pieces_game, 0},
     {pieces_prefs, 0},
     {pieces_kinds, 0},
     37,
     14},
    {{pieces_unit, 0},
     0u,
     {pieces_frame, 0},
     32u,
     1,
     {pieces_orders, 114},
     1u,
     2u,
     20,
     50,
     0,
     0u,
     0,
     63u,
     31u,
     {pieces_orders, 0},
     {pieces_defs, 0},
     42,
     -5,
     97,
     0u,
     {-1, 0},
     {pieces_prefs, 8},
     1u,
     1u,
     0,
     0,
     {pieces_game, 0},
     {pieces_prefs, 0},
     {pieces_kinds, 0},
     51,
     12},
    {{pieces_unit, 0},
     32u,
     {pieces_frame, 0},
     32u,
     1,
     {pieces_orders, 114},
     1u,
     2u,
     20,
     50,
     0,
     0u,
     0,
     32u,
     2u,
     {pieces_orders, 0},
     {pieces_defs, 0},
     42,
     -5,
     97,
     1u,
     {-1, 0},
     {pieces_prefs, 8},
     1u,
     0u,
     0,
     0,
     {pieces_game, 0},
     {pieces_prefs, 0},
     {pieces_kinds, 0},
     63,
     14},
    {{pieces_unit, 0},
     2u,
     {pieces_frame, 0},
     32u,
     1,
     {pieces_orders, 114},
     1u,
     2u,
     20,
     50,
     0,
     0u,
     0,
     2u,
     2u,
     {pieces_orders, 0},
     {pieces_defs, 0},
     42,
     -5,
     97,
     1u,
     {-1, 0},
     {pieces_prefs, 8},
     0u,
     1u,
     0,
     0,
     {pieces_game, 0},
     {pieces_prefs, 0},
     {pieces_kinds, 0},
     77,
     14},
    {{pieces_unit, 0},
     3u,
     {pieces_frame, 0},
     32u,
     0,
     {pieces_orders, 114},
     1u,
     2u,
     0,
     0,
     1,
     7u,
     431,
     1u,
     2u,
     {pieces_orders, 0},
     {pieces_defs, 0},
     42,
     -5,
     97,
     0u,
     {pieces_defs, 0},
     {pieces_prefs, 8},
     0u,
     1u,
     0,
     0,
     {pieces_game, 0},
     {pieces_prefs, 0},
     {pieces_kinds, 0},
     91,
     14},
    {{pieces_unit, 0},
     1u,
     {pieces_frame, 0},
     32u,
     0,
     {pieces_orders, 114},
     1u,
     2u,
     20,
     50,
     0,
     0u,
     0,
     1u,
     1u,
     {pieces_orders, 0},
     {pieces_defs, 0},
     42,
     -5,
     97,
     0u,
     {-1, 0},
     {pieces_prefs, 8},
     0u,
     0u,
     0,
     0,
     {pieces_game, 0},
     {pieces_prefs, 0},
     {pieces_kinds, 0},
     105,
     12},
};

enum PiecesCalled : uint8_t {
    pieces_calls_lookup,
    pieces_calls_visible,
    pieces_calls_path,
    pieces_calls_target,
    pieces_calls_weapon,
    pieces_calls_circles,
    pieces_calls_labels
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PiecesCall {
    PiecesCalled called{};
    uint8_t argument_count{};
    PiecesRef arguments[4]{};
    PiecesRef result{};
};

inline constexpr PiecesCall pieces_calls[] = {
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_visible, 1, {{pieces_orders, 54}}, {-1, 0}},
    {pieces_calls_visible, 1, {{pieces_orders, 66}}, {-1, 0}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_path, 4, {{pieces_frame, 0}, {pieces_orders, 0}, {-2, 0}, {-1, 32}}, {-1, 0}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_target, 4, {{pieces_frame, 0}, {pieces_orders, 0}, {-2, 0}, {-1, 32}}, {-1, 0}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_weapon, 4, {{pieces_frame, 0}, {pieces_orders, 0}, {-2, 0}, {-1, 32}}, {-1, 0}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_circles, 2, {{pieces_frame, 0}, {pieces_orders, 0}}, {-1, 0}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_path, 4, {{pieces_frame, 0}, {pieces_orders, 114}, {-2, 0}, {-1, 32}}, {-1, 0}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_target, 4, {{pieces_frame, 0}, {pieces_orders, 114}, {-2, 0}, {-1, 32}}, {-1, 0}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_weapon, 4, {{pieces_frame, 0}, {pieces_orders, 114}, {-2, 0}, {-1, 32}}, {-1, 0}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_path, 4, {{pieces_frame, 0}, {pieces_orders, 0}, {-2, 0}, {-1, 32}}, {-1, 0}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_weapon, 4, {{pieces_frame, 0}, {pieces_orders, 0}, {-2, 0}, {-1, 32}}, {-1, 0}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_path, 4, {{pieces_frame, 0}, {pieces_orders, 114}, {-2, 0}, {-1, 32}}, {-1, 0}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_weapon, 4, {{pieces_frame, 0}, {pieces_orders, 114}, {-2, 0}, {-1, 32}}, {-1, 0}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_circles, 2, {{pieces_frame, 0}, {pieces_orders, 114}}, {-1, 0}},
    {pieces_calls_labels, 2, {{pieces_frame, 0}, {pieces_unit, 0}}, {-1, 0}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_visible, 1, {{pieces_orders, 54}}, {-1, 0}},
    {pieces_calls_visible, 1, {{pieces_orders, 66}}, {-1, 0}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_path, 4, {{pieces_frame, 0}, {pieces_orders, 0}, {-2, 0}, {-1, 32}}, {-1, 0}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_path, 4, {{pieces_frame, 0}, {pieces_orders, 114}, {-2, 0}, {-1, 32}}, {-1, 0}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_path, 4, {{pieces_frame, 0}, {pieces_orders, 114}, {-2, 0}, {-1, 32}}, {-1, 0}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 4}}, {pieces_kinds, 25}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
    {pieces_calls_lookup, 1, {{pieces_orders, 118}}, {pieces_kinds, 50}},
};

// End of reference cases tphvmtxgwj.
// Reference cases, generated: set qkjwqqqvgw, 4 cases. Do not edit by hand.
enum PlaysBuffer : int8_t { plays_plays, plays_slots, plays_seq, plays_game, plays_other };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlaysRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PlaysCase {
    PlaysRef plays_a{};
    PlaysRef plays_b{};
    PlaysRef slots_one{};
    PlaysRef slots_two{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    int32_t game_count{};
    PlaysRef game_list{};
    uint16_t other_frames{};
    uint16_t other_repeat{};
    uint32_t other_picture{};
    uint16_t other_duration{};
    uint16_t other_second{};
    PlaysRef world{};
    /// Index into plays_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PlaysCase plays_cases[] = {
    {{plays_seq, 0},
     {plays_other, 0},
     {plays_plays, 0},
     {plays_plays, 12},
     2u,
     3u,
     987u,
     12u,
     5u,
     -1,
     {plays_slots, 0},
     2u,
     3u,
     987u,
     12u,
     5u,
     {plays_game, 0},
     0,
     0},
    {{plays_seq, 0},
     {plays_other, 0},
     {plays_plays, 0},
     {plays_plays, 12},
     2u,
     3u,
     987u,
     12u,
     5u,
     0,
     {plays_slots, 0},
     2u,
     3u,
     987u,
     12u,
     5u,
     {plays_game, 0},
     0,
     0},
    {{plays_seq, 0},
     {plays_other, 0},
     {plays_plays, 0},
     {plays_plays, 12},
     2u,
     3u,
     987u,
     12u,
     5u,
     1,
     {plays_slots, 0},
     2u,
     3u,
     987u,
     12u,
     5u,
     {plays_game, 0},
     0,
     2},
    {{plays_seq, 0},
     {plays_other, 0},
     {plays_plays, 0},
     {plays_plays, 12},
     2u,
     3u,
     987u,
     12u,
     5u,
     2,
     {plays_slots, 0},
     2u,
     3u,
     987u,
     12u,
     5u,
     {plays_game, 0},
     2,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PlaysChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PlaysChange plays_changes[] = {
    {plays_plays, 0, 0x01},
    {plays_plays, 2, 0x05},
    {plays_plays, 0, 0x01},
    {plays_plays, 2, 0x05},
    {plays_plays, 12, 0x01},
    {plays_plays, 14, 0x05},
};

// End of reference cases qkjwqqqvgw.
// Reference cases, generated: set wtptqhvhxg, 4 cases. Do not edit by hand.
enum PlayvisitsBuffer : int8_t {
    playvisits_plays,
    playvisits_slots,
    playvisits_seq,
    playvisits_game,
    playvisits_other
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlayvisitsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PlayvisitsCase {
    PlayvisitsRef plays_a{};
    PlayvisitsRef plays_b{};
    PlayvisitsRef slots_one{};
    PlayvisitsRef slots_two{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    int32_t game_count{};
    PlayvisitsRef game_list{};
    uint16_t other_frames{};
    uint16_t other_repeat{};
    uint32_t other_picture{};
    uint16_t other_duration{};
    uint16_t other_second{};
    PlayvisitsRef world{};
    /// Index into playvisits_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PlayvisitsCase playvisits_cases[] = {
    {{playvisits_seq, 0},
     {playvisits_other, 0},
     {playvisits_plays, 0},
     {playvisits_plays, 12},
     2u,
     3u,
     987u,
     12u,
     5u,
     -1,
     {playvisits_slots, 0},
     2u,
     3u,
     987u,
     12u,
     5u,
     {playvisits_game, 0},
     0,
     0},
    {{playvisits_seq, 0},
     {playvisits_other, 0},
     {playvisits_plays, 0},
     {playvisits_plays, 12},
     2u,
     3u,
     987u,
     12u,
     5u,
     0,
     {playvisits_slots, 0},
     2u,
     3u,
     987u,
     12u,
     5u,
     {playvisits_game, 0},
     0,
     0},
    {{playvisits_seq, 0},
     {playvisits_other, 0},
     {playvisits_plays, 0},
     {playvisits_plays, 12},
     2u,
     3u,
     987u,
     12u,
     5u,
     1,
     {playvisits_slots, 0},
     2u,
     3u,
     987u,
     12u,
     5u,
     {playvisits_game, 0},
     0,
     1},
    {{playvisits_seq, 0},
     {playvisits_other, 0},
     {playvisits_plays, 0},
     {playvisits_plays, 12},
     2u,
     3u,
     987u,
     12u,
     5u,
     2,
     {playvisits_slots, 0},
     2u,
     3u,
     987u,
     12u,
     5u,
     {playvisits_game, 0},
     1,
     2},
};

enum PlayvisitsCalled : uint8_t { playvisits_calls_tick };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PlayvisitsCall {
    PlayvisitsCalled called{};
    uint8_t argument_count{};
    PlayvisitsRef arguments[1]{};
    PlayvisitsRef result{};
};

inline constexpr PlayvisitsCall playvisits_calls[] = {
    {playvisits_calls_tick, 1, {{playvisits_plays, 0}}, {-1, 0}},
    {playvisits_calls_tick, 1, {{playvisits_plays, 12}}, {-1, 0}},
    {playvisits_calls_tick, 1, {{playvisits_plays, 0}}, {-1, 0}},
};

// End of reference cases wtptqhvhxg.
// Reference cases, generated: set xygtyjjnzw, 10 cases. Do not edit by hand.
enum PreviewBuffer : int8_t {
    preview_order,
    preview_point,
    preview_rows,
    preview_model,
    preview_side,
    preview_text,
    preview_game,
    preview_owner
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PreviewRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PreviewCase {
    uint32_t view{};
    PreviewRef order_ref{};
    PreviewRef point_ref{};
    uint32_t style{};
    uint16_t order_type{};
    PreviewRef order_target{};
    PreviewRef order_object{};
    int32_t order_x{};
    int32_t order_y{};
    int32_t order_z{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    PreviewRef rows_model{};
    PreviewRef rows_side{};
    uint16_t rows_angle{};
    int32_t rows_left{};
    int32_t rows_bottom{};
    int32_t rows_near_z{};
    int32_t rows_right{};
    int32_t rows_far_z{};
    PreviewRef rows_name{};
    uint32_t rows_length{};
    PreviewRef model_emitter{};
    PreviewRef model_unit{};
    PreviewRef side_sparkle{};
    uint8_t text_letter{};
    uint8_t text_refs{};
    uint8_t text_pad{};
    PreviewRef game_rows{};
    PreviewRef world{};
    uint16_t type_after{};
    uint32_t definition{};
    uint32_t script_machine{};
    int16_t health{};
    uint32_t flags{};
    uint16_t heading{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    bool type_after_written{};
    uint16_t type_after_after{};
    bool definition_written{};
    uint32_t definition_after{};
    bool script_machine_written{};
    uint32_t script_machine_after{};
    bool health_written{};
    int16_t health_after{};
    bool flags_written{};
    uint32_t flags_after{};
    bool heading_written{};
    uint16_t heading_after{};
    bool x_written{};
    int32_t x_after{};
    bool y_written{};
    int32_t y_after{};
    bool z_written{};
    int32_t z_after{};
    /// Index into preview_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into preview_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PreviewCase preview_cases[] = {
    {0u,
     {preview_order, 0},
     {preview_point, 0},
     13u,
     0u,
     {-1, 0},
     {-1, 0},
     2147483645,
     -90,
     6,
     -12,
     -1,
     39103,
     {-1, 0},
     {preview_side, 0},
     40001u,
     8,
     5,
     12,
     255,
     88,
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     66u,
     0u,
     0u,
     {preview_rows, 0},
     {preview_game, 0},
     0u,
     0u,
     0u,
     99,
     0u,
     0u,
     0,
     0,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     0,
     0,
     0},
    {0u,
     {preview_order, 0},
     {preview_point, 0},
     13u,
     1u,
     {-1, 0},
     {-1, 0},
     2147483645,
     -90,
     6,
     -12,
     -1,
     39103,
     {-1, 0},
     {preview_side, 0},
     40001u,
     8,
     5,
     12,
     255,
     88,
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     66u,
     0u,
     0u,
     {preview_rows, 0},
     {preview_game, 0},
     0u,
     0u,
     0u,
     99,
     0u,
     0u,
     0,
     0,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     0,
     0,
     2},
    {0u,
     {preview_order, 0},
     {preview_point, 0},
     13u,
     1u,
     {-1, 5},
     {-1, 0},
     2147483645,
     -90,
     6,
     -12,
     -1,
     39103,
     {-1, 0},
     {preview_side, 0},
     40001u,
     8,
     5,
     12,
     255,
     88,
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     66u,
     0u,
     0u,
     {preview_rows, 0},
     {preview_game, 0},
     0u,
     0u,
     0u,
     99,
     0u,
     0u,
     0,
     0,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     false,
     0,
     0,
     5,
     2,
     2},
    {0u,
     {preview_order, 0},
     {preview_point, 0},
     13u,
     1u,
     {-1, 0},
     {preview_model, 0},
     2147483645,
     -90,
     6,
     -12,
     -1,
     39103,
     {-1, 0},
     {preview_side, 0},
     40001u,
     8,
     5,
     12,
     255,
     88,
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     66u,
     0u,
     0u,
     {preview_rows, 0},
     {preview_game, 0},
     0u,
     0u,
     0u,
     99,
     0u,
     0u,
     0,
     0,
     0,
     true,
     1u,
     true,
     939529380u,
     true,
     939530240u,
     true,
     0,
     true,
     33554432u,
     true,
     7233u,
     true,
     2147483645,
     true,
     -90,
     true,
     6,
     5,
     8,
     4,
     2},
    {0u,
     {preview_order, 0},
     {preview_point, 0},
     13u,
     1u,
     {-1, 0},
     {-1, 0},
     2147483645,
     -90,
     6,
     -12,
     -1,
     39103,
     {-1, 423},
     {preview_side, 0},
     40001u,
     8,
     5,
     12,
     255,
     88,
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     66u,
     0u,
     0u,
     {preview_rows, 0},
     {preview_game, 0},
     0u,
     0u,
     0u,
     99,
     0u,
     0u,
     0,
     0,
     0,
     true,
     1u,
     true,
     939529380u,
     true,
     939530240u,
     true,
     0,
     true,
     33554432u,
     true,
     7233u,
     true,
     2147483645,
     true,
     -90,
     true,
     6,
     13,
     12,
     6,
     3},
    {0u,
     {preview_order, 0},
     {preview_point, 0},
     13u,
     1u,
     {-1, 0},
     {-1, 0},
     2147483645,
     -90,
     6,
     -12,
     -1,
     39103,
     {-1, 0},
     {preview_side, 0},
     40001u,
     8,
     5,
     12,
     255,
     88,
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     66u,
     0u,
     0u,
     {preview_rows, 0},
     {preview_game, 0},
     0u,
     0u,
     0u,
     99,
     0u,
     0u,
     0,
     0,
     0,
     true,
     1u,
     true,
     939529380u,
     true,
     939530240u,
     true,
     0,
     true,
     33554432u,
     true,
     7233u,
     true,
     2147483645,
     true,
     -90,
     true,
     6,
     25,
     15,
     9,
     6},
    {0u,
     {preview_order, 0},
     {preview_point, 0},
     13u,
     1u,
     {-1, 0},
     {-1, 0},
     2147483645,
     -90,
     6,
     -12,
     -1,
     39103,
     {-1, 0},
     {preview_side, 0},
     40001u,
     8,
     5,
     12,
     255,
     88,
     {preview_text, 1},
     1u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     66u,
     0u,
     0u,
     {preview_rows, 0},
     {preview_game, 0},
     0u,
     0u,
     0u,
     99,
     0u,
     0u,
     0,
     0,
     0,
     true,
     1u,
     true,
     939529380u,
     true,
     939530240u,
     true,
     0,
     true,
     33554432u,
     true,
     7233u,
     true,
     2147483645,
     true,
     -90,
     true,
     6,
     40,
     16,
     15,
     6},
    {0u,
     {preview_order, 0},
     {preview_point, 0},
     13u,
     1u,
     {-1, 0},
     {-1, 0},
     2147483645,
     -90,
     6,
     -12,
     -1,
     39103,
     {-1, 0},
     {preview_side, 0},
     40001u,
     8,
     5,
     12,
     255,
     88,
     {preview_text, 1},
     1u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     66u,
     255u,
     0u,
     {preview_rows, 0},
     {preview_game, 0},
     0u,
     0u,
     0u,
     99,
     0u,
     0u,
     0,
     0,
     0,
     true,
     1u,
     true,
     939529380u,
     true,
     939530240u,
     true,
     0,
     true,
     33554432u,
     true,
     7233u,
     true,
     2147483645,
     true,
     -90,
     true,
     6,
     56,
     15,
     21,
     6},
    {0u,
     {preview_order, 0},
     {preview_point, 0},
     13u,
     1u,
     {-1, 0},
     {-1, 0},
     2147483645,
     -90,
     6,
     -12,
     -1,
     39103,
     {-1, 0},
     {preview_side, 0},
     40001u,
     8,
     5,
     12,
     255,
     88,
     {preview_text, 1},
     1u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     66u,
     2u,
     59u,
     {preview_rows, 0},
     {preview_game, 0},
     0u,
     0u,
     0u,
     99,
     0u,
     0u,
     0,
     0,
     0,
     true,
     1u,
     true,
     939529380u,
     true,
     939530240u,
     true,
     0,
     true,
     33554432u,
     true,
     7233u,
     true,
     2147483645,
     true,
     -90,
     true,
     6,
     71,
     20,
     27,
     7},
    {0u,
     {preview_order, 0},
     {preview_point, 0},
     13u,
     1u,
     {-1, 0},
     {-1, 0},
     2147483645,
     -90,
     6,
     -12,
     -1,
     39103,
     {-1, 0},
     {preview_side, 0},
     40001u,
     8,
     5,
     12,
     255,
     88,
     {preview_text, 1},
     1u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     {preview_rows, 0},
     {preview_game, 0},
     0u,
     0u,
     0u,
     99,
     0u,
     0u,
     0,
     0,
     0,
     true,
     1u,
     true,
     939529380u,
     true,
     939530240u,
     true,
     0,
     true,
     33554432u,
     true,
     7233u,
     true,
     2147483645,
     true,
     -90,
     true,
     6,
     91,
     16,
     34,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PreviewChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PreviewChange preview_changes[] = {
    {preview_point, 0, 0xfd},   {preview_point, 3, 0x7f},   {preview_point, 4, 0xa6},
    {preview_point, 8, 0x06},   {preview_point, 9, 0x00},   {preview_point, 0, 0xfd},
    {preview_point, 3, 0x7f},   {preview_point, 4, 0xa6},   {preview_point, 8, 0x06},
    {preview_point, 9, 0x00},   {preview_model, 13, 0x93},  {preview_model, 14, 0x01},
    {preview_model, 15, 0x38},  {preview_order, 99, 0x18},  {preview_order, 101, 0x38},
    {preview_point, 0, 0xfd},   {preview_point, 3, 0x7f},   {preview_point, 4, 0xa6},
    {preview_point, 8, 0x06},   {preview_point, 9, 0x00},   {preview_model, 13, 0x93},
    {preview_model, 14, 0x01},  {preview_model, 15, 0x38},  {preview_model, 16, 0x01},
    {preview_model, 17, 0x01},  {preview_order, 99, 0x18},  {preview_order, 101, 0x38},
    {preview_point, 0, 0xfd},   {preview_point, 3, 0x7f},   {preview_point, 4, 0xa6},
    {preview_point, 8, 0x06},   {preview_point, 9, 0x00},   {preview_rows, 1007, 0x02},
    {preview_rows, 1348, 0xa7}, {preview_rows, 1349, 0x01}, {preview_model, 13, 0x93},
    {preview_model, 14, 0x01},  {preview_model, 15, 0x38},  {preview_model, 16, 0x01},
    {preview_model, 17, 0x01},  {preview_order, 99, 0x18},  {preview_order, 101, 0x38},
    {preview_point, 0, 0xfd},   {preview_point, 3, 0x7f},   {preview_point, 4, 0xa6},
    {preview_point, 8, 0x06},   {preview_point, 9, 0x00},   {preview_rows, 1007, 0x02},
    {preview_rows, 1348, 0xa7}, {preview_rows, 1349, 0x01}, {preview_model, 13, 0x93},
    {preview_model, 14, 0x01},  {preview_model, 15, 0x38},  {preview_model, 16, 0x01},
    {preview_model, 17, 0x01},  {preview_text, 0, 0xff},    {preview_order, 99, 0x18},
    {preview_order, 101, 0x38}, {preview_point, 0, 0xfd},   {preview_point, 3, 0x7f},
    {preview_point, 4, 0xa6},   {preview_point, 8, 0x06},   {preview_point, 9, 0x00},
    {preview_rows, 1007, 0x02}, {preview_rows, 1348, 0xa7}, {preview_rows, 1349, 0x01},
    {preview_model, 13, 0x93},  {preview_model, 14, 0x01},  {preview_model, 15, 0x38},
    {preview_model, 16, 0x01},  {preview_model, 17, 0x01},  {preview_order, 99, 0x18},
    {preview_order, 101, 0x38}, {preview_point, 0, 0xfd},   {preview_point, 3, 0x7f},
    {preview_point, 4, 0xa6},   {preview_point, 8, 0x06},   {preview_point, 9, 0x00},
    {preview_rows, 1007, 0x02}, {preview_rows, 1332, 0x05}, {preview_rows, 1340, 0x1f},
    {preview_rows, 1348, 0xa7}, {preview_rows, 1349, 0x01}, {preview_model, 13, 0x93},
    {preview_model, 14, 0x01},  {preview_model, 15, 0x38},  {preview_model, 16, 0x01},
    {preview_model, 17, 0x01},  {preview_text, 0, 0x01},    {preview_text, 4, 0xff},
    {preview_text, 5, 0x42},    {preview_order, 99, 0x18},  {preview_order, 101, 0x38},
    {preview_point, 0, 0xfd},   {preview_point, 3, 0x7f},   {preview_point, 4, 0xa6},
    {preview_point, 8, 0x06},   {preview_point, 9, 0x00},   {preview_rows, 1007, 0x02},
    {preview_rows, 1348, 0xa7}, {preview_rows, 1349, 0x01}, {preview_model, 13, 0x93},
    {preview_model, 14, 0x01},  {preview_model, 15, 0x38},  {preview_model, 16, 0x01},
    {preview_model, 17, 0x01},  {preview_text, 0, 0xff},
};

enum PreviewCalled : uint8_t {
    preview_calls_copy,
    preview_calls_visible,
    preview_calls_prepare,
    preview_calls_load,
    preview_calls_extent,
    preview_calls_allocate,
    preview_calls_paint
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PreviewCall {
    PreviewCalled called{};
    uint8_t argument_count{};
    PreviewRef arguments[2]{};
    PreviewRef result{};
};

inline constexpr PreviewCall preview_calls[] = {
    {preview_calls_visible, 1, {{-2, 0}}, {-1, 0}},
    {preview_calls_visible, 1, {{-2, 0}}, {-1, 0}},
    {preview_calls_visible, 1, {{-2, 0}}, {-1, 0}},
    {preview_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {preview_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {preview_calls_paint, 1, {{-3, 0}}, {-1, 0}},
    {preview_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {preview_calls_allocate, 2, {{-1, 423}, {preview_side, 168}}, {preview_model, 0}},
    {preview_calls_paint, 1, {{-3, 0}}, {-1, 0}},
    {preview_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {preview_calls_prepare, 0, {}, {-1, 0}},
    {preview_calls_load, 1, {{preview_rows, 708}}, {-1, 423}},
    {preview_calls_extent, 1, {{-1, 423}}, {-1, 512}},
    {preview_calls_allocate, 2, {{-1, 423}, {preview_side, 168}}, {preview_model, 0}},
    {preview_calls_paint, 1, {{-3, 0}}, {-1, 0}},
    {preview_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {preview_calls_prepare, 0, {}, {-1, 0}},
    {preview_calls_load, 1, {{preview_text, 1}}, {-1, 423}},
    {preview_calls_extent, 1, {{-1, 423}}, {-1, 512}},
    {preview_calls_allocate, 2, {{-1, 423}, {preview_side, 168}}, {preview_model, 0}},
    {preview_calls_paint, 1, {{-3, 0}}, {-1, 0}},
    {preview_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {preview_calls_prepare, 0, {}, {-1, 0}},
    {preview_calls_load, 1, {{preview_text, 1}}, {-1, 423}},
    {preview_calls_extent, 1, {{-1, 423}}, {-1, 512}},
    {preview_calls_allocate, 2, {{-1, 423}, {preview_side, 168}}, {preview_model, 0}},
    {preview_calls_paint, 1, {{-3, 0}}, {-1, 0}},
    {preview_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {preview_calls_prepare, 0, {}, {-1, 0}},
    {preview_calls_copy, 1, {{-1, 33}}, {preview_text, 4}},
    {preview_calls_load, 1, {{preview_text, 5}}, {-1, 423}},
    {preview_calls_extent, 1, {{-1, 423}}, {-1, 512}},
    {preview_calls_allocate, 2, {{-1, 423}, {preview_side, 168}}, {preview_model, 0}},
    {preview_calls_paint, 1, {{-3, 0}}, {-1, 0}},
    {preview_calls_visible, 1, {{-2, 0}}, {-1, 1}},
    {preview_calls_prepare, 0, {}, {-1, 0}},
    {preview_calls_load, 1, {{preview_rows, 708}}, {-1, 423}},
    {preview_calls_extent, 1, {{-1, 423}}, {-1, 512}},
    {preview_calls_allocate, 2, {{-1, 423}, {preview_side, 168}}, {preview_model, 0}},
    {preview_calls_paint, 1, {{-3, 0}}, {-1, 0}},
};

// End of reference cases xygtyjjnzw.
// Reference cases, generated: set mmgkjnhhhy, 9 cases. Do not edit by hand.
enum RingBuffer : int8_t {
    ring_unit,
    ring_model,
    ring_defs,
    ring_seq,
    ring_point,
    ring_frame,
    ring_device,
    ring_game,
    ring_extra
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RingCase {
    RingRef unit_ref{};
    RingRef frame_ref{};
    RingRef point_ref{};
    RingRef unit_definition{};
    RingRef unit_object{};
    int32_t model_radius{};
    RingRef model_sequence{};
    RingRef defs_range{};
    int32_t defs_size0{};
    int32_t defs_size1{};
    int32_t defs_size2{};
    /// Bit pattern.
    uint32_t defs_edge0{};
    /// Bit pattern.
    uint32_t defs_edge1{};
    /// Bit pattern.
    uint32_t defs_edge2{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    int32_t frame_x{};
    int32_t frame_z{};
    RingRef device_table{};
    RingRef game_joy{};
    RingRef game_armor{};
    RingRef game_attack{};
    int32_t game_clip[4]{};
    int32_t extra_size{};
    /// Bit pattern.
    uint32_t extra_edge{};
    RingRef world{};
    /// Index into ring_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ring_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RingCase ring_cases[] = {
    {{ring_unit, 0},
     {ring_frame, 0},
     {ring_point, 0},
     {ring_defs, 0},
     {ring_model, 0},
     33,
     {-1, 0},
     {ring_defs, 494},
     96,
     0,
     0,
     0x3eb33333u,
     0x00000000u,
     0x00000000u,
     2u,
     3u,
     987u,
     12u,
     5u,
     11234455,
     327711,
     -500123,
     12,
     -7,
     {ring_device, 0},
     {ring_seq, 0},
     {-1, 0},
     {-1, 0},
     {-999, -999, 999, 999},
     0,
     0x00000000u,
     {ring_game, 0},
     0,
     4,
     0,
     56},
    {{ring_unit, 0},
     {ring_frame, 0},
     {ring_point, 0},
     {ring_defs, 0},
     {ring_model, 0},
     98,
     {-1, 0},
     {ring_defs, 454},
     0,
     160,
     0,
     0x00000000u,
     0x3eb33333u,
     0x00000000u,
     2u,
     3u,
     987u,
     12u,
     5u,
     11234455,
     -458721,
     -500123,
     12,
     -7,
     {ring_device, 0},
     {-1, 0},
     {ring_seq, 0},
     {-1, 0},
     {-999, -999, 999, 999},
     0,
     0x00000000u,
     {ring_game, 0},
     4,
     4,
     56,
     70},
    {{ring_unit, 0},
     {ring_frame, 0},
     {ring_point, 0},
     {ring_defs, 0},
     {ring_model, 0},
     751,
     {-1, 0},
     {ring_defs, 474},
     0,
     0,
     1000,
     0x00000000u,
     0x00000000u,
     0x3eb33333u,
     2u,
     3u,
     987u,
     12u,
     5u,
     11234455,
     31,
     -500123,
     12,
     -7,
     {ring_device, 0},
     {-1, 0},
     {-1, 0},
     {ring_seq, 0},
     {-999, -999, 999, 999},
     0,
     0x00000000u,
     {ring_game, 0},
     8,
     4,
     126,
     336},
    {{ring_unit, 0},
     {ring_frame, 0},
     {ring_point, 0},
     {ring_defs, 0},
     {ring_model, 0},
     100,
     {ring_seq, 0},
     {ring_defs, 494},
     144,
     0,
     0,
     0x3eb33333u,
     0x00000000u,
     0x00000000u,
     2u,
     3u,
     987u,
     12u,
     5u,
     11234455,
     131103,
     -500123,
     12,
     -7,
     {ring_device, 0},
     {ring_seq, 0},
     {-1, 0},
     {-1, 0},
     {-999, -999, 999, 999},
     0,
     0x00000000u,
     {ring_game, 0},
     12,
     0,
     462,
     63},
    {{ring_unit, 0},
     {ring_frame, 0},
     {ring_point, 0},
     {ring_defs, 0},
     {ring_model, 0},
     1,
     {-1, 0},
     {ring_defs, 454},
     0,
     128,
     0,
     0x00000000u,
     0x3eb33333u,
     0x00000000u,
     2u,
     3u,
     987u,
     12u,
     5u,
     11234455,
     65567,
     -500123,
     12,
     -7,
     {ring_device, 0},
     {-1, 0},
     {ring_seq, 0},
     {-1, 0},
     {-999, -999, 999, 999},
     0,
     0x00000000u,
     {ring_game, 0},
     12,
     4,
     525,
     56},
    {{ring_unit, 0},
     {ring_frame, 0},
     {ring_point, 0},
     {ring_defs, 0},
     {ring_model, 0},
     400,
     {-1, 0},
     {ring_defs, 494},
     768,
     0,
     0,
     0x3eb33333u,
     0x00000000u,
     0x00000000u,
     2u,
     3u,
     987u,
     12u,
     5u,
     11234455,
     196639,
     -500123,
     12,
     -7,
     {ring_device, 0},
     {ring_seq, 0},
     {-1, 0},
     {-1, 0},
     {159, 398, 159, 398},
     0,
     0x00000000u,
     {ring_game, 0},
     16,
     4,
     581,
     7},
    {{ring_unit, 0},
     {ring_frame, 0},
     {ring_point, 0},
     {ring_defs, 0},
     {ring_model, 0},
     33,
     {-1, 0},
     {ring_extra, 0},
     0,
     0,
     0,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     2u,
     3u,
     987u,
     12u,
     5u,
     11234455,
     327711,
     -500123,
     12,
     -7,
     {ring_device, 0},
     {ring_seq, 0},
     {-1, 0},
     {-1, 0},
     {-999, -999, 999, 999},
     144,
     0x3e000000u,
     {ring_game, 0},
     20,
     0,
     588,
     63},
    {{ring_unit, 0},
     {ring_frame, 0},
     {ring_point, 0},
     {ring_defs, 0},
     {ring_model, 0},
     16,
     {-1, 0},
     {ring_defs, 454},
     0,
     160,
     0,
     0x00000000u,
     0x3eb33333u,
     0x00000000u,
     2u,
     3u,
     987u,
     12u,
     5u,
     13107200,
     -1,
     13107200,
     12,
     -7,
     {ring_device, 0},
     {-1, 0},
     {ring_seq, 0},
     {-1, 0},
     {0, 0, 1, 1},
     0,
     0x00000000u,
     {ring_game, 0},
     20,
     4,
     651,
     0},
    {{ring_unit, 0},
     {ring_frame, 0},
     {ring_point, 0},
     {ring_defs, 0},
     {ring_model, 0},
     488,
     {-1, 0},
     {ring_defs, 494},
     528,
     0,
     0,
     0x3ec00000u,
     0x00000000u,
     0x00000000u,
     2u,
     3u,
     987u,
     12u,
     5u,
     11234455,
     327711,
     -500123,
     12,
     -7,
     {ring_device, 0},
     {ring_seq, 0},
     {-1, 0},
     {-1, 0},
     {-100, 420, 80, 520},
     0,
     0x00000000u,
     {ring_game, 0},
     24,
     4,
     651,
     14},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RingChange ring_changes[] = {
    {ring_model, 398, 0x0c}, {ring_model, 400, 0x03}, {ring_model, 405, 0x17},
    {ring_model, 407, 0x38}, {ring_model, 398, 0x0c}, {ring_model, 400, 0x03},
    {ring_model, 405, 0x17}, {ring_model, 407, 0x38}, {ring_model, 398, 0x0c},
    {ring_model, 400, 0x03}, {ring_model, 405, 0x17}, {ring_model, 407, 0x38},
    {ring_model, 398, 0x0c}, {ring_model, 400, 0x03}, {ring_model, 405, 0x17},
    {ring_model, 407, 0x38}, {ring_model, 398, 0x0c}, {ring_model, 400, 0x03},
    {ring_model, 405, 0x17}, {ring_model, 407, 0x38}, {ring_model, 398, 0x0c},
    {ring_model, 400, 0x03}, {ring_model, 405, 0x17}, {ring_model, 407, 0x38},
    {ring_model, 398, 0x0c}, {ring_model, 400, 0x03}, {ring_model, 405, 0x17},
    {ring_model, 407, 0x38},
};

enum RingCalled : uint8_t {
    ring_calls_holder,
    ring_calls_acquire,
    ring_calls_first,
    ring_calls_second,
    ring_calls_blit,
    ring_calls_leave
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RingCall {
    RingCalled called{};
    uint8_t argument_count{};
    RingRef arguments[6]{};
    RingRef result{};
};

inline constexpr RingCall ring_calls[] = {
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 159}, {-1, 30}, {-1, 0}, {-1, 1}, {-1, 198}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 182}, {-1, 20}, {-1, 0}, {-1, 1}, {-1, 198}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 192}, {-1, 4294967293}, {-1, 0}, {-1, 1}, {-1, 198}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 182}, {-1, 4294967270}, {-1, 0}, {-1, 1}, {-1, 198}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 159}, {-1, 4294967260}, {-1, 0}, {-1, 1}, {-1, 198}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 136}, {-1, 4294967270}, {-1, 0}, {-1, 1}, {-1, 198}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 126}, {-1, 4294967293}, {-1, 0}, {-1, 1}, {-1, 198}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 136}, {-1, 20}, {-1, 0}, {-1, 1}, {-1, 198}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 159}, {-1, 98}, {-1, 0}, {-1, 1}, {-1, 153}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 216}, {-1, 79}, {-1, 0}, {-1, 1}, {-1, 153}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 252}, {-1, 31}, {-1, 0}, {-1, 1}, {-1, 153}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 252}, {-1, 4294967266}, {-1, 0}, {-1, 1}, {-1, 153}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 216}, {-1, 4294967216}, {-1, 0}, {-1, 1}, {-1, 153}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 159}, {-1, 4294967198}, {-1, 0}, {-1, 1}, {-1, 153}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 102}, {-1, 4294967216}, {-1, 0}, {-1, 1}, {-1, 153}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 66}, {-1, 4294967265}, {-1, 0}, {-1, 1}, {-1, 153}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 66}, {-1, 29}, {-1, 0}, {-1, 1}, {-1, 153}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 102}, {-1, 79}, {-1, 0}, {-1, 1}, {-1, 153}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 159}, {-1, 750}, {-1, 0}, {-1, 1}, {-1, 130}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 251}, {-1, 744}, {-1, 0}, {-1, 1}, {-1, 130}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 350}, {-1, 725}, {-1, 0}, {-1, 1}, {-1, 130}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 446}, {-1, 693}, {-1, 0}, {-1, 1}, {-1, 130}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 529}, {-1, 652}, {-1, 0}, {-1, 1}, {-1, 130}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 614}, {-1, 596}, {-1, 0}, {-1, 1}, {-1, 130}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 690}, {-1, 530}, {-1, 0}, {-1, 1}, {-1, 130}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 751}, {-1, 461}, {-1, 0}, {-1, 1}, {-1, 130}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 808}, {-1, 377}, {-1, 0}, {-1, 1}, {-1, 130}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 853}, {-1, 286}, {-1, 0}, {-1, 1}, {-1, 130}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 883}, {-1, 199}, {-1, 0}, {-1, 1}, {-1, 130}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 903}, {-1, 100}, {-1, 0}, {-1, 1}, {-1, 130}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 910}, {-1, 4294967295}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 904}, {-1, 4294967203}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 885}, {-1, 4294967103}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 853}, {-1, 4294967007}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 812}, {-1, 4294966925}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 757}, {-1, 4294966840}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 690}, {-1, 4294966764}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 621}, {-1, 4294966703}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 537}, {-1, 4294966646}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 446}, {-1, 4294966601}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 359}, {-1, 4294966571}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 260}, {-1, 4294966551}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 159}, {-1, 4294966544}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 67}, {-1, 4294966550}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294967264}, {-1, 4294966569}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294967168}, {-1, 4294966601}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294967085}, {-1, 4294966641}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294967000}, {-1, 4294966697}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294966924}, {-1, 4294966764}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294966863}, {-1, 4294966833}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294966806}, {-1, 4294966917}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294966761}, {-1, 4294967007}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294966731}, {-1, 4294967095}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294966711}, {-1, 4294967194}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294966704}, {-1, 4294967295}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294966710}, {-1, 91}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294966729}, {-1, 190}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294966761}, {-1, 286}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294966801}, {-1, 369}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294966857}, {-1, 454}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294966924}, {-1, 530}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294966993}, {-1, 591}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294967077}, {-1, 648}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294967168}, {-1, 693}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294967255}, {-1, 723}, {-1, 0}, {-1, 1}, {-1, 130}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 58}, {-1, 743}, {-1, 0}, {-1, 1}, {-1, 130}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 159}, {-1, 98}, {-1, 0}, {-1, 1}, {-1, 139}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 223}, {-1, 74}, {-1, 0}, {-1, 1}, {-1, 139}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 257}, {-1, 15}, {-1, 0}, {-1, 1}, {-1, 139}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 246}, {-1, 4294967245}, {-1, 0}, {-1, 1}, {-1, 139}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 194}, {-1, 4294967200}, {-1, 0}, {-1, 1}, {-1, 139}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 125}, {-1, 4294967200}, {-1, 0}, {-1, 1}, {-1, 139}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 73}, {-1, 4294967244}, {-1, 0}, {-1, 1}, {-1, 139}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 60}, {-1, 15}, {-1, 0}, {-1, 1}, {-1, 139}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 95}, {-1, 74}, {-1, 0}, {-1, 1}, {-1, 139}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 159}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 253}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 160}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 253}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 160}, {-1, 4294967295}, {-1, 0}, {-1, 1}, {-1, 253}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 160}, {-1, 4294967294}, {-1, 0}, {-1, 1}, {-1, 253}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 159}, {-1, 4294967294}, {-1, 0}, {-1, 1}, {-1, 253}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 158}, {-1, 4294967294}, {-1, 0}, {-1, 1}, {-1, 253}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 158}, {-1, 4294967295}, {-1, 0}, {-1, 1}, {-1, 253}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 158}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 253}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 159}, {-1, 398}, {-1, 0}, {-1, 1}, {-1, 168}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 0}, {-1, 159}, {-1, 30}, {-1, 0}, {-1, 1}, {-1, 203}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 0}, {-1, 180}, {-1, 22}, {-1, 0}, {-1, 1}, {-1, 203}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 0}, {-1, 191}, {-1, 3}, {-1, 0}, {-1, 1}, {-1, 203}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 0}, {-1, 188}, {-1, 4294967277}, {-1, 0}, {-1, 1}, {-1, 203}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 0}, {-1, 170}, {-1, 4294967262}, {-1, 0}, {-1, 1}, {-1, 203}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 0}, {-1, 148}, {-1, 4294967262}, {-1, 0}, {-1, 1}, {-1, 203}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 0}, {-1, 130}, {-1, 4294967276}, {-1, 0}, {-1, 1}, {-1, 203}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 0}, {-1, 126}, {-1, 3}, {-1, 0}, {-1, 1}, {-1, 203}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 0}, {-1, 138}, {-1, 22}, {-1, 0}, {-1, 1}, {-1, 203}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit,
     6,
     {{-1, 987}, {-1, 4294967268}, {-1, 448}, {-1, 0}, {-1, 1}, {-1, 107}},
     {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_acquire, 1, {{-1, 712}}, {ring_device, 0}},
    {ring_calls_first, 2, {{ring_device, 0}, {-1, 8}}, {-1, 0}},
    {ring_calls_second, 2, {{ring_device, 0}, {-1, 9}}, {-1, 0}},
    {ring_calls_blit, 6, {{-1, 987}, {-1, 64}, {-1, 476}, {-1, 0}, {-1, 1}, {-1, 107}}, {-1, 0}},
    {ring_calls_holder, 0, {}, {-1, 712}},
    {ring_calls_leave, 1, {{-1, 712}}, {-1, 0}},
};

// End of reference cases mmgkjnhhhy.
// Reference cases, generated: set pytxnqmhyx, 6 cases. Do not edit by hand.
enum SpawnBuffer : int8_t {
    spawn_pool,
    spawn_point,
    spawn_table,
    spawn_items,
    spawn_seq,
    spawn_stream,
    spawn_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpawnRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SpawnCase {
    SpawnRef pool_ref{};
    SpawnRef point_ref{};
    int32_t kind{};
    int32_t light{};
    SpawnRef pool_free_head{};
    SpawnRef pool_next{};
    uint8_t pool_timed{};
    uint32_t pool_sequence{};
    uint16_t pool_frame{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    SpawnRef table_name_a{};
    int32_t table_count_a{};
    SpawnRef table_array_a{};
    SpawnRef table_name_b{};
    int32_t table_count_b{};
    SpawnRef table_array_b{};
    SpawnRef items_ids{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    uint32_t stream_seed{};
    uint32_t game_tick{};
    uint8_t game_sea{};
    SpawnRef world{};
    SpawnRef classes{};
    SpawnRef manager{};
    /// Index into spawn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into spawn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SpawnCase spawn_cases[] = {
    {{spawn_pool, 0},
     {spawn_point, 0},
     -1,
     -1,
     {spawn_pool, 0},
     {spawn_pool, 37},
     5u,
     601u,
     8u,
     -12,
     0,
     39103,
     {-1, 0},
     0,
     {-1, 0},
     {-1, 0},
     1,
     {spawn_items, 0},
     {spawn_seq, 0},
     2u,
     3u,
     987u,
     12u,
     5u,
     5u,
     815u,
     200u,
     {spawn_game, 0},
     {spawn_table, 0},
     {spawn_pool, 0},
     0,
     0,
     0,
     0},
    {{spawn_pool, 0},
     {spawn_point, 0},
     1,
     0,
     {-1, 0},
     {spawn_pool, 37},
     5u,
     601u,
     8u,
     -12,
     9,
     39103,
     {-1, 0},
     0,
     {-1, 0},
     {-1, 0},
     1,
     {spawn_items, 0},
     {spawn_seq, 0},
     2u,
     3u,
     987u,
     12u,
     5u,
     5u,
     815u,
     200u,
     {spawn_game, 0},
     {spawn_table, 0},
     {spawn_pool, 0},
     0,
     0,
     0,
     0},
    {{spawn_pool, 0},
     {spawn_point, 0},
     -1,
     0,
     {spawn_pool, 0},
     {spawn_pool, 37},
     5u,
     601u,
     8u,
     -12,
     13107200,
     39103,
     {-1, 0},
     0,
     {-1, 0},
     {-1, 0},
     1,
     {spawn_items, 0},
     {spawn_seq, 0},
     2u,
     3u,
     987u,
     12u,
     5u,
     5u,
     815u,
     200u,
     {spawn_game, 0},
     {spawn_table, 0},
     {spawn_pool, 0},
     0,
     18,
     0,
     0},
    {{spawn_pool, 0},
     {spawn_point, 0},
     1,
     2,
     {spawn_pool, 0},
     {spawn_pool, 37},
     5u,
     601u,
     8u,
     -12,
     13172736,
     39103,
     {-1, 0},
     0,
     {-1, 0},
     {-1, 0},
     1,
     {spawn_items, 0},
     {spawn_seq, 0},
     2u,
     3u,
     987u,
     12u,
     5u,
     5u,
     815u,
     200u,
     {spawn_game, 0},
     {spawn_table, 0},
     {spawn_pool, 0},
     18,
     26,
     0,
     2},
    {{spawn_pool, 0},
     {spawn_point, 0},
     1,
     -1,
     {spawn_pool, 0},
     {spawn_pool, 37},
     5u,
     601u,
     8u,
     -12,
     -65536,
     39103,
     {-1, 0},
     0,
     {-1, 0},
     {-1, 0},
     1,
     {spawn_items, 0},
     {spawn_seq, 0},
     2u,
     3u,
     987u,
     12u,
     5u,
     5u,
     815u,
     200u,
     {spawn_game, 0},
     {spawn_table, 0},
     {spawn_pool, 0},
     44,
     24,
     2,
     1},
    {{spawn_pool, 0},
     {spawn_point, 0},
     -1,
     -2,
     {spawn_pool, 0},
     {spawn_pool, 37},
     5u,
     601u,
     8u,
     -12,
     0,
     39103,
     {-1, 0},
     0,
     {-1, 0},
     {-1, 0},
     1,
     {spawn_items, 0},
     {spawn_seq, 0},
     2u,
     3u,
     987u,
     12u,
     5u,
     5u,
     815u,
     200u,
     {spawn_game, 0},
     {spawn_table, 0},
     {spawn_pool, 0},
     68,
     15,
     3,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SpawnChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SpawnChange spawn_changes[] = {
    {spawn_pool, 8, 0x00},     {spawn_pool, 9, 0x00},     {spawn_pool, 12, 0xf4},
    {spawn_pool, 13, 0xff},    {spawn_pool, 14, 0xff},    {spawn_pool, 15, 0xff},
    {spawn_pool, 18, 0xc8},    {spawn_pool, 20, 0xbf},    {spawn_pool, 21, 0x98},
    {spawn_pool, 24, 0x2f},    {spawn_pool, 25, 0x03},    {spawn_pool, 32, 0x01},
    {spawn_pool, 33, 0x00},    {spawn_pool, 34, 0x00},    {spawn_pool, 36, 0x00},
    {spawn_pool, 11101, 0x10}, {spawn_pool, 11103, 0x38}, {spawn_pool, 11104, 0x25},
    {spawn_pool, 0, 0x00},     {spawn_pool, 2, 0x0c},     {spawn_pool, 4, 0x03},
    {spawn_pool, 8, 0x00},     {spawn_pool, 9, 0x42},     {spawn_pool, 11, 0x38},
    {spawn_pool, 12, 0xf4},    {spawn_pool, 13, 0xff},    {spawn_pool, 14, 0xff},
    {spawn_pool, 15, 0xff},    {spawn_pool, 18, 0xc9},    {spawn_pool, 20, 0xbf},
    {spawn_pool, 21, 0x98},    {spawn_pool, 24, 0x2f},    {spawn_pool, 25, 0x03},
    {spawn_pool, 28, 0x02},    {spawn_pool, 32, 0x01},    {spawn_pool, 33, 0x00},
    {spawn_pool, 34, 0x00},    {spawn_pool, 36, 0x00},    {spawn_pool, 11101, 0x10},
    {spawn_pool, 11103, 0x38}, {spawn_pool, 11104, 0x25}, {spawn_stream, 20, 0xb4},
    {spawn_stream, 21, 0xf2},  {spawn_stream, 22, 0x36},  {spawn_pool, 0, 0x00},
    {spawn_pool, 2, 0x0c},     {spawn_pool, 4, 0x03},     {spawn_pool, 8, 0x00},
    {spawn_pool, 9, 0x42},     {spawn_pool, 11, 0x38},    {spawn_pool, 12, 0xf4},
    {spawn_pool, 13, 0xff},    {spawn_pool, 14, 0xff},    {spawn_pool, 15, 0xff},
    {spawn_pool, 18, 0xff},    {spawn_pool, 19, 0xff},    {spawn_pool, 20, 0xbf},
    {spawn_pool, 21, 0x98},    {spawn_pool, 32, 0x00},    {spawn_pool, 33, 0x00},
    {spawn_pool, 34, 0x00},    {spawn_pool, 36, 0x00},    {spawn_pool, 11101, 0x10},
    {spawn_pool, 11103, 0x38}, {spawn_pool, 11104, 0x25}, {spawn_stream, 20, 0xb4},
    {spawn_stream, 21, 0xf2},  {spawn_stream, 22, 0x36},  {spawn_pool, 8, 0x00},
    {spawn_pool, 9, 0x00},     {spawn_pool, 12, 0xf4},    {spawn_pool, 13, 0xff},
    {spawn_pool, 14, 0xff},    {spawn_pool, 15, 0xff},    {spawn_pool, 20, 0xbf},
    {spawn_pool, 21, 0x98},    {spawn_pool, 32, 0x00},    {spawn_pool, 33, 0x00},
    {spawn_pool, 34, 0x00},    {spawn_pool, 36, 0x00},    {spawn_pool, 11101, 0x10},
    {spawn_pool, 11103, 0x38}, {spawn_pool, 11104, 0x25},
};

enum SpawnCalled : uint8_t { spawn_calls_thread, spawn_calls_smoke };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SpawnCall {
    SpawnCalled called{};
    uint8_t argument_count{};
    SpawnRef arguments[4]{};
    SpawnRef result{};
};

inline constexpr SpawnCall spawn_calls[] = {
    {spawn_calls_thread, 0, {}, {spawn_stream, 0}},
    {spawn_calls_smoke, 4, {{spawn_point, 0}, {-1, 7}, {-1, 15}, {-1, 9}}, {-1, 0}},
    {spawn_calls_thread, 0, {}, {spawn_stream, 0}},
};

// End of reference cases pytxnqmhyx.
// Reference cases, generated: set zxrjnwwzhs, 1 case. Do not edit by hand.
enum StartBuffer : int8_t { start_pool, start_cache };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StartCase {
    StartRef pool_ref{};
    uint32_t pool_first_slot{};
    uint32_t pool_last_slot{};
    uint32_t pool_first_word{};
    uint32_t pool_last_word{};
    uint32_t pool_last_link{};
    uint32_t pool_active{};
    uint32_t pool_cache[4]{};
    uint32_t cache_owner{};
    StartRef result{};
    /// Index into start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into start_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StartCase start_cases[] = {
    {{start_pool, 0}, 1u, 3u, 4u, 5u, 6u, 7u, {8u, 5u, 9u, 2u}, 11u, {start_pool, 0}, 0, 918, 0, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StartChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StartChange start_changes[] = {
    {start_pool, 33, 0x25},    {start_pool, 34, 0x10},    {start_pool, 36, 0x38},
    {start_pool, 70, 0x4a},    {start_pool, 71, 0x10},    {start_pool, 73, 0x38},
    {start_pool, 107, 0x6f},   {start_pool, 108, 0x10},   {start_pool, 110, 0x38},
    {start_pool, 144, 0x94},   {start_pool, 145, 0x10},   {start_pool, 147, 0x38},
    {start_pool, 181, 0xb9},   {start_pool, 182, 0x10},   {start_pool, 184, 0x38},
    {start_pool, 218, 0xde},   {start_pool, 219, 0x10},   {start_pool, 221, 0x38},
    {start_pool, 255, 0x03},   {start_pool, 256, 0x11},   {start_pool, 258, 0x38},
    {start_pool, 292, 0x28},   {start_pool, 293, 0x11},   {start_pool, 295, 0x38},
    {start_pool, 329, 0x4d},   {start_pool, 330, 0x11},   {start_pool, 332, 0x38},
    {start_pool, 366, 0x72},   {start_pool, 367, 0x11},   {start_pool, 369, 0x38},
    {start_pool, 403, 0x97},   {start_pool, 404, 0x11},   {start_pool, 406, 0x38},
    {start_pool, 440, 0xbc},   {start_pool, 441, 0x11},   {start_pool, 443, 0x38},
    {start_pool, 477, 0xe1},   {start_pool, 478, 0x11},   {start_pool, 480, 0x38},
    {start_pool, 514, 0x06},   {start_pool, 515, 0x12},   {start_pool, 517, 0x38},
    {start_pool, 551, 0x2b},   {start_pool, 552, 0x12},   {start_pool, 554, 0x38},
    {start_pool, 588, 0x50},   {start_pool, 589, 0x12},   {start_pool, 591, 0x38},
    {start_pool, 625, 0x75},   {start_pool, 626, 0x12},   {start_pool, 628, 0x38},
    {start_pool, 662, 0x9a},   {start_pool, 663, 0x12},   {start_pool, 665, 0x38},
    {start_pool, 699, 0xbf},   {start_pool, 700, 0x12},   {start_pool, 702, 0x38},
    {start_pool, 736, 0xe4},   {start_pool, 737, 0x12},   {start_pool, 739, 0x38},
    {start_pool, 773, 0x09},   {start_pool, 774, 0x13},   {start_pool, 776, 0x38},
    {start_pool, 810, 0x2e},   {start_pool, 811, 0x13},   {start_pool, 813, 0x38},
    {start_pool, 847, 0x53},   {start_pool, 848, 0x13},   {start_pool, 850, 0x38},
    {start_pool, 884, 0x78},   {start_pool, 885, 0x13},   {start_pool, 887, 0x38},
    {start_pool, 921, 0x9d},   {start_pool, 922, 0x13},   {start_pool, 924, 0x38},
    {start_pool, 958, 0xc2},   {start_pool, 959, 0x13},   {start_pool, 961, 0x38},
    {start_pool, 995, 0xe7},   {start_pool, 996, 0x13},   {start_pool, 998, 0x38},
    {start_pool, 1032, 0x0c},  {start_pool, 1033, 0x14},  {start_pool, 1035, 0x38},
    {start_pool, 1069, 0x31},  {start_pool, 1070, 0x14},  {start_pool, 1072, 0x38},
    {start_pool, 1106, 0x56},  {start_pool, 1107, 0x14},  {start_pool, 1109, 0x38},
    {start_pool, 1143, 0x7b},  {start_pool, 1144, 0x14},  {start_pool, 1146, 0x38},
    {start_pool, 1180, 0xa0},  {start_pool, 1181, 0x14},  {start_pool, 1183, 0x38},
    {start_pool, 1217, 0xc5},  {start_pool, 1218, 0x14},  {start_pool, 1220, 0x38},
    {start_pool, 1254, 0xea},  {start_pool, 1255, 0x14},  {start_pool, 1257, 0x38},
    {start_pool, 1291, 0x0f},  {start_pool, 1292, 0x15},  {start_pool, 1294, 0x38},
    {start_pool, 1328, 0x34},  {start_pool, 1329, 0x15},  {start_pool, 1331, 0x38},
    {start_pool, 1365, 0x59},  {start_pool, 1366, 0x15},  {start_pool, 1368, 0x38},
    {start_pool, 1402, 0x7e},  {start_pool, 1403, 0x15},  {start_pool, 1405, 0x38},
    {start_pool, 1439, 0xa3},  {start_pool, 1440, 0x15},  {start_pool, 1442, 0x38},
    {start_pool, 1476, 0xc8},  {start_pool, 1477, 0x15},  {start_pool, 1479, 0x38},
    {start_pool, 1513, 0xed},  {start_pool, 1514, 0x15},  {start_pool, 1516, 0x38},
    {start_pool, 1550, 0x12},  {start_pool, 1551, 0x16},  {start_pool, 1553, 0x38},
    {start_pool, 1587, 0x37},  {start_pool, 1588, 0x16},  {start_pool, 1590, 0x38},
    {start_pool, 1624, 0x5c},  {start_pool, 1625, 0x16},  {start_pool, 1627, 0x38},
    {start_pool, 1661, 0x81},  {start_pool, 1662, 0x16},  {start_pool, 1664, 0x38},
    {start_pool, 1698, 0xa6},  {start_pool, 1699, 0x16},  {start_pool, 1701, 0x38},
    {start_pool, 1735, 0xcb},  {start_pool, 1736, 0x16},  {start_pool, 1738, 0x38},
    {start_pool, 1772, 0xf0},  {start_pool, 1773, 0x16},  {start_pool, 1775, 0x38},
    {start_pool, 1809, 0x15},  {start_pool, 1810, 0x17},  {start_pool, 1812, 0x38},
    {start_pool, 1846, 0x3a},  {start_pool, 1847, 0x17},  {start_pool, 1849, 0x38},
    {start_pool, 1883, 0x5f},  {start_pool, 1884, 0x17},  {start_pool, 1886, 0x38},
    {start_pool, 1920, 0x84},  {start_pool, 1921, 0x17},  {start_pool, 1923, 0x38},
    {start_pool, 1957, 0xa9},  {start_pool, 1958, 0x17},  {start_pool, 1960, 0x38},
    {start_pool, 1994, 0xce},  {start_pool, 1995, 0x17},  {start_pool, 1997, 0x38},
    {start_pool, 2031, 0xf3},  {start_pool, 2032, 0x17},  {start_pool, 2034, 0x38},
    {start_pool, 2068, 0x18},  {start_pool, 2069, 0x18},  {start_pool, 2071, 0x38},
    {start_pool, 2105, 0x3d},  {start_pool, 2106, 0x18},  {start_pool, 2108, 0x38},
    {start_pool, 2142, 0x62},  {start_pool, 2143, 0x18},  {start_pool, 2145, 0x38},
    {start_pool, 2179, 0x87},  {start_pool, 2180, 0x18},  {start_pool, 2182, 0x38},
    {start_pool, 2216, 0xac},  {start_pool, 2217, 0x18},  {start_pool, 2219, 0x38},
    {start_pool, 2253, 0xd1},  {start_pool, 2254, 0x18},  {start_pool, 2256, 0x38},
    {start_pool, 2290, 0xf6},  {start_pool, 2291, 0x18},  {start_pool, 2293, 0x38},
    {start_pool, 2327, 0x1b},  {start_pool, 2328, 0x19},  {start_pool, 2330, 0x38},
    {start_pool, 2364, 0x40},  {start_pool, 2365, 0x19},  {start_pool, 2367, 0x38},
    {start_pool, 2401, 0x65},  {start_pool, 2402, 0x19},  {start_pool, 2404, 0x38},
    {start_pool, 2438, 0x8a},  {start_pool, 2439, 0x19},  {start_pool, 2441, 0x38},
    {start_pool, 2475, 0xaf},  {start_pool, 2476, 0x19},  {start_pool, 2478, 0x38},
    {start_pool, 2512, 0xd4},  {start_pool, 2513, 0x19},  {start_pool, 2515, 0x38},
    {start_pool, 2549, 0xf9},  {start_pool, 2550, 0x19},  {start_pool, 2552, 0x38},
    {start_pool, 2586, 0x1e},  {start_pool, 2587, 0x1a},  {start_pool, 2589, 0x38},
    {start_pool, 2623, 0x43},  {start_pool, 2624, 0x1a},  {start_pool, 2626, 0x38},
    {start_pool, 2660, 0x68},  {start_pool, 2661, 0x1a},  {start_pool, 2663, 0x38},
    {start_pool, 2697, 0x8d},  {start_pool, 2698, 0x1a},  {start_pool, 2700, 0x38},
    {start_pool, 2734, 0xb2},  {start_pool, 2735, 0x1a},  {start_pool, 2737, 0x38},
    {start_pool, 2771, 0xd7},  {start_pool, 2772, 0x1a},  {start_pool, 2774, 0x38},
    {start_pool, 2808, 0xfc},  {start_pool, 2809, 0x1a},  {start_pool, 2811, 0x38},
    {start_pool, 2845, 0x21},  {start_pool, 2846, 0x1b},  {start_pool, 2848, 0x38},
    {start_pool, 2882, 0x46},  {start_pool, 2883, 0x1b},  {start_pool, 2885, 0x38},
    {start_pool, 2919, 0x6b},  {start_pool, 2920, 0x1b},  {start_pool, 2922, 0x38},
    {start_pool, 2956, 0x90},  {start_pool, 2957, 0x1b},  {start_pool, 2959, 0x38},
    {start_pool, 2993, 0xb5},  {start_pool, 2994, 0x1b},  {start_pool, 2996, 0x38},
    {start_pool, 3030, 0xda},  {start_pool, 3031, 0x1b},  {start_pool, 3033, 0x38},
    {start_pool, 3067, 0xff},  {start_pool, 3068, 0x1b},  {start_pool, 3070, 0x38},
    {start_pool, 3104, 0x24},  {start_pool, 3105, 0x1c},  {start_pool, 3107, 0x38},
    {start_pool, 3141, 0x49},  {start_pool, 3142, 0x1c},  {start_pool, 3144, 0x38},
    {start_pool, 3178, 0x6e},  {start_pool, 3179, 0x1c},  {start_pool, 3181, 0x38},
    {start_pool, 3215, 0x93},  {start_pool, 3216, 0x1c},  {start_pool, 3218, 0x38},
    {start_pool, 3252, 0xb8},  {start_pool, 3253, 0x1c},  {start_pool, 3255, 0x38},
    {start_pool, 3289, 0xdd},  {start_pool, 3290, 0x1c},  {start_pool, 3292, 0x38},
    {start_pool, 3326, 0x02},  {start_pool, 3327, 0x1d},  {start_pool, 3329, 0x38},
    {start_pool, 3363, 0x27},  {start_pool, 3364, 0x1d},  {start_pool, 3366, 0x38},
    {start_pool, 3400, 0x4c},  {start_pool, 3401, 0x1d},  {start_pool, 3403, 0x38},
    {start_pool, 3437, 0x71},  {start_pool, 3438, 0x1d},  {start_pool, 3440, 0x38},
    {start_pool, 3474, 0x96},  {start_pool, 3475, 0x1d},  {start_pool, 3477, 0x38},
    {start_pool, 3511, 0xbb},  {start_pool, 3512, 0x1d},  {start_pool, 3514, 0x38},
    {start_pool, 3548, 0xe0},  {start_pool, 3549, 0x1d},  {start_pool, 3551, 0x38},
    {start_pool, 3585, 0x05},  {start_pool, 3586, 0x1e},  {start_pool, 3588, 0x38},
    {start_pool, 3622, 0x2a},  {start_pool, 3623, 0x1e},  {start_pool, 3625, 0x38},
    {start_pool, 3659, 0x4f},  {start_pool, 3660, 0x1e},  {start_pool, 3662, 0x38},
    {start_pool, 3696, 0x74},  {start_pool, 3697, 0x1e},  {start_pool, 3699, 0x38},
    {start_pool, 3733, 0x99},  {start_pool, 3734, 0x1e},  {start_pool, 3736, 0x38},
    {start_pool, 3770, 0xbe},  {start_pool, 3771, 0x1e},  {start_pool, 3773, 0x38},
    {start_pool, 3807, 0xe3},  {start_pool, 3808, 0x1e},  {start_pool, 3810, 0x38},
    {start_pool, 3844, 0x08},  {start_pool, 3845, 0x1f},  {start_pool, 3847, 0x38},
    {start_pool, 3881, 0x2d},  {start_pool, 3882, 0x1f},  {start_pool, 3884, 0x38},
    {start_pool, 3918, 0x52},  {start_pool, 3919, 0x1f},  {start_pool, 3921, 0x38},
    {start_pool, 3955, 0x77},  {start_pool, 3956, 0x1f},  {start_pool, 3958, 0x38},
    {start_pool, 3992, 0x9c},  {start_pool, 3993, 0x1f},  {start_pool, 3995, 0x38},
    {start_pool, 4029, 0xc1},  {start_pool, 4030, 0x1f},  {start_pool, 4032, 0x38},
    {start_pool, 4066, 0xe6},  {start_pool, 4067, 0x1f},  {start_pool, 4069, 0x38},
    {start_pool, 4103, 0x0b},  {start_pool, 4104, 0x20},  {start_pool, 4106, 0x38},
    {start_pool, 4140, 0x30},  {start_pool, 4141, 0x20},  {start_pool, 4143, 0x38},
    {start_pool, 4177, 0x55},  {start_pool, 4178, 0x20},  {start_pool, 4180, 0x38},
    {start_pool, 4214, 0x7a},  {start_pool, 4215, 0x20},  {start_pool, 4217, 0x38},
    {start_pool, 4251, 0x9f},  {start_pool, 4252, 0x20},  {start_pool, 4254, 0x38},
    {start_pool, 4288, 0xc4},  {start_pool, 4289, 0x20},  {start_pool, 4291, 0x38},
    {start_pool, 4325, 0xe9},  {start_pool, 4326, 0x20},  {start_pool, 4328, 0x38},
    {start_pool, 4362, 0x0e},  {start_pool, 4363, 0x21},  {start_pool, 4365, 0x38},
    {start_pool, 4399, 0x33},  {start_pool, 4400, 0x21},  {start_pool, 4402, 0x38},
    {start_pool, 4436, 0x58},  {start_pool, 4437, 0x21},  {start_pool, 4439, 0x38},
    {start_pool, 4473, 0x7d},  {start_pool, 4474, 0x21},  {start_pool, 4476, 0x38},
    {start_pool, 4510, 0xa2},  {start_pool, 4511, 0x21},  {start_pool, 4513, 0x38},
    {start_pool, 4547, 0xc7},  {start_pool, 4548, 0x21},  {start_pool, 4550, 0x38},
    {start_pool, 4584, 0xec},  {start_pool, 4585, 0x21},  {start_pool, 4587, 0x38},
    {start_pool, 4621, 0x11},  {start_pool, 4622, 0x22},  {start_pool, 4624, 0x38},
    {start_pool, 4658, 0x36},  {start_pool, 4659, 0x22},  {start_pool, 4661, 0x38},
    {start_pool, 4695, 0x5b},  {start_pool, 4696, 0x22},  {start_pool, 4698, 0x38},
    {start_pool, 4732, 0x80},  {start_pool, 4733, 0x22},  {start_pool, 4735, 0x38},
    {start_pool, 4769, 0xa5},  {start_pool, 4770, 0x22},  {start_pool, 4772, 0x38},
    {start_pool, 4806, 0xca},  {start_pool, 4807, 0x22},  {start_pool, 4809, 0x38},
    {start_pool, 4843, 0xef},  {start_pool, 4844, 0x22},  {start_pool, 4846, 0x38},
    {start_pool, 4880, 0x14},  {start_pool, 4881, 0x23},  {start_pool, 4883, 0x38},
    {start_pool, 4917, 0x39},  {start_pool, 4918, 0x23},  {start_pool, 4920, 0x38},
    {start_pool, 4954, 0x5e},  {start_pool, 4955, 0x23},  {start_pool, 4957, 0x38},
    {start_pool, 4991, 0x83},  {start_pool, 4992, 0x23},  {start_pool, 4994, 0x38},
    {start_pool, 5028, 0xa8},  {start_pool, 5029, 0x23},  {start_pool, 5031, 0x38},
    {start_pool, 5065, 0xcd},  {start_pool, 5066, 0x23},  {start_pool, 5068, 0x38},
    {start_pool, 5102, 0xf2},  {start_pool, 5103, 0x23},  {start_pool, 5105, 0x38},
    {start_pool, 5139, 0x17},  {start_pool, 5140, 0x24},  {start_pool, 5142, 0x38},
    {start_pool, 5176, 0x3c},  {start_pool, 5177, 0x24},  {start_pool, 5179, 0x38},
    {start_pool, 5213, 0x61},  {start_pool, 5214, 0x24},  {start_pool, 5216, 0x38},
    {start_pool, 5250, 0x86},  {start_pool, 5251, 0x24},  {start_pool, 5253, 0x38},
    {start_pool, 5287, 0xab},  {start_pool, 5288, 0x24},  {start_pool, 5290, 0x38},
    {start_pool, 5324, 0xd0},  {start_pool, 5325, 0x24},  {start_pool, 5327, 0x38},
    {start_pool, 5361, 0xf5},  {start_pool, 5362, 0x24},  {start_pool, 5364, 0x38},
    {start_pool, 5398, 0x1a},  {start_pool, 5399, 0x25},  {start_pool, 5401, 0x38},
    {start_pool, 5435, 0x3f},  {start_pool, 5436, 0x25},  {start_pool, 5438, 0x38},
    {start_pool, 5472, 0x64},  {start_pool, 5473, 0x25},  {start_pool, 5475, 0x38},
    {start_pool, 5509, 0x89},  {start_pool, 5510, 0x25},  {start_pool, 5512, 0x38},
    {start_pool, 5546, 0xae},  {start_pool, 5547, 0x25},  {start_pool, 5549, 0x38},
    {start_pool, 5583, 0xd3},  {start_pool, 5584, 0x25},  {start_pool, 5586, 0x38},
    {start_pool, 5620, 0xf8},  {start_pool, 5621, 0x25},  {start_pool, 5623, 0x38},
    {start_pool, 5657, 0x1d},  {start_pool, 5658, 0x26},  {start_pool, 5660, 0x38},
    {start_pool, 5694, 0x42},  {start_pool, 5695, 0x26},  {start_pool, 5697, 0x38},
    {start_pool, 5731, 0x67},  {start_pool, 5732, 0x26},  {start_pool, 5734, 0x38},
    {start_pool, 5768, 0x8c},  {start_pool, 5769, 0x26},  {start_pool, 5771, 0x38},
    {start_pool, 5805, 0xb1},  {start_pool, 5806, 0x26},  {start_pool, 5808, 0x38},
    {start_pool, 5842, 0xd6},  {start_pool, 5843, 0x26},  {start_pool, 5845, 0x38},
    {start_pool, 5879, 0xfb},  {start_pool, 5880, 0x26},  {start_pool, 5882, 0x38},
    {start_pool, 5916, 0x20},  {start_pool, 5917, 0x27},  {start_pool, 5919, 0x38},
    {start_pool, 5953, 0x45},  {start_pool, 5954, 0x27},  {start_pool, 5956, 0x38},
    {start_pool, 5990, 0x6a},  {start_pool, 5991, 0x27},  {start_pool, 5993, 0x38},
    {start_pool, 6027, 0x8f},  {start_pool, 6028, 0x27},  {start_pool, 6030, 0x38},
    {start_pool, 6064, 0xb4},  {start_pool, 6065, 0x27},  {start_pool, 6067, 0x38},
    {start_pool, 6101, 0xd9},  {start_pool, 6102, 0x27},  {start_pool, 6104, 0x38},
    {start_pool, 6138, 0xfe},  {start_pool, 6139, 0x27},  {start_pool, 6141, 0x38},
    {start_pool, 6175, 0x23},  {start_pool, 6176, 0x28},  {start_pool, 6178, 0x38},
    {start_pool, 6212, 0x48},  {start_pool, 6213, 0x28},  {start_pool, 6215, 0x38},
    {start_pool, 6249, 0x6d},  {start_pool, 6250, 0x28},  {start_pool, 6252, 0x38},
    {start_pool, 6286, 0x92},  {start_pool, 6287, 0x28},  {start_pool, 6289, 0x38},
    {start_pool, 6323, 0xb7},  {start_pool, 6324, 0x28},  {start_pool, 6326, 0x38},
    {start_pool, 6360, 0xdc},  {start_pool, 6361, 0x28},  {start_pool, 6363, 0x38},
    {start_pool, 6397, 0x01},  {start_pool, 6398, 0x29},  {start_pool, 6400, 0x38},
    {start_pool, 6434, 0x26},  {start_pool, 6435, 0x29},  {start_pool, 6437, 0x38},
    {start_pool, 6471, 0x4b},  {start_pool, 6472, 0x29},  {start_pool, 6474, 0x38},
    {start_pool, 6508, 0x70},  {start_pool, 6509, 0x29},  {start_pool, 6511, 0x38},
    {start_pool, 6545, 0x95},  {start_pool, 6546, 0x29},  {start_pool, 6548, 0x38},
    {start_pool, 6582, 0xba},  {start_pool, 6583, 0x29},  {start_pool, 6585, 0x38},
    {start_pool, 6619, 0xdf},  {start_pool, 6620, 0x29},  {start_pool, 6622, 0x38},
    {start_pool, 6656, 0x04},  {start_pool, 6657, 0x2a},  {start_pool, 6659, 0x38},
    {start_pool, 6693, 0x29},  {start_pool, 6694, 0x2a},  {start_pool, 6696, 0x38},
    {start_pool, 6730, 0x4e},  {start_pool, 6731, 0x2a},  {start_pool, 6733, 0x38},
    {start_pool, 6767, 0x73},  {start_pool, 6768, 0x2a},  {start_pool, 6770, 0x38},
    {start_pool, 6804, 0x98},  {start_pool, 6805, 0x2a},  {start_pool, 6807, 0x38},
    {start_pool, 6841, 0xbd},  {start_pool, 6842, 0x2a},  {start_pool, 6844, 0x38},
    {start_pool, 6878, 0xe2},  {start_pool, 6879, 0x2a},  {start_pool, 6881, 0x38},
    {start_pool, 6915, 0x07},  {start_pool, 6916, 0x2b},  {start_pool, 6918, 0x38},
    {start_pool, 6952, 0x2c},  {start_pool, 6953, 0x2b},  {start_pool, 6955, 0x38},
    {start_pool, 6989, 0x51},  {start_pool, 6990, 0x2b},  {start_pool, 6992, 0x38},
    {start_pool, 7026, 0x76},  {start_pool, 7027, 0x2b},  {start_pool, 7029, 0x38},
    {start_pool, 7063, 0x9b},  {start_pool, 7064, 0x2b},  {start_pool, 7066, 0x38},
    {start_pool, 7100, 0xc0},  {start_pool, 7101, 0x2b},  {start_pool, 7103, 0x38},
    {start_pool, 7137, 0xe5},  {start_pool, 7138, 0x2b},  {start_pool, 7140, 0x38},
    {start_pool, 7174, 0x0a},  {start_pool, 7175, 0x2c},  {start_pool, 7177, 0x38},
    {start_pool, 7211, 0x2f},  {start_pool, 7212, 0x2c},  {start_pool, 7214, 0x38},
    {start_pool, 7248, 0x54},  {start_pool, 7249, 0x2c},  {start_pool, 7251, 0x38},
    {start_pool, 7285, 0x79},  {start_pool, 7286, 0x2c},  {start_pool, 7288, 0x38},
    {start_pool, 7322, 0x9e},  {start_pool, 7323, 0x2c},  {start_pool, 7325, 0x38},
    {start_pool, 7359, 0xc3},  {start_pool, 7360, 0x2c},  {start_pool, 7362, 0x38},
    {start_pool, 7396, 0xe8},  {start_pool, 7397, 0x2c},  {start_pool, 7399, 0x38},
    {start_pool, 7433, 0x0d},  {start_pool, 7434, 0x2d},  {start_pool, 7436, 0x38},
    {start_pool, 7470, 0x32},  {start_pool, 7471, 0x2d},  {start_pool, 7473, 0x38},
    {start_pool, 7507, 0x57},  {start_pool, 7508, 0x2d},  {start_pool, 7510, 0x38},
    {start_pool, 7544, 0x7c},  {start_pool, 7545, 0x2d},  {start_pool, 7547, 0x38},
    {start_pool, 7581, 0xa1},  {start_pool, 7582, 0x2d},  {start_pool, 7584, 0x38},
    {start_pool, 7618, 0xc6},  {start_pool, 7619, 0x2d},  {start_pool, 7621, 0x38},
    {start_pool, 7655, 0xeb},  {start_pool, 7656, 0x2d},  {start_pool, 7658, 0x38},
    {start_pool, 7692, 0x10},  {start_pool, 7693, 0x2e},  {start_pool, 7695, 0x38},
    {start_pool, 7729, 0x35},  {start_pool, 7730, 0x2e},  {start_pool, 7732, 0x38},
    {start_pool, 7766, 0x5a},  {start_pool, 7767, 0x2e},  {start_pool, 7769, 0x38},
    {start_pool, 7803, 0x7f},  {start_pool, 7804, 0x2e},  {start_pool, 7806, 0x38},
    {start_pool, 7840, 0xa4},  {start_pool, 7841, 0x2e},  {start_pool, 7843, 0x38},
    {start_pool, 7877, 0xc9},  {start_pool, 7878, 0x2e},  {start_pool, 7880, 0x38},
    {start_pool, 7914, 0xee},  {start_pool, 7915, 0x2e},  {start_pool, 7917, 0x38},
    {start_pool, 7951, 0x13},  {start_pool, 7952, 0x2f},  {start_pool, 7954, 0x38},
    {start_pool, 7988, 0x38},  {start_pool, 7989, 0x2f},  {start_pool, 7991, 0x38},
    {start_pool, 8025, 0x5d},  {start_pool, 8026, 0x2f},  {start_pool, 8028, 0x38},
    {start_pool, 8062, 0x82},  {start_pool, 8063, 0x2f},  {start_pool, 8065, 0x38},
    {start_pool, 8099, 0xa7},  {start_pool, 8100, 0x2f},  {start_pool, 8102, 0x38},
    {start_pool, 8136, 0xcc},  {start_pool, 8137, 0x2f},  {start_pool, 8139, 0x38},
    {start_pool, 8173, 0xf1},  {start_pool, 8174, 0x2f},  {start_pool, 8176, 0x38},
    {start_pool, 8210, 0x16},  {start_pool, 8211, 0x30},  {start_pool, 8213, 0x38},
    {start_pool, 8247, 0x3b},  {start_pool, 8248, 0x30},  {start_pool, 8250, 0x38},
    {start_pool, 8284, 0x60},  {start_pool, 8285, 0x30},  {start_pool, 8287, 0x38},
    {start_pool, 8321, 0x85},  {start_pool, 8322, 0x30},  {start_pool, 8324, 0x38},
    {start_pool, 8358, 0xaa},  {start_pool, 8359, 0x30},  {start_pool, 8361, 0x38},
    {start_pool, 8395, 0xcf},  {start_pool, 8396, 0x30},  {start_pool, 8398, 0x38},
    {start_pool, 8432, 0xf4},  {start_pool, 8433, 0x30},  {start_pool, 8435, 0x38},
    {start_pool, 8469, 0x19},  {start_pool, 8470, 0x31},  {start_pool, 8472, 0x38},
    {start_pool, 8506, 0x3e},  {start_pool, 8507, 0x31},  {start_pool, 8509, 0x38},
    {start_pool, 8543, 0x63},  {start_pool, 8544, 0x31},  {start_pool, 8546, 0x38},
    {start_pool, 8580, 0x88},  {start_pool, 8581, 0x31},  {start_pool, 8583, 0x38},
    {start_pool, 8617, 0xad},  {start_pool, 8618, 0x31},  {start_pool, 8620, 0x38},
    {start_pool, 8654, 0xd2},  {start_pool, 8655, 0x31},  {start_pool, 8657, 0x38},
    {start_pool, 8691, 0xf7},  {start_pool, 8692, 0x31},  {start_pool, 8694, 0x38},
    {start_pool, 8728, 0x1c},  {start_pool, 8729, 0x32},  {start_pool, 8731, 0x38},
    {start_pool, 8765, 0x41},  {start_pool, 8766, 0x32},  {start_pool, 8768, 0x38},
    {start_pool, 8802, 0x66},  {start_pool, 8803, 0x32},  {start_pool, 8805, 0x38},
    {start_pool, 8839, 0x8b},  {start_pool, 8840, 0x32},  {start_pool, 8842, 0x38},
    {start_pool, 8876, 0xb0},  {start_pool, 8877, 0x32},  {start_pool, 8879, 0x38},
    {start_pool, 8913, 0xd5},  {start_pool, 8914, 0x32},  {start_pool, 8916, 0x38},
    {start_pool, 8950, 0xfa},  {start_pool, 8951, 0x32},  {start_pool, 8953, 0x38},
    {start_pool, 8987, 0x1f},  {start_pool, 8988, 0x33},  {start_pool, 8990, 0x38},
    {start_pool, 9024, 0x44},  {start_pool, 9025, 0x33},  {start_pool, 9027, 0x38},
    {start_pool, 9061, 0x69},  {start_pool, 9062, 0x33},  {start_pool, 9064, 0x38},
    {start_pool, 9098, 0x8e},  {start_pool, 9099, 0x33},  {start_pool, 9101, 0x38},
    {start_pool, 9135, 0xb3},  {start_pool, 9136, 0x33},  {start_pool, 9138, 0x38},
    {start_pool, 9172, 0xd8},  {start_pool, 9173, 0x33},  {start_pool, 9175, 0x38},
    {start_pool, 9209, 0xfd},  {start_pool, 9210, 0x33},  {start_pool, 9212, 0x38},
    {start_pool, 9246, 0x22},  {start_pool, 9247, 0x34},  {start_pool, 9249, 0x38},
    {start_pool, 9283, 0x47},  {start_pool, 9284, 0x34},  {start_pool, 9286, 0x38},
    {start_pool, 9320, 0x6c},  {start_pool, 9321, 0x34},  {start_pool, 9323, 0x38},
    {start_pool, 9357, 0x91},  {start_pool, 9358, 0x34},  {start_pool, 9360, 0x38},
    {start_pool, 9394, 0xb6},  {start_pool, 9395, 0x34},  {start_pool, 9397, 0x38},
    {start_pool, 9431, 0xdb},  {start_pool, 9432, 0x34},  {start_pool, 9434, 0x38},
    {start_pool, 9469, 0x35},  {start_pool, 9471, 0x38},  {start_pool, 9505, 0x25},
    {start_pool, 9506, 0x35},  {start_pool, 9508, 0x38},  {start_pool, 9542, 0x4a},
    {start_pool, 9543, 0x35},  {start_pool, 9545, 0x38},  {start_pool, 9579, 0x6f},
    {start_pool, 9580, 0x35},  {start_pool, 9582, 0x38},  {start_pool, 9616, 0x94},
    {start_pool, 9617, 0x35},  {start_pool, 9619, 0x38},  {start_pool, 9653, 0xb9},
    {start_pool, 9654, 0x35},  {start_pool, 9656, 0x38},  {start_pool, 9690, 0xde},
    {start_pool, 9691, 0x35},  {start_pool, 9693, 0x38},  {start_pool, 9727, 0x03},
    {start_pool, 9728, 0x36},  {start_pool, 9730, 0x38},  {start_pool, 9764, 0x28},
    {start_pool, 9765, 0x36},  {start_pool, 9767, 0x38},  {start_pool, 9801, 0x4d},
    {start_pool, 9802, 0x36},  {start_pool, 9804, 0x38},  {start_pool, 9838, 0x72},
    {start_pool, 9839, 0x36},  {start_pool, 9841, 0x38},  {start_pool, 9875, 0x97},
    {start_pool, 9876, 0x36},  {start_pool, 9878, 0x38},  {start_pool, 9912, 0xbc},
    {start_pool, 9913, 0x36},  {start_pool, 9915, 0x38},  {start_pool, 9949, 0xe1},
    {start_pool, 9950, 0x36},  {start_pool, 9952, 0x38},  {start_pool, 9986, 0x06},
    {start_pool, 9987, 0x37},  {start_pool, 9989, 0x38},  {start_pool, 10023, 0x2b},
    {start_pool, 10024, 0x37}, {start_pool, 10026, 0x38}, {start_pool, 10060, 0x50},
    {start_pool, 10061, 0x37}, {start_pool, 10063, 0x38}, {start_pool, 10097, 0x75},
    {start_pool, 10098, 0x37}, {start_pool, 10100, 0x38}, {start_pool, 10134, 0x9a},
    {start_pool, 10135, 0x37}, {start_pool, 10137, 0x38}, {start_pool, 10171, 0xbf},
    {start_pool, 10172, 0x37}, {start_pool, 10174, 0x38}, {start_pool, 10208, 0xe4},
    {start_pool, 10209, 0x37}, {start_pool, 10211, 0x38}, {start_pool, 10245, 0x09},
    {start_pool, 10246, 0x38}, {start_pool, 10248, 0x38}, {start_pool, 10282, 0x2e},
    {start_pool, 10283, 0x38}, {start_pool, 10285, 0x38}, {start_pool, 10319, 0x53},
    {start_pool, 10320, 0x38}, {start_pool, 10322, 0x38}, {start_pool, 10356, 0x78},
    {start_pool, 10357, 0x38}, {start_pool, 10359, 0x38}, {start_pool, 10393, 0x9d},
    {start_pool, 10394, 0x38}, {start_pool, 10396, 0x38}, {start_pool, 10430, 0xc2},
    {start_pool, 10431, 0x38}, {start_pool, 10433, 0x38}, {start_pool, 10467, 0xe7},
    {start_pool, 10468, 0x38}, {start_pool, 10470, 0x38}, {start_pool, 10504, 0x0c},
    {start_pool, 10505, 0x39}, {start_pool, 10507, 0x38}, {start_pool, 10541, 0x31},
    {start_pool, 10542, 0x39}, {start_pool, 10544, 0x38}, {start_pool, 10578, 0x56},
    {start_pool, 10579, 0x39}, {start_pool, 10581, 0x38}, {start_pool, 10615, 0x7b},
    {start_pool, 10616, 0x39}, {start_pool, 10618, 0x38}, {start_pool, 10652, 0xa0},
    {start_pool, 10653, 0x39}, {start_pool, 10655, 0x38}, {start_pool, 10689, 0xc5},
    {start_pool, 10690, 0x39}, {start_pool, 10692, 0x38}, {start_pool, 10726, 0xea},
    {start_pool, 10727, 0x39}, {start_pool, 10729, 0x38}, {start_pool, 10763, 0x0f},
    {start_pool, 10764, 0x3a}, {start_pool, 10766, 0x38}, {start_pool, 10800, 0x34},
    {start_pool, 10801, 0x3a}, {start_pool, 10803, 0x38}, {start_pool, 10837, 0x59},
    {start_pool, 10838, 0x3a}, {start_pool, 10840, 0x38}, {start_pool, 10874, 0x7e},
    {start_pool, 10875, 0x3a}, {start_pool, 10877, 0x38}, {start_pool, 10911, 0xa3},
    {start_pool, 10912, 0x3a}, {start_pool, 10914, 0x38}, {start_pool, 10948, 0xc8},
    {start_pool, 10949, 0x3a}, {start_pool, 10951, 0x38}, {start_pool, 10985, 0xed},
    {start_pool, 10986, 0x3a}, {start_pool, 10988, 0x38}, {start_pool, 11022, 0x12},
    {start_pool, 11023, 0x3b}, {start_pool, 11025, 0x38}, {start_pool, 11059, 0x37},
    {start_pool, 11060, 0x3b}, {start_pool, 11062, 0x38}, {start_pool, 11096, 0x00},
    {start_pool, 11100, 0x00}, {start_pool, 11105, 0x10}, {start_pool, 11107, 0x38},
    {start_pool, 11108, 0xa0}, {start_pool, 11109, 0x86}, {start_pool, 11110, 0x01},
    {start_pool, 11112, 0x00}, {start_pool, 11113, 0x3f}, {start_pool, 11115, 0x38},
    {start_pool, 11116, 0x00}, {start_pool, 11117, 0x3f}, {start_pool, 11119, 0x38},
    {start_pool, 11120, 0x00}, {start_pool, 11124, 0x00}, {start_pool, 11520, 0x00},
    {start_pool, 11524, 0x00}, {start_pool, 11832, 0x00}, {start_cache, 0, 0x00},
    {start_cache, 4, 0xa0},    {start_cache, 5, 0x86},    {start_cache, 6, 0x01},
};

enum StartCalled : uint8_t { start_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StartCall {
    StartCalled called{};
    uint8_t argument_count{};
    StartRef arguments[2]{};
    StartRef result{};
};

inline constexpr StartCall start_calls[] = {
    {start_calls_allocate, 2, {{-3, 0}, {-1, 100000}}, {start_cache, 0}},
};

// End of reference cases zxrjnwwzhs.
// Reference cases, generated: set vygkyqswvj, 3 cases. Do not edit by hand.
enum TakeBuffer : int8_t { take_pool };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TakeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TakeCase {
    TakeRef pool_ref{};
    TakeRef pool_active{};
    TakeRef pool_free_head{};
    TakeRef pool_next{};
    TakeRef result{};
    /// Index into take_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr TakeCase take_cases[] = {
    {{take_pool, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0, 0},
    {{take_pool, 0}, {take_pool, 74}, {take_pool, 0}, {take_pool, 37}, {take_pool, 0}, 0, 3},
    {{take_pool, 0}, {-1, 0}, {take_pool, 0}, {-1, 0}, {take_pool, 0}, 3, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TakeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr TakeChange take_changes[] = {
    {take_pool, 33, 0x4a},
    {take_pool, 11100, 0x00},
    {take_pool, 11104, 0x25},
    {take_pool, 11101, 0x10},
    {take_pool, 11103, 0x38},
    {take_pool, 11105, 0x00},
    {take_pool, 11107, 0x00},
};

// End of reference cases vygkyqswvj.
// Reference cases, generated: set wgtrgppqzg, 4 cases. Do not edit by hand.
enum UnloadBuffer : int8_t { unload_table, unload_names, unload_arrays };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnloadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UnloadCase {
    UnloadRef table_name_a{};
    int32_t table_count_a{};
    UnloadRef table_array_a{};
    UnloadRef table_name_b{};
    int32_t table_count_b{};
    UnloadRef table_array_b{};
    UnloadRef classes{};
    int32_t count{};
    bool count_written{};
    int32_t count_after{};
    /// Index into unload_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UnloadCase unload_cases[] = {
    {{unload_names, 0},
     0,
     {unload_arrays, 0},
     {unload_names, 8},
     0,
     {unload_arrays, 8},
     {-1, 0},
     0,
     false,
     0,
     0,
     0},
    {{unload_names, 0},
     0,
     {unload_arrays, 0},
     {unload_names, 8},
     0,
     {unload_arrays, 8},
     {unload_table, 0},
     -1,
     true,
     0,
     0,
     1},
    {{unload_names, 8},
     0,
     {unload_arrays, 0},
     {unload_names, 0},
     0,
     {unload_arrays, 8},
     {unload_table, 0},
     2,
     true,
     0,
     1,
     5},
    {{unload_names, 0},
     0,
     {unload_arrays, 8},
     {unload_names, 8},
     0,
     {unload_arrays, 0},
     {unload_table, 0},
     2,
     true,
     0,
     6,
     5},
};

enum UnloadCalled : uint8_t { unload_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UnloadCall {
    UnloadCalled called{};
    uint8_t argument_count{};
    UnloadRef arguments[1]{};
    UnloadRef result{};
};

inline constexpr UnloadCall unload_calls[] = {
    {unload_calls_release, 1, {{unload_table, 0}}, {-1, 0}},
    {unload_calls_release, 1, {{unload_names, 8}}, {-1, 0}},
    {unload_calls_release, 1, {{unload_arrays, 0}}, {-1, 0}},
    {unload_calls_release, 1, {{unload_names, 0}}, {-1, 0}},
    {unload_calls_release, 1, {{unload_arrays, 8}}, {-1, 0}},
    {unload_calls_release, 1, {{unload_table, 0}}, {-1, 0}},
    {unload_calls_release, 1, {{unload_names, 0}}, {-1, 0}},
    {unload_calls_release, 1, {{unload_arrays, 8}}, {-1, 0}},
    {unload_calls_release, 1, {{unload_names, 8}}, {-1, 0}},
    {unload_calls_release, 1, {{unload_arrays, 0}}, {-1, 0}},
    {unload_calls_release, 1, {{unload_table, 0}}, {-1, 0}},
};

// End of reference cases wgtrgppqzg.
// Reference cases, generated: set spyrnvjggz, 4 cases. Do not edit by hand.
enum VelocityBuffer : int8_t { velocity_particle, velocity_unit, velocity_point, velocity_seq };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VelocityRef {
    int8_t buffer{};
    int64_t offset{};
};

struct VelocityCase {
    VelocityRef particle_ref{};
    VelocityRef unit_ref{};
    VelocityRef point_ref{};
    int32_t speed{};
    int32_t span{};
    VelocityRef seq_ref{};
    uint8_t flag{};
    int32_t particle_y{};
    int32_t particle_step{};
    int32_t particle_limit{};
    VelocityRef particle_sequence{};
    uint16_t particle_time{};
    int32_t unit_height{};
    VelocityRef unit_definition{};
    int32_t point_x{};
    int32_t point_y{};
    int32_t point_z{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    VelocityRef result{};
    /// Index into velocity_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr VelocityCase velocity_cases[] = {
    {{velocity_particle, 0},
     {velocity_unit, 0},
     {velocity_point, 0},
     17,
     33,
     {velocity_seq, 0},
     0u,
     0,
     0,
     0,
     {-1, 0},
     0u,
     45,
     {-1, 0},
     -12,
     5,
     39103,
     2u,
     3u,
     987u,
     12u,
     5u,
     {velocity_particle, 0},
     0,
     18},
    {{velocity_particle, 0},
     {velocity_unit, 0},
     {velocity_point, 0},
     23,
     49,
     {velocity_seq, 0},
     1u,
     0,
     0,
     0,
     {-1, 0},
     0u,
     32,
     {-1, 0},
     -12,
     7,
     39103,
     2u,
     3u,
     987u,
     12u,
     5u,
     {velocity_particle, 0},
     18,
     15},
    {{velocity_particle, 0},
     {velocity_unit, 0},
     {velocity_point, 0},
     5,
     1,
     {velocity_seq, 0},
     2u,
     0,
     0,
     0,
     {-1, 0},
     0u,
     2147483647,
     {-1, 0},
     -12,
     3,
     39103,
     2u,
     3u,
     987u,
     12u,
     5u,
     {velocity_particle, 0},
     33,
     15},
    {{velocity_particle, 0},
     {velocity_unit, 0},
     {velocity_point, 0},
     (-2147483647 - 1),
     4,
     {velocity_seq, 0},
     0u,
     0,
     0,
     0,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     -12,
     2147483647,
     39103,
     2u,
     3u,
     987u,
     12u,
     5u,
     {velocity_particle, 0},
     48,
     19},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct VelocityChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr VelocityChange velocity_changes[] = {
    {velocity_particle, 1, 0x11},  {velocity_particle, 3, 0x38},  {velocity_particle, 4, 0xf4},
    {velocity_particle, 5, 0xff},  {velocity_particle, 6, 0xff},  {velocity_particle, 7, 0xff},
    {velocity_particle, 8, 0x26},  {velocity_particle, 12, 0xbf}, {velocity_particle, 13, 0x98},
    {velocity_particle, 16, 0xef}, {velocity_particle, 17, 0xff}, {velocity_particle, 18, 0xff},
    {velocity_particle, 19, 0xff}, {velocity_particle, 20, 0x05}, {velocity_particle, 26, 0x0c},
    {velocity_particle, 28, 0x03}, {velocity_particle, 33, 0x14}, {velocity_particle, 35, 0x38},
    {velocity_particle, 1, 0x11},  {velocity_particle, 3, 0x38},  {velocity_particle, 4, 0xf4},
    {velocity_particle, 5, 0xff},  {velocity_particle, 6, 0xff},  {velocity_particle, 7, 0xff},
    {velocity_particle, 8, 0x07},  {velocity_particle, 12, 0xbf}, {velocity_particle, 13, 0x98},
    {velocity_particle, 16, 0x17}, {velocity_particle, 20, 0x51}, {velocity_particle, 26, 0x0c},
    {velocity_particle, 28, 0x03}, {velocity_particle, 33, 0x14}, {velocity_particle, 35, 0x38},
    {velocity_particle, 1, 0x11},  {velocity_particle, 3, 0x38},  {velocity_particle, 4, 0xf4},
    {velocity_particle, 5, 0xff},  {velocity_particle, 6, 0xff},  {velocity_particle, 7, 0xff},
    {velocity_particle, 8, 0x03},  {velocity_particle, 12, 0xbf}, {velocity_particle, 13, 0x98},
    {velocity_particle, 16, 0x05}, {velocity_particle, 23, 0x80}, {velocity_particle, 26, 0x0c},
    {velocity_particle, 28, 0x03}, {velocity_particle, 33, 0x14}, {velocity_particle, 35, 0x38},
    {velocity_particle, 1, 0x11},  {velocity_particle, 3, 0x38},  {velocity_particle, 4, 0xf4},
    {velocity_particle, 5, 0xff},  {velocity_particle, 6, 0xff},  {velocity_particle, 7, 0xff},
    {velocity_particle, 8, 0x03},  {velocity_particle, 11, 0x80}, {velocity_particle, 12, 0xbf},
    {velocity_particle, 13, 0x98}, {velocity_particle, 19, 0x80}, {velocity_particle, 20, 0xff},
    {velocity_particle, 21, 0xff}, {velocity_particle, 22, 0xff}, {velocity_particle, 23, 0x7f},
    {velocity_particle, 26, 0x0c}, {velocity_particle, 28, 0x03}, {velocity_particle, 33, 0x14},
    {velocity_particle, 35, 0x38},
};

// End of reference cases spyrnvjggz.
/// Buffer tokens in a case start at a common base, with a gap between records.
struct Buffers {
    std::vector<uint32_t> base{};

    explicit Buffers(std::initializer_list<uint32_t> sizes) {
        uint32_t next = 0x38001000;
        for (auto bytes : sizes) {
            base.push_back(next);
            next += (bytes + 271u) & ~255u;
        }
    }

    uint32_t operator()(auto ref) const {
        return (ref.buffer < 0 ? 0u : base.at(size_t(ref.buffer))) + uint32_t(ref.offset);
    }
};

/// Compare the entire record including unchanged fields.
template <class T>
void check_record(
    const auto& c, const auto& changes, int buffer, T before, const T& after, uint32_t start = 0
) {
    auto* bytes = reinterpret_cast<uint8_t*>(&before);
    for (auto i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto change = changes[i];
        if (change.buffer == buffer) {
            OA_CHECK(change.offset >= start && change.offset - start < sizeof(T));
            if (change.offset - start < sizeof(T))
                bytes[change.offset - start] = change.value;
        }
    }
    if (std::memcmp(&after, &before, sizeof(T)) != 0) {
        const auto* result = reinterpret_cast<const uint8_t*>(&after);
        for (size_t i = 0; i < sizeof(T); ++i) {
            if (result[i] == bytes[i])
                continue;
            std::fprintf(
                stderr,
                "buffer %d byte %zu got %u expected %u\n",
                buffer,
                i,
                unsigned(result[i]),
                unsigned(bytes[i])
            );
            OA_CHECK(result[i] == bytes[i]);
            break;
        }
    }
}

struct Drawing;

struct Pictures {

    uint32_t first{};
    Sequence sprite{};
    uint32_t second{};
    Sequence other{};
    std::vector<uint32_t> seen{};
    Drawing* drawing{};

    PictureHooks hooks() {
        return {this, [](void* context, oa_ref32 id) -> const Sequence& {
                    auto& p = *static_cast<Pictures*>(context);
                    p.seen.push_back(id);
                    OA_CHECK(id == p.first || id == p.second);
                    return id == p.first ? p.sprite : p.other;
                }};
    }
};

Sequence sequence(uint16_t frames, uint16_t repeat, uint16_t first, uint16_t next) {
    Sequence result{};
    result.frames.resize(frames);
    result.repeat_flags = repeat;
    result.frames[0].duration = first;
    result.frames[1].duration = next;
    return result;
}

Pictures pictures(const auto& c, uint32_t token) {
    return {token, sequence(c.seq_frames, c.seq_repeat, c.seq_duration, c.seq_second)};
}

// Reference cases, generated: set kgtyytxshp, 6 cases. Do not edit by hand.
enum AppendPictureBuffer : int8_t {
    append_picture_nodes,
    append_picture_seq,
    append_picture_origin
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AppendPictureRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AppendPictureCase {
    AppendPictureRef point{};
    AppendPictureRef art{};
    AppendPictureRef nodes_first{};
    AppendPictureRef nodes_last{};
    AppendPictureRef nodes_second{};
    AppendPictureRef nodes_prev{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint32_t seq_picture{};
    uint16_t seq_duration{};
    uint16_t seq_second{};
    int32_t origin_pos[3]{};
    AppendPictureRef head{};
    uint32_t count{};
    bool count_written{};
    uint32_t count_after{};
    /// Index into append_picture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into append_picture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AppendPictureCase append_picture_cases[] = {
    {{append_picture_origin, 0},
     {-1, 0},
     {append_picture_nodes, 0},
     {append_picture_nodes, 0},
     {-1, 0},
     {-1, 0},
     2u,
     0u,
     587u,
     1u,
     4u,
     {(-2147483647 - 1), 567, 2147483647},
     {append_picture_nodes, 0},
     0u,
     false,
     0,
     0,
     0,
     0,
     0},
    {{append_picture_origin, 0},
     {-1, 0},
     {append_picture_nodes, 32},
     {append_picture_nodes, 32},
     {append_picture_nodes, 0},
     {append_picture_nodes, 0},
     2u,
     1u,
     587u,
     2u,
     4u,
     {-2147483647, 567, 2147483646},
     {append_picture_nodes, 0},
     1u,
     false,
     0,
     0,
     0,
     0,
     0},
    {{append_picture_origin, 0},
     {append_picture_seq, 0},
     {append_picture_nodes, 0},
     {append_picture_nodes, 0},
     {-1, 0},
     {-1, 0},
     2u,
     0u,
     587u,
     7u,
     4u,
     {-2147483646, 567, 2147483645},
     {append_picture_nodes, 0},
     0u,
     true,
     1u,
     0,
     17,
     0,
     1},
    {{append_picture_origin, 0},
     {append_picture_seq, 0},
     {append_picture_nodes, 32},
     {append_picture_nodes, 32},
     {append_picture_nodes, 0},
     {append_picture_nodes, 0},
     2u,
     1u,
     587u,
     0u,
     4u,
     {-2147483645, 567, 2147483644},
     {append_picture_nodes, 0},
     1u,
     true,
     2u,
     17,
     18,
     1,
     1},
    {{append_picture_origin, 0},
     {append_picture_seq, 0},
     {append_picture_nodes, 0},
     {append_picture_nodes, 0},
     {-1, 0},
     {-1, 0},
     2u,
     4660u,
     587u,
     65535u,
     4u,
     {-2147483644, 567, 2147483643},
     {append_picture_nodes, 0},
     0u,
     true,
     1u,
     35,
     19,
     2,
     1},
    {{append_picture_origin, 0},
     {append_picture_seq, 0},
     {append_picture_nodes, 32},
     {append_picture_nodes, 32},
     {append_picture_nodes, 0},
     {append_picture_nodes, 0},
     2u,
     256u,
     587u,
     32768u,
     4u,
     {-2147483643, 567, 2147483642},
     {append_picture_nodes, 0},
     1u,
     true,
     2u,
     54,
     18,
     3,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AppendPictureChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AppendPictureChange append_picture_changes[] = {
    {append_picture_nodes, 0, 0x40},  {append_picture_nodes, 4, 0x40},
    {append_picture_nodes, 65, 0x10}, {append_picture_nodes, 67, 0x38},
    {append_picture_nodes, 69, 0x10}, {append_picture_nodes, 71, 0x38},
    {append_picture_nodes, 72, 0x02}, {append_picture_nodes, 75, 0x80},
    {append_picture_nodes, 76, 0x37}, {append_picture_nodes, 77, 0x02},
    {append_picture_nodes, 80, 0xfd}, {append_picture_nodes, 81, 0xff},
    {append_picture_nodes, 82, 0xff}, {append_picture_nodes, 83, 0x7f},
    {append_picture_nodes, 86, 0x07}, {append_picture_nodes, 93, 0x11},
    {append_picture_nodes, 95, 0x38}, {append_picture_nodes, 4, 0x40},
    {append_picture_nodes, 32, 0x40}, {append_picture_nodes, 65, 0x10},
    {append_picture_nodes, 67, 0x38}, {append_picture_nodes, 68, 0x20},
    {append_picture_nodes, 69, 0x10}, {append_picture_nodes, 71, 0x38},
    {append_picture_nodes, 72, 0x03}, {append_picture_nodes, 75, 0x80},
    {append_picture_nodes, 76, 0x37}, {append_picture_nodes, 77, 0x02},
    {append_picture_nodes, 80, 0xfc}, {append_picture_nodes, 81, 0xff},
    {append_picture_nodes, 82, 0xff}, {append_picture_nodes, 83, 0x7f},
    {append_picture_nodes, 88, 0x01}, {append_picture_nodes, 93, 0x11},
    {append_picture_nodes, 95, 0x38}, {append_picture_nodes, 0, 0x40},
    {append_picture_nodes, 4, 0x40},  {append_picture_nodes, 65, 0x10},
    {append_picture_nodes, 67, 0x38}, {append_picture_nodes, 69, 0x10},
    {append_picture_nodes, 71, 0x38}, {append_picture_nodes, 72, 0x04},
    {append_picture_nodes, 75, 0x80}, {append_picture_nodes, 76, 0x37},
    {append_picture_nodes, 77, 0x02}, {append_picture_nodes, 80, 0xfb},
    {append_picture_nodes, 81, 0xff}, {append_picture_nodes, 82, 0xff},
    {append_picture_nodes, 83, 0x7f}, {append_picture_nodes, 86, 0xff},
    {append_picture_nodes, 87, 0xff}, {append_picture_nodes, 88, 0x34},
    {append_picture_nodes, 93, 0x11}, {append_picture_nodes, 95, 0x38},
    {append_picture_nodes, 4, 0x40},  {append_picture_nodes, 32, 0x40},
    {append_picture_nodes, 65, 0x10}, {append_picture_nodes, 67, 0x38},
    {append_picture_nodes, 68, 0x20}, {append_picture_nodes, 69, 0x10},
    {append_picture_nodes, 71, 0x38}, {append_picture_nodes, 72, 0x05},
    {append_picture_nodes, 75, 0x80}, {append_picture_nodes, 76, 0x37},
    {append_picture_nodes, 77, 0x02}, {append_picture_nodes, 80, 0xfa},
    {append_picture_nodes, 81, 0xff}, {append_picture_nodes, 82, 0xff},
    {append_picture_nodes, 83, 0x7f}, {append_picture_nodes, 87, 0x80},
    {append_picture_nodes, 93, 0x11}, {append_picture_nodes, 95, 0x38},
};

enum AppendPictureCalled : uint8_t { append_picture_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AppendPictureCall {
    AppendPictureCalled called{};
    uint8_t argument_count{};
    AppendPictureRef arguments[1]{};
    AppendPictureRef result{};
};

inline constexpr AppendPictureCall append_picture_calls[] = {
    {append_picture_calls_allocate, 1, {{-1, 32}}, {append_picture_nodes, 64}},
    {append_picture_calls_allocate, 1, {{-1, 32}}, {append_picture_nodes, 64}},
    {append_picture_calls_allocate, 1, {{-1, 32}}, {append_picture_nodes, 64}},
    {append_picture_calls_allocate, 1, {{-1, 32}}, {append_picture_nodes, 64}},
};
// End of reference cases kgtyytxshp.

void check_append_picture() {
    const Buffers b{96, 56, 12};
    for (const auto& c : append_picture_cases) {
        auto pics = pictures(c, b.base[append_picture_seq]);
        std::array<SpriteNode, 3> nodes{};
        nodes[0].next = b(c.nodes_first);
        nodes[0].previous = b(c.nodes_last);
        nodes[1].next = b(c.nodes_second);
        nodes[1].previous = b(c.nodes_prev);
        const auto before = nodes;
        std::array<oa_ref32, 2> spare{};
        if (c.call_count) {
            const auto& allocation = append_picture_calls[c.first_call];
            OA_CHECK(c.call_count == 1 && allocation.called == append_picture_calls_allocate);
            OA_CHECK(allocation.arguments[0].offset == sizeof(SpriteNode));
            spare[0] = b(allocation.result);
        }
        WorldSprites list{
            {b.base[append_picture_nodes], nodes}, b(c.head), c.count, spare, c.call_count
        };
        render_append_world_sprite(
            list, {c.origin_pos[0], c.origin_pos[1], c.origin_pos[2]}, b(c.art), pics.hooks()
        );
        check_record(c, append_picture_changes, append_picture_nodes, before, nodes);
        OA_CHECK(list.count == (c.count_written ? c.count_after : c.count));
        OA_CHECK(list.returned == 0 && pics.seen.size() == c.call_count);
        if (c.call_count) {
            render_clear_effects_on_leave(list);
            OA_CHECK(list.count == 0 && list.returned == c.count + 1);
            OA_CHECK(spare[list.returned - 1] == b(append_picture_calls[c.first_call].result));
        }
    }
}

void check_list(const auto& cases, const auto& changes, const auto& calls, auto run) {
    const Buffers b{96, 56};
    for (const auto& c : cases) {
        auto pics = pictures(c, b.base[1]);
        std::array<SpriteNode, 3> nodes{};
        nodes[0].next = b(c.nodes_first);
        nodes[0].previous = b(c.nodes_last);
        nodes[1].next = b(c.nodes_second);
        nodes[1].previous = b(c.nodes_prev);
        nodes[2].next = b(c.nodes_end);
        nodes[2].previous = b(c.nodes_back);
        nodes[1].sprite.cursor.sequence = b(c.nodes_a);
        nodes[2].sprite.cursor.sequence = b(c.nodes_b);
        nodes[1].sprite.cursor.remaining = c.nodes_time;
        nodes[2].sprite.cursor.frame = c.nodes_frame;
        const auto before = nodes;
        std::array<oa_ref32, 2> released{};
        WorldSprites list{{b.base[0], nodes}, b(c.head), c.count, released};
        run(list, pics.hooks());
        check_record(c, changes, 0, before, nodes);
        OA_CHECK(list.count == (c.count_written ? c.count_after : c.count));
        OA_CHECK(list.returned == c.call_count);
        for (size_t i = 0; i < c.call_count; ++i)
            OA_CHECK(released[i] == b(calls[c.first_call + i].arguments[0]));
    }
}

/// Check the changed cursors and the sequence visits in separate runs.
void check_plays(const auto& cases, bool separate = false) {
    const Buffers b{24, 8, 56, 95744, 56};
    for (const auto& c : cases) {
        KingdomsGame game{};
        game.anim_play_count = c.game_count;
        game.anim_play_list = b(c.game_list);
        auto pics = pictures(c, b.base[plays_seq]);
        pics.second = b.base[plays_other];
        pics.other = sequence(c.other_frames, c.other_repeat, c.other_duration, c.other_second);
        std::array<KingdomsFeatureCursor, 2> cursors{};
        cursors[0].sequence = b(c.plays_a);
        cursors[1].sequence = b(c.plays_b);
        const auto before = cursors;
        const oa_ref32 slots[] = {b(c.slots_one), b(c.slots_two)};

        struct Storage {
            oa_ref32 first;
            std::array<KingdomsFeatureCursor, 2>& entries;
        } storage{b.base[plays_plays], cursors};

        EffectRecords<KingdomsFeatureCursor> access{b.base[plays_plays], cursors};
        if (separate) {
            access.context = &storage;
            access.records = {};
            access.resolve = [](void* context, oa_ref32 link) -> KingdomsFeatureCursor& {
                const auto& table = *static_cast<Storage*>(context);
                return table.entries.at((link - table.first) / sizeof(KingdomsFeatureCursor));
            };
        }
        render_tick_anim_plays(game, {b.base[plays_slots], slots}, access, pics.hooks());
        if constexpr (requires { c.first_change; }) {
            check_record(c, plays_changes, plays_plays, before, cursors);
        } else {
            const auto visits = std::span(playvisits_calls).subspan(c.first_call, c.call_count);
            OA_CHECK(pics.seen.size() == visits.size());
            for (size_t i = 0; i < visits.size() && i < pics.seen.size(); ++i) {
                const auto cursor = visits[i].arguments[0];
                OA_CHECK(cursor.buffer == playvisits_plays);
                const auto offset = static_cast<size_t>(cursor.offset);
                OA_CHECK(offset % sizeof(KingdomsFeatureCursor) == 0);
                OA_CHECK(
                    pics.seen[i] == before.at(offset / sizeof(KingdomsFeatureCursor)).sequence
                );
            }
        }
        OA_CHECK(game.anim_play_count == c.game_count);
    }
}

// clang-format off
// Reference cases, generated: set jxqmnkkhzq, 22 cases. Do not edit by hand.
enum WorldNodesBuffer : int8_t { world_nodes_game, world_nodes_state, world_nodes_settings, world_nodes_los, world_nodes_grid, world_nodes_sentinel, world_nodes_a, world_nodes_b, world_nodes_c, world_nodes_frames };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WorldNodesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WorldNodesCase {
    const char* name{};
    int32_t game_left{};
    int32_t game_top{};
    int32_t game_width{};
    int32_t game_height{};
    uint8_t game_viewer{};
    WorldNodesRef game_los{};
    uint32_t game_pitch{};
    uint32_t game_rows{};
    WorldNodesRef game_grid{};
    WorldNodesRef state_option{};
    uint8_t settings_fog{};
    uint8_t los_cells[16]{};
    uint16_t grid_words[16]{};
    WorldNodesRef sentinel_first{};
    WorldNodesRef a_next{};
    int32_t a_position[3]{};
    uint16_t a_frame{};
    WorldNodesRef a_sequence{};
    WorldNodesRef b_next{};
    int32_t b_position[3]{};
    uint16_t b_frame{};
    WorldNodesRef b_sequence{};
    WorldNodesRef c_next{};
    int32_t c_position[3]{};
    uint16_t c_frame{};
    WorldNodesRef c_sequence{};
    uint32_t frames_first{};
    uint32_t frames_second{};
    uint32_t frames_third{};
    WorldNodesRef match{};
    WorldNodesRef session{};
    WorldNodesRef head{};
    /// Index into world_nodes_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr WorldNodesCase world_nodes_cases[] = {
    {"cells 0 0", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {world_nodes_a, 0}, {world_nodes_b, 0}, {1048576, 0, 1048576}, 0u, {world_nodes_frames, 0}, {world_nodes_c, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {5177344, 0, 5177344}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 0, 0},
    {"cells 0 1", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {3u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {world_nodes_a, 0}, {world_nodes_b, 0}, {1048576, 0, 1048576}, 0u, {world_nodes_frames, 0}, {world_nodes_c, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {5177344, 0, 5177344}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 0, 1},
    {"cells 0 2", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {1u, 1u, 1u, 1u, 1u, 3u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {world_nodes_a, 0}, {world_nodes_b, 0}, {1048576, 0, 1048576}, 0u, {world_nodes_frames, 0}, {world_nodes_c, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {5177344, 0, 5177344}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 1, 1},
    {"cells 0 3", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 3u, 1u, 1u, 1u, 1u, 1u}, {world_nodes_a, 0}, {world_nodes_b, 0}, {1048576, 0, 1048576}, 0u, {world_nodes_frames, 0}, {world_nodes_c, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {5177344, 0, 5177344}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 2, 1},
    {"cells 0 4", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {3u, 1u, 1u, 1u, 1u, 3u, 1u, 1u, 1u, 1u, 3u, 1u, 1u, 1u, 1u, 1u}, {world_nodes_a, 0}, {world_nodes_b, 0}, {1048576, 0, 1048576}, 0u, {world_nodes_frames, 0}, {world_nodes_c, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {5177344, 0, 5177344}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 3, 3},
    {"empty 0", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {3u, 1u, 1u, 1u, 1u, 3u, 1u, 1u, 1u, 1u, 3u, 1u, 1u, 1u, 1u, 1u}, {world_nodes_sentinel, 0}, {world_nodes_sentinel, 0}, {1048576, 0, 1048576}, 0u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {5177344, 0, 5177344}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 6, 0},
    {"reverse 0", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {3u, 1u, 1u, 1u, 1u, 3u, 1u, 1u, 1u, 1u, 3u, 1u, 1u, 1u, 1u, 1u}, {world_nodes_c, 0}, {world_nodes_sentinel, 0}, {1048576, 0, 1048576}, 0u, {world_nodes_frames, 0}, {world_nodes_a, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_b, 0}, {5177344, 0, 5177344}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 6, 3},
    {"outside 0", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u}, {world_nodes_a, 0}, {world_nodes_b, 0}, {983040, 0, 1114112}, 0u, {world_nodes_frames, 0}, {world_nodes_c, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {5242880, 0, 5177344}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 9, 1},
    {"half 0", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u}, {world_nodes_a, 0}, {world_nodes_c, 0}, {1048576, 65536, 1048576}, 0u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {5177344, -65536, 5210112}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 10, 0},
    {"no sequence 0", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {3u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {world_nodes_a, 0}, {world_nodes_sentinel, 0}, {1048576, 0, 1048576}, 0u, {-1, 0}, {world_nodes_sentinel, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {5177344, 0, 5177344}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 10, 1},
    {"outside sight 0", -12, -9, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 0u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u}, {world_nodes_a, 0}, {world_nodes_c, 0}, {-524288, 0, 0}, 0u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {0, 0, -262144}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 11, 0},
    {"cells 1 0", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 1u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {world_nodes_a, 0}, {world_nodes_b, 0}, {1048576, 0, 1048576}, 0u, {world_nodes_frames, 0}, {world_nodes_c, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {5177344, 0, 5177344}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 11, 0},
    {"cells 1 1", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 1u, {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {world_nodes_a, 0}, {world_nodes_b, 0}, {1048576, 0, 1048576}, 0u, {world_nodes_frames, 0}, {world_nodes_c, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {5177344, 0, 5177344}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 11, 1},
    {"cells 1 2", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 1u, {0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {world_nodes_a, 0}, {world_nodes_b, 0}, {1048576, 0, 1048576}, 0u, {world_nodes_frames, 0}, {world_nodes_c, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {5177344, 0, 5177344}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 12, 1},
    {"cells 1 3", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 1u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {world_nodes_a, 0}, {world_nodes_b, 0}, {1048576, 0, 1048576}, 0u, {world_nodes_frames, 0}, {world_nodes_c, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {5177344, 0, 5177344}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 13, 1},
    {"cells 1 4", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 1u, {1u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {world_nodes_a, 0}, {world_nodes_b, 0}, {1048576, 0, 1048576}, 0u, {world_nodes_frames, 0}, {world_nodes_c, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {5177344, 0, 5177344}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 14, 3},
    {"empty 1", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 1u, {1u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {world_nodes_sentinel, 0}, {world_nodes_sentinel, 0}, {1048576, 0, 1048576}, 0u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {5177344, 0, 5177344}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 17, 0},
    {"reverse 1", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 1u, {1u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {world_nodes_c, 0}, {world_nodes_sentinel, 0}, {1048576, 0, 1048576}, 0u, {world_nodes_frames, 0}, {world_nodes_a, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_b, 0}, {5177344, 0, 5177344}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 17, 3},
    {"outside 1", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 1u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {world_nodes_a, 0}, {world_nodes_b, 0}, {983040, 0, 1114112}, 0u, {world_nodes_frames, 0}, {world_nodes_c, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {5242880, 0, 5177344}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 20, 1},
    {"half 1", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 1u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {world_nodes_a, 0}, {world_nodes_c, 0}, {1048576, 65536, 1048576}, 0u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {5177344, -65536, 5210112}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 21, 0},
    {"no sequence 1", 16, 16, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 1u, {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {world_nodes_a, 0}, {world_nodes_sentinel, 0}, {1048576, 0, 1048576}, 0u, {-1, 0}, {world_nodes_sentinel, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {5177344, 0, 5177344}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 21, 1},
    {"outside sight 1", -12, -9, 63, 63, 1u, {world_nodes_los, 0}, 4u, 4u, {world_nodes_grid, 0}, {world_nodes_settings, 0}, 1u, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {world_nodes_a, 0}, {world_nodes_c, 0}, {-524288, 0, 0}, 0u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {2654208, 196608, 2719744}, 1u, {world_nodes_frames, 0}, {world_nodes_sentinel, 0}, {0, 0, -262144}, 2u, {world_nodes_frames, 0}, 101u, 102u, 103u, {world_nodes_game, 0}, {world_nodes_state, 0}, {world_nodes_sentinel, 0}, 22, 0},
};
enum WorldNodesCalled : uint8_t { world_nodes_calls_draw };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WorldNodesCall {
    WorldNodesCalled called{};
    uint8_t argument_count{};
    WorldNodesRef arguments[6]{};
    WorldNodesRef result{};
};
inline constexpr WorldNodesCall world_nodes_calls[] = {
    {world_nodes_calls_draw, 6, {{-1, 101}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 102}, {-1, 24}, {-1, 24}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 103}, {-1, 63}, {-1, 63}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 101}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 102}, {-1, 24}, {-1, 24}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 103}, {-1, 63}, {-1, 63}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 103}, {-1, 63}, {-1, 63}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 102}, {-1, 24}, {-1, 24}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 101}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 102}, {-1, 24}, {-1, 24}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 101}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 102}, {-1, 24}, {-1, 24}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 103}, {-1, 63}, {-1, 63}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 101}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 102}, {-1, 24}, {-1, 24}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 103}, {-1, 63}, {-1, 63}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 103}, {-1, 63}, {-1, 63}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 102}, {-1, 24}, {-1, 24}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 101}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 102}, {-1, 24}, {-1, 24}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {world_nodes_calls_draw, 6, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases jxqmnkkhzq.
// clang-format on

// clang-format off
// Reference cases, generated: set jgsyrhwhgh, 16 cases. Do not edit by hand.
enum BehindBuffer : int8_t { behind_device, behind_holder, behind_game, behind_emitter_data, behind_head, behind_a, behind_b, behind_c, behind_unit, behind_other, behind_frames };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BehindRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BehindCase {
    const char* name{};
    BehindRef emitter{};
    int32_t game_left{};
    int32_t game_top{};
    BehindRef emitter_data_head{};
    BehindRef head_first{};
    BehindRef a_next{};
    BehindRef a_owner{};
    int32_t a_offset[3]{};
    uint16_t a_frame{};
    BehindRef a_seq{};
    BehindRef b_next{};
    BehindRef b_owner{};
    int32_t b_offset[3]{};
    uint16_t b_frame{};
    BehindRef b_seq{};
    BehindRef c_next{};
    BehindRef c_owner{};
    int32_t c_offset[3]{};
    uint16_t c_frame{};
    BehindRef c_seq{};
    int32_t unit_pos[3]{};
    int32_t other_pos[3]{};
    uint32_t frames_first{};
    uint32_t frames_second{};
    uint32_t frames_third{};
    BehindRef match{};
    /// Index into behind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BehindCase behind_cases[] = {
    {"behind0", {behind_emitter_data, 0}, -3, 0, {behind_head, 0}, {behind_head, 0}, {behind_head, 0}, {behind_unit, 0}, {0, 0, 0}, 0u, {behind_frames, 0}, {behind_head, 0}, {behind_other, 0}, {1, 99348, 0}, 1u, {behind_frames, 0}, {behind_head, 0}, {behind_unit, 0}, {2, 198696, 0}, 2u, {behind_frames, 0}, {1144813, 458752, 720896}, {-1, -131073, 65539}, 101u, 102u, 103u, {behind_game, 0}, 0, 4},
    {"behind1", {behind_emitter_data, 0}, -2, 9, {behind_head, 0}, {behind_a, 0}, {behind_head, 0}, {behind_unit, 0}, {9001, -151279, 0}, 0u, {behind_frames, 0}, {behind_head, 0}, {behind_other, 0}, {9002, -51931, 0}, 1u, {behind_frames, 0}, {behind_head, 0}, {behind_unit, 0}, {9003, 47417, -1}, 2u, {behind_frames, 0}, {-1, -131073, 65539}, {2147483647, (-2147483647 - 1), -1}, 101u, 102u, 103u, {behind_game, 0}, 4, 4},
    {"behind2", {behind_emitter_data, 0}, -1, 18, {behind_head, 0}, {behind_a, 0}, {behind_head, 0}, {behind_unit, 0}, {18002, -302558, 1}, 0u, {behind_frames, 0}, {behind_head, 0}, {behind_other, 0}, {18003, -203210, -1}, 1u, {behind_frames, 0}, {behind_head, 0}, {behind_unit, 0}, {18004, -103862, 2}, 2u, {behind_frames, 0}, {2147483647, (-2147483647 - 1), -1}, {(-2147483647 - 1), 2147483647, 1}, 101u, 102u, 103u, {behind_game, 0}, 8, 4},
    {"behind3", {behind_emitter_data, 0}, 0, 27, {behind_head, 0}, {behind_a, 0}, {behind_head, 0}, {behind_unit, 0}, {27003, -453837, -1}, 0u, {behind_frames, 0}, {behind_head, 0}, {behind_other, 0}, {27004, -354489, 1}, 1u, {behind_frames, 0}, {behind_head, 0}, {behind_unit, 0}, {27005, -255141, -3}, 2u, {behind_frames, 0}, {(-2147483647 - 1), 2147483647, 1}, {1144813, 458752, 720896}, 101u, 102u, 103u, {behind_game, 0}, 12, 5},
    {"behind4", {behind_emitter_data, 0}, 1, 36, {behind_head, 0}, {behind_a, 0}, {behind_b, 0}, {behind_unit, 0}, {36004, -605116, -65536}, 0u, {behind_frames, 0}, {behind_c, 0}, {behind_other, 0}, {36005, -505768, 65536}, 1u, {behind_frames, 0}, {behind_head, 0}, {behind_unit, 0}, {36006, -406420, 4}, 2u, {behind_frames, 0}, {1144813, 458752, 720896}, {-1, -131073, 65539}, 101u, 102u, 103u, {behind_game, 0}, 17, 5},
    {"behind5", {behind_emitter_data, 0}, 2, 45, {behind_head, 0}, {behind_b, 0}, {behind_head, 0}, {behind_unit, 0}, {45005, -756395, 65536}, 0u, {behind_frames, 0}, {behind_c, 0}, {behind_other, 0}, {45006, -657047, -65536}, 1u, {behind_frames, 0}, {behind_a, 0}, {behind_unit, 0}, {45007, -557699, -5}, 2u, {behind_frames, 0}, {-1, -131073, 65539}, {2147483647, (-2147483647 - 1), -1}, 101u, 102u, 103u, {behind_game, 0}, 22, 6},
    {"behind6", {behind_emitter_data, 0}, 3, 54, {behind_head, 0}, {behind_c, 0}, {behind_head, 0}, {behind_unit, 0}, {54006, -907674, -1}, 0u, {behind_frames, 0}, {behind_a, 0}, {behind_other, 0}, {54007, -808326, 1}, 1u, {behind_frames, 0}, {behind_b, 0}, {behind_unit, 0}, {54008, -708978, 6}, 2u, {behind_frames, 0}, {2147483647, (-2147483647 - 1), -1}, {(-2147483647 - 1), 2147483647, 1}, 101u, 102u, 103u, {behind_game, 0}, 28, 5},
    {"behind7", {behind_emitter_data, 0}, 4, 63, {behind_head, 0}, {behind_a, 0}, {behind_c, 0}, {behind_unit, 0}, {63007, -1058953, 0}, 0u, {behind_frames, 0}, {behind_head, 0}, {behind_other, 0}, {63008, -959605, 0}, 1u, {behind_frames, 0}, {behind_b, 0}, {behind_unit, 0}, {63009, -860257, -7}, 2u, {behind_frames, 0}, {(-2147483647 - 1), 2147483647, 1}, {1144813, 458752, 720896}, 101u, 102u, 103u, {behind_game, 0}, 33, 5},
    {"behind8", {behind_emitter_data, 0}, 5, (-2147483647 - 1), {behind_head, 0}, {behind_b, 0}, {behind_head, 0}, {behind_unit, 0}, {72008, -1210232, 2147483647}, 0u, {behind_frames, 0}, {behind_a, 0}, {behind_other, 0}, {72009, -1110884, -2147483647}, 1u, {behind_frames, 0}, {behind_head, 0}, {behind_unit, 0}, {72010, -1011536, 8}, 2u, {behind_frames, 0}, {1144813, 458752, 720896}, {-1, -131073, 65539}, 101u, 102u, 103u, {behind_game, 0}, 38, 5},
    {"behind9", {behind_emitter_data, 0}, 2147483647, 81, {behind_head, 0}, {behind_a, 0}, {behind_b, 0}, {behind_unit, 0}, {81009, -1361511, (-2147483647 - 1)}, 0u, {behind_frames, 0}, {behind_head, 0}, {behind_other, 0}, {81010, -1262163, (-2147483647 - 1)}, 1u, {behind_frames, 0}, {behind_head, 0}, {behind_unit, 0}, {81011, -1162815, -9}, 2u, {behind_frames, 0}, {-1, -131073, 65539}, {2147483647, (-2147483647 - 1), -1}, 101u, 102u, 103u, {behind_game, 0}, 43, 6},
    {"behind10", {behind_emitter_data, 0}, 7, 90, {behind_head, 0}, {behind_a, 0}, {behind_b, 0}, {behind_unit, 0}, {90010, -1512790, -117}, 0u, {behind_frames, 0}, {behind_c, 0}, {behind_other, 0}, {90011, -1413442, 117}, 1u, {behind_frames, 0}, {behind_head, 0}, {behind_unit, 0}, {90012, -1314094, 10}, 2u, {behind_frames, 0}, {2147483647, (-2147483647 - 1), -1}, {(-2147483647 - 1), 2147483647, 1}, 101u, 102u, 103u, {behind_game, 0}, 49, 5},
    {"behind11", {behind_emitter_data, 0}, 8, 99, {behind_head, 0}, {behind_c, 0}, {behind_b, 0}, {behind_unit, 0}, {99011, -1664069, 249117}, 0u, {behind_frames, 0}, {behind_head, 0}, {behind_other, 0}, {99012, -1564721, -249117}, 1u, {behind_frames, 0}, {behind_a, 0}, {behind_unit, 0}, {99013, -1465373, -11}, 2u, {behind_frames, 0}, {(-2147483647 - 1), 2147483647, 1}, {1144813, 458752, 720896}, 101u, 102u, 103u, {behind_game, 0}, 54, 6},
    {"behind12", {behind_emitter_data, 0}, 9, 108, {behind_head, 0}, {behind_c, 0}, {behind_head, 0}, {behind_unit, 0}, {108012, -1815348, -32769}, 0u, {behind_frames, 0}, {behind_a, 0}, {behind_other, 0}, {108013, -1716000, 32769}, 1u, {behind_frames, 0}, {behind_b, 0}, {behind_unit, 0}, {108014, -1616652, 12}, 2u, {behind_frames, 0}, {1144813, 458752, 720896}, {-1, -131073, 65539}, 101u, 102u, 103u, {behind_game, 0}, 60, 5},
    {"behind13", {behind_emitter_data, 0}, 10, 117, {behind_head, 0}, {behind_a, 0}, {behind_b, 0}, {behind_unit, 0}, {117013, -1966627, -1}, 0u, {-1, 0}, {behind_c, 0}, {behind_other, 0}, {117014, -1867279, 1}, 1u, {behind_frames, 0}, {behind_head, 0}, {behind_unit, 0}, {117015, -1767931, -13}, 2u, {behind_frames, 0}, {-1, -131073, 65539}, {2147483647, (-2147483647 - 1), -1}, 101u, 102u, 103u, {behind_game, 0}, 65, 6},
    {"behind14", {behind_emitter_data, 0}, 11, 126, {behind_head, 0}, {behind_a, 0}, {behind_b, 0}, {behind_unit, 0}, {126014, -2117906, 1}, 0u, {-1, 0}, {behind_c, 0}, {behind_other, 0}, {126015, -2018558, -1}, 1u, {behind_frames, 0}, {behind_head, 0}, {behind_unit, 0}, {126016, -1919210, 14}, 2u, {behind_frames, 0}, {2147483647, (-2147483647 - 1), -1}, {(-2147483647 - 1), 2147483647, 1}, 101u, 102u, 103u, {behind_game, 0}, 71, 5},
    {"behind15", {behind_emitter_data, 0}, 12, 135, {behind_head, 0}, {behind_b, 0}, {behind_head, 0}, {behind_unit, 0}, {135015, -2269185, 0}, 0u, {-1, 0}, {behind_c, 0}, {behind_other, 0}, {135016, -2169837, 0}, 1u, {behind_frames, 0}, {behind_a, 0}, {behind_unit, 0}, {135017, -2070489, -15}, 2u, {behind_frames, 0}, {(-2147483647 - 1), 2147483647, 1}, {1144813, 458752, 720896}, 101u, 102u, 103u, {behind_game, 0}, 76, 5},
};
enum BehindCalled : uint8_t { behind_calls_holder, behind_calls_enter, behind_calls_leave, behind_calls_draw };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BehindCall {
    BehindCalled called{};
    uint8_t argument_count{};
    BehindRef arguments[6]{};
    BehindRef result{};
};
inline constexpr BehindCall behind_calls[] = {
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_enter, 1, {{behind_holder, 0}}, {behind_device, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_leave, 1, {{behind_holder, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_enter, 1, {{behind_holder, 0}}, {behind_device, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_leave, 1, {{behind_holder, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_enter, 1, {{behind_holder, 0}}, {behind_device, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_leave, 1, {{behind_holder, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_enter, 1, {{behind_holder, 0}}, {behind_device, 0}},
    {behind_calls_draw, 6, {{-1, 101}, {-1, 4294934528}, {-1, 4294950889}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_leave, 1, {{behind_holder, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_enter, 1, {{behind_holder, 0}}, {behind_device, 0}},
    {behind_calls_draw, 6, {{-1, 101}, {-1, 17}, {-1, 4294967272}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_leave, 1, {{behind_holder, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_enter, 1, {{behind_holder, 0}}, {behind_device, 0}},
    {behind_calls_draw, 6, {{-1, 102}, {-1, 4294934526}, {-1, 4294950871}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {behind_calls_draw, 6, {{-1, 103}, {-1, 4294967294}, {-1, 4294967257}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_leave, 1, {{behind_holder, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_enter, 1, {{behind_holder, 0}}, {behind_device, 0}},
    {behind_calls_draw, 6, {{-1, 101}, {-1, 4294934525}, {-1, 4294950864}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_leave, 1, {{behind_holder, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_enter, 1, {{behind_holder, 0}}, {behind_device, 0}},
    {behind_calls_draw, 6, {{-1, 103}, {-1, 4294934524}, {-1, 4294950855}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_leave, 1, {{behind_holder, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_enter, 1, {{behind_holder, 0}}, {behind_device, 0}},
    {behind_calls_draw, 6, {{-1, 102}, {-1, 4294967292}, {-1, 2147450891}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_leave, 1, {{behind_holder, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_enter, 1, {{behind_holder, 0}}, {behind_device, 0}},
    {behind_calls_draw, 6, {{-1, 101}, {-1, 2147483650}, {-1, 4294934460}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {behind_calls_draw, 6, {{-1, 102}, {-1, 2147450882}, {-1, 16312}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_leave, 1, {{behind_holder, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_enter, 1, {{behind_holder, 0}}, {behind_device, 0}},
    {behind_calls_draw, 6, {{-1, 101}, {-1, 4294934522}, {-1, 4294950833}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_leave, 1, {{behind_holder, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_enter, 1, {{behind_holder, 0}}, {behind_device, 0}},
    {behind_calls_draw, 6, {{-1, 103}, {-1, 4294934521}, {-1, 4294950824}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {behind_calls_draw, 6, {{-1, 102}, {-1, 10}, {-1, 4294967213}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_leave, 1, {{behind_holder, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_enter, 1, {{behind_holder, 0}}, {behind_device, 0}},
    {behind_calls_draw, 6, {{-1, 101}, {-1, 10}, {-1, 4294967209}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_leave, 1, {{behind_holder, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_enter, 1, {{behind_holder, 0}}, {behind_device, 0}},
    {behind_calls_draw, 6, {{-1, 0}, {-1, 4294967287}, {-1, 4294967197}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {behind_calls_draw, 6, {{-1, 103}, {-1, 4294967287}, {-1, 4294967194}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_leave, 1, {{behind_holder, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_enter, 1, {{behind_holder, 0}}, {behind_device, 0}},
    {behind_calls_draw, 6, {{-1, 102}, {-1, 4294934518}, {-1, 4294950802}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_leave, 1, {{behind_holder, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_enter, 1, {{behind_holder, 0}}, {behind_device, 0}},
    {behind_calls_draw, 6, {{-1, 103}, {-1, 4294934518}, {-1, 4294950792}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {behind_calls_holder, 0, {}, {behind_holder, 0}},
    {behind_calls_leave, 1, {{behind_holder, 0}}, {-1, 0}},
};
// End of reference cases jgsyrhwhgh.
// Reference cases, generated: set nnrkppprvk, 16 cases. Do not edit by hand.
enum InfrontBuffer : int8_t { infront_device, infront_holder, infront_game, infront_emitter_data, infront_head, infront_a, infront_b, infront_c, infront_unit, infront_other, infront_frames };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InfrontRef {
    int8_t buffer{};
    int64_t offset{};
};
struct InfrontCase {
    const char* name{};
    InfrontRef emitter{};
    int32_t game_left{};
    int32_t game_top{};
    InfrontRef emitter_data_head{};
    InfrontRef head_first{};
    InfrontRef a_next{};
    InfrontRef a_owner{};
    int32_t a_offset[3]{};
    uint16_t a_frame{};
    InfrontRef a_seq{};
    InfrontRef b_next{};
    InfrontRef b_owner{};
    int32_t b_offset[3]{};
    uint16_t b_frame{};
    InfrontRef b_seq{};
    InfrontRef c_next{};
    InfrontRef c_owner{};
    int32_t c_offset[3]{};
    uint16_t c_frame{};
    InfrontRef c_seq{};
    int32_t unit_pos[3]{};
    int32_t other_pos[3]{};
    uint32_t frames_first{};
    uint32_t frames_second{};
    uint32_t frames_third{};
    InfrontRef match{};
    /// Index into infront_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr InfrontCase infront_cases[] = {
    {"infront0", {infront_emitter_data, 0}, -3, 0, {infront_head, 0}, {infront_head, 0}, {infront_head, 0}, {infront_unit, 0}, {0, 0, 0}, 0u, {infront_frames, 0}, {infront_head, 0}, {infront_other, 0}, {1, 99348, 0}, 1u, {infront_frames, 0}, {infront_head, 0}, {infront_unit, 0}, {2, 198696, 0}, 2u, {infront_frames, 0}, {1144813, 458752, 720896}, {-1, -131073, 65539}, 101u, 102u, 103u, {infront_game, 0}, 0, 4},
    {"infront1", {infront_emitter_data, 0}, -2, 9, {infront_head, 0}, {infront_a, 0}, {infront_head, 0}, {infront_unit, 0}, {9001, -151279, 0}, 0u, {infront_frames, 0}, {infront_head, 0}, {infront_other, 0}, {9002, -51931, 0}, 1u, {infront_frames, 0}, {infront_head, 0}, {infront_unit, 0}, {9003, 47417, -1}, 2u, {infront_frames, 0}, {-1, -131073, 65539}, {2147483647, (-2147483647 - 1), -1}, 101u, 102u, 103u, {infront_game, 0}, 4, 5},
    {"infront2", {infront_emitter_data, 0}, -1, 18, {infront_head, 0}, {infront_a, 0}, {infront_head, 0}, {infront_unit, 0}, {18002, -302558, 1}, 0u, {infront_frames, 0}, {infront_head, 0}, {infront_other, 0}, {18003, -203210, -1}, 1u, {infront_frames, 0}, {infront_head, 0}, {infront_unit, 0}, {18004, -103862, 2}, 2u, {infront_frames, 0}, {2147483647, (-2147483647 - 1), -1}, {(-2147483647 - 1), 2147483647, 1}, 101u, 102u, 103u, {infront_game, 0}, 9, 5},
    {"infront3", {infront_emitter_data, 0}, 0, 27, {infront_head, 0}, {infront_a, 0}, {infront_head, 0}, {infront_unit, 0}, {27003, -453837, -1}, 0u, {infront_frames, 0}, {infront_head, 0}, {infront_other, 0}, {27004, -354489, 1}, 1u, {infront_frames, 0}, {infront_head, 0}, {infront_unit, 0}, {27005, -255141, -3}, 2u, {infront_frames, 0}, {(-2147483647 - 1), 2147483647, 1}, {1144813, 458752, 720896}, 101u, 102u, 103u, {infront_game, 0}, 14, 4},
    {"infront4", {infront_emitter_data, 0}, 1, 36, {infront_head, 0}, {infront_a, 0}, {infront_b, 0}, {infront_unit, 0}, {36004, -605116, -65536}, 0u, {infront_frames, 0}, {infront_c, 0}, {infront_other, 0}, {36005, -505768, 65536}, 1u, {infront_frames, 0}, {infront_head, 0}, {infront_unit, 0}, {36006, -406420, 4}, 2u, {infront_frames, 0}, {1144813, 458752, 720896}, {-1, -131073, 65539}, 101u, 102u, 103u, {infront_game, 0}, 18, 6},
    {"infront5", {infront_emitter_data, 0}, 2, 45, {infront_head, 0}, {infront_b, 0}, {infront_head, 0}, {infront_unit, 0}, {45005, -756395, 65536}, 0u, {infront_frames, 0}, {infront_c, 0}, {infront_other, 0}, {45006, -657047, -65536}, 1u, {infront_frames, 0}, {infront_a, 0}, {infront_unit, 0}, {45007, -557699, -5}, 2u, {infront_frames, 0}, {-1, -131073, 65539}, {2147483647, (-2147483647 - 1), -1}, 101u, 102u, 103u, {infront_game, 0}, 24, 5},
    {"infront6", {infront_emitter_data, 0}, 3, 54, {infront_head, 0}, {infront_c, 0}, {infront_head, 0}, {infront_unit, 0}, {54006, -907674, -1}, 0u, {infront_frames, 0}, {infront_a, 0}, {infront_other, 0}, {54007, -808326, 1}, 1u, {infront_frames, 0}, {infront_b, 0}, {infront_unit, 0}, {54008, -708978, 6}, 2u, {infront_frames, 0}, {2147483647, (-2147483647 - 1), -1}, {(-2147483647 - 1), 2147483647, 1}, 101u, 102u, 103u, {infront_game, 0}, 29, 6},
    {"infront7", {infront_emitter_data, 0}, 4, 63, {infront_head, 0}, {infront_a, 0}, {infront_c, 0}, {infront_unit, 0}, {63007, -1058953, 0}, 0u, {infront_frames, 0}, {infront_head, 0}, {infront_other, 0}, {63008, -959605, 0}, 1u, {infront_frames, 0}, {infront_b, 0}, {infront_unit, 0}, {63009, -860257, -7}, 2u, {infront_frames, 0}, {(-2147483647 - 1), 2147483647, 1}, {1144813, 458752, 720896}, 101u, 102u, 103u, {infront_game, 0}, 35, 6},
    {"infront8", {infront_emitter_data, 0}, 5, (-2147483647 - 1), {infront_head, 0}, {infront_b, 0}, {infront_head, 0}, {infront_unit, 0}, {72008, -1210232, 2147483647}, 0u, {infront_frames, 0}, {infront_a, 0}, {infront_other, 0}, {72009, -1110884, -2147483647}, 1u, {infront_frames, 0}, {infront_head, 0}, {infront_unit, 0}, {72010, -1011536, 8}, 2u, {infront_frames, 0}, {1144813, 458752, 720896}, {-1, -131073, 65539}, 101u, 102u, 103u, {infront_game, 0}, 41, 5},
    {"infront9", {infront_emitter_data, 0}, 2147483647, 81, {infront_head, 0}, {infront_a, 0}, {infront_b, 0}, {infront_unit, 0}, {81009, -1361511, (-2147483647 - 1)}, 0u, {infront_frames, 0}, {infront_head, 0}, {infront_other, 0}, {81010, -1262163, (-2147483647 - 1)}, 1u, {infront_frames, 0}, {infront_head, 0}, {infront_unit, 0}, {81011, -1162815, -9}, 2u, {infront_frames, 0}, {-1, -131073, 65539}, {2147483647, (-2147483647 - 1), -1}, 101u, 102u, 103u, {infront_game, 0}, 46, 4},
    {"infront10", {infront_emitter_data, 0}, 7, 90, {infront_head, 0}, {infront_a, 0}, {infront_b, 0}, {infront_unit, 0}, {90010, -1512790, -117}, 0u, {infront_frames, 0}, {infront_c, 0}, {infront_other, 0}, {90011, -1413442, 117}, 1u, {infront_frames, 0}, {infront_head, 0}, {infront_unit, 0}, {90012, -1314094, 10}, 2u, {infront_frames, 0}, {2147483647, (-2147483647 - 1), -1}, {(-2147483647 - 1), 2147483647, 1}, 101u, 102u, 103u, {infront_game, 0}, 50, 6},
    {"infront11", {infront_emitter_data, 0}, 8, 99, {infront_head, 0}, {infront_c, 0}, {infront_b, 0}, {infront_unit, 0}, {99011, -1664069, 249117}, 0u, {infront_frames, 0}, {infront_head, 0}, {infront_other, 0}, {99012, -1564721, -249117}, 1u, {infront_frames, 0}, {infront_a, 0}, {infront_unit, 0}, {99013, -1465373, -11}, 2u, {infront_frames, 0}, {(-2147483647 - 1), 2147483647, 1}, {1144813, 458752, 720896}, 101u, 102u, 103u, {infront_game, 0}, 56, 5},
    {"infront12", {infront_emitter_data, 0}, 9, 108, {infront_head, 0}, {infront_c, 0}, {infront_head, 0}, {infront_unit, 0}, {108012, -1815348, -32769}, 0u, {infront_frames, 0}, {infront_a, 0}, {infront_other, 0}, {108013, -1716000, 32769}, 1u, {infront_frames, 0}, {infront_b, 0}, {infront_unit, 0}, {108014, -1616652, 12}, 2u, {infront_frames, 0}, {1144813, 458752, 720896}, {-1, -131073, 65539}, 101u, 102u, 103u, {infront_game, 0}, 61, 6},
    {"infront13", {infront_emitter_data, 0}, 10, 117, {infront_head, 0}, {infront_a, 0}, {infront_b, 0}, {infront_unit, 0}, {117013, -1966627, -1}, 0u, {-1, 0}, {infront_c, 0}, {infront_other, 0}, {117014, -1867279, 1}, 1u, {infront_frames, 0}, {infront_head, 0}, {infront_unit, 0}, {117015, -1767931, -13}, 2u, {infront_frames, 0}, {-1, -131073, 65539}, {2147483647, (-2147483647 - 1), -1}, 101u, 102u, 103u, {infront_game, 0}, 67, 5},
    {"infront14", {infront_emitter_data, 0}, 11, 126, {infront_head, 0}, {infront_a, 0}, {infront_b, 0}, {infront_unit, 0}, {126014, -2117906, 1}, 0u, {-1, 0}, {infront_c, 0}, {infront_other, 0}, {126015, -2018558, -1}, 1u, {infront_frames, 0}, {infront_head, 0}, {infront_unit, 0}, {126016, -1919210, 14}, 2u, {infront_frames, 0}, {2147483647, (-2147483647 - 1), -1}, {(-2147483647 - 1), 2147483647, 1}, 101u, 102u, 103u, {infront_game, 0}, 72, 6},
    {"infront15", {infront_emitter_data, 0}, 12, 135, {infront_head, 0}, {infront_b, 0}, {infront_head, 0}, {infront_unit, 0}, {135015, -2269185, 0}, 0u, {-1, 0}, {infront_c, 0}, {infront_other, 0}, {135016, -2169837, 0}, 1u, {infront_frames, 0}, {infront_a, 0}, {infront_unit, 0}, {135017, -2070489, -15}, 2u, {infront_frames, 0}, {(-2147483647 - 1), 2147483647, 1}, {1144813, 458752, 720896}, 101u, 102u, 103u, {infront_game, 0}, 78, 6},
};
enum InfrontCalled : uint8_t { infront_calls_holder, infront_calls_enter, infront_calls_leave, infront_calls_draw };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct InfrontCall {
    InfrontCalled called{};
    uint8_t argument_count{};
    InfrontRef arguments[6]{};
    InfrontRef result{};
};
inline constexpr InfrontCall infront_calls[] = {
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_enter, 1, {{infront_holder, 0}}, {infront_device, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_leave, 1, {{infront_holder, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_enter, 1, {{infront_holder, 0}}, {infront_device, 0}},
    {infront_calls_draw, 6, {{-1, 101}, {-1, 2}, {-1, 4294967291}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_leave, 1, {{infront_holder, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_enter, 1, {{infront_holder, 0}}, {infront_device, 0}},
    {infront_calls_draw, 6, {{-1, 101}, {-1, 4294934529}, {-1, 4294950897}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_leave, 1, {{infront_holder, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_enter, 1, {{infront_holder, 0}}, {infront_device, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_leave, 1, {{infront_holder, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_enter, 1, {{infront_holder, 0}}, {infront_device, 0}},
    {infront_calls_draw, 6, {{-1, 102}, {-1, 4294967295}, {-1, 4294967267}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_draw, 6, {{-1, 103}, {-1, 17}, {-1, 4294967271}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_leave, 1, {{infront_holder, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_enter, 1, {{infront_holder, 0}}, {infront_device, 0}},
    {infront_calls_draw, 6, {{-1, 101}, {-1, 4294967294}, {-1, 4294967260}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_leave, 1, {{infront_holder, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_enter, 1, {{infront_holder, 0}}, {infront_device, 0}},
    {infront_calls_draw, 6, {{-1, 103}, {-1, 4294934525}, {-1, 4294950864}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_draw, 6, {{-1, 102}, {-1, 4294934525}, {-1, 4294950865}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_leave, 1, {{infront_holder, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_enter, 1, {{infront_holder, 0}}, {infront_device, 0}},
    {infront_calls_draw, 6, {{-1, 101}, {-1, 4294934524}, {-1, 4294950858}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_draw, 6, {{-1, 102}, {-1, 14}, {-1, 4294967248}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_leave, 1, {{infront_holder, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_enter, 1, {{infront_holder, 0}}, {infront_device, 0}},
    {infront_calls_draw, 6, {{-1, 101}, {-1, 13}, {-1, 2147450896}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_leave, 1, {{infront_holder, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_enter, 1, {{infront_holder, 0}}, {infront_device, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_leave, 1, {{infront_holder, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_enter, 1, {{infront_holder, 0}}, {infront_device, 0}},
    {infront_calls_draw, 6, {{-1, 102}, {-1, 4294934522}, {-1, 4294950833}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_draw, 6, {{-1, 103}, {-1, 4294934522}, {-1, 4294950833}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_leave, 1, {{infront_holder, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_enter, 1, {{infront_holder, 0}}, {infront_device, 0}},
    {infront_calls_draw, 6, {{-1, 101}, {-1, 4294934521}, {-1, 4294950829}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_leave, 1, {{infront_holder, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_enter, 1, {{infront_holder, 0}}, {infront_device, 0}},
    {infront_calls_draw, 6, {{-1, 103}, {-1, 10}, {-1, 4294967208}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_draw, 6, {{-1, 102}, {-1, 4294967288}, {-1, 4294967204}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_leave, 1, {{infront_holder, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_enter, 1, {{infront_holder, 0}}, {infront_device, 0}},
    {infront_calls_draw, 6, {{-1, 102}, {-1, 4294934519}, {-1, 4294950810}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_leave, 1, {{infront_holder, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_enter, 1, {{infront_holder, 0}}, {infront_device, 0}},
    {infront_calls_draw, 6, {{-1, 0}, {-1, 4294934518}, {-1, 4294950803}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_draw, 6, {{-1, 103}, {-1, 4294934518}, {-1, 4294950801}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_leave, 1, {{infront_holder, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_enter, 1, {{infront_holder, 0}}, {infront_device, 0}},
    {infront_calls_draw, 6, {{-1, 102}, {-1, 7}, {-1, 4294967186}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_draw, 6, {{-1, 0}, {-1, 4294934518}, {-1, 4294950795}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {infront_calls_holder, 0, {}, {infront_holder, 0}},
    {infront_calls_leave, 1, {{infront_holder, 0}}, {-1, 0}},
};
// End of reference cases nnrkppprvk.
// clang-format on

/// Compares every submitted frame and its complete draw arguments in list order.
template <class Call, auto Draw>
struct FrameLog {
    Sequence images{};
    uint32_t ids[3]{};
    std::span<const Call> calls{};

    static const Sequence& sequence(void* context, oa_ref32 id) {
        OA_CHECK(id == 1);
        return static_cast<FrameLog*>(context)->images;
    }

    static void draw(
        void* context,
        const oa::formats::gaf::Frame* frame,
        int32_t x,
        int32_t y,
        uint8_t blend,
        int32_t tint,
        uint32_t alpha
    ) {
        auto& trace = *static_cast<FrameLog*>(context);
        OA_CHECK(!trace.calls.empty());
        if (trace.calls.empty())
            return;
        const auto& call = trace.calls.front();
        trace.calls = trace.calls.subspan(1);
        const auto id = frame ? trace.ids[frame - trace.images.frames.data()] : 0;
        OA_CHECK(call.called == Draw && call.argument_count == 6);
        OA_CHECK(call.arguments[0].offset == id);
        OA_CHECK(static_cast<int32_t>(call.arguments[1].offset) == x);
        OA_CHECK(static_cast<int32_t>(call.arguments[2].offset) == y);
        OA_CHECK(call.arguments[3].offset == blend);
        OA_CHECK(call.arguments[4].offset == tint);
        OA_CHECK(call.arguments[5].offset == alpha);
    }
};

using VisibleFrames = FrameLog<WorldNodesCall, world_nodes_calls_draw>;

template <class Log, auto Holder, auto Enter, auto Leave>
struct EnergyDevice {
    Log* log{};
    KingdomsDrawHolder holder{};

    void check(auto kind) {
        OA_CHECK(!log->calls.empty());
        if (log->calls.empty())
            return;
        OA_CHECK(log->calls.front().called == kind);
        log->calls = log->calls.subspan(1);
    }

    oa::kingdoms::present::core::HandlerDrawHooks hooks() {
        oa::kingdoms::present::core::HandlerDrawHooks draw{};
        draw.context = this;
        draw.holder = [](void* p) -> KingdomsDrawHolder& {
            auto& self = *static_cast<EnergyDevice*>(p);
            self.check(Holder);
            return self.holder;
        };
        draw.acquire = [](void* p, KingdomsDrawHolder& h) {
            static_cast<EnergyDevice*>(p)->check(Enter);
            ++h.use_count;
            return oa_ref32{1};
        };
        draw.leave = [](void* p, KingdomsDrawHolder& h) {
            static_cast<EnergyDevice*>(p)->check(Leave);
            --h.use_count;
        };
        return draw;
    }
};

template <auto Draw, auto Holder, auto Enter, auto Leave, class Call, size_t N>
void check_energy_pass(const auto& cases, const Call (&calls)[N], auto submit) {
    using Trace = FrameLog<Call, Draw>;
    for (const auto& row : cases) {
        KingdomsGame game{};
        game.view_x = row.game_left;
        game.view_y = row.game_top;
        Trace log{
            {},
            {row.frames_first, row.frames_second, row.frames_third},
            std::span{calls}.subspan(row.first_call, row.call_count)
        };
        log.images.frames.resize(3);
        EnergyDevice<Trace, Holder, Enter, Leave> device{&log};
        KingdomsUnit units[2]{};
        const auto position = [](auto& unit, const auto& coords) {
            unit.pos_x = coords[0];
            unit.pos_y = coords[1];
            unit.pos_z = coords[2];
        };
        position(units[0], row.unit_pos);
        position(units[1], row.other_pos);
        EnergyEmitter emitter{};
        emitter.head = 1;
        EnergyNode nodes[4]{};
        const auto link = [&](auto ref) {
            return static_cast<oa_ref32>(
                1 + (ref.buffer - row.emitter_data_head.buffer) * sizeof(EnergyNode)
            );
        };
        nodes[0].next = link(row.head_first);
        const auto put =
            [&](
                EnergyNode& node, auto next, auto owner, const auto& off, uint16_t frame, auto seq
            ) {
                node.next = link(next);
                auto& p = node.particle;
                p.owner = owner.buffer == row.a_owner.buffer ? 1 : 1 + sizeof(KingdomsUnit);
                p.position = {off[0], off[1], off[2]};
                p.cursor.frame = frame;
                p.cursor.sequence = seq.buffer < 0 ? 0 : 1;
            };
        put(nodes[1], row.a_next, row.a_owner, row.a_offset, row.a_frame, row.a_seq);
        put(nodes[2], row.b_next, row.b_owner, row.b_offset, row.b_frame, row.b_seq);
        put(nodes[3], row.c_next, row.c_owner, row.c_offset, row.c_frame, row.c_seq);
        uint32_t random = 0;
        EnergyStore store{{1, nodes}, 0, {1, units}, random, {&log, Trace::sequence, Trace::draw}};
        submit(emitter, store, game, device.hooks());
        OA_CHECK(log.calls.empty());
        OA_CHECK(device.holder.use_count == 0);
    }
}

// Reference cases, generated: set qkvjgmvzjj, 22 cases. Do not edit by hand.
enum DebrisViewBuffer : int8_t {
    debris_view_game,
    debris_view_state,
    debris_view_settings,
    debris_view_los,
    debris_view_grid,
    debris_view_pool,
    debris_view_a,
    debris_view_b
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DebrisViewRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DebrisViewCase {
    const char* name{};
    DebrisViewRef manager{};
    int32_t game_left{};
    int32_t game_top{};
    int32_t game_width{};
    int32_t game_height{};
    uint8_t game_viewer{};
    DebrisViewRef game_los{};
    uint32_t game_pitch{};
    uint32_t game_rows{};
    DebrisViewRef game_grid{};
    DebrisViewRef state_option{};
    uint8_t settings_fog{};
    uint8_t los_cells[16]{};
    uint16_t grid_words[16]{};
    DebrisViewRef pool_first{};
    DebrisViewRef pool_middle{};
    DebrisViewRef pool_last{};
    int32_t pool_position[3]{};
    int16_t pool_bank{};
    int16_t pool_heading{};
    int16_t pool_pitch{};
    uint32_t pool_type{};
    DebrisViewRef pool_model{};
    uint8_t pool_seat{};
    int32_t a_position[3]{};
    DebrisViewRef a_piece{};
    uint32_t a_type{};
    uint32_t a_seat{};
    uint32_t a_count{};
    uint32_t a_dirty{};
    DebrisViewRef a_owner{};
    DebrisViewRef a_root{};
    int16_t a_pitch{};
    int16_t a_heading{};
    int16_t a_bank{};
    uint16_t a_stamp{};
    uint32_t a_flags{};
    int32_t b_position[3]{};
    DebrisViewRef b_piece{};
    uint32_t b_type{};
    uint32_t b_seat{};
    uint32_t b_count{};
    uint32_t b_dirty{};
    DebrisViewRef b_owner{};
    DebrisViewRef b_root{};
    int16_t b_pitch{};
    int16_t b_heading{};
    int16_t b_bank{};
    uint16_t b_stamp{};
    uint32_t b_flags{};
    DebrisViewRef match{};
    DebrisViewRef session{};
    /// Index into debris_view_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into debris_view_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DebrisViewCase debris_view_cases[] = {
    {"view 0 0",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     0u,
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1048576, 0, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     2u,
     {2637824, 196608, 2719744},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     1u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     0,
     0,
     0,
     0},
    {"view 0 1",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     0u,
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {debris_view_a, 0},
     {-1, 0},
     {debris_view_b, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1048576, 0, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     1u,
     {2637824, 196608, 2719744},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     0u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     0,
     0,
     0,
     0},
    {"view 0 2",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     0u,
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {3u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {debris_view_a, 0},
     {-1, 0},
     {debris_view_b, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1048576, 0, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     0u,
     {2637824, 196608, 2719744},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     3u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     0,
     27,
     0,
     1},
    {"view 0 3",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     0u,
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {1u, 1u, 1u, 1u, 1u, 3u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {debris_view_a, 0},
     {-1, 0},
     {debris_view_b, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1048576, 0, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     3u,
     {2637824, 196608, 2719744},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     4u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     27,
     29,
     1,
     1},
    {"view 0 4",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     0u,
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {3u, 1u, 1u, 1u, 1u, 3u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {debris_view_b, 0},
     {-1, 0},
     {debris_view_a, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1048576, 0, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     4u,
     {2637824, 196608, 2719744},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     6u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     56,
     35,
     2,
     2},
    {"view 0 5",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     0u,
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {3u, 1u, 1u, 1u, 1u, 3u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {debris_view_a, 0},
     {debris_view_b, 0},
     {-1, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1048576, 0, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     6u,
     {2637824, 196608, 2719744},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     2u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     91,
     38,
     4,
     2},
    {"view 0 6",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     0u,
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {3u, 1u, 1u, 1u, 1u, 3u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {-1, 0},
     {debris_view_b, 0},
     {debris_view_a, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1048576, 0, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     2u,
     {2637824, 196608, 2719744},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     1u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     129,
     35,
     6,
     2},
    {"view 0 7",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     0u,
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {3u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {-1, 0},
     {-1, 0},
     {debris_view_a, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1048576, 0, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     1u,
     {2637824, 196608, 2719744},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     0u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     164,
     27,
     8,
     1},
    {"view 0 8",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     0u,
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u},
     {debris_view_a, 0},
     {-1, 0},
     {debris_view_b, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1032192, 0, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     0u,
     {5242880, 0, 2621440},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     3u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     191,
     0,
     9,
     0},
    {"view 0 9",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     0u,
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u, 3u},
     {debris_view_a, 0},
     {-1, 0},
     {debris_view_b, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1048576, 65536, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     3u,
     {5177344, -65536, 5210112},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     4u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     191,
     0,
     9,
     0},
    {"view 0 10",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     0u,
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {3u, 1u, 1u, 1u, 1u, 3u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {debris_view_a, 0},
     {-1, 0},
     {debris_view_b, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {2064384, 65536, 2097152},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     4u,
     {2162688, 983040, 2555904},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     6u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     191,
     29,
     9,
     1},
    {"view 1 0",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     1u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1048576, 0, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     2u,
     {2637824, 196608, 2719744},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     1u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     220,
     0,
     10,
     0},
    {"view 1 1",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     1u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {debris_view_a, 0},
     {-1, 0},
     {debris_view_b, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1048576, 0, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     1u,
     {2637824, 196608, 2719744},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     0u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     220,
     0,
     10,
     0},
    {"view 1 2",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     1u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {debris_view_a, 0},
     {-1, 0},
     {debris_view_b, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1048576, 0, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     0u,
     {2637824, 196608, 2719744},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     3u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     220,
     27,
     10,
     1},
    {"view 1 3",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     1u,
     {0u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {debris_view_a, 0},
     {-1, 0},
     {debris_view_b, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1048576, 0, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     3u,
     {2637824, 196608, 2719744},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     4u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     247,
     29,
     11,
     1},
    {"view 1 4",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     1u,
     {1u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {debris_view_b, 0},
     {-1, 0},
     {debris_view_a, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1048576, 0, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     4u,
     {2637824, 196608, 2719744},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     6u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     276,
     35,
     12,
     2},
    {"view 1 5",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     1u,
     {1u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {debris_view_a, 0},
     {debris_view_b, 0},
     {-1, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1048576, 0, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     6u,
     {2637824, 196608, 2719744},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     2u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     311,
     38,
     14,
     2},
    {"view 1 6",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     1u,
     {1u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {-1, 0},
     {debris_view_b, 0},
     {debris_view_a, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1048576, 0, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     2u,
     {2637824, 196608, 2719744},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     1u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     349,
     35,
     16,
     2},
    {"view 1 7",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     1u,
     {1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {-1, 0},
     {-1, 0},
     {debris_view_a, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1048576, 0, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     1u,
     {2637824, 196608, 2719744},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     0u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     384,
     27,
     18,
     1},
    {"view 1 8",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     1u,
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {debris_view_a, 0},
     {-1, 0},
     {debris_view_b, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1032192, 0, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     0u,
     {5242880, 0, 2621440},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     3u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     411,
     0,
     19,
     0},
    {"view 1 9",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     1u,
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {debris_view_a, 0},
     {-1, 0},
     {debris_view_b, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {1048576, 65536, 1048576},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     3u,
     {5177344, -65536, 5210112},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     4u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     411,
     0,
     19,
     0},
    {"view 1 10",
     {debris_view_pool, 0},
     16,
     16,
     63,
     63,
     1u,
     {debris_view_los, 0},
     4u,
     4u,
     {debris_view_grid, 0},
     {debris_view_settings, 0},
     1u,
     {1u, 0u, 0u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     {debris_view_a, 0},
     {-1, 0},
     {debris_view_b, 0},
     {34, 73, -89},
     18,
     12,
     321,
     942u,
     {-1, 0},
     11u,
     {2064384, 65536, 2097152},
     {debris_view_a, 540},
     80u,
     1126236162u,
     7u,
     4u,
     {-1, 0},
     {debris_view_a, 540},
     -91,
     432,
     -32000,
     2334u,
     4u,
     {2162688, 983040, 2555904},
     {debris_view_b, 540},
     81u,
     1126236163u,
     8u,
     4u,
     {-1, 0},
     {debris_view_b, 540},
     -92,
     433,
     -31999,
     2335u,
     6u,
     {debris_view_game, 0},
     {debris_view_state, 0},
     411,
     29,
     19,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DebrisViewChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DebrisViewChange debris_view_changes[] = {
    {debris_view_pool, 11628, 0x00}, {debris_view_pool, 11630, 0x10},
    {debris_view_pool, 11632, 0x00}, {debris_view_pool, 11636, 0x00},
    {debris_view_pool, 11637, 0x00}, {debris_view_pool, 11638, 0x10},
    {debris_view_pool, 11639, 0x00}, {debris_view_pool, 11648, 0x00},
    {debris_view_pool, 11649, 0x83}, {debris_view_pool, 11650, 0xb0},
    {debris_view_pool, 11651, 0x01}, {debris_view_pool, 11652, 0xa5},
    {debris_view_pool, 11653, 0xff}, {debris_view_pool, 11704, 0x50},
    {debris_view_pool, 11705, 0x00}, {debris_view_pool, 11716, 0x50},
    {debris_view_pool, 11717, 0xe3}, {debris_view_pool, 11718, 0x01},
    {debris_view_pool, 11719, 0x38}, {debris_view_pool, 11777, 0x02},
    {debris_view_a, 88, 0x01},       {debris_view_a, 92, 0x04},
    {debris_view_a, 93, 0xe1},       {debris_view_a, 94, 0x01},
    {debris_view_a, 95, 0x38},       {debris_view_a, 580, 0x00},
    {debris_view_a, 581, 0x00},      {debris_view_pool, 11628, 0x00},
    {debris_view_pool, 11629, 0x40}, {debris_view_pool, 11630, 0x28},
    {debris_view_pool, 11632, 0x00}, {debris_view_pool, 11634, 0x03},
    {debris_view_pool, 11636, 0x00}, {debris_view_pool, 11637, 0x80},
    {debris_view_pool, 11638, 0x29}, {debris_view_pool, 11639, 0x00},
    {debris_view_pool, 11648, 0x01}, {debris_view_pool, 11649, 0x83},
    {debris_view_pool, 11650, 0xb1}, {debris_view_pool, 11651, 0x01},
    {debris_view_pool, 11652, 0xa4}, {debris_view_pool, 11653, 0xff},
    {debris_view_pool, 11704, 0x51}, {debris_view_pool, 11705, 0x00},
    {debris_view_pool, 11716, 0x50}, {debris_view_pool, 11717, 0xe6},
    {debris_view_pool, 11718, 0x01}, {debris_view_pool, 11719, 0x38},
    {debris_view_pool, 11777, 0x03}, {debris_view_b, 88, 0x01},
    {debris_view_b, 92, 0x04},       {debris_view_b, 93, 0xe1},
    {debris_view_b, 94, 0x01},       {debris_view_b, 95, 0x38},
    {debris_view_b, 580, 0x00},      {debris_view_b, 581, 0x00},
    {debris_view_pool, 11628, 0x00}, {debris_view_pool, 11630, 0x10},
    {debris_view_pool, 11632, 0x00}, {debris_view_pool, 11636, 0x00},
    {debris_view_pool, 11637, 0x00}, {debris_view_pool, 11638, 0x10},
    {debris_view_pool, 11639, 0x00}, {debris_view_pool, 11648, 0x00},
    {debris_view_pool, 11649, 0x83}, {debris_view_pool, 11650, 0xb0},
    {debris_view_pool, 11651, 0x01}, {debris_view_pool, 11652, 0xa5},
    {debris_view_pool, 11653, 0xff}, {debris_view_pool, 11704, 0x50},
    {debris_view_pool, 11705, 0x00}, {debris_view_pool, 11716, 0x50},
    {debris_view_pool, 11717, 0xe3}, {debris_view_pool, 11718, 0x01},
    {debris_view_pool, 11719, 0x38}, {debris_view_pool, 11777, 0x02},
    {debris_view_a, 88, 0x01},       {debris_view_a, 92, 0x04},
    {debris_view_a, 93, 0xe1},       {debris_view_a, 94, 0x01},
    {debris_view_a, 95, 0x38},       {debris_view_a, 580, 0x00},
    {debris_view_a, 581, 0x00},      {debris_view_b, 84, 0x00},
    {debris_view_b, 88, 0x01},       {debris_view_b, 92, 0x04},
    {debris_view_b, 93, 0xe1},       {debris_view_b, 94, 0x01},
    {debris_view_b, 95, 0x38},       {debris_view_b, 580, 0x00},
    {debris_view_b, 581, 0x00},      {debris_view_pool, 11628, 0x00},
    {debris_view_pool, 11629, 0x40}, {debris_view_pool, 11630, 0x28},
    {debris_view_pool, 11632, 0x00}, {debris_view_pool, 11634, 0x03},
    {debris_view_pool, 11636, 0x00}, {debris_view_pool, 11637, 0x80},
    {debris_view_pool, 11638, 0x29}, {debris_view_pool, 11639, 0x00},
    {debris_view_pool, 11648, 0x01}, {debris_view_pool, 11649, 0x83},
    {debris_view_pool, 11650, 0xb1}, {debris_view_pool, 11651, 0x01},
    {debris_view_pool, 11652, 0xa4}, {debris_view_pool, 11653, 0xff},
    {debris_view_pool, 11704, 0x51}, {debris_view_pool, 11705, 0x00},
    {debris_view_pool, 11716, 0x50}, {debris_view_pool, 11717, 0xe6},
    {debris_view_pool, 11718, 0x01}, {debris_view_pool, 11719, 0x38},
    {debris_view_pool, 11777, 0x03}, {debris_view_a, 84, 0x00},
    {debris_view_a, 88, 0x01},       {debris_view_a, 92, 0x04},
    {debris_view_a, 93, 0xe1},       {debris_view_a, 94, 0x01},
    {debris_view_a, 95, 0x38},       {debris_view_a, 580, 0x00},
    {debris_view_a, 581, 0x00},      {debris_view_b, 84, 0x00},
    {debris_view_b, 88, 0x01},       {debris_view_b, 92, 0x04},
    {debris_view_b, 93, 0xe1},       {debris_view_b, 94, 0x01},
    {debris_view_b, 95, 0x38},       {debris_view_b, 580, 0x00},
    {debris_view_b, 581, 0x00},      {debris_view_pool, 11628, 0x00},
    {debris_view_pool, 11630, 0x10}, {debris_view_pool, 11632, 0x00},
    {debris_view_pool, 11636, 0x00}, {debris_view_pool, 11637, 0x00},
    {debris_view_pool, 11638, 0x10}, {debris_view_pool, 11639, 0x00},
    {debris_view_pool, 11648, 0x00}, {debris_view_pool, 11649, 0x83},
    {debris_view_pool, 11650, 0xb0}, {debris_view_pool, 11651, 0x01},
    {debris_view_pool, 11652, 0xa5}, {debris_view_pool, 11653, 0xff},
    {debris_view_pool, 11704, 0x50}, {debris_view_pool, 11705, 0x00},
    {debris_view_pool, 11716, 0x50}, {debris_view_pool, 11717, 0xe3},
    {debris_view_pool, 11718, 0x01}, {debris_view_pool, 11719, 0x38},
    {debris_view_pool, 11777, 0x02}, {debris_view_a, 84, 0x00},
    {debris_view_a, 88, 0x01},       {debris_view_a, 92, 0x04},
    {debris_view_a, 93, 0xe1},       {debris_view_a, 94, 0x01},
    {debris_view_a, 95, 0x38},       {debris_view_a, 580, 0x00},
    {debris_view_a, 581, 0x00},      {debris_view_b, 88, 0x01},
    {debris_view_b, 92, 0x04},       {debris_view_b, 93, 0xe1},
    {debris_view_b, 94, 0x01},       {debris_view_b, 95, 0x38},
    {debris_view_b, 580, 0x00},      {debris_view_b, 581, 0x00},
    {debris_view_pool, 11628, 0x00}, {debris_view_pool, 11630, 0x10},
    {debris_view_pool, 11632, 0x00}, {debris_view_pool, 11636, 0x00},
    {debris_view_pool, 11637, 0x00}, {debris_view_pool, 11638, 0x10},
    {debris_view_pool, 11639, 0x00}, {debris_view_pool, 11648, 0x00},
    {debris_view_pool, 11649, 0x83}, {debris_view_pool, 11650, 0xb0},
    {debris_view_pool, 11651, 0x01}, {debris_view_pool, 11652, 0xa5},
    {debris_view_pool, 11653, 0xff}, {debris_view_pool, 11704, 0x50},
    {debris_view_pool, 11705, 0x00}, {debris_view_pool, 11716, 0x50},
    {debris_view_pool, 11717, 0xe3}, {debris_view_pool, 11718, 0x01},
    {debris_view_pool, 11719, 0x38}, {debris_view_pool, 11777, 0x02},
    {debris_view_a, 88, 0x01},       {debris_view_a, 92, 0x04},
    {debris_view_a, 93, 0xe1},       {debris_view_a, 94, 0x01},
    {debris_view_a, 95, 0x38},       {debris_view_a, 580, 0x00},
    {debris_view_a, 581, 0x00},      {debris_view_pool, 11628, 0x00},
    {debris_view_pool, 11630, 0x21}, {debris_view_pool, 11632, 0x00},
    {debris_view_pool, 11634, 0x0f}, {debris_view_pool, 11636, 0x00},
    {debris_view_pool, 11637, 0x00}, {debris_view_pool, 11638, 0x27},
    {debris_view_pool, 11639, 0x00}, {debris_view_pool, 11648, 0x01},
    {debris_view_pool, 11649, 0x83}, {debris_view_pool, 11650, 0xb1},
    {debris_view_pool, 11651, 0x01}, {debris_view_pool, 11652, 0xa4},
    {debris_view_pool, 11653, 0xff}, {debris_view_pool, 11704, 0x51},
    {debris_view_pool, 11705, 0x00}, {debris_view_pool, 11716, 0x50},
    {debris_view_pool, 11717, 0xe6}, {debris_view_pool, 11718, 0x01},
    {debris_view_pool, 11719, 0x38}, {debris_view_pool, 11777, 0x03},
    {debris_view_b, 84, 0x00},       {debris_view_b, 88, 0x01},
    {debris_view_b, 92, 0x04},       {debris_view_b, 93, 0xe1},
    {debris_view_b, 94, 0x01},       {debris_view_b, 95, 0x38},
    {debris_view_b, 580, 0x00},      {debris_view_b, 581, 0x00},
    {debris_view_pool, 11628, 0x00}, {debris_view_pool, 11630, 0x10},
    {debris_view_pool, 11632, 0x00}, {debris_view_pool, 11636, 0x00},
    {debris_view_pool, 11637, 0x00}, {debris_view_pool, 11638, 0x10},
    {debris_view_pool, 11639, 0x00}, {debris_view_pool, 11648, 0x00},
    {debris_view_pool, 11649, 0x83}, {debris_view_pool, 11650, 0xb0},
    {debris_view_pool, 11651, 0x01}, {debris_view_pool, 11652, 0xa5},
    {debris_view_pool, 11653, 0xff}, {debris_view_pool, 11704, 0x50},
    {debris_view_pool, 11705, 0x00}, {debris_view_pool, 11716, 0x50},
    {debris_view_pool, 11717, 0xe3}, {debris_view_pool, 11718, 0x01},
    {debris_view_pool, 11719, 0x38}, {debris_view_pool, 11777, 0x02},
    {debris_view_a, 88, 0x01},       {debris_view_a, 92, 0x04},
    {debris_view_a, 93, 0xe1},       {debris_view_a, 94, 0x01},
    {debris_view_a, 95, 0x38},       {debris_view_a, 580, 0x00},
    {debris_view_a, 581, 0x00},      {debris_view_pool, 11628, 0x00},
    {debris_view_pool, 11629, 0x40}, {debris_view_pool, 11630, 0x28},
    {debris_view_pool, 11632, 0x00}, {debris_view_pool, 11634, 0x03},
    {debris_view_pool, 11636, 0x00}, {debris_view_pool, 11637, 0x80},
    {debris_view_pool, 11638, 0x29}, {debris_view_pool, 11639, 0x00},
    {debris_view_pool, 11648, 0x01}, {debris_view_pool, 11649, 0x83},
    {debris_view_pool, 11650, 0xb1}, {debris_view_pool, 11651, 0x01},
    {debris_view_pool, 11652, 0xa4}, {debris_view_pool, 11653, 0xff},
    {debris_view_pool, 11704, 0x51}, {debris_view_pool, 11705, 0x00},
    {debris_view_pool, 11716, 0x50}, {debris_view_pool, 11717, 0xe6},
    {debris_view_pool, 11718, 0x01}, {debris_view_pool, 11719, 0x38},
    {debris_view_pool, 11777, 0x03}, {debris_view_b, 88, 0x01},
    {debris_view_b, 92, 0x04},       {debris_view_b, 93, 0xe1},
    {debris_view_b, 94, 0x01},       {debris_view_b, 95, 0x38},
    {debris_view_b, 580, 0x00},      {debris_view_b, 581, 0x00},
    {debris_view_pool, 11628, 0x00}, {debris_view_pool, 11630, 0x10},
    {debris_view_pool, 11632, 0x00}, {debris_view_pool, 11636, 0x00},
    {debris_view_pool, 11637, 0x00}, {debris_view_pool, 11638, 0x10},
    {debris_view_pool, 11639, 0x00}, {debris_view_pool, 11648, 0x00},
    {debris_view_pool, 11649, 0x83}, {debris_view_pool, 11650, 0xb0},
    {debris_view_pool, 11651, 0x01}, {debris_view_pool, 11652, 0xa5},
    {debris_view_pool, 11653, 0xff}, {debris_view_pool, 11704, 0x50},
    {debris_view_pool, 11705, 0x00}, {debris_view_pool, 11716, 0x50},
    {debris_view_pool, 11717, 0xe3}, {debris_view_pool, 11718, 0x01},
    {debris_view_pool, 11719, 0x38}, {debris_view_pool, 11777, 0x02},
    {debris_view_a, 88, 0x01},       {debris_view_a, 92, 0x04},
    {debris_view_a, 93, 0xe1},       {debris_view_a, 94, 0x01},
    {debris_view_a, 95, 0x38},       {debris_view_a, 580, 0x00},
    {debris_view_a, 581, 0x00},      {debris_view_b, 84, 0x00},
    {debris_view_b, 88, 0x01},       {debris_view_b, 92, 0x04},
    {debris_view_b, 93, 0xe1},       {debris_view_b, 94, 0x01},
    {debris_view_b, 95, 0x38},       {debris_view_b, 580, 0x00},
    {debris_view_b, 581, 0x00},      {debris_view_pool, 11628, 0x00},
    {debris_view_pool, 11629, 0x40}, {debris_view_pool, 11630, 0x28},
    {debris_view_pool, 11632, 0x00}, {debris_view_pool, 11634, 0x03},
    {debris_view_pool, 11636, 0x00}, {debris_view_pool, 11637, 0x80},
    {debris_view_pool, 11638, 0x29}, {debris_view_pool, 11639, 0x00},
    {debris_view_pool, 11648, 0x01}, {debris_view_pool, 11649, 0x83},
    {debris_view_pool, 11650, 0xb1}, {debris_view_pool, 11651, 0x01},
    {debris_view_pool, 11652, 0xa4}, {debris_view_pool, 11653, 0xff},
    {debris_view_pool, 11704, 0x51}, {debris_view_pool, 11705, 0x00},
    {debris_view_pool, 11716, 0x50}, {debris_view_pool, 11717, 0xe6},
    {debris_view_pool, 11718, 0x01}, {debris_view_pool, 11719, 0x38},
    {debris_view_pool, 11777, 0x03}, {debris_view_a, 84, 0x00},
    {debris_view_a, 88, 0x01},       {debris_view_a, 92, 0x04},
    {debris_view_a, 93, 0xe1},       {debris_view_a, 94, 0x01},
    {debris_view_a, 95, 0x38},       {debris_view_a, 580, 0x00},
    {debris_view_a, 581, 0x00},      {debris_view_b, 84, 0x00},
    {debris_view_b, 88, 0x01},       {debris_view_b, 92, 0x04},
    {debris_view_b, 93, 0xe1},       {debris_view_b, 94, 0x01},
    {debris_view_b, 95, 0x38},       {debris_view_b, 580, 0x00},
    {debris_view_b, 581, 0x00},      {debris_view_pool, 11628, 0x00},
    {debris_view_pool, 11630, 0x10}, {debris_view_pool, 11632, 0x00},
    {debris_view_pool, 11636, 0x00}, {debris_view_pool, 11637, 0x00},
    {debris_view_pool, 11638, 0x10}, {debris_view_pool, 11639, 0x00},
    {debris_view_pool, 11648, 0x00}, {debris_view_pool, 11649, 0x83},
    {debris_view_pool, 11650, 0xb0}, {debris_view_pool, 11651, 0x01},
    {debris_view_pool, 11652, 0xa5}, {debris_view_pool, 11653, 0xff},
    {debris_view_pool, 11704, 0x50}, {debris_view_pool, 11705, 0x00},
    {debris_view_pool, 11716, 0x50}, {debris_view_pool, 11717, 0xe3},
    {debris_view_pool, 11718, 0x01}, {debris_view_pool, 11719, 0x38},
    {debris_view_pool, 11777, 0x02}, {debris_view_a, 84, 0x00},
    {debris_view_a, 88, 0x01},       {debris_view_a, 92, 0x04},
    {debris_view_a, 93, 0xe1},       {debris_view_a, 94, 0x01},
    {debris_view_a, 95, 0x38},       {debris_view_a, 580, 0x00},
    {debris_view_a, 581, 0x00},      {debris_view_b, 88, 0x01},
    {debris_view_b, 92, 0x04},       {debris_view_b, 93, 0xe1},
    {debris_view_b, 94, 0x01},       {debris_view_b, 95, 0x38},
    {debris_view_b, 580, 0x00},      {debris_view_b, 581, 0x00},
    {debris_view_pool, 11628, 0x00}, {debris_view_pool, 11630, 0x10},
    {debris_view_pool, 11632, 0x00}, {debris_view_pool, 11636, 0x00},
    {debris_view_pool, 11637, 0x00}, {debris_view_pool, 11638, 0x10},
    {debris_view_pool, 11639, 0x00}, {debris_view_pool, 11648, 0x00},
    {debris_view_pool, 11649, 0x83}, {debris_view_pool, 11650, 0xb0},
    {debris_view_pool, 11651, 0x01}, {debris_view_pool, 11652, 0xa5},
    {debris_view_pool, 11653, 0xff}, {debris_view_pool, 11704, 0x50},
    {debris_view_pool, 11705, 0x00}, {debris_view_pool, 11716, 0x50},
    {debris_view_pool, 11717, 0xe3}, {debris_view_pool, 11718, 0x01},
    {debris_view_pool, 11719, 0x38}, {debris_view_pool, 11777, 0x02},
    {debris_view_a, 88, 0x01},       {debris_view_a, 92, 0x04},
    {debris_view_a, 93, 0xe1},       {debris_view_a, 94, 0x01},
    {debris_view_a, 95, 0x38},       {debris_view_a, 580, 0x00},
    {debris_view_a, 581, 0x00},      {debris_view_pool, 11628, 0x00},
    {debris_view_pool, 11630, 0x21}, {debris_view_pool, 11632, 0x00},
    {debris_view_pool, 11634, 0x0f}, {debris_view_pool, 11636, 0x00},
    {debris_view_pool, 11637, 0x00}, {debris_view_pool, 11638, 0x27},
    {debris_view_pool, 11639, 0x00}, {debris_view_pool, 11648, 0x01},
    {debris_view_pool, 11649, 0x83}, {debris_view_pool, 11650, 0xb1},
    {debris_view_pool, 11651, 0x01}, {debris_view_pool, 11652, 0xa4},
    {debris_view_pool, 11653, 0xff}, {debris_view_pool, 11704, 0x51},
    {debris_view_pool, 11705, 0x00}, {debris_view_pool, 11716, 0x50},
    {debris_view_pool, 11717, 0xe6}, {debris_view_pool, 11718, 0x01},
    {debris_view_pool, 11719, 0x38}, {debris_view_pool, 11777, 0x03},
    {debris_view_b, 84, 0x00},       {debris_view_b, 88, 0x01},
    {debris_view_b, 92, 0x04},       {debris_view_b, 93, 0xe1},
    {debris_view_b, 94, 0x01},       {debris_view_b, 95, 0x38},
    {debris_view_b, 580, 0x00},      {debris_view_b, 581, 0x00},
};

enum DebrisViewCalled : uint8_t { debris_view_calls_paint };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DebrisViewCall {
    DebrisViewCalled called{};
    uint8_t argument_count{};
    DebrisViewRef arguments[1]{};
    DebrisViewRef result{};
};

inline constexpr DebrisViewCall debris_view_calls[] = {
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
    {debris_view_calls_paint, 1, {{debris_view_pool, 11524}}, {-1, 0}},
};
// End of reference cases qkvjgmvzjj.

using sim::script::calls::FlyingBlock;

/// World sprites and model previews read the same viewport and coverage.
struct EffectView {
    KingdomsGame game{};
    KingdomsMatchSettings settings{};
    sim::visibility::SightBuffers sight{};
    std::array<uint16_t, 16> words{};
    std::array<uint8_t, 16> bytes{};

    explicit EffectView(const auto& row) {
        game.periodic_seat = row.game_viewer;
        game.view_x = row.game_left;
        game.view_y = row.game_top;
        game.map_x = std::bit_cast<float>(row.game_width);
        game.map_y = std::bit_cast<float>(row.game_height);
        auto& player = game.players[row.game_viewer];
        player.los_pitch = row.game_pitch;
        player.los_rows = row.game_rows;
        settings.los_on = row.settings_fog;
        words = std::to_array(row.grid_words);
        bytes = std::to_array(row.los_cells);
        sight.grid = words.data();
        sight.los[row.game_viewer] = bytes.data();
    }
};

/// Positions and angles seen by the model draw, in call order.
struct PreviewSample {
    int32_t x, y, z;
    uint16_t bank, heading, pitch;
};

constexpr PreviewSample samples[] = {
    {1048576, 0, 1048576, 33536, 432, 65445},      {2637824, 196608, 2719744, 33537, 433, 65444},
    {2637824, 196608, 2719744, 33537, 433, 65444}, {1048576, 0, 1048576, 33536, 432, 65445},
    {1048576, 0, 1048576, 33536, 432, 65445},      {2637824, 196608, 2719744, 33537, 433, 65444},
    {2637824, 196608, 2719744, 33537, 433, 65444}, {1048576, 0, 1048576, 33536, 432, 65445},
    {1048576, 0, 1048576, 33536, 432, 65445},      {2162688, 983040, 2555904, 33537, 433, 65444},
    {1048576, 0, 1048576, 33536, 432, 65445},      {2637824, 196608, 2719744, 33537, 433, 65444},
    {2637824, 196608, 2719744, 33537, 433, 65444}, {1048576, 0, 1048576, 33536, 432, 65445},
    {1048576, 0, 1048576, 33536, 432, 65445},      {2637824, 196608, 2719744, 33537, 433, 65444},
    {2637824, 196608, 2719744, 33537, 433, 65444}, {1048576, 0, 1048576, 33536, 432, 65445},
    {1048576, 0, 1048576, 33536, 432, 65445},      {2162688, 983040, 2555904, 33537, 433, 65444},
};

struct FlyingModels {
    const Buffers& buffers;
    EffectStorage& storage;
    size_t next;
    const size_t end;

    static void paint(void* context, const KingdomsUnit& unit, FlyingBlock& block) {
        auto& self = *static_cast<FlyingModels*>(context);
        OA_CHECK(self.next < self.end);
        if (self.next >= self.end)
            return;
        const auto& call = debris_view_calls[self.next];
        OA_CHECK(call.called == debris_view_calls_paint && call.argument_count == 1);
        OA_CHECK(&self.storage.flying_block(unit.script_machine) == &block);
        OA_CHECK(&unit == &self.storage.pool.preview);
        OA_CHECK(block.machine.unit == self.buffers(call.arguments[0]));
        const auto& sample = samples[self.next++];
        OA_CHECK(unit.pos_x == sample.x && unit.pos_y == sample.y && unit.pos_z == sample.z);
        OA_CHECK(
            unit.bank == sample.bank && unit.heading == sample.heading && unit.pitch == sample.pitch
        );
        OA_CHECK(
            unit.def == block.request.definition && unit.seat_byte == uint8_t(block.request.seat)
        );
        OA_CHECK(
            unit.script_machine == self.storage.cache_base + block.request.piece -
                                       offsetof(FlyingBlock, root) + offsetof(FlyingBlock, machine)
        );
    }
};

void check_flying_models() {
    const Buffers b{
        106392, 12, 24, 16, 32, sizeof(EffectPool), sizeof(FlyingBlock), sizeof(FlyingBlock)
    };
    for (const auto& row : debris_view_cases) {
        EffectView view(row);
        EffectStorage storage{};
        storage.pool_base = b(row.manager);
        storage.cache_base = b.base.at(debris_view_a) - sizeof(storage.cache.first);
        auto& pool = render_init_effect_pool(storage);
        auto distance = [&](DebrisViewRef ref) -> oa_ref32 {
            return b(ref) ? b(ref) - storage.cache_base : 0;
        };
        pool.slots[0] = distance(row.pool_first);
        pool.slots[51] = distance(row.pool_middle);
        pool.slots[99] = distance(row.pool_last);
        auto& unit = pool.preview;
        unit.pos_x = row.pool_position[0];
        unit.pos_y = row.pool_position[1];
        unit.pos_z = row.pool_position[2];
        unit.bank = uint16_t(row.pool_bank);
        unit.heading = uint16_t(row.pool_heading);
        unit.pitch = uint16_t(row.pool_pitch);
        unit.def = row.pool_type;
        unit.script_machine = b(row.pool_model);
        unit.seat_byte = row.pool_seat;
        auto put = [&](int id,
                       const int32_t* pos,
                       DebrisViewRef piece,
                       uint32_t type,
                       uint32_t seat,
                       uint32_t count,
                       uint32_t dirty,
                       DebrisViewRef owner,
                       DebrisViewRef root,
                       int16_t pitch,
                       int16_t heading,
                       int16_t bank,
                       uint16_t stamp,
                       uint32_t flags) -> FlyingBlock& {
            const auto offset = b.base.at(size_t(id)) - b.base.at(debris_view_a);
            auto& block = *new (storage.cache.remaining.data() + offset) FlyingBlock{};
            block.request.position = {pos[0], pos[1], pos[2]};
            block.request.piece = distance(piece);
            block.request.definition = type;
            block.request.seat = seat;
            block.machine.draw_count = count;
            block.machine.transform_dirty = dirty;
            block.machine.unit = b(owner);
            block.machine.root_piece = distance(root);
            block.root.pitch = pitch;
            block.root.heading = heading;
            block.root.bank = bank;
            block.root.transform_stamp = stamp;
            block.root.flags = uint16_t(flags);
            return block;
        };
        auto& a =
            put(debris_view_a,
                row.a_position,
                row.a_piece,
                row.a_type,
                row.a_seat,
                row.a_count,
                row.a_dirty,
                row.a_owner,
                row.a_root,
                row.a_pitch,
                row.a_heading,
                row.a_bank,
                row.a_stamp,
                row.a_flags);
        const auto before_a = a;
        auto& piece_b =
            put(debris_view_b,
                row.b_position,
                row.b_piece,
                row.b_type,
                row.b_seat,
                row.b_count,
                row.b_dirty,
                row.b_owner,
                row.b_root,
                row.b_pitch,
                row.b_heading,
                row.b_bank,
                row.b_stamp,
                row.b_flags);
        const auto before_b = piece_b;
        const auto before = pool;
        FlyingModels calls{b, storage, row.first_call, row.first_call + row.call_count};
        render_draw_flying_pieces(
            storage, view.game, view.settings, view.sight, {&calls, FlyingModels::paint}
        );
        OA_CHECK(calls.next == calls.end);
        check_record(row, debris_view_changes, debris_view_pool, before, pool);
        check_record(row, debris_view_changes, debris_view_a, before_a, a);
        check_record(row, debris_view_changes, debris_view_b, before_b, piece_b);
    }
}

void check_visible_sprites() {
    for (const auto& row : world_nodes_cases) {
        EffectView view(row);
        constexpr oa_ref32 base = 1;
        const auto link = [](WorldNodesRef ref) -> oa_ref32 {
            OA_CHECK(ref.buffer >= world_nodes_sentinel && ref.buffer <= world_nodes_c);
            return base +
                   static_cast<oa_ref32>(ref.buffer - world_nodes_sentinel) * sizeof(SpriteNode);
        };
        SpriteNode nodes[4]{};
        nodes[0].next = link(row.sentinel_first);
        const auto put = [&](size_t i,
                             WorldNodesRef next,
                             const int32_t* p,
                             uint16_t frame,
                             WorldNodesRef images) {
            auto& node = nodes[i];
            node.next = link(next);
            node.sprite.position = {p[0], p[1], p[2]};
            node.sprite.cursor.frame = frame;
            node.sprite.cursor.sequence = images.buffer == world_nodes_frames ? 1 : 0;
        };
        put(1, row.a_next, row.a_position, row.a_frame, row.a_sequence);
        put(2, row.b_next, row.b_position, row.b_frame, row.b_sequence);
        put(3, row.c_next, row.c_position, row.c_frame, row.c_sequence);
        VisibleFrames trace{
            {},
            {row.frames_first, row.frames_second, row.frames_third},
            std::span{world_nodes_calls}.subspan(row.first_call, row.call_count)
        };
        trace.images.frames.resize(3);
        gui_draw_visible_effect_nodes(
            {{base, nodes}, base},
            view.game,
            view.settings,
            view.sight,
            {&trace, VisibleFrames::sequence, VisibleFrames::draw}
        );
        OA_CHECK(trace.calls.empty());
    }
}

void check_sprites() {
    check_visible_sprites();
    check_energy_pass<
        behind_calls_draw,
        behind_calls_holder,
        behind_calls_enter,
        behind_calls_leave>(behind_cases, behind_calls, render_draw_energy_behind);
    check_energy_pass<
        infront_calls_draw,
        infront_calls_holder,
        infront_calls_enter,
        infront_calls_leave>(infront_cases, infront_calls, render_draw_energy_in_front);
    check_flying_models();
    check_list(loading_cases, loading_changes, loading_calls, [](WorldSprites& l, PictureHooks) {
        render_clear_effects_while_loading(l);
    });
    check_list(leave_cases, leave_changes, leave_calls, [](WorldSprites& l, PictureHooks) {
        render_clear_effects_on_leave(l);
    });
    check_list(advance_cases, advance_changes, advance_calls, render_advance_effect_nodes);
    check_plays(plays_cases);
    check_plays(playvisits_cases);
    check_plays(plays_cases, true);
    check_plays(playvisits_cases, true);
}

void check_pool() {
    const Buffers b{11836, 100000};
    for (const auto& c : start_cases) {
        EffectStorage s{};
        s.pool_base = b(c.pool_ref);
        s.cache_base = b(start_calls[c.first_call].result);
        s.pool.effects.active = c.pool_active;
        s.pool.effects.nodes[299].next = c.pool_last_link;
        s.pool.slots[0] = c.pool_first_slot;
        s.pool.slots[99] = c.pool_last_slot;
        s.pool.preview.type_index = uint16_t(c.pool_first_word);
        s.pool.preview.flag_tail = c.pool_last_word;
        s.pool.capacity = static_cast<int32_t>(c.pool_cache[0]);
        s.pool.storage = c.pool_cache[1];
        s.pool.cursor = static_cast<int32_t>(c.pool_cache[2]);
        s.pool.held = c.pool_cache[3];
        const auto before = s.pool;
        s.cache.first.owner = c.cache_owner;
        const auto cache = s.cache;
        auto& pool = render_init_effect_pool(s);
        OA_CHECK(&pool == &s.pool);
        OA_CHECK(pool.free_head == b(c.result));
        OA_CHECK(static_cast<uint32_t>(pool.capacity) == b(start_calls[c.first_call].arguments[1]));
        check_record(c, start_changes, start_pool, before, pool);
        check_record(c, start_changes, start_cache, cache, s.cache);
    }
    for (const auto& c : take_cases) {
        EffectStorage s{};
        s.pool_base = b(c.pool_ref);
        s.pool.free_head = b(c.pool_free_head);
        s.pool.effects.active = b(c.pool_active);
        s.pool.effects.nodes[0].next = b(c.pool_next);
        const auto before = s.pool;
        OA_CHECK(render_pop_effect_freelist(s) == b(c.result));
        check_record(c, take_changes, take_pool, before, s.pool);
    }
}

ExplosionClasses make_classes() {
    return {2, std::make_unique<ExplosionClass[]>(2)};
}

void check_classes() {
    const Buffers b{24, 16, 24};
    auto choices = make_classes();
    auto& items = choices.sequences[b.base[choose_items]];
    items = std::make_unique<oa_ref32[]>(4);
    for (const auto& c : choose_cases) {
        std::copy_n(c.items_ids, 4, items.get());
        choices.rows[0] = {b(c.table_name_a), c.table_count_a, b(c.table_array_a)};
        choices.rows[1] = {b(c.table_name_b), c.table_count_b, b(c.table_array_b)};
        auto random = c.stream_seed;
        OA_CHECK(render_random_explosion_sequence(choices, c.index, random) == b(c.result));
        check_record(c, choose_changes, choose_stream, c.stream_seed, random, 20);
        OA_CHECK(c.call_count == 1 && choose_calls[c.first_call].result.buffer == choose_stream);
    }
    const Buffers store{24, 16, 16};
    for (const auto& c : unload_cases) {
        auto classes = store(c.classes) ? make_classes() : ExplosionClasses{};
        classes.count = c.count;
        ReleaseTrace trace{};
        trace.pointers[4] = classes.rows.get();
        trace.ids[4] = store(c.classes);
        if (c.count > 0) {
            for (uint32_t i = 0; i < 2; ++i) {
                const auto name = store.base[unload_names] + 8 * i;
                const auto array = store.base[unload_arrays] + 8 * i;
                auto& text = classes.names[name];
                auto& ids = classes.sequences[array];
                text = std::make_unique<char[]>(8);
                ids = std::make_unique<oa_ref32[]>(2);
                trace.pointers[i] = text.get();
                trace.ids[i] = name;
                trace.pointers[i + 2] = ids.get();
                trace.ids[i + 2] = array;
            }
            classes.rows[0] = {store(c.table_name_a), c.table_count_a, store(c.table_array_a)};
            classes.rows[1] = {store(c.table_name_b), c.table_count_b, store(c.table_array_b)};
        }
        releases = &trace;
        render_free_explosion_classes(classes);
        releases = nullptr;
        OA_CHECK(trace.used == c.call_count);
        for (size_t i = 0; i < trace.used && i < c.call_count; ++i)
            OA_CHECK(trace.released[i] == store(unload_calls[c.first_call + i].arguments[0]));
        OA_CHECK(!classes.rows && classes.names.empty() && classes.sequences.empty());
        OA_CHECK(classes.count == c.count_after);
    }
}

void check_lifetime() {
    KingdomsGame game{};
    ExplosionClasses classes{};
    uint32_t random{};
    const Buffers b{11836};
    for (const auto& c : create_cases) {
        WorldEffects world{game, classes, random};
        const auto& allocation = create_calls[c.first_call];
        OA_CHECK(sizeof(EffectPool) == b(allocation.arguments[0]));
        std::unique_ptr<EffectStorage> storage{};
        if (b(allocation.result)) {
            storage = std::make_unique<EffectStorage>();
            storage->pool_base = b(allocation.result);
            storage->cache_base = 55;
        }
        render_create_effect_manager(world, std::move(storage));
        OA_CHECK(bool(world.manager) == (c.call_count == 2));
        if (world.manager)
            OA_CHECK(world.manager->pool.free_head == b(create_calls[c.first_call + 1].result));
    }
    for (const auto& c : destroy_cases) {
        WorldEffects world{game, classes, random};
        if (b(c.manager)) {
            world.manager = std::make_unique<EffectStorage>();
            world.manager->pool_base = b(c.manager);
        }
        ManagerTrace manager{world.manager.get()};

        struct Flush {
            EffectPool* pool{};
            uint32_t calls{};
        } flush{world.manager ? &world.manager->pool : nullptr};

        world.hooks.context = &flush;
        world.hooks.flush = [](void* p, EffectPool& pool) {
            auto& f = *static_cast<Flush*>(p);
            OA_CHECK(&pool == f.pool);
            OA_CHECK(manager_trace->releases == 0);
            ++f.calls;
        };
        manager_trace = &manager;
        render_destroy_effect_manager(world);
        manager_trace = nullptr;
        OA_CHECK(!world.manager);
        OA_CHECK(flush.calls + manager.releases == c.call_count);
        OA_CHECK(flush.calls == manager.releases);
        if (c.call_count) {
            const auto& settle = destroy_calls[c.first_call];
            const auto& release = destroy_calls[c.first_call + 1];
            OA_CHECK(
                settle.called == destroy_calls_flush && b(settle.arguments[0]) == b(c.manager)
            );
            OA_CHECK(
                release.called == destroy_calls_release && b(release.arguments[0]) == b(c.manager)
            );
            OA_CHECK(manager.matched);
        }
    }
}

void check_spawn(const auto& cases, const auto& changes, const auto& calls, auto spawn) {
    const Buffers b{11836, 12, 24, 16, 56, 24, 106496};
    for (const auto& c : cases) {
        KingdomsGame game{};
        game.sim_tick = c.game_tick;
        game.sea_level = c.game_sea;
        auto random = c.stream_seed;
        auto classes = make_classes();
        classes.rows[1] = {0, c.table_count_b, b(c.table_array_b)};
        auto& items = classes.sequences[b.base[3]];
        items = std::make_unique<oa_ref32[]>(1);
        items[0] = b(c.items_ids);
        auto pics = pictures(c, b.base[4]);
        WorldEffects world{game, classes, random, pics.hooks()};
        world.manager = std::make_unique<EffectStorage>();
        world.manager->pool_base = b(c.manager);
        auto& pool = world.manager->pool;
        pool.free_head = b(c.pool_free_head);
        pool.effects.nodes[0].next = b(c.pool_next);
        pool.effects.nodes[0].timed = c.pool_timed;
        pool.effects.nodes[0].cursor.sequence = c.pool_sequence;
        pool.effects.nodes[0].cursor.frame = c.pool_frame;
        const auto before = pool;
        const CellPoint point{c.point_x, c.point_y, c.point_z};

        struct Column {
            const CellPoint* point{};
            int32_t size{}, duration{}, layer{};
            uint32_t count{};
        } column{};

        world.hooks.context = &column;
        world.hooks.column =
            [](void* p, const CellPoint& pos, int32_t size, int32_t duration, int32_t layer) {
                auto& out = *static_cast<Column*>(p);
                out = {&pos, size, duration, layer, out.count + 1};
            };
        spawn(world, point, c.kind, c.light);
        check_record(c, changes, 0, before, pool);
        check_record(c, changes, 5, c.stream_seed, random, 20);
        OA_CHECK(pics.seen.size() + column.count == c.call_count);
        if (column.count) {
            const auto& call = calls[c.first_call + c.call_count - 1];
            OA_CHECK(column.point == &point && call.argument_count == 4);
            OA_CHECK(column.size == call.arguments[1].offset);
            OA_CHECK(column.duration == call.arguments[2].offset);
            OA_CHECK(column.layer == call.arguments[3].offset);
        }
    }
}

void check_expiration() {
    const Buffers b{11836, 56, 106496};
    for (const auto& c : expire_cases) {
        KingdomsGame game{};
        game.sim_tick = c.game_tick;
        auto pics = pictures(c, b.base[expire_seq]);
        uint32_t random{};
        ExplosionClasses classes{};
        WorldEffects world{game, classes, random, pics.hooks()};
        EffectStorage s{};
        s.pool_base = b(c.pool_ref);
        s.pool.effects.active = b(c.pool_active);
        s.pool.free_head = b(c.pool_free_head);
        auto setup = [&](WorldEffect& n,
                         uint32_t start,
                         int32_t light,
                         uint8_t timed,
                         ExpireRef link,
                         ExpireRef seq,
                         uint16_t frame) {
            n.start = start;
            n.light = light;
            n.timed = timed;
            n.next = b(link);
            n.cursor.sequence = b(seq);
            n.cursor.frame = frame;
        };
        setup(
            s.pool.effects.nodes[0],
            c.pool_start0,
            c.pool_light0,
            c.pool_timed0,
            c.pool_link0,
            c.pool_seq0,
            c.pool_frame0
        );
        setup(
            s.pool.effects.nodes[1],
            c.pool_start1,
            c.pool_light1,
            c.pool_timed1,
            c.pool_link1,
            c.pool_seq1,
            c.pool_frame1
        );
        setup(
            s.pool.effects.nodes[2],
            c.pool_start2,
            c.pool_light2,
            c.pool_timed2,
            c.pool_link2,
            c.pool_seq2,
            c.pool_frame2
        );
        const auto before = s.pool;
        std::vector<EffectPool*> visits;
        world.hooks.context = &visits;
        world.hooks.settle = [](void* p, EffectPool& pool) {
            static_cast<std::vector<EffectPool*>*>(p)->push_back(&pool);
        };
        render_expire_effect_nodes(s, world);
        OA_CHECK(visits.size() == c.call_count && visits.front() == &s.pool);
        OA_CHECK(b(expire_calls[c.first_call].arguments[0]) == s.pool_base);
        check_record(c, expire_changes, expire_pool, before, s.pool);
    }
}

void check_velocity() {
    const Buffers b{36, 312, 12, 56};
    for (const auto& c : velocity_cases) {
        auto pics = pictures(c, b(c.seq_ref));
        KingdomsUnit owner{};
        owner.pos_y = c.unit_height;
        uint32_t random{};
        EnergyStore store{{}, 0, {b(c.unit_ref), {&owner, 1}}, random, pics.hooks()};
        EnergyParticle particle{};
        const auto before = particle;
        const CellPoint point{c.point_x, c.point_y, c.point_z};
        auto& result = render_init_particle_velocity(
            particle, store, b(c.unit_ref), point, c.speed, c.span, b(c.seq_ref), c.flag
        );
        OA_CHECK(&result == &particle && b(c.result) == b(c.particle_ref));
        check_record(c, velocity_changes, velocity_particle, before, particle);
    }
    const Buffers step{36, 56};
    for (const auto& c : energy_cases) {
        EnergyParticle particle{};
        particle.position.y = c.particle_y;
        particle.step = c.particle_step;
        particle.limit = c.particle_limit;
        particle.cursor.sequence = step(c.particle_sequence);
        particle.cursor.remaining = c.particle_time;
        const auto before = particle;
        auto pics = pictures(c, step.base[energy_seq]);
        OA_CHECK(
            static_cast<uint8_t>(render_step_build_energy_frame(particle, pics.hooks())) == c.result
        );
        check_record(c, energy_changes, energy_particle, before, particle);
    }
}

void check_particles(const auto& cases, const auto& changes, const auto& calls) {
    const Buffers b{32, 220, 24, 56, 312, 460, 676, 224, 56};
    for (const auto& c : cases) {
        auto pics = pictures(c, b.base[3]);
        pics.second = b.base[8];
        pics.other = sequence(
            c.alternate_frames, c.alternate_repeat, c.alternate_duration, c.alternate_second
        );
        KingdomsUnit owner{};
        owner.pos_y = c.unit_height;
        owner.def = b(c.unit_definition);
        auto random = c.stream_seed;
        std::array<EnergyNode, 5> nodes{};
        nodes[0].next = b(c.nodes_first);
        nodes[0].previous = b(c.nodes_last);
        nodes[1].next = b(c.nodes_next);
        nodes[2].next = b(c.nodes_after);
        nodes[3].next = b(c.nodes_more);
        nodes[4].next = b(c.nodes_tailnext);
        nodes[4].previous = b(c.nodes_tailprev);
        const auto before = nodes;
        EnergyStore store{
            {b.base[1], nodes}, b(c.free_nodes), {b.base[4], {&owner, 1}}, random, pics.hooks()
        };
        EnergyEmitter emitter{
            0,
            0,
            b(c.emitter_head),
            c.emitter_live,
            c.emitter_capacity,
            b(c.emitter_owner),
            c.emitter_radius,
            c.emitter_span
        };
        const auto initial = emitter;
        if constexpr (requires { c.amount; }) {
            render_spawn_particles_on_headings(
                emitter, store, c.amount, b(c.sequence), uint8_t(c.direction)
            );
        } else {
            KingdomsModelObject model{};
            model.unit = b(c.model_unit);
            model.build_emitter = b(c.model_emitter);
            KingdomsUnitDef row{};
            row.side = b(c.defs_side);
            KingdomsSide side{};
            side.build_sparkle = b(c.side_sparkle);
            render_emit_side_particle_burst(
                model,
                {b.base[0], {&emitter, 1}},
                store,
                {b.base[6], {&row, 1}},
                {b.base[7], {&side, 1}},
                uint8_t(c.direction),
                b(c.sequence)
            );
        }
        check_record(c, changes, 0, initial, emitter);
        check_record(c, changes, 1, before, nodes);
        check_record(c, changes, 2, c.stream_seed, random, 20);
        OA_CHECK(pics.seen.size() * 2 == c.call_count);
        for (uint32_t i = 0; i < c.call_count; ++i)
            OA_CHECK(b(calls[c.first_call + i].result) == b.base[2]);
    }
}

/// A drawing backend shared by the list and ring checks.
struct Drawing {
    KingdomsDrawHolder holder{};
    std::vector<int> order{};

    std::vector<std::array<int32_t, 5>> frames{};
    std::vector<const SmokeSprite*> smoke{};
    const Frame* picture{};
    oa_ref32 backend{};

    EffectDrawHooks hooks() {
        EffectDrawHooks h{};
        h.context = this;
        h.device.context = this;
        h.device.holder = [](void* p) -> KingdomsDrawHolder& {
            auto& d = *static_cast<Drawing*>(p);
            d.order.push_back(1);
            return d.holder;
        };
        h.device.acquire = [](void* p, KingdomsDrawHolder& target) {
            auto& d = *static_cast<Drawing*>(p);
            OA_CHECK(&target == &d.holder && target.use_count == 0);
            target.flag = 1;
            target.use_count = 1;
            d.order.push_back(2);
            return d.backend;
        };
        h.device.leave = [](void* p, KingdomsDrawHolder& target) {
            auto& d = *static_cast<Drawing*>(p);
            OA_CHECK(&target == &d.holder && target.use_count == 1);
            target.flag = 0;
            target.use_count = 0;
            d.order.push_back(3);
        };
        h.smoke = [](void* p, const SmokeSprite& sprite) {
            auto& d = *static_cast<Drawing*>(p);
            d.smoke.push_back(&sprite);
            d.order.push_back(4);
        };
        h.source = [](void* p, oa_ref32 id, int32_t mode) {
            auto& d = *static_cast<Drawing*>(p);
            OA_CHECK(id == d.backend);
            d.order.push_back(mode);
        };
        h.destination = [](void* p, oa_ref32 id, int32_t mode) {
            auto& d = *static_cast<Drawing*>(p);
            OA_CHECK(id == d.backend);
            d.order.push_back(mode);
        };
        return h;
    }
};

void check_draw() {
    const Buffers b{114, 16};
    for (const auto& c : draw_cases) {
        SmokeNode nodes[3]{};
        nodes[0].next = b(c.nodes_first);
        nodes[0].previous = b(c.nodes_last);
        nodes[1].next = b(c.nodes_second);
        nodes[1].previous = b(c.nodes_prev);
        nodes[2].next = b(c.nodes_end);
        nodes[2].previous = b(c.nodes_back);
        SmokeList list{0, 0, b(c.list_head), c.list_count};
        Drawing d{};
        d.backend = 751;
        render_draw_effect_list(list, {b.base[draw_nodes], nodes}, d.hooks());
        OA_CHECK(d.order.size() == c.call_count);
        size_t i = 0;
        for (const auto& call : std::span(draw_calls).subspan(c.first_call, c.call_count)) {
            if (i < d.order.size())
                OA_CHECK(d.order[i] == int(call.called) + 1);
            ++i;
        }
        OA_CHECK(d.smoke.size() == c.list_count);
        if (d.smoke.size() == 2) {
            OA_CHECK(d.smoke[0] == &nodes[1].sprite);
            OA_CHECK(d.smoke[1] == &nodes[2].sprite);
        }
        OA_CHECK(!d.holder.use_count);
    }
}

void check_ring() {
    const Buffers b{312, 460, 676, 56, 12, 52, 128, 106496, 20};
    for (const auto& c : ring_cases) {
        KingdomsGame game{};
        game.fx_radiance02 = b(c.game_joy);
        game.fx_radiance03 = b(c.game_armor);
        game.fx_radiance04 = b(c.game_attack);
        KingdomsUnit unit{};
        unit.def = b(c.unit_definition);
        unit.script_machine = b(c.unit_object);
        KingdomsModelObject model{};
        model.ring_radius = c.model_radius;
        model.ring.sequence = b(c.model_sequence);
        const auto before = model;
        KingdomsUnitDef row{};
        row.show_range = b(c.defs_range);
        row.adjust_joy.radius = c.defs_size0;
        row.adjust_joy.edge_effectiveness = std::bit_cast<float>(c.defs_edge0);
        row.adjust_armor.radius = c.defs_size1;
        row.adjust_armor.edge_effectiveness = std::bit_cast<float>(c.defs_edge1);
        row.adjust_attack.radius = c.defs_size2;
        row.adjust_attack.edge_effectiveness = std::bit_cast<float>(c.defs_edge2);
        auto pics = pictures(c, b.base[ring_seq]);
        Drawing d{};
        d.picture = c.extra_size ? nullptr : &pics.sprite.frames[0];
        d.backend = b(c.device_table);
        PieceScene scene{game};
        scene.definitions = {b.base[ring_defs], {&row, 1}};
        scene.models = {b.base[ring_model], {&model, 1}};
        KingdomsAdjust extra{};
        extra.radius = c.extra_size;
        extra.edge_effectiveness = std::bit_cast<float>(c.extra_edge);
        scene.other_ranges = {b.base[ring_extra], {&extra, 1}};
        scene.clip = {c.game_clip[0], c.game_clip[1], c.game_clip[2], c.game_clip[3]};
        pics.drawing = &d;
        scene.pictures = pics.hooks();
        scene.pictures.draw = [](void* p,
                                 const Frame* picture,
                                 int32_t x,
                                 int32_t y,
                                 uint8_t a,
                                 int32_t tint,
                                 uint32_t alpha) {
            auto& drawing = *static_cast<Pictures*>(p)->drawing;
            OA_CHECK(drawing.picture == picture);
            drawing.frames.push_back({x, y, a, tint, int32_t(alpha)});
            drawing.order.push_back(5);
        };
        scene.draw = d.hooks();
        unit.pos_x = c.point_x;
        unit.pos_y = c.point_y;
        unit.pos_z = c.point_z;
        const OrderFrame origin{{}, c.frame_x, c.frame_z};
        if (c.extra_size || c.model_radius == 33)
            render_draw_effect_pieces(scene, unit, 0, origin, 0, 1);
        else
            render_draw_sprite_ring(scene, unit, origin, {c.point_x, c.point_y, c.point_z});
        check_record(c, ring_changes, ring_model, before, model);
        OA_CHECK(d.order.size() == c.call_count);
        size_t i = 0, frame = 0;
        for (const auto& call : std::span(ring_calls).subspan(c.first_call, c.call_count)) {
            int op = int(call.called) + 1;
            if (call.called == ring_calls_first || call.called == ring_calls_second) {
                op = int(call.arguments[1].offset);
            } else if (call.called == ring_calls_blit) {
                op = 5;
                OA_CHECK(b(call.arguments[0]) == (c.extra_size ? 0 : c.seq_picture));
                if (frame < d.frames.size()) {
                    for (size_t j = 0; j < 5; ++j)
                        OA_CHECK(uint32_t(d.frames[frame][j]) == b(call.arguments[j + 1]));
                }
                ++frame;
            } else if (call.called == ring_calls_leave)
                op = 3;
            if (i < d.order.size())
                OA_CHECK(d.order[i] == op);
            ++i;
        }
        OA_CHECK(frame == d.frames.size());
        OA_CHECK(!d.holder.use_count);
    }
}

struct PreviewTrace {
    const Buffers& b;
    const PreviewCase& c;
    PieceScene& scene;
    size_t used{};
    size_t probes{};

    PreviewCall next(PreviewCalled kind) {
        if (used >= c.call_count) {
            OA_CHECK(false);
            return {};
        }
        const auto call = preview_calls[c.first_call + used++];
        OA_CHECK(call.called == kind);
        return call;
    }

    static PreviewTrace& get(void* p) { return *static_cast<PreviewTrace*>(p); }
};

void check_preview() {
    const Buffers b{114, 12, 1352, 460, 224, 64, 95744, 312};
    for (const auto& c : preview_cases) {
        KingdomsGame game{};
        game.unit_defs = b(c.game_rows);
        PieceScene scene{game};
        std::array<KingdomsUnitDef, 2> rows{};
        auto& row = rows[1];
        row.model = b(c.rows_model);
        row.side = b(c.rows_side);
        row.orientation = c.rows_angle;
        row.extent_min_x = c.rows_left;
        row.extent_min_y = c.rows_bottom;
        row.extent_min_z = c.rows_near_z;
        row.extent_max_x = c.rows_right;
        row.extent_max_z = c.rows_far_z;
        row.object_name = b(c.rows_name);
        row.object_name_length = c.rows_length;
        KingdomsOrder order{};
        order.count = c.order_type;
        order.target = b(c.order_target);
        order.link_pad = b(c.order_object);
        order.pos_x = c.order_x;
        order.pos_y = c.order_y;
        order.pos_z = c.order_z;
        CellPoint point{c.point_x, c.point_y, c.point_z};
        std::array<char, 64> text{char(c.text_refs), char(c.text_letter), 0, char(c.text_pad)};
        const auto before_text = text;
        const auto before_rows = rows;
        const auto before_order = order;
        const auto before_point = point;
        KingdomsModelObject model{};
        model.unit = b(c.model_unit);
        model.build_emitter = b(c.model_emitter);
        const auto before_model = model;
        scene.definitions = {game.unit_defs, rows};
        scene.models = {b.base[preview_model], {&model, 1}};
        scene.preview_ref = b.base[preview_owner];
        scene.preview.health = c.health;
        scene.preview.def = c.definition;
        scene.preview.script_machine = c.script_machine;
        scene.names = {b.base[preview_text], std::span(text).first(37), 4};
        PreviewTrace trace{b, c, scene};
        scene.outline.context = &trace;
        scene.outline.visible = [](void* p, const CellPoint& v) {
            auto& t = PreviewTrace::get(p);
            if (!t.probes++)
                OA_CHECK(v.x == -2147483643 && v.y == -85 && v.z == 18);
            else
                OA_CHECK(v.x == -2147483396 && v.y == -85 && v.z == 94);
            return int32_t(t.next(preview_calls_visible).result.offset);
        };
        auto& hooks = scene.hooks;
        hooks.context = &trace;
        hooks.prepare = [](void* p) { PreviewTrace::get(p).next(preview_calls_prepare); };
        hooks.load = [](void* p, const char* name) {
            auto& t = PreviewTrace::get(p);
            if (t.c.text_refs == 2) {
                const auto copy = t.next(preview_calls_copy);
                OA_CHECK(t.scene.names.used == 4 + t.b(copy.arguments[0]));
            }
            const auto call = t.next(preview_calls_load);
            if (call.arguments[0].buffer == preview_text) {
                OA_CHECK(name == t.scene.names.bytes.data() + call.arguments[0].offset);
                OA_CHECK(std::string_view(name) == "B");
            } else {
                OA_CHECK(name == t.scene.definitions.records[1].unitname);
            }
            return t.b(call.result);
        };
        hooks.extent = [](void* p, oa_ref32 id) {
            auto& t = PreviewTrace::get(p);
            const auto call = t.next(preview_calls_extent);
            OA_CHECK(id == t.b(call.arguments[0]));
            return int32_t(call.result.offset);
        };
        hooks.allocate = [](void* p, oa_ref32 id, oa_ref32 palette) {
            auto& t = PreviewTrace::get(p);
            const auto call = t.next(preview_calls_allocate);
            OA_CHECK(id == t.b(call.arguments[0]) && palette == t.b(call.arguments[1]));
            return t.b(call.result);
        };
        hooks.paint = [](void* p, KingdomsUnit& u) {
            auto& t = PreviewTrace::get(p);
            t.next(preview_calls_paint);
            OA_CHECK(&u == &t.scene.preview);
            OA_CHECK(u.type_index == t.c.type_after_after && u.flags == t.c.flags_after);
            OA_CHECK(u.heading == t.c.heading_after);
            OA_CHECK(u.pos_x == t.c.x_after && u.pos_y == t.c.y_after && u.pos_z == t.c.z_after);
            OA_CHECK(
                u.def - t.scene.definitions.base == t.c.definition_after - t.b.base[preview_rows]
            );
            OA_CHECK(
                u.script_machine - t.scene.models.base ==
                t.c.script_machine_after - t.b.base[preview_model]
            );
            OA_CHECK(u.health == t.c.health_after);
        };
        render_spawn_unit_effect(scene, order, point);
        OA_CHECK(trace.used == c.call_count);
        check_record(c, preview_changes, preview_order, before_order, order);
        check_record(c, preview_changes, preview_point, before_point, point);
        check_record(c, preview_changes, preview_rows, before_rows, rows);
        check_record(c, preview_changes, preview_text, before_text, text);
        check_record(c, preview_changes, preview_model, before_model, model);
        OA_CHECK(scene.preview.health == (c.health_written ? c.health_after : c.health));
        OA_CHECK(scene.preview.def == (c.definition_written ? c.definition_after : c.definition));
        OA_CHECK(
            scene.preview.script_machine ==
            (c.script_machine_written ? c.script_machine_after : c.script_machine)
        );
    }
}

struct PieceTrace {
    const PiecesCase& c;
    const OrderFrame& frame;
    const KingdomsOrder* orders{};
    size_t used{};

    PiecesCall next(PiecesCalled kind) {
        if (used >= c.call_count) {
            OA_CHECK(false);
            return {};
        }
        const auto call = pieces_calls[c.first_call + used++];
        OA_CHECK(call.called == kind);
        return call;
    }

    static PieceTrace& get(void* p) { return *static_cast<PieceTrace*>(p); }

    void draw(
        PiecesCalled kind,
        const OrderFrame& view,
        KingdomsOrder& order,
        CellPoint& point,
        uint32_t style
    ) {
        const auto call = next(kind);
        OA_CHECK(&view == &frame && style == uint32_t(call.arguments[3].offset));
        OA_CHECK(&order == orders + call.arguments[1].offset / 114);
        if (&order == orders)
            OA_CHECK(point.x == 42 && point.y == -5 && point.z == 97);
        else if (c.orders_type)
            OA_CHECK(point.x == 431 && point.y == 0 && point.z == 0);
        else if (c.mask == 2)
            OA_CHECK(point.x == 101 && point.y == 202 && point.z == 303);
        else
            OA_CHECK(point.x == 103 && point.y == 204 && point.z == 305);
        if (kind == pieces_calls_path)
            point = {101, 202, 303};
        if (kind == pieces_calls_target)
            point = {102, 203, 304};
        if (kind == pieces_calls_weapon)
            point = {103, 204, 305};
    }
};

void check_pieces() {
    const Buffers b{228, 75, 312, 1352, 95744, 14, 52};
    for (const auto& c : pieces_cases) {
        KingdomsGame game{};
        game.unit_defs = b(c.game_rows);
        PieceScene scene{game};
        KingdomsUnit unit{};
        unit.node_list = b(c.unit_orders);
        unit.def = b(c.unit_definition);
        unit.pos_x = c.unit_x;
        unit.pos_y = c.unit_y;
        unit.pos_z = c.unit_z;
        KingdomsUnitDef rows[2]{};
        KingdomsOrder orders[2]{};
        orders[0].next = b(c.orders_next);
        orders[0].kind = c.orders_kind;
        orders[0].count = c.orders_type;
        orders[0].target = c.orders_target;
        orders[0].pos_x = c.orders_x;
        orders[0].span_a = c.orders_a;
        orders[0].span_d = c.orders_b;
        orders[1].kind = c.orders_other;
        scene.definitions = {b.base[pieces_defs], rows};
        scene.orders = {b.base[pieces_orders], orders};
        scene.show_ranges = c.game_toggle;
        scene.display_ranges = c.prefs_left;
        scene.display_details = c.prefs_right;
        OrderFrame frame{{}, c.frame_x, c.frame_z};
        PieceTrace trace{c, frame, orders};
        scene.outline.context = &trace;
        scene.outline.visible = [](void* p, const CellPoint& point) {
            auto& t = PieceTrace::get(p);
            auto call = t.next(pieces_calls_visible);
            OA_CHECK(point.x == (t.c.orders_type ? 431 : call.arguments[0].offset == 54 ? 20 : 50));
            return int32_t(call.result.offset);
        };
        auto& h = scene.hooks;
        h.context = &trace;
        h.flags = [](void* p, uint8_t kind) {
            auto& t = PieceTrace::get(p);
            const auto call = t.next(pieces_calls_lookup);
            const auto source = call.arguments[0];
            OA_CHECK(source.buffer == pieces_orders);
            const auto offset = static_cast<size_t>(source.offset);
            OA_CHECK(offset % sizeof(KingdomsOrder) == offsetof(KingdomsOrder, kind));
            const std::array supplied{t.c.orders_kind, t.c.orders_other};
            OA_CHECK(kind == supplied.at(offset / sizeof(KingdomsOrder)));
            OA_CHECK(call.result.buffer == pieces_kinds);
            const auto record = static_cast<size_t>(call.result.offset);
            OA_CHECK(record == size_t(kind) * sizeof(sim::orders::ScriptKind));
            const std::array masks{0u, t.c.kinds_bits, t.c.kinds_other};
            return masks.at(record / sizeof(sim::orders::ScriptKind));
        };
        h.path = [](void* p, const OrderFrame& f, KingdomsOrder& o, CellPoint& v, uint32_t s) {
            PieceTrace::get(p).draw(pieces_calls_path, f, o, v, s);
        };
        h.target = [](void* p, const OrderFrame& f, KingdomsOrder& o, CellPoint& v, uint32_t s) {
            PieceTrace::get(p).draw(pieces_calls_target, f, o, v, s);
        };
        h.weapon = [](void* p, const OrderFrame& f, KingdomsOrder& o, CellPoint& v, uint32_t s) {
            PieceTrace::get(p).draw(pieces_calls_weapon, f, o, v, s);
        };
        h.circles = [](void* p, const OrderFrame& f, const KingdomsOrder& o) {
            auto& t = PieceTrace::get(p);
            const auto call = t.next(pieces_calls_circles);
            OA_CHECK(&f == &t.frame && &o == t.orders + call.arguments[1].offset / 114);
        };
        h.labels = [](void* p, const OrderFrame& f, const KingdomsUnit& u) {
            auto& t = PieceTrace::get(p);
            t.next(pieces_calls_labels);
            OA_CHECK(&f == &t.frame && u.pos_x == t.c.unit_x);
        };
        render_draw_effect_pieces(scene, unit, c.mask, frame, c.style, c.extra);
        OA_CHECK(trace.used == c.call_count);
    }
}

void check_ranges() {
    namespace rings = oa::ui::range_rings;
    using W = rings::Width;
    rings::Layout layout{};
    layout.weapon_area = {138, W::unsigned_16};
    layout.min_cloak = {554, W::signed_16};
    layout.sight = {550, W::signed_16};
    layout.kamikaze = {566, W::unsigned_16};
    layout.definition_flags = {608, W::unsigned_32};
    layout.kamikaze_mask = 0x10000000;
    layout.explode_as = {438, W::unsigned_32};
    layout.state_flags = {276, W::byte};
    layout.cloaked_mask = 4;
    layout.movement = {8, W::unsigned_32};
    layout.palette_range = 1;
    const uint8_t palette[] = {255, 0};
    for (const auto& c : circles_cases) {
        KingdomsUnit unit{};
        unit.motion = c.unit_motion;
        unit.activity = c.unit_activity;
        KingdomsUnitDef row{};
        row.sight_distance = c.defs_sight;
        row.min_cloak_distance = c.defs_cloak;
        row.kamikaze_distance = c.defs_reach;
        row.trait_flags = c.defs_flags;
        row.explode_as = 1;
        KingdomsWeapon blast{};
        blast.area_of_effect = c.blast_area;
        size_t index = 0;
        rings::draw_in_play(
            &unit,
            &row,
            layout,
            [&](uint32_t id) {
                OA_CHECK(id == 1);
                return &blast;
            },
            {},
            c.game_tick,
            palette,
            2,
            [&](const rings::Circle& circle) {
                if (index >= c.call_count) {
                    OA_CHECK(false);
                    return;
                }
                const auto& call = circles_calls[c.first_call + index++];
                OA_CHECK(circle.radius == uint32_t(call.arguments[2].offset));
                OA_CHECK(!circle.direct);
                OA_CHECK(circle.color != uint32_t(call.arguments[3].offset));
            }
        );
        OA_CHECK(index == c.call_count);
    }
}

// clang-format off
// Reference cases, generated: set yqgkrxwsvp, 13 cases. Do not edit by hand.
enum EnergyWalkBuffer : int8_t { energy_walk_chain, energy_walk_nodes };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EnergyWalkRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EnergyWalkCase {
    const char* name{};
    EnergyWalkRef self{};
    EnergyWalkRef chain_head{};
    uint32_t chain_live{};
    EnergyWalkRef nodes_first{};
    EnergyWalkRef nodes_last{};
    EnergyWalkRef nodes_next1{};
    EnergyWalkRef nodes_prev1{};
    int32_t nodes_y1{};
    int32_t nodes_step1{};
    int32_t nodes_limit1{};
    EnergyWalkRef nodes_next2{};
    EnergyWalkRef nodes_prev2{};
    int32_t nodes_y2{};
    int32_t nodes_step2{};
    int32_t nodes_limit2{};
    EnergyWalkRef free{};
    uint8_t result{};
    /// Index into energy_walk_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr EnergyWalkCase energy_walk_cases[] = {
    {"empty", {energy_walk_chain, 0}, {energy_walk_nodes, 0}, 0u, {energy_walk_nodes, 0}, {energy_walk_nodes, 0}, {energy_walk_nodes, 0}, {energy_walk_nodes, 0}, 0, 0, 10, {energy_walk_nodes, 0}, {energy_walk_nodes, 44}, 0, 0, 10, {energy_walk_nodes, 132}, 0u, 0, 0},
    {"up", {energy_walk_chain, 0}, {energy_walk_nodes, 0}, 1u, {energy_walk_nodes, 44}, {energy_walk_nodes, 44}, {energy_walk_nodes, 0}, {energy_walk_nodes, 0}, 0, 3, 10, {energy_walk_nodes, 0}, {energy_walk_nodes, 44}, 0, 3, 10, {energy_walk_nodes, 132}, 1u, 0, 1},
    {"down", {energy_walk_chain, 0}, {energy_walk_nodes, 0}, 1u, {energy_walk_nodes, 44}, {energy_walk_nodes, 44}, {energy_walk_nodes, 0}, {energy_walk_nodes, 0}, 1, -2, 10, {energy_walk_nodes, 0}, {energy_walk_nodes, 44}, 0, -2, 10, {energy_walk_nodes, 132}, 1u, 1, 4},
    {"stop", {energy_walk_chain, 0}, {energy_walk_nodes, 0}, 1u, {energy_walk_nodes, 44}, {energy_walk_nodes, 44}, {energy_walk_nodes, 0}, {energy_walk_nodes, 0}, 0, -1, 10, {energy_walk_nodes, 0}, {energy_walk_nodes, 44}, 0, -1, 10, {energy_walk_nodes, 132}, 0u, 5, 4},
    {"level", {energy_walk_chain, 0}, {energy_walk_nodes, 0}, 1u, {energy_walk_nodes, 44}, {energy_walk_nodes, 44}, {energy_walk_nodes, 0}, {energy_walk_nodes, 0}, 10, 0, 10, {energy_walk_nodes, 0}, {energy_walk_nodes, 44}, 0, 0, 10, {energy_walk_nodes, 132}, 1u, 9, 0},
    {"below", {energy_walk_chain, 0}, {energy_walk_nodes, 0}, 1u, {energy_walk_nodes, 44}, {energy_walk_nodes, 44}, {energy_walk_nodes, 0}, {energy_walk_nodes, 0}, -1, -1, 10, {energy_walk_nodes, 0}, {energy_walk_nodes, 44}, 0, -1, 10, {energy_walk_nodes, 132}, 0u, 9, 4},
    {"atlimit", {energy_walk_chain, 0}, {energy_walk_nodes, 0}, 1u, {energy_walk_nodes, 44}, {energy_walk_nodes, 44}, {energy_walk_nodes, 0}, {energy_walk_nodes, 0}, 10, 1, 10, {energy_walk_nodes, 0}, {energy_walk_nodes, 44}, 0, 1, 10, {energy_walk_nodes, 132}, 1u, 13, 1},
    {"past", {energy_walk_chain, 0}, {energy_walk_nodes, 0}, 1u, {energy_walk_nodes, 44}, {energy_walk_nodes, 44}, {energy_walk_nodes, 0}, {energy_walk_nodes, 0}, 11, 1, 10, {energy_walk_nodes, 0}, {energy_walk_nodes, 44}, 0, 1, 10, {energy_walk_nodes, 132}, 0u, 14, 4},
    {"pair", {energy_walk_chain, 0}, {energy_walk_nodes, 0}, 2u, {energy_walk_nodes, 44}, {energy_walk_nodes, 88}, {energy_walk_nodes, 88}, {energy_walk_nodes, 0}, 1, 3, 10, {energy_walk_nodes, 0}, {energy_walk_nodes, 44}, 2, 3, 10, {energy_walk_nodes, 132}, 1u, 18, 2},
    {"last", {energy_walk_chain, 0}, {energy_walk_nodes, 0}, 2u, {energy_walk_nodes, 44}, {energy_walk_nodes, 88}, {energy_walk_nodes, 88}, {energy_walk_nodes, 0}, 1, 3, 10, {energy_walk_nodes, 0}, {energy_walk_nodes, 44}, 11, 3, 10, {energy_walk_nodes, 132}, 1u, 20, 5},
    {"first", {energy_walk_chain, 0}, {energy_walk_nodes, 0}, 2u, {energy_walk_nodes, 44}, {energy_walk_nodes, 88}, {energy_walk_nodes, 88}, {energy_walk_nodes, 0}, 11, 3, 10, {energy_walk_nodes, 0}, {energy_walk_nodes, 44}, 2, 3, 10, {energy_walk_nodes, 132}, 1u, 25, 5},
    {"both", {energy_walk_chain, 0}, {energy_walk_nodes, 0}, 2u, {energy_walk_nodes, 44}, {energy_walk_nodes, 88}, {energy_walk_nodes, 88}, {energy_walk_nodes, 0}, 11, 3, 10, {energy_walk_nodes, 0}, {energy_walk_nodes, 44}, 11, 3, 10, {energy_walk_nodes, 132}, 0u, 30, 6},
    {"wrap", {energy_walk_chain, 0}, {energy_walk_nodes, 0}, 1u, {energy_walk_nodes, 44}, {energy_walk_nodes, 44}, {energy_walk_nodes, 0}, {energy_walk_nodes, 0}, 10, 2147483647, 10, {energy_walk_nodes, 0}, {energy_walk_nodes, 44}, 0, 2147483647, 10, {energy_walk_nodes, 132}, 1u, 36, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EnergyWalkChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr EnergyWalkChange energy_walk_changes[] = {
    {energy_walk_nodes, 60, 0x03},
    {energy_walk_nodes, 60, 0xff},
    {energy_walk_nodes, 61, 0xff},
    {energy_walk_nodes, 62, 0xff},
    {energy_walk_nodes, 63, 0xff},
    {energy_walk_chain, 12, 0x00},
    {energy_walk_nodes, 0, 0x00},
    {energy_walk_nodes, 4, 0x00},
    {energy_walk_nodes, 44, 0x84},
    {energy_walk_chain, 12, 0x00},
    {energy_walk_nodes, 0, 0x00},
    {energy_walk_nodes, 4, 0x00},
    {energy_walk_nodes, 44, 0x84},
    {energy_walk_nodes, 60, 0x0b},
    {energy_walk_chain, 12, 0x00},
    {energy_walk_nodes, 0, 0x00},
    {energy_walk_nodes, 4, 0x00},
    {energy_walk_nodes, 44, 0x84},
    {energy_walk_nodes, 60, 0x04},
    {energy_walk_nodes, 104, 0x05},
    {energy_walk_chain, 12, 0x01},
    {energy_walk_nodes, 4, 0x2c},
    {energy_walk_nodes, 44, 0x00},
    {energy_walk_nodes, 60, 0x04},
    {energy_walk_nodes, 88, 0x84},
    {energy_walk_chain, 12, 0x01},
    {energy_walk_nodes, 0, 0x58},
    {energy_walk_nodes, 44, 0x84},
    {energy_walk_nodes, 92, 0x00},
    {energy_walk_nodes, 104, 0x05},
    {energy_walk_chain, 12, 0x00},
    {energy_walk_nodes, 0, 0x00},
    {energy_walk_nodes, 4, 0x00},
    {energy_walk_nodes, 44, 0x84},
    {energy_walk_nodes, 88, 0x2c},
    {energy_walk_nodes, 92, 0x00},
    {energy_walk_nodes, 60, 0x09},
    {energy_walk_nodes, 63, 0x80},
};
// End of reference cases yqgkrxwsvp.

// clang-format on

// clang-format off
// Reference cases, generated: set ypkvhvzkzp, 13 cases. Do not edit by hand.
enum ReleaseEnergyBuffer : int8_t { release_energy_chain, release_energy_nodes };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseEnergyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReleaseEnergyCase {
    const char* name{};
    ReleaseEnergyRef self{};
    uint32_t flags{};
    ReleaseEnergyRef chain_head{};
    uint32_t chain_live{};
    ReleaseEnergyRef nodes_first{};
    ReleaseEnergyRef nodes_last{};
    ReleaseEnergyRef nodes_next1{};
    ReleaseEnergyRef nodes_prev1{};
    int32_t nodes_y1{};
    int32_t nodes_step1{};
    int32_t nodes_limit1{};
    ReleaseEnergyRef nodes_next2{};
    ReleaseEnergyRef nodes_prev2{};
    int32_t nodes_y2{};
    int32_t nodes_step2{};
    int32_t nodes_limit2{};
    ReleaseEnergyRef free{};
    ReleaseEnergyRef result{};
    /// Index into release_energy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_energy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ReleaseEnergyCase release_energy_cases[] = {
    {"empty", {release_energy_chain, 0}, 0u, {release_energy_nodes, 0}, 0u, {release_energy_nodes, 0}, {release_energy_nodes, 0}, {release_energy_nodes, 0}, {release_energy_nodes, 0}, 0, 0, 10, {release_energy_nodes, 0}, {release_energy_nodes, 44}, 0, 0, 10, {release_energy_nodes, 132}, {release_energy_chain, 0}, 0, 6, 0, 0},
    {"up", {release_energy_chain, 0}, 1u, {release_energy_nodes, 0}, 1u, {release_energy_nodes, 44}, {release_energy_nodes, 44}, {release_energy_nodes, 0}, {release_energy_nodes, 0}, 0, 3, 10, {release_energy_nodes, 0}, {release_energy_nodes, 44}, 0, 3, 10, {release_energy_nodes, 132}, {release_energy_chain, 0}, 6, 8, 0, 1},
    {"down", {release_energy_chain, 0}, 2u, {release_energy_nodes, 0}, 1u, {release_energy_nodes, 44}, {release_energy_nodes, 44}, {release_energy_nodes, 0}, {release_energy_nodes, 0}, 1, -2, 10, {release_energy_nodes, 0}, {release_energy_nodes, 44}, 0, -2, 10, {release_energy_nodes, 132}, {release_energy_chain, 0}, 14, 8, 1, 0},
    {"stop", {release_energy_chain, 0}, 3u, {release_energy_nodes, 0}, 1u, {release_energy_nodes, 44}, {release_energy_nodes, 44}, {release_energy_nodes, 0}, {release_energy_nodes, 0}, 0, -1, 10, {release_energy_nodes, 0}, {release_energy_nodes, 44}, 0, -1, 10, {release_energy_nodes, 132}, {release_energy_chain, 0}, 22, 8, 1, 1},
    {"level", {release_energy_chain, 0}, 0u, {release_energy_nodes, 0}, 1u, {release_energy_nodes, 44}, {release_energy_nodes, 44}, {release_energy_nodes, 0}, {release_energy_nodes, 0}, 10, 0, 10, {release_energy_nodes, 0}, {release_energy_nodes, 44}, 0, 0, 10, {release_energy_nodes, 132}, {release_energy_chain, 0}, 30, 8, 2, 0},
    {"below", {release_energy_chain, 0}, 1u, {release_energy_nodes, 0}, 1u, {release_energy_nodes, 44}, {release_energy_nodes, 44}, {release_energy_nodes, 0}, {release_energy_nodes, 0}, -1, -1, 10, {release_energy_nodes, 0}, {release_energy_nodes, 44}, 0, -1, 10, {release_energy_nodes, 132}, {release_energy_chain, 0}, 38, 8, 2, 1},
    {"atlimit", {release_energy_chain, 0}, 2u, {release_energy_nodes, 0}, 1u, {release_energy_nodes, 44}, {release_energy_nodes, 44}, {release_energy_nodes, 0}, {release_energy_nodes, 0}, 10, 1, 10, {release_energy_nodes, 0}, {release_energy_nodes, 44}, 0, 1, 10, {release_energy_nodes, 132}, {release_energy_chain, 0}, 46, 8, 3, 0},
    {"past", {release_energy_chain, 0}, 3u, {release_energy_nodes, 0}, 1u, {release_energy_nodes, 44}, {release_energy_nodes, 44}, {release_energy_nodes, 0}, {release_energy_nodes, 0}, 11, 1, 10, {release_energy_nodes, 0}, {release_energy_nodes, 44}, 0, 1, 10, {release_energy_nodes, 132}, {release_energy_chain, 0}, 54, 8, 3, 1},
    {"pair", {release_energy_chain, 0}, 0u, {release_energy_nodes, 0}, 2u, {release_energy_nodes, 44}, {release_energy_nodes, 88}, {release_energy_nodes, 88}, {release_energy_nodes, 0}, 1, 3, 10, {release_energy_nodes, 0}, {release_energy_nodes, 44}, 2, 3, 10, {release_energy_nodes, 132}, {release_energy_chain, 0}, 62, 11, 4, 0},
    {"last", {release_energy_chain, 0}, 1u, {release_energy_nodes, 0}, 2u, {release_energy_nodes, 44}, {release_energy_nodes, 88}, {release_energy_nodes, 88}, {release_energy_nodes, 0}, 1, 3, 10, {release_energy_nodes, 0}, {release_energy_nodes, 44}, 11, 3, 10, {release_energy_nodes, 132}, {release_energy_chain, 0}, 73, 11, 4, 1},
    {"first", {release_energy_chain, 0}, 2u, {release_energy_nodes, 0}, 2u, {release_energy_nodes, 44}, {release_energy_nodes, 88}, {release_energy_nodes, 88}, {release_energy_nodes, 0}, 11, 3, 10, {release_energy_nodes, 0}, {release_energy_nodes, 44}, 2, 3, 10, {release_energy_nodes, 132}, {release_energy_chain, 0}, 84, 11, 5, 0},
    {"both", {release_energy_chain, 0}, 3u, {release_energy_nodes, 0}, 2u, {release_energy_nodes, 44}, {release_energy_nodes, 88}, {release_energy_nodes, 88}, {release_energy_nodes, 0}, 11, 3, 10, {release_energy_nodes, 0}, {release_energy_nodes, 44}, 11, 3, 10, {release_energy_nodes, 132}, {release_energy_chain, 0}, 95, 11, 5, 1},
    {"wrap", {release_energy_chain, 0}, 0u, {release_energy_nodes, 0}, 1u, {release_energy_nodes, 44}, {release_energy_nodes, 44}, {release_energy_nodes, 0}, {release_energy_nodes, 0}, 10, 2147483647, 10, {release_energy_nodes, 0}, {release_energy_nodes, 44}, 0, 2147483647, 10, {release_energy_nodes, 132}, {release_energy_chain, 0}, 106, 8, 6, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleaseEnergyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ReleaseEnergyChange release_energy_changes[] = {
    {release_energy_chain, 0, 0xb8},
    {release_energy_chain, 1, 0x03},
    {release_energy_chain, 2, 0x5f},
    {release_energy_chain, 9, 0x00},
    {release_energy_chain, 11, 0x00},
    {release_energy_nodes, 0, 0x84},
    {release_energy_chain, 0, 0xb8},
    {release_energy_chain, 1, 0x03},
    {release_energy_chain, 2, 0x5f},
    {release_energy_chain, 9, 0x00},
    {release_energy_chain, 11, 0x00},
    {release_energy_chain, 12, 0x00},
    {release_energy_nodes, 4, 0x00},
    {release_energy_nodes, 44, 0x84},
    {release_energy_chain, 0, 0xb8},
    {release_energy_chain, 1, 0x03},
    {release_energy_chain, 2, 0x5f},
    {release_energy_chain, 9, 0x00},
    {release_energy_chain, 11, 0x00},
    {release_energy_chain, 12, 0x00},
    {release_energy_nodes, 4, 0x00},
    {release_energy_nodes, 44, 0x84},
    {release_energy_chain, 0, 0xb8},
    {release_energy_chain, 1, 0x03},
    {release_energy_chain, 2, 0x5f},
    {release_energy_chain, 9, 0x00},
    {release_energy_chain, 11, 0x00},
    {release_energy_chain, 12, 0x00},
    {release_energy_nodes, 4, 0x00},
    {release_energy_nodes, 44, 0x84},
    {release_energy_chain, 0, 0xb8},
    {release_energy_chain, 1, 0x03},
    {release_energy_chain, 2, 0x5f},
    {release_energy_chain, 9, 0x00},
    {release_energy_chain, 11, 0x00},
    {release_energy_chain, 12, 0x00},
    {release_energy_nodes, 4, 0x00},
    {release_energy_nodes, 44, 0x84},
    {release_energy_chain, 0, 0xb8},
    {release_energy_chain, 1, 0x03},
    {release_energy_chain, 2, 0x5f},
    {release_energy_chain, 9, 0x00},
    {release_energy_chain, 11, 0x00},
    {release_energy_chain, 12, 0x00},
    {release_energy_nodes, 4, 0x00},
    {release_energy_nodes, 44, 0x84},
    {release_energy_chain, 0, 0xb8},
    {release_energy_chain, 1, 0x03},
    {release_energy_chain, 2, 0x5f},
    {release_energy_chain, 9, 0x00},
    {release_energy_chain, 11, 0x00},
    {release_energy_chain, 12, 0x00},
    {release_energy_nodes, 4, 0x00},
    {release_energy_nodes, 44, 0x84},
    {release_energy_chain, 0, 0xb8},
    {release_energy_chain, 1, 0x03},
    {release_energy_chain, 2, 0x5f},
    {release_energy_chain, 9, 0x00},
    {release_energy_chain, 11, 0x00},
    {release_energy_chain, 12, 0x00},
    {release_energy_nodes, 4, 0x00},
    {release_energy_nodes, 44, 0x84},
    {release_energy_chain, 0, 0xb8},
    {release_energy_chain, 1, 0x03},
    {release_energy_chain, 2, 0x5f},
    {release_energy_chain, 9, 0x00},
    {release_energy_chain, 11, 0x00},
    {release_energy_chain, 12, 0x00},
    {release_energy_nodes, 0, 0x58},
    {release_energy_nodes, 4, 0x00},
    {release_energy_nodes, 44, 0x84},
    {release_energy_nodes, 88, 0x2c},
    {release_energy_nodes, 92, 0x00},
    {release_energy_chain, 0, 0xb8},
    {release_energy_chain, 1, 0x03},
    {release_energy_chain, 2, 0x5f},
    {release_energy_chain, 9, 0x00},
    {release_energy_chain, 11, 0x00},
    {release_energy_chain, 12, 0x00},
    {release_energy_nodes, 0, 0x58},
    {release_energy_nodes, 4, 0x00},
    {release_energy_nodes, 44, 0x84},
    {release_energy_nodes, 88, 0x2c},
    {release_energy_nodes, 92, 0x00},
    {release_energy_chain, 0, 0xb8},
    {release_energy_chain, 1, 0x03},
    {release_energy_chain, 2, 0x5f},
    {release_energy_chain, 9, 0x00},
    {release_energy_chain, 11, 0x00},
    {release_energy_chain, 12, 0x00},
    {release_energy_nodes, 0, 0x58},
    {release_energy_nodes, 4, 0x00},
    {release_energy_nodes, 44, 0x84},
    {release_energy_nodes, 88, 0x2c},
    {release_energy_nodes, 92, 0x00},
    {release_energy_chain, 0, 0xb8},
    {release_energy_chain, 1, 0x03},
    {release_energy_chain, 2, 0x5f},
    {release_energy_chain, 9, 0x00},
    {release_energy_chain, 11, 0x00},
    {release_energy_chain, 12, 0x00},
    {release_energy_nodes, 0, 0x58},
    {release_energy_nodes, 4, 0x00},
    {release_energy_nodes, 44, 0x84},
    {release_energy_nodes, 88, 0x2c},
    {release_energy_nodes, 92, 0x00},
    {release_energy_chain, 0, 0xb8},
    {release_energy_chain, 1, 0x03},
    {release_energy_chain, 2, 0x5f},
    {release_energy_chain, 9, 0x00},
    {release_energy_chain, 11, 0x00},
    {release_energy_chain, 12, 0x00},
    {release_energy_nodes, 4, 0x00},
    {release_energy_nodes, 44, 0x84},
};
enum ReleaseEnergyCalled : uint8_t { release_energy_calls_dispose };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseEnergyCall {
    ReleaseEnergyCalled called{};
    uint8_t argument_count{};
    ReleaseEnergyRef arguments[1]{};
    ReleaseEnergyRef result{};
};
inline constexpr ReleaseEnergyCall release_energy_calls[] = {
    {release_energy_calls_dispose, 1, {{release_energy_chain, 0}}, {-1, 0}},
    {release_energy_calls_dispose, 1, {{release_energy_chain, 0}}, {-1, 0}},
    {release_energy_calls_dispose, 1, {{release_energy_chain, 0}}, {-1, 0}},
    {release_energy_calls_dispose, 1, {{release_energy_chain, 0}}, {-1, 0}},
    {release_energy_calls_dispose, 1, {{release_energy_chain, 0}}, {-1, 0}},
    {release_energy_calls_dispose, 1, {{release_energy_chain, 0}}, {-1, 0}},
};
// End of reference cases ypkvhvzkzp.
// clang-format on

template <class Case, class Changes, class Buffer, class Run>
void check_energy_list(const Case& row, const Changes& changes, Buffer node_buffer, Run run) {
    constexpr oa_ref32 base = sizeof(EnergyNode);
    std::array<EnergyNode, 4> nodes{};
    auto offset = [](auto ref) { return static_cast<oa_ref32>(ref.offset); };
    nodes[0].next = offset(row.nodes_first);
    nodes[0].previous = offset(row.nodes_last);
    nodes[1] = {
        offset(row.nodes_next1),
        offset(row.nodes_prev1),
        {0, {0, row.nodes_y1, 0}, row.nodes_step1, row.nodes_limit1, {}}
    };
    nodes[2] = {
        offset(row.nodes_next2),
        offset(row.nodes_prev2),
        {0, {0, row.nodes_y2, 0}, row.nodes_step2, row.nodes_limit2, {}}
    };
    EnergyEmitter emitter{};
    emitter.head = offset(row.chain_head);
    emitter.live = row.chain_live;
    auto expected = nodes;
    auto final = emitter;
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        auto* dest = change.buffer == node_buffer ? reinterpret_cast<uint8_t*>(expected.data())
                                                  : reinterpret_cast<uint8_t*>(&final);
        dest[change.offset] = change.value;
    }
    for (size_t i = 0; i < 3; ++i) {
        nodes[i].next += base;
        nodes[i].previous += base;
    }
    emitter.head += base;
    uint32_t random{};
    EnergyStore store{{base, nodes}, base + offset(row.free), {}, random, {}};
    run(emitter, store, final);
    if (emitter.head)
        emitter.head -= base;
    for (size_t i = 0; i < 3; ++i) {
        nodes[i].next -= base;
        nodes[i].previous -= base;
    }
    OA_CHECK(std::memcmp(&emitter, &final, sizeof(emitter)) == 0);
    OA_CHECK(std::memcmp(nodes.data(), expected.data(), sizeof(nodes)) == 0);
}

void check_energy_release() {
    for (const auto& row : release_energy_cases) {
        check_energy_list(
            row,
            release_energy_changes,
            release_energy_nodes,
            [&](auto& emitter, auto& store, auto& final) {
                // The method table becomes the base emitter's table on release.
                // Translate its identity to the slot supplied by the model owner.
                constexpr oa_ref32 inactive = 77;
                OA_CHECK(final.methods != 0);
                final.methods = inactive;
                const auto head = emitter.head;
                const auto release = render_release_build_energy(
                    emitter, store, static_cast<uint8_t>(row.flags), inactive
                );
                OA_CHECK(store.free_head == head);
                OA_CHECK(row.result.buffer == release_energy_chain && row.result.offset == 0);
                OA_CHECK(row.call_count == (release ? 1u : 0u));
                if (row.call_count) {
                    const auto& call = release_energy_calls[row.first_call];
                    OA_CHECK(call.called == release_energy_calls_dispose);
                    OA_CHECK(
                        call.arguments[0].buffer == release_energy_chain &&
                        call.arguments[0].offset == 0
                    );
                }
            }
        );
    }
}

void check_energy_walk() {
    // The free head is a global in the recorded cases.
    constexpr oa_ref32 free_after[] = {132, 132, 132, 44, 132, 44, 132, 44, 132, 88, 44, 88, 132};
    static_assert(std::size(free_after) == std::size(energy_walk_cases));
    constexpr oa_ref32 base = sizeof(EnergyNode);
    for (const auto& row : energy_walk_cases) {
        check_energy_list(
            row,
            energy_walk_changes,
            energy_walk_nodes,
            [&](auto& emitter, auto& store, const auto&) {
                OA_CHECK(render_step_build_energy_freelist(emitter, store) == (row.result != 0));
                OA_CHECK(store.free_head == base + free_after[&row - energy_walk_cases]);
            }
        );
    }
}
} // namespace

int main() {
    check_energy_release();
    check_energy_walk();
    const auto pending = not_implemented_render_effects_04();
    OA_CHECK(pending.size() == 2);
    OA_CHECK(pending[0] == "render_cull_dead_effects");
    OA_CHECK(pending[1] == "render_draw_range_rings");
    check_append_picture();
    check_sprites();
    check_pool();
    check_classes();
    check_lifetime();
    check_spawn(
        spawn_cases,
        spawn_changes,
        spawn_calls,
        [](WorldEffects& w, const CellPoint& p, int32_t k, int32_t l) {
            render_spawn_world_effect(*w.manager, w, p, k, l);
        }
    );
    check_spawn(forward_cases, forward_changes, forward_calls, render_forward_spawn_effect);
    check_expiration();
    check_velocity();
    check_particles(headings_cases, headings_changes, headings_calls);
    check_particles(burst_cases, burst_changes, burst_calls);
    check_draw();
    check_preview();
    check_ring();
    check_pieces();
    check_ranges();
    return oa::test::check_exit_status();
}
