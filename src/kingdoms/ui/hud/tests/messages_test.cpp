// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Recent messages, their display order and the selection of death notices.
#include "oa/kingdoms/ui/hud/messages.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::hud;

// Reference cases, generated: set twrmtqnkth, 9 cases. Do not edit by hand.
enum DeathBuffer : int8_t { death_player, death_thread_state, death_labels };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DeathRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DeathCase {
    const char* name{};
    DeathRef seat{};
    uint8_t player_index{};
    uint32_t thread_state_seed{};
    /// Index into death_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into death_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DeathCase death_cases[] = {
    {"missing", {death_player, 0}, 9u, 30091u, 0, 4, 0, 4},
    {"single", {death_player, 0}, 0u, 20057u, 4, 2, 4, 5},
    {"below half", {death_player, 0}, 3u, 25074u, 6, 4, 9, 6},
    {"half", {death_player, 0}, 4u, 15040u, 10, 3, 15, 6},
    {"last", {death_player, 0}, 8u, 30091u, 13, 4, 21, 7},
    {"above third", {death_player, 0}, 6u, 23402u, 17, 4, 28, 7},
    {"below seventh", {death_player, 0}, 7u, 11456u, 21, 4, 35, 11},
    {"full line", {death_player, 0}, 2u, 10023u, 25, 4, 46, 5},
    {"padded", {death_player, 0}, 5u, 20057u, 29, 2, 51, 5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DeathChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DeathChange death_changes[] = {
    {death_thread_state, 20, 0x22}, {death_thread_state, 21, 0x2a}, {death_thread_state, 22, 0xff},
    {death_thread_state, 23, 0x7f}, {death_thread_state, 20, 0xb8}, {death_thread_state, 21, 0x57},
    {death_thread_state, 20, 0xed}, {death_thread_state, 21, 0xc0}, {death_thread_state, 22, 0xff},
    {death_thread_state, 23, 0x3f}, {death_thread_state, 20, 0x83}, {death_thread_state, 21, 0xee},
    {death_thread_state, 23, 0xc0}, {death_thread_state, 20, 0x22}, {death_thread_state, 21, 0x2a},
    {death_thread_state, 22, 0xff}, {death_thread_state, 23, 0x7f}, {death_thread_state, 20, 0x85},
    {death_thread_state, 21, 0xb4}, {death_thread_state, 22, 0xab}, {death_thread_state, 23, 0x2a},
    {death_thread_state, 20, 0x83}, {death_thread_state, 21, 0x18}, {death_thread_state, 22, 0x49},
    {death_thread_state, 23, 0x92}, {death_thread_state, 20, 0x4e}, {death_thread_state, 21, 0x85},
    {death_thread_state, 22, 0x01}, {death_thread_state, 23, 0x80}, {death_thread_state, 20, 0xb8},
    {death_thread_state, 21, 0x57},
};

enum DeathCalled : uint8_t { death_calls_lookup, death_calls_thread, death_calls_post };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DeathCall {
    DeathCalled called{};
    uint8_t argument_count{};
    DeathRef arguments[4]{};
    DeathRef result{};
};

inline constexpr DeathCall death_calls[] = {
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 0}},
    {death_calls_thread, 0, {}, {death_thread_state, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 0}},
    {death_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 256}},
    {death_calls_thread, 0, {}, {death_thread_state, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 0}},
    {death_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 256}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 512}},
    {death_calls_thread, 0, {}, {death_thread_state, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 0}},
    {death_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 256}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 512}},
    {death_calls_thread, 0, {}, {death_thread_state, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 256}},
    {death_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 256}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 512}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 768}},
    {death_calls_thread, 0, {}, {death_thread_state, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 512}},
    {death_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 256}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 512}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 768}},
    {death_calls_thread, 0, {}, {death_thread_state, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 256}},
    {death_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 256}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 512}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 768}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 1024}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 1280}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 1536}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 1792}},
    {death_calls_thread, 0, {}, {death_thread_state, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 0}},
    {death_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 256}},
    {death_calls_thread, 0, {}, {death_thread_state, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 0}},
    {death_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 256}},
    {death_calls_thread, 0, {}, {death_thread_state, 0}},
    {death_calls_lookup, 1, {{-2, 0}}, {death_labels, 0}},
    {death_calls_post, 4, {{-2, 0}, {-1, 4}, {-1, 0}, {-2, 0}}, {-1, 0}},
};

