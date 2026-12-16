// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_display.hpp"
#include "match_radar.hpp"
#include "terrain.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/present/effects/render_effects_04.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <memory>
#include <sstream>

namespace {
// clang-format off
// Reference cases, generated: set tgkhpkxpty, 10 cases. Do not edit by hand.
enum PlayfieldContainsBuffer : int8_t { playfield_contains_rect };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlayfieldContainsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PlayfieldContainsCase {
    const char* name{};
    PlayfieldContainsRef box{};
    int32_t x{};
    int32_t y{};
    int32_t rect_left{};
    int32_t rect_top{};
    int32_t rect_right{};
    int32_t rect_bottom{};
    int32_t result{};
};
inline constexpr PlayfieldContainsCase playfield_contains_cases[] = {
    {"border-0", {playfield_contains_rect, 0}, -9, 4, -8, 4, 51, 91, 0},
    {"border-1", {playfield_contains_rect, 0}, -8, 4, -8, 4, 51, 91, 1},
    {"border-2", {playfield_contains_rect, 0}, -7, 4, -8, 4, 51, 91, 1},
    {"border-3", {playfield_contains_rect, 0}, -7, 3, -8, 4, 51, 91, 0},
    {"border-4", {playfield_contains_rect, 0}, 51, 91, -8, 4, 51, 91, 1},
    {"border-5", {playfield_contains_rect, 0}, 52, 91, -8, 4, 51, 91, 0},
    {"border-6", {playfield_contains_rect, 0}, 51, 92, -8, 4, 51, 91, 0},
    {"border-7", {playfield_contains_rect, 0}, 12, 50, -8, 4, 51, 91, 1},
    {"border-8", {playfield_contains_rect, 0}, 51, 5, -8, 4, 51, 91, 1},
    {"border-9", {playfield_contains_rect, 0}, -8, 91, -8, 4, 51, 91, 1},
};
// End of reference cases tgkhpkxpty.

// clang-format on

// clang-format off
// Reference cases, generated: set qqrjvhyvvq, 7 cases. Do not edit by hand.
enum DisplayTakeBuffer : int8_t { display_take_holder };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DisplayTakeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DisplayTakeCase {
    DisplayTakeRef self{};
    int32_t holder_flag{};
    int32_t holder_uses{};
    uint32_t holder_device{};
    uint32_t critical{};
    uint32_t result{};
    bool critical_written{};
    uint32_t critical_after{};
    /// Index into display_take_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into display_take_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DisplayTakeCase display_take_cases[] = {
    {{display_take_holder, 0}, 0, 0, 1u, 5960704u, 1u, false, 0, 0, 2, 0, 1},
    {{display_take_holder, 0}, 1, 1, 27u, 5960704u, 27u, false, 0, 2, 1, 1, 1},
    {{display_take_holder, 0}, 41, 0, 0u, 5960704u, 0u, false, 0, 3, 2, 2, 1},
    {{display_take_holder, 0}, 1, 11, 42u, 5960704u, 42u, false, 0, 5, 1, 3, 1},
    {{display_take_holder, 0}, -2, -1, 2u, 5960704u, 2u, false, 0, 6, 4, 4, 1},
    {{display_take_holder, 0}, 1, 2147483647, 4294967295u, 5960704u, 4294967295u, false, 0, 10, 4, 5, 1},
    {{display_take_holder, 0}, 1, (-2147483647 - 1), 17u, 5960704u, 17u, false, 0, 14, 1, 6, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DisplayTakeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DisplayTakeChange display_take_changes[] = {
    {display_take_holder, 0, 0x01},
    {display_take_holder, 4, 0x01},
    {display_take_holder, 4, 0x02},
    {display_take_holder, 0, 0x01},
    {display_take_holder, 4, 0x01},
    {display_take_holder, 4, 0x0c},
    {display_take_holder, 4, 0x00},
    {display_take_holder, 5, 0x00},
    {display_take_holder, 6, 0x00},
    {display_take_holder, 7, 0x00},
    {display_take_holder, 4, 0x00},
    {display_take_holder, 5, 0x00},
    {display_take_holder, 6, 0x00},
    {display_take_holder, 7, 0x80},
    {display_take_holder, 4, 0x01},
};
enum DisplayTakeCalled : uint8_t { display_take_calls_mutex };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DisplayTakeCall {
    DisplayTakeCalled called{};
    uint8_t argument_count{};
    DisplayTakeRef arguments[1]{};
    DisplayTakeRef result{};
};
inline constexpr DisplayTakeCall display_take_calls[] = {
    {display_take_calls_mutex, 1, {{-3, 0}}, {-1, 0}},
    {display_take_calls_mutex, 1, {{-3, 0}}, {-1, 0}},
    {display_take_calls_mutex, 1, {{-3, 0}}, {-1, 0}},
    {display_take_calls_mutex, 1, {{-3, 0}}, {-1, 0}},
    {display_take_calls_mutex, 1, {{-3, 0}}, {-1, 0}},
    {display_take_calls_mutex, 1, {{-3, 0}}, {-1, 0}},
    {display_take_calls_mutex, 1, {{-3, 0}}, {-1, 0}},
};
// End of reference cases qqrjvhyvvq.
// Reference cases, generated: set mhrsqrtpty, 7 cases. Do not edit by hand.
enum DisplayDropBuffer : int8_t { display_drop_holder };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DisplayDropRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DisplayDropCase {
    DisplayDropRef self{};
    int32_t holder_flag{};
    int32_t holder_uses{};
    uint32_t holder_device{};
    uint32_t critical{};
    bool critical_written{};
    uint32_t critical_after{};
    /// Index into display_drop_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into display_drop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DisplayDropCase display_drop_cases[] = {
    {{display_drop_holder, 0}, 0, 0, 1u, 5960704u, false, 0, 0, 4, 0, 1},
    {{display_drop_holder, 0}, 1, 1, 27u, 5960704u, false, 0, 4, 2, 1, 1},
    {{display_drop_holder, 0}, 41, 0, 0u, 5960704u, false, 0, 6, 4, 2, 1},
    {{display_drop_holder, 0}, 1, 11, 42u, 5960704u, false, 0, 10, 1, 3, 1},
    {{display_drop_holder, 0}, -2, -1, 2u, 5960704u, false, 0, 11, 1, 4, 1},
    {{display_drop_holder, 0}, 1, 2147483647, 4294967295u, 5960704u, false, 0, 12, 1, 5, 1},
    {{display_drop_holder, 0}, 1, (-2147483647 - 1), 17u, 5960704u, false, 0, 13, 4, 6, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DisplayDropChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DisplayDropChange display_drop_changes[] = {
    {display_drop_holder, 4, 0xff},
    {display_drop_holder, 5, 0xff},
    {display_drop_holder, 6, 0xff},
    {display_drop_holder, 7, 0xff},
    {display_drop_holder, 0, 0x00},
    {display_drop_holder, 4, 0x00},
    {display_drop_holder, 4, 0xff},
    {display_drop_holder, 5, 0xff},
    {display_drop_holder, 6, 0xff},
    {display_drop_holder, 7, 0xff},
    {display_drop_holder, 4, 0x0a},
    {display_drop_holder, 4, 0xfe},
    {display_drop_holder, 4, 0xfe},
    {display_drop_holder, 4, 0xff},
    {display_drop_holder, 5, 0xff},
    {display_drop_holder, 6, 0xff},
    {display_drop_holder, 7, 0x7f},
};
enum DisplayDropCalled : uint8_t { display_drop_calls_mutex };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DisplayDropCall {
    DisplayDropCalled called{};
    uint8_t argument_count{};
    DisplayDropRef arguments[1]{};
    DisplayDropRef result{};
};
inline constexpr DisplayDropCall display_drop_calls[] = {
    {display_drop_calls_mutex, 1, {{-3, 0}}, {-1, 0}},
    {display_drop_calls_mutex, 1, {{-3, 0}}, {-1, 0}},
    {display_drop_calls_mutex, 1, {{-3, 0}}, {-1, 0}},
    {display_drop_calls_mutex, 1, {{-3, 0}}, {-1, 0}},
    {display_drop_calls_mutex, 1, {{-3, 0}}, {-1, 0}},
    {display_drop_calls_mutex, 1, {{-3, 0}}, {-1, 0}},
    {display_drop_calls_mutex, 1, {{-3, 0}}, {-1, 0}},
};
// End of reference cases mhrsqrtpty.
// Reference cases, generated: set zztvgwwhnq, 4 cases. Do not edit by hand.
enum FrameDragBuffer : int8_t { frame_drag_drag };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FrameDragRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FrameDragCase {
    FrameDragRef drag_ref{};
    int32_t drag_x{};
    int32_t drag_y{};
    int32_t drag_end_x{};
    int32_t drag_end_y{};
    uint8_t drag_down{};
    /// Index into frame_drag_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FrameDragCase frame_drag_cases[] = {
    {{frame_drag_drag, 0}, 8, 10, 20, 12, 0u, 0, 0},
    {{frame_drag_drag, 0}, 8, 10, 20, 12, 1u, 0, 2},
    {{frame_drag_drag, 0}, 31, 25, 2, 10, 128u, 2, 2},
    {{frame_drag_drag, 0}, 1, 3, 6, 24, 7u, 4, 2},
};
enum FrameDragCalled : uint8_t { frame_drag_calls_solid, frame_drag_calls_line };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FrameDragCall {
    FrameDragCalled called{};
    uint8_t argument_count{};
    FrameDragRef arguments[5]{};
    FrameDragRef result{};
};
inline constexpr FrameDragCall frame_drag_calls[] = {
    {frame_drag_calls_solid, 2, {{-2, 0}, {-1, 4286578688}}, {-1, 0}},
    {frame_drag_calls_line, 5, {{-1, 8}, {-1, 10}, {-1, 20}, {-1, 12}, {-1, 4278222848}}, {-1, 0}},
    {frame_drag_calls_solid, 2, {{-2, 0}, {-1, 4286578688}}, {-1, 0}},
    {frame_drag_calls_line, 5, {{-1, 31}, {-1, 25}, {-1, 2}, {-1, 10}, {-1, 4278222848}}, {-1, 0}},
    {frame_drag_calls_solid, 2, {{-2, 0}, {-1, 4286578688}}, {-1, 0}},
    {frame_drag_calls_line, 5, {{-1, 1}, {-1, 3}, {-1, 6}, {-1, 24}, {-1, 4278222848}}, {-1, 0}},
};
// End of reference cases zztvgwwhnq.
// Reference cases, generated: set gyvxmghvyg, 8 cases. Do not edit by hand.
enum UploadFrameBuffer : int8_t { upload_frame_game, upload_frame_config, upload_frame_device, upload_frame_table, upload_frame_file, upload_frame_source, upload_frame_loaded, upload_frame_frames, upload_frame_pixels, upload_frame_temporary, upload_frame_textures, upload_frame_archive, upload_frame_sequence };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UploadFrameRef {
    int8_t buffer{};
    int64_t offset{};
};
struct UploadFrameCase {
    UploadFrameRef picture{};
    UploadFrameRef game_settings{};
    UploadFrameRef game_temporary{};
    int32_t config_memory{};
    UploadFrameRef device_dispatch{};
    uint16_t source_count{};
    UploadFrameRef source_sequence{};
    uint16_t loaded_frame_count{};
    UploadFrameRef loaded_frame0{};
    uint16_t loaded_duration0{};
    UploadFrameRef loaded_frame1{};
    uint16_t loaded_duration1{};
    UploadFrameRef loaded_frame2{};
    uint16_t loaded_duration2{};
    uint16_t frames_width0{};
    uint16_t frames_height0{};
    UploadFrameRef frames_pixels0{};
    uint16_t frames_width1{};
    uint16_t frames_height1{};
    UploadFrameRef frames_pixels1{};
    uint16_t frames_width2{};
    uint16_t frames_height2{};
    UploadFrameRef frames_pixels2{};
    uint8_t pixels_bytes_in[32]{};
    uint16_t sequence_output{};
    UploadFrameRef world{};
    UploadFrameRef result{};
    /// Index into upload_frame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into upload_frame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr UploadFrameCase upload_frame_cases[] = {
    {{upload_frame_file, 0}, {upload_frame_config, 0}, {upload_frame_temporary, 0}, 68157440, {upload_frame_table, 0}, 1u, {upload_frame_loaded, 0}, 1u, {upload_frame_frames, 0}, 33000u, {upload_frame_frames, 24}, 7u, {upload_frame_frames, 48}, 9u, 1u, 1u, {upload_frame_pixels, 0}, 1u, 1u, {upload_frame_pixels, 2}, 1u, 1u, {upload_frame_pixels, 4}, {1u, 48u, 95u, 142u, 189u, 236u, 27u, 74u, 121u, 168u, 215u, 6u, 53u, 100u, 147u, 194u, 241u, 32u, 79u, 126u, 173u, 220u, 11u, 58u, 105u, 152u, 199u, 246u, 37u, 84u, 131u, 178u}, 0u, {upload_frame_game, 0}, {upload_frame_archive, 0}, 0, 23, 0, 12},
    {{upload_frame_file, 0}, {upload_frame_config, 0}, {upload_frame_temporary, 0}, 68157440, {upload_frame_table, 0}, 1u, {upload_frame_loaded, 0}, 1u, {upload_frame_frames, 0}, 33000u, {upload_frame_frames, 24}, 7u, {upload_frame_frames, 48}, 9u, 2u, 3u, {upload_frame_pixels, 0}, 1u, 1u, {upload_frame_pixels, 2}, 1u, 1u, {upload_frame_pixels, 4}, {14u, 61u, 108u, 155u, 202u, 249u, 40u, 87u, 134u, 181u, 228u, 19u, 66u, 113u, 160u, 207u, 254u, 45u, 92u, 139u, 186u, 233u, 24u, 71u, 118u, 165u, 212u, 3u, 50u, 97u, 144u, 191u}, 0u, {upload_frame_game, 0}, {upload_frame_archive, 0}, 23, 33, 12, 12},
    {{upload_frame_file, 0}, {upload_frame_config, 0}, {upload_frame_temporary, 0}, 68157440, {upload_frame_table, 0}, 1u, {upload_frame_loaded, 0}, 1u, {upload_frame_frames, 0}, 33000u, {upload_frame_frames, 24}, 7u, {upload_frame_frames, 48}, 9u, 3u, 4u, {upload_frame_pixels, 0}, 1u, 1u, {upload_frame_pixels, 2}, 1u, 1u, {upload_frame_pixels, 4}, {27u, 74u, 121u, 168u, 215u, 6u, 53u, 100u, 147u, 194u, 241u, 32u, 79u, 126u, 173u, 220u, 11u, 58u, 105u, 152u, 199u, 246u, 37u, 84u, 131u, 178u, 225u, 16u, 63u, 110u, 157u, 204u}, 0u, {upload_frame_game, 0}, {upload_frame_archive, 0}, 56, 45, 24, 12},
    {{upload_frame_file, 0}, {upload_frame_config, 0}, {upload_frame_temporary, 0}, 68157440, {upload_frame_table, 0}, 1u, {upload_frame_loaded, 0}, 1u, {upload_frame_frames, 0}, 33000u, {upload_frame_frames, 24}, 7u, {upload_frame_frames, 48}, 9u, 4u, 4u, {upload_frame_pixels, 0}, 1u, 1u, {upload_frame_pixels, 2}, 1u, 1u, {upload_frame_pixels, 4}, {40u, 87u, 134u, 181u, 228u, 19u, 66u, 113u, 160u, 207u, 254u, 45u, 92u, 139u, 186u, 233u, 24u, 71u, 118u, 165u, 212u, 3u, 50u, 97u, 144u, 191u, 238u, 29u, 76u, 123u, 170u, 217u}, 0u, {upload_frame_game, 0}, {upload_frame_archive, 0}, 101, 53, 36, 12},
    {{upload_frame_file, 0}, {upload_frame_config, 0}, {upload_frame_temporary, 0}, 68157440, {upload_frame_table, 0}, 1u, {upload_frame_loaded, 0}, 1u, {upload_frame_frames, 0}, 33000u, {upload_frame_frames, 24}, 7u, {upload_frame_frames, 48}, 9u, 1u, 1u, {upload_frame_pixels, 0}, 1u, 1u, {upload_frame_pixels, 2}, 1u, 1u, {upload_frame_pixels, 4}, {53u, 100u, 147u, 194u, 241u, 32u, 79u, 126u, 173u, 220u, 11u, 58u, 105u, 152u, 199u, 246u, 37u, 84u, 131u, 178u, 225u, 16u, 63u, 110u, 157u, 204u, 251u, 42u, 89u, 136u, 183u, 230u}, 0u, {upload_frame_game, 0}, {upload_frame_archive, 0}, 154, 23, 48, 12},
    {{upload_frame_file, 0}, {upload_frame_config, 0}, {upload_frame_temporary, 0}, 68157440, {upload_frame_table, 0}, 1u, {upload_frame_loaded, 0}, 1u, {upload_frame_frames, 0}, 33000u, {upload_frame_frames, 24}, 7u, {upload_frame_frames, 48}, 9u, 3u, 2u, {upload_frame_pixels, 0}, 1u, 1u, {upload_frame_pixels, 2}, 1u, 1u, {upload_frame_pixels, 4}, {66u, 113u, 160u, 207u, 254u, 45u, 92u, 139u, 186u, 233u, 24u, 71u, 118u, 165u, 212u, 3u, 50u, 97u, 144u, 191u, 238u, 29u, 76u, 123u, 170u, 217u, 8u, 55u, 102u, 149u, 196u, 243u}, 0u, {upload_frame_game, 0}, {upload_frame_archive, 0}, 177, 33, 60, 12},
    {{upload_frame_file, 0}, {upload_frame_config, 0}, {upload_frame_temporary, 0}, 68157440, {upload_frame_table, 0}, 1u, {upload_frame_loaded, 0}, 1u, {upload_frame_frames, 0}, 33000u, {upload_frame_frames, 24}, 7u, {upload_frame_frames, 48}, 9u, 5u, 3u, {upload_frame_pixels, 0}, 1u, 1u, {upload_frame_pixels, 2}, 1u, 1u, {upload_frame_pixels, 4}, {79u, 126u, 173u, 220u, 11u, 58u, 105u, 152u, 199u, 246u, 37u, 84u, 131u, 178u, 225u, 16u, 63u, 110u, 157u, 204u, 251u, 42u, 89u, 136u, 183u, 230u, 21u, 68u, 115u, 162u, 209u, 0u}, 0u, {upload_frame_game, 0}, {upload_frame_archive, 0}, 210, 51, 72, 12},
    {{upload_frame_file, 0}, {upload_frame_config, 0}, {upload_frame_temporary, 0}, 68157440, {upload_frame_table, 0}, 1u, {upload_frame_loaded, 0}, 1u, {upload_frame_frames, 0}, 33000u, {upload_frame_frames, 24}, 7u, {upload_frame_frames, 48}, 9u, 4u, 1u, {upload_frame_pixels, 0}, 1u, 1u, {upload_frame_pixels, 2}, 1u, 1u, {upload_frame_pixels, 4}, {92u, 139u, 186u, 233u, 24u, 71u, 118u, 165u, 212u, 3u, 50u, 97u, 144u, 191u, 238u, 29u, 76u, 123u, 170u, 217u, 8u, 55u, 102u, 149u, 196u, 243u, 34u, 81u, 128u, 175u, 222u, 13u}, 0u, {upload_frame_game, 0}, {upload_frame_archive, 0}, 261, 29, 84, 12},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UploadFrameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr UploadFrameChange upload_frame_changes[] = {
    {upload_frame_frames, 9, 0x05},
    {upload_frame_frames, 13, 0x94},
    {upload_frame_frames, 14, 0x01},
    {upload_frame_frames, 15, 0x38},
    {upload_frame_temporary, 0, 0x01},
    {upload_frame_temporary, 1, 0x30},
    {upload_frame_textures, 0, 0x01},
    {upload_frame_textures, 4, 0x01},
    {upload_frame_textures, 8, 0x01},
    {upload_frame_textures, 16, 0x01},
    {upload_frame_sequence, 0, 0x01},
    {upload_frame_sequence, 40, 0x30},
    {upload_frame_sequence, 41, 0x96},
    {upload_frame_sequence, 42, 0x01},
    {upload_frame_sequence, 43, 0x38},
    {upload_frame_sequence, 44, 0xe8},
    {upload_frame_sequence, 45, 0x80},
    {upload_frame_sequence, 48, 0x01},
    {upload_frame_sequence, 50, 0x01},
    {upload_frame_sequence, 57, 0x05},
    {upload_frame_sequence, 61, 0x94},
    {upload_frame_sequence, 62, 0x01},
    {upload_frame_sequence, 63, 0x38},
    {upload_frame_frames, 9, 0x05},
    {upload_frame_frames, 13, 0x94},
    {upload_frame_frames, 14, 0x01},
    {upload_frame_frames, 15, 0x38},
    {upload_frame_temporary, 0, 0x0e},
    {upload_frame_temporary, 1, 0x3d},
    {upload_frame_temporary, 2, 0x6c},
    {upload_frame_temporary, 3, 0x9b},
    {upload_frame_temporary, 4, 0xca},
    {upload_frame_temporary, 5, 0xf9},
    {upload_frame_temporary, 6, 0x28},
    {upload_frame_temporary, 7, 0x57},
    {upload_frame_temporary, 8, 0x86},
    {upload_frame_temporary, 9, 0xb5},
    {upload_frame_temporary, 10, 0xe4},
    {upload_frame_temporary, 11, 0x13},
    {upload_frame_textures, 0, 0x01},
    {upload_frame_textures, 4, 0x02},
    {upload_frame_textures, 8, 0x03},
    {upload_frame_textures, 16, 0x01},
    {upload_frame_sequence, 0, 0x01},
    {upload_frame_sequence, 40, 0x30},
    {upload_frame_sequence, 41, 0x96},
    {upload_frame_sequence, 42, 0x01},
    {upload_frame_sequence, 43, 0x38},
    {upload_frame_sequence, 44, 0xe8},
    {upload_frame_sequence, 45, 0x80},
    {upload_frame_sequence, 48, 0x02},
    {upload_frame_sequence, 50, 0x03},
    {upload_frame_sequence, 57, 0x05},
    {upload_frame_sequence, 61, 0x94},
    {upload_frame_sequence, 62, 0x01},
    {upload_frame_sequence, 63, 0x38},
    {upload_frame_frames, 9, 0x05},
    {upload_frame_frames, 13, 0x94},
    {upload_frame_frames, 14, 0x01},
    {upload_frame_frames, 15, 0x38},
    {upload_frame_temporary, 0, 0x1b},
    {upload_frame_temporary, 1, 0x4a},
    {upload_frame_temporary, 2, 0x79},
    {upload_frame_temporary, 3, 0xa8},
    {upload_frame_temporary, 4, 0xd7},
    {upload_frame_temporary, 5, 0x06},
    {upload_frame_temporary, 6, 0x35},
    {upload_frame_temporary, 7, 0x64},
    {upload_frame_temporary, 8, 0x93},
    {upload_frame_temporary, 9, 0xc2},
    {upload_frame_temporary, 10, 0xf1},
    {upload_frame_temporary, 11, 0x20},
    {upload_frame_temporary, 12, 0x4f},
    {upload_frame_temporary, 13, 0x7e},
    {upload_frame_temporary, 14, 0xad},
    {upload_frame_temporary, 15, 0xdc},
    {upload_frame_temporary, 16, 0x0b},
    {upload_frame_temporary, 17, 0x3a},
    {upload_frame_temporary, 18, 0x69},
    {upload_frame_temporary, 19, 0x98},
    {upload_frame_temporary, 20, 0xc7},
    {upload_frame_temporary, 21, 0xf6},
    {upload_frame_temporary, 22, 0x25},
    {upload_frame_temporary, 23, 0x54},
    {upload_frame_textures, 0, 0x01},
    {upload_frame_textures, 4, 0x03},
    {upload_frame_textures, 8, 0x04},
    {upload_frame_textures, 16, 0x01},
    {upload_frame_sequence, 0, 0x01},
    {upload_frame_sequence, 40, 0x30},
    {upload_frame_sequence, 41, 0x96},
    {upload_frame_sequence, 42, 0x01},
    {upload_frame_sequence, 43, 0x38},
    {upload_frame_sequence, 44, 0xe8},
    {upload_frame_sequence, 45, 0x80},
    {upload_frame_sequence, 48, 0x03},
    {upload_frame_sequence, 50, 0x04},
    {upload_frame_sequence, 57, 0x05},
    {upload_frame_sequence, 61, 0x94},
    {upload_frame_sequence, 62, 0x01},
    {upload_frame_sequence, 63, 0x38},
    {upload_frame_frames, 9, 0x05},
    {upload_frame_frames, 13, 0x94},
    {upload_frame_frames, 14, 0x01},
    {upload_frame_frames, 15, 0x38},
    {upload_frame_temporary, 0, 0x28},
    {upload_frame_temporary, 1, 0x57},
    {upload_frame_temporary, 2, 0x86},
    {upload_frame_temporary, 3, 0xb5},
    {upload_frame_temporary, 4, 0xe4},
    {upload_frame_temporary, 5, 0x13},
    {upload_frame_temporary, 6, 0x42},
    {upload_frame_temporary, 7, 0x71},
    {upload_frame_temporary, 8, 0xa0},
    {upload_frame_temporary, 9, 0xcf},
    {upload_frame_temporary, 10, 0xfe},
    {upload_frame_temporary, 11, 0x2d},
    {upload_frame_temporary, 12, 0x5c},
    {upload_frame_temporary, 13, 0x8b},
    {upload_frame_temporary, 14, 0xba},
    {upload_frame_temporary, 15, 0xe9},
    {upload_frame_temporary, 16, 0x18},
    {upload_frame_temporary, 17, 0x47},
    {upload_frame_temporary, 18, 0x76},
    {upload_frame_temporary, 19, 0xa5},
    {upload_frame_temporary, 20, 0xd4},
    {upload_frame_temporary, 21, 0x03},
    {upload_frame_temporary, 22, 0x32},
    {upload_frame_temporary, 23, 0x61},
    {upload_frame_temporary, 24, 0x90},
    {upload_frame_temporary, 25, 0xbf},
    {upload_frame_temporary, 26, 0xee},
    {upload_frame_temporary, 27, 0x1d},
    {upload_frame_temporary, 28, 0x4c},
    {upload_frame_temporary, 29, 0x7b},
    {upload_frame_temporary, 30, 0xaa},
    {upload_frame_temporary, 31, 0xd9},
    {upload_frame_textures, 0, 0x01},
    {upload_frame_textures, 4, 0x04},
    {upload_frame_textures, 8, 0x04},
    {upload_frame_textures, 16, 0x01},
    {upload_frame_sequence, 0, 0x01},
    {upload_frame_sequence, 40, 0x30},
    {upload_frame_sequence, 41, 0x96},
    {upload_frame_sequence, 42, 0x01},
    {upload_frame_sequence, 43, 0x38},
    {upload_frame_sequence, 44, 0xe8},
    {upload_frame_sequence, 45, 0x80},
    {upload_frame_sequence, 48, 0x04},
    {upload_frame_sequence, 50, 0x04},
    {upload_frame_sequence, 57, 0x05},
    {upload_frame_sequence, 61, 0x94},
    {upload_frame_sequence, 62, 0x01},
    {upload_frame_sequence, 63, 0x38},
    {upload_frame_frames, 9, 0x04},
    {upload_frame_frames, 13, 0x94},
    {upload_frame_frames, 14, 0x01},
    {upload_frame_frames, 15, 0x38},
    {upload_frame_temporary, 0, 0x35},
    {upload_frame_temporary, 1, 0x64},
    {upload_frame_textures, 0, 0x01},
    {upload_frame_textures, 4, 0x01},
    {upload_frame_textures, 8, 0x01},
    {upload_frame_textures, 16, 0x01},
    {upload_frame_sequence, 0, 0x01},
    {upload_frame_sequence, 40, 0x30},
    {upload_frame_sequence, 41, 0x96},
    {upload_frame_sequence, 42, 0x01},
    {upload_frame_sequence, 43, 0x38},
    {upload_frame_sequence, 44, 0xe8},
    {upload_frame_sequence, 45, 0x80},
    {upload_frame_sequence, 48, 0x01},
    {upload_frame_sequence, 50, 0x01},
    {upload_frame_sequence, 57, 0x04},
    {upload_frame_sequence, 61, 0x94},
    {upload_frame_sequence, 62, 0x01},
    {upload_frame_sequence, 63, 0x38},
    {upload_frame_frames, 9, 0x04},
    {upload_frame_frames, 13, 0x94},
    {upload_frame_frames, 14, 0x01},
    {upload_frame_frames, 15, 0x38},
    {upload_frame_temporary, 0, 0x42},
    {upload_frame_temporary, 1, 0x71},
    {upload_frame_temporary, 2, 0xa0},
    {upload_frame_temporary, 3, 0xcf},
    {upload_frame_temporary, 4, 0xfe},
    {upload_frame_temporary, 5, 0x2d},
    {upload_frame_temporary, 6, 0x5c},
    {upload_frame_temporary, 7, 0x8b},
    {upload_frame_temporary, 8, 0xba},
    {upload_frame_temporary, 9, 0xe9},
    {upload_frame_temporary, 10, 0x18},
    {upload_frame_temporary, 11, 0x47},
    {upload_frame_textures, 0, 0x01},
    {upload_frame_textures, 4, 0x03},
    {upload_frame_textures, 8, 0x02},
    {upload_frame_textures, 16, 0x01},
    {upload_frame_sequence, 0, 0x01},
    {upload_frame_sequence, 40, 0x30},
    {upload_frame_sequence, 41, 0x96},
    {upload_frame_sequence, 42, 0x01},
    {upload_frame_sequence, 43, 0x38},
    {upload_frame_sequence, 44, 0xe8},
    {upload_frame_sequence, 45, 0x80},
    {upload_frame_sequence, 48, 0x03},
    {upload_frame_sequence, 50, 0x02},
    {upload_frame_sequence, 57, 0x04},
    {upload_frame_sequence, 61, 0x94},
    {upload_frame_sequence, 62, 0x01},
    {upload_frame_sequence, 63, 0x38},
    {upload_frame_frames, 9, 0x04},
    {upload_frame_frames, 13, 0x94},
    {upload_frame_frames, 14, 0x01},
    {upload_frame_frames, 15, 0x38},
    {upload_frame_temporary, 0, 0x4f},
    {upload_frame_temporary, 1, 0x7e},
    {upload_frame_temporary, 2, 0xad},
    {upload_frame_temporary, 3, 0xdc},
    {upload_frame_temporary, 4, 0x0b},
    {upload_frame_temporary, 5, 0x3a},
    {upload_frame_temporary, 6, 0x69},
    {upload_frame_temporary, 7, 0x98},
    {upload_frame_temporary, 8, 0xc7},
    {upload_frame_temporary, 9, 0xf6},
    {upload_frame_temporary, 10, 0x25},
    {upload_frame_temporary, 11, 0x54},
    {upload_frame_temporary, 12, 0x83},
    {upload_frame_temporary, 13, 0xb2},
    {upload_frame_temporary, 14, 0xe1},
    {upload_frame_temporary, 15, 0x10},
    {upload_frame_temporary, 16, 0x3f},
    {upload_frame_temporary, 17, 0x6e},
    {upload_frame_temporary, 18, 0x9d},
    {upload_frame_temporary, 19, 0xcc},
    {upload_frame_temporary, 20, 0xfb},
    {upload_frame_temporary, 21, 0x2a},
    {upload_frame_temporary, 22, 0x59},
    {upload_frame_temporary, 23, 0x88},
    {upload_frame_temporary, 24, 0xb7},
    {upload_frame_temporary, 25, 0xe6},
    {upload_frame_temporary, 26, 0x15},
    {upload_frame_temporary, 27, 0x44},
    {upload_frame_temporary, 28, 0x73},
    {upload_frame_temporary, 29, 0xa2},
    {upload_frame_textures, 0, 0x01},
    {upload_frame_textures, 4, 0x05},
    {upload_frame_textures, 8, 0x03},
    {upload_frame_textures, 16, 0x01},
    {upload_frame_sequence, 0, 0x01},
    {upload_frame_sequence, 40, 0x30},
    {upload_frame_sequence, 41, 0x96},
    {upload_frame_sequence, 42, 0x01},
    {upload_frame_sequence, 43, 0x38},
    {upload_frame_sequence, 44, 0xe8},
    {upload_frame_sequence, 45, 0x80},
    {upload_frame_sequence, 48, 0x05},
    {upload_frame_sequence, 50, 0x03},
    {upload_frame_sequence, 57, 0x04},
    {upload_frame_sequence, 61, 0x94},
    {upload_frame_sequence, 62, 0x01},
    {upload_frame_sequence, 63, 0x38},
    {upload_frame_frames, 9, 0x04},
    {upload_frame_frames, 13, 0x94},
    {upload_frame_frames, 14, 0x01},
    {upload_frame_frames, 15, 0x38},
    {upload_frame_temporary, 0, 0x5c},
    {upload_frame_temporary, 1, 0x8b},
    {upload_frame_temporary, 2, 0xba},
    {upload_frame_temporary, 3, 0xe9},
    {upload_frame_temporary, 4, 0x18},
    {upload_frame_temporary, 5, 0x47},
    {upload_frame_temporary, 6, 0x76},
    {upload_frame_temporary, 7, 0xa5},
    {upload_frame_textures, 0, 0x01},
    {upload_frame_textures, 4, 0x04},
    {upload_frame_textures, 8, 0x01},
    {upload_frame_textures, 16, 0x01},
    {upload_frame_sequence, 0, 0x01},
    {upload_frame_sequence, 40, 0x30},
    {upload_frame_sequence, 41, 0x96},
    {upload_frame_sequence, 42, 0x01},
    {upload_frame_sequence, 43, 0x38},
    {upload_frame_sequence, 44, 0xe8},
    {upload_frame_sequence, 45, 0x80},
    {upload_frame_sequence, 48, 0x04},
    {upload_frame_sequence, 50, 0x01},
    {upload_frame_sequence, 57, 0x04},
    {upload_frame_sequence, 61, 0x94},
    {upload_frame_sequence, 62, 0x01},
    {upload_frame_sequence, 63, 0x38},
};
enum UploadFrameCalled : uint8_t { upload_frame_calls_hold, upload_frame_calls_renderer, upload_frame_calls_supports, upload_frame_calls_open, upload_frame_calls_size, upload_frame_calls_texture, upload_frame_calls_surface, upload_frame_calls_allocate, upload_frame_calls_free, upload_frame_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UploadFrameCall {
    UploadFrameCalled called{};
    uint8_t argument_count{};
    UploadFrameRef arguments[7]{};
    UploadFrameRef result{};
};
inline constexpr UploadFrameCall upload_frame_calls[] = {
    {upload_frame_calls_hold, 0, {}, {-1, 0}},
    {upload_frame_calls_renderer, 0, {}, {upload_frame_device, 0}},
    {upload_frame_calls_supports, 2, {{upload_frame_device, 0}, {-1, 4}}, {-1, 0}},
    {upload_frame_calls_open, 3, {{upload_frame_game, 95376}, {-2, 0}, {-3, 0}}, {upload_frame_source, 0}},
    {upload_frame_calls_size, 4, {{-1, 1}, {-1, 1}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {upload_frame_calls_texture, 1, {{-1, 17}}, {upload_frame_textures, 0}},
    {upload_frame_calls_surface, 7, {{upload_frame_device, 0}, {-1, 2}, {-1, 1}, {-1, 1}, {upload_frame_temporary, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {upload_frame_calls_allocate, 1, {{-1, 16}}, {upload_frame_archive, 0}},
    {upload_frame_calls_allocate, 1, {{-1, 72}}, {upload_frame_sequence, 0}},
    {upload_frame_calls_free, 1, {{upload_frame_source, 0}}, {-1, 0}},
    {upload_frame_calls_hold, 0, {}, {-1, 0}},
    {upload_frame_calls_release, 0, {}, {-1, 0}},
    {upload_frame_calls_hold, 0, {}, {-1, 0}},
    {upload_frame_calls_renderer, 0, {}, {upload_frame_device, 0}},
    {upload_frame_calls_supports, 2, {{upload_frame_device, 0}, {-1, 4}}, {-1, 0}},
    {upload_frame_calls_open, 3, {{upload_frame_game, 95376}, {-2, 0}, {-3, 0}}, {upload_frame_source, 0}},
    {upload_frame_calls_size, 4, {{-1, 2}, {-1, 3}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {upload_frame_calls_texture, 1, {{-1, 17}}, {upload_frame_textures, 0}},
    {upload_frame_calls_surface, 7, {{upload_frame_device, 0}, {-1, 2}, {-1, 2}, {-1, 3}, {upload_frame_temporary, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {upload_frame_calls_allocate, 1, {{-1, 16}}, {upload_frame_archive, 0}},
    {upload_frame_calls_allocate, 1, {{-1, 72}}, {upload_frame_sequence, 0}},
    {upload_frame_calls_free, 1, {{upload_frame_source, 0}}, {-1, 0}},
    {upload_frame_calls_hold, 0, {}, {-1, 0}},
    {upload_frame_calls_release, 0, {}, {-1, 0}},
    {upload_frame_calls_hold, 0, {}, {-1, 0}},
    {upload_frame_calls_renderer, 0, {}, {upload_frame_device, 0}},
    {upload_frame_calls_supports, 2, {{upload_frame_device, 0}, {-1, 4}}, {-1, 0}},
    {upload_frame_calls_open, 3, {{upload_frame_game, 95376}, {-2, 0}, {-3, 0}}, {upload_frame_source, 0}},
    {upload_frame_calls_size, 4, {{-1, 3}, {-1, 4}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {upload_frame_calls_texture, 1, {{-1, 17}}, {upload_frame_textures, 0}},
    {upload_frame_calls_surface, 7, {{upload_frame_device, 0}, {-1, 2}, {-1, 3}, {-1, 4}, {upload_frame_temporary, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {upload_frame_calls_allocate, 1, {{-1, 16}}, {upload_frame_archive, 0}},
    {upload_frame_calls_allocate, 1, {{-1, 72}}, {upload_frame_sequence, 0}},
    {upload_frame_calls_free, 1, {{upload_frame_source, 0}}, {-1, 0}},
    {upload_frame_calls_hold, 0, {}, {-1, 0}},
    {upload_frame_calls_release, 0, {}, {-1, 0}},
    {upload_frame_calls_hold, 0, {}, {-1, 0}},
    {upload_frame_calls_renderer, 0, {}, {upload_frame_device, 0}},
    {upload_frame_calls_supports, 2, {{upload_frame_device, 0}, {-1, 4}}, {-1, 0}},
    {upload_frame_calls_open, 3, {{upload_frame_game, 95376}, {-2, 0}, {-3, 0}}, {upload_frame_source, 0}},
    {upload_frame_calls_size, 4, {{-1, 4}, {-1, 4}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {upload_frame_calls_texture, 1, {{-1, 17}}, {upload_frame_textures, 0}},
    {upload_frame_calls_surface, 7, {{upload_frame_device, 0}, {-1, 2}, {-1, 4}, {-1, 4}, {upload_frame_temporary, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {upload_frame_calls_allocate, 1, {{-1, 16}}, {upload_frame_archive, 0}},
    {upload_frame_calls_allocate, 1, {{-1, 72}}, {upload_frame_sequence, 0}},
    {upload_frame_calls_free, 1, {{upload_frame_source, 0}}, {-1, 0}},
    {upload_frame_calls_hold, 0, {}, {-1, 0}},
    {upload_frame_calls_release, 0, {}, {-1, 0}},
    {upload_frame_calls_hold, 0, {}, {-1, 0}},
    {upload_frame_calls_renderer, 0, {}, {upload_frame_device, 0}},
    {upload_frame_calls_supports, 2, {{upload_frame_device, 0}, {-1, 4}}, {-1, 1}},
    {upload_frame_calls_open, 3, {{upload_frame_game, 95376}, {-2, 0}, {-3, 0}}, {upload_frame_source, 0}},
    {upload_frame_calls_size, 4, {{-1, 1}, {-1, 1}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {upload_frame_calls_texture, 1, {{-1, 17}}, {upload_frame_textures, 0}},
    {upload_frame_calls_surface, 7, {{upload_frame_device, 0}, {-1, 3}, {-1, 1}, {-1, 1}, {upload_frame_temporary, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {upload_frame_calls_allocate, 1, {{-1, 16}}, {upload_frame_archive, 0}},
    {upload_frame_calls_allocate, 1, {{-1, 72}}, {upload_frame_sequence, 0}},
    {upload_frame_calls_free, 1, {{upload_frame_source, 0}}, {-1, 0}},
    {upload_frame_calls_hold, 0, {}, {-1, 0}},
    {upload_frame_calls_release, 0, {}, {-1, 0}},
    {upload_frame_calls_hold, 0, {}, {-1, 0}},
    {upload_frame_calls_renderer, 0, {}, {upload_frame_device, 0}},
    {upload_frame_calls_supports, 2, {{upload_frame_device, 0}, {-1, 4}}, {-1, 1}},
    {upload_frame_calls_open, 3, {{upload_frame_game, 95376}, {-2, 0}, {-3, 0}}, {upload_frame_source, 0}},
    {upload_frame_calls_size, 4, {{-1, 3}, {-1, 2}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {upload_frame_calls_texture, 1, {{-1, 17}}, {upload_frame_textures, 0}},
    {upload_frame_calls_surface, 7, {{upload_frame_device, 0}, {-1, 3}, {-1, 3}, {-1, 2}, {upload_frame_temporary, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {upload_frame_calls_allocate, 1, {{-1, 16}}, {upload_frame_archive, 0}},
    {upload_frame_calls_allocate, 1, {{-1, 72}}, {upload_frame_sequence, 0}},
    {upload_frame_calls_free, 1, {{upload_frame_source, 0}}, {-1, 0}},
    {upload_frame_calls_hold, 0, {}, {-1, 0}},
    {upload_frame_calls_release, 0, {}, {-1, 0}},
    {upload_frame_calls_hold, 0, {}, {-1, 0}},
    {upload_frame_calls_renderer, 0, {}, {upload_frame_device, 0}},
    {upload_frame_calls_supports, 2, {{upload_frame_device, 0}, {-1, 4}}, {-1, 1}},
    {upload_frame_calls_open, 3, {{upload_frame_game, 95376}, {-2, 0}, {-3, 0}}, {upload_frame_source, 0}},
    {upload_frame_calls_size, 4, {{-1, 5}, {-1, 3}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {upload_frame_calls_texture, 1, {{-1, 17}}, {upload_frame_textures, 0}},
    {upload_frame_calls_surface, 7, {{upload_frame_device, 0}, {-1, 3}, {-1, 5}, {-1, 3}, {upload_frame_temporary, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {upload_frame_calls_allocate, 1, {{-1, 16}}, {upload_frame_archive, 0}},
    {upload_frame_calls_allocate, 1, {{-1, 72}}, {upload_frame_sequence, 0}},
    {upload_frame_calls_free, 1, {{upload_frame_source, 0}}, {-1, 0}},
    {upload_frame_calls_hold, 0, {}, {-1, 0}},
    {upload_frame_calls_release, 0, {}, {-1, 0}},
    {upload_frame_calls_hold, 0, {}, {-1, 0}},
    {upload_frame_calls_renderer, 0, {}, {upload_frame_device, 0}},
    {upload_frame_calls_supports, 2, {{upload_frame_device, 0}, {-1, 4}}, {-1, 1}},
    {upload_frame_calls_open, 3, {{upload_frame_game, 95376}, {-2, 0}, {-3, 0}}, {upload_frame_source, 0}},
    {upload_frame_calls_size, 4, {{-1, 4}, {-1, 1}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {upload_frame_calls_texture, 1, {{-1, 17}}, {upload_frame_textures, 0}},
    {upload_frame_calls_surface, 7, {{upload_frame_device, 0}, {-1, 3}, {-1, 4}, {-1, 1}, {upload_frame_temporary, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {upload_frame_calls_allocate, 1, {{-1, 16}}, {upload_frame_archive, 0}},
    {upload_frame_calls_allocate, 1, {{-1, 72}}, {upload_frame_sequence, 0}},
    {upload_frame_calls_free, 1, {{upload_frame_source, 0}}, {-1, 0}},
    {upload_frame_calls_hold, 0, {}, {-1, 0}},
    {upload_frame_calls_release, 0, {}, {-1, 0}},
};
// End of reference cases gyvxmghvyg.
// Reference cases, generated: set krhmzkxhkg, 16 cases. Do not edit by hand.
enum LayerTextureBuffer : int8_t { layer_texture_device, layer_texture_holder, layer_texture_layer };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LayerTextureRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LayerTextureCase {
    const char* name{};
    LayerTextureRef owner{};
    uint32_t palette{};
    uint32_t mode{};
    uint32_t layer_handle{};
    int32_t layer_width{};
    int32_t layer_height{};
    int32_t layer_uploaded_width{};
    int32_t layer_uploaded_height{};
    uint32_t layer_pixels{};
    uint32_t layer_uploaded_pixels{};
    uint32_t layer_uploaded_palette{};
    /// Index into layer_texture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into layer_texture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr LayerTextureCase layer_texture_cases[] = {
    {"first", {layer_texture_layer, 0}, 105u, 0u, 0u, 8, 4, 8, 4, 37u, 37u, 105u, 0, 1, 0, 5},
    {"same", {layer_texture_layer, 0}, 105u, 0u, 1u, 8, 4, 8, 4, 37u, 37u, 105u, 1, 0, 5, 5},
    {"same palette changed", {layer_texture_layer, 0}, 104u, 0u, 1u, 8, 4, 8, 4, 37u, 37u, 105u, 1, 1, 10, 6},
    {"width", {layer_texture_layer, 0}, 105u, 0u, 1u, 12, 4, 8, 4, 37u, 37u, 105u, 2, 1, 16, 6},
    {"height", {layer_texture_layer, 0}, 105u, 0u, 1u, 8, 7, 8, 4, 37u, 37u, 105u, 3, 1, 22, 6},
    {"pixels", {layer_texture_layer, 0}, 105u, 0u, 1u, 8, 4, 8, 4, 42u, 37u, 105u, 4, 1, 28, 6},
    {"mode", {layer_texture_layer, 0}, 105u, 1u, 1u, 8, 4, 8, 4, 37u, 37u, 105u, 5, 0, 34, 6},
    {"new mode", {layer_texture_layer, 0}, 105u, 1u, 0u, 8, 4, 8, 4, 37u, 37u, 105u, 5, 1, 40, 5},
    {"mode high", {layer_texture_layer, 0}, 105u, 255u, 1u, 8, 4, 8, 4, 37u, 37u, 105u, 6, 0, 45, 6},
    {"only low byte", {layer_texture_layer, 0}, 105u, 256u, 1u, 8, 4, 8, 4, 37u, 37u, 105u, 6, 0, 51, 5},
    {"replace all", {layer_texture_layer, 0}, 42u, 0u, 1u, 3, 11, 8, 4, 41u, 37u, 105u, 6, 4, 56, 6},
    {"new without palette", {layer_texture_layer, 0}, 0u, 0u, 0u, 8, 4, 8, 4, 37u, 37u, 105u, 10, 2, 62, 5},
    {"clear palette", {layer_texture_layer, 0}, 0u, 0u, 1u, 8, 4, 8, 4, 37u, 37u, 105u, 12, 1, 67, 6},
    {"new ramp", {layer_texture_layer, 0}, 105u, 0u, 1u, 8, 4, 8, 4, 37u, 37u, 0u, 13, 1, 73, 6},
    {"first with new palette", {layer_texture_layer, 0}, 237u, 0u, 0u, 8, 4, 8, 4, 37u, 37u, 105u, 14, 2, 79, 5},
    {"unchanged direct", {layer_texture_layer, 0}, 0u, 0u, 1u, 8, 4, 8, 4, 37u, 37u, 0u, 16, 0, 84, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LayerTextureChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr LayerTextureChange layer_texture_changes[] = {
    {layer_texture_layer, 28, 0x01},
    {layer_texture_layer, 60, 0x68},
    {layer_texture_layer, 40, 0x0c},
    {layer_texture_layer, 44, 0x07},
    {layer_texture_layer, 52, 0x2a},
    {layer_texture_layer, 28, 0x01},
    {layer_texture_layer, 40, 0x03},
    {layer_texture_layer, 44, 0x0b},
    {layer_texture_layer, 52, 0x29},
    {layer_texture_layer, 60, 0x2a},
    {layer_texture_layer, 28, 0x01},
    {layer_texture_layer, 60, 0x00},
    {layer_texture_layer, 60, 0x00},
    {layer_texture_layer, 60, 0x69},
    {layer_texture_layer, 28, 0x01},
    {layer_texture_layer, 60, 0xed},
};
enum LayerTextureCalled : uint8_t { layer_texture_calls_holder, layer_texture_calls_enter, layer_texture_calls_leave, layer_texture_calls_bind, layer_texture_calls_touch, layer_texture_calls_ramp, layer_texture_calls_drop };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LayerTextureCall {
    LayerTextureCalled called{};
    uint8_t argument_count{};
    LayerTextureRef arguments[6]{};
    LayerTextureRef result{};
};
inline constexpr LayerTextureCall layer_texture_calls[] = {
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_enter, 1, {{layer_texture_holder, 0}}, {layer_texture_device, 0}},
    {layer_texture_calls_bind, 6, {{layer_texture_device, 0}, {-1, 6}, {-1, 8}, {-1, 4}, {-1, 37}, {-1, 105}}, {-1, 1}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_leave, 1, {{layer_texture_holder, 0}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_enter, 1, {{layer_texture_holder, 0}}, {layer_texture_device, 0}},
    {layer_texture_calls_touch, 2, {{layer_texture_device, 0}, {-1, 1}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_leave, 1, {{layer_texture_holder, 0}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_enter, 1, {{layer_texture_holder, 0}}, {layer_texture_device, 0}},
    {layer_texture_calls_touch, 2, {{layer_texture_device, 0}, {-1, 1}}, {-1, 0}},
    {layer_texture_calls_ramp, 3, {{layer_texture_device, 0}, {-1, 1}, {-1, 104}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_leave, 1, {{layer_texture_holder, 0}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_enter, 1, {{layer_texture_holder, 0}}, {layer_texture_device, 0}},
    {layer_texture_calls_drop, 2, {{layer_texture_device, 0}, {layer_texture_layer, 28}}, {-1, 0}},
    {layer_texture_calls_bind, 6, {{layer_texture_device, 0}, {-1, 6}, {-1, 12}, {-1, 4}, {-1, 37}, {-1, 105}}, {-1, 1}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_leave, 1, {{layer_texture_holder, 0}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_enter, 1, {{layer_texture_holder, 0}}, {layer_texture_device, 0}},
    {layer_texture_calls_drop, 2, {{layer_texture_device, 0}, {layer_texture_layer, 28}}, {-1, 0}},
    {layer_texture_calls_bind, 6, {{layer_texture_device, 0}, {-1, 6}, {-1, 8}, {-1, 7}, {-1, 37}, {-1, 105}}, {-1, 1}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_leave, 1, {{layer_texture_holder, 0}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_enter, 1, {{layer_texture_holder, 0}}, {layer_texture_device, 0}},
    {layer_texture_calls_drop, 2, {{layer_texture_device, 0}, {layer_texture_layer, 28}}, {-1, 0}},
    {layer_texture_calls_bind, 6, {{layer_texture_device, 0}, {-1, 6}, {-1, 8}, {-1, 4}, {-1, 42}, {-1, 105}}, {-1, 1}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_leave, 1, {{layer_texture_holder, 0}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_enter, 1, {{layer_texture_holder, 0}}, {layer_texture_device, 0}},
    {layer_texture_calls_drop, 2, {{layer_texture_device, 0}, {layer_texture_layer, 28}}, {-1, 0}},
    {layer_texture_calls_bind, 6, {{layer_texture_device, 0}, {-1, 7}, {-1, 8}, {-1, 4}, {-1, 37}, {-1, 105}}, {-1, 1}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_leave, 1, {{layer_texture_holder, 0}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_enter, 1, {{layer_texture_holder, 0}}, {layer_texture_device, 0}},
    {layer_texture_calls_bind, 6, {{layer_texture_device, 0}, {-1, 7}, {-1, 8}, {-1, 4}, {-1, 37}, {-1, 105}}, {-1, 1}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_leave, 1, {{layer_texture_holder, 0}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_enter, 1, {{layer_texture_holder, 0}}, {layer_texture_device, 0}},
    {layer_texture_calls_drop, 2, {{layer_texture_device, 0}, {layer_texture_layer, 28}}, {-1, 0}},
    {layer_texture_calls_bind, 6, {{layer_texture_device, 0}, {-1, 7}, {-1, 8}, {-1, 4}, {-1, 37}, {-1, 105}}, {-1, 1}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_leave, 1, {{layer_texture_holder, 0}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_enter, 1, {{layer_texture_holder, 0}}, {layer_texture_device, 0}},
    {layer_texture_calls_touch, 2, {{layer_texture_device, 0}, {-1, 1}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_leave, 1, {{layer_texture_holder, 0}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_enter, 1, {{layer_texture_holder, 0}}, {layer_texture_device, 0}},
    {layer_texture_calls_drop, 2, {{layer_texture_device, 0}, {layer_texture_layer, 28}}, {-1, 0}},
    {layer_texture_calls_bind, 6, {{layer_texture_device, 0}, {-1, 6}, {-1, 3}, {-1, 11}, {-1, 41}, {-1, 42}}, {-1, 1}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_leave, 1, {{layer_texture_holder, 0}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_enter, 1, {{layer_texture_holder, 0}}, {layer_texture_device, 0}},
    {layer_texture_calls_bind, 6, {{layer_texture_device, 0}, {-1, 6}, {-1, 8}, {-1, 4}, {-1, 37}, {-1, 0}}, {-1, 1}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_leave, 1, {{layer_texture_holder, 0}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_enter, 1, {{layer_texture_holder, 0}}, {layer_texture_device, 0}},
    {layer_texture_calls_touch, 2, {{layer_texture_device, 0}, {-1, 1}}, {-1, 0}},
    {layer_texture_calls_ramp, 3, {{layer_texture_device, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_leave, 1, {{layer_texture_holder, 0}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_enter, 1, {{layer_texture_holder, 0}}, {layer_texture_device, 0}},
    {layer_texture_calls_touch, 2, {{layer_texture_device, 0}, {-1, 1}}, {-1, 0}},
    {layer_texture_calls_ramp, 3, {{layer_texture_device, 0}, {-1, 1}, {-1, 105}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_leave, 1, {{layer_texture_holder, 0}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_enter, 1, {{layer_texture_holder, 0}}, {layer_texture_device, 0}},
    {layer_texture_calls_bind, 6, {{layer_texture_device, 0}, {-1, 6}, {-1, 8}, {-1, 4}, {-1, 37}, {-1, 237}}, {-1, 1}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_leave, 1, {{layer_texture_holder, 0}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_enter, 1, {{layer_texture_holder, 0}}, {layer_texture_device, 0}},
    {layer_texture_calls_touch, 2, {{layer_texture_device, 0}, {-1, 1}}, {-1, 0}},
    {layer_texture_calls_holder, 0, {}, {layer_texture_holder, 0}},
    {layer_texture_calls_leave, 1, {{layer_texture_holder, 0}}, {-1, 0}},
};
// End of reference cases krhmzkxhkg.
// clang-format on

void check_model_layers() {
    using namespace oa::kingdoms;
    for (const auto& c : layer_texture_cases) {
        app::MatchRadar pictures;
        app::MatchSoftware screen(24, 24, pictures.access());
        KingdomsModelLayer layer{};
        layer.texture_width = c.layer_width;
        layer.texture_height = c.layer_height;
        layer.pixels = c.layer_pixels;
        layer.uploaded_width = c.layer_uploaded_width;
        layer.uploaded_height = c.layer_uploaded_height;
        layer.uploaded_pixels = c.layer_uploaded_pixels;
        layer.uploaded_palette = c.layer_uploaded_palette;
        if (c.layer_handle) {
            layer.resource = screen.backend.bind_surface(
                6,
                layer.uploaded_width,
                layer.uploaded_height,
                layer.uploaded_pixels,
                layer.uploaded_palette
            );
            OA_CHECK(layer.resource == c.layer_handle);
        }
        auto expected = std::bit_cast<std::array<uint8_t, sizeof(layer)>>(layer);
        for (const auto& change :
             std::span{layer_texture_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == layer_texture_layer);
            expected.at(change.offset) = change.value;
        }
        const auto calls = std::span{layer_texture_calls}.subspan(c.first_call, c.call_count);
        OA_CHECK(
            calls[0].called == layer_texture_calls_holder &&
            calls[1].called == layer_texture_calls_enter
        );
        OA_CHECK(
            calls[calls.size() - 2].called == layer_texture_calls_holder &&
            calls.back().called == layer_texture_calls_leave
        );
        static_cast<void>(screen.acquire());
        const auto changes = screen.counts.changed;
        screen.bind_model_layer(layer, c.palette, static_cast<uint8_t>(c.mode));
        OA_CHECK(screen.holder.use_count == 1 && screen.holder.flag == 1);
        OA_CHECK(std::bit_cast<decltype(expected)>(layer) == expected);
        OA_CHECK(screen.counts.textures == 1);
        const auto& texture = screen.texture(layer.resource);
        OA_CHECK(texture.owns_pixels == 0);
        int touched = 0;
        for (const auto& call : calls.subspan(2, calls.size() - 4)) {
            const auto* args = call.arguments;
            OA_CHECK(args[0].buffer == layer_texture_device);
            switch (call.called) {
            case layer_texture_calls_touch:
                ++touched;
                OA_CHECK(layer.resource == args[1].offset);
                break;
            case layer_texture_calls_ramp:
                OA_CHECK(layer.resource == args[1].offset && texture.palette == args[2].offset);
                break;
            case layer_texture_calls_drop:
                OA_CHECK(
                    args[1].buffer == layer_texture_layer &&
                    args[1].offset == offsetof(KingdomsModelLayer, resource)
                );
                break;
            case layer_texture_calls_bind:
                OA_CHECK(
                    texture.format == args[1].offset && texture.width == args[2].offset &&
                    texture.height == args[3].offset
                );
                OA_CHECK((texture.indices ? texture.indices : texture.samples) == args[4].offset);
                OA_CHECK(texture.palette == args[5].offset && layer.resource == call.result.offset);
                break;
            default:
                OA_CHECK(false);
            }
        }
        OA_CHECK(screen.counts.changed == changes + touched);
        screen.leave();
        auto handle = layer.resource;
        screen.backend.release_surface(handle);
        OA_CHECK(!handle && !screen.counts.textures && !screen.counts.bytes);
    }
}

// clang-format off
// Reference cases, generated: set rhgwzpytth, 3 cases. Do not edit by hand.
enum IndexedSceneBuffer : int8_t { indexed_scene_device, indexed_scene_holder, indexed_scene_frame, indexed_scene_binding };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IndexedSceneRef {
    int8_t buffer{};
    int64_t offset{};
};
struct IndexedSceneCase {
    const char* name{};
    IndexedSceneRef pic{};
    int32_t x{};
    int32_t y{};
    int32_t shadow{};
    int32_t fade{};
    int32_t alpha{};
    uint16_t frame_w{};
    uint16_t frame_h{};
    int16_t frame_dx{};
    int16_t frame_dy{};
    uint8_t frame_encoding{};
    uint8_t frame_count{};
    uint8_t frame_mode{};
    IndexedSceneRef frame_binding{};
    IndexedSceneRef frame_list{};
    uint32_t binding_handle{};
    int32_t binding_w{};
    int32_t binding_h{};
    IndexedSceneRef binding_source{};
    /// Index into indexed_scene_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr IndexedSceneCase indexed_scene_cases[] = {
    {"plain", {indexed_scene_frame, 0}, 5, 3, 0, 0, 128, 4u, 2u, 1, -1, 3u, 0u, 0u, {indexed_scene_binding, 0}, {-1, 0}, 1u, 4, 2, {-1, 0}, 0, 7},
    {"shadow", {indexed_scene_frame, 0}, 5, 3, 1, 0, 128, 4u, 2u, 1, -1, 3u, 0u, 0u, {indexed_scene_binding, 0}, {-1, 0}, 1u, 4, 2, {-1, 0}, 7, 7},
    {"fade", {indexed_scene_frame, 0}, 5, 3, 0, 1, 128, 4u, 2u, 1, -1, 3u, 0u, 0u, {indexed_scene_binding, 0}, {-1, 0}, 1u, 4, 2, {-1, 0}, 14, 7},
};
enum IndexedSceneCalled : uint8_t { indexed_scene_calls_holder, indexed_scene_calls_enter, indexed_scene_calls_state, indexed_scene_calls_leave, indexed_scene_calls_sprite };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct IndexedSceneCall {
    IndexedSceneCalled called{};
    uint8_t argument_count{};
    IndexedSceneRef arguments[3]{};
    IndexedSceneRef result{};
};
inline constexpr IndexedSceneCall indexed_scene_calls[] = {
    {indexed_scene_calls_holder, 0, {}, {indexed_scene_holder, 0}},
    {indexed_scene_calls_enter, 1, {{indexed_scene_holder, 0}}, {indexed_scene_device, 0}},
    {indexed_scene_calls_state, 2, {{indexed_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {indexed_scene_calls_state, 2, {{indexed_scene_device, 0}, {-1, 4}}, {-1, 0}},
    {indexed_scene_calls_sprite, 3, {{indexed_scene_device, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {indexed_scene_calls_holder, 0, {}, {indexed_scene_holder, 0}},
    {indexed_scene_calls_leave, 1, {{indexed_scene_holder, 0}}, {-1, 0}},
    {indexed_scene_calls_holder, 0, {}, {indexed_scene_holder, 0}},
    {indexed_scene_calls_enter, 1, {{indexed_scene_holder, 0}}, {indexed_scene_device, 0}},
    {indexed_scene_calls_state, 2, {{indexed_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {indexed_scene_calls_state, 2, {{indexed_scene_device, 0}, {-1, 5}}, {-1, 0}},
    {indexed_scene_calls_sprite, 3, {{indexed_scene_device, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {indexed_scene_calls_holder, 0, {}, {indexed_scene_holder, 0}},
    {indexed_scene_calls_leave, 1, {{indexed_scene_holder, 0}}, {-1, 0}},
    {indexed_scene_calls_holder, 0, {}, {indexed_scene_holder, 0}},
    {indexed_scene_calls_enter, 1, {{indexed_scene_holder, 0}}, {indexed_scene_device, 0}},
    {indexed_scene_calls_state, 2, {{indexed_scene_device, 0}, {-1, 8}}, {-1, 0}},
    {indexed_scene_calls_state, 2, {{indexed_scene_device, 0}, {-1, 6}}, {-1, 0}},
    {indexed_scene_calls_sprite, 3, {{indexed_scene_device, 0}, {-1, 1}, {-2, 0}}, {-1, 0}},
    {indexed_scene_calls_holder, 0, {}, {indexed_scene_holder, 0}},
    {indexed_scene_calls_leave, 1, {{indexed_scene_holder, 0}}, {-1, 0}},
};
// End of reference cases rhgwzpytth.
// clang-format on

/// The covered black, hole and covered key share one compressed row.
oa::formats::gaf::Frame indexed_frame(const IndexedSceneCase& c) {
    oa::formats::gaf::Frame cel{};
    cel.width = c.frame_w;
    cel.height = c.frame_h;
    cel.origin_x = c.frame_dx;
    cel.origin_y = c.frame_dy;
    cel.pixel_format = oa::formats::gaf::PixelFormat::index8_rows;
    cel.transparency_index = 1;
    cel.pixels = {0, 1, 1, 2, 1, 1, 2, 0};
    cel.coverage = {1, 0, 1, 1, 0, 0, 1, 1};
    return cel;
}

/// Check the recorded scene submission and the coverage of its decoded material.
void check_indexed_scene() {
    using namespace oa::kingdoms;
    std::array<uint16_t, 256> ramp{};
    ramp[1] = 0x4210;
    ramp[2] = 0x7fff;
    for (const auto& c : indexed_scene_cases) {
        app::MatchRadar pictures;
        auto cel = indexed_frame(c);
        app::MatchSoftware screen(12, 8, pictures.access());
        const auto& picture = screen.bind_indexed(cel, ramp.data());
        OA_CHECK(picture.encoding == c.frame_encoding);
        OA_CHECK(&screen.bind_indexed(cel, ramp.data()) == &picture);
        OA_CHECK(screen.counts.textures == 1);
        const auto& binding = screen.animations.at(&cel).binding;
        OA_CHECK(binding.width == c.binding_w && binding.height == c.binding_h);
        OA_CHECK(binding.handle == c.binding_handle && !binding.source);
        screen.record.sample_key = 0x2222;
        screen.begin_picture();
        screen.draw_animation(
            cel,
            {c.x, c.y},
            static_cast<uint8_t>(c.shadow),
            c.fade,
            static_cast<uint32_t>(c.alpha),
            0
        );
        OA_CHECK(screen.record.sample_key == 0x2222);
        const auto calls = std::span{indexed_scene_calls}.subspan(c.first_call, c.call_count);
        OA_CHECK(
            calls.size() == 7 && calls[0].called == indexed_scene_calls_holder &&
            calls[1].called == indexed_scene_calls_enter &&
            calls[2].called == indexed_scene_calls_state &&
            calls[3].called == indexed_scene_calls_state &&
            calls[4].called == indexed_scene_calls_sprite &&
            calls[5].called == indexed_scene_calls_holder &&
            calls[6].called == indexed_scene_calls_leave
        );
        OA_CHECK(!screen.holder.use_count && !screen.holder.flag);
        OA_CHECK(screen.world.size() == 1);
        if (screen.world.size() != 1)
            continue;
        const auto& command = screen.world.front();
        OA_CHECK(command.texture == calls[4].arguments[1].offset);
        OA_CHECK(command.keyed == (calls[2].arguments[1].offset == 8));
        OA_CHECK(command.blend == (calls[3].arguments[1].offset != 4));
        OA_CHECK(command.upright == (calls[3].arguments[1].offset == 4));
        OA_CHECK(command.weighted == (calls[3].arguments[1].offset == 6));
        screen.record.sample_key = command.sample_key;
        std::fill_n(screen.frame.pixels(), screen.frame.pixel_count(), uint16_t{0x2222});
        screen.backend.blit_sprite(screen.texture(command.texture), command.vertices);
        if (!command.blend) {
            const auto* start = screen.frame.pixels() + (c.y - c.frame_dy) * screen.frame.stride() +
                                c.x - c.frame_dx;
            OA_CHECK(
                start[0] == ramp[0] && start[1] == 0x2222 && start[2] == ramp[1] &&
                start[3] == ramp[2]
            );
            oa::formats::gaf::Frame composite{};
            composite.layers = {cel, cel};
            composite.layer_count = 2;
            composite.layers.back().special_render_flag = 1;
            screen.begin_picture();
            screen.draw_animation(composite, {c.x, c.y}, 0, 0, 0, 0, ramp.data());
            OA_CHECK(screen.world.size() == composite.layer_count);
            // Only the keyed body rises with the camera. The special layer
            // stays blended into the ground in its original draw order.
            OA_CHECK(screen.world.front().upright && !screen.world.back().upright);
            OA_CHECK(screen.world.front().foot == c.y && screen.world.front().elevation == 0);
            OA_CHECK(!screen.world.front().blend && screen.world.back().blend);
            OA_CHECK(screen.world.front().texture != screen.world.back().texture);
            OA_CHECK(!screen.holder.use_count && !screen.holder.flag);
        }
    }
}

/// Recombine a standing material at the classic angle. Both the alpha mask
/// and the graded pixels must agree with a direct scene draw before projection.
void check_standing(
    oa::kingdoms::app::MatchSoftware& display, oa::kingdoms::ui::hud::BattleView& view
) {
    using namespace oa::kingdoms;
    const auto& c = indexed_scene_cases[0];
    oa::formats::gaf::Sequence sequence{};
    sequence.frames.push_back(indexed_frame(c));
    std::array<uint16_t, 256> ramp{};
    ramp[1] = 0x4210;
    ramp[2] = 0x7fff;
    display.backend.fast_fill = true;
    display.begin_picture();
    sim::map::map_draw_terrain(
        view.game,
        view.plots,
        view.texels,
        view.tiles,
        view.wave_a,
        view.wave_b,
        view.waves,
        view.terrain_x,
        view.terrain_y,
        view.terrain
    );
    // A single construction sparkle in front of its owner. The two passes
    // share the list, and only the front pass should submit the picture.
    namespace fx = present::effects;
    fx::EnergyEmitter emitter{};
    emitter.head = 1;
    fx::EnergyNode nodes[2]{};
    nodes[0].next = 1 + sizeof(fx::EnergyNode);
    nodes[1].next = 1;
    nodes[1].particle.owner = 1;
    nodes[1].particle.cursor.sequence = 1;
    nodes[1].particle.position = {0, 2 << 16, 1 << 16};
    KingdomsUnit units[1]{};
    units[0].pos_x = 5 << 16;
    units[0].pos_y = 6 << 16;
    units[0].pos_z = 6 << 16;

    struct Pictures {
        app::MatchSoftware& display;
        const oa::formats::gaf::Sequence& frames;
        const uint16_t* ramp;
    } pictures{display, sequence, ramp.data()};

    uint32_t random{};
    fx::EnergyStore store{{1, nodes}, 0, {1, units}, random, {}};
    store.pictures.context = &pictures;
    store.pictures.sequence = [](void* ctx, oa_ref32 ref) -> const oa::formats::gaf::Sequence& {
        OA_CHECK(ref == 1);
        return static_cast<Pictures*>(ctx)->frames;
    };
    store.pictures.standing =
        [](void* ctx, const oa::formats::gaf::Frame* frame, int32_t x, int32_t y, int32_t height) {
            auto& target = *static_cast<Pictures*>(ctx);
            target.display.draw_animation(*frame, {x, y}, 0, 0, 0, height, target.ramp);
        };
    fx::render_draw_energy_behind(emitter, store, view.game, display.drawing());
    OA_CHECK(display.world.size() == display.terrain_end);
    fx::render_draw_energy_in_front(emitter, store, view.game, display.drawing());
    OA_CHECK(display.world.size() == display.terrain_end + 1);
    if (display.world.size() != display.terrain_end + 1)
        return;
    const auto& body = display.world.back();
    OA_CHECK(body.upright && body.foot == c.y && body.elevation == 8);
    auto cell = body.vertices;
    cell[0].colour = cell[3].colour = 0;
    cell[1].colour = cell[2].colour = 0xff000000u;
    display.backend.set_state(6);
    display.submit(0, cell, true);
    app::GroundPicture picture{};
    bool hidden = false;
    picture.presenter.context = &hidden;
    picture.presenter.draw = [](void* context,
                                const oa::app::GroundView& ground,
                                std::span<uint32_t> pixels,
                                std::ostream&) {
        ground.software(ground.context, pixels);
        std::vector<uint32_t> page(pixels.size());
        std::vector<oa::app::GroundMaterial> sprites;
        ground.finish(ground.context, page, {.standing = &sprites});
        if (*static_cast<bool*>(context)) {
            OA_CHECK(sprites.empty());
            return;
        }
        OA_CHECK(sprites.size() == 1);
        if (sprites.size() != 1)
            return;
        const auto& sprite = sprites.front();
        OA_CHECK(sprite.elevation == 8 && sprite.foot == indexed_scene_cases[0].y);
        OA_CHECK(sprite.pixels.size() == 8);
        if (sprite.pixels.size() != 8)
            return;
        OA_CHECK(sprite.pixels[0] == 0xff000000u && !sprite.pixels[1]);
        OA_CHECK(sprite.pixels[3] > 0xff000000u && sprite.pixels[3] < 0xffffffffu);
        for (uint32_t y = 0; y < sprite.height; ++y)
            for (uint32_t x = 0; x < sprite.width; ++x) {
                const auto sample = sprite.pixels[y * sprite.width + x];
                if (sample)
                    OA_CHECK(
                        sample ==
                        pixels[(sprite.top + y) * ground.window->screen_width + sprite.left + x]
                    );
            }
    };
    std::ostringstream report;
    oa::formats::tnt::KingdomsMap map{};
    display.present(picture, view, map, report);
    hidden = true;
    display.backend.set_state(4);
    display.submit(0, cell, true);
    display.present(picture, view, map, report);
    display.recording = false;
}

void check_uploads() {
    using namespace oa::kingdoms;
    for (const auto& c : upload_frame_cases) {
        app::MatchRadar pictures;
        oa::formats::gaf::Sequence sequence{};
        auto& frame = sequence.frames.emplace_back();
        frame.width = c.frames_width0;
        frame.height = c.frames_height0;
        frame.pixels.assign(c.pixels_bytes_in, c.pixels_bytes_in + frame.width * frame.height * 2);
        app::MatchSoftware screen(24, 24, pictures.access());
        const auto calls = std::span{upload_frame_calls}.subspan(c.first_call, c.call_count);
        const auto& mode = calls[2];
        const auto& allocation = calls[5];
        const auto& upload = calls[6];
        OA_CHECK(mode.called == upload_frame_calls_supports);
        OA_CHECK(allocation.called == upload_frame_calls_texture);
        OA_CHECK(upload.called == upload_frame_calls_surface);
        present::core::PictureTexture expected{};
        auto bytes = std::as_writable_bytes(std::span{&expected, 1});
        OA_CHECK(static_cast<int64_t>(bytes.size()) == allocation.arguments[0].offset);
        std::array<uint8_t, 32> scratch{};
        present::core::Picture header{};
        auto fields = std::as_writable_bytes(std::span{&header, 1});
        for (const auto& change :
             std::span{upload_frame_changes}.subspan(c.first_change, c.change_count)) {
            if (change.buffer == upload_frame_textures)
                bytes[change.offset] = std::byte{change.value};
            if (change.buffer == upload_frame_temporary)
                scratch[change.offset] = change.value;
            if (change.buffer == upload_frame_frames)
                fields[change.offset] = std::byte{change.value};
        }
        screen.upload_animation(sequence, mode.result.offset != 0);
        const auto& loaded = screen.animations.at(&frame);
        OA_CHECK(std::memcmp(&loaded.binding, &expected, sizeof expected) == 0);
        OA_CHECK(loaded.picture.encoding == header.encoding);
        OA_CHECK(loaded.picture.after_child_draw_mode != 0);
        OA_CHECK(
            std::equal(screen.upload_pixels.begin(), screen.upload_pixels.end(), scratch.begin())
        );
        const auto& texture = screen.texture(loaded.binding.handle);
        OA_CHECK(texture.format == upload.arguments[1].offset);
        OA_CHECK(texture.width == upload.arguments[2].offset);
        OA_CHECK(texture.height == upload.arguments[3].offset);
        OA_CHECK(texture.palette == upload.arguments[6].offset);
        screen.upload_animation(sequence, mode.result.offset != 0);
        OA_CHECK(screen.counts.textures == 1);
        if (!mode.result.offset)
            screen.draw_animation(frame, {3, 4}, 0, 0, 0);
        OA_CHECK(screen.holder.use_count == 0 && !screen.holder.flag);
    }
}

void check_holder(oa::kingdoms::app::MatchSoftware& display) {
    auto check = [&](const auto& c, const auto& changes, const auto& calls, auto id) {
        oa::kingdoms::KingdomsDrawHolder expected{c.holder_flag, c.holder_uses, c.holder_device};
        display.holder = expected;
        auto bytes = std::as_writable_bytes(std::span{&expected, 1});
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = changes[c.first_change + i];
            OA_CHECK(change.buffer == c.self.buffer);
            bytes[change.offset] = std::byte{change.value};
        }
        OA_CHECK(c.call_count == 1 && calls[c.first_call].called == id);
        if constexpr (requires { c.result; }) {
            const auto device = display.acquire();
            OA_CHECK(device == c.result);
            display.access.unlock();
        } else {
            display.access.lock();
            display.leave();
        }
        OA_CHECK(display.holder.flag == expected.flag);
        OA_CHECK(display.holder.use_count == expected.use_count);
        OA_CHECK(display.holder.backend == expected.backend);
    };
    for (const auto& c : display_take_cases)
        check(c, display_take_changes, display_take_calls, display_take_calls_mutex);
    for (const auto& c : display_drop_cases)
        check(c, display_drop_changes, display_drop_calls, display_drop_calls_mutex);
}
} // namespace

int main() {
    check_model_layers();
    check_uploads();
    check_indexed_scene();
    using namespace oa::kingdoms;
    app::MatchRadar radar;
    auto pixels = radar.access();
    app::MatchSoftware display(36, 32, pixels);
    std::array<uint8_t, 32 * 32> indices{};
    indices.fill(1);
    indices[1] = 2;
    indices.back() = 3;
    std::array<uint16_t, 256> ramp{};
    ramp[1] = 0x1234;
    ramp[2] = 0x3210;
    ramp[3] = 0x4321;
    auto handle = display.backend.track_create(
        1,
        32,
        32,
        pixels.refer(pixels.context, indices.data()),
        0,
        pixels.refer(pixels.context, ramp.data())
    );
    OA_CHECK(handle != 0);
    indices.fill(0);
    std::array<KingdomsTerrainTile, 1> tiles{{{0, 0, 0, 32, 32, handle}}};
    std::vector<sim::map::MapPlot> plots(4);
    std::vector<uint16_t> sight(1);
    app::MatchTerrain map{plots, sight};
    map.texels.resize(1);
    map.sort_units.resize(1);
    map.sort_indices.resize(1);
    map.sort_counts.resize(1);
    auto game = std::make_unique<KingdomsGame>();
    game->map_x = std::bit_cast<float>(int32_t{32});
    game->map_y = std::bit_cast<float>(int32_t{32});
    game->map_tiles_x = 2;
    game->map_tiles_y = 2;
    game->sort_columns = 1;
    game->sort_rows = 1;
    game->sort_unit_list = 1;
    ui::hud::BattleView view{*game};
    std::array<uint16_t, 1> ids{9};
    display.bind_input(view);
    display.bind_view(view, map, tiles, ids, {2, 0, 33, 31});
    OA_CHECK(view.hot_ids.data() == ids.data() && view.rows.units.data() == map.sort_units.data());
    OA_CHECK(view.rows.heads.data() == map.sort_indices.data());
    OA_CHECK(view.rows.counts.data() == map.sort_counts.data());
    OA_CHECK(view.sight.words.data() == sight.data());
    OA_CHECK(view.sight.frame.origin_x == 2 && view.sight.frame.origin_y == 0);
    OA_CHECK(view.wave_a.data() == map.wave_rates.data());
    OA_CHECK(view.wave_b.data() == map.wave_phases.data());
    const auto& h = view.hooks;
    const auto holder = h.holder(h.context);
    const auto device = h.acquire(h.context, holder);
    OA_CHECK(holder == 1 && device == 1);
    h.clip(h.context, device, {3, 0, 34, 32});
    view.waves.detail = 1;
    sim::map::map_draw_terrain(
        *game,
        view.plots,
        view.texels,
        view.tiles,
        view.wave_a,
        view.wave_b,
        view.waves,
        view.terrain_x,
        view.terrain_y,
        view.terrain
    );
    OA_CHECK(display.holder.use_count == 1 && display.holder.flag == 1);
    OA_CHECK(display.frame.pixels()[2] == 0);
    OA_CHECK(display.frame.pixels()[3] == 0x3210);
    OA_CHECK(display.frame.pixels()[4] == 0x1234);
    OA_CHECK(display.frame.pixels()[31 * 36 + 33] == 0x4321);
    OA_CHECK(display.frame.pixels()[31 * 36 + 34] == 0);
    h.pass(h.context, device, 9);
    h.state(h.context, device, 8);
    OA_CHECK(display.record.index_key == 9 && display.record.key_enabled != 0);
    h.reset(h.context, device);
    OA_CHECK(display.frame.clip_left() == 0 && display.frame.clip_right() == 36);
    ui::hud::Radar panel{};
    panel.blink.panel = {5, 5, 4, 4, 5, 5, 4, 4, 4, 4, 0, 0, 4, 4, 6, 6, 1, 1};
    std::array<uint8_t, 16> base{};
    std::array<uint8_t, 16> markers{};
    base.fill(2);
    markers.fill(9);
    markers.back() = 3;
    auto layer = [&](const auto& plane) {
        return display.backend.bind_surface(
            1,
            4,
            4,
            pixels.refer(pixels.context, plane.data()),
            pixels.refer(pixels.context, ramp.data())
        );
    };
    panel.mapped_texture = layer(base);
    panel.final_texture = layer(markers);
    display.bind_radar(view, panel);
    OA_CHECK(&h.cursor(h.context) == &panel);
    h.frame(h.context, h.cursor(h.context));
    OA_CHECK(display.counts.textures == 3);
    OA_CHECK(display.holder.use_count == 1 && display.holder.flag == 1);
    OA_CHECK(display.frame.pixels()[4 * 36 + 4] == 0x8842);
    OA_CHECK(display.frame.pixels()[5 * 36 + 5] == 0x3210);
    OA_CHECK(display.frame.pixels()[8 * 36 + 8] == 0x4321);
    OA_CHECK(display.frame.pixels()[6 * 36 + 6] == 0xffe0);
    OA_CHECK(display.frame.pixels()[10 * 36 + 10] == 0x1234);
    const auto band = app::selection_drawing(view);
    for (const auto& row : playfield_contains_cases) {
        const present::core::PictureRect box{
            row.rect_left, row.rect_top, row.rect_right, row.rect_bottom
        };
        OA_CHECK(band.inside(band.context, box, row.x, row.y) == row.result);
    }
    OA_CHECK(band.acquire(band.context) == device);
    OA_CHECK(display.holder.use_count == 2);
    OA_CHECK(&band.radar(band.context).map == &panel);
    OA_CHECK(band.radar(band.context).scaled == 0);
    panel.expanded = 1;
    OA_CHECK(band.radar(band.context).scaled == 1);
    band.release(band.context);
    OA_CHECK(display.holder.use_count == 1);
    auto mapped = panel.mapped_texture;
    auto final = panel.final_texture;
    display.backend.release_surface(mapped);
    display.backend.release_surface(final);
    panel.mapped_texture = mapped;
    panel.final_texture = final;
    OA_CHECK(panel.mapped_texture == 0 && panel.final_texture == 0);
    // The rectangle arguments live on the reference stack. These are their logged bytes.
    using namespace present::core;
    constexpr PictureRect boxes[] = {{5, 7, 11, 13}, {28, 22, 34, 28}, {-2, 0, 4, 6}};
    size_t box = 0;
    std::array<uint16_t, 36 * 32> actual{};
    auto* frame = display.frame.pixels();
    for (const auto& c : frame_drag_cases) {
        display.drag = {{c.drag_x, c.drag_y}, {c.drag_end_x, c.drag_end_y}, {}, c.drag_down};
        std::fill_n(frame, actual.size(), 0);
        const auto textures = display.counts.textures;
        h.input(h.context, game->input_block);
        OA_CHECK(display.holder.use_count == 1 && display.holder.flag == 1);
        OA_CHECK(textures == display.counts.textures);
        std::copy_n(frame, actual.size(), actual.begin());
        std::fill_n(frame, actual.size(), 0);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = frame_drag_calls[c.first_call + i];
            const auto* args = call.arguments;
            if (call.called == frame_drag_calls_solid) {
                ui_hud_draw_cell_quad(
                    display.drawing(), boxes[box++], static_cast<uint32_t>(args[1].offset)
                );
            } else {
                render_draw_marker_line(
                    display.drawing(),
                    {static_cast<int32_t>(args[0].offset), static_cast<int32_t>(args[1].offset)},
                    {static_cast<int32_t>(args[2].offset), static_cast<int32_t>(args[3].offset)},
                    static_cast<uint32_t>(args[4].offset)
                );
            }
        }
        OA_CHECK(std::equal(actual.begin(), actual.end(), frame));
        OA_CHECK(std::ranges::any_of(actual, [](uint16_t pixel) {
                     return pixel != 0;
                 }) == (c.call_count != 0));
    }
    OA_CHECK(box == std::size(boxes));
    h.release(h.context, holder);
    OA_CHECK(display.holder.use_count == 0 && display.holder.flag == 0);
    check_standing(display, view);
    display.backend.release_surface(handle);
    OA_CHECK(handle == 0);
    check_holder(display);
    return oa::test::check_exit_status();
}
