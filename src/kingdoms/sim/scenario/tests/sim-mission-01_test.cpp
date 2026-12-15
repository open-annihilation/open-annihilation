// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Campaign fields, mission titles, schema placement and pending operations.
#include "oa/kingdoms/sim/scenario.hpp"
#include "oa/formats/tdf.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

// Reference cases, generated: set pvkqqwtmjg, 2 cases. Do not edit by hand.
enum MissionNameBuffer : int8_t { mission_name_mission };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MissionNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MissionNameCase {
    MissionNameRef mission_ref{};
    int32_t mission_size{};
    int32_t mission_index{};
    uint8_t mission_title{};
    uint8_t mission_kingdom{};
    MissionNameRef result{};
};

inline constexpr MissionNameCase mission_name_cases[] = {
    {{mission_name_mission, 0}, 12345678, 31, 65u, 90u, {mission_name_mission, 3244}},
    {{mission_name_mission, 0}, (-2147483647 - 1), -77, 0u, 0u, {mission_name_mission, 3244}},
};
// End of reference cases pvkqqwtmjg.

// Reference cases, generated: set nkpjmxxgzq, 2 cases. Do not edit by hand.
enum FileSizeBuffer : int8_t { file_size_mission };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FileSizeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FileSizeCase {
    FileSizeRef mission_ref{};
    int32_t mission_size{};
    int32_t mission_index{};
    uint8_t mission_title{};
    uint8_t mission_kingdom{};
    int32_t result{};
};

inline constexpr FileSizeCase file_size_cases[] = {
    {{file_size_mission, 0}, 12345678, 31, 65u, 90u, 31},
    {{file_size_mission, 0}, (-2147483647 - 1), -77, 0u, 0u, -77},
};
// End of reference cases nkpjmxxgzq.

// Reference cases, generated: set tgtzpxpvyj, 2 cases. Do not edit by hand.
enum MissionIndexBuffer : int8_t { mission_index_mission };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MissionIndexRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MissionIndexCase {
    MissionIndexRef mission_ref{};
    int32_t mission_size{};
    int32_t mission_index{};
    uint8_t mission_title{};
    uint8_t mission_kingdom{};
    int32_t result{};
};

inline constexpr MissionIndexCase mission_index_cases[] = {
    {{mission_index_mission, 0}, 12345678, 31, 65u, 90u, 12345678},
    {{mission_index_mission, 0}, (-2147483647 - 1), -77, 0u, 0u, (-2147483647 - 1)},
};
// End of reference cases tgtzpxpvyj.

