// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mission dispatch, start numbers, seat lists and storage ownership.
#include "oa/kingdoms/sim/scenario.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <span>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

// The script also places multiplayer starts. Its sight operation has no
// definition yet and must never be reached by a unit creation event.
namespace oa::kingdoms::sim::visibility {
void refill_sight(
    KingdomsGame&,
    const KingdomsMatchSettings&,
    KingdomsUnit*,
    KingdomsUnit*,
    const SightBuffers&,
    SightQueue&,
    const SightHooks&
) {
    scenario::not_implemented("unexpected sight refill");
}
} // namespace oa::kingdoms::sim::visibility

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::scenario::mission_state;
namespace map_events = oa::kingdoms::sim::scenario::map_script;

// Reference cases, generated: set jxwqvqwmgv, 1 case. Do not edit by hand.
enum ClearSlotsBuffer : int8_t { clear_slots_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearSlotsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClearSlotsCase {
    ClearSlotsRef self{};
    ClearSlotsRef result{};
    /// Index into clear_slots_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClearSlotsCase clear_slots_cases[] = {
    {{clear_slots_table, 0}, {clear_slots_table, 0}, 0, 130},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearSlotsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClearSlotsChange clear_slots_changes[] = {
    {clear_slots_table, 0, 0x38},   {clear_slots_table, 4, 0x00},   {clear_slots_table, 5, 0x00},
    {clear_slots_table, 6, 0x00},   {clear_slots_table, 7, 0x00},   {clear_slots_table, 8, 0x00},
    {clear_slots_table, 9, 0x00},   {clear_slots_table, 10, 0x00},  {clear_slots_table, 11, 0x00},
    {clear_slots_table, 12, 0x00},  {clear_slots_table, 13, 0x00},  {clear_slots_table, 14, 0x00},
    {clear_slots_table, 15, 0x00},  {clear_slots_table, 16, 0x38},  {clear_slots_table, 20, 0x00},
    {clear_slots_table, 21, 0x00},  {clear_slots_table, 22, 0x00},  {clear_slots_table, 23, 0x00},
    {clear_slots_table, 24, 0x00},  {clear_slots_table, 25, 0x00},  {clear_slots_table, 26, 0x00},
    {clear_slots_table, 27, 0x00},  {clear_slots_table, 28, 0x00},  {clear_slots_table, 29, 0x00},
    {clear_slots_table, 30, 0x00},  {clear_slots_table, 31, 0x00},  {clear_slots_table, 32, 0x38},
    {clear_slots_table, 36, 0x00},  {clear_slots_table, 37, 0x00},  {clear_slots_table, 38, 0x00},
    {clear_slots_table, 39, 0x00},  {clear_slots_table, 40, 0x00},  {clear_slots_table, 41, 0x00},
    {clear_slots_table, 42, 0x00},  {clear_slots_table, 43, 0x00},  {clear_slots_table, 44, 0x00},
    {clear_slots_table, 45, 0x00},  {clear_slots_table, 46, 0x00},  {clear_slots_table, 47, 0x00},
    {clear_slots_table, 48, 0x38},  {clear_slots_table, 52, 0x00},  {clear_slots_table, 53, 0x00},
    {clear_slots_table, 54, 0x00},  {clear_slots_table, 55, 0x00},  {clear_slots_table, 56, 0x00},
    {clear_slots_table, 57, 0x00},  {clear_slots_table, 58, 0x00},  {clear_slots_table, 59, 0x00},
    {clear_slots_table, 60, 0x00},  {clear_slots_table, 61, 0x00},  {clear_slots_table, 62, 0x00},
    {clear_slots_table, 63, 0x00},  {clear_slots_table, 64, 0x38},  {clear_slots_table, 68, 0x00},
    {clear_slots_table, 69, 0x00},  {clear_slots_table, 70, 0x00},  {clear_slots_table, 71, 0x00},
    {clear_slots_table, 72, 0x00},  {clear_slots_table, 73, 0x00},  {clear_slots_table, 74, 0x00},
    {clear_slots_table, 75, 0x00},  {clear_slots_table, 76, 0x00},  {clear_slots_table, 77, 0x00},
    {clear_slots_table, 78, 0x00},  {clear_slots_table, 79, 0x00},  {clear_slots_table, 80, 0x38},
    {clear_slots_table, 84, 0x00},  {clear_slots_table, 85, 0x00},  {clear_slots_table, 86, 0x00},
    {clear_slots_table, 87, 0x00},  {clear_slots_table, 88, 0x00},  {clear_slots_table, 89, 0x00},
    {clear_slots_table, 90, 0x00},  {clear_slots_table, 91, 0x00},  {clear_slots_table, 92, 0x00},
    {clear_slots_table, 93, 0x00},  {clear_slots_table, 94, 0x00},  {clear_slots_table, 95, 0x00},
    {clear_slots_table, 96, 0x38},  {clear_slots_table, 100, 0x00}, {clear_slots_table, 101, 0x00},
    {clear_slots_table, 102, 0x00}, {clear_slots_table, 103, 0x00}, {clear_slots_table, 104, 0x00},
    {clear_slots_table, 105, 0x00}, {clear_slots_table, 106, 0x00}, {clear_slots_table, 107, 0x00},
    {clear_slots_table, 108, 0x00}, {clear_slots_table, 109, 0x00}, {clear_slots_table, 110, 0x00},
    {clear_slots_table, 111, 0x00}, {clear_slots_table, 112, 0x38}, {clear_slots_table, 116, 0x00},
    {clear_slots_table, 117, 0x00}, {clear_slots_table, 118, 0x00}, {clear_slots_table, 119, 0x00},
    {clear_slots_table, 120, 0x00}, {clear_slots_table, 121, 0x00}, {clear_slots_table, 122, 0x00},
    {clear_slots_table, 123, 0x00}, {clear_slots_table, 124, 0x00}, {clear_slots_table, 125, 0x00},
    {clear_slots_table, 126, 0x00}, {clear_slots_table, 127, 0x00}, {clear_slots_table, 128, 0x38},
    {clear_slots_table, 132, 0x00}, {clear_slots_table, 133, 0x00}, {clear_slots_table, 134, 0x00},
    {clear_slots_table, 135, 0x00}, {clear_slots_table, 136, 0x00}, {clear_slots_table, 137, 0x00},
    {clear_slots_table, 138, 0x00}, {clear_slots_table, 139, 0x00}, {clear_slots_table, 140, 0x00},
    {clear_slots_table, 141, 0x00}, {clear_slots_table, 142, 0x00}, {clear_slots_table, 143, 0x00},
    {clear_slots_table, 144, 0x38}, {clear_slots_table, 148, 0x00}, {clear_slots_table, 149, 0x00},
    {clear_slots_table, 150, 0x00}, {clear_slots_table, 151, 0x00}, {clear_slots_table, 152, 0x00},
    {clear_slots_table, 153, 0x00}, {clear_slots_table, 154, 0x00}, {clear_slots_table, 155, 0x00},
    {clear_slots_table, 156, 0x00}, {clear_slots_table, 157, 0x00}, {clear_slots_table, 158, 0x00},
    {clear_slots_table, 159, 0x00},
};
// End of reference cases jxwqvqwmgv.

// Reference cases, generated: set xzpgtwgymm, 2 cases. Do not edit by hand.
enum ClaimBuffer : int8_t { claim_game, claim_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClaimRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClaimCase {
    uint32_t game_seats{};
    ClaimRef world{};
    /// Index into claim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into claim_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ClaimCase claim_cases[] = {
    {77u, {claim_game, 0}, 0, 134, 0, 1},
    {77u, {claim_game, 0}, 134, 1, 1, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClaimChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClaimChange claim_changes[] = {
    {claim_game, 106076, 0x00}, {claim_game, 106077, 0xb0}, {claim_game, 106078, 0x01},
    {claim_game, 106079, 0x38}, {claim_table, 0, 0x38},     {claim_table, 4, 0x00},
    {claim_table, 5, 0x00},     {claim_table, 6, 0x00},     {claim_table, 7, 0x00},
    {claim_table, 8, 0x00},     {claim_table, 9, 0x00},     {claim_table, 10, 0x00},
    {claim_table, 11, 0x00},    {claim_table, 12, 0x00},    {claim_table, 13, 0x00},
    {claim_table, 14, 0x00},    {claim_table, 15, 0x00},    {claim_table, 16, 0x38},
    {claim_table, 20, 0x00},    {claim_table, 21, 0x00},    {claim_table, 22, 0x00},
    {claim_table, 23, 0x00},    {claim_table, 24, 0x00},    {claim_table, 25, 0x00},
    {claim_table, 26, 0x00},    {claim_table, 27, 0x00},    {claim_table, 28, 0x00},
    {claim_table, 29, 0x00},    {claim_table, 30, 0x00},    {claim_table, 31, 0x00},
    {claim_table, 32, 0x38},    {claim_table, 36, 0x00},    {claim_table, 37, 0x00},
    {claim_table, 38, 0x00},    {claim_table, 39, 0x00},    {claim_table, 40, 0x00},
    {claim_table, 41, 0x00},    {claim_table, 42, 0x00},    {claim_table, 43, 0x00},
    {claim_table, 44, 0x00},    {claim_table, 45, 0x00},    {claim_table, 46, 0x00},
    {claim_table, 47, 0x00},    {claim_table, 48, 0x38},    {claim_table, 52, 0x00},
    {claim_table, 53, 0x00},    {claim_table, 54, 0x00},    {claim_table, 55, 0x00},
    {claim_table, 56, 0x00},    {claim_table, 57, 0x00},    {claim_table, 58, 0x00},
    {claim_table, 59, 0x00},    {claim_table, 60, 0x00},    {claim_table, 61, 0x00},
    {claim_table, 62, 0x00},    {claim_table, 63, 0x00},    {claim_table, 64, 0x38},
    {claim_table, 68, 0x00},    {claim_table, 69, 0x00},    {claim_table, 70, 0x00},
    {claim_table, 71, 0x00},    {claim_table, 72, 0x00},    {claim_table, 73, 0x00},
    {claim_table, 74, 0x00},    {claim_table, 75, 0x00},    {claim_table, 76, 0x00},
    {claim_table, 77, 0x00},    {claim_table, 78, 0x00},    {claim_table, 79, 0x00},
    {claim_table, 80, 0x38},    {claim_table, 84, 0x00},    {claim_table, 85, 0x00},
    {claim_table, 86, 0x00},    {claim_table, 87, 0x00},    {claim_table, 88, 0x00},
    {claim_table, 89, 0x00},    {claim_table, 90, 0x00},    {claim_table, 91, 0x00},
    {claim_table, 92, 0x00},    {claim_table, 93, 0x00},    {claim_table, 94, 0x00},
    {claim_table, 95, 0x00},    {claim_table, 96, 0x38},    {claim_table, 100, 0x00},
    {claim_table, 101, 0x00},   {claim_table, 102, 0x00},   {claim_table, 103, 0x00},
    {claim_table, 104, 0x00},   {claim_table, 105, 0x00},   {claim_table, 106, 0x00},
    {claim_table, 107, 0x00},   {claim_table, 108, 0x00},   {claim_table, 109, 0x00},
    {claim_table, 110, 0x00},   {claim_table, 111, 0x00},   {claim_table, 112, 0x38},
    {claim_table, 116, 0x00},   {claim_table, 117, 0x00},   {claim_table, 118, 0x00},
    {claim_table, 119, 0x00},   {claim_table, 120, 0x00},   {claim_table, 121, 0x00},
    {claim_table, 122, 0x00},   {claim_table, 123, 0x00},   {claim_table, 124, 0x00},
    {claim_table, 125, 0x00},   {claim_table, 126, 0x00},   {claim_table, 127, 0x00},
    {claim_table, 128, 0x38},   {claim_table, 132, 0x00},   {claim_table, 133, 0x00},
    {claim_table, 134, 0x00},   {claim_table, 135, 0x00},   {claim_table, 136, 0x00},
    {claim_table, 137, 0x00},   {claim_table, 138, 0x00},   {claim_table, 139, 0x00},
    {claim_table, 140, 0x00},   {claim_table, 141, 0x00},   {claim_table, 142, 0x00},
    {claim_table, 143, 0x00},   {claim_table, 144, 0x38},   {claim_table, 148, 0x00},
    {claim_table, 149, 0x00},   {claim_table, 150, 0x00},   {claim_table, 151, 0x00},
    {claim_table, 152, 0x00},   {claim_table, 153, 0x00},   {claim_table, 154, 0x00},
    {claim_table, 155, 0x00},   {claim_table, 156, 0x00},   {claim_table, 157, 0x00},
    {claim_table, 158, 0x00},   {claim_table, 159, 0x00},   {claim_game, 106076, 0x00},
};

enum ClaimCalled : uint8_t { claim_calls_reserve };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ClaimCall {
    ClaimCalled called{};
    uint8_t argument_count{};
    ClaimRef arguments[1]{};
    ClaimRef result{};
};

inline constexpr ClaimCall claim_calls[] = {
    {claim_calls_reserve, 1, {{-1, 160}}, {claim_table, 0}},
    {claim_calls_reserve, 1, {{-1, 160}}, {-1, 0}},
};
// End of reference cases xzpgtwgymm.

// Reference cases, generated: set vjhynvsyrz, 3 cases. Do not edit by hand.
enum DropBuffer : int8_t { drop_game, drop_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DropRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DropCase {
    DropRef game_seats{};
    uint32_t table_reserved[3]{};
    DropRef world{};
    /// Index into drop_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into drop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DropCase drop_cases[] = {
    {{drop_table, 0}, {1605u, 1605u, 1617u}, {drop_game, 0}, 0, 9, 0, 11},
    {{-1, 0}, {0u, 0u, 0u}, {drop_game, 0}, 9, 0, 11, 0},
    {{-1, 0}, {422u, 422u, 426u}, {drop_game, 0}, 9, 0, 11, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DropChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DropChange drop_changes[] = {
    {drop_game, 106077, 0x00},
    {drop_game, 106078, 0x00},
    {drop_game, 106079, 0x00},
    {drop_table, 4, 0x00},
    {drop_table, 5, 0x00},
    {drop_table, 8, 0x00},
    {drop_table, 9, 0x00},
    {drop_table, 12, 0x00},
    {drop_table, 13, 0x00},
};

enum DropCalled : uint8_t { drop_calls_discard };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DropCall {
    DropCalled called{};
    uint8_t argument_count{};
    DropRef arguments[1]{};
    DropRef result{};
};

inline constexpr DropCall drop_calls[] = {
    {drop_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {drop_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {drop_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {drop_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {drop_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {drop_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {drop_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {drop_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {drop_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {drop_calls_discard, 1, {{-1, 1605}}, {-1, 0}},
    {drop_calls_discard, 1, {{drop_table, 0}}, {-1, 0}},
};
// End of reference cases vjhynvsyrz.

// Reference cases, generated: set qkrpsmngnq, 2 cases. Do not edit by hand.
enum ReleaseSlotsBuffer : int8_t {
    release_slots_table,
    release_slots_items,
    release_slots_objects,
    release_slots_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseSlotsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseSlotsCase {
    ReleaseSlotsRef self{};
    ReleaseSlotsRef table_seat0[3]{};
    ReleaseSlotsRef table_seat3[3]{};
    ReleaseSlotsRef table_seat9[3]{};
    ReleaseSlotsRef items_objects[6]{};
    ReleaseSlotsRef objects_tables[4]{};
    /// Index into release_slots_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_slots_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseSlotsCase release_slots_cases[] = {
    {{release_slots_table, 0},
     {{release_slots_items, 0}, {release_slots_items, 16}, {release_slots_items, 16}},
     {{release_slots_items, 16}, {release_slots_items, 16}, {release_slots_items, 16}},
     {{release_slots_items, 20}, {release_slots_items, 24}, {release_slots_items, 24}},
     {{release_slots_objects, 0},
      {-1, 0},
      {release_slots_objects, 8},
      {release_slots_objects, 4},
      {-1, 0},
      {release_slots_objects, 12}},
     {{release_slots_methods, 0},
      {release_slots_methods, 0},
      {release_slots_methods, 0},
      {release_slots_methods, 0}},
     0,
     31,
     0,
     14},
    {{release_slots_table, 0},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     31,
     0,
     14,
     10},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleaseSlotsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReleaseSlotsChange release_slots_changes[] = {
    {release_slots_table, 5, 0x00},   {release_slots_table, 7, 0x00},
    {release_slots_table, 8, 0x00},   {release_slots_table, 9, 0x00},
    {release_slots_table, 11, 0x00},  {release_slots_table, 12, 0x00},
    {release_slots_table, 13, 0x00},  {release_slots_table, 15, 0x00},
    {release_slots_table, 52, 0x00},  {release_slots_table, 53, 0x00},
    {release_slots_table, 55, 0x00},  {release_slots_table, 56, 0x00},
    {release_slots_table, 57, 0x00},  {release_slots_table, 59, 0x00},
    {release_slots_table, 60, 0x00},  {release_slots_table, 61, 0x00},
    {release_slots_table, 63, 0x00},  {release_slots_table, 148, 0x00},
    {release_slots_table, 149, 0x00}, {release_slots_table, 151, 0x00},
    {release_slots_table, 152, 0x00}, {release_slots_table, 153, 0x00},
    {release_slots_table, 155, 0x00}, {release_slots_table, 156, 0x00},
    {release_slots_table, 157, 0x00}, {release_slots_table, 159, 0x00},
    {release_slots_items, 0, 0x04},   {release_slots_items, 4, 0x04},
    {release_slots_items, 5, 0x12},   {release_slots_items, 7, 0x38},
    {release_slots_items, 8, 0x04},
};

enum ReleaseSlotsCalled : uint8_t { release_slots_calls_destroy, release_slots_calls_discard };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseSlotsCall {
    ReleaseSlotsCalled called{};
    uint8_t argument_count{};
    ReleaseSlotsRef arguments[2]{};
    ReleaseSlotsRef result{};
};

inline constexpr ReleaseSlotsCall release_slots_calls[] = {
    {release_slots_calls_destroy, 2, {{release_slots_objects, 0}, {-1, 1}}, {-1, 0}},
    {release_slots_calls_destroy, 2, {{release_slots_objects, 8}, {-1, 1}}, {-1, 0}},
    {release_slots_calls_destroy, 2, {{release_slots_objects, 4}, {-1, 1}}, {-1, 0}},
    {release_slots_calls_destroy, 2, {{release_slots_objects, 12}, {-1, 1}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{release_slots_items, 20}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{release_slots_items, 16}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{release_slots_items, 0}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{-1, 0}}, {-1, 0}},
    {release_slots_calls_discard, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases qkrpsmngnq.

// Reference cases, generated: set ptrwxwrwvk, 3 cases. Do not edit by hand.
enum BlocksBuffer : int8_t { blocks_stack, blocks_items };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BlocksRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BlocksCase {
    BlocksRef self{};
    BlocksRef stack_refs[3]{};
    uint32_t stack_index{};
    uint32_t stack_stride{};
    uint32_t stack_capacity{};
    uint32_t items_blocks[4]{};
    /// Index into blocks_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into blocks_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BlocksCase blocks_cases[] = {
    {{blocks_stack, 0},
     {{blocks_items, 0}, {blocks_items, 0}, {blocks_items, 16}},
     0u,
     37u,
     97u,
     {512u, 713u, 567u, 861u},
     0,
     0,
     0,
     0},
    {{blocks_stack, 0},
     {{blocks_items, 0}, {blocks_items, 4}, {blocks_items, 16}},
     0u,
     37u,
     97u,
     {512u, 713u, 567u, 861u},
     0,
     1,
     0,
     1},
    {{blocks_stack, 0},
     {{blocks_items, 0}, {blocks_items, 16}, {blocks_items, 16}},
     105u,
     37u,
     97u,
     {512u, 713u, 567u, 861u},
     1,
     7,
     1,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BlocksChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BlocksChange blocks_changes[] = {
    {blocks_stack, 12, 0x00},
    {blocks_stack, 12, 0x00},
    {blocks_items, 0, 0x5d},
    {blocks_items, 1, 0x03},
    {blocks_items, 4, 0x5d},
    {blocks_items, 5, 0x03},
    {blocks_items, 8, 0x5d},
    {blocks_items, 9, 0x03},
};

enum BlocksCalled : uint8_t { blocks_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BlocksCall {
    BlocksCalled called{};
    uint8_t argument_count{};
    BlocksRef arguments[1]{};
    BlocksRef result{};
};

inline constexpr BlocksCall blocks_calls[] = {
    {blocks_calls_release, 1, {{-1, 512}}, {-1, 0}},
    {blocks_calls_release, 1, {{-1, 105}}, {-1, 0}},
    {blocks_calls_release, 1, {{-1, 512}}, {-1, 0}},
    {blocks_calls_release, 1, {{-1, 713}}, {-1, 0}},
    {blocks_calls_release, 1, {{-1, 567}}, {-1, 0}},
    {blocks_calls_release, 1, {{-1, 861}}, {-1, 0}},
};
// End of reference cases ptrwxwrwvk.

// Reference cases, generated: set tqgntqrjgg, 3 cases. Do not edit by hand.
enum TeardownBuffer : int8_t { teardown_stack, teardown_items };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TeardownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TeardownCase {
    TeardownRef self{};
    TeardownRef stack_refs[3]{};
    uint32_t stack_index{};
    uint32_t stack_stride{};
    uint32_t stack_capacity{};
    uint32_t items_blocks[4]{};
    /// Index into teardown_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into teardown_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr TeardownCase teardown_cases[] = {
    {{teardown_stack, 0},
     {{teardown_items, 0}, {teardown_items, 0}, {teardown_items, 16}},
     0u,
     37u,
     97u,
     {512u, 713u, 567u, 861u},
     0,
     7,
     0,
     1},
    {{teardown_stack, 0},
     {{teardown_items, 0}, {teardown_items, 4}, {teardown_items, 16}},
     0u,
     37u,
     97u,
     {512u, 713u, 567u, 861u},
     7,
     8,
     1,
     2},
    {{teardown_stack, 0},
     {{teardown_items, 0}, {teardown_items, 16}, {teardown_items, 16}},
     105u,
     37u,
     97u,
     {512u, 713u, 567u, 861u},
     15,
     14,
     3,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TeardownChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr TeardownChange teardown_changes[] = {
    {teardown_stack, 9, 0x00},  {teardown_stack, 11, 0x00}, {teardown_stack, 13, 0x00},
    {teardown_stack, 15, 0x00}, {teardown_stack, 16, 0x00}, {teardown_stack, 17, 0x00},
    {teardown_stack, 19, 0x00}, {teardown_stack, 9, 0x00},  {teardown_stack, 11, 0x00},
    {teardown_stack, 12, 0x00}, {teardown_stack, 13, 0x00}, {teardown_stack, 15, 0x00},
    {teardown_stack, 16, 0x00}, {teardown_stack, 17, 0x00}, {teardown_stack, 19, 0x00},
    {teardown_stack, 9, 0x00},  {teardown_stack, 11, 0x00}, {teardown_stack, 12, 0x00},
    {teardown_stack, 13, 0x00}, {teardown_stack, 15, 0x00}, {teardown_stack, 16, 0x00},
    {teardown_stack, 17, 0x00}, {teardown_stack, 19, 0x00}, {teardown_items, 0, 0x5d},
    {teardown_items, 1, 0x03},  {teardown_items, 4, 0x5d},  {teardown_items, 5, 0x03},
    {teardown_items, 8, 0x5d},  {teardown_items, 9, 0x03},
};

enum TeardownCalled : uint8_t { teardown_calls_release, teardown_calls_discard };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TeardownCall {
    TeardownCalled called{};
    uint8_t argument_count{};
    TeardownRef arguments[1]{};
    TeardownRef result{};
};

inline constexpr TeardownCall teardown_calls[] = {
    {teardown_calls_discard, 1, {{teardown_items, 0}}, {-1, 0}},
    {teardown_calls_release, 1, {{-1, 512}}, {-1, 0}},
    {teardown_calls_discard, 1, {{teardown_items, 0}}, {-1, 0}},
    {teardown_calls_release, 1, {{-1, 105}}, {-1, 0}},
    {teardown_calls_release, 1, {{-1, 512}}, {-1, 0}},
    {teardown_calls_release, 1, {{-1, 713}}, {-1, 0}},
    {teardown_calls_release, 1, {{-1, 567}}, {-1, 0}},
    {teardown_calls_release, 1, {{-1, 861}}, {-1, 0}},
    {teardown_calls_discard, 1, {{teardown_items, 0}}, {-1, 0}},
};
// End of reference cases tqgntqrjgg.

// Reference cases, generated: set kvvhprkgvn, 4 cases. Do not edit by hand.
enum ShuffleBuffer : int8_t { shuffle_values, shuffle_stream };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShuffleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShuffleCase {
    ShuffleRef first{};
    ShuffleRef last{};
    uint32_t unused{};
    uint32_t values_items[10]{};
    uint32_t stream_seed{};
    /// Index into shuffle_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into shuffle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ShuffleCase shuffle_cases[] = {
    {{shuffle_values, 0},
     {shuffle_values, 4},
     0u,
     {10u, 22u, 54u, 60u, 2u, 255u, 12u, 88u, 91u, 17u},
     43u,
     0,
     0,
     0,
     0},
    {{shuffle_values, 0},
     {shuffle_values, 8},
     0u,
     {10u, 22u, 54u, 60u, 2u, 255u, 12u, 88u, 91u, 17u},
     1u,
     0,
     5,
     0,
     1},
    {{shuffle_values, 0},
     {shuffle_values, 40},
     0u,
     {10u, 22u, 54u, 60u, 2u, 255u, 12u, 88u, 91u, 17u},
     4294967295u,
     5,
     14,
     1,
     9},
    {{shuffle_values, 0},
     {shuffle_values, 32},
     0u,
     {10u, 22u, 54u, 60u, 2u, 255u, 12u, 88u, 91u, 17u},
     37u,
     19,
     12,
     10,
     7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShuffleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ShuffleChange shuffle_changes[] = {
    {shuffle_values, 0, 0x16},  {shuffle_values, 4, 0x0a},  {shuffle_stream, 20, 0xc0},
    {shuffle_stream, 21, 0xe2}, {shuffle_stream, 22, 0x29}, {shuffle_values, 0, 0x16},
    {shuffle_values, 4, 0x02},  {shuffle_values, 8, 0x3c},  {shuffle_values, 12, 0x11},
    {shuffle_values, 16, 0x0c}, {shuffle_values, 20, 0x5b}, {shuffle_values, 24, 0x36},
    {shuffle_values, 28, 0xff}, {shuffle_values, 32, 0x0a}, {shuffle_values, 36, 0x58},
    {shuffle_stream, 20, 0x4e}, {shuffle_stream, 21, 0xeb}, {shuffle_stream, 22, 0x52},
    {shuffle_stream, 23, 0xe8}, {shuffle_values, 0, 0x36},  {shuffle_values, 4, 0x58},
    {shuffle_values, 8, 0x3c},  {shuffle_values, 12, 0x02}, {shuffle_values, 16, 0x0c},
    {shuffle_values, 20, 0x0a}, {shuffle_values, 24, 0x16}, {shuffle_values, 28, 0xff},
    {shuffle_stream, 20, 0x92}, {shuffle_stream, 21, 0x46}, {shuffle_stream, 22, 0x86},
    {shuffle_stream, 23, 0xe2},
};

enum ShuffleCalled : uint8_t { shuffle_calls_stream };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShuffleCall {
    ShuffleCalled called{};
    uint8_t argument_count{};
    ShuffleRef arguments[1]{};
    ShuffleRef result{};
};

inline constexpr ShuffleCall shuffle_calls[] = {
    {shuffle_calls_stream, 0, {}, {shuffle_stream, 0}},
    {shuffle_calls_stream, 0, {}, {shuffle_stream, 0}},
    {shuffle_calls_stream, 0, {}, {shuffle_stream, 0}},
    {shuffle_calls_stream, 0, {}, {shuffle_stream, 0}},
    {shuffle_calls_stream, 0, {}, {shuffle_stream, 0}},
    {shuffle_calls_stream, 0, {}, {shuffle_stream, 0}},
    {shuffle_calls_stream, 0, {}, {shuffle_stream, 0}},
    {shuffle_calls_stream, 0, {}, {shuffle_stream, 0}},
    {shuffle_calls_stream, 0, {}, {shuffle_stream, 0}},
    {shuffle_calls_stream, 0, {}, {shuffle_stream, 0}},
    {shuffle_calls_stream, 0, {}, {shuffle_stream, 0}},
    {shuffle_calls_stream, 0, {}, {shuffle_stream, 0}},
    {shuffle_calls_stream, 0, {}, {shuffle_stream, 0}},
    {shuffle_calls_stream, 0, {}, {shuffle_stream, 0}},
    {shuffle_calls_stream, 0, {}, {shuffle_stream, 0}},
    {shuffle_calls_stream, 0, {}, {shuffle_stream, 0}},
    {shuffle_calls_stream, 0, {}, {shuffle_stream, 0}},
};
// End of reference cases kvvhprkgvn.

// Reference cases, generated: set ntxsjwpgsn, 2 cases. Do not edit by hand.
enum ForwardBuffer : int8_t { forward_holder, forward_script, forward_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ForwardRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ForwardCase {
    ForwardRef self{};
    ForwardRef created{};
    ForwardRef holder_script{};
    uint32_t unit_flags{};
    uint16_t unit_slot{};
    uint8_t unit_seat{};
    /// Index into forward_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into forward_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ForwardCase forward_cases[] = {
    {{forward_holder, 0}, {forward_unit, 0}, {forward_script, 0}, 0u, 358u, 4u, 0, 0, 0, 0},
    {{forward_holder, 0}, {forward_unit, 0}, {forward_script, 0}, 16777216u, 358u, 4u, 0, 1, 0, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ForwardChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ForwardChange forward_changes[] = {
    {forward_unit, 215, 0x80},
};

enum ForwardCalled : uint8_t { forward_calls_invoke };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ForwardCall {
    ForwardCalled called{};
    uint8_t argument_count{};
    ForwardRef arguments[9]{};
    ForwardRef result{};
};

inline constexpr ForwardCall forward_calls[] = {
    {forward_calls_invoke,
     9,
     {{forward_script, 0},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 2},
      {-1, 358},
      {-1, 4},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
};
// End of reference cases ntxsjwpgsn.

// Reference cases, generated: set vqjkkkmynn, 3 cases. Do not edit by hand.
enum SweepBuffer : int8_t { sweep_game, sweep_tokens, sweep_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SweepRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SweepCase {
    SweepRef input{};
    uint32_t game_end{};
    SweepRef game_all_units[2]{};
    uint16_t game_limit{};
    SweepRef game_window[2]{};
    int32_t tokens_count{};
    uint32_t unit_flags{};
    SweepRef unit_seat{};
    SweepRef world{};
    /// Index into sweep_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sweep_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SweepCase sweep_cases[] = {
    {{sweep_tokens, 0},
     65u,
     {{sweep_unit, 0}, {sweep_unit, 0}},
     1u,
     {{sweep_unit, 0}, {sweep_unit, 0}},
     1,
     16777216u,
     {sweep_game, 10036},
     {sweep_game, 0},
     0,
     1,
     0,
     2},
    {{sweep_tokens, 0},
     65u,
     {{sweep_unit, 0}, {sweep_unit, 0}},
     1u,
     {{sweep_unit, 0}, {sweep_unit, 0}},
     2,
     16777216u,
     {sweep_game, 10036},
     {sweep_game, 0},
     1,
     1,
     2,
     3},
    {{sweep_tokens, 0},
     65u,
     {{sweep_unit, 0}, {sweep_unit, 0}},
     1u,
     {{sweep_unit, 0}, {sweep_unit, 0}},
     3,
     16777216u,
     {sweep_game, 10036},
     {sweep_game, 0},
     2,
     1,
     5,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SweepChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SweepChange sweep_changes[] = {
    {sweep_unit, 307, 0x00},
    {sweep_unit, 307, 0x00},
    {sweep_unit, 307, 0x00},
};

enum SweepCalled : uint8_t {
    sweep_calls_stop,
    sweep_calls_read,
    sweep_calls_explode,
    sweep_calls_disable
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SweepCall {
    SweepCalled called{};
    uint8_t argument_count{};
    SweepRef arguments[3]{};
    SweepRef result{};
};

inline constexpr SweepCall sweep_calls[] = {
    {sweep_calls_stop, 2, {{sweep_unit, 0}, {-1, 1}}, {-1, 0}},
    {sweep_calls_disable, 1, {{-1, 65}}, {-1, 0}},
    {sweep_calls_read, 3, {{sweep_tokens, 0}, {-1, 1}, {-1, 0}}, {-1, 259}},
    {sweep_calls_explode, 2, {{sweep_unit, 0}, {-1, 1}}, {-1, 0}},
    {sweep_calls_disable, 1, {{-1, 65}}, {-1, 0}},
    {sweep_calls_read, 3, {{sweep_tokens, 0}, {-1, 1}, {-1, 0}}, {-1, 259}},
    {sweep_calls_explode, 2, {{sweep_unit, 0}, {-1, 1}}, {-1, 0}},
    {sweep_calls_disable, 1, {{-1, 65}}, {-1, 0}},
};
// End of reference cases vqjkkkmynn.

// Reference cases, generated: set kryqzwxvkp, 4 cases. Do not edit by hand.
enum ReleaseMissionBuffer : int8_t { release_mission_game, release_mission_mission };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseMissionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseMissionCase {
    ReleaseMissionRef self{};
    uint32_t game_end{};
    uint32_t mission_archive{};
    uint32_t mission_tree[3]{};
    uint32_t mission_data[6]{};
    ReleaseMissionRef world{};
    /// Index into release_mission_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_mission_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseMissionCase release_mission_cases[] = {
    {{release_mission_mission, 0},
     107u,
     462u,
     {136u, 1u, 2u},
     {900u, 1u, 901u, 2u, 902u, 3u},
     {release_mission_game, 0},
     0,
     13,
     0,
     5},
    {{release_mission_mission, 0},
     0u,
     0u,
     {0u, 0u, 0u},
     {253u, 7u, 391u, 2u, 422u, 0u},
     {release_mission_game, 0},
     13,
     0,
     5,
     5},
    {{release_mission_mission, 0},
     0u,
     0u,
     {0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u},
     {release_mission_game, 0},
     13,
     0,
     10,
     2},
    {{release_mission_mission, 0},
     0u,
     0u,
     {0u, 0u, 0u},
     {253u, 7u, 391u, 2u, 422u, 0u},
     {release_mission_game, 0},
     13,
     7,
     12,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleaseMissionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReleaseMissionChange release_mission_changes[] = {
    {release_mission_game, 106324, 0x00},  {release_mission_mission, 2576, 0x00},
    {release_mission_mission, 2580, 0x00}, {release_mission_mission, 2584, 0x00},
    {release_mission_mission, 3537, 0x00}, {release_mission_mission, 3538, 0x00},
    {release_mission_mission, 3541, 0x00}, {release_mission_mission, 3545, 0x00},
    {release_mission_mission, 3546, 0x00}, {release_mission_mission, 3549, 0x00},
    {release_mission_mission, 3553, 0x00}, {release_mission_mission, 3554, 0x00},
    {release_mission_mission, 3557, 0x00}, {release_mission_mission, 3537, 0x00},
    {release_mission_mission, 3541, 0x00}, {release_mission_mission, 3545, 0x00},
    {release_mission_mission, 3546, 0x00}, {release_mission_mission, 3549, 0x00},
    {release_mission_mission, 3553, 0x00}, {release_mission_mission, 3554, 0x00},
};

enum ReleaseMissionCalled : uint8_t {
    release_mission_calls_end_lists,
    release_mission_calls_discard,
    release_mission_calls_placements,
    release_mission_calls_release,
    release_mission_calls_unmount,
    release_mission_calls_close
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseMissionCall {
    ReleaseMissionCalled called{};
    uint8_t argument_count{};
    ReleaseMissionRef arguments[1]{};
    ReleaseMissionRef result{};
};

inline constexpr ReleaseMissionCall release_mission_calls[] = {
    {release_mission_calls_end_lists, 1, {{-1, 107}}, {-1, 0}},
    {release_mission_calls_discard, 1, {{-1, 107}}, {-1, 0}},
    {release_mission_calls_placements, 1, {{release_mission_mission, 0}}, {-1, 0}},
    {release_mission_calls_unmount, 1, {{-1, 462}}, {-1, 0}},
    {release_mission_calls_close, 1, {{release_mission_mission, 2576}}, {-1, 0}},
    {release_mission_calls_placements, 1, {{release_mission_mission, 0}}, {-1, 0}},
    {release_mission_calls_release, 1, {{-1, 422}}, {-1, 0}},
    {release_mission_calls_release, 1, {{-1, 391}}, {-1, 0}},
    {release_mission_calls_release, 1, {{-1, 253}}, {-1, 0}},
    {release_mission_calls_close, 1, {{release_mission_mission, 2576}}, {-1, 0}},
    {release_mission_calls_placements, 1, {{release_mission_mission, 0}}, {-1, 0}},
    {release_mission_calls_close, 1, {{release_mission_mission, 2576}}, {-1, 0}},
    {release_mission_calls_placements, 1, {{release_mission_mission, 0}}, {-1, 0}},
    {release_mission_calls_close, 1, {{release_mission_mission, 2576}}, {-1, 0}},
};
// End of reference cases kryqzwxvkp.

// Reference cases, generated: set yqxxnwhvkw, 2 cases. Do not edit by hand.
enum DropMissionBuffer : int8_t { drop_mission_game, drop_mission_mission };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DropMissionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DropMissionCase {
    DropMissionRef game_active{};
    uint32_t mission_archive{};
    uint32_t mission_tree[3]{};
    uint32_t mission_data[6]{};
    DropMissionRef world{};
    /// Index into drop_mission_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into drop_mission_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DropMissionCase drop_mission_cases[] = {
    {{drop_mission_mission, 0},
     0u,
     {0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u},
     {drop_mission_game, 0},
     0,
     3,
     0,
     2},
    {{-1, 0}, 0u, {0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u}, {drop_mission_game, 0}, 3, 0, 2, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DropMissionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DropMissionChange drop_mission_changes[] = {
    {drop_mission_game, 95709, 0x00},
    {drop_mission_game, 95710, 0x00},
    {drop_mission_game, 95711, 0x00},
};

enum DropMissionCalled : uint8_t { drop_mission_calls_release, drop_mission_calls_discard };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DropMissionCall {
    DropMissionCalled called{};
    uint8_t argument_count{};
    DropMissionRef arguments[1]{};
    DropMissionRef result{};
};

inline constexpr DropMissionCall drop_mission_calls[] = {
    {drop_mission_calls_release, 1, {{drop_mission_mission, 0}}, {-1, 0}},
    {drop_mission_calls_discard, 1, {{drop_mission_mission, 0}}, {-1, 0}},
};
// End of reference cases yqxxnwhvkw.

// Reference cases, generated: set hvjgjwhmhj, 6 cases. Do not edit by hand.
enum StartBuffer : int8_t { start_game, start_info, start_lobby };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StartCase {
    StartRef self{};
    int32_t kind{};
    uint32_t game_mission{};
    uint16_t game_count{};
    uint8_t game_seat{};
    uint32_t game_roster[11]{};
    StartRef game_player0{};
    StartRef game_player1{};
    StartRef game_player2{};
    StartRef game_player3{};
    StartRef game_player4{};
    StartRef game_player5{};
    StartRef game_player6{};
    StartRef game_player7{};
    StartRef game_player8{};
    StartRef game_player9{};
    StartRef game_player10{};
    uint8_t info_colour0{};
    uint8_t info_colour1{};
    uint8_t info_colour2{};
    uint8_t info_colour3{};
    uint8_t info_colour4{};
    uint8_t info_colour5{};
    uint8_t info_colour6{};
    uint8_t info_colour7{};
    uint8_t info_colour8{};
    uint8_t info_colour9{};
    uint8_t info_colour10{};
    uint8_t info_options0{};
    uint8_t info_options1{};
    uint8_t info_options2{};
    uint8_t info_options3{};
    uint8_t info_options4{};
    uint8_t info_options5{};
    uint8_t info_options6{};
    uint8_t info_options7{};
    uint8_t info_options8{};
    uint8_t info_options9{};
    uint8_t info_options10{};
    uint32_t lobby_delay{};
    uint8_t lobby_active{};
    StartRef world{};
    /// Index into start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into start_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StartCase start_cases[] = {
    {{start_lobby, 0},
     0,
     93u,
     257u,
     0u,
     {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u},
     {start_info, 0},
     {start_info, 156},
     {start_info, 312},
     {start_info, 468},
     {start_info, 624},
     {start_info, 780},
     {start_info, 936},
     {start_info, 1092},
     {start_info, 1248},
     {start_info, 1404},
     {start_info, 1560},
     0u,
     1u,
     2u,
     3u,
     4u,
     5u,
     6u,
     7u,
     8u,
     9u,
     10u,
     255u,
     254u,
     253u,
     252u,
     251u,
     250u,
     249u,
     248u,
     247u,
     246u,
     245u,
     83u,
     73u,
     {start_game, 0},
     0,
     21,
     0,
     2},
    {{start_lobby, 0},
     1,
     93u,
     257u,
     1u,
     {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u},
     {start_info, 0},
     {start_info, 156},
     {start_info, 312},
     {start_info, 468},
     {start_info, 624},
     {start_info, 780},
     {start_info, 936},
     {start_info, 1092},
     {start_info, 1248},
     {start_info, 1404},
     {start_info, 1560},
     0u,
     1u,
     2u,
     3u,
     4u,
     5u,
     6u,
     7u,
     8u,
     9u,
     10u,
     255u,
     254u,
     253u,
     252u,
     251u,
     250u,
     249u,
     248u,
     247u,
     246u,
     245u,
     83u,
     73u,
     {start_game, 0},
     21,
     23,
     2,
     4},
    {{start_lobby, 0},
     2,
     93u,
     257u,
     2u,
     {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u},
     {start_info, 0},
     {start_info, 156},
     {start_info, 312},
     {start_info, 468},
     {start_info, 624},
     {start_info, 780},
     {start_info, 936},
     {start_info, 1092},
     {start_info, 1248},
     {start_info, 1404},
     {start_info, 1560},
     0u,
     1u,
     2u,
     3u,
     4u,
     5u,
     6u,
     7u,
     8u,
     9u,
     10u,
     255u,
     254u,
     253u,
     252u,
     251u,
     250u,
     249u,
     248u,
     247u,
     246u,
     245u,
     83u,
     73u,
     {start_game, 0},
     44,
     23,
     6,
     4},
    {{start_lobby, 0},
     3,
     93u,
     257u,
     9u,
     {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u},
     {start_info, 0},
     {start_info, 156},
     {start_info, 312},
     {start_info, 468},
     {start_info, 624},
     {start_info, 780},
     {start_info, 936},
     {start_info, 1092},
     {start_info, 1248},
     {start_info, 1404},
     {start_info, 1560},
     0u,
     1u,
     2u,
     3u,
     4u,
     5u,
     6u,
     7u,
     8u,
     9u,
     10u,
     255u,
     254u,
     253u,
     252u,
     251u,
     250u,
     249u,
     248u,
     247u,
     246u,
     245u,
     83u,
     73u,
     {start_game, 0},
     67,
     33,
     10,
     4},
    {{start_lobby, 0},
     3,
     93u,
     257u,
     10u,
     {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u},
     {start_info, 0},
     {start_info, 156},
     {start_info, 312},
     {start_info, 468},
     {start_info, 624},
     {start_info, 780},
     {start_info, 936},
     {start_info, 1092},
     {start_info, 1248},
     {start_info, 1404},
     {start_info, 1560},
     0u,
     1u,
     2u,
     3u,
     4u,
     5u,
     6u,
     7u,
     8u,
     9u,
     10u,
     255u,
     254u,
     253u,
     252u,
     251u,
     250u,
     249u,
     248u,
     247u,
     246u,
     245u,
     83u,
     73u,
     {start_game, 0},
     100,
     33,
     14,
     4},
    {{start_lobby, 0},
     4,
     93u,
     257u,
     4u,
     {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u},
     {start_info, 0},
     {start_info, 156},
     {start_info, 312},
     {start_info, 468},
     {start_info, 624},
     {start_info, 780},
     {start_info, 936},
     {start_info, 1092},
     {start_info, 1248},
     {start_info, 1404},
     {start_info, 1560},
     0u,
     1u,
     2u,
     3u,
     4u,
     5u,
     6u,
     7u,
     8u,
     9u,
     10u,
     255u,
     254u,
     253u,
     252u,
     251u,
     250u,
     249u,
     248u,
     247u,
     246u,
     245u,
     83u,
     73u,
     {start_game, 0},
     133,
     21,
     18,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StartChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StartChange start_changes[] = {
    {start_info, 134, 0xff},   {start_info, 153, 0xdf},   {start_info, 290, 0xff},
    {start_info, 309, 0xde},   {start_info, 446, 0xff},   {start_info, 465, 0xdd},
    {start_info, 602, 0xff},   {start_info, 621, 0xdc},   {start_info, 758, 0xff},
    {start_info, 777, 0xdb},   {start_info, 914, 0xff},   {start_info, 933, 0xda},
    {start_info, 1070, 0xff},  {start_info, 1089, 0xd9},  {start_info, 1226, 0xff},
    {start_info, 1245, 0xd8},  {start_info, 1382, 0xff},  {start_info, 1401, 0xd7},
    {start_info, 1538, 0xff},  {start_info, 1557, 0xd6},  {start_lobby, 12, 0x00},
    {start_game, 12392, 0x00}, {start_game, 12393, 0x00}, {start_info, 134, 0xff},
    {start_info, 153, 0xdf},   {start_info, 290, 0xff},   {start_info, 309, 0xde},
    {start_info, 446, 0xff},   {start_info, 465, 0xdd},   {start_info, 602, 0xff},
    {start_info, 621, 0xdc},   {start_info, 758, 0xff},   {start_info, 777, 0xdb},
    {start_info, 914, 0xff},   {start_info, 933, 0xda},   {start_info, 1070, 0xff},
    {start_info, 1089, 0xd9},  {start_info, 1226, 0xff},  {start_info, 1245, 0xd8},
    {start_info, 1382, 0xff},  {start_info, 1401, 0xd7},  {start_info, 1538, 0xff},
    {start_info, 1557, 0xd6},  {start_lobby, 12, 0x00},   {start_game, 12392, 0x00},
    {start_game, 12393, 0x00}, {start_info, 134, 0xff},   {start_info, 153, 0xdf},
    {start_info, 290, 0xff},   {start_info, 309, 0xde},   {start_info, 446, 0xff},
    {start_info, 465, 0xdd},   {start_info, 602, 0xff},   {start_info, 621, 0xdc},
    {start_info, 758, 0xff},   {start_info, 777, 0xdb},   {start_info, 914, 0xff},
    {start_info, 933, 0xda},   {start_info, 1070, 0xff},  {start_info, 1089, 0xd9},
    {start_info, 1226, 0xff},  {start_info, 1245, 0xd8},  {start_info, 1382, 0xff},
    {start_info, 1401, 0xd7},  {start_info, 1538, 0xff},  {start_info, 1557, 0xd6},
    {start_lobby, 12, 0x00},   {start_game, 85820, 0x00}, {start_game, 85824, 0x00},
    {start_game, 85828, 0x00}, {start_game, 85832, 0x00}, {start_game, 85836, 0x00},
    {start_game, 85840, 0x00}, {start_game, 85844, 0x00}, {start_game, 85848, 0x00},
    {start_game, 85852, 0x00}, {start_game, 85856, 0x00}, {start_game, 85860, 0x00},
    {start_info, 134, 0xff},   {start_info, 153, 0xdf},   {start_info, 290, 0xff},
    {start_info, 309, 0xde},   {start_info, 446, 0xff},   {start_info, 465, 0xdd},
    {start_info, 602, 0xff},   {start_info, 621, 0xdc},   {start_info, 758, 0xff},
    {start_info, 777, 0xdb},   {start_info, 914, 0xff},   {start_info, 933, 0xda},
    {start_info, 1070, 0xff},  {start_info, 1089, 0xd9},  {start_info, 1226, 0xff},
    {start_info, 1245, 0xd8},  {start_info, 1382, 0xff},  {start_info, 1401, 0xd7},
    {start_info, 1538, 0xff},  {start_info, 1557, 0xd6},  {start_lobby, 4, 0x96},
    {start_lobby, 12, 0x00},   {start_game, 85820, 0x00}, {start_game, 85824, 0x00},
    {start_game, 85828, 0x00}, {start_game, 85832, 0x00}, {start_game, 85836, 0x00},
    {start_game, 85840, 0x00}, {start_game, 85844, 0x00}, {start_game, 85848, 0x00},
    {start_game, 85852, 0x00}, {start_game, 85856, 0x00}, {start_game, 85860, 0x00},
    {start_info, 134, 0xff},   {start_info, 153, 0xdf},   {start_info, 290, 0xff},
    {start_info, 309, 0xde},   {start_info, 446, 0xff},   {start_info, 465, 0xdd},
    {start_info, 602, 0xff},   {start_info, 621, 0xdc},   {start_info, 758, 0xff},
    {start_info, 777, 0xdb},   {start_info, 914, 0xff},   {start_info, 933, 0xda},
    {start_info, 1070, 0xff},  {start_info, 1089, 0xd9},  {start_info, 1226, 0xff},
    {start_info, 1245, 0xd8},  {start_info, 1382, 0xff},  {start_info, 1401, 0xd7},
    {start_info, 1538, 0xff},  {start_info, 1557, 0xd6},  {start_lobby, 4, 0x96},
    {start_lobby, 12, 0x00},   {start_info, 134, 0xff},   {start_info, 153, 0xdf},
    {start_info, 290, 0xff},   {start_info, 309, 0xde},   {start_info, 446, 0xff},
    {start_info, 465, 0xdd},   {start_info, 602, 0xff},   {start_info, 621, 0xdc},
    {start_info, 758, 0xff},   {start_info, 777, 0xdb},   {start_info, 914, 0xff},
    {start_info, 933, 0xda},   {start_info, 1070, 0xff},  {start_info, 1089, 0xd9},
    {start_info, 1226, 0xff},  {start_info, 1245, 0xd8},  {start_info, 1382, 0xff},
    {start_info, 1401, 0xd7},  {start_info, 1538, 0xff},  {start_info, 1557, 0xd6},
    {start_lobby, 12, 0x00},
};

enum StartCalled : uint8_t {
    start_calls_kind,
    start_calls_names,
    start_calls_campaign,
    start_calls_map,
    start_calls_reset,
    start_calls_colour,
    start_calls_send
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StartCall {
    StartCalled called{};
    uint8_t argument_count{};
    StartRef arguments[2]{};
    StartRef result{};
};

inline constexpr StartCall start_calls[] = {
    {start_calls_kind, 1, {{-1, 0}}, {-1, 0}},
    {start_calls_names, 1, {{start_lobby, 0}}, {-1, 0}},
    {start_calls_kind, 1, {{-1, 1}}, {-1, 0}},
    {start_calls_names, 1, {{start_lobby, 0}}, {-1, 0}},
    {start_calls_campaign, 2, {{-1, 93}, {-3, 0}}, {-1, 0}},
    {start_calls_reset, 0, {}, {-1, 0}},
    {start_calls_kind, 1, {{-1, 2}}, {-1, 0}},
    {start_calls_names, 1, {{start_lobby, 0}}, {-1, 0}},
    {start_calls_map, 1, {{-1, 93}}, {-1, 0}},
    {start_calls_reset, 0, {}, {-1, 0}},
    {start_calls_kind, 1, {{-1, 3}}, {-1, 0}},
    {start_calls_names, 1, {{start_lobby, 0}}, {-1, 0}},
    {start_calls_colour, 2, {{start_game, 11668}, {-1, 255}}, {-1, 0}},
    {start_calls_send, 0, {}, {-1, 0}},
    {start_calls_kind, 1, {{-1, 3}}, {-1, 0}},
    {start_calls_names, 1, {{start_lobby, 0}}, {-1, 0}},
    {start_calls_colour, 2, {{start_game, 11940}, {-1, 10}}, {-1, 0}},
    {start_calls_send, 0, {}, {-1, 0}},
    {start_calls_kind, 1, {{-1, 4}}, {-1, 0}},
    {start_calls_names, 1, {{start_lobby, 0}}, {-1, 0}},
};
// End of reference cases hvjgjwhmhj.

/// Checks the whole output, including the bytes that must stay unchanged.
void check_bytes(
    const auto& test,
    const auto& changes,
    int buffer,
    auto before,
    const auto& after,
    uint32_t origin = 0
) {
    static_assert(sizeof before == sizeof after);
    auto bytes = std::as_writable_bytes(std::span(&before, 1));
    for (const auto& change : std::span(changes).subspan(test.first_change, test.change_count)) {
        if (change.buffer == buffer && change.offset >= origin &&
            change.offset - origin < bytes.size())
            bytes[change.offset - origin] = static_cast<std::byte>(change.value);
    }
    OA_CHECK(std::memcmp(&before, &after, sizeof after) == 0);
}

/// Selects the calls made by one case.
auto calls(const auto& test, const auto& all) {
    return std::span(all).subspan(test.first_call, test.call_count);
}

/// The test stores references as byte positions in the case's arena.
constexpr uint32_t first_buffer = 0x38001000;
constexpr uint32_t after_game = 0x3801b000;
constexpr uint32_t list_buffer = 0x38001100;
constexpr uint32_t object_buffer = 0x38001200;

oa_ref32 address(const auto& ref, uint32_t base) {
    return (ref.buffer < 0 ? 0u : base) + static_cast<uint32_t>(ref.offset);
}

RefRange range(const auto& refs) {
    return {
        address(refs[0], list_buffer), address(refs[1], list_buffer), address(refs[2], list_buffer)
    };
}

SeatSlots filled_slots() {
    std::array<uint8_t, 160> fill{};
    fill.fill(0xa5);
    return std::bit_cast<SeatSlots>(fill);
}

void check_tables() {
    for (const auto& test : clear_slots_cases) {
        auto slots = filled_slots();
        const auto result = sim_clear_seat_slots(slots, address(test.self, first_buffer));
        OA_CHECK(result == address(test.result, first_buffer));
        check_bytes(test, clear_slots_changes, clear_slots_table, filled_slots(), slots);
    }
    for (const auto& test : claim_cases) {
        KingdomsGame game{};
        game.seat_objects = test.game_seats;
        const auto before = game;
        const auto reserve = calls(test, claim_calls).front();
        OA_CHECK(reserve.arguments[0].offset == sizeof(SeatSlots));
        SeatStore store{};
        store.available = address(reserve.result, after_game);
        store.table = filled_slots();
        sim_alloc_seat_objects(game, store);
        OA_CHECK(store.available == 0);
        check_bytes(test, claim_changes, claim_game, before, game);
        check_bytes(test, claim_changes, claim_table, filled_slots(), store.table);
    }
    for (const auto& test : drop_cases) {
        KingdomsGame game{};
        game.seat_objects = address(test.game_seats, after_game);
        const auto before = game;
        SeatStore store{};
        store.table.seats[0].objects = std::bit_cast<RefRange>(test.table_reserved);
        const SeatSlots original = store.table;
        oa_ref32 unused[1]{};
        FreeBlocks free{unused};
        sim_free_seat_objects(game, store, free, {});
        const auto discarded = calls(test, drop_calls);
        OA_CHECK(
            store.available ==
            (discarded.empty() ? 0u : address(discarded.back().arguments[0], after_game))
        );
        OA_CHECK(free.count == (discarded.empty() ? 0u : 1u));
        if (!discarded.empty())
            OA_CHECK(unused[0] == discarded[9].arguments[0].offset);
        check_bytes(test, drop_changes, drop_table, original, store.table);
        check_bytes(test, drop_changes, drop_game, before, game);
    }
}

void check_release_order() {
    for (const auto& test : release_slots_cases) {
        SeatStore store{};
        auto& table = store.table;
        table.seats[0].objects = range(test.table_seat0);
        table.seats[3].objects = range(test.table_seat3);
        table.seats[9].objects = range(test.table_seat9);
        std::array<oa_ref32, 6> items{};
        for (size_t i = 0; i < items.size(); ++i)
            items[i] = address(test.items_objects[i], object_buffer);
        store.objects[0] = std::span(items).first(4);
        store.objects[9] = std::span(items).last(1);
        const auto before = table;
        const auto original = items;
        oa_ref32 unused[10]{};
        FreeBlocks free{unused};

        struct Destruction {
            std::span<const ReleaseSlotsCall> expected;
            FreeBlocks& free;
            SeatSlots& slots;
            size_t count{};
        } destruction{calls(test, release_slots_calls), free, table};

        SeatHooks hooks{&destruction, [](void* context, oa_ref32 object, uint32_t mode) {
                            auto& state = *static_cast<Destruction*>(context);
                            const auto& call = state.expected[state.count++];
                            OA_CHECK(state.free.count == 0);
                            OA_CHECK(call.called == release_slots_calls_destroy);
                            OA_CHECK(object == address(call.arguments[0], object_buffer));
                            OA_CHECK(mode == call.arguments[1].offset);
                            OA_CHECK(state.slots.seats[0].objects.begin != 0);
                        }};
        sim_release_seat_slots(store, free, hooks);
        size_t released = 0;
        for (const auto& call : destruction.expected.subspan(destruction.count)) {
            OA_CHECK(call.called == release_slots_calls_discard);
            const auto ref = address(call.arguments[0], list_buffer);
            if (ref) {
                OA_CHECK(released < free.count);
                OA_CHECK(unused[released] == ref);
                ++released;
            }
        }
        OA_CHECK(released == free.count);
        check_bytes(test, release_slots_changes, release_slots_table, before, table);
        check_bytes(test, release_slots_changes, release_slots_items, original, items);
    }
}

void check_stack(const auto& test, const auto& changes, const auto& expected, bool teardown) {
    StackAlloc stack{};
    stack.blocks = range(test.stack_refs);
    stack.index = test.stack_index;
    stack.stride = test.stack_stride;
    stack.capacity = test.stack_capacity;
    auto items = std::to_array(test.items_blocks);
    const auto original = items;
    auto before = stack;
    oa_ref32 unused[6]{};
    FreeBlocks free{unused};
    if (teardown) {
        constexpr oa_ref32 base_methods = 7;
        before.methods = base_methods;
        sim_teardown_stack_alloc(stack, base_methods, items, free);
    } else {
        sim_free_stack_blocks(stack, items, free);
    }
    const auto returned = calls(test, expected);
    OA_CHECK(free.count == returned.size());
    for (size_t i = 0; i < returned.size(); ++i)
        OA_CHECK(unused[i] == address(returned[i].arguments[0], list_buffer));
    check_bytes(test, changes, 0, before, stack);
    check_bytes(test, changes, 1, original, items);
}

void check_stacks() {
    for (const auto& test : blocks_cases)
        check_stack(test, blocks_changes, blocks_calls, false);
    for (const auto& test : teardown_cases)
        check_stack(test, teardown_changes, teardown_calls, true);
}

void check_shuffle() {
    for (const auto& test : shuffle_cases) {
        auto values = std::bit_cast<std::array<int32_t, 10>>(test.values_items);
        const auto before = values;
        auto seed = test.stream_seed;
        const auto count =
            static_cast<size_t>(test.last.offset - test.first.offset) / sizeof(int32_t);
        sim_shuffle_dword_span(std::span(values).first(count), seed);
        check_bytes(test, shuffle_changes, shuffle_values, before, values);
        check_bytes(test, shuffle_changes, shuffle_stream, test.stream_seed, seed, 20);
        OA_CHECK(calls(test, shuffle_calls).size() == count - 1);
    }
    // One nonzero number at each side of the fifteen-bit boundary and two beyond.
    std::array<int32_t, 32771> wide{};
    wide[32767] = 1;
    wide[32768] = 2;
    wide[32769] = 3;
    wide[32770] = 4;
    uint32_t seed = 1234;
    sim_shuffle_dword_span(wide, seed);
    OA_CHECK(seed == 0x2f7189dcu);
    OA_CHECK(wide[421] == 3 && wide[8477] == 4 && wide[12951] == 1 && wide[32767] == 2);
    OA_CHECK(std::ranges::count(wide, 0) == 32767);
}

void check_forward() {
    for (const auto& test : forward_cases) {
        map_events::MapScriptHolder holder{};
        KingdomsUnit unit{};
        unit.flags = test.unit_flags;
        unit.slot_index = test.unit_slot;
        unit.seat_byte = test.unit_seat;
        const auto before = unit;

        struct Invocation {
            map_events::MapScript& script;
            std::span<const ForwardCall> expected;
            size_t count{};
        } state{holder.script, calls(test, forward_calls)};

        map_events::MapScriptHooks hooks{};
        hooks.context = &state;
        hooks.invoke = [](void* context,
                          map_events::MapScript& target,
                          const char* name,
                          int32_t a,
                          int32_t b,
                          int32_t c,
                          int32_t d,
                          int32_t e,
                          int32_t f,
                          int32_t g) {
            auto& invocation = *static_cast<Invocation*>(context);
            OA_CHECK(&target == &invocation.script);
            OA_CHECK(std::string_view(name) == "UnitCreated");
            OA_CHECK(invocation.count < invocation.expected.size());
            if (invocation.count >= invocation.expected.size())
                return;
            const auto& call = invocation.expected[invocation.count++];
            OA_CHECK(call.arguments[0].buffer == forward_script);
            const int32_t args[] = {a, b, c, d, e, f, g};
            for (size_t i = 0; i < std::size(args); ++i)
                OA_CHECK(args[i] == call.arguments[i + 2].offset);
        };
        sim_forward_unit_created(holder, unit, hooks);
        OA_CHECK(state.count == state.expected.size());
        check_bytes(test, forward_changes, forward_unit, before, unit);
    }
}

void check_commands() {
    for (const auto& test : sweep_cases) {
        KingdomsGame game{};
        game.mission_end = test.game_end;
        std::array<KingdomsUnit, 2> units{};
        auto& target = units[1];
        target.flags = test.unit_flags;
        target.seat = 4;
        const auto before = target;
        auto& player = game.players[3];
        player.units_begin = 1;
        player.units_end = 1;
        player.unit_limit = test.game_limit;
        ai::profile::ProfileTokens tokens{};
        tokens.count = test.tokens_count;
        core::units::UnitEnv env{};
        env.game = &game;
        env.units = units.data();
        env.unit_count = 2;
        combat::Announcements match{env};

        struct Sweep {
            std::span<const SweepCall> expected;
            KingdomsUnit& unit;
            const ai::profile::ProfileTokens& tokens;
            size_t cursor{};

            const SweepCall& take(SweepCalled kind) {
                OA_CHECK(cursor < expected.size());
                const auto& call = expected[cursor++];
                OA_CHECK(call.called == kind);
                return call;
            }

            void operation(SweepCalled kind, KingdomsUnit& victim, int32_t value) {
                const auto& call = take(kind);
                OA_CHECK(&victim == &unit);
                OA_CHECK(call.arguments[0].buffer == sweep_unit);
                OA_CHECK(call.arguments[1].offset == value);
            }
        } state{calls(test, sweep_calls), target, tokens};

        match.death.context = &state;
        match.death.stop_orders = [](void* context, KingdomsUnit& unit, int32_t which) {
            static_cast<Sweep*>(context)->operation(sweep_calls_stop, unit, which);
            unit.flags = 0;
        };
        match.death.announce_death = [](void*, KingdomsUnit& unit, int32_t) {
            // An already removed unit sends no death notice.
            OA_CHECK(unit.flags == 0);
        };
        match.calls.context = &state;
        match.calls.explode = [](void* context, KingdomsUnit& unit, int32_t kind) {
            auto& sweep = *static_cast<Sweep*>(context);
            sweep.operation(sweep_calls_explode, unit, kind);
            unit.flags = 0;
        };
        CommandHooks hooks{};
        hooks.context = &state;
        hooks.token_int = [](void* context,
                             const ai::profile::ProfileTokens& words,
                             int32_t index,
                             int32_t fallback) {
            auto& sweep = *static_cast<Sweep*>(context);
            const auto& call = sweep.take(sweep_calls_read);
            OA_CHECK(&words == &sweep.tokens);
            OA_CHECK(call.arguments[1].offset == index);
            OA_CHECK(call.arguments[2].offset == fallback);
            return static_cast<int32_t>(call.result.offset);
        };
        hooks.disable_end = [](void* context, oa_ref32 end) {
            auto& sweep = *static_cast<Sweep*>(context);
            OA_CHECK(sweep.take(sweep_calls_disable).arguments[0].offset == end);
        };
        sim_command_kill_side(match, tokens, hooks);
        OA_CHECK(state.cursor == state.expected.size());
        check_bytes(test, sweep_changes, sweep_unit, before, target);
    }
}

void check_mission_release() {
    for (const auto& test : release_mission_cases) {
        KingdomsGame game{};
        game.mission_end = test.game_end;
        const auto original = game;
        Mission mission{};
        mission.archive = test.mission_archive;
        mission.tree = std::bit_cast<MissionTree>(test.mission_tree);
        mission.units = test.mission_data[0];
        mission.unit_count = test.mission_data[1];
        mission.rules = test.mission_data[2];
        mission.rule_count = test.mission_data[3];
        mission.features = test.mission_data[4];
        mission.feature_count = test.mission_data[5];
        const auto before = mission;
        oa_ref32 blocks[4]{};
        FreeBlocks free{blocks};

        struct Closing {
            KingdomsGame& game;
            Mission& mission;
            FreeBlocks& free;
            std::span<const ReleaseMissionCall> expected;
            bool leave_placements{};
            size_t current{};
            size_t released{};

            int64_t take(ReleaseMissionCalled kind) {
                while (released < free.count) {
                    const auto& call = expected[current++];
                    OA_CHECK(
                        call.called == release_mission_calls_discard ||
                        call.called == release_mission_calls_release
                    );
                    OA_CHECK(call.arguments[0].offset == free.slots[released++]);
                }
                const auto& call = expected[current++];
                OA_CHECK(call.called == kind);
                return call.arguments[0].offset;
            }
        };

        // Only the second recording forces leftover placements to exercise the fallback.
        // The fourth uses the same inputs and lets clear_placements empty all three lists.
        Closing closing{
            game,
            mission,
            free,
            calls(test, release_mission_calls),
            &test == &release_mission_cases[1]
        };

        MissionHooks hooks{};
        hooks.context = &closing;
        hooks.free_end_lists = [](void* context, oa_ref32 end) {
            auto& state = *static_cast<Closing*>(context);
            OA_CHECK(state.game.mission_end == end);
            OA_CHECK(state.take(release_mission_calls_end_lists) == end);
        };
        hooks.clear_placements = [](void* context, Mission& active) {
            auto& state = *static_cast<Closing*>(context);
            OA_CHECK(&active == &state.mission);
            OA_CHECK(state.game.mission_end == 0);
            OA_CHECK(state.take(release_mission_calls_placements) == 0);
            if (!state.leave_placements) {
                active.units = active.rules = active.features = 0;
                active.unit_count = active.rule_count = active.feature_count = 0;
            }
        };
        hooks.unmount = [](void* context, oa_ref32 archive) {
            OA_CHECK(
                static_cast<Closing*>(context)->take(release_mission_calls_unmount) == archive
            );
        };
        hooks.close_tree = [](void* context, MissionTree& tree) {
            auto& state = *static_cast<Closing*>(context);
            OA_CHECK(&tree == &state.mission.tree);
            OA_CHECK(state.take(release_mission_calls_close) == offsetof(Mission, tree));
            tree = {};
        };
        sim_release_mission_blocks(game, mission, free, hooks);
        OA_CHECK(closing.current == closing.expected.size());
        OA_CHECK(closing.released == free.count);
        check_bytes(test, release_mission_changes, release_mission_game, original, game);
        check_bytes(test, release_mission_changes, release_mission_mission, before, mission);
    }
    for (const auto& test : drop_mission_cases) {
        KingdomsGame game{};
        game.mission = address(test.game_active, after_game);
        const auto before = game;
        Mission mission{};
        oa_ref32 unused[1]{};
        FreeBlocks free{unused};
        MissionHooks hooks{};

        struct Release {
            KingdomsGame& game;
            FreeBlocks& free;
            oa_ref32 active{};
        } closing{game, free};

        hooks.context = &closing;
        hooks.clear_placements = [](void* context, Mission&) {
            auto& state = *static_cast<Release*>(context);
            OA_CHECK(state.free.count == 0);
            state.active = state.game.mission;
        };
        hooks.close_tree = [](void*, MissionTree& tree) { tree = {}; };
        sim_free_mission(game, mission, free, hooks);
        const auto expected = calls(test, drop_mission_calls);
        OA_CHECK(free.count == (expected.empty() ? 0u : 1u));
        if (!expected.empty()) {
            OA_CHECK(closing.active == address(expected.front().arguments[0], after_game));
            OA_CHECK(unused[0] == address(expected.back().arguments[0], after_game));
        }
        check_bytes(test, drop_mission_changes, drop_mission_game, before, game);
    }
}

struct Lobby {
    KingdomsGame game{};
    ai::knowledge::AiNameList names{};
    std::array<KingdomsPlayerInfo, 11> info{};
    std::array<uint32_t, 11> roster{};
    std::span<const StartCall> expected{};
    size_t cursor{};
    size_t lookups{};

    const StartCall& take(StartCalled kind) {
        OA_CHECK(cursor < expected.size());
        const auto& call = expected[cursor++];
        OA_CHECK(call.called == kind);
        return call;
    }

    static Lobby& get(void* context) { return *static_cast<Lobby*>(context); }
};

MatchHooks lobby_services(Lobby& lobby) {
    MatchHooks hooks{};
    hooks.context = &lobby;
    hooks.select_kind = [](void* context, int32_t kind) {
        OA_CHECK(Lobby::get(context).take(start_calls_kind).arguments[0].offset == kind);
    };
    hooks.player_info = [](void* context, oa_ref32 ref) -> KingdomsPlayerInfo& {
        auto& state = Lobby::get(context);
        if (state.lookups < 20)
            OA_CHECK(ref == state.lookups % 10 + 1);
        ++state.lookups;
        return state.info.at(ref - 1);
    };
    hooks.names.context = &lobby;
    hooks.names.variant = [](void* context) -> const char* {
        auto& state = Lobby::get(context);
        OA_CHECK(state.lookups == 20);
        OA_CHECK(state.take(start_calls_names).arguments[0].buffer == start_lobby);
        return nullptr;
    };
    hooks.names.build_path =
        [](void*, const char*, std::span<char> path, const char*, const char*, const char*) {
            path[0] = 0;
        };
    hooks.names.file.open_archived = [](void*, const char*) -> void* { return nullptr; };
    hooks.names.release = [](void*, data::tdf::reader::DefinitionDocument&) {};
    hooks.campaign = [](void* context, oa_ref32 mission, const char* name) {
        const auto& call = Lobby::get(context).take(start_calls_campaign);
        OA_CHECK(mission == call.arguments[0].offset);
        OA_CHECK(std::string_view(name).empty());
    };
    hooks.maps.context = &lobby;
    hooks.maps.list_map_files =
        [](void*, const char**, int32_t*, const char** second, int32_t* count, int32_t) {
            second[0] = "selected";
            *count = 1;
        };
    hooks.maps.open_listed_map = [](void* context, const char* name) {
        auto& state = Lobby::get(context);
        OA_CHECK(std::string_view(name) == "selected");
        OA_CHECK(state.game.mission == state.take(start_calls_map).arguments[0].offset);
    };
    hooks.maps.release_shared_text = [](void*, const char**) {};
    hooks.reset_roster = [](void* context) {
        auto& state = Lobby::get(context);
        OA_CHECK(state.game.player_count != 0);
        state.take(start_calls_reset);
    };
    hooks.player_colour = [](void* context, KingdomsPlayer& player, uint8_t colour) {
        auto& state = Lobby::get(context);
        const auto& call = state.take(start_calls_colour);
        OA_CHECK(&player == &state.game.players[state.game.local_seat]);
        OA_CHECK(
            call.arguments[0].offset ==
            static_cast<int64_t>(
                offsetof(KingdomsGame, players) + state.game.local_seat * sizeof(KingdomsPlayer)
            )
        );
        OA_CHECK(call.arguments[1].offset == colour);
        OA_CHECK(state.roster.back() != 0);
    };
    hooks.send_setup = [](void* context) {
        auto& state = Lobby::get(context);
        state.take(start_calls_send);
        OA_CHECK(std::ranges::all_of(state.roster, [](uint32_t value) { return value == 0; }));
    };
    return hooks;
}

void check_lobby() {
    for (const auto& test : start_cases) {
        Lobby state{};
        state.expected = calls(test, start_calls);
        state.game.mission = test.game_mission;
        state.game.local_seat = test.game_seat;
        state.game.player_count = test.game_count;
        state.roster = std::to_array(test.game_roster);
        const auto colours = {
            test.info_colour0,
            test.info_colour1,
            test.info_colour2,
            test.info_colour3,
            test.info_colour4,
            test.info_colour5,
            test.info_colour6,
            test.info_colour7,
            test.info_colour8,
            test.info_colour9,
            test.info_colour10
        };
        const auto flags = {
            test.info_options0,
            test.info_options1,
            test.info_options2,
            test.info_options3,
            test.info_options4,
            test.info_options5,
            test.info_options6,
            test.info_options7,
            test.info_options8,
            test.info_options9,
            test.info_options10
        };
        for (size_t i = 0; i < state.info.size(); ++i) {
            state.game.players[i].player_info = static_cast<oa_ref32>(i + 1);
            state.info[i].colour = colours.begin()[i];
            std::memcpy(state.info[i].block_after_unit_modulus_low, flags.begin() + i, 1);
        }
        LobbyFields controls{};
        controls.active = test.lobby_active;
        controls.delay = test.lobby_delay;
        std::memcpy(state.names.lobby_fields, &controls, sizeof controls);
        const auto before = state;
        uint32_t seed = 77;
        sim_open_match_kind(
            state.game, state.names, test.kind, state.roster, {}, seed, lobby_services(state)
        );
        OA_CHECK(state.cursor == state.expected.size());
        check_bytes(test, start_changes, start_info, before.info, state.info);
        check_bytes(test, start_changes, start_lobby, before.names, state.names);
        constexpr uint32_t roster_origin = 85820;
        check_bytes(test, start_changes, start_game, before.roster, state.roster, roster_origin);
        check_bytes(test, start_changes, start_game, before.game, state.game);
    }
}

#ifndef _WIN32
/// Checks the named failure on invalid engine storage or a missing owner.
void expect_failure(const char* reason, void (*operation)()) {
    int descriptors[2]{};
    if (pipe(descriptors) != 0) {
        OA_CHECK(false);
        return;
    }
    const pid_t child = fork();
    if (child == 0) {
        close(descriptors[0]);
        if (dup2(descriptors[1], STDERR_FILENO) >= 0)
            operation();
        _exit(1);
    }
    close(descriptors[1]);
    char message[256]{};
    const auto received = read(descriptors[0], message, sizeof message - 1);
    close(descriptors[0]);
    OA_CHECK(child > 0);
    if (child <= 0)
        return;
    int result{};
    OA_CHECK(waitpid(child, &result, 0) == child);
    OA_CHECK(WIFSIGNALED(result) && WTERMSIG(result) == SIGABRT);
    OA_CHECK(received > 0 && std::strstr(message, reason) != nullptr);
}

void check_bad_storage() {
    expect_failure("mission free blocks", [] {
        oa_ref32 blocks[2]{};
        FreeBlocks full{std::span(blocks).first(1), 1};
        StackAlloc stack{};
        stack.index = 105;
        sim_free_stack_blocks(stack, {}, full);
    });
    expect_failure("mission reference list", [] {
        oa_ref32 items[2] = {512, 713};
        oa_ref32 blocks[2]{};
        FreeBlocks free{blocks};
        StackAlloc stack{};
        stack.blocks = {32, 40, 40};
        sim_free_stack_blocks(stack, std::span(items).first(1), free);
    });
    expect_failure("destroy seat object", [] {
        oa_ref32 objects[1] = {123};
        SeatStore store{};
        store.table.seats[0].objects = {64, 68, 68};
        store.objects[0] = objects;
        FreeBlocks free{};
        sim_release_seat_slots(store, free, {});
    });
    expect_failure("local seat", [] {
        Lobby state{};
        state.game.local_seat = 11;
        for (uint32_t i = 0; i < 11; ++i)
            state.game.players[i].player_info = i + 1;
        state.expected = calls(start_cases[3], start_calls);
        uint32_t seed{};
        sim_open_match_kind(
            state.game, state.names, 3, state.roster, {}, seed, lobby_services(state)
        );
    });
}
#endif

// clang-format off
// Reference cases, generated: set zwkgkwvnwg, 7 cases. Do not edit by hand.
enum PruneSlotsBuffer : int8_t { prune_slots_game, prune_slots_manager, prune_slots_refs, prune_slots_objects, prune_slots_methods };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PruneSlotsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PruneSlotsCase {
    const char* name{};
    PruneSlotsRef game_layers{};
    PruneSlotsRef manager_begin{};
    PruneSlotsRef manager_end{};
    PruneSlotsRef manager_tail{};
    PruneSlotsRef manager_stop{};
    PruneSlotsRef refs_a{};
    PruneSlotsRef refs_b{};
    PruneSlotsRef refs_c{};
    PruneSlotsRef refs_d{};
    PruneSlotsRef objects_a{};
    PruneSlotsRef objects_b{};
    PruneSlotsRef objects_c{};
    PruneSlotsRef objects_d{};
    uint32_t methods_release{};
    uint32_t methods_step{};
    uint32_t methods_expired{};
    PruneSlotsRef world{};
    /// Index into prune_slots_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into prune_slots_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PruneSlotsCase prune_slots_cases[] = {
    {"empty", {prune_slots_manager, 0}, {prune_slots_refs, 0}, {prune_slots_refs, 0}, {prune_slots_refs, 12}, {prune_slots_refs, 12}, {prune_slots_objects, 0}, {prune_slots_objects, 4}, {prune_slots_objects, 8}, {prune_slots_objects, 12}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, 4259840u, 4259856u, 4259872u, {prune_slots_game, 0}, 0, 0, 0, 0},
    {"alive", {prune_slots_manager, 0}, {prune_slots_refs, 0}, {prune_slots_refs, 4}, {prune_slots_refs, 12}, {prune_slots_refs, 12}, {prune_slots_objects, 0}, {prune_slots_objects, 4}, {prune_slots_objects, 8}, {prune_slots_objects, 12}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, 4259840u, 4259856u, 4259872u, {prune_slots_game, 0}, 0, 0, 0, 2},
    {"remove", {prune_slots_manager, 0}, {prune_slots_refs, 0}, {prune_slots_refs, 4}, {prune_slots_refs, 12}, {prune_slots_refs, 12}, {prune_slots_objects, 0}, {prune_slots_objects, 4}, {prune_slots_objects, 8}, {prune_slots_objects, 12}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, 4259840u, 4259856u, 4259872u, {prune_slots_game, 0}, 0, 1, 2, 2},
    {"mixed", {prune_slots_manager, 0}, {prune_slots_refs, 0}, {prune_slots_refs, 12}, {prune_slots_refs, 12}, {prune_slots_refs, 16}, {prune_slots_objects, 0}, {prune_slots_objects, 4}, {prune_slots_objects, 8}, {prune_slots_objects, 12}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, 4259840u, 4259856u, 4259872u, {prune_slots_game, 0}, 1, 3, 4, 8},
    {"middle", {prune_slots_manager, 0}, {prune_slots_refs, 0}, {prune_slots_refs, 12}, {prune_slots_refs, 12}, {prune_slots_refs, 12}, {prune_slots_objects, 0}, {prune_slots_objects, 4}, {prune_slots_objects, 8}, {prune_slots_objects, 12}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, 4259840u, 4259856u, 4259872u, {prune_slots_game, 0}, 4, 2, 12, 6},
    {"last", {prune_slots_manager, 0}, {prune_slots_refs, 0}, {prune_slots_refs, 0}, {prune_slots_refs, 12}, {prune_slots_refs, 16}, {prune_slots_objects, 0}, {prune_slots_objects, 4}, {prune_slots_objects, 8}, {prune_slots_objects, 12}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, 4259840u, 4259856u, 4259872u, {prune_slots_game, 0}, 6, 1, 18, 2},
    {"all", {prune_slots_manager, 0}, {prune_slots_refs, 0}, {prune_slots_refs, 12}, {prune_slots_refs, 12}, {prune_slots_refs, 16}, {prune_slots_objects, 0}, {prune_slots_objects, 4}, {prune_slots_objects, 8}, {prune_slots_objects, 12}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, {prune_slots_methods, 0}, 4259840u, 4259856u, 4259872u, {prune_slots_game, 0}, 7, 4, 20, 8},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PruneSlotsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PruneSlotsChange prune_slots_changes[] = {
    {prune_slots_manager, 8, 0x00},
    {prune_slots_manager, 8, 0x04},
    {prune_slots_refs, 0, 0x04},
    {prune_slots_refs, 4, 0x08},
    {prune_slots_manager, 8, 0x08},
    {prune_slots_refs, 4, 0x08},
    {prune_slots_manager, 152, 0x0c},
    {prune_slots_manager, 8, 0x00},
    {prune_slots_manager, 152, 0x0c},
    {prune_slots_refs, 0, 0x08},
    {prune_slots_refs, 4, 0x08},
};
enum PruneSlotsCalled : uint8_t { prune_slots_calls_release, prune_slots_calls_step, prune_slots_calls_expired };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PruneSlotsCall {
    PruneSlotsCalled called{};
    uint8_t argument_count{};
    PruneSlotsRef arguments[2]{};
    PruneSlotsRef result{};
};
inline constexpr PruneSlotsCall prune_slots_calls[] = {
    {prune_slots_calls_expired, 1, {{prune_slots_objects, 0}}, {-1, 0}},
    {prune_slots_calls_step, 1, {{prune_slots_objects, 0}}, {-1, 0}},
    {prune_slots_calls_expired, 1, {{prune_slots_objects, 0}}, {-1, 1}},
    {prune_slots_calls_release, 2, {{prune_slots_objects, 0}, {-1, 1}}, {-1, 0}},
    {prune_slots_calls_expired, 1, {{prune_slots_objects, 0}}, {-1, 1}},
    {prune_slots_calls_release, 2, {{prune_slots_objects, 0}, {-1, 1}}, {-1, 0}},
    {prune_slots_calls_expired, 1, {{prune_slots_objects, 4}}, {-1, 0}},
    {prune_slots_calls_step, 1, {{prune_slots_objects, 4}}, {-1, 0}},
    {prune_slots_calls_expired, 1, {{prune_slots_objects, 8}}, {-1, 2}},
    {prune_slots_calls_release, 2, {{prune_slots_objects, 8}, {-1, 1}}, {-1, 0}},
    {prune_slots_calls_expired, 1, {{prune_slots_objects, 12}}, {-1, 0}},
    {prune_slots_calls_step, 1, {{prune_slots_objects, 12}}, {-1, 0}},
    {prune_slots_calls_expired, 1, {{prune_slots_objects, 0}}, {-1, 0}},
    {prune_slots_calls_step, 1, {{prune_slots_objects, 0}}, {-1, 0}},
    {prune_slots_calls_expired, 1, {{prune_slots_objects, 4}}, {-1, 1}},
    {prune_slots_calls_release, 2, {{prune_slots_objects, 4}, {-1, 1}}, {-1, 0}},
    {prune_slots_calls_expired, 1, {{prune_slots_objects, 8}}, {-1, 0}},
    {prune_slots_calls_step, 1, {{prune_slots_objects, 8}}, {-1, 0}},
    {prune_slots_calls_expired, 1, {{prune_slots_objects, 12}}, {-1, 1}},
    {prune_slots_calls_release, 2, {{prune_slots_objects, 12}, {-1, 1}}, {-1, 0}},
    {prune_slots_calls_expired, 1, {{prune_slots_objects, 0}}, {-1, 2}},
    {prune_slots_calls_release, 2, {{prune_slots_objects, 0}, {-1, 1}}, {-1, 0}},
    {prune_slots_calls_expired, 1, {{prune_slots_objects, 4}}, {-1, 3}},
    {prune_slots_calls_release, 2, {{prune_slots_objects, 4}, {-1, 1}}, {-1, 0}},
    {prune_slots_calls_expired, 1, {{prune_slots_objects, 8}}, {-1, 4}},
    {prune_slots_calls_release, 2, {{prune_slots_objects, 8}, {-1, 1}}, {-1, 0}},
    {prune_slots_calls_expired, 1, {{prune_slots_objects, 12}}, {-1, 5}},
    {prune_slots_calls_release, 2, {{prune_slots_objects, 12}, {-1, 1}}, {-1, 0}},
};
// End of reference cases zwkgkwvnwg.
// clang-format on

void check_pruning(const PruneSlotsCase& row) {
    KingdomsGame game{};
    game.seat_objects = 1;
    SeatStore store{};
    auto& first = store.table.seats[0].objects;
    auto& last = store.table.seats[OA_KINGDOMS_PLAYER_COUNT - 1].objects;
    first.begin = static_cast<uint32_t>(row.manager_begin.offset);
    first.end = static_cast<uint32_t>(row.manager_end.offset);
    last.begin = static_cast<uint32_t>(row.manager_tail.offset);
    last.end = static_cast<uint32_t>(row.manager_stop.offset);
    std::array<oa_ref32, 4> objects{1, 2, 3, 4};
    store.objects[0] = std::span{objects}.first(3);
    store.objects[OA_KINGDOMS_PLAYER_COUNT - 1] = std::span{objects}.last(1);
    auto expected = store.table;
    std::array<uint32_t, 4> refs{
        static_cast<uint32_t>(row.refs_a.offset),
        static_cast<uint32_t>(row.refs_b.offset),
        static_cast<uint32_t>(row.refs_c.offset),
        static_cast<uint32_t>(row.refs_d.offset)
    };
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& c = prune_slots_changes[row.first_change + i];
        auto* target = c.buffer == prune_slots_manager ? reinterpret_cast<uint8_t*>(&expected)
                                                       : reinterpret_cast<uint8_t*>(refs.data());
        target[c.offset] = c.value;
    }

    struct Log {
        uint32_t index, end;

        int32_t check(PruneSlotsCalled type, oa_ref32 item, uint32_t flag = 0) {
            OA_CHECK(index < end);
            if (index >= end)
                return 0;
            const auto& event = prune_slots_calls[index++];
            OA_CHECK(event.called == type);
            OA_CHECK(event.arguments[0].buffer == prune_slots_objects);
            OA_CHECK(event.arguments[0].offset == (item - 1) * 4u);
            if (event.argument_count == 2)
                OA_CHECK(event.arguments[1].offset == flag);
            return static_cast<int32_t>(event.result.offset);
        }
    } log{row.first_call, row.first_call + row.call_count};

    EffectSteps hooks{};
    hooks.lifetime.context = &log;
    hooks.lifetime.destroy = [](void* context, oa_ref32 item, uint32_t flag) {
        static_cast<Log*>(context)->check(prune_slots_calls_release, item, flag);
    };
    hooks.advance = [](void* context, oa_ref32 item) {
        static_cast<Log*>(context)->check(prune_slots_calls_step, item);
    };
    hooks.expired = [](void* context, oa_ref32 item) {
        return static_cast<Log*>(context)->check(prune_slots_calls_expired, item);
    };
    render_forward_effect_prune(game, store, hooks);
    OA_CHECK(log.index == log.end);
    OA_CHECK(!std::memcmp(&store.table, &expected, sizeof(expected)));
    for (size_t i = 0; i < refs.size(); ++i)
        OA_CHECK((objects[i] - 1) * 4u == refs[i]);
}
} // namespace

int main() {
    for (const auto& row : prune_slots_cases)
        check_pruning(row);
    check_tables();
    check_release_order();
    check_stacks();
    check_shuffle();
    check_forward();
    check_commands();
    check_mission_release();
    check_lobby();
#ifndef _WIN32
    check_bad_storage();
#endif
    const auto pending = not_implemented_routines();
    OA_CHECK(pending.size() == 1);
    OA_CHECK(pending.front() == "campaign_load_session_state");
    return oa::test::check_exit_status();
}
