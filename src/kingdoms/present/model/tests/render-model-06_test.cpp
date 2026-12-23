// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Live model allocation, script links, cached transforms and resource lifetime.
#include "oa/kingdoms/present/model/pieces.hpp"
#include "oa/kingdoms/present/model/scene.hpp"

#include "oa/formats/objects3d.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <bit>
#include <cstdlib>
#include <cstring>
#include <new>
#include <stdexcept>
#include <utility>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present::model;
using Piece = KingdomsModelPiece;
using Node = KingdomsModelNode;
using Point = KingdomsPoint;
using Bytes = std::vector<uint8_t>;

// Reference cases, generated: set nwznrkmhjj, 2 cases. Do not edit by hand.
enum AllocateBuffer : int8_t { allocate_nodes, allocate_state };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AllocateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AllocateCase {
    const char* name{};
    AllocateRef arg_0{};
    uint32_t palette{};
    AllocateRef nodes_sibling{};
    AllocateRef nodes_child{};
    AllocateRef nodes_other{};
    uint32_t state_dirty{};
    uint32_t state_wake{};
    uint32_t state_mark{};
    AllocateRef result{};
    /// Index into allocate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into allocate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AllocateCase allocate_cases[] = {
    {"single",
     {allocate_nodes, 0},
     257117u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     543u,
     34u,
     477u,
     {allocate_state, 0},
     0,
     15,
     0,
     2},
    {"tree",
     {allocate_nodes, 0},
     257117u,
     {allocate_nodes, 104},
     {allocate_nodes, 52},
     {allocate_nodes, 156},
     543u,
     34u,
     477u,
     {allocate_state, 0},
     15,
     15,
     2,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AllocateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AllocateChange allocate_changes[] = {
    {allocate_state, 0, 0x01},   {allocate_state, 8, 0x01},   {allocate_state, 9, 0x00},
    {allocate_state, 21, 0x01},  {allocate_state, 376, 0x00}, {allocate_state, 444, 0x5d},
    {allocate_state, 445, 0xec}, {allocate_state, 446, 0x03}, {allocate_state, 456, 0xcc},
    {allocate_state, 457, 0x12}, {allocate_state, 459, 0x38}, {allocate_state, 461, 0x10},
    {allocate_state, 463, 0x38}, {allocate_state, 484, 0x00}, {allocate_state, 485, 0x00},
    {allocate_state, 0, 0x04},   {allocate_state, 8, 0x01},   {allocate_state, 9, 0x00},
    {allocate_state, 21, 0x01},  {allocate_state, 376, 0x00}, {allocate_state, 444, 0x5d},
    {allocate_state, 445, 0xec}, {allocate_state, 446, 0x03}, {allocate_state, 456, 0xcc},
    {allocate_state, 457, 0x12}, {allocate_state, 459, 0x38}, {allocate_state, 461, 0x10},
    {allocate_state, 463, 0x38}, {allocate_state, 484, 0x00}, {allocate_state, 485, 0x00},
};

enum AllocateCalled : uint8_t { allocate_calls_allocate, allocate_calls_points };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AllocateCall {
    AllocateCalled called{};
    uint8_t argument_count{};
    AllocateRef arguments[3]{};
    AllocateRef result{};
};

inline constexpr AllocateCall allocate_calls[] = {
    {allocate_calls_allocate, 2, {{-3, 0}, {-1, 516}}, {allocate_state, 0}},
    {allocate_calls_points,
     3,
     {{allocate_state, 0}, {allocate_nodes, 0}, {-1, 0}},
     {allocate_state, 460}},
    {allocate_calls_allocate, 2, {{-3, 0}, {-1, 684}}, {allocate_state, 0}},
    {allocate_calls_points,
     3,
     {{allocate_state, 0}, {allocate_nodes, 0}, {-1, 0}},
     {allocate_state, 460}},
};

// End of reference cases nwznrkmhjj.
// Reference cases, generated: set pqtvntwvnt, 6 cases. Do not edit by hand.
enum AnglesBuffer : int8_t { angles_object, angles_turn, angles_root };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AnglesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AnglesCase {
    const char* name{};
    AnglesRef arg_0{};
    AnglesRef arg_1{};
    uint32_t object_draw{};
    int16_t object_old[3]{};
    AnglesRef object_root{};
    uint16_t turn_value[3]{};
    uint16_t root_stamp{};
    uint16_t root_flags{};
    /// Index into angles_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr AnglesCase angles_cases[] = {
    {"below threshold",
     {angles_object, 0},
     {angles_turn, 0},
     97u,
     {-4, 2, 32767},
     {angles_root, 0},
     {3u, 65531u, 32774u},
     500u,
     2u,
     0,
     0},
    {"pitch",
     {angles_object, 0},
     {angles_turn, 0},
     97u,
     {1, 2, 3},
     {angles_root, 0},
     {2u, 3u, 11u},
     500u,
     2u,
     0,
     7},
    {"heading",
     {angles_object, 0},
     {angles_turn, 0},
     97u,
     {1, 2, 3},
     {angles_root, 0},
     {4u, 65530u, 4u},
     500u,
     1u,
     7,
     7},
    {"bank",
     {angles_object, 0},
     {angles_turn, 0},
     97u,
     {-4, 2, 3},
     {angles_root, 0},
     {4u, 1u, 2u},
     500u,
     2u,
     14,
     8},
    {"half turn",
     {angles_object, 0},
     {angles_turn, 0},
     97u,
     {0, 0, 0},
     {angles_root, 0},
     {0u, 0u, 32768u},
     500u,
     4u,
     22,
     4},
    {"wrap",
     {angles_object, 0},
     {angles_turn, 0},
     97u,
     {32767, (-32767 - 1), -1},
     {angles_root, 0},
     {32768u, 32767u, 1u},
     500u,
     2u,
     26,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AnglesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AnglesChange angles_changes[] = {
    {angles_object, 4, 0x00},   {angles_object, 8, 0x01},   {angles_object, 448, 0x02},
    {angles_object, 450, 0x03}, {angles_object, 452, 0x0b}, {angles_root, 40, 0x00},
    {angles_root, 41, 0x00},    {angles_object, 8, 0x01},   {angles_object, 448, 0x04},
    {angles_object, 450, 0xfa}, {angles_object, 451, 0xff}, {angles_object, 452, 0x04},
    {angles_root, 40, 0x00},    {angles_root, 41, 0x00},    {angles_object, 4, 0x00},
    {angles_object, 8, 0x01},   {angles_object, 448, 0x04}, {angles_object, 449, 0x00},
    {angles_object, 450, 0x01}, {angles_object, 452, 0x02}, {angles_root, 40, 0x00},
    {angles_root, 41, 0x00},    {angles_object, 8, 0x01},   {angles_object, 453, 0x80},
    {angles_root, 40, 0x00},    {angles_root, 41, 0x00},
};

// End of reference cases pqtvntwvnt.
// Reference cases, generated: set xghygnkhgg, 14 cases. Do not edit by hand.
enum BuildBuffer : int8_t {
    build_state,
    build_nodes,
    build_unit,
    build_definition,
    build_sequence,
    build_script,
    build_names,
    build_text,
    build_emitter
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BuildCase {
    const char* name{};
    BuildRef arg_0{};
    BuildRef arg_1{};
    BuildRef arg_2{};
    BuildRef nodes_first{};
    BuildRef nodes_child{};
    BuildRef nodes_second{};
    BuildRef unit_definition{};
    uint32_t unit_flags{};
    uint32_t definition_side{};
    int32_t definition_low[3]{};
    int32_t definition_high[3]{};
    uint8_t definition_bm{};
    uint32_t definition_traits{};
    BuildRef definition_shadow{};
    uint16_t sequence_count{};
    uint16_t sequence_repeat{};
    uint16_t sequence_delay{};
    int32_t script_count{};
    BuildRef script_table{};
    BuildRef names_slots[2]{};
    uint32_t text_words[4]{};
    uint8_t detail{};
    int32_t low{};
    int32_t high{};
    BuildRef result{};
    /// Index into build_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BuildCase build_cases[] = {
    {"shadow and swap",
     {build_nodes, 0},
     {build_script, 0},
     {build_unit, 0},
     {build_text, 0},
     {build_nodes, 52},
     {build_text, 4},
     {build_definition, 0},
     0u,
     1512u,
     {-1, 7, -3},
     {786432, -123, 1048574},
     0u,
     0u,
     {build_sequence, 0},
     2u,
     259u,
     9u,
     2,
     {build_names, 0},
     {{build_text, 8}, {build_text, 12}},
     {6647375u, 7305076u, 5199700u, 6647407u},
     0u,
     1,
     5,
     {build_state, 0},
     0,
     31,
     0,
     3},
    {"flyer",
     {build_nodes, 0},
     {build_script, 0},
     {build_unit, 0},
     {build_text, 0},
     {build_nodes, 52},
     {build_text, 4},
     {build_definition, 0},
     0u,
     1512u,
     {-1, 7, -3},
     {1572864, -123, 99996},
     1u,
     2048u,
     {build_sequence, 0},
     2u,
     259u,
     9u,
     0,
     {build_names, 0},
     {{build_text, 8}, {build_text, 12}},
     {6647375u, 7305076u, 5199700u, 6647407u},
     0u,
     1,
     5,
     {build_state, 0},
     31,
     27,
     3,
     3},
    {"short width",
     {build_nodes, 0},
     {build_script, 0},
     {build_unit, 0},
     {build_text, 0},
     {build_nodes, 52},
     {build_text, 4},
     {build_definition, 0},
     33554432u,
     1512u,
     {-1, 7, -3},
     {917501, -123, 1199997},
     0u,
     0u,
     {build_sequence, 0},
     2u,
     259u,
     9u,
     0,
     {build_names, 0},
     {{build_text, 8}, {build_text, 12}},
     {6647375u, 7305076u, 5199700u, 6647407u},
     0u,
     1,
     5,
     {build_state, 0},
     58,
     27,
     6,
     3},
    {"short depth",
     {build_nodes, 0},
     {build_script, 0},
     {build_unit, 0},
     {build_text, 0},
     {build_nodes, 52},
     {build_text, 4},
     {build_definition, 0},
     33554432u,
     1512u,
     {-1, 7, -3},
     {1599999, -123, 1048573},
     0u,
     0u,
     {-1, 0},
     2u,
     259u,
     9u,
     0,
     {build_names, 0},
     {{build_text, 8}, {build_text, 12}},
     {6647375u, 7305076u, 5199700u, 6647407u},
     1u,
     1,
     7,
     {build_state, 0},
     85,
     27,
     9,
     3},
    {"negative",
     {build_nodes, 0},
     {build_script, 0},
     {build_unit, 0},
     {build_text, 0},
     {build_nodes, 52},
     {build_text, 4},
     {build_definition, 0},
     33554432u,
     1512u,
     {-1, 7, -3},
     {-786434, -123, 1048574},
     1u,
     0u,
     {-1, 0},
     2u,
     259u,
     9u,
     0,
     {build_names, 0},
     {{build_text, 8}, {build_text, 12}},
     {6647375u, 7305076u, 5199700u, 6647407u},
     0u,
     1,
     5,
     {build_state, 0},
     112,
     27,
     12,
     3},
    {"limit",
     {build_nodes, 0},
     {build_script, 0},
     {build_unit, 0},
     {build_text, 0},
     {build_nodes, 52},
     {build_text, 4},
     {build_definition, 0},
     0u,
     1512u,
     {-1, 7, -3},
     {23999999, -123, 1048574},
     0u,
     0u,
     {-1, 0},
     2u,
     259u,
     9u,
     0,
     {build_names, 0},
     {{build_text, 8}, {build_text, 12}},
     {6647375u, 7305076u, 5199700u, 6647407u},
     1u,
     1,
     21,
     {build_state, 0},
     139,
     27,
     15,
     3},
    {"floor",
     {build_nodes, 0},
     {build_script, 0},
     {build_unit, 0},
     {build_text, 0},
     {build_nodes, 52},
     {build_text, 4},
     {build_definition, 0},
     0u,
     1512u,
     {-1, 7, -3},
     {6, -123, 6},
     0u,
     0u,
     {-1, 0},
     2u,
     259u,
     9u,
     0,
     {build_names, 0},
     {{build_text, 8}, {build_text, 12}},
     {6647375u, 7305076u, 5199700u, 6647407u},
     1u,
     1,
     5,
     {build_state, 0},
     166,
     27,
     18,
     3},
    {"one step",
     {build_nodes, 0},
     {build_script, 0},
     {build_unit, 0},
     {build_text, 0},
     {build_nodes, 52},
     {build_text, 4},
     {build_definition, 0},
     0u,
     1512u,
     {-1, 7, -3},
     {4, -123, 6},
     0u,
     0u,
     {-1, 0},
     2u,
     259u,
     9u,
     0,
     {build_names, 0},
     {{build_text, 8}, {build_text, 12}},
     {6647375u, 7305076u, 5199700u, 6647407u},
     1u,
     1,
     2,
     {build_state, 0},
     193,
     27,
     21,
     3},
    {"two steps",
     {build_nodes, 0},
     {build_script, 0},
     {build_unit, 0},
     {build_text, 0},
     {build_nodes, 52},
     {build_text, 4},
     {build_definition, 0},
     0u,
     1512u,
     {-1, 7, -3},
     {4, -123, 6},
     0u,
     0u,
     {-1, 0},
     2u,
     259u,
     9u,
     0,
     {build_names, 0},
     {{build_text, 8}, {build_text, 12}},
     {6647375u, 7305076u, 5199700u, 6647407u},
     1u,
     1,
     3,
     {build_state, 0},
     220,
     27,
     24,
     3},
    {"no emitter",
     {build_nodes, 0},
     {build_script, 0},
     {build_unit, 0},
     {build_text, 0},
     {build_nodes, 52},
     {build_text, 4},
     {build_definition, 0},
     0u,
     1512u,
     {-1, 7, -3},
     {786432, -123, 1048574},
     0u,
     0u,
     {-1, 0},
     2u,
     259u,
     9u,
     0,
     {build_names, 0},
     {{build_text, 8}, {build_text, 12}},
     {6647375u, 7305076u, 5199700u, 6647407u},
     0u,
     1,
     5,
     {build_state, 0},
     247,
     25,
     27,
     2},
    {"rounded radius",
     {build_nodes, 0},
     {build_script, 0},
     {build_unit, 0},
     {build_text, 0},
     {build_nodes, 52},
     {build_text, 4},
     {build_definition, 0},
     0u,
     1512u,
     {-1, 7, -3},
     {1234566, -123, 1234564},
     0u,
     0u,
     {-1, 0},
     2u,
     259u,
     9u,
     0,
     {build_names, 0},
     {{build_text, 8}, {build_text, 12}},
     {6647375u, 7305076u, 5199700u, 6647407u},
     0u,
     1,
     5,
     {build_state, 0},
     272,
     27,
     29,
     3},
    {"density boundary",
     {build_nodes, 0},
     {build_script, 0},
     {build_unit, 0},
     {build_text, 0},
     {build_nodes, 52},
     {build_text, 4},
     {build_definition, 0},
     0u,
     1512u,
     {-1, 7, -3},
     {2359295, -123, -2},
     1u,
     0u,
     {-1, 0},
     2u,
     259u,
     9u,
     0,
     {build_names, 0},
     {{build_text, 8}, {build_text, 12}},
     {6647375u, 7305076u, 5199700u, 6647407u},
     0u,
     1,
     5,
     {build_state, 0},
     299,
     27,
     32,
     3},
    {"wrapped extent",
     {build_nodes, 0},
     {build_script, 0},
     {build_unit, 0},
     {build_text, 0},
     {build_nodes, 52},
     {build_text, 4},
     {build_definition, 0},
     33554432u,
     1512u,
     {-1, 7, -3},
     {2147483647, -123, 1073741821},
     0u,
     0u,
     {-1, 0},
     2u,
     259u,
     9u,
     0,
     {build_names, 0},
     {{build_text, 8}, {build_text, 12}},
     {6647375u, 7305076u, 5199700u, 6647407u},
     0u,
     1,
     5,
     {build_state, 0},
     326,
     27,
     35,
     3},
    {"signed height",
     {build_nodes, 0},
     {build_script, 0},
     {build_unit, 0},
     {build_text, 0},
     {build_nodes, 52},
     {build_text, 4},
     {build_definition, 0},
     33554432u,
     1512u,
     {-1, 7, -3},
     {(-2147483647 - 1), -123, 30},
     0u,
     0u,
     {-1, 0},
     2u,
     259u,
     9u,
     0,
     {build_names, 0},
     {{build_text, 8}, {build_text, 12}},
     {6647375u, 7305076u, 5199700u, 6647407u},
     1u,
     1,
     5,
     {build_state, 0},
     353,
     27,
     38,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuildChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BuildChange build_changes[] = {
    {build_state, 0, 0x02},   {build_state, 8, 0x01},   {build_state, 13, 0x14},
    {build_state, 15, 0x38},  {build_state, 21, 0x01},  {build_state, 373, 0x1d},
    {build_state, 375, 0x38}, {build_state, 434, 0x09}, {build_state, 436, 0x03},
    {build_state, 441, 0x19}, {build_state, 443, 0x38}, {build_state, 444, 0x90},
    {build_state, 445, 0x06}, {build_state, 456, 0x04}, {build_state, 457, 0x12},
    {build_state, 459, 0x38}, {build_state, 460, 0x34}, {build_state, 461, 0x13},
    {build_state, 463, 0x38}, {build_state, 496, 0x09}, {build_state, 497, 0x03},
    {build_state, 512, 0x04}, {build_state, 513, 0x12}, {build_state, 515, 0x38},
    {build_state, 517, 0x13}, {build_state, 519, 0x38}, {build_state, 552, 0xdf},
    {build_state, 553, 0x02}, {build_state, 564, 0xcc}, {build_state, 565, 0x11},
    {build_state, 567, 0x38}, {build_state, 0, 0x02},   {build_state, 8, 0x01},
    {build_state, 13, 0x14},  {build_state, 15, 0x38},  {build_state, 21, 0x01},
    {build_state, 373, 0x1d}, {build_state, 375, 0x38}, {build_state, 444, 0x90},
    {build_state, 445, 0x06}, {build_state, 456, 0xcc}, {build_state, 457, 0x11},
    {build_state, 459, 0x38}, {build_state, 461, 0x13}, {build_state, 463, 0x38},
    {build_state, 496, 0xdf}, {build_state, 497, 0x02}, {build_state, 508, 0x04},
    {build_state, 509, 0x12}, {build_state, 511, 0x38}, {build_state, 516, 0x34},
    {build_state, 517, 0x13}, {build_state, 519, 0x38}, {build_state, 552, 0x09},
    {build_state, 553, 0x03}, {build_state, 568, 0xcc}, {build_state, 569, 0x11},
    {build_state, 571, 0x38}, {build_state, 0, 0x02},   {build_state, 8, 0x01},
    {build_state, 13, 0x14},  {build_state, 15, 0x38},  {build_state, 21, 0x01},
    {build_state, 373, 0x1d}, {build_state, 375, 0x38}, {build_state, 444, 0x90},
    {build_state, 445, 0x06}, {build_state, 456, 0xcc}, {build_state, 457, 0x11},
    {build_state, 459, 0x38}, {build_state, 461, 0x13}, {build_state, 463, 0x38},
    {build_state, 496, 0xdf}, {build_state, 497, 0x02}, {build_state, 508, 0x04},
    {build_state, 509, 0x12}, {build_state, 511, 0x38}, {build_state, 516, 0x34},
    {build_state, 517, 0x13}, {build_state, 519, 0x38}, {build_state, 552, 0x09},
    {build_state, 553, 0x03}, {build_state, 568, 0xcc}, {build_state, 569, 0x11},
    {build_state, 571, 0x38}, {build_state, 0, 0x02},   {build_state, 8, 0x01},
    {build_state, 13, 0x14},  {build_state, 15, 0x38},  {build_state, 21, 0x01},
    {build_state, 373, 0x1d}, {build_state, 375, 0x38}, {build_state, 444, 0x90},
    {build_state, 445, 0x06}, {build_state, 456, 0xcc}, {build_state, 457, 0x11},
    {build_state, 459, 0x38}, {build_state, 461, 0x13}, {build_state, 463, 0x38},
    {build_state, 496, 0xdf}, {build_state, 497, 0x02}, {build_state, 508, 0x04},
    {build_state, 509, 0x12}, {build_state, 511, 0x38}, {build_state, 516, 0x34},
    {build_state, 517, 0x13}, {build_state, 519, 0x38}, {build_state, 552, 0x09},
    {build_state, 553, 0x03}, {build_state, 568, 0xcc}, {build_state, 569, 0x11},
    {build_state, 571, 0x38}, {build_state, 0, 0x02},   {build_state, 8, 0x01},
    {build_state, 13, 0x14},  {build_state, 15, 0x38},  {build_state, 21, 0x01},
    {build_state, 373, 0x1d}, {build_state, 375, 0x38}, {build_state, 444, 0x90},
    {build_state, 445, 0x06}, {build_state, 456, 0xcc}, {build_state, 457, 0x11},
    {build_state, 459, 0x38}, {build_state, 461, 0x13}, {build_state, 463, 0x38},
    {build_state, 496, 0xdf}, {build_state, 497, 0x02}, {build_state, 508, 0x04},
    {build_state, 509, 0x12}, {build_state, 511, 0x38}, {build_state, 516, 0x34},
    {build_state, 517, 0x13}, {build_state, 519, 0x38}, {build_state, 552, 0x09},
    {build_state, 553, 0x03}, {build_state, 568, 0xcc}, {build_state, 569, 0x11},
    {build_state, 571, 0x38}, {build_state, 0, 0x02},   {build_state, 8, 0x01},
    {build_state, 13, 0x14},  {build_state, 15, 0x38},  {build_state, 21, 0x01},
    {build_state, 373, 0x1d}, {build_state, 375, 0x38}, {build_state, 444, 0x90},
    {build_state, 445, 0x06}, {build_state, 456, 0xcc}, {build_state, 457, 0x11},
    {build_state, 459, 0x38}, {build_state, 461, 0x13}, {build_state, 463, 0x38},
    {build_state, 496, 0xdf}, {build_state, 497, 0x02}, {build_state, 508, 0x04},
    {build_state, 509, 0x12}, {build_state, 511, 0x38}, {build_state, 516, 0x34},
    {build_state, 517, 0x13}, {build_state, 519, 0x38}, {build_state, 552, 0x09},
    {build_state, 553, 0x03}, {build_state, 568, 0xcc}, {build_state, 569, 0x11},
    {build_state, 571, 0x38}, {build_state, 0, 0x02},   {build_state, 8, 0x01},
    {build_state, 13, 0x14},  {build_state, 15, 0x38},  {build_state, 21, 0x01},
    {build_state, 373, 0x1d}, {build_state, 375, 0x38}, {build_state, 444, 0x90},
    {build_state, 445, 0x06}, {build_state, 456, 0xcc}, {build_state, 457, 0x11},
    {build_state, 459, 0x38}, {build_state, 461, 0x13}, {build_state, 463, 0x38},
    {build_state, 496, 0xdf}, {build_state, 497, 0x02}, {build_state, 508, 0x04},
    {build_state, 509, 0x12}, {build_state, 511, 0x38}, {build_state, 516, 0x34},
    {build_state, 517, 0x13}, {build_state, 519, 0x38}, {build_state, 552, 0x09},
    {build_state, 553, 0x03}, {build_state, 568, 0xcc}, {build_state, 569, 0x11},
    {build_state, 571, 0x38}, {build_state, 0, 0x02},   {build_state, 8, 0x01},
    {build_state, 13, 0x14},  {build_state, 15, 0x38},  {build_state, 21, 0x01},
    {build_state, 373, 0x1d}, {build_state, 375, 0x38}, {build_state, 444, 0x90},
    {build_state, 445, 0x06}, {build_state, 456, 0xcc}, {build_state, 457, 0x11},
    {build_state, 459, 0x38}, {build_state, 461, 0x13}, {build_state, 463, 0x38},
    {build_state, 496, 0xdf}, {build_state, 497, 0x02}, {build_state, 508, 0x04},
    {build_state, 509, 0x12}, {build_state, 511, 0x38}, {build_state, 516, 0x34},
    {build_state, 517, 0x13}, {build_state, 519, 0x38}, {build_state, 552, 0x09},
    {build_state, 553, 0x03}, {build_state, 568, 0xcc}, {build_state, 569, 0x11},
    {build_state, 571, 0x38}, {build_state, 0, 0x02},   {build_state, 8, 0x01},
    {build_state, 13, 0x14},  {build_state, 15, 0x38},  {build_state, 21, 0x01},
    {build_state, 373, 0x1d}, {build_state, 375, 0x38}, {build_state, 444, 0x90},
    {build_state, 445, 0x06}, {build_state, 456, 0xcc}, {build_state, 457, 0x11},
    {build_state, 459, 0x38}, {build_state, 461, 0x13}, {build_state, 463, 0x38},
    {build_state, 496, 0xdf}, {build_state, 497, 0x02}, {build_state, 508, 0x04},
    {build_state, 509, 0x12}, {build_state, 511, 0x38}, {build_state, 516, 0x34},
    {build_state, 517, 0x13}, {build_state, 519, 0x38}, {build_state, 552, 0x09},
    {build_state, 553, 0x03}, {build_state, 568, 0xcc}, {build_state, 569, 0x11},
    {build_state, 571, 0x38}, {build_state, 0, 0x02},   {build_state, 8, 0x01},
    {build_state, 13, 0x14},  {build_state, 15, 0x38},  {build_state, 21, 0x01},
    {build_state, 444, 0x90}, {build_state, 445, 0x06}, {build_state, 456, 0xcc},
    {build_state, 457, 0x11}, {build_state, 459, 0x38}, {build_state, 461, 0x13},
    {build_state, 463, 0x38}, {build_state, 496, 0xdf}, {build_state, 497, 0x02},
    {build_state, 508, 0x04}, {build_state, 509, 0x12}, {build_state, 511, 0x38},
    {build_state, 516, 0x34}, {build_state, 517, 0x13}, {build_state, 519, 0x38},
    {build_state, 552, 0x09}, {build_state, 553, 0x03}, {build_state, 568, 0xcc},
    {build_state, 569, 0x11}, {build_state, 571, 0x38}, {build_state, 0, 0x02},
    {build_state, 8, 0x01},   {build_state, 13, 0x14},  {build_state, 15, 0x38},
    {build_state, 21, 0x01},  {build_state, 373, 0x1d}, {build_state, 375, 0x38},
    {build_state, 444, 0x90}, {build_state, 445, 0x06}, {build_state, 456, 0xcc},
    {build_state, 457, 0x11}, {build_state, 459, 0x38}, {build_state, 461, 0x13},
    {build_state, 463, 0x38}, {build_state, 496, 0xdf}, {build_state, 497, 0x02},
    {build_state, 508, 0x04}, {build_state, 509, 0x12}, {build_state, 511, 0x38},
    {build_state, 516, 0x34}, {build_state, 517, 0x13}, {build_state, 519, 0x38},
    {build_state, 552, 0x09}, {build_state, 553, 0x03}, {build_state, 568, 0xcc},
    {build_state, 569, 0x11}, {build_state, 571, 0x38}, {build_state, 0, 0x02},
    {build_state, 8, 0x01},   {build_state, 13, 0x14},  {build_state, 15, 0x38},
    {build_state, 21, 0x01},  {build_state, 373, 0x1d}, {build_state, 375, 0x38},
    {build_state, 444, 0x90}, {build_state, 445, 0x06}, {build_state, 456, 0xcc},
    {build_state, 457, 0x11}, {build_state, 459, 0x38}, {build_state, 461, 0x13},
    {build_state, 463, 0x38}, {build_state, 496, 0xdf}, {build_state, 497, 0x02},
    {build_state, 508, 0x04}, {build_state, 509, 0x12}, {build_state, 511, 0x38},
    {build_state, 516, 0x34}, {build_state, 517, 0x13}, {build_state, 519, 0x38},
    {build_state, 552, 0x09}, {build_state, 553, 0x03}, {build_state, 568, 0xcc},
    {build_state, 569, 0x11}, {build_state, 571, 0x38}, {build_state, 0, 0x02},
    {build_state, 8, 0x01},   {build_state, 13, 0x14},  {build_state, 15, 0x38},
    {build_state, 21, 0x01},  {build_state, 373, 0x1d}, {build_state, 375, 0x38},
    {build_state, 444, 0x90}, {build_state, 445, 0x06}, {build_state, 456, 0xcc},
    {build_state, 457, 0x11}, {build_state, 459, 0x38}, {build_state, 461, 0x13},
    {build_state, 463, 0x38}, {build_state, 496, 0xdf}, {build_state, 497, 0x02},
    {build_state, 508, 0x04}, {build_state, 509, 0x12}, {build_state, 511, 0x38},
    {build_state, 516, 0x34}, {build_state, 517, 0x13}, {build_state, 519, 0x38},
    {build_state, 552, 0x09}, {build_state, 553, 0x03}, {build_state, 568, 0xcc},
    {build_state, 569, 0x11}, {build_state, 571, 0x38}, {build_state, 0, 0x02},
    {build_state, 8, 0x01},   {build_state, 13, 0x14},  {build_state, 15, 0x38},
    {build_state, 21, 0x01},  {build_state, 373, 0x1d}, {build_state, 375, 0x38},
    {build_state, 444, 0x90}, {build_state, 445, 0x06}, {build_state, 456, 0xcc},
    {build_state, 457, 0x11}, {build_state, 459, 0x38}, {build_state, 461, 0x13},
    {build_state, 463, 0x38}, {build_state, 496, 0xdf}, {build_state, 497, 0x02},
    {build_state, 508, 0x04}, {build_state, 509, 0x12}, {build_state, 511, 0x38},
    {build_state, 516, 0x34}, {build_state, 517, 0x13}, {build_state, 519, 0x38},
    {build_state, 552, 0x09}, {build_state, 553, 0x03}, {build_state, 568, 0xcc},
    {build_state, 569, 0x11}, {build_state, 571, 0x38},
};

enum BuildCalled : uint8_t { build_calls_state, build_calls_reserve, build_calls_init };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuildCall {
    BuildCalled called{};
    uint8_t argument_count{};
    BuildRef arguments[5]{};
    BuildRef result{};
};

inline constexpr BuildCall build_calls[] = {
    {build_calls_state, 2, {{build_nodes, 0}, {-1, 1680}}, {build_state, 0}},
    {build_calls_reserve, 1, {{-1, 32}}, {build_emitter, 0}},
    {build_calls_init,
     5,
     {{build_emitter, 0}, {build_unit, 0}, {-1, 655360}, {-1, 4294967166}, {-1, 10}},
     {build_emitter, 0}},
    {build_calls_state, 2, {{build_nodes, 0}, {-1, 1680}}, {build_state, 0}},
    {build_calls_reserve, 1, {{-1, 32}}, {build_emitter, 0}},
    {build_calls_init,
     5,
     {{build_emitter, 0}, {build_unit, 0}, {-1, 788020}, {-1, 4294967166}, {-1, 3}},
     {build_emitter, 0}},
    {build_calls_state, 2, {{build_nodes, 0}, {-1, 1680}}, {build_state, 0}},
    {build_calls_reserve, 1, {{-1, 32}}, {build_emitter, 0}},
    {build_calls_init,
     5,
     {{build_emitter, 0}, {build_unit, 0}, {-1, 458751}, {-1, 4294967166}, {-1, 6}},
     {build_emitter, 0}},
    {build_calls_state, 2, {{build_nodes, 0}, {-1, 1680}}, {build_state, 0}},
    {build_calls_reserve, 1, {{-1, 32}}, {build_emitter, 0}},
    {build_calls_init,
     5,
     {{build_emitter, 0}, {build_unit, 0}, {-1, 524288}, {-1, 4294967166}, {-1, 2}},
     {build_emitter, 0}},
    {build_calls_state, 2, {{build_nodes, 0}, {-1, 1680}}, {build_state, 0}},
    {build_calls_reserve, 1, {{-1, 32}}, {build_emitter, 0}},
    {build_calls_init,
     5,
     {{build_emitter, 0}, {build_unit, 0}, {-1, 4294574080}, {-1, 4294967166}, {-1, 4294967295}},
     {build_emitter, 0}},
    {build_calls_state, 2, {{build_nodes, 0}, {-1, 1680}}, {build_state, 0}},
    {build_calls_reserve, 1, {{-1, 32}}, {build_emitter, 0}},
    {build_calls_init,
     5,
     {{build_emitter, 0}, {build_unit, 0}, {-1, 12011448}, {-1, 4294967166}, {-1, 30}},
     {build_emitter, 0}},
    {build_calls_state, 2, {{build_nodes, 0}, {-1, 1680}}, {build_state, 0}},
    {build_calls_reserve, 1, {{-1, 32}}, {build_emitter, 0}},
    {build_calls_init,
     5,
     {{build_emitter, 0}, {build_unit, 0}, {-1, 5}, {-1, 4294967166}, {-1, 1}},
     {build_emitter, 0}},
    {build_calls_state, 2, {{build_nodes, 0}, {-1, 1680}}, {build_state, 0}},
    {build_calls_reserve, 1, {{-1, 32}}, {build_emitter, 0}},
    {build_calls_init,
     5,
     {{build_emitter, 0}, {build_unit, 0}, {-1, 4}, {-1, 4294967166}, {-1, 0}},
     {build_emitter, 0}},
    {build_calls_state, 2, {{build_nodes, 0}, {-1, 1680}}, {build_state, 0}},
    {build_calls_reserve, 1, {{-1, 32}}, {build_emitter, 0}},
    {build_calls_init,
     5,
     {{build_emitter, 0}, {build_unit, 0}, {-1, 4}, {-1, 4294967166}, {-1, 1}},
     {build_emitter, 0}},
    {build_calls_state, 2, {{build_nodes, 0}, {-1, 1680}}, {build_state, 0}},
    {build_calls_reserve, 1, {{-1, 32}}, {-1, 0}},
    {build_calls_state, 2, {{build_nodes, 0}, {-1, 1680}}, {build_state, 0}},
    {build_calls_reserve, 1, {{-1, 32}}, {build_emitter, 0}},
    {build_calls_init,
     5,
     {{build_emitter, 0}, {build_unit, 0}, {-1, 872970}, {-1, 4294967166}, {-1, 13}},
     {build_emitter, 0}},
    {build_calls_state, 2, {{build_nodes, 0}, {-1, 1680}}, {build_state, 0}},
    {build_calls_reserve, 1, {{-1, 32}}, {build_emitter, 0}},
    {build_calls_init,
     5,
     {{build_emitter, 0}, {build_unit, 0}, {-1, 1179648}, {-1, 4294967166}, {-1, 4}},
     {build_emitter, 0}},
    {build_calls_state, 2, {{build_nodes, 0}, {-1, 1680}}, {build_state, 0}},
    {build_calls_reserve, 1, {{-1, 32}}, {build_emitter, 0}},
    {build_calls_init,
     5,
     {{build_emitter, 0}, {build_unit, 0}, {-1, 3221225472}, {-1, 4294967166}, {-1, 4294950912}},
     {build_emitter, 0}},
    {build_calls_state, 2, {{build_nodes, 0}, {-1, 1680}}, {build_state, 0}},
    {build_calls_reserve, 1, {{-1, 32}}, {build_emitter, 0}},
    {build_calls_init,
     5,
     {{build_emitter, 0}, {build_unit, 0}, {-1, 3221225473}, {-1, 4294967166}, {-1, 1}},
     {build_emitter, 0}},
};

// End of reference cases xghygnkhgg.
// Reference cases, generated: set rmmppgqrvs, 4 cases. Do not edit by hand.
enum CountBuffer : int8_t { count_nodes };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CountRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CountCase {
    const char* name{};
    CountRef arg_0{};
    CountRef nodes_sibling{};
    CountRef nodes_child{};
    CountRef nodes_other{};
    uint32_t result{};
};

inline constexpr CountCase count_cases[] = {
    {"leaf", {count_nodes, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 1u},
    {"branch", {count_nodes, 0}, {count_nodes, 104}, {count_nodes, 52}, {count_nodes, 156}, 4u},
    {"subtree", {count_nodes, 52}, {count_nodes, 104}, {count_nodes, 52}, {count_nodes, 156}, 2u},
    {"siblings", {count_nodes, 0}, {count_nodes, 52}, {-1, 0}, {count_nodes, 104}, 3u},
};

// End of reference cases rmmppgqrvs.
// Reference cases, generated: set hrpnxrtmnk, 5 cases. Do not edit by hand.
enum LinkBuffer : int8_t { link_state, link_nodes };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LinkRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LinkCase {
    const char* name{};
    LinkRef arg_0{};
    LinkRef arg_1{};
    uint32_t parent{};
    int32_t state_count{};
    LinkRef state_m0{};
    LinkRef state_m1{};
    LinkRef state_m2{};
    LinkRef state_m3{};
    LinkRef state_m4{};
    uint32_t state_old[3]{};
    LinkRef nodes_sibling{};
    LinkRef nodes_child{};
    LinkRef nodes_other{};
    LinkRef result{};
    /// Index into link_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr LinkCase link_cases[] = {
    {"permuted",
     {link_state, 0},
     {link_nodes, 0},
     73u,
     5,
     {link_nodes, 52},
     {link_nodes, 0},
     {link_nodes, 156},
     {link_nodes, 104},
     {link_nodes, 0},
     {5u, 6u, 7u},
     {link_nodes, 104},
     {link_nodes, 52},
     {link_nodes, 156},
     {link_state, 684},
     0,
     17},
    {"missing branch",
     {link_state, 0},
     {link_nodes, 0},
     0u,
     2,
     {link_nodes, 0},
     {link_nodes, 156},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {5u, 6u, 7u},
     {link_nodes, 104},
     {link_nodes, 52},
     {link_nodes, 156},
     {link_state, 460},
     17,
     0},
    {"absent",
     {link_state, 0},
     {link_nodes, 0},
     5u,
     2,
     {link_nodes, 52},
     {link_nodes, 104},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {5u, 6u, 7u},
     {link_nodes, 104},
     {link_nodes, 52},
     {link_nodes, 156},
     {-1, 0},
     17,
     0},
    {"empty",
     {link_state, 0},
     {link_nodes, 0},
     0u,
     0,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {5u, 6u, 7u},
     {link_nodes, 104},
     {link_nodes, 52},
     {link_nodes, 156},
     {-1, 0},
     17,
     0},
    {"clear links",
     {link_state, 0},
     {link_nodes, 0},
     33u,
     5,
     {link_nodes, 52},
     {link_nodes, 104},
     {link_nodes, 52},
     {link_nodes, 156},
     {link_nodes, 0},
     {5u, 6u, 7u},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {link_state, 684},
     17,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LinkChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LinkChange link_changes[] = {
    {link_state, 504, 0x3c}, {link_state, 505, 0x12}, {link_state, 507, 0x38},
    {link_state, 512, 0xac}, {link_state, 513, 0x12}, {link_state, 515, 0x38},
    {link_state, 624, 0xac}, {link_state, 625, 0x12}, {link_state, 627, 0x38},
    {link_state, 680, 0x49}, {link_state, 728, 0x74}, {link_state, 729, 0x12},
    {link_state, 731, 0x38}, {link_state, 732, 0xcc}, {link_state, 733, 0x11},
    {link_state, 735, 0x38}, {link_state, 736, 0x49}, {link_state, 728, 0x00},
    {link_state, 732, 0x00}, {link_state, 736, 0x21},
};

// End of reference cases hrpnxrtmnk.
// Reference cases, generated: set yksgrzhyjw, 3 cases. Do not edit by hand.
enum ReleaseBuffer : int8_t { release_state, release_emitters };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseCase {
    const char* name{};
    ReleaseRef arg_0{};
    int32_t state_count{};
    ReleaseRef state_emitters[5]{};
    uint32_t state_first{};
    uint32_t state_second{};
    uint32_t state_third{};
    ReleaseRef emitters_tables[5]{};
    /// Index into release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseCase release_cases[] = {
    {"all",
     {release_state, 0},
     3,
     {{release_emitters, 0},
      {release_emitters, 4},
      {release_emitters, 8},
      {release_emitters, 12},
      {release_emitters, 16}},
     73u,
     71u,
     75u,
     {{release_emitters, 20},
      {release_emitters, 20},
      {release_emitters, 20},
      {release_emitters, 20},
      {release_emitters, 20}},
     0,
     13},
    {"some",
     {release_state, 0},
     1,
     {{-1, 0}, {release_emitters, 4}, {-1, 0}, {release_emitters, 12}, {-1, 0}},
     73u,
     71u,
     75u,
     {{release_emitters, 20},
      {release_emitters, 20},
      {release_emitters, 20},
      {release_emitters, 20},
      {release_emitters, 20}},
     13,
     8},
    {"none",
     {release_state, 0},
     0,
     {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     73u,
     71u,
     75u,
     {{release_emitters, 20},
      {release_emitters, 20},
      {release_emitters, 20},
      {release_emitters, 20},
      {release_emitters, 20}},
     21,
     5},
};

enum ReleaseCalled : uint8_t { release_calls_drop, release_calls_surface, release_calls_free };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseCall {
    ReleaseCalled called{};
    uint8_t argument_count{};
    ReleaseRef arguments[2]{};
    ReleaseRef result{};
};

inline constexpr ReleaseCall release_calls[] = {
    {release_calls_drop, 2, {{release_emitters, 0}, {-1, 1}}, {-1, 0}},
    {release_calls_drop, 2, {{release_emitters, 4}, {-1, 1}}, {-1, 0}},
    {release_calls_drop, 2, {{release_emitters, 8}, {-1, 1}}, {-1, 0}},
    {release_calls_drop, 2, {{release_emitters, 12}, {-1, 1}}, {-1, 0}},
    {release_calls_drop, 2, {{release_emitters, 16}, {-1, 1}}, {-1, 0}},
    {release_calls_surface, 1, {{release_state, 36}}, {-1, 0}},
    {release_calls_surface, 1, {{release_state, 120}}, {-1, 0}},
    {release_calls_surface, 1, {{release_state, 204}}, {-1, 0}},
    {release_calls_surface, 1, {{release_state, 288}}, {-1, 0}},
    {release_calls_free, 1, {{-1, 73}}, {-1, 0}},
    {release_calls_free, 1, {{-1, 71}}, {-1, 0}},
    {release_calls_free, 1, {{-1, 75}}, {-1, 0}},
    {release_calls_free, 1, {{release_state, 0}}, {-1, 0}},
    {release_calls_drop, 2, {{release_emitters, 4}, {-1, 1}}, {-1, 0}},
    {release_calls_drop, 2, {{release_emitters, 12}, {-1, 1}}, {-1, 0}},
    {release_calls_surface, 1, {{release_state, 36}}, {-1, 0}},
    {release_calls_surface, 1, {{release_state, 120}}, {-1, 0}},
    {release_calls_surface, 1, {{release_state, 204}}, {-1, 0}},
    {release_calls_surface, 1, {{release_state, 288}}, {-1, 0}},
    {release_calls_free, 1, {{-1, 73}}, {-1, 0}},
    {release_calls_free, 1, {{release_state, 0}}, {-1, 0}},
    {release_calls_surface, 1, {{release_state, 36}}, {-1, 0}},
    {release_calls_surface, 1, {{release_state, 120}}, {-1, 0}},
    {release_calls_surface, 1, {{release_state, 204}}, {-1, 0}},
    {release_calls_surface, 1, {{release_state, 288}}, {-1, 0}},
    {release_calls_free, 1, {{release_state, 0}}, {-1, 0}},
};

// End of reference cases yksgrzhyjw.
// Reference cases, generated: set vmmgzvmtnm, 5 cases. Do not edit by hand.
enum RestoreBuffer : int8_t {
    restore_object,
    restore_pieces,
    restore_nodes,
    restore_points,
    restore_source
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RestoreRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RestoreCase {
    const char* name{};
    RestoreRef arg_0{};
    RestoreRef arg_1{};
    uint32_t force{};
    uint32_t object_draw{};
    RestoreRef pieces_model{};
    int32_t pieces_centre[3]{};
    RestoreRef pieces_points{};
    uint16_t pieces_stamp{};
    uint16_t pieces_flags{};
    RestoreRef pieces_sibling{};
    RestoreRef pieces_child{};
    RestoreRef pieces_other{};
    int32_t pieces_child_centre[3]{};
    uint16_t pieces_child_stamp{};
    uint16_t pieces_child_flags{};
    RestoreRef pieces_peer{};
    int32_t pieces_peer_centre[3]{};
    uint16_t pieces_peer_stamp{};
    int32_t nodes_count{};
    int32_t nodes_offset[3]{};
    RestoreRef nodes_points{};
    int32_t points_values[6]{};
    int32_t source_values[6]{};
    /// Index into restore_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RestoreCase restore_cases[] = {
    {"one point",
     {restore_object, 0},
     {restore_pieces, 0},
     0u,
     37u,
     {restore_nodes, 0},
     {11, -12, 9},
     {restore_points, 0},
     0u,
     2u,
     {restore_pieces, 112},
     {restore_pieces, 56},
     {restore_nodes, 52},
     {-2, 3, 4},
     13u,
     0u,
     {restore_nodes, 104},
     {2, 1, 7},
     22u,
     1,
     {0, 0, 0},
     {restore_source, 0},
     {0, 0, 0, 0, 0, 0},
     {1, -2, 3, 4, 8, 6},
     0,
     20},
    {"child inherits",
     {restore_object, 0},
     {restore_pieces, 0},
     0u,
     37u,
     {restore_nodes, 0},
     {11, -12, 9},
     {restore_points, 0},
     0u,
     1u,
     {restore_pieces, 112},
     {restore_pieces, 56},
     {restore_nodes, 52},
     {-2, 3, 4},
     13u,
     2u,
     {restore_nodes, 104},
     {2, 1, 7},
     22u,
     2,
     {0, 0, 0},
     {restore_source, 0},
     {0, 0, 0, 0, 0, 0},
     {1, -2, 3, 4, 8, 6},
     20,
     23},
    {"peer independent",
     {restore_object, 0},
     {restore_pieces, 0},
     0u,
     37u,
     {restore_nodes, 0},
     {11, -12, 9},
     {restore_points, 0},
     0u,
     1u,
     {restore_pieces, 112},
     {restore_pieces, 56},
     {restore_nodes, 52},
     {-2, 3, 4},
     13u,
     4u,
     {restore_nodes, 104},
     {2, 1, 7},
     22u,
     2,
     {0, 0, 0},
     {restore_source, 0},
     {0, 0, 0, 0, 0, 0},
     {1, -2, 3, 4, 8, 6},
     43,
     22},
    {"cached",
     {restore_object, 0},
     {restore_pieces, 0},
     0u,
     37u,
     {restore_nodes, 0},
     {11, -12, 9},
     {restore_points, 0},
     2u,
     2u,
     {restore_pieces, 112},
     {restore_pieces, 56},
     {restore_nodes, 52},
     {-2, 3, 4},
     13u,
     2u,
     {restore_nodes, 104},
     {2, 1, 7},
     22u,
     2,
     {0, 0, 0},
     {restore_source, 0},
     {0, 0, 0, 0, 0, 0},
     {1, -2, 3, 4, 8, 6},
     65,
     0},
    {"force all",
     {restore_object, 0},
     {restore_pieces, 0},
     1u,
     37u,
     {restore_nodes, 0},
     {11, -12, 9},
     {restore_points, 0},
     12u,
     2u,
     {restore_pieces, 112},
     {restore_pieces, 56},
     {restore_nodes, 52},
     {-2, 3, 4},
     13u,
     4u,
     {restore_nodes, 104},
     {2, 1, 7},
     22u,
     2,
     {0, 0, 0},
     {restore_source, 0},
     {0, 0, 0, 0, 0, 0},
     {1, -2, 3, 4, 8, 6},
     65,
     28},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RestoreChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RestoreChange restore_changes[] = {
    {restore_object, 4, 0x00},   {restore_pieces, 24, 0x00},  {restore_pieces, 28, 0x00},
    {restore_pieces, 29, 0x00},  {restore_pieces, 30, 0x00},  {restore_pieces, 31, 0x00},
    {restore_pieces, 32, 0x00},  {restore_pieces, 80, 0x00},  {restore_pieces, 81, 0x00},
    {restore_pieces, 82, 0x00},  {restore_pieces, 83, 0x00},  {restore_pieces, 84, 0x00},
    {restore_pieces, 88, 0x00},  {restore_pieces, 96, 0x00},  {restore_points, 0, 0x01},
    {restore_points, 4, 0xfe},   {restore_points, 5, 0xff},   {restore_points, 6, 0xff},
    {restore_points, 7, 0xff},   {restore_points, 8, 0x03},   {restore_object, 4, 0x00},
    {restore_pieces, 24, 0x00},  {restore_pieces, 28, 0x00},  {restore_pieces, 29, 0x00},
    {restore_pieces, 30, 0x00},  {restore_pieces, 31, 0x00},  {restore_pieces, 32, 0x00},
    {restore_pieces, 80, 0x00},  {restore_pieces, 81, 0x00},  {restore_pieces, 82, 0x00},
    {restore_pieces, 83, 0x00},  {restore_pieces, 84, 0x00},  {restore_pieces, 88, 0x00},
    {restore_pieces, 96, 0x00},  {restore_points, 0, 0x01},   {restore_points, 4, 0xfe},
    {restore_points, 5, 0xff},   {restore_points, 6, 0xff},   {restore_points, 7, 0xff},
    {restore_points, 8, 0x03},   {restore_points, 12, 0x04},  {restore_points, 16, 0x08},
    {restore_points, 20, 0x06},  {restore_pieces, 24, 0x00},  {restore_pieces, 28, 0x00},
    {restore_pieces, 29, 0x00},  {restore_pieces, 30, 0x00},  {restore_pieces, 31, 0x00},
    {restore_pieces, 32, 0x00},  {restore_pieces, 80, 0x00},  {restore_pieces, 81, 0x00},
    {restore_pieces, 82, 0x00},  {restore_pieces, 83, 0x00},  {restore_pieces, 84, 0x00},
    {restore_pieces, 88, 0x00},  {restore_pieces, 96, 0x00},  {restore_points, 0, 0x01},
    {restore_points, 4, 0xfe},   {restore_points, 5, 0xff},   {restore_points, 6, 0xff},
    {restore_points, 7, 0xff},   {restore_points, 8, 0x03},   {restore_points, 12, 0x04},
    {restore_points, 16, 0x08},  {restore_points, 20, 0x06},  {restore_object, 4, 0x00},
    {restore_pieces, 24, 0x00},  {restore_pieces, 28, 0x00},  {restore_pieces, 29, 0x00},
    {restore_pieces, 30, 0x00},  {restore_pieces, 31, 0x00},  {restore_pieces, 32, 0x00},
    {restore_pieces, 40, 0x00},  {restore_pieces, 80, 0x00},  {restore_pieces, 81, 0x00},
    {restore_pieces, 82, 0x00},  {restore_pieces, 83, 0x00},  {restore_pieces, 84, 0x00},
    {restore_pieces, 88, 0x00},  {restore_pieces, 96, 0x00},  {restore_pieces, 136, 0x00},
    {restore_pieces, 140, 0x00}, {restore_pieces, 144, 0x00}, {restore_pieces, 152, 0x00},
    {restore_points, 0, 0x01},   {restore_points, 4, 0xfe},   {restore_points, 5, 0xff},
    {restore_points, 6, 0xff},   {restore_points, 7, 0xff},   {restore_points, 8, 0x03},
    {restore_points, 12, 0x04},  {restore_points, 16, 0x08},  {restore_points, 20, 0x06},
};

// End of reference cases vmmgzvmtnm.
// Reference cases, generated: set sgjxqvmyqz, 4 cases. Do not edit by hand.
enum RotateBuffer : int8_t { rotate_unit, rotate_state, rotate_nodes };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RotateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RotateCase {
    const char* name{};
    RotateRef arg_0{};
    uint16_t unit_angles[3]{};
    RotateRef unit_machine{};
    uint32_t state_draw{};
    uint32_t state_dirty{};
    int16_t state_angles[3]{};
    RotateRef state_root{};
    RotateRef state_model{};
    int32_t state_offset[3]{};
    uint16_t state_stamp{};
    uint16_t state_flags{};
    int32_t nodes_count{};
    int32_t nodes_offset[3]{};
    RotateRef nodes_points{};
    /// Index into rotate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into rotate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RotateCase rotate_cases[] = {
    {"clean",
     {rotate_unit, 0},
     {2u, 3u, 4u},
     {rotate_state, 0},
     3u,
     0u,
     {-1, 2, 3},
     {rotate_state, 460},
     {rotate_nodes, 0},
     {5, 7, 9},
     12u,
     2u,
     0,
     {0, 0, 0},
     {-1, 0},
     0,
     0,
     0,
     0},
    {"turn",
     {rotate_unit, 0},
     {15678u, 40000u, 65533u},
     {rotate_state, 0},
     3u,
     0u,
     {-1, 2, 3},
     {rotate_state, 460},
     {rotate_nodes, 0},
     {5, 7, 9},
     8u,
     2u,
     0,
     {0, 0, 0},
     {-1, 0},
     0,
     14,
     0,
     2},
    {"already dirty",
     {rotate_unit, 0},
     {0u, 3u, 4u},
     {rotate_state, 0},
     3u,
     3u,
     {-1, 2, 3},
     {rotate_state, 460},
     {rotate_nodes, 0},
     {5, 7, 9},
     12u,
     2u,
     0,
     {0, 0, 0},
     {-1, 0},
     14,
     2,
     2,
     2},
    {"dirty root",
     {rotate_unit, 0},
     {0u, 3u, 4u},
     {rotate_state, 0},
     3u,
     1u,
     {-1, 2, 3},
     {rotate_state, 460},
     {rotate_nodes, 0},
     {5, 7, 9},
     0u,
     2u,
     0,
     {0, 0, 0},
     {-1, 0},
     16,
     9,
     4,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RotateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RotateChange rotate_changes[] = {
    {rotate_state, 4, 0x00},   {rotate_state, 448, 0x3e}, {rotate_state, 449, 0x3d},
    {rotate_state, 450, 0x40}, {rotate_state, 451, 0x9c}, {rotate_state, 452, 0xfd},
    {rotate_state, 453, 0xff}, {rotate_state, 484, 0x02}, {rotate_state, 488, 0xfd},
    {rotate_state, 489, 0xff}, {rotate_state, 490, 0xff}, {rotate_state, 491, 0xff},
    {rotate_state, 492, 0x05}, {rotate_state, 500, 0x01}, {rotate_state, 8, 0x00},
    {rotate_state, 500, 0x0d}, {rotate_state, 4, 0x00},   {rotate_state, 8, 0x00},
    {rotate_state, 484, 0x02}, {rotate_state, 488, 0xfd}, {rotate_state, 489, 0xff},
    {rotate_state, 490, 0xff}, {rotate_state, 491, 0xff}, {rotate_state, 492, 0x05},
    {rotate_state, 500, 0x01},
};

enum RotateCalled : uint8_t { rotate_calls_affine };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RotateCall {
    RotateCalled called{};
    uint8_t argument_count{};
    RotateRef arguments[8]{};
    RotateRef result{};
};

inline constexpr RotateCall rotate_calls[] = {
    {rotate_calls_affine,
     8,
     {{-2, 0},
      {-1, 1086918016},
      {-1, 3228921819},
      {-1, 1069573604},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-2, 0}},
     {-1, 0}},
    {rotate_calls_affine,
     8,
     {{-2, 0},
      {-1, 0},
      {-1, 2147483648},
      {-1, 0},
      {-1, 1084227584},
      {-1, 1088421888},
      {-1, 1091567616},
      {-2, 0}},
     {-1, 0}},
    {rotate_calls_affine,
     8,
     {{-2, 0},
      {-1, 966183908},
      {-1, 3108573147},
      {-1, 1086918418},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-2, 0}},
     {-1, 0}},
    {rotate_calls_affine,
     8,
     {{-2, 0},
      {-1, 0},
      {-1, 2147483648},
      {-1, 0},
      {-1, 1084227584},
      {-1, 1088421888},
      {-1, 1091567616},
      {-2, 0}},
     {-1, 0}},
    {rotate_calls_affine,
     8,
     {{-2, 0},
      {-1, 966183908},
      {-1, 3108573147},
      {-1, 1086918418},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-2, 0}},
     {-1, 0}},
    {rotate_calls_affine,
     8,
     {{-2, 0},
      {-1, 0},
      {-1, 2147483648},
      {-1, 0},
      {-1, 1084227584},
      {-1, 1088421888},
      {-1, 1091567616},
      {-2, 0}},
     {-1, 0}},
};

// End of reference cases sgjxqvmyqz.
// Reference cases, generated: set npmxmqpxqn, 2 cases. Do not edit by hand.
enum StampBuffer : int8_t { stamp_pieces };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StampRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StampCase {
    const char* name{};
    StampRef arg_0{};
    uint16_t pieces_stamp{};
    StampRef pieces_sibling{};
    StampRef pieces_child{};
    uint16_t pieces_branch{};
    StampRef pieces_other{};
    uint16_t pieces_last{};
    /// Index into stamp_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr StampCase stamp_cases[] = {
    {"wrap",
     {stamp_pieces, 0},
     65535u,
     {stamp_pieces, 112},
     {stamp_pieces, 56},
     255u,
     {stamp_pieces, 168},
     47u,
     0,
     6},
    {"single", {stamp_pieces, 0}, 32767u, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 0u, 6, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StampChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StampChange stamp_changes[] = {
    {stamp_pieces, 40, 0x00},
    {stamp_pieces, 41, 0x00},
    {stamp_pieces, 96, 0x00},
    {stamp_pieces, 97, 0x01},
    {stamp_pieces, 152, 0x30},
    {stamp_pieces, 208, 0x01},
    {stamp_pieces, 40, 0x00},
    {stamp_pieces, 41, 0x80},
};

// End of reference cases npmxmqpxqn.
// Reference cases, generated: set grwjvxgjjw, 4 cases. Do not edit by hand.
enum TransformBuffer : int8_t {
    transform_pieces,
    transform_basis,
    transform_nodes,
    transform_points
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TransformRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TransformCase {
    const char* name{};
    TransformRef arg_0{};
    TransformRef arg_1{};
    TransformRef pieces_model{};
    int32_t pieces_centre[3]{};
    TransformRef pieces_points{};
    uint16_t pieces_stamp{};
    uint16_t pieces_flags{};
    TransformRef pieces_sibling{};
    TransformRef pieces_child{};
    TransformRef pieces_other{};
    int32_t pieces_child_centre[3]{};
    uint16_t pieces_child_stamp{};
    uint16_t pieces_child_flags{};
    TransformRef pieces_peer{};
    int32_t pieces_peer_centre[3]{};
    uint16_t pieces_peer_stamp{};
    int32_t pieces_offset[3]{};
    int16_t pieces_angles[3]{};
    /// Bit pattern.
    uint32_t basis_values[12]{};
    int32_t nodes_count{};
    int32_t nodes_offset[3]{};
    TransformRef nodes_points{};
    int32_t points_values[6]{};
    /// Index into transform_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into transform_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr TransformCase transform_cases[] = {
    {"one point",
     {transform_pieces, 0},
     {transform_basis, 0},
     {transform_nodes, 0},
     {2, -3, 4},
     {transform_points, 0},
     0u,
     0u,
     {transform_pieces, 112},
     {transform_pieces, 56},
     {transform_nodes, 52},
     {-2, 3, 4},
     13u,
     0u,
     {transform_nodes, 104},
     {2, 1, 7},
     22u,
     {14, -8, 43},
     {-1, -17000, 13107},
     {0x3f800000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x3f800000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x3f800000u,
      0x40800000u,
      0x40e00000u,
      0x3f800000u},
     1,
     {2147483644, 107, -128},
     {-1, 0},
     {1, 3, 2, 5, 6, 7},
     0,
     11,
     0,
     3},
    {"compose",
     {transform_pieces, 0},
     {transform_basis, 0},
     {transform_nodes, 0},
     {7, 2, -19},
     {transform_points, 0},
     0u,
     0u,
     {transform_pieces, 112},
     {transform_pieces, 56},
     {transform_nodes, 52},
     {-2, 3, 4},
     13u,
     0u,
     {transform_nodes, 104},
     {2, 1, 7},
     22u,
     {14, -8, 43},
     {-1, -17000, 13107},
     {0x3f800000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x3f800000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x3f800000u,
      0x40800000u,
      0x40e00000u,
      0x3f800000u},
     2,
     {2147483644, 107, -128},
     {-1, 0},
     {3, -2, 9, 17, 6, -1},
     11,
     21,
     3,
     3},
    {"cached",
     {transform_pieces, 0},
     {transform_basis, 0},
     {transform_nodes, 0},
     {1, 2, 3},
     {transform_points, 0},
     45u,
     0u,
     {transform_pieces, 112},
     {transform_pieces, 56},
     {transform_nodes, 52},
     {-2, 3, 4},
     13u,
     0u,
     {transform_nodes, 104},
     {2, 1, 7},
     22u,
     {14, -8, 43},
     {-1, -17000, 13107},
     {0x3f800000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x3f800000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x3f800000u,
      0x40800000u,
      0x40e00000u,
      0x3f800000u},
     2,
     {2147483644, 107, -128},
     {-1, 0},
     {1, 2, 3, 4, 5, 6},
     32,
     0,
     6,
     3},
    {"precision",
     {transform_pieces, 0},
     {transform_basis, 0},
     {transform_nodes, 0},
     {0, 0, 134217731},
     {transform_points, 0},
     0u,
     0u,
     {transform_pieces, 112},
     {transform_pieces, 56},
     {transform_nodes, 52},
     {-2, 3, 4},
     13u,
     0u,
     {transform_nodes, 104},
     {2, 1, 7},
     22u,
     {14, -8, 43},
     {-1, -17000, 13107},
     {0x3f800000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x3f800000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x3f800000u,
      0x40800000u,
      0x40e00000u,
      0x3f800000u},
     2,
     {2147483644, 107, -128},
     {-1, 0},
     {16777217, -30, 7, -2000000000, 2000000003, 2000000000},
     32,
     29,
     9,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TransformChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr TransformChange transform_changes[] = {
    {transform_pieces, 24, 0x03}, {transform_pieces, 28, 0x02}, {transform_pieces, 29, 0x00},
    {transform_pieces, 30, 0x00}, {transform_pieces, 31, 0x00}, {transform_points, 0, 0x04},
    {transform_points, 4, 0xfd},  {transform_points, 5, 0xff},  {transform_points, 6, 0xff},
    {transform_points, 7, 0xff},  {transform_points, 8, 0x08},  {transform_pieces, 24, 0x04},
    {transform_pieces, 28, 0xf0}, {transform_pieces, 29, 0xff}, {transform_pieces, 30, 0xff},
    {transform_pieces, 31, 0xff}, {transform_pieces, 32, 0xfc}, {transform_points, 0, 0x04},
    {transform_points, 4, 0x06},  {transform_points, 5, 0x00},  {transform_points, 6, 0x00},
    {transform_points, 7, 0x00},  {transform_points, 8, 0x08},  {transform_points, 12, 0x0c},
    {transform_points, 16, 0xfe}, {transform_points, 17, 0xff}, {transform_points, 18, 0xff},
    {transform_points, 19, 0xff}, {transform_points, 20, 0x07}, {transform_points, 21, 0x00},
    {transform_points, 22, 0x00}, {transform_points, 23, 0x00}, {transform_pieces, 24, 0x02},
    {transform_pieces, 27, 0x01}, {transform_pieces, 31, 0x06}, {transform_pieces, 32, 0x06},
    {transform_pieces, 35, 0x04}, {transform_points, 0, 0xfc},  {transform_points, 1, 0xff},
    {transform_points, 2, 0x7f},  {transform_points, 3, 0x00},  {transform_points, 4, 0x12},
    {transform_points, 5, 0x00},  {transform_points, 6, 0x40},  {transform_points, 7, 0x00},
    {transform_points, 8, 0xf2},  {transform_points, 9, 0xff},  {transform_points, 10, 0xdf},
    {transform_points, 11, 0xff}, {transform_points, 12, 0x80}, {transform_points, 13, 0x4d},
    {transform_points, 14, 0x19}, {transform_points, 15, 0xf1}, {transform_points, 16, 0xfc},
    {transform_points, 17, 0xff}, {transform_points, 18, 0xff}, {transform_points, 19, 0xff},
    {transform_points, 20, 0x87}, {transform_points, 21, 0xab}, {transform_points, 22, 0xe9},
    {transform_points, 23, 0xa3},
};

enum TransformCalled : uint8_t { transform_calls_affine };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TransformCall {
    TransformCalled called{};
    uint8_t argument_count{};
    TransformRef arguments[8]{};
    TransformRef result{};
};

inline constexpr TransformCall transform_calls[] = {
    {transform_calls_affine,
     8,
     {{-2, 0},
      {-1, 1086918418},
      {-1, 3230984214},
      {-1, 1067505883},
      {-1, 3472883712},
      {-1, 1120272384},
      {-1, 3265921024},
      {transform_basis, 0}},
     {-1, 0}},
    {transform_calls_affine,
     8,
     {{-2, 0}, {-1, 0}, {-1, 2147483648}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {transform_basis, 0}},
     {-1, 0}},
    {transform_calls_affine,
     8,
     {{-2, 0}, {-1, 0}, {-1, 2147483648}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-2, 0}},
     {-1, 0}},
    {transform_calls_affine,
     8,
     {{-2, 0},
      {-1, 1086918418},
      {-1, 3230984214},
      {-1, 1067505883},
      {-1, 3472883712},
      {-1, 1120272384},
      {-1, 3265921024},
      {transform_basis, 0}},
     {-1, 0}},
    {transform_calls_affine,
     8,
     {{-2, 0}, {-1, 0}, {-1, 2147483648}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {transform_basis, 0}},
     {-1, 0}},
    {transform_calls_affine,
     8,
     {{-2, 0}, {-1, 0}, {-1, 2147483648}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-2, 0}},
     {-1, 0}},
    {transform_calls_affine,
     8,
     {{-2, 0},
      {-1, 1086918418},
      {-1, 3230984214},
      {-1, 1067505883},
      {-1, 3472883712},
      {-1, 1120272384},
      {-1, 3265921024},
      {transform_basis, 0}},
     {-1, 0}},
    {transform_calls_affine,
     8,
     {{-2, 0}, {-1, 0}, {-1, 2147483648}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {transform_basis, 0}},
     {-1, 0}},
    {transform_calls_affine,
     8,
     {{-2, 0}, {-1, 0}, {-1, 2147483648}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-2, 0}},
     {-1, 0}},
    {transform_calls_affine,
     8,
     {{-2, 0},
      {-1, 1086918418},
      {-1, 3230984214},
      {-1, 1067505883},
      {-1, 3472883712},
      {-1, 1120272384},
      {-1, 3265921024},
      {transform_basis, 0}},
     {-1, 0}},
    {transform_calls_affine,
     8,
     {{-2, 0}, {-1, 0}, {-1, 2147483648}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {transform_basis, 0}},
     {-1, 0}},
    {transform_calls_affine,
     8,
     {{-2, 0}, {-1, 0}, {-1, 2147483648}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-2, 0}},
     {-1, 0}},
};
// End of reference cases grwjvxgjjw.

// Reference cases, generated: set pkmxxhtyty, 1 case. Do not edit by hand.
enum ConstructBuffer : int8_t {
    construct_state,
    construct_nodes,
    construct_unit,
    construct_definition,
    construct_sequence,
    construct_script,
    construct_names,
    construct_text,
    construct_emitter,
    construct_head
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ConstructRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ConstructCase {
    const char* name{};
    ConstructRef arg_0{};
    ConstructRef arg_1{};
    ConstructRef arg_2{};
    ConstructRef nodes_first{};
    ConstructRef nodes_child{};
    ConstructRef nodes_second{};
    ConstructRef unit_definition{};
    uint32_t unit_flags{};
    uint32_t definition_side{};
    int32_t definition_low[3]{};
    int32_t definition_high[3]{};
    uint8_t definition_bm{};
    uint32_t definition_traits{};
    ConstructRef definition_shadow{};
    uint16_t sequence_count{};
    uint16_t sequence_repeat{};
    uint16_t sequence_delay{};
    int32_t script_count{};
    ConstructRef script_table{};
    ConstructRef names_slots[2]{};
    uint32_t text_words[4]{};
    ConstructRef emitter_head{};
    uint32_t emitter_count{};
    ConstructRef head_links[2]{};
    uint8_t detail{};
    int32_t low{};
    int32_t high{};
    ConstructRef pool{};
    ConstructRef result{};
    /// Index into construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into construct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ConstructCase construct_cases[] = {
    {"shadow and swap",
     {construct_nodes, 0},
     {construct_script, 0},
     {construct_unit, 0},
     {construct_text, 0},
     {construct_nodes, 52},
     {construct_text, 4},
     {construct_definition, 0},
     0u,
     1512u,
     {-1, 7, -3},
     {786432, -123, 1048574},
     0u,
     0u,
     {construct_sequence, 0},
     2u,
     259u,
     9u,
     2,
     {construct_names, 0},
     {{construct_text, 8}, {construct_text, 12}},
     {6647375u, 7305076u, 5199700u, 6647407u},
     {-1, 0},
     17u,
     {{-1, 0}, {-1, 0}},
     0u,
     1,
     5,
     {construct_head, 0},
     {construct_state, 0},
     0,
     49,
     0,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ConstructChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ConstructChange construct_changes[] = {
    {construct_state, 0, 0x02},    {construct_state, 8, 0x01},    {construct_state, 13, 0x14},
    {construct_state, 15, 0x38},   {construct_state, 21, 0x01},   {construct_state, 373, 0x1d},
    {construct_state, 375, 0x38},  {construct_state, 434, 0x09},  {construct_state, 436, 0x03},
    {construct_state, 441, 0x19},  {construct_state, 443, 0x38},  {construct_state, 444, 0x90},
    {construct_state, 445, 0x06},  {construct_state, 456, 0x04},  {construct_state, 457, 0x12},
    {construct_state, 459, 0x38},  {construct_state, 460, 0x34},  {construct_state, 461, 0x13},
    {construct_state, 463, 0x38},  {construct_state, 496, 0x09},  {construct_state, 497, 0x03},
    {construct_state, 512, 0x04},  {construct_state, 513, 0x12},  {construct_state, 515, 0x38},
    {construct_state, 517, 0x13},  {construct_state, 519, 0x38},  {construct_state, 552, 0xdf},
    {construct_state, 553, 0x02},  {construct_state, 564, 0xcc},  {construct_state, 565, 0x11},
    {construct_state, 567, 0x38},  {construct_emitter, 0, 0x10},  {construct_emitter, 1, 0x4a},
    {construct_emitter, 2, 0xc5},  {construct_emitter, 9, 0x1e},  {construct_emitter, 11, 0x38},
    {construct_emitter, 12, 0x00}, {construct_emitter, 16, 0x0a}, {construct_emitter, 21, 0x14},
    {construct_emitter, 23, 0x38}, {construct_emitter, 26, 0x0a}, {construct_emitter, 28, 0x7e},
    {construct_emitter, 29, 0xff}, {construct_emitter, 30, 0xff}, {construct_emitter, 31, 0xff},
    {construct_head, 1, 0x1e},     {construct_head, 3, 0x38},     {construct_head, 5, 0x1e},
    {construct_head, 7, 0x38},
};

enum ConstructCalled : uint8_t { construct_calls_state, construct_calls_reserve };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ConstructCall {
    ConstructCalled called{};
    uint8_t argument_count{};
    ConstructRef arguments[2]{};
    ConstructRef result{};
};

inline constexpr ConstructCall construct_calls[] = {
    {construct_calls_state, 2, {{construct_nodes, 0}, {-1, 1680}}, {construct_state, 0}},
    {construct_calls_reserve, 1, {{-1, 32}}, {construct_emitter, 0}},
};
// End of reference cases pkmxxhtyty.

/// Slots of the case buffers. Each buffer has a gap before the next one.
// clang-format off
// Reference cases, generated: set tznyzzhrkr, 1 case. Do not edit by hand.
enum ModelIdentityBuffer : int8_t { model_identity_output_matrix };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ModelIdentityRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ModelIdentityCase {
    ModelIdentityRef output{};
    /// Index into model_identity_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ModelIdentityCase model_identity_cases[] = {
    {{model_identity_output_matrix, 0}, 0, 48},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ModelIdentityChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ModelIdentityChange model_identity_changes[] = {
    {model_identity_output_matrix, 0, 0x00},
    {model_identity_output_matrix, 1, 0x00},
    {model_identity_output_matrix, 2, 0x80},
    {model_identity_output_matrix, 3, 0x3f},
    {model_identity_output_matrix, 4, 0x00},
    {model_identity_output_matrix, 5, 0x00},
    {model_identity_output_matrix, 6, 0x00},
    {model_identity_output_matrix, 7, 0x00},
    {model_identity_output_matrix, 8, 0x00},
    {model_identity_output_matrix, 9, 0x00},
    {model_identity_output_matrix, 10, 0x00},
    {model_identity_output_matrix, 11, 0x00},
    {model_identity_output_matrix, 12, 0x00},
    {model_identity_output_matrix, 13, 0x00},
    {model_identity_output_matrix, 14, 0x00},
    {model_identity_output_matrix, 15, 0x00},
    {model_identity_output_matrix, 16, 0x00},
    {model_identity_output_matrix, 17, 0x00},
    {model_identity_output_matrix, 18, 0x80},
    {model_identity_output_matrix, 19, 0x3f},
    {model_identity_output_matrix, 20, 0x00},
    {model_identity_output_matrix, 21, 0x00},
    {model_identity_output_matrix, 22, 0x00},
    {model_identity_output_matrix, 23, 0x00},
    {model_identity_output_matrix, 24, 0x00},
    {model_identity_output_matrix, 25, 0x00},
    {model_identity_output_matrix, 26, 0x00},
    {model_identity_output_matrix, 27, 0x00},
    {model_identity_output_matrix, 28, 0x00},
    {model_identity_output_matrix, 29, 0x00},
    {model_identity_output_matrix, 30, 0x00},
    {model_identity_output_matrix, 31, 0x00},
    {model_identity_output_matrix, 32, 0x00},
    {model_identity_output_matrix, 33, 0x00},
    {model_identity_output_matrix, 34, 0x80},
    {model_identity_output_matrix, 35, 0x3f},
    {model_identity_output_matrix, 36, 0x00},
    {model_identity_output_matrix, 37, 0x00},
    {model_identity_output_matrix, 38, 0x00},
    {model_identity_output_matrix, 39, 0x00},
    {model_identity_output_matrix, 40, 0x00},
    {model_identity_output_matrix, 41, 0x00},
    {model_identity_output_matrix, 42, 0x00},
    {model_identity_output_matrix, 43, 0x00},
    {model_identity_output_matrix, 44, 0x00},
    {model_identity_output_matrix, 45, 0x00},
    {model_identity_output_matrix, 46, 0x00},
    {model_identity_output_matrix, 47, 0x00},
};
// End of reference cases tznyzzhrkr.
// Reference cases, generated: set tktkhtkhrk, 15 cases. Do not edit by hand.
enum ModelAffineBuffer : int8_t { model_affine_output_matrix, model_affine_parent_matrix };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ModelAffineRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ModelAffineCase {
    ModelAffineRef output{};
    /// Bit pattern.
    uint32_t pitch{};
    /// Bit pattern.
    uint32_t heading{};
    /// Bit pattern.
    uint32_t bank{};
    /// Bit pattern.
    uint32_t x{};
    /// Bit pattern.
    uint32_t y{};
    /// Bit pattern.
    uint32_t z{};
    ModelAffineRef parent{};
    /// Bit pattern.
    uint32_t parent_matrix_values[12]{};
    /// Index into model_affine_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ModelAffineCase model_affine_cases[] = {
    {{model_affine_output_matrix, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, {model_affine_parent_matrix, 0}, {0x3f000000u, 0x3e800000u, 0xbe000000u, 0x3e800000u, 0xbf000000u, 0x3f400000u, 0x3e000000u, 0x3f400000u, 0x3f000000u, 0x40000000u, 0xc0400000u, 0x40a00000u}, 0, 18},
    {{model_affine_output_matrix, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, {model_affine_parent_matrix, 0}, {0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u}, 18, 6},
    {{model_affine_output_matrix, 0}, 0x3fc90fdbu, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, {model_affine_parent_matrix, 0}, {0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u}, 24, 15},
    {{model_affine_output_matrix, 0}, 0x3fc90fdbu, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, {model_affine_parent_matrix, 0}, {0x3f000000u, 0x3e800000u, 0xbe000000u, 0x3e800000u, 0xbf000000u, 0x3f400000u, 0x3e000000u, 0x3f400000u, 0x3f000000u, 0x40000000u, 0xc0400000u, 0x40a00000u}, 39, 27},
    {{model_affine_output_matrix, 0}, 0x00000000u, 0x3fc90fdbu, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, {model_affine_parent_matrix, 0}, {0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u}, 66, 15},
    {{model_affine_output_matrix, 0}, 0x00000000u, 0x3fc90fdbu, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, {model_affine_parent_matrix, 0}, {0x3f000000u, 0x3e800000u, 0xbe000000u, 0x3e800000u, 0xbf000000u, 0x3f400000u, 0x3e000000u, 0x3f400000u, 0x3f000000u, 0x40000000u, 0xc0400000u, 0x40a00000u}, 81, 22},
    {{model_affine_output_matrix, 0}, 0x00000000u, 0x00000000u, 0x3fc90fdbu, 0x00000000u, 0x00000000u, 0x00000000u, {model_affine_parent_matrix, 0}, {0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u}, 103, 15},
    {{model_affine_output_matrix, 0}, 0x00000000u, 0x00000000u, 0x3fc90fdbu, 0x00000000u, 0x00000000u, 0x00000000u, {model_affine_parent_matrix, 0}, {0x3f000000u, 0x3e800000u, 0xbe000000u, 0x3e800000u, 0xbf000000u, 0x3f400000u, 0x3e000000u, 0x3f400000u, 0x3f000000u, 0x40000000u, 0xc0400000u, 0x40a00000u}, 118, 25},
    {{model_affine_output_matrix, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 0xc3058000u, 0x00000000u, 0x00000000u, {model_affine_parent_matrix, 0}, {0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u}, 143, 9},
    {{model_affine_output_matrix, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 0xc3058000u, 0x00000000u, 0x00000000u, {model_affine_parent_matrix, 0}, {0x3f000000u, 0x3e800000u, 0xbe000000u, 0x3e800000u, 0xbf000000u, 0x3f400000u, 0x3e000000u, 0x3f400000u, 0x3f000000u, 0x40000000u, 0xc0400000u, 0x40a00000u}, 152, 22},
    {{model_affine_output_matrix, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0xc3058000u, 0x00000000u, {model_affine_parent_matrix, 0}, {0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u}, 174, 9},
    {{model_affine_output_matrix, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0xc3058000u, 0x00000000u, {model_affine_parent_matrix, 0}, {0x3f000000u, 0x3e800000u, 0xbe000000u, 0x3e800000u, 0xbf000000u, 0x3f400000u, 0x3e000000u, 0x3f400000u, 0x3f000000u, 0x40000000u, 0xc0400000u, 0x40a00000u}, 183, 20},
    {{model_affine_output_matrix, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0xc3058000u, {model_affine_parent_matrix, 0}, {0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u}, 203, 9},
    {{model_affine_output_matrix, 0}, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u, 0xc3058000u, {model_affine_parent_matrix, 0}, {0x3f000000u, 0x3e800000u, 0xbe000000u, 0x3e800000u, 0xbf000000u, 0x3f400000u, 0x3e000000u, 0x3f400000u, 0x3f000000u, 0x40000000u, 0xc0400000u, 0x40a00000u}, 212, 20},
    {{model_affine_output_matrix, 0}, 0x3f370a3du, 0xc0703127u, 0x3fab851fu, 0x47c37d00u, 0xc0900000u, 0xbf9d70a4u, {model_affine_parent_matrix, 0}, {0x3f000000u, 0x3e800000u, 0xbe000000u, 0x3e800000u, 0xbf000000u, 0x3f400000u, 0x3e000000u, 0x3f400000u, 0x3f000000u, 0x40000000u, 0xc0400000u, 0x40a00000u}, 232, 48},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ModelAffineChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ModelAffineChange model_affine_changes[] = {
    {model_affine_output_matrix, 3, 0x3f},
    {model_affine_output_matrix, 6, 0x80},
    {model_affine_output_matrix, 7, 0x3e},
    {model_affine_output_matrix, 11, 0xbe},
    {model_affine_output_matrix, 14, 0x80},
    {model_affine_output_matrix, 15, 0x3e},
    {model_affine_output_matrix, 19, 0xbf},
    {model_affine_output_matrix, 22, 0x40},
    {model_affine_output_matrix, 23, 0x3f},
    {model_affine_output_matrix, 27, 0x3e},
    {model_affine_output_matrix, 30, 0x40},
    {model_affine_output_matrix, 31, 0x3f},
    {model_affine_output_matrix, 35, 0x3f},
    {model_affine_output_matrix, 39, 0x40},
    {model_affine_output_matrix, 42, 0x40},
    {model_affine_output_matrix, 43, 0xc0},
    {model_affine_output_matrix, 46, 0xa0},
    {model_affine_output_matrix, 47, 0x40},
    {model_affine_output_matrix, 2, 0x80},
    {model_affine_output_matrix, 3, 0x3f},
    {model_affine_output_matrix, 18, 0x80},
    {model_affine_output_matrix, 19, 0x3f},
    {model_affine_output_matrix, 34, 0x80},
    {model_affine_output_matrix, 35, 0x3f},
    {model_affine_output_matrix, 2, 0x80},
    {model_affine_output_matrix, 3, 0x3f},
    {model_affine_output_matrix, 16, 0x2e},
    {model_affine_output_matrix, 17, 0xbd},
    {model_affine_output_matrix, 18, 0x3b},
    {model_affine_output_matrix, 19, 0xb3},
    {model_affine_output_matrix, 22, 0x80},
    {model_affine_output_matrix, 23, 0x3f},
    {model_affine_output_matrix, 27, 0x80},
    {model_affine_output_matrix, 30, 0x80},
    {model_affine_output_matrix, 31, 0xbf},
    {model_affine_output_matrix, 32, 0x2e},
    {model_affine_output_matrix, 33, 0xbd},
    {model_affine_output_matrix, 34, 0x3b},
    {model_affine_output_matrix, 35, 0xb3},
    {model_affine_output_matrix, 3, 0x3f},
    {model_affine_output_matrix, 6, 0x80},
    {model_affine_output_matrix, 7, 0x3e},
    {model_affine_output_matrix, 11, 0xbe},
    {model_affine_output_matrix, 12, 0xff},
    {model_affine_output_matrix, 13, 0xff},
    {model_affine_output_matrix, 14, 0xff},
    {model_affine_output_matrix, 15, 0x3d},
    {model_affine_output_matrix, 18, 0x40},
    {model_affine_output_matrix, 19, 0x3f},
    {model_affine_output_matrix, 20, 0xff},
    {model_affine_output_matrix, 21, 0xff},
    {model_affine_output_matrix, 22, 0xff},
    {model_affine_output_matrix, 23, 0x3e},
    {model_affine_output_matrix, 26, 0x80},
    {model_affine_output_matrix, 27, 0xbe},
    {model_affine_output_matrix, 28, 0xff},
    {model_affine_output_matrix, 29, 0xff},
    {model_affine_output_matrix, 30, 0xff},
    {model_affine_output_matrix, 31, 0x3e},
    {model_affine_output_matrix, 34, 0x40},
    {model_affine_output_matrix, 35, 0xbf},
    {model_affine_output_matrix, 39, 0x40},
    {model_affine_output_matrix, 42, 0x40},
    {model_affine_output_matrix, 43, 0xc0},
    {model_affine_output_matrix, 46, 0xa0},
    {model_affine_output_matrix, 47, 0x40},
    {model_affine_output_matrix, 0, 0x2e},
    {model_affine_output_matrix, 1, 0xbd},
    {model_affine_output_matrix, 2, 0x3b},
    {model_affine_output_matrix, 3, 0xb3},
    {model_affine_output_matrix, 7, 0x80},
    {model_affine_output_matrix, 10, 0x80},
    {model_affine_output_matrix, 11, 0xbf},
    {model_affine_output_matrix, 18, 0x80},
    {model_affine_output_matrix, 19, 0x3f},
    {model_affine_output_matrix, 26, 0x80},
    {model_affine_output_matrix, 27, 0x3f},
    {model_affine_output_matrix, 32, 0x2e},
    {model_affine_output_matrix, 33, 0xbd},
    {model_affine_output_matrix, 34, 0x3b},
    {model_affine_output_matrix, 35, 0xb3},
    {model_affine_output_matrix, 0, 0x01},
    {model_affine_output_matrix, 3, 0xbe},
    {model_affine_output_matrix, 6, 0x40},
    {model_affine_output_matrix, 7, 0xbf},
    {model_affine_output_matrix, 11, 0xbf},
    {model_affine_output_matrix, 14, 0x80},
    {model_affine_output_matrix, 15, 0x3e},
    {model_affine_output_matrix, 19, 0xbf},
    {model_affine_output_matrix, 22, 0x40},
    {model_affine_output_matrix, 23, 0x3f},
    {model_affine_output_matrix, 27, 0x3f},
    {model_affine_output_matrix, 28, 0xfe},
    {model_affine_output_matrix, 29, 0xff},
    {model_affine_output_matrix, 30, 0x7f},
    {model_affine_output_matrix, 31, 0x3e},
    {model_affine_output_matrix, 32, 0x01},
    {model_affine_output_matrix, 35, 0xbe},
    {model_affine_output_matrix, 39, 0x40},
    {model_affine_output_matrix, 42, 0x40},
    {model_affine_output_matrix, 43, 0xc0},
    {model_affine_output_matrix, 46, 0xa0},
    {model_affine_output_matrix, 47, 0x40},
    {model_affine_output_matrix, 0, 0x2e},
    {model_affine_output_matrix, 1, 0xbd},
    {model_affine_output_matrix, 2, 0x3b},
    {model_affine_output_matrix, 3, 0xb3},
    {model_affine_output_matrix, 6, 0x80},
    {model_affine_output_matrix, 7, 0x3f},
    {model_affine_output_matrix, 14, 0x80},
    {model_affine_output_matrix, 15, 0xbf},
    {model_affine_output_matrix, 16, 0x2e},
    {model_affine_output_matrix, 17, 0xbd},
    {model_affine_output_matrix, 18, 0x3b},
    {model_affine_output_matrix, 19, 0xb3},
    {model_affine_output_matrix, 23, 0x80},
    {model_affine_output_matrix, 34, 0x80},
    {model_affine_output_matrix, 35, 0x3f},
    {model_affine_output_matrix, 0, 0xff},
    {model_affine_output_matrix, 1, 0xff},
    {model_affine_output_matrix, 2, 0x7f},
    {model_affine_output_matrix, 3, 0x3e},
    {model_affine_output_matrix, 7, 0xbf},
    {model_affine_output_matrix, 10, 0x40},
    {model_affine_output_matrix, 11, 0x3f},
    {model_affine_output_matrix, 15, 0xbf},
    {model_affine_output_matrix, 16, 0xff},
    {model_affine_output_matrix, 17, 0xff},
    {model_affine_output_matrix, 18, 0x7f},
    {model_affine_output_matrix, 19, 0xbe},
    {model_affine_output_matrix, 20, 0xfc},
    {model_affine_output_matrix, 21, 0xff},
    {model_affine_output_matrix, 22, 0xff},
    {model_affine_output_matrix, 23, 0x3d},
    {model_affine_output_matrix, 27, 0x3e},
    {model_affine_output_matrix, 30, 0x40},
    {model_affine_output_matrix, 31, 0x3f},
    {model_affine_output_matrix, 35, 0x3f},
    {model_affine_output_matrix, 39, 0x40},
    {model_affine_output_matrix, 42, 0x40},
    {model_affine_output_matrix, 43, 0xc0},
    {model_affine_output_matrix, 46, 0xa0},
    {model_affine_output_matrix, 47, 0x40},
    {model_affine_output_matrix, 2, 0x80},
    {model_affine_output_matrix, 3, 0x3f},
    {model_affine_output_matrix, 18, 0x80},
    {model_affine_output_matrix, 19, 0x3f},
    {model_affine_output_matrix, 34, 0x80},
    {model_affine_output_matrix, 35, 0x3f},
    {model_affine_output_matrix, 37, 0x80},
    {model_affine_output_matrix, 38, 0x05},
    {model_affine_output_matrix, 39, 0xc3},
    {model_affine_output_matrix, 3, 0x3f},
    {model_affine_output_matrix, 6, 0x80},
    {model_affine_output_matrix, 7, 0x3e},
    {model_affine_output_matrix, 11, 0xbe},
    {model_affine_output_matrix, 14, 0x80},
    {model_affine_output_matrix, 15, 0x3e},
    {model_affine_output_matrix, 19, 0xbf},
    {model_affine_output_matrix, 22, 0x40},
    {model_affine_output_matrix, 23, 0x3f},
    {model_affine_output_matrix, 27, 0x3e},
    {model_affine_output_matrix, 30, 0x40},
    {model_affine_output_matrix, 31, 0x3f},
    {model_affine_output_matrix, 35, 0x3f},
    {model_affine_output_matrix, 37, 0x80},
    {model_affine_output_matrix, 38, 0x81},
    {model_affine_output_matrix, 39, 0xc2},
    {model_affine_output_matrix, 41, 0x80},
    {model_affine_output_matrix, 42, 0x11},
    {model_affine_output_matrix, 43, 0xc2},
    {model_affine_output_matrix, 45, 0x80},
    {model_affine_output_matrix, 46, 0xad},
    {model_affine_output_matrix, 47, 0x41},
    {model_affine_output_matrix, 2, 0x80},
    {model_affine_output_matrix, 3, 0x3f},
    {model_affine_output_matrix, 18, 0x80},
    {model_affine_output_matrix, 19, 0x3f},
    {model_affine_output_matrix, 34, 0x80},
    {model_affine_output_matrix, 35, 0x3f},
    {model_affine_output_matrix, 41, 0x80},
    {model_affine_output_matrix, 42, 0x05},
    {model_affine_output_matrix, 43, 0xc3},
    {model_affine_output_matrix, 3, 0x3f},
    {model_affine_output_matrix, 6, 0x80},
    {model_affine_output_matrix, 7, 0x3e},
    {model_affine_output_matrix, 11, 0xbe},
    {model_affine_output_matrix, 14, 0x80},
    {model_affine_output_matrix, 15, 0x3e},
    {model_affine_output_matrix, 19, 0xbf},
    {model_affine_output_matrix, 22, 0x40},
    {model_affine_output_matrix, 23, 0x3f},
    {model_affine_output_matrix, 27, 0x3e},
    {model_affine_output_matrix, 30, 0x40},
    {model_affine_output_matrix, 31, 0x3f},
    {model_affine_output_matrix, 35, 0x3f},
    {model_affine_output_matrix, 38, 0xfb},
    {model_affine_output_matrix, 39, 0xc1},
    {model_affine_output_matrix, 42, 0x7f},
    {model_affine_output_matrix, 43, 0x42},
    {model_affine_output_matrix, 45, 0x40},
    {model_affine_output_matrix, 46, 0xbe},
    {model_affine_output_matrix, 47, 0xc2},
    {model_affine_output_matrix, 2, 0x80},
    {model_affine_output_matrix, 3, 0x3f},
    {model_affine_output_matrix, 18, 0x80},
    {model_affine_output_matrix, 19, 0x3f},
    {model_affine_output_matrix, 34, 0x80},
    {model_affine_output_matrix, 35, 0x3f},
    {model_affine_output_matrix, 45, 0x80},
    {model_affine_output_matrix, 46, 0x05},
    {model_affine_output_matrix, 47, 0xc3},
    {model_affine_output_matrix, 3, 0x3f},
    {model_affine_output_matrix, 6, 0x80},
    {model_affine_output_matrix, 7, 0x3e},
    {model_affine_output_matrix, 11, 0xbe},
    {model_affine_output_matrix, 14, 0x80},
    {model_affine_output_matrix, 15, 0x3e},
    {model_affine_output_matrix, 19, 0xbf},
    {model_affine_output_matrix, 22, 0x40},
    {model_affine_output_matrix, 23, 0x3f},
    {model_affine_output_matrix, 27, 0x3e},
    {model_affine_output_matrix, 30, 0x40},
    {model_affine_output_matrix, 31, 0x3f},
    {model_affine_output_matrix, 35, 0x3f},
    {model_affine_output_matrix, 38, 0x6b},
    {model_affine_output_matrix, 39, 0xc1},
    {model_affine_output_matrix, 41, 0x40},
    {model_affine_output_matrix, 42, 0xce},
    {model_affine_output_matrix, 43, 0xc2},
    {model_affine_output_matrix, 46, 0x77},
    {model_affine_output_matrix, 47, 0xc2},
    {model_affine_output_matrix, 0, 0x06},
    {model_affine_output_matrix, 1, 0x26},
    {model_affine_output_matrix, 2, 0x44},
    {model_affine_output_matrix, 3, 0x3e},
    {model_affine_output_matrix, 4, 0xd3},
    {model_affine_output_matrix, 5, 0x2e},
    {model_affine_output_matrix, 6, 0x50},
    {model_affine_output_matrix, 7, 0xbf},
    {model_affine_output_matrix, 8, 0x4b},
    {model_affine_output_matrix, 9, 0xcf},
    {model_affine_output_matrix, 10, 0x4e},
    {model_affine_output_matrix, 11, 0x3e},
    {model_affine_output_matrix, 12, 0xf1},
    {model_affine_output_matrix, 13, 0x0e},
    {model_affine_output_matrix, 14, 0x0a},
    {model_affine_output_matrix, 15, 0x3f},
    {model_affine_output_matrix, 16, 0x4d},
    {model_affine_output_matrix, 17, 0x41},
    {model_affine_output_matrix, 18, 0xec},
    {model_affine_output_matrix, 19, 0x3e},
    {model_affine_output_matrix, 20, 0x80},
    {model_affine_output_matrix, 21, 0xd5},
    {model_affine_output_matrix, 22, 0x72},
    {model_affine_output_matrix, 23, 0x3e},
    {model_affine_output_matrix, 24, 0x9d},
    {model_affine_output_matrix, 25, 0x7a},
    {model_affine_output_matrix, 26, 0xc8},
    {model_affine_output_matrix, 27, 0xbc},
    {model_affine_output_matrix, 28, 0x5e},
    {model_affine_output_matrix, 29, 0xc0},
    {model_affine_output_matrix, 30, 0xe1},
    {model_affine_output_matrix, 31, 0xbc},
    {model_affine_output_matrix, 32, 0x23},
    {model_affine_output_matrix, 33, 0xe4},
    {model_affine_output_matrix, 34, 0x5a},
    {model_affine_output_matrix, 35, 0xbf},
    {model_affine_output_matrix, 36, 0xb9},
    {model_affine_output_matrix, 37, 0x7d},
    {model_affine_output_matrix, 38, 0x43},
    {model_affine_output_matrix, 39, 0x47},
    {model_affine_output_matrix, 40, 0xa8},
    {model_affine_output_matrix, 41, 0x79},
    {model_affine_output_matrix, 42, 0xc3},
    {model_affine_output_matrix, 43, 0x46},
    {model_affine_output_matrix, 44, 0xf6},
    {model_affine_output_matrix, 45, 0x78},
    {model_affine_output_matrix, 46, 0x43},
    {model_affine_output_matrix, 47, 0xc6},
};
// End of reference cases tktkhtkhrk.
// Reference cases, generated: set msmpqyhrsj, 4 cases. Do not edit by hand.
enum LiveTransformBuffer : int8_t { live_transform_pieces, live_transform_basis, live_transform_nodes, live_transform_points };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LiveTransformRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LiveTransformCase {
    const char* name{};
    LiveTransformRef arg_0{};
    LiveTransformRef arg_1{};
    LiveTransformRef pieces_model{};
    int32_t pieces_centre[3]{};
    LiveTransformRef pieces_points{};
    uint16_t pieces_stamp{};
    uint16_t pieces_flags{};
    LiveTransformRef pieces_sibling{};
    LiveTransformRef pieces_child{};
    LiveTransformRef pieces_other{};
    int32_t pieces_child_centre[3]{};
    uint16_t pieces_child_stamp{};
    uint16_t pieces_child_flags{};
    LiveTransformRef pieces_peer{};
    int32_t pieces_peer_centre[3]{};
    uint16_t pieces_peer_stamp{};
    int32_t pieces_offset[3]{};
    int16_t pieces_angles[3]{};
    /// Bit pattern.
    uint32_t basis_values[12]{};
    int32_t nodes_count{};
    int32_t nodes_offset[3]{};
    LiveTransformRef nodes_points{};
    int32_t points_values[6]{};
    /// Index into live_transform_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr LiveTransformCase live_transform_cases[] = {
    {"one point", {live_transform_pieces, 0}, {live_transform_basis, 0}, {live_transform_nodes, 0}, {2, -3, 4}, {live_transform_points, 0}, 0u, 0u, {live_transform_pieces, 112}, {live_transform_pieces, 56}, {live_transform_nodes, 52}, {-2, 3, 4}, 13u, 0u, {live_transform_nodes, 104}, {2, 1, 7}, 22u, {14, -8, 43}, {-1, -17000, 13107}, {0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x40800000u, 0x40e00000u, 0x3f800000u}, 1, {2147483644, 107, -128}, {-1, 0}, {1, 3, 2, 5, 6, 7}, 0, 17},
    {"compose", {live_transform_pieces, 0}, {live_transform_basis, 0}, {live_transform_nodes, 0}, {7, 2, -19}, {live_transform_points, 0}, 0u, 0u, {live_transform_pieces, 112}, {live_transform_pieces, 56}, {live_transform_nodes, 52}, {-2, 3, 4}, 13u, 0u, {live_transform_nodes, 104}, {2, 1, 7}, 22u, {14, -8, 43}, {-1, -17000, 13107}, {0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x40800000u, 0x40e00000u, 0x3f800000u}, 2, {2147483644, 107, -128}, {-1, 0}, {3, -2, 9, 17, 6, -1}, 17, 18},
    {"cached", {live_transform_pieces, 0}, {live_transform_basis, 0}, {live_transform_nodes, 0}, {1, 2, 3}, {live_transform_points, 0}, 45u, 0u, {live_transform_pieces, 112}, {live_transform_pieces, 56}, {live_transform_nodes, 52}, {-2, 3, 4}, 13u, 0u, {live_transform_nodes, 104}, {2, 1, 7}, 22u, {14, -8, 43}, {-1, -17000, 13107}, {0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x40800000u, 0x40e00000u, 0x3f800000u}, 2, {2147483644, 107, -128}, {-1, 0}, {1, 2, 3, 4, 5, 6}, 35, 0},
    {"precision", {live_transform_pieces, 0}, {live_transform_basis, 0}, {live_transform_nodes, 0}, {0, 0, 134217731}, {live_transform_points, 0}, 0u, 0u, {live_transform_pieces, 112}, {live_transform_pieces, 56}, {live_transform_nodes, 52}, {-2, 3, 4}, 13u, 0u, {live_transform_nodes, 104}, {2, 1, 7}, 22u, {14, -8, 43}, {-1, -17000, 13107}, {0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x00000000u, 0x00000000u, 0x00000000u, 0x3f800000u, 0x40800000u, 0x40e00000u, 0x3f800000u}, 2, {2147483644, 107, -128}, {-1, 0}, {16777217, -30, 7, -2000000000, 2000000003, 2000000000}, 35, 33},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LiveTransformChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr LiveTransformChange live_transform_changes[] = {
    {live_transform_pieces, 24, 0x00},
    {live_transform_pieces, 27, 0x80},
    {live_transform_pieces, 28, 0x6b},
    {live_transform_pieces, 29, 0x00},
    {live_transform_pieces, 30, 0x00},
    {live_transform_pieces, 31, 0x00},
    {live_transform_pieces, 32, 0xa8},
    {live_transform_pieces, 33, 0xff},
    {live_transform_pieces, 34, 0xff},
    {live_transform_pieces, 35, 0xff},
    {live_transform_points, 0, 0x00},
    {live_transform_points, 3, 0x80},
    {live_transform_points, 4, 0x6c},
    {live_transform_points, 8, 0xae},
    {live_transform_points, 9, 0xff},
    {live_transform_points, 10, 0xff},
    {live_transform_points, 11, 0xff},
    {live_transform_pieces, 24, 0x00},
    {live_transform_pieces, 27, 0x80},
    {live_transform_pieces, 28, 0x71},
    {live_transform_pieces, 32, 0xad},
    {live_transform_points, 0, 0x00},
    {live_transform_points, 3, 0x80},
    {live_transform_points, 4, 0x6c},
    {live_transform_points, 5, 0x00},
    {live_transform_points, 6, 0x00},
    {live_transform_points, 7, 0x00},
    {live_transform_points, 8, 0xa9},
    {live_transform_points, 9, 0xff},
    {live_transform_points, 10, 0xff},
    {live_transform_points, 11, 0xff},
    {live_transform_points, 12, 0x00},
    {live_transform_points, 15, 0x80},
    {live_transform_points, 16, 0x7c},
    {live_transform_points, 20, 0xad},
    {live_transform_pieces, 25, 0x6e},
    {live_transform_pieces, 26, 0xfc},
    {live_transform_pieces, 27, 0x87},
    {live_transform_pieces, 28, 0x93},
    {live_transform_pieces, 29, 0x32},
    {live_transform_pieces, 32, 0x2c},
    {live_transform_pieces, 33, 0x1e},
    {live_transform_pieces, 34, 0x87},
    {live_transform_pieces, 35, 0xff},
    {live_transform_points, 0, 0x00},
    {live_transform_points, 1, 0x4f},
    {live_transform_points, 2, 0xfb},
    {live_transform_points, 3, 0x7f},
    {live_transform_points, 4, 0x6f},
    {live_transform_points, 5, 0x78},
    {live_transform_points, 6, 0xf3},
    {live_transform_points, 7, 0x00},
    {live_transform_points, 8, 0x4a},
    {live_transform_points, 9, 0x06},
    {live_transform_points, 10, 0xb1},
    {live_transform_points, 11, 0xff},
    {live_transform_points, 12, 0x08},
    {live_transform_points, 13, 0xfe},
    {live_transform_points, 14, 0xdf},
    {live_transform_points, 15, 0xff},
    {live_transform_points, 16, 0x00},
    {live_transform_points, 17, 0x2b},
    {live_transform_points, 18, 0x7a},
    {live_transform_points, 19, 0xb3},
    {live_transform_points, 20, 0x8f},
    {live_transform_points, 21, 0x58},
    {live_transform_points, 22, 0xea},
    {live_transform_points, 23, 0x8e},
};
// End of reference cases msmpqyhrsj.
// Reference cases, generated: set xhswhpxvhk, 4 cases. Do not edit by hand.
enum LiveRotateBuffer : int8_t { live_rotate_unit, live_rotate_state, live_rotate_nodes };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LiveRotateRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LiveRotateCase {
    const char* name{};
    LiveRotateRef arg_0{};
    uint16_t unit_angles[3]{};
    LiveRotateRef unit_machine{};
    uint32_t state_draw{};
    uint32_t state_dirty{};
    int16_t state_angles[3]{};
    LiveRotateRef state_root{};
    LiveRotateRef state_model{};
    int32_t state_offset[3]{};
    uint16_t state_stamp{};
    uint16_t state_flags{};
    int32_t nodes_count{};
    int32_t nodes_offset[3]{};
    LiveRotateRef nodes_points{};
    /// Index into live_rotate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr LiveRotateCase live_rotate_cases[] = {
    {"clean", {live_rotate_unit, 0}, {2u, 3u, 4u}, {live_rotate_state, 0}, 3u, 0u, {-1, 2, 3}, {live_rotate_state, 460}, {live_rotate_nodes, 0}, {5, 7, 9}, 12u, 2u, 0, {0, 0, 0}, {-1, 0}, 0, 0},
    {"turn", {live_rotate_unit, 0}, {15678u, 40000u, 65533u}, {live_rotate_state, 0}, 3u, 0u, {-1, 2, 3}, {live_rotate_state, 460}, {live_rotate_nodes, 0}, {5, 7, 9}, 8u, 2u, 0, {0, 0, 0}, {-1, 0}, 0, 14},
    {"already dirty", {live_rotate_unit, 0}, {0u, 3u, 4u}, {live_rotate_state, 0}, 3u, 3u, {-1, 2, 3}, {live_rotate_state, 460}, {live_rotate_nodes, 0}, {5, 7, 9}, 12u, 2u, 0, {0, 0, 0}, {-1, 0}, 14, 2},
    {"dirty root", {live_rotate_unit, 0}, {0u, 3u, 4u}, {live_rotate_state, 0}, 3u, 1u, {-1, 2, 3}, {live_rotate_state, 460}, {live_rotate_nodes, 0}, {5, 7, 9}, 0u, 2u, 0, {0, 0, 0}, {-1, 0}, 16, 6},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LiveRotateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr LiveRotateChange live_rotate_changes[] = {
    {live_rotate_state, 4, 0x00},
    {live_rotate_state, 448, 0x3e},
    {live_rotate_state, 449, 0x3d},
    {live_rotate_state, 450, 0x40},
    {live_rotate_state, 451, 0x9c},
    {live_rotate_state, 452, 0xfd},
    {live_rotate_state, 453, 0xff},
    {live_rotate_state, 484, 0x0b},
    {live_rotate_state, 488, 0x05},
    {live_rotate_state, 492, 0xfd},
    {live_rotate_state, 493, 0xff},
    {live_rotate_state, 494, 0xff},
    {live_rotate_state, 495, 0xff},
    {live_rotate_state, 500, 0x01},
    {live_rotate_state, 8, 0x00},
    {live_rotate_state, 500, 0x0d},
    {live_rotate_state, 4, 0x00},
    {live_rotate_state, 8, 0x00},
    {live_rotate_state, 484, 0x05},
    {live_rotate_state, 488, 0x07},
    {live_rotate_state, 492, 0x09},
    {live_rotate_state, 500, 0x01},
};
// End of reference cases xhswhpxvhk.
// clang-format on

constexpr oa_ref32 first = 0x38001000;

oa_ref32 slot(auto value, oa_ref32 base) {
    return (value.buffer < 0 ? 0 : base) + static_cast<oa_ref32>(value.offset);
}

Bytes bytes(const auto& record) {
    Bytes copy(sizeof(record));
    std::memcpy(copy.data(), &record, copy.size());
    return copy;
}

Bytes piece_bytes(const ModelState& state) {
    Bytes result(state.pieces.size() * sizeof(Piece));
    if (!result.empty())
        std::memcpy(result.data(), state.pieces.data(), result.size());
    return result;
}

Bytes model_bytes(const ModelState& state) {
    auto result = bytes(state.object);
    const auto pieces = piece_bytes(state);
    result.insert(result.end(), pieces.begin(), pieces.end());
    return result;
}

/// Applies only the recorded changes, so every other byte must stay unchanged.
void apply_changes(const auto& c, const auto& changes, int buffer, Bytes& before) {
    for (auto change : std::span(changes).subspan(c.first_change, c.change_count))
        if (change.buffer == buffer)
            before.at(change.offset) = change.value;
}

void check_buffer(
    const auto& c, const auto& changes, int buffer, Bytes before, const Bytes& after
) {
    apply_changes(c, changes, buffer, before);
    if (before != after) {
        const auto at =
            std::mismatch(before.begin(), before.end(), after.begin(), after.end()).first;
        std::fprintf(
            stderr,
            "%s buffer %d differs at %zu\n",
            c.name,
            buffer,
            static_cast<size_t>(at - before.begin())
        );
    }
    OA_CHECK(before == after);
}

Point point(const int32_t* v) {
    return {v[0], v[1], v[2]};
}

/// Uses the shared reader on a file rooted at the requested node. File links
/// are relative to that root, including when the case starts at a subtree.
uint32_t read_count(const std::array<Node, 4>& nodes, size_t root) {
    std::array<uint8_t, 4 * 52> file{};
    for (size_t i = root; i < nodes.size(); ++i) {
        const auto at = (i - root) * 52;
        const auto relative = [root](oa_ref32 link) -> uint32_t {
            return link ? link - first - static_cast<uint32_t>(root * 52) : 0;
        };
        oa::base::bytes::store_le32(file.data() + at, 1);
        oa::base::bytes::store_le32(
            file.data() + at + offsetof(Node, sibling), relative(nodes[i].sibling)
        );
        oa::base::bytes::store_le32(
            file.data() + at + offsetof(Node, child), relative(nodes[i].child)
        );
    }
    const auto tree = oa::formats::objects3d::load_3do(std::as_bytes(std::span(file)));
    OA_CHECK(tree.ok());
    return tree.ok() ? static_cast<uint32_t>(tree.value->objects.size()) : 0;
}

constexpr ModelBasis answer{.5f, .25f, -.125f, .25f, -.5f, .75f, .125f, .75f, .5f, 2, -3, 5};
constexpr ModelBasis identity{1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};

struct Composition {
    std::array<float, 6> arguments{};
    ModelBasis parent{};
};

struct Geometry {
    oa_ref32 base{};
    std::array<Node, 4> nodes{};
    std::array<Point, 2> source{};
    std::vector<Composition> calls{};
    unsigned identities{};
    unsigned orders{};
    const char* strings{};
    oa_ref32 source_slot{};

    void tree(const auto& c) {
        nodes[0].sibling = slot(c.nodes_sibling, base);
        nodes[0].child = slot(c.nodes_child, base);
        nodes[1].sibling = slot(c.nodes_other, base);
    }

    PieceHooks hooks() {
        PieceHooks h{};
        h.context = this;
        h.node = [](void* ctx, oa_ref32 link) -> const Node& {
            auto& g = *static_cast<Geometry*>(ctx);
            OA_CHECK((link - g.base) % 52 == 0);
            return g.nodes.at((link - g.base) / 52);
        };
        h.vertices = [](void* ctx, oa_ref32 link) -> const Point* {
            auto& g = *static_cast<Geometry*>(ctx);
            OA_CHECK(link == g.source_slot);
            return g.source.data();
        };
        h.identity = [](void* ctx, ModelBasis& dest) {
            ++static_cast<Geometry*>(ctx)->identities;
            dest = identity;
        };
        h.affine = [](void* ctx,
                      ModelBasis& dest,
                      float pitch,
                      float heading,
                      float bank,
                      float x,
                      float y,
                      float z,
                      const ModelBasis& parent) {
            static_cast<Geometry*>(ctx)->calls.push_back({{pitch, heading, bank, x, y, z}, parent});
            dest = answer;
        };
        return h;
    }
};

void check_count() {
    for (const auto& c : count_cases) {
        Geometry g{first};
        g.tree(c);
        OA_CHECK(read_count(g.nodes, static_cast<size_t>(c.arg_0.offset) / 52) == c.result);
        OA_CHECK(render_count_model_pieces(slot(c.arg_0, first), g.hooks()) == c.result);
    }
}

void check_angles() {
    for (const auto& c : angles_cases) {
        KingdomsModelObject object{};
        object.draw_count = c.object_draw;
        object.bank = c.object_old[0];
        object.heading = c.object_old[1];
        object.pitch = c.object_old[2];
        object.root_piece = slot(c.object_root, first + 768);
        KingdomsUnit unit{};
        unit.bank = c.turn_value[0];
        unit.heading = c.turn_value[1];
        unit.pitch = c.turn_value[2];
        Piece root{};
        root.transform_stamp = c.root_stamp;
        root.flags = c.root_flags;
        auto old = bytes(object);
        auto previous = bytes(root);
        render_store_object_angles(object, root, unit);
        check_buffer(c, angles_changes, angles_object, old, bytes(object));
        check_buffer(c, angles_changes, angles_root, previous, bytes(root));
    }
}

/// Rejects a foreign slot or a link into the middle of a record before stamping it.
void check_link_bounds() {
    ModelState state{first};
    state.pieces.resize(1);
    for (const auto link : {first + 404, first + 461, first + 516}) {
        try {
            render_stamp_piece(state, link);
            OA_CHECK(false);
        } catch (const std::out_of_range&) {
            OA_CHECK(state.pieces.front().transform_stamp == 0);
        }
    }
}

void check_stamp() {
    for (const auto& c : stamp_cases) {
        ModelState state{first - 460};
        state.pieces.resize(4);
        auto& pieces = state.pieces;
        pieces[0].transform_stamp = c.pieces_stamp;
        pieces[0].sibling = slot(c.pieces_sibling, first);
        pieces[0].child = slot(c.pieces_child, first);
        pieces[1].transform_stamp = c.pieces_branch;
        pieces[1].sibling = slot(c.pieces_other, first);
        pieces[2].transform_stamp = c.pieces_last;
        auto before = piece_bytes(state);
        render_stamp_piece(state, slot(c.arg_0, first));
        check_buffer(c, stamp_changes, stamp_pieces, before, piece_bytes(state));
    }
}

void check_link() {
    for (const auto& c : link_cases) {
        Geometry g{first + 1024};
        g.tree(c);
        ModelState state{first};
        state.object.piece_count = c.state_count;
        state.pieces.resize(5);
        size_t index = 0;
        for (auto model : {c.state_m0, c.state_m1, c.state_m2, c.state_m3, c.state_m4})
            state.pieces[index++].model = slot(model, g.base);
        state.pieces[4].sibling = c.state_old[0];
        state.pieces[4].child = c.state_old[1];
        state.pieces[4].parent = c.state_old[2];
        auto before = model_bytes(state);
        const auto result =
            render_link_piece_tree(state, slot(c.arg_1, g.base), c.parent, g.hooks());
        OA_CHECK(result == slot(c.result, first));
        check_buffer(c, link_changes, link_state, before, model_bytes(state));
    }
}

void check_allocate() {
    for (const auto& c : allocate_cases) {
        Geometry g{first};
        g.tree(c);
        auto h = g.hooks();
        h.count = [](void* ctx, oa_ref32 root) {
            auto& geometry = *static_cast<Geometry*>(ctx);
            OA_CHECK(root == geometry.base);
            return read_count(geometry.nodes, 0);
        };
        h.point_list = [](void*, ModelState& state, oa_ref32 root, oa_ref32 parent) -> oa_ref32 {
            OA_CHECK(parent == 0 && root == first);
            const auto cleared = model_bytes(state);
            OA_CHECK(std::ranges::all_of(cleared, [](uint8_t v) { return v == 0; }));
            state.object.piece_count = static_cast<int32_t>(state.pieces.size());
            state.pieces.at(0).model = root;
            return state.reference + 460;
        };
        const auto calls = std::span(allocate_calls).subspan(c.first_call, c.call_count);
        OA_CHECK(
            calls.size() == 2 && calls[0].called == allocate_calls_allocate &&
            calls[1].called == allocate_calls_points
        );
        const auto ref = slot(calls[0].result, first + 256);
        auto state = render_alloc_model_object_state(ref, slot(c.arg_0, first), c.palette, h);
        OA_CHECK(state->reference == slot(c.result, first + 256));
        OA_CHECK(model_bytes(*state).size() == static_cast<size_t>(calls[0].arguments[1].offset));
        OA_CHECK(slot(calls[1].arguments[0], ref) == state->reference);
        OA_CHECK(slot(calls[1].arguments[1], first) == state->pieces[0].model);
        OA_CHECK(calls[1].arguments[2].offset == 0);
        OA_CHECK(slot(calls[1].result, ref) == state->object.root_piece);
        ModelState before{};
        before.pieces.resize(state->pieces.size());
        before.object.transform_dirty = c.state_dirty;
        before.object.wake_emitter = c.state_wake;
        before.pieces[0].centre.x = static_cast<int32_t>(c.state_mark);
        check_buffer(c, allocate_changes, allocate_state, model_bytes(before), model_bytes(*state));
    }
}

/// Builds a stamped child and sibling with separate origins and one private vertex array.
struct Branch {
    ModelState state{};
    Geometry geometry{};
    oa_ref32 points{};

    Branch(const auto& c, oa_ref32 root, oa_ref32 nodes, oa_ref32 vertices)
        : geometry{nodes}, points(vertices) {
        state.reference = root - 460;
        state.pieces.resize(3);
        auto& piece = state.pieces[0];
        piece.model = slot(c.pieces_model, nodes);
        piece.centre = point(c.pieces_centre);
        piece.vertices = slot(c.pieces_points, points);
        piece.transform_stamp = c.pieces_stamp;
        piece.flags = c.pieces_flags;
        piece.sibling = slot(c.pieces_sibling, root);
        piece.child = slot(c.pieces_child, root);
        auto& child = state.pieces[1];
        child.model = slot(c.pieces_other, nodes);
        child.centre = point(c.pieces_child_centre);
        child.transform_stamp = c.pieces_child_stamp;
        child.flags = c.pieces_child_flags;
        auto& peer = state.pieces[2];
        peer.model = slot(c.pieces_peer, nodes);
        peer.centre = point(c.pieces_peer_centre);
        peer.transform_stamp = c.pieces_peer_stamp;
        geometry.nodes[0].vertex_count = c.nodes_count;
        geometry.nodes[0].offset = point(c.nodes_offset);
        geometry.nodes[0].vertices = slot(c.nodes_points, points + 256);
        geometry.source_slot = points + 256;
        auto& data = state.points[points];
        data = std::make_unique<Point[]>(2);
        data[0] = point(c.points_values);
        data[1] = point(c.points_values + 3);
    }

    Bytes vertices() const {
        auto& data = state.points.at(points);
        return bytes(std::array{data[0], data[1]});
    }
};

void check_restore() {
    for (const auto& c : restore_cases) {
        Branch b(c, first + 512, first + 768, first + 1024);
        b.geometry.source = {point(c.source_values), point(c.source_values + 3)};
        b.state.object.draw_count = c.object_draw;
        auto object = bytes(b.state.object);
        auto pieces = piece_bytes(b.state);
        auto vertices = b.vertices();
        render_restore_piece_points(
            b.state, slot(c.arg_1, first + 512), c.force != 0, b.geometry.hooks()
        );
        check_buffer(c, restore_changes, restore_object, object, bytes(b.state.object));
        check_buffer(c, restore_changes, restore_pieces, pieces, piece_bytes(b.state));
        check_buffer(c, restore_changes, restore_points, vertices, b.vertices());
        check_buffer(
            c, restore_changes, restore_source, bytes(c.source_values), bytes(b.geometry.source)
        );
    }
}

void check_compositions(
    const Geometry& g, const auto& c, const auto& calls, const ModelBasis& incoming
) {
    OA_CHECK(g.calls.size() == c.call_count);
    size_t i = 0;
    for (const auto& call : std::span(calls).subspan(c.first_call, c.call_count)) {
        const auto& observed = g.calls.at(i);
        OA_CHECK(call.argument_count == 8 && call.arguments[0].buffer == -2);
        for (size_t j = 0; j < 6; ++j)
            OA_CHECK(
                std::bit_cast<uint32_t>(observed.arguments[j]) == call.arguments[j + 1].offset
            );
        const bool original = i == 0 || call.arguments[7].buffer >= 0;
        OA_CHECK(observed.parent == (original ? incoming : answer));
        ++i;
    }
}

void check_basis() {
    using Bits = std::array<uint8_t, 48>;
    for (const auto& c : model_identity_cases) {
        Bits expected{};
        expected.fill(0xa5);
        auto basis = std::bit_cast<ModelBasis>(expected);
        for (const auto& change :
             std::span{model_identity_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == model_identity_output_matrix);
            expected.at(change.offset) = change.value;
        }
        present::core::render_write_identity_matrix(basis);
        OA_CHECK(std::bit_cast<Bits>(basis) == expected);
    }
    for (const auto& c : model_affine_cases) {
        Bits expected{};
        for (const auto& change :
             std::span{model_affine_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == model_affine_output_matrix);
            expected.at(change.offset) = change.value;
        }
        const auto parent = std::bit_cast<ModelBasis>(c.parent_matrix_values);
        for (const bool in_place : {false, true}) {
            ModelBasis result = in_place ? parent : ModelBasis{};
            render_affine_effect_matrix(
                result,
                std::bit_cast<float>(c.pitch),
                std::bit_cast<float>(c.heading),
                std::bit_cast<float>(c.bank),
                std::bit_cast<float>(c.x),
                std::bit_cast<float>(c.y),
                std::bit_cast<float>(c.z),
                in_place ? result : parent
            );
            OA_CHECK(std::bit_cast<Bits>(result) == expected);
        }
    }
}

void check_transform() {
    const auto run = [](const auto& c) {
        Branch b(c, first, first + 512, first + 768);
        auto& piece = b.state.pieces[0];
        piece.offset = point(c.pieces_offset);
        piece.pitch = c.pieces_angles[0];
        piece.heading = c.pieces_angles[1];
        piece.bank = c.pieces_angles[2];
        auto pieces = piece_bytes(b.state);
        auto vertices = b.vertices();
        auto parent = std::bit_cast<ModelBasis>(c.basis_values);
        auto hooks = b.geometry.hooks();
        if constexpr (!requires { c.call_count; })
            hooks.affine = nullptr;
        render_transform_piece(b.state, slot(c.arg_0, first), parent, hooks);
        if constexpr (requires { c.call_count; }) {
            check_buffer(c, transform_changes, transform_pieces, pieces, piece_bytes(b.state));
            check_buffer(c, transform_changes, transform_points, vertices, b.vertices());
            check_compositions(b.geometry, c, transform_calls, parent);
        } else {
            check_buffer(
                c, live_transform_changes, live_transform_pieces, pieces, piece_bytes(b.state)
            );
            check_buffer(c, live_transform_changes, live_transform_points, vertices, b.vertices());
        }
    };
    for (const auto& c : transform_cases)
        run(c);
    for (const auto& c : live_transform_cases)
        run(c);
}

void check_rotation() {
    const auto run = [](const auto& c, bool cached) {
        Geometry g{first + 1280};
        KingdomsUnit unit{};
        unit.bank = c.unit_angles[0];
        unit.heading = c.unit_angles[1];
        unit.pitch = c.unit_angles[2];
        unit.script_machine = slot(c.unit_machine, first + 512);
        ModelState state{unit.script_machine};
        state.pieces.resize(1);
        state.object.draw_count = c.state_draw;
        state.object.transform_dirty = c.state_dirty;
        state.object.bank = c.state_angles[0];
        state.object.heading = c.state_angles[1];
        state.object.pitch = c.state_angles[2];
        state.object.root_piece = slot(c.state_root, state.reference);
        auto& root = state.pieces[0];
        root.model = slot(c.state_model, g.base);
        root.offset = point(c.state_offset);
        root.transform_stamp = c.state_stamp;
        root.flags = c.state_flags;
        auto before = model_bytes(state);
        auto hooks = g.hooks();
        if constexpr (!requires { c.call_count; }) {
            hooks.identity = nullptr;
            hooks.affine = nullptr;
        }
        if (cached) {
            std::array<uint8_t, sizeof(KingdomsModelPiece)> storage{};
            auto& live = *new (storage.data()) KingdomsModelPiece(root);
            const auto base = state.reference + static_cast<oa_ref32>(sizeof(KingdomsModelObject));
            render_build_object_rotation(ModelView{state.object, storage, base}, unit, hooks);
            root = live;
        } else {
            render_build_object_rotation(state, unit, hooks);
        }
        if constexpr (requires { c.call_count; }) {
            check_buffer(c, rotate_changes, rotate_state, before, model_bytes(state));
            OA_CHECK(g.identities == (c.call_count ? 1u : 0u));
            check_compositions(g, c, rotate_calls, identity);
        } else {
            check_buffer(c, live_rotate_changes, live_rotate_state, before, model_bytes(state));
        }
    };
    for (const auto& c : rotate_cases) {
        run(c, false);
        run(c, true);
    }
    for (const auto& c : live_rotate_cases) {
        run(c, false);
        run(c, true);
    }
}

void check_build() {
    constexpr auto nodes = first + 768;
    constexpr auto unit_slot = first + 1024;
    constexpr auto definition_slot = first + 1536;
    constexpr auto shadow_slot = first + 2304;
    constexpr auto text = first + 3072;
    constexpr auto emitter_slot = first + 3328;
    constexpr oa_ref32 methods = 81;
    constexpr oa_ref32 head = 47;
    const auto run = [](const auto& c, auto& changes, int buffer, auto calls, BuildSlot& effect) {
        Geometry g{nodes};
        g.nodes[0].name = slot(c.nodes_first, text);
        g.nodes[0].child = slot(c.nodes_child, nodes);
        g.nodes[1].name = slot(c.nodes_second, text);
        auto h = g.hooks();
        h.count = [](void*, oa_ref32) -> uint32_t { return 2; };
        h.point_list =
            [](void* ctx, ModelState& state, oa_ref32 root, oa_ref32 parent) -> oa_ref32 {
            const auto& geometry = *static_cast<Geometry*>(ctx);
            OA_CHECK(parent == 0 && root == geometry.base);
            state.object.piece_count = 2;
            state.pieces[0].model = root;
            state.pieces[0].vertices = 735;
            state.pieces[0].child = state.reference + 516;
            state.pieces[1].model = geometry.nodes[0].child;
            state.pieces[1].vertices = 777;
            state.pieces[1].parent = state.reference + 460;
            return state.reference + 460;
        };
        h.name = [](void* ctx, oa_ref32 ref) -> std::string_view {
            auto& geometry = *static_cast<Geometry*>(ctx);
            ++geometry.orders;
            return geometry.strings + (ref - text);
        };
        KingdomsUnit unit{};
        unit.def = slot(c.unit_definition, definition_slot);
        unit.flags = c.unit_flags;
        KingdomsUnitDef definition{};
        definition.side = c.definition_side;
        definition.extent_min_x = c.definition_low[0];
        definition.extent_min_y = c.definition_low[1];
        definition.extent_min_z = c.definition_low[2];
        definition.extent_max_x = c.definition_high[0];
        definition.extent_or_model = c.definition_high[1];
        definition.extent_max_z = c.definition_high[2];
        definition.bmcode = c.definition_bm;
        definition.trait_flags = c.definition_traits;
        definition.shadow = slot(c.definition_shadow, shadow_slot);
        oa::formats::gaf::Sequence sequence{};
        sequence.repeat_flags = c.sequence_repeat;
        sequence.frames.resize(c.sequence_count);
        sequence.frames[0].duration = c.sequence_delay;
        const auto strings = std::bit_cast<std::array<char, 16>>(c.text_words);
        g.strings = strings.data();
        const std::string_view names[] = {
            strings.data() + c.names_slots[0].offset, strings.data() + c.names_slots[1].offset
        };
        UnitModel owner{
            slot(c.arg_2, unit_slot),
            unit,
            definition,
            std::span(names).first(static_cast<size_t>(c.script_count)),
            &sequence,
            c.detail != 0,
            c.low,
            c.high
        };
        auto state = render_build_unit_object_state(
            first, slot(c.arg_0, nodes), owner, effect.reference ? &effect : nullptr, h
        );
        OA_CHECK(g.orders == (c.script_count ? 3u : 0u));
        OA_CHECK(state->reference == slot(c.result, first));
        OA_CHECK(
            state->pieces[state->object.root_piece == first + 460 ? 0 : 1].model ==
            slot(calls[0].arguments[0], nodes)
        );
        OA_CHECK(state->object.palette_slot == calls[0].arguments[1].offset);
        OA_CHECK(calls[1].arguments[0].offset == sizeof(BuildEmitter));
        OA_CHECK(state->object.build_emitter == effect.reference);
        check_buffer(c, changes, buffer, Bytes(572), model_bytes(*state));
    };

    for (const auto& c : build_cases) {
        const auto calls = std::span(build_calls).subspan(c.first_call, c.call_count);
        OA_CHECK(calls[0].called == build_calls_state && calls[1].called == build_calls_reserve);
        BuildSlot effect{slot(calls[1].result, emitter_slot), methods, head};
        run(c, build_changes, build_state, calls, effect);
        if (c.call_count == 3) {
            const auto& init = calls[2];
            OA_CHECK(init.called == build_calls_init && init.argument_count == 5);
            OA_CHECK(effect.reference == slot(init.arguments[0], emitter_slot));
            OA_CHECK(effect.emitter.owner == slot(init.arguments[1], unit_slot));
            OA_CHECK(effect.emitter.radius == static_cast<int32_t>(init.arguments[2].offset));
            OA_CHECK(effect.emitter.span == static_cast<int32_t>(init.arguments[3].offset));
            OA_CHECK(effect.emitter.capacity == static_cast<uint32_t>(init.arguments[4].offset));
            OA_CHECK(slot(init.result, emitter_slot) == effect.reference);
        }
    }

    for (const auto& c : construct_cases) {
        constexpr auto head_slot = first + 3584;
        const auto calls = std::span(construct_calls).subspan(c.first_call, c.call_count);
        OA_CHECK(
            calls[0].called == construct_calls_state && calls[1].called == construct_calls_reserve
        );
        BuildSlot effect{slot(calls[1].result, emitter_slot), methods, head};
        effect.emitter.head = slot(c.emitter_head, head_slot);
        effect.emitter.live = c.emitter_count;
        effect.links = {slot(c.head_links[0], head_slot), slot(c.head_links[1], head_slot), {}};

        const auto expected = [&](int buffer, auto record) {
            auto data = bytes(record);
            apply_changes(c, construct_changes, buffer, data);
            std::memcpy(&record, data.data(), sizeof(record));
            return record;
        };
        auto emitter = expected(construct_emitter, effect.emitter);
        auto links = expected(construct_head, effect.links);
        // The owner supplies slots for the method table and the pool node.
        const auto owner_slot = [&](oa_ref32 ref) {
            return ref == slot(c.pool, head_slot) ? effect.head : ref;
        };
        if (emitter.methods)
            emitter.methods = effect.methods;
        emitter.head = owner_slot(emitter.head);
        links.next = owner_slot(links.next);
        links.previous = owner_slot(links.previous);

        run(c, construct_changes, construct_state, calls, effect);
        OA_CHECK(bytes(effect.emitter) == bytes(emitter));
        OA_CHECK(effect.links.next == links.next);
        OA_CHECK(effect.links.previous == links.previous);
    }
}

/// Observes release order without retaining references to the freed model.
struct ReleaseLog {
    std::array<const Point*, 3> arrays{};
    std::array<oa_ref32, 3> slots{};
    std::array<oa_ref32, 12> calls{};
    size_t count{};
    bool locked{};
};

ReleaseLog* active{};

} // namespace

void* operator new[](size_t size) {
    return ::operator new(size);
}

void operator delete[](void* memory) noexcept {
    if (active)
        for (size_t i = 0; i < 3; ++i)
            if (memory == active->arrays[i]) {
                active->calls[active->count++] = active->slots[i];
                active->arrays[i] = nullptr;
            }
    ::operator delete(memory);
}

void operator delete[](void* memory, size_t) noexcept {
    ::operator delete[](memory);
}

namespace {
void check_release() {
    for (const auto& c : release_cases) {
        ReleaseLog log{};
        auto state = std::make_unique<ModelState>();
        state->reference = slot(c.arg_0, first);
        auto& object = state->object;
        object.piece_count = c.state_count;
        state->pieces.resize(static_cast<size_t>(c.state_count));
        object.build_emitter = slot(c.state_emitters[0], first + 768);
        object.wake_emitter = slot(c.state_emitters[1], first + 768);
        object.smoke_emitter = slot(c.state_emitters[2], first + 768);
        object.spray_emitter = slot(c.state_emitters[3], first + 768);
        object.damage_flame_emitter = slot(c.state_emitters[4], first + 768);
        object.first_surface.resource = first + 36;
        object.second_surface.resource = first + 120;
        object.shadow.resource = first + 204;
        object.build_shimmer.resource = first + 288;
        log.slots = {c.state_first, c.state_second, c.state_third};
        for (size_t i = 0; i < state->pieces.size(); ++i) {
            state->pieces[i].vertices = log.slots[i];
            auto& array = state->points[log.slots[i]];
            array = std::make_unique<Point[]>(1);
            log.arrays[i] = array.get();
        }
        PieceHooks hooks{};
        hooks.context = &log;
        hooks.drop_emitter = [](void* ctx, oa_ref32 emitter, uint8_t flags) {
            auto& trace = *static_cast<ReleaseLog*>(ctx);
            trace.calls.at(trace.count++) = emitter;
            OA_CHECK(flags == 1);
            return emitter;
        };
        present::core::PictureHooks pictures{};
        pictures.context = &log;
        pictures.lock = [](void* ctx) { static_cast<ReleaseLog*>(ctx)->locked = true; };
        pictures.unlock = [](void* ctx) { static_cast<ReleaseLog*>(ctx)->locked = false; };
        pictures.release = [](void* ctx, oa_ref32& resource) {
            auto& trace = *static_cast<ReleaseLog*>(ctx);
            OA_CHECK(trace.locked);
            trace.calls.at(trace.count++) = resource;
            resource = 0;
        };
        using namespace oa::kingdoms::sim::core::cache;
        CacheBlock blocks[] = {
            {first + 44, 8}, {first + 128, 8}, {first + 212, 8}, {first + 296, 8}
        };
        ObjectCache cache{};
        cache.capacity = sizeof(blocks);
        cache.base = reinterpret_cast<uint8_t*>(blocks);
        active = &log;
        render_free_model_object_state(state, &cache, pictures, hooks);
        active = nullptr;
        for (const auto& block : blocks)
            OA_CHECK(block.owner == 0);
        OA_CHECK(!state && !log.locked);
        const auto calls = std::span(release_calls).subspan(c.first_call, c.call_count);
        OA_CHECK(log.count + 1 == calls.size());
        for (size_t i = 0; i + 1 < calls.size(); ++i) {
            const auto& call = calls[i];
            const auto base = call.called == release_calls_drop ? first + 768 : first;
            OA_CHECK(log.calls.at(i) == slot(call.arguments[0], base));
            if (call.called == release_calls_drop)
                OA_CHECK(call.arguments[1].offset == 1);
        }
        OA_CHECK(
            calls.back().called == release_calls_free &&
            slot(calls.back().arguments[0], first) == first
        );
    }
}
} // namespace

int main() {
    OA_CHECK(pieces_not_implemented().empty());
    check_count();
    check_angles();
    check_stamp();
    check_link_bounds();
    check_link();
    check_allocate();
    check_restore();
    check_basis();
    check_transform();
    check_rotation();
    check_build();
    check_release();
    return oa::test::check_exit_status();
}