// Reference cases, generated: set tprvnmvrzp, 5 cases. Do not edit by hand.
enum TitlesBuffer : int8_t { titles_mission, titles_result, titles_names, titles_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TitlesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TitlesCase {
    const char* name{};
    TitlesRef mission_ref{};
    TitlesRef result_ref{};
    uint8_t mission_book{};
    TitlesRef mission_root{};
    TitlesRef mission_selected{};
    TitlesRef result_data{};
    uint32_t language{};
    int32_t result{};
    bool language_written{};
    uint32_t language_after{};
    /// Index into titles_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into titles_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr TitlesCase titles_cases[] = {
    {"no book",
     {titles_mission, 0},
     {titles_result, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     29286u,
     0,
     false,
     0,
     0,
     0,
     0,
     0},
    {"no entries",
     {titles_mission, 0},
     {titles_result, 0},
     65u,
     {titles_text, 0},
     {titles_text, 128},
     {-1, 0},
     29286u,
     0,
     false,
     0,
     0,
     3,
     0,
     1},
    {"two titles",
     {titles_mission, 0},
     {titles_result, 0},
     65u,
     {titles_text, 0},
     {-1, 0},
     {-1, 0},
     29286u,
     2,
     false,
     0,
     3,
     14,
     1,
     9},
    {"line break",
     {titles_mission, 0},
     {titles_result, 0},
     65u,
     {titles_text, 0},
     {-1, 0},
     {-1, 0},
     29286u,
     2,
     false,
     0,
     17,
     14,
     10,
     8},
    {"unnamed",
     {titles_mission, 0},
     {titles_result, 0},
     65u,
     {titles_text, 0},
     {-1, 0},
     {-1, 0},
     29286u,
     1,
     false,
     0,
     31,
     27,
     18,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TitlesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr TitlesChange titles_changes[] = {
    {titles_mission, 2580, 0x00}, {titles_mission, 2581, 0x00}, {titles_mission, 2583, 0x00},
    {titles_mission, 2580, 0x80}, {titles_mission, 2581, 0x24}, {titles_mission, 2583, 0x38},
    {titles_result, 1, 0x20},     {titles_result, 3, 0x38},     {titles_names, 0, 0x52},
    {titles_names, 1, 0x65},      {titles_names, 2, 0x64},      {titles_names, 3, 0x00},
    {titles_names, 4, 0x42},      {titles_names, 5, 0x6c},      {titles_names, 6, 0x75},
    {titles_names, 7, 0x65},      {titles_names, 8, 0x00},      {titles_mission, 2580, 0x80},
    {titles_mission, 2581, 0x24}, {titles_mission, 2583, 0x38}, {titles_result, 1, 0x20},
    {titles_result, 3, 0x38},     {titles_names, 0, 0x4f},      {titles_names, 1, 0x6e},
    {titles_names, 2, 0x65},      {titles_names, 3, 0x0a},      {titles_names, 4, 0x42},
    {titles_names, 5, 0x00},      {titles_names, 6, 0x65},      {titles_names, 7, 0x72},
    {titles_names, 8, 0x00},      {titles_mission, 2580, 0x40}, {titles_mission, 2581, 0x24},
    {titles_mission, 2583, 0x38}, {titles_result, 1, 0x20},     {titles_result, 3, 0x38},
    {titles_names, 0, 0x45},      {titles_names, 1, 0x72},      {titles_names, 2, 0x72},
    {titles_names, 3, 0x6f},      {titles_names, 4, 0x72},      {titles_names, 6, 0x2d},
    {titles_names, 7, 0x2d},      {titles_names, 9, 0x55},      {titles_names, 10, 0x6e},
    {titles_names, 11, 0x6e},     {titles_names, 12, 0x61},     {titles_names, 13, 0x6d},
    {titles_names, 14, 0x65},     {titles_names, 15, 0x64},     {titles_names, 17, 0x4d},
    {titles_names, 18, 0x69},     {titles_names, 19, 0x73},     {titles_names, 20, 0x73},
    {titles_names, 21, 0x69},     {titles_names, 22, 0x6f},     {titles_names, 23, 0x6e},
    {titles_names, 24, 0x00},
};

enum TitlesCalled : uint8_t { titles_calls_reserve, titles_calls_select, titles_calls_value };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TitlesCall {
    TitlesCalled called{};
    uint8_t argument_count{};
    TitlesRef arguments[2]{};
    TitlesRef result{};
};

inline constexpr TitlesCall titles_calls[] = {
    {titles_calls_select, 2, {{titles_text, 0}, {-2, 0}}, {-1, 0}},
    {titles_calls_select, 2, {{titles_text, 0}, {-2, 0}}, {titles_text, 64}},
    {titles_calls_select, 2, {{titles_text, 0}, {-2, 0}}, {titles_text, 128}},
    {titles_calls_select, 2, {{titles_text, 0}, {-2, 0}}, {-1, 0}},
    {titles_calls_reserve, 2, {{-3, 0}, {-1, 512}}, {titles_names, 0}},
    {titles_calls_select, 2, {{titles_text, 0}, {-2, 0}}, {titles_text, 64}},
    {titles_calls_value, 2, {{titles_text, 64}, {-2, 0}}, {titles_text, 0}},
    {titles_calls_select, 2, {{titles_text, 0}, {-2, 0}}, {titles_text, 128}},
    {titles_calls_value, 2, {{titles_text, 128}, {-2, 0}}, {-1, 0}},
    {titles_calls_value, 2, {{titles_text, 128}, {-3, 0}}, {titles_text, 256}},
    {titles_calls_select, 2, {{titles_text, 0}, {-2, 0}}, {titles_text, 64}},
    {titles_calls_select, 2, {{titles_text, 0}, {-2, 0}}, {titles_text, 128}},
    {titles_calls_select, 2, {{titles_text, 0}, {-2, 0}}, {-1, 0}},
    {titles_calls_reserve, 2, {{-3, 0}, {-1, 512}}, {titles_names, 0}},
    {titles_calls_select, 2, {{titles_text, 0}, {-2, 0}}, {titles_text, 64}},
    {titles_calls_value, 2, {{titles_text, 64}, {-2, 0}}, {titles_text, 0}},
    {titles_calls_select, 2, {{titles_text, 0}, {-2, 0}}, {titles_text, 128}},
    {titles_calls_value, 2, {{titles_text, 128}, {-2, 0}}, {titles_text, 256}},
    {titles_calls_select, 2, {{titles_text, 0}, {-2, 0}}, {titles_text, 64}},
    {titles_calls_select, 2, {{titles_text, 0}, {-2, 0}}, {-1, 0}},
    {titles_calls_reserve, 2, {{-3, 0}, {-1, 256}}, {titles_names, 0}},
    {titles_calls_select, 2, {{titles_text, 0}, {-2, 0}}, {titles_text, 64}},
    {titles_calls_value, 2, {{titles_text, 64}, {-2, 0}}, {-1, 0}},
    {titles_calls_value, 2, {{titles_text, 64}, {-3, 0}}, {-1, 0}},
};
// End of reference cases tprvnmvrzp.

// Reference cases, generated: set nqgpptnjnj, 6 cases. Do not edit by hand.
enum PlacementsBuffer : int8_t {
    placements_mission,
    placements_schema,
    placements_doc,
    placements_node,
    placements_text,
    placements_units,
    placements_rules,
    placements_features,
    placements_large
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlacementsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PlacementsCase {
    const char* name{};
    PlacementsRef mission_ref{};
    PlacementsRef schema_ref{};
    PlacementsRef doc_ref{};
    int32_t mission_scale{};
    uint8_t mission_seat{};
    uint32_t prefix_length{};
    uint32_t prefix_ready{};
    bool prefix_length_written{};
    uint32_t prefix_length_after{};
    bool prefix_ready_written{};
    uint32_t prefix_ready_after{};
    /// Index into placements_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into placements_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PlacementsCase placements_cases[] = {
    {"no schema",
     {placements_mission, 0},
     {placements_schema, 0},
     {placements_doc, 0},
     0,
     0u,
     8u,
     1u,
     false,
     0,
     false,
     0,
     0,
     0,
     0,
     2},
    {"empty",
     {placements_mission, 0},
     {placements_schema, 0},
     {placements_doc, 0},
     1,
     0u,
     8u,
     1u,
     false,
     0,
     false,
     0,
     0,
     8,
     2,
     11},
    {"flags",
     {placements_mission, 0},
     {placements_schema, 0},
     {placements_doc, 0},
     1,
     0u,
     8u,
     1u,
     false,
     0,
     false,
     0,
     8,
     16,
     13,
     38},
    {"long name",
     {placements_mission, 0},
     {placements_schema, 0},
     {placements_doc, 0},
     1,
     0u,
     8u,
     1u,
     false,
     0,
     false,
     0,
     24,
     15,
     51,
     34},
    {"scaled",
     {placements_mission, 0},
     {placements_schema, 0},
     {placements_doc, 0},
     16,
     0u,
     8u,
     1u,
     false,
     0,
     false,
     0,
     39,
     62,
     85,
     42},
    {"limits",
     {placements_mission, 0},
     {placements_schema, 0},
     {placements_doc, 0},
     1,
     4u,
     8u,
     1u,
     false,
     0,
     false,
     0,
     101,
     47,
     127,
     144},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PlacementsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PlacementsChange placements_changes[] = {
    {placements_mission, 3538, 0x33}, {placements_mission, 3540, 0x38},
    {placements_mission, 3546, 0xb4}, {placements_mission, 3548, 0x38},
    {placements_mission, 3554, 0xb5}, {placements_mission, 3556, 0x38},
    {placements_doc, 5, 0x21},        {placements_doc, 7, 0x38},
    {placements_mission, 3538, 0x33}, {placements_mission, 3540, 0x38},
    {placements_mission, 3541, 0x01}, {placements_mission, 3546, 0xb4},
    {placements_mission, 3548, 0x38}, {placements_mission, 3549, 0x01},
    {placements_mission, 3554, 0xb5}, {placements_mission, 3556, 0x38},
    {placements_doc, 5, 0x21},        {placements_doc, 7, 0x38},
    {placements_units, 26, 0x64},     {placements_units, 38, 0x01},
    {placements_units, 39, 0xd0},     {placements_rules, 0, 0x01},
    {placements_rules, 8, 0x02},      {placements_rules, 10, 0x03},
    {placements_mission, 3538, 0x33}, {placements_mission, 3540, 0x38},
    {placements_mission, 3541, 0x01}, {placements_mission, 3546, 0xb4},
    {placements_mission, 3548, 0x38}, {placements_mission, 3554, 0xb5},
    {placements_mission, 3556, 0x38}, {placements_doc, 5, 0x21},
    {placements_doc, 7, 0x38},        {placements_units, 0, 0x28},
    {placements_units, 1, 0x33},      {placements_units, 3, 0x38},
    {placements_units, 26, 0x64},     {placements_units, 38, 0x01},
    {placements_units, 8231, 0x00},   {placements_mission, 3417, 0x01},
    {placements_mission, 3418, 0x01}, {placements_mission, 3419, 0x02},
    {placements_mission, 3538, 0x33}, {placements_mission, 3540, 0x38},
    {placements_mission, 3541, 0x01}, {placements_mission, 3546, 0xb4},
    {placements_mission, 3548, 0x38}, {placements_mission, 3549, 0x01},
    {placements_mission, 3554, 0xb5}, {placements_mission, 3556, 0x38},
    {placements_mission, 3557, 0x01}, {placements_doc, 5, 0x21},
    {placements_doc, 7, 0x38},        {placements_units, 0, 0x28},
    {placements_units, 1, 0x33},      {placements_units, 3, 0x38},
    {placements_units, 4, 0x2d},      {placements_units, 5, 0x33},
    {placements_units, 7, 0x38},      {placements_units, 8, 0x32},
    {placements_units, 9, 0x33},      {placements_units, 11, 0x38},
    {placements_units, 14, 0xd0},     {placements_units, 15, 0xff},
    {placements_units, 18, 0x04},     {placements_units, 22, 0x10},
    {placements_units, 25, 0xe0},     {placements_units, 26, 0x4e},
    {placements_units, 28, 0x23},     {placements_units, 30, 0xd1},
    {placements_units, 31, 0x02},     {placements_units, 32, 0x70},
    {placements_units, 33, 0x11},     {placements_units, 34, 0x01},
    {placements_units, 36, 0xf9},     {placements_units, 37, 0xff},
    {placements_units, 38, 0x02},     {placements_units, 39, 0xdd},
    {placements_units, 40, 0x48},     {placements_units, 41, 0x65},
    {placements_units, 42, 0x72},     {placements_units, 43, 0x6f},
    {placements_units, 45, 0x45},     {placements_units, 46, 0x61},
    {placements_units, 47, 0x73},     {placements_units, 48, 0x74},
    {placements_units, 50, 0x48},     {placements_units, 51, 0x6f},
    {placements_units, 52, 0x6c},     {placements_units, 53, 0x64},
    {placements_rules, 0, 0x01},      {placements_rules, 4, 0x03},
    {placements_rules, 8, 0x30},      {placements_rules, 10, 0xb0},
    {placements_rules, 11, 0xff},     {placements_features, 0, 0x54},
    {placements_features, 1, 0x72},   {placements_features, 2, 0x65},
    {placements_features, 3, 0x65},   {placements_features, 128, 0x90},
    {placements_features, 132, 0x70}, {placements_mission, 3513, 0x01},
    {placements_mission, 3514, 0x01}, {placements_mission, 3515, 0x02},
    {placements_mission, 3538, 0x33}, {placements_mission, 3540, 0x38},
    {placements_mission, 3541, 0x05}, {placements_mission, 3546, 0xb4},
    {placements_mission, 3548, 0x38}, {placements_mission, 3549, 0x03},
    {placements_mission, 3554, 0xb5}, {placements_mission, 3556, 0x38},
    {placements_mission, 3557, 0x02}, {placements_doc, 5, 0x21},
    {placements_doc, 7, 0x38},        {placements_units, 26, 0x64},
    {placements_units, 38, 0x01},     {placements_units, 66, 0x64},
    {placements_units, 78, 0x0a},     {placements_units, 79, 0x22},
    {placements_units, 106, 0x64},    {placements_units, 118, 0x0b},
    {placements_units, 146, 0x64},    {placements_units, 158, 0x02},
    {placements_units, 186, 0x64},    {placements_units, 198, 0x01},
    {placements_rules, 0, 0x01},      {placements_rules, 8, 0x04},
    {placements_rules, 10, 0x05},     {placements_rules, 12, 0x01},
    {placements_rules, 16, 0x01},     {placements_rules, 20, 0x06},
    {placements_rules, 22, 0x07},     {placements_rules, 24, 0x00},
    {placements_features, 1, 0x61},   {placements_features, 2, 0x6b},
    {placements_features, 128, 0xff}, {placements_features, 129, 0xff},
    {placements_features, 130, 0xff}, {placements_features, 131, 0xff},
    {placements_features, 132, 0x0a}, {placements_features, 137, 0x69},
    {placements_features, 138, 0x72}, {placements_features, 264, 0x02},
    {placements_features, 268, 0xfd}, {placements_features, 269, 0xff},
    {placements_features, 270, 0xff}, {placements_features, 271, 0xff},
};

enum PlacementsCalled : uint8_t {
    placements_calls_find,
    placements_calls_count,
    placements_calls_child,
    placements_calls_key,
    placements_calls_reserve
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PlacementsCall {
    PlacementsCalled called{};
    uint8_t argument_count{};
    PlacementsRef arguments[2]{};
    PlacementsRef result{};
};

inline constexpr PlacementsCall placements_calls[] = {
    {placements_calls_find, 2, {{-1, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_find, 2, {{placements_node, 0}, {placements_schema, 0}}, {-1, 0}},
    {placements_calls_find, 2, {{-1, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_find,
     2,
     {{placements_node, 0}, {placements_schema, 0}},
     {placements_node, 0}},
    {placements_calls_find, 2, {{placements_node, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_count, 1, {{placements_node, 0}}, {-1, 0}},
    {placements_calls_reserve, 2, {{-3, 0}, {-1, 16384}}, {placements_units, 0}},
    {placements_calls_find, 2, {{placements_node, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_count, 1, {{placements_node, 0}}, {-1, 0}},
    {placements_calls_reserve, 2, {{-3, 0}, {-1, 0}}, {placements_rules, 0}},
    {placements_calls_find, 2, {{placements_node, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_count, 1, {{placements_node, 0}}, {-1, 0}},
    {placements_calls_reserve, 2, {{-3, 0}, {-1, 0}}, {placements_features, 0}},
    {placements_calls_find, 2, {{-1, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_find,
     2,
     {{placements_node, 0}, {placements_schema, 0}},
     {placements_node, 0}},
    {placements_calls_find, 2, {{placements_node, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_count, 1, {{placements_node, 0}}, {-1, 1}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 0}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_reserve, 2, {{-3, 0}, {-1, 16424}}, {placements_units, 0}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 0}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 32}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 64}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_find, 2, {{placements_node, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_count, 1, {{placements_node, 0}}, {-1, 1}},
    {placements_calls_reserve, 2, {{-3, 0}, {-1, 12}}, {placements_rules, 0}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 0}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 96}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 128}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 160}},
    {placements_calls_find, 2, {{placements_node, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_count, 1, {{placements_node, 0}}, {-1, 0}},
    {placements_calls_reserve, 2, {{-3, 0}, {-1, 0}}, {placements_features, 0}},
    {placements_calls_find, 2, {{-1, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_find,
     2,
     {{placements_node, 0}, {placements_schema, 0}},
     {placements_node, 0}},
    {placements_calls_find, 2, {{placements_node, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_count, 1, {{placements_node, 0}}, {-1, 1}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 0}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_large, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_reserve, 2, {{-3, 0}, {-1, 24616}}, {placements_units, 0}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 0}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_large, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_find, 2, {{placements_node, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_count, 1, {{placements_node, 0}}, {-1, 0}},
    {placements_calls_reserve, 2, {{-3, 0}, {-1, 0}}, {placements_rules, 0}},
    {placements_calls_find, 2, {{placements_node, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_count, 1, {{placements_node, 0}}, {-1, 0}},
    {placements_calls_reserve, 2, {{-3, 0}, {-1, 0}}, {placements_features, 0}},
    {placements_calls_find, 2, {{-1, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_find,
     2,
     {{placements_node, 0}, {placements_schema, 0}},
     {placements_node, 0}},
    {placements_calls_find, 2, {{placements_node, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_count, 1, {{placements_node, 0}}, {-1, 1}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 0}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 32}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 64}},
    {placements_calls_reserve, 2, {{-3, 0}, {-1, 16424}}, {placements_units, 0}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 0}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 96}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 128}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 160}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 192}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 224}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 256}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 288}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 320}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 352}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 384}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 416}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 448}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 480}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 512}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 544}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 576}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 608}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 640}},
    {placements_calls_find, 2, {{placements_node, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_count, 1, {{placements_node, 0}}, {-1, 1}},
    {placements_calls_reserve, 2, {{-3, 0}, {-1, 12}}, {placements_rules, 0}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 0}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 672}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 704}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 736}},
    {placements_calls_find, 2, {{placements_node, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_count, 1, {{placements_node, 0}}, {-1, 1}},
    {placements_calls_reserve, 2, {{-3, 0}, {-1, 136}}, {placements_features, 0}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 0}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 768}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 800}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 832}},
    {placements_calls_find, 2, {{-1, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_find,
     2,
     {{placements_node, 0}, {placements_schema, 0}},
     {placements_node, 0}},
    {placements_calls_find, 2, {{placements_node, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_count, 1, {{placements_node, 0}}, {-1, 5}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 0}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 1}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 2}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 3}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 4}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_reserve, 2, {{-3, 0}, {-1, 16584}}, {placements_units, 0}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 0}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 1}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 32}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 64}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 96}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 128}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 160}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 2}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 192}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 3}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 224}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 4}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 256}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_find, 2, {{placements_node, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_count, 1, {{placements_node, 0}}, {-1, 3}},
    {placements_calls_reserve, 2, {{-3, 0}, {-1, 36}}, {placements_rules, 0}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 0}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 288}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 320}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 352}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 1}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 384}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 416}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 448}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 2}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 480}},
    {placements_calls_find, 2, {{placements_node, 0}, {-3, 0}}, {placements_node, 0}},
    {placements_calls_count, 1, {{placements_node, 0}}, {-1, 2}},
    {placements_calls_reserve, 2, {{-3, 0}, {-1, 272}}, {placements_features, 0}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 0}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 512}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {-1, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 544}},
    {placements_calls_child, 2, {{placements_node, 0}, {-1, 1}}, {placements_node, 0}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 576}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 608}},
    {placements_calls_key, 2, {{placements_node, 0}, {-3, 0}}, {placements_text, 640}},
};
// End of reference cases nqgpptnjnj.

