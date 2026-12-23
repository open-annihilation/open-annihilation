// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Model emitter creation, draw order, steam blending and lightning displacement.

#include "oa/kingdoms/present/effects.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <span>
#include <type_traits>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present::effects;
namespace picture = oa::kingdoms::present::core;

// Reference cases, generated: set tmkzrqvrhy, 6 cases. Do not edit by hand.
enum FlameLaunchBuffer : int8_t {
    flame_launch_behavior,
    flame_launch_shot,
    flame_launch_actor,
    flame_launch_slot,
    flame_launch_emitter,
    flame_launch_node
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlameLaunchRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FlameLaunchCase {
    const char* name{};
    FlameLaunchRef arg_behavior{};
    FlameLaunchRef arg_shot{};
    FlameLaunchRef arg_actor{};
    FlameLaunchRef arg_slot{};
    uint32_t behavior_time{};
    uint32_t behavior_kind{};
    uint32_t shot_ready{};
    FlameLaunchRef free_head{};
    /// Index into flame_launch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into flame_launch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FlameLaunchCase flame_launch_cases[] = {
    {"normal",
     {flame_launch_behavior, 0},
     {flame_launch_shot, 0},
     {flame_launch_actor, 0},
     {flame_launch_slot, 0},
     30u,
     0u,
     10u,
     {flame_launch_node, 0},
     0,
     14,
     0,
     2},
    {"blue",
     {flame_launch_behavior, 0},
     {flame_launch_shot, 0},
     {flame_launch_actor, 0},
     {flame_launch_slot, 0},
     17u,
     1u,
     3072u,
     {flame_launch_node, 0},
     14,
     16,
     2,
     2},
    {"diesel",
     {flame_launch_behavior, 0},
     {flame_launch_shot, 0},
     {flame_launch_actor, 0},
     {flame_launch_slot, 0},
     21u,
     2u,
     4294967294u,
     {flame_launch_node, 0},
     30,
     15,
     4,
     2},
    {"instant",
     {flame_launch_behavior, 0},
     {flame_launch_shot, 0},
     {flame_launch_actor, 0},
     {flame_launch_slot, 0},
     0u,
     1u,
     4294967295u,
     {flame_launch_node, 0},
     45,
     18,
     6,
     2},
    {"negative",
     {flame_launch_behavior, 0},
     {flame_launch_shot, 0},
     {flame_launch_actor, 0},
     {flame_launch_slot, 0},
     4294967295u,
     0u,
     2u,
     {flame_launch_node, 0},
     63,
     14,
     8,
     2},
    {"no storage",
     {flame_launch_behavior, 0},
     {flame_launch_shot, 0},
     {flame_launch_actor, 0},
     {flame_launch_slot, 0},
     8u,
     2u,
     30u,
     {flame_launch_node, 0},
     77,
     1,
     10,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FlameLaunchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FlameLaunchChange flame_launch_changes[] = {
    {flame_launch_shot, 112, 0x28},   {flame_launch_shot, 169, 0x15},
    {flame_launch_shot, 171, 0x38},   {flame_launch_emitter, 0, 0x10},
    {flame_launch_emitter, 1, 0x5d},  {flame_launch_emitter, 2, 0x98},
    {flame_launch_emitter, 9, 0x16},  {flame_launch_emitter, 11, 0x38},
    {flame_launch_emitter, 16, 0xf4}, {flame_launch_emitter, 17, 0x01},
    {flame_launch_node, 1, 0x16},     {flame_launch_node, 3, 0x38},
    {flame_launch_node, 5, 0x16},     {flame_launch_node, 7, 0x38},
    {flame_launch_shot, 112, 0x11},   {flame_launch_shot, 113, 0x0c},
    {flame_launch_shot, 169, 0x15},   {flame_launch_shot, 171, 0x38},
    {flame_launch_emitter, 0, 0x10},  {flame_launch_emitter, 1, 0x5d},
    {flame_launch_emitter, 2, 0x98},  {flame_launch_emitter, 9, 0x16},
    {flame_launch_emitter, 11, 0x38}, {flame_launch_emitter, 16, 0xf4},
    {flame_launch_emitter, 17, 0x01}, {flame_launch_emitter, 20, 0x01},
    {flame_launch_node, 1, 0x16},     {flame_launch_node, 3, 0x38},
    {flame_launch_node, 5, 0x16},     {flame_launch_node, 7, 0x38},
    {flame_launch_shot, 112, 0x13},   {flame_launch_shot, 169, 0x15},
    {flame_launch_shot, 171, 0x38},   {flame_launch_emitter, 0, 0x10},
    {flame_launch_emitter, 1, 0x5d},  {flame_launch_emitter, 2, 0x98},
    {flame_launch_emitter, 9, 0x16},  {flame_launch_emitter, 11, 0x38},
    {flame_launch_emitter, 16, 0xf4}, {flame_launch_emitter, 17, 0x01},
    {flame_launch_emitter, 20, 0x02}, {flame_launch_node, 1, 0x16},
    {flame_launch_node, 3, 0x38},     {flame_launch_node, 5, 0x16},
    {flame_launch_node, 7, 0x38},     {flame_launch_shot, 112, 0xff},
    {flame_launch_shot, 113, 0xff},   {flame_launch_shot, 114, 0xff},
    {flame_launch_shot, 115, 0xff},   {flame_launch_shot, 169, 0x15},
    {flame_launch_shot, 171, 0x38},   {flame_launch_emitter, 0, 0x10},
    {flame_launch_emitter, 1, 0x5d},  {flame_launch_emitter, 2, 0x98},
    {flame_launch_emitter, 9, 0x16},  {flame_launch_emitter, 11, 0x38},
    {flame_launch_emitter, 16, 0xf4}, {flame_launch_emitter, 17, 0x01},
    {flame_launch_emitter, 20, 0x01}, {flame_launch_node, 1, 0x16},
    {flame_launch_node, 3, 0x38},     {flame_launch_node, 5, 0x16},
    {flame_launch_node, 7, 0x38},     {flame_launch_shot, 112, 0x01},
    {flame_launch_shot, 169, 0x15},   {flame_launch_shot, 171, 0x38},
    {flame_launch_emitter, 0, 0x10},  {flame_launch_emitter, 1, 0x5d},
    {flame_launch_emitter, 2, 0x98},  {flame_launch_emitter, 9, 0x16},
    {flame_launch_emitter, 11, 0x38}, {flame_launch_emitter, 16, 0xf4},
    {flame_launch_emitter, 17, 0x01}, {flame_launch_node, 1, 0x16},
    {flame_launch_node, 3, 0x38},     {flame_launch_node, 5, 0x16},
    {flame_launch_node, 7, 0x38},     {flame_launch_shot, 112, 0x26},
};

enum FlameLaunchCalled : uint8_t { flame_launch_calls_timed, flame_launch_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FlameLaunchCall {
    FlameLaunchCalled called{};
    uint8_t argument_count{};
    FlameLaunchRef arguments[4]{};
    FlameLaunchRef result{};
};

inline constexpr FlameLaunchCall flame_launch_calls[] = {
    {flame_launch_calls_timed,
     4,
     {{flame_launch_behavior, 0},
      {flame_launch_shot, 0},
      {flame_launch_actor, 0},
      {flame_launch_slot, 0}},
     {-1, 0}},
    {flame_launch_calls_allocate, 1, {{-1, 24}}, {flame_launch_emitter, 0}},
    {flame_launch_calls_timed,
     4,
     {{flame_launch_behavior, 0},
      {flame_launch_shot, 0},
      {flame_launch_actor, 0},
      {flame_launch_slot, 0}},
     {-1, 0}},
    {flame_launch_calls_allocate, 1, {{-1, 24}}, {flame_launch_emitter, 0}},
    {flame_launch_calls_timed,
     4,
     {{flame_launch_behavior, 0},
      {flame_launch_shot, 0},
      {flame_launch_actor, 0},
      {flame_launch_slot, 0}},
     {-1, 0}},
    {flame_launch_calls_allocate, 1, {{-1, 24}}, {flame_launch_emitter, 0}},
    {flame_launch_calls_timed,
     4,
     {{flame_launch_behavior, 0},
      {flame_launch_shot, 0},
      {flame_launch_actor, 0},
      {flame_launch_slot, 0}},
     {-1, 0}},
    {flame_launch_calls_allocate, 1, {{-1, 24}}, {flame_launch_emitter, 0}},
    {flame_launch_calls_timed,
     4,
     {{flame_launch_behavior, 0},
      {flame_launch_shot, 0},
      {flame_launch_actor, 0},
      {flame_launch_slot, 0}},
     {-1, 0}},
    {flame_launch_calls_allocate, 1, {{-1, 24}}, {flame_launch_emitter, 0}},
    {flame_launch_calls_timed,
     4,
     {{flame_launch_behavior, 0},
      {flame_launch_shot, 0},
      {flame_launch_actor, 0},
      {flame_launch_slot, 0}},
     {-1, 0}},
    {flame_launch_calls_allocate, 1, {{-1, 24}}, {-1, 0}},
};
// End of reference cases tmkzrqvrhy.

// Reference cases, generated: set ymgnrrnngj, 6 cases. Do not edit by hand.
enum FlameReapBuffer : int8_t { flame_reap_emitter, flame_reap_nodes };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlameReapRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FlameReapCase {
    const char* name{};
    FlameReapRef self{};
    FlameReapRef emitter_head{};
    uint32_t emitter_count{};
    FlameReapRef nodes_next0{};
    FlameReapRef nodes_previous0{};
    int32_t nodes_x0{};
    int32_t nodes_dx0{};
    int32_t nodes_life0{};
    FlameReapRef nodes_next1{};
    FlameReapRef nodes_previous1{};
    int32_t nodes_x1{};
    int32_t nodes_dx1{};
    int32_t nodes_life1{};
    FlameReapRef nodes_next2{};
    FlameReapRef nodes_previous2{};
    int32_t nodes_x2{};
    int32_t nodes_dx2{};
    int32_t nodes_life2{};
    FlameReapRef free_head{};
    uint8_t result{};
    /// Index into flame_reap_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr FlameReapCase flame_reap_cases[] = {
    {"empty",
     {flame_reap_emitter, 0},
     {flame_reap_nodes, 0},
     0u,
     {flame_reap_nodes, 0},
     {flame_reap_nodes, 0},
     0,
     0,
     0,
     {flame_reap_nodes, 0},
     {flame_reap_nodes, 0},
     500,
     3,
     0,
     {flame_reap_nodes, 0},
     {flame_reap_nodes, 0},
     1000,
     6,
     0,
     {-1, 0},
     0u,
     0,
     0},
    {"one",
     {flame_reap_emitter, 0},
     {flame_reap_nodes, 0},
     1u,
     {flame_reap_nodes, 44},
     {flame_reap_nodes, 44},
     0,
     0,
     0,
     {flame_reap_nodes, 0},
     {flame_reap_nodes, 0},
     500,
     3,
     1,
     {flame_reap_nodes, 44},
     {flame_reap_nodes, 44},
     1000,
     6,
     0,
     {-1, 0},
     0u,
     0,
     6},
    {"both",
     {flame_reap_emitter, 0},
     {flame_reap_nodes, 0},
     2u,
     {flame_reap_nodes, 44},
     {flame_reap_nodes, 88},
     0,
     0,
     0,
     {flame_reap_nodes, 88},
     {flame_reap_nodes, 0},
     500,
     3,
     2,
     {flame_reap_nodes, 0},
     {flame_reap_nodes, 44},
     1000,
     6,
     5,
     {-1, 0},
     1u,
     6,
     4},
    {"first",
     {flame_reap_emitter, 0},
     {flame_reap_nodes, 0},
     2u,
     {flame_reap_nodes, 44},
     {flame_reap_nodes, 88},
     0,
     0,
     0,
     {flame_reap_nodes, 88},
     {flame_reap_nodes, 0},
     500,
     3,
     0,
     {flame_reap_nodes, 0},
     {flame_reap_nodes, 44},
     1000,
     6,
     2,
     {-1, 0},
     1u,
     10,
     12},
    {"last",
     {flame_reap_emitter, 0},
     {flame_reap_nodes, 0},
     2u,
     {flame_reap_nodes, 44},
     {flame_reap_nodes, 88},
     0,
     0,
     0,
     {flame_reap_nodes, 88},
     {flame_reap_nodes, 0},
     500,
     3,
     3,
     {flame_reap_nodes, 0},
     {flame_reap_nodes, 44},
     1000,
     6,
     1,
     {-1, 0},
     1u,
     22,
     8},
    {"all",
     {flame_reap_emitter, 0},
     {flame_reap_nodes, 0},
     2u,
     {flame_reap_nodes, 44},
     {flame_reap_nodes, 88},
     0,
     0,
     0,
     {flame_reap_nodes, 88},
     {flame_reap_nodes, 0},
     500,
     3,
     1,
     {flame_reap_nodes, 0},
     {flame_reap_nodes, 44},
     1000,
     6,
     -6,
     {-1, 0},
     0u,
     30,
     10},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FlameReapChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FlameReapChange flame_reap_changes[] = {
    {flame_reap_emitter, 12, 0x00}, {flame_reap_nodes, 0, 0x00},    {flame_reap_nodes, 4, 0x00},
    {flame_reap_nodes, 45, 0x00},   {flame_reap_nodes, 47, 0x00},   {flame_reap_nodes, 76, 0x00},
    {flame_reap_nodes, 52, 0xf7},   {flame_reap_nodes, 76, 0x01},   {flame_reap_nodes, 96, 0xee},
    {flame_reap_nodes, 120, 0x04},  {flame_reap_emitter, 12, 0x01}, {flame_reap_nodes, 0, 0x58},
    {flame_reap_nodes, 44, 0x00},   {flame_reap_nodes, 45, 0x00},   {flame_reap_nodes, 47, 0x00},
    {flame_reap_nodes, 76, 0xff},   {flame_reap_nodes, 77, 0xff},   {flame_reap_nodes, 78, 0xff},
    {flame_reap_nodes, 79, 0xff},   {flame_reap_nodes, 92, 0x00},   {flame_reap_nodes, 96, 0xee},
    {flame_reap_nodes, 120, 0x01},  {flame_reap_emitter, 12, 0x01}, {flame_reap_nodes, 4, 0x2c},
    {flame_reap_nodes, 44, 0x00},   {flame_reap_nodes, 52, 0xf7},   {flame_reap_nodes, 76, 0x02},
    {flame_reap_nodes, 89, 0x00},   {flame_reap_nodes, 91, 0x00},   {flame_reap_nodes, 120, 0x00},
    {flame_reap_emitter, 12, 0x00}, {flame_reap_nodes, 0, 0x00},    {flame_reap_nodes, 4, 0x00},
    {flame_reap_nodes, 44, 0x00},   {flame_reap_nodes, 45, 0x00},   {flame_reap_nodes, 47, 0x00},
    {flame_reap_nodes, 76, 0x00},   {flame_reap_nodes, 88, 0x2c},   {flame_reap_nodes, 92, 0x00},
    {flame_reap_nodes, 120, 0xf9},
};
// End of reference cases ymgnrrnngj.

// Reference cases, generated: set phxjpsgtgh, 6 cases. Do not edit by hand.
enum FlameReleaseBuffer : int8_t { flame_release_emitter, flame_release_nodes };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlameReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FlameReleaseCase {
    const char* name{};
    FlameReleaseRef self{};
    uint32_t flags{};
    FlameReleaseRef emitter_head{};
    uint32_t emitter_count{};
    FlameReleaseRef nodes_next0{};
    FlameReleaseRef nodes_previous0{};
    int32_t nodes_x0{};
    int32_t nodes_dx0{};
    int32_t nodes_life0{};
    FlameReleaseRef nodes_next1{};
    FlameReleaseRef nodes_previous1{};
    int32_t nodes_x1{};
    int32_t nodes_dx1{};
    int32_t nodes_life1{};
    FlameReleaseRef nodes_next2{};
    FlameReleaseRef nodes_previous2{};
    int32_t nodes_x2{};
    int32_t nodes_dx2{};
    int32_t nodes_life2{};
    FlameReleaseRef free_head{};
    FlameReleaseRef result{};
    /// Index into flame_release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into flame_release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FlameReleaseCase flame_release_cases[] = {
    {"empty",
     {flame_release_emitter, 0},
     0u,
     {flame_release_nodes, 0},
     0u,
     {flame_release_nodes, 0},
     {flame_release_nodes, 0},
     0,
     0,
     0,
     {flame_release_nodes, 0},
     {flame_release_nodes, 0},
     500,
     3,
     0,
     {flame_release_nodes, 0},
     {flame_release_nodes, 0},
     1000,
     6,
     0,
     {-1, 0},
     {flame_release_emitter, 0},
     0,
     7,
     0,
     0},
    {"one",
     {flame_release_emitter, 0},
     1u,
     {flame_release_nodes, 0},
     1u,
     {flame_release_nodes, 44},
     {flame_release_nodes, 44},
     0,
     0,
     0,
     {flame_release_nodes, 0},
     {flame_release_nodes, 0},
     500,
     3,
     1,
     {flame_release_nodes, 44},
     {flame_release_nodes, 44},
     1000,
     6,
     0,
     {-1, 0},
     {flame_release_emitter, 0},
     7,
     9,
     0,
     1},
    {"both",
     {flame_release_emitter, 0},
     2u,
     {flame_release_nodes, 0},
     2u,
     {flame_release_nodes, 44},
     {flame_release_nodes, 88},
     0,
     0,
     0,
     {flame_release_nodes, 88},
     {flame_release_nodes, 0},
     500,
     3,
     2,
     {flame_release_nodes, 0},
     {flame_release_nodes, 44},
     1000,
     6,
     5,
     {-1, 0},
     {flame_release_emitter, 0},
     16,
     13,
     1,
     0},
    {"first",
     {flame_release_emitter, 0},
     3u,
     {flame_release_nodes, 0},
     2u,
     {flame_release_nodes, 44},
     {flame_release_nodes, 88},
     0,
     0,
     0,
     {flame_release_nodes, 88},
     {flame_release_nodes, 0},
     500,
     3,
     0,
     {flame_release_nodes, 0},
     {flame_release_nodes, 44},
     1000,
     6,
     2,
     {-1, 0},
     {flame_release_emitter, 0},
     29,
     13,
     1,
     1},
    {"last",
     {flame_release_emitter, 0},
     4u,
     {flame_release_nodes, 0},
     2u,
     {flame_release_nodes, 44},
     {flame_release_nodes, 88},
     0,
     0,
     0,
     {flame_release_nodes, 88},
     {flame_release_nodes, 0},
     500,
     3,
     3,
     {flame_release_nodes, 0},
     {flame_release_nodes, 44},
     1000,
     6,
     1,
     {-1, 0},
     {flame_release_emitter, 0},
     42,
     13,
     2,
     0},
    {"all",
     {flame_release_emitter, 0},
     5u,
     {flame_release_nodes, 0},
     2u,
     {flame_release_nodes, 44},
     {flame_release_nodes, 88},
     0,
     0,
     0,
     {flame_release_nodes, 88},
     {flame_release_nodes, 0},
     500,
     3,
     1,
     {flame_release_nodes, 0},
     {flame_release_nodes, 44},
     1000,
     6,
     -6,
     {-1, 0},
     {flame_release_emitter, 0},
     55,
     13,
     2,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FlameReleaseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FlameReleaseChange flame_release_changes[] = {
    {flame_release_emitter, 0, 0x10},  {flame_release_emitter, 1, 0x54},
    {flame_release_emitter, 2, 0xea},  {flame_release_emitter, 9, 0x00},
    {flame_release_emitter, 11, 0x00}, {flame_release_nodes, 1, 0x00},
    {flame_release_nodes, 3, 0x00},    {flame_release_emitter, 0, 0x10},
    {flame_release_emitter, 1, 0x54},  {flame_release_emitter, 2, 0xea},
    {flame_release_emitter, 9, 0x00},  {flame_release_emitter, 11, 0x00},
    {flame_release_emitter, 12, 0x00}, {flame_release_nodes, 4, 0x00},
    {flame_release_nodes, 45, 0x00},   {flame_release_nodes, 47, 0x00},
    {flame_release_emitter, 0, 0x10},  {flame_release_emitter, 1, 0x54},
    {flame_release_emitter, 2, 0xea},  {flame_release_emitter, 9, 0x00},
    {flame_release_emitter, 11, 0x00}, {flame_release_emitter, 12, 0x00},
    {flame_release_nodes, 0, 0x58},    {flame_release_nodes, 4, 0x00},
    {flame_release_nodes, 44, 0x00},   {flame_release_nodes, 45, 0x00},
    {flame_release_nodes, 47, 0x00},   {flame_release_nodes, 88, 0x2c},
    {flame_release_nodes, 92, 0x00},   {flame_release_emitter, 0, 0x10},
    {flame_release_emitter, 1, 0x54},  {flame_release_emitter, 2, 0xea},
    {flame_release_emitter, 9, 0x00},  {flame_release_emitter, 11, 0x00},
    {flame_release_emitter, 12, 0x00}, {flame_release_nodes, 0, 0x58},
    {flame_release_nodes, 4, 0x00},    {flame_release_nodes, 44, 0x00},
    {flame_release_nodes, 45, 0x00},   {flame_release_nodes, 47, 0x00},
    {flame_release_nodes, 88, 0x2c},   {flame_release_nodes, 92, 0x00},
    {flame_release_emitter, 0, 0x10},  {flame_release_emitter, 1, 0x54},
    {flame_release_emitter, 2, 0xea},  {flame_release_emitter, 9, 0x00},
    {flame_release_emitter, 11, 0x00}, {flame_release_emitter, 12, 0x00},
    {flame_release_nodes, 0, 0x58},    {flame_release_nodes, 4, 0x00},
    {flame_release_nodes, 44, 0x00},   {flame_release_nodes, 45, 0x00},
    {flame_release_nodes, 47, 0x00},   {flame_release_nodes, 88, 0x2c},
    {flame_release_nodes, 92, 0x00},   {flame_release_emitter, 0, 0x10},
    {flame_release_emitter, 1, 0x54},  {flame_release_emitter, 2, 0xea},
    {flame_release_emitter, 9, 0x00},  {flame_release_emitter, 11, 0x00},
    {flame_release_emitter, 12, 0x00}, {flame_release_nodes, 0, 0x58},
    {flame_release_nodes, 4, 0x00},    {flame_release_nodes, 44, 0x00},
    {flame_release_nodes, 45, 0x00},   {flame_release_nodes, 47, 0x00},
    {flame_release_nodes, 88, 0x2c},   {flame_release_nodes, 92, 0x00},
};

enum FlameReleaseCalled : uint8_t { flame_release_calls_drop };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FlameReleaseCall {
    FlameReleaseCalled called{};
    uint8_t argument_count{};
    FlameReleaseRef arguments[1]{};
    FlameReleaseRef result{};
};

inline constexpr FlameReleaseCall flame_release_calls[] = {
    {flame_release_calls_drop, 1, {{flame_release_emitter, 0}}, {-1, 0}},
    {flame_release_calls_drop, 1, {{flame_release_emitter, 0}}, {-1, 0}},
    {flame_release_calls_drop, 1, {{flame_release_emitter, 0}}, {-1, 0}},
};
// End of reference cases phxjpsgtgh.

/// Rebuild the recorded ring, then compare the list size, particle motion and lifetime.
/// Links are local slots, so compare their traversal separately from the sample bytes.
template <class Case, class Changes>
void check_flame_walk(const Case& row, const Changes& changes) {
    using Node = ParticleNode<FlameParticle>;
    std::array<Node, 3> nodes{};
    auto set = [&](size_t i, auto next, auto previous, int32_t x, int32_t dx, int32_t life) {
        nodes[i].next = static_cast<oa_ref32>(next.offset / sizeof(Node) + 1);
        nodes[i].previous = static_cast<oa_ref32>(previous.offset / sizeof(Node) + 1);
        nodes[i].particle.position.x = x;
        nodes[i].particle.velocity.x = dx;
        nodes[i].particle.life = life;
    };
    set(0, row.nodes_next0, row.nodes_previous0, row.nodes_x0, row.nodes_dx0, row.nodes_life0);
    set(1, row.nodes_next1, row.nodes_previous1, row.nodes_x1, row.nodes_dx1, row.nodes_life1);
    set(2, row.nodes_next2, row.nodes_previous2, row.nodes_x2, row.nodes_dx2, row.nodes_life2);
    ParticleChain list{};
    list.count = row.emitter_count;
    ParticleStore<FlameParticle> store{nodes, 0, 3};
    auto expected = nodes;
    auto expected_list = list;
    for (const auto& change : std::span{changes}.subspan(row.first_change, row.change_count)) {
        if (change.buffer == 0)
            reinterpret_cast<unsigned char*>(&expected_list)[change.offset] = change.value;
        else
            reinterpret_cast<unsigned char*>(expected.data())[change.offset] = change.value;
    }
    if constexpr (std::is_same_v<Case, FlameReleaseCase>) {
        const auto released =
            render_release_flames(list, store, static_cast<uint8_t>(row.flags), 0);
        const auto drops = std::span(flame_release_calls).subspan(row.first_call, row.call_count);
        OA_CHECK(drops.size() == (released ? 1u : 0u));
        for (const auto& drop : drops) {
            OA_CHECK(drop.called == flame_release_calls_drop);
            OA_CHECK(drop.arguments[0].buffer == row.self.buffer);
            OA_CHECK(drop.arguments[0].offset == row.self.offset);
        }
        // The original frees the head. Its address and our one-based slot
        // have different low bytes before release.
        OA_CHECK(list.sentinel == 0);
        OA_CHECK(store.free_head == 1);
    } else {
        OA_CHECK(render_reap_life_particles(list, store) == bool(row.result));
        auto link = nodes[0].next;
        for (size_t i = 1; i <= row.emitter_count; ++i) {
            if (expected[i].particle.life > 0) {
                OA_CHECK(link == i + 1);
                link = nodes[i].next;
            }
        }
        OA_CHECK(link == list.sentinel);
    }
    OA_CHECK(list.count == expected_list.count);
    for (size_t i = 0; i < nodes.size(); ++i)
        OA_CHECK(
            std::memcmp(&nodes[i].particle, &expected[i].particle, sizeof(FlameParticle)) == 0
        );
    auto free_node = store.free_head;
    if constexpr (std::is_same_v<Case, FlameReleaseCase>)
        free_node = nodes[0].next;
    for (size_t i = row.emitter_count; i > 0; --i) {
        if (!list.sentinel || expected[i].particle.life <= 0) {
            OA_CHECK(free_node == i + 1);
            free_node = nodes[i].next;
        }
    }
    OA_CHECK(free_node == 0);
}

/// Compare the launch suffix with the recorded timed call and allocation.
void check_flame_launch() {
    for (const auto& row : flame_launch_cases) {
        const auto calls = std::span{flame_launch_calls}.subspan(row.first_call, row.call_count);
        OA_CHECK(calls.size() == 2);
        OA_CHECK(calls.front().called == flame_launch_calls_timed);
        OA_CHECK(calls.back().called == flame_launch_calls_allocate);
        OA_CHECK(calls.back().arguments[0].offset == sizeof(FlameEmitter));
        KingdomsShot expected{};
        FlameEmitter emitter{};
        // The allocation in the recording starts zeroed, including the low byte of the head.
        emitter.list.sentinel = 0;
        ParticleLinks sentinel{};
        for (const auto& change :
             std::span{flame_launch_changes}.subspan(row.first_change, row.change_count)) {
            const auto write = [&](auto& object) {
                OA_CHECK(change.offset < sizeof(object));
                if (change.offset < sizeof(object))
                    reinterpret_cast<unsigned char*>(&object)[change.offset] = change.value;
            };
            if (change.buffer == flame_launch_shot)
                write(expected);
            else if (change.buffer == flame_launch_emitter)
                write(emitter);
            else if (change.buffer == flame_launch_node)
                write(sentinel);
            else
                OA_CHECK(false);
        }
        KingdomsShot shot{};
        shot.ready_tick = row.shot_ready;
        KingdomsFlameWeapon behavior{};
        behavior.emit_time = static_cast<int32_t>(row.behavior_time);
        behavior.kind = static_cast<int32_t>(row.behavior_kind);
        EmitterSlot<FlameEmitter> slot{};
        if (calls.back().result.buffer == flame_launch_emitter) {
            slot.reference = 1;
            slot.operations = 2;
            slot.head = 3;
        }
        render_attach_flame(shot, behavior, slot);
        OA_CHECK(shot.next_tick == expected.next_tick);
        OA_CHECK(bool(shot.object_a) == bool(expected.object_a));
        if (!expected.object_a)
            continue;
        OA_CHECK(shot.object_a == slot.reference);
        OA_CHECK(slot.emitter.kind == emitter.kind);
        OA_CHECK(slot.emitter.list.count == emitter.list.count);
        OA_CHECK(slot.emitter.list.cap == emitter.list.cap);
        OA_CHECK(slot.emitter.list.calls == slot.operations);
        OA_CHECK(slot.emitter.list.sentinel == slot.head);
        OA_CHECK(
            sentinel.next == emitter.list.sentinel && sentinel.previous == emitter.list.sentinel
        );
        OA_CHECK(slot.sentinel.next == slot.head && slot.sentinel.previous == slot.head);
    }
}

// Reference cases, generated: set jjgsztqgyw, 4 cases. Do not edit by hand.
enum BatchBuffer : int8_t {
    batch_list,
    batch_nodes,
    batch_lock,
    batch_device,
    batch_game,
    batch_methods,
    batch_vertices
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BatchRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BatchCase {
    BatchRef emitter{};
    BatchRef list_head{};
    BatchRef list_begin{};
    BatchRef nodes_links[2]{};
    BatchRef nodes_red[2]{};
    BatchRef nodes_blue[2]{};
    int32_t nodes_red_pos[3]{};
    int32_t nodes_red_point[4]{};
    int32_t nodes_blue_pos[3]{};
    int32_t nodes_blue_point[4]{};
    BatchRef device_ops{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    BatchRef world{};
    /// Index into batch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into batch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BatchCase batch_cases[] = {
    {{batch_list, 0},
     {batch_nodes, 0},
     {batch_vertices, 0},
     {{batch_nodes, 0}, {batch_nodes, 0}},
     {{batch_nodes, 0}, {batch_nodes, 120}},
     {{batch_nodes, 60}, {batch_nodes, 0}},
     {-327680, 327680, 1638400},
     {-19, 57, 29, 1525336},
     {2097152, -196608, -524288},
     {267, -934, 16777219, -1394567},
     {batch_methods, 0},
     {9, 4},
     {-50, -50, 500, 500},
     {batch_game, 0},
     0,
     0,
     0,
     4},
    {{batch_list, 0},
     {batch_nodes, 0},
     {batch_vertices, 0},
     {{batch_nodes, 120}, {batch_nodes, 60}},
     {{batch_nodes, 0}, {batch_nodes, 120}},
     {{batch_nodes, 60}, {batch_nodes, 0}},
     {-327680, 327680, 1638400},
     {-19, 57, 29, 1525336},
     {2097152, -196608, -524288},
     {267, -934, 16777219, -1394567},
     {batch_methods, 0},
     {9, 4},
     {-50, -50, 500, 500},
     {batch_game, 0},
     0,
     62,
     4,
     6},
    {{batch_list, 0},
     {batch_nodes, 0},
     {batch_vertices, 0},
     {{batch_nodes, 120}, {batch_nodes, 60}},
     {{batch_nodes, 0}, {batch_nodes, 120}},
     {{batch_nodes, 60}, {batch_nodes, 0}},
     {-327680, 327680, 1638400},
     {-19, 57, 29, 1525336},
     {2097152, -196608, -524288},
     {267, -934, 16777219, -1394567},
     {batch_methods, 0},
     {9, 4},
     {-50, -50, 10, 500},
     {batch_game, 0},
     62,
     34,
     10,
     6},
    {{batch_list, 0},
     {batch_nodes, 0},
     {batch_vertices, 0},
     {{batch_nodes, 120}, {batch_nodes, 60}},
     {{batch_nodes, 0}, {batch_nodes, 120}},
     {{batch_nodes, 60}, {batch_nodes, 0}},
     {-327680, 327680, 1638400},
     {-19, 57, 29, 1525336},
     {2097152, -196608, -524288},
     {267, -934, 16777219, -1394567},
     {batch_methods, 0},
     {9, 4},
     {400, 500, 800, 1024},
     {batch_game, 0},
     96,
     6,
     16,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BatchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BatchChange batch_changes[] = {
    {batch_nodes, 68, 0xf2},    {batch_nodes, 72, 0x13},    {batch_nodes, 128, 0x17},
    {batch_nodes, 129, 0x00},   {batch_nodes, 132, 0xf6},   {batch_nodes, 133, 0xff},
    {batch_vertices, 0, 0x00},  {batch_vertices, 1, 0x00},  {batch_vertices, 2, 0xb8},
    {batch_vertices, 3, 0x41},  {batch_vertices, 4, 0x00},  {batch_vertices, 5, 0x00},
    {batch_vertices, 6, 0x20},  {batch_vertices, 7, 0xc1},  {batch_vertices, 8, 0x02},
    {batch_vertices, 9, 0x00},  {batch_vertices, 10, 0x80}, {batch_vertices, 11, 0x4b},
    {batch_vertices, 12, 0x00}, {batch_vertices, 13, 0x00}, {batch_vertices, 14, 0x80},
    {batch_vertices, 15, 0x3f}, {batch_vertices, 16, 0x79}, {batch_vertices, 17, 0xb8},
    {batch_vertices, 18, 0xea}, {batch_vertices, 19, 0xff}, {batch_vertices, 24, 0x00},
    {batch_vertices, 25, 0x00}, {batch_vertices, 26, 0x00}, {batch_vertices, 27, 0x00},
    {batch_vertices, 28, 0x00}, {batch_vertices, 29, 0x00}, {batch_vertices, 30, 0x00},
    {batch_vertices, 31, 0x00}, {batch_vertices, 32, 0x00}, {batch_vertices, 33, 0x00},
    {batch_vertices, 34, 0x60}, {batch_vertices, 35, 0xc1}, {batch_vertices, 36, 0x00},
    {batch_vertices, 37, 0x00}, {batch_vertices, 38, 0x98}, {batch_vertices, 39, 0x41},
    {batch_vertices, 40, 0x00}, {batch_vertices, 41, 0x00}, {batch_vertices, 42, 0xe8},
    {batch_vertices, 43, 0x41}, {batch_vertices, 44, 0x00}, {batch_vertices, 45, 0x00},
    {batch_vertices, 46, 0x80}, {batch_vertices, 47, 0x3f}, {batch_vertices, 48, 0x58},
    {batch_vertices, 49, 0x46}, {batch_vertices, 50, 0x17}, {batch_vertices, 51, 0x00},
    {batch_vertices, 56, 0x00}, {batch_vertices, 57, 0x00}, {batch_vertices, 58, 0x00},
    {batch_vertices, 59, 0x00}, {batch_vertices, 60, 0x00}, {batch_vertices, 61, 0x00},
    {batch_vertices, 62, 0x00}, {batch_vertices, 63, 0x00}, {batch_nodes, 68, 0xf2},
    {batch_nodes, 72, 0x13},    {batch_nodes, 128, 0x17},   {batch_nodes, 129, 0x00},
    {batch_nodes, 132, 0xf6},   {batch_nodes, 133, 0xff},   {batch_vertices, 0, 0x00},
    {batch_vertices, 1, 0x00},  {batch_vertices, 2, 0x60},  {batch_vertices, 3, 0xc1},
    {batch_vertices, 4, 0x00},  {batch_vertices, 5, 0x00},  {batch_vertices, 6, 0x98},
    {batch_vertices, 7, 0x41},  {batch_vertices, 8, 0x00},  {batch_vertices, 9, 0x00},
    {batch_vertices, 10, 0xe8}, {batch_vertices, 11, 0x41}, {batch_vertices, 12, 0x00},
    {batch_vertices, 13, 0x00}, {batch_vertices, 14, 0x80}, {batch_vertices, 15, 0x3f},
    {batch_vertices, 16, 0x58}, {batch_vertices, 17, 0x46}, {batch_vertices, 18, 0x17},
    {batch_vertices, 19, 0x00}, {batch_vertices, 24, 0x00}, {batch_vertices, 25, 0x00},
    {batch_vertices, 26, 0x00}, {batch_vertices, 27, 0x00}, {batch_vertices, 28, 0x00},
    {batch_vertices, 29, 0x00}, {batch_vertices, 30, 0x00}, {batch_vertices, 31, 0x00},
    {batch_nodes, 68, 0xf2},    {batch_nodes, 72, 0x13},    {batch_nodes, 128, 0x17},
    {batch_nodes, 129, 0x00},   {batch_nodes, 132, 0xf6},   {batch_nodes, 133, 0xff},
};

enum BatchCalled : uint8_t {
    batch_calls_holder,
    batch_calls_enter,
    batch_calls_leave,
    batch_calls_mode,
    batch_calls_submit
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BatchCall {
    BatchCalled called{};
    uint8_t argument_count{};
    BatchRef arguments[4]{};
    BatchRef result{};
};

inline constexpr BatchCall batch_calls[] = {
    {batch_calls_holder, 0, {}, {batch_lock, 0}},
    {batch_calls_enter, 1, {{batch_lock, 0}}, {batch_device, 0}},
    {batch_calls_holder, 0, {}, {batch_lock, 0}},
    {batch_calls_leave, 1, {{batch_lock, 0}}, {-1, 0}},
    {batch_calls_holder, 0, {}, {batch_lock, 0}},
    {batch_calls_enter, 1, {{batch_lock, 0}}, {batch_device, 0}},
    {batch_calls_mode, 3, {{batch_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {batch_calls_submit, 4, {{batch_device, 0}, {-1, 1}, {batch_vertices, 0}, {-1, 2}}, {-1, 0}},
    {batch_calls_holder, 0, {}, {batch_lock, 0}},
    {batch_calls_leave, 1, {{batch_lock, 0}}, {-1, 0}},
    {batch_calls_holder, 0, {}, {batch_lock, 0}},
    {batch_calls_enter, 1, {{batch_lock, 0}}, {batch_device, 0}},
    {batch_calls_mode, 3, {{batch_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {batch_calls_submit, 4, {{batch_device, 0}, {-1, 1}, {batch_vertices, 0}, {-1, 1}}, {-1, 0}},
    {batch_calls_holder, 0, {}, {batch_lock, 0}},
    {batch_calls_leave, 1, {{batch_lock, 0}}, {-1, 0}},
    {batch_calls_holder, 0, {}, {batch_lock, 0}},
    {batch_calls_enter, 1, {{batch_lock, 0}}, {batch_device, 0}},
    {batch_calls_holder, 0, {}, {batch_lock, 0}},
    {batch_calls_leave, 1, {{batch_lock, 0}}, {-1, 0}},
};
// End of reference cases jjgsztqgyw.

// Reference cases, generated: set nxxwnwswsw, 11 cases. Do not edit by hand.
enum BoltBuffer : int8_t { bolt_points, bolt_stream };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BoltRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BoltCase {
    BoltRef line{};
    int32_t low{};
    int32_t high{};
    int32_t amplitude{};
    int32_t points_xy[18]{};
    uint32_t stream_seed{};
    /// Index into bolt_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bolt_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BoltCase bolt_cases[] = {
    {{bolt_points, 0},
     0,
     8,
     2,
     {9, 14, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 71, 22},
     421u,
     0,
     18,
     0,
     7},
    {{bolt_points, 0},
     0,
     1,
     3,
     {1, 2, 12, 13, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     1u,
     18,
     0,
     7,
     0},
    {{bolt_points, 0},
     0,
     8,
     5,
     {18, 14, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, -10, 12},
     47u,
     18,
     30,
     7,
     7},
    {{bolt_points, 0},
     1,
     6,
     1,
     {0, 0, -41, 22, 0, 0, 0, 0, 0, 0, 0, 0, 103, -17, 0, 0, 0, 0},
     8u,
     48,
     21,
     14,
     4},
    {{bolt_points, 0},
     0,
     2,
     7,
     {-10, 25, 0, 0, 10, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     12u,
     69,
     4,
     18,
     1},
    {{bolt_points, 0},
     1,
     3,
     6,
     {0, 0, 20, -43, 0, 0, 41, -65, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     9u,
     73,
     8,
     19,
     1},
    {{bolt_points, 0},
     0,
     5,
     0,
     {5, 2, 0, 0, 0, 0, 0, 0, 0, 0, 12, 8, 0, 0, 0, 0, 0, 0},
     1u,
     81,
     12,
     20,
     4},
    {{bolt_points, 0},
     0,
     4,
     -4,
     {2, -8, 0, 0, 0, 0, 0, 0, -7, 3, 0, 0, 0, 0, 0, 0, 0, 0},
     42u,
     93,
     18,
     24,
     3},
    {{bolt_points, 0},
     0,
     3,
     150000,
     {2147483647, (-2147483647 - 1), 0, 0, 0, 0, 100, -10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     9u,
     111,
     20,
     27,
     2},
    {{bolt_points, 0},
     0,
     2,
     16384,
     {0, 0, 0, 0, 1, (-2147483647 - 1), 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     1u,
     131,
     7,
     29,
     1},
    {{bolt_points, 0},
     0,
     2,
     6,
     {1, 4, 0, 0, 8, -2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     123u,
     138,
     9,
     30,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BoltChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BoltChange bolt_changes[] = {
    {bolt_points, 8, 0x10},  {bolt_points, 12, 0x0d}, {bolt_points, 16, 0x18},
    {bolt_points, 20, 0x0e}, {bolt_points, 24, 0x20}, {bolt_points, 28, 0x0e},
    {bolt_points, 32, 0x28}, {bolt_points, 36, 0x10}, {bolt_points, 40, 0x2f},
    {bolt_points, 44, 0x11}, {bolt_points, 48, 0x37}, {bolt_points, 52, 0x13},
    {bolt_points, 56, 0x3f}, {bolt_points, 60, 0x13}, {bolt_stream, 20, 0x12},
    {bolt_stream, 21, 0x76}, {bolt_stream, 22, 0x33}, {bolt_stream, 23, 0x1f},
    {bolt_points, 8, 0x0b},  {bolt_points, 12, 0x0d}, {bolt_points, 16, 0x09},
    {bolt_points, 20, 0x0d}, {bolt_points, 24, 0x04}, {bolt_points, 28, 0x0d},
    {bolt_points, 32, 0xff}, {bolt_points, 33, 0xff}, {bolt_points, 34, 0xff},
    {bolt_points, 35, 0xff}, {bolt_points, 36, 0x0d}, {bolt_points, 40, 0xfd},
    {bolt_points, 41, 0xff}, {bolt_points, 42, 0xff}, {bolt_points, 43, 0xff},
    {bolt_points, 44, 0x0c}, {bolt_points, 48, 0xf7}, {bolt_points, 49, 0xff},
    {bolt_points, 50, 0xff}, {bolt_points, 51, 0xff}, {bolt_points, 52, 0x0c},
    {bolt_points, 56, 0xf8}, {bolt_points, 57, 0xff}, {bolt_points, 58, 0xff},
    {bolt_points, 59, 0xff}, {bolt_points, 60, 0x0c}, {bolt_stream, 20, 0x24},
    {bolt_stream, 21, 0xc9}, {bolt_stream, 22, 0x1a}, {bolt_stream, 23, 0x5c},
    {bolt_points, 16, 0xfb}, {bolt_points, 17, 0xff}, {bolt_points, 18, 0xff},
    {bolt_points, 19, 0xff}, {bolt_points, 20, 0x0b}, {bolt_points, 24, 0x1f},
    {bolt_points, 28, 0x01}, {bolt_points, 32, 0x43}, {bolt_points, 36, 0xf7},
    {bolt_points, 37, 0xff}, {bolt_points, 38, 0xff}, {bolt_points, 39, 0xff},
    {bolt_points, 40, 0x55}, {bolt_points, 44, 0xf3}, {bolt_points, 45, 0xff},
    {bolt_points, 46, 0xff}, {bolt_points, 47, 0xff}, {bolt_stream, 20, 0x4c},
    {bolt_stream, 21, 0xa3}, {bolt_stream, 22, 0x7f}, {bolt_stream, 23, 0xf9},
    {bolt_points, 12, 0x08}, {bolt_stream, 20, 0x9f}, {bolt_stream, 21, 0xce},
    {bolt_stream, 22, 0x4d}, {bolt_points, 16, 0x18}, {bolt_points, 20, 0xca},
    {bolt_points, 21, 0xff}, {bolt_points, 22, 0xff}, {bolt_points, 23, 0xff},
    {bolt_stream, 20, 0xa8}, {bolt_stream, 21, 0x02}, {bolt_stream, 22, 0x44},
    {bolt_points, 8, 0x06},  {bolt_points, 12, 0x03}, {bolt_points, 16, 0x08},
    {bolt_points, 20, 0x05}, {bolt_points, 24, 0x0a}, {bolt_points, 28, 0x06},
    {bolt_points, 32, 0x0b}, {bolt_points, 36, 0x07}, {bolt_stream, 20, 0x15},
    {bolt_stream, 21, 0x71}, {bolt_stream, 22, 0x84}, {bolt_stream, 23, 0xe7},
    {bolt_points, 8, 0x06},  {bolt_points, 12, 0xfb}, {bolt_points, 13, 0xff},
    {bolt_points, 14, 0xff}, {bolt_points, 15, 0xff}, {bolt_points, 16, 0x02},
    {bolt_points, 20, 0xfe}, {bolt_points, 21, 0xff}, {bolt_points, 22, 0xff},
    {bolt_points, 23, 0xff}, {bolt_points, 24, 0xfe}, {bolt_points, 25, 0xff},
    {bolt_points, 26, 0xff}, {bolt_points, 27, 0xff}, {bolt_stream, 20, 0xe7},
    {bolt_stream, 21, 0x8e}, {bolt_stream, 22, 0xcd}, {bolt_stream, 23, 0x45},
    {bolt_points, 8, 0xb0},  {bolt_points, 9, 0xb8},  {bolt_points, 10, 0xfd},
    {bolt_points, 11, 0xbf}, {bolt_points, 12, 0xfb}, {bolt_points, 13, 0xff},
    {bolt_points, 14, 0xff}, {bolt_points, 15, 0x3f}, {bolt_points, 16, 0x8a},
    {bolt_points, 17, 0xdc}, {bolt_points, 18, 0xfe}, {bolt_points, 19, 0xdf},
    {bolt_points, 20, 0x02}, {bolt_points, 21, 0x92}, {bolt_points, 22, 0xfe},
    {bolt_points, 23, 0x1f}, {bolt_stream, 20, 0xcb}, {bolt_stream, 21, 0x36},
    {bolt_stream, 22, 0x07}, {bolt_stream, 23, 0x18}, {bolt_points, 12, 0x29},
    {bolt_points, 13, 0xc0}, {bolt_points, 14, 0xff}, {bolt_points, 15, 0xbf},
    {bolt_stream, 20, 0xc0}, {bolt_stream, 21, 0xe2}, {bolt_stream, 22, 0x29},
    {bolt_points, 8, 0x04},  {bolt_points, 12, 0xfb}, {bolt_points, 13, 0xff},
    {bolt_points, 14, 0xff}, {bolt_points, 15, 0xff}, {bolt_stream, 20, 0x52},
    {bolt_stream, 21, 0x49}, {bolt_stream, 22, 0xb8}, {bolt_stream, 23, 0x01},
};

enum BoltCalled : uint8_t { bolt_calls_state };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BoltCall {
    BoltCalled called{};
    uint8_t argument_count{};
    BoltRef arguments[1]{};
    BoltRef result{};
};

inline constexpr BoltCall bolt_calls[] = {
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}}, {bolt_calls_state, 0, {}, {bolt_stream, 0}},
    {bolt_calls_state, 0, {}, {bolt_stream, 0}},
};
// End of reference cases nxxwnwswsw.

// Reference cases, generated: set tmptxzqjst, 1 case. Do not edit by hand.
enum BubblesBuffer : int8_t { bubbles_a, bubbles_b };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BubblesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BubblesCase {
    BubblesRef start{};
    BubblesRef end{};
    int32_t life{};
    int32_t layer{};
    int32_t a_xyz[3]{};
    int32_t b_xyz[3]{};
};

inline constexpr BubblesCase bubbles_cases[] = {
    {{bubbles_a, 0}, {bubbles_b, 0}, 8, 7, {-8, 49, 67}, {-8, 1310720, 67}},
};
// End of reference cases tmptxzqjst.

// Reference cases, generated: set hsyqhwxxjn, 4 cases. Do not edit by hand.
enum CircleBuffer : int8_t {
    circle_list,
    circle_nodes,
    circle_lock,
    circle_device,
    circle_game,
    circle_seq,
    circle_frames
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CircleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CircleCase {
    CircleRef emitter{};
    CircleRef list_head{};
    CircleRef list_begin{};
    CircleRef nodes_links[2]{};
    CircleRef nodes_red[2]{};
    CircleRef nodes_blue[2]{};
    int32_t nodes_red_pos[3]{};
    CircleRef nodes_red_seq{};
    int32_t nodes_red_remaining{};
    int32_t nodes_red_total{};
    int32_t nodes_blue_pos[3]{};
    CircleRef nodes_blue_seq{};
    int32_t nodes_blue_remaining{};
    int32_t nodes_blue_total{};
    CircleRef device_ops{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    uint16_t seq_count{};
    CircleRef seq_frame0{};
    CircleRef seq_frame1{};
    CircleRef seq_frame2{};
    CircleRef seq_frame3{};
    CircleRef world{};
    /// Index into circle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CircleCase circle_cases[] = {
    {{circle_list, 0},
     {circle_nodes, 0},
     {-1, 0},
     {{circle_nodes, 0}, {circle_nodes, 0}},
     {{circle_nodes, 0}, {circle_nodes, 88}},
     {{circle_nodes, 44}, {circle_nodes, 0}},
     {-327680, 327680, 1638400},
     {circle_seq, 0},
     4,
     8,
     {2097152, -196608, -524288},
     {circle_seq, 0},
     1,
     8,
     {-1, 0},
     {9, 4},
     {-50, -50, 500, 500},
     4u,
     {circle_frames, 0},
     {circle_frames, 24},
     {circle_frames, 48},
     {circle_frames, 72},
     {circle_game, 0},
     0,
     4},
    {{circle_list, 0},
     {circle_nodes, 0},
     {-1, 0},
     {{circle_nodes, 88}, {circle_nodes, 44}},
     {{circle_nodes, 0}, {circle_nodes, 88}},
     {{circle_nodes, 44}, {circle_nodes, 0}},
     {-327680, 327680, 1638400},
     {circle_seq, 0},
     4,
     8,
     {2097152, -196608, -524288},
     {circle_seq, 0},
     1,
     8,
     {-1, 0},
     {9, 4},
     {-50, -50, 500, 500},
     4u,
     {circle_frames, 0},
     {circle_frames, 24},
     {circle_frames, 48},
     {circle_frames, 72},
     {circle_game, 0},
     4,
     6},
    {{circle_list, 0},
     {circle_nodes, 0},
     {-1, 0},
     {{circle_nodes, 88}, {circle_nodes, 44}},
     {{circle_nodes, 0}, {circle_nodes, 88}},
     {{circle_nodes, 44}, {circle_nodes, 0}},
     {-327680, 327680, 1638400},
     {circle_seq, 0},
     4,
     8,
     {2097152, -196608, -524288},
     {circle_seq, 0},
     1,
     8,
     {-1, 0},
     {9, 4},
     {-50, -50, 10, 500},
     4u,
     {circle_frames, 0},
     {circle_frames, 24},
     {circle_frames, 48},
     {circle_frames, 72},
     {circle_game, 0},
     10,
     5},
    {{circle_list, 0},
     {circle_nodes, 0},
     {-1, 0},
     {{circle_nodes, 88}, {circle_nodes, 44}},
     {{circle_nodes, 0}, {circle_nodes, 88}},
     {{circle_nodes, 44}, {circle_nodes, 0}},
     {-327680, 327680, 1638400},
     {circle_seq, 0},
     4,
     8,
     {2097152, -196608, -524288},
     {circle_seq, 0},
     1,
     8,
     {-1, 0},
     {9, 4},
     {400, 500, 800, 1024},
     4u,
     {circle_frames, 0},
     {circle_frames, 24},
     {circle_frames, 48},
     {circle_frames, 72},
     {circle_game, 0},
     15,
     4},
};

enum CircleCalled : uint8_t {
    circle_calls_holder,
    circle_calls_enter,
    circle_calls_leave,
    circle_calls_draw
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CircleCall {
    CircleCalled called{};
    uint8_t argument_count{};
    CircleRef arguments[6]{};
    CircleRef result{};
};

inline constexpr CircleCall circle_calls[] = {
    {circle_calls_holder, 0, {}, {circle_lock, 0}},
    {circle_calls_enter, 1, {{circle_lock, 0}}, {circle_device, 0}},
    {circle_calls_holder, 0, {}, {circle_lock, 0}},
    {circle_calls_leave, 1, {{circle_lock, 0}}, {-1, 0}},
    {circle_calls_holder, 0, {}, {circle_lock, 0}},
    {circle_calls_enter, 1, {{circle_lock, 0}}, {circle_device, 0}},
    {circle_calls_draw,
     6,
     {{circle_frames, 72}, {-1, 23}, {-1, 4294967286}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circle_calls_draw,
     6,
     {{circle_frames, 48}, {-1, 4294967282}, {-1, 19}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circle_calls_holder, 0, {}, {circle_lock, 0}},
    {circle_calls_leave, 1, {{circle_lock, 0}}, {-1, 0}},
    {circle_calls_holder, 0, {}, {circle_lock, 0}},
    {circle_calls_enter, 1, {{circle_lock, 0}}, {circle_device, 0}},
    {circle_calls_draw,
     6,
     {{circle_frames, 48}, {-1, 4294967282}, {-1, 19}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circle_calls_holder, 0, {}, {circle_lock, 0}},
    {circle_calls_leave, 1, {{circle_lock, 0}}, {-1, 0}},
    {circle_calls_holder, 0, {}, {circle_lock, 0}},
    {circle_calls_enter, 1, {{circle_lock, 0}}, {circle_device, 0}},
    {circle_calls_holder, 0, {}, {circle_lock, 0}},
    {circle_calls_leave, 1, {{circle_lock, 0}}, {-1, 0}},
};
// End of reference cases hsyqhwxxjn.

// Reference cases, generated: set wzhtjzvsvt, 4 cases. Do not edit by hand.
enum DarkBuffer : int8_t { dark_a, dark_model, dark_emitter, dark_head, dark_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DarkRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DarkCase {
    DarkRef point{};
    DarkRef owner{};
    int32_t a_xyz[3]{};
    DarkRef model_smoke{};
    DarkRef world{};
    DarkRef shared_smoke{};
    DarkRef free_node{};
    /// Index into dark_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into dark_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DarkCase dark_cases[] = {
    {{dark_a, 0},
     {dark_model, 0},
     {-8, 49, 67},
     {-1, 0},
     {dark_game, 0},
     {dark_game, 80},
     {dark_head, 0},
     0,
     22,
     0,
     2},
    {{dark_a, 0},
     {dark_model, 0},
     {-8, 1310720, 67},
     {dark_emitter, 0},
     {dark_game, 0},
     {dark_game, 80},
     {dark_head, 0},
     22,
     0,
     2,
     1},
    {{dark_a, 0},
     {-1, 0},
     {-8, 49, 67},
     {-1, 0},
     {dark_game, 0},
     {dark_game, 80},
     {dark_head, 0},
     22,
     0,
     3,
     1},
    {{dark_a, 0},
     {dark_model, 0},
     {-8, 1310720, 67},
     {-1, 0},
     {dark_game, 0},
     {dark_game, 80},
     {dark_head, 0},
     22,
     0,
     4,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DarkChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DarkChange dark_changes[] = {
    {dark_model, 381, 0x13},  {dark_model, 383, 0x38},  {dark_emitter, 0, 0x10},
    {dark_emitter, 1, 0xef},  {dark_emitter, 2, 0xd3},  {dark_emitter, 3, 0x00},
    {dark_emitter, 8, 0x00},  {dark_emitter, 9, 0x14},  {dark_emitter, 10, 0x00},
    {dark_emitter, 11, 0x38}, {dark_emitter, 12, 0x00}, {dark_emitter, 13, 0x00},
    {dark_emitter, 14, 0x00}, {dark_emitter, 15, 0x00}, {dark_emitter, 16, 0x0a},
    {dark_emitter, 17, 0x00}, {dark_emitter, 18, 0x00}, {dark_emitter, 19, 0x00},
    {dark_head, 1, 0x14},     {dark_head, 3, 0x38},     {dark_head, 5, 0x14},
    {dark_head, 7, 0x38},
};

enum DarkCalled : uint8_t { dark_calls_allocate, dark_calls_spawn };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DarkCall {
    DarkCalled called{};
    uint8_t argument_count{};
    DarkRef arguments[6]{};
    DarkRef result{};
};

inline constexpr DarkCall dark_calls[] = {
    {dark_calls_allocate, 1, {{-1, 20}}, {dark_emitter, 0}},
    {dark_calls_spawn,
     6,
     {{dark_emitter, 0}, {-1, 1}, {dark_a, 0}, {-1, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {dark_calls_spawn,
     6,
     {{dark_emitter, 0}, {-1, 1}, {dark_a, 0}, {-1, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {dark_calls_spawn,
     6,
     {{dark_game, 80}, {-1, 1}, {dark_a, 0}, {-1, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {dark_calls_allocate, 1, {{-1, 20}}, {-1, 0}},
    {dark_calls_spawn, 6, {{-1, 0}, {-1, 1}, {dark_a, 0}, {-1, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
};
// End of reference cases wzhtjzvsvt.

// Reference cases, generated: set hthsvkjrkg, 4 cases. Do not edit by hand.
enum FireBuffer : int8_t {
    fire_list,
    fire_nodes,
    fire_lock,
    fire_device,
    fire_game,
    fire_seq,
    fire_frames
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FireRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FireCase {
    FireRef emitter{};
    FireRef list_head{};
    FireRef list_begin{};
    FireRef nodes_links[2]{};
    FireRef nodes_red[2]{};
    FireRef nodes_blue[2]{};
    int32_t nodes_red_pos[3]{};
    int32_t nodes_red_kind{};
    int32_t nodes_red_remaining{};
    int32_t nodes_red_total{};
    int32_t nodes_blue_pos[3]{};
    int32_t nodes_blue_kind{};
    int32_t nodes_blue_remaining{};
    int32_t nodes_blue_total{};
    FireRef device_ops{};
    int32_t game_view[2]{};
    FireRef game_flame{};
    FireRef game_blue{};
    FireRef game_diesel{};
    int32_t game_clip[4]{};
    uint16_t seq_count{};
    FireRef seq_frame0{};
    FireRef seq_frame1{};
    FireRef seq_frame2{};
    FireRef seq_frame3{};
    FireRef world{};
    /// Index into fire_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FireCase fire_cases[] = {
    {{fire_list, 0},
     {fire_nodes, 0},
     {-1, 0},
     {{fire_nodes, 0}, {fire_nodes, 0}},
     {{fire_nodes, 0}, {fire_nodes, 88}},
     {{fire_nodes, 44}, {fire_nodes, 0}},
     {-327680, 327680, 1638400},
     0,
     4,
     8,
     {2097152, -196608, -524288},
     1,
     1,
     8,
     {-1, 0},
     {9, 4},
     {fire_seq, 0},
     {fire_seq, 0},
     {fire_seq, 0},
     {-50, -50, 500, 500},
     4u,
     {fire_frames, 0},
     {fire_frames, 24},
     {fire_frames, 48},
     {fire_frames, 72},
     {fire_game, 0},
     0,
     4},
    {{fire_list, 0},
     {fire_nodes, 0},
     {-1, 0},
     {{fire_nodes, 88}, {fire_nodes, 44}},
     {{fire_nodes, 0}, {fire_nodes, 88}},
     {{fire_nodes, 44}, {fire_nodes, 0}},
     {-327680, 327680, 1638400},
     1,
     4,
     8,
     {2097152, -196608, -524288},
     2,
     1,
     8,
     {-1, 0},
     {9, 4},
     {fire_seq, 0},
     {fire_seq, 0},
     {fire_seq, 0},
     {-50, -50, 500, 500},
     4u,
     {fire_frames, 0},
     {fire_frames, 24},
     {fire_frames, 48},
     {fire_frames, 72},
     {fire_game, 0},
     4,
     6},
    {{fire_list, 0},
     {fire_nodes, 0},
     {-1, 0},
     {{fire_nodes, 88}, {fire_nodes, 44}},
     {{fire_nodes, 0}, {fire_nodes, 88}},
     {{fire_nodes, 44}, {fire_nodes, 0}},
     {-327680, 327680, 1638400},
     2,
     4,
     8,
     {2097152, -196608, -524288},
     0,
     1,
     8,
     {-1, 0},
     {9, 4},
     {fire_seq, 0},
     {fire_seq, 0},
     {fire_seq, 0},
     {-50, -50, 10, 500},
     4u,
     {fire_frames, 0},
     {fire_frames, 24},
     {fire_frames, 48},
     {fire_frames, 72},
     {fire_game, 0},
     10,
     5},
    {{fire_list, 0},
     {fire_nodes, 0},
     {-1, 0},
     {{fire_nodes, 88}, {fire_nodes, 44}},
     {{fire_nodes, 0}, {fire_nodes, 88}},
     {{fire_nodes, 44}, {fire_nodes, 0}},
     {-327680, 327680, 1638400},
     0,
     4,
     8,
     {2097152, -196608, -524288},
     1,
     1,
     8,
     {-1, 0},
     {9, 4},
     {fire_seq, 0},
     {fire_seq, 0},
     {fire_seq, 0},
     {400, 500, 800, 1024},
     4u,
     {fire_frames, 0},
     {fire_frames, 24},
     {fire_frames, 48},
     {fire_frames, 72},
     {fire_game, 0},
     15,
     4},
};

enum FireCalled : uint8_t {
    fire_calls_holder,
    fire_calls_enter,
    fire_calls_leave,
    fire_calls_draw
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FireCall {
    FireCalled called{};
    uint8_t argument_count{};
    FireRef arguments[6]{};
    FireRef result{};
};

inline constexpr FireCall fire_calls[] = {
    {fire_calls_holder, 0, {}, {fire_lock, 0}},
    {fire_calls_enter, 1, {{fire_lock, 0}}, {fire_device, 0}},
    {fire_calls_holder, 0, {}, {fire_lock, 0}},
    {fire_calls_leave, 1, {{fire_lock, 0}}, {-1, 0}},
    {fire_calls_holder, 0, {}, {fire_lock, 0}},
    {fire_calls_enter, 1, {{fire_lock, 0}}, {fire_device, 0}},
    {fire_calls_draw,
     6,
     {{fire_frames, 72}, {-1, 23}, {-1, 4294967286}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {fire_calls_draw,
     6,
     {{fire_frames, 48}, {-1, 4294967282}, {-1, 19}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {fire_calls_holder, 0, {}, {fire_lock, 0}},
    {fire_calls_leave, 1, {{fire_lock, 0}}, {-1, 0}},
    {fire_calls_holder, 0, {}, {fire_lock, 0}},
    {fire_calls_enter, 1, {{fire_lock, 0}}, {fire_device, 0}},
    {fire_calls_draw,
     6,
     {{fire_frames, 48}, {-1, 4294967282}, {-1, 19}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {fire_calls_holder, 0, {}, {fire_lock, 0}},
    {fire_calls_leave, 1, {{fire_lock, 0}}, {-1, 0}},
    {fire_calls_holder, 0, {}, {fire_lock, 0}},
    {fire_calls_enter, 1, {{fire_lock, 0}}, {fire_device, 0}},
    {fire_calls_holder, 0, {}, {fire_lock, 0}},
    {fire_calls_leave, 1, {{fire_lock, 0}}, {-1, 0}},
};
// End of reference cases hthsvkjrkg.

// Reference cases, generated: set qpskgxppwr, 4 cases. Do not edit by hand.
enum HailBuffer : int8_t {
    hail_list,
    hail_nodes,
    hail_lock,
    hail_device,
    hail_game,
    hail_seq,
    hail_frames
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HailRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HailCase {
    HailRef emitter{};
    HailRef list_head{};
    HailRef list_begin{};
    HailRef nodes_links[2]{};
    HailRef nodes_red[2]{};
    HailRef nodes_blue[2]{};
    int32_t nodes_red_pos[3]{};
    uint16_t nodes_red_frame{};
    HailRef nodes_red_seq{};
    int32_t nodes_blue_pos[3]{};
    uint16_t nodes_blue_frame{};
    HailRef nodes_blue_seq{};
    HailRef device_ops{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    uint16_t seq_count{};
    HailRef seq_frame0{};
    HailRef seq_frame1{};
    HailRef seq_frame2{};
    HailRef seq_frame3{};
    HailRef world{};
    /// Index into hail_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HailCase hail_cases[] = {
    {{hail_list, 0},
     {hail_nodes, 0},
     {-1, 0},
     {{hail_nodes, 0}, {hail_nodes, 0}},
     {{hail_nodes, 0}, {hail_nodes, 112}},
     {{hail_nodes, 56}, {hail_nodes, 0}},
     {-327680, 327680, 1638400},
     2u,
     {hail_seq, 0},
     {2097152, -196608, -524288},
     3u,
     {hail_seq, 0},
     {-1, 0},
     {9, 4},
     {-50, -50, 500, 500},
     4u,
     {hail_frames, 0},
     {hail_frames, 24},
     {hail_frames, 48},
     {hail_frames, 72},
     {hail_game, 0},
     0,
     4},
    {{hail_list, 0},
     {hail_nodes, 0},
     {-1, 0},
     {{hail_nodes, 112}, {hail_nodes, 56}},
     {{hail_nodes, 0}, {hail_nodes, 112}},
     {{hail_nodes, 56}, {hail_nodes, 0}},
     {-327680, 327680, 1638400},
     2u,
     {hail_seq, 0},
     {2097152, -196608, -524288},
     3u,
     {hail_seq, 0},
     {-1, 0},
     {9, 4},
     {-50, -50, 500, 500},
     4u,
     {hail_frames, 0},
     {hail_frames, 24},
     {hail_frames, 48},
     {hail_frames, 72},
     {hail_game, 0},
     4,
     6},
    {{hail_list, 0},
     {hail_nodes, 0},
     {-1, 0},
     {{hail_nodes, 112}, {hail_nodes, 56}},
     {{hail_nodes, 0}, {hail_nodes, 112}},
     {{hail_nodes, 56}, {hail_nodes, 0}},
     {-327680, 327680, 1638400},
     2u,
     {hail_seq, 0},
     {2097152, -196608, -524288},
     3u,
     {hail_seq, 0},
     {-1, 0},
     {9, 4},
     {-50, -50, 10, 500},
     4u,
     {hail_frames, 0},
     {hail_frames, 24},
     {hail_frames, 48},
     {hail_frames, 72},
     {hail_game, 0},
     10,
     5},
    {{hail_list, 0},
     {hail_nodes, 0},
     {-1, 0},
     {{hail_nodes, 112}, {hail_nodes, 56}},
     {{hail_nodes, 0}, {hail_nodes, 112}},
     {{hail_nodes, 56}, {hail_nodes, 0}},
     {-327680, 327680, 1638400},
     2u,
     {hail_seq, 0},
     {2097152, -196608, -524288},
     3u,
     {hail_seq, 0},
     {-1, 0},
     {9, 4},
     {400, 500, 800, 1024},
     4u,
     {hail_frames, 0},
     {hail_frames, 24},
     {hail_frames, 48},
     {hail_frames, 72},
     {hail_game, 0},
     15,
     4},
};

enum HailCalled : uint8_t {
    hail_calls_holder,
    hail_calls_enter,
    hail_calls_leave,
    hail_calls_draw
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HailCall {
    HailCalled called{};
    uint8_t argument_count{};
    HailRef arguments[6]{};
    HailRef result{};
};

inline constexpr HailCall hail_calls[] = {
    {hail_calls_holder, 0, {}, {hail_lock, 0}},
    {hail_calls_enter, 1, {{hail_lock, 0}}, {hail_device, 0}},
    {hail_calls_holder, 0, {}, {hail_lock, 0}},
    {hail_calls_leave, 1, {{hail_lock, 0}}, {-1, 0}},
    {hail_calls_holder, 0, {}, {hail_lock, 0}},
    {hail_calls_enter, 1, {{hail_lock, 0}}, {hail_device, 0}},
    {hail_calls_draw,
     6,
     {{hail_frames, 72}, {-1, 23}, {-1, 4294967286}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hail_calls_draw,
     6,
     {{hail_frames, 48}, {-1, 4294967282}, {-1, 19}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hail_calls_holder, 0, {}, {hail_lock, 0}},
    {hail_calls_leave, 1, {{hail_lock, 0}}, {-1, 0}},
    {hail_calls_holder, 0, {}, {hail_lock, 0}},
    {hail_calls_enter, 1, {{hail_lock, 0}}, {hail_device, 0}},
    {hail_calls_draw,
     6,
     {{hail_frames, 48}, {-1, 4294967282}, {-1, 19}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hail_calls_holder, 0, {}, {hail_lock, 0}},
    {hail_calls_leave, 1, {{hail_lock, 0}}, {-1, 0}},
    {hail_calls_holder, 0, {}, {hail_lock, 0}},
    {hail_calls_enter, 1, {{hail_lock, 0}}, {hail_device, 0}},
    {hail_calls_holder, 0, {}, {hail_lock, 0}},
    {hail_calls_leave, 1, {{hail_lock, 0}}, {-1, 0}},
};
// End of reference cases qpskgxppwr.

// Reference cases, generated: set jhhngxyqyq, 4 cases. Do not edit by hand.
enum LargeBuffer : int8_t { large_a, large_model, large_emitter, large_head, large_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LargeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LargeCase {
    LargeRef point{};
    LargeRef owner{};
    int32_t a_xyz[3]{};
    LargeRef model_smoke{};
    LargeRef world{};
    LargeRef shared_smoke{};
    LargeRef free_node{};
    /// Index into large_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into large_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LargeCase large_cases[] = {
    {{large_a, 0},
     {large_model, 0},
     {-8, 49, 67},
     {-1, 0},
     {large_game, 0},
     {large_game, 80},
     {large_head, 0},
     0,
     22,
     0,
     2},
    {{large_a, 0},
     {large_model, 0},
     {-8, 1310720, 67},
     {large_emitter, 0},
     {large_game, 0},
     {large_game, 80},
     {large_head, 0},
     22,
     0,
     2,
     1},
    {{large_a, 0},
     {-1, 0},
     {-8, 49, 67},
     {-1, 0},
     {large_game, 0},
     {large_game, 80},
     {large_head, 0},
     22,
     0,
     3,
     1},
    {{large_a, 0},
     {large_model, 0},
     {-8, 1310720, 67},
     {-1, 0},
     {large_game, 0},
     {large_game, 80},
     {large_head, 0},
     22,
     0,
     4,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LargeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LargeChange large_changes[] = {
    {large_model, 381, 0x13},  {large_model, 383, 0x38},  {large_emitter, 0, 0x10},
    {large_emitter, 1, 0xef},  {large_emitter, 2, 0xd3},  {large_emitter, 3, 0x00},
    {large_emitter, 8, 0x00},  {large_emitter, 9, 0x14},  {large_emitter, 10, 0x00},
    {large_emitter, 11, 0x38}, {large_emitter, 12, 0x00}, {large_emitter, 13, 0x00},
    {large_emitter, 14, 0x00}, {large_emitter, 15, 0x00}, {large_emitter, 16, 0x0a},
    {large_emitter, 17, 0x00}, {large_emitter, 18, 0x00}, {large_emitter, 19, 0x00},
    {large_head, 1, 0x14},     {large_head, 3, 0x38},     {large_head, 5, 0x14},
    {large_head, 7, 0x38},
};

enum LargeCalled : uint8_t { large_calls_allocate, large_calls_spawn };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LargeCall {
    LargeCalled called{};
    uint8_t argument_count{};
    LargeRef arguments[6]{};
    LargeRef result{};
};

inline constexpr LargeCall large_calls[] = {
    {large_calls_allocate, 1, {{-1, 20}}, {large_emitter, 0}},
    {large_calls_spawn,
     6,
     {{large_emitter, 0}, {-1, 1}, {large_a, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {large_calls_spawn,
     6,
     {{large_emitter, 0}, {-1, 1}, {large_a, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {large_calls_spawn,
     6,
     {{large_game, 80}, {-1, 1}, {large_a, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {large_calls_allocate, 1, {{-1, 20}}, {-1, 0}},
    {large_calls_spawn, 6, {{-1, 0}, {-1, 1}, {large_a, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases jhhngxyqyq.

// Reference cases, generated: set zqtrywzzwm, 5 cases. Do not edit by hand.
enum PuffBuffer : int8_t {
    puff_steam,
    puff_surface,
    puff_sequence,
    puff_picture,
    puff_display,
    puff_dest,
    puff_source,
    puff_alpha
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PuffRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PuffCase {
    PuffRef particle{};
    PuffRef target{};
    int16_t view_x{};
    int16_t view_y{};
    PuffRef steam_sequence{};
    int32_t steam_xyz[3]{};
    int32_t steam_index{};
    int32_t surface_size[3]{};
    PuffRef surface_pixels{};
    int32_t surface_clip[4]{};
    int16_t picture_dims[4]{};
    PuffRef picture_data{};
    PuffRef display_alpha{};
    uint8_t source_pixel{};
    uint8_t alpha_blend{};
    /// Index into puff_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into puff_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PuffCase puff_cases[] = {
    {{puff_steam, 0},
     {puff_surface, 0},
     10,
     8,
     {puff_sequence, 0},
     {851967, -196485, 459352},
     2,
     {8, 8, 8},
     {puff_dest, 0},
     {0, 0, 7, 7},
     {1, 1, 0, 0},
     {puff_source, 0},
     {puff_alpha, 0},
     1u,
     165u,
     0,
     1,
     0,
     2},
    {{puff_steam, 0},
     {puff_surface, 0},
     32767,
     32765,
     {puff_sequence, 0},
     {-2147418113, 327803, -2147483048},
     0,
     {8, 8, 8},
     {puff_dest, 0},
     {0, 0, 7, 7},
     {1, 1, 0, 0},
     {puff_source, 0},
     {puff_alpha, 0},
     1u,
     165u,
     1,
     1,
     2,
     2},
    {{puff_steam, 0},
     {puff_surface, 0},
     -32767,
     -16386,
     {puff_sequence, 0},
     {2147483647, -2147417989, 2147418712},
     4,
     {8, 8, 8},
     {puff_dest, 0},
     {0, 0, 7, 7},
     {1, 1, -6, -2},
     {puff_source, 0},
     {puff_alpha, 0},
     1u,
     165u,
     2,
     1,
     4,
     2},
    {{puff_steam, 0},
     {puff_surface, 0},
     80,
     61,
     {puff_sequence, 0},
     {-720897, 65659, -523688},
     1,
     {8, 8, 8},
     {puff_dest, 0},
     {0, 0, 7, 7},
     {1, 1, -94, -72},
     {puff_source, 0},
     {puff_alpha, 0},
     1u,
     165u,
     3,
     1,
     6,
     2},
    {{puff_steam, 0},
     {puff_surface, 0},
     9,
     6,
     {puff_sequence, 0},
     {851967, 196731, 393816},
     2,
     {8, 8, 8},
     {puff_dest, 0},
     {0, 0, 7, 7},
     {1, 1, 0, 0},
     {puff_source, 0},
     {puff_alpha, 0},
     1u,
     165u,
     4,
     0,
     8,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PuffChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PuffChange puff_changes[] = {
    {puff_dest, 10, 0xa5},
    {puff_dest, 9, 0xa5},
    {puff_dest, 28, 0xa5},
    {puff_dest, 26, 0xa5},
};

enum PuffCalled : uint8_t { puff_calls_frame, puff_calls_display };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PuffCall {
    PuffCalled called{};
    uint8_t argument_count{};
    PuffRef arguments[2]{};
    PuffRef result{};
};

inline constexpr PuffCall puff_calls[] = {
    {puff_calls_frame, 2, {{puff_sequence, 0}, {-1, 2}}, {puff_picture, 0}},
    {puff_calls_display, 0, {}, {puff_display, 0}},
    {puff_calls_frame, 2, {{puff_sequence, 0}, {-1, 0}}, {puff_picture, 0}},
    {puff_calls_display, 0, {}, {puff_display, 0}},
    {puff_calls_frame, 2, {{puff_sequence, 0}, {-1, 4}}, {puff_picture, 0}},
    {puff_calls_display, 0, {}, {puff_display, 0}},
    {puff_calls_frame, 2, {{puff_sequence, 0}, {-1, 1}}, {puff_picture, 0}},
    {puff_calls_display, 0, {}, {puff_display, 0}},
    {puff_calls_frame, 2, {{puff_sequence, 0}, {-1, 2}}, {puff_picture, 0}},
    {puff_calls_display, 0, {}, {puff_display, 0}},
};
// End of reference cases zqtrywzzwm.

// Reference cases, generated: set mzwsgzwmrh, 4 cases. Do not edit by hand.
enum SpriteBuffer : int8_t {
    sprite_list,
    sprite_nodes,
    sprite_lock,
    sprite_device,
    sprite_game,
    sprite_seq,
    sprite_frames
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpriteRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SpriteCase {
    SpriteRef emitter{};
    SpriteRef list_head{};
    SpriteRef list_begin{};
    SpriteRef nodes_links[2]{};
    SpriteRef nodes_red[2]{};
    SpriteRef nodes_blue[2]{};
    int32_t nodes_red_pos[3]{};
    uint16_t nodes_red_frame{};
    SpriteRef nodes_red_seq{};
    int32_t nodes_blue_pos[3]{};
    uint16_t nodes_blue_frame{};
    SpriteRef nodes_blue_seq{};
    SpriteRef device_ops{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    uint16_t seq_count{};
    SpriteRef seq_frame0{};
    SpriteRef seq_frame1{};
    SpriteRef seq_frame2{};
    SpriteRef seq_frame3{};
    SpriteRef world{};
    /// Index into sprite_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SpriteCase sprite_cases[] = {
    {{sprite_list, 0},
     {sprite_nodes, 0},
     {-1, 0},
     {{sprite_nodes, 0}, {sprite_nodes, 0}},
     {{sprite_nodes, 0}, {sprite_nodes, 72}},
     {{sprite_nodes, 36}, {sprite_nodes, 0}},
     {-327680, 327680, 1638400},
     2u,
     {sprite_seq, 0},
     {2097152, -196608, -524288},
     3u,
     {sprite_seq, 0},
     {-1, 0},
     {9, 4},
     {-50, -50, 500, 500},
     4u,
     {sprite_frames, 0},
     {sprite_frames, 24},
     {sprite_frames, 48},
     {sprite_frames, 72},
     {sprite_game, 0},
     0,
     4},
    {{sprite_list, 0},
     {sprite_nodes, 0},
     {-1, 0},
     {{sprite_nodes, 72}, {sprite_nodes, 36}},
     {{sprite_nodes, 0}, {sprite_nodes, 72}},
     {{sprite_nodes, 36}, {sprite_nodes, 0}},
     {-327680, 327680, 1638400},
     2u,
     {sprite_seq, 0},
     {2097152, -196608, -524288},
     3u,
     {sprite_seq, 0},
     {-1, 0},
     {9, 4},
     {-50, -50, 500, 500},
     4u,
     {sprite_frames, 0},
     {sprite_frames, 24},
     {sprite_frames, 48},
     {sprite_frames, 72},
     {sprite_game, 0},
     4,
     6},
    {{sprite_list, 0},
     {sprite_nodes, 0},
     {-1, 0},
     {{sprite_nodes, 72}, {sprite_nodes, 36}},
     {{sprite_nodes, 0}, {sprite_nodes, 72}},
     {{sprite_nodes, 36}, {sprite_nodes, 0}},
     {-327680, 327680, 1638400},
     2u,
     {sprite_seq, 0},
     {2097152, -196608, -524288},
     3u,
     {sprite_seq, 0},
     {-1, 0},
     {9, 4},
     {-50, -50, 10, 500},
     4u,
     {sprite_frames, 0},
     {sprite_frames, 24},
     {sprite_frames, 48},
     {sprite_frames, 72},
     {sprite_game, 0},
     10,
     5},
    {{sprite_list, 0},
     {sprite_nodes, 0},
     {-1, 0},
     {{sprite_nodes, 72}, {sprite_nodes, 36}},
     {{sprite_nodes, 0}, {sprite_nodes, 72}},
     {{sprite_nodes, 36}, {sprite_nodes, 0}},
     {-327680, 327680, 1638400},
     2u,
     {sprite_seq, 0},
     {2097152, -196608, -524288},
     3u,
     {sprite_seq, 0},
     {-1, 0},
     {9, 4},
     {400, 500, 800, 1024},
     4u,
     {sprite_frames, 0},
     {sprite_frames, 24},
     {sprite_frames, 48},
     {sprite_frames, 72},
     {sprite_game, 0},
     15,
     4},
};

enum SpriteCalled : uint8_t {
    sprite_calls_holder,
    sprite_calls_enter,
    sprite_calls_leave,
    sprite_calls_draw
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SpriteCall {
    SpriteCalled called{};
    uint8_t argument_count{};
    SpriteRef arguments[6]{};
    SpriteRef result{};
};

inline constexpr SpriteCall sprite_calls[] = {
    {sprite_calls_holder, 0, {}, {sprite_lock, 0}},
    {sprite_calls_enter, 1, {{sprite_lock, 0}}, {sprite_device, 0}},
    {sprite_calls_holder, 0, {}, {sprite_lock, 0}},
    {sprite_calls_leave, 1, {{sprite_lock, 0}}, {-1, 0}},
    {sprite_calls_holder, 0, {}, {sprite_lock, 0}},
    {sprite_calls_enter, 1, {{sprite_lock, 0}}, {sprite_device, 0}},
    {sprite_calls_draw,
     6,
     {{sprite_frames, 72}, {-1, 23}, {-1, 4294967286}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {sprite_calls_draw,
     6,
     {{sprite_frames, 48}, {-1, 4294967282}, {-1, 19}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {sprite_calls_holder, 0, {}, {sprite_lock, 0}},
    {sprite_calls_leave, 1, {{sprite_lock, 0}}, {-1, 0}},
    {sprite_calls_holder, 0, {}, {sprite_lock, 0}},
    {sprite_calls_enter, 1, {{sprite_lock, 0}}, {sprite_device, 0}},
    {sprite_calls_draw,
     6,
     {{sprite_frames, 48}, {-1, 4294967282}, {-1, 19}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {sprite_calls_holder, 0, {}, {sprite_lock, 0}},
    {sprite_calls_leave, 1, {{sprite_lock, 0}}, {-1, 0}},
    {sprite_calls_holder, 0, {}, {sprite_lock, 0}},
    {sprite_calls_enter, 1, {{sprite_lock, 0}}, {sprite_device, 0}},
    {sprite_calls_holder, 0, {}, {sprite_lock, 0}},
    {sprite_calls_leave, 1, {{sprite_lock, 0}}, {-1, 0}},
};
// End of reference cases mzwsgzwmrh.

// Reference cases, generated: set ztghqzqzts, 4 cases. Do not edit by hand.
enum VapourBuffer : int8_t { vapour_a, vapour_model, vapour_emitter, vapour_head, vapour_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VapourRef {
    int8_t buffer{};
    int64_t offset{};
};

struct VapourCase {
    VapourRef point{};
    VapourRef owner{};
    int32_t a_xyz[3]{};
    VapourRef model_smoke{};
    VapourRef world{};
    VapourRef shared_smoke{};
    VapourRef free_node{};
    /// Index into vapour_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into vapour_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr VapourCase vapour_cases[] = {
    {{vapour_a, 0},
     {vapour_model, 0},
     {-8, 49, 67},
     {-1, 0},
     {vapour_game, 0},
     {vapour_game, 80},
     {vapour_head, 0},
     0,
     22,
     0,
     2},
    {{vapour_a, 0},
     {vapour_model, 0},
     {-8, 1310720, 67},
     {vapour_emitter, 0},
     {vapour_game, 0},
     {vapour_game, 80},
     {vapour_head, 0},
     22,
     0,
     2,
     1},
    {{vapour_a, 0},
     {-1, 0},
     {-8, 49, 67},
     {-1, 0},
     {vapour_game, 0},
     {vapour_game, 80},
     {vapour_head, 0},
     22,
     0,
     3,
     1},
    {{vapour_a, 0},
     {vapour_model, 0},
     {-8, 1310720, 67},
     {-1, 0},
     {vapour_game, 0},
     {vapour_game, 80},
     {vapour_head, 0},
     22,
     0,
     4,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct VapourChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr VapourChange vapour_changes[] = {
    {vapour_model, 381, 0x13},  {vapour_model, 383, 0x38},  {vapour_emitter, 0, 0x10},
    {vapour_emitter, 1, 0xef},  {vapour_emitter, 2, 0xd3},  {vapour_emitter, 3, 0x00},
    {vapour_emitter, 8, 0x00},  {vapour_emitter, 9, 0x14},  {vapour_emitter, 10, 0x00},
    {vapour_emitter, 11, 0x38}, {vapour_emitter, 12, 0x00}, {vapour_emitter, 13, 0x00},
    {vapour_emitter, 14, 0x00}, {vapour_emitter, 15, 0x00}, {vapour_emitter, 16, 0x0a},
    {vapour_emitter, 17, 0x00}, {vapour_emitter, 18, 0x00}, {vapour_emitter, 19, 0x00},
    {vapour_head, 1, 0x14},     {vapour_head, 3, 0x38},     {vapour_head, 5, 0x14},
    {vapour_head, 7, 0x38},
};

enum VapourCalled : uint8_t { vapour_calls_allocate, vapour_calls_spawn };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct VapourCall {
    VapourCalled called{};
    uint8_t argument_count{};
    VapourRef arguments[6]{};
    VapourRef result{};
};

inline constexpr VapourCall vapour_calls[] = {
    {vapour_calls_allocate, 1, {{-1, 20}}, {vapour_emitter, 0}},
    {vapour_calls_spawn,
     6,
     {{vapour_emitter, 0}, {-1, 1}, {vapour_a, 0}, {-1, 0}, {-1, 0}, {-1, 1}},
     {-1, 0}},
    {vapour_calls_spawn,
     6,
     {{vapour_emitter, 0}, {-1, 1}, {vapour_a, 0}, {-1, 0}, {-1, 0}, {-1, 1}},
     {-1, 0}},
    {vapour_calls_spawn,
     6,
     {{vapour_game, 80}, {-1, 1}, {vapour_a, 0}, {-1, 0}, {-1, 0}, {-1, 1}},
     {-1, 0}},
    {vapour_calls_allocate, 1, {{-1, 20}}, {-1, 0}},
    {vapour_calls_spawn, 6, {{-1, 0}, {-1, 1}, {vapour_a, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases ztghqzqzts.

// Reference cases, generated: set khxwxwskrt, 3 cases. Do not edit by hand.
enum WakeBuffer : int8_t { wake_a, wake_b, wake_model, wake_emitter, wake_head, wake_batch };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WakeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WakeCase {
    WakeRef start{};
    WakeRef end{};
    int32_t life{};
    WakeRef owner{};
    int32_t a_xyz[3]{};
    int32_t b_xyz[3]{};
    WakeRef model_wake{};
    /// Index into wake_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wake_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WakeCase wake_cases[] = {
    {{wake_a, 0},
     {wake_b, 0},
     8,
     {wake_model, 0},
     {-8, 49, 67},
     {-8, 1310720, 67},
     {-1, 0},
     0,
     35,
     0,
     5},
    {{wake_a, 0},
     {wake_b, 0},
     16,
     {wake_model, 0},
     {-8, 49, 67},
     {-8, 1310720, 67},
     {wake_emitter, 0},
     35,
     0,
     5,
     1},
    {{wake_a, 0},
     {wake_b, 0},
     8,
     {wake_model, 0},
     {-8, 49, 67},
     {-8, 1310720, 67},
     {-1, 0},
     35,
     0,
     6,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WakeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WakeChange wake_changes[] = {
    {wake_model, 377, 0x14},  {wake_model, 379, 0x38},  {wake_emitter, 0, 0x10},
    {wake_emitter, 1, 0x88},  {wake_emitter, 2, 0x93},  {wake_emitter, 3, 0x00},
    {wake_emitter, 8, 0x00},  {wake_emitter, 9, 0x15},  {wake_emitter, 10, 0x00},
    {wake_emitter, 11, 0x38}, {wake_emitter, 12, 0x00}, {wake_emitter, 13, 0x00},
    {wake_emitter, 14, 0x00}, {wake_emitter, 15, 0x00}, {wake_emitter, 16, 0x64},
    {wake_emitter, 17, 0x00}, {wake_emitter, 18, 0x00}, {wake_emitter, 19, 0x00},
    {wake_emitter, 20, 0x38}, {wake_emitter, 24, 0x00}, {wake_emitter, 25, 0x16},
    {wake_emitter, 26, 0x00}, {wake_emitter, 27, 0x38}, {wake_emitter, 28, 0x00},
    {wake_emitter, 29, 0x16}, {wake_emitter, 30, 0x00}, {wake_emitter, 31, 0x38},
    {wake_emitter, 32, 0x80}, {wake_emitter, 33, 0x22}, {wake_emitter, 34, 0x00},
    {wake_emitter, 35, 0x38}, {wake_head, 1, 0x15},     {wake_head, 3, 0x38},
    {wake_head, 5, 0x15},     {wake_head, 7, 0x38},
};

enum WakeCalled : uint8_t {
    wake_calls_allocate,
    wake_calls_node,
    wake_calls_release,
    wake_calls_spawn
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WakeCall {
    WakeCalled called{};
    uint8_t argument_count{};
    WakeRef arguments[5]{};
    WakeRef result{};
};

inline constexpr WakeCall wake_calls[] = {
    {wake_calls_allocate, 1, {{-1, 36}}, {wake_emitter, 0}},
    {wake_calls_node, 2, {{wake_emitter, 4}, {-1, 60}}, {wake_head, 0}},
    {wake_calls_allocate, 1, {{-1, 3200}}, {wake_batch, 0}},
    {wake_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {wake_calls_spawn, 5, {{wake_emitter, 0}, {-1, 1}, {wake_a, 0}, {wake_b, 0}, {-1, 8}}, {-1, 0}},
    {wake_calls_spawn,
     5,
     {{wake_emitter, 0}, {-1, 1}, {wake_a, 0}, {wake_b, 0}, {-1, 16}},
     {-1, 0}},
    {wake_calls_allocate, 1, {{-1, 36}}, {-1, 0}},
    {wake_calls_spawn, 5, {{-1, 0}, {-1, 1}, {wake_a, 0}, {wake_b, 0}, {-1, 8}}, {-1, 0}},
};
// End of reference cases khxwxwskrt.

/// Applies the changed bytes to a copy of the initial record, including all untouched fields.
template <class Record, class Case, class Changes>
Record after(Record initial, const Case& c, const Changes& changes, int buffer, size_t base = 0) {
    auto bytes = std::as_writable_bytes(std::span(&initial, 1));
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        if (change.buffer != buffer)
            continue;
        const size_t i = change.offset - base;
        OA_CHECK(i < bytes.size());
        if (i < bytes.size())
            bytes[i] = static_cast<std::byte>(change.value);
    }
    return initial;
}

template <class Record>
void fill_record(Record& value) {
    auto bytes = std::as_writable_bytes(std::span(&value, 1));
    std::fill(bytes.begin(), bytes.end(), std::byte{0xa5});
}

template <class Record>
void check_record(const Record& actual, const Record& expected) {
    OA_CHECK(std::memcmp(&actual, &expected, sizeof actual) == 0);
}

KingdomsPoint point(const int32_t* values) {
    return {values[0], values[1], values[2]};
}

void check_lightning() {
    for (const auto& c : bolt_cases) {
        std::array<picture::PicturePoint, 9> points{};
        for (size_t i = 0; i < points.size(); ++i)
            points[i] = {c.points_xy[2 * i], c.points_xy[2 * i + 1]};
        auto seed = c.stream_seed;
        const auto expected = after(points, c, bolt_changes, bolt_points);
        const auto final_seed = after(seed, c, bolt_changes, bolt_stream, 20);
        render_subdivide_lightning(points, c.low, c.high, c.amplitude, seed);
        check_record(points, expected);
        OA_CHECK(seed == final_seed);
        for (const auto& call : std::span(bolt_calls).subspan(c.first_call, c.call_count))
            OA_CHECK(call.result.buffer == bolt_stream);
    }
}

void check_bubbles() {
    for (const auto& c : bubbles_cases) {
        auto a = point(c.a_xyz);
        auto b = point(c.b_xyz);
        render_submerged_bubbles(a, b, c.life, c.layer);
        check_record(a, point(c.a_xyz));
        check_record(b, point(c.b_xyz));
    }
}

struct Spawn {
    uint32_t calls{};
    oa_ref32 emitter{};
    uint32_t count{};
    const KingdomsPoint* start{};
    const KingdomsPoint* end{};
    int32_t ticks{};
    bool dark{};
    bool steam{};
};

void check_wakes() {
    for (const auto& c : wake_cases) {
        const auto calls = std::span(wake_calls).subspan(c.first_call, c.call_count);
        const auto& spawn = calls.back();
        KingdomsModelObject model{};
        // References into the case buffers. The operations token belongs to the owner.
        constexpr oa_ref32 emitter = 0x38001400;
        model.wake_emitter = c.model_wake.buffer == wake_emitter ? emitter : 0;
        WakeStorage storage{};
        storage.owner = 0x38001200;
        storage.buffer = 0x38001600;
        auto& slot = storage.slot;
        slot.reference = calls.front().result.buffer == wake_emitter ? emitter : 0;
        slot.head = 0x38001500;
        fill_record(slot.emitter);
        const auto expected = after(slot.emitter, c, wake_changes, wake_emitter);
        slot.operations =
            after(WakeEmitter{}, wake_cases[0], wake_changes, wake_emitter).list.calls;
        const auto links = after(slot.sentinel, c, wake_changes, wake_head);
        const auto owner = after(model, c, wake_changes, wake_model);
        if (calls.front().called == wake_calls_allocate) {
            OA_CHECK(calls.front().arguments[0].offset == sizeof(WakeEmitter));
            if (slot.reference) {
                OA_CHECK(calls[1].called == wake_calls_node);
                OA_CHECK(calls[1].arguments[1].offset == sizeof(sim::map::SprayNode));
                OA_CHECK(calls[2].arguments[0].offset == sizeof(storage.vertices));
                OA_CHECK(
                    calls[3].called == wake_calls_release && calls[3].arguments[0].offset == 0
                );
            }
        }
        const auto a = point(c.a_xyz);
        const auto b = point(c.b_xyz);
        Spawn got{};
        ParticleSpawnHooks hooks{&got};
        hooks.wake = [](void* p,
                        oa_ref32 ref,
                        uint32_t count,
                        const KingdomsPoint& from,
                        const KingdomsPoint& to,
                        int32_t life) {
            auto& result = *static_cast<Spawn*>(p);
            result = {result.calls + 1, ref, count, &from, &to, life};
        };
        render_make_fx_list(a, b, c.life, model, storage, hooks);
        check_record(model, owner);
        check_record(slot.emitter, expected);
        check_record(slot.sentinel, links);
        OA_CHECK(got.calls == 1);
        OA_CHECK(spawn.called == wake_calls_spawn);
        OA_CHECK(got.emitter == (spawn.arguments[0].buffer == wake_emitter ? emitter : 0));
        OA_CHECK(got.count == spawn.arguments[1].offset);
        OA_CHECK(got.start == &a && spawn.arguments[2].buffer == c.start.buffer);
        OA_CHECK(got.end == &b && spawn.arguments[3].buffer == c.end.buffer);
        OA_CHECK(got.ticks == spawn.arguments[4].offset);
    }
}

// clang-format off
// Reference cases, generated: set wmjtqhqgth, 4 cases. Do not edit by hand.
enum BurnBuffer : int8_t { burn_pos, burn_model, burn_chain, burn_nodes };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BurnRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BurnCase {
    const char* name{};
    BurnRef point{};
    int32_t variant{};
    BurnRef owner{};
    BurnRef model_fire{};
    BurnRef chain_head{};
    uint32_t chain_live{};
    uint32_t chain_cap{};
    BurnRef nodes_next0{};
    BurnRef nodes_prev0{};
    BurnRef nodes_next1{};
    BurnRef nodes_prev1{};
    BurnRef nodes_next2{};
    BurnRef nodes_prev2{};
    BurnRef nodes_next3{};
    BurnRef nodes_prev3{};
    BurnRef free_head{};
    /// Index into burn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into burn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BurnCase burn_cases[] = {
    {"small", {burn_pos, 0}, 0, {burn_model, 0}, {-1, 0}, {burn_nodes, 0}, 9u, 16u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {burn_nodes, 72}, {-1, 0}, {burn_nodes, 108}, 0, 12, 0, 2},
    {"medium", {burn_pos, 0}, 1, {burn_model, 0}, {-1, 0}, {burn_nodes, 0}, 9u, 16u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {burn_nodes, 72}, {-1, 0}, {burn_nodes, 108}, 12, 12, 2, 2},
    {"large", {burn_pos, 0}, 2, {burn_model, 0}, {-1, 0}, {burn_nodes, 0}, 9u, 16u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {burn_nodes, 72}, {-1, 0}, {burn_nodes, 108}, 24, 12, 4, 2},
    {"attached", {burn_pos, 0}, 0, {burn_model, 0}, {burn_chain, 0}, {burn_nodes, 0}, 9u, 16u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {burn_nodes, 72}, {-1, 0}, {burn_nodes, 108}, 36, 0, 6, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BurnChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BurnChange burn_changes[] = {
    {burn_model, 389, 0x13},
    {burn_model, 391, 0x38},
    {burn_chain, 0, 0x10},
    {burn_chain, 1, 0xf1},
    {burn_chain, 2, 0x83},
    {burn_chain, 8, 0x6c},
    {burn_chain, 12, 0x00},
    {burn_chain, 16, 0x28},
    {burn_nodes, 108, 0x6c},
    {burn_nodes, 112, 0x6c},
    {burn_nodes, 113, 0x14},
    {burn_nodes, 115, 0x38},
    {burn_model, 389, 0x13},
    {burn_model, 391, 0x38},
    {burn_chain, 0, 0x10},
    {burn_chain, 1, 0xf1},
    {burn_chain, 2, 0x83},
    {burn_chain, 8, 0x6c},
    {burn_chain, 12, 0x00},
    {burn_chain, 16, 0x28},
    {burn_nodes, 108, 0x6c},
    {burn_nodes, 112, 0x6c},
    {burn_nodes, 113, 0x14},
    {burn_nodes, 115, 0x38},
    {burn_model, 389, 0x13},
    {burn_model, 391, 0x38},
    {burn_chain, 0, 0x10},
    {burn_chain, 1, 0xf1},
    {burn_chain, 2, 0x83},
    {burn_chain, 8, 0x6c},
    {burn_chain, 12, 0x00},
    {burn_chain, 16, 0x28},
    {burn_nodes, 108, 0x6c},
    {burn_nodes, 112, 0x6c},
    {burn_nodes, 113, 0x14},
    {burn_nodes, 115, 0x38},
};
enum BurnCalled : uint8_t { burn_calls_allocate, burn_calls_spawn };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BurnCall {
    BurnCalled called{};
    uint8_t argument_count{};
    BurnRef arguments[4]{};
    BurnRef result{};
};
inline constexpr BurnCall burn_calls[] = {
    {burn_calls_allocate, 1, {{-1, 20}}, {burn_chain, 0}},
    {burn_calls_spawn, 4, {{burn_chain, 0}, {-1, 1}, {burn_pos, 0}, {-1, 0}}, {-1, 0}},
    {burn_calls_allocate, 1, {{-1, 20}}, {burn_chain, 0}},
    {burn_calls_spawn, 4, {{burn_chain, 0}, {-1, 1}, {burn_pos, 0}, {-1, 1}}, {-1, 0}},
    {burn_calls_allocate, 1, {{-1, 20}}, {burn_chain, 0}},
    {burn_calls_spawn, 4, {{burn_chain, 0}, {-1, 1}, {burn_pos, 0}, {-1, 2}}, {-1, 0}},
    {burn_calls_spawn, 4, {{burn_chain, 0}, {-1, 1}, {burn_pos, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases wmjtqhqgth.

// Reference cases, generated: set grhkgmxhqx, 5 cases. Do not edit by hand.
enum QuenchBuffer : int8_t { quench_chain, quench_nodes };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct QuenchRef {
    int8_t buffer{};
    int64_t offset{};
};
struct QuenchCase {
    const char* name{};
    QuenchRef self{};
    int32_t flags{};
    QuenchRef chain_head{};
    uint32_t chain_live{};
    uint32_t chain_cap{};
    QuenchRef nodes_next0{};
    QuenchRef nodes_prev0{};
    QuenchRef nodes_next1{};
    QuenchRef nodes_prev1{};
    QuenchRef nodes_next2{};
    QuenchRef nodes_prev2{};
    QuenchRef nodes_next3{};
    QuenchRef nodes_prev3{};
    QuenchRef free_head{};
    QuenchRef result{};
    /// Index into quench_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into quench_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr QuenchCase quench_cases[] = {
    {"release0", {quench_chain, 0}, 0, {quench_nodes, 0}, 0u, 40u, {quench_nodes, 0}, {quench_nodes, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {quench_nodes, 108}, {quench_chain, 0}, 0, 6, 0, 0},
    {"release1", {quench_chain, 0}, 1, {quench_nodes, 0}, 1u, 40u, {quench_nodes, 36}, {quench_nodes, 36}, {quench_nodes, 0}, {quench_nodes, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {quench_nodes, 108}, {quench_chain, 0}, 6, 8, 0, 1},
    {"release2", {quench_chain, 0}, 2, {quench_nodes, 0}, 1u, 40u, {quench_nodes, 36}, {quench_nodes, 36}, {quench_nodes, 0}, {quench_nodes, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {quench_nodes, 108}, {quench_chain, 0}, 14, 8, 1, 0},
    {"release3", {quench_chain, 0}, 3, {quench_nodes, 0}, 2u, 40u, {quench_nodes, 36}, {quench_nodes, 72}, {quench_nodes, 72}, {quench_nodes, 0}, {quench_nodes, 0}, {quench_nodes, 36}, {-1, 0}, {-1, 0}, {quench_nodes, 108}, {quench_chain, 0}, 22, 11, 1, 1},
    {"release4", {quench_chain, 0}, 4, {quench_nodes, 0}, 2u, 40u, {quench_nodes, 36}, {quench_nodes, 72}, {quench_nodes, 72}, {quench_nodes, 0}, {quench_nodes, 0}, {quench_nodes, 36}, {-1, 0}, {-1, 0}, {quench_nodes, 108}, {quench_chain, 0}, 33, 11, 2, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct QuenchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr QuenchChange quench_changes[] = {
    {quench_chain, 0, 0x10},
    {quench_chain, 1, 0x54},
    {quench_chain, 2, 0xea},
    {quench_chain, 9, 0x00},
    {quench_chain, 11, 0x00},
    {quench_nodes, 0, 0x6c},
    {quench_chain, 0, 0x10},
    {quench_chain, 1, 0x54},
    {quench_chain, 2, 0xea},
    {quench_chain, 9, 0x00},
    {quench_chain, 11, 0x00},
    {quench_chain, 12, 0x00},
    {quench_nodes, 4, 0x00},
    {quench_nodes, 36, 0x6c},
    {quench_chain, 0, 0x10},
    {quench_chain, 1, 0x54},
    {quench_chain, 2, 0xea},
    {quench_chain, 9, 0x00},
    {quench_chain, 11, 0x00},
    {quench_chain, 12, 0x00},
    {quench_nodes, 4, 0x00},
    {quench_nodes, 36, 0x6c},
    {quench_chain, 0, 0x10},
    {quench_chain, 1, 0x54},
    {quench_chain, 2, 0xea},
    {quench_chain, 9, 0x00},
    {quench_chain, 11, 0x00},
    {quench_chain, 12, 0x00},
    {quench_nodes, 0, 0x48},
    {quench_nodes, 4, 0x00},
    {quench_nodes, 36, 0x6c},
    {quench_nodes, 72, 0x24},
    {quench_nodes, 76, 0x00},
    {quench_chain, 0, 0x10},
    {quench_chain, 1, 0x54},
    {quench_chain, 2, 0xea},
    {quench_chain, 9, 0x00},
    {quench_chain, 11, 0x00},
    {quench_chain, 12, 0x00},
    {quench_nodes, 0, 0x48},
    {quench_nodes, 4, 0x00},
    {quench_nodes, 36, 0x6c},
    {quench_nodes, 72, 0x24},
    {quench_nodes, 76, 0x00},
};
enum QuenchCalled : uint8_t { quench_calls_drop };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct QuenchCall {
    QuenchCalled called{};
    uint8_t argument_count{};
    QuenchRef arguments[1]{};
    QuenchRef result{};
};
inline constexpr QuenchCall quench_calls[] = {
    {quench_calls_drop, 1, {{quench_chain, 0}}, {-1, 0}},
    {quench_calls_drop, 1, {{quench_chain, 0}}, {-1, 0}},
};
// End of reference cases grhkgmxhqx.

// Reference cases, generated: set vkvsqmpnwk, 7 cases. Do not edit by hand.
enum ScorchBuffer : int8_t { scorch_chain, scorch_nodes };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScorchRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ScorchCase {
    const char* name{};
    ScorchRef self{};
    ScorchRef chain_head{};
    uint32_t chain_live{};
    uint32_t chain_cap{};
    ScorchRef nodes_next0{};
    ScorchRef nodes_prev0{};
    ScorchRef nodes_next1{};
    ScorchRef nodes_prev1{};
    ScorchRef nodes_next2{};
    ScorchRef nodes_prev2{};
    ScorchRef nodes_next3{};
    ScorchRef nodes_prev3{};
    ScorchRef free_head{};
    uint8_t result{};
    /// Index into scorch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into scorch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ScorchCase scorch_cases[] = {
    {"advance0", {scorch_chain, 0}, {scorch_nodes, 0}, 0u, 40u, {scorch_nodes, 0}, {scorch_nodes, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {scorch_nodes, 108}, 0u, 0, 0, 0, 0},
    {"advance1", {scorch_chain, 0}, {scorch_nodes, 0}, 1u, 40u, {scorch_nodes, 36}, {scorch_nodes, 36}, {scorch_nodes, 0}, {scorch_nodes, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {scorch_nodes, 108}, 0u, 0, 4, 0, 1},
    {"advance2", {scorch_chain, 0}, {scorch_nodes, 0}, 1u, 40u, {scorch_nodes, 36}, {scorch_nodes, 36}, {scorch_nodes, 0}, {scorch_nodes, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {scorch_nodes, 108}, 1u, 4, 0, 1, 1},
    {"advance3", {scorch_chain, 0}, {scorch_nodes, 0}, 2u, 40u, {scorch_nodes, 36}, {scorch_nodes, 72}, {scorch_nodes, 72}, {scorch_nodes, 0}, {scorch_nodes, 0}, {scorch_nodes, 36}, {-1, 0}, {-1, 0}, {scorch_nodes, 108}, 1u, 4, 4, 2, 2},
    {"advance4", {scorch_chain, 0}, {scorch_nodes, 0}, 2u, 40u, {scorch_nodes, 36}, {scorch_nodes, 72}, {scorch_nodes, 72}, {scorch_nodes, 0}, {scorch_nodes, 0}, {scorch_nodes, 36}, {-1, 0}, {-1, 0}, {scorch_nodes, 108}, 1u, 8, 4, 4, 2},
    {"advance5", {scorch_chain, 0}, {scorch_nodes, 0}, 2u, 40u, {scorch_nodes, 36}, {scorch_nodes, 72}, {scorch_nodes, 72}, {scorch_nodes, 0}, {scorch_nodes, 0}, {scorch_nodes, 36}, {-1, 0}, {-1, 0}, {scorch_nodes, 108}, 0u, 12, 6, 6, 2},
    {"advance6", {scorch_chain, 0}, {scorch_nodes, 0}, 2u, 40u, {scorch_nodes, 36}, {scorch_nodes, 72}, {scorch_nodes, 72}, {scorch_nodes, 0}, {scorch_nodes, 0}, {scorch_nodes, 36}, {-1, 0}, {-1, 0}, {scorch_nodes, 108}, 1u, 18, 0, 8, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScorchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ScorchChange scorch_changes[] = {
    {scorch_chain, 12, 0x00},
    {scorch_nodes, 0, 0x00},
    {scorch_nodes, 4, 0x00},
    {scorch_nodes, 36, 0x6c},
    {scorch_chain, 12, 0x01},
    {scorch_nodes, 0, 0x48},
    {scorch_nodes, 36, 0x6c},
    {scorch_nodes, 76, 0x00},
    {scorch_chain, 12, 0x01},
    {scorch_nodes, 4, 0x24},
    {scorch_nodes, 36, 0x00},
    {scorch_nodes, 72, 0x6c},
    {scorch_chain, 12, 0x00},
    {scorch_nodes, 0, 0x00},
    {scorch_nodes, 4, 0x00},
    {scorch_nodes, 36, 0x6c},
    {scorch_nodes, 72, 0x24},
    {scorch_nodes, 76, 0x00},
};
enum ScorchCalled : uint8_t { scorch_calls_step };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScorchCall {
    ScorchCalled called{};
    uint8_t argument_count{};
    ScorchRef arguments[1]{};
    ScorchRef result{};
};
inline constexpr ScorchCall scorch_calls[] = {
    {scorch_calls_step, 1, {{scorch_nodes, 44}}, {-1, 0}},
    {scorch_calls_step, 1, {{scorch_nodes, 44}}, {-1, 1}},
    {scorch_calls_step, 1, {{scorch_nodes, 44}}, {-1, 0}},
    {scorch_calls_step, 1, {{scorch_nodes, 80}}, {-1, 1}},
    {scorch_calls_step, 1, {{scorch_nodes, 44}}, {-1, 1}},
    {scorch_calls_step, 1, {{scorch_nodes, 80}}, {-1, 0}},
    {scorch_calls_step, 1, {{scorch_nodes, 44}}, {-1, 0}},
    {scorch_calls_step, 1, {{scorch_nodes, 80}}, {-1, 0}},
    {scorch_calls_step, 1, {{scorch_nodes, 44}}, {-1, 1}},
    {scorch_calls_step, 1, {{scorch_nodes, 80}}, {-1, 1}},
};
// End of reference cases vkvsqmpnwk.

// clang-format on

/// Compare each link in the recorded address space after the list walk.
struct Fires {
    using Node = ParticleNode<DamageFlame>;
    std::array<Node, 4> nodes{};
    ParticleChain chain{};
    ParticleStore<DamageFlame> store{nodes};
    static constexpr oa_ref32 base = 0x38001100;

    static oa_ref32 address(oa_ref32 link) {
        return link ? static_cast<oa_ref32>(base + (link - 1) * sizeof(Node)) : 0;
    }

    template <class Case, class Changes>
    void run(const Case& c, const Changes& changes) {
        const auto index = [](auto ref) -> oa_ref32 {
            return ref.buffer < 0 ? 0 : static_cast<oa_ref32>(1 + ref.offset / sizeof(Node));
        };
        store.free_head = index(c.free_head);
        chain.sentinel = index(c.chain_head);
        chain.count = c.chain_live;
        chain.cap = c.chain_cap;
        const auto refs = std::array{
            c.nodes_next0,
            c.nodes_prev0,
            c.nodes_next1,
            c.nodes_prev1,
            c.nodes_next2,
            c.nodes_prev2,
            c.nodes_next3,
            c.nodes_prev3
        };
        for (size_t i = 0; i < nodes.size(); ++i) {
            nodes[i].next = index(refs[2 * i]);
            nodes[i].previous = index(refs[2 * i + 1]);
        }
        const auto recorded = [&] {
            auto copy = nodes;
            for (auto& node : copy) {
                node.next = address(node.next);
                node.previous = address(node.previous);
                node.particle = {};
            }
            return copy;
        };
        auto initial = chain;
        initial.sentinel = address(chain.sentinel);
        const auto final_list = after(initial, c, changes, 0);
        const auto links = after(recorded(), c, changes, 1);
        if constexpr (std::is_same_v<Case, ScorchCase>) {
            std::array<oa::formats::gaf::Sequence, 1> sequences{};
            sequences[0].frames.resize(1);
            sequences[0].frames[0].duration = 3;
            for (const auto& call : std::span(scorch_calls).subspan(c.first_call, c.call_count)) {
                OA_CHECK(call.arguments[0].buffer == scorch_nodes);
                const auto slot = static_cast<size_t>(call.arguments[0].offset) / sizeof(Node);
                auto& flame = nodes.at(slot).particle;
                render_init_spray_particle(flame, {}, 1, sequences);
                flame.life = call.result.offset ? 2 : 1;
            }
            OA_CHECK(render_step_damage_flames(chain, store, sequences) == (c.result != 0));
            for (const auto& call : std::span(scorch_calls).subspan(c.first_call, c.call_count)) {
                const auto slot = static_cast<size_t>(call.arguments[0].offset) / sizeof(Node);
                OA_CHECK(nodes.at(slot).particle.life == call.result.offset);
            }
        } else {
            const bool release = render_release_damage_flames(
                chain, store, static_cast<uint8_t>(c.flags), final_list.calls
            );
            OA_CHECK(release == (c.call_count != 0));
            if (c.call_count)
                OA_CHECK(quench_calls[c.first_call].arguments[0].buffer == c.result.buffer);
            OA_CHECK(store.free_head == index(c.chain_head));
        }
        chain.sentinel = address(chain.sentinel);
        check_record(chain, final_list);
        check_record(recorded(), links);
    }
};

void check_damage_flames() {
    for (const auto& c : burn_cases) {
        constexpr oa_ref32 emitter = 0x38001300;
        constexpr oa_ref32 nodes = 0x38001400;
        const auto calls = std::span(burn_calls).subspan(c.first_call, c.call_count);
        const auto& spawn = calls.back();
        KingdomsModelObject model{};
        model.damage_flame_emitter = c.model_fire.buffer == burn_chain ? emitter : 0;
        EmitterSlot<ParticleChain> slot{};
        slot.reference = emitter;
        slot.head = nodes + static_cast<uint32_t>(c.free_head.offset);
        slot.operations = after(ParticleChain{}, burn_cases[0], burn_changes, burn_chain).calls;
        slot.emitter = {0, 0, nodes, c.chain_live, c.chain_cap};
        slot.sentinel.next = nodes + static_cast<uint32_t>(c.nodes_next3.offset);
        const auto owner = after(model, c, burn_changes, burn_model);
        const auto expected = after(slot.emitter, c, burn_changes, burn_chain);
        const auto links = after(
            slot.sentinel, c, burn_changes, burn_nodes, static_cast<size_t>(c.free_head.offset)
        );
        if (calls.size() > 1)
            OA_CHECK(calls.front().arguments[0].offset == sizeof(ParticleChain));
        KingdomsPoint origin{};
        Spawn got{};
        ParticleSpawnHooks hooks{&got};
        hooks.damage =
            [](void* p, oa_ref32 ref, uint32_t count, const KingdomsPoint& from, int32_t variant) {
                auto& result = *static_cast<Spawn*>(p);
                result = {result.calls + 1, ref, count, &from, nullptr, variant};
            };
        render_emit_damage_flame(origin, c.variant, model, slot, hooks);
        check_record(model, owner);
        check_record(slot.emitter, expected);
        check_record(slot.sentinel, links);
        OA_CHECK(
            got.calls == 1 && got.emitter == emitter && spawn.arguments[0].buffer == burn_chain
        );
        OA_CHECK(got.count == spawn.arguments[1].offset);
        OA_CHECK(got.start == &origin && spawn.arguments[2].buffer == c.point.buffer);
        OA_CHECK(got.ticks == spawn.arguments[3].offset);
    }
    for (const auto& c : scorch_cases)
        Fires{}.run(c, scorch_changes);
    for (const auto& c : quench_cases)
        Fires{}.run(c, quench_changes);
}

template <class Cases, class Calls, class Changes, class Emit>
void check_smoke(const Cases& cases, const Calls& all_calls, const Changes& changes, Emit emit) {
    // All three puff sets use the same five buffers.
    constexpr oa_ref32 emitter = 0x38001300;
    for (const auto& c : cases) {
        const auto calls = std::span(all_calls).subspan(c.first_call, c.call_count);
        const auto& spawn = calls.back();
        KingdomsModelObject model{};
        model.smoke_emitter = c.model_smoke.buffer == large_emitter ? emitter : 0;
        SmokeStorage storage{};
        auto& slot = storage.slot;
        slot.reference = calls.front().result.buffer == large_emitter ? emitter : 0;
        slot.head = 0x38001400;
        slot.operations = after(ParticleChain{}, cases[0], changes, large_emitter).calls;
        storage.shared = static_cast<oa_ref32>(c.shared_smoke.offset);
        fill_record(slot.emitter);
        const auto expected = after(slot.emitter, c, changes, large_emitter);
        const auto links = after(slot.sentinel, c, changes, large_head);
        const auto owner = after(model, c, changes, large_model);
        if (calls.size() > 1)
            OA_CHECK(calls.front().arguments[0].offset == sizeof(ParticleChain));
        const auto a = point(c.a_xyz);
        Spawn got{};
        ParticleSpawnHooks hooks{&got};
        hooks.smoke = [](void* p,
                         oa_ref32 ref,
                         uint32_t count,
                         const KingdomsPoint& from,
                         int32_t hold,
                         bool dark,
                         bool steam) {
            auto& result = *static_cast<Spawn*>(p);
            result = {result.calls + 1, ref, count, &from, nullptr, hold, dark, steam};
        };
        emit(a, c.owner.buffer == large_model ? &model : nullptr, storage, hooks);
        check_record(model, owner);
        check_record(slot.emitter, expected);
        check_record(slot.sentinel, links);
        const auto object = spawn.arguments[0];
        OA_CHECK(got.calls == 1);
        OA_CHECK(got.emitter == (object.buffer == large_emitter ? emitter : object.offset));
        OA_CHECK(got.count == spawn.arguments[1].offset);
        OA_CHECK(got.start == &a && spawn.arguments[2].buffer == c.point.buffer);
        OA_CHECK(got.ticks == spawn.arguments[3].offset);
        OA_CHECK(static_cast<int64_t>(got.dark) == spawn.arguments[4].offset);
        OA_CHECK(static_cast<int64_t>(got.steam) == spawn.arguments[5].offset);
    }
}

struct DrawEvent {
    int kind{};
    std::vector<int64_t> arguments{};
};

namespace gaf = oa::formats::gaf;
namespace view = oa::kingdoms::present::view;

struct Draw {
    std::vector<DrawEvent> events{};
    const ParticleVertex* vertices{};
    /// Where the hooks were told each point of a batch is, and how many
    /// events there were when they were told the first.
    std::vector<CellPoint> places{};
    size_t placed_after{};
    int depth{};
    gaf::Sequence sequence{};
    std::array<int64_t, 4> offsets{};

    ParticleDrawHooks hooks() {
        ParticleDrawHooks h{this};
        h.holder = [](void* p) -> oa_ref32 {
            auto& d = *static_cast<Draw*>(p);
            d.events.push_back({sprite_calls_holder, {}});
            return sprite_lock;
        };
        h.enter = [](void* p, oa_ref32 lock) -> oa_ref32 {
            auto& d = *static_cast<Draw*>(p);
            ++d.depth;
            d.events.push_back({sprite_calls_enter, {lock}});
            return sprite_device;
        };
        h.leave = [](void* p, oa_ref32 lock) {
            auto& d = *static_cast<Draw*>(p);
            --d.depth;
            d.events.push_back({sprite_calls_leave, {lock}});
        };
        h.mode = [](void* p, oa_ref32 device, uint32_t state, uint32_t value) {
            auto& d = *static_cast<Draw*>(p);
            OA_CHECK(d.depth == 1);
            d.events.push_back({batch_calls_mode, {device, state, value}});
        };
        h.submit = [](void* p,
                      oa_ref32 device,
                      uint32_t primitive,
                      std::span<const ParticleVertex> vertices) {
            auto& d = *static_cast<Draw*>(p);
            OA_CHECK(d.depth == 1);
            OA_CHECK(d.vertices == vertices.data());
            d.events.push_back(
                {batch_calls_submit,
                 {device, primitive, batch_vertices, static_cast<int64_t>(vertices.size())}}
            );
        };
        return h;
    }

    view::SpriteHooks sprites() {
        return {
            this,
            [](void* p, oa_ref32 slot) -> const gaf::Sequence& {
                auto& d = *static_cast<Draw*>(p);
                OA_CHECK(d.depth == 1);
                OA_CHECK(slot == sprite_seq);
                return d.sequence;
            },
            [](void* p,
               const gaf::Frame* frame,
               int32_t x,
               int32_t y,
               uint8_t blend,
               int32_t mode,
               uint32_t alpha) {
                auto& d = *static_cast<Draw*>(p);
                OA_CHECK(d.depth == 1);
                OA_CHECK(frame != nullptr);
                if (!frame)
                    return;
                const size_t index = static_cast<size_t>(frame - d.sequence.frames.data());
                d.events.push_back(
                    {sprite_calls_draw,
                     {d.offsets.at(index),
                      static_cast<uint32_t>(x),
                      static_cast<uint32_t>(y),
                      blend,
                      mode,
                      alpha}}
                );
            }
        };
    }

    template <class Call>
    void check(std::span<const Call> expected) const {
        OA_CHECK(depth == 0);
        OA_CHECK(events.size() == expected.size());
        for (size_t i = 0; i < std::min(expected.size(), events.size()); ++i) {
            const auto& got = events[i];
            const auto& want = expected[i];
            const int kind = want.called;
            OA_CHECK(got.kind == kind);
            OA_CHECK(got.arguments.size() == want.argument_count);
            if (got.arguments.size() == want.argument_count) {
                for (size_t j = 0; j < got.arguments.size(); ++j) {
                    const auto arg = want.arguments[j];
                    const auto value = arg.buffer < 0 || (kind == sprite_calls_draw &&
                                                          !std::is_same_v<Call, BatchCall>)
                                           ? arg.offset
                                           : arg.buffer;
                    OA_CHECK(got.arguments[j] == value);
                }
            }
        }
    }
};

template <class Node>
oa_ref32 node_link(int64_t offset, oa_ref32 first) {
    if constexpr (std::is_same_v<Node, ParticleNode<HailParticle>>)
        return first + static_cast<oa_ref32>(offset);
    else
        return first + static_cast<oa_ref32>(offset) / static_cast<uint32_t>(sizeof(Node));
}

template <class Node, class Case>
auto make_nodes(const Case& c, oa_ref32 first) {
    std::array<Node, 3> nodes{};
    const auto links = [first](const auto& pair) {
        return Node{node_link<Node>(pair[0].offset, first), node_link<Node>(pair[1].offset, first)};
    };
    nodes[0] = links(c.nodes_links);
    nodes[1] = links(c.nodes_red);
    nodes[2] = links(c.nodes_blue);
    return nodes;
}

oa::Rect32 camera(KingdomsGame& game, const auto& c) {
    game.view_x = c.game_view[0];
    game.view_y = c.game_view[1];
    return {c.game_clip[0], c.game_clip[1], c.game_clip[2], c.game_clip[3]};
}

template <class Particle, class Cases, class Calls, class Render>
void check_sprites(const Cases& cases, const Calls& calls, Render render) {
    for (const auto& c : cases) {
        using Node = ParticleNode<Particle>;
        constexpr oa_ref32 first = std::is_same_v<Particle, HailParticle> ? 0x1000 : 1;
        auto nodes = make_nodes<Node>(c, first);
        auto& red = nodes[1].particle;
        auto& blue = nodes[2].particle;
        KingdomsGame game{};
        if constexpr (std::is_same_v<Particle, FlameParticle>) {
            game.fx_flame = static_cast<oa_ref32>(c.game_flame.buffer);
            game.fx_blue_fire = static_cast<oa_ref32>(c.game_blue.buffer);
            game.fx_diesel_flame = static_cast<oa_ref32>(c.game_diesel.buffer);
            red = {
                point(c.nodes_red_pos),
                {},
                c.nodes_red_remaining,
                c.nodes_red_total,
                c.nodes_red_kind
            };
            blue = {
                point(c.nodes_blue_pos),
                {},
                c.nodes_blue_remaining,
                c.nodes_blue_total,
                c.nodes_blue_kind
            };
        } else if constexpr (std::is_same_v<Particle, CircleParticle>) {
            red.position = point(c.nodes_red_pos);
            red.sequence = static_cast<oa_ref32>(c.nodes_red_seq.buffer);
            red.life = c.nodes_red_remaining;
            red.total = c.nodes_red_total;
            blue.position = point(c.nodes_blue_pos);
            blue.sequence = static_cast<oa_ref32>(c.nodes_blue_seq.buffer);
            blue.life = c.nodes_blue_remaining;
            blue.total = c.nodes_blue_total;
        } else {
            const auto cursor = [](auto& particle) -> auto& {
                if constexpr (std::is_same_v<Particle, DamageFlame>)
                    return particle.cursor;
                else
                    return particle.animation;
            };
            red.position = point(c.nodes_red_pos);
            cursor(red).frame = c.nodes_red_frame;
            cursor(red).sequence = static_cast<oa_ref32>(c.nodes_red_seq.buffer);
            blue.position = point(c.nodes_blue_pos);
            cursor(blue).frame = c.nodes_blue_frame;
            cursor(blue).sequence = static_cast<oa_ref32>(c.nodes_blue_seq.buffer);
        }
        ParticleChain emitter{};
        emitter.sentinel = node_link<Node>(c.list_head.offset, first);
        Draw draw{};
        draw.sequence.frames.resize(c.seq_count);
        draw.offsets = {
            c.seq_frame0.offset, c.seq_frame1.offset, c.seq_frame2.offset, c.seq_frame3.offset
        };
        const ParticleView projection{game, camera(game, c), draw.sprites()};
        if constexpr (std::is_same_v<Particle, HailParticle>)
            render(emitter, ParticleRange<HailParticle>{first, nodes}, projection, draw.hooks());
        else
            render(emitter, nodes, projection, draw.hooks());
        draw.check(std::span(calls).subspan(c.first_call, c.call_count));
    }
}

void check_batch() {
    for (const auto& c : batch_cases) {
        auto nodes = make_nodes<sim::map::SprayNode>(c, 0);
        nodes[1].drop.x = c.nodes_red_pos[0];
        nodes[1].drop.y = c.nodes_red_pos[1];
        nodes[1].drop.z = c.nodes_red_pos[2];
        nodes[2].drop.x = c.nodes_blue_pos[0];
        nodes[2].drop.y = c.nodes_blue_pos[1];
        nodes[2].drop.z = c.nodes_blue_pos[2];
        std::memcpy(
            static_cast<void*>(&nodes[1].drop), c.nodes_red_point, sizeof(c.nodes_red_point)
        );
        std::memcpy(
            static_cast<void*>(&nodes[2].drop), c.nodes_blue_point, sizeof(c.nodes_blue_point)
        );
        const auto projected = after(nodes, c, batch_changes, batch_nodes);
        WakeStorage storage{};
        storage.slot.emitter.list.sentinel = node_link<sim::map::SprayNode>(c.list_head.offset, 0);
        storage.slot.sentinel = {nodes[0].next, nodes[0].prev};
        storage.slot.emitter.begin = static_cast<oa_ref32>(c.list_begin.buffer);
        fill_record(storage.vertices);
        const auto expected = after(storage.vertices, c, batch_changes, batch_vertices);
        Draw draw{};
        draw.vertices = storage.vertices.data();
        KingdomsGame game{};
        const ParticleView projection{game, camera(game, c), {}};
        auto hooks = draw.hooks();
        hooks.places = {&draw, [](void* p, const CellPoint& place) {
                            auto& d = *static_cast<Draw*>(p);
                            if (d.places.empty())
                                d.placed_after = d.events.size();
                            d.places.push_back(place);
                        }};
        render_submit_point_batch(storage, nodes, projection, hooks);
        const auto calls = std::span(batch_calls).subspan(c.first_call, c.call_count);
        draw.check(calls);
        check_record(storage.vertices, expected);
        check_record(nodes, projected);
        // A place for each point the program submitted, told before the
        // batch is drawn: the place of the drop the program projected to that
        // vertex, in the order of the list.
        int64_t submitted = 0;
        for (const auto& call : calls)
            if (call.called == batch_calls_submit)
                submitted = call.arguments[3].offset;
        OA_CHECK(static_cast<int64_t>(draw.places.size()) == submitted);
        if (submitted)
            OA_CHECK(draw.placed_after == 2 && draw.events.at(2).kind == batch_calls_mode);
        size_t told = 0;
        const auto end = storage.slot.emitter.list.sentinel;
        for (auto i = storage.slot.sentinel.next; i != end; i = nodes[i].next) {
            const auto& drop = nodes[i].drop;
            if (told == draw.places.size())
                break;
            const auto& vertex = storage.vertices[told];
            if (vertex.x != static_cast<float>(drop.screen_x) ||
                vertex.y != static_cast<float>(drop.screen_y))
                continue;
            const auto& place = draw.places[told++];
            OA_CHECK(place.x == drop.x && place.y == drop.y && place.z == drop.z);
        }
        OA_CHECK(told == draw.places.size());
    }
}

struct SteamScene {
    picture::Picture frame{};
    std::array<uint8_t, 64> pixels{};
    std::array<uint8_t, 65536> blend{};
    uint8_t pixel{};
    oa_ref32 sequence{};
    int32_t index{};
    int lookups{};
};

void check_steam() {
    for (const auto& c : puff_cases) {
        SteamScene scene{};
        picture::PictureSurface target{};
        target.width = c.surface_size[0];
        target.height = c.surface_size[1];
        target.pitch = c.surface_size[2];
        target.clip = {c.surface_clip[0], c.surface_clip[1], c.surface_clip[2], c.surface_clip[3]};
        target.pixels = static_cast<oa_ref32>(c.surface_pixels.buffer);
        scene.frame.width = static_cast<uint16_t>(c.picture_dims[0]);
        scene.frame.height = static_cast<uint16_t>(c.picture_dims[1]);
        scene.frame.origin_x = c.picture_dims[2];
        scene.frame.origin_y = c.picture_dims[3];
        scene.frame.data = static_cast<oa_ref32>(c.picture_data.buffer);
        scene.pixel = c.source_pixel;
        scene.blend[256] = c.alpha_blend;
        picture::CursorDisplay display{};
        display.alpha = static_cast<oa_ref32>(c.display_alpha.buffer);
        picture::PictureAccess access{&scene};
        access.resolve = [](void* p, oa_ref32 ref) -> uint8_t* {
            auto& s = *static_cast<SteamScene*>(p);
            OA_CHECK(s.lookups == 1);
            switch (ref) {
            case puff_dest:
                return s.pixels.data();
            case puff_alpha:
                return s.blend.data();
            case puff_source:
                return &s.pixel;
            default:
                OA_CHECK(false);
                return nullptr;
            }
        };
        SteamHooks hooks{&scene};
        hooks.frame = [](void* p, oa_ref32 sequence, int32_t index) -> const picture::Picture* {
            auto& s = *static_cast<SteamScene*>(p);
            s.sequence = sequence;
            s.index = index;
            ++s.lookups;
            return &s.frame;
        };
        SteamPuff puff{};
        puff.position = point(c.steam_xyz);
        puff.sequence = static_cast<oa_ref32>(c.steam_sequence.buffer);
        puff.frame = c.steam_index;
        const auto expected = after(scene.pixels, c, puff_changes, puff_dest);
        render_blit_particle_frame(puff, target, c.view_x, c.view_y, access, display, hooks);
        const auto calls = std::span(puff_calls).subspan(c.first_call, c.call_count);
        OA_CHECK(scene.lookups == 1);
        OA_CHECK(scene.sequence == static_cast<oa_ref32>(calls[0].arguments[0].buffer));
        OA_CHECK(scene.index == calls[0].arguments[1].offset);
        OA_CHECK(calls[1].called == puff_calls_display);
        check_record(scene.pixels, expected);
    }
}

// clang-format off
// Reference cases, generated: set rpgypjnkzv, 22 cases. Do not edit by hand.
enum PieceFxBuffer : int8_t { piece_fx_script, piece_fx_model, piece_fx_unit, piece_fx_points, piece_fx_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PieceFxRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PieceFxCase {
    const char* name{};
    PieceFxRef machine{};
    uint32_t index{};
    int32_t code{};
    PieceFxRef script_object{};
    PieceFxRef model_actor{};
    int32_t model_origin[3]{};
    PieceFxRef model_ends{};
    int32_t unit_position[3]{};
    int32_t points_positions[6]{};
    uint8_t game_viewer{};
    uint32_t game_purple{};
    uint32_t game_pillar{};
    uint8_t game_sea{};
    PieceFxRef world{};
    /// Index into piece_fx_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PieceFxCase piece_fx_cases[] = {
    {"piece0", {piece_fx_script, 0}, 1u, 0, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {-770, -145, 125}, {47, -289, 342, -72, 388, -521}, 0u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 0, 3},
    {"piece1", {piece_fx_script, 0}, 1u, 1, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {2147483640, -145, -2147483639}, {47, -289, 342, -72, 388, -521}, 1u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 3, 3},
    {"piece2", {piece_fx_script, 0}, 1u, 2, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {-770, -145, -2147483639}, {47, -289, 342, -72, 388, -521}, 2u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 6, 3},
    {"piece3", {piece_fx_script, 0}, 1u, 3, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {2147483640, -145, 125}, {47, -289, 342, -72, 388, -521}, 3u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 9, 3},
    {"piece4", {piece_fx_script, 0}, 1u, 4, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {-770, -145, -2147483639}, {47, -289, 342, -72, 388, -521}, 4u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 12, 3},
    {"piece5", {piece_fx_script, 0}, 1u, 5, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {2147483640, -145, -2147483639}, {47, -289, 342, -72, 388, -521}, 5u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 15, 3},
    {"piece6", {piece_fx_script, 0}, 1u, 6, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {-770, -145, 125}, {47, -289, 342, -72, 388, -521}, 6u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 18, 2},
    {"piece7", {piece_fx_script, 0}, 1u, 256, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {2147483640, -145, -2147483639}, {47, -289, 342, -72, 388, -521}, 7u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 20, 2},
    {"piece8", {piece_fx_script, 0}, 1u, 257, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {-770, -145, -2147483639}, {47, -289, 342, -72, 388, -521}, 0u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 22, 3},
    {"piece9", {piece_fx_script, 0}, 1u, 258, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {2147483640, -145, 125}, {47, -289, 342, -72, 388, -521}, 1u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 25, 3},
    {"piece10", {piece_fx_script, 0}, 1u, 259, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {-770, -145, -2147483639}, {47, -289, 342, -72, 388, -521}, 2u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 28, 3},
    {"piece11", {piece_fx_script, 0}, 1u, 260, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {2147483640, -145, -2147483639}, {47, -289, 342, -72, 388, -521}, 3u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 31, 3},
    {"piece12", {piece_fx_script, 0}, 1u, 261, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {-770, -145, 125}, {47, -289, 342, -72, 388, -521}, 4u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 34, 3},
    {"piece13", {piece_fx_script, 0}, 1u, 262, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {2147483640, -145, -2147483639}, {47, -289, 342, -72, 388, -521}, 5u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 37, 3},
    {"piece14", {piece_fx_script, 0}, 1u, 263, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {-770, -145, -2147483639}, {47, -289, 342, -72, 388, -521}, 6u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 40, 3},
    {"piece15", {piece_fx_script, 0}, 1u, 264, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {2147483640, -145, 125}, {47, -289, 342, -72, 388, -521}, 7u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 43, 3},
    {"piece16", {piece_fx_script, 0}, 1u, 265, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {-770, -145, -2147483639}, {47, -289, 342, -72, 388, -521}, 0u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 46, 3},
    {"piece17", {piece_fx_script, 0}, 1u, 266, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {2147483640, -145, -2147483639}, {47, -289, 342, -72, 388, -521}, 1u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 49, 2},
    {"piece18", {piece_fx_script, 0}, 1u, -1, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {-770, -145, 125}, {47, -289, 342, -72, 388, -521}, 2u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 51, 2},
    {"piece19", {piece_fx_script, 0}, 1u, 0, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {2147483640, -145, -2147483639}, {47, -289, 342, -72, 388, -521}, 3u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 53, 1},
    {"piece20", {piece_fx_script, 0}, 1u, 257, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {-770, -145, -2147483639}, {47, -289, 342, -72, 388, -521}, 4u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 54, 1},
    {"piece21", {piece_fx_script, 0}, 1u, 263, {piece_fx_model, 0}, {piece_fx_unit, 0}, {21, 32, 43}, {piece_fx_points, 0}, {2147483640, -145, 125}, {47, -289, 342, -72, 388, -521}, 5u, 34567u, 76543u, 218u, {piece_fx_game, 0}, 55, 1},
};
enum PieceFxCalled : uint8_t { piece_fx_calls_visible, piece_fx_calls_rotate, piece_fx_calls_flame, piece_fx_calls_wake, piece_fx_calls_smoke, piece_fx_calls_dark, piece_fx_calls_bubbles, piece_fx_calls_damage, piece_fx_calls_picture, piece_fx_calls_steam };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PieceFxCall {
    PieceFxCalled called{};
    uint8_t argument_count{};
    PieceFxRef arguments[5]{};
    PieceFxRef result{};
};
inline constexpr PieceFxCall piece_fx_calls[] = {
    {piece_fx_calls_visible, 2, {{piece_fx_game, 9220}, {piece_fx_unit, 0}}, {-1, 1}},
    {piece_fx_calls_rotate, 1, {{piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_flame, 5, {{-2, 0}, {-2, 0}, {-1, 1}, {-1, 6}, {-1, 7}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 9492}, {piece_fx_unit, 0}}, {-1, 1}},
    {piece_fx_calls_rotate, 1, {{piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_flame, 5, {{-2, 0}, {-2, 0}, {-1, 1}, {-1, 7}, {-1, 7}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 9764}, {piece_fx_unit, 0}}, {-1, 1}},
    {piece_fx_calls_rotate, 1, {{piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_wake, 4, {{-2, 0}, {-2, 0}, {-1, 16}, {piece_fx_model, 0}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 10036}, {piece_fx_unit, 0}}, {-1, 1}},
    {piece_fx_calls_rotate, 1, {{piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_wake, 4, {{-2, 0}, {-2, 0}, {-1, 8}, {piece_fx_model, 0}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 10308}, {piece_fx_unit, 0}}, {-1, 1}},
    {piece_fx_calls_rotate, 1, {{piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_wake, 4, {{-2, 0}, {-2, 0}, {-1, 16}, {piece_fx_model, 0}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 10580}, {piece_fx_unit, 0}}, {-1, 1}},
    {piece_fx_calls_rotate, 1, {{piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_wake, 4, {{-2, 0}, {-2, 0}, {-1, 8}, {piece_fx_model, 0}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 10852}, {piece_fx_unit, 0}}, {-1, 1}},
    {piece_fx_calls_rotate, 1, {{piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 11124}, {piece_fx_unit, 0}}, {-1, 1}},
    {piece_fx_calls_rotate, 1, {{piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 9220}, {piece_fx_unit, 0}}, {-1, 1}},
    {piece_fx_calls_rotate, 1, {{piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_smoke, 2, {{-2, 0}, {piece_fx_model, 0}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 9492}, {piece_fx_unit, 0}}, {-1, 1}},
    {piece_fx_calls_rotate, 1, {{piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_dark, 2, {{-2, 0}, {piece_fx_model, 0}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 9764}, {piece_fx_unit, 0}}, {-1, 1}},
    {piece_fx_calls_rotate, 1, {{piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_bubbles, 4, {{-2, 0}, {-2, 0}, {-1, 8}, {-1, 7}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 10036}, {piece_fx_unit, 0}}, {-1, 1}},
    {piece_fx_calls_rotate, 1, {{piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_damage, 3, {{-2, 0}, {-1, 0}, {piece_fx_model, 0}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 10308}, {piece_fx_unit, 0}}, {-1, 1}},
    {piece_fx_calls_rotate, 1, {{piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_damage, 3, {{-2, 0}, {-1, 1}, {piece_fx_model, 0}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 10580}, {piece_fx_unit, 0}}, {-1, 1}},
    {piece_fx_calls_rotate, 1, {{piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_damage, 3, {{-2, 0}, {-1, 2}, {piece_fx_model, 0}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 10852}, {piece_fx_unit, 0}}, {-1, 1}},
    {piece_fx_calls_rotate, 1, {{piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_picture, 2, {{-2, 0}, {-1, 34567}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 11124}, {piece_fx_unit, 0}}, {-1, 1}},
    {piece_fx_calls_rotate, 1, {{piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_picture, 2, {{-2, 0}, {-1, 76543}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 9220}, {piece_fx_unit, 0}}, {-1, 1}},
    {piece_fx_calls_rotate, 1, {{piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_steam, 2, {{-2, 0}, {piece_fx_model, 0}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 9492}, {piece_fx_unit, 0}}, {-1, 1}},
    {piece_fx_calls_rotate, 1, {{piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 9764}, {piece_fx_unit, 0}}, {-1, 1}},
    {piece_fx_calls_rotate, 1, {{piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 10036}, {piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 10308}, {piece_fx_unit, 0}}, {-1, 0}},
    {piece_fx_calls_visible, 2, {{piece_fx_game, 10580}, {piece_fx_unit, 0}}, {-1, 0}},
};
// End of reference cases rpgypjnkzv.
// clang-format on

// Point arguments in submission order.
constexpr KingdomsPoint piece_points[] = {
    {-723, -434, -217},
    {-842, 243, 646},
    {-2147483609, -434, 2147483315},
    {2147483568, 243, -2147483118},
    {-723, -434, 2147483315},
    {-842, 243, -2147483118},
    {-2147483609, -434, -217},
    {2147483568, 243, 646},
    {-842, 243, -2147483118},
    {-723, -434, 2147483315},
    {2147483568, 243, -2147483118},
    {-2147483609, -434, 2147483315},
    {-749, -113, 2147483614},
    {-2147483635, -113, 82},
    {-749, -113, 2147483614},
    {-749, 14286848, 2147483614},
    {-2147483635, -113, 2147483614},
    {-749, -113, 82},
    {-2147483635, -113, 2147483614},
    {-749, -113, 2147483614},
    {-2147483635, -113, 82},
    {-749, -113, 2147483614},
};

struct PieceTrace {
    const PieceFxCase& input;
    const KingdomsGame& game;
    const KingdomsUnit& unit;
    KingdomsModelObject& model;
    KingdomsModelPiece piece{};
    KingdomsPoint ends[2]{};
    uint32_t calls{};
    std::size_t next_point{};

    const PieceFxCall& call(PieceFxCalled kind) {
        OA_CHECK(calls < input.call_count);
        const auto& actual =
            piece_fx_calls[input.first_call + (calls < input.call_count ? calls : 0)];
        ++calls;
        OA_CHECK(actual.called == kind);
        return actual;
    }

    void check(const KingdomsPoint& point) {
        OA_CHECK(next_point < std::size(piece_points));
        if (next_point < std::size(piece_points))
            OA_CHECK(std::memcmp(&point, &piece_points[next_point], sizeof point) == 0);
        ++next_point;
    }

    void puff(PieceFxCalled kind, const KingdomsPoint& point, KingdomsModelObject& owner) {
        OA_CHECK(call(kind).arguments[1].buffer == piece_fx_model && &owner == &model);
        check(point);
    }
};

PieceTrace& piece_trace(void* context) {
    return *static_cast<PieceTrace*>(context);
}

void check_piece_effects() {
    auto world = std::make_unique<KingdomsGame>();
    KingdomsUnit unit{};
    KingdomsModelObject model{};
    std::size_t cursor = 0;
    for (const auto& input : piece_fx_cases) {
        world->periodic_seat = input.game_viewer;
        world->sea_level = input.game_sea;
        world->fx_purpledeath_b = input.game_purple;
        world->fx_pillar = input.game_pillar;
        unit.pos_x = input.unit_position[0];
        unit.pos_y = input.unit_position[1];
        unit.pos_z = input.unit_position[2];
        PieceTrace trace{input, *world, unit, model};
        trace.next_point = cursor;
        std::memcpy(static_cast<void*>(trace.ends), input.points_positions, sizeof trace.ends);
        PieceEffectHooks hooks{};
        hooks.context = &trace;
        hooks.visible = [](void* c, const KingdomsPlayer& seat, const KingdomsUnit& actor) {
            auto& test = piece_trace(c);
            const auto& call = test.call(piece_fx_calls_visible);
            const auto* base = reinterpret_cast<const uint8_t*>(&test.game);
            OA_CHECK(reinterpret_cast<const uint8_t*>(&seat) == base + call.arguments[0].offset);
            OA_CHECK(call.arguments[1].buffer == piece_fx_unit && &actor == &test.unit);
            return static_cast<int32_t>(call.result.offset);
        };
        hooks.transform =
            [](void* c, const KingdomsUnit& actor, uint32_t index) -> const KingdomsModelPiece& {
            auto& test = piece_trace(c);
            const auto& call = test.call(piece_fx_calls_rotate);
            OA_CHECK(call.arguments[0].buffer == piece_fx_unit && &actor == &test.unit);
            OA_CHECK(test.input.index == index);
            const auto& origin = test.input.model_origin;
            test.piece.centre = {origin[0], origin[1], origin[2]};
            test.piece.vertices = piece_fx_points;
            return test.piece;
        };
        hooks.vertices = [](void* c, oa_ref32 ref) -> const KingdomsPoint* {
            OA_CHECK(ref == piece_fx_points);
            return piece_trace(c).ends;
        };
        hooks.flame = [](void* c,
                         const KingdomsPoint& a,
                         const KingdomsPoint& b,
                         int32_t count,
                         int32_t travel,
                         int32_t layer) {
            auto& test = piece_trace(c);
            const auto& call = test.call(piece_fx_calls_flame);
            test.check(a);
            test.check(b);
            OA_CHECK(
                call.arguments[2].offset == count && call.arguments[3].offset == travel &&
                call.arguments[4].offset == layer
            );
        };
        hooks.wake = [](void* c,
                        const KingdomsPoint& a,
                        const KingdomsPoint& b,
                        int32_t life,
                        KingdomsModelObject& owner) {
            auto& test = piece_trace(c);
            const auto& call = test.call(piece_fx_calls_wake);
            test.check(a);
            test.check(b);
            OA_CHECK(
                call.arguments[2].offset == life && call.arguments[3].buffer == piece_fx_model &&
                &owner == &test.model
            );
        };
        hooks.bubbles = [](void* c,
                           const KingdomsPoint& a,
                           const KingdomsPoint& b,
                           int32_t life,
                           int32_t layer) {
            auto& test = piece_trace(c);
            const auto& call = test.call(piece_fx_calls_bubbles);
            test.check(a);
            test.check(b);
            OA_CHECK(call.arguments[2].offset == life && call.arguments[3].offset == layer);
        };
        hooks.smoke = [](void* c, const KingdomsPoint& p, KingdomsModelObject& owner) {
            piece_trace(c).puff(piece_fx_calls_smoke, p, owner);
        };
        hooks.dark = [](void* c, const KingdomsPoint& p, KingdomsModelObject& owner) {
            piece_trace(c).puff(piece_fx_calls_dark, p, owner);
        };
        hooks.steam = [](void* c, const KingdomsPoint& p, KingdomsModelObject& owner) {
            piece_trace(c).puff(piece_fx_calls_steam, p, owner);
        };
        hooks.damage =
            [](void* c, const KingdomsPoint& p, int32_t kind, KingdomsModelObject& owner) {
                auto& test = piece_trace(c);
                const auto& call = test.call(piece_fx_calls_damage);
                test.check(p);
                OA_CHECK(
                    call.arguments[1].offset == kind &&
                    call.arguments[2].buffer == piece_fx_model && &owner == &test.model
                );
            };
        hooks.picture = [](void* c, const KingdomsPoint& p, oa_ref32 ref) {
            auto& test = piece_trace(c);
            const auto& call = test.call(piece_fx_calls_picture);
            test.check(p);
            OA_CHECK(call.arguments[1].offset == ref);
        };
        render_emit_piece_fx(*world, unit, model, input.index, input.code, hooks);
        OA_CHECK(trace.calls == input.call_count);
        cursor = trace.next_point;
    }
    OA_CHECK(cursor == std::size(piece_points));
}

} // namespace

int main() {
    check_flame_launch();
    for (const auto& row : flame_reap_cases)
        check_flame_walk(row, flame_reap_changes);
    for (const auto& row : flame_release_cases)
        check_flame_walk(row, flame_release_changes);
    OA_CHECK(not_implemented_render_effects_07().empty());
    check_piece_effects();
    check_lightning();
    check_bubbles();
    check_damage_flames();
    check_wakes();
    check_smoke(large_cases, large_calls, large_changes, render_construct_particle_emitter);
    check_smoke(dark_cases, dark_calls, dark_changes, render_emit_dark_smoke);
    check_smoke(vapour_cases, vapour_calls, vapour_changes, render_emit_steam);
    check_sprites<DamageFlame>(sprite_cases, sprite_calls, render_draw_sprite_list);
    check_sprites<FlameParticle>(fire_cases, fire_calls, render_draw_flame_frames);
    check_sprites<HailParticle>(hail_cases, hail_calls, render_draw_list_frames);
    check_sprites<CircleParticle>(circle_cases, circle_calls, render_draw_sequence_frames);
    check_batch();
    check_steam();
    return oa::test::check_exit_status();
}
