// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Renderer setup, whole-tile averages, texture constraints and vector lengths.
#include "oa/kingdoms/present/core.hpp"

#include "oa/base/bytes.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::present::core;

// Reference cases, generated: set gsstwjntph, 1 case. Do not edit by hand.
enum BackendBuffer : int8_t { backend_draw };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BackendRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BackendCase {
    BackendRef self{};
    BackendRef result{};
    /// Index into backend_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BackendCase backend_cases[] = {
    {{backend_draw, 0}, {backend_draw, 0}, 0, 48},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BackendChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BackendChange backend_changes[] = {
    {backend_draw, 4, 0x00},  {backend_draw, 5, 0x00},  {backend_draw, 6, 0x00},
    {backend_draw, 7, 0x00},  {backend_draw, 8, 0x00},  {backend_draw, 9, 0x00},
    {backend_draw, 10, 0x00}, {backend_draw, 11, 0x00}, {backend_draw, 12, 0x00},
    {backend_draw, 13, 0x00}, {backend_draw, 14, 0x00}, {backend_draw, 15, 0x00},
    {backend_draw, 16, 0x00}, {backend_draw, 17, 0x00}, {backend_draw, 18, 0x00},
    {backend_draw, 19, 0x00}, {backend_draw, 20, 0x00}, {backend_draw, 21, 0x00},
    {backend_draw, 22, 0x00}, {backend_draw, 23, 0x00}, {backend_draw, 24, 0x00},
    {backend_draw, 25, 0x00}, {backend_draw, 26, 0x00}, {backend_draw, 27, 0x00},
    {backend_draw, 28, 0x00}, {backend_draw, 29, 0x01}, {backend_draw, 30, 0x00},
    {backend_draw, 31, 0x00}, {backend_draw, 32, 0x00}, {backend_draw, 33, 0x00},
    {backend_draw, 34, 0x00}, {backend_draw, 35, 0x00}, {backend_draw, 36, 0x00},
    {backend_draw, 37, 0x00}, {backend_draw, 38, 0x00}, {backend_draw, 39, 0x00},
    {backend_draw, 40, 0x00}, {backend_draw, 41, 0x00}, {backend_draw, 42, 0x00},
    {backend_draw, 43, 0x00}, {backend_draw, 44, 0x00}, {backend_draw, 45, 0x00},
    {backend_draw, 46, 0x00}, {backend_draw, 47, 0x00}, {backend_draw, 48, 0x00},
    {backend_draw, 49, 0x00}, {backend_draw, 50, 0x00}, {backend_draw, 51, 0x00},
};
// End of reference cases gsstwjntph.

// Reference cases, generated: set pjwxpjntrm, 13 cases. Do not edit by hand.
enum ExtentBuffer : int8_t { extent_horizontal, extent_vertical, extent_holder, extent_device };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ExtentRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ExtentCase {
    const char* name{};
    int32_t width{};
    int32_t height{};
    ExtentRef out_width{};
    ExtentRef out_height{};
    /// Index into extent_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into extent_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ExtentCase extent_cases[] = {
    {"software", 38, 17, {extent_horizontal, 0}, {extent_vertical, 0}, 0, 8, 0, 13},
    {"both below minimum", -7, 0, {extent_horizontal, 0}, {extent_vertical, 0}, 8, 8, 13, 17},
    {"at minimum and maximum", 4, 8, {extent_horizontal, 0}, {extent_vertical, 0}, 16, 8, 30, 13},
    {"power of two", 9, 8, {extent_horizontal, 0}, {extent_vertical, 0}, 24, 8, 43, 13},
    {"power from nonpositive", 0, -6, {extent_horizontal, 0}, {extent_vertical, 0}, 32, 8, 56, 13},
    {"square from height", 7, 17, {extent_horizontal, 0}, {extent_vertical, 0}, 40, 8, 69, 13},
    {"square from width then cap",
     23,
     4,
     {extent_horizontal, 0},
     {extent_vertical, 0},
     48,
     8,
     82,
     13},
    {"maximum wins", 5, 1, {extent_horizontal, 0}, {extent_vertical, 0}, 56, 8, 95, 15},
    {"wide", 53, 3, {extent_horizontal, 0}, {extent_vertical, 0}, 64, 8, 110, 13},
    {"tall", 2, 47, {extent_horizontal, 0}, {extent_vertical, 0}, 72, 8, 123, 13},
    {"limits queried again", 2, 1, {extent_horizontal, 0}, {extent_vertical, 0}, 80, 8, 136, 16},
    {"exact powers", 16, 32, {extent_horizontal, 0}, {extent_vertical, 0}, 88, 8, 152, 13},
    {"zero square without a minimum",
     0,
     0,
     {extent_horizontal, 0},
     {extent_vertical, 0},
     96,
     8,
     165,
     13},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ExtentChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ExtentChange extent_changes[] = {
    {extent_horizontal, 0, 0x26}, {extent_horizontal, 1, 0x00}, {extent_horizontal, 2, 0x00},
    {extent_horizontal, 3, 0x00}, {extent_vertical, 0, 0x11},   {extent_vertical, 1, 0x00},
    {extent_vertical, 2, 0x00},   {extent_vertical, 3, 0x00},   {extent_horizontal, 0, 0x04},
    {extent_horizontal, 1, 0x00}, {extent_horizontal, 2, 0x00}, {extent_horizontal, 3, 0x00},
    {extent_vertical, 0, 0x06},   {extent_vertical, 1, 0x00},   {extent_vertical, 2, 0x00},
    {extent_vertical, 3, 0x00},   {extent_horizontal, 0, 0x04}, {extent_horizontal, 1, 0x00},
    {extent_horizontal, 2, 0x00}, {extent_horizontal, 3, 0x00}, {extent_vertical, 0, 0x08},
    {extent_vertical, 1, 0x00},   {extent_vertical, 2, 0x00},   {extent_vertical, 3, 0x00},
    {extent_horizontal, 0, 0x10}, {extent_horizontal, 1, 0x00}, {extent_horizontal, 2, 0x00},
    {extent_horizontal, 3, 0x00}, {extent_vertical, 0, 0x08},   {extent_vertical, 1, 0x00},
    {extent_vertical, 2, 0x00},   {extent_vertical, 3, 0x00},   {extent_horizontal, 0, 0x01},
    {extent_horizontal, 1, 0x00}, {extent_horizontal, 2, 0x00}, {extent_horizontal, 3, 0x00},
    {extent_vertical, 0, 0x01},   {extent_vertical, 1, 0x00},   {extent_vertical, 2, 0x00},
    {extent_vertical, 3, 0x00},   {extent_horizontal, 0, 0x20}, {extent_horizontal, 1, 0x00},
    {extent_horizontal, 2, 0x00}, {extent_horizontal, 3, 0x00}, {extent_vertical, 0, 0x20},
    {extent_vertical, 1, 0x00},   {extent_vertical, 2, 0x00},   {extent_vertical, 3, 0x00},
    {extent_horizontal, 0, 0x0f}, {extent_horizontal, 1, 0x00}, {extent_horizontal, 2, 0x00},
    {extent_horizontal, 3, 0x00}, {extent_vertical, 0, 0x0b},   {extent_vertical, 1, 0x00},
    {extent_vertical, 2, 0x00},   {extent_vertical, 3, 0x00},   {extent_horizontal, 0, 0x0a},
    {extent_horizontal, 1, 0x00}, {extent_horizontal, 2, 0x00}, {extent_horizontal, 3, 0x00},
    {extent_vertical, 0, 0x14},   {extent_vertical, 1, 0x00},   {extent_vertical, 2, 0x00},
    {extent_vertical, 3, 0x00},   {extent_horizontal, 0, 0x35}, {extent_horizontal, 1, 0x00},
    {extent_horizontal, 2, 0x00}, {extent_horizontal, 3, 0x00}, {extent_vertical, 0, 0x18},
    {extent_vertical, 1, 0x00},   {extent_vertical, 2, 0x00},   {extent_vertical, 3, 0x00},
    {extent_horizontal, 0, 0x10}, {extent_horizontal, 1, 0x00}, {extent_horizontal, 2, 0x00},
    {extent_horizontal, 3, 0x00}, {extent_vertical, 0, 0x2f},   {extent_vertical, 1, 0x00},
    {extent_vertical, 2, 0x00},   {extent_vertical, 3, 0x00},   {extent_horizontal, 0, 0x06},
    {extent_horizontal, 1, 0x00}, {extent_horizontal, 2, 0x00}, {extent_horizontal, 3, 0x00},
    {extent_vertical, 0, 0x08},   {extent_vertical, 1, 0x00},   {extent_vertical, 2, 0x00},
    {extent_vertical, 3, 0x00},   {extent_horizontal, 0, 0x10}, {extent_horizontal, 1, 0x00},
    {extent_horizontal, 2, 0x00}, {extent_horizontal, 3, 0x00}, {extent_vertical, 0, 0x20},
    {extent_vertical, 1, 0x00},   {extent_vertical, 2, 0x00},   {extent_vertical, 3, 0x00},
    {extent_horizontal, 0, 0x00}, {extent_horizontal, 1, 0x00}, {extent_horizontal, 2, 0x00},
    {extent_horizontal, 3, 0x00}, {extent_vertical, 0, 0x00},   {extent_vertical, 1, 0x00},
    {extent_vertical, 2, 0x00},   {extent_vertical, 3, 0x00},
};

enum ExtentCalled : uint8_t {
    extent_calls_holder,
    extent_calls_acquire,
    extent_calls_query,
    extent_calls_leave
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ExtentCall {
    ExtentCalled called{};
    uint8_t argument_count{};
    ExtentRef arguments[2]{};
    ExtentRef result{};
};

inline constexpr ExtentCall extent_calls[] = {
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_acquire, 1, {{extent_holder, 0}}, {extent_device, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 1}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 2}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 7}}, {-1, 2147483647}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 8}}, {-1, 2147483647}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 11}}, {-1, 2147483647}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_leave, 1, {{extent_holder, 0}}, {-1, 0}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_acquire, 1, {{extent_holder, 0}}, {extent_device, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 1}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 2}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 4}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 4}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 7}}, {-1, 80}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 4}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 4}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 6}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 6}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 8}}, {-1, 90}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 6}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 6}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 11}}, {-1, 3}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_leave, 1, {{extent_holder, 0}}, {-1, 0}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_acquire, 1, {{extent_holder, 0}}, {extent_device, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 1}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 2}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 4}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 7}}, {-1, 4}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 4}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 8}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 8}}, {-1, 8}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 8}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 11}}, {-1, 2}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_leave, 1, {{extent_holder, 0}}, {-1, 0}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_acquire, 1, {{extent_holder, 0}}, {extent_device, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 1}}, {-1, 256}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 2}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 7}}, {-1, 64}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 8}}, {-1, 64}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 11}}, {-1, 2}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_leave, 1, {{extent_holder, 0}}, {-1, 0}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_acquire, 1, {{extent_holder, 0}}, {extent_device, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 1}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 2}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 7}}, {-1, 64}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 8}}, {-1, 64}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 11}}, {-1, 3}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_leave, 1, {{extent_holder, 0}}, {-1, 0}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_acquire, 1, {{extent_holder, 0}}, {extent_device, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 1}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 2}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 7}}, {-1, 64}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 8}}, {-1, 64}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 11}}, {-1, 1}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_leave, 1, {{extent_holder, 0}}, {-1, 0}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_acquire, 1, {{extent_holder, 0}}, {extent_device, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 1}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 2}}, {-1, 256}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 7}}, {-1, 15}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 7}}, {-1, 15}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 8}}, {-1, 11}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 8}}, {-1, 11}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 11}}, {-1, 3}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_leave, 1, {{extent_holder, 0}}, {-1, 0}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_acquire, 1, {{extent_holder, 0}}, {extent_device, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 1}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 2}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 50}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 50}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 7}}, {-1, 10}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 7}}, {-1, 10}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 55}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 55}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 8}}, {-1, 20}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 8}}, {-1, 20}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 11}}, {-1, 2}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_leave, 1, {{extent_holder, 0}}, {-1, 0}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_acquire, 1, {{extent_holder, 0}}, {extent_device, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 1}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 2}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 7}}, {-1, 64}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 8}}, {-1, 64}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 11}}, {-1, 2}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_leave, 1, {{extent_holder, 0}}, {-1, 0}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_acquire, 1, {{extent_holder, 0}}, {extent_device, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 1}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 2}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 7}}, {-1, 64}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 8}}, {-1, 64}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 11}}, {-1, 2}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_leave, 1, {{extent_holder, 0}}, {-1, 0}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_acquire, 1, {{extent_holder, 0}}, {extent_device, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 1}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 2}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 3}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 4}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 7}}, {-1, 9}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 5}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 6}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 2}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 4}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 8}}, {-1, 3}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 8}}, {-1, 8}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 11}}, {-1, 4}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_leave, 1, {{extent_holder, 0}}, {-1, 0}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_acquire, 1, {{extent_holder, 0}}, {extent_device, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 1}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 2}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 7}}, {-1, 64}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 8}}, {-1, 64}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 11}}, {-1, 2}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_leave, 1, {{extent_holder, 0}}, {-1, 0}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_acquire, 1, {{extent_holder, 0}}, {extent_device, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 1}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 2}}, {-1, 1}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 7}}, {-1, 64}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 9}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 8}}, {-1, 64}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 10}}, {-1, 0}},
    {extent_calls_query, 2, {{extent_device, 0}, {-1, 11}}, {-1, 1}},
    {extent_calls_holder, 0, {}, {extent_holder, 0}},
    {extent_calls_leave, 1, {{extent_holder, 0}}, {-1, 0}},
};
// End of reference cases pjwxpjntrm.