using oa::kingdoms::sim::scenario::mission_state::Mission;
using oa::kingdoms::sim::scenario::mission_state::MissionTree;
using oa::kingdoms::sim::orders::MissionPlacement;
using oa::kingdoms::sim::scenario::ScenarioMarker;
using namespace oa::kingdoms::sim::scenario::mission_files;
namespace tdf = oa::formats::tdf;

template <typename Case>
Mission map_fields(const Case& test) {
    Mission mission{};
    mission.mission_file_size = test.mission_size;
    mission.mission_index = test.mission_index;
    mission.mission_name[0] = static_cast<char>(test.mission_title);
    mission.kingdom[0] = static_cast<char>(test.mission_kingdom);
    return mission;
}

void check_fields() {
    for (const auto& test : mission_name_cases) {
        const Mission mission = map_fields(test);
        OA_CHECK(test.result.buffer == test.mission_ref.buffer);
        const auto bytes = std::as_bytes(std::span(&mission, 1));
        OA_CHECK(
            static_cast<const void*>(map_get_mission_name(mission)) ==
            bytes.data() + test.result.offset
        );
    }
    for (const auto& test : file_size_cases)
        OA_CHECK(map_get_mission_file_size(map_fields(test)) == test.result);
    for (const auto& test : mission_index_cases)
        OA_CHECK(map_get_mission_index(map_fields(test)) == test.result);
}

