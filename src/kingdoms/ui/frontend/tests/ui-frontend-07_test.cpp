// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Dialog routines: message boxes, the watch prompt, game information, option
// clicks, the load screen, and opening a saved game.

#include "oa/kingdoms/ui/frontend.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <new>

// clang-format off
// Reference cases, generated: set wyyjyvqxwj, 4 cases. Do not edit by hand.
enum BuildLoadBuffer : int8_t { build_load_screen, build_load_lock, build_load_bar, build_load_animated };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildLoadRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BuildLoadCase {
    const char* name{};
    BuildLoadRef screen_ref{};
    uint32_t bar_limit{};
    int32_t animated_left{};
    int32_t animated_top{};
    BuildLoadRef result{};
    /// Index into build_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BuildLoadCase build_load_cases[] = {
    {"no movie", {build_load_screen, 0}, 0u, 0, 0, {build_load_screen, 0}, 0, 3, 0, 96},
    {"main bar", {build_load_screen, 0}, 0u, 0, 0, {build_load_screen, 0}, 3, 4, 96, 98},
    {"animated", {build_load_screen, 0}, 0u, 33, 76, {build_load_screen, 0}, 7, 4, 194, 98},
    {"failed movie", {build_load_screen, 0}, 0u, 33, 76, {build_load_screen, 0}, 11, 3, 292, 97},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuildLoadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BuildLoadChange build_load_changes[] = {
    {build_load_screen, 0, 0x10},
    {build_load_screen, 1, 0x6f},
    {build_load_screen, 2, 0x88},
    {build_load_screen, 0, 0x10},
    {build_load_screen, 1, 0x6f},
    {build_load_screen, 2, 0x88},
    {build_load_bar, 129, 0x64},
    {build_load_screen, 0, 0x10},
    {build_load_screen, 1, 0x6f},
    {build_load_screen, 2, 0x88},
    {build_load_screen, 153, 0x9b},
    {build_load_screen, 0, 0x10},
    {build_load_screen, 1, 0x6f},
    {build_load_screen, 2, 0x88},
};
enum BuildLoadCalled : uint8_t { build_load_calls_open_screen, build_load_calls_reset_movie, build_load_calls_text_begin, build_load_calls_text_bind, build_load_calls_seal, build_load_calls_find, build_load_calls_text_pop, build_load_calls_hide, build_load_calls_finish, build_load_calls_overflow, build_load_calls_grow, build_load_calls_append, build_load_calls_flag, build_load_calls_release, build_load_calls_set_progress, build_load_calls_place, build_load_calls_open_movie, build_load_calls_length };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuildLoadCall {
    BuildLoadCalled called{};
    uint8_t argument_count{};
    BuildLoadRef arguments[5]{};
    BuildLoadRef result{};
};
inline constexpr BuildLoadCall build_load_calls[] = {
    {build_load_calls_open_screen, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_reset_movie, 1, {{build_load_screen, 157}}, {-1, 0}},
    {build_load_calls_text_begin, 0, {}, {build_load_lock, 0}},
    {build_load_calls_text_bind, 1, {{build_load_lock, 0}}, {-1, 0}},
    {build_load_calls_seal, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_hide, 0, {}, {-1, 0}},
    {build_load_calls_finish, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_text_begin, 0, {}, {build_load_lock, 0}},
    {build_load_calls_text_pop, 1, {{build_load_lock, 0}}, {-1, 0}},
    {build_load_calls_open_screen, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_reset_movie, 1, {{build_load_screen, 157}}, {-1, 0}},
    {build_load_calls_text_begin, 0, {}, {build_load_lock, 0}},
    {build_load_calls_text_bind, 1, {{build_load_lock, 0}}, {-1, 0}},
    {build_load_calls_seal, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {build_load_bar, 0}},
    {build_load_calls_flag, 1, {{build_load_bar, 0}}, {build_load_bar, 0}},
    {build_load_calls_set_progress, 2, {{build_load_bar, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_place, 5, {{build_load_bar, 0}, {-1, 13}, {-1, 14}, {-1, 240}, {-1, 75}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_hide, 0, {}, {-1, 0}},
    {build_load_calls_finish, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_text_begin, 0, {}, {build_load_lock, 0}},
    {build_load_calls_text_pop, 1, {{build_load_lock, 0}}, {-1, 0}},
    {build_load_calls_open_screen, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_reset_movie, 1, {{build_load_screen, 157}}, {-1, 0}},
    {build_load_calls_text_begin, 0, {}, {build_load_lock, 0}},
    {build_load_calls_text_bind, 1, {{build_load_lock, 0}}, {-1, 0}},
    {build_load_calls_seal, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {build_load_animated, 0}},
    {build_load_calls_open_movie, 4, {{build_load_screen, 157}, {-3, 0}, {-1, 33}, {-1, 76}}, {-1, 1}},
    {build_load_calls_length, 1, {{build_load_screen, 157}}, {-1, 155}},
    {build_load_calls_hide, 0, {}, {-1, 0}},
    {build_load_calls_finish, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_text_begin, 0, {}, {build_load_lock, 0}},
    {build_load_calls_text_pop, 1, {{build_load_lock, 0}}, {-1, 0}},
    {build_load_calls_open_screen, 2, {{-3, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_reset_movie, 1, {{build_load_screen, 157}}, {-1, 0}},
    {build_load_calls_text_begin, 0, {}, {build_load_lock, 0}},
    {build_load_calls_text_bind, 1, {{build_load_lock, 0}}, {-1, 0}},
    {build_load_calls_seal, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {build_load_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {build_load_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {build_load_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {build_load_calls_find, 3, {{build_load_screen, 0}, {-3, 0}, {-1, 0}}, {build_load_animated, 0}},
    {build_load_calls_open_movie, 4, {{build_load_screen, 157}, {-3, 0}, {-1, 33}, {-1, 76}}, {-1, 0}},
    {build_load_calls_hide, 0, {}, {-1, 0}},
    {build_load_calls_finish, 1, {{-1, 0}}, {-1, 0}},
    {build_load_calls_text_begin, 0, {}, {build_load_lock, 0}},
    {build_load_calls_text_pop, 1, {{build_load_lock, 0}}, {-1, 0}},
};
// End of reference cases wyyjyvqxwj.

// Reference cases, generated: set gpxzzkzjqw, 2 cases. Do not edit by hand.
enum ConstructMessageBoxBuffer : int8_t { construct_message_box_box, construct_message_box_text };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ConstructMessageBoxRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ConstructMessageBoxCase {
    const char* name{};
    ConstructMessageBoxRef box_ref{};
    ConstructMessageBoxRef text_ref{};
    int32_t kind{};
    int32_t callback{};
    ConstructMessageBoxRef result{};
    /// Index into construct_message_box_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into construct_message_box_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ConstructMessageBoxCase construct_message_box_cases[] = {
    {"kind one", {construct_message_box_box, 0}, {construct_message_box_text, 0}, 1, 0, {construct_message_box_box, 0}, 0, 9, 0, 2},
    {"kind four", {construct_message_box_box, 0}, {construct_message_box_text, 0}, 4, 8, {construct_message_box_box, 0}, 9, 9, 2, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ConstructMessageBoxChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ConstructMessageBoxChange construct_message_box_changes[] = {
    {construct_message_box_box, 0, 0x10},
    {construct_message_box_box, 1, 0xcb},
    {construct_message_box_box, 2, 0xf4},
    {construct_message_box_box, 3, 0x00},
    {construct_message_box_box, 161, 0x00},
    {construct_message_box_box, 167, 0x00},
    {construct_message_box_box, 168, 0x00},
    {construct_message_box_box, 169, 0x00},
    {construct_message_box_box, 170, 0x00},
    {construct_message_box_box, 0, 0x10},
    {construct_message_box_box, 1, 0xcb},
    {construct_message_box_box, 2, 0xf4},
    {construct_message_box_box, 3, 0x00},
    {construct_message_box_box, 161, 0x00},
    {construct_message_box_box, 167, 0x00},
    {construct_message_box_box, 168, 0x00},
    {construct_message_box_box, 169, 0x00},
    {construct_message_box_box, 170, 0x00},
};
enum ConstructMessageBoxCalled : uint8_t { construct_message_box_calls_prepare, construct_message_box_calls_fill };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ConstructMessageBoxCall {
    ConstructMessageBoxCalled called{};
    uint8_t argument_count{};
    ConstructMessageBoxRef arguments[4]{};
    ConstructMessageBoxRef result{};
};
inline constexpr ConstructMessageBoxCall construct_message_box_calls[] = {
    {construct_message_box_calls_prepare, 4, {{construct_message_box_box, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {construct_message_box_calls_fill, 4, {{construct_message_box_box, 0}, {construct_message_box_text, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {construct_message_box_calls_prepare, 4, {{construct_message_box_box, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {construct_message_box_calls_fill, 4, {{construct_message_box_box, 0}, {construct_message_box_text, 0}, {-1, 4}, {-1, 8}}, {-1, 0}},
};
// End of reference cases gpxzzkzjqw.

// Reference cases, generated: set swtvzmgkkx, 2 cases. Do not edit by hand.
enum OpenDialogueBuffer : int8_t { open_dialogue_storage, open_dialogue_slots };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenDialogueRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OpenDialogueCase {
    const char* name{};
    uint8_t dialogue_open{};
    bool dialogue_open_written{};
    uint8_t dialogue_open_after{};
    /// Index into open_dialogue_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_dialogue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OpenDialogueCase open_dialogue_cases[] = {
    {"closed", 0u, false, 0, 0, 0, 0, 0},
    {"three files", 1u, false, 0, 0, 2, 0, 9},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpenDialogueChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OpenDialogueChange open_dialogue_changes[] = {
    {open_dialogue_storage, 1, 0x11},
    {open_dialogue_storage, 3, 0x38},
};
enum OpenDialogueCalled : uint8_t { open_dialogue_calls_alloc, open_dialogue_calls_open, open_dialogue_calls_destroy_node, open_dialogue_calls_discard };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenDialogueCall {
    OpenDialogueCalled called{};
    uint8_t argument_count{};
    OpenDialogueRef arguments[5]{};
    OpenDialogueRef result{};
};
inline constexpr OpenDialogueCall open_dialogue_calls[] = {
    {open_dialogue_calls_alloc, 1, {{-1, 161}}, {open_dialogue_storage, 0}},
    {open_dialogue_calls_open, 5, {{open_dialogue_storage, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {open_dialogue_storage, 0}},
    {open_dialogue_calls_destroy_node, 1, {{open_dialogue_storage, 0}}, {-1, 0}},
    {open_dialogue_calls_alloc, 1, {{-1, 161}}, {open_dialogue_storage, 0}},
    {open_dialogue_calls_open, 5, {{open_dialogue_storage, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {open_dialogue_storage, 0}},
    {open_dialogue_calls_destroy_node, 1, {{open_dialogue_storage, 0}}, {-1, 0}},
    {open_dialogue_calls_alloc, 1, {{-1, 161}}, {open_dialogue_storage, 0}},
    {open_dialogue_calls_open, 5, {{open_dialogue_storage, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {open_dialogue_storage, 0}},
    {open_dialogue_calls_destroy_node, 1, {{open_dialogue_storage, 0}}, {-1, 0}},
};
// End of reference cases swtvzmgkkx.

// Reference cases, generated: set hxyxgrvtkm, 2 cases. Do not edit by hand.
enum CloseGameInformationBuffer : int8_t { close_game_information_box, close_game_information_query, close_game_information_match };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CloseGameInformationRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CloseGameInformationCase {
    const char* name{};
    CloseGameInformationRef self{};
    CloseGameInformationRef box_query{};
    uint8_t box_clear_pause{};
    uint16_t match_pause{};
    CloseGameInformationRef match_slot{};
    uint8_t info_open{};
    bool info_open_written{};
    uint8_t info_open_after{};
    /// Index into close_game_information_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_game_information_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CloseGameInformationCase close_game_information_cases[] = {
    {"pause and query", {close_game_information_box, 0}, {close_game_information_query, 0}, 1u, 7u, {close_game_information_match, 0}, 1u, true, 0u, 0, 4, 0, 3},
    {"no pause", {close_game_information_box, 0}, {-1, 0}, 0u, 5u, {close_game_information_match, 0}, 1u, true, 0u, 4, 3, 3, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CloseGameInformationChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CloseGameInformationChange close_game_information_changes[] = {
    {close_game_information_box, 0, 0x10},
    {close_game_information_box, 1, 0xec},
    {close_game_information_box, 2, 0xeb},
    {close_game_information_match, 106314, 0x06},
    {close_game_information_box, 0, 0x10},
    {close_game_information_box, 1, 0xec},
    {close_game_information_box, 2, 0xeb},
};
enum CloseGameInformationCalled : uint8_t { close_game_information_calls_release, close_game_information_calls_free, close_game_information_calls_tear_down };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CloseGameInformationCall {
    CloseGameInformationCalled called{};
    uint8_t argument_count{};
    CloseGameInformationRef arguments[1]{};
    CloseGameInformationRef result{};
};
inline constexpr CloseGameInformationCall close_game_information_calls[] = {
    {close_game_information_calls_release, 1, {{close_game_information_query, 0}}, {-1, 0}},
    {close_game_information_calls_free, 1, {{close_game_information_query, 0}}, {-1, 0}},
    {close_game_information_calls_tear_down, 1, {{close_game_information_box, 0}}, {-1, 0}},
    {close_game_information_calls_tear_down, 1, {{close_game_information_box, 0}}, {-1, 0}},
};
// End of reference cases hxyxgrvtkm.

// Reference cases, generated: set wjtszvkxsy, 12 cases. Do not edit by hand.
enum ApplyInterfaceBuffer : int8_t { apply_interface_menu, apply_interface_event, apply_interface_widget, apply_interface_settings, apply_interface_slider, apply_interface_caption, apply_interface_caption_table, apply_interface_menu_table, apply_interface_settings_table, apply_interface_off_label };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ApplyInterfaceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ApplyInterfaceCase {
    const char* name{};
    ApplyInterfaceRef menu_ref{};
    ApplyInterfaceRef event_ref{};
    ApplyInterfaceRef menu_methods{};
    ApplyInterfaceRef menu_settings{};
    ApplyInterfaceRef menu_speed_slider{};
    ApplyInterfaceRef menu_scroll_slider{};
    ApplyInterfaceRef menu_delay_slider{};
    ApplyInterfaceRef menu_lines_slider{};
    ApplyInterfaceRef menu_speed_caption{};
    ApplyInterfaceRef menu_scroll_caption{};
    ApplyInterfaceRef menu_delay_caption{};
    ApplyInterfaceRef menu_lines_caption{};
    ApplyInterfaceRef event_widget{};
    ApplyInterfaceRef settings_methods{};
    uint8_t settings_show_chat{};
    uint8_t settings_use_interface{};
    int32_t settings_text_delay{};
    int32_t settings_text_lines{};
    int32_t settings_scroll{};
    int32_t settings_speed{};
    int32_t slider_index{};
    ApplyInterfaceRef caption_methods{};
    /// Index into apply_interface_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into apply_interface_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ApplyInterfaceCase apply_interface_cases[] = {
    {"speed zero", {apply_interface_menu, 0}, {apply_interface_event, 0}, {-1, 0}, {apply_interface_settings, 0}, {apply_interface_slider, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {apply_interface_caption, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {apply_interface_widget, 0}, {-1, 0}, 0u, 0u, 0, 0, 0, 10, 3, {apply_interface_caption_table, 0}, 0, 0, 0, 4},
    {"speed negative", {apply_interface_menu, 0}, {apply_interface_event, 0}, {-1, 0}, {apply_interface_settings, 0}, {apply_interface_slider, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {apply_interface_caption, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {apply_interface_widget, 0}, {-1, 0}, 0u, 0u, 0, 0, 0, 0, 4, {apply_interface_caption_table, 0}, 0, 0, 4, 4},
    {"scroll", {apply_interface_menu, 0}, {apply_interface_event, 0}, {-1, 0}, {apply_interface_settings, 0}, {-1, 0}, {apply_interface_slider, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {apply_interface_caption, 0}, {-1, 0}, {-1, 0}, {apply_interface_widget, 0}, {-1, 0}, 0u, 0u, 0, 0, 4, 0, 6, {apply_interface_caption_table, 0}, 0, 1, 8, 4},
    {"delay", {apply_interface_menu, 0}, {apply_interface_event, 0}, {-1, 0}, {apply_interface_settings, 0}, {-1, 0}, {-1, 0}, {apply_interface_slider, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {apply_interface_caption, 0}, {-1, 0}, {apply_interface_widget, 0}, {-1, 0}, 0u, 0u, 0, 0, 0, 0, 9, {apply_interface_caption_table, 0}, 1, 1, 12, 5},
    {"lines off", {apply_interface_menu, 0}, {apply_interface_event, 0}, {-1, 0}, {apply_interface_settings, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {apply_interface_slider, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {apply_interface_caption, 0}, {apply_interface_widget, 0}, {-1, 0}, 0u, 0u, 0, 0, 0, 0, 0, {apply_interface_caption_table, 0}, 2, 0, 17, 7},
    {"lines on", {apply_interface_menu, 0}, {apply_interface_event, 0}, {-1, 0}, {apply_interface_settings, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {apply_interface_slider, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {apply_interface_caption, 0}, {apply_interface_widget, 0}, {-1, 0}, 0u, 0u, 0, 0, 0, 0, 9, {apply_interface_caption_table, 0}, 2, 1, 24, 6},
    {"chat off", {apply_interface_menu, 0}, {apply_interface_event, 0}, {-1, 0}, {apply_interface_settings, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {apply_interface_widget, 0}, {-1, 0}, 2u, 0u, 0, 0, 0, 0, 0, {-1, 0}, 3, 1, 30, 6},
    {"chat on", {apply_interface_menu, 0}, {apply_interface_event, 0}, {-1, 0}, {apply_interface_settings, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {apply_interface_widget, 0}, {-1, 0}, 0u, 0u, 0, 0, 0, 0, 0, {-1, 0}, 4, 1, 36, 6},
    {"interface off", {apply_interface_menu, 0}, {apply_interface_event, 0}, {-1, 0}, {apply_interface_settings, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {apply_interface_widget, 0}, {-1, 0}, 0u, 7u, 0, 0, 0, 0, 0, {-1, 0}, 5, 1, 42, 7},
    {"interface on", {apply_interface_menu, 0}, {apply_interface_event, 0}, {-1, 0}, {apply_interface_settings, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {apply_interface_widget, 0}, {-1, 0}, 0u, 0u, 0, 0, 0, 0, 0, {-1, 0}, 6, 1, 49, 7},
    {"defaults", {apply_interface_menu, 0}, {apply_interface_event, 0}, {apply_interface_menu_table, 0}, {apply_interface_settings, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {apply_interface_widget, 0}, {apply_interface_settings_table, 0}, 0u, 0u, 0, 0, 0, 0, 0, {-1, 0}, 7, 0, 56, 3},
    {"nothing", {apply_interface_menu, 0}, {apply_interface_event, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {apply_interface_widget, 0}, {-1, 0}, 0u, 0u, 0, 0, 0, 0, 0, {-1, 0}, 7, 0, 59, 7},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ApplyInterfaceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ApplyInterfaceChange apply_interface_changes[] = {
    {apply_interface_settings, 16, 0x07},
    {apply_interface_settings, 8, 0x09},
    {apply_interface_settings, 12, 0x09},
    {apply_interface_settings, 4, 0x00},
    {apply_interface_settings, 4, 0x01},
    {apply_interface_settings, 5, 0x00},
    {apply_interface_settings, 5, 0x01},
};
enum ApplyInterfaceCalled : uint8_t { apply_interface_calls_named, apply_interface_calls_send_speed, apply_interface_calls_lookup, apply_interface_calls_caption, apply_interface_calls_restore, apply_interface_calls_refresh };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ApplyInterfaceCall {
    ApplyInterfaceCalled called{};
    uint8_t argument_count{};
    ApplyInterfaceRef arguments[3]{};
    ApplyInterfaceRef result{};
};
inline constexpr ApplyInterfaceCall apply_interface_calls[] = {
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 1}},
    {apply_interface_calls_send_speed, 3, {{apply_interface_settings, 0}, {-1, 3}, {-1, 0}}, {-1, 0}},
    {apply_interface_calls_caption, 2, {{apply_interface_caption, 0}, {-2, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 1}},
    {apply_interface_calls_send_speed, 3, {{apply_interface_settings, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {apply_interface_calls_caption, 2, {{apply_interface_caption, 0}, {-2, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 1}},
    {apply_interface_calls_caption, 2, {{apply_interface_caption, 0}, {-2, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 1}},
    {apply_interface_calls_caption, 2, {{apply_interface_caption, 0}, {-2, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 1}},
    {apply_interface_calls_lookup, 1, {{-3, 0}}, {apply_interface_off_label, 0}},
    {apply_interface_calls_caption, 2, {{apply_interface_caption, 0}, {apply_interface_off_label, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 1}},
    {apply_interface_calls_caption, 2, {{apply_interface_caption, 0}, {-2, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 1}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 1}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 1}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 1}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 1}},
    {apply_interface_calls_restore, 1, {{apply_interface_settings, 0}}, {-1, 0}},
    {apply_interface_calls_refresh, 1, {{apply_interface_menu, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_interface_calls_named, 2, {{apply_interface_widget, 0}, {-3, 0}}, {-1, 0}},
};
// End of reference cases wjtszvkxsy.

// Reference cases, generated: set xyqkhrjkkq, 3 cases. Do not edit by hand.
enum CloseLoadScreenBuffer : int8_t { close_load_screen_screen, close_load_screen_upper_line, close_load_screen_lower_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CloseLoadScreenRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CloseLoadScreenCase {
    const char* name{};
    CloseLoadScreenRef screen_ref{};
    CloseLoadScreenRef screen_lower{};
    uint32_t screen_lower_length{};
    uint32_t screen_lower_capacity{};
    CloseLoadScreenRef screen_upper{};
    uint32_t screen_upper_length{};
    uint32_t screen_upper_capacity{};
    /// Index into close_load_screen_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_load_screen_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CloseLoadScreenCase close_load_screen_cases[] = {
    {"both locked", {close_load_screen_screen, 0}, {close_load_screen_lower_line, 1}, 5u, 6u, {close_load_screen_upper_line, 1}, 3u, 4u, 0, 13, 0, 5},
    {"decrement", {close_load_screen_screen, 0}, {close_load_screen_lower_line, 1}, 0u, 0u, {close_load_screen_upper_line, 1}, 0u, 0u, 13, 10, 5, 4},
    {"absent", {close_load_screen_screen, 0}, {-1, 0}, 8u, 0u, {-1, 0}, 9u, 0u, 23, 5, 9, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CloseLoadScreenChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CloseLoadScreenChange close_load_screen_changes[] = {
    {close_load_screen_screen, 0, 0x10},
    {close_load_screen_screen, 1, 0x6f},
    {close_load_screen_screen, 2, 0x88},
    {close_load_screen_screen, 125, 0x00},
    {close_load_screen_screen, 126, 0x00},
    {close_load_screen_screen, 128, 0x00},
    {close_load_screen_screen, 129, 0x00},
    {close_load_screen_screen, 133, 0x00},
    {close_load_screen_screen, 141, 0x00},
    {close_load_screen_screen, 142, 0x00},
    {close_load_screen_screen, 144, 0x00},
    {close_load_screen_screen, 145, 0x00},
    {close_load_screen_screen, 149, 0x00},
    {close_load_screen_screen, 0, 0x10},
    {close_load_screen_screen, 1, 0x6f},
    {close_load_screen_screen, 2, 0x88},
    {close_load_screen_screen, 125, 0x00},
    {close_load_screen_screen, 126, 0x00},
    {close_load_screen_screen, 128, 0x00},
    {close_load_screen_screen, 141, 0x00},
    {close_load_screen_screen, 142, 0x00},
    {close_load_screen_screen, 144, 0x00},
    {close_load_screen_upper_line, 0, 0x01},
    {close_load_screen_screen, 0, 0x10},
    {close_load_screen_screen, 1, 0x6f},
    {close_load_screen_screen, 2, 0x88},
    {close_load_screen_screen, 129, 0x00},
    {close_load_screen_screen, 145, 0x00},
};
enum CloseLoadScreenCalled : uint8_t { close_load_screen_calls_show, close_load_screen_calls_close_movie, close_load_screen_calls_free, close_load_screen_calls_buttons };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CloseLoadScreenCall {
    CloseLoadScreenCalled called{};
    uint8_t argument_count{};
    CloseLoadScreenRef arguments[1]{};
    CloseLoadScreenRef result{};
};
inline constexpr CloseLoadScreenCall close_load_screen_calls[] = {
    {close_load_screen_calls_show, 1, {{close_load_screen_screen, 0}}, {-1, 0}},
    {close_load_screen_calls_close_movie, 1, {{close_load_screen_screen, 157}}, {-1, 0}},
    {close_load_screen_calls_free, 1, {{close_load_screen_upper_line, 0}}, {-1, 0}},
    {close_load_screen_calls_free, 1, {{close_load_screen_lower_line, 0}}, {-1, 0}},
    {close_load_screen_calls_buttons, 1, {{close_load_screen_screen, 0}}, {-1, 0}},
    {close_load_screen_calls_show, 1, {{close_load_screen_screen, 0}}, {-1, 0}},
    {close_load_screen_calls_close_movie, 1, {{close_load_screen_screen, 157}}, {-1, 0}},
    {close_load_screen_calls_free, 1, {{close_load_screen_lower_line, 0}}, {-1, 0}},
    {close_load_screen_calls_buttons, 1, {{close_load_screen_screen, 0}}, {-1, 0}},
    {close_load_screen_calls_show, 1, {{close_load_screen_screen, 0}}, {-1, 0}},
    {close_load_screen_calls_close_movie, 1, {{close_load_screen_screen, 157}}, {-1, 0}},
    {close_load_screen_calls_buttons, 1, {{close_load_screen_screen, 0}}, {-1, 0}},
};
// End of reference cases xyqkhrjkkq.

// Reference cases, generated: set xsmzvrgtqg, 3 cases. Do not edit by hand.
enum CloseMessageBoxBuffer : int8_t { close_message_box_box, close_message_box_owned, close_message_box_lock, close_message_box_match };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CloseMessageBoxRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CloseMessageBoxCase {
    const char* name{};
    CloseMessageBoxRef box_ref{};
    uint8_t box_keep_draw{};
    CloseMessageBoxRef box_owned{};
    int32_t match_phase{};
    CloseMessageBoxRef match_slot{};
    /// Index into close_message_box_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_message_box_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CloseMessageBoxCase close_message_box_cases[] = {
    {"clear and phase one", {close_message_box_box, 0}, 0u, {close_message_box_owned, 0}, 1, {close_message_box_match, 0}, 0, 3, 0, 15},
    {"keep draw", {close_message_box_box, 0}, 1u, {-1, 0}, 0, {close_message_box_match, 0}, 3, 3, 15, 6},
    {"phase two windows missing", {close_message_box_box, 0}, 0u, {-1, 0}, 2, {close_message_box_match, 0}, 6, 3, 21, 13},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CloseMessageBoxChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CloseMessageBoxChange close_message_box_changes[] = {
    {close_message_box_box, 0, 0x10},
    {close_message_box_box, 1, 0xcb},
    {close_message_box_box, 2, 0xf4},
    {close_message_box_box, 0, 0x10},
    {close_message_box_box, 1, 0xcb},
    {close_message_box_box, 2, 0xf4},
    {close_message_box_box, 0, 0x10},
    {close_message_box_box, 1, 0xcb},
    {close_message_box_box, 2, 0xf4},
};
enum CloseMessageBoxCalled : uint8_t { close_message_box_calls_begin, close_message_box_calls_bind, close_message_box_calls_clear_draw, close_message_box_calls_set_draw, close_message_box_calls_release, close_message_box_calls_free, close_message_box_calls_find_window, close_message_box_calls_hide, close_message_box_calls_pop, close_message_box_calls_tear_down };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CloseMessageBoxCall {
    CloseMessageBoxCalled called{};
    uint8_t argument_count{};
    CloseMessageBoxRef arguments[2]{};
    CloseMessageBoxRef result{};
};
inline constexpr CloseMessageBoxCall close_message_box_calls[] = {
    {close_message_box_calls_begin, 0, {}, {close_message_box_lock, 0}},
    {close_message_box_calls_bind, 1, {{close_message_box_lock, 0}}, {close_message_box_lock, 0}},
    {close_message_box_calls_clear_draw, 1, {{close_message_box_lock, 0}}, {-1, 0}},
    {close_message_box_calls_release, 1, {{close_message_box_owned, 0}}, {-1, 0}},
    {close_message_box_calls_free, 1, {{close_message_box_owned, 0}}, {-1, 0}},
    {close_message_box_calls_begin, 0, {}, {close_message_box_lock, 0}},
    {close_message_box_calls_bind, 1, {{close_message_box_lock, 0}}, {close_message_box_lock, 0}},
    {close_message_box_calls_find_window, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {close_message_box_calls_find_window, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {close_message_box_calls_hide, 0, {}, {-1, 0}},
    {close_message_box_calls_begin, 0, {}, {close_message_box_lock, 0}},
    {close_message_box_calls_pop, 1, {{close_message_box_lock, 0}}, {-1, 0}},
    {close_message_box_calls_begin, 0, {}, {close_message_box_lock, 0}},
    {close_message_box_calls_pop, 1, {{close_message_box_lock, 0}}, {-1, 0}},
    {close_message_box_calls_tear_down, 1, {{close_message_box_box, 0}}, {-1, 0}},
    {close_message_box_calls_begin, 0, {}, {close_message_box_lock, 0}},
    {close_message_box_calls_bind, 1, {{close_message_box_lock, 0}}, {close_message_box_lock, 0}},
    {close_message_box_calls_set_draw, 1, {{close_message_box_lock, 0}}, {-1, 0}},
    {close_message_box_calls_begin, 0, {}, {close_message_box_lock, 0}},
    {close_message_box_calls_pop, 1, {{close_message_box_lock, 0}}, {-1, 0}},
    {close_message_box_calls_tear_down, 1, {{close_message_box_box, 0}}, {-1, 0}},
    {close_message_box_calls_begin, 0, {}, {close_message_box_lock, 0}},
    {close_message_box_calls_bind, 1, {{close_message_box_lock, 0}}, {close_message_box_lock, 0}},
    {close_message_box_calls_clear_draw, 1, {{close_message_box_lock, 0}}, {-1, 0}},
    {close_message_box_calls_begin, 0, {}, {close_message_box_lock, 0}},
    {close_message_box_calls_bind, 1, {{close_message_box_lock, 0}}, {close_message_box_lock, 0}},
    {close_message_box_calls_find_window, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {close_message_box_calls_find_window, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {close_message_box_calls_hide, 0, {}, {-1, 0}},
    {close_message_box_calls_begin, 0, {}, {close_message_box_lock, 0}},
    {close_message_box_calls_pop, 1, {{close_message_box_lock, 0}}, {-1, 0}},
    {close_message_box_calls_begin, 0, {}, {close_message_box_lock, 0}},
    {close_message_box_calls_pop, 1, {{close_message_box_lock, 0}}, {-1, 0}},
    {close_message_box_calls_tear_down, 1, {{close_message_box_box, 0}}, {-1, 0}},
};
// End of reference cases xsmzvrgtqg.

// Reference cases, generated: set jssgmsyyzt, 16 cases. Do not edit by hand.
enum MessageBoxResultBuffer : int8_t { message_box_result_box, message_box_result_event, message_box_result_ok_button, message_box_result_cancel_button, message_box_result_yes_button, message_box_result_no_button, message_box_result_ok_label, message_box_result_cancel_label, message_box_result_yes_label, message_box_result_no_label };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MessageBoxResultRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MessageBoxResultCase {
    const char* name{};
    MessageBoxResultRef box_ref{};
    MessageBoxResultRef event_ref{};
    uint8_t box_close{};
    uint32_t box_callback{};
    uint32_t event_code{};
    uint32_t result{};
    /// Index into message_box_result_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into message_box_result_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MessageBoxResultCase message_box_result_cases[] = {
    {"key taken", {message_box_result_box, 0}, {message_box_result_event, 0}, 0u, 0u, 13u, 1u, 0, 0, 0, 1},
    {"yes", {message_box_result_box, 0}, {message_box_result_event, 0}, 0u, 11514640u, 89u, 1u, 0, 1, 1, 10},
    {"cancel", {message_box_result_box, 0}, {message_box_result_event, 0}, 0u, 11514640u, 67u, 1u, 1, 1, 11, 10},
    {"ok", {message_box_result_box, 0}, {message_box_result_event, 0}, 0u, 11514640u, 79u, 1u, 2, 1, 21, 10},
    {"no", {message_box_result_box, 0}, {message_box_result_event, 0}, 0u, 11514640u, 78u, 1u, 3, 1, 31, 10},
    {"lowercase yes", {message_box_result_box, 0}, {message_box_result_event, 0}, 0u, 11514640u, 121u, 1u, 4, 1, 41, 10},
    {"label stays lower", {message_box_result_box, 0}, {message_box_result_event, 0}, 0u, 11514640u, 89u, 11514625u, 5, 0, 51, 9},
    {"yes missing", {message_box_result_box, 0}, {message_box_result_event, 0}, 0u, 11514640u, 89u, 11514625u, 5, 0, 60, 9},
    {"no overwrites yes", {message_box_result_box, 0}, {message_box_result_event, 0}, 0u, 11514640u, 89u, 1u, 5, 1, 69, 10},
    {"no callback", {message_box_result_box, 0}, {message_box_result_event, 0}, 0u, 0u, 89u, 1u, 6, 1, 79, 9},
    {"wide cancel", {message_box_result_box, 0}, {message_box_result_event, 0}, 0u, 11514640u, 65635u, 1u, 7, 1, 88, 10},
    {"negative ok", {message_box_result_box, 0}, {message_box_result_event, 0}, 0u, 11514640u, 4294967151u, 1u, 8, 1, 98, 10},
    {"high key result", {message_box_result_box, 0}, {message_box_result_event, 0}, 0u, 11514640u, 89u, 1u, 9, 1, 108, 10},
    {"first lower", {message_box_result_box, 0}, {message_box_result_event, 0}, 0u, 11514640u, 97u, 1u, 10, 1, 118, 10},
    {"last lower", {message_box_result_box, 0}, {message_box_result_event, 0}, 0u, 11514640u, 122u, 1u, 11, 1, 128, 10},
    {"no match", {message_box_result_box, 0}, {message_box_result_event, 0}, 0u, 11514640u, 64u, 11514625u, 12, 0, 138, 9},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MessageBoxResultChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MessageBoxResultChange message_box_result_changes[] = {
    {message_box_result_box, 23, 0x01},
    {message_box_result_box, 23, 0x01},
    {message_box_result_box, 23, 0x01},
    {message_box_result_box, 23, 0x01},
    {message_box_result_box, 23, 0x01},
    {message_box_result_box, 23, 0x01},
    {message_box_result_box, 23, 0x01},
    {message_box_result_box, 23, 0x01},
    {message_box_result_box, 23, 0x01},
    {message_box_result_box, 23, 0x01},
    {message_box_result_box, 23, 0x01},
    {message_box_result_box, 23, 0x01},
};
enum MessageBoxResultCalled : uint8_t { message_box_result_calls_take_key, message_box_result_calls_find, message_box_result_calls_lookup, message_box_result_calls_answer };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MessageBoxResultCall {
    MessageBoxResultCalled called{};
    uint8_t argument_count{};
    MessageBoxResultRef arguments[3]{};
    MessageBoxResultRef result{};
};
inline constexpr MessageBoxResultCall message_box_result_calls[] = {
    {message_box_result_calls_take_key, 2, {{message_box_result_box, 0}, {message_box_result_event, 0}}, {-1, 1}},
    {message_box_result_calls_take_key, 2, {{message_box_result_box, 0}, {message_box_result_event, 0}}, {-1, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_ok_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_cancel_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_yes_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_no_button, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_ok_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_cancel_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_yes_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_no_label, 0}},
    {message_box_result_calls_answer, 1, {{-1, 4}}, {-1, 0}},
    {message_box_result_calls_take_key, 2, {{message_box_result_box, 0}, {message_box_result_event, 0}}, {-1, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_ok_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_cancel_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_yes_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_no_button, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_ok_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_cancel_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_yes_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_no_label, 0}},
    {message_box_result_calls_answer, 1, {{-1, 2}}, {-1, 0}},
    {message_box_result_calls_take_key, 2, {{message_box_result_box, 0}, {message_box_result_event, 0}}, {-1, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_ok_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_cancel_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_yes_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_no_button, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_ok_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_cancel_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_yes_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_no_label, 0}},
    {message_box_result_calls_answer, 1, {{-1, 1}}, {-1, 0}},
    {message_box_result_calls_take_key, 2, {{message_box_result_box, 0}, {message_box_result_event, 0}}, {-1, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_ok_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_cancel_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_yes_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_no_button, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_ok_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_cancel_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_yes_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_no_label, 0}},
    {message_box_result_calls_answer, 1, {{-1, 8}}, {-1, 0}},
    {message_box_result_calls_take_key, 2, {{message_box_result_box, 0}, {message_box_result_event, 0}}, {-1, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_ok_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_cancel_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_yes_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_no_button, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_ok_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_cancel_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_yes_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_no_label, 0}},
    {message_box_result_calls_answer, 1, {{-1, 4}}, {-1, 0}},
    {message_box_result_calls_take_key, 2, {{message_box_result_box, 0}, {message_box_result_event, 0}}, {-1, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_ok_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_cancel_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_yes_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_no_button, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_ok_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_cancel_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_yes_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_no_label, 0}},
    {message_box_result_calls_take_key, 2, {{message_box_result_box, 0}, {message_box_result_event, 0}}, {-1, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_ok_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_cancel_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_no_button, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_ok_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_cancel_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_yes_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_no_label, 0}},
    {message_box_result_calls_take_key, 2, {{message_box_result_box, 0}, {message_box_result_event, 0}}, {-1, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_ok_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_cancel_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_yes_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_no_button, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_ok_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_cancel_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_yes_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_no_label, 0}},
    {message_box_result_calls_answer, 1, {{-1, 8}}, {-1, 0}},
    {message_box_result_calls_take_key, 2, {{message_box_result_box, 0}, {message_box_result_event, 0}}, {-1, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_ok_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_cancel_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_yes_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_no_button, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_ok_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_cancel_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_yes_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_no_label, 0}},
    {message_box_result_calls_take_key, 2, {{message_box_result_box, 0}, {message_box_result_event, 0}}, {-1, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_ok_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_cancel_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_yes_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_no_button, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_ok_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_cancel_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_yes_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_no_label, 0}},
    {message_box_result_calls_answer, 1, {{-1, 2}}, {-1, 0}},
    {message_box_result_calls_take_key, 2, {{message_box_result_box, 0}, {message_box_result_event, 0}}, {-1, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_ok_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_cancel_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_yes_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_no_button, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_ok_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_cancel_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_yes_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_no_label, 0}},
    {message_box_result_calls_answer, 1, {{-1, 1}}, {-1, 0}},
    {message_box_result_calls_take_key, 2, {{message_box_result_box, 0}, {message_box_result_event, 0}}, {-1, 256}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_ok_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_cancel_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_yes_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_no_button, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_ok_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_cancel_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_yes_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_no_label, 0}},
    {message_box_result_calls_answer, 1, {{-1, 4}}, {-1, 0}},
    {message_box_result_calls_take_key, 2, {{message_box_result_box, 0}, {message_box_result_event, 0}}, {-1, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_ok_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_cancel_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_yes_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_no_button, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_ok_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_cancel_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_yes_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_no_label, 0}},
    {message_box_result_calls_answer, 1, {{-1, 4}}, {-1, 0}},
    {message_box_result_calls_take_key, 2, {{message_box_result_box, 0}, {message_box_result_event, 0}}, {-1, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_ok_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_cancel_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_yes_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_no_button, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_ok_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_cancel_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_yes_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_no_label, 0}},
    {message_box_result_calls_answer, 1, {{-1, 4}}, {-1, 0}},
    {message_box_result_calls_take_key, 2, {{message_box_result_box, 0}, {message_box_result_event, 0}}, {-1, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_ok_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_cancel_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_yes_button, 0}},
    {message_box_result_calls_find, 3, {{message_box_result_box, 0}, {-3, 0}, {-3, 0}}, {message_box_result_no_button, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_ok_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_cancel_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_yes_label, 0}},
    {message_box_result_calls_lookup, 1, {{-3, 0}}, {message_box_result_no_label, 0}},
};
// End of reference cases jssgmsyyzt.

// Reference cases, generated: set rwnrypskxm, 8 cases. Do not edit by hand.
enum PresentMovieFrameBuffer : int8_t { present_movie_frame_screen };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PresentMovieFrameRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PresentMovieFrameCase {
    const char* name{};
    PresentMovieFrameRef self{};
    uint32_t screen_frames{};
    uint32_t result{};
    /// Index into present_movie_frame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PresentMovieFrameCase present_movie_frame_cases[] = {
    {"no movie", {present_movie_frame_screen, 0}, 0u, 1u, 0, 2},
    {"half", {present_movie_frame_screen, 0}, 10u, 1u, 2, 4},
    {"empty percent", {present_movie_frame_screen, 0}, 10u, 1u, 6, 4},
    {"past the end", {present_movie_frame_screen, 0}, 10u, 1u, 10, 4},
    {"first frame", {present_movie_frame_screen, 0}, 10u, 1u, 14, 4},
    {"below zero", {present_movie_frame_screen, 0}, 10u, 1u, 18, 4},
    {"one frame", {present_movie_frame_screen, 0}, 1u, 1u, 22, 4},
    {"full", {present_movie_frame_screen, 0}, 100u, 1u, 26, 4},
};
enum PresentMovieFrameCalled : uint8_t { present_movie_frame_calls_step_screen, present_movie_frame_calls_step_movie, present_movie_frame_calls_percent, present_movie_frame_calls_show };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PresentMovieFrameCall {
    PresentMovieFrameCalled called{};
    uint8_t argument_count{};
    PresentMovieFrameRef arguments[2]{};
    PresentMovieFrameRef result{};
};
inline constexpr PresentMovieFrameCall present_movie_frame_calls[] = {
    {present_movie_frame_calls_step_screen, 1, {{present_movie_frame_screen, 0}}, {-1, 0}},
    {present_movie_frame_calls_step_movie, 1, {{present_movie_frame_screen, 157}}, {-1, 0}},
    {present_movie_frame_calls_step_screen, 1, {{present_movie_frame_screen, 0}}, {-1, 0}},
    {present_movie_frame_calls_step_movie, 1, {{present_movie_frame_screen, 157}}, {-1, 0}},
    {present_movie_frame_calls_percent, 0, {}, {-1, 50}},
    {present_movie_frame_calls_show, 2, {{present_movie_frame_screen, 157}, {-1, 4}}, {-1, 0}},
    {present_movie_frame_calls_step_screen, 1, {{present_movie_frame_screen, 0}}, {-1, 0}},
    {present_movie_frame_calls_step_movie, 1, {{present_movie_frame_screen, 157}}, {-1, 0}},
    {present_movie_frame_calls_percent, 0, {}, {-1, 0}},
    {present_movie_frame_calls_show, 2, {{present_movie_frame_screen, 157}, {-1, 1}}, {-1, 0}},
    {present_movie_frame_calls_step_screen, 1, {{present_movie_frame_screen, 0}}, {-1, 0}},
    {present_movie_frame_calls_step_movie, 1, {{present_movie_frame_screen, 157}}, {-1, 0}},
    {present_movie_frame_calls_percent, 0, {}, {-1, 250}},
    {present_movie_frame_calls_show, 2, {{present_movie_frame_screen, 157}, {-1, 10}}, {-1, 0}},
    {present_movie_frame_calls_step_screen, 1, {{present_movie_frame_screen, 0}}, {-1, 0}},
    {present_movie_frame_calls_step_movie, 1, {{present_movie_frame_screen, 157}}, {-1, 0}},
    {present_movie_frame_calls_percent, 0, {}, {-1, 20}},
    {present_movie_frame_calls_show, 2, {{present_movie_frame_screen, 157}, {-1, 1}}, {-1, 0}},
    {present_movie_frame_calls_step_screen, 1, {{present_movie_frame_screen, 0}}, {-1, 0}},
    {present_movie_frame_calls_step_movie, 1, {{present_movie_frame_screen, 157}}, {-1, 0}},
    {present_movie_frame_calls_percent, 0, {}, {-1, 4294967246}},
    {present_movie_frame_calls_show, 2, {{present_movie_frame_screen, 157}, {-1, 1}}, {-1, 0}},
    {present_movie_frame_calls_step_screen, 1, {{present_movie_frame_screen, 0}}, {-1, 0}},
    {present_movie_frame_calls_step_movie, 1, {{present_movie_frame_screen, 157}}, {-1, 0}},
    {present_movie_frame_calls_percent, 0, {}, {-1, 0}},
    {present_movie_frame_calls_show, 2, {{present_movie_frame_screen, 157}, {-1, 1}}, {-1, 0}},
    {present_movie_frame_calls_step_screen, 1, {{present_movie_frame_screen, 0}}, {-1, 0}},
    {present_movie_frame_calls_step_movie, 1, {{present_movie_frame_screen, 157}}, {-1, 0}},
    {present_movie_frame_calls_percent, 0, {}, {-1, 100}},
    {present_movie_frame_calls_show, 2, {{present_movie_frame_screen, 157}, {-1, 99}}, {-1, 0}},
};
// End of reference cases rwnrypskxm.

// Reference cases, generated: set qwxmkxzxxw, 1 case. Do not edit by hand.
enum CloseMultiplayerBuffer : int8_t { close_multiplayer_box };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CloseMultiplayerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CloseMultiplayerCase {
    const char* name{};
    CloseMultiplayerRef self{};
    uint8_t multi_open{};
    bool multi_open_written{};
    uint8_t multi_open_after{};
    /// Index into close_multiplayer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_multiplayer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CloseMultiplayerCase close_multiplayer_cases[] = {
    {"close", {close_multiplayer_box, 0}, 1u, true, 0u, 0, 3, 0, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CloseMultiplayerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CloseMultiplayerChange close_multiplayer_changes[] = {
    {close_multiplayer_box, 0, 0x10},
    {close_multiplayer_box, 1, 0x8b},
    {close_multiplayer_box, 2, 0x90},
};
enum CloseMultiplayerCalled : uint8_t { close_multiplayer_calls_tear_down };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CloseMultiplayerCall {
    CloseMultiplayerCalled called{};
    uint8_t argument_count{};
    CloseMultiplayerRef arguments[1]{};
    CloseMultiplayerRef result{};
};
inline constexpr CloseMultiplayerCall close_multiplayer_calls[] = {
    {close_multiplayer_calls_tear_down, 1, {{close_multiplayer_box, 0}}, {-1, 0}},
};
// End of reference cases qwxmkxzxxw.

// Reference cases, generated: set nkntwhzphg, 5 cases. Do not edit by hand.
enum ApplyMusicBuffer : int8_t { apply_music_menu, apply_music_event, apply_music_slider, apply_music_settings, apply_music_caption, apply_music_caption_table, apply_music_menu_table, apply_music_settings_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ApplyMusicRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ApplyMusicCase {
    const char* name{};
    ApplyMusicRef menu_ref{};
    ApplyMusicRef event_ref{};
    ApplyMusicRef menu_methods{};
    ApplyMusicRef menu_settings{};
    ApplyMusicRef menu_caption{};
    /// Bit pattern.
    uint32_t menu_scale{};
    /// Bit pattern.
    uint32_t menu_divisor{};
    ApplyMusicRef event_widget{};
    int32_t slider_index{};
    ApplyMusicRef settings_methods{};
    uint8_t settings_music_on{};
    ApplyMusicRef caption_methods{};
    /// Index into apply_music_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ApplyMusicCase apply_music_cases[] = {
    {"volume exact", {apply_music_menu, 0}, {apply_music_event, 0}, {-1, 0}, {apply_music_settings, 0}, {apply_music_caption, 0}, 0x40000000u, 0x40800000u, {apply_music_slider, 0}, 10, {-1, 0}, 0u, {apply_music_caption_table, 0}, 0, 5},
    {"volume truncated", {apply_music_menu, 0}, {apply_music_event, 0}, {-1, 0}, {apply_music_settings, 0}, {apply_music_caption, 0}, 0x3f800000u, 0x40400000u, {apply_music_slider, 0}, 10, {-1, 0}, 0u, {apply_music_caption_table, 0}, 5, 5},
    {"enabled from off", {apply_music_menu, 0}, {apply_music_event, 0}, {apply_music_menu_table, 0}, {apply_music_settings, 0}, {-1, 0}, 0x00000000u, 0x00000000u, {apply_music_slider, 0}, 0, {-1, 0}, 0u, {-1, 0}, 10, 4},
    {"enabled from on", {apply_music_menu, 0}, {apply_music_event, 0}, {apply_music_menu_table, 0}, {apply_music_settings, 0}, {-1, 0}, 0x00000000u, 0x00000000u, {apply_music_slider, 0}, 0, {-1, 0}, 2u, {-1, 0}, 14, 4},
    {"defaults", {apply_music_menu, 0}, {apply_music_event, 0}, {apply_music_menu_table, 0}, {apply_music_settings, 0}, {-1, 0}, 0x00000000u, 0x00000000u, {apply_music_slider, 0}, 0, {apply_music_settings_table, 0}, 0u, {-1, 0}, 18, 3},
};
enum ApplyMusicCalled : uint8_t { apply_music_calls_named, apply_music_calls_send_enabled, apply_music_calls_send_volume, apply_music_calls_caption, apply_music_calls_restore, apply_music_calls_refresh };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ApplyMusicCall {
    ApplyMusicCalled called{};
    uint8_t argument_count{};
    ApplyMusicRef arguments[2]{};
    ApplyMusicRef result{};
};
inline constexpr ApplyMusicCall apply_music_calls[] = {
    {apply_music_calls_named, 2, {{apply_music_slider, 0}, {-3, 0}}, {-1, 0}},
    {apply_music_calls_named, 2, {{apply_music_slider, 0}, {-3, 0}}, {-1, 0}},
    {apply_music_calls_named, 2, {{apply_music_slider, 0}, {-3, 0}}, {-1, 1}},
    {apply_music_calls_send_volume, 2, {{apply_music_settings, 0}, {-1, 5}}, {-1, 0}},
    {apply_music_calls_caption, 2, {{apply_music_caption, 0}, {-2, 0}}, {-1, 0}},
    {apply_music_calls_named, 2, {{apply_music_slider, 0}, {-3, 0}}, {-1, 0}},
    {apply_music_calls_named, 2, {{apply_music_slider, 0}, {-3, 0}}, {-1, 0}},
    {apply_music_calls_named, 2, {{apply_music_slider, 0}, {-3, 0}}, {-1, 1}},
    {apply_music_calls_send_volume, 2, {{apply_music_settings, 0}, {-1, 3}}, {-1, 0}},
    {apply_music_calls_caption, 2, {{apply_music_caption, 0}, {-2, 0}}, {-1, 0}},
    {apply_music_calls_named, 2, {{apply_music_slider, 0}, {-3, 0}}, {-1, 0}},
    {apply_music_calls_named, 2, {{apply_music_slider, 0}, {-3, 0}}, {-1, 1}},
    {apply_music_calls_send_enabled, 2, {{apply_music_settings, 0}, {-1, 1}}, {-1, 0}},
    {apply_music_calls_refresh, 1, {{apply_music_menu, 0}}, {-1, 0}},
    {apply_music_calls_named, 2, {{apply_music_slider, 0}, {-3, 0}}, {-1, 0}},
    {apply_music_calls_named, 2, {{apply_music_slider, 0}, {-3, 0}}, {-1, 1}},
    {apply_music_calls_send_enabled, 2, {{apply_music_settings, 0}, {-1, 0}}, {-1, 0}},
    {apply_music_calls_refresh, 1, {{apply_music_menu, 0}}, {-1, 0}},
    {apply_music_calls_named, 2, {{apply_music_slider, 0}, {-3, 0}}, {-1, 1}},
    {apply_music_calls_restore, 1, {{apply_music_settings, 0}}, {-1, 0}},
    {apply_music_calls_refresh, 1, {{apply_music_menu, 0}}, {-1, 0}},
};
// End of reference cases nkntwhzphg.

// Reference cases, generated: set pxvrmrwtvk, 6 cases. Do not edit by hand.
enum SwitchPageBuffer : int8_t { switch_page_box, switch_page_event, switch_page_widget, switch_page_slots, switch_page_old_page, switch_page_created };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SwitchPageRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SwitchPageCase {
    const char* name{};
    SwitchPageRef box_ref{};
    SwitchPageRef event_ref{};
    uint8_t box_close{};
    SwitchPageRef box_page{};
    SwitchPageRef event_widget{};
    SwitchPageRef widget_methods{};
    uint8_t old_page_close{};
    /// Index into switch_page_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into switch_page_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SwitchPageCase switch_page_cases[] = {
    {"briefing", {switch_page_box, 0}, {switch_page_event, 0}, 0u, {switch_page_old_page, 0}, {switch_page_widget, 0}, {switch_page_slots, 0}, 0u, 0, 2, 0, 4},
    {"radio rejects", {switch_page_box, 0}, {switch_page_event, 0}, 0u, {switch_page_old_page, 0}, {switch_page_widget, 0}, {switch_page_slots, 0}, 0u, 2, 0, 4, 5},
    {"settings", {switch_page_box, 0}, {switch_page_event, 0}, 0u, {switch_page_old_page, 0}, {switch_page_widget, 0}, {-1, 0}, 0u, 2, 2, 9, 4},
    {"keys", {switch_page_box, 0}, {switch_page_event, 0}, 0u, {switch_page_old_page, 0}, {switch_page_widget, 0}, {-1, 0}, 0u, 4, 2, 13, 5},
    {"ok", {switch_page_box, 0}, {switch_page_event, 0}, 0u, {switch_page_old_page, 0}, {switch_page_widget, 0}, {-1, 0}, 0u, 6, 2, 18, 4},
    {"nothing", {switch_page_box, 0}, {switch_page_event, 0}, 0u, {switch_page_old_page, 0}, {switch_page_widget, 0}, {-1, 0}, 0u, 8, 0, 22, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SwitchPageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SwitchPageChange switch_page_changes[] = {
    {switch_page_box, 166, 0x15},
    {switch_page_old_page, 23, 0x01},
    {switch_page_box, 166, 0x15},
    {switch_page_old_page, 23, 0x01},
    {switch_page_box, 166, 0x15},
    {switch_page_old_page, 23, 0x01},
    {switch_page_box, 23, 0x01},
    {switch_page_old_page, 23, 0x01},
};
enum SwitchPageCalled : uint8_t { switch_page_calls_named, switch_page_calls_alloc, switch_page_calls_briefing, switch_page_calls_settings, switch_page_calls_keys, switch_page_calls_radio };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SwitchPageCall {
    SwitchPageCalled called{};
    uint8_t argument_count{};
    SwitchPageRef arguments[2]{};
    SwitchPageRef result{};
};
inline constexpr SwitchPageCall switch_page_calls[] = {
    {switch_page_calls_named, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 1}},
    {switch_page_calls_radio, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 1}},
    {switch_page_calls_alloc, 1, {{-1, 153}}, {switch_page_created, 0}},
    {switch_page_calls_briefing, 2, {{switch_page_created, 0}, {switch_page_box, 0}}, {switch_page_created, 0}},
    {switch_page_calls_named, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 1}},
    {switch_page_calls_radio, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 0}},
    {switch_page_calls_named, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 0}},
    {switch_page_calls_named, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 0}},
    {switch_page_calls_named, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 0}},
    {switch_page_calls_named, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 0}},
    {switch_page_calls_named, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 1}},
    {switch_page_calls_alloc, 1, {{-1, 297}}, {switch_page_created, 0}},
    {switch_page_calls_settings, 2, {{switch_page_created, 0}, {switch_page_box, 0}}, {switch_page_created, 0}},
    {switch_page_calls_named, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 0}},
    {switch_page_calls_named, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 0}},
    {switch_page_calls_named, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 1}},
    {switch_page_calls_alloc, 1, {{-1, 297}}, {switch_page_created, 0}},
    {switch_page_calls_keys, 2, {{switch_page_created, 0}, {switch_page_box, 0}}, {switch_page_created, 0}},
    {switch_page_calls_named, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 0}},
    {switch_page_calls_named, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 0}},
    {switch_page_calls_named, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 0}},
    {switch_page_calls_named, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 1}},
    {switch_page_calls_named, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 0}},
    {switch_page_calls_named, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 0}},
    {switch_page_calls_named, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 0}},
    {switch_page_calls_named, 2, {{switch_page_widget, 0}, {-3, 0}}, {-1, 0}},
};
// End of reference cases pxvrmrwtvk.

// Reference cases, generated: set xtjzgrrwzz, 2 cases. Do not edit by hand.
enum ShowPlaceholdersBuffer : int8_t { show_placeholders_version_fmt, show_placeholders_map_fmt, show_placeholders_fantasy, show_placeholders_box };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShowPlaceholdersRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ShowPlaceholdersCase {
    const char* name{};
    /// Index into show_placeholders_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ShowPlaceholdersCase show_placeholders_cases[] = {
    {"four boxes", 0, 11},
    {"full line", 11, 11},
};
enum ShowPlaceholdersCalled : uint8_t { show_placeholders_calls_lookup, show_placeholders_calls_alloc, show_placeholders_calls_construct };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShowPlaceholdersCall {
    ShowPlaceholdersCalled called{};
    uint8_t argument_count{};
    ShowPlaceholdersRef arguments[4]{};
    ShowPlaceholdersRef result{};
};
inline constexpr ShowPlaceholdersCall show_placeholders_calls[] = {
    {show_placeholders_calls_lookup, 1, {{-3, 0}}, {show_placeholders_version_fmt, 0}},
    {show_placeholders_calls_alloc, 1, {{-1, 171}}, {show_placeholders_box, 0}},
    {show_placeholders_calls_construct, 4, {{show_placeholders_box, 0}, {-2, 0}, {-1, 1}, {-1, 0}}, {show_placeholders_box, 0}},
    {show_placeholders_calls_lookup, 1, {{-3, 0}}, {show_placeholders_map_fmt, 0}},
    {show_placeholders_calls_alloc, 1, {{-1, 171}}, {show_placeholders_box, 0}},
    {show_placeholders_calls_construct, 4, {{show_placeholders_box, 0}, {-2, 0}, {-1, 1}, {-1, 0}}, {show_placeholders_box, 0}},
    {show_placeholders_calls_alloc, 1, {{-1, 171}}, {show_placeholders_box, 0}},
    {show_placeholders_calls_construct, 4, {{show_placeholders_box, 0}, {-3, 0}, {-1, 1}, {-1, 0}}, {show_placeholders_box, 0}},
    {show_placeholders_calls_alloc, 1, {{-1, 171}}, {show_placeholders_box, 0}},
    {show_placeholders_calls_lookup, 1, {{-3, 0}}, {show_placeholders_fantasy, 0}},
    {show_placeholders_calls_construct, 4, {{show_placeholders_box, 0}, {show_placeholders_fantasy, 0}, {-1, 1}, {-1, 0}}, {show_placeholders_box, 0}},
    {show_placeholders_calls_lookup, 1, {{-3, 0}}, {show_placeholders_version_fmt, 0}},
    {show_placeholders_calls_alloc, 1, {{-1, 171}}, {show_placeholders_box, 0}},
    {show_placeholders_calls_construct, 4, {{show_placeholders_box, 0}, {-2, 0}, {-1, 1}, {-1, 0}}, {show_placeholders_box, 0}},
    {show_placeholders_calls_lookup, 1, {{-3, 0}}, {show_placeholders_map_fmt, 0}},
    {show_placeholders_calls_alloc, 1, {{-1, 171}}, {show_placeholders_box, 0}},
    {show_placeholders_calls_construct, 4, {{show_placeholders_box, 0}, {-2, 0}, {-1, 1}, {-1, 0}}, {show_placeholders_box, 0}},
    {show_placeholders_calls_alloc, 1, {{-1, 171}}, {show_placeholders_box, 0}},
    {show_placeholders_calls_construct, 4, {{show_placeholders_box, 0}, {-3, 0}, {-1, 1}, {-1, 0}}, {show_placeholders_box, 0}},
    {show_placeholders_calls_alloc, 1, {{-1, 171}}, {show_placeholders_box, 0}},
    {show_placeholders_calls_lookup, 1, {{-3, 0}}, {show_placeholders_fantasy, 0}},
    {show_placeholders_calls_construct, 4, {{show_placeholders_box, 0}, {show_placeholders_fantasy, 0}, {-1, 1}, {-1, 0}}, {show_placeholders_box, 0}},
};
// End of reference cases xtjzgrrwzz.

// Reference cases, generated: set vwhjvwtkpp, 5 cases. Do not edit by hand.
enum FillProgressBuffer : int8_t { fill_progress_screen, fill_progress_game, fill_progress_details, fill_progress_percent_widget, fill_progress_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FillProgressRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FillProgressCase {
    const char* name{};
    FillProgressRef screen_ref{};
    uint32_t game_mission{};
    uint32_t game_present{};
    uint8_t game_status{};
    FillProgressRef game_info{};
    uint8_t game_progress{};
    uint8_t details_mark{};
    FillProgressRef percent_widget_methods{};
    FillProgressRef match_slot{};
    /// Index into fill_progress_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fill_progress_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FillProgressCase fill_progress_cases[] = {
    {"not multiplayer", {fill_progress_screen, 0}, 8u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, {fill_progress_game, 0}, 0, 0, 0, 1},
    {"empty seats", {fill_progress_screen, 0}, 8u, 0u, 0u, {-1, 0}, 0u, 0u, {-1, 0}, {fill_progress_game, 0}, 0, 0, 1, 1},
    {"last seat 0", {fill_progress_screen, 0}, 8u, 1u, 3u, {fill_progress_details, 0}, 37u, 0u, {fill_progress_table, 0}, {fill_progress_game, 0}, 0, 0, 2, 1},
    {"last seat 1", {fill_progress_screen, 0}, 8u, 1u, 3u, {fill_progress_details, 0}, 37u, 1u, {fill_progress_table, 0}, {fill_progress_game, 0}, 0, 1, 3, 12},
    {"last seat 2", {fill_progress_screen, 0}, 8u, 1u, 3u, {fill_progress_details, 0}, 37u, 2u, {fill_progress_table, 0}, {fill_progress_game, 0}, 1, 0, 15, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FillProgressChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FillProgressChange fill_progress_changes[] = {
    {fill_progress_percent_widget, 20, 0x01},
};
enum FillProgressCalled : uint8_t { fill_progress_calls_kind, fill_progress_calls_find, fill_progress_calls_overflow, fill_progress_calls_grow, fill_progress_calls_append, fill_progress_calls_flag, fill_progress_calls_release, fill_progress_calls_caption, fill_progress_calls_assign };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FillProgressCall {
    FillProgressCalled called{};
    uint8_t argument_count{};
    FillProgressRef arguments[3]{};
    FillProgressRef result{};
};
inline constexpr FillProgressCall fill_progress_calls[] = {
    {fill_progress_calls_kind, 1, {{-1, 8}}, {-1, 2}},
    {fill_progress_calls_kind, 1, {{-1, 8}}, {-1, 3}},
    {fill_progress_calls_kind, 1, {{-1, 8}}, {-1, 3}},
    {fill_progress_calls_kind, 1, {{-1, 8}}, {-1, 3}},
    {fill_progress_calls_assign, 3, {{-2, 0}, {-3, 0}, {-1, 10}}, {-1, 0}},
    {fill_progress_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {fill_progress_calls_find, 3, {{fill_progress_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fill_progress_calls_grow, 3, {{-2, 0}, {-1, 13}, {-1, 1}}, {-1, 0}},
    {fill_progress_calls_append, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {fill_progress_calls_find, 3, {{fill_progress_screen, 0}, {-3, 0}, {-3, 0}}, {fill_progress_percent_widget, 0}},
    {fill_progress_calls_caption, 3, {{fill_progress_percent_widget, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {fill_progress_calls_grow, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {fill_progress_calls_grow, 3, {{-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {fill_progress_calls_find, 3, {{fill_progress_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {fill_progress_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {fill_progress_calls_kind, 1, {{-1, 8}}, {-1, 3}},
};
// End of reference cases vwhjvwtkpp.

// Reference cases, generated: set gjmkvyyjqz, 4 cases. Do not edit by hand.
enum CloseRejectBuffer : int8_t { close_reject_box, close_reject_owned, close_reject_match };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CloseRejectRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CloseRejectCase {
    const char* name{};
    CloseRejectRef self{};
    CloseRejectRef box_owned{};
    int32_t match_phase{};
    CloseRejectRef match_slot{};
    /// Index into close_reject_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_reject_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CloseRejectCase close_reject_cases[] = {
    {"phase one", {close_reject_box, 0}, {close_reject_owned, 0}, 1, {close_reject_match, 0}, 0, 3, 0, 4},
    {"phase three", {close_reject_box, 0}, {-1, 0}, 3, {close_reject_match, 0}, 3, 3, 4, 1},
    {"phase zero", {close_reject_box, 0}, {-1, 0}, 0, {close_reject_match, 0}, 6, 3, 5, 1},
    {"phase two", {close_reject_box, 0}, {close_reject_owned, 0}, 2, {close_reject_match, 0}, 9, 3, 6, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CloseRejectChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CloseRejectChange close_reject_changes[] = {
    {close_reject_box, 0, 0x10},
    {close_reject_box, 1, 0x59},
    {close_reject_box, 2, 0xba},
    {close_reject_box, 0, 0x10},
    {close_reject_box, 1, 0x59},
    {close_reject_box, 2, 0xba},
    {close_reject_box, 0, 0x10},
    {close_reject_box, 1, 0x59},
    {close_reject_box, 2, 0xba},
    {close_reject_box, 0, 0x10},
    {close_reject_box, 1, 0x59},
    {close_reject_box, 2, 0xba},
};
enum CloseRejectCalled : uint8_t { close_reject_calls_hide, close_reject_calls_release, close_reject_calls_free, close_reject_calls_tear_down };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CloseRejectCall {
    CloseRejectCalled called{};
    uint8_t argument_count{};
    CloseRejectRef arguments[1]{};
    CloseRejectRef result{};
};
inline constexpr CloseRejectCall close_reject_calls[] = {
    {close_reject_calls_hide, 0, {}, {-1, 0}},
    {close_reject_calls_release, 1, {{close_reject_owned, 0}}, {-1, 0}},
    {close_reject_calls_free, 1, {{close_reject_owned, 0}}, {-1, 0}},
    {close_reject_calls_tear_down, 1, {{close_reject_box, 0}}, {-1, 0}},
    {close_reject_calls_tear_down, 1, {{close_reject_box, 0}}, {-1, 0}},
    {close_reject_calls_tear_down, 1, {{close_reject_box, 0}}, {-1, 0}},
    {close_reject_calls_hide, 0, {}, {-1, 0}},
    {close_reject_calls_release, 1, {{close_reject_owned, 0}}, {-1, 0}},
    {close_reject_calls_free, 1, {{close_reject_owned, 0}}, {-1, 0}},
    {close_reject_calls_tear_down, 1, {{close_reject_box, 0}}, {-1, 0}},
};
// End of reference cases gjmkvyyjqz.

// Reference cases, generated: set ngnxhnjskt, 2 cases. Do not edit by hand.
enum SendRejectBuffer : int8_t { send_reject_box, send_reject_event, send_reject_widget };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SendRejectRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SendRejectCase {
    const char* name{};
    SendRejectRef box_ref{};
    SendRejectRef event_ref{};
    uint8_t box_close{};
    uint32_t box_selected{};
    SendRejectRef event_widget{};
    /// Index into send_reject_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into send_reject_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SendRejectCase send_reject_cases[] = {
    {"other control", {send_reject_box, 0}, {send_reject_event, 0}, 0u, 42u, {-1, 0}, 0, 0, 0, 1},
    {"reject", {send_reject_box, 0}, {send_reject_event, 0}, 0u, 42u, {-1, 0}, 0, 1, 1, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SendRejectChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SendRejectChange send_reject_changes[] = {
    {send_reject_box, 23, 0x01},
};
enum SendRejectCalled : uint8_t { send_reject_calls_named, send_reject_calls_send };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SendRejectCall {
    SendRejectCalled called{};
    uint8_t argument_count{};
    SendRejectRef arguments[2]{};
    SendRejectRef result{};
};
inline constexpr SendRejectCall send_reject_calls[] = {
    {send_reject_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {send_reject_calls_named, 2, {{-1, 0}, {-3, 0}}, {-1, 1}},
    {send_reject_calls_send, 2, {{-1, 42}, {-1, 6}}, {-1, 0}},
};
// End of reference cases ngnxhnjskt.

// Reference cases, generated: set mnyqzvtyms, 7 cases. Do not edit by hand.
enum OpenSavedBuffer : int8_t { open_saved_screen, open_saved_game, open_saved_source, open_saved_slot, open_saved_read_name, open_saved_composed, open_saved_lock, open_saved_menu_store, open_saved_box_store, open_saved_notice_text, open_saved_options, open_saved_rules, open_saved_mission, open_saved_book, open_saved_book_title, open_saved_campaign };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenSavedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OpenSavedCase {
    const char* name{};
    OpenSavedRef screen_ref{};
    OpenSavedRef screen_name_source{};
    OpenSavedRef screen_name_slot{};
    int32_t game_phase{};
    uint32_t game_script{};
    uint16_t game_link{};
    OpenSavedRef options_rules{};
    OpenSavedRef book_name{};
    OpenSavedRef match_slot{};
    OpenSavedRef preferences{};
    uint32_t result{};
    /// Index into open_saved_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_saved_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OpenSavedCase open_saved_cases[] = {
    {"missing quiet", {open_saved_screen, 0}, {open_saved_source, 0}, {open_saved_slot, 0}, 0, 0u, 255u, {-1, 0}, {-1, 0}, {open_saved_game, 0}, {open_saved_options, 0}, 0u, 0, 13, 0, 15},
    {"missing skirmish", {open_saved_screen, 0}, {open_saved_source, 0}, {open_saved_slot, 0}, 3, 0u, 255u, {-1, 0}, {-1, 0}, {open_saved_game, 0}, {open_saved_options, 0}, 0u, 13, 13, 15, 16},
    {"saved rules", {open_saved_screen, 0}, {open_saved_source, 0}, {open_saved_slot, 0}, 0, 0u, 2u, {open_saved_rules, 0}, {-1, 0}, {open_saved_game, 0}, {open_saved_options, 0}, 1u, 26, 16, 31, 33},
    {"other rules", {open_saved_screen, 0}, {open_saved_source, 0}, {open_saved_slot, 0}, 0, 0u, 2u, {open_saved_rules, 0}, {-1, 0}, {open_saved_game, 0}, {open_saved_options, 0}, 1u, 42, 15, 64, 33},
    {"same book", {open_saved_screen, 0}, {open_saved_source, 0}, {open_saved_slot, 0}, 0, 0u, 2u, {open_saved_rules, 0}, {open_saved_book_title, 0}, {open_saved_game, 0}, {open_saved_options, 0}, 1u, 57, 12, 97, 27},
    {"changed book", {open_saved_screen, 0}, {open_saved_source, 0}, {open_saved_slot, 0}, 0, 0u, 2u, {open_saved_rules, 0}, {open_saved_book_title, 0}, {open_saved_game, 0}, {open_saved_options, 0}, 1u, 69, 12, 124, 29},
    {"expansion units", {open_saved_screen, 0}, {open_saved_source, 0}, {open_saved_slot, 0}, 0, 0u, 2u, {open_saved_rules, 0}, {-1, 0}, {open_saved_game, 0}, {open_saved_options, 0}, 0u, 81, 9, 153, 18},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpenSavedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OpenSavedChange open_saved_changes[] = {
    {open_saved_game, 105772, 0x73},
    {open_saved_game, 105773, 0x61},
    {open_saved_game, 105774, 0x76},
    {open_saved_game, 105775, 0x65},
    {open_saved_game, 105776, 0x5c},
    {open_saved_game, 105777, 0x73},
    {open_saved_game, 105778, 0x6c},
    {open_saved_game, 105779, 0x6f},
    {open_saved_game, 105780, 0x74},
    {open_saved_game, 106388, 0xfe},
    {open_saved_menu_store, 0, 0x10},
    {open_saved_menu_store, 1, 0xd4},
    {open_saved_menu_store, 2, 0x9e},
    {open_saved_game, 105772, 0x73},
    {open_saved_game, 105773, 0x61},
    {open_saved_game, 105774, 0x76},
    {open_saved_game, 105775, 0x65},
    {open_saved_game, 105776, 0x5c},
    {open_saved_game, 105777, 0x73},
    {open_saved_game, 105778, 0x6c},
    {open_saved_game, 105779, 0x6f},
    {open_saved_game, 105780, 0x74},
    {open_saved_game, 106388, 0xfe},
    {open_saved_menu_store, 0, 0x10},
    {open_saved_menu_store, 1, 0xd4},
    {open_saved_menu_store, 2, 0x9e},
    {open_saved_game, 12392, 0x07},
    {open_saved_game, 105772, 0x73},
    {open_saved_game, 105773, 0x61},
    {open_saved_game, 105774, 0x76},
    {open_saved_game, 105775, 0x65},
    {open_saved_game, 105776, 0x5c},
    {open_saved_game, 105777, 0x73},
    {open_saved_game, 105778, 0x6c},
    {open_saved_game, 105779, 0x6f},
    {open_saved_game, 105780, 0x74},
    {open_saved_game, 106028, 0x01},
    {open_saved_game, 106388, 0x03},
    {open_saved_rules, 4, 0x02},
    {open_saved_rules, 8, 0x03},
    {open_saved_rules, 21, 0x01},
    {open_saved_rules, 22, 0x01},
    {open_saved_game, 12392, 0x05},
    {open_saved_game, 105772, 0x73},
    {open_saved_game, 105773, 0x61},
    {open_saved_game, 105774, 0x76},
    {open_saved_game, 105775, 0x65},
    {open_saved_game, 105776, 0x5c},
    {open_saved_game, 105777, 0x73},
    {open_saved_game, 105778, 0x6c},
    {open_saved_game, 105779, 0x6f},
    {open_saved_game, 105780, 0x74},
    {open_saved_game, 106028, 0x01},
    {open_saved_game, 106388, 0x03},
    {open_saved_rules, 4, 0x01},
    {open_saved_rules, 8, 0x01},
    {open_saved_rules, 20, 0x01},
    {open_saved_game, 105772, 0x73},
    {open_saved_game, 105773, 0x61},
    {open_saved_game, 105774, 0x76},
    {open_saved_game, 105775, 0x65},
    {open_saved_game, 105776, 0x5c},
    {open_saved_game, 105777, 0x73},
    {open_saved_game, 105778, 0x6c},
    {open_saved_game, 105779, 0x6f},
    {open_saved_game, 105780, 0x74},
    {open_saved_game, 106028, 0x01},
    {open_saved_game, 106388, 0x03},
    {open_saved_rules, 4, 0x02},
    {open_saved_game, 105772, 0x73},
    {open_saved_game, 105773, 0x61},
    {open_saved_game, 105774, 0x76},
    {open_saved_game, 105775, 0x65},
    {open_saved_game, 105776, 0x5c},
    {open_saved_game, 105777, 0x73},
    {open_saved_game, 105778, 0x6c},
    {open_saved_game, 105779, 0x6f},
    {open_saved_game, 105780, 0x74},
    {open_saved_game, 106028, 0x01},
    {open_saved_game, 106388, 0x03},
    {open_saved_rules, 4, 0x02},
    {open_saved_game, 105772, 0x73},
    {open_saved_game, 105773, 0x61},
    {open_saved_game, 105774, 0x76},
    {open_saved_game, 105775, 0x65},
    {open_saved_game, 105776, 0x5c},
    {open_saved_game, 105777, 0x73},
    {open_saved_game, 105778, 0x6c},
    {open_saved_game, 105779, 0x6f},
    {open_saved_game, 105780, 0x74},
};
enum OpenSavedCalled : uint8_t { open_saved_calls_text_begin, open_saved_calls_text_bind, open_saved_calls_text_pop, open_saved_calls_read_name, open_saved_calls_compose, open_saved_calls_load_script, open_saved_calls_note, open_saved_calls_abandon, open_saved_calls_report, open_saved_calls_alloc, open_saved_calls_open_screen, open_saved_calls_choose, open_saved_calls_lookup, open_saved_calls_construct, open_saved_calls_section, open_saved_calls_kind, open_saved_calls_iron, open_saved_calls_key, open_saved_calls_number, open_saved_calls_text, open_saved_calls_exists, open_saved_calls_max_units, open_saved_calls_find, open_saved_calls_cast, open_saved_calls_close_battle, open_saved_calls_prepare, open_saved_calls_campaign, open_saved_calls_ready, open_saved_calls_files, open_saved_calls_book, open_saved_calls_select_book, open_saved_calls_drop_script, open_saved_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenSavedCall {
    OpenSavedCalled called{};
    uint8_t argument_count{};
    OpenSavedRef arguments[5]{};
    OpenSavedRef result{};
};
inline constexpr OpenSavedCall open_saved_calls[] = {
    {open_saved_calls_text_begin, 0, {}, {open_saved_lock, 0}},
    {open_saved_calls_text_bind, 1, {{open_saved_lock, 0}}, {-1, 0}},
    {open_saved_calls_read_name, 1, {{open_saved_source, 0}}, {open_saved_read_name, 0}},
    {open_saved_calls_compose, 2, {{open_saved_slot, 0}, {open_saved_read_name, 0}}, {open_saved_composed, 0}},
    {open_saved_calls_load_script, 1, {{open_saved_game, 105772}}, {-1, 0}},
    {open_saved_calls_abandon, 0, {}, {-1, 0}},
    {open_saved_calls_report, 1, {{-1, 0}}, {-1, 0}},
    {open_saved_calls_alloc, 1, {{-1, 153}}, {open_saved_menu_store, 0}},
    {open_saved_calls_open_screen, 3, {{open_saved_menu_store, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {open_saved_calls_choose, 1, {{open_saved_menu_store, 0}}, {-1, 0}},
    {open_saved_calls_alloc, 1, {{-1, 171}}, {open_saved_box_store, 0}},
    {open_saved_calls_lookup, 1, {{-3, 0}}, {open_saved_notice_text, 0}},
    {open_saved_calls_construct, 4, {{open_saved_box_store, 0}, {open_saved_notice_text, 0}, {-1, 1}, {-1, 0}}, {open_saved_box_store, 0}},
    {open_saved_calls_text_begin, 0, {}, {open_saved_lock, 0}},
    {open_saved_calls_text_pop, 1, {{open_saved_lock, 0}}, {-1, 0}},
    {open_saved_calls_text_begin, 0, {}, {open_saved_lock, 0}},
    {open_saved_calls_text_bind, 1, {{open_saved_lock, 0}}, {-1, 0}},
    {open_saved_calls_read_name, 1, {{open_saved_source, 0}}, {open_saved_read_name, 0}},
    {open_saved_calls_compose, 2, {{open_saved_slot, 0}, {open_saved_read_name, 0}}, {open_saved_composed, 0}},
    {open_saved_calls_load_script, 1, {{open_saved_game, 105772}}, {-1, 0}},
    {open_saved_calls_note, 0, {}, {-1, 0}},
    {open_saved_calls_abandon, 0, {}, {-1, 0}},
    {open_saved_calls_report, 1, {{-1, 0}}, {-1, 0}},
    {open_saved_calls_alloc, 1, {{-1, 153}}, {open_saved_menu_store, 0}},
    {open_saved_calls_open_screen, 3, {{open_saved_menu_store, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {open_saved_calls_choose, 1, {{open_saved_menu_store, 0}}, {-1, 0}},
    {open_saved_calls_alloc, 1, {{-1, 171}}, {open_saved_box_store, 0}},
    {open_saved_calls_lookup, 1, {{-3, 0}}, {open_saved_notice_text, 0}},
    {open_saved_calls_construct, 4, {{open_saved_box_store, 0}, {open_saved_notice_text, 0}, {-1, 1}, {-1, 0}}, {open_saved_box_store, 0}},
    {open_saved_calls_text_begin, 0, {}, {open_saved_lock, 0}},
    {open_saved_calls_text_pop, 1, {{open_saved_lock, 0}}, {-1, 0}},
    {open_saved_calls_text_begin, 0, {}, {open_saved_lock, 0}},
    {open_saved_calls_text_bind, 1, {{open_saved_lock, 0}}, {-1, 0}},
    {open_saved_calls_read_name, 1, {{open_saved_source, 0}}, {open_saved_read_name, 0}},
    {open_saved_calls_compose, 2, {{open_saved_slot, 0}, {open_saved_read_name, 0}}, {open_saved_composed, 0}},
    {open_saved_calls_load_script, 1, {{open_saved_game, 105772}}, {-1, 1}},
    {open_saved_calls_section, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {open_saved_calls_kind, 1, {{-1, 0}}, {-1, 2}},
    {open_saved_calls_kind, 1, {{-1, 0}}, {-1, 2}},
    {open_saved_calls_iron, 0, {}, {-1, 0}},
    {open_saved_calls_section, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {open_saved_calls_key, 2, {{-1, 1}, {-3, 0}}, {-1, 0}},
    {open_saved_calls_section, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {open_saved_calls_number, 3, {{-1, 1}, {-3, 0}, {-1, 0}}, {-1, 2}},
    {open_saved_calls_text, 3, {{-1, 1}, {-3, 0}, {-1, 0}}, {open_saved_mission, 0}},
    {open_saved_calls_exists, 2, {{-1, 0}, {open_saved_mission, 0}}, {-1, 1}},
    {open_saved_calls_kind, 1, {{-1, 0}}, {-1, 2}},
    {open_saved_calls_section, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {open_saved_calls_number, 3, {{-1, 1}, {-3, 0}, {-1, 0}}, {-1, 7}},
    {open_saved_calls_number, 3, {{-1, 1}, {-3, 0}, {-1, 1}}, {-1, 3}},
    {open_saved_calls_number, 3, {{-1, 1}, {-3, 0}, {-1, 1}}, {-1, 2}},
    {open_saved_calls_number, 3, {{-1, 1}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {open_saved_calls_number, 3, {{-1, 1}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {open_saved_calls_section, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {open_saved_calls_key, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {open_saved_calls_number, 3, {{-1, 1}, {-3, 0}, {-1, 0}}, {-1, 123}},
    {open_saved_calls_max_units, 2, {{open_saved_rules, 0}, {-1, 123}}, {-1, 0}},
    {open_saved_calls_find, 3, {{open_saved_rules, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {open_saved_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {open_saved_calls_find, 3, {{open_saved_rules, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {open_saved_calls_close_battle, 0, {}, {-1, 0}},
    {open_saved_calls_report, 1, {{-1, 1}}, {-1, 0}},
    {open_saved_calls_text_begin, 0, {}, {open_saved_lock, 0}},
    {open_saved_calls_text_pop, 1, {{open_saved_lock, 0}}, {-1, 0}},
    {open_saved_calls_text_begin, 0, {}, {open_saved_lock, 0}},
    {open_saved_calls_text_bind, 1, {{open_saved_lock, 0}}, {-1, 0}},
    {open_saved_calls_read_name, 1, {{open_saved_source, 0}}, {open_saved_read_name, 0}},
    {open_saved_calls_compose, 2, {{open_saved_slot, 0}, {open_saved_read_name, 0}}, {open_saved_composed, 0}},
    {open_saved_calls_load_script, 1, {{open_saved_game, 105772}}, {-1, 1}},
    {open_saved_calls_section, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {open_saved_calls_kind, 1, {{-1, 0}}, {-1, 2}},
    {open_saved_calls_kind, 1, {{-1, 0}}, {-1, 2}},
    {open_saved_calls_iron, 0, {}, {-1, 0}},
    {open_saved_calls_section, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {open_saved_calls_key, 2, {{-1, 1}, {-3, 0}}, {-1, 0}},
    {open_saved_calls_section, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {open_saved_calls_number, 3, {{-1, 1}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {open_saved_calls_text, 3, {{-1, 1}, {-3, 0}, {-1, 0}}, {open_saved_mission, 0}},
    {open_saved_calls_exists, 2, {{-1, 0}, {open_saved_mission, 0}}, {-1, 1}},
    {open_saved_calls_kind, 1, {{-1, 0}}, {-1, 2}},
    {open_saved_calls_section, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {open_saved_calls_number, 3, {{-1, 1}, {-3, 0}, {-1, 0}}, {-1, 5}},
    {open_saved_calls_number, 3, {{-1, 1}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {open_saved_calls_number, 3, {{-1, 1}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {open_saved_calls_number, 3, {{-1, 1}, {-3, 0}, {-1, 1}}, {-1, 2}},
    {open_saved_calls_number, 3, {{-1, 1}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {open_saved_calls_section, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {open_saved_calls_key, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {open_saved_calls_number, 3, {{-1, 1}, {-3, 0}, {-1, 0}}, {-1, 125}},
    {open_saved_calls_max_units, 2, {{open_saved_rules, 0}, {-1, 125}}, {-1, 0}},
    {open_saved_calls_find, 3, {{open_saved_rules, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {open_saved_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {open_saved_calls_find, 3, {{open_saved_rules, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {open_saved_calls_close_battle, 0, {}, {-1, 0}},
    {open_saved_calls_report, 1, {{-1, 1}}, {-1, 0}},
    {open_saved_calls_text_begin, 0, {}, {open_saved_lock, 0}},
    {open_saved_calls_text_pop, 1, {{open_saved_lock, 0}}, {-1, 0}},
    {open_saved_calls_text_begin, 0, {}, {open_saved_lock, 0}},
    {open_saved_calls_text_bind, 1, {{open_saved_lock, 0}}, {-1, 0}},
    {open_saved_calls_read_name, 1, {{open_saved_source, 0}}, {open_saved_read_name, 0}},
    {open_saved_calls_compose, 2, {{open_saved_slot, 0}, {open_saved_read_name, 0}}, {open_saved_composed, 0}},
    {open_saved_calls_load_script, 1, {{open_saved_game, 105772}}, {-1, 1}},
    {open_saved_calls_section, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {open_saved_calls_kind, 1, {{-1, 0}}, {-1, 1}},
    {open_saved_calls_text, 3, {{-1, 1}, {-3, 0}, {-1, 0}}, {open_saved_campaign, 0}},
    {open_saved_calls_prepare, 0, {}, {-1, 0}},
    {open_saved_calls_number, 3, {{-1, 1}, {-3, 0}, {-1, 0}}, {-1, 2}},
    {open_saved_calls_campaign, 2, {{-1, 0}, {open_saved_campaign, 0}}, {-1, 0}},
    {open_saved_calls_ready, 1, {{-1, 0}}, {-1, 1}},
    {open_saved_calls_files, 0, {}, {-1, 1}},
    {open_saved_calls_book, 0, {}, {open_saved_book, 0}},
    {open_saved_calls_kind, 1, {{-1, 0}}, {-1, 1}},
    {open_saved_calls_text, 3, {{-1, 1}, {-3, 0}, {-1, 0}}, {open_saved_mission, 0}},
    {open_saved_calls_exists, 2, {{-1, 0}, {open_saved_mission, 0}}, {-1, 1}},
    {open_saved_calls_kind, 1, {{-1, 0}}, {-1, 1}},
    {open_saved_calls_section, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {open_saved_calls_key, 2, {{-1, 1}, {-3, 0}}, {-1, 0}},
    {open_saved_calls_find, 3, {{-1, 1}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {open_saved_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {open_saved_calls_find, 3, {{-1, 1}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {open_saved_calls_close_battle, 0, {}, {-1, 0}},
    {open_saved_calls_report, 1, {{-1, 1}}, {-1, 0}},
    {open_saved_calls_text_begin, 0, {}, {open_saved_lock, 0}},
    {open_saved_calls_text_pop, 1, {{open_saved_lock, 0}}, {-1, 0}},
    {open_saved_calls_text_begin, 0, {}, {open_saved_lock, 0}},
    {open_saved_calls_text_bind, 1, {{open_saved_lock, 0}}, {-1, 0}},
    {open_saved_calls_read_name, 1, {{open_saved_source, 0}}, {open_saved_read_name, 0}},
    {open_saved_calls_compose, 2, {{open_saved_slot, 0}, {open_saved_read_name, 0}}, {open_saved_composed, 0}},
    {open_saved_calls_load_script, 1, {{open_saved_game, 105772}}, {-1, 1}},
    {open_saved_calls_section, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {open_saved_calls_kind, 1, {{-1, 0}}, {-1, 1}},
    {open_saved_calls_text, 3, {{-1, 1}, {-3, 0}, {-1, 0}}, {open_saved_campaign, 0}},
    {open_saved_calls_prepare, 0, {}, {-1, 0}},
    {open_saved_calls_number, 3, {{-1, 1}, {-3, 0}, {-1, 0}}, {-1, 2}},
    {open_saved_calls_campaign, 2, {{-1, 0}, {open_saved_campaign, 0}}, {-1, 0}},
    {open_saved_calls_ready, 1, {{-1, 0}}, {-1, 1}},
    {open_saved_calls_files, 0, {}, {-1, 1}},
    {open_saved_calls_book, 0, {}, {open_saved_book, 0}},
    {open_saved_calls_lookup, 1, {{open_saved_campaign, 0}}, {open_saved_notice_text, 0}},
    {open_saved_calls_select_book, 2, {{-3, 0}, {open_saved_notice_text, 0}}, {-1, 0}},
    {open_saved_calls_kind, 1, {{-1, 0}}, {-1, 1}},
    {open_saved_calls_text, 3, {{-1, 1}, {-3, 0}, {-1, 0}}, {open_saved_mission, 0}},
    {open_saved_calls_exists, 2, {{-1, 0}, {open_saved_mission, 0}}, {-1, 1}},
    {open_saved_calls_kind, 1, {{-1, 0}}, {-1, 1}},
    {open_saved_calls_section, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {open_saved_calls_key, 2, {{-1, 1}, {-3, 0}}, {-1, 0}},
    {open_saved_calls_find, 3, {{-1, 1}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {open_saved_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {open_saved_calls_find, 3, {{-1, 1}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {open_saved_calls_close_battle, 0, {}, {-1, 0}},
    {open_saved_calls_report, 1, {{-1, 1}}, {-1, 0}},
    {open_saved_calls_text_begin, 0, {}, {open_saved_lock, 0}},
    {open_saved_calls_text_pop, 1, {{open_saved_lock, 0}}, {-1, 0}},
    {open_saved_calls_text_begin, 0, {}, {open_saved_lock, 0}},
    {open_saved_calls_text_bind, 1, {{open_saved_lock, 0}}, {-1, 0}},
    {open_saved_calls_read_name, 1, {{open_saved_source, 0}}, {open_saved_read_name, 0}},
    {open_saved_calls_compose, 2, {{open_saved_slot, 0}, {open_saved_read_name, 0}}, {open_saved_composed, 0}},
    {open_saved_calls_load_script, 1, {{open_saved_game, 105772}}, {-1, 1}},
    {open_saved_calls_section, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {open_saved_calls_kind, 1, {{-1, 0}}, {-1, 2}},
    {open_saved_calls_kind, 1, {{-1, 0}}, {-1, 2}},
    {open_saved_calls_iron, 0, {}, {-1, 0}},
    {open_saved_calls_section, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {open_saved_calls_key, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {open_saved_calls_alloc, 1, {{-1, 171}}, {open_saved_box_store, 0}},
    {open_saved_calls_lookup, 1, {{-3, 0}}, {open_saved_notice_text, 0}},
    {open_saved_calls_construct, 4, {{open_saved_box_store, 0}, {open_saved_notice_text, 0}, {-1, 1}, {-1, 0}}, {open_saved_box_store, 0}},
    {open_saved_calls_drop_script, 1, {{-1, 1}}, {-1, 0}},
    {open_saved_calls_release, 1, {{-1, 1}}, {-1, 0}},
    {open_saved_calls_text_begin, 0, {}, {open_saved_lock, 0}},
    {open_saved_calls_text_pop, 1, {{open_saved_lock, 0}}, {-1, 0}},
};
// End of reference cases mnyqzvtyms.

// Reference cases, generated: set spghxshgss, 7 cases. Do not edit by hand.
enum ApplySoundBuffer : int8_t { apply_sound_menu, apply_sound_event, apply_sound_widget, apply_sound_slider, apply_sound_settings, apply_sound_caption, apply_sound_caption_table, apply_sound_menu_table, apply_sound_settings_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ApplySoundRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ApplySoundCase {
    const char* name{};
    ApplySoundRef menu_ref{};
    ApplySoundRef event_ref{};
    ApplySoundRef menu_methods{};
    ApplySoundRef menu_settings{};
    ApplySoundRef menu_volume{};
    ApplySoundRef menu_caption{};
    /// Bit pattern.
    uint32_t menu_scale{};
    /// Bit pattern.
    uint32_t menu_divisor{};
    ApplySoundRef event_widget{};
    int32_t slider_index{};
    ApplySoundRef settings_methods{};
    uint8_t settings_sound_on{};
    uint8_t settings_unit_sounds{};
    ApplySoundRef caption_methods{};
    /// Index into apply_sound_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into apply_sound_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ApplySoundCase apply_sound_cases[] = {
    {"volume exact", {apply_sound_menu, 0}, {apply_sound_event, 0}, {-1, 0}, {apply_sound_settings, 0}, {apply_sound_slider, 0}, {apply_sound_caption, 0}, 0x40000000u, 0x40800000u, {apply_sound_widget, 0}, 10, {-1, 0}, 0u, 0u, {apply_sound_caption_table, 0}, 0, 0, 0, 6},
    {"volume truncated", {apply_sound_menu, 0}, {apply_sound_event, 0}, {-1, 0}, {apply_sound_settings, 0}, {apply_sound_slider, 0}, {apply_sound_caption, 0}, 0x3f800000u, 0x40400000u, {apply_sound_widget, 0}, 10, {-1, 0}, 0u, 0u, {apply_sound_caption_table, 0}, 0, 0, 6, 6},
    {"sound on", {apply_sound_menu, 0}, {apply_sound_event, 0}, {apply_sound_menu_table, 0}, {apply_sound_settings, 0}, {-1, 0}, {-1, 0}, 0x00000000u, 0x00000000u, {apply_sound_widget, 0}, 0, {-1, 0}, 0u, 0u, {-1, 0}, 0, 1, 12, 3},
    {"sound off", {apply_sound_menu, 0}, {apply_sound_event, 0}, {apply_sound_menu_table, 0}, {apply_sound_settings, 0}, {-1, 0}, {-1, 0}, 0x00000000u, 0x00000000u, {apply_sound_widget, 0}, 0, {-1, 0}, 2u, 0u, {-1, 0}, 1, 1, 15, 3},
    {"units on", {apply_sound_menu, 0}, {apply_sound_event, 0}, {-1, 0}, {apply_sound_settings, 0}, {-1, 0}, {-1, 0}, 0x00000000u, 0x00000000u, {apply_sound_widget, 0}, 0, {-1, 0}, 0u, 0u, {-1, 0}, 2, 1, 18, 3},
    {"units off", {apply_sound_menu, 0}, {apply_sound_event, 0}, {-1, 0}, {apply_sound_settings, 0}, {-1, 0}, {-1, 0}, 0x00000000u, 0x00000000u, {apply_sound_widget, 0}, 0, {-1, 0}, 0u, 4u, {-1, 0}, 3, 1, 21, 3},
    {"defaults", {apply_sound_menu, 0}, {apply_sound_event, 0}, {apply_sound_menu_table, 0}, {apply_sound_settings, 0}, {-1, 0}, {-1, 0}, 0x00000000u, 0x00000000u, {apply_sound_widget, 0}, 0, {apply_sound_settings_table, 0}, 0u, 0u, {-1, 0}, 4, 0, 24, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ApplySoundChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ApplySoundChange apply_sound_changes[] = {
    {apply_sound_settings, 8, 0x01},
    {apply_sound_settings, 8, 0x00},
    {apply_sound_settings, 9, 0x01},
    {apply_sound_settings, 9, 0x00},
};
enum ApplySoundCalled : uint8_t { apply_sound_calls_named, apply_sound_calls_send_volume, apply_sound_calls_caption, apply_sound_calls_restore, apply_sound_calls_refresh };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ApplySoundCall {
    ApplySoundCalled called{};
    uint8_t argument_count{};
    ApplySoundRef arguments[2]{};
    ApplySoundRef result{};
};
inline constexpr ApplySoundCall apply_sound_calls[] = {
    {apply_sound_calls_named, 2, {{apply_sound_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_sound_calls_named, 2, {{apply_sound_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_sound_calls_named, 2, {{apply_sound_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_sound_calls_named, 2, {{apply_sound_widget, 0}, {-3, 0}}, {-1, 1}},
    {apply_sound_calls_send_volume, 2, {{apply_sound_settings, 0}, {-1, 5}}, {-1, 0}},
    {apply_sound_calls_caption, 2, {{apply_sound_caption, 0}, {-2, 0}}, {-1, 0}},
    {apply_sound_calls_named, 2, {{apply_sound_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_sound_calls_named, 2, {{apply_sound_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_sound_calls_named, 2, {{apply_sound_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_sound_calls_named, 2, {{apply_sound_widget, 0}, {-3, 0}}, {-1, 1}},
    {apply_sound_calls_send_volume, 2, {{apply_sound_settings, 0}, {-1, 3}}, {-1, 0}},
    {apply_sound_calls_caption, 2, {{apply_sound_caption, 0}, {-2, 0}}, {-1, 0}},
    {apply_sound_calls_named, 2, {{apply_sound_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_sound_calls_named, 2, {{apply_sound_widget, 0}, {-3, 0}}, {-1, 1}},
    {apply_sound_calls_refresh, 1, {{apply_sound_menu, 0}}, {-1, 0}},
    {apply_sound_calls_named, 2, {{apply_sound_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_sound_calls_named, 2, {{apply_sound_widget, 0}, {-3, 0}}, {-1, 1}},
    {apply_sound_calls_refresh, 1, {{apply_sound_menu, 0}}, {-1, 0}},
    {apply_sound_calls_named, 2, {{apply_sound_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_sound_calls_named, 2, {{apply_sound_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_sound_calls_named, 2, {{apply_sound_widget, 0}, {-3, 0}}, {-1, 1}},
    {apply_sound_calls_named, 2, {{apply_sound_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_sound_calls_named, 2, {{apply_sound_widget, 0}, {-3, 0}}, {-1, 0}},
    {apply_sound_calls_named, 2, {{apply_sound_widget, 0}, {-3, 0}}, {-1, 1}},
    {apply_sound_calls_named, 2, {{apply_sound_widget, 0}, {-3, 0}}, {-1, 1}},
    {apply_sound_calls_restore, 1, {{apply_sound_settings, 0}}, {-1, 0}},
    {apply_sound_calls_refresh, 1, {{apply_sound_menu, 0}}, {-1, 0}},
};
// End of reference cases spghxshgss.

// Reference cases, generated: set nkgknkngtz, 3 cases. Do not edit by hand.
enum SetStatusBuffer : int8_t { set_status_screen, set_status_percent_widget, set_status_caption_table, set_status_label, set_status_game, set_status_waiting };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetStatusRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SetStatusCase {
    const char* name{};
    SetStatusRef screen_ref{};
    SetStatusRef percent_widget_methods{};
    SetStatusRef match_slot{};
    /// Index into set_status_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SetStatusCase set_status_cases[] = {
    {"no widgets", {set_status_screen, 0}, {-1, 0}, {set_status_game, 0}, 0, 7},
    {"waiting player", {set_status_screen, 0}, {set_status_caption_table, 0}, {set_status_game, 0}, 7, 13},
    {"no waiter", {set_status_screen, 0}, {set_status_caption_table, 0}, {set_status_game, 0}, 20, 12},
};
enum SetStatusCalled : uint8_t { set_status_calls_find, set_status_calls_percent, set_status_calls_flag, set_status_calls_fill, set_status_calls_caption, set_status_calls_kind, set_status_calls_waiting_name, set_status_calls_lookup };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SetStatusCall {
    SetStatusCalled called{};
    uint8_t argument_count{};
    SetStatusRef arguments[3]{};
    SetStatusRef result{};
};
inline constexpr SetStatusCall set_status_calls[] = {
    {set_status_calls_find, 3, {{set_status_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {set_status_calls_percent, 0, {}, {-1, 40}},
    {set_status_calls_find, 3, {{set_status_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {set_status_calls_find, 3, {{set_status_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {set_status_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {set_status_calls_find, 3, {{set_status_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {set_status_calls_fill, 1, {{set_status_screen, 0}}, {-1, 0}},
    {set_status_calls_find, 3, {{set_status_screen, 0}, {-3, 0}, {-1, 0}}, {set_status_percent_widget, 0}},
    {set_status_calls_lookup, 1, {{-3, 0}}, {set_status_label, 0}},
    {set_status_calls_caption, 3, {{set_status_percent_widget, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {set_status_calls_percent, 0, {}, {-1, 40}},
    {set_status_calls_find, 3, {{set_status_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {set_status_calls_find, 3, {{set_status_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {set_status_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {set_status_calls_find, 3, {{set_status_screen, 0}, {-3, 0}, {-1, 0}}, {set_status_percent_widget, 0}},
    {set_status_calls_kind, 1, {{-1, 0}}, {-1, 3}},
    {set_status_calls_waiting_name, 0, {}, {set_status_waiting, 0}},
    {set_status_calls_lookup, 1, {{-3, 0}}, {set_status_label, 0}},
    {set_status_calls_caption, 3, {{set_status_percent_widget, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {set_status_calls_fill, 1, {{set_status_screen, 0}}, {-1, 0}},
    {set_status_calls_find, 3, {{set_status_screen, 0}, {-3, 0}, {-1, 0}}, {set_status_percent_widget, 0}},
    {set_status_calls_lookup, 1, {{-3, 0}}, {set_status_label, 0}},
    {set_status_calls_caption, 3, {{set_status_percent_widget, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {set_status_calls_percent, 0, {}, {-1, 40}},
    {set_status_calls_find, 3, {{set_status_screen, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {set_status_calls_find, 3, {{set_status_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {set_status_calls_flag, 1, {{-1, 0}}, {-1, 0}},
    {set_status_calls_find, 3, {{set_status_screen, 0}, {-3, 0}, {-1, 0}}, {set_status_percent_widget, 0}},
    {set_status_calls_kind, 1, {{-1, 0}}, {-1, 3}},
    {set_status_calls_waiting_name, 0, {}, {-1, 0}},
    {set_status_calls_caption, 3, {{set_status_percent_widget, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {set_status_calls_fill, 1, {{set_status_screen, 0}}, {-1, 0}},
};
// End of reference cases nkgknkngtz.

// Reference cases, generated: set zkkwmjrwxt, 2 cases. Do not edit by hand.
enum ConstructWatchGameBuffer : int8_t { construct_watch_game_box, construct_watch_game_label };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ConstructWatchGameRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ConstructWatchGameCase {
    const char* name{};
    ConstructWatchGameRef self{};
    int32_t mode{};
    uint8_t watch_open{};
    ConstructWatchGameRef result{};
    bool watch_open_written{};
    uint8_t watch_open_after{};
    /// Index into construct_watch_game_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into construct_watch_game_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ConstructWatchGameCase construct_watch_game_cases[] = {
    {"question", {construct_watch_game_box, 0}, 0, 0u, {construct_watch_game_box, 0}, true, 1u, 0, 3, 0, 3},
    {"mode", {construct_watch_game_box, 0}, 2, 0u, {construct_watch_game_box, 0}, true, 1u, 3, 3, 3, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ConstructWatchGameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ConstructWatchGameChange construct_watch_game_changes[] = {
    {construct_watch_game_box, 0, 0x10},
    {construct_watch_game_box, 1, 0x31},
    {construct_watch_game_box, 2, 0xe1},
    {construct_watch_game_box, 0, 0x10},
    {construct_watch_game_box, 1, 0x31},
    {construct_watch_game_box, 2, 0xe1},
};
enum ConstructWatchGameCalled : uint8_t { construct_watch_game_calls_prepare, construct_watch_game_calls_lookup, construct_watch_game_calls_fill };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ConstructWatchGameCall {
    ConstructWatchGameCalled called{};
    uint8_t argument_count{};
    ConstructWatchGameRef arguments[4]{};
    ConstructWatchGameRef result{};
};
inline constexpr ConstructWatchGameCall construct_watch_game_calls[] = {
    {construct_watch_game_calls_prepare, 4, {{construct_watch_game_box, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {construct_watch_game_calls_lookup, 1, {{-3, 0}}, {construct_watch_game_label, 0}},
    {construct_watch_game_calls_fill, 4, {{construct_watch_game_box, 0}, {construct_watch_game_label, 0}, {-1, 4}, {-3, 0}}, {-1, 0}},
    {construct_watch_game_calls_prepare, 4, {{construct_watch_game_box, 0}, {-1, 1}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {construct_watch_game_calls_lookup, 1, {{-3, 0}}, {construct_watch_game_label, 0}},
    {construct_watch_game_calls_fill, 4, {{construct_watch_game_box, 0}, {construct_watch_game_label, 0}, {-1, 1}, {-3, 0}}, {-1, 0}},
};
// End of reference cases zkkwmjrwxt.

// Reference cases, generated: set zrygmsmxwk, 1 case. Do not edit by hand.
enum CloseWatchGameBuffer : int8_t { close_watch_game_box };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CloseWatchGameRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CloseWatchGameCase {
    const char* name{};
    CloseWatchGameRef box_ref{};
    uint8_t watch_open{};
    bool watch_open_written{};
    uint8_t watch_open_after{};
    /// Index into close_watch_game_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_watch_game_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CloseWatchGameCase close_watch_game_cases[] = {
    {"close", {close_watch_game_box, 0}, 1u, true, 0u, 0, 3, 0, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CloseWatchGameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CloseWatchGameChange close_watch_game_changes[] = {
    {close_watch_game_box, 0, 0x10},
    {close_watch_game_box, 1, 0x31},
    {close_watch_game_box, 2, 0xe1},
};
enum CloseWatchGameCalled : uint8_t { close_watch_game_calls_close_box };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CloseWatchGameCall {
    CloseWatchGameCalled called{};
    uint8_t argument_count{};
    CloseWatchGameRef arguments[1]{};
    CloseWatchGameRef result{};
};
inline constexpr CloseWatchGameCall close_watch_game_calls[] = {
    {close_watch_game_calls_close_box, 1, {{close_watch_game_box, 0}}, {-1, 0}},
};
// End of reference cases zrygmsmxwk.
// clang-format on

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::frontend;

constexpr int k_hit_cap = 256;
constexpr int k_hit_text = 1024;
constexpr int k_control_cap = 16;
constexpr oa_ref32 k_event_ref = 1;
constexpr oa_ref32 k_old_page = 2;

/// The byte in front of the characters is the share count the line release reads.
struct SharePrefix {
    uint8_t share = 0;
    char text[8]{};
};

static_assert(offsetof(SharePrefix, text) == 1, "the share byte sits in front of the text");

struct Hit {
    const char* hook = nullptr;
    int64_t n[5]{};
    int argc = 0;
    char text[k_hit_text]{};
};

Hit g_hits[k_hit_cap];
Hit g_dummy;
int g_hit_count = 0;

const char* g_map_format = "%s";
char g_ok[8] = "O";
char g_cancel[8] = "C";
char g_yes[8] = "Y";
char g_no[8] = "N";
char g_unit_label[80]{};
const char* g_match = "";
const char* g_mission_text = "";
int g_class = 0;
int g_take = 0;
int g_kind = 0;
int g_percent = 0;
int g_exists = 0;
int g_has_key = 0;
int g_script = 0;
int g_files = 0;
const char* g_campaign_text = "";
bool g_load_map_on = false;
bool g_percent_on = false;
const char* g_map_label = nullptr;
int g_window = 0;
bool g_buttons = false;
bool g_null_yes = false;
bool g_return_rows = false;
bool g_load_text_on = false;
bool g_multi_on = false;
bool g_battle = false;
KingdomsProgress* g_bar = nullptr;
int g_bar_once = 0;

KingdomsWindow g_names[9]{};
KingdomsWindow g_perc[8]{};
KingdomsProgress g_progs[8]{};
KingdomsWindow g_button{};
KingdomsWindow g_load_text{};
KingdomsWindow g_percent_widget{};
KingdomsWindow g_load_map{};
KingdomsWindow g_multi{};
KingdomsWindow g_window_widget{};
KingdomsWindow g_battle_widget{};
KingdomsWindow g_click{};
KingdomsWindow* g_controls[k_control_cap]{};
messages::InterfaceSettings* g_interface = nullptr;
messages::MusicSettings* g_music = nullptr;
messages::SoundSettings* g_sound = nullptr;
SharePrefix* g_string_at[4]{};
uint8_t g_mark = 0;
bool g_row_percent = false;
KingdomsWindow* g_animated = nullptr;
KingdomsMoviePlayer* g_movie = nullptr;
int g_movie_length = 0;
int g_open_movie = 0;
const OpenSavedCase* g_saved = nullptr;
uint32_t g_saved_call = 0;
bool g_short_label = false;
screens::HelpPrefix* g_briefing = nullptr;
InformationPage* g_details = nullptr;
// Blocks the owner store gives for boxes, menus, dialogues and pages. The
// string blocks keep their own small references (1 to 3).
constexpr oa_ref32 k_first_block = 0x1000;
std::map<oa_ref32, std::unique_ptr<uint8_t[]>> g_blocks;
oa_ref32 g_next_block = k_first_block;
KingdomsMesgBox* g_watch_box = nullptr;
oa_ref32 g_calls_at_begin = 0;
bool g_saw_begin = false;
const char* g_waiting = nullptr;
TextLock g_lock{};
BookRef g_book{};
int g_source = 0;
int g_slot = 0;

void copy_hit(char* dest, int room, const char* text) {
    if (text == nullptr) {
        dest[0] = '\0';
        return;
    }
    std::snprintf(dest, static_cast<size_t>(room), "%s", text);
}

Hit& note(const char* hook) {
    if (g_hit_count >= k_hit_cap)
        return g_dummy;
    Hit& hit = g_hits[g_hit_count++];
    hit = Hit{};
    hit.hook = hook;
    return hit;
}

void clear_log() {
    g_hit_count = 0;
    g_map_format = "%s";

    g_dummy = Hit{};
    g_match = "";
    g_mission_text = "";
    g_class = 0;
    g_take = 0;
    g_kind = 0;
    g_percent = 0;
    g_exists = 0;
    g_has_key = 0;
    g_script = 0;
    g_files = 0;
    g_campaign_text = "";
    g_load_map_on = false;
    g_percent_on = false;
    g_map_label = nullptr;
    g_window = 0;
    g_buttons = false;
    g_null_yes = false;
    g_return_rows = false;
    g_load_text_on = false;
    g_multi_on = false;
    g_battle = false;
    g_bar = nullptr;
    g_bar_once = 0;
    g_interface = nullptr;
    g_music = nullptr;
    g_sound = nullptr;

    g_watch_box = nullptr;
    g_calls_at_begin = 0;
    g_saw_begin = false;
    g_waiting = nullptr;
    for (KingdomsWindow*& slot : g_controls)
        slot = nullptr;
    g_mark = 1;
    g_row_percent = false;
    g_animated = nullptr;
    g_movie = nullptr;
    g_movie_length = 0;
    g_open_movie = 0;
    g_saved = nullptr;
    g_saved_call = 0;
    g_short_label = false;
    for (auto& slot : g_string_at)
        slot = nullptr;
    copy_hit(g_ok, static_cast<int>(sizeof g_ok), "O");
    copy_hit(g_cancel, static_cast<int>(sizeof g_cancel), "C");
    copy_hit(g_yes, static_cast<int>(sizeof g_yes), "Y");
    copy_hit(g_no, static_cast<int>(sizeof g_no), "N");
    for (KingdomsWindow& widget : g_names)
        widget = KingdomsWindow{};
    for (KingdomsWindow& widget : g_perc)
        widget = KingdomsWindow{};
    for (KingdomsProgress& widget : g_progs)
        widget = KingdomsProgress{};
    g_button = KingdomsWindow{};
    g_load_text = KingdomsWindow{};
    g_percent_widget = KingdomsWindow{};
    g_load_map = KingdomsWindow{};
    g_multi = KingdomsWindow{};
    g_window_widget = KingdomsWindow{};
    g_battle_widget = KingdomsWindow{};
    g_click = KingdomsWindow{};
    g_book.name = "";
}

int count_hook(const char* hook) {
    int count = 0;
    for (int i = 0; i < g_hit_count; ++i)
        if (std::strcmp(g_hits[i].hook, hook) == 0)
            ++count;
    return count;
}

const Hit* nth_hook(const char* hook, int index) {
    for (int i = 0; i < g_hit_count; ++i) {
        if (std::strcmp(g_hits[i].hook, hook) != 0)
            continue;
        if (index == 0)
            return &g_hits[i];
        --index;
    }
    return nullptr;
}

bool same(const char* left, const char* right) {
    if (left == nullptr || right == nullptr)
        return left == right;
    return std::strcmp(left, right) == 0;
}

// The method word is the three stored bytes, lowest first. A missing middle byte stayed 0.
template <class Change>
oa_ref32 calls_word(const Change* changes, uint32_t first) {
    const Change& low = changes[first];
    const Change& mid = changes[first + 1];
    const Change& high = changes[first + 2];
    OA_CHECK(low.offset == 0);
    OA_CHECK(mid.offset == 1);
    OA_CHECK(high.offset == 2);
    return static_cast<oa_ref32>(low.value) | (static_cast<oa_ref32>(mid.value) << 8) |
           (static_cast<oa_ref32>(high.value) << 16);
}

oa_ref32 menu_calls(const OpenSavedCase& item) {
    oa_ref32 word = 0;
    bool low = false;
    bool high = false;
    for (uint32_t i = 0; i < item.change_count; ++i) {
        const OpenSavedChange& change = open_saved_changes[item.first_change + i];
        if (change.buffer != open_saved_menu_store)
            continue;
        if (change.offset == 0) {
            word |= change.value;
            low = true;
        } else if (change.offset == 1) {
            word |= static_cast<oa_ref32>(change.value) << 8;
        } else if (change.offset == 2) {
            word |= static_cast<oa_ref32>(change.value) << 16;
            high = true;
        }
    }
    OA_CHECK(low);
    OA_CHECK(high);
    return word;
}

template <typename Call, typename Kind>
int recorded(const Call* calls, uint32_t first, uint32_t count, Kind kind) {
    int found = 0;
    for (uint32_t i = 0; i < count; ++i)
        if (calls[first + i].called == kind)
            ++found;
    return found;
}

template <typename Call>
void expect_plains(const char* hook, int nth, const Call& call, int first_arg) {
    const Hit* hit = nth_hook(hook, nth);
    OA_CHECK(hit != nullptr);
    if (hit == nullptr)
        return;
    int slot = 0;
    for (int i = first_arg; i < call.argument_count; ++i) {
        if (call.arguments[i].buffer != -1)
            continue;
        OA_CHECK(slot < hit->argc);
        if (slot < hit->argc)
            OA_CHECK(hit->n[slot] == call.arguments[i].offset);
        ++slot;
    }
}

int row_index(const char* name) {
    const char* digit = name;
    while (*digit != '\0' && (*digit < '0' || *digit > '9'))
        ++digit;
    if (*digit == '\0')
        return -1;
    int value = 0;
    while (*digit >= '0' && *digit <= '9') {
        value = value * 10 + (*digit - '0');
        ++digit;
    }
    return value;
}

KingdomsWindow& h_control(void*, oa_ref32 ref) {
    if (ref < static_cast<oa_ref32>(k_control_cap) && g_controls[ref] != nullptr)
        return *g_controls[ref];
    return g_click;
}

messages::InterfaceSettings& h_interface_of(void*, oa_ref32) {
    return *g_interface;
}

messages::MusicSettings& h_music_of(void*, oa_ref32) {
    return *g_music;
}

messages::SoundSettings& h_sound_of(void*, oa_ref32) {
    return *g_sound;
}

oa_ref32 h_allocate(void*, uint32_t bytes) {
    Hit& hit = note("alloc");
    hit.n[0] = bytes;
    hit.argc = 1;
    const oa_ref32 block = g_next_block++;
    g_blocks[block] = std::make_unique<uint8_t[]>(bytes);
    return block;
}

void release_block(oa_ref32 block) {
    OA_CHECK(g_blocks.erase(block) == 1);
}

void release_block_at(const void* bytes) {
    for (auto at = g_blocks.begin(); at != g_blocks.end(); ++at) {
        if (at->second.get() == bytes) {
            g_blocks.erase(at);
            return;
        }
    }
    OA_CHECK(bytes == nullptr);
}

template <class Record>
Record* block_as(oa_ref32 block) {
    const auto at = g_blocks.find(block);
    OA_CHECK(at != g_blocks.end());
    return at == g_blocks.end() ? nullptr : reinterpret_cast<Record*>(at->second.get());
}

uint8_t* h_string_bytes(void*, oa_ref32 block) {
    if (block >= k_first_block)
        return block_as<uint8_t>(block);
    OA_CHECK(block > 0 && block < 4 && g_string_at[block] != nullptr);
    return &g_string_at[block]->share;
}

void h_string_release(void*, oa_ref32 block) {
    if (block >= k_first_block) {
        release_block(block);
        return;
    }
    OA_CHECK(block > 0 && block < 4 && g_string_at[block] != nullptr);
    delete g_string_at[block];
    g_string_at[block] = nullptr;
}

void release_pages() {
    release_block_at(g_briefing);
    release_block_at(g_details);
    g_briefing = nullptr;
    g_details = nullptr;
}

void h_prepare(void*, KingdomsMesgBox*, int32_t a, int32_t b, int32_t c) {
    Hit& hit = note("prepare");
    hit.n[0] = a;
    hit.n[1] = b;
    hit.n[2] = c;
    hit.argc = 3;
}

void h_fill(
    void*, KingdomsMesgBox* box, const char* text, int32_t kind, void (*on_result)(int32_t)
) {
    OA_CHECK(box != nullptr);
    if (box != nullptr) {
        OA_CHECK(box->answer == 0);
        box->answer = on_result != nullptr ? 1u : 0u;
    }
    Hit& hit = note("fill");
    hit.n[0] = kind;
    hit.n[1] = on_result != nullptr ? 1 : 0;
    hit.argc = 2;
    copy_hit(hit.text, k_hit_text, text);
}

void h_tear(void*, void*) {
    note("tear");
}

Dialogue*
h_open_dialogue(void*, Dialogue* storage, const char* file, int32_t a, int32_t b, int32_t c) {
    Hit& hit = note("open dialogue");
    hit.n[0] = a;
    hit.n[1] = b;
    hit.n[2] = c;
    hit.argc = 3;
    copy_hit(hit.text, k_hit_text, file);
    return storage;
}

void h_open_screen(void*, void*, const char* file, int32_t flag) {
    Hit& hit = note("open screen");
    hit.n[0] = flag;
    hit.argc = 1;
    copy_hit(hit.text, k_hit_text, file);
}

void h_destroy(void*, void*) {
    note("destroy");
}

void h_discard_dialogue(void*, Dialogue* dialogue, int32_t) {
    note("discard dialogue");
    release_block_at(dialogue);
}

void h_discard_window(void*, KingdomsWindow*, int32_t) {
    note("discard window");
}

uint8_t h_take(void*, KingdomsMesgBox*, const messages::ControlClick*) {
    note("take");
    return static_cast<uint8_t>(g_take);
}

KingdomsWindow* h_find(void*, void*, const char* name, const char*) {
    Hit& hit = note("find");
    copy_hit(hit.text, k_hit_text, name);
    if (name == nullptr)
        return nullptr;
    if (same(name, "MainProgress")) {
        if (g_bar != nullptr && g_bar_once == 0) {
            g_bar_once = 1;
            return &g_bar->window;
        }
        return nullptr;
    }
    if (same(name, "AnimatedControl"))
        return g_animated;
    if (g_row_percent && same(name, "PlayerPercent0"))
        return &g_perc[0];
    if (g_return_rows && std::strncmp(name, "Player", 6) == 0) {
        const int row = row_index(name);
        if (row < 0 || row > 8)
            return nullptr;
        if (std::strncmp(name, "PlayerName", 10) == 0)
            return &g_names[row];
        if (row >= 8)
            return nullptr;
        if (std::strncmp(name, "PlayerPercent", 13) == 0)
            return &g_perc[row];
        if (std::strncmp(name, "PlayerProgress", 14) == 0)
            return &g_progs[row].window;
    }
    if (g_load_text_on && same(name, "LoadText"))
        return &g_load_text;
    if (g_percent_on && same(name, "Percent"))
        return &g_percent_widget;
    if (g_load_map_on && same(name, "LoadMap"))
        return &g_load_map;
    if (g_multi_on && same(name, "Multiplayer"))
        return &g_multi;
    if (g_buttons) {
        if (same(name, "Yes"))
            return g_null_yes ? nullptr : &g_button;
        if (same(name, "Ok") || same(name, "Cancel") || same(name, "No"))
            return &g_button;
    }
    return nullptr;
}

uint8_t h_named(void*, KingdomsWindow*, const char* name) {
    Hit& hit = note("named");
    copy_hit(hit.text, k_hit_text, name);
    return same(name, g_match) ? 1 : 0;
}

uint8_t h_class(void*, KingdomsWindow*, const char*) {
    note("class");
    return static_cast<uint8_t>(g_class);
}

KingdomsWindow* h_window(void*, const char* name, const char*) {
    Hit& hit = note("window");
    copy_hit(hit.text, k_hit_text, name);
    if (same(name, "OKCancel") && g_window == 1)
        return &g_window_widget;
    if (same(name, "YesNo") && g_window == 2)
        return &g_window_widget;
    if (same(name, "BattleMenu") && g_battle)
        return &g_battle_widget;
    return nullptr;
}

const char* h_lookup(void*, const char* key) {
    Hit& hit = note("lookup");
    copy_hit(hit.text, k_hit_text, key);
    if (same(key, "NOT_A_COMPATIBLE_VERSION"))
        return "%s:%i:%s:%i";
    if (same(key, "YOU_DO_NOT_HAVE_THIS_MAP"))
        return g_map_format;
    if (same(key, "INGRIDS_FANTASY_STRING"))
        return "Ingrid";
    if (same(key, "MESG_BOX_OK"))
        return g_ok;
    if (same(key, "MESG_BOX_CANCEL"))
        return g_cancel;
    if (same(key, "MESG_BOX_YES"))
        return g_yes;
    if (same(key, "MESG_BOX_NO"))
        return g_no;
    if (same(key, "IN-GAME_CHAT_OFF"))
        return "OFF";
    if (same(key, "SAVED_GAME_CURRUPT"))
        return "corrupt";
    if (same(key, "LOAD_TEXTURES"))
        return "Textures";
    if (same(key, "DOWNLOAD_MAP"))
        return "Download";
    if (g_short_label && (same(key, "LOAD_UNITLIST") || same(key, "UNIT_LIST_WAIT")))
        return "Label";
    if (same(key, "LOAD_UNITLIST"))
        return g_unit_label;
    if (same(key, "DO_YOU_WANT_TO_WATCH_GAME"))
        return "Watch the game";
    if (same(key, "WATCH_MODE"))
        return "Watch mode";
    if (same(key, "NEED_EXPANSION_TO_PLAY"))
        return "expansion";
    if (same(key, "MAPLABEL"))
        return g_map_label != nullptr ? g_map_label : "";
    return key == nullptr ? "" : key;
}

void h_caption(void*, KingdomsWindow*, const char* text, int32_t flag) {
    Hit& hit = note("caption");
    hit.n[0] = flag;
    hit.argc = 1;
    copy_hit(hit.text, k_hit_text, text);
}

void h_progress(void*, KingdomsWindow*, int32_t value) {
    Hit& hit = note("progress");
    hit.n[0] = value;
    hit.argc = 1;
}

void h_place(void*, KingdomsWindow*, int32_t left, int32_t top, int32_t wide, int32_t high) {
    Hit& hit = note("place");
    hit.n[0] = left;
    hit.n[1] = top;
    hit.n[2] = wide;
    hit.n[3] = high;
    hit.argc = 4;
}

TextLock* h_text(void*) {
    note("begin");
    // The base box has taken over by the first text lock.
    if (g_watch_box != nullptr && !g_saw_begin) {
        g_calls_at_begin = g_watch_box->window.calls;
        g_saw_begin = true;
    }
    return &g_lock;
}

TextLock* h_bind(void*, TextLock* lock) {
    note("bind");
    return lock;
}

void h_pop(void*, TextLock*) {
    note("pop");
}

void h_clear(void*, TextLock*) {
    note("clear");
}

void h_set_draw(void*, TextLock*) {
    note("set");
}

void h_seal(void*, TextLock*) {
    note("seal");
}

void h_hide(void*) {
    note("hide");
}

void h_show(void*) {
    note("show");
}

void h_release_owned(void*, oa_ref32) {
    note("release");
}

void h_release_query(void*, oa_ref32) {
    note("query");
}

void h_buttons(void*, LoadScreen*) {
    note("buttons");
}

void h_reset_movie(void*, KingdomsMoviePlayer* movie) {
    g_movie = movie;
    note("reset movie");
}

int32_t
h_open_movie(void*, KingdomsMoviePlayer* movie, const char* path, int32_t left, int32_t top) {
    OA_CHECK(movie == g_movie);
    OA_CHECK(same(path, "Movies\\Gui\\Loadscreen.bik"));
    OA_CHECK(left == g_animated->left && top == g_animated->top);
    note("open movie");
    return g_open_movie;
}

int32_t h_movie_length(void*, KingdomsMoviePlayer* movie) {
    OA_CHECK(movie == g_movie);
    note("length");
    return g_movie_length;
}

void h_close_movie(void*, KingdomsMoviePlayer*) {
    note("close movie");
}

void h_step_screen(void*, LoadScreen*) {
    note("step screen");
}

void h_step_movie(void*, KingdomsMoviePlayer*) {
    note("step movie");
}

void h_show_frame(void*, KingdomsMoviePlayer*, int32_t frame) {
    Hit& hit = note("show frame");
    hit.n[0] = frame;
    hit.argc = 1;
}

int32_t h_load_percent(void*) {
    note("percent");
    return g_percent;
}

void h_finish(void*, int32_t value) {
    Hit& hit = note("finish");
    hit.n[0] = value;
    hit.argc = 1;
}

const char* h_map_key(void*) {
    return g_map_label != nullptr ? "MAPLABEL" : "MAP";
}

int32_t h_mission_kind(void*, uint32_t mission) {
    Hit& hit = note("kind");
    hit.n[0] = mission;
    hit.argc = 1;
    return g_kind;
}

const char* h_waiting(void*) {
    return g_waiting;
}

void h_send_reject(void*, uint32_t selected, int32_t code) {
    Hit& hit = note("send");
    hit.n[0] = selected;
    hit.n[1] = code;
    hit.argc = 2;
}

void h_send_speed(void*, messages::InterfaceSettings*, int32_t index, int32_t flag) {
    Hit& hit = note("send speed");
    hit.n[0] = index;
    hit.n[1] = flag;
    hit.argc = 2;
}

void h_music_enabled(void*, messages::MusicSettings*, int32_t enabled) {
    Hit& hit = note("music enabled");
    hit.n[0] = enabled;
    hit.argc = 1;
}

void h_music_volume(void*, messages::MusicSettings*, int32_t scaled) {
    Hit& hit = note("music volume");
    hit.n[0] = scaled;
    hit.argc = 1;
}

void h_sound_volume(void*, messages::SoundSettings*, int32_t scaled) {
    Hit& hit = note("sound volume");
    hit.n[0] = scaled;
    hit.argc = 1;
}

oa_ref32 h_briefing(void*, screens::HelpPrefix* page, GameInformation*) {
    note("briefing");
    release_block_at(g_briefing);
    g_briefing = page;
    g_controls[8] = &page->window;
    return 8;
}

oa_ref32 h_settings_page(void*, InformationPage* page, GameInformation*) {
    note("settings");
    release_block_at(g_details);
    g_details = page;
    g_controls[8] = &page->panel.window;
    return 8;
}

oa_ref32 h_keys(void*, InformationPage* page, GameInformation*) {
    note("keys");
    release_block_at(g_details);
    g_details = page;
    g_controls[8] = &page->panel.window;
    return 8;
}

const char* h_read_saved(void*, void*) {
    return "read";
}

const char* h_compose(void*, void*, const char*) {
    return "slot";
}

uint32_t h_load_script(void*, const char*) {
    note("load script");
    return static_cast<uint32_t>(g_script);
}

void h_release_script(void*, uint32_t) {
    note("release script");
}

int32_t h_open_section(void*, uint32_t, const char*) {
    note("section");
    return 1;
}

int32_t h_read_number(void*, uint32_t, const char*, int32_t fallback) {
    if (g_saved) {
        while (g_saved_call < g_saved->call_count) {
            const auto& call = open_saved_calls[g_saved->first_call + g_saved_call++];
            if (call.called == open_saved_calls_number) {
                OA_CHECK(call.arguments[2].offset == fallback);
                return static_cast<int32_t>(call.result.offset);
            }
        }
        OA_CHECK(false);
    }
    return fallback;
}

const char* h_read_text(void*, uint32_t, const char* key, int32_t) {
    if (same(key, "Mission"))
        return g_mission_text;
    if (same(key, "Campaign"))
        return g_campaign_text;
    return "";
}

int32_t h_has_key(void*, uint32_t, const char* key) {
    if (g_saved)
        return same(key, "maxunits");
    note("has key");
    return g_has_key;
}

void h_set_campaign(void*, uint32_t, const char*) {
    note("campaign");
}

int32_t h_mission_ready(void*, uint32_t) {
    return 1;
}

int32_t h_mission_exists(void*, uint32_t, const char* name) {
    Hit& hit = note("exists");
    copy_hit(hit.text, k_hit_text, name);
    return g_exists;
}

uint8_t h_count_files(void*) {
    return static_cast<uint8_t>(g_files);
}

uint8_t h_iron(void*) {
    return 0;
}

void h_prepare_campaign(void*) {
    note("prepare campaign");
}

BookRef* h_book(void*) {
    return &g_book;
}

void h_select_book(void*, const char* profile, const char*) {
    Hit& hit = note("select book");
    copy_hit(hit.text, k_hit_text, profile);
}

void h_max_units(void*, int32_t value) {
    note("max units").n[0] = value;
}

void h_close_battle(void*) {
    note("close battle");
}

void h_choose(void*, FrontMenu*) {
    note("choose");
}

void h_abandon(void*) {
    note("abandon");
}

void h_report(void*, int32_t value) {
    Hit& hit = note("report");
    hit.n[0] = value;
    hit.argc = 1;
}

void h_note(void*) {
    note("note");
}

void h_watch_answer(int32_t code) {
    Hit& hit = note("watch answer");
    hit.n[0] = code;
    hit.argc = 1;
}

void h_answer(int32_t code) {
    Hit& hit = note("answer");
    hit.n[0] = code;
    hit.argc = 1;
}

void h_invoke_answer(void*, oa_ref32, int32_t code) {
    Hit& hit = note("answer");
    hit.n[0] = code;
    hit.argc = 1;
}

void h_restore_interface(void*, messages::InterfaceSettings*) {
    note("restore interface");
}

void h_refresh_interface(void*, InterfaceMenu*) {
    note("refresh interface");
}

void h_restore_music(void*, messages::MusicSettings*) {
    note("restore music");
}

void h_refresh_music(void*, MusicMenu*) {
    note("refresh music");
}

void h_restore_sound(void*, messages::SoundSettings*) {
    note("restore sound");
}

void h_refresh_sound(void*, SoundMenu*) {
    note("refresh sound");
}

DialogHooks hooks() {
    DialogHooks bound;
    bound.control = h_control;
    bound.interface_of = h_interface_of;
    bound.music_of = h_music_of;
    bound.sound_of = h_sound_of;
    bound.strings.bytes = h_string_bytes;
    bound.strings.release = h_string_release;
    bound.strings.allocate = h_allocate;
    bound.message_calls = calls_word(construct_message_box_changes, 0);
    bound.watch_calls = calls_word(construct_watch_game_changes, 0);
    bound.info_calls = calls_word(close_game_information_changes, 0);
    bound.multiplayer_calls = calls_word(close_multiplayer_changes, 0);
    bound.reject_calls = calls_word(close_reject_changes, 0);
    bound.load_calls = calls_word(build_load_changes, 0);
    bound.front_calls = menu_calls(open_saved_cases[0]);
    bound.load_mark = [](void*, oa_ref32 ref) {
        OA_CHECK(ref == 31);
        return g_mark;
    };
    bound.prepare_box = h_prepare;
    bound.fill_box = h_fill;
    bound.tear_down = h_tear;
    bound.open_dialogue = h_open_dialogue;
    bound.open_screen = h_open_screen;
    bound.destroy_node = h_destroy;
    bound.discard_dialogue = h_discard_dialogue;
    bound.discard_window = h_discard_window;
    bound.forward_key = h_take;
    bound.find_widget = h_find;
    bound.widget_named = h_named;
    bound.widget_class = h_class;
    bound.find_window = h_window;
    bound.lookup = h_lookup;
    bound.set_caption = h_caption;
    bound.set_progress = h_progress;
    bound.place_bar = h_place;
    bound.text_object = h_text;
    bound.bind_text = h_bind;
    bound.pop_text = h_pop;
    bound.clear_draw = h_clear;
    bound.set_draw = h_set_draw;
    bound.seal_text = h_seal;
    bound.hide_cursor = h_hide;
    bound.show_cursor = h_show;
    bound.release_owned = h_release_owned;
    bound.release_query = h_release_query;
    bound.release_buttons = h_buttons;
    bound.reset_movie = h_reset_movie;
    bound.open_movie = h_open_movie;
    bound.movie_length = h_movie_length;
    bound.close_movie = h_close_movie;
    bound.step_screen = h_step_screen;
    bound.step_movie = h_step_movie;
    bound.show_frame = h_show_frame;
    bound.load_percent = h_load_percent;
    bound.finish_load_setup = h_finish;
    bound.map_key = h_map_key;
    bound.mission_kind = h_mission_kind;
    bound.waiting_name = h_waiting;
    bound.send_reject = h_send_reject;
    bound.send_speed = h_send_speed;

    bound.send_music_enabled = h_music_enabled;
    bound.send_music_volume = h_music_volume;
    bound.send_sound_volume = h_sound_volume;
    bound.restore_interface = h_restore_interface;
    bound.refresh_interface = h_refresh_interface;
    bound.restore_music = h_restore_music;
    bound.refresh_music = h_refresh_music;
    bound.restore_sound = h_restore_sound;
    bound.refresh_sound = h_refresh_sound;
    bound.open_briefing = h_briefing;
    bound.open_settings = h_settings_page;
    bound.open_keys = h_keys;
    bound.invoke_answer = h_invoke_answer;
    bound.read_saved_name = h_read_saved;
    bound.compose_saved_name = h_compose;
    bound.load_script = h_load_script;
    bound.release_script = h_release_script;
    bound.open_section = h_open_section;
    bound.read_number = h_read_number;
    bound.read_text = h_read_text;
    bound.has_key = h_has_key;
    bound.set_campaign = h_set_campaign;
    bound.mission_ready = h_mission_ready;
    bound.mission_exists = h_mission_exists;
    bound.count_campaign_files = h_count_files;
    bound.has_iron_plague = h_iron;
    bound.prepare_campaign = h_prepare_campaign;
    bound.current_book = h_book;
    bound.select_book = h_select_book;
    bound.apply_max_units = h_max_units;
    bound.close_battle_window = h_close_battle;
    bound.choose_skirmish = h_choose;
    bound.abandon_load = h_abandon;
    bound.report_load = h_report;
    bound.note_skirmish = h_note;
    bound.watch_answer = h_watch_answer;
    return bound;
}

std::unique_ptr<KingdomsGame> fresh_game() {
    return std::make_unique<KingdomsGame>();
}

void init_unit_label() {
    for (int i = 0; i < 70; ++i)
        g_unit_label[i] = 'U';
    g_unit_label[70] = '\0';
}

void check_empty() {
    OA_CHECK(dialogs::not_implemented_routines().empty());
}

void check_dialogue() {
    const char* files[] = {"BOD.gui", "PlayerDialogue.gui", "PlayerCampaignDialogue.gui"};
    for (const OpenDialogueCase& item : open_dialogue_cases) {
        clear_log();
        const int opens = recorded(
            open_dialogue_calls, item.first_call, item.call_count, open_dialogue_calls_open
        );
        uint8_t flag = opens == 0 ? 0 : 1;
        ui_open_player_or_campaign_dialogue(flag, hooks());
        OA_CHECK(count_hook("open dialogue") == opens);
        OA_CHECK(
            count_hook("alloc") ==
            recorded(
                open_dialogue_calls, item.first_call, item.call_count, open_dialogue_calls_alloc
            )
        );
        for (int i = 0; i < count_hook("alloc"); ++i) {
            const Hit* alloc = nth_hook("alloc", i);
            OA_CHECK(alloc != nullptr && alloc->n[0] == 161);
        }
        OA_CHECK(
            count_hook("destroy") == recorded(
                                         open_dialogue_calls,
                                         item.first_call,
                                         item.call_count,
                                         open_dialogue_calls_destroy_node
                                     )
        );
        int seen = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const OpenDialogueCall& call = open_dialogue_calls[item.first_call + i];
            if (call.called != open_dialogue_calls_open)
                continue;
            const Hit* hit = nth_hook("open dialogue", seen);
            OA_CHECK(hit != nullptr);
            if (hit != nullptr && seen < 3)
                OA_CHECK(same(hit->text, files[seen]));
            expect_plains("open dialogue", seen, call, 0);
            ++seen;
        }
        if (opens == 0)
            OA_CHECK(item.dialogue_open_after == 0);
        OA_CHECK(count_hook("discard dialogue") == opens);
    }
}

void check_construct() {
    for (const ConstructMessageBoxCase& item : construct_message_box_cases) {
        clear_log();
        KingdomsMesgBox box{};
        box.plain = 7;
        box.owned = 9;
        void (*callback)(int32_t) = item.callback == 0 ? nullptr : h_answer;
        KingdomsMesgBox* made = ui_construct_message_box(box, "line", item.kind, callback, hooks());
        OA_CHECK(made == &box);
        OA_CHECK(box.plain == 0);
        OA_CHECK(box.owned == 0);
        OA_CHECK(box.window.calls == calls_word(construct_message_box_changes, item.first_change));
        OA_CHECK(box.answer == (callback != nullptr ? 1u : 0u));
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const ConstructMessageBoxCall& call = construct_message_box_calls[item.first_call + i];
            if (call.called == construct_message_box_calls_prepare)
                expect_plains("prepare", 0, call, 1);
        }
        const Hit* fill = nth_hook("fill", 0);
        OA_CHECK(fill != nullptr);
        if (fill != nullptr) {
            OA_CHECK(fill->n[0] == item.kind);
            OA_CHECK(fill->n[1] == (callback != nullptr ? 1 : 0));
        }
    }
}

void check_close_message() {
    for (const CloseMessageBoxCase& item : close_message_box_cases) {
        clear_log();
        auto game = fresh_game();
        KingdomsMesgBox box{};
        box.keep_draw = item.box_keep_draw;
        if (item.box_owned.buffer != -1)
            box.owned = 1;
        game->match_phase = item.match_phase;
        ui_close_message_box(box, *game, hooks());
        OA_CHECK(box.window.calls == calls_word(close_message_box_changes, item.first_change));
        OA_CHECK(
            count_hook("clear") == recorded(
                                       close_message_box_calls,
                                       item.first_call,
                                       item.call_count,
                                       close_message_box_calls_clear_draw
                                   )
        );
        OA_CHECK(
            count_hook("set") == recorded(
                                     close_message_box_calls,
                                     item.first_call,
                                     item.call_count,
                                     close_message_box_calls_set_draw
                                 )
        );
        OA_CHECK(
            count_hook("hide") == recorded(
                                      close_message_box_calls,
                                      item.first_call,
                                      item.call_count,
                                      close_message_box_calls_hide
                                  )
        );
        OA_CHECK(
            count_hook("pop") == recorded(
                                     close_message_box_calls,
                                     item.first_call,
                                     item.call_count,
                                     close_message_box_calls_pop
                                 )
        );
        OA_CHECK(
            count_hook("tear") == recorded(
                                      close_message_box_calls,
                                      item.first_call,
                                      item.call_count,
                                      close_message_box_calls_tear_down
                                  )
        );
        OA_CHECK(
            count_hook("begin") == recorded(
                                       close_message_box_calls,
                                       item.first_call,
                                       item.call_count,
                                       close_message_box_calls_begin
                                   )
        );
        OA_CHECK(
            count_hook("release") == recorded(
                                         close_message_box_calls,
                                         item.first_call,
                                         item.call_count,
                                         close_message_box_calls_release
                                     )
        );
    }
    clear_log();
    auto game = fresh_game();
    game->match_phase = close_message_box_cases[0].match_phase;
    g_window = 1;
    KingdomsMesgBox box{};
    ui_close_message_box(box, *game, hooks());
    OA_CHECK(count_hook("hide") == 0);
    OA_CHECK(count_hook("window") == 2);
}

void check_message_result() {
    for (const MessageBoxResultCase& item : message_box_result_cases) {
        clear_log();
        g_buttons = true;
        g_null_yes = same(item.name, "yes missing");
        if (same(item.name, "wide cancel"))
            g_cancel[0] = 'c';
        if (same(item.name, "negative ok"))
            g_ok[0] = 'o';
        if (same(item.name, "first lower"))
            g_yes[0] = 'A';
        if (same(item.name, "last lower"))
            g_yes[0] = 'Z';
        if (same(item.name, "label stays lower"))
            copy_hit(g_yes, static_cast<int>(sizeof g_yes), "y");
        if (same(item.name, "no overwrites yes")) {
            copy_hit(g_ok, static_cast<int>(sizeof g_ok), "Y");
            copy_hit(g_cancel, static_cast<int>(sizeof g_cancel), "Y");
            copy_hit(g_yes, static_cast<int>(sizeof g_yes), "Y");
            copy_hit(g_no, static_cast<int>(sizeof g_no), "Y");
        }
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const MessageBoxResultCall& call = message_box_result_calls[item.first_call + i];
            if (call.called == message_box_result_calls_take_key && call.result.buffer == -1)
                g_take = static_cast<int>(call.result.offset);
        }
        KingdomsMesgBox box{};
        if (item.box_callback != 0)
            box.answer = 1;
        messages::ControlClick event{};
        event.source = item.event_code;
        const int32_t got = ui_message_box_result(box, event, hooks());
        OA_CHECK(static_cast<uint32_t>(got) == (item.result & 0xffu));
        uint8_t expect_close = item.box_close;
        if (item.change_count > 0)
            expect_close = message_box_result_changes[item.first_change].value;
        OA_CHECK(box.window.close == expect_close);
        int answers = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const MessageBoxResultCall& call = message_box_result_calls[item.first_call + i];
            if (call.called != message_box_result_calls_answer)
                continue;
            expect_plains("answer", answers, call, 0);
            ++answers;
        }
        OA_CHECK(count_hook("answer") == answers);
        OA_CHECK(
            count_hook("take") == recorded(
                                      message_box_result_calls,
                                      item.first_call,
                                      item.call_count,
                                      message_box_result_calls_take_key
                                  )
        );
    }
    clear_log();
    KingdomsMesgBox box{};
    box.enter.characters = 2;
    box.enter.length = 2;
    box.hold = 1;
    SharePrefix enter{0, "Ok"};
    g_string_at[1] = &enter;
    g_buttons = true;
    auto owner = hooks();
    owner.press_child = [](void*, KingdomsWindow* child) {
        OA_CHECK(child == &g_button);
        note("press");
    };
    OA_CHECK(ui_message_box_result(box, {0, 13}, owner) == 1);
    OA_CHECK(count_hook("press") == 1);
    const Hit* found = nth_hook("find", 0);
    OA_CHECK(found && same(found->text, "Ok"));
    OA_CHECK(count_hook("take") == 0);
    OA_CHECK(count_hook("lookup") == 0);
}

void check_placeholders() {
    for (const ShowPlaceholdersCase& item : show_placeholders_cases) {
        clear_log();
        const bool full = same(item.name, "full line");
        if (full)
            g_map_format = "%1023s";
        PlaceholderBoxes made{};
        ui_show_placeholder_messages(made, hooks());
        OA_CHECK(made.count == 4);
        const char* paragraph =
            "Line 1 of stuff\nLine 2 of stuff\n Line 3\nLine 4\nA new line\nAnother line for tiny "
            "fonts.";
        char padded[1024];
        std::memset(padded, ' ', 1003);
        std::memcpy(padded + 1003, "Fortress of the King", 21);
        const char* texts[] = {
            "1.0:4:2.0:7",
            full ? padded : "Fortress of the King",
            paragraph,
            "Ingrid",
        };
        OA_CHECK(count_hook("fill") == 4);
        for (int i = 0; i < 4; ++i) {
            const Hit* fill = nth_hook("fill", i);
            OA_CHECK(fill != nullptr);
            if (fill == nullptr)
                continue;
            OA_CHECK(fill->n[0] == 1);
            OA_CHECK(fill->n[1] == 0);
            OA_CHECK(same(fill->text, texts[i]));
        }
        int prepares = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const ShowPlaceholdersCall& call = show_placeholders_calls[item.first_call + i];
            if (call.called != show_placeholders_calls_construct)
                continue;
            OA_CHECK(call.arguments[2].buffer == -1);
            OA_CHECK(call.arguments[2].offset == 1);
            ++prepares;
        }
        OA_CHECK(prepares == 4);
        for (int i = 0; i < made.count; ++i)
            release_block(made.boxes[i]);
    }
}

void check_info() {
    for (const CloseGameInformationCase& item : close_game_information_cases) {
        clear_log();
        auto game = fresh_game();
        GameInformation info{};
        info.clear_pause = item.box_clear_pause;
        game->pause_bit = item.match_pause;
        uint8_t open_flag = 1;
        if (item.box_query.buffer != -1)
            info.query = 1;
        ui_close_game_information(info, *game, open_flag, hooks());
        OA_CHECK(open_flag == item.info_open_after);
        OA_CHECK(
            info.window.calls == calls_word(close_game_information_changes, item.first_change)
        );
        OA_CHECK(
            count_hook("tear") == recorded(
                                      close_game_information_calls,
                                      item.first_call,
                                      item.call_count,
                                      close_game_information_calls_tear_down
                                  )
        );
        OA_CHECK(
            count_hook("query") == recorded(
                                       close_game_information_calls,
                                       item.first_call,
                                       item.call_count,
                                       close_game_information_calls_release
                                   )
        );
        bool saw_pause = false;
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const CloseGameInformationChange& change =
                close_game_information_changes[item.first_change + i];
            if (change.buffer != close_game_information_match)
                continue;
            OA_CHECK(static_cast<uint8_t>(game->pause_bit) == change.value);
            saw_pause = true;
        }
        if (!saw_pause)
            OA_CHECK(game->pause_bit == item.match_pause);
    }
}

const char* page_widget(const char* name) {
    if (same(name, "briefing") || same(name, "radio rejects"))
        return "Briefing";
    if (same(name, "settings"))
        return "GameSettings";
    if (same(name, "keys"))
        return "KeyBindings";
    if (same(name, "ok"))
        return "Ok";
    return "Absent";
}

void check_page() {
    for (const SwitchPageCase& item : switch_page_cases) {
        clear_log();
        g_match = page_widget(item.name);
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const SwitchPageCall& call = switch_page_calls[item.first_call + i];
            if (call.called == switch_page_calls_radio && call.result.buffer == -1)
                g_class = static_cast<int>(call.result.offset);
        }
        GameInformation info{};
        KingdomsWindow old_page{};
        KingdomsWindow widget{};
        info.page = k_old_page;
        g_controls[k_old_page] = &old_page;
        g_controls[k_event_ref] = &widget;
        messages::ControlClick event{};
        event.source = k_event_ref;
        ui_switch_game_information_page(info, event, hooks());
        OA_CHECK(
            count_hook("named") ==
            recorded(switch_page_calls, item.first_call, item.call_count, switch_page_calls_named)
        );
        const bool replaced =
            recorded(
                switch_page_calls, item.first_call, item.call_count, switch_page_calls_briefing
            ) +
                recorded(
                    switch_page_calls, item.first_call, item.call_count, switch_page_calls_settings
                ) +
                recorded(
                    switch_page_calls, item.first_call, item.call_count, switch_page_calls_keys
                ) >
            0;
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const SwitchPageChange& change = switch_page_changes[item.first_change + i];
            if (change.offset != 23)
                continue;
            if (change.buffer == switch_page_old_page)
                OA_CHECK(old_page.close == change.value);
            if (change.buffer == switch_page_box)
                OA_CHECK(info.window.close == change.value);
        }
        OA_CHECK(
            count_hook("briefing") ==
            recorded(
                switch_page_calls, item.first_call, item.call_count, switch_page_calls_briefing
            )
        );
        OA_CHECK(
            count_hook("settings") ==
            recorded(
                switch_page_calls, item.first_call, item.call_count, switch_page_calls_settings
            )
        );
        OA_CHECK(
            count_hook("keys") ==
            recorded(switch_page_calls, item.first_call, item.call_count, switch_page_calls_keys)
        );
        if (!replaced) {
            OA_CHECK(info.page == k_old_page);
            if (item.change_count == 0)
                OA_CHECK(old_page.close == item.old_page_close);
        } else {
            OA_CHECK(info.page != 0);
            OA_CHECK(info.page != k_old_page);
        }
        release_pages();
    }
}

void check_multi() {
    for (const CloseMultiplayerCase& item : close_multiplayer_cases) {
        clear_log();
        MultiplayerControl control{};
        uint8_t open_flag = 1;
        ui_close_multiplayer_control(control, open_flag, hooks());
        OA_CHECK(open_flag == item.multi_open_after);
        OA_CHECK(control.window.calls == calls_word(close_multiplayer_changes, item.first_change));
        OA_CHECK(count_hook("tear") == static_cast<int>(item.call_count));
    }
}

void check_watch() {
    for (const ConstructWatchGameCase& item : construct_watch_game_cases) {
        clear_log();
        WatchPrompt prompt{};
        prompt.box.plain = 7;
        uint8_t open_flag = 0;
        WatchPrompt* made =
            ui_construct_watch_game(prompt, static_cast<uint8_t>(item.mode), open_flag, hooks());
        OA_CHECK(made == &prompt);
        OA_CHECK(open_flag == item.watch_open_after);
        OA_CHECK(prompt.box.plain == 0);
        OA_CHECK(
            prompt.box.window.calls == calls_word(construct_watch_game_changes, item.first_change)
        );
        OA_CHECK(prompt.box.answer != 0);
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const ConstructWatchGameCall& call = construct_watch_game_calls[item.first_call + i];
            if (call.called == construct_watch_game_calls_prepare)
                expect_plains("prepare", 0, call, 1);
            if (call.called == construct_watch_game_calls_fill) {
                const Hit* fill = nth_hook("fill", 0);
                OA_CHECK(fill != nullptr);
                if (fill != nullptr) {
                    OA_CHECK(fill->n[0] == call.arguments[2].offset);
                    OA_CHECK(fill->n[1] == 1);
                }
            }
        }
    }
}

void check_watch_close() {
    for (const CloseWatchGameCase& item : close_watch_game_cases) {
        clear_log();
        auto game = fresh_game();
        WatchPrompt prompt{};
        uint8_t open_flag = 1;
        g_watch_box = &prompt.box;
        ui_close_watch_game(prompt, *game, open_flag, hooks());
        OA_CHECK(open_flag == item.watch_open_after);
        OA_CHECK(hooks().watch_calls == calls_word(close_watch_game_changes, item.first_change));
        OA_CHECK(g_calls_at_begin == calls_word(close_message_box_changes, 0));
        OA_CHECK(
            prompt.box.window.calls ==
            calls_word(close_message_box_changes, close_message_box_cases[0].first_change)
        );
        OA_CHECK(count_hook("tear") == 1);
        OA_CHECK(count_hook("hide") == 0);
    }
}

void check_reject_close() {
    for (const CloseRejectCase& item : close_reject_cases) {
        clear_log();
        auto game = fresh_game();
        game->match_phase = item.match_phase;
        RejectPlayer reject{};
        if (item.box_owned.buffer != -1)
            reject.owned = 1;
        ui_close_reject_player(reject, *game, hooks());
        OA_CHECK(reject.window.calls == calls_word(close_reject_changes, item.first_change));
        OA_CHECK(
            count_hook("hide") ==
            recorded(close_reject_calls, item.first_call, item.call_count, close_reject_calls_hide)
        );
        OA_CHECK(
            count_hook("tear") ==
            recorded(
                close_reject_calls, item.first_call, item.call_count, close_reject_calls_tear_down
            )
        );
        OA_CHECK(
            count_hook("release") ==
            recorded(
                close_reject_calls, item.first_call, item.call_count, close_reject_calls_release
            )
        );
    }
}

void check_reject_send() {
    for (const SendRejectCase& item : send_reject_cases) {
        clear_log();
        g_match = same(item.name, "reject") ? "Reject" : "Other";
        RejectPlayer reject{};
        reject.selected = item.box_selected;
        KingdomsWindow widget{};
        g_controls[k_event_ref] = &widget;
        messages::ControlClick event{};
        event.source = k_event_ref;
        ui_send_reject(reject, event, hooks());
        int sends = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const SendRejectCall& call = send_reject_calls[item.first_call + i];
            if (call.called != send_reject_calls_send)
                continue;
            expect_plains("send", sends, call, 0);
            ++sends;
        }
        OA_CHECK(count_hook("send") == sends);
        if (item.change_count > 0)
            OA_CHECK(reject.window.close == send_reject_changes[item.first_change].value);
        else
            OA_CHECK(reject.window.close == item.box_close);
    }
}

const char* interface_widget(const char* name) {
    if (same(name, "speed zero") || same(name, "speed negative"))
        return "GameSpeed";
    if (same(name, "scroll"))
        return "ScrollSpeed";
    if (same(name, "delay"))
        return "TextDelay";
    if (same(name, "lines off") || same(name, "lines on"))
        return "TextLines";
    if (same(name, "chat off") || same(name, "chat on"))
        return "ShowChat";
    if (same(name, "interface off") || same(name, "interface on"))
        return "Interface";
    if (same(name, "defaults"))
        return "SetDefaults";
    return "Absent";
}

const char* interface_caption(const char* name) {
    if (same(name, "speed zero"))
        return "0";
    if (same(name, "speed negative"))
        return "-10";
    if (same(name, "scroll"))
        return "7";
    if (same(name, "delay") || same(name, "lines on"))
        return "9";
    if (same(name, "lines off"))
        return "OFF";
    return nullptr;
}

void check_interface() {
    for (const ApplyInterfaceCase& item : apply_interface_cases) {
        clear_log();
        g_match = interface_widget(item.name);
        InterfaceMenu menu{};
        messages::InterfaceSettings settings{};
        KingdomsSlider speed{};
        KingdomsSlider scroll{};
        KingdomsSlider delay{};
        KingdomsSlider lines{};
        KingdomsWindow caption{};
        KingdomsWindow widget{};
        speed.value = item.slider_index;
        scroll.value = item.slider_index;
        delay.value = item.slider_index;
        lines.value = item.slider_index;
        g_controls[k_event_ref] = &widget;
        g_controls[2] = &speed.window;
        g_controls[3] = &scroll.window;
        g_controls[4] = &delay.window;
        g_controls[5] = &lines.window;
        g_controls[6] = &caption;
        menu.game_speed = 2;
        menu.scroll_speed = 3;
        menu.text_delay = 4;
        menu.text_lines = 5;
        menu.game_speed_value = 6;
        menu.scroll_speed_value = 6;
        menu.text_delay_value = 6;
        menu.text_lines_value = 6;
        g_interface = &settings;
        menu.options = 7;
        if (item.menu_settings.buffer != -1) {
            settings.chat_level = item.settings_show_chat;
            settings.use_left_click = item.settings_use_interface;
            settings.text_scroll_time = item.settings_text_delay;
            settings.max_text_lines = item.settings_text_lines;
            settings.scroll_speed = item.settings_scroll;
            settings.game_speed = item.settings_speed;
        }
        messages::ControlClick event{};
        event.source = k_event_ref;
        ui_apply_interface_options(menu, event, hooks());
        OA_CHECK(
            count_hook("named") ==
            recorded(
                apply_interface_calls, item.first_call, item.call_count, apply_interface_calls_named
            )
        );
        int speeds = 0;

        for (uint32_t i = 0; i < item.call_count; ++i) {
            const ApplyInterfaceCall& call = apply_interface_calls[item.first_call + i];
            if (call.called == apply_interface_calls_send_speed)
                expect_plains("send speed", speeds++, call, 1);
        }
        OA_CHECK(count_hook("send speed") == speeds);

        OA_CHECK(
            count_hook("restore interface") == recorded(
                                                   apply_interface_calls,
                                                   item.first_call,
                                                   item.call_count,
                                                   apply_interface_calls_restore
                                               )
        );
        OA_CHECK(
            count_hook("refresh interface") == recorded(
                                                   apply_interface_calls,
                                                   item.first_call,
                                                   item.call_count,
                                                   apply_interface_calls_refresh
                                               )
        );
        const char* caption_text = interface_caption(item.name);
        if (caption_text != nullptr) {
            const Hit* cap = nth_hook("caption", 0);
            OA_CHECK(cap != nullptr);
            if (cap != nullptr) {
                OA_CHECK(cap->n[0] == 0);
                OA_CHECK(same(cap->text, caption_text));
            }
        }
        if (item.change_count == 1 && item.menu_settings.buffer != -1) {
            const uint8_t value = apply_interface_changes[item.first_change].value;
            if (same(item.name, "scroll"))
                OA_CHECK(settings.scroll_speed == value);
            if (same(item.name, "delay"))
                OA_CHECK(settings.text_scroll_time == value);
            if (same(item.name, "lines on"))
                OA_CHECK(settings.max_text_lines == value);
            if (same(item.name, "chat off") || same(item.name, "chat on"))
                OA_CHECK(settings.chat_level == value);
            if (same(item.name, "interface off") || same(item.name, "interface on"))
                OA_CHECK(settings.use_left_click == value);
        }
    }
}

float bits_to_float(uint32_t bits) {
    float value = 0;
    static_assert(sizeof value == sizeof bits, "float is four bytes");
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

void check_music() {
    for (const ApplyMusicCase& item : apply_music_cases) {
        clear_log();
        if (std::strncmp(item.name, "volume", 6) == 0)
            g_match = "MusicVolume";
        else if (std::strncmp(item.name, "enabled", 7) == 0)
            g_match = "MusicOn";
        else
            g_match = "SetDefaults";
        MusicMenu menu{};
        messages::MusicSettings settings{};
        KingdomsSlider slider{};
        KingdomsWindow caption{};
        slider.value = item.slider_index;
        settings.enabled = item.settings_music_on;
        g_music = &settings;
        menu.options = 7;
        menu.scale = bits_to_float(item.menu_scale);
        menu.divisor = bits_to_float(item.menu_divisor);
        g_controls[2] = &slider.window;
        g_controls[3] = &caption;
        menu.caption = 3;
        messages::ControlClick event{};
        event.source = 2;
        ui_apply_music_options(menu, event, hooks());
        OA_CHECK(
            count_hook("named") ==
            recorded(apply_music_calls, item.first_call, item.call_count, apply_music_calls_named)
        );
        int enabled = 0;
        int volume = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const ApplyMusicCall& call = apply_music_calls[item.first_call + i];
            if (call.called == apply_music_calls_send_enabled)
                expect_plains("music enabled", enabled++, call, 1);
            if (call.called == apply_music_calls_send_volume)
                expect_plains("music volume", volume++, call, 1);
        }
        OA_CHECK(count_hook("music enabled") == enabled);
        OA_CHECK(count_hook("music volume") == volume);
        OA_CHECK(
            count_hook("restore music") ==
            recorded(apply_music_calls, item.first_call, item.call_count, apply_music_calls_restore)
        );
        OA_CHECK(
            count_hook("refresh music") ==
            recorded(apply_music_calls, item.first_call, item.call_count, apply_music_calls_refresh)
        );
        if (volume > 0) {
            const Hit* cap = nth_hook("caption", 0);
            OA_CHECK(cap != nullptr);
            if (cap != nullptr) {
                OA_CHECK(cap->n[0] == 0);
                OA_CHECK(same(cap->text, "10"));
            }
        }
    }
}

void check_sound() {
    for (const ApplySoundCase& item : apply_sound_cases) {
        clear_log();
        if (std::strncmp(item.name, "volume", 6) == 0)
            g_match = "SoundVolume";
        else if (std::strncmp(item.name, "sound", 5) == 0)
            g_match = "SoundOn";
        else if (std::strncmp(item.name, "units", 5) == 0)
            g_match = "UnitSounds";
        else
            g_match = "SetDefaults";
        SoundMenu menu{};
        messages::SoundSettings settings{};
        KingdomsSlider volume{};
        KingdomsWindow caption{};
        KingdomsWindow event_widget{};
        volume.value = item.slider_index;
        settings.sound_mode = item.settings_sound_on;
        settings.speech_fx = item.settings_unit_sounds;
        g_sound = &settings;
        menu.options = 7;
        g_controls[2] = &volume.window;
        g_controls[3] = &caption;
        g_controls[k_event_ref] = &event_widget;
        menu.volume = 2;
        menu.volume_value = 3;
        menu.loudness = bits_to_float(item.menu_scale);
        menu.loudness_span = bits_to_float(item.menu_divisor);
        messages::ControlClick event{};
        event.source = k_event_ref;
        ui_apply_sound_options(menu, event, hooks());
        int sends = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const ApplySoundCall& call = apply_sound_calls[item.first_call + i];
            if (call.called == apply_sound_calls_send_volume)
                expect_plains("sound volume", sends++, call, 1);
        }
        OA_CHECK(count_hook("sound volume") == sends);
        OA_CHECK(
            count_hook("restore sound") ==
            recorded(apply_sound_calls, item.first_call, item.call_count, apply_sound_calls_restore)
        );
        OA_CHECK(
            count_hook("refresh sound") ==
            recorded(apply_sound_calls, item.first_call, item.call_count, apply_sound_calls_refresh)
        );
        if (sends > 0) {
            const Hit* cap = nth_hook("caption", 0);
            OA_CHECK(cap != nullptr);
            if (cap != nullptr) {
                OA_CHECK(cap->n[0] == 0);
                OA_CHECK(same(cap->text, "10"));
            }
        }
        if (item.change_count == 1) {
            const uint8_t value = apply_sound_changes[item.first_change].value;
            if (same(item.name, "sound on") || same(item.name, "sound off"))
                OA_CHECK(settings.sound_mode == value);
            if (same(item.name, "units on") || same(item.name, "units off"))
                OA_CHECK(settings.speech_fx == value);
        }
    }
}

void arm_rows() {
    g_return_rows = true;
    for (KingdomsWindow& widget : g_names) {
        widget = KingdomsWindow{};
        widget.enabled = 1;
    }
    for (KingdomsWindow& widget : g_perc) {
        widget = KingdomsWindow{};
        widget.enabled = 1;
    }
    for (KingdomsProgress& widget : g_progs) {
        widget = KingdomsProgress{};
        widget.window.enabled = 1;
    }
}

void check_build() {
    for (const BuildLoadCase& item : build_load_cases) {
        clear_log();
        arm_rows();
        KingdomsProgress bar{};
        if (same(item.name, "main bar"))
            g_bar = &bar;
        LoadScreen screen{};
        KingdomsWindow animated{};
        animated.left = item.animated_left;
        animated.top = item.animated_top;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const auto& call = build_load_calls[item.first_call + i];
            if (call.called == build_load_calls_open_movie) {
                g_animated = &animated;
                g_open_movie = static_cast<int>(call.result.offset);
            }
            if (call.called == build_load_calls_length)
                g_movie_length = static_cast<int>(call.result.offset);
        }
        screen.movie_frames = 7;
        LoadScreen* made = ui_build_load_screen(screen, hooks());
        OA_CHECK(made == &screen);
        OA_CHECK(count_hook("reset movie") == 1);
        OA_CHECK(g_movie == &screen.movie);
        OA_CHECK(
            count_hook("open movie") ==
            recorded(
                build_load_calls, item.first_call, item.call_count, build_load_calls_open_movie
            )
        );
        OA_CHECK(
            count_hook("length") ==
            recorded(build_load_calls, item.first_call, item.call_count, build_load_calls_length)
        );
        OA_CHECK(screen.movie_frames == g_movie_length);
        OA_CHECK(count_hook("hide") == 1);
        OA_CHECK(count_hook("pop") == 1);
        OA_CHECK(screen.window.calls == calls_word(build_load_changes, item.first_change));
        int names = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const BuildLoadCall& call = build_load_calls[item.first_call + i];
            if (call.called == build_load_calls_grow && call.arguments[1].buffer == -1 &&
                call.arguments[1].offset == 10)
                ++names;
            if (call.called == build_load_calls_place)
                expect_plains("place", 0, call, 1);
            if (call.called == build_load_calls_set_progress)
                expect_plains("progress", 0, call, 1);
            if (call.called == build_load_calls_finish)
                expect_plains("finish", 0, call, 0);
            if (call.called == build_load_calls_open_screen)
                expect_plains("open screen", 0, call, 0);
        }
        int found_names = 0;
        bool saw_eight = false;
        for (int i = 0; i < g_hit_count; ++i) {
            if (!same(g_hits[i].hook, "find"))
                continue;
            if (std::strncmp(g_hits[i].text, "PlayerName", 10) != 0)
                continue;
            ++found_names;
            if (same(g_hits[i].text, "PlayerName8"))
                saw_eight = true;
        }
        OA_CHECK(found_names == names);
        OA_CHECK(!saw_eight);
        for (int row = 0; row < 8; ++row) {
            OA_CHECK(g_names[row].enabled == 0);
            OA_CHECK(g_perc[row].enabled == 0);
            OA_CHECK(g_progs[row].window.enabled == 0);
        }
        OA_CHECK(g_names[8].enabled == 1);
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const BuildLoadChange& change = build_load_changes[item.first_change + i];
            if (change.buffer == build_load_bar)
                OA_CHECK(bar.range == change.value);
        }
        const Hit* opened = nth_hook("open screen", 0);
        OA_CHECK(opened != nullptr);
        if (opened != nullptr)
            OA_CHECK(same(opened->text, "LoadScreen.gui"));
        OA_CHECK(count_hook("caption") == 0);
    }
    clear_log();
    arm_rows();
    char label[160];
    for (int i = 0; i < 159; ++i)
        label[i] = 'M';
    label[159] = '\0';
    g_load_map_on = true;
    g_map_label = label;
    LoadScreen screen{};
    ui_build_load_screen(screen, hooks());
    const Hit* cap = nth_hook("caption", 0);
    OA_CHECK(cap != nullptr);
    if (cap != nullptr) {
        OA_CHECK(cap->n[0] == 2);
        OA_CHECK(std::strlen(cap->text) == 127);
    }
}

int32_t kind_of(const char* name) {
    for (const FillProgressCase& item : fill_progress_cases) {
        if (!same(item.name, name))
            continue;
        const FillProgressCall& call = fill_progress_calls[item.first_call];
        if (call.result.buffer == -1)
            return static_cast<int32_t>(call.result.offset);
    }
    return 0;
}

void check_progress() {
    for (const FillProgressCase& item : fill_progress_cases) {
        clear_log();
        auto game = fresh_game();
        game->mission = item.game_mission;
        auto& last = game->players[9];
        last.occupied = item.game_present;
        last.status = item.game_status;
        last.player_info = 31;
        last.load_state = item.game_progress;
        g_mark = item.details_mark;
        g_row_percent = true;
        g_perc[0].enabled = 0;
        const FillProgressCall& call = fill_progress_calls[item.first_call];
        if (call.result.buffer == -1)
            g_kind = static_cast<int32_t>(call.result.offset);
        LoadScreen screen{};
        ui_fill_player_progress(screen, *game, hooks());
        OA_CHECK(count_hook("kind") == 1);
        const Hit* kind = nth_hook("kind", 0);
        OA_CHECK(kind != nullptr);
        if (kind != nullptr && call.arguments[0].buffer == -1)
            OA_CHECK(kind->n[0] == call.arguments[0].offset);
        OA_CHECK(
            count_hook("find") ==
            recorded(
                fill_progress_calls, item.first_call, item.call_count, fill_progress_calls_find
            )
        );
        OA_CHECK(
            count_hook("caption") ==
            recorded(
                fill_progress_calls, item.first_call, item.call_count, fill_progress_calls_caption
            )
        );
        OA_CHECK(
            g_perc[0].enabled ==
            (item.change_count ? fill_progress_changes[item.first_change].value : 0)
        );
        if (item.change_count) {
            const Hit* hit = nth_hook("caption", 0);
            OA_CHECK(hit && same(hit->text, "37%") && hit->n[0] == 2);
        }
    }
    clear_log();
    arm_rows();
    for (KingdomsWindow& widget : g_names)
        widget.enabled = 0;
    auto game = fresh_game();
    g_kind = kind_of("empty seats");
    for (int seat = 0; seat < 9; ++seat) {
        game->players[seat].occupied = 1;
        game->players[seat].status = 3;
        game->players[seat].player_info = 31;
        game->players[seat].load_state = static_cast<uint8_t>(seat);
    }
    LoadScreen screen{};
    ui_fill_player_progress(screen, *game, hooks());
    int shown = 0;
    for (const KingdomsWindow& widget : g_names)
        if (widget.enabled != 0)
            ++shown;
    OA_CHECK(shown == 8);
    OA_CHECK(g_names[8].enabled == 0);
    OA_CHECK(count_hook("progress") == 8);
    OA_CHECK(g_progs[0].range == 0x65);
    bool saw_percent = false;
    for (int i = 0; i < g_hit_count; ++i) {
        if (!same(g_hits[i].hook, "caption") || !same(g_hits[i].text, "0%"))
            continue;
        OA_CHECK(g_hits[i].n[0] == 2);
        saw_percent = true;
    }
    OA_CHECK(saw_percent);

    clear_log();
    arm_rows();
    for (KingdomsWindow& widget : g_names)
        widget.enabled = 0;
    game = fresh_game();
    g_kind = kind_of("empty seats");
    game->players[10].occupied = 1;
    game->players[10].status = 3;
    ui_fill_player_progress(screen, *game, hooks());
    shown = 0;
    for (const KingdomsWindow& widget : g_names)
        if (widget.enabled != 0)
            ++shown;
    OA_CHECK(shown == 0);

    clear_log();
    arm_rows();
    for (KingdomsWindow& widget : g_names)
        widget.enabled = 0;
    game = fresh_game();
    g_kind = kind_of("empty seats");
    game->players[0].occupied = 1;
    game->players[0].status = 0;
    game->players[1].occupied = 0;
    game->players[1].status = 3;
    ui_fill_player_progress(screen, *game, hooks());
    shown = 0;
    for (const KingdomsWindow& widget : g_names)
        if (widget.enabled != 0)
            ++shown;
    OA_CHECK(shown == 0);
    OA_CHECK(count_hook("caption") == 0);
}

void check_status_case(const SetStatusCase& item) {
    clear_log();
    auto game = fresh_game();
    g_kind = kind_of("not multiplayer");
    for (uint32_t i = 0; i < item.call_count; ++i) {
        const SetStatusCall& call = set_status_calls[item.first_call + i];
        if (call.called == set_status_calls_kind) {
            g_kind = static_cast<int>(call.result.offset);
            g_load_text_on = g_multi_on = g_short_label = true;
        }
        if (call.called == set_status_calls_waiting_name &&
            call.result.buffer == set_status_waiting)
            g_waiting = "Ada";
        if (call.called == set_status_calls_percent && call.result.buffer == -1)
            g_percent = static_cast<int>(call.result.offset);
    }
    LoadScreen screen{};
    LoadStageMarks stages{};
    ui_set_load_status(screen, *game, stages, hooks());
    int captions = 0;
    for (uint32_t i = 0; i < item.call_count; ++i) {
        const auto& call = set_status_calls[item.first_call + i];
        if (call.called == set_status_calls_caption) {
            expect_plains("caption", captions, call, 2);
            const auto* got = nth_hook("caption", captions);
            OA_CHECK(
                got && same(
                           got->text,
                           captions == 0 ? "Label"
                           : g_waiting   ? "Label Ada"
                                         : ""
                       )
            );
            ++captions;
        }
    }
    OA_CHECK(count_hook("caption") == captions);
    const char* names[] = {"LoadText", "Percent", "MainProgress", "Multiplayer"};
    OA_CHECK(count_hook("find") == 4);
    for (int i = 0; i < 4; ++i) {
        const Hit* hit = nth_hook("find", i);
        OA_CHECK(hit != nullptr);
        if (hit != nullptr)
            OA_CHECK(same(hit->text, names[i]));
    }
    OA_CHECK(count_hook("percent") == 1);
}

void check_status_caption(const char* expect) {
    const Hit* cap = nth_hook("caption", 0);
    OA_CHECK(cap != nullptr);
    if (cap != nullptr)
        OA_CHECK(same(cap->text, expect));
}

void check_status() {
    for (const auto& item : set_status_cases)
        check_status_case(item);
    clear_log();
    g_load_text_on = true;
    g_kind = kind_of("not multiplayer");
    auto game = fresh_game();
    LoadStageMarks stages{};
    stages.textures = 1;
    LoadScreen screen{};
    ui_set_load_status(screen, *game, stages, hooks());
    check_status_caption("Textures:  1%");

    clear_log();
    g_load_text_on = true;
    g_kind = kind_of("not multiplayer");
    game = fresh_game();
    game->start_percent = 5;
    stages = LoadStageMarks{};
    ui_set_load_status(screen, *game, stages, hooks());
    check_status_caption("Download:  5%");

    clear_log();
    g_load_text_on = true;
    g_kind = kind_of("not multiplayer");
    game = fresh_game();
    stages = LoadStageMarks{};
    ui_set_load_status(screen, *game, stages, hooks());
    char trimmed[64];
    std::memcpy(trimmed, g_unit_label, 63);
    trimmed[63] = '\0';
    check_status_caption(trimmed);

    clear_log();
    g_multi_on = true;
    g_kind = kind_of("empty seats");
    game = fresh_game();
    std::snprintf(game->players[0].name, OA_KINGDOMS_PLAYER_NAME_BYTES, "Ada");
    game->local_seat = 0;
    ui_set_load_status(screen, *game, stages, hooks());
    check_status_caption("Ada");
    const Hit* ada = nth_hook("caption", 0);
    OA_CHECK(ada != nullptr);
    if (ada != nullptr)
        OA_CHECK(ada->n[0] == 0);

    clear_log();
    g_multi_on = true;
    g_kind = kind_of("empty seats");
    game = fresh_game();
    game->local_seat = 11;
    ui_set_load_status(screen, *game, stages, hooks());
    check_status_caption("");

    clear_log();
    g_multi_on = true;
    g_kind = kind_of("not multiplayer");
    game = fresh_game();
    stages = LoadStageMarks{};
    ui_set_load_status(screen, *game, stages, hooks());
    const Hit* empty = nth_hook("caption", 0);
    OA_CHECK(empty != nullptr);
    OA_CHECK(count_hook("caption") == 1);
    if (empty != nullptr) {
        OA_CHECK(empty->n[0] == 0);
        OA_CHECK(same(empty->text, ""));
    }

    clear_log();
    g_load_text_on = true;
    g_multi_on = true;
    g_kind = kind_of("empty seats");
    g_waiting = "Ada";
    game = fresh_game();
    stages = LoadStageMarks{};
    ui_set_load_status(screen, *game, stages, hooks());
    const Hit* wait = nth_hook("caption", 1);
    OA_CHECK(wait != nullptr);
    if (wait != nullptr) {
        OA_CHECK(same(wait->text, "UNIT_LIST_WAIT Ada"));
        OA_CHECK(wait->n[0] == 0);
    }

    clear_log();
    g_load_text_on = true;
    g_multi_on = true;
    g_kind = kind_of("empty seats");
    game = fresh_game();
    stages = LoadStageMarks{};
    ui_set_load_status(screen, *game, stages, hooks());
    const Hit* blank = nth_hook("caption", 1);
    OA_CHECK(blank != nullptr);
    if (blank != nullptr)
        OA_CHECK(same(blank->text, ""));

    clear_log();
    g_percent_on = true;
    g_percent = 7;
    g_kind = kind_of("not multiplayer");
    game = fresh_game();
    stages = LoadStageMarks{};
    ui_set_load_status(screen, *game, stages, hooks());
    const Hit* percent_cap = nth_hook("caption", 0);
    OA_CHECK(percent_cap != nullptr);
    if (percent_cap != nullptr) {
        OA_CHECK(percent_cap->n[0] == 2);
        OA_CHECK(same(percent_cap->text, "7%"));
    }

    clear_log();
    g_load_text_on = true;
    g_multi_on = true;
    g_kind = kind_of("empty seats");
    char waiting[50];
    for (int i = 0; i < 49; ++i)
        waiting[i] = 'W';
    waiting[49] = '\0';
    g_waiting = waiting;
    game = fresh_game();
    stages = LoadStageMarks{};
    ui_set_load_status(screen, *game, stages, hooks());
    const Hit* full = nth_hook("caption", 1);
    OA_CHECK(full != nullptr);
    if (full != nullptr) {
        char expect[64];
        std::snprintf(expect, sizeof expect, "UNIT_LIST_WAIT ");
        for (int i = 0; i < 48; ++i)
            expect[15 + i] = 'W';
        expect[63] = '\0';
        OA_CHECK(std::strlen(full->text) == 63);
        OA_CHECK(same(full->text, expect));
    }
}

void check_movie() {
    for (const PresentMovieFrameCase& item : present_movie_frame_cases) {
        clear_log();
        LoadScreen screen{};
        screen.movie_frames = static_cast<int32_t>(item.screen_frames);
        int shows = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const PresentMovieFrameCall& call = present_movie_frame_calls[item.first_call + i];
            if (call.called == present_movie_frame_calls_percent && call.result.buffer == -1)
                g_percent = static_cast<int>(call.result.offset);
            if (call.called == present_movie_frame_calls_show)
                ++shows;
        }
        const int32_t got = ui_present_load_movie_frame(screen, hooks());
        OA_CHECK(static_cast<uint32_t>(got) == item.result);
        OA_CHECK(count_hook("show frame") == shows);
        OA_CHECK(count_hook("step screen") == 1);
        OA_CHECK(count_hook("step movie") == 1);
        int seen = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const PresentMovieFrameCall& call = present_movie_frame_calls[item.first_call + i];
            if (call.called != present_movie_frame_calls_show)
                continue;
            expect_plains("show frame", seen, call, 0);
            ++seen;
        }
    }
}

uint8_t shares_of(const char* name, bool upper) {
    if (same(name, "both locked"))
        return 0x00;
    if (same(name, "decrement"))
        return upper ? 0x02 : 0xff;
    return 0;
}

SharePrefix* attach_line(KingdomsStringObject& line, oa_ref32 ref, uint8_t share) {
    auto* block = new SharePrefix;
    block->share = share;
    block->text[0] = 'x';
    g_string_at[ref] = block;
    line.characters = ref + 1;
    return block;
}

void check_load_close() {
    for (const CloseLoadScreenCase& item : close_load_screen_cases) {
        clear_log();
        LoadScreen screen{};
        SharePrefix* lower = nullptr;
        SharePrefix* upper = nullptr;
        if (item.screen_lower.buffer != -1)
            lower = attach_line(screen.lower, 1, shares_of(item.name, false));
        if (item.screen_upper.buffer != -1)
            upper = attach_line(screen.upper, 2, shares_of(item.name, true));
        screen.lower.length = item.screen_lower_length;
        screen.lower.capacity = item.screen_lower_capacity;
        screen.upper.length = item.screen_upper_length;
        screen.upper.capacity = item.screen_upper_capacity;
        ui_close_load_screen(screen, hooks());
        OA_CHECK(screen.window.calls == calls_word(close_load_screen_changes, item.first_change));
        OA_CHECK(screen.lower.characters == 0);
        OA_CHECK(screen.upper.characters == 0);
        OA_CHECK(screen.lower.length == 0);
        OA_CHECK(screen.lower.capacity == 0);
        OA_CHECK(screen.upper.length == 0);
        OA_CHECK(screen.upper.capacity == 0);
        OA_CHECK(
            count_hook("show") == recorded(
                                      close_load_screen_calls,
                                      item.first_call,
                                      item.call_count,
                                      close_load_screen_calls_show
                                  )
        );
        OA_CHECK(
            count_hook("close movie") == recorded(
                                             close_load_screen_calls,
                                             item.first_call,
                                             item.call_count,
                                             close_load_screen_calls_close_movie
                                         )
        );
        OA_CHECK(
            count_hook("buttons") == recorded(
                                         close_load_screen_calls,
                                         item.first_call,
                                         item.call_count,
                                         close_load_screen_calls_buttons
                                     )
        );
        auto gone = [](uint8_t shares) { return shares == 0 || shares == 0xff; };
        if (lower != nullptr) {
            if (gone(shares_of(item.name, false)))
                OA_CHECK(g_string_at[1] == nullptr);
            else {
                OA_CHECK(g_string_at[1] == lower);
                delete lower;
            }
        }
        if (upper != nullptr) {
            if (gone(shares_of(item.name, true)))
                OA_CHECK(g_string_at[2] == nullptr);
            else {
                OA_CHECK(g_string_at[2] == upper);
                for (uint32_t i = 0; i < item.change_count; ++i) {
                    const CloseLoadScreenChange& change =
                        close_load_screen_changes[item.first_change + i];
                    if (change.buffer == close_load_screen_upper_line)
                        OA_CHECK(upper->share == change.value);
                }
                delete upper;
            }
        }
    }
    clear_log();
    LoadScreen screen{};
    attach_line(screen.lower, 1, 0);
    ui_close_load_screen(screen, hooks());
    OA_CHECK(g_string_at[1] == nullptr);
    LoadScreen plain{};
    OA_CHECK(plain.lower.capacity == 0);
}

void saved_image(const OpenSavedCase& item, char* path, int room, int* link) {
    path[0] = '\0';
    *link = -1;
    int filled = 0;
    int64_t previous = -2;
    bool run = false;
    for (uint32_t i = 0; i < item.change_count; ++i) {
        const OpenSavedChange& change = open_saved_changes[item.first_change + i];
        if (change.buffer != open_saved_game)
            continue;
        if (!run) {
            run = true;
            previous = static_cast<int64_t>(change.offset) - 1;
        }
        if (static_cast<int64_t>(change.offset) == previous + 1) {
            if (filled + 1 < room)
                path[filled++] = static_cast<char>(change.value);
            previous = change.offset;
        } else {
            *link = change.value;
        }
    }
    path[filled] = '\0';
}

void release_output(const SavedGameOutput& output) {
    if (output.menu != 0)
        release_block(output.menu);
    if (output.notice != 0)
        release_block(output.notice);
}

void check_saved_case(const OpenSavedCase& item) {
    clear_log();
    auto game = fresh_game();
    game->match_phase = item.game_phase;
    game->mission_script = item.game_script;
    game->link_flags = item.game_link;
    for (uint32_t i = 0; i < item.call_count; ++i) {
        const OpenSavedCall& call = open_saved_calls[item.first_call + i];
        if (call.called == open_saved_calls_load_script && call.result.buffer == -1)
            g_script = static_cast<int>(call.result.offset);
    }
    char path[k_saved_path_bytes]{};
    char image[k_saved_path_bytes]{};
    int link = -1;
    if (same(item.name, "same book") || same(item.name, "changed book") ||
        same(item.name, "expansion units")) {
        const bool expansion = same(item.name, "expansion units");
        g_kind = expansion ? 2 : 1;
        g_has_key = expansion;
        g_campaign_text = "Hill";
        g_mission_text = "Hill";
        g_book.name = same(item.name, "same book") ? "hILL" : "Hills";
        g_files = 1;
        g_exists = 1;
        MatchOptions rules{};
        SavedGameOutput result{};
        SavedGameInput source{"save", &g_source, &g_slot};
        const auto opened =
            ui_open_main_menu(*game, source, path, rules, "profile", result, hooks());
        OA_CHECK(static_cast<uint32_t>(opened) == item.result);
        OA_CHECK(
            count_hook("select book") ==
            recorded(
                open_saved_calls, item.first_call, item.call_count, open_saved_calls_select_book
            )
        );
        OA_CHECK(
            count_hook("release script") ==
            recorded(
                open_saved_calls, item.first_call, item.call_count, open_saved_calls_drop_script
            )
        );
        OA_CHECK(
            count_hook("section") ==
            recorded(open_saved_calls, item.first_call, item.call_count, open_saved_calls_section)
        );
        OA_CHECK(game->mission_script == item.result);
        OA_CHECK(game->link_flags == (expansion ? 2 : 3));
        OA_CHECK(result.menu == 0);
        OA_CHECK((result.notice != 0) == expansion);
        if (result.notice != 0)
            release_block(result.notice);
        return;
    }
    if (item.result != 0) {
        g_saved = &item;
        g_kind = 2;
        g_mission_text = "Hill";
        g_exists = 1;
    } else
        saved_image(item, image, k_saved_path_bytes, &link);
    MatchOptions options{};
    SavedGameOutput output{};
    SavedGameInput input{"save", &g_source, &g_slot};
    const int32_t got = ui_open_main_menu(*game, input, path, options, "profile", output, hooks());
    OA_CHECK(static_cast<uint32_t>(got) == item.result);
    if (g_saved) {
        const bool first = same(item.name, "saved rules");
        OA_CHECK(same(path, "save\\slot"));
        OA_CHECK(game->link_flags == 3 && game->mission_script == 1);
        OA_CHECK(game->player_count == (first ? 7 : 5));
        OA_CHECK(options.side == (first ? 2 : 1));
        OA_CHECK(options.monarch_death == (first ? 3 : 1));
        OA_CHECK(options.random_start_locations == (first ? 0 : 1));
        OA_CHECK(options.los_on == (first ? 1 : 0));
        OA_CHECK(options.mapping_on == (first ? 1 : 0));
        const auto* limit = nth_hook("max units", 0);
        OA_CHECK(limit && limit->n[0] == (first ? 123 : 125));
        OA_CHECK(
            count_hook("kind") ==
            recorded(open_saved_calls, item.first_call, item.call_count, open_saved_calls_kind)
        );
        OA_CHECK(output.notice == 0 && output.menu == 0);
        return;
    }
    OA_CHECK(same(path, image));
    OA_CHECK(link >= 0);
    OA_CHECK(static_cast<uint8_t>(game->link_flags) == static_cast<uint8_t>(link));
    OA_CHECK(game->mission_script == 0);
    OA_CHECK(
        count_hook("note") ==
        recorded(open_saved_calls, item.first_call, item.call_count, open_saved_calls_note)
    );
    OA_CHECK(output.menu != 0);
    if (output.menu != 0)
        OA_CHECK(block_as<FrontMenu>(output.menu)->window.calls == menu_calls(item));
    OA_CHECK(output.notice != 0);
    int reports = 0;
    int opens = 0;
    for (uint32_t i = 0; i < item.call_count; ++i) {
        const OpenSavedCall& call = open_saved_calls[item.first_call + i];
        if (call.called == open_saved_calls_report)
            expect_plains("report", reports++, call, 0);
        if (call.called == open_saved_calls_open_screen)
            expect_plains("open screen", opens++, call, 0);
        if (call.called == open_saved_calls_construct) {
            const Hit* fill = nth_hook("fill", 0);
            OA_CHECK(fill != nullptr);
            if (fill != nullptr && call.arguments[2].buffer == -1)
                OA_CHECK(fill->n[0] == call.arguments[2].offset);
        }
    }
    const Hit* opened = nth_hook("open screen", 0);
    OA_CHECK(opened != nullptr);
    if (opened != nullptr)
        OA_CHECK(same(opened->text, "MainMenu1.gui"));
    release_output(output);
}

int32_t open_saved_drive(KingdomsGame& game, const char* mission, int exists, bool battle) {
    clear_log();
    g_script = 1;
    g_mission_text = mission;
    g_exists = exists;
    g_kind = 0;
    g_has_key = 0;
    g_battle = battle;
    g_battle_widget = KingdomsWindow{};
    game.match_phase = 0;
    game.mission_script = 0;
    game.link_flags = 0;
    char path[k_saved_path_bytes]{};
    MatchOptions options{};
    SavedGameOutput output{};
    SavedGameInput input{"save", &g_source, &g_slot};
    const int32_t got = ui_open_main_menu(game, input, path, options, "profile", output, hooks());
    release_output(output);
    return got;
}

void open_ready(KingdomsGame& game, int kind, int files) {
    clear_log();
    g_script = 1;
    g_kind = kind;
    g_files = files;
    g_campaign_text = "Hill";
    g_mission_text = "Hill";
    g_exists = 1;
    g_has_key = 0;
    g_book.name = "";
    game.match_phase = 0;
    game.mission_script = 0;
    game.link_flags = 0;
}

void check_saved() {
    OA_CHECK(k_saved_path_bytes == 256);
    for (const OpenSavedCase& item : open_saved_cases)
        check_saved_case(item);
    const uint32_t failed = open_saved_cases[0].result;
    auto game = fresh_game();
    const int32_t missing = open_saved_drive(*game, "", 0, false);
    OA_CHECK(static_cast<uint32_t>(missing) == failed);
    OA_CHECK(count_hook("exists") == 0);
    OA_CHECK(game->mission_script == 0);

    game = fresh_game();
    const int32_t letter = open_saved_drive(*game, "a", 0, false);
    OA_CHECK(static_cast<uint32_t>(letter) == failed);
    OA_CHECK(count_hook("exists") == 1);
    const Hit* exists = nth_hook("exists", 0);
    OA_CHECK(exists != nullptr);
    if (exists != nullptr)
        OA_CHECK(same(exists->text, "a"));

    game = fresh_game();
    const int32_t opened = open_saved_drive(*game, "Hill", 1, false);
    OA_CHECK(opened == 1);
    OA_CHECK(count_hook("destroy") == 0);
    OA_CHECK(count_hook("discard window") == 0);
    const Hit* report = nth_hook("report", 0);
    OA_CHECK(report != nullptr);
    if (report != nullptr)
        OA_CHECK(report->n[0] == 1);

    game = fresh_game();
    const int32_t battle = open_saved_drive(*game, "Hill", 1, true);
    OA_CHECK(battle == 1);
    OA_CHECK(count_hook("destroy") == 1);
    OA_CHECK(count_hook("discard window") == 1);

    game = fresh_game();
    open_ready(*game, 1, 1);
    char path[k_saved_path_bytes]{};
    MatchOptions options{};
    SavedGameOutput output{};
    SavedGameInput input{"save", &g_source, &g_slot};
    const int32_t campaign =
        ui_open_main_menu(*game, input, path, options, "profile", output, hooks());
    OA_CHECK(campaign == 1);
    OA_CHECK(count_hook("max units") == 0);
    const Hit* book = nth_hook("select book", 0);
    OA_CHECK(book != nullptr);
    if (book != nullptr)
        OA_CHECK(same(book->text, "profile"));
    release_output(output);

    game = fresh_game();
    open_ready(*game, 1, 0);
    g_has_key = 1;
    output = SavedGameOutput{};
    const int32_t limited =
        ui_open_main_menu(*game, input, path, options, "profile", output, hooks());
    OA_CHECK(limited == 1);
    OA_CHECK(count_hook("max units") == 1);
    release_output(output);

    game = fresh_game();
    open_ready(*game, 2, 0);
    output = SavedGameOutput{};
    options = MatchOptions{};
    const int32_t skirmish =
        ui_open_main_menu(*game, input, path, options, "profile", output, hooks());
    OA_CHECK(skirmish == 1);
    OA_CHECK(options.mapping_on == 1);
    OA_CHECK(options.random_start_locations == 1);
    OA_CHECK(options.los_on == 1);
    OA_CHECK(count_hook("max units") == 0);
    release_output(output);

    game = fresh_game();
    open_ready(*game, 1, 0);
    g_campaign_text = "IPalt.tdf";
    output = SavedGameOutput{};
    const int32_t alt = ui_open_main_menu(*game, input, path, options, "profile", output, hooks());
    OA_CHECK(static_cast<uint32_t>(alt) == failed);
    OA_CHECK(count_hook("prepare campaign") == 0);
    release_output(output);

    game = fresh_game();
    open_ready(*game, 1, 0);
    g_campaign_text = "the iron plague.tdf";
    output = SavedGameOutput{};
    const int32_t plague =
        ui_open_main_menu(*game, input, path, options, "profile", output, hooks());
    OA_CHECK(static_cast<uint32_t>(plague) == failed);
    OA_CHECK(count_hook("prepare campaign") == 0);
    release_output(output);
}

} // namespace

void check_dialogs() {
    init_unit_label();
    check_empty();
    check_dialogue();
    check_construct();
    check_close_message();
    check_message_result();
    check_placeholders();
    check_info();
    check_page();
    check_multi();
    check_watch();
    check_watch_close();
    check_reject_close();
    check_reject_send();
    check_interface();
    check_music();
    check_sound();
    check_build();
    check_load_close();
    check_progress();
    check_status();
    check_movie();
    check_saved();
}
