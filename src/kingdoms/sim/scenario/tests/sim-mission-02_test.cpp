// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Triggers, start placement and mission commands of the map script.

#include "oa/kingdoms/sim/scenario.hpp"

#include "oa/base/rand15.hpp"
#include "oa/kingdoms/sim/orders/order_choice.hpp"
#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <optional>
#include <span>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

namespace script = oa::kingdoms::sim::scenario::map_script;

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsMatchSettings;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsPlayerInfo;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using script::CommandWords;
using script::MapScript;
using script::MapScriptHolder;
using script::MapScriptHooks;
namespace sim = oa::kingdoms::sim;
namespace bank = oa::data::save_bank;
using sim::map::CellPoint;
using script::ScriptValue;
using script::TriggerRect;

static_assert(sizeof(KingdomsPlayerInfo::side) == 1);
static_assert(sizeof(KingdomsPlayerInfo::colour) == 1);

constexpr uint32_t k_alive = 0x01000000u;
constexpr uint32_t k_armed = 0x80000000u;
constexpr int32_t k_snap_height = 9 << 16;

// Reference cases, generated: set vvzssmkryv, 4 cases. Do not edit by hand.
enum ContainsBuffer : int8_t { contains_rect, contains_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ContainsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ContainsCase {
    ContainsRef rect_ref{};
    ContainsRef unit_ref{};
    int16_t rect_x{};
    int16_t rect_z{};
    int16_t rect_fx{};
    int16_t rect_fz{};
    int32_t rect_radius{};
    int16_t unit_x{};
    int16_t unit_z{};
    uint8_t result{};
};

inline constexpr ContainsCase contains_cases[] = {
    {{contains_rect, 0}, {contains_unit, 0}, -5, 9, 45, -30, 19, 14, 9, 1u},
    {{contains_rect, 0}, {contains_unit, 0}, -5, 9, 45, -30, 19, 14, 13, 0u},
    {{contains_rect, 0}, {contains_unit, 0}, -5, 9, 45, -30, 19, -6, -10, 1u},
    {{contains_rect, 0}, {contains_unit, 0}, -5, 9, 45, -30, 19, -6, -11, 0u},
};
// End of reference cases vvzssmkryv.

// Reference cases, generated: set yqxyngyxxy, 1 case. Do not edit by hand.
enum CreateScriptBuffer : int8_t {
    create_script_holder,
    create_script_script,
    create_script_registry
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CreateScriptRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CreateScriptCase {
    CreateScriptRef holder_ref{};
    CreateScriptRef registry_ptr{};
    CreateScriptRef result{};
    /// Index into create_script_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CreateScriptCase create_script_cases[] = {
    {{create_script_holder, 0}, {create_script_registry, 0}, {create_script_holder, 0}, 0, 3},
};

enum CreateScriptCalled : uint8_t {
    create_script_calls_allocate,
    create_script_calls_init,
    create_script_calls_attach
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CreateScriptCall {
    CreateScriptCalled called{};
    uint8_t argument_count{};
    CreateScriptRef arguments[2]{};
    CreateScriptRef result{};
};

inline constexpr CreateScriptCall create_script_calls[] = {
    {create_script_calls_allocate, 1, {{-1, 2728}}, {create_script_script, 0}},
    {create_script_calls_init, 2, {{create_script_script, 0}, {-3, 0}}, {create_script_script, 0}},
    {create_script_calls_attach,
     2,
     {{create_script_script, 0}, {create_script_registry, 0}},
     {-1, 0}},
};
// End of reference cases yqxyngyxxy.

// Reference cases, generated: set stxhgwrtmx, 6 cases. Do not edit by hand.
enum CreatedBuffer : int8_t { created_script, created_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CreatedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CreatedCase {
    CreatedRef script_ref{};
    CreatedRef unit_ref{};
    CreatedRef script_last{};
    int32_t script_count{};
    uint16_t unit_slot{};
    uint8_t unit_seat{};
    uint32_t unit_remaining{};
    uint32_t unit_flags{};
    /// Index into created_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into created_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CreatedCase created_cases[] = {
    {{created_script, 0},
     {created_unit, 0},
     {-1, 0},
     0,
     9u,
     6u,
     2147483648u,
     16777216u,
     0,
     1,
     0,
     1},
    {{created_script, 0},
     {created_unit, 0},
     {-1, 0},
     0,
     9u,
     6u,
     3212836864u,
     16777216u,
     1,
     0,
     1,
     0},
    {{created_script, 0},
     {created_unit, 0},
     {-1, 0},
     0,
     9u,
     6u,
     2147483649u,
     16777216u,
     1,
     0,
     1,
     0},
    {{created_script, 0},
     {created_unit, 0},
     {-1, 0},
     0,
     9u,
     6u,
     4286578688u,
     16777216u,
     1,
     0,
     1,
     0},
    {{created_script, 0},
     {created_unit, 0},
     {-1, 0},
     0,
     9u,
     6u,
     4290772992u,
     16777216u,
     1,
     1,
     1,
     1},
    {{created_script, 0},
     {created_unit, 0},
     {-1, 0},
     0,
     9u,
     6u,
     2139095041u,
     16777217u,
     2,
     1,
     2,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CreatedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CreatedChange created_changes[] = {
    {created_unit, 215, 0x80},
    {created_unit, 215, 0x80},
    {created_unit, 215, 0x80},
};

enum CreatedCalled : uint8_t { created_calls_invoke };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CreatedCall {
    CreatedCalled called{};
    uint8_t argument_count{};
    CreatedRef arguments[9]{};
    CreatedRef result{};
};

inline constexpr CreatedCall created_calls[] = {
    {created_calls_invoke,
     9,
     {{created_script, 0}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 9}, {-1, 6}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {created_calls_invoke,
     9,
     {{created_script, 0}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 9}, {-1, 6}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {created_calls_invoke,
     9,
     {{created_script, 0}, {-3, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 9}, {-1, 6}, {-1, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases stxhgwrtmx.

// Reference cases, generated: set thrkwnwhkq, 1 case. Do not edit by hand.
enum ShakeBuffer : int8_t { shake_script, shake_line, shake_args };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShakeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShakeCase {
    ShakeRef script_ref{};
    ShakeRef line_ref{};
    uint32_t argc{};
    ShakeRef args_ref{};
    ShakeRef script_last{};
    int32_t script_count{};
    uint32_t args_strength{};
    uint32_t args_duration{};
    uint32_t result{};
    /// Index into shake_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ShakeCase shake_cases[] = {
    {{shake_script, 0},
     {shake_line, 0},
     2u,
     {shake_args, 0},
     {-1, 0},
     0,
     546u,
     925660159u,
     0u,
     0,
     1},
};

enum ShakeCalled : uint8_t { shake_calls_blend };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShakeCall {
    ShakeCalled called{};
    uint8_t argument_count{};
    ShakeRef arguments[2]{};
    ShakeRef result{};
};

inline constexpr ShakeCall shake_calls[] = {
    {shake_calls_blend, 2, {{-1, 546}, {-1, 2000000}}, {-1, 0}},
};
// End of reference cases thrkwnwhkq.

// Reference cases, generated: set vgptxpzpkv, 1 case. Do not edit by hand.
enum CueBuffer : int8_t { cue_sound, cue_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CueRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CueCase {
    CueRef sound_ref{};
    uint32_t kind{};
    CueRef match{};
    int32_t result{};
    /// Index into cue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CueCase cue_cases[] = {
    {{cue_sound, 0}, 10u, {cue_game, 0}, 0, 0, 1},
};

enum CueCalled : uint8_t { cue_calls_play };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CueCall {
    CueCalled called{};
    uint8_t argument_count{};
    CueRef arguments[4]{};
    CueRef result{};
};

inline constexpr CueCall cue_calls[] = {
    {cue_calls_play, 4, {{cue_sound, 0}, {-1, 2}, {-1, 0}, {-1, 127}}, {-1, 0}},
};
// End of reference cases vgptxpzpkv.

// Reference cases, generated: set gzhwhgjgpg, 1 case. Do not edit by hand.
enum DestroyedBuffer : int8_t { destroyed_holder, destroyed_unit, destroyed_script };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DestroyedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DestroyedCase {
    DestroyedRef holder_ref{};
    DestroyedRef unit_ref{};
    uint8_t holder_loaded{};
    DestroyedRef holder_script{};
    uint16_t unit_slot{};
    uint8_t unit_seat{};
    uint32_t unit_remaining{};
    uint32_t unit_flags{};
    DestroyedRef script_last{};
    int32_t script_count{};
    /// Index into destroyed_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DestroyedCase destroyed_cases[] = {
    {{destroyed_holder, 0},
     {destroyed_unit, 0},
     0u,
     {destroyed_script, 0},
     9u,
     0u,
     0u,
     0u,
     {-1, 0},
     0,
     0,
     1},
};

enum DestroyedCalled : uint8_t { destroyed_calls_invoke };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DestroyedCall {
    DestroyedCalled called{};
    uint8_t argument_count{};
    DestroyedRef arguments[9]{};
    DestroyedRef result{};
};

inline constexpr DestroyedCall destroyed_calls[] = {
    {destroyed_calls_invoke,
     9,
     {{destroyed_script, 0},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 1},
      {-1, 9},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
};
// End of reference cases gzhwhgjgpg.

// Reference cases, generated: set yxhnvngmjn, 1 case. Do not edit by hand.
enum LoadScriptBuffer : int8_t { load_script_holder, load_script_bank, load_script_script };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadScriptRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadScriptCase {
    LoadScriptRef holder_ref{};
    LoadScriptRef bank_ref{};
    uint8_t holder_loaded{};
    LoadScriptRef holder_script{};
    LoadScriptRef script_last{};
    int32_t script_count{};
    /// Index into load_script_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_script_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadScriptCase load_script_cases[] = {
    {{load_script_holder, 0},
     {load_script_bank, 0},
     0u,
     {load_script_script, 0},
     {-1, 0},
     0,
     0,
     1,
     0,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadScriptChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadScriptChange load_script_changes[] = {
    {load_script_holder, 4, 0x01},
};

enum LoadScriptCalled : uint8_t {
    load_script_calls_account,
    load_script_calls_blob,
    load_script_calls_pieces,
    load_script_calls_triggers
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadScriptCall {
    LoadScriptCalled called{};
    uint8_t argument_count{};
    LoadScriptRef arguments[2]{};
    LoadScriptRef result{};
};

inline constexpr LoadScriptCall load_script_calls[] = {
    {load_script_calls_account, 2, {{load_script_bank, 0}, {-3, 0}}, {-1, 1}},
    {load_script_calls_blob, 2, {{load_script_bank, 0}, {-3, 0}}, {-1, 1}},
    {load_script_calls_pieces, 2, {{load_script_script, 0}, {load_script_bank, 0}}, {-1, 0}},
    {load_script_calls_triggers, 2, {{load_script_script, 0}, {load_script_bank, 0}}, {-1, 0}},
};
// End of reference cases yxhnvngmjn.

// Reference cases, generated: set skyrxwrrwz, 1 case. Do not edit by hand.
enum LoadSlotsBuffer : int8_t { load_slots_script, load_slots_bank, load_slots_rect };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadSlotsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadSlotsCase {
    LoadSlotsRef script_ref{};
    LoadSlotsRef bank_ref{};
    LoadSlotsRef script_last{};
    int32_t script_count{};
    int16_t rect_x{};
    int16_t rect_z{};
    int16_t rect_fx{};
    int16_t rect_fz{};
    int32_t rect_radius{};
    /// Index into load_slots_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_slots_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadSlotsCase load_slots_cases[] = {
    {{load_slots_script, 0},
     {load_slots_bank, 0},
     {load_slots_rect, 0},
     3,
     0,
     0,
     0,
     0,
     0,
     0,
     1,
     0,
     18},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadSlotsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadSlotsChange load_slots_changes[] = {
    {load_slots_script, 2724, 0x01},
};

enum LoadSlotsCalled : uint8_t {
    load_slots_calls_account,
    load_slots_calls_alloc,
    load_slots_calls_load
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadSlotsCall {
    LoadSlotsCalled called{};
    uint8_t argument_count{};
    LoadSlotsRef arguments[2]{};
    LoadSlotsRef result{};
};

inline constexpr LoadSlotsCall load_slots_calls[] = {
    {load_slots_calls_account, 2, {{load_slots_bank, 0}, {-2, 0}}, {-1, 0}},
    {load_slots_calls_account, 2, {{load_slots_bank, 0}, {-2, 0}}, {-1, 0}},
    {load_slots_calls_account, 2, {{load_slots_bank, 0}, {-2, 0}}, {-1, 0}},
    {load_slots_calls_account, 2, {{load_slots_bank, 0}, {-2, 0}}, {-1, 0}},
    {load_slots_calls_account, 2, {{load_slots_bank, 0}, {-2, 0}}, {-1, 0}},
    {load_slots_calls_account, 2, {{load_slots_bank, 0}, {-2, 0}}, {-1, 0}},
    {load_slots_calls_account, 2, {{load_slots_bank, 0}, {-2, 0}}, {-1, 0}},
    {load_slots_calls_account, 2, {{load_slots_bank, 0}, {-2, 0}}, {-1, 0}},
    {load_slots_calls_account, 2, {{load_slots_bank, 0}, {-2, 0}}, {-1, 0}},
    {load_slots_calls_account, 2, {{load_slots_bank, 0}, {-2, 0}}, {-1, 0}},
    {load_slots_calls_account, 2, {{load_slots_bank, 0}, {-2, 0}}, {-1, 0}},
    {load_slots_calls_account, 2, {{load_slots_bank, 0}, {-2, 0}}, {-1, 0}},
    {load_slots_calls_account, 2, {{load_slots_bank, 0}, {-2, 0}}, {-1, 0}},
    {load_slots_calls_account, 2, {{load_slots_bank, 0}, {-2, 0}}, {-1, 0}},
    {load_slots_calls_account, 2, {{load_slots_bank, 0}, {-2, 0}}, {-1, 0}},
    {load_slots_calls_account, 2, {{load_slots_bank, 0}, {-2, 0}}, {-1, 1}},
    {load_slots_calls_alloc, 1, {{-1, 12}}, {load_slots_rect, 0}},
    {load_slots_calls_load, 2, {{load_slots_rect, 0}, {load_slots_bank, 0}}, {load_slots_rect, 0}},
};
// End of reference cases skyrxwrrwz.

// Reference cases, generated: set xyygwkvqkq, 1 case. Do not edit by hand.
enum MapStartBuffer : int8_t { map_start_holder, map_start_script, map_start_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MapStartRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MapStartCase {
    MapStartRef holder_ref{};
    uint8_t holder_loaded{};
    MapStartRef holder_script{};
    MapStartRef script_last{};
    int32_t script_count{};
    uint8_t game_roster{};
    MapStartRef game_info{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint8_t game_index{};
    int32_t game_width{};
    int32_t game_height{};
    MapStartRef match{};
    /// Index into map_start_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MapStartCase map_start_cases[] = {
    {{map_start_holder, 0},
     0u,
     {map_start_script, 0},
     {-1, 0},
     0,
     4u,
     {-1, 0},
     0u,
     0u,
     0u,
     0,
     0,
     {map_start_game, 0},
     0,
     3},
};

enum MapStartCalled : uint8_t {
    map_start_calls_invoke,
    map_start_calls_marker,
    map_start_calls_view
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MapStartCall {
    MapStartCalled called{};
    uint8_t argument_count{};
    MapStartRef arguments[9]{};
    MapStartRef result{};
};

inline constexpr MapStartCall map_start_calls[] = {
    {map_start_calls_invoke,
     9,
     {{map_start_script, 0},
      {-3, 0},
      {-1, 0},
      {-1, 1},
      {-1, 1},
      {-1, 4},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {map_start_calls_marker, 3, {{-1, 0}, {-2, 0}, {-1, 4}}, {-1, 0}},
    {map_start_calls_view, 3, {{-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases xyygwkvqkq.

// Reference cases, generated: set hwwxnvynph, 14 cases. Do not edit by hand.
enum MissionBuffer : int8_t {
    mission_script,
    mission_line,
    mission_args,
    mission_game,
    mission_units,
    mission_definition
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MissionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MissionCase {
    const char* name{};
    MissionRef script_ref{};
    MissionRef line_ref{};
    uint32_t argc{};
    MissionRef args_ref{};
    MissionRef script_last{};
    int32_t script_count{};
    uint32_t args_id{};
    uint32_t args_percent{};
    MissionRef game_first{};
    MissionRef game_last{};
    uint32_t units_flags{};
    uint32_t units_mana{};
    MissionRef units_def{};
    uint32_t definition_maximum{};
    MissionRef match{};
    uint32_t result{};
    /// Index into mission_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr MissionCase mission_cases[] = {
    {"SetAttribute HealthPercentage",
     {mission_script, 0},
     {mission_line, 0},
     2u,
     {mission_args, 0},
     {-1, 0},
     0,
     1u,
     50000u,
     {mission_units, 0},
     {mission_units, 312},
     16777216u,
     0u,
     {mission_definition, 0},
     60000u,
     {mission_game, 0},
     0u,
     0,
     2},
    {"SetAttribute ManaPercentage",
     {mission_script, 0},
     {mission_line, 0},
     2u,
     {mission_args, 0},
     {-1, 0},
     0,
     1u,
     50u,
     {mission_units, 0},
     {mission_units, 312},
     16777216u,
     2139095041u,
     {mission_definition, 0},
     60000u,
     {mission_game, 0},
     0u,
     2,
     3},
    {"SetAttribute ManaPercentage",
     {mission_script, 0},
     {mission_line, 0},
     2u,
     {mission_args, 0},
     {-1, 0},
     0,
     1u,
     50u,
     {mission_units, 0},
     {mission_units, 312},
     16777216u,
     4290847557u,
     {mission_definition, 0},
     60000u,
     {mission_game, 0},
     0u,
     5,
     4},
    {"SetAttribute ManaPercentage",
     {mission_script, 0},
     {mission_line, 0},
     2u,
     {mission_args, 0},
     {-1, 0},
     0,
     1u,
     0u,
     {mission_units, 0},
     {mission_units, 312},
     16777216u,
     2139095040u,
     {mission_definition, 0},
     60000u,
     {mission_game, 0},
     0u,
     9,
     2},
    {"SetAttribute ManaPercentage",
     {mission_script, 0},
     {mission_line, 0},
     2u,
     {mission_args, 0},
     {-1, 0},
     0,
     1u,
     50u,
     {mission_units, 0},
     {mission_units, 312},
     16777216u,
     2139095040u,
     {mission_definition, 0},
     60000u,
     {mission_game, 0},
     0u,
     11,
     2},
    {"SetAttribute ManaPercentage",
     {mission_script, 0},
     {mission_line, 0},
     2u,
     {mission_args, 0},
     {-1, 0},
     0,
     1u,
     4294967246u,
     {mission_units, 0},
     {mission_units, 312},
     16777216u,
     2139095040u,
     {mission_definition, 0},
     60000u,
     {mission_game, 0},
     0u,
     13,
     2},
    {"SetAttribute ManaPercentage",
     {mission_script, 0},
     {mission_line, 0},
     2u,
     {mission_args, 0},
     {-1, 0},
     0,
     1u,
     4294967246u,
     {mission_units, 0},
     {mission_units, 312},
     16777216u,
     0u,
     {mission_definition, 0},
     60000u,
     {mission_game, 0},
     0u,
     15,
     1},
    {"SetAttribute ManaPercentage",
     {mission_script, 0},
     {mission_line, 0},
     2u,
     {mission_args, 0},
     {-1, 0},
     0,
     1u,
     4294967246u,
     {mission_units, 0},
     {mission_units, 312},
     16777216u,
     2147483648u,
     {mission_definition, 0},
     60000u,
     {mission_game, 0},
     0u,
     16,
     0},
    {"SetAttribute ManaPercentage",
     {mission_script, 0},
     {mission_line, 0},
     2u,
     {mission_args, 0},
     {-1, 0},
     0,
     1u,
     4294967246u,
     {mission_units, 0},
     {mission_units, 312},
     16777216u,
     4286578688u,
     {mission_definition, 0},
     60000u,
     {mission_game, 0},
     0u,
     16,
     2},
    {"SetAttribute ManaPercentage",
     {mission_script, 0},
     {mission_line, 0},
     2u,
     {mission_args, 0},
     {-1, 0},
     0,
     1u,
     50u,
     {mission_units, 0},
     {mission_units, 312},
     16777216u,
     2147483648u,
     {mission_definition, 0},
     60000u,
     {mission_game, 0},
     0u,
     18,
     1},
    {"SetAttribute ManaPercentage",
     {mission_script, 0},
     {mission_line, 0},
     2u,
     {mission_args, 0},
     {-1, 0},
     0,
     1u,
     0u,
     {mission_units, 0},
     {mission_units, 312},
     16777216u,
     1065353216u,
     {mission_definition, 0},
     60000u,
     {mission_game, 0},
     0u,
     19,
     0},
    {"SetAttribute ManaPercentage",
     {mission_script, 0},
     {mission_line, 0},
     2u,
     {mission_args, 0},
     {-1, 0},
     0,
     1u,
     1u,
     {mission_units, 0},
     {mission_units, 312},
     16777216u,
     2139095042u,
     {mission_definition, 0},
     60000u,
     {mission_game, 0},
     0u,
     19,
     3},
    {"SetAttribute ManaPercentage",
     {mission_script, 0},
     {mission_line, 0},
     2u,
     {mission_args, 0},
     {-1, 0},
     0,
     1u,
     50u,
     {mission_units, 0},
     {mission_units, 312},
     16777216u,
     2139095039u,
     {mission_definition, 0},
     60000u,
     {mission_game, 0},
     0u,
     22,
     4},
    {"SetAttribute ManaPercentage",
     {mission_script, 0},
     {mission_line, 0},
     2u,
     {mission_args, 0},
     {-1, 0},
     0,
     1u,
     100u,
     {mission_units, 0},
     {mission_units, 312},
     16777216u,
     1u,
     {mission_definition, 0},
     60000u,
     {mission_game, 0},
     0u,
     26,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MissionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MissionChange mission_changes[] = {
    {mission_units, 580, 0x80}, {mission_units, 581, 0xc3}, {mission_units, 528, 0x01},
    {mission_units, 530, 0xc0}, {mission_units, 531, 0x7f}, {mission_units, 528, 0x45},
    {mission_units, 529, 0x23}, {mission_units, 530, 0xc1}, {mission_units, 531, 0xff},
    {mission_units, 530, 0xc0}, {mission_units, 531, 0xff}, {mission_units, 530, 0x80},
    {mission_units, 531, 0x7f}, {mission_units, 530, 0x80}, {mission_units, 531, 0xff},
    {mission_units, 531, 0x80}, {mission_units, 530, 0x80}, {mission_units, 531, 0xff},
    {mission_units, 531, 0x80}, {mission_units, 528, 0x02}, {mission_units, 530, 0xc0},
    {mission_units, 531, 0x7f}, {mission_units, 528, 0xff}, {mission_units, 529, 0xff},
    {mission_units, 530, 0xff}, {mission_units, 531, 0x7e}, {mission_units, 528, 0x01},
};
// End of reference cases hwwxnvynph.

// Reference cases, generated: set jkgjhrszqn, 3 cases. Do not edit by hand.
enum PlayerStartBuffer : int8_t { player_start_game, player_start_info };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlayerStartRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PlayerStartCase {
    uint32_t player{};
    uint32_t number{};
    uint8_t game_roster{};
    PlayerStartRef game_info{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint8_t game_index{};
    int32_t game_width{};
    int32_t game_height{};
    uint8_t info_side{};
    PlayerStartRef match{};
    /// Index into player_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into player_start_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PlayerStartCase player_start_cases[] = {
    {0u, 5u, 7u, {player_start_info, 0}, 0u, 0u, 0u, 0, 0, 0u, {player_start_game, 0}, 0, 1, 0, 4},
    {0u, 5u, 7u, {player_start_info, 0}, 0u, 0u, 0u, 0, 0, 1u, {player_start_game, 0}, 1, 1, 4, 4},
    {0u, 5u, 7u, {player_start_info, 0}, 0u, 0u, 0u, 0, 0, 15u, {player_start_game, 0}, 2, 1, 8, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PlayerStartChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PlayerStartChange player_start_changes[] = {
    {player_start_game, 9456, 0x05},
    {player_start_game, 9456, 0x05},
    {player_start_game, 9456, 0x05},
};

enum PlayerStartCalled : uint8_t {
    player_start_calls_marker,
    player_start_calls_type,
    player_start_calls_place,
    player_start_calls_view
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PlayerStartCall {
    PlayerStartCalled called{};
    uint8_t argument_count{};
    PlayerStartRef arguments[10]{};
    PlayerStartRef result{};
};

inline constexpr PlayerStartCall player_start_calls[] = {
    {player_start_calls_marker, 3, {{-1, 0}, {-2, 0}, {-1, 5}}, {-1, 1}},
    {player_start_calls_type, 1, {{player_start_game, 12444}}, {-1, 34}},
    {player_start_calls_place,
     10,
     {{-1, 0},
      {-1, 34},
      {-1, 655360},
      {-1, 0},
      {-1, 262144},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {-1, 0}},
    {player_start_calls_view, 3, {{-1, 10}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {player_start_calls_marker, 3, {{-1, 0}, {-2, 0}, {-1, 5}}, {-1, 1}},
    {player_start_calls_type, 1, {{player_start_game, 12668}}, {-1, 34}},
    {player_start_calls_place,
     10,
     {{-1, 0},
      {-1, 34},
      {-1, 655360},
      {-1, 0},
      {-1, 262144},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {-1, 0}},
    {player_start_calls_view, 3, {{-1, 10}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {player_start_calls_marker, 3, {{-1, 0}, {-2, 0}, {-1, 5}}, {-1, 1}},
    {player_start_calls_type, 1, {{player_start_game, 15804}}, {-1, 34}},
    {player_start_calls_place,
     10,
     {{-1, 0},
      {-1, 34},
      {-1, 655360},
      {-1, 0},
      {-1, 262144},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {-1, 0}},
    {player_start_calls_view, 3, {{-1, 10}, {-1, 4}, {-1, 0}}, {-1, 0}},
};
// End of reference cases jkgjhrszqn.

// Reference cases, generated: set nhjwwjrkhm, 1 case. Do not edit by hand.
enum PrepareBuffer : int8_t { prepare_script, prepare_title };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PrepareRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PrepareCase {
    PrepareRef script_ref{};
    PrepareRef title_ref{};
    PrepareRef result{};
    /// Index into prepare_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PrepareCase prepare_cases[] = {
    {{prepare_script, 0}, {prepare_title, 0}, {prepare_script, 0}, 0, 1},
};

enum PrepareCalled : uint8_t { prepare_calls_init };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PrepareCall {
    PrepareCalled called{};
    uint8_t argument_count{};
    PrepareRef arguments[2]{};
    PrepareRef result{};
};

inline constexpr PrepareCall prepare_calls[] = {
    {prepare_calls_init, 2, {{prepare_script, 0}, {prepare_title, 0}}, {prepare_script, 0}},
};
// End of reference cases nhjwwjrkhm.

// Reference cases, generated: set gkmxmmrxsj, 1 case. Do not edit by hand.
enum RadiusBuffer : int8_t { radius_rect };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadiusRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadiusCase {
    RadiusRef rect_ref{};
    uint32_t origin{};
    uint32_t other{};
    int16_t rect_x{};
    int16_t rect_z{};
    int16_t rect_fx{};
    int16_t rect_fz{};
    int32_t rect_radius{};
    /// Index into radius_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RadiusCase radius_cases[] = {
    {{radius_rect, 0}, 4294836227u, 2147549186u, -5, 9, 45, -30, 19, 0, 7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadiusChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RadiusChange radius_changes[] = {
    {radius_rect, 0, 0x03},
    {radius_rect, 1, 0x00},
    {radius_rect, 2, 0xfe},
    {radius_rect, 3, 0xff},
    {radius_rect, 8, 0x02},
    {radius_rect, 10, 0x01},
    {radius_rect, 11, 0x80},
};
// End of reference cases gkmxmmrxsj.

// Reference cases, generated: set psmhrnsxqm, 1 case. Do not edit by hand.
enum ReadRectBuffer : int8_t { read_rect_rect, read_rect_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadRectRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadRectCase {
    ReadRectRef rect_ref{};
    ReadRectRef bank_ref{};
    int16_t rect_x{};
    int16_t rect_z{};
    int16_t rect_fx{};
    int16_t rect_fz{};
    int32_t rect_radius{};
    ReadRectRef result{};
    /// Index into read_rect_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_rect_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadRectCase read_rect_cases[] = {
    {{read_rect_rect, 0}, {read_rect_bank, 0}, -5, 9, 45, -30, 19, {read_rect_rect, 0}, 0, 7, 0, 5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadRectChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadRectChange read_rect_changes[] = {
    {read_rect_rect, 0, 0x00},
    {read_rect_rect, 1, 0x00},
    {read_rect_rect, 2, 0x00},
    {read_rect_rect, 4, 0x00},
    {read_rect_rect, 6, 0x00},
    {read_rect_rect, 7, 0x00},
    {read_rect_rect, 8, 0x00},
};

enum ReadRectCalled : uint8_t { read_rect_calls_read };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadRectCall {
    ReadRectCalled called{};
    uint8_t argument_count{};
    ReadRectRef arguments[3]{};
    ReadRectRef result{};
};

inline constexpr ReadRectCall read_rect_calls[] = {
    {read_rect_calls_read, 3, {{read_rect_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {read_rect_calls_read, 3, {{read_rect_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {read_rect_calls_read, 3, {{read_rect_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {read_rect_calls_read, 3, {{read_rect_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {read_rect_calls_read, 3, {{read_rect_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases psmhrnsxqm.

// Reference cases, generated: set ptsvmtnryh, 1 case. Do not edit by hand.
enum RectangleBuffer : int8_t { rectangle_rect };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RectangleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RectangleCase {
    RectangleRef rect_ref{};
    uint32_t origin{};
    uint32_t other{};
    int16_t rect_x{};
    int16_t rect_z{};
    int16_t rect_fx{};
    int16_t rect_fz{};
    int32_t rect_radius{};
    /// Index into rectangle_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RectangleCase rectangle_cases[] = {
    {{rectangle_rect, 0}, 4294836227u, 2147549186u, -5, 9, 45, -30, 19, 0, 8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RectangleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RectangleChange rectangle_changes[] = {
    {rectangle_rect, 0, 0x03},
    {rectangle_rect, 1, 0x00},
    {rectangle_rect, 2, 0xfe},
    {rectangle_rect, 3, 0xff},
    {rectangle_rect, 4, 0x02},
    {rectangle_rect, 6, 0x01},
    {rectangle_rect, 7, 0x80},
    {rectangle_rect, 8, 0x00},
};
// End of reference cases ptsvmtnryh.

// Reference cases, generated: set mswmjgzzrq, 1 case. Do not edit by hand.
enum SaveScriptBuffer : int8_t { save_script_holder, save_script_bank, save_script_script };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveScriptRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveScriptCase {
    SaveScriptRef holder_ref{};
    SaveScriptRef bank_ref{};
    uint8_t holder_loaded{};
    SaveScriptRef holder_script{};
    SaveScriptRef script_last{};
    int32_t script_count{};
    /// Index into save_script_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveScriptCase save_script_cases[] = {
    {{save_script_holder, 0}, {save_script_bank, 0}, 0u, {save_script_script, 0}, {-1, 0}, 0, 0, 4},
};

enum SaveScriptCalled : uint8_t {
    save_script_calls_account,
    save_script_calls_blob,
    save_script_calls_pieces,
    save_script_calls_triggers
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveScriptCall {
    SaveScriptCalled called{};
    uint8_t argument_count{};
    SaveScriptRef arguments[2]{};
    SaveScriptRef result{};
};

inline constexpr SaveScriptCall save_script_calls[] = {
    {save_script_calls_account, 2, {{save_script_bank, 0}, {-3, 0}}, {-1, 0}},
    {save_script_calls_blob, 2, {{save_script_bank, 0}, {-3, 0}}, {-1, 0}},
    {save_script_calls_pieces, 2, {{save_script_script, 0}, {save_script_bank, 0}}, {-1, 0}},
    {save_script_calls_triggers, 2, {{save_script_script, 0}, {save_script_bank, 0}}, {-1, 0}},
};
// End of reference cases mswmjgzzrq.

// Reference cases, generated: set sqzwnpjstx, 1 case. Do not edit by hand.
enum SaveSlotsBuffer : int8_t { save_slots_script, save_slots_bank, save_slots_rect };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveSlotsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveSlotsCase {
    SaveSlotsRef script_ref{};
    SaveSlotsRef bank_ref{};
    SaveSlotsRef script_last{};
    int32_t script_count{};
    int16_t rect_x{};
    int16_t rect_z{};
    int16_t rect_fx{};
    int16_t rect_fz{};
    int32_t rect_radius{};
    /// Index into save_slots_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveSlotsCase save_slots_cases[] = {
    {{save_slots_script, 0},
     {save_slots_bank, 0},
     {save_slots_rect, 0},
     1,
     -5,
     9,
     45,
     -30,
     305419896,
     0,
     2},
};

enum SaveSlotsCalled : uint8_t { save_slots_calls_account, save_slots_calls_store };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveSlotsCall {
    SaveSlotsCalled called{};
    uint8_t argument_count{};
    SaveSlotsRef arguments[2]{};
    SaveSlotsRef result{};
};

inline constexpr SaveSlotsCall save_slots_calls[] = {
    {save_slots_calls_account, 2, {{save_slots_bank, 0}, {-2, 0}}, {-1, 0}},
    {save_slots_calls_store, 2, {{save_slots_rect, 0}, {save_slots_bank, 0}}, {-1, 0}},
};
// End of reference cases sqzwnpjstx.

// Reference cases, generated: set ztpjkqkmpk, 6 cases. Do not edit by hand.
enum ScatterBuffer : int8_t { scatter_holder, scatter_game, scatter_info };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScatterRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScatterCase {
    ScatterRef holder_ref{};
    uint8_t holder_loaded{};
    ScatterRef holder_script{};
    uint8_t game_roster{};
    ScatterRef game_info{};
    uint32_t game_occupied{};
    uint8_t game_status{};
    uint8_t game_index{};
    int32_t game_width{};
    int32_t game_height{};
    uint8_t info_side{};
    ScatterRef match{};
    uint32_t seed{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into scatter_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ScatterCase scatter_cases[] = {
    {{scatter_holder, 0},
     0u,
     {-1, 0},
     1u,
     {scatter_info, 0},
     1u,
     1u,
     6u,
     512,
     960,
     0u,
     {scatter_game, 0},
     1u,
     true,
     282475249u,
     0,
     6},
    {{scatter_holder, 0},
     0u,
     {-1, 0},
     1u,
     {scatter_info, 0},
     1u,
     1u,
     6u,
     512,
     960,
     1u,
     {scatter_game, 0},
     1u,
     true,
     282475249u,
     6,
     6},
    {{scatter_holder, 0},
     0u,
     {-1, 0},
     1u,
     {scatter_info, 0},
     1u,
     1u,
     6u,
     512,
     960,
     15u,
     {scatter_game, 0},
     1u,
     true,
     282475249u,
     12,
     6},
    {{scatter_holder, 0},
     0u,
     {-1, 0},
     1u,
     {scatter_info, 0},
     1u,
     1u,
     6u,
     512,
     768,
     0u,
     {scatter_game, 0},
     1u,
     true,
     282475249u,
     18,
     6},
    {{scatter_holder, 0},
     0u,
     {-1, 0},
     1u,
     {scatter_info, 0},
     1u,
     1u,
     6u,
     512,
     768,
     1u,
     {scatter_game, 0},
     1u,
     true,
     282475249u,
     24,
     6},
    {{scatter_holder, 0},
     0u,
     {-1, 0},
     1u,
     {scatter_info, 0},
     1u,
     1u,
     6u,
     512,
     768,
     15u,
     {scatter_game, 0},
     1u,
     true,
     282475249u,
     30,
     6},
};

enum ScatterCalled : uint8_t {
    scatter_calls_kind,
    scatter_calls_marker,
    scatter_calls_type,
    scatter_calls_place,
    scatter_calls_view,
    scatter_calls_finish
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScatterCall {
    ScatterCalled called{};
    uint8_t argument_count{};
    ScatterRef arguments[10]{};
    ScatterRef result{};
};

inline constexpr ScatterCall scatter_calls[] = {
    {scatter_calls_kind, 1, {{-1, 0}}, {-1, 3}},
    {scatter_calls_marker, 3, {{-1, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {scatter_calls_type, 1, {{scatter_game, 12444}}, {-1, 34}},
    {scatter_calls_place,
     10,
     {{-2, 0},
      {-1, 34},
      {-1, 22478848},
      {-1, 0},
      {-1, 8454144},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {-1, 0}},
    {scatter_calls_view, 3, {{-1, 343}, {-1, 129}, {-1, 0}}, {-1, 0}},
    {scatter_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
    {scatter_calls_kind, 1, {{-1, 0}}, {-1, 3}},
    {scatter_calls_marker, 3, {{-1, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {scatter_calls_type, 1, {{scatter_game, 12668}}, {-1, 34}},
    {scatter_calls_place,
     10,
     {{-2, 0},
      {-1, 34},
      {-1, 22478848},
      {-1, 0},
      {-1, 8454144},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {-1, 0}},
    {scatter_calls_view, 3, {{-1, 343}, {-1, 129}, {-1, 0}}, {-1, 0}},
    {scatter_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
    {scatter_calls_kind, 1, {{-1, 0}}, {-1, 3}},
    {scatter_calls_marker, 3, {{-1, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {scatter_calls_type, 1, {{scatter_game, 15804}}, {-1, 34}},
    {scatter_calls_place,
     10,
     {{-2, 0},
      {-1, 34},
      {-1, 22478848},
      {-1, 0},
      {-1, 8454144},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {-1, 0}},
    {scatter_calls_view, 3, {{-1, 343}, {-1, 129}, {-1, 0}}, {-1, 0}},
    {scatter_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
    {scatter_calls_kind, 1, {{-1, 0}}, {-1, 3}},
    {scatter_calls_marker, 3, {{-1, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {scatter_calls_type, 1, {{scatter_game, 12444}}, {-1, 34}},
    {scatter_calls_place,
     10,
     {{-2, 0},
      {-1, 34},
      {-1, 22478848},
      {-1, 0},
      {-1, 23134208},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {-1, 0}},
    {scatter_calls_view, 3, {{-1, 343}, {-1, 353}, {-1, 0}}, {-1, 0}},
    {scatter_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
    {scatter_calls_kind, 1, {{-1, 0}}, {-1, 3}},
    {scatter_calls_marker, 3, {{-1, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {scatter_calls_type, 1, {{scatter_game, 12668}}, {-1, 34}},
    {scatter_calls_place,
     10,
     {{-2, 0},
      {-1, 34},
      {-1, 22478848},
      {-1, 0},
      {-1, 23134208},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {-1, 0}},
    {scatter_calls_view, 3, {{-1, 343}, {-1, 353}, {-1, 0}}, {-1, 0}},
    {scatter_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
    {scatter_calls_kind, 1, {{-1, 0}}, {-1, 3}},
    {scatter_calls_marker, 3, {{-1, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {scatter_calls_type, 1, {{scatter_game, 15804}}, {-1, 34}},
    {scatter_calls_place,
     10,
     {{-2, 0},
      {-1, 34},
      {-1, 22478848},
      {-1, 0},
      {-1, 23134208},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 0},
      {-1, 1}},
     {-1, 0}},
    {scatter_calls_view, 3, {{-1, 343}, {-1, 353}, {-1, 0}}, {-1, 0}},
    {scatter_calls_finish, 2, {{-1, 6}, {-1, 3}}, {-1, 0}},
};
// End of reference cases ztpjkqkmpk.

// Reference cases, generated: set qxqxnmttjx, 1 case. Do not edit by hand.
enum WriteRectBuffer : int8_t { write_rect_rect, write_rect_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteRectRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WriteRectCase {
    WriteRectRef rect_ref{};
    WriteRectRef bank_ref{};
    int16_t rect_x{};
    int16_t rect_z{};
    int16_t rect_fx{};
    int16_t rect_fz{};
    int32_t rect_radius{};
    /// Index into write_rect_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WriteRectCase write_rect_cases[] = {
    {{write_rect_rect, 0}, {write_rect_bank, 0}, -5, 9, 45, -30, 19, 0, 5},
};

enum WriteRectCalled : uint8_t { write_rect_calls_write };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WriteRectCall {
    WriteRectCalled called{};
    uint8_t argument_count{};
    WriteRectRef arguments[3]{};
    WriteRectRef result{};
};

inline constexpr WriteRectCall write_rect_calls[] = {
    {write_rect_calls_write, 3, {{write_rect_bank, 0}, {-3, 0}, {-1, 4294967291}}, {-1, 0}},
    {write_rect_calls_write, 3, {{write_rect_bank, 0}, {-3, 0}, {-1, 9}}, {-1, 0}},
    {write_rect_calls_write, 3, {{write_rect_bank, 0}, {-3, 0}, {-1, 45}}, {-1, 0}},
    {write_rect_calls_write, 3, {{write_rect_bank, 0}, {-3, 0}, {-1, 4294967266}}, {-1, 0}},
    {write_rect_calls_write, 3, {{write_rect_bank, 0}, {-3, 0}, {-1, 19}}, {-1, 0}},
};
// End of reference cases qxqxnmttjx.

struct Invoke {
    char name[24]{};
    int32_t prefix_a{};
    int32_t prefix_b{};
    int32_t prefix_c{};
    int32_t arg0{};
    int32_t arg1{};
    int32_t arg2{};
    int32_t arg3{};
};

struct PlaceCall {
    uint32_t player{};
    uint32_t type_id{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    int32_t mark_a{};
    uint32_t mark_b{};
    uint32_t mark_c{};
    int32_t mark_d{};
    int32_t mark_e{};
};

struct MarkerRow {
    int32_t index{};
    CellPoint point;
};

struct Rig {
    sim::core::units::MissionHeader mission{};
    sim::core::units::UnitEnv env{};
    sim::core::pool::DeathHooks deaths{};
    sim::map::CellHeightHooks heights{};
    sim::visibility::SightBuffers buffers{};
    sim::visibility::SightHooks sight{};
    sim::visibility::SightQueue sight_queue{};
    sim::orders::OrderQueueEnv queue{};
    sim::orders::OrderChoiceHooks choice{};
    sim::orders::OrderChoiceView view{};
    std::optional<sim::orders::OrderTextHooks> text{};
    int64_t expected_commander_offset = -1;
    int redirect_at_marker = -1;
    uint32_t seed = 1;
    std::span<const int32_t> draws{};
    std::size_t drawn{};
    char find_name[32]{};
    uint8_t roster_at_lookup{};
    MapScriptHooks hooks{};
    KingdomsGame* game = nullptr;
    KingdomsPlayerInfo info[11]{};
    KingdomsPlayer* seat = nullptr;
    bool null_seat = false;
    bool null_def = false;
    bool have_def = false;
    bool place_null = false;
    bool store_through_slot = false;
    bool trace_view = false;
    KingdomsUnitDef def{};
    KingdomsUnit placed{};
    int marker_hit = 0;
    int marker_calls = 0;
    int32_t marker_indexes[12]{};
    CellPoint marker_point{};
    MarkerRow marker_rows[8]{};
    int marker_rows_n = 0;
    int view_calls = 0;
    int32_t view_x = 0;
    int32_t view_y = 0;
    int32_t view_z = 0;
    script::ViewOrigin view_origin{};
    int place_count = 0;
    PlaceCall places[12]{};
    int invoke_count = 0;
    Invoke invokes[8]{};
    int finish_calls = 0;
    int32_t finish_a = 0;
    int32_t finish_b = 0;
    int refresh_calls = 0;
    uint8_t expected_mapping{};
    uint8_t expected_los{};
    int gap_calls = 0;
    int32_t gap = 0;
    int sound_calls = 0;
    int32_t sound_kind = 0;
    int32_t sound_zero = -1;
    int32_t sound_volume = 0;
    char sound_name[32]{};
    int kill_calls = 0;
    int find_calls = 0;
    int snap_calls = 0;
    int choose_calls = 0;
    uint8_t script_byte = 0;
    int issue_calls = 0;
    int parse_calls = 0;
    char order_text[32]{};
    int type_calls = 0;
    uint32_t type_value = 0x11;
    char type_name[32]{};
    int open_calls = 0;
    int32_t open_mode = -1;
    char open_name[32]{};
    int transfer_calls = 0;
    char transfer_token[32]{};
    void* transfer_slot = nullptr;
    int32_t transfer_extra = -1;
    int32_t stored_bits = 0;
    int close_calls = 0;
    int blend_calls = 0;
    int32_t blend_first = 0;
    int32_t blend_frames = 0;
    int convert_calls = 0;
    uint32_t convert_result = 0;
    int32_t convert_zero = -1;
    KingdomsUnit* last_sight_unit{};
    int piece_saves = 0;
    int piece_loads = 0;
    int init_calls = 0;
    char init_title[32]{};
    MapScript* init_script = nullptr;
    int alloc_calls = 0;
    void* alloc_registry = nullptr;
    MapScript* alloc_script = nullptr;
    const char* token_end = nullptr;
    int prepared_count = 0;
    const char* prepared[4]{};

    Rig() { bind(); }

    void bind();
};

Rig* rig_of(void* context) {
    return static_cast<Rig*>(context);
}

// The scenario test supplies the linked match operations. The bank and
// trigger distance run against their usual implementations.
Rig* active = nullptr;

void note_init(void* context, MapScript& map, const char* title) {
    Rig* rig = rig_of(context);
    ++rig->init_calls;
    rig->init_script = &map;
    std::snprintf(rig->init_title, sizeof rig->init_title, "%s", title);
}

void note_alloc(void* context, MapScript& map, void* registry) {
    Rig* rig = rig_of(context);
    ++rig->alloc_calls;
    rig->alloc_script = &map;
    rig->alloc_registry = registry;
}

void invoke_script(
    void* context,
    MapScript& /*map*/,
    const char* name,
    int32_t prefix_a,
    int32_t prefix_b,
    int32_t prefix_c,
    int32_t arg0,
    int32_t arg1,
    int32_t arg2,
    int32_t arg3
) {
    Rig* rig = rig_of(context);
    if (rig->invoke_count < 8) {
        Invoke& row = rig->invokes[rig->invoke_count];
        std::snprintf(row.name, sizeof row.name, "%s", name);
        row.prefix_a = prefix_a;
        row.prefix_b = prefix_b;
        row.prefix_c = prefix_c;
        row.arg0 = arg0;
        row.arg1 = arg1;
        row.arg2 = arg2;
        row.arg3 = arg3;
    }
    ++rig->invoke_count;
}

void check_piece_blob(bank::Bank* account) {
    const auto* accounts = account->accounts;
    OA_CHECK(accounts->open == 0);
    if (accounts->open != 0)
        return;
    const auto& section = accounts->items[0];
    OA_CHECK(std::strcmp(section.name, "MapScript") == 0);
    OA_CHECK(section.open_blob == 0);
    if (section.open_blob == 0)
        OA_CHECK(std::strcmp(section.blobs[0].name, "MapScriptData") == 0);
}

void save_pieces(void* context, MapScript&, bank::Bank* account) {
    auto& rig = *rig_of(context);
    ++rig.piece_saves;
    check_piece_blob(account);
    OA_CHECK(account->accounts->count == 1);
    const uint8_t piece = 73;
    OA_CHECK(bank_blob_write(account, &piece, 1) == 1);
}

void load_pieces(void* context, MapScript& map, bank::Bank* account) {
    auto& rig = *rig_of(context);
    ++rig.piece_loads;
    check_piece_blob(account);
    OA_CHECK(map.trigger_count == 3);
    uint8_t piece{};
    OA_CHECK(bank_blob_read(account, &piece, 1) == 1);
    OA_CHECK(piece == 73);
}

int32_t note_marker(void* context, const KingdomsGame& /*game*/, CellPoint& point, int32_t index) {
    Rig* rig = rig_of(context);
    if (rig->marker_calls < 12)
        rig->marker_indexes[rig->marker_calls] = index;
    ++rig->marker_calls;
    if (rig->redirect_at_marker >= 0)
        rig->game->players[rig->redirect_at_marker].player_info = 11;
    for (int i = 0; i < rig->marker_rows_n; ++i) {
        if (rig->marker_rows[i].index == index) {
            point = rig->marker_rows[i].point;
            return 1;
        }
    }
    if (rig->marker_hit == 0)
        return 0;
    point = rig->marker_point;
    return rig->marker_hit;
}

void set_view(void* context, int32_t x, int32_t y, int32_t z, script::ViewOrigin origin) {
    Rig* rig = rig_of(context);
    ++rig->view_calls;
    rig->view_x = x;
    rig->view_y = y;
    rig->view_z = z;
    rig->view_origin = origin;
    if (rig->trace_view)
        std::fprintf(stderr, "VIEW\n");
}

KingdomsPlayer* unit_seat(void* context, const KingdomsUnit& /*unit*/) {
    Rig* rig = rig_of(context);
    if (rig->null_seat)
        return nullptr;
    return rig->seat;
}

const KingdomsUnitDef* unit_def(void* context, const KingdomsUnit& /*unit*/) {
    Rig* rig = rig_of(context);
    if (rig->null_def)
        return nullptr;
    return &rig->def;
}

const KingdomsPlayerInfo* player_info(void* context, const KingdomsPlayer& player) {
    Rig* rig = rig_of(context);
    const uint32_t ref = player.player_info;
    if (ref == 0 || ref > 11)
        return nullptr;
    return &rig->info[ref - 1];
}

uint32_t type_id(void* context, const char* name) {
    Rig* rig = rig_of(context);
    ++rig->type_calls;
    if (rig->expected_commander_offset >= 0) {
        const auto bytes = std::as_bytes(std::span{rig->game, 1});
        OA_CHECK(static_cast<const void*>(name) == bytes.data() + rig->expected_commander_offset);
    }
    if (rig->game != nullptr)
        rig->roster_at_lookup = rig->game->players[rig->game->local_seat].roster_flag;
    if (name == nullptr)
        rig->type_name[0] = '\0';
    else
        std::snprintf(rig->type_name, sizeof rig->type_name, "%s", name);
    return rig->type_value;
}

const KingdomsUnitDef* find_def(void* context, const char* name) {
    Rig* rig = rig_of(context);
    ++rig->find_calls;
    std::snprintf(rig->find_name, sizeof rig->find_name, "%s", name);
    if (!rig->have_def)
        return nullptr;
    return &rig->def;
}

} // namespace

namespace oa::base::rand15 {
int32_t rand15_step(uint32_t* seed) {
    OA_CHECK(seed == &active->seed);
    const auto index = active->drawn++;
    OA_CHECK(index < active->draws.size());
    return index < active->draws.size() ? active->draws[index] : 0;
}
} // namespace oa::base::rand15

namespace oa::kingdoms::sim::core::units {
KingdomsUnit* sim_place_unit(
    UnitEnv& env,
    uint32_t player,
    uint32_t type,
    int32_t x,
    int32_t y,
    int32_t z,
    int32_t mark_a,
    uint32_t mark_b,
    uint32_t mark_c,
    int32_t mark_d,
    int32_t mark_e
) {
    Rig* rig = active;
    OA_CHECK(&env == &rig->env);
    if (rig->place_count < 12) {
        PlaceCall& row = rig->places[rig->place_count];
        row.player = player;
        row.type_id = type;
        row.x = x;
        row.y = y;
        row.z = z;
        row.mark_a = mark_a;
        row.mark_b = mark_b;
        row.mark_c = mark_c;
        row.mark_d = mark_d;
        row.mark_e = mark_e;
    }
    ++rig->place_count;
    if (rig->place_null)
        return nullptr;
    return &rig->placed;
}

} // namespace oa::kingdoms::sim::core::units

namespace {
void show_start_error(void* /*context*/, const char* text) {
    std::fprintf(stderr, "%s\n", text);
}

int32_t sound_gap(void* context, const KingdomsGame& /*game*/) {
    Rig* rig = rig_of(context);
    ++rig->gap_calls;
    return rig->gap;
}

void play_named_sound(void* context, const char* name, int32_t kind, int32_t zero, int32_t volume) {
    Rig* rig = rig_of(context);
    ++rig->sound_calls;
    rig->sound_kind = kind;
    rig->sound_zero = zero;
    rig->sound_volume = volume;
    if (name == nullptr)
        rig->sound_name[0] = '\0';
    else
        std::snprintf(rig->sound_name, sizeof rig->sound_name, "%s", name);
}

} // namespace

namespace oa::kingdoms::sim::map {
void map_snap_immobile_to_cell(
    const KingdomsUnitDef& def, int32_t& x, int32_t& y, int32_t& z, const CellHeightHooks& heights
) {
    OA_CHECK(&heights == &active->heights && &def == &active->def);
    ++active->snap_calls;
    if (def.bmcode == 0) {
        OA_CHECK(x == 0x380000 && z == 0x600000);
        y = k_snap_height;
    }
}
} // namespace oa::kingdoms::sim::map

namespace oa::kingdoms::sim::core::pool {
void sim_kill_units_on_playing_seats(units::UnitEnv& env, const DeathHooks& hooks) {
    OA_CHECK(&env == &active->env && &hooks == &active->deaths);
    ++active->kill_calls;
}
} // namespace oa::kingdoms::sim::core::pool

namespace oa::kingdoms::sim::visibility {
void refill_sight(
    KingdomsGame& game,
    const KingdomsMatchSettings& settings,
    KingdomsUnit* first,
    KingdomsUnit* last,
    const SightBuffers& buffers,
    SightQueue& queue,
    const SightHooks& hooks
) {
    OA_CHECK(&game == active->game);
    OA_CHECK(settings.mapping_on == active->expected_mapping);
    OA_CHECK(settings.los_on == active->expected_los);
    OA_CHECK(first == active->env.units && last == active->last_sight_unit);
    OA_CHECK(
        &buffers == &active->buffers && &queue == &active->sight_queue && &hooks == &active->sight
    );
    ++active->refresh_calls;
}
} // namespace oa::kingdoms::sim::visibility

namespace oa::kingdoms::sim::orders {
void sim_parse_order_text(
    const OrderTextHooks& hooks,
    KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    std::span<const int16_t> ids,
    const char* text,
    const PlacedUnits& placed,
    int32_t scale
) noexcept {
    OA_CHECK(&hooks == active->hooks.order_text && &unit == active->env.units + 1);
    OA_CHECK(&def == &active->def && scale == 16);
    OA_CHECK(
        placed.count == 0 && placed.rows.empty() && placed.units.empty() && placed.names.empty()
    );
    OA_CHECK(ids.size() == def.build_list_a);
    if (!ids.empty())
        OA_CHECK(ids[0] == 7);
    ++active->parse_calls;
    std::snprintf(active->order_text, sizeof active->order_text, "%s", text);
}

uint8_t sim_choose_order_script(
    const OrderChoiceHooks& hooks,
    const KingdomsGame& game,
    const OrderChoiceView& view,
    uint8_t assist,
    uint32_t command,
    KingdomsUnit& unit,
    KingdomsUnit* target,
    const OrderPoint* point,
    uint32_t skip
) noexcept {
    OA_CHECK(&hooks == &active->choice && &game == active->game && &view == &active->view);
    OA_CHECK(assist == 0 && command == 3);
    OA_CHECK(&unit == active->env.units + 1 && target == active->env.units + 2);
    OA_CHECK(point == nullptr && skip == 0);
    ++active->choose_calls;
    return active->script_byte;
}

void order_issue_built(
    uint8_t mark,
    int32_t drop,
    KingdomsUnit& attacker,
    KingdomsUnit* target,
    const int32_t* position,
    int32_t count,
    int32_t extra,
    int32_t mode,
    int32_t rectangle,
    const int32_t* from,
    const int32_t* to,
    OrderQueueEnv& env
) noexcept {
    OA_CHECK(&env == &active->queue);
    OA_CHECK(mark == 9 && drop == 1);
    OA_CHECK(&attacker == active->env.units + 1 && target == active->env.units + 2);
    OA_CHECK(position == nullptr && count == 0 && extra == 0 && mode == 0);
    OA_CHECK(rectangle == 0 && from == nullptr && to == nullptr);
    ++active->issue_calls;
}
} // namespace oa::kingdoms::sim::orders

namespace {
void open_value(void* context, ScriptValue& /*value*/, int32_t mode, const char* name) {
    Rig* rig = rig_of(context);
    ++rig->open_calls;
    rig->open_mode = mode;
    if (name == nullptr)
        rig->open_name[0] = '\0';
    else
        std::snprintf(rig->open_name, sizeof rig->open_name, "%s", name);
}

void transfer_value(
    void* context, ScriptValue& /*value*/, const char* token, void* slot, int32_t extra
) {
    Rig* rig = rig_of(context);
    ++rig->transfer_calls;
    std::snprintf(rig->transfer_token, sizeof rig->transfer_token, "%s", token);
    rig->transfer_slot = slot;
    rig->transfer_extra = extra;
    if (rig->store_through_slot && slot != nullptr)
        *static_cast<int32_t*>(slot) = rig->stored_bits;
}

void close_value(void* context, ScriptValue& /*value*/) {
    ++rig_of(context)->close_calls;
}

void blend_view(void* context, int32_t first, int32_t frames) {
    Rig* rig = rig_of(context);
    ++rig->blend_calls;
    rig->blend_first = first;
    rig->blend_frames = frames;
}

uint32_t
convert_unit(void* context, KingdomsUnit& /*unit*/, KingdomsPlayer& /*seat*/, int32_t zero) {
    Rig* rig = rig_of(context);
    ++rig->convert_calls;
    rig->convert_zero = zero;
    return rig->convert_result;
}

void finish_starts(void* context, int32_t first, int32_t second) {
    Rig* rig = rig_of(context);
    ++rig->finish_calls;
    rig->finish_a = first;
    rig->finish_b = second;
}

void tokenize(void* context, CommandWords& words, const char* line, const char* end) {
    Rig* rig = rig_of(context);
    OA_CHECK(line != nullptr && words.count == 0);
    OA_CHECK(words.words.size() == 128);
    rig->token_end = end;
    words.count = rig->prepared_count;
    for (int32_t i = 0; i < rig->prepared_count && i < script::command_word_limit; ++i)
        words.words[static_cast<std::size_t>(i)] = rig->prepared[i];
}

void Rig::bind() {
    active = this;
    hooks.context = this;
    hooks.units = &env;
    env.mission = &mission;
    env.slot_seed = &seed;
    env.sight = &sight;
    env.sight_queue = &sight_queue;
    hooks.sight_buffers = &buffers;
    hooks.deaths = &deaths;
    hooks.heights = &heights;
    hooks.queue = &queue;
    queue.choice_hooks = &choice;
    queue.choice_view = &view;
    hooks.mission_scale = 16;
    hooks.init_script = note_init;
    hooks.alloc_script_state = note_alloc;
    hooks.invoke = invoke_script;
    hooks.save_pieces = save_pieces;
    hooks.load_pieces = load_pieces;
    hooks.marker_point = note_marker;
    hooks.set_view = set_view;
    hooks.unit_seat = unit_seat;
    hooks.unit_def = unit_def;
    hooks.player_info = player_info;
    hooks.type_id = type_id;
    hooks.find_def = find_def;
    hooks.show_start_error = show_start_error;
    hooks.sound_gap = sound_gap;
    hooks.play_named_sound = play_named_sound;
    hooks.open_value = open_value;
    hooks.transfer_value = transfer_value;
    hooks.close_value = close_value;
    hooks.blend_view = blend_view;
    hooks.convert_unit = convert_unit;
    hooks.finish_starts = finish_starts;
    hooks.tokenize = tokenize;
}

KingdomsGame& fresh(Rig& rig) {
    static KingdomsGame game;
    game = {};
    rig.game = &game;
    for (uint32_t i = 0; i < 11; ++i)
        game.players[i].player_info = i + 1;
    rig.env.game = &game;
    rig.queue.game = &game;
    rig.text.emplace(sim::orders::OrderTextHooks{rig.choice, game, rig.view});
    rig.hooks.order_text = &*rig.text;
    std::snprintf(game.sides[0].commander, sizeof game.sides[0].commander, "Lord");
    return game;
}

void words(Rig& rig, const char* first, const char* second = nullptr) {
    rig.prepared[0] = first;
    rig.prepared_count = 1;
    if (second != nullptr) {
        rig.prepared[1] = second;
        rig.prepared_count = 2;
    }
}

void occupy(KingdomsPlayer& player, uint8_t status, uint8_t index, uint8_t roster) {
    player.occupied = 1;
    player.status = status;
    player.index = index;
    player.roster_flag = roster;
}

void add_marker(Rig& rig, int32_t index, int32_t x, int32_t z) {
    MarkerRow& row = rig.marker_rows[rig.marker_rows_n++];
    row.index = index;
    row.point.x = x;
    row.point.z = z;
}

uint32_t float_bits(float value) {
    return std::bit_cast<uint32_t>(value);
}

float float_from(uint32_t bits) {
    return std::bit_cast<float>(bits);
}

void expect_marks(const PlaceCall& row) {
    OA_CHECK(row.mark_a == 1);
    OA_CHECK(row.mark_b == 1);
    OA_CHECK(row.mark_c == 0);
    OA_CHECK(row.mark_d == 0);
    OA_CHECK(row.mark_e == 1);
}

#ifndef _WIN32
void expect_child(void (*body)(), const char* expected, bool aborted, int exit_code) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        body();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    if (aborted)
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    else
        OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == exit_code);
}

void child_missing_start() {
    Rig rig;
    rig.trace_view = true;
    KingdomsGame game{};
    script::sim_place_player_start(game, 0, 7, rig.hooks);
}

void child_missing_player_info() {
    Rig rig;
    auto& game = fresh(rig);
    rig.marker_hit = 1;
    game.players[0].player_info = 0;
    script::sim_place_player_start(game, 0, 1, rig.hooks);
}

void child_short_build_list() {
    Rig rig;
    auto& game = fresh(rig);
    occupy(game.players[0], 1, 0, 0);
    rig.seat = &game.players[0];
    rig.def.build_list_a = 2;
    const int16_t first[] = {7};
    const std::span<const int16_t> lists[] = {first};
    rig.hooks.build_lists = lists;
    MapScript map{};
    KingdomsUnit units[2]{};
    units[1].flags = k_alive;
    words(rig, "SetMission");
    uint32_t args[] = {1};
    int32_t count = 1;
    (void)script::sim_exec_mission_command(map, game, units, "SetMission", count, args, rig.hooks);
}

void child_side_index() {
    Rig rig;
    auto& game = fresh(rig);
    rig.marker_hit = 1;
    rig.info[0].side = 16;
    game.local_seat = 1;
    script::sim_place_player_start(game, 0, 1, rig.hooks);
}

void child_local_seat() {
    Rig rig;
    KingdomsGame game{};
    game.local_seat = 11;
    MapScriptHolder holder{};
    script::sim_script_map_start(holder, game, rig.hooks);
}

void child_trigger_list() {
    Rig rig;
    KingdomsGame game{};
    rig.game = &game;
    MapScript map{};
    words(rig, "SetTrigger");
    int32_t argc = 5;
    uint32_t argv[5] = {16, 0, 0, 0, 0};
    KingdomsUnit units[1]{};
    const uint32_t result =
        script::sim_exec_mission_command(map, game, units, "SetTrigger", argc, argv, rig.hooks);
    OA_CHECK(result == 0);
}

void child_unit_definition() {
    Rig rig;
    KingdomsGame game{};
    rig.game = &game;
    rig.null_def = true;
    KingdomsUnit units[2]{};
    units[1].flags = k_alive;
    MapScript map{};
    words(rig, "SetAttribute", "HealthPercentage");
    int32_t argc = 2;
    uint32_t argv[2] = {1, 50};
    const uint32_t result =
        script::sim_exec_mission_command(map, game, units, "SetAttribute", argc, argv, rig.hooks);
    OA_CHECK(result == 0);
}
#endif

template <typename Case>
TriggerRect initial_rect(const Case& c) {
    return {c.rect_x, c.rect_z, c.rect_fx, c.rect_fz, c.rect_radius};
}

template <typename Record, typename Case, typename Change>
void check_changes(
    const Record& before, const Record& after, const Case& c, const Change* changes
) {
    auto expected = std::bit_cast<std::array<uint8_t, sizeof(Record)>>(before);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        OA_CHECK(change.offset < expected.size());
        if (change.offset < expected.size())
            expected[change.offset] = change.value;
    }
    OA_CHECK(std::memcmp(expected.data(), &after, expected.size()) == 0);
}

void check_stored_triggers() {
    for (const auto& c : rectangle_cases) {
        auto actual = initial_rect(c);
        script::store_trigger_rectangle(actual, c.origin, c.other);
        check_changes(initial_rect(c), actual, c, rectangle_changes);
    }
    for (const auto& c : radius_cases) {
        auto actual = initial_rect(c);
        script::store_trigger_radius(actual, c.origin, static_cast<int32_t>(c.other));
        check_changes(initial_rect(c), actual, c, radius_changes);
    }
    TriggerRect rect{};
    rect.radius = 9;
    script::store_trigger_rectangle(rect, 0x00020001u, 0xfffe0004u);
    OA_CHECK(rect.origin_x == 1);
    OA_CHECK(rect.origin_z == 2);
    OA_CHECK(rect.far_x == 4);
    OA_CHECK(rect.far_z == -2);
    OA_CHECK(rect.radius == 0);

    rect.far_x = 17476;
    rect.far_z = 13107;
    script::store_trigger_radius(rect, 0xfffe0003u, 0x19);
    OA_CHECK(rect.origin_x == 3);
    OA_CHECK(rect.origin_z == -2);
    OA_CHECK(rect.far_x == 17476);
    OA_CHECK(rect.far_z == 13107);
    OA_CHECK(rect.radius == 0x19);

    rect.far_x = 3;
    rect.far_z = 4;
    script::store_trigger_radius(rect, 0x80010002u, -1);
    OA_CHECK(rect.origin_x == 2);
    OA_CHECK(rect.origin_z == -32767);
    OA_CHECK(rect.far_x == 3);
    OA_CHECK(rect.far_z == 4);
    OA_CHECK(rect.radius == -1);
}

void check_trigger_geometry() {
    TriggerRect rect{};
    rect.origin_x = -2;
    rect.origin_z = -2;
    rect.far_x = 1;
    rect.far_z = 1;
    for (const auto& c : contains_cases) {
        KingdomsUnit u{};
        u.cell[0] = c.unit_x;
        u.cell[1] = c.unit_z;
        OA_CHECK(
            script::unit_in_trigger({c.rect_x, c.rect_z, c.rect_fx, c.rect_fz, c.rect_radius}, u) ==
            (c.result != 0)
        );
    }
    KingdomsUnit unit{};
    unit.cell[0] = -2;
    unit.cell[1] = -2;
    OA_CHECK(script::unit_in_trigger(rect, unit));
    unit.cell[0] = 1;
    unit.cell[1] = 1;
    OA_CHECK(script::unit_in_trigger(rect, unit));
    unit.cell[0] = -3;
    OA_CHECK(!script::unit_in_trigger(rect, unit));
    unit.cell[0] = 1;
    unit.cell[1] = 2;
    OA_CHECK(!script::unit_in_trigger(rect, unit));
    unit.cell[1] = 1;
    unit.cell[0] = 2;
    OA_CHECK(!script::unit_in_trigger(rect, unit));

    rect = {};
    rect.radius = 5;
    unit.cell[0] = 4;
    unit.cell[1] = 4;
    OA_CHECK(script::unit_in_trigger(rect, unit));
    rect.radius = 4;
    unit.cell[0] = 4;
    unit.cell[1] = 0;
    OA_CHECK(script::unit_in_trigger(rect, unit));
    rect.radius = 3;
    OA_CHECK(!script::unit_in_trigger(rect, unit));
    rect.origin_x = 1;
    rect.origin_z = 2;
    rect.radius = 4;
    unit.cell[0] = 5;
    unit.cell[1] = 3;
    OA_CHECK(script::unit_in_trigger(rect, unit));
}

void check_trigger_bytes() {
    bank::Bank account{};
    OA_CHECK(bank_reset(&account));
    OA_CHECK(!bank_open_account(&account, "Trigger5"));
    const char* keys[] = {"PosX", "PosZ", "FarCornerX", "FarCornerZ", "Radius"};
    for (const auto& c : read_rect_cases) {
        auto actual = initial_rect(c);
        OA_CHECK(&script::sim_load_trigger_rect(actual, &account) == &actual);
        check_changes(initial_rect(c), actual, c, read_rect_changes);
        const int32_t fields[] = {
            actual.origin_x, actual.origin_z, actual.far_x, actual.far_z, actual.radius
        };
        for (uint32_t i = 0; i < c.call_count; ++i)
            OA_CHECK(fields[i] == read_rect_calls[c.first_call + i].arguments[2].offset);
    }
    for (const auto& c : write_rect_cases) {
        script::sim_save_trigger_rect(initial_rect(c), &account);
        const auto& section = account.accounts->items[0];
        OA_CHECK(section.field_count == 5);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            if (i < static_cast<uint32_t>(section.field_count))
                OA_CHECK(std::strcmp(section.fields[i].name, keys[i]) == 0);
            OA_CHECK(
                static_cast<uint32_t>(bank_get_int(&account, keys[i], 777)) ==
                write_rect_calls[c.first_call + i].arguments[2].offset
            );
        }
    }
    OA_CHECK(bank_set_int(&account, "PosX", 65538));
    OA_CHECK(bank_set_int(&account, "Radius", 0x12345678));
    TriggerRect loaded{};
    script::sim_load_trigger_rect(loaded, &account);
    OA_CHECK(loaded.origin_x == 2 && loaded.origin_z == 9);
    OA_CHECK(loaded.far_x == 45 && loaded.far_z == -30 && loaded.radius == 0x12345678);
    MapScript triggers{};
    triggers.trigger_filled[0] = 1;
    triggers.trigger_count = 1;
    triggers.triggers[0] = loaded;
    script::sim_save_map_triggers(triggers, &account);
    OA_CHECK(bank_open_account(&account, "Trigger0"));
    OA_CHECK(bank_get_int(&account, "Radius", 0) == 0x12345678);
    bank_destroy(&account);
}

void check_create_and_prepare() {
    Rig rig;
    MapScript map{};
    map.trigger_count = 4;
    map.trigger_filled[3] = 1;
    map.triggers[3].radius = 5;
    const auto& prep = prepare_cases[0];
    OA_CHECK(&script::prepare_map_script(map, "Other", rig.hooks) == &map);
    OA_CHECK(rig.init_calls == static_cast<int>(prep.call_count));
    OA_CHECK(
        rig.init_script == &map &&
        prepare_calls[prep.first_call].arguments[1].buffer == prepare_title
    );
    OA_CHECK(rig.init_calls == 1);
    OA_CHECK(std::strcmp(rig.init_title, "Other") == 0);
    OA_CHECK(rig.init_script == &map);
    OA_CHECK(map.trigger_count == 0);
    OA_CHECK(map.trigger_filled[3] == 0);
    OA_CHECK(map.triggers[3].radius == 0);

    MapScriptHolder holder{};
    holder.loaded = 1;
    int registry = 0;
    const auto& create = create_script_cases[0];
    OA_CHECK(&script::sim_create_map_script(holder, &registry, rig.hooks) == &holder);
    // The holder provides the storage for the first call.
    OA_CHECK(
        rig.init_calls + rig.alloc_calls - static_cast<int>(prep.call_count) ==
        static_cast<int>(create.call_count) - 1
    );
    OA_CHECK(
        create_script_calls[create.first_call + 2].arguments[1].buffer == create_script_registry &&
        rig.alloc_registry == &registry
    );
    OA_CHECK(holder.loaded == 0);
    OA_CHECK(rig.init_calls == 2);
    OA_CHECK(std::strcmp(rig.init_title, "Map Script") == 0);
    OA_CHECK(rig.alloc_calls == 1);
    OA_CHECK(rig.alloc_registry == &registry);
    OA_CHECK(rig.alloc_script == &holder.script);
}

void check_script_io() {
    Rig rig;
    bank::Bank account{};
    OA_CHECK(bank_reset(&account));
    MapScriptHolder holder{};
    holder.script.trigger_count = 3;
    script::sim_load_map_script(holder, &account, rig.hooks);
    OA_CHECK(holder.loaded == 1 && rig.piece_loads == 0);
    OA_CHECK(account.accounts->count == 1 && account.accounts->items[0].blob_count == 0);
    if (account.accounts->count != 1) {
        bank_destroy(&account);
        return;
    }
    script::sim_load_map_script(holder, &account, rig.hooks);
    OA_CHECK(rig.piece_loads == 0 && holder.script.trigger_count == 3);
    OA_CHECK(account.accounts->items[0].blob_count == 1);

    OA_CHECK(bank_reset(&account));
    const auto& saved = save_script_cases[0];
    holder.loaded = saved.holder_loaded;
    holder.script.trigger_count = save_slots_cases[0].script_count;
    holder.script.trigger_filled[15] = 1;
    holder.script.triggers[15] = initial_rect(save_slots_cases[0]);
    script::sim_save_map_script(holder, &account, rig.hooks);
    OA_CHECK(rig.piece_saves == 1 && rig.piece_loads == 0);
    // The piece writer saw the section and blob before any trigger account existed.
    for (uint32_t i = 0; i < saved.call_count; ++i) {
        const auto& call = save_script_calls[saved.first_call + i];
        if (call.called == save_script_calls_pieces)
            OA_CHECK(rig.piece_saves == 1 && account.accounts->items[0].blob_count == 1);
        if (call.called == save_script_calls_triggers)
            OA_CHECK(account.accounts->open == 1);
    }
    OA_CHECK(account.accounts->count == 2 && account.accounts->open == 1);
    if (account.accounts->count != 2 || account.accounts->open != 1) {
        bank_destroy(&account);
        return;
    }
    const auto& slots = save_slots_cases[0];
    for (uint32_t i = 0; i < slots.call_count; ++i) {
        if (save_slots_calls[slots.first_call + i].called == save_slots_calls_account)
            OA_CHECK(bank_open_account(&account, "Trigger15"));
        else
            OA_CHECK(account.accounts->items[account.accounts->open].field_count == 5);
    }
    OA_CHECK(bank_get_int(&account, "PosX", 0) == -5);
    OA_CHECK(bank_get_int(&account, "PosZ", 0) == 9);
    OA_CHECK(bank_get_int(&account, "FarCornerX", 0) == 45);
    OA_CHECK(bank_get_int(&account, "FarCornerZ", 0) == -30);
    OA_CHECK(bank_get_int(&account, "Radius", 0) == 0x12345678);
    OA_CHECK(bank_open_account(&account, "MapScript"));
    OA_CHECK(bank_open_blob_name(&account, "MapScriptData"));
    OA_CHECK(bank_blob_size(&account) == 1);
    bank_blob_seek(&account, 0);
    const auto& loaded = load_script_cases[0];
    MapScriptHolder out{};
    out.loaded = loaded.holder_loaded;
    out.script.trigger_count = load_slots_cases[0].script_count;
    out.script.trigger_filled[2] = 1;
    out.script.triggers[2].radius = 128;
    script::sim_load_map_script(out, &account, rig.hooks);
    OA_CHECK(out.loaded == load_script_changes[loaded.first_change].value);
    OA_CHECK(rig.piece_loads == 1);
    for (uint32_t i = 0; i < loaded.call_count; ++i) {
        const auto& call = load_script_calls[loaded.first_call + i];
        if (call.called == load_script_calls_pieces)
            OA_CHECK(rig.piece_loads == 1);
        if (call.called == load_script_calls_triggers)
            OA_CHECK(account.accounts->open == 1 && out.script.trigger_filled[15] == 1);
    }
    OA_CHECK(
        out.script.trigger_count == load_slots_changes[0].value &&
        out.script.trigger_filled[15] == 1
    );
    OA_CHECK(out.script.trigger_count == 1);
    for (int i = 0; i < 16; ++i) {
        const auto& opened = load_slots_calls[i];
        if (opened.result.offset != 0)
            OA_CHECK(out.script.trigger_filled[i] == 1);
        else if (i != 2)
            OA_CHECK(out.script.trigger_filled[i] == 0);
    }
    OA_CHECK(out.script.trigger_filled[2] == 1 && out.script.triggers[2].radius == 128);
    OA_CHECK(
        std::memcmp(&out.script.triggers[15], &holder.script.triggers[15], sizeof(TriggerRect)) == 0
    );
    OA_CHECK(account.accounts->count == 17 && account.accounts->open == 1);
    for (int i = 0; i < 15 && i + 2 < account.accounts->count; ++i) {
        char expected[16]{};
        std::snprintf(expected, sizeof expected, "Trigger%d", i);
        OA_CHECK(std::strcmp(account.accounts->items[i + 2].name, expected) == 0);
    }
    bank_destroy(&account);
}

template <typename Call>
void check_invoke(const Invoke& actual, const Call& expected) {
    const int32_t values[] = {
        actual.prefix_a,
        actual.prefix_b,
        actual.prefix_c,
        actual.arg0,
        actual.arg1,
        actual.arg2,
        actual.arg3
    };
    for (std::size_t i = 0; i < 7; ++i)
        OA_CHECK(values[i] == expected.arguments[i + 2].offset);
}

void check_destroyed_and_start() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScriptHolder holder{};
    holder.loaded = 1;
    KingdomsUnit unit{};
    unit.slot_index = destroyed_cases[0].unit_slot;
    script::sim_script_unit_destroyed(holder, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 1);
    check_invoke(rig.invokes[0], destroyed_calls[destroyed_cases[0].first_call]);
    OA_CHECK(std::strcmp(rig.invokes[0].name, "UnitDestroyed") == 0);
    OA_CHECK(rig.invokes[0].prefix_a == 0);
    OA_CHECK(rig.invokes[0].prefix_b == 1);
    OA_CHECK(rig.invokes[0].prefix_c == 1);
    OA_CHECK(rig.invokes[0].arg0 == 9);
    OA_CHECK(rig.invokes[0].arg1 == 0 && rig.invokes[0].arg2 == 0 && rig.invokes[0].arg3 == 0);

    rig.invoke_count = 0;
    script::sim_script_map_start(holder, game, rig.hooks);
    OA_CHECK(rig.invoke_count == 0);
    OA_CHECK(rig.view_calls == 0);

    holder.loaded = 0;
    game.local_seat = 10;
    game.players[10].roster_flag = map_start_cases[0].game_roster;
    script::sim_script_map_start(holder, game, rig.hooks);
    OA_CHECK(rig.invoke_count == 1);
    check_invoke(rig.invokes[0], map_start_calls[map_start_cases[0].first_call]);
    OA_CHECK(rig.marker_indexes[0] == map_start_calls[1].arguments[2].offset);
    OA_CHECK(std::strcmp(rig.invokes[0].name, "Start") == 0);
    OA_CHECK(rig.invokes[0].prefix_c == 1);
    OA_CHECK(rig.invokes[0].arg0 == 4);
    OA_CHECK(rig.view_calls == 1);
    OA_CHECK(rig.view_x == 0 && rig.view_y == 0 && rig.view_z == 0);
    OA_CHECK(rig.view_origin == script::ViewOrigin::map_corner);

    rig.marker_hit = 0x100;
    rig.marker_point.x = 10 << 16;
    rig.marker_point.z = 4 << 16;
    game.map_x = std::bit_cast<float>(int32_t{5});
    game.map_y = std::bit_cast<float>(int32_t{-3});
    rig.invoke_count = 0;
    rig.view_calls = 0;
    script::sim_script_map_start(holder, game, rig.hooks);
    OA_CHECK(rig.view_calls == 1);
    OA_CHECK(rig.view_x == 8);
    OA_CHECK(rig.view_y == 5);
    OA_CHECK(rig.view_z == 0);

    rig.marker_point.x = static_cast<int32_t>(0xffff0000u);
    rig.marker_point.z = 0;
    game.map_x = std::bit_cast<float>(int32_t{0});
    game.map_y = std::bit_cast<float>(int32_t{0});
    script::sim_script_map_start(holder, game, rig.hooks);
    OA_CHECK(rig.view_x == -1);
    OA_CHECK(rig.view_y == 0);
    OA_CHECK(rig.view_origin == script::ViewOrigin::start);
}

void check_one_start() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    rig.marker_hit = 0x100;
    rig.marker_point.x = 10 << 16;
    rig.marker_point.z = 4 << 16;
    rig.info[2].side = 15;
    rig.type_value = 0x22;
    rig.placed.slot_index = 3;
    std::snprintf(game.sides[15].commander, sizeof game.sides[15].commander, "Ada");
    game.local_seat = 2;
    game.map_x = std::bit_cast<float>(int32_t{0});
    game.map_y = std::bit_cast<float>(int32_t{0});
    script::sim_place_player_start(game, 2, 0x105, rig.hooks);
    OA_CHECK(rig.marker_calls == 1);
    OA_CHECK(rig.marker_indexes[0] == 0x105);
    OA_CHECK(game.players[2].roster_flag == 0x05);
    OA_CHECK(rig.place_count == 1);
    OA_CHECK(rig.places[0].player == 2);
    OA_CHECK(rig.places[0].type_id == 0x22);
    OA_CHECK(rig.places[0].x == 10 << 16);
    OA_CHECK(rig.places[0].z == 4 << 16);
    expect_marks(rig.places[0]);
    OA_CHECK(std::strcmp(rig.type_name, "Ada") == 0);
    OA_CHECK(rig.view_calls == 1);
    OA_CHECK(rig.view_x == 10 && rig.view_y == 4 && rig.view_z == 0);

    rig.view_calls = 0;
    game.local_seat = 10;
    script::sim_place_player_start(game, 2, 4, rig.hooks);
    OA_CHECK(rig.view_calls == 0);
    OA_CHECK(game.players[2].roster_flag == 4);
    OA_CHECK(std::strcmp(rig.type_name, "Ada") == 0);

    for (const auto& c : player_start_cases) {
        rig.info[c.player].side = c.info_side;
        rig.expected_commander_offset = player_start_calls[c.first_call + 1].arguments[0].offset;
        rig.type_calls = 0;
        game.local_seat = static_cast<uint8_t>(c.player);
        game.players[c.player].roster_flag = c.game_roster;
        rig.place_count = 0;
        script::sim_place_player_start(
            game, static_cast<int32_t>(c.player), static_cast<int32_t>(c.number), rig.hooks
        );
        OA_CHECK(rig.type_calls == 1 && rig.place_count == 1);
        OA_CHECK(rig.roster_at_lookup == 7);
        OA_CHECK(game.players[c.player].roster_flag == player_start_changes[c.first_change].value);
        const auto& placed = player_start_calls[c.first_call + 2];
        OA_CHECK(
            rig.places[0].type_id == placed.arguments[1].offset &&
            rig.places[0].x == placed.arguments[2].offset &&
            rig.places[0].z == placed.arguments[4].offset
        );
        OA_CHECK(
            rig.view_x == player_start_calls[c.first_call + 3].arguments[0].offset &&
            rig.view_y == 4
        );
    }
}

void check_current_player_info() {
    for (const bool multiplayer : {false, true}) {
        Rig rig;
        auto& game = fresh(rig);
        game.local_seat = 0;
        occupy(game.players[2], 1, 6, 5);
        rig.info[2].side = 1;
        rig.info[10].side = 15;
        rig.redirect_at_marker = 2;
        rig.marker_hit = 1;
        rig.expected_commander_offset = 15804;
        std::snprintf(game.sides[15].commander, sizeof game.sides[15].commander, "Ada");
        if (multiplayer) {
            rig.mission.kind = 3;
            KingdomsMatchSettings settings{};
            MapScriptHolder holder{};
            uint32_t state = 1;
            script::place_match_starts(holder, game, settings, state, rig.hooks);
        } else {
            script::sim_place_player_start(game, 2, 5, rig.hooks);
        }
        OA_CHECK(rig.marker_calls == 1 && rig.type_calls == 1);
        OA_CHECK(std::strcmp(rig.type_name, "Ada") == 0);
        OA_CHECK(rig.place_count == 1);
        OA_CHECK(rig.places[0].player == (multiplayer ? 6u : 2u));
    }
}

void check_match_kinds() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    KingdomsMatchSettings settings{};
    MapScriptHolder holder{};
    uint32_t state = 1;
    occupy(game.players[0], 1, 0, 0);
    rig.mission.kind = 1;
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    rig.mission.kind = 4;
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(rig.place_count == 0);
    OA_CHECK(rig.finish_calls == 0);
    OA_CHECK(state == 1);

    holder.loaded = 1;
    rig.mission.kind = 2;
    rig.marker_hit = 1;
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(rig.place_count == 0);
    OA_CHECK(rig.marker_calls == 0);
    OA_CHECK(rig.finish_calls == 0);
}

void check_multiplayer_view() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    KingdomsMatchSettings settings{};
    settings.mapping_on = 1;
    settings.los_on = 1;
    MapScriptHolder holder{};
    uint32_t state = 1;
    game.local_seat = 0;
    game.map_x = std::bit_cast<float>(int32_t{5});
    game.map_y = std::bit_cast<float>(int32_t{-3});
    game.map_pixels_x = 170;
    game.map_pixels_y = 170;
    rig.mission.kind = 3;
    rig.type_value = 0x31;
    occupy(game.players[1], 1, 7, 4);
    occupy(game.players[2], 2, 8, 5);
    occupy(game.players[3], 1, 1, 6);
    rig.info[3].flags_hi = 1;
    occupy(game.players[5], 2, 3, 7);
    rig.info[5].flags_hi = 2;
    occupy(game.players[9], 2, 2, 8);
    occupy(game.players[10], 1, 6, 4);
    add_marker(rig, 4, 10 << 16, 4 << 16);
    add_marker(rig, 5, 30 << 16, 9 << 16);
    add_marker(rig, 7, 1 << 16, 1 << 16);
    add_marker(rig, 8, 2 << 16, 2 << 16);
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(rig.place_count == 4);
    OA_CHECK(rig.places[0].player == 7);
    OA_CHECK(rig.places[1].player == 8);
    OA_CHECK(rig.places[2].player == 3);
    OA_CHECK(rig.places[3].player == 2);
    expect_marks(rig.places[0]);
    OA_CHECK(rig.places[0].type_id == 0x31);
    OA_CHECK(std::strcmp(rig.type_name, "Lord") == 0);
    OA_CHECK(rig.view_calls == 1);
    OA_CHECK(rig.view_x == 8);
    OA_CHECK(rig.view_y == 5);
    OA_CHECK(rig.view_z == 0);
    OA_CHECK(settings.mapping_on == 1);
    OA_CHECK(settings.los_on == 1);
    OA_CHECK(rig.refresh_calls == 0);
    OA_CHECK(rig.finish_calls == 1);
    OA_CHECK(rig.finish_a == 6 && rig.finish_b == 3);
    OA_CHECK(state == 1);
}

void check_scattered_start() {
    for (const auto& c : scatter_cases) {
        Rig rig;
        KingdomsGame& game = fresh(rig);
        KingdomsMatchSettings settings{};
        settings.mapping_on = 1;
        settings.los_on = 1;
        MapScriptHolder holder{};
        uint32_t state = c.seed;
        game.local_seat = 0;
        game.map_pixels_x = c.game_width;
        game.map_pixels_y = c.game_height;
        rig.mission.kind = 3;
        rig.type_value = 34;
        rig.info[0].side = c.info_side;
        rig.expected_commander_offset = scatter_calls[c.first_call + 2].arguments[0].offset;
        occupy(game.players[0], c.game_status, c.game_index, c.game_roster);
        script::place_match_starts(holder, game, settings, state, rig.hooks);
        OA_CHECK(rig.place_count == 1);
        OA_CHECK(rig.type_calls == 1);
        OA_CHECK(rig.places[0].player == 6);
        const auto& placed = scatter_calls[c.first_call + 3];
        OA_CHECK(rig.places[0].x == placed.arguments[2].offset);
        OA_CHECK(rig.places[0].y == 0);
        OA_CHECK(rig.places[0].z == placed.arguments[4].offset);
        OA_CHECK(state == c.seed_after);
        const auto& view = scatter_calls[c.first_call + 4];
        OA_CHECK(rig.view_x == view.arguments[0].offset);
        OA_CHECK(rig.view_y == view.arguments[1].offset);
        OA_CHECK(rig.finish_a == 6 && rig.finish_b == 3);
    }
}

void check_open_local() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    KingdomsMatchSettings settings{};
    settings.mapping_on = 1;
    settings.los_on = 1;
    MapScriptHolder holder{};
    uint32_t state = 1;
    game.local_seat = 0;
    game.map_x = std::bit_cast<float>(int32_t{5});
    game.map_y = std::bit_cast<float>(int32_t{-3});
    KingdomsUnit live[2]{};
    rig.env.units = live;
    rig.env.unit_count = 2;
    rig.last_sight_unit = &live[1];
    rig.info[0].flags_hi = 1;
    rig.mission.kind = 3;
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(settings.mapping_on == 0);
    OA_CHECK(settings.los_on == 0);
    OA_CHECK(rig.refresh_calls == 1);
    rig.env.unit_count = 1;
    rig.last_sight_unit = &live[0];
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    rig.env.unit_count = 0;
    rig.env.units = nullptr;
    rig.last_sight_unit = nullptr;
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(rig.refresh_calls == 3);
    OA_CHECK(rig.view_x == 2);
    OA_CHECK(rig.view_y == -1);
    OA_CHECK(rig.view_origin == script::ViewOrigin::half_window);
    OA_CHECK(rig.view_z == 0);
    OA_CHECK(rig.finish_calls == 3);

    settings.mapping_on = 1;
    settings.los_on = 1;
    rig.info[0].flags_hi = 0;
    rig.refresh_calls = 0;
    rig.view_calls = 0;
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(settings.mapping_on == 1);
    OA_CHECK(rig.refresh_calls == 0);
    OA_CHECK(rig.view_x == -2);
    OA_CHECK(rig.view_y == 1);
    OA_CHECK(rig.view_origin == script::ViewOrigin::start);
}

void check_skirmish_order() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    KingdomsMatchSettings settings{};
    MapScriptHolder holder{};
    uint32_t state = 1;
    game.local_seat = 10;
    rig.mission.kind = 2;
    rig.marker_hit = 1;
    occupy(game.players[0], 1, 4, 0);
    occupy(game.players[2], 3, 5, 0);
    occupy(game.players[3], 4, 1, 0);
    occupy(game.players[4], 1, 10, 0);
    occupy(game.players[9], 2, 9, 0);
    occupy(game.players[10], 1, 6, 0);
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(rig.marker_calls == 3);
    OA_CHECK(rig.marker_indexes[0] == 0);
    OA_CHECK(rig.marker_indexes[1] == 1);
    OA_CHECK(rig.marker_indexes[2] == 2);
    OA_CHECK(rig.place_count == 3);
    OA_CHECK(rig.places[0].player == 0);
    OA_CHECK(rig.places[1].player == 2);
    OA_CHECK(rig.places[2].player == 9);
    OA_CHECK(game.players[0].roster_flag == 0);
    OA_CHECK(game.players[2].roster_flag == 1);
    OA_CHECK(game.players[9].roster_flag == 2);
    OA_CHECK(rig.finish_calls == 0);
    OA_CHECK(rig.drawn == 0);
}

void check_shuffle(std::initializer_list<int32_t> draws, std::initializer_list<int32_t> starts) {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    KingdomsMatchSettings settings{};
    settings.random_start_locations = 7;
    MapScriptHolder holder{};
    uint32_t state = 1;
    game.local_seat = 10;
    rig.mission.kind = 2;
    rig.marker_hit = 1;
    rig.draws = draws;
    occupy(game.players[10], 1, 6, 0);
    for (std::size_t i = 0; i < starts.size(); ++i)
        occupy(game.players[i], 1, static_cast<uint8_t>(i), 99);
    script::place_match_starts(holder, game, settings, state, rig.hooks);
    OA_CHECK(rig.drawn == draws.size());
    OA_CHECK(rig.place_count == static_cast<int>(starts.size()));
    OA_CHECK(rig.marker_calls == rig.place_count && state == 1);
    std::size_t seat = 0;
    for (const int32_t number : starts) {
        OA_CHECK(rig.marker_indexes[seat] == number);
        OA_CHECK(game.players[seat].roster_flag == number);
        OA_CHECK(rig.places[seat].player == seat);
        ++seat;
    }
}

void check_skirmish_shuffle() {
    check_shuffle({0}, {});
    check_shuffle({16384}, {0});
    check_shuffle({16383}, {0, 1});
    check_shuffle({16384, 0}, {1, 0});
    check_shuffle({0, 0}, {2, 0, 1});
    check_shuffle({1, 1}, {1, 2, 0});
    check_shuffle({41, 18467}, {1, 2, 0});
    check_shuffle({6334, 26500, 19169}, {2, 0, 3, 1});
    check_shuffle(
        {41, 18467, 6334, 26500, 19169, 15724, 11478, 29358, 26962}, {4, 3, 0, 2, 6, 7, 8, 9, 5, 1}
    );
}

KingdomsUnit finished_unit() {
    KingdomsUnit unit{};
    unit.flags = k_alive;
    unit.slot_index = 9;
    unit.seat_byte = 6;
    return unit;
}

void check_unit_created() {
    for (const auto& c : created_cases) {
        Rig observed;
        MapScript script_state{};
        KingdomsUnit initial{};
        initial.slot_index = c.unit_slot;
        initial.flags = c.unit_flags;
        initial.seat_byte = c.unit_seat;
        initial.build_remaining = float_from(c.unit_remaining);
        auto actual = initial;
        script::sim_script_unit_created(script_state, actual, observed.hooks);
        check_changes(initial, actual, c, created_changes);
        OA_CHECK(observed.invoke_count == static_cast<int>(c.call_count));
        if (c.call_count != 0)
            check_invoke(observed.invokes[0], created_calls[c.first_call]);
    }
    Rig rig;
    MapScript map{};
    KingdomsUnit unit = finished_unit();
    unit.flags = 0;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 0);

    unit = finished_unit();
    unit.flags = k_alive | 0x1000u;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 0);

    unit = finished_unit();
    unit.build_remaining = 1.0f;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 0);

    unit.build_remaining = float_from(0x7f800000u);
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 0);

    unit.build_remaining = float_from(0x80000000u);
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 1);
    OA_CHECK(std::strcmp(rig.invokes[0].name, "UnitCreated") == 0);
    OA_CHECK(rig.invokes[0].prefix_a == 0);
    OA_CHECK(rig.invokes[0].prefix_b == 1);
    OA_CHECK(rig.invokes[0].prefix_c == 2);
    OA_CHECK(rig.invokes[0].arg0 == 9);
    OA_CHECK(rig.invokes[0].arg1 == 6);
    OA_CHECK(rig.invokes[0].arg2 == 0 && rig.invokes[0].arg3 == 0);
    OA_CHECK((unit.trigger_bits & k_armed) != 0);

    rig.invoke_count = 0;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 0);

    unit = finished_unit();
    unit.build_remaining = float_from(0x7fc00000u);
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 1);

    unit = finished_unit();
    map.trigger_count = 1;
    map.trigger_filled[2] = 1;
    map.triggers[2].far_x = 10;
    map.triggers[2].far_z = 10;
    unit.cell[0] = 1;
    unit.cell[1] = 1;
    rig.invoke_count = 0;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 2);
    OA_CHECK(std::strcmp(rig.invokes[1].name, "TriggerHit") == 0);
    OA_CHECK(rig.invokes[1].prefix_a == 0 && rig.invokes[1].prefix_b == 1);
    OA_CHECK(rig.invokes[1].prefix_c == 3);
    OA_CHECK(rig.invokes[1].arg0 == 2);
    OA_CHECK(rig.invokes[1].arg1 == 9);
    OA_CHECK(rig.invokes[1].arg2 == 6);
    OA_CHECK(rig.invokes[1].arg3 == 0);

    unit = finished_unit();
    map = {};
    map.trigger_count = 1;
    map.trigger_filled[15] = 1;
    map.triggers[15].far_x = 3;
    map.triggers[15].far_z = 3;
    rig.invoke_count = 0;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 2);
    OA_CHECK(rig.invokes[1].arg0 == 15);
    OA_CHECK(unit.trigger_bits == 0x80008000u);
    unit = finished_unit();
    map.trigger_filled[0] = 1;
    rig.invoke_count = 0;
    script::sim_script_unit_created(map, unit, rig.hooks);
    OA_CHECK(rig.invoke_count == 2 && rig.invokes[1].arg0 == 0);
    OA_CHECK(unit.trigger_bits == 0x80000001u);
}

void check_cue() {
    Rig rig;
    KingdomsGame game{};
    OA_CHECK(script::play_mission_cue(game, "Horn", 0, rig.hooks) == 0);
    OA_CHECK(rig.sound_calls == 0);
    OA_CHECK(rig.gap_calls == 1);

    rig.gap_calls = 0;
    OA_CHECK(script::play_mission_cue(game, "Horn", 1, rig.hooks) == 0);
    OA_CHECK(rig.sound_calls == 0);

    rig.gap = 4;
    OA_CHECK(script::play_mission_cue(game, "Horn", 1, rig.hooks) == 0);
    OA_CHECK(rig.sound_calls == 1);
    OA_CHECK(rig.sound_kind == 1);
    OA_CHECK(rig.sound_zero == 0);
    OA_CHECK(rig.sound_volume == 0x7f);
    OA_CHECK(std::strcmp(rig.sound_name, "Horn") == 0);

    rig.gap = 0;
    rig.gap_calls = 0;
    rig.sound_calls = 0;
    OA_CHECK(script::play_mission_cue(game, "Horn", 2, rig.hooks) == 0);
    OA_CHECK(rig.gap_calls == 0);
    OA_CHECK(rig.sound_calls == 1);
    OA_CHECK(rig.sound_kind == 2);

    rig.gap_calls = 0;
    rig.sound_calls = 0;
    OA_CHECK(script::play_mission_cue(game, "Horn", 4, rig.hooks) == 0);
    OA_CHECK(rig.gap_calls == 0);
    OA_CHECK(rig.sound_kind == 4);
    for (const auto& c : cue_cases) {
        rig.sound_calls = 0;
        OA_CHECK(
            script::play_mission_cue(game, "Horn", static_cast<int32_t>(c.kind), rig.hooks) ==
            c.result
        );
        OA_CHECK(rig.sound_calls == static_cast<int>(c.call_count));
        const auto& call = cue_calls[c.first_call];
        OA_CHECK(
            rig.sound_kind == call.arguments[1].offset &&
            rig.sound_zero == call.arguments[2].offset &&
            rig.sound_volume == call.arguments[3].offset
        );
    }
    OA_CHECK(rig.sound_volume == 0x7f);

    rig.sound_calls = 0;
    rig.gap_calls = 0;
    OA_CHECK(script::play_mission_cue(game, "Horn", 8, rig.hooks) == 0);
    OA_CHECK(rig.sound_calls == 0);
    OA_CHECK(rig.gap_calls == 1);
}

uint32_t run_command(
    Rig& rig,
    MapScript& map,
    KingdomsGame& game,
    std::span<KingdomsUnit> units,
    const char* line,
    int32_t& argc,
    uint32_t* argv
) {
    rig.env.units = units.data();
    rig.env.unit_count = static_cast<int32_t>(units.size());
    return script::sim_exec_mission_command(map, game, units, line, argc, argv, rig.hooks);
}

void check_create_command() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScript map{};
    KingdomsUnit units[1]{};
    int32_t argc = 1;
    words(rig, "Create", "Knight");
    OA_CHECK(run_command(rig, map, game, units, "Create", argc, nullptr) == 0);
    OA_CHECK(rig.find_calls == 0);

    game.local_seat = 4;
    game.players[4].index = 9;
    rig.have_def = true;
    rig.def.id = 0xab;
    rig.def.footprint_x = 1;
    rig.def.footprint_z = 1;
    rig.def.bmcode = 1;
    rig.placed.slot_index = 42;
    argc = 2;
    uint32_t argv2[3] = {2, 0, 7};
    words(rig, "Create", "Knight");
    rig.prepared[2] = "extra";
    rig.prepared_count = 3;
    OA_CHECK(run_command(rig, map, game, units, "Create Knight extra", argc, argv2) == 42);
    OA_CHECK(std::strcmp(rig.find_name, "Knight") == 0);
    OA_CHECK(rig.places[0].player == 4);
    OA_CHECK(rig.places[0].type_id == 0xab);
    OA_CHECK(rig.places[0].x == 0x280000);
    OA_CHECK(rig.places[0].y == 0);
    OA_CHECK(rig.places[0].z == 0x80000);
    expect_marks(rig.places[0]);
    OA_CHECK(rig.snap_calls == 1);
    OA_CHECK(rig.token_end == nullptr);

    rig.def.bmcode = 0;
    rig.def.footprint_z = 2;
    argc = 3;
    uint32_t argv3[3] = {0x105, 3, 5};
    rig.place_count = 0;
    words(rig, "create", "Knight");
    OA_CHECK(run_command(rig, map, game, units, "create", argc, argv3) == 42);
    OA_CHECK(rig.places[0].player == 5);
    OA_CHECK(rig.places[0].x == 0x380000);
    OA_CHECK(rig.places[0].y == k_snap_height);
    OA_CHECK(rig.places[0].z == 0x600000);

    // A unit that moves gets no height of its own. It is handed the building's.
    rig.def.bmcode = 1;
    rig.place_count = 0;
    words(rig, "create", "Knight");
    OA_CHECK(run_command(rig, map, game, units, "create", argc, argv3) == 42);
    OA_CHECK(rig.places[0].y == k_snap_height);
    OA_CHECK(map.create_height == k_snap_height);
    rig.def.bmcode = 0;
    rig.place_count = 1;

    words(rig, "CREATE", "Knight");
    rig.have_def = false;
    argc = 3;
    OA_CHECK(run_command(rig, map, game, units, "CREATE", argc, argv3) == 0);
    OA_CHECK(rig.find_calls == 4);
    rig.have_def = true;
    rig.place_null = true;
    OA_CHECK(run_command(rig, map, game, units, "CREATE Knight", argc, argv3) == 0);
    OA_CHECK(rig.place_count == 2);

    words(rig, "Creatf", "Knight");
    rig.have_def = true;
    OA_CHECK(run_command(rig, map, game, units, "Creatf", argc, argv3) == 0);
}

void check_kill_and_mission() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScript map{};
    KingdomsUnit units[3]{};
    int32_t argc = 0;
    words(rig, "Kill");
    OA_CHECK(run_command(rig, map, game, units, "Kill", argc, nullptr) == 0);
    OA_CHECK(rig.kill_calls == 1);

    words(rig, "SetMission");
    argc = 2;
    uint32_t argv[1] = {1};
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    OA_CHECK(rig.parse_calls == 0);
    argc = 1;
    argv[0] = 0;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    units[1].flags = k_alive;
    argv[0] = 1;
    units[1].flags = 0;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    units[1].flags = k_alive | 0x1000u;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    units[1].flags = k_alive;
    rig.null_seat = true;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    rig.null_seat = false;
    rig.seat = &game.players[0];
    occupy(game.players[0], 3, 0, 0);
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    OA_CHECK(rig.parse_calls == 0);
    game.players[0].status = 1;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    OA_CHECK(rig.parse_calls == 1);
    OA_CHECK(std::strcmp(rig.order_text, "XYZ") == 0);
    const int16_t build[] = {7};
    const std::span<const int16_t> lists[] = {build};
    rig.hooks.build_lists = lists;
    rig.def.build_list_a = 1;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    OA_CHECK(rig.parse_calls == 2);
    const char* stop{};
    rig.hooks.order_text = nullptr;
    rig.hooks.missing_command = &stop;
    OA_CHECK(run_command(rig, map, game, units, "SetMissionXYZ", argc, argv) == 0);
    OA_CHECK(stop && std::strcmp(stop, "sim_parse_order_text") == 0);
    OA_CHECK(rig.parse_calls == 2);
}

void check_attack_and_values() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScript map{};
    KingdomsUnit units[3]{};
    units[1].flags = k_alive;
    units[2].flags = k_alive;
    rig.seat = &game.players[0];
    occupy(game.players[0], 1, 0, 0);
    rig.script_byte = 9;
    int32_t argc = 2;
    uint32_t argv[2] = {1, 2};
    words(rig, "Attack");
    argc = 1;
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    argc = 2;
    argv[1] = 0;
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    argv[1] = 2;
    units[2].flags = 0;
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    OA_CHECK(rig.choose_calls == 0);
    units[2].flags = k_alive;
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    OA_CHECK(rig.choose_calls == 1);
    OA_CHECK(rig.issue_calls == 1);

    rig.script_byte = 0;
    rig.issue_calls = 0;
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    OA_CHECK(rig.issue_calls == 0);

    units[1].flags = k_alive | 0x1000u;
    rig.choose_calls = 0;
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    OA_CHECK(rig.choose_calls == 0);
    units[1].flags = k_alive;
    units[2].flags = k_alive | 0x1000u;
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    OA_CHECK(rig.choose_calls == 0);
    units[2].flags = k_alive;
    game.players[0].status = 3;
    OA_CHECK(run_command(rig, map, game, units, "Attack", argc, argv) == 0);
    OA_CHECK(rig.choose_calls == 0);

    words(rig, "WriteValue", "Gold");
    argc = 1;
    argv[0] = 40;
    OA_CHECK(run_command(rig, map, game, units, "WriteValue", argc, argv) == 0);
    OA_CHECK(rig.open_mode == 0);
    OA_CHECK(std::strcmp(rig.open_name, "Mission Scripts") == 0);
    OA_CHECK(std::strcmp(rig.transfer_token, "Gold") == 0);
    OA_CHECK(rig.transfer_slot == argv);
    OA_CHECK(rig.transfer_extra == 0);
    OA_CHECK(rig.close_calls == 1);

    words(rig, "ReadValue", "Gold");
    rig.store_through_slot = true;
    rig.stored_bits = 0x12345678;
    argc = 1;
    argv[0] = 40;
    OA_CHECK(run_command(rig, map, game, units, "ReadValue", argc, argv) == 0x12345678u);
    OA_CHECK(rig.open_mode == 1);
    OA_CHECK(rig.transfer_extra == 40);
    OA_CHECK(std::strcmp(rig.transfer_token, "Gold") == 0);
    OA_CHECK(rig.transfer_slot == &argc && rig.close_calls == 2 && rig.transfer_calls == 2);
    OA_CHECK(argc == 0x12345678);
    argc = 0;
    OA_CHECK(run_command(rig, map, game, units, "ReadValue Gold", argc, nullptr) == 0x12345678u);
    OA_CHECK(rig.transfer_extra == 0);
}

void check_trigger_commands() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScript map{};
    KingdomsUnit units[3]{};
    map.trigger_count = 16;
    int32_t argc = 5;
    uint32_t argv[5] = {0, 1, 2, 3, 4};
    words(rig, "SetTrigger");
    OA_CHECK(run_command(rig, map, game, units, "SetTrigger", argc, argv) == 0);
    OA_CHECK(map.trigger_filled[0] == 0);

    map.trigger_count = 0;
    map.trigger_filled[2] = 1;
    argv[0] = 2;
    OA_CHECK(run_command(rig, map, game, units, "SetTrigger", argc, argv) == 0);
    OA_CHECK(map.trigger_count == 0);

    map.triggers[1].far_x = 17476;
    map.triggers[1].far_z = 13107;
    argc = 4;
    argv[0] = 1;
    argv[1] = 3;
    argv[2] = static_cast<uint32_t>(int32_t{-2});
    argv[3] = 0x19;
    OA_CHECK(run_command(rig, map, game, units, "SetTrigger", argc, argv) == 1);
    OA_CHECK(map.triggers[1].origin_x == 3);
    OA_CHECK(map.triggers[1].origin_z == -2);
    OA_CHECK(map.triggers[1].far_x == 17476);
    OA_CHECK(map.triggers[1].far_z == 13107);
    OA_CHECK(map.triggers[1].radius == 0x19);
    OA_CHECK(map.trigger_count == 1);

    map.triggers[0].radius = 99;
    argc = 5;
    argv[0] = 0;
    argv[1] = 1;
    argv[2] = 2;
    argv[3] = 4;
    argv[4] = 0xfffe;
    OA_CHECK(run_command(rig, map, game, units, "SetTrigger", argc, argv) == 0);
    OA_CHECK(map.triggers[0].origin_x == 1);
    OA_CHECK(map.triggers[0].origin_z == 2);
    OA_CHECK(map.triggers[0].far_x == 4);
    OA_CHECK(map.triggers[0].far_z == -2);
    OA_CHECK(map.triggers[0].radius == 0);
    OA_CHECK(map.trigger_filled[0] == 1);
    OA_CHECK(map.trigger_count == 2);

    map.trigger_filled[3] = 1;
    map.trigger_count = 4;
    units[0].flags = 0;
    units[0].trigger_bits = 1u << 3;
    units[1].flags = k_alive;
    units[1].trigger_bits = 1u << 3;
    units[2].flags = k_alive;
    units[2].trigger_bits = 1u << 1;
    words(rig, "RemoveTrigger");
    argc = 1;
    argv[0] = 3;
    OA_CHECK(run_command(rig, map, game, units, "RemoveTrigger", argc, argv) == 0);
    OA_CHECK(map.trigger_filled[3] == 0);
    OA_CHECK(map.trigger_count == 3);
    OA_CHECK(units[0].trigger_bits == (1u << 3));
    OA_CHECK(units[1].trigger_bits == 0);
    OA_CHECK(units[2].trigger_bits == (1u << 1));

    argv[0] = 3;
    OA_CHECK(run_command(rig, map, game, units, "RemoveTrigger", argc, argv) == 0);
    OA_CHECK(map.trigger_count == 3);
    argv[0] = 0;
    OA_CHECK(run_command(rig, map, game, units, "RemoveTrigger", argc, argv) == 0);
    OA_CHECK(map.trigger_filled[0] == 0 && map.trigger_count == 2);
}

void check_type_capture_shake() {
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScript map{};
    KingdomsUnit units[2]{};
    int32_t argc = 1;
    uint32_t argv[2] = {0, 0};
    words(rig, "GetUtype", "Knight");
    rig.type_value = 0x10001;
    OA_CHECK(run_command(rig, map, game, units, "GetUtype", argc, argv) == 1);
    rig.type_value = 0x10000;
    OA_CHECK(run_command(rig, map, game, units, "GetUtype", argc, argv) == 0);
    rig.type_value = 0xffff;
    OA_CHECK(run_command(rig, map, game, units, "GetUtype", argc, argv) == 0xffff);
    OA_CHECK(std::strcmp(rig.type_name, "Knight") == 0);
    words(rig, "GetUtype");
    rig.type_value = 0;
    OA_CHECK(run_command(rig, map, game, units, "GetUtype", argc, argv) == 0);
    OA_CHECK(std::strcmp(rig.type_name, "") == 0);

    units[1].flags = k_alive;
    words(rig, "Capture");
    argc = 2;
    argv[0] = 1;
    argv[0] = 0;
    OA_CHECK(run_command(rig, map, game, units, "Capture", argc, argv) == 0);
    argv[0] = 1;
    units[1].flags = 0;
    OA_CHECK(run_command(rig, map, game, units, "Capture", argc, argv) == 0);
    units[1].flags = k_alive;
    OA_CHECK(run_command(rig, map, game, units, "Capture", argc, argv) == 0);
    occupy(game.players[10], 1, 0, 0);
    rig.convert_result = 0x1234abcdu;
    argv[1] = 10;
    OA_CHECK(run_command(rig, map, game, units, "Capture", argc, argv) == 0);
    OA_CHECK(rig.convert_calls == 0);
    argv[1] = 5;
    occupy(game.players[5], 3, 0, 0);
    game.players[5].unit_limit = 0;
    game.players[5].units_built = 1;
    OA_CHECK(run_command(rig, map, game, units, "Capture", argc, argv) == 0);
    game.players[5].units_built = 0;
    rig.info[5].flags_hi = 1;
    OA_CHECK(run_command(rig, map, game, units, "Capture", argc, argv) == 0);
    OA_CHECK(rig.convert_calls == 0);
    rig.info[5].flags_hi = 0;
    rig.convert_result = 0x1234abcdu;
    OA_CHECK(run_command(rig, map, game, units, "Capture", argc, argv) == 0xabcdu);
    OA_CHECK(rig.convert_calls == 1);
    OA_CHECK(rig.convert_zero == 0);

    words(rig, "ScreenShake");
    for (const auto& c : shake_cases) {
        argc = static_cast<int32_t>(c.argc);
        argv[0] = c.args_strength;
        argv[1] = c.args_duration;
        OA_CHECK(run_command(rig, map, game, units, "ScreenShake", argc, argv) == c.result);
        const auto& call = shake_calls[c.first_call];
        OA_CHECK(
            rig.blend_first == call.arguments[0].offset &&
            rig.blend_frames == call.arguments[1].offset
        );
    }
    const int32_t samples[][2] = {
        {1000, 30},
        {-1000, -30},
        {0, 0},
        {33, 0},
        {34, 1},
        {50, 1},
        {100000000, -1294967},
        {-100000000, 1294967},
        {-1, 0},
    };
    for (const auto& sample : samples) {
        argv[0] = 0x222;
        argv[1] = static_cast<uint32_t>(sample[0]);
        OA_CHECK(run_command(rig, map, game, units, "ScreenShake", argc, argv) == 0);
        OA_CHECK(rig.blend_first == 0x222);
        OA_CHECK(rig.blend_frames == sample[1]);
    }

    words(rig, "Dance");
    OA_CHECK(run_command(rig, map, game, units, "Dance", argc, argv) == 0);
    OA_CHECK(rig.kill_calls == 0);
}

void check_attributes() {
    for (const auto& c : mission_cases) {
        Rig observed;
        KingdomsGame& match = fresh(observed);
        MapScript script_state{};
        std::array<KingdomsUnit, 2> before{};
        before[1].flags = c.units_flags;
        before[1].mana_max = float_from(c.units_mana);
        observed.def.max_damage = c.definition_maximum;
        auto actual = before;
        int32_t count = static_cast<int32_t>(c.argc);
        uint32_t values[] = {c.args_id, c.args_percent};
        const bool health = std::strcmp(c.name, "SetAttribute HealthPercentage") == 0;
        words(observed, "SetAttribute", health ? "HealthPercentage" : "ManaPercentage");
        OA_CHECK(
            run_command(observed, script_state, match, actual, c.name, count, values) == c.result
        );
        check_changes(before, actual, c, mission_changes);
    }
    Rig rig;
    KingdomsGame& game = fresh(rig);
    MapScript map{};
    KingdomsUnit units[2]{};
    units[1].flags = k_alive | 0x1000u;
    units[1].health = 0;
    rig.def.max_damage = 300;
    int32_t argc = 2;
    uint32_t argv[2] = {1, 50};
    words(rig, "SetAttribute", "HealthPercentage");
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].health == 150);
    argv[0] = 0;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute HealthPercentage", argc, argv) == 0);
    argv[0] = 1;

    rig.prepared_count = 3;
    rig.prepared[2] = "more";
    units[1].health = 77;
    OA_CHECK(
        run_command(rig, map, game, units, "SetAttribute HealthPercentage more", argc, argv) == 0
    );
    OA_CHECK(units[1].health == 77);
    words(rig, "SetAttribute", "HealthPercentage");
    // Keep a live sentinel just past the match range.
    OA_CHECK(
        run_command(
            rig, map, game, std::span{units}.first(1), "SetAttribute HealthPercentage", argc, argv
        ) == 0
    );
    OA_CHECK(units[1].health == 77);
    rig.def.max_damage = 60000;
    argv[1] = 50000;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute HealthPercentage", argc, argv) == 0);
    OA_CHECK(static_cast<uint16_t>(units[1].health) == 0xc380);
    rig.def.max_damage = 0x10000;
    argv[1] = 0x10000;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].health == 0);

    words(rig, "SetAttribute", "healthpercentage");
    rig.prepared_count = 1;
    units[1].health = 7;
    argv[1] = 50;
    rig.def.max_damage = 300;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].health == 7);

    words(rig, "SetAttribute", "ManaPercentage");
    units[1].mana_max = 200.0f;
    units[1].mana_current = 1.0f;
    argv[1] = 50;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(float_bits(units[1].mana_current) == 0x42c80000u);

    units[1].mana_max = 50.0f;
    argv[1] = 200;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].mana_current == 50.0f);

    units[1].mana_max = float_from(0x7fc00000u);
    units[1].mana_current = 3.0f;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(float_bits(units[1].mana_current) == 0x7fc00000u);

    words(rig, "SetAttribute", "AttackPercentage");
    argv[1] = 80;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(float_bits(units[1].attack_scale) == 0x3f4cccccu);
    argv[1] = 100;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(float_bits(units[1].attack_scale) == 0x3f800000u);

    words(rig, "SetAttribute", "ArmorPercentage");
    argv[1] = static_cast<uint32_t>(int32_t{-50});
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(float_bits(units[1].armor_scale) == 0xbf000000u);

    words(rig, "SetAttribute", "SpeedPercentage");
    units[1].health = 4;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].health == 4);

    units[1].flags = 0;
    words(rig, "SetAttribute", "HealthPercentage");
    argc = 2;
    argv[1] = 50;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].health == 4);

    argc = 1;
    units[1].flags = k_alive;
    OA_CHECK(run_command(rig, map, game, units, "SetAttribute", argc, argv) == 0);
    OA_CHECK(units[1].health == 4);
}

// clang-format off
// Reference cases, generated: set pswnqynkzh, 40 cases. Do not edit by hand.
enum MissionValueBuffer : int8_t { mission_value_game, mission_value_units, mission_value_settings, mission_value_info, mission_value_root, mission_value_mission };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MissionValueRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MissionValueCase {
    const char* name{};
    int32_t selector{};
    uint32_t first{};
    uint16_t game_limit{};
    uint32_t game_word{};
    MissionValueRef game_info{};
    int16_t game_per_seat{};
    uint32_t game_alive{};
    MissionValueRef game_first{};
    MissionValueRef game_last{};
    MissionValueRef game_mission{};
    int32_t game_width{};
    int32_t game_height{};
    uint32_t game_tick{};
    uint16_t units_kind{};
    int16_t units_x{};
    int16_t units_z{};
    uint8_t units_seat{};
    uint32_t units_flags{};
    uint8_t settings_los{};
    uint8_t settings_mapping{};
    uint8_t info_side{};
    MissionValueRef root_settings{};
    MissionValueRef match{};
    MissionValueRef owner{};
    uint32_t result{};
    /// Index into mission_value_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MissionValueCase mission_value_cases[] = {
    {"selector_0", 0, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 0u, 0, 0},
    {"selector_1", 1, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 3u, 0, 0},
    {"selector_5", 5, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 511u, 0, 0},
    {"selector_6", 6, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 65550u, 0, 0},
    {"selector_7", 7, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 65529u, 0, 0},
    {"selector_10", 10, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 4078u, 0, 1},
    {"selector_11", 11, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 291u, 1, 1},
    {"selector_15", 15, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 34u, 2, 0},
    {"selector_16", 16, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 17u, 2, 0},
    {"selector_20", 20, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 234u, 2, 0},
    {"selector_21", 21, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 143u, 2, 0},
    {"selector_30", 30, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 54321u, 2, 0},
    {"selector_31", 31, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 8u, 2, 0},
    {"selector_35", 35, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 4294967265u, 2, 0},
    {"selector_36", 36, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 452u, 2, 0},
    {"selector_40", 40, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 2953515040u, 2, 0},
    {"selector_41", 41, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 216u, 2, 0},
    {"selector_42", 42, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 0u, 2, 0},
    {"selector_-1", -1, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 0u, 2, 0},
    {"null30", 30, 0u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 0u, 2, 0},
    {"past30", 30, 2u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 0u, 2, 0},
    {"high30", 30, 65537u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 54321u, 2, 0},
    {"dead30", 30, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 4278190079u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 0u, 2, 0},
    {"null31", 31, 0u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 10u, 2, 0},
    {"past31", 31, 2u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 10u, 2, 0},
    {"high31", 31, 65537u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 8u, 2, 0},
    {"dead31", 31, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 4278190079u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 10u, 2, 0},
    {"null35", 35, 0u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 0u, 2, 0},
    {"past35", 35, 2u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 0u, 2, 0},
    {"high35", 35, 65537u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 4294967265u, 2, 0},
    {"dead35", 35, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 4278190079u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 0u, 2, 0},
    {"null36", 36, 0u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 0u, 2, 0},
    {"past36", 36, 2u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 0u, 2, 0},
    {"high36", 36, 65537u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 452u, 2, 0},
    {"dead36", 36, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 4278190079u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 0u, 2, 0},
    {"no_marker10", 10, 7u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 0u, 2, 1},
    {"no_marker11", 11, 7u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 91u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 0u, 3, 1},
    {"tick_29", 1, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 29u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 0u, 4, 0},
    {"tick_30", 1, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 30u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 1u, 4, 0},
    {"tick_4294967295", 1, 1u, 511u, 2953515040u, {mission_value_info, 0}, -7, 65550u, {mission_value_units, 0}, {mission_value_units, 312}, {mission_value_mission, 0}, 234, 143, 4294967295u, 54321u, -31, 452, 8u, 17301504u, 17u, 34u, 216u, {mission_value_settings, 0}, {mission_value_game, 0}, {mission_value_root, 0}, 143165576u, 4, 0},
};
enum MissionValueCalled : uint8_t { mission_value_calls_marker };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MissionValueCall {
    MissionValueCalled called{};
    uint8_t argument_count{};
    MissionValueRef arguments[3]{};
    MissionValueRef result{};
};
inline constexpr MissionValueCall mission_value_calls[] = {
    {mission_value_calls_marker, 3, {{mission_value_mission, 0}, {-2, 0}, {-1, 1}}, {-1, 1}},
    {mission_value_calls_marker, 3, {{mission_value_mission, 0}, {-2, 0}, {-1, 1}}, {-1, 1}},
    {mission_value_calls_marker, 3, {{mission_value_mission, 0}, {-2, 0}, {-1, 7}}, {-1, 0}},
    {mission_value_calls_marker, 3, {{mission_value_mission, 0}, {-2, 0}, {-1, 7}}, {-1, 0}},
};
// End of reference cases pswnqynkzh.
// clang-format on

void check_mission_values() {
    struct Query {
        KingdomsPlayerInfo info{};
        std::span<const MissionValueCall> calls{};
    };

    for (const auto& c : mission_value_cases) {
        KingdomsGame game{};
        KingdomsMatchSettings settings{};
        KingdomsUnit units[2]{};
        game.sim_tick = c.game_tick;
        game.units_per_player = c.game_per_seat;
        game.alive_count = c.game_alive;
        game.map_tiles_x = c.game_width;
        game.map_tiles_y = c.game_height;
        game.players[1].unit_limit = c.game_limit;
        game.players[1].score = c.game_word;
        game.players[1].player_info = 1;
        settings.los_on = c.settings_los;
        settings.mapping_on = c.settings_mapping;
        units[1].type_index = c.units_kind;
        units[1].seat_byte = c.units_seat;
        units[1].cell[0] = c.units_x;
        units[1].cell[1] = c.units_z;
        units[1].flags = c.units_flags;
        Query query{};
        query.info.side = c.info_side;
        query.calls = std::span{mission_value_calls}.subspan(c.first_call, c.call_count);
        MapScriptHooks hooks{};
        hooks.context = &query;
        hooks.player_info = [](void* context,
                               const KingdomsPlayer& seat) -> const KingdomsPlayerInfo* {
            OA_CHECK(seat.player_info == 1);
            return &static_cast<Query*>(context)->info;
        };
        hooks.marker_point =
            [](void* context, const KingdomsGame&, CellPoint& point, int32_t index) {
                auto& calls = static_cast<Query*>(context)->calls;
                OA_CHECK(!calls.empty());
                if (calls.empty())
                    std::abort();
                const auto& call = calls.front();
                calls = calls.subspan(1);
                OA_CHECK(call.called == mission_value_calls_marker);
                OA_CHECK(call.arguments[2].offset == index);
                point = {static_cast<int32_t>(0xfeed0000u), 0, 0x12340000};
                return static_cast<int32_t>(call.result.offset);
            };
        OA_CHECK(
            script::cob_get_mission_value(
                game, settings, units, c.selector, static_cast<int32_t>(c.first), hooks
            ) == c.result
        );
        OA_CHECK(query.calls.empty());
    }
}

// clang-format off
// Reference cases, generated: set qjyxsgpqqr, 12 cases. Do not edit by hand.
enum MissionSetBuffer : int8_t { mission_set_game, mission_set_settings, mission_set_root, mission_set_lists };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MissionSetRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MissionSetCase {
    const char* name{};
    int32_t selector{};
    int32_t value{};
    uint32_t game_word{};
    uint8_t game_send{};
    MissionSetRef game_end{};
    uint8_t settings_los{};
    uint8_t settings_mapping{};
    MissionSetRef root_settings{};
    uint32_t lists_enabled{};
    uint32_t lists_scripted{};
    uint32_t lists_win{};
    MissionSetRef match{};
    MissionSetRef owner{};
    /// Index into mission_set_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mission_set_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MissionSetCase mission_set_cases[] = {
    {"defeat", 2, 0, 2873302672u, 2u, {mission_set_lists, 0}, 17u, 34u, {mission_set_settings, 0}, 127u, 3569595041u, 1432778632u, {mission_set_game, 0}, {mission_set_root, 0}, 0, 8, 0, 0},
    {"victory", 2, 1, 2873302672u, 2u, {mission_set_lists, 0}, 17u, 34u, {mission_set_settings, 0}, 127u, 3569595041u, 1432778632u, {mission_set_game, 0}, {mission_set_root, 0}, 8, 8, 0, 0},
    {"full", 2, -2147483647, 2873302672u, 0u, {mission_set_lists, 0}, 17u, 34u, {mission_set_settings, 0}, 127u, 3569595041u, 1432778632u, {mission_set_game, 0}, {mission_set_root, 0}, 16, 8, 0, 0},
    {"mapping_off", 15, 0, 2873302672u, 128u, {mission_set_lists, 0}, 17u, 34u, {mission_set_settings, 0}, 127u, 3569595041u, 1432778632u, {mission_set_game, 0}, {mission_set_root, 0}, 24, 1, 0, 1},
    {"mapping_on", 15, -256, 2873302672u, 3u, {mission_set_lists, 0}, 17u, 34u, {mission_set_settings, 0}, 127u, 3569595041u, 1432778632u, {mission_set_game, 0}, {mission_set_root, 0}, 25, 1, 1, 1},
    {"los_off", 16, 0, 2873302672u, 255u, {mission_set_lists, 0}, 17u, 34u, {mission_set_settings, 0}, 127u, 3569595041u, 1432778632u, {mission_set_game, 0}, {mission_set_root, 0}, 26, 1, 2, 1},
    {"los_on", 16, 256, 2873302672u, 253u, {mission_set_lists, 0}, 17u, 34u, {mission_set_settings, 0}, 127u, 3569595041u, 1432778632u, {mission_set_game, 0}, {mission_set_root, 0}, 27, 1, 3, 1},
    {"player", 40, -10000, 2873302672u, 147u, {mission_set_lists, 0}, 17u, 34u, {mission_set_settings, 0}, 127u, 3569595041u, 1432778632u, {mission_set_game, 0}, {mission_set_root, 0}, 28, 5, 4, 0},
    {"player_again", 40, 21234, 2873302672u, 4u, {mission_set_lists, 0}, 17u, 34u, {mission_set_settings, 0}, 127u, 3569595041u, 1432778632u, {mission_set_game, 0}, {mission_set_root, 0}, 33, 4, 4, 0},
    {"time", 1, 99, 2873302672u, 1u, {mission_set_lists, 0}, 17u, 34u, {mission_set_settings, 0}, 127u, 3569595041u, 1432778632u, {mission_set_game, 0}, {mission_set_root, 0}, 37, 0, 4, 0},
    {"unknown", -1, 2, 2873302672u, 2u, {mission_set_lists, 0}, 17u, 34u, {mission_set_settings, 0}, 127u, 3569595041u, 1432778632u, {mission_set_game, 0}, {mission_set_root, 0}, 37, 0, 4, 0},
    {"side", 41, 9999, 2873302672u, 3u, {mission_set_lists, 0}, 17u, 34u, {mission_set_settings, 0}, 127u, 3569595041u, 1432778632u, {mission_set_game, 0}, {mission_set_root, 0}, 37, 0, 4, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MissionSetChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MissionSetChange mission_set_changes[] = {
    {mission_set_lists, 140, 0x01},
    {mission_set_lists, 141, 0x00},
    {mission_set_lists, 142, 0x00},
    {mission_set_lists, 143, 0x00},
    {mission_set_lists, 144, 0x00},
    {mission_set_lists, 145, 0x00},
    {mission_set_lists, 146, 0x00},
    {mission_set_lists, 147, 0x00},
    {mission_set_lists, 140, 0x01},
    {mission_set_lists, 141, 0x00},
    {mission_set_lists, 142, 0x00},
    {mission_set_lists, 143, 0x00},
    {mission_set_lists, 144, 0x01},
    {mission_set_lists, 145, 0x00},
    {mission_set_lists, 146, 0x00},
    {mission_set_lists, 147, 0x00},
    {mission_set_lists, 140, 0x01},
    {mission_set_lists, 141, 0x00},
    {mission_set_lists, 142, 0x00},
    {mission_set_lists, 143, 0x00},
    {mission_set_lists, 144, 0x01},
    {mission_set_lists, 145, 0x00},
    {mission_set_lists, 146, 0x00},
    {mission_set_lists, 147, 0x80},
    {mission_set_settings, 22, 0x00},
    {mission_set_settings, 22, 0x01},
    {mission_set_settings, 21, 0x00},
    {mission_set_settings, 21, 0x01},
    {mission_set_game, 9384, 0xf0},
    {mission_set_game, 9385, 0xd8},
    {mission_set_game, 9386, 0xff},
    {mission_set_game, 9387, 0xff},
    {mission_set_game, 12400, 0x97},
    {mission_set_game, 9384, 0xf2},
    {mission_set_game, 9385, 0x52},
    {mission_set_game, 9386, 0x00},
    {mission_set_game, 9387, 0x00},
};
enum MissionSetCalled : uint8_t { mission_set_calls_refill };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MissionSetCall {
    MissionSetCalled called{};
    uint8_t argument_count{};
    MissionSetRef arguments[1]{};
    MissionSetRef result{};
};
inline constexpr MissionSetCall mission_set_calls[] = {
    {mission_set_calls_refill, 0, {}, {-1, 0}},
    {mission_set_calls_refill, 0, {}, {-1, 0}},
    {mission_set_calls_refill, 0, {}, {-1, 0}},
    {mission_set_calls_refill, 0, {}, {-1, 0}},
};
// End of reference cases qjyxsgpqqr.
// clang-format on

void check_mission_writes() {
    for (const auto& c : mission_set_cases) {
        Rig rig;
        auto& game = fresh(rig);
        game.players[0].score = c.game_word;
        game.send_enable = c.game_send;
        game.mission_end = 1;
        KingdomsMatchSettings settings{};
        settings.los_on = c.settings_los;
        settings.mapping_on = c.settings_mapping;
        sim::scenario::mission_end::EndLists lists{};
        lists.enabled = c.lists_enabled;
        lists.scripted = c.lists_scripted;
        lists.win = c.lists_win;
        auto expected_game = game;
        auto expected_settings = settings;
        auto expected_lists = lists;
        for (const auto& change :
             std::span{mission_set_changes}.subspan(c.first_change, c.change_count)) {
            std::span<std::byte> bytes;
            switch (change.buffer) {
            case mission_set_game:
                bytes = std::as_writable_bytes(std::span{&expected_game, 1});
                break;
            case mission_set_settings:
                bytes = std::as_writable_bytes(std::span{&expected_settings, 1});
                break;
            case mission_set_lists:
                bytes = std::as_writable_bytes(std::span{&expected_lists, 1});
                break;
            default:
                std::abort();
            }
            bytes[change.offset] = std::byte{change.value};
        }

        rig.expected_los = expected_settings.los_on;
        rig.expected_mapping = expected_settings.mapping_on;
        KingdomsUnit units[2]{};
        rig.env.units = units;
        rig.env.unit_count = 2;
        rig.last_sight_unit = &units[1];
        script::cob_set_mission_value(game, settings, lists, c.selector, c.value, rig.hooks);
        OA_CHECK(std::memcmp(&game, &expected_game, sizeof game) == 0);
        OA_CHECK(std::memcmp(&settings, &expected_settings, sizeof settings) == 0);
        OA_CHECK(std::memcmp(&lists, &expected_lists, sizeof lists) == 0);
        OA_CHECK(rig.refresh_calls == static_cast<int>(c.call_count));
        for (const auto& call : std::span{mission_set_calls}.subspan(c.first_call, c.call_count))
            OA_CHECK(call.called == mission_set_calls_refill && call.argument_count == 0);
    }
}

void check_map_script_bodies() {
    check_mission_writes();
    check_mission_values();
    OA_CHECK(script::not_implemented_routines().empty());
    check_stored_triggers();
    check_trigger_geometry();
    check_trigger_bytes();
    check_create_and_prepare();
    check_script_io();
    check_destroyed_and_start();
    check_one_start();
    check_current_player_info();
    check_match_kinds();
    check_multiplayer_view();
    check_scattered_start();
    check_open_local();
    check_skirmish_order();
    check_skirmish_shuffle();
    check_unit_created();
    check_cue();
    check_create_command();
    check_kill_and_mission();
    check_attack_and_values();
    check_trigger_commands();
    check_type_capture_shake();
    check_attributes();
#ifndef _WIN32
    expect_child(
        child_missing_start, "Error: Could not find start position number 7 on the map!\n", false, 1
    );
    expect_child(child_missing_player_info, "not implemented: player info\n", true, 0);
    expect_child(child_short_build_list, "not implemented: build list\n", true, 0);
    expect_child(child_side_index, "not implemented: side index\n", true, 0);
    expect_child(child_local_seat, "not implemented: local seat\n", true, 0);
    expect_child(child_trigger_list, "not implemented: trigger list\n", true, 0);
    expect_child(child_unit_definition, "not implemented: unit definition\n", true, 0);
#endif
}

} // namespace

void check_map_script() {
    check_map_script_bodies();
}