template <typename Case, typename Change, typename Row, size_t N>
void apply_changes(const Case& test, const Change (&changes)[N], int buffer, Row& expected) {
    auto bytes = std::as_writable_bytes(std::span(&expected, 1));
    for (const auto& change : std::span(changes).subspan(test.first_change, test.change_count)) {
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < bytes.size());
            if (change.offset < bytes.size())
                bytes[change.offset] = static_cast<std::byte>(change.value);
        }
    }
}

void check_titles() {
    for (const auto& test : titles_cases) {
        const std::string_view name = test.name;
        tdf::OwnedDocument book;
        if (name == "no entries")
            OA_CHECK(book.parse("[MISSION1]{missionname=Late;}"));
        else if (name == "unnamed")
            OA_CHECK(book.parse("[MISSION0]{}"));
        else if (name == "line break")
            OA_CHECK(
                book.parse("[MISSION0]{frmissionname=One\nOver;}[MISSION1]{frmissionname=B;}")
            );
        else
            OA_CHECK(book.parse(
                "[MISSION0]{missionname=Other;frmissionname=Red;}"
                "[MISSION1]{missionname=Blue;}[MISSION3]{missionname=Late;}"
            ));
        Mission mission{};
        mission.campaign_name[0] = static_cast<char>(test.mission_book);
        mission.tree.root = test.mission_root.buffer == titles_text ? 0x38002400u : 0;
        if (test.mission_selected.buffer == titles_text) {
            mission.tree.section =
                0x38002400u + static_cast<uint32_t>(test.mission_selected.offset);
            tdf::set_cursor(book.get(), tdf::find_child(book.root(), "MISSION1"));
        }
        Mission expected = mission;
        std::array<char, 768> names;
        names.fill(' ');
        auto wanted = names;
        uint32_t result{};
        apply_changes(test, titles_changes, titles_mission, expected);
        apply_changes(test, titles_changes, titles_names, wanted);
        apply_changes(test, titles_changes, titles_result, result);
        std::span<char> out = names;
        if (name == "two titles")
            out = out.first(512);
        const uint32_t sections[] = {0x38002440u, 0x38002480u};
        const auto count = sim_load_mission_list(mission, *book.get(), sections, "fr", out);
        OA_CHECK(count == test.result);
        OA_CHECK(names == wanted);
        OA_CHECK(result == (out.size() == names.size() ? 0u : 0x38002000u));
        OA_CHECK(out.data() == names.data());
        const auto* selected = book.get()->cursor;
        OA_CHECK((selected != nullptr) == (expected.tree.section != 0));
        if (selected) {
            OA_CHECK(
                selected == tdf::find_child(book.root(), count == 2 ? "MISSION1" : "MISSION0")
            );
        }
        OA_CHECK(std::memcmp(&expected, &mission, sizeof mission) == 0);
        size_t reservation = names.size();
        for (const auto& call : std::span(titles_calls).subspan(test.first_call, test.call_count)) {
            if (call.called == titles_calls_reserve)
                reservation = static_cast<size_t>(call.arguments[1].offset);
        }
        OA_CHECK(out.size() == reservation);
    }
}