// Reference cases, generated: set ttgjsjgvyj, 2 cases. Do not edit by hand.
enum FactoryBuffer : int8_t { factory_storage };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FactoryRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FactoryCase {
    const char* name{};
    FactoryRef result{};
    /// Index into factory_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into factory_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FactoryCase factory_cases[] = {
    {"one factory", {factory_storage, 0}, 0, 28, 0, 1},
    {"allocation failed", {-1, 0}, 28, 0, 1, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FactoryChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FactoryChange factory_changes[] = {
    {factory_storage, 4, 0x00},  {factory_storage, 5, 0x00},  {factory_storage, 6, 0x00},
    {factory_storage, 7, 0x00},  {factory_storage, 8, 0x00},  {factory_storage, 9, 0x00},
    {factory_storage, 10, 0x00}, {factory_storage, 11, 0x00}, {factory_storage, 12, 0x00},
    {factory_storage, 13, 0x00}, {factory_storage, 14, 0x00}, {factory_storage, 15, 0x00},
    {factory_storage, 16, 0x00}, {factory_storage, 17, 0x00}, {factory_storage, 18, 0x00},
    {factory_storage, 19, 0x00}, {factory_storage, 20, 0x00}, {factory_storage, 21, 0x00},
    {factory_storage, 22, 0x00}, {factory_storage, 23, 0x00}, {factory_storage, 24, 0x00},
    {factory_storage, 25, 0x00}, {factory_storage, 26, 0x00}, {factory_storage, 27, 0x00},
    {factory_storage, 28, 0xff}, {factory_storage, 29, 0xff}, {factory_storage, 30, 0xff},
    {factory_storage, 31, 0xff},
};

enum FactoryCalled : uint8_t { factory_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FactoryCall {
    FactoryCalled called{};
    uint8_t argument_count{};
    FactoryRef arguments[1]{};
    FactoryRef result{};
};

inline constexpr FactoryCall factory_calls[] = {
    {factory_calls_allocate, 1, {{-1, 36}}, {factory_storage, 0}},
    {factory_calls_allocate, 1, {{-1, 36}}, {-1, 0}},
};
// End of reference cases ttgjsjgvyj.

// Reference cases, generated: set zsmxwmgstw, 8 cases. Do not edit by hand.
enum LengthBuffer : int8_t { length_point };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LengthRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LengthCase {
    LengthRef self{};
    /// Bit pattern.
    uint32_t point_x{};
    /// Bit pattern.
    uint32_t point_y{};
    /// Bit pattern.
    uint32_t point_z{};
    /// The 80-bit result's low 64 bits.
    uint64_t result_low{};
    /// Its sign and exponent.
    uint16_t result_high{};
};

inline constexpr LengthCase length_cases[] = {
    {{length_point, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 0x0000000000000000ull, 0u},
    {{length_point, 0}, 0xc0400000u, 0x40800000u, 0x41400000u, 0xd000000000000000ull, 16386u},
    {{length_point, 0}, 0x3f800000u, 0x3f800000u, 0x3f800000u, 0xddb3d742c2655000ull, 16383u},
    {{length_point, 0}, 0x3fc00000u, 0xbe800000u, 0x41880000u, 0x888b043e7c4e2000ull, 16387u},
    {{length_point, 0}, 0x00000001u, 0x00000000u, 0x00000000u, 0x8000000000000000ull, 16234u},
    {{length_point, 0}, 0x7f7fffffu, 0x7f7fffffu, 0x7f7fffffu, 0xddb3d6650e8e1000ull, 16511u},
    {{length_point, 0}, 0x3ccc8bc0u, 0x3cca6e70u, 0x4216b580u, 0x96b5844b09d16800ull, 16388u},
    {{length_point, 0}, 0x4216b580u, 0x3cca6e70u, 0x3ccc8bc0u, 0x96b5844b09d16000ull, 16388u},
};
// End of reference cases zsmxwmgstw.

// Reference cases, generated: set xhzwsmxnqk, 18 cases. Do not edit by hand.
enum TilesBuffer : int8_t { tiles_source, tiles_target };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TilesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TilesCase {
    int32_t format{};
    int32_t sw{};
    int32_t sh{};
    TilesRef src{};
    int32_t width{};
    int32_t height{};
    int32_t pitch{};
    TilesRef dst{};
    uint16_t source_samples[25]{};
    /// Index into tiles_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr TilesCase tiles_cases[] = {
    {1,
     5,
     5,
     {tiles_source, 0},
     2,
     2,
     7,
     {tiles_target, 0},
     {38773u, 52620u, 30457u, 23489u, 46373u, 10264u, 30835u, 40647u, 40793u,
      21567u, 41715u, 50710u, 62461u, 44063u, 57874u, 9725u,  35710u, 62186u,
      18631u, 15125u, 64550u, 51090u, 49302u, 2018u,  34082u},
     0,
     8},
    {1,
     3,
     2,
     {tiles_source, 0},
     3,
     2,
     6,
     {tiles_target, 0},
     {65535u, 0u,     31727u, 32895u, 63519u, 2016u,  33430u, 20758u, 65526u,
      63041u, 65332u, 5642u,  8087u,  62188u, 10711u, 60593u, 30379u, 58866u,
      33505u, 11131u, 1169u,  7393u,  43660u, 49779u, 56835u},
     8,
     12},
    {1,
     6,
     4,
     {tiles_source, 0},
     2,
     1,
     5,
     {tiles_target, 0},
     {45524u, 7335u,  39627u, 58410u, 40860u, 4048u,  56492u, 50477u, 1971u,
      45624u, 50914u, 369u,   18859u, 32899u, 32693u, 65406u, 43385u, 42582u,
      31959u, 41263u, 64478u, 41773u, 333u,   46578u, 29505u},
     20,
     4},
    {2,
     5,
     5,
     {tiles_source, 0},
     2,
     2,
     7,
     {tiles_target, 0},
     {44569u, 7741u,  22573u, 14191u, 52314u, 43884u, 16876u, 43993u, 12871u,
      41307u, 45036u, 60083u, 63466u, 15927u, 51633u, 600u,   13139u, 20378u,
      60546u, 20944u, 25685u, 42230u, 48336u, 53179u, 30610u},
     24,
     8},
    {2,
     3,
     2,
     {tiles_source, 0},
     3,
     2,
     6,
     {tiles_target, 0},
     {65535u, 0u,     31727u, 32895u, 63519u, 2016u,  3744u,  35706u, 44175u,
      17028u, 35783u, 46809u, 24473u, 7919u,  61079u, 27874u, 13011u, 8807u,
      33018u, 26891u, 9274u,  58205u, 21143u, 30057u, 42220u},
     32,
     12},
    {2,
     6,
     4,
     {tiles_source, 0},
     2,
     1,
     5,
     {tiles_target, 0},
     {20585u, 7300u,  48275u, 54787u, 29630u, 55036u, 22300u, 48796u, 19221u,
      22719u, 62759u, 62037u, 61375u, 61307u, 22423u, 56681u, 8964u,  55452u,
      35916u, 57911u, 32384u, 3121u,  59234u, 43580u, 53047u},
     44,
     4},
    {3,
     5,
     5,
     {tiles_source, 0},
     2,
     2,
     7,
     {tiles_target, 0},
     {22160u, 4467u,  493u,   60230u, 58327u, 3996u,  44034u, 59119u, 60803u,
      34326u, 51164u, 59561u, 57939u, 53111u, 16344u, 21767u, 41032u, 58997u,
      62851u, 43304u, 61401u, 11102u, 27996u, 28840u, 22273u},
     48,
     7},
    {3,
     3,
     2,
     {tiles_source, 0},
     3,
     2,
     6,
     {tiles_target, 0},
     {65535u, 0u,     31727u, 32895u, 63519u, 2016u,  33301u, 23059u, 35521u,
      54272u, 15794u, 39843u, 28767u, 35380u, 21433u, 34090u, 38063u, 19904u,
      58878u, 31515u, 19577u, 63118u, 15782u, 31747u, 28393u},
     55,
     12},
    {3,
     6,
     4,
     {tiles_source, 0},
     2,
     1,
     5,
     {tiles_target, 0},
     {51776u, 56150u, 28944u, 37585u, 53416u, 61570u, 52781u, 61649u, 29594u,
      42149u, 49941u, 46243u, 44904u, 49571u, 43077u, 43826u, 12642u, 17265u,
      65054u, 29569u, 29865u, 9537u,  23449u, 40140u, 33634u},
     67,
     4},
    {4,
     5,
     5,
     {tiles_source, 0},
     2,
     2,
     7,
     {tiles_target, 0},
     {28213u, 31302u, 65222u, 32892u, 64729u, 24245u, 30726u, 63659u, 48632u,
      21083u, 28145u, 43093u, 14779u, 5515u,  34263u, 7883u,  29140u, 5107u,
      46328u, 51601u, 43216u, 38829u, 41498u, 42251u, 47321u},
     71,
     4},
    {4,
     3,
     2,
     {tiles_source, 0},
     3,
     2,
     6,
     {tiles_target, 0},
     {65535u, 0u,     31727u, 32895u, 63519u, 2016u,  8559u,  21979u, 57201u,
      18018u, 16065u, 8143u,  11679u, 5809u,  50972u, 56944u, 47071u, 20108u,
      25685u, 45062u, 11909u, 18222u, 7105u,  45576u, 34205u},
     75,
     6},
    {4,
     6,
     4,
     {tiles_source, 0},
     2,
     1,
     5,
     {tiles_target, 0},
     {6319u,  57626u, 3822u,  19035u, 978u,   57770u, 63172u, 29024u, 18926u,
      22245u, 51097u, 31415u, 28708u, 55889u, 43519u, 64950u, 6264u,  15819u,
      24048u, 52109u, 37128u, 41390u, 14218u, 35620u, 20324u},
     81,
     2},
    {5,
     5,
     5,
     {tiles_source, 0},
     2,
     2,
     7,
     {tiles_target, 0},
     {1571u,  31969u, 33590u, 58189u, 18733u, 52049u, 36885u, 9506u,  49747u,
      29080u, 6940u,  64898u, 45695u, 22204u, 23406u, 25753u, 14798u, 13406u,
      38902u, 48219u, 24540u, 31378u, 17307u, 38678u, 56797u},
     83,
     0},
    {1,
     5,
     5,
     {tiles_source, 0},
     2,
     2,
     -7,
     {tiles_target, 9},
     {38773u, 52620u, 30457u, 23489u, 46373u, 10264u, 30835u, 40647u, 40793u,
      21567u, 41715u, 50710u, 62461u, 44063u, 57874u, 9725u,  35710u, 62186u,
      18631u, 15125u, 64550u, 51090u, 49302u, 2018u,  34082u},
     83,
     8},
    {2,
     5,
     5,
     {tiles_source, 0},
     2,
     2,
     -7,
     {tiles_target, 9},
     {44569u, 7741u,  22573u, 14191u, 52314u, 43884u, 16876u, 43993u, 12871u,
      41307u, 45036u, 60083u, 63466u, 15927u, 51633u, 600u,   13139u, 20378u,
      60546u, 20944u, 25685u, 42230u, 48336u, 53179u, 30610u},
     91,
     8},
    {3,
     5,
     5,
     {tiles_source, 0},
     2,
     2,
     -7,
     {tiles_target, 9},
     {22160u, 4467u,  493u,   60230u, 58327u, 3996u,  44034u, 59119u, 60803u,
      34326u, 51164u, 59561u, 57939u, 53111u, 16344u, 21767u, 41032u, 58997u,
      62851u, 43304u, 61401u, 11102u, 27996u, 28840u, 22273u},
     99,
     7},
    {4,
     5,
     5,
     {tiles_source, 0},
     2,
     2,
     -7,
     {tiles_target, 9},
     {28213u, 31302u, 65222u, 32892u, 64729u, 24245u, 30726u, 63659u, 48632u,
      21083u, 28145u, 43093u, 14779u, 5515u,  34263u, 7883u,  29140u, 5107u,
      46328u, 51601u, 43216u, 38829u, 41498u, 42251u, 47321u},
     106,
     4},
    {4,
     2,
     1,
     {tiles_source, 0},
     1,
     1,
     1,
     {tiles_target, 0},
     {769u,   42405u, 42405u, 42405u, 42405u, 42405u, 42405u, 42405u, 42405u,
      42405u, 42405u, 42405u, 42405u, 42405u, 42405u, 42405u, 42405u, 42405u,
      42405u, 42405u, 42405u, 42405u, 42405u, 42405u, 42405u},
     110,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TilesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr TilesChange tiles_changes[] = {
    {tiles_target, 0, 0x53},  {tiles_target, 1, 0x7b},  {tiles_target, 2, 0x2e},
    {tiles_target, 3, 0x7e},  {tiles_target, 7, 0x99},  {tiles_target, 8, 0x84},
    {tiles_target, 9, 0xf3},  {tiles_target, 10, 0xb2}, {tiles_target, 0, 0xff},
    {tiles_target, 1, 0xff},  {tiles_target, 2, 0x00},  {tiles_target, 3, 0x00},
    {tiles_target, 4, 0xef},  {tiles_target, 5, 0x7b},  {tiles_target, 6, 0x7f},
    {tiles_target, 7, 0x80},  {tiles_target, 8, 0x1f},  {tiles_target, 9, 0xf8},
    {tiles_target, 10, 0xe0}, {tiles_target, 11, 0x07}, {tiles_target, 0, 0xcf},
    {tiles_target, 1, 0x83},  {tiles_target, 2, 0x92},  {tiles_target, 3, 0x8c},
    {tiles_target, 0, 0x53},  {tiles_target, 1, 0x2e},  {tiles_target, 2, 0x6f},
    {tiles_target, 3, 0x3a},  {tiles_target, 7, 0x12},  {tiles_target, 8, 0x33},
    {tiles_target, 9, 0x8f},  {tiles_target, 10, 0x5a}, {tiles_target, 0, 0xff},
    {tiles_target, 1, 0x7f},  {tiles_target, 2, 0x00},  {tiles_target, 3, 0x00},
    {tiles_target, 4, 0xef},  {tiles_target, 5, 0x7b},  {tiles_target, 6, 0x7f},
    {tiles_target, 7, 0x00},  {tiles_target, 8, 0x1f},  {tiles_target, 9, 0x78},
    {tiles_target, 10, 0xe0}, {tiles_target, 11, 0x07}, {tiles_target, 0, 0x12},
    {tiles_target, 1, 0x4e},  {tiles_target, 2, 0xf1},  {tiles_target, 3, 0x51},
    {tiles_target, 0, 0x64},  {tiles_target, 1, 0x48},  {tiles_target, 2, 0xa9},
    {tiles_target, 3, 0xa7},  {tiles_target, 7, 0x69},  {tiles_target, 9, 0x64},
    {tiles_target, 10, 0xd7}, {tiles_target, 0, 0xff},  {tiles_target, 1, 0xff},
    {tiles_target, 2, 0x00},  {tiles_target, 3, 0x00},  {tiles_target, 4, 0xef},
    {tiles_target, 5, 0x7b},  {tiles_target, 6, 0x7f},  {tiles_target, 7, 0x80},
    {tiles_target, 8, 0x1f},  {tiles_target, 9, 0xf8},  {tiles_target, 10, 0xe0},
    {tiles_target, 11, 0x07}, {tiles_target, 0, 0x65},  {tiles_target, 1, 0xa7},
    {tiles_target, 2, 0x74},  {tiles_target, 3, 0x84},  {tiles_target, 0, 0x75},
    {tiles_target, 1, 0x6d},  {tiles_target, 7, 0xb8},  {tiles_target, 8, 0x55},
    {tiles_target, 0, 0xff},  {tiles_target, 1, 0xff},  {tiles_target, 2, 0x00},
    {tiles_target, 6, 0x00},  {tiles_target, 7, 0xef},  {tiles_target, 8, 0x7b},
    {tiles_target, 0, 0x6d},  {tiles_target, 1, 0x89},  {tiles_target, 2, 0x99},
    {tiles_target, 3, 0x84},  {tiles_target, 4, 0xf3},  {tiles_target, 5, 0xb2},
    {tiles_target, 9, 0x53},  {tiles_target, 10, 0x7b}, {tiles_target, 11, 0x2e},
    {tiles_target, 12, 0x7e}, {tiles_target, 2, 0x12},  {tiles_target, 3, 0x33},
    {tiles_target, 4, 0x8f},  {tiles_target, 5, 0x5a},  {tiles_target, 9, 0x53},
    {tiles_target, 10, 0x2e}, {tiles_target, 11, 0x6f}, {tiles_target, 12, 0x3a},
    {tiles_target, 2, 0x69},  {tiles_target, 4, 0x64},  {tiles_target, 5, 0xd7},
    {tiles_target, 9, 0x64},  {tiles_target, 10, 0x48}, {tiles_target, 11, 0xa9},
    {tiles_target, 12, 0xa7}, {tiles_target, 2, 0xb8},  {tiles_target, 3, 0x55},
    {tiles_target, 9, 0x75},  {tiles_target, 10, 0x6d}, {tiles_target, 0, 0x02},
};
// End of reference cases xhzwsmxnqk.

constexpr uint8_t fill_byte = 0xa5;

/// Applies only the recorded writes to a copy of the input.
template <class T, class Case, class Changes>
T expected_bytes(T before, const Case& test, const Changes& changes, int buffer) {
    auto bytes = std::bit_cast<std::array<uint8_t, sizeof(T)>>(before);
    for (const auto& change : std::span(changes).subspan(test.first_change, test.change_count)) {
        if (change.buffer == buffer)
            bytes.at(change.offset) = change.value;
    }
    return std::bit_cast<T>(bytes);
}

/// Checks the factory allocation and the platform's initialization of the mode search.
void check_factory() {
    for (const auto& test : factory_cases) {
        const auto& request = factory_calls[test.first_call];
        OA_CHECK(test.call_count == 1);
        OA_CHECK(request.called == factory_calls_allocate && request.argument_count == 1);
        OA_CHECK(request.arguments[0].offset == sizeof(KingdomsRendererFactory));
        KingdomsRendererFactory record{};
        std::memset(&record, fill_byte, sizeof record);
        constexpr oa_ref32 factory_table = 57;
        auto before = record;
        const bool available = request.result.buffer == factory_storage;
        if (available)
            before.calls = factory_table;
        auto expected = expected_bytes(before, test, factory_changes, factory_storage);
        std::span<KingdomsRendererFactory> free_records(&record, available ? 1u : 0u);
        RendererFactoryHooks hooks{};
        hooks.context = &record;
        hooks.initialize = [](void* context, KingdomsRendererFactory& factory) {
            OA_CHECK(context == &factory);
            factory.calls = factory_table;
            factory.mask = 0;
            factory.mode_types = 0;
            factory.mode_names = 0;
            factory.mode_texts = 0;
            factory.mode_flags = 0;
            factory.mode_limit = 0;
            factory.mode_index = -1;
            return &factory;
        };
        auto* result = render_construct_renderer_factory(free_records, hooks);
        OA_CHECK(result == (test.result.buffer == factory_storage ? &record : nullptr));
        OA_CHECK(free_records.empty());
        OA_CHECK(std::memcmp(&record, &expected, sizeof record) == 0);
    }
}

/// Checks the draw table separately from the bytes of its initial state.
void check_backend() {
    for (const auto& test : backend_cases) {
        KingdomsDrawPrefix draw{};
        std::memset(&draw, fill_byte, sizeof draw);
        auto expected = expected_bytes(draw, test, backend_changes, backend_draw);
        expected.calls = 73;
        OA_CHECK(test.self.buffer == backend_draw && test.result.buffer == backend_draw);
        OA_CHECK(DrawBackend::construct(draw, 73) == &draw);
        OA_CHECK(std::memcmp(&draw, &expected, sizeof draw) == 0);
    }
}

/// Checks both the filtered pixels and all the padding, including bottom-up rows.
void check_tiles() {
    for (const auto& test : tiles_cases) {
        std::array<uint8_t, 50> source{};
        for (std::size_t i = 0; i < std::size(test.source_samples); ++i)
            oa::base::bytes::store_le16(source.data() + i * 2, test.source_samples[i]);
        const auto original = source;
        std::array<uint8_t, 20> target{};
        target.fill(fill_byte);
        const auto expected = expected_bytes(target, test, tiles_changes, tiles_target);
        render_average_tiles(
            test.format,
            test.sw,
            test.sh,
            source.data() + test.src.offset,
            test.width,
            test.height,
            test.pitch,
            target.data() + test.dst.offset
        );
        OA_CHECK(target == expected);
        OA_CHECK(source == original);
    }
}

/// Answers the device's requests in sequence and checks ownership on every call.
struct ExtentDevice {
    std::span<const ExtentCall> remaining{};
    KingdomsDrawHolder holder{0, 0, 82};

    /// Consumes one operation, refusing an unexpected call before returning a limit.
    const ExtentCall& next(ExtentCalled operation, uint8_t arguments) {
        if (remaining.empty() || remaining.front().called != operation)
            throw std::runtime_error("unexpected renderer operation");
        const auto& call = remaining.front();
        remaining = remaining.subspan(1);
        OA_CHECK(call.argument_count == arguments);
        return call;
    }

    /// Binds the holder and the device's dimension queries.
    HandlerDrawHooks hooks() {
        HandlerDrawHooks draw{};
        draw.context = this;
        draw.holder = [](void* context) -> KingdomsDrawHolder& {
            auto& device = *static_cast<ExtentDevice*>(context);
            const auto& call = device.next(extent_calls_holder, 0);
            OA_CHECK(call.result.buffer == extent_holder);
            return device.holder;
        };
        draw.acquire = [](void* context, KingdomsDrawHolder& object) {
            auto& device = *static_cast<ExtentDevice*>(context);
            const auto& call = device.next(extent_calls_acquire, 1);
            OA_CHECK(call.arguments[0].buffer == extent_holder && &object == &device.holder);
            OA_CHECK(call.result.buffer == extent_device);
            if (object.use_count++ == 0)
                object.flag = 1;
            return object.backend;
        };
        draw.query_value = [](void* context, oa_ref32 backend, int32_t selector) {
            auto& device = *static_cast<ExtentDevice*>(context);
            const auto& call = device.next(extent_calls_query, 2);
            OA_CHECK(device.holder.flag == 1 && device.holder.use_count == 1);
            OA_CHECK(call.arguments[0].buffer == extent_device && backend == device.holder.backend);
            OA_CHECK(call.arguments[1].offset == selector);
            return static_cast<int32_t>(call.result.offset);
        };
        draw.leave = [](void* context, KingdomsDrawHolder& object) {
            auto& device = *static_cast<ExtentDevice*>(context);
            const auto& call = device.next(extent_calls_leave, 1);
            OA_CHECK(call.arguments[0].buffer == extent_holder && &object == &device.holder);
            if (--object.use_count == 0)
                object.flag = 0;
        };
        return draw;
    }
};

/// Checks the signed size rules and every repeated query.
void check_extents() {
    for (const auto& test : extent_cases) {
        ExtentDevice device{std::span(extent_calls).subspan(test.first_call, test.call_count)};
        int32_t width = static_cast<int32_t>(0xa5a5a5a5u);
        int32_t height = width;
        const auto expected_width =
            expected_bytes(width, test, extent_changes, test.out_width.buffer);
        const auto expected_height =
            expected_bytes(height, test, extent_changes, test.out_height.buffer);
        render_round_surface_extent(device.hooks(), test.width, test.height, width, height);
        OA_CHECK(width == expected_width && height == expected_height);
        OA_CHECK(device.remaining.empty());
        OA_CHECK(device.holder.use_count == 0 && device.holder.flag == 0);
    }
}

/// Compares the positive lengths with the recorded significands and biased exponents.
void check_lengths() {
    for (const auto& test : length_cases) {
        const double length = render_float3_length(
            {std::bit_cast<float>(test.point_x),
             std::bit_cast<float>(test.point_y),
             std::bit_cast<float>(test.point_z)}
        );
        const double expected =
            std::ldexp(static_cast<double>(test.result_low), test.result_high - 16383 - 63);
        OA_CHECK(std::bit_cast<uint64_t>(length) == std::bit_cast<uint64_t>(expected));
    }
}

} // namespace

void check_render_core_14() {
    OA_CHECK(oa::kingdoms::present::core::pending_render_core_14().empty());
    check_factory();
    check_backend();
    check_tiles();
    check_extents();
    check_lengths();
}
