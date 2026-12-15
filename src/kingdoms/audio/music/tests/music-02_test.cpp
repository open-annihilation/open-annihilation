// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Menu numbers, playback controls and the shuffled file names, without a sound device.

#include "oa/kingdoms/audio/music.hpp"

#include "oa/audio/mixer.hpp"
#include "oa/base/rand15.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include <type_traits>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using namespace oa::kingdoms::audio::music;
using oa::kingdoms::KingdomsGame;

// Reference cases, generated: set xrwqqtjgqq, 2 cases. Do not edit by hand.
enum CloseStreamBuffer : int8_t { close_stream_player };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CloseStreamRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CloseStreamCase {
    const char* name{};
    CloseStreamRef self{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    CloseStreamRef host_close{};
    /// Index into close_stream_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CloseStreamCase close_stream_cases[] = {
    {"open",
     {close_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     0,
     2,
     0,
     1},
    {"closed",
     {close_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     0u,
     79,
     1,
     1,
     {-1, 131328},
     2,
     0,
     1,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CloseStreamChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CloseStreamChange close_stream_changes[] = {
    {close_stream_player, 9064, 0x00},
    {close_stream_player, 9076, 0x00},
};

enum CloseStreamCalled : uint8_t { close_stream_calls_close };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CloseStreamCall {
    CloseStreamCalled called{};
    uint8_t argument_count{};
    CloseStreamRef arguments[1]{};
    CloseStreamRef result{};
};

inline constexpr CloseStreamCall close_stream_calls[] = {
    {close_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
};
// End of reference cases xrwqqtjgqq.

// Reference cases, generated: set tnmrkhzkpg, 2 cases. Do not edit by hand.
enum CompletionBuffer : int8_t { completion_player };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CompletionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CompletionCase {
    const char* name{};
    int32_t value{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    CompletionRef host_close{};
    CompletionRef host_open{};
    CompletionRef host_start{};
    CompletionRef host_level{};
    CompletionRef host_status{};
    CompletionRef host_callback{};
    CompletionRef active{};
    /// Index into completion_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into completion_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CompletionCase completion_cases[] = {
    {"finished",
     79,
     53u,
     0,
     0,
     3,
     0,
     0,
     2,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     {completion_player, 0},
     0,
     2,
     0,
     7},
    {"disabled",
     7,
     53u,
     0,
     0,
     3,
     0,
     0,
     0,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     {completion_player, 0},
     2,
     2,
     7,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CompletionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CompletionChange completion_changes[] = {
    {completion_player, 9056, 0x01},
    {completion_player, 9064, 0x57},
    {completion_player, 9064, 0x00},
    {completion_player, 9076, 0x00},
};

enum CompletionCalled : uint8_t {
    completion_calls_close,
    completion_calls_open,
    completion_calls_start,
    completion_calls_level,
    completion_calls_status,
    completion_calls_callback,
    completion_calls_variant
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CompletionCall {
    CompletionCalled called{};
    uint8_t argument_count{};
    CompletionRef arguments[3]{};
    CompletionRef result{};
};

inline constexpr CompletionCall completion_calls[] = {
    {completion_calls_status, 1, {{-1, 63}}, {-1, 0}},
    {completion_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {completion_calls_open, 3, {{-1, 53}, {completion_player, 996}, {-1, 0}}, {-1, 87}},
    {completion_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {completion_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {completion_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {completion_calls_callback, 2, {{-1, 87}, {-3, 0}}, {-1, 0}},
    {completion_calls_status, 1, {{-1, 63}}, {-1, 4}},
    {completion_calls_close, 1, {{-1, 63}}, {-1, 0}},
};
// End of reference cases tnmrkhzkpg.

// Reference cases, generated: set mrnpxgkjhy, 6 cases. Do not edit by hand.
enum InterfaceTracksBuffer : int8_t {
    interface_tracks_game,
    interface_tracks_thread,
    interface_tracks_variant_name
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InterfaceTracksRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InterfaceTracksCase {
    const char* name{};
    InterfaceTracksRef match{};
    /// Index into interface_tracks_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into interface_tracks_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr InterfaceTracksCase interface_tracks_cases[] = {
    {"missing file", {interface_tracks_game, 0}, 0, 0, 0, 3},
    {"missing section", {interface_tracks_game, 0}, 0, 0, 3, 4},
    {"empty", {interface_tracks_game, 0}, 0, 1, 7, 6},
    {"numbers", {interface_tracks_game, 0}, 1, 8, 13, 13},
    {"last slot", {interface_tracks_game, 0}, 9, 32, 26, 37},
    {"same byte", {interface_tracks_game, 0}, 41, 1, 63, 7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct InterfaceTracksChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr InterfaceTracksChange interface_tracks_changes[] = {
    {interface_tracks_game, 85864, 0x00}, {interface_tracks_game, 85864, 0x0f},
    {interface_tracks_game, 85865, 0x02}, {interface_tracks_game, 85866, 0x01},
    {interface_tracks_game, 85867, 0xff}, {interface_tracks_game, 85868, 0x00},
    {interface_tracks_game, 85869, 0x09}, {interface_tracks_game, 85870, 0x04},
    {interface_tracks_game, 85871, 0x00}, {interface_tracks_game, 85864, 0x01},
    {interface_tracks_game, 85865, 0x02}, {interface_tracks_game, 85866, 0x03},
    {interface_tracks_game, 85867, 0x04}, {interface_tracks_game, 85868, 0x05},
    {interface_tracks_game, 85869, 0x06}, {interface_tracks_game, 85870, 0x07},
    {interface_tracks_game, 85871, 0x08}, {interface_tracks_game, 85872, 0x09},
    {interface_tracks_game, 85873, 0x0a}, {interface_tracks_game, 85874, 0x0b},
    {interface_tracks_game, 85875, 0x0c}, {interface_tracks_game, 85876, 0x0d},
    {interface_tracks_game, 85877, 0x0e}, {interface_tracks_game, 85878, 0x0f},
    {interface_tracks_game, 85879, 0x10}, {interface_tracks_game, 85880, 0x11},
    {interface_tracks_game, 85881, 0x12}, {interface_tracks_game, 85882, 0x13},
    {interface_tracks_game, 85883, 0x14}, {interface_tracks_game, 85884, 0x15},
    {interface_tracks_game, 85885, 0x16}, {interface_tracks_game, 85886, 0x17},
    {interface_tracks_game, 85887, 0x18}, {interface_tracks_game, 85888, 0x19},
    {interface_tracks_game, 85889, 0x1a}, {interface_tracks_game, 85890, 0x1b},
    {interface_tracks_game, 85891, 0x1c}, {interface_tracks_game, 85892, 0x1d},
    {interface_tracks_game, 85893, 0x1e}, {interface_tracks_game, 85894, 0x1f},
    {interface_tracks_game, 85895, 0x00}, {interface_tracks_game, 85865, 0x00},
};

enum InterfaceTracksCalled : uint8_t {
    interface_tracks_calls_variant,
    interface_tracks_calls_path,
    interface_tracks_calls_open_file,
    interface_tracks_calls_section,
    interface_tracks_calls_read,
    interface_tracks_calls_thread
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct InterfaceTracksCall {
    InterfaceTracksCalled called{};
    uint8_t argument_count{};
    InterfaceTracksRef arguments[5]{};
    InterfaceTracksRef result{};
};

inline constexpr InterfaceTracksCall interface_tracks_calls[] = {
    {interface_tracks_calls_variant, 0, {}, {-1, 0}},
    {interface_tracks_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {interface_tracks_calls_open_file, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {interface_tracks_calls_variant, 0, {}, {interface_tracks_variant_name, 0}},
    {interface_tracks_calls_path,
     5,
     {{interface_tracks_variant_name, 0}, {-2, 0}, {-3, 0}, {-3, 0}, {-3, 0}},
     {-1, 0}},
    {interface_tracks_calls_open_file, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {interface_tracks_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {interface_tracks_calls_variant, 0, {}, {-1, 0}},
    {interface_tracks_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {interface_tracks_calls_open_file, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {interface_tracks_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {interface_tracks_calls_read, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 256}, {-3, 0}}, {-1, 1}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_variant, 0, {}, {-1, 0}},
    {interface_tracks_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {interface_tracks_calls_open_file, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {interface_tracks_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {interface_tracks_calls_read, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 256}, {-3, 0}}, {-1, 1}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_variant, 0, {}, {-1, 0}},
    {interface_tracks_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {interface_tracks_calls_open_file, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {interface_tracks_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {interface_tracks_calls_read, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 256}, {-3, 0}}, {-1, 1}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_variant, 0, {}, {-1, 0}},
    {interface_tracks_calls_path, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {interface_tracks_calls_open_file, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {interface_tracks_calls_section, 2, {{-2, 0}, {-3, 0}}, {-1, 1}},
    {interface_tracks_calls_read, 5, {{-1, 0}, {-2, 0}, {-3, 0}, {-1, 256}, {-3, 0}}, {-1, 1}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
    {interface_tracks_calls_thread, 0, {}, {interface_tracks_thread, 0}},
};
// End of reference cases mrnpxgkjhy.

// Reference cases, generated: set mvnwsnyhzz, 6 cases. Do not edit by hand.
enum LoadTrackBuffer : int8_t { load_track_player };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadTrackRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadTrackCase {
    LoadTrackRef self{};
    int32_t player_loaded{};
    int32_t player_failed{};
    uint32_t active{};
    int32_t result{};
    bool active_written{};
    uint32_t active_after{};
    /// Index into load_track_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_track_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadTrackCase load_track_cases[] = {
    {{load_track_player, 0}, 1, 1, 27u, 1, false, 0, 0, 0, 0, 0},
    {{load_track_player, 0}, 0, 1, 27u, 0, false, 0, 0, 0, 0, 0},
    {{load_track_player, 0}, 0, -1, 27u, 0, false, 0, 0, 0, 0, 0},
    {{load_track_player, 0}, 256, 0, 27u, 1, false, 0, 0, 0, 0, 0},
    {{load_track_player, 0}, 0, 0, 27u, 1, true, 939528192u, 0, 65, 0, 2},
    {{load_track_player, 0}, 0, 0, 27u, 1, true, 939528192u, 65, 65, 2, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadTrackChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadTrackChange load_track_changes[] = {
    {load_track_player, 692, 0x01},  {load_track_player, 696, 0x11},
    {load_track_player, 697, 0x00},  {load_track_player, 698, 0x00},
    {load_track_player, 699, 0x00},  {load_track_player, 704, 0x00},
    {load_track_player, 705, 0x00},  {load_track_player, 706, 0x00},
    {load_track_player, 707, 0x00},  {load_track_player, 708, 0x00},
    {load_track_player, 709, 0x00},  {load_track_player, 710, 0x00},
    {load_track_player, 711, 0x00},  {load_track_player, 712, 0x00},
    {load_track_player, 713, 0x00},  {load_track_player, 714, 0x00},
    {load_track_player, 715, 0x00},  {load_track_player, 716, 0x00},
    {load_track_player, 717, 0x00},  {load_track_player, 718, 0x00},
    {load_track_player, 719, 0x00},  {load_track_player, 720, 0x00},
    {load_track_player, 721, 0x00},  {load_track_player, 722, 0x00},
    {load_track_player, 723, 0x00},  {load_track_player, 724, 0x00},
    {load_track_player, 725, 0x00},  {load_track_player, 726, 0x00},
    {load_track_player, 727, 0x00},  {load_track_player, 728, 0x00},
    {load_track_player, 729, 0x00},  {load_track_player, 730, 0x00},
    {load_track_player, 731, 0x00},  {load_track_player, 732, 0x00},
    {load_track_player, 733, 0x00},  {load_track_player, 734, 0x00},
    {load_track_player, 735, 0x00},  {load_track_player, 9056, 0x00},
    {load_track_player, 9057, 0x00}, {load_track_player, 9058, 0x00},
    {load_track_player, 9059, 0x00}, {load_track_player, 9060, 0x02},
    {load_track_player, 9061, 0x00}, {load_track_player, 9062, 0x00},
    {load_track_player, 9063, 0x00}, {load_track_player, 9064, 0x00},
    {load_track_player, 9065, 0x00}, {load_track_player, 9066, 0x00},
    {load_track_player, 9067, 0x00}, {load_track_player, 9068, 0x40},
    {load_track_player, 9069, 0x00}, {load_track_player, 9070, 0x00},
    {load_track_player, 9071, 0x00}, {load_track_player, 9072, 0x01},
    {load_track_player, 9073, 0x00}, {load_track_player, 9074, 0x00},
    {load_track_player, 9075, 0x00}, {load_track_player, 9076, 0x01},
    {load_track_player, 9077, 0x00}, {load_track_player, 9078, 0x00},
    {load_track_player, 9079, 0x00}, {load_track_player, 9080, 0x00},
    {load_track_player, 9081, 0x00}, {load_track_player, 9082, 0x00},
    {load_track_player, 9083, 0x00}, {load_track_player, 692, 0x01},
    {load_track_player, 696, 0x00},  {load_track_player, 697, 0x00},
    {load_track_player, 698, 0x00},  {load_track_player, 699, 0x00},
    {load_track_player, 704, 0x00},  {load_track_player, 705, 0x00},
    {load_track_player, 706, 0x00},  {load_track_player, 707, 0x00},
    {load_track_player, 708, 0x00},  {load_track_player, 709, 0x00},
    {load_track_player, 710, 0x00},  {load_track_player, 711, 0x00},
    {load_track_player, 712, 0x00},  {load_track_player, 713, 0x00},
    {load_track_player, 714, 0x00},  {load_track_player, 715, 0x00},
    {load_track_player, 716, 0x00},  {load_track_player, 717, 0x00},
    {load_track_player, 718, 0x00},  {load_track_player, 719, 0x00},
    {load_track_player, 720, 0x00},  {load_track_player, 721, 0x00},
    {load_track_player, 722, 0x00},  {load_track_player, 723, 0x00},
    {load_track_player, 724, 0x00},  {load_track_player, 725, 0x00},
    {load_track_player, 726, 0x00},  {load_track_player, 727, 0x00},
    {load_track_player, 728, 0x00},  {load_track_player, 729, 0x00},
    {load_track_player, 730, 0x00},  {load_track_player, 731, 0x00},
    {load_track_player, 732, 0x00},  {load_track_player, 733, 0x00},
    {load_track_player, 734, 0x00},  {load_track_player, 735, 0x00},
    {load_track_player, 9056, 0x00}, {load_track_player, 9057, 0x00},
    {load_track_player, 9058, 0x00}, {load_track_player, 9059, 0x00},
    {load_track_player, 9060, 0x02}, {load_track_player, 9061, 0x00},
    {load_track_player, 9062, 0x00}, {load_track_player, 9063, 0x00},
    {load_track_player, 9064, 0x00}, {load_track_player, 9065, 0x00},
    {load_track_player, 9066, 0x00}, {load_track_player, 9067, 0x00},
    {load_track_player, 9068, 0x40}, {load_track_player, 9069, 0x00},
    {load_track_player, 9070, 0x00}, {load_track_player, 9071, 0x00},
    {load_track_player, 9072, 0x01}, {load_track_player, 9073, 0x00},
    {load_track_player, 9074, 0x00}, {load_track_player, 9075, 0x00},
    {load_track_player, 9076, 0x01}, {load_track_player, 9077, 0x00},
    {load_track_player, 9078, 0x00}, {load_track_player, 9079, 0x00},
    {load_track_player, 9080, 0x00}, {load_track_player, 9081, 0x00},
    {load_track_player, 9082, 0x00}, {load_track_player, 9083, 0x00},
};

enum LoadTrackCalled : uint8_t { load_track_calls_variant, load_track_calls_count_files };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadTrackCall {
    LoadTrackCalled called{};
    uint8_t argument_count{};
    LoadTrackRef arguments[2]{};
    LoadTrackRef result{};
};

inline constexpr LoadTrackCall load_track_calls[] = {
    {load_track_calls_variant, 0, {}, {-1, 0}},
    {load_track_calls_count_files, 2, {{-2, 0}, {-1, 0}}, {-1, 17}},
    {load_track_calls_variant, 0, {}, {-1, 0}},
    {load_track_calls_count_files, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases mvnwsnyhzz.

// Reference cases, generated: set mnxvpwqwrm, 5 cases. Do not edit by hand.
enum OpenStreamBuffer : int8_t { open_stream_player, open_stream_file };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenStreamRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OpenStreamCase {
    const char* name{};
    OpenStreamRef self{};
    OpenStreamRef path{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    OpenStreamRef host_close{};
    OpenStreamRef host_open{};
    OpenStreamRef host_start{};
    OpenStreamRef host_level{};
    int32_t result{};
    /// Index into open_stream_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OpenStreamCase open_stream_cases[] = {
    {"failure",
     {open_stream_player, 0},
     {open_stream_file, 0},
     53u,
     256,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     0,
     0,
     0,
     0,
     0},
    {"replace",
     {open_stream_player, 0},
     {open_stream_file, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     1,
     2,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     1,
     0,
     1,
     0,
     4},
    {"start",
     {open_stream_player, 0},
     {open_stream_file, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     0u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     1,
     1,
     1,
     4,
     3},
    {"missing",
     {open_stream_player, 0},
     {open_stream_file, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     0,
     2,
     1,
     7,
     2},
    {"unavailable",
     {open_stream_player, 0},
     {open_stream_file, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     0u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     0,
     3,
     0,
     9,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpenStreamChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr OpenStreamChange open_stream_changes[] = {
    {open_stream_player, 9064, 0x57},
    {open_stream_player, 9064, 0x57},
    {open_stream_player, 9064, 0x00},
};

enum OpenStreamCalled : uint8_t {
    open_stream_calls_close,
    open_stream_calls_open,
    open_stream_calls_start,
    open_stream_calls_level
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenStreamCall {
    OpenStreamCalled called{};
    uint8_t argument_count{};
    OpenStreamRef arguments[3]{};
    OpenStreamRef result{};
};

inline constexpr OpenStreamCall open_stream_calls[] = {
    {open_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {open_stream_calls_open, 3, {{-1, 53}, {open_stream_file, 0}, {-1, 0}}, {-1, 87}},
    {open_stream_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {open_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {open_stream_calls_open, 3, {{-1, 53}, {open_stream_file, 0}, {-1, 0}}, {-1, 87}},
    {open_stream_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {open_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {open_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {open_stream_calls_open, 3, {{-1, 53}, {open_stream_file, 0}, {-1, 0}}, {-1, 0}},
    {open_stream_calls_open, 3, {{-1, 53}, {open_stream_file, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases mnxvpwqwrm.

// Reference cases, generated: set mjtqwtqngq, 3 cases. Do not edit by hand.
enum OpenTrackBuffer : int8_t { open_track_player, open_track_game, open_track_console };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenTrackRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OpenTrackCase {
    const char* name{};
    OpenTrackRef tokens{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    OpenTrackRef game_player{};
    OpenTrackRef host_close{};
    OpenTrackRef host_open{};
    OpenTrackRef host_start{};
    OpenTrackRef host_level{};
    OpenTrackRef match{};
    /// Index into open_track_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into open_track_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OpenTrackCase open_track_cases[] = {
    {"0",
     {open_track_console, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     3,
     63u,
     79,
     1,
     1,
     {open_track_player, 0},
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {open_track_game, 0},
     0,
     1,
     0,
     6},
    {"1",
     {open_track_console, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     3,
     63u,
     79,
     1,
     1,
     {open_track_player, 0},
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {open_track_game, 0},
     1,
     1,
     6,
     6},
    {"2",
     {open_track_console, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     3,
     63u,
     79,
     1,
     1,
     {open_track_player, 0},
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {open_track_game, 0},
     2,
     1,
     12,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpenTrackChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr OpenTrackChange open_track_changes[] = {
    {open_track_player, 9064, 0x57},
    {open_track_player, 9064, 0x57},
    {open_track_player, 9064, 0x57},
};

enum OpenTrackCalled : uint8_t {
    open_track_calls_close,
    open_track_calls_open,
    open_track_calls_start,
    open_track_calls_level,
    open_track_calls_number,
    open_track_calls_variant
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenTrackCall {
    OpenTrackCalled called{};
    uint8_t argument_count{};
    OpenTrackRef arguments[3]{};
    OpenTrackRef result{};
};

inline constexpr OpenTrackCall open_track_calls[] = {
    {open_track_calls_number, 3, {{open_track_console, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {open_track_calls_variant, 0, {}, {-1, 0}},
    {open_track_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {open_track_calls_open, 3, {{-1, 53}, {-2, 0}, {-1, 0}}, {-1, 87}},
    {open_track_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {open_track_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {open_track_calls_number, 3, {{open_track_console, 0}, {-1, 1}, {-1, 0}}, {-1, 271}},
    {open_track_calls_variant, 0, {}, {-1, 0}},
    {open_track_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {open_track_calls_open, 3, {{-1, 53}, {-2, 0}, {-1, 0}}, {-1, 87}},
    {open_track_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {open_track_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {open_track_calls_number, 3, {{open_track_console, 0}, {-1, 1}, {-1, 0}}, {-1, 4294967294}},
    {open_track_calls_variant, 0, {}, {-1, 0}},
    {open_track_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {open_track_calls_open, 3, {{-1, 53}, {-2, 0}, {-1, 0}}, {-1, 87}},
    {open_track_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {open_track_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
};
// End of reference cases mjtqwtqngq.

// Reference cases, generated: set gvzzmkjmjp, 5 cases. Do not edit by hand.
enum PauseStreamBuffer : int8_t { pause_stream_player, pause_stream_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PauseStreamRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PauseStreamCase {
    const char* name{};
    int32_t resume{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    PauseStreamRef game_player{};
    PauseStreamRef host_pause{};
    PauseStreamRef match{};
    /// Index into pause_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PauseStreamCase pause_stream_cases[] = {
    {"0",
     1,
     53u,
     0,
     0,
     3,
     0,
     0,
     3,
     63u,
     79,
     1,
     1,
     {-1, 0},
     {-1, 131328},
     {pause_stream_game, 0},
     0,
     0},
    {"1",
     0,
     53u,
     0,
     0,
     3,
     0,
     0,
     3,
     63u,
     79,
     1,
     1,
     {pause_stream_player, 0},
     {-1, 131328},
     {pause_stream_game, 0},
     0,
     1},
    {"2",
     1,
     53u,
     0,
     0,
     3,
     0,
     0,
     3,
     63u,
     79,
     1,
     1,
     {pause_stream_player, 0},
     {-1, 131328},
     {pause_stream_game, 0},
     1,
     1},
    {"3",
     -1,
     53u,
     0,
     0,
     3,
     0,
     0,
     3,
     63u,
     79,
     1,
     1,
     {pause_stream_player, 0},
     {-1, 131328},
     {pause_stream_game, 0},
     2,
     1},
    {"4",
     256,
     53u,
     0,
     0,
     3,
     0,
     0,
     3,
     63u,
     79,
     1,
     1,
     {pause_stream_player, 0},
     {-1, 131328},
     {pause_stream_game, 0},
     3,
     1},
};

enum PauseStreamCalled : uint8_t { pause_stream_calls_pause };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PauseStreamCall {
    PauseStreamCalled called{};
    uint8_t argument_count{};
    PauseStreamRef arguments[2]{};
    PauseStreamRef result{};
};

inline constexpr PauseStreamCall pause_stream_calls[] = {
    {pause_stream_calls_pause, 2, {{-1, 63}, {-1, 1}}, {-1, 0}},
    {pause_stream_calls_pause, 2, {{-1, 63}, {-1, 0}}, {-1, 0}},
    {pause_stream_calls_pause, 2, {{-1, 63}, {-1, 0}}, {-1, 0}},
    {pause_stream_calls_pause, 2, {{-1, 63}, {-1, 0}}, {-1, 0}},
};
// End of reference cases gvzzmkjmjp.

// Reference cases, generated: set vqzhjgnwtq, 28 cases. Do not edit by hand.
enum PumpStreamBuffer : int8_t { pump_stream_player };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PumpStreamRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PumpStreamCase {
    const char* name{};
    PumpStreamRef self{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    PumpStreamRef host_close{};
    PumpStreamRef host_open{};
    PumpStreamRef host_start{};
    PumpStreamRef host_level{};
    PumpStreamRef host_status{};
    PumpStreamRef host_callback{};
    /// Index into pump_stream_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pump_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PumpStreamCase pump_stream_cases[] = {
    {"failed",
     {pump_stream_player, 0},
     53u,
     256,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     0,
     0,
     0,
     0},
    {"empty",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     0,
     0,
     0,
     1,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     0,
     0,
     0,
     0},
    {"stopped",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     1,
     0,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     0,
     1,
     0,
     1},
    {"held",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     1,
     2,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     1,
     0,
     1,
     0},
    {"off idle",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     0,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     1,
     1,
     1,
     1},
    {"off playing",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     0,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     2,
     2,
     2,
     2},
    {"off closed",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     0,
     0u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     4,
     1,
     4,
     0},
    {"other",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     3,
     63u,
     79,
     1,
     3,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     5,
     1,
     4,
     2},
    {"playing",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     6,
     0,
     6,
     3},
    {"negative",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     -1,
     1,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     6,
     5,
     9,
     8},
    {"first",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     0u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     11,
     2,
     17,
     6},
    {"second",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     1,
     1,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     13,
     2,
     23,
     8},
    {"equal",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     2,
     1,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     15,
     2,
     31,
     8},
    {"past last",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     3,
     1,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     17,
     2,
     39,
     8},
    {"wrapped",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     2147483647,
     1,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     19,
     5,
     47,
     8},
    {"missing",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     1,
     3,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     24,
     3,
     55,
     5},
    {"number",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     256,
     0,
     2,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     27,
     2,
     60,
     8},
    {"first number",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     1,
     -1,
     2,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     29,
     5,
     68,
     8},
    {"wrap number",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     1,
     2,
     2,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     34,
     2,
     76,
     8},
    {"name",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     2,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     36,
     2,
     84,
     7},
    {"last name",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     1,
     2,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     38,
     2,
     91,
     7},
    {"wrap name",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     2,
     2,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     40,
     2,
     98,
     7},
    {"negative name",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     -2,
     2,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     42,
     5,
     105,
     7},
    {"playing list",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     2,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     47,
     0,
     112,
     3},
    {"missing name",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     2,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     47,
     2,
     115,
     4},
    {"other closed",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     4,
     0u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     49,
     0,
     119,
     1},
    {"no enable test",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     3,
     2,
     0u,
     79,
     0,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     49,
     2,
     120,
     5},
    {"wrap list",
     {pump_stream_player, 0},
     53u,
     0,
     0,
     2,
     0,
     2147483647,
     2,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     {-1, 131392},
     {-1, 131408},
     51,
     5,
     125,
     7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PumpStreamChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PumpStreamChange pump_stream_changes[] = {
    {pump_stream_player, 9064, 0x00}, {pump_stream_player, 9076, 0x00},
    {pump_stream_player, 9064, 0x00}, {pump_stream_player, 9076, 0x00},
    {pump_stream_player, 9076, 0x00}, {pump_stream_player, 9076, 0x01},
    {pump_stream_player, 9056, 0x01}, {pump_stream_player, 9057, 0x00},
    {pump_stream_player, 9058, 0x00}, {pump_stream_player, 9059, 0x00},
    {pump_stream_player, 9064, 0x57}, {pump_stream_player, 9056, 0x01},
    {pump_stream_player, 9064, 0x57}, {pump_stream_player, 9056, 0x02},
    {pump_stream_player, 9064, 0x57}, {pump_stream_player, 9056, 0x03},
    {pump_stream_player, 9064, 0x57}, {pump_stream_player, 9056, 0x01},
    {pump_stream_player, 9064, 0x57}, {pump_stream_player, 9056, 0x00},
    {pump_stream_player, 9057, 0x00}, {pump_stream_player, 9058, 0x00},
    {pump_stream_player, 9059, 0x80}, {pump_stream_player, 9064, 0x57},
    {pump_stream_player, 9056, 0x01}, {pump_stream_player, 9064, 0x00},
    {pump_stream_player, 9076, 0x01}, {pump_stream_player, 9056, 0x01},
    {pump_stream_player, 9064, 0x57}, {pump_stream_player, 9056, 0x00},
    {pump_stream_player, 9057, 0x00}, {pump_stream_player, 9058, 0x00},
    {pump_stream_player, 9059, 0x00}, {pump_stream_player, 9064, 0x57},
    {pump_stream_player, 9056, 0x00}, {pump_stream_player, 9064, 0x57},
    {pump_stream_player, 9056, 0x01}, {pump_stream_player, 9064, 0x57},
    {pump_stream_player, 9056, 0x02}, {pump_stream_player, 9064, 0x57},
    {pump_stream_player, 9056, 0x00}, {pump_stream_player, 9064, 0x57},
    {pump_stream_player, 9056, 0x00}, {pump_stream_player, 9057, 0x00},
    {pump_stream_player, 9058, 0x00}, {pump_stream_player, 9059, 0x00},
    {pump_stream_player, 9064, 0x57}, {pump_stream_player, 9056, 0x01},
    {pump_stream_player, 9064, 0x00}, {pump_stream_player, 9056, 0x01},
    {pump_stream_player, 9064, 0x57}, {pump_stream_player, 9056, 0x00},
    {pump_stream_player, 9057, 0x00}, {pump_stream_player, 9058, 0x00},
    {pump_stream_player, 9059, 0x00}, {pump_stream_player, 9064, 0x57},
};

enum PumpStreamCalled : uint8_t {
    pump_stream_calls_close,
    pump_stream_calls_open,
    pump_stream_calls_start,
    pump_stream_calls_level,
    pump_stream_calls_status,
    pump_stream_calls_callback,
    pump_stream_calls_variant
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PumpStreamCall {
    PumpStreamCalled called{};
    uint8_t argument_count{};
    PumpStreamRef arguments[3]{};
    PumpStreamRef result{};
};

inline constexpr PumpStreamCall pump_stream_calls[] = {
    {pump_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_status, 1, {{-1, 63}}, {-1, 2}},
    {pump_stream_calls_status, 1, {{-1, 63}}, {-1, 4}},
    {pump_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 63}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 63}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_status, 1, {{-1, 63}}, {-1, 4}},
    {pump_stream_calls_level, 2, {{-1, 63}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 63}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_status, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_variant, 0, {}, {-1, 0}},
    {pump_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_open, 3, {{-1, 53}, {-2, 0}, {-1, 0}}, {-1, 87}},
    {pump_stream_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 87}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_variant, 0, {}, {-1, 0}},
    {pump_stream_calls_open, 3, {{-1, 53}, {-2, 0}, {-1, 0}}, {-1, 87}},
    {pump_stream_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 87}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_status, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_variant, 0, {}, {-1, 0}},
    {pump_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_open, 3, {{-1, 53}, {-2, 0}, {-1, 0}}, {-1, 87}},
    {pump_stream_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 87}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_status, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_variant, 0, {}, {-1, 0}},
    {pump_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_open, 3, {{-1, 53}, {-2, 0}, {-1, 0}}, {-1, 87}},
    {pump_stream_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 87}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_status, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_variant, 0, {}, {-1, 0}},
    {pump_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_open, 3, {{-1, 53}, {-2, 0}, {-1, 0}}, {-1, 87}},
    {pump_stream_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 87}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_status, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_variant, 0, {}, {-1, 0}},
    {pump_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_open, 3, {{-1, 53}, {-2, 0}, {-1, 0}}, {-1, 87}},
    {pump_stream_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 87}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_status, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_variant, 0, {}, {-1, 0}},
    {pump_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_open, 3, {{-1, 53}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_status, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_variant, 0, {}, {-1, 0}},
    {pump_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_open, 3, {{-1, 53}, {-2, 0}, {-1, 0}}, {-1, 87}},
    {pump_stream_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 87}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_status, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_variant, 0, {}, {-1, 0}},
    {pump_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_open, 3, {{-1, 53}, {-2, 0}, {-1, 0}}, {-1, 87}},
    {pump_stream_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 87}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_status, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_variant, 0, {}, {-1, 0}},
    {pump_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_open, 3, {{-1, 53}, {-2, 0}, {-1, 0}}, {-1, 87}},
    {pump_stream_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 87}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_status, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_open, 3, {{-1, 53}, {pump_stream_player, 996}, {-1, 0}}, {-1, 87}},
    {pump_stream_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 87}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_status, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_open, 3, {{-1, 53}, {pump_stream_player, 1256}, {-1, 0}}, {-1, 87}},
    {pump_stream_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 87}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_status, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_open, 3, {{-1, 53}, {pump_stream_player, 736}, {-1, 0}}, {-1, 87}},
    {pump_stream_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 87}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_status, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_open, 3, {{-1, 53}, {pump_stream_player, 736}, {-1, 0}}, {-1, 87}},
    {pump_stream_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 87}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_status, 1, {{-1, 63}}, {-1, 4}},
    {pump_stream_calls_level, 2, {{-1, 63}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 63}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_status, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_open, 3, {{-1, 53}, {pump_stream_player, 996}, {-1, 0}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 0}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_open, 3, {{-1, 53}, {pump_stream_player, 996}, {-1, 0}}, {-1, 87}},
    {pump_stream_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 87}, {-3, 0}}, {-1, 0}},
    {pump_stream_calls_status, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {pump_stream_calls_open, 3, {{-1, 53}, {pump_stream_player, 736}, {-1, 0}}, {-1, 87}},
    {pump_stream_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {pump_stream_calls_callback, 2, {{-1, 87}, {-3, 0}}, {-1, 0}},
};
// End of reference cases vqzhjgnwtq.

// Reference cases, generated: set qwzrpvnynk, 2 cases. Do not edit by hand.
enum QueryPlayerBuffer : int8_t { query_player_player };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct QueryPlayerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct QueryPlayerCase {
    const char* name{};
    QueryPlayerRef self{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    int32_t result{};
    /// Index into query_player_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into query_player_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr QueryPlayerCase query_player_cases[] = {
    {"empty", {query_player_player, 0}, 53u, 0, 0, 3, 0, 0, 1, 63u, 79, 1, 1, 0, 0, 1, 0, 2},
    {"matches", {query_player_player, 0}, 53u, 0, 0, 3, 0, 0, 1, 63u, 79, 1, 1, 4, 1, 1, 2, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct QueryPlayerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr QueryPlayerChange query_player_changes[] = {
    {query_player_player, 696, 0x00},
    {query_player_player, 696, 0x04},
};

enum QueryPlayerCalled : uint8_t { query_player_calls_variant, query_player_calls_count_files };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct QueryPlayerCall {
    QueryPlayerCalled called{};
    uint8_t argument_count{};
    QueryPlayerRef arguments[2]{};
    QueryPlayerRef result{};
};

inline constexpr QueryPlayerCall query_player_calls[] = {
    {query_player_calls_variant, 0, {}, {-1, 0}},
    {query_player_calls_count_files, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {query_player_calls_variant, 0, {}, {-1, 0}},
    {query_player_calls_count_files, 2, {{-2, 0}, {-1, 0}}, {-1, 4}},
};
// End of reference cases qwzrpvnynk.

// Reference cases, generated: set rxsnyhmgmy, 3 cases. Do not edit by hand.
enum SelectTrackBuffer : int8_t { select_track_player };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectTrackRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectTrackCase {
    const char* name{};
    SelectTrackRef self{};
    int32_t value{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    SelectTrackRef host_close{};
    SelectTrackRef host_open{};
    SelectTrackRef host_start{};
    SelectTrackRef host_level{};
    int32_t result{};
    /// Index into select_track_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into select_track_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectTrackCase select_track_cases[] = {
    {"first",
     {select_track_player, 0},
     1,
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     1,
     0,
     1,
     0,
     5},
    {"negative",
     {select_track_player, 0},
     -312,
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     0u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     1,
     1,
     1,
     5,
     4},
    {"zero",
     {select_track_player, 0},
     0,
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {-1, 131376},
     0,
     2,
     1,
     9,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelectTrackChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SelectTrackChange select_track_changes[] = {
    {select_track_player, 9064, 0x57},
    {select_track_player, 9064, 0x57},
    {select_track_player, 9064, 0x00},
};

enum SelectTrackCalled : uint8_t {
    select_track_calls_close,
    select_track_calls_open,
    select_track_calls_start,
    select_track_calls_level,
    select_track_calls_variant
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectTrackCall {
    SelectTrackCalled called{};
    uint8_t argument_count{};
    SelectTrackRef arguments[3]{};
    SelectTrackRef result{};
};

inline constexpr SelectTrackCall select_track_calls[] = {
    {select_track_calls_variant, 0, {}, {-1, 0}},
    {select_track_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {select_track_calls_open, 3, {{-1, 53}, {-2, 0}, {-1, 0}}, {-1, 87}},
    {select_track_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {select_track_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {select_track_calls_variant, 0, {}, {-1, 0}},
    {select_track_calls_open, 3, {{-1, 53}, {-2, 0}, {-1, 0}}, {-1, 87}},
    {select_track_calls_start, 1, {{-1, 87}}, {-1, 0}},
    {select_track_calls_level, 2, {{-1, 87}, {-1, 79}}, {-1, 0}},
    {select_track_calls_variant, 0, {}, {-1, 0}},
    {select_track_calls_close, 1, {{-1, 63}}, {-1, 0}},
    {select_track_calls_open, 3, {{-1, 53}, {-2, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases rxsnyhmgmy.

// Reference cases, generated: set nqnzgpphpn, 4 cases. Do not edit by hand.
enum SetEnabledBuffer : int8_t { set_enabled_player };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetEnabledRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetEnabledCase {
    const char* name{};
    SetEnabledRef self{};
    int32_t value{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    SetEnabledRef host_close{};
    /// Index into set_enabled_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into set_enabled_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SetEnabledCase set_enabled_cases[] = {
    {"enable",
     {set_enabled_player, 0},
     1,
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     0,
     0,
     {-1, 131328},
     0,
     2,
     0,
     0},
    {"keep word",
     {set_enabled_player, 0},
     -256,
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     1,
     2,
     {-1, 131328},
     2,
     5,
     0,
     0},
    {"disable",
     {set_enabled_player, 0},
     0,
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     7,
     3,
     0,
     1},
    {"empty",
     {set_enabled_player, 0},
     0,
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     0u,
     79,
     1,
     1,
     {-1, 131328},
     10,
     2,
     1,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetEnabledChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetEnabledChange set_enabled_changes[] = {
    {set_enabled_player, 9072, 0x01},
    {set_enabled_player, 9076, 0x01},
    {set_enabled_player, 9072, 0x00},
    {set_enabled_player, 9073, 0xff},
    {set_enabled_player, 9074, 0xff},
    {set_enabled_player, 9075, 0xff},
    {set_enabled_player, 9076, 0x01},
    {set_enabled_player, 9064, 0x00},
    {set_enabled_player, 9072, 0x00},
    {set_enabled_player, 9076, 0x00},
    {set_enabled_player, 9072, 0x00},
    {set_enabled_player, 9076, 0x00},
};

enum SetEnabledCalled : uint8_t { set_enabled_calls_close };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SetEnabledCall {
    SetEnabledCalled called{};
    uint8_t argument_count{};
    SetEnabledRef arguments[1]{};
    SetEnabledRef result{};
};

inline constexpr SetEnabledCall set_enabled_calls[] = {
    {set_enabled_calls_close, 1, {{-1, 63}}, {-1, 0}},
};
// End of reference cases nqnzgpphpn.

// Reference cases, generated: set ggzvxtsrgt, 4 cases. Do not edit by hand.
enum SetModeBuffer : int8_t { set_mode_player };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetModeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetModeCase {
    const char* name{};
    SetModeRef self{};
    int32_t value{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    SetModeRef host_close{};
    int32_t result{};
    /// Index into set_mode_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into set_mode_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SetModeCase set_mode_cases[] = {
    {"off", {set_mode_player, 0}, 0, 53u, 0, 0, 3, 0, 0, 1, 63u, 79, 1,
     1,     {-1, 131328},         1, 0,   3, 0, 1},
    {"off idle", {set_mode_player, 0}, 0, 53u, 0, 0, 3, 0, 0, 1, 0u, 79, 1,
     1,          {-1, 131328},         1, 3,   1, 1, 0},
    {"change", {set_mode_player, 0}, 2, 53u, 0, 0, 3, 0, 0, 1, 63u, 79, 1,
     1,        {-1, 131328},         1, 4,   1, 1, 0},
    {"other", {set_mode_player, 0}, 256, 53u, 0, 0, 3, 0, 0, 1, 63u, 79, 1,
     1,       {-1, 131328},         1,   5,   2, 1, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetModeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetModeChange set_mode_changes[] = {
    {set_mode_player, 9060, 0x00},
    {set_mode_player, 9064, 0x00},
    {set_mode_player, 9076, 0x00},
    {set_mode_player, 9060, 0x00},
    {set_mode_player, 9060, 0x02},
    {set_mode_player, 9060, 0x00},
    {set_mode_player, 9061, 0x01},
};

enum SetModeCalled : uint8_t { set_mode_calls_close };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SetModeCall {
    SetModeCalled called{};
    uint8_t argument_count{};
    SetModeRef arguments[1]{};
    SetModeRef result{};
};

inline constexpr SetModeCall set_mode_calls[] = {
    {set_mode_calls_close, 1, {{-1, 63}}, {-1, 0}},
};
// End of reference cases ggzvxtsrgt.

// Reference cases, generated: set hssmtxrnjq, 6 cases. Do not edit by hand.
enum SetPausedBuffer : int8_t { set_paused_player };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetPausedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetPausedCase {
    const char* name{};
    SetPausedRef self{};
    int32_t value{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    SetPausedRef host_pause{};
    int32_t result{};
    /// Index into set_paused_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SetPausedCase set_paused_cases[] = {
    {"disabled",
     {set_paused_player, 0},
     1,
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     0,
     1,
     {-1, 131328},
     1,
     0,
     0},
    {"closed",
     {set_paused_player, 0},
     0,
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     0u,
     79,
     1,
     1,
     {-1, 131328},
     1,
     0,
     0},
    {"idle",
     {set_paused_player, 0},
     1,
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     1,
     0,
     {-1, 131328},
     1,
     0,
     0},
    {"pause",
     {set_paused_player, 0},
     1,
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     1,
     0,
     1},
    {"resume",
     {set_paused_player, 0},
     0,
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     1,
     1,
     1},
    {"word",
     {set_paused_player, 0},
     256,
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     256,
     2,
     {-1, 131328},
     1,
     2,
     1},
};

enum SetPausedCalled : uint8_t { set_paused_calls_pause };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SetPausedCall {
    SetPausedCalled called{};
    uint8_t argument_count{};
    SetPausedRef arguments[2]{};
    SetPausedRef result{};
};

inline constexpr SetPausedCall set_paused_calls[] = {
    {set_paused_calls_pause, 2, {{-1, 63}, {-1, 1}}, {-1, 0}},
    {set_paused_calls_pause, 2, {{-1, 63}, {-1, 0}}, {-1, 0}},
    {set_paused_calls_pause, 2, {{-1, 63}, {-1, 256}}, {-1, 0}},
};
// End of reference cases hssmtxrnjq.

// Reference cases, generated: set rszzzyzhzk, 3 cases. Do not edit by hand.
enum SetVolumeBuffer : int8_t { set_volume_player };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetVolumeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetVolumeCase {
    const char* name{};
    SetVolumeRef self{};
    int32_t value{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    SetVolumeRef host_level{};
    /// Index into set_volume_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into set_volume_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SetVolumeCase set_volume_cases[] = {
    {"closed",
     {set_volume_player, 0},
     0,
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     0u,
     79,
     1,
     1,
     {-1, 131328},
     0,
     1,
     0,
     0},
    {"change",
     {set_volume_player, 0},
     127,
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     1,
     1,
     0,
     1},
    {"full word",
     {set_volume_player, 0},
     -256,
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     2,
     4,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetVolumeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetVolumeChange set_volume_changes[] = {
    {set_volume_player, 9068, 0x00},
    {set_volume_player, 9068, 0x7f},
    {set_volume_player, 9068, 0x00},
    {set_volume_player, 9069, 0xff},
    {set_volume_player, 9070, 0xff},
    {set_volume_player, 9071, 0xff},
};

enum SetVolumeCalled : uint8_t { set_volume_calls_level };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SetVolumeCall {
    SetVolumeCalled called{};
    uint8_t argument_count{};
    SetVolumeRef arguments[2]{};
    SetVolumeRef result{};
};

inline constexpr SetVolumeCall set_volume_calls[] = {
    {set_volume_calls_level, 2, {{-1, 63}, {-1, 127}}, {-1, 0}},
    {set_volume_calls_level, 2, {{-1, 63}, {-1, 4294967040}}, {-1, 0}},
};
// End of reference cases rszzzyzhzk.

// Reference cases, generated: set kkvwhgpzpz, 8 cases. Do not edit by hand.
enum ShuffleBuffer : int8_t { shuffle_player, shuffle_names, shuffle_thread };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShuffleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShuffleCase {
    const char* name{};
    ShuffleRef self{};
    ShuffleRef list{};
    uint32_t thread_seed{};
    /// Index into shuffle_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into shuffle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ShuffleCase shuffle_cases[] = {
    {"empty", {shuffle_player, 0}, {shuffle_names, 0}, 7u, 0, 4, 0, 0},
    {"one", {shuffle_player, 0}, {shuffle_names, 0}, 13u, 4, 17, 0, 1},
    {"retry", {shuffle_player, 0}, {shuffle_names, 0}, 1u, 21, 32, 1, 6},
    {"midpoint", {shuffle_player, 0}, {shuffle_names, 0}, 15040u, 53, 17, 7, 3},
    {"seventh", {shuffle_player, 0}, {shuffle_names, 0}, 11456u, 70, 27, 10, 10},
    {"maximum", {shuffle_player, 0}, {shuffle_names, 0}, 30091u, 97, 17, 20, 3},
    {"full", {shuffle_player, 0}, {shuffle_names, 0}, 1301u, 114, 77, 23, 59},
    {"single character", {shuffle_player, 0}, {shuffle_names, 0}, 27u, 191, 14, 82, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShuffleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ShuffleChange shuffle_changes[] = {
    {shuffle_player, 696, 0x00},  {shuffle_player, 697, 0x00},  {shuffle_player, 698, 0x00},
    {shuffle_player, 699, 0x00},  {shuffle_player, 696, 0x01},  {shuffle_player, 697, 0x00},
    {shuffle_player, 698, 0x00},  {shuffle_player, 699, 0x00},  {shuffle_player, 700, 0x00},
    {shuffle_player, 701, 0x00},  {shuffle_player, 702, 0x00},  {shuffle_player, 703, 0x00},
    {shuffle_player, 736, 0x73},  {shuffle_player, 737, 0x6f},  {shuffle_player, 738, 0x6c},
    {shuffle_player, 739, 0x6f},  {shuffle_player, 740, 0x00},  {shuffle_player, 996, 0x00},
    {shuffle_thread, 20, 0x9c},   {shuffle_thread, 21, 0x12},   {shuffle_thread, 22, 0x51},
    {shuffle_player, 696, 0x04},  {shuffle_player, 697, 0x00},  {shuffle_player, 698, 0x00},
    {shuffle_player, 699, 0x00},  {shuffle_player, 700, 0x00},  {shuffle_player, 701, 0x00},
    {shuffle_player, 702, 0x00},  {shuffle_player, 703, 0x00},  {shuffle_player, 736, 0x6f},
    {shuffle_player, 737, 0x6e},  {shuffle_player, 738, 0x65},  {shuffle_player, 739, 0x00},
    {shuffle_player, 996, 0x74},  {shuffle_player, 997, 0x68},  {shuffle_player, 998, 0x72},
    {shuffle_player, 999, 0x65},  {shuffle_player, 1000, 0x65}, {shuffle_player, 1001, 0x00},
    {shuffle_player, 1256, 0x66}, {shuffle_player, 1257, 0x6f}, {shuffle_player, 1258, 0x75},
    {shuffle_player, 1259, 0x72}, {shuffle_player, 1260, 0x00}, {shuffle_player, 1516, 0x74},
    {shuffle_player, 1517, 0x77}, {shuffle_player, 1518, 0x6f}, {shuffle_player, 1519, 0x00},
    {shuffle_player, 1776, 0x00}, {shuffle_thread, 20, 0x37},   {shuffle_thread, 21, 0x10},
    {shuffle_thread, 22, 0x6c},   {shuffle_thread, 23, 0x3d},   {shuffle_player, 696, 0x02},
    {shuffle_player, 697, 0x00},  {shuffle_player, 698, 0x00},  {shuffle_player, 699, 0x00},
    {shuffle_player, 700, 0x00},  {shuffle_player, 701, 0x00},  {shuffle_player, 702, 0x00},
    {shuffle_player, 703, 0x00},  {shuffle_player, 736, 0x59},  {shuffle_player, 737, 0x00},
    {shuffle_player, 996, 0x58},  {shuffle_player, 997, 0x00},  {shuffle_player, 1256, 0x00},
    {shuffle_thread, 20, 0x15},   {shuffle_thread, 21, 0x29},   {shuffle_thread, 22, 0x09},
    {shuffle_thread, 23, 0x83},   {shuffle_player, 696, 0x07},  {shuffle_player, 697, 0x00},
    {shuffle_player, 698, 0x00},  {shuffle_player, 699, 0x00},  {shuffle_player, 700, 0x00},
    {shuffle_player, 701, 0x00},  {shuffle_player, 702, 0x00},  {shuffle_player, 703, 0x00},
    {shuffle_player, 736, 0x41},  {shuffle_player, 737, 0x00},  {shuffle_player, 996, 0x47},
    {shuffle_player, 997, 0x00},  {shuffle_player, 1256, 0x46}, {shuffle_player, 1257, 0x00},
    {shuffle_player, 1516, 0x43}, {shuffle_player, 1517, 0x00}, {shuffle_player, 1776, 0x42},
    {shuffle_player, 1777, 0x00}, {shuffle_player, 2036, 0x45}, {shuffle_player, 2037, 0x00},
    {shuffle_player, 2296, 0x44}, {shuffle_player, 2297, 0x00}, {shuffle_player, 2556, 0x00},
    {shuffle_thread, 20, 0x42},   {shuffle_thread, 21, 0x8e},   {shuffle_thread, 22, 0x8c},
    {shuffle_thread, 23, 0xc1},   {shuffle_player, 696, 0x02},  {shuffle_player, 697, 0x00},
    {shuffle_player, 698, 0x00},  {shuffle_player, 699, 0x00},  {shuffle_player, 700, 0x00},
    {shuffle_player, 701, 0x00},  {shuffle_player, 702, 0x00},  {shuffle_player, 703, 0x00},
    {shuffle_player, 736, 0x59},  {shuffle_player, 737, 0x00},  {shuffle_player, 996, 0x58},
    {shuffle_player, 997, 0x00},  {shuffle_player, 1256, 0x00}, {shuffle_thread, 20, 0xac},
    {shuffle_thread, 21, 0xd9},   {shuffle_thread, 22, 0xb5},   {shuffle_thread, 23, 0x32},
    {shuffle_player, 696, 0x20},  {shuffle_player, 697, 0x00},  {shuffle_player, 698, 0x00},
    {shuffle_player, 699, 0x00},  {shuffle_player, 700, 0x00},  {shuffle_player, 701, 0x00},
    {shuffle_player, 702, 0x00},  {shuffle_player, 703, 0x00},  {shuffle_player, 736, 0x45},
    {shuffle_player, 737, 0x00},  {shuffle_player, 996, 0x60},  {shuffle_player, 997, 0x00},
    {shuffle_player, 1256, 0x5e}, {shuffle_player, 1257, 0x00}, {shuffle_player, 1516, 0x50},
    {shuffle_player, 1517, 0x00}, {shuffle_player, 1776, 0x5a}, {shuffle_player, 1777, 0x00},
    {shuffle_player, 2036, 0x49}, {shuffle_player, 2037, 0x00}, {shuffle_player, 2296, 0x5b},
    {shuffle_player, 2297, 0x00}, {shuffle_player, 2556, 0x59}, {shuffle_player, 2557, 0x00},
    {shuffle_player, 2816, 0x5d}, {shuffle_player, 2817, 0x00}, {shuffle_player, 3076, 0x4a},
    {shuffle_player, 3077, 0x00}, {shuffle_player, 3336, 0x54}, {shuffle_player, 3337, 0x00},
    {shuffle_player, 3596, 0x41}, {shuffle_player, 3597, 0x00}, {shuffle_player, 3856, 0x5f},
    {shuffle_player, 3857, 0x00}, {shuffle_player, 4116, 0x58}, {shuffle_player, 4117, 0x00},
    {shuffle_player, 4376, 0x5c}, {shuffle_player, 4377, 0x00}, {shuffle_player, 4636, 0x42},
    {shuffle_player, 4637, 0x00}, {shuffle_player, 4896, 0x4c}, {shuffle_player, 4897, 0x00},
    {shuffle_player, 5156, 0x4f}, {shuffle_player, 5157, 0x00}, {shuffle_player, 5416, 0x44},
    {shuffle_player, 5417, 0x00}, {shuffle_player, 5676, 0x47}, {shuffle_player, 5677, 0x00},
    {shuffle_player, 5936, 0x4b}, {shuffle_player, 5937, 0x00}, {shuffle_player, 6196, 0x48},
    {shuffle_player, 6197, 0x00}, {shuffle_player, 6456, 0x57}, {shuffle_player, 6457, 0x00},
    {shuffle_player, 6716, 0x43}, {shuffle_player, 6717, 0x00}, {shuffle_player, 6976, 0x53},
    {shuffle_player, 6977, 0x00}, {shuffle_player, 7236, 0x46}, {shuffle_player, 7237, 0x00},
    {shuffle_player, 7496, 0x4e}, {shuffle_player, 7497, 0x00}, {shuffle_player, 7756, 0x52},
    {shuffle_player, 7757, 0x00}, {shuffle_player, 8016, 0x56}, {shuffle_player, 8017, 0x00},
    {shuffle_player, 8276, 0x55}, {shuffle_player, 8277, 0x00}, {shuffle_player, 8536, 0x4d},
    {shuffle_player, 8537, 0x00}, {shuffle_player, 8796, 0x51}, {shuffle_player, 8797, 0x00},
    {shuffle_player, 9056, 0x00}, {shuffle_thread, 20, 0xd6},   {shuffle_thread, 21, 0x4b},
    {shuffle_thread, 22, 0x97},   {shuffle_thread, 23, 0xc1},   {shuffle_player, 696, 0x01},
    {shuffle_player, 697, 0x00},  {shuffle_player, 698, 0x00},  {shuffle_player, 699, 0x00},
    {shuffle_player, 700, 0x00},  {shuffle_player, 701, 0x00},  {shuffle_player, 702, 0x00},
    {shuffle_player, 703, 0x00},  {shuffle_player, 736, 0x61},  {shuffle_player, 737, 0x00},
    {shuffle_player, 996, 0x00},  {shuffle_thread, 20, 0x72},   {shuffle_thread, 21, 0xca},
    {shuffle_thread, 22, 0x7e},
};

enum ShuffleCalled : uint8_t { shuffle_calls_thread };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShuffleCall {
    ShuffleCalled called{};
    uint8_t argument_count{};
    ShuffleRef arguments[1]{};
    ShuffleRef result{};
};

inline constexpr ShuffleCall shuffle_calls[] = {
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
    {shuffle_calls_thread, 0, {}, {shuffle_thread, 0}},
};
// End of reference cases kkvwhgpzpz.

// Reference cases, generated: set qjjsxwqhsp, 6 cases. Do not edit by hand.
enum ShuffleNumbersBuffer : int8_t {
    shuffle_numbers_player,
    shuffle_numbers_source,
    shuffle_numbers_thread
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShuffleNumbersRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShuffleNumbersCase {
    const char* name{};
    ShuffleNumbersRef self{};
    ShuffleNumbersRef list{};
    uint8_t source_values[33]{};
    uint32_t thread_seed{};
    /// Index into shuffle_numbers_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into shuffle_numbers_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ShuffleNumbersCase shuffle_numbers_cases[] = {
    {"absent",
     {shuffle_numbers_player, 0},
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     33u,
     0,
     4,
     0,
     0},
    {"empty",
     {shuffle_numbers_player, 0},
     {shuffle_numbers_source, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     55u,
     4,
     9,
     0,
     0},
    {"one",
     {shuffle_numbers_player, 0},
     {shuffle_numbers_source, 0},
     {255u, 0u, 3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     2u,
     13,
     13,
     0,
     1},
    {"retry",
     {shuffle_numbers_player, 0},
     {shuffle_numbers_source, 0},
     {4u, 7u, 5u, 250u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1u,
     26,
     17,
     1,
     6},
    {"edge",
     {shuffle_numbers_player, 0},
     {shuffle_numbers_source, 0},
     {1u, 2u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     15040u,
     43,
     15,
     7,
     3},
    {"full",
     {shuffle_numbers_player, 0},
     {shuffle_numbers_source, 0},
     {1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u,
      18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u},
     1301u,
     58,
     45,
     10,
     59},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShuffleNumbersChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ShuffleNumbersChange shuffle_numbers_changes[] = {
    {shuffle_numbers_player, 696, 0x00}, {shuffle_numbers_player, 697, 0x00},
    {shuffle_numbers_player, 698, 0x00}, {shuffle_numbers_player, 699, 0x00},
    {shuffle_numbers_player, 696, 0x00}, {shuffle_numbers_player, 697, 0x00},
    {shuffle_numbers_player, 698, 0x00}, {shuffle_numbers_player, 699, 0x00},
    {shuffle_numbers_player, 700, 0x01}, {shuffle_numbers_player, 701, 0x00},
    {shuffle_numbers_player, 702, 0x00}, {shuffle_numbers_player, 703, 0x00},
    {shuffle_numbers_player, 704, 0x00}, {shuffle_numbers_player, 696, 0x01},
    {shuffle_numbers_player, 697, 0x00}, {shuffle_numbers_player, 698, 0x00},
    {shuffle_numbers_player, 699, 0x00}, {shuffle_numbers_player, 700, 0x01},
    {shuffle_numbers_player, 701, 0x00}, {shuffle_numbers_player, 702, 0x00},
    {shuffle_numbers_player, 703, 0x00}, {shuffle_numbers_player, 704, 0xff},
    {shuffle_numbers_player, 705, 0x00}, {shuffle_numbers_thread, 20, 0xbd},
    {shuffle_numbers_thread, 21, 0x26},  {shuffle_numbers_thread, 22, 0x2d},
    {shuffle_numbers_player, 696, 0x04}, {shuffle_numbers_player, 697, 0x00},
    {shuffle_numbers_player, 698, 0x00}, {shuffle_numbers_player, 699, 0x00},
    {shuffle_numbers_player, 700, 0x01}, {shuffle_numbers_player, 701, 0x00},
    {shuffle_numbers_player, 702, 0x00}, {shuffle_numbers_player, 703, 0x00},
    {shuffle_numbers_player, 704, 0x04}, {shuffle_numbers_player, 705, 0x05},
    {shuffle_numbers_player, 706, 0xfa}, {shuffle_numbers_player, 707, 0x07},
    {shuffle_numbers_player, 708, 0x00}, {shuffle_numbers_thread, 20, 0x37},
    {shuffle_numbers_thread, 21, 0x10},  {shuffle_numbers_thread, 22, 0x6c},
    {shuffle_numbers_thread, 23, 0x3d},  {shuffle_numbers_player, 696, 0x02},
    {shuffle_numbers_player, 697, 0x00}, {shuffle_numbers_player, 698, 0x00},
    {shuffle_numbers_player, 699, 0x00}, {shuffle_numbers_player, 700, 0x01},
    {shuffle_numbers_player, 701, 0x00}, {shuffle_numbers_player, 702, 0x00},
    {shuffle_numbers_player, 703, 0x00}, {shuffle_numbers_player, 704, 0x02},
    {shuffle_numbers_player, 705, 0x01}, {shuffle_numbers_player, 706, 0x00},
    {shuffle_numbers_thread, 20, 0x15},  {shuffle_numbers_thread, 21, 0x29},
    {shuffle_numbers_thread, 22, 0x09},  {shuffle_numbers_thread, 23, 0x83},
    {shuffle_numbers_player, 696, 0x20}, {shuffle_numbers_player, 697, 0x00},
    {shuffle_numbers_player, 698, 0x00}, {shuffle_numbers_player, 699, 0x00},
    {shuffle_numbers_player, 700, 0x01}, {shuffle_numbers_player, 701, 0x00},
    {shuffle_numbers_player, 702, 0x00}, {shuffle_numbers_player, 703, 0x00},
    {shuffle_numbers_player, 704, 0x05}, {shuffle_numbers_player, 705, 0x20},
    {shuffle_numbers_player, 706, 0x1e}, {shuffle_numbers_player, 707, 0x10},
    {shuffle_numbers_player, 708, 0x1a}, {shuffle_numbers_player, 709, 0x09},
    {shuffle_numbers_player, 710, 0x1b}, {shuffle_numbers_player, 711, 0x19},
    {shuffle_numbers_player, 712, 0x1d}, {shuffle_numbers_player, 713, 0x0a},
    {shuffle_numbers_player, 714, 0x14}, {shuffle_numbers_player, 715, 0x01},
    {shuffle_numbers_player, 716, 0x1f}, {shuffle_numbers_player, 717, 0x18},
    {shuffle_numbers_player, 718, 0x1c}, {shuffle_numbers_player, 719, 0x02},
    {shuffle_numbers_player, 720, 0x0c}, {shuffle_numbers_player, 721, 0x0f},
    {shuffle_numbers_player, 722, 0x04}, {shuffle_numbers_player, 723, 0x07},
    {shuffle_numbers_player, 724, 0x0b}, {shuffle_numbers_player, 725, 0x08},
    {shuffle_numbers_player, 726, 0x17}, {shuffle_numbers_player, 727, 0x03},
    {shuffle_numbers_player, 728, 0x13}, {shuffle_numbers_player, 729, 0x06},
    {shuffle_numbers_player, 730, 0x0e}, {shuffle_numbers_player, 731, 0x12},
    {shuffle_numbers_player, 732, 0x16}, {shuffle_numbers_player, 733, 0x15},
    {shuffle_numbers_player, 734, 0x0d}, {shuffle_numbers_player, 735, 0x11},
    {shuffle_numbers_player, 736, 0x00}, {shuffle_numbers_thread, 20, 0xd6},
    {shuffle_numbers_thread, 21, 0x4b},  {shuffle_numbers_thread, 22, 0x97},
    {shuffle_numbers_thread, 23, 0xc1},
};

enum ShuffleNumbersCalled : uint8_t { shuffle_numbers_calls_thread };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShuffleNumbersCall {
    ShuffleNumbersCalled called{};
    uint8_t argument_count{};
    ShuffleNumbersRef arguments[1]{};
    ShuffleNumbersRef result{};
};

inline constexpr ShuffleNumbersCall shuffle_numbers_calls[] = {
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
    {shuffle_numbers_calls_thread, 0, {}, {shuffle_numbers_thread, 0}},
};
// End of reference cases qjjsxwqhsp.

// Reference cases, generated: set mkzpgzzphr, 6 cases. Do not edit by hand.
enum StartTrackBuffer : int8_t {
    start_track_player,
    start_track_game,
    start_track_settings,
    start_track_music,
    start_track_sound
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartTrackRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StartTrackCase {
    const char* name{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    StartTrackRef game_player{};
    StartTrackRef settings_music{};
    StartTrackRef settings_sound{};
    int32_t music_level{};
    uint8_t music_on{};
    int32_t sound_level{};
    StartTrackRef host_level{};
    StartTrackRef host_status{};
    StartTrackRef host_callback{};
    StartTrackRef match{};
    StartTrackRef options{};
    /// Index into start_track_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into start_track_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StartTrackCase start_track_cases[] = {
    {"0",
     53u,
     0,
     0,
     3,
     0,
     0,
     3,
     63u,
     79,
     0,
     0,
     {start_track_player, 0},
     {start_track_music, 0},
     {start_track_sound, 0},
     4,
     0u,
     7,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {start_track_game, 0},
     {start_track_settings, 0},
     0,
     0,
     0,
     0},
    {"1",
     53u,
     0,
     0,
     3,
     0,
     0,
     3,
     63u,
     79,
     0,
     0,
     {start_track_player, 0},
     {start_track_music, 0},
     {start_track_sound, 0},
     73,
     1u,
     2,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {start_track_game, 0},
     {start_track_settings, 0},
     0,
     0,
     0,
     1},
    {"2",
     53u,
     0,
     0,
     3,
     0,
     0,
     3,
     63u,
     79,
     0,
     0,
     {start_track_player, 0},
     {start_track_music, 0},
     {start_track_sound, 0},
     92,
     1u,
     37,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {start_track_game, 0},
     {start_track_settings, 0},
     0,
     3,
     1,
     5},
    {"3",
     53u,
     0,
     0,
     3,
     0,
     0,
     3,
     63u,
     79,
     0,
     0,
     {start_track_player, 0},
     {start_track_music, 0},
     {start_track_sound, 0},
     127,
     128u,
     4194305,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {start_track_game, 0},
     {start_track_settings, 0},
     3,
     3,
     6,
     5},
    {"4",
     53u,
     0,
     0,
     3,
     0,
     0,
     3,
     63u,
     79,
     0,
     0,
     {start_track_player, 0},
     {start_track_music, 0},
     {start_track_sound, 0},
     0,
     2u,
     0,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {start_track_game, 0},
     {start_track_settings, 0},
     6,
     3,
     11,
     5},
    {"5",
     53u,
     0,
     0,
     3,
     0,
     0,
     3,
     63u,
     79,
     0,
     0,
     {start_track_player, 0},
     {start_track_music, 0},
     {start_track_sound, 0},
     13,
     1u,
     -1,
     {-1, 131328},
     {-1, 131344},
     {-1, 131360},
     {start_track_game, 0},
     {start_track_settings, 0},
     9,
     3,
     16,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StartTrackChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StartTrackChange start_track_changes[] = {
    {start_track_player, 9068, 0x5c},
    {start_track_player, 9072, 0x01},
    {start_track_player, 9076, 0x01},
    {start_track_player, 9068, 0x7f},
    {start_track_player, 9072, 0x01},
    {start_track_player, 9076, 0x01},
    {start_track_player, 9068, 0x00},
    {start_track_player, 9072, 0x01},
    {start_track_player, 9076, 0x01},
    {start_track_player, 9068, 0x0d},
    {start_track_player, 9072, 0x01},
    {start_track_player, 9076, 0x01},
};

enum StartTrackCalled : uint8_t {
    start_track_calls_level,
    start_track_calls_status,
    start_track_calls_callback,
    start_track_calls_wave
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StartTrackCall {
    StartTrackCalled called{};
    uint8_t argument_count{};
    StartTrackRef arguments[2]{};
    StartTrackRef result{};
};

inline constexpr StartTrackCall start_track_calls[] = {
    {start_track_calls_status, 1, {{-1, 63}}, {-1, 4}},
    {start_track_calls_status, 1, {{-1, 63}}, {-1, 2}},
    {start_track_calls_level, 2, {{-1, 63}, {-1, 92}}, {-1, 0}},
    {start_track_calls_wave, 2, {{start_track_player, 0}, {-1, 37888}}, {-1, 1}},
    {start_track_calls_level, 2, {{-1, 63}, {-1, 92}}, {-1, 0}},
    {start_track_calls_callback, 2, {{-1, 63}, {-3, 0}}, {-1, 0}},
    {start_track_calls_status, 1, {{-1, 63}}, {-1, 2}},
    {start_track_calls_level, 2, {{-1, 63}, {-1, 127}}, {-1, 0}},
    {start_track_calls_wave, 2, {{start_track_player, 0}, {-1, 1024}}, {-1, 1}},
    {start_track_calls_level, 2, {{-1, 63}, {-1, 127}}, {-1, 0}},
    {start_track_calls_callback, 2, {{-1, 63}, {-3, 0}}, {-1, 0}},
    {start_track_calls_status, 1, {{-1, 63}}, {-1, 2}},
    {start_track_calls_level, 2, {{-1, 63}, {-1, 0}}, {-1, 0}},
    {start_track_calls_wave, 2, {{start_track_player, 0}, {-1, 0}}, {-1, 1}},
    {start_track_calls_level, 2, {{-1, 63}, {-1, 0}}, {-1, 0}},
    {start_track_calls_callback, 2, {{-1, 63}, {-3, 0}}, {-1, 0}},
    {start_track_calls_status, 1, {{-1, 63}}, {-1, 2}},
    {start_track_calls_level, 2, {{-1, 63}, {-1, 13}}, {-1, 0}},
    {start_track_calls_wave, 2, {{start_track_player, 0}, {-1, 4294966272}}, {-1, 1}},
    {start_track_calls_level, 2, {{-1, 63}, {-1, 13}}, {-1, 0}},
    {start_track_calls_callback, 2, {{-1, 63}, {-3, 0}}, {-1, 0}},
};
// End of reference cases mkzpgzzphr.

// Reference cases, generated: set wvnmkqrjmj, 2 cases. Do not edit by hand.
enum StopStreamBuffer : int8_t { stop_stream_player };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StopStreamRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StopStreamCase {
    const char* name{};
    StopStreamRef self{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    StopStreamRef host_close{};
    int32_t result{};
    /// Index into stop_stream_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stop_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StopStreamCase stop_stream_cases[] = {
    {"open",
     {stop_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     63u,
     79,
     1,
     1,
     {-1, 131328},
     1,
     0,
     2,
     0,
     1},
    {"closed",
     {stop_stream_player, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     0u,
     79,
     1,
     1,
     {-1, 131328},
     1,
     2,
     0,
     1,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StopStreamChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StopStreamChange stop_stream_changes[] = {
    {stop_stream_player, 9064, 0x00},
    {stop_stream_player, 9076, 0x00},
};

enum StopStreamCalled : uint8_t { stop_stream_calls_close };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StopStreamCall {
    StopStreamCalled called{};
    uint8_t argument_count{};
    StopStreamRef arguments[1]{};
    StopStreamRef result{};
};

inline constexpr StopStreamCall stop_stream_calls[] = {
    {stop_stream_calls_close, 1, {{-1, 63}}, {-1, 0}},
};
// End of reference cases wvnmkqrjmj.

// Reference cases, generated: set xtsgxqgmkz, 6 cases. Do not edit by hand.
enum StreamStatusBuffer : int8_t { stream_status_player };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StreamStatusRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StreamStatusCase {
    const char* name{};
    StreamStatusRef self{};
    uint32_t player_driver{};
    int32_t player_failed{};
    int32_t player_loaded{};
    int32_t player_count{};
    int32_t player_numbered{};
    int32_t player_current{};
    int32_t player_mode{};
    uint32_t player_stream{};
    int32_t player_volume{};
    int32_t player_enabled{};
    int32_t player_playback{};
    StreamStatusRef host_status{};
    int32_t result{};
    /// Index into stream_status_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StreamStatusCase stream_status_cases[] = {
    {"closed",
     {stream_status_player, 0},
     53u,
     0,
     0,
     3,
     0,
     0,
     1,
     0u,
     79,
     1,
     1,
     {-1, 131328},
     0,
     0,
     0},
    {"0", {stream_status_player, 0}, 53u, 0, 0, 3, 0, 0, 1, 63u, 79, 1, 1, {-1, 131328}, 0, 0, 1},
    {"3", {stream_status_player, 0}, 53u, 0, 0, 3, 0, 0, 1, 63u, 79, 1, 1, {-1, 131328}, 0, 1, 1},
    {"4", {stream_status_player, 0}, 53u, 0, 0, 3, 0, 0, 1, 63u, 79, 1, 1, {-1, 131328}, 1, 2, 1},
    {"5", {stream_status_player, 0}, 53u, 0, 0, 3, 0, 0, 1, 63u, 79, 1, 1, {-1, 131328}, 0, 3, 1},
    {"260", {stream_status_player, 0}, 53u, 0, 0, 3, 0, 0, 1, 63u, 79, 1, 1, {-1, 131328}, 0, 4, 1},
};

enum StreamStatusCalled : uint8_t { stream_status_calls_status };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StreamStatusCall {
    StreamStatusCalled called{};
    uint8_t argument_count{};
    StreamStatusRef arguments[1]{};
    StreamStatusRef result{};
};

inline constexpr StreamStatusCall stream_status_calls[] = {
    {stream_status_calls_status, 1, {{-1, 63}}, {-1, 0}},
    {stream_status_calls_status, 1, {{-1, 63}}, {-1, 3}},
    {stream_status_calls_status, 1, {{-1, 63}}, {-1, 4}},
    {stream_status_calls_status, 1, {{-1, 63}}, {-1, 5}},
    {stream_status_calls_status, 1, {{-1, 63}}, {-1, 260}},
};
// End of reference cases xtsgxqgmkz.

/// Checks each call as it happens and supplies the recorded result.
template <class Call>
struct Calls {
    std::span<const Call> pending;

    const Call& next(auto operation) {
        OA_CHECK(!pending.empty());
        if (pending.empty()) {
            static constexpr Call unexpected{};
            return unexpected;
        }
        const auto& call = pending.front();
        pending = pending.subspan(1);
        OA_CHECK(call.called == operation);
        return call;
    }
};

using PlayerBytes = std::array<uint8_t, sizeof(MusicPlayer)>;

/// Gives each untouched byte a distinct value from the cleared fields.
MusicPlayer filled_player() {
    PlayerBytes bytes;
    bytes.fill(0xa5);
    return std::bit_cast<MusicPlayer>(bytes);
}

/// Identifies the host operations used in one group of recordings.
struct Operations {
    int close{-1};
    int open{-1};
    int start{-1};
    int level{-1};
    int status{-1};
    int callback{-1};
    int pause{-1};
    int number{-1};
    int variant{-1};
    int count_files{-1};
    int wave{-1};
};

/// Holds the words supplied to a device operation, including reference locations.
struct Request {
    int operation{};
    int buffer[3]{};
    uint32_t word[3]{};
    uint32_t result{};
};

/// Checks the host boundary in order while the player handles its own state.
struct Device {
    static constexpr uint32_t reference = 939528192u;
    MusicPlayer player{};
    PlaybackHooks hooks{};
    Operations ops{};
    std::vector<Request> requests;
    size_t cursor{};
    int tokens{};
    std::string opened;
    StreamCallback callback{};
    std::unique_ptr<oa::AssetStore> files;

    Request next(int operation) {
        OA_CHECK(cursor < requests.size());
        if (cursor >= requests.size())
            return {};
        auto call = requests[cursor++];
        OA_CHECK(call.operation == operation);
        return call;
    }

    /// Supplies a mounted set with the recorded number of matching files.
    void prepare_files(uint32_t count) {
        files = std::make_unique<oa::AssetStore>("music-test-empty");
        oa::MutatorLayerSpec spec;
        spec.label = "tracks";
        for (uint32_t i = 0; i <= count; ++i) {
            oa::MutatorLayerEntry entry;
            entry.path = "Music/" + std::to_string(i) + (i == count ? ".txt" : ".wav");
            entry.owner = "music";
            entry.kind = oa::MutatorSourceKind::contents;
            entry.contents = std::make_shared<const std::vector<uint8_t>>();
            spec.entries.push_back(std::move(entry));
        }
        OA_CHECK(files->mount_mutator_layer(std::move(spec)));
        files->observe_lookups({this, [](void* context, std::string_view pattern) {
                                    auto& device = *static_cast<Device*>(context);
                                    const auto call = device.next(device.ops.count_files);
                                    OA_CHECK(pattern == "Music\\*.WAV");
                                    OA_CHECK(call.word[1] == 0);
                                }});
        hooks.files = files.get();
    }

    Device(const auto& c, const auto& calls, Operations operations) : ops(operations) {
        if constexpr (requires { c.player_driver; }) {
            player.driver = c.player_driver;
            player.count = c.player_count;
            player.numbered = c.player_numbered;
            player.current = c.player_current;
            player.mode = c.player_mode;
            player.stream = c.player_stream;
            player.stream_volume = c.player_volume;
            player.music_enabled = c.player_enabled;
            player.music_state = c.player_playback;
        } else {
            player = filled_player();
            hooks.active = c.active;
        }
        player.music_started = c.player_loaded;
        player.startup_failed = c.player_failed;
        for (const auto& call : std::span(calls).subspan(c.first_call, c.call_count)) {
            Request request{};
            request.operation = call.called;
            request.result = static_cast<uint32_t>(call.result.offset);
            for (size_t i = 0; i < call.argument_count; ++i) {
                request.buffer[i] = call.arguments[i].buffer;
                request.word[i] = static_cast<uint32_t>(call.arguments[i].offset);
            }
            if (request.operation == ops.count_files)
                prepare_files(request.result);
            requests.push_back(request);
        }
        hooks.context = this;
        hooks.resolve = [](void* context, uint32_t ref) -> MusicPlayer& {
            OA_CHECK(ref == reference);
            return static_cast<Device*>(context)->player;
        };
        hooks.token_int = [](void* context, void* source, int32_t index, int32_t fallback) {
            auto& d = *static_cast<Device*>(context);
            const auto call = d.next(d.ops.number);
            OA_CHECK(source == &d.tokens);
            OA_CHECK(call.buffer[0] == open_track_console);
            OA_CHECK(index == static_cast<int32_t>(call.word[1]));
            OA_CHECK(fallback == static_cast<int32_t>(call.word[2]));
            return static_cast<int32_t>(call.result);
        };
        hooks.variant = [](void* context) -> const char* {
            auto& d = *static_cast<Device*>(context);
            OA_CHECK(d.next(d.ops.variant).result == 0);
            if (d.hooks.files && !d.player.music_started && d.hooks.active) {
                OA_CHECK(d.hooks.active == reference);
                OA_CHECK(d.player.mode == 2);
                OA_CHECK(d.player.current == 0);
                OA_CHECK(d.player.music_state == 0);
            }
            return nullptr;
        };
        hooks.build_path = [](void*,
                              const char* variant,
                              std::span<char> path,
                              const char* directory,
                              const char* stem,
                              const char* extension) {
            OA_CHECK(!variant);
            OA_CHECK(path.size() == 260);
            const auto file = std::string(directory) + "\\" + stem + "." + extension;
            OA_CHECK(file.size() < path.size());
            if (file.size() < path.size())
                std::memcpy(path.data(), file.c_str(), file.size() + 1);
        };
        hooks.close = [](void* context, uint32_t stream) {
            auto& d = *static_cast<Device*>(context);
            OA_CHECK(stream == d.next(d.ops.close).word[0]);
            OA_CHECK(stream == d.player.stream);
        };
        hooks.open = [](void* context, uint32_t driver, const char* name, int32_t bytes) {
            auto& d = *static_cast<Device*>(context);
            const auto call = d.next(d.ops.open);
            OA_CHECK(driver == call.word[0]);
            OA_CHECK(bytes == static_cast<int32_t>(call.word[2]));
            if (call.buffer[1] == pump_stream_player) {
                OA_CHECK(name == d.player.names[d.player.current]);
                OA_CHECK(call.word[1] == 736u + static_cast<uint32_t>(d.player.current) * 260u);
            }
            d.opened = name;
            return call.result;
        };
        hooks.start = [](void* context, uint32_t stream) {
            auto& d = *static_cast<Device*>(context);
            OA_CHECK(stream == d.next(d.ops.start).word[0]);
            OA_CHECK(stream == d.player.stream);
        };
        hooks.level = [](void* context, uint32_t stream, int32_t level) {
            auto& d = *static_cast<Device*>(context);
            const auto call = d.next(d.ops.level);
            OA_CHECK(stream == call.word[0]);
            OA_CHECK(level == static_cast<int32_t>(call.word[1]));
        };
        hooks.status = [](void* context, uint32_t stream) {
            auto& d = *static_cast<Device*>(context);
            const auto call = d.next(d.ops.status);
            OA_CHECK(stream == call.word[0]);
            return static_cast<int32_t>(call.result);
        };
        hooks.on_end = [](void* context, uint32_t stream, StreamCallback finished) {
            auto& d = *static_cast<Device*>(context);
            const auto call = d.next(d.ops.callback);
            OA_CHECK(stream == call.word[0]);
            OA_CHECK(d.player.music_state == 1);
            OA_CHECK(finished != nullptr);
            d.callback = finished;
        };
        hooks.pause = [](void* context, uint32_t stream, int32_t paused) {
            auto& d = *static_cast<Device*>(context);
            const auto call = d.next(d.ops.pause);
            OA_CHECK(stream == call.word[0]);
            OA_CHECK(paused == static_cast<int32_t>(call.word[1]));
        };
    }
};

/// Checks the whole player, including fields that should survive the operation.
void check_player(
    const auto& cases,
    const auto& calls,
    const auto& changes,
    Operations ops,
    auto run,
    std::span<const std::string_view> paths = {}
) {
    size_t index = 0;
    for (const auto& c : cases) {
        Device device(c, calls, ops);
        if constexpr (
            std::is_same_v<std::remove_cvref_t<decltype(c)>, PumpStreamCase> ||
            std::is_same_v<std::remove_cvref_t<decltype(c)>, CompletionCase>
        ) {
            auto& p = device.player;
            p.numbers[0] = 7;
            p.numbers[1] = 255;
            p.numbers[2] = 9;
            std::memcpy(p.names[0], "abc", 4);
            std::memcpy(p.names[1], "def", 4);
            std::memcpy(p.names[2], "ghi", 4);
        }
        auto expected = std::bit_cast<PlayerBytes>(device.player);
        if constexpr (requires { c.first_change; }) {
            for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
                OA_CHECK(change.buffer == pump_stream_player);
                expected.at(change.offset) = change.value;
            }
        }
        run(device, c);
        OA_CHECK(std::bit_cast<PlayerBytes>(device.player) == expected);
        OA_CHECK(device.cursor == device.requests.size());
        if (!paths.empty()) {
            OA_CHECK(paths.size() == std::size(cases));
            OA_CHECK(device.opened == paths[index]);
        }
        ++index;
    }
}

/// Checks wave level scaling, including wrap before the shared mixer clamps.
void start(Device& device, const StartTrackCase& c) {
    auto game = std::make_unique<KingdomsGame>();
    game->mission_object = Device::reference;
    auto mixer = std::make_unique<oa::audio::Mixer>();
    mixer->wave_out_count = 1;
    mixer->sink.context = &device;
    mixer->sink.set_wave_out_volume = [](void* context, int32_t index, uint32_t packed) {
        auto& d = *static_cast<Device*>(context);
        const auto call = d.next(d.ops.wave);
        OA_CHECK(index == 0);
        OA_CHECK(call.buffer[0] == start_track_player);
        OA_CHECK(d.player.music_enabled == 1);
        const auto level = static_cast<int32_t>(call.word[1]);
        const auto channel = static_cast<uint32_t>(std::clamp(level, 0, 65535));
        OA_CHECK((packed & 65535u) == channel);
        OA_CHECK((packed >> 16) == channel);
        return call.result == 0;
    };
    music_start_track(*game, c.music_on, c.music_level, c.sound_level, *mixer, device.hooks);
}

/// Exercises both selectors, completion on the current device and the menu commands.
void check_playback() {
    StreamCallback finished{};
    check_player(
        close_stream_cases,
        close_stream_calls,
        close_stream_changes,
        {.close = close_stream_calls_close},
        [](Device& d, const auto&) { music_close_stream(d.player, d.hooks); }
    );
    check_player(
        set_enabled_cases,
        set_enabled_calls,
        set_enabled_changes,
        {.close = set_enabled_calls_close},
        [](Device& d, const auto& c) { music_set_enabled(d.player, c.value, d.hooks); }
    );
    check_player(
        set_mode_cases,
        set_mode_calls,
        set_mode_changes,
        {.close = set_mode_calls_close},
        [](Device& d, const auto& c) {
            OA_CHECK(music_set_mode(d.player, c.value, d.hooks) == c.result);
        }
    );
    check_player(
        set_paused_cases,
        set_paused_calls,
        nullptr,
        {.pause = set_paused_calls_pause},
        [](Device& d, const auto& c) {
            OA_CHECK(music_set_paused(d.player, c.value, d.hooks) == c.result);
        }
    );
    check_player(
        set_volume_cases,
        set_volume_calls,
        set_volume_changes,
        {.level = set_volume_calls_level},
        [](Device& d, const auto& c) { music_set_volume(d.player, c.value, d.hooks); }
    );
    check_player(
        stream_status_cases,
        stream_status_calls,
        nullptr,
        {.status = stream_status_calls_status},
        [](Device& d, const auto& c) {
            OA_CHECK(music_stream_status(d.player, d.hooks) == c.result);
        }
    );
    check_player(
        stop_stream_cases,
        stop_stream_calls,
        stop_stream_changes,
        {.close = stop_stream_calls_close},
        [](Device& d, const auto& c) { OA_CHECK(music_stop_stream(d.player, d.hooks) == c.result); }
    );
    check_player(
        query_player_cases,
        query_player_calls,
        query_player_changes,
        {.variant = query_player_calls_variant, .count_files = query_player_calls_count_files},
        [](Device& d, const auto& c) {
            OA_CHECK(music_query_player(d.player, d.hooks) == c.result);
        }
    );
    constexpr std::string_view open_stream_paths[] = {
        "", "theme.wav", "theme.wav", "theme.wav", "theme.wav"
    };
    check_player(
        open_stream_cases,
        open_stream_calls,
        open_stream_changes,
        {.close = open_stream_calls_close,
         .open = open_stream_calls_open,
         .start = open_stream_calls_start,
         .level = open_stream_calls_level},
        [](Device& d, const auto& c) {
            OA_CHECK(music_open_stream(d.player, "theme.wav", d.hooks) == c.result);
        },
        open_stream_paths
    );
    constexpr std::string_view select_track_paths[] = {
        "Music\\Track1.WAV", "Music\\Track-312.WAV", "Music\\Track0.WAV"
    };
    check_player(
        select_track_cases,
        select_track_calls,
        select_track_changes,
        {.close = select_track_calls_close,
         .open = select_track_calls_open,
         .start = select_track_calls_start,
         .level = select_track_calls_level,
         .variant = select_track_calls_variant},
        [](Device& d, const auto& c) {
            OA_CHECK(music_select_track(d.player, c.value, d.hooks) == c.result);
        },
        select_track_paths
    );
    check_player(
        load_track_cases,
        load_track_calls,
        load_track_changes,
        {.variant = load_track_calls_variant, .count_files = load_track_calls_count_files},
        [](Device& d, const auto& c) {
            OA_CHECK(music_load_track(d.player, Device::reference, d.hooks) == c.result);
            OA_CHECK(d.hooks.active == (c.active_written ? c.active_after : c.active));
        }
    );
    constexpr std::string_view open_track_paths[] = {
        "Music\\Track0.WAV", "Music\\Track271.WAV", "Music\\Track-2.WAV"
    };
    check_player(
        open_track_cases,
        open_track_calls,
        open_track_changes,
        {.close = open_track_calls_close,
         .open = open_track_calls_open,
         .start = open_track_calls_start,
         .level = open_track_calls_level,
         .number = open_track_calls_number,
         .variant = open_track_calls_variant},
        [](Device& d, const auto&) {
            auto game = std::make_unique<KingdomsGame>();
            game->mission_object = Device::reference;
            music_open_track(*game, &d.tokens, d.hooks);
        },
        open_track_paths
    );
    check_player(
        pause_stream_cases,
        pause_stream_calls,
        nullptr,
        {.pause = pause_stream_calls_pause},
        [](Device& d, const auto& c) {
            auto game = std::make_unique<KingdomsGame>();
            game->mission_object =
                c.game_player.buffer == pause_stream_player ? Device::reference : 0;
            music_pause_stream(*game, c.resume, d.hooks);
        }
    );
    check_player(
        start_track_cases,
        start_track_calls,
        start_track_changes,
        {.level = start_track_calls_level,
         .status = start_track_calls_status,
         .callback = start_track_calls_callback,
         .wave = start_track_calls_wave},
        start
    );
    constexpr std::string_view pump_stream_paths[] = {
        "",
        "",
        "",
        "",
        "",
        "",
        "",
        "",
        "",
        "Music\\Track1.WAV",
        "Music\\Track1.WAV",
        "Music\\Track2.WAV",
        "Music\\Track3.WAV",
        "Music\\Track4.WAV",
        "Music\\Track-2147483648.WAV",
        "Music\\Track1.WAV",
        "Music\\Track255.WAV",
        "Music\\Track7.WAV",
        "Music\\Track7.WAV",
        "def",
        "ghi",
        "abc",
        "abc",
        "",
        "def",
        "",
        "def",
        "abc"
    };
    check_player(
        pump_stream_cases,
        pump_stream_calls,
        pump_stream_changes,
        {.close = pump_stream_calls_close,
         .open = pump_stream_calls_open,
         .start = pump_stream_calls_start,
         .level = pump_stream_calls_level,
         .status = pump_stream_calls_status,
         .callback = pump_stream_calls_callback,
         .variant = pump_stream_calls_variant},
        [&](Device& d, const auto&) {
            music_pump_stream(d.player, d.hooks);
            if (d.callback)
                finished = d.callback;
        },
        pump_stream_paths
    );
    constexpr std::string_view completion_paths[] = {"def", ""};
    check_player(
        completion_cases,
        completion_calls,
        completion_changes,
        {.close = completion_calls_close,
         .open = completion_calls_open,
         .start = completion_calls_start,
         .level = completion_calls_level,
         .status = completion_calls_status,
         .callback = completion_calls_callback,
         .variant = completion_calls_variant},
        [&](Device& d, const auto& c) {
            OA_CHECK(finished != nullptr);
            d.hooks.active = Device::reference;
            if (finished)
                finished(d.hooks, static_cast<uint32_t>(c.value));
        },
        completion_paths
    );
}

/// Supplies a real definition to the archive reader for each menu case.
std::string menu_text(std::string_view name) {
    if (name == "missing file")
        return {};
    if (name == "missing section")
        return "[Other]{musictracks=8;}";
    if (name == "empty")
        return "[InterfaceMusic]{}";
    if (name == "same byte")
        return "[InterfaceMusic]{musictracks=165;}";
    if (name == "numbers")
        return "[InterfaceMusic]{musictracks=15, 2  +257\t-1\n0 09x,4;}";
    OA_CHECK(name == "last slot");
    return "[InterfaceMusic]{musictracks=1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,"
           "17,18,19,20,21,22,23,24,25,26,27,28,29,30,31;}";
}

/// Checks the path, missing definitions, number conversion and untouched tail.
void check_menu() {
    struct Archive : Calls<InterfaceTracksCall> {
        std::string text;
        bool closed{};
    };

    for (const auto& c : interface_tracks_cases) {
        // Only variant, path and archive open cross this boundary. The reader's
        // internal token calls are recorded separately from the playlist bytes.
        constexpr size_t archive_calls = 3;
        Archive archive{
            {std::span(interface_tracks_calls).subspan(c.first_call, archive_calls)},
            menu_text(c.name)
        };
        InterfaceHooks hooks{};
        hooks.context = &archive;
        hooks.variant = [](void* context) -> const char* {
            const auto& call = static_cast<Archive*>(context)->next(interface_tracks_calls_variant);
            return call.result.buffer == interface_tracks_variant_name ? "mod" : nullptr;
        };
        hooks.build_path = [](void* context,
                              const char* variant,
                              std::span<char> path,
                              const char* directory,
                              const char* stem,
                              const char* extension) {
            const auto& call = static_cast<Archive*>(context)->next(interface_tracks_calls_path);
            OA_CHECK(
                (variant != nullptr) == (call.arguments[0].buffer == interface_tracks_variant_name)
            );
            if (variant)
                OA_CHECK(std::string_view(variant) == "mod");
            OA_CHECK(path.size() == 256);
            OA_CHECK(std::string_view(directory) == "gamedata");
            OA_CHECK(std::string_view(stem) == "interface");
            OA_CHECK(std::string_view(extension) == "TDF");
            const std::string file =
                variant ? "gamedata/mod/interface.TDF" : "gamedata/interface.TDF";
            std::memcpy(path.data(), file.c_str(), file.size() + 1);
        };
        hooks.file.context = &archive;
        hooks.file.open_loose = [](void*, const char*) -> void* {
            OA_CHECK(false);
            return nullptr;
        };
        hooks.file.open_archived = [](void* context, const char* path) -> void* {
            auto& state = *static_cast<Archive*>(context);
            const auto& call = state.next(interface_tracks_calls_open_file);
            OA_CHECK(call.arguments[2].offset == 0);
            OA_CHECK(
                std::string_view(path) == (state.text.starts_with("[Other]")
                                               ? "gamedata/mod/interface.TDF"
                                               : "gamedata/interface.TDF")
            );
            return call.result.offset ? context : nullptr;
        };
        hooks.file.file_size = [](void* context, void*) {
            return static_cast<int32_t>(static_cast<Archive*>(context)->text.size());
        };
        hooks.file.seek = [](void*, void*, int32_t position) { OA_CHECK(position == 0); };
        hooks.file.read = [](void* context, void*, void* bytes, int32_t size) {
            const auto& text = static_cast<Archive*>(context)->text;
            OA_CHECK(static_cast<size_t>(size) == text.size());
            std::memcpy(bytes, text.data(), text.size());
            return size;
        };
        hooks.file.file_flag = [](void*, void*) { return 0; };
        hooks.file.close = [](void* context, void*) {
            static_cast<Archive*>(context)->closed = true;
        };
        std::array<uint8_t, 32> tracks;
        tracks.fill(0xa5);
        auto expected = tracks;
        constexpr size_t menu_begin = 85864;
        for (const auto& change :
             std::span(interface_tracks_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == interface_tracks_game);
            expected.at(change.offset - menu_begin) = change.value;
        }
        music_load_interface_tracks(tracks, hooks);
        OA_CHECK(tracks == expected);
        OA_CHECK(archive.closed == !archive.text.empty());
        OA_CHECK(archive.pending.empty());
    }
}

/// Rebuilds the input slots including a gap and the last occupied slot.
void fill_names(KingdomsGame& game, std::string_view name) {
    auto& list = game.music_track;
    if (name == "empty")
        return;
    if (name == "one") {
        std::memcpy(list[0], "solo", 5);
        std::memcpy(list[2], "unused", 7);
    } else if (name == "retry") {
        std::memcpy(list[0], "one", 4);
        std::memcpy(list[1], "two", 4);
        std::memcpy(list[2], "three", 6);
        std::memcpy(list[3], "four", 5);
    } else if (name == "full" || name == "seventh") {
        const int count = name == "full" ? 32 : 7;
        for (int i = 0; i < count; ++i)
            list[i][0] = static_cast<char>('A' + i);
    } else if (name == "single character") {
        list[0][0] = 'a';
        list[2][0] = 'p';
    } else {
        OA_CHECK(name == "midpoint" || name == "maximum");
        list[0][0] = 'X';
        list[1][0] = 'Y';
    }
}

/// Checks every playlist byte and the final seed, including discarded draws.
void check_shuffle(
    const auto& cases,
    const auto& changes,
    const auto& calls,
    int player_buffer,
    int thread_buffer,
    int draw,
    auto run
) {
    for (const auto& c : cases) {
        auto player = filled_player();
        auto expected = std::bit_cast<PlayerBytes>(player);
        auto seed = c.thread_seed;
        auto expected_seed = std::bit_cast<std::array<uint8_t, 4>>(seed);
        for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
            if (change.buffer == player_buffer) {
                expected.at(change.offset) = change.value;
            } else {
                OA_CHECK(change.buffer == thread_buffer);
                constexpr size_t seed_begin = 20;
                expected_seed.at(change.offset - seed_begin) = change.value;
            }
        }
        run(player, c, seed);
        OA_CHECK(std::bit_cast<PlayerBytes>(player) == expected);
        OA_CHECK(seed == std::bit_cast<uint32_t>(expected_seed));
        auto advanced = c.thread_seed;
        for (const auto& call : std::span(calls).subspan(c.first_call, c.call_count)) {
            OA_CHECK(call.called == draw);
            OA_CHECK(call.result.buffer == thread_buffer);
            (void)oa::base::rand15::rand15_step(&advanced);
        }
        OA_CHECK(seed == advanced);
    }
}

/// Checks both playlist formats, including the different empty and full cases.
void check_lists() {
    check_shuffle(
        shuffle_cases,
        shuffle_changes,
        shuffle_calls,
        shuffle_player,
        shuffle_thread,
        shuffle_calls_thread,
        [](MusicPlayer& player, const auto& c, uint32_t& seed) {
            auto game = std::make_unique<KingdomsGame>();
            fill_names(*game, c.name);
            music_shuffle_track_list(player, *game, seed);
        }
    );
    check_shuffle(
        shuffle_numbers_cases,
        shuffle_numbers_changes,
        shuffle_numbers_calls,
        shuffle_numbers_player,
        shuffle_numbers_thread,
        shuffle_numbers_calls_thread,
        [](MusicPlayer& player, const auto& c, uint32_t& seed) {
            music_shuffle_numbers(
                player, c.list.buffer == shuffle_numbers_source ? c.source_values : nullptr, seed
            );
        }
    );
}

#ifndef _WIN32
/// Checks diagnostics for missing operations and damaged playlists.
void check_failure(const char* message, auto run) {
    int ends[2];
    if (pipe(ends) != 0) {
        OA_CHECK(false);
        return;
    }
    const pid_t pid = fork();
    if (pid == 0) {
        close(ends[0]);
        if (dup2(ends[1], STDERR_FILENO) < 0)
            _exit(1);
        std::signal(SIGABRT, [](int) { _exit(SIGABRT); });
        run();
        _exit(0);
    }
    close(ends[1]);
    OA_CHECK(pid > 0);
    if (pid > 0) {
        int status{};
        OA_CHECK(waitpid(pid, &status, 0) == pid);
        OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == SIGABRT);
        char diagnostic[256]{};
        OA_CHECK(read(ends[0], diagnostic, sizeof diagnostic - 1) > 0);
        OA_CHECK(std::strstr(diagnostic, message) != nullptr);
    }
    close(ends[0]);
}
#endif

} // namespace

int main() {
    check_playback();
    check_lists();
    check_menu();
#ifndef _WIN32
    auto game = std::make_unique<KingdomsGame>();
    game->mission_object = 1;
    check_failure("resolve music player", [&] { music_pause_stream(*game, 0, {}); });
    check_failure("pause_stream", [] {
        MusicPlayer player{};
        player.music_enabled = 1;
        player.stream = 8;
        player.music_state = 1;
        music_set_paused(player, 1, {});
    });
    check_failure("music playlist index", [] {
        MusicPlayer player{};
        player.mode = 2;
        player.current = 31;
        player.count = 33;
        player.music_state = 1;
        music_pump_stream(player, {});
    });
    check_failure("unterminated music track name", [] {
        MusicPlayer player{};
        player.mode = 2;
        player.count = 1;
        player.music_state = 1;
        std::memset(player.names[0], 'y', 260);
        music_pump_stream(player, {});
    });
    check_failure("unterminated music track name", [&] {
        std::memset(game->music_track[0], 'z', 260);
        MusicPlayer player{};
        uint32_t seed = 1;
        music_shuffle_track_list(player, *game, seed);
    });
#endif
    return oa::test::check_exit_status();
}
