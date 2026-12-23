// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The movie player, the blank screen object and the list it carries, one button
// line, and the menu opened for one gathering-list row.

#include "oa/kingdoms/ui/frontend.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

// clang-format off
// Reference cases, generated: set vqmmkrxmkh, 1 case. Do not edit by hand.
enum InitEmptyListBuffer : int8_t { init_empty_list_list, init_empty_list_node };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InitEmptyListRef {
    int8_t buffer{};
    int64_t offset{};
};
struct InitEmptyListCase {
    const char* name{};
    InitEmptyListRef holder{};
    uint32_t list_head{};
    InitEmptyListRef result{};
    /// Index into init_empty_list_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into init_empty_list_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr InitEmptyListCase init_empty_list_cases[] = {
    {"fresh", {init_empty_list_list, 0}, 2779096485u, {init_empty_list_list, 0}, 0, 15, 0, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct InitEmptyListChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr InitEmptyListChange init_empty_list_changes[] = {
    {init_empty_list_list, 0, 0x38},
    {init_empty_list_list, 4, 0x00},
    {init_empty_list_list, 5, 0x11},
    {init_empty_list_list, 6, 0x00},
    {init_empty_list_list, 7, 0x38},
    {init_empty_list_list, 8, 0x00},
    {init_empty_list_list, 9, 0x00},
    {init_empty_list_list, 10, 0x00},
    {init_empty_list_list, 11, 0x00},
    {init_empty_list_node, 0, 0x00},
    {init_empty_list_node, 2, 0x00},
    {init_empty_list_node, 3, 0x38},
    {init_empty_list_node, 4, 0x00},
    {init_empty_list_node, 6, 0x00},
    {init_empty_list_node, 7, 0x38},
};
enum InitEmptyListCalled : uint8_t { init_empty_list_calls_allocate };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct InitEmptyListCall {
    InitEmptyListCalled called{};
    uint8_t argument_count{};
    InitEmptyListRef arguments[1]{};
    InitEmptyListRef result{};
};
inline constexpr InitEmptyListCall init_empty_list_calls[] = {
    {init_empty_list_calls_allocate, 1, {{-1, 12}}, {init_empty_list_node, 0}},
};
// End of reference cases vqmmkrxmkh.

// Reference cases, generated: set sywzxrvgsh, 1 case. Do not edit by hand.
enum InitMoviePlayerBuffer : int8_t { init_movie_player_movie, init_movie_player_match, init_movie_player_audio };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InitMoviePlayerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct InitMoviePlayerCase {
    const char* name{};
    InitMoviePlayerRef player{};
    uint32_t movie_picture{};
    uint32_t movie_frame{};
    uint32_t movie_surface{};
    uint32_t movie_locked{};
    uint32_t movie_lock_word{};
    uint32_t movie_held{};
    int32_t movie_stage{};
    InitMoviePlayerRef match_mission{};
    uint32_t audio_driver{};
    InitMoviePlayerRef result{};
    bool miles_open_written{};
    uint32_t miles_open_after{};
    bool sound_call_written{};
    uint32_t sound_call_after{};
    /// Index into init_movie_player_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into init_movie_player_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr InitMoviePlayerCase init_movie_player_cases[] = {
    {"with driver", {init_movie_player_movie, 0}, 2779096485u, 2779096485u, 2779096485u, 2779096485u, 2779096485u, 2779096485u, -1515870811, {init_movie_player_audio, 0}, 572662306u, {init_movie_player_movie, 0}, false, 0, false, 0, 0, 24, 0, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct InitMoviePlayerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr InitMoviePlayerChange init_movie_player_changes[] = {
    {init_movie_player_movie, 0, 0x00},
    {init_movie_player_movie, 1, 0x00},
    {init_movie_player_movie, 2, 0x00},
    {init_movie_player_movie, 3, 0x00},
    {init_movie_player_movie, 4, 0x00},
    {init_movie_player_movie, 5, 0x00},
    {init_movie_player_movie, 6, 0x00},
    {init_movie_player_movie, 7, 0x00},
    {init_movie_player_movie, 8, 0x00},
    {init_movie_player_movie, 9, 0x00},
    {init_movie_player_movie, 10, 0x00},
    {init_movie_player_movie, 11, 0x00},
    {init_movie_player_movie, 12, 0x00},
    {init_movie_player_movie, 13, 0x00},
    {init_movie_player_movie, 14, 0x00},
    {init_movie_player_movie, 15, 0x00},
    {init_movie_player_movie, 20, 0x00},
    {init_movie_player_movie, 21, 0x00},
    {init_movie_player_movie, 22, 0x00},
    {init_movie_player_movie, 23, 0x00},
    {init_movie_player_movie, 24, 0xff},
    {init_movie_player_movie, 25, 0xff},
    {init_movie_player_movie, 26, 0xff},
    {init_movie_player_movie, 27, 0xff},
};
enum InitMoviePlayerCalled : uint8_t { init_movie_player_calls_set_sound };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct InitMoviePlayerCall {
    InitMoviePlayerCalled called{};
    uint8_t argument_count{};
    InitMoviePlayerRef arguments[2]{};
    InitMoviePlayerRef result{};
};
inline constexpr InitMoviePlayerCall init_movie_player_calls[] = {
    {init_movie_player_calls_set_sound, 2, {{-1, 286331153}, {-1, 572662306}}, {-1, 0}},
};
// End of reference cases sywzxrvgsh.

// Reference cases, generated: set vqxpgxmnjs, 2 cases. Do not edit by hand.
enum InitBlankObjectBuffer : int8_t { init_blank_object_blank, init_blank_object_header, init_blank_object_node, init_blank_object_child };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InitBlankObjectRef {
    int8_t buffer{};
    int64_t offset{};
};
struct InitBlankObjectCase {
    const char* name{};
    InitBlankObjectRef holder{};
    InitBlankObjectRef result{};
    bool published_written{};
    uint32_t published_after{};
    /// Index into init_blank_object_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into init_blank_object_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr InitBlankObjectCase init_blank_object_cases[] = {
    {"list and child", {init_blank_object_blank, 0}, {init_blank_object_blank, 0}, true, 939528960u, 0, 105, 0, 3},
    {"no list", {init_blank_object_blank, 0}, {init_blank_object_blank, 0}, true, 939528960u, 105, 88, 3, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct InitBlankObjectChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr InitBlankObjectChange init_blank_object_changes[] = {
    {init_blank_object_blank, 0, 0x00},
    {init_blank_object_blank, 1, 0x00},
    {init_blank_object_blank, 2, 0x00},
    {init_blank_object_blank, 3, 0x00},
    {init_blank_object_blank, 4, 0x00},
    {init_blank_object_blank, 5, 0x00},
    {init_blank_object_blank, 6, 0x00},
    {init_blank_object_blank, 7, 0x00},
    {init_blank_object_blank, 8, 0x00},
    {init_blank_object_blank, 9, 0x00},
    {init_blank_object_blank, 10, 0x00},
    {init_blank_object_blank, 11, 0x00},
    {init_blank_object_blank, 12, 0x00},
    {init_blank_object_blank, 13, 0x00},
    {init_blank_object_blank, 14, 0x00},
    {init_blank_object_blank, 15, 0x00},
    {init_blank_object_blank, 16, 0x00},
    {init_blank_object_blank, 17, 0x00},
    {init_blank_object_blank, 18, 0x00},
    {init_blank_object_blank, 19, 0x00},
    {init_blank_object_blank, 20, 0x00},
    {init_blank_object_blank, 21, 0x00},
    {init_blank_object_blank, 22, 0x00},
    {init_blank_object_blank, 23, 0x00},
    {init_blank_object_blank, 24, 0x00},
    {init_blank_object_blank, 25, 0x00},
    {init_blank_object_blank, 26, 0x00},
    {init_blank_object_blank, 27, 0x00},
    {init_blank_object_blank, 28, 0x00},
    {init_blank_object_blank, 29, 0x11},
    {init_blank_object_blank, 30, 0x00},
    {init_blank_object_blank, 31, 0x38},
    {init_blank_object_blank, 44, 0x00},
    {init_blank_object_blank, 45, 0x38},
    {init_blank_object_blank, 49, 0x00},
    {init_blank_object_blank, 50, 0x00},
    {init_blank_object_blank, 51, 0x00},
    {init_blank_object_blank, 52, 0x00},
    {init_blank_object_blank, 53, 0x00},
    {init_blank_object_blank, 54, 0x00},
    {init_blank_object_blank, 55, 0x00},
    {init_blank_object_blank, 56, 0x00},
    {init_blank_object_blank, 57, 0x00},
    {init_blank_object_blank, 58, 0x00},
    {init_blank_object_blank, 59, 0x00},
    {init_blank_object_blank, 60, 0x00},
    {init_blank_object_blank, 61, 0x00},
    {init_blank_object_blank, 62, 0xff},
    {init_blank_object_blank, 63, 0xff},
    {init_blank_object_blank, 64, 0xff},
    {init_blank_object_blank, 65, 0xff},
    {init_blank_object_blank, 66, 0x00},
    {init_blank_object_blank, 104, 0x00},
    {init_blank_object_blank, 105, 0x13},
    {init_blank_object_blank, 106, 0x00},
    {init_blank_object_blank, 107, 0x38},
    {init_blank_object_blank, 108, 0x00},
    {init_blank_object_blank, 109, 0x00},
    {init_blank_object_blank, 110, 0x00},
    {init_blank_object_blank, 111, 0x00},
    {init_blank_object_blank, 112, 0x00},
    {init_blank_object_blank, 113, 0x00},
    {init_blank_object_blank, 114, 0x00},
    {init_blank_object_blank, 115, 0x00},
    {init_blank_object_blank, 116, 0x00},
    {init_blank_object_blank, 117, 0x00},
    {init_blank_object_blank, 133, 0x00},
    {init_blank_object_blank, 149, 0x00},
    {init_blank_object_blank, 150, 0x00},
    {init_blank_object_blank, 151, 0x00},
    {init_blank_object_blank, 152, 0x00},
    {init_blank_object_blank, 153, 0x38},
    {init_blank_object_blank, 157, 0x00},
    {init_blank_object_blank, 158, 0x00},
    {init_blank_object_blank, 159, 0x00},
    {init_blank_object_blank, 160, 0x00},
    {init_blank_object_blank, 161, 0x00},
    {init_blank_object_blank, 162, 0x00},
    {init_blank_object_blank, 163, 0x00},
    {init_blank_object_blank, 164, 0x00},
    {init_blank_object_blank, 165, 0x00},
    {init_blank_object_blank, 166, 0x00},
    {init_blank_object_blank, 167, 0x00},
    {init_blank_object_blank, 168, 0x00},
    {init_blank_object_header, 0, 0x38},
    {init_blank_object_header, 4, 0x00},
    {init_blank_object_header, 5, 0x12},
    {init_blank_object_header, 6, 0x00},
    {init_blank_object_header, 7, 0x38},
    {init_blank_object_header, 8, 0x00},
    {init_blank_object_header, 9, 0x00},
    {init_blank_object_header, 10, 0x00},
    {init_blank_object_header, 11, 0x00},
    {init_blank_object_node, 0, 0x00},
    {init_blank_object_node, 1, 0x12},
    {init_blank_object_node, 2, 0x00},
    {init_blank_object_node, 3, 0x38},
    {init_blank_object_node, 4, 0x00},
    {init_blank_object_node, 5, 0x12},
    {init_blank_object_node, 6, 0x00},
    {init_blank_object_node, 7, 0x38},
    {init_blank_object_child, 0, 0x00},
    {init_blank_object_child, 1, 0x00},
    {init_blank_object_child, 2, 0x00},
    {init_blank_object_child, 3, 0x00},
    {init_blank_object_blank, 0, 0x00},
    {init_blank_object_blank, 1, 0x00},
    {init_blank_object_blank, 2, 0x00},
    {init_blank_object_blank, 3, 0x00},
    {init_blank_object_blank, 4, 0x00},
    {init_blank_object_blank, 5, 0x00},
    {init_blank_object_blank, 6, 0x00},
    {init_blank_object_blank, 7, 0x00},
    {init_blank_object_blank, 8, 0x00},
    {init_blank_object_blank, 9, 0x00},
    {init_blank_object_blank, 10, 0x00},
    {init_blank_object_blank, 11, 0x00},
    {init_blank_object_blank, 12, 0x00},
    {init_blank_object_blank, 13, 0x00},
    {init_blank_object_blank, 14, 0x00},
    {init_blank_object_blank, 15, 0x00},
    {init_blank_object_blank, 16, 0x00},
    {init_blank_object_blank, 17, 0x00},
    {init_blank_object_blank, 18, 0x00},
    {init_blank_object_blank, 19, 0x00},
    {init_blank_object_blank, 20, 0x00},
    {init_blank_object_blank, 21, 0x00},
    {init_blank_object_blank, 22, 0x00},
    {init_blank_object_blank, 23, 0x00},
    {init_blank_object_blank, 24, 0x00},
    {init_blank_object_blank, 25, 0x00},
    {init_blank_object_blank, 26, 0x00},
    {init_blank_object_blank, 27, 0x00},
    {init_blank_object_blank, 28, 0x00},
    {init_blank_object_blank, 29, 0x00},
    {init_blank_object_blank, 30, 0x00},
    {init_blank_object_blank, 31, 0x00},
    {init_blank_object_blank, 44, 0x00},
    {init_blank_object_blank, 45, 0x38},
    {init_blank_object_blank, 49, 0x00},
    {init_blank_object_blank, 50, 0x00},
    {init_blank_object_blank, 51, 0x00},
    {init_blank_object_blank, 52, 0x00},
    {init_blank_object_blank, 53, 0x00},
    {init_blank_object_blank, 54, 0x00},
    {init_blank_object_blank, 55, 0x00},
    {init_blank_object_blank, 56, 0x00},
    {init_blank_object_blank, 57, 0x00},
    {init_blank_object_blank, 58, 0x00},
    {init_blank_object_blank, 59, 0x00},
    {init_blank_object_blank, 60, 0x00},
    {init_blank_object_blank, 61, 0x00},
    {init_blank_object_blank, 62, 0xff},
    {init_blank_object_blank, 63, 0xff},
    {init_blank_object_blank, 64, 0xff},
    {init_blank_object_blank, 65, 0xff},
    {init_blank_object_blank, 66, 0x00},
    {init_blank_object_blank, 104, 0x00},
    {init_blank_object_blank, 105, 0x13},
    {init_blank_object_blank, 106, 0x00},
    {init_blank_object_blank, 107, 0x38},
    {init_blank_object_blank, 108, 0x00},
    {init_blank_object_blank, 109, 0x00},
    {init_blank_object_blank, 110, 0x00},
    {init_blank_object_blank, 111, 0x00},
    {init_blank_object_blank, 112, 0x00},
    {init_blank_object_blank, 113, 0x00},
    {init_blank_object_blank, 114, 0x00},
    {init_blank_object_blank, 115, 0x00},
    {init_blank_object_blank, 116, 0x00},
    {init_blank_object_blank, 117, 0x00},
    {init_blank_object_blank, 133, 0x00},
    {init_blank_object_blank, 149, 0x00},
    {init_blank_object_blank, 150, 0x00},
    {init_blank_object_blank, 151, 0x00},
    {init_blank_object_blank, 152, 0x00},
    {init_blank_object_blank, 153, 0x38},
    {init_blank_object_blank, 157, 0x00},
    {init_blank_object_blank, 158, 0x00},
    {init_blank_object_blank, 159, 0x00},
    {init_blank_object_blank, 160, 0x00},
    {init_blank_object_blank, 161, 0x00},
    {init_blank_object_blank, 162, 0x00},
    {init_blank_object_blank, 163, 0x00},
    {init_blank_object_blank, 164, 0x00},
    {init_blank_object_blank, 165, 0x00},
    {init_blank_object_blank, 166, 0x00},
    {init_blank_object_blank, 167, 0x00},
    {init_blank_object_blank, 168, 0x00},
    {init_blank_object_child, 0, 0x00},
    {init_blank_object_child, 1, 0x00},
    {init_blank_object_child, 2, 0x00},
    {init_blank_object_child, 3, 0x00},
};
enum InitBlankObjectCalled : uint8_t { init_blank_object_calls_allocate };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct InitBlankObjectCall {
    InitBlankObjectCalled called{};
    uint8_t argument_count{};
    InitBlankObjectRef arguments[1]{};
    InitBlankObjectRef result{};
};
inline constexpr InitBlankObjectCall init_blank_object_calls[] = {
    {init_blank_object_calls_allocate, 1, {{-1, 12}}, {init_blank_object_header, 0}},
    {init_blank_object_calls_allocate, 1, {{-1, 12}}, {init_blank_object_node, 0}},
    {init_blank_object_calls_allocate, 1, {{-1, 265}}, {init_blank_object_child, 0}},
    {init_blank_object_calls_allocate, 1, {{-1, 12}}, {-1, 0}},
    {init_blank_object_calls_allocate, 1, {{-1, 265}}, {init_blank_object_child, 0}},
};
// End of reference cases vqxpgxmnjs.

// Reference cases, generated: set gmhgxjpmmv, 2 cases. Do not edit by hand.
enum AllocChildOnceBuffer : int8_t { alloc_child_once_blank, alloc_child_once_block };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AllocChildOnceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AllocChildOnceCase {
    const char* name{};
    AllocChildOnceRef holder{};
    AllocChildOnceRef blank_child{};
    bool published_written{};
    uint32_t published_after{};
    /// Index into alloc_child_once_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into alloc_child_once_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AllocChildOnceCase alloc_child_once_cases[] = {
    {"missing", {alloc_child_once_blank, 0}, {-1, 0}, true, 939528448u, 0, 6, 0, 1},
    {"present", {alloc_child_once_blank, 0}, {alloc_child_once_block, 0}, false, 0, 6, 0, 1, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AllocChildOnceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AllocChildOnceChange alloc_child_once_changes[] = {
    {alloc_child_once_blank, 105, 0x11},
    {alloc_child_once_blank, 107, 0x38},
    {alloc_child_once_block, 0, 0x00},
    {alloc_child_once_block, 1, 0x00},
    {alloc_child_once_block, 2, 0x00},
    {alloc_child_once_block, 3, 0x00},
};
enum AllocChildOnceCalled : uint8_t { alloc_child_once_calls_allocate };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AllocChildOnceCall {
    AllocChildOnceCalled called{};
    uint8_t argument_count{};
    AllocChildOnceRef arguments[1]{};
    AllocChildOnceRef result{};
};
inline constexpr AllocChildOnceCall alloc_child_once_calls[] = {
    {alloc_child_once_calls_allocate, 1, {{-1, 265}}, {alloc_child_once_block, 0}},
};
// End of reference cases gmhgxjpmmv.

// Reference cases, generated: set tvnhyhzkvm, 1 case. Do not edit by hand.
enum PushButtonChildBuffer : int8_t { push_button_child_menu, push_button_child_child, push_button_child_methods, push_button_child_child_slot, push_button_child_line_slot };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PushButtonChildRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PushButtonChildCase {
    const char* name{};
    PushButtonChildRef owner{};
    uint32_t label{};
    uint32_t handler{};
    uint32_t stored{};
    PushButtonChildRef child_methods{};
    uint32_t methods_label{};
    /// Index into push_button_child_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into push_button_child_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PushButtonChildCase push_button_child_cases[] = {
    {"empty menu", {push_button_child_menu, 0}, 100u, 200u, 300u, {push_button_child_methods, 0}, 14720272u, 0, 27, 0, 10},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PushButtonChildChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PushButtonChildChange push_button_child_changes[] = {
    {push_button_child_menu, 166, 0x13},
    {push_button_child_menu, 168, 0x38},
    {push_button_child_menu, 169, 0x04},
    {push_button_child_menu, 170, 0x13},
    {push_button_child_menu, 172, 0x38},
    {push_button_child_menu, 173, 0x04},
    {push_button_child_menu, 174, 0x13},
    {push_button_child_menu, 176, 0x38},
    {push_button_child_menu, 182, 0x14},
    {push_button_child_menu, 184, 0x38},
    {push_button_child_menu, 185, 0x04},
    {push_button_child_menu, 186, 0x14},
    {push_button_child_menu, 188, 0x38},
    {push_button_child_menu, 189, 0x04},
    {push_button_child_menu, 190, 0x14},
    {push_button_child_menu, 192, 0x38},
    {push_button_child_menu, 193, 0x2c},
    {push_button_child_menu, 194, 0x01},
    {push_button_child_menu, 197, 0x01},
    {push_button_child_child_slot, 0, 0x00},
    {push_button_child_child_slot, 1, 0x11},
    {push_button_child_child_slot, 2, 0x00},
    {push_button_child_child_slot, 3, 0x38},
    {push_button_child_line_slot, 0, 0xc8},
    {push_button_child_line_slot, 1, 0x00},
    {push_button_child_line_slot, 2, 0x00},
    {push_button_child_line_slot, 3, 0x00},
};
enum PushButtonChildCalled : uint8_t { push_button_child_calls_format_line, push_button_child_calls_find_button, push_button_child_calls_allocate, push_button_child_calls_release, push_button_child_calls_set_pair, push_button_child_calls_set_colour, push_button_child_calls_label_child };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PushButtonChildCall {
    PushButtonChildCalled called{};
    uint8_t argument_count{};
    PushButtonChildRef arguments[5]{};
    PushButtonChildRef result{};
};
inline constexpr PushButtonChildCall push_button_child_calls[] = {
    {push_button_child_calls_format_line, 3, {{-2, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {push_button_child_calls_find_button, 3, {{push_button_child_menu, 0}, {-2, 0}, {-3, 0}}, {push_button_child_child, 0}},
    {push_button_child_calls_allocate, 1, {{-1, 4}}, {push_button_child_child_slot, 0}},
    {push_button_child_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {push_button_child_calls_set_pair, 3, {{push_button_child_child, 0}, {-1, 1}, {-1, 4294967295}}, {-1, 0}},
    {push_button_child_calls_set_pair, 3, {{push_button_child_child, 0}, {-1, 2}, {-1, 4294967295}}, {-1, 0}},
    {push_button_child_calls_set_colour, 5, {{push_button_child_child, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 255}}, {-1, 0}},
    {push_button_child_calls_label_child, 3, {{push_button_child_child, 0}, {-1, 100}, {-1, 0}}, {-1, 0}},
    {push_button_child_calls_allocate, 1, {{-1, 4}}, {push_button_child_line_slot, 0}},
    {push_button_child_calls_release, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases tvnhyhzkvm.

// Reference cases, generated: set jkgnvhskwn, 11 cases. Do not edit by hand.
enum FillGatheringListsBuffer : int8_t { fill_gathering_lists_gathering, fill_gathering_lists_widget, fill_gathering_lists_menu, fill_gathering_lists_person, fill_gathering_lists_battle, fill_gathering_lists_methods, fill_gathering_lists_match };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FillGatheringListsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FillGatheringListsCase {
    const char* name{};
    FillGatheringListsRef screen{};
    int32_t origin_x{};
    int32_t origin_y{};
    int32_t kind{};
    FillGatheringListsRef row{};
    FillGatheringListsRef gathering_chat_widget{};
    FillGatheringListsRef gathering_people_widget{};
    FillGatheringListsRef gathering_battle_widget{};
    FillGatheringListsRef gathering_typed_widget{};
    uint32_t gathering_house_id{};
    uint8_t gathering_house_flag{};
    int32_t menu_width{};
    int32_t menu_height{};
    FillGatheringListsRef person_methods{};
    uint32_t person_invite{};
    uint8_t person_muted{};
    uint8_t person_whisper_locked{};
    uint32_t person_flags{};
    uint32_t person_status{};
    FillGatheringListsRef battle_methods{};
    uint32_t battle_code{};
    uint32_t battle_joinable{};
    uint32_t methods_type_query{};
    int32_t match_desktop_width{};
    int32_t match_desktop_height{};
    /// Index into fill_gathering_lists_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fill_gathering_lists_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FillGatheringListsCase fill_gathering_lists_cases[] = {
    {"ignored kind", {fill_gathering_lists_gathering, 0}, 10, 10, 0, {fill_gathering_lists_person, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 1515870810, 1515870810, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0u, 200, 100, 0, 0, 0, 0},
    {"chat kept", {fill_gathering_lists_gathering, 0}, 10, 10, 2, {fill_gathering_lists_person, 0}, {fill_gathering_lists_widget, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 1515870810, 1515870810, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0u, 200, 100, 0, 16, 0, 7},
    {"chat clamped", {fill_gathering_lists_gathering, 0}, 190, 90, 2, {fill_gathering_lists_person, 0}, {fill_gathering_lists_widget, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 1515870810, 1515870810, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0u, 200, 100, 16, 16, 7, 7},
    {"people invite", {fill_gathering_lists_gathering, 0}, 10, 10, 1, {fill_gathering_lists_person, 0}, {-1, 0}, {fill_gathering_lists_widget, 0}, {-1, 0}, {-1, 0}, 2u, 1u, 1515870810, 1515870810, {-1, 0}, 0u, 1u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0u, 200, 100, 32, 16, 14, 9},
    {"battle join", {fill_gathering_lists_gathering, 0}, 10, 10, 3, {fill_gathering_lists_battle, 0}, {-1, 0}, {-1, 0}, {fill_gathering_lists_widget, 0}, {-1, 0}, 0u, 0u, 1515870810, 1515870810, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 1u, 0u, 200, 100, 48, 16, 23, 7},
    {"battle view", {fill_gathering_lists_gathering, 0}, 10, 10, 3, {fill_gathering_lists_battle, 0}, {-1, 0}, {-1, 0}, {fill_gathering_lists_widget, 0}, {-1, 0}, 0u, 0u, 1515870810, 1515870810, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0u, 200, 100, 64, 16, 30, 7},
    {"typed profile", {fill_gathering_lists_gathering, 0}, 10, 10, 4, {fill_gathering_lists_person, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {fill_gathering_lists_widget, 0}, 0u, 0u, 1515870810, 1515870810, {fill_gathering_lists_methods, 0}, 0u, 0u, 0u, 0u, 1u, {-1, 0}, 0u, 0u, 16602640u, 200, 100, 80, 16, 37, 8},
    {"people locked", {fill_gathering_lists_gathering, 0}, 10, 10, 1, {fill_gathering_lists_person, 0}, {-1, 0}, {fill_gathering_lists_widget, 0}, {-1, 0}, {-1, 0}, 268435456u, 0u, 1515870810, 1515870810, {-1, 0}, 0u, 0u, 1u, 0u, 0u, {-1, 0}, 0u, 0u, 0u, 200, 100, 96, 16, 45, 9},
    {"people at house limit", {fill_gathering_lists_gathering, 0}, 10, 10, 1, {fill_gathering_lists_person, 0}, {-1, 0}, {fill_gathering_lists_widget, 0}, {-1, 0}, {-1, 0}, 268435456u, 1u, 1515870810, 1515870810, {-1, 0}, 0u, 0u, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 0u, 200, 100, 112, 16, 54, 9},
    {"typed server", {fill_gathering_lists_gathering, 0}, 10, 10, 4, {fill_gathering_lists_person, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {fill_gathering_lists_widget, 0}, 0u, 0u, 1515870810, 1515870810, {fill_gathering_lists_methods, 0}, 0u, 0u, 0u, 0u, 4u, {-1, 0}, 0u, 0u, 16602640u, 200, 100, 128, 16, 63, 8},
    {"typed darien", {fill_gathering_lists_gathering, 0}, 10, 10, 4, {fill_gathering_lists_person, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {fill_gathering_lists_widget, 0}, 0u, 0u, 1515870810, 1515870810, {fill_gathering_lists_methods, 0}, 0u, 0u, 0u, 8192u, 3u, {-1, 0}, 0u, 0u, 16602640u, 200, 100, 144, 14, 71, 8},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FillGatheringListsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FillGatheringListsChange fill_gathering_lists_changes[] = {
    {fill_gathering_lists_gathering, 501, 0x15},
    {fill_gathering_lists_gathering, 503, 0x38},
    {fill_gathering_lists_widget, 181, 0x15},
    {fill_gathering_lists_widget, 183, 0x38},
    {fill_gathering_lists_menu, 0, 0x10},
    {fill_gathering_lists_menu, 1, 0x55},
    {fill_gathering_lists_menu, 2, 0xdc},
    {fill_gathering_lists_menu, 3, 0x00},
    {fill_gathering_lists_menu, 12, 0x1e},
    {fill_gathering_lists_menu, 13, 0x00},
    {fill_gathering_lists_menu, 14, 0x00},
    {fill_gathering_lists_menu, 15, 0x00},
    {fill_gathering_lists_menu, 16, 0x14},
    {fill_gathering_lists_menu, 17, 0x00},
    {fill_gathering_lists_menu, 18, 0x00},
    {fill_gathering_lists_menu, 19, 0x00},
    {fill_gathering_lists_gathering, 501, 0x15},
    {fill_gathering_lists_gathering, 503, 0x38},
    {fill_gathering_lists_widget, 181, 0x15},
    {fill_gathering_lists_widget, 183, 0x38},
    {fill_gathering_lists_menu, 0, 0x10},
    {fill_gathering_lists_menu, 1, 0x55},
    {fill_gathering_lists_menu, 2, 0xdc},
    {fill_gathering_lists_menu, 3, 0x00},
    {fill_gathering_lists_menu, 12, 0x1e},
    {fill_gathering_lists_menu, 13, 0x00},
    {fill_gathering_lists_menu, 14, 0x00},
    {fill_gathering_lists_menu, 15, 0x00},
    {fill_gathering_lists_menu, 16, 0x14},
    {fill_gathering_lists_menu, 17, 0x00},
    {fill_gathering_lists_menu, 18, 0x00},
    {fill_gathering_lists_menu, 19, 0x00},
    {fill_gathering_lists_gathering, 505, 0x15},
    {fill_gathering_lists_gathering, 507, 0x38},
    {fill_gathering_lists_widget, 161, 0x15},
    {fill_gathering_lists_widget, 163, 0x38},
    {fill_gathering_lists_menu, 0, 0x10},
    {fill_gathering_lists_menu, 1, 0xa8},
    {fill_gathering_lists_menu, 2, 0xfc},
    {fill_gathering_lists_menu, 3, 0x00},
    {fill_gathering_lists_menu, 12, 0x1e},
    {fill_gathering_lists_menu, 13, 0x00},
    {fill_gathering_lists_menu, 14, 0x00},
    {fill_gathering_lists_menu, 15, 0x00},
    {fill_gathering_lists_menu, 16, 0x14},
    {fill_gathering_lists_menu, 17, 0x00},
    {fill_gathering_lists_menu, 18, 0x00},
    {fill_gathering_lists_menu, 19, 0x00},
    {fill_gathering_lists_gathering, 509, 0x18},
    {fill_gathering_lists_gathering, 511, 0x38},
    {fill_gathering_lists_widget, 161, 0x18},
    {fill_gathering_lists_widget, 163, 0x38},
    {fill_gathering_lists_menu, 0, 0x10},
    {fill_gathering_lists_menu, 1, 0x3b},
    {fill_gathering_lists_menu, 2, 0xb3},
    {fill_gathering_lists_menu, 3, 0x00},
    {fill_gathering_lists_menu, 12, 0x1e},
    {fill_gathering_lists_menu, 13, 0x00},
    {fill_gathering_lists_menu, 14, 0x00},
    {fill_gathering_lists_menu, 15, 0x00},
    {fill_gathering_lists_menu, 16, 0x14},
    {fill_gathering_lists_menu, 17, 0x00},
    {fill_gathering_lists_menu, 18, 0x00},
    {fill_gathering_lists_menu, 19, 0x00},
    {fill_gathering_lists_gathering, 509, 0x18},
    {fill_gathering_lists_gathering, 511, 0x38},
    {fill_gathering_lists_widget, 161, 0x18},
    {fill_gathering_lists_widget, 163, 0x38},
    {fill_gathering_lists_menu, 0, 0x10},
    {fill_gathering_lists_menu, 1, 0xcf},
    {fill_gathering_lists_menu, 2, 0x90},
    {fill_gathering_lists_menu, 3, 0x00},
    {fill_gathering_lists_menu, 12, 0x1e},
    {fill_gathering_lists_menu, 13, 0x00},
    {fill_gathering_lists_menu, 14, 0x00},
    {fill_gathering_lists_menu, 15, 0x00},
    {fill_gathering_lists_menu, 16, 0x14},
    {fill_gathering_lists_menu, 17, 0x00},
    {fill_gathering_lists_menu, 18, 0x00},
    {fill_gathering_lists_menu, 19, 0x00},
    {fill_gathering_lists_gathering, 505, 0x15},
    {fill_gathering_lists_gathering, 507, 0x38},
    {fill_gathering_lists_widget, 161, 0x15},
    {fill_gathering_lists_widget, 163, 0x38},
    {fill_gathering_lists_menu, 0, 0x10},
    {fill_gathering_lists_menu, 1, 0x55},
    {fill_gathering_lists_menu, 2, 0xdc},
    {fill_gathering_lists_menu, 3, 0x00},
    {fill_gathering_lists_menu, 12, 0x1e},
    {fill_gathering_lists_menu, 13, 0x00},
    {fill_gathering_lists_menu, 14, 0x00},
    {fill_gathering_lists_menu, 15, 0x00},
    {fill_gathering_lists_menu, 16, 0x14},
    {fill_gathering_lists_menu, 17, 0x00},
    {fill_gathering_lists_menu, 18, 0x00},
    {fill_gathering_lists_menu, 19, 0x00},
    {fill_gathering_lists_gathering, 505, 0x15},
    {fill_gathering_lists_gathering, 507, 0x38},
    {fill_gathering_lists_widget, 161, 0x15},
    {fill_gathering_lists_widget, 163, 0x38},
    {fill_gathering_lists_menu, 0, 0x10},
    {fill_gathering_lists_menu, 1, 0x55},
    {fill_gathering_lists_menu, 2, 0xdc},
    {fill_gathering_lists_menu, 3, 0x00},
    {fill_gathering_lists_menu, 12, 0x1e},
    {fill_gathering_lists_menu, 13, 0x00},
    {fill_gathering_lists_menu, 14, 0x00},
    {fill_gathering_lists_menu, 15, 0x00},
    {fill_gathering_lists_menu, 16, 0x14},
    {fill_gathering_lists_menu, 17, 0x00},
    {fill_gathering_lists_menu, 18, 0x00},
    {fill_gathering_lists_menu, 19, 0x00},
    {fill_gathering_lists_gathering, 505, 0x15},
    {fill_gathering_lists_gathering, 507, 0x38},
    {fill_gathering_lists_widget, 161, 0x15},
    {fill_gathering_lists_widget, 163, 0x38},
    {fill_gathering_lists_menu, 0, 0x10},
    {fill_gathering_lists_menu, 1, 0x55},
    {fill_gathering_lists_menu, 2, 0xdc},
    {fill_gathering_lists_menu, 3, 0x00},
    {fill_gathering_lists_menu, 12, 0x1e},
    {fill_gathering_lists_menu, 13, 0x00},
    {fill_gathering_lists_menu, 14, 0x00},
    {fill_gathering_lists_menu, 15, 0x00},
    {fill_gathering_lists_menu, 16, 0x14},
    {fill_gathering_lists_menu, 17, 0x00},
    {fill_gathering_lists_menu, 18, 0x00},
    {fill_gathering_lists_menu, 19, 0x00},
    {fill_gathering_lists_gathering, 505, 0x15},
    {fill_gathering_lists_gathering, 507, 0x38},
    {fill_gathering_lists_widget, 161, 0x15},
    {fill_gathering_lists_widget, 163, 0x38},
    {fill_gathering_lists_menu, 0, 0x10},
    {fill_gathering_lists_menu, 1, 0xcf},
    {fill_gathering_lists_menu, 2, 0x90},
    {fill_gathering_lists_menu, 3, 0x00},
    {fill_gathering_lists_menu, 12, 0x1e},
    {fill_gathering_lists_menu, 13, 0x00},
    {fill_gathering_lists_menu, 14, 0x00},
    {fill_gathering_lists_menu, 15, 0x00},
    {fill_gathering_lists_menu, 16, 0x14},
    {fill_gathering_lists_menu, 17, 0x00},
    {fill_gathering_lists_menu, 18, 0x00},
    {fill_gathering_lists_menu, 19, 0x00},
    {fill_gathering_lists_gathering, 505, 0x15},
    {fill_gathering_lists_gathering, 507, 0x38},
    {fill_gathering_lists_menu, 0, 0x10},
    {fill_gathering_lists_menu, 1, 0xcf},
    {fill_gathering_lists_menu, 2, 0x90},
    {fill_gathering_lists_menu, 3, 0x00},
    {fill_gathering_lists_menu, 12, 0x1e},
    {fill_gathering_lists_menu, 13, 0x00},
    {fill_gathering_lists_menu, 14, 0x00},
    {fill_gathering_lists_menu, 15, 0x00},
    {fill_gathering_lists_menu, 16, 0x14},
    {fill_gathering_lists_menu, 17, 0x00},
    {fill_gathering_lists_menu, 18, 0x00},
    {fill_gathering_lists_menu, 19, 0x00},
};
enum FillGatheringListsCalled : uint8_t { fill_gathering_lists_calls_cast_row, fill_gathering_lists_calls_allocate, fill_gathering_lists_calls_construct_menu, fill_gathering_lists_calls_load_menu, fill_gathering_lists_calls_bind_two, fill_gathering_lists_calls_bind_three, fill_gathering_lists_calls_bind_four, fill_gathering_lists_calls_push_button, fill_gathering_lists_calls_place_menu, fill_gathering_lists_calls_reserve_line, fill_gathering_lists_calls_type_query, fill_gathering_lists_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FillGatheringListsCall {
    FillGatheringListsCalled called{};
    uint8_t argument_count{};
    FillGatheringListsRef arguments[10]{};
    FillGatheringListsRef result{};
};
inline constexpr FillGatheringListsCall fill_gathering_lists_calls[] = {
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_person, 0}},
    {fill_gathering_lists_calls_allocate, 1, {{-1, 205}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_construct_menu, 1, {{fill_gathering_lists_menu, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_load_menu, 2, {{fill_gathering_lists_menu, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_bind_three, 8, {{fill_gathering_lists_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_place_menu, 3, {{fill_gathering_lists_menu, 0}, {-1, 10}, {-1, 10}}, {-1, 0}},
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_person, 0}},
    {fill_gathering_lists_calls_allocate, 1, {{-1, 205}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_construct_menu, 1, {{fill_gathering_lists_menu, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_load_menu, 2, {{fill_gathering_lists_menu, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_bind_three, 8, {{fill_gathering_lists_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_place_menu, 3, {{fill_gathering_lists_menu, 0}, {-1, 170}, {-1, 80}}, {-1, 0}},
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_person, 0}},
    {fill_gathering_lists_calls_reserve_line, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {fill_gathering_lists_calls_reserve_line, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {fill_gathering_lists_calls_allocate, 1, {{-1, 205}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_construct_menu, 1, {{fill_gathering_lists_menu, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_load_menu, 2, {{fill_gathering_lists_menu, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_bind_four, 10, {{fill_gathering_lists_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_place_menu, 3, {{fill_gathering_lists_menu, 0}, {-1, 10}, {-1, 10}}, {-1, 0}},
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_battle, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_battle, 0}},
    {fill_gathering_lists_calls_allocate, 1, {{-1, 205}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_construct_menu, 1, {{fill_gathering_lists_menu, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_load_menu, 2, {{fill_gathering_lists_menu, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_bind_two, 6, {{fill_gathering_lists_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_place_menu, 3, {{fill_gathering_lists_menu, 0}, {-1, 10}, {-1, 10}}, {-1, 0}},
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_battle, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_battle, 0}},
    {fill_gathering_lists_calls_allocate, 1, {{-1, 205}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_construct_menu, 1, {{fill_gathering_lists_menu, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_load_menu, 2, {{fill_gathering_lists_menu, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_push_button, 4, {{fill_gathering_lists_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_place_menu, 3, {{fill_gathering_lists_menu, 0}, {-1, 10}, {-1, 10}}, {-1, 0}},
    {fill_gathering_lists_calls_type_query, 2, {{fill_gathering_lists_person, 0}, {-3, 0}}, {-1, 1}},
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_person, 0}},
    {fill_gathering_lists_calls_allocate, 1, {{-1, 205}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_construct_menu, 1, {{fill_gathering_lists_menu, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_load_menu, 2, {{fill_gathering_lists_menu, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_bind_three, 8, {{fill_gathering_lists_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_place_menu, 3, {{fill_gathering_lists_menu, 0}, {-1, 10}, {-1, 10}}, {-1, 0}},
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_person, 0}},
    {fill_gathering_lists_calls_reserve_line, 3, {{-2, 0}, {-1, 14}, {-1, 1}}, {-1, 0}},
    {fill_gathering_lists_calls_reserve_line, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {fill_gathering_lists_calls_allocate, 1, {{-1, 205}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_construct_menu, 1, {{fill_gathering_lists_menu, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_load_menu, 2, {{fill_gathering_lists_menu, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_bind_three, 8, {{fill_gathering_lists_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_place_menu, 3, {{fill_gathering_lists_menu, 0}, {-1, 10}, {-1, 10}}, {-1, 0}},
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_person, 0}},
    {fill_gathering_lists_calls_reserve_line, 3, {{-2, 0}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {fill_gathering_lists_calls_reserve_line, 3, {{-2, 0}, {-1, 9}, {-1, 1}}, {-1, 0}},
    {fill_gathering_lists_calls_allocate, 1, {{-1, 205}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_construct_menu, 1, {{fill_gathering_lists_menu, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_load_menu, 2, {{fill_gathering_lists_menu, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_bind_three, 8, {{fill_gathering_lists_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_place_menu, 3, {{fill_gathering_lists_menu, 0}, {-1, 10}, {-1, 10}}, {-1, 0}},
    {fill_gathering_lists_calls_type_query, 2, {{fill_gathering_lists_person, 0}, {-3, 0}}, {-1, 1}},
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_person, 0}},
    {fill_gathering_lists_calls_allocate, 1, {{-1, 205}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_construct_menu, 1, {{fill_gathering_lists_menu, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_load_menu, 2, {{fill_gathering_lists_menu, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_push_button, 4, {{fill_gathering_lists_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_place_menu, 3, {{fill_gathering_lists_menu, 0}, {-1, 10}, {-1, 10}}, {-1, 0}},
    {fill_gathering_lists_calls_type_query, 2, {{fill_gathering_lists_person, 0}, {-3, 0}}, {-1, 1}},
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_person, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_person, 0}},
    {fill_gathering_lists_calls_allocate, 1, {{-1, 205}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_construct_menu, 1, {{fill_gathering_lists_menu, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_load_menu, 2, {{fill_gathering_lists_menu, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_cast_row, 5, {{fill_gathering_lists_menu, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {fill_gathering_lists_menu, 0}},
    {fill_gathering_lists_calls_push_button, 4, {{fill_gathering_lists_menu, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {fill_gathering_lists_calls_place_menu, 3, {{fill_gathering_lists_menu, 0}, {-1, 10}, {-1, 10}}, {-1, 0}},
};
// End of reference cases jkgnvhskwn.

// Reference cases, generated: set hjjkqkjzgg, 2 cases. Do not edit by hand.
enum ButtonLineBuffer : int8_t { button_line_menu, button_line_child, button_line_methods, button_line_child_slot, button_line_line_slot, button_line_vec, button_line_lines, button_line_first_child };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonLineRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ButtonLineCase {
    const char* name{};
    ButtonLineRef owner{};
    uint32_t label{};
    uint32_t handler{};
    uint32_t stored{};
    ButtonLineRef menu_child_begin{};
    ButtonLineRef menu_child_end{};
    ButtonLineRef menu_child_cap{};
    ButtonLineRef menu_line_begin{};
    ButtonLineRef menu_line_end{};
    ButtonLineRef menu_line_cap{};
    ButtonLineRef child_methods{};
    uint32_t methods_label{};
    ButtonLineRef vec_first{};
    uint32_t lines_first{};
    ButtonLineRef first_child_methods{};
    /// Index into button_line_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into button_line_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ButtonLineCase button_line_cases[] = {
    {"empty menu", {button_line_menu, 0}, 100u, 200u, 300u, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {button_line_methods, 0}, 14720272u, {-1, 2880154539}, 3452816845u, {-1, 0}, 0, 27, 0, 9},
    {"second line", {button_line_menu, 0}, 101u, 201u, 301u, {button_line_vec, 0}, {button_line_vec, 4}, {-1, 939529480}, {button_line_lines, 0}, {button_line_lines, 4}, {-1, 939529736}, {button_line_methods, 0}, 14720272u, {button_line_first_child, 0}, 3452816845u, {button_line_methods, 0}, 27, 13, 9, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ButtonLineChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ButtonLineChange button_line_changes[] = {
    {button_line_menu, 166, 0x13},
    {button_line_menu, 168, 0x38},
    {button_line_menu, 169, 0x04},
    {button_line_menu, 170, 0x13},
    {button_line_menu, 172, 0x38},
    {button_line_menu, 173, 0x04},
    {button_line_menu, 174, 0x13},
    {button_line_menu, 176, 0x38},
    {button_line_menu, 182, 0x14},
    {button_line_menu, 184, 0x38},
    {button_line_menu, 185, 0x04},
    {button_line_menu, 186, 0x14},
    {button_line_menu, 188, 0x38},
    {button_line_menu, 189, 0x04},
    {button_line_menu, 190, 0x14},
    {button_line_menu, 192, 0x38},
    {button_line_menu, 193, 0x2c},
    {button_line_menu, 194, 0x01},
    {button_line_menu, 197, 0x01},
    {button_line_child_slot, 0, 0x00},
    {button_line_child_slot, 1, 0x11},
    {button_line_child_slot, 2, 0x00},
    {button_line_child_slot, 3, 0x38},
    {button_line_line_slot, 0, 0xc8},
    {button_line_line_slot, 1, 0x00},
    {button_line_line_slot, 2, 0x00},
    {button_line_line_slot, 3, 0x00},
    {button_line_menu, 169, 0x08},
    {button_line_menu, 185, 0x08},
    {button_line_menu, 193, 0x2d},
    {button_line_menu, 194, 0x01},
    {button_line_menu, 197, 0x01},
    {button_line_vec, 4, 0x00},
    {button_line_vec, 5, 0x11},
    {button_line_vec, 6, 0x00},
    {button_line_vec, 7, 0x38},
    {button_line_lines, 4, 0xc9},
    {button_line_lines, 5, 0x00},
    {button_line_lines, 6, 0x00},
    {button_line_lines, 7, 0x00},
};
enum ButtonLineCalled : uint8_t { button_line_calls_find_button, button_line_calls_allocate, button_line_calls_release, button_line_calls_set_pair, button_line_calls_set_colour, button_line_calls_label_child };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ButtonLineCall {
    ButtonLineCalled called{};
    uint8_t argument_count{};
    ButtonLineRef arguments[5]{};
    ButtonLineRef result{};
};
inline constexpr ButtonLineCall button_line_calls[] = {
    {button_line_calls_find_button, 3, {{button_line_menu, 0}, {-2, 0}, {-3, 0}}, {button_line_child, 0}},
    {button_line_calls_allocate, 1, {{-1, 4}}, {button_line_child_slot, 0}},
    {button_line_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {button_line_calls_set_pair, 3, {{button_line_child, 0}, {-1, 1}, {-1, 4294967295}}, {-1, 0}},
    {button_line_calls_set_pair, 3, {{button_line_child, 0}, {-1, 2}, {-1, 4294967295}}, {-1, 0}},
    {button_line_calls_set_colour, 5, {{button_line_child, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 255}}, {-1, 0}},
    {button_line_calls_label_child, 3, {{button_line_child, 0}, {-1, 100}, {-1, 0}}, {-1, 0}},
    {button_line_calls_allocate, 1, {{-1, 4}}, {button_line_line_slot, 0}},
    {button_line_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {button_line_calls_find_button, 3, {{button_line_menu, 0}, {-2, 0}, {-3, 0}}, {button_line_child, 0}},
    {button_line_calls_set_pair, 3, {{button_line_first_child, 0}, {-1, 1}, {-1, 4294967295}}, {-1, 0}},
    {button_line_calls_set_pair, 3, {{button_line_first_child, 0}, {-1, 2}, {-1, 4294967295}}, {-1, 0}},
    {button_line_calls_set_colour, 5, {{button_line_first_child, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 255}}, {-1, 0}},
    {button_line_calls_label_child, 3, {{button_line_first_child, 0}, {-1, 101}, {-1, 0}}, {-1, 0}},
};
// End of reference cases hjjkqkjzgg.
// clang-format on

namespace {

using oa::kingdoms::KingdomsMoviePlayer;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::ui::frontend::objects::BattleRow;
using oa::kingdoms::ui::frontend::objects::BlankChild;
using oa::kingdoms::ui::frontend::objects::BlankList;
using oa::kingdoms::ui::frontend::objects::BlankListNode;
using oa::kingdoms::ui::frontend::objects::BlankObject;
using oa::kingdoms::ui::frontend::objects::ButtonMenuHooks;
using oa::kingdoms::ui::frontend::objects::DeskSize;
using oa::kingdoms::ui::frontend::objects::GatheringHooks;
using oa::kingdoms::ui::frontend::objects::GatheringRow;
using oa::kingdoms::ui::frontend::objects::GatheringScreen;
using oa::kingdoms::ui::frontend::objects::k_house_limit;
using oa::kingdoms::ui::frontend::objects::k_menu_bytes;
using oa::kingdoms::ui::frontend::objects::ListRowKind;
using oa::kingdoms::ui::frontend::objects::ListWidget;
using oa::kingdoms::ui::frontend::objects::MoviePlayerHooks;
using oa::kingdoms::ui::frontend::objects::ObjectStore;
using oa::kingdoms::ui::frontend::objects::PeopleRow;
using oa::kingdoms::ui::frontend::objects::RightClickMenu;
using oa::kingdoms::ui::frontend::objects::ui_alloc_child_once;
using oa::kingdoms::ui::frontend::objects::ui_fill_boneyards_lists;
using oa::kingdoms::ui::frontend::objects::ui_init_blank_object;
using oa::kingdoms::ui::frontend::objects::ui_init_movie_player;
using oa::kingdoms::ui::frontend::objects::ui_push_button_child;

constexpr uint8_t k_kept = 0xa5;

// The store the tests hand to the routines: one span of bytes, each block's
// reference its byte address past the base.
constexpr oa_ref32 k_arena_base = 0x00010000u;
constexpr uint32_t k_arena_bytes = 0x4000u;

struct Arena {
    std::vector<uint8_t> bytes = std::vector<uint8_t>(k_arena_bytes, k_kept);
    uint32_t used = 0;
    // Allocations that still succeed; -1 lets every one succeed.
    int allow = -1;
    // A request of exactly this many bytes gets 0.
    uint32_t refuse_size = 0;
    std::vector<uint32_t> sizes;
    int stray_reads = 0;
};

Arena g_arena;
uint8_t g_stray[0x200]{};

oa_ref32 arena_allocate(void*, uint32_t bytes) {
    g_arena.sizes.push_back(bytes);
    if (g_arena.allow == 0)
        return 0;
    if (g_arena.allow > 0)
        g_arena.allow -= 1;
    if (g_arena.refuse_size != 0 && bytes == g_arena.refuse_size)
        return 0;
    const uint32_t start = (g_arena.used + 15u) & ~15u;
    if (start + bytes > k_arena_bytes)
        return 0;
    g_arena.used = start + bytes;
    return k_arena_base + start;
}

uint8_t* arena_bytes(void*, oa_ref32 block) {
    if (block < k_arena_base || block - k_arena_base >= g_arena.used) {
        g_arena.stray_reads += 1;
        return g_stray;
    }
    return g_arena.bytes.data() + (block - k_arena_base);
}

ObjectStore arena_store() {
    ObjectStore store;
    store.allocate = arena_allocate;
    store.bytes = arena_bytes;
    return store;
}

template <typename Record>
Record arena_read(oa_ref32 at) {
    Record record{};
    std::memcpy(&record, arena_bytes(nullptr, at), sizeof record);
    return record;
}

template <typename Record>
void arena_write(oa_ref32 at, const Record& record) {
    std::memcpy(arena_bytes(nullptr, at), &record, sizeof record);
}

// The widgets the screen's words name, resolved the way the screen's owner does.
constexpr oa_ref32 k_chat_widget = 0x7100u;
constexpr oa_ref32 k_people_widget = 0x7104u;
constexpr oa_ref32 k_battle_widget = 0x7108u;
constexpr oa_ref32 k_typed_widget = 0x710cu;

struct WidgetSet {
    ListWidget* chat = nullptr;
    ListWidget* people = nullptr;
    ListWidget* battle = nullptr;
    ListWidget* typed = nullptr;
};

WidgetSet g_widgets;
ListWidget g_stray_widget;
int g_widget_misses = 0;

ListWidget* bound_widget(oa_ref32 reference) {
    if (reference == k_chat_widget)
        return g_widgets.chat;
    if (reference == k_people_widget)
        return g_widgets.people;
    if (reference == k_battle_widget)
        return g_widgets.battle;
    if (reference == k_typed_widget)
        return g_widgets.typed;
    return nullptr;
}

ListWidget& resolve_widget(void*, oa_ref32 reference) {
    ListWidget* widget = bound_widget(reference);
    if (widget == nullptr) {
        g_widget_misses += 1;
        return g_stray_widget;
    }
    return *widget;
}

void use_chat(GatheringScreen& screen, ListWidget& widget) {
    screen.chat_widget = k_chat_widget;
    g_widgets = WidgetSet{};
    g_widgets.chat = &widget;
}

void use_people(GatheringScreen& screen, ListWidget& widget) {
    screen.people_widget = k_people_widget;
    g_widgets = WidgetSet{};
    g_widgets.people = &widget;
}

void use_battle(GatheringScreen& screen, ListWidget& widget) {
    screen.battle_widget = k_battle_widget;
    g_widgets = WidgetSet{};
    g_widgets.battle = &widget;
}

void use_typed(GatheringScreen& screen, ListWidget& widget) {
    screen.typed_widget = k_typed_widget;
    g_widgets = WidgetSet{};
    g_widgets.typed = &widget;
}

// The rows' references, as the list that owns them issues them.
constexpr oa_ref32 k_person_ref = 0x8100u;
constexpr oa_ref32 k_battle_ref = 0x8200u;
constexpr oa_ref32 k_found_child = 0x9100u;
constexpr oa_ref32 k_existing_child = 0x9200u;

GatheringRow person_row(PeopleRow& person, ListRowKind kind) {
    return GatheringRow{k_person_ref, &person, kind};
}

GatheringRow battle_row(BattleRow& battle, ListRowKind kind) {
    return GatheringRow{k_battle_ref, &battle, kind};
}

struct MenuLog {
    int constructed = 0;
    int loaded = 0;
    const char* file = nullptr;
    std::vector<const char*> texts;
    std::vector<uint32_t> actions;
    uint32_t close_action = 0;
    int bind_kind = 0;
    oa_ref32 bound_menu = 0;
    int placed = 0;
    oa_ref32 placed_menu = 0;
    int place_x = 0;
    int place_y = 0;
    std::vector<const char*> queries;
    std::vector<oa_ref32> query_rows;
    int people_answer = 1;
    int battle_answer = 0;
    int width = 0;
    int height = 0;
    uint32_t line_at_load = 0;
    oa_ref32 menu = 0;
    std::string formatted;
    const char* found_name = nullptr;
    oa_ref32 found_menu = 0;
    oa_ref32 button_child = 0;
    int pairs = 0;
    int pair_which[2]{};
    int pair_value[2]{};
    oa_ref32 pair_child[2]{};
    int colours = 0;
    int colour[4]{};
    oa_ref32 colour_target = 0;
    const char* label = nullptr;
    int labels = 0;
    int label_trailing = -1;
    oa_ref32 label_target = 0;
};

MenuLog g_log;
uint32_t g_opener_seen = 0;
uint32_t g_driver_seen = 0;

void reset_log() {
    g_log = MenuLog{};
    g_arena = Arena{};
    g_widget_misses = 0;
}

void construct_menu(void*, oa_ref32 menu) {
    g_log.constructed += 1;
    // The base constructor leaves the window and both vectors empty.
    arena_write(menu, RightClickMenu{});
}

void load_menu(void*, oa_ref32 menu, const char* file) {
    g_log.loaded += 1;
    g_log.file = file;
    g_log.menu = menu;
    if (menu == 0)
        return;
    RightClickMenu record = arena_read<RightClickMenu>(menu);
    g_log.line_at_load = record.line_count;
    record.window.width = g_log.width;
    record.window.height = g_log.height;
    arena_write(menu, record);
}

void bind_two(
    void*,
    oa_ref32 menu,
    const char* first,
    uint32_t first_action,
    const char* second,
    uint32_t second_action,
    uint32_t close_action
) {
    g_log.bind_kind = 2;
    g_log.bound_menu = menu;
    g_log.texts = {first, second};
    g_log.actions = {first_action, second_action};
    g_log.close_action = close_action;
}

void bind_three(
    void*,
    oa_ref32 menu,
    const char* first,
    uint32_t first_action,
    const char* second,
    uint32_t second_action,
    const char* third,
    uint32_t third_action,
    uint32_t close_action
) {
    g_log.bind_kind = 3;
    g_log.bound_menu = menu;
    g_log.texts = {first, second, third};
    g_log.actions = {first_action, second_action, third_action};
    g_log.close_action = close_action;
}

void bind_four(
    void*,
    oa_ref32 menu,
    const char* first,
    uint32_t first_action,
    const char* second,
    uint32_t second_action,
    const char* third,
    uint32_t third_action,
    const char* fourth,
    uint32_t fourth_action,
    uint32_t close_action
) {
    g_log.bind_kind = 4;
    g_log.bound_menu = menu;
    g_log.texts = {first, second, third, fourth};
    g_log.actions = {first_action, second_action, third_action, fourth_action};
    g_log.close_action = close_action;
}

int g_desktop_w = 0;
int g_desktop_h = 0;

void place_menu(void*, oa_ref32 menu, int x, int y) {
    g_log.placed += 1;
    g_log.placed_menu = menu;
    g_log.place_x = x;
    g_log.place_y = y;
}

int row_matches(void*, oa_ref32 row, const char* type_name) {
    g_log.queries.push_back(type_name);
    g_log.query_rows.push_back(row);
    if (type_name != nullptr && std::strcmp(type_name, "BYPeopleListItem") == 0)
        return g_log.people_answer;
    if (type_name != nullptr && std::strcmp(type_name, "BYBattleListItem") == 0)
        return g_log.battle_answer;
    return 0;
}

oa_ref32 find_button(void*, oa_ref32 menu, char* text, const char* name) {
    g_log.formatted = text == nullptr ? "" : text;
    g_log.found_name = name;
    g_log.found_menu = menu;
    if (g_log.bind_kind == 0)
        g_log.bind_kind = 1;
    return g_log.button_child;
}

void set_pair(void*, oa_ref32 child, int which, int value) {
    if (g_log.pairs < 2) {
        g_log.pair_which[g_log.pairs] = which;
        g_log.pair_value[g_log.pairs] = value;
        g_log.pair_child[g_log.pairs] = child;
    }
    g_log.pairs += 1;
}

void set_colour(void*, oa_ref32 child, int red, int green, int blue, int alpha) {
    g_log.colour_target = child;
    g_log.colour[0] = red;
    g_log.colour[1] = green;
    g_log.colour[2] = blue;
    g_log.colour[3] = alpha;
    g_log.colours += 1;
}

void label_child(void*, oa_ref32 child, const char* label, int trailing) {
    g_log.label_target = child;
    g_log.label = label;
    g_log.labels += 1;
    g_log.label_trailing = trailing;
}

ButtonMenuHooks button_hooks() {
    ButtonMenuHooks hooks;
    hooks.find_button = find_button;
    hooks.set_pair = set_pair;
    hooks.set_colour = set_colour;
    hooks.label_child = label_child;
    return hooks;
}

GatheringHooks bare_hooks() {
    GatheringHooks hooks;
    hooks.construct_menu = construct_menu;
    hooks.load_menu = load_menu;
    hooks.bind_two = bind_two;
    hooks.bind_three = bind_three;
    hooks.bind_four = bind_four;
    hooks.place_menu = place_menu;
    hooks.row_matches = row_matches;
    hooks.widget = resolve_widget;
    hooks.buttons = button_hooks();
    return hooks;
}

GatheringHooks gathering_hooks() {
    GatheringHooks hooks = bare_hooks();
    hooks.view_profile = 101;
    hooks.toggle_whisper = 102;
    hooks.toggle_mute = 103;
    hooks.invite_house = 104;
    hooks.view_gathering = 106;
    hooks.enter_gathering = 107;
    hooks.hide_gathering = 108;
    hooks.go_to = 109;
    hooks.page_person = 110;
    hooks.find_battle = 111;
    hooks.view_battle = 112;
    hooks.join_battle = 113;
    hooks.close_menu = 114;
    hooks.darien = 115;
    hooks.go_to_server = 116;
    return hooks;
}

void fill_lists(
    GatheringScreen& screen,
    int origin_x,
    int origin_y,
    int kind,
    const GatheringRow& row,
    const GatheringHooks& hooks
) {
    ui_fill_boneyards_lists(
        screen,
        origin_x,
        origin_y,
        kind,
        row,
        DeskSize{g_desktop_w, g_desktop_h},
        arena_store(),
        hooks
    );
    OA_CHECK(g_widget_misses == 0);
    OA_CHECK(g_arena.stray_reads == 0);
}

// The menu the last load received, read from the store.
bool logged_menu(RightClickMenu& record) {
    OA_CHECK(g_log.menu != 0);
    if (g_log.menu == 0)
        return false;
    record = arena_read<RightClickMenu>(g_log.menu);
    return true;
}

// One entry of a menu vector whose block starts at `begin`.
uint32_t vector_entry(oa_ref32 begin, uint32_t index) {
    OA_CHECK(begin != 0);
    if (begin == 0)
        return 0;
    return arena_read<uint32_t>(begin + 4u * index);
}

uint32_t logged_command(uint32_t index) {
    RightClickMenu record;
    if (!logged_menu(record))
        return 0xffffffffu;
    OA_CHECK(record.command_end - record.command_begin > 4u * index);
    return vector_entry(record.command_begin, index);
}

uint32_t logged_close_command() {
    RightClickMenu record;
    if (!logged_menu(record))
        return 0xffffffffu;
    return record.close_command;
}

void check_line_count(uint32_t lines) {
    RightClickMenu record;
    if (logged_menu(record))
        OA_CHECK(record.line_count == lines);
}

// A word of a recorded buffer after the call: changed bytes from the block,
// the others the buffer's fill byte.
template <typename Change>
uint32_t
recorded_word(const Change* changes, uint32_t count, int8_t buffer, uint32_t offset, uint8_t fill) {
    uint32_t value = 0;
    for (uint32_t byte = 0; byte < 4; ++byte)
        value |= static_cast<uint32_t>(fill) << (byte * 8);
    for (uint32_t i = 0; i < count; ++i) {
        if (changes[i].buffer != buffer)
            continue;
        if (changes[i].offset < offset || changes[i].offset >= offset + 4)
            continue;
        const uint32_t shift = (changes[i].offset - offset) * 8;
        value = (value & ~(0xffu << shift)) | (static_cast<uint32_t>(changes[i].value) << shift);
    }
    return value;
}

// Whether the recorded call wrote any byte of the word at `offset`.
template <typename Change>
bool recorded_write(const Change* changes, uint32_t count, int8_t buffer, uint32_t offset) {
    for (uint32_t i = 0; i < count; ++i) {
        if (changes[i].buffer == buffer && changes[i].offset >= offset &&
            changes[i].offset < offset + 4)
            return true;
    }
    return false;
}

void check_text(std::size_t index, const char* text) {
    OA_CHECK(index < g_log.texts.size());
    if (index < g_log.texts.size() && g_log.texts[index] != nullptr && text != nullptr)
        OA_CHECK(std::strcmp(g_log.texts[index], text) == 0);
}

void check_action(std::size_t index, uint32_t action) {
    OA_CHECK(index < g_log.actions.size());
    if (index < g_log.actions.size())
        OA_CHECK(g_log.actions[index] == action);
}

bool file_is(const char* name) {
    OA_CHECK(g_log.file != nullptr);
    if (g_log.file == nullptr || name == nullptr)
        return false;
    return std::strcmp(g_log.file, name) == 0;
}

bool label_is(const char* text) {
    OA_CHECK(g_log.label != nullptr);
    if (g_log.label == nullptr || text == nullptr)
        return false;
    return std::strcmp(g_log.label, text) == 0;
}

void check_recorded_calls(const FillGatheringListsCase& item) {
    int creates = 0;
    int constructs = 0;
    int loads = 0;
    int places = 0;
    int queries = 0;
    int reserves = 0;
    int binds = 0;
    for (uint32_t i = 0; i < item.call_count; ++i) {
        const FillGatheringListsCall& call = fill_gathering_lists_calls[item.first_call + i];
        switch (call.called) {
        case fill_gathering_lists_calls_cast_row:
        case fill_gathering_lists_calls_release:
            break;
        case fill_gathering_lists_calls_reserve_line:
            OA_CHECK(g_log.texts.size() > static_cast<std::size_t>(reserves + 1));
            if (g_log.texts.size() > static_cast<std::size_t>(reserves + 1) &&
                g_log.texts[static_cast<std::size_t>(reserves + 1)] != nullptr) {
                OA_CHECK(
                    std::strlen(g_log.texts[static_cast<std::size_t>(reserves + 1)]) ==
                    static_cast<std::size_t>(call.arguments[1].offset)
                );
            }
            reserves += 1;
            break;
        case fill_gathering_lists_calls_allocate:
            OA_CHECK(call.arguments[0].offset == k_menu_bytes);
            OA_CHECK(!g_arena.sizes.empty());
            if (!g_arena.sizes.empty())
                OA_CHECK(g_arena.sizes[0] == static_cast<uint32_t>(call.arguments[0].offset));
            creates += 1;
            break;
        case fill_gathering_lists_calls_construct_menu:
            constructs += 1;
            break;
        case fill_gathering_lists_calls_load_menu:
            loads += 1;
            break;
        case fill_gathering_lists_calls_bind_two:
            OA_CHECK(g_log.bind_kind == 2);
            OA_CHECK(g_log.bound_menu == g_log.menu);
            binds += 1;
            break;
        case fill_gathering_lists_calls_bind_three:
            OA_CHECK(g_log.bind_kind == 3);
            OA_CHECK(g_log.bound_menu == g_log.menu);
            binds += 1;
            break;
        case fill_gathering_lists_calls_bind_four:
            OA_CHECK(g_log.bind_kind == 4);
            OA_CHECK(g_log.bound_menu == g_log.menu);
            binds += 1;
            break;
        case fill_gathering_lists_calls_push_button:
            OA_CHECK(g_log.bind_kind == 1);
            OA_CHECK(g_log.found_menu == g_log.menu);
            binds += 1;
            break;
        case fill_gathering_lists_calls_place_menu:
            OA_CHECK(g_log.placed == 1);
            OA_CHECK(g_log.placed_menu == g_log.menu);
            OA_CHECK(g_log.place_x == static_cast<int>(call.arguments[1].offset));
            OA_CHECK(g_log.place_y == static_cast<int>(call.arguments[2].offset));
            places += 1;
            break;
        case fill_gathering_lists_calls_type_query:
            queries += 1;
            break;
        }
    }
    OA_CHECK(creates == g_log.constructed);
    OA_CHECK(constructs == g_log.constructed);
    OA_CHECK(loads == g_log.loaded);
    OA_CHECK(places == g_log.placed);
    OA_CHECK(queries == static_cast<int>(g_log.queries.size()));
    for (oa_ref32 row : g_log.query_rows)
        OA_CHECK(row == k_person_ref || row == k_battle_ref);
    OA_CHECK(binds == (g_log.bind_kind == 0 ? 0 : 1));
    OA_CHECK(g_log.close_action == 0 || g_log.close_action == 114);
}

// The row words the program wrote hold the row's reference; the others stay 0.
void check_recorded_rows(
    const FillGatheringListsCase& item,
    const GatheringScreen& screen,
    const ListWidget* widget,
    oa_ref32 row
) {
    const FillGatheringListsChange* changes = fill_gathering_lists_changes + item.first_change;
    const uint32_t count = item.change_count;
    const int8_t gathering = fill_gathering_lists_gathering;
    OA_CHECK(screen.chat_row == (recorded_write(changes, count, gathering, 0x1f4) ? row : 0u));
    OA_CHECK(screen.people_row == (recorded_write(changes, count, gathering, 0x1f8) ? row : 0u));
    OA_CHECK(screen.battle_row == (recorded_write(changes, count, gathering, 0x1fc) ? row : 0u));
    const bool slot_a0 = recorded_write(changes, count, fill_gathering_lists_widget, 0xa0);
    const bool slot_b4 = recorded_write(changes, count, fill_gathering_lists_widget, 0xb4);
    OA_CHECK(widget != nullptr || (!slot_a0 && !slot_b4));
    if (widget == nullptr)
        return;
    OA_CHECK(widget->people_slot == (slot_a0 ? row : 0u));
    OA_CHECK(widget->chat_slot == (slot_b4 ? row : 0u));
}

void check_menu_case(const FillGatheringListsCase& item) {
    reset_log();
    g_desktop_w = item.match_desktop_width;
    g_desktop_h = item.match_desktop_height;
    if (item.call_count > 0) {
        const uint8_t fill = 0x5a;
        const FillGatheringListsChange* changes = fill_gathering_lists_changes + item.first_change;
        g_log.width = static_cast<int32_t>(
            recorded_word(changes, item.change_count, fill_gathering_lists_menu, 12, fill)
        );
        g_log.height = static_cast<int32_t>(
            recorded_word(changes, item.change_count, fill_gathering_lists_menu, 16, fill)
        );
    }
    GatheringScreen screen{};
    ListWidget widget{};
    g_widgets = WidgetSet{};
    if (item.gathering_chat_widget.buffer == fill_gathering_lists_widget)
        use_chat(screen, widget);
    if (item.gathering_people_widget.buffer == fill_gathering_lists_widget)
        use_people(screen, widget);
    if (item.gathering_battle_widget.buffer == fill_gathering_lists_widget)
        use_battle(screen, widget);
    if (item.gathering_typed_widget.buffer == fill_gathering_lists_widget)
        use_typed(screen, widget);
    const bool has_widget = g_widgets.chat != nullptr || g_widgets.people != nullptr ||
                            g_widgets.battle != nullptr || g_widgets.typed != nullptr;
    screen.house_id = item.gathering_house_id;
    screen.house_flag = item.gathering_house_flag;
    PeopleRow person{};
    person.invite = item.person_invite;
    person.muted = item.person_muted;
    person.whisper_locked = item.person_whisper_locked;
    person.flags = item.person_flags;
    person.status = item.person_status;
    BattleRow fight{};
    fight.code = item.battle_code;
    fight.joinable = item.battle_joinable;
    ListRowKind row_kind = ListRowKind::other;
    if (item.kind == 1)
        row_kind = ListRowKind::people;
    else if (item.kind == 2)
        row_kind = ListRowKind::chat;
    else if (item.kind == 3)
        row_kind = ListRowKind::battle;
    const bool battle = item.kind == 3 || item.row.buffer == fill_gathering_lists_battle;
    const GatheringRow row = battle ? battle_row(fight, row_kind) : person_row(person, row_kind);
    g_log.button_child = k_found_child;
    GatheringHooks hooks = gathering_hooks();
    fill_lists(screen, item.origin_x, item.origin_y, item.kind, row, hooks);
    check_recorded_calls(item);
    check_recorded_rows(item, screen, has_widget ? &widget : nullptr, row.reference);
    if (item.kind == 0) {
        OA_CHECK(g_log.loaded == 0);
        return;
    }
    const bool invite = item.gathering_house_flag != 0 && item.gathering_house_id != 0 &&
                        item.gathering_house_id < k_house_limit && item.person_invite == 0;
    const char* whisper = item.person_whisper_locked == 0 ? "Whisper Lock" : "Whisper UnLock";
    const char* mute = item.person_muted == 0 ? "Mute User" : "Un-Mute User";
    if (item.kind == 2) {
        OA_CHECK(file_is("RC3Line.gui"));
        check_line_count(3);
        check_text(0, "View Gathering");
        check_text(1, "Enter Gathering");
        check_text(2, "Hide Gathering");
        check_action(0, hooks.view_gathering);
        check_action(1, hooks.enter_gathering);
        check_action(2, hooks.hide_gathering);
        OA_CHECK(screen.chat_row == k_person_ref);
        OA_CHECK(widget.chat_slot == k_person_ref);
        OA_CHECK(widget.people_slot == 0);
        return;
    }
    if (item.kind == 1 && invite) {
        OA_CHECK(file_is("RC4Line.gui"));
        check_line_count(4);
        check_text(0, "View Profile");
        check_text(1, whisper);
        check_text(2, mute);
        check_text(3, "Invite into House");
        check_action(0, hooks.view_profile);
        check_action(1, hooks.toggle_whisper);
        check_action(2, hooks.toggle_mute);
        check_action(3, hooks.invite_house);
        OA_CHECK(screen.people_row == k_person_ref);
        OA_CHECK(widget.people_slot == k_person_ref);
        return;
    }
    if (item.kind == 1) {
        OA_CHECK(file_is("RC3Line.gui"));
        check_line_count(3);
        check_text(0, "View Profile");
        check_text(1, whisper);
        check_text(2, mute);
        OA_CHECK(g_log.bind_kind == 3);
        OA_CHECK(screen.people_row == k_person_ref);
        OA_CHECK(widget.people_slot == k_person_ref);
        return;
    }
    if (item.kind == 3 && item.battle_joinable == 1) {
        OA_CHECK(file_is("RC2Line.gui"));
        check_line_count(2);
        check_text(0, "View Battle");
        check_text(1, "Join Battle");
        check_action(0, hooks.view_battle);
        check_action(1, hooks.join_battle);
        OA_CHECK(screen.battle_row == k_battle_ref);
        OA_CHECK(widget.people_slot == k_battle_ref);
        OA_CHECK(widget.chat_slot == 0);
        return;
    }
    if (item.kind == 3) {
        OA_CHECK(label_is("View Battle"));
        OA_CHECK(logged_command(0) == hooks.view_battle);
        OA_CHECK(logged_close_command() == hooks.close_menu);
        check_line_count(1);
        OA_CHECK(screen.battle_row == k_battle_ref);
        OA_CHECK(widget.people_slot == k_battle_ref);
        return;
    }
    const bool listed = ((item.person_flags >> 13) & 1u) != 0;
    OA_CHECK(item.kind == 4);
    OA_CHECK(g_log.queries.size() >= 1);
    if (!g_log.queries.empty() && g_log.queries[0] != nullptr)
        OA_CHECK(std::strcmp(g_log.queries[0], "BYPeopleListItem") == 0);
    if (listed && item.gathering_house_flag == 0 && item.person_status != 0 &&
        item.person_status != 5) {
        OA_CHECK(label_is("Darien Crusades"));
        OA_CHECK(logged_command(0) == hooks.darien);
        OA_CHECK(screen.people_row == k_person_ref);
        OA_CHECK(widget.people_slot == 0);
        return;
    }
    if (item.person_status == 1) {
        OA_CHECK(file_is("RC3Line.gui"));
        check_line_count(3);
        check_text(0, "View Profile");
        check_text(1, "Go to");
        check_text(2, "Page Person");
        check_action(0, hooks.view_profile);
        check_action(1, hooks.go_to);
        check_action(2, hooks.page_person);
        OA_CHECK(screen.people_row == k_person_ref);
        OA_CHECK(widget.people_slot == k_person_ref);
        return;
    }
    if (item.person_status == 4) {
        OA_CHECK(label_is("Go to Server"));
        OA_CHECK(logged_command(0) == hooks.go_to_server);
        OA_CHECK(logged_close_command() == hooks.close_menu);
        OA_CHECK(screen.people_row == k_person_ref);
        OA_CHECK(widget.people_slot == k_person_ref);
        return;
    }
    OA_CHECK(false);
}

void check_menus() {
    int seen = 0;
    for (const FillGatheringListsCase& item : fill_gathering_lists_cases) {
        check_menu_case(item);
        seen += 1;
    }
    OA_CHECK(seen == static_cast<int>(std::size(fill_gathering_lists_cases)));
    reset_log();
}

// A menu block in the store, laid out as the base constructor leaves it.
oa_ref32 make_menu() {
    const oa_ref32 menu = arena_allocate(nullptr, static_cast<uint32_t>(k_menu_bytes));
    arena_write(menu, RightClickMenu{});
    return menu;
}

// A vector block holding `count` entries of `entries`, and the menu pointing at it.
void fill_vector(oa_ref32 menu, bool commands, const uint32_t* entries, uint32_t count) {
    const oa_ref32 block = arena_allocate(nullptr, 16);
    for (uint32_t i = 0; i < count; ++i)
        arena_write<uint32_t>(block + 4u * i, entries[i]);
    RightClickMenu record = arena_read<RightClickMenu>(menu);
    if (commands) {
        record.command_begin = block;
        record.command_end = block + 4u * count;
        record.command_capacity = block + 16u;
    } else {
        record.button_begin = block;
        record.button_end = block + 4u * count;
        record.button_capacity = block + 16u;
    }
    arena_write(menu, record);
}

void check_button() {
    OA_CHECK(std::size(push_button_child_cases) == 1);
    const PushButtonChildCase& item = push_button_child_cases[0];
    const PushButtonChildChange* changes = push_button_child_changes + item.first_change;
    const uint32_t count = item.change_count;
    reset_log();
    g_log.button_child = k_found_child;
    const oa_ref32 menu = make_menu();
    static const char label[] = "View Battle";
    // The label goes to the child as the caller passed it.
    OA_CHECK(push_button_child_calls[7].arguments[1].offset == item.label);
    ui_push_button_child(menu, label, item.handler, item.stored, arena_store(), button_hooks());
    OA_CHECK(g_arena.stray_reads == 0);
    const RightClickMenu after = arena_read<RightClickMenu>(menu);
    OA_CHECK(after.line_count == recorded_word(changes, count, push_button_child_menu, 0xc5, 0));
    OA_CHECK(after.close_command == recorded_word(changes, count, push_button_child_menu, 0xc1, 0));
    OA_CHECK(after.close_command == item.stored);
    // One entry in each vector: the end is four bytes past the block.
    const uint32_t button_used = recorded_word(changes, count, push_button_child_menu, 0xa9, 0) -
                                 recorded_word(changes, count, push_button_child_menu, 0xa5, 0);
    const uint32_t command_used = recorded_word(changes, count, push_button_child_menu, 0xb9, 0) -
                                  recorded_word(changes, count, push_button_child_menu, 0xb5, 0);
    OA_CHECK(button_used == 4);
    OA_CHECK(after.button_begin != 0);
    OA_CHECK(after.button_end - after.button_begin == button_used);
    OA_CHECK(after.command_begin != 0);
    OA_CHECK(after.command_end - after.command_begin == command_used);
    // Each block holds the four entries the binders can add.
    OA_CHECK(after.button_capacity - after.button_begin == 16);
    OA_CHECK(after.command_capacity - after.command_begin == 16);
    OA_CHECK(g_arena.sizes.size() == 3);
    if (g_arena.sizes.size() == 3) {
        OA_CHECK(g_arena.sizes[1] == 16);
        OA_CHECK(g_arena.sizes[2] == 16);
    }
    OA_CHECK(push_button_child_calls[1].result.buffer == push_button_child_child);
    OA_CHECK(vector_entry(after.button_begin, 0) == k_found_child);
    OA_CHECK(
        vector_entry(after.command_begin, 0) ==
        recorded_word(changes, count, push_button_child_line_slot, 0, 0xcd)
    );
    OA_CHECK(vector_entry(after.command_begin, 0) == item.handler);
    OA_CHECK(push_button_child_calls[0].arguments[2].offset == 1);
    OA_CHECK(g_log.formatted.size() == 1 && g_log.formatted[0] == '1');
    OA_CHECK(g_log.found_name != nullptr && std::strcmp(g_log.found_name, "Button") == 0);
    OA_CHECK(g_log.found_menu == menu);
    OA_CHECK(g_log.pairs == 2);
    OA_CHECK(g_log.pair_child[0] == k_found_child);
    OA_CHECK(g_log.pair_child[1] == k_found_child);
    OA_CHECK(
        g_log.pair_which[0] == static_cast<int>(push_button_child_calls[4].arguments[1].offset)
    );
    OA_CHECK(
        g_log.pair_value[0] == static_cast<int>(push_button_child_calls[4].arguments[2].offset)
    );
    OA_CHECK(
        g_log.pair_which[1] == static_cast<int>(push_button_child_calls[5].arguments[1].offset)
    );
    OA_CHECK(
        g_log.pair_value[1] == static_cast<int>(push_button_child_calls[5].arguments[2].offset)
    );
    OA_CHECK(g_log.colours == 1);
    OA_CHECK(g_log.colour_target == k_found_child);
    OA_CHECK(g_log.colour[0] == static_cast<int>(push_button_child_calls[6].arguments[1].offset));
    OA_CHECK(g_log.colour[1] == static_cast<int>(push_button_child_calls[6].arguments[2].offset));
    OA_CHECK(g_log.colour[2] == static_cast<int>(push_button_child_calls[6].arguments[3].offset));
    OA_CHECK(g_log.colour[3] == static_cast<int>(push_button_child_calls[6].arguments[4].offset));
    OA_CHECK(g_log.labels == 1);
    OA_CHECK(g_log.label == label);
    OA_CHECK(
        g_log.label_trailing == static_cast<int>(push_button_child_calls[7].arguments[2].offset)
    );
    OA_CHECK(g_log.label_target == k_found_child);
    reset_log();
}

void check_button_on_the_existing_child() {
    const ButtonLineCase& recorded = button_line_cases[1];
    const ButtonLineChange* changes = button_line_changes + recorded.first_change;
    reset_log();
    const oa_ref32 menu = make_menu();
    const uint32_t child = k_existing_child;
    const uint32_t command = 0x51u;
    fill_vector(menu, false, &child, 1);
    fill_vector(menu, true, &command, 1);
    g_log.button_child = k_found_child;
    static const char label[] = "Go to Server";
    ui_push_button_child(
        menu, label, recorded.handler, recorded.stored, arena_store(), button_hooks()
    );
    OA_CHECK(g_arena.stray_reads == 0);
    OA_CHECK(recorded.label == 101u);
    OA_CHECK(recorded.handler == 201u);
    OA_CHECK(recorded.call_count == 5);
    const ButtonLineCall& looked = button_line_calls[recorded.first_call];
    OA_CHECK(looked.called == button_line_calls_find_button);
    OA_CHECK(looked.result.buffer == button_line_child);
    OA_CHECK(
        button_line_calls[recorded.first_call + 1].arguments[0].buffer == button_line_first_child
    );
    OA_CHECK(
        button_line_calls[recorded.first_call + 1].arguments[0].buffer != looked.result.buffer
    );
    OA_CHECK(
        button_line_calls[recorded.first_call + 2].arguments[0].buffer == button_line_first_child
    );
    OA_CHECK(button_line_calls[recorded.first_call + 3].called == button_line_calls_set_colour);
    OA_CHECK(
        button_line_calls[recorded.first_call + 3].arguments[0].buffer == button_line_first_child
    );
    OA_CHECK(button_line_calls[recorded.first_call + 4].called == button_line_calls_label_child);
    OA_CHECK(
        button_line_calls[recorded.first_call + 4].arguments[0].buffer == button_line_first_child
    );
    OA_CHECK(button_line_calls[recorded.first_call + 4].arguments[1].offset == recorded.label);
    OA_CHECK(g_log.formatted.size() == 1 && static_cast<unsigned char>(g_log.formatted[0]) == 0x31);
    const RightClickMenu after = arena_read<RightClickMenu>(menu);
    OA_CHECK(
        after.line_count == recorded_word(changes, recorded.change_count, button_line_menu, 0xc5, 0)
    );
    OA_CHECK(
        after.close_command ==
        recorded_word(changes, recorded.change_count, button_line_menu, 0xc1, 0)
    );
    // The recorded call moves each end from four to eight bytes past its block.
    OA_CHECK(after.button_end - after.button_begin == 8);
    OA_CHECK(after.command_end - after.command_begin == 8);
    OA_CHECK(vector_entry(after.button_begin, 0) == k_existing_child);
    OA_CHECK(vector_entry(after.button_begin, 1) == k_found_child);
    OA_CHECK(vector_entry(after.command_begin, 0) == 0x51u);
    OA_CHECK(
        vector_entry(after.command_begin, 1) ==
        recorded_word(changes, recorded.change_count, button_line_lines, 4, 0xcd)
    );
    OA_CHECK(g_log.pair_child[0] == k_existing_child);
    OA_CHECK(g_log.pair_child[1] == k_existing_child);
    OA_CHECK(g_log.colour_target == k_existing_child);
    OA_CHECK(g_log.label_target == k_existing_child);
    OA_CHECK(g_log.label == label);
    reset_log();
}

// Three entries already: the fourth fills each block, and nothing else is allocated.
void check_button_fills_the_block() {
    reset_log();
    const oa_ref32 menu = make_menu();
    const uint32_t children[3] = {0x9301u, 0x9302u, 0x9303u};
    const uint32_t commands[3] = {0x61u, 0x62u, 0x63u};
    fill_vector(menu, false, children, 3);
    fill_vector(menu, true, commands, 3);
    const std::size_t made = g_arena.sizes.size();
    g_log.button_child = k_found_child;
    ui_push_button_child(menu, "Page", 0x64u, 0x65u, arena_store(), button_hooks());
    const RightClickMenu after = arena_read<RightClickMenu>(menu);
    OA_CHECK(g_arena.sizes.size() == made);
    OA_CHECK(after.button_end == after.button_capacity);
    OA_CHECK(after.command_end == after.command_capacity);
    OA_CHECK(vector_entry(after.button_begin, 3) == k_found_child);
    OA_CHECK(vector_entry(after.command_begin, 3) == 0x64u);
    OA_CHECK(g_log.pair_child[0] == 0x9301u);
    OA_CHECK(after.close_command == 0x65u);
    OA_CHECK(after.line_count == 1);
    reset_log();
}

int32_t changed_dword(const InitMoviePlayerChange* changes, uint32_t count, uint32_t offset) {
    uint32_t value = 0;
    int found = 0;
    for (uint32_t i = 0; i < count; ++i) {
        if (changes[i].buffer != init_movie_player_movie)
            continue;
        if (changes[i].offset < offset || changes[i].offset >= offset + 4)
            continue;
        value |= static_cast<uint32_t>(changes[i].value) << ((changes[i].offset - offset) * 8);
        found += 1;
    }
    OA_CHECK(found == 4);
    return static_cast<int32_t>(value);
}

void set_sound(void*, uintptr_t opener, uint32_t driver) {
    g_opener_seen = static_cast<uint32_t>(opener);
    g_driver_seen = driver;
}

void check_movie() {
    OA_CHECK(std::size(init_movie_player_cases) == 1);
    const InitMoviePlayerCase& item = init_movie_player_cases[0];
    KingdomsMoviePlayer player{};
    player.bink = item.movie_picture;
    player.pixels = item.movie_frame;
    player.surface = item.movie_surface;
    player.locked = item.movie_locked;
    player.lock_arg = static_cast<int32_t>(item.movie_lock_word);
    player.spare = static_cast<int32_t>(item.movie_held);
    player.result = item.movie_stage;
    MoviePlayerHooks hooks;
    hooks.miles_opener = static_cast<uintptr_t>(init_movie_player_calls[0].arguments[0].offset);
    hooks.set_sound = set_sound;
    OA_CHECK(ui_init_movie_player(player, item.audio_driver, hooks) == &player);
    OA_CHECK(player.bink == 0);
    OA_CHECK(player.pixels == 0);
    OA_CHECK(player.surface == 0);
    OA_CHECK(player.locked == 0);
    OA_CHECK(player.spare == 0);
    OA_CHECK(player.lock_arg == static_cast<int32_t>(item.movie_lock_word));
    OA_CHECK(player.result == changed_dword(init_movie_player_changes, item.change_count, 24));
    OA_CHECK(
        g_opener_seen == static_cast<uint32_t>(init_movie_player_calls[0].arguments[0].offset)
    );
    OA_CHECK(
        g_driver_seen == static_cast<uint32_t>(init_movie_player_calls[0].arguments[1].offset)
    );
    OA_CHECK(g_driver_seen == item.audio_driver);

    KingdomsMoviePlayer untouched{};
    MoviePlayerHooks sound_only;
    sound_only.set_sound = set_sound;
    g_opener_seen = 7;
    g_driver_seen = 7;
    OA_CHECK(ui_init_movie_player(untouched, 0, sound_only) == &untouched);
    OA_CHECK(g_opener_seen == 0);
    OA_CHECK(g_driver_seen == 0);
}

void check_list_record() {
    OA_CHECK(std::size(init_empty_list_cases) == 1);
    OA_CHECK(init_empty_list_calls[0].arguments[0].offset == 12);
    OA_CHECK(sizeof(BlankList) == 12);
    OA_CHECK(sizeof(BlankListNode) == 12);
}

void paint(BlankObject& object) {
    for (uint32_t& word : object.cleared)
        word = 0xa5a5a5a5u;
    object.list = 0xa5a5a5a5u;
    for (uint8_t& byte : object.after_list)
        byte = k_kept;
    object.before_vector = k_kept;
    object.vector_lead = k_kept;
    for (uint8_t& byte : object.vector_pad)
        byte = k_kept;
    object.vector_begin = 0xa5a5a5a5u;
    object.vector_end = 0xa5a5a5a5u;
    object.vector_capacity = 0xa5a5a5a5u;
    object.before_choice = k_kept;
    object.choice = static_cast<int32_t>(0x5a5a5a5a);
    object.after_choice = k_kept;
    for (uint8_t& byte : object.before_child)
        byte = k_kept;
    object.child = 0xa5a5a5a5u;
    object.after_child = k_kept;
    object.cleared_after_child = 0xa5a5a5a5u;
    object.cleared_after_child_next = 0xa5a5a5a5u;
    object.after_cleared_pair = k_kept;
    for (uint8_t& byte : object.mid_gap)
        byte = k_kept;
    object.mid_cleared = k_kept;
    for (uint8_t& byte : object.after_mid)
        byte = k_kept;
    object.before_tail = 0xa5a5a5a5u;
    object.tail_lead = k_kept;
    for (uint8_t& byte : object.tail_pad)
        byte = k_kept;
    object.tail_begin = 0xa5a5a5a5u;
    object.tail_end = 0xa5a5a5a5u;
    object.tail_capacity = 0xa5a5a5a5u;
    for (uint8_t& byte : object.tail_carried)
        byte = k_kept;
}

void check_cleared(const BlankObject& object) {
    for (uint32_t word : object.cleared)
        OA_CHECK(word == 0);
    for (uint8_t byte : object.after_list)
        OA_CHECK(byte == k_kept);
    OA_CHECK(object.before_vector == 0);
    OA_CHECK(object.vector_lead == 0);
    for (uint8_t byte : object.vector_pad)
        OA_CHECK(byte == k_kept);
    OA_CHECK(object.vector_begin == 0);
    OA_CHECK(object.vector_end == 0);
    OA_CHECK(object.vector_capacity == 0);
    OA_CHECK(object.before_choice == 0);
    OA_CHECK(object.choice == -1);
    OA_CHECK(object.after_choice == 0);
    for (uint8_t byte : object.before_child)
        OA_CHECK(byte == k_kept);
    OA_CHECK(object.after_child == 0);
    OA_CHECK(object.cleared_after_child == 0);
    OA_CHECK(object.cleared_after_child_next == 0);
    OA_CHECK(object.after_cleared_pair == 0);
    for (uint8_t byte : object.mid_gap)
        OA_CHECK(byte == k_kept);
    OA_CHECK(object.mid_cleared == 0);
    for (uint8_t byte : object.after_mid)
        OA_CHECK(byte == k_kept);
    OA_CHECK(object.before_tail == 0);
    OA_CHECK(object.tail_lead == 0);
    for (uint8_t byte : object.tail_pad)
        OA_CHECK(byte == k_kept);
    OA_CHECK(object.tail_begin == 0);
    OA_CHECK(object.tail_end == 0);
    OA_CHECK(object.tail_capacity == 0);
    for (uint8_t byte : object.tail_carried)
        OA_CHECK(byte == k_kept);
}

// The child word names a cleared 0x109-byte block.
void check_child_block(oa_ref32 child) {
    OA_CHECK(child != 0);
    if (child == 0)
        return;
    const BlankChild block = arena_read<BlankChild>(child);
    OA_CHECK(block.head == 0);
    OA_CHECK(block.rest[0] == 0);
    OA_CHECK(block.rest[sizeof block.rest - 1] == 0);
}

// The allocations a recorded case made, in order, against the store's log.
void check_sizes(const InitBlankObjectCase& item) {
    OA_CHECK(g_arena.sizes.size() == item.call_count);
    for (uint32_t i = 0; i < item.call_count && i < g_arena.sizes.size(); ++i) {
        const InitBlankObjectCall& call = init_blank_object_calls[item.first_call + i];
        OA_CHECK(call.called == init_blank_object_calls_allocate);
        OA_CHECK(g_arena.sizes[i] == static_cast<uint32_t>(call.arguments[0].offset));
    }
}

void check_blank() {
    OA_CHECK(std::size(init_blank_object_cases) == 2);
    const InitBlankObjectCase& both = init_blank_object_cases[0];
    const InitBlankObjectCase& no_list = init_blank_object_cases[1];
    OA_CHECK(init_blank_object_calls[no_list.first_call].result.buffer < 0);
    reset_log();
    BlankObject object{};
    paint(object);
    object.child = 0;
    OA_CHECK(ui_init_blank_object(object, arena_store()) == &object);
    OA_CHECK(g_arena.stray_reads == 0);
    check_cleared(object);
    check_sizes(both);
    OA_CHECK(object.list != 0);
    const BlankList list = arena_read<BlankList>(object.list);
    OA_CHECK(list.lead == 0);
    for (uint8_t byte : list.pad)
        OA_CHECK(byte == k_kept);
    OA_CHECK(list.count == 0);
    OA_CHECK(list.node != 0);
    OA_CHECK(list.node != object.list);
    const BlankListNode node = arena_read<BlankListNode>(list.node);
    OA_CHECK(node.next == list.node);
    OA_CHECK(node.previous == list.node);
    OA_CHECK(node.value == 0xa5a5a5a5u);
    check_child_block(object.child);
    OA_CHECK(object.child != object.list && object.child != list.node);

    reset_log();
    BlankObject missing_list{};
    paint(missing_list);
    // Only the list's block is refused.
    g_arena.refuse_size = 12;
    OA_CHECK(ui_init_blank_object(missing_list, arena_store()) == &missing_list);
    check_cleared(missing_list);
    check_sizes(no_list);
    OA_CHECK(missing_list.list == 0);
    check_child_block(missing_list.child);
    reset_log();
}

void check_child() {
    OA_CHECK(std::size(alloc_child_once_cases) == 2);
    const AllocChildOnceCase& missing_case = alloc_child_once_cases[0];
    const AllocChildOnceCase& present_case = alloc_child_once_cases[1];
    OA_CHECK(missing_case.published_written);
    OA_CHECK(!present_case.published_written);
    OA_CHECK(missing_case.call_count == 1);
    OA_CHECK(present_case.call_count == 0);
    reset_log();
    BlankObject missing{};
    ui_alloc_child_once(missing, arena_store());
    OA_CHECK(g_arena.sizes.size() == missing_case.call_count);
    if (!g_arena.sizes.empty())
        OA_CHECK(
            g_arena.sizes[0] ==
            static_cast<uint32_t>(
                alloc_child_once_calls[missing_case.first_call].arguments[0].offset
            )
        );
    check_child_block(missing.child);

    reset_log();
    BlankObject present{};
    present.child = k_existing_child;
    ui_alloc_child_once(present, arena_store());
    OA_CHECK(present.child == k_existing_child);
    OA_CHECK(g_arena.sizes.size() == present_case.call_count);

    reset_log();
    BlankObject refused{};
    refused.child = 0;
    g_arena.allow = 0;
    ui_alloc_child_once(refused, arena_store());
    OA_CHECK(refused.child == 0);
    OA_CHECK(g_arena.sizes.size() == 1);
    reset_log();
}

struct Edge {
    int kind = 4;
    ListRowKind row_kind = ListRowKind::other;
    uint32_t flags = 0;
    uint32_t status = 0;
    uint32_t house_id = 0;
    uint8_t house_flag = 0;
    uint32_t invite = 0;
    uint8_t whisper = 0;
    uint8_t muted = 0;
    uint32_t code = 0;
    uint32_t joinable = 0;
    bool battle = false;
    int people_answer = 1;
    int battle_answer = 0;
    bool fail_create = false;
    int origin_x = 10;
    int origin_y = 10;
    int desktop_w = 200;
    int desktop_h = 100;
};

void play(const Edge& edge) {
    reset_log();
    g_log.width = 30;
    g_log.height = 20;
    g_log.people_answer = edge.people_answer;
    g_log.battle_answer = edge.battle_answer;
    if (edge.fail_create)
        g_arena.refuse_size = static_cast<uint32_t>(k_menu_bytes);
    g_desktop_w = edge.desktop_w;
    g_desktop_h = edge.desktop_h;
    g_log.button_child = k_found_child;
}

void check_status_menus() {
    GatheringHooks hooks = gathering_hooks();
    Edge finding{};
    finding.status = 2;
    play(finding);
    GatheringScreen screen{};
    ListWidget widget{};
    PeopleRow person{};
    person.status = 2;
    use_typed(screen, widget);
    fill_lists(screen, 10, 10, 4, person_row(person, ListRowKind::other), hooks);
    OA_CHECK(g_log.bind_kind == 2);
    OA_CHECK(file_is("RC2Line.gui"));
    check_text(0, "Find Battle");
    check_text(1, "Page Person");
    check_action(0, hooks.find_battle);
    check_action(1, hooks.page_person);
    OA_CHECK(widget.people_slot == k_person_ref);
    check_line_count(2);

    person.status = 3;
    person.flags = 0;
    play(finding);
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    fill_lists(screen, 10, 10, 4, person_row(person, ListRowKind::other), hooks);
    check_text(0, "Find Battle");
    check_text(1, "Page Person");

    person.status = 6;
    play(finding);
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    fill_lists(screen, 10, 10, 4, person_row(person, ListRowKind::other), hooks);
    OA_CHECK(file_is("RC2Line.gui"));
    check_text(0, "View Profile");
    check_text(1, "Page");
    check_action(0, hooks.view_profile);
    check_action(1, hooks.page_person);
    OA_CHECK(widget.people_slot == k_person_ref);

    person.status = 0;
    play(finding);
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    fill_lists(screen, 10, 10, 4, person_row(person, ListRowKind::other), hooks);
    OA_CHECK(g_log.loaded == 0);
    OA_CHECK(screen.people_row == k_person_ref);
    OA_CHECK(widget.people_slot == 0);

    person.status = 5;
    play(finding);
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    fill_lists(screen, 10, 10, 4, person_row(person, ListRowKind::other), hooks);
    OA_CHECK(g_log.loaded == 0);
    OA_CHECK(widget.people_slot == 0);

    person.status = 7;
    play(finding);
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    fill_lists(screen, 10, 10, 4, person_row(person, ListRowKind::other), hooks);
    OA_CHECK(g_log.loaded == 0);
}

void check_house_and_bit() {
    GatheringHooks hooks = gathering_hooks();
    PeopleRow person{};
    person.status = 1;
    person.flags = 0;
    GatheringScreen screen{};
    ListWidget widget{};
    widget.people_slot = k_person_ref;
    use_typed(screen, widget);
    screen.house_flag = 1;
    screen.house_id = 2;
    play({});
    fill_lists(screen, 10, 10, 4, person_row(person, ListRowKind::other), hooks);
    OA_CHECK(g_log.loaded == 0);
    OA_CHECK(screen.people_row == 0);
    OA_CHECK(widget.people_slot == 0);

    person.flags = 8192;
    person.status = 1;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    screen.house_flag = 2;
    play({});
    fill_lists(screen, 10, 10, 4, person_row(person, ListRowKind::other), hooks);
    check_text(0, "View Profile");
    check_text(1, "Go to");
    check_text(2, "Page Person");
    OA_CHECK(widget.people_slot == k_person_ref);

    person.flags = 1u << 12;
    person.status = 3;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    play({});
    fill_lists(screen, 10, 10, 4, person_row(person, ListRowKind::other), hooks);
    check_text(0, "Find Battle");

    person.flags = 8192;
    person.status = 5;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    play({});
    fill_lists(screen, 10, 10, 4, person_row(person, ListRowKind::other), hooks);
    OA_CHECK(g_log.loaded == 0);
    OA_CHECK(screen.people_row == k_person_ref);
    OA_CHECK(widget.people_slot == 0);

    person.flags = 8192;
    person.status = 0;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    play({});
    fill_lists(screen, 10, 10, 4, person_row(person, ListRowKind::other), hooks);
    OA_CHECK(g_log.loaded == 0);

    person.flags = 8192;
    person.status = 3;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    play({});
    fill_lists(screen, 190, 90, 4, person_row(person, ListRowKind::other), hooks);
    OA_CHECK(g_log.place_x == 170);
    OA_CHECK(g_log.place_y == 80);
}

void check_low_byte_and_battle_side() {
    GatheringHooks hooks = gathering_hooks();
    BattleRow fight{};
    fight.joinable = 1;
    GatheringScreen screen{};
    ListWidget widget{};
    use_typed(screen, widget);
    play({});
    g_log.people_answer = 0x100;
    g_log.battle_answer = 1;
    fill_lists(screen, 10, 10, 4, battle_row(fight, ListRowKind::other), hooks);
    OA_CHECK(file_is("RC2Line.gui"));
    check_text(0, "View Battle");
    check_text(1, "Join Battle");
    OA_CHECK(screen.battle_row == k_battle_ref);
    OA_CHECK(widget.people_slot == k_battle_ref);

    play({});
    g_log.people_answer = 0;
    g_log.battle_answer = 0x100;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    fill_lists(screen, 10, 10, 4, battle_row(fight, ListRowKind::other), hooks);
    OA_CHECK(g_log.loaded == 0);
    OA_CHECK(screen.battle_row == 0);

    fight.code = 5;
    fight.joinable = 0;
    play({});
    g_log.people_answer = 0;
    g_log.battle_answer = 1;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    fill_lists(screen, 10, 10, 4, battle_row(fight, ListRowKind::other), hooks);
    OA_CHECK(label_is("Darien Crusades"));
    OA_CHECK(screen.battle_row == k_battle_ref);
    OA_CHECK(widget.people_slot == k_battle_ref);

    fight.code = 5;
    fight.joinable = 1;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    screen.house_flag = 1;
    play({});
    g_log.people_answer = 0;
    g_log.battle_answer = 1;
    fill_lists(screen, 10, 10, 4, battle_row(fight, ListRowKind::other), hooks);
    OA_CHECK(g_log.bind_kind == 2);
    check_text(1, "Join Battle");
    OA_CHECK(widget.people_slot == k_battle_ref);

    fight.code = 4;
    fight.joinable = 2;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    play({});
    g_log.people_answer = 0;
    g_log.battle_answer = 1;
    fill_lists(screen, 10, 10, 4, battle_row(fight, ListRowKind::other), hooks);
    OA_CHECK(g_log.bind_kind == 1);
    OA_CHECK(label_is("View Battle"));

    fight.code = 4;
    fight.joinable = 1;
    screen = GatheringScreen{};
    widget = ListWidget{};
    widget.people_slot = k_person_ref;
    use_typed(screen, widget);
    screen.house_flag = 1;
    play({});
    g_log.people_answer = 0;
    g_log.battle_answer = 1;
    fill_lists(screen, 10, 10, 4, battle_row(fight, ListRowKind::other), hooks);
    OA_CHECK(g_log.loaded == 0);
    OA_CHECK(screen.battle_row == 0);
    OA_CHECK(widget.people_slot == 0);

    fight.code = 0;
    fight.joinable = 1;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_battle(screen, widget);
    play({});
    fill_lists(screen, 190, 90, 3, battle_row(fight, ListRowKind::battle), hooks);
    OA_CHECK(g_log.place_x == 170);
    OA_CHECK(g_log.place_y == 80);
}

void check_invite_bounds_and_chat() {
    GatheringHooks hooks = gathering_hooks();
    PeopleRow person{};
    person.invite = 0;
    person.whisper_locked = 0;
    person.muted = 0;
    GatheringScreen screen{};
    ListWidget widget{};
    use_people(screen, widget);
    screen.house_flag = 1;
    screen.house_id = 0x0fffffffu;
    play({});
    fill_lists(screen, 10, 10, 1, person_row(person, ListRowKind::people), hooks);
    OA_CHECK(g_log.bind_kind == 4);
    check_text(3, "Invite into House");

    person.invite = 3;
    screen.house_id = 2;
    play({});
    fill_lists(screen, 10, 10, 1, person_row(person, ListRowKind::people), hooks);
    OA_CHECK(g_log.bind_kind == 3);

    screen.house_id = 0;
    person.invite = 0;
    play({});
    fill_lists(screen, 10, 10, 1, person_row(person, ListRowKind::people), hooks);
    OA_CHECK(g_log.bind_kind == 3);

    screen = GatheringScreen{};
    widget = ListWidget{};
    use_chat(screen, widget);
    play({});
    fill_lists(screen, 10, 10, 2, person_row(person, ListRowKind::people), hooks);
    OA_CHECK(screen.chat_row == 0);
    OA_CHECK(widget.chat_slot == 0);
    check_text(0, "View Gathering");
    OA_CHECK(file_is("RC3Line.gui"));

    screen = GatheringScreen{};
    widget = ListWidget{};
    use_chat(screen, widget);
    play({});
    g_arena.refuse_size = static_cast<uint32_t>(k_menu_bytes);
    fill_lists(screen, 10, 10, 2, person_row(person, ListRowKind::chat), hooks);
    OA_CHECK(g_log.loaded == 1);
    OA_CHECK(g_log.constructed == 0);
    OA_CHECK(g_log.bind_kind == 3);
    OA_CHECK(g_log.placed == 0);
    OA_CHECK(g_log.menu == 0);

    BattleRow fight{};
    fight.joinable = 2;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_battle(screen, widget);
    play({});
    fill_lists(screen, 10, 10, 3, battle_row(fight, ListRowKind::battle), hooks);
    OA_CHECK(g_log.bind_kind == 1);
    OA_CHECK(file_is("RC1Line.gui"));
    OA_CHECK(g_log.line_at_load == 1);

    screen = GatheringScreen{};
    play({});
    fill_lists(screen, 10, 10, 5, person_row(person, ListRowKind::people), hooks);
    OA_CHECK(g_log.loaded == 0);

    g_log.width = 30;
    g_log.height = 20;
    g_desktop_w = 200;
    g_desktop_h = 100;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_chat(screen, widget);
    play({});
    g_log.width = 30;
    g_log.height = 20;
    fill_lists(screen, 170, 80, 2, person_row(person, ListRowKind::chat), hooks);
    OA_CHECK(g_log.place_x == 170);
    OA_CHECK(g_log.place_y == 80);

    fight.joinable = 0;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_battle(screen, widget);
    play({});
    g_arena.refuse_size = static_cast<uint32_t>(k_menu_bytes);
    fill_lists(screen, 10, 10, 3, battle_row(fight, ListRowKind::battle), hooks);
    OA_CHECK(g_log.loaded == 1);
    OA_CHECK(g_log.constructed == 0);
    OA_CHECK(g_log.placed == 0);
    OA_CHECK(g_log.bind_kind == 0);
    OA_CHECK(g_log.menu == 0);
}

void check_unset_actions() {
    const GatheringHooks hooks = bare_hooks();
    PeopleRow person{};
    person.invite = 0;
    GatheringScreen screen{};
    ListWidget widget{};
    use_people(screen, widget);
    screen.house_flag = 1;
    screen.house_id = 1;
    play({});
    fill_lists(screen, 10, 10, 1, person_row(person, ListRowKind::people), hooks);
    OA_CHECK(g_log.bind_kind == 4);
    check_action(0, 0);
    check_action(1, 0);
    check_action(2, 0);
    check_action(3, 0);
    OA_CHECK(g_log.close_action == 0);
    OA_CHECK(screen.people_row == k_person_ref);
    OA_CHECK(widget.people_slot == k_person_ref);

    screen = GatheringScreen{};
    widget = ListWidget{};
    use_chat(screen, widget);
    play({});
    fill_lists(screen, 10, 10, 2, person_row(person, ListRowKind::chat), hooks);
    OA_CHECK(screen.chat_row == k_person_ref);
    OA_CHECK(widget.chat_slot == k_person_ref);
    check_action(0, 0);
    check_action(1, 0);
    check_action(2, 0);
    OA_CHECK(g_log.close_action == 0);

    screen = GatheringScreen{};
    widget = ListWidget{};
    use_chat(screen, widget);
    play({});
    fill_lists(screen, 10, 10, 2, person_row(person, ListRowKind::people), hooks);
    OA_CHECK(screen.chat_row == 0);
    OA_CHECK(screen.chat_row == 0);
    OA_CHECK(widget.chat_slot == 0);
    OA_CHECK(widget.chat_slot == 0);

    person = PeopleRow{};
    person.status = 1;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    play({});
    fill_lists(screen, 10, 10, 4, person_row(person, ListRowKind::other), hooks);
    OA_CHECK(g_log.bind_kind == 3);
    check_action(0, 0);
    check_action(1, 0);
    check_action(2, 0);
    OA_CHECK(widget.people_slot == k_person_ref);

    person.status = 2;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    play({});
    fill_lists(screen, 10, 10, 4, person_row(person, ListRowKind::other), hooks);
    OA_CHECK(g_log.bind_kind == 2);
    check_action(0, 0);
    check_action(1, 0);

    person.status = 4;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    play({});
    fill_lists(screen, 10, 10, 4, person_row(person, ListRowKind::other), hooks);
    OA_CHECK(g_log.line_at_load == 1);
    OA_CHECK(logged_command(0) == 0);
    OA_CHECK(logged_close_command() == 0);

    person.status = 6;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    play({});
    fill_lists(screen, 10, 10, 4, person_row(person, ListRowKind::other), hooks);
    check_action(0, 0);
    check_action(1, 0);

    BattleRow fight{};
    fight.joinable = 1;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_battle(screen, widget);
    play({});
    fill_lists(screen, 10, 10, 3, battle_row(fight, ListRowKind::battle), hooks);
    OA_CHECK(screen.battle_row == k_battle_ref);
    check_action(0, 0);
    check_action(1, 0);

    fight.joinable = 0;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_battle(screen, widget);
    play({});
    fill_lists(screen, 10, 10, 3, battle_row(fight, ListRowKind::battle), hooks);
    OA_CHECK(g_log.line_at_load == 1);
    OA_CHECK(screen.battle_row == k_battle_ref);
    OA_CHECK(logged_command(0) == 0);

    fight.code = 4;
    fight.joinable = 1;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    screen.house_flag = 1;
    play({});
    g_log.people_answer = 0;
    g_log.battle_answer = 1;
    fill_lists(screen, 10, 10, 4, battle_row(fight, ListRowKind::other), hooks);
    OA_CHECK(g_log.loaded == 0);
    OA_CHECK(screen.battle_row == 0);
    OA_CHECK(screen.battle_row == 0);
    OA_CHECK(widget.people_slot == 0);
    OA_CHECK(widget.people_slot == 0);

    person = PeopleRow{};
    person.flags = 8192;
    person.status = 3;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    play({});
    fill_lists(screen, 10, 10, 4, person_row(person, ListRowKind::other), hooks);
    OA_CHECK(g_log.line_at_load == 1);
    OA_CHECK(logged_command(0) == 0);

    person = PeopleRow{};
    person.flags = 0;
    screen = GatheringScreen{};
    widget = ListWidget{};
    use_typed(screen, widget);
    screen.house_flag = 1;
    play({});
    fill_lists(screen, 10, 10, 4, person_row(person, ListRowKind::other), hooks);
    OA_CHECK(g_log.loaded == 0);
    OA_CHECK(screen.people_row == 0);
    OA_CHECK(screen.people_row == 0);
    OA_CHECK(widget.people_slot == 0);
}

#ifndef _WIN32
void expect_named_end(const char* name, void (*call)()) {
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
        call();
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
    char expected[160];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void abort_unset_sound() {
    KingdomsMoviePlayer player{};
    MoviePlayerHooks hooks;
    (void)ui_init_movie_player(player, 0, hooks);
}

void abort_full_children() {
    reset_log();
    const oa_ref32 menu = make_menu();
    const uint32_t children[4] = {1, 2, 3, 4};
    fill_vector(menu, false, children, 4);
    g_log.button_child = k_found_child;
    ui_push_button_child(menu, "Page", 2, 3, arena_store(), button_hooks());
}

void abort_full_handlers() {
    reset_log();
    const oa_ref32 menu = make_menu();
    const uint32_t commands[4] = {1, 2, 3, 4};
    fill_vector(menu, true, commands, 4);
    g_log.button_child = k_found_child;
    ui_push_button_child(menu, "Page", 2, 3, arena_store(), button_hooks());
}

void abort_no_button_block() {
    reset_log();
    const oa_ref32 menu = make_menu();
    g_arena.refuse_size = 16;
    g_log.button_child = k_found_child;
    ui_push_button_child(menu, "Page", 2, 3, arena_store(), button_hooks());
}

void abort_no_command_block() {
    reset_log();
    const oa_ref32 menu = make_menu();
    g_arena.allow = 1;
    g_log.button_child = k_found_child;
    ui_push_button_child(menu, "Page", 2, 3, arena_store(), button_hooks());
}

void abort_no_list_node() {
    reset_log();
    BlankObject object{};
    g_arena.allow = 1;
    (void)ui_init_blank_object(object, arena_store());
}

void abort_unset_store() {
    reset_log();
    BlankObject object{};
    (void)ui_init_blank_object(object, ObjectStore{});
}

void abort_unset_widget() {
    reset_log();
    GatheringScreen screen{};
    ListWidget widget{};
    use_chat(screen, widget);
    PeopleRow person{};
    GatheringHooks hooks = gathering_hooks();
    hooks.widget = nullptr;
    fill_lists(screen, 10, 10, 2, person_row(person, ListRowKind::chat), hooks);
}

void abort_people_row() {
    reset_log();
    GatheringScreen screen{};
    ListWidget widget{};
    use_people(screen, widget);
    PeopleRow person{};
    GatheringHooks hooks = gathering_hooks();
    fill_lists(screen, 10, 10, 1, person_row(person, ListRowKind::battle), hooks);
}

void abort_battle_row() {
    reset_log();
    GatheringScreen screen{};
    ListWidget widget{};
    use_battle(screen, widget);
    BattleRow fight{};
    GatheringHooks hooks = gathering_hooks();
    fill_lists(screen, 10, 10, 3, battle_row(fight, ListRowKind::people), hooks);
}
#endif

void check_ends() {
#ifndef _WIN32
    expect_named_end("movie sound system", abort_unset_sound);
    expect_named_end("button children", abort_full_children);
    expect_named_end("menu line handlers", abort_full_handlers);
    expect_named_end("button children", abort_no_button_block);
    expect_named_end("menu line handlers", abort_no_command_block);
    expect_named_end("blank list", abort_no_list_node);
    expect_named_end("store allocate", abort_unset_store);
    expect_named_end("list widget", abort_unset_widget);
    expect_named_end("people list row", abort_people_row);
    expect_named_end("battle list row", abort_battle_row);
#endif
    OA_CHECK(oa::kingdoms::ui::frontend::objects::not_implemented_routines().empty());
}

} // namespace

int main() {
    check_movie();
    check_list_record();
    check_blank();
    check_child();
    check_button();
    check_button_on_the_existing_child();
    check_button_fills_the_block();
    check_menus();
    check_status_menus();
    check_house_and_bit();
    check_low_byte_and_battle_side();
    check_invite_bounds_and_chat();
    check_unset_actions();
    check_ends();
    reset_log();
    return oa::test::check_exit_status();
}
