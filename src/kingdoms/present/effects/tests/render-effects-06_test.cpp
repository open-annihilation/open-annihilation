// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Particle motion, list order, renderer operations, palette keys and the intensity grid.
#include "oa/kingdoms/present/effects.hpp"
#include "oa/base/rand15.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <new>
#include <type_traits>
#include <utility>
#include <vector>
#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present::effects;

// Reference cases, generated: set ygwkpzkmqw, 4 cases. Do not edit by hand.
enum AdvanceBuffer : int8_t { advance_p, advance_seq };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AdvanceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AdvanceCase {
    AdvanceRef p_ref{};
    uint16_t p_ticks{};
    uint8_t p_repeat{};
    AdvanceRef p_link{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint16_t seq_ticks{};
    uint8_t result{};
    /// Index into advance_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr AdvanceCase advance_cases[] = {
    {{advance_p, 0}, 0u, 0u, {-1, 0}, 1u, 2u, 7u, 0u, 0, 0},
    {{advance_p, 0}, 2u, 0u, {advance_seq, 0}, 1u, 2u, 7u, 1u, 0, 1},
    {{advance_p, 0}, 1u, 0u, {advance_seq, 0}, 1u, 2u, 7u, 0u, 1, 3},
    {{advance_p, 0}, 1u, 2u, {advance_seq, 0}, 1u, 2u, 7u, 1u, 4, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AdvanceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AdvanceChange advance_changes[] = {
    {advance_p, 34, 0x01},
    {advance_p, 32, 0x01},
    {advance_p, 41, 0x00},
    {advance_p, 43, 0x00},
    {advance_p, 34, 0x07},
};

// End of reference cases ygwkpzkmqw.
// Reference cases, generated: set rpzwqsmmzr, 1 case. Do not edit by hand.
enum BindBuffer : int8_t { bind_p, bind_point, bind_seq };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BindRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BindCase {
    BindRef p_ref{};
    BindRef point_ref{};
    BindRef seq_ref{};
    int32_t point_xyz[3]{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint16_t seq_ticks{};
    BindRef result{};
    /// Index into bind_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BindCase bind_cases[] = {
    {{bind_p, 0},
     {bind_point, 0},
     {bind_seq, 0},
     {11, -23, 3456789},
     2u,
     2u,
     7u,
     {bind_p, 0},
     0,
     21},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BindChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BindChange bind_changes[] = {
    {bind_p, 20, 0x0b}, {bind_p, 21, 0x00}, {bind_p, 22, 0x00}, {bind_p, 23, 0x00},
    {bind_p, 24, 0xe9}, {bind_p, 25, 0xff}, {bind_p, 26, 0xff}, {bind_p, 27, 0xff},
    {bind_p, 28, 0x15}, {bind_p, 29, 0xbf}, {bind_p, 30, 0x34}, {bind_p, 31, 0x00},
    {bind_p, 32, 0x00}, {bind_p, 33, 0x00}, {bind_p, 34, 0x07}, {bind_p, 35, 0x00},
    {bind_p, 36, 0x02}, {bind_p, 40, 0x00}, {bind_p, 41, 0x12}, {bind_p, 42, 0x00},
    {bind_p, 43, 0x38},
};

// End of reference cases rpzwqsmmzr.
// Reference cases, generated: set swzznqvgjy, 4 cases. Do not edit by hand.
enum BurstBuffer : int8_t { burst_em, burst_nodes, burst_point, burst_seq, burst_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BurstRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BurstCase {
    BurstRef em_ref{};
    uint32_t count{};
    BurstRef point_ref{};
    BurstRef seq_ref{};
    int32_t landing{};
    int32_t period{};
    BurstRef em_head{};
    uint32_t em_cap{};
    BurstRef nodes_links[2]{};
    int32_t point_xyz[3]{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint16_t seq_ticks{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    BurstRef world{};
    /// Index into burst_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into burst_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BurstCase burst_cases[] = {
    {{burst_em, 0},
     3u,
     {burst_point, 0},
     {burst_seq, 0},
     76,
     5,
     {burst_nodes, 0},
     2u,
     {{burst_nodes, 0}, {burst_nodes, 0}},
     {11, -23, 3456789},
     1u,
     2u,
     7u,
     0,
     42u,
     {burst_game, 0},
     0,
     61,
     0,
     2},
    {{burst_em, 0},
     1u,
     {burst_point, 0},
     {burst_seq, 0},
     76,
     5,
     {burst_nodes, 0},
     2u,
     {{burst_nodes, 0}, {burst_nodes, 0}},
     {11, -23, 3456789},
     1u,
     2u,
     7u,
     0,
     42u,
     {burst_game, 0},
     61,
     31,
     2,
     1},
    {{burst_em, 0},
     1u,
     {burst_point, 0},
     {burst_seq, 0},
     76,
     5,
     {burst_nodes, 0},
     0u,
     {{burst_nodes, 0}, {burst_nodes, 0}},
     {11, -23, 3456789},
     1u,
     2u,
     7u,
     0,
     42u,
     {burst_game, 0},
     92,
     0,
     3,
     0},
    {{burst_em, 0},
     0u,
     {burst_point, 0},
     {burst_seq, 0},
     76,
     5,
     {burst_nodes, 0},
     2u,
     {{burst_nodes, 0}, {burst_nodes, 0}},
     {11, -23, 3456789},
     1u,
     2u,
     7u,
     0,
     42u,
     {burst_game, 0},
     92,
     0,
     3,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BurstChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BurstChange burst_changes[] = {
    {burst_em, 12, 0x02},     {burst_nodes, 0, 0x38},   {burst_nodes, 4, 0x70},
    {burst_nodes, 56, 0x70},  {burst_nodes, 57, 0x11},  {burst_nodes, 59, 0x38},
    {burst_nodes, 61, 0x11},  {burst_nodes, 63, 0x38},  {burst_nodes, 64, 0x0b},
    {burst_nodes, 66, 0x32},  {burst_nodes, 68, 0xe9},  {burst_nodes, 69, 0xff},
    {burst_nodes, 70, 0xe7},  {burst_nodes, 71, 0x03},  {burst_nodes, 72, 0x15},
    {burst_nodes, 73, 0xbf},  {burst_nodes, 74, 0x66},  {burst_nodes, 77, 0x80},
    {burst_nodes, 78, 0xfd},  {burst_nodes, 79, 0xff},  {burst_nodes, 82, 0xce},
    {burst_nodes, 83, 0xff},  {burst_nodes, 85, 0x80},  {burst_nodes, 86, 0xfd},
    {burst_nodes, 87, 0xff},  {burst_nodes, 90, 0x07},  {burst_nodes, 92, 0x02},
    {burst_nodes, 97, 0x13},  {burst_nodes, 99, 0x38},  {burst_nodes, 100, 0x4c},
    {burst_nodes, 104, 0x2a}, {burst_nodes, 108, 0x05}, {burst_nodes, 113, 0x11},
    {burst_nodes, 115, 0x38}, {burst_nodes, 116, 0x38}, {burst_nodes, 117, 0x11},
    {burst_nodes, 119, 0x38}, {burst_nodes, 120, 0x0b}, {burst_nodes, 122, 0x32},
    {burst_nodes, 124, 0xe9}, {burst_nodes, 125, 0xff}, {burst_nodes, 126, 0xe7},
    {burst_nodes, 127, 0x03}, {burst_nodes, 128, 0x15}, {burst_nodes, 129, 0xbf},
    {burst_nodes, 130, 0x66}, {burst_nodes, 133, 0x80}, {burst_nodes, 134, 0xfd},
    {burst_nodes, 135, 0xff}, {burst_nodes, 138, 0xce}, {burst_nodes, 139, 0xff},
    {burst_nodes, 141, 0x80}, {burst_nodes, 142, 0xfd}, {burst_nodes, 143, 0xff},
    {burst_nodes, 146, 0x07}, {burst_nodes, 148, 0x02}, {burst_nodes, 153, 0x13},
    {burst_nodes, 155, 0x38}, {burst_nodes, 156, 0x4c}, {burst_nodes, 160, 0x2a},
    {burst_nodes, 164, 0x05}, {burst_em, 12, 0x01},     {burst_nodes, 0, 0x38},
    {burst_nodes, 4, 0x38},   {burst_nodes, 57, 0x11},  {burst_nodes, 59, 0x38},
    {burst_nodes, 61, 0x11},  {burst_nodes, 63, 0x38},  {burst_nodes, 64, 0x0b},
    {burst_nodes, 66, 0x32},  {burst_nodes, 68, 0xe9},  {burst_nodes, 69, 0xff},
    {burst_nodes, 70, 0xe7},  {burst_nodes, 71, 0x03},  {burst_nodes, 72, 0x15},
    {burst_nodes, 73, 0xbf},  {burst_nodes, 74, 0x66},  {burst_nodes, 77, 0x80},
    {burst_nodes, 78, 0xfd},  {burst_nodes, 79, 0xff},  {burst_nodes, 82, 0xce},
    {burst_nodes, 83, 0xff},  {burst_nodes, 85, 0x80},  {burst_nodes, 86, 0xfd},
    {burst_nodes, 87, 0xff},  {burst_nodes, 90, 0x07},  {burst_nodes, 92, 0x02},
    {burst_nodes, 97, 0x13},  {burst_nodes, 99, 0x38},  {burst_nodes, 100, 0x4c},
    {burst_nodes, 104, 0x2a}, {burst_nodes, 108, 0x05},
};

enum BurstCalled : uint8_t { burst_calls_node };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BurstCall {
    BurstCalled called{};
    uint8_t argument_count{};
    BurstRef arguments[1]{};
    BurstRef result{};
};

inline constexpr BurstCall burst_calls[] = {
    {burst_calls_node, 1, {{-1, 56}}, {burst_nodes, 56}},
    {burst_calls_node, 1, {{-1, 56}}, {burst_nodes, 112}},
    {burst_calls_node, 1, {{-1, 56}}, {burst_nodes, 56}},
};

// End of reference cases swzznqvgjy.
// Reference cases, generated: set gwwtvnzzjs, 1 case. Do not edit by hand.
enum ConstructBuffer : int8_t { construct_device, construct_effect, construct_nodes };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ConstructRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ConstructCase {
    ConstructRef effect_ref{};
    ConstructRef device_table{};
    ConstructRef nodes_links[2]{};
    ConstructRef result{};
    /// Index into construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into construct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ConstructCase construct_cases[] = {
    {{construct_effect, 0},
     {construct_device, 4},
     {{-1, 0}, {-1, 0}},
     {construct_effect, 0},
     0,
     37,
     0,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ConstructChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ConstructChange construct_changes[] = {
    {construct_effect, 0, 0x00},    {construct_effect, 4, 0x00},    {construct_effect, 8, 0x00},
    {construct_effect, 12, 0x00},   {construct_effect, 16, 0x00},   {construct_effect, 20, 0x00},
    {construct_effect, 24, 0x00},   {construct_effect, 28, 0x00},   {construct_effect, 29, 0x04},
    {construct_effect, 32, 0x00},   {construct_effect, 33, 0x10},   {construct_effect, 36, 0x00},
    {construct_effect, 37, 0xff},   {construct_effect, 38, 0xff},   {construct_effect, 39, 0xff},
    {construct_effect, 40, 0x00},   {construct_effect, 41, 0x00},   {construct_effect, 42, 0x38},
    {construct_effect, 46, 0x00},   {construct_effect, 50, 0x00},   {construct_effect, 54, 0x00},
    {construct_effect, 58, 0x00},   {construct_effect, 1078, 0x00}, {construct_effect, 1082, 0x5f},
    {construct_effect, 1598, 0x00}, {construct_effect, 1602, 0x00}, {construct_effect, 1606, 0x00},
    {construct_effect, 1610, 0x38}, {construct_effect, 1614, 0x00}, {construct_effect, 1615, 0x18},
    {construct_effect, 1617, 0x38}, {construct_effect, 1618, 0x00}, {construct_effect, 1622, 0x00},
    {construct_nodes, 1, 0x18},     {construct_nodes, 3, 0x38},     {construct_nodes, 5, 0x18},
    {construct_nodes, 7, 0x38},
};

enum ConstructCalled : uint8_t {
    construct_calls_holder,
    construct_calls_lock,
    construct_calls_unlock,
    construct_calls_create,
    construct_calls_release,
    construct_calls_upload,
    construct_calls_refresh,
    construct_calls_drop,
    construct_calls_state,
    construct_calls_points,
    construct_calls_allocate
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ConstructCall {
    ConstructCalled called{};
    uint8_t argument_count{};
    ConstructRef arguments[2]{};
    ConstructRef result{};
};

inline constexpr ConstructCall construct_calls[] = {
    {construct_calls_holder, 0, {}, {-1, 99}},
    {construct_calls_lock, 1, {{-1, 99}}, {construct_device, 0}},
    {construct_calls_create, 2, {{construct_device, 0}, {construct_effect, 58}}, {-1, 95}},
    {construct_calls_holder, 0, {}, {-1, 99}},
    {construct_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {construct_calls_allocate, 1, {{-1, 32}}, {construct_nodes, 0}},
};

// End of reference cases gwwtvnzzjs.
// Reference cases, generated: set jmpyxxjtxv, 3 cases. Do not edit by hand.
enum DestroyBuffer : int8_t {
    destroy_device,
    destroy_effect,
    destroy_nodes,
    destroy_list,
    destroy_objects
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DestroyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DestroyCase {
    DestroyRef effect_ref{};
    DestroyRef device_table{};
    uint32_t effect_width{};
    uint32_t effect_height{};
    uint32_t effect_sw{};
    uint32_t effect_sh{};
    uint32_t effect_cap{};
    int32_t effect_start{};
    int32_t effect_fade{};
    uint8_t effect_rise{};
    DestroyRef effect_first{};
    DestroyRef effect_last{};
    DestroyRef effect_limit{};
    uint32_t effect_texture{};
    uint32_t effect_handle{};
    DestroyRef effect_grid{};
    DestroyRef effect_pixels{};
    DestroyRef effect_head{};
    uint32_t effect_count{};
    uint32_t effect_cursor{};
    DestroyRef nodes_links[2]{};
    DestroyRef nodes_back[2]{};
    DestroyRef list_elements[3]{};
    DestroyRef objects_smoke{};
    DestroyRef objects_splash{};
    /// Index into destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DestroyCase destroy_cases[] = {
    {{destroy_effect, 0},
     {destroy_device, 4},
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {destroy_nodes, 0},
     0u,
     0u,
     {{destroy_nodes, 0}, {destroy_nodes, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0},
     {-1, 0},
     0,
     2,
     0,
     4},
    {{destroy_effect, 0},
     {destroy_device, 4},
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     0u,
     {destroy_list, 0},
     {destroy_list, 8},
     {-1, 939530508},
     45u,
     32u,
     {-1, 67},
     {-1, 89},
     {destroy_nodes, 0},
     1u,
     0u,
     {{destroy_nodes, 32}, {destroy_nodes, 32}},
     {{destroy_nodes, 0}, {destroy_nodes, 0}},
     {{-1, 0}, {destroy_objects, 4}, {destroy_objects, 0}},
     {destroy_objects, 8},
     {destroy_objects, 8},
     2,
     13,
     4,
     17},
    {{destroy_effect, 0},
     {destroy_device, 4},
     0u,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     0u,
     {destroy_list, 0},
     {destroy_list, 8},
     {-1, 939530508},
     45u,
     32u,
     {-1, 67},
     {-1, 89},
     {destroy_nodes, 0},
     1u,
     0u,
     {{destroy_nodes, 32}, {destroy_nodes, 32}},
     {{destroy_nodes, 0}, {destroy_nodes, 0}},
     {{destroy_objects, 0}, {destroy_objects, 4}, {destroy_objects, 0}},
     {destroy_objects, 8},
     {destroy_objects, 8},
     15,
     13,
     21,
     18},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DestroyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DestroyChange destroy_changes[] = {
    {destroy_effect, 1615, 0x00}, {destroy_effect, 1617, 0x00}, {destroy_effect, 47, 0x00},
    {destroy_effect, 49, 0x00},   {destroy_effect, 50, 0x00},   {destroy_effect, 51, 0x00},
    {destroy_effect, 53, 0x00},   {destroy_effect, 54, 0x00},   {destroy_effect, 55, 0x00},
    {destroy_effect, 57, 0x00},   {destroy_effect, 1615, 0x00}, {destroy_effect, 1617, 0x00},
    {destroy_effect, 1618, 0x00}, {destroy_nodes, 0, 0x00},     {destroy_nodes, 4, 0x00},
    {destroy_effect, 47, 0x00},   {destroy_effect, 49, 0x00},   {destroy_effect, 50, 0x00},
    {destroy_effect, 51, 0x00},   {destroy_effect, 53, 0x00},   {destroy_effect, 54, 0x00},
    {destroy_effect, 55, 0x00},   {destroy_effect, 57, 0x00},   {destroy_effect, 1615, 0x00},
    {destroy_effect, 1617, 0x00}, {destroy_effect, 1618, 0x00}, {destroy_nodes, 0, 0x00},
    {destroy_nodes, 4, 0x00},
};

enum DestroyCalled : uint8_t {
    destroy_calls_holder,
    destroy_calls_lock,
    destroy_calls_unlock,
    destroy_calls_create,
    destroy_calls_release,
    destroy_calls_upload,
    destroy_calls_refresh,
    destroy_calls_drop,
    destroy_calls_state,
    destroy_calls_points,
    destroy_calls_free,
    destroy_calls_erase,
    destroy_calls_destroy
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DestroyCall {
    DestroyCalled called{};
    uint8_t argument_count{};
    DestroyRef arguments[2]{};
    DestroyRef result{};
};

inline constexpr DestroyCall destroy_calls[] = {
    {destroy_calls_erase, 1, {{-1, 0}}, {-1, 0}},
    {destroy_calls_erase, 1, {{-1, 0}}, {-1, 0}},
    {destroy_calls_erase, 1, {{destroy_nodes, 0}}, {-1, 0}},
    {destroy_calls_erase, 1, {{-1, 0}}, {-1, 0}},
    {destroy_calls_destroy, 2, {{destroy_objects, 4}, {-1, 1}}, {-1, 0}},
    {destroy_calls_erase, 1, {{-1, 67}}, {-1, 0}},
    {destroy_calls_erase, 1, {{-1, 89}}, {-1, 0}},
    {destroy_calls_free, 1, {{-1, 65}}, {-1, 0}},
    {destroy_calls_holder, 0, {}, {-1, 99}},
    {destroy_calls_lock, 1, {{-1, 99}}, {destroy_device, 0}},
    {destroy_calls_drop, 2, {{destroy_device, 0}, {destroy_effect, 1598}}, {-1, 0}},
    {destroy_calls_holder, 0, {}, {-1, 99}},
    {destroy_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {destroy_calls_erase, 1, {{destroy_nodes, 32}}, {-1, 0}},
    {destroy_calls_erase, 1, {{destroy_nodes, 0}}, {-1, 0}},
    {destroy_calls_holder, 0, {}, {-1, 99}},
    {destroy_calls_lock, 1, {{-1, 99}}, {destroy_device, 0}},
    {destroy_calls_release, 2, {{destroy_device, 0}, {destroy_effect, 1082}}, {-1, 0}},
    {destroy_calls_holder, 0, {}, {-1, 99}},
    {destroy_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {destroy_calls_erase, 1, {{destroy_list, 0}}, {-1, 0}},
    {destroy_calls_destroy, 2, {{destroy_objects, 0}, {-1, 1}}, {-1, 0}},
    {destroy_calls_destroy, 2, {{destroy_objects, 4}, {-1, 1}}, {-1, 0}},
    {destroy_calls_erase, 1, {{-1, 67}}, {-1, 0}},
    {destroy_calls_erase, 1, {{-1, 89}}, {-1, 0}},
    {destroy_calls_free, 1, {{-1, 65}}, {-1, 0}},
    {destroy_calls_holder, 0, {}, {-1, 99}},
    {destroy_calls_lock, 1, {{-1, 99}}, {destroy_device, 0}},
    {destroy_calls_drop, 2, {{destroy_device, 0}, {destroy_effect, 1598}}, {-1, 0}},
    {destroy_calls_holder, 0, {}, {-1, 99}},
    {destroy_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {destroy_calls_erase, 1, {{destroy_nodes, 32}}, {-1, 0}},
    {destroy_calls_erase, 1, {{destroy_nodes, 0}}, {-1, 0}},
    {destroy_calls_holder, 0, {}, {-1, 99}},
    {destroy_calls_lock, 1, {{-1, 99}}, {destroy_device, 0}},
    {destroy_calls_release, 2, {{destroy_device, 0}, {destroy_effect, 1082}}, {-1, 0}},
    {destroy_calls_holder, 0, {}, {-1, 99}},
    {destroy_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {destroy_calls_erase, 1, {{destroy_list, 0}}, {-1, 0}},
};

// End of reference cases jmpyxxjtxv.
// Reference cases, generated: set ktjsmkxwgj, 8 cases. Do not edit by hand.
enum DiffuseBuffer : int8_t {
    diffuse_device,
    diffuse_effect,
    diffuse_nodes,
    diffuse_cells,
    diffuse_list
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DiffuseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DiffuseCase {
    DiffuseRef effect_ref{};
    uint8_t refill{};
    DiffuseRef device_table{};
    uint32_t effect_width{};
    uint32_t effect_height{};
    uint32_t effect_sw{};
    uint32_t effect_sh{};
    uint32_t effect_cap{};
    int32_t effect_start{};
    int32_t effect_fade{};
    uint8_t effect_rise{};
    DiffuseRef effect_first{};
    DiffuseRef effect_last{};
    DiffuseRef effect_limit{};
    uint32_t effect_texture{};
    uint32_t effect_handle{};
    DiffuseRef effect_grid{};
    DiffuseRef effect_pixels{};
    DiffuseRef effect_head{};
    uint32_t effect_count{};
    uint32_t effect_cursor{};
    DiffuseRef nodes_links0[2]{};
    DiffuseRef nodes_links1[2]{};
    DiffuseRef nodes_links2[2]{};
    DiffuseRef nodes_links3[2]{};
    DiffuseRef nodes_links4[2]{};
    DiffuseRef nodes_links5[2]{};
    DiffuseRef nodes_links6[2]{};
    int32_t nodes_point1[6]{};
    int32_t nodes_point2[6]{};
    int32_t nodes_point3[6]{};
    int32_t nodes_point4[6]{};
    int32_t nodes_point5[6]{};
    int32_t nodes_point6[6]{};
    uint8_t cells_grid[30]{};
    DiffuseRef list_emitters[2]{};
    DiffuseRef list_tables[2]{};
    uint8_t result{};
    /// Index into diffuse_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into diffuse_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DiffuseCase diffuse_cases[] = {
    {{diffuse_effect, 0},
     0u,
     {diffuse_device, 4},
     5u,
     6u,
     0u,
     0u,
     2u,
     4097,
     -173,
     0u,
     {diffuse_list, 0},
     {diffuse_list, 8},
     {diffuse_list, 8},
     0u,
     38u,
     {diffuse_cells, 0},
     {-1, 0},
     {diffuse_nodes, 0},
     0u,
     1u,
     {{diffuse_nodes, 0}, {diffuse_nodes, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0u,   43u,  86u,  129u, 172u, 215u, 2u,   45u,  88u,  131u, 174u, 217u, 4u,   47u,  90u,
      133u, 176u, 219u, 6u,   49u,  92u,  135u, 178u, 221u, 8u,   51u,  94u,  137u, 180u, 223u},
     {{diffuse_list, 8}, {diffuse_list, 12}},
     {{diffuse_list, 16}, {diffuse_list, 16}},
     0u,
     0,
     8,
     0,
     5},
    {{diffuse_effect, 0},
     0u,
     {diffuse_device, 4},
     5u,
     6u,
     0u,
     0u,
     2u,
     4097,
     -173,
     1u,
     {diffuse_list, 0},
     {diffuse_list, 8},
     {diffuse_list, 8},
     0u,
     38u,
     {diffuse_cells, 0},
     {-1, 0},
     {diffuse_nodes, 0},
     1u,
     1u,
     {{diffuse_nodes, 32}, {diffuse_nodes, 32}},
     {{diffuse_nodes, 0}, {diffuse_nodes, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {128, 384, 106514, 128, 128, -18},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0u,   43u,  86u,  129u, 172u, 215u, 2u,   45u,  88u,  131u, 174u, 217u, 4u,   47u,  90u,
      133u, 176u, 219u, 6u,   49u,  92u,  135u, 178u, 221u, 8u,   51u,  94u,  137u, 180u, 223u},
     {{diffuse_list, 8}, {diffuse_list, 12}},
     {{diffuse_list, 16}, {diffuse_list, 16}},
     1u,
     8,
     14,
     5,
     5},
    {{diffuse_effect, 0},
     0u,
     {diffuse_device, 4},
     5u,
     6u,
     0u,
     0u,
     2u,
     4097,
     -173,
     0u,
     {diffuse_list, 0},
     {diffuse_list, 8},
     {diffuse_list, 8},
     0u,
     38u,
     {diffuse_cells, 0},
     {-1, 0},
     {diffuse_nodes, 0},
     1u,
     1u,
     {{diffuse_nodes, 32}, {diffuse_nodes, 32}},
     {{diffuse_nodes, 0}, {diffuse_nodes, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {256, 256, 1, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0u,   43u,  86u,  129u, 172u, 215u, 2u,   45u,  88u,  131u, 174u, 217u, 4u,   47u,  90u,
      133u, 176u, 219u, 6u,   49u,  92u,  135u, 178u, 221u, 8u,   51u,  94u,  137u, 180u, 223u},
     {{diffuse_list, 8}, {diffuse_list, 12}},
     {{diffuse_list, 16}, {diffuse_list, 16}},
     1u,
     22,
     8,
     10,
     5},
    {{diffuse_effect, 0},
     1u,
     {diffuse_device, 4},
     5u,
     6u,
     0u,
     0u,
     1u,
     4097,
     -173,
     0u,
     {diffuse_list, 0},
     {diffuse_list, 8},
     {diffuse_list, 8},
     0u,
     38u,
     {diffuse_cells, 0},
     {-1, 0},
     {diffuse_nodes, 0},
     0u,
     0u,
     {{diffuse_nodes, 0}, {diffuse_nodes, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0u,   43u,  86u,  129u, 172u, 215u, 2u,   45u,  88u,  131u, 174u, 217u, 4u,   47u,  90u,
      133u, 176u, 219u, 6u,   49u,  92u,  135u, 178u, 221u, 8u,   51u,  94u,  137u, 180u, 223u},
     {{diffuse_list, 8}, {diffuse_list, 12}},
     {{diffuse_list, 16}, {diffuse_list, 16}},
     1u,
     30,
     28,
     15,
     8},
    {{diffuse_effect, 0},
     1u,
     {diffuse_device, 4},
     5u,
     6u,
     0u,
     0u,
     2u,
     4097,
     -173,
     0u,
     {diffuse_list, 0},
     {diffuse_list, 8},
     {diffuse_list, 8},
     0u,
     38u,
     {diffuse_cells, 0},
     {-1, 0},
     {diffuse_nodes, 0},
     0u,
     0u,
     {{diffuse_nodes, 0}, {diffuse_nodes, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0u,   43u,  86u,  129u, 172u, 215u, 2u,   45u,  88u,  131u, 174u, 217u, 4u,   47u,  90u,
      133u, 176u, 219u, 6u,   49u,  92u,  135u, 178u, 221u, 8u,   51u,  94u,  137u, 180u, 223u},
     {{diffuse_list, 8}, {diffuse_list, 12}},
     {{diffuse_list, 16}, {diffuse_list, 16}},
     1u,
     58,
     27,
     23,
     9},
    {{diffuse_effect, 0},
     1u,
     {diffuse_device, 4},
     5u,
     6u,
     0u,
     0u,
     2u,
     4097,
     -173,
     1u,
     {diffuse_list, 0},
     {diffuse_list, 8},
     {diffuse_list, 8},
     0u,
     38u,
     {diffuse_cells, 0},
     {-1, 0},
     {diffuse_nodes, 0},
     0u,
     1u,
     {{diffuse_nodes, 0}, {diffuse_nodes, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0u,   43u,  86u,  129u, 172u, 215u, 2u,   45u,  88u,  131u, 174u, 217u, 4u,   47u,  90u,
      133u, 176u, 219u, 6u,   49u,  92u,  135u, 178u, 221u, 8u,   51u,  94u,  137u, 180u, 223u},
     {{diffuse_list, 8}, {diffuse_list, 12}},
     {{diffuse_list, 16}, {diffuse_list, 16}},
     1u,
     85,
     28,
     32,
     9},
    {{diffuse_effect, 0},
     1u,
     {diffuse_device, 4},
     5u,
     6u,
     0u,
     0u,
     1u,
     4097,
     -173,
     0u,
     {diffuse_list, 0},
     {diffuse_list, 8},
     {diffuse_list, 8},
     0u,
     38u,
     {diffuse_cells, 0},
     {-1, 0},
     {diffuse_nodes, 0},
     1u,
     1u,
     {{diffuse_nodes, 32}, {diffuse_nodes, 32}},
     {{diffuse_nodes, 0}, {diffuse_nodes, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}},
     {128, 384, 106514, 128, 128, -18},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0u,   43u,  86u,  129u, 172u, 215u, 2u,   45u,  88u,  131u, 174u, 217u, 4u,   47u,  90u,
      133u, 176u, 219u, 6u,   49u,  92u,  135u, 178u, 221u, 8u,   51u,  94u,  137u, 180u, 223u},
     {{diffuse_list, 8}, {diffuse_list, 12}},
     {{diffuse_list, 16}, {diffuse_list, 16}},
     1u,
     113,
     13,
     41,
     5},
    {{diffuse_effect, 0},
     0u,
     {diffuse_device, 4},
     5u,
     6u,
     0u,
     0u,
     2u,
     4097,
     -173,
     0u,
     {diffuse_list, 0},
     {diffuse_list, 8},
     {diffuse_list, 8},
     0u,
     38u,
     {diffuse_cells, 0},
     {-1, 0},
     {diffuse_nodes, 0},
     6u,
     1u,
     {{diffuse_nodes, 32}, {diffuse_nodes, 192}},
     {{diffuse_nodes, 64}, {diffuse_nodes, 0}},
     {{diffuse_nodes, 96}, {diffuse_nodes, 32}},
     {{diffuse_nodes, 128}, {diffuse_nodes, 64}},
     {{diffuse_nodes, 160}, {diffuse_nodes, 96}},
     {{diffuse_nodes, 192}, {diffuse_nodes, 128}},
     {{diffuse_nodes, 0}, {diffuse_nodes, 160}},
     {256, 256, 5, 0, 0, -5},
     {255, 256, 1, 0, 0, 0},
     {1024, 256, 2, 0, 0, 0},
     {256, 255, 3, 0, 0, 0},
     {256, 1024, 4, 0, 0, 0},
     {768, 768, 511, 0, 0, 0},
     {0u,   43u,  86u,  129u, 172u, 215u, 2u,   45u,  88u,  131u, 174u, 217u, 4u,   47u,  90u,
      133u, 176u, 219u, 6u,   49u,  92u,  135u, 178u, 221u, 8u,   51u,  94u,  137u, 180u, 223u},
     {{diffuse_list, 8}, {diffuse_list, 12}},
     {{diffuse_list, 16}, {diffuse_list, 16}},
     1u,
     126,
     16,
     46,
     10},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DiffuseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DiffuseChange diffuse_changes[] = {
    {diffuse_cells, 6, 0x62},     {diffuse_cells, 7, 0x55},     {diffuse_cells, 8, 0x6c},
    {diffuse_cells, 11, 0x59},    {diffuse_cells, 12, 0x44},    {diffuse_cells, 13, 0x57},
    {diffuse_cells, 17, 0x5b},    {diffuse_cells, 18, 0x66},    {diffuse_nodes, 40, 0x00},
    {diffuse_nodes, 41, 0x01},    {diffuse_nodes, 44, 0x00},    {diffuse_nodes, 45, 0x02},
    {diffuse_nodes, 48, 0x00},    {diffuse_cells, 6, 0x67},     {diffuse_cells, 7, 0x7f},
    {diffuse_cells, 8, 0x5d},     {diffuse_cells, 11, 0xa0},    {diffuse_cells, 12, 0x66},
    {diffuse_cells, 13, 0x7b},    {diffuse_cells, 16, 0x87},    {diffuse_cells, 17, 0xb2},
    {diffuse_cells, 18, 0x5d},    {diffuse_cells, 6, 0x00},     {diffuse_cells, 7, 0x55},
    {diffuse_cells, 8, 0x6c},     {diffuse_cells, 11, 0x59},    {diffuse_cells, 12, 0x44},
    {diffuse_cells, 13, 0x57},    {diffuse_cells, 17, 0x5b},    {diffuse_cells, 18, 0x66},
    {diffuse_effect, 1618, 0x01}, {diffuse_effect, 1622, 0x01}, {diffuse_nodes, 0, 0x20},
    {diffuse_nodes, 4, 0x20},     {diffuse_nodes, 33, 0x18},    {diffuse_nodes, 35, 0x38},
    {diffuse_nodes, 37, 0x18},    {diffuse_nodes, 39, 0x38},    {diffuse_nodes, 40, 0x03},
    {diffuse_nodes, 41, 0x02},    {diffuse_nodes, 44, 0xff},    {diffuse_nodes, 45, 0x02},
    {diffuse_nodes, 48, 0x01},    {diffuse_nodes, 49, 0x10},    {diffuse_nodes, 52, 0x0a},
    {diffuse_nodes, 56, 0x14},    {diffuse_nodes, 60, 0x53},    {diffuse_nodes, 61, 0xff},
    {diffuse_nodes, 62, 0xff},    {diffuse_nodes, 63, 0xff},    {diffuse_cells, 6, 0x62},
    {diffuse_cells, 7, 0x55},     {diffuse_cells, 8, 0x6c},     {diffuse_cells, 11, 0x59},
    {diffuse_cells, 12, 0x10},    {diffuse_cells, 13, 0x57},    {diffuse_cells, 17, 0x5b},
    {diffuse_cells, 18, 0x66},    {diffuse_effect, 1618, 0x01}, {diffuse_nodes, 0, 0x20},
    {diffuse_nodes, 4, 0x20},     {diffuse_nodes, 33, 0x18},    {diffuse_nodes, 35, 0x38},
    {diffuse_nodes, 37, 0x18},    {diffuse_nodes, 39, 0x38},    {diffuse_nodes, 40, 0x03},
    {diffuse_nodes, 41, 0x02},    {diffuse_nodes, 44, 0xff},    {diffuse_nodes, 45, 0x02},
    {diffuse_nodes, 48, 0x01},    {diffuse_nodes, 49, 0x10},    {diffuse_nodes, 52, 0x0a},
    {diffuse_nodes, 56, 0x14},    {diffuse_nodes, 60, 0x53},    {diffuse_nodes, 61, 0xff},
    {diffuse_nodes, 62, 0xff},    {diffuse_nodes, 63, 0xff},    {diffuse_cells, 6, 0x62},
    {diffuse_cells, 7, 0x55},     {diffuse_cells, 8, 0x6c},     {diffuse_cells, 11, 0x59},
    {diffuse_cells, 12, 0x10},    {diffuse_cells, 13, 0x57},    {diffuse_cells, 17, 0x5b},
    {diffuse_cells, 18, 0x66},    {diffuse_effect, 1618, 0x01}, {diffuse_nodes, 0, 0x20},
    {diffuse_nodes, 4, 0x20},     {diffuse_nodes, 33, 0x18},    {diffuse_nodes, 35, 0x38},
    {diffuse_nodes, 37, 0x18},    {diffuse_nodes, 39, 0x38},    {diffuse_nodes, 40, 0x03},
    {diffuse_nodes, 41, 0x02},    {diffuse_nodes, 44, 0xff},    {diffuse_nodes, 45, 0x02},
    {diffuse_nodes, 48, 0x01},    {diffuse_nodes, 49, 0x10},    {diffuse_nodes, 52, 0x0a},
    {diffuse_nodes, 56, 0x14},    {diffuse_nodes, 60, 0x53},    {diffuse_nodes, 61, 0xff},
    {diffuse_nodes, 62, 0xff},    {diffuse_nodes, 63, 0xff},    {diffuse_cells, 6, 0x67},
    {diffuse_cells, 7, 0x7f},     {diffuse_cells, 8, 0x5d},     {diffuse_cells, 11, 0xa5},
    {diffuse_cells, 12, 0x10},    {diffuse_cells, 13, 0x7b},    {diffuse_cells, 16, 0x87},
    {diffuse_cells, 17, 0xb2},    {diffuse_cells, 18, 0x5d},    {diffuse_nodes, 40, 0x00},
    {diffuse_nodes, 41, 0x01},    {diffuse_nodes, 44, 0x00},    {diffuse_nodes, 45, 0x02},
    {diffuse_nodes, 48, 0x00},    {diffuse_cells, 6, 0x62},     {diffuse_cells, 7, 0x55},
    {diffuse_cells, 8, 0x6c},     {diffuse_cells, 11, 0xa0},    {diffuse_cells, 12, 0x44},
    {diffuse_cells, 13, 0x57},    {diffuse_cells, 17, 0x5b},    {diffuse_cells, 18, 0x66},
    {diffuse_effect, 1618, 0x01}, {diffuse_nodes, 0, 0xc0},     {diffuse_nodes, 48, 0x00},
    {diffuse_nodes, 68, 0x00},    {diffuse_nodes, 100, 0x00},   {diffuse_nodes, 132, 0x00},
    {diffuse_nodes, 164, 0x00},   {diffuse_nodes, 196, 0x00},   {diffuse_cells, 6, 0x62},
    {diffuse_cells, 7, 0x55},     {diffuse_cells, 8, 0x6c},     {diffuse_cells, 11, 0x59},
    {diffuse_cells, 12, 0x44},    {diffuse_cells, 13, 0x57},    {diffuse_cells, 17, 0x5b},
    {diffuse_cells, 18, 0x01},
};

enum DiffuseCalled : uint8_t {
    diffuse_calls_holder,
    diffuse_calls_lock,
    diffuse_calls_unlock,
    diffuse_calls_create,
    diffuse_calls_release,
    diffuse_calls_upload,
    diffuse_calls_refresh,
    diffuse_calls_drop,
    diffuse_calls_state,
    diffuse_calls_points,
    diffuse_calls_allocate,
    diffuse_calls_erase,
    diffuse_calls_due,
    diffuse_calls_emit
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DiffuseCall {
    DiffuseCalled called{};
    uint8_t argument_count{};
    DiffuseRef arguments[2]{};
    DiffuseRef result{};
};

inline constexpr DiffuseCall diffuse_calls[] = {
    {diffuse_calls_holder, 0, {}, {-1, 99}},
    {diffuse_calls_lock, 1, {{-1, 99}}, {diffuse_device, 0}},
    {diffuse_calls_refresh, 2, {{diffuse_device, 0}, {-1, 38}}, {-1, 0}},
    {diffuse_calls_holder, 0, {}, {-1, 99}},
    {diffuse_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {diffuse_calls_holder, 0, {}, {-1, 99}},
    {diffuse_calls_lock, 1, {{-1, 99}}, {diffuse_device, 0}},
    {diffuse_calls_refresh, 2, {{diffuse_device, 0}, {-1, 38}}, {-1, 0}},
    {diffuse_calls_holder, 0, {}, {-1, 99}},
    {diffuse_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {diffuse_calls_holder, 0, {}, {-1, 99}},
    {diffuse_calls_lock, 1, {{-1, 99}}, {diffuse_device, 0}},
    {diffuse_calls_refresh, 2, {{diffuse_device, 0}, {-1, 38}}, {-1, 0}},
    {diffuse_calls_holder, 0, {}, {-1, 99}},
    {diffuse_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {diffuse_calls_due, 1, {{diffuse_list, 8}}, {-1, 257}},
    {diffuse_calls_emit, 2, {{diffuse_list, 8}, {-2, 0}}, {-1, 0}},
    {diffuse_calls_allocate, 1, {{-1, 32}}, {diffuse_nodes, 32}},
    {diffuse_calls_holder, 0, {}, {-1, 99}},
    {diffuse_calls_lock, 1, {{-1, 99}}, {diffuse_device, 0}},
    {diffuse_calls_refresh, 2, {{diffuse_device, 0}, {-1, 38}}, {-1, 0}},
    {diffuse_calls_holder, 0, {}, {-1, 99}},
    {diffuse_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {diffuse_calls_due, 1, {{diffuse_list, 8}}, {-1, 257}},
    {diffuse_calls_emit, 2, {{diffuse_list, 8}, {-2, 0}}, {-1, 0}},
    {diffuse_calls_allocate, 1, {{-1, 32}}, {diffuse_nodes, 32}},
    {diffuse_calls_due, 1, {{diffuse_list, 12}}, {-1, 256}},
    {diffuse_calls_holder, 0, {}, {-1, 99}},
    {diffuse_calls_lock, 1, {{-1, 99}}, {diffuse_device, 0}},
    {diffuse_calls_refresh, 2, {{diffuse_device, 0}, {-1, 38}}, {-1, 0}},
    {diffuse_calls_holder, 0, {}, {-1, 99}},
    {diffuse_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {diffuse_calls_due, 1, {{diffuse_list, 12}}, {-1, 257}},
    {diffuse_calls_emit, 2, {{diffuse_list, 12}, {-2, 0}}, {-1, 0}},
    {diffuse_calls_allocate, 1, {{-1, 32}}, {diffuse_nodes, 32}},
    {diffuse_calls_due, 1, {{diffuse_list, 8}}, {-1, 256}},
    {diffuse_calls_holder, 0, {}, {-1, 99}},
    {diffuse_calls_lock, 1, {{-1, 99}}, {diffuse_device, 0}},
    {diffuse_calls_refresh, 2, {{diffuse_device, 0}, {-1, 38}}, {-1, 0}},
    {diffuse_calls_holder, 0, {}, {-1, 99}},
    {diffuse_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {diffuse_calls_holder, 0, {}, {-1, 99}},
    {diffuse_calls_lock, 1, {{-1, 99}}, {diffuse_device, 0}},
    {diffuse_calls_refresh, 2, {{diffuse_device, 0}, {-1, 38}}, {-1, 0}},
    {diffuse_calls_holder, 0, {}, {-1, 99}},
    {diffuse_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {diffuse_calls_erase, 1, {{diffuse_nodes, 32}}, {-1, 0}},
    {diffuse_calls_erase, 1, {{diffuse_nodes, 64}}, {-1, 0}},
    {diffuse_calls_erase, 1, {{diffuse_nodes, 96}}, {-1, 0}},
    {diffuse_calls_erase, 1, {{diffuse_nodes, 128}}, {-1, 0}},
    {diffuse_calls_erase, 1, {{diffuse_nodes, 160}}, {-1, 0}},
    {diffuse_calls_holder, 0, {}, {-1, 99}},
    {diffuse_calls_lock, 1, {{-1, 99}}, {diffuse_device, 0}},
    {diffuse_calls_refresh, 2, {{diffuse_device, 0}, {-1, 38}}, {-1, 0}},
    {diffuse_calls_holder, 0, {}, {-1, 99}},
    {diffuse_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
};

// End of reference cases ktjsmkxwgj.
// Reference cases, generated: set mwnnjnxkxx, 2 cases. Do not edit by hand.
enum DisposeBuffer : int8_t { dispose_objects };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DisposeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DisposeCase {
    DisposeRef objects_smoke{};
    DisposeRef objects_splash{};
    DisposeRef smoke{};
    DisposeRef splash{};
    uint32_t size_a{};
    uint32_t table_a{};
    uint32_t size_b{};
    uint32_t table_b{};
    uint32_t size_c{};
    uint32_t table_c{};
    bool size_a_written{};
    uint32_t size_a_after{};
    bool table_a_written{};
    uint32_t table_a_after{};
    bool size_b_written{};
    uint32_t size_b_after{};
    bool table_b_written{};
    uint32_t table_b_after{};
    bool size_c_written{};
    uint32_t size_c_after{};
    bool table_c_written{};
    uint32_t table_c_after{};
    /// Index into dispose_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DisposeCase dispose_cases[] = {
    {{dispose_objects, 8},
     {dispose_objects, 8},
     {dispose_objects, 0},
     {dispose_objects, 4},
     6u,
     100u,
     7u,
     0u,
     8u,
     200u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     false,
     0,
     true,
     0u,
     true,
     0u,
     0,
     4},
    {{dispose_objects, 8},
     {dispose_objects, 8},
     {-1, 0},
     {-1, 0},
     6u,
     100u,
     7u,
     0u,
     8u,
     200u,
     true,
     0u,
     true,
     0u,
     true,
     0u,
     false,
     0,
     true,
     0u,
     true,
     0u,
     4,
     2},
};

enum DisposeCalled : uint8_t { dispose_calls_destroy, dispose_calls_free };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DisposeCall {
    DisposeCalled called{};
    uint8_t argument_count{};
    DisposeRef arguments[2]{};
    DisposeRef result{};
};

inline constexpr DisposeCall dispose_calls[] = {
    {dispose_calls_destroy, 2, {{dispose_objects, 4}, {-1, 1}}, {-1, 0}},
    {dispose_calls_destroy, 2, {{dispose_objects, 0}, {-1, 1}}, {-1, 0}},
    {dispose_calls_free, 1, {{-1, 100}}, {-1, 0}},
    {dispose_calls_free, 1, {{-1, 200}}, {-1, 0}},
    {dispose_calls_free, 1, {{-1, 100}}, {-1, 0}},
    {dispose_calls_free, 1, {{-1, 200}}, {-1, 0}},
};

// End of reference cases mwnnjnxkxx.
// Reference cases, generated: set pvxhywhvtw, 3 cases. Do not edit by hand.
enum DuplicateBuffer : int8_t {
    duplicate_device,
    duplicate_effect,
    duplicate_nodes,
    duplicate_source,
    duplicate_cells,
    duplicate_samples,
    duplicate_refs
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DuplicateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DuplicateCase {
    DuplicateRef effect_ref{};
    DuplicateRef source_ref{};
    DuplicateRef device_table{};
    DuplicateRef nodes_links[2]{};
    int32_t source_layout[10]{};
    uint16_t source_flags{};
    DuplicateRef source_begin{};
    DuplicateRef source_end{};
    uint32_t source_red{};
    uint32_t source_blue{};
    uint16_t source_light{};
    uint16_t source_dark{};
    DuplicateRef refs_item{};
    DuplicateRef result{};
    /// Index into duplicate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into duplicate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DuplicateCase duplicate_cases[] = {
    {{duplicate_effect, 0},
     {duplicate_source, 0},
     {duplicate_device, 4},
     {{-1, 0}, {-1, 0}},
     {65, 5, 4, 4, 3, -9, 22, 87, 560, -56},
     257u,
     {-1, 0},
     {-1, 0},
     5u,
     135u,
     201u,
     307u,
     {duplicate_refs, 8},
     {duplicate_effect, 0},
     0,
     82,
     0,
     14},
    {{duplicate_effect, 0},
     {duplicate_source, 0},
     {duplicate_device, 4},
     {{-1, 0}, {-1, 0}},
     {65, 5, 4, 4, 3, -9, 22, 87, 560, -56},
     257u,
     {duplicate_refs, 0},
     {duplicate_refs, 4},
     5u,
     135u,
     201u,
     307u,
     {duplicate_refs, 8},
     {duplicate_effect, 0},
     82,
     92,
     14,
     17},
    {{duplicate_effect, 0},
     {duplicate_source, 0},
     {duplicate_device, 4},
     {{-1, 0}, {-1, 0}},
     {0, 5, 4, 4, 3, -9, 22, 87, 560, -56},
     257u,
     {-1, 0},
     {-1, 0},
     5u,
     135u,
     201u,
     307u,
     {duplicate_refs, 8},
     {duplicate_effect, 0},
     174,
     81,
     31,
     14},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DuplicateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DuplicateChange duplicate_changes[] = {
    {duplicate_effect, 0, 0x43},    {duplicate_effect, 4, 0x05},    {duplicate_effect, 8, 0x04},
    {duplicate_effect, 12, 0x04},   {duplicate_effect, 16, 0x03},   {duplicate_effect, 20, 0xf7},
    {duplicate_effect, 21, 0xff},   {duplicate_effect, 22, 0xff},   {duplicate_effect, 23, 0xff},
    {duplicate_effect, 24, 0x16},   {duplicate_effect, 28, 0x57},   {duplicate_effect, 32, 0x30},
    {duplicate_effect, 33, 0x02},   {duplicate_effect, 36, 0xc8},   {duplicate_effect, 37, 0xff},
    {duplicate_effect, 38, 0xff},   {duplicate_effect, 39, 0xff},   {duplicate_effect, 40, 0x01},
    {duplicate_effect, 41, 0x01},   {duplicate_effect, 42, 0x38},   {duplicate_effect, 58, 0x05},
    {duplicate_effect, 1078, 0x87}, {duplicate_effect, 1082, 0x5f}, {duplicate_effect, 1086, 0xc9},
    {duplicate_effect, 1596, 0x33}, {duplicate_effect, 1597, 0x01}, {duplicate_effect, 1598, 0x2b},
    {duplicate_effect, 1603, 0x20}, {duplicate_effect, 1605, 0x38}, {duplicate_effect, 1607, 0x21},
    {duplicate_effect, 1609, 0x38}, {duplicate_effect, 1610, 0x38}, {duplicate_effect, 1615, 0x18},
    {duplicate_effect, 1617, 0x38}, {duplicate_nodes, 1, 0x18},     {duplicate_nodes, 3, 0x38},
    {duplicate_nodes, 5, 0x18},     {duplicate_nodes, 7, 0x38},     {duplicate_cells, 0, 0x00},
    {duplicate_cells, 1, 0x00},     {duplicate_cells, 2, 0x00},     {duplicate_cells, 3, 0x00},
    {duplicate_cells, 4, 0x00},     {duplicate_cells, 5, 0x00},     {duplicate_cells, 6, 0x00},
    {duplicate_cells, 7, 0x00},     {duplicate_cells, 8, 0x00},     {duplicate_cells, 9, 0x00},
    {duplicate_cells, 10, 0x00},    {duplicate_cells, 11, 0x00},    {duplicate_cells, 12, 0x00},
    {duplicate_cells, 13, 0x00},    {duplicate_cells, 14, 0x00},    {duplicate_cells, 15, 0x00},
    {duplicate_cells, 16, 0x00},    {duplicate_cells, 17, 0x00},    {duplicate_cells, 18, 0x00},
    {duplicate_cells, 19, 0x00},    {duplicate_samples, 0, 0x00},   {duplicate_samples, 1, 0x00},
    {duplicate_samples, 2, 0x00},   {duplicate_samples, 3, 0x00},   {duplicate_samples, 4, 0x00},
    {duplicate_samples, 5, 0x00},   {duplicate_samples, 6, 0x00},   {duplicate_samples, 7, 0x00},
    {duplicate_samples, 8, 0x00},   {duplicate_samples, 9, 0x00},   {duplicate_samples, 10, 0x00},
    {duplicate_samples, 11, 0x00},  {duplicate_samples, 12, 0x00},  {duplicate_samples, 13, 0x00},
    {duplicate_samples, 14, 0x00},  {duplicate_samples, 15, 0x00},  {duplicate_samples, 16, 0x00},
    {duplicate_samples, 17, 0x00},  {duplicate_samples, 18, 0x00},  {duplicate_samples, 19, 0x00},
    {duplicate_samples, 20, 0x00},  {duplicate_samples, 21, 0x00},  {duplicate_samples, 22, 0x00},
    {duplicate_samples, 23, 0x00},  {duplicate_effect, 0, 0x43},    {duplicate_effect, 4, 0x05},
    {duplicate_effect, 8, 0x04},    {duplicate_effect, 12, 0x04},   {duplicate_effect, 16, 0x03},
    {duplicate_effect, 20, 0xf7},   {duplicate_effect, 21, 0xff},   {duplicate_effect, 22, 0xff},
    {duplicate_effect, 23, 0xff},   {duplicate_effect, 24, 0x16},   {duplicate_effect, 28, 0x57},
    {duplicate_effect, 32, 0x30},   {duplicate_effect, 33, 0x02},   {duplicate_effect, 36, 0xc8},
    {duplicate_effect, 37, 0xff},   {duplicate_effect, 38, 0xff},   {duplicate_effect, 39, 0xff},
    {duplicate_effect, 40, 0x01},   {duplicate_effect, 41, 0x01},   {duplicate_effect, 42, 0x38},
    {duplicate_effect, 46, 0x04},   {duplicate_effect, 47, 0x22},   {duplicate_effect, 49, 0x38},
    {duplicate_effect, 50, 0x08},   {duplicate_effect, 51, 0x22},   {duplicate_effect, 53, 0x38},
    {duplicate_effect, 54, 0x08},   {duplicate_effect, 55, 0x22},   {duplicate_effect, 57, 0x38},
    {duplicate_effect, 58, 0x05},   {duplicate_effect, 1078, 0x87}, {duplicate_effect, 1082, 0x5f},
    {duplicate_effect, 1086, 0xc9}, {duplicate_effect, 1596, 0x33}, {duplicate_effect, 1597, 0x01},
    {duplicate_effect, 1598, 0x2b}, {duplicate_effect, 1603, 0x20}, {duplicate_effect, 1605, 0x38},
    {duplicate_effect, 1607, 0x21}, {duplicate_effect, 1609, 0x38}, {duplicate_effect, 1610, 0x38},
    {duplicate_effect, 1615, 0x18}, {duplicate_effect, 1617, 0x38}, {duplicate_nodes, 1, 0x18},
    {duplicate_nodes, 3, 0x38},     {duplicate_nodes, 5, 0x18},     {duplicate_nodes, 7, 0x38},
    {duplicate_cells, 0, 0x00},     {duplicate_cells, 1, 0x00},     {duplicate_cells, 2, 0x00},
    {duplicate_cells, 3, 0x00},     {duplicate_cells, 4, 0x00},     {duplicate_cells, 5, 0x00},
    {duplicate_cells, 6, 0x00},     {duplicate_cells, 7, 0x00},     {duplicate_cells, 8, 0x00},
    {duplicate_cells, 9, 0x00},     {duplicate_cells, 10, 0x00},    {duplicate_cells, 11, 0x00},
    {duplicate_cells, 12, 0x00},    {duplicate_cells, 13, 0x00},    {duplicate_cells, 14, 0x00},
    {duplicate_cells, 15, 0x00},    {duplicate_cells, 16, 0x00},    {duplicate_cells, 17, 0x00},
    {duplicate_cells, 18, 0x00},    {duplicate_cells, 19, 0x00},    {duplicate_samples, 0, 0x00},
    {duplicate_samples, 1, 0x00},   {duplicate_samples, 2, 0x00},   {duplicate_samples, 3, 0x00},
    {duplicate_samples, 4, 0x00},   {duplicate_samples, 5, 0x00},   {duplicate_samples, 6, 0x00},
    {duplicate_samples, 7, 0x00},   {duplicate_samples, 8, 0x00},   {duplicate_samples, 9, 0x00},
    {duplicate_samples, 10, 0x00},  {duplicate_samples, 11, 0x00},  {duplicate_samples, 12, 0x00},
    {duplicate_samples, 13, 0x00},  {duplicate_samples, 14, 0x00},  {duplicate_samples, 15, 0x00},
    {duplicate_samples, 16, 0x00},  {duplicate_samples, 17, 0x00},  {duplicate_samples, 18, 0x00},
    {duplicate_samples, 19, 0x00},  {duplicate_samples, 20, 0x00},  {duplicate_samples, 21, 0x00},
    {duplicate_samples, 22, 0x00},  {duplicate_samples, 23, 0x00},  {duplicate_refs, 4, 0x7c},
    {duplicate_effect, 4, 0x05},    {duplicate_effect, 8, 0x04},    {duplicate_effect, 12, 0x04},
    {duplicate_effect, 16, 0x03},   {duplicate_effect, 20, 0xf7},   {duplicate_effect, 21, 0xff},
    {duplicate_effect, 22, 0xff},   {duplicate_effect, 23, 0xff},   {duplicate_effect, 24, 0x16},
    {duplicate_effect, 28, 0x57},   {duplicate_effect, 32, 0x30},   {duplicate_effect, 33, 0x02},
    {duplicate_effect, 36, 0xc8},   {duplicate_effect, 37, 0xff},   {duplicate_effect, 38, 0xff},
    {duplicate_effect, 39, 0xff},   {duplicate_effect, 40, 0x01},   {duplicate_effect, 41, 0x01},
    {duplicate_effect, 42, 0x38},   {duplicate_effect, 58, 0x05},   {duplicate_effect, 1078, 0x87},
    {duplicate_effect, 1082, 0x5f}, {duplicate_effect, 1086, 0xc9}, {duplicate_effect, 1596, 0x33},
    {duplicate_effect, 1597, 0x01}, {duplicate_effect, 1598, 0x2b}, {duplicate_effect, 1603, 0x20},
    {duplicate_effect, 1605, 0x38}, {duplicate_effect, 1607, 0x21}, {duplicate_effect, 1609, 0x38},
    {duplicate_effect, 1610, 0x38}, {duplicate_effect, 1615, 0x18}, {duplicate_effect, 1617, 0x38},
    {duplicate_nodes, 1, 0x18},     {duplicate_nodes, 3, 0x38},     {duplicate_nodes, 5, 0x18},
    {duplicate_nodes, 7, 0x38},     {duplicate_cells, 0, 0x00},     {duplicate_cells, 1, 0x00},
    {duplicate_cells, 2, 0x00},     {duplicate_cells, 3, 0x00},     {duplicate_cells, 4, 0x00},
    {duplicate_cells, 5, 0x00},     {duplicate_cells, 6, 0x00},     {duplicate_cells, 7, 0x00},
    {duplicate_cells, 8, 0x00},     {duplicate_cells, 9, 0x00},     {duplicate_cells, 10, 0x00},
    {duplicate_cells, 11, 0x00},    {duplicate_cells, 12, 0x00},    {duplicate_cells, 13, 0x00},
    {duplicate_cells, 14, 0x00},    {duplicate_cells, 15, 0x00},    {duplicate_cells, 16, 0x00},
    {duplicate_cells, 17, 0x00},    {duplicate_cells, 18, 0x00},    {duplicate_cells, 19, 0x00},
    {duplicate_samples, 0, 0x00},   {duplicate_samples, 1, 0x00},   {duplicate_samples, 2, 0x00},
    {duplicate_samples, 3, 0x00},   {duplicate_samples, 4, 0x00},   {duplicate_samples, 5, 0x00},
    {duplicate_samples, 6, 0x00},   {duplicate_samples, 7, 0x00},   {duplicate_samples, 8, 0x00},
    {duplicate_samples, 9, 0x00},   {duplicate_samples, 10, 0x00},  {duplicate_samples, 11, 0x00},
    {duplicate_samples, 12, 0x00},  {duplicate_samples, 13, 0x00},  {duplicate_samples, 14, 0x00},
    {duplicate_samples, 15, 0x00},  {duplicate_samples, 16, 0x00},  {duplicate_samples, 17, 0x00},
    {duplicate_samples, 18, 0x00},  {duplicate_samples, 19, 0x00},  {duplicate_samples, 20, 0x00},
    {duplicate_samples, 21, 0x00},  {duplicate_samples, 22, 0x00},  {duplicate_samples, 23, 0x00},
};

enum DuplicateCalled : uint8_t {
    duplicate_calls_holder,
    duplicate_calls_lock,
    duplicate_calls_unlock,
    duplicate_calls_create,
    duplicate_calls_release,
    duplicate_calls_upload,
    duplicate_calls_refresh,
    duplicate_calls_drop,
    duplicate_calls_state,
    duplicate_calls_points,
    duplicate_calls_allocate,
    duplicate_calls_name,
    duplicate_calls_clone,
    duplicate_calls_erase
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DuplicateCall {
    DuplicateCalled called{};
    uint8_t argument_count{};
    DuplicateRef arguments[6]{};
    DuplicateRef result{};
};

inline constexpr DuplicateCall duplicate_calls[] = {
    {duplicate_calls_holder, 0, {}, {-1, 99}},
    {duplicate_calls_lock, 1, {{-1, 99}}, {duplicate_device, 0}},
    {duplicate_calls_create, 2, {{duplicate_device, 0}, {duplicate_effect, 58}}, {-1, 95}},
    {duplicate_calls_holder, 0, {}, {-1, 99}},
    {duplicate_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {duplicate_calls_allocate, 1, {{-1, 32}}, {duplicate_nodes, 0}},
    {duplicate_calls_name, 1, {{-1, 65}}, {-1, 67}},
    {duplicate_calls_allocate, 1, {{-1, 20}}, {duplicate_cells, 0}},
    {duplicate_calls_allocate, 1, {{-1, 24}}, {duplicate_samples, 0}},
    {duplicate_calls_holder, 0, {}, {-1, 99}},
    {duplicate_calls_lock, 1, {{-1, 99}}, {duplicate_device, 0}},
    {duplicate_calls_upload,
     6,
     {{duplicate_device, 0}, {-1, 3}, {-1, 4}, {-1, 3}, {duplicate_samples, 0}, {-1, 0}},
     {-1, 43}},
    {duplicate_calls_holder, 0, {}, {-1, 99}},
    {duplicate_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {duplicate_calls_holder, 0, {}, {-1, 99}},
    {duplicate_calls_lock, 1, {{-1, 99}}, {duplicate_device, 0}},
    {duplicate_calls_create, 2, {{duplicate_device, 0}, {duplicate_effect, 58}}, {-1, 95}},
    {duplicate_calls_holder, 0, {}, {-1, 99}},
    {duplicate_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {duplicate_calls_allocate, 1, {{-1, 32}}, {duplicate_nodes, 0}},
    {duplicate_calls_name, 1, {{-1, 65}}, {-1, 67}},
    {duplicate_calls_clone,
     3,
     {{duplicate_effect, 0}, {duplicate_refs, 12}, {duplicate_refs, 8}},
     {-1, 124}},
    {duplicate_calls_allocate, 1, {{-1, 4}}, {duplicate_refs, 4}},
    {duplicate_calls_erase, 1, {{-1, 0}}, {-1, 0}},
    {duplicate_calls_allocate, 1, {{-1, 20}}, {duplicate_cells, 0}},
    {duplicate_calls_allocate, 1, {{-1, 24}}, {duplicate_samples, 0}},
    {duplicate_calls_holder, 0, {}, {-1, 99}},
    {duplicate_calls_lock, 1, {{-1, 99}}, {duplicate_device, 0}},
    {duplicate_calls_upload,
     6,
     {{duplicate_device, 0}, {-1, 3}, {-1, 4}, {-1, 3}, {duplicate_samples, 0}, {-1, 0}},
     {-1, 43}},
    {duplicate_calls_holder, 0, {}, {-1, 99}},
    {duplicate_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {duplicate_calls_holder, 0, {}, {-1, 99}},
    {duplicate_calls_lock, 1, {{-1, 99}}, {duplicate_device, 0}},
    {duplicate_calls_create, 2, {{duplicate_device, 0}, {duplicate_effect, 58}}, {-1, 95}},
    {duplicate_calls_holder, 0, {}, {-1, 99}},
    {duplicate_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {duplicate_calls_allocate, 1, {{-1, 32}}, {duplicate_nodes, 0}},
    {duplicate_calls_name, 1, {{-1, 0}}, {-1, 0}},
    {duplicate_calls_allocate, 1, {{-1, 20}}, {duplicate_cells, 0}},
    {duplicate_calls_allocate, 1, {{-1, 24}}, {duplicate_samples, 0}},
    {duplicate_calls_holder, 0, {}, {-1, 99}},
    {duplicate_calls_lock, 1, {{-1, 99}}, {duplicate_device, 0}},
    {duplicate_calls_upload,
     6,
     {{duplicate_device, 0}, {-1, 3}, {-1, 4}, {-1, 3}, {duplicate_samples, 0}, {-1, 0}},
     {-1, 43}},
    {duplicate_calls_holder, 0, {}, {-1, 99}},
    {duplicate_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
};

// End of reference cases pvxhywhvtw.
// Reference cases, generated: set qxwnrthwzz, 4 cases. Do not edit by hand.
enum FillBuffer : int8_t { fill_em, fill_nodes, fill_point, fill_seq };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FillRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FillCase {
    FillRef em_ref{};
    uint32_t count{};
    FillRef point_ref{};
    FillRef seq_ref{};
    FillRef em_head{};
    uint32_t em_cap{};
    FillRef nodes_links[2]{};
    int32_t point_xyz[3]{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint16_t seq_ticks{};
    /// Index into fill_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fill_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FillCase fill_cases[] = {
    {{fill_em, 0},
     3u,
     {fill_point, 0},
     {fill_seq, 0},
     {fill_nodes, 0},
     2u,
     {{fill_nodes, 0}, {fill_nodes, 0}},
     {11, -23, 3456789},
     1u,
     2u,
     7u,
     0,
     37,
     0,
     2},
    {{fill_em, 0},
     1u,
     {fill_point, 0},
     {fill_seq, 0},
     {fill_nodes, 0},
     2u,
     {{fill_nodes, 0}, {fill_nodes, 0}},
     {11, -23, 3456789},
     1u,
     2u,
     7u,
     37,
     19,
     2,
     1},
    {{fill_em, 0},
     1u,
     {fill_point, 0},
     {fill_seq, 0},
     {fill_nodes, 0},
     0u,
     {{fill_nodes, 0}, {fill_nodes, 0}},
     {11, -23, 3456789},
     1u,
     2u,
     7u,
     56,
     0,
     3,
     0},
    {{fill_em, 0},
     0u,
     {fill_point, 0},
     {fill_seq, 0},
     {fill_nodes, 0},
     2u,
     {{fill_nodes, 0}, {fill_nodes, 0}},
     {11, -23, 3456789},
     1u,
     2u,
     7u,
     56,
     0,
     3,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FillChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FillChange fill_changes[] = {
    {fill_em, 12, 0x02},     {fill_nodes, 0, 0x34},   {fill_nodes, 4, 0x68},
    {fill_nodes, 52, 0x68},  {fill_nodes, 53, 0x11},  {fill_nodes, 55, 0x38},
    {fill_nodes, 57, 0x11},  {fill_nodes, 59, 0x38},  {fill_nodes, 80, 0x0b},
    {fill_nodes, 84, 0xe9},  {fill_nodes, 85, 0xff},  {fill_nodes, 86, 0xff},
    {fill_nodes, 87, 0xff},  {fill_nodes, 88, 0x15},  {fill_nodes, 89, 0xbf},
    {fill_nodes, 90, 0x34},  {fill_nodes, 94, 0x07},  {fill_nodes, 96, 0x02},
    {fill_nodes, 101, 0x13}, {fill_nodes, 103, 0x38}, {fill_nodes, 105, 0x11},
    {fill_nodes, 107, 0x38}, {fill_nodes, 108, 0x34}, {fill_nodes, 109, 0x11},
    {fill_nodes, 111, 0x38}, {fill_nodes, 132, 0x0b}, {fill_nodes, 136, 0xe9},
    {fill_nodes, 137, 0xff}, {fill_nodes, 138, 0xff}, {fill_nodes, 139, 0xff},
    {fill_nodes, 140, 0x15}, {fill_nodes, 141, 0xbf}, {fill_nodes, 142, 0x34},
    {fill_nodes, 146, 0x07}, {fill_nodes, 148, 0x02}, {fill_nodes, 153, 0x13},
    {fill_nodes, 155, 0x38}, {fill_em, 12, 0x01},     {fill_nodes, 0, 0x34},
    {fill_nodes, 4, 0x34},   {fill_nodes, 53, 0x11},  {fill_nodes, 55, 0x38},
    {fill_nodes, 57, 0x11},  {fill_nodes, 59, 0x38},  {fill_nodes, 80, 0x0b},
    {fill_nodes, 84, 0xe9},  {fill_nodes, 85, 0xff},  {fill_nodes, 86, 0xff},
    {fill_nodes, 87, 0xff},  {fill_nodes, 88, 0x15},  {fill_nodes, 89, 0xbf},
    {fill_nodes, 90, 0x34},  {fill_nodes, 94, 0x07},  {fill_nodes, 96, 0x02},
    {fill_nodes, 101, 0x13}, {fill_nodes, 103, 0x38},
};

enum FillCalled : uint8_t { fill_calls_node };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FillCall {
    FillCalled called{};
    uint8_t argument_count{};
    FillRef arguments[1]{};
    FillRef result{};
};

inline constexpr FillCall fill_calls[] = {
    {fill_calls_node, 1, {{-1, 52}}, {fill_nodes, 52}},
    {fill_calls_node, 1, {{-1, 52}}, {fill_nodes, 104}},
    {fill_calls_node, 1, {{-1, 52}}, {fill_nodes, 52}},
};

// End of reference cases qxwnrthwzz.
// Reference cases, generated: set typrqrnzqk, 7 cases. Do not edit by hand.
enum GravityBuffer : int8_t { gravity_p, gravity_seq, gravity_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GravityRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GravityCase {
    const char* name{};
    GravityRef p_ref{};
    int32_t p_xyz[3]{};
    int32_t p_speed[3]{};
    uint16_t p_ticks{};
    GravityRef p_link{};
    uint32_t p_landing{};
    uint32_t p_due{};
    int32_t p_period{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint16_t seq_ticks{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    GravityRef world{};
    uint32_t smoker{};
    uint8_t result{};
    bool smoker_written{};
    uint32_t smoker_after{};
    /// Index into gravity_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into gravity_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GravityCase gravity_cases[] = {
    {"case 0",
     {gravity_p, 0},
     {12, 65551, 56},
     {13, -65536, 4},
     2u,
     {gravity_seq, 0},
     57u,
     56u,
     4,
     1u,
     2u,
     7u,
     19,
     56u,
     {gravity_game, 0},
     71u,
     1u,
     false,
     0,
     0,
     8,
     0,
     1},
    {"case 1",
     {gravity_p, 0},
     {12, 15, 56},
     {13, -65536, 4},
     2u,
     {gravity_seq, 0},
     57u,
     56u,
     4,
     1u,
     2u,
     7u,
     19,
     56u,
     {gravity_game, 0},
     71u,
     0u,
     false,
     0,
     8,
     7,
     1,
     1},
    {"case 2",
     {gravity_p, 0},
     {12, -196593, 56},
     {13, -65536, 4},
     2u,
     {gravity_seq, 0},
     57u,
     56u,
     4,
     1u,
     2u,
     7u,
     19,
     56u,
     {gravity_game, 0},
     71u,
     0u,
     false,
     0,
     15,
     6,
     2,
     1},
    {"case 3",
     {gravity_p, 0},
     {12, 196623, 56},
     {13, -65536, 4},
     2u,
     {gravity_seq, 0},
     57u,
     57u,
     4,
     1u,
     2u,
     7u,
     19,
     56u,
     {gravity_game, 0},
     71u,
     1u,
     false,
     0,
     21,
     7,
     3,
     0},
    {"case 4",
     {gravity_p, 0},
     {12, 196623, 56},
     {13, -65536, 4},
     2u,
     {gravity_seq, 0},
     57u,
     4294967295u,
     3,
     1u,
     2u,
     7u,
     19,
     56u,
     {gravity_game, 0},
     71u,
     1u,
     false,
     0,
     28,
     7,
     3,
     0},
    {"case 5",
     {gravity_p, 0},
     {12, 196623, 56},
     {13, -65536, 4},
     2u,
     {gravity_seq, 0},
     57u,
     0u,
     -1,
     1u,
     2u,
     7u,
     19,
     56u,
     {gravity_game, 0},
     71u,
     1u,
     false,
     0,
     35,
     11,
     3,
     1},
    {"no landing effect",
     {gravity_p, 0},
     {12, 15, 56},
     {13, -65536, 4},
     2u,
     {gravity_seq, 0},
     4294967295u,
     56u,
     4,
     1u,
     2u,
     7u,
     19,
     56u,
     {gravity_game, 0},
     71u,
     0u,
     false,
     0,
     46,
     7,
     4,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GravityChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr GravityChange gravity_changes[] = {
    {gravity_p, 0, 0x19},  {gravity_p, 6, 0x00},  {gravity_p, 8, 0x3c},  {gravity_p, 16, 0xed},
    {gravity_p, 17, 0xff}, {gravity_p, 18, 0xfe}, {gravity_p, 26, 0x01}, {gravity_p, 40, 0x3c},
    {gravity_p, 0, 0x19},  {gravity_p, 6, 0xff},  {gravity_p, 7, 0xff},  {gravity_p, 8, 0x3c},
    {gravity_p, 16, 0xed}, {gravity_p, 17, 0xff}, {gravity_p, 18, 0xfe}, {gravity_p, 0, 0x19},
    {gravity_p, 6, 0xff},  {gravity_p, 8, 0x3c},  {gravity_p, 16, 0xed}, {gravity_p, 17, 0xff},
    {gravity_p, 18, 0xfe}, {gravity_p, 0, 0x19},  {gravity_p, 6, 0x02},  {gravity_p, 8, 0x3c},
    {gravity_p, 16, 0xed}, {gravity_p, 17, 0xff}, {gravity_p, 18, 0xfe}, {gravity_p, 26, 0x01},
    {gravity_p, 0, 0x19},  {gravity_p, 6, 0x02},  {gravity_p, 8, 0x3c},  {gravity_p, 16, 0xed},
    {gravity_p, 17, 0xff}, {gravity_p, 18, 0xfe}, {gravity_p, 26, 0x01}, {gravity_p, 0, 0x19},
    {gravity_p, 6, 0x02},  {gravity_p, 8, 0x3c},  {gravity_p, 16, 0xed}, {gravity_p, 17, 0xff},
    {gravity_p, 18, 0xfe}, {gravity_p, 26, 0x01}, {gravity_p, 40, 0xff}, {gravity_p, 41, 0xff},
    {gravity_p, 42, 0xff}, {gravity_p, 43, 0xff}, {gravity_p, 0, 0x19},  {gravity_p, 6, 0xff},
    {gravity_p, 7, 0xff},  {gravity_p, 8, 0x3c},  {gravity_p, 16, 0xed}, {gravity_p, 17, 0xff},
    {gravity_p, 18, 0xfe},
};

enum GravityCalled : uint8_t { gravity_calls_smoke, gravity_calls_land };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GravityCall {
    GravityCalled called{};
    uint8_t argument_count{};
    GravityRef arguments[6]{};
    GravityRef result{};
};

inline constexpr GravityCall gravity_calls[] = {
    {gravity_calls_smoke,
     6,
     {{-1, 71}, {-1, 1}, {gravity_p, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {gravity_calls_land, 3, {{gravity_p, 0}, {-1, 57}, {-1, 4294967295}}, {-1, 0}},
    {gravity_calls_land, 3, {{gravity_p, 0}, {-1, 57}, {-1, 4294967295}}, {-1, 0}},
    {gravity_calls_smoke,
     6,
     {{-1, 71}, {-1, 1}, {gravity_p, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {gravity_calls_land, 3, {{gravity_p, 0}, {-1, 4294967295}, {-1, 4294967295}}, {-1, 0}},
};

// End of reference cases typrqrnzqk.
// Reference cases, generated: set xnvphpmhrm, 3 cases. Do not edit by hand.
enum HailBuffer : int8_t { hail_p, hail_point, hail_speed, hail_seq, hail_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HailRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HailCase {
    HailRef p_ref{};
    HailRef point_ref{};
    HailRef speed_ref{};
    HailRef seq_ref{};
    int32_t landing{};
    int32_t interval{};
    int32_t point_xyz[3]{};
    int32_t speed_xyz[3]{};
    uint16_t seq_frames{};
    uint16_t seq_repeat{};
    uint16_t seq_ticks{};
    int32_t game_gravity{};
    uint32_t game_tick{};
    HailRef world{};
    HailRef result{};
    /// Index into hail_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr HailCase hail_cases[] = {
    {{hail_p, 0},
     {hail_point, 0},
     {hail_speed, 0},
     {hail_seq, 0},
     88,
     -1,
     {11, -23, 3456789},
     {-2, 3, -4},
     2u,
     2u,
     7u,
     0,
     987u,
     {hail_game, 0},
     {hail_p, 0},
     0,
     41},
    {{hail_p, 0},
     {hail_point, 0},
     {hail_speed, 0},
     {hail_seq, 0},
     88,
     0,
     {11, -23, 3456789},
     {-2, 3, -4},
     2u,
     2u,
     7u,
     0,
     987u,
     {hail_game, 0},
     {hail_p, 0},
     41,
     45},
    {{hail_p, 0},
     {hail_point, 0},
     {hail_speed, 0},
     {hail_seq, 0},
     88,
     4,
     {11, -23, 3456789},
     {-2, 3, -4},
     2u,
     2u,
     7u,
     0,
     987u,
     {hail_game, 0},
     {hail_p, 0},
     86,
     45},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HailChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HailChange hail_changes[] = {
    {hail_p, 0, 0x0b},  {hail_p, 1, 0x00},  {hail_p, 2, 0x00},  {hail_p, 3, 0x00},
    {hail_p, 4, 0xe9},  {hail_p, 5, 0xff},  {hail_p, 6, 0xff},  {hail_p, 7, 0xff},
    {hail_p, 8, 0x15},  {hail_p, 9, 0xbf},  {hail_p, 10, 0x34}, {hail_p, 11, 0x00},
    {hail_p, 12, 0xfe}, {hail_p, 13, 0xff}, {hail_p, 14, 0xff}, {hail_p, 15, 0xff},
    {hail_p, 16, 0x03}, {hail_p, 17, 0x00}, {hail_p, 18, 0x00}, {hail_p, 19, 0x00},
    {hail_p, 20, 0xfc}, {hail_p, 21, 0xff}, {hail_p, 22, 0xff}, {hail_p, 23, 0xff},
    {hail_p, 24, 0x00}, {hail_p, 25, 0x00}, {hail_p, 26, 0x07}, {hail_p, 27, 0x00},
    {hail_p, 28, 0x02}, {hail_p, 32, 0x00}, {hail_p, 33, 0x13}, {hail_p, 34, 0x00},
    {hail_p, 35, 0x38}, {hail_p, 36, 0x58}, {hail_p, 37, 0x00}, {hail_p, 38, 0x00},
    {hail_p, 39, 0x00}, {hail_p, 44, 0xff}, {hail_p, 45, 0xff}, {hail_p, 46, 0xff},
    {hail_p, 47, 0xff}, {hail_p, 0, 0x0b},  {hail_p, 1, 0x00},  {hail_p, 2, 0x00},
    {hail_p, 3, 0x00},  {hail_p, 4, 0xe9},  {hail_p, 5, 0xff},  {hail_p, 6, 0xff},
    {hail_p, 7, 0xff},  {hail_p, 8, 0x15},  {hail_p, 9, 0xbf},  {hail_p, 10, 0x34},
    {hail_p, 11, 0x00}, {hail_p, 12, 0xfe}, {hail_p, 13, 0xff}, {hail_p, 14, 0xff},
    {hail_p, 15, 0xff}, {hail_p, 16, 0x03}, {hail_p, 17, 0x00}, {hail_p, 18, 0x00},
    {hail_p, 19, 0x00}, {hail_p, 20, 0xfc}, {hail_p, 21, 0xff}, {hail_p, 22, 0xff},
    {hail_p, 23, 0xff}, {hail_p, 24, 0x00}, {hail_p, 25, 0x00}, {hail_p, 26, 0x07},
    {hail_p, 27, 0x00}, {hail_p, 28, 0x02}, {hail_p, 32, 0x00}, {hail_p, 33, 0x13},
    {hail_p, 34, 0x00}, {hail_p, 35, 0x38}, {hail_p, 36, 0x58}, {hail_p, 37, 0x00},
    {hail_p, 38, 0x00}, {hail_p, 39, 0x00}, {hail_p, 40, 0xdb}, {hail_p, 41, 0x03},
    {hail_p, 42, 0x00}, {hail_p, 43, 0x00}, {hail_p, 44, 0x00}, {hail_p, 45, 0x00},
    {hail_p, 46, 0x00}, {hail_p, 47, 0x00}, {hail_p, 0, 0x0b},  {hail_p, 1, 0x00},
    {hail_p, 2, 0x00},  {hail_p, 3, 0x00},  {hail_p, 4, 0xe9},  {hail_p, 5, 0xff},
    {hail_p, 6, 0xff},  {hail_p, 7, 0xff},  {hail_p, 8, 0x15},  {hail_p, 9, 0xbf},
    {hail_p, 10, 0x34}, {hail_p, 11, 0x00}, {hail_p, 12, 0xfe}, {hail_p, 13, 0xff},
    {hail_p, 14, 0xff}, {hail_p, 15, 0xff}, {hail_p, 16, 0x03}, {hail_p, 17, 0x00},
    {hail_p, 18, 0x00}, {hail_p, 19, 0x00}, {hail_p, 20, 0xfc}, {hail_p, 21, 0xff},
    {hail_p, 22, 0xff}, {hail_p, 23, 0xff}, {hail_p, 24, 0x00}, {hail_p, 25, 0x00},
    {hail_p, 26, 0x07}, {hail_p, 27, 0x00}, {hail_p, 28, 0x02}, {hail_p, 32, 0x00},
    {hail_p, 33, 0x13}, {hail_p, 34, 0x00}, {hail_p, 35, 0x38}, {hail_p, 36, 0x58},
    {hail_p, 37, 0x00}, {hail_p, 38, 0x00}, {hail_p, 39, 0x00}, {hail_p, 40, 0xdb},
    {hail_p, 41, 0x03}, {hail_p, 42, 0x00}, {hail_p, 43, 0x00}, {hail_p, 44, 0x04},
    {hail_p, 45, 0x00}, {hail_p, 46, 0x00}, {hail_p, 47, 0x00},
};

// End of reference cases xnvphpmhrm.
// Reference cases, generated: set vpxmthktgy, 11 cases. Do not edit by hand.
enum KeysBuffer : int8_t { keys_device, keys_palette, keys_sections };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct KeysRef {
    int8_t buffer{};
    int64_t offset{};
};

struct KeysCase {
    KeysRef palette_ref{};
    KeysRef block{};
    KeysRef device_table{};
    uint32_t palette_handle{};
    KeysRef sections_begin{};
    KeysRef sections_end{};
    KeysRef sections_entries[2]{};
    KeysRef sections_child0{};
    KeysRef sections_child1{};
    uint8_t result{};
    /// Index into keys_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into keys_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr KeysCase keys_cases[] = {
    {{keys_palette, 0},
     {-1, 0},
     {keys_device, 4},
     4u,
     {keys_sections, 16},
     {keys_sections, 16},
     {{-1, 0}, {-1, 0}},
     {-1, 0},
     {-1, 0},
     0u,
     0,
     0,
     0,
     0},
    {{keys_palette, 0},
     {keys_sections, 0},
     {keys_device, 4},
     0u,
     {keys_sections, 16},
     {keys_sections, 16},
     {{-1, 0}, {-1, 0}},
     {-1, 0},
     {-1, 0},
     1u,
     0,
     1,
     0,
     5},
    {{keys_palette, 0},
     {keys_sections, 0},
     {keys_device, 4},
     4u,
     {keys_sections, 16},
     {keys_sections, 24},
     {{keys_sections, 32}, {keys_sections, 80}},
     {keys_sections, 180},
     {keys_sections, 190},
     1u,
     1,
     13,
     5,
     12},
    {{keys_palette, 0},
     {keys_sections, 0},
     {keys_device, 4},
     5u,
     {keys_sections, 16},
     {keys_sections, 24},
     {{keys_sections, 32}, {keys_sections, 80}},
     {keys_sections, 180},
     {keys_sections, 190},
     0u,
     14,
     3,
     17,
     2},
    {{keys_palette, 0},
     {keys_sections, 0},
     {keys_device, 4},
     6u,
     {keys_sections, 16},
     {keys_sections, 20},
     {{keys_sections, 32}, {-1, 0}},
     {keys_sections, 180},
     {-1, 0},
     0u,
     17,
     0,
     19,
     4},
    {{keys_palette, 0},
     {keys_sections, 0},
     {keys_device, 4},
     7u,
     {keys_sections, 16},
     {keys_sections, 20},
     {{keys_sections, 32}, {-1, 0}},
     {keys_sections, 180},
     {-1, 0},
     1u,
     17,
     1,
     23,
     10},
    {{keys_palette, 0},
     {keys_sections, 0},
     {keys_device, 4},
     9u,
     {keys_sections, 16},
     {keys_sections, 20},
     {{keys_sections, 32}, {-1, 0}},
     {keys_sections, 180},
     {-1, 0},
     1u,
     18,
     1,
     33,
     8},
    {{keys_palette, 0},
     {keys_sections, 0},
     {keys_device, 4},
     0u,
     {keys_sections, 16},
     {keys_sections, 20},
     {{keys_sections, 32}, {-1, 0}},
     {keys_sections, 180},
     {-1, 0},
     1u,
     19,
     4,
     41,
     7},
    {{keys_palette, 0},
     {keys_sections, 0},
     {keys_device, 4},
     0u,
     {keys_sections, 16},
     {keys_sections, 20},
     {{keys_sections, 32}, {-1, 0}},
     {keys_sections, 180},
     {-1, 0},
     1u,
     23,
     4,
     48,
     7},
    {{keys_palette, 0},
     {keys_sections, 0},
     {keys_device, 4},
     0u,
     {keys_sections, 16},
     {keys_sections, 20},
     {{keys_sections, 32}, {-1, 0}},
     {keys_sections, 180},
     {-1, 0},
     1u,
     27,
     10,
     55,
     9},
    {{keys_palette, 0},
     {keys_sections, 0},
     {keys_device, 4},
     4u,
     {keys_sections, 16},
     {keys_sections, 20},
     {{keys_sections, 32}, {-1, 0}},
     {keys_sections, 180},
     {-1, 0},
     0u,
     37,
     0,
     64,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct KeysChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr KeysChange keys_changes[] = {
    {keys_palette, 1024, 0x5f}, {keys_palette, 12, 0x0a},   {keys_palette, 13, 0x14},
    {keys_palette, 14, 0x1e},   {keys_palette, 16, 0x01},   {keys_palette, 17, 0x05},
    {keys_palette, 18, 0x09},   {keys_palette, 20, 0x05},   {keys_palette, 21, 0x0d},
    {keys_palette, 22, 0x15},   {keys_palette, 24, 0x09},   {keys_palette, 25, 0x15},
    {keys_palette, 26, 0x21},   {keys_palette, 1024, 0x5f}, {keys_palette, 12, 0x0a},
    {keys_palette, 13, 0x14},   {keys_palette, 14, 0x1e},   {keys_palette, 1024, 0x5f},
    {keys_palette, 1024, 0x5f}, {keys_palette, 1020, 0x05}, {keys_palette, 1021, 0x06},
    {keys_palette, 1022, 0x07}, {keys_palette, 1024, 0x5f}, {keys_palette, 0, 0x01},
    {keys_palette, 1, 0x02},    {keys_palette, 2, 0x03},    {keys_palette, 1024, 0x5f},
    {keys_palette, 0, 0x04},    {keys_palette, 1, 0x08},    {keys_palette, 2, 0x09},
    {keys_palette, 4, 0x06},    {keys_palette, 5, 0x05},    {keys_palette, 6, 0x06},
    {keys_palette, 8, 0x09},    {keys_palette, 9, 0x01},    {keys_palette, 10, 0x02},
    {keys_palette, 1024, 0x5f},
};

enum KeysCalled : uint8_t {
    keys_calls_holder,
    keys_calls_lock,
    keys_calls_unlock,
    keys_calls_create,
    keys_calls_release,
    keys_calls_upload,
    keys_calls_refresh,
    keys_calls_drop,
    keys_calls_state,
    keys_calls_points,
    keys_calls_value
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct KeysCall {
    KeysCalled called{};
    uint8_t argument_count{};
    KeysRef arguments[2]{};
    KeysRef result{};
};

inline constexpr KeysCall keys_calls[] = {
    {keys_calls_holder, 0, {}, {-1, 99}},
    {keys_calls_lock, 1, {{-1, 99}}, {keys_device, 0}},
    {keys_calls_create, 2, {{keys_device, 0}, {keys_palette, 0}}, {-1, 95}},
    {keys_calls_holder, 0, {}, {-1, 99}},
    {keys_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 220}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 236}},
    {keys_calls_value, 2, {{keys_sections, 80}, {-3, 0}}, {keys_sections, 252}},
    {keys_calls_value, 2, {{keys_sections, 80}, {-3, 0}}, {keys_sections, 268}},
    {keys_calls_value, 2, {{keys_sections, 80}, {-3, 0}}, {keys_sections, 284}},
    {keys_calls_value, 2, {{keys_sections, 80}, {-3, 0}}, {keys_sections, 300}},
    {keys_calls_holder, 0, {}, {-1, 99}},
    {keys_calls_lock, 1, {{-1, 99}}, {keys_device, 0}},
    {keys_calls_release, 2, {{keys_device, 0}, {keys_palette, 1024}}, {-1, 0}},
    {keys_calls_create, 2, {{keys_device, 0}, {keys_palette, 0}}, {-1, 95}},
    {keys_calls_holder, 0, {}, {-1, 99}},
    {keys_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 220}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 236}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 220}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 236}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 252}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 268}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 220}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 236}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 252}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 268}},
    {keys_calls_holder, 0, {}, {-1, 99}},
    {keys_calls_lock, 1, {{-1, 99}}, {keys_device, 0}},
    {keys_calls_release, 2, {{keys_device, 0}, {keys_palette, 1024}}, {-1, 0}},
    {keys_calls_create, 2, {{keys_device, 0}, {keys_palette, 0}}, {-1, 95}},
    {keys_calls_holder, 0, {}, {-1, 99}},
    {keys_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {-1, 0}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {-1, 0}},
    {keys_calls_holder, 0, {}, {-1, 99}},
    {keys_calls_lock, 1, {{-1, 99}}, {keys_device, 0}},
    {keys_calls_release, 2, {{keys_device, 0}, {keys_palette, 1024}}, {-1, 0}},
    {keys_calls_create, 2, {{keys_device, 0}, {keys_palette, 0}}, {-1, 95}},
    {keys_calls_holder, 0, {}, {-1, 99}},
    {keys_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 220}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 236}},
    {keys_calls_holder, 0, {}, {-1, 99}},
    {keys_calls_lock, 1, {{-1, 99}}, {keys_device, 0}},
    {keys_calls_create, 2, {{keys_device, 0}, {keys_palette, 0}}, {-1, 95}},
    {keys_calls_holder, 0, {}, {-1, 99}},
    {keys_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {-1, 0}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 236}},
    {keys_calls_holder, 0, {}, {-1, 99}},
    {keys_calls_lock, 1, {{-1, 99}}, {keys_device, 0}},
    {keys_calls_create, 2, {{keys_device, 0}, {keys_palette, 0}}, {-1, 95}},
    {keys_calls_holder, 0, {}, {-1, 99}},
    {keys_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {-1, 0}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 236}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 252}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 268}},
    {keys_calls_holder, 0, {}, {-1, 99}},
    {keys_calls_lock, 1, {{-1, 99}}, {keys_device, 0}},
    {keys_calls_create, 2, {{keys_device, 0}, {keys_palette, 0}}, {-1, 95}},
    {keys_calls_holder, 0, {}, {-1, 99}},
    {keys_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 220}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 236}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {-1, 0}},
    {keys_calls_value, 2, {{keys_sections, 32}, {-3, 0}}, {keys_sections, 268}},
};

// End of reference cases vpxmthktgy.
// Reference cases, generated: set vxhstmmhhq, 7 cases. Do not edit by hand.
enum LineBuffer : int8_t { line_em, line_out, line_effect, line_cells };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LineCase {
    LineRef em_ref{};
    LineRef out_ref{};
    uint32_t em_x{};
    uint32_t em_y{};
    uint32_t em_x_end{};
    uint32_t em_y_end{};
    uint8_t em_fade{};
    LineRef em_owner{};
    uint32_t effect_width{};
    uint32_t effect_height{};
    int32_t effect_start{};
    LineRef effect_grid{};
    /// Index into line_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into line_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LineCase line_cases[] = {
    {{line_em, 0},
     {line_out, 0},
     1812u,
     267u,
     260u,
     1025u,
     1u,
     {line_effect, 0},
     40u,
     8u,
     128015,
     {line_cells, 0},
     0,
     22,
     0,
     8},
    {{line_em, 0},
     {line_out, 0},
     532u,
     267u,
     772u,
     1537u,
     0u,
     {line_effect, 0},
     40u,
     8u,
     9999,
     {line_cells, 0},
     22,
     22,
     8,
     4},
    {{line_em, 0},
     {line_out, 0},
     276u,
     1035u,
     9732u,
     1025u,
     1u,
     {line_effect, 0},
     40u,
     8u,
     17423,
     {line_cells, 0},
     44,
     31,
     12,
     127},
    {{line_em, 0},
     {line_out, 0},
     532u,
     779u,
     516u,
     769u,
     1u,
     {line_effect, 0},
     40u,
     8u,
     17935,
     {line_cells, 0},
     75,
     17,
     139,
     0},
    {{line_em, 0},
     {line_out, 0},
     788u,
     523u,
     1796u,
     513u,
     0u,
     {line_effect, 0},
     40u,
     8u,
     8463,
     {line_cells, 0},
     92,
     21,
     139,
     4},
    {{line_em, 0},
     {line_out, 0},
     532u,
     1547u,
     516u,
     257u,
     1u,
     {line_effect, 0},
     40u,
     8u,
     32527,
     {line_cells, 0},
     113,
     21,
     143,
     4},
    {{line_em, 0},
     {line_out, 0},
     276u,
     779u,
     1284u,
     769u,
     1u,
     {line_effect, 0},
     40u,
     8u,
     -1777,
     {line_cells, 0},
     134,
     22,
     147,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LineChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LineChange line_changes[] = {
    {line_out, 0, 0x14},     {line_out, 1, 0x07},     {line_out, 2, 0x00},
    {line_out, 3, 0x00},     {line_out, 4, 0x0b},     {line_out, 5, 0x01},
    {line_out, 6, 0x00},     {line_out, 7, 0x00},     {line_out, 12, 0x00},
    {line_out, 13, 0x00},    {line_out, 14, 0x00},    {line_out, 15, 0x00},
    {line_out, 16, 0x00},    {line_out, 17, 0x00},    {line_out, 18, 0x00},
    {line_out, 19, 0x00},    {line_cells, 43, 0x38},  {line_cells, 44, 0xfa},
    {line_cells, 47, 0x00},  {line_cells, 81, 0x96},  {line_cells, 82, 0x77},
    {line_cells, 161, 0xf4}, {line_out, 0, 0x14},     {line_out, 1, 0x02},
    {line_out, 2, 0x00},     {line_out, 3, 0x00},     {line_out, 4, 0x0b},
    {line_out, 5, 0x01},     {line_out, 6, 0x00},     {line_out, 7, 0x00},
    {line_out, 12, 0x00},    {line_out, 13, 0x00},    {line_out, 14, 0x00},
    {line_out, 15, 0x00},    {line_out, 16, 0x00},    {line_out, 17, 0x00},
    {line_out, 18, 0x00},    {line_out, 19, 0x00},    {line_cells, 42, 0x27},
    {line_cells, 81, 0x27},  {line_cells, 121, 0x27}, {line_cells, 161, 0x27},
    {line_cells, 202, 0x27}, {line_cells, 243, 0x27}, {line_out, 0, 0x14},
    {line_out, 1, 0x01},     {line_out, 2, 0x00},     {line_out, 3, 0x00},
    {line_out, 4, 0x0b},     {line_out, 5, 0x04},     {line_out, 6, 0x00},
    {line_out, 7, 0x00},     {line_out, 12, 0x00},    {line_out, 13, 0x00},
    {line_out, 14, 0x00},    {line_out, 15, 0x00},    {line_out, 16, 0x00},
    {line_out, 17, 0x00},    {line_out, 18, 0x00},    {line_out, 19, 0x00},
    {line_cells, 43, 0x3c},  {line_cells, 45, 0x3f},  {line_cells, 46, 0x3f},
    {line_cells, 73, 0x07},  {line_cells, 74, 0x04},  {line_cells, 81, 0x42},
    {line_cells, 82, 0x42},  {line_cells, 83, 0x41},  {line_cells, 84, 0x40},
    {line_cells, 115, 0x04}, {line_cells, 156, 0x03}, {line_cells, 161, 0x44},
    {line_cells, 196, 0x02}, {line_cells, 198, 0x00}, {line_cells, 237, 0x01},
    {line_out, 0, 0x14},     {line_out, 1, 0x02},     {line_out, 2, 0x00},
    {line_out, 3, 0x00},     {line_out, 4, 0x0b},     {line_out, 5, 0x03},
    {line_out, 6, 0x00},     {line_out, 7, 0x00},     {line_out, 12, 0x00},
    {line_out, 13, 0x00},    {line_out, 14, 0x00},    {line_out, 15, 0x00},
    {line_out, 16, 0x00},    {line_out, 17, 0x00},    {line_out, 18, 0x00},
    {line_out, 19, 0x00},    {line_cells, 122, 0x00}, {line_out, 0, 0x14},
    {line_out, 1, 0x03},     {line_out, 2, 0x00},     {line_out, 3, 0x00},
    {line_out, 4, 0x0b},     {line_out, 5, 0x02},     {line_out, 6, 0x00},
    {line_out, 7, 0x00},     {line_out, 12, 0x00},    {line_out, 13, 0x00},
    {line_out, 14, 0x00},    {line_out, 15, 0x00},    {line_out, 16, 0x00},
    {line_out, 17, 0x00},    {line_out, 18, 0x00},    {line_out, 19, 0x00},
    {line_cells, 44, 0x21},  {line_cells, 45, 0x21},  {line_cells, 46, 0x21},
    {line_cells, 83, 0x21},  {line_cells, 87, 0x21},  {line_out, 0, 0x14},
    {line_out, 1, 0x02},     {line_out, 2, 0x00},     {line_out, 3, 0x00},
    {line_out, 4, 0x0b},     {line_out, 5, 0x06},     {line_out, 6, 0x00},
    {line_out, 7, 0x00},     {line_out, 12, 0x00},    {line_out, 13, 0x00},
    {line_out, 14, 0x00},    {line_out, 15, 0x00},    {line_out, 16, 0x00},
    {line_out, 17, 0x00},    {line_out, 18, 0x00},    {line_out, 19, 0x00},
    {line_cells, 42, 0x00},  {line_cells, 81, 0x1f},  {line_cells, 121, 0x3f},
    {line_cells, 161, 0x5f}, {line_cells, 242, 0x7f}, {line_out, 0, 0x14},
    {line_out, 1, 0x01},     {line_out, 2, 0x00},     {line_out, 3, 0x00},
    {line_out, 4, 0x0b},     {line_out, 5, 0x03},     {line_out, 6, 0x00},
    {line_out, 7, 0x00},     {line_out, 12, 0x00},    {line_out, 13, 0x00},
    {line_out, 14, 0x00},    {line_out, 15, 0x00},    {line_out, 16, 0x00},
    {line_out, 17, 0x00},    {line_out, 18, 0x00},    {line_out, 19, 0x00},
    {line_cells, 44, 0xff},  {line_cells, 82, 0xfb},  {line_cells, 83, 0xfd},
    {line_cells, 84, 0x00},  {line_cells, 121, 0xf9}, {line_cells, 125, 0x00},
};

enum LineCalled : uint8_t { line_calls_draw };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LineCall {
    LineCalled called{};
    uint8_t argument_count{};
    LineRef arguments[1]{};
    LineRef result{};
};

inline constexpr LineCall line_calls[] = {
    {line_calls_draw, 0, {}, {-1, 41}},    {line_calls_draw, 0, {}, {-1, 18467}},
    {line_calls_draw, 0, {}, {-1, 6334}},  {line_calls_draw, 0, {}, {-1, 26500}},
    {line_calls_draw, 0, {}, {-1, 19169}}, {line_calls_draw, 0, {}, {-1, 15724}},
    {line_calls_draw, 0, {}, {-1, 11478}}, {line_calls_draw, 0, {}, {-1, 29358}},
    {line_calls_draw, 0, {}, {-1, 41}},    {line_calls_draw, 0, {}, {-1, 18467}},
    {line_calls_draw, 0, {}, {-1, 6334}},  {line_calls_draw, 0, {}, {-1, 26500}},
    {line_calls_draw, 0, {}, {-1, 41}},    {line_calls_draw, 0, {}, {-1, 18467}},
    {line_calls_draw, 0, {}, {-1, 6334}},  {line_calls_draw, 0, {}, {-1, 26500}},
    {line_calls_draw, 0, {}, {-1, 19169}}, {line_calls_draw, 0, {}, {-1, 15724}},
    {line_calls_draw, 0, {}, {-1, 11478}}, {line_calls_draw, 0, {}, {-1, 29358}},
    {line_calls_draw, 0, {}, {-1, 26962}}, {line_calls_draw, 0, {}, {-1, 24464}},
    {line_calls_draw, 0, {}, {-1, 5705}},  {line_calls_draw, 0, {}, {-1, 28145}},
    {line_calls_draw, 0, {}, {-1, 23281}}, {line_calls_draw, 0, {}, {-1, 16827}},
    {line_calls_draw, 0, {}, {-1, 9961}},  {line_calls_draw, 0, {}, {-1, 491}},
    {line_calls_draw, 0, {}, {-1, 2995}},  {line_calls_draw, 0, {}, {-1, 11942}},
    {line_calls_draw, 0, {}, {-1, 4827}},  {line_calls_draw, 0, {}, {-1, 5436}},
    {line_calls_draw, 0, {}, {-1, 32391}}, {line_calls_draw, 0, {}, {-1, 14604}},
    {line_calls_draw, 0, {}, {-1, 3902}},  {line_calls_draw, 0, {}, {-1, 153}},
    {line_calls_draw, 0, {}, {-1, 292}},   {line_calls_draw, 0, {}, {-1, 12382}},
    {line_calls_draw, 0, {}, {-1, 17421}}, {line_calls_draw, 0, {}, {-1, 18716}},
    {line_calls_draw, 0, {}, {-1, 19718}}, {line_calls_draw, 0, {}, {-1, 19895}},
    {line_calls_draw, 0, {}, {-1, 5447}},  {line_calls_draw, 0, {}, {-1, 21726}},
    {line_calls_draw, 0, {}, {-1, 14771}}, {line_calls_draw, 0, {}, {-1, 11538}},
    {line_calls_draw, 0, {}, {-1, 1869}},  {line_calls_draw, 0, {}, {-1, 19912}},
    {line_calls_draw, 0, {}, {-1, 25667}}, {line_calls_draw, 0, {}, {-1, 26299}},
    {line_calls_draw, 0, {}, {-1, 17035}}, {line_calls_draw, 0, {}, {-1, 9894}},
    {line_calls_draw, 0, {}, {-1, 28703}}, {line_calls_draw, 0, {}, {-1, 23811}},
    {line_calls_draw, 0, {}, {-1, 31322}}, {line_calls_draw, 0, {}, {-1, 30333}},
    {line_calls_draw, 0, {}, {-1, 17673}}, {line_calls_draw, 0, {}, {-1, 4664}},
    {line_calls_draw, 0, {}, {-1, 15141}}, {line_calls_draw, 0, {}, {-1, 7711}},
    {line_calls_draw, 0, {}, {-1, 28253}}, {line_calls_draw, 0, {}, {-1, 6868}},
    {line_calls_draw, 0, {}, {-1, 25547}}, {line_calls_draw, 0, {}, {-1, 27644}},
    {line_calls_draw, 0, {}, {-1, 32662}}, {line_calls_draw, 0, {}, {-1, 32757}},
    {line_calls_draw, 0, {}, {-1, 20037}}, {line_calls_draw, 0, {}, {-1, 12859}},
    {line_calls_draw, 0, {}, {-1, 8723}},  {line_calls_draw, 0, {}, {-1, 9741}},
    {line_calls_draw, 0, {}, {-1, 27529}}, {line_calls_draw, 0, {}, {-1, 778}},
    {line_calls_draw, 0, {}, {-1, 12316}}, {line_calls_draw, 0, {}, {-1, 3035}},
    {line_calls_draw, 0, {}, {-1, 22190}}, {line_calls_draw, 0, {}, {-1, 1842}},
    {line_calls_draw, 0, {}, {-1, 288}},   {line_calls_draw, 0, {}, {-1, 30106}},
    {line_calls_draw, 0, {}, {-1, 9040}},  {line_calls_draw, 0, {}, {-1, 8942}},
    {line_calls_draw, 0, {}, {-1, 19264}}, {line_calls_draw, 0, {}, {-1, 22648}},
    {line_calls_draw, 0, {}, {-1, 27446}}, {line_calls_draw, 0, {}, {-1, 23805}},
    {line_calls_draw, 0, {}, {-1, 15890}}, {line_calls_draw, 0, {}, {-1, 6729}},
    {line_calls_draw, 0, {}, {-1, 24370}}, {line_calls_draw, 0, {}, {-1, 15350}},
    {line_calls_draw, 0, {}, {-1, 15006}}, {line_calls_draw, 0, {}, {-1, 31101}},
    {line_calls_draw, 0, {}, {-1, 24393}}, {line_calls_draw, 0, {}, {-1, 3548}},
    {line_calls_draw, 0, {}, {-1, 19629}}, {line_calls_draw, 0, {}, {-1, 12623}},
    {line_calls_draw, 0, {}, {-1, 24084}}, {line_calls_draw, 0, {}, {-1, 19954}},
    {line_calls_draw, 0, {}, {-1, 18756}}, {line_calls_draw, 0, {}, {-1, 11840}},
    {line_calls_draw, 0, {}, {-1, 4966}},  {line_calls_draw, 0, {}, {-1, 7376}},
    {line_calls_draw, 0, {}, {-1, 13931}}, {line_calls_draw, 0, {}, {-1, 26308}},
    {line_calls_draw, 0, {}, {-1, 16944}}, {line_calls_draw, 0, {}, {-1, 32439}},
    {line_calls_draw, 0, {}, {-1, 24626}}, {line_calls_draw, 0, {}, {-1, 11323}},
    {line_calls_draw, 0, {}, {-1, 5537}},  {line_calls_draw, 0, {}, {-1, 21538}},
    {line_calls_draw, 0, {}, {-1, 16118}}, {line_calls_draw, 0, {}, {-1, 2082}},
    {line_calls_draw, 0, {}, {-1, 22929}}, {line_calls_draw, 0, {}, {-1, 16541}},
    {line_calls_draw, 0, {}, {-1, 4833}},  {line_calls_draw, 0, {}, {-1, 31115}},
    {line_calls_draw, 0, {}, {-1, 4639}},  {line_calls_draw, 0, {}, {-1, 29658}},
    {line_calls_draw, 0, {}, {-1, 22704}}, {line_calls_draw, 0, {}, {-1, 9930}},
    {line_calls_draw, 0, {}, {-1, 13977}}, {line_calls_draw, 0, {}, {-1, 2306}},
    {line_calls_draw, 0, {}, {-1, 31673}}, {line_calls_draw, 0, {}, {-1, 22386}},
    {line_calls_draw, 0, {}, {-1, 5021}},  {line_calls_draw, 0, {}, {-1, 28745}},
    {line_calls_draw, 0, {}, {-1, 26924}}, {line_calls_draw, 0, {}, {-1, 19072}},
    {line_calls_draw, 0, {}, {-1, 6270}},  {line_calls_draw, 0, {}, {-1, 5829}},
    {line_calls_draw, 0, {}, {-1, 26777}}, {line_calls_draw, 0, {}, {-1, 15573}},
    {line_calls_draw, 0, {}, {-1, 5097}},  {line_calls_draw, 0, {}, {-1, 16512}},
    {line_calls_draw, 0, {}, {-1, 23986}}, {line_calls_draw, 0, {}, {-1, 13290}},
    {line_calls_draw, 0, {}, {-1, 9161}},  {line_calls_draw, 0, {}, {-1, 18636}},
    {line_calls_draw, 0, {}, {-1, 22355}}, {line_calls_draw, 0, {}, {-1, 24767}},
    {line_calls_draw, 0, {}, {-1, 23655}}, {line_calls_draw, 0, {}, {-1, 41}},
    {line_calls_draw, 0, {}, {-1, 18467}}, {line_calls_draw, 0, {}, {-1, 6334}},
    {line_calls_draw, 0, {}, {-1, 26500}}, {line_calls_draw, 0, {}, {-1, 41}},
    {line_calls_draw, 0, {}, {-1, 18467}}, {line_calls_draw, 0, {}, {-1, 6334}},
    {line_calls_draw, 0, {}, {-1, 26500}}, {line_calls_draw, 0, {}, {-1, 41}},
    {line_calls_draw, 0, {}, {-1, 18467}}, {line_calls_draw, 0, {}, {-1, 6334}},
    {line_calls_draw, 0, {}, {-1, 26500}},
};

// End of reference cases vxhstmmhhq.
// Reference cases, generated: set wnpxrzznkj, 12 cases. Do not edit by hand.
enum MidpointBuffer : int8_t { midpoint_em, midpoint_effect, midpoint_cells };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MidpointRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MidpointCase {
    MidpointRef em_ref{};
    int32_t x{};
    int32_t y{};
    int32_t intensity{};
    int32_t end_x{};
    int32_t end_y{};
    int32_t far_value{};
    int32_t depth{};
    uint32_t em_x{};
    uint32_t em_y{};
    uint32_t em_x_end{};
    uint32_t em_y_end{};
    uint8_t em_fade{};
    MidpointRef em_owner{};
    uint32_t effect_width{};
    uint32_t effect_height{};
    int32_t effect_start{};
    MidpointRef effect_grid{};
    /// Index into midpoint_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into midpoint_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MidpointCase midpoint_cases[] = {
    {{midpoint_em, 0},
     1,
     1,
     17,
     6,
     3,
     62,
     2,
     0u,
     0u,
     0u,
     0u,
     0u,
     {midpoint_effect, 0},
     8u,
     7u,
     128015,
     {midpoint_cells, 0},
     0,
     2,
     0,
     5},
    {{midpoint_em, 0},
     4,
     6,
     111,
     4,
     0,
     99,
     1,
     0u,
     0u,
     0u,
     0u,
     0u,
     {midpoint_effect, 0},
     8u,
     7u,
     128015,
     {midpoint_cells, 0},
     2,
     4,
     5,
     5},
    {{midpoint_em, 0},
     2,
     2,
     17,
     2,
     2,
     34,
     4,
     0u,
     0u,
     0u,
     0u,
     0u,
     {midpoint_effect, 0},
     8u,
     7u,
     128015,
     {midpoint_cells, 0},
     6,
     0,
     10,
     0},
    {{midpoint_em, 0},
     6,
     3,
     200,
     2,
     2,
     45,
     0,
     0u,
     0u,
     0u,
     0u,
     0u,
     {midpoint_effect, 0},
     8u,
     7u,
     128015,
     {midpoint_cells, 0},
     6,
     1,
     10,
     1},
    {{midpoint_em, 0},
     0,
     0,
     5,
     2,
     2,
     13,
     0,
     0u,
     0u,
     0u,
     0u,
     0u,
     {midpoint_effect, 0},
     8u,
     7u,
     128015,
     {midpoint_cells, 0},
     7,
     1,
     11,
     1},
    {{midpoint_em, 0},
     5,
     3,
     22,
     7,
     5,
     11,
     0,
     0u,
     0u,
     0u,
     0u,
     0u,
     {midpoint_effect, 0},
     8u,
     7u,
     128015,
     {midpoint_cells, 0},
     8,
     1,
     12,
     1},
    {{midpoint_em, 0},
     0,
     3,
     18,
     0,
     4,
     20,
     0,
     0u,
     0u,
     0u,
     0u,
     0u,
     {midpoint_effect, 0},
     8u,
     7u,
     128015,
     {midpoint_cells, 0},
     9,
     0,
     13,
     1},
    {{midpoint_em, 0},
     7,
     0,
     81,
     7,
     3,
     66,
     0,
     0u,
     0u,
     0u,
     0u,
     0u,
     {midpoint_effect, 0},
     8u,
     7u,
     128015,
     {midpoint_cells, 0},
     9,
     0,
     14,
     2},
    {{midpoint_em, 0},
     1,
     4,
     80,
     6,
     4,
     70,
     0,
     0u,
     0u,
     0u,
     0u,
     0u,
     {midpoint_effect, 0},
     8u,
     7u,
     128015,
     {midpoint_cells, 0},
     9,
     4,
     16,
     4},
    {{midpoint_em, 0},
     2,
     5,
     30,
     6,
     5,
     44,
     0,
     0u,
     0u,
     0u,
     0u,
     0u,
     {midpoint_effect, 0},
     8u,
     7u,
     128015,
     {midpoint_cells, 0},
     13,
     0,
     20,
     3},
    {{midpoint_em, 0},
     1,
     0,
     26,
     6,
     0,
     22,
     0,
     0u,
     0u,
     0u,
     0u,
     0u,
     {midpoint_effect, 0},
     8u,
     7u,
     128015,
     {midpoint_cells, 0},
     13,
     0,
     23,
     4},
    {{midpoint_em, 0},
     1,
     3,
     40,
     6,
     3,
     80,
     0,
     0u,
     0u,
     0u,
     0u,
     0u,
     {midpoint_effect, 0},
     8u,
     7u,
     128015,
     {midpoint_cells, 0},
     13,
     4,
     27,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MidpointChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MidpointChange midpoint_changes[] = {
    {midpoint_cells, 13, 0x38},
    {midpoint_cells, 21, 0x3b},
    {midpoint_cells, 11, 0x66},
    {midpoint_cells, 19, 0x67},
    {midpoint_cells, 27, 0x69},
    {midpoint_cells, 35, 0x6c},
    {midpoint_cells, 20, 0x7a},
    {midpoint_cells, 9, 0x09},
    {midpoint_cells, 38, 0x10},
    {midpoint_cells, 34, 0x4d},
    {midpoint_cells, 35, 0x4b},
    {midpoint_cells, 36, 0x48},
    {midpoint_cells, 37, 0x47},
    {midpoint_cells, 26, 0x32},
    {midpoint_cells, 27, 0x3c},
    {midpoint_cells, 28, 0x46},
    {midpoint_cells, 29, 0x4b},
};

enum MidpointCalled : uint8_t { midpoint_calls_draw };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MidpointCall {
    MidpointCalled called{};
    uint8_t argument_count{};
    MidpointRef arguments[1]{};
    MidpointRef result{};
};

inline constexpr MidpointCall midpoint_calls[] = {
    {midpoint_calls_draw, 0, {}, {-1, 41}},    {midpoint_calls_draw, 0, {}, {-1, 18467}},
    {midpoint_calls_draw, 0, {}, {-1, 6334}},  {midpoint_calls_draw, 0, {}, {-1, 26500}},
    {midpoint_calls_draw, 0, {}, {-1, 19169}}, {midpoint_calls_draw, 0, {}, {-1, 41}},
    {midpoint_calls_draw, 0, {}, {-1, 18467}}, {midpoint_calls_draw, 0, {}, {-1, 6334}},
    {midpoint_calls_draw, 0, {}, {-1, 26500}}, {midpoint_calls_draw, 0, {}, {-1, 19169}},
    {midpoint_calls_draw, 0, {}, {-1, 41}},    {midpoint_calls_draw, 0, {}, {-1, 41}},
    {midpoint_calls_draw, 0, {}, {-1, 41}},    {midpoint_calls_draw, 0, {}, {-1, 41}},
    {midpoint_calls_draw, 0, {}, {-1, 41}},    {midpoint_calls_draw, 0, {}, {-1, 18467}},
    {midpoint_calls_draw, 0, {}, {-1, 41}},    {midpoint_calls_draw, 0, {}, {-1, 18467}},
    {midpoint_calls_draw, 0, {}, {-1, 6334}},  {midpoint_calls_draw, 0, {}, {-1, 26500}},
    {midpoint_calls_draw, 0, {}, {-1, 41}},    {midpoint_calls_draw, 0, {}, {-1, 18467}},
    {midpoint_calls_draw, 0, {}, {-1, 6334}},  {midpoint_calls_draw, 0, {}, {-1, 41}},
    {midpoint_calls_draw, 0, {}, {-1, 18467}}, {midpoint_calls_draw, 0, {}, {-1, 6334}},
    {midpoint_calls_draw, 0, {}, {-1, 26500}}, {midpoint_calls_draw, 0, {}, {-1, 41}},
    {midpoint_calls_draw, 0, {}, {-1, 18467}}, {midpoint_calls_draw, 0, {}, {-1, 6334}},
    {midpoint_calls_draw, 0, {}, {-1, 26500}},
};

// End of reference cases wnpxrzznkj.
// Reference cases, generated: set tpzkgmqtgh, 2 cases. Do not edit by hand.
enum PuffBuffer : int8_t { puff_objects };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PuffRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PuffCase {
    PuffRef objects_smoke{};
    PuffRef objects_splash{};
    PuffRef smoke{};
    uint8_t result{};
    /// Index into puff_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PuffCase puff_cases[] = {
    {{puff_objects, 8}, {puff_objects, 8}, {puff_objects, 0}, 1u, 0, 1},
    {{puff_objects, 8}, {puff_objects, 8}, {puff_objects, 0}, 0u, 1, 1},
};

enum PuffCalled : uint8_t { puff_calls_step };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PuffCall {
    PuffCalled called{};
    uint8_t argument_count{};
    PuffRef arguments[1]{};
    PuffRef result{};
};

inline constexpr PuffCall puff_calls[] = {
    {puff_calls_step, 1, {{puff_objects, 0}}, {-1, 257}},
    {puff_calls_step, 1, {{puff_objects, 0}}, {-1, 256}},
};

// End of reference cases tpzkgmqtgh.
// Reference cases, generated: set vxxjxvjjqw, 2 cases. Do not edit by hand.
enum ReleaseBuffer : int8_t { release_device, release_palette };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseCase {
    ReleaseRef palette_ref{};
    ReleaseRef device_table{};
    uint32_t palette_handle{};
    /// Index into release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseCase release_cases[] = {
    {{release_palette, 0}, {release_device, 4}, 0u, 0, 0},
    {{release_palette, 0}, {release_device, 4}, 777u, 0, 5},
};

enum ReleaseCalled : uint8_t {
    release_calls_holder,
    release_calls_lock,
    release_calls_unlock,
    release_calls_create,
    release_calls_release,
    release_calls_upload,
    release_calls_refresh,
    release_calls_drop,
    release_calls_state,
    release_calls_points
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
    {release_calls_holder, 0, {}, {-1, 99}},
    {release_calls_lock, 1, {{-1, 99}}, {release_device, 0}},
    {release_calls_release, 2, {{release_device, 0}, {release_palette, 1024}}, {-1, 0}},
    {release_calls_holder, 0, {}, {-1, 99}},
    {release_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
};

// End of reference cases vxxjxvjjqw.
// Reference cases, generated: set gjgtjrhnqs, 5 cases. Do not edit by hand.
enum SampleBuffer : int8_t { sample_em, sample_out };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SampleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SampleCase {
    SampleRef em_ref{};
    SampleRef out_ref{};
    int32_t em_xy[2]{};
    int32_t em_ranges[4]{};
    /// Index into sample_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sample_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SampleCase sample_cases[] = {
    {{sample_em, 0}, {sample_out, 0}, {-12, 511}, {10, 40000, 300, -900}, 0, 16, 0, 2},
    {{sample_em, 0}, {sample_out, 0}, {-12, 511}, {3, -799, 1, 40000}, 16, 16, 2, 2},
    {{sample_em, 0},
     {sample_out, 0},
     {-12, 511},
     {0, 2147483647, -2, (-2147483647 - 1)},
     32,
     16,
     4,
     2},
    {{sample_em, 0}, {sample_out, 0}, {-12, 511}, {-1, 32767, 0, 32768}, 48, 16, 6, 2},
    {{sample_em, 0}, {sample_out, 0}, {-12, 511}, {0, 32768, 0, 65535}, 64, 16, 8, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SampleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SampleChange sample_changes[] = {
    {sample_out, 0, 0xf4},  {sample_out, 1, 0xff},  {sample_out, 2, 0xff},  {sample_out, 3, 0xff},
    {sample_out, 4, 0xff},  {sample_out, 5, 0x01},  {sample_out, 6, 0x00},  {sample_out, 7, 0x00},
    {sample_out, 12, 0x3c}, {sample_out, 13, 0x00}, {sample_out, 14, 0x00}, {sample_out, 15, 0x00},
    {sample_out, 16, 0x88}, {sample_out, 17, 0xfe}, {sample_out, 18, 0xff}, {sample_out, 19, 0xff},
    {sample_out, 0, 0xf4},  {sample_out, 1, 0xff},  {sample_out, 2, 0xff},  {sample_out, 3, 0xff},
    {sample_out, 4, 0xff},  {sample_out, 5, 0x01},  {sample_out, 6, 0x00},  {sample_out, 7, 0x00},
    {sample_out, 12, 0x02}, {sample_out, 13, 0x00}, {sample_out, 14, 0x00}, {sample_out, 15, 0x00},
    {sample_out, 16, 0x0f}, {sample_out, 17, 0x58}, {sample_out, 18, 0x00}, {sample_out, 19, 0x00},
    {sample_out, 0, 0xf4},  {sample_out, 1, 0xff},  {sample_out, 2, 0xff},  {sample_out, 3, 0xff},
    {sample_out, 4, 0xff},  {sample_out, 5, 0x01},  {sample_out, 6, 0x00},  {sample_out, 7, 0x00},
    {sample_out, 12, 0xff}, {sample_out, 13, 0xff}, {sample_out, 14, 0x00}, {sample_out, 15, 0x00},
    {sample_out, 16, 0x00}, {sample_out, 17, 0x00}, {sample_out, 18, 0xff}, {sample_out, 19, 0xff},
    {sample_out, 0, 0xf4},  {sample_out, 1, 0xff},  {sample_out, 2, 0xff},  {sample_out, 3, 0xff},
    {sample_out, 4, 0xff},  {sample_out, 5, 0x01},  {sample_out, 6, 0x00},  {sample_out, 7, 0x00},
    {sample_out, 12, 0x28}, {sample_out, 13, 0x00}, {sample_out, 14, 0x00}, {sample_out, 15, 0x00},
    {sample_out, 16, 0x23}, {sample_out, 17, 0x48}, {sample_out, 18, 0x00}, {sample_out, 19, 0x00},
    {sample_out, 0, 0xf4},  {sample_out, 1, 0xff},  {sample_out, 2, 0xff},  {sample_out, 3, 0xff},
    {sample_out, 4, 0xff},  {sample_out, 5, 0x01},  {sample_out, 6, 0x00},  {sample_out, 7, 0x00},
    {sample_out, 12, 0x29}, {sample_out, 13, 0x00}, {sample_out, 14, 0x00}, {sample_out, 15, 0x00},
    {sample_out, 16, 0x45}, {sample_out, 17, 0x90}, {sample_out, 18, 0x00}, {sample_out, 19, 0x00},
};

enum SampleCalled : uint8_t { sample_calls_draw };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SampleCall {
    SampleCalled called{};
    uint8_t argument_count{};
    SampleRef arguments[1]{};
    SampleRef result{};
};

inline constexpr SampleCall sample_calls[] = {
    {sample_calls_draw, 0, {}, {-1, 41}},
    {sample_calls_draw, 0, {}, {-1, 18467}},
    {sample_calls_draw, 0, {}, {-1, 41}},
    {sample_calls_draw, 0, {}, {-1, 18467}},
    {sample_calls_draw, 0, {}, {-1, 41}},
    {sample_calls_draw, 0, {}, {-1, 18467}},
    {sample_calls_draw, 0, {}, {-1, 41}},
    {sample_calls_draw, 0, {}, {-1, 18467}},
    {sample_calls_draw, 0, {}, {-1, 41}},
    {sample_calls_draw, 0, {}, {-1, 18467}},
};

// End of reference cases gjgtjrhnqs.
// Reference cases, generated: set kjznqmyzrm, 4 cases. Do not edit by hand.
enum SplashBuffer : int8_t { splash_device, splash_em, splash_nodes, splash_vertices, splash_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SplashRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SplashCase {
    SplashRef em_ref{};
    SplashRef device_table{};
    SplashRef em_head{};
    SplashRef em_vertices{};
    SplashRef nodes_link0{};
    SplashRef nodes_link1{};
    SplashRef nodes_link2{};
    SplashRef nodes_prev0{};
    SplashRef nodes_prev1{};
    SplashRef nodes_prev2{};
    int32_t nodes_depth{};
    uint32_t nodes_colour{};
    int32_t nodes_other_depth{};
    uint32_t nodes_other_colour{};
    int32_t nodes_first[3]{};
    int32_t nodes_second[3]{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    SplashRef world{};
    /// Index into splash_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into splash_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SplashCase splash_cases[] = {
    {{splash_em, 0},
     {splash_device, 4},
     {splash_nodes, 0},
     {splash_vertices, 0},
     {splash_nodes, 36},
     {splash_nodes, 72},
     {splash_nodes, 0},
     {splash_nodes, 72},
     {splash_nodes, 0},
     {splash_nodes, 36},
     16777219,
     3735928559u,
     -23,
     44u,
     {0, -196608, 3276800},
     {1310720, 65536, 4587520},
     {11, 10},
     {-11, -1, 9, 60},
     {splash_game, 0},
     0,
     63,
     0,
     6},
    {{splash_em, 0},
     {splash_device, 4},
     {splash_nodes, 0},
     {splash_vertices, 0},
     {splash_nodes, 36},
     {splash_nodes, 72},
     {splash_nodes, 0},
     {splash_nodes, 72},
     {splash_nodes, 0},
     {splash_nodes, 36},
     16777219,
     3735928559u,
     -23,
     44u,
     {0, -196608, 3276800},
     {1310720, 65536, 4587520},
     {11, 10},
     {1, -1, 9, 60},
     {splash_game, 0},
     63,
     35,
     6,
     6},
    {{splash_em, 0},
     {splash_device, 4},
     {splash_nodes, 0},
     {splash_vertices, 0},
     {splash_nodes, 36},
     {splash_nodes, 72},
     {splash_nodes, 0},
     {splash_nodes, 72},
     {splash_nodes, 0},
     {splash_nodes, 36},
     16777219,
     3735928559u,
     -23,
     44u,
     {0, -196608, 3276800},
     {1310720, 65536, 4587520},
     {11, 10},
     {10, -1, 9, 60},
     {splash_game, 0},
     98,
     7,
     12,
     4},
    {{splash_em, 0},
     {splash_device, 4},
     {splash_nodes, 0},
     {splash_vertices, 0},
     {splash_nodes, 0},
     {splash_nodes, 72},
     {splash_nodes, 0},
     {splash_nodes, 0},
     {splash_nodes, 0},
     {splash_nodes, 36},
     16777219,
     3735928559u,
     -23,
     44u,
     {0, -196608, 3276800},
     {1310720, 65536, 4587520},
     {11, 10},
     {0, -1, 9, 60},
     {splash_game, 0},
     105,
     0,
     16,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SplashChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SplashChange splash_changes[] = {
    {splash_nodes, 44, 0xf5},    {splash_nodes, 45, 0xff},    {splash_nodes, 46, 0xff},
    {splash_nodes, 47, 0xff},    {splash_nodes, 48, 0x2a},    {splash_nodes, 80, 0x09},
    {splash_nodes, 84, 0x3c},    {splash_vertices, 0, 0x00},  {splash_vertices, 1, 0x00},
    {splash_vertices, 2, 0x30},  {splash_vertices, 3, 0xc1},  {splash_vertices, 4, 0x00},
    {splash_vertices, 5, 0x00},  {splash_vertices, 6, 0x28},  {splash_vertices, 7, 0x42},
    {splash_vertices, 8, 0x02},  {splash_vertices, 9, 0x00},  {splash_vertices, 10, 0x80},
    {splash_vertices, 11, 0x4b}, {splash_vertices, 12, 0x00}, {splash_vertices, 13, 0x00},
    {splash_vertices, 14, 0x80}, {splash_vertices, 15, 0x3f}, {splash_vertices, 16, 0xef},
    {splash_vertices, 17, 0xbe}, {splash_vertices, 18, 0xad}, {splash_vertices, 19, 0xde},
    {splash_vertices, 24, 0x00}, {splash_vertices, 25, 0x00}, {splash_vertices, 26, 0x00},
    {splash_vertices, 27, 0x00}, {splash_vertices, 28, 0x00}, {splash_vertices, 29, 0x00},
    {splash_vertices, 30, 0x00}, {splash_vertices, 31, 0x00}, {splash_vertices, 32, 0x00},
    {splash_vertices, 33, 0x00}, {splash_vertices, 34, 0x10}, {splash_vertices, 35, 0x41},
    {splash_vertices, 36, 0x00}, {splash_vertices, 37, 0x00}, {splash_vertices, 38, 0x70},
    {splash_vertices, 39, 0x42}, {splash_vertices, 40, 0x00}, {splash_vertices, 41, 0x00},
    {splash_vertices, 42, 0xb8}, {splash_vertices, 43, 0xc1}, {splash_vertices, 44, 0x00},
    {splash_vertices, 45, 0x00}, {splash_vertices, 46, 0x80}, {splash_vertices, 47, 0x3f},
    {splash_vertices, 48, 0x2c}, {splash_vertices, 49, 0x00}, {splash_vertices, 50, 0x00},
    {splash_vertices, 51, 0x00}, {splash_vertices, 56, 0x00}, {splash_vertices, 57, 0x00},
    {splash_vertices, 58, 0x00}, {splash_vertices, 59, 0x00}, {splash_vertices, 60, 0x00},
    {splash_vertices, 61, 0x00}, {splash_vertices, 62, 0x00}, {splash_vertices, 63, 0x00},
    {splash_nodes, 44, 0xf5},    {splash_nodes, 45, 0xff},    {splash_nodes, 46, 0xff},
    {splash_nodes, 47, 0xff},    {splash_nodes, 48, 0x2a},    {splash_nodes, 80, 0x09},
    {splash_nodes, 84, 0x3c},    {splash_vertices, 0, 0x00},  {splash_vertices, 1, 0x00},
    {splash_vertices, 2, 0x10},  {splash_vertices, 3, 0x41},  {splash_vertices, 4, 0x00},
    {splash_vertices, 5, 0x00},  {splash_vertices, 6, 0x70},  {splash_vertices, 7, 0x42},
    {splash_vertices, 8, 0x00},  {splash_vertices, 9, 0x00},  {splash_vertices, 10, 0xb8},
    {splash_vertices, 11, 0xc1}, {splash_vertices, 12, 0x00}, {splash_vertices, 13, 0x00},
    {splash_vertices, 14, 0x80}, {splash_vertices, 15, 0x3f}, {splash_vertices, 16, 0x2c},
    {splash_vertices, 17, 0x00}, {splash_vertices, 18, 0x00}, {splash_vertices, 19, 0x00},
    {splash_vertices, 24, 0x00}, {splash_vertices, 25, 0x00}, {splash_vertices, 26, 0x00},
    {splash_vertices, 27, 0x00}, {splash_vertices, 28, 0x00}, {splash_vertices, 29, 0x00},
    {splash_vertices, 30, 0x00}, {splash_vertices, 31, 0x00}, {splash_nodes, 44, 0xf5},
    {splash_nodes, 45, 0xff},    {splash_nodes, 46, 0xff},    {splash_nodes, 47, 0xff},
    {splash_nodes, 48, 0x2a},    {splash_nodes, 80, 0x09},    {splash_nodes, 84, 0x3c},
};

enum SplashCalled : uint8_t {
    splash_calls_holder,
    splash_calls_lock,
    splash_calls_unlock,
    splash_calls_create,
    splash_calls_release,
    splash_calls_upload,
    splash_calls_refresh,
    splash_calls_drop,
    splash_calls_state,
    splash_calls_points
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SplashCall {
    SplashCalled called{};
    uint8_t argument_count{};
    SplashRef arguments[4]{};
    SplashRef result{};
};

inline constexpr SplashCall splash_calls[] = {
    {splash_calls_holder, 0, {}, {-1, 99}},
    {splash_calls_lock, 1, {{-1, 99}}, {splash_device, 0}},
    {splash_calls_state, 3, {{splash_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {splash_calls_points, 4, {{splash_device, 0}, {-1, 1}, {splash_vertices, 0}, {-1, 2}}, {-1, 0}},
    {splash_calls_holder, 0, {}, {-1, 99}},
    {splash_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {splash_calls_holder, 0, {}, {-1, 99}},
    {splash_calls_lock, 1, {{-1, 99}}, {splash_device, 0}},
    {splash_calls_state, 3, {{splash_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {splash_calls_points, 4, {{splash_device, 0}, {-1, 1}, {splash_vertices, 0}, {-1, 1}}, {-1, 0}},
    {splash_calls_holder, 0, {}, {-1, 99}},
    {splash_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {splash_calls_holder, 0, {}, {-1, 99}},
    {splash_calls_lock, 1, {{-1, 99}}, {splash_device, 0}},
    {splash_calls_holder, 0, {}, {-1, 99}},
    {splash_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {splash_calls_holder, 0, {}, {-1, 99}},
    {splash_calls_lock, 1, {{-1, 99}}, {splash_device, 0}},
    {splash_calls_holder, 0, {}, {-1, 99}},
    {splash_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
};

// End of reference cases kjznqmyzrm.
// Reference cases, generated: set gmsnysqzgp, 4 cases. Do not edit by hand.
enum SprayBuffer : int8_t { spray_device, spray_em, spray_nodes, spray_vertices, spray_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SprayRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SprayCase {
    SprayRef em_ref{};
    SprayRef device_table{};
    SprayRef em_head{};
    SprayRef em_vertices{};
    SprayRef nodes_link0{};
    SprayRef nodes_link1{};
    SprayRef nodes_link2{};
    SprayRef nodes_prev0{};
    SprayRef nodes_prev1{};
    SprayRef nodes_prev2{};
    int32_t nodes_depth{};
    uint32_t nodes_colour{};
    int32_t nodes_other_depth{};
    uint32_t nodes_other_colour{};
    int32_t nodes_first[3]{};
    int32_t nodes_second[3]{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    SprayRef world{};
    /// Index into spray_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into spray_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SprayCase spray_cases[] = {
    {{spray_em, 0},
     {spray_device, 4},
     {spray_nodes, 0},
     {spray_vertices, 0},
     {spray_nodes, 48},
     {spray_nodes, 96},
     {spray_nodes, 0},
     {spray_nodes, 96},
     {spray_nodes, 0},
     {spray_nodes, 48},
     16777219,
     3735928559u,
     -23,
     44u,
     {0, -196608, 3276800},
     {1310720, 65536, 4587520},
     {11, 10},
     {-11, -1, 9, 60},
     {spray_game, 0},
     0,
     63,
     0,
     6},
    {{spray_em, 0},
     {spray_device, 4},
     {spray_nodes, 0},
     {spray_vertices, 0},
     {spray_nodes, 48},
     {spray_nodes, 96},
     {spray_nodes, 0},
     {spray_nodes, 96},
     {spray_nodes, 0},
     {spray_nodes, 48},
     16777219,
     3735928559u,
     -23,
     44u,
     {0, -196608, 3276800},
     {1310720, 65536, 4587520},
     {11, 10},
     {1, -1, 9, 60},
     {spray_game, 0},
     63,
     35,
     6,
     6},
    {{spray_em, 0},
     {spray_device, 4},
     {spray_nodes, 0},
     {spray_vertices, 0},
     {spray_nodes, 48},
     {spray_nodes, 96},
     {spray_nodes, 0},
     {spray_nodes, 96},
     {spray_nodes, 0},
     {spray_nodes, 48},
     16777219,
     3735928559u,
     -23,
     44u,
     {0, -196608, 3276800},
     {1310720, 65536, 4587520},
     {11, 10},
     {10, -1, 9, 60},
     {spray_game, 0},
     98,
     7,
     12,
     4},
    {{spray_em, 0},
     {spray_device, 4},
     {spray_nodes, 0},
     {spray_vertices, 0},
     {spray_nodes, 0},
     {spray_nodes, 96},
     {spray_nodes, 0},
     {spray_nodes, 0},
     {spray_nodes, 0},
     {spray_nodes, 48},
     16777219,
     3735928559u,
     -23,
     44u,
     {0, -196608, 3276800},
     {1310720, 65536, 4587520},
     {11, 10},
     {0, -1, 9, 60},
     {spray_game, 0},
     105,
     0,
     16,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SprayChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SprayChange spray_changes[] = {
    {spray_nodes, 56, 0xf5},    {spray_nodes, 57, 0xff},    {spray_nodes, 58, 0xff},
    {spray_nodes, 59, 0xff},    {spray_nodes, 60, 0x2a},    {spray_nodes, 104, 0x09},
    {spray_nodes, 108, 0x3c},   {spray_vertices, 0, 0x00},  {spray_vertices, 1, 0x00},
    {spray_vertices, 2, 0x30},  {spray_vertices, 3, 0xc1},  {spray_vertices, 4, 0x00},
    {spray_vertices, 5, 0x00},  {spray_vertices, 6, 0x28},  {spray_vertices, 7, 0x42},
    {spray_vertices, 8, 0x02},  {spray_vertices, 9, 0x00},  {spray_vertices, 10, 0x80},
    {spray_vertices, 11, 0x4b}, {spray_vertices, 12, 0x00}, {spray_vertices, 13, 0x00},
    {spray_vertices, 14, 0x80}, {spray_vertices, 15, 0x3f}, {spray_vertices, 16, 0xef},
    {spray_vertices, 17, 0xbe}, {spray_vertices, 18, 0xad}, {spray_vertices, 19, 0xde},
    {spray_vertices, 24, 0x00}, {spray_vertices, 25, 0x00}, {spray_vertices, 26, 0x00},
    {spray_vertices, 27, 0x00}, {spray_vertices, 28, 0x00}, {spray_vertices, 29, 0x00},
    {spray_vertices, 30, 0x00}, {spray_vertices, 31, 0x00}, {spray_vertices, 32, 0x00},
    {spray_vertices, 33, 0x00}, {spray_vertices, 34, 0x10}, {spray_vertices, 35, 0x41},
    {spray_vertices, 36, 0x00}, {spray_vertices, 37, 0x00}, {spray_vertices, 38, 0x70},
    {spray_vertices, 39, 0x42}, {spray_vertices, 40, 0x00}, {spray_vertices, 41, 0x00},
    {spray_vertices, 42, 0xb8}, {spray_vertices, 43, 0xc1}, {spray_vertices, 44, 0x00},
    {spray_vertices, 45, 0x00}, {spray_vertices, 46, 0x80}, {spray_vertices, 47, 0x3f},
    {spray_vertices, 48, 0x2c}, {spray_vertices, 49, 0x00}, {spray_vertices, 50, 0x00},
    {spray_vertices, 51, 0x00}, {spray_vertices, 56, 0x00}, {spray_vertices, 57, 0x00},
    {spray_vertices, 58, 0x00}, {spray_vertices, 59, 0x00}, {spray_vertices, 60, 0x00},
    {spray_vertices, 61, 0x00}, {spray_vertices, 62, 0x00}, {spray_vertices, 63, 0x00},
    {spray_nodes, 56, 0xf5},    {spray_nodes, 57, 0xff},    {spray_nodes, 58, 0xff},
    {spray_nodes, 59, 0xff},    {spray_nodes, 60, 0x2a},    {spray_nodes, 104, 0x09},
    {spray_nodes, 108, 0x3c},   {spray_vertices, 0, 0x00},  {spray_vertices, 1, 0x00},
    {spray_vertices, 2, 0x10},  {spray_vertices, 3, 0x41},  {spray_vertices, 4, 0x00},
    {spray_vertices, 5, 0x00},  {spray_vertices, 6, 0x70},  {spray_vertices, 7, 0x42},
    {spray_vertices, 8, 0x00},  {spray_vertices, 9, 0x00},  {spray_vertices, 10, 0xb8},
    {spray_vertices, 11, 0xc1}, {spray_vertices, 12, 0x00}, {spray_vertices, 13, 0x00},
    {spray_vertices, 14, 0x80}, {spray_vertices, 15, 0x3f}, {spray_vertices, 16, 0x2c},
    {spray_vertices, 17, 0x00}, {spray_vertices, 18, 0x00}, {spray_vertices, 19, 0x00},
    {spray_vertices, 24, 0x00}, {spray_vertices, 25, 0x00}, {spray_vertices, 26, 0x00},
    {spray_vertices, 27, 0x00}, {spray_vertices, 28, 0x00}, {spray_vertices, 29, 0x00},
    {spray_vertices, 30, 0x00}, {spray_vertices, 31, 0x00}, {spray_nodes, 56, 0xf5},
    {spray_nodes, 57, 0xff},    {spray_nodes, 58, 0xff},    {spray_nodes, 59, 0xff},
    {spray_nodes, 60, 0x2a},    {spray_nodes, 104, 0x09},   {spray_nodes, 108, 0x3c},
};

enum SprayCalled : uint8_t {
    spray_calls_holder,
    spray_calls_lock,
    spray_calls_unlock,
    spray_calls_create,
    spray_calls_release,
    spray_calls_upload,
    spray_calls_refresh,
    spray_calls_drop,
    spray_calls_state,
    spray_calls_points
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SprayCall {
    SprayCalled called{};
    uint8_t argument_count{};
    SprayRef arguments[4]{};
    SprayRef result{};
};

inline constexpr SprayCall spray_calls[] = {
    {spray_calls_holder, 0, {}, {-1, 99}},
    {spray_calls_lock, 1, {{-1, 99}}, {spray_device, 0}},
    {spray_calls_state, 3, {{spray_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {spray_calls_points, 4, {{spray_device, 0}, {-1, 1}, {spray_vertices, 0}, {-1, 2}}, {-1, 0}},
    {spray_calls_holder, 0, {}, {-1, 99}},
    {spray_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {spray_calls_holder, 0, {}, {-1, 99}},
    {spray_calls_lock, 1, {{-1, 99}}, {spray_device, 0}},
    {spray_calls_state, 3, {{spray_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {spray_calls_points, 4, {{spray_device, 0}, {-1, 1}, {spray_vertices, 0}, {-1, 1}}, {-1, 0}},
    {spray_calls_holder, 0, {}, {-1, 99}},
    {spray_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {spray_calls_holder, 0, {}, {-1, 99}},
    {spray_calls_lock, 1, {{-1, 99}}, {spray_device, 0}},
    {spray_calls_holder, 0, {}, {-1, 99}},
    {spray_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {spray_calls_holder, 0, {}, {-1, 99}},
    {spray_calls_lock, 1, {{-1, 99}}, {spray_device, 0}},
    {spray_calls_holder, 0, {}, {-1, 99}},
    {spray_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
};

// End of reference cases gmsnysqzgp.
// Reference cases, generated: set xjrttqmqjk, 2 cases. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VariantsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct VariantsCase {
    uint32_t size_a{};
    uint32_t table_a{};
    uint32_t size_b{};
    uint32_t table_b{};
    uint32_t size_c{};
    uint32_t table_c{};
    bool size_a_written{};
    uint32_t size_a_after{};
    bool table_a_written{};
    uint32_t table_a_after{};
    bool size_b_written{};
    uint32_t size_b_after{};
    bool table_b_written{};
    uint32_t table_b_after{};
    bool size_c_written{};
    uint32_t size_c_after{};
    bool table_c_written{};
    uint32_t table_c_after{};
    /// Index into variants_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr VariantsCase variants_cases[] = {
    {6u, 100u, 7u, 0u, 8u, 200u, true, 0u, true, 0u, true, 0u, false, 0, true, 0u, true, 0u, 0, 2},
    {6u, 0u, 7u, 47u, 8u, 0u, true, 0u, false, 0, true, 0u, true, 0u, true, 0u, false, 0, 2, 1},
};

enum VariantsCalled : uint8_t { variants_calls_free };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct VariantsCall {
    VariantsCalled called{};
    uint8_t argument_count{};
    VariantsRef arguments[1]{};
    VariantsRef result{};
};

inline constexpr VariantsCall variants_calls[] = {
    {variants_calls_free, 1, {{-1, 100}}, {-1, 0}},
    {variants_calls_free, 1, {{-1, 200}}, {-1, 0}},
    {variants_calls_free, 1, {{-1, 47}}, {-1, 0}},
};

// End of reference cases xjrttqmqjk.
// Reference cases, generated: set khwghsgxky, 4 cases. Do not edit by hand.
enum VelocityBuffer : int8_t { velocity_p };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VelocityRef {
    int8_t buffer{};
    int64_t offset{};
};

struct VelocityCase {
    VelocityRef p_ref{};
    int32_t p_words[9]{};
    uint8_t result{};
    /// Index into velocity_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr VelocityCase velocity_cases[] = {
    {{velocity_p, 0}, {2147483647, (-2147483647 - 1), 39, 5, -7, -49, 89, 2, 17}, 1u, 0, 13},
    {{velocity_p, 0}, {2147483647, (-2147483647 - 1), 39, 5, -7, -49, 89, 1, 17}, 0u, 13, 13},
    {{velocity_p, 0}, {2147483647, (-2147483647 - 1), 39, 5, -7, -49, 89, 0, 17}, 0u, 26, 16},
    {{velocity_p, 0},
     {2147483647, (-2147483647 - 1), 39, 5, -7, -49, 89, (-2147483647 - 1), 17},
     1u,
     42,
     16},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct VelocityChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr VelocityChange velocity_changes[] = {
    {velocity_p, 0, 0x04},  {velocity_p, 1, 0x00},  {velocity_p, 2, 0x00},  {velocity_p, 3, 0x80},
    {velocity_p, 4, 0xf9},  {velocity_p, 5, 0xff},  {velocity_p, 6, 0xff},  {velocity_p, 7, 0x7f},
    {velocity_p, 8, 0xf6},  {velocity_p, 9, 0xff},  {velocity_p, 10, 0xff}, {velocity_p, 11, 0xff},
    {velocity_p, 28, 0x01}, {velocity_p, 0, 0x04},  {velocity_p, 1, 0x00},  {velocity_p, 2, 0x00},
    {velocity_p, 3, 0x80},  {velocity_p, 4, 0xf9},  {velocity_p, 5, 0xff},  {velocity_p, 6, 0xff},
    {velocity_p, 7, 0x7f},  {velocity_p, 8, 0xf6},  {velocity_p, 9, 0xff},  {velocity_p, 10, 0xff},
    {velocity_p, 11, 0xff}, {velocity_p, 28, 0x00}, {velocity_p, 0, 0x04},  {velocity_p, 1, 0x00},
    {velocity_p, 2, 0x00},  {velocity_p, 3, 0x80},  {velocity_p, 4, 0xf9},  {velocity_p, 5, 0xff},
    {velocity_p, 6, 0xff},  {velocity_p, 7, 0x7f},  {velocity_p, 8, 0xf6},  {velocity_p, 9, 0xff},
    {velocity_p, 10, 0xff}, {velocity_p, 11, 0xff}, {velocity_p, 28, 0xff}, {velocity_p, 29, 0xff},
    {velocity_p, 30, 0xff}, {velocity_p, 31, 0xff}, {velocity_p, 0, 0x04},  {velocity_p, 1, 0x00},
    {velocity_p, 2, 0x00},  {velocity_p, 3, 0x80},  {velocity_p, 4, 0xf9},  {velocity_p, 5, 0xff},
    {velocity_p, 6, 0xff},  {velocity_p, 7, 0x7f},  {velocity_p, 8, 0xf6},  {velocity_p, 9, 0xff},
    {velocity_p, 10, 0xff}, {velocity_p, 11, 0xff}, {velocity_p, 28, 0xff}, {velocity_p, 29, 0xff},
    {velocity_p, 30, 0xff}, {velocity_p, 31, 0x7f},
};
// End of reference cases khwghsgxky.

// Reference cases, generated: set zpssznspsp, 3 cases. Do not edit by hand.
enum CopyEmittersBuffer : int8_t {
    copy_emitters_device,
    copy_emitters_effect,
    copy_emitters_nodes,
    copy_emitters_source,
    copy_emitters_cells,
    copy_emitters_samples,
    copy_emitters_refs,
    copy_emitters_line,
    copy_emitters_spray,
    copy_emitters_temp,
    copy_emitters_burst
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CopyEmittersRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CopyEmittersCase {
    CopyEmittersRef effect_ref{};
    CopyEmittersRef source_ref{};
    CopyEmittersRef device_table{};
    CopyEmittersRef nodes_links[2]{};
    int32_t source_layout[10]{};
    uint16_t source_flags{};
    CopyEmittersRef source_begin{};
    CopyEmittersRef source_end{};
    uint32_t source_red{};
    uint32_t source_blue{};
    uint16_t source_light{};
    uint16_t source_dark{};
    CopyEmittersRef refs_items[3]{};
    uint8_t refs_line[65]{};
    uint8_t refs_spray[68]{};
    uint8_t refs_burst[52]{};
    CopyEmittersRef result{};
    /// Index into copy_emitters_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into copy_emitters_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CopyEmittersCase copy_emitters_cases[] = {
    {{copy_emitters_effect, 0},
     {copy_emitters_source, 0},
     {copy_emitters_device, 4},
     {{-1, 0}, {-1, 0}},
     {65, 5, 4, 4, 3, -9, 22, 87, 560, -56},
     257u,
     {copy_emitters_refs, 0},
     {copy_emitters_refs, 4},
     5u,
     135u,
     201u,
     307u,
     {{copy_emitters_refs, 32}, {-1, 0}, {-1, 0}},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {16u, 174u, 162u, 0u, 117u, 110u, 107u, 110u, 111u, 119u, 110u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u, 0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u, 0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u, 0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {copy_emitters_effect, 0},
     0,
     51,
     0,
     16},
    {{copy_emitters_effect, 0},
     {copy_emitters_source, 0},
     {copy_emitters_device, 4},
     {{-1, 0}, {-1, 0}},
     {65, 40, 8, 4, 3, -9, 22, 1, 8463, -56},
     257u,
     {copy_emitters_refs, 0},
     {copy_emitters_refs, 12},
     5u,
     135u,
     201u,
     307u,
     {{copy_emitters_refs, 128}, {copy_emitters_refs, 32}, {copy_emitters_refs, 224}},
     {16u,  38u,  168u, 0u,   108u, 105u, 110u, 101u, 32u, 108u, 105u, 103u, 104u,
      116u, 110u, 105u, 110u, 103u, 0u,   0u,   0u,   0u,  0u,   0u,   0u,   0u,
      0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,  0u,   20u,  3u,   0u,
      0u,   11u,  2u,   0u,   0u,   7u,   0u,   0u,   0u,  3u,   0u,   0u,   0u,
      4u,   7u,   0u,   0u,   1u,   2u,   0u,   0u,   0u,  17u,  0u,   0u,   0u},
     {16u, 174u, 162u, 0u, 115u, 112u, 114u, 97u, 121u, 0u,  0u, 0u, 0u, 0u,   0u,   0u,   0u,
      0u,  0u,   0u,   0u, 0u,   0u,   0u,   0u,  0u,   0u,  0u, 0u, 0u, 0u,   0u,   0u,   0u,
      0u,  0u,   3u,   2u, 0u,   0u,   255u, 2u,  0u,   0u,  9u, 0u, 0u, 0u,   6u,   0u,   0u,
      0u,  10u,  0u,   0u, 0u,   64u,  156u, 0u,  0u,   44u, 1u, 0u, 0u, 124u, 252u, 255u, 255u},
     {16u, 38u, 139u, 0u, 98u, 117u, 114u, 115u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,   0u, 0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      19u, 0u,  0u,   0u, 28u, 0u,   0u,   0u,   17u,  0u, 0u, 0u, 5u, 0u, 0u, 0u},
     {copy_emitters_effect, 0},
     51,
     169,
     16,
     23},
    {{copy_emitters_effect, 0},
     {copy_emitters_source, 0},
     {copy_emitters_device, 4},
     {{-1, 0}, {-1, 0}},
     {65, 40, 8, 4, 3, -9, 22, 1, 8463, -56},
     257u,
     {copy_emitters_refs, 0},
     {copy_emitters_refs, 8},
     5u,
     135u,
     201u,
     307u,
     {{copy_emitters_refs, 128}, {copy_emitters_refs, 32}, {-1, 0}},
     {16u,  38u,  168u, 0u,   108u, 105u, 110u, 101u, 32u, 108u, 105u, 103u, 104u,
      116u, 110u, 105u, 110u, 103u, 0u,   0u,   0u,   0u,  0u,   0u,   0u,   0u,
      0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,  0u,   20u,  3u,   0u,
      0u,   11u,  2u,   0u,   0u,   7u,   0u,   0u,   0u,  3u,   0u,   0u,   0u,
      4u,   7u,   0u,   0u,   1u,   2u,   0u,   0u,   0u,  17u,  0u,   0u,   0u},
     {16u, 174u, 162u, 0u, 115u, 112u, 114u, 97u, 121u, 0u,  0u, 0u, 0u, 0u,   0u,   0u,   0u,
      0u,  0u,   0u,   0u, 0u,   0u,   0u,   0u,  0u,   0u,  0u, 0u, 0u, 0u,   0u,   0u,   0u,
      0u,  0u,   3u,   2u, 0u,   0u,   255u, 2u,  0u,   0u,  9u, 0u, 0u, 0u,   6u,   0u,   0u,
      0u,  10u,  0u,   0u, 0u,   64u,  156u, 0u,  0u,   44u, 1u, 0u, 0u, 124u, 252u, 255u, 255u},
     {16u, 38u, 139u, 0u, 98u, 117u, 114u, 115u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,  0u,   0u, 0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      19u, 0u,  0u,   0u, 28u, 0u,   0u,   0u,   17u,  0u, 0u, 0u, 5u, 0u, 0u, 0u},
     {copy_emitters_effect, 0},
     220,
     141,
     39,
     20},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CopyEmittersChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CopyEmittersChange copy_emitters_changes[] = {
    {copy_emitters_effect, 0, 0x43},    {copy_emitters_effect, 4, 0x05},
    {copy_emitters_effect, 8, 0x04},    {copy_emitters_effect, 12, 0x04},
    {copy_emitters_effect, 16, 0x03},   {copy_emitters_effect, 20, 0xf7},
    {copy_emitters_effect, 21, 0xff},   {copy_emitters_effect, 22, 0xff},
    {copy_emitters_effect, 23, 0xff},   {copy_emitters_effect, 24, 0x16},
    {copy_emitters_effect, 28, 0x57},   {copy_emitters_effect, 32, 0x30},
    {copy_emitters_effect, 33, 0x02},   {copy_emitters_effect, 36, 0xc8},
    {copy_emitters_effect, 37, 0xff},   {copy_emitters_effect, 38, 0xff},
    {copy_emitters_effect, 39, 0xff},   {copy_emitters_effect, 40, 0x01},
    {copy_emitters_effect, 41, 0x01},   {copy_emitters_effect, 42, 0x38},
    {copy_emitters_effect, 46, 0x2c},   {copy_emitters_effect, 47, 0x24},
    {copy_emitters_effect, 49, 0x38},   {copy_emitters_effect, 50, 0x30},
    {copy_emitters_effect, 51, 0x24},   {copy_emitters_effect, 53, 0x38},
    {copy_emitters_effect, 54, 0x30},   {copy_emitters_effect, 55, 0x24},
    {copy_emitters_effect, 57, 0x38},   {copy_emitters_effect, 58, 0x05},
    {copy_emitters_effect, 1078, 0x87}, {copy_emitters_effect, 1082, 0x5f},
    {copy_emitters_effect, 1086, 0xc9}, {copy_emitters_effect, 1596, 0x33},
    {copy_emitters_effect, 1597, 0x01}, {copy_emitters_effect, 1598, 0x2b},
    {copy_emitters_effect, 1603, 0x20}, {copy_emitters_effect, 1605, 0x38},
    {copy_emitters_effect, 1607, 0x22}, {copy_emitters_effect, 1609, 0x38},
    {copy_emitters_effect, 1610, 0x38}, {copy_emitters_effect, 1615, 0x18},
    {copy_emitters_effect, 1617, 0x38}, {copy_emitters_nodes, 1, 0x18},
    {copy_emitters_nodes, 3, 0x38},     {copy_emitters_nodes, 5, 0x18},
    {copy_emitters_nodes, 7, 0x38},     {copy_emitters_refs, 300, 0x00},
    {copy_emitters_refs, 301, 0x00},    {copy_emitters_refs, 302, 0x00},
    {copy_emitters_refs, 303, 0x00},    {copy_emitters_effect, 0, 0x43},
    {copy_emitters_effect, 4, 0x28},    {copy_emitters_effect, 8, 0x08},
    {copy_emitters_effect, 12, 0x04},   {copy_emitters_effect, 16, 0x03},
    {copy_emitters_effect, 20, 0xf7},   {copy_emitters_effect, 21, 0xff},
    {copy_emitters_effect, 22, 0xff},   {copy_emitters_effect, 23, 0xff},
    {copy_emitters_effect, 24, 0x16},   {copy_emitters_effect, 28, 0x01},
    {copy_emitters_effect, 32, 0x0f},   {copy_emitters_effect, 33, 0x21},
    {copy_emitters_effect, 36, 0xc8},   {copy_emitters_effect, 37, 0xff},
    {copy_emitters_effect, 38, 0xff},   {copy_emitters_effect, 39, 0xff},
    {copy_emitters_effect, 40, 0x01},   {copy_emitters_effect, 41, 0x01},
    {copy_emitters_effect, 42, 0x38},   {copy_emitters_effect, 46, 0x2c},
    {copy_emitters_effect, 47, 0x24},   {copy_emitters_effect, 49, 0x38},
    {copy_emitters_effect, 50, 0x38},   {copy_emitters_effect, 51, 0x24},
    {copy_emitters_effect, 53, 0x38},   {copy_emitters_effect, 54, 0x3c},
    {copy_emitters_effect, 55, 0x24},   {copy_emitters_effect, 57, 0x38},
    {copy_emitters_effect, 58, 0x05},   {copy_emitters_effect, 1078, 0x87},
    {copy_emitters_effect, 1082, 0x5f}, {copy_emitters_effect, 1086, 0xc9},
    {copy_emitters_effect, 1596, 0x33}, {copy_emitters_effect, 1597, 0x01},
    {copy_emitters_effect, 1598, 0x2b}, {copy_emitters_effect, 1603, 0x20},
    {copy_emitters_effect, 1605, 0x38}, {copy_emitters_effect, 1607, 0x22},
    {copy_emitters_effect, 1609, 0x38}, {copy_emitters_effect, 1610, 0x38},
    {copy_emitters_effect, 1615, 0x18}, {copy_emitters_effect, 1617, 0x38},
    {copy_emitters_nodes, 1, 0x18},     {copy_emitters_nodes, 3, 0x38},
    {copy_emitters_nodes, 5, 0x18},     {copy_emitters_nodes, 7, 0x38},
    {copy_emitters_refs, 301, 0x25},    {copy_emitters_refs, 303, 0x38},
    {copy_emitters_refs, 305, 0x26},    {copy_emitters_refs, 307, 0x38},
    {copy_emitters_refs, 309, 0x28},    {copy_emitters_refs, 311, 0x38},
    {copy_emitters_line, 0, 0x10},      {copy_emitters_line, 1, 0x26},
    {copy_emitters_line, 2, 0xa8},      {copy_emitters_line, 3, 0x00},
    {copy_emitters_line, 4, 0x6c},      {copy_emitters_line, 5, 0x69},
    {copy_emitters_line, 6, 0x6e},      {copy_emitters_line, 7, 0x65},
    {copy_emitters_line, 8, 0x20},      {copy_emitters_line, 9, 0x6c},
    {copy_emitters_line, 10, 0x69},     {copy_emitters_line, 11, 0x67},
    {copy_emitters_line, 12, 0x68},     {copy_emitters_line, 13, 0x74},
    {copy_emitters_line, 14, 0x6e},     {copy_emitters_line, 15, 0x69},
    {copy_emitters_line, 16, 0x6e},     {copy_emitters_line, 17, 0x67},
    {copy_emitters_line, 18, 0x00},     {copy_emitters_line, 36, 0x14},
    {copy_emitters_line, 37, 0x03},     {copy_emitters_line, 38, 0x00},
    {copy_emitters_line, 39, 0x00},     {copy_emitters_line, 40, 0x0b},
    {copy_emitters_line, 41, 0x02},     {copy_emitters_line, 42, 0x00},
    {copy_emitters_line, 43, 0x00},     {copy_emitters_line, 44, 0x07},
    {copy_emitters_line, 45, 0x00},     {copy_emitters_line, 46, 0x00},
    {copy_emitters_line, 47, 0x00},     {copy_emitters_line, 48, 0x00},
    {copy_emitters_line, 49, 0x00},     {copy_emitters_line, 50, 0x00},
    {copy_emitters_line, 51, 0x00},     {copy_emitters_line, 52, 0x04},
    {copy_emitters_line, 53, 0x07},     {copy_emitters_line, 54, 0x00},
    {copy_emitters_line, 55, 0x00},     {copy_emitters_line, 56, 0x01},
    {copy_emitters_line, 57, 0x02},     {copy_emitters_line, 58, 0x00},
    {copy_emitters_line, 59, 0x00},     {copy_emitters_line, 60, 0x00},
    {copy_emitters_line, 61, 0x00},     {copy_emitters_line, 62, 0x11},
    {copy_emitters_line, 63, 0x00},     {copy_emitters_line, 64, 0x38},
    {copy_emitters_spray, 0, 0x10},     {copy_emitters_spray, 1, 0xae},
    {copy_emitters_spray, 2, 0xa2},     {copy_emitters_spray, 3, 0x00},
    {copy_emitters_spray, 4, 0x73},     {copy_emitters_spray, 5, 0x70},
    {copy_emitters_spray, 6, 0x72},     {copy_emitters_spray, 7, 0x61},
    {copy_emitters_spray, 8, 0x79},     {copy_emitters_spray, 9, 0x00},
    {copy_emitters_spray, 36, 0x03},    {copy_emitters_spray, 37, 0x02},
    {copy_emitters_spray, 38, 0x00},    {copy_emitters_spray, 39, 0x00},
    {copy_emitters_spray, 40, 0xff},    {copy_emitters_spray, 41, 0x02},
    {copy_emitters_spray, 42, 0x00},    {copy_emitters_spray, 43, 0x00},
    {copy_emitters_spray, 44, 0x09},    {copy_emitters_spray, 45, 0x00},
    {copy_emitters_spray, 46, 0x00},    {copy_emitters_spray, 47, 0x00},
    {copy_emitters_spray, 48, 0x00},    {copy_emitters_spray, 49, 0x00},
    {copy_emitters_spray, 50, 0x00},    {copy_emitters_spray, 51, 0x00},
    {copy_emitters_spray, 52, 0x0a},    {copy_emitters_spray, 53, 0x00},
    {copy_emitters_spray, 54, 0x00},    {copy_emitters_spray, 55, 0x00},
    {copy_emitters_spray, 56, 0x40},    {copy_emitters_spray, 57, 0x9c},
    {copy_emitters_spray, 58, 0x00},    {copy_emitters_spray, 59, 0x00},
    {copy_emitters_spray, 60, 0x2c},    {copy_emitters_spray, 61, 0x01},
    {copy_emitters_spray, 62, 0x00},    {copy_emitters_spray, 63, 0x00},
    {copy_emitters_spray, 64, 0x7c},    {copy_emitters_spray, 65, 0xfc},
    {copy_emitters_spray, 66, 0xff},    {copy_emitters_spray, 67, 0xff},
    {copy_emitters_burst, 0, 0x10},     {copy_emitters_burst, 1, 0x26},
    {copy_emitters_burst, 2, 0x8b},     {copy_emitters_burst, 3, 0x00},
    {copy_emitters_burst, 4, 0x62},     {copy_emitters_burst, 5, 0x75},
    {copy_emitters_burst, 6, 0x72},     {copy_emitters_burst, 7, 0x73},
    {copy_emitters_burst, 8, 0x74},     {copy_emitters_burst, 9, 0x00},
    {copy_emitters_burst, 36, 0x13},    {copy_emitters_burst, 37, 0x00},
    {copy_emitters_burst, 38, 0x00},    {copy_emitters_burst, 39, 0x00},
    {copy_emitters_burst, 40, 0x1c},    {copy_emitters_burst, 41, 0x00},
    {copy_emitters_burst, 42, 0x00},    {copy_emitters_burst, 43, 0x00},
    {copy_emitters_burst, 44, 0x11},    {copy_emitters_burst, 45, 0x00},
    {copy_emitters_burst, 46, 0x00},    {copy_emitters_burst, 47, 0x00},
    {copy_emitters_burst, 48, 0x00},    {copy_emitters_burst, 49, 0x00},
    {copy_emitters_burst, 50, 0x00},    {copy_emitters_burst, 51, 0x00},
    {copy_emitters_effect, 0, 0x43},    {copy_emitters_effect, 4, 0x28},
    {copy_emitters_effect, 8, 0x08},    {copy_emitters_effect, 12, 0x04},
    {copy_emitters_effect, 16, 0x03},   {copy_emitters_effect, 20, 0xf7},
    {copy_emitters_effect, 21, 0xff},   {copy_emitters_effect, 22, 0xff},
    {copy_emitters_effect, 23, 0xff},   {copy_emitters_effect, 24, 0x16},
    {copy_emitters_effect, 28, 0x01},   {copy_emitters_effect, 32, 0x0f},
    {copy_emitters_effect, 33, 0x21},   {copy_emitters_effect, 36, 0xc8},
    {copy_emitters_effect, 37, 0xff},   {copy_emitters_effect, 38, 0xff},
    {copy_emitters_effect, 39, 0xff},   {copy_emitters_effect, 40, 0x01},
    {copy_emitters_effect, 41, 0x01},   {copy_emitters_effect, 42, 0x38},
    {copy_emitters_effect, 46, 0x2c},   {copy_emitters_effect, 47, 0x24},
    {copy_emitters_effect, 49, 0x38},   {copy_emitters_effect, 50, 0x34},
    {copy_emitters_effect, 51, 0x24},   {copy_emitters_effect, 53, 0x38},
    {copy_emitters_effect, 54, 0x34},   {copy_emitters_effect, 55, 0x24},
    {copy_emitters_effect, 57, 0x38},   {copy_emitters_effect, 58, 0x05},
    {copy_emitters_effect, 1078, 0x87}, {copy_emitters_effect, 1082, 0x5f},
    {copy_emitters_effect, 1086, 0xc9}, {copy_emitters_effect, 1596, 0x33},
    {copy_emitters_effect, 1597, 0x01}, {copy_emitters_effect, 1598, 0x2b},
    {copy_emitters_effect, 1603, 0x20}, {copy_emitters_effect, 1605, 0x38},
    {copy_emitters_effect, 1607, 0x22}, {copy_emitters_effect, 1609, 0x38},
    {copy_emitters_effect, 1610, 0x38}, {copy_emitters_effect, 1615, 0x18},
    {copy_emitters_effect, 1617, 0x38}, {copy_emitters_nodes, 1, 0x18},
    {copy_emitters_nodes, 3, 0x38},     {copy_emitters_nodes, 5, 0x18},
    {copy_emitters_nodes, 7, 0x38},     {copy_emitters_refs, 301, 0x25},
    {copy_emitters_refs, 303, 0x38},    {copy_emitters_refs, 305, 0x26},
    {copy_emitters_refs, 307, 0x38},    {copy_emitters_line, 0, 0x10},
    {copy_emitters_line, 1, 0x26},      {copy_emitters_line, 2, 0xa8},
    {copy_emitters_line, 3, 0x00},      {copy_emitters_line, 4, 0x6c},
    {copy_emitters_line, 5, 0x69},      {copy_emitters_line, 6, 0x6e},
    {copy_emitters_line, 7, 0x65},      {copy_emitters_line, 8, 0x20},
    {copy_emitters_line, 9, 0x6c},      {copy_emitters_line, 10, 0x69},
    {copy_emitters_line, 11, 0x67},     {copy_emitters_line, 12, 0x68},
    {copy_emitters_line, 13, 0x74},     {copy_emitters_line, 14, 0x6e},
    {copy_emitters_line, 15, 0x69},     {copy_emitters_line, 16, 0x6e},
    {copy_emitters_line, 17, 0x67},     {copy_emitters_line, 18, 0x00},
    {copy_emitters_line, 36, 0x14},     {copy_emitters_line, 37, 0x03},
    {copy_emitters_line, 38, 0x00},     {copy_emitters_line, 39, 0x00},
    {copy_emitters_line, 40, 0x0b},     {copy_emitters_line, 41, 0x02},
    {copy_emitters_line, 42, 0x00},     {copy_emitters_line, 43, 0x00},
    {copy_emitters_line, 44, 0x07},     {copy_emitters_line, 45, 0x00},
    {copy_emitters_line, 46, 0x00},     {copy_emitters_line, 47, 0x00},
    {copy_emitters_line, 48, 0x00},     {copy_emitters_line, 49, 0x00},
    {copy_emitters_line, 50, 0x00},     {copy_emitters_line, 51, 0x00},
    {copy_emitters_line, 52, 0x04},     {copy_emitters_line, 53, 0x07},
    {copy_emitters_line, 54, 0x00},     {copy_emitters_line, 55, 0x00},
    {copy_emitters_line, 56, 0x01},     {copy_emitters_line, 57, 0x02},
    {copy_emitters_line, 58, 0x00},     {copy_emitters_line, 59, 0x00},
    {copy_emitters_line, 60, 0x00},     {copy_emitters_line, 61, 0x00},
    {copy_emitters_line, 62, 0x11},     {copy_emitters_line, 63, 0x00},
    {copy_emitters_line, 64, 0x38},     {copy_emitters_spray, 0, 0x10},
    {copy_emitters_spray, 1, 0xae},     {copy_emitters_spray, 2, 0xa2},
    {copy_emitters_spray, 3, 0x00},     {copy_emitters_spray, 4, 0x73},
    {copy_emitters_spray, 5, 0x70},     {copy_emitters_spray, 6, 0x72},
    {copy_emitters_spray, 7, 0x61},     {copy_emitters_spray, 8, 0x79},
    {copy_emitters_spray, 9, 0x00},     {copy_emitters_spray, 36, 0x03},
    {copy_emitters_spray, 37, 0x02},    {copy_emitters_spray, 38, 0x00},
    {copy_emitters_spray, 39, 0x00},    {copy_emitters_spray, 40, 0xff},
    {copy_emitters_spray, 41, 0x02},    {copy_emitters_spray, 42, 0x00},
    {copy_emitters_spray, 43, 0x00},    {copy_emitters_spray, 44, 0x09},
    {copy_emitters_spray, 45, 0x00},    {copy_emitters_spray, 46, 0x00},
    {copy_emitters_spray, 47, 0x00},    {copy_emitters_spray, 48, 0x00},
    {copy_emitters_spray, 49, 0x00},    {copy_emitters_spray, 50, 0x00},
    {copy_emitters_spray, 51, 0x00},    {copy_emitters_spray, 52, 0x0a},
    {copy_emitters_spray, 53, 0x00},    {copy_emitters_spray, 54, 0x00},
    {copy_emitters_spray, 55, 0x00},    {copy_emitters_spray, 56, 0x40},
    {copy_emitters_spray, 57, 0x9c},    {copy_emitters_spray, 58, 0x00},
    {copy_emitters_spray, 59, 0x00},    {copy_emitters_spray, 60, 0x2c},
    {copy_emitters_spray, 61, 0x01},    {copy_emitters_spray, 62, 0x00},
    {copy_emitters_spray, 63, 0x00},    {copy_emitters_spray, 64, 0x7c},
    {copy_emitters_spray, 65, 0xfc},    {copy_emitters_spray, 66, 0xff},
    {copy_emitters_spray, 67, 0xff},
};

enum CopyEmittersCalled : uint8_t {
    copy_emitters_calls_holder,
    copy_emitters_calls_lock,
    copy_emitters_calls_unlock,
    copy_emitters_calls_create,
    copy_emitters_calls_release,
    copy_emitters_calls_upload,
    copy_emitters_calls_refresh,
    copy_emitters_calls_drop,
    copy_emitters_calls_state,
    copy_emitters_calls_points,
    copy_emitters_calls_allocate,
    copy_emitters_calls_name,
    copy_emitters_calls_erase
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CopyEmittersCall {
    CopyEmittersCalled called{};
    uint8_t argument_count{};
    CopyEmittersRef arguments[6]{};
    CopyEmittersRef result{};
};

inline constexpr CopyEmittersCall copy_emitters_calls[] = {
    {copy_emitters_calls_holder, 0, {}, {-1, 99}},
    {copy_emitters_calls_lock, 1, {{-1, 99}}, {copy_emitters_device, 0}},
    {copy_emitters_calls_create,
     2,
     {{copy_emitters_device, 0}, {copy_emitters_effect, 58}},
     {-1, 95}},
    {copy_emitters_calls_holder, 0, {}, {-1, 99}},
    {copy_emitters_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {copy_emitters_calls_allocate, 1, {{-1, 32}}, {copy_emitters_nodes, 0}},
    {copy_emitters_calls_name, 1, {{-1, 65}}, {-1, 67}},
    {copy_emitters_calls_allocate, 1, {{-1, 4}}, {copy_emitters_refs, 300}},
    {copy_emitters_calls_erase, 1, {{-1, 0}}, {-1, 0}},
    {copy_emitters_calls_allocate, 1, {{-1, 20}}, {copy_emitters_cells, 0}},
    {copy_emitters_calls_allocate, 1, {{-1, 24}}, {copy_emitters_samples, 0}},
    {copy_emitters_calls_holder, 0, {}, {-1, 99}},
    {copy_emitters_calls_lock, 1, {{-1, 99}}, {copy_emitters_device, 0}},
    {copy_emitters_calls_upload,
     6,
     {{copy_emitters_device, 0}, {-1, 3}, {-1, 4}, {-1, 3}, {copy_emitters_samples, 0}, {-1, 0}},
     {-1, 43}},
    {copy_emitters_calls_holder, 0, {}, {-1, 99}},
    {copy_emitters_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {copy_emitters_calls_holder, 0, {}, {-1, 99}},
    {copy_emitters_calls_lock, 1, {{-1, 99}}, {copy_emitters_device, 0}},
    {copy_emitters_calls_create,
     2,
     {{copy_emitters_device, 0}, {copy_emitters_effect, 58}},
     {-1, 95}},
    {copy_emitters_calls_holder, 0, {}, {-1, 99}},
    {copy_emitters_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {copy_emitters_calls_allocate, 1, {{-1, 32}}, {copy_emitters_nodes, 0}},
    {copy_emitters_calls_name, 1, {{-1, 65}}, {-1, 67}},
    {copy_emitters_calls_allocate, 1, {{-1, 65}}, {copy_emitters_line, 0}},
    {copy_emitters_calls_allocate, 1, {{-1, 4}}, {copy_emitters_temp, 0}},
    {copy_emitters_calls_erase, 1, {{-1, 0}}, {-1, 0}},
    {copy_emitters_calls_allocate, 1, {{-1, 68}}, {copy_emitters_spray, 0}},
    {copy_emitters_calls_allocate, 1, {{-1, 8}}, {copy_emitters_temp, 4}},
    {copy_emitters_calls_erase, 1, {{copy_emitters_temp, 0}}, {-1, 0}},
    {copy_emitters_calls_allocate, 1, {{-1, 52}}, {copy_emitters_burst, 0}},
    {copy_emitters_calls_allocate, 1, {{-1, 16}}, {copy_emitters_refs, 300}},
    {copy_emitters_calls_erase, 1, {{copy_emitters_temp, 4}}, {-1, 0}},
    {copy_emitters_calls_allocate, 1, {{-1, 320}}, {copy_emitters_cells, 0}},
    {copy_emitters_calls_allocate, 1, {{-1, 24}}, {copy_emitters_samples, 0}},
    {copy_emitters_calls_holder, 0, {}, {-1, 99}},
    {copy_emitters_calls_lock, 1, {{-1, 99}}, {copy_emitters_device, 0}},
    {copy_emitters_calls_upload,
     6,
     {{copy_emitters_device, 0}, {-1, 3}, {-1, 4}, {-1, 3}, {copy_emitters_samples, 0}, {-1, 0}},
     {-1, 43}},
    {copy_emitters_calls_holder, 0, {}, {-1, 99}},
    {copy_emitters_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {copy_emitters_calls_holder, 0, {}, {-1, 99}},
    {copy_emitters_calls_lock, 1, {{-1, 99}}, {copy_emitters_device, 0}},
    {copy_emitters_calls_create,
     2,
     {{copy_emitters_device, 0}, {copy_emitters_effect, 58}},
     {-1, 95}},
    {copy_emitters_calls_holder, 0, {}, {-1, 99}},
    {copy_emitters_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {copy_emitters_calls_allocate, 1, {{-1, 32}}, {copy_emitters_nodes, 0}},
    {copy_emitters_calls_name, 1, {{-1, 65}}, {-1, 67}},
    {copy_emitters_calls_allocate, 1, {{-1, 65}}, {copy_emitters_line, 0}},
    {copy_emitters_calls_allocate, 1, {{-1, 4}}, {copy_emitters_temp, 0}},
    {copy_emitters_calls_erase, 1, {{-1, 0}}, {-1, 0}},
    {copy_emitters_calls_allocate, 1, {{-1, 68}}, {copy_emitters_spray, 0}},
    {copy_emitters_calls_allocate, 1, {{-1, 8}}, {copy_emitters_refs, 300}},
    {copy_emitters_calls_erase, 1, {{copy_emitters_temp, 0}}, {-1, 0}},
    {copy_emitters_calls_allocate, 1, {{-1, 320}}, {copy_emitters_cells, 0}},
    {copy_emitters_calls_allocate, 1, {{-1, 24}}, {copy_emitters_samples, 0}},
    {copy_emitters_calls_holder, 0, {}, {-1, 99}},
    {copy_emitters_calls_lock, 1, {{-1, 99}}, {copy_emitters_device, 0}},
    {copy_emitters_calls_upload,
     6,
     {{copy_emitters_device, 0}, {-1, 3}, {-1, 4}, {-1, 3}, {copy_emitters_samples, 0}, {-1, 0}},
     {-1, 43}},
    {copy_emitters_calls_holder, 0, {}, {-1, 99}},
    {copy_emitters_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
};
// End of reference cases zpssznspsp.

// Reference cases, generated: set szrpyvxzsp, 2 cases. Do not edit by hand.
enum MixedRefillBuffer : int8_t {
    mixed_refill_device,
    mixed_refill_effect,
    mixed_refill_nodes,
    mixed_refill_source,
    mixed_refill_cells,
    mixed_refill_samples,
    mixed_refill_refs,
    mixed_refill_line,
    mixed_refill_spray,
    mixed_refill_stream
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MixedRefillRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MixedRefillCase {
    MixedRefillRef effect_ref{};
    uint8_t refill{};
    MixedRefillRef device_table{};
    int32_t effect_cap{};
    MixedRefillRef refs_items[2]{};
    uint32_t stream_seed{};
    uint8_t result{};
    /// Index into mixed_refill_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mixed_refill_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MixedRefillCase mixed_refill_cases[] = {
    {{mixed_refill_effect, 0},
     1u,
     {mixed_refill_device, 4},
     1,
     {{mixed_refill_line, 0}, {mixed_refill_spray, 0}},
     1u,
     1u,
     0,
     24,
     0,
     10},
    {{mixed_refill_effect, 0},
     1u,
     {mixed_refill_device, 4},
     2,
     {{mixed_refill_line, 0}, {mixed_refill_spray, 0}},
     1u,
     1u,
     24,
     35,
     10,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MixedRefillChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MixedRefillChange mixed_refill_changes[] = {
    {mixed_refill_effect, 1618, 0x01}, {mixed_refill_effect, 1622, 0x01},
    {mixed_refill_nodes, 0, 0x20},     {mixed_refill_nodes, 4, 0x20},
    {mixed_refill_nodes, 33, 0x18},    {mixed_refill_nodes, 35, 0x38},
    {mixed_refill_nodes, 37, 0x18},    {mixed_refill_nodes, 39, 0x38},
    {mixed_refill_nodes, 40, 0x14},    {mixed_refill_nodes, 41, 0x03},
    {mixed_refill_nodes, 44, 0x0b},    {mixed_refill_nodes, 45, 0x02},
    {mixed_refill_nodes, 48, 0x0f},    {mixed_refill_nodes, 49, 0x21},
    {mixed_refill_nodes, 60, 0xc8},    {mixed_refill_nodes, 61, 0xff},
    {mixed_refill_nodes, 62, 0xff},    {mixed_refill_nodes, 63, 0xff},
    {mixed_refill_cells, 44, 0x21},    {mixed_refill_cells, 45, 0x21},
    {mixed_refill_cells, 46, 0x21},    {mixed_refill_cells, 83, 0x21},
    {mixed_refill_cells, 87, 0x21},    {mixed_refill_line, 48, 0x07},
    {mixed_refill_effect, 1618, 0x02}, {mixed_refill_effect, 1622, 0x00},
    {mixed_refill_nodes, 4, 0x40},     {mixed_refill_nodes, 32, 0x40},
    {mixed_refill_nodes, 48, 0xd7},    {mixed_refill_nodes, 49, 0x20},
    {mixed_refill_nodes, 65, 0x18},    {mixed_refill_nodes, 67, 0x38},
    {mixed_refill_nodes, 68, 0x20},    {mixed_refill_nodes, 69, 0x18},
    {mixed_refill_nodes, 71, 0x38},    {mixed_refill_nodes, 72, 0x03},
    {mixed_refill_nodes, 73, 0x02},    {mixed_refill_nodes, 76, 0xff},
    {mixed_refill_nodes, 77, 0x02},    {mixed_refill_nodes, 80, 0x0f},
    {mixed_refill_nodes, 81, 0x21},    {mixed_refill_nodes, 84, 0x3c},
    {mixed_refill_nodes, 88, 0x88},    {mixed_refill_nodes, 89, 0xfe},
    {mixed_refill_nodes, 90, 0xff},    {mixed_refill_nodes, 91, 0xff},
    {mixed_refill_nodes, 92, 0xc8},    {mixed_refill_nodes, 93, 0xff},
    {mixed_refill_nodes, 94, 0xff},    {mixed_refill_nodes, 95, 0xff},
    {mixed_refill_cells, 42, 0x02},    {mixed_refill_cells, 44, 0x0a},
    {mixed_refill_cells, 45, 0x08},    {mixed_refill_cells, 46, 0x0a},
    {mixed_refill_cells, 48, 0x02},    {mixed_refill_cells, 82, 0x21},
    {mixed_refill_cells, 83, 0x20},    {mixed_refill_cells, 87, 0x08},
    {mixed_refill_spray, 48, 0x09},
};

enum MixedRefillCalled : uint8_t {
    mixed_refill_calls_holder,
    mixed_refill_calls_lock,
    mixed_refill_calls_unlock,
    mixed_refill_calls_create,
    mixed_refill_calls_release,
    mixed_refill_calls_upload,
    mixed_refill_calls_refresh,
    mixed_refill_calls_drop,
    mixed_refill_calls_state,
    mixed_refill_calls_points,
    mixed_refill_calls_allocate,
    mixed_refill_calls_erase,
    mixed_refill_calls_stream
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MixedRefillCall {
    MixedRefillCalled called{};
    uint8_t argument_count{};
    MixedRefillRef arguments[2]{};
    MixedRefillRef result{};
};

inline constexpr MixedRefillCall mixed_refill_calls[] = {
    {mixed_refill_calls_stream, 0, {}, {mixed_refill_stream, 0}},
    {mixed_refill_calls_stream, 0, {}, {mixed_refill_stream, 0}},
    {mixed_refill_calls_stream, 0, {}, {mixed_refill_stream, 0}},
    {mixed_refill_calls_stream, 0, {}, {mixed_refill_stream, 0}},
    {mixed_refill_calls_allocate, 1, {{-1, 32}}, {mixed_refill_nodes, 32}},
    {mixed_refill_calls_holder, 0, {}, {-1, 99}},
    {mixed_refill_calls_lock, 1, {{-1, 99}}, {mixed_refill_device, 0}},
    {mixed_refill_calls_refresh, 2, {{mixed_refill_device, 0}, {-1, 43}}, {-1, 0}},
    {mixed_refill_calls_holder, 0, {}, {-1, 99}},
    {mixed_refill_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
    {mixed_refill_calls_stream, 0, {}, {mixed_refill_stream, 0}},
    {mixed_refill_calls_stream, 0, {}, {mixed_refill_stream, 0}},
    {mixed_refill_calls_allocate, 1, {{-1, 32}}, {mixed_refill_nodes, 64}},
    {mixed_refill_calls_holder, 0, {}, {-1, 99}},
    {mixed_refill_calls_lock, 1, {{-1, 99}}, {mixed_refill_device, 0}},
    {mixed_refill_calls_refresh, 2, {{mixed_refill_device, 0}, {-1, 43}}, {-1, 0}},
    {mixed_refill_calls_holder, 0, {}, {-1, 99}},
    {mixed_refill_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
};
// End of reference cases szrpyvxzsp.

// Reference cases, generated: set vvkqkwgzmt, 1 case. Do not edit by hand.
enum JoinedBuffer : int8_t { joined_device, joined_em, joined_nodes, joined_vertices, joined_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct JoinedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct JoinedCase {
    JoinedRef em_ref{};
    JoinedRef device_table{};
    JoinedRef em_head{};
    JoinedRef em_vertices{};
    JoinedRef nodes_link0{};
    JoinedRef nodes_link1{};
    JoinedRef nodes_link2{};
    JoinedRef nodes_prev0{};
    JoinedRef nodes_prev1{};
    JoinedRef nodes_prev2{};
    int32_t nodes_depth{};
    uint32_t nodes_colour{};
    int32_t nodes_other_depth{};
    uint32_t nodes_other_colour{};
    int32_t nodes_first[3]{};
    int32_t nodes_second[3]{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    JoinedRef world{};
    /// Index into joined_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into joined_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr JoinedCase joined_cases[] = {
    {{joined_em, 0},
     {joined_device, 4},
     {joined_nodes, 0},
     {joined_vertices, 0},
     {joined_nodes, 48},
     {joined_nodes, 96},
     {joined_nodes, 0},
     {joined_nodes, 96},
     {joined_nodes, 0},
     {joined_nodes, 48},
     0,
     4279317401u,
     0,
     4279317401u,
     {305419896, -65793, 77},
     {305419896, -65793, 77},
     {0, 0},
     {-10000, -10000, 10000, 10000},
     {joined_game, 0},
     0,
     62,
     0,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct JoinedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr JoinedChange joined_changes[] = {
    {joined_nodes, 56, 0x34},    {joined_nodes, 57, 0x12},    {joined_nodes, 60, 0x01},
    {joined_nodes, 104, 0x34},   {joined_nodes, 105, 0x12},   {joined_nodes, 108, 0x01},
    {joined_vertices, 0, 0x00},  {joined_vertices, 1, 0xa0},  {joined_vertices, 2, 0x91},
    {joined_vertices, 3, 0x45},  {joined_vertices, 4, 0x00},  {joined_vertices, 5, 0x00},
    {joined_vertices, 6, 0x80},  {joined_vertices, 7, 0x3f},  {joined_vertices, 8, 0x00},
    {joined_vertices, 9, 0x00},  {joined_vertices, 10, 0x00}, {joined_vertices, 11, 0x00},
    {joined_vertices, 12, 0x00}, {joined_vertices, 13, 0x00}, {joined_vertices, 14, 0x80},
    {joined_vertices, 15, 0x3f}, {joined_vertices, 16, 0x99}, {joined_vertices, 17, 0x33},
    {joined_vertices, 18, 0x11}, {joined_vertices, 19, 0xff}, {joined_vertices, 24, 0x00},
    {joined_vertices, 25, 0x00}, {joined_vertices, 26, 0x00}, {joined_vertices, 27, 0x00},
    {joined_vertices, 28, 0x00}, {joined_vertices, 29, 0x00}, {joined_vertices, 30, 0x00},
    {joined_vertices, 31, 0x00}, {joined_vertices, 32, 0x00}, {joined_vertices, 33, 0xa0},
    {joined_vertices, 34, 0x91}, {joined_vertices, 35, 0x45}, {joined_vertices, 36, 0x00},
    {joined_vertices, 37, 0x00}, {joined_vertices, 38, 0x80}, {joined_vertices, 39, 0x3f},
    {joined_vertices, 40, 0x00}, {joined_vertices, 41, 0x00}, {joined_vertices, 42, 0x00},
    {joined_vertices, 43, 0x00}, {joined_vertices, 44, 0x00}, {joined_vertices, 45, 0x00},
    {joined_vertices, 46, 0x80}, {joined_vertices, 47, 0x3f}, {joined_vertices, 48, 0x99},
    {joined_vertices, 49, 0x33}, {joined_vertices, 50, 0x11}, {joined_vertices, 51, 0xff},
    {joined_vertices, 56, 0x00}, {joined_vertices, 57, 0x00}, {joined_vertices, 58, 0x00},
    {joined_vertices, 59, 0x00}, {joined_vertices, 60, 0x00}, {joined_vertices, 61, 0x00},
    {joined_vertices, 62, 0x00}, {joined_vertices, 63, 0x00},
};

enum JoinedCalled : uint8_t {
    joined_calls_holder,
    joined_calls_lock,
    joined_calls_unlock,
    joined_calls_create,
    joined_calls_release,
    joined_calls_upload,
    joined_calls_refresh,
    joined_calls_drop,
    joined_calls_state,
    joined_calls_points
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct JoinedCall {
    JoinedCalled called{};
    uint8_t argument_count{};
    JoinedRef arguments[4]{};
    JoinedRef result{};
};

inline constexpr JoinedCall joined_calls[] = {
    {joined_calls_holder, 0, {}, {-1, 99}},
    {joined_calls_lock, 1, {{-1, 99}}, {joined_device, 0}},
    {joined_calls_state, 3, {{joined_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {joined_calls_points, 4, {{joined_device, 0}, {-1, 1}, {joined_vertices, 0}, {-1, 2}}, {-1, 0}},
    {joined_calls_holder, 0, {}, {-1, 99}},
    {joined_calls_unlock, 1, {{-1, 99}}, {-1, 0}},
};
// End of reference cases vvkqkwgzmt.

/// Builds the expected bytes by applying just the changes for this buffer.
template <class Case, class Change, class T>
void check_bytes(const Case& c, const Change& changes, int buffer, T before, const T& after) {
    auto bytes = std::as_writable_bytes(std::span<T>(&before, 1));
    for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = changes[i];
        if (change.buffer != buffer)
            continue;
        OA_CHECK(change.offset < bytes.size());
        if (change.offset < bytes.size())
            bytes[change.offset] = std::byte(change.value);
    }
    if (std::memcmp(&before, &after, sizeof(T)) != 0) {
        auto actual = std::as_bytes(std::span<const T>(&after, 1));
        const size_t index =
            std::mismatch(bytes.begin(), bytes.end(), actual.begin()).first - bytes.begin();
        std::fprintf(
            stderr,
            "buffer %d case starting at change %u, byte %zu: expected %u, got %u\n",
            buffer,
            c.first_change,
            index,
            unsigned(bytes[index]),
            unsigned(actual[index])
        );
        OA_CHECK(false);
    }
}

/// Fills even the fields the call must leave alone.
template <class T>
T filled(uint8_t value) {
    std::array<uint8_t, sizeof(T)> bytes;
    bytes.fill(value);
    return std::bit_cast<T>(bytes);
}

/// Recreates the small fixture slots. Large buffers supply their own base.
template <class Ref>
oa_ref32 slot(Ref ref) {
    constexpr oa_ref32 first = 0x38001000, stride = 256;
    return (ref.buffer < 0 ? 0u : first + stride * uint32_t(ref.buffer)) + uint32_t(ref.offset);
}

/// Makes the sequence shared by the motion and animation cases.
template <class Case>
oa::formats::gaf::Sequence picture(const Case& c) {
    oa::formats::gaf::Sequence sequence{};
    sequence.repeat_flags = c.seq_repeat;
    sequence.frames.resize(c.seq_frames);
    sequence.frames.front().duration = c.seq_ticks;
    return sequence;
}

/// Reads a world point from a case.
CellPoint position(const int32_t* p) {
    return {p[0], p[1], p[2]};
}

void check_motion() {
    for (const auto& c : velocity_cases) {
        CircleParticle p{
            position(c.p_words),
            position(c.p_words + 3),
            uint32_t(c.p_words[6]),
            c.p_words[7],
            c.p_words[8]
        };
        const auto before = p;
        OA_CHECK(int(render_add_particle_velocity(p)) == c.result);
        check_bytes(c, velocity_changes, velocity_p, before, p);
    }
    for (const auto& c : hail_cases) {
        KingdomsGame game{};
        game.sim_tick = c.game_tick;
        auto frames = picture(c);
        auto p = filled<HailParticle>(0xa5);
        const auto before = p;
        OA_CHECK(
            &render_init_particle_animation(
                p,
                position(c.point_xyz),
                position(c.speed_xyz),
                {slot(c.seq_ref), &frames},
                c.landing,
                c.interval,
                game
            ) == &p
        );
        check_bytes(c, hail_changes, hail_p, before, p);
    }
    for (const auto& c : bind_cases) {
        auto frames = picture(c);
        auto p = filled<ListParticle>(0xa5);
        const auto before = p;
        OA_CHECK(
            &render_init_list_particle(p, position(c.point_xyz), {slot(c.seq_ref), &frames}) == &p
        );
        check_bytes(c, bind_changes, bind_p, before, p);
    }
    for (const auto& c : advance_cases) {
        auto frames = picture(c);
        ListParticle p{};
        p.animation.remaining = c.p_ticks;
        p.animation.repeat = c.p_repeat;
        p.animation.sequence = slot(c.p_link);
        const auto before = p;
        OA_CHECK(int(render_xform_and_flag(p, frames)) == c.result);
        check_bytes(c, advance_changes, advance_p, before, p);
    }
}

struct SmokeEvent {
    CellPoint point{};
    std::vector<uint32_t> args{};
};

void check_gravity() {
    for (const auto& c : gravity_cases) {
        KingdomsGame game{};
        game.gravity = c.game_gravity;
        game.sim_tick = c.game_tick;
        auto frames = picture(c);
        HailParticle p{
            position(c.p_xyz), position(c.p_speed), {}, int32_t(c.p_landing), c.p_due, c.p_period
        };
        p.animation.remaining = c.p_ticks;
        p.animation.sequence = slot(c.p_link);
        const auto before = p;
        SprayState state{};
        state.smoke = c.smoker;
        // A distinct picture per explosion class identifies the landing the manager received.
        ExplosionClasses classes{};
        classes.count = 64;
        classes.rows = std::make_unique<ExplosionClass[]>(64);
        auto& choices = classes.sequences[4];
        choices = std::make_unique<oa_ref32[]>(64);
        for (uint32_t i = 0; i < 64; ++i) {
            classes.rows[i] = {0, 1, 4 + 4 * i};
            choices[i] = i + 1;
        }
        uint32_t random{};
        WorldEffects world{game, classes, random};
        world.pictures.context = &frames;
        world.pictures.sequence = [](void* user, oa_ref32) -> const oa::formats::gaf::Sequence& {
            return *static_cast<const oa::formats::gaf::Sequence*>(user);
        };
        auto storage = std::make_unique<EffectStorage>();
        storage->pool_base = 100;
        render_create_effect_manager(world, std::move(storage));
        SmokeEvent event{};
        ParticleHooks hooks{};
        hooks.context = &event;
        hooks.smoke = [](void* user,
                         oa_ref32 emitter,
                         uint32_t count,
                         const CellPoint& point,
                         int32_t period,
                         uint8_t kind,
                         uint8_t steam) {
            auto& e = *static_cast<SmokeEvent*>(user);
            OA_CHECK(e.args.empty());
            e.point = point;
            e.args = {emitter, count, 0, uint32_t(period), kind, steam};
        };
        OA_CHECK(int(render_step_particle_gravity(p, world, {}, frames, state, hooks)) == c.result);
        check_bytes(c, gravity_changes, gravity_p, before, p);
        const auto& pool = world.manager->pool;
        const auto* call_record = c.call_count ? &gravity_calls[c.first_call] : nullptr;
        if (call_record && call_record->called == gravity_calls_land) {
            OA_CHECK(event.args.empty());
            OA_CHECK(call_record->argument_count == 3);
            OA_CHECK(call_record->arguments[0].buffer == gravity_p);
            OA_CHECK(call_record->arguments[0].offset == 0);
            if (int32_t(call_record->arguments[1].offset) == -1) {
                OA_CHECK(int32_t(call_record->arguments[2].offset) == -1);
                OA_CHECK(pool.effects.active == 0);
                OA_CHECK(pool.free_head == 100);
                continue;
            }
            OA_CHECK(pool.effects.active == 100);
            const auto& impact = pool.effects.nodes[0];
            OA_CHECK(impact.next == 0);
            OA_CHECK(impact.position.x == p.position.x);
            OA_CHECK(impact.position.y == p.position.y);
            OA_CHECK(impact.position.z == p.position.z);
            OA_CHECK(impact.cursor.sequence == call_record->arguments[1].offset + 1);
            OA_CHECK((impact.timed != 0) == (int32_t(call_record->arguments[2].offset) >= 0));
            continue;
        }
        OA_CHECK(pool.effects.active == 0);
        OA_CHECK(event.args.empty() == (c.call_count == 0));
        if (call_record) {
            const auto& call = *call_record;
            OA_CHECK(call.called == gravity_calls_smoke);
            OA_CHECK(event.point.x == p.position.x);
            OA_CHECK(event.point.y == p.position.y);
            OA_CHECK(event.point.z == p.position.z);
            OA_CHECK(call.argument_count == event.args.size());
            for (size_t i = 0; i < event.args.size(); ++i)
                OA_CHECK(event.args[i] == call.arguments[i].offset);
        }
    }
}

/// Hail without a trail must not draw from the battle's random stream for smoke.
void check_hail_smoke() {
    constexpr uint32_t start = 12;
    constexpr uint32_t ticks = 10;
    for (const int32_t interval : {-1, 5}) {
        KingdomsGame game{};
        game.sim_tick = start;
        oa::formats::gaf::Sequence frames{};
        frames.frames.resize(1);
        ParticleEmitter emitter{0, 0, 0, 0, 4};
        std::array<ParticleNode<HailParticle>, 2> nodes{};
        ParticleRange<HailParticle> store{0, nodes, 0};
        render_spawn_velocity_burst(
            emitter, store, uint32_t(nodes.size()), {}, {1, &frames}, -1, interval, game
        );
        OA_CHECK(emitter.count == nodes.size());
        ExplosionClasses classes{};
        uint32_t random{};
        WorldEffects world{game, classes, random};
        const SprayState state{};
        uint32_t puffs = 0;
        ParticleHooks hooks{};
        hooks.context = &puffs;
        hooks.smoke =
            [](void* user, oa_ref32, uint32_t count, const CellPoint&, int32_t, uint8_t, uint8_t) {
                *static_cast<uint32_t*>(user) += count;
            };
        for (uint32_t tick = 0; tick < ticks; ++tick) {
            game.sim_tick = start + tick;
            for (auto& node : nodes)
                OA_CHECK(
                    render_step_particle_gravity(node.particle, world, {}, frames, state, hooks)
                );
        }
        OA_CHECK(puffs == (interval < 0 ? 0u : 4u));
    }
}

template <class T, class Case, class Change, class Call>
void check_spawn(const Case& c, const Change& changes, const Call& calls) {
    auto frames = picture(c);
    const ParticleSequence sequence{slot(c.seq_ref), &frames};
    ParticleEmitter emitter{0, 0, slot(c.em_head), 0, c.em_cap};
    std::array<ParticleNode<T>, 3> nodes{};
    nodes[0].next = slot(c.nodes_links[0]);
    nodes[0].previous = slot(c.nodes_links[1]);
    const auto old_nodes = nodes;
    const auto old_emitter = emitter;
    ParticleRange<T> store{emitter.head, nodes, 1};
    if constexpr (std::is_same_v<T, HailParticle>) {
        KingdomsGame game{};
        game.sim_tick = c.game_tick;
        render_spawn_velocity_burst(
            emitter, store, c.count, position(c.point_xyz), sequence, c.landing, c.period, game
        );
    } else {
        render_fill_emitter_to_cap(emitter, store, c.count, position(c.point_xyz), sequence);
    }
    check_bytes(c, changes, c.em_ref.buffer, old_emitter, emitter);
    check_bytes(c, changes, c.em_head.buffer, old_nodes, nodes);
    OA_CHECK(store.used == 1 + c.call_count);
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = calls[c.first_call + i];
        OA_CHECK(call.arguments[0].offset == int64_t(sizeof(nodes[0])));
        OA_CHECK(call.result.offset == int64_t((i + 1) * sizeof(nodes[0])));
    }
}

template <class Case>
SprayState variants(const Case& c) {
    SprayState state{};
    std::string definitions;
    for (uint32_t i = 0; i < c.size_a; ++i)
        definitions += "[smallflame]{gaf=fire;anim=s;}";
    for (uint32_t i = 0; i < c.size_b; ++i)
        definitions += "[mediumflame]{gaf=fire;anim=m;}";
    for (uint32_t i = 0; i < c.size_c; ++i)
        definitions += "[largeflame]{gaf=fire;anim=l;}";
    auto& flames = state.flames;
    OA_CHECK(
        data::defs_effects::append_flames(
            definitions.c_str(), uint32_t(definitions.size()), &flames, nullptr
        )
    );
    OA_CHECK(flames.small.count == int32_t(c.size_a) && flames.small_pictures);
    OA_CHECK(flames.medium.count == int32_t(c.size_b) && flames.medium_pictures);
    OA_CHECK(flames.large.count == int32_t(c.size_c) && flames.large_pictures);
    flames.small.entries = c.table_a;
    flames.medium.entries = c.table_b;
    flames.large.entries = c.table_c;
    return state;
}

template <class Case>
void check_empty(const Case& c, const SprayState& state) {
    const auto& f = state.flames;
    OA_CHECK(f.small.entries == c.table_a_after && f.small.count == int32_t(c.size_a_after));
    OA_CHECK(f.medium.entries == c.table_b_after && f.medium.count == int32_t(c.size_b_after));
    OA_CHECK(f.large.entries == c.table_c_after && f.large.count == int32_t(c.size_c_after));
    OA_CHECK(!f.small_pictures && !f.medium_pictures && !f.large_pictures);
}

void check_emitters() {
    for (const auto& c : burst_cases)
        check_spawn<HailParticle>(c, burst_changes, burst_calls);
    for (const auto& c : fill_cases)
        check_spawn<ListParticle>(c, fill_changes, fill_calls);
    for (const auto& c : variants_cases) {
        auto state = variants(c);
        uint32_t next = c.first_call;
        for (const auto v : {state.flames.small, state.flames.medium, state.flames.large})
            if (v.entries)
                OA_CHECK(variants_calls[next++].arguments[0].offset == v.entries);
        OA_CHECK(next == c.first_call + c.call_count);
        render_free_spray_variant_tables(state);
        check_empty(c, state);
    }
    for (const auto& c : dispose_cases) {
        auto state = variants(c);
        state.smoke = slot(c.smoke);
        state.splash = slot(c.splash);

        struct Disposal {
            const SprayState* state{};
            std::vector<std::array<uint32_t, 2>> deleted{};
        } disposal{&state, {}};

        const auto& deleted = disposal.deleted;
        ParticleHooks hooks{};
        hooks.context = &disposal;
        hooks.destroy = [](void* user, oa_ref32 emitter, uint32_t flag) {
            auto& log = *static_cast<Disposal*>(user);
            const auto& f = log.state->flames;
            OA_CHECK(f.small_pictures && f.medium_pictures && f.large_pictures);
            if (emitter == log.state->smoke)
                OA_CHECK(!log.state->splash);
            log.deleted.push_back({emitter, flag});
        };
        render_destroy_smoke_and_spray_emitters(state, hooks);
        OA_CHECK(!state.smoke && !state.splash);
        check_empty(c, state);
        size_t index = 0;
        for (uint32_t j = 0; j < c.call_count; ++j) {
            const auto& call = dispose_calls[c.first_call + j];
            if (call.called != dispose_calls_destroy)
                continue;
            OA_CHECK(index < deleted.size());
            if (index < deleted.size()) {
                OA_CHECK(deleted[index][0] == slot(call.arguments[0]));
                OA_CHECK(deleted[index][1] == call.arguments[1].offset);
            }
            ++index;
        }
        OA_CHECK(index == deleted.size());
    }
    for (const auto& c : puff_cases) {
        SprayState state{};
        state.smoke = slot(c.smoke);
        ParticleHooks hooks{};
        auto call = puff_calls[c.first_call];
        hooks.context = &call;
        hooks.step = [](void* user, oa_ref32 ref) {
            const auto& step = *static_cast<PuffCall*>(user);
            OA_CHECK(slot(step.arguments[0]) == ref);
            return uint8_t(step.result.offset);
        };
        OA_CHECK(int(render_step_smoke_emitter(state, hooks)) == c.result);
    }
}

/// Checks the supplied draws and the exact position left in the shared stream.
template <class Case, class Calls>
void check_draws(const Case& c, const Calls& calls) {
    uint32_t seed = 1;
    for (uint32_t i = 0; i < c.call_count; ++i)
        OA_CHECK(oa::base::rand15::rand15_step(&seed) == calls[c.first_call + i].result.offset);
    OA_CHECK(oa::base::rand15::rand15() == oa::base::rand15::rand15_step(&seed));
}

void check_lightning() {
    for (const auto& c : sample_cases) {
        oa::base::rand15::rand15_seed(1);
        KingdomsEmitterSpray em{};
        em.x = c.em_xy[0];
        em.y = c.em_xy[1];
        em.dx_min = c.em_ranges[0];
        em.dx_max = c.em_ranges[1];
        em.dy_min = c.em_ranges[2];
        em.dy_max = c.em_ranges[3];
        auto p = filled<GridParticle>(0xa5);
        const auto before = p;
        render_sample_two_ranges(em, p);
        check_bytes(c, sample_changes, sample_out, before, p);
        check_draws(c, sample_calls);
    }
    for (const auto& c : midpoint_cases) {
        oa::base::rand15::rand15_seed(1);
        KingdomsEffect effect{};
        effect.width = int32_t(c.effect_width);
        effect.height = int32_t(c.effect_height);
        std::array<uint8_t, 56> grid{};
        const auto before = grid;
        render_displace_midpoint_grid(
            effect, grid, c.x, c.y, c.intensity, c.end_x, c.end_y, c.far_value, c.depth
        );
        check_bytes(c, midpoint_changes, midpoint_cells, before, grid);
        check_draws(c, midpoint_calls);
    }
    for (const auto& c : line_cases) {
        oa::base::rand15::rand15_seed(1);
        KingdomsEffect effect{};
        effect.width = int32_t(c.effect_width);
        effect.height = int32_t(c.effect_height);
        effect.start_intensity = c.effect_start;
        KingdomsEmitterLightning em{};
        em.x = int32_t(c.em_x);
        em.y = int32_t(c.em_y);
        em.x1 = int32_t(c.em_x_end);
        em.y1 = int32_t(c.em_y_end);
        em.fade = c.em_fade;
        auto p = filled<GridParticle>(0xa5);
        auto grid = filled<std::array<uint8_t, 320>>(8);
        const auto before = grid;
        const auto old_particle = p;
        render_stamp_effect_line(em, effect, grid, p);
        check_bytes(c, line_changes, line_cells, before, grid);
        check_bytes(c, line_changes, line_out, old_particle, p);
        check_draws(c, line_calls);
    }
}

/// Compares device operations in order, omitting the owner's internal lookups.
struct Device {
    struct Event {
        int operation{};
        std::vector<uint32_t> args{};
        uint32_t result{};
    };

    std::vector<Event> expected{};
    size_t index{};
    const KingdomsEffect* owner{};
    const TerrainVertex* vertices{};
    /// How many points the last batch drew, and where the draw said each is,
    /// for a draw that is told to say.
    size_t drawn{};
    std::vector<CellPoint> places{};
    bool placing{};
    const EffectStore* store{};

    template <class Case, class Calls>
    Device(const Case& c, const Calls& calls, const KingdomsEffect* effect = nullptr)
        : owner(effect) {
        for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
            const auto& call = calls[i];
            const int op = call.called;
            if (op == release_calls_holder)
                continue;
            Event event{op, {}, uint32_t(call.result.offset)};
            if (op <= release_calls_points) {
                for (size_t j = 1; j < call.argument_count; ++j) {
                    const auto arg = call.arguments[j];
                    if (arg.buffer < 0)
                        event.args.push_back(uint32_t(arg.offset));
                }
            } else {
                using Kind = decltype(call.called);
                if constexpr (
                    std::is_same_v<Kind, KeysCalled> || std::is_same_v<Kind, ConstructCalled>
                )
                    continue;
                if constexpr (
                    std::is_same_v<Kind, DuplicateCalled> ||
                    std::is_same_v<Kind, CopyEmittersCalled> ||
                    std::is_same_v<Kind, MixedRefillCalled>
                )
                    continue;
                if constexpr (std::is_same_v<Kind, DestroyCalled>) {
                    if (op != destroy_calls_destroy)
                        continue;
                    event.args = {slot(call.arguments[0]), slot(call.arguments[1])};
                }
                if constexpr (std::is_same_v<Kind, DiffuseCalled>) {
                    if (op != diffuse_calls_due)
                        continue;
                    event.args = {slot(call.arguments[0])};
                }
            }
            expected.push_back(event);
        }
    }

    static Device& get(void* user) { return *static_cast<Device*>(user); }

    uint32_t take(int op, std::vector<uint32_t> args = {}) {
        OA_CHECK(index < expected.size());
        if (index >= expected.size())
            std::exit(oa::test::check_exit_status());
        const auto& e = expected[index++];
        OA_CHECK(e.operation == op);
        OA_CHECK(e.args == args);
        return e.result;
    }

    ParticleHooks hooks() {
        ParticleHooks h{};
        h.context = this;
        h.destroy = [](void* user, oa_ref32 emitter, uint32_t flag) {
            get(user).take(destroy_calls_destroy, {emitter, flag});
        };
        h.due = [](void* user, oa_ref32 emitter, int32_t, int32_t&) {
            return uint8_t(get(user).take(diffuse_calls_due, {emitter}));
        };
        auto& p = h.picture;
        p.context = this;
        p.lock = [](void* user) { get(user).take(release_calls_lock); };
        p.unlock = [](void* user) { get(user).take(release_calls_unlock); };
        p.create_palette = [](void* user, const KingdomsEffect& effect) {
            auto& d = get(user);
            OA_CHECK(d.owner == &effect);
            return d.take(release_calls_create);
        };
        p.release_palette = [](void* user, KingdomsEffect& effect) {
            auto& d = get(user);
            OA_CHECK(d.owner == &effect && effect.palette_handle != 0);
            d.take(release_calls_release);
        };
        p.upload = [](void* user,
                      int32_t kind,
                      int32_t width,
                      int32_t height,
                      const uint16_t* pixels,
                      uint32_t flags,
                      oa_ref32 palette) {
            auto& d = get(user);
            OA_CHECK(d.store->pixels.get() == pixels);
            OA_CHECK(palette == 0);
            return d.take(
                release_calls_upload, {uint32_t(kind), uint32_t(width), uint32_t(height), flags}
            );
        };
        p.release = [](void* user, oa_ref32& handle) {
            auto& d = get(user);
            OA_CHECK(handle == d.owner->tail_a);
            d.take(release_calls_drop);
        };
        p.refresh = [](void* user, oa_ref32 handle) {
            get(user).take(release_calls_refresh, {handle});
        };
        p.state = [](void* user, int32_t mode, int32_t value) {
            get(user).take(release_calls_state, {uint32_t(mode), uint32_t(value)});
        };
        p.fan = [](void* user, int32_t kind, std::span<const TerrainVertex> batch) {
            auto& d = get(user);
            OA_CHECK(batch.data() == d.vertices);
            // Every place is told before the batch is drawn.
            if (d.placing)
                OA_CHECK(d.places.size() == batch.size());
            d.drawn = batch.size();
            d.take(release_calls_points, {uint32_t(kind), uint32_t(batch.size())});
        };
        return h;
    }

    void check() const { OA_CHECK(index == expected.size()); }
};

template <class T, class Case, class Calls, class Changes>
void check_points(const Case& c, const Calls& calls, const Changes& changes) {
    Device device(c, calls);
    const auto point_slot = [&](auto ref) {
        const auto offset = slot(ref) - slot(c.em_head);
        OA_CHECK(offset % sizeof(ParticleNode<T>) == 0);
        return static_cast<oa_ref32>(offset / sizeof(ParticleNode<T>) + 1);
    };
    ParticleChain emitter{};
    emitter.sentinel = point_slot(c.em_head);
    std::array<ParticleNode<T>, 3> nodes{};
    nodes[0].next = point_slot(c.nodes_link0);
    nodes[1].next = point_slot(c.nodes_link1);
    nodes[2].next = point_slot(c.nodes_link2);
    nodes[0].previous = point_slot(c.nodes_prev0);
    nodes[1].previous = point_slot(c.nodes_prev1);
    nodes[2].previous = point_slot(c.nodes_prev2);

    ParticleStore<T> store{nodes, 0, 3};
    auto vertices = filled<std::array<TerrainVertex, 2>>(0xab);
    device.vertices = vertices.data();
    auto hooks = device.hooks();
    for (size_t i = 0; i < 2; ++i) {
        auto& p = nodes[i + 1].particle;
        p.depth = i ? c.nodes_other_depth : c.nodes_depth;
        p.colour = i ? c.nodes_other_colour : c.nodes_colour;
        p.position = position(i ? c.nodes_second : c.nodes_first);
    }
    KingdomsGame game{};
    game.view_x = c.game_view[0];
    game.view_y = c.game_view[1];
    oa::Rect32 clip{c.game_clip[0], c.game_clip[1], c.game_clip[2], c.game_clip[3]};
    const auto old_vertices = vertices;
    const auto old_nodes = nodes;
    device.placing = true;
    const PointPlaces places{&device, [](void* user, const CellPoint& place) {
                                 Device::get(user).places.push_back(place);
                             }};
    if constexpr (std::is_same_v<T, SprayParticle>) {
        render_draw_spray_particles(emitter, store, vertices, game, clip, hooks.picture, places);
    } else {
        render_draw_visible_particles(emitter, store, vertices, game, clip, hooks.picture, places);
    }
    check_bytes(c, changes, c.em_head.buffer, old_nodes, nodes);
    check_bytes(c, changes, c.em_vertices.buffer, old_vertices, vertices);
    device.check();
    // A place for each point of the batch the program drew: the place of the
    // particle the program projected to that vertex, in the order of the list.
    OA_CHECK(device.places.size() == device.drawn);
    size_t told = 0;
    for (auto ref = nodes[emitter.sentinel - 1].next; ref != emitter.sentinel;
         ref = nodes[ref - 1].next) {
        const auto& particle = nodes[ref - 1].particle;
        if (told == device.places.size())
            break;
        if (vertices[told].x != static_cast<float>(particle.screen_x) ||
            vertices[told].y != static_cast<float>(particle.screen_y))
            continue;
        const CellPoint at = particle.position;
        const auto& place = device.places[told++];
        OA_CHECK(place.x == at.x && place.y == at.y && place.z == at.z);
    }
    OA_CHECK(told == device.places.size());
}

/// Draws a ring filled by the spray emitter without rebuilding its links or colours.
// The step's result for each drop comes from its height: a drop above the
// ground keeps falling and one on the ground lands. The sea sits above every
// drop, so a landing leaves no spot.
// clang-format off
// Reference cases, generated: set wyspzqmtgv, 5 cases. Do not edit by hand.
enum SprayWalkBuffer : int8_t { spray_walk_em, spray_walk_nodes };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SprayWalkRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SprayWalkCase {
    SprayWalkRef em_ref{};
    SprayWalkRef em_head{};
    uint32_t em_count{};
    SprayWalkRef nodes_links0[2]{};
    SprayWalkRef nodes_links1[2]{};
    SprayWalkRef nodes_links2[2]{};
    SprayWalkRef nodes_links3[2]{};
    uint32_t free_head{};
    uint8_t result{};
    bool free_head_written{};
    uint32_t free_head_after{};
    /// Index into spray_walk_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into spray_walk_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SprayWalkCase spray_walk_cases[] = {
    {{spray_walk_em, 0}, {spray_walk_nodes, 0}, 0u, {{spray_walk_nodes, 0}, {spray_walk_nodes, 0}}, {{-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}}, {{-1, 0}, {-1, 0}}, 99u, 0u, false, 0, 0, 0, 0, 0},
    {{spray_walk_em, 0}, {spray_walk_nodes, 0}, 3u, {{spray_walk_nodes, 48}, {spray_walk_nodes, 144}}, {{spray_walk_nodes, 96}, {spray_walk_nodes, 0}}, {{spray_walk_nodes, 144}, {spray_walk_nodes, 48}}, {{spray_walk_nodes, 0}, {spray_walk_nodes, 96}}, 99u, 1u, false, 0, 0, 0, 0, 3},
    {{spray_walk_em, 0}, {spray_walk_nodes, 0}, 3u, {{spray_walk_nodes, 48}, {spray_walk_nodes, 144}}, {{spray_walk_nodes, 96}, {spray_walk_nodes, 0}}, {{spray_walk_nodes, 144}, {spray_walk_nodes, 48}}, {{spray_walk_nodes, 0}, {spray_walk_nodes, 96}}, 99u, 0u, true, 939528592u, 0, 10, 3, 3},
    {{spray_walk_em, 0}, {spray_walk_nodes, 0}, 3u, {{spray_walk_nodes, 48}, {spray_walk_nodes, 144}}, {{spray_walk_nodes, 96}, {spray_walk_nodes, 0}}, {{spray_walk_nodes, 144}, {spray_walk_nodes, 48}}, {{spray_walk_nodes, 0}, {spray_walk_nodes, 96}}, 99u, 1u, true, 939528592u, 10, 9, 6, 3},
    {{spray_walk_em, 0}, {spray_walk_nodes, 0}, 3u, {{spray_walk_nodes, 48}, {spray_walk_nodes, 144}}, {{spray_walk_nodes, 96}, {spray_walk_nodes, 0}}, {{spray_walk_nodes, 144}, {spray_walk_nodes, 48}}, {{spray_walk_nodes, 0}, {spray_walk_nodes, 96}}, 99u, 1u, true, 939528544u, 19, 6, 9, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SprayWalkChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SprayWalkChange spray_walk_changes[] = {
    {spray_walk_em, 12, 0x00},
    {spray_walk_nodes, 0, 0x00},
    {spray_walk_nodes, 4, 0x00},
    {spray_walk_nodes, 48, 0x63},
    {spray_walk_nodes, 49, 0x00},
    {spray_walk_nodes, 51, 0x00},
    {spray_walk_nodes, 96, 0x30},
    {spray_walk_nodes, 100, 0x00},
    {spray_walk_nodes, 144, 0x60},
    {spray_walk_nodes, 148, 0x00},
    {spray_walk_em, 12, 0x01},
    {spray_walk_nodes, 0, 0x60},
    {spray_walk_nodes, 4, 0x60},
    {spray_walk_nodes, 48, 0x63},
    {spray_walk_nodes, 49, 0x00},
    {spray_walk_nodes, 51, 0x00},
    {spray_walk_nodes, 96, 0x00},
    {spray_walk_nodes, 100, 0x00},
    {spray_walk_nodes, 144, 0x30},
    {spray_walk_em, 12, 0x02},
    {spray_walk_nodes, 48, 0x90},
    {spray_walk_nodes, 96, 0x63},
    {spray_walk_nodes, 97, 0x00},
    {spray_walk_nodes, 99, 0x00},
    {spray_walk_nodes, 148, 0x30},
};
enum SprayWalkCalled : uint8_t { spray_walk_calls_step };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SprayWalkCall {
    SprayWalkCalled called{};
    uint8_t argument_count{};
    SprayWalkRef arguments[1]{};
    SprayWalkRef result{};
};
inline constexpr SprayWalkCall spray_walk_calls[] = {
    {spray_walk_calls_step, 1, {{spray_walk_nodes, 56}}, {-1, 1}},
    {spray_walk_calls_step, 1, {{spray_walk_nodes, 104}}, {-1, 1}},
    {spray_walk_calls_step, 1, {{spray_walk_nodes, 152}}, {-1, 1}},
    {spray_walk_calls_step, 1, {{spray_walk_nodes, 56}}, {-1, 0}},
    {spray_walk_calls_step, 1, {{spray_walk_nodes, 104}}, {-1, 0}},
    {spray_walk_calls_step, 1, {{spray_walk_nodes, 152}}, {-1, 0}},
    {spray_walk_calls_step, 1, {{spray_walk_nodes, 56}}, {-1, 0}},
    {spray_walk_calls_step, 1, {{spray_walk_nodes, 104}}, {-1, 1}},
    {spray_walk_calls_step, 1, {{spray_walk_nodes, 152}}, {-1, 256}},
    {spray_walk_calls_step, 1, {{spray_walk_nodes, 56}}, {-1, 257}},
    {spray_walk_calls_step, 1, {{spray_walk_nodes, 104}}, {-1, 256}},
    {spray_walk_calls_step, 1, {{spray_walk_nodes, 152}}, {-1, 1}},
};
// End of reference cases wyspzqmtgv.
// clang-format on

/// Reads the word a case's node buffer holds at the offset after the call.
/// The recorder places the node buffer on a 256-byte boundary, so the low byte
/// of a link names the node's offset; a word whose upper bytes became zero is a
/// plain number.
uint32_t walked_word(const SprayWalkCase& c, uint32_t offset, uint32_t before) {
    uint32_t word = before;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = spray_walk_changes[c.first_change + i];
        if (change.buffer != spray_walk_nodes || change.offset / 4 != offset / 4)
            continue;
        const auto shift = 8 * (change.offset % 4);
        word = (word & ~(0xffu << shift)) | (uint32_t(change.value) << shift);
    }
    return word;
}

void check_spray_walk(const SprayWalkCase& c) {
    constexpr uint32_t node_bytes = sizeof(ParticleNode<SprayParticle>);
    constexpr oa_ref32 outside = 0;
    constexpr int32_t falling = 100 << 16;
    constexpr uint32_t pointer_mark = 0x100;
    OA_CHECK(node_bytes == 48);
    std::array<ParticleNode<SprayParticle>, 4> nodes{};
    std::array<ParticleVertex, 3> buffer{};
    std::array<uint32_t, 3> palette{};
    SprayStore store{{nodes}, buffer, palette};
    SprayEmitter emitter{};
    const auto slot = [](const SprayWalkRef& ref) {
        return static_cast<oa_ref32>(ref.offset / node_bytes + 1);
    };
    emitter.list.sentinel = slot(c.em_head);
    emitter.list.count = c.em_count;
    emitter.list.cap = 3;
    const SprayWalkRef* links[] = {c.nodes_links0, c.nodes_links1, c.nodes_links2, c.nodes_links3};
    for (uint32_t i = 0; i < nodes.size(); ++i) {
        if (links[i][0].buffer == spray_walk_nodes) {
            nodes[i].next = slot(links[i][0]);
            nodes[i].previous = slot(links[i][1]);
        }
    }
    OA_CHECK(c.free_head == 99);
    store.drops.free_head = outside;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = spray_walk_calls[c.first_call + i];
        OA_CHECK(
            call.called == spray_walk_calls_step && call.arguments[0].buffer == spray_walk_nodes
        );
        const auto index = static_cast<uint32_t>(call.arguments[0].offset / node_bytes);
        OA_CHECK(
            static_cast<size_t>(call.arguments[0].offset % node_bytes) ==
            offsetof(ParticleNode<SprayParticle>, particle)
        );
        nodes[index].particle.position.y = (call.result.offset & 0xff) ? falling : 0;
    }
    KingdomsGame game{};
    game.map_tiles_x = 2;
    game.map_tiles_y = 2;
    game.gravity = 1;
    game.sea_level = 255;
    oa::kingdoms::sim::map::MapPlot plots[4]{};
    for (auto& plot : plots)
        plot.height = 9;
    ParticleNode<SplashParticle> spot_nodes[2]{};
    ParticleStore<SplashParticle> spots{spot_nodes};
    ParticleChain splashes{};
    splashes.cap = 1;
    spot_nodes[0].next = spot_nodes[0].previous = 1;
    const auto before = nodes;
    const bool live = render_step_spray_freelist(emitter, store, game, plots, splashes, spots);
    OA_CHECK(live == (c.result != 0));
    OA_CHECK(splashes.count == 0);
    uint32_t count = c.em_count;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = spray_walk_changes[c.first_change + i];
        if (change.buffer == spray_walk_em) {
            OA_CHECK(change.offset == offsetof(ParticleChain, count));
            count = change.value;
        }
    }
    OA_CHECK(emitter.list.count == count);
    // Every drop was stepped once: the drop's fall speed grew by the gravity.
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto index = static_cast<size_t>(
            spray_walk_calls[c.first_call + i].arguments[0].offset / node_bytes
        );
        OA_CHECK(nodes[index].particle.velocity.y == before[index].particle.velocity.y - 1);
    }
    const auto expected = [&](uint32_t offset, oa_ref32 initial) {
        const uint32_t word = walked_word(c, offset, pointer_mark | (initial - 1) * node_bytes);
        if (word & ~0xffu)
            return static_cast<oa_ref32>((word & 0xff) / node_bytes + 1);
        OA_CHECK(word == c.free_head);
        return outside;
    };
    for (uint32_t i = 0; i < nodes.size(); ++i) {
        if (!before[i].next)
            continue;
        OA_CHECK(nodes[i].next == expected(i * node_bytes, before[i].next));
        OA_CHECK(nodes[i].previous == expected(i * node_bytes + 4, before[i].previous));
    }
    const oa_ref32 head = c.free_head_written
                              ? static_cast<oa_ref32>((c.free_head_after & 0xff) / node_bytes + 1)
                              : outside;
    OA_CHECK(store.drops.free_head == head);
}

void check_spawned_spray() {
    std::array<ParticleNode<SprayParticle>, 4> nodes{};
    std::array<ParticleVertex, 3> buffer{};
    std::array<uint32_t, 3> palette{};
    const uint32_t colours[] = {0xff113399, 0xffae3567, 0xffeeddcc};
    SprayStore store{{nodes}, buffer, palette};
    SprayEmitter emitter{};
    emitter.construct(store, 3, colours);
    uint32_t seed = 123456;
    render_emit_on_random_heading(emitter, store, seed, 2, {305419896, -65793, 77});
    OA_CHECK(emitter.list.count == 2 && emitter.list.sentinel == 1);
    const auto before = nodes;
    KingdomsGame game{};
    const auto& draw = joined_cases[0];
    Device device(draw, joined_calls);
    const auto initial = filled<std::array<TerrainVertex, 2>>(0xab);
    auto vertices = initial;
    device.vertices = vertices.data();
    render_draw_spray_particles(
        emitter.list,
        store.drops,
        vertices,
        game,
        {-10000, -10000, 10000, 10000},
        device.hooks().picture
    );
    device.check();
    check_bytes(draw, joined_changes, joined_nodes, before, nodes);
    check_bytes(draw, joined_changes, joined_vertices, initial, vertices);
    OA_CHECK(nodes[0].next == 2 && nodes[0].previous == 3);
    OA_CHECK(nodes[1].next == 3 && nodes[1].previous == 1);
    OA_CHECK(nodes[2].next == 1 && nodes[2].previous == 2);
    emitter.destroy(store);
    OA_CHECK(store.drops.free_head == 1 && emitter.list.count == 0);
}

void check_palette() {
    for (const auto& c : release_cases) {
        KingdomsEffect effect{};
        effect.palette_handle = c.palette_handle;
        Device d(c, release_calls, &effect);
        render_release_effect_texture(effect, d.hooks().picture);
        OA_CHECK(effect.palette_handle == c.palette_handle);
        d.check();
    }
    constexpr const char* sections[] = {
        "",
        "",
        ("[CoLor]{index=3;color=10 20 30 40;}[Ramp]{startIndex=4;startColor=1 5 "
         "9;endIndex=6;endColor=9 21 33;}"),
        "[CoLor]{index=3;color=10 20 30 40;}[bad]{}",
        "[ramp]{startIndex=4;startColor=1 1 1;endIndex=3;endColor=9 9 9;}",
        "[ramp]{startIndex=4;startColor=1 1 1;endIndex=4;endColor=9 9 9;}",
        "[Color]{}",
        "[Color]{index=255;color=5 6 7;}",
        "[Color]{color=1 2 3;}",
        "[Ramp]{startColor=4 8 9;endIndex=2;endColor=9 1 2;}",
        "[Ramp]{startIndex=1;startColor=7 8 9;endColor=5 6 7;}"
    };
    static_assert(std::size(sections) == std::size(keys_cases));
    size_t i = 0;
    for (const auto& c : keys_cases) {
        KingdomsEffect effect{};
        effect.palette_handle = c.palette_handle;
        const auto before = effect;
        Device d(c, keys_calls, &effect);
        oa::formats::tdf::OwnedDocument doc;
        OA_CHECK(doc.parse(sections[i++]));
        OA_CHECK(
            int(render_read_effect_color_keys(
                effect, c.block.buffer < 0 ? nullptr : doc.root(), d.hooks().picture
            )) == c.result
        );
        auto expected = before;
        auto bytes = std::as_writable_bytes(std::span(&expected, 1));
        for (uint32_t k = 0; k < c.change_count; ++k) {
            const auto& change = keys_changes[c.first_change + k];
            bytes[offsetof(KingdomsEffect, palette) + change.offset] = std::byte(change.value);
        }
        OA_CHECK(std::memcmp(&effect, &expected, sizeof(effect)) == 0);
        d.check();
    }
}

using GridNode = ParticleNode<GridParticle>;

void check_creation() {
    for (const auto& c : construct_cases) {
        KingdomsEffect effect{};
        effect.name = effect.width = effect.height = effect.surface = effect.pitch = 123;
        effect.anchor_x = effect.anchor_y = effect.max_particles = effect.start_intensity =
            effect.fade_speed = 123;
        effect.rise = 123;
        effect.translucent = 68;
        effect.this_high_byte = 51;
        effect.block_after_high_byte[0] = 34;
        effect.block_after_high_byte[1] = 17;
        effect.emitters_begin = effect.emitters_end = effect.emitters_cap = 123;
        effect.palette[0] = effect.palette[255] = effect.palette_handle = 123;
        effect.tail_a = effect.tail_b = effect.tail_c = effect.tail_byte = 123;
        effect.list_head = effect.tail_d = effect.tail_e = 123;
        const auto before = effect;
        std::array<GridNode, 1> nodes{};
        EffectStore store{};
        store.self = slot(c.effect_ref);
        store.particles = {0x38001800, nodes};
        Device d(c, construct_calls, &effect);
        OA_CHECK(&render_construct_capped_effect(effect, store, d.hooks().picture) == &effect);
        check_bytes(c, construct_changes, construct_effect, before, effect);
        check_bytes(c, construct_changes, construct_nodes, GridNode{}, nodes[0]);
        OA_CHECK(store.particles.used == 1);
        d.check();
    }
}

template <class Case>
KingdomsEffect copy_source(const Case& c) {
    KingdomsEffect source{};
    const auto* a = c.source_layout;
    source.name = uint32_t(a[0]);
    source.width = a[1];
    source.height = a[2];
    source.surface = uint32_t(a[3]);
    source.pitch = uint32_t(a[4]);
    source.anchor_x = a[5];
    source.anchor_y = a[6];
    source.max_particles = a[7];
    source.start_intensity = a[8];
    source.fade_speed = a[9];
    source.rise = uint8_t(c.source_flags);
    source.translucent = uint8_t(c.source_flags >> 8);
    source.palette[0] = c.source_red;
    source.palette[255] = c.source_blue;
    source.packed[0] = c.source_light;
    source.packed[255] = c.source_dark;
    source.emitters_begin = slot(c.source_begin);
    source.emitters_end = slot(c.source_end);
    return source;
}

/// Carry the copied pair, links and grid from the first refill to the second.
void check_mixed_refill(
    KingdomsEffect& effect, EffectStore& store, std::array<GridNode, 3>& nodes
) {
    std::array<uint8_t, 320> grid{};
    for (const auto& c : mixed_refill_cases) {
        Device device(c, mixed_refill_calls, &effect);
        auto hooks = device.hooks();
        hooks.due = [](void*, oa_ref32, int32_t rate, int32_t& countdown) {
            if (--countdown > 0)
                return uint8_t{0};
            countdown = rate;
            return uint8_t{1};
        };
        effect.max_particles = c.effect_cap;
        const auto before = effect;
        const auto links = nodes;
        const auto cells = grid;
        const auto line = store.records[0].storage;
        const auto spray = store.records[1].storage;
        oa::base::rand15::rand15_seed(c.stream_seed);
        OA_CHECK(int(render_diffuse_particle_grid(effect, store, c.refill, hooks)) == c.result);
        device.check();
        std::copy_n(store.grid.get(), grid.size(), grid.begin());
        check_bytes(c, mixed_refill_changes, mixed_refill_effect, before, effect);
        check_bytes(c, mixed_refill_changes, mixed_refill_nodes, links, nodes);
        check_bytes(c, mixed_refill_changes, mixed_refill_cells, cells, grid);
        check_bytes(c, mixed_refill_changes, mixed_refill_line, line, store.records[0].storage);
        check_bytes(c, mixed_refill_changes, mixed_refill_spray, spray, store.records[1].storage);
        uint32_t seed = c.stream_seed;
        for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i)
            if (mixed_refill_calls[i].called == mixed_refill_calls_stream)
                oa::base::rand15::rand15_step(&seed);
        OA_CHECK(oa::base::rand15::rand15() == oa::base::rand15::rand15_step(&seed));
    }
}

/// Bind a fixture's operation table to the corresponding local emitter type.
template <class Emitter>
void set_emitter(
    TextureEmitterSlot& slot, const uint8_t (&bytes)[sizeof(Emitter)], TextureOperations type
) {
    auto* emitter = new (slot.storage.data()) Emitter;
    std::memcpy(emitter, bytes, sizeof(Emitter));
    emitter->operations = static_cast<oa_ref32>(type);
}

/// Compare every copied byte, including name padding and the lightning owner.
void check_emitter(const CopyEmittersCase& c, int buffer, const TextureEmitterSlot& record) {
    auto bytes = record.storage;
    TextureOperations type{};
    std::memcpy(&type, bytes.data(), sizeof type);
    const auto* table = type == TextureOperations::lightning ? c.refs_line
                        : type == TextureOperations::spray   ? c.refs_spray
                        : type == TextureOperations::burst   ? c.refs_burst
                                                             : nullptr;
    OA_CHECK(table != nullptr);
    if (table)
        std::memcpy(bytes.data(), table, sizeof type);
    check_bytes(c, copy_emitters_changes, buffer, filled<decltype(bytes)>(0xab), bytes);
}

/// Copy an unknown name, three emitters, or the pair used by the refill cases.
void check_copied_emitters(const CopyEmittersCase& c) {
    const auto source = copy_source(c);
    const size_t count = (source.emitters_end - source.emitters_begin) / sizeof(oa_ref32);
    EffectStore original{}, store{};
    original.self = 0x38001900;
    original.name = "Flame";
    original.first_emitter = 100;
    original.emitters = std::make_unique<oa_ref32[]>(count);
    std::array<TextureEmitterSlot, 3> input{}, output{};
    original.records = input;
    set_emitter<KingdomsEmitterSpray>(input[0], c.refs_spray, TextureOperations::spray);
    set_emitter<KingdomsEmitterLightning>(input[1], c.refs_line, TextureOperations::lightning);
    set_emitter<KingdomsEmitterBurst>(input[2], c.refs_burst, TextureOperations::burst);
    // Source records start at offsets 32, 128 and 224 in the fixture.
    for (size_t i = 0; i < count; ++i) {
        const auto index = (uint32_t(c.refs_items[i].offset) - 32) / 96;
        original.emitters[i] = original.first_emitter + index * uint32_t(sizeof(oa_ref32));
    }
    const auto saved = input;
    std::array<GridNode, 3> nodes{};
    store.particles = {0x38001800, nodes};
    store.self = slot(c.effect_ref);
    store.name_ref = 67;
    store.grid_ref = 0x38002000;
    store.pixels_ref = 0x38002200;
    constexpr oa_ref32 refs_base = 0x38002300;
    constexpr size_t destination = 300;
    store.emitters_ref = refs_base + destination;
    store.first_emitter = 200;
    store.records = std::span(output).first(count);
    for (auto& record : output)
        record.storage.fill(std::byte{0xab});
    KingdomsEffect effect{};
    Device device(c, copy_emitters_calls, &effect);
    device.store = &store;
    OA_CHECK(&render_copy_effect(effect, store, source, original, device.hooks()) == &effect);
    device.check();
    OA_CHECK(std::memcmp(saved.data(), input.data(), sizeof input) == 0);
    check_bytes(c, copy_emitters_changes, copy_emitters_effect, KingdomsEffect{}, effect);
    check_bytes(c, copy_emitters_changes, copy_emitters_nodes, GridNode{}, nodes[0]);

    // Translate the destination owner's tokens back to the fixture's allocation slots.
    constexpr std::array<oa_ref32, 3> allocations{0x38002500, 0x38002600, 0x38002800};
    constexpr std::array buffers{copy_emitters_line, copy_emitters_spray, copy_emitters_burst};
    std::array<oa_ref32, destination / sizeof(oa_ref32) + 4> before{};
    constexpr size_t first = destination / sizeof(oa_ref32);
    if (count == 1)
        before[first] = 0xffffffff;
    auto refs = before;
    for (size_t i = 0; i < count; ++i) {
        const auto ref = store.emitters[i];
        const auto offset = ref - store.first_emitter;
        const auto index = offset / sizeof(oa_ref32);
        OA_CHECK(!ref || (offset % sizeof(oa_ref32) == 0 && index < count));
        refs[first + i] = index < count ? allocations[index] : ref;
        if (count > 1)
            check_emitter(c, buffers[i], output[i]);
    }
    check_bytes(c, copy_emitters_changes, copy_emitters_refs, before, refs);
    if (count == 2) {
        for (auto& record : input)
            record.storage.fill(std::byte{});
        check_mixed_refill(effect, store, nodes);
    }
}

void check_copy() {
    for (const auto& c : duplicate_cases) {
        KingdomsEffect effect{}, source{};
        source = copy_source(c);
        EffectStore store{}, original{};
        original.self = 0x38001900;
        if (source.name)
            original.name = "Flame";
        original.emitters = std::make_unique<oa_ref32[]>(1);
        original.emitters[0] = slot(c.refs_item);
        std::array<TextureEmitterSlot, 1> input{}, output{};
        original.first_emitter = original.emitters[0];
        original.records = input;
        store.first_emitter = 124;
        store.records = output;
        std::span<std::byte> storage = input[0].storage;
        const KingdomsEmitterBurst burst{0, "burst", 19, 28, 17, 5};
        OA_CHECK(render_make_texture_emitter(storage, original.self, burst.name, &burst));

        std::array<GridNode, 1> nodes{};
        store.particles = {0x38001800, nodes};
        store.name_ref = 67;
        store.emitters_ref = 0x38002204;
        store.grid_ref = 0x38002000;
        store.pixels_ref = 0x38002100;
        Device d(c, duplicate_calls, &effect);
        d.store = &store;
        OA_CHECK(&render_copy_effect(effect, store, source, original, d.hooks()) == &effect);
        d.check();
        check_bytes(c, duplicate_changes, duplicate_effect, KingdomsEffect{}, effect);
        check_bytes(c, duplicate_changes, duplicate_nodes, GridNode{}, nodes[0]);
        OA_CHECK(store.name == original.name);
        if (source.name)
            OA_CHECK(store.name.data() != original.name.data());
        std::array<uint8_t, 20> grid{};
        std::array<uint16_t, 12> samples{};
        std::copy_n(store.grid.get(), 20, grid.begin());
        std::copy_n(store.pixels.get(), 12, samples.begin());
        check_bytes(c, duplicate_changes, duplicate_cells, filled<decltype(grid)>(0x55), grid);
        check_bytes(
            c, duplicate_changes, duplicate_samples, filled<decltype(samples)>(0x55), samples
        );
        std::array<oa_ref32, 4> refs{slot(c.refs_item)};
        const auto before = refs;
        if (store.emitters) {
            refs[1] = store.emitters[0];
            KingdomsEmitterBurst copy{};
            std::memcpy(&copy, output[0].storage.data(), sizeof copy);
            OA_CHECK(copy.operations == 2 && std::strcmp(copy.name, "burst") == 0);
            OA_CHECK(copy.x == 19 && copy.y == 28 && copy.update_rate == 17);
        }
        check_bytes(c, duplicate_changes, duplicate_refs, before, refs);
    }
}

template <class Case>
KingdomsEffect texture(const Case& c) {
    KingdomsEffect effect{};
    effect.width = int32_t(c.effect_width);
    effect.height = int32_t(c.effect_height);
    effect.max_particles = int32_t(c.effect_cap);
    effect.start_intensity = c.effect_start;
    effect.fade_speed = c.effect_fade;
    effect.rise = c.effect_rise;
    effect.emitters_begin = slot(c.effect_first);
    effect.emitters_end = slot(c.effect_last);
    effect.emitters_cap = slot(c.effect_limit);
    effect.palette_handle = c.effect_texture;
    effect.tail_a = c.effect_handle;
    effect.tail_b = slot(c.effect_grid);
    effect.tail_c = slot(c.effect_pixels);
    effect.list_head = 0x38001800;
    effect.tail_d = c.effect_count;
    effect.tail_e = c.effect_cursor;
    return effect;
}

template <class Ref>
void link(GridNode& node, const Ref* pair) {
    node.next = pair[0].buffer < 0 ? 0 : 0x38001800 + uint32_t(pair[0].offset);
    node.previous = pair[1].buffer < 0 ? 0 : 0x38001800 + uint32_t(pair[1].offset);
}

void check_destroy() {
    for (const auto& c : destroy_cases) {
        auto effect = texture(c);
        EffectStore store{};
        std::array<GridNode, 2> nodes{};
        std::array<oa_ref32, 2> free{};
        store.particles = {effect.list_head, nodes, 1 + c.effect_count, free};
        link(nodes[0], c.nodes_links);
        link(nodes[1], c.nodes_back);
        if (c.effect_count) {
            effect.name = 65;
            store.name = "Flame";
            store.emitters = std::make_unique<oa_ref32[]>(3);
            for (size_t i = 0; i < std::size(c.list_elements); ++i)
                store.emitters[i] = slot(c.list_elements[i]);
            store.grid = std::make_unique<uint8_t[]>(1);
            store.pixels = std::make_unique<uint16_t[]>(1);
        }
        const auto before = effect;
        const auto old_nodes = nodes;
        Device d(c, destroy_calls, &effect);
        render_destroy_effect(effect, store, d.hooks());
        d.check();
        check_bytes(c, destroy_changes, destroy_effect, before, effect);
        check_bytes(c, destroy_changes, destroy_nodes, old_nodes, nodes);
        OA_CHECK(!store.grid && !store.pixels && !store.emitters && store.name.empty());
        OA_CHECK(store.particles.available == 1 + c.effect_count);
        OA_CHECK(free[c.effect_count] == before.list_head);
    }
}

void check_diffusion() {
    for (const auto& c : diffuse_cases) {
        auto effect = texture(c);
        EffectStore store{};
        std::array<GridNode, 10> nodes{};
        std::array<oa_ref32, 10> free{};
        store.particles = {effect.list_head, nodes, 1 + c.effect_count, free};
        link(nodes[0], c.nodes_links0);
        link(nodes[1], c.nodes_links1);
        link(nodes[2], c.nodes_links2);
        link(nodes[3], c.nodes_links3);
        link(nodes[4], c.nodes_links4);
        link(nodes[5], c.nodes_links5);
        link(nodes[6], c.nodes_links6);
        nodes[1].particle = std::bit_cast<GridParticle>(c.nodes_point1);
        nodes[2].particle = std::bit_cast<GridParticle>(c.nodes_point2);
        nodes[3].particle = std::bit_cast<GridParticle>(c.nodes_point3);
        nodes[4].particle = std::bit_cast<GridParticle>(c.nodes_point4);
        nodes[5].particle = std::bit_cast<GridParticle>(c.nodes_point5);
        nodes[6].particle = std::bit_cast<GridParticle>(c.nodes_point6);
        store.emitters = std::make_unique<oa_ref32[]>(2);
        store.emitters[0] = slot(c.list_emitters[0]);
        store.emitters[1] = slot(c.list_emitters[1]);
        std::array<TextureEmitterSlot, 2> records{};
        store.first_emitter = store.emitters[0];
        store.records = records;
        for (auto& record : records) {
            std::span<std::byte> storage = record.storage;
            const KingdomsEmitterSpray spray{0, "spray", 515, 767, 1, 0, 10, 10, 20, 20};
            OA_CHECK(render_make_texture_emitter(storage, store.self, spray.name, &spray));
        }
        store.grid = std::make_unique<uint8_t[]>(30);
        auto grid = std::to_array(c.cells_grid);
        std::copy(grid.begin(), grid.end(), store.grid.get());
        const auto before = effect;
        const auto old_nodes = nodes;
        const auto old_grid = grid;
        Device d(c, diffuse_calls, &effect);
        OA_CHECK(int(render_diffuse_particle_grid(effect, store, c.refill, d.hooks())) == c.result);
        d.check();
        std::copy_n(store.grid.get(), 30, grid.begin());
        check_bytes(c, diffuse_changes, diffuse_effect, before, effect);
        check_bytes(c, diffuse_changes, diffuse_nodes, old_nodes, nodes);
        check_bytes(c, diffuse_changes, diffuse_cells, old_grid, grid);
        uint32_t released = 0;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = diffuse_calls[c.first_call + i];
            if (call.called == diffuse_calls_erase) {
                OA_CHECK(free[released++] == before.list_head + call.arguments[0].offset);
            }
        }
        OA_CHECK(released == store.particles.available);
    }
}

#ifndef _WIN32
/// Checks that an exhausted owner store stops with the list's name.
template <class F>
void check_exhaustion(const char* name, F run) {
    int ends[2]{};
    if (pipe(ends) != 0) {
        OA_CHECK(false);
        return;
    }
    const pid_t child = fork();
    if (child == 0) {
        close(ends[0]);
        if (dup2(ends[1], STDERR_FILENO) == -1)
            _exit(1);
        close(ends[1]);
        std::signal(SIGABRT, [](int) { _exit(77); });
        run();
        _exit(0);
    }
    close(ends[1]);
    char message[256]{};
    const auto got = read(ends[0], message, sizeof(message) - 1);
    close(ends[0]);
    int status{};
    OA_CHECK(child > 0 && waitpid(child, &status, 0) == child);
    OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 77);
    OA_CHECK(got > 0 && std::strstr(message, name) != nullptr);
}

void check_limits() {
    std::array<ParticleNode<ListParticle>, 2> nodes{};
    nodes[0].next = nodes[0].previous = 256;
    ParticleEmitter emitter{0, 0, 256, 0, 1};
    ParticleRange<ListParticle> list{256, std::span(nodes).first(1), 1};
    check_exhaustion("stationary particles", [&] {
        render_fill_emitter_to_cap(emitter, list, 1, {}, {});
    });
    check_exhaustion("particle links", [&] {
        emitter.head = 308;
        render_fill_emitter_to_cap(emitter, list, 1, {}, {});
    });
    check_exhaustion("particle links", [&] {
        emitter.head = 257;
        render_fill_emitter_to_cap(emitter, list, 1, {}, {});
    });
    for (const auto ref : {101u, 104u}) {
        check_exhaustion("texture emitter references", [ref] {
            KingdomsEffect effect{};
            effect.list_head = 256;
            effect.max_particles = 1;
            effect.emitters_begin = 64;
            effect.emitters_end = 68;
            EffectStore store{};
            std::array<GridNode, 1> storage{};
            storage[0].next = storage[0].previous = 256;
            store.particles = {256, storage, 1};
            std::array<TextureEmitterSlot, 1> slots{};
            store.records = slots;
            store.first_emitter = 100;
            store.emitters = std::make_unique<oa_ref32[]>(1);
            store.emitters[0] = ref;
            static_cast<void>(render_diffuse_particle_grid(effect, store, 1, {}));
        });
    }
    check_exhaustion("texture emitters", [] {
        KingdomsEffect effect{}, source{};
        source.emitters_begin = 64;
        source.emitters_end = 68;
        EffectStore store{};
        std::array<GridNode, 1> storage{};
        store.particles = {256, storage};
        Device d(duplicate_cases[0], duplicate_calls, &effect);
        render_copy_effect(effect, store, source, {}, d.hooks());
    });
    check_exhaustion("free grid nodes", [] {
        KingdomsEffect effect{};
        effect.list_head = 256;
        std::array<GridNode, 1> storage{};
        storage[0].next = storage[0].previous = 256;
        EffectStore store{};
        store.particles = {256, storage, 1};
        render_destroy_effect(effect, store, {});
    });
    // Only slot two can reach the empty draw buffer. Reject either invalid link first.
    for (const auto link : {0u, 2u, 3u}) {
        check_exhaustion(link == 2 ? "point vertices" : "particle links", [link] {
            KingdomsGame game{};
            std::array<ParticleNode<SplashParticle>, 2> points{};
            points[0].next = link;
            points[1].next = 1;
            ParticleStore<SplashParticle> store{points};
            ParticleChain screen{0, 0, 1, 1, 1};
            oa::kingdoms::present::core::PictureHooks hooks{};
            hooks.lock = [](void*) {};
            render_draw_visible_particles(screen, store, {}, game, {}, hooks);
        });
    }
}
#endif

/// Rejects malformed keys before they can write outside the palette.
void check_bad_keys() {
    for (const char* key :
         {"[color]{index=256;}", "[ramp]{startIndex=1;endIndex=256;}", "[color]{index=-1;}"}) {
        oa::formats::tdf::OwnedDocument doc;
        OA_CHECK(doc.parse(key));
        KingdomsEffect effect{};
        Device d(release_cases[0], release_calls, &effect);
        OA_CHECK(!render_read_effect_color_keys(effect, doc.root(), d.hooks().picture));
        d.check();
    }
}

} // namespace

int main() {
    OA_CHECK(not_implemented_render_effects_06().empty());
    check_bad_keys();
#ifndef _WIN32
    check_limits();
#endif
    check_motion();
    check_gravity();
    check_hail_smoke();
    check_emitters();
    check_lightning();
    for (const auto& c : spray_cases)
        check_points<SprayParticle>(c, spray_calls, spray_changes);
    for (const auto& c : splash_cases)
        check_points<SplashParticle>(c, splash_calls, splash_changes);
    check_spawned_spray();
    for (const auto& c : spray_walk_cases)
        check_spray_walk(c);
    check_palette();
    check_creation();
    check_copy();
    for (const auto& c : copy_emitters_cases)
        check_copied_emitters(c);
    check_destroy();
    check_diffusion();
    return oa::test::check_exit_status();
}
