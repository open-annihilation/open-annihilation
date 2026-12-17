// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle controls, dialog lifetimes, setting labels and save previews.
#include "oa/kingdoms/ui/ingame_menus.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui;
using namespace oa::kingdoms::ui::ingame_menus;
using namespace std::string_view_literals;

// Reference cases, generated: set ysznpnsjtq, 1 case. Do not edit by hand.
enum BannerBuffer : int8_t { banner_object };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BannerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BannerCase {
    BannerRef self{};
    BannerRef result{};
    /// Index into banner_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into banner_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BannerCase banner_cases[] = {
    {{banner_object, 0}, {banner_object, 0}, 0, 3, 0, 5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BannerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BannerChange banner_changes[] = {
    {banner_object, 0, 0x90},
    {banner_object, 1, 0x14},
    {banner_object, 2, 0x5f},
};

enum BannerCalled : uint8_t {
    banner_calls_construct,
    banner_calls_open,
    banner_calls_prepare,
    banner_calls_load,
    banner_calls_close
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BannerCall {
    BannerCalled called{};
    uint8_t argument_count{};
    BannerRef arguments[2]{};
    BannerRef result{};
};

inline constexpr BannerCall banner_calls[] = {
    {banner_calls_construct, 1, {{banner_object, 0}}, {-1, 0}},
    {banner_calls_open, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {banner_calls_prepare, 2, {{-1, 73}, {-2, 0}}, {-1, 0}},
    {banner_calls_load, 2, {{banner_object, 0}, {-1, 73}}, {-1, 0}},
    {banner_calls_close, 1, {{-2, 0}}, {-1, 0}},
};

// End of reference cases ysznpnsjtq.
// Reference cases, generated: set swymxjzmhv, 3 cases. Do not edit by hand.
enum CloseF2Buffer : int8_t { close_f2_menu };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CloseF2Ref {
    int8_t buffer{};
    int64_t offset{};
};

struct CloseF2Case {
    uint8_t menu_enabled{};
    /// Index into close_f2_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_f2_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CloseF2Case close_f2_cases[] = {
    {0u, 0, 0, 0, 1},
    {1u, 0, 1, 1, 1},
    {0u, 1, 1, 2, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CloseF2Change {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CloseF2Change close_f2_changes[] = {
    {close_f2_menu, 23, 0x01},
    {close_f2_menu, 23, 0x01},
};

enum CloseF2Called : uint8_t { close_f2_calls_find };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CloseF2Call {
    CloseF2Called called{};
    uint8_t argument_count{};
    CloseF2Ref arguments[1]{};
    CloseF2Ref result{};
};

inline constexpr CloseF2Call close_f2_calls[] = {
    {close_f2_calls_find, 0, {}, {-1, 0}},
    {close_f2_calls_find, 0, {}, {close_f2_menu, 0}},
    {close_f2_calls_find, 0, {}, {close_f2_menu, 0}},
};

// End of reference cases swymxjzmhv.
// Reference cases, generated: set jgrjwgmqrp, 1 case. Do not edit by hand.
enum ControlBuffer : int8_t { control_object };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ControlRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ControlCase {
    ControlRef self{};
    uint8_t opened{};
    ControlRef result{};
    bool opened_written{};
    uint8_t opened_after{};
    /// Index into control_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into control_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ControlCase control_cases[] = {
    {{control_object, 0}, 0u, {control_object, 0}, true, 1u, 0, 3, 0, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ControlChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ControlChange control_changes[] = {
    {control_object, 0, 0x4c},
    {control_object, 1, 0x1c},
    {control_object, 2, 0x5f},
};

enum ControlCalled : uint8_t { control_calls_dialog, control_calls_bind };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ControlCall {
    ControlCalled called{};
    uint8_t argument_count{};
    ControlRef arguments[5]{};
    ControlRef result{};
};

inline constexpr ControlCall control_calls[] = {
    {control_calls_dialog, 5, {{control_object, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {control_calls_bind, 1, {{control_object, 0}}, {-1, 0}},
};

// End of reference cases jgrjwgmqrp.
// Reference cases, generated: set pzmpxqhvnp, 2 cases. Do not edit by hand.
enum DestroyF2Buffer : int8_t { destroy_f2_object };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DestroyF2Ref {
    int8_t buffer{};
    int64_t offset{};
};

struct DestroyF2Case {
    DestroyF2Ref self{};
    uint32_t object_child{};
    uint8_t opened{};
    bool opened_written{};
    uint8_t opened_after{};
    /// Index into destroy_f2_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into destroy_f2_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DestroyF2Case destroy_f2_cases[] = {
    {{destroy_f2_object, 0}, 0u, 1u, true, 0u, 0, 3, 0, 1},
    {{destroy_f2_object, 0}, 19u, 1u, true, 0u, 3, 3, 1, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DestroyF2Change {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DestroyF2Change destroy_f2_changes[] = {
    {destroy_f2_object, 0, 0x74},
    {destroy_f2_object, 1, 0x18},
    {destroy_f2_object, 2, 0x5f},
    {destroy_f2_object, 0, 0x74},
    {destroy_f2_object, 1, 0x18},
    {destroy_f2_object, 2, 0x5f},
};

enum DestroyF2Called : uint8_t {
    destroy_f2_calls_finish,
    destroy_f2_calls_release,
    destroy_f2_calls_close
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DestroyF2Call {
    DestroyF2Called called{};
    uint8_t argument_count{};
    DestroyF2Ref arguments[1]{};
    DestroyF2Ref result{};
};

inline constexpr DestroyF2Call destroy_f2_calls[] = {
    {destroy_f2_calls_close, 1, {{destroy_f2_object, 0}}, {-1, 0}},
    {destroy_f2_calls_finish, 1, {{-1, 19}}, {-1, 0}},
    {destroy_f2_calls_release, 1, {{-1, 19}}, {-1, 0}},
    {destroy_f2_calls_close, 1, {{destroy_f2_object, 0}}, {-1, 0}},
};

// End of reference cases pzmpxqhvnp.
// Reference cases, generated: set knjwjtnrwh, 2 cases. Do not edit by hand.
enum DiplomacyBuffer : int8_t { diplomacy_object };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DiplomacyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DiplomacyCase {
    DiplomacyRef self{};
    DiplomacyRef result{};
    /// Index into diplomacy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into diplomacy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DiplomacyCase diplomacy_cases[] = {
    {{diplomacy_object, 0}, {diplomacy_object, 0}, 0, 4, 0, 4},
    {{diplomacy_object, 0}, {diplomacy_object, 0}, 4, 3, 4, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DiplomacyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DiplomacyChange diplomacy_changes[] = {
    {diplomacy_object, 0, 0xa8},
    {diplomacy_object, 1, 0x1b},
    {diplomacy_object, 2, 0x5f},
    {diplomacy_object, 176, 0x5e},
    {diplomacy_object, 0, 0xa8},
    {diplomacy_object, 1, 0x1b},
    {diplomacy_object, 2, 0x5f},
};

enum DiplomacyCalled : uint8_t {
    diplomacy_calls_dialog,
    diplomacy_calls_take,
    diplomacy_calls_query,
    diplomacy_calls_bind
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DiplomacyCall {
    DiplomacyCalled called{};
    uint8_t argument_count{};
    DiplomacyRef arguments[5]{};
    DiplomacyRef result{};
};

inline constexpr DiplomacyCall diplomacy_calls[] = {
    {diplomacy_calls_dialog,
     5,
     {{diplomacy_object, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {diplomacy_calls_take, 1, {{-1, 8}}, {-1, 94}},
    {diplomacy_calls_query, 5, {{-1, 94}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 94}},
    {diplomacy_calls_bind, 1, {{diplomacy_object, 0}}, {-1, 0}},
    {diplomacy_calls_dialog,
     5,
     {{diplomacy_object, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {-1, 0}},
    {diplomacy_calls_take, 1, {{-1, 8}}, {-1, 0}},
    {diplomacy_calls_bind, 1, {{diplomacy_object, 0}}, {-1, 0}},
};

// End of reference cases knjwjtnrwh.
// Reference cases, generated: set pjmrwjypty, 3 cases. Do not edit by hand.
enum FindF2Buffer : int8_t { find_f2_menu };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FindF2Ref {
    int8_t buffer{};
    int64_t offset{};
};

struct FindF2Case {
    FindF2Ref result{};
    /// Index into find_f2_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FindF2Case find_f2_cases[] = {
    {{find_f2_menu, 0}, 0, 6},
    {{-1, 0}, 6, 6},
    {{-1, 0}, 12, 6},
};

enum FindF2Called : uint8_t {
    find_f2_calls_lock,
    find_f2_calls_enter,
    find_f2_calls_find,
    find_f2_calls_cast,
    find_f2_calls_leave
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FindF2Call {
    FindF2Called called{};
    uint8_t argument_count{};
    FindF2Ref arguments[5]{};
    FindF2Ref result{};
};

inline constexpr FindF2Call find_f2_calls[] = {
    {find_f2_calls_lock, 0, {}, {-1, 5}},
    {find_f2_calls_enter, 1, {{-1, 5}}, {-1, 0}},
    {find_f2_calls_find, 2, {{-3, 0}, {-3, 0}}, {find_f2_menu, 0}},
    {find_f2_calls_cast,
     5,
     {{find_f2_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {find_f2_menu, 0}},
    {find_f2_calls_lock, 0, {}, {-1, 5}},
    {find_f2_calls_leave, 1, {{-1, 5}}, {-1, 0}},
    {find_f2_calls_lock, 0, {}, {-1, 5}},
    {find_f2_calls_enter, 1, {{-1, 5}}, {-1, 0}},
    {find_f2_calls_find, 2, {{-3, 0}, {-3, 0}}, {find_f2_menu, 0}},
    {find_f2_calls_cast, 5, {{find_f2_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {find_f2_calls_lock, 0, {}, {-1, 5}},
    {find_f2_calls_leave, 1, {{-1, 5}}, {-1, 0}},
    {find_f2_calls_lock, 0, {}, {-1, 5}},
    {find_f2_calls_enter, 1, {{-1, 5}}, {-1, 0}},
    {find_f2_calls_find, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {find_f2_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {find_f2_calls_lock, 0, {}, {-1, 5}},
    {find_f2_calls_leave, 1, {{-1, 5}}, {-1, 0}},
};

// End of reference cases pjmrwjypty.
// Reference cases, generated: set wvvpngrsyv, 10 cases. Do not edit by hand.
enum GameInfoBuffer : int8_t {
    game_info_dialog,
    game_info_game,
    game_info_mission,
    game_info_root,
    game_info_options,
    game_info_control,
    game_info_other
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GameInfoRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GameInfoCase {
    const char* name{};
    uint32_t eax{};
    uint32_t dialog_query{};
    uint32_t dialog_page{};
    uint8_t dialog_clear{};
    GameInfoRef game_mission{};
    uint32_t game_phase{};
    uint16_t game_pause{};
    uint32_t mission_kind{};
    uint32_t mission_brief{};
    GameInfoRef root_options{};
    uint8_t options_disabled{};
    uint32_t control_state{};
    uint32_t control_count{};
    uint32_t other_state{};
    uint32_t other_count{};
    GameInfoRef game_ref{};
    GameInfoRef root_ref{};
    uint8_t opened{};
    GameInfoRef result{};
    bool opened_written{};
    uint8_t opened_after{};
    /// Index into game_info_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into game_info_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GameInfoCase game_info_cases[] = {
    {"mission",
     0u,
     17u,
     45u,
     2u,
     {game_info_mission, 0},
     1u,
     17698u,
     1u,
     1u,
     {game_info_options, 0},
     1u,
     2u,
     3u,
     2u,
     3u,
     {game_info_game, 0},
     {game_info_root, 0},
     0u,
     {game_info_dialog, 0},
     true,
     1u,
     0,
     5,
     0,
     8},
    {"skirmish",
     0u,
     17u,
     45u,
     2u,
     {game_info_mission, 0},
     2u,
     17698u,
     2u,
     1u,
     {game_info_options, 0},
     0u,
     2u,
     3u,
     2u,
     3u,
     {game_info_game, 0},
     {game_info_root, 0},
     0u,
     {game_info_dialog, 0},
     true,
     1u,
     5,
     6,
     8,
     9},
    {"multiplayer",
     0u,
     17u,
     45u,
     2u,
     {game_info_mission, 0},
     3u,
     17698u,
     3u,
     2u,
     {game_info_options, 0},
     0u,
     2u,
     3u,
     2u,
     3u,
     {game_info_game, 0},
     {game_info_root, 0},
     0u,
     {game_info_dialog, 0},
     true,
     1u,
     11,
     4,
     17,
     9},
    {"disabled",
     0u,
     17u,
     45u,
     2u,
     {game_info_mission, 0},
     3u,
     17698u,
     3u,
     3u,
     {game_info_options, 0},
     1u,
     2u,
     3u,
     2u,
     3u,
     {game_info_game, 0},
     {game_info_root, 0},
     0u,
     {game_info_dialog, 0},
     true,
     1u,
     15,
     5,
     26,
     10},
    {"empty",
     0u,
     17u,
     45u,
     2u,
     {game_info_mission, 0},
     3u,
     17698u,
     1u,
     0u,
     {game_info_options, 0},
     0u,
     2u,
     3u,
     2u,
     3u,
     {game_info_game, 0},
     {game_info_root, 0},
     0u,
     {game_info_dialog, 0},
     true,
     1u,
     20,
     5,
     36,
     10},
    {"no page",
     0u,
     17u,
     45u,
     2u,
     {game_info_mission, 0},
     3u,
     17698u,
     1u,
     1u,
     {game_info_options, 0},
     0u,
     2u,
     3u,
     2u,
     3u,
     {game_info_game, 0},
     {game_info_root, 0},
     0u,
     {game_info_dialog, 0},
     true,
     1u,
     25,
     4,
     46,
     8},
    {"no query",
     0u,
     17u,
     45u,
     2u,
     {game_info_mission, 0},
     3u,
     17698u,
     3u,
     1u,
     {game_info_options, 0},
     0u,
     2u,
     3u,
     2u,
     3u,
     {game_info_game, 0},
     {game_info_root, 0},
     0u,
     {game_info_dialog, 0},
     true,
     1u,
     29,
     4,
     54,
     8},
    {"already open",
     0u,
     17u,
     45u,
     2u,
     {game_info_mission, 0},
     3u,
     17698u,
     3u,
     1u,
     {game_info_options, 0},
     1u,
     2u,
     3u,
     2u,
     3u,
     {game_info_game, 0},
     {game_info_root, 0},
     5u,
     {-1, 5},
     false,
     0,
     33,
     0,
     62,
     0},
    {"no storage",
     0u,
     17u,
     45u,
     2u,
     {game_info_mission, 0},
     2u,
     17698u,
     1u,
     1u,
     {game_info_options, 0},
     0u,
     2u,
     3u,
     2u,
     3u,
     {game_info_game, 0},
     {game_info_root, 0},
     0u,
     {-1, 0},
     false,
     0,
     33,
     0,
     62,
     1},
    {"no settings",
     0u,
     17u,
     45u,
     2u,
     {game_info_mission, 0},
     4u,
     17698u,
     4u,
     1u,
     {game_info_options, 0},
     0u,
     2u,
     3u,
     2u,
     3u,
     {game_info_game, 0},
     {game_info_root, 0},
     0u,
     {game_info_dialog, 0},
     true,
     1u,
     33,
     6,
     63,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GameInfoChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr GameInfoChange game_info_changes[] = {
    {game_info_dialog, 161, 0x00},  {game_info_dialog, 165, 0x7b}, {game_info_dialog, 169, 0x01},
    {game_info_game, 106314, 0x23}, {game_info_control, 60, 0x01}, {game_info_dialog, 161, 0x00},
    {game_info_dialog, 165, 0x7b},  {game_info_dialog, 169, 0x01}, {game_info_game, 106314, 0x23},
    {game_info_control, 60, 0x01},  {game_info_other, 60, 0x00},   {game_info_dialog, 161, 0x65},
    {game_info_dialog, 165, 0x7b},  {game_info_dialog, 169, 0x00}, {game_info_control, 60, 0x01},
    {game_info_dialog, 161, 0x65},  {game_info_dialog, 165, 0x7b}, {game_info_dialog, 169, 0x00},
    {game_info_control, 60, 0x01},  {game_info_other, 60, 0x00},   {game_info_dialog, 161, 0x65},
    {game_info_dialog, 165, 0x7b},  {game_info_dialog, 169, 0x00}, {game_info_control, 60, 0x01},
    {game_info_other, 60, 0x00},    {game_info_dialog, 161, 0x65}, {game_info_dialog, 165, 0x00},
    {game_info_dialog, 169, 0x00},  {game_info_control, 60, 0x01}, {game_info_dialog, 161, 0x00},
    {game_info_dialog, 165, 0x7b},  {game_info_dialog, 169, 0x00}, {game_info_control, 60, 0x01},
    {game_info_dialog, 161, 0x00},  {game_info_dialog, 165, 0x00}, {game_info_dialog, 169, 0x01},
    {game_info_game, 106314, 0x23}, {game_info_control, 60, 0x01}, {game_info_other, 60, 0x00},
};

enum GameInfoCalled : uint8_t {
    game_info_calls_allocate,
    game_info_calls_construct,
    game_info_calls_query,
    game_info_calls_center,
    game_info_calls_prepare,
    game_info_calls_briefing,
    game_info_calls_settings,
    game_info_calls_find
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GameInfoCall {
    GameInfoCalled called{};
    uint8_t argument_count{};
    GameInfoRef arguments[5]{};
    GameInfoRef result{};
};

inline constexpr GameInfoCall game_info_calls[] = {
    {game_info_calls_allocate, 1, {{-1, 170}}, {game_info_dialog, 0}},
    {game_info_calls_construct,
     5,
     {{game_info_dialog, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {game_info_dialog, 0}},
    {game_info_calls_center, 2, {{game_info_dialog, 0}, {-1, 0}}, {-1, 0}},
    {game_info_calls_prepare, 1, {{game_info_mission, 0}}, {-1, 0}},
    {game_info_calls_allocate, 1, {{-1, 153}}, {-1, 123}},
    {game_info_calls_briefing, 2, {{-1, 123}, {game_info_dialog, 0}}, {-1, 123}},
    {game_info_calls_find, 3, {{game_info_dialog, 0}, {-3, 0}, {-3, 0}}, {game_info_control, 0}},
    {game_info_calls_center, 2, {{game_info_dialog, 0}, {-1, 0}}, {-1, 0}},
    {game_info_calls_allocate, 1, {{-1, 170}}, {game_info_dialog, 0}},
    {game_info_calls_construct,
     5,
     {{game_info_dialog, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {game_info_dialog, 0}},
    {game_info_calls_center, 2, {{game_info_dialog, 0}, {-1, 0}}, {-1, 0}},
    {game_info_calls_prepare, 1, {{game_info_mission, 0}}, {-1, 0}},
    {game_info_calls_allocate, 1, {{-1, 297}}, {-1, 123}},
    {game_info_calls_settings, 2, {{-1, 123}, {game_info_dialog, 0}}, {-1, 123}},
    {game_info_calls_find, 3, {{game_info_dialog, 0}, {-3, 0}, {-3, 0}}, {game_info_control, 0}},
    {game_info_calls_find, 3, {{game_info_dialog, 0}, {-3, 0}, {-3, 0}}, {game_info_other, 0}},
    {game_info_calls_center, 2, {{game_info_dialog, 0}, {-1, 0}}, {-1, 0}},
    {game_info_calls_allocate, 1, {{-1, 170}}, {game_info_dialog, 0}},
    {game_info_calls_construct,
     5,
     {{game_info_dialog, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {game_info_dialog, 0}},
    {game_info_calls_allocate, 1, {{-1, 8}}, {-1, 101}},
    {game_info_calls_query, 5, {{-1, 101}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 101}},
    {game_info_calls_prepare, 1, {{game_info_mission, 0}}, {-1, 0}},
    {game_info_calls_allocate, 1, {{-1, 153}}, {-1, 123}},
    {game_info_calls_briefing, 2, {{-1, 123}, {game_info_dialog, 0}}, {-1, 123}},
    {game_info_calls_find, 3, {{game_info_dialog, 0}, {-3, 0}, {-3, 0}}, {game_info_control, 0}},
    {game_info_calls_center, 2, {{game_info_dialog, 0}, {-1, 0}}, {-1, 0}},
    {game_info_calls_allocate, 1, {{-1, 170}}, {game_info_dialog, 0}},
    {game_info_calls_construct,
     5,
     {{game_info_dialog, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {game_info_dialog, 0}},
    {game_info_calls_allocate, 1, {{-1, 8}}, {-1, 101}},
    {game_info_calls_query, 5, {{-1, 101}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 101}},
    {game_info_calls_prepare, 1, {{game_info_mission, 0}}, {-1, 0}},
    {game_info_calls_allocate, 1, {{-1, 297}}, {-1, 123}},
    {game_info_calls_settings, 2, {{-1, 123}, {game_info_dialog, 0}}, {-1, 123}},
    {game_info_calls_find, 3, {{game_info_dialog, 0}, {-3, 0}, {-3, 0}}, {game_info_control, 0}},
    {game_info_calls_find, 3, {{game_info_dialog, 0}, {-3, 0}, {-3, 0}}, {game_info_other, 0}},
    {game_info_calls_center, 2, {{game_info_dialog, 0}, {-1, 0}}, {-1, 0}},
    {game_info_calls_allocate, 1, {{-1, 170}}, {game_info_dialog, 0}},
    {game_info_calls_construct,
     5,
     {{game_info_dialog, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {game_info_dialog, 0}},
    {game_info_calls_allocate, 1, {{-1, 8}}, {-1, 101}},
    {game_info_calls_query, 5, {{-1, 101}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 101}},
    {game_info_calls_prepare, 1, {{game_info_mission, 0}}, {-1, 0}},
    {game_info_calls_allocate, 1, {{-1, 297}}, {-1, 123}},
    {game_info_calls_settings, 2, {{-1, 123}, {game_info_dialog, 0}}, {-1, 123}},
    {game_info_calls_find, 3, {{game_info_dialog, 0}, {-3, 0}, {-3, 0}}, {game_info_control, 0}},
    {game_info_calls_find, 3, {{game_info_dialog, 0}, {-3, 0}, {-3, 0}}, {game_info_other, 0}},
    {game_info_calls_center, 2, {{game_info_dialog, 0}, {-1, 0}}, {-1, 0}},
    {game_info_calls_allocate, 1, {{-1, 170}}, {game_info_dialog, 0}},
    {game_info_calls_construct,
     5,
     {{game_info_dialog, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {game_info_dialog, 0}},
    {game_info_calls_allocate, 1, {{-1, 8}}, {-1, 101}},
    {game_info_calls_query, 5, {{-1, 101}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 101}},
    {game_info_calls_prepare, 1, {{game_info_mission, 0}}, {-1, 0}},
    {game_info_calls_allocate, 1, {{-1, 153}}, {-1, 0}},
    {game_info_calls_find, 3, {{game_info_dialog, 0}, {-3, 0}, {-3, 0}}, {game_info_control, 0}},
    {game_info_calls_center, 2, {{game_info_dialog, 0}, {-1, 0}}, {-1, 0}},
    {game_info_calls_allocate, 1, {{-1, 170}}, {game_info_dialog, 0}},
    {game_info_calls_construct,
     5,
     {{game_info_dialog, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {game_info_dialog, 0}},
    {game_info_calls_allocate, 1, {{-1, 8}}, {-1, 0}},
    {game_info_calls_prepare, 1, {{game_info_mission, 0}}, {-1, 0}},
    {game_info_calls_allocate, 1, {{-1, 153}}, {-1, 123}},
    {game_info_calls_briefing, 2, {{-1, 123}, {game_info_dialog, 0}}, {-1, 123}},
    {game_info_calls_find, 3, {{game_info_dialog, 0}, {-3, 0}, {-3, 0}}, {game_info_control, 0}},
    {game_info_calls_center, 2, {{game_info_dialog, 0}, {-1, 0}}, {-1, 0}},
    {game_info_calls_allocate, 1, {{-1, 170}}, {-1, 0}},
    {game_info_calls_allocate, 1, {{-1, 170}}, {game_info_dialog, 0}},
    {game_info_calls_construct,
     5,
     {{game_info_dialog, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {game_info_dialog, 0}},
    {game_info_calls_center, 2, {{game_info_dialog, 0}, {-1, 0}}, {-1, 0}},
    {game_info_calls_prepare, 1, {{game_info_mission, 0}}, {-1, 0}},
    {game_info_calls_allocate, 1, {{-1, 297}}, {-1, 0}},
    {game_info_calls_find, 3, {{game_info_dialog, 0}, {-3, 0}, {-3, 0}}, {game_info_control, 0}},
    {game_info_calls_find, 3, {{game_info_dialog, 0}, {-3, 0}, {-3, 0}}, {game_info_other, 0}},
    {game_info_calls_center, 2, {{game_info_dialog, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases wvvpngrsyv.
// Reference cases, generated: set ghrrpsyhzx, 3 cases. Do not edit by hand.
enum HideF2Buffer : int8_t { hide_f2_menu };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HideF2Ref {
    int8_t buffer{};
    int64_t offset{};
};

struct HideF2Case {
    uint8_t menu_enabled{};
    /// Index into hide_f2_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HideF2Case hide_f2_cases[] = {
    {0u, 0, 1},
    {1u, 1, 2},
    {0u, 3, 2},
};

enum HideF2Called : uint8_t { hide_f2_calls_find, hide_f2_calls_hide };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HideF2Call {
    HideF2Called called{};
    uint8_t argument_count{};
    HideF2Ref arguments[1]{};
    HideF2Ref result{};
};

inline constexpr HideF2Call hide_f2_calls[] = {
    {hide_f2_calls_find, 0, {}, {-1, 0}},
    {hide_f2_calls_find, 0, {}, {hide_f2_menu, 0}},
    {hide_f2_calls_hide, 1, {{hide_f2_menu, 0}}, {-1, 0}},
    {hide_f2_calls_find, 0, {}, {hide_f2_menu, 0}},
    {hide_f2_calls_hide, 1, {{hide_f2_menu, 0}}, {-1, 0}},
};

// End of reference cases ghrrpsyhzx.
// Reference cases, generated: set rzjrwnjhns, 1 case. Do not edit by hand.
enum LeadersBuffer : int8_t { leaders_object };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LeadersRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LeadersCase {
    LeadersRef self{};
    uint32_t object_count{};
    LeadersRef result{};
    /// Index into leaders_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into leaders_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LeadersCase leaders_cases[] = {
    {{leaders_object, 0}, 4294967295u, {leaders_object, 0}, 0, 4, 0, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LeadersChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LeadersChange leaders_changes[] = {
    {leaders_object, 44, 0x00},
    {leaders_object, 45, 0x00},
    {leaders_object, 46, 0x00},
    {leaders_object, 47, 0x00},
};

enum LeadersCalled : uint8_t { leaders_calls_open };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LeadersCall {
    LeadersCalled called{};
    uint8_t argument_count{};
    LeadersRef arguments[2]{};
    LeadersRef result{};
};

inline constexpr LeadersCall leaders_calls[] = {
    {leaders_calls_open, 2, {{leaders_object, 0}, {-3, 0}}, {-1, 0}},
};

// End of reference cases rzjrwnjhns.
// Reference cases, generated: set hsysqtthsg, 3 cases. Do not edit by hand.
enum LeaveBuffer : int8_t { leave_object, leave_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LeaveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LeaveCase {
    LeaveRef self{};
    uint32_t game_mission{};
    LeaveRef game_ref{};
    LeaveRef result{};
    /// Index into leave_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into leave_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LeaveCase leave_cases[] = {
    {{leave_object, 0}, 37u, {leave_game, 0}, {leave_object, 0}, 0, 4, 0, 5},
    {{leave_object, 0}, 37u, {leave_game, 0}, {leave_object, 0}, 4, 4, 5, 5},
    {{leave_object, 0}, 37u, {leave_game, 0}, {leave_object, 0}, 8, 3, 10, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LeaveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LeaveChange leave_changes[] = {
    {leave_object, 0, 0xf0},
    {leave_object, 1, 0x1c},
    {leave_object, 2, 0x5f},
    {leave_object, 161, 0x5e},
    {leave_object, 0, 0xf0},
    {leave_object, 1, 0x1c},
    {leave_object, 2, 0x5f},
    {leave_object, 161, 0x5e},
    {leave_object, 0, 0xf0},
    {leave_object, 1, 0x1c},
    {leave_object, 2, 0x5f},
};

enum LeaveCalled : uint8_t {
    leave_calls_construct,
    leave_calls_load,
    leave_calls_mode,
    leave_calls_take,
    leave_calls_query
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LeaveCall {
    LeaveCalled called{};
    uint8_t argument_count{};
    LeaveRef arguments[5]{};
    LeaveRef result{};
};

inline constexpr LeaveCall leave_calls[] = {
    {leave_calls_construct, 4, {{leave_object, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {leave_calls_mode, 1, {{-1, 37}}, {-1, 3}},
    {leave_calls_load, 2, {{leave_object, 0}, {-3, 0}}, {-1, 0}},
    {leave_calls_take, 1, {{-1, 8}}, {-1, 94}},
    {leave_calls_query, 5, {{-1, 94}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 94}},
    {leave_calls_construct, 4, {{leave_object, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {leave_calls_mode, 1, {{-1, 37}}, {-1, 2}},
    {leave_calls_load, 2, {{leave_object, 0}, {-3, 0}}, {-1, 0}},
    {leave_calls_take, 1, {{-1, 8}}, {-1, 94}},
    {leave_calls_query, 5, {{-1, 94}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 94}},
    {leave_calls_construct, 4, {{leave_object, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {leave_calls_mode, 1, {{-1, 37}}, {-1, 3}},
    {leave_calls_load, 2, {{leave_object, 0}, {-3, 0}}, {-1, 0}},
    {leave_calls_take, 1, {{-1, 8}}, {-1, 0}},
};

// End of reference cases hsysqtthsg.
// Reference cases, generated: set nkpywwzkqt, 11 cases. Do not edit by hand.
enum OpenF2Buffer : int8_t {
    open_f2_dialog,
    open_f2_game,
    open_f2_player,
    open_f2_mission,
    open_f2_control
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenF2Ref {
    int8_t buffer{};
    int64_t offset{};
};

struct OpenF2Case {
    const char* name{};
    uint32_t eax{};
    uint32_t dialog_query{};
    OpenF2Ref game_mission{};
    uint8_t game_seat{};
    uint32_t game_occupied{};
    OpenF2Ref game_player{};
    uint8_t player_host{};
    uint32_t mission_kind{};
    uint32_t control_state{};
    uint32_t control_count{};
    OpenF2Ref game_ref{};
    uint8_t opened{};
    uint32_t blocked{};
    OpenF2Ref result{};
    bool opened_written{};
    uint8_t opened_after{};
    /// Index into open_f2_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_f2_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OpenF2Case open_f2_cases[] = {
    {"single",
     0u,
     123u,
     {open_f2_mission, 0},
     2u,
     0u,
     {open_f2_player, 0},
     0u,
     1u,
     2u,
     3u,
     {open_f2_game, 0},
     0u,
     0u,
     {open_f2_dialog, 0},
     true,
     1u,
     0,
     1,
     0,
     6},
    {"skirmish",
     0u,
     123u,
     {open_f2_mission, 0},
     2u,
     0u,
     {open_f2_player, 0},
     0u,
     2u,
     2u,
     3u,
     {open_f2_game, 0},
     0u,
     0u,
     {open_f2_dialog, 0},
     true,
     1u,
     1,
     1,
     6,
     5},
    {"host",
     0u,
     123u,
     {open_f2_mission, 0},
     2u,
     1u,
     {open_f2_player, 0},
     1u,
     3u,
     2u,
     3u,
     {open_f2_game, 0},
     0u,
     0u,
     {open_f2_dialog, 0},
     true,
     1u,
     2,
     1,
     11,
     6},
    {"restricted",
     0u,
     123u,
     {open_f2_mission, 0},
     2u,
     1u,
     {open_f2_player, 0},
     2u,
     3u,
     2u,
     3u,
     {open_f2_game, 0},
     0u,
     256u,
     {open_f2_dialog, 0},
     true,
     1u,
     3,
     2,
     17,
     7},
    {"guest",
     0u,
     123u,
     {open_f2_mission, 0},
     2u,
     1u,
     {open_f2_player, 0},
     0u,
     3u,
     2u,
     3u,
     {open_f2_game, 0},
     0u,
     0u,
     {open_f2_dialog, 0},
     true,
     1u,
     5,
     2,
     24,
     7},
    {"empty seat",
     0u,
     123u,
     {open_f2_mission, 0},
     2u,
     0u,
     {open_f2_player, 0},
     1u,
     3u,
     2u,
     3u,
     {open_f2_game, 0},
     0u,
     0u,
     {open_f2_dialog, 0},
     true,
     1u,
     7,
     2,
     31,
     7},
    {"missing button",
     0u,
     123u,
     {open_f2_mission, 0},
     2u,
     0u,
     {open_f2_player, 0},
     1u,
     3u,
     2u,
     3u,
     {open_f2_game, 0},
     0u,
     0u,
     {open_f2_dialog, 0},
     true,
     1u,
     9,
     1,
     38,
     7},
    {"invalid mode",
     0u,
     123u,
     {open_f2_mission, 0},
     2u,
     0u,
     {open_f2_player, 0},
     0u,
     4u,
     2u,
     3u,
     {open_f2_game, 0},
     0u,
     0u,
     {open_f2_dialog, 0},
     true,
     1u,
     10,
     1,
     45,
     5},
    {"already open",
     0u,
     123u,
     {open_f2_mission, 0},
     2u,
     1u,
     {open_f2_player, 0},
     1u,
     3u,
     2u,
     3u,
     {open_f2_game, 0},
     7u,
     0u,
     {-1, 7},
     false,
     0,
     11,
     0,
     50,
     0},
    {"no storage",
     0u,
     123u,
     {open_f2_mission, 0},
     2u,
     0u,
     {open_f2_player, 0},
     0u,
     2u,
     2u,
     3u,
     {open_f2_game, 0},
     0u,
     0u,
     {-1, 0},
     false,
     0,
     11,
     0,
     50,
     1},
    {"no states",
     0u,
     123u,
     {open_f2_mission, 0},
     2u,
     1u,
     {open_f2_player, 0},
     0u,
     3u,
     2u,
     0u,
     {open_f2_game, 0},
     0u,
     0u,
     {open_f2_dialog, 0},
     true,
     1u,
     11,
     1,
     51,
     7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpenF2Change {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr OpenF2Change open_f2_changes[] = {
    {open_f2_dialog, 161, 0x65},
    {open_f2_dialog, 161, 0x00},
    {open_f2_dialog, 161, 0x65},
    {open_f2_dialog, 161, 0x65},
    {open_f2_control, 60, 0x00},
    {open_f2_dialog, 161, 0x65},
    {open_f2_control, 60, 0x00},
    {open_f2_dialog, 161, 0x65},
    {open_f2_control, 60, 0x00},
    {open_f2_dialog, 161, 0x65},
    {open_f2_dialog, 161, 0x65},
    {open_f2_dialog, 161, 0x65},
};

enum OpenF2Called : uint8_t {
    open_f2_calls_allocate,
    open_f2_calls_construct,
    open_f2_calls_load,
    open_f2_calls_find,
    open_f2_calls_clear,
    open_f2_calls_query
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenF2Call {
    OpenF2Called called{};
    uint8_t argument_count{};
    OpenF2Ref arguments[5]{};
    OpenF2Ref result{};
};

inline constexpr OpenF2Call open_f2_calls[] = {
    {open_f2_calls_allocate, 1, {{-1, 165}}, {open_f2_dialog, 0}},
    {open_f2_calls_construct,
     4,
     {{open_f2_dialog, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {open_f2_dialog, 0}},
    {open_f2_calls_load, 2, {{open_f2_dialog, 0}, {-3, 0}}, {open_f2_dialog, 0}},
    {open_f2_calls_clear, 0, {}, {-1, 0}},
    {open_f2_calls_allocate, 1, {{-1, 8}}, {-1, 101}},
    {open_f2_calls_query, 5, {{-1, 101}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 101}},
    {open_f2_calls_allocate, 1, {{-1, 165}}, {open_f2_dialog, 0}},
    {open_f2_calls_construct,
     4,
     {{open_f2_dialog, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {open_f2_dialog, 0}},
    {open_f2_calls_load, 2, {{open_f2_dialog, 0}, {-3, 0}}, {open_f2_dialog, 0}},
    {open_f2_calls_clear, 0, {}, {-1, 0}},
    {open_f2_calls_allocate, 1, {{-1, 8}}, {-1, 0}},
    {open_f2_calls_allocate, 1, {{-1, 165}}, {open_f2_dialog, 0}},
    {open_f2_calls_construct,
     4,
     {{open_f2_dialog, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {open_f2_dialog, 0}},
    {open_f2_calls_load, 2, {{open_f2_dialog, 0}, {-3, 0}}, {open_f2_dialog, 0}},
    {open_f2_calls_clear, 0, {}, {-1, 0}},
    {open_f2_calls_allocate, 1, {{-1, 8}}, {-1, 101}},
    {open_f2_calls_query, 5, {{-1, 101}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 101}},
    {open_f2_calls_allocate, 1, {{-1, 165}}, {open_f2_dialog, 0}},
    {open_f2_calls_construct,
     4,
     {{open_f2_dialog, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {open_f2_dialog, 0}},
    {open_f2_calls_load, 2, {{open_f2_dialog, 0}, {-3, 0}}, {open_f2_dialog, 0}},
    {open_f2_calls_find, 3, {{open_f2_dialog, 0}, {-3, 0}, {-3, 0}}, {open_f2_control, 0}},
    {open_f2_calls_clear, 0, {}, {-1, 0}},
    {open_f2_calls_allocate, 1, {{-1, 8}}, {-1, 101}},
    {open_f2_calls_query, 5, {{-1, 101}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 101}},
    {open_f2_calls_allocate, 1, {{-1, 165}}, {open_f2_dialog, 0}},
    {open_f2_calls_construct,
     4,
     {{open_f2_dialog, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {open_f2_dialog, 0}},
    {open_f2_calls_load, 2, {{open_f2_dialog, 0}, {-3, 0}}, {open_f2_dialog, 0}},
    {open_f2_calls_find, 3, {{open_f2_dialog, 0}, {-3, 0}, {-3, 0}}, {open_f2_control, 0}},
    {open_f2_calls_clear, 0, {}, {-1, 0}},
    {open_f2_calls_allocate, 1, {{-1, 8}}, {-1, 101}},
    {open_f2_calls_query, 5, {{-1, 101}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 101}},
    {open_f2_calls_allocate, 1, {{-1, 165}}, {open_f2_dialog, 0}},
    {open_f2_calls_construct,
     4,
     {{open_f2_dialog, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {open_f2_dialog, 0}},
    {open_f2_calls_load, 2, {{open_f2_dialog, 0}, {-3, 0}}, {open_f2_dialog, 0}},
    {open_f2_calls_find, 3, {{open_f2_dialog, 0}, {-3, 0}, {-3, 0}}, {open_f2_control, 0}},
    {open_f2_calls_clear, 0, {}, {-1, 0}},
    {open_f2_calls_allocate, 1, {{-1, 8}}, {-1, 101}},
    {open_f2_calls_query, 5, {{-1, 101}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 101}},
    {open_f2_calls_allocate, 1, {{-1, 165}}, {open_f2_dialog, 0}},
    {open_f2_calls_construct,
     4,
     {{open_f2_dialog, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {open_f2_dialog, 0}},
    {open_f2_calls_load, 2, {{open_f2_dialog, 0}, {-3, 0}}, {open_f2_dialog, 0}},
    {open_f2_calls_find, 3, {{open_f2_dialog, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {open_f2_calls_clear, 0, {}, {-1, 0}},
    {open_f2_calls_allocate, 1, {{-1, 8}}, {-1, 101}},
    {open_f2_calls_query, 5, {{-1, 101}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 101}},
    {open_f2_calls_allocate, 1, {{-1, 165}}, {open_f2_dialog, 0}},
    {open_f2_calls_construct,
     4,
     {{open_f2_dialog, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {open_f2_dialog, 0}},
    {open_f2_calls_clear, 0, {}, {-1, 0}},
    {open_f2_calls_allocate, 1, {{-1, 8}}, {-1, 101}},
    {open_f2_calls_query, 5, {{-1, 101}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 101}},
    {open_f2_calls_allocate, 1, {{-1, 165}}, {-1, 0}},
    {open_f2_calls_allocate, 1, {{-1, 165}}, {open_f2_dialog, 0}},
    {open_f2_calls_construct,
     4,
     {{open_f2_dialog, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {open_f2_dialog, 0}},
    {open_f2_calls_load, 2, {{open_f2_dialog, 0}, {-3, 0}}, {open_f2_dialog, 0}},
    {open_f2_calls_find, 3, {{open_f2_dialog, 0}, {-3, 0}, {-3, 0}}, {open_f2_control, 0}},
    {open_f2_calls_clear, 0, {}, {-1, 0}},
    {open_f2_calls_allocate, 1, {{-1, 8}}, {-1, 101}},
    {open_f2_calls_query, 5, {{-1, 101}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 101}},
};

// End of reference cases nkpywwzkqt.
// Reference cases, generated: set rnzghrxyxq, 11 cases. Do not edit by hand.
enum PauseClickBuffer : int8_t {
    pause_click_dialog,
    pause_click_click,
    pause_click_button,
    pause_click_caption
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PauseClickRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PauseClickCase {
    const char* name{};
    PauseClickRef target{};
    PauseClickRef event{};
    PauseClickRef click_source{};
    PauseClickRef button_caption{};
    /// Index into pause_click_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pause_click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PauseClickCase pause_click_cases[] = {
    {"Control",
     {pause_click_dialog, 0},
     {pause_click_click, 0},
     {pause_click_button, 0},
     {pause_click_caption, 0},
     0,
     0,
     0,
     2},
    {"Diplomacy",
     {pause_click_dialog, 0},
     {pause_click_click, 0},
     {pause_click_button, 0},
     {pause_click_caption, 0},
     0,
     0,
     2,
     2},
    {"LoadGame",
     {pause_click_dialog, 0},
     {pause_click_click, 0},
     {pause_click_button, 0},
     {pause_click_caption, 0},
     0,
     0,
     4,
     1},
    {"SaveGame",
     {pause_click_dialog, 0},
     {pause_click_click, 0},
     {pause_click_button, 0},
     {pause_click_caption, 0},
     0,
     0,
     5,
     1},
    {"Options",
     {pause_click_dialog, 0},
     {pause_click_click, 0},
     {pause_click_button, 0},
     {pause_click_caption, 0},
     0,
     0,
     6,
     2},
    {"GameInfo",
     {pause_click_dialog, 0},
     {pause_click_click, 0},
     {pause_click_button, 0},
     {pause_click_caption, 0},
     0,
     0,
     8,
     1},
    {"Exit",
     {pause_click_dialog, 0},
     {pause_click_click, 0},
     {pause_click_button, 0},
     {pause_click_caption, 0},
     0,
     0,
     9,
     2},
    {"Resume",
     {pause_click_dialog, 0},
     {pause_click_click, 0},
     {pause_click_button, 0},
     {pause_click_caption, 0},
     0,
     1,
     11,
     1},
    {"resume",
     {pause_click_dialog, 0},
     {pause_click_click, 0},
     {pause_click_button, 0},
     {pause_click_caption, 0},
     1,
     0,
     12,
     0},
    {"Other",
     {pause_click_dialog, 0},
     {pause_click_click, 0},
     {pause_click_button, 0},
     {pause_click_caption, 0},
     1,
     0,
     12,
     0},
    {"Exit",
     {pause_click_dialog, 0},
     {pause_click_click, 0},
     {pause_click_button, 0},
     {pause_click_caption, 0},
     1,
     0,
     12,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PauseClickChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PauseClickChange pause_click_changes[] = {
    {pause_click_dialog, 23, 0x01},
};

enum PauseClickCalled : uint8_t {
    pause_click_calls_allocate,
    pause_click_calls_control,
    pause_click_calls_diplomacy,
    pause_click_calls_save,
    pause_click_calls_options,
    pause_click_calls_information,
    pause_click_calls_exit,
    pause_click_calls_resume
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PauseClickCall {
    PauseClickCalled called{};
    uint8_t argument_count{};
    PauseClickRef arguments[1]{};
    PauseClickRef result{};
};

inline constexpr PauseClickCall pause_click_calls[] = {
    {pause_click_calls_allocate, 1, {{-1, 166}}, {-1, 87}},
    {pause_click_calls_control, 1, {{-1, 87}}, {-1, 87}},
    {pause_click_calls_allocate, 1, {{-1, 180}}, {-1, 87}},
    {pause_click_calls_diplomacy, 1, {{-1, 87}}, {-1, 87}},
    {pause_click_calls_save, 1, {{-1, 1}}, {-1, 0}},
    {pause_click_calls_save, 1, {{-1, 0}}, {-1, 0}},
    {pause_click_calls_allocate, 1, {{-1, 193}}, {-1, 87}},
    {pause_click_calls_options, 1, {{-1, 87}}, {-1, 87}},
    {pause_click_calls_information, 0, {}, {-1, 77}},
    {pause_click_calls_allocate, 1, {{-1, 165}}, {-1, 87}},
    {pause_click_calls_exit, 1, {{-1, 87}}, {-1, 87}},
    {pause_click_calls_resume, 0, {}, {-1, 0}},
    {pause_click_calls_allocate, 1, {{-1, 165}}, {-1, 0}},
};

// End of reference cases rnzghrxyxq.
// Reference cases, generated: set rprvzzjqhh, 5 cases. Do not edit by hand.
enum RejectBuffer : int8_t { reject_object, reject_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RejectRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RejectCase {
    RejectRef self{};
    uint32_t player{};
    int32_t game_phase{};
    RejectRef game_ref{};
    RejectRef result{};
    /// Index into reject_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into reject_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RejectCase reject_cases[] = {
    {{reject_object, 0}, 305419896u, 0, {reject_game, 0}, {reject_object, 0}, 0, 7, 0, 1},
    {{reject_object, 0}, 305419896u, 1, {reject_game, 0}, {reject_object, 0}, 7, 8, 1, 4},
    {{reject_object, 0}, 305419896u, 2, {reject_game, 0}, {reject_object, 0}, 15, 8, 5, 4},
    {{reject_object, 0}, 305419896u, 3, {reject_game, 0}, {reject_object, 0}, 23, 7, 9, 1},
    {{reject_object, 0}, 55u, 1, {reject_game, 0}, {reject_object, 0}, 30, 4, 10, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RejectChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RejectChange reject_changes[] = {
    {reject_object, 0, 0xdc},   {reject_object, 1, 0x1e},   {reject_object, 2, 0x5f},
    {reject_object, 161, 0x78}, {reject_object, 162, 0x56}, {reject_object, 163, 0x34},
    {reject_object, 164, 0x12}, {reject_object, 0, 0xdc},   {reject_object, 1, 0x1e},
    {reject_object, 2, 0x5f},   {reject_object, 161, 0x78}, {reject_object, 162, 0x56},
    {reject_object, 163, 0x34}, {reject_object, 164, 0x12}, {reject_object, 165, 0x5e},
    {reject_object, 0, 0xdc},   {reject_object, 1, 0x1e},   {reject_object, 2, 0x5f},
    {reject_object, 161, 0x78}, {reject_object, 162, 0x56}, {reject_object, 163, 0x34},
    {reject_object, 164, 0x12}, {reject_object, 165, 0x5e}, {reject_object, 0, 0xdc},
    {reject_object, 1, 0x1e},   {reject_object, 2, 0x5f},   {reject_object, 161, 0x78},
    {reject_object, 162, 0x56}, {reject_object, 163, 0x34}, {reject_object, 164, 0x12},
    {reject_object, 0, 0xdc},   {reject_object, 1, 0x1e},   {reject_object, 2, 0x5f},
    {reject_object, 161, 0x37},
};

enum RejectCalled : uint8_t {
    reject_calls_dialog,
    reject_calls_show,
    reject_calls_take,
    reject_calls_hold
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RejectCall {
    RejectCalled called{};
    uint8_t argument_count{};
    RejectRef arguments[5]{};
    RejectRef result{};
};

inline constexpr RejectCall reject_calls[] = {
    {reject_calls_dialog, 5, {{reject_object, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {reject_calls_dialog, 5, {{reject_object, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {reject_calls_show, 0, {}, {-1, 0}},
    {reject_calls_take, 1, {{-1, 4}}, {-1, 94}},
    {reject_calls_hold, 2, {{-1, 94}, {-1, 19}}, {-1, 94}},
    {reject_calls_dialog, 5, {{reject_object, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {reject_calls_show, 0, {}, {-1, 0}},
    {reject_calls_take, 1, {{-1, 4}}, {-1, 94}},
    {reject_calls_hold, 2, {{-1, 94}, {-1, 19}}, {-1, 94}},
    {reject_calls_dialog, 5, {{reject_object, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {reject_calls_dialog, 5, {{reject_object, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {reject_calls_show, 0, {}, {-1, 0}},
    {reject_calls_take, 1, {{-1, 4}}, {-1, 0}},
};

// End of reference cases rprvzzjqhh.
// Reference cases, generated: set nxqxzzqhxs, 18 cases. Do not edit by hand.
enum SaveClickBuffer : int8_t {
    save_click_dialog,
    save_click_listbox,
    save_click_files,
    save_click_event,
    save_click_button,
    save_click_title,
    save_click_edit,
    save_click_buffer,
    save_click_temporary,
    save_click_notice
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveClickRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveClickCase {
    const char* name{};
    SaveClickRef self{};
    SaveClickRef notification{};
    SaveClickRef dialog_list{};
    SaveClickRef dialog_names{};
    SaveClickRef dialog_edit{};
    uint8_t dialog_loading{};
    int32_t listbox_count{};
    int32_t listbox_selection{};
    int32_t event_kind{};
    SaveClickRef event_source{};
    SaveClickRef edit_text{};
    uint32_t edit_length{};
    /// Index into save_click_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into save_click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveClickCase save_click_cases[] = {
    {"Cancel",
     {save_click_dialog, 0},
     {save_click_event, 0},
     {save_click_listbox, 0},
     {save_click_files, 0},
     {save_click_edit, 0},
     0u,
     2,
     1,
     1,
     {save_click_button, 0},
     {-1, 0},
     0u,
     0,
     1,
     0,
     0},
    {"DeleteGame",
     {save_click_dialog, 0},
     {save_click_event, 0},
     {save_click_listbox, 0},
     {save_click_files, 0},
     {save_click_edit, 0},
     0u,
     2,
     1,
     1,
     {save_click_button, 0},
     {-1, 0},
     0u,
     1,
     0,
     0,
     3},
    {"DeleteGame",
     {save_click_dialog, 0},
     {save_click_event, 0},
     {save_click_listbox, 0},
     {save_click_files, 0},
     {save_click_edit, 0},
     0u,
     0,
     -1,
     1,
     {save_click_button, 0},
     {-1, 0},
     0u,
     1,
     0,
     3,
     0},
    {"DeleteGame",
     {save_click_dialog, 0},
     {save_click_event, 0},
     {save_click_listbox, 0},
     {-1, 0},
     {save_click_edit, 0},
     0u,
     2,
     1,
     1,
     {save_click_button, 0},
     {-1, 0},
     0u,
     1,
     0,
     3,
     0},
    {"SaveGame",
     {save_click_dialog, 0},
     {save_click_event, 0},
     {save_click_listbox, 0},
     {save_click_files, 0},
     {save_click_edit, 0},
     0u,
     2,
     1,
     1,
     {save_click_button, 0},
     {-1, 0},
     0u,
     1,
     0,
     3,
     3},
    {"LoadGame",
     {save_click_dialog, 0},
     {save_click_event, 0},
     {save_click_listbox, 0},
     {save_click_files, 0},
     {save_click_edit, 0},
     1u,
     0,
     -1,
     1,
     {save_click_button, 0},
     {-1, 0},
     0u,
     1,
     0,
     6,
     0},
    {"LoadGame",
     {save_click_dialog, 0},
     {save_click_event, 0},
     {save_click_listbox, 0},
     {save_click_files, 0},
     {save_click_edit, 0},
     1u,
     2,
     1,
     1,
     {save_click_button, 0},
     {-1, 0},
     0u,
     1,
     1,
     6,
     1},
    {"LoadGame",
     {save_click_dialog, 0},
     {save_click_event, 0},
     {save_click_listbox, 0},
     {save_click_files, 0},
     {save_click_edit, 0},
     1u,
     2,
     1,
     1,
     {save_click_button, 0},
     {-1, 0},
     0u,
     2,
     0,
     7,
     1},
    {"GameList",
     {save_click_dialog, 0},
     {save_click_event, 0},
     {save_click_listbox, 0},
     {save_click_files, 0},
     {save_click_edit, 0},
     1u,
     2,
     1,
     1,
     {save_click_button, 0},
     {-1, 0},
     0u,
     2,
     0,
     8,
     2},
    {"GameList",
     {save_click_dialog, 0},
     {save_click_event, 0},
     {save_click_listbox, 0},
     {save_click_files, 0},
     {save_click_edit, 0},
     1u,
     2,
     1,
     2,
     {save_click_button, 0},
     {-1, 0},
     0u,
     2,
     1,
     10,
     3},
    {"GameList",
     {save_click_dialog, 0},
     {save_click_event, 0},
     {save_click_listbox, 0},
     {save_click_files, 0},
     {save_click_edit, 0},
     1u,
     0,
     -1,
     2,
     {save_click_button, 0},
     {-1, 0},
     0u,
     3,
     0,
     13,
     1},
    {"GameList",
     {save_click_dialog, 0},
     {save_click_event, 0},
     {save_click_listbox, 0},
     {save_click_files, 0},
     {save_click_edit, 0},
     0u,
     0,
     -1,
     2,
     {save_click_button, 0},
     {-1, 0},
     0u,
     3,
     0,
     14,
     0},
    {"Other",
     {save_click_dialog, 0},
     {save_click_event, 0},
     {save_click_listbox, 0},
     {save_click_files, 0},
     {save_click_edit, 0},
     1u,
     2,
     1,
     1,
     {save_click_button, 0},
     {-1, 0},
     0u,
     3,
     0,
     14,
     0},
    {"GameList",
     {save_click_dialog, 0},
     {save_click_event, 0},
     {save_click_listbox, 0},
     {save_click_files, 0},
     {save_click_edit, 0},
     0u,
     2,
     1,
     2,
     {save_click_button, 0},
     {-1, 0},
     0u,
     3,
     6,
     14,
     7},
    {"SaveGame",
     {save_click_dialog, 0},
     {save_click_event, 0},
     {save_click_listbox, 0},
     {save_click_files, 0},
     {save_click_edit, 0},
     0u,
     2,
     1,
     1,
     {save_click_button, 0},
     {save_click_buffer, 1},
     3u,
     9,
     0,
     21,
     6},
    {"SaveGame",
     {save_click_dialog, 0},
     {save_click_event, 0},
     {save_click_listbox, 0},
     {save_click_files, 0},
     {save_click_edit, 0},
     0u,
     2,
     1,
     1,
     {save_click_button, 0},
     {save_click_buffer, 1},
     5u,
     9,
     1,
     27,
     4},
    {"SaveGame",
     {save_click_dialog, 0},
     {save_click_event, 0},
     {save_click_listbox, 0},
     {save_click_files, 0},
     {save_click_edit, 0},
     0u,
     2,
     1,
     1,
     {save_click_button, 0},
     {save_click_buffer, 1},
     520u,
     10,
     0,
     31,
     6},
    {"GameList",
     {save_click_dialog, 0},
     {save_click_event, 0},
     {save_click_listbox, 0},
     {save_click_files, 0},
     {save_click_edit, 0},
     0u,
     2,
     1,
     1,
     {save_click_button, 0},
     {-1, 0},
     0u,
     10,
     0,
     37,
     7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SaveClickChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SaveClickChange save_click_changes[] = {
    {save_click_dialog, 23, 0x01},
    {save_click_dialog, 23, 0x01},
    {save_click_dialog, 23, 0x01},
    {save_click_temporary, 1, 0x48},
    {save_click_temporary, 2, 0x61},
    {save_click_temporary, 3, 0x72},
    {save_click_temporary, 4, 0x62},
    {save_click_temporary, 5, 0x6f},
    {save_click_temporary, 6, 0x72},
    {save_click_dialog, 23, 0x01},
};

enum SaveClickCalled : uint8_t {
    save_click_calls_erase,
    save_click_calls_refresh,
    save_click_calls_labels,
    save_click_calls_radar,
    save_click_calls_open,
    save_click_calls_allocate,
    save_click_calls_lookup,
    save_click_calls_message,
    save_click_calls_ensure,
    save_click_calls_select,
    save_click_calls_copy,
    save_click_calls_check,
    save_click_calls_write,
    save_click_calls_set_edit,
    save_click_calls_reserve,
    save_click_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveClickCall {
    SaveClickCalled called{};
    uint8_t argument_count{};
    SaveClickRef arguments[5]{};
    SaveClickRef result{};
};

inline constexpr SaveClickCall save_click_calls[] = {
    {save_click_calls_select, 2, {{save_click_files, 0}, {-1, 1}}, {save_click_files, 8}},
    {save_click_calls_erase, 1, {{-2, 0}}, {-1, 1}},
    {save_click_calls_refresh, 1, {{save_click_dialog, 0}}, {-1, 0}},
    {save_click_calls_allocate, 1, {{-1, 171}}, {save_click_notice, 0}},
    {save_click_calls_lookup, 1, {{-3, 0}}, {-1, 33}},
    {save_click_calls_message, 4, {{save_click_notice, 0}, {-1, 33}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {save_click_calls_open, 1, {{save_click_dialog, 0}}, {-1, 1}},
    {save_click_calls_open, 1, {{save_click_dialog, 0}}, {-1, 0}},
    {save_click_calls_labels, 1, {{save_click_dialog, 0}}, {-1, 0}},
    {save_click_calls_radar, 1, {{save_click_dialog, 0}}, {-1, 0}},
    {save_click_calls_labels, 1, {{save_click_dialog, 0}}, {-1, 0}},
    {save_click_calls_radar, 1, {{save_click_dialog, 0}}, {-1, 0}},
    {save_click_calls_open, 1, {{save_click_dialog, 0}}, {-1, 1}},
    {save_click_calls_open, 1, {{save_click_dialog, 0}}, {-1, 0}},
    {save_click_calls_select, 2, {{save_click_files, 0}, {-1, 1}}, {save_click_files, 8}},
    {save_click_calls_select, 2, {{save_click_files, 0}, {-1, 1}}, {save_click_files, 8}},
    {save_click_calls_copy, 3, {{-2, 0}, {save_click_files, 8}, {-1, 7}}, {-1, 0}},
    {save_click_calls_reserve, 3, {{-2, 0}, {-1, 6}, {-1, 1}}, {-1, 1}},
    {save_click_calls_set_edit,
     5,
     {{save_click_edit, 0}, {-3, 0}, {save_click_temporary, 1}, {-1, 6}, {-1, 31}},
     {-1, 0}},
    {save_click_calls_labels, 1, {{save_click_dialog, 0}}, {-1, 0}},
    {save_click_calls_radar, 1, {{save_click_dialog, 0}}, {-1, 0}},
    {save_click_calls_ensure, 1, {{save_click_dialog, 338}}, {-1, 1}},
    {save_click_calls_copy, 3, {{-2, 0}, {save_click_buffer, 1}, {-1, 516}}, {-1, 0}},
    {save_click_calls_check, 1, {{-2, 0}}, {-1, 0}},
    {save_click_calls_allocate, 1, {{-1, 171}}, {save_click_notice, 0}},
    {save_click_calls_lookup, 1, {{-3, 0}}, {-1, 33}},
    {save_click_calls_message, 4, {{save_click_notice, 0}, {-1, 33}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {save_click_calls_ensure, 1, {{save_click_dialog, 338}}, {-1, 1}},
    {save_click_calls_copy, 3, {{-2, 0}, {save_click_buffer, 1}, {-1, 516}}, {-1, 0}},
    {save_click_calls_check, 1, {{-2, 0}}, {-1, 1}},
    {save_click_calls_write, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {save_click_calls_ensure, 1, {{save_click_dialog, 338}}, {-1, 1}},
    {save_click_calls_copy, 3, {{-2, 0}, {save_click_buffer, 1}, {-1, 516}}, {-1, 0}},
    {save_click_calls_check, 1, {{-2, 0}}, {-1, 0}},
    {save_click_calls_allocate, 1, {{-1, 171}}, {save_click_notice, 0}},
    {save_click_calls_lookup, 1, {{-3, 0}}, {-1, 33}},
    {save_click_calls_message, 4, {{save_click_notice, 0}, {-1, 33}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {save_click_calls_select, 2, {{save_click_files, 0}, {-1, 1}}, {save_click_files, 8}},
    {save_click_calls_select, 2, {{save_click_files, 0}, {-1, 1}}, {save_click_files, 8}},
    {save_click_calls_copy, 3, {{-2, 0}, {save_click_files, 8}, {-1, 1}}, {-1, 0}},
    {save_click_calls_reserve, 3, {{-2, 0}, {-1, 0}, {-1, 1}}, {-1, 1}},
    {save_click_calls_set_edit,
     5,
     {{save_click_edit, 0}, {-3, 0}, {save_click_temporary, 1}, {-1, 0}, {-1, 31}},
     {-1, 0}},
    {save_click_calls_labels, 1, {{save_click_dialog, 0}}, {-1, 0}},
    {save_click_calls_radar, 1, {{save_click_dialog, 0}}, {-1, 0}},
};

// End of reference cases nxqxzzqhxs.
// Reference cases, generated: set gpjzsnrvhm, 4 cases. Do not edit by hand.
enum SaveDestroyBuffer : int8_t { save_destroy_dialog };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveDestroyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveDestroyCase {
    SaveDestroyRef self{};
    SaveDestroyRef dialog_names{};
    SaveDestroyRef dialog_query{};
    /// Index into save_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into save_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveDestroyCase save_destroy_cases[] = {
    {{save_destroy_dialog, 0}, {-1, 0}, {-1, 0}, 0, 6, 0, 3},
    {{save_destroy_dialog, 0}, {-1, 81}, {-1, 82}, 6, 6, 3, 6},
    {{save_destroy_dialog, 0}, {-1, 81}, {-1, 0}, 12, 6, 9, 4},
    {{save_destroy_dialog, 0}, {-1, 0}, {-1, 82}, 18, 6, 13, 5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SaveDestroyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SaveDestroyChange save_destroy_changes[] = {
    {save_destroy_dialog, 0, 0x84},   {save_destroy_dialog, 1, 0x24},
    {save_destroy_dialog, 2, 0x5f},   {save_destroy_dialog, 281, 0x60},
    {save_destroy_dialog, 282, 0xc4}, {save_destroy_dialog, 283, 0x5e},
    {save_destroy_dialog, 0, 0x84},   {save_destroy_dialog, 1, 0x24},
    {save_destroy_dialog, 2, 0x5f},   {save_destroy_dialog, 281, 0x60},
    {save_destroy_dialog, 282, 0xc4}, {save_destroy_dialog, 283, 0x5e},
    {save_destroy_dialog, 0, 0x84},   {save_destroy_dialog, 1, 0x24},
    {save_destroy_dialog, 2, 0x5f},   {save_destroy_dialog, 281, 0x60},
    {save_destroy_dialog, 282, 0xc4}, {save_destroy_dialog, 283, 0x5e},
    {save_destroy_dialog, 0, 0x84},   {save_destroy_dialog, 1, 0x24},
    {save_destroy_dialog, 2, 0x5f},   {save_destroy_dialog, 281, 0x60},
    {save_destroy_dialog, 282, 0xc4}, {save_destroy_dialog, 283, 0x5e},
};

enum SaveDestroyCalled : uint8_t {
    save_destroy_calls_free_names,
    save_destroy_calls_detach,
    save_destroy_calls_release,
    save_destroy_calls_finish,
    save_destroy_calls_dispose,
    save_destroy_calls_destroy
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveDestroyCall {
    SaveDestroyCalled called{};
    uint8_t argument_count{};
    SaveDestroyRef arguments[1]{};
    SaveDestroyRef result{};
};

inline constexpr SaveDestroyCall save_destroy_calls[] = {
    {save_destroy_calls_finish, 1, {{save_destroy_dialog, 281}}, {-1, 0}},
    {save_destroy_calls_dispose, 1, {{save_destroy_dialog, 281}}, {-1, 0}},
    {save_destroy_calls_destroy, 1, {{save_destroy_dialog, 0}}, {-1, 0}},
    {save_destroy_calls_free_names, 1, {{-1, 81}}, {-1, 0}},
    {save_destroy_calls_detach, 1, {{-1, 82}}, {-1, 0}},
    {save_destroy_calls_release, 1, {{-1, 82}}, {-1, 0}},
    {save_destroy_calls_finish, 1, {{save_destroy_dialog, 281}}, {-1, 0}},
    {save_destroy_calls_dispose, 1, {{save_destroy_dialog, 281}}, {-1, 0}},
    {save_destroy_calls_destroy, 1, {{save_destroy_dialog, 0}}, {-1, 0}},
    {save_destroy_calls_free_names, 1, {{-1, 81}}, {-1, 0}},
    {save_destroy_calls_finish, 1, {{save_destroy_dialog, 281}}, {-1, 0}},
    {save_destroy_calls_dispose, 1, {{save_destroy_dialog, 281}}, {-1, 0}},
    {save_destroy_calls_destroy, 1, {{save_destroy_dialog, 0}}, {-1, 0}},
    {save_destroy_calls_detach, 1, {{-1, 82}}, {-1, 0}},
    {save_destroy_calls_release, 1, {{-1, 82}}, {-1, 0}},
    {save_destroy_calls_finish, 1, {{save_destroy_dialog, 281}}, {-1, 0}},
    {save_destroy_calls_dispose, 1, {{save_destroy_dialog, 281}}, {-1, 0}},
    {save_destroy_calls_destroy, 1, {{save_destroy_dialog, 0}}, {-1, 0}},
};

// End of reference cases gpjzsnrvhm.
// Reference cases, generated: set pkwygnmtgn, 3 cases. Do not edit by hand.
enum SaveHeaderBuffer : int8_t { save_header_filename, save_header_bank };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveHeaderRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveHeaderCase {
    const char* name{};
    SaveHeaderRef path{};
    SaveHeaderRef result{};
    /// Index into save_header_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into save_header_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveHeaderCase save_header_cases[] = {
    {"summary", {save_header_filename, 0}, {save_header_bank, 0}, 0, 4, 0, 3},
    {"missing file", {save_header_filename, 0}, {-1, 0}, 4, 4, 3, 4},
    {"missing account", {save_header_filename, 0}, {save_header_bank, 0}, 8, 4, 7, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SaveHeaderChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SaveHeaderChange save_header_changes[] = {
    {save_header_bank, 0, 0x00},
    {save_header_bank, 1, 0x00},
    {save_header_bank, 2, 0x00},
    {save_header_bank, 3, 0x00},
    {save_header_bank, 0, 0x00},
    {save_header_bank, 1, 0x00},
    {save_header_bank, 2, 0x00},
    {save_header_bank, 3, 0x00},
    {save_header_bank, 0, 0x00},
    {save_header_bank, 1, 0x00},
    {save_header_bank, 2, 0x00},
    {save_header_bank, 3, 0x00},
};

enum SaveHeaderCalled : uint8_t {
    save_header_calls_allocate,
    save_header_calls_read,
    save_header_calls_open,
    save_header_calls_close,
    save_header_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveHeaderCall {
    SaveHeaderCalled called{};
    uint8_t argument_count{};
    SaveHeaderRef arguments[4]{};
    SaveHeaderRef result{};
};

inline constexpr SaveHeaderCall save_header_calls[] = {
    {save_header_calls_allocate, 1, {{-1, 4}}, {save_header_bank, 0}},
    {save_header_calls_read,
     4,
     {{save_header_bank, 0}, {save_header_filename, 0}, {-3, 0}, {-3, 0}},
     {-1, 1}},
    {save_header_calls_open, 2, {{save_header_bank, 0}, {-3, 0}}, {-1, 1}},
    {save_header_calls_allocate, 1, {{-1, 4}}, {save_header_bank, 0}},
    {save_header_calls_read,
     4,
     {{save_header_bank, 0}, {save_header_filename, 0}, {-3, 0}, {-3, 0}},
     {-1, 0}},
    {save_header_calls_close, 1, {{save_header_bank, 0}}, {-1, 0}},
    {save_header_calls_release, 1, {{save_header_bank, 0}}, {-1, 0}},
    {save_header_calls_allocate, 1, {{-1, 4}}, {save_header_bank, 0}},
    {save_header_calls_read,
     4,
     {{save_header_bank, 0}, {save_header_filename, 0}, {-3, 0}, {-3, 0}},
     {-1, 1}},
    {save_header_calls_open, 2, {{save_header_bank, 0}, {-3, 0}}, {-1, 0}},
};

// End of reference cases pkwygnmtgn.
// Reference cases, generated: set yvyvxvtnkh, 3 cases. Do not edit by hand.
enum SaveListBuffer : int8_t {
    save_list_dialog,
    save_list_model,
    save_list_game,
    save_list_mission,
    save_list_campaign
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveListRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveListCase {
    SaveListRef self{};
    int32_t mode{};
    uint32_t dialog_names{};
    uint32_t dialog_position{};
    uint32_t dialog_held{};
    int32_t game_phase{};
    SaveListRef game_mission{};
    int32_t mission_kind{};
    SaveListRef game_pointer{};
    SaveListRef book{};
    SaveListRef result{};
    /// Index into save_list_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into save_list_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveListCase save_list_cases[] = {
    {{save_list_dialog, 0},
     0,
     66u,
     123u,
     43u,
     0,
     {save_list_mission, 0},
     2,
     {save_list_game, 0},
     {-1, 0},
     {save_list_dialog, 0},
     0,
     35,
     0,
     16},
    {{save_list_dialog, 0},
     1,
     66u,
     123u,
     43u,
     3,
     {save_list_mission, 0},
     1,
     {save_list_game, 0},
     {save_list_campaign, 0},
     {save_list_dialog, 0},
     35,
     39,
     16,
     17},
    {{save_list_dialog, 0},
     2,
     66u,
     123u,
     43u,
     3,
     {save_list_mission, 0},
     1,
     {save_list_game, 0},
     {-1, 0},
     {save_list_dialog, 0},
     74,
     36,
     33,
     17},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SaveListChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SaveListChange save_list_changes[] = {
    {save_list_dialog, 0, 0x84},   {save_list_dialog, 1, 0x24},   {save_list_dialog, 2, 0x5f},
    {save_list_dialog, 161, 0x0b}, {save_list_dialog, 165, 0x10}, {save_list_dialog, 169, 0x0c},
    {save_list_dialog, 173, 0x0d}, {save_list_dialog, 177, 0x0e}, {save_list_dialog, 181, 0x0f},
    {save_list_dialog, 185, 0x00}, {save_list_dialog, 189, 0x74}, {save_list_dialog, 190, 0x08},
    {save_list_dialog, 191, 0x5f}, {save_list_dialog, 197, 0x6c}, {save_list_dialog, 198, 0x08},
    {save_list_dialog, 199, 0x5f}, {save_list_dialog, 201, 0x28}, {save_list_dialog, 202, 0xc4},
    {save_list_dialog, 203, 0x5e}, {save_list_dialog, 281, 0x20}, {save_list_dialog, 282, 0xc4},
    {save_list_dialog, 283, 0x5e}, {save_list_dialog, 317, 0x00}, {save_list_dialog, 334, 0x00},
    {save_list_dialog, 338, 0x53}, {save_list_dialog, 339, 0x61}, {save_list_dialog, 340, 0x76},
    {save_list_dialog, 341, 0x65}, {save_list_dialog, 342, 0x64}, {save_list_dialog, 343, 0x47},
    {save_list_dialog, 344, 0x61}, {save_list_dialog, 345, 0x6d}, {save_list_dialog, 346, 0x65},
    {save_list_dialog, 347, 0x73}, {save_list_model, 23, 0x01},   {save_list_dialog, 0, 0x84},
    {save_list_dialog, 1, 0x24},   {save_list_dialog, 2, 0x5f},   {save_list_dialog, 161, 0x0b},
    {save_list_dialog, 169, 0x0c}, {save_list_dialog, 173, 0x0d}, {save_list_dialog, 177, 0x0e},
    {save_list_dialog, 181, 0x0f}, {save_list_dialog, 185, 0x00}, {save_list_dialog, 189, 0x74},
    {save_list_dialog, 190, 0x08}, {save_list_dialog, 191, 0x5f}, {save_list_dialog, 197, 0x6c},
    {save_list_dialog, 198, 0x08}, {save_list_dialog, 199, 0x5f}, {save_list_dialog, 201, 0x28},
    {save_list_dialog, 202, 0xc4}, {save_list_dialog, 203, 0x5e}, {save_list_dialog, 281, 0x20},
    {save_list_dialog, 282, 0xc4}, {save_list_dialog, 283, 0x5e}, {save_list_dialog, 317, 0x00},
    {save_list_dialog, 333, 0x01}, {save_list_dialog, 334, 0x52}, {save_list_dialog, 338, 0x53},
    {save_list_dialog, 339, 0x61}, {save_list_dialog, 340, 0x76}, {save_list_dialog, 341, 0x65},
    {save_list_dialog, 342, 0x64}, {save_list_dialog, 343, 0x47}, {save_list_dialog, 344, 0x61},
    {save_list_dialog, 345, 0x6d}, {save_list_dialog, 346, 0x65}, {save_list_dialog, 347, 0x73},
    {save_list_dialog, 348, 0x5c}, {save_list_dialog, 349, 0x57}, {save_list_dialog, 350, 0x61},
    {save_list_dialog, 351, 0x72}, {save_list_model, 23, 0x01},   {save_list_dialog, 0, 0x84},
    {save_list_dialog, 1, 0x24},   {save_list_dialog, 2, 0x5f},   {save_list_dialog, 161, 0x0b},
    {save_list_dialog, 165, 0x10}, {save_list_dialog, 169, 0x0c}, {save_list_dialog, 173, 0x0d},
    {save_list_dialog, 177, 0x0e}, {save_list_dialog, 181, 0x0f}, {save_list_dialog, 185, 0x00},
    {save_list_dialog, 189, 0x74}, {save_list_dialog, 190, 0x08}, {save_list_dialog, 191, 0x5f},
    {save_list_dialog, 197, 0x6c}, {save_list_dialog, 198, 0x08}, {save_list_dialog, 199, 0x5f},
    {save_list_dialog, 201, 0x28}, {save_list_dialog, 202, 0xc4}, {save_list_dialog, 203, 0x5e},
    {save_list_dialog, 281, 0x20}, {save_list_dialog, 282, 0xc4}, {save_list_dialog, 283, 0x5e},
    {save_list_dialog, 317, 0x00}, {save_list_dialog, 334, 0x00}, {save_list_dialog, 338, 0x53},
    {save_list_dialog, 339, 0x61}, {save_list_dialog, 340, 0x76}, {save_list_dialog, 341, 0x65},
    {save_list_dialog, 342, 0x64}, {save_list_dialog, 343, 0x47}, {save_list_dialog, 344, 0x61},
    {save_list_dialog, 345, 0x6d}, {save_list_dialog, 346, 0x65}, {save_list_dialog, 347, 0x73},
    {save_list_dialog, 348, 0x5c}, {save_list_model, 23, 0x01},
};

enum SaveListCalled : uint8_t {
    save_list_calls_build,
    save_list_calls_stream,
    save_list_calls_init,
    save_list_calls_prepare,
    save_list_calls_load,
    save_list_calls_find,
    save_list_calls_write,
    save_list_calls_selected,
    save_list_calls_normal,
    save_list_calls_refresh,
    save_list_calls_allocate,
    save_list_calls_desktop
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveListCall {
    SaveListCalled called{};
    uint8_t argument_count{};
    SaveListRef arguments[5]{};
    SaveListRef result{};
};

inline constexpr SaveListCall save_list_calls[] = {
    {save_list_calls_build, 4, {{save_list_dialog, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {save_list_calls_stream,
     3,
     {{save_list_dialog, 189}, {save_list_dialog, 201}, {-1, 0}},
     {-1, 0}},
    {save_list_calls_init, 1, {{save_list_dialog, 201}}, {-1, 0}},
    {save_list_calls_prepare,
     5,
     {{save_list_dialog, 201}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {save_list_calls_load, 2, {{save_list_dialog, 0}, {-3, 0}}, {-1, 0}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {save_list_model, 0}},
    {save_list_calls_write, 2, {{save_list_dialog, 197}, {save_list_model, 0}}, {-1, 0}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {-1, 11}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {-1, 12}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {-1, 13}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {-1, 14}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {-1, 15}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {-1, 16}},
    {save_list_calls_selected, 5, {{-1, 11}, {-1, 190}, {-1, 175}, {-1, 90}, {-1, 100}}, {-1, 0}},
    {save_list_calls_normal, 5, {{-1, 11}, {-1, 190}, {-1, 175}, {-1, 90}, {-1, 100}}, {-1, 0}},
    {save_list_calls_refresh, 1, {{save_list_dialog, 0}}, {-1, 0}},
    {save_list_calls_build, 4, {{save_list_dialog, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {save_list_calls_stream,
     3,
     {{save_list_dialog, 189}, {save_list_dialog, 201}, {-1, 0}},
     {-1, 0}},
    {save_list_calls_init, 1, {{save_list_dialog, 201}}, {-1, 0}},
    {save_list_calls_prepare,
     5,
     {{save_list_dialog, 201}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {save_list_calls_load, 2, {{save_list_dialog, 0}, {-3, 0}}, {-1, 0}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {save_list_model, 0}},
    {save_list_calls_write, 2, {{save_list_dialog, 197}, {save_list_model, 0}}, {-1, 0}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {-1, 11}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {-1, 12}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {-1, 13}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {-1, 14}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {-1, 15}},
    {save_list_calls_selected, 5, {{-1, 11}, {-1, 190}, {-1, 175}, {-1, 90}, {-1, 100}}, {-1, 0}},
    {save_list_calls_normal, 5, {{-1, 11}, {-1, 190}, {-1, 175}, {-1, 90}, {-1, 100}}, {-1, 0}},
    {save_list_calls_refresh, 1, {{save_list_dialog, 0}}, {-1, 0}},
    {save_list_calls_allocate, 1, {{-1, 8}}, {-1, 81}},
    {save_list_calls_desktop, 5, {{-1, 81}, {-1, 1}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 82}},
    {save_list_calls_build, 4, {{save_list_dialog, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {save_list_calls_stream,
     3,
     {{save_list_dialog, 189}, {save_list_dialog, 201}, {-1, 0}},
     {-1, 0}},
    {save_list_calls_init, 1, {{save_list_dialog, 201}}, {-1, 0}},
    {save_list_calls_prepare,
     5,
     {{save_list_dialog, 201}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {save_list_calls_load, 2, {{save_list_dialog, 0}, {-3, 0}}, {-1, 0}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {save_list_model, 0}},
    {save_list_calls_write, 2, {{save_list_dialog, 197}, {save_list_model, 0}}, {-1, 0}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {-1, 11}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {-1, 12}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {-1, 13}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {-1, 14}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {-1, 15}},
    {save_list_calls_find, 3, {{save_list_dialog, 0}, {-3, 0}, {-3, 0}}, {-1, 16}},
    {save_list_calls_selected, 5, {{-1, 11}, {-1, 190}, {-1, 175}, {-1, 90}, {-1, 100}}, {-1, 0}},
    {save_list_calls_normal, 5, {{-1, 11}, {-1, 190}, {-1, 175}, {-1, 90}, {-1, 100}}, {-1, 0}},
    {save_list_calls_refresh, 1, {{save_list_dialog, 0}}, {-1, 0}},
    {save_list_calls_allocate, 1, {{-1, 8}}, {-1, 0}},
};

// End of reference cases yvyvxvtnkh.
// Reference cases, generated: set hzzjzngkkz, 4 cases. Do not edit by hand.
enum SaveRadarBuffer : int8_t {
    save_radar_dialog,
    save_radar_listbox,
    save_radar_files,
    save_radar_view,
    save_radar_bank,
    save_radar_accounts,
    save_radar_items,
    save_radar_blobs,
    save_radar_source,
    save_radar_pixels
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveRadarRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveRadarCase {
    const char* name{};
    SaveRadarRef self{};
    SaveRadarRef dialog_list{};
    SaveRadarRef dialog_names{};
    SaveRadarRef dialog_radar{};
    int32_t listbox_count{};
    int32_t listbox_selection{};
    /// Index into save_radar_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into save_radar_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveRadarCase save_radar_cases[] = {
    {"empty",
     {save_radar_dialog, 0},
     {save_radar_listbox, 0},
     {save_radar_files, 0},
     {save_radar_view, 0},
     0,
     -1,
     0,
     0,
     0,
     1},
    {"bad save",
     {save_radar_dialog, 0},
     {save_radar_listbox, 0},
     {save_radar_files, 0},
     {save_radar_view, 0},
     2,
     1,
     0,
     0,
     1,
     1},
    {"between",
     {save_radar_dialog, 0},
     {save_radar_listbox, 0},
     {save_radar_files, 0},
     {save_radar_view, 0},
     2,
     1,
     0,
     0,
     2,
     5},
    {"picture",
     {save_radar_dialog, 0},
     {save_radar_listbox, 0},
     {save_radar_files, 0},
     {save_radar_view, 0},
     2,
     1,
     0,
     13,
     7,
     16},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SaveRadarChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SaveRadarChange save_radar_changes[] = {
    {save_radar_blobs, 12, 0x14},
    {save_radar_pixels, 0, 0x01},
    {save_radar_pixels, 1, 0x02},
    {save_radar_pixels, 2, 0x03},
    {save_radar_pixels, 3, 0x04},
    {save_radar_pixels, 4, 0x05},
    {save_radar_pixels, 5, 0x06},
    {save_radar_pixels, 6, 0x07},
    {save_radar_pixels, 7, 0x08},
    {save_radar_pixels, 8, 0x09},
    {save_radar_pixels, 9, 0x0a},
    {save_radar_pixels, 10, 0x0b},
    {save_radar_pixels, 11, 0x0c},
};

enum SaveRadarCalled : uint8_t {
    save_radar_calls_read,
    save_radar_calls_number,
    save_radar_calls_close,
    save_radar_calls_release,
    save_radar_calls_blob,
    save_radar_calls_seek,
    save_radar_calls_allocate,
    save_radar_calls_lock,
    save_radar_calls_acquire,
    save_radar_calls_picture,
    save_radar_calls_attach,
    save_radar_calls_state,
    save_radar_calls_drop,
    save_radar_calls_unlock
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveRadarCall {
    SaveRadarCalled called{};
    uint8_t argument_count{};
    SaveRadarRef arguments[5]{};
    SaveRadarRef result{};
};

inline constexpr SaveRadarCall save_radar_calls[] = {
    {save_radar_calls_state, 2, {{save_radar_view, 0}, {-1, 0}}, {-1, 0}},
    {save_radar_calls_read, 1, {{-2, 0}}, {-1, 0}},
    {save_radar_calls_read, 1, {{-2, 0}}, {save_radar_bank, 0}},
    {save_radar_calls_number, 3, {{save_radar_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 9}},
    {save_radar_calls_state, 2, {{save_radar_view, 0}, {-1, 0}}, {-1, 0}},
    {save_radar_calls_close, 1, {{save_radar_bank, 0}}, {-1, 0}},
    {save_radar_calls_release, 1, {{save_radar_bank, 0}}, {-1, 0}},
    {save_radar_calls_read, 1, {{-2, 0}}, {save_radar_bank, 0}},
    {save_radar_calls_number, 3, {{save_radar_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {save_radar_calls_blob, 2, {{save_radar_bank, 0}, {-3, 0}}, {-1, 1}},
    {save_radar_calls_seek, 2, {{save_radar_bank, 0}, {-1, 0}}, {-1, 0}},
    {save_radar_calls_allocate, 1, {{-1, 12}}, {save_radar_pixels, 0}},
    {save_radar_calls_lock, 0, {}, {-1, 77}},
    {save_radar_calls_acquire, 1, {{-1, 77}}, {-1, 78}},
    {save_radar_calls_picture,
     5,
     {{-1, 78}, {-1, 2}, {-1, 3}, {save_radar_pixels, 0}, {-1, 18}},
     {-1, 79}},
    {save_radar_calls_attach, 3, {{save_radar_view, 0}, {-1, 1}, {-1, 79}}, {-1, 0}},
    {save_radar_calls_state, 2, {{save_radar_view, 0}, {-1, 1}}, {-1, 0}},
    {save_radar_calls_close, 1, {{save_radar_bank, 0}}, {-1, 0}},
    {save_radar_calls_release, 1, {{save_radar_bank, 0}}, {-1, 0}},
    {save_radar_calls_release, 1, {{save_radar_pixels, 0}}, {-1, 0}},
    {save_radar_calls_drop, 1, {{-1, 79}}, {-1, 0}},
    {save_radar_calls_lock, 0, {}, {-1, 77}},
    {save_radar_calls_unlock, 1, {{-1, 77}}, {-1, 0}},
};

// End of reference cases hzzjzngkkz.
// Reference cases, generated: set zrjhkynkgj, 1 case. Do not edit by hand.
enum SaveRefreshBuffer : int8_t { save_refresh_dialog };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveRefreshRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveRefreshCase {
    SaveRefreshRef self{};
    /// Index into save_refresh_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveRefreshCase save_refresh_cases[] = {
    {{save_refresh_dialog, 0}, 0, 3},
};

enum SaveRefreshCalled : uint8_t {
    save_refresh_calls_populate,
    save_refresh_calls_labels,
    save_refresh_calls_radar
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveRefreshCall {
    SaveRefreshCalled called{};
    uint8_t argument_count{};
    SaveRefreshRef arguments[1]{};
    SaveRefreshRef result{};
};

inline constexpr SaveRefreshCall save_refresh_calls[] = {
    {save_refresh_calls_populate, 1, {{save_refresh_dialog, 0}}, {-1, 0}},
    {save_refresh_calls_labels, 1, {{save_refresh_dialog, 0}}, {-1, 0}},
    {save_refresh_calls_radar, 1, {{save_refresh_dialog, 0}}, {-1, 0}},
};

// End of reference cases zrjhkynkgj.
// Reference cases, generated: set srqqqnqggt, 10 cases. Do not edit by hand.
enum SaveRowBuffer : int8_t {
    save_row_dialog,
    save_row_listbox,
    save_row_files,
    save_row_bank,
    save_row_side,
    save_row_map,
    save_row_clock,
    save_row_table,
    save_row_side_text,
    save_row_map_text
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveRowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveRowCase {
    const char* name{};
    SaveRowRef self{};
    SaveRowRef dialog_list{};
    SaveRowRef dialog_names{};
    SaveRowRef dialog_side{};
    SaveRowRef dialog_map{};
    SaveRowRef dialog_clock{};
    int32_t listbox_count{};
    int32_t listbox_selection{};
    /// Index into save_row_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveRowCase save_row_cases[] = {
    {"empty",
     {save_row_dialog, 0},
     {save_row_listbox, 0},
     {save_row_files, 0},
     {save_row_side, 0},
     {save_row_map, 0},
     {save_row_clock, 0},
     0,
     -1,
     0,
     3},
    {"bad save",
     {save_row_dialog, 0},
     {save_row_listbox, 0},
     {save_row_files, 0},
     {save_row_side, 0},
     {save_row_map, 0},
     {save_row_clock, 0},
     2,
     1,
     3,
     1},
    {"one hour",
     {save_row_dialog, 0},
     {save_row_listbox, 0},
     {save_row_files, 0},
     {save_row_side, 0},
     {save_row_map, 0},
     {save_row_clock, 0},
     2,
     1,
     4,
     9},
    {"last tick",
     {save_row_dialog, 0},
     {save_row_listbox, 0},
     {save_row_files, 0},
     {save_row_side, 0},
     {save_row_map, 0},
     {save_row_clock, 0},
     2,
     1,
     13,
     9},
    {"long game",
     {save_row_dialog, 0},
     {save_row_listbox, 0},
     {save_row_files, 0},
     {save_row_side, 0},
     {save_row_map, 0},
     {save_row_clock, 0},
     2,
     1,
     22,
     9},
    {"negative",
     {save_row_dialog, 0},
     {save_row_listbox, 0},
     {save_row_files, 0},
     {save_row_side, 0},
     {save_row_map, 0},
     {save_row_clock, 0},
     2,
     1,
     31,
     9},
    {"before second",
     {save_row_dialog, 0},
     {save_row_listbox, 0},
     {save_row_files, 0},
     {save_row_side, 0},
     {save_row_map, 0},
     {save_row_clock, 0},
     1,
     0,
     40,
     9},
    {"one second",
     {save_row_dialog, 0},
     {save_row_listbox, 0},
     {save_row_files, 0},
     {save_row_side, 0},
     {save_row_map, 0},
     {save_row_clock, 0},
     2,
     1,
     49,
     9},
    {"before minute",
     {save_row_dialog, 0},
     {save_row_listbox, 0},
     {save_row_files, 0},
     {save_row_side, 0},
     {save_row_map, 0},
     {save_row_clock, 0},
     2,
     1,
     58,
     9},
    {"one minute",
     {save_row_dialog, 0},
     {save_row_listbox, 0},
     {save_row_files, 0},
     {save_row_side, 0},
     {save_row_map, 0},
     {save_row_clock, 0},
     2,
     1,
     67,
     9},
};

enum SaveRowCalled : uint8_t {
    save_row_calls_read,
    save_row_calls_number,
    save_row_calls_close,
    save_row_calls_release,
    save_row_calls_caption,
    save_row_calls_text
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveRowCall {
    SaveRowCalled called{};
    uint8_t argument_count{};
    SaveRowRef arguments[3]{};
    SaveRowRef result{};
};

inline constexpr SaveRowCall save_row_calls[] = {
    {save_row_calls_caption, 3, {{save_row_side, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {save_row_calls_caption, 3, {{save_row_map, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {save_row_calls_caption, 3, {{save_row_clock, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {save_row_calls_read, 1, {{-2, 0}}, {-1, 0}},
    {save_row_calls_read, 1, {{-2, 0}}, {save_row_bank, 0}},
    {save_row_calls_text, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {save_row_side_text, 0}},
    {save_row_calls_caption, 3, {{save_row_side, 0}, {save_row_side_text, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_text, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {save_row_map_text, 0}},
    {save_row_calls_caption, 3, {{save_row_map, 0}, {save_row_map_text, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_number, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 108000}},
    {save_row_calls_caption, 3, {{save_row_clock, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_close, 1, {{save_row_bank, 0}}, {-1, 0}},
    {save_row_calls_release, 1, {{save_row_bank, 0}}, {-1, 0}},
    {save_row_calls_read, 1, {{-2, 0}}, {save_row_bank, 0}},
    {save_row_calls_text, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {save_row_side_text, 0}},
    {save_row_calls_caption, 3, {{save_row_side, 0}, {save_row_side_text, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_text, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {save_row_map_text, 0}},
    {save_row_calls_caption, 3, {{save_row_map, 0}, {save_row_map_text, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_number, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 107999}},
    {save_row_calls_caption, 3, {{save_row_clock, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_close, 1, {{save_row_bank, 0}}, {-1, 0}},
    {save_row_calls_release, 1, {{save_row_bank, 0}}, {-1, 0}},
    {save_row_calls_read, 1, {{-2, 0}}, {save_row_bank, 0}},
    {save_row_calls_text, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {save_row_side_text, 0}},
    {save_row_calls_caption, 3, {{save_row_side, 0}, {save_row_side_text, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_text, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {save_row_map_text, 0}},
    {save_row_calls_caption, 3, {{save_row_map, 0}, {save_row_map_text, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_number, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 10877699}},
    {save_row_calls_caption, 3, {{save_row_clock, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_close, 1, {{save_row_bank, 0}}, {-1, 0}},
    {save_row_calls_release, 1, {{save_row_bank, 0}}, {-1, 0}},
    {save_row_calls_read, 1, {{-2, 0}}, {save_row_bank, 0}},
    {save_row_calls_text, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {save_row_side_text, 0}},
    {save_row_calls_caption, 3, {{save_row_side, 0}, {save_row_side_text, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_text, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {save_row_map_text, 0}},
    {save_row_calls_caption, 3, {{save_row_map, 0}, {save_row_map_text, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_number, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 4294855607}},
    {save_row_calls_caption, 3, {{save_row_clock, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_close, 1, {{save_row_bank, 0}}, {-1, 0}},
    {save_row_calls_release, 1, {{save_row_bank, 0}}, {-1, 0}},
    {save_row_calls_read, 1, {{-2, 0}}, {save_row_bank, 0}},
    {save_row_calls_text, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {save_row_side_text, 0}},
    {save_row_calls_caption, 3, {{save_row_side, 0}, {save_row_side_text, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_text, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {save_row_map_text, 0}},
    {save_row_calls_caption, 3, {{save_row_map, 0}, {save_row_map_text, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_number, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 29}},
    {save_row_calls_caption, 3, {{save_row_clock, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_close, 1, {{save_row_bank, 0}}, {-1, 0}},
    {save_row_calls_release, 1, {{save_row_bank, 0}}, {-1, 0}},
    {save_row_calls_read, 1, {{-2, 0}}, {save_row_bank, 0}},
    {save_row_calls_text, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {save_row_side_text, 0}},
    {save_row_calls_caption, 3, {{save_row_side, 0}, {save_row_side_text, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_text, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {save_row_map_text, 0}},
    {save_row_calls_caption, 3, {{save_row_map, 0}, {save_row_map_text, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_number, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 30}},
    {save_row_calls_caption, 3, {{save_row_clock, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_close, 1, {{save_row_bank, 0}}, {-1, 0}},
    {save_row_calls_release, 1, {{save_row_bank, 0}}, {-1, 0}},
    {save_row_calls_read, 1, {{-2, 0}}, {save_row_bank, 0}},
    {save_row_calls_text, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {save_row_side_text, 0}},
    {save_row_calls_caption, 3, {{save_row_side, 0}, {save_row_side_text, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_text, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {save_row_map_text, 0}},
    {save_row_calls_caption, 3, {{save_row_map, 0}, {save_row_map_text, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_number, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 1799}},
    {save_row_calls_caption, 3, {{save_row_clock, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_close, 1, {{save_row_bank, 0}}, {-1, 0}},
    {save_row_calls_release, 1, {{save_row_bank, 0}}, {-1, 0}},
    {save_row_calls_read, 1, {{-2, 0}}, {save_row_bank, 0}},
    {save_row_calls_text, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {save_row_side_text, 0}},
    {save_row_calls_caption, 3, {{save_row_side, 0}, {save_row_side_text, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_text, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {save_row_map_text, 0}},
    {save_row_calls_caption, 3, {{save_row_map, 0}, {save_row_map_text, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_number, 3, {{save_row_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 1800}},
    {save_row_calls_caption, 3, {{save_row_clock, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {save_row_calls_close, 1, {{save_row_bank, 0}}, {-1, 0}},
    {save_row_calls_release, 1, {{save_row_bank, 0}}, {-1, 0}},
};

// End of reference cases srqqqnqggt.
// Reference cases, generated: set krnxmzhhjt, 3 cases. Do not edit by hand.
enum SettingRowBuffer : int8_t {
    setting_row_page,
    setting_row_index,
    setting_row_stream,
    setting_row_methods,
    setting_row_row,
    setting_row_attribute,
    setting_row_setting,
    setting_row_label,
    setting_row_value
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SettingRowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SettingRowCase {
    const char* name{};
    SettingRowRef target{};
    SettingRowRef title{};
    SettingRowRef text{};
    SettingRowRef page_table{};
    uint8_t page_status{};
    SettingRowRef page_stream{};
    SettingRowRef stream_methods{};
    SettingRowRef attribute_methods{};
    SettingRowRef setting_methods{};
    SettingRowRef result{};
    /// Index into setting_row_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SettingRowCase setting_row_cases[] = {
    {"seek",
     {setting_row_page, 0},
     {setting_row_label, 0},
     {setting_row_value, 0},
     {setting_row_index, 0},
     0u,
     {setting_row_stream, 0},
     {setting_row_methods, 0},
     {setting_row_methods, 0},
     {setting_row_methods, 0},
     {setting_row_row, 0},
     0,
     6},
    {"fail",
     {setting_row_page, 0},
     {setting_row_label, 0},
     {setting_row_value, 0},
     {setting_row_index, 0},
     2u,
     {setting_row_stream, 0},
     {setting_row_methods, 0},
     {setting_row_methods, 0},
     {setting_row_methods, 0},
     {setting_row_row, 0},
     6,
     5},
    {"bad",
     {setting_row_page, 0},
     {setting_row_label, 0},
     {setting_row_value, 0},
     {setting_row_index, 0},
     4u,
     {setting_row_stream, 0},
     {setting_row_methods, 0},
     {setting_row_methods, 0},
     {setting_row_methods, 0},
     {setting_row_row, 0},
     11,
     5},
};

enum SettingRowCalled : uint8_t {
    setting_row_calls_seek,
    setting_row_calls_read,
    setting_row_calls_find,
    setting_row_calls_caption
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SettingRowCall {
    SettingRowCalled called{};
    uint8_t argument_count{};
    SettingRowRef arguments[5]{};
    SettingRowRef result{};
};

inline constexpr SettingRowCall setting_row_calls[] = {
    {setting_row_calls_seek,
     5,
     {{setting_row_stream, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 1}},
     {-1, 0}},
    {setting_row_calls_read, 2, {{setting_row_page, 153}, {-2, 0}}, {setting_row_page, 153}},
    {setting_row_calls_find,
     3,
     {{setting_row_row, 0}, {-3, 0}, {-3, 0}},
     {setting_row_attribute, 0}},
    {setting_row_calls_find, 3, {{setting_row_row, 0}, {-3, 0}, {-3, 0}}, {setting_row_setting, 0}},
    {setting_row_calls_caption,
     3,
     {{setting_row_attribute, 0}, {setting_row_label, 0}, {-1, 2}},
     {-1, 0}},
    {setting_row_calls_caption,
     3,
     {{setting_row_setting, 0}, {setting_row_value, 0}, {-1, 1}},
     {-1, 0}},
    {setting_row_calls_read, 2, {{setting_row_page, 153}, {-2, 0}}, {setting_row_page, 153}},
    {setting_row_calls_find,
     3,
     {{setting_row_row, 0}, {-3, 0}, {-3, 0}},
     {setting_row_attribute, 0}},
    {setting_row_calls_find, 3, {{setting_row_row, 0}, {-3, 0}, {-3, 0}}, {setting_row_setting, 0}},
    {setting_row_calls_caption,
     3,
     {{setting_row_attribute, 0}, {setting_row_label, 0}, {-1, 2}},
     {-1, 0}},
    {setting_row_calls_caption,
     3,
     {{setting_row_setting, 0}, {setting_row_value, 0}, {-1, 1}},
     {-1, 0}},
    {setting_row_calls_read, 2, {{setting_row_page, 153}, {-2, 0}}, {setting_row_page, 153}},
    {setting_row_calls_find,
     3,
     {{setting_row_row, 0}, {-3, 0}, {-3, 0}},
     {setting_row_attribute, 0}},
    {setting_row_calls_find, 3, {{setting_row_row, 0}, {-3, 0}, {-3, 0}}, {setting_row_setting, 0}},
    {setting_row_calls_caption,
     3,
     {{setting_row_attribute, 0}, {setting_row_label, 0}, {-1, 2}},
     {-1, 0}},
    {setting_row_calls_caption,
     3,
     {{setting_row_setting, 0}, {setting_row_value, 0}, {-1, 1}},
     {-1, 0}},
};

// End of reference cases krnxmzhhjt.
// Reference cases, generated: set vzsqnqnvzr, 4 cases. Do not edit by hand.
enum SettingsBuffer : int8_t {
    settings_page,
    settings_dialog,
    settings_game,
    settings_mission,
    settings_root,
    settings_options,
    settings_guide,
    settings_pattern,
    settings_list,
    settings_dictionary,
    settings_pairs,
    settings_labels
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SettingsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SettingsCase {
    const char* name{};
    SettingsRef target{};
    SettingsRef owner{};
    SettingsRef game_mission{};
    uint32_t mission_kind{};
    SettingsRef root_options{};
    int32_t options_death{};
    int32_t options_modulus{};
    uint8_t options_random{};
    uint8_t options_los{};
    uint8_t options_mapping{};
    int32_t guide_left{};
    int32_t guide_top{};
    SettingsRef game_ref{};
    SettingsRef root_ref{};
    SettingsRef dictionary_ref{};
    SettingsRef result{};
    /// Index into settings_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into settings_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SettingsCase settings_cases[] = {
    {"solo",
     {settings_page, 0},
     {settings_dialog, 0},
     {settings_mission, 0},
     1u,
     {settings_options, 0},
     0,
     500,
     0u,
     1u,
     0u,
     17,
     23,
     {settings_game, 0},
     {settings_root, 0},
     {settings_dictionary, 0},
     {settings_page, 0},
     0,
     2,
     0,
     21},
    {"fixed",
     {settings_page, 0},
     {settings_dialog, 0},
     {settings_mission, 0},
     2u,
     {settings_options, 0},
     0,
     (-2147483647 - 1),
     0u,
     0u,
     1u,
     17,
     23,
     {settings_game, 0},
     {settings_root, 0},
     {settings_dictionary, 0},
     {settings_page, 0},
     2,
     2,
     21,
     25},
    {"random",
     {settings_page, 0},
     {settings_dialog, 0},
     {settings_mission, 0},
     3u,
     {settings_options, 0},
     1,
     2147483647,
     4u,
     2u,
     3u,
     17,
     23,
     {settings_game, 0},
     {settings_root, 0},
     {settings_dictionary, 0},
     {settings_page, 0},
     4,
     2,
     46,
     25},
    {"other",
     {settings_page, 0},
     {settings_dialog, 0},
     {settings_mission, 0},
     0u,
     {settings_options, 0},
     256,
     0,
     255u,
     0u,
     0u,
     17,
     23,
     {settings_game, 0},
     {settings_root, 0},
     {settings_dictionary, 0},
     {settings_page, 0},
     6,
     2,
     71,
     23},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SettingsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SettingsChange settings_changes[] = {
    {settings_pattern, 23, 0x01},
    {settings_list, 150, 0x01},
    {settings_pattern, 23, 0x01},
    {settings_list, 150, 0x01},
    {settings_pattern, 23, 0x01},
    {settings_list, 150, 0x01},
    {settings_pattern, 23, 0x01},
    {settings_list, 150, 0x01},
};

enum SettingsCalled : uint8_t {
    settings_calls_load,
    settings_calls_stream,
    settings_calls_attach,
    settings_calls_buffer,
    settings_calls_init,
    settings_calls_find,
    settings_calls_parent,
    settings_calls_move,
    settings_calls_write,
    settings_calls_clear,
    settings_calls_row,
    settings_calls_insert,
    settings_calls_select
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SettingsCall {
    SettingsCalled called{};
    uint8_t argument_count{};
    SettingsRef arguments[5]{};
    SettingsRef result{};
};

inline constexpr SettingsCall settings_calls[] = {
    {settings_calls_load, 3, {{settings_page, 0}, {-3, 0}, {-1, 1}}, {settings_page, 0}},
    {settings_calls_stream, 1, {{settings_page, 245}}, {-1, 0}},
    {settings_calls_attach, 3, {{settings_page, 153}, {settings_page, 165}, {-1, 0}}, {-1, 0}},
    {settings_calls_buffer, 1, {{settings_page, 165}}, {-1, 0}},
    {settings_calls_init, 5, {{settings_page, 165}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {settings_calls_find, 3, {{settings_dialog, 0}, {-3, 0}, {-3, 0}}, {settings_guide, 0}},
    {settings_calls_parent, 2, {{settings_page, 0}, {settings_guide, 0}}, {-1, 0}},
    {settings_calls_move, 3, {{settings_page, 0}, {-1, 17}, {-1, 23}}, {-1, 0}},
    {settings_calls_find, 3, {{settings_page, 0}, {-3, 0}, {-3, 0}}, {settings_pattern, 0}},
    {settings_calls_write, 2, {{settings_page, 161}, {settings_pattern, 0}}, {-1, 0}},
    {settings_calls_find, 3, {{settings_page, 0}, {-3, 0}, {-3, 0}}, {settings_list, 0}},
    {settings_calls_clear, 1, {{settings_list, 0}}, {-1, 0}},
    {settings_calls_row,
     3,
     {{settings_page, 0}, {settings_labels, 64}, {settings_labels, 288}},
     {-1, 201}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 201}}, {-1, 0}},
    {settings_calls_row,
     3,
     {{settings_page, 0}, {settings_labels, 96}, {settings_labels, 384}},
     {-1, 202}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 202}}, {-1, 0}},
    {settings_calls_row,
     3,
     {{settings_page, 0}, {settings_labels, 128}, {settings_labels, 32}},
     {-1, 203}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 203}}, {-1, 0}},
    {settings_calls_row, 3, {{settings_page, 0}, {settings_labels, 160}, {-2, 0}}, {-1, 204}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 204}}, {-1, 0}},
    {settings_calls_select, 2, {{settings_list, 0}, {-1, 0}}, {-1, 0}},
    {settings_calls_load, 3, {{settings_page, 0}, {-3, 0}, {-1, 1}}, {settings_page, 0}},
    {settings_calls_stream, 1, {{settings_page, 245}}, {-1, 0}},
    {settings_calls_attach, 3, {{settings_page, 153}, {settings_page, 165}, {-1, 0}}, {-1, 0}},
    {settings_calls_buffer, 1, {{settings_page, 165}}, {-1, 0}},
    {settings_calls_init, 5, {{settings_page, 165}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {settings_calls_find, 3, {{settings_dialog, 0}, {-3, 0}, {-3, 0}}, {settings_guide, 0}},
    {settings_calls_parent, 2, {{settings_page, 0}, {settings_guide, 0}}, {-1, 0}},
    {settings_calls_move, 3, {{settings_page, 0}, {-1, 17}, {-1, 23}}, {-1, 0}},
    {settings_calls_find, 3, {{settings_page, 0}, {-3, 0}, {-3, 0}}, {settings_pattern, 0}},
    {settings_calls_write, 2, {{settings_page, 161}, {settings_pattern, 0}}, {-1, 0}},
    {settings_calls_find, 3, {{settings_page, 0}, {-3, 0}, {-3, 0}}, {settings_list, 0}},
    {settings_calls_clear, 1, {{settings_list, 0}}, {-1, 0}},
    {settings_calls_row,
     3,
     {{settings_page, 0}, {settings_labels, 64}, {settings_labels, 256}},
     {-1, 201}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 201}}, {-1, 0}},
    {settings_calls_row,
     3,
     {{settings_page, 0}, {settings_labels, 96}, {settings_labels, 224}},
     {-1, 202}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 202}}, {-1, 0}},
    {settings_calls_row,
     3,
     {{settings_page, 0}, {settings_labels, 192}, {settings_labels, 384}},
     {-1, 203}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 203}}, {-1, 0}},
    {settings_calls_row,
     3,
     {{settings_page, 0}, {settings_labels, 352}, {settings_labels, 0}},
     {-1, 204}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 204}}, {-1, 0}},
    {settings_calls_row,
     3,
     {{settings_page, 0}, {settings_labels, 128}, {settings_labels, 32}},
     {-1, 205}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 205}}, {-1, 0}},
    {settings_calls_row, 3, {{settings_page, 0}, {settings_labels, 160}, {-2, 0}}, {-1, 206}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 206}}, {-1, 0}},
    {settings_calls_select, 2, {{settings_list, 0}, {-1, 0}}, {-1, 0}},
    {settings_calls_load, 3, {{settings_page, 0}, {-3, 0}, {-1, 1}}, {settings_page, 0}},
    {settings_calls_stream, 1, {{settings_page, 245}}, {-1, 0}},
    {settings_calls_attach, 3, {{settings_page, 153}, {settings_page, 165}, {-1, 0}}, {-1, 0}},
    {settings_calls_buffer, 1, {{settings_page, 165}}, {-1, 0}},
    {settings_calls_init, 5, {{settings_page, 165}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {settings_calls_find, 3, {{settings_dialog, 0}, {-3, 0}, {-3, 0}}, {settings_guide, 0}},
    {settings_calls_parent, 2, {{settings_page, 0}, {settings_guide, 0}}, {-1, 0}},
    {settings_calls_move, 3, {{settings_page, 0}, {-1, 17}, {-1, 23}}, {-1, 0}},
    {settings_calls_find, 3, {{settings_page, 0}, {-3, 0}, {-3, 0}}, {settings_pattern, 0}},
    {settings_calls_write, 2, {{settings_page, 161}, {settings_pattern, 0}}, {-1, 0}},
    {settings_calls_find, 3, {{settings_page, 0}, {-3, 0}, {-3, 0}}, {settings_list, 0}},
    {settings_calls_clear, 1, {{settings_list, 0}}, {-1, 0}},
    {settings_calls_row,
     3,
     {{settings_page, 0}, {settings_labels, 64}, {settings_labels, 288}},
     {-1, 201}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 201}}, {-1, 0}},
    {settings_calls_row,
     3,
     {{settings_page, 0}, {settings_labels, 96}, {settings_labels, 224}},
     {-1, 202}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 202}}, {-1, 0}},
    {settings_calls_row,
     3,
     {{settings_page, 0}, {settings_labels, 192}, {settings_labels, 224}},
     {-1, 203}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 203}}, {-1, 0}},
    {settings_calls_row,
     3,
     {{settings_page, 0}, {settings_labels, 352}, {settings_labels, 320}},
     {-1, 204}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 204}}, {-1, 0}},
    {settings_calls_row,
     3,
     {{settings_page, 0}, {settings_labels, 128}, {settings_labels, 32}},
     {-1, 205}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 205}}, {-1, 0}},
    {settings_calls_row, 3, {{settings_page, 0}, {settings_labels, 160}, {-2, 0}}, {-1, 206}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 206}}, {-1, 0}},
    {settings_calls_select, 2, {{settings_list, 0}, {-1, 0}}, {-1, 0}},
    {settings_calls_load, 3, {{settings_page, 0}, {-3, 0}, {-1, 1}}, {settings_page, 0}},
    {settings_calls_stream, 1, {{settings_page, 245}}, {-1, 0}},
    {settings_calls_attach, 3, {{settings_page, 153}, {settings_page, 165}, {-1, 0}}, {-1, 0}},
    {settings_calls_buffer, 1, {{settings_page, 165}}, {-1, 0}},
    {settings_calls_init, 5, {{settings_page, 165}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {settings_calls_find, 3, {{settings_dialog, 0}, {-3, 0}, {-3, 0}}, {settings_guide, 0}},
    {settings_calls_parent, 2, {{settings_page, 0}, {settings_guide, 0}}, {-1, 0}},
    {settings_calls_move, 3, {{settings_page, 0}, {-1, 17}, {-1, 23}}, {-1, 0}},
    {settings_calls_find, 3, {{settings_page, 0}, {-3, 0}, {-3, 0}}, {settings_pattern, 0}},
    {settings_calls_write, 2, {{settings_page, 161}, {settings_pattern, 0}}, {-1, 0}},
    {settings_calls_find, 3, {{settings_page, 0}, {-3, 0}, {-3, 0}}, {settings_list, 0}},
    {settings_calls_clear, 1, {{settings_list, 0}}, {-1, 0}},
    {settings_calls_row,
     3,
     {{settings_page, 0}, {settings_labels, 64}, {settings_labels, 256}},
     {-1, 201}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 201}}, {-1, 0}},
    {settings_calls_row,
     3,
     {{settings_page, 0}, {settings_labels, 96}, {settings_labels, 384}},
     {-1, 202}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 202}}, {-1, 0}},
    {settings_calls_row,
     3,
     {{settings_page, 0}, {settings_labels, 352}, {settings_labels, 320}},
     {-1, 203}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 203}}, {-1, 0}},
    {settings_calls_row,
     3,
     {{settings_page, 0}, {settings_labels, 128}, {settings_labels, 32}},
     {-1, 204}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 204}}, {-1, 0}},
    {settings_calls_row, 3, {{settings_page, 0}, {settings_labels, 160}, {-2, 0}}, {-1, 205}},
    {settings_calls_insert, 2, {{settings_list, 0}, {-1, 205}}, {-1, 0}},
    {settings_calls_select, 2, {{settings_list, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases vzsqnqnvzr.
// Reference cases, generated: set mvyvsjjwsv, 3 cases. Do not edit by hand.
enum ShowF2Buffer : int8_t { show_f2_menu };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShowF2Ref {
    int8_t buffer{};
    int64_t offset{};
};

struct ShowF2Case {
    uint8_t menu_enabled{};
    /// Index into show_f2_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ShowF2Case show_f2_cases[] = {
    {0u, 0, 1},
    {1u, 1, 2},
    {0u, 3, 2},
};

enum ShowF2Called : uint8_t { show_f2_calls_find, show_f2_calls_show };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShowF2Call {
    ShowF2Called called{};
    uint8_t argument_count{};
    ShowF2Ref arguments[1]{};
    ShowF2Ref result{};
};

inline constexpr ShowF2Call show_f2_calls[] = {
    {show_f2_calls_find, 0, {}, {-1, 0}},
    {show_f2_calls_find, 0, {}, {show_f2_menu, 0}},
    {show_f2_calls_show, 1, {{show_f2_menu, 0}}, {-1, 0}},
    {show_f2_calls_find, 0, {}, {show_f2_menu, 0}},
    {show_f2_calls_show, 1, {{show_f2_menu, 0}}, {-1, 0}},
};

// End of reference cases mvyvsjjwsv.
// Reference cases, generated: set tqjsnxmrnh, 7 cases. Do not edit by hand.
enum VisibleF2Buffer : int8_t { visible_f2_menu, visible_f2_owner };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VisibleF2Ref {
    int8_t buffer{};
    int64_t offset{};
};

struct VisibleF2Case {
    uint8_t menu_enabled{};
    VisibleF2Ref menu_parent{};
    uint8_t owner_shown{};
    uint8_t result{};
    /// Index into visible_f2_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr VisibleF2Case visible_f2_cases[] = {
    {0u, {-1, 0}, 0u, 0u, 0, 1},
    {1u, {-1, 0}, 0u, 1u, 1, 1},
    {0u, {-1, 0}, 0u, 0u, 2, 1},
    {7u, {-1, 0}, 0u, 7u, 3, 1},
    {7u, {visible_f2_owner, 0}, 1u, 1u, 4, 1},
    {1u, {visible_f2_owner, 0}, 0u, 0u, 5, 1},
    {0u, {visible_f2_owner, 0}, 1u, 0u, 6, 1},
};

enum VisibleF2Called : uint8_t { visible_f2_calls_find };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct VisibleF2Call {
    VisibleF2Called called{};
    uint8_t argument_count{};
    VisibleF2Ref arguments[1]{};
    VisibleF2Ref result{};
};

inline constexpr VisibleF2Call visible_f2_calls[] = {
    {visible_f2_calls_find, 0, {}, {-1, 0}},
    {visible_f2_calls_find, 0, {}, {visible_f2_menu, 0}},
    {visible_f2_calls_find, 0, {}, {visible_f2_menu, 0}},
    {visible_f2_calls_find, 0, {}, {visible_f2_menu, 0}},
    {visible_f2_calls_find, 0, {}, {visible_f2_menu, 0}},
    {visible_f2_calls_find, 0, {}, {visible_f2_menu, 0}},
    {visible_f2_calls_find, 0, {}, {visible_f2_menu, 0}},
};
// End of reference cases tqjsnxmrnh.

// Reference cases, generated: set qtjrrrsnxv, 1 case. Do not edit by hand.
enum EmptyLeadersBuffer : int8_t { empty_leaders_object };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EmptyLeadersRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EmptyLeadersCase {
    EmptyLeadersRef self{};
    uint32_t object_count{};
    uint32_t object_root{};
    EmptyLeadersRef result{};
    /// Index into empty_leaders_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into empty_leaders_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EmptyLeadersCase empty_leaders_cases[] = {
    {{empty_leaders_object, 0}, 31337u, 12u, {empty_leaders_object, 0}, 0, 3, 0, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EmptyLeadersChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EmptyLeadersChange empty_leaders_changes[] = {
    {empty_leaders_object, 0, 0x00},
    {empty_leaders_object, 44, 0x00},
    {empty_leaders_object, 45, 0x00},
};

enum EmptyLeadersCalled : uint8_t {
    empty_leaders_calls_open,
    empty_leaders_calls_close,
    empty_leaders_calls_available
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EmptyLeadersCall {
    EmptyLeadersCalled called{};
    uint8_t argument_count{};
    EmptyLeadersRef arguments[2]{};
    EmptyLeadersRef result{};
};

inline constexpr EmptyLeadersCall empty_leaders_calls[] = {
    {empty_leaders_calls_open, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {empty_leaders_calls_available, 2, {{-1, 73}, {-1, 0}}, {-1, 0}},
    {empty_leaders_calls_close, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases qtjrrrsnxv.

/// Reads the calls belonging to one case.
template <class Case, class Call, size_t N>
auto calls(const Case& c, const Call (&all)[N]) {
    return std::span<const Call>(all).subspan(c.first_call, c.call_count);
}

/// Reads just the changed bytes of a case.
template <class Case, class Change, size_t N>
auto changes(const Case& c, const Change (&all)[N]) {
    return std::span<const Change>(all).subspan(c.first_change, c.change_count);
}

/// Applies the changed bytes to a copy of the initial fields.
template <class Record, class Changes>
Record after(Record before, Changes patch, int buffer = 0) {
    auto bytes = std::as_writable_bytes(std::span(&before, 1));
    for (auto entry : patch)
        if (entry.buffer == buffer) {
            OA_CHECK(entry.offset < bytes.size());
            if (entry.offset < bytes.size())
                bytes[entry.offset] = std::byte{entry.value};
        }
    return before;
}

struct Caption {
    KingdomsWindow* target{};
    std::string text{};
    int32_t style{};
};

/// A small desktop. Control references and the vectors of children live in the same store.
struct Fixture {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    KingdomsMatchSettings rules{};
    KingdomsPlayerInfo player{};
    KingdomsUi ui{};
    KingdomsDrawPrefix draw{};
    screens::ScreenMenuState counts{};
    screens::ScreenHooks s{};
    frontend::DialogHooks dialogs{};
    gui::DesktopRecords desk{};
    MenuHooks hooks{};
    Menus menus{*game, rules, counts, s, dialogs, desk, hooks};
    BattleMenu menu{};
    frontend::GameInformation info{};
    frontend::InformationPage page{};
    frontend::OptionsRoot live{};
    frontend::OptionsHooks options{};
    frontend::messages::InterfaceSettings interface{};
    frontend::messages::MusicSettings music{};
    frontend::TextLock text_lock{};
    SaveLoadGame save{};
    LeaderBoard leaders{};
    oa_ref32 leader_widget = 25;
    oa_ref32 widget_stream{};
    oa_ref32 first_name{};
    oa_ref32 guide_child{}, detached_page{};
    int held_cursors{};
    bool empty_stem{};
    bool omit_numbers{};
    uint32_t radar_bytes = 20;
    uint8_t radar_width = 2;
    KingdomsListBox list{};
    KingdomsSingleEdit edit{};
    KingdomsWindow pattern{}, side{}, map{}, clock{}, radar{}, button{}, guide{}, brief{},
        settings{}, row{}, left{}, right{}, control{};
    std::array<int32_t, 2> frames{-1, -1};
    std::map<oa_ref32, void*> records{};
    std::map<oa_ref32, std::string> names{};
    std::map<oa_ref32, std::string> classes{};
    std::map<oa_ref32, std::vector<uint8_t>> blocks{};
    std::array<oa_ref32, 21> cursors{};
    std::vector<oa_ref32> selected_cursors{};
    std::vector<uint32_t> sizes{}, released{};
    std::vector<std::array<int32_t, 4>> holds{};
    std::vector<std::string> paths{}, events{}, reads{};
    std::vector<Caption> captions{};
    std::vector<gui::ListColour> colours{};
    std::vector<uint8_t> pixels{}, file{};
    std::vector<int32_t> added{}, dropped{};
    std::vector<std::streamoff> positions{};
    std::string proposed{}, message{}, saved{}, erased{}, copied{}, folder{}, checked{};
    char scratch[32]{};
    uint32_t next_vector = 1000;
    oa_ref32 next_block = 300;
    uint32_t fail_size{};
    oa_ref32 hold_block = 94, query_result = 94;
    int32_t kind = 3;
    oa_ref32 briefing = 1;
    int locks{}, moves{}, opened{}, filled{}, bound{}, shown{}, resumed{}, cancelled{},
        list_queries{};
    int32_t chooser = -1;
    bool found = true, correct = true, button_present = true, load_ok = true;

    static Fixture& get(void* p) { return *static_cast<Fixture*>(p); }

    void widget(oa_ref32 ref, KingdomsWindow& w, const char* name, const char* type) {
        records[ref] = &w;
        names[ref] = name;
        classes[ref] = type;
        w.name = ref;
        w.state_index = 2;
        w.state_count = 3;
    }

    void children(KingdomsWindow& parent, std::initializer_list<oa_ref32> entries) {
        parent.children_begin = next_vector;
        for (auto ref : entries) {
            auto& bytes = blocks[next_vector];
            bytes.resize(4);
            std::memcpy(bytes.data(), &ref, 4);
            records[next_vector] = bytes.data();
            next_vector += 4;
        }
        parent.children_end = next_vector;
        parent.children_cap = next_vector;
    }

    void load(KingdomsWindow& w) {
        const auto path = paths.back();
        if (path == "guis\\F2MenuMultiPlayer.gui" && button_present)
            children(w, {22});
        if (path == "guis\\GameInformation.gui")
            children(w, {18, 19, 20});
        if (path == "guis\\GameSettings.gui")
            children(w, {10, 11});
        if (path == "guis\\SaveGame.gui" || path == "guis\\LoadGame.gui")
            children(w, {10, 11, 12, 13, 14, 15, 16});
    }

    oa_ref32 allocate(uint32_t size) {
        sizes.push_back(size);
        if (size == fail_size)
            return 0;
        const auto id = size == 8 || size == 4       ? hold_block
                        : size == 153 || size == 297 ? 123u
                                                     : next_block++;
        auto& block = blocks[id];
        block.resize(size);
        records[id] = block.data();
        return id;
    }

    template <class T>
    T& object(oa_ref32 ref) {
        return *static_cast<T*>(records.at(ref));
    }

    Fixture() {
        game->mission = 37;
        menus.ui = &ui;
        menus.banner_calls = 41;
        menus.f2_calls = 42;
        menus.settings_calls = 43;
        menus.diplomacy_calls = 44;
        menus.exit_calls = 45;
        menus.save_calls = 46;
        dialogs.info_calls = 47;
        dialogs.multiplayer_calls = 48;
        dialogs.reject_calls = 49;
        widget(10, pattern, "SettingTemplate", "GroupBox");
        widget(11, list.window, "SettingsListbox", "ListBox");
        widget(12, side, "Side", "Static");
        widget(13, map, "Map", "Static");
        widget(14, clock, "GameTime", "Static");
        widget(15, radar, "RadarView", "Static");
        widget(16, edit.window, "GameName", "SingleEdit");
        widget(17, button, "", "Button");
        widget(18, guide, "PanelPlacementGuide", "GroupBox");
        widget(19, brief, "Briefing", "RadioButton");
        widget(20, settings, "GameSettings", "RadioButton");
        widget(21, menu.dialog.help.window, "F2Menu", "F2Menu");
        widget(22, control, "Control", "Button");
        widget(23, left, "Attribute", "Static");
        widget(24, right, "Setting", "Static");
        widget(25, row, "row", "GroupBox");
        records[26] = &player;
        records[27] = &page;
        records[28] = &interface;
        records[29] = &music;
        records[30] = &frames[0];
        records[34] = &frames[1];
        records[35] = &info;
        records[36] = const_cast<char*>("Old.tak\0Harbor.tak");
        children(row, {23, 24});
        children(info.window, {18, 19, 20});
        records[40] = &guide_child;
        guide.children_begin = 40;
        guide.children_end = 40;
        guide.children_cap = 44;
        guide.width = 500;
        guide.height = 400;
        radar.frame_begin = 30;
        radar.frame_end = 38;
        radar.state_count = 2;
        save.list = 11;
        save.side = 12;
        save.map = 13;
        save.time = 14;
        save.radar = 15;
        save.edit = 16;
        save.names = 36;
        std::memcpy(save.folder, "SavedGames", sizeof "SavedGames");
        desk.store.context = this;
        desk.store.bytes = [](void* p, oa_ref32 ref) {
            return static_cast<uint8_t*>(get(p).records.at(ref));
        };
        desk.store.reference_of = [](void* p, const void* address) -> oa_ref32 {
            for (auto [id, ptr] : get(p).records)
                if (address == ptr)
                    return id;
            OA_CHECK(false);
            return 0;
        };
        desk.store.name_text = [](void* p, oa_ref32 id) { return get(p).names.at(id).data(); };
        desk.store.allocate = [](void* p, uint32_t size) { return get(p).allocate(size); };
        desk.store.release = [](void* p, oa_ref32 id) {
            if (id == get(p).save.names)
                OA_CHECK(get(p).save.dialog.help.window.calls == get(p).menus.save_calls);
            get(p).released.push_back(id);
            get(p).events.push_back("free");
        };
        desk.hooks.context = this;
        desk.hooks.desktop_remove = [](void* p, oa_ref32 ref) { get(p).detached_page = ref; };
        desk.hooks.is_class = [](void* p, oa_ref32 ref, const char* name) {
            auto& f = get(p);
            return f.classes.at(ref) == name && (ref != 21 || f.correct);
        };
        desk.hooks.add_image = [](void* p, int32_t image) { get(p).added.push_back(image); };
        desk.hooks.release_image = [](void* p, int32_t image) { get(p).dropped.push_back(image); };
        s.context = this;
        s.file_size = [](void* p, const char* path) {
            get(p).paths.emplace_back(path);
            return 1u;
        };
        s.take_bytes = [](void* p, uint32_t size) {
            if (size == 4) {
                ++get(p).held_cursors;
                return 0u;
            }
            return 88u;
        };
        s.read_file = [](void*, const char*, oa_ref32, uint32_t, uint32_t) {};
        s.make_stream = [](void*, uint32_t) { return 73u; };
        s.open_stream = [](void*, oa_ref32, oa_ref32, uint32_t, int32_t, int32_t) {};
        s.finish_stream = [](void* p, oa_ref32 stream) {
            OA_CHECK(stream == 73);
            get(p).events.push_back("finish");
        };
        s.destroy_stream = [](void*, oa_ref32, int32_t) {};
        s.release_bytes = [](void*, oa_ref32) {};
        s.build_widget = [](void* p, oa_ref32 stream, oa_ref32& slot) {
            auto& f = get(p);
            OA_CHECK(slot == 0);
            f.widget_stream = stream;
            f.events.push_back("widget");
            if (f.leader_widget)
                slot = f.leader_widget;
        };
        s.construct_static = [](void* p, KingdomsWindow&) { get(p).events.push_back("static"); };
        s.prepare_load = [](void* p, oa_ref32 stream, int32_t*) {
            OA_CHECK(stream == 73);
            get(p).events.push_back("prepare");
        };
        s.load_static = [](void* p, KingdomsWindow& w, oa_ref32 stream) {
            OA_CHECK(w.calls == get(p).menus.banner_calls && stream == 73);
            get(p).events.push_back("load");
        };
        s.construct_dialog = [](void* p, KingdomsWindow&) { get(p).events.push_back("construct"); };
        s.construct_panel = s.construct_dialog;
        s.create_brush = [](void*, int32_t, int32_t, int32_t, int32_t) { return 7u; };
        s.release_brush = [](void*, oa_ref32) {};
        s.load_dialog = [](void* p, KingdomsWindow& w, oa_ref32) { get(p).load(w); };
        s.load_panel = s.load_dialog;
        s.find_child = [](void*, KingdomsWindow*, const char*, const char*) -> KingdomsWindow* {
            return nullptr;
        };
        s.set_active = [](void*, KingdomsWindow&, oa_ref32) {};
        s.view_size = [](void*) { return frontend::profiles::ViewSize{800, 600}; };
        s.windows.context = this;
        s.windows.move = [](void* p, KingdomsWindow& w, int32_t x, int32_t y) {
            ++get(p).moves;
            w.left = x;
            w.top = y;
        };
        s.parent_enabled = [](void*, const KingdomsWindow& w) { return w.enabled; };
        s.text_lock = [](void*) { return 5u; };
        s.text_acquire = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 5);
            ++get(p).locks;
            get(p).events.push_back("enter");
        };
        s.text_release = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 5);
            --get(p).locks;
            get(p).events.push_back("leave");
        };
        s.help_caption = [](void*, oa_ref32, oa_ref32, int32_t*) { return ""; };
        s.reserve_text = [](void*, KingdomsStringObject&, uint32_t, int32_t) { return true; };
        s.text_of = [](void* p, const KingdomsStringObject&) { return get(p).scratch; };
        s.release_caption = [](void*, const char*) {};
        s.clear_caption = [](void*, KingdomsWindow&, int32_t) {};
        s.release_text = [](void*, KingdomsStringObject&) {};
        s.release_dialog = [](void* p, KingdomsWindow&) { get(p).events.push_back("destroy"); };
        s.query_desktop = [](void* p, oa_ref32 ref, int32_t a, int32_t b, int32_t c, int32_t d) {
            auto& f = get(p);
            OA_CHECK(ref == f.hold_block);
            f.holds.push_back({a, b, c, d});
            return f.query_result;
        };
        s.release_desktop = [](void* p, oa_ref32 ref) {
            auto& f = get(p);
            f.released.push_back(ref);
            if (ref == f.menu.held)
                OA_CHECK(f.menu.dialog.help.window.calls == f.menus.f2_calls && !f.menus.f2_open);
            f.events.push_back("detach");
        };
        s.show_cursor = [](void* p) { ++get(p).shown; };
        cursors[19] = 119;
        cursors[20] = 120;
        s.cursors = [](void* p) -> std::span<const oa_ref32> { return get(p).cursors; };
        s.cursor.context = this;
        s.cursor.interface.context = this;
        s.cursor.interface.acquire = [](void* p) -> KingdomsUi& { return get(p).ui; };
        s.cursor.interface.release = [](void*) {};
        s.cursor.acquire = [](void* p) -> KingdomsDrawPrefix& { return get(p).draw; };
        s.cursor.release = [](void*) {};
        s.cursor.drawing = [](void*, KingdomsDrawPrefix&) -> uint8_t { return 1; };
        s.cursor.cursor = [](void*, KingdomsUi&) { return 13; };
        s.cursor.select = [](void* p, oa_ref32 ref) { get(p).selected_cursors.push_back(ref); };
        s.apply_cursor = [](void*, oa_ref32) {};
        s.lookup = [](void*, const char* key) { return key; };
        s.set_caption = [](void* p, KingdomsWindow& w, const char* text, int32_t style) {
            get(p).captions.push_back({&w, text ? text : "", style});
            get(p).events.push_back("caption");
        };
        s.prepare_list = [](void*, KingdomsListBox& l) {
            l.item_count = 0;
            l.selection = -1;
        };
        s.place_row = [](void* p, KingdomsListBox& l, KingdomsWindow& w) {
            OA_CHECK(&w == &get(p).row);
            ++l.item_count;
        };
        menus.selection.layout_slider = [](void*, KingdomsListBox&) {};
        menus.selection.notice_selection = [](void*, KingdomsListBox&) {};
        dialogs.context = this;
        dialogs.mission_kind = [](void* p, uint32_t mission) {
            OA_CHECK(mission == 37);
            return get(p).kind;
        };
        dialogs.find_window = [](void* p, const char* name, const char* type) -> KingdomsWindow* {
            if (name != "F2Menu"sv)
                return nullptr;
            auto& f = get(p);
            OA_CHECK(type == "Dialog"sv && f.locks == 1);
            f.events.push_back("find");
            return f.found ? &f.menu.dialog.help.window : nullptr;
        };
        dialogs.open_briefing =
            [](void* p, screens::HelpPrefix* target, frontend::GameInformation* owner) {
                auto& f = get(p);
                OA_CHECK(f.records.at(123) == target && f.records.at(300) == owner);
                ++f.bound;
                return 123u;
            };
        hooks.context = this;
        hooks.resume = [](void* p) { ++get(p).resumed; };
        hooks.choose_save = [](void* p, int32_t choice) { get(p).chooser = choice; };
        hooks.cancel_command = [](void* p, KingdomsGame& game) {
            OA_CHECK(&game == get(p).game.get());
            ++get(p).cancelled;
        };
        hooks.briefing = [](void* p, oa_ref32 mission) {
            OA_CHECK(mission == 37);
            return get(p).briefing;
        };
        hooks.map_name = [](void*, oa_ref32 mission) {
            OA_CHECK(mission == 37);
            return "Forest";
        };
        hooks.alliances = [](void* p, Diplomacy& d) {
            OA_CHECK(d.dialog.help.window.calls == 44);
            ++get(p).bound;
        };
        hooks.watchers = [](void* p, ControlDialog& d) {
            OA_CHECK(
                d.dialog.help.window.calls == get(p).dialogs.multiplayer_calls &&
                get(p).menus.control_open == 1
            );
            ++get(p).bound;
        };
        hooks.write_row = [](void* p, std::ostream& out, KingdomsWindow& w) {
            OA_CHECK(&w == &get(p).pattern && !w.close);
            out << "row";
        };
        hooks.read_row = [](void* p, std::istream& in) -> KingdomsWindow& {
            auto& f = get(p);
            f.positions.push_back(in.rdbuf()->pubseekoff(0, std::ios::cur, std::ios::in));
            if (!in.fail()) {
                std::string text;
                in >> text;
                OA_CHECK(text == "row");
            }
            return f.row;
        };
        bind_options();
        bind_saves();
    }

    void bind_options() {
        menus.options = &live;
        menus.option_hooks = &options;
        live.interface_options = 28;
        live.music = 29;
        music.enabled = 6;
        options.store.context = this;
        options.store.allocate = [](void*, uint32_t) { return 27u; };
        options.store.bytes = desk.store.bytes;
        options.open_options_file =
            [](frontend::OptionsDialog&, const char* file, int32_t, int32_t, int32_t) {
                OA_CHECK(file == "Options.gui"sv);
            };
        options.prepare_edited = [](frontend::OptionsRoot&) {};
        options.copy_options = [](frontend::OptionsRoot& to, const frontend::OptionsRoot& from) {
            to = from;
        };
        options.make_interface_page = [](oa_ref32 ref,
                                         int32_t,
                                         frontend::OptionsDialog&,
                                         frontend::messages::InterfaceSettings&) { return ref; };
        options.refresh_page = [](KingdomsWindow&) {};
        options.find_child = [](KingdomsWindow&, const char*, const char*) { return 22u; };
    }

    void bind_saves() {
        menus.files.context = this;
        menus.files.read_file = [](void* p, const char* path, bank::ByteImage* out) {
            auto& f = get(p);
            f.reads.emplace_back(path);
            f.events.push_back("read");
            return !f.file.empty() && bank::byte_image_assign(
                                          out, f.file.data(), static_cast<uint32_t>(f.file.size())
                                      );
        };
        menus.brushes.context = this;
        menus.brushes.set_highlight = [](void* p, KingdomsListBox& list, gui::ListColour colour) {
            OA_CHECK(&list == &get(p).list);
            get(p).colours.push_back(colour);
            list.selected_brush = 31;
        };
        menus.brushes.set_focused_highlight =
            [](void* p, KingdomsListBox& list, gui::ListColour colour) {
                OA_CHECK(list.selected_brush == 31);
                get(p).colours.push_back(colour);
                list.row_brush = 32;
            };
        menus.images.context = this;
        menus.images.store_pixels =
            [](void* p, oa_ref32, uint32_t width, uint32_t height, oa_ref32 pixels) {
                auto& f = get(p);
                OA_CHECK(width == 2 && height == 3 && f.locks == 1);
                f.pixels = f.blocks.at(pixels);
                return 78;
            };
        menus.images.claim = [](void*, oa_ref32, int32_t surface, uint32_t flags) {
            OA_CHECK(surface == 78 && flags == 0x812);
            return 79;
        };
        hooks.fill_names = [](void* p, SaveLoadGame& d, std::istream& in) {
            auto& f = get(p);
            f.first_name = d.names;
            ++f.filled;
            f.events.push_back("fill");
            if (!f.paths.empty()) {
                std::string text;
                in >> text;
                OA_CHECK(text == "row");
            }
            d.names = 36;
        };
        hooks.filename = [](void* p, oa_ref32 ref, int32_t index) -> const char* {
            auto& f = get(p);
            ++f.list_queries;
            OA_CHECK(ref == 36);
            return index == 0 ? "Old.tak" : f.empty_stem ? ".tak" : "Harbor.tak";
        };
        hooks.erase = [](void* p, const char* path) { get(p).erased = path; };
        hooks.make_folder = [](void* p, const char* folder) { get(p).folder = folder; };
        hooks.valid_name = [](void* p, const char* name) -> uint8_t {
            get(p).checked = name;
            return name == "Fleet"sv;
        };
        hooks.save_path = [](void*,
                             char (&path)[256],
                             const char* folder,
                             const char* name,
                             const char* extension) {
            std::snprintf(path, 256, "%s\\%s.%s", folder, name, extension);
        };
        hooks.write_summary = [](void* p, const char* path, const char* description, int32_t flag) {
            get(p).saved = path;
            OA_CHECK(description == "No Description"sv && flag == 0);
        };
        hooks.set_name = [](void* p, KingdomsSingleEdit& edit, const char* name) {
            auto& f = get(p);
            OA_CHECK(&edit == &f.edit);
            f.copied = name;
            edit.text.length = static_cast<uint32_t>(f.copied.size());
            f.records[38] = f.copied.data();
            edit.text.characters = 38;
        };
        dialogs.prepare_box = [](void*, frontend::KingdomsMesgBox*, int32_t, int32_t, int32_t) {};
        dialogs.fill_box = [](void* p,
                              frontend::KingdomsMesgBox*,
                              const char* text,
                              int32_t kind,
                              void (*answer)(int32_t)) {
            OA_CHECK(kind == 1 && !answer);
            get(p).message = text;
        };
        dialogs.text_object = [](void* p) { return &get(p).text_lock; };
        dialogs.bind_text = [](void*, frontend::TextLock* lock) { return lock; };
        dialogs.pop_text = [](void*, frontend::TextLock*) {};
        dialogs.read_saved_name = [](void* p, void* source) -> const char* {
            OA_CHECK(source == &get(p).list);
            return get(p).list.selection == 1 ? "Harbor.tak" : "";
        };
        dialogs.compose_saved_name = [](void* p, void* slot, const char* name) {
            OA_CHECK(slot == get(p).records.at(36));
            return name;
        };
        dialogs.load_script = [](void* p, const char* path) {
            auto& f = get(p);
            ++f.opened;
            f.events.push_back("open");
            f.reads.emplace_back(path);
            return f.load_ok ? 77u : 0u;
        };
        dialogs.open_section = [](void*, uint32_t, const char*) { return 1; };
        dialogs.read_text = [](void*, uint32_t, const char*, int32_t) { return "forest"; };
        dialogs.mission_exists = [](void*, uint32_t, const char*) { return 1; };
        dialogs.has_key = [](void*, uint32_t, const char*) { return 0; };
        dialogs.close_battle_window = [](void*) {};
        dialogs.report_load = [](void* p, int32_t value) {
            OA_CHECK(value == static_cast<int32_t>(get(p).load_ok));
        };
        dialogs.abandon_load = [](void*) {};
        dialogs.strings.allocate = [](void*, uint32_t) { return 0u; };
    }

    void make_save(
        int32_t ticks,
        int32_t between,
        bool include = true,
        const char* description = "Kingdoms Saved Game v1",
        bool bad = false
    ) {
        bank::Bank b{};
        OA_CHECK(bank::bank_reset(&b));
        OA_CHECK(!bank::bank_open_account(&b, "Other"));
        OA_CHECK(bank::bank_set_int(&b, "Unused", 5));
        if (include) {
            OA_CHECK(!bank::bank_open_account(&b, "Summary"));
            OA_CHECK(bank::bank_set_text(&b, "Side", "Veruna"));
            OA_CHECK(bank::bank_set_text(&b, "Map", "Vale"));
            if (!omit_numbers) {
                OA_CHECK(bank::bank_set_int(&b, "Game Time", ticks));
                OA_CHECK(bank::bank_set_int(&b, "BetweenMissions", between));
            }
            OA_CHECK(!bank::bank_open_blob_name(&b, "Radar Image"));
            uint8_t bytes[] = {radar_width, 0, 0, 0, 3, 0, 0, 0,  1,  2,
                               3,           4, 5, 6, 7, 8, 9, 10, 11, 12};
            if (bad)
                bytes[3] = 255;
            OA_CHECK(bank::bank_blob_write(&b, bytes, radar_bytes) == radar_bytes);
        }
        bank::ByteImage out{};
        OA_CHECK(bank::bank_write_image(&b, description, false, &out, data::persist::bank_layout));
        if (out.data)
            file.assign(out.data, out.data + out.size);
        bank::byte_image_free(&out);
        bank::bank_destroy(&b);
    }
};

/// Compares the four desktop options in their call order.
void check_hold(const Fixture& f, const auto& call) {
    OA_CHECK(f.holds.size() == 1);
    if (f.holds.empty())
        return;
    for (size_t i = 0; i < 4; ++i)
        OA_CHECK(f.holds[0][i] == call.arguments[i + 1].offset);
}

void check_dialogs() {
    for (const auto& c : banner_cases) {
        Fixture f;
        KingdomsStatic w{};
        const auto expected = after(w, changes(c, banner_changes));
        f.menus.banner_calls = expected.calls;
        OA_CHECK(&ui_open_paused_banner(w, f.menus) == &w);
        OA_CHECK(w.calls == expected.calls);
        OA_CHECK(f.paths.front() == "guis\\PausedText.gui");
        OA_CHECK((f.events == std::vector<std::string>{"static", "prepare", "load", "finish"}));
        OA_CHECK(calls(c, banner_calls)[3].arguments[1].offset == 73);
    }
    for (const auto& c : leaders_cases) {
        Fixture f;
        auto& board = f.leaders;
        board.root = 12;
        board.count = c.object_count;
        const auto expected = after(board, changes(c, leaders_changes));
        OA_CHECK(&ui_open_leaderboard(board, f.menus) == &board);
        OA_CHECK(board.count == expected.count && board.root == 25);
        OA_CHECK(f.widget_stream == 73);
        OA_CHECK((f.events == std::vector<std::string>{"widget", "finish"}));
        OA_CHECK(
            f.paths.size() == calls(c, leaders_calls).size() &&
            f.paths.front() == "guis\\LeaderBoard.gui"
        );
    }
    for (const auto& c : empty_leaders_cases) {
        Fixture f;
        auto& board = f.leaders;
        board.root = c.object_root;
        board.count = c.object_count;
        const auto expected = after(board, changes(c, empty_leaders_changes));
        const auto sequence = calls(c, empty_leaders_calls);
        f.leader_widget = static_cast<oa_ref32>(sequence[1].result.offset);
        OA_CHECK(&ui_open_leaderboard(board, f.menus) == &board);
        OA_CHECK(board.root == expected.root && board.count == expected.count);
        OA_CHECK(f.paths == std::vector<std::string>{"guis\\LeaderBoard.gui"});
        OA_CHECK(f.widget_stream == sequence[1].arguments[0].offset);
        OA_CHECK((f.events == std::vector<std::string>{"widget", "finish"}));
    }
    for (const auto& c : diplomacy_cases) {
        Fixture f;
        Diplomacy d{};
        auto expected = after(d, changes(c, diplomacy_changes));
        const auto sequence = calls(c, diplomacy_calls);
        f.fail_size = sequence[1].result.offset ? 0 : 8;
        OA_CHECK(&ui_open_diplomacy(d, f.menus) == &d);
        OA_CHECK(f.paths.front() == "guis\\Diplomacy.gui" && f.bound == 1);
        OA_CHECK(d.held == expected.held && d.dialog.help.window.calls == 44);
        OA_CHECK(d.dialog.count_when_open == sequence[0].arguments[2].offset);
        OA_CHECK(d.dialog.place_when_open == sequence[0].arguments[3].offset);
        OA_CHECK(d.dialog.dismiss_on_close == sequence[0].arguments[4].offset);
        OA_CHECK(f.sizes.front() == sequence[1].arguments[0].offset);
        if (d.held)
            check_hold(f, sequence[2]);
        else
            OA_CHECK(f.holds.empty());
    }
    for (const auto& c : control_cases) {
        Fixture f;
        ControlDialog d{};
        const auto expected = after(d, changes(c, control_changes));
        f.dialogs.multiplayer_calls = expected.dialog.help.window.calls;
        f.menus.control_open = c.opened;
        OA_CHECK(&ui_open_multiplayer_control(d, f.menus) == &d);
        OA_CHECK(f.menus.control_open == c.opened_after && f.bound == 1);
        OA_CHECK(f.paths.front() == "guis\\MultiPlayerControl.gui");
        OA_CHECK(
            d.dialog.help.window.calls == expected.dialog.help.window.calls &&
            calls(c, control_calls).back().called == control_calls_bind
        );
    }
    for (const auto& c : leave_cases) {
        Fixture f;
        const auto sequence = calls(c, leave_calls);
        f.kind = static_cast<int32_t>(sequence[1].result.offset);
        f.game->mission = c.game_mission;
        f.fail_size = sequence[3].result.offset ? 0 : 8;
        const auto expected = after(f.menu, changes(c, leave_changes));
        OA_CHECK(&ui_open_exit_menu(f.menu, f.menus) == &f.menu);
        OA_CHECK(
            f.paths.front() ==
            (f.kind == 3 ? "guis\\MultiPlayerExitMenu.gui" : "guis\\SinglePlayerExitMenu.gui")
        );
        OA_CHECK(f.menu.held == expected.held && f.menu.dialog.help.window.calls == 45);
        OA_CHECK(
            f.menu.dialog.count_when_open == 1 && f.menu.dialog.dismiss_on_close == 1 &&
            f.menu.dialog.place_when_open == 1
        );
        if (expected.held)
            check_hold(f, sequence.back());
        else
            OA_CHECK(f.holds.empty());
    }
    for (const auto& c : reject_cases) {
        Fixture f;
        frontend::RejectPlayer d{};
        auto expected = after(d, changes(c, reject_changes));
        const auto sequence = calls(c, reject_calls);
        f.game->match_phase = c.game_phase;
        if (sequence.size() == 3)
            f.fail_size = 4;
        d.owned = 81;
        OA_CHECK(&ui_open_reject_dialogue(d, c.player, f.menus) == &d);
        OA_CHECK(
            d.owned == expected.owned && d.selected == expected.selected && d.window.calls == 49
        );
        OA_CHECK(f.paths.front() == "guis\\Reject.gui");
        OA_CHECK(f.shown == (sequence.size() > 1));
        OA_CHECK(f.sizes.size() == static_cast<size_t>(f.shown));
        if (expected.owned) {
            OA_CHECK(f.selected_cursors.back() == 119 && f.sizes.front() == 4);
            OA_CHECK(f.blocks.at(94)[0] == 13);
        }
    }
}

void check_find() {
    for (const auto& c : find_f2_cases) {
        Fixture f;
        auto sequence = calls(c, find_f2_calls);
        f.found = sequence[2].result.buffer == find_f2_menu;
        f.correct = sequence[3].result.buffer == find_f2_menu;
        OA_CHECK(
            ui_open_f2_dialog(f.menus) == (c.result.buffer == find_f2_menu ? &f.menu : nullptr)
        );
        OA_CHECK((f.events == std::vector<std::string>{"enter", "find", "leave"}) && f.locks == 0);
    }
    for (const auto& c : visible_f2_cases) {
        Fixture f;
        f.found = calls(c, visible_f2_calls).front().result.buffer >= 0;
        f.menu.dialog.help.window.enabled = c.menu_enabled;
        if (c.menu_parent.buffer == visible_f2_owner) {
            f.menu.dialog.help.window.parent = 18;
            f.guide.enabled = c.owner_shown;
        }
        OA_CHECK(ui_f2_menu_enabled(f.menus) == c.result);
    }
    for (const auto& c : hide_f2_cases) {
        Fixture f;
        f.found = calls(c, hide_f2_calls).front().result.buffer >= 0;
        f.menu.dialog.count_when_open = 1;
        f.menu.dialog.help.window.enabled = c.menu_enabled;
        ui_hide_f2_menu(f.menus);
        OA_CHECK(f.menu.dialog.help.window.enabled == 0);
        OA_CHECK(
            f.counts.open_dialogs == -c.menu_enabled && f.counts.counted_dialogs == -c.menu_enabled
        );
    }
    for (const auto& c : show_f2_cases) {
        Fixture f;
        f.found = calls(c, show_f2_calls).front().result.buffer >= 0;
        f.menu.dialog.count_when_open = 1;
        f.menu.dialog.help.window.enabled = c.menu_enabled;
        ui_show_f2_menu(f.menus);
        OA_CHECK(f.menu.dialog.help.window.enabled == static_cast<uint8_t>(f.found));
        OA_CHECK(
            f.counts.open_dialogs == (f.found && !c.menu_enabled) &&
            f.counts.counted_dialogs == f.counts.open_dialogs
        );
    }
    for (const auto& c : close_f2_cases) {
        Fixture f;
        f.found = calls(c, close_f2_calls).front().result.buffer >= 0;
        const auto expected = after(f.menu, changes(c, close_f2_changes));
        ui_close_f2_menu(f.menus);
        OA_CHECK(f.menu.dialog.help.window.close == expected.dialog.help.window.close);
    }
    for (const auto& c : destroy_f2_cases) {
        Fixture f;
        const auto expected = after(f.menu, changes(c, destroy_f2_changes));
        f.menus.f2_calls = expected.dialog.help.window.calls;
        f.menu.held = c.object_child;
        f.menus.f2_open = c.opened;
        ui_destroy_f2_menu(f.menu, f.menus);
        OA_CHECK(f.menus.f2_open == c.opened_after && f.events.back() == "destroy");
        OA_CHECK(f.events.size() == calls(c, destroy_f2_calls).size());
        if (c.object_child) {
            OA_CHECK((f.events == std::vector<std::string>{"detach", "free", "destroy"}));
            OA_CHECK(f.released[0] == c.object_child && f.released[1] == c.object_child);
        }
    }
}

void check_battle() {
    for (const auto& c : open_f2_cases) {
        Fixture f;
        f.kind = static_cast<int32_t>(c.mission_kind);
        f.game->local_seat = c.game_seat;
        auto& seat = f.game->players[c.game_seat];
        seat.occupied = c.game_occupied;
        seat.player_info = 26;
        f.player.host = c.player_host;
        f.control.state_count = static_cast<int32_t>(c.control_count);
        f.control.state_index = static_cast<int32_t>(c.control_state);
        f.menus.restrict_control = c.blocked;
        f.menus.f2_open = c.opened;
        f.menu.held = c.dialog_query;
        f.hold_block = 101;
        f.query_result = 101;
        const auto patch = changes(c, open_f2_changes);
        const auto expected = after(f.menu, patch, open_f2_dialog);
        const auto state = after(f.control, patch, open_f2_control).state_index;
        std::vector<uint32_t> sizes;
        for (const auto& call : calls(c, open_f2_calls)) {
            if (call.called == open_f2_calls_allocate) {
                sizes.push_back(static_cast<uint32_t>(call.arguments[0].offset));
                if (call.result.buffer < 0 && call.result.offset == 0)
                    f.fail_size = sizes.back();
            }
            if (call.called == open_f2_calls_find)
                f.button_present = call.result.buffer >= 0;
        }
        const auto result = ui_open_f2_menu(f.menus);
        OA_CHECK(f.sizes == sizes && f.control.state_index == state);
        OA_CHECK(f.menus.f2_open == (c.opened_written ? c.opened_after : c.opened));
        if (c.result.buffer < 0) {
            OA_CHECK(result == c.result.offset && f.paths.empty() && f.cancelled == 0);
            continue;
        }
        OA_CHECK(result == 300 && f.cancelled == 1);
        const auto& d = f.object<BattleMenu>(result);
        OA_CHECK(d.held == expected.held && d.dialog.help.window.calls == 42);
        OA_CHECK(
            d.dialog.count_when_open == 1 && d.dialog.place_when_open == 1 &&
            d.dialog.dismiss_on_close == 1
        );
        const char* paths[] = {
            "",
            "guis\\F2MenuSinglePlayer.gui",
            "guis\\F2MenuSkirmish.gui",
            "guis\\F2MenuMultiPlayer.gui"
        };
        if (c.mission_kind < 4)
            OA_CHECK(f.paths.size() == 1 && f.paths.front() == paths[c.mission_kind]);
        else
            OA_CHECK(f.paths.empty());
        if (d.held)
            check_hold(f, calls(c, open_f2_calls).back());
    }
    for (const auto& c : pause_click_cases) {
        Fixture f;
        f.names[17] = c.name;
        auto sequence = calls(c, pause_click_calls);
        if (!sequence.empty() && sequence.front().called == pause_click_calls_allocate &&
            !sequence.front().result.offset)
            f.fail_size = static_cast<uint32_t>(sequence.front().arguments[0].offset);
        ui_bind_pause_menu(f.menu, {1, 17}, f.menus);
        OA_CHECK(
            f.menu.dialog.help.window.close ==
            after(BattleMenu{}, changes(c, pause_click_changes)).dialog.help.window.close
        );
        if (sequence.empty()) {
            OA_CHECK(f.sizes.empty() && f.resumed == 0 && f.chooser == -1);
            continue;
        }
        if (sequence.front().called == pause_click_calls_allocate)
            OA_CHECK(!f.sizes.empty() && f.sizes.front() == sequence.front().arguments[0].offset);
        switch (sequence.back().called) {
        case pause_click_calls_control:
            OA_CHECK(f.menus.control_open == 1);
            break;
        case pause_click_calls_diplomacy:
            OA_CHECK(f.bound == 1 && f.paths.front() == "guis\\Diplomacy.gui");
            break;
        case pause_click_calls_save:
            OA_CHECK(f.chooser == sequence.back().arguments[0].offset);
            break;
        case pause_click_calls_options:
            OA_CHECK(f.menus.options_saved == 6);
            break;
        case pause_click_calls_information:
            OA_CHECK(f.menus.info_open == 1);
            break;
        case pause_click_calls_exit:
            OA_CHECK(f.paths.front() == "guis\\MultiPlayerExitMenu.gui");
            break;
        case pause_click_calls_resume:
            OA_CHECK(f.resumed == 1);
            break;
        case pause_click_calls_allocate:
            OA_CHECK(f.paths.empty());
            break;
        }
    }
}

void check_information() {
    for (const auto& c : game_info_cases) {
        Fixture f;
        f.kind = static_cast<int32_t>(c.mission_kind);
        f.game->match_phase = static_cast<int32_t>(c.game_phase);
        f.game->pause_bit = c.game_pause;
        f.briefing = c.mission_brief;
        f.rules.disable_map_script = c.options_disabled;
        f.info.clear_pause = c.dialog_clear;
        f.info.page = c.dialog_page;
        f.info.query = c.dialog_query;
        f.menus.info_open = c.opened;
        f.hold_block = 101;
        f.query_result = 101;
        std::vector<uint32_t> sizes;
        int centers = 0, radios = 0;
        for (const auto& call : calls(c, game_info_calls)) {
            if (call.called == game_info_calls_allocate) {
                sizes.push_back(static_cast<uint32_t>(call.arguments[0].offset));
                if (call.result.buffer < 0 && !call.result.offset)
                    f.fail_size = sizes.back();
            }
            if (call.called == game_info_calls_center)
                ++centers;
            if (call.called == game_info_calls_find)
                ++radios;
        }
        auto& first = radios == 1 ? f.brief : f.settings;
        first.state_index = static_cast<int32_t>(c.control_state);
        first.state_count = static_cast<int32_t>(c.control_count);
        const auto patch = changes(c, game_info_changes);
        const auto expected = after(f.info, patch, game_info_dialog);
        const auto state = after(first, patch, game_info_control).state_index;
        const auto other = after(f.brief, patch, game_info_other).state_index;
        const auto pause = after(*f.game, patch, game_info_game).pause_bit;
        const auto ref = ui_open_game_information(f.menus);
        OA_CHECK(f.sizes == sizes && f.game->pause_bit == pause);
        OA_CHECK(f.menus.info_open == (c.opened_written ? c.opened_after : c.opened));
        if (c.result.buffer < 0) {
            OA_CHECK(ref == c.result.offset && f.paths.empty());
            continue;
        }
        OA_CHECK(ref == 300 && f.paths.front() == "guis\\GameInformation.gui");
        const auto& actual = f.object<frontend::GameInformation>(ref);
        OA_CHECK(actual.window.calls == 47 && actual.query == expected.query);
        OA_CHECK(actual.page == expected.page && actual.clear_pause == expected.clear_pause);
        OA_CHECK(first.state_index == state);
        if (radios == 2)
            OA_CHECK(f.brief.state_index == other);
        OA_CHECK(f.moves == centers + 1);
        OA_CHECK(f.bound == (radios == 1 && expected.page != 0));
        for (const auto& call : calls(c, game_info_calls))
            if (call.called == game_info_calls_query)
                check_hold(f, call);
    }
}

void check_settings() {
    constexpr const char* labels[] = {
        "Fixed",
        "Forest",
        "Line of Sight:",
        "Map Revealed:",
        "Map:",
        "Max Units:",
        "Monarch Expendable:",
        "No",
        "Off",
        "On",
        "Random",
        "Start Locations:",
        "Yes"
    };
    constexpr const char* units[] = {"500", "-2147483648", "2147483647", "0"};
    size_t index = 0;
    for (const auto& c : settings_cases) {
        Fixture f;
        f.kind = static_cast<int32_t>(c.mission_kind);
        f.list.item_count = 3;
        f.rules.monarch_death = c.options_death;
        f.rules.unit_modulus = c.options_modulus;
        f.rules.random_start_locations = c.options_random;
        f.rules.los_on = c.options_los;
        f.rules.mapping_on = c.options_mapping;
        f.guide.left = c.guide_left;
        f.guide.top = c.guide_top;
        // Without a briefing, opening Game Information must show this same
        // mission's settings immediately, including the multiplayer-only rows.
        Fixture shell;
        shell.kind = f.kind;
        shell.rules = f.rules;
        shell.briefing = 0;
        OA_CHECK(ui_open_game_information(shell.menus) == 300);
        OA_CHECK(shell.paths.size() == 2 && shell.paths.back() == "guis\\GameSettings.gui");
        OA_CHECK(shell.bound == 0);
        const auto patch = changes(c, settings_changes);
        const auto expected = after(f.list, patch, settings_list);
        const auto pattern = after(f.pattern, patch, settings_pattern);
        OA_CHECK(&ui_bind_game_settings(f.page, f.info, f.menus) == &f.page);
        OA_CHECK(f.detached_page == 27 && f.guide_child == 27 && f.guide.children_end == 44);
        OA_CHECK(f.page.panel.window.calls == 43 && f.paths.front() == "guis\\GameSettings.gui");
        OA_CHECK(
            f.page.panel.window.parent == 18 && f.page.panel.window.left == 17 &&
            f.page.panel.window.top == 23
        );
        OA_CHECK(
            f.pattern.close == pattern.close && f.list.hide_selection == expected.hide_selection
        );
        size_t column = 0;
        for (const auto& call : calls(c, settings_calls)) {
            if (call.called == settings_calls_load)
                OA_CHECK(f.held_cursors == static_cast<int>(call.arguments[2].offset));
            if (call.called == settings_calls_row) {
                for (size_t i = 1; i <= 2; ++i) {
                    auto arg = call.arguments[i];
                    const char* text =
                        arg.buffer == settings_labels ? labels[arg.offset / 32] : units[index];
                    OA_CHECK(column < f.captions.size() && f.captions[column].text == text);
                    OA_CHECK(column < shell.captions.size() && shell.captions[column].text == text);
                    ++column;
                }
            }
            if (call.called == settings_calls_select)
                OA_CHECK(f.list.selection == call.arguments[1].offset);
        }
        OA_CHECK(
            column == f.captions.size() && f.list.item_count == static_cast<int32_t>(column / 2)
        );
        OA_CHECK(shell.captions.size() == column && shell.list.item_count == f.list.item_count);
        ++index;
    }
    for (const auto& c : setting_row_cases) {
        Fixture f;
        auto& stream = f.menus.setting_rows;
        stream.str("row");
        stream.seekg(2);
        if (c.page_status)
            stream.setstate(c.page_status == 2 ? std::ios::failbit : std::ios::badbit);
        const auto sequence = calls(c, setting_row_calls);
        OA_CHECK(&ui_read_setting_row(f.menus, "Map:", "Forest") == &f.row);
        OA_CHECK(
            f.positions.size() == 1 &&
            f.positions.front() == (sequence.front().called == setting_row_calls_seek ? 0 : 2)
        );
        OA_CHECK(f.captions.size() == 2);
        OA_CHECK(
            f.captions[0].target == &f.left && f.captions[0].text == "Map:" &&
            f.captions[0].style == sequence[sequence.size() - 2].arguments[2].offset
        );
        OA_CHECK(
            f.captions[1].target == &f.right && f.captions[1].text == "Forest" &&
            f.captions[1].style == sequence.back().arguments[2].offset
        );
    }
}

void check_chooser() {
    for (const auto& c : save_list_cases) {
        Fixture f;
        f.names[10] = "GameNameTemplate";
        f.names[11] = "GameList";
        f.save = {};
        f.save.names = c.dialog_names;
        f.save.row_position = c.dialog_position;
        f.save.held = c.dialog_held;
        f.game->match_phase = c.game_phase;
        f.kind = c.mission_kind;
        f.menus.campaign = c.book.buffer >= 0 ? "War" : nullptr;
        f.hold_block = 81;
        f.query_result = 82;
        if (c.mode == 2)
            f.fail_size = 8;
        const auto expected = after(f.pattern, changes(c, save_list_changes), save_list_model);
        const auto dialog = after(f.save, changes(c, save_list_changes), save_list_dialog);
        std::memset(f.save.folder, 0x41, sizeof f.save.folder);
        f.menus.save_calls = dialog.dialog.help.window.calls;
        auto& d = ui_prepare_save_load_list(f.save, c.mode, f.menus);
        OA_CHECK(f.first_name == dialog.names);
        const auto build = calls(c, save_list_calls).front();
        OA_CHECK(d.dialog.count_when_open == build.arguments[1].offset);
        OA_CHECK(d.dialog.place_when_open == build.arguments[2].offset);
        OA_CHECK(d.dialog.dismiss_on_close == build.arguments[3].offset);
        OA_CHECK(
            &d == &f.save && d.dialog.help.window.calls == dialog.dialog.help.window.calls &&
            d.row_position == dialog.row_position
        );
        OA_CHECK(f.pattern.close == expected.close && f.filled == 1 && d.loading == dialog.loading);
        OA_CHECK(std::memcmp(d.folder, dialog.folder, sizeof d.folder) == 0);
        OA_CHECK(f.paths.front() == (c.mode == 1 ? "guis\\LoadGame.gui" : "guis\\SaveGame.gui"));
        OA_CHECK(
            d.list == dialog.list && d.side == dialog.side && d.map == dialog.map &&
            d.time == dialog.time && d.radar == dialog.radar && d.edit == dialog.edit
        );
        OA_CHECK(d.held == dialog.held && f.sizes.size() == (c.game_phase == 3));
        OA_CHECK(f.colours.size() == 2);
        for (const auto& call : calls(c, save_list_calls)) {
            if (call.called == save_list_calls_desktop)
                check_hold(f, call);
            if (call.called == save_list_calls_selected || call.called == save_list_calls_normal) {
                const auto colour = f.colours.at(call.called == save_list_calls_selected ? 0 : 1);
                OA_CHECK(
                    colour.red == call.arguments[1].offset &&
                    colour.green == call.arguments[2].offset
                );
                OA_CHECK(
                    colour.blue == call.arguments[3].offset &&
                    colour.alpha == call.arguments[4].offset
                );
            }
        }
    }
    for (const auto& c : save_destroy_cases) {
        Fixture f;
        f.save.names = static_cast<oa_ref32>(c.dialog_names.offset);
        f.save.held = static_cast<oa_ref32>(c.dialog_query.offset);
        const auto fields = after(f.save, changes(c, save_destroy_changes));
        f.menus.save_calls = fields.dialog.help.window.calls;
        f.menus.save_rows << "prior";
        f.save.destroy(f.menus);
        std::vector<oa_ref32> expected;
        for (const auto& call : calls(c, save_destroy_calls))
            if (call.called == save_destroy_calls_free_names ||
                call.called == save_destroy_calls_detach ||
                call.called == save_destroy_calls_release)
                expected.push_back(static_cast<oa_ref32>(call.arguments[0].offset));
        OA_CHECK(
            f.released == expected && f.menus.save_rows.str().empty() &&
            f.events.back() == "destroy"
        );
    }
    for (const auto& c : save_refresh_cases) {
        Fixture f;
        f.list.item_count = 2;
        f.list.selection = 1;
        f.make_save(30, 1);
        ui_refresh_save_load_list(f.save, f.menus);
        std::vector<std::string> expected;
        for (const auto& step : calls(c, save_refresh_calls)) {
            if (step.called == save_refresh_calls_populate)
                expected.push_back("fill");
            else if (step.called == save_refresh_calls_labels)
                expected.insert(expected.end(), {"read", "caption", "caption", "caption"});
            else if (step.called == save_refresh_calls_radar)
                expected.push_back("read");
        }
        OA_CHECK(f.events == expected && f.radar.state_index == 0);
    }
}

void check_summary() {
    for (const auto& c : save_header_cases) {
        Fixture f;
        const auto sequence = calls(c, save_header_calls);
        bank::BankAccounts accounts{};
        bank::Bank initial{&accounts};
        bank::bank_init(&initial);
        const auto slot =
            after(uint32_t{0xffffffff}, changes(c, save_header_changes), save_header_bank);
        OA_CHECK((initial.accounts == nullptr) == (slot == 0));
        if (sequence[1].result.offset)
            f.make_save(30, 0, sequence.back().result.offset != 0);
        auto b = ui_read_saved_game_header("SavedGames\\Harbor.tak", f.menus.files);
        OA_CHECK(static_cast<bool>(b) == (c.result.buffer == save_header_bank));
        OA_CHECK(f.reads.size() == 1 && f.reads[0] == "SavedGames\\Harbor.tak");
        if (b) {
            OA_CHECK(b->accounts && b->accounts->count == 1 && b->accounts->open == 0);
            OA_CHECK(
                bank::bank_get_int(b.get(), "Game Time", -1) ==
                (sequence.back().result.offset ? 30 : -1)
            );
        }
    }
    Fixture wrong;
    wrong.make_save(30, 0, true, "Other game");
    OA_CHECK(!ui_read_saved_game_header("Wrong.tak", wrong.menus.files));
    constexpr const char* clocks[] = {
        "",
        "",
        "01:00:00",
        "00:59:59",
        "100:43:09",
        "-1:-2:-2",
        "00:00:00",
        "00:00:01",
        "00:00:59",
        "00:01:00"
    };
    size_t i = 0;
    for (const auto& c : save_row_cases) {
        Fixture f;
        f.list.item_count = c.listbox_count;
        f.list.selection = c.listbox_selection;
        const auto sequence = calls(c, save_row_calls);
        for (const auto& call : sequence)
            if (call.called == save_row_calls_number)
                f.make_save(static_cast<int32_t>(call.result.offset), 0);
        ui_format_saved_game_row(f.save, f.menus);
        size_t written = 0;
        for (const auto& call : sequence)
            if (call.called == save_row_calls_caption) {
                auto& caption = f.captions.at(written++);
                const auto id = call.arguments[0].buffer;
                OA_CHECK(
                    caption.target == (id == save_row_side  ? &f.side
                                       : id == save_row_map ? &f.map
                                                            : &f.clock)
                );
                OA_CHECK(caption.style == call.arguments[2].offset);
                OA_CHECK(
                    caption.text == (!c.listbox_count      ? ""
                                     : id == save_row_side ? "Veruna"
                                     : id == save_row_map  ? "Vale"
                                                           : clocks[i])
                );
            }
        OA_CHECK(written == f.captions.size());
        OA_CHECK(f.reads.size() == (c.listbox_count != 0));
        if (c.listbox_count)
            OA_CHECK(
                f.reads.front() ==
                (c.listbox_selection == 0 ? "SavedGames\\Old.tak" : "SavedGames\\Harbor.tak")
            );
        ++i;
    }
}

void check_radar() {
    for (const auto& c : save_radar_cases) {
        Fixture f;
        f.list.item_count = c.listbox_count;
        f.list.selection = c.listbox_selection;
        const auto sequence = calls(c, save_radar_calls);
        int32_t state = 2;
        for (const auto& call : sequence) {
            if (call.called == save_radar_calls_number)
                f.make_save(0, static_cast<int32_t>(call.result.offset));
            if (call.called == save_radar_calls_state)
                state = static_cast<int32_t>(call.arguments[1].offset);
        }
        ui_format_between_missions(f.save, f.menus);
        OA_CHECK(
            f.radar.state_index == state && f.locks == 0 && f.reads.size() == (c.listbox_count != 0)
        );
        if (state == 1) {
            OA_CHECK(f.frames[1] == 79 && f.frames[0] == -1);
            OA_CHECK(f.sizes.size() == 1 && f.sizes[0] == 12 && f.pixels.size() == 12);
            OA_CHECK(f.released.size() == 1 && f.released[0] == 300);
            OA_CHECK(f.added == std::vector<int32_t>{79} && f.dropped == f.added);
            for (const auto& change : changes(c, save_radar_changes))
                if (change.buffer == save_radar_pixels)
                    OA_CHECK(f.pixels.at(change.offset) == change.value);
        } else
            OA_CHECK(f.sizes.empty() && f.added.empty());
    }
    Fixture missing;
    missing.list.item_count = 1;
    missing.omit_numbers = true;
    missing.make_save(0, 0);
    ui_format_saved_game_row(missing.save, missing.menus);
    OA_CHECK(missing.captions.back().text == "00:00:00");
    ui_format_between_missions(missing.save, missing.menus);
    OA_CHECK(missing.radar.state_index == 1 && missing.pixels.size() == 12);
    for (uint32_t count : {3u, 7u, 19u, 20u}) {
        Fixture truncated;
        truncated.list.item_count = 1;
        truncated.radar_bytes = count;
        if (count == 20)
            truncated.radar_width = 0;
        truncated.make_save(0, 0);
        ui_format_between_missions(truncated.save, truncated.menus);
        OA_CHECK(truncated.sizes.empty() && truncated.radar.state_index == 2);
    }
    Fixture f;
    f.list.item_count = 1;
    f.make_save(0, 0, true, "Kingdoms Saved Game v1", true);
    ui_format_between_missions(f.save, f.menus);
    OA_CHECK(f.sizes.empty() && f.radar.state_index == 2);
}

void check_clicks() {
    for (const auto& c : save_click_cases) {
        Fixture f;
        f.names[17] = c.name;
        f.list.item_count = c.listbox_count;
        f.list.selection = c.listbox_selection;
        f.save.loading = c.dialog_loading;
        f.empty_stem = c.name == "GameList"sv && !c.dialog_loading && c.event_kind == 1;
        if (c.dialog_names.buffer < 0)
            f.save.names = 0;
        f.proposed = c.edit_length == 3 ? "A?B" : c.edit_length == 5 ? "Fleet" : "";
        if (c.edit_length == 520)
            f.proposed.assign(c.edit_length, 'A');
        f.records[39] = f.proposed.data();
        f.edit.text.characters = 39;
        f.edit.text.length = c.edit_length;
        const auto sequence = calls(c, save_click_calls);
        const auto patch = changes(c, save_click_changes);
        const auto expected = after(f.save, patch, save_click_dialog);
        int opens = 0, previews = 0;
        for (const auto& call : sequence) {
            if (call.called == save_click_calls_open) {
                ++opens;
                f.load_ok = call.result.offset != 0;
            }
            if (call.called == save_click_calls_labels || call.called == save_click_calls_radar)
                ++previews;
        }
        ui_commit_save_name(f.save, {static_cast<uint32_t>(c.event_kind), 17}, f.menus);
        OA_CHECK(
            f.save.dialog.help.window.close == expected.dialog.help.window.close &&
            f.opened == opens
        );
        OA_CHECK(f.reads.size() == static_cast<size_t>(opens + previews + 2 * f.filled));
        if (opens)
            OA_CHECK(f.events.back() == "open");
        std::string stem;
        for (const auto& change : patch)
            if (change.buffer == save_click_temporary)
                stem += static_cast<char>(change.value);
        OA_CHECK(f.copied == stem);
        for (const auto& call : sequence) {
            if (call.called == save_click_calls_erase)
                OA_CHECK(f.erased == "SavedGames\\Harbor.tak");
            if (call.called == save_click_calls_refresh)
                OA_CHECK(f.filled == 1);
            if (call.called == save_click_calls_message)
                OA_CHECK(
                    f.message ==
                    (c.edit_length ? "ENTER_VALID_FILENAME" : "YOU_MUST_ENTER_A_GAME_NAME")
                );
            if (call.called == save_click_calls_ensure)
                OA_CHECK(f.folder == "SavedGames");
            if (call.called == save_click_calls_copy &&
                call.arguments[1].buffer == save_click_buffer)
                OA_CHECK(f.checked == f.proposed.substr(0, call.arguments[2].offset - 1));
            if (call.called == save_click_calls_write)
                OA_CHECK(f.saved == "SavedGames\\Fleet.tak");
            if (call.called == save_click_calls_set_edit)
                OA_CHECK(f.edit.text.length == call.arguments[3].offset && f.list_queries == 4);
        }
        if (sequence.empty())
            OA_CHECK(
                f.filled == 0 && f.events.empty() && f.erased.empty() && f.message.empty() &&
                f.saved.empty()
            );
    }
}
} // namespace

int main() {
    OA_CHECK(oa::kingdoms::ui::ingame_menus::not_implemented_routines().empty());
    check_dialogs();
    check_find();
    check_battle();
    check_information();
    check_settings();
    check_chooser();
    check_summary();
    check_radar();
    check_clicks();
    return oa::test::check_exit_status();
}