constexpr const char* scaled = R"([globalheader]{[map]{
    [units]{[hero]{Unitname=Hero;Ident=East;InitialMission=Hold;
        XPos=-3;YPos=4;ZPos=4097;Angle=-45;Player=2;HealthPercentage=78;
        ManaPercentage=35;BuildPriority=-7;CreationCountdown=70000;
        MissionCriticalUnit=1;AiIgnore=0;AiPriorityTarget=1;InitialGroup=29;Immunity=3;Kills=721;}}
    [specials]{[a]{specialwhat=StartPos4;XPos=3;ZPos=-5;}}
    [features]{[oak]{Featurename=Tree;XPos=9;ZPos=7;}}
}})";
constexpr const char* limits = R"([globalheader]{[map]{
    [units]{[a]{}[b]{Player=10;MissionCriticalUnit=0;AiIgnore=1;AiPriorityTarget=0;
       InitialGroup=2;Immunity=2;}[c]{Player=11;}[d]{Player=2;}[e]{Player=1;}}
    [specials]{[a]{specialwhat=StartPos;XPos=4;ZPos=5;}[b]{specialwhat=StartPos;XPos=6;ZPos=7;}
        [c]{specialwhat=End;}}
    [features]{[a]{Featurename=Oak;ZPos=10;}[b]{Featurename=Fir;XPos=2;ZPos=-3;}}
}})";

