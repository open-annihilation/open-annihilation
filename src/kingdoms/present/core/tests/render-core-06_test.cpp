// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <cstring>
#include <sstream>
#include <string>

namespace {

using namespace oa::kingdoms::present::core;
using oa::kingdoms::platform::ClockReading;

// Reference cases, generated: set rqwjhjsrpg, 4 cases. Do not edit by hand.
enum ClearFramesBuffer : int8_t { clear_frames_file, clear_frames_frames, clear_frames_pixels };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearFramesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClearFramesCase {
    ClearFramesRef arg_file{};
    uint32_t file_index{};
    ClearFramesRef file_begin{};
    ClearFramesRef file_end{};
    ClearFramesRef file_limit{};
    uint32_t file_stamp{};
    ClearFramesRef frames_one{};
    ClearFramesRef frames_two{};
    ClearFramesRef frames_three{};
    uint32_t frames_short{};
    uint32_t frames_long_delay{};
    /// Index into clear_frames_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into clear_frames_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ClearFramesCase clear_frames_cases[] = {
    {{clear_frames_file, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0,
     0,
     0,
     0},
    {{clear_frames_file, 0},
     0u,
     {clear_frames_frames, 0},
     {clear_frames_frames, 0},
     {clear_frames_frames, 48},
     77u,
     {clear_frames_pixels, 0},
     {clear_frames_pixels, 8},
     {clear_frames_pixels, 16},
     3u,
     4u,
     0,
     0,
     0,
     0},
    {{clear_frames_file, 0},
     1u,
     {clear_frames_frames, 0},
     {clear_frames_frames, 32},
     {clear_frames_frames, 48},
     77u,
     {clear_frames_pixels, 0},
     {clear_frames_pixels, 8},
     {clear_frames_pixels, 16},
     3u,
     4u,
     0,
     2,
     0,
     2},
    {{clear_frames_file, 0},
     2u,
     {clear_frames_frames, 0},
     {clear_frames_frames, 48},
     {clear_frames_frames, 48},
     77u,
     {clear_frames_pixels, 0},
     {clear_frames_pixels, 8},
     {clear_frames_pixels, 16},
     3u,
     4u,
     2,
     2,
     2,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearFramesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClearFramesChange clear_frames_changes[] = {
    {clear_frames_file, 4, 0x00},
    {clear_frames_file, 16, 0x00},
    {clear_frames_file, 4, 0x00},
    {clear_frames_file, 16, 0x00},
};

enum ClearFramesCalled : uint8_t { clear_frames_calls_free_block };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ClearFramesCall {
    ClearFramesCalled called{};
    uint8_t argument_count{};
    ClearFramesRef arguments[1]{};
    ClearFramesRef result{};
};

inline constexpr ClearFramesCall clear_frames_calls[] = {
    {clear_frames_calls_free_block, 1, {{clear_frames_pixels, 0}}, {-1, 0}},
    {clear_frames_calls_free_block, 1, {{clear_frames_pixels, 8}}, {-1, 0}},
    {clear_frames_calls_free_block, 1, {{clear_frames_pixels, 0}}, {-1, 0}},
    {clear_frames_calls_free_block, 1, {{clear_frames_pixels, 8}}, {-1, 0}},
    {clear_frames_calls_free_block, 1, {{clear_frames_pixels, 16}}, {-1, 0}},
};

// End of reference cases rqwjhjsrpg.
// Reference cases, generated: set ykpzrjyvmn, 1 case. Do not edit by hand.
enum ConstructBuffer : int8_t { construct_file };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ConstructRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ConstructCase {
    ConstructRef arg_file{};
    ConstructRef result{};
    /// Index into construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ConstructCase construct_cases[] = {
    {{construct_file, 0}, {construct_file, 0}, 0, 78},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ConstructChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ConstructChange construct_changes[] = {
    {construct_file, 0, 0x10},     {construct_file, 1, 0x78},     {construct_file, 2, 0xf9},
    {construct_file, 3, 0x00},     {construct_file, 4, 0x00},     {construct_file, 5, 0x00},
    {construct_file, 6, 0x00},     {construct_file, 7, 0x00},     {construct_file, 8, 0x00},
    {construct_file, 12, 0x00},    {construct_file, 13, 0x00},    {construct_file, 14, 0x00},
    {construct_file, 15, 0x00},    {construct_file, 16, 0x00},    {construct_file, 17, 0x00},
    {construct_file, 18, 0x00},    {construct_file, 19, 0x00},    {construct_file, 20, 0x00},
    {construct_file, 21, 0x00},    {construct_file, 22, 0x00},    {construct_file, 23, 0x00},
    {construct_file, 24, 0x00},    {construct_file, 25, 0x01},    {construct_file, 26, 0x00},
    {construct_file, 27, 0x00},    {construct_file, 28, 0x00},    {construct_file, 29, 0x00},
    {construct_file, 30, 0x00},    {construct_file, 31, 0x00},    {construct_file, 32, 0x00},
    {construct_file, 33, 0x00},    {construct_file, 34, 0x00},    {construct_file, 35, 0x00},
    {construct_file, 36, 0x00},    {construct_file, 37, 0x00},    {construct_file, 38, 0x00},
    {construct_file, 39, 0x00},    {construct_file, 40, 0x00},    {construct_file, 41, 0x00},
    {construct_file, 42, 0x00},    {construct_file, 43, 0x00},    {construct_file, 44, 0x00},
    {construct_file, 45, 0x00},    {construct_file, 46, 0x00},    {construct_file, 47, 0x00},
    {construct_file, 48, 0x00},    {construct_file, 49, 0x00},    {construct_file, 50, 0x00},
    {construct_file, 51, 0x00},    {construct_file, 52, 0x00},    {construct_file, 53, 0x00},
    {construct_file, 54, 0x00},    {construct_file, 55, 0x00},    {construct_file, 56, 0x00},
    {construct_file, 57, 0x00},    {construct_file, 58, 0x00},    {construct_file, 59, 0x00},
    {construct_file, 60, 0x00},    {construct_file, 65881, 0x00}, {construct_file, 65882, 0x00},
    {construct_file, 65883, 0x00}, {construct_file, 65884, 0x00}, {construct_file, 65885, 0x00},
    {construct_file, 65886, 0x00}, {construct_file, 65887, 0x00}, {construct_file, 65888, 0x00},
    {construct_file, 65889, 0x00}, {construct_file, 65890, 0x00}, {construct_file, 65891, 0x00},
    {construct_file, 65892, 0x00}, {construct_file, 65893, 0x00}, {construct_file, 65894, 0x00},
    {construct_file, 65895, 0x00}, {construct_file, 65896, 0x00}, {construct_file, 65897, 0x00},
    {construct_file, 65898, 0x00}, {construct_file, 65899, 0x00}, {construct_file, 65900, 0x00},
};

// End of reference cases ykpzrjyvmn.
// Reference cases, generated: set kvxyytyknw, 4 cases. Do not edit by hand.
enum DestroyBuffer : int8_t { destroy_file, destroy_frames, destroy_pixels };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DestroyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DestroyCase {
    DestroyRef arg_file{};
    uint32_t file_index{};
    DestroyRef file_begin{};
    DestroyRef file_end{};
    DestroyRef file_limit{};
    uint32_t file_stamp{};
    DestroyRef frames_one{};
    DestroyRef frames_two{};
    DestroyRef frames_three{};
    uint32_t frames_short{};
    uint32_t frames_long_delay{};
    /// Index into destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DestroyCase destroy_cases[] = {
    {{destroy_file, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0,
     3,
     0,
     1},
    {{destroy_file, 0},
     0u,
     {destroy_frames, 0},
     {destroy_frames, 0},
     {destroy_frames, 48},
     77u,
     {destroy_pixels, 0},
     {destroy_pixels, 8},
     {destroy_pixels, 16},
     3u,
     4u,
     3,
     13,
     1,
     1},
    {{destroy_file, 0},
     1u,
     {destroy_frames, 0},
     {destroy_frames, 32},
     {destroy_frames, 48},
     77u,
     {destroy_pixels, 0},
     {destroy_pixels, 8},
     {destroy_pixels, 16},
     3u,
     4u,
     16,
     15,
     2,
     3},
    {{destroy_file, 0},
     2u,
     {destroy_frames, 0},
     {destroy_frames, 48},
     {destroy_frames, 48},
     77u,
     {destroy_pixels, 0},
     {destroy_pixels, 8},
     {destroy_pixels, 16},
     3u,
     4u,
     31,
     15,
     5,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DestroyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DestroyChange destroy_changes[] = {
    {destroy_file, 0, 0x10},  {destroy_file, 1, 0x26},  {destroy_file, 2, 0xd5},
    {destroy_file, 0, 0x10},  {destroy_file, 1, 0x26},  {destroy_file, 2, 0xd5},
    {destroy_file, 13, 0x00}, {destroy_file, 14, 0x00}, {destroy_file, 15, 0x00},
    {destroy_file, 17, 0x00}, {destroy_file, 18, 0x00}, {destroy_file, 19, 0x00},
    {destroy_file, 20, 0x00}, {destroy_file, 21, 0x00}, {destroy_file, 22, 0x00},
    {destroy_file, 23, 0x00}, {destroy_file, 0, 0x10},  {destroy_file, 1, 0x26},
    {destroy_file, 2, 0xd5},  {destroy_file, 4, 0x00},  {destroy_file, 13, 0x00},
    {destroy_file, 14, 0x00}, {destroy_file, 15, 0x00}, {destroy_file, 16, 0x00},
    {destroy_file, 17, 0x00}, {destroy_file, 18, 0x00}, {destroy_file, 19, 0x00},
    {destroy_file, 20, 0x00}, {destroy_file, 21, 0x00}, {destroy_file, 22, 0x00},
    {destroy_file, 23, 0x00}, {destroy_file, 0, 0x10},  {destroy_file, 1, 0x26},
    {destroy_file, 2, 0xd5},  {destroy_file, 4, 0x00},  {destroy_file, 13, 0x00},
    {destroy_file, 14, 0x00}, {destroy_file, 15, 0x00}, {destroy_file, 16, 0x00},
    {destroy_file, 17, 0x00}, {destroy_file, 18, 0x00}, {destroy_file, 19, 0x00},
    {destroy_file, 20, 0x00}, {destroy_file, 21, 0x00}, {destroy_file, 22, 0x00},
    {destroy_file, 23, 0x00},
};

enum DestroyCalled : uint8_t { destroy_calls_free_block };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DestroyCall {
    DestroyCalled called{};
    uint8_t argument_count{};
    DestroyRef arguments[1]{};
    DestroyRef result{};
};

inline constexpr DestroyCall destroy_calls[] = {
    {destroy_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {destroy_calls_free_block, 1, {{destroy_frames, 0}}, {-1, 0}},
    {destroy_calls_free_block, 1, {{destroy_pixels, 0}}, {-1, 0}},
    {destroy_calls_free_block, 1, {{destroy_pixels, 8}}, {-1, 0}},
    {destroy_calls_free_block, 1, {{destroy_frames, 0}}, {-1, 0}},
    {destroy_calls_free_block, 1, {{destroy_pixels, 0}}, {-1, 0}},
    {destroy_calls_free_block, 1, {{destroy_pixels, 8}}, {-1, 0}},
    {destroy_calls_free_block, 1, {{destroy_pixels, 16}}, {-1, 0}},
    {destroy_calls_free_block, 1, {{destroy_frames, 0}}, {-1, 0}},
};

// End of reference cases kvxyytyknw.
// Reference cases, generated: set vgnvvhshxj, 6 cases. Do not edit by hand.
enum ReleasePathBuffer : int8_t { release_path_path };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleasePathRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleasePathCase {
    uint32_t object_id{};
    uint32_t allocator{};
    ReleasePathRef characters{};
    uint32_t length{};
    uint32_t capacity{};
    uint8_t path_owners{};
    uint8_t result{};
    /// Index into release_path_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_path_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleasePathCase release_path_cases[] = {
    {0u, 0u, {release_path_path, 1}, 2u, 31u, 0u, 0u, 0, 0, 0, 1},
    {0u, 0u, {release_path_path, 1}, 2u, 31u, 1u, 0u, 0, 1, 1, 0},
    {0u, 0u, {release_path_path, 1}, 2u, 31u, 2u, 0u, 1, 1, 1, 0},
    {0u, 0u, {release_path_path, 1}, 2u, 31u, 254u, 0u, 2, 1, 1, 0},
    {0u, 0u, {release_path_path, 1}, 2u, 31u, 255u, 0u, 3, 0, 1, 1},
    {0u, 0u, {-1, 0}, 2u, 31u, 0u, 0u, 3, 0, 2, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleasePathChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReleasePathChange release_path_changes[] = {
    {release_path_path, 0, 0x00},
    {release_path_path, 0, 0x01},
    {release_path_path, 0, 0xfd},
};

enum ReleasePathCalled : uint8_t { release_path_calls_free_block };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleasePathCall {
    ReleasePathCalled called{};
    uint8_t argument_count{};
    ReleasePathRef arguments[1]{};
    ReleasePathRef result{};
};

inline constexpr ReleasePathCall release_path_calls[] = {
    {release_path_calls_free_block, 1, {{release_path_path, 0}}, {-1, 0}},
    {release_path_calls_free_block, 1, {{release_path_path, 0}}, {-1, 0}},
};

// End of reference cases vgnvvhshxj.
// Reference cases, generated: set jmnyrtjtrm, 10 cases. Do not edit by hand.
enum StepBuffer : int8_t { step_file, step_frames, step_pixels };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StepRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StepCase {
    StepRef arg_file{};
    uint32_t file_index{};
    StepRef file_begin{};
    StepRef file_end{};
    StepRef file_limit{};
    uint32_t file_stamp{};
    StepRef frames_one{};
    StepRef frames_two{};
    StepRef frames_three{};
    uint32_t frames_short{};
    uint32_t frames_long_delay{};
    uint8_t result{};
    /// Index into step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into step_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StepCase step_cases[] = {
    {{step_file, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     0,
     0,
     0,
     0},
    {{step_file, 0},
     0u,
     {step_frames, 0},
     {step_frames, 0},
     {step_frames, 48},
     77u,
     {step_pixels, 0},
     {step_pixels, 8},
     {step_pixels, 16},
     3u,
     4u,
     0u,
     0,
     0,
     0,
     0},
    {{step_file, 0},
     0u,
     {step_frames, 0},
     {step_frames, 16},
     {step_frames, 48},
     77u,
     {step_pixels, 0},
     {step_pixels, 8},
     {step_pixels, 16},
     3u,
     4u,
     0u,
     0,
     0,
     0,
     0},
    {{step_file, 0},
     0u,
     {step_frames, 0},
     {step_frames, 32},
     {step_frames, 48},
     70u,
     {step_pixels, 0},
     {step_pixels, 8},
     {step_pixels, 16},
     3u,
     4u,
     0u,
     0,
     0,
     0,
     2},
    {{step_file, 0},
     0u,
     {step_frames, 0},
     {step_frames, 32},
     {step_frames, 48},
     69u,
     {step_pixels, 0},
     {step_pixels, 8},
     {step_pixels, 16},
     3u,
     4u,
     1u,
     0,
     3,
     2,
     4},
    {{step_file, 0},
     1u,
     {step_frames, 0},
     {step_frames, 32},
     {step_frames, 48},
     60u,
     {step_pixels, 0},
     {step_pixels, 8},
     {step_pixels, 16},
     3u,
     4u,
     0u,
     3,
     0,
     6,
     2},
    {{step_file, 0},
     1u,
     {step_frames, 0},
     {step_frames, 32},
     {step_frames, 48},
     59u,
     {step_pixels, 0},
     {step_pixels, 8},
     {step_pixels, 16},
     3u,
     4u,
     1u,
     3,
     3,
     8,
     4},
    {{step_file, 0},
     1u,
     {step_frames, 0},
     {step_frames, 48},
     {step_frames, 48},
     59u,
     {step_pixels, 0},
     {step_pixels, 8},
     {step_pixels, 16},
     3u,
     4u,
     1u,
     6,
     3,
     12,
     4},
    {{step_file, 0},
     0u,
     {step_frames, 0},
     {step_frames, 32},
     {step_frames, 48},
     4294967280u,
     {step_pixels, 0},
     {step_pixels, 8},
     {step_pixels, 16},
     3u,
     4u,
     0u,
     9,
     0,
     16,
     2},
    {{step_file, 0},
     0u,
     {step_frames, 0},
     {step_frames, 32},
     {step_frames, 48},
     4294967280u,
     {step_pixels, 0},
     {step_pixels, 8},
     {step_pixels, 16},
     3u,
     4u,
     1u,
     9,
     5,
     18,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StepChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StepChange step_changes[] = {
    {step_file, 4, 0x01},
    {step_file, 65897, 0x4d},
    {step_file, 65898, 0x03},
    {step_file, 4, 0x00},
    {step_file, 65897, 0x4d},
    {step_file, 65898, 0x03},
    {step_file, 4, 0x02},
    {step_file, 65897, 0x4d},
    {step_file, 65898, 0x03},
    {step_file, 4, 0x01},
    {step_file, 65897, 0x4d},
    {step_file, 65898, 0x03},
    {step_file, 65899, 0x00},
    {step_file, 65900, 0x00},
};

enum StepCalled : uint8_t { step_calls_clock, step_calls_truncate_time };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StepCall {
    StepCalled called{};
    uint8_t argument_count{};
    StepRef arguments[1]{};
    StepRef result{};
};

inline constexpr StepCall step_calls[] = {
    {step_calls_clock, 0, {}, {-1, 0}}, {step_calls_truncate_time, 0, {}, {-1, 4294967196}},
    {step_calls_clock, 0, {}, {-1, 0}}, {step_calls_truncate_time, 0, {}, {-1, 4294967196}},
    {step_calls_clock, 0, {}, {-1, 0}}, {step_calls_truncate_time, 0, {}, {-1, 845}},
    {step_calls_clock, 0, {}, {-1, 0}}, {step_calls_truncate_time, 0, {}, {-1, 4294967196}},
    {step_calls_clock, 0, {}, {-1, 0}}, {step_calls_truncate_time, 0, {}, {-1, 4294967196}},
    {step_calls_clock, 0, {}, {-1, 0}}, {step_calls_truncate_time, 0, {}, {-1, 845}},
    {step_calls_clock, 0, {}, {-1, 0}}, {step_calls_truncate_time, 0, {}, {-1, 4294967196}},
    {step_calls_clock, 0, {}, {-1, 0}}, {step_calls_truncate_time, 0, {}, {-1, 845}},
    {step_calls_clock, 0, {}, {-1, 0}}, {step_calls_truncate_time, 0, {}, {-1, 4294967282}},
    {step_calls_clock, 0, {}, {-1, 0}}, {step_calls_truncate_time, 0, {}, {-1, 4294967281}},
    {step_calls_clock, 0, {}, {-1, 0}}, {step_calls_truncate_time, 0, {}, {-1, 845}},
};

// End of reference cases jmnyrtjtrm.
/// Replays the changed bytes over the case's starting record, keeping every other byte.
template <typename T>
void overlay(T& record, const auto& test, const auto& changes, int buffer) {
    auto* bytes = reinterpret_cast<uint8_t*>(&record);
    for (uint32_t i = 0; i < test.change_count; ++i) {
        const auto change = changes[test.first_change + i];
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < sizeof record);
            if (change.offset < sizeof record)
                bytes[change.offset] = change.value;
        }
    }
}

template <typename T>
void check_record(const T& actual, const T& expected) {
    const auto* a = reinterpret_cast<const uint8_t*>(&actual);
    const auto* b = reinterpret_cast<const uint8_t*>(&expected);
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        if (a[i] != b[i]) {
            std::fprintf(
                stderr, "record byte %zu is %u, expected %u\n", i, unsigned(a[i]), unsigned(b[i])
            );
            OA_CHECK(a[i] == b[i]);
            break;
        }
    }
}

template <typename T>
T filled(uint8_t value = 0xa5) {
    T result{};
    std::fill_n(reinterpret_cast<uint8_t*>(&result), sizeof result, value);
    return result;
}

void check_paths() {
    for (const auto& test : release_path_cases) {
        ImageBuffers buffers;
        auto name = buffers.name(test.characters.buffer == release_path_path ? "ab" : "");
        if (name.characters) {
            OA_CHECK(name.length == test.length && name.capacity == test.capacity);
            buffers.bytes(name.characters).front() = test.path_owners;
        }
        OA_CHECK(static_cast<uint8_t>(imagefile::release(buffers, name)) == test.result);
        if (test.call_count) {
            const auto call = release_path_calls[test.first_call];
            OA_CHECK(
                call.arguments[0].buffer == release_path_path && call.arguments[0].offset == 0
            );
            OA_CHECK(buffers.bytes(name.characters).empty());
        } else if (name.characters) {
            auto owners = test.path_owners;
            overlay(owners, test, release_path_changes, release_path_path);
            const auto bytes = buffers.bytes(name.characters);
            OA_CHECK(!bytes.empty() && bytes.front() == owners);
        }
    }
}

Giffile playback(ImageBuffers& buffers, const auto& test) {
    Giffile file{};
    file.index = test.file_index;
    file.stamp = test.file_stamp;
    if (test.file_begin.buffer >= 0) {
        file.begin = buffers.allocate(static_cast<std::size_t>(test.file_limit.offset));
        file.end = file.begin + static_cast<uint32_t>(test.file_end.offset);
        file.limit = file.begin + static_cast<uint32_t>(test.file_limit.offset);
        const uint32_t delays[] = {test.frames_short, test.frames_long_delay, 0};
        for (uint32_t i = 0; i < 3; ++i) {
            GifFrame frame{2, 2, buffers.allocate(8), delays[i]};
            std::memcpy(buffers.bytes(file.begin).data() + i * 16, &frame, 16);
        }
    }
    return file;
}

void check_cleanup() {
    for (const auto& test : construct_cases) {
        auto file = filled<Giffile>(0x67);
        auto expected = file;
        overlay(expected, test, construct_changes, construct_file);
        OA_CHECK(test.result.buffer == test.arg_file.buffer);
        OA_CHECK(imagefile::construct(file, 17) == &file);
        OA_CHECK(file.calls == 17 && expected.calls != 0);
        expected.calls = 17;
        check_record(file, expected);
    }
    for (const auto& test : clear_frames_cases) {
        ImageBuffers buffers;
        auto file = playback(buffers, test);
        auto expected = file;
        expected.end -= expected.begin;
        overlay(expected, test, clear_frames_changes, clear_frames_file);
        expected.end += expected.begin;
        file.clear(buffers);
        OA_CHECK(file.count() == 0);
        OA_CHECK(file.frame(buffers, 0).samples == 0);
        check_record(file, expected);
        if (file.begin) {
            OA_CHECK(buffers.bytes(file.begin).size() == 48);
            for (uint32_t i = 0; i < 3; ++i) {
                if (i < test.call_count) {
                    const auto call = clear_frames_calls[test.first_call + i];
                    OA_CHECK(
                        call.arguments[0].buffer == clear_frames_pixels &&
                        call.arguments[0].offset == 8 * i
                    );
                }
                OA_CHECK(buffers.bytes(2 + i).empty() == (i < test.call_count));
            }
        }
    }
    for (const auto& test : destroy_cases) {
        ImageBuffers buffers;
        auto file = playback(buffers, test);
        auto expected = file;
        const auto block = file.begin;
        expected.end -= block;
        expected.limit -= block;
        expected.begin = 0;
        overlay(expected, test, destroy_changes, destroy_file);
        file.destroy(buffers, 17, 25);
        OA_CHECK(file.calls == 25 && expected.calls != 0);
        expected.calls = 25;
        check_record(file, expected);
        for (uint32_t i = 0; i < test.call_count; ++i) {
            const auto ref = destroy_calls[test.first_call + i].arguments[0];
            if (ref.buffer == destroy_pixels)
                OA_CHECK(buffers.bytes(2 + static_cast<uint32_t>(ref.offset / 8)).empty());
            else if (ref.buffer == destroy_frames)
                OA_CHECK(buffers.bytes(block).empty());
            else
                OA_CHECK(!block);
        }
    }
}

uint64_t ticks[2]{};
unsigned readings{};

ClockReading next_time() {
    OA_CHECK(readings < 2);
    return {true, ticks[readings++ % 2], 10000, 0};
}

void check_playback() {
    for (const auto& test : step_cases) {
        ImageBuffers buffers;
        // A picture may follow other live pictures in the store. Its frame
        // count must be independent of which block holds the range.
        for (unsigned i = 0; i < 8; ++i)
            (void)buffers.allocate(16);
        auto file = playback(buffers, test);
        auto expected = file;
        overlay(expected, test, step_changes, step_file);
        readings = 0;
        for (uint32_t i = 0; i < test.call_count; i += 2) {
            OA_CHECK(step_calls[test.first_call + i].called == step_calls_clock);
            const auto conversion = step_calls[test.first_call + i + 1];
            OA_CHECK(conversion.called == step_calls_truncate_time);
            const auto value = static_cast<uint32_t>(conversion.result.offset);
            // Use fractional milliseconds to distinguish truncation from rounding.
            ticks[i / 2] = static_cast<uint64_t>(i ? value : 0u - value) * 10 + 9;
        }
        OA_CHECK(static_cast<uint8_t>(file.step_frame(buffers, next_time)) == test.result);
        OA_CHECK(readings * 2 == test.call_count);
        check_record(file, expected);
    }
}

void check_read_wrapper() {
    ImageBuffers buffers;
    Giffile file{};
    const std::string bytes = std::string("GIF89a\x03\x00\x01\x00\x80\x00\x00", 13) +
                              std::string("\x00\x00\x00\x00\x00\x00", 6) +
                              std::string(",\x00\x00\x00\x00\x03\x00\x01\x00\x00", 10) +
                              std::string("\x02\x01\x29\x00\x00;", 6);
    std::istringstream input(bytes);
    OA_CHECK(render_read_gif(file, buffers, input));
    OA_CHECK(file.count() == 1);
    // The frame store's limit comes back with the range. One frame fills the
    // first block, so the limit sits on the last byte of that frame.
    OA_CHECK(file.limit == file.end);
    if (file.count()) {
        const auto frame = file.frame(buffers, 0);
        OA_CHECK(frame.width == 3 && frame.height == 1);
    }
}

} // namespace

void check_render_core_06() {
    OA_CHECK(pending_render_core_06().empty());
    check_paths();
    check_cleanup();
    check_playback();
    check_read_wrapper();
}
