// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat lookups, machine groups, per-peer setup checksums and packed ground paths.
#include "oa/kingdoms/netgame/records.hpp"

#include "oa/kingdoms/sim/orders/squad_slots.hpp"
#include "oa/netgame/match_records/seats.hpp"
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
using namespace oa::kingdoms::netgame::records;
namespace shared = oa::netgame::match_records;
namespace movement = oa::kingdoms::sim::movement;
namespace orders = oa::kingdoms::sim::orders;
using Seat = KingdomsPlayer;
using Access = SetupSeatAccess;

// Reference cases, generated: set gmtygtqprt, 5 cases. Do not edit by hand.
enum MachineBuffer : int8_t { machine_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MachineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MachineCase {
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    MachineRef match{};
    uint32_t result{};
};

inline constexpr MachineCase machine_cases[] = {
    {0u, 305419888u, 1u, 1u, 305419889u, 2u, 1u, 305419897u, 1u, {machine_game, 0}, 305419889u},
    {0u, 0u, 0u, 0u, 0u, 0u, 1u, 305419897u, 1u, {machine_game, 0}, 305419897u},
    {1u, 305419888u, 0u, 1u, 305419889u, 3u, 1u, 305419897u, 4u, {machine_game, 0}, 4294967295u},
    {1u, 305419888u, 2u, 1u, 305419889u, 1u, 0u, 0u, 0u, {machine_game, 0}, 305419888u},
    {1u, 305419888u, 1u, 0u, 0u, 0u, 1u, 305419897u, 2u, {machine_game, 0}, 305419888u},
};

// End of reference cases gmtygtqprt.
// Reference cases, generated: set kwqxwthjgy, 5 cases. Do not edit by hand.
enum HumanBuffer : int8_t { human_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HumanRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HumanCase {
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    HumanRef match{};
    uint32_t result{};
};

inline constexpr HumanCase human_cases[] = {
    {0u, 305419888u, 1u, 1u, 305419889u, 2u, 1u, 305419897u, 1u, {human_game, 0}, 305419888u},
    {0u, 0u, 0u, 0u, 0u, 0u, 1u, 305419897u, 1u, {human_game, 0}, 305419897u},
    {1u, 305419888u, 0u, 1u, 305419889u, 3u, 1u, 305419897u, 4u, {human_game, 0}, 4294967295u},
    {1u, 305419888u, 2u, 1u, 305419889u, 1u, 0u, 0u, 0u, {human_game, 0}, 305419889u},
    {1u, 305419888u, 1u, 0u, 0u, 0u, 1u, 305419897u, 2u, {human_game, 0}, 305419888u},
};

// End of reference cases kwqxwthjgy.
// Reference cases, generated: set yhrzqsvgwh, 7 cases. Do not edit by hand.
enum IndexBuffer : int8_t { index_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IndexRef {
    int8_t buffer{};
    int64_t offset{};
};

struct IndexCase {
    uint32_t id{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    IndexRef match{};
    uint8_t result{};
};

inline constexpr IndexCase index_cases[] = {
    {305419888u, 0u, 305419888u, 1u, 1u, 305419889u, 2u, 1u, 305419897u, 1u, {index_game, 0}, 0u},
    {305419897u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 305419897u, 1u, {index_game, 0}, 9u},
    {305419888u, 1u, 305419888u, 0u, 1u, 305419889u, 3u, 1u, 305419897u, 4u, {index_game, 0}, 10u},
    {305419897u, 1u, 305419888u, 0u, 1u, 305419889u, 3u, 1u, 305419897u, 4u, {index_game, 0}, 9u},
    {4294967295u, 1u, 4294967295u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, {index_game, 0}, 10u},
    {7u, 0u, 0u, 0u, 1u, 7u, 3u, 1u, 7u, 1u, {index_game, 0}, 1u},
    {87u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {index_game, 0}, 10u},
};

// End of reference cases yhrzqsvgwh.
// Reference cases, generated: set nyjqjnxshk, 5 cases. Do not edit by hand.
enum IdentityBuffer : int8_t { identity_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IdentityRef {
    int8_t buffer{};
    int64_t offset{};
};

struct IdentityCase {
    uint8_t slot{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    IdentityRef match{};
    uint32_t result{};
};

inline constexpr IdentityCase identity_cases[] = {
    {0u,
     1u,
     305419888u,
     0u,
     1u,
     305419889u,
     3u,
     1u,
     305419897u,
     4u,
     {identity_game, 0},
     4294967295u},
    {0u,
     0u,
     305419888u,
     1u,
     1u,
     305419889u,
     2u,
     1u,
     305419897u,
     1u,
     {identity_game, 0},
     305419888u},
    {1u,
     0u,
     305419888u,
     1u,
     1u,
     305419889u,
     2u,
     1u,
     305419897u,
     1u,
     {identity_game, 0},
     305419889u},
    {9u,
     1u,
     305419888u,
     0u,
     1u,
     305419889u,
     3u,
     1u,
     305419897u,
     4u,
     {identity_game, 0},
     305419897u},
    {10u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 305419897u, 1u, {identity_game, 0}, 4294967295u},
};

// End of reference cases nyjqjnxshk.
// Reference cases, generated: set rjrrxnsmpr, 7 cases. Do not edit by hand.
enum LookupBuffer : int8_t { lookup_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LookupRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LookupCase {
    uint32_t id{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    LookupRef match{};
    LookupRef result{};
};

inline constexpr LookupCase lookup_cases[] = {
    {305419888u,
     0u,
     305419888u,
     1u,
     1u,
     305419889u,
     2u,
     1u,
     305419897u,
     1u,
     {lookup_game, 0},
     {lookup_game, 9220}},
    {305419897u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     305419897u,
     1u,
     {lookup_game, 0},
     {lookup_game, 11668}},
    {305419888u,
     1u,
     305419888u,
     0u,
     1u,
     305419889u,
     3u,
     1u,
     305419897u,
     4u,
     {lookup_game, 0},
     {-1, 0}},
    {305419897u,
     1u,
     305419888u,
     0u,
     1u,
     305419889u,
     3u,
     1u,
     305419897u,
     4u,
     {lookup_game, 0},
     {lookup_game, 11668}},
    {4294967295u, 1u, 4294967295u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, {lookup_game, 0}, {-1, 0}},
    {7u, 0u, 0u, 0u, 1u, 7u, 3u, 1u, 7u, 1u, {lookup_game, 0}, {lookup_game, 9492}},
    {87u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {lookup_game, 0}, {-1, 0}},
};

// End of reference cases rjrrxnsmpr.
// Reference cases, generated: set snzrnmnytv, 4 cases. Do not edit by hand.
enum HostBuffer : int8_t { host_game, host_setup };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HostCase {
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    HostRef game_info0{};
    HostRef game_info1{};
    HostRef game_info2{};
    HostRef game_info3{};
    HostRef game_info4{};
    HostRef game_info5{};
    HostRef game_info6{};
    HostRef game_info7{};
    HostRef game_info8{};
    HostRef game_info9{};
    uint8_t setup_host0{};
    uint8_t setup_host1{};
    uint8_t setup_host2{};
    uint8_t setup_host9{};
    HostRef match{};
    uint32_t result{};
};

inline constexpr HostCase host_cases[] = {
    {0u,
     305419888u,
     1u,
     1u,
     305419889u,
     2u,
     1u,
     305419897u,
     1u,
     {host_setup, 0},
     {host_setup, 156},
     {host_setup, 312},
     {host_setup, 468},
     {host_setup, 624},
     {host_setup, 780},
     {host_setup, 936},
     {host_setup, 1092},
     {host_setup, 1248},
     {host_setup, 1404},
     2u,
     0u,
     0u,
     1u,
     {host_game, 0},
     305419888u},
    {1u,
     305419888u,
     0u,
     1u,
     305419889u,
     3u,
     1u,
     305419897u,
     4u,
     {host_setup, 0},
     {host_setup, 156},
     {host_setup, 312},
     {host_setup, 468},
     {host_setup, 624},
     {host_setup, 780},
     {host_setup, 936},
     {host_setup, 1092},
     {host_setup, 1248},
     {host_setup, 1404},
     1u,
     1u,
     0u,
     0u,
     {host_game, 0},
     4294967295u},
    {0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     305419897u,
     1u,
     {host_setup, 0},
     {host_setup, 156},
     {host_setup, 312},
     {host_setup, 468},
     {host_setup, 624},
     {host_setup, 780},
     {host_setup, 936},
     {host_setup, 1092},
     {host_setup, 1248},
     {host_setup, 1404},
     0u,
     0u,
     0u,
     128u,
     {host_game, 0},
     305419897u},
    {0u,
     305419888u,
     1u,
     1u,
     305419889u,
     2u,
     1u,
     305419897u,
     1u,
     {host_setup, 0},
     {host_setup, 156},
     {host_setup, 312},
     {host_setup, 468},
     {host_setup, 624},
     {host_setup, 780},
     {host_setup, 936},
     {host_setup, 1092},
     {host_setup, 1248},
     {host_setup, 1404},
     0u,
     0u,
     0u,
     0u,
     {host_game, 0},
     4294967295u},
};

// End of reference cases snzrnmnytv.
// Reference cases, generated: set xksvwnrgwg, 5 cases. Do not edit by hand.
enum VacancyBuffer : int8_t { vacancy_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VacancyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct VacancyCase {
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    uint32_t game_busy2{};
    uint32_t game_busy3{};
    uint32_t game_busy4{};
    uint32_t game_busy5{};
    uint32_t game_busy6{};
    uint32_t game_busy7{};
    uint32_t game_busy8{};
    VacancyRef match{};
    uint32_t result{};
};

inline constexpr VacancyCase vacancy_cases[] = {
    {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {vacancy_game, 0}, 0u},
    {0u,
     305419888u,
     4u,
     0u,
     305419889u,
     3u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {vacancy_game, 0},
     1u},
    {1u,
     305419888u,
     0u,
     1u,
     305419889u,
     2u,
     0u,
     305419897u,
     4u,
     1u,
     1u,
     1u,
     1u,
     1u,
     1u,
     1u,
     {vacancy_game, 0},
     10u},
    {1u,
     305419888u,
     1u,
     0u,
     305419889u,
     4u,
     0u,
     0u,
     0u,
     1u,
     1u,
     1u,
     1u,
     1u,
     1u,
     1u,
     {vacancy_game, 0},
     9u},
    {0u,
     305419888u,
     1u,
     1u,
     305419889u,
     2u,
     1u,
     305419897u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {vacancy_game, 0},
     0u},
};

// End of reference cases xksvwnrgwg.
// Reference cases, generated: set prkjvghjvv, 14 cases. Do not edit by hand.
enum PathBuffer : int8_t {
    path_nav,
    path_unit,
    path_motion,
    path_definition,
    path_player,
    path_squads,
    path_game,
    path_cursor,
    path_words
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathCase {
    const char* name{};
    PathRef navigator{};
    PathRef writer{};
    PathRef nav_unit{};
    int16_t nav_points[6]{};
    int32_t nav_count{};
    uint8_t nav_flags{};
    PathRef unit_motion{};
    int16_t unit_fx{};
    int16_t unit_fz{};
    PathRef unit_definition{};
    PathRef unit_seat{};
    uint32_t unit_slot{};
    int16_t motion_heading{};
    uint16_t motion_flags{};
    int16_t definition_depth{};
    uint32_t definition_traits{};
    PathRef player_squads{};
    uint32_t squads_occupied{};
    int32_t squads_land{};
    int32_t squads_water{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint32_t game_xbits{};
    uint32_t game_zbits{};
    uint32_t cursor_word{};
    uint32_t cursor_bit{};
    uint32_t cursor_capacity{};
    PathRef cursor_storage{};
    uint32_t words_first{};
    PathRef match{};
    /// Index into path_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PathCase path_cases[] = {
    {"stale",
     {path_nav, 0},
     {path_cursor, 0},
     {path_unit, 0},
     {0, 0, 0, 0, 0, 0},
     3,
     236u,
     {path_motion, 0},
     2,
     3,
     {path_definition, 0},
     {path_player, 0},
     1u,
     -12573,
     0u,
     0,
     0u,
     {path_squads, 0},
     1u,
     -987654321,
     305419896,
     2048u,
     1024u,
     7u,
     6u,
     0u,
     0u,
     8u,
     {path_words, 0},
     0u,
     {path_game, 0},
     0,
     2},
    {"move mode",
     {path_nav, 0},
     {path_cursor, 0},
     {path_unit, 0},
     {30, 80, 0, 0, 0, 0},
     1,
     7u,
     {path_motion, 0},
     2,
     3,
     {path_definition, 0},
     {path_player, 0},
     1u,
     -12573,
     1u,
     0,
     0u,
     {path_squads, 0},
     1u,
     -987654321,
     305419896,
     2048u,
     1024u,
     7u,
     6u,
     0u,
     0u,
     8u,
     {path_words, 0},
     0u,
     {path_game, 0},
     2,
     4},
    {"blocked move",
     {path_nav, 0},
     {path_cursor, 0},
     {path_unit, 0},
     {0, 0, 0, 0, 0, 0},
     0,
     0u,
     {path_motion, 0},
     2,
     3,
     {path_definition, 0},
     {path_player, 0},
     1u,
     -12573,
     5u,
     0,
     0u,
     {path_squads, 0},
     1u,
     -987654321,
     305419896,
     2048u,
     1024u,
     7u,
     6u,
     0u,
     0u,
     8u,
     {path_words, 0},
     0u,
     {path_game, 0},
     6,
     3},
    {"empty",
     {path_nav, 0},
     {path_cursor, 0},
     {path_unit, 0},
     {0, 0, 0, 0, 0, 0},
     0,
     1u,
     {path_motion, 0},
     2,
     3,
     {path_definition, 0},
     {path_player, 0},
     1u,
     -12573,
     4u,
     0,
     0u,
     {path_squads, 0},
     1u,
     -987654321,
     305419896,
     2048u,
     1024u,
     7u,
     6u,
     0u,
     31u,
     8u,
     {path_words, 0},
     53u,
     {path_game, 0},
     9,
     8},
    {"negative count",
     {path_nav, 0},
     {path_cursor, 0},
     {path_unit, 0},
     {0, 0, 0, 0, 0, 0},
     -2,
     1u,
     {path_motion, 0},
     2,
     3,
     {path_definition, 0},
     {path_player, 0},
     1u,
     -12573,
     16u,
     0,
     0u,
     {path_squads, 0},
     1u,
     -987654321,
     305419896,
     2048u,
     1024u,
     7u,
     6u,
     0u,
     27u,
     8u,
     {path_words, 0},
     53u,
     {path_game, 0},
     17,
     7},
    {"origin",
     {path_nav, 0},
     {path_cursor, 0},
     {path_unit, 0},
     {16, 24, 0, 0, 0, 0},
     1,
     1u,
     {path_motion, 0},
     2,
     3,
     {path_definition, 0},
     {path_player, 0},
     1u,
     -12573,
     0u,
     0,
     0u,
     {path_squads, 0},
     1u,
     -987654321,
     305419896,
     2048u,
     1024u,
     7u,
     6u,
     0u,
     0u,
     8u,
     {path_words, 0},
     0u,
     {path_game, 0},
     24,
     2},
    {"last pixel",
     {path_nav, 0},
     {path_cursor, 0},
     {path_unit, 0},
     {2063, 1047, 2064, 1048, 0, 0},
     2,
     9u,
     {path_motion, 0},
     2,
     3,
     {path_definition, 0},
     {path_player, 0},
     1u,
     -12573,
     20u,
     0,
     0u,
     {path_squads, 0},
     1u,
     -987654321,
     305419896,
     2048u,
     1024u,
     7u,
     6u,
     0u,
     19u,
     8u,
     {path_words, 0},
     53u,
     {path_game, 0},
     26,
     13},
    {"wrap",
     {path_nav, 0},
     {path_cursor, 0},
     {path_unit, 0},
     {15, 23, 32, 39, (-32767 - 1), -32767},
     4,
     255u,
     {path_motion, 0},
     2,
     3,
     {path_definition, 0},
     {path_player, 0},
     1u,
     -12573,
     20u,
     1,
     524288u,
     {path_squads, 0},
     256u,
     -987654321,
     305419896,
     2048u,
     1024u,
     7u,
     6u,
     0u,
     30u,
     8u,
     {path_words, 0},
     53u,
     {path_game, 0},
     39,
     19},
    {"shore",
     {path_nav, 0},
     {path_cursor, 0},
     {path_unit, 0},
     {0, 1024, 17, 40, 47, 55},
     3,
     17u,
     {path_motion, 0},
     2,
     3,
     {path_definition, 0},
     {path_player, 0},
     1u,
     -12573,
     4u,
     0,
     524288u,
     {path_squads, 0},
     1u,
     -987654321,
     305419896,
     2048u,
     1024u,
     7u,
     6u,
     0u,
     13u,
     8u,
     {path_words, 0},
     53u,
     {path_game, 0},
     58,
     18},
    {"no trait",
     {path_nav, 0},
     {path_cursor, 0},
     {path_unit, 0},
     {0, 0, 0, 0, 0, 0},
     2,
     16u,
     {path_motion, 0},
     2,
     3,
     {path_definition, 0},
     {path_player, 0},
     1u,
     -12573,
     16u,
     1,
     262144u,
     {path_squads, 0},
     1u,
     -987654321,
     305419896,
     2048u,
     1024u,
     7u,
     6u,
     0u,
     8u,
     8u,
     {path_words, 0},
     53u,
     {path_game, 0},
     76,
     9},
    {"unused squad",
     {path_nav, 0},
     {path_cursor, 0},
     {path_unit, 0},
     {255, 511, 0, 0, 0, 0},
     1,
     29u,
     {path_motion, 0},
     2,
     3,
     {path_definition, 0},
     {path_player, 0},
     1u,
     -12573,
     2u,
     0,
     0u,
     {path_squads, 0},
     0u,
     -987654321,
     305419896,
     2048u,
     1024u,
     7u,
     6u,
     0u,
     7u,
     8u,
     {path_words, 0},
     53u,
     {path_game, 0},
     85,
     5},
    {"no squad",
     {path_nav, 0},
     {path_cursor, 0},
     {path_unit, 0},
     {0, 0, 0, 0, 0, 0},
     1,
     16u,
     {path_motion, 0},
     2,
     3,
     {path_definition, 0},
     {path_player, 0},
     0u,
     -12573,
     0u,
     0,
     0u,
     {path_squads, 0},
     1u,
     -987654321,
     305419896,
     2048u,
     1024u,
     7u,
     6u,
     0u,
     0u,
     8u,
     {path_words, 0},
     0u,
     {path_game, 0},
     90,
     1},
    {"signed",
     {path_nav, 0},
     {path_cursor, 0},
     {path_unit, 0},
     {-1, -7, 18, 42, 33, 41},
     3,
     1u,
     {path_motion, 0},
     -1,
     -2,
     {path_definition, 0},
     {path_player, 0},
     1u,
     -12573,
     0u,
     0,
     0u,
     {path_squads, 0},
     1u,
     -987654321,
     305419896,
     2048u,
     1024u,
     7u,
     6u,
     0u,
     28u,
     8u,
     {path_words, 0},
     53u,
     {path_game, 0},
     91,
     11},
    {"half step",
     {path_nav, 0},
     {path_cursor, 0},
     {path_unit, 0},
     {31, 39, 32, 40, 0, 0},
     2,
     1u,
     {path_motion, 0},
     2,
     3,
     {path_definition, 0},
     {path_player, 0},
     1u,
     -12573,
     16u,
     0,
     0u,
     {path_squads, 0},
     1u,
     -987654321,
     305419896,
     2048u,
     1024u,
     7u,
     6u,
     0u,
     17u,
     8u,
     {path_words, 0},
     53u,
     {path_game, 0},
     102,
     7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathChange path_changes[] = {
    {path_nav, 276, 0xe0},  {path_cursor, 4, 0x05}, {path_nav, 276, 0x03},  {path_cursor, 4, 0x14},
    {path_words, 0, 0x04},  {path_words, 1, 0x60},  {path_nav, 276, 0x04},  {path_cursor, 4, 0x05},
    {path_words, 0, 0x01},  {path_nav, 276, 0x05},  {path_cursor, 0, 0x01}, {path_cursor, 4, 0x04},
    {path_words, 3, 0x80},  {path_words, 4, 0x00},  {path_words, 5, 0x00},  {path_words, 6, 0x00},
    {path_words, 7, 0x00},  {path_cursor, 0, 0x01}, {path_cursor, 4, 0x08}, {path_words, 3, 0xc0},
    {path_words, 4, 0xce},  {path_words, 5, 0x00},  {path_words, 6, 0x00},  {path_words, 7, 0x00},
    {path_cursor, 4, 0x14}, {path_words, 0, 0x04},  {path_nav, 276, 0x05},  {path_cursor, 0, 0x02},
    {path_cursor, 4, 0x11}, {path_words, 2, 0x48},  {path_words, 3, 0x7f},  {path_words, 4, 0x7f},
    {path_words, 5, 0x08},  {path_words, 6, 0x84},  {path_words, 7, 0x18},  {path_words, 8, 0x04},
    {path_words, 9, 0x9d},  {path_words, 10, 0x01}, {path_words, 11, 0x00}, {path_nav, 276, 0xf7},
    {path_cursor, 0, 0x04}, {path_words, 3, 0xc0},  {path_words, 4, 0x78},  {path_words, 5, 0x56},
    {path_words, 6, 0x34},  {path_words, 7, 0x12},  {path_words, 8, 0x7f},  {path_words, 9, 0x00},
    {path_words, 10, 0x78}, {path_words, 11, 0x01}, {path_words, 12, 0x20}, {path_words, 13, 0x00},
    {path_words, 14, 0x08}, {path_words, 15, 0x00}, {path_words, 16, 0x38}, {path_words, 17, 0x00},
    {path_words, 18, 0xb0}, {path_words, 19, 0x33}, {path_nav, 276, 0x15},  {path_cursor, 0, 0x03},
    {path_cursor, 4, 0x08}, {path_words, 1, 0xe0},  {path_words, 2, 0xa7},  {path_words, 3, 0xcb},
    {path_words, 4, 0x90},  {path_words, 5, 0xe2},  {path_words, 6, 0x03},  {path_words, 7, 0x00},
    {path_words, 8, 0xf0},  {path_words, 9, 0x01},  {path_words, 10, 0x04}, {path_words, 11, 0x02},
    {path_words, 12, 0x02}, {path_words, 13, 0x00}, {path_words, 14, 0x00}, {path_words, 15, 0x00},
    {path_cursor, 0, 0x01}, {path_cursor, 4, 0x15}, {path_words, 1, 0x3e},  {path_words, 2, 0x5d},
    {path_words, 3, 0x86},  {path_words, 4, 0x14},  {path_words, 5, 0xd3},  {path_words, 6, 0x19},
    {path_words, 7, 0x00},  {path_nav, 276, 0x11},  {path_cursor, 4, 0x1b}, {path_words, 1, 0xe2},
    {path_words, 2, 0xe0},  {path_words, 3, 0x01},  {path_cursor, 4, 0x05}, {path_cursor, 0, 0x02},
    {path_cursor, 4, 0x0e}, {path_words, 3, 0xc0},  {path_words, 4, 0x00},  {path_words, 5, 0x00},
    {path_words, 6, 0x01},  {path_words, 7, 0x03},  {path_words, 8, 0x81},  {path_words, 9, 0x01},
    {path_words, 10, 0x00}, {path_words, 11, 0x00}, {path_cursor, 0, 0x01}, {path_cursor, 4, 0x1c},
    {path_words, 2, 0x10},  {path_words, 4, 0x20},  {path_words, 5, 0x20},  {path_words, 6, 0xe8},
    {path_words, 7, 0x0c},
};

// End of reference cases prkjvghjvv.
// Reference cases, generated: set yppqrsvkqz, 14 cases. Do not edit by hand.
enum GroupsBuffer : int8_t { groups_game, groups_setup };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroupsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GroupsCase {
    const char* name{};
    uint32_t game_phase{};
    uint8_t game_local{};
    uint8_t game_enable{};
    GroupsRef game_info0{};
    GroupsRef game_info1{};
    GroupsRef game_info2{};
    GroupsRef game_info3{};
    GroupsRef game_info4{};
    GroupsRef game_info5{};
    GroupsRef game_info6{};
    GroupsRef game_info7{};
    GroupsRef game_info8{};
    GroupsRef game_info9{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint32_t game_group0{};
    uint8_t game_index0{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_group1{};
    uint8_t game_index1{};
    uint32_t game_used2{};
    uint32_t game_id2{};
    uint8_t game_status2{};
    uint32_t game_group2{};
    uint8_t game_index2{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    uint32_t game_group9{};
    uint8_t game_index9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    uint32_t game_group10{};
    uint8_t game_index10{};
    uint8_t setup_host0{};
    uint8_t setup_host1{};
    uint8_t setup_host2{};
    uint8_t setup_host9{};
    GroupsRef match{};
    /// Index into groups_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into groups_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GroupsCase groups_cases[] = {
    {"guest",
     0u,
     1u,
     1u,
     {groups_setup, 0},
     {groups_setup, 156},
     {groups_setup, 312},
     {groups_setup, 468},
     {groups_setup, 624},
     {groups_setup, 780},
     {groups_setup, 936},
     {groups_setup, 1092},
     {groups_setup, 1248},
     {groups_setup, 1404},
     1u,
     305419888u,
     2u,
     0u,
     0u,
     1u,
     305419889u,
     1u,
     0u,
     1u,
     1u,
     305419890u,
     3u,
     0u,
     2u,
     1u,
     305419897u,
     3u,
     0u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     {groups_game, 0},
     0,
     0,
     0,
     4},
    {"host",
     0u,
     1u,
     1u,
     {groups_setup, 0},
     {groups_setup, 156},
     {groups_setup, 312},
     {groups_setup, 468},
     {groups_setup, 624},
     {groups_setup, 780},
     {groups_setup, 936},
     {groups_setup, 1092},
     {groups_setup, 1248},
     {groups_setup, 1404},
     1u,
     305419888u,
     2u,
     0u,
     0u,
     1u,
     305419889u,
     1u,
     0u,
     1u,
     1u,
     305419890u,
     3u,
     0u,
     2u,
     1u,
     305419897u,
     3u,
     0u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     {groups_game, 0},
     0,
     2,
     4,
     2},
    {"playing",
     3u,
     1u,
     1u,
     {groups_setup, 0},
     {groups_setup, 156},
     {groups_setup, 312},
     {groups_setup, 468},
     {groups_setup, 624},
     {groups_setup, 780},
     {groups_setup, 936},
     {groups_setup, 1092},
     {groups_setup, 1248},
     {groups_setup, 1404},
     1u,
     305419888u,
     2u,
     0u,
     0u,
     1u,
     305419889u,
     1u,
     0u,
     1u,
     1u,
     305419890u,
     3u,
     0u,
     2u,
     1u,
     305419897u,
     3u,
     0u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     {groups_game, 0},
     2,
     0,
     6,
     0},
    {"no host",
     0u,
     1u,
     1u,
     {groups_setup, 0},
     {groups_setup, 156},
     {groups_setup, 312},
     {groups_setup, 468},
     {groups_setup, 624},
     {groups_setup, 780},
     {groups_setup, 936},
     {groups_setup, 1092},
     {groups_setup, 1248},
     {groups_setup, 1404},
     1u,
     305419888u,
     2u,
     0u,
     0u,
     1u,
     305419889u,
     1u,
     0u,
     1u,
     1u,
     305419890u,
     3u,
     0u,
     2u,
     1u,
     305419897u,
     3u,
     0u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {groups_game, 0},
     2,
     0,
     6,
     0},
    {"ineligible",
     0u,
     1u,
     1u,
     {groups_setup, 0},
     {groups_setup, 156},
     {groups_setup, 312},
     {groups_setup, 468},
     {groups_setup, 624},
     {groups_setup, 780},
     {groups_setup, 936},
     {groups_setup, 1092},
     {groups_setup, 1248},
     {groups_setup, 1404},
     1u,
     305419888u,
     4u,
     0u,
     0u,
     0u,
     305419889u,
     1u,
     0u,
     1u,
     1u,
     305419890u,
     3u,
     0u,
     10u,
     1u,
     305419897u,
     1u,
     7u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     {groups_game, 0},
     2,
     0,
     6,
     0},
    {"free host mark",
     0u,
     1u,
     1u,
     {groups_setup, 0},
     {groups_setup, 156},
     {groups_setup, 312},
     {groups_setup, 468},
     {groups_setup, 624},
     {groups_setup, 780},
     {groups_setup, 936},
     {groups_setup, 1092},
     {groups_setup, 1248},
     {groups_setup, 1404},
     1u,
     305419888u,
     0u,
     0u,
     0u,
     1u,
     305419889u,
     1u,
     0u,
     1u,
     1u,
     305419890u,
     3u,
     0u,
     2u,
     1u,
     305419897u,
     3u,
     0u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     1u,
     {groups_game, 0},
     2,
     0,
     6,
     3},
    {"remote only",
     0u,
     1u,
     1u,
     {groups_setup, 0},
     {groups_setup, 156},
     {groups_setup, 312},
     {groups_setup, 468},
     {groups_setup, 624},
     {groups_setup, 780},
     {groups_setup, 936},
     {groups_setup, 1092},
     {groups_setup, 1248},
     {groups_setup, 1404},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     2u,
     1u,
     305419897u,
     3u,
     0u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     {groups_game, 0},
     2,
     0,
     9,
     1},
    {"last computer",
     2u,
     1u,
     1u,
     {groups_setup, 0},
     {groups_setup, 156},
     {groups_setup, 312},
     {groups_setup, 468},
     {groups_setup, 624},
     {groups_setup, 780},
     {groups_setup, 936},
     {groups_setup, 1092},
     {groups_setup, 1248},
     {groups_setup, 1404},
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     305419889u,
     3u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     2u,
     1u,
     305419897u,
     2u,
     0u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     {groups_game, 0},
     2,
     0,
     10,
     2},
    {"no group",
     4u,
     1u,
     1u,
     {groups_setup, 0},
     {groups_setup, 156},
     {groups_setup, 312},
     {groups_setup, 468},
     {groups_setup, 624},
     {groups_setup, 780},
     {groups_setup, 936},
     {groups_setup, 1092},
     {groups_setup, 1248},
     {groups_setup, 1404},
     1u,
     305419888u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     2u,
     1u,
     305419897u,
     2u,
     0u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     {groups_game, 0},
     2,
     2,
     12,
     0},
    {"already assigned",
     0u,
     1u,
     1u,
     {groups_setup, 0},
     {groups_setup, 156},
     {groups_setup, 312},
     {groups_setup, 468},
     {groups_setup, 624},
     {groups_setup, 780},
     {groups_setup, 936},
     {groups_setup, 1092},
     {groups_setup, 1248},
     {groups_setup, 1404},
     1u,
     305419888u,
     2u,
     1u,
     0u,
     1u,
     305419889u,
     1u,
     2u,
     1u,
     1u,
     305419890u,
     3u,
     1u,
     2u,
     1u,
     305419897u,
     3u,
     1u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     {groups_game, 0},
     4,
     0,
     12,
     0},
    {"no seat",
     0u,
     1u,
     1u,
     {groups_setup, 0},
     {groups_setup, 156},
     {groups_setup, 312},
     {groups_setup, 468},
     {groups_setup, 624},
     {groups_setup, 780},
     {groups_setup, 936},
     {groups_setup, 1092},
     {groups_setup, 1248},
     {groups_setup, 1404},
     1u,
     305419888u,
     2u,
     0u,
     10u,
     1u,
     305419889u,
     1u,
     0u,
     10u,
     1u,
     305419890u,
     3u,
     0u,
     10u,
     1u,
     305419897u,
     3u,
     0u,
     10u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     {groups_game, 0},
     4,
     0,
     12,
     0},
    {"inactive",
     0u,
     1u,
     1u,
     {groups_setup, 0},
     {groups_setup, 156},
     {groups_setup, 312},
     {groups_setup, 468},
     {groups_setup, 624},
     {groups_setup, 780},
     {groups_setup, 936},
     {groups_setup, 1092},
     {groups_setup, 1248},
     {groups_setup, 1404},
     0u,
     305419888u,
     3u,
     0u,
     0u,
     0u,
     305419889u,
     2u,
     0u,
     1u,
     0u,
     305419890u,
     1u,
     0u,
     2u,
     1u,
     305419897u,
     3u,
     1u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     {groups_game, 0},
     4,
     0,
     12,
     0},
    {"first host",
     0u,
     1u,
     1u,
     {groups_setup, 0},
     {groups_setup, 156},
     {groups_setup, 312},
     {groups_setup, 468},
     {groups_setup, 624},
     {groups_setup, 780},
     {groups_setup, 936},
     {groups_setup, 1092},
     {groups_setup, 1248},
     {groups_setup, 1404},
     1u,
     305419888u,
     2u,
     0u,
     0u,
     1u,
     305419889u,
     1u,
     0u,
     1u,
     1u,
     305419890u,
     3u,
     0u,
     9u,
     1u,
     305419897u,
     3u,
     0u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     2u,
     4u,
     {groups_game, 0},
     4,
     0,
     12,
     4},
    {"guest while disabled",
     0u,
     1u,
     0u,
     {groups_setup, 0},
     {groups_setup, 156},
     {groups_setup, 312},
     {groups_setup, 468},
     {groups_setup, 624},
     {groups_setup, 780},
     {groups_setup, 936},
     {groups_setup, 1092},
     {groups_setup, 1248},
     {groups_setup, 1404},
     1u,
     305419888u,
     2u,
     0u,
     0u,
     1u,
     305419889u,
     1u,
     0u,
     1u,
     1u,
     305419890u,
     3u,
     0u,
     2u,
     1u,
     305419897u,
     3u,
     0u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     {groups_game, 0},
     4,
     0,
     16,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GroupsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr GroupsChange groups_changes[] = {
    {groups_game, 9232, 0x01},
    {groups_game, 9504, 0x01},
    {groups_game, 9232, 0x01},
    {groups_game, 11680, 0x01},
};

enum GroupsCalled : uint8_t { groups_calls_direct };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GroupsCall {
    GroupsCalled called{};
    uint8_t argument_count{};
    GroupsRef arguments[4]{};
    GroupsRef result{};
};

inline constexpr GroupsCall groups_calls[] = {
    {groups_calls_direct, 4, {{-1, 305419888}, {-1, 305419897}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {groups_calls_direct, 4, {{-1, 305419888}, {-1, 305419897}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {groups_calls_direct, 4, {{-1, 305419888}, {-1, 305419897}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {groups_calls_direct, 4, {{-1, 305419888}, {-1, 305419897}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {groups_calls_direct, 4, {{-1, 305419888}, {-1, 305419889}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {groups_calls_direct, 4, {{-1, 305419888}, {-1, 305419889}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {groups_calls_direct, 4, {{-1, 305419889}, {-1, 4294967295}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {groups_calls_direct, 4, {{-1, 305419889}, {-1, 4294967295}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {groups_calls_direct, 4, {{-1, 305419889}, {-1, 4294967295}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {groups_calls_direct, 4, {{-1, 4294967295}, {-1, 305419897}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {groups_calls_direct, 4, {{-1, 305419897}, {-1, 305419889}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {groups_calls_direct, 4, {{-1, 305419897}, {-1, 305419889}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {groups_calls_direct, 4, {{-1, 305419888}, {-1, 305419890}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {groups_calls_direct, 4, {{-1, 305419888}, {-1, 305419890}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {groups_calls_direct, 4, {{-1, 305419888}, {-1, 305419890}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {groups_calls_direct, 4, {{-1, 305419888}, {-1, 305419890}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {groups_calls_direct, 4, {{-1, 305419888}, {-1, 305419897}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {groups_calls_direct, 4, {{-1, 305419888}, {-1, 305419897}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {groups_calls_direct, 4, {{-1, 305419888}, {-1, 305419897}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {groups_calls_direct, 4, {{-1, 305419888}, {-1, 305419897}, {-2, 0}, {-1, 10}}, {-1, 1}},
};

// End of reference cases yppqrsvkqz.
// Reference cases, generated: set qskppsmghm, 12 cases. Do not edit by hand.
enum UpdatesBuffer : int8_t { updates_game, updates_setup };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UpdatesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UpdatesCase {
    const char* name{};
    uint32_t game_phase{};
    uint8_t game_local{};
    uint8_t game_enable{};
    UpdatesRef game_info0{};
    UpdatesRef game_info1{};
    UpdatesRef game_info2{};
    UpdatesRef game_info3{};
    UpdatesRef game_info4{};
    UpdatesRef game_info5{};
    UpdatesRef game_info6{};
    UpdatesRef game_info7{};
    UpdatesRef game_info8{};
    UpdatesRef game_info9{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint32_t game_group0{};
    uint8_t game_index0{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_group1{};
    uint8_t game_index1{};
    uint32_t game_used2{};
    uint32_t game_id2{};
    uint8_t game_status2{};
    uint32_t game_group2{};
    uint8_t game_index2{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    uint32_t game_group9{};
    uint8_t game_index9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    uint32_t game_group10{};
    uint8_t game_index10{};
    uint32_t game_sum0_0{};
    uint32_t game_sum0_1{};
    uint32_t game_sum0_9{};
    uint32_t game_sum1_0{};
    uint32_t game_sum1_1{};
    uint32_t game_sum1_9{};
    uint32_t game_sum2_0{};
    uint32_t game_sum2_1{};
    uint32_t game_sum2_9{};
    uint32_t game_sum9_0{};
    uint32_t game_sum9_1{};
    uint32_t game_sum9_9{};
    uint8_t setup_host0{};
    uint8_t setup_host1{};
    uint8_t setup_host2{};
    uint8_t setup_host9{};
    uint8_t setup_colour0{};
    uint8_t setup_colour1{};
    uint8_t setup_colour9{};
    uint8_t setup_first{};
    uint8_t setup_last{};
    UpdatesRef match{};
    /// Index into updates_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into updates_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr UpdatesCase updates_cases[] = {
    {"disabled",
     0u,
     1u,
     2u,
     {updates_setup, 0},
     {updates_setup, 156},
     {updates_setup, 312},
     {updates_setup, 468},
     {updates_setup, 624},
     {updates_setup, 780},
     {updates_setup, 936},
     {updates_setup, 1092},
     {updates_setup, 1248},
     {updates_setup, 1404},
     1u,
     305419888u,
     2u,
     0u,
     0u,
     1u,
     305419889u,
     1u,
     0u,
     1u,
     1u,
     305419890u,
     3u,
     0u,
     2u,
     1u,
     305419897u,
     3u,
     0u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1234u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     3u,
     9u,
     0u,
     242u,
     193u,
     {updates_game, 0},
     0,
     0,
     0,
     0},
    {"send both",
     3u,
     1u,
     5u,
     {updates_setup, 0},
     {updates_setup, 156},
     {updates_setup, 312},
     {updates_setup, 468},
     {updates_setup, 624},
     {updates_setup, 780},
     {updates_setup, 936},
     {updates_setup, 1092},
     {updates_setup, 1248},
     {updates_setup, 1404},
     1u,
     305419888u,
     2u,
     0u,
     0u,
     1u,
     305419889u,
     1u,
     0u,
     1u,
     1u,
     305419890u,
     3u,
     0u,
     2u,
     1u,
     305419897u,
     3u,
     0u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1234u,
     0u,
     0u,
     0u,
     2292890572u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     3u,
     9u,
     0u,
     242u,
     193u,
     {updates_game, 0},
     0,
     22,
     0,
     4},
    {"last sender",
     3u,
     1u,
     1u,
     {updates_setup, 0},
     {updates_setup, 156},
     {updates_setup, 312},
     {updates_setup, 468},
     {updates_setup, 624},
     {updates_setup, 780},
     {updates_setup, 936},
     {updates_setup, 1092},
     {updates_setup, 1248},
     {updates_setup, 1404},
     1u,
     305419888u,
     3u,
     0u,
     0u,
     0u,
     305419889u,
     3u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     2u,
     1u,
     305419897u,
     1u,
     0u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     444u,
     0u,
     0u,
     55u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     87u,
     0u,
     0u,
     {updates_game, 0},
     22,
     7,
     4,
     1},
    {"ignore inactive",
     3u,
     1u,
     1u,
     {updates_setup, 0},
     {updates_setup, 156},
     {updates_setup, 312},
     {updates_setup, 468},
     {updates_setup, 624},
     {updates_setup, 780},
     {updates_setup, 936},
     {updates_setup, 1092},
     {updates_setup, 1248},
     {updates_setup, 1404},
     0u,
     305419888u,
     1u,
     0u,
     0u,
     1u,
     305419889u,
     4u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     2u,
     1u,
     305419897u,
     3u,
     0u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     7u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     3u,
     9u,
     0u,
     242u,
     193u,
     {updates_game, 0},
     29,
     0,
     5,
     0},
    {"then assign",
     0u,
     1u,
     1u,
     {updates_setup, 0},
     {updates_setup, 156},
     {updates_setup, 312},
     {updates_setup, 468},
     {updates_setup, 624},
     {updates_setup, 780},
     {updates_setup, 936},
     {updates_setup, 1092},
     {updates_setup, 1248},
     {updates_setup, 1404},
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     305419889u,
     1u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     2u,
     1u,
     305419897u,
     2u,
     0u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     2u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {updates_game, 0},
     29,
     2,
     5,
     0},
    {"remote host",
     3u,
     1u,
     1u,
     {updates_setup, 0},
     {updates_setup, 156},
     {updates_setup, 312},
     {updates_setup, 468},
     {updates_setup, 624},
     {updates_setup, 780},
     {updates_setup, 936},
     {updates_setup, 1092},
     {updates_setup, 1248},
     {updates_setup, 1404},
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     305419889u,
     1u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     2u,
     1u,
     305419897u,
     3u,
     0u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {updates_game, 0},
     31,
     1,
     5,
     1},
    {"unchanged",
     3u,
     1u,
     1u,
     {updates_setup, 0},
     {updates_setup, 156},
     {updates_setup, 312},
     {updates_setup, 468},
     {updates_setup, 624},
     {updates_setup, 780},
     {updates_setup, 936},
     {updates_setup, 1092},
     {updates_setup, 1248},
     {updates_setup, 1404},
     1u,
     305419888u,
     2u,
     0u,
     0u,
     1u,
     305419889u,
     1u,
     0u,
     1u,
     1u,
     305419890u,
     3u,
     0u,
     2u,
     1u,
     305419897u,
     3u,
     0u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     988426422u,
     6u,
     0u,
     0u,
     155388169u,
     0u,
     0u,
     0u,
     0u,
     128u,
     3u,
     9u,
     0u,
     242u,
     193u,
     {updates_game, 0},
     32,
     8,
     6,
     2},
    {"direct before request",
     0u,
     1u,
     1u,
     {updates_setup, 0},
     {updates_setup, 156},
     {updates_setup, 312},
     {updates_setup, 468},
     {updates_setup, 624},
     {updates_setup, 780},
     {updates_setup, 936},
     {updates_setup, 1092},
     {updates_setup, 1248},
     {updates_setup, 1404},
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     305419889u,
     1u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     2u,
     1u,
     305419897u,
     3u,
     1u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {updates_game, 0},
     40,
     1,
     8,
     2},
    {"last receiver",
     3u,
     1u,
     1u,
     {updates_setup, 0},
     {updates_setup, 156},
     {updates_setup, 312},
     {updates_setup, 468},
     {updates_setup, 624},
     {updates_setup, 780},
     {updates_setup, 936},
     {updates_setup, 1092},
     {updates_setup, 1248},
     {updates_setup, 1404},
     1u,
     305419888u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     2u,
     1u,
     305419897u,
     3u,
     0u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     988426423u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     3u,
     9u,
     0u,
     242u,
     193u,
     {updates_game, 0},
     41,
     1,
     10,
     1},
    {"spare sender",
     3u,
     1u,
     1u,
     {updates_setup, 0},
     {updates_setup, 156},
     {updates_setup, 312},
     {updates_setup, 468},
     {updates_setup, 624},
     {updates_setup, 780},
     {updates_setup, 936},
     {updates_setup, 1092},
     {updates_setup, 1248},
     {updates_setup, 1404},
     1u,
     305419888u,
     3u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     2u,
     0u,
     0u,
     0u,
     0u,
     9u,
     1u,
     305419898u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {updates_game, 0},
     42,
     0,
     11,
     0},
    {"spare receiver",
     3u,
     1u,
     1u,
     {updates_setup, 0},
     {updates_setup, 156},
     {updates_setup, 312},
     {updates_setup, 468},
     {updates_setup, 624},
     {updates_setup, 780},
     {updates_setup, 936},
     {updates_setup, 1092},
     {updates_setup, 1248},
     {updates_setup, 1404},
     1u,
     305419888u,
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     2u,
     0u,
     0u,
     0u,
     0u,
     9u,
     1u,
     305419898u,
     3u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {updates_game, 0},
     42,
     0,
     11,
     0},
    {"colour update",
     3u,
     1u,
     1u,
     {updates_setup, 0},
     {updates_setup, 156},
     {updates_setup, 312},
     {updates_setup, 468},
     {updates_setup, 624},
     {updates_setup, 780},
     {updates_setup, 936},
     {updates_setup, 1092},
     {updates_setup, 1248},
     {updates_setup, 1404},
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     305419889u,
     1u,
     0u,
     1u,
     0u,
     0u,
     0u,
     0u,
     2u,
     1u,
     305419897u,
     3u,
     0u,
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     128u,
     0u,
     9u,
     0u,
     0u,
     0u,
     {updates_game, 0},
     42,
     4,
     11,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UpdatesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr UpdatesChange updates_changes[] = {
    {updates_game, 9256, 0x00},  {updates_game, 9257, 0x00},  {updates_game, 9532, 0x00},
    {updates_game, 9533, 0x00},  {updates_game, 9534, 0x00},  {updates_game, 9535, 0x00},
    {updates_game, 9800, 0xb6},  {updates_game, 9801, 0x30},  {updates_game, 9802, 0xea},
    {updates_game, 9803, 0x3a},  {updates_game, 9804, 0x09},  {updates_game, 9805, 0x09},
    {updates_game, 9806, 0x43},  {updates_game, 9807, 0x09},  {updates_game, 11704, 0xb6},
    {updates_game, 11705, 0x30}, {updates_game, 11706, 0xea}, {updates_game, 11707, 0x3a},
    {updates_game, 11708, 0x09}, {updates_game, 11709, 0x09}, {updates_game, 11710, 0x43},
    {updates_game, 11711, 0x09}, {updates_game, 9292, 0x57},  {updates_game, 9293, 0x57},
    {updates_game, 9294, 0x85},  {updates_game, 9295, 0x5b},  {updates_game, 9564, 0x00},
    {updates_game, 9565, 0x00},  {updates_game, 9836, 0x00},  {updates_game, 9504, 0x01},
    {updates_game, 11680, 0x01}, {updates_game, 11710, 0x3a}, {updates_game, 9804, 0x09},
    {updates_game, 9805, 0x09},  {updates_game, 9806, 0x43},  {updates_game, 9807, 0x09},
    {updates_game, 11704, 0xb6}, {updates_game, 11705, 0x30}, {updates_game, 11706, 0xea},
    {updates_game, 11707, 0x3a}, {updates_game, 11710, 0x3a}, {updates_game, 11704, 0xb6},
    {updates_game, 11708, 0x09}, {updates_game, 11709, 0x09}, {updates_game, 11710, 0x43},
    {updates_game, 11711, 0x09},
};

enum UpdatesCalled : uint8_t { updates_calls_direct };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UpdatesCall {
    UpdatesCalled called{};
    uint8_t argument_count{};
    UpdatesRef arguments[4]{};
    UpdatesRef result{};
};

inline constexpr UpdatesCall updates_calls[] = {
    {updates_calls_direct, 4, {{-1, 305419888}, {-1, 305419890}, {-2, 0}, {-1, 157}}, {-1, 1}},
    {updates_calls_direct, 4, {{-1, 305419888}, {-1, 305419897}, {-2, 0}, {-1, 157}}, {-1, 1}},
    {updates_calls_direct, 4, {{-1, 305419889}, {-1, 305419890}, {-2, 0}, {-1, 157}}, {-1, 1}},
    {updates_calls_direct, 4, {{-1, 305419889}, {-1, 305419897}, {-2, 0}, {-1, 157}}, {-1, 1}},
    {updates_calls_direct, 4, {{-1, 305419897}, {-1, 305419888}, {-2, 0}, {-1, 157}}, {-1, 1}},
    {updates_calls_direct, 4, {{-1, 305419889}, {-1, 305419897}, {-2, 0}, {-1, 157}}, {-1, 1}},
    {updates_calls_direct, 4, {{-1, 305419888}, {-1, 305419897}, {-2, 0}, {-1, 157}}, {-1, 1}},
    {updates_calls_direct, 4, {{-1, 305419889}, {-1, 305419890}, {-2, 0}, {-1, 157}}, {-1, 1}},
    {updates_calls_direct, 4, {{-1, 305419889}, {-1, 305419897}, {-2, 0}, {-1, 157}}, {-1, 1}},
    {updates_calls_direct, 4, {{-1, 305419889}, {-1, 305419897}, {-2, 0}, {-1, 10}}, {-1, 1}},
    {updates_calls_direct, 4, {{-1, 305419888}, {-1, 305419897}, {-2, 0}, {-1, 157}}, {-1, 1}},
    {updates_calls_direct, 4, {{-1, 305419889}, {-1, 305419897}, {-2, 0}, {-1, 157}}, {-1, 1}},
};

// End of reference cases qskppsmghm.
// Reference cases, generated: set jymjhxrsjw, 2 cases. Do not edit by hand.
enum ReplyBuffer : int8_t { reply_game, reply_setup, reply_packet };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReplyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReplyCase {
    ReplyRef game_packet{};
    uint8_t game_enable{};
    uint32_t game_from{};
    uint32_t game_to{};
    uint32_t game_phase{};
    ReplyRef game_info0{};
    ReplyRef game_info1{};
    ReplyRef game_info2{};
    ReplyRef game_info3{};
    ReplyRef game_info4{};
    ReplyRef game_info5{};
    ReplyRef game_info6{};
    ReplyRef game_info7{};
    ReplyRef game_info8{};
    ReplyRef game_info9{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    uint8_t game_index1{};
    uint8_t game_index9{};
    uint32_t game_group9{};
    uint8_t setup_host0{};
    uint8_t setup_host1{};
    uint8_t setup_host2{};
    uint8_t setup_host9{};
    uint8_t packet_data[10]{};
    ReplyRef match{};
    uint32_t admission{};
    uint32_t result{};
    bool admission_written{};
    uint32_t admission_after{};
    /// Index into reply_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into reply_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReplyCase reply_cases[] = {
    {{reply_packet, 0},
     1u,
     305419897u,
     305419889u,
     2u,
     {reply_setup, 0},
     {reply_setup, 156},
     {reply_setup, 312},
     {reply_setup, 468},
     {reply_setup, 624},
     {reply_setup, 780},
     {reply_setup, 936},
     {reply_setup, 1092},
     {reply_setup, 1248},
     {reply_setup, 1404},
     1u,
     305419889u,
     1u,
     1u,
     305419897u,
     3u,
     1u,
     9u,
     7u,
     0u,
     2u,
     0u,
     0u,
     {31u, 0u, 121u, 86u, 52u, 18u, 255u, 255u, 255u, 255u},
     {reply_game, 0},
     3u,
     1u,
     false,
     0,
     0,
     2,
     0,
     6},
    {{reply_packet, 0},
     1u,
     305419897u,
     305419889u,
     2u,
     {reply_setup, 0},
     {reply_setup, 156},
     {reply_setup, 312},
     {reply_setup, 468},
     {reply_setup, 624},
     {reply_setup, 780},
     {reply_setup, 936},
     {reply_setup, 1092},
     {reply_setup, 1248},
     {reply_setup, 1404},
     1u,
     305419889u,
     1u,
     1u,
     305419897u,
     3u,
     1u,
     9u,
     7u,
     128u,
     2u,
     0u,
     0u,
     {31u, 0u, 121u, 86u, 52u, 18u, 255u, 255u, 255u, 255u},
     {reply_game, 0},
     3u,
     1u,
     false,
     0,
     2,
     2,
     6,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReplyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReplyChange reply_changes[] = {
    {reply_game, 11684, 0x01},
    {reply_game, 11696, 0x7b},
    {reply_game, 11684, 0x01},
    {reply_game, 11696, 0x7b},
};

enum ReplyCalled : uint8_t {
    reply_calls_receive,
    reply_calls_tick,
    reply_calls_broadcast,
    reply_calls_groups,
    reply_calls_timeout
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReplyCall {
    ReplyCalled called{};
    uint8_t argument_count{};
    ReplyRef arguments[3]{};
    ReplyRef result{};
};

inline constexpr ReplyCall reply_calls[] = {
    {reply_calls_receive, 0, {}, {-1, 10}},
    {reply_calls_tick, 0, {}, {-1, 123}},
    {reply_calls_broadcast, 3, {{-1, 305419889}, {-2, 0}, {-1, 6}}, {-1, 1}},
    {reply_calls_receive, 0, {}, {-1, 0}},
    {reply_calls_groups, 0, {}, {-1, 0}},
    {reply_calls_timeout, 0, {}, {-1, 0}},
    {reply_calls_receive, 0, {}, {-1, 10}},
    {reply_calls_tick, 0, {}, {-1, 123}},
    {reply_calls_broadcast, 3, {{-1, 4294967295}, {-2, 0}, {-1, 6}}, {-1, 1}},
    {reply_calls_receive, 0, {}, {-1, 0}},
    {reply_calls_groups, 0, {}, {-1, 0}},
    {reply_calls_timeout, 0, {}, {-1, 0}},
};
// End of reference cases jymjhxrsjw.

// The directed records in call order, including the type byte.
constexpr uint8_t groups_packet_0[] = {31, 1, 112, 86, 52, 18, 113, 86, 52, 18};
constexpr uint8_t groups_packet_1[] = {31, 1, 113, 86, 52, 18, 255, 255, 255, 255};
constexpr uint8_t groups_packet_2[] = {31, 0, 114, 86, 52, 18, 255, 255, 255, 255};
constexpr uint8_t groups_packet_3[] = {31, 0, 121, 86, 52, 18, 255, 255, 255, 255};
constexpr uint8_t groups_packet_4[] = {31, 0, 113, 86, 52, 18, 255, 255, 255, 255};
constexpr uint8_t groups_packet_5[] = {31, 1, 121, 86, 52, 18, 113, 86, 52, 18};
constexpr std::span<const uint8_t> groups_packets[] = {
    groups_packet_0, groups_packet_1, groups_packet_2, groups_packet_3, groups_packet_2,
    groups_packet_3, groups_packet_1, groups_packet_2, groups_packet_3, groups_packet_3,
    groups_packet_4, groups_packet_5, groups_packet_0, groups_packet_1, groups_packet_2,
    groups_packet_3, groups_packet_0, groups_packet_1, groups_packet_2, groups_packet_3
};
constexpr uint8_t updates_packet_0[] = {
    30, 242, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0,
    0,  0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0,
    0,  0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0,
    0,  0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0,
    0,  0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0,
    3,  0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 193
};
constexpr uint8_t updates_packet_1[] = {
    30, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};
constexpr uint8_t updates_packet_2[] = {
    30, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    87, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};
constexpr uint8_t updates_packet_3[] = {
    30, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};
constexpr uint8_t updates_packet_4[] = {31, 1, 113, 86, 52, 18, 255, 255, 255, 255};
constexpr std::span<const uint8_t> updates_packets[] = {
    updates_packet_0,
    updates_packet_0,
    updates_packet_1,
    updates_packet_1,
    updates_packet_2,
    updates_packet_3,
    updates_packet_0,
    updates_packet_1,
    updates_packet_3,
    updates_packet_4,
    updates_packet_0,
    updates_packet_1
};

struct Packet {
    uint32_t from{}, to{};
    std::vector<uint8_t> data;
};

struct Fixture {
    KingdomsGame game{};
    KingdomsNetSession network{};
    sim::core::units::UnitEnv world{};
    KingdomsPlayerInfo info[11]{};
    Session session{game, network, world, info, {}};
    std::vector<Packet> sent;

    Fixture() {
        session.hooks.context = this;
        session.hooks.direct = [](void* context,
                                  uint32_t from,
                                  uint32_t to,
                                  std::span<const uint8_t> data,
                                  Delivery mode) -> uint32_t {
            OA_CHECK(mode == Delivery::normal);
            static_cast<Fixture*>(context)->sent.push_back({from, to, {data.begin(), data.end()}});
            return 1;
        };
    }

    void seat(size_t i, uint32_t used, uint32_t id, uint8_t status) {
        auto& p = game.players[i];
        p.occupied = used;
        p.directplay_id = id;
        p.status = status;
    }

    template <class Case>
    std::span<Seat> seats(const Case& c) {
        seat(0, c.game_used0, c.game_id0, c.game_status0);
        seat(1, c.game_used1, c.game_id1, c.game_status1);
        seat(9, c.game_used9, c.game_id9, c.game_status9);
        return {game.players, 10};
    }

    template <class Case>
    void hosts(const Case& c) {
        info[0].host = c.setup_host0;
        info[1].host = c.setup_host1;
        info[2].host = c.setup_host2;
        info[9].host = c.setup_host9;
    }

    template <class Case>
    void traffic(const Case& c) {
        seats(c);
        hosts(c);
        seat(2, c.game_used2, c.game_id2, c.game_status2);
        seat(10, c.game_used10, c.game_id10, c.game_status10);
        game.send_enable = c.game_enable;
        game.local_seat = c.game_local;
        game.match_phase = static_cast<int32_t>(c.game_phase);
        game.players[0].index = c.game_index0;
        game.players[1].index = c.game_index1;
        game.players[2].index = c.game_index2;
        game.players[9].index = c.game_index9;
        game.players[0].group = c.game_group0;
        game.players[1].group = c.game_group1;
        game.players[2].group = c.game_group2;
        game.players[9].group = c.game_group9;
    }

    void setup(const UpdatesCase& c) {
        info[0].colour = c.setup_colour0;
        info[1].colour = c.setup_colour1;
        info[9].colour = c.setup_colour9;
        auto bytes = std::as_writable_bytes(std::span(info, 1));
        bytes.front() = static_cast<std::byte>(c.setup_first);
        bytes.back() = static_cast<std::byte>(c.setup_last);
        game.players[0].setup_checksums[0] = c.game_sum0_0;
        game.players[0].setup_checksums[1] = c.game_sum0_1;
        game.players[0].setup_checksums[9] = c.game_sum0_9;
        game.players[1].setup_checksums[0] = c.game_sum1_0;
        game.players[1].setup_checksums[1] = c.game_sum1_1;
        game.players[1].setup_checksums[9] = c.game_sum1_9;
        game.players[2].setup_checksums[0] = c.game_sum2_0;
        game.players[2].setup_checksums[1] = c.game_sum2_1;
        game.players[2].setup_checksums[9] = c.game_sum2_9;
        game.players[9].setup_checksums[0] = c.game_sum9_0;
        game.players[9].setup_checksums[1] = c.game_sum9_1;
        game.players[9].setup_checksums[9] = c.game_sum9_9;
    }
};

// clang-format off
// Reference cases, generated: set qjqmnzgtrh, 10 cases. Do not edit by hand.
enum NoticePlayerBuffer : int8_t { notice_player_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NoticePlayerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NoticePlayerCase {
    const char* name{};
    uint32_t id{};
    uint8_t game_local{};
    uint8_t game_blocked0{};
    uint8_t game_status0{};
    uint32_t game_id0{};
    uint8_t game_blocked9{};
    uint8_t game_status9{};
    uint32_t game_id9{};
    NoticePlayerRef match{};
    /// Index into notice_player_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr NoticePlayerCase notice_player_cases[] = {
    {"host", 20u, 0u, 0u, 1u, 20u, 0u, 3u, 30u, {notice_player_game, 0}, 0, 1},
    {"last", 30u, 0u, 0u, 1u, 20u, 0u, 3u, 30u, {notice_player_game, 0}, 1, 1},
    {"unknown", 10u, 9u, 0u, 1u, 20u, 0u, 3u, 30u, {notice_player_game, 0}, 2, 0},
    {"absent", 4294967295u, 0u, 0u, 1u, 20u, 0u, 3u, 30u, {notice_player_game, 0}, 2, 0},
    {"closed", 30u, 9u, 1u, 1u, 20u, 0u, 4u, 30u, {notice_player_game, 0}, 2, 1},
    {"local block", 20u, 9u, 0u, 1u, 20u, 1u, 3u, 30u, {notice_player_game, 0}, 3, 0},
    {"target block", 30u, 0u, 0u, 1u, 20u, 1u, 3u, 30u, {notice_player_game, 0}, 3, 1},
    {"other value", 30u, 0u, 2u, 1u, 20u, 0u, 3u, 30u, {notice_player_game, 0}, 4, 1},
    {"duplicate", 20u, 0u, 0u, 1u, 20u, 0u, 3u, 20u, {notice_player_game, 0}, 5, 1},
    {"zero", 20u, 0u, 0u, 0u, 20u, 0u, 3u, 30u, {notice_player_game, 0}, 6, 0},
};
enum NoticePlayerCalled : uint8_t { notice_player_calls_post };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NoticePlayerCall {
    NoticePlayerCalled called{};
    uint8_t argument_count{};
    NoticePlayerRef arguments[1]{};
    NoticePlayerRef result{};
};
inline constexpr NoticePlayerCall notice_player_calls[] = {
    {notice_player_calls_post, 1, {{notice_player_game, 9220}}, {-1, 0}},
    {notice_player_calls_post, 1, {{notice_player_game, 11668}}, {-1, 0}},
    {notice_player_calls_post, 1, {{notice_player_game, 11668}}, {-1, 0}},
    {notice_player_calls_post, 1, {{notice_player_game, 11668}}, {-1, 0}},
    {notice_player_calls_post, 1, {{notice_player_game, 11668}}, {-1, 0}},
    {notice_player_calls_post, 1, {{notice_player_game, 9220}}, {-1, 0}},
};
// End of reference cases qjqmnzgtrh.
// clang-format on

void check_death_notices() {
    auto f = std::make_unique<Fixture>();
    auto& game = f->game;
    for (const auto& c : notice_player_cases) {
        game.local_seat = c.game_local;
        game.players[0].status = c.game_status0;
        game.players[0].send_block = c.game_blocked0;
        game.players[0].directplay_id = c.game_id0;
        game.players[9].status = c.game_status9;
        game.players[9].send_block = c.game_blocked9;
        game.players[9].directplay_id = c.game_id9;
        const auto* seat = net_death_notice_player(game, c.id);
        OA_CHECK((seat != nullptr) == (c.call_count == 1));
        if (seat && c.call_count) {
            const auto& post = notice_player_calls[c.first_call];
            OA_CHECK(post.called == notice_player_calls_post);
            OA_CHECK(post.arguments[0].buffer == notice_player_game);
            const auto at =
                reinterpret_cast<const uint8_t*>(seat) - reinterpret_cast<const uint8_t*>(&game);
            OA_CHECK(at == post.arguments[0].offset);
        }
    }
}

void check_seats() {
    constexpr auto rules = setup_seat_rules;
    auto f = std::make_unique<Fixture>();
    for (const auto& c : machine_cases)
        OA_CHECK((shared::first_machine_player_id<Seat, Access>(f->seats(c), rules) == c.result));
    for (const auto& c : human_cases)
        OA_CHECK((shared::first_id_with_status<Seat, Access>(f->seats(c), 1, rules) == c.result));
    for (const auto& c : index_cases)
        OA_CHECK((shared::seat_index_of<Seat, Access>(f->seats(c), c.id, rules) == c.result));
    for (const auto& c : lookup_cases) {
        const auto* found = shared::seat_of_id<Seat, Access>(f->seats(c), c.id, rules);
        OA_CHECK((found != nullptr) == (c.result.buffer == lookup_game));
        if (found) {
            const auto at = reinterpret_cast<const uint8_t*>(found) -
                            reinterpret_cast<const uint8_t*>(&f->game);
            OA_CHECK(at == c.result.offset);
        }
    }
    for (const auto& c : identity_cases)
        OA_CHECK((shared::seat_id<Seat, Access>(f->seats(c), c.slot, rules) == c.result));
    for (const auto& c : host_cases) {
        f->seats(c);
        f->hosts(c);
        OA_CHECK(net_setup_host_id(f->session) == c.result);
    }
    for (const auto& c : vacancy_cases) {
        const auto seats = f->seats(c);
        const uint32_t busy[] = {
            c.game_busy2,
            c.game_busy3,
            c.game_busy4,
            c.game_busy5,
            c.game_busy6,
            c.game_busy7,
            c.game_busy8
        };
        for (size_t i = 0; i < std::size(busy); ++i)
            seats[i + 2].occupied = busy[i];
        OA_CHECK((shared::free_seat_index<Seat, Access>(seats, rules) == c.result));
    }
}

template <class Case, class Change, class Call, size_t N>
void check_traffic(
    const Case& c,
    const Change* changes,
    const Call (&calls)[N],
    const std::span<const uint8_t> (&packets)[N],
    void (*run)(Session&)
) {
    auto f = std::make_unique<Fixture>();
    f->traffic(c);
    if constexpr (std::is_same_v<Case, UpdatesCase>)
        f->setup(c);
    auto expected = std::make_unique<KingdomsGame>(f->game);
    const auto info = std::to_array(f->info);
    for (size_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = changes[i];
        OA_CHECK(change.buffer == c.match.buffer);
        if (change.offset < sizeof *expected)
            reinterpret_cast<uint8_t*>(expected.get())[change.offset] = change.value;
        else
            OA_CHECK(false);
    }
    run(f->session);
    OA_CHECK(std::memcmp(expected.get(), &f->game, sizeof f->game) == 0);
    OA_CHECK(std::memcmp(info.data(), f->info, sizeof f->info) == 0);
    OA_CHECK(f->sent.size() == c.call_count);
    for (size_t i = 0; i < c.call_count && i < f->sent.size(); ++i) {
        const auto& sent = f->sent[i];
        const auto& call = calls[c.first_call + i];
        OA_CHECK(call.argument_count == 4);
        OA_CHECK(sent.from == call.arguments[0].offset);
        OA_CHECK(sent.to == call.arguments[1].offset);
        OA_CHECK(call.arguments[2].buffer == -2);
        OA_CHECK(sent.data.size() == static_cast<size_t>(call.arguments[3].offset));
        OA_CHECK(std::ranges::equal(sent.data, packets[c.first_call + i]));
    }
}

/// Records the order of the session calls while a host answers a mirrored seat.
struct ReplyLog {
    std::vector<ReplyCalled> calls;
    uint32_t sender{};
    std::vector<uint8_t> bytes;
};

void check_group_reply(const ReplyCase& c) {
    auto f = std::make_unique<Fixture>();
    f->seat(1, c.game_used1, c.game_id1, c.game_status1);
    f->seat(9, c.game_used9, c.game_id9, c.game_status9);
    f->hosts(c);
    f->game.send_enable = c.game_enable;
    f->game.match_phase = static_cast<int32_t>(c.game_phase);
    f->game.players[1].index = c.game_index1;
    f->game.players[9].index = c.game_index9;
    f->game.players[9].group = c.game_group9;
    f->network.receive_from = c.game_from;
    f->network.receive_to = c.game_to;
    auto data = std::to_array(c.packet_data);
    f->session.packet = data;
    ReplyLog log;
    auto& hooks = f->session.hooks;
    hooks.context = &log;
    hooks.receive = [](void* context,
                       std::span<uint8_t> packet,
                       KingdomsNetSession&,
                       SessionNotice&) -> size_t {
        auto& calls = static_cast<ReplyLog*>(context)->calls;
        const bool first = calls.empty();
        calls.push_back(reply_calls_receive);
        return first ? packet.size() : 0;
    };
    hooks.tick = [](void* context) -> uint32_t {
        static_cast<ReplyLog*>(context)->calls.push_back(reply_calls_tick);
        return 123;
    };
    hooks.broadcast = [](void* context,
                         uint32_t from,
                         std::span<const uint8_t> bytes,
                         Delivery mode) -> uint32_t {
        auto& sent = *static_cast<ReplyLog*>(context);
        sent.calls.push_back(reply_calls_broadcast);
        sent.sender = from;
        sent.bytes.assign(bytes.begin(), bytes.end());
        OA_CHECK(mode == Delivery::normal);
        return 1;
    };
    hooks.groups = [](void* context) {
        static_cast<ReplyLog*>(context)->calls.push_back(reply_calls_groups);
    };
    hooks.timeout = [](void* context) {
        static_cast<ReplyLog*>(context)->calls.push_back(reply_calls_timeout);
    };
    auto expected = std::make_unique<KingdomsGame>(f->game);
    for (size_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = reply_changes[i];
        OA_CHECK(change.buffer == reply_game);
        reinterpret_cast<uint8_t*>(expected.get())[change.offset] = change.value;
    }
    OA_CHECK(net_dispatch_records(f->session) == c.result);
    OA_CHECK(std::memcmp(&f->game, expected.get(), sizeof f->game) == 0);
    OA_CHECK(std::ranges::equal(data, c.packet_data));
    OA_CHECK(log.calls.size() == c.call_count);
    for (size_t i = 0; i < c.call_count && i < log.calls.size(); ++i) {
        const auto& call = reply_calls[c.first_call + i];
        OA_CHECK(log.calls[i] == call.called);
        if (call.called == reply_calls_broadcast) {
            constexpr uint8_t reply[] = {0x20, 0x79, 0x56, 0x34, 0x12, 7};
            OA_CHECK(log.sender == call.arguments[0].offset);
            OA_CHECK(log.bytes.size() == static_cast<size_t>(call.arguments[2].offset));
            OA_CHECK(std::ranges::equal(log.bytes, reply));
        }
    }
}

void check_colour_reply() {
    auto f = std::make_unique<Fixture>();
    const auto& c = updates_cases[std::size(updates_cases) - 1];
    f->traffic(c);
    uint8_t buffer[2]{};
    f->session.packet = buffer;
    auto& hooks = f->session.hooks;
    hooks.receive =
        [](void*, std::span<uint8_t> data, KingdomsNetSession&, SessionNotice&) -> size_t {
        if (data.front())
            return 0;
        data[0] = 23;
        data[1] = 9;
        return 2;
    };
    hooks.tick = [](void*) -> uint32_t { return 123; };
    hooks.timeout = [](void*) {};
    hooks.groups = [](void*) {};
    f->network.receive_from = c.game_id9;
    f->network.receive_to = c.game_id1;
    OA_CHECK(net_dispatch_records(f->session) == 1);
    OA_CHECK(f->info[1].colour == c.setup_colour1);
    OA_CHECK(f->sent.size() == 1);
    if (!f->sent.empty())
        OA_CHECK(std::ranges::equal(f->sent.front().data, updates_packets[c.first_call]));
}

void check_path(const PathCase& c) {
    movement::Navigator nav{};
    nav.unit = 1;
    nav.flags = c.nav_flags;
    nav.point_count = c.nav_count;
    nav.anchor_x = c.nav_points[0];
    nav.anchor_z = c.nav_points[1];
    nav.goal_cell_x = c.nav_points[2];
    nav.goal_cell_z = c.nav_points[3];
    const movement::PathWaypoint third{c.nav_points[4], c.nav_points[5]};
    std::memcpy(nav.points, &third, sizeof third);
    KingdomsUnit unit{};
    unit.motion = 1;
    unit.def = 1;
    unit.seat = 1;
    unit.footprint_x = c.unit_fx;
    unit.footprint_z = c.unit_fz;
    unit.squad_index = c.unit_slot;
    movement::Motion motion{};
    motion.rest_heading = c.motion_heading;
    motion.flags = c.motion_flags;
    KingdomsUnitDef definition{};
    definition.trait_flags = c.definition_traits;
    definition.min_water_depth = c.definition_depth;
    Seat player{};
    player.squads = 1;
    orders::SquadSlot slots[100]{};
    slots[1].occupied = static_cast<int32_t>(c.squads_occupied);
    slots[1].ground_top_speed = c.squads_land;
    slots[1].floater_top_speed = c.squads_water;
    auto game = std::make_unique<KingdomsGame>();
    game->map_pixels_x = static_cast<int32_t>(c.game_width);
    game->map_pixels_y = static_cast<int32_t>(c.game_height);
    std::array<uint8_t, 32> words{};
    words.fill(0xa5);
    oa::netgame::store_u32(words.data(), c.words_first);
    oa::netgame::BitWriter writer{};
    oa::netgame::bit_writer_attach(
        &writer, words.data(), c.cursor_capacity, c.cursor_word, c.cursor_bit
    );
    auto expected = words;
    auto after = nav;
    uint32_t cursor[] = {c.cursor_word, c.cursor_bit, c.cursor_capacity};
    for (size_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = path_changes[i];
        if (change.buffer == path_nav && change.offset < sizeof after)
            reinterpret_cast<uint8_t*>(&after)[change.offset] = change.value;
        else if (change.buffer == path_cursor && change.offset < sizeof cursor)
            reinterpret_cast<uint8_t*>(cursor)[change.offset] = change.value;
        else if (change.buffer == path_words && change.offset < expected.size())
            expected[change.offset] = change.value;
        else
            OA_CHECK(false);
    }
    net_pack_path_state(
        nav, unit, motion, definition, &player, slots, *game, c.game_xbits, c.game_zbits, writer
    );
    OA_CHECK(writer.error == oa::netgame::WireError::ok);
    OA_CHECK(writer.word_index == cursor[0]);
    OA_CHECK(writer.bit_position == cursor[1]);
    OA_CHECK(writer.capacity_words == cursor[2]);
    OA_CHECK(words == expected);
    OA_CHECK(std::memcmp(&nav, &after, sizeof nav) == 0);
}

// clang-format off
// Reference cases, generated: set wypvjkhmsr, 32 cases. Do not edit by hand.
enum PathChangeBuffer : int8_t { path_change_path, path_change_unit, path_change_motion };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathChangeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PathChangeCase {
    const char* name{};
    PathChangeRef nav{};
    PathChangeRef path_unit{};
    uint8_t path_flags{};
    PathChangeRef unit_motion{};
    uint16_t motion_flags{};
    uint32_t result{};
};
inline constexpr PathChangeCase path_change_cases[] = {
    {"path 0 motion 0", {path_change_path, 0}, {path_change_unit, 0}, 0u, {path_change_motion, 0}, 0u, 0u},
    {"path 0 motion 4", {path_change_path, 0}, {path_change_unit, 0}, 0u, {path_change_motion, 0}, 4u, 1u},
    {"path 0 motion 65531", {path_change_path, 0}, {path_change_unit, 0}, 0u, {path_change_motion, 0}, 65531u, 0u},
    {"path 0 motion 65535", {path_change_path, 0}, {path_change_unit, 0}, 0u, {path_change_motion, 0}, 65535u, 1u},
    {"path 4 motion 0", {path_change_path, 0}, {path_change_unit, 0}, 4u, {path_change_motion, 0}, 0u, 1u},
    {"path 4 motion 4", {path_change_path, 0}, {path_change_unit, 0}, 4u, {path_change_motion, 0}, 4u, 0u},
    {"path 4 motion 65531", {path_change_path, 0}, {path_change_unit, 0}, 4u, {path_change_motion, 0}, 65531u, 1u},
    {"path 4 motion 65535", {path_change_path, 0}, {path_change_unit, 0}, 4u, {path_change_motion, 0}, 65535u, 0u},
    {"path 8 motion 0", {path_change_path, 0}, {path_change_unit, 0}, 8u, {path_change_motion, 0}, 0u, 1u},
    {"path 8 motion 4", {path_change_path, 0}, {path_change_unit, 0}, 8u, {path_change_motion, 0}, 4u, 1u},
    {"path 8 motion 65531", {path_change_path, 0}, {path_change_unit, 0}, 8u, {path_change_motion, 0}, 65531u, 1u},
    {"path 8 motion 65535", {path_change_path, 0}, {path_change_unit, 0}, 8u, {path_change_motion, 0}, 65535u, 1u},
    {"path 12 motion 0", {path_change_path, 0}, {path_change_unit, 0}, 12u, {path_change_motion, 0}, 0u, 1u},
    {"path 12 motion 4", {path_change_path, 0}, {path_change_unit, 0}, 12u, {path_change_motion, 0}, 4u, 1u},
    {"path 12 motion 65531", {path_change_path, 0}, {path_change_unit, 0}, 12u, {path_change_motion, 0}, 65531u, 1u},
    {"path 12 motion 65535", {path_change_path, 0}, {path_change_unit, 0}, 12u, {path_change_motion, 0}, 65535u, 1u},
    {"path 243 motion 0", {path_change_path, 0}, {path_change_unit, 0}, 243u, {path_change_motion, 0}, 0u, 0u},
    {"path 243 motion 4", {path_change_path, 0}, {path_change_unit, 0}, 243u, {path_change_motion, 0}, 4u, 1u},
    {"path 243 motion 65531", {path_change_path, 0}, {path_change_unit, 0}, 243u, {path_change_motion, 0}, 65531u, 0u},
    {"path 243 motion 65535", {path_change_path, 0}, {path_change_unit, 0}, 243u, {path_change_motion, 0}, 65535u, 1u},
    {"path 247 motion 0", {path_change_path, 0}, {path_change_unit, 0}, 247u, {path_change_motion, 0}, 0u, 1u},
    {"path 247 motion 4", {path_change_path, 0}, {path_change_unit, 0}, 247u, {path_change_motion, 0}, 4u, 0u},
    {"path 247 motion 65531", {path_change_path, 0}, {path_change_unit, 0}, 247u, {path_change_motion, 0}, 65531u, 1u},
    {"path 247 motion 65535", {path_change_path, 0}, {path_change_unit, 0}, 247u, {path_change_motion, 0}, 65535u, 0u},
    {"path 251 motion 0", {path_change_path, 0}, {path_change_unit, 0}, 251u, {path_change_motion, 0}, 0u, 1u},
    {"path 251 motion 4", {path_change_path, 0}, {path_change_unit, 0}, 251u, {path_change_motion, 0}, 4u, 1u},
    {"path 251 motion 65531", {path_change_path, 0}, {path_change_unit, 0}, 251u, {path_change_motion, 0}, 65531u, 1u},
    {"path 251 motion 65535", {path_change_path, 0}, {path_change_unit, 0}, 251u, {path_change_motion, 0}, 65535u, 1u},
    {"path 255 motion 0", {path_change_path, 0}, {path_change_unit, 0}, 255u, {path_change_motion, 0}, 0u, 1u},
    {"path 255 motion 4", {path_change_path, 0}, {path_change_unit, 0}, 255u, {path_change_motion, 0}, 4u, 1u},
    {"path 255 motion 65531", {path_change_path, 0}, {path_change_unit, 0}, 255u, {path_change_motion, 0}, 65531u, 1u},
    {"path 255 motion 65535", {path_change_path, 0}, {path_change_unit, 0}, 255u, {path_change_motion, 0}, 65535u, 1u},
};
// End of reference cases wypvjkhmsr.
// clang-format on

void check_path_changes() {
    for (const auto& c : path_change_cases) {
        movement::Navigator nav{};
        nav.flags = c.path_flags;
        movement::Motion motion{};
        motion.flags = c.motion_flags;
        OA_CHECK(net_path_changed(nav, motion) == c.result);
    }
}
} // namespace

int main() {
    check_path_changes();
    check_death_notices();
    check_seats();
    check_colour_reply();
    for (const auto& c : reply_cases)
        check_group_reply(c);
    for (const auto& c : groups_cases)
        check_traffic(c, groups_changes, groups_calls, groups_packets, net_exchange_machine_group);
    for (const auto& c : updates_cases)
        check_traffic(c, updates_changes, updates_calls, updates_packets, net_send_player_setup);
    for (const auto& c : path_cases)
        check_path(c);
    return oa::test::check_exit_status();
}
