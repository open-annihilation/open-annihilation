// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Orders and flying goals sharing a watched unit's callback list.
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/orders/order_text.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim::orders;

// Reference cases, generated: set zkgrmkktyp, 11 cases. Do not edit by hand.
enum MixedUnlinkBuffer : int8_t {
    mixed_unlink_actor,
    mixed_unlink_other,
    mixed_unlink_a,
    mixed_unlink_b,
    mixed_unlink_c,
    mixed_unlink_d,
    mixed_unlink_watcha,
    mixed_unlink_watchc,
    mixed_unlink_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MixedUnlinkRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MixedUnlinkCase {
    const char* name{};
    MixedUnlinkRef link{};
    MixedUnlinkRef actor_head{};
    MixedUnlinkRef other_head{};
    uint32_t other_flags{};
    MixedUnlinkRef a_unit{};
    MixedUnlinkRef a_next{};
    MixedUnlinkRef a_object{};
    MixedUnlinkRef b_unit{};
    MixedUnlinkRef b_next{};
    MixedUnlinkRef b_object{};
    MixedUnlinkRef c_unit{};
    MixedUnlinkRef c_next{};
    MixedUnlinkRef c_object{};
    MixedUnlinkRef d_unit{};
    MixedUnlinkRef d_next{};
    MixedUnlinkRef d_object{};
    MixedUnlinkRef watcha_table{};
    MixedUnlinkRef watchc_table{};
    /// Index into mixed_unlink_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr MixedUnlinkCase mixed_unlink_cases[] = {
    {" unlink", {mixed_unlink_b, 0},
     {-1, 0},   {-1, 0},
     16777216u, {-1, 0},
     {-1, 0},   {mixed_unlink_watcha, 0},
     {-1, 0},   {-1, 0},
     {-1, 0},   {-1, 0},
     {-1, 0},   {mixed_unlink_watchc, 0},
     {-1, 0},   {-1, 0},
     {-1, 0},   {-1, 0},
     {-1, 0},   0,
     0},
    {"b unlink",
     {mixed_unlink_b, 0},
     {mixed_unlink_b, 0},
     {-1, 0},
     16777216u,
     {-1, 0},
     {-1, 0},
     {mixed_unlink_watcha, 0},
     {mixed_unlink_actor, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {mixed_unlink_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     4},
    {"bac unlink",
     {mixed_unlink_b, 0},
     {mixed_unlink_b, 0},
     {-1, 0},
     16777216u,
     {mixed_unlink_actor, 0},
     {mixed_unlink_c, 0},
     {mixed_unlink_watcha, 0},
     {mixed_unlink_actor, 0},
     {mixed_unlink_a, 0},
     {-1, 0},
     {mixed_unlink_actor, 0},
     {-1, 0},
     {mixed_unlink_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     5},
    {"abc unlink",
     {mixed_unlink_b, 0},
     {mixed_unlink_a, 0},
     {-1, 0},
     16777216u,
     {mixed_unlink_actor, 0},
     {mixed_unlink_b, 0},
     {mixed_unlink_watcha, 0},
     {mixed_unlink_actor, 0},
     {mixed_unlink_c, 0},
     {-1, 0},
     {mixed_unlink_actor, 0},
     {-1, 0},
     {mixed_unlink_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     9,
     5},
    {"acb unlink",
     {mixed_unlink_b, 0},
     {mixed_unlink_a, 0},
     {-1, 0},
     16777216u,
     {mixed_unlink_actor, 0},
     {mixed_unlink_c, 0},
     {mixed_unlink_watcha, 0},
     {mixed_unlink_actor, 0},
     {-1, 0},
     {-1, 0},
     {mixed_unlink_actor, 0},
     {mixed_unlink_b, 0},
     {mixed_unlink_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     14,
     4},
    {"dbac unlink",
     {mixed_unlink_b, 0},
     {mixed_unlink_d, 0},
     {-1, 0},
     16777216u,
     {mixed_unlink_actor, 0},
     {mixed_unlink_c, 0},
     {mixed_unlink_watcha, 0},
     {mixed_unlink_actor, 0},
     {mixed_unlink_a, 0},
     {-1, 0},
     {mixed_unlink_actor, 0},
     {-1, 0},
     {mixed_unlink_watchc, 0},
     {mixed_unlink_actor, 0},
     {mixed_unlink_b, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     18,
     5},
    {"abdc unlink",
     {mixed_unlink_b, 0},
     {mixed_unlink_a, 0},
     {-1, 0},
     16777216u,
     {mixed_unlink_actor, 0},
     {mixed_unlink_b, 0},
     {mixed_unlink_watcha, 0},
     {mixed_unlink_actor, 0},
     {mixed_unlink_d, 0},
     {-1, 0},
     {mixed_unlink_actor, 0},
     {-1, 0},
     {mixed_unlink_watchc, 0},
     {mixed_unlink_actor, 0},
     {mixed_unlink_c, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     23,
     5},
    {"adbc unlink",
     {mixed_unlink_b, 0},
     {mixed_unlink_a, 0},
     {-1, 0},
     16777216u,
     {mixed_unlink_actor, 0},
     {mixed_unlink_d, 0},
     {mixed_unlink_watcha, 0},
     {mixed_unlink_actor, 0},
     {mixed_unlink_c, 0},
     {-1, 0},
     {mixed_unlink_actor, 0},
     {-1, 0},
     {mixed_unlink_watchc, 0},
     {mixed_unlink_actor, 0},
     {mixed_unlink_b, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     28,
     5},
    {"acdb unlink",
     {mixed_unlink_b, 0},
     {mixed_unlink_a, 0},
     {-1, 0},
     16777216u,
     {mixed_unlink_actor, 0},
     {mixed_unlink_c, 0},
     {mixed_unlink_watcha, 0},
     {mixed_unlink_actor, 0},
     {-1, 0},
     {-1, 0},
     {mixed_unlink_actor, 0},
     {mixed_unlink_d, 0},
     {mixed_unlink_watchc, 0},
     {mixed_unlink_actor, 0},
     {mixed_unlink_b, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     33,
     4},
    {"ac missing",
     {mixed_unlink_b, 0},
     {mixed_unlink_a, 0},
     {-1, 0},
     16777216u,
     {mixed_unlink_actor, 0},
     {mixed_unlink_c, 0},
     {mixed_unlink_watcha, 0},
     {mixed_unlink_actor, 0},
     {mixed_unlink_c, 0},
     {-1, 0},
     {mixed_unlink_actor, 0},
     {-1, 0},
     {mixed_unlink_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     37,
     4},
    {"ac no unit",
     {mixed_unlink_b, 0},
     {mixed_unlink_a, 0},
     {-1, 0},
     16777216u,
     {mixed_unlink_actor, 0},
     {mixed_unlink_c, 0},
     {mixed_unlink_watcha, 0},
     {-1, 0},
     {mixed_unlink_c, 0},
     {-1, 0},
     {mixed_unlink_actor, 0},
     {-1, 0},
     {mixed_unlink_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     41,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MixedUnlinkChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MixedUnlinkChange mixed_unlink_changes[] = {
    {mixed_unlink_actor, 197, 0x00}, {mixed_unlink_actor, 199, 0x00}, {mixed_unlink_b, 5, 0x00},
    {mixed_unlink_b, 7, 0x00},       {mixed_unlink_actor, 197, 0x14}, {mixed_unlink_b, 5, 0x00},
    {mixed_unlink_b, 7, 0x00},       {mixed_unlink_b, 9, 0x00},       {mixed_unlink_b, 11, 0x00},
    {mixed_unlink_a, 9, 0x16},       {mixed_unlink_b, 5, 0x00},       {mixed_unlink_b, 7, 0x00},
    {mixed_unlink_b, 9, 0x00},       {mixed_unlink_b, 11, 0x00},      {mixed_unlink_b, 5, 0x00},
    {mixed_unlink_b, 7, 0x00},       {mixed_unlink_c, 9, 0x00},       {mixed_unlink_c, 11, 0x00},
    {mixed_unlink_b, 5, 0x00},       {mixed_unlink_b, 7, 0x00},       {mixed_unlink_b, 9, 0x00},
    {mixed_unlink_b, 11, 0x00},      {mixed_unlink_d, 9, 0x14},       {mixed_unlink_a, 9, 0x17},
    {mixed_unlink_b, 5, 0x00},       {mixed_unlink_b, 7, 0x00},       {mixed_unlink_b, 9, 0x00},
    {mixed_unlink_b, 11, 0x00},      {mixed_unlink_b, 5, 0x00},       {mixed_unlink_b, 7, 0x00},
    {mixed_unlink_b, 9, 0x00},       {mixed_unlink_b, 11, 0x00},      {mixed_unlink_d, 9, 0x16},
    {mixed_unlink_b, 5, 0x00},       {mixed_unlink_b, 7, 0x00},       {mixed_unlink_d, 9, 0x00},
    {mixed_unlink_d, 11, 0x00},      {mixed_unlink_b, 5, 0x00},       {mixed_unlink_b, 7, 0x00},
    {mixed_unlink_b, 9, 0x00},       {mixed_unlink_b, 11, 0x00},
};

// End of reference cases zkgrmkktyp.
// Reference cases, generated: set wnwswzjvph, 16 cases. Do not edit by hand.
enum MixedRebindBuffer : int8_t {
    mixed_rebind_actor,
    mixed_rebind_other,
    mixed_rebind_a,
    mixed_rebind_b,
    mixed_rebind_c,
    mixed_rebind_d,
    mixed_rebind_watcha,
    mixed_rebind_watchc,
    mixed_rebind_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MixedRebindRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MixedRebindCase {
    const char* name{};
    MixedRebindRef link{};
    MixedRebindRef target{};
    MixedRebindRef actor_head{};
    uint32_t actor_flags{};
    MixedRebindRef other_head{};
    uint32_t other_flags{};
    MixedRebindRef a_unit{};
    MixedRebindRef a_next{};
    MixedRebindRef a_object{};
    MixedRebindRef b_unit{};
    MixedRebindRef b_next{};
    MixedRebindRef b_object{};
    MixedRebindRef c_unit{};
    MixedRebindRef c_next{};
    MixedRebindRef c_object{};
    MixedRebindRef d_unit{};
    MixedRebindRef d_next{};
    MixedRebindRef d_object{};
    MixedRebindRef watcha_table{};
    MixedRebindRef watchc_table{};
    /// Index into mixed_rebind_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr MixedRebindCase mixed_rebind_cases[] = {
    {" rebind",
     {mixed_rebind_b, 0},
     {mixed_rebind_other, 0},
     {-1, 0},
     0u,
     {-1, 0},
     16777216u,
     {-1, 0},
     {-1, 0},
     {mixed_rebind_watcha, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {mixed_rebind_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     4},
    {"b rebind",
     {mixed_rebind_b, 0},
     {mixed_rebind_other, 0},
     {mixed_rebind_b, 0},
     0u,
     {-1, 0},
     16777216u,
     {-1, 0},
     {-1, 0},
     {mixed_rebind_watcha, 0},
     {mixed_rebind_actor, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {mixed_rebind_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     5},
    {"bac rebind",
     {mixed_rebind_b, 0},
     {mixed_rebind_other, 0},
     {mixed_rebind_b, 0},
     0u,
     {-1, 0},
     16777216u,
     {mixed_rebind_actor, 0},
     {mixed_rebind_c, 0},
     {mixed_rebind_watcha, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_a, 0},
     {-1, 0},
     {mixed_rebind_actor, 0},
     {-1, 0},
     {mixed_rebind_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     9,
     6},
    {"abc rebind",
     {mixed_rebind_b, 0},
     {mixed_rebind_other, 0},
     {mixed_rebind_a, 0},
     0u,
     {-1, 0},
     16777216u,
     {mixed_rebind_actor, 0},
     {mixed_rebind_b, 0},
     {mixed_rebind_watcha, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_c, 0},
     {-1, 0},
     {mixed_rebind_actor, 0},
     {-1, 0},
     {mixed_rebind_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     15,
     6},
    {"acb rebind",
     {mixed_rebind_b, 0},
     {mixed_rebind_other, 0},
     {mixed_rebind_a, 0},
     0u,
     {-1, 0},
     16777216u,
     {mixed_rebind_actor, 0},
     {mixed_rebind_c, 0},
     {mixed_rebind_watcha, 0},
     {mixed_rebind_actor, 0},
     {-1, 0},
     {-1, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_b, 0},
     {mixed_rebind_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     21,
     5},
    {"dbac rebind",
     {mixed_rebind_b, 0},
     {mixed_rebind_other, 0},
     {mixed_rebind_d, 0},
     0u,
     {-1, 0},
     16777216u,
     {mixed_rebind_actor, 0},
     {mixed_rebind_c, 0},
     {mixed_rebind_watcha, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_a, 0},
     {-1, 0},
     {mixed_rebind_actor, 0},
     {-1, 0},
     {mixed_rebind_watchc, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_b, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     26,
     6},
    {"abdc rebind",
     {mixed_rebind_b, 0},
     {mixed_rebind_other, 0},
     {mixed_rebind_a, 0},
     0u,
     {-1, 0},
     16777216u,
     {mixed_rebind_actor, 0},
     {mixed_rebind_b, 0},
     {mixed_rebind_watcha, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_d, 0},
     {-1, 0},
     {mixed_rebind_actor, 0},
     {-1, 0},
     {mixed_rebind_watchc, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_c, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     32,
     6},
    {"adbc rebind",
     {mixed_rebind_b, 0},
     {mixed_rebind_other, 0},
     {mixed_rebind_a, 0},
     0u,
     {-1, 0},
     16777216u,
     {mixed_rebind_actor, 0},
     {mixed_rebind_d, 0},
     {mixed_rebind_watcha, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_c, 0},
     {-1, 0},
     {mixed_rebind_actor, 0},
     {-1, 0},
     {mixed_rebind_watchc, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_b, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     38,
     6},
    {"acdb rebind",
     {mixed_rebind_b, 0},
     {mixed_rebind_other, 0},
     {mixed_rebind_a, 0},
     0u,
     {-1, 0},
     16777216u,
     {mixed_rebind_actor, 0},
     {mixed_rebind_c, 0},
     {mixed_rebind_watcha, 0},
     {mixed_rebind_actor, 0},
     {-1, 0},
     {-1, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_d, 0},
     {mixed_rebind_watchc, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_b, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     44,
     5},
    {"abc rebind same",
     {mixed_rebind_b, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_a, 0},
     16777216u,
     {-1, 0},
     16777216u,
     {mixed_rebind_actor, 0},
     {mixed_rebind_b, 0},
     {mixed_rebind_watcha, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_c, 0},
     {-1, 0},
     {mixed_rebind_actor, 0},
     {-1, 0},
     {mixed_rebind_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     49,
     3},
    {"dbc rebind null",
     {mixed_rebind_b, 0},
     {-1, 0},
     {mixed_rebind_d, 0},
     0u,
     {-1, 0},
     16777216u,
     {-1, 0},
     {-1, 0},
     {mixed_rebind_watcha, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_c, 0},
     {-1, 0},
     {mixed_rebind_actor, 0},
     {-1, 0},
     {mixed_rebind_watchc, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_b, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     52,
     5},
    {"abc rebind held",
     {mixed_rebind_b, 0},
     {mixed_rebind_other, 0},
     {mixed_rebind_a, 0},
     0u,
     {-1, 0},
     16781312u,
     {mixed_rebind_actor, 0},
     {mixed_rebind_b, 0},
     {mixed_rebind_watcha, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_c, 0},
     {-1, 0},
     {mixed_rebind_actor, 0},
     {-1, 0},
     {mixed_rebind_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     57,
     5},
    {"abc rebind dead",
     {mixed_rebind_b, 0},
     {mixed_rebind_other, 0},
     {mixed_rebind_a, 0},
     0u,
     {-1, 0},
     0u,
     {mixed_rebind_actor, 0},
     {mixed_rebind_b, 0},
     {mixed_rebind_watcha, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_c, 0},
     {-1, 0},
     {mixed_rebind_actor, 0},
     {-1, 0},
     {mixed_rebind_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     62,
     5},
    {"dbac rebind order",
     {mixed_rebind_a, 0},
     {mixed_rebind_other, 0},
     {mixed_rebind_d, 0},
     0u,
     {-1, 0},
     16777216u,
     {mixed_rebind_actor, 0},
     {mixed_rebind_c, 0},
     {mixed_rebind_watcha, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_a, 0},
     {-1, 0},
     {mixed_rebind_actor, 0},
     {-1, 0},
     {mixed_rebind_watchc, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_b, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     67,
     6},
    {"abdc rebind order",
     {mixed_rebind_a, 0},
     {mixed_rebind_other, 0},
     {mixed_rebind_a, 0},
     0u,
     {-1, 0},
     16777216u,
     {mixed_rebind_actor, 0},
     {mixed_rebind_b, 0},
     {mixed_rebind_watcha, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_d, 0},
     {-1, 0},
     {mixed_rebind_actor, 0},
     {-1, 0},
     {mixed_rebind_watchc, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_c, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     73,
     6},
    {"acdb rebind order",
     {mixed_rebind_a, 0},
     {mixed_rebind_other, 0},
     {mixed_rebind_a, 0},
     0u,
     {-1, 0},
     16777216u,
     {mixed_rebind_actor, 0},
     {mixed_rebind_c, 0},
     {mixed_rebind_watcha, 0},
     {mixed_rebind_actor, 0},
     {-1, 0},
     {-1, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_d, 0},
     {mixed_rebind_watchc, 0},
     {mixed_rebind_actor, 0},
     {mixed_rebind_b, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     79,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MixedRebindChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MixedRebindChange mixed_rebind_changes[] = {
    {mixed_rebind_other, 197, 0x15}, {mixed_rebind_other, 199, 0x38},
    {mixed_rebind_b, 5, 0x12},       {mixed_rebind_b, 7, 0x38},
    {mixed_rebind_actor, 197, 0x00}, {mixed_rebind_actor, 199, 0x00},
    {mixed_rebind_other, 197, 0x15}, {mixed_rebind_other, 199, 0x38},
    {mixed_rebind_b, 5, 0x12},       {mixed_rebind_actor, 197, 0x14},
    {mixed_rebind_other, 197, 0x15}, {mixed_rebind_other, 199, 0x38},
    {mixed_rebind_b, 5, 0x12},       {mixed_rebind_b, 9, 0x00},
    {mixed_rebind_b, 11, 0x00},      {mixed_rebind_other, 197, 0x15},
    {mixed_rebind_other, 199, 0x38}, {mixed_rebind_a, 9, 0x16},
    {mixed_rebind_b, 5, 0x12},       {mixed_rebind_b, 9, 0x00},
    {mixed_rebind_b, 11, 0x00},      {mixed_rebind_other, 197, 0x15},
    {mixed_rebind_other, 199, 0x38}, {mixed_rebind_b, 5, 0x12},
    {mixed_rebind_c, 9, 0x00},       {mixed_rebind_c, 11, 0x00},
    {mixed_rebind_other, 197, 0x15}, {mixed_rebind_other, 199, 0x38},
    {mixed_rebind_b, 5, 0x12},       {mixed_rebind_b, 9, 0x00},
    {mixed_rebind_b, 11, 0x00},      {mixed_rebind_d, 9, 0x14},
    {mixed_rebind_other, 197, 0x15}, {mixed_rebind_other, 199, 0x38},
    {mixed_rebind_a, 9, 0x17},       {mixed_rebind_b, 5, 0x12},
    {mixed_rebind_b, 9, 0x00},       {mixed_rebind_b, 11, 0x00},
    {mixed_rebind_other, 197, 0x15}, {mixed_rebind_other, 199, 0x38},
    {mixed_rebind_b, 5, 0x12},       {mixed_rebind_b, 9, 0x00},
    {mixed_rebind_b, 11, 0x00},      {mixed_rebind_d, 9, 0x16},
    {mixed_rebind_other, 197, 0x15}, {mixed_rebind_other, 199, 0x38},
    {mixed_rebind_b, 5, 0x12},       {mixed_rebind_d, 9, 0x00},
    {mixed_rebind_d, 11, 0x00},      {mixed_rebind_actor, 197, 0x15},
    {mixed_rebind_a, 9, 0x16},       {mixed_rebind_b, 9, 0x14},
    {mixed_rebind_b, 5, 0x00},       {mixed_rebind_b, 7, 0x00},
    {mixed_rebind_b, 9, 0x00},       {mixed_rebind_b, 11, 0x00},
    {mixed_rebind_d, 9, 0x16},       {mixed_rebind_a, 9, 0x16},
    {mixed_rebind_b, 5, 0x00},       {mixed_rebind_b, 7, 0x00},
    {mixed_rebind_b, 9, 0x00},       {mixed_rebind_b, 11, 0x00},
    {mixed_rebind_a, 9, 0x16},       {mixed_rebind_b, 5, 0x00},
    {mixed_rebind_b, 7, 0x00},       {mixed_rebind_b, 9, 0x00},
    {mixed_rebind_b, 11, 0x00},      {mixed_rebind_other, 197, 0x14},
    {mixed_rebind_other, 199, 0x38}, {mixed_rebind_a, 5, 0x12},
    {mixed_rebind_a, 9, 0x00},       {mixed_rebind_a, 11, 0x00},
    {mixed_rebind_b, 9, 0x16},       {mixed_rebind_actor, 197, 0x15},
    {mixed_rebind_other, 197, 0x14}, {mixed_rebind_other, 199, 0x38},
    {mixed_rebind_a, 5, 0x12},       {mixed_rebind_a, 9, 0x00},
    {mixed_rebind_a, 11, 0x00},      {mixed_rebind_actor, 197, 0x16},
    {mixed_rebind_other, 197, 0x14}, {mixed_rebind_other, 199, 0x38},
    {mixed_rebind_a, 5, 0x12},       {mixed_rebind_a, 9, 0x00},
    {mixed_rebind_a, 11, 0x00},
};

// End of reference cases wnwswzjvph.
// Reference cases, generated: set mzzjnsjjhw, 9 cases. Do not edit by hand.
enum MixedNotifyBuffer : int8_t {
    mixed_notify_actor,
    mixed_notify_other,
    mixed_notify_a,
    mixed_notify_b,
    mixed_notify_c,
    mixed_notify_d,
    mixed_notify_watcha,
    mixed_notify_watchc,
    mixed_notify_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MixedNotifyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MixedNotifyCase {
    const char* name{};
    MixedNotifyRef owner{};
    int32_t code{};
    MixedNotifyRef actor_head{};
    MixedNotifyRef other_head{};
    uint32_t other_flags{};
    MixedNotifyRef a_unit{};
    MixedNotifyRef a_next{};
    MixedNotifyRef a_object{};
    MixedNotifyRef b_unit{};
    MixedNotifyRef b_next{};
    MixedNotifyRef b_object{};
    MixedNotifyRef c_unit{};
    MixedNotifyRef c_next{};
    MixedNotifyRef c_object{};
    MixedNotifyRef d_unit{};
    MixedNotifyRef d_next{};
    MixedNotifyRef d_object{};
    MixedNotifyRef watcha_table{};
    MixedNotifyRef watchc_table{};
    /// Index into mixed_notify_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MixedNotifyCase mixed_notify_cases[] = {
    {" notify",
     {mixed_notify_actor, 0},
     32,
     {-1, 0},
     {-1, 0},
     16777216u,
     {-1, 0},
     {-1, 0},
     {mixed_notify_watcha, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {mixed_notify_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {mixed_notify_table, 0},
     {mixed_notify_table, 0},
     0,
     0},
    {"b notify",
     {mixed_notify_actor, 0},
     32,
     {mixed_notify_b, 0},
     {-1, 0},
     16777216u,
     {-1, 0},
     {-1, 0},
     {mixed_notify_watcha, 0},
     {mixed_notify_actor, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {mixed_notify_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {mixed_notify_table, 0},
     {mixed_notify_table, 0},
     0,
     0},
    {"bac notify",
     {mixed_notify_actor, 0},
     32,
     {mixed_notify_b, 0},
     {-1, 0},
     16777216u,
     {mixed_notify_actor, 0},
     {mixed_notify_c, 0},
     {mixed_notify_watcha, 0},
     {mixed_notify_actor, 0},
     {mixed_notify_a, 0},
     {-1, 0},
     {mixed_notify_actor, 0},
     {-1, 0},
     {mixed_notify_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {mixed_notify_table, 0},
     {mixed_notify_table, 0},
     0,
     2},
    {"abc notify",
     {mixed_notify_actor, 0},
     32,
     {mixed_notify_a, 0},
     {-1, 0},
     16777216u,
     {mixed_notify_actor, 0},
     {mixed_notify_b, 0},
     {mixed_notify_watcha, 0},
     {mixed_notify_actor, 0},
     {mixed_notify_c, 0},
     {-1, 0},
     {mixed_notify_actor, 0},
     {-1, 0},
     {mixed_notify_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {mixed_notify_table, 0},
     {mixed_notify_table, 0},
     2,
     2},
    {"acb notify",
     {mixed_notify_actor, 0},
     32,
     {mixed_notify_a, 0},
     {-1, 0},
     16777216u,
     {mixed_notify_actor, 0},
     {mixed_notify_c, 0},
     {mixed_notify_watcha, 0},
     {mixed_notify_actor, 0},
     {-1, 0},
     {-1, 0},
     {mixed_notify_actor, 0},
     {mixed_notify_b, 0},
     {mixed_notify_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {mixed_notify_table, 0},
     {mixed_notify_table, 0},
     4,
     2},
    {"dbac notify",
     {mixed_notify_actor, 0},
     32,
     {mixed_notify_d, 0},
     {-1, 0},
     16777216u,
     {mixed_notify_actor, 0},
     {mixed_notify_c, 0},
     {mixed_notify_watcha, 0},
     {mixed_notify_actor, 0},
     {mixed_notify_a, 0},
     {-1, 0},
     {mixed_notify_actor, 0},
     {-1, 0},
     {mixed_notify_watchc, 0},
     {mixed_notify_actor, 0},
     {mixed_notify_b, 0},
     {-1, 0},
     {mixed_notify_table, 0},
     {mixed_notify_table, 0},
     6,
     2},
    {"abdc notify",
     {mixed_notify_actor, 0},
     32,
     {mixed_notify_a, 0},
     {-1, 0},
     16777216u,
     {mixed_notify_actor, 0},
     {mixed_notify_b, 0},
     {mixed_notify_watcha, 0},
     {mixed_notify_actor, 0},
     {mixed_notify_d, 0},
     {-1, 0},
     {mixed_notify_actor, 0},
     {-1, 0},
     {mixed_notify_watchc, 0},
     {mixed_notify_actor, 0},
     {mixed_notify_c, 0},
     {-1, 0},
     {mixed_notify_table, 0},
     {mixed_notify_table, 0},
     8,
     2},
    {"adbc notify",
     {mixed_notify_actor, 0},
     32,
     {mixed_notify_a, 0},
     {-1, 0},
     16777216u,
     {mixed_notify_actor, 0},
     {mixed_notify_d, 0},
     {mixed_notify_watcha, 0},
     {mixed_notify_actor, 0},
     {mixed_notify_c, 0},
     {-1, 0},
     {mixed_notify_actor, 0},
     {-1, 0},
     {mixed_notify_watchc, 0},
     {mixed_notify_actor, 0},
     {mixed_notify_b, 0},
     {-1, 0},
     {mixed_notify_table, 0},
     {mixed_notify_table, 0},
     10,
     2},
    {"acdb notify",
     {mixed_notify_actor, 0},
     32,
     {mixed_notify_a, 0},
     {-1, 0},
     16777216u,
     {mixed_notify_actor, 0},
     {mixed_notify_c, 0},
     {mixed_notify_watcha, 0},
     {mixed_notify_actor, 0},
     {-1, 0},
     {-1, 0},
     {mixed_notify_actor, 0},
     {mixed_notify_d, 0},
     {mixed_notify_watchc, 0},
     {mixed_notify_actor, 0},
     {mixed_notify_b, 0},
     {-1, 0},
     {mixed_notify_table, 0},
     {mixed_notify_table, 0},
     12,
     2},
};

enum MixedNotifyCalled : uint8_t { mixed_notify_calls_event };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MixedNotifyCall {
    MixedNotifyCalled called{};
    uint8_t argument_count{};
    MixedNotifyRef arguments[2]{};
    MixedNotifyRef result{};
};

inline constexpr MixedNotifyCall mixed_notify_calls[] = {
    {mixed_notify_calls_event, 2, {{mixed_notify_watcha, 0}, {-1, 32}}, {-1, 0}},
    {mixed_notify_calls_event, 2, {{mixed_notify_watchc, 0}, {-1, 32}}, {-1, 0}},
    {mixed_notify_calls_event, 2, {{mixed_notify_watcha, 0}, {-1, 32}}, {-1, 0}},
    {mixed_notify_calls_event, 2, {{mixed_notify_watchc, 0}, {-1, 32}}, {-1, 0}},
    {mixed_notify_calls_event, 2, {{mixed_notify_watcha, 0}, {-1, 32}}, {-1, 0}},
    {mixed_notify_calls_event, 2, {{mixed_notify_watchc, 0}, {-1, 32}}, {-1, 0}},
    {mixed_notify_calls_event, 2, {{mixed_notify_watcha, 0}, {-1, 32}}, {-1, 0}},
    {mixed_notify_calls_event, 2, {{mixed_notify_watchc, 0}, {-1, 32}}, {-1, 0}},
    {mixed_notify_calls_event, 2, {{mixed_notify_watcha, 0}, {-1, 32}}, {-1, 0}},
    {mixed_notify_calls_event, 2, {{mixed_notify_watchc, 0}, {-1, 32}}, {-1, 0}},
    {mixed_notify_calls_event, 2, {{mixed_notify_watcha, 0}, {-1, 32}}, {-1, 0}},
    {mixed_notify_calls_event, 2, {{mixed_notify_watchc, 0}, {-1, 32}}, {-1, 0}},
    {mixed_notify_calls_event, 2, {{mixed_notify_watcha, 0}, {-1, 32}}, {-1, 0}},
    {mixed_notify_calls_event, 2, {{mixed_notify_watchc, 0}, {-1, 32}}, {-1, 0}},
};

// End of reference cases mzzjnsjjhw.
// Reference cases, generated: set pztqxgyjjy, 9 cases. Do not edit by hand.
enum MixedDrainBuffer : int8_t {
    mixed_drain_actor,
    mixed_drain_other,
    mixed_drain_a,
    mixed_drain_b,
    mixed_drain_c,
    mixed_drain_d,
    mixed_drain_watcha,
    mixed_drain_watchc,
    mixed_drain_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MixedDrainRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MixedDrainCase {
    const char* name{};
    MixedDrainRef owner{};
    MixedDrainRef actor_head{};
    MixedDrainRef other_head{};
    uint32_t other_flags{};
    MixedDrainRef a_unit{};
    MixedDrainRef a_next{};
    MixedDrainRef a_object{};
    MixedDrainRef b_unit{};
    MixedDrainRef b_next{};
    MixedDrainRef b_object{};
    MixedDrainRef c_unit{};
    MixedDrainRef c_next{};
    MixedDrainRef c_object{};
    MixedDrainRef d_unit{};
    MixedDrainRef d_next{};
    MixedDrainRef d_object{};
    MixedDrainRef watcha_table{};
    MixedDrainRef watchc_table{};
    /// Index into mixed_drain_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mixed_drain_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MixedDrainCase mixed_drain_cases[] = {
    {" drain",
     {mixed_drain_actor, 0},
     {-1, 0},
     {-1, 0},
     16777216u,
     {-1, 0},
     {-1, 0},
     {mixed_drain_watcha, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {mixed_drain_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {mixed_drain_table, 0},
     {mixed_drain_table, 0},
     0,
     0,
     0,
     0},
    {"b drain",
     {mixed_drain_actor, 0},
     {mixed_drain_b, 0},
     {-1, 0},
     16777216u,
     {-1, 0},
     {-1, 0},
     {mixed_drain_watcha, 0},
     {mixed_drain_actor, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {mixed_drain_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {mixed_drain_table, 0},
     {mixed_drain_table, 0},
     0,
     4,
     0,
     0},
    {"bac drain",
     {mixed_drain_actor, 0},
     {mixed_drain_b, 0},
     {-1, 0},
     16777216u,
     {mixed_drain_actor, 0},
     {mixed_drain_c, 0},
     {mixed_drain_watcha, 0},
     {mixed_drain_actor, 0},
     {mixed_drain_a, 0},
     {-1, 0},
     {mixed_drain_actor, 0},
     {-1, 0},
     {mixed_drain_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {mixed_drain_table, 0},
     {mixed_drain_table, 0},
     4,
     12,
     0,
     2},
    {"abc drain",
     {mixed_drain_actor, 0},
     {mixed_drain_a, 0},
     {-1, 0},
     16777216u,
     {mixed_drain_actor, 0},
     {mixed_drain_b, 0},
     {mixed_drain_watcha, 0},
     {mixed_drain_actor, 0},
     {mixed_drain_c, 0},
     {-1, 0},
     {mixed_drain_actor, 0},
     {-1, 0},
     {mixed_drain_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {mixed_drain_table, 0},
     {mixed_drain_table, 0},
     16,
     12,
     2,
     2},
    {"acb drain",
     {mixed_drain_actor, 0},
     {mixed_drain_a, 0},
     {-1, 0},
     16777216u,
     {mixed_drain_actor, 0},
     {mixed_drain_c, 0},
     {mixed_drain_watcha, 0},
     {mixed_drain_actor, 0},
     {-1, 0},
     {-1, 0},
     {mixed_drain_actor, 0},
     {mixed_drain_b, 0},
     {mixed_drain_watchc, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {mixed_drain_table, 0},
     {mixed_drain_table, 0},
     28,
     12,
     4,
     2},
    {"dbac drain",
     {mixed_drain_actor, 0},
     {mixed_drain_d, 0},
     {-1, 0},
     16777216u,
     {mixed_drain_actor, 0},
     {mixed_drain_c, 0},
     {mixed_drain_watcha, 0},
     {mixed_drain_actor, 0},
     {mixed_drain_a, 0},
     {-1, 0},
     {mixed_drain_actor, 0},
     {-1, 0},
     {mixed_drain_watchc, 0},
     {mixed_drain_actor, 0},
     {mixed_drain_b, 0},
     {-1, 0},
     {mixed_drain_table, 0},
     {mixed_drain_table, 0},
     40,
     16,
     6,
     2},
    {"abdc drain",
     {mixed_drain_actor, 0},
     {mixed_drain_a, 0},
     {-1, 0},
     16777216u,
     {mixed_drain_actor, 0},
     {mixed_drain_b, 0},
     {mixed_drain_watcha, 0},
     {mixed_drain_actor, 0},
     {mixed_drain_d, 0},
     {-1, 0},
     {mixed_drain_actor, 0},
     {-1, 0},
     {mixed_drain_watchc, 0},
     {mixed_drain_actor, 0},
     {mixed_drain_c, 0},
     {-1, 0},
     {mixed_drain_table, 0},
     {mixed_drain_table, 0},
     56,
     16,
     8,
     2},
    {"adbc drain",
     {mixed_drain_actor, 0},
     {mixed_drain_a, 0},
     {-1, 0},
     16777216u,
     {mixed_drain_actor, 0},
     {mixed_drain_d, 0},
     {mixed_drain_watcha, 0},
     {mixed_drain_actor, 0},
     {mixed_drain_c, 0},
     {-1, 0},
     {mixed_drain_actor, 0},
     {-1, 0},
     {mixed_drain_watchc, 0},
     {mixed_drain_actor, 0},
     {mixed_drain_b, 0},
     {-1, 0},
     {mixed_drain_table, 0},
     {mixed_drain_table, 0},
     72,
     16,
     10,
     2},
    {"acdb drain",
     {mixed_drain_actor, 0},
     {mixed_drain_a, 0},
     {-1, 0},
     16777216u,
     {mixed_drain_actor, 0},
     {mixed_drain_c, 0},
     {mixed_drain_watcha, 0},
     {mixed_drain_actor, 0},
     {-1, 0},
     {-1, 0},
     {mixed_drain_actor, 0},
     {mixed_drain_d, 0},
     {mixed_drain_watchc, 0},
     {mixed_drain_actor, 0},
     {mixed_drain_b, 0},
     {-1, 0},
     {mixed_drain_table, 0},
     {mixed_drain_table, 0},
     88,
     16,
     12,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MixedDrainChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MixedDrainChange mixed_drain_changes[] = {
    {mixed_drain_actor, 197, 0x00}, {mixed_drain_actor, 199, 0x00}, {mixed_drain_b, 5, 0x00},
    {mixed_drain_b, 7, 0x00},       {mixed_drain_actor, 197, 0x00}, {mixed_drain_actor, 199, 0x00},
    {mixed_drain_a, 5, 0x00},       {mixed_drain_a, 7, 0x00},       {mixed_drain_a, 9, 0x00},
    {mixed_drain_a, 11, 0x00},      {mixed_drain_b, 5, 0x00},       {mixed_drain_b, 7, 0x00},
    {mixed_drain_b, 9, 0x00},       {mixed_drain_b, 11, 0x00},      {mixed_drain_c, 5, 0x00},
    {mixed_drain_c, 7, 0x00},       {mixed_drain_actor, 197, 0x00}, {mixed_drain_actor, 199, 0x00},
    {mixed_drain_a, 5, 0x00},       {mixed_drain_a, 7, 0x00},       {mixed_drain_a, 9, 0x00},
    {mixed_drain_a, 11, 0x00},      {mixed_drain_b, 5, 0x00},       {mixed_drain_b, 7, 0x00},
    {mixed_drain_b, 9, 0x00},       {mixed_drain_b, 11, 0x00},      {mixed_drain_c, 5, 0x00},
    {mixed_drain_c, 7, 0x00},       {mixed_drain_actor, 197, 0x00}, {mixed_drain_actor, 199, 0x00},
    {mixed_drain_a, 5, 0x00},       {mixed_drain_a, 7, 0x00},       {mixed_drain_a, 9, 0x00},
    {mixed_drain_a, 11, 0x00},      {mixed_drain_b, 5, 0x00},       {mixed_drain_b, 7, 0x00},
    {mixed_drain_c, 5, 0x00},       {mixed_drain_c, 7, 0x00},       {mixed_drain_c, 9, 0x00},
    {mixed_drain_c, 11, 0x00},      {mixed_drain_actor, 197, 0x00}, {mixed_drain_actor, 199, 0x00},
    {mixed_drain_a, 5, 0x00},       {mixed_drain_a, 7, 0x00},       {mixed_drain_a, 9, 0x00},
    {mixed_drain_a, 11, 0x00},      {mixed_drain_b, 5, 0x00},       {mixed_drain_b, 7, 0x00},
    {mixed_drain_b, 9, 0x00},       {mixed_drain_b, 11, 0x00},      {mixed_drain_c, 5, 0x00},
    {mixed_drain_c, 7, 0x00},       {mixed_drain_d, 5, 0x00},       {mixed_drain_d, 7, 0x00},
    {mixed_drain_d, 9, 0x00},       {mixed_drain_d, 11, 0x00},      {mixed_drain_actor, 197, 0x00},
    {mixed_drain_actor, 199, 0x00}, {mixed_drain_a, 5, 0x00},       {mixed_drain_a, 7, 0x00},
    {mixed_drain_a, 9, 0x00},       {mixed_drain_a, 11, 0x00},      {mixed_drain_b, 5, 0x00},
    {mixed_drain_b, 7, 0x00},       {mixed_drain_b, 9, 0x00},       {mixed_drain_b, 11, 0x00},
    {mixed_drain_c, 5, 0x00},       {mixed_drain_c, 7, 0x00},       {mixed_drain_d, 5, 0x00},
    {mixed_drain_d, 7, 0x00},       {mixed_drain_d, 9, 0x00},       {mixed_drain_d, 11, 0x00},
    {mixed_drain_actor, 197, 0x00}, {mixed_drain_actor, 199, 0x00}, {mixed_drain_a, 5, 0x00},
    {mixed_drain_a, 7, 0x00},       {mixed_drain_a, 9, 0x00},       {mixed_drain_a, 11, 0x00},
    {mixed_drain_b, 5, 0x00},       {mixed_drain_b, 7, 0x00},       {mixed_drain_b, 9, 0x00},
    {mixed_drain_b, 11, 0x00},      {mixed_drain_c, 5, 0x00},       {mixed_drain_c, 7, 0x00},
    {mixed_drain_d, 5, 0x00},       {mixed_drain_d, 7, 0x00},       {mixed_drain_d, 9, 0x00},
    {mixed_drain_d, 11, 0x00},      {mixed_drain_actor, 197, 0x00}, {mixed_drain_actor, 199, 0x00},
    {mixed_drain_a, 5, 0x00},       {mixed_drain_a, 7, 0x00},       {mixed_drain_a, 9, 0x00},
    {mixed_drain_a, 11, 0x00},      {mixed_drain_b, 5, 0x00},       {mixed_drain_b, 7, 0x00},
    {mixed_drain_c, 5, 0x00},       {mixed_drain_c, 7, 0x00},       {mixed_drain_c, 9, 0x00},
    {mixed_drain_c, 11, 0x00},      {mixed_drain_d, 5, 0x00},       {mixed_drain_d, 7, 0x00},
    {mixed_drain_d, 9, 0x00},       {mixed_drain_d, 11, 0x00},
};

enum MixedDrainCalled : uint8_t { mixed_drain_calls_event };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MixedDrainCall {
    MixedDrainCalled called{};
    uint8_t argument_count{};
    MixedDrainRef arguments[2]{};
    MixedDrainRef result{};
};

inline constexpr MixedDrainCall mixed_drain_calls[] = {
    {mixed_drain_calls_event, 2, {{mixed_drain_watcha, 0}, {-1, 8}}, {-1, 0}},
    {mixed_drain_calls_event, 2, {{mixed_drain_watchc, 0}, {-1, 8}}, {-1, 0}},
    {mixed_drain_calls_event, 2, {{mixed_drain_watcha, 0}, {-1, 8}}, {-1, 0}},
    {mixed_drain_calls_event, 2, {{mixed_drain_watchc, 0}, {-1, 8}}, {-1, 0}},
    {mixed_drain_calls_event, 2, {{mixed_drain_watcha, 0}, {-1, 8}}, {-1, 0}},
    {mixed_drain_calls_event, 2, {{mixed_drain_watchc, 0}, {-1, 8}}, {-1, 0}},
    {mixed_drain_calls_event, 2, {{mixed_drain_watcha, 0}, {-1, 8}}, {-1, 0}},
    {mixed_drain_calls_event, 2, {{mixed_drain_watchc, 0}, {-1, 8}}, {-1, 0}},
    {mixed_drain_calls_event, 2, {{mixed_drain_watcha, 0}, {-1, 8}}, {-1, 0}},
    {mixed_drain_calls_event, 2, {{mixed_drain_watchc, 0}, {-1, 8}}, {-1, 0}},
    {mixed_drain_calls_event, 2, {{mixed_drain_watcha, 0}, {-1, 8}}, {-1, 0}},
    {mixed_drain_calls_event, 2, {{mixed_drain_watchc, 0}, {-1, 8}}, {-1, 0}},
    {mixed_drain_calls_event, 2, {{mixed_drain_watcha, 0}, {-1, 8}}, {-1, 0}},
    {mixed_drain_calls_event, 2, {{mixed_drain_watchc, 0}, {-1, 8}}, {-1, 0}},
};
// End of reference cases pztqxgyjjy.

/// A and C are orders with receivers. B and D are the first and last flying goal.
constexpr std::array<oa_ref32, 8> tokens{0x1000, 0x1138, 1, 0x80000001, 2, 0x80000002, 3, 4};

/// Use the recorded buffers' references for the byte comparisons.
constexpr std::array<oa_ref32, 8> references{
    0x38001000, 0x38001200, 0x38001400, 0x38001500, 0x38001600, 0x38001700, 0x38001800, 0x38001900
};

oa_ref32 token(auto ref) {
    return ref.buffer < 0 ? 0 : tokens.at(static_cast<size_t>(ref.buffer));
}

oa_ref32 reference(oa_ref32 value) {
    for (size_t i = 0; i < tokens.size(); ++i)
        if (tokens[i] == value)
            return references[i];
    OA_CHECK(value == 0);
    return 0;
}

struct Image {
    KingdomsUnit units[2]{};
    UnitCallbackNode links[4]{};

    void apply(const auto& change) {
        auto* record = change.buffer < 2 ? reinterpret_cast<uint8_t*>(&units[change.buffer])
                                         : reinterpret_cast<uint8_t*>(&links[change.buffer - 2]);
        record[change.offset] = change.value;
    }
};

struct Scene {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    KingdomsUnit units[2]{};
    KingdomsOrder orders[3]{};
    uint8_t occupied[3]{0, 1, 1};
    OrderStore store{orders, occupied, 3};
    uint8_t bytes[2 * goal_slot_bytes]{};
    uint8_t used[2]{1, 1};
    GoalStore goals{bytes, used, 2};
    OrderQueueEnv queue{};
    oa_ref32 objects[2]{};
    int32_t events[2]{};
    uint32_t count{};

    static void notify(void* context, oa_ref32 object, int32_t code) {
        auto& scene = *static_cast<Scene*>(context);
        OA_CHECK(scene.count < 2);
        if (scene.count < 2) {
            scene.objects[scene.count] = object;
            scene.events[scene.count++] = code;
        }
    }

    void check_calls(const auto& row, const auto& calls) const {
        OA_CHECK(count == row.call_count);
        for (uint32_t i = 0; i < count && i < row.call_count; ++i) {
            const auto& call = calls[row.first_call + i];
            OA_CHECK(call.argument_count == 2);
            OA_CHECK(objects[i] == token(call.arguments[0]));
            OA_CHECK(events[i] == call.arguments[1].offset);
        }
    }

    uint8_t* link_bytes(size_t slot) {
        return bytes + slot * goal_slot_bytes + offsetof(OrderTarget, block_after_unit);
    }

    explicit Scene(const auto& row) {
        game->unit_array_begin = 0x1000;
        queue.game = game.get();
        queue.units = units;
        queue.unit_count = 2;
        queue.orders = &store;
        queue.goals = &goals;
        queue.hooks.context = this;
        units[0].callback_list = token(row.actor_head);
        if constexpr (requires { row.actor_flags; })
            units[0].flags = row.actor_flags;
        units[1].callback_list = token(row.other_head);
        units[1].flags = row.other_flags;
        orders[1].target = token(row.a_unit);
        orders[1].link_next = token(row.a_next);
        orders[1].self = token(row.a_object);
        orders[2].target = token(row.c_unit);
        orders[2].link_next = token(row.c_next);
        orders[2].self = token(row.c_object);
        const UnitCallbackNode b{0, token(row.b_unit), token(row.b_next), token(row.b_object)};
        const UnitCallbackNode d{0, token(row.d_unit), token(row.d_next), token(row.d_object)};
        std::memcpy(link_bytes(0), &b, sizeof b);
        std::memcpy(link_bytes(1), &d, sizeof d);
    }

    Image image() {
        Image out{};
        for (size_t i = 0; i < 2; ++i) {
            out.units[i] = units[i];
            out.units[i].callback_list = reference(units[i].callback_list);
            const auto& order = orders[i + 1];
            out.links[i * 2] = {order.callback_method, order.target, order.link_next, order.self};
            std::memcpy(&out.links[i * 2 + 1], link_bytes(i), sizeof(UnitCallbackNode));
        }
        for (auto& link : out.links) {
            link.unit = reference(link.unit);
            link.extra = reference(link.extra);
            link.tail = reference(link.tail);
        }
        return out;
    }

    void check(Image expected, const auto& row, const auto& changes) {
        for (uint32_t i = 0; i < row.change_count; ++i)
            expected.apply(changes[row.first_change + i]);
        const auto got = image();
        OA_CHECK(std::memcmp(&got, &expected, sizeof got) == 0);
    }
};

void check_detach() {
    for (const auto& row : mixed_unlink_cases) {
        Scene scene(row);
        const auto before = scene.image();
        unlink_flying_goal(scene.queue, 1);
        scene.check(before, row, mixed_unlink_changes);
    }
}

void check_rebind() {
    for (const auto& row : mixed_rebind_cases) {
        Scene scene(row);
        const auto before = scene.image();
        auto* target = row.target.buffer < 0 ? nullptr : &scene.units[row.target.buffer];
        if (row.link.buffer == mixed_rebind_a) {
            order_rebind_target(scene.orders[1], target, scene.queue);
        } else {
            UnitCallbackNode link{};
            std::memcpy(&link, scene.link_bytes(0), sizeof link);
            rebind_flying_goal_link(scene.queue, 1, link, target);
            std::memcpy(scene.link_bytes(0), &link, sizeof link);
        }
        scene.check(before, row, mixed_rebind_changes);
    }
}

void check_walks() {
    for (const auto& row : mixed_notify_cases) {
        Scene scene(row);
        const auto before = scene.image();
        notify_unit_callbacks(
            scene.units[0], scene.orders, row.code, &scene, Scene::notify, &scene.goals
        );
        scene.check_calls(row, mixed_notify_calls);
        const auto after = scene.image();
        OA_CHECK(std::memcmp(&before, &after, sizeof before) == 0);
    }
    for (const auto& row : mixed_drain_cases) {
        Scene scene(row);
        const auto before = scene.image();
        sim_clear_unit_callbacks(scene.queue, scene.units[0], Scene::notify);
        scene.check_calls(row, mixed_drain_calls);
        scene.check(before, row, mixed_drain_changes);
    }
}
} // namespace

int main() {
    check_detach();
    check_rebind();
    check_walks();
    return oa::test::check_exit_status();
}
