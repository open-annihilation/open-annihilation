// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <sstream>
#include <string>

namespace {

using namespace oa::kingdoms::present::core;
using oa::kingdoms::platform::ClockReading;

// Reference cases, generated: set vtqsnjtrst, 1 case. Do not edit by hand.
enum ApplicationBuffer : int8_t { application_target, application_payload, application_io };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ApplicationRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ApplicationCase {
    uint32_t object_id{};
    ApplicationRef arg_io{};
    ApplicationRef arg_target{};
    uint32_t io_size{};
    uint8_t io_data[17]{};
    uint8_t result{};
    /// Index into application_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into application_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ApplicationCase application_cases[] = {
    {0u,
     {application_io, 0},
     {application_target, 0},
     17u,
     {11u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 49u, 50u, 51u, 3u, 18u, 52u, 86u, 0u},
     1u,
     0,
     22,
     0,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ApplicationChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ApplicationChange application_changes[] = {
    {application_target, 2, 0x0b},  {application_target, 3, 0x41},  {application_target, 4, 0x42},
    {application_target, 5, 0x43},  {application_target, 6, 0x44},  {application_target, 7, 0x45},
    {application_target, 8, 0x46},  {application_target, 9, 0x47},  {application_target, 10, 0x48},
    {application_target, 11, 0x31}, {application_target, 12, 0x32}, {application_target, 13, 0x33},
    {application_target, 14, 0x00}, {application_target, 15, 0x11}, {application_target, 16, 0x00},
    {application_target, 17, 0x38}, {application_target, 18, 0x00}, {application_payload, 0, 0x03},
    {application_payload, 1, 0x12}, {application_payload, 2, 0x34}, {application_payload, 3, 0x56},
    {application_payload, 4, 0x00},
};

enum ApplicationCalled : uint8_t { application_calls_reserve };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ApplicationCall {
    ApplicationCalled called{};
    uint8_t argument_count{};
    ApplicationRef arguments[1]{};
    ApplicationRef result{};
};

inline constexpr ApplicationCall application_calls[] = {
    {application_calls_reserve, 1, {{-1, 4}}, {application_payload, 0}},
};

// End of reference cases vtqsnjtrst.
// Reference cases, generated: set khprxqshjj, 4 cases. Do not edit by hand.
enum BlocksBuffer : int8_t { blocks_first, blocks_second, blocks_io };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BlocksRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BlocksCase {
    uint32_t object_id{};
    BlocksRef arg_io{};
    uint32_t io_size{};
    uint8_t io_data[9]{};
    BlocksRef result{};
    /// Index into blocks_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into blocks_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BlocksCase blocks_cases[] = {
    {0u, {blocks_io, 0}, 2u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {blocks_first, 0}, 0, 2, 0, 1},
    {0u, {blocks_io, 0}, 3u, {1u, 65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {blocks_first, 0}, 2, 3, 1, 1},
    {0u,
     {blocks_io, 0},
     8u,
     {2u, 64u, 65u, 3u, 88u, 89u, 90u, 0u, 0u},
     {blocks_second, 0},
     5,
     11,
     2,
     3},
    {0u,
     {blocks_io, 0},
     9u,
     {5u, 85u, 102u, 119u, 0u, 136u, 1u, 0u, 0u},
     {blocks_second, 0},
     16,
     15,
     5,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BlocksChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BlocksChange blocks_changes[] = {
    {blocks_first, 0, 0x00},  {blocks_first, 1, 0x00},  {blocks_first, 0, 0x01},
    {blocks_first, 1, 0x41},  {blocks_first, 2, 0x00},  {blocks_first, 0, 0x02},
    {blocks_first, 1, 0x40},  {blocks_first, 2, 0x41},  {blocks_second, 0, 0x02},
    {blocks_second, 1, 0x40}, {blocks_second, 2, 0x41}, {blocks_second, 3, 0x03},
    {blocks_second, 4, 0x58}, {blocks_second, 5, 0x59}, {blocks_second, 6, 0x5a},
    {blocks_second, 7, 0x00}, {blocks_first, 0, 0x05},  {blocks_first, 1, 0x55},
    {blocks_first, 2, 0x66},  {blocks_first, 3, 0x77},  {blocks_first, 4, 0x00},
    {blocks_first, 5, 0x88},  {blocks_second, 0, 0x05}, {blocks_second, 1, 0x55},
    {blocks_second, 2, 0x66}, {blocks_second, 3, 0x77}, {blocks_second, 4, 0x00},
    {blocks_second, 5, 0x88}, {blocks_second, 6, 0x01}, {blocks_second, 7, 0x00},
    {blocks_second, 8, 0x00},
};

enum BlocksCalled : uint8_t { blocks_calls_reserve, blocks_calls_free_block };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BlocksCall {
    BlocksCalled called{};
    uint8_t argument_count{};
    BlocksRef arguments[1]{};
    BlocksRef result{};
};

inline constexpr BlocksCall blocks_calls[] = {
    {blocks_calls_reserve, 1, {{-1, 1}}, {blocks_first, 0}},
    {blocks_calls_reserve, 1, {{-1, 2}}, {blocks_first, 0}},
    {blocks_calls_reserve, 1, {{-1, 3}}, {blocks_first, 0}},
    {blocks_calls_reserve, 1, {{-1, 7}}, {blocks_second, 0}},
    {blocks_calls_free_block, 1, {{blocks_first, 0}}, {-1, 0}},
    {blocks_calls_reserve, 1, {{-1, 6}}, {blocks_first, 0}},
    {blocks_calls_reserve, 1, {{-1, 8}}, {blocks_second, 0}},
    {blocks_calls_free_block, 1, {{blocks_first, 0}}, {-1, 0}},
};

// End of reference cases khprxqshjj.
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
// Reference cases, generated: set tyvgtykqxh, 1 case. Do not edit by hand.
enum CommentBuffer : int8_t { comment_target, comment_payload, comment_io };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CommentRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CommentCase {
    uint32_t object_id{};
    CommentRef arg_io{};
    CommentRef arg_target{};
    uint32_t io_size{};
    uint8_t io_data[5]{};
    uint8_t result{};
    /// Index into comment_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into comment_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CommentCase comment_cases[] = {
    {0u, {comment_io, 0}, {comment_target, 0}, 5u, {3u, 18u, 52u, 86u, 0u}, 1u, 0, 10, 0, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CommentChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CommentChange comment_changes[] = {
    {comment_target, 2, 0x00},
    {comment_target, 3, 0x11},
    {comment_target, 4, 0x00},
    {comment_target, 5, 0x38},
    {comment_target, 6, 0x00},
    {comment_payload, 0, 0x03},
    {comment_payload, 1, 0x12},
    {comment_payload, 2, 0x34},
    {comment_payload, 3, 0x56},
    {comment_payload, 4, 0x00},
};

enum CommentCalled : uint8_t { comment_calls_reserve };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CommentCall {
    CommentCalled called{};
    uint8_t argument_count{};
    CommentRef arguments[1]{};
    CommentRef result{};
};

inline constexpr CommentCall comment_calls[] = {
    {comment_calls_reserve, 1, {{-1, 4}}, {comment_payload, 0}},
};

// End of reference cases tyvgtykqxh.
// Reference cases, generated: set jkgwxhzmxm, 1 case. Do not edit by hand.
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
    {construct_file, 0, 0x20},     {construct_file, 1, 0x4d},     {construct_file, 2, 0x5f},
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

// End of reference cases jkgwxhzmxm.
// Reference cases, generated: set npspwrjgrj, 2 cases. Do not edit by hand.
enum ControlBuffer : int8_t { control_target, control_io };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ControlRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ControlCase {
    uint32_t object_id{};
    ControlRef arg_io{};
    ControlRef arg_target{};
    uint32_t io_size{};
    uint8_t io_data[5]{};
    uint8_t result{};
    /// Index into control_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ControlCase control_cases[] = {
    {0u, {control_io, 0}, {control_target, 0}, 5u, {4u, 9u, 55u, 2u, 17u}, 1u, 0, 5},
    {0u, {control_io, 0}, {control_target, 0}, 5u, {4u, 0u, 0u, 0u, 0u}, 1u, 5, 5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ControlChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ControlChange control_changes[] = {
    {control_target, 2, 0x04},
    {control_target, 3, 0x09},
    {control_target, 4, 0x37},
    {control_target, 5, 0x02},
    {control_target, 6, 0x11},
    {control_target, 2, 0x04},
    {control_target, 3, 0x00},
    {control_target, 4, 0x00},
    {control_target, 5, 0x00},
    {control_target, 6, 0x00},
};

// End of reference cases npspwrjgrj.
// Reference cases, generated: set yztptwrsqy, 3 cases. Do not edit by hand.
enum CountedBuffer : int8_t { counted_state, counted_payload, counted_io };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CountedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CountedCase {
    CountedRef arg_state{};
    CountedRef arg_io{};
    CountedRef arg_payload{};
    uint32_t io_size{};
    uint8_t io_data[5]{};
    int32_t result{};
    /// Index into counted_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CountedCase counted_cases[] = {
    {{counted_state, 0}, {counted_io, 0}, {counted_payload, 0}, 1u, {0u, 0u, 0u, 0u, 0u}, -1, 0, 0},
    {{counted_state, 0},
     {counted_io, 0},
     {counted_payload, 0},
     2u,
     {1u, 123u, 0u, 0u, 0u},
     1,
     0,
     2},
    {{counted_state, 0},
     {counted_io, 0},
     {counted_payload, 0},
     5u,
     {4u, 0u, 255u, 5u, 4u},
     4,
     2,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CountedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CountedChange counted_changes[] = {
    {counted_state, 0, 0x00},
    {counted_payload, 0, 0x7b},
    {counted_state, 0, 0x00},
    {counted_payload, 0, 0x00},
    {counted_payload, 1, 0xff},
    {counted_payload, 2, 0x05},
    {counted_payload, 3, 0x04},
};

// End of reference cases yztptwrsqy.
// Reference cases, generated: set pqswmmgqwq, 2 cases. Do not edit by hand.
enum DescriptorBuffer : int8_t { descriptor_target, descriptor_io };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DescriptorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DescriptorCase {
    uint32_t object_id{};
    DescriptorRef arg_io{};
    DescriptorRef arg_target{};
    uint32_t io_size{};
    uint8_t io_data[21]{};
    uint8_t result{};
    /// Index into descriptor_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr DescriptorCase descriptor_cases[] = {
    {0u,
     {descriptor_io, 0},
     {descriptor_target, 0},
     9u,
     {18u, 2u, 52u, 3u, 69u, 4u, 103u, 5u, 100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     0,
     9},
    {0u,
     {descriptor_io, 0},
     {descriptor_target, 0},
     21u,
     {1u,  0u,  2u,  0u,  3u,  0u,  4u,  0u,  193u, 47u, 49u,
      50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u,  59u},
     1u,
     9,
     21},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DescriptorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DescriptorChange descriptor_changes[] = {
    {descriptor_target, 1, 0x12},  {descriptor_target, 2, 0x02},  {descriptor_target, 3, 0x34},
    {descriptor_target, 4, 0x03},  {descriptor_target, 5, 0x45},  {descriptor_target, 6, 0x04},
    {descriptor_target, 7, 0x67},  {descriptor_target, 8, 0x05},  {descriptor_target, 9, 0x64},
    {descriptor_target, 1, 0x01},  {descriptor_target, 2, 0x00},  {descriptor_target, 3, 0x02},
    {descriptor_target, 4, 0x00},  {descriptor_target, 5, 0x03},  {descriptor_target, 6, 0x00},
    {descriptor_target, 7, 0x04},  {descriptor_target, 8, 0x00},  {descriptor_target, 9, 0xc1},
    {descriptor_target, 10, 0x2f}, {descriptor_target, 11, 0x31}, {descriptor_target, 12, 0x32},
    {descriptor_target, 13, 0x33}, {descriptor_target, 14, 0x34}, {descriptor_target, 15, 0x35},
    {descriptor_target, 16, 0x36}, {descriptor_target, 17, 0x37}, {descriptor_target, 18, 0x38},
    {descriptor_target, 19, 0x39}, {descriptor_target, 20, 0x3a}, {descriptor_target, 21, 0x3b},
};

// End of reference cases pqswmmgqwq.
// Reference cases, generated: set zpnqyygtmj, 4 cases. Do not edit by hand.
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
     2,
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
     2,
     12,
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
     14,
     14,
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
     28,
     14,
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
    {destroy_file, 1, 0x4d},  {destroy_file, 2, 0x5f},  {destroy_file, 1, 0x4d},
    {destroy_file, 2, 0x5f},  {destroy_file, 13, 0x00}, {destroy_file, 14, 0x00},
    {destroy_file, 15, 0x00}, {destroy_file, 17, 0x00}, {destroy_file, 18, 0x00},
    {destroy_file, 19, 0x00}, {destroy_file, 20, 0x00}, {destroy_file, 21, 0x00},
    {destroy_file, 22, 0x00}, {destroy_file, 23, 0x00}, {destroy_file, 1, 0x4d},
    {destroy_file, 2, 0x5f},  {destroy_file, 4, 0x00},  {destroy_file, 13, 0x00},
    {destroy_file, 14, 0x00}, {destroy_file, 15, 0x00}, {destroy_file, 16, 0x00},
    {destroy_file, 17, 0x00}, {destroy_file, 18, 0x00}, {destroy_file, 19, 0x00},
    {destroy_file, 20, 0x00}, {destroy_file, 21, 0x00}, {destroy_file, 22, 0x00},
    {destroy_file, 23, 0x00}, {destroy_file, 1, 0x4d},  {destroy_file, 2, 0x5f},
    {destroy_file, 4, 0x00},  {destroy_file, 13, 0x00}, {destroy_file, 14, 0x00},
    {destroy_file, 15, 0x00}, {destroy_file, 16, 0x00}, {destroy_file, 17, 0x00},
    {destroy_file, 18, 0x00}, {destroy_file, 19, 0x00}, {destroy_file, 20, 0x00},
    {destroy_file, 21, 0x00}, {destroy_file, 22, 0x00}, {destroy_file, 23, 0x00},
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

// End of reference cases zpnqyygtmj.
// Reference cases, generated: set wkkjgtgtmq, 12 cases. Do not edit by hand.
enum ImageBuffer : int8_t {
    image_file,
    image_palette,
    image_descriptor,
    image_screen,
    image_control,
    image_frames,
    image_prior,
    image_samples,
    image_io
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ImageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ImageCase {
    ImageRef arg_file{};
    ImageRef arg_io{};
    ImageRef arg_palette{};
    ImageRef arg_descriptor{};
    ImageRef arg_screen{};
    ImageRef arg_control{};
    uint32_t file_index{};
    ImageRef file_begin{};
    ImageRef file_end{};
    ImageRef file_limit{};
    uint32_t file_stamp{};
    ImageRef file_stack{};
    uint32_t file_size{};
    uint8_t palette_rgb[12]{};
    uint16_t descriptor_left{};
    uint16_t descriptor_top{};
    uint16_t descriptor_width{};
    uint16_t descriptor_height{};
    uint8_t descriptor_flags{};
    uint16_t screen_width{};
    uint16_t screen_height{};
    uint8_t screen_background{};
    uint8_t control_flags{};
    uint16_t control_delay{};
    uint8_t control_transparent{};
    ImageRef frames_prev{};
    uint32_t io_size{};
    uint8_t io_data[17]{};
    uint8_t result{};
    /// Index into image_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into image_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ImageCase image_cases[] = {
    {{image_file, 0},
     {image_io, 0},
     {image_palette, 0},
     {image_descriptor, 0},
     {image_screen, 0},
     {image_control, 0},
     0u,
     {image_frames, 0},
     {image_frames, 0},
     {image_frames, 32},
     0u,
     {image_file, 32829},
     2u,
     {18u, 52u, 86u, 231u, 128u, 31u, 171u, 245u, 33u, 7u, 67u, 255u},
     0u,
     0u,
     2u,
     1u,
     0u,
     2u,
     1u,
     2u,
     0u,
     321u,
     0u,
     {image_prior, 0},
     1u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0,
     0,
     0,
     0},
    {{image_file, 0},
     {image_io, 0},
     {image_palette, 0},
     {image_descriptor, 0},
     {image_screen, 0},
     {image_control, 0},
     0u,
     {image_frames, 0},
     {image_frames, 0},
     {image_frames, 32},
     0u,
     {image_file, 32829},
     2u,
     {18u, 52u, 86u, 231u, 128u, 31u, 171u, 245u, 33u, 7u, 67u, 255u},
     0u,
     0u,
     2u,
     2u,
     0u,
     2u,
     2u,
     2u,
     0u,
     321u,
     0u,
     {image_prior, 0},
     7u,
     {2u, 4u, 4u, 67u, 113u, 5u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     0,
     32,
     0,
     1},
    {{image_file, 0},
     {image_io, 0},
     {image_palette, 0},
     {image_descriptor, 0},
     {image_screen, 0},
     {image_control, 0},
     0u,
     {image_frames, 0},
     {image_frames, 0},
     {image_frames, 32},
     0u,
     {image_file, 32829},
     2u,
     {18u, 52u, 86u, 231u, 128u, 31u, 171u, 245u, 33u, 7u, 67u, 255u},
     1u,
     0u,
     2u,
     2u,
     0u,
     3u,
     2u,
     2u,
     9u,
     321u,
     1u,
     {image_prior, 0},
     7u,
     {2u, 4u, 4u, 195u, 80u, 5u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     32,
     32,
     1,
     1},
    {{image_file, 0},
     {image_io, 0},
     {image_palette, 0},
     {image_descriptor, 0},
     {image_screen, 0},
     {image_control, 0},
     0u,
     {image_frames, 0},
     {image_frames, 0},
     {image_frames, 32},
     0u,
     {image_file, 32829},
     2u,
     {18u, 52u, 86u, 231u, 128u, 31u, 171u, 245u, 33u, 7u, 67u, 255u},
     1u,
     1u,
     1u,
     1u,
     0u,
     3u,
     2u,
     2u,
     9u,
     321u,
     2u,
     {image_prior, 0},
     5u,
     {2u, 2u, 84u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     64,
     34,
     2,
     1},
    {{image_file, 0},
     {image_io, 0},
     {image_palette, 0},
     {image_descriptor, 0},
     {image_screen, 0},
     {image_control, 0},
     0u,
     {image_frames, 0},
     {image_frames, 0},
     {image_frames, 32},
     0u,
     {image_file, 32829},
     2u,
     {18u, 52u, 86u, 231u, 128u, 31u, 171u, 245u, 33u, 7u, 67u, 255u},
     0u,
     1u,
     2u,
     1u,
     0u,
     2u,
     3u,
     2u,
     5u,
     321u,
     0u,
     {image_prior, 0},
     5u,
     {2u, 2u, 12u, 81u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     98,
     22,
     3,
     1},
    {{image_file, 0},
     {image_io, 0},
     {image_palette, 0},
     {image_descriptor, 0},
     {image_screen, 0},
     {image_control, 0},
     0u,
     {image_frames, 0},
     {image_frames, 16},
     {image_frames, 32},
     0u,
     {image_file, 32829},
     2u,
     {18u, 52u, 86u, 231u, 128u, 31u, 171u, 245u, 33u, 7u, 67u, 255u},
     0u,
     1u,
     2u,
     1u,
     0u,
     2u,
     3u,
     2u,
     13u,
     321u,
     0u,
     {image_prior, 0},
     5u,
     {2u, 2u, 12u, 81u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     120,
     34,
     4,
     1},
    {{image_file, 0},
     {image_io, 0},
     {image_palette, 0},
     {image_descriptor, 0},
     {image_screen, 0},
     {image_control, 0},
     0u,
     {image_frames, 0},
     {image_frames, 16},
     {image_frames, 32},
     0u,
     {image_file, 32829},
     2u,
     {18u, 52u, 86u, 231u, 128u, 31u, 171u, 245u, 33u, 7u, 67u, 255u},
     0u,
     1u,
     2u,
     1u,
     0u,
     2u,
     3u,
     2u,
     5u,
     321u,
     1u,
     {image_prior, 0},
     5u,
     {2u, 2u, 12u, 81u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     154,
     34,
     5,
     1},
    {{image_file, 0},
     {image_io, 0},
     {image_palette, 0},
     {image_descriptor, 0},
     {image_screen, 0},
     {image_control, 0},
     0u,
     {image_frames, 0},
     {image_frames, 0},
     {image_frames, 32},
     0u,
     {image_file, 32829},
     2u,
     {18u, 52u, 86u, 231u, 128u, 31u, 171u, 245u, 33u, 7u, 67u, 255u},
     0u,
     0u,
     1u,
     4u,
     64u,
     1u,
     4u,
     2u,
     4u,
     321u,
     0u,
     {image_prior, 0},
     7u,
     {2u, 4u, 12u, 197u, 17u, 5u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     188,
     26,
     6,
     1},
    {{image_file, 0},
     {image_io, 0},
     {image_palette, 0},
     {image_descriptor, 0},
     {image_screen, 0},
     {image_control, 0},
     0u,
     {image_frames, 0},
     {image_frames, 0},
     {image_frames, 32},
     0u,
     {image_file, 32829},
     2u,
     {18u, 52u, 86u, 231u, 128u, 31u, 171u, 245u, 33u, 7u, 67u, 255u},
     0u,
     0u,
     1u,
     17u,
     64u,
     1u,
     17u,
     2u,
     4u,
     321u,
     0u,
     {image_prior, 0},
     17u,
     {2u, 14u, 12u, 197u, 81u, 12u, 197u, 49u, 20u, 71u, 113u, 12u, 197u, 81u, 76u, 1u, 0u},
     1u,
     214,
     68,
     7,
     1},
    {{image_file, 0},
     {image_io, 0},
     {image_palette, 0},
     {image_descriptor, 0},
     {image_screen, 0},
     {image_control, 0},
     0u,
     {image_frames, 0},
     {image_frames, 0},
     {image_frames, 32},
     0u,
     {image_file, 32829},
     2u,
     {18u, 52u, 86u, 231u, 128u, 31u, 171u, 245u, 33u, 7u, 67u, 255u},
     0u,
     0u,
     2u,
     3u,
     0u,
     2u,
     3u,
     2u,
     4u,
     321u,
     0u,
     {image_prior, 0},
     5u,
     {2u, 2u, 92u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     282,
     23,
     8,
     1},
    {{image_file, 0},
     {image_io, 0},
     {image_palette, 0},
     {image_descriptor, 0},
     {image_screen, 0},
     {image_control, 0},
     0u,
     {image_frames, 0},
     {image_frames, 0},
     {image_frames, 32},
     0u,
     {image_file, 32829},
     2u,
     {18u, 52u, 86u, 231u, 128u, 31u, 171u, 245u, 33u, 7u, 67u, 255u},
     0u,
     0u,
     1u,
     1u,
     0u,
     1u,
     1u,
     2u,
     4u,
     321u,
     0u,
     {image_prior, 0},
     7u,
     {12u, 4u, 1u, 32u, 0u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     305,
     24,
     9,
     1},
    {{image_file, 0},
     {image_io, 0},
     {image_palette, 0},
     {image_descriptor, 0},
     {image_screen, 0},
     {image_control, 0},
     0u,
     {image_frames, 0},
     {image_frames, 0},
     {image_frames, 32},
     0u,
     {image_file, 32829},
     2u,
     {18u, 52u, 86u, 231u, 128u, 31u, 171u, 245u, 33u, 7u, 67u, 255u},
     0u,
     0u,
     2u,
     2u,
     129u,
     2u,
     2u,
     2u,
     4u,
     321u,
     0u,
     {image_prior, 0},
     7u,
     {2u, 4u, 12u, 69u, 48u, 5u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     329,
     32,
     10,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ImageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ImageChange image_changes[] = {
    {image_file, 16, 0x10},    {image_file, 29, 0x03},    {image_file, 33, 0x02},
    {image_file, 37, 0x06},    {image_file, 41, 0x08},    {image_file, 45, 0x03},
    {image_file, 49, 0x03},    {image_file, 53, 0x04},    {image_file, 57, 0x05},
    {image_file, 16449, 0x01}, {image_file, 16453, 0x02}, {image_file, 16457, 0x03},
    {image_file, 65603, 0x04}, {image_file, 65604, 0x43}, {image_file, 65605, 0x71},
    {image_file, 65606, 0x05}, {image_file, 65881, 0x2b}, {image_file, 65885, 0x30},
    {image_file, 65893, 0x06}, {image_frames, 0, 0x02},   {image_frames, 4, 0x02},
    {image_frames, 9, 0x21},   {image_frames, 12, 0x41},  {image_frames, 13, 0x01},
    {image_samples, 0, 0xca},  {image_samples, 1, 0x88},  {image_samples, 2, 0x03},
    {image_samples, 3, 0xf2},  {image_samples, 4, 0xc4},  {image_samples, 5, 0xd7},
    {image_samples, 6, 0x1f},  {image_samples, 7, 0x81},  {image_file, 16, 0x10},
    {image_file, 29, 0x03},    {image_file, 33, 0x02},    {image_file, 37, 0x06},
    {image_file, 41, 0x08},    {image_file, 45, 0x02},    {image_file, 49, 0x02},
    {image_file, 53, 0x04},    {image_file, 57, 0x05},    {image_file, 16449, 0x01},
    {image_file, 16453, 0x02}, {image_file, 16457, 0x03}, {image_file, 65603, 0x04},
    {image_file, 65604, 0xc3}, {image_file, 65605, 0x50}, {image_file, 65606, 0x05},
    {image_file, 65881, 0x2b}, {image_file, 65885, 0x30}, {image_file, 65893, 0x06},
    {image_frames, 0, 0x02},   {image_frames, 4, 0x03},   {image_frames, 9, 0x21},
    {image_frames, 12, 0x41},  {image_frames, 13, 0x01},  {image_samples, 1, 0xfc},
    {image_samples, 2, 0xca},  {image_samples, 3, 0x88},  {image_samples, 5, 0xfc},
    {image_samples, 7, 0xfc},  {image_samples, 9, 0xfc},  {image_samples, 10, 0xc4},
    {image_samples, 11, 0xd7}, {image_file, 16, 0x10},    {image_file, 29, 0x03},
    {image_file, 33, 0x02},    {image_file, 37, 0x06},    {image_file, 41, 0x08},
    {image_file, 45, 0x02},    {image_file, 49, 0x02},    {image_file, 53, 0x04},
    {image_file, 57, 0x05},    {image_file, 16449, 0x01}, {image_file, 16453, 0x02},
    {image_file, 16457, 0x03}, {image_file, 65603, 0x54}, {image_file, 65604, 0x01},
    {image_file, 65881, 0x19}, {image_file, 65885, 0x20}, {image_file, 65893, 0x04},
    {image_frames, 0, 0x02},   {image_frames, 4, 0x03},   {image_frames, 9, 0x21},
    {image_frames, 12, 0x41},  {image_frames, 13, 0x01},  {image_samples, 0, 0x1f},
    {image_samples, 1, 0x7c},  {image_samples, 2, 0x1f},  {image_samples, 3, 0x7c},
    {image_samples, 4, 0x1f},  {image_samples, 5, 0x7c},  {image_samples, 6, 0x1f},
    {image_samples, 7, 0x7c},  {image_samples, 8, 0x1f},  {image_samples, 9, 0x7c},
    {image_samples, 10, 0x1f}, {image_samples, 11, 0x7c}, {image_file, 16, 0x10},
    {image_file, 29, 0x03},    {image_file, 33, 0x02},    {image_file, 37, 0x06},
    {image_file, 41, 0x08},    {image_file, 53, 0x04},    {image_file, 57, 0x05},
    {image_file, 16449, 0x01}, {image_file, 16453, 0x02}, {image_file, 16457, 0x03},
    {image_file, 65603, 0x0c}, {image_file, 65604, 0x51}, {image_file, 65881, 0x1f},
    {image_file, 65885, 0x20}, {image_file, 65893, 0x04}, {image_frames, 0, 0x03},
    {image_frames, 4, 0x02},   {image_frames, 9, 0x21},   {image_frames, 12, 0x41},
    {image_frames, 13, 0x01},  {image_samples, 4, 0x03},  {image_samples, 5, 0xf2},
    {image_file, 16, 0x20},    {image_file, 29, 0x03},    {image_file, 33, 0x02},
    {image_file, 37, 0x06},    {image_file, 41, 0x08},    {image_file, 53, 0x04},
    {image_file, 57, 0x05},    {image_file, 16449, 0x01}, {image_file, 16453, 0x02},
    {image_file, 16457, 0x03}, {image_file, 65603, 0x0c}, {image_file, 65604, 0x51},
    {image_file, 65881, 0x1f}, {image_file, 65885, 0x20}, {image_file, 65893, 0x04},
    {image_frames, 16, 0x03},  {image_frames, 20, 0x02},  {image_frames, 25, 0x21},
    {image_frames, 26, 0x01},  {image_frames, 27, 0x38},  {image_frames, 28, 0x41},
    {image_frames, 29, 0x01},  {image_samples, 0, 0x53},  {image_samples, 1, 0x53},
    {image_samples, 2, 0x53},  {image_samples, 3, 0x53},  {image_samples, 4, 0x03},
    {image_samples, 5, 0xf2},  {image_samples, 6, 0x53},  {image_samples, 7, 0x53},
    {image_samples, 8, 0x53},  {image_samples, 9, 0x53},  {image_samples, 10, 0x53},
    {image_samples, 11, 0x53}, {image_file, 16, 0x20},    {image_file, 29, 0x03},
    {image_file, 33, 0x02},    {image_file, 37, 0x06},    {image_file, 41, 0x08},
    {image_file, 53, 0x04},    {image_file, 57, 0x05},    {image_file, 16449, 0x01},
    {image_file, 16453, 0x02}, {image_file, 16457, 0x03}, {image_file, 65603, 0x0c},
    {image_file, 65604, 0x51}, {image_file, 65881, 0x1f}, {image_file, 65885, 0x20},
    {image_file, 65893, 0x04}, {image_frames, 16, 0x03},  {image_frames, 20, 0x02},
    {image_frames, 25, 0x21},  {image_frames, 26, 0x01},  {image_frames, 27, 0x38},
    {image_frames, 28, 0x41},  {image_frames, 29, 0x01},  {image_samples, 0, 0x53},
    {image_samples, 1, 0x53},  {image_samples, 2, 0x53},  {image_samples, 3, 0x53},
    {image_samples, 4, 0x53},  {image_samples, 5, 0x53},  {image_samples, 6, 0xca},
    {image_samples, 7, 0x88},  {image_samples, 8, 0x53},  {image_samples, 9, 0x53},
    {image_samples, 10, 0x53}, {image_samples, 11, 0x53}, {image_file, 16, 0x10},
    {image_file, 29, 0x03},    {image_file, 33, 0x02},    {image_file, 37, 0x06},
    {image_file, 41, 0x08},    {image_file, 45, 0x02},    {image_file, 49, 0x02},
    {image_file, 53, 0x04},    {image_file, 57, 0x05},    {image_file, 16449, 0x01},
    {image_file, 16453, 0x02}, {image_file, 16457, 0x03}, {image_file, 65603, 0x0c},
    {image_file, 65604, 0xc5}, {image_file, 65605, 0x11}, {image_file, 65606, 0x05},
    {image_file, 65881, 0x1c}, {image_file, 65885, 0x30}, {image_file, 65893, 0x06},
    {image_frames, 0, 0x04},   {image_frames, 4, 0x01},   {image_frames, 9, 0x21},
    {image_frames, 12, 0x41},  {image_frames, 13, 0x01},  {image_samples, 0, 0x03},
    {image_samples, 1, 0xf2},  {image_file, 16, 0x10},    {image_file, 29, 0x03},
    {image_file, 33, 0x02},    {image_file, 37, 0x06},    {image_file, 41, 0x08},
    {image_file, 45, 0x01},    {image_file, 49, 0x01},    {image_file, 53, 0x04},
    {image_file, 57, 0x05},    {image_file, 16449, 0x01}, {image_file, 16453, 0x02},
    {image_file, 16457, 0x03}, {image_file, 65603, 0x0c}, {image_file, 65604, 0xc5},
    {image_file, 65605, 0x51}, {image_file, 65606, 0x0c}, {image_file, 65607, 0xc5},
    {image_file, 65608, 0x31}, {image_file, 65609, 0x14}, {image_file, 65610, 0x47},
    {image_file, 65611, 0x71}, {image_file, 65612, 0x0c}, {image_file, 65613, 0xc5},
    {image_file, 65614, 0x51}, {image_file, 65615, 0x4c}, {image_file, 65616, 0x01},
    {image_file, 65881, 0x79}, {image_file, 65885, 0x80}, {image_file, 65893, 0x10},
    {image_frames, 0, 0x11},   {image_frames, 4, 0x01},   {image_frames, 9, 0x21},
    {image_frames, 12, 0x41},  {image_frames, 13, 0x01},  {image_samples, 0, 0x03},
    {image_samples, 1, 0xf2},  {image_samples, 2, 0x1f},  {image_samples, 3, 0x81},
    {image_samples, 4, 0xc4},  {image_samples, 5, 0xd7},  {image_samples, 6, 0xc4},
    {image_samples, 7, 0xd7},  {image_samples, 8, 0xc4},  {image_samples, 9, 0xd7},
    {image_samples, 10, 0x1f}, {image_samples, 11, 0x81}, {image_samples, 12, 0x1f},
    {image_samples, 13, 0x81}, {image_samples, 14, 0x03}, {image_samples, 15, 0xf2},
    {image_samples, 16, 0xc4}, {image_samples, 17, 0xd7}, {image_samples, 18, 0xc4},
    {image_samples, 19, 0xd7}, {image_samples, 20, 0x03}, {image_samples, 21, 0xf2},
    {image_samples, 22, 0x1f}, {image_samples, 23, 0x81}, {image_samples, 24, 0x03},
    {image_samples, 25, 0xf2}, {image_samples, 26, 0xc4}, {image_samples, 27, 0xd7},
    {image_samples, 28, 0xc4}, {image_samples, 29, 0xd7}, {image_samples, 30, 0x03},
    {image_samples, 31, 0xf2}, {image_samples, 32, 0x1f}, {image_samples, 33, 0x81},
    {image_file, 16, 0x10},    {image_file, 29, 0x03},    {image_file, 33, 0x02},
    {image_file, 37, 0x07},    {image_file, 41, 0x08},    {image_file, 53, 0x04},
    {image_file, 57, 0x05},    {image_file, 85, 0x03},    {image_file, 16449, 0x01},
    {image_file, 16453, 0x02}, {image_file, 16457, 0x03}, {image_file, 65603, 0x5c},
    {image_file, 65604, 0x01}, {image_file, 65881, 0x1c}, {image_file, 65885, 0x20},
    {image_file, 65893, 0x04}, {image_frames, 0, 0x03},   {image_frames, 4, 0x02},
    {image_frames, 9, 0x21},   {image_frames, 12, 0x41},  {image_frames, 13, 0x01},
    {image_samples, 0, 0x1f},  {image_samples, 1, 0x81},  {image_file, 16, 0x10},
    {image_file, 29, 0x0d},    {image_file, 33, 0x0c},    {image_file, 37, 0x02},
    {image_file, 38, 0x10},    {image_file, 42, 0x20},    {image_file, 45, 0x01},
    {image_file, 49, 0x01},    {image_file, 54, 0x10},    {image_file, 57, 0x01},
    {image_file, 58, 0x10},    {image_file, 65603, 0x01}, {image_file, 65604, 0x20},
    {image_file, 65606, 0x02}, {image_file, 65881, 0x2a}, {image_file, 65885, 0x30},
    {image_file, 65893, 0x06}, {image_frames, 0, 0x01},   {image_frames, 4, 0x01},
    {image_frames, 9, 0x21},   {image_frames, 12, 0x41},  {image_frames, 13, 0x01},
    {image_samples, 0, 0x03},  {image_samples, 1, 0xf2},  {image_file, 16, 0x10},
    {image_file, 29, 0x03},    {image_file, 33, 0x02},    {image_file, 37, 0x06},
    {image_file, 41, 0x08},    {image_file, 45, 0x01},    {image_file, 49, 0x01},
    {image_file, 53, 0x04},    {image_file, 57, 0x05},    {image_file, 16449, 0x01},
    {image_file, 16453, 0x02}, {image_file, 16457, 0x03}, {image_file, 65603, 0x0c},
    {image_file, 65604, 0x45}, {image_file, 65605, 0x30}, {image_file, 65606, 0x05},
    {image_file, 65881, 0x2b}, {image_file, 65885, 0x30}, {image_file, 65893, 0x06},
    {image_frames, 0, 0x02},   {image_frames, 4, 0x02},   {image_frames, 9, 0x21},
    {image_frames, 12, 0x41},  {image_frames, 13, 0x01},  {image_samples, 0, 0x03},
    {image_samples, 1, 0xf2},  {image_samples, 2, 0xc4},  {image_samples, 3, 0xd7},
    {image_samples, 4, 0xca},  {image_samples, 5, 0x88},  {image_samples, 6, 0x03},
    {image_samples, 7, 0xf2},
};

enum ImageCalled : uint8_t { image_calls_reserve };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ImageCall {
    ImageCalled called{};
    uint8_t argument_count{};
    ImageRef arguments[1]{};
    ImageRef result{};
};

inline constexpr ImageCall image_calls[] = {
    {image_calls_reserve, 1, {{-1, 8}}, {image_samples, 0}},
    {image_calls_reserve, 1, {{-1, 12}}, {image_samples, 0}},
    {image_calls_reserve, 1, {{-1, 12}}, {image_samples, 0}},
    {image_calls_reserve, 1, {{-1, 12}}, {image_samples, 0}},
    {image_calls_reserve, 1, {{-1, 12}}, {image_samples, 0}},
    {image_calls_reserve, 1, {{-1, 12}}, {image_samples, 0}},
    {image_calls_reserve, 1, {{-1, 8}}, {image_samples, 0}},
    {image_calls_reserve, 1, {{-1, 34}}, {image_samples, 0}},
    {image_calls_reserve, 1, {{-1, 12}}, {image_samples, 0}},
    {image_calls_reserve, 1, {{-1, 2}}, {image_samples, 0}},
    {image_calls_reserve, 1, {{-1, 8}}, {image_samples, 0}},
};

// End of reference cases wkkjgtgtmq.
// Reference cases, generated: set rwpjxywgmm, 4 cases. Do not edit by hand.
enum InitializeBuffer : int8_t { initialize_state };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InitializeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InitializeCase {
    InitializeRef arg_state{};
    uint32_t object_id{};
    uint32_t minimum{};
    uint32_t state_last_prefix{};
    uint32_t state_first_suffix{};
    uint32_t state_last_suffix{};
    uint32_t state_next_suffix{};
    InitializeRef state_top{};
    int32_t state_cursor{};
    int32_t state_held{};
    uint32_t state_ended{};
    uint32_t state_size{};
    uint8_t state_flag{};
    uint32_t state_early_prefix{};
    uint32_t state_first{};
    uint32_t state_old{};
    /// Index into initialize_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr InitializeCase initialize_cases[] = {
    {{initialize_state, 0},
     0u,
     1u,
     87u,
     114u,
     27u,
     134u,
     {initialize_state, 32817},
     9,
     16,
     1u,
     4u,
     1u,
     37u,
     5u,
     7u,
     0,
     16},
    {{initialize_state, 0},
     0u,
     2u,
     87u,
     114u,
     27u,
     134u,
     {initialize_state, 32817},
     9,
     16,
     1u,
     4u,
     1u,
     37u,
     5u,
     7u,
     16,
     18},
    {{initialize_state, 0},
     0u,
     3u,
     87u,
     114u,
     27u,
     134u,
     {initialize_state, 32817},
     9,
     16,
     1u,
     4u,
     1u,
     37u,
     5u,
     7u,
     34,
     22},
    {{initialize_state, 0},
     0u,
     8u,
     87u,
     114u,
     27u,
     134u,
     {initialize_state, 32817},
     9,
     16,
     1u,
     4u,
     1u,
     37u,
     5u,
     7u,
     56,
     272},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct InitializeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr InitializeChange initialize_changes[] = {
    {initialize_state, 0, 0x00},     {initialize_state, 1, 0x01},
    {initialize_state, 5, 0x02},     {initialize_state, 9, 0x01},
    {initialize_state, 13, 0x04},    {initialize_state, 17, 0x04},
    {initialize_state, 29, 0x02},    {initialize_state, 33, 0x03},
    {initialize_state, 49, 0x00},    {initialize_state, 16417, 0x00},
    {initialize_state, 16421, 0x00}, {initialize_state, 16425, 0x01},
    {initialize_state, 65573, 0x25}, {initialize_state, 65857, 0x00},
    {initialize_state, 65861, 0x00}, {initialize_state, 65865, 0x00},
    {initialize_state, 0, 0x00},     {initialize_state, 1, 0x01},
    {initialize_state, 5, 0x03},     {initialize_state, 9, 0x02},
    {initialize_state, 13, 0x06},    {initialize_state, 17, 0x08},
    {initialize_state, 29, 0x04},    {initialize_state, 33, 0x05},
    {initialize_state, 49, 0x00},    {initialize_state, 16417, 0x00},
    {initialize_state, 16421, 0x00}, {initialize_state, 16425, 0x01},
    {initialize_state, 16429, 0x02}, {initialize_state, 16433, 0x03},
    {initialize_state, 65573, 0x25}, {initialize_state, 65857, 0x00},
    {initialize_state, 65861, 0x00}, {initialize_state, 65865, 0x00},
    {initialize_state, 0, 0x00},     {initialize_state, 1, 0x01},
    {initialize_state, 5, 0x04},     {initialize_state, 9, 0x03},
    {initialize_state, 13, 0x0a},    {initialize_state, 17, 0x10},
    {initialize_state, 29, 0x08},    {initialize_state, 33, 0x09},
    {initialize_state, 49, 0x00},    {initialize_state, 16417, 0x00},
    {initialize_state, 16421, 0x00}, {initialize_state, 16425, 0x01},
    {initialize_state, 16429, 0x02}, {initialize_state, 16433, 0x03},
    {initialize_state, 16437, 0x04}, {initialize_state, 16441, 0x05},
    {initialize_state, 16445, 0x06}, {initialize_state, 16449, 0x07},
    {initialize_state, 65573, 0x25}, {initialize_state, 65857, 0x00},
    {initialize_state, 65861, 0x00}, {initialize_state, 65865, 0x00},
    {initialize_state, 0, 0x00},     {initialize_state, 1, 0x01},
    {initialize_state, 5, 0x09},     {initialize_state, 9, 0x08},
    {initialize_state, 13, 0x02},    {initialize_state, 14, 0x01},
    {initialize_state, 18, 0x02},    {initialize_state, 30, 0x01},
    {initialize_state, 33, 0x01},    {initialize_state, 34, 0x01},
    {initialize_state, 49, 0x00},    {initialize_state, 16417, 0x00},
    {initialize_state, 16421, 0x00}, {initialize_state, 16425, 0x01},
    {initialize_state, 16429, 0x02}, {initialize_state, 16433, 0x03},
    {initialize_state, 16437, 0x04}, {initialize_state, 16441, 0x05},
    {initialize_state, 16445, 0x06}, {initialize_state, 16449, 0x07},
    {initialize_state, 16453, 0x08}, {initialize_state, 16457, 0x09},
    {initialize_state, 16461, 0x0a}, {initialize_state, 16465, 0x0b},
    {initialize_state, 16469, 0x0c}, {initialize_state, 16473, 0x0d},
    {initialize_state, 16477, 0x0e}, {initialize_state, 16481, 0x0f},
    {initialize_state, 16485, 0x10}, {initialize_state, 16489, 0x11},
    {initialize_state, 16493, 0x12}, {initialize_state, 16497, 0x13},
    {initialize_state, 16501, 0x14}, {initialize_state, 16505, 0x15},
    {initialize_state, 16509, 0x16}, {initialize_state, 16513, 0x17},
    {initialize_state, 16517, 0x18}, {initialize_state, 16521, 0x19},
    {initialize_state, 16525, 0x1a}, {initialize_state, 16529, 0x1b},
    {initialize_state, 16533, 0x1c}, {initialize_state, 16537, 0x1d},
    {initialize_state, 16541, 0x1e}, {initialize_state, 16545, 0x1f},
    {initialize_state, 16549, 0x20}, {initialize_state, 16553, 0x21},
    {initialize_state, 16557, 0x22}, {initialize_state, 16561, 0x23},
    {initialize_state, 16565, 0x24}, {initialize_state, 16569, 0x25},
    {initialize_state, 16573, 0x26}, {initialize_state, 16577, 0x27},
    {initialize_state, 16581, 0x28}, {initialize_state, 16585, 0x29},
    {initialize_state, 16589, 0x2a}, {initialize_state, 16593, 0x2b},
    {initialize_state, 16597, 0x2c}, {initialize_state, 16601, 0x2d},
    {initialize_state, 16605, 0x2e}, {initialize_state, 16609, 0x2f},
    {initialize_state, 16613, 0x30}, {initialize_state, 16617, 0x31},
    {initialize_state, 16621, 0x32}, {initialize_state, 16625, 0x33},
    {initialize_state, 16629, 0x34}, {initialize_state, 16633, 0x35},
    {initialize_state, 16637, 0x36}, {initialize_state, 16641, 0x37},
    {initialize_state, 16645, 0x38}, {initialize_state, 16649, 0x39},
    {initialize_state, 16653, 0x3a}, {initialize_state, 16657, 0x3b},
    {initialize_state, 16661, 0x3c}, {initialize_state, 16665, 0x3d},
    {initialize_state, 16669, 0x3e}, {initialize_state, 16673, 0x3f},
    {initialize_state, 16677, 0x40}, {initialize_state, 16681, 0x41},
    {initialize_state, 16685, 0x42}, {initialize_state, 16689, 0x43},
    {initialize_state, 16693, 0x44}, {initialize_state, 16697, 0x45},
    {initialize_state, 16701, 0x46}, {initialize_state, 16705, 0x47},
    {initialize_state, 16709, 0x48}, {initialize_state, 16713, 0x49},
    {initialize_state, 16717, 0x4a}, {initialize_state, 16721, 0x4b},
    {initialize_state, 16725, 0x4c}, {initialize_state, 16729, 0x4d},
    {initialize_state, 16733, 0x4e}, {initialize_state, 16737, 0x4f},
    {initialize_state, 16741, 0x50}, {initialize_state, 16745, 0x51},
    {initialize_state, 16749, 0x52}, {initialize_state, 16753, 0x53},
    {initialize_state, 16757, 0x54}, {initialize_state, 16761, 0x55},
    {initialize_state, 16765, 0x56}, {initialize_state, 16769, 0x57},
    {initialize_state, 16773, 0x58}, {initialize_state, 16777, 0x59},
    {initialize_state, 16781, 0x5a}, {initialize_state, 16785, 0x5b},
    {initialize_state, 16789, 0x5c}, {initialize_state, 16793, 0x5d},
    {initialize_state, 16797, 0x5e}, {initialize_state, 16801, 0x5f},
    {initialize_state, 16805, 0x60}, {initialize_state, 16809, 0x61},
    {initialize_state, 16813, 0x62}, {initialize_state, 16817, 0x63},
    {initialize_state, 16821, 0x64}, {initialize_state, 16825, 0x65},
    {initialize_state, 16829, 0x66}, {initialize_state, 16833, 0x67},
    {initialize_state, 16837, 0x68}, {initialize_state, 16841, 0x69},
    {initialize_state, 16845, 0x6a}, {initialize_state, 16849, 0x6b},
    {initialize_state, 16853, 0x6c}, {initialize_state, 16857, 0x6d},
    {initialize_state, 16861, 0x6e}, {initialize_state, 16865, 0x6f},
    {initialize_state, 16869, 0x70}, {initialize_state, 16873, 0x71},
    {initialize_state, 16877, 0x72}, {initialize_state, 16881, 0x73},
    {initialize_state, 16885, 0x74}, {initialize_state, 16889, 0x75},
    {initialize_state, 16893, 0x76}, {initialize_state, 16897, 0x77},
    {initialize_state, 16901, 0x78}, {initialize_state, 16905, 0x79},
    {initialize_state, 16909, 0x7a}, {initialize_state, 16913, 0x7b},
    {initialize_state, 16917, 0x7c}, {initialize_state, 16921, 0x7d},
    {initialize_state, 16925, 0x7e}, {initialize_state, 16929, 0x7f},
    {initialize_state, 16933, 0x80}, {initialize_state, 16937, 0x81},
    {initialize_state, 16941, 0x82}, {initialize_state, 16945, 0x83},
    {initialize_state, 16949, 0x84}, {initialize_state, 16953, 0x85},
    {initialize_state, 16957, 0x86}, {initialize_state, 16961, 0x87},
    {initialize_state, 16965, 0x88}, {initialize_state, 16969, 0x89},
    {initialize_state, 16973, 0x8a}, {initialize_state, 16977, 0x8b},
    {initialize_state, 16981, 0x8c}, {initialize_state, 16985, 0x8d},
    {initialize_state, 16989, 0x8e}, {initialize_state, 16993, 0x8f},
    {initialize_state, 16997, 0x90}, {initialize_state, 17001, 0x91},
    {initialize_state, 17005, 0x92}, {initialize_state, 17009, 0x93},
    {initialize_state, 17013, 0x94}, {initialize_state, 17017, 0x95},
    {initialize_state, 17021, 0x96}, {initialize_state, 17025, 0x97},
    {initialize_state, 17029, 0x98}, {initialize_state, 17033, 0x99},
    {initialize_state, 17037, 0x9a}, {initialize_state, 17041, 0x9b},
    {initialize_state, 17045, 0x9c}, {initialize_state, 17049, 0x9d},
    {initialize_state, 17053, 0x9e}, {initialize_state, 17057, 0x9f},
    {initialize_state, 17061, 0xa0}, {initialize_state, 17065, 0xa1},
    {initialize_state, 17069, 0xa2}, {initialize_state, 17073, 0xa3},
    {initialize_state, 17077, 0xa4}, {initialize_state, 17081, 0xa5},
    {initialize_state, 17085, 0xa6}, {initialize_state, 17089, 0xa7},
    {initialize_state, 17093, 0xa8}, {initialize_state, 17097, 0xa9},
    {initialize_state, 17101, 0xaa}, {initialize_state, 17105, 0xab},
    {initialize_state, 17109, 0xac}, {initialize_state, 17113, 0xad},
    {initialize_state, 17117, 0xae}, {initialize_state, 17121, 0xaf},
    {initialize_state, 17125, 0xb0}, {initialize_state, 17129, 0xb1},
    {initialize_state, 17133, 0xb2}, {initialize_state, 17137, 0xb3},
    {initialize_state, 17141, 0xb4}, {initialize_state, 17145, 0xb5},
    {initialize_state, 17149, 0xb6}, {initialize_state, 17153, 0xb7},
    {initialize_state, 17157, 0xb8}, {initialize_state, 17161, 0xb9},
    {initialize_state, 17165, 0xba}, {initialize_state, 17169, 0xbb},
    {initialize_state, 17173, 0xbc}, {initialize_state, 17177, 0xbd},
    {initialize_state, 17181, 0xbe}, {initialize_state, 17185, 0xbf},
    {initialize_state, 17189, 0xc0}, {initialize_state, 17193, 0xc1},
    {initialize_state, 17197, 0xc2}, {initialize_state, 17201, 0xc3},
    {initialize_state, 17205, 0xc4}, {initialize_state, 17209, 0xc5},
    {initialize_state, 17213, 0xc6}, {initialize_state, 17217, 0xc7},
    {initialize_state, 17221, 0xc8}, {initialize_state, 17225, 0xc9},
    {initialize_state, 17229, 0xca}, {initialize_state, 17233, 0xcb},
    {initialize_state, 17237, 0xcc}, {initialize_state, 17241, 0xcd},
    {initialize_state, 17245, 0xce}, {initialize_state, 17249, 0xcf},
    {initialize_state, 17253, 0xd0}, {initialize_state, 17257, 0xd1},
    {initialize_state, 17261, 0xd2}, {initialize_state, 17265, 0xd3},
    {initialize_state, 17269, 0xd4}, {initialize_state, 17273, 0xd5},
    {initialize_state, 17277, 0xd6}, {initialize_state, 17281, 0xd7},
    {initialize_state, 17285, 0xd8}, {initialize_state, 17289, 0xd9},
    {initialize_state, 17293, 0xda}, {initialize_state, 17297, 0xdb},
    {initialize_state, 17301, 0xdc}, {initialize_state, 17305, 0xdd},
    {initialize_state, 17309, 0xde}, {initialize_state, 17313, 0xdf},
    {initialize_state, 17317, 0xe0}, {initialize_state, 17321, 0xe1},
    {initialize_state, 17325, 0xe2}, {initialize_state, 17329, 0xe3},
    {initialize_state, 17333, 0xe4}, {initialize_state, 17337, 0xe5},
    {initialize_state, 17341, 0xe6}, {initialize_state, 17345, 0xe7},
    {initialize_state, 17349, 0xe8}, {initialize_state, 17353, 0xe9},
    {initialize_state, 17357, 0xea}, {initialize_state, 17361, 0xeb},
    {initialize_state, 17365, 0xec}, {initialize_state, 17369, 0xed},
    {initialize_state, 17373, 0xee}, {initialize_state, 17377, 0xef},
    {initialize_state, 17381, 0xf0}, {initialize_state, 17385, 0xf1},
    {initialize_state, 17389, 0xf2}, {initialize_state, 17393, 0xf3},
    {initialize_state, 17397, 0xf4}, {initialize_state, 17401, 0xf5},
    {initialize_state, 17405, 0xf6}, {initialize_state, 17409, 0xf7},
    {initialize_state, 17413, 0xf8}, {initialize_state, 17417, 0xf9},
    {initialize_state, 17421, 0xfa}, {initialize_state, 17425, 0xfb},
    {initialize_state, 17429, 0xfc}, {initialize_state, 17433, 0xfd},
    {initialize_state, 17437, 0xfe}, {initialize_state, 17441, 0xff},
    {initialize_state, 65573, 0x25}, {initialize_state, 65857, 0x00},
    {initialize_state, 65861, 0x00}, {initialize_state, 65865, 0x00},
};

// End of reference cases rwpjxywgmm.
// Reference cases, generated: set ksstgkhshh, 1 case. Do not edit by hand.
enum PlainTextBuffer : int8_t { plain_text_target, plain_text_payload, plain_text_io };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlainTextRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PlainTextCase {
    uint32_t object_id{};
    PlainTextRef arg_io{};
    PlainTextRef arg_target{};
    uint32_t io_size{};
    uint8_t io_data[18]{};
    uint8_t result{};
    /// Index into plain_text_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into plain_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PlainTextCase plain_text_cases[] = {
    {0u,
     {plain_text_io, 0},
     {plain_text_target, 0},
     18u,
     {12u, 34u, 17u, 102u, 85u, 85u, 68u, 255u, 18u, 9u, 6u, 3u, 5u, 3u, 18u, 52u, 86u, 0u},
     1u,
     0,
     23,
     0,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PlainTextChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PlainTextChange plain_text_changes[] = {
    {plain_text_target, 2, 0x0c},  {plain_text_target, 3, 0x22},  {plain_text_target, 4, 0x11},
    {plain_text_target, 5, 0x66},  {plain_text_target, 6, 0x55},  {plain_text_target, 7, 0x55},
    {plain_text_target, 8, 0x44},  {plain_text_target, 9, 0xff},  {plain_text_target, 10, 0x12},
    {plain_text_target, 11, 0x09}, {plain_text_target, 12, 0x06}, {plain_text_target, 13, 0x03},
    {plain_text_target, 14, 0x05}, {plain_text_target, 15, 0x00}, {plain_text_target, 16, 0x11},
    {plain_text_target, 17, 0x00}, {plain_text_target, 18, 0x38}, {plain_text_target, 19, 0x00},
    {plain_text_payload, 0, 0x03}, {plain_text_payload, 1, 0x12}, {plain_text_payload, 2, 0x34},
    {plain_text_payload, 3, 0x56}, {plain_text_payload, 4, 0x00},
};

enum PlainTextCalled : uint8_t { plain_text_calls_reserve };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PlainTextCall {
    PlainTextCalled called{};
    uint8_t argument_count{};
    PlainTextRef arguments[1]{};
    PlainTextRef result{};
};

inline constexpr PlainTextCall plain_text_calls[] = {
    {plain_text_calls_reserve, 1, {{-1, 4}}, {plain_text_payload, 0}},
};

// End of reference cases ksstgkhshh.
// Reference cases, generated: set wjtkkqpzsr, 8 cases. Do not edit by hand.
enum ReadBitsBuffer : int8_t { read_bits_state, read_bits_io };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadBitsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadBitsCase {
    ReadBitsRef arg_state{};
    ReadBitsRef arg_io{};
    uint32_t width{};
    int32_t state_cursor{};
    int32_t state_held{};
    uint32_t state_ended{};
    uint32_t state_size{};
    uint8_t state_buffer[6]{};
    uint32_t io_size{};
    uint8_t io_data[3]{};
    int32_t result{};
    /// Index into read_bits_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ReadBitsCase read_bits_cases[] = {
    {{read_bits_state, 0},
     {read_bits_io, 0},
     3u,
     0,
     0,
     0u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u},
     3u,
     {2u, 165u, 82u},
     5,
     0,
     5},
    {{read_bits_state, 0},
     {read_bits_io, 0},
     12u,
     5,
     32,
     1u,
     4u,
     {99u, 231u, 155u, 251u, 0u, 0u},
     1u,
     {0u, 0u, 0u},
     3899,
     5,
     1},
    {{read_bits_state, 0},
     {read_bits_io, 0},
     3u,
     13,
     16,
     1u,
     2u,
     {255u, 255u, 0u, 0u, 0u, 0u},
     1u,
     {0u, 0u, 0u},
     -1,
     6,
     0},
    {{read_bits_state, 0},
     {read_bits_io, 0},
     3u,
     12,
     16,
     1u,
     2u,
     {255u, 255u, 0u, 0u, 0u, 0u},
     1u,
     {0u, 0u, 0u},
     7,
     6,
     1},
    {{read_bits_state, 0},
     {read_bits_io, 0},
     12u,
     23,
     32,
     0u,
     4u,
     {43u, 50u, 211u, 225u, 0u, 0u},
     3u,
     {2u, 165u, 125u},
     3011,
     7,
     5},
    {{read_bits_state, 0},
     {read_bits_io, 0},
     7u,
     25,
     32,
     0u,
     4u,
     {0u, 1u, 242u, 255u, 0u, 0u},
     1u,
     {0u, 0u, 0u},
     127,
     12,
     7},
    {{read_bits_state, 0},
     {read_bits_io, 0},
     4u,
     21,
     24,
     0u,
     3u,
     {113u, 17u, 38u, 0u, 0u, 0u},
     2u,
     {1u, 51u, 0u},
     9,
     19,
     4},
    {{read_bits_state, 0},
     {read_bits_io, 0},
     3u,
     14,
     16,
     0u,
     2u,
     {12u, 255u, 0u, 0u, 0u, 0u},
     2u,
     {1u, 65u, 0u},
     7,
     23,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadBitsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadBitsChange read_bits_changes[] = {
    {read_bits_state, 65579, 0xa5}, {read_bits_state, 65580, 0x52}, {read_bits_state, 65857, 0x13},
    {read_bits_state, 65861, 0x20}, {read_bits_state, 65869, 0x04}, {read_bits_state, 65857, 0x11},
    {read_bits_state, 65857, 0x0f}, {read_bits_state, 65577, 0xd3}, {read_bits_state, 65578, 0xe1},
    {read_bits_state, 65579, 0xa5}, {read_bits_state, 65580, 0x7d}, {read_bits_state, 65857, 0x13},
    {read_bits_state, 65577, 0xf2}, {read_bits_state, 65578, 0xff}, {read_bits_state, 65857, 0x10},
    {read_bits_state, 65861, 0x08}, {read_bits_state, 65862, 0x08}, {read_bits_state, 65869, 0x01},
    {read_bits_state, 65870, 0x01}, {read_bits_state, 65577, 0x11}, {read_bits_state, 65578, 0x26},
    {read_bits_state, 65579, 0x33}, {read_bits_state, 65857, 0x11}, {read_bits_state, 65579, 0x41},
    {read_bits_state, 65857, 0x11}, {read_bits_state, 65861, 0x18}, {read_bits_state, 65869, 0x03},
};

// End of reference cases wjtkkqpzsr.
// Reference cases, generated: set gsmwkmqhjy, 9 cases. Do not edit by hand.
enum ReadGifBuffer : int8_t {
    read_gif_file,
    read_gif_samples,
    read_gif_frames,
    read_gif_more,
    read_gif_both,
    read_gif_text,
    read_gif_app,
    read_gif_plain,
    read_gif_io
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadGifRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadGifCase {
    ReadGifRef arg_file{};
    ReadGifRef arg_io{};
    uint32_t file_index{};
    ReadGifRef file_begin{};
    ReadGifRef file_end{};
    ReadGifRef file_limit{};
    uint32_t file_stamp{};
    ReadGifRef file_stack{};
    uint32_t file_size{};
    uint32_t io_size{};
    uint8_t io_data[73]{};
    uint8_t result{};
    /// Index into read_gif_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_gif_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadGifCase read_gif_cases[] = {
    {{read_gif_file, 0},
     {read_gif_io, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {read_gif_file, 32829},
     2u,
     26u,
     {71u, 73u,  70u,  56u, 57u,  97u,  2u,  0u, 1u,  0u,   129u, 0u, 0u, 18u, 52u,
      86u, 231u, 128u, 31u, 171u, 245u, 33u, 7u, 67u, 255u, 59u,  0u, 0u, 0u,  0u,
      0u,  0u,   0u,   0u,  0u,   0u,   0u,  0u, 0u,  0u,   0u,   0u, 0u, 0u,  0u,
      0u,  0u,   0u,   0u,  0u,   0u,   0u,  0u, 0u,  0u,   0u,   0u, 0u, 0u,  0u,
      0u,  0u,   0u,   0u,  0u,   0u,   0u,  0u, 0u,  0u,   0u,   0u, 0u},
     1u,
     0,
     0,
     0,
     0},
    {{read_gif_file, 0},
     {read_gif_io, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {read_gif_file, 32829},
     2u,
     26u,
     {71u,  73u,  70u, 56u, 57u, 97u,  2u, 0u, 1u, 0u, 129u, 0u, 0u, 18u, 52u, 86u, 231u, 128u, 31u,
      171u, 245u, 33u, 7u,  67u, 255u, 0u, 0u, 0u, 0u, 0u,   0u, 0u, 0u,  0u,  0u,  0u,   0u,   0u,
      0u,   0u,   0u,  0u,  0u,  0u,   0u, 0u, 0u, 0u, 0u,   0u, 0u, 0u,  0u,  0u,  0u,   0u,   0u,
      0u,   0u,   0u,  0u,  0u,  0u,   0u, 0u, 0u, 0u, 0u,   0u, 0u, 0u,  0u,  0u},
     0u,
     0,
     0,
     0,
     0},
    {{read_gif_file, 0},
     {read_gif_io, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {read_gif_file, 32829},
     2u,
     28u,
     {71u, 73u,  70u,  56u, 57u,  97u,  2u,  0u, 1u,  0u,   129u, 0u, 0u,  18u, 52u,
      86u, 231u, 128u, 31u, 171u, 245u, 33u, 7u, 67u, 255u, 33u,  7u, 59u, 0u,  0u,
      0u,  0u,   0u,   0u,  0u,   0u,   0u,  0u, 0u,  0u,   0u,   0u, 0u,  0u,  0u,
      0u,  0u,   0u,   0u,  0u,   0u,   0u,  0u, 0u,  0u,   0u,   0u, 0u,  0u,  0u,
      0u,  0u,   0u,   0u,  0u,   0u,   0u,  0u, 0u,  0u,   0u,   0u, 0u},
     1u,
     0,
     0,
     0,
     0},
    {{read_gif_file, 0},
     {read_gif_io, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {read_gif_file, 32829},
     2u,
     29u,
     {71u, 73u,  70u,  56u, 57u,  97u,  2u,  0u, 1u,  0u,   129u, 0u, 0u, 18u, 52u,
      86u, 231u, 128u, 31u, 171u, 245u, 33u, 7u, 67u, 255u, 33u,  7u, 1u, 59u, 0u,
      0u,  0u,   0u,   0u,  0u,   0u,   0u,  0u, 0u,  0u,   0u,   0u, 0u, 0u,  0u,
      0u,  0u,   0u,   0u,  0u,   0u,   0u,  0u, 0u,  0u,   0u,   0u, 0u, 0u,  0u,
      0u,  0u,   0u,   0u,  0u,   0u,   0u,  0u, 0u,  0u,   0u,   0u, 0u},
     0u,
     0,
     0,
     0,
     0},
    {{read_gif_file, 0},
     {read_gif_io, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {read_gif_file, 32829},
     2u,
     66u,
     {71u,  73u,  70u,  56u,  57u,  97u,  2u,  0u,  1u,  0u,   129u, 0u,   0u,  18u,  52u,
      86u,  231u, 128u, 31u,  171u, 245u, 33u, 7u,  67u, 255u, 33u,  254u, 1u,  102u, 0u,
      33u,  255u, 11u,  65u,  66u,  67u,  68u, 69u, 70u, 71u,  72u,  49u,  50u, 51u,  1u,
      119u, 0u,   33u,  1u,   12u,  0u,   17u, 0u,  17u, 0u,   17u,  0u,   17u, 3u,   4u,
      5u,   6u,   1u,   152u, 0u,   59u,  0u,  0u,  0u,  0u,   0u,   0u,   0u},
     1u,
     0,
     6,
     0,
     3},
    {{read_gif_file, 0},
     {read_gif_io, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {read_gif_file, 32829},
     2u,
     36u,
     {71u, 73u,  70u,  56u, 57u,  97u,  2u,  0u, 1u,  0u,   129u, 0u, 0u, 18u, 52u,
      86u, 231u, 128u, 31u, 171u, 245u, 33u, 7u, 67u, 255u, 44u,  0u, 0u, 0u,  0u,
      2u,  0u,   1u,   0u,  0u,   0u,   0u,  0u, 0u,  0u,   0u,   0u, 0u, 0u,  0u,
      0u,  0u,   0u,   0u,  0u,   0u,   0u,  0u, 0u,  0u,   0u,   0u, 0u, 0u,  0u,
      0u,  0u,   0u,   0u,  0u,   0u,   0u,  0u, 0u,  0u,   0u,   0u, 0u},
     0u,
     6,
     0,
     3,
     0},
    {{read_gif_file, 0},
     {read_gif_io, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {read_gif_file, 32829},
     2u,
     41u,
     {71u, 73u,  70u,  56u, 57u,  97u,  2u,  0u,  1u,  0u,   129u, 0u, 0u, 18u, 52u,
      86u, 231u, 128u, 31u, 171u, 245u, 33u, 7u,  67u, 255u, 44u,  0u, 0u, 0u,  0u,
      2u,  0u,   1u,   0u,  0u,   2u,   2u,  12u, 85u, 0u,   59u,  0u, 0u, 0u,  0u,
      0u,  0u,   0u,   0u,  0u,   0u,   0u,  0u,  0u,  0u,   0u,   0u, 0u, 0u,  0u,
      0u,  0u,   0u,   0u,  0u,   0u,   0u,  0u,  0u,  0u,   0u,   0u, 0u},
     1u,
     6,
     36,
     3,
     3},
    {{read_gif_file, 0},
     {read_gif_io, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {read_gif_file, 32829},
     2u,
     73u,
     {71u,  73u,  70u,  56u,  57u,  97u,  2u,   0u, 1u,  0u,   129u, 0u,   0u, 18u, 52u,
      86u,  231u, 128u, 31u,  171u, 245u, 33u,  7u, 67u, 255u, 33u,  249u, 4u, 9u,  23u,
      1u,   1u,   2u,   119u, 102u, 0u,   44u,  0u, 0u,  0u,   0u,   2u,   0u, 1u,  0u,
      0u,   2u,   2u,   12u,  85u,  0u,   44u,  0u, 0u,  0u,   0u,   2u,   0u, 1u,  0u,
      128u, 171u, 245u, 33u,  7u,   67u,  255u, 2u, 2u,  4u,   83u,  0u,   59u},
     1u,
     42,
     57,
     6,
     6},
    {{read_gif_file, 0},
     {read_gif_io, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {read_gif_file, 32829},
     2u,
     73u,
     {71u,  73u,  70u,  56u,  57u,  97u,  2u,   0u, 1u,  0u,   129u, 0u,   0u,  18u, 52u,
      86u,  231u, 128u, 31u,  171u, 245u, 33u,  7u, 67u, 255u, 33u,  249u, 4u,  9u,  23u,
      1u,   1u,   2u,   119u, 102u, 0u,   44u,  0u, 0u,  0u,   0u,   2u,   0u,  1u,  0u,
      128u, 171u, 245u, 33u,  7u,   67u,  255u, 2u, 2u,  4u,   83u,  0u,   44u, 0u,  0u,
      0u,   0u,   2u,   0u,   1u,   0u,   0u,   2u, 2u,  12u,  85u,  0u,   59u},
     1u,
     99,
     57,
     12,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadGifChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadGifChange read_gif_changes[] = {
    {read_gif_text, 0, 0x01},     {read_gif_text, 1, 0x66},     {read_gif_app, 0, 0x01},
    {read_gif_app, 1, 0x77},      {read_gif_plain, 0, 0x01},    {read_gif_plain, 1, 0x98},
    {read_gif_file, 13, 0x13},    {read_gif_file, 14, 0x01},    {read_gif_file, 15, 0x38},
    {read_gif_file, 16, 0x10},    {read_gif_file, 17, 0x13},    {read_gif_file, 18, 0x01},
    {read_gif_file, 19, 0x38},    {read_gif_file, 20, 0x10},    {read_gif_file, 21, 0x13},
    {read_gif_file, 22, 0x01},    {read_gif_file, 23, 0x38},    {read_gif_file, 29, 0x03},
    {read_gif_file, 33, 0x02},    {read_gif_file, 37, 0x06},    {read_gif_file, 41, 0x08},
    {read_gif_file, 45, 0x02},    {read_gif_file, 49, 0x02},    {read_gif_file, 53, 0x04},
    {read_gif_file, 57, 0x05},    {read_gif_file, 16449, 0x01}, {read_gif_file, 16453, 0x02},
    {read_gif_file, 16457, 0x03}, {read_gif_file, 65603, 0x0c}, {read_gif_file, 65604, 0x55},
    {read_gif_file, 65881, 0x1f}, {read_gif_file, 65885, 0x20}, {read_gif_file, 65893, 0x04},
    {read_gif_samples, 0, 0x03},  {read_gif_samples, 1, 0xf2},  {read_gif_samples, 2, 0xc4},
    {read_gif_samples, 3, 0xd7},  {read_gif_frames, 0, 0x01},   {read_gif_frames, 4, 0x02},
    {read_gif_frames, 9, 0x12},   {read_gif_frames, 10, 0x01},  {read_gif_frames, 11, 0x38},
    {read_gif_file, 13, 0x15},    {read_gif_file, 14, 0x01},    {read_gif_file, 15, 0x38},
    {read_gif_file, 16, 0x20},    {read_gif_file, 17, 0x15},    {read_gif_file, 18, 0x01},
    {read_gif_file, 19, 0x38},    {read_gif_file, 20, 0x20},    {read_gif_file, 21, 0x15},
    {read_gif_file, 22, 0x01},    {read_gif_file, 23, 0x38},    {read_gif_file, 29, 0x03},
    {read_gif_file, 33, 0x02},    {read_gif_file, 37, 0x06},    {read_gif_file, 41, 0x08},
    {read_gif_file, 45, 0x01},    {read_gif_file, 49, 0x01},    {read_gif_file, 53, 0x04},
    {read_gif_file, 57, 0x05},    {read_gif_file, 16449, 0x01}, {read_gif_file, 16453, 0x02},
    {read_gif_file, 16457, 0x03}, {read_gif_file, 65601, 0x0c}, {read_gif_file, 65602, 0x55},
    {read_gif_file, 65603, 0x04}, {read_gif_file, 65604, 0x53}, {read_gif_file, 65881, 0x1f},
    {read_gif_file, 65885, 0x20}, {read_gif_file, 65893, 0x04}, {read_gif_samples, 1, 0xb8},
    {read_gif_samples, 2, 0xc4},  {read_gif_samples, 3, 0xd7},  {read_gif_frames, 0, 0x01},
    {read_gif_frames, 4, 0x02},   {read_gif_frames, 9, 0x12},   {read_gif_frames, 10, 0x01},
    {read_gif_frames, 11, 0x38},  {read_gif_frames, 12, 0x17},  {read_gif_frames, 13, 0x01},
    {read_gif_more, 0, 0xc4},     {read_gif_more, 1, 0xd7},     {read_gif_more, 2, 0x1f},
    {read_gif_more, 3, 0x81},     {read_gif_both, 0, 0x01},     {read_gif_both, 4, 0x02},
    {read_gif_both, 9, 0x12},     {read_gif_both, 10, 0x01},    {read_gif_both, 11, 0x38},
    {read_gif_both, 12, 0x17},    {read_gif_both, 13, 0x01},    {read_gif_both, 16, 0x01},
    {read_gif_both, 20, 0x02},    {read_gif_both, 25, 0x14},    {read_gif_both, 26, 0x01},
    {read_gif_both, 27, 0x38},    {read_gif_both, 28, 0x17},    {read_gif_both, 29, 0x01},
    {read_gif_file, 13, 0x15},    {read_gif_file, 14, 0x01},    {read_gif_file, 15, 0x38},
    {read_gif_file, 16, 0x20},    {read_gif_file, 17, 0x15},    {read_gif_file, 18, 0x01},
    {read_gif_file, 19, 0x38},    {read_gif_file, 20, 0x20},    {read_gif_file, 21, 0x15},
    {read_gif_file, 22, 0x01},    {read_gif_file, 23, 0x38},    {read_gif_file, 29, 0x03},
    {read_gif_file, 33, 0x02},    {read_gif_file, 37, 0x06},    {read_gif_file, 41, 0x08},
    {read_gif_file, 45, 0x02},    {read_gif_file, 49, 0x02},    {read_gif_file, 53, 0x04},
    {read_gif_file, 57, 0x05},    {read_gif_file, 16449, 0x01}, {read_gif_file, 16453, 0x02},
    {read_gif_file, 16457, 0x03}, {read_gif_file, 65601, 0x04}, {read_gif_file, 65602, 0x53},
    {read_gif_file, 65603, 0x0c}, {read_gif_file, 65604, 0x55}, {read_gif_file, 65881, 0x1f},
    {read_gif_file, 65885, 0x20}, {read_gif_file, 65893, 0x04}, {read_gif_samples, 0, 0xc4},
    {read_gif_samples, 1, 0xd7},  {read_gif_samples, 3, 0xfc},  {read_gif_frames, 0, 0x01},
    {read_gif_frames, 4, 0x02},   {read_gif_frames, 9, 0x12},   {read_gif_frames, 10, 0x01},
    {read_gif_frames, 11, 0x38},  {read_gif_frames, 12, 0x17},  {read_gif_frames, 13, 0x01},
    {read_gif_more, 0, 0x03},     {read_gif_more, 1, 0xf2},     {read_gif_more, 2, 0xc4},
    {read_gif_more, 3, 0xd7},     {read_gif_both, 0, 0x01},     {read_gif_both, 4, 0x02},
    {read_gif_both, 9, 0x12},     {read_gif_both, 10, 0x01},    {read_gif_both, 11, 0x38},
    {read_gif_both, 12, 0x17},    {read_gif_both, 13, 0x01},    {read_gif_both, 16, 0x01},
    {read_gif_both, 20, 0x02},    {read_gif_both, 25, 0x14},    {read_gif_both, 26, 0x01},
    {read_gif_both, 27, 0x38},    {read_gif_both, 28, 0x17},    {read_gif_both, 29, 0x01},
};

enum ReadGifCalled : uint8_t { read_gif_calls_reserve, read_gif_calls_free_block };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadGifCall {
    ReadGifCalled called{};
    uint8_t argument_count{};
    ReadGifRef arguments[1]{};
    ReadGifRef result{};
};

inline constexpr ReadGifCall read_gif_calls[] = {
    {read_gif_calls_reserve, 1, {{-1, 2}}, {read_gif_text, 0}},
    {read_gif_calls_reserve, 1, {{-1, 2}}, {read_gif_app, 0}},
    {read_gif_calls_reserve, 1, {{-1, 2}}, {read_gif_plain, 0}},
    {read_gif_calls_reserve, 1, {{-1, 4}}, {read_gif_samples, 0}},
    {read_gif_calls_reserve, 1, {{-1, 16}}, {read_gif_frames, 0}},
    {read_gif_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {read_gif_calls_reserve, 1, {{-1, 4}}, {read_gif_samples, 0}},
    {read_gif_calls_reserve, 1, {{-1, 16}}, {read_gif_frames, 0}},
    {read_gif_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {read_gif_calls_reserve, 1, {{-1, 4}}, {read_gif_more, 0}},
    {read_gif_calls_reserve, 1, {{-1, 32}}, {read_gif_both, 0}},
    {read_gif_calls_free_block, 1, {{read_gif_frames, 0}}, {-1, 0}},
    {read_gif_calls_reserve, 1, {{-1, 4}}, {read_gif_samples, 0}},
    {read_gif_calls_reserve, 1, {{-1, 16}}, {read_gif_frames, 0}},
    {read_gif_calls_free_block, 1, {{-1, 0}}, {-1, 0}},
    {read_gif_calls_reserve, 1, {{-1, 4}}, {read_gif_more, 0}},
    {read_gif_calls_reserve, 1, {{-1, 32}}, {read_gif_both, 0}},
    {read_gif_calls_free_block, 1, {{read_gif_frames, 0}}, {-1, 0}},
};

// End of reference cases gsmwkmqhjy.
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
// Reference cases, generated: set hvjtkxhxrm, 3 cases. Do not edit by hand.
enum ScreenBuffer : int8_t { screen_target, screen_io };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScreenRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScreenCase {
    uint32_t object_id{};
    ScreenRef arg_io{};
    ScreenRef arg_target{};
    uint32_t io_size{};
    uint8_t io_data[25]{};
    uint8_t result{};
    /// Index into screen_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ScreenCase screen_cases[] = {
    {0u,
     {screen_io, 0},
     {screen_target, 0},
     13u,
     {71u, 73u, 70u, 56u, 57u, 97u, 52u, 18u, 120u, 86u, 75u, 9u, 7u,
      0u,  0u,  0u,  0u,  0u,  0u,  0u,  0u,  0u,   0u,  0u,  0u},
     1u,
     0,
     13},
    {0u,
     {screen_io, 0},
     {screen_target, 0},
     19u,
     {78u,  79u, 80u, 65u, 66u,  67u,  1u, 0u, 2u, 0u, 128u, 1u, 0u,
      255u, 18u, 52u, 89u, 135u, 221u, 0u, 0u, 0u, 0u, 0u,   0u},
     1u,
     13,
     19},
    {0u,
     {screen_io, 0},
     {screen_target, 0},
     25u,
     {71u, 73u, 70u, 56u, 55u, 97u, 20u, 0u, 7u, 0u,  241u, 0u, 1u,
      1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u, 9u, 10u, 11u,  12u},
     1u,
     32,
     25},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScreenChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ScreenChange screen_changes[] = {
    {screen_target, 0, 0x47},  {screen_target, 1, 0x49},  {screen_target, 2, 0x46},
    {screen_target, 3, 0x38},  {screen_target, 4, 0x39},  {screen_target, 5, 0x61},
    {screen_target, 6, 0x34},  {screen_target, 7, 0x12},  {screen_target, 8, 0x78},
    {screen_target, 9, 0x56},  {screen_target, 10, 0x4b}, {screen_target, 11, 0x09},
    {screen_target, 12, 0x07}, {screen_target, 0, 0x4e},  {screen_target, 1, 0x4f},
    {screen_target, 2, 0x50},  {screen_target, 3, 0x41},  {screen_target, 4, 0x42},
    {screen_target, 5, 0x43},  {screen_target, 6, 0x01},  {screen_target, 7, 0x00},
    {screen_target, 8, 0x02},  {screen_target, 9, 0x00},  {screen_target, 10, 0x80},
    {screen_target, 11, 0x01}, {screen_target, 12, 0x00}, {screen_target, 13, 0xff},
    {screen_target, 14, 0x12}, {screen_target, 15, 0x34}, {screen_target, 16, 0x59},
    {screen_target, 17, 0x87}, {screen_target, 18, 0xdd}, {screen_target, 0, 0x47},
    {screen_target, 1, 0x49},  {screen_target, 2, 0x46},  {screen_target, 3, 0x38},
    {screen_target, 4, 0x37},  {screen_target, 5, 0x61},  {screen_target, 6, 0x14},
    {screen_target, 7, 0x00},  {screen_target, 8, 0x07},  {screen_target, 9, 0x00},
    {screen_target, 10, 0xf1}, {screen_target, 11, 0x00}, {screen_target, 12, 0x01},
    {screen_target, 13, 0x01}, {screen_target, 14, 0x02}, {screen_target, 15, 0x03},
    {screen_target, 16, 0x04}, {screen_target, 17, 0x05}, {screen_target, 18, 0x06},
    {screen_target, 19, 0x07}, {screen_target, 20, 0x08}, {screen_target, 21, 0x09},
    {screen_target, 22, 0x0a}, {screen_target, 23, 0x0b}, {screen_target, 24, 0x0c},
};

// End of reference cases hvjtkxhxrm.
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
// Reference cases, generated: set ygqqjntpqg, 17 cases. Do not edit by hand.
enum SymbolBuffer : int8_t { symbol_state, symbol_io };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SymbolRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SymbolCase {
    SymbolRef arg_state{};
    SymbolRef arg_io{};
    uint32_t zero{};
    uint32_t code_size{};
    uint32_t state_last_prefix{};
    uint32_t state_last_suffix{};
    SymbolRef state_top{};
    int32_t state_cursor{};
    int32_t state_held{};
    uint32_t state_ended{};
    uint32_t state_size{};
    uint8_t state_flag{};
    uint32_t state_first_call{};
    uint32_t state_width{};
    uint32_t state_minimum{};
    uint32_t state_next_code{};
    uint32_t state_limit{};
    uint32_t state_first{};
    uint32_t state_old{};
    uint32_t state_clear{};
    uint32_t state_end{};
    uint32_t state_symbols[8]{};
    uint32_t state_prefixes[8]{};
    uint32_t state_stack[3]{};
    uint32_t state_codes{};
    uint32_t io_size{};
    uint8_t io_data[6]{};
    int32_t result{};
    /// Index into symbol_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SymbolCase symbol_cases[] = {
    {{symbol_state, 0},
     {symbol_io, 0},
     0u,
     2u,
     66u,
     82u,
     {symbol_state, 32805},
     0,
     32,
     1u,
     4u,
     0u,
     1u,
     3u,
     2u,
     6u,
     8u,
     2u,
     3u,
     4u,
     5u,
     {0u, 1u, 2u, 3u, 0u, 0u, 1u, 2u},
     {0u, 0u, 0u, 0u, 0u, 0u, 3u, 6u},
     {42u, 47u, 49u},
     164u,
     1u,
     {0u, 0u, 0u, 0u, 0u, 0u},
     2,
     0,
     3},
    {{symbol_state, 0},
     {symbol_io, 0},
     0u,
     2u,
     66u,
     82u,
     {symbol_state, 32805},
     0,
     32,
     1u,
     4u,
     0u,
     1u,
     3u,
     2u,
     6u,
     8u,
     2u,
     3u,
     4u,
     5u,
     {0u, 1u, 2u, 3u, 0u, 0u, 1u, 2u},
     {0u, 0u, 0u, 0u, 0u, 0u, 3u, 6u},
     {42u, 47u, 49u},
     3u,
     1u,
     {0u, 0u, 0u, 0u, 0u, 0u},
     3,
     3,
     3},
    {{symbol_state, 0},
     {symbol_io, 0},
     0u,
     2u,
     66u,
     82u,
     {symbol_state, 32809},
     0,
     32,
     1u,
     4u,
     0u,
     0u,
     3u,
     2u,
     6u,
     8u,
     2u,
     3u,
     4u,
     5u,
     {0u, 1u, 2u, 3u, 0u, 0u, 1u, 2u},
     {0u, 0u, 0u, 0u, 0u, 0u, 3u, 6u},
     {42u, 47u, 49u},
     5u,
     1u,
     {0u, 0u, 0u, 0u, 0u, 0u},
     42,
     6,
     1},
    {{symbol_state, 0},
     {symbol_io, 0},
     0u,
     2u,
     66u,
     82u,
     {symbol_state, 32813},
     0,
     32,
     1u,
     4u,
     0u,
     0u,
     3u,
     2u,
     6u,
     8u,
     2u,
     3u,
     4u,
     5u,
     {0u, 1u, 2u, 3u, 0u, 0u, 1u, 2u},
     {0u, 0u, 0u, 0u, 0u, 0u, 3u, 6u},
     {42u, 47u, 49u},
     3u,
     1u,
     {0u, 0u, 0u, 0u, 0u, 0u},
     47,
     7,
     1},
    {{symbol_state, 0},
     {symbol_io, 0},
     0u,
     2u,
     66u,
     82u,
     {symbol_state, 32805},
     0,
     32,
     1u,
     4u,
     0u,
     0u,
     3u,
     2u,
     6u,
     8u,
     2u,
     3u,
     4u,
     5u,
     {0u, 1u, 2u, 3u, 0u, 0u, 1u, 2u},
     {0u, 0u, 0u, 0u, 0u, 0u, 3u, 6u},
     {42u, 47u, 49u},
     1u,
     1u,
     {0u, 0u, 0u, 0u, 0u, 0u},
     1,
     8,
     5},
    {{symbol_state, 0},
     {symbol_io, 0},
     0u,
     2u,
     66u,
     82u,
     {symbol_state, 32805},
     0,
     32,
     1u,
     4u,
     0u,
     0u,
     3u,
     2u,
     6u,
     8u,
     2u,
     3u,
     4u,
     5u,
     {0u, 1u, 2u, 3u, 0u, 0u, 1u, 2u},
     {0u, 0u, 0u, 0u, 0u, 0u, 3u, 6u},
     {42u, 47u, 49u},
     6u,
     1u,
     {0u, 0u, 0u, 0u, 0u, 0u},
     3,
     13,
     8},
    {{symbol_state, 0},
     {symbol_io, 0},
     0u,
     2u,
     66u,
     82u,
     {symbol_state, 32805},
     0,
     32,
     1u,
     4u,
     0u,
     0u,
     3u,
     2u,
     7u,
     8u,
     2u,
     3u,
     4u,
     5u,
     {0u, 1u, 2u, 3u, 0u, 0u, 1u, 2u},
     {0u, 0u, 0u, 0u, 0u, 0u, 3u, 6u},
     {42u, 47u, 49u},
     6u,
     1u,
     {0u, 0u, 0u, 0u, 0u, 0u},
     3,
     21,
     11},
    {{symbol_state, 0},
     {symbol_io, 0},
     0u,
     2u,
     66u,
     82u,
     {symbol_state, 32805},
     0,
     32,
     1u,
     4u,
     0u,
     0u,
     4u,
     2u,
     8u,
     16u,
     2u,
     3u,
     4u,
     5u,
     {0u, 1u, 2u, 3u, 0u, 0u, 1u, 2u},
     {0u, 0u, 0u, 0u, 0u, 0u, 3u, 6u},
     {42u, 47u, 49u},
     7u,
     1u,
     {0u, 0u, 0u, 0u, 0u, 0u},
     3,
     32,
     10},
    {{symbol_state, 0},
     {symbol_io, 0},
     0u,
     2u,
     66u,
     82u,
     {symbol_state, 32805},
     0,
     32,
     1u,
     4u,
     0u,
     0u,
     4u,
     2u,
     8u,
     16u,
     2u,
     3u,
     4u,
     5u,
     {0u, 1u, 2u, 3u, 0u, 0u, 1u, 2u},
     {0u, 0u, 0u, 0u, 0u, 0u, 3u, 6u},
     {42u, 47u, 49u},
     36u,
     1u,
     {0u, 0u, 0u, 0u, 0u, 0u},
     2,
     42,
     11},
    {{symbol_state, 0},
     {symbol_io, 0},
     0u,
     2u,
     66u,
     82u,
     {symbol_state, 32805},
     0,
     32,
     1u,
     4u,
     0u,
     0u,
     3u,
     2u,
     6u,
     8u,
     2u,
     3u,
     4u,
     5u,
     {0u, 1u, 2u, 3u, 0u, 0u, 1u, 2u},
     {0u, 0u, 0u, 0u, 0u, 0u, 3u, 6u},
     {42u, 47u, 49u},
     36u,
     1u,
     {0u, 0u, 0u, 0u, 0u, 0u},
     4,
     53,
     9},
    {{symbol_state, 0},
     {symbol_io, 0},
     0u,
     2u,
     66u,
     82u,
     {symbol_state, 32805},
     0,
     32,
     1u,
     4u,
     1u,
     0u,
     3u,
     2u,
     6u,
     8u,
     2u,
     3u,
     4u,
     5u,
     {0u, 1u, 2u, 3u, 0u, 0u, 1u, 2u},
     {0u, 0u, 0u, 0u, 0u, 0u, 3u, 6u},
     {42u, 47u, 49u},
     5u,
     1u,
     {0u, 0u, 0u, 0u, 0u, 0u},
     -2,
     62,
     1},
    {{symbol_state, 0},
     {symbol_io, 0},
     0u,
     2u,
     66u,
     82u,
     {symbol_state, 32805},
     0,
     32,
     1u,
     4u,
     0u,
     0u,
     3u,
     2u,
     6u,
     8u,
     2u,
     3u,
     4u,
     5u,
     {0u, 1u, 2u, 3u, 0u, 0u, 1u, 2u},
     {0u, 0u, 0u, 0u, 0u, 0u, 3u, 6u},
     {42u, 47u, 49u},
     5u,
     6u,
     {2u, 1u, 2u, 1u, 3u, 0u},
     -2,
     63,
     1},
    {{symbol_state, 0},
     {symbol_io, 0},
     0u,
     2u,
     66u,
     82u,
     {symbol_state, 32805},
     0,
     32,
     1u,
     4u,
     0u,
     0u,
     12u,
     2u,
     4095u,
     4096u,
     2u,
     3u,
     4u,
     5u,
     {0u, 1u, 2u, 3u, 0u, 0u, 1u, 2u},
     {0u, 0u, 0u, 0u, 0u, 0u, 3u, 6u},
     {42u, 47u, 49u},
     3u,
     1u,
     {0u, 0u, 0u, 0u, 0u, 0u},
     3,
     64,
     7},
    {{symbol_state, 0},
     {symbol_io, 0},
     0u,
     2u,
     66u,
     82u,
     {symbol_state, 32805},
     0,
     32,
     1u,
     4u,
     0u,
     0u,
     12u,
     2u,
     4096u,
     4096u,
     2u,
     3u,
     4u,
     5u,
     {0u, 1u, 2u, 3u, 0u, 0u, 1u, 2u},
     {0u, 0u, 0u, 0u, 0u, 0u, 3u, 6u},
     {42u, 47u, 49u},
     2u,
     1u,
     {0u, 0u, 0u, 0u, 0u, 0u},
     2,
     71,
     3},
    {{symbol_state, 0},
     {symbol_io, 0},
     0u,
     2u,
     66u,
     82u,
     {symbol_state, 32805},
     0,
     32,
     1u,
     4u,
     0u,
     0u,
     11u,
     2u,
     2047u,
     2048u,
     2u,
     3u,
     4u,
     5u,
     {0u, 1u, 2u, 3u, 0u, 0u, 1u, 2u},
     {0u, 0u, 0u, 0u, 0u, 0u, 3u, 6u},
     {42u, 47u, 49u},
     1u,
     1u,
     {0u, 0u, 0u, 0u, 0u, 0u},
     1,
     74,
     10},
    {{symbol_state, 0},
     {symbol_io, 0},
     0u,
     2u,
     66u,
     82u,
     {symbol_state, 32805},
     29,
     32,
     1u,
     4u,
     0u,
     0u,
     3u,
     2u,
     6u,
     8u,
     2u,
     3u,
     4u,
     5u,
     {0u, 1u, 2u, 3u, 0u, 0u, 1u, 2u},
     {0u, 0u, 0u, 0u, 0u, 0u, 3u, 6u},
     {42u, 47u, 49u},
     0u,
     1u,
     {0u, 0u, 0u, 0u, 0u, 0u},
     -1,
     84,
     0},
    {{symbol_state, 0},
     {symbol_io, 0},
     0u,
     2u,
     66u,
     82u,
     {symbol_state, 32805},
     0,
     32,
     1u,
     4u,
     0u,
     0u,
     3u,
     2u,
     7u,
     8u,
     2u,
     3u,
     4u,
     5u,
     {0u, 1u, 2u, 3u, 0u, 0u, 1u, 2u},
     {0u, 0u, 0u, 0u, 0u, 0u, 4u, 6u},
     {42u, 47u, 49u},
     6u,
     1u,
     {0u, 0u, 0u, 0u, 0u, 0u},
     0,
     84,
     12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SymbolChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SymbolChange symbol_changes[] = {
    {symbol_state, 1, 0x00},     {symbol_state, 25, 0x02},    {symbol_state, 65857, 0x09},
    {symbol_state, 1, 0x00},     {symbol_state, 21, 0x03},    {symbol_state, 65857, 0x03},
    {symbol_state, 65573, 0x25}, {symbol_state, 65573, 0x29}, {symbol_state, 13, 0x07},
    {symbol_state, 21, 0x01},    {symbol_state, 25, 0x01},    {symbol_state, 32805, 0x01},
    {symbol_state, 65857, 0x03}, {symbol_state, 13, 0x07},    {symbol_state, 21, 0x03},
    {symbol_state, 25, 0x06},    {symbol_state, 16445, 0x03}, {symbol_state, 32805, 0x02},
    {symbol_state, 32809, 0x03}, {symbol_state, 65573, 0x29}, {symbol_state, 65857, 0x03},
    {symbol_state, 5, 0x04},     {symbol_state, 13, 0x08},    {symbol_state, 17, 0x10},
    {symbol_state, 21, 0x03},    {symbol_state, 25, 0x06},    {symbol_state, 65, 0x03},
    {symbol_state, 16449, 0x03}, {symbol_state, 32805, 0x01}, {symbol_state, 32809, 0x03},
    {symbol_state, 65573, 0x29}, {symbol_state, 65857, 0x03}, {symbol_state, 13, 0x09},
    {symbol_state, 21, 0x03},    {symbol_state, 25, 0x07},    {symbol_state, 69, 0x03},
    {symbol_state, 16453, 0x03}, {symbol_state, 32805, 0x02}, {symbol_state, 32809, 0x01},
    {symbol_state, 32813, 0x03}, {symbol_state, 65573, 0x2d}, {symbol_state, 65857, 0x04},
    {symbol_state, 5, 0x03},     {symbol_state, 13, 0x06},    {symbol_state, 17, 0x08},
    {symbol_state, 25, 0x02},    {symbol_state, 61, 0x00},    {symbol_state, 65, 0x00},
    {symbol_state, 16417, 0x00}, {symbol_state, 16445, 0x00}, {symbol_state, 16449, 0x00},
    {symbol_state, 32801, 0x00}, {symbol_state, 65857, 0x07}, {symbol_state, 21, 0x04},
    {symbol_state, 25, 0x04},    {symbol_state, 61, 0x00},    {symbol_state, 65, 0x00},
    {symbol_state, 16417, 0x00}, {symbol_state, 16445, 0x00}, {symbol_state, 16449, 0x00},
    {symbol_state, 32801, 0x00}, {symbol_state, 65857, 0x06}, {symbol_state, 65857, 0x03},
    {symbol_state, 65857, 0x03}, {symbol_state, 13, 0x00},    {symbol_state, 14, 0x10},
    {symbol_state, 21, 0x03},    {symbol_state, 16417, 0x03}, {symbol_state, 32801, 0x03},
    {symbol_state, 32805, 0x03}, {symbol_state, 65857, 0x0c}, {symbol_state, 25, 0x02},
    {symbol_state, 32805, 0x02}, {symbol_state, 65857, 0x0c}, {symbol_state, 5, 0x0c},
    {symbol_state, 13, 0x00},    {symbol_state, 14, 0x08},    {symbol_state, 18, 0x10},
    {symbol_state, 21, 0x01},    {symbol_state, 25, 0x01},    {symbol_state, 8225, 0x03},
    {symbol_state, 24609, 0x01}, {symbol_state, 32805, 0x01}, {symbol_state, 65857, 0x0b},
    {symbol_state, 5, 0x04},     {symbol_state, 13, 0x08},    {symbol_state, 17, 0x10},
    {symbol_state, 21, 0x00},    {symbol_state, 25, 0x06},    {symbol_state, 65, 0x03},
    {symbol_state, 16449, 0x00}, {symbol_state, 32805, 0x01}, {symbol_state, 32809, 0x00},
    {symbol_state, 32813, 0x00}, {symbol_state, 65573, 0x2d}, {symbol_state, 65857, 0x03},
};

// End of reference cases ygqqjntpqg.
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

std::istringstream stream_for(const auto& test) {
    return std::istringstream(
        std::string(reinterpret_cast<const char*>(test.io_data), test.io_size)
    );
}

template <typename Record>
void check_fields(const auto& cases, const auto& changes, auto read) {
    for (const auto& test : cases) {
        auto input = stream_for(test);
        auto record = filled<Record>();
        auto expected = record;
        overlay(expected, test, changes, test.arg_target.buffer);
        OA_CHECK(static_cast<uint8_t>(read(input, record)) == test.result);
        check_record(record, expected);
        OA_CHECK(input.peek() == std::char_traits<char>::eof());
    }
}

template <typename Record>
void check_extension(const auto& cases, const auto& changes, const auto& calls, auto read) {
    for (const auto& test : cases) {
        ImageBuffers buffers;
        auto input = stream_for(test);
        auto record = filled<Record>();
        auto expected = record;
        overlay(expected, test, changes, test.arg_target.buffer);
        OA_CHECK(static_cast<uint8_t>(read(buffers, input, record)) == test.result);
        OA_CHECK(input.peek() == std::char_traits<char>::eof());
        OA_CHECK(test.call_count == 1);
        const auto allocation = calls[test.first_call];
        auto payload = filled<std::array<uint8_t, 10>>();
        overlay(payload, test, changes, allocation.result.buffer);
        // The block includes one extra byte for the terminating zero.
        OA_CHECK(record.payload != 0 && expected.payload != 0);
        if (record.payload) {
            const auto data = buffers.bytes(record.payload);
            OA_CHECK(data.size() == static_cast<std::size_t>(allocation.arguments[0].offset) + 1);
            OA_CHECK(
                data.size() <= payload.size() &&
                std::equal(data.begin(), data.end(), payload.begin())
            );
        }
        expected.payload = record.payload;
        check_record(record, expected);
    }
}

void check_blocks() {
    for (const auto& test : blocks_cases) {
        ImageBuffers buffers;
        auto input = stream_for(test);
        const auto block = render_read_gif_subblocks(buffers, input);
        OA_CHECK(input.peek() == std::char_traits<char>::eof());
        auto expected = filled<std::array<uint8_t, 15>>();
        overlay(expected, test, blocks_changes, test.result.buffer);
        OA_CHECK(block != 0);
        if (!block)
            continue;
        const auto data = buffers.bytes(block);
        for (uint32_t i = 0; i < test.call_count; ++i) {
            const auto call = blocks_calls[test.first_call + i];
            if (call.called == blocks_calls_free_block) {
                OA_CHECK(call.arguments[0].buffer == blocks_first);
                OA_CHECK(buffers.bytes(1).empty());
            } else if (call.result.buffer == test.result.buffer) {
                OA_CHECK(data.size() == static_cast<std::size_t>(call.arguments[0].offset) + 1);
            } else {
                auto first = filled<std::array<uint8_t, 10>>();
                overlay(first, test, blocks_changes, blocks_first);
                OA_CHECK(
                    std::equal(
                        first.begin(), first.begin() + call.arguments[0].offset, expected.begin()
                    )
                );
            }
        }
        OA_CHECK(
            data.size() <= expected.size() && std::equal(data.begin(), data.end(), expected.begin())
        );
    }
    for (const auto& test : counted_cases) {
        GifLzw state{};
        state.block_end = 0x71;
        auto expected = state;
        auto bytes = filled<std::array<uint8_t, 255>>();
        auto payload = bytes;
        overlay(expected, test, counted_changes, counted_state);
        overlay(payload, test, counted_changes, counted_payload);
        auto input = stream_for(test);
        OA_CHECK(render_read_counted_block(state, input, bytes) == test.result);
        OA_CHECK(input.peek() == std::char_traits<char>::eof());
        check_record(state, expected);
        OA_CHECK(bytes == payload);
    }
}

void set_window(GifLzw& state, const auto& test) {
    state.cursor = test.state_cursor;
    state.held = test.state_held;
    state.ended = test.state_ended;
    state.size = test.state_size;
}

void check_dictionary() {
    for (const auto& test : initialize_cases) {
        GifLzw state{};
        set_window(state, test);
        state.prefix[4095] = static_cast<int32_t>(test.state_last_prefix);
        state.prefix[3] = static_cast<int32_t>(test.state_early_prefix);
        state.suffix[0] = static_cast<int32_t>(test.state_first_suffix);
        state.suffix[4] = static_cast<int32_t>(test.state_next_suffix);
        state.suffix[4095] = static_cast<int32_t>(test.state_last_suffix);
        state.top = static_cast<uint32_t>(test.state_top.offset);
        state.block_end = test.state_flag;
        state.first = static_cast<int32_t>(test.state_first);
        state.old = static_cast<int32_t>(test.state_old);
        auto expected = state;
        overlay(expected, test, initialize_changes, initialize_state);
        render_init_lzw(state, test.minimum);
        check_record(state, expected);
    }
    for (const auto& test : read_bits_cases) {
        GifLzw state{};
        set_window(state, test);
        std::memcpy(state.buffer, test.state_buffer, sizeof test.state_buffer);
        auto expected = state;
        overlay(expected, test, read_bits_changes, read_bits_state);
        auto input = stream_for(test);
        OA_CHECK(render_read_gif_bits(state, input, test.width) == test.result);
        check_record(state, expected);
    }
    for (const auto& test : symbol_cases) {
        GifLzw state{};
        set_window(state, test);
        state.prefix[4095] = static_cast<int32_t>(test.state_last_prefix);
        state.suffix[4095] = static_cast<int32_t>(test.state_last_suffix);
        state.top = static_cast<uint32_t>(test.state_top.offset);
        state.block_end = test.state_flag;
        state.first_call = test.state_first_call;
        state.width = test.state_width;
        state.minimum = test.state_minimum;
        state.next_code = test.state_next_code;
        state.limit = test.state_limit;
        state.first = static_cast<int32_t>(test.state_first);
        state.old = static_cast<int32_t>(test.state_old);
        state.clear = static_cast<int32_t>(test.state_clear);
        state.end = static_cast<int32_t>(test.state_end);
        for (unsigned i = 0; i < 8; ++i) {
            state.suffix[i] = static_cast<int32_t>(test.state_symbols[i]);
            state.prefix[i] = static_cast<int32_t>(test.state_prefixes[i]);
        }
        for (unsigned i = 0; i < 3; ++i)
            state.stack[i] = static_cast<int32_t>(test.state_stack[i]);
        std::memcpy(state.buffer, &test.state_codes, sizeof test.state_codes);
        auto expected = state;
        overlay(expected, test, symbol_changes, symbol_state);
        auto input = stream_for(test);
        OA_CHECK(render_decode_lzw(state, input) == test.result);
        check_record(state, expected);
        OA_CHECK(input.tellg() == (test.io_size == 6 ? 6 : 0));
    }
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

void check_samples(
    const ImageBuffers& buffers,
    GifFrame actual,
    GifFrame expected,
    const auto& test,
    const auto& changes,
    int buffer,
    std::size_t size
) {
    OA_CHECK(expected.samples != 0 && actual.samples != 0);
    if (!actual.samples)
        return;
    expected.samples = actual.samples;
    check_record(actual, expected);
    std::array<uint8_t, 40> pixels{};
    overlay(pixels, test, changes, buffer);
    const auto bytes = buffers.bytes(actual.samples);
    OA_CHECK(bytes.size() == size);
    OA_CHECK(
        bytes.size() <= pixels.size() && std::equal(bytes.begin(), bytes.end(), pixels.begin())
    );
}

void check_images() {
    for (const auto& test : image_cases) {
        ImageBuffers buffers;
        Giffile file{};
        file.decoder.top = static_cast<uint32_t>(test.file_stack.offset) - 24;
        file.decoder.size = test.file_size;
        if (test.io_data[0] == 12) {
            for (int i = 0; i < 4096; ++i)
                file.decoder.suffix[i] = i;
        }
        file.begin = buffers.allocate(32);
        file.end = file.begin + static_cast<uint32_t>(test.file_end.offset);
        file.limit = file.begin + static_cast<uint32_t>(test.file_limit.offset);
        GifFrame previous{test.screen_height, test.screen_width, buffers.allocate(40), 0};
        auto prior = buffers.bytes(previous.samples);
        std::fill(prior.begin(), prior.end(), 0x53);
        std::memcpy(buffers.bytes(file.begin).data(), &previous, 16);
        auto expected = file;
        expected.end -= expected.begin;
        overlay(expected, test, image_changes, image_file);
        expected.end += expected.begin;
        GifScreen screen{};
        screen.width = test.screen_width;
        screen.height = test.screen_height;
        screen.background = test.screen_background;
        GifDescriptor descriptor{
            0,
            test.descriptor_left,
            test.descriptor_top,
            test.descriptor_width,
            test.descriptor_height,
            test.descriptor_flags
        };
        GifControl control{
            0, 0, 0, test.control_flags, test.control_delay, test.control_transparent
        };
        GifColour palette[256]{};
        for (unsigned i = 0; i < 4; ++i) {
            const auto* rgb = test.palette_rgb + 3 * i;
            palette[i] = {rgb[0], rgb[1], rgb[2]};
        }
        auto input = stream_for(test);
        OA_CHECK(
            static_cast<uint8_t>(
                render_decode_gif_image(file, buffers, input, palette, descriptor, screen, control)
            ) == test.result
        );
        check_record(file, expected);
        if (test.call_count) {
            const auto allocation = image_calls[test.first_call];
            OA_CHECK(test.call_count == 1 && allocation.result.buffer == image_samples);
            std::array<GifFrame, 2> frames{};
            overlay(frames, test, image_changes, image_frames);
            const auto position = static_cast<uint32_t>(test.file_end.offset / 16);
            if (position)
                check_record(file.frame(buffers, 0), previous);
            check_samples(
                buffers,
                file.frame(buffers, position),
                frames[position],
                test,
                image_changes,
                image_samples,
                static_cast<std::size_t>(allocation.arguments[0].offset)
            );
        }
    }
}

void check_streams() {
    for (const auto& test : read_gif_cases) {
        ImageBuffers buffers;
        Giffile file{};
        file.decoder.top = static_cast<uint32_t>(test.file_stack.offset) - 24;
        file.decoder.size = test.file_size;
        auto expected = file;
        overlay(expected, test, read_gif_changes, read_gif_file);
        auto input = stream_for(test);
        OA_CHECK(static_cast<uint8_t>(render_read_gif(file, buffers, input)) == test.result);
        // Relocate the frame range to the picture store's block handle.
        OA_CHECK((file.begin != 0) == (expected.begin != 0));
        expected.end = expected.end - expected.begin + file.begin;
        expected.limit = expected.limit - expected.begin + file.begin;
        expected.begin = file.begin;
        check_record(file, expected);
        std::array<GifFrame, 2> frames{};
        std::array<GifFrame, 2> grown{};
        overlay(frames, test, read_gif_changes, read_gif_frames);
        overlay(grown, test, read_gif_changes, read_gif_both);
        for (uint32_t i = 0; i < test.call_count; ++i) {
            const auto call = read_gif_calls[test.first_call + i];
            if (call.called == read_gif_calls_free_block) {
                if (call.arguments[0].buffer == read_gif_frames) {
                    check_record(frames[0], grown[0]);
                    OA_CHECK(buffers.bytes(2).empty());
                }
                continue;
            }
            const auto size = static_cast<std::size_t>(call.arguments[0].offset);
            const int buffer = call.result.buffer;
            if (buffer == read_gif_samples || buffer == read_gif_more) {
                const unsigned position = buffer == read_gif_samples ? 0 : 1;
                check_samples(
                    buffers,
                    file.frame(buffers, position),
                    position ? grown[1] : frames[0],
                    test,
                    read_gif_changes,
                    buffer,
                    size
                );
            } else if (buffer == read_gif_frames || buffer == read_gif_both) {
                if (i + 2 == test.call_count && file.begin)
                    OA_CHECK(buffers.bytes(file.begin).size() == size);
            } else {
                // Read each extension separately to inspect the temporary payload.
                std::array<uint8_t, 8> payload{};
                overlay(payload, test, read_gif_changes, buffer);
                auto fields = stream_for(test);
                GifScreen header{};
                OA_CHECK(render_read_gif_screen(fields, header));
                oa::kingdoms::oa_ref32 block = 0;
                while (!block && fields.get() == '!') {
                    const auto label = fields.get();
                    int selected = -1;
                    if (label == 254) {
                        GifComment record{};
                        OA_CHECK(render_read_gif_comment(buffers, fields, record));
                        selected = read_gif_text;
                        block = record.payload;
                    } else if (label == 255) {
                        GifApplication record{};
                        OA_CHECK(render_read_gif_application(buffers, fields, record));
                        selected = read_gif_app;
                        block = record.payload;
                    } else {
                        GifText record{};
                        OA_CHECK(render_read_gif_text(buffers, fields, record));
                        selected = read_gif_plain;
                        block = record.payload;
                    }
                    if (selected != buffer)
                        block = 0;
                }
                OA_CHECK(block != 0);
                if (block) {
                    const auto data = buffers.bytes(block);
                    OA_CHECK(data.size() == size + 1);
                    OA_CHECK(
                        data.size() <= payload.size() &&
                        std::equal(data.begin(), data.end(), payload.begin())
                    );
                }
            }
        }
    }
}

void check_short_input() {
    ImageBuffers buffers;
    Giffile file{};
    std::istringstream empty;
    OA_CHECK(!render_read_gif(file, buffers, empty));
    GifDescriptor descriptor{};
    GifScreen screen{};
    GifControl control{};
    GifText text{};
    GifComment comment{};
    GifApplication app{};
    std::istringstream short_table(std::string(8, '\0') + "\x80\x01");
    OA_CHECK(!render_read_gif_descriptor(short_table, descriptor));
    std::istringstream short_control("abc");
    OA_CHECK(!render_read_gif_control(short_control, control));
    std::istringstream short_comment(
        "\x04"
        "ab"
    );
    OA_CHECK(!render_read_gif_comment(buffers, short_comment, comment));
    OA_CHECK(!render_read_gif_text(buffers, empty, text));
    OA_CHECK(render_read_gif_application(buffers, empty, app));
    uint8_t data[255]{};
    std::istringstream short_block("\x03x");
    OA_CHECK(render_read_counted_block(file.decoder, short_block, data) == -1);
    auto accept = [&](uint16_t width, uint16_t height, uint8_t minimum) {
        screen.width = width;
        screen.height = height;
        std::istringstream input(std::string(1, static_cast<char>(minimum)));
        return render_decode_gif_image(
            file, buffers, input, screen.palette, descriptor, screen, control
        );
    };
    descriptor.width = 0;
    descriptor.height = 1;
    OA_CHECK(!accept(2, 2, 2));
    descriptor.width = 2;
    descriptor.height = 0;
    OA_CHECK(!accept(2, 2, 2));
    descriptor.height = 2;
    OA_CHECK(!accept(1, 2, 2));
    OA_CHECK(!accept(2, 1, 2));
    OA_CHECK(!accept(65535, 65535, 2));
    OA_CHECK(!accept(2, 2, 13));
    OA_CHECK(!file.begin);
}

} // namespace

void check_render_core_06() {
    OA_CHECK(pending_render_core_06().empty());
    check_paths();
    check_cleanup();
    check_playback();
    check_fields<GifScreen>(screen_cases, screen_changes, render_read_gif_screen);
    check_fields<GifDescriptor>(descriptor_cases, descriptor_changes, render_read_gif_descriptor);
    check_fields<GifControl>(control_cases, control_changes, render_read_gif_control);
    check_extension<GifText>(
        plain_text_cases, plain_text_changes, plain_text_calls, render_read_gif_text
    );
    check_extension<GifComment>(
        comment_cases, comment_changes, comment_calls, render_read_gif_comment
    );
    check_extension<GifApplication>(
        application_cases, application_changes, application_calls, render_read_gif_application
    );
    check_blocks();
    check_dictionary();
    check_images();
    check_streams();
    check_short_input();
}
