// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Held palette lifetime, frame timing, first pictures, scaled copies and row encoding.
#include "oa/kingdoms/present/core.hpp"

#include "oa/base/bytes.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/present/drawing/rle.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <random>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present::core;
namespace drawing = oa::present::drawing;
namespace bytes = oa::base::bytes;

// Reference cases, generated: set nzvktjgnpr, 3 cases. Do not edit by hand.
enum PointerBuffer : int8_t { pointer_cur, pointer_seq };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PointerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PointerCase {
    PointerRef cursor{};
    uint16_t cur_index{};
    uint16_t cur_ticks{};
    uint8_t cur_repeat{};
    uint8_t cur_padding[3]{};
    PointerRef cur_bound{};
    uint16_t seq_count{};
    uint16_t seq_flags{};
    uint16_t seq_first{};
    uint16_t seq_second{};
    uint16_t seq_third{};
    uint32_t result{};
};

inline constexpr PointerCase pointer_cases[] = {
    {{pointer_cur, 0}, 1u, 2u, 0u, {77u, 218u, 133u}, {-1, 0}, 3u, 43811u, 3u, 7u, 11u, 0u},
    {{pointer_cur, 0},
     0u,
     2u,
     0u,
     {78u, 218u, 133u},
     {pointer_seq, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     21u},
    {{pointer_cur, 0},
     2u,
     2u,
     0u,
     {79u, 218u, 133u},
     {pointer_seq, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     23u},
};
// End of reference cases nzvktjgnpr.

// Reference cases, generated: set wxpvsqstts, 3 cases. Do not edit by hand.
enum DelayBuffer : int8_t { delay_cur, delay_seq };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DelayRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DelayCase {
    DelayRef cursor{};
    uint16_t cur_index{};
    uint16_t cur_ticks{};
    uint8_t cur_repeat{};
    uint8_t cur_padding[3]{};
    DelayRef cur_bound{};
    uint16_t seq_count{};
    uint16_t seq_flags{};
    uint16_t seq_first{};
    uint16_t seq_second{};
    uint16_t seq_third{};
    uint16_t result{};
};

inline constexpr DelayCase delay_cases[] = {
    {{delay_cur, 0}, 1u, 2u, 0u, {77u, 218u, 133u}, {-1, 0}, 3u, 43811u, 3u, 7u, 11u, 65535u},
    {{delay_cur, 0}, 0u, 2u, 0u, {78u, 218u, 133u}, {delay_seq, 0}, 3u, 43811u, 3u, 7u, 11u, 3u},
    {{delay_cur, 0}, 2u, 2u, 0u, {79u, 218u, 133u}, {delay_seq, 0}, 3u, 43811u, 3u, 7u, 11u, 11u},
};
// End of reference cases wxpvsqstts.

// Reference cases, generated: set xvsmwjzkzx, 8 cases. Do not edit by hand.
enum StoreIndexBuffer : int8_t { store_index_cur, store_index_seq };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StoreIndexRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StoreIndexCase {
    StoreIndexRef cursor{};
    int32_t index{};
    uint16_t cur_index{};
    uint16_t cur_ticks{};
    uint8_t cur_repeat{};
    uint8_t cur_padding[3]{};
    StoreIndexRef cur_bound{};
    uint16_t seq_count{};
    uint16_t seq_flags{};
    uint16_t seq_first{};
    uint16_t seq_second{};
    uint16_t seq_third{};
    int32_t result{};
    /// Index into store_index_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr StoreIndexCase store_index_cases[] = {
    {{store_index_cur, 0},
     0,
     1u,
     2u,
     0u,
     {77u, 218u, 133u},
     {-1, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     0,
     0,
     0},
    {{store_index_cur, 0},
     3,
     1u,
     2u,
     0u,
     {78u, 218u, 133u},
     {store_index_seq, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     0,
     0,
     0},
    {{store_index_cur, 0},
     2,
     1u,
     2u,
     0u,
     {79u, 218u, 133u},
     {store_index_seq, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     1,
     0,
     1},
    {{store_index_cur, 0},
     -1,
     1u,
     2u,
     0u,
     {80u, 218u, 133u},
     {store_index_seq, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     1,
     1,
     2},
    {{store_index_cur, 0},
     -65536,
     1u,
     2u,
     0u,
     {81u, 218u, 133u},
     {store_index_seq, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     1,
     3,
     1},
    {{store_index_cur, 0},
     0,
     1u,
     2u,
     0u,
     {82u, 218u, 133u},
     {store_index_seq, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     1,
     4,
     1},
    {{store_index_cur, 0},
     65536,
     1u,
     2u,
     0u,
     {83u, 218u, 133u},
     {store_index_seq, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     0,
     5,
     0},
    {{store_index_cur, 0},
     -2,
     1u,
     2u,
     0u,
     {84u, 218u, 133u},
     {store_index_seq, 0},
     0u,
     43811u,
     3u,
     7u,
     11u,
     1,
     5,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StoreIndexChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StoreIndexChange store_index_changes[] = {
    {store_index_cur, 0, 0x02},
    {store_index_cur, 0, 0xff},
    {store_index_cur, 1, 0xff},
    {store_index_cur, 0, 0x00},
    {store_index_cur, 0, 0x00},
    {store_index_cur, 0, 0xfe},
    {store_index_cur, 1, 0xff},
};
// End of reference cases xvsmwjzkzx.

// Reference cases, generated: set mmkxzsjsxw, 5 cases. Do not edit by hand.
enum BindFrameBuffer : int8_t { bind_frame_cur, bind_frame_seq };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BindFrameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BindFrameCase {
    BindFrameRef cursor{};
    BindFrameRef sequence{};
    int32_t index{};
    uint16_t cur_index{};
    uint16_t cur_ticks{};
    uint8_t cur_repeat{};
    uint8_t cur_padding[3]{};
    BindFrameRef cur_bound{};
    uint16_t seq_count{};
    uint16_t seq_flags{};
    uint16_t seq_first{};
    uint16_t seq_second{};
    uint16_t seq_third{};
    /// Index into bind_frame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BindFrameCase bind_frame_cases[] = {
    {{bind_frame_cur, 0},
     {bind_frame_seq, 0},
     1,
     1u,
     2u,
     0u,
     {77u, 218u, 133u},
     {-1, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     0,
     4},
    {{bind_frame_cur, 0},
     {bind_frame_seq, 0},
     3,
     1u,
     2u,
     0u,
     {78u, 218u, 133u},
     {-1, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     4,
     5},
    {{bind_frame_cur, 0},
     {bind_frame_seq, 0},
     2,
     1u,
     2u,
     0u,
     {79u, 218u, 133u},
     {-1, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     9,
     5},
    {{bind_frame_cur, 0},
     {bind_frame_seq, 0},
     -65536,
     1u,
     2u,
     0u,
     {80u, 218u, 133u},
     {-1, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     14,
     5},
    {{bind_frame_cur, 0},
     {bind_frame_seq, 0},
     -65535,
     1u,
     2u,
     0u,
     {81u, 218u, 133u},
     {-1, 0},
     3u,
     65408u,
     3u,
     7u,
     11u,
     19,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BindFrameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BindFrameChange bind_frame_changes[] = {
    {bind_frame_cur, 2, 0x07},  {bind_frame_cur, 4, 0x23},  {bind_frame_cur, 9, 0x11},
    {bind_frame_cur, 11, 0x38}, {bind_frame_cur, 0, 0x00},  {bind_frame_cur, 2, 0x03},
    {bind_frame_cur, 4, 0x23},  {bind_frame_cur, 9, 0x11},  {bind_frame_cur, 11, 0x38},
    {bind_frame_cur, 0, 0x02},  {bind_frame_cur, 2, 0x0b},  {bind_frame_cur, 4, 0x23},
    {bind_frame_cur, 9, 0x11},  {bind_frame_cur, 11, 0x38}, {bind_frame_cur, 0, 0x00},
    {bind_frame_cur, 2, 0x03},  {bind_frame_cur, 4, 0x23},  {bind_frame_cur, 9, 0x11},
    {bind_frame_cur, 11, 0x38}, {bind_frame_cur, 2, 0x07},  {bind_frame_cur, 4, 0x80},
    {bind_frame_cur, 9, 0x11},  {bind_frame_cur, 11, 0x38},
};
// End of reference cases mmkxzsjsxw.

// Reference cases, generated: set xtttxqmnvh, 7 cases. Do not edit by hand.
enum StepBuffer : int8_t { step_cur, step_seq };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StepRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StepCase {
    StepRef cursor{};
    uint16_t cur_index{};
    uint16_t cur_ticks{};
    uint8_t cur_repeat{};
    uint8_t cur_padding[3]{};
    StepRef cur_bound{};
    uint16_t seq_count{};
    uint16_t seq_flags{};
    uint16_t seq_first{};
    uint16_t seq_second{};
    uint16_t seq_third{};
    int32_t result{};
    /// Index into step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr StepCase step_cases[] = {
    {{step_cur, 0}, 1u, 2u, 0u, {77u, 218u, 133u}, {-1, 0}, 3u, 43811u, 3u, 7u, 11u, 0, 0, 0},
    {{step_cur, 0}, 1u, 2u, 0u, {78u, 218u, 133u}, {step_seq, 0}, 3u, 43811u, 3u, 7u, 11u, 0, 0, 1},
    {{step_cur, 0}, 1u, 1u, 0u, {79u, 218u, 133u}, {step_seq, 0}, 3u, 43811u, 3u, 7u, 11u, 1, 1, 2},
    {{step_cur, 0}, 2u, 0u, 2u, {80u, 218u, 133u}, {step_seq, 0}, 3u, 43811u, 3u, 7u, 11u, 1, 3, 2},
    {{step_cur, 0}, 2u, 1u, 0u, {81u, 218u, 133u}, {step_seq, 0}, 3u, 43811u, 3u, 7u, 11u, 1, 5, 3},
    {{step_cur, 0},
     1u,
     65535u,
     0u,
     {82u, 218u, 133u},
     {step_seq, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     0,
     8,
     1},
    {{step_cur, 0},
     65535u,
     0u,
     0u,
     {83u, 218u, 133u},
     {step_seq, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     1,
     9,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StepChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StepChange step_changes[] = {
    {step_cur, 2, 0x01},
    {step_cur, 0, 0x02},
    {step_cur, 2, 0x0b},
    {step_cur, 0, 0x00},
    {step_cur, 2, 0x03},
    {step_cur, 0, 0x03},
    {step_cur, 9, 0x00},
    {step_cur, 11, 0x00},
    {step_cur, 2, 0xfe},
    {step_cur, 0, 0x00},
    {step_cur, 1, 0x00},
    {step_cur, 2, 0x03},
};
// End of reference cases xtttxqmnvh.

// Reference cases, generated: set jnnppqgszp, 8 cases. Do not edit by hand.
enum ElapsedBuffer : int8_t { elapsed_cur, elapsed_seq };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ElapsedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ElapsedCase {
    ElapsedRef cursor{};
    int16_t delta{};
    uint16_t cur_index{};
    uint16_t cur_ticks{};
    uint8_t cur_repeat{};
    uint8_t cur_padding[3]{};
    ElapsedRef cur_bound{};
    uint16_t seq_count{};
    uint16_t seq_flags{};
    uint16_t seq_first{};
    uint16_t seq_second{};
    uint16_t seq_third{};
    /// Index into elapsed_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ElapsedCase elapsed_cases[] = {
    {{elapsed_cur, 0}, 5, 1u, 2u, 0u, {77u, 218u, 133u}, {-1, 0}, 3u, 43811u, 3u, 7u, 11u, 0, 0},
    {{elapsed_cur, 0},
     6,
     0u,
     1u,
     1u,
     {78u, 218u, 133u},
     {elapsed_seq, 0},
     1u,
     43811u,
     3u,
     7u,
     11u,
     0,
     0},
    {{elapsed_cur, 0},
     1,
     1u,
     2u,
     0u,
     {79u, 218u, 133u},
     {elapsed_seq, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     0,
     1},
    {{elapsed_cur, 0},
     2,
     1u,
     2u,
     0u,
     {80u, 218u, 133u},
     {elapsed_seq, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     1,
     2},
    {{elapsed_cur, 0},
     20,
     1u,
     2u,
     0u,
     {81u, 218u, 133u},
     {elapsed_seq, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     3,
     5},
    {{elapsed_cur, 0},
     16,
     2u,
     1u,
     1u,
     {82u, 218u, 133u},
     {elapsed_seq, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     8,
     1},
    {{elapsed_cur, 0},
     -3,
     0u,
     1u,
     0u,
     {83u, 218u, 133u},
     {elapsed_seq, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     9,
     1},
    {{elapsed_cur, 0},
     -2,
     1u,
     65535u,
     1u,
     {84u, 218u, 133u},
     {elapsed_seq, 0},
     3u,
     43811u,
     3u,
     7u,
     11u,
     10,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ElapsedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ElapsedChange elapsed_changes[] = {
    {elapsed_cur, 2, 0x01},
    {elapsed_cur, 0, 0x02},
    {elapsed_cur, 2, 0x0b},
    {elapsed_cur, 0, 0x03},
    {elapsed_cur, 2, 0xf9},
    {elapsed_cur, 3, 0xff},
    {elapsed_cur, 9, 0x00},
    {elapsed_cur, 11, 0x00},
    {elapsed_cur, 2, 0x06},
    {elapsed_cur, 2, 0x04},
    {elapsed_cur, 2, 0x01},
    {elapsed_cur, 3, 0x00},
};
// End of reference cases jnnppqgszp.

// Reference cases, generated: set jsystqhgvr, 3 cases. Do not edit by hand.
enum ReplaceBuffer : int8_t { replace_holder, replace_device, replace_ops, replace_colours };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReplaceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReplaceCase {
    ReplaceRef palette{};
    int32_t start{};
    int32_t count{};
    ReplaceRef device_table{};
    uint8_t colours_rgb[8]{};
    uint32_t held{};
    int32_t result{};
    bool held_written{};
    uint32_t held_after{};
    /// Index into replace_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReplaceCase replace_cases[] = {
    {{replace_colours, 0},
     0,
     2,
     {replace_ops, 0},
     {10u, 20u, 30u, 40u, 50u, 60u, 70u, 80u},
     0u,
     1,
     true,
     456u,
     0,
     6},
    {{replace_colours, 0},
     4,
     1,
     {replace_ops, 0},
     {10u, 20u, 30u, 40u, 50u, 60u, 70u, 80u},
     123u,
     1,
     true,
     456u,
     6,
     7},
    {{replace_colours, 0},
     9,
     0,
     {replace_ops, 0},
     {10u, 20u, 30u, 40u, 50u, 60u, 70u, 80u},
     789u,
     1,
     true,
     0u,
     13,
     7},
};

enum ReplaceCalled : uint8_t {
    replace_calls_get,
    replace_calls_lock,
    replace_calls_release,
    replace_calls_unlock,
    replace_calls_create,
    replace_calls_copy
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReplaceCall {
    ReplaceCalled called{};
    uint8_t argument_count{};
    ReplaceRef arguments[3]{};
    ReplaceRef result{};
};

inline constexpr ReplaceCall replace_calls[] = {
    {replace_calls_get, 0, {}, {replace_holder, 0}},
    {replace_calls_lock, 1, {{replace_holder, 0}}, {replace_device, 0}},
    {replace_calls_create, 2, {{replace_device, 0}, {replace_colours, 0}}, {-1, 456}},
    {replace_calls_copy, 3, {{replace_colours, 0}, {-1, 0}, {-1, 2}}, {-1, 1}},
    {replace_calls_get, 0, {}, {replace_holder, 0}},
    {replace_calls_unlock, 1, {{replace_holder, 0}}, {-1, 0}},
    {replace_calls_get, 0, {}, {replace_holder, 0}},
    {replace_calls_lock, 1, {{replace_holder, 0}}, {replace_device, 0}},
    {replace_calls_release, 2, {{replace_device, 0}, {-3, 0}}, {-1, 0}},
    {replace_calls_create, 2, {{replace_device, 0}, {replace_colours, 0}}, {-1, 456}},
    {replace_calls_copy, 3, {{replace_colours, 0}, {-1, 4}, {-1, 1}}, {-1, 1}},
    {replace_calls_get, 0, {}, {replace_holder, 0}},
    {replace_calls_unlock, 1, {{replace_holder, 0}}, {-1, 0}},
    {replace_calls_get, 0, {}, {replace_holder, 0}},
    {replace_calls_lock, 1, {{replace_holder, 0}}, {replace_device, 0}},
    {replace_calls_release, 2, {{replace_device, 0}, {-3, 0}}, {-1, 0}},
    {replace_calls_create, 2, {{replace_device, 0}, {replace_colours, 0}}, {-1, 0}},
    {replace_calls_copy, 3, {{replace_colours, 0}, {-1, 9}, {-1, 0}}, {-1, 1}},
    {replace_calls_get, 0, {}, {replace_holder, 0}},
    {replace_calls_unlock, 1, {{replace_holder, 0}}, {-1, 0}},
};
// End of reference cases jsystqhgvr.

// Reference cases, generated: set tqwxqtghmr, 3 cases. Do not edit by hand.
enum ReleaseBuffer : int8_t { release_holder, release_device, release_ops, release_colours };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseCase {
    ReleaseRef device_table{};
    uint8_t colours_rgb[8]{};
    uint32_t held{};
    bool held_written{};
    uint32_t held_after{};
    /// Index into release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseCase release_cases[] = {
    {{release_ops, 0}, {10u, 20u, 30u, 40u, 50u, 60u, 70u, 80u}, 0u, false, 0, 0, 0},
    {{release_ops, 0}, {10u, 20u, 30u, 40u, 50u, 60u, 70u, 80u}, 123u, true, 0u, 0, 5},
    {{release_ops, 0}, {10u, 20u, 30u, 40u, 50u, 60u, 70u, 80u}, 789u, false, 0, 5, 5},
};

enum ReleaseCalled : uint8_t {
    release_calls_get,
    release_calls_lock,
    release_calls_release,
    release_calls_unlock
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseCall {
    ReleaseCalled called{};
    uint8_t argument_count{};
    ReleaseRef arguments[2]{};
    ReleaseRef result{};
};

inline constexpr ReleaseCall release_calls[] = {
    {release_calls_get, 0, {}, {release_holder, 0}},
    {release_calls_lock, 1, {{release_holder, 0}}, {release_device, 0}},
    {release_calls_release, 2, {{release_device, 0}, {-3, 0}}, {-1, 0}},
    {release_calls_get, 0, {}, {release_holder, 0}},
    {release_calls_unlock, 1, {{release_holder, 0}}, {-1, 0}},
    {release_calls_get, 0, {}, {release_holder, 0}},
    {release_calls_lock, 1, {{release_holder, 0}}, {release_device, 0}},
    {release_calls_release, 2, {{release_device, 0}, {-3, 0}}, {-1, 0}},
    {release_calls_get, 0, {}, {release_holder, 0}},
    {release_calls_unlock, 1, {{release_holder, 0}}, {-1, 0}},
};
// End of reference cases tqwxqtghmr.

// Reference cases, generated: set ykshtzkwhs, 14 cases. Do not edit by hand.
enum DimensionsBuffer : int8_t {
    dimensions_path_text,
    dimensions_requested,
    dimensions_file,
    dimensions_table,
    dimensions_entry,
    dimensions_archive,
    dimensions_dimensions
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DimensionsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DimensionsCase {
    const char* name{};
    DimensionsRef path{};
    DimensionsRef name_text{};
    DimensionsRef height{};
    DimensionsRef width{};
    uint8_t requested_text[10]{};
    DimensionsRef file_table{};
    DimensionsRef file_entry{};
    DimensionsRef file_data{};
    uint32_t entry_size{};
    uint32_t archive_content[48]{};
    uint32_t owner{};
    bool owner_written{};
    uint32_t owner_after{};
    /// Index into dimensions_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into dimensions_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DimensionsCase dimensions_cases[] = {
    {"direct",
     {dimensions_path_text, 0},
     {dimensions_requested, 0},
     {dimensions_dimensions, 0},
     {dimensions_dimensions, 4},
     {119u, 65u, 116u, 69u, 114u, 0u, 0u, 0u, 0u, 0u},
     {dimensions_table, 0},
     {dimensions_entry, 0},
     {dimensions_archive, 0},
     192u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 144u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     false,
     0,
     0,
     8,
     0,
     29},
    {"child",
     {dimensions_path_text, 0},
     {dimensions_requested, 0},
     {dimensions_dimensions, 0},
     {dimensions_dimensions, 4},
     {87u, 97u, 116u, 101u, 114u, 0u, 0u, 0u, 0u, 0u},
     {dimensions_table, 0},
     {dimensions_entry, 0},
     {dimensions_archive, 0},
     192u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 116u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     false,
     0,
     8,
     8,
     29,
     37},
    {"limited",
     {dimensions_path_text, 0},
     {dimensions_requested, 0},
     {dimensions_dimensions, 0},
     {dimensions_dimensions, 4},
     {87u, 97u, 116u, 101u, 114u, 0u, 0u, 0u, 0u, 0u},
     {dimensions_table, 0},
     {dimensions_entry, 0},
     {dimensions_archive, 0},
     178u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 144u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150994950u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     false,
     0,
     16,
     8,
     66,
     29},
    {"incomplete",
     {dimensions_path_text, 0},
     {dimensions_requested, 0},
     {dimensions_dimensions, 0},
     {dimensions_dimensions, 4},
     {87u, 97u, 116u, 101u, 114u, 0u, 0u, 0u, 0u, 0u},
     {dimensions_table, 0},
     {dimensions_entry, 0},
     {dimensions_archive, 0},
     179u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 144u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     false,
     0,
     24,
     8,
     95,
     29},
    {"header",
     {dimensions_path_text, 0},
     {dimensions_requested, 0},
     {dimensions_dimensions, 0},
     {dimensions_dimensions, 4},
     {87u, 97u, 116u, 101u, 114u, 0u, 0u, 0u, 0u, 0u},
     {dimensions_table, 0},
     {dimensions_entry, 0},
     {dimensions_archive, 0},
     172u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 116u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     false,
     0,
     32,
     8,
     124,
     37},
    {"first",
     {dimensions_path_text, 0},
     {dimensions_requested, 0},
     {dimensions_dimensions, 0},
     {dimensions_dimensions, 4},
     {70u, 105u, 82u, 101u, 0u, 0u, 0u, 0u, 0u, 0u},
     {dimensions_table, 0},
     {dimensions_entry, 0},
     {dimensions_archive, 0},
     192u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 116u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     false,
     0,
     40,
     8,
     161,
     29},
    {"shorter",
     {dimensions_path_text, 0},
     {dimensions_requested, 0},
     {dimensions_dimensions, 0},
     {dimensions_dimensions, 4},
     {119u, 97u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {dimensions_table, 0},
     {dimensions_entry, 0},
     {dimensions_archive, 0},
     192u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 144u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     false,
     0,
     48,
     8,
     190,
     23},
    {"longer",
     {dimensions_path_text, 0},
     {dimensions_requested, 0},
     {dimensions_dimensions, 0},
     {dimensions_dimensions, 4},
     {119u, 97u, 116u, 101u, 114u, 102u, 97u, 108u, 108u, 0u},
     {dimensions_table, 0},
     {dimensions_entry, 0},
     {dimensions_archive, 0},
     192u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 144u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     false,
     0,
     56,
     8,
     213,
     23},
    {"missing",
     {dimensions_path_text, 0},
     {dimensions_requested, 0},
     {dimensions_dimensions, 0},
     {dimensions_dimensions, 4},
     {119u, 97u, 116u, 101u, 114u, 0u, 0u, 0u, 0u, 0u},
     {dimensions_table, 0},
     {dimensions_entry, 0},
     {dimensions_archive, 0},
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     false,
     0,
     64,
     8,
     236,
     1},
    {"empty",
     {dimensions_path_text, 0},
     {dimensions_requested, 0},
     {dimensions_dimensions, 0},
     {dimensions_dimensions, 4},
     {119u, 97u, 116u, 101u, 114u, 0u, 0u, 0u, 0u, 0u},
     {dimensions_table, 0},
     {dimensions_entry, 0},
     {dimensions_archive, 0},
     12u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     false,
     0,
     72,
     8,
     237,
     7},
    {"unmatched",
     {dimensions_path_text, 0},
     {dimensions_requested, 0},
     {dimensions_dimensions, 0},
     {dimensions_dimensions, 4},
     {108u, 105u, 103u, 104u, 116u, 0u, 0u, 0u, 0u, 0u},
     {dimensions_table, 0},
     {dimensions_entry, 0},
     {dimensions_archive, 0},
     192u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 144u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     false,
     0,
     80,
     8,
     244,
     23},
    {"alphabet",
     {dimensions_path_text, 0},
     {dimensions_requested, 0},
     {dimensions_dimensions, 0},
     {dimensions_dimensions, 4},
     {97u, 122u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {dimensions_table, 0},
     {dimensions_entry, 0},
     {dimensions_archive, 0},
     192u,
     {65792u, 2u,   0u, 20u,        68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,         0u,         0u,         0u,         116u,
      0u,     1u,   0u, 23105u,     0u,         0u,         0u,         0u,
      0u,     0u,   0u, 144u,       0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,       131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u, 639968291u, 707340327u, 774712363u, 0u},
     1u,
     false,
     0,
     88,
     8,
     267,
     29},
    {"limit",
     {dimensions_path_text, 0},
     {dimensions_requested, 0},
     {dimensions_dimensions, 0},
     {dimensions_dimensions, 4},
     {87u, 97u, 116u, 101u, 114u, 0u, 0u, 0u, 0u, 0u},
     {dimensions_table, 0},
     {dimensions_entry, 0},
     {dimensions_archive, 0},
     192u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 144u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        268439552u, 327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     false,
     0,
     96,
     8,
     296,
     29},
    {"past",
     {dimensions_path_text, 0},
     {dimensions_requested, 0},
     {dimensions_dimensions, 0},
     {dimensions_dimensions, 4},
     {87u, 97u, 116u, 101u, 114u, 0u, 0u, 0u, 0u, 0u},
     {dimensions_table, 0},
     {dimensions_entry, 0},
     {dimensions_archive, 0},
     192u,
     {65792u, 1u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 144u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     false,
     0,
     104,
     8,
     325,
     15},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DimensionsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DimensionsChange dimensions_changes[] = {
    {dimensions_dimensions, 0, 0x02}, {dimensions_dimensions, 1, 0x00},
    {dimensions_dimensions, 2, 0x00}, {dimensions_dimensions, 3, 0x00},
    {dimensions_dimensions, 4, 0x03}, {dimensions_dimensions, 5, 0x00},
    {dimensions_dimensions, 6, 0x00}, {dimensions_dimensions, 7, 0x00},
    {dimensions_dimensions, 0, 0x02}, {dimensions_dimensions, 1, 0x00},
    {dimensions_dimensions, 2, 0x00}, {dimensions_dimensions, 3, 0x00},
    {dimensions_dimensions, 4, 0x03}, {dimensions_dimensions, 5, 0x00},
    {dimensions_dimensions, 6, 0x00}, {dimensions_dimensions, 7, 0x00},
    {dimensions_dimensions, 0, 0x02}, {dimensions_dimensions, 1, 0x00},
    {dimensions_dimensions, 2, 0x00}, {dimensions_dimensions, 3, 0x00},
    {dimensions_dimensions, 4, 0x03}, {dimensions_dimensions, 5, 0x00},
    {dimensions_dimensions, 6, 0x00}, {dimensions_dimensions, 7, 0x00},
    {dimensions_dimensions, 0, 0x02}, {dimensions_dimensions, 1, 0x00},
    {dimensions_dimensions, 2, 0x00}, {dimensions_dimensions, 3, 0x00},
    {dimensions_dimensions, 4, 0x03}, {dimensions_dimensions, 5, 0x00},
    {dimensions_dimensions, 6, 0x00}, {dimensions_dimensions, 7, 0x00},
    {dimensions_dimensions, 0, 0x02}, {dimensions_dimensions, 1, 0x00},
    {dimensions_dimensions, 2, 0x00}, {dimensions_dimensions, 3, 0x00},
    {dimensions_dimensions, 4, 0x03}, {dimensions_dimensions, 5, 0x00},
    {dimensions_dimensions, 6, 0x00}, {dimensions_dimensions, 7, 0x00},
    {dimensions_dimensions, 0, 0x02}, {dimensions_dimensions, 1, 0x00},
    {dimensions_dimensions, 2, 0x00}, {dimensions_dimensions, 3, 0x00},
    {dimensions_dimensions, 4, 0x03}, {dimensions_dimensions, 5, 0x00},
    {dimensions_dimensions, 6, 0x00}, {dimensions_dimensions, 7, 0x00},
    {dimensions_dimensions, 0, 0x00}, {dimensions_dimensions, 1, 0x00},
    {dimensions_dimensions, 2, 0x00}, {dimensions_dimensions, 3, 0x00},
    {dimensions_dimensions, 4, 0x00}, {dimensions_dimensions, 5, 0x00},
    {dimensions_dimensions, 6, 0x00}, {dimensions_dimensions, 7, 0x00},
    {dimensions_dimensions, 0, 0x00}, {dimensions_dimensions, 1, 0x00},
    {dimensions_dimensions, 2, 0x00}, {dimensions_dimensions, 3, 0x00},
    {dimensions_dimensions, 4, 0x00}, {dimensions_dimensions, 5, 0x00},
    {dimensions_dimensions, 6, 0x00}, {dimensions_dimensions, 7, 0x00},
    {dimensions_dimensions, 0, 0x00}, {dimensions_dimensions, 1, 0x00},
    {dimensions_dimensions, 2, 0x00}, {dimensions_dimensions, 3, 0x00},
    {dimensions_dimensions, 4, 0x00}, {dimensions_dimensions, 5, 0x00},
    {dimensions_dimensions, 6, 0x00}, {dimensions_dimensions, 7, 0x00},
    {dimensions_dimensions, 0, 0x00}, {dimensions_dimensions, 1, 0x00},
    {dimensions_dimensions, 2, 0x00}, {dimensions_dimensions, 3, 0x00},
    {dimensions_dimensions, 4, 0x00}, {dimensions_dimensions, 5, 0x00},
    {dimensions_dimensions, 6, 0x00}, {dimensions_dimensions, 7, 0x00},
    {dimensions_dimensions, 0, 0x00}, {dimensions_dimensions, 1, 0x00},
    {dimensions_dimensions, 2, 0x00}, {dimensions_dimensions, 3, 0x00},
    {dimensions_dimensions, 4, 0x00}, {dimensions_dimensions, 5, 0x00},
    {dimensions_dimensions, 6, 0x00}, {dimensions_dimensions, 7, 0x00},
    {dimensions_dimensions, 0, 0x02}, {dimensions_dimensions, 1, 0x00},
    {dimensions_dimensions, 2, 0x00}, {dimensions_dimensions, 3, 0x00},
    {dimensions_dimensions, 4, 0x03}, {dimensions_dimensions, 5, 0x00},
    {dimensions_dimensions, 6, 0x00}, {dimensions_dimensions, 7, 0x00},
    {dimensions_dimensions, 0, 0x00}, {dimensions_dimensions, 1, 0x10},
    {dimensions_dimensions, 2, 0x00}, {dimensions_dimensions, 3, 0x00},
    {dimensions_dimensions, 4, 0x00}, {dimensions_dimensions, 5, 0x10},
    {dimensions_dimensions, 6, 0x00}, {dimensions_dimensions, 7, 0x00},
    {dimensions_dimensions, 0, 0x00}, {dimensions_dimensions, 1, 0x00},
    {dimensions_dimensions, 2, 0x00}, {dimensions_dimensions, 3, 0x00},
    {dimensions_dimensions, 4, 0x00}, {dimensions_dimensions, 5, 0x00},
    {dimensions_dimensions, 6, 0x00}, {dimensions_dimensions, 7, 0x00},
};

enum DimensionsCalled : uint8_t {
    dimensions_calls_open,
    dimensions_calls_size,
    dimensions_calls_thread,
    dimensions_calls_exchange,
    dimensions_calls_close
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DimensionsCall {
    DimensionsCalled called{};
    uint8_t argument_count{};
    DimensionsRef arguments[2]{};
    DimensionsRef result{};
};

inline constexpr DimensionsCall dimensions_calls[] = {
    {dimensions_calls_open, 1, {{dimensions_path_text, 0}}, {dimensions_file, 0}},
    {dimensions_calls_size, 1, {{dimensions_file, 0}}, {-1, 192}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_close, 1, {{dimensions_file, 0}}, {-1, 0}},
    {dimensions_calls_open, 1, {{dimensions_path_text, 0}}, {dimensions_file, 0}},
    {dimensions_calls_size, 1, {{dimensions_file, 0}}, {-1, 192}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_close, 1, {{dimensions_file, 0}}, {-1, 0}},
    {dimensions_calls_open, 1, {{dimensions_path_text, 0}}, {dimensions_file, 0}},
    {dimensions_calls_size, 1, {{dimensions_file, 0}}, {-1, 178}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_close, 1, {{dimensions_file, 0}}, {-1, 0}},
    {dimensions_calls_open, 1, {{dimensions_path_text, 0}}, {dimensions_file, 0}},
    {dimensions_calls_size, 1, {{dimensions_file, 0}}, {-1, 179}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_close, 1, {{dimensions_file, 0}}, {-1, 0}},
    {dimensions_calls_open, 1, {{dimensions_path_text, 0}}, {dimensions_file, 0}},
    {dimensions_calls_size, 1, {{dimensions_file, 0}}, {-1, 172}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_close, 1, {{dimensions_file, 0}}, {-1, 0}},
    {dimensions_calls_open, 1, {{dimensions_path_text, 0}}, {dimensions_file, 0}},
    {dimensions_calls_size, 1, {{dimensions_file, 0}}, {-1, 192}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_close, 1, {{dimensions_file, 0}}, {-1, 0}},
    {dimensions_calls_open, 1, {{dimensions_path_text, 0}}, {dimensions_file, 0}},
    {dimensions_calls_size, 1, {{dimensions_file, 0}}, {-1, 192}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_close, 1, {{dimensions_file, 0}}, {-1, 0}},
    {dimensions_calls_open, 1, {{dimensions_path_text, 0}}, {dimensions_file, 0}},
    {dimensions_calls_size, 1, {{dimensions_file, 0}}, {-1, 192}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_close, 1, {{dimensions_file, 0}}, {-1, 0}},
    {dimensions_calls_open, 1, {{dimensions_path_text, 0}}, {-1, 0}},
    {dimensions_calls_open, 1, {{dimensions_path_text, 0}}, {dimensions_file, 0}},
    {dimensions_calls_size, 1, {{dimensions_file, 0}}, {-1, 12}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_close, 1, {{dimensions_file, 0}}, {-1, 0}},
    {dimensions_calls_open, 1, {{dimensions_path_text, 0}}, {dimensions_file, 0}},
    {dimensions_calls_size, 1, {{dimensions_file, 0}}, {-1, 192}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_close, 1, {{dimensions_file, 0}}, {-1, 0}},
    {dimensions_calls_open, 1, {{dimensions_path_text, 0}}, {dimensions_file, 0}},
    {dimensions_calls_size, 1, {{dimensions_file, 0}}, {-1, 192}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_close, 1, {{dimensions_file, 0}}, {-1, 0}},
    {dimensions_calls_open, 1, {{dimensions_path_text, 0}}, {dimensions_file, 0}},
    {dimensions_calls_size, 1, {{dimensions_file, 0}}, {-1, 192}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_close, 1, {{dimensions_file, 0}}, {-1, 0}},
    {dimensions_calls_open, 1, {{dimensions_path_text, 0}}, {dimensions_file, 0}},
    {dimensions_calls_size, 1, {{dimensions_file, 0}}, {-1, 192}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_thread, 0, {}, {-1, 1}},
    {dimensions_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {dimensions_calls_close, 1, {{dimensions_file, 0}}, {-1, 0}},
};
// End of reference cases ykshtzkwhs.

// Reference cases, generated: set kpspkwzxjh, 14 cases. Do not edit by hand.
enum LoadBuffer : int8_t {
    load_path_text,
    load_requested,
    load_file,
    load_table,
    load_entry,
    load_archive,
    load_header,
    load_pixels
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadCase {
    const char* name{};
    LoadRef path{};
    LoadRef name_text{};
    uint8_t requested_text[10]{};
    LoadRef file_table{};
    LoadRef file_entry{};
    LoadRef file_data{};
    uint32_t entry_size{};
    uint32_t archive_content[48]{};
    uint32_t owner{};
    LoadRef result{};
    bool owner_written{};
    uint32_t owner_after{};
    /// Index into load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadCase load_cases[] = {
    {"direct",
     {load_path_text, 0},
     {load_requested, 0},
     {119u, 65u, 116u, 69u, 114u, 0u, 0u, 0u, 0u, 0u},
     {load_table, 0},
     {load_entry, 0},
     {load_archive, 0},
     192u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 144u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     {load_header, 0},
     false,
     0,
     0,
     24,
     0,
     35},
    {"child",
     {load_path_text, 0},
     {load_requested, 0},
     {87u, 97u, 116u, 101u, 114u, 0u, 0u, 0u, 0u, 0u},
     {load_table, 0},
     {load_entry, 0},
     {load_archive, 0},
     192u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 116u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     {load_header, 0},
     false,
     0,
     24,
     24,
     35,
     43},
    {"limited",
     {load_path_text, 0},
     {load_requested, 0},
     {87u, 97u, 116u, 101u, 114u, 0u, 0u, 0u, 0u, 0u},
     {load_table, 0},
     {load_entry, 0},
     {load_archive, 0},
     178u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 144u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150994950u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     {load_header, 0},
     false,
     0,
     48,
     17,
     78,
     35},
    {"incomplete",
     {load_path_text, 0},
     {load_requested, 0},
     {87u, 97u, 116u, 101u, 114u, 0u, 0u, 0u, 0u, 0u},
     {load_table, 0},
     {load_entry, 0},
     {load_archive, 0},
     179u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 144u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     {load_header, 0},
     false,
     0,
     65,
     19,
     113,
     35},
    {"header",
     {load_path_text, 0},
     {load_requested, 0},
     {87u, 97u, 116u, 101u, 114u, 0u, 0u, 0u, 0u, 0u},
     {load_table, 0},
     {load_entry, 0},
     {load_archive, 0},
     172u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 116u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     {load_header, 0},
     false,
     0,
     84,
     12,
     148,
     43},
    {"first",
     {load_path_text, 0},
     {load_requested, 0},
     {70u, 105u, 82u, 101u, 0u, 0u, 0u, 0u, 0u, 0u},
     {load_table, 0},
     {load_entry, 0},
     {load_archive, 0},
     192u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 116u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     {load_header, 0},
     false,
     0,
     96,
     24,
     191,
     35},
    {"shorter",
     {load_path_text, 0},
     {load_requested, 0},
     {119u, 97u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {load_table, 0},
     {load_entry, 0},
     {load_archive, 0},
     192u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 144u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     {-1, 0},
     false,
     0,
     120,
     0,
     226,
     23},
    {"longer",
     {load_path_text, 0},
     {load_requested, 0},
     {119u, 97u, 116u, 101u, 114u, 102u, 97u, 108u, 108u, 0u},
     {load_table, 0},
     {load_entry, 0},
     {load_archive, 0},
     192u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 144u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     {-1, 0},
     false,
     0,
     120,
     0,
     249,
     23},
    {"missing",
     {load_path_text, 0},
     {load_requested, 0},
     {119u, 97u, 116u, 101u, 114u, 0u, 0u, 0u, 0u, 0u},
     {load_table, 0},
     {load_entry, 0},
     {load_archive, 0},
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     false,
     0,
     120,
     0,
     272,
     1},
    {"empty",
     {load_path_text, 0},
     {load_requested, 0},
     {119u, 97u, 116u, 101u, 114u, 0u, 0u, 0u, 0u, 0u},
     {load_table, 0},
     {load_entry, 0},
     {load_archive, 0},
     12u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, 0},
     false,
     0,
     120,
     0,
     273,
     7},
    {"unmatched",
     {load_path_text, 0},
     {load_requested, 0},
     {108u, 105u, 103u, 104u, 116u, 0u, 0u, 0u, 0u, 0u},
     {load_table, 0},
     {load_entry, 0},
     {load_archive, 0},
     192u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 144u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     {-1, 0},
     false,
     0,
     120,
     0,
     280,
     23},
    {"alphabet",
     {load_path_text, 0},
     {load_requested, 0},
     {97u, 122u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {load_table, 0},
     {load_entry, 0},
     {load_archive, 0},
     192u,
     {65792u, 2u,   0u, 20u,        68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,         0u,         0u,         0u,         116u,
      0u,     1u,   0u, 23105u,     0u,         0u,         0u,         0u,
      0u,     0u,   0u, 144u,       0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,       131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u, 639968291u, 707340327u, 774712363u, 0u},
     1u,
     {load_header, 0},
     false,
     0,
     120,
     24,
     303,
     35},
    {"limit",
     {load_path_text, 0},
     {load_requested, 0},
     {87u, 97u, 116u, 101u, 114u, 0u, 0u, 0u, 0u, 0u},
     {load_table, 0},
     {load_entry, 0},
     {load_archive, 0},
     192u,
     {65792u, 2u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 144u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        268439552u, 327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     {load_header, 0},
     false,
     0,
     144,
     32,
     338,
     35},
    {"past",
     {load_path_text, 0},
     {load_requested, 0},
     {87u, 97u, 116u, 101u, 114u, 0u, 0u, 0u, 0u, 0u},
     {load_table, 0},
     {load_entry, 0},
     {load_archive, 0},
     192u,
     {65792u, 1u,   0u, 20u,         68u,        1u,         0u,         1701996870u,
      0u,     0u,   0u, 0u,          0u,         0u,         0u,         116u,
      0u,     1u,   0u, 1702125911u, 114u,       0u,         0u,         0u,
      0u,     0u,   0u, 144u,        0u,         524297u,    458755u,    65536u,
      0u,     140u, 0u, 144u,        131075u,    327675u,    150996230u, 163u,
      172u,   22u,  0u, 572596255u,  639968291u, 707340327u, 774712363u, 0u},
     1u,
     {-1, 0},
     false,
     0,
     176,
     0,
     373,
     15},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadChange load_changes[] = {
    {load_header, 0, 0x03},  {load_header, 2, 0x02},  {load_header, 4, 0xfb},
    {load_header, 5, 0xff},  {load_header, 6, 0x04},  {load_header, 8, 0x06},
    {load_header, 9, 0x05},  {load_header, 11, 0x09}, {load_header, 12, 0xa3},
    {load_header, 17, 0x18}, {load_header, 19, 0x38}, {load_header, 20, 0x16},
    {load_pixels, 0, 0x1f},  {load_pixels, 1, 0x20},  {load_pixels, 2, 0x21},
    {load_pixels, 3, 0x22},  {load_pixels, 4, 0x23},  {load_pixels, 5, 0x24},
    {load_pixels, 6, 0x25},  {load_pixels, 7, 0x26},  {load_pixels, 8, 0x27},
    {load_pixels, 9, 0x28},  {load_pixels, 10, 0x29}, {load_pixels, 11, 0x2a},
    {load_header, 0, 0x03},  {load_header, 2, 0x02},  {load_header, 4, 0xfb},
    {load_header, 5, 0xff},  {load_header, 6, 0x04},  {load_header, 8, 0x06},
    {load_header, 9, 0x05},  {load_header, 11, 0x09}, {load_header, 12, 0xa3},
    {load_header, 17, 0x18}, {load_header, 19, 0x38}, {load_header, 20, 0x16},
    {load_pixels, 0, 0x1f},  {load_pixels, 1, 0x20},  {load_pixels, 2, 0x21},
    {load_pixels, 3, 0x22},  {load_pixels, 4, 0x23},  {load_pixels, 5, 0x24},
    {load_pixels, 6, 0x25},  {load_pixels, 7, 0x26},  {load_pixels, 8, 0x27},
    {load_pixels, 9, 0x28},  {load_pixels, 10, 0x29}, {load_pixels, 11, 0x2a},
    {load_header, 0, 0x03},  {load_header, 2, 0x02},  {load_header, 4, 0xfb},
    {load_header, 5, 0xff},  {load_header, 6, 0x04},  {load_header, 8, 0x06},
    {load_header, 11, 0x09}, {load_header, 12, 0xa3}, {load_header, 17, 0x18},
    {load_header, 19, 0x38}, {load_header, 20, 0x16}, {load_pixels, 0, 0x1f},
    {load_pixels, 1, 0x20},  {load_pixels, 2, 0x21},  {load_pixels, 3, 0x22},
    {load_pixels, 4, 0x23},  {load_pixels, 5, 0x24},  {load_header, 0, 0x03},
    {load_header, 2, 0x02},  {load_header, 4, 0xfb},  {load_header, 5, 0xff},
    {load_header, 6, 0x04},  {load_header, 8, 0x06},  {load_header, 9, 0x05},
    {load_header, 11, 0x09}, {load_header, 12, 0xa3}, {load_header, 17, 0x18},
    {load_header, 19, 0x38}, {load_header, 20, 0x16}, {load_pixels, 0, 0x1f},
    {load_pixels, 1, 0x20},  {load_pixels, 2, 0x21},  {load_pixels, 3, 0x22},
    {load_pixels, 4, 0x23},  {load_pixels, 5, 0x24},  {load_pixels, 6, 0x25},
    {load_header, 0, 0x03},  {load_header, 2, 0x02},  {load_header, 4, 0xfb},
    {load_header, 5, 0xff},  {load_header, 6, 0x04},  {load_header, 8, 0x06},
    {load_header, 9, 0x05},  {load_header, 11, 0x09}, {load_header, 12, 0xa3},
    {load_header, 17, 0x18}, {load_header, 19, 0x38}, {load_header, 20, 0x16},
    {load_header, 0, 0x03},  {load_header, 2, 0x02},  {load_header, 4, 0xfb},
    {load_header, 5, 0xff},  {load_header, 6, 0x04},  {load_header, 8, 0x06},
    {load_header, 9, 0x05},  {load_header, 11, 0x09}, {load_header, 12, 0xa3},
    {load_header, 17, 0x18}, {load_header, 19, 0x38}, {load_header, 20, 0x16},
    {load_pixels, 0, 0x1f},  {load_pixels, 1, 0x20},  {load_pixels, 2, 0x21},
    {load_pixels, 3, 0x22},  {load_pixels, 4, 0x23},  {load_pixels, 5, 0x24},
    {load_pixels, 6, 0x25},  {load_pixels, 7, 0x26},  {load_pixels, 8, 0x27},
    {load_pixels, 9, 0x28},  {load_pixels, 10, 0x29}, {load_pixels, 11, 0x2a},
    {load_header, 0, 0x03},  {load_header, 2, 0x02},  {load_header, 4, 0xfb},
    {load_header, 5, 0xff},  {load_header, 6, 0x04},  {load_header, 8, 0x06},
    {load_header, 9, 0x05},  {load_header, 11, 0x09}, {load_header, 12, 0xa3},
    {load_header, 17, 0x18}, {load_header, 19, 0x38}, {load_header, 20, 0x16},
    {load_pixels, 0, 0x1f},  {load_pixels, 1, 0x20},  {load_pixels, 2, 0x21},
    {load_pixels, 3, 0x22},  {load_pixels, 4, 0x23},  {load_pixels, 5, 0x24},
    {load_pixels, 6, 0x25},  {load_pixels, 7, 0x26},  {load_pixels, 8, 0x27},
    {load_pixels, 9, 0x28},  {load_pixels, 10, 0x29}, {load_pixels, 11, 0x2a},
    {load_header, 1, 0x10},  {load_header, 3, 0x10},  {load_header, 4, 0xfb},
    {load_header, 5, 0xff},  {load_header, 6, 0x04},  {load_header, 8, 0x06},
    {load_header, 9, 0x05},  {load_header, 11, 0x09}, {load_header, 12, 0xa3},
    {load_header, 17, 0x18}, {load_header, 19, 0x38}, {load_header, 20, 0x16},
    {load_pixels, 0, 0x1f},  {load_pixels, 1, 0x20},  {load_pixels, 2, 0x21},
    {load_pixels, 3, 0x22},  {load_pixels, 4, 0x23},  {load_pixels, 5, 0x24},
    {load_pixels, 6, 0x25},  {load_pixels, 7, 0x26},  {load_pixels, 8, 0x27},
    {load_pixels, 9, 0x28},  {load_pixels, 10, 0x29}, {load_pixels, 11, 0x2a},
    {load_pixels, 12, 0x2b}, {load_pixels, 13, 0x2c}, {load_pixels, 14, 0x2d},
    {load_pixels, 15, 0x2e}, {load_pixels, 16, 0x00}, {load_pixels, 17, 0x00},
    {load_pixels, 18, 0x00}, {load_pixels, 19, 0x00},
};

enum LoadCalled : uint8_t {
    load_calls_open,
    load_calls_size,
    load_calls_thread,
    load_calls_exchange,
    load_calls_close,
    load_calls_allocate
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadCall {
    LoadCalled called{};
    uint8_t argument_count{};
    LoadRef arguments[2]{};
    LoadRef result{};
};

inline constexpr LoadCall load_calls[] = {
    {load_calls_open, 1, {{load_path_text, 0}}, {load_file, 0}},
    {load_calls_size, 1, {{load_file, 0}}, {-1, 192}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_allocate, 1, {{-1, 24}}, {load_header, 0}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_allocate, 1, {{-1, 12}}, {load_pixels, 0}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_close, 1, {{load_file, 0}}, {-1, 0}},
    {load_calls_open, 1, {{load_path_text, 0}}, {load_file, 0}},
    {load_calls_size, 1, {{load_file, 0}}, {-1, 192}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_allocate, 1, {{-1, 24}}, {load_header, 0}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_allocate, 1, {{-1, 12}}, {load_pixels, 0}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_close, 1, {{load_file, 0}}, {-1, 0}},
    {load_calls_open, 1, {{load_path_text, 0}}, {load_file, 0}},
    {load_calls_size, 1, {{load_file, 0}}, {-1, 178}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_allocate, 1, {{-1, 24}}, {load_header, 0}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_allocate, 1, {{-1, 6}}, {load_pixels, 0}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_close, 1, {{load_file, 0}}, {-1, 0}},
    {load_calls_open, 1, {{load_path_text, 0}}, {load_file, 0}},
    {load_calls_size, 1, {{load_file, 0}}, {-1, 179}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_allocate, 1, {{-1, 24}}, {load_header, 0}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_allocate, 1, {{-1, 7}}, {load_pixels, 0}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_close, 1, {{load_file, 0}}, {-1, 0}},
    {load_calls_open, 1, {{load_path_text, 0}}, {load_file, 0}},
    {load_calls_size, 1, {{load_file, 0}}, {-1, 172}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_allocate, 1, {{-1, 24}}, {load_header, 0}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_allocate, 1, {{-1, 0}}, {load_pixels, 0}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_close, 1, {{load_file, 0}}, {-1, 0}},
    {load_calls_open, 1, {{load_path_text, 0}}, {load_file, 0}},
    {load_calls_size, 1, {{load_file, 0}}, {-1, 192}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_allocate, 1, {{-1, 24}}, {load_header, 0}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_allocate, 1, {{-1, 12}}, {load_pixels, 0}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_close, 1, {{load_file, 0}}, {-1, 0}},
    {load_calls_open, 1, {{load_path_text, 0}}, {load_file, 0}},
    {load_calls_size, 1, {{load_file, 0}}, {-1, 192}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_close, 1, {{load_file, 0}}, {-1, 0}},
    {load_calls_open, 1, {{load_path_text, 0}}, {load_file, 0}},
    {load_calls_size, 1, {{load_file, 0}}, {-1, 192}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_close, 1, {{load_file, 0}}, {-1, 0}},
    {load_calls_open, 1, {{load_path_text, 0}}, {-1, 0}},
    {load_calls_open, 1, {{load_path_text, 0}}, {load_file, 0}},
    {load_calls_size, 1, {{load_file, 0}}, {-1, 12}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_close, 1, {{load_file, 0}}, {-1, 0}},
    {load_calls_open, 1, {{load_path_text, 0}}, {load_file, 0}},
    {load_calls_size, 1, {{load_file, 0}}, {-1, 192}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_close, 1, {{load_file, 0}}, {-1, 0}},
    {load_calls_open, 1, {{load_path_text, 0}}, {load_file, 0}},
    {load_calls_size, 1, {{load_file, 0}}, {-1, 192}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_allocate, 1, {{-1, 24}}, {load_header, 0}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_allocate, 1, {{-1, 12}}, {load_pixels, 0}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_close, 1, {{load_file, 0}}, {-1, 0}},
    {load_calls_open, 1, {{load_path_text, 0}}, {load_file, 0}},
    {load_calls_size, 1, {{load_file, 0}}, {-1, 192}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_allocate, 1, {{-1, 24}}, {load_header, 0}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_allocate, 1, {{-1, 20}}, {load_pixels, 0}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_close, 1, {{load_file, 0}}, {-1, 0}},
    {load_calls_open, 1, {{load_path_text, 0}}, {load_file, 0}},
    {load_calls_size, 1, {{load_file, 0}}, {-1, 192}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_thread, 0, {}, {-1, 1}},
    {load_calls_exchange, 2, {{-3, 0}, {-1, 1}}, {-1, 1}},
    {load_calls_close, 1, {{load_file, 0}}, {-1, 0}},
};
// End of reference cases kpspkwzxjh.

// Reference cases, generated: set nryrxyrmrh, 22 cases. Do not edit by hand.
enum ScaledBuffer : int8_t {
    scaled_surface,
    scaled_pic,
    scaled_out,
    scaled_samples,
    scaled_parts,
    scaled_leaf,
    scaled_blend,
    scaled_display,
    scaled_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScaledRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScaledCase {
    ScaledRef target{};
    ScaledRef picture{};
    int32_t x{};
    int32_t y{};
    uint32_t sx_low{};
    uint32_t sx_high{};
    uint32_t sy_low{};
    uint32_t sy_high{};
    int32_t surface_pitch{};
    ScaledRef surface_data{};
    int32_t surface_clip[4]{};
    uint16_t pic_width{};
    uint16_t pic_height{};
    int16_t pic_ox{};
    int16_t pic_oy{};
    uint8_t pic_children{};
    ScaledRef pic_data{};
    uint8_t samples_values[12]{};
    uint8_t samples_left{};
    uint8_t samples_right{};
    ScaledRef parts_first{};
    ScaledRef parts_second{};
    ScaledRef leaf_data{};
    ScaledRef blend_data{};
    ScaledRef display_alpha{};
    ScaledRef current{};
    /// Index into scaled_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ScaledCase scaled_cases[] = {
    {{scaled_surface, 0},
     {scaled_pic, 0},
     1,
     2,
     0u,
     1072693248u,
     0u,
     1072693248u,
     9,
     {scaled_out, 0},
     {0, 0, 6, 5},
     4u,
     3u,
     0,
     0,
     0u,
     {scaled_samples, 16384},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     0,
     12},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     0,
     0,
     0u,
     1058013184u,
     0u,
     1072693248u,
     9,
     {scaled_out, 0},
     {0, 0, 6, 5},
     32768u,
     1u,
     0,
     0,
     0u,
     {scaled_samples, 16384},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     12,
     2},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     1,
     1,
     0u,
     1073217536u,
     0u,
     1073479680u,
     9,
     {scaled_out, 0},
     {1, 1, 5, 4},
     4u,
     3u,
     2,
     2,
     0u,
     {scaled_samples, 16384},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     14,
     6},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     0,
     1,
     0u,
     1072168960u,
     0u,
     1071644672u,
     9,
     {scaled_out, 0},
     {0, 0, 6, 5},
     4u,
     3u,
     -2,
     -3,
     0u,
     {scaled_samples, 16384},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     20,
     3},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     6,
     5,
     0u,
     1073741824u,
     0u,
     1073741824u,
     9,
     {scaled_out, 0},
     {0, 0, 6, 5},
     4u,
     3u,
     0,
     0,
     0u,
     {scaled_samples, 16384},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     23,
     1},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     1,
     2,
     0u,
     1073217536u,
     1717986918u,
     1073112678u,
     9,
     {scaled_out, 0},
     {0, 0, 6, 5},
     4u,
     3u,
     0,
     0,
     2u,
     {scaled_parts, 0},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     24,
     24},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     1,
     0,
     0u,
     1070596096u,
     0u,
     1071644672u,
     9,
     {scaled_out, 0},
     {0, 0, 6, 5},
     4u,
     3u,
     0,
     0,
     2u,
     {scaled_parts, 0},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     48,
     1},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     1,
     2,
     0u,
     1072693248u,
     0u,
     1072693248u,
     9,
     {scaled_out, 0},
     {0, 0, 6, 5},
     4u,
     3u,
     0,
     0,
     1u,
     {scaled_parts, 0},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     49,
     12},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     0,
     0,
     2576980378u,
     1070176665u,
     0u,
     1072693248u,
     9,
     {scaled_out, 0},
     {0, 0, 6, 5},
     4u,
     3u,
     0,
     0,
     0u,
     {scaled_samples, 16384},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     61,
     0},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     1,
     2,
     0u,
     1072693248u,
     0u,
     3220176896u,
     9,
     {scaled_out, 0},
     {0, 0, 6, 5},
     4u,
     3u,
     0,
     0,
     0u,
     {scaled_samples, 16384},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     61,
     0},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     7,
     3,
     0u,
     1072693248u,
     0u,
     1072693248u,
     9,
     {scaled_out, 0},
     {0, 0, 6, 5},
     4u,
     3u,
     0,
     0,
     0u,
     {scaled_samples, 16384},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     61,
     0},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     0,
     6,
     0u,
     1072693248u,
     0u,
     1072693248u,
     9,
     {scaled_out, 0},
     {0, 0, 6, 5},
     4u,
     3u,
     0,
     0,
     0u,
     {scaled_samples, 16384},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     61,
     0},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     0,
     0,
     0u,
     1072693248u,
     0u,
     1072693248u,
     9,
     {scaled_out, 0},
     {0, 0, 6, 5},
     1u,
     1u,
     0,
     0,
     0u,
     {scaled_samples, 16384},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     61,
     1},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     0,
     0,
     0u,
     1073479680u,
     0u,
     1073741824u,
     9,
     {scaled_out, 0},
     {0, 0, 6, 5},
     4u,
     3u,
     0,
     0,
     0u,
     {scaled_samples, 16384},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     62,
     42},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     0,
     0,
     0u,
     1072955392u,
     0u,
     1073217536u,
     9,
     {scaled_out, 0},
     {2, 2, 6, 5},
     4u,
     3u,
     0,
     0,
     0u,
     {scaled_samples, 16384},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     104,
     6},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     1,
     0,
     0u,
     1072955392u,
     0u,
     1073479680u,
     9,
     {scaled_out, 0},
     {0, 0, 6, 5},
     4u,
     3u,
     1,
     -1,
     0u,
     {scaled_samples, 16384},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     110,
     25},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     0,
     0,
     0u,
     1072693248u,
     0u,
     1070596096u,
     9,
     {scaled_out, 0},
     {0, 0, 6, 5},
     4u,
     3u,
     0,
     0,
     0u,
     {scaled_samples, 16384},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     135,
     0},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     0,
     0,
     0u,
     1072693248u,
     0u,
     1072693248u,
     9,
     {scaled_out, 0},
     {3, 2, 6, 5},
     4u,
     3u,
     0,
     0,
     0u,
     {scaled_samples, 16384},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     135,
     1},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     7,
     0,
     0u,
     1072693248u,
     0u,
     1072693248u,
     9,
     {scaled_out, 0},
     {0, 0, 6, 5},
     4u,
     3u,
     0,
     0,
     0u,
     {-1, 0},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     136,
     0},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     0,
     6,
     0u,
     1072693248u,
     0u,
     1072693248u,
     9,
     {scaled_out, 0},
     {0, 0, 6, 5},
     4u,
     3u,
     0,
     0,
     0u,
     {-1, 0},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     136,
     0},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     -3,
     1,
     0u,
     1074397184u,
     0u,
     1072168960u,
     9,
     {scaled_out, 0},
     {0, 0, 6, 5},
     4u,
     3u,
     0,
     0,
     2u,
     {scaled_parts, 0},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     136,
     14},
    {{scaled_surface, 0},
     {scaled_pic, 0},
     2,
     -2,
     0u,
     1072168960u,
     0u,
     1074397184u,
     9,
     {scaled_out, 0},
     {0, 0, 6, 5},
     4u,
     3u,
     0,
     0,
     2u,
     {scaled_parts, 0},
     {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u},
     67u,
     76u,
     {scaled_leaf, 0},
     {scaled_blend, 0},
     {scaled_samples, 16384},
     {scaled_samples, 16384},
     {scaled_table, 0},
     {scaled_display, 0},
     150,
     18},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScaledChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ScaledChange scaled_changes[] = {
    {scaled_out, 19, 0x01}, {scaled_out, 20, 0x02}, {scaled_out, 21, 0x03}, {scaled_out, 22, 0x04},
    {scaled_out, 28, 0x05}, {scaled_out, 29, 0x06}, {scaled_out, 30, 0x07}, {scaled_out, 31, 0x08},
    {scaled_out, 37, 0x09}, {scaled_out, 38, 0x0a}, {scaled_out, 39, 0x0b}, {scaled_out, 40, 0x0c},
    {scaled_out, 0, 0x01},  {scaled_out, 1, 0x43},  {scaled_out, 10, 0x07}, {scaled_out, 11, 0x07},
    {scaled_out, 12, 0x08}, {scaled_out, 19, 0x07}, {scaled_out, 20, 0x07}, {scaled_out, 21, 0x08},
    {scaled_out, 19, 0x01}, {scaled_out, 20, 0x02}, {scaled_out, 21, 0x03}, {scaled_out, 51, 0x01},
    {scaled_out, 19, 0x79}, {scaled_out, 20, 0x79}, {scaled_out, 21, 0x02}, {scaled_out, 22, 0x02},
    {scaled_out, 23, 0x79}, {scaled_out, 24, 0x79}, {scaled_out, 28, 0x79}, {scaled_out, 29, 0x79},
    {scaled_out, 30, 0x02}, {scaled_out, 31, 0x02}, {scaled_out, 32, 0x79}, {scaled_out, 33, 0x79},
    {scaled_out, 37, 0x79}, {scaled_out, 38, 0x79}, {scaled_out, 39, 0x79}, {scaled_out, 40, 0x79},
    {scaled_out, 41, 0x79}, {scaled_out, 42, 0x79}, {scaled_out, 46, 0x79}, {scaled_out, 47, 0x79},
    {scaled_out, 48, 0x79}, {scaled_out, 49, 0x79}, {scaled_out, 50, 0x79}, {scaled_out, 51, 0x79},
    {scaled_out, 1, 0x79},  {scaled_out, 19, 0x01}, {scaled_out, 20, 0x02}, {scaled_out, 21, 0x03},
    {scaled_out, 22, 0x04}, {scaled_out, 28, 0x05}, {scaled_out, 29, 0x06}, {scaled_out, 30, 0x07},
    {scaled_out, 31, 0x08}, {scaled_out, 37, 0x09}, {scaled_out, 38, 0x0a}, {scaled_out, 39, 0x0b},
    {scaled_out, 40, 0x0c}, {scaled_out, 0, 0x01},  {scaled_out, 0, 0x01},  {scaled_out, 1, 0x01},
    {scaled_out, 2, 0x02},  {scaled_out, 3, 0x02},  {scaled_out, 4, 0x03},  {scaled_out, 5, 0x03},
    {scaled_out, 6, 0x04},  {scaled_out, 9, 0x01},  {scaled_out, 10, 0x01}, {scaled_out, 11, 0x02},
    {scaled_out, 12, 0x02}, {scaled_out, 13, 0x03}, {scaled_out, 14, 0x03}, {scaled_out, 15, 0x04},
    {scaled_out, 18, 0x05}, {scaled_out, 19, 0x05}, {scaled_out, 20, 0x06}, {scaled_out, 21, 0x06},
    {scaled_out, 22, 0x07}, {scaled_out, 23, 0x07}, {scaled_out, 24, 0x08}, {scaled_out, 27, 0x05},
    {scaled_out, 28, 0x05}, {scaled_out, 29, 0x06}, {scaled_out, 30, 0x06}, {scaled_out, 31, 0x07},
    {scaled_out, 32, 0x07}, {scaled_out, 33, 0x08}, {scaled_out, 36, 0x09}, {scaled_out, 37, 0x09},
    {scaled_out, 38, 0x0a}, {scaled_out, 39, 0x0a}, {scaled_out, 40, 0x0b}, {scaled_out, 41, 0x0b},
    {scaled_out, 42, 0x0c}, {scaled_out, 45, 0x09}, {scaled_out, 46, 0x09}, {scaled_out, 47, 0x0a},
    {scaled_out, 48, 0x0a}, {scaled_out, 49, 0x0b}, {scaled_out, 50, 0x0b}, {scaled_out, 51, 0x0c},
    {scaled_out, 20, 0x06}, {scaled_out, 21, 0x06}, {scaled_out, 22, 0x07}, {scaled_out, 29, 0x06},
    {scaled_out, 30, 0x06}, {scaled_out, 31, 0x07}, {scaled_out, 9, 0x01},  {scaled_out, 10, 0x01},
    {scaled_out, 11, 0x02}, {scaled_out, 12, 0x03}, {scaled_out, 13, 0x04}, {scaled_out, 18, 0x01},
    {scaled_out, 19, 0x01}, {scaled_out, 20, 0x02}, {scaled_out, 21, 0x03}, {scaled_out, 22, 0x04},
    {scaled_out, 27, 0x05}, {scaled_out, 28, 0x05}, {scaled_out, 29, 0x06}, {scaled_out, 30, 0x07},
    {scaled_out, 31, 0x08}, {scaled_out, 36, 0x05}, {scaled_out, 37, 0x05}, {scaled_out, 38, 0x06},
    {scaled_out, 39, 0x07}, {scaled_out, 40, 0x08}, {scaled_out, 45, 0x09}, {scaled_out, 46, 0x09},
    {scaled_out, 47, 0x0a}, {scaled_out, 48, 0x0b}, {scaled_out, 49, 0x0c}, {scaled_out, 21, 0x0c},
    {scaled_out, 9, 0x79},  {scaled_out, 10, 0x79}, {scaled_out, 11, 0x79}, {scaled_out, 12, 0x79},
    {scaled_out, 13, 0x02}, {scaled_out, 14, 0x02}, {scaled_out, 15, 0x02}, {scaled_out, 18, 0x79},
    {scaled_out, 19, 0x79}, {scaled_out, 20, 0x79}, {scaled_out, 21, 0x79}, {scaled_out, 22, 0x79},
    {scaled_out, 23, 0x79}, {scaled_out, 24, 0x79}, {scaled_out, 2, 0x79},  {scaled_out, 3, 0x02},
    {scaled_out, 4, 0x79},  {scaled_out, 11, 0x79}, {scaled_out, 12, 0x02}, {scaled_out, 13, 0x79},
    {scaled_out, 20, 0x79}, {scaled_out, 21, 0x02}, {scaled_out, 22, 0x79}, {scaled_out, 29, 0x79},
    {scaled_out, 30, 0x02}, {scaled_out, 31, 0x79}, {scaled_out, 38, 0x79}, {scaled_out, 39, 0x79},
    {scaled_out, 40, 0x79}, {scaled_out, 47, 0x79}, {scaled_out, 48, 0x79}, {scaled_out, 49, 0x79},
};
// End of reference cases nryrxyrmrh.

// Reference cases, generated: set vjhkmgwqgg, 3 cases. Do not edit by hand.
enum LiteralBuffer : int8_t { literal_out };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LiteralRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LiteralCase {
    LiteralRef output{};
    int32_t count{};
    int32_t emitted{};
    uint32_t prefix{};
    uint8_t suffix{};
    LiteralRef result{};
    bool emitted_written{};
    int32_t emitted_after{};
    bool prefix_written{};
    uint32_t prefix_after{};
    bool suffix_written{};
    uint8_t suffix_after{};
    /// Index into literal_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr LiteralCase literal_cases[] = {
    {{literal_out, 0}, 4, 5, 151454466u, 43u, {literal_out, 5}, true, 10, false, 0, false, 0, 0, 5},
    {{literal_out, 0},
     65,
     5,
     151454466u,
     43u,
     {literal_out, 67},
     true,
     72,
     false,
     0,
     false,
     0,
     5,
     67},
    {{-1, 0}, 129, 5, 151454466u, 43u, {-1, 0}, true, 137, false, 0, false, 0, 72, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LiteralChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LiteralChange literal_changes[] = {
    {literal_out, 0, 0x0c},  {literal_out, 1, 0x02},  {literal_out, 2, 0x03},
    {literal_out, 3, 0x07},  {literal_out, 4, 0x09},  {literal_out, 0, 0xfc},
    {literal_out, 1, 0x02},  {literal_out, 2, 0x03},  {literal_out, 3, 0x07},
    {literal_out, 4, 0x09},  {literal_out, 5, 0x00},  {literal_out, 6, 0x00},
    {literal_out, 7, 0x00},  {literal_out, 8, 0x00},  {literal_out, 9, 0x00},
    {literal_out, 10, 0x00}, {literal_out, 11, 0x00}, {literal_out, 12, 0x00},
    {literal_out, 13, 0x00}, {literal_out, 14, 0x00}, {literal_out, 15, 0x00},
    {literal_out, 16, 0x00}, {literal_out, 17, 0x00}, {literal_out, 18, 0x00},
    {literal_out, 19, 0x00}, {literal_out, 20, 0x00}, {literal_out, 21, 0x00},
    {literal_out, 22, 0x00}, {literal_out, 23, 0x00}, {literal_out, 24, 0x00},
    {literal_out, 25, 0x00}, {literal_out, 26, 0x00}, {literal_out, 27, 0x00},
    {literal_out, 28, 0x00}, {literal_out, 29, 0x00}, {literal_out, 30, 0x00},
    {literal_out, 31, 0x00}, {literal_out, 32, 0x00}, {literal_out, 33, 0x00},
    {literal_out, 34, 0x00}, {literal_out, 35, 0x00}, {literal_out, 36, 0x00},
    {literal_out, 37, 0x00}, {literal_out, 38, 0x00}, {literal_out, 39, 0x00},
    {literal_out, 40, 0x00}, {literal_out, 41, 0x00}, {literal_out, 42, 0x00},
    {literal_out, 43, 0x00}, {literal_out, 44, 0x00}, {literal_out, 45, 0x00},
    {literal_out, 46, 0x00}, {literal_out, 47, 0x00}, {literal_out, 48, 0x00},
    {literal_out, 49, 0x00}, {literal_out, 50, 0x00}, {literal_out, 51, 0x00},
    {literal_out, 52, 0x00}, {literal_out, 53, 0x00}, {literal_out, 54, 0x00},
    {literal_out, 55, 0x00}, {literal_out, 56, 0x00}, {literal_out, 57, 0x00},
    {literal_out, 58, 0x00}, {literal_out, 59, 0x00}, {literal_out, 60, 0x00},
    {literal_out, 61, 0x00}, {literal_out, 62, 0x00}, {literal_out, 63, 0x00},
    {literal_out, 64, 0x00}, {literal_out, 65, 0x00}, {literal_out, 66, 0x2b},
};
// End of reference cases vjhkmgwqgg.

// Reference cases, generated: set vmkrtxryjt, 5 cases. Do not edit by hand.
enum RepeatBuffer : int8_t { repeat_out };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RepeatRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RepeatCase {
    RepeatRef output{};
    int32_t count{};
    uint8_t colour{};
    uint8_t key{};
    int32_t emitted{};
    RepeatRef result{};
    bool emitted_written{};
    int32_t emitted_after{};
    /// Index into repeat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RepeatCase repeat_cases[] = {
    {{repeat_out, 0}, 65, 2u, 3u, 5, {repeat_out, 4}, true, 9, 0, 4},
    {{repeat_out, 0}, 128, 3u, 3u, 5, {repeat_out, 2}, true, 7, 4, 2},
    {{-1, 0}, 256, 3u, 3u, 5, {-1, 0}, true, 8, 6, 0},
    {{-1, 0}, 160, 5u, 3u, 5, {-1, 0}, true, 11, 6, 0},
    {{repeat_out, 0}, 127, 197u, 197u, 5, {repeat_out, 1}, true, 6, 6, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RepeatChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RepeatChange repeat_changes[] = {
    {repeat_out, 0, 0xfe},
    {repeat_out, 1, 0x02},
    {repeat_out, 2, 0x02},
    {repeat_out, 3, 0x02},
    {repeat_out, 0, 0xff},
    {repeat_out, 1, 0x03},
    {repeat_out, 0, 0xff},
};
// End of reference cases vmkrtxryjt.

// Reference cases, generated: set xmvynngtkn, 6 cases. Do not edit by hand.
enum RowBuffer : int8_t { row_out, row_rows };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RowCase {
    RowRef output{};
    RowRef input{};
    int32_t width{};
    uint8_t key{};
    uint8_t rows_data[24]{};
    int32_t emitted{};
    int32_t result{};
    bool emitted_written{};
    int32_t emitted_after{};
    /// Index into row_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RowCase row_cases[] = {
    {{row_out, 0},
     {row_rows, 0},
     8,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 2u, 2u, 2u,
      3u, 0u, 0u, 4u, 1u, 1u, 4u, 4u, 0u, 1u, 2u, 3u},
     5,
     0,
     false,
     0,
     0,
     0},
    {{row_out, 0},
     {row_rows, 0},
     24,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 2u, 2u, 2u,
      3u, 0u, 0u, 4u, 1u, 1u, 4u, 4u, 0u, 1u, 2u, 3u},
     5,
     19,
     true,
     19,
     0,
     19},
    {{row_out, 0},
     {row_rows, 0},
     8,
     0u,
     {1u, 1u, 4u, 4u, 0u, 1u, 2u, 3u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     5,
     9,
     true,
     9,
     19,
     9},
    {{-1, 0},
     {row_rows, 0},
     24,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 2u, 2u, 2u,
      3u, 0u, 0u, 4u, 1u, 1u, 4u, 4u, 0u, 1u, 2u, 3u},
     5,
     19,
     true,
     19,
     28,
     0},
    {{-1, 0},
     {row_rows, 0},
     8,
     201u,
     {201u, 201u, 0u, 3u, 3u, 3u, 201u, 8u, 0u, 0u, 0u, 0u,
      0u,   0u,   0u, 0u, 0u, 0u, 0u,   0u, 0u, 0u, 0u, 0u},
     5,
     8,
     true,
     8,
     28,
     0},
    {{row_out, 0},
     {row_rows, 0},
     8,
     201u,
     {201u, 201u, 0u, 3u, 3u, 3u, 201u, 8u, 0u, 0u, 0u, 0u,
      0u,   0u,   0u, 0u, 0u, 0u, 0u,   0u, 0u, 0u, 0u, 0u},
     5,
     8,
     true,
     8,
     28,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RowChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RowChange row_changes[] = {
    {row_out, 0, 0x11},  {row_out, 1, 0x00},  {row_out, 2, 0x01},  {row_out, 3, 0x0a},
    {row_out, 4, 0x02},  {row_out, 5, 0x00},  {row_out, 6, 0x03},  {row_out, 7, 0x05},
    {row_out, 8, 0x10},  {row_out, 9, 0x04},  {row_out, 10, 0x01}, {row_out, 11, 0x01},
    {row_out, 12, 0x04}, {row_out, 13, 0x04}, {row_out, 14, 0x03}, {row_out, 15, 0x08},
    {row_out, 16, 0x01}, {row_out, 17, 0x02}, {row_out, 18, 0x03}, {row_out, 0, 0x06},
    {row_out, 1, 0x01},  {row_out, 2, 0x06},  {row_out, 3, 0x04},  {row_out, 4, 0x03},
    {row_out, 5, 0x08},  {row_out, 6, 0x01},  {row_out, 7, 0x02},  {row_out, 8, 0x03},
    {row_out, 0, 0x05},  {row_out, 1, 0x00},  {row_out, 2, 0x00},  {row_out, 3, 0x0a},
    {row_out, 4, 0x03},  {row_out, 5, 0x03},  {row_out, 6, 0x00},  {row_out, 7, 0x08},
};
// End of reference cases xmvynngtkn.

// Reference cases, generated: set wkxjgmmnym, 5 cases. Do not edit by hand.
enum LengthsBuffer : int8_t { lengths_out, lengths_rows, lengths_pic };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LengthsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LengthsCase {
    LengthsRef output{};
    LengthsRef picture{};
    uint8_t rows_data[24]{};
    uint16_t pic_width{};
    uint16_t pic_height{};
    uint8_t pic_key{};
    LengthsRef pic_data{};
    int32_t emitted{};
    int32_t result{};
    bool emitted_written{};
    int32_t emitted_after{};
    /// Index into lengths_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr LengthsCase lengths_cases[] = {
    {{lengths_out, 0},
     {lengths_pic, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 2u, 2u, 2u,
      3u, 0u, 0u, 4u, 1u, 1u, 4u, 4u, 0u, 1u, 2u, 3u},
     8u,
     3u,
     0u,
     {lengths_rows, 0},
     37,
     24,
     true,
     9,
     0,
     24},
    {{-1, 0},
     {lengths_pic, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 2u, 2u, 2u,
      3u, 0u, 0u, 4u, 1u, 1u, 4u, 4u, 0u, 1u, 2u, 3u},
     8u,
     3u,
     0u,
     {lengths_rows, 0},
     37,
     24,
     true,
     9,
     24,
     0},
    {{lengths_out, 0},
     {lengths_pic, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 2u, 2u, 2u,
      3u, 0u, 0u, 4u, 1u, 1u, 4u, 4u, 0u, 1u, 2u, 3u},
     8u,
     0u,
     0u,
     {lengths_rows, 0},
     37,
     0,
     false,
     0,
     24,
     0},
    {{lengths_out, 0},
     {lengths_pic, 0},
     {201u, 0u, 0u, 0u, 201u, 1u, 201u, 201u, 201u, 201u, 201u, 201u,
      3u,   4u, 5u, 6u, 7u,   8u, 201u, 0u,   1u,   2u,   201u, 201u},
     6u,
     4u,
     201u,
     {lengths_rows, 0},
     37,
     27,
     true,
     6,
     24,
     27},
    {{-1, 0},
     {lengths_pic, 0},
     {201u, 0u, 0u, 0u, 201u, 1u, 201u, 201u, 201u, 201u, 201u, 201u,
      3u,   4u, 5u, 6u, 7u,   8u, 201u, 0u,   1u,   2u,   201u, 201u},
     6u,
     4u,
     201u,
     {lengths_rows, 0},
     37,
     27,
     true,
     6,
     51,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LengthsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LengthsChange lengths_changes[] = {
    {lengths_out, 0, 0x00},  {lengths_out, 1, 0x00},  {lengths_out, 2, 0x09},
    {lengths_out, 3, 0x00},  {lengths_out, 4, 0x00},  {lengths_out, 5, 0x01},
    {lengths_out, 6, 0x0a},  {lengths_out, 7, 0x02},  {lengths_out, 8, 0x00},
    {lengths_out, 9, 0x03},  {lengths_out, 10, 0x05}, {lengths_out, 11, 0x00},
    {lengths_out, 12, 0x04}, {lengths_out, 13, 0x09}, {lengths_out, 14, 0x00},
    {lengths_out, 15, 0x06}, {lengths_out, 16, 0x01}, {lengths_out, 17, 0x06},
    {lengths_out, 18, 0x04}, {lengths_out, 19, 0x03}, {lengths_out, 20, 0x08},
    {lengths_out, 21, 0x01}, {lengths_out, 22, 0x02}, {lengths_out, 23, 0x03},
    {lengths_out, 0, 0x06},  {lengths_out, 1, 0x00},  {lengths_out, 2, 0x03},
    {lengths_out, 3, 0x0a},  {lengths_out, 4, 0x00},  {lengths_out, 5, 0x03},
    {lengths_out, 6, 0x00},  {lengths_out, 7, 0x01},  {lengths_out, 8, 0x00},
    {lengths_out, 9, 0x00},  {lengths_out, 10, 0x07}, {lengths_out, 11, 0x00},
    {lengths_out, 12, 0x14}, {lengths_out, 13, 0x03}, {lengths_out, 14, 0x04},
    {lengths_out, 15, 0x05}, {lengths_out, 16, 0x06}, {lengths_out, 17, 0x07},
    {lengths_out, 18, 0x08}, {lengths_out, 19, 0x06}, {lengths_out, 20, 0x00},
    {lengths_out, 21, 0x03}, {lengths_out, 22, 0x08}, {lengths_out, 23, 0x00},
    {lengths_out, 24, 0x01}, {lengths_out, 25, 0x02}, {lengths_out, 26, 0x05},
};
// End of reference cases wkxjgmmnym.

/// Applies the changes for one output, leaving sentinels and padding intact.
template <class Case, class Changes, class T>
void apply(const Case& c, const Changes& changes, int buffer, T& out) {
    auto* data = reinterpret_cast<uint8_t*>(&out);
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        if (change.buffer != buffer)
            continue;
        OA_CHECK(change.offset < sizeof out);
        if (change.offset < sizeof out)
            data[change.offset] = change.value;
    }
}

/// The same sequence buffer backs all six sets of cursor cases.
oa_ref32 sequence_reference() {
    KingdomsFeatureCursor bound{};
    apply(bind_frame_cases[0], bind_frame_changes, bind_frame_cur, bound);
    return bound.sequence;
}

struct Animation {
    oa::formats::gaf::Sequence sequence{};
    KingdomsFeatureCursor initial{};
    KingdomsFeatureCursor cursor{};

    explicit Animation(const auto& c) {
        sequence.repeat_flags = c.seq_flags;
        sequence.frames.resize(c.seq_count);
        const uint16_t delays[] = {c.seq_first, c.seq_second, c.seq_third};
        for (size_t i = 0; i < sequence.frames.size(); ++i)
            sequence.frames[i].duration = delays[i];
        initial.frame = c.cur_index;
        initial.remaining = c.cur_ticks;
        initial.repeat = c.cur_repeat;
        std::ranges::copy(c.cur_padding, initial.block_after_repeat);
        initial.sequence = c.cur_bound.buffer < 0 ? 0 : sequence_reference();
        cursor = initial;
    }

    const oa::formats::gaf::Sequence* resolved() const {
        return initial.sequence ? &sequence : nullptr;
    }

    void check(const KingdomsFeatureCursor& expected) const {
        OA_CHECK(cursor.frame == expected.frame);
        OA_CHECK(cursor.remaining == expected.remaining);
        OA_CHECK(cursor.repeat == expected.repeat);
        OA_CHECK(std::ranges::equal(cursor.block_after_repeat, expected.block_after_repeat));
        OA_CHECK(cursor.sequence == expected.sequence);
    }

    void check(const auto& c, const auto& changes) const {
        auto expected = initial;
        apply(c, changes, c.cursor.buffer, expected);
        check(expected);
    }
};

void check_animation() {
    for (const auto& c : pointer_cases) {
        Animation a(c);
        const auto* frame = render_frame_pointer(a.cursor, a.resolved());
        const uint32_t references[] = {21, 22, 23};
        OA_CHECK((frame ? references[frame - a.sequence.frames.data()] : 0) == c.result);
        a.check(a.initial);
    }
    for (const auto& c : delay_cases) {
        Animation a(c);
        OA_CHECK(render_frame_delay(a.cursor, a.resolved()) == c.result);
        a.check(a.initial);
    }
    for (const auto& c : store_index_cases) {
        Animation a(c);
        OA_CHECK(render_store_frame_index(a.cursor, a.resolved(), c.index) == c.result);
        a.check(c, store_index_changes);
    }
    for (const auto& c : bind_frame_cases) {
        Animation a(c);
        render_bind_frame_sequence(a.cursor, sequence_reference(), a.sequence, c.index);
        a.check(c, bind_frame_changes);
    }
    for (const auto& c : step_cases) {
        Animation a(c);
        const auto advanced = render_step_frame(a.cursor, a.resolved());
        OA_CHECK(static_cast<int32_t>(advanced) == c.result);
        a.check(c, step_changes);
    }
    for (const auto& c : elapsed_cases) {
        Animation a(c);
        render_step_frame_by_time(a.cursor, a.resolved(), c.delta);
        a.check(c, elapsed_changes);
    }
}

/// Records renderer operations and the display copy under their respective locks.
struct Backend {
    KingdomsDrawHolder holder{};
    oa_ref32 held{};
    oa_ref32 created{};
    bool clear_on_release{};
    ImageColour colours[256]{};
    std::vector<ReplaceCalled> calls{};

    HeldPaletteHooks hooks() {
        return {
            this,
            [](void* p) -> KingdomsDrawHolder& {
                auto& b = *static_cast<Backend*>(p);
                b.calls.push_back(replace_calls_get);
                return b.holder;
            },
            [](void* p, KingdomsDrawHolder& h) {
                auto& b = *static_cast<Backend*>(p);
                OA_CHECK(&h == &b.holder);
                b.calls.push_back(replace_calls_lock);
                h.flag = 1;
                ++h.use_count;
                return h.backend;
            },
            [](void* p, oa_ref32 device, oa_ref32& handle) {
                auto& b = *static_cast<Backend*>(p);
                OA_CHECK(device == b.holder.backend && b.holder.use_count == 1);
                OA_CHECK(&handle == &b.held && handle != 0);
                b.calls.push_back(replace_calls_release);
                if (b.clear_on_release)
                    handle = 0;
            },
            [](void* p, oa_ref32 device, const ImageColour* source) {
                auto& b = *static_cast<Backend*>(p);
                OA_CHECK(device == b.holder.backend && b.holder.use_count == 1);
                OA_CHECK(source == b.colours);
                b.calls.push_back(replace_calls_create);
                return b.created;
            },
            [](void* p, KingdomsDrawHolder& h) {
                auto& b = *static_cast<Backend*>(p);
                OA_CHECK(&h == &b.holder && h.use_count == 1);
                if (!--h.use_count)
                    h.flag = 0;
                b.calls.push_back(replace_calls_unlock);
            }
        };
    }

    void check(const auto& c, const auto& recorded) const {
        OA_CHECK(held == (c.held_written ? c.held_after : c.held));
        OA_CHECK(!holder.flag && !holder.use_count);
        OA_CHECK(calls.size() == c.call_count);
        for (size_t i = 0; i < std::min<size_t>(calls.size(), c.call_count); ++i) {
            const auto& call = recorded[c.first_call + i];
            OA_CHECK(static_cast<int>(call.called) == static_cast<int>(calls[i]));
            if (calls[i] == replace_calls_lock || calls[i] == replace_calls_unlock)
                OA_CHECK(call.arguments[0].buffer == replace_holder);
            if (calls[i] == replace_calls_release || calls[i] == replace_calls_create)
                OA_CHECK(call.arguments[0].buffer == replace_device);
            if (calls[i] == replace_calls_release)
                OA_CHECK(call.arguments[1].buffer == -3);
        }
    }
};

void check_palettes() {
    for (const auto& c : replace_cases) {
        Backend b;
        b.holder.backend = 71;
        b.held = c.held;
        b.clear_on_release = c.held == 123;
        std::memcpy(static_cast<void*>(b.colours), c.colours_rgb, sizeof c.colours_rgb);
        PaletteDisplay display{};
        PaletteDisplay expected{};
        for (const auto& call : std::span(replace_calls).subspan(c.first_call, c.call_count)) {
            if (call.called == replace_calls_create) {
                OA_CHECK(call.arguments[1].buffer == c.palette.buffer);
                b.created = static_cast<oa_ref32>(call.result.offset);
            }
            if (call.called == replace_calls_copy) {
                OA_CHECK(call.arguments[0].buffer == c.palette.buffer);
                std::copy_n(
                    b.colours, call.arguments[2].offset, expected.entries + call.arguments[1].offset
                );
            }
        }
        PaletteLock lock;
        lock.hooks = {
            &b,
            [](void* p, uint32_t value) -> uint32_t {
                auto& backend = *static_cast<Backend*>(p);
                OA_CHECK(backend.holder.use_count == 1 && backend.held == backend.created);
                if (value)
                    backend.calls.push_back(replace_calls_copy);
                return 0;
            },
            nullptr,
            [](void*) {}
        };
        OA_CHECK(
            render_replace_held_palette(
                b.held, display, b.colours, c.start, c.count, lock, b.hooks()
            ) == c.result
        );
        OA_CHECK(std::memcmp(&display, &expected, sizeof display) == 0);
        b.check(c, replace_calls);
    }
    for (const auto& c : release_cases) {
        Backend b;
        b.holder.backend = 71;
        b.held = c.held;
        b.clear_on_release = c.held == 123;
        render_release_held_palette(b.held, b.hooks());
        b.check(c, release_calls);
    }
}

/// Builds the loose file from its little-endian words for this lookup.
void write_file(const std::filesystem::path& root, const auto& c) {
    const auto file = root / "unit.gaf";
    if (!c.entry_size) {
        std::filesystem::remove(file);
        return;
    }
    uint8_t data[192]{};
    for (size_t i = 0; i < std::size(c.archive_content); ++i)
        bytes::store_le32(data + i * 4, c.archive_content[i]);
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char*>(data), c.entry_size);
    OA_CHECK(out.good());
}

void check_files() {
    const auto root = std::filesystem::temp_directory_path() /
                      ("oa-first-picture-" + std::to_string(std::random_device{}()));
    if (!std::filesystem::create_directory(root)) {
        OA_CHECK(false);
        return;
    }
    for (const auto& c : dimensions_cases) {
        write_file(root, c);
        oa::AssetStore assets(root);
        uint32_t result[] = {0xcccccccc, 0xcccccccc};
        uint32_t expected[] = {0xcccccccc, 0xcccccccc};
        apply(c, dimensions_changes, dimensions_dimensions, expected);
        render_picture_header_size(
            assets,
            "unit.gaf",
            reinterpret_cast<const char*>(c.requested_text),
            result[0],
            result[1]
        );
        OA_CHECK(result[0] == expected[0] && result[1] == expected[1]);
        OA_CHECK(
            (dimensions_calls[c.first_call].result.buffer == dimensions_file) ==
            assets.read_if_present("unit.gaf").has_value()
        );
    }
    for (const auto& c : load_cases) {
        write_file(root, c);
        oa::AssetStore assets(root);
        ImageBuffers images;
        const auto block = render_load_picture(
            images, assets, "unit.gaf", reinterpret_cast<const char*>(c.requested_text)
        );
        OA_CHECK((block != 0) == (c.result.buffer == load_header));
        if (!block)
            continue;
        Picture expected{};
        apply(c, load_changes, load_header, expected);
        const auto header = images.bytes(block);
        OA_CHECK(header.size() == 24);
        if (header.size() != 24)
            continue;
        Picture picture{};
        std::memcpy(static_cast<void*>(&picture), header.data(), sizeof picture);
        OA_CHECK(expected.data != 0 && picture.data != 0 && picture.data != block);
        if (!picture.data || picture.data == block)
            continue;
        // The two stores assign different references to the same pixel block.
        expected.data = picture.data;
        OA_CHECK(std::memcmp(&picture, &expected, sizeof picture) == 0);
        const auto samples = images.bytes(picture.data);
        std::array<uint8_t, 20> expected_pixels{};
        expected_pixels.fill(0xcc);
        apply(c, load_changes, load_pixels, expected_pixels);
        size_t allocations = 0;
        for (const auto& call : std::span(load_calls).subspan(c.first_call, c.call_count)) {
            if (call.called == load_calls_allocate) {
                const auto buffer = allocations++ ? samples : header;
                OA_CHECK(buffer.size() == static_cast<size_t>(call.arguments[0].offset));
            }
        }
        OA_CHECK(allocations == 2);
        OA_CHECK(
            samples.size() <= expected_pixels.size() &&
            std::equal(samples.begin(), samples.end(), expected_pixels.begin())
        );
    }
    // A header or pointer cut short must not read through the end of the file.
    for (uint32_t length : {11u, 19u, 59u, 107u, 111u, 139u, 143u, 167u}) {
        auto cut = load_cases[1];
        cut.entry_size = length;
        write_file(root, cut);
        oa::AssetStore assets(root);
        ImageBuffers images;
        OA_CHECK(!render_load_picture(images, assets, "unit.gaf", "water"));
        uint32_t height = 1, width = 1;
        render_picture_header_size(assets, "unit.gaf", "water", height, width);
        OA_CHECK(!height && !width);
    }
    for (bool oversized : {false, true}) {
        auto invalid = load_cases[0];
        if (oversized)
            invalid.archive_content[36] = 0x10001001;
        else
            invalid.archive_content[40] = 193;
        write_file(root, invalid);
        oa::AssetStore assets(root);
        ImageBuffers images;
        OA_CHECK(!render_load_picture(images, assets, "unit.gaf", "water"));
    }
    std::filesystem::remove(root / "unit.gaf");
    OA_CHECK(std::filesystem::remove(root));
}

/// Joins the two words of one scale argument.
double scale(uint32_t low, uint32_t high) {
    return std::bit_cast<double>((uint64_t{high} << 32) | low);
}

struct Drawing {
    PictureSurface target{};
    Picture leaf{};
    Picture blend{};
    std::array<uint8_t, 54> pixels{};
    std::array<uint8_t, 49152> samples{};
    uint8_t parts[8]{};
    std::array<uint8_t, 65536> alpha{};

    static uint8_t* resolve(void* context, PictureReference ref) {
        auto& d = *static_cast<Drawing*>(context);
        switch (ref) {
        case scaled_out:
            return d.pixels.data();
        case scaled_samples:
            return d.samples.data() + 16384;
        case scaled_parts:
            return d.parts;
        case scaled_leaf:
            return reinterpret_cast<uint8_t*>(&d.leaf);
        case scaled_table:
            return d.alpha.data();
        case scaled_blend:
            return reinterpret_cast<uint8_t*>(&d.blend);
        default:
            OA_CHECK(false);
            return nullptr;
        }
    }
};

void check_scaled() {
    for (const auto& c : scaled_cases) {
        Drawing d;
        CursorDisplay display{};
        display.alpha = static_cast<PictureReference>(c.display_alpha.buffer);
        d.alpha.fill(0x79);
        d.target.width = 7;
        d.target.height = 6;
        d.target.pitch = c.surface_pitch;
        d.target.pixels = static_cast<PictureReference>(c.surface_data.buffer);
        const auto& clip = c.surface_clip;
        d.target.clip = {clip[0], clip[1], clip[2], clip[3]};
        Picture picture{
            c.pic_width,
            c.pic_height,
            c.pic_ox,
            c.pic_oy,
            0,
            0,
            c.pic_children,
            0,
            0,
            static_cast<PictureReference>(c.pic_data.buffer),
            0
        };
        d.leaf = {4, 3, 0, 0, 2, 0, 0, 0, 0, static_cast<PictureReference>(c.leaf_data.buffer), 0};
        d.blend = {
            4, 3, 0, 0, 2, 0, 0, 3, 0, static_cast<PictureReference>(c.blend_data.buffer), 0
        };
        bytes::store_le32(d.parts, static_cast<uint32_t>(c.parts_first.buffer));
        bytes::store_le32(d.parts + 4, static_cast<uint32_t>(c.parts_second.buffer));
        std::copy_n(c.samples_values, 12, d.samples.data() + 16384);
        d.samples[0] = c.samples_left;
        d.samples[32768] = c.samples_right;
        d.pixels.fill(0xa5);
        auto expected = d.pixels;
        apply(c, scaled_changes, scaled_out, expected);
        render_blit_picture_or_children(
            d.target,
            picture,
            c.x,
            c.y,
            scale(c.sx_low, c.sx_high),
            scale(c.sy_low, c.sy_high),
            {&d, Drawing::resolve, nullptr},
            c.pic_children ? &display : nullptr
        );
        OA_CHECK(d.pixels == expected);
    }
}

/// Checks both the row commands and the untouched bytes after them.
void check_encoding(const auto& cases, const auto& changes, auto encode) {
    for (const auto& c : cases) {
        std::array<uint8_t, 80> out{};
        out.fill(0xcc);
        auto expected = out;
        apply(c, changes, 0, expected);
        drawing::RleEncoder encoder{};
        encode(c, encoder, c.output.buffer < 0 ? nullptr : out.data());
        OA_CHECK(out == expected);
    }
}

void check_rows() {
    check_encoding(
        literal_cases,
        literal_changes,
        [](const LiteralCase& c, drawing::RleEncoder& encoder, uint8_t* out) {
            bytes::store_le32(encoder.literal, c.prefix);
            encoder.literal[64] = c.suffix;
            encoder.emitted = c.emitted;
            auto* end = render_emit_gaf_literal(encoder, out, c.count);
            OA_CHECK(end == (c.result.buffer < 0 ? nullptr : out + c.result.offset));
            OA_CHECK(encoder.emitted == c.emitted_after);
        }
    );
    check_encoding(
        repeat_cases,
        repeat_changes,
        [](const RepeatCase& c, drawing::RleEncoder& encoder, uint8_t* out) {
            encoder.emitted = c.emitted;
            auto* end = render_emit_gaf_repeat_or_skip(encoder, out, c.count, c.colour, c.key);
            OA_CHECK(end == (c.result.buffer < 0 ? nullptr : out + c.result.offset));
            OA_CHECK(encoder.emitted == c.emitted_after);
        }
    );
    check_encoding(
        row_cases, row_changes, [](const RowCase& c, drawing::RleEncoder& encoder, uint8_t* out) {
            encoder.emitted = c.emitted;
            OA_CHECK(render_encode_gaf_row(encoder, out, c.rows_data, c.width, c.key) == c.result);
            OA_CHECK(encoder.emitted == (c.emitted_written ? c.emitted_after : c.emitted));
        }
    );
    check_encoding(
        lengths_cases,
        lengths_changes,
        [](const LengthsCase& c, drawing::RleEncoder& encoder, uint8_t* out) {
            Picture picture{};
            picture.width = c.pic_width;
            picture.height = c.pic_height;
            picture.key = c.pic_key;
            picture.data = static_cast<PictureReference>(c.pic_data.buffer);
            auto rows = std::to_array(c.rows_data);
            const PictureAccess access{
                rows.data(),
                [](void* p, PictureReference ref) {
                    OA_CHECK(ref == lengths_rows);
                    return static_cast<uint8_t*>(p);
                },
                nullptr
            };
            encoder.emitted = c.emitted;
            OA_CHECK(render_write_gaf_row_lengths(encoder, out, picture, access) == c.result);
            OA_CHECK(encoder.emitted == (c.emitted_written ? c.emitted_after : c.emitted));
        }
    );
}

// clang-format off
// Reference cases, generated: set pzvgyyvrhw, 11 cases. Do not edit by hand.
enum DepthKeyBuffer : int8_t { depth_key_picture, depth_key_colour, depth_key_depth };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DepthKeyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DepthKeyCase {
    const char* name{};
    DepthKeyRef picture_ref{};
    uint8_t threshold{};
    uint16_t picture_size[2]{};
    uint8_t picture_key{};
    DepthKeyRef picture_data{};
    DepthKeyRef picture_aux{};
    uint8_t colour_values[10]{};
    uint8_t depth_values[10]{};
    /// Index into depth_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr DepthKeyCase depth_key_cases[] = {
    {"0", {depth_key_picture, 0}, 0u, {5u, 2u}, 9u, {depth_key_colour, 0}, {depth_key_depth, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u}, {0u, 1u, 2u, 90u, 255u, 125u, 126u, 124u, 9u, 9u}, 0, 1},
    {"1", {depth_key_picture, 0}, 1u, {5u, 2u}, 9u, {depth_key_colour, 0}, {depth_key_depth, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u}, {0u, 1u, 2u, 90u, 255u, 125u, 126u, 124u, 9u, 9u}, 1, 2},
    {"2", {depth_key_picture, 0}, 2u, {5u, 2u}, 9u, {depth_key_colour, 0}, {depth_key_depth, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u}, {0u, 1u, 2u, 90u, 255u, 125u, 126u, 124u, 9u, 9u}, 3, 3},
    {"8", {depth_key_picture, 0}, 8u, {5u, 2u}, 9u, {depth_key_colour, 0}, {depth_key_depth, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u}, {0u, 1u, 2u, 90u, 255u, 125u, 126u, 124u, 9u, 9u}, 6, 3},
    {"9", {depth_key_picture, 0}, 9u, {5u, 2u}, 9u, {depth_key_colour, 0}, {depth_key_depth, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u}, {0u, 1u, 2u, 90u, 255u, 125u, 126u, 124u, 9u, 9u}, 9, 4},
    {"90", {depth_key_picture, 0}, 90u, {5u, 2u}, 9u, {depth_key_colour, 0}, {depth_key_depth, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u}, {0u, 1u, 2u, 90u, 255u, 125u, 126u, 124u, 9u, 9u}, 13, 5},
    {"124", {depth_key_picture, 0}, 124u, {5u, 2u}, 9u, {depth_key_colour, 0}, {depth_key_depth, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u}, {0u, 1u, 2u, 90u, 255u, 125u, 126u, 124u, 9u, 9u}, 18, 6},
    {"125", {depth_key_picture, 0}, 125u, {5u, 2u}, 9u, {depth_key_colour, 0}, {depth_key_depth, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u}, {0u, 1u, 2u, 90u, 255u, 125u, 126u, 124u, 9u, 9u}, 24, 7},
    {"126", {depth_key_picture, 0}, 126u, {5u, 2u}, 9u, {depth_key_colour, 0}, {depth_key_depth, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u}, {0u, 1u, 2u, 90u, 255u, 125u, 126u, 124u, 9u, 9u}, 31, 8},
    {"254", {depth_key_picture, 0}, 254u, {5u, 2u}, 9u, {depth_key_colour, 0}, {depth_key_depth, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u}, {0u, 1u, 2u, 90u, 255u, 125u, 126u, 124u, 9u, 9u}, 39, 8},
    {"255", {depth_key_picture, 0}, 255u, {5u, 2u}, 9u, {depth_key_colour, 0}, {depth_key_depth, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u}, {0u, 1u, 2u, 90u, 255u, 125u, 126u, 124u, 9u, 9u}, 47, 9},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DepthKeyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DepthKeyChange depth_key_changes[] = {
    {depth_key_colour, 0, 0x09},
    {depth_key_colour, 0, 0x09},
    {depth_key_colour, 1, 0x09},
    {depth_key_colour, 0, 0x09},
    {depth_key_colour, 1, 0x09},
    {depth_key_colour, 2, 0x09},
    {depth_key_colour, 0, 0x09},
    {depth_key_colour, 1, 0x09},
    {depth_key_colour, 2, 0x09},
    {depth_key_colour, 0, 0x09},
    {depth_key_colour, 1, 0x09},
    {depth_key_colour, 2, 0x09},
    {depth_key_colour, 8, 0x09},
    {depth_key_colour, 0, 0x09},
    {depth_key_colour, 1, 0x09},
    {depth_key_colour, 2, 0x09},
    {depth_key_colour, 3, 0x09},
    {depth_key_colour, 8, 0x09},
    {depth_key_colour, 0, 0x09},
    {depth_key_colour, 1, 0x09},
    {depth_key_colour, 2, 0x09},
    {depth_key_colour, 3, 0x09},
    {depth_key_colour, 7, 0x09},
    {depth_key_colour, 8, 0x09},
    {depth_key_colour, 0, 0x09},
    {depth_key_colour, 1, 0x09},
    {depth_key_colour, 2, 0x09},
    {depth_key_colour, 3, 0x09},
    {depth_key_colour, 5, 0x09},
    {depth_key_colour, 7, 0x09},
    {depth_key_colour, 8, 0x09},
    {depth_key_colour, 0, 0x09},
    {depth_key_colour, 1, 0x09},
    {depth_key_colour, 2, 0x09},
    {depth_key_colour, 3, 0x09},
    {depth_key_colour, 5, 0x09},
    {depth_key_colour, 6, 0x09},
    {depth_key_colour, 7, 0x09},
    {depth_key_colour, 8, 0x09},
    {depth_key_colour, 0, 0x09},
    {depth_key_colour, 1, 0x09},
    {depth_key_colour, 2, 0x09},
    {depth_key_colour, 3, 0x09},
    {depth_key_colour, 5, 0x09},
    {depth_key_colour, 6, 0x09},
    {depth_key_colour, 7, 0x09},
    {depth_key_colour, 8, 0x09},
    {depth_key_colour, 0, 0x09},
    {depth_key_colour, 1, 0x09},
    {depth_key_colour, 2, 0x09},
    {depth_key_colour, 3, 0x09},
    {depth_key_colour, 4, 0x09},
    {depth_key_colour, 5, 0x09},
    {depth_key_colour, 6, 0x09},
    {depth_key_colour, 7, 0x09},
    {depth_key_colour, 8, 0x09},
};
// End of reference cases pzvgyyvrhw.
// clang-format on

/// Compares every sample, including those above the depth limit.
void check_depth_key() {
    for (const auto& c : depth_key_cases) {
        auto planes = c;
        Picture image{c.picture_size[0], c.picture_size[1]};
        image.key = c.picture_key;
        image.data = depth_key_colour;
        image.aux = depth_key_depth;
        const PictureAccess access{&planes, [](void* owner, PictureReference slot) {
                                       auto& input = *static_cast<DepthKeyCase*>(owner);
                                       return slot == depth_key_colour ? input.colour_values
                                                                       : input.depth_values;
                                   }};
        auto expected = std::to_array(c.colour_values);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = depth_key_changes[c.first_change + i];
            OA_CHECK(change.buffer == depth_key_colour);
            expected.at(change.offset) = change.value;
        }
        render_write_picture_key(image, c.threshold, access);
        OA_CHECK(std::to_array(planes.colour_values) == expected);
        OA_CHECK(std::to_array(planes.depth_values) == std::to_array(c.depth_values));
    }
}

// clang-format off
// Reference cases, generated: set mpsythggzr, 3 cases. Do not edit by hand.
enum PairedPlanesBuffer : int8_t { paired_planes_label, paired_planes_block };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PairedPlanesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PairedPlanesCase {
    PairedPlanesRef label_arg{};
    int32_t width{};
    int32_t height{};
    PairedPlanesRef result{};
    /// Index into paired_planes_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into paired_planes_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PairedPlanesCase paired_planes_cases[] = {
    {{paired_planes_label, 0}, 5, 3, {paired_planes_block, 0}, 0, 23, 0, 1},
    {{paired_planes_label, 0}, 0, 7, {paired_planes_block, 0}, 23, 23, 1, 1},
    {{paired_planes_label, 0}, 257, 2, {paired_planes_block, 0}, 46, 23, 2, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PairedPlanesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PairedPlanesChange paired_planes_changes[] = {
    {paired_planes_block, 0, 0x05},
    {paired_planes_block, 1, 0x00},
    {paired_planes_block, 2, 0x03},
    {paired_planes_block, 3, 0x00},
    {paired_planes_block, 4, 0x00},
    {paired_planes_block, 5, 0x00},
    {paired_planes_block, 6, 0x00},
    {paired_planes_block, 7, 0x00},
    {paired_planes_block, 9, 0x00},
    {paired_planes_block, 10, 0x00},
    {paired_planes_block, 11, 0x00},
    {paired_planes_block, 12, 0x00},
    {paired_planes_block, 13, 0x00},
    {paired_planes_block, 14, 0x00},
    {paired_planes_block, 15, 0x00},
    {paired_planes_block, 16, 0x18},
    {paired_planes_block, 17, 0x11},
    {paired_planes_block, 18, 0x00},
    {paired_planes_block, 19, 0x38},
    {paired_planes_block, 20, 0x27},
    {paired_planes_block, 21, 0x11},
    {paired_planes_block, 22, 0x00},
    {paired_planes_block, 23, 0x38},
    {paired_planes_block, 0, 0x00},
    {paired_planes_block, 1, 0x00},
    {paired_planes_block, 2, 0x07},
    {paired_planes_block, 3, 0x00},
    {paired_planes_block, 4, 0x00},
    {paired_planes_block, 5, 0x00},
    {paired_planes_block, 6, 0x00},
    {paired_planes_block, 7, 0x00},
    {paired_planes_block, 9, 0x00},
    {paired_planes_block, 10, 0x00},
    {paired_planes_block, 11, 0x00},
    {paired_planes_block, 12, 0x00},
    {paired_planes_block, 13, 0x00},
    {paired_planes_block, 14, 0x00},
    {paired_planes_block, 15, 0x00},
    {paired_planes_block, 16, 0x18},
    {paired_planes_block, 17, 0x11},
    {paired_planes_block, 18, 0x00},
    {paired_planes_block, 19, 0x38},
    {paired_planes_block, 20, 0x18},
    {paired_planes_block, 21, 0x11},
    {paired_planes_block, 22, 0x00},
    {paired_planes_block, 23, 0x38},
    {paired_planes_block, 0, 0x01},
    {paired_planes_block, 1, 0x01},
    {paired_planes_block, 2, 0x02},
    {paired_planes_block, 3, 0x00},
    {paired_planes_block, 4, 0x00},
    {paired_planes_block, 5, 0x00},
    {paired_planes_block, 6, 0x00},
    {paired_planes_block, 7, 0x00},
    {paired_planes_block, 9, 0x00},
    {paired_planes_block, 10, 0x00},
    {paired_planes_block, 11, 0x00},
    {paired_planes_block, 12, 0x00},
    {paired_planes_block, 13, 0x00},
    {paired_planes_block, 14, 0x00},
    {paired_planes_block, 15, 0x00},
    {paired_planes_block, 16, 0x18},
    {paired_planes_block, 17, 0x11},
    {paired_planes_block, 18, 0x00},
    {paired_planes_block, 19, 0x38},
    {paired_planes_block, 20, 0x1a},
    {paired_planes_block, 21, 0x13},
    {paired_planes_block, 22, 0x00},
    {paired_planes_block, 23, 0x38},
};
enum PairedPlanesCalled : uint8_t { paired_planes_calls_allocate };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PairedPlanesCall {
    PairedPlanesCalled called{};
    uint8_t argument_count{};
    PairedPlanesRef arguments[2]{};
    PairedPlanesRef result{};
};
inline constexpr PairedPlanesCall paired_planes_calls[] = {
    {paired_planes_calls_allocate, 2, {{paired_planes_label, 0}, {-1, 54}}, {paired_planes_block, 0}},
    {paired_planes_calls_allocate, 2, {{paired_planes_label, 0}, {-1, 24}}, {paired_planes_block, 0}},
    {paired_planes_calls_allocate, 2, {{paired_planes_label, 0}, {-1, 1052}}, {paired_planes_block, 0}},
};
// End of reference cases mpsythggzr.

// Reference cases, generated: set wkysxrgkxr, 5 cases. Do not edit by hand.
enum PlaneFillBuffer : int8_t { plane_fill_image, plane_fill_samples, plane_fill_depth };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlaneFillRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PlaneFillCase {
    const char* name{};
    PlaneFillRef picture{};
    uint8_t colour{};
    uint16_t image_size[2]{};
    int16_t image_origin[2]{};
    uint8_t image_key{};
    uint8_t image_encoding{};
    PlaneFillRef image_data{};
    PlaneFillRef image_aux{};
    uint8_t samples_values[10]{};
    uint8_t depth_values[10]{};
    /// Index into plane_fill_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr PlaneFillCase plane_fill_cases[] = {
    {"one plane", {plane_fill_image, 0}, 209u, {2u, 3u}, {1, -3}, 9u, 0u, {plane_fill_samples, 0}, {-1, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, 0, 6},
    {"both planes", {plane_fill_image, 0}, 55u, {3u, 3u}, {1, -3}, 9u, 0u, {plane_fill_samples, 0}, {plane_fill_depth, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, 6, 18},
    {"encoded", {plane_fill_image, 0}, 19u, {4u, 2u}, {1, -3}, 9u, 1u, {plane_fill_samples, 0}, {plane_fill_depth, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, 24, 0},
    {"alternating runs", {plane_fill_image, 0}, 7u, {2u, 2u}, {1, -3}, 9u, 2u, {plane_fill_samples, 0}, {-1, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, 24, 0},
    {"no rows", {plane_fill_image, 0}, 63u, {4u, 0u}, {1, -3}, 9u, 0u, {plane_fill_samples, 0}, {plane_fill_depth, 0}, {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, 24, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PlaneFillChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PlaneFillChange plane_fill_changes[] = {
    {plane_fill_samples, 0, 0xd1},
    {plane_fill_samples, 1, 0xd1},
    {plane_fill_samples, 2, 0xd1},
    {plane_fill_samples, 3, 0xd1},
    {plane_fill_samples, 4, 0xd1},
    {plane_fill_samples, 5, 0xd1},
    {plane_fill_samples, 0, 0x37},
    {plane_fill_samples, 1, 0x37},
    {plane_fill_samples, 2, 0x37},
    {plane_fill_samples, 3, 0x37},
    {plane_fill_samples, 4, 0x37},
    {plane_fill_samples, 5, 0x37},
    {plane_fill_samples, 6, 0x37},
    {plane_fill_samples, 7, 0x37},
    {plane_fill_samples, 8, 0x37},
    {plane_fill_depth, 0, 0x00},
    {plane_fill_depth, 1, 0x00},
    {plane_fill_depth, 2, 0x00},
    {plane_fill_depth, 3, 0x00},
    {plane_fill_depth, 4, 0x00},
    {plane_fill_depth, 5, 0x00},
    {plane_fill_depth, 6, 0x00},
    {plane_fill_depth, 7, 0x00},
    {plane_fill_depth, 8, 0x00},
};
// End of reference cases wkysxrgkxr.

// Reference cases, generated: set tgzxxwshjr, 10 cases. Do not edit by hand.
enum KeyStampBuffer : int8_t { key_stamp_source, key_stamp_dest, key_stamp_samples, key_stamp_out };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct KeyStampRef {
    int8_t buffer{};
    int64_t offset{};
};
struct KeyStampCase {
    const char* name{};
    KeyStampRef mask{};
    KeyStampRef target{};
    int32_t x{};
    int32_t y{};
    uint16_t source_size[2]{};
    int16_t source_origin[2]{};
    uint8_t source_key{};
    uint8_t source_encoding{};
    KeyStampRef source_data{};
    KeyStampRef source_aux{};
    uint16_t dest_size[2]{};
    int16_t dest_origin[2]{};
    uint8_t dest_key{};
    uint8_t dest_encoding{};
    KeyStampRef dest_data{};
    KeyStampRef dest_aux{};
    uint8_t samples_values[15]{};
    uint8_t out_values[16]{};
    /// Index into key_stamp_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr KeyStampCase key_stamp_cases[] = {
    {"left", {key_stamp_source, 0}, {key_stamp_dest, 0}, 4, -3, {5u, 3u}, {-2, 2}, 9u, 0u, {key_stamp_samples, 0}, {-1, 0}, {4u, 3u}, {1, -1}, 177u, 0u, {key_stamp_out, 0}, {-1, 0}, {9u, 5u, 9u, 7u, 6u, 1u, 9u, 2u, 3u, 9u, 4u, 5u, 9u, 8u, 9u}, {20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u}, 0, 7},
    {"right across rows", {key_stamp_source, 0}, {key_stamp_dest, 0}, 2, -3, {5u, 3u}, {-2, 2}, 9u, 0u, {key_stamp_samples, 0}, {-1, 0}, {4u, 3u}, {1, -1}, 177u, 0u, {key_stamp_out, 0}, {-1, 0}, {9u, 5u, 9u, 7u, 6u, 1u, 9u, 2u, 3u, 9u, 4u, 5u, 9u, 8u, 9u}, {20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u}, 7, 8},
    {"top", {key_stamp_source, 0}, {key_stamp_dest, 0}, 3, -2, {5u, 3u}, {-2, 2}, 9u, 0u, {key_stamp_samples, 0}, {-1, 0}, {4u, 3u}, {1, -1}, 177u, 0u, {key_stamp_out, 0}, {-1, 0}, {9u, 5u, 9u, 7u, 6u, 1u, 9u, 2u, 3u, 9u, 4u, 5u, 9u, 8u, 9u}, {20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u}, 15, 6},
    {"bottom", {key_stamp_source, 0}, {key_stamp_dest, 0}, 3, -4, {5u, 3u}, {-2, 2}, 9u, 0u, {key_stamp_samples, 0}, {-1, 0}, {4u, 3u}, {1, -1}, 177u, 0u, {key_stamp_out, 0}, {-1, 0}, {9u, 5u, 9u, 7u, 6u, 1u, 9u, 2u, 3u, 9u, 4u, 5u, 9u, 8u, 9u}, {20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u}, 21, 5},
    {"past top", {key_stamp_source, 0}, {key_stamp_dest, 0}, 3, 0, {5u, 3u}, {-2, 2}, 9u, 0u, {key_stamp_samples, 0}, {-1, 0}, {4u, 3u}, {1, -1}, 177u, 0u, {key_stamp_out, 0}, {-1, 0}, {9u, 5u, 9u, 7u, 6u, 1u, 9u, 2u, 3u, 9u, 4u, 5u, 9u, 8u, 9u}, {20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u}, 26, 0},
    {"past bottom", {key_stamp_source, 0}, {key_stamp_dest, 0}, 3, -6, {5u, 3u}, {-2, 2}, 9u, 0u, {key_stamp_samples, 0}, {-1, 0}, {4u, 3u}, {1, -1}, 177u, 0u, {key_stamp_out, 0}, {-1, 0}, {9u, 5u, 9u, 7u, 6u, 1u, 9u, 2u, 3u, 9u, 4u, 5u, 9u, 8u, 9u}, {20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u}, 26, 0},
    {"past left", {key_stamp_source, 0}, {key_stamp_dest, 0}, 8, -3, {5u, 3u}, {-2, 2}, 9u, 0u, {key_stamp_samples, 0}, {-1, 0}, {4u, 3u}, {1, -1}, 177u, 0u, {key_stamp_out, 0}, {-1, 0}, {9u, 5u, 9u, 7u, 6u, 1u, 9u, 2u, 3u, 9u, 4u, 5u, 9u, 8u, 9u}, {20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u}, 26, 0},
    {"source narrower", {key_stamp_source, 0}, {key_stamp_dest, 0}, 6, -3, {5u, 3u}, {-2, 2}, 9u, 0u, {key_stamp_samples, 0}, {-1, 0}, {4u, 3u}, {1, -1}, 177u, 0u, {key_stamp_out, 0}, {-1, 0}, {9u, 5u, 9u, 7u, 6u, 1u, 9u, 2u, 3u, 9u, 4u, 5u, 9u, 8u, 9u}, {20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u}, 26, 4},
    {"next row", {key_stamp_source, 0}, {key_stamp_dest, 0}, -1, -4, {5u, 3u}, {-2, 2}, 9u, 0u, {key_stamp_samples, 0}, {-1, 0}, {4u, 3u}, {1, -1}, 177u, 0u, {key_stamp_out, 0}, {-1, 0}, {9u, 5u, 9u, 7u, 6u, 1u, 9u, 2u, 3u, 9u, 4u, 5u, 9u, 8u, 9u}, {20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u}, 30, 5},
    {"wrapped row", {key_stamp_source, 0}, {key_stamp_dest, 0}, 3, 2147483647, {5u, 3u}, {-2, 2}, 9u, 0u, {key_stamp_samples, 0}, {-1, 0}, {4u, 3u}, {1, -1}, 177u, 0u, {key_stamp_out, 0}, {-1, 0}, {9u, 5u, 9u, 7u, 6u, 1u, 9u, 2u, 3u, 9u, 4u, 5u, 9u, 8u, 9u}, {20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u}, 35, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct KeyStampChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr KeyStampChange key_stamp_changes[] = {
    {key_stamp_out, 0, 0xb1},
    {key_stamp_out, 2, 0xb1},
    {key_stamp_out, 3, 0xb1},
    {key_stamp_out, 5, 0xb1},
    {key_stamp_out, 6, 0xb1},
    {key_stamp_out, 8, 0xb1},
    {key_stamp_out, 10, 0xb1},
    {key_stamp_out, 2, 0xb1},
    {key_stamp_out, 4, 0xb1},
    {key_stamp_out, 5, 0xb1},
    {key_stamp_out, 7, 0xb1},
    {key_stamp_out, 8, 0xb1},
    {key_stamp_out, 9, 0xb1},
    {key_stamp_out, 10, 0xb1},
    {key_stamp_out, 12, 0xb1},
    {key_stamp_out, 0, 0xb1},
    {key_stamp_out, 2, 0xb1},
    {key_stamp_out, 3, 0xb1},
    {key_stamp_out, 4, 0xb1},
    {key_stamp_out, 5, 0xb1},
    {key_stamp_out, 7, 0xb1},
    {key_stamp_out, 5, 0xb1},
    {key_stamp_out, 7, 0xb1},
    {key_stamp_out, 8, 0xb1},
    {key_stamp_out, 10, 0xb1},
    {key_stamp_out, 11, 0xb1},
    {key_stamp_out, 0, 0xb1},
    {key_stamp_out, 1, 0xb1},
    {key_stamp_out, 4, 0xb1},
    {key_stamp_out, 8, 0xb1},
    {key_stamp_out, 9, 0xb1},
    {key_stamp_out, 11, 0xb1},
    {key_stamp_out, 12, 0xb1},
    {key_stamp_out, 14, 0xb1},
    {key_stamp_out, 15, 0xb1},
};
// End of reference cases tgzxxwshjr.
// clang-format on

/// Check the named allocation and both plane addresses, including a zero-area pair.
void check_paired_planes() {
    for (const auto& c : paired_planes_cases) {
        const auto& call = paired_planes_calls[c.first_call];
        OA_CHECK(c.call_count == 1 && call.called == paired_planes_calls_allocate);
        OA_CHECK(call.argument_count == 2 && call.arguments[0].buffer == c.label_arg.buffer);
        OA_CHECK(call.arguments[0].offset == c.label_arg.offset && call.arguments[1].buffer == -1);
        OA_CHECK(call.result.buffer == paired_planes_block && call.result.offset == 0);
        OA_CHECK(c.result.buffer == call.result.buffer && c.result.offset == call.result.offset);

        struct Storage {
            char label[8]{};
            std::array<uint8_t, 4120> block{};
            std::size_t requested{};
            int calls{};
        } storage;

        storage.block.fill(0x7d);
        auto expected = storage.block;
        apply(c, paired_planes_changes, paired_planes_block, expected);
        // The recorded block is page aligned. Map byte offsets to sparse handles.
        Picture header{};
        std::memcpy(static_cast<void*>(&header), expected.data(), sizeof header);
        const auto base = header.data & ~255u;
        header.data = (header.data - base) * 3;
        header.aux = (header.aux - base) * 3;
        std::memcpy(expected.data(), &header, sizeof header);
        PictureAccess access{&storage, nullptr, [](void* context, const void* address) {
                                 auto& owner = *static_cast<Storage*>(context);
                                 const auto offset =
                                     static_cast<const uint8_t*>(address) - owner.block.data();
                                 return static_cast<PictureReference>(offset * 3);
                             }};
        const auto allocate = [](void* context, const char* name, std::size_t count) -> void* {
            auto& owner = *static_cast<Storage*>(context);
            OA_CHECK(name == owner.label);
            ++owner.calls;
            owner.requested = count;
            return count <= owner.block.size() ? owner.block.data() : nullptr;
        };
        const auto* picture = render_alloc_two_plane_picture(
            storage.label, c.width, c.height, access, allocate, &storage
        );
        OA_CHECK(storage.calls == 1);
        OA_CHECK(storage.requested == static_cast<std::size_t>(call.arguments[1].offset));
        OA_CHECK(static_cast<const void*>(picture) == storage.block.data());
        OA_CHECK(storage.block == expected);
    }

    // A refused allocation must not try to name either plane.
    const PictureAccess access{nullptr, nullptr, [](void*, const void*) -> PictureReference {
                                   OA_CHECK(false);
                                   return 0;
                               }};
    const auto refuse = [](void*, const char*, std::size_t) -> void* { return nullptr; };
    OA_CHECK(!render_alloc_two_plane_picture("mask", 5, 3, access, refuse, nullptr));
}

/// Compare both full buffers, including untouched bytes beyond each plane.
void check_plane_fill() {
    for (const auto& c : plane_fill_cases) {
        auto planes = c;
        const PictureAccess access{
            &planes, [](void* context, PictureReference ref) {
                auto& input = *static_cast<PlaneFillCase*>(context);
                OA_CHECK(ref == plane_fill_samples || ref == plane_fill_depth);
                return ref == plane_fill_samples ? input.samples_values : input.depth_values;
            }
        };
        Picture image{
            c.image_size[0],
            c.image_size[1],
            c.image_origin[0],
            c.image_origin[1],
            c.image_key,
            c.image_encoding
        };
        image.data = static_cast<PictureReference>(c.image_data.buffer);
        if (c.image_aux.buffer >= 0)
            image.aux = static_cast<PictureReference>(c.image_aux.buffer);
        auto samples = std::to_array(c.samples_values);
        auto depth = std::to_array(c.depth_values);
        apply(c, plane_fill_changes, plane_fill_samples, samples);
        apply(c, plane_fill_changes, plane_fill_depth, depth);
        render_fill_picture_plane(image, c.colour, access);
        OA_CHECK(std::to_array(planes.samples_values) == samples);
        OA_CHECK(std::to_array(planes.depth_values) == depth);
    }
}

/// Check the mask and the whole destination, including the extra row for overhang.
void check_key_stamp() {
    for (const auto& c : key_stamp_cases) {
        auto planes = c;
        const PictureAccess access{&planes, [](void* context, PictureReference ref) {
                                       auto& input = *static_cast<KeyStampCase*>(context);
                                       OA_CHECK(ref == key_stamp_samples || ref == key_stamp_out);
                                       return ref == key_stamp_samples ? input.samples_values
                                                                       : input.out_values;
                                   }};
        Picture source{
            c.source_size[0],
            c.source_size[1],
            c.source_origin[0],
            c.source_origin[1],
            c.source_key,
            c.source_encoding
        };
        Picture dest{
            c.dest_size[0],
            c.dest_size[1],
            c.dest_origin[0],
            c.dest_origin[1],
            c.dest_key,
            c.dest_encoding
        };
        source.data = static_cast<PictureReference>(c.source_data.buffer);
        dest.data = static_cast<PictureReference>(c.dest_data.buffer);
        auto expected = std::to_array(c.out_values);
        apply(c, key_stamp_changes, key_stamp_out, expected);
        render_blit_nonkey_pixels(source, dest, c.x, c.y, access);
        OA_CHECK(std::to_array(planes.out_values) == expected);
        OA_CHECK(std::to_array(planes.samples_values) == std::to_array(c.samples_values));
    }
}
} // namespace

void check_render_core_21() {
    check_paired_planes();
    check_plane_fill();
    check_key_stamp();
    check_depth_key();
    check_animation();
    check_palettes();
    check_files();
    check_scaled();
    check_rows();
}