void check_placements() {
    for (const auto& test : placements_cases) {
        tdf::OwnedDocument doc;
        const std::string_view name = test.name;
        if (name == "scaled")
            OA_CHECK(doc.parse(scaled));
        else if (name == "limits")
            OA_CHECK(doc.parse(limits));
        else if (name == "flags")
            OA_CHECK(doc.parse(
                "[globalheader]{[map]{[units]{[a]{MissionCriticalUnit=1;"
                "AiPriorityTarget=1;Immunity=1;}}[specials]{[a]{specialwhat=StartPos0;XPos=2;ZPos="
                "3;}}[features]{}}}"
            ));
        else if (name == "long name")
            OA_CHECK(doc.parse(
                "[globalheader]{[map]{[units]{[a]{Unitname=" + std::string(8192, 'a') +
                ";}}[specials]{}[features]{}}}"
            ));
        else if (name == "empty")
            OA_CHECK(doc.parse("[globalheader]{[map]{[units]{}[specials]{}[features]{}}}"));
        else
            OA_CHECK(doc.parse("[globalheader]{}"));

        Mission mission{};
        mission.cell_scale = test.mission_scale;
        mission.seats[1].present = test.mission_seat;
        Mission expected = mission;
        MissionTree cursor{};
        std::array<uint8_t, 32768> block{};
        std::array<ScenarioMarker, 10> markers{};
        std::array<MissionFeature, 7> features{};
        if (name == "limits") {
            markers[2].kind = 1;
            markers[3].kind = 7;
        }
        if (name == "long name")
            std::memset(block.data() + sizeof(MissionPlacement), 'a', 8192);
        auto wanted_markers = markers;
        auto wanted_features = features;
        apply_changes(test, placements_changes, placements_doc, cursor);
        apply_changes(test, placements_changes, placements_mission, expected);
        apply_changes(test, placements_changes, placements_units, block);
        apply_changes(test, placements_changes, placements_rules, wanted_markers);
        apply_changes(test, placements_changes, placements_features, wanted_features);
        std::array<MissionPlacement, 6> rows{};
        std::array<char, 24576> strings{};
        if (name == "long name")
            std::memset(strings.data(), 'a', 8192);
        PlacementStore store{
            rows, strings, markers, features, 0x38003300u, 0x3800b400u, 0x3800b500u
        };
        if (name == "empty")
            store.units = {};
        if (name == "scaled") {
            store.units = store.units.first(1);
            store.strings = store.strings.first(16384);
            store.rules = store.rules.first(1);
            store.features = store.features.first(1);
        }
        sim_load_mission_units(mission, "map", *doc.get(), store);
        OA_CHECK(std::memcmp(&expected, &mission, sizeof mission) == 0);
        OA_CHECK(std::memcmp(&markers, &wanted_markers, sizeof markers) == 0);
        OA_CHECK(std::memcmp(&features, &wanted_features, sizeof features) == 0);
        OA_CHECK(cursor.section == (doc.get()->cursor ? 0x38002100u : 0u));
        if (doc.get()->cursor)
            OA_CHECK(std::string_view(doc.get()->cursor->name) == "map");
        std::array<uint8_t, 32768> written{};
        std::memcpy(written.data(), rows.data(), store.units.size_bytes());
        std::memcpy(written.data() + store.units.size_bytes(), strings.data(), strings.size());
        OA_CHECK(written == block);
        for (const auto& call :
             std::span(placements_calls).subspan(test.first_call, test.call_count)) {
            if (call.called != placements_calls_reserve)
                continue;
            const auto bytes = static_cast<size_t>(call.arguments[1].offset);
            if (call.result.buffer == placements_units) {
                OA_CHECK(store.units.size() == expected.unit_count);
                OA_CHECK(store.units.size_bytes() + store.strings.size() == bytes);
            } else if (call.result.buffer == placements_rules)
                OA_CHECK(store.rules.size_bytes() == bytes);
            else
                OA_CHECK(store.features.size_bytes() == bytes);
        }
    }
}

