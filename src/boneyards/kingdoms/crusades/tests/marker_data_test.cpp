// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The fire cadence, the small map's busiest contests and the colours of
// clipped markers against recorded cases.
#include "oa/base/rand15.hpp"
#include "oa/boneyards/kingdoms_crusades.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace recorded {

// clang-format off
// Reference cases, generated: set jxpntksrgg, 2 cases. Do not edit by hand.
enum FireStepBuffer : int8_t { fire_step_source, fire_step_parcel, fire_step_random_stream };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FireStepRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FireStepCase {
    const char* name{};
    FireStepRef bag{};
    uint32_t append{};
    uint32_t random_stream_seed{};
    /// Index into fire_step_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fire_step_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FireStepCase fire_step_cases[] = {
    {"seeded parcel", {fire_step_source, 0}, 1u, 12345u, 0, 5, 0, 33},
    {"slowest fire", {fire_step_source, 0}, 1u, 30091u, 5, 5, 33, 33},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FireStepChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FireStepChange fire_step_changes[] = {
    {fire_step_parcel, 37, 0x38},
    {fire_step_parcel, 53, 0x38},
    {fire_step_parcel, 81, 0x01},
    {fire_step_parcel, 85, 0x3f},
    {fire_step_parcel, 86, 0x07},
    {fire_step_parcel, 37, 0x38},
    {fire_step_parcel, 53, 0x38},
    {fire_step_parcel, 81, 0x01},
    {fire_step_parcel, 85, 0x3f},
    {fire_step_parcel, 86, 0x0f},
};
enum FireStepCalled : uint8_t { fire_step_calls_reset, fire_step_calls_set_text, fire_step_calls_text_field, fire_step_calls_number_field, fire_step_calls_compare, fire_step_calls_thread_data, fire_step_calls_parcel, fire_step_calls_section, fire_step_calls_parts, fire_step_calls_append_parcel };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FireStepCall {
    FireStepCalled called{};
    uint8_t argument_count{};
    FireStepRef arguments[5]{};
    FireStepRef result{};
};
inline constexpr FireStepCall fire_step_calls[] = {
    {fire_step_calls_reset, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_set_text, 3, {{-2, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {fire_step_calls_text_field, 3, {{fire_step_source, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_compare, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-3, 0}, {-1, 6}}, {-1, 0}},
    {fire_step_calls_reset, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_set_text, 3, {{-2, 0}, {-3, 0}, {-1, 9}}, {-1, 0}},
    {fire_step_calls_text_field, 3, {{fire_step_source, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_number_field, 3, {{fire_step_source, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_reset, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_set_text, 3, {{-2, 0}, {-3, 0}, {-1, 11}}, {-1, 0}},
    {fire_step_calls_text_field, 3, {{fire_step_source, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_reset, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_set_text, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_text_field, 3, {{fire_step_source, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_number_field, 3, {{fire_step_source, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_number_field, 3, {{fire_step_source, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_number_field, 3, {{fire_step_source, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_number_field, 3, {{fire_step_source, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_thread_data, 0, {}, {fire_step_random_stream, 0}},
    {fire_step_calls_parcel, 1, {{-1, 515}}, {fire_step_parcel, 0}},
    {fire_step_calls_reset, 2, {{fire_step_parcel, 37}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_section, 1, {{fire_step_parcel, 106}}, {-1, 0}},
    {fire_step_calls_parts, 1, {{fire_step_parcel, 233}}, {-1, 0}},
    {fire_step_calls_set_text, 3, {{fire_step_parcel, 37}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_set_text, 3, {{fire_step_parcel, 53}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_set_text, 3, {{fire_step_parcel, 467}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_set_text, 3, {{fire_step_parcel, 483}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_set_text, 3, {{fire_step_parcel, 499}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_append_parcel, 3, {{-3, 0}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_reset, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {fire_step_calls_reset, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {fire_step_calls_reset, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {fire_step_calls_reset, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {fire_step_calls_reset, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_set_text, 3, {{-2, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {fire_step_calls_text_field, 3, {{fire_step_source, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_compare, 5, {{-2, 0}, {-1, 0}, {-1, 0}, {-3, 0}, {-1, 6}}, {-1, 0}},
    {fire_step_calls_reset, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_set_text, 3, {{-2, 0}, {-3, 0}, {-1, 9}}, {-1, 0}},
    {fire_step_calls_text_field, 3, {{fire_step_source, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_number_field, 3, {{fire_step_source, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_reset, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_set_text, 3, {{-2, 0}, {-3, 0}, {-1, 11}}, {-1, 0}},
    {fire_step_calls_text_field, 3, {{fire_step_source, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_reset, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_set_text, 3, {{-2, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_text_field, 3, {{fire_step_source, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_number_field, 3, {{fire_step_source, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_number_field, 3, {{fire_step_source, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_number_field, 3, {{fire_step_source, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_number_field, 3, {{fire_step_source, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_thread_data, 0, {}, {fire_step_random_stream, 0}},
    {fire_step_calls_parcel, 1, {{-1, 515}}, {fire_step_parcel, 0}},
    {fire_step_calls_reset, 2, {{fire_step_parcel, 37}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_section, 1, {{fire_step_parcel, 106}}, {-1, 0}},
    {fire_step_calls_parts, 1, {{fire_step_parcel, 233}}, {-1, 0}},
    {fire_step_calls_set_text, 3, {{fire_step_parcel, 37}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_set_text, 3, {{fire_step_parcel, 53}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_set_text, 3, {{fire_step_parcel, 467}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_set_text, 3, {{fire_step_parcel, 483}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_set_text, 3, {{fire_step_parcel, 499}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {fire_step_calls_append_parcel, 3, {{-3, 0}, {-1, 0}, {-2, 0}}, {-1, 0}},
    {fire_step_calls_reset, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {fire_step_calls_reset, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {fire_step_calls_reset, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {fire_step_calls_reset, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases jxpntksrgg.
// Reference cases, generated: set mhghjzhygm, 4 cases. Do not edit by hand.
enum MiniFiresBuffer : int8_t { mini_fires_list, mini_fires_territories, mini_fires_state, mini_fires_result, mini_fires_answer, mini_fires_pairs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MiniFiresRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MiniFiresCase {
    const char* name{};
    MiniFiresRef text{};
    uint16_t answer_bytes_sent[20]{};
    MiniFiresRef list_first{};
    MiniFiresRef list_end{};
    MiniFiresRef console{};
    /// Index into mini_fires_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mini_fires_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MiniFiresCase mini_fires_cases[] = {
    {"long tie", {mini_fires_answer, 0}, {1u, 17u, 129u, 97u, 177u, 129u, 113u, 97u, 129u, 65u, 145u, 17u, 129u, 113u, 81u, 193u, 65u, 49u, 129u, 145u}, {mini_fires_list, 0}, {mini_fires_list, 80}, {mini_fires_state, 0}, 0, 5, 0, 13},
    {"short tie", {mini_fires_answer, 0}, {1u, 17u, 129u, 97u, 177u, 129u, 113u, 97u, 129u, 65u, 145u, 17u, 129u, 113u, 81u, 193u, 145u, 1u, 1u, 1u}, {mini_fires_list, 0}, {mini_fires_list, 80}, {mini_fires_state, 0}, 5, 5, 13, 11},
    {"fewer than five", {mini_fires_answer, 0}, {209u, 1u, 1u, 193u, 17u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {mini_fires_list, 0}, {mini_fires_list, 80}, {mini_fires_state, 0}, 10, 3, 24, 8},
    {"no fires", {mini_fires_answer, 0}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {mini_fires_list, 0}, {mini_fires_list, 80}, {mini_fires_state, 0}, 13, 0, 32, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MiniFiresChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MiniFiresChange mini_fires_changes[] = {
    {mini_fires_result, 0, 0x0f},
    {mini_fires_result, 4, 0x04},
    {mini_fires_result, 8, 0x13},
    {mini_fires_result, 12, 0x0a},
    {mini_fires_result, 16, 0x05},
    {mini_fires_result, 0, 0x0f},
    {mini_fires_result, 4, 0x04},
    {mini_fires_result, 8, 0x0a},
    {mini_fires_result, 12, 0x10},
    {mini_fires_result, 16, 0x02},
    {mini_fires_result, 0, 0x00},
    {mini_fires_result, 4, 0x03},
    {mini_fires_result, 8, 0x04},
};
enum MiniFiresCalled : uint8_t { mini_fires_calls_new_pairs, mini_fires_calls_release, mini_fires_calls_scale };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MiniFiresCall {
    MiniFiresCalled called{};
    uint8_t argument_count{};
    MiniFiresRef arguments[1]{};
    MiniFiresRef result{};
};
inline constexpr MiniFiresCall mini_fires_calls[] = {
    {mini_fires_calls_new_pairs, 1, {{-1, 8}}, {mini_fires_pairs, 0}},
    {mini_fires_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {mini_fires_calls_new_pairs, 1, {{-1, 16}}, {mini_fires_pairs, 16}},
    {mini_fires_calls_release, 1, {{mini_fires_pairs, 0}}, {-1, 0}},
    {mini_fires_calls_new_pairs, 1, {{-1, 32}}, {mini_fires_pairs, 48}},
    {mini_fires_calls_release, 1, {{mini_fires_pairs, 16}}, {-1, 0}},
    {mini_fires_calls_new_pairs, 1, {{-1, 64}}, {mini_fires_pairs, 112}},
    {mini_fires_calls_release, 1, {{mini_fires_pairs, 48}}, {-1, 0}},
    {mini_fires_calls_new_pairs, 1, {{-1, 128}}, {mini_fires_pairs, 240}},
    {mini_fires_calls_release, 1, {{mini_fires_pairs, 112}}, {-1, 0}},
    {mini_fires_calls_new_pairs, 1, {{-1, 256}}, {mini_fires_pairs, 496}},
    {mini_fires_calls_release, 1, {{mini_fires_pairs, 240}}, {-1, 0}},
    {mini_fires_calls_release, 1, {{mini_fires_pairs, 496}}, {-1, 0}},
    {mini_fires_calls_new_pairs, 1, {{-1, 8}}, {mini_fires_pairs, 0}},
    {mini_fires_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {mini_fires_calls_new_pairs, 1, {{-1, 16}}, {mini_fires_pairs, 16}},
    {mini_fires_calls_release, 1, {{mini_fires_pairs, 0}}, {-1, 0}},
    {mini_fires_calls_new_pairs, 1, {{-1, 32}}, {mini_fires_pairs, 48}},
    {mini_fires_calls_release, 1, {{mini_fires_pairs, 16}}, {-1, 0}},
    {mini_fires_calls_new_pairs, 1, {{-1, 64}}, {mini_fires_pairs, 112}},
    {mini_fires_calls_release, 1, {{mini_fires_pairs, 48}}, {-1, 0}},
    {mini_fires_calls_new_pairs, 1, {{-1, 128}}, {mini_fires_pairs, 240}},
    {mini_fires_calls_release, 1, {{mini_fires_pairs, 112}}, {-1, 0}},
    {mini_fires_calls_release, 1, {{mini_fires_pairs, 240}}, {-1, 0}},
    {mini_fires_calls_scale, 1, {{mini_fires_state, 325}}, {-1, 0}},
    {mini_fires_calls_new_pairs, 1, {{-1, 8}}, {mini_fires_pairs, 0}},
    {mini_fires_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {mini_fires_calls_new_pairs, 1, {{-1, 16}}, {mini_fires_pairs, 16}},
    {mini_fires_calls_release, 1, {{mini_fires_pairs, 0}}, {-1, 0}},
    {mini_fires_calls_new_pairs, 1, {{-1, 32}}, {mini_fires_pairs, 48}},
    {mini_fires_calls_release, 1, {{mini_fires_pairs, 16}}, {-1, 0}},
    {mini_fires_calls_release, 1, {{mini_fires_pairs, 48}}, {-1, 0}},
    {mini_fires_calls_release, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases mhghjzhygm.
// Reference cases, generated: set gjpmxpsymg, 3 cases. Do not edit by hand.
enum MarkerColourBuffer : int8_t { marker_colour_state, marker_colour_input_frame, marker_colour_clip, marker_colour_palette, marker_colour_temporary, marker_colour_pixels, marker_colour_device, marker_colour_left, marker_colour_right, marker_colour_bottom };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MarkerColourRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MarkerColourCase {
    const char* name{};
    MarkerColourRef target{};
    MarkerColourRef picture{};
    MarkerColourRef bounds{};
    uint16_t input_frame_width{};
    uint16_t input_frame_height{};
    int16_t input_frame_origin_x{};
    int16_t input_frame_origin_y{};
    int32_t clip_edges[4]{};
    uint8_t palette_colours[16]{};
    uint8_t pixels_indices[16]{};
    /// Index into marker_colour_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into marker_colour_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MarkerColourCase marker_colour_cases[] = {
    {"across both surfaces", {marker_colour_state, 0}, {marker_colour_input_frame, 0}, {marker_colour_clip, 0}, 4u, 4u, 1, 2, {0, 0, 32, 32}, {0u, 0u, 0u, 0u, 175u, 123u, 67u, 0u, 87u, 46u, 247u, 0u, 34u, 202u, 7u, 0u}, {9u, 1u, 2u, 3u, 2u, 1u, 9u, 3u, 0u, 1u, 2u, 9u, 3u, 2u, 1u, 9u}, 0, 23, 0, 27},
    {"inclusive ends", {marker_colour_state, 0}, {marker_colour_input_frame, 0}, {marker_colour_clip, 0}, 4u, 4u, 2, 1, {14, 16, 15, 17}, {0u, 0u, 0u, 0u, 175u, 123u, 67u, 0u, 87u, 46u, 247u, 0u, 34u, 202u, 7u, 0u}, {9u, 1u, 2u, 3u, 2u, 1u, 9u, 3u, 0u, 1u, 2u, 9u, 3u, 2u, 1u, 9u}, 23, 6, 27, 27},
    {"one pixel", {marker_colour_state, 0}, {marker_colour_input_frame, 0}, {marker_colour_clip, 0}, 4u, 4u, 1, 12, {15, 6, 15, 6}, {0u, 0u, 0u, 0u, 175u, 123u, 67u, 0u, 87u, 46u, 247u, 0u, 34u, 202u, 7u, 0u}, {9u, 1u, 2u, 3u, 2u, 1u, 9u, 3u, 0u, 1u, 2u, 9u, 3u, 2u, 1u, 9u}, 29, 2, 54, 27},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MarkerColourChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MarkerColourChange marker_colour_changes[] = {
    {marker_colour_left, 478, 0xe8},
    {marker_colour_left, 479, 0xd5},
    {marker_colour_left, 508, 0xbe},
    {marker_colour_left, 509, 0xa8},
    {marker_colour_left, 510, 0xe8},
    {marker_colour_left, 511, 0xd5},
    {marker_colour_left, 541, 0x80},
    {marker_colour_left, 542, 0xe8},
    {marker_colour_left, 543, 0xd5},
    {marker_colour_left, 572, 0x20},
    {marker_colour_left, 573, 0x93},
    {marker_colour_left, 574, 0xbe},
    {marker_colour_left, 575, 0xa8},
    {marker_colour_right, 448, 0xbe},
    {marker_colour_right, 449, 0xa8},
    {marker_colour_right, 450, 0x20},
    {marker_colour_right, 451, 0x93},
    {marker_colour_right, 482, 0x20},
    {marker_colour_right, 483, 0x93},
    {marker_colour_right, 512, 0xbe},
    {marker_colour_right, 513, 0xa8},
    {marker_colour_right, 544, 0xe8},
    {marker_colour_right, 545, 0xd5},
    {marker_colour_left, 540, 0xe8},
    {marker_colour_left, 541, 0xd5},
    {marker_colour_left, 572, 0xe8},
    {marker_colour_left, 573, 0xd5},
    {marker_colour_left, 574, 0xbe},
    {marker_colour_left, 575, 0xa8},
    {marker_colour_left, 222, 0xe8},
    {marker_colour_left, 223, 0xd5},
};
enum MarkerColourCalled : uint8_t { marker_colour_calls_frame, marker_colour_calls_colours, marker_colour_calls_dimensions, marker_colour_calls_create, marker_colour_calls_clear, marker_colour_calls_draw, marker_colour_calls_renderer, marker_colour_calls_begin, marker_colour_calls_end_draw, marker_colour_calls_upload, marker_colour_calls_destroy };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MarkerColourCall {
    MarkerColourCalled called{};
    uint8_t argument_count{};
    MarkerColourRef arguments[5]{};
    MarkerColourRef result{};
};
inline constexpr MarkerColourCall marker_colour_calls[] = {
    {marker_colour_calls_frame, 1, {{marker_colour_input_frame, 0}}, {marker_colour_input_frame, 0}},
    {marker_colour_calls_colours, 1, {{marker_colour_input_frame, 0}}, {marker_colour_palette, 0}},
    {marker_colour_calls_dimensions, 4, {{-1, 4}, {-1, 4}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {marker_colour_calls_create, 3, {{-3, 0}, {-1, 4}, {-1, 4}}, {marker_colour_temporary, 0}},
    {marker_colour_calls_clear, 2, {{marker_colour_temporary, 0}, {-1, 9}}, {-1, 0}},
    {marker_colour_calls_draw, 5, {{marker_colour_temporary, 0}, {marker_colour_input_frame, 0}, {-1, 1}, {-1, 2}, {-1, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_begin, 1, {{marker_colour_device, 0}}, {marker_colour_device, 0}},
    {marker_colour_calls_upload, 2, {{marker_colour_device, 0}, {-1, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_end_draw, 1, {{marker_colour_device, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_begin, 1, {{marker_colour_device, 0}}, {marker_colour_device, 0}},
    {marker_colour_calls_upload, 2, {{marker_colour_device, 0}, {-1, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_end_draw, 1, {{marker_colour_device, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_begin, 1, {{marker_colour_device, 0}}, {marker_colour_device, 0}},
    {marker_colour_calls_upload, 2, {{marker_colour_device, 0}, {-1, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_end_draw, 1, {{marker_colour_device, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_begin, 1, {{marker_colour_device, 0}}, {marker_colour_device, 0}},
    {marker_colour_calls_upload, 2, {{marker_colour_device, 0}, {-1, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_end_draw, 1, {{marker_colour_device, 0}}, {-1, 0}},
    {marker_colour_calls_destroy, 1, {{marker_colour_temporary, 0}}, {-1, 0}},
    {marker_colour_calls_frame, 1, {{marker_colour_input_frame, 0}}, {marker_colour_input_frame, 0}},
    {marker_colour_calls_colours, 1, {{marker_colour_input_frame, 0}}, {marker_colour_palette, 0}},
    {marker_colour_calls_dimensions, 4, {{-1, 4}, {-1, 4}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {marker_colour_calls_create, 3, {{-3, 0}, {-1, 4}, {-1, 4}}, {marker_colour_temporary, 0}},
    {marker_colour_calls_clear, 2, {{marker_colour_temporary, 0}, {-1, 9}}, {-1, 0}},
    {marker_colour_calls_draw, 5, {{marker_colour_temporary, 0}, {marker_colour_input_frame, 0}, {-1, 2}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_begin, 1, {{marker_colour_device, 0}}, {marker_colour_device, 0}},
    {marker_colour_calls_upload, 2, {{marker_colour_device, 0}, {-1, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_end_draw, 1, {{marker_colour_device, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_begin, 1, {{marker_colour_device, 0}}, {marker_colour_device, 0}},
    {marker_colour_calls_upload, 2, {{marker_colour_device, 0}, {-1, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_end_draw, 1, {{marker_colour_device, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_begin, 1, {{marker_colour_device, 0}}, {marker_colour_device, 0}},
    {marker_colour_calls_upload, 2, {{marker_colour_device, 0}, {-1, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_end_draw, 1, {{marker_colour_device, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_begin, 1, {{marker_colour_device, 0}}, {marker_colour_device, 0}},
    {marker_colour_calls_upload, 2, {{marker_colour_device, 0}, {-1, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_end_draw, 1, {{marker_colour_device, 0}}, {-1, 0}},
    {marker_colour_calls_destroy, 1, {{marker_colour_temporary, 0}}, {-1, 0}},
    {marker_colour_calls_frame, 1, {{marker_colour_input_frame, 0}}, {marker_colour_input_frame, 0}},
    {marker_colour_calls_colours, 1, {{marker_colour_input_frame, 0}}, {marker_colour_palette, 0}},
    {marker_colour_calls_dimensions, 4, {{-1, 4}, {-1, 4}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {marker_colour_calls_create, 3, {{-3, 0}, {-1, 4}, {-1, 4}}, {marker_colour_temporary, 0}},
    {marker_colour_calls_clear, 2, {{marker_colour_temporary, 0}, {-1, 9}}, {-1, 0}},
    {marker_colour_calls_draw, 5, {{marker_colour_temporary, 0}, {marker_colour_input_frame, 0}, {-1, 1}, {-1, 12}, {-1, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_begin, 1, {{marker_colour_device, 0}}, {marker_colour_device, 0}},
    {marker_colour_calls_upload, 2, {{marker_colour_device, 0}, {-1, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_end_draw, 1, {{marker_colour_device, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_begin, 1, {{marker_colour_device, 0}}, {marker_colour_device, 0}},
    {marker_colour_calls_upload, 2, {{marker_colour_device, 0}, {-1, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_end_draw, 1, {{marker_colour_device, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_begin, 1, {{marker_colour_device, 0}}, {marker_colour_device, 0}},
    {marker_colour_calls_upload, 2, {{marker_colour_device, 0}, {-1, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_end_draw, 1, {{marker_colour_device, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_begin, 1, {{marker_colour_device, 0}}, {marker_colour_device, 0}},
    {marker_colour_calls_upload, 2, {{marker_colour_device, 0}, {-1, 0}}, {-1, 0}},
    {marker_colour_calls_renderer, 0, {}, {marker_colour_device, 0}},
    {marker_colour_calls_end_draw, 1, {{marker_colour_device, 0}}, {-1, 0}},
    {marker_colour_calls_destroy, 1, {{marker_colour_temporary, 0}}, {-1, 0}},
};
// End of reference cases gjpmxpsymg.
// clang-format on

} // namespace recorded

namespace {

using namespace oa::boneyards::kingdoms_crusades;
using namespace recorded;

/// Checks the step chosen at the first parcel, including the highest draw.
void check_fire_step() {
    const auto folder = oa::test::make_scratch_directory("oa-crusades-fire");
    const auto file = folder / "Darien.def";
    std::ofstream(file, std::ios::binary)
        << "{[DarienMap<S:command=world_attribs><I:parcels=1>]}"
           "{[DarienMap<S:command=parcel><S:name=Hill><I:chatareaid=7>]}";
    for (const auto& item : fire_step_cases) {
        oa::base::rand15::rand15_seed(item.random_stream_seed);
        const auto parsed = load_darien_definition(file.string());
        OA_CHECK(parsed.ok && parsed.map.territories.size() == 1);
        if (parsed.map.territories.size() != 1)
            continue;
        const auto first = fire_step_changes + item.first_change;
        const auto last = first + item.change_count;
        const auto step = std::find_if(first, last, [](const auto& change) {
            constexpr uint32_t step_byte = 86;
            return change.buffer == fire_step_parcel && change.offset == step_byte;
        });
        OA_CHECK(step != last && parsed.map.territories.front().fire_step == step->value);
    }
    std::filesystem::remove_all(folder);
}

/// Checks that every update replaces the list. The two longest have a tie
/// across fifth, with 19 and 16 active territories respectively.
void check_mini_fires() {
    CrusadesData data{};
    for (const auto& item : mini_fires_cases) {
        data.map.territories.resize(std::size(item.answer_bytes_sent));
        std::string info;
        for (const uint16_t pair : item.answer_bytes_sent) {
            info.push_back(static_cast<char>(pair & 255));
            info.push_back(static_cast<char>(pair >> 8));
        }
        OA_CHECK(apply_answer(&data, {"terr_activity", {{"info", info}}}));
        // Each recorded slot started at 255. Every filled slot has exactly
        // one changed byte, even for the first territory.
        std::vector<int32_t> indices;
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const auto& change = mini_fires_changes[item.first_change + i];
            OA_CHECK(change.buffer == mini_fires_result && change.offset == i * sizeof(int32_t));
            indices.push_back(change.value);
        }
        OA_CHECK(data.map.mini_fires == indices);
    }
}

/// Joins the recorded 16-column halves and checks the whole marker,
/// including clear pixels and both edges of the visible rectangle.
void check_marker_colour() {
    for (const auto& item : marker_colour_cases) {
        const auto& edges = item.clip_edges;
        const MarkerClip clip{edges[0], edges[1], edges[2], edges[3]};
        const CrestSheet::Frame frame{
            item.input_frame_width,
            item.input_frame_height,
            item.input_frame_origin_x,
            item.input_frame_origin_y,
            {std::begin(item.pixels_indices), std::end(item.pixels_indices)}
        };
        uint8_t palette[256][3]{};
        for (std::size_t i = 0; i < std::size(item.palette_colours) / 4; ++i)
            std::copy_n(item.palette_colours + i * 4, 3, palette[i]);
        ColourPicture picture{32, 32, std::vector<uint16_t>(32 * 32)};
        gui_compose_temp_surface(&picture, frame, palette, 0, 0, 16, clip);

        std::vector<uint16_t> expected(32 * 32);
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const auto& change = marker_colour_changes[item.first_change + i];
            OA_CHECK(change.buffer == marker_colour_left || change.buffer == marker_colour_right);
            const uint32_t pixel = change.offset / 2;
            const uint32_t x = pixel % 16 + (change.buffer == marker_colour_left ? 0u : 16u);
            const uint32_t y = pixel / 16;
            expected.at(y * 32 + x) |=
                static_cast<uint16_t>(change.value << (8 * (change.offset % 2)));
        }
        OA_CHECK(picture.pixels == expected);
    }
}

} // namespace

int main() {
    check_fire_step();
    check_mini_fires();
    check_marker_colour();
    return oa::test::check_exit_status();
}
