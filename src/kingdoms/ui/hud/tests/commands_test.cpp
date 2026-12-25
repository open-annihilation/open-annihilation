// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle screen menus, command displays and order dispatch.
#include "oa/base/rand15.hpp"
#include "oa/kingdoms/ui/hud/commands.hpp"
#include "oa/kingdoms/ui/hud/unit_card.hpp"
#include "oa/test/check.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui;
using namespace oa::kingdoms::ui::hud;

// Reference cases, generated: set vspstssrwm, 1 case. Do not edit by hand.
enum ButtonArtBuffer : int8_t { button_art_build };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonArtRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonArtCase {
    ButtonArtRef self{};
    ButtonArtRef result{};
    /// Index into button_art_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into button_art_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ButtonArtCase button_art_cases[] = {
    {{button_art_build, 0}, {button_art_build, 0}, 0, 49, 0, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ButtonArtChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ButtonArtChange button_art_changes[] = {
    {button_art_build, 0, 0x00},  {button_art_build, 1, 0x00},  {button_art_build, 2, 0x00},
    {button_art_build, 3, 0x00},  {button_art_build, 4, 0x00},  {button_art_build, 5, 0x00},
    {button_art_build, 6, 0x00},  {button_art_build, 7, 0x00},  {button_art_build, 8, 0x00},
    {button_art_build, 9, 0x00},  {button_art_build, 10, 0x00}, {button_art_build, 11, 0x00},
    {button_art_build, 16, 0x00}, {button_art_build, 17, 0x00}, {button_art_build, 18, 0x00},
    {button_art_build, 19, 0x00}, {button_art_build, 20, 0x00}, {button_art_build, 21, 0x00},
    {button_art_build, 22, 0x00}, {button_art_build, 23, 0x00}, {button_art_build, 24, 0x00},
    {button_art_build, 25, 0x00}, {button_art_build, 26, 0x00}, {button_art_build, 27, 0x00},
    {button_art_build, 28, 0x01}, {button_art_build, 29, 0x00}, {button_art_build, 30, 0x00},
    {button_art_build, 31, 0x00}, {button_art_build, 32, 0x00}, {button_art_build, 33, 0x00},
    {button_art_build, 34, 0x00}, {button_art_build, 35, 0x00}, {button_art_build, 36, 0x00},
    {button_art_build, 37, 0x00}, {button_art_build, 38, 0x00}, {button_art_build, 39, 0x00},
    {button_art_build, 40, 0x00}, {button_art_build, 41, 0x00}, {button_art_build, 42, 0x00},
    {button_art_build, 43, 0x00}, {button_art_build, 44, 0x00}, {button_art_build, 45, 0x00},
    {button_art_build, 46, 0x00}, {button_art_build, 47, 0x00}, {button_art_build, 48, 0x00},
    {button_art_build, 49, 0x00}, {button_art_build, 50, 0x00}, {button_art_build, 51, 0x00},
    {button_art_build, 52, 0x00},
};

enum ButtonArtCalled : uint8_t { button_art_calls_load };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ButtonArtCall {
    ButtonArtCalled called{};
    uint8_t argument_count{};
    ButtonArtRef arguments[2]{};
    ButtonArtRef result{};
};

inline constexpr ButtonArtCall button_art_calls[] = {
    {button_art_calls_load, 2, {{button_art_build, 29}, {-3, 0}}, {-1, 0}},
};

// End of reference cases vspstssrwm.
// Reference cases, generated: set vnkyytsxgm, 4 cases. Do not edit by hand.
enum EmptyBuildBuffer : int8_t {
    empty_build_build,
    empty_build_tree,
    empty_build_slots,
    empty_build_titles,
    empty_build_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EmptyBuildRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EmptyBuildCase {
    const char* name{};
    EmptyBuildRef self{};
    EmptyBuildRef parent{};
    /// Index into empty_build_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into empty_build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EmptyBuildCase empty_build_cases[] = {
    {"case 0", {empty_build_build, 0}, {-1, 0}, 0, 0, 0, 0},
    {"missing", {empty_build_build, 0}, {empty_build_tree, 0}, 0, 4, 0, 0},
    {"present", {empty_build_build, 0}, {empty_build_tree, 0}, 4, 6, 0, 2},
    {"empty", {empty_build_build, 0}, {empty_build_tree, 0}, 10, 4, 2, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EmptyBuildChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EmptyBuildChange empty_build_changes[] = {
    {empty_build_build, 8, 0x00},
    {empty_build_build, 9, 0x00},
    {empty_build_build, 10, 0x00},
    {empty_build_build, 11, 0x00},
    {empty_build_build, 8, 0x00},
    {empty_build_build, 9, 0x00},
    {empty_build_build, 10, 0x00},
    {empty_build_build, 11, 0x00},
    {empty_build_tree, 141, 0x00},
    {empty_build_tree, 173, 0x04},
    {empty_build_build, 8, 0x00},
    {empty_build_build, 9, 0x00},
    {empty_build_build, 10, 0x00},
    {empty_build_build, 11, 0x00},
};

enum EmptyBuildCalled : uint8_t { empty_build_calls_unlink, empty_build_calls_dispose };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EmptyBuildCall {
    EmptyBuildCalled called{};
    uint8_t argument_count{};
    EmptyBuildRef arguments[2]{};
    EmptyBuildRef result{};
};

inline constexpr EmptyBuildCall empty_build_calls[] = {
    {empty_build_calls_unlink, 1, {{empty_build_tree, 242}}, {-1, 0}},
    {empty_build_calls_dispose, 2, {{empty_build_tree, 242}, {-1, 1}}, {-1, 0}},
};

// End of reference cases vnkyytsxgm.
// Reference cases, generated: set myhwgyjvnw, 3 cases. Do not edit by hand.
enum HideBuildBuffer : int8_t {
    hide_build_build,
    hide_build_tree,
    hide_build_slots,
    hide_build_titles,
    hide_build_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HideBuildRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HideBuildCase {
    const char* name{};
    HideBuildRef self{};
    HideBuildRef parent{};
    /// Index into hide_build_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into hide_build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HideBuildCase hide_build_cases[] = {
    {"case 0", {hide_build_build, 0}, {-1, 0}, 0, 0, 0, 0},
    {"missing", {hide_build_build, 0}, {hide_build_tree, 0}, 0, 8, 0, 1},
    {"present", {hide_build_build, 0}, {hide_build_tree, 0}, 8, 9, 1, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HideBuildChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HideBuildChange hide_build_changes[] = {
    {hide_build_build, 0, 0x40},
    {hide_build_build, 1, 0x00},
    {hide_build_build, 2, 0x00},
    {hide_build_build, 3, 0x00},
    {hide_build_build, 4, 0x30},
    {hide_build_build, 5, 0x00},
    {hide_build_build, 6, 0x00},
    {hide_build_build, 7, 0x00},
    {hide_build_build, 0, 0x4d},
    {hide_build_build, 1, 0x00},
    {hide_build_build, 2, 0x00},
    {hide_build_build, 3, 0x00},
    {hide_build_build, 4, 0x51},
    {hide_build_build, 5, 0x00},
    {hide_build_build, 6, 0x00},
    {hide_build_build, 7, 0x00},
    {hide_build_tree, 141, 0x00},
};

enum HideBuildCalled : uint8_t { hide_build_calls_place };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HideBuildCall {
    HideBuildCalled called{};
    uint8_t argument_count{};
    HideBuildRef arguments[2]{};
    HideBuildRef result{};
};

inline constexpr HideBuildCall hide_build_calls[] = {
    {hide_build_calls_place, 2, {{hide_build_build, 0}, {hide_build_tree, 0}}, {-1, 0}},
    {hide_build_calls_place, 2, {{hide_build_build, 0}, {hide_build_tree, 0}}, {-1, 0}},
};

// End of reference cases myhwgyjvnw.
// Reference cases, generated: set ztphpxvjqk, 3 cases. Do not edit by hand.
enum HideCommandsBuffer : int8_t {
    hide_commands_tree,
    hide_commands_slots,
    hide_commands_titles,
    hide_commands_frames
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HideCommandsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HideCommandsCase {
    const char* name{};
    HideCommandsRef parent{};
    /// Index into hide_commands_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr HideCommandsCase hide_commands_cases[] = {
    {"case 0", {-1, 0}, 0, 0},
    {"missing", {hide_commands_tree, 0}, 0, 0},
    {"case 2", {hide_commands_tree, 0}, 0, 65},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HideCommandsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HideCommandsChange hide_commands_changes[] = {
    {hide_commands_tree, 181, 0x00},  {hide_commands_tree, 262, 0x00},
    {hide_commands_tree, 302, 0x00},  {hide_commands_tree, 383, 0x00},
    {hide_commands_tree, 423, 0x00},  {hide_commands_tree, 504, 0x00},
    {hide_commands_tree, 544, 0x00},  {hide_commands_tree, 625, 0x00},
    {hide_commands_tree, 665, 0x00},  {hide_commands_tree, 746, 0x00},
    {hide_commands_tree, 786, 0x00},  {hide_commands_tree, 867, 0x00},
    {hide_commands_tree, 907, 0x00},  {hide_commands_tree, 988, 0x00},
    {hide_commands_tree, 1028, 0x00}, {hide_commands_tree, 1109, 0x00},
    {hide_commands_tree, 1149, 0x00}, {hide_commands_tree, 1230, 0x00},
    {hide_commands_tree, 1270, 0x00}, {hide_commands_tree, 1351, 0x00},
    {hide_commands_tree, 1391, 0x00}, {hide_commands_tree, 1472, 0x00},
    {hide_commands_tree, 1512, 0x00}, {hide_commands_tree, 1593, 0x00},
    {hide_commands_tree, 1633, 0x00}, {hide_commands_tree, 1714, 0x00},
    {hide_commands_tree, 1754, 0x00}, {hide_commands_tree, 1835, 0x00},
    {hide_commands_tree, 1875, 0x00}, {hide_commands_tree, 1956, 0x00},
    {hide_commands_tree, 1996, 0x00}, {hide_commands_tree, 2077, 0x00},
    {hide_commands_tree, 2117, 0x00}, {hide_commands_tree, 2198, 0x00},
    {hide_commands_tree, 2238, 0x00}, {hide_commands_tree, 2319, 0x00},
    {hide_commands_tree, 2359, 0x00}, {hide_commands_tree, 2440, 0x00},
    {hide_commands_tree, 2480, 0x00}, {hide_commands_tree, 2561, 0x00},
    {hide_commands_tree, 2601, 0x00}, {hide_commands_tree, 2682, 0x00},
    {hide_commands_tree, 2722, 0x00}, {hide_commands_tree, 2803, 0x00},
    {hide_commands_tree, 2843, 0x00}, {hide_commands_tree, 2924, 0x00},
    {hide_commands_tree, 2964, 0x00}, {hide_commands_tree, 3045, 0x00},
    {hide_commands_tree, 3085, 0x00}, {hide_commands_tree, 3166, 0x00},
    {hide_commands_tree, 3206, 0x00}, {hide_commands_tree, 3287, 0x00},
    {hide_commands_tree, 3327, 0x00}, {hide_commands_tree, 3408, 0x00},
    {hide_commands_tree, 3448, 0x00}, {hide_commands_tree, 3529, 0x00},
    {hide_commands_tree, 3569, 0x00}, {hide_commands_tree, 3650, 0x00},
    {hide_commands_tree, 3690, 0x00}, {hide_commands_tree, 3771, 0x00},
    {hide_commands_tree, 3811, 0x00}, {hide_commands_tree, 3892, 0x00},
    {hide_commands_tree, 3932, 0x00}, {hide_commands_tree, 4013, 0x00},
    {hide_commands_tree, 4053, 0x00},
};

// End of reference cases ztphpxvjqk.
// Reference cases, generated: set jmtwyjyyvp, 2 cases. Do not edit by hand.
enum PressCommandBuffer : int8_t { press_command_control, press_command_methods };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PressCommandRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PressCommandCase {
    PressCommandRef target{};
    int32_t control_left{};
    int32_t control_top{};
    /// Index into press_command_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PressCommandCase press_command_cases[] = {
    {{-1, 0}, 0, 0, 0, 0},
    {{press_command_control, 0}, -321, 701, 0, 2},
};

enum PressCommandCalled : uint8_t { press_command_calls_down, press_command_calls_up };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PressCommandCall {
    PressCommandCalled called{};
    uint8_t argument_count{};
    PressCommandRef arguments[2]{};
    PressCommandRef result{};
};

inline constexpr PressCommandCall press_command_calls[] = {
    {press_command_calls_down, 2, {{press_command_control, 0}, {-2, 0}}, {-1, 0}},
    {press_command_calls_up, 2, {{press_command_control, 0}, {-2, 0}}, {-1, 0}},
};

// End of reference cases jmtwyjyyvp.
// Reference cases, generated: set wtxzxnhtjn, 1 case. Do not edit by hand.
enum RemovePairBuffer : int8_t {
    remove_pair_build,
    remove_pair_tree,
    remove_pair_slots,
    remove_pair_titles,
    remove_pair_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RemovePairRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RemovePairCase {
    RemovePairRef self{};
    RemovePairRef parent{};
    /// Index into remove_pair_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into remove_pair_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RemovePairCase remove_pair_cases[] = {
    {{remove_pair_build, 0}, {remove_pair_tree, 0}, 0, 8, 0, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RemovePairChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RemovePairChange remove_pair_changes[] = {
    {remove_pair_build, 8, 0x00},
    {remove_pair_build, 9, 0x00},
    {remove_pair_build, 10, 0x00},
    {remove_pair_build, 11, 0x00},
    {remove_pair_tree, 141, 0x00},
    {remove_pair_tree, 173, 0x04},
    {remove_pair_slots, 4, 0x6b},
    {remove_pair_slots, 5, 0x12},
};

enum RemovePairCalled : uint8_t { remove_pair_calls_detach, remove_pair_calls_dispose };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RemovePairCall {
    RemovePairCalled called{};
    uint8_t argument_count{};
    RemovePairRef arguments[2]{};
    RemovePairRef result{};
};

inline constexpr RemovePairCall remove_pair_calls[] = {
    {remove_pair_calls_detach, 1, {{remove_pair_tree, 242}}, {-1, 0}},
    {remove_pair_calls_dispose, 2, {{remove_pair_tree, 242}, {-1, 1}}, {-1, 0}},
    {remove_pair_calls_detach, 1, {{remove_pair_tree, 363}}, {-1, 0}},
    {remove_pair_calls_dispose, 2, {{remove_pair_tree, 363}, {-1, 1}}, {-1, 0}},
};

// End of reference cases wtxzxnhtjn.
// Reference cases, generated: set jrrxgmmszp, 21 cases. Do not edit by hand.
enum ShortcutBuffer : int8_t {
    shortcut_tree,
    shortcut_slots,
    shortcut_titles,
    shortcut_frames,
    shortcut_word,
    shortcut_game,
    shortcut_summary
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShortcutRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShortcutCase {
    const char* name{};
    ShortcutRef self{};
    ShortcutRef key{};
    int32_t tree_toggle{};
    uint32_t game_flags{};
    ShortcutRef match{};
    /// Index into shortcut_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into shortcut_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ShortcutCase shortcut_cases[] = {
    {"aTTack", {shortcut_summary, 0}, {shortcut_word, 0}, 2, 2050u, {shortcut_game, 0}, 0, 0, 0, 7},
    {"Clear", {shortcut_summary, 0}, {shortcut_word, 0}, 2, 2050u, {shortcut_game, 0}, 0, 0, 7, 7},
    {"Guard", {shortcut_summary, 0}, {shortcut_word, 0}, 2, 2050u, {shortcut_game, 0}, 0, 0, 14, 7},
    {"Heal", {shortcut_summary, 0}, {shortcut_word, 0}, 2, 2050u, {shortcut_game, 0}, 0, 0, 21, 7},
    {"Load", {shortcut_summary, 0}, {shortcut_word, 0}, 2, 2050u, {shortcut_game, 0}, 0, 0, 28, 7},
    {"MoveFight",
     {shortcut_summary, 0},
     {shortcut_word, 0},
     2,
     2050u,
     {shortcut_game, 0},
     0,
     1,
     35,
     7},
    {"Move", {shortcut_summary, 0}, {shortcut_word, 0}, 2, 2050u, {shortcut_game, 0}, 1, 0, 42, 7},
    {"Patrol",
     {shortcut_summary, 0},
     {shortcut_word, 0},
     2,
     2050u,
     {shortcut_game, 0},
     1,
     0,
     49,
     7},
    {"PrimaryWeapon",
     {shortcut_summary, 0},
     {shortcut_word, 0},
     2,
     2050u,
     {shortcut_game, 0},
     1,
     0,
     56,
     7},
    {"Stop", {shortcut_summary, 0}, {shortcut_word, 0}, 2, 2050u, {shortcut_game, 0}, 1, 0, 63, 7},
    {"SecondaryWeapon",
     {shortcut_summary, 0},
     {shortcut_word, 0},
     2,
     2050u,
     {shortcut_game, 0},
     1,
     0,
     70,
     7},
    {"SpecialWeapon",
     {shortcut_summary, 0},
     {shortcut_word, 0},
     2,
     2050u,
     {shortcut_game, 0},
     1,
     0,
     77,
     7},
    {"ToggleCloak",
     {shortcut_summary, 0},
     {shortcut_word, 0},
     2,
     2050u,
     {shortcut_game, 0},
     1,
     0,
     84,
     7},
    {"ToggleGateOpen",
     {shortcut_summary, 0},
     {shortcut_word, 0},
     2,
     2050u,
     {shortcut_game, 0},
     1,
     0,
     91,
     7},
    {"Unload",
     {shortcut_summary, 0},
     {shortcut_word, 0},
     2,
     2050u,
     {shortcut_game, 0},
     1,
     0,
     98,
     7},
    {"Other",
     {shortcut_summary, 0},
     {shortcut_word, 0},
     2,
     2050u,
     {shortcut_game, 0},
     1,
     0,
     105,
     6},
    {"ToggleCloak",
     {shortcut_summary, 0},
     {shortcut_word, 0},
     1,
     2050u,
     {shortcut_game, 0},
     1,
     0,
     111,
     7},
    {"ToggleGateOpen",
     {shortcut_summary, 0},
     {shortcut_word, 0},
     3,
     2050u,
     {shortcut_game, 0},
     1,
     0,
     118,
     7},
    {"ToggleCloak",
     {shortcut_summary, 0},
     {shortcut_word, 0},
     0,
     2050u,
     {shortcut_game, 0},
     1,
     0,
     125,
     6},
    {"ToggleGateOpen",
     {shortcut_summary, 0},
     {shortcut_word, 0},
     0,
     2050u,
     {shortcut_game, 0},
     1,
     0,
     131,
     6},
    {"Attack",
     {shortcut_summary, 0},
     {shortcut_word, 0},
     0,
     2050u,
     {shortcut_game, 0},
     1,
     0,
     137,
     7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShortcutChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ShortcutChange shortcut_changes[] = {
    {shortcut_game, 95796, 0x0c},
};

enum ShortcutCalled : uint8_t {
    shortcut_calls_service,
    shortcut_calls_lock,
    shortcut_calls_find,
    shortcut_calls_cast,
    shortcut_calls_click,
    shortcut_calls_unlock
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShortcutCall {
    ShortcutCalled called{};
    uint8_t argument_count{};
    ShortcutRef arguments[5]{};
    ShortcutRef result{};
};

inline constexpr ShortcutCall shortcut_calls[] = {
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_click, 2, {{shortcut_summary, 0}, {shortcut_tree, 484}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_click, 2, {{shortcut_summary, 0}, {shortcut_tree, 1331}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_click, 2, {{shortcut_summary, 0}, {shortcut_tree, 605}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_click, 2, {{shortcut_summary, 0}, {shortcut_tree, 1210}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_click, 2, {{shortcut_summary, 0}, {shortcut_tree, 968}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_click, 2, {{shortcut_summary, 0}, {shortcut_tree, 242}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_click, 2, {{shortcut_summary, 0}, {shortcut_tree, 242}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_click, 2, {{shortcut_summary, 0}, {shortcut_tree, 363}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_click, 2, {{shortcut_summary, 0}, {shortcut_tree, 3267}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_click, 2, {{shortcut_summary, 0}, {shortcut_tree, 726}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_click, 2, {{shortcut_summary, 0}, {shortcut_tree, 3388}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_click, 2, {{shortcut_summary, 0}, {shortcut_tree, 3509}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_click, 2, {{shortcut_summary, 0}, {shortcut_tree, 3025}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_click, 2, {{shortcut_summary, 0}, {shortcut_tree, 2662}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_click, 2, {{shortcut_summary, 0}, {shortcut_tree, 1089}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_click, 2, {{shortcut_summary, 0}, {shortcut_tree, 3146}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_click, 2, {{shortcut_summary, 0}, {shortcut_tree, 2783}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_lock, 1, {{-1, 0}}, {-1, 0}},
    {shortcut_calls_find, 2, {{-3, 0}, {-3, 0}}, {shortcut_tree, 0}},
    {shortcut_calls_cast,
     5,
     {{shortcut_tree, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {shortcut_tree, 0}},
    {shortcut_calls_click, 2, {{shortcut_summary, 0}, {-1, 0}}, {-1, 0}},
    {shortcut_calls_service, 0, {}, {-1, 0}},
    {shortcut_calls_unlock, 1, {{-1, 0}}, {-1, 0}},
};

// End of reference cases jrrxgmmszp.
// Reference cases, generated: set pnvqmnspqg, 9 cases. Do not edit by hand.
enum ShowCommandsBuffer : int8_t {
    show_commands_tree,
    show_commands_slots,
    show_commands_titles,
    show_commands_frames,
    show_commands_summary,
    show_commands_text
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShowCommandsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShowCommandsCase {
    const char* name{};
    ShowCommandsRef self{};
    ShowCommandsRef parent{};
    uint32_t summary_fire{};
    uint32_t summary_move{};
    uint32_t summary_stance{};
    uint32_t summary_active{};
    uint32_t summary_weapon{};
    uint32_t summary_mask{};
    uint32_t summary_cloak{};
    uint8_t summary_flags[9]{};
    /// Index into show_commands_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into show_commands_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ShowCommandsCase show_commands_cases[] = {
    {"case 0",
     {show_commands_summary, 0},
     {-1, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0,
     0,
     0,
     0},
    {"missing",
     {show_commands_summary, 0},
     {show_commands_tree, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0,
     0,
     0,
     1},
    {"case 2",
     {show_commands_summary, 0},
     {show_commands_tree, 0},
     4u,
     4u,
     4u,
     3u,
     0u,
     7u,
     3u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0,
     41,
     1,
     1},
    {"case 3",
     {show_commands_summary, 0},
     {show_commands_tree, 0},
     1u,
     3u,
     2u,
     1u,
     2u,
     7u,
     0u,
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     41,
     160,
     2,
     26},
    {"case 4",
     {show_commands_summary, 0},
     {show_commands_tree, 0},
     3u,
     0u,
     1u,
     0u,
     1u,
     2u,
     2u,
     {1u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 0u},
     201,
     88,
     28,
     9},
    {"case 5",
     {show_commands_summary, 0},
     {show_commands_tree, 0},
     0u,
     2u,
     0u,
     2u,
     3u,
     0u,
     1u,
     {0u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 0u},
     289,
     57,
     37,
     1},
    {"case 6",
     {show_commands_summary, 0},
     {show_commands_tree, 0},
     2u,
     4u,
     3u,
     3u,
     0u,
     0u,
     0u,
     {0u, 0u, 0u, 1u, 1u, 0u, 0u, 0u, 0u},
     346,
     49,
     38,
     1},
    {"case 7",
     {show_commands_summary, 0},
     {show_commands_tree, 0},
     4u,
     1u,
     4u,
     1u,
     0u,
     0u,
     3u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, 0u},
     395,
     47,
     39,
     1},
    {"bare",
     {show_commands_summary, 0},
     {show_commands_tree, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     442,
     1,
     40,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShowCommandsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ShowCommandsChange show_commands_changes[] = {
    {show_commands_tree, 181, 0x01},   {show_commands_tree, 262, 0x01},
    {show_commands_tree, 302, 0x00},   {show_commands_tree, 383, 0x01},
    {show_commands_tree, 423, 0x00},   {show_commands_tree, 504, 0x01},
    {show_commands_tree, 544, 0x00},   {show_commands_tree, 625, 0x01},
    {show_commands_tree, 665, 0x00},   {show_commands_tree, 746, 0x01},
    {show_commands_tree, 786, 0x00},   {show_commands_tree, 1028, 0x00},
    {show_commands_tree, 1149, 0x00},  {show_commands_tree, 1270, 0x00},
    {show_commands_tree, 1391, 0x00},  {show_commands_tree, 1714, 0x01},
    {show_commands_tree, 1754, 0x00},  {show_commands_tree, 1956, 0x01},
    {show_commands_tree, 1996, 0x00},  {show_commands_tree, 2238, 0x02},
    {show_commands_tree, 2359, 0x02},  {show_commands_tree, 2480, 0x02},
    {show_commands_tree, 2601, 0x00},  {show_commands_tree, 2722, 0x02},
    {show_commands_tree, 2843, 0x02},  {show_commands_tree, 2964, 0x00},
    {show_commands_tree, 3085, 0x02},  {show_commands_tree, 3206, 0x02},
    {show_commands_tree, 3327, 0x02},  {show_commands_tree, 3448, 0x02},
    {show_commands_tree, 3569, 0x02},  {show_commands_tree, 3771, 0x01},
    {show_commands_tree, 3811, 0x00},  {show_commands_tree, 3892, 0x01},
    {show_commands_tree, 3932, 0x00},  {show_commands_tree, 4013, 0x01},
    {show_commands_tree, 4053, 0x00},  {show_commands_tree, 4134, 0x01},
    {show_commands_tree, 4255, 0x01},  {show_commands_tree, 4376, 0x01},
    {show_commands_tree, 4497, 0x01},  {show_commands_tree, 181, 0x01},
    {show_commands_tree, 262, 0x01},   {show_commands_tree, 302, 0x02},
    {show_commands_tree, 383, 0x01},   {show_commands_tree, 423, 0x02},
    {show_commands_tree, 504, 0x01},   {show_commands_tree, 544, 0x02},
    {show_commands_tree, 625, 0x01},   {show_commands_tree, 665, 0x02},
    {show_commands_tree, 746, 0x01},   {show_commands_tree, 786, 0x02},
    {show_commands_tree, 867, 0x01},   {show_commands_tree, 988, 0x01},
    {show_commands_tree, 1028, 0x02},  {show_commands_tree, 1109, 0x01},
    {show_commands_tree, 1149, 0x02},  {show_commands_tree, 1230, 0x01},
    {show_commands_tree, 1270, 0x02},  {show_commands_tree, 1351, 0x01},
    {show_commands_tree, 1391, 0x02},  {show_commands_tree, 1472, 0x01},
    {show_commands_tree, 1593, 0x01},  {show_commands_tree, 1714, 0x01},
    {show_commands_tree, 1754, 0x05},  {show_commands_tree, 1835, 0x01},
    {show_commands_tree, 1956, 0x01},  {show_commands_tree, 1996, 0x03},
    {show_commands_tree, 2077, 0x01},  {show_commands_tree, 2198, 0x01},
    {show_commands_tree, 2238, 0x01},  {show_commands_tree, 2319, 0x01},
    {show_commands_tree, 2359, 0x02},  {show_commands_tree, 2440, 0x01},
    {show_commands_tree, 2480, 0x02},  {show_commands_tree, 2561, 0x01},
    {show_commands_tree, 2601, 0x03},  {show_commands_tree, 2682, 0x01},
    {show_commands_tree, 2722, 0x01},  {show_commands_tree, 2803, 0x01},
    {show_commands_tree, 2843, 0x02},  {show_commands_tree, 2924, 0x01},
    {show_commands_tree, 2964, 0x02},  {show_commands_tree, 3045, 0x01},
    {show_commands_tree, 3085, 0x02},  {show_commands_tree, 3166, 0x01},
    {show_commands_tree, 3206, 0x01},  {show_commands_tree, 3287, 0x01},
    {show_commands_tree, 3327, 0x02},  {show_commands_tree, 3383, 0x63},
    {show_commands_tree, 3384, 0x00},  {show_commands_tree, 3385, 0x00},
    {show_commands_tree, 3386, 0x00},  {show_commands_tree, 3408, 0x01},
    {show_commands_tree, 3448, 0x01},  {show_commands_tree, 3529, 0x01},
    {show_commands_tree, 3569, 0x02},  {show_commands_tree, 3650, 0x01},
    {show_commands_tree, 3771, 0x01},  {show_commands_tree, 3892, 0x01},
    {show_commands_tree, 4013, 0x01},  {show_commands_tree, 4134, 0x01},
    {show_commands_tree, 4255, 0x01},  {show_commands_tree, 4376, 0x01},
    {show_commands_tree, 4497, 0x01},  {show_commands_frames, 0, 0x2a},
    {show_commands_frames, 1, 0x00},   {show_commands_frames, 2, 0x00},
    {show_commands_frames, 3, 0x00},   {show_commands_frames, 4, 0x2b},
    {show_commands_frames, 5, 0x00},   {show_commands_frames, 6, 0x00},
    {show_commands_frames, 7, 0x00},   {show_commands_frames, 8, 0x28},
    {show_commands_frames, 9, 0x00},   {show_commands_frames, 10, 0x00},
    {show_commands_frames, 11, 0x00},  {show_commands_frames, 12, 0x29},
    {show_commands_frames, 13, 0x00},  {show_commands_frames, 14, 0x00},
    {show_commands_frames, 15, 0x00},  {show_commands_frames, 16, 0x2e},
    {show_commands_frames, 17, 0x00},  {show_commands_frames, 18, 0x00},
    {show_commands_frames, 19, 0x00},  {show_commands_frames, 20, 0x2f},
    {show_commands_frames, 21, 0x00},  {show_commands_frames, 22, 0x00},
    {show_commands_frames, 23, 0x00},  {show_commands_frames, 24, 0x2c},
    {show_commands_frames, 25, 0x00},  {show_commands_frames, 26, 0x00},
    {show_commands_frames, 27, 0x00},  {show_commands_frames, 28, 0x2d},
    {show_commands_frames, 29, 0x00},  {show_commands_frames, 30, 0x00},
    {show_commands_frames, 31, 0x00},  {show_commands_frames, 32, 0x32},
    {show_commands_frames, 33, 0x00},  {show_commands_frames, 34, 0x00},
    {show_commands_frames, 35, 0x00},  {show_commands_frames, 36, 0x33},
    {show_commands_frames, 37, 0x00},  {show_commands_frames, 38, 0x00},
    {show_commands_frames, 39, 0x00},  {show_commands_frames, 40, 0x30},
    {show_commands_frames, 41, 0x00},  {show_commands_frames, 42, 0x00},
    {show_commands_frames, 43, 0x00},  {show_commands_frames, 44, 0x31},
    {show_commands_frames, 45, 0x00},  {show_commands_frames, 46, 0x00},
    {show_commands_frames, 47, 0x00},  {show_commands_summary, 42, 0xff},
    {show_commands_summary, 43, 0xff}, {show_commands_summary, 44, 0xff},
    {show_commands_summary, 45, 0xff}, {show_commands_summary, 46, 0xff},
    {show_commands_summary, 47, 0xff}, {show_commands_summary, 48, 0xff},
    {show_commands_summary, 49, 0xff}, {show_commands_summary, 50, 0xff},
    {show_commands_summary, 51, 0xff}, {show_commands_summary, 52, 0xff},
    {show_commands_summary, 53, 0xff}, {show_commands_summary, 54, 0xff},
    {show_commands_summary, 55, 0xff}, {show_commands_summary, 56, 0xff},
    {show_commands_summary, 57, 0xff}, {show_commands_summary, 58, 0xff},
    {show_commands_summary, 59, 0xff}, {show_commands_summary, 60, 0xff},
    {show_commands_summary, 61, 0xff}, {show_commands_summary, 62, 0xff},
    {show_commands_summary, 63, 0xff}, {show_commands_summary, 64, 0xff},
    {show_commands_summary, 65, 0xff}, {show_commands_summary, 66, 0xff},
    {show_commands_summary, 67, 0xff}, {show_commands_summary, 68, 0xff},
    {show_commands_summary, 69, 0xff}, {show_commands_summary, 70, 0xff},
    {show_commands_summary, 71, 0xff}, {show_commands_summary, 72, 0xff},
    {show_commands_summary, 73, 0xff}, {show_commands_summary, 74, 0xff},
    {show_commands_summary, 75, 0xff}, {show_commands_summary, 76, 0xff},
    {show_commands_summary, 77, 0xff}, {show_commands_summary, 78, 0xff},
    {show_commands_summary, 79, 0xff}, {show_commands_summary, 80, 0xff},
    {show_commands_summary, 81, 0xff}, {show_commands_summary, 82, 0xff},
    {show_commands_summary, 83, 0xff}, {show_commands_summary, 84, 0xff},
    {show_commands_summary, 85, 0xff}, {show_commands_summary, 86, 0xff},
    {show_commands_summary, 87, 0xff}, {show_commands_summary, 88, 0xff},
    {show_commands_summary, 89, 0xff}, {show_commands_tree, 181, 0x01},
    {show_commands_tree, 262, 0x01},   {show_commands_tree, 302, 0x02},
    {show_commands_tree, 383, 0x01},   {show_commands_tree, 423, 0x02},
    {show_commands_tree, 504, 0x01},   {show_commands_tree, 544, 0x00},
    {show_commands_tree, 625, 0x01},   {show_commands_tree, 665, 0x00},
    {show_commands_tree, 746, 0x01},   {show_commands_tree, 786, 0x02},
    {show_commands_tree, 867, 0x01},   {show_commands_tree, 1028, 0x00},
    {show_commands_tree, 1149, 0x00},  {show_commands_tree, 1230, 0x01},
    {show_commands_tree, 1270, 0x02},  {show_commands_tree, 1391, 0x00},
    {show_commands_tree, 1472, 0x01},  {show_commands_tree, 1714, 0x01},
    {show_commands_tree, 1754, 0x02},  {show_commands_tree, 1835, 0x01},
    {show_commands_tree, 1956, 0x01},  {show_commands_tree, 1996, 0x05},
    {show_commands_tree, 2077, 0x01},  {show_commands_tree, 2198, 0x01},
    {show_commands_tree, 2238, 0x02},  {show_commands_tree, 2319, 0x01},
    {show_commands_tree, 2359, 0x01},  {show_commands_tree, 2440, 0x01},
    {show_commands_tree, 2480, 0x02},  {show_commands_tree, 2561, 0x01},
    {show_commands_tree, 2601, 0x02},  {show_commands_tree, 2682, 0x01},
    {show_commands_tree, 2722, 0x02},  {show_commands_tree, 2803, 0x01},
    {show_commands_tree, 2843, 0x01},  {show_commands_tree, 2924, 0x01},
    {show_commands_tree, 2964, 0x04},  {show_commands_tree, 3045, 0x01},
    {show_commands_tree, 3085, 0x02},  {show_commands_tree, 3166, 0x01},
    {show_commands_tree, 3206, 0x02},  {show_commands_tree, 3327, 0x01},
    {show_commands_tree, 3408, 0x01},  {show_commands_tree, 3448, 0x02},
    {show_commands_tree, 3569, 0x02},  {show_commands_tree, 3650, 0x01},
    {show_commands_tree, 3771, 0x01},  {show_commands_tree, 3811, 0x00},
    {show_commands_tree, 3892, 0x01},  {show_commands_tree, 4013, 0x01},
    {show_commands_tree, 4053, 0x00},  {show_commands_tree, 4134, 0x01},
    {show_commands_tree, 4255, 0x01},  {show_commands_tree, 4376, 0x01},
    {show_commands_tree, 4497, 0x01},  {show_commands_frames, 16, 0x2e},
    {show_commands_frames, 17, 0x00},  {show_commands_frames, 18, 0x00},
    {show_commands_frames, 19, 0x00},  {show_commands_frames, 20, 0x2f},
    {show_commands_frames, 21, 0x00},  {show_commands_frames, 22, 0x00},
    {show_commands_frames, 23, 0x00},  {show_commands_frames, 24, 0x2c},
    {show_commands_frames, 25, 0x00},  {show_commands_frames, 26, 0x00},
    {show_commands_frames, 27, 0x00},  {show_commands_frames, 28, 0x2d},
    {show_commands_frames, 29, 0x00},  {show_commands_frames, 30, 0x00},
    {show_commands_frames, 31, 0x00},  {show_commands_summary, 58, 0xff},
    {show_commands_summary, 59, 0xff}, {show_commands_summary, 60, 0xff},
    {show_commands_summary, 61, 0xff}, {show_commands_summary, 62, 0xff},
    {show_commands_summary, 63, 0xff}, {show_commands_summary, 64, 0xff},
    {show_commands_summary, 65, 0xff}, {show_commands_summary, 66, 0xff},
    {show_commands_summary, 67, 0xff}, {show_commands_summary, 68, 0xff},
    {show_commands_summary, 69, 0xff}, {show_commands_summary, 70, 0xff},
    {show_commands_summary, 71, 0xff}, {show_commands_summary, 72, 0xff},
    {show_commands_summary, 73, 0xff}, {show_commands_tree, 181, 0x01},
    {show_commands_tree, 262, 0x01},   {show_commands_tree, 302, 0x00},
    {show_commands_tree, 383, 0x01},   {show_commands_tree, 423, 0x00},
    {show_commands_tree, 504, 0x01},   {show_commands_tree, 544, 0x02},
    {show_commands_tree, 625, 0x01},   {show_commands_tree, 665, 0x02},
    {show_commands_tree, 746, 0x01},   {show_commands_tree, 786, 0x00},
    {show_commands_tree, 988, 0x01},   {show_commands_tree, 1028, 0x02},
    {show_commands_tree, 1109, 0x01},  {show_commands_tree, 1149, 0x02},
    {show_commands_tree, 1270, 0x00},  {show_commands_tree, 1351, 0x01},
    {show_commands_tree, 1391, 0x02},  {show_commands_tree, 1472, 0x01},
    {show_commands_tree, 1593, 0x01},  {show_commands_tree, 1714, 0x01},
    {show_commands_tree, 1754, 0x04},  {show_commands_tree, 1835, 0x01},
    {show_commands_tree, 1956, 0x01},  {show_commands_tree, 1996, 0x02},
    {show_commands_tree, 2077, 0x01},  {show_commands_tree, 2198, 0x01},
    {show_commands_tree, 2238, 0x02},  {show_commands_tree, 2319, 0x01},
    {show_commands_tree, 2359, 0x02},  {show_commands_tree, 2440, 0x01},
    {show_commands_tree, 2480, 0x01},  {show_commands_tree, 2561, 0x01},
    {show_commands_tree, 2601, 0x04},  {show_commands_tree, 2682, 0x01},
    {show_commands_tree, 2722, 0x02},  {show_commands_tree, 2803, 0x01},
    {show_commands_tree, 2843, 0x02},  {show_commands_tree, 2924, 0x01},
    {show_commands_tree, 2964, 0x03},  {show_commands_tree, 3045, 0x01},
    {show_commands_tree, 3085, 0x01},  {show_commands_tree, 3166, 0x01},
    {show_commands_tree, 3206, 0x02},  {show_commands_tree, 3327, 0x02},
    {show_commands_tree, 3448, 0x02},  {show_commands_tree, 3569, 0x01},
    {show_commands_tree, 3650, 0x01},  {show_commands_tree, 3771, 0x01},
    {show_commands_tree, 3892, 0x01},  {show_commands_tree, 3932, 0x00},
    {show_commands_tree, 4013, 0x01},  {show_commands_tree, 4053, 0x00},
    {show_commands_tree, 4134, 0x01},  {show_commands_tree, 4255, 0x01},
    {show_commands_tree, 4376, 0x01},  {show_commands_tree, 4497, 0x01},
    {show_commands_tree, 181, 0x01},   {show_commands_tree, 262, 0x01},
    {show_commands_tree, 302, 0x00},   {show_commands_tree, 383, 0x01},
    {show_commands_tree, 423, 0x02},   {show_commands_tree, 504, 0x01},
    {show_commands_tree, 544, 0x00},   {show_commands_tree, 625, 0x01},
    {show_commands_tree, 665, 0x02},   {show_commands_tree, 746, 0x01},
    {show_commands_tree, 786, 0x00},   {show_commands_tree, 1028, 0x00},
    {show_commands_tree, 1149, 0x00},  {show_commands_tree, 1270, 0x00},
    {show_commands_tree, 1391, 0x00},  {show_commands_tree, 1714, 0x01},
    {show_commands_tree, 1754, 0x00},  {show_commands_tree, 1956, 0x01},
    {show_commands_tree, 1996, 0x04},  {show_commands_tree, 2077, 0x01},
    {show_commands_tree, 2198, 0x01},  {show_commands_tree, 2238, 0x02},
    {show_commands_tree, 2319, 0x01},  {show_commands_tree, 2359, 0x02},
    {show_commands_tree, 2440, 0x01},  {show_commands_tree, 2480, 0x02},
    {show_commands_tree, 2601, 0x00},  {show_commands_tree, 2722, 0x02},
    {show_commands_tree, 2843, 0x02},  {show_commands_tree, 2924, 0x01},
    {show_commands_tree, 2964, 0x02},  {show_commands_tree, 3045, 0x01},
    {show_commands_tree, 3085, 0x02},  {show_commands_tree, 3166, 0x01},
    {show_commands_tree, 3206, 0x01},  {show_commands_tree, 3327, 0x02},
    {show_commands_tree, 3448, 0x02},  {show_commands_tree, 3569, 0x02},
    {show_commands_tree, 3650, 0x01},  {show_commands_tree, 3771, 0x01},
    {show_commands_tree, 3811, 0x00},  {show_commands_tree, 3892, 0x01},
    {show_commands_tree, 3932, 0x00},  {show_commands_tree, 4013, 0x01},
    {show_commands_tree, 4053, 0x00},  {show_commands_tree, 4134, 0x01},
    {show_commands_tree, 4255, 0x01},  {show_commands_tree, 4376, 0x01},
    {show_commands_tree, 4497, 0x01},  {show_commands_tree, 181, 0x01},
    {show_commands_tree, 262, 0x01},   {show_commands_tree, 302, 0x00},
    {show_commands_tree, 383, 0x01},   {show_commands_tree, 423, 0x00},
    {show_commands_tree, 504, 0x01},   {show_commands_tree, 544, 0x00},
    {show_commands_tree, 625, 0x01},   {show_commands_tree, 665, 0x00},
    {show_commands_tree, 746, 0x01},   {show_commands_tree, 786, 0x00},
    {show_commands_tree, 1028, 0x00},  {show_commands_tree, 1149, 0x00},
    {show_commands_tree, 1270, 0x00},  {show_commands_tree, 1351, 0x01},
    {show_commands_tree, 1391, 0x02},  {show_commands_tree, 1593, 0x01},
    {show_commands_tree, 1714, 0x01},  {show_commands_tree, 1754, 0x03},
    {show_commands_tree, 1835, 0x01},  {show_commands_tree, 1956, 0x01},
    {show_commands_tree, 1996, 0x00},  {show_commands_tree, 2238, 0x02},
    {show_commands_tree, 2359, 0x02},  {show_commands_tree, 2480, 0x02},
    {show_commands_tree, 2561, 0x01},  {show_commands_tree, 2601, 0x03},
    {show_commands_tree, 2682, 0x01},  {show_commands_tree, 2722, 0x01},
    {show_commands_tree, 2803, 0x01},  {show_commands_tree, 2843, 0x02},
    {show_commands_tree, 2964, 0x00},  {show_commands_tree, 3085, 0x02},
    {show_commands_tree, 3206, 0x02},  {show_commands_tree, 3327, 0x02},
    {show_commands_tree, 3448, 0x02},  {show_commands_tree, 3569, 0x02},
    {show_commands_tree, 3650, 0x01},  {show_commands_tree, 3771, 0x01},
    {show_commands_tree, 3892, 0x01},  {show_commands_tree, 3932, 0x00},
    {show_commands_tree, 4013, 0x01},  {show_commands_tree, 4053, 0x00},
    {show_commands_tree, 4134, 0x01},  {show_commands_tree, 4255, 0x01},
    {show_commands_tree, 4376, 0x01},  {show_commands_tree, 4497, 0x01},
    {show_commands_tree, 181, 0x01},
};

enum ShowCommandsCalled : uint8_t {
    show_commands_calls_retain,
    show_commands_calls_release,
    show_commands_calls_help,
    show_commands_calls_finish
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShowCommandsCall {
    ShowCommandsCalled called{};
    uint8_t argument_count{};
    ShowCommandsRef arguments[2]{};
    ShowCommandsRef result{};
};

inline constexpr ShowCommandsCall show_commands_calls[] = {
    {show_commands_calls_finish, 2, {{show_commands_summary, 0}, {show_commands_tree, 0}}, {-1, 0}},
    {show_commands_calls_finish, 2, {{show_commands_summary, 0}, {show_commands_tree, 0}}, {-1, 0}},
    {show_commands_calls_retain, 1, {{-1, 43}}, {-1, 0}},
    {show_commands_calls_retain, 1, {{-1, 40}}, {-1, 0}},
    {show_commands_calls_retain, 1, {{-1, 42}}, {-1, 0}},
    {show_commands_calls_retain, 1, {{-1, 41}}, {-1, 0}},
    {show_commands_calls_help, 2, {{show_commands_text, 0}, {-1, 0}}, {-1, 99}},
    {show_commands_calls_release, 1, {{-1, 40}}, {-1, 0}},
    {show_commands_calls_release, 1, {{-1, 41}}, {-1, 0}},
    {show_commands_calls_release, 1, {{-1, 42}}, {-1, 0}},
    {show_commands_calls_release, 1, {{-1, 43}}, {-1, 0}},
    {show_commands_calls_retain, 1, {{-1, 47}}, {-1, 0}},
    {show_commands_calls_retain, 1, {{-1, 44}}, {-1, 0}},
    {show_commands_calls_retain, 1, {{-1, 46}}, {-1, 0}},
    {show_commands_calls_retain, 1, {{-1, 45}}, {-1, 0}},
    {show_commands_calls_release, 1, {{-1, 44}}, {-1, 0}},
    {show_commands_calls_release, 1, {{-1, 45}}, {-1, 0}},
    {show_commands_calls_release, 1, {{-1, 46}}, {-1, 0}},
    {show_commands_calls_release, 1, {{-1, 47}}, {-1, 0}},
    {show_commands_calls_retain, 1, {{-1, 51}}, {-1, 0}},
    {show_commands_calls_retain, 1, {{-1, 48}}, {-1, 0}},
    {show_commands_calls_retain, 1, {{-1, 50}}, {-1, 0}},
    {show_commands_calls_retain, 1, {{-1, 49}}, {-1, 0}},
    {show_commands_calls_release, 1, {{-1, 48}}, {-1, 0}},
    {show_commands_calls_release, 1, {{-1, 49}}, {-1, 0}},
    {show_commands_calls_release, 1, {{-1, 50}}, {-1, 0}},
    {show_commands_calls_release, 1, {{-1, 51}}, {-1, 0}},
    {show_commands_calls_finish, 2, {{show_commands_summary, 0}, {show_commands_tree, 0}}, {-1, 0}},
    {show_commands_calls_retain, 1, {{-1, 47}}, {-1, 0}},
    {show_commands_calls_retain, 1, {{-1, 44}}, {-1, 0}},
    {show_commands_calls_retain, 1, {{-1, 46}}, {-1, 0}},
    {show_commands_calls_retain, 1, {{-1, 45}}, {-1, 0}},
    {show_commands_calls_release, 1, {{-1, 44}}, {-1, 0}},
    {show_commands_calls_release, 1, {{-1, 45}}, {-1, 0}},
    {show_commands_calls_release, 1, {{-1, 46}}, {-1, 0}},
    {show_commands_calls_release, 1, {{-1, 47}}, {-1, 0}},
    {show_commands_calls_finish, 2, {{show_commands_summary, 0}, {show_commands_tree, 0}}, {-1, 0}},
    {show_commands_calls_finish, 2, {{show_commands_summary, 0}, {show_commands_tree, 0}}, {-1, 0}},
    {show_commands_calls_finish, 2, {{show_commands_summary, 0}, {show_commands_tree, 0}}, {-1, 0}},
    {show_commands_calls_finish, 2, {{show_commands_summary, 0}, {show_commands_tree, 0}}, {-1, 0}},
    {show_commands_calls_finish, 2, {{show_commands_summary, 0}, {show_commands_tree, 0}}, {-1, 0}},
};

// End of reference cases pnvqmnspqg.
/// Checks every byte, including those that should stay unchanged.
template <class T, class Case, class Changes>
void compare_record(
    const T& actual, T expected, const Case& row, const Changes& changes, int buffer
) {
    for (const auto& change : std::span(changes).subspan(row.first_change, row.change_count)) {
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < sizeof(T));
            if (change.offset < sizeof(T))
                reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
    }
    if (std::memcmp(&actual, &expected, sizeof(T)) != 0) {
        for (size_t i = 0; i < sizeof(T); ++i) {
            if (reinterpret_cast<const uint8_t*>(&actual)[i] !=
                reinterpret_cast<const uint8_t*>(&expected)[i]) {
                std::fprintf(
                    stderr,
                    "Buffer %d, case starting at change %u, byte %zu differs (%u, expected %u)\n",
                    buffer,
                    row.first_change,
                    i,
                    reinterpret_cast<const uint8_t*>(&actual)[i],
                    reinterpret_cast<const uint8_t*>(&expected)[i]
                );
                break;
            }
        }
    }
    OA_CHECK(std::memcmp(&actual, &expected, sizeof(T)) == 0);
}

constexpr const char* command_names[] = {"UnitMenu",        "MOVE",
                                         "PATROL",          "ATTACK",
                                         "GUARD",           "STOP",
                                         "STOP_backing",    "LOAD",
                                         "UNLOAD",          "HEAL",
                                         "CLEAR",           "LOAD_backing",
                                         "UNLOAD_backing",  "MOVEORD",
                                         "MOVEORD_backing", "FIREORD",
                                         "FIREORD_backing", "Offensive",
                                         "Defensive",       "Passive",
                                         "ONOFF",           "Active",
                                         "Inactive",        "CLOAK",
                                         "Cloaked",         "Uncloaked",
                                         "PrimaryWeapon",   "SecondaryWeapon",
                                         "SpecialWeapon",   "ONOFFCLOAK_backing",
                                         "RECLAIM",         "REPAIR",
                                         "CAPTURE",         "CrystalBall",
                                         "HELPtext",        "PositiveM",
                                         "NegativeM"};

struct MenuTree {
    static constexpr oa_ref32 windows = 4352, slots = 10240, frames = 11000, text = 12000;
    std::array<KingdomsWindow, std::size(command_names) + 1> tree{};
    std::array<oa_ref32, std::size(command_names)> entries{};
    std::array<std::string, std::size(command_names)> names{};
    std::array<int32_t, 12> pictures{};
    char label[4]{"Ice"};
    CommandUi ui{};
    CommandSummary summary{};
    BuildMenu build{};
    std::string path{};
    std::vector<ShowCommandsCalled> actions{};
    std::vector<int32_t> handles{};
    std::vector<gui::WindowMessage> messages{};
    std::vector<oa_ref32> clicked{};
    std::vector<ShortcutCalled> route{};
    std::vector<EmptyBuildCalled> teardown{};
    unsigned placements{};
    KingdomsUiBlock screen_record{};
    std::vector<std::pair<int32_t, int32_t>> sizes{};

    static MenuTree& get(void* p) { return *static_cast<MenuTree*>(p); }

    MenuTree() {
        ui.context = this;
        ui.store.context = this;
        ui.store.bytes = [](void* p, oa_ref32 ref) {
            auto& t = get(p);
            if (ref == 42)
                return reinterpret_cast<uint8_t*>(&t.screen_record);
            if (ref == text)
                return reinterpret_cast<uint8_t*>(t.label);
            if (ref >= frames)
                return reinterpret_cast<uint8_t*>(t.pictures.data()) + (ref - frames);
            if (ref >= slots)
                return reinterpret_cast<uint8_t*>(t.entries.data()) + (ref - slots);
            return reinterpret_cast<uint8_t*>(t.tree.data()) + (ref - windows);
        };
        ui.store.reference_of = [](void* p, const void* record) -> oa_ref32 {
            auto& t = get(p);
            return windows + static_cast<oa_ref32>(
                                 (static_cast<const KingdomsWindow*>(record) - t.tree.data()) * 121
                             );
        };
        ui.store.name_text = [](void* p, oa_ref32 ref) { return get(p).names.at(ref - 1).data(); };
        ui.hooks.context = this;
        ui.hooks.add_image = [](void* p, int32_t image) {
            get(p).actions.push_back(show_commands_calls_retain);
            get(p).handles.push_back(image);
        };
        ui.hooks.release_image = [](void* p, int32_t image) {
            get(p).actions.push_back(show_commands_calls_release);
            get(p).handles.push_back(image);
        };
        ui.hooks.create_text = [](void* p, const char* value, int32_t style) {
            get(p).actions.push_back(show_commands_calls_help);
            OA_CHECK(std::string_view(value) == "Ice");
            OA_CHECK(style == 0);
            return 99;
        };
        ui.lock = [](void* p) -> oa_ref32 {
            get(p).route.push_back(shortcut_calls_service);
            get(p).route.push_back(shortcut_calls_lock);
            return 0;
        };
        ui.desktop = [](void* p) {
            get(p).route.push_back(shortcut_calls_find);
            get(p).route.push_back(shortcut_calls_cast);
            return &get(p).tree[0];
        };
        ui.unlock = [](void* p) {
            get(p).route.push_back(shortcut_calls_service);
            get(p).route.push_back(shortcut_calls_unlock);
        };
        ui.hooks.handle =
            [](void* p, oa_ref32 target, int32_t code, const gui::WindowMessage* message) {
                OA_CHECK(code == message->code);
                auto& t = get(p);
                if (code == 513)
                    t.route.push_back(shortcut_calls_click);
                t.clicked.push_back(target);
                t.messages.push_back(*message);
                return false;
            };
        tree[0].children_begin = slots;
        tree[0].children_end = slots + 4;
        for (size_t i = 0; i < names.size(); ++i) {
            entries[i] = windows + static_cast<oa_ref32>(121 * (i + 1));
            names[i] = command_names[i];
            auto& w = tree[i + 1];
            w.name = static_cast<oa_ref32>(i + 1);
            w.state_index = 6;
            w.state_count = 7;
            w.help_text = -1;
        }
        tree[1].children_begin = slots + 4;
        tree[1].children_end = slots + static_cast<oa_ref32>(4 * entries.size());
        pictures.fill(-1);
        for (uint32_t i = 0; i < 3; ++i)
            tree[27 + i].frame_begin = frames + 16 * i;
    }

    void build_menu(std::string_view name) {
        std::memset(static_cast<void*>(&build), 0xa5, sizeof(build));
        names[0] = name == "missing" ? "" : "BuildMenu";
        tree[1].width = 77;
        tree[1].height = 81;
        tree[1].enabled = 1;
        tree[1].children_end = slots + (name == "empty" ? 4 : 8);
    }
};

// clang-format off
// Reference cases, generated: set qnhrnrswtk, 6 cases. Do not edit by hand.
enum PlaceButtonsBuffer : int8_t { place_buttons_build, place_buttons_tree, place_buttons_slots };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlaceButtonsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PlaceButtonsCase {
    const char* name{};
    PlaceButtonsRef menu{};
    PlaceButtonsRef parent{};
    int32_t build_size[7]{};
    uint8_t build_up{};
    int32_t tree_left{};
    int32_t tree_top{};
    PlaceButtonsRef tree_start{};
    PlaceButtonsRef tree_stop{};
    PlaceButtonsRef slots_buttons[5]{};
    /// Index into place_buttons_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into place_buttons_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PlaceButtonsCase place_buttons_cases[] = {
    {"no panel", {place_buttons_build, 0}, {-1, 0}, {64, 48, 7, 3, 2, 196, 97}, 1u, 0, 0, {place_buttons_slots, 0}, {place_buttons_slots, 0}, {{place_buttons_tree, 242}, {place_buttons_tree, 363}, {place_buttons_tree, 484}, {place_buttons_tree, 605}, {place_buttons_tree, 726}}, 0, 0, 0, 0},
    {"desktop", {place_buttons_build, 0}, {place_buttons_tree, 0}, {64, 48, 7, 3, 2, 196, 97}, 1u, 0, 0, {place_buttons_slots, 0}, {place_buttons_slots, 0}, {{place_buttons_tree, 242}, {place_buttons_tree, 363}, {place_buttons_tree, 484}, {place_buttons_tree, 605}, {place_buttons_tree, 726}}, 0, 9, 0, 7},
    {"tiny", {place_buttons_build, 0}, {place_buttons_tree, 0}, {64, 48, 7, 3, 2, 196, 97}, 1u, 31, 23, {place_buttons_slots, 0}, {place_buttons_slots, 4}, {{place_buttons_tree, 242}, {place_buttons_tree, 363}, {place_buttons_tree, 484}, {place_buttons_tree, 605}, {place_buttons_tree, 726}}, 9, 13, 7, 5},
    {"usual", {place_buttons_build, 0}, {place_buttons_tree, 0}, {64, 48, 7, 3, 2, 196, 97}, 1u, 512, 432, {place_buttons_slots, 0}, {place_buttons_slots, 12}, {{place_buttons_tree, 242}, {place_buttons_tree, 363}, {place_buttons_tree, 484}, {place_buttons_tree, 605}, {place_buttons_tree, 726}}, 22, 17, 12, 5},
    {"vertical", {place_buttons_build, 0}, {place_buttons_tree, 0}, {64, 48, 7, 3, 2, 196, 97}, 0u, 0, 98, {place_buttons_slots, 0}, {place_buttons_slots, 20}, {{place_buttons_tree, 242}, {place_buttons_tree, 363}, {place_buttons_tree, 484}, {place_buttons_tree, 605}, {place_buttons_tree, 726}}, 39, 10, 17, 6},
    {"no menu", {place_buttons_build, 0}, {place_buttons_tree, 0}, {64, 48, 7, 3, 2, 196, 97}, 0u, 512, 0, {place_buttons_slots, 0}, {place_buttons_slots, 0}, {{place_buttons_tree, 242}, {place_buttons_tree, 363}, {place_buttons_tree, 484}, {place_buttons_tree, 605}, {place_buttons_tree, 726}}, 49, 6, 23, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PlaceButtonsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PlaceButtonsChange place_buttons_changes[] = {
    {place_buttons_build, 8, 0x00},
    {place_buttons_build, 12, 0x0a},
    {place_buttons_build, 16, 0x0a},
    {place_buttons_build, 20, 0x80},
    {place_buttons_build, 21, 0x02},
    {place_buttons_build, 24, 0xe0},
    {place_buttons_build, 25, 0x01},
    {place_buttons_tree, 129, 0xb0},
    {place_buttons_tree, 130, 0x01},
    {place_buttons_build, 8, 0x01},
    {place_buttons_build, 12, 0x01},
    {place_buttons_build, 16, 0x01},
    {place_buttons_build, 20, 0x1f},
    {place_buttons_build, 24, 0x17},
    {place_buttons_tree, 129, 0xb7},
    {place_buttons_tree, 130, 0xff},
    {place_buttons_tree, 131, 0xff},
    {place_buttons_tree, 132, 0xff},
    {place_buttons_tree, 250, 0xe7},
    {place_buttons_tree, 251, 0xff},
    {place_buttons_tree, 252, 0xff},
    {place_buttons_tree, 253, 0xff},
    {place_buttons_build, 8, 0x03},
    {place_buttons_build, 12, 0x08},
    {place_buttons_build, 16, 0x09},
    {place_buttons_build, 20, 0x00},
    {place_buttons_build, 21, 0x02},
    {place_buttons_build, 24, 0xb0},
    {place_buttons_build, 25, 0x01},
    {place_buttons_tree, 129, 0x80},
    {place_buttons_tree, 130, 0x01},
    {place_buttons_tree, 250, 0x80},
    {place_buttons_tree, 251, 0x01},
    {place_buttons_tree, 367, 0x40},
    {place_buttons_tree, 371, 0x80},
    {place_buttons_tree, 372, 0x01},
    {place_buttons_tree, 488, 0x80},
    {place_buttons_tree, 492, 0x80},
    {place_buttons_tree, 493, 0x01},
    {place_buttons_build, 8, 0x05},
    {place_buttons_build, 12, 0x0a},
    {place_buttons_build, 20, 0x80},
    {place_buttons_build, 21, 0x02},
    {place_buttons_build, 24, 0x62},
    {place_buttons_tree, 371, 0x30},
    {place_buttons_tree, 488, 0x40},
    {place_buttons_tree, 609, 0x40},
    {place_buttons_tree, 613, 0x30},
    {place_buttons_tree, 730, 0x80},
    {place_buttons_build, 12, 0x08},
    {place_buttons_build, 16, 0x0a},
    {place_buttons_build, 20, 0x00},
    {place_buttons_build, 21, 0x02},
    {place_buttons_build, 24, 0xe0},
    {place_buttons_build, 25, 0x01},
};
enum PlaceButtonsCalled : uint8_t { place_buttons_calls_find, place_buttons_calls_width, place_buttons_calls_height, place_buttons_calls_screen_x, place_buttons_calls_screen_y };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PlaceButtonsCall {
    PlaceButtonsCalled called{};
    uint8_t argument_count{};
    PlaceButtonsRef arguments[3]{};
    PlaceButtonsRef result{};
};
inline constexpr PlaceButtonsCall place_buttons_calls[] = {
    {place_buttons_calls_find, 3, {{place_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {place_buttons_calls_screen_x, 0, {}, {-1, 640}},
    {place_buttons_calls_find, 3, {{place_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {place_buttons_calls_screen_y, 0, {}, {-1, 480}},
    {place_buttons_calls_find, 3, {{place_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {place_buttons_tree, 121}},
    {place_buttons_calls_width, 2, {{place_buttons_tree, 121}, {-1, 0}}, {-1, 0}},
    {place_buttons_calls_height, 2, {{place_buttons_tree, 121}, {-1, 48}}, {-1, 0}},
    {place_buttons_calls_find, 3, {{place_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {place_buttons_tree, 847}},
    {place_buttons_calls_find, 3, {{place_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {place_buttons_tree, 968}},
    {place_buttons_calls_find, 3, {{place_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {place_buttons_tree, 121}},
    {place_buttons_calls_width, 2, {{place_buttons_tree, 121}, {-1, 64}}, {-1, 0}},
    {place_buttons_calls_height, 2, {{place_buttons_tree, 121}, {-1, 96}}, {-1, 0}},
    {place_buttons_calls_find, 3, {{place_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {place_buttons_tree, 847}},
    {place_buttons_calls_find, 3, {{place_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {place_buttons_tree, 968}},
    {place_buttons_calls_find, 3, {{place_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {place_buttons_tree, 121}},
    {place_buttons_calls_width, 2, {{place_buttons_tree, 121}, {-1, 192}}, {-1, 0}},
    {place_buttons_calls_height, 2, {{place_buttons_tree, 121}, {-1, 48}}, {-1, 0}},
    {place_buttons_calls_find, 3, {{place_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {place_buttons_calls_screen_x, 0, {}, {-1, 640}},
    {place_buttons_calls_find, 3, {{place_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {place_buttons_tree, 968}},
    {place_buttons_calls_find, 3, {{place_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {place_buttons_tree, 121}},
    {place_buttons_calls_width, 2, {{place_buttons_tree, 121}, {-1, 192}}, {-1, 0}},
    {place_buttons_calls_height, 2, {{place_buttons_tree, 121}, {-1, 96}}, {-1, 0}},
    {place_buttons_calls_find, 3, {{place_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {place_buttons_tree, 847}},
    {place_buttons_calls_find, 3, {{place_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {place_buttons_calls_screen_y, 0, {}, {-1, 480}},
    {place_buttons_calls_find, 3, {{place_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases qnhrnrswtk.
// Reference cases, generated: set qsvgksqjtx, 8 cases. Do not edit by hand.
enum OpenButtonsBuffer : int8_t { open_buttons_build, open_buttons_tree, open_buttons_slots };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenButtonsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OpenButtonsCase {
    const char* name{};
    OpenButtonsRef menu{};
    OpenButtonsRef parent{};
    int32_t build_size[7]{};
    uint8_t build_up{};
    int32_t tree_left{};
    int32_t tree_top{};
    OpenButtonsRef tree_start{};
    OpenButtonsRef tree_stop{};
    OpenButtonsRef slots_buttons[5]{};
    /// Index into open_buttons_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_buttons_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OpenButtonsCase open_buttons_cases[] = {
    {"missing", {open_buttons_build, 0}, {open_buttons_tree, 0}, {64, 48, 7, 3, 2, 196, 97}, 1u, 0, 0, {open_buttons_slots, 0}, {open_buttons_slots, 0}, {{open_buttons_tree, 242}, {open_buttons_tree, 363}, {open_buttons_tree, 484}, {open_buttons_tree, 605}, {open_buttons_tree, 726}}, 0, 0, 0, 1},
    {"empty", {open_buttons_build, 0}, {open_buttons_tree, 0}, {64, 48, 7, 3, 2, 196, 97}, 0u, 0, 0, {open_buttons_slots, 0}, {open_buttons_slots, 0}, {{open_buttons_tree, 242}, {open_buttons_tree, 363}, {open_buttons_tree, 484}, {open_buttons_tree, 605}, {open_buttons_tree, 726}}, 0, 1, 1, 3},
    {"first", {open_buttons_build, 0}, {open_buttons_tree, 0}, {64, 48, 7, 3, 2, 196, 97}, 1u, 0, 0, {open_buttons_slots, 0}, {open_buttons_slots, 4}, {{open_buttons_tree, 242}, {open_buttons_tree, 363}, {open_buttons_tree, 484}, {open_buttons_tree, 605}, {open_buttons_tree, 726}}, 1, 3, 4, 3},
    {"full", {open_buttons_build, 0}, {open_buttons_tree, 0}, {64, 48, 7, 3, 2, 196, 97}, 1u, 0, 0, {open_buttons_slots, 0}, {open_buttons_slots, 12}, {{open_buttons_tree, 242}, {open_buttons_tree, 363}, {open_buttons_tree, 484}, {open_buttons_tree, 605}, {open_buttons_tree, 726}}, 4, 7, 7, 3},
    {"next", {open_buttons_build, 0}, {open_buttons_tree, 0}, {64, 48, 7, 3, 2, 196, 97}, 1u, 0, 0, {open_buttons_slots, 0}, {open_buttons_slots, 20}, {{open_buttons_tree, 242}, {open_buttons_tree, 363}, {open_buttons_tree, 484}, {open_buttons_tree, 605}, {open_buttons_tree, 726}}, 11, 10, 10, 3},
    {"short", {open_buttons_build, 0}, {open_buttons_tree, 0}, {64, 48, 7, 3, 2, 196, 97}, 0u, 0, 0, {open_buttons_slots, 0}, {open_buttons_slots, 4}, {{open_buttons_tree, 242}, {open_buttons_tree, 363}, {open_buttons_tree, 484}, {open_buttons_tree, 605}, {open_buttons_tree, 726}}, 21, 1, 13, 3},
    {"column", {open_buttons_build, 0}, {open_buttons_tree, 0}, {64, 48, 7, 3, 2, 196, 97}, 0u, 0, 0, {open_buttons_slots, 0}, {open_buttons_slots, 8}, {{open_buttons_tree, 242}, {open_buttons_tree, 363}, {open_buttons_tree, 484}, {open_buttons_tree, 605}, {open_buttons_tree, 726}}, 22, 2, 16, 3},
    {"overflow", {open_buttons_build, 0}, {open_buttons_tree, 0}, {64, 48, 7, 3, 2, 196, 97}, 0u, 0, 0, {open_buttons_slots, 0}, {open_buttons_slots, 20}, {{open_buttons_tree, 242}, {open_buttons_tree, 363}, {open_buttons_tree, 484}, {open_buttons_tree, 605}, {open_buttons_tree, 726}}, 24, 6, 19, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpenButtonsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OpenButtonsChange open_buttons_changes[] = {
    {open_buttons_build, 8, 0x00},
    {open_buttons_build, 8, 0x01},
    {open_buttons_tree, 129, 0x31},
    {open_buttons_tree, 250, 0x31},
    {open_buttons_build, 8, 0x03},
    {open_buttons_tree, 129, 0x01},
    {open_buttons_tree, 250, 0x31},
    {open_buttons_tree, 367, 0x40},
    {open_buttons_tree, 371, 0x31},
    {open_buttons_tree, 488, 0x80},
    {open_buttons_tree, 492, 0x31},
    {open_buttons_build, 8, 0x05},
    {open_buttons_tree, 129, 0x01},
    {open_buttons_tree, 250, 0x31},
    {open_buttons_tree, 367, 0x40},
    {open_buttons_tree, 371, 0x31},
    {open_buttons_tree, 488, 0x80},
    {open_buttons_tree, 492, 0x31},
    {open_buttons_tree, 613, 0x01},
    {open_buttons_tree, 730, 0x40},
    {open_buttons_tree, 734, 0x01},
    {open_buttons_build, 8, 0x01},
    {open_buttons_build, 8, 0x02},
    {open_buttons_tree, 371, 0x30},
    {open_buttons_build, 8, 0x05},
    {open_buttons_tree, 371, 0x30},
    {open_buttons_tree, 488, 0x40},
    {open_buttons_tree, 609, 0x40},
    {open_buttons_tree, 613, 0x30},
    {open_buttons_tree, 730, 0x80},
};
enum OpenButtonsCalled : uint8_t { open_buttons_calls_find, open_buttons_calls_width, open_buttons_calls_height, open_buttons_calls_screen_x, open_buttons_calls_screen_y };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenButtonsCall {
    OpenButtonsCalled called{};
    uint8_t argument_count{};
    OpenButtonsRef arguments[3]{};
    OpenButtonsRef result{};
};
inline constexpr OpenButtonsCall open_buttons_calls[] = {
    {open_buttons_calls_find, 3, {{open_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {open_buttons_calls_find, 3, {{open_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {open_buttons_tree, 121}},
    {open_buttons_calls_width, 2, {{open_buttons_tree, 121}, {-1, 64}}, {-1, 0}},
    {open_buttons_calls_height, 2, {{open_buttons_tree, 121}, {-1, 0}}, {-1, 0}},
    {open_buttons_calls_find, 3, {{open_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {open_buttons_tree, 121}},
    {open_buttons_calls_width, 2, {{open_buttons_tree, 121}, {-1, 64}}, {-1, 0}},
    {open_buttons_calls_height, 2, {{open_buttons_tree, 121}, {-1, 48}}, {-1, 0}},
    {open_buttons_calls_find, 3, {{open_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {open_buttons_tree, 121}},
    {open_buttons_calls_width, 2, {{open_buttons_tree, 121}, {-1, 192}}, {-1, 0}},
    {open_buttons_calls_height, 2, {{open_buttons_tree, 121}, {-1, 96}}, {-1, 0}},
    {open_buttons_calls_find, 3, {{open_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {open_buttons_tree, 121}},
    {open_buttons_calls_width, 2, {{open_buttons_tree, 121}, {-1, 192}}, {-1, 0}},
    {open_buttons_calls_height, 2, {{open_buttons_tree, 121}, {-1, 96}}, {-1, 0}},
    {open_buttons_calls_find, 3, {{open_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {open_buttons_tree, 121}},
    {open_buttons_calls_width, 2, {{open_buttons_tree, 121}, {-1, 64}}, {-1, 0}},
    {open_buttons_calls_height, 2, {{open_buttons_tree, 121}, {-1, 48}}, {-1, 0}},
    {open_buttons_calls_find, 3, {{open_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {open_buttons_tree, 121}},
    {open_buttons_calls_width, 2, {{open_buttons_tree, 121}, {-1, 128}}, {-1, 0}},
    {open_buttons_calls_height, 2, {{open_buttons_tree, 121}, {-1, 96}}, {-1, 0}},
    {open_buttons_calls_find, 3, {{open_buttons_tree, 0}, {-3, 0}, {-1, 0}}, {open_buttons_tree, 121}},
    {open_buttons_calls_width, 2, {{open_buttons_tree, 121}, {-1, 192}}, {-1, 0}},
    {open_buttons_calls_height, 2, {{open_buttons_tree, 121}, {-1, 96}}, {-1, 0}},
};
// End of reference cases qsvgksqjtx.
// clang-format on

template <class Case, class Changes, class Calls>
void check_button_layout(
    const Case& row, const Changes& changes, const Calls& calls, int build_buffer, int tree_buffer
) {
    MenuTree t;
    constexpr oa_ref32 screen = 42;
    t.screen_record.leading[2] = 640;
    t.screen_record.leading[3] = 480;
    t.ui.hooks.refresh = [](void* p, oa_ref32 ref) {
        auto& owner = MenuTree::get(p);
        OA_CHECK(ref == MenuTree::windows + sizeof(KingdomsWindow));
        const int32_t width = owner.tree[1].width;
        const int32_t height = owner.tree[1].height;
        owner.sizes.emplace_back(width, height);
    };
    std::memcpy(static_cast<void*>(&t.build), row.build_size, sizeof(row.build_size));
    t.build.bottom_up = row.build_up;
    t.names[0] = std::string_view(row.name) == "missing" || std::string_view(row.name) == "no menu"
                     ? ""
                     : "BuildMenu";
    t.names[6] = row.tree_left ? "UnitMenu" : "";
    t.names[7] = row.tree_top ? "BottomBar" : "";
    t.tree[7].left = row.tree_left;
    t.tree[8].top = row.tree_top;
    t.tree[0].children_end = MenuTree::slots + 12;
    t.entries[1] = t.entries[6];
    t.entries[2] = t.entries[7];
    for (size_t i = 0; i < std::size(row.slots_buttons); ++i)
        t.entries[3 + i] = MenuTree::windows + static_cast<oa_ref32>(row.slots_buttons[i].offset);
    t.tree[1].children_begin = MenuTree::slots + 12;
    t.tree[1].children_end = MenuTree::slots + 12 + static_cast<oa_ref32>(row.tree_stop.offset);
    auto before = t.build;
    auto tree = t.tree;
    if constexpr (std::is_same_v<Case, PlaceButtonsCase>)
        ui_hud_place_unit_menu(
            t.build, row.parent.buffer == tree_buffer ? &t.tree[0] : nullptr, t.ui, screen
        );
    else
        ui_hud_open_build_menu(t.build, t.tree[0], t.ui);
    size_t refreshed = 0;
    for (const auto& call : std::span(calls).subspan(row.first_call, row.call_count)) {
        if (call.argument_count != 2)
            continue;
        OA_CHECK(call.arguments[0].offset == sizeof(KingdomsWindow));
        const auto value = static_cast<int32_t>(call.arguments[1].offset);
        if (refreshed == 0)
            tree[1].width = value;
        else
            tree[1].height = value;
        OA_CHECK(refreshed < t.sizes.size());
        if (refreshed < t.sizes.size()) {
            OA_CHECK(t.sizes[refreshed].first == tree[1].width);
            OA_CHECK(t.sizes[refreshed].second == tree[1].height);
        }
        ++refreshed;
    }
    OA_CHECK(t.sizes.size() == refreshed);
    compare_record(t.build, before, row, changes, build_buffer);
    compare_record(t.tree, tree, row, changes, tree_buffer);
}

// clang-format off
// Reference cases, generated: set qxvxvmwrsz, 7 cases. Do not edit by hand.
enum AppendBuildBuffer : int8_t { append_build_grid, append_build_desktop, append_build_definition, append_build_panel, append_build_button, append_build_methods };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AppendBuildRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AppendBuildCase {
    const char* name{};
    AppendBuildRef arg_grid{};
    AppendBuildRef arg_desktop{};
    AppendBuildRef arg_definition{};
    int32_t grid_cell[2]{};
    AppendBuildRef button_table{};
    /// Index into append_build_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into append_build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AppendBuildCase append_build_cases[] = {
    {"no desktop", {append_build_grid, 0}, {-1, 0}, {append_build_definition, 0}, {64, 48}, {append_build_methods, 0}, 0, 0, 0, 0},
    {"no type", {append_build_grid, 0}, {append_build_desktop, 0}, {-1, 0}, {64, 48}, {append_build_methods, 0}, 0, 0, 0, 0},
    {"missing", {append_build_grid, 0}, {append_build_desktop, 0}, {append_build_definition, 0}, {64, 48}, {append_build_methods, 0}, 0, 0, 0, 1},
    {"photo", {append_build_grid, 0}, {append_build_desktop, 0}, {append_build_definition, 0}, {64, 48}, {append_build_methods, 0}, 0, 2, 1, 16},
    {"archive", {append_build_grid, 0}, {append_build_desktop, 0}, {append_build_definition, 0}, {64, 48}, {append_build_methods, 0}, 2, 2, 17, 13},
    {"default", {append_build_grid, 0}, {append_build_desktop, 0}, {append_build_definition, 0}, {64, 48}, {append_build_methods, 0}, 4, 2, 30, 13},
    {"absent", {append_build_grid, 0}, {append_build_desktop, 0}, {append_build_definition, 0}, {64, 48}, {append_build_methods, 0}, 6, 2, 43, 12},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AppendBuildChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AppendBuildChange append_build_changes[] = {
    {append_build_panel, 20, 0x01},
    {append_build_button, 20, 0x01},
    {append_build_panel, 20, 0x01},
    {append_build_button, 20, 0x01},
    {append_build_panel, 20, 0x01},
    {append_build_button, 20, 0x01},
    {append_build_panel, 20, 0x01},
    {append_build_button, 20, 0x01},
};
enum AppendBuildCalled : uint8_t { append_build_calls_find, append_build_calls_allocate, append_build_calls_make, append_build_calls_create, append_build_calls_cursor, append_build_calls_font, append_build_calls_format, append_build_calls_size, append_build_calls_picture, append_build_calls_frame, append_build_calls_release, append_build_calls_open, append_build_calls_probe, append_build_calls_art, append_build_calls_layout };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AppendBuildCall {
    AppendBuildCalled called{};
    uint8_t argument_count{};
    AppendBuildRef arguments[8]{};
    AppendBuildRef result{};
};
inline constexpr AppendBuildCall append_build_calls[] = {
    {append_build_calls_find, 3, {{append_build_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {append_build_calls_find, 3, {{append_build_desktop, 0}, {-3, 0}, {-1, 0}}, {append_build_panel, 0}},
    {append_build_calls_allocate, 1, {{-1, 125}}, {append_build_button, 0}},
    {append_build_calls_make, 2, {{append_build_button, 0}, {append_build_definition, 0}}, {append_build_button, 0}},
    {append_build_calls_create, 8, {{append_build_button, 0}, {append_build_definition, 32}, {-1, 0}, {-1, 0}, {-1, 64}, {-1, 48}, {append_build_panel, 0}, {-1, 0}}, {-1, 0}},
    {append_build_calls_cursor, 3, {{append_build_button, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {append_build_calls_font, 3, {{append_build_button, 0}, {-3, 0}, {-1, 4294967295}}, {-1, 0}},
    {append_build_calls_format, 3, {{-2, 0}, {-3, 0}, {append_build_definition, 32}}, {-1, 0}},
    {append_build_calls_size, 1, {{-2, 0}}, {-1, 550}},
    {append_build_calls_format, 3, {{-2, 0}, {-3, 0}, {append_build_definition, 32}}, {-1, 0}},
    {append_build_calls_picture, 2, {{-2, 0}, {-1, 18}}, {-1, 17}},
    {append_build_calls_frame, 3, {{append_build_button, 0}, {-1, 0}, {-1, 17}}, {-1, 0}},
    {append_build_calls_frame, 3, {{append_build_button, 0}, {-1, 1}, {-1, 17}}, {-1, 0}},
    {append_build_calls_frame, 3, {{append_build_button, 0}, {-1, 2}, {-1, 17}}, {-1, 0}},
    {append_build_calls_release, 1, {{-1, 17}}, {-1, 0}},
    {append_build_calls_layout, 2, {{append_build_grid, 0}, {append_build_desktop, 0}}, {-1, 0}},
    {append_build_calls_cursor, 3, {{append_build_panel, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {append_build_calls_find, 3, {{append_build_desktop, 0}, {-3, 0}, {-1, 0}}, {append_build_panel, 0}},
    {append_build_calls_allocate, 1, {{-1, 125}}, {append_build_button, 0}},
    {append_build_calls_make, 2, {{append_build_button, 0}, {append_build_definition, 0}}, {append_build_button, 0}},
    {append_build_calls_create, 8, {{append_build_button, 0}, {append_build_definition, 32}, {-1, 0}, {-1, 0}, {-1, 64}, {-1, 48}, {append_build_panel, 0}, {-1, 0}}, {-1, 0}},
    {append_build_calls_cursor, 3, {{append_build_button, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {append_build_calls_font, 3, {{append_build_button, 0}, {-3, 0}, {-1, 4294967295}}, {-1, 0}},
    {append_build_calls_format, 3, {{-2, 0}, {-3, 0}, {append_build_definition, 32}}, {-1, 0}},
    {append_build_calls_size, 1, {{-2, 0}}, {-1, 0}},
    {append_build_calls_open, 2, {{append_build_grid, 29}, {-3, 0}}, {-1, 1}},
    {append_build_calls_probe, 2, {{append_build_grid, 29}, {append_build_definition, 32}}, {-1, 1}},
    {append_build_calls_art, 5, {{append_build_button, 0}, {-3, 0}, {append_build_definition, 32}, {-1, 0}, {-1, 18}}, {-1, 0}},
    {append_build_calls_layout, 2, {{append_build_grid, 0}, {append_build_desktop, 0}}, {-1, 0}},
    {append_build_calls_cursor, 3, {{append_build_panel, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {append_build_calls_find, 3, {{append_build_desktop, 0}, {-3, 0}, {-1, 0}}, {append_build_panel, 0}},
    {append_build_calls_allocate, 1, {{-1, 125}}, {append_build_button, 0}},
    {append_build_calls_make, 2, {{append_build_button, 0}, {append_build_definition, 0}}, {append_build_button, 0}},
    {append_build_calls_create, 8, {{append_build_button, 0}, {append_build_definition, 32}, {-1, 0}, {-1, 0}, {-1, 64}, {-1, 48}, {append_build_panel, 0}, {-1, 0}}, {-1, 0}},
    {append_build_calls_cursor, 3, {{append_build_button, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {append_build_calls_font, 3, {{append_build_button, 0}, {-3, 0}, {-1, 4294967295}}, {-1, 0}},
    {append_build_calls_format, 3, {{-2, 0}, {-3, 0}, {append_build_definition, 32}}, {-1, 0}},
    {append_build_calls_size, 1, {{-2, 0}}, {-1, 0}},
    {append_build_calls_open, 2, {{append_build_grid, 29}, {-3, 0}}, {-1, 1}},
    {append_build_calls_probe, 2, {{append_build_grid, 29}, {append_build_definition, 32}}, {-1, 0}},
    {append_build_calls_art, 5, {{append_build_button, 0}, {-3, 0}, {-3, 0}, {-1, 0}, {-1, 18}}, {-1, 0}},
    {append_build_calls_layout, 2, {{append_build_grid, 0}, {append_build_desktop, 0}}, {-1, 0}},
    {append_build_calls_cursor, 3, {{append_build_panel, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {append_build_calls_find, 3, {{append_build_desktop, 0}, {-3, 0}, {-1, 0}}, {append_build_panel, 0}},
    {append_build_calls_allocate, 1, {{-1, 125}}, {append_build_button, 0}},
    {append_build_calls_make, 2, {{append_build_button, 0}, {append_build_definition, 0}}, {append_build_button, 0}},
    {append_build_calls_create, 8, {{append_build_button, 0}, {append_build_definition, 32}, {-1, 0}, {-1, 0}, {-1, 64}, {-1, 48}, {append_build_panel, 0}, {-1, 0}}, {-1, 0}},
    {append_build_calls_cursor, 3, {{append_build_button, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {append_build_calls_font, 3, {{append_build_button, 0}, {-3, 0}, {-1, 4294967295}}, {-1, 0}},
    {append_build_calls_format, 3, {{-2, 0}, {-3, 0}, {append_build_definition, 32}}, {-1, 0}},
    {append_build_calls_size, 1, {{-2, 0}}, {-1, 0}},
    {append_build_calls_open, 2, {{append_build_grid, 29}, {-3, 0}}, {-1, 0}},
    {append_build_calls_art, 5, {{append_build_button, 0}, {-3, 0}, {-3, 0}, {-1, 0}, {-1, 18}}, {-1, 0}},
    {append_build_calls_layout, 2, {{append_build_grid, 0}, {append_build_desktop, 0}}, {-1, 0}},
    {append_build_calls_cursor, 3, {{append_build_panel, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases qxvxvmwrsz.
// clang-format on

void test_append_build() {
    struct ButtonCase {
        MenuTree tree;
        KingdomsUnitDef type{};
        std::span<const AppendBuildCall> calls;
        std::vector<AppendBuildCalled> seen;
        int refreshes{};

        static ButtonCase& get(void* p) { return *static_cast<ButtonCase*>(p); }

        int32_t reply(AppendBuildCalled kind) {
            seen.push_back(kind);
            for (const auto& call : calls)
                if (call.called == kind)
                    return static_cast<int32_t>(call.result.offset);
            OA_CHECK(false);
            return 0;
        }
    };

    for (const auto& row : append_build_cases) {
        ButtonCase sample{};
        sample.calls = std::span(append_build_calls).subspan(row.first_call, row.call_count);
        auto& t = sample.tree;
        t.names[0] = std::string_view(row.name) == "missing" ? "" : "BuildMenu";
        t.tree[1].children_end = MenuTree::slots + 4;
        t.tree[1].cursor_id = 22;
        t.tree[2].frame_begin = MenuTree::frames;
        t.build.width = row.grid_cell[0];
        t.build.height = row.grid_cell[1];
        t.build.columns = 3;
        t.build.rows = 2;
        std::memcpy(sample.type.unitname, "Icon", sizeof "Icon");
        BuildButtonHooks hooks{};
        auto& info = hooks.info;
        auto& card = info.card;
        info.context = card.context = hooks.cursors.context = &sample;
        card.store = t.ui.store;
        card.toolkit = t.ui.hooks;
        card.toolkit.context = &sample;
        card.toolkit.refresh = [](void* p, oa_ref32) { ++ButtonCase::get(p).refreshes; };
        card.toolkit.add_image = [](void* p, int32_t image) {
            auto& s = ButtonCase::get(p);
            s.seen.push_back(append_build_calls_frame);
            s.tree.handles.push_back(image);
        };
        card.toolkit.release_image = [](void* p, int32_t image) {
            auto& s = ButtonCase::get(p);
            s.seen.push_back(append_build_calls_release);
            s.tree.handles.push_back(image);
        };
        hooks.create = [](void* p,
                          KingdomsWindow& panel,
                          const KingdomsUnitDef& type,
                          int32_t w,
                          int32_t h) -> KingdomsWindow& {
            auto& s = ButtonCase::get(p);
            auto& owner = s.tree;
            OA_CHECK(&type == &s.type && &panel == &owner.tree[1]);
            OA_CHECK(w == owner.build.width && h == owner.build.height);
            s.seen.push_back(append_build_calls_create);
            panel.children_end += 4;
            return owner.tree[2];
        };
        hooks.cursors.load_cursor_pair =
            [](void* p, const char* file, const char* name) -> int32_t {
            OA_CHECK(
                std::string_view(file) == "cursors.gaf" && std::string_view(name) == "cursornormal"
            );
            ButtonCase::get(p).seen.push_back(append_build_calls_cursor);
            return 9;
        };
        hooks.font = [](void* p, KingdomsWindow& button, const char* name, uint32_t colour) {
            OA_CHECK(button.cursor_id == 9);
            OA_CHECK(
                std::string_view(name) == "Times New Roman (100B).gaf" && colour == UINT32_MAX
            );
            ButtonCase::get(p).seen.push_back(append_build_calls_font);
        };
        card.picture_size = [](void* p, const char* file) {
            OA_CHECK(std::string_view(file) == "anims\\buildpic\\Icon.jpg");
            return ButtonCase::get(p).reply(append_build_calls_size);
        };
        card.load_picture = [](void* p, const char* file, int32_t mode) {
            OA_CHECK(std::string_view(file) == "buildpic\\Icon.jpg" && mode == 18);
            return ButtonCase::get(p).reply(append_build_calls_picture);
        };
        info.load = [](void* p, KingdomsGafFile& file, const char* path) {
            auto& s = ButtonCase::get(p);
            OA_CHECK(
                &file == &s.tree.build.art && std::string_view(path) == "anims\\buildbuttons.gaf"
            );
            return s.reply(append_build_calls_open);
        };
        info.probe = [](void* p, KingdomsGafFile&, const char* name) {
            OA_CHECK(std::string_view(name) == "Icon");
            return ButtonCase::get(p).reply(append_build_calls_probe) != 0;
        };
        info.image = [](void* p,
                        KingdomsWindow& button,
                        const char* file,
                        const char* name,
                        int32_t frame,
                        int32_t mode) {
            auto& s = ButtonCase::get(p);
            OA_CHECK(button.enabled && &button == &s.tree.tree[2]);
            s.seen.push_back(append_build_calls_art);
            for (const auto& call : s.calls) {
                if (call.called != append_build_calls_art)
                    continue;
                const bool custom = call.arguments[2].buffer == append_build_definition;
                OA_CHECK(std::string_view(file) == (custom ? "BuildButtons.gaf" : "gui.gaf"));
                OA_CHECK(std::string_view(name) == (custom ? "Icon" : "DefaultButton"));
                OA_CHECK(frame == call.arguments[3].offset && mode == call.arguments[4].offset);
            }
        };
        text_load_build_buttons(
            t.build,
            row.arg_desktop.buffer == append_build_desktop ? &t.tree[0] : nullptr,
            row.arg_definition.buffer == append_build_definition ? &sample.type : nullptr,
            hooks
        );
        std::vector<AppendBuildCalled> expected;
        std::vector<int32_t> images;
        for (const auto& call : sample.calls) {
            switch (call.called) {
            case append_build_calls_find:
            case append_build_calls_allocate:
            case append_build_calls_make:
            case append_build_calls_format:
                continue;
            case append_build_calls_layout:
                OA_CHECK(sample.refreshes == 2 && t.build.count == 1);
                continue;
            case append_build_calls_cursor:
                if (call.arguments[0].buffer == append_build_panel) {
                    OA_CHECK(t.tree[1].cursor_id == -1);
                    continue;
                }
                break;
            case append_build_calls_frame:
                OA_CHECK(
                    t.pictures.at(static_cast<size_t>(call.arguments[1].offset)) ==
                    call.arguments[2].offset
                );
                images.push_back(static_cast<int32_t>(call.arguments[2].offset));
                break;
            case append_build_calls_release:
                images.push_back(static_cast<int32_t>(call.arguments[0].offset));
                break;
            default:
                break;
            }
            expected.push_back(call.called);
        }
        OA_CHECK(images == t.handles && sample.seen == expected);
        if (!row.change_count)
            OA_CHECK(!t.tree[1].enabled && !t.tree[2].enabled && !sample.refreshes);
        for (const auto& change :
             std::span(append_build_changes).subspan(row.first_change, row.change_count)) {
            const auto& window = t.tree[change.buffer == append_build_panel ? 1 : 2];
            OA_CHECK(
                change.offset == offsetof(KingdomsWindow, enabled) && window.enabled == change.value
            );
        }
    }
}

// clang-format off
// Reference cases, generated: set zzsghjgxhj, 11 cases. Do not edit by hand.
enum BattleAlignmentBuffer : int8_t { battle_alignment_desktop, battle_alignment_bar, battle_alignment_menu };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BattleAlignmentRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BattleAlignmentCase {
    const char* name{};
    BattleAlignmentRef owner{};
    int32_t desktop_left{};
    int32_t desktop_top{};
    int32_t desktop_width{};
    int32_t desktop_height{};
    int32_t desktop_cell[2]{};
    int32_t bar_left{};
    int32_t bar_top{};
    int32_t bar_width{};
    int32_t bar_height{};
    BattleAlignmentRef bar_parent{};
    int32_t menu_left{};
    int32_t menu_top{};
    int32_t menu_width{};
    int32_t menu_height{};
    BattleAlignmentRef menu_parent{};
    uint8_t result{};
    /// Index into battle_alignment_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into battle_alignment_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BattleAlignmentCase battle_alignment_cases[] = {
    {"native", {battle_alignment_desktop, 0}, 0, 0, 640, 480, {64, 48}, 0, 431, 512, 49, {battle_alignment_desktop, 0}, 512, 128, 128, 352, {battle_alignment_desktop, 0}, 0u, 0, 5, 0, 6},
    {"large", {battle_alignment_desktop, 0}, 0, 0, 1280, 960, {64, 48}, 0, 431, 512, 49, {battle_alignment_desktop, 0}, 512, 128, 128, 352, {battle_alignment_desktop, 0}, 0u, 5, 12, 6, 6},
    {"wide", {battle_alignment_desktop, 0}, 0, 0, 1366, 768, {64, 48}, 0, 431, 512, 49, {battle_alignment_desktop, 0}, 512, 128, 128, 352, {battle_alignment_desktop, 0}, 0u, 17, 12, 12, 6},
    {"bottom", {battle_alignment_desktop, 0}, 0, 0, 800, 600, {64, 48}, 0, 431, 512, 49, {battle_alignment_desktop, 0}, 512, 128, 128, 352, {battle_alignment_desktop, 0}, 0u, 29, 8, 18, 6},
    {"right", {battle_alignment_desktop, 0}, 0, 0, 800, 600, {64, 48}, 0, 431, 512, 49, {battle_alignment_desktop, 0}, 512, 128, 128, 352, {battle_alignment_desktop, 0}, 0u, 37, 8, 24, 6},
    {"neither", {battle_alignment_desktop, 0}, 0, 0, 800, 600, {64, 48}, 0, 431, 512, 49, {battle_alignment_desktop, 0}, 512, 128, 128, 352, {battle_alignment_desktop, 0}, 0u, 45, 6, 30, 7},
    {"short", {battle_alignment_desktop, 0}, 0, 0, 400, 249, {64, 48}, 0, 431, 512, 49, {battle_alignment_desktop, 0}, 512, 128, 128, 352, {battle_alignment_desktop, 0}, 0u, 51, 14, 37, 6},
    {"different", {battle_alignment_desktop, 0}, 0, 0, 852, 591, {64, 48}, 7, 161, 678, 77, {battle_alignment_desktop, 0}, 413, 173, 105, 273, {battle_alignment_desktop, 0}, 0u, 65, 13, 43, 6},
    {"800 by 600", {battle_alignment_desktop, 0}, 0, 0, 800, 600, {64, 48}, 0, 431, 512, 49, {battle_alignment_desktop, 0}, 512, 128, 128, 352, {battle_alignment_desktop, 0}, 0u, 78, 10, 49, 6},
    {"1024 by 768", {battle_alignment_desktop, 0}, 0, 0, 1024, 768, {64, 48}, 0, 431, 512, 49, {battle_alignment_desktop, 0}, 512, 128, 128, 352, {battle_alignment_desktop, 0}, 0u, 88, 12, 55, 6},
    {"1920 by 1080", {battle_alignment_desktop, 0}, 0, 0, 1920, 1080, {64, 48}, 0, 431, 512, 49, {battle_alignment_desktop, 0}, 512, 128, 128, 352, {battle_alignment_desktop, 0}, 0u, 100, 10, 61, 6},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BattleAlignmentChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BattleAlignmentChange battle_alignment_changes[] = {
    {battle_alignment_desktop, 165, 0x08},
    {battle_alignment_desktop, 169, 0x08},
    {battle_alignment_desktop, 174, 0x02},
    {battle_alignment_desktop, 177, 0xaf},
    {battle_alignment_desktop, 178, 0x01},
    {battle_alignment_desktop, 165, 0x12},
    {battle_alignment_desktop, 169, 0x12},
    {battle_alignment_desktop, 173, 0x80},
    {battle_alignment_desktop, 174, 0x04},
    {battle_alignment_desktop, 177, 0x8f},
    {battle_alignment_desktop, 178, 0x03},
    {battle_alignment_bar, 8, 0x8f},
    {battle_alignment_bar, 9, 0x03},
    {battle_alignment_menu, 4, 0x80},
    {battle_alignment_menu, 5, 0x04},
    {battle_alignment_menu, 8, 0x60},
    {battle_alignment_menu, 9, 0x02},
    {battle_alignment_desktop, 165, 0x13},
    {battle_alignment_desktop, 169, 0x0e},
    {battle_alignment_desktop, 173, 0xd6},
    {battle_alignment_desktop, 174, 0x04},
    {battle_alignment_desktop, 177, 0xcf},
    {battle_alignment_desktop, 178, 0x02},
    {battle_alignment_bar, 8, 0xcf},
    {battle_alignment_bar, 9, 0x02},
    {battle_alignment_menu, 4, 0xd6},
    {battle_alignment_menu, 5, 0x04},
    {battle_alignment_menu, 8, 0xa0},
    {battle_alignment_menu, 9, 0x01},
    {battle_alignment_desktop, 165, 0x0c},
    {battle_alignment_desktop, 169, 0x0b},
    {battle_alignment_desktop, 173, 0x20},
    {battle_alignment_desktop, 174, 0x03},
    {battle_alignment_desktop, 177, 0x27},
    {battle_alignment_desktop, 178, 0x02},
    {battle_alignment_bar, 8, 0x27},
    {battle_alignment_bar, 9, 0x02},
    {battle_alignment_desktop, 165, 0x0a},
    {battle_alignment_desktop, 169, 0x0c},
    {battle_alignment_desktop, 173, 0xa0},
    {battle_alignment_desktop, 174, 0x02},
    {battle_alignment_desktop, 177, 0x58},
    {battle_alignment_desktop, 178, 0x02},
    {battle_alignment_menu, 4, 0xa0},
    {battle_alignment_menu, 8, 0xf8},
    {battle_alignment_desktop, 165, 0x0c},
    {battle_alignment_desktop, 169, 0x0c},
    {battle_alignment_desktop, 173, 0x20},
    {battle_alignment_desktop, 174, 0x03},
    {battle_alignment_desktop, 177, 0x58},
    {battle_alignment_desktop, 178, 0x02},
    {battle_alignment_desktop, 165, 0x04},
    {battle_alignment_desktop, 169, 0x04},
    {battle_alignment_desktop, 173, 0x10},
    {battle_alignment_desktop, 174, 0x01},
    {battle_alignment_desktop, 177, 0xc8},
    {battle_alignment_bar, 4, 0x90},
    {battle_alignment_bar, 5, 0xff},
    {battle_alignment_bar, 6, 0xff},
    {battle_alignment_bar, 7, 0xff},
    {battle_alignment_bar, 8, 0xc8},
    {battle_alignment_bar, 9, 0x00},
    {battle_alignment_menu, 4, 0x10},
    {battle_alignment_menu, 5, 0x01},
    {battle_alignment_menu, 8, 0x00},
    {battle_alignment_desktop, 165, 0x0b},
    {battle_alignment_desktop, 169, 0x0a},
    {battle_alignment_desktop, 173, 0xeb},
    {battle_alignment_desktop, 174, 0x02},
    {battle_alignment_desktop, 177, 0x02},
    {battle_alignment_desktop, 178, 0x02},
    {battle_alignment_bar, 4, 0x00},
    {battle_alignment_bar, 8, 0x02},
    {battle_alignment_bar, 9, 0x02},
    {battle_alignment_menu, 4, 0xeb},
    {battle_alignment_menu, 5, 0x02},
    {battle_alignment_menu, 8, 0x3e},
    {battle_alignment_menu, 9, 0x01},
    {battle_alignment_desktop, 165, 0x0a},
    {battle_alignment_desktop, 169, 0x0b},
    {battle_alignment_desktop, 173, 0xa0},
    {battle_alignment_desktop, 174, 0x02},
    {battle_alignment_desktop, 177, 0x27},
    {battle_alignment_desktop, 178, 0x02},
    {battle_alignment_bar, 8, 0x27},
    {battle_alignment_bar, 9, 0x02},
    {battle_alignment_menu, 4, 0xa0},
    {battle_alignment_menu, 8, 0xf8},
    {battle_alignment_desktop, 165, 0x0e},
    {battle_alignment_desktop, 169, 0x0e},
    {battle_alignment_desktop, 173, 0x80},
    {battle_alignment_desktop, 174, 0x03},
    {battle_alignment_desktop, 177, 0xcf},
    {battle_alignment_desktop, 178, 0x02},
    {battle_alignment_bar, 8, 0xcf},
    {battle_alignment_bar, 9, 0x02},
    {battle_alignment_menu, 4, 0x80},
    {battle_alignment_menu, 5, 0x03},
    {battle_alignment_menu, 8, 0xa0},
    {battle_alignment_menu, 9, 0x01},
    {battle_alignment_desktop, 165, 0x1c},
    {battle_alignment_desktop, 169, 0x15},
    {battle_alignment_desktop, 174, 0x07},
    {battle_alignment_desktop, 177, 0x07},
    {battle_alignment_desktop, 178, 0x04},
    {battle_alignment_bar, 8, 0x07},
    {battle_alignment_bar, 9, 0x04},
    {battle_alignment_menu, 5, 0x07},
    {battle_alignment_menu, 8, 0xd8},
    {battle_alignment_menu, 9, 0x02},
};
enum BattleAlignmentCalled : uint8_t { battle_alignment_calls_find, battle_alignment_calls_width, battle_alignment_calls_screen_width, battle_alignment_calls_screen_height };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BattleAlignmentCall {
    BattleAlignmentCalled called{};
    uint8_t argument_count{};
    BattleAlignmentRef arguments[3]{};
    BattleAlignmentRef result{};
};
inline constexpr BattleAlignmentCall battle_alignment_calls[] = {
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_bar, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_menu, 0}},
    {battle_alignment_calls_width, 2, {{battle_alignment_bar, 0}, {-1, 512}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_menu, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_bar, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_bar, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_menu, 0}},
    {battle_alignment_calls_width, 2, {{battle_alignment_bar, 0}, {-1, 512}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_menu, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_bar, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_bar, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_menu, 0}},
    {battle_alignment_calls_width, 2, {{battle_alignment_bar, 0}, {-1, 512}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_menu, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_bar, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_bar, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_alignment_calls_screen_width, 0, {}, {-1, 800}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_bar, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_menu, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_menu, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_alignment_calls_screen_height, 0, {}, {-1, 600}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_alignment_calls_screen_width, 0, {}, {-1, 800}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_alignment_calls_screen_height, 0, {}, {-1, 600}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_bar, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_menu, 0}},
    {battle_alignment_calls_width, 2, {{battle_alignment_bar, 0}, {-1, 512}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_menu, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_bar, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_bar, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_menu, 0}},
    {battle_alignment_calls_width, 2, {{battle_alignment_bar, 0}, {-1, 413}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_menu, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_bar, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_bar, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_menu, 0}},
    {battle_alignment_calls_width, 2, {{battle_alignment_bar, 0}, {-1, 512}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_menu, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_bar, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_bar, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_menu, 0}},
    {battle_alignment_calls_width, 2, {{battle_alignment_bar, 0}, {-1, 512}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_menu, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_bar, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_bar, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_menu, 0}},
    {battle_alignment_calls_width, 2, {{battle_alignment_bar, 0}, {-1, 512}}, {-1, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_menu, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {battle_alignment_bar, 0}},
    {battle_alignment_calls_find, 3, {{battle_alignment_desktop, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases zzsghjgxhj.
// clang-format on

void test_battle_alignment() {
    for (const auto& row : battle_alignment_cases) {
        MenuTree t;
        auto& root = t.tree[0];
        auto& bar = t.tree[1];
        auto& side = t.tree[2];
        const auto calls =
            std::span(battle_alignment_calls).subspan(row.first_call, row.call_count);
        t.names[0] = calls[0].result.buffer == battle_alignment_bar ? "BottomBar" : "";
        t.names[1] = calls[1].result.buffer == battle_alignment_menu ? "UnitMenu" : "";
        root.children_end = MenuTree::slots + 2 * sizeof(oa_ref32);
        bar.children_end = bar.children_begin;
        bar.parent = side.parent = MenuTree::windows;
        root.left = row.desktop_left;
        root.top = row.desktop_top;
        root.width = row.desktop_width;
        root.height = row.desktop_height;
        bar.left = row.bar_left;
        bar.top = row.bar_top;
        bar.width = row.bar_width;
        bar.height = row.bar_height;
        side.left = row.menu_left;
        side.top = row.menu_top;
        side.width = row.menu_width;
        side.height = row.menu_height;
        SelectionDesktop desktop{};
        desktop.panel = root;
        desktop.menu.width = row.desktop_cell[0];
        desktop.menu.height = row.desktop_cell[1];
        const auto before = desktop;
        auto expected_bar = bar;
        const auto expected_side = side;
        unsigned refreshes = 0;
        for (const auto& call : calls) {
            if (call.called == battle_alignment_calls_width) {
                OA_CHECK(call.arguments[0].buffer == battle_alignment_bar);
                expected_bar.width = static_cast<int32_t>(call.arguments[1].offset);
                ++refreshes;
            } else if (call.called == battle_alignment_calls_screen_width) {
                t.screen_record.leading[2] = static_cast<uint32_t>(call.result.offset);
            } else if (call.called == battle_alignment_calls_screen_height) {
                t.screen_record.leading[3] = static_cast<uint32_t>(call.result.offset);
            }
        }
        t.ui.hooks.refresh = [](void* p, oa_ref32 ref) {
            auto& tree = MenuTree::get(p);
            OA_CHECK(ref == tree.entries[0]);
            ++tree.placements;
        };
        const auto aligned = ui_hud_align_unit_menu(desktop.menu, root, t.ui, 42);
        OA_CHECK(static_cast<uint8_t>(aligned) == row.result);
        OA_CHECK(t.placements == refreshes);
        desktop.panel = root;
        compare_record(desktop, before, row, battle_alignment_changes, battle_alignment_desktop);
        compare_record(bar, expected_bar, row, battle_alignment_changes, battle_alignment_bar);
        compare_record(side, expected_side, row, battle_alignment_changes, battle_alignment_menu);
    }
}

void test_build_buttons() {
    for (const auto& row : place_buttons_cases)
        check_button_layout(
            row, place_buttons_changes, place_buttons_calls, place_buttons_build, place_buttons_tree
        );
    for (const auto& row : open_buttons_cases)
        check_button_layout(
            row, open_buttons_changes, open_buttons_calls, open_buttons_build, open_buttons_tree
        );
    for (const auto& row : button_art_cases) {
        MenuTree t;
        t.build_menu("present");
        auto before = t.build;
        BuildMenuHooks hooks{};
        hooks.context = &t;
        hooks.load_gaf = [](void* p, KingdomsGafFile& art, const char* name) -> uint32_t {
            auto& f = MenuTree::get(p);
            OA_CHECK(&art == &f.build.art);
            OA_CHECK(f.path.empty());
            f.path = name;
            return 0;
        };
        auto& result = ui_hud_load_build_buttons(t.build, hooks);
        OA_CHECK(&result == &t.build && row.result.buffer == button_art_build);
        OA_CHECK(
            row.call_count == 1 &&
            button_art_calls[row.first_call].arguments[0].offset == offsetof(BuildMenu, art)
        );
        OA_CHECK(t.path == "anims\\buildbuttons.gaf");
        compare_record(t.build, before, row, button_art_changes, button_art_build);
    }
    for (const auto& row : hide_build_cases) {
        MenuTree t;
        t.build_menu(row.name);
        auto before = t.build;
        auto tree = t.tree;
        BuildMenuHooks hooks{};
        hooks.context = &t;
        hooks.place = [](void* p, BuildMenu& menu, KingdomsWindow& screen) {
            auto& f = MenuTree::get(p);
            OA_CHECK(&menu == &f.build && &screen == &f.tree[0]);
            OA_CHECK(f.names[0].empty() || !f.tree[1].enabled);
            ++f.placements;
        };
        ui_hud_close_build_menu(
            t.build, row.parent.buffer == hide_build_tree ? &t.tree[0] : nullptr, t.ui, hooks
        );
        OA_CHECK(t.placements == row.call_count);
        for (const auto& call :
             std::span(hide_build_calls).subspan(row.first_call, row.call_count)) {
            OA_CHECK(
                call.arguments[0].buffer == hide_build_build &&
                call.arguments[1].buffer == hide_build_tree
            );
        }
        compare_record(t.build, before, row, hide_build_changes, hide_build_build);
        compare_record(t.tree, tree, row, hide_build_changes, hide_build_tree);
    }
    for (const auto& row : empty_build_cases) {
        MenuTree t;
        t.build_menu(row.name);
        auto before = t.build;
        auto tree = t.tree;
        gui::DesktopButtonHooks hooks{};
        hooks.context = &t;
        hooks.detach_window = [](void* p, KingdomsWindow& w) {
            auto& f = MenuTree::get(p);
            OA_CHECK(&w == &f.tree[2] && f.tree[1].enabled == 1);
            f.teardown.push_back(empty_build_calls_unlink);
            f.tree[1].children_end -= 4;
        };
        hooks.destroy_window = [](void* p, KingdomsWindow& w, int32_t flag) {
            auto& f = MenuTree::get(p);
            OA_CHECK(&w == &f.tree[2] && flag == 1);
            f.teardown.push_back(empty_build_calls_dispose);
        };
        ui_hud_refresh_build_menu(
            t.build, row.parent.buffer == empty_build_tree ? &t.tree[0] : nullptr, t.ui, hooks
        );
        OA_CHECK(t.teardown.size() == row.call_count);
        for (size_t i = 0; i < t.teardown.size(); ++i)
            OA_CHECK(t.teardown[i] == empty_build_calls[row.first_call + i].called);
        compare_record(t.build, before, row, empty_build_changes, empty_build_build);
        compare_record(t.tree, tree, row, empty_build_changes, empty_build_tree);
    }
}

void test_command_widgets() {
    for (const auto& row : hide_commands_cases) {
        MenuTree t;
        if (std::string_view(row.name) == "missing")
            t.names[0].clear();
        else if (row.parent.buffer == hide_commands_tree)
            for (size_t i = 2; i < t.tree.size(); ++i)
                t.tree[i].enabled = 1;
        const auto original = t.tree;
        ui_hud_set_unit_menu_help(
            row.parent.buffer == hide_commands_tree ? &t.tree[0] : nullptr, t.ui
        );
        compare_record(t.tree, original, row, hide_commands_changes, hide_commands_tree);
    }
    for (const auto& row : show_commands_cases) {
        MenuTree t;
        auto& s = t.summary;
        if (std::string_view(row.name) == "missing")
            t.names[0].clear();
        else if (std::string_view(row.name) == "bare")
            t.tree[1].children_end = t.tree[1].children_begin;
        else if (row.parent.buffer == show_commands_tree) {
            s.labels[0].characters = MenuTree::text;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 4; ++j)
                    s.images[i][j] = 40 + 4 * i + j;
        }
        s.fire = row.summary_fire;
        s.move = row.summary_move;
        s.stance = row.summary_stance;
        s.active = row.summary_active;
        s.weapon = row.summary_weapon;
        s.weapons = row.summary_mask;
        s.cloak = row.summary_cloak;
        s.stop = row.summary_flags[0];
        s.attack = row.summary_flags[1];
        s.can_move = row.summary_flags[2];
        s.guard = row.summary_flags[3];
        s.patrol = row.summary_flags[4];
        s.load = row.summary_flags[5];
        s.heal = row.summary_flags[6];
        s.clear = row.summary_flags[7];
        s.capture = row.summary_flags[8];
        const auto before = t.tree;
        const auto summary = s;
        const auto frames = t.pictures;
        CommandMenuHooks hooks{};
        hooks.context = &t;
        hooks.set_weapon_buttons = [](void* p, CommandSummary& orders, KingdomsWindow& screen) {
            auto& f = MenuTree::get(p);
            OA_CHECK(&orders == &f.summary && &screen == &f.tree[0]);
            f.actions.push_back(show_commands_calls_finish);
        };
        ui_hud_build_command_menu(
            s, row.parent.buffer == show_commands_tree ? &t.tree[0] : nullptr, t.ui, hooks
        );
        compare_record(t.tree, before, row, show_commands_changes, show_commands_tree);
        compare_record(t.pictures, frames, row, show_commands_changes, show_commands_frames);
        compare_record(s, summary, row, show_commands_changes, show_commands_summary);
        std::vector<ShowCommandsCalled> expected;
        std::vector<int32_t> images;
        for (const auto& call :
             std::span(show_commands_calls).subspan(row.first_call, row.call_count)) {
            expected.push_back(call.called);
            if (call.called == show_commands_calls_retain ||
                call.called == show_commands_calls_release)
                images.push_back(static_cast<int32_t>(call.arguments[0].offset));
            else if (call.called == show_commands_calls_help) {
                OA_CHECK(
                    call.arguments[0].buffer == show_commands_text && call.arguments[1].offset == 0
                );
                OA_CHECK(call.result.offset == 99);
            } else {
                OA_CHECK(
                    call.arguments[0].buffer == show_commands_summary &&
                    call.arguments[1].buffer == show_commands_tree
                );
            }
        }
        OA_CHECK(t.actions == expected);
        OA_CHECK(t.handles == images);
    }
}

void test_clicks() {
    for (const auto& row : press_command_cases) {
        MenuTree t;
        t.tree[0].left = row.control_left;
        t.tree[0].top = row.control_top;
        ui_hud_click_command_button(
            row.target.buffer == press_command_control ? &t.tree[0] : nullptr, t.ui
        );
        OA_CHECK(t.messages.size() == row.call_count);
        for (size_t i = 0; i < t.messages.size(); ++i) {
            const auto& m = t.messages[i];
            OA_CHECK(t.clicked[i] == MenuTree::windows);
            OA_CHECK(
                m.code ==
                (press_command_calls[row.first_call + i].called == press_command_calls_down ? 513
                                                                                            : 514)
            );
            OA_CHECK(m.x == -321 && m.y == 701 && m.key == 0 && m.buttons == 0);
        }
    }
    for (const auto& row : shortcut_cases) {
        MenuTree t;
        if (!row.tree_toggle)
            t.tree[1].children_end = t.tree[1].children_begin;
        for (size_t i = 0; i < t.names.size(); ++i)
            if (t.names[i] == "Active" || t.names[i] == "Cloaked")
                t.tree[i + 1].state_index = row.tree_toggle;
        auto game = std::make_unique<KingdomsGame>();
        game->command_flags = row.game_flags;
        auto before = *game;
        ui_hud_sync_patrol_buttons(*game, row.name, t.ui);
        std::vector<ShortcutCalled> calls;
        std::vector<oa_ref32> targets;
        for (const auto& call : std::span(shortcut_calls).subspan(row.first_call, row.call_count)) {
            if (call.called == shortcut_calls_click) {
                if (call.arguments[1].buffer != shortcut_tree)
                    continue;
                targets.insert(
                    targets.end(),
                    2,
                    MenuTree::windows + static_cast<oa_ref32>(call.arguments[1].offset)
                );
            }
            calls.push_back(call.called);
        }
        OA_CHECK(calls == t.route);
        OA_CHECK(targets == t.clicked);
        compare_record(*game, before, row, shortcut_changes, shortcut_game);
    }
}

/// The first child is read again after each removal shifts the remaining list.
void test_remove_pair() {
    for (const auto& row : remove_pair_cases) {
        MenuTree t;
        t.build_menu("present");
        t.tree[1].children_end = MenuTree::slots + 12;
        t.tree[2].parent = t.entries[0];
        t.tree[3].parent = t.entries[0];
        const auto original = t.tree;
        const auto slots = t.entries;
        const auto build = t.build;
        gui::DesktopButtonHooks hooks{};
        hooks.context = &t;
        hooks.detach_window = [](void* p, KingdomsWindow& w) {
            auto& f = MenuTree::get(p);
            const auto& call = remove_pair_calls[f.teardown.size()];
            OA_CHECK(call.called == remove_pair_calls_detach);
            OA_CHECK((&w - f.tree.data()) * 121 == call.arguments[0].offset);
            OA_CHECK(f.tree[1].enabled == 1);
            f.teardown.push_back(empty_build_calls_unlink);
            f.entries[1] = f.entries[2];
            f.tree[1].children_end -= 4;
        };
        hooks.destroy_window = [](void* p, KingdomsWindow& w, int32_t flag) {
            auto& f = MenuTree::get(p);
            const auto& call = remove_pair_calls[f.teardown.size()];
            OA_CHECK(call.called == remove_pair_calls_dispose);
            OA_CHECK((&w - f.tree.data()) * 121 == call.arguments[0].offset);
            OA_CHECK(flag == call.arguments[1].offset);
            f.teardown.push_back(empty_build_calls_dispose);
        };
        ui_hud_refresh_build_menu(t.build, &t.tree[0], t.ui, hooks);
        OA_CHECK(t.teardown.size() == row.call_count);
        compare_record(t.build, build, row, remove_pair_changes, remove_pair_build);
        compare_record(t.tree, original, row, remove_pair_changes, remove_pair_tree);
        compare_record(t.entries, slots, row, remove_pair_changes, remove_pair_slots);
    }
}

// Reference cases, generated: set rkpttrwvjh, 4 cases. Do not edit by hand.
enum BattleHoldBuffer : int8_t {
    battle_hold_saved,
    battle_hold_match,
    battle_hold_desktop,
    battle_hold_menu
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BattleHoldRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BattleHoldCase {
    BattleHoldRef self{};
    uint8_t force{};
    uint8_t hide_menu{};
    uint8_t dismiss_menu{};
    int32_t unused{};
    uint8_t saved_paused{};
    uint8_t saved_hidden{};
    uint8_t saved_dismiss{};
    uint8_t saved_refresh{};
    int32_t match_menu_cursor{};
    uint32_t match_mission{};
    uint16_t match_pause{};
    uint16_t match_link{};
    uint8_t match_restart{};
    uint8_t desktop_closing{};
    int32_t desktop_cursor{};
    uint8_t menu_enabled{};
    uint8_t menu_closing{};
    BattleHoldRef game{};
    BattleHoldRef result{};
    /// Index into battle_hold_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into battle_hold_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BattleHoldCase battle_hold_cases[] = {
    {{battle_hold_saved, 0},
     0u,
     1u,
     0u,
     4,
     8u,
     7u,
     6u,
     5u,
     173,
     247u,
     28580u,
     0u,
     0u,
     0u,
     42,
     1u,
     0u,
     {battle_hold_match, 0},
     {battle_hold_saved, 0},
     0,
     7,
     0,
     14},
    {{battle_hold_saved, 0},
     1u,
     1u,
     4u,
     4,
     8u,
     7u,
     6u,
     5u,
     173,
     247u,
     23042u,
     0u,
     0u,
     0u,
     42,
     0u,
     0u,
     {battle_hold_match, 0},
     {battle_hold_saved, 0},
     7,
     4,
     14,
     13},
    {{battle_hold_saved, 0},
     0u,
     0u,
     2u,
     4,
     8u,
     7u,
     6u,
     5u,
     173,
     247u,
     35523u,
     0u,
     0u,
     0u,
     42,
     1u,
     0u,
     {battle_hold_match, 0},
     {battle_hold_saved, 0},
     11,
     4,
     27,
     10},
    {{battle_hold_saved, 0},
     0u,
     0u,
     0u,
     4,
     8u,
     7u,
     6u,
     5u,
     173,
     247u,
     6u,
     0u,
     0u,
     0u,
     42,
     0u,
     0u,
     {battle_hold_match, 0},
     {battle_hold_saved, 0},
     15,
     6,
     37,
     12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BattleHoldChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BattleHoldChange battle_hold_changes[] = {
    {battle_hold_saved, 0, 0x00},      {battle_hold_saved, 1, 0x01},
    {battle_hold_saved, 2, 0x00},      {battle_hold_saved, 3, 0x01},
    {battle_hold_match, 106314, 0xa5}, {battle_hold_desktop, 28, 0xad},
    {battle_hold_menu, 20, 0x00},      {battle_hold_saved, 1, 0x00},
    {battle_hold_saved, 2, 0x04},      {battle_hold_saved, 3, 0x01},
    {battle_hold_desktop, 28, 0xad},   {battle_hold_saved, 0, 0x01},
    {battle_hold_saved, 1, 0x00},      {battle_hold_saved, 2, 0x02},
    {battle_hold_saved, 3, 0x00},      {battle_hold_saved, 0, 0x00},
    {battle_hold_saved, 1, 0x00},      {battle_hold_saved, 2, 0x00},
    {battle_hold_saved, 3, 0x00},      {battle_hold_match, 106314, 0x07},
    {battle_hold_desktop, 28, 0xad},
};

enum BattleHoldCalled : uint8_t {
    battle_hold_calls_gate,
    battle_hold_calls_lock,
    battle_hold_calls_unlock,
    battle_hold_calls_mode,
    battle_hold_calls_panel,
    battle_hold_calls_cast_window,
    battle_hold_calls_apply,
    battle_hold_calls_drop,
    battle_hold_calls_take,
    battle_hold_calls_visible,
    battle_hold_calls_hide,
    battle_hold_calls_selected,
    battle_hold_calls_clear
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BattleHoldCall {
    BattleHoldCalled called{};
    uint8_t argument_count{};
    BattleHoldRef arguments[5]{};
    BattleHoldRef result{};
};

inline constexpr BattleHoldCall battle_hold_calls[] = {
    {battle_hold_calls_mode, 1, {{-1, 247}}, {-1, 2}},
    {battle_hold_calls_visible, 0, {}, {-1, 1}},
    {battle_hold_calls_hide, 0, {}, {-1, 0}},
    {battle_hold_calls_selected, 0, {}, {-1, 1}},
    {battle_hold_calls_clear, 0, {}, {-1, 0}},
    {battle_hold_calls_gate, 0, {}, {-1, 23}},
    {battle_hold_calls_lock, 1, {{-1, 23}}, {-1, 84}},
    {battle_hold_calls_panel, 2, {{-3, 0}, {-3, 0}}, {battle_hold_desktop, 0}},
    {battle_hold_calls_cast_window,
     5,
     {{battle_hold_desktop, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_hold_desktop, 0}},
    {battle_hold_calls_drop, 1, {{-1, 42}}, {-1, 0}},
    {battle_hold_calls_take, 1, {{-1, 173}}, {-1, 0}},
    {battle_hold_calls_apply, 1, {{-1, 173}}, {-1, 0}},
    {battle_hold_calls_gate, 0, {}, {-1, 23}},
    {battle_hold_calls_unlock, 1, {{-1, 23}}, {-1, 0}},
    {battle_hold_calls_mode, 1, {{-1, 247}}, {-1, 3}},
    {battle_hold_calls_visible, 0, {}, {-1, 0}},
    {battle_hold_calls_selected, 0, {}, {-1, 0}},
    {battle_hold_calls_clear, 0, {}, {-1, 0}},
    {battle_hold_calls_gate, 0, {}, {-1, 23}},
    {battle_hold_calls_lock, 1, {{-1, 23}}, {-1, 84}},
    {battle_hold_calls_panel, 2, {{-3, 0}, {-3, 0}}, {battle_hold_desktop, 0}},
    {battle_hold_calls_cast_window,
     5,
     {{battle_hold_desktop, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_hold_desktop, 0}},
    {battle_hold_calls_drop, 1, {{-1, 42}}, {-1, 0}},
    {battle_hold_calls_take, 1, {{-1, 173}}, {-1, 0}},
    {battle_hold_calls_apply, 1, {{-1, 173}}, {-1, 0}},
    {battle_hold_calls_gate, 0, {}, {-1, 23}},
    {battle_hold_calls_unlock, 1, {{-1, 23}}, {-1, 0}},
    {battle_hold_calls_mode, 1, {{-1, 247}}, {-1, 4}},
    {battle_hold_calls_visible, 0, {}, {-1, 1}},
    {battle_hold_calls_selected, 0, {}, {-1, 0}},
    {battle_hold_calls_gate, 0, {}, {-1, 23}},
    {battle_hold_calls_lock, 1, {{-1, 23}}, {-1, 84}},
    {battle_hold_calls_panel, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {battle_hold_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_hold_calls_apply, 1, {{-1, 173}}, {-1, 0}},
    {battle_hold_calls_gate, 0, {}, {-1, 23}},
    {battle_hold_calls_unlock, 1, {{-1, 23}}, {-1, 0}},
    {battle_hold_calls_mode, 1, {{-1, 247}}, {-1, 259}},
    {battle_hold_calls_visible, 0, {}, {-1, 0}},
    {battle_hold_calls_selected, 0, {}, {-1, 0}},
    {battle_hold_calls_gate, 0, {}, {-1, 23}},
    {battle_hold_calls_lock, 1, {{-1, 23}}, {-1, 84}},
    {battle_hold_calls_panel, 2, {{-3, 0}, {-3, 0}}, {battle_hold_desktop, 0}},
    {battle_hold_calls_cast_window,
     5,
     {{battle_hold_desktop, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_hold_desktop, 0}},
    {battle_hold_calls_drop, 1, {{-1, 42}}, {-1, 0}},
    {battle_hold_calls_take, 1, {{-1, 173}}, {-1, 0}},
    {battle_hold_calls_apply, 1, {{-1, 173}}, {-1, 0}},
    {battle_hold_calls_gate, 0, {}, {-1, 23}},
    {battle_hold_calls_unlock, 1, {{-1, 23}}, {-1, 0}},
};

// End of reference cases rkpttrwvjh.
// Reference cases, generated: set sxwmryxxqm, 4 cases. Do not edit by hand.
enum BattleRangeBuffer : int8_t { battle_range_owner, battle_range_bar };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BattleRangeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BattleRangeCase {
    BattleRangeRef root{};
    int32_t amount{};
    int32_t bar_now{};
    int32_t bar_step{};
    int32_t bar_limit{};
    /// Index into battle_range_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into battle_range_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BattleRangeCase battle_range_cases[] = {
    {{battle_range_owner, 0}, -1, 4, 287454020, 50, 0, 4, 0, 2},
    {{battle_range_owner, 0}, 0, 4, 287454020, 50, 4, 1, 2, 2},
    {{battle_range_owner, 0}, 2005440938, 4, 287454020, 50, 5, 4, 4, 2},
    {{battle_range_owner, 0}, 37, 4, 287454020, 50, 9, 0, 6, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BattleRangeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BattleRangeChange battle_range_changes[] = {
    {battle_range_bar, 129, 0xff},
    {battle_range_bar, 130, 0xff},
    {battle_range_bar, 131, 0xff},
    {battle_range_bar, 132, 0xff},
    {battle_range_bar, 129, 0x00},
    {battle_range_bar, 129, 0xaa},
    {battle_range_bar, 130, 0x99},
    {battle_range_bar, 131, 0x88},
    {battle_range_bar, 132, 0x77},
};

enum BattleRangeCalled : uint8_t { battle_range_calls_find, battle_range_calls_cast_window };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BattleRangeCall {
    BattleRangeCalled called{};
    uint8_t argument_count{};
    BattleRangeRef arguments[5]{};
    BattleRangeRef result{};
};

inline constexpr BattleRangeCall battle_range_calls[] = {
    {battle_range_calls_find,
     3,
     {{battle_range_owner, 0}, {-3, 0}, {-3, 0}},
     {battle_range_bar, 0}},
    {battle_range_calls_cast_window,
     5,
     {{battle_range_bar, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_range_bar, 0}},
    {battle_range_calls_find,
     3,
     {{battle_range_owner, 0}, {-3, 0}, {-3, 0}},
     {battle_range_bar, 0}},
    {battle_range_calls_cast_window,
     5,
     {{battle_range_bar, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_range_bar, 0}},
    {battle_range_calls_find,
     3,
     {{battle_range_owner, 0}, {-3, 0}, {-3, 0}},
     {battle_range_bar, 0}},
    {battle_range_calls_cast_window,
     5,
     {{battle_range_bar, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_range_bar, 0}},
    {battle_range_calls_find, 3, {{battle_range_owner, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {battle_range_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases sxwmryxxqm.
// Reference cases, generated: set vtsjgjmpkt, 8 cases. Do not edit by hand.
enum BattleRestoreBuffer : int8_t {
    battle_restore_saved,
    battle_restore_match,
    battle_restore_desktop,
    battle_restore_menu
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BattleRestoreRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BattleRestoreCase {
    BattleRestoreRef self{};
    uint8_t saved_paused{};
    uint8_t saved_hidden{};
    uint8_t saved_dismiss{};
    uint8_t saved_refresh{};
    int32_t match_menu_cursor{};
    uint32_t match_mission{};
    uint16_t match_pause{};
    uint16_t match_link{};
    uint8_t match_restart{};
    uint8_t desktop_closing{};
    int32_t desktop_cursor{};
    uint8_t menu_enabled{};
    uint8_t menu_closing{};
    BattleRestoreRef game{};
    /// Index into battle_restore_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into battle_restore_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BattleRestoreCase battle_restore_cases[] = {
    {{battle_restore_saved, 0},
     0u,
     1u,
     0u,
     1u,
     173,
     247u,
     31431u,
     1u,
     0u,
     0u,
     42,
     0u,
     0u,
     {battle_restore_match, 0},
     0,
     6,
     0,
     14},
    {{battle_restore_saved, 0},
     0u,
     1u,
     1u,
     1u,
     173,
     247u,
     1u,
     0u,
     0u,
     0u,
     42,
     0u,
     0u,
     {battle_restore_match, 0},
     6,
     5,
     14,
     14},
    {{battle_restore_saved, 0},
     3u,
     0u,
     0u,
     1u,
     173,
     247u,
     31428u,
     0u,
     0u,
     1u,
     42,
     0u,
     0u,
     {battle_restore_match, 0},
     11,
     1,
     28,
     10},
    {{battle_restore_saved, 0},
     1u,
     0u,
     0u,
     1u,
     173,
     247u,
     0u,
     0u,
     0u,
     0u,
     42,
     0u,
     0u,
     {battle_restore_match, 0},
     12,
     2,
     38,
     11},
    {{battle_restore_saved, 0},
     2u,
     0u,
     0u,
     0u,
     173,
     247u,
     1u,
     0u,
     0u,
     0u,
     42,
     0u,
     0u,
     {battle_restore_match, 0},
     14,
     1,
     49,
     7},
    {{battle_restore_saved, 0},
     1u,
     0u,
     0u,
     1u,
     173,
     247u,
     1u,
     2u,
     0u,
     0u,
     42,
     0u,
     0u,
     {battle_restore_match, 0},
     15,
     0,
     56,
     7},
    {{battle_restore_saved, 0},
     1u,
     0u,
     0u,
     1u,
     173,
     247u,
     1u,
     0u,
     1u,
     0u,
     42,
     0u,
     0u,
     {battle_restore_match, 0},
     15,
     0,
     63,
     7},
    {{battle_restore_saved, 0},
     1u,
     0u,
     1u,
     1u,
     173,
     247u,
     1u,
     0u,
     0u,
     0u,
     42,
     0u,
     0u,
     {battle_restore_match, 0},
     15,
     1,
     70,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BattleRestoreChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BattleRestoreChange battle_restore_changes[] = {
    {battle_restore_match, 106314, 0xc6},
    {battle_restore_desktop, 28, 0xff},
    {battle_restore_desktop, 29, 0xff},
    {battle_restore_desktop, 30, 0xff},
    {battle_restore_desktop, 31, 0xff},
    {battle_restore_menu, 20, 0x01},
    {battle_restore_desktop, 28, 0xff},
    {battle_restore_desktop, 29, 0xff},
    {battle_restore_desktop, 30, 0xff},
    {battle_restore_desktop, 31, 0xff},
    {battle_restore_menu, 23, 0x01},
    {battle_restore_match, 106314, 0xc5},
    {battle_restore_match, 106314, 0x01},
    {battle_restore_desktop, 23, 0x01},
    {battle_restore_match, 106314, 0x00},
    {battle_restore_menu, 23, 0x01},
};

enum BattleRestoreCalled : uint8_t {
    battle_restore_calls_gate,
    battle_restore_calls_lock,
    battle_restore_calls_unlock,
    battle_restore_calls_mode,
    battle_restore_calls_panel,
    battle_restore_calls_cast_window,
    battle_restore_calls_apply,
    battle_restore_calls_drop,
    battle_restore_calls_take,
    battle_restore_calls_show,
    battle_restore_calls_close_menu,
    battle_restore_calls_refresh,
    battle_restore_calls_input,
    battle_restore_calls_cursor
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BattleRestoreCall {
    BattleRestoreCalled called{};
    uint8_t argument_count{};
    BattleRestoreRef arguments[5]{};
    BattleRestoreRef result{};
};

inline constexpr BattleRestoreCall battle_restore_calls[] = {
    {battle_restore_calls_mode, 1, {{-1, 247}}, {-1, 2}},
    {battle_restore_calls_show, 0, {}, {-1, 0}},
    {battle_restore_calls_gate, 0, {}, {-1, 23}},
    {battle_restore_calls_lock, 1, {{-1, 23}}, {-1, 84}},
    {battle_restore_calls_panel, 2, {{-3, 0}, {-3, 0}}, {battle_restore_desktop, 0}},
    {battle_restore_calls_cast_window,
     5,
     {{battle_restore_desktop, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_restore_desktop, 0}},
    {battle_restore_calls_refresh, 0, {}, {-1, 0}},
    {battle_restore_calls_drop, 1, {{-1, 42}}, {-1, 0}},
    {battle_restore_calls_take, 1, {{-1, 4294967295}}, {-1, 0}},
    {battle_restore_calls_input, 0, {}, {-1, 0}},
    {battle_restore_calls_cursor, 1, {{-1, 84}}, {-1, 123}},
    {battle_restore_calls_apply, 1, {{-1, 123}}, {-1, 0}},
    {battle_restore_calls_gate, 0, {}, {-1, 23}},
    {battle_restore_calls_unlock, 1, {{-1, 23}}, {-1, 0}},
    {battle_restore_calls_mode, 1, {{-1, 247}}, {-1, 3}},
    {battle_restore_calls_close_menu, 0, {}, {-1, 0}},
    {battle_restore_calls_gate, 0, {}, {-1, 23}},
    {battle_restore_calls_lock, 1, {{-1, 23}}, {-1, 84}},
    {battle_restore_calls_panel, 2, {{-3, 0}, {-3, 0}}, {battle_restore_desktop, 0}},
    {battle_restore_calls_cast_window,
     5,
     {{battle_restore_desktop, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_restore_desktop, 0}},
    {battle_restore_calls_refresh, 0, {}, {-1, 0}},
    {battle_restore_calls_drop, 1, {{-1, 42}}, {-1, 0}},
    {battle_restore_calls_take, 1, {{-1, 4294967295}}, {-1, 0}},
    {battle_restore_calls_input, 0, {}, {-1, 0}},
    {battle_restore_calls_cursor, 1, {{-1, 84}}, {-1, 123}},
    {battle_restore_calls_apply, 1, {{-1, 123}}, {-1, 0}},
    {battle_restore_calls_gate, 0, {}, {-1, 23}},
    {battle_restore_calls_unlock, 1, {{-1, 23}}, {-1, 0}},
    {battle_restore_calls_mode, 1, {{-1, 247}}, {-1, 4}},
    {battle_restore_calls_gate, 0, {}, {-1, 23}},
    {battle_restore_calls_lock, 1, {{-1, 23}}, {-1, 84}},
    {battle_restore_calls_panel, 2, {{-3, 0}, {-3, 0}}, {battle_restore_desktop, 0}},
    {battle_restore_calls_cast_window,
     5,
     {{battle_restore_desktop, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_restore_desktop, 0}},
    {battle_restore_calls_input, 0, {}, {-1, 0}},
    {battle_restore_calls_cursor, 1, {{-1, 84}}, {-1, 123}},
    {battle_restore_calls_apply, 1, {{-1, 123}}, {-1, 0}},
    {battle_restore_calls_gate, 0, {}, {-1, 23}},
    {battle_restore_calls_unlock, 1, {{-1, 23}}, {-1, 0}},
    {battle_restore_calls_mode, 1, {{-1, 247}}, {-1, 2}},
    {battle_restore_calls_gate, 0, {}, {-1, 23}},
    {battle_restore_calls_lock, 1, {{-1, 23}}, {-1, 84}},
    {battle_restore_calls_panel, 2, {{-3, 0}, {-3, 0}}, {battle_restore_desktop, 0}},
    {battle_restore_calls_cast_window,
     5,
     {{battle_restore_desktop, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_restore_desktop, 0}},
    {battle_restore_calls_refresh, 0, {}, {-1, 0}},
    {battle_restore_calls_input, 0, {}, {-1, 0}},
    {battle_restore_calls_cursor, 1, {{-1, 84}}, {-1, 123}},
    {battle_restore_calls_apply, 1, {{-1, 123}}, {-1, 0}},
    {battle_restore_calls_gate, 0, {}, {-1, 23}},
    {battle_restore_calls_unlock, 1, {{-1, 23}}, {-1, 0}},
    {battle_restore_calls_mode, 1, {{-1, 247}}, {-1, 2}},
    {battle_restore_calls_gate, 0, {}, {-1, 23}},
    {battle_restore_calls_lock, 1, {{-1, 23}}, {-1, 84}},
    {battle_restore_calls_panel, 2, {{-3, 0}, {-3, 0}}, {battle_restore_desktop, 0}},
    {battle_restore_calls_cast_window,
     5,
     {{battle_restore_desktop, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_restore_desktop, 0}},
    {battle_restore_calls_gate, 0, {}, {-1, 23}},
    {battle_restore_calls_unlock, 1, {{-1, 23}}, {-1, 0}},
    {battle_restore_calls_mode, 1, {{-1, 247}}, {-1, 2}},
    {battle_restore_calls_gate, 0, {}, {-1, 23}},
    {battle_restore_calls_lock, 1, {{-1, 23}}, {-1, 84}},
    {battle_restore_calls_panel, 2, {{-3, 0}, {-3, 0}}, {battle_restore_desktop, 0}},
    {battle_restore_calls_cast_window,
     5,
     {{battle_restore_desktop, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_restore_desktop, 0}},
    {battle_restore_calls_gate, 0, {}, {-1, 23}},
    {battle_restore_calls_unlock, 1, {{-1, 23}}, {-1, 0}},
    {battle_restore_calls_mode, 1, {{-1, 247}}, {-1, 2}},
    {battle_restore_calls_gate, 0, {}, {-1, 23}},
    {battle_restore_calls_lock, 1, {{-1, 23}}, {-1, 84}},
    {battle_restore_calls_panel, 2, {{-3, 0}, {-3, 0}}, {battle_restore_desktop, 0}},
    {battle_restore_calls_cast_window,
     5,
     {{battle_restore_desktop, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_restore_desktop, 0}},
    {battle_restore_calls_gate, 0, {}, {-1, 23}},
    {battle_restore_calls_unlock, 1, {{-1, 23}}, {-1, 0}},
    {battle_restore_calls_mode, 1, {{-1, 247}}, {-1, 2}},
    {battle_restore_calls_close_menu, 0, {}, {-1, 0}},
    {battle_restore_calls_gate, 0, {}, {-1, 23}},
    {battle_restore_calls_lock, 1, {{-1, 23}}, {-1, 84}},
    {battle_restore_calls_panel, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {battle_restore_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {battle_restore_calls_gate, 0, {}, {-1, 23}},
    {battle_restore_calls_unlock, 1, {{-1, 23}}, {-1, 0}},
};

// End of reference cases vtsjgjmpkt.
// Reference cases, generated: set snrygqsvhj, 4 cases. Do not edit by hand.
enum BattleStepBuffer : int8_t { battle_step_owner, battle_step_bar };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BattleStepRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BattleStepCase {
    BattleStepRef root{};
    int32_t amount{};
    int32_t bar_now{};
    int32_t bar_step{};
    int32_t bar_limit{};
    /// Index into battle_step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into battle_step_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BattleStepCase battle_step_cases[] = {
    {{battle_step_owner, 0}, -2, 4, 287454020, 50, 0, 4, 0, 2},
    {{battle_step_owner, 0}, 0, 4, 287454020, 50, 4, 4, 2, 2},
    {{battle_step_owner, 0}, 2005440938, 4, 287454020, 50, 8, 4, 4, 2},
    {{battle_step_owner, 0}, 37, 4, 287454020, 50, 12, 0, 6, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BattleStepChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BattleStepChange battle_step_changes[] = {
    {battle_step_bar, 125, 0xfe},
    {battle_step_bar, 126, 0xff},
    {battle_step_bar, 127, 0xff},
    {battle_step_bar, 128, 0xff},
    {battle_step_bar, 125, 0x00},
    {battle_step_bar, 126, 0x00},
    {battle_step_bar, 127, 0x00},
    {battle_step_bar, 128, 0x00},
    {battle_step_bar, 125, 0xaa},
    {battle_step_bar, 126, 0x99},
    {battle_step_bar, 127, 0x88},
    {battle_step_bar, 128, 0x77},
};

enum BattleStepCalled : uint8_t { battle_step_calls_find, battle_step_calls_cast_window };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BattleStepCall {
    BattleStepCalled called{};
    uint8_t argument_count{};
    BattleStepRef arguments[5]{};
    BattleStepRef result{};
};

inline constexpr BattleStepCall battle_step_calls[] = {
    {battle_step_calls_find, 3, {{battle_step_owner, 0}, {-3, 0}, {-3, 0}}, {battle_step_bar, 0}},
    {battle_step_calls_cast_window,
     5,
     {{battle_step_bar, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_step_bar, 0}},
    {battle_step_calls_find, 3, {{battle_step_owner, 0}, {-3, 0}, {-3, 0}}, {battle_step_bar, 0}},
    {battle_step_calls_cast_window,
     5,
     {{battle_step_bar, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_step_bar, 0}},
    {battle_step_calls_find, 3, {{battle_step_owner, 0}, {-3, 0}, {-3, 0}}, {battle_step_bar, 0}},
    {battle_step_calls_cast_window,
     5,
     {{battle_step_bar, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_step_bar, 0}},
    {battle_step_calls_find, 3, {{battle_step_owner, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {battle_step_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases snrygqsvhj.
// Reference cases, generated: set wsyxkwqqsr, 7 cases. Do not edit by hand.
enum BattleValueBuffer : int8_t { battle_value_owner, battle_value_bar };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BattleValueRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BattleValueCase {
    BattleValueRef root{};
    int32_t amount{};
    int32_t bar_now{};
    int32_t bar_step{};
    int32_t bar_limit{};
    /// Index into battle_value_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into battle_value_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BattleValueCase battle_value_cases[] = {
    {{battle_value_owner, 0}, -1, 4, 287454020, 50, 0, 0, 0, 2},
    {{battle_value_owner, 0}, 0, 4, 287454020, 50, 0, 1, 2, 2},
    {{battle_value_owner, 0}, 1, 4, 287454020, 50, 1, 1, 4, 2},
    {{battle_value_owner, 0}, 49, 4, 287454020, 50, 2, 1, 6, 2},
    {{battle_value_owner, 0}, 50, 4, 287454020, 50, 3, 1, 8, 2},
    {{battle_value_owner, 0}, 51, 4, 287454020, 50, 4, 0, 10, 2},
    {{battle_value_owner, 0}, 37, 4, 287454020, 50, 4, 0, 12, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BattleValueChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BattleValueChange battle_value_changes[] = {
    {battle_value_bar, 121, 0x00},
    {battle_value_bar, 121, 0x01},
    {battle_value_bar, 121, 0x31},
    {battle_value_bar, 121, 0x32},
};

enum BattleValueCalled : uint8_t { battle_value_calls_find, battle_value_calls_cast_window };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BattleValueCall {
    BattleValueCalled called{};
    uint8_t argument_count{};
    BattleValueRef arguments[5]{};
    BattleValueRef result{};
};

inline constexpr BattleValueCall battle_value_calls[] = {
    {battle_value_calls_find,
     3,
     {{battle_value_owner, 0}, {-3, 0}, {-3, 0}},
     {battle_value_bar, 0}},
    {battle_value_calls_cast_window,
     5,
     {{battle_value_bar, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_value_bar, 0}},
    {battle_value_calls_find,
     3,
     {{battle_value_owner, 0}, {-3, 0}, {-3, 0}},
     {battle_value_bar, 0}},
    {battle_value_calls_cast_window,
     5,
     {{battle_value_bar, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_value_bar, 0}},
    {battle_value_calls_find,
     3,
     {{battle_value_owner, 0}, {-3, 0}, {-3, 0}},
     {battle_value_bar, 0}},
    {battle_value_calls_cast_window,
     5,
     {{battle_value_bar, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_value_bar, 0}},
    {battle_value_calls_find,
     3,
     {{battle_value_owner, 0}, {-3, 0}, {-3, 0}},
     {battle_value_bar, 0}},
    {battle_value_calls_cast_window,
     5,
     {{battle_value_bar, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_value_bar, 0}},
    {battle_value_calls_find,
     3,
     {{battle_value_owner, 0}, {-3, 0}, {-3, 0}},
     {battle_value_bar, 0}},
    {battle_value_calls_cast_window,
     5,
     {{battle_value_bar, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_value_bar, 0}},
    {battle_value_calls_find,
     3,
     {{battle_value_owner, 0}, {-3, 0}, {-3, 0}},
     {battle_value_bar, 0}},
    {battle_value_calls_cast_window,
     5,
     {{battle_value_bar, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {battle_value_bar, 0}},
    {battle_value_calls_find, 3, {{battle_value_owner, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {battle_value_calls_cast_window, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases wsyxkwqqsr.
// Reference cases, generated: set jwthgxrztn, 3 cases. Do not edit by hand.
enum BattleWindowsBuffer : int8_t {
    battle_windows_root,
    battle_windows_order,
    battle_windows_windows
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BattleWindowsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BattleWindowsCase {
    BattleWindowsRef root_first{};
    BattleWindowsRef root_last{};
    BattleWindowsRef order_items[4]{};
    /// Index into battle_windows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into battle_windows_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BattleWindowsCase battle_windows_cases[] = {
    {{battle_windows_order, 4},
     {battle_windows_order, 4},
     {{battle_windows_windows, 363},
      {battle_windows_windows, 242},
      {battle_windows_windows, 0},
      {battle_windows_windows, 121}},
     0,
     0,
     0,
     5},
    {{battle_windows_order, 4},
     {battle_windows_order, 8},
     {{battle_windows_windows, 363},
      {battle_windows_windows, 242},
      {battle_windows_windows, 0},
      {battle_windows_windows, 121}},
     0,
     1,
     5,
     5},
    {{battle_windows_order, 4},
     {battle_windows_order, 16},
     {{battle_windows_windows, 363},
      {battle_windows_windows, 242},
      {battle_windows_windows, 0},
      {battle_windows_windows, 121}},
     1,
     3,
     10,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BattleWindowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BattleWindowsChange battle_windows_changes[] = {
    {battle_windows_windows, 265, 0x01},
    {battle_windows_windows, 23, 0x01},
    {battle_windows_windows, 144, 0x01},
    {battle_windows_windows, 265, 0x01},
};

enum BattleWindowsCalled : uint8_t {
    battle_windows_calls_gate,
    battle_windows_calls_lock,
    battle_windows_calls_unlock,
    battle_windows_calls_root_window
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BattleWindowsCall {
    BattleWindowsCalled called{};
    uint8_t argument_count{};
    BattleWindowsRef arguments[1]{};
    BattleWindowsRef result{};
};

inline constexpr BattleWindowsCall battle_windows_calls[] = {
    {battle_windows_calls_gate, 0, {}, {-1, 23}},
    {battle_windows_calls_lock, 1, {{-1, 23}}, {-1, 84}},
    {battle_windows_calls_root_window, 0, {}, {battle_windows_root, 0}},
    {battle_windows_calls_gate, 0, {}, {-1, 23}},
    {battle_windows_calls_unlock, 1, {{-1, 23}}, {-1, 0}},
    {battle_windows_calls_gate, 0, {}, {-1, 23}},
    {battle_windows_calls_lock, 1, {{-1, 23}}, {-1, 84}},
    {battle_windows_calls_root_window, 0, {}, {battle_windows_root, 0}},
    {battle_windows_calls_gate, 0, {}, {-1, 23}},
    {battle_windows_calls_unlock, 1, {{-1, 23}}, {-1, 0}},
    {battle_windows_calls_gate, 0, {}, {-1, 23}},
    {battle_windows_calls_lock, 1, {{-1, 23}}, {-1, 84}},
    {battle_windows_calls_root_window, 0, {}, {battle_windows_root, 0}},
    {battle_windows_calls_gate, 0, {}, {-1, 23}},
    {battle_windows_calls_unlock, 1, {{-1, 23}}, {-1, 0}},
};
// End of reference cases jwthgxrztn.

namespace battle_tests {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui;

/// Checks all the bytes the call wrote and all the bytes it left alone.
template <typename T, typename Changes>
void check_bytes(const T& actual, T before, Changes changes, int buffer) {
    auto* bytes = reinterpret_cast<uint8_t*>(&before);
    for (auto change : changes) {
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < sizeof(T));
            if (change.offset < sizeof(T))
                bytes[change.offset] = change.value;
        }
    }
    OA_CHECK(std::memcmp(&actual, &before, sizeof(T)) == 0);
}

struct RootList {
    std::array<KingdomsWindow, 4> windows{};
    std::array<oa_ref32, 4> refs{};
    std::vector<oa_ref32> visited{};
    std::vector<BattleWindowsCalled> calls{};
    bool locked{};

    void close(const BattleWindowsCase& c) {
        KingdomsUiBlock root{};
        root.begin = static_cast<oa_ref32>(100 + c.root_first.offset);
        root.end = static_cast<oa_ref32>(100 + c.root_last.offset);
        for (size_t i = 0; i < 4; ++i)
            refs[i] = static_cast<oa_ref32>(200 + c.order_items[i].offset);
        std::memset(windows.data(), 0x53, sizeof windows);
        const auto before = windows;
        CommandUi ui{};
        ui.context = this;
        ui.lock = [](void* p) -> oa_ref32 {
            auto& list = *static_cast<RootList*>(p);
            list.calls.push_back(battle_windows_calls_lock);
            list.locked = true;
            return 84;
        };
        ui.unlock = [](void* p) {
            auto& list = *static_cast<RootList*>(p);
            list.calls.push_back(battle_windows_calls_unlock);
            list.locked = false;
        };
        ui.store.context = this;
        ui.store.bytes = [](void* p, oa_ref32 ref) {
            auto& list = *static_cast<RootList*>(p);
            OA_CHECK(list.locked);
            if (ref < 200)
                return reinterpret_cast<uint8_t*>(list.refs.data()) + (ref - 100);
            list.visited.push_back(ref);
            return reinterpret_cast<uint8_t*>(list.windows.data()) + (ref - 200);
        };
        ui_hud_close_all_windows(ui, root);
        check_bytes(
            windows,
            before,
            std::span(battle_windows_changes).subspan(c.first_change, c.change_count),
            battle_windows_windows
        );
        std::vector<BattleWindowsCalled> expected;
        for (auto& call : std::span(battle_windows_calls).subspan(c.first_call, c.call_count)) {
            if (call.called == battle_windows_calls_lock ||
                call.called == battle_windows_calls_unlock)
                expected.push_back(call.called);
        }
        OA_CHECK(calls == expected);
        const std::vector<oa_ref32> order(
            refs.begin() + static_cast<size_t>(c.root_first.offset) / 4,
            refs.begin() + static_cast<size_t>(c.root_last.offset) / 4
        );
        OA_CHECK(visited == order);
    }
};

struct Bar {
    KingdomsWindow owner{};
    KingdomsProgress bar{};
    oa_ref32 child = 37;
    char name[12] = "ProgressBar";
    unsigned checked{};
    unsigned set{};
    CommandUi ui{};
    DesktopHooks hooks{};

    Bar() {
        bar.window.name = 11;
        owner.children_begin = 4;
        owner.children_end = 8;
        ui.store.context = this;
        ui.store.bytes = [](void* p, oa_ref32 ref) {
            auto& f = *static_cast<Bar*>(p);
            OA_CHECK(ref == 4 || ref == f.child);
            return ref == 4 ? reinterpret_cast<uint8_t*>(&f.child)
                            : reinterpret_cast<uint8_t*>(&f.bar);
        };
        ui.store.reference_of = [](void* p, const void* ptr) {
            auto& f = *static_cast<Bar*>(p);
            OA_CHECK(ptr == &f.bar);
            return f.child;
        };
        ui.store.name_text = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 11);
            return static_cast<Bar*>(p)->name;
        };
        ui.hooks.context = this;
        ui.hooks.is_class = [](void* p, oa_ref32 ref, const char* kind) {
            auto& f = *static_cast<Bar*>(p);
            OA_CHECK(ref == f.child);
            ++f.checked;
            return std::strcmp(kind, "Progress") == 0;
        };
        hooks.context = this;
        hooks.progress_value = [](void* p, KingdomsProgress& control, int32_t value) {
            auto& f = *static_cast<Bar*>(p);
            OA_CHECK(&control == &f.bar);
            ++f.set;
            if (value >= 0 && value <= control.range)
                control.value = value;
        };
    }
};

template <typename Cases, typename Calls, typename Changes, typename Action>
void check_progress(
    const Cases& cases, const Calls& calls, const Changes& changes, Action action, bool sets_value
) {
    for (const auto& c : cases) {
        Bar f;
        f.bar.value = c.bar_now;
        f.bar.block_after_value = c.bar_step;
        f.bar.range = c.bar_limit;
        const auto before = f.bar;
        const auto lookup = std::span(calls).subspan(c.first_call, c.call_count);
        OA_CHECK(lookup.front().arguments[0].buffer == c.root.buffer);
        const bool found = lookup.back().result.buffer >= 0;
        if (!found)
            f.owner.children_end = f.owner.children_begin;
        action(f, c.amount);
        OA_CHECK(f.checked == static_cast<unsigned>(found));
        OA_CHECK(f.set == static_cast<unsigned>(found && sets_value));
        check_bytes(f.bar, before, std::span(changes).subspan(c.first_change, c.change_count), 1);
    }
}

enum class Event {
    mode,
    menu,
    selected,
    clear,
    lock,
    panel,
    drop,
    take,
    apply,
    refresh,
    input,
    cursor,
    unlock
};

struct Call {
    Event event{};
    uint32_t value{};
    bool operator==(const Call&) const = default;
};

struct Battle {
    KingdomsGame game{};
    KingdomsMatchSettings settings{};
    frontend::screens::ScreenMenuState counts{};
    frontend::screens::ScreenHooks screen{};
    frontend::DialogHooks dialogs{};
    gui::DesktopRecords records{};
    ingame_menus::MenuHooks menu_hooks{};
    ingame_menus::Menus menus{game, settings, counts, screen, dialogs, records, menu_hooks};
    ingame_menus::BattleMenu menu{};
    KingdomsWindow desktop{};
    BattleHold hold{};
    CommandUi ui{};
    DesktopHooks hooks{};
    int32_t mode{};
    int32_t menu_cursor{};
    int32_t resting{};
    oa_ref32 service{};
    bool present{};
    uint8_t selected{};
    uint8_t closing{};
    std::vector<Call> actual{};
    std::vector<Call> expected{};

    static Battle& get(void* p) { return *static_cast<Battle*>(p); }

    Battle() {
        dialogs.context = this;
        dialogs.mission_kind = [](void* p, oa_ref32 mission) {
            get(p).actual.push_back({Event::mode, mission});
            return get(p).mode;
        };
        dialogs.find_window = [](void* p, const char* name, const char* type) {
            OA_CHECK(std::strcmp(name, "F2Menu") == 0);
            OA_CHECK(std::strcmp(type, "Dialog") == 0);
            get(p).actual.push_back({Event::menu});
            return &get(p).menu.dialog.help.window;
        };
        records.store.context = this;
        records.store.bytes = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 9);
            return reinterpret_cast<uint8_t*>(&get(p).menu);
        };
        records.store.reference_of = [](void* p, const void* ptr) -> oa_ref32 {
            OA_CHECK(ptr == &get(p).menu);
            return 9;
        };
        records.hooks.is_class = [](void*, oa_ref32 ref, const char* name) {
            return ref == 9 && std::strcmp(name, "F2Menu") == 0;
        };
        screen.text_lock = [](void*) -> oa_ref32 { return 17; };
        screen.text_acquire = [](void*, oa_ref32 ref) { OA_CHECK(ref == 17); };
        screen.text_release = screen.text_acquire;
        screen.parent_enabled = [](void*, const KingdomsWindow& w) { return w.enabled; };
        ui.context = this;
        ui.lock = [](void* p) {
            get(p).actual.push_back({Event::lock});
            return get(p).service;
        };
        ui.unlock = [](void* p) { get(p).actual.push_back({Event::unlock}); };
        ui.desktop = [](void* p) {
            get(p).actual.push_back({Event::panel});
            return get(p).present ? &get(p).desktop : nullptr;
        };
        ui.hooks.context = this;
        ui.hooks.apply_cursor = [](void* p, int32_t id) {
            get(p).actual.push_back({Event::apply, static_cast<uint32_t>(id)});
        };
        hooks.context = this;
        hooks.has_selection = [](void* p) {
            get(p).actual.push_back({Event::selected});
            return get(p).selected;
        };
        hooks.clear_selection_display = [](void* p) { get(p).actual.push_back({Event::clear}); };
        hooks.menu_cursor = [](void* p, const KingdomsGame& g) {
            OA_CHECK(&g == &get(p).game);
            return get(p).menu_cursor;
        };
        hooks.window_cursor = [](void* p, KingdomsWindow& w, int32_t id) {
            OA_CHECK(&w == &get(p).desktop);
            get(p).actual.push_back({Event::drop, static_cast<uint32_t>(w.cursor_id)});
            w.cursor_id = id;
            get(p).actual.push_back({Event::take, static_cast<uint32_t>(id)});
        };
        hooks.refresh_selection = [](void* p) {
            get(p).actual.push_back({Event::refresh});
            get(p).desktop.close = get(p).closing;
        };
        hooks.dispatch_view_input = [](void* p) { get(p).actual.push_back({Event::input}); };
        hooks.resting_cursor = [](void* p, oa_ref32 ref) {
            get(p).actual.push_back({Event::cursor, ref});
            return get(p).resting;
        };
    }

    template <typename Case, typename Calls, typename Changes>
    void run(const Case& c, const Calls& calls, const Changes& changes) {
        hold = {c.saved_paused, c.saved_hidden, c.saved_dismiss, c.saved_refresh};
        game.pause_bit = c.match_pause;
        game.mission = c.match_mission;
        game.link_flags = c.match_link;
        game.restart = c.match_restart;
        menu_cursor = c.match_menu_cursor;
        desktop.close = c.desktop_closing;
        desktop.cursor_id = c.desktop_cursor;
        menu.dialog.help.window.enabled = c.menu_enabled;
        menu.dialog.help.window.close = c.menu_closing;
        const auto before_menu = menu;
        const auto before_game = std::make_unique<KingdomsGame>(game);
        const auto before_hold = hold;
        const auto before_desktop = desktop;
        const auto writes = std::span(changes).subspan(c.first_change, c.change_count);
        for (auto write : writes)
            if (write.buffer == battle_restore_desktop &&
                write.offset == offsetof(KingdomsWindow, close))
                closing = write.value;
        for (const auto& call : std::span(calls).subspan(c.first_call, c.call_count)) {
            const auto value = static_cast<uint32_t>(call.arguments[0].offset);
            const auto result = call.result.offset;
            if constexpr (std::is_same_v<Case, BattleHoldCase>) {
                switch (call.called) {
                case battle_hold_calls_visible:
                case battle_hold_calls_hide:
                    expected.push_back({Event::menu});
                    break;
                case battle_hold_calls_selected:
                    selected = static_cast<uint8_t>(result);
                    expected.push_back({Event::selected});
                    break;
                case battle_hold_calls_clear:
                    expected.push_back({Event::clear});
                    break;
                case battle_hold_calls_mode:
                    mode = static_cast<int32_t>(result);
                    expected.push_back({Event::mode, value});
                    break;
                case battle_hold_calls_lock:
                    service = static_cast<oa_ref32>(result);
                    expected.push_back({Event::lock});
                    break;
                case battle_hold_calls_cast_window:
                    present = call.result.buffer == battle_hold_desktop;
                    expected.push_back({Event::panel});
                    break;
                case battle_hold_calls_drop:
                    expected.push_back({Event::drop, value});
                    break;
                case battle_hold_calls_take:
                    expected.push_back({Event::take, value});
                    break;
                case battle_hold_calls_apply:
                    expected.push_back({Event::apply, value});
                    break;
                case battle_hold_calls_unlock:
                    expected.push_back({Event::unlock});
                    break;
                default:
                    break;
                }
            } else {
                switch (call.called) {
                case battle_restore_calls_show:
                case battle_restore_calls_close_menu:
                    expected.push_back({Event::menu});
                    break;
                case battle_restore_calls_refresh:
                    expected.push_back({Event::refresh});
                    break;
                case battle_restore_calls_input:
                    expected.push_back({Event::input});
                    break;
                case battle_restore_calls_cursor:
                    resting = static_cast<int32_t>(result);
                    expected.push_back({Event::cursor, value});
                    break;
                case battle_restore_calls_mode:
                    mode = static_cast<int32_t>(result);
                    expected.push_back({Event::mode, value});
                    break;
                case battle_restore_calls_lock:
                    service = static_cast<oa_ref32>(result);
                    expected.push_back({Event::lock});
                    break;
                case battle_restore_calls_cast_window:
                    present = call.result.buffer == battle_restore_desktop;
                    expected.push_back({Event::panel});
                    break;
                case battle_restore_calls_drop:
                    expected.push_back({Event::drop, value});
                    break;
                case battle_restore_calls_take:
                    expected.push_back({Event::take, value});
                    break;
                case battle_restore_calls_apply:
                    expected.push_back({Event::apply, value});
                    break;
                case battle_restore_calls_unlock:
                    expected.push_back({Event::unlock});
                    break;
                default:
                    break;
                }
            }
        }
        if constexpr (std::is_same_v<Case, BattleHoldCase>) {
            auto& result = ui_hud_query_desktop_panel(
                ui, menus, hold, c.force, c.hide_menu, c.dismiss_menu, c.unused, hooks
            );
            OA_CHECK(c.result.buffer == battle_hold_saved && &result == &hold);
        } else {
            ui_hud_query_desktop(ui, menus, hold, hooks);
        }
        OA_CHECK(actual == expected);
        check_bytes(hold, before_hold, writes, 0);
        check_bytes(game, *before_game, writes, 1);
        check_bytes(desktop, before_desktop, writes, 2);
        check_bytes(menu, before_menu, writes, 3);
    }
};
} // namespace battle_tests

void test_desktop() {
    using namespace battle_tests;
    for (const auto& c : battle_windows_cases)
        RootList{}.close(c);
    check_progress(
        battle_value_cases,
        battle_value_calls,
        battle_value_changes,
        [](Bar& f, int32_t value) { ui_hud_find_progress_bar(f.ui, f.owner, value, f.hooks); },
        true
    );
    check_progress(
        battle_step_cases,
        battle_step_calls,
        battle_step_changes,
        [](Bar& f, int32_t value) { ui_hud_find_progress(f.ui, f.owner, value); },
        false
    );
    check_progress(
        battle_range_cases,
        battle_range_calls,
        battle_range_changes,
        [](Bar& f, int32_t value) { ui_hud_find_progress_widget(f.ui, f.owner, value); },
        false
    );
    for (const auto& c : battle_hold_cases)
        std::make_unique<Battle>()->run(c, battle_hold_calls, battle_hold_changes);
    for (const auto& c : battle_restore_cases)
        std::make_unique<Battle>()->run(c, battle_restore_calls, battle_restore_changes);
}

// Reference cases, generated: set gsqtxyrjjq, 2 cases. Do not edit by hand.
enum ResetOrdersBuffer : int8_t { reset_orders_summary, reset_orders_root };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ResetOrdersRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ResetOrdersCase {
    ResetOrdersRef self{};
    ResetOrdersRef desktop{};
    int32_t summary_images[12]{};
    /// Index into reset_orders_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ResetOrdersCase reset_orders_cases[] = {
    {{reset_orders_summary, 0},
     {-1, 0},
     {-1515870811,
      -1515870811,
      -1515870811,
      -1515870811,
      -1515870811,
      -1515870811,
      -1515870811,
      -1515870811,
      -1515870811,
      -1515870811,
      -1515870811,
      -1515870811},
     0,
     0},
    {{reset_orders_summary, 0},
     {reset_orders_root, 0},
     {-220, -220, -220, -220, -220, -220, -220, -220, -220, -220, -220, -220},
     0,
     56},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ResetOrdersChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ResetOrdersChange reset_orders_changes[] = {
    {reset_orders_summary, 0, 0x04},   {reset_orders_summary, 1, 0x00},
    {reset_orders_summary, 2, 0x00},   {reset_orders_summary, 3, 0x00},
    {reset_orders_summary, 4, 0x04},   {reset_orders_summary, 5, 0x00},
    {reset_orders_summary, 6, 0x00},   {reset_orders_summary, 7, 0x00},
    {reset_orders_summary, 8, 0x04},   {reset_orders_summary, 9, 0x00},
    {reset_orders_summary, 10, 0x00},  {reset_orders_summary, 11, 0x00},
    {reset_orders_summary, 12, 0x03},  {reset_orders_summary, 13, 0x00},
    {reset_orders_summary, 14, 0x00},  {reset_orders_summary, 15, 0x00},
    {reset_orders_summary, 16, 0x00},  {reset_orders_summary, 17, 0x00},
    {reset_orders_summary, 18, 0x00},  {reset_orders_summary, 19, 0x00},
    {reset_orders_summary, 20, 0x00},  {reset_orders_summary, 21, 0x00},
    {reset_orders_summary, 22, 0x00},  {reset_orders_summary, 23, 0x00},
    {reset_orders_summary, 24, 0x00},  {reset_orders_summary, 25, 0x00},
    {reset_orders_summary, 26, 0x00},  {reset_orders_summary, 27, 0x00},
    {reset_orders_summary, 28, 0x00},  {reset_orders_summary, 29, 0x00},
    {reset_orders_summary, 30, 0x00},  {reset_orders_summary, 31, 0x00},
    {reset_orders_summary, 32, 0x00},  {reset_orders_summary, 33, 0x00},
    {reset_orders_summary, 34, 0x01},  {reset_orders_summary, 35, 0x01},
    {reset_orders_summary, 36, 0x00},  {reset_orders_summary, 37, 0x00},
    {reset_orders_summary, 38, 0x00},  {reset_orders_summary, 39, 0x00},
    {reset_orders_summary, 40, 0x00},  {reset_orders_summary, 41, 0x00},
    {reset_orders_summary, 42, 0xff},  {reset_orders_summary, 46, 0xff},
    {reset_orders_summary, 50, 0xff},  {reset_orders_summary, 54, 0xff},
    {reset_orders_summary, 58, 0xff},  {reset_orders_summary, 62, 0xff},
    {reset_orders_summary, 66, 0xff},  {reset_orders_summary, 70, 0xff},
    {reset_orders_summary, 74, 0xff},  {reset_orders_summary, 78, 0xff},
    {reset_orders_summary, 82, 0xff},  {reset_orders_summary, 86, 0xff},
    {reset_orders_summary, 138, 0x00}, {reset_orders_summary, 139, 0x02},
};

// End of reference cases gsqtxyrjjq.
// Reference cases, generated: set mwyxtzjkmg, 31 cases. Do not edit by hand.
enum MergeOrdersBuffer : int8_t {
    merge_orders_summary,
    merge_orders_root,
    merge_orders_unit,
    merge_orders_definition,
    merge_orders_first,
    merge_orders_second,
    merge_orders_third,
    merge_orders_text
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MergeOrdersRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MergeOrdersCase {
    const char* name{};
    MergeOrdersRef self{};
    MergeOrdersRef desktop{};
    MergeOrdersRef selected{};
    uint32_t summary_orders[7]{};
    uint8_t summary_available[10]{};
    uint32_t summary_count{};
    int32_t summary_images[12]{};
    uint16_t summary_type{};
    MergeOrdersRef summary_label{};
    uint32_t summary_length{};
    uint32_t summary_capacity{};
    uint16_t unit_type{};
    MergeOrdersRef unit_first{};
    MergeOrdersRef unit_second{};
    MergeOrdersRef unit_third{};
    MergeOrdersRef unit_definition{};
    uint8_t unit_activity{};
    uint32_t unit_flags{};
    /// Bit pattern.
    uint32_t definition_cloak_cost{};
    uint32_t definition_traits{};
    uint32_t definition_capabilities{};
    uint8_t first_name[8]{};
    uint32_t first_buttons[4]{};
    uint8_t second_name[8]{};
    uint32_t second_buttons[4]{};
    uint8_t third_name[8]{};
    uint32_t third_buttons[4]{};
    uint8_t text_share{};
    /// Index into merge_orders_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into merge_orders_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MergeOrdersCase merge_orders_cases[] = {
    {"no desktop",
     {merge_orders_summary, 0},
     {-1, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     0u,
     0x3f800000u,
     0u,
     0u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     0,
     0,
     0,
     0},
    {"all commands",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {-1, 0},
     0u,
     0u,
     17u,
     {merge_orders_first, 0},
     {merge_orders_second, 0},
     {merge_orders_third, 0},
     {merge_orders_definition, 0},
     135u,
     2149974528u,
     0x3f800000u,
     65536u,
     28671u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     0,
     103,
     0,
     19},
    {"no cloak",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     0u,
     0x00000000u,
     0u,
     0u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     103,
     6,
     19,
     4},
    {"mixed",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {1u, 2u, 2u, 0u, 1u, 7u, 1u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     1u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     17u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     1075380224u,
     0x3f800000u,
     65536u,
     15u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     109,
     9,
     23,
     0},
    {"same",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {2u, 1u, 1u, 1u, 2u, 7u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     1u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     17u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     1075380224u,
     0x3f800000u,
     65536u,
     15u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     118,
     3,
     23,
     0},
    {"different type",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {2u, 1u, 1u, 1u, 2u, 7u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     1u,
     {-2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9},
     18u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     1075380736u,
     0x3f800000u,
     65536u,
     1024u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     121,
     46,
     23,
     15},
    {"last slot",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {2u, 1u, 1u, 1u, 2u, 7u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     1u,
     {-13, -12, -11, -10, -9, -8, -7, -6, -5, -4, -3, -2},
     17u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     254u,
     3221225472u,
     0x3f800000u,
     65536u,
     2057u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     167,
     17,
     38,
     16},
    {"unavailable",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {0u, 0u, 0u, 1u, 0u, 0u, 3u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     0u,
     0x3f800000u,
     65536u,
     28416u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     184,
     8,
     54,
     4},
    {"only second",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {merge_orders_second, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     1075085824u,
     0x3f800000u,
     65536u,
     2178u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     192,
     38,
     58,
     9},
    {"wrapped count",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     4294967295u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     0u,
     0xc0400000u,
     0u,
     1u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     230,
     10,
     67,
     4},
    {"unordered cost",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     0u,
     0x7fc00000u,
     0u,
     2u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     240,
     7,
     71,
     4},
    {"tiniest cost",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     512u,
     0x00000001u,
     0u,
     4u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     247,
     7,
     75,
     4},
    {"idle",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     254u,
     0u,
     0x3f800000u,
     0u,
     8u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     254,
     6,
     79,
     4},
    {"move",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     0u,
     0x3f800000u,
     0u,
     256u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     260,
     6,
     83,
     4},
    {"guard",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     0u,
     0x3f800000u,
     0u,
     64u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     266,
     6,
     87,
     4},
    {"stop",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     0u,
     0x3f800000u,
     0u,
     16u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     272,
     6,
     91,
     4},
    {"attack",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     0u,
     0x3f800000u,
     0u,
     32u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     278,
     6,
     95,
     4},
    {"capture",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     0u,
     0x3f800000u,
     0u,
     8192u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     284,
     6,
     99,
     4},
    {"load",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     0u,
     0x3f800000u,
     0u,
     512u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     290,
     6,
     103,
     4},
    {"blast",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     0u,
     0x3f800000u,
     0u,
     16384u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     296,
     6,
     107,
     4},
    {"all retained",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u},
     2u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     17u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     0u,
     0x3f800000u,
     0u,
     3072u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     302,
     1,
     111,
     4},
    {"mixed stays mixed",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {3u, 3u, 3u, 2u, 4u, 7u, 2u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     2u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     0u,
     0x3f800000u,
     65536u,
     15u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     303,
     5,
     115,
     0},
    {"card with missing labels",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {-1, 0},
     0u,
     0u,
     17u,
     {-1, 0},
     {-1, 0},
     {merge_orders_third, 0},
     {merge_orders_definition, 0},
     135u,
     0u,
     0x3f800000u,
     65536u,
     0u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     204u,
     308,
     36,
     115,
     9},
    {"exact reuse",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {merge_orders_text, 101},
     2u,
     4u,
     17u,
     {merge_orders_first, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     3145728u,
     0x3f800000u,
     65536u,
     1024u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     0u,
     344,
     28,
     124,
     8},
    {"replace long",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {merge_orders_text, 101},
     2u,
     32u,
     17u,
     {merge_orders_first, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     3145728u,
     0x3f800000u,
     65536u,
     1024u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     255u,
     372,
     31,
     132,
     10},
    {"too short",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {merge_orders_text, 101},
     2u,
     3u,
     17u,
     {merge_orders_first, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     3145728u,
     0x3f800000u,
     65536u,
     1024u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     0u,
     403,
     31,
     142,
     10},
    {"shared",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {merge_orders_text, 101},
     2u,
     31u,
     17u,
     {merge_orders_first, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     3145728u,
     0x3f800000u,
     65536u,
     1024u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     1u,
     434,
     31,
     152,
     9},
    {"many owners",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {merge_orders_text, 101},
     2u,
     31u,
     17u,
     {merge_orders_first, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     3145728u,
     0x3f800000u,
     65536u,
     1024u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     254u,
     465,
     31,
     161,
     9},
    {"shared empty",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {merge_orders_text, 101},
     2u,
     31u,
     17u,
     {merge_orders_first, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     3145728u,
     0x3f800000u,
     65536u,
     1024u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     3u,
     496,
     28,
     170,
     8},
    {"empty label",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {merge_orders_text, 101},
     2u,
     31u,
     17u,
     {merge_orders_first, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     3145728u,
     0x3f800000u,
     65536u,
     1024u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     0u,
     524,
     27,
     178,
     9},
    {"reuse locked",
     {merge_orders_summary, 0},
     {merge_orders_root, 0},
     {merge_orders_unit, 0},
     {4u, 4u, 4u, 3u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 1u, 1u, 0u, 0u},
     0u,
     {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
     512u,
     {merge_orders_text, 101},
     2u,
     31u,
     17u,
     {merge_orders_first, 0},
     {-1, 0},
     {-1, 0},
     {merge_orders_definition, 0},
     135u,
     3145728u,
     0x3f800000u,
     65536u,
     1024u,
     {71u, 111u, 108u, 100u, 0u, 0u, 0u, 0u},
     {31u, 32u, 33u, 34u},
     {83u, 105u, 108u, 118u, 101u, 114u, 0u, 0u},
     {41u, 42u, 43u, 44u},
     {67u, 111u, 112u, 112u, 101u, 114u, 0u, 0u},
     {51u, 52u, 53u, 54u},
     255u,
     551,
     28,
     187,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MergeOrdersChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MergeOrdersChange merge_orders_changes[] = {
    {merge_orders_summary, 0, 0x01},   {merge_orders_summary, 4, 0x02},
    {merge_orders_summary, 8, 0x02},   {merge_orders_summary, 12, 0x01},
    {merge_orders_summary, 16, 0x03},  {merge_orders_summary, 20, 0x07},
    {merge_orders_summary, 24, 0x01},  {merge_orders_summary, 28, 0x01},
    {merge_orders_summary, 29, 0x01},  {merge_orders_summary, 30, 0x01},
    {merge_orders_summary, 31, 0x01},  {merge_orders_summary, 32, 0x01},
    {merge_orders_summary, 33, 0x01},  {merge_orders_summary, 36, 0x01},
    {merge_orders_summary, 37, 0x01},  {merge_orders_summary, 38, 0x01},
    {merge_orders_summary, 42, 0x64},  {merge_orders_summary, 43, 0x00},
    {merge_orders_summary, 44, 0x00},  {merge_orders_summary, 45, 0x00},
    {merge_orders_summary, 46, 0x65},  {merge_orders_summary, 47, 0x00},
    {merge_orders_summary, 48, 0x00},  {merge_orders_summary, 49, 0x00},
    {merge_orders_summary, 50, 0x66},  {merge_orders_summary, 51, 0x00},
    {merge_orders_summary, 52, 0x00},  {merge_orders_summary, 53, 0x00},
    {merge_orders_summary, 54, 0x67},  {merge_orders_summary, 55, 0x00},
    {merge_orders_summary, 56, 0x00},  {merge_orders_summary, 57, 0x00},
    {merge_orders_summary, 58, 0x68},  {merge_orders_summary, 59, 0x00},
    {merge_orders_summary, 60, 0x00},  {merge_orders_summary, 61, 0x00},
    {merge_orders_summary, 62, 0x69},  {merge_orders_summary, 63, 0x00},
    {merge_orders_summary, 64, 0x00},  {merge_orders_summary, 65, 0x00},
    {merge_orders_summary, 66, 0x6a},  {merge_orders_summary, 67, 0x00},
    {merge_orders_summary, 68, 0x00},  {merge_orders_summary, 69, 0x00},
    {merge_orders_summary, 70, 0x6b},  {merge_orders_summary, 71, 0x00},
    {merge_orders_summary, 72, 0x00},  {merge_orders_summary, 73, 0x00},
    {merge_orders_summary, 74, 0x6c},  {merge_orders_summary, 75, 0x00},
    {merge_orders_summary, 76, 0x00},  {merge_orders_summary, 77, 0x00},
    {merge_orders_summary, 78, 0x6d},  {merge_orders_summary, 79, 0x00},
    {merge_orders_summary, 80, 0x00},  {merge_orders_summary, 81, 0x00},
    {merge_orders_summary, 82, 0x6e},  {merge_orders_summary, 83, 0x00},
    {merge_orders_summary, 84, 0x00},  {merge_orders_summary, 85, 0x00},
    {merge_orders_summary, 86, 0x6f},  {merge_orders_summary, 87, 0x00},
    {merge_orders_summary, 88, 0x00},  {merge_orders_summary, 89, 0x00},
    {merge_orders_summary, 94, 0x01},  {merge_orders_summary, 95, 0x1a},
    {merge_orders_summary, 97, 0x38},  {merge_orders_summary, 98, 0x04},
    {merge_orders_summary, 102, 0x1f}, {merge_orders_summary, 110, 0x22},
    {merge_orders_summary, 111, 0x1a}, {merge_orders_summary, 113, 0x38},
    {merge_orders_summary, 114, 0x06}, {merge_orders_summary, 118, 0x1f},
    {merge_orders_summary, 126, 0x43}, {merge_orders_summary, 127, 0x1a},
    {merge_orders_summary, 129, 0x38}, {merge_orders_summary, 130, 0x06},
    {merge_orders_summary, 134, 0x1f}, {merge_orders_summary, 138, 0x11},
    {merge_orders_summary, 139, 0x00}, {merge_orders_text, 0, 0x00},
    {merge_orders_text, 1, 0x47},      {merge_orders_text, 2, 0x6f},
    {merge_orders_text, 3, 0x6c},      {merge_orders_text, 4, 0x64},
    {merge_orders_text, 5, 0x00},      {merge_orders_text, 33, 0x00},
    {merge_orders_text, 34, 0x53},     {merge_orders_text, 35, 0x69},
    {merge_orders_text, 36, 0x6c},     {merge_orders_text, 37, 0x76},
    {merge_orders_text, 38, 0x65},     {merge_orders_text, 39, 0x72},
    {merge_orders_text, 40, 0x00},     {merge_orders_text, 66, 0x00},
    {merge_orders_text, 67, 0x43},     {merge_orders_text, 68, 0x6f},
    {merge_orders_text, 69, 0x70},     {merge_orders_text, 70, 0x70},
    {merge_orders_text, 71, 0x65},     {merge_orders_text, 72, 0x72},
    {merge_orders_text, 73, 0x00},     {merge_orders_summary, 24, 0x03},
    {merge_orders_summary, 34, 0x00},  {merge_orders_summary, 35, 0x00},
    {merge_orders_summary, 38, 0x01},  {merge_orders_summary, 138, 0x11},
    {merge_orders_summary, 139, 0x00}, {merge_orders_summary, 0, 0x03},
    {merge_orders_summary, 4, 0x03},   {merge_orders_summary, 8, 0x03},
    {merge_orders_summary, 12, 0x02},  {merge_orders_summary, 16, 0x04},
    {merge_orders_summary, 24, 0x02},  {merge_orders_summary, 34, 0x00},
    {merge_orders_summary, 35, 0x00},  {merge_orders_summary, 38, 0x02},
    {merge_orders_summary, 34, 0x00},  {merge_orders_summary, 35, 0x00},
    {merge_orders_summary, 38, 0x02},  {merge_orders_summary, 16, 0x00},
    {merge_orders_summary, 24, 0x02},  {merge_orders_summary, 35, 0x00},
    {merge_orders_summary, 38, 0x02},  {merge_orders_summary, 42, 0xff},
    {merge_orders_summary, 50, 0xff},  {merge_orders_summary, 51, 0xff},
    {merge_orders_summary, 52, 0xff},  {merge_orders_summary, 53, 0xff},
    {merge_orders_summary, 54, 0xff},  {merge_orders_summary, 55, 0xff},
    {merge_orders_summary, 56, 0xff},  {merge_orders_summary, 57, 0xff},
    {merge_orders_summary, 58, 0xff},  {merge_orders_summary, 59, 0xff},
    {merge_orders_summary, 60, 0xff},  {merge_orders_summary, 61, 0xff},
    {merge_orders_summary, 62, 0xff},  {merge_orders_summary, 63, 0xff},
    {merge_orders_summary, 64, 0xff},  {merge_orders_summary, 65, 0xff},
    {merge_orders_summary, 66, 0xff},  {merge_orders_summary, 67, 0xff},
    {merge_orders_summary, 68, 0xff},  {merge_orders_summary, 69, 0xff},
    {merge_orders_summary, 70, 0xff},  {merge_orders_summary, 71, 0xff},
    {merge_orders_summary, 72, 0xff},  {merge_orders_summary, 73, 0xff},
    {merge_orders_summary, 74, 0xff},  {merge_orders_summary, 75, 0xff},
    {merge_orders_summary, 76, 0xff},  {merge_orders_summary, 77, 0xff},
    {merge_orders_summary, 78, 0xff},  {merge_orders_summary, 79, 0xff},
    {merge_orders_summary, 80, 0xff},  {merge_orders_summary, 81, 0xff},
    {merge_orders_summary, 82, 0xff},  {merge_orders_summary, 83, 0xff},
    {merge_orders_summary, 84, 0xff},  {merge_orders_summary, 85, 0xff},
    {merge_orders_summary, 86, 0xff},  {merge_orders_summary, 87, 0xff},
    {merge_orders_summary, 88, 0xff},  {merge_orders_summary, 89, 0xff},
    {merge_orders_summary, 138, 0x00}, {merge_orders_summary, 4, 0x03},
    {merge_orders_summary, 12, 0x02},  {merge_orders_summary, 16, 0x00},
    {merge_orders_summary, 34, 0x00},  {merge_orders_summary, 38, 0x02},
    {merge_orders_summary, 42, 0xff},  {merge_orders_summary, 46, 0xff},
    {merge_orders_summary, 50, 0xff},  {merge_orders_summary, 54, 0xff},
    {merge_orders_summary, 58, 0xff},  {merge_orders_summary, 62, 0xff},
    {merge_orders_summary, 66, 0xff},  {merge_orders_summary, 70, 0xff},
    {merge_orders_summary, 74, 0xff},  {merge_orders_summary, 78, 0xff},
    {merge_orders_summary, 82, 0xff},  {merge_orders_summary, 86, 0xff},
    {merge_orders_summary, 16, 0x01},  {merge_orders_summary, 30, 0x01},
    {merge_orders_summary, 33, 0x01},  {merge_orders_summary, 36, 0x01},
    {merge_orders_summary, 37, 0x01},  {merge_orders_summary, 38, 0x02},
    {merge_orders_summary, 138, 0x11}, {merge_orders_summary, 139, 0x00},
    {merge_orders_summary, 0, 0x01},   {merge_orders_summary, 16, 0x02},
    {merge_orders_summary, 20, 0x02},  {merge_orders_summary, 24, 0x01},
    {merge_orders_summary, 32, 0x01},  {merge_orders_summary, 34, 0x00},
    {merge_orders_summary, 38, 0x01},  {merge_orders_summary, 58, 0x64},
    {merge_orders_summary, 59, 0x00},  {merge_orders_summary, 60, 0x00},
    {merge_orders_summary, 61, 0x00},  {merge_orders_summary, 62, 0x65},
    {merge_orders_summary, 63, 0x00},  {merge_orders_summary, 64, 0x00},
    {merge_orders_summary, 65, 0x00},  {merge_orders_summary, 66, 0x66},
    {merge_orders_summary, 67, 0x00},  {merge_orders_summary, 68, 0x00},
    {merge_orders_summary, 69, 0x00},  {merge_orders_summary, 70, 0x67},
    {merge_orders_summary, 71, 0x00},  {merge_orders_summary, 72, 0x00},
    {merge_orders_summary, 73, 0x00},  {merge_orders_summary, 110, 0x01},
    {merge_orders_summary, 111, 0x1a}, {merge_orders_summary, 113, 0x38},
    {merge_orders_summary, 114, 0x06}, {merge_orders_summary, 118, 0x1f},
    {merge_orders_summary, 138, 0x11}, {merge_orders_summary, 139, 0x00},
    {merge_orders_text, 0, 0x00},      {merge_orders_text, 1, 0x53},
    {merge_orders_text, 2, 0x69},      {merge_orders_text, 3, 0x6c},
    {merge_orders_text, 4, 0x76},      {merge_orders_text, 5, 0x65},
    {merge_orders_text, 6, 0x72},      {merge_orders_text, 7, 0x00},
    {merge_orders_summary, 4, 0x00},   {merge_orders_summary, 24, 0x03},
    {merge_orders_summary, 34, 0x00},  {merge_orders_summary, 35, 0x00},
    {merge_orders_summary, 38, 0x00},  {merge_orders_summary, 39, 0x00},
    {merge_orders_summary, 40, 0x00},  {merge_orders_summary, 41, 0x00},
    {merge_orders_summary, 138, 0x11}, {merge_orders_summary, 139, 0x00},
    {merge_orders_summary, 0, 0x00},   {merge_orders_summary, 24, 0x03},
    {merge_orders_summary, 34, 0x00},  {merge_orders_summary, 35, 0x00},
    {merge_orders_summary, 38, 0x01},  {merge_orders_summary, 138, 0x11},
    {merge_orders_summary, 139, 0x00}, {merge_orders_summary, 8, 0x00},
    {merge_orders_summary, 24, 0x01},  {merge_orders_summary, 34, 0x00},
    {merge_orders_summary, 35, 0x00},  {merge_orders_summary, 38, 0x01},
    {merge_orders_summary, 138, 0x11}, {merge_orders_summary, 139, 0x00},
    {merge_orders_summary, 12, 0x00},  {merge_orders_summary, 34, 0x00},
    {merge_orders_summary, 35, 0x00},  {merge_orders_summary, 38, 0x01},
    {merge_orders_summary, 138, 0x11}, {merge_orders_summary, 139, 0x00},
    {merge_orders_summary, 30, 0x01},  {merge_orders_summary, 34, 0x00},
    {merge_orders_summary, 35, 0x00},  {merge_orders_summary, 38, 0x01},
    {merge_orders_summary, 138, 0x11}, {merge_orders_summary, 139, 0x00},
    {merge_orders_summary, 31, 0x01},  {merge_orders_summary, 34, 0x00},
    {merge_orders_summary, 35, 0x00},  {merge_orders_summary, 38, 0x01},
    {merge_orders_summary, 138, 0x11}, {merge_orders_summary, 139, 0x00},
    {merge_orders_summary, 28, 0x01},  {merge_orders_summary, 34, 0x00},
    {merge_orders_summary, 35, 0x00},  {merge_orders_summary, 38, 0x01},
    {merge_orders_summary, 138, 0x11}, {merge_orders_summary, 139, 0x00},
    {merge_orders_summary, 29, 0x01},  {merge_orders_summary, 34, 0x00},
    {merge_orders_summary, 35, 0x00},  {merge_orders_summary, 38, 0x01},
    {merge_orders_summary, 138, 0x11}, {merge_orders_summary, 139, 0x00},
    {merge_orders_summary, 34, 0x00},  {merge_orders_summary, 35, 0x00},
    {merge_orders_summary, 36, 0x01},  {merge_orders_summary, 38, 0x01},
    {merge_orders_summary, 138, 0x11}, {merge_orders_summary, 139, 0x00},
    {merge_orders_summary, 33, 0x01},  {merge_orders_summary, 34, 0x00},
    {merge_orders_summary, 35, 0x00},  {merge_orders_summary, 38, 0x01},
    {merge_orders_summary, 138, 0x11}, {merge_orders_summary, 139, 0x00},
    {merge_orders_summary, 34, 0x00},  {merge_orders_summary, 35, 0x00},
    {merge_orders_summary, 37, 0x01},  {merge_orders_summary, 38, 0x01},
    {merge_orders_summary, 138, 0x11}, {merge_orders_summary, 139, 0x00},
    {merge_orders_summary, 38, 0x03},  {merge_orders_summary, 34, 0x00},
    {merge_orders_summary, 35, 0x00},  {merge_orders_summary, 38, 0x03},
    {merge_orders_summary, 138, 0x11}, {merge_orders_summary, 139, 0x00},
    {merge_orders_summary, 16, 0x01},  {merge_orders_summary, 20, 0x04},
    {merge_orders_summary, 34, 0x00},  {merge_orders_summary, 35, 0x00},
    {merge_orders_summary, 38, 0x01},  {merge_orders_summary, 74, 0x64},
    {merge_orders_summary, 75, 0x00},  {merge_orders_summary, 76, 0x00},
    {merge_orders_summary, 77, 0x00},  {merge_orders_summary, 78, 0x65},
    {merge_orders_summary, 79, 0x00},  {merge_orders_summary, 80, 0x00},
    {merge_orders_summary, 81, 0x00},  {merge_orders_summary, 82, 0x66},
    {merge_orders_summary, 83, 0x00},  {merge_orders_summary, 84, 0x00},
    {merge_orders_summary, 85, 0x00},  {merge_orders_summary, 86, 0x67},
    {merge_orders_summary, 87, 0x00},  {merge_orders_summary, 88, 0x00},
    {merge_orders_summary, 89, 0x00},  {merge_orders_summary, 126, 0x01},
    {merge_orders_summary, 127, 0x1a}, {merge_orders_summary, 129, 0x38},
    {merge_orders_summary, 130, 0x06}, {merge_orders_summary, 134, 0x1f},
    {merge_orders_summary, 138, 0x11}, {merge_orders_summary, 139, 0x00},
    {merge_orders_text, 0, 0x00},      {merge_orders_text, 1, 0x43},
    {merge_orders_text, 2, 0x6f},      {merge_orders_text, 3, 0x70},
    {merge_orders_text, 4, 0x70},      {merge_orders_text, 5, 0x65},
    {merge_orders_text, 6, 0x72},      {merge_orders_text, 7, 0x00},
    {merge_orders_summary, 16, 0x01},  {merge_orders_summary, 20, 0x01},
    {merge_orders_summary, 35, 0x00},  {merge_orders_summary, 38, 0x01},
    {merge_orders_summary, 42, 0x64},  {merge_orders_summary, 43, 0x00},
    {merge_orders_summary, 44, 0x00},  {merge_orders_summary, 45, 0x00},
    {merge_orders_summary, 46, 0x65},  {merge_orders_summary, 47, 0x00},
    {merge_orders_summary, 48, 0x00},  {merge_orders_summary, 49, 0x00},
    {merge_orders_summary, 50, 0x66},  {merge_orders_summary, 51, 0x00},
    {merge_orders_summary, 52, 0x00},  {merge_orders_summary, 53, 0x00},
    {merge_orders_summary, 54, 0x67},  {merge_orders_summary, 55, 0x00},
    {merge_orders_summary, 56, 0x00},  {merge_orders_summary, 57, 0x00},
    {merge_orders_summary, 98, 0x04},  {merge_orders_summary, 138, 0x11},
    {merge_orders_summary, 139, 0x00}, {merge_orders_text, 101, 0x47},
    {merge_orders_text, 102, 0x6f},    {merge_orders_text, 103, 0x6c},
    {merge_orders_text, 104, 0x64},    {merge_orders_text, 105, 0x00},
    {merge_orders_summary, 16, 0x01},  {merge_orders_summary, 20, 0x01},
    {merge_orders_summary, 35, 0x00},  {merge_orders_summary, 38, 0x01},
    {merge_orders_summary, 42, 0x64},  {merge_orders_summary, 43, 0x00},
    {merge_orders_summary, 44, 0x00},  {merge_orders_summary, 45, 0x00},
    {merge_orders_summary, 46, 0x65},  {merge_orders_summary, 47, 0x00},
    {merge_orders_summary, 48, 0x00},  {merge_orders_summary, 49, 0x00},
    {merge_orders_summary, 50, 0x66},  {merge_orders_summary, 51, 0x00},
    {merge_orders_summary, 52, 0x00},  {merge_orders_summary, 53, 0x00},
    {merge_orders_summary, 54, 0x67},  {merge_orders_summary, 55, 0x00},
    {merge_orders_summary, 56, 0x00},  {merge_orders_summary, 57, 0x00},
    {merge_orders_summary, 94, 0x01},  {merge_orders_summary, 98, 0x04},
    {merge_orders_summary, 102, 0x1f}, {merge_orders_summary, 138, 0x11},
    {merge_orders_summary, 139, 0x00}, {merge_orders_text, 0, 0x00},
    {merge_orders_text, 1, 0x47},      {merge_orders_text, 2, 0x6f},
    {merge_orders_text, 3, 0x6c},      {merge_orders_text, 4, 0x64},
    {merge_orders_text, 5, 0x00},      {merge_orders_summary, 16, 0x01},
    {merge_orders_summary, 20, 0x01},  {merge_orders_summary, 35, 0x00},
    {merge_orders_summary, 38, 0x01},  {merge_orders_summary, 42, 0x64},
    {merge_orders_summary, 43, 0x00},  {merge_orders_summary, 44, 0x00},
    {merge_orders_summary, 45, 0x00},  {merge_orders_summary, 46, 0x65},
    {merge_orders_summary, 47, 0x00},  {merge_orders_summary, 48, 0x00},
    {merge_orders_summary, 49, 0x00},  {merge_orders_summary, 50, 0x66},
    {merge_orders_summary, 51, 0x00},  {merge_orders_summary, 52, 0x00},
    {merge_orders_summary, 53, 0x00},  {merge_orders_summary, 54, 0x67},
    {merge_orders_summary, 55, 0x00},  {merge_orders_summary, 56, 0x00},
    {merge_orders_summary, 57, 0x00},  {merge_orders_summary, 94, 0x01},
    {merge_orders_summary, 98, 0x04},  {merge_orders_summary, 102, 0x1f},
    {merge_orders_summary, 138, 0x11}, {merge_orders_summary, 139, 0x00},
    {merge_orders_text, 0, 0x00},      {merge_orders_text, 1, 0x47},
    {merge_orders_text, 2, 0x6f},      {merge_orders_text, 3, 0x6c},
    {merge_orders_text, 4, 0x64},      {merge_orders_text, 5, 0x00},
    {merge_orders_summary, 16, 0x01},  {merge_orders_summary, 20, 0x01},
    {merge_orders_summary, 35, 0x00},  {merge_orders_summary, 38, 0x01},
    {merge_orders_summary, 42, 0x64},  {merge_orders_summary, 43, 0x00},
    {merge_orders_summary, 44, 0x00},  {merge_orders_summary, 45, 0x00},
    {merge_orders_summary, 46, 0x65},  {merge_orders_summary, 47, 0x00},
    {merge_orders_summary, 48, 0x00},  {merge_orders_summary, 49, 0x00},
    {merge_orders_summary, 50, 0x66},  {merge_orders_summary, 51, 0x00},
    {merge_orders_summary, 52, 0x00},  {merge_orders_summary, 53, 0x00},
    {merge_orders_summary, 54, 0x67},  {merge_orders_summary, 55, 0x00},
    {merge_orders_summary, 56, 0x00},  {merge_orders_summary, 57, 0x00},
    {merge_orders_summary, 94, 0x01},  {merge_orders_summary, 98, 0x04},
    {merge_orders_summary, 138, 0x11}, {merge_orders_summary, 139, 0x00},
    {merge_orders_text, 0, 0x00},      {merge_orders_text, 1, 0x47},
    {merge_orders_text, 2, 0x6f},      {merge_orders_text, 3, 0x6c},
    {merge_orders_text, 4, 0x64},      {merge_orders_text, 5, 0x00},
    {merge_orders_text, 100, 0x00},    {merge_orders_summary, 16, 0x01},
    {merge_orders_summary, 20, 0x01},  {merge_orders_summary, 35, 0x00},
    {merge_orders_summary, 38, 0x01},  {merge_orders_summary, 42, 0x64},
    {merge_orders_summary, 43, 0x00},  {merge_orders_summary, 44, 0x00},
    {merge_orders_summary, 45, 0x00},  {merge_orders_summary, 46, 0x65},
    {merge_orders_summary, 47, 0x00},  {merge_orders_summary, 48, 0x00},
    {merge_orders_summary, 49, 0x00},  {merge_orders_summary, 50, 0x66},
    {merge_orders_summary, 51, 0x00},  {merge_orders_summary, 52, 0x00},
    {merge_orders_summary, 53, 0x00},  {merge_orders_summary, 54, 0x67},
    {merge_orders_summary, 55, 0x00},  {merge_orders_summary, 56, 0x00},
    {merge_orders_summary, 57, 0x00},  {merge_orders_summary, 94, 0x01},
    {merge_orders_summary, 98, 0x04},  {merge_orders_summary, 138, 0x11},
    {merge_orders_summary, 139, 0x00}, {merge_orders_text, 0, 0x00},
    {merge_orders_text, 1, 0x47},      {merge_orders_text, 2, 0x6f},
    {merge_orders_text, 3, 0x6c},      {merge_orders_text, 4, 0x64},
    {merge_orders_text, 5, 0x00},      {merge_orders_text, 100, 0xfd},
    {merge_orders_summary, 16, 0x01},  {merge_orders_summary, 20, 0x01},
    {merge_orders_summary, 35, 0x00},  {merge_orders_summary, 38, 0x01},
    {merge_orders_summary, 42, 0x64},  {merge_orders_summary, 43, 0x00},
    {merge_orders_summary, 44, 0x00},  {merge_orders_summary, 45, 0x00},
    {merge_orders_summary, 46, 0x65},  {merge_orders_summary, 47, 0x00},
    {merge_orders_summary, 48, 0x00},  {merge_orders_summary, 49, 0x00},
    {merge_orders_summary, 50, 0x66},  {merge_orders_summary, 51, 0x00},
    {merge_orders_summary, 52, 0x00},  {merge_orders_summary, 53, 0x00},
    {merge_orders_summary, 54, 0x67},  {merge_orders_summary, 55, 0x00},
    {merge_orders_summary, 56, 0x00},  {merge_orders_summary, 57, 0x00},
    {merge_orders_summary, 94, 0x00},  {merge_orders_summary, 95, 0x00},
    {merge_orders_summary, 97, 0x00},  {merge_orders_summary, 98, 0x00},
    {merge_orders_summary, 102, 0x00}, {merge_orders_summary, 138, 0x11},
    {merge_orders_summary, 139, 0x00}, {merge_orders_text, 100, 0x02},
    {merge_orders_summary, 16, 0x01},  {merge_orders_summary, 20, 0x01},
    {merge_orders_summary, 35, 0x00},  {merge_orders_summary, 38, 0x01},
    {merge_orders_summary, 42, 0x64},  {merge_orders_summary, 43, 0x00},
    {merge_orders_summary, 44, 0x00},  {merge_orders_summary, 45, 0x00},
    {merge_orders_summary, 46, 0x65},  {merge_orders_summary, 47, 0x00},
    {merge_orders_summary, 48, 0x00},  {merge_orders_summary, 49, 0x00},
    {merge_orders_summary, 50, 0x66},  {merge_orders_summary, 51, 0x00},
    {merge_orders_summary, 52, 0x00},  {merge_orders_summary, 53, 0x00},
    {merge_orders_summary, 54, 0x67},  {merge_orders_summary, 55, 0x00},
    {merge_orders_summary, 56, 0x00},  {merge_orders_summary, 57, 0x00},
    {merge_orders_summary, 94, 0x00},  {merge_orders_summary, 95, 0x00},
    {merge_orders_summary, 97, 0x00},  {merge_orders_summary, 98, 0x00},
    {merge_orders_summary, 102, 0x00}, {merge_orders_summary, 138, 0x11},
    {merge_orders_summary, 139, 0x00}, {merge_orders_summary, 16, 0x01},
    {merge_orders_summary, 20, 0x01},  {merge_orders_summary, 35, 0x00},
    {merge_orders_summary, 38, 0x01},  {merge_orders_summary, 42, 0x64},
    {merge_orders_summary, 43, 0x00},  {merge_orders_summary, 44, 0x00},
    {merge_orders_summary, 45, 0x00},  {merge_orders_summary, 46, 0x65},
    {merge_orders_summary, 47, 0x00},  {merge_orders_summary, 48, 0x00},
    {merge_orders_summary, 49, 0x00},  {merge_orders_summary, 50, 0x66},
    {merge_orders_summary, 51, 0x00},  {merge_orders_summary, 52, 0x00},
    {merge_orders_summary, 53, 0x00},  {merge_orders_summary, 54, 0x67},
    {merge_orders_summary, 55, 0x00},  {merge_orders_summary, 56, 0x00},
    {merge_orders_summary, 57, 0x00},  {merge_orders_summary, 98, 0x04},
    {merge_orders_summary, 138, 0x11}, {merge_orders_summary, 139, 0x00},
    {merge_orders_text, 101, 0x47},    {merge_orders_text, 102, 0x6f},
    {merge_orders_text, 103, 0x6c},    {merge_orders_text, 104, 0x64},
    {merge_orders_text, 105, 0x00},
};

enum MergeOrdersCalled : uint8_t {
    merge_orders_calls_mutex,
    merge_orders_calls_lock,
    merge_orders_calls_unlock,
    merge_orders_calls_release,
    merge_orders_calls_image,
    merge_orders_calls_allocate,
    merge_orders_calls_free_text
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MergeOrdersCall {
    MergeOrdersCalled called{};
    uint8_t argument_count{};
    MergeOrdersRef arguments[5]{};
    MergeOrdersRef result{};
};

inline constexpr MergeOrdersCall merge_orders_calls[] = {
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 31}, {-1, 18}}, {-1, 100}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 32}, {-1, 18}}, {-1, 101}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 33}, {-1, 18}}, {-1, 102}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 34}, {-1, 18}}, {-1, 103}},
    {merge_orders_calls_allocate, 1, {{-1, 33}}, {merge_orders_text, 0}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 41}, {-1, 18}}, {-1, 104}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 42}, {-1, 18}}, {-1, 105}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 43}, {-1, 18}}, {-1, 106}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 44}, {-1, 18}}, {-1, 107}},
    {merge_orders_calls_allocate, 1, {{-1, 33}}, {merge_orders_text, 33}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 51}, {-1, 18}}, {-1, 108}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 52}, {-1, 18}}, {-1, 109}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 53}, {-1, 18}}, {-1, 110}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 54}, {-1, 18}}, {-1, 111}},
    {merge_orders_calls_allocate, 1, {{-1, 33}}, {merge_orders_text, 66}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_release, 1, {{-1, 4294967294}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 1}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 2}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 3}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 4}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 5}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 6}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 7}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 8}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_release, 1, {{-1, 4294967283}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 4294967284}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 4294967285}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 4294967286}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 4294967287}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 4294967288}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 4294967289}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 4294967290}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 4294967291}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 4294967292}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 4294967293}}, {-1, 0}},
    {merge_orders_calls_release, 1, {{-1, 4294967294}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 41}, {-1, 18}}, {-1, 100}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 42}, {-1, 18}}, {-1, 101}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 43}, {-1, 18}}, {-1, 102}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 44}, {-1, 18}}, {-1, 103}},
    {merge_orders_calls_allocate, 1, {{-1, 33}}, {merge_orders_text, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 51}, {-1, 18}}, {-1, 100}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 52}, {-1, 18}}, {-1, 101}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 53}, {-1, 18}}, {-1, 102}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 54}, {-1, 18}}, {-1, 103}},
    {merge_orders_calls_allocate, 1, {{-1, 33}}, {merge_orders_text, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 31}, {-1, 18}}, {-1, 100}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 32}, {-1, 18}}, {-1, 101}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 33}, {-1, 18}}, {-1, 102}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 34}, {-1, 18}}, {-1, 103}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 31}, {-1, 18}}, {-1, 100}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 32}, {-1, 18}}, {-1, 101}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 33}, {-1, 18}}, {-1, 102}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 34}, {-1, 18}}, {-1, 103}},
    {merge_orders_calls_free_text, 1, {{merge_orders_text, 100}}, {-1, 0}},
    {merge_orders_calls_allocate, 1, {{-1, 33}}, {merge_orders_text, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 31}, {-1, 18}}, {-1, 100}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 32}, {-1, 18}}, {-1, 101}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 33}, {-1, 18}}, {-1, 102}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 34}, {-1, 18}}, {-1, 103}},
    {merge_orders_calls_free_text, 1, {{merge_orders_text, 100}}, {-1, 0}},
    {merge_orders_calls_allocate, 1, {{-1, 33}}, {merge_orders_text, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 31}, {-1, 18}}, {-1, 100}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 32}, {-1, 18}}, {-1, 101}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 33}, {-1, 18}}, {-1, 102}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 34}, {-1, 18}}, {-1, 103}},
    {merge_orders_calls_allocate, 1, {{-1, 33}}, {merge_orders_text, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 31}, {-1, 18}}, {-1, 100}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 32}, {-1, 18}}, {-1, 101}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 33}, {-1, 18}}, {-1, 102}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 34}, {-1, 18}}, {-1, 103}},
    {merge_orders_calls_allocate, 1, {{-1, 33}}, {merge_orders_text, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 31}, {-1, 18}}, {-1, 100}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 32}, {-1, 18}}, {-1, 101}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 33}, {-1, 18}}, {-1, 102}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 34}, {-1, 18}}, {-1, 103}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 31}, {-1, 18}}, {-1, 100}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 32}, {-1, 18}}, {-1, 101}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 33}, {-1, 18}}, {-1, 102}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 34}, {-1, 18}}, {-1, 103}},
    {merge_orders_calls_free_text, 1, {{merge_orders_text, 100}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_lock, 1, {{-1, 47}}, {-1, 73}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 31}, {-1, 18}}, {-1, 100}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 32}, {-1, 18}}, {-1, 101}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 33}, {-1, 18}}, {-1, 102}},
    {merge_orders_calls_image, 5, {{-1, 73}, {-1, 32}, {-1, 32}, {-1, 34}, {-1, 18}}, {-1, 103}},
    {merge_orders_calls_mutex, 0, {}, {-1, 47}},
    {merge_orders_calls_unlock, 1, {{-1, 47}}, {-1, 0}},
};

// End of reference cases mwyxtzjkmg.
/// Replays the order of the recorded lock, picture and string operations.
struct SummaryCase {
    KingdomsUnitDef definition{};
    KingdomsWeapon first{};
    KingdomsWeapon second{};
    KingdomsWeapon third{};
    std::array<uint8_t, 166> text{};
    uint32_t next{};
    uint32_t end{};
    static constexpr oa_ref32 text_base = 939530752; ///< case storage used by the counted labels

    /// Returns the 32-bit value of a field in this case's reference space.
    static oa_ref32 value(MergeOrdersRef ref) {
        if (ref.buffer == merge_orders_text)
            return text_base + static_cast<uint32_t>(ref.offset);
        if (ref.buffer < 0)
            return static_cast<uint32_t>(ref.offset);
        return static_cast<oa_ref32>(ref.buffer);
    }

    /// Checks the next service and its arguments, and supplies the recorded result.
    oa_ref32 take(MergeOrdersCalled called, std::initializer_list<uint32_t> args) {
        OA_CHECK(next < end);
        if (next >= end)
            return 0;
        const auto& expected = merge_orders_calls[next++];
        OA_CHECK(expected.called == called);
        OA_CHECK(args.size() == expected.argument_count);
        size_t i = 0;
        for (auto arg : args) {
            OA_CHECK(value(expected.arguments[i]) == arg);
            ++i;
        }
        return value(expected.result);
    }

    /// Uses the interface object returned by the lock for the pictures.
    static oa_ref32 lock(void* context) {
        auto& self = *static_cast<SummaryCase*>(context);
        const auto mutex = self.take(merge_orders_calls_mutex, {});
        return self.take(merge_orders_calls_lock, {mutex});
    }

    /// Releases the same interface lock.
    static void unlock(void* context) {
        auto& self = *static_cast<SummaryCase*>(context);
        const auto mutex = self.take(merge_orders_calls_mutex, {});
        self.take(merge_orders_calls_unlock, {mutex});
    }

    /// Returns the bytes of the definition, weapon record or allocated text.
    static uint8_t* bytes(void* context, oa_ref32 ref) {
        auto& self = *static_cast<SummaryCase*>(context);
        switch (ref) {
        case merge_orders_first:
            return reinterpret_cast<uint8_t*>(&self.first);
        case merge_orders_second:
            return reinterpret_cast<uint8_t*>(&self.second);
        case merge_orders_third:
            return reinterpret_cast<uint8_t*>(&self.third);
        case merge_orders_definition:
            return reinterpret_cast<uint8_t*>(&self.definition);
        default:
            return &self.text.at(ref - text_base);
        }
    }

    /// Issues the allocated block's reference.
    static oa_ref32 allocate(void* context, uint32_t count) {
        return static_cast<SummaryCase*>(context)->take(merge_orders_calls_allocate, {count});
    }

    /// Checks that the block behind a private label is released.
    static void release(void* context, oa_ref32 block) {
        static_cast<SummaryCase*>(context)->take(merge_orders_calls_free_text, {block});
    }

    /// Checks each discarded picture handle.
    static void release_image(void* context, int32_t image) {
        static_cast<SummaryCase*>(context)->take(
            merge_orders_calls_release, {static_cast<uint32_t>(image)}
        );
    }

    /// Supplies the recorded picture handle for this button state.
    static int32_t image(
        void* context,
        oa_ref32 display,
        int32_t width,
        int32_t height,
        oa_ref32 picture,
        uint32_t flags
    ) {
        return static_cast<int32_t>(static_cast<SummaryCase*>(context)->take(
            merge_orders_calls_image,
            {display, static_cast<uint32_t>(width), static_cast<uint32_t>(height), picture, flags}
        ));
    }
};

/// Fills a weapon's menu fields.
KingdomsWeapon summary_weapon(const uint8_t (&name)[8], const uint32_t (&buttons)[4]) {
    KingdomsWeapon weapon{};
    std::memcpy(weapon.name, name, sizeof name);
    weapon.button_up = buttons[0];
    weapon.button_down = buttons[1];
    weapon.button_disabled = buttons[2];
    weapon.button_selected = buttons[3];
    return weapon;
}

/// Checks every change, including bytes left untouched in the counted strings.
void test_summary() {
    KingdomsWindow desktop{};
    for (const auto& c : reset_orders_cases) {
        std::array<uint8_t, sizeof(CommandSummary)> expected{};
        expected.fill(0xa5);
        auto summary = std::bit_cast<CommandSummary>(expected);
        for (size_t slot = 0; slot < 3; ++slot)
            for (size_t state = 0; state < 4; ++state)
                summary.images[slot][state] = c.summary_images[4 * slot + state];
        expected = std::bit_cast<decltype(expected)>(summary);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = reset_orders_changes[c.first_change + i];
            OA_CHECK(change.buffer == reset_orders_summary);
            expected.at(change.offset) = change.value;
        }
        ui_hud_reset_selected_orders(
            summary, c.desktop.buffer == reset_orders_root ? &desktop : nullptr
        );
        OA_CHECK(std::memcmp(&summary, expected.data(), expected.size()) == 0);
    }
    for (const auto& c : merge_orders_cases) {
        SummaryCase data{};
        data.next = c.first_call;
        data.end = c.first_call + c.call_count;
        data.text.fill(0xcc);
        data.text[100] = c.text_share;
        data.first = summary_weapon(c.first_name, c.first_buttons);
        data.second = summary_weapon(c.second_name, c.second_buttons);
        data.third = summary_weapon(c.third_name, c.third_buttons);
        data.definition.cloak_cost = std::bit_cast<float>(c.definition_cloak_cost);
        data.definition.trait_flags = c.definition_traits;
        data.definition.capability_flags = c.definition_capabilities;

        KingdomsUnit unit{};
        unit.def = SummaryCase::value(c.unit_definition);
        unit.type_index = c.unit_type;
        unit.weapons[0].weapon = SummaryCase::value(c.unit_first);
        unit.weapons[1].weapon = SummaryCase::value(c.unit_second);
        unit.weapons[2].weapon = SummaryCase::value(c.unit_third);
        unit.flags = c.unit_flags;
        unit.activity = c.unit_activity;
        CommandSummary summary{};
        summary.fire = c.summary_orders[0];
        summary.move = c.summary_orders[1];
        summary.stance = c.summary_orders[2];
        summary.active = c.summary_orders[3];
        summary.weapon = c.summary_orders[4];
        summary.weapons = c.summary_orders[5];
        summary.cloak = c.summary_orders[6];
        summary.stop = c.summary_available[0];
        summary.attack = c.summary_available[1];
        summary.can_move = c.summary_available[2];
        summary.guard = c.summary_available[3];
        summary.patrol = c.summary_available[4];
        summary.load = c.summary_available[5];
        summary.heal = c.summary_available[6];
        summary.clear = c.summary_available[7];
        summary.capture = c.summary_available[8];
        summary.blast = c.summary_available[9];
        for (size_t slot = 0; slot < 3; ++slot)
            for (size_t state = 0; state < 4; ++state)
                summary.images[slot][state] = c.summary_images[4 * slot + state];
        summary.count = c.summary_count;
        summary.unit_type = c.summary_type;
        summary.labels[0].characters = SummaryCase::value(c.summary_label);
        summary.labels[0].length = c.summary_length;
        summary.labels[0].capacity = c.summary_capacity;

        auto expected = std::bit_cast<std::array<uint8_t, sizeof(CommandSummary)>>(summary);
        auto text = data.text;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = merge_orders_changes[c.first_change + i];
            if (change.buffer == merge_orders_text)
                text.at(change.offset) = change.value;
            else {
                OA_CHECK(change.buffer == merge_orders_summary);
                expected.at(change.offset) = change.value;
            }
        }

        CommandUi ui{};
        ui.context = &data;
        ui.lock = SummaryCase::lock;
        ui.unlock = SummaryCase::unlock;
        ui.hooks.context = &data;
        ui.hooks.release_image = SummaryCase::release_image;
        ui.store.context = &data;
        ui.store.bytes = SummaryCase::bytes;
        ui.store.allocate = SummaryCase::allocate;
        ui.store.release = SummaryCase::release;
        ui_hud_merge_selected_orders(
            summary,
            c.desktop.buffer == merge_orders_root ? &desktop : nullptr,
            unit,
            ui,
            {&data, SummaryCase::image}
        );
        OA_CHECK(data.next == data.end);
        OA_CHECK(data.text == text);
        OA_CHECK(std::memcmp(&summary, expected.data(), expected.size()) == 0);
    }
}

// clang-format off
// Reference cases, generated: set vyztypgspg, 72 cases. Do not edit by hand.
enum DispatchButtonBuffer : int8_t { dispatch_button_summary, dispatch_button_desktop, dispatch_button_note, dispatch_button_button, dispatch_button_caption, dispatch_button_game, dispatch_button_units, dispatch_button_scripts, dispatch_button_names };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DispatchButtonRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DispatchButtonCase {
    const char* name{};
    DispatchButtonRef self{};
    DispatchButtonRef owner{};
    DispatchButtonRef event{};
    int32_t button_state{};
    DispatchButtonRef game_first{};
    DispatchButtonRef game_last{};
    DispatchButtonRef game_base{};
    uint32_t game_mouse{};
    uint32_t units_flags{};
    uint32_t units_second{};
    uint32_t units_third{};
    uint16_t units_bank{};
    uint16_t units_heading{};
    DispatchButtonRef match{};
    DispatchButtonRef script_begin{};
    DispatchButtonRef script_end{};
    uint32_t selected{};
    uint32_t slot{};
    bool selected_written{};
    uint32_t selected_after{};
    bool slot_written{};
    uint32_t slot_after{};
    /// Index into dispatch_button_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into dispatch_button_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DispatchButtonCase dispatch_button_cases[] = {
    {"MOVE", {dispatch_button_summary, 0}, {-1, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 0, 0, 0, 0},
    {"GUARD", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {-1, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 0, 0, 0, 0},
    {"ATTACK", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 0, 3, 0, 0},
    {"GUARD", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 3, 3, 0, 0},
    {"LOAD", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 6, 3, 0, 0},
    {"MOVE", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 9, 3, 0, 0},
    {"PATROL", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 12, 3, 0, 0},
    {"STOP", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 15, 3, 0, 1},
    {"UNLOAD", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 18, 3, 1, 1},
    {"MOVEORD", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 21, 0, 2, 1},
    {"MOVEORD", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 2, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 21, 4, 3, 2},
    {"MOVEORD", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 3, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 8u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 25, 4, 5, 2},
    {"MOVEORD", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 4, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 29, 4, 7, 2},
    {"MOVEORD", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 5, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 33, 5, 9, 2},
    {"MOVEORD", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 6, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 38, 0, 11, 1},
    {"FIREORD", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 38, 0, 12, 1},
    {"FIREORD", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 2, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 38, 4, 13, 2},
    {"FIREORD", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 3, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 8u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 42, 4, 15, 2},
    {"FIREORD", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 4, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 46, 4, 17, 2},
    {"FIREORD", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 5, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 50, 5, 19, 2},
    {"FIREORD", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 6, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 55, 0, 21, 1},
    {"Offensive", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 55, 4, 22, 1},
    {"Defensive", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 59, 4, 23, 1},
    {"Passive", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 63, 4, 24, 1},
    {"STATUS", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 67, 0, 25, 1},
    {"STATUS", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 2, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 67, 4, 26, 2},
    {"STATUS", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 3, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 8u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 71, 4, 28, 2},
    {"STATUS", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 4, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 75, 5, 30, 2},
    {"STATUS", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 5, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 80, 0, 32, 1},
    {"ONOFF", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 80, 0, 33, 1},
    {"ONOFF", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 2, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 80, 4, 34, 2},
    {"ONOFF", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 3, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 8u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 84, 4, 36, 2},
    {"ONOFF", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 4, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 88, 5, 38, 2},
    {"ONOFF", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 5, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 93, 0, 40, 1},
    {"Active", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 93, 4, 41, 1},
    {"Inactive", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 97, 4, 42, 1},
    {"CLOAK", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 101, 0, 43, 1},
    {"CLOAK", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 2, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 101, 4, 44, 2},
    {"CLOAK", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 3, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 8u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 105, 4, 46, 2},
    {"CLOAK", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 4, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 109, 5, 48, 2},
    {"CLOAK", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 5, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 114, 0, 50, 1},
    {"Cloaked", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 114, 4, 51, 1},
    {"Uncloaked", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 118, 4, 52, 1},
    {"SELECTWEAPON", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 122, 1, 53, 1},
    {"PrimaryWeapon", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 1560}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 123, 0, 54, 2},
    {"SecondaryWeapon", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 1560}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 123, 0, 56, 2},
    {"SpecialWeapon", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 1560}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 123, 0, 58, 2},
    {"BLAST", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 123, 3, 60, 1},
    {"HEAL", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 126, 3, 61, 0},
    {"CLEAR", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 129, 3, 61, 0},
    {"CAPTURE", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 132, 3, 61, 1},
    {"attack", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 135, 0, 62, 0},
    {"BLAST", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 0, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 135, 0, 62, 1},
    {"BLAST", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 2, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 135, 0, 63, 1},
    {"CAPTURE", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 0, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 135, 0, 64, 1},
    {"CAPTURE", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 2, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 135, 0, 65, 1},
    {"SELECTWEAPON", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 0u, false, 0, false, 0, 135, 0, 66, 0},
    {"SELECTWEAPON", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 6u, false, 0, false, 0, 135, 0, 66, 0},
    {"SELECTWEAPON", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 5u, false, 0, false, 0, 135, 1, 66, 1},
    {"SELECTWEAPON", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 2u, 1u, false, 0, false, 0, 136, 0, 67, 0},
    {"SELECTWEAPON", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 136, 0, 67, 0},
    {"SELECTWEAPON", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 1090519040u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 136, 1, 67, 1},
    {"SELECTWEAPON", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 2164260880u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 137, 1, 68, 1},
    {"SELECTWEAPON", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 3238002704u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 138, 1, 69, 1},
    {"SELECTWEAPON", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 3238002704u, 1u, 2u, 1u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 139, 1, 70, 1},
    {"SELECTWEAPON", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 3238002704u, 1u, 2u, 0u, 1u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 140, 1, 71, 1},
    {"SELECTWEAPON", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 0u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 141, 1, 72, 1},
    {"SELECTWEAPON", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 1090519056u, 1u, 0u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 142, 1, 73, 1},
    {"SELECTWEAPON", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {-1, 4294967295}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 143, 0, 74, 0},
    {"SELECTWEAPON", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {-1, 4294966984}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 143, 0, 74, 0},
    {"SELECTWEAPON", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 312}, {dispatch_button_units, 312}, {dispatch_button_units, 0}, 0u, 16777232u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 65537u, false, 0, false, 0, 143, 1, 74, 1},
    {"SpecialWeapon", {dispatch_button_summary, 0}, {dispatch_button_desktop, 0}, {dispatch_button_note, 0}, 1, {dispatch_button_units, 1560}, {dispatch_button_units, 1248}, {dispatch_button_units, 0}, 0u, 16781312u, 1u, 2u, 0u, 0u, {dispatch_button_game, 0}, {dispatch_button_scripts, 0}, {dispatch_button_scripts, 225}, 1u, 1u, false, 0, false, 0, 144, 0, 75, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DispatchButtonChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DispatchButtonChange dispatch_button_changes[] = {
    {dispatch_button_game, 95788, 0x03},
    {dispatch_button_game, 95795, 0xf7},
    {dispatch_button_game, 95796, 0xfb},
    {dispatch_button_game, 95788, 0x07},
    {dispatch_button_game, 95795, 0xf7},
    {dispatch_button_game, 95796, 0xfb},
    {dispatch_button_game, 95788, 0x06},
    {dispatch_button_game, 95795, 0xf7},
    {dispatch_button_game, 95796, 0xfb},
    {dispatch_button_game, 95788, 0x02},
    {dispatch_button_game, 95795, 0xf7},
    {dispatch_button_game, 95796, 0xfb},
    {dispatch_button_game, 95788, 0x09},
    {dispatch_button_game, 95795, 0xf7},
    {dispatch_button_game, 95796, 0xfb},
    {dispatch_button_game, 95788, 0x01},
    {dispatch_button_game, 95795, 0xf7},
    {dispatch_button_game, 95796, 0xfb},
    {dispatch_button_game, 95788, 0x05},
    {dispatch_button_game, 95795, 0xf7},
    {dispatch_button_game, 95796, 0xfb},
    {dispatch_button_summary, 4, 0x00},
    {dispatch_button_summary, 5, 0x00},
    {dispatch_button_summary, 6, 0x00},
    {dispatch_button_summary, 7, 0x00},
    {dispatch_button_summary, 4, 0x01},
    {dispatch_button_summary, 5, 0x00},
    {dispatch_button_summary, 6, 0x00},
    {dispatch_button_summary, 7, 0x00},
    {dispatch_button_summary, 4, 0x02},
    {dispatch_button_summary, 5, 0x00},
    {dispatch_button_summary, 6, 0x00},
    {dispatch_button_summary, 7, 0x00},
    {dispatch_button_summary, 4, 0x00},
    {dispatch_button_summary, 5, 0x00},
    {dispatch_button_summary, 6, 0x00},
    {dispatch_button_summary, 7, 0x00},
    {dispatch_button_button, 60, 0x02},
    {dispatch_button_summary, 0, 0x00},
    {dispatch_button_summary, 1, 0x00},
    {dispatch_button_summary, 2, 0x00},
    {dispatch_button_summary, 3, 0x00},
    {dispatch_button_summary, 0, 0x01},
    {dispatch_button_summary, 1, 0x00},
    {dispatch_button_summary, 2, 0x00},
    {dispatch_button_summary, 3, 0x00},
    {dispatch_button_summary, 0, 0x02},
    {dispatch_button_summary, 1, 0x00},
    {dispatch_button_summary, 2, 0x00},
    {dispatch_button_summary, 3, 0x00},
    {dispatch_button_summary, 0, 0x00},
    {dispatch_button_summary, 1, 0x00},
    {dispatch_button_summary, 2, 0x00},
    {dispatch_button_summary, 3, 0x00},
    {dispatch_button_button, 60, 0x02},
    {dispatch_button_summary, 4, 0x02},
    {dispatch_button_summary, 5, 0x00},
    {dispatch_button_summary, 6, 0x00},
    {dispatch_button_summary, 7, 0x00},
    {dispatch_button_summary, 4, 0x01},
    {dispatch_button_summary, 5, 0x00},
    {dispatch_button_summary, 6, 0x00},
    {dispatch_button_summary, 7, 0x00},
    {dispatch_button_summary, 4, 0x00},
    {dispatch_button_summary, 5, 0x00},
    {dispatch_button_summary, 6, 0x00},
    {dispatch_button_summary, 7, 0x00},
    {dispatch_button_summary, 12, 0x00},
    {dispatch_button_summary, 13, 0x00},
    {dispatch_button_summary, 14, 0x00},
    {dispatch_button_summary, 15, 0x00},
    {dispatch_button_summary, 12, 0x01},
    {dispatch_button_summary, 13, 0x00},
    {dispatch_button_summary, 14, 0x00},
    {dispatch_button_summary, 15, 0x00},
    {dispatch_button_summary, 12, 0x00},
    {dispatch_button_summary, 13, 0x00},
    {dispatch_button_summary, 14, 0x00},
    {dispatch_button_summary, 15, 0x00},
    {dispatch_button_button, 60, 0x02},
    {dispatch_button_summary, 12, 0x00},
    {dispatch_button_summary, 13, 0x00},
    {dispatch_button_summary, 14, 0x00},
    {dispatch_button_summary, 15, 0x00},
    {dispatch_button_summary, 12, 0x01},
    {dispatch_button_summary, 13, 0x00},
    {dispatch_button_summary, 14, 0x00},
    {dispatch_button_summary, 15, 0x00},
    {dispatch_button_summary, 12, 0x00},
    {dispatch_button_summary, 13, 0x00},
    {dispatch_button_summary, 14, 0x00},
    {dispatch_button_summary, 15, 0x00},
    {dispatch_button_button, 60, 0x02},
    {dispatch_button_summary, 12, 0x01},
    {dispatch_button_summary, 13, 0x00},
    {dispatch_button_summary, 14, 0x00},
    {dispatch_button_summary, 15, 0x00},
    {dispatch_button_summary, 12, 0x00},
    {dispatch_button_summary, 13, 0x00},
    {dispatch_button_summary, 14, 0x00},
    {dispatch_button_summary, 15, 0x00},
    {dispatch_button_summary, 24, 0x00},
    {dispatch_button_summary, 25, 0x00},
    {dispatch_button_summary, 26, 0x00},
    {dispatch_button_summary, 27, 0x00},
    {dispatch_button_summary, 24, 0x01},
    {dispatch_button_summary, 25, 0x00},
    {dispatch_button_summary, 26, 0x00},
    {dispatch_button_summary, 27, 0x00},
    {dispatch_button_summary, 24, 0x01},
    {dispatch_button_summary, 25, 0x00},
    {dispatch_button_summary, 26, 0x00},
    {dispatch_button_summary, 27, 0x00},
    {dispatch_button_button, 60, 0x02},
    {dispatch_button_summary, 24, 0x01},
    {dispatch_button_summary, 25, 0x00},
    {dispatch_button_summary, 26, 0x00},
    {dispatch_button_summary, 27, 0x00},
    {dispatch_button_summary, 24, 0x00},
    {dispatch_button_summary, 25, 0x00},
    {dispatch_button_summary, 26, 0x00},
    {dispatch_button_summary, 27, 0x00},
    {dispatch_button_button, 60, 0x03},
    {dispatch_button_game, 95788, 0x04},
    {dispatch_button_game, 95795, 0xf7},
    {dispatch_button_game, 95796, 0xfb},
    {dispatch_button_game, 95788, 0x08},
    {dispatch_button_game, 95795, 0xf7},
    {dispatch_button_game, 95796, 0xfb},
    {dispatch_button_game, 95788, 0x0c},
    {dispatch_button_game, 95795, 0xf7},
    {dispatch_button_game, 95796, 0xfb},
    {dispatch_button_game, 95788, 0x0d},
    {dispatch_button_game, 95795, 0xf7},
    {dispatch_button_game, 95796, 0xfb},
    {dispatch_button_button, 60, 0x02},
    {dispatch_button_button, 60, 0x04},
    {dispatch_button_button, 60, 0x02},
    {dispatch_button_button, 60, 0x02},
    {dispatch_button_button, 60, 0x06},
    {dispatch_button_button, 60, 0x06},
    {dispatch_button_button, 60, 0x02},
    {dispatch_button_button, 60, 0x02},
    {dispatch_button_button, 60, 0x03},
};
enum DispatchButtonCalled : uint8_t { dispatch_button_calls_issue, dispatch_button_calls_weapon, dispatch_button_calls_sound };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DispatchButtonCall {
    DispatchButtonCalled called{};
    uint8_t argument_count{};
    DispatchButtonRef arguments[7]{};
    DispatchButtonRef result{};
};
inline constexpr DispatchButtonCall dispatch_button_calls[] = {
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {-1, 4294966024}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 3}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 6}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 3}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 6}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 3}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 6}, {-1, 0}, {-1, 2}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 3}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 6}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 3}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 3}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 2}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 5}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 2}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 5}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 2}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 5}, {-1, 0}, {-1, 2}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 2}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 5}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 2}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 2}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 7}, {-1, 0}, {-1, 2}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 7}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 7}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 4}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 4}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 4}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 4}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 4}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 3}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 3}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_issue, 7, {{dispatch_button_game, 95712}, {-1, 0}, {dispatch_button_button, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_weapon, 2, {{dispatch_button_units, 312}, {-1, 1}}, {-1, 0}},
    {dispatch_button_calls_weapon, 2, {{dispatch_button_units, 312}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_weapon, 2, {{dispatch_button_units, 1560}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_weapon, 2, {{dispatch_button_units, 312}, {-1, 1}}, {-1, 0}},
    {dispatch_button_calls_weapon, 2, {{dispatch_button_units, 1560}, {-1, 1}}, {-1, 0}},
    {dispatch_button_calls_weapon, 2, {{dispatch_button_units, 312}, {-1, 2}}, {-1, 0}},
    {dispatch_button_calls_weapon, 2, {{dispatch_button_units, 1560}, {-1, 2}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 1}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 1}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 1}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_sound, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {dispatch_button_calls_weapon, 2, {{dispatch_button_units, 1560}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_weapon, 2, {{dispatch_button_units, 312}, {-1, 2}}, {-1, 0}},
    {dispatch_button_calls_weapon, 2, {{dispatch_button_units, 312}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_weapon, 2, {{dispatch_button_units, 312}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_weapon, 2, {{dispatch_button_units, 312}, {-1, 4}}, {-1, 0}},
    {dispatch_button_calls_weapon, 2, {{dispatch_button_units, 312}, {-1, 4}}, {-1, 0}},
    {dispatch_button_calls_weapon, 2, {{dispatch_button_units, 312}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_weapon, 2, {{dispatch_button_units, 312}, {-1, 0}}, {-1, 0}},
    {dispatch_button_calls_weapon, 2, {{dispatch_button_units, 312}, {-1, 1}}, {-1, 0}},
};
// End of reference cases vyztypgspg.
// clang-format on

namespace dispatch_checks {
using namespace oa::kingdoms;
namespace orders = oa::kingdoms::sim::orders;
namespace controls = oa::kingdoms::ui::gui;

constexpr std::string_view script_names[] = {
    "",
    "ACTIVATE",
    "CLOAK_OFF",
    "CLOAK_ON",
    "DEACTIVATE",
    "STANDING_FIREORDER",
    "STANDING_MOVEORDER",
    "STANDING_UNITORDER",
    "STOP"
};
constexpr std::string_view sound_names[] = {
    "specialorders", "immediateorders", "setfireorders", "setmoveorders"
};

/// Looks up one script in the match's sorted script table.
uint8_t script_index(const char* name) {
    const auto last = std::end(script_names);
    const auto where = std::find(std::begin(script_names), last, std::string_view(name));
    return where == last ? 0 : static_cast<uint8_t>(where - std::begin(script_names));
}

constexpr uint32_t first_chance = 1;

/// Binds the command menu to a local seat with one order slot.
struct Match {
    const DispatchButtonCase& row;
    KingdomsGame game{};
    KingdomsWindow desktop{};
    KingdomsWindow button{};
    std::string name{};
    KingdomsUnit units[6]{};
    orders::ScriptKind scripts[9]{};
    orders::KingdomsOrder nodes[2]{};
    uint8_t occupied[2]{};
    orders::OrderStore store{nodes, occupied, 2, 0};
    orders::OrderQueueEnv queue{};
    uint32_t chance{first_chance}; ///< the owner's C runtime generator
    orders::CommandIssue issue{};
    DispatchHooks hooks{};
    CommandUi ui{};
    uint32_t call_count{};
    uint32_t issued{};
    uint32_t dropped{};

    /// Checks that the next observation belongs to the right service.
    const DispatchButtonCall& next(DispatchButtonCalled service) {
        OA_CHECK(call_count < row.call_count);
        if (call_count >= row.call_count)
            return dispatch_button_calls[0];
        const auto& call = dispatch_button_calls[row.first_call + call_count++];
        OA_CHECK(call.called == service);
        return call;
    }

    /// Rebuilds the control, inclusive seat window, and available scripts and sounds.
    explicit Match(const DispatchButtonCase& input) : row(input), name(input.name) {
        button.name = 1;
        button.state_index = row.button_state;
        button.state_count = 7;
        game.local_seat = 1;
        game.order_mode = 18;
        game.command_flags = 0xffffffffu;
        game.mouse_keys = row.game_mouse;
        game.sound_count = 4;
        for (size_t i = 0; i < std::size(sound_names); ++i)
            std::memcpy(game.sound_key[i], sound_names[i].data(), sound_names[i].size());
        constexpr uint32_t pool = 10000;
        game.unit_array_begin = row.game_base.buffer == dispatch_button_units
                                    ? pool
                                    : static_cast<uint32_t>(row.game_base.offset);
        game.unit_array_end = pool + 1560;
        auto& seat = game.players[1];
        seat.units_begin = pool + static_cast<uint32_t>(row.game_first.offset);
        seat.units_end = pool + static_cast<uint32_t>(row.game_last.offset);
        seat.occupied = 1;
        seat.status = 1;
        units[1].flags = row.units_flags;
        units[1].weapons[1].weapon = row.units_second;
        units[1].weapons[2].weapon = row.units_third;
        units[1].bank = row.units_bank;
        units[1].heading = row.units_heading;
        units[2].flags = 16;
        units[3].flags = 0x01001010;
        units[4].flags = 0x01000000;
        units[5].flags = 0x01000010;

        ui.store.context = this;
        ui.store.bytes = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 2);
            return reinterpret_cast<uint8_t*>(&static_cast<Match*>(p)->button);
        };
        ui.store.name_text = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 1);
            return static_cast<Match*>(p)->name.data();
        };
        hooks.context = this;
        hooks.selected_slot = [](void* p) -> uint16_t {
            const auto& data = static_cast<Match*>(p)->row;
            return data.selected == 1 ? static_cast<uint16_t>(data.slot) : 0;
        };
        hooks.switch_weapon = [](void* p, KingdomsUnit& unit, uint32_t index) {
            auto& self = *static_cast<Match*>(p);
            const auto& call = self.next(dispatch_button_calls_weapon);
            OA_CHECK(call.arguments[0].buffer == dispatch_button_units);
            OA_CHECK(call.arguments[0].offset == (&unit - self.units) * 312);
            OA_CHECK(call.arguments[1].offset == index);
        };
        hooks.play_named_sound =
            [](void* p, const char* sound, int32_t priority, int32_t flags, int32_t volume) {
                auto& self = *static_cast<Match*>(p);
                const auto& call = self.next(dispatch_button_calls_sound);
                int32_t index = 0;
                while (index < self.game.sound_count &&
                       std::strcmp(self.game.sound_key[index], sound) != 0)
                    ++index;
                OA_CHECK(call.arguments[0].offset == index);
                OA_CHECK(call.arguments[1].offset == priority);
                OA_CHECK(call.arguments[2].offset == flags);
                OA_CHECK(call.arguments[3].offset == volume);
            };

        issue.tables.units = units;
        issue.tables.unit_count = 6;
        issue.tables.scripts = scripts;
        issue.crt_seed = &chance;
        issue.hooks.envs.queue = &queue;
        issue.hooks.script_id = [](void*, uint8_t* out, const char* key) {
            *out = script_index(key);
            OA_CHECK(*out != 0);
        };
        queue.game = &game;
        queue.units = units;
        queue.unit_count = 6;
        queue.orders = &store;
        queue.hooks.context = this;
        queue.hooks.player_from_ref = [](void* p, oa_ref32) {
            return &static_cast<Match*>(p)->game.players[1];
        };
        queue.hooks.kind_for_name = [](void*, const char* key) { return script_index(key); };
        queue.hooks.drop_marked_orders = [](void* p, KingdomsUnit& unit, int32_t flag) {
            auto& self = *static_cast<Match*>(p);
            OA_CHECK(&unit == &self.units[1]);
            OA_CHECK(unit.node_list == 0);
            OA_CHECK(flag == 0);
            ++self.dropped;
        };
        queue.hooks.script_at = [](void* p, uint8_t kind) -> const orders::ScriptKind* {
            auto& self = *static_cast<Match*>(p);
            const auto& call = self.next(dispatch_button_calls_issue);
            ++self.issued;
            // The script id occupies only the first byte of the argument.
            OA_CHECK(kind == static_cast<uint8_t>(call.arguments[2].offset));
            OA_CHECK(call.arguments[0].buffer == dispatch_button_game);
            OA_CHECK(call.arguments[0].offset == offsetof(KingdomsGame, mouse_x));
            OA_CHECK(self.nodes[1].count == call.arguments[4].offset);
            OA_CHECK(self.nodes[1].extra == call.arguments[5].offset);
            return &self.scripts[kind];
        };
    }
};

/// Checks all written bytes and the order of dispatch, sound and weapon calls.
void check_button(const DispatchButtonCase& row, bool slots = false) {
    Match match(row);
    if (slots) {
        auto& seat = match.game.players[1];
        seat.units_begin = static_cast<uint32_t>(row.game_first.offset) / 312u;
        seat.units_end = static_cast<uint32_t>(row.game_last.offset) / 312u;
        match.issue.tables.seat_slots = true;
    }
    auto expected_game = match.game;
    auto expected_button = match.button;
    CommandSummary summary{};
    std::memset(static_cast<void*>(&summary), 0xa5, sizeof(summary));
    auto expected_summary = summary;
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = dispatch_button_changes[row.first_change + i];
        if (change.buffer == dispatch_button_game)
            reinterpret_cast<uint8_t*>(&expected_game)[change.offset] = change.value;
        else if (change.buffer == dispatch_button_button)
            reinterpret_cast<uint8_t*>(&expected_button)[change.offset] = change.value;
        else if (change.buffer == dispatch_button_summary)
            reinterpret_cast<uint8_t*>(&expected_summary)[change.offset] = change.value;
        else
            OA_CHECK(false);
    }
    const controls::WindowNotify event{0, 2, 0};
    uint32_t random_state{};
    ui_hud_sync_command_buttons(
        match.ui,
        summary,
        row.owner.buffer == dispatch_button_desktop ? &match.desktop : nullptr,
        row.event.buffer == dispatch_button_note ? &event : nullptr,
        match.game,
        match.issue,
        random_state,
        match.hooks
    );
    OA_CHECK(std::memcmp(&match.game, &expected_game, sizeof(match.game)) == 0);
    OA_CHECK(std::memcmp(&match.button, &expected_button, sizeof(match.button)) == 0);
    OA_CHECK(std::memcmp(&summary, &expected_summary, sizeof(summary)) == 0);
    OA_CHECK(match.call_count == row.call_count);
    // An order to chosen units takes one draw of the owner's chance, and nothing else does.
    uint32_t chance = dispatch_checks::first_chance;
    for (uint32_t order = 0; order < match.issued; ++order)
        oa::base::rand15::step(chance);
    OA_CHECK(match.chance == chance);
    if (match.issued != 0) {
        OA_CHECK(match.units[1].node_list == 1);
        OA_CHECK(match.nodes[1].target == 0);
        OA_CHECK(match.dropped == (row.game_mouse == 0 ? 1u : 0u));
    }
}
} // namespace dispatch_checks

/// Exercises both immediate and standing commands and the selection filters.
void test_dispatch() {
    for (const auto& row : dispatch_button_cases) {
        dispatch_checks::check_button(row);
        const std::string_view name(row.name);
        if (name == "PrimaryWeapon" || name == "SecondaryWeapon" || name == "SpecialWeapon")
            dispatch_checks::check_button(row, true);
    }
}

/// A pressed lamp stands until the battle has moved on and the units agree.
void test_pressed_lamps() {
    PressedLamps lamps;
    const auto shown = [&](uint32_t stance, uint32_t active, uint32_t cloak, uint32_t tick) {
        CommandSummary units{};
        units.stance = stance;
        units.active = active;
        units.cloak = cloak;
        show_pressed_lamps(lamps, units, tick);
        return std::array{units.stance, units.active, units.cloak};
    };
    using Shown = std::array<uint32_t, 3>;
    OA_CHECK((shown(1, 0, 0, 40) == Shown{1, 0, 0}));
    press_lamp(lamps, "MOVE", 40);
    OA_CHECK((shown(1, 0, 0, 40) == Shown{1, 0, 0}));
    press_lamp(lamps, "Offensive", 40);
    press_lamp(lamps, "ACTIVE", 40);
    press_lamp(lamps, "Cloaked", 40);
    OA_CHECK((shown(1, 0, 0, 40) == Shown{2, 1, 1}));
    // An order the selection does not have gets no lamp.
    constexpr uint32_t no_stance = 4, no_switch = 3;
    OA_CHECK((shown(no_stance, no_switch, no_switch, 40) == Shown{4, 3, 3}));
    // Back to what the units hold, in the same paused tick, is still a press.
    press_lamp(lamps, "Defensive", 40);
    OA_CHECK((shown(1, 0, 0, 40) == Shown{1, 1, 1}));
    // The offensive order comes first, then the defensive one.
    OA_CHECK((shown(2, 1, 0, 41) == Shown{1, 1, 1}));
    OA_CHECK((shown(1, 1, 0, 42) == Shown{1, 1, 1}));
    // Taken orders follow the units again. The cloak has not come about yet.
    OA_CHECK((shown(0, 0, 0, 43) == Shown{0, 0, 1}));
    press_lamp(lamps, "Uncloaked", 43);
    OA_CHECK((shown(0, 0, 1, 43) == Shown{0, 0, 0}));
}

#ifndef _WIN32
/// An incomplete owner table must stop the walk before the last unit is accessed.
void test_short_unit_pool() {
    const auto* row = std::find_if(
        std::begin(dispatch_button_cases), std::end(dispatch_button_cases), [](const auto& c) {
            return std::string_view(c.name) == "PrimaryWeapon";
        }
    );
    OA_CHECK(row != std::end(dispatch_button_cases));
    if (row == std::end(dispatch_button_cases))
        return;
    auto match = std::make_unique<dispatch_checks::Match>(*row);
    match->issue.tables.unit_count = 5;
    int pipes[2]{};
    if (pipe(pipes) != 0) {
        OA_CHECK(false);
        return;
    }
    const auto child = fork();
    if (child == 0) {
        close(pipes[0]);
        if (dup2(pipes[1], STDERR_FILENO) == -1)
            _exit(1);
        close(pipes[1]);
        CommandSummary summary{};
        const gui::WindowNotify event{0, 2, 0};
        uint32_t random_state{};
        ui_hud_sync_command_buttons(
            match->ui,
            summary,
            &match->desktop,
            &event,
            match->game,
            match->issue,
            random_state,
            match->hooks
        );
        _exit(1);
    }
    close(pipes[1]);
    OA_CHECK(child > 0);
    if (child > 0) {
        char message[128]{};
        const auto length = read(pipes[0], message, sizeof(message) - 1);
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
        OA_CHECK(length > 0 && std::strstr(message, "unit pool") != nullptr);
    }
    close(pipes[0]);
}
#endif
} // namespace

int main() {
    OA_CHECK(not_implemented_commands().empty());
    test_battle_alignment();
    test_build_buttons();
    test_append_build();
    test_remove_pair();
    test_command_widgets();
    test_clicks();
    test_desktop();
    test_summary();
    test_dispatch();
    test_pressed_lamps();
#ifndef _WIN32
    test_short_unit_pool();
#endif
    return oa::test::check_exit_status();
}