void check_mission_files() {
    const auto names = not_implemented_routines();
    OA_CHECK(names.size() == 1);
    if (!names.empty())
        OA_CHECK(names.front() == "sim_write_scenario_summary");
    check_fields();
    check_titles();
    check_placements();
}

#ifndef _WIN32
template <typename Operation>
void expect_abort(std::string_view expected, Operation operation) {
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
        operation();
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
    OA_CHECK(std::string_view(buffer, filled) == expected);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void expect_named_end(std::string_view name) {
    expect_abort("not implemented: " + std::string(name) + "\n", [&] {
        oa::kingdoms::sim::scenario::not_implemented(name);
    });
}

void check_short_storage() {
    Mission mission{};
    mission.campaign_name[0] = 'A';
    tdf::OwnedDocument book;
    OA_CHECK(book.parse("[MISSION0]{missionname=Red;}"));
    const uint32_t sections[] = {5};
    std::array<char, 255> names{};
    std::span<char> out = names;
    expect_abort("mission titles full\n", [&] {
        (void)sim_load_mission_list(mission, *book.get(), sections, "fr", out);
    });
    expect_abort("mission sections full\n", [&] {
        (void)sim_load_mission_list(mission, *book.get(), {}, "fr", out);
    });
    tdf::OwnedDocument map;
    OA_CHECK(map.parse(scaled));
    PlacementStore store{};
    expect_abort("mission units full\n", [&] {
        sim_load_mission_units(mission, "map", *map.get(), store);
    });
}
#endif

} // namespace

void check_map_script();
void check_victory();

int main() {
    const auto files = oa::kingdoms::sim::scenario::mission_files::not_implemented_routines();
    const auto script = oa::kingdoms::sim::scenario::map_script::not_implemented_routines();
    const auto victory = oa::kingdoms::sim::scenario::victory::not_implemented_routines();
    std::printf("not implemented %zu\n", files.size() + script.size() + victory.size());
    check_mission_files();
    check_map_script();
    check_victory();
#ifndef _WIN32
    check_short_storage();
    for (const std::string_view name : files)
        expect_named_end(name);
    for (const std::string_view name : script)
        expect_named_end(name);
    for (const std::string_view name : victory)
        expect_named_end(name);
#endif
    return oa::test::check_exit_status();
}