// End of reference cases twrmtqnkth.
// Reference cases, generated: set sryygtrrsy, 14 cases. Do not edit by hand.
enum MessagesBuffer : int8_t {
    messages_game,
    messages_root,
    messages_options,
    messages_screen,
    messages_lock,
    messages_ui,
    messages_font,
    messages_thread_state
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MessagesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MessagesCase {
    const char* name{};
    uint16_t game_write{};
    uint16_t game_read{};
    MessagesRef root_settings{};
    MessagesRef root_view{};
    uint8_t options_all{};
    int32_t options_limit{};
    int32_t screen_width{};
    MessagesRef ui_handler{};
    int32_t font_users{};
    int32_t font_advance{};
    MessagesRef display{};
    MessagesRef match_ptr{};
    MessagesRef copy_text{};
    /// Index into messages_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MessagesCase messages_cases[] = {
    {"off",
     0u,
     29u,
     {messages_options, 0},
     {messages_screen, 0},
     1u,
     0,
     640,
     {messages_font, 0},
     1,
     10,
     {messages_root, 0},
     {messages_game, 0},
     {-1, 197120},
     0,
     0},
    {"negative",
     1u,
     0u,
     {messages_options, 0},
     {messages_screen, 0},
     1u,
     -1,
     640,
     {messages_font, 0},
     1,
     10,
     {messages_root, 0},
     {messages_game, 0},
     {-1, 197120},
     0,
     5},
    {"empty",
     2u,
     2u,
     {messages_options, 0},
     {messages_screen, 0},
     1u,
     4,
     640,
     {messages_font, 0},
     1,
     10,
     {messages_root, 0},
     {messages_game, 0},
     {-1, 197120},
     5,
     5},
    {"cursor wrap",
     1u,
     29u,
     {messages_options, 0},
     {messages_screen, 0},
     2u,
     4,
     640,
     {messages_font, 0},
     1,
     10,
     {messages_root, 0},
     {messages_game, 0},
     {-1, 197120},
     10,
     24},
    {"second logo",
     0u,
     28u,
     {messages_options, 0},
     {messages_screen, 0},
     1u,
     2,
     640,
     {messages_font, 0},
     1,
     10,
     {messages_root, 0},
     {messages_game, 0},
     {-1, 197120},
     34,
     18},
    {"filtered",
     1u,
     28u,
     {messages_options, 0},
     {messages_screen, 0},
     0u,
     2,
     640,
     {messages_font, 0},
     1,
     10,
     {messages_root, 0},
     {messages_game, 0},
     {-1, 197120},
     52,
     12},
    {"only last",
     1u,
     29u,
     {messages_options, 0},
     {messages_screen, 0},
     0u,
     1,
     640,
     {messages_font, 0},
     1,
     10,
     {messages_root, 0},
     {messages_game, 0},
     {-1, 197120},
     64,
     11},
    {"hidden",
     1u,
     0u,
     {messages_options, 0},
     {messages_screen, 0},
     0u,
     1,
     640,
     {messages_font, 0},
     1,
     10,
     {messages_root, 0},
     {messages_game, 0},
     {-1, 197120},
     75,
     5},
    {"no text",
     2u,
     1u,
     {messages_options, 0},
     {messages_screen, 0},
     1u,
     1,
     640,
     {messages_font, 0},
     1,
     10,
     {messages_root, 0},
     {messages_game, 0},
     {-1, 197120},
     80,
     9},
    {"fit",
     1u,
     0u,
     {messages_options, 0},
     {messages_screen, 0},
     1u,
     1,
     169,
     {messages_font, 0},
     1,
     10,
     {messages_root, 0},
     {messages_game, 0},
     {-1, 197120},
     89,
     11},
    {"break",
     1u,
     0u,
     {messages_options, 0},
     {messages_screen, 0},
     1u,
     1,
     168,
     {messages_font, 0},
     1,
     10,
     {messages_root, 0},
     {messages_game, 0},
     {-1, 197120},
     100,
     14},
    {"sender break",
     1u,
     0u,
     {messages_options, 0},
     {messages_screen, 0},
     1u,
     1,
     189,
     {messages_font, 0},
     1,
     10,
     {messages_root, 0},
     {messages_game, 0},
     {-1, 197120},
     114,
     15},
    {"wrapped width",
     1u,
     0u,
     {messages_options, 0},
     {messages_screen, 0},
     1u,
     1,
     (-2147483647 - 1),
     {messages_font, 0},
     1,
     1073741760,
     {messages_root, 0},
     {messages_game, 0},
     {-1, 197120},
     129,
     14},
    {"bounded copy",
     1u,
     0u,
     {messages_options, 0},
     {messages_screen, 0},
     1u,
     1,
     1024,
     {messages_font, 0},
     1,
     10,
     {messages_root, 0},
     {messages_game, 0},
     {-1, 197120},
     143,
     11},
};

enum MessagesCalled : uint8_t {
    messages_calls_lock,
    messages_calls_acquire,
    messages_calls_measure,
    messages_calls_logo,
    messages_calls_copy,
    messages_calls_font_slot,
    messages_calls_thread,
    messages_calls_draw,
    messages_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MessagesCall {
    MessagesCalled called{};
    uint8_t argument_count{};
    MessagesRef arguments[6]{};
    MessagesRef result{};
};

inline constexpr MessagesCall messages_calls[] = {
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_acquire, 1, {{messages_lock, 0}}, {messages_ui, 0}},
    {messages_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_release, 1, {{messages_lock, 0}}, {-1, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_acquire, 1, {{messages_lock, 0}}, {messages_ui, 0}},
    {messages_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_release, 1, {{messages_lock, 0}}, {-1, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_acquire, 1, {{messages_lock, 0}}, {messages_ui, 0}},
    {messages_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {messages_calls_logo, 3, {{messages_game, 11668}, {-1, 10}, {-1, 20}}, {-1, 0}},
    {messages_calls_copy, 3, {{-2, 0}, {messages_game, 8910}, {-1, 298}}, {-1, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 5}},
    {messages_calls_draw,
     6,
     {{messages_ui, 0}, {-1, 31}, {-1, 23}, {-2, 0}, {-1, 5}, {-1, 512}},
     {-1, 0}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 7}},
    {messages_calls_draw,
     6,
     {{messages_ui, 0}, {-1, 31}, {-1, 41}, {-2, 0}, {-1, 7}, {-1, 512}},
     {-1, 0}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_copy, 3, {{-2, 0}, {messages_game, 36}, {-1, 298}}, {-1, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 3}},
    {messages_calls_draw,
     6,
     {{messages_ui, 0}, {-1, 10}, {-1, 59}, {-2, 0}, {-1, 3}, {-1, 512}},
     {-1, 0}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 4}},
    {messages_calls_draw,
     6,
     {{messages_ui, 0}, {-1, 10}, {-1, 77}, {-2, 0}, {-1, 4}, {-1, 512}},
     {-1, 0}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_release, 1, {{messages_lock, 0}}, {-1, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_acquire, 1, {{messages_lock, 0}}, {messages_ui, 0}},
    {messages_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {messages_calls_copy, 3, {{-2, 0}, {messages_game, 8604}, {-1, 298}}, {-1, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_draw,
     6,
     {{messages_ui, 0}, {-1, 10}, {-1, 23}, {-2, 0}, {-1, 2}, {-1, 512}},
     {-1, 0}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_logo, 3, {{messages_game, 9492}, {-1, 10}, {-1, 38}}, {-1, 0}},
    {messages_calls_copy, 3, {{-2, 0}, {messages_game, 8910}, {-1, 298}}, {-1, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_draw,
     6,
     {{messages_ui, 0}, {-1, 31}, {-1, 41}, {-2, 0}, {-1, 2}, {-1, 512}},
     {-1, 0}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_release, 1, {{messages_lock, 0}}, {-1, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_acquire, 1, {{messages_lock, 0}}, {messages_ui, 0}},
    {messages_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {messages_calls_logo, 3, {{messages_game, 11396}, {-1, 10}, {-1, 20}}, {-1, 0}},
    {messages_calls_copy, 3, {{-2, 0}, {messages_game, 8910}, {-1, 298}}, {-1, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_draw,
     6,
     {{messages_ui, 0}, {-1, 31}, {-1, 23}, {-2, 0}, {-1, 2}, {-1, 512}},
     {-1, 0}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_release, 1, {{messages_lock, 0}}, {-1, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_acquire, 1, {{messages_lock, 0}}, {messages_ui, 0}},
    {messages_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {messages_calls_copy, 3, {{-2, 0}, {messages_game, 36}, {-1, 298}}, {-1, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_draw,
     6,
     {{messages_ui, 0}, {-1, 10}, {-1, 23}, {-2, 0}, {-1, 2}, {-1, 512}},
     {-1, 0}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_release, 1, {{messages_lock, 0}}, {-1, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_acquire, 1, {{messages_lock, 0}}, {messages_ui, 0}},
    {messages_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_release, 1, {{messages_lock, 0}}, {-1, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_acquire, 1, {{messages_lock, 0}}, {messages_ui, 0}},
    {messages_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {messages_calls_logo, 3, {{messages_game, 9220}, {-1, 10}, {-1, 20}}, {-1, 0}},
    {messages_calls_copy, 3, {{-2, 0}, {messages_game, 342}, {-1, 298}}, {-1, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_release, 1, {{messages_lock, 0}}, {-1, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_acquire, 1, {{messages_lock, 0}}, {messages_ui, 0}},
    {messages_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {messages_calls_copy, 3, {{-2, 0}, {messages_game, 36}, {-1, 298}}, {-1, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_draw,
     6,
     {{messages_ui, 0}, {-1, 10}, {-1, 23}, {-2, 0}, {-1, 2}, {-1, 512}},
     {-1, 0}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_release, 1, {{messages_lock, 0}}, {-1, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_acquire, 1, {{messages_lock, 0}}, {messages_ui, 0}},
    {messages_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {messages_calls_copy, 3, {{-2, 0}, {messages_game, 36}, {-1, 298}}, {-1, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_draw,
     6,
     {{messages_ui, 0}, {-1, 10}, {-1, 23}, {-2, 0}, {-1, 2}, {-1, 512}},
     {-1, 0}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_draw,
     6,
     {{messages_ui, 0}, {-1, 10}, {-1, 41}, {-2, 0}, {-1, 2}, {-1, 512}},
     {-1, 0}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_release, 1, {{messages_lock, 0}}, {-1, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_acquire, 1, {{messages_lock, 0}}, {messages_ui, 0}},
    {messages_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {messages_calls_logo, 3, {{messages_game, 11124}, {-1, 10}, {-1, 20}}, {-1, 0}},
    {messages_calls_copy, 3, {{-2, 0}, {messages_game, 36}, {-1, 298}}, {-1, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_draw,
     6,
     {{messages_ui, 0}, {-1, 31}, {-1, 23}, {-2, 0}, {-1, 2}, {-1, 512}},
     {-1, 0}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_draw,
     6,
     {{messages_ui, 0}, {-1, 31}, {-1, 41}, {-2, 0}, {-1, 2}, {-1, 512}},
     {-1, 0}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_release, 1, {{messages_lock, 0}}, {-1, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_acquire, 1, {{messages_lock, 0}}, {messages_ui, 0}},
    {messages_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {messages_calls_copy, 3, {{-2, 0}, {messages_game, 36}, {-1, 298}}, {-1, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_draw,
     6,
     {{messages_ui, 0}, {-1, 10}, {-1, 23}, {-2, 0}, {-1, 2}, {-1, 512}},
     {-1, 0}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_draw,
     6,
     {{messages_ui, 0}, {-1, 10}, {-1, 41}, {-2, 0}, {-1, 2}, {-1, 512}},
     {-1, 0}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_release, 1, {{messages_lock, 0}}, {-1, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_acquire, 1, {{messages_lock, 0}}, {messages_ui, 0}},
    {messages_calls_measure, 4, {{-1, 4294967295}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {messages_calls_copy, 3, {{-2, 0}, {messages_game, 36}, {-1, 298}}, {-1, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_font_slot, 0, {}, {-1, 2}},
    {messages_calls_draw,
     6,
     {{messages_ui, 0}, {-1, 10}, {-1, 23}, {-2, 0}, {-1, 2}, {-1, 512}},
     {-1, 0}},
    {messages_calls_thread, 0, {}, {messages_thread_state, 0}},
    {messages_calls_lock, 0, {}, {messages_lock, 0}},
    {messages_calls_release, 1, {{messages_lock, 0}}, {-1, 0}},
};

// End of reference cases sryygtrrsy.

// Names, message text and the strings passed to the display and console.
struct RingCase {
    std::string text;

    struct Sender {
        int8_t seat{};
        uint8_t tag{};
    };

    std::vector<Sender> entries;
    std::vector<std::string> lines;
};

const RingCase rings[] = {
    {"A", {{1, 8}}, {}},
    {"A", {{2, 8}}, {}},
    {"", {}, {}},
    {"\nA\n\nB\n", {{9, 2}, {10, 4}}, {"A", "B", "A", "B"}},
    {"A", {{10, 8}, {1, 4}}, {"A", "A"}},
    {"AB", {{2, 8}, {8, 184}, {0, 9}}, {"AB"}},
    {"B", {{1, 8}, {10, 8}}, {"B"}},
    {"B", {{2, 4}}, {}},
    {"\n\n", {{0, 7}}, {}},
    {"A A", {{10, 8}}, {"A A"}},
    {"A A", {{10, 8}}, {"A", "A"}},
    {"A A", {{7, 8}}, {"A", "A"}},
    {"A A", {{10, 8}}, {"A", "A"}},
    {std::string(298, 'B'), {{10, 8}}, {std::string(297, 'B')}},
};

struct NoticeCase {
    const char* name{};
    std::vector<std::string> labels;
    std::vector<std::string> keys;
    std::string line;
};

const NoticeCase notices[] = {
    {"Sky", {"DEATH1"}, {"DEATH1", "DEATH1"}, "DEATH1"},
    {"Red", {"%s lost", "DEATH2"}, {"DEATH1", "DEATH2", "DEATH1"}, "Red lost"},
    {"Ve%ra",
     {"%s lost", "%s fell (100%%)", "DEATH3"},
     {"DEATH1", "DEATH2", "DEATH3", "DEATH1"},
     "Ve%ra lost"},
    {"Moss",
     {"%s lost", "%s fell (100%%)", "DEATH3"},
     {"DEATH1", "DEATH2", "DEATH3", "DEATH2"},
     "Moss fell (100%)"},
    {"Pine",
     {"%s lost", "%s fell (100%%)", "Out: %s", "DEATH4"},
     {"DEATH1", "DEATH2", "DEATH3", "DEATH4", "DEATH3"},
     "Out: Pine"},
    {"Nix",
     {"%s lost", "%s fell (100%%)", "Out: %s", "DEATH4"},
     {"DEATH1", "DEATH2", "DEATH3", "DEATH4", "DEATH2"},
     "Nix fell (100%)"},
    {"Elm",
     {"%s lost",
      "%s fell (100%%)",
      "Out: %s",
      "Four %s",
      "Five %s",
      "Six %s",
      "Seven %s",
      "DEATH8"},
     {"DEATH1", "DEATH2", "DEATH3", "DEATH4", "DEATH5", "DEATH6", "DEATH7", "DEATH8", "DEATH1"},
     "Elm lost"},
    {"Fox",
     {"%s" + std::string(252, '!'), "DEATH2"},
     {"DEATH1", "DEATH2", "DEATH1"},
     "Fox" + std::string(252, '!')},
    {"Cherry", {"[%-5.3s]", "DEATH2"}, {"DEATH1", "DEATH2", "DEATH1"}, "[Che  ]"},
};

struct Display {
    KingdomsGame game{};
    KingdomsUi ui{};
    KingdomsFontHandler font{};
    KingdomsTextHandler texts{};
    ui::gui::TextHooks text_hooks{};
    ui::text::fonts::FontHostStore store{};
    ui::text::startup::StartupHooks glyphs{};
    std::span<const MessagesCall> calls{};
    std::vector<std::string> lines;

    const MessagesCall& take(MessagesCalled expected) {
        // Copying and tokenizing happen locally. Check the copy through the
        // drawn lines and the unchanged ring, including a full text field.
        while (!calls.empty() && (calls.front().called == messages_calls_copy ||
                                  calls.front().called == messages_calls_thread))
            calls = calls.subspan(1);
        if (calls.empty()) {
            OA_CHECK(false);
            std::exit(EXIT_FAILURE);
        }
        const auto& call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == expected);
        return call;
    }
};

oa_ref32 get_lock(void* context) {
    const auto& call = static_cast<Display*>(context)->take(messages_calls_lock);
    return static_cast<oa_ref32>(call.result.buffer);
}

MessageDisplay acquire(void* context, oa_ref32 lock) {
    auto& d = *static_cast<Display*>(context);
    const auto& call = d.take(messages_calls_acquire);
    OA_CHECK(lock == static_cast<oa_ref32>(call.arguments[0].buffer));
    OA_CHECK(call.result.buffer == messages_ui);
    return {d.ui, d.font, d.store, d.glyphs, d.text_hooks, &d.texts};
}

void release(void* context, oa_ref32 lock) {
    const auto& call = static_cast<Display*>(context)->take(messages_calls_release);
    OA_CHECK(lock == static_cast<oa_ref32>(call.arguments[0].buffer));
}

const KingdomsFontHandler* resolve_font(void* context, const KingdomsTextHandler& handler) {
    auto& display = *static_cast<Display*>(context);
    OA_CHECK(&handler == &display.texts);
    return &display.font;
}

void measure(
    void* context,
    const KingdomsFontHandler* handler,
    int32_t* width,
    int32_t* height,
    int32_t font,
    const char* text
) {
    OA_CHECK(handler == &static_cast<Display*>(context)->font);
    const auto& call = static_cast<Display*>(context)->take(messages_calls_measure);
    OA_CHECK(static_cast<uint32_t>(font) == call.arguments[0].offset);
    OA_CHECK(std::string(text) == "Ig");
    *width = 11;
    *height = 15;
}

void logo(void* context, const KingdomsPlayer& player, int32_t x, int32_t y) {
    auto& d = *static_cast<Display*>(context);
    const auto& call = d.take(messages_calls_logo);
    const auto seat = &player - d.game.players;
    OA_CHECK(call.arguments[0].buffer == messages_game);
    OA_CHECK(
        static_cast<int64_t>(offsetof(KingdomsGame, players)) +
            seat * static_cast<int64_t>(sizeof(KingdomsPlayer)) ==
        call.arguments[0].offset
    );
    OA_CHECK(x == call.arguments[1].offset);
    OA_CHECK(y == call.arguments[2].offset);
}

int32_t font_slot(void* context) {
    auto& d = *static_cast<Display*>(context);
    return static_cast<int32_t>(d.take(messages_calls_font_slot).result.offset);
}

void draw(
    void* context,
    uint32_t font,
    int32_t x,
    int32_t y,
    int32_t slot,
    const char* text,
    int32_t limit
) {
    auto& d = *static_cast<Display*>(context);
    const auto& call = d.take(messages_calls_draw);
    OA_CHECK(call.arguments[0].buffer == messages_ui);
    OA_CHECK(font == messages_font);
    OA_CHECK(x == call.arguments[1].offset);
    OA_CHECK(y == call.arguments[2].offset);
    OA_CHECK(slot == call.arguments[4].offset);
    OA_CHECK(limit == call.arguments[5].offset);
    d.lines.emplace_back(text);
}

void check_display(const MessagesCase& c, const RingCase& ring) {
    Display d{};
    d.calls = std::span(messages_calls).subspan(c.first_call, c.call_count);
    d.ui.font_handler = static_cast<oa_ref32>(c.ui_handler.buffer);
    d.glyphs.context = &d;
    d.glyphs.draw_glyphs = draw;
    auto& slot = ui::text::fonts::font_words(d.font).slots[2];
    slot.references = c.font_users;
    slot.glyphs['A'].width = c.font_advance;
    d.game.ring_read = c.game_read;
    d.game.ring_write = c.game_write;
    size_t index = c.game_read;
    for (const auto& sender : ring.entries) {
        auto& entry = d.game.messages[index];
        entry.seat = sender.seat;
        entry.tag = sender.tag;
        std::memcpy(entry.text, ring.text.data(), ring.text.size());
        index = (index + 1) % 30;
    }
    const auto before = d.game;
    d.text_hooks.context = &d;
    d.text_hooks.font_handler = resolve_font;
    d.text_hooks.measure_text = measure;
    ui_hud_draw_messages(
        d.game,
        c.options_limit,
        c.options_all != 0,
        c.screen_width,
        {&d, get_lock, acquire, release, logo, font_slot}
    );
    OA_CHECK(d.calls.empty());
    OA_CHECK(d.lines == ring.lines);
    OA_CHECK(std::memcmp(&d.game, &before, sizeof before) == 0);
}

struct Notices {
    const NoticeCase& notice;
    std::span<const DeathCall> calls;
    uint32_t seed{};
    uint32_t after{};
    uint8_t sender{};
    std::vector<std::string> keys;
    std::string line;
};

const char* lookup(void* context, const char* key) {
    auto& state = *static_cast<Notices*>(context);
    if (!state.calls.empty() && state.calls.front().called == death_calls_thread) {
        OA_CHECK(state.seed == state.after);
        state.calls = state.calls.subspan(1);
    }
    state.keys.emplace_back(key);
    if (state.calls.empty() || state.calls.front().called != death_calls_lookup) {
        OA_CHECK(false);
        std::exit(EXIT_FAILURE);
    }
    const auto result = state.calls.front().result;
    state.calls = state.calls.subspan(1);
    OA_CHECK(result.buffer == death_labels);
    return state.notice.labels.at(static_cast<size_t>(result.offset) / 256).c_str();
}

void post(void* context, const char* line, uint8_t kind, uint16_t code, uint8_t seat) {
    auto& state = *static_cast<Notices*>(context);
    if (state.calls.empty()) {
        OA_CHECK(false);
        return;
    }
    const auto& call = state.calls.front();
    state.calls = state.calls.subspan(1);
    OA_CHECK(call.called == death_calls_post);
    OA_CHECK(kind == call.arguments[1].offset);
    OA_CHECK(code == call.arguments[2].offset);
    OA_CHECK(seat == state.sender);
    state.line = line;
}

void check_notice(const DeathCase& c, const NoticeCase& notice) {
    KingdomsPlayer player{};
    std::memcpy(player.name, notice.name, std::strlen(notice.name));
    player.index = c.player_index;
    Notices state{
        notice,
        std::span(death_calls).subspan(c.first_call, c.call_count),
        c.thread_state_seed,
        c.thread_state_seed,
        c.player_index,
        {},
        {}
    };
    for (const auto& change : std::span(death_changes).subspan(c.first_change, c.change_count)) {
        OA_CHECK(change.buffer == death_thread_state);
        const uint32_t shift = (change.offset - 20) * 8;
        state.after = (state.after & ~(0xffu << shift)) | (uint32_t{change.value} << shift);
    }
    ui_hud_post_death_text(player, state.seed, {&state, lookup, post});
    OA_CHECK(state.seed == state.after);
    OA_CHECK(state.calls.empty());
    OA_CHECK(state.keys == notice.keys);
    OA_CHECK(state.line == notice.line);
}

// A malformed language entry must never read a second argument.
void check_extra_placeholder() {
    KingdomsPlayer player{};
    std::memcpy(player.name, "Bee", 4);
    std::string posted;
    DeathTextHooks hooks{};
    hooks.context = &posted;
    hooks.lookup = [](void*, const char* key) {
        return std::string_view(key) == "DEATH1" ? "%s and %s" : key;
    };
    hooks.post = [](void* context, const char* text, uint8_t, uint16_t, uint8_t) {
        *static_cast<std::string*>(context) = text;
    };
    uint32_t seed = 1;
    ui_hud_post_death_text(player, seed, hooks);
    OA_CHECK(posted == "%s and %s");
}

} // namespace

int main() {
    const auto names = not_implemented_messages();
    OA_CHECK(names.size() == 1 && names.front() == "ui_hud_query_desktop_slot");
    static_assert(std::size(rings) == std::size(messages_cases));
    for (size_t i = 0; i < std::size(rings); ++i)
        check_display(messages_cases[i], rings[i]);
    static_assert(std::size(notices) == std::size(death_cases));
    for (size_t i = 0; i < std::size(notices); ++i)
        check_notice(death_cases[i], notices[i]);
    check_extra_placeholder();
    return oa::test::check_exit_status();
}
