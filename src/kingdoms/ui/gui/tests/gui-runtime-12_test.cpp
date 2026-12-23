// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Chat, battle and locator lists, and the slider a list adds.
#include "oa/kingdoms/ui/gui/room_lists.hpp"

#include "oa/test/check.hpp"

#if OA_GUI_TOOLKIT_TESTS
#include "oa/boneyards/toolkit.hpp"
#endif

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <iterator>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

// Reference cases, generated: set gpnwjwwjvz, 8 cases. Do not edit by hand.
enum DialogClassNameBuffer : int8_t { dialog_class_name_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DialogClassNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DialogClassNameCase {
    const char* name{};
    DialogClassNameRef class_name{};
    uint32_t result{};
};

inline constexpr DialogClassNameCase dialog_class_name_cases[] = {
    {"exact", {dialog_class_name_text, 0}, 1u},
    {"longer", {dialog_class_name_text, 0}, 4294967040u},
    {"shorter", {dialog_class_name_text, 0}, 0u},
    {"lower", {dialog_class_name_text, 0}, 4294967040u},
    {"empty", {dialog_class_name_text, 0}, 0u},
    {"after", {dialog_class_name_text, 0}, 4294967040u},
    {"before", {dialog_class_name_text, 0}, 0u},
    {"absent", {-1, 0}, 0u},
};
// End of reference cases gpnwjwwjvz.

// Reference cases, generated: set mtkwysggqh, 4 cases. Do not edit by hand.
enum AddSliderChildBuffer : int8_t {
    add_slider_child_parent,
    add_slider_child_parent_calls,
    add_slider_child_slider,
    add_slider_child_slider_calls
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AddSliderChildRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AddSliderChildCase {
    const char* name{};
    uint32_t label{};
    AddSliderChildRef list{};
    AddSliderChildRef parent_calls{};
    int32_t parent_left{};
    int32_t parent_top{};
    int32_t parent_width{};
    int32_t parent_limit{};
    int32_t parent_count{};
    uint32_t parent_calls_range{};
    AddSliderChildRef slider_calls{};
    uint32_t slider_calls_bind{};
    /// Index into add_slider_child_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into add_slider_child_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AddSliderChildCase add_slider_child_cases[] = {
    {"room to grow",
     7u,
     {add_slider_child_parent, 0},
     {add_slider_child_parent_calls, 0},
     11,
     22,
     33,
     10,
     3,
     12194064u,
     {add_slider_child_slider_calls, 0},
     15642640u,
     0,
     1,
     0,
     7},
    {"already full",
     7u,
     {add_slider_child_parent, 0},
     {add_slider_child_parent_calls, 0},
     11,
     22,
     33,
     3,
     3,
     12194064u,
     {add_slider_child_slider_calls, 0},
     15642640u,
     1,
     0,
     7,
     7},
    {"empty list",
     9u,
     {add_slider_child_parent, 0},
     {add_slider_child_parent_calls, 0},
     -4,
     0,
     100,
     5,
     0,
     12194064u,
     {add_slider_child_slider_calls, 0},
     15642640u,
     1,
     1,
     14,
     7},
    {"negative count",
     1u,
     {add_slider_child_parent, 0},
     {add_slider_child_parent_calls, 0},
     1,
     2,
     3,
     8,
     -1,
     12194064u,
     {add_slider_child_slider_calls, 0},
     15642640u,
     2,
     4,
     21,
     7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AddSliderChildChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AddSliderChildChange add_slider_child_changes[] = {
    {add_slider_child_parent, 125, 0x04},
    {add_slider_child_parent, 125, 0x01},
    {add_slider_child_parent, 125, 0x00},
    {add_slider_child_parent, 126, 0x00},
    {add_slider_child_parent, 127, 0x00},
    {add_slider_child_parent, 128, 0x00},
};

enum AddSliderChildCalled : uint8_t {
    add_slider_child_calls_allocate,
    add_slider_child_calls_construct,
    add_slider_child_calls_place,
    add_slider_child_calls_bind,
    add_slider_child_calls_attach,
    add_slider_child_calls_set_range,
    add_slider_child_calls_clamp
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AddSliderChildCall {
    AddSliderChildCalled called{};
    uint8_t argument_count{};
    AddSliderChildRef arguments[7]{};
    AddSliderChildRef result{};
};

inline constexpr AddSliderChildCall add_slider_child_calls[] = {
    {add_slider_child_calls_allocate, 1, {{-1, 121}}, {add_slider_child_slider, 0}},
    {add_slider_child_calls_construct,
     1,
     {{add_slider_child_slider, 0}},
     {add_slider_child_slider, 0}},
    {add_slider_child_calls_place,
     7,
     {{add_slider_child_slider, 0}, {-1, 11}, {-1, 22}, {-1, 33}, {-1, 20}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {add_slider_child_calls_bind, 3, {{add_slider_child_slider, 0}, {-1, 7}, {-1, 1}}, {-1, 0}},
    {add_slider_child_calls_attach,
     2,
     {{add_slider_child_parent, 0}, {add_slider_child_slider, 0}},
     {-1, 0}},
    {add_slider_child_calls_set_range, 2, {{add_slider_child_parent, 0}, {-1, 3}}, {-1, 0}},
    {add_slider_child_calls_clamp, 1, {{add_slider_child_parent, 0}}, {-1, 0}},
    {add_slider_child_calls_allocate, 1, {{-1, 121}}, {add_slider_child_slider, 0}},
    {add_slider_child_calls_construct,
     1,
     {{add_slider_child_slider, 0}},
     {add_slider_child_slider, 0}},
    {add_slider_child_calls_place,
     7,
     {{add_slider_child_slider, 0}, {-1, 11}, {-1, 22}, {-1, 33}, {-1, 20}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {add_slider_child_calls_bind, 3, {{add_slider_child_slider, 0}, {-1, 7}, {-1, 1}}, {-1, 0}},
    {add_slider_child_calls_attach,
     2,
     {{add_slider_child_parent, 0}, {add_slider_child_slider, 0}},
     {-1, 0}},
    {add_slider_child_calls_set_range, 2, {{add_slider_child_parent, 0}, {-1, 2}}, {-1, 0}},
    {add_slider_child_calls_clamp, 1, {{add_slider_child_parent, 0}}, {-1, 0}},
    {add_slider_child_calls_allocate, 1, {{-1, 121}}, {add_slider_child_slider, 0}},
    {add_slider_child_calls_construct,
     1,
     {{add_slider_child_slider, 0}},
     {add_slider_child_slider, 0}},
    {add_slider_child_calls_place,
     7,
     {{add_slider_child_slider, 0},
      {-1, 4294967292},
      {-1, 0},
      {-1, 100},
      {-1, 20},
      {-1, 0},
      {-1, 0}},
     {-1, 0}},
    {add_slider_child_calls_bind, 3, {{add_slider_child_slider, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {add_slider_child_calls_attach,
     2,
     {{add_slider_child_parent, 0}, {add_slider_child_slider, 0}},
     {-1, 0}},
    {add_slider_child_calls_set_range, 2, {{add_slider_child_parent, 0}, {-1, 0}}, {-1, 0}},
    {add_slider_child_calls_clamp, 1, {{add_slider_child_parent, 0}}, {-1, 0}},
    {add_slider_child_calls_allocate, 1, {{-1, 121}}, {add_slider_child_slider, 0}},
    {add_slider_child_calls_construct,
     1,
     {{add_slider_child_slider, 0}},
     {add_slider_child_slider, 0}},
    {add_slider_child_calls_place,
     7,
     {{add_slider_child_slider, 0}, {-1, 1}, {-1, 2}, {-1, 3}, {-1, 20}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {add_slider_child_calls_bind, 3, {{add_slider_child_slider, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {add_slider_child_calls_attach,
     2,
     {{add_slider_child_parent, 0}, {add_slider_child_slider, 0}},
     {-1, 0}},
    {add_slider_child_calls_set_range,
     2,
     {{add_slider_child_parent, 0}, {-1, 4294967295}},
     {-1, 0}},
    {add_slider_child_calls_clamp, 1, {{add_slider_child_parent, 0}}, {-1, 0}},
};
// End of reference cases mtkwysggqh.

// Reference cases, generated: set qypmjxyxvj, 1 case. Do not edit by hand.
enum LoadChatRoomListBuffer : int8_t {
    load_chat_room_list_window,
    load_chat_room_list_slots,
    load_chat_room_list_origin
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadChatRoomListRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadChatRoomListCase {
    const char* name{};
    LoadChatRoomListRef self{};
    LoadChatRoomListRef source{};
    LoadChatRoomListRef window_calls{};
    uint32_t slots_load{};
    /// Index into load_chat_room_list_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadChatRoomListCase load_chat_room_list_cases[] = {
    {"ordinary",
     {load_chat_room_list_window, 0},
     {load_chat_room_list_origin, 0},
     {load_chat_room_list_slots, 0},
     15724560u,
     0,
     8},
};

enum LoadChatRoomListCalled : uint8_t {
    load_chat_room_list_calls_init_ios,
    load_chat_room_list_calls_init_buffer,
    load_chat_room_list_calls_init_string,
    load_chat_room_list_calls_write_source,
    load_chat_room_list_calls_read_integer,
    load_chat_room_list_calls_load_stream,
    load_chat_room_list_calls_release_buffer,
    load_chat_room_list_calls_release_stream
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadChatRoomListCall {
    LoadChatRoomListCalled called{};
    uint8_t argument_count{};
    LoadChatRoomListRef arguments[5]{};
    LoadChatRoomListRef result{};
};

inline constexpr LoadChatRoomListCall load_chat_room_list_calls[] = {
    {load_chat_room_list_calls_init_ios, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {load_chat_room_list_calls_init_buffer, 1, {{-2, 0}}, {-1, 0}},
    {load_chat_room_list_calls_init_string,
     5,
     {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {load_chat_room_list_calls_write_source,
     2,
     {{-2, 0}, {load_chat_room_list_origin, 0}},
     {-1, 0}},
    {load_chat_room_list_calls_read_integer, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {load_chat_room_list_calls_load_stream, 2, {{load_chat_room_list_window, 0}, {-2, 0}}, {-1, 0}},
    {load_chat_room_list_calls_release_buffer, 1, {{-2, 0}}, {-1, 0}},
    {load_chat_room_list_calls_release_stream, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases qypmjxyxvj.

// Reference cases, generated: set jhhvzsryvt, 1 case. Do not edit by hand.
enum LoadBattleListBuffer : int8_t {
    load_battle_list_window,
    load_battle_list_slots,
    load_battle_list_origin
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadBattleListRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadBattleListCase {
    const char* name{};
    LoadBattleListRef self{};
    LoadBattleListRef source{};
    LoadBattleListRef window_calls{};
    uint32_t slots_load{};
    /// Index into load_battle_list_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadBattleListCase load_battle_list_cases[] = {
    {"ordinary",
     {load_battle_list_window, 0},
     {load_battle_list_origin, 0},
     {load_battle_list_slots, 0},
     15724560u,
     0,
     8},
};

enum LoadBattleListCalled : uint8_t {
    load_battle_list_calls_init_ios,
    load_battle_list_calls_init_buffer,
    load_battle_list_calls_init_string,
    load_battle_list_calls_write_source,
    load_battle_list_calls_read_integer,
    load_battle_list_calls_load_stream,
    load_battle_list_calls_release_buffer,
    load_battle_list_calls_release_stream
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadBattleListCall {
    LoadBattleListCalled called{};
    uint8_t argument_count{};
    LoadBattleListRef arguments[5]{};
    LoadBattleListRef result{};
};

inline constexpr LoadBattleListCall load_battle_list_calls[] = {
    {load_battle_list_calls_init_ios, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {load_battle_list_calls_init_buffer, 1, {{-2, 0}}, {-1, 0}},
    {load_battle_list_calls_init_string, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {load_battle_list_calls_write_source, 2, {{-2, 0}, {load_battle_list_origin, 0}}, {-1, 0}},
    {load_battle_list_calls_read_integer, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {load_battle_list_calls_load_stream, 2, {{load_battle_list_window, 0}, {-2, 0}}, {-1, 0}},
    {load_battle_list_calls_release_buffer, 1, {{-2, 0}}, {-1, 0}},
    {load_battle_list_calls_release_stream, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases jhhvzsryvt.

// Reference cases, generated: set jsrznzkpsg, 1 case. Do not edit by hand.
enum LoadLocatorListBuffer : int8_t {
    load_locator_list_window,
    load_locator_list_slots,
    load_locator_list_origin
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadLocatorListRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadLocatorListCase {
    const char* name{};
    LoadLocatorListRef self{};
    LoadLocatorListRef source{};
    LoadLocatorListRef window_calls{};
    uint32_t slots_load{};
    /// Index into load_locator_list_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadLocatorListCase load_locator_list_cases[] = {
    {"ordinary",
     {load_locator_list_window, 0},
     {load_locator_list_origin, 0},
     {load_locator_list_slots, 0},
     15724560u,
     0,
     8},
};

enum LoadLocatorListCalled : uint8_t {
    load_locator_list_calls_init_ios,
    load_locator_list_calls_init_buffer,
    load_locator_list_calls_init_string,
    load_locator_list_calls_write_source,
    load_locator_list_calls_read_integer,
    load_locator_list_calls_load_stream,
    load_locator_list_calls_release_buffer,
    load_locator_list_calls_release_stream
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadLocatorListCall {
    LoadLocatorListCalled called{};
    uint8_t argument_count{};
    LoadLocatorListRef arguments[5]{};
    LoadLocatorListRef result{};
};

inline constexpr LoadLocatorListCall load_locator_list_calls[] = {
    {load_locator_list_calls_init_ios, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {load_locator_list_calls_init_buffer, 1, {{-2, 0}}, {-1, 0}},
    {load_locator_list_calls_init_string,
     5,
     {{-2, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {load_locator_list_calls_write_source, 2, {{-2, 0}, {load_locator_list_origin, 0}}, {-1, 0}},
    {load_locator_list_calls_read_integer, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {load_locator_list_calls_load_stream, 2, {{load_locator_list_window, 0}, {-2, 0}}, {-1, 0}},
    {load_locator_list_calls_release_buffer, 1, {{-2, 0}}, {-1, 0}},
    {load_locator_list_calls_release_stream, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases jsrznzkpsg.

// Reference cases, generated: set pyxznmyksq, 1 case. Do not edit by hand.
enum WriteControlStreamBuffer : int8_t {
    write_control_stream_stream,
    write_control_stream_stream_calls,
    write_control_stream_origin,
    write_control_stream_origin_calls
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteControlStreamRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WriteControlStreamCase {
    const char* name{};
    WriteControlStreamRef out{};
    WriteControlStreamRef source{};
    WriteControlStreamRef stream_calls{};
    uint32_t stream_calls_adjust{};
    WriteControlStreamRef origin_calls{};
    uint32_t origin_calls_write_record{};
    uint32_t origin_calls_type_code{};
    uint32_t result{};
    /// Index into write_control_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WriteControlStreamCase write_control_stream_cases[] = {
    {"fresh stream",
     {write_control_stream_stream, 0},
     {write_control_stream_origin, 0},
     {write_control_stream_stream_calls, 0},
     0u,
     {write_control_stream_origin_calls, 0},
     10330128u,
     11983888u,
     939528192u,
     0,
     3},
};

enum WriteControlStreamCalled : uint8_t {
    write_control_stream_calls_write_integer,
    write_control_stream_calls_write_space,
    write_control_stream_calls_write_record
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WriteControlStreamCall {
    WriteControlStreamCalled called{};
    uint8_t argument_count{};
    WriteControlStreamRef arguments[2]{};
    WriteControlStreamRef result{};
};

inline constexpr WriteControlStreamCall write_control_stream_calls[] = {
    {write_control_stream_calls_write_integer,
     2,
     {{write_control_stream_stream, 0}, {-1, 19}},
     {-1, 0}},
    {write_control_stream_calls_write_space, 2, {{-1, 0}, {-1, 32}}, {-1, 0}},
    {write_control_stream_calls_write_record,
     2,
     {{write_control_stream_origin, 0}, {write_control_stream_stream, 0}},
     {-1, 0}},
};
// End of reference cases pyxznmyksq.

struct Seen {
    const void* first{};
    const void* second{};
    int32_t numbers[6]{};
    uint8_t number_count{};
};

constexpr uint32_t seen_limit = 8;

struct SeenLog {
    Seen items[seen_limit]{};
    uint32_t count{};
};

void push_seen(SeenLog& log, Seen seen) {
    if (log.count == seen_limit) {
        return;
    }
    log.items[log.count] = seen;
    log.count += 1u;
}

Seen number_seen(const void* object, std::initializer_list<int32_t> numbers) {
    Seen seen{};
    seen.first = object;
    uint8_t count = 0;
    for (const int32_t number : numbers) {
        seen.numbers[count] = number;
        count += 1u;
    }
    seen.number_count = count;
    return seen;
}

struct LoadState {
    SeenLog log{};
    int32_t type_result{};
    char prefix[8]{};
    uint32_t prefix_size{};
    uint32_t load_position{};
    char load_byte{};
};

LoadState* load_state(void* context) {
    return static_cast<LoadState*>(context);
}

int32_t type_code(void* context, const KingdomsWindow& source) {
    LoadState& state = *load_state(context);
    push_seen(state.log, number_seen(&source, {}));
    return state.type_result;
}

void write_record(void* context, const KingdomsWindow& source, ControlText& text) {
    LoadState& state = *load_state(context);
    state.prefix_size = text.size < 8u ? text.size : 8u;
    for (uint32_t i = 0; i < state.prefix_size; ++i) {
        state.prefix[i] = text.bytes[i];
    }
    push_seen(state.log, number_seen(&source, {}));
}

void load_record(void* context, KingdomsWindow& destination, ControlText& text) {
    LoadState& state = *load_state(context);
    state.load_position = text.position;
    state.load_byte = text.position < text.size ? text.bytes[text.position] : '\0';
    push_seen(state.log, number_seen(&destination, {int32_t(text.position)}));
}

RoomListHooks load_hooks(LoadState& state) {
    RoomListHooks hooks{};
    hooks.context = &state;
    hooks.type_code = type_code;
    hooks.write_record = write_record;
    hooks.load_record = load_record;
    return hooks;
}

void check_plain(int8_t buffer, int64_t offset, int64_t expected) {
    if (buffer == -1) {
        OA_CHECK(offset == expected);
    }
}

void check_load_case(
    const KingdomsWindow& window,
    const KingdomsWindow& source,
    const LoadState& state,
    uint32_t call_count,
    int64_t space_argument,
    int64_t written_integer
) {
    OA_CHECK(call_count == 8u);
    OA_CHECK(state.log.count == 3u);
    OA_CHECK(state.log.items[0].first == &source);
    OA_CHECK(state.log.items[0].number_count == 0u);
    OA_CHECK(written_integer == 19);
    OA_CHECK(space_argument == 32);
    OA_CHECK(state.prefix_size == 3u);
    OA_CHECK(state.prefix[0] == '1');
    OA_CHECK(state.prefix[1] == '9');
    OA_CHECK(uint8_t(state.prefix[2]) == 32u);
    OA_CHECK(state.log.items[1].first == &source);
    OA_CHECK(state.log.items[2].first == &window);
    OA_CHECK(state.load_position == 2u);
    OA_CHECK(uint8_t(state.load_byte) == 32u);
}

struct SliderState {
    KingdomsStatic storage{};
    SeenLog log{};
    bool constructed{};
};

SliderState* slider_state(void* context) {
    return static_cast<SliderState*>(context);
}

KingdomsStatic* allocate_slider(void* context, uint32_t bytes) {
    SliderState& state = *slider_state(context);
    push_seen(state.log, number_seen(nullptr, {int32_t(bytes)}));
    return &state.storage;
}

KingdomsStatic* construct_slider(void* context, KingdomsStatic& slider) {
    SliderState& state = *slider_state(context);
    state.constructed = true;
    push_seen(state.log, number_seen(&slider, {}));
    return &slider;
}

void place_slider(
    void* context,
    KingdomsStatic* slider,
    int32_t left,
    int32_t top,
    int32_t width,
    int32_t height,
    int32_t parent,
    uint8_t enabled
) {
    SliderState& state = *slider_state(context);
    push_seen(state.log, number_seen(slider, {left, top, width, height, parent, int32_t(enabled)}));
}

void bind_slider(void* context, KingdomsStatic& slider, uint32_t label, int32_t mode) {
    SliderState& state = *slider_state(context);
    push_seen(state.log, number_seen(&slider, {int32_t(label), mode}));
}

void set_slider_range(void* context, KingdomsListBox& list, int32_t index) {
    SliderState& state = *slider_state(context);
    push_seen(state.log, number_seen(&list, {index}));
}

void clamp_slider(void* context, KingdomsListBox& list) {
    SliderState& state = *slider_state(context);
    push_seen(state.log, number_seen(&list, {}));
}

void apply_case_changes(KingdomsListBox& list, const AddSliderChildCase& row) {
    const uint32_t count_at = uint32_t(offsetof(KingdomsListBox, item_count));
    OA_CHECK(count_at == 125u);
    uint8_t bytes[4] = {};
    std::memcpy(bytes, &list.item_count, sizeof bytes);
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const AddSliderChildChange& change = add_slider_child_changes[row.first_change + i];
        OA_CHECK(change.buffer == add_slider_child_parent);
        OA_CHECK(change.offset >= count_at && change.offset < count_at + 4u);
        bytes[change.offset - count_at] = change.value;
    }
    std::memcpy(&list.item_count, bytes, sizeof bytes);
}

void check_slider_calls(const SliderState& state, const AddSliderChildCase& row) {
    OA_CHECK(row.call_count == 7u);
    OA_CHECK(state.log.count == 7u);
    OA_CHECK(state.constructed);
    for (uint32_t i = 0; i < row.call_count; ++i) {
        const AddSliderChildCall& call = add_slider_child_calls[row.first_call + i];
        const Seen& seen = state.log.items[i];
        OA_CHECK(uint8_t(call.called) == uint8_t(i));
        if (call.called == add_slider_child_calls_allocate) {
            OA_CHECK(call.argument_count == 1u);
            OA_CHECK(call.arguments[0].buffer == -1);
            OA_CHECK(seen.numbers[0] == int32_t(call.arguments[0].offset));
            OA_CHECK(seen.numbers[0] == 121);
        } else if (call.called == add_slider_child_calls_place) {
            OA_CHECK(call.argument_count == 7u);
            OA_CHECK(seen.number_count == 6u);
            OA_CHECK(uint32_t(seen.numbers[0]) == uint32_t(call.arguments[1].offset));
            OA_CHECK(uint32_t(seen.numbers[1]) == uint32_t(call.arguments[2].offset));
            OA_CHECK(uint32_t(seen.numbers[2]) == uint32_t(call.arguments[3].offset));
            OA_CHECK(uint32_t(seen.numbers[3]) == uint32_t(call.arguments[4].offset));
            OA_CHECK(uint32_t(seen.numbers[4]) == uint32_t(call.arguments[5].offset));
            OA_CHECK(uint32_t(seen.numbers[5]) == uint32_t(call.arguments[6].offset));
            OA_CHECK(seen.numbers[3] == 20);
            OA_CHECK(seen.numbers[4] == 0);
            OA_CHECK(seen.numbers[5] == 0);
        } else if (call.called == add_slider_child_calls_bind) {
            OA_CHECK(call.argument_count == 3u);
            OA_CHECK(uint32_t(seen.numbers[0]) == uint32_t(call.arguments[1].offset));
            OA_CHECK(uint32_t(seen.numbers[1]) == uint32_t(call.arguments[2].offset));
            OA_CHECK(seen.numbers[0] == int32_t(row.label));
            OA_CHECK(seen.numbers[1] == 1);
        } else if (call.called == add_slider_child_calls_set_range) {
            OA_CHECK(call.argument_count == 2u);
            OA_CHECK(uint32_t(seen.numbers[0]) == uint32_t(call.arguments[1].offset));
        } else if (call.called == add_slider_child_calls_attach) {
            OA_CHECK(call.argument_count == 2u);
            OA_CHECK(seen.first != nullptr);
            OA_CHECK(seen.second == &state.storage);
        } else if (call.called == add_slider_child_calls_clamp) {
            OA_CHECK(call.argument_count == 1u);
            OA_CHECK(seen.first != nullptr);
        } else if (call.called == add_slider_child_calls_construct) {
            OA_CHECK(call.argument_count == 1u);
            OA_CHECK(seen.first == &state.storage);
        }
    }
}

const char* class_text(const char* name) {
    if (std::strcmp(name, "exact") == 0) {
        return "Dialog";
    }
    if (std::strcmp(name, "longer") == 0) {
        return "DialogX";
    }
    if (std::strcmp(name, "shorter") == 0) {
        return "Dialo";
    }
    if (std::strcmp(name, "lower") == 0) {
        return "dialog";
    }
    if (std::strcmp(name, "empty") == 0) {
        return "";
    }
    if (std::strcmp(name, "after") == 0) {
        return "E";
    }
    if (std::strcmp(name, "before") == 0) {
        return "C";
    }
    return nullptr;
}

#ifndef _WIN32
template <class Run>
void expect_abort(const char* text, const char* also, const char* absent, Run run) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0) {
        return;
    }
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        run();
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
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strstr(buffer, text) != nullptr);
    if (also != nullptr) {
        OA_CHECK(std::strstr(buffer, also) != nullptr);
    }
    if (absent != nullptr) {
        OA_CHECK(std::strstr(buffer, absent) == nullptr);
    }
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

void check_loads() {
    const int64_t written = write_control_stream_calls[0].arguments[1].offset;
    const int64_t space = write_control_stream_calls[1].arguments[1].offset;
    OA_CHECK(write_control_stream_calls[0].called == write_control_stream_calls_write_integer);
    OA_CHECK(write_control_stream_calls[1].called == write_control_stream_calls_write_space);
    OA_CHECK(write_control_stream_calls[2].called == write_control_stream_calls_write_record);
    OA_CHECK(write_control_stream_cases[0].call_count == 3u);

    KingdomsWindow window{};
    KingdomsWindow source{};
    const auto run = [&](auto load, uint32_t call_count) {
        LoadState state{};
        state.type_result = int32_t(written);
        load(window, source, load_hooks(state));
        check_load_case(window, source, state, call_count, space, written);
    };
    for (const LoadChatRoomListCase& row : load_chat_room_list_cases) {
        OA_CHECK(row.call_count == 8u);
        const LoadChatRoomListCall& init = load_chat_room_list_calls[row.first_call + 2u];
        OA_CHECK(init.called == load_chat_room_list_calls_init_string);
        check_plain(init.arguments[1].buffer, init.arguments[1].offset, 0);
        check_plain(init.arguments[2].buffer, init.arguments[2].offset, 0);
        check_plain(init.arguments[3].buffer, init.arguments[3].offset, 0);
        check_plain(init.arguments[4].buffer, init.arguments[4].offset, 0);
        const LoadChatRoomListCall& wrote = load_chat_room_list_calls[row.first_call + 3u];
        OA_CHECK(wrote.called == load_chat_room_list_calls_write_source);
        OA_CHECK(wrote.arguments[1].buffer == load_chat_room_list_origin);
        const LoadChatRoomListCall& loaded = load_chat_room_list_calls[row.first_call + 5u];
        OA_CHECK(loaded.called == load_chat_room_list_calls_load_stream);
        OA_CHECK(loaded.arguments[0].buffer == load_chat_room_list_window);
        run(gui_load_chat_room_list, row.call_count);
    }
    for (const LoadBattleListCase& row : load_battle_list_cases) {
        const LoadBattleListCall& wrote = load_battle_list_calls[row.first_call + 3u];
        OA_CHECK(wrote.called == load_battle_list_calls_write_source);
        OA_CHECK(wrote.arguments[1].buffer == load_battle_list_origin);
        const LoadBattleListCall& loaded = load_battle_list_calls[row.first_call + 5u];
        OA_CHECK(loaded.called == load_battle_list_calls_load_stream);
        OA_CHECK(loaded.arguments[0].buffer == load_battle_list_window);
        run(gui_load_battle_list, row.call_count);
    }
    for (const LoadLocatorListCase& row : load_locator_list_cases) {
        const LoadLocatorListCall& wrote = load_locator_list_calls[row.first_call + 3u];
        OA_CHECK(wrote.called == load_locator_list_calls_write_source);
        OA_CHECK(wrote.arguments[1].buffer == load_locator_list_origin);
        const LoadLocatorListCall& loaded = load_locator_list_calls[row.first_call + 5u];
        OA_CHECK(loaded.called == load_locator_list_calls_load_stream);
        OA_CHECK(loaded.arguments[0].buffer == load_locator_list_window);
        run(gui_load_locator_list, row.call_count);
    }
}

struct SliderCarrier {
    SliderState* state{};
    const AddSliderChildCase* row{};
};

void check_sliders() {
    OA_CHECK(std::size(add_slider_child_cases) == 4u);
    for (const AddSliderChildCase& row : add_slider_child_cases) {
        KingdomsListBox list{};
        list.window.left = row.parent_left;
        list.window.top = row.parent_top;
        list.window.width = row.parent_width;
        list.item_limit = row.parent_limit;
        list.item_count = row.parent_count;
        SliderState state{};
        SliderCarrier carrier{&state, &row};
        SliderChildHooks bound{};
        bound.context = &carrier;
        bound.allocate = [](void* context, uint32_t bytes) {
            return allocate_slider(static_cast<SliderCarrier*>(context)->state, bytes);
        };
        bound.construct = [](void* context, KingdomsStatic& slider) {
            return construct_slider(static_cast<SliderCarrier*>(context)->state, slider);
        };
        bound.place = [](void* context,
                         KingdomsStatic* slider,
                         int32_t left,
                         int32_t top,
                         int32_t width,
                         int32_t height,
                         int32_t parent,
                         uint8_t enabled) {
            place_slider(
                static_cast<SliderCarrier*>(context)->state,
                slider,
                left,
                top,
                width,
                height,
                parent,
                enabled
            );
        };
        bound.bind = [](void* context, KingdomsStatic& slider, uint32_t label, int32_t mode) {
            bind_slider(static_cast<SliderCarrier*>(context)->state, slider, label, mode);
        };
        bound.attach = [](void* context, KingdomsListBox& owner, KingdomsStatic& slider) {
            SliderCarrier& local = *static_cast<SliderCarrier*>(context);
            push_seen(local.state->log, number_seen(&owner, {}));
            local.state->log.items[local.state->log.count - 1u].second = &slider;
            apply_case_changes(owner, *local.row);
        };
        bound.set_range = [](void* context, KingdomsListBox& owner, int32_t index) {
            set_slider_range(static_cast<SliderCarrier*>(context)->state, owner, index);
        };
        bound.clamp = [](void* context, KingdomsListBox& owner) {
            clamp_slider(static_cast<SliderCarrier*>(context)->state, owner);
        };
        gui_add_slider_child(row.label, list, bound);
        check_slider_calls(state, row);
        const AddSliderChildCall& range = add_slider_child_calls[row.first_call + 5u];
        OA_CHECK(range.called == add_slider_child_calls_set_range);
        OA_CHECK(uint32_t(state.log.items[5].numbers[0]) == uint32_t(range.arguments[1].offset));
    }
}

void check_missing_slider() {
#ifndef _WIN32
    KingdomsListBox list{};
    list.window.left = 11;
    list.window.top = 22;
    list.window.width = 33;
    SliderChildHooks hooks{};
    hooks.allocate = [](void*, uint32_t bytes) -> KingdomsStatic* {
        std::fprintf(stderr, "alloc %u\n", bytes);
        return nullptr;
    };
    hooks.place = [](void*,
                     KingdomsStatic* slider,
                     int32_t left,
                     int32_t top,
                     int32_t width,
                     int32_t height,
                     int32_t parent,
                     uint8_t enabled) {
        std::fprintf(
            stderr,
            "placed %d %d %d %d %d %d %d\n",
            slider == nullptr ? 1 : 0,
            left,
            top,
            width,
            height,
            parent,
            int32_t(enabled)
        );
    };
    hooks.bind = [](void*, KingdomsStatic&, uint32_t, int32_t) { std::fprintf(stderr, "bound\n"); };
    expect_abort(
        "not implemented: slider", "alloc 121\nplaced 1 11 22 33 20 0 0\n", "bound\n", [&] {
            gui_add_slider_child(7u, list, hooks);
        }
    );
#endif
}

void check_text_limit() {
    // 1283 is the largest template these loads write, with its slider and buttons.
    ControlText text{};
    for (uint32_t i = 0; i < 1283u; ++i) {
        append_control_byte(text, 'a');
    }
    OA_CHECK(text.size == 1283u);
#ifndef _WIN32
    expect_abort("not implemented: control text", nullptr, nullptr, [&] {
        append_control_byte(text, 'b');
    });
#endif
}

void check_one_code(int32_t code, char first, char second, uint32_t size, uint32_t position) {
    KingdomsWindow window{};
    KingdomsWindow source{};
    LoadState state{};
    state.type_result = code;
    gui_load_chat_room_list(window, source, load_hooks(state));
    OA_CHECK(state.prefix_size == size);
    OA_CHECK(state.prefix[0] == first);
    OA_CHECK(state.prefix[1] == second);
    OA_CHECK(state.load_position == position);
    OA_CHECK(uint8_t(state.load_byte) == 32u);
}

/// Zero writes one digit and no sign. A negative code writes the sign, then the digits.
void check_signs() {
    check_one_code(0, '0', char(32), 2u, 1u);
    LoadState negative{};
    KingdomsWindow window{};
    KingdomsWindow source{};
    negative.type_result = -1;
    gui_load_chat_room_list(window, source, load_hooks(negative));
    OA_CHECK(negative.prefix_size == 3u);
    OA_CHECK(negative.prefix[0] == '-');
    OA_CHECK(negative.prefix[1] == '1');
    OA_CHECK(uint8_t(negative.prefix[2]) == 32u);
    OA_CHECK(negative.load_position == 2u);
    OA_CHECK(uint8_t(negative.load_byte) == 32u);
}

void check_missing_type_code() {
#ifndef _WIN32
    KingdomsWindow window{};
    KingdomsWindow source{};
    expect_abort("not implemented: control type code", nullptr, nullptr, [&] {
        gui_load_chat_room_list(window, source, RoomListHooks{});
    });
#endif
}

void check_class_name() {
#if OA_GUI_TOOLKIT_TESTS
    OA_CHECK(std::size(dialog_class_name_cases) == 8u);
    for (const DialogClassNameCase& row : dialog_class_name_cases) {
        const char* text = class_text(row.name);
        if (std::strcmp(row.name, "absent") == 0) {
            OA_CHECK(row.class_name.buffer == -1);
            OA_CHECK(text == nullptr);
        } else {
            OA_CHECK(row.class_name.buffer == dialog_class_name_text);
            OA_CHECK(text != nullptr);
        }
        const bool same = dialog_class_name_is(text);
        OA_CHECK(uint8_t(row.result) == uint8_t(same ? 1u : 0u));
        OA_CHECK(row.result == 1u || row.result == 0u || row.result == 4294967040u);
        if (row.result == 4294967040u) {
            OA_CHECK(!same);
        }
        if (row.result == 1u) {
            OA_CHECK(same);
        }
    }
#else
    OA_CHECK(false);
#endif
}

} // namespace

int main() {
    check_loads();
    check_signs();
    check_sliders();
    check_missing_slider();
    check_missing_type_code();
    check_text_limit();
    check_class_name();
    return oa::test::check_exit_status();
}
