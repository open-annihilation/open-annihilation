// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle controls, radar image lifetime and end-of-match panels.
#include "oa/kingdoms/ui/hud/battle_widgets.hpp"

#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/ui/hud/unit_card.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <string>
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
namespace orders = sim::orders;
namespace bank = oa::data::save_bank;
namespace profiles = frontend::profiles;

// Reference cases, generated: set rjgqzqqjxr, 16 cases. Do not edit by hand.
enum BuildQuantityBuffer : int8_t {
    build_quantity_button,
    build_quantity_product,
    build_quantity_game,
    build_quantity_units,
    build_quantity_order
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildQuantityRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BuildQuantityCase {
    const char* name{};
    BuildQuantityRef self{};
    uint8_t button_enabled{};
    BuildQuantityRef button_definition{};
    uint16_t product_id{};
    BuildQuantityRef game_begin{};
    BuildQuantityRef game_end{};
    uint32_t units_motion{};
    uint32_t units_flags{};
    BuildQuantityRef units_head{};
    uint32_t order_kind{};
    uint32_t order_marks{};
    int32_t order_amount{};
    BuildQuantityRef world{};
    uint32_t selected{};
    uint16_t slot{};
    bool selected_written{};
    uint32_t selected_after{};
    bool slot_written{};
    uint16_t slot_after{};
    /// Index into build_quantity_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BuildQuantityCase build_quantity_cases[] = {
    {"three",
     {build_quantity_button, 0},
     1u,
     {build_quantity_product, 0},
     19u,
     {build_quantity_units, 0},
     {build_quantity_units, 312},
     0u,
     16777216u,
     {build_quantity_order, 0},
     19u,
     256u,
     3,
     {build_quantity_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     0,
     1},
    {"last decimal",
     {build_quantity_button, 0},
     1u,
     {build_quantity_product, 0},
     19u,
     {build_quantity_units, 0},
     {build_quantity_units, 312},
     0u,
     16777216u,
     {build_quantity_order, 0},
     19u,
     256u,
     9999999,
     {build_quantity_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     1,
     1},
    {"first repeating",
     {build_quantity_button, 0},
     1u,
     {build_quantity_product, 0},
     19u,
     {build_quantity_units, 0},
     {build_quantity_units, 312},
     0u,
     16777216u,
     {build_quantity_order, 0},
     19u,
     256u,
     10000000,
     {build_quantity_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     2,
     1},
    {"mobile",
     {build_quantity_button, 0},
     1u,
     {build_quantity_product, 0},
     19u,
     {build_quantity_units, 0},
     {build_quantity_units, 312},
     1u,
     16777216u,
     {build_quantity_order, 0},
     19u,
     256u,
     3,
     {build_quantity_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     3,
     1},
    {"mobile repeating",
     {build_quantity_button, 0},
     1u,
     {build_quantity_product, 0},
     19u,
     {build_quantity_units, 0},
     {build_quantity_units, 312},
     1u,
     16777216u,
     {build_quantity_order, 0},
     19u,
     256u,
     10000001,
     {build_quantity_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     4,
     1},
    {"empty",
     {build_quantity_button, 0},
     1u,
     {build_quantity_product, 0},
     19u,
     {build_quantity_units, 0},
     {build_quantity_units, 312},
     0u,
     16777216u,
     {build_quantity_order, 0},
     19u,
     256u,
     0,
     {build_quantity_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     5,
     1},
    {"disabled",
     {build_quantity_button, 0},
     0u,
     {build_quantity_product, 0},
     19u,
     {build_quantity_units, 0},
     {build_quantity_units, 312},
     0u,
     16777216u,
     {build_quantity_order, 0},
     19u,
     256u,
     3,
     {build_quantity_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     6,
     0},
    {"deselected",
     {build_quantity_button, 0},
     1u,
     {build_quantity_product, 0},
     19u,
     {build_quantity_units, 0},
     {build_quantity_units, 312},
     0u,
     16777216u,
     {build_quantity_order, 0},
     19u,
     256u,
     3,
     {build_quantity_game, 0},
     0u,
     1u,
     false,
     0,
     false,
     0,
     6,
     1},
    {"group",
     {build_quantity_button, 0},
     1u,
     {build_quantity_product, 0},
     19u,
     {build_quantity_units, 0},
     {build_quantity_units, 312},
     0u,
     16777216u,
     {build_quantity_order, 0},
     19u,
     256u,
     3,
     {build_quantity_game, 0},
     2u,
     1u,
     false,
     0,
     false,
     0,
     7,
     1},
    {"no slot",
     {build_quantity_button, 0},
     1u,
     {build_quantity_product, 0},
     19u,
     {build_quantity_units, 0},
     {build_quantity_units, 312},
     0u,
     16777216u,
     {build_quantity_order, 0},
     19u,
     256u,
     3,
     {build_quantity_game, 0},
     1u,
     0u,
     false,
     0,
     false,
     0,
     8,
     1},
    {"past end",
     {build_quantity_button, 0},
     1u,
     {build_quantity_product, 0},
     19u,
     {build_quantity_units, 0},
     {build_quantity_units, 311},
     0u,
     16777216u,
     {build_quantity_order, 0},
     19u,
     256u,
     3,
     {build_quantity_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     9,
     1},
    {"dead",
     {build_quantity_button, 0},
     1u,
     {build_quantity_product, 0},
     19u,
     {build_quantity_units, 0},
     {build_quantity_units, 312},
     0u,
     0u,
     {build_quantity_order, 0},
     19u,
     256u,
     3,
     {build_quantity_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     10,
     1},
    {"missing product",
     {build_quantity_button, 0},
     1u,
     {-1, 0},
     19u,
     {build_quantity_units, 0},
     {build_quantity_units, 312},
     0u,
     16777216u,
     {build_quantity_order, 0},
     19u,
     256u,
     3,
     {build_quantity_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     11,
     1},
    {"other type",
     {build_quantity_button, 0},
     1u,
     {build_quantity_product, 0},
     19u,
     {build_quantity_units, 0},
     {build_quantity_units, 312},
     0u,
     16777216u,
     {build_quantity_order, 0},
     20u,
     256u,
     3,
     {build_quantity_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     12,
     1},
    {"unmarked",
     {build_quantity_button, 0},
     1u,
     {build_quantity_product, 0},
     19u,
     {build_quantity_units, 0},
     {build_quantity_units, 312},
     0u,
     16777216u,
     {build_quantity_order, 0},
     19u,
     0u,
     3,
     {build_quantity_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     13,
     1},
    {"signed",
     {build_quantity_button, 0},
     1u,
     {build_quantity_product, 0},
     19u,
     {build_quantity_units, 0},
     {build_quantity_units, 312},
     0u,
     16777216u,
     {build_quantity_order, 0},
     19u,
     256u,
     -1,
     {build_quantity_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     14,
     1},
};

enum BuildQuantityCalled : uint8_t { build_quantity_calls_caption };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuildQuantityCall {
    BuildQuantityCalled called{};
    uint8_t argument_count{};
    BuildQuantityRef arguments[3]{};
    BuildQuantityRef result{};
};

inline constexpr BuildQuantityCall build_quantity_calls[] = {
    {build_quantity_calls_caption, 3, {{build_quantity_button, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {build_quantity_calls_caption, 3, {{build_quantity_button, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {build_quantity_calls_caption, 3, {{build_quantity_button, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {build_quantity_calls_caption, 3, {{build_quantity_button, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {build_quantity_calls_caption, 3, {{build_quantity_button, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {build_quantity_calls_caption, 3, {{build_quantity_button, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {build_quantity_calls_caption, 3, {{build_quantity_button, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {build_quantity_calls_caption, 3, {{build_quantity_button, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {build_quantity_calls_caption, 3, {{build_quantity_button, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {build_quantity_calls_caption, 3, {{build_quantity_button, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {build_quantity_calls_caption, 3, {{build_quantity_button, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {build_quantity_calls_caption, 3, {{build_quantity_button, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {build_quantity_calls_caption, 3, {{build_quantity_button, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {build_quantity_calls_caption, 3, {{build_quantity_button, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {build_quantity_calls_caption, 3, {{build_quantity_button, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases rjgqzqqjxr.

// Reference cases, generated: set qxsvvptjyp, 32 cases. Do not edit by hand.
enum ActionBuffer : int8_t { action_button, action_label, action_game, action_units, action_defs };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ActionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ActionCase {
    ActionRef self{};
    uint8_t add{};
    ActionRef button_label{};
    ActionRef game_begin{};
    ActionRef game_end{};
    ActionRef game_defs{};
    uint32_t game_keys{};
    uint8_t game_mode{};
    uint16_t game_old{};
    uint32_t game_ghost{};
    uint32_t game_commands{};
    uint32_t game_latch{};
    uint32_t units_flags{};
    uint8_t defs_code{};
    ActionRef world{};
    /// Index into action_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into action_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ActionCase action_cases[] = {
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     0u,
     3u,
     0u,
     0u,
     8u,
     0u,
     0u,
     0u,
     {action_game, 0},
     0,
     1,
     0,
     0},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     0u,
     3u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {action_game, 0},
     1,
     0,
     0,
     2},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     0u,
     3u,
     0u,
     0u,
     0u,
     0u,
     16u,
     0u,
     {action_game, 0},
     1,
     0,
     2,
     2},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     0u,
     3u,
     0u,
     0u,
     0u,
     0u,
     16777216u,
     0u,
     {action_game, 0},
     1,
     0,
     4,
     2},
    {{action_button, 0},
     0u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     0u,
     3u,
     0u,
     0u,
     0u,
     0u,
     16777232u,
     0u,
     {action_game, 0},
     1,
     0,
     6,
     3},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     4u,
     3u,
     0u,
     0u,
     0u,
     0u,
     50331664u,
     1u,
     {action_game, 0},
     1,
     0,
     9,
     3},
    {{action_button, 0},
     0u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     12u,
     3u,
     0u,
     0u,
     0u,
     0u,
     50331664u,
     1u,
     {action_game, 0},
     1,
     0,
     12,
     3},
    {{action_button, 0},
     2u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     8u,
     3u,
     2u,
     42u,
     513u,
     0u,
     16777232u,
     1u,
     {action_game, 0},
     1,
     4,
     15,
     4},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     4u,
     3u,
     1u,
     43u,
     769u,
     0u,
     16777232u,
     1u,
     {action_game, 0},
     5,
     2,
     19,
     3},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     8u,
     3u,
     0u,
     0u,
     257u,
     0u,
     16777232u,
     2u,
     {action_game, 0},
     7,
     3,
     22,
     3},
    {{action_button, 0},
     0u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     4u,
     3u,
     0u,
     0u,
     0u,
     0u,
     16777232u,
     0u,
     {action_game, 0},
     10,
     1,
     25,
     3},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     0u,
     3u,
     0u,
     0u,
     0u,
     0u,
     50331664u,
     0u,
     {action_game, 0},
     11,
     2,
     28,
     3},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 311},
     {action_defs, 0},
     0u,
     3u,
     0u,
     0u,
     0u,
     0u,
     16777232u,
     1u,
     {action_game, 0},
     13,
     0,
     31,
     2},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     0u,
     3u,
     0u,
     0u,
     0u,
     0u,
     16777232u,
     1u,
     {action_game, 0},
     13,
     0,
     33,
     2},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     0u,
     3u,
     0u,
     0u,
     0u,
     0u,
     16777232u,
     1u,
     {action_game, 0},
     13,
     0,
     35,
     2},
    {{action_button, 0},
     0u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     4u,
     3u,
     0u,
     0u,
     0u,
     0u,
     50331664u,
     1u,
     {action_game, 0},
     13,
     0,
     37,
     3},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     8u,
     3u,
     0u,
     0u,
     0u,
     0u,
     50331664u,
     0u,
     {action_game, 0},
     13,
     0,
     40,
     3},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     1u,
     3u,
     0u,
     0u,
     1u,
     0u,
     16777232u,
     1u,
     {action_game, 0},
     13,
     2,
     43,
     3},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     1u,
     3u,
     0u,
     0u,
     0u,
     0u,
     50331664u,
     1u,
     {action_game, 0},
     15,
     0,
     46,
     3},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     0u,
     3u,
     0u,
     0u,
     0u,
     0u,
     16777217u,
     0u,
     {action_game, 0},
     15,
     0,
     49,
     2},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     0u,
     3u,
     0u,
     0u,
     0u,
     0u,
     16777232u,
     1u,
     {action_game, 0},
     15,
     2,
     51,
     3},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     8u,
     3u,
     0u,
     0u,
     0u,
     0u,
     16777232u,
     1u,
     {action_game, 0},
     17,
     3,
     54,
     3},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     2u,
     3u,
     0u,
     0u,
     0u,
     0u,
     50331664u,
     1u,
     {action_game, 0},
     20,
     0,
     57,
     3},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {-1, 4294967040},
     {action_units, 312},
     {action_defs, 0},
     0u,
     3u,
     0u,
     0u,
     0u,
     0u,
     16777232u,
     1u,
     {action_game, 0},
     20,
     0,
     60,
     2},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {-1, 4294966984},
     {action_units, 312},
     {action_defs, 0},
     0u,
     3u,
     0u,
     0u,
     0u,
     0u,
     16777232u,
     1u,
     {action_game, 0},
     20,
     0,
     62,
     2},
    {{action_button, 0},
     0u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     4u,
     3u,
     0u,
     0u,
     0u,
     0u,
     16777232u,
     0u,
     {action_game, 0},
     20,
     0,
     64,
     3},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     0u,
     3u,
     0u,
     0u,
     0u,
     0u,
     16777232u,
     0u,
     {action_game, 0},
     20,
     0,
     67,
     3},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     4u,
     3u,
     0u,
     0u,
     0u,
     0u,
     16777232u,
     0u,
     {action_game, 0},
     20,
     0,
     70,
     3},
    {{action_button, 0},
     0u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     0u,
     3u,
     0u,
     0u,
     0u,
     0u,
     50331664u,
     1u,
     {action_game, 0},
     20,
     0,
     73,
     3},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     8u,
     3u,
     0u,
     0u,
     0u,
     0u,
     50331664u,
     1u,
     {action_game, 0},
     20,
     0,
     76,
     3},
    {{action_button, 0},
     1u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     0u,
     3u,
     0u,
     42u,
     296u,
     2u,
     0u,
     0u,
     {action_game, 0},
     20,
     1,
     79,
     1},
    {{action_button, 0},
     0u,
     {action_label, 0},
     {action_units, 0},
     {action_units, 312},
     {action_defs, 0},
     4u,
     3u,
     0u,
     42u,
     352u,
     2u,
     16777232u,
     0u,
     {action_game, 0},
     21,
     3,
     80,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ActionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ActionChange action_changes[] = {
    {action_game, 95795, 0x00}, {action_game, 95788, 0x0e}, {action_game, 95789, 0x01},
    {action_game, 95791, 0x00}, {action_game, 95796, 0x03}, {action_game, 95788, 0x0e},
    {action_game, 95796, 0x02}, {action_game, 95788, 0x0e}, {action_game, 95789, 0x01},
    {action_game, 95796, 0x00}, {action_game, 95788, 0x01}, {action_game, 95788, 0x0e},
    {action_game, 95789, 0x01}, {action_game, 95788, 0x0e}, {action_game, 95789, 0x01},
    {action_game, 95788, 0x0e}, {action_game, 95789, 0x01}, {action_game, 95788, 0x0e},
    {action_game, 95789, 0x01}, {action_game, 95796, 0x01}, {action_game, 95795, 0x00},
    {action_game, 95788, 0x01}, {action_game, 95791, 0x00}, {action_game, 95795, 0x00},
};

enum ActionCalled : uint8_t {
    action_calls_lookup,
    action_calls_selected,
    action_calls_queue,
    action_calls_free_ghost,
    action_calls_play,
    action_calls_release_drag
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ActionCall {
    ActionCalled called{};
    uint8_t argument_count{};
    ActionRef arguments[4]{};
    ActionRef result{};
};

inline constexpr ActionCall action_calls[] = {
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 0}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_queue, 3, {{action_label, 0}, {action_units, 312}, {-1, 4294967295}}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_queue, 3, {{action_label, 0}, {action_units, 312}, {-1, 5}}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_queue, 3, {{action_label, 0}, {action_units, 312}, {-1, 4284967296}}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_free_ghost, 1, {{-1, 42}}, {-1, 0}},
    {action_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_queue, 3, {{action_label, 0}, {action_units, 312}, {-1, 4284967296}}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 2}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_queue, 3, {{action_label, 0}, {action_units, 312}, {-1, 4294967291}}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 0}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_queue, 3, {{action_label, 0}, {action_units, 312}, {-1, 10000000}}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_queue, 3, {{action_label, 0}, {action_units, 312}, {-1, 1}}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_play, 4, {{-3, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_queue, 3, {{action_label, 0}, {action_units, 312}, {-1, 1}}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 0}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_queue, 3, {{action_label, 0}, {action_units, 312}, {-1, 4294967291}}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 0}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_queue, 3, {{action_label, 0}, {action_units, 312}, {-1, 1}}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 0}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_queue, 3, {{action_label, 0}, {action_units, 312}, {-1, 5}}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_queue, 3, {{action_label, 0}, {action_units, 312}, {-1, 4294967295}}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_queue, 3, {{action_label, 0}, {action_units, 312}, {-1, 10000000}}, {-1, 0}},
    {action_calls_release_drag, 0, {}, {-1, 0}},
    {action_calls_lookup, 1, {{action_label, 0}}, {-1, 1}},
    {action_calls_selected, 0, {}, {-1, 1}},
    {action_calls_queue, 3, {{action_label, 0}, {action_units, 312}, {-1, 4284967296}}, {-1, 0}},
    {action_calls_release_drag, 0, {}, {-1, 0}},
    {action_calls_free_ghost, 1, {{-1, 42}}, {-1, 0}},
};
// End of reference cases qxsvvptjyp.

// Reference cases, generated: set rjkxzskvxj, 10 cases. Do not edit by hand.
enum AdjustBuffer : int8_t { adjust_unit, adjust_piece, adjust_scripts };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AdjustRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AdjustCase {
    uint32_t type_word{};
    AdjustRef owner{};
    uint32_t parameter{};
    int32_t amount{};
    AdjustRef unit_head{};
    uint8_t piece_kind{};
    int32_t piece_count{};
    int32_t piece_extra{};
    AdjustRef table{};
    /// Index into adjust_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr AdjustCase adjust_cases[] = {
    {7u, {adjust_unit, 0}, 0u, -5, {adjust_piece, 0}, 7u, 0, 40, {adjust_scripts, 0}, 0, 1},
    {7u, {adjust_unit, 0}, 0u, -1, {adjust_piece, 0}, 7u, 0, 40, {adjust_scripts, 0}, 1, 1},
    {7u, {adjust_unit, 0}, 0u, 1, {adjust_piece, 0}, 7u, 0, 40, {adjust_scripts, 0}, 2, 1},
    {7u, {adjust_unit, 0}, 0u, 5, {adjust_piece, 0}, 7u, 0, 40, {adjust_scripts, 0}, 3, 1},
    {7u, {adjust_unit, 0}, 0u, 10000000, {adjust_piece, 0}, 7u, 0, 40, {adjust_scripts, 0}, 4, 3},
    {7u, {adjust_unit, 0}, 1u, -5, {adjust_piece, 0}, 7u, 1, 40, {adjust_scripts, 0}, 7, 1},
    {7u, {adjust_unit, 0}, 1u, -1, {adjust_piece, 0}, 7u, 1, 40, {adjust_scripts, 0}, 8, 1},
    {7u, {adjust_unit, 0}, 1u, 1, {adjust_piece, 0}, 7u, 1, 40, {adjust_scripts, 0}, 9, 1},
    {7u, {adjust_unit, 0}, 1u, 5, {adjust_piece, 0}, 7u, 1, 40, {adjust_scripts, 0}, 10, 1},
    {7u, {adjust_unit, 0}, 1u, 10000000, {adjust_piece, 0}, 7u, 1, 40, {adjust_scripts, 0}, 11, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AdjustChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AdjustChange adjust_changes[] = {
    {adjust_piece, 82, 0x23},
    {adjust_piece, 82, 0x27},
    {adjust_piece, 82, 0x29},
    {adjust_piece, 82, 0x2d},
    {adjust_piece, 82, 0x80},
    {adjust_piece, 83, 0x96},
    {adjust_piece, 84, 0x98},
    {adjust_piece, 82, 0x23},
    {adjust_piece, 82, 0x27},
    {adjust_piece, 82, 0x29},
    {adjust_piece, 82, 0x2d},
    {adjust_piece, 82, 0x80},
    {adjust_piece, 83, 0x96},
    {adjust_piece, 84, 0x98},
};

// End of reference cases rjkxzskvxj.
// Reference cases, generated: set xqjpsvghrw, 6 cases. Do not edit by hand.
enum AddBuffer : int8_t { add_button, add_point, add_game, add_desk };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AddRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AddCase {
    AddRef self{};
    AddRef msg{};
    uint32_t button_state{};
    uint32_t button_count{};
    uint32_t point_x{};
    uint32_t point_y{};
    uint8_t game_mode{};
    AddRef desk_capture{};
    AddRef world{};
    AddRef desktop{};
    uint8_t result{};
    /// Index into add_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into add_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AddCase add_cases[] = {
    {{add_button, 0},
     {-1, 0},
     1u,
     3u,
     12u,
     23u,
     0u,
     {add_button, 0},
     {add_game, 0},
     {add_desk, 0},
     0u,
     0,
     0,
     0,
     0},
    {{add_button, 0},
     {add_point, 0},
     1u,
     3u,
     12u,
     23u,
     14u,
     {add_button, 0},
     {add_game, 0},
     {add_desk, 0},
     0u,
     0,
     0,
     0,
     0},
    {{add_button, 0},
     {add_point, 0},
     1u,
     3u,
     12u,
     23u,
     0u,
     {-1, 0},
     {add_game, 0},
     {add_desk, 0},
     0u,
     0,
     0,
     0,
     0},
    {{add_button, 0},
     {add_point, 0},
     0u,
     3u,
     12u,
     23u,
     0u,
     {add_button, 0},
     {add_game, 0},
     {add_desk, 0},
     1u,
     0,
     2,
     0,
     0},
    {{add_button, 0},
     {add_point, 0},
     1u,
     3u,
     12u,
     23u,
     0u,
     {add_button, 0},
     {add_game, 0},
     {add_desk, 0},
     1u,
     2,
     3,
     0,
     1},
    {{add_button, 0},
     {add_point, 0},
     1u,
     3u,
     12u,
     23u,
     0u,
     {add_button, 0},
     {add_game, 0},
     {add_desk, 0},
     1u,
     5,
     3,
     1,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AddChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AddChange add_changes[] = {
    {add_desk, 21, 0x00},
    {add_desk, 23, 0x00},
    {add_button, 60, 0x02},
    {add_desk, 21, 0x00},
    {add_desk, 23, 0x00},
    {add_button, 60, 0x02},
    {add_desk, 21, 0x00},
    {add_desk, 23, 0x00},
};

enum AddCalled : uint8_t { add_calls_hit, add_calls_act };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AddCall {
    AddCalled called{};
    uint8_t argument_count{};
    AddRef arguments[3]{};
    AddRef result{};
};

inline constexpr AddCall add_calls[] = {
    {add_calls_hit, 3, {{add_button, 0}, {-1, 12}, {-1, 23}}, {-1, 256}},
    {add_calls_hit, 3, {{add_button, 0}, {-1, 12}, {-1, 23}}, {-1, 1}},
    {add_calls_act, 2, {{add_button, 0}, {-1, 1}}, {-1, 0}},
};

// End of reference cases xqjpsvghrw.
// Reference cases, generated: set thzrnhsjnw, 2 cases. Do not edit by hand.
enum AnswerBuffer : int8_t { answer_message };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AnswerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AnswerCase {
    AnswerRef msg{};
    uint32_t message_key{};
    uint8_t result{};
};

inline constexpr AnswerCase answer_cases[] = {
    {{-1, 0}, 0u, 0u},
    {{answer_message, 0}, 2882400086u, 0u},
};

// End of reference cases thzrnhsjnw.
// Reference cases, generated: set kgzwtgrkvs, 1 case. Do not edit by hand.
enum ArtBuffer : int8_t { art_desk, art_game, art_window };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ArtRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ArtCase {
    ArtRef self{};
    uint32_t desk_filename{};
    uint32_t desk_parsed{};
    uint32_t desk_seq{};
    uint32_t desk_frame{};
    uint32_t desk_layer{};
    uint32_t desk_palette{};
    ArtRef desk_window{};
    uint32_t game_cursor{};
    ArtRef world{};
    uint32_t handle{};
    uint32_t cursor{};
    bool handle_written{};
    uint32_t handle_after{};
    bool cursor_written{};
    uint32_t cursor_after{};
    /// Index into art_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into art_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ArtCase art_cases[] = {
    {{art_desk, 0},
     51u,
     61u,
     71u,
     81u,
     91u,
     101u,
     {art_window, 0},
     57u,
     {art_game, 0},
     44u,
     0u,
     true,
     4294967295u,
     false,
     0,
     0,
     12,
     0,
     12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ArtChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ArtChange art_changes[] = {
    {art_desk, 0, 0x34},
    {art_desk, 1, 0x15},
    {art_desk, 2, 0x5f},
    {art_desk, 182, 0x00},
    {art_desk, 186, 0x00},
    {art_desk, 190, 0x00},
    {art_desk, 194, 0x00},
    {art_desk, 198, 0x00},
    {art_desk, 202, 0x00},
    {art_desk, 348, 0x00},
    {art_desk, 349, 0x00},
    {art_desk, 350, 0x00},
};

enum ArtCalled : uint8_t {
    art_calls_lock,
    art_calls_enter,
    art_calls_leave,
    art_calls_cursor,
    art_calls_font,
    art_calls_empty,
    art_calls_destroy,
    art_calls_release,
    art_calls_discard,
    art_calls_base
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ArtCall {
    ArtCalled called{};
    uint8_t argument_count{};
    ArtRef arguments[1]{};
    ArtRef result{};
};

inline constexpr ArtCall art_calls[] = {
    {art_calls_lock, 0, {}, {-1, 93}},
    {art_calls_enter, 1, {{-1, 93}}, {-1, 63}},
    {art_calls_cursor, 1, {{-1, 57}}, {-1, 0}},
    {art_calls_font, 1, {{-1, 44}}, {-1, 0}},
    {art_calls_lock, 0, {}, {-1, 93}},
    {art_calls_leave, 1, {{-1, 93}}, {-1, 0}},
    {art_calls_empty, 1, {{art_desk, 351}}, {-1, 0}},
    {art_calls_destroy, 1, {{art_window, 0}}, {-1, 0}},
    {art_calls_discard, 1, {{-1, 61}}, {-1, 0}},
    {art_calls_release, 1, {{-1, 51}}, {-1, 0}},
    {art_calls_discard, 1, {{-1, 101}}, {-1, 0}},
    {art_calls_base, 1, {{art_desk, 0}}, {-1, 0}},
};

// End of reference cases kgzwtgrkvs.
// Reference cases, generated: set zyjjhjkhyz, 5 cases. Do not edit by hand.
enum BuildClassBuffer : int8_t { build_class_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildClassRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BuildClassCase {
    BuildClassRef query{};
    uint8_t text_data[14]{};
    uint8_t result{};
};

inline constexpr BuildClassCase build_class_cases[] = {
    {{-1, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u},
    {{build_class_text, 0},
     {66u, 117u, 105u, 108u, 100u, 66u, 117u, 116u, 116u, 111u, 110u, 0u, 0u, 0u},
     1u},
    {{build_class_text, 0},
     {98u, 117u, 105u, 108u, 100u, 98u, 117u, 116u, 116u, 111u, 110u, 0u, 0u, 0u},
     0u},
    {{build_class_text, 0},
     {66u, 117u, 105u, 108u, 100u, 66u, 117u, 116u, 116u, 111u, 0u, 0u, 0u, 0u},
     0u},
    {{build_class_text, 0},
     {66u, 117u, 105u, 108u, 100u, 66u, 117u, 116u, 116u, 111u, 110u, 33u, 0u, 0u},
     0u},
};

// End of reference cases zyjjhjkhyz.
// Reference cases, generated: set sqmgkjmsmv, 4 cases. Do not edit by hand.
enum ButtonBuffer : int8_t { button_button, button_definition, button_label };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonCase {
    ButtonRef self{};
    ButtonRef unit{};
    /// Bit pattern.
    uint32_t definition_cost{};
    uint8_t definition_text[5]{};
    uint8_t label_text[5]{};
    ButtonRef result{};
    /// Index into button_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into button_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ButtonCase button_cases[] = {
    {{button_button, 0},
     {button_definition, 0},
     0x40fc0000u,
     {71u, 97u, 116u, 101u, 0u},
     {67u, 111u, 115u, 116u, 0u},
     {button_button, 0},
     0,
     5,
     0,
     3},
    {{button_button, 0},
     {button_definition, 0},
     0xc0dc0000u,
     {71u, 97u, 116u, 101u, 0u},
     {67u, 111u, 115u, 116u, 0u},
     {button_button, 0},
     5,
     5,
     3,
     3},
    {{button_button, 0},
     {button_definition, 0},
     0x4f800001u,
     {71u, 97u, 116u, 101u, 0u},
     {67u, 111u, 115u, 116u, 0u},
     {button_button, 0},
     10,
     5,
     6,
     3},
    {{button_button, 0},
     {button_definition, 0},
     0x7149f2cau,
     {71u, 97u, 116u, 101u, 0u},
     {67u, 111u, 115u, 116u, 0u},
     {button_button, 0},
     15,
     5,
     9,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ButtonChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ButtonChange button_changes[] = {
    {button_button, 0, 0x48},   {button_button, 1, 0x13},   {button_button, 2, 0x5f},
    {button_button, 122, 0x11}, {button_button, 124, 0x38}, {button_button, 0, 0x48},
    {button_button, 1, 0x13},   {button_button, 2, 0x5f},   {button_button, 122, 0x11},
    {button_button, 124, 0x38}, {button_button, 0, 0x48},   {button_button, 1, 0x13},
    {button_button, 2, 0x5f},   {button_button, 122, 0x11}, {button_button, 124, 0x38},
    {button_button, 0, 0x48},   {button_button, 1, 0x13},   {button_button, 2, 0x5f},
    {button_button, 122, 0x11}, {button_button, 124, 0x38},
};

enum ButtonCalled : uint8_t { button_calls_base, button_calls_lookup, button_calls_caption };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ButtonCall {
    ButtonCalled called{};
    uint8_t argument_count{};
    ButtonRef arguments[2]{};
    ButtonRef result{};
};

inline constexpr ButtonCall button_calls[] = {
    {button_calls_base, 1, {{button_button, 0}}, {-1, 0}},
    {button_calls_lookup, 1, {{-3, 0}}, {button_label, 0}},
    {button_calls_caption, 2, {{button_button, 0}, {-2, 0}}, {-1, 0}},
    {button_calls_base, 1, {{button_button, 0}}, {-1, 0}},
    {button_calls_lookup, 1, {{-3, 0}}, {button_label, 0}},
    {button_calls_caption, 2, {{button_button, 0}, {-2, 0}}, {-1, 0}},
    {button_calls_base, 1, {{button_button, 0}}, {-1, 0}},
    {button_calls_lookup, 1, {{-3, 0}}, {button_label, 0}},
    {button_calls_caption, 2, {{button_button, 0}, {-2, 0}}, {-1, 0}},
    {button_calls_base, 1, {{button_button, 0}}, {-1, 0}},
    {button_calls_lookup, 1, {{-3, 0}}, {button_label, 0}},
    {button_calls_caption, 2, {{button_button, 0}, {-2, 0}}, {-1, 0}},
};

// End of reference cases sqmgkjmsmv.
// Reference cases, generated: set kkwtthykgv, 3 cases. Do not edit by hand.
enum CloseBuffer : int8_t { close_overlay, close_panel };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CloseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CloseCase {
    CloseRef self{};
    CloseRef overlay_window{};
    uint32_t cursor{};
    bool cursor_written{};
    uint32_t cursor_after{};
    /// Index into close_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into close_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CloseCase close_cases[] = {
    {{close_overlay, 0}, {close_panel, 0}, 0u, false, 0, 0, 0, 0, 2},
    {{close_overlay, 0}, {close_panel, 0}, 46u, true, 0u, 0, 0, 2, 4},
    {{close_overlay, 0}, {close_panel, 0}, 55u, true, 0u, 0, 2, 6, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CloseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CloseChange close_changes[] = {
    {close_overlay, 2, 0x00},
    {close_overlay, 4, 0x00},
};

enum CloseCalled : uint8_t {
    close_calls_restore,
    close_calls_release,
    close_calls_destroy,
    close_calls_remove
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CloseCall {
    CloseCalled called{};
    uint8_t argument_count{};
    CloseRef arguments[2]{};
    CloseRef result{};
};

inline constexpr CloseCall close_calls[] = {
    {close_calls_destroy, 1, {{close_panel, 0}}, {-1, 0}},
    {close_calls_remove, 2, {{close_panel, 0}, {-1, 1}}, {-1, 0}},
    {close_calls_restore, 1, {{-1, 46}}, {-1, 0}},
    {close_calls_release, 1, {{-1, 46}}, {-1, 0}},
    {close_calls_destroy, 1, {{close_panel, 0}}, {-1, 0}},
    {close_calls_remove, 2, {{close_panel, 0}, {-1, 1}}, {-1, 0}},
    {close_calls_restore, 1, {{-1, 55}}, {-1, 0}},
    {close_calls_release, 1, {{-1, 55}}, {-1, 0}},
    {close_calls_destroy, 1, {{close_panel, 0}}, {-1, 0}},
};

// End of reference cases kkwtthykgv.
// Reference cases, generated: set pywhkjpqry, 4 cases. Do not edit by hand.
enum DefeatBuffer : int8_t { defeat_holder, defeat_desktop, defeat_panel };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DefeatRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DefeatCase {
    uint32_t cursor{};
    bool cursor_written{};
    uint32_t cursor_after{};
    /// Index into defeat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DefeatCase defeat_cases[] = {
    {0u, false, 0, 0, 5},
    {0u, true, 939528192u, 5, 10},
    {79u, false, 0, 15, 8},
    {0u, false, 0, 23, 9},
};

enum DefeatCalled : uint8_t {
    defeat_calls_lock,
    defeat_calls_enter,
    defeat_calls_leave,
    defeat_calls_find,
    defeat_calls_allocate,
    defeat_calls_select,
    defeat_calls_load,
    defeat_calls_attach,
    defeat_calls_place
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DefeatCall {
    DefeatCalled called{};
    uint8_t argument_count{};
    DefeatRef arguments[2]{};
    DefeatRef result{};
};

inline constexpr DefeatCall defeat_calls[] = {
    {defeat_calls_lock, 0, {}, {-1, 93}},
    {defeat_calls_enter, 1, {{-1, 93}}, {-1, 63}},
    {defeat_calls_find, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {defeat_calls_lock, 0, {}, {-1, 93}},
    {defeat_calls_leave, 1, {{-1, 93}}, {-1, 0}},
    {defeat_calls_lock, 0, {}, {-1, 93}},
    {defeat_calls_enter, 1, {{-1, 93}}, {-1, 63}},
    {defeat_calls_find, 2, {{-3, 0}, {-1, 0}}, {defeat_desktop, 0}},
    {defeat_calls_allocate, 1, {{-1, 4}}, {defeat_holder, 0}},
    {defeat_calls_select, 2, {{defeat_holder, 0}, {-1, 20}}, {-1, 0}},
    {defeat_calls_load, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {defeat_calls_attach, 2, {{defeat_panel, 0}, {defeat_desktop, 0}}, {-1, 0}},
    {defeat_calls_place, 2, {{defeat_panel, 0}, {-1, 0}}, {-1, 0}},
    {defeat_calls_lock, 0, {}, {-1, 93}},
    {defeat_calls_leave, 1, {{-1, 93}}, {-1, 0}},
    {defeat_calls_lock, 0, {}, {-1, 93}},
    {defeat_calls_enter, 1, {{-1, 93}}, {-1, 63}},
    {defeat_calls_find, 2, {{-3, 0}, {-1, 0}}, {defeat_desktop, 0}},
    {defeat_calls_load, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {defeat_calls_attach, 2, {{defeat_panel, 0}, {defeat_desktop, 0}}, {-1, 0}},
    {defeat_calls_place, 2, {{defeat_panel, 0}, {-1, 0}}, {-1, 0}},
    {defeat_calls_lock, 0, {}, {-1, 93}},
    {defeat_calls_leave, 1, {{-1, 93}}, {-1, 0}},
    {defeat_calls_lock, 0, {}, {-1, 93}},
    {defeat_calls_enter, 1, {{-1, 93}}, {-1, 63}},
    {defeat_calls_find, 2, {{-3, 0}, {-1, 0}}, {defeat_desktop, 0}},
    {defeat_calls_allocate, 1, {{-1, 4}}, {-1, 0}},
    {defeat_calls_load, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {defeat_calls_attach, 2, {{defeat_panel, 0}, {defeat_desktop, 0}}, {-1, 0}},
    {defeat_calls_place, 2, {{defeat_panel, 0}, {-1, 0}}, {-1, 0}},
    {defeat_calls_lock, 0, {}, {-1, 93}},
    {defeat_calls_leave, 1, {{-1, 93}}, {-1, 0}},
};

// End of reference cases pywhkjpqry.
// Reference cases, generated: set ngmhkhqmzv, 2 cases. Do not edit by hand.
enum DesktopBuffer : int8_t { desktop_desk, desktop_game, desktop_strings };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DesktopRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DesktopCase {
    DesktopRef self{};
    DesktopRef desk_first{};
    DesktopRef desk_second{};
    DesktopRef desk_third{};
    DesktopRef desk_fourth{};
    DesktopRef desk_last{};
    uint32_t game_cursor{};
    uint8_t strings_count0{};
    uint8_t strings_count1{};
    uint8_t strings_count2{};
    uint8_t strings_count3{};
    uint8_t strings_count4{};
    DesktopRef world{};
    uint32_t handle{};
    bool handle_written{};
    uint32_t handle_after{};
    /// Index into desktop_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into desktop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DesktopCase desktop_cases[] = {
    {{desktop_desk, 0}, {-1, 0}, {-1, 0}, {-1, 0},     {-1, 0}, {-1, 0}, 76u, 0u, 0u, 0u, 0u, 0u,
     {desktop_game, 0}, 35u,     true,    4294967295u, 0,       3,       0,   10},
    {{desktop_desk, 0},
     {desktop_strings, 1},
     {desktop_strings, 9},
     {desktop_strings, 17},
     {desktop_strings, 25},
     {desktop_strings, 33},
     73u,
     1u,
     0u,
     255u,
     3u,
     2u,
     {desktop_game, 0},
     43u,
     true,
     4294967295u,
     3,
     26,
     10,
     12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DesktopChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DesktopChange desktop_changes[] = {
    {desktop_desk, 0, 0x34},     {desktop_desk, 1, 0x15},     {desktop_desk, 2, 0x5f},
    {desktop_desk, 0, 0x34},     {desktop_desk, 1, 0x15},     {desktop_desk, 2, 0x5f},
    {desktop_desk, 125, 0x00},   {desktop_desk, 126, 0x00},   {desktop_desk, 127, 0x00},
    {desktop_desk, 128, 0x00},   {desktop_desk, 141, 0x00},   {desktop_desk, 142, 0x00},
    {desktop_desk, 143, 0x00},   {desktop_desk, 144, 0x00},   {desktop_desk, 300, 0x00},
    {desktop_desk, 301, 0x00},   {desktop_desk, 302, 0x00},   {desktop_desk, 303, 0x00},
    {desktop_desk, 316, 0x00},   {desktop_desk, 317, 0x00},   {desktop_desk, 318, 0x00},
    {desktop_desk, 319, 0x00},   {desktop_desk, 332, 0x00},   {desktop_desk, 333, 0x00},
    {desktop_desk, 334, 0x00},   {desktop_desk, 335, 0x00},   {desktop_strings, 0, 0x00},
    {desktop_strings, 24, 0x02}, {desktop_strings, 32, 0x01},
};

enum DesktopCalled : uint8_t {
    desktop_calls_lock,
    desktop_calls_enter,
    desktop_calls_leave,
    desktop_calls_cursor,
    desktop_calls_font,
    desktop_calls_empty,
    desktop_calls_close,
    desktop_calls_release,
    desktop_calls_art,
    desktop_calls_base
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DesktopCall {
    DesktopCalled called{};
    uint8_t argument_count{};
    DesktopRef arguments[1]{};
    DesktopRef result{};
};

inline constexpr DesktopCall desktop_calls[] = {
    {desktop_calls_lock, 0, {}, {-1, 93}},
    {desktop_calls_enter, 1, {{-1, 93}}, {-1, 63}},
    {desktop_calls_cursor, 1, {{-1, 76}}, {-1, 0}},
    {desktop_calls_font, 1, {{-1, 35}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 93}},
    {desktop_calls_leave, 1, {{-1, 93}}, {-1, 0}},
    {desktop_calls_empty, 1, {{desktop_desk, 351}}, {-1, 0}},
    {desktop_calls_close, 1, {{desktop_desk, 346}}, {-1, 0}},
    {desktop_calls_art, 1, {{desktop_desk, 182}}, {-1, 0}},
    {desktop_calls_base, 1, {{desktop_desk, 0}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 93}},
    {desktop_calls_enter, 1, {{-1, 93}}, {-1, 63}},
    {desktop_calls_cursor, 1, {{-1, 73}}, {-1, 0}},
    {desktop_calls_font, 1, {{-1, 43}}, {-1, 0}},
    {desktop_calls_lock, 0, {}, {-1, 93}},
    {desktop_calls_leave, 1, {{-1, 93}}, {-1, 0}},
    {desktop_calls_empty, 1, {{desktop_desk, 351}}, {-1, 0}},
    {desktop_calls_close, 1, {{desktop_desk, 346}}, {-1, 0}},
    {desktop_calls_release, 1, {{desktop_strings, 16}}, {-1, 0}},
    {desktop_calls_art, 1, {{desktop_desk, 182}}, {-1, 0}},
    {desktop_calls_release, 1, {{desktop_strings, 8}}, {-1, 0}},
    {desktop_calls_base, 1, {{desktop_desk, 0}}, {-1, 0}},
};

// End of reference cases ngmhkhqmzv.
// Reference cases, generated: set hhvwzvxqxy, 3 cases. Do not edit by hand.
enum HoverBuffer : int8_t { hover_unit, hover_definition };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HoverRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HoverCase {
    uint32_t unused{};
    HoverRef unit_definition{};
    uint8_t definition_text[32]{};
    /// Index into hover_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HoverCase hover_cases[] = {
    {0u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0,
     1},
    {0u,
     {hover_definition, 0},
     {84u, 111u, 119u, 101u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1,
     2},
    {0u,
     {hover_definition, 0},
     {97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 48u,  49u,  50u,  51u,  52u, 53u,
      54u, 55u, 56u, 57u,  97u,  98u,  99u,  100u, 101u, 102u, 103u, 104u, 105u, 106u, 88u, 89u},
     3,
     2},
};

enum HoverCalled : uint8_t { hover_calls_hovered, hover_calls_copy };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HoverCall {
    HoverCalled called{};
    uint8_t argument_count{};
    HoverRef arguments[3]{};
    HoverRef result{};
};

inline constexpr HoverCall hover_calls[] = {
    {hover_calls_hovered, 0, {}, {-1, 0}},
    {hover_calls_hovered, 0, {}, {hover_unit, 0}},
    {hover_calls_copy, 3, {{-3, 0}, {hover_definition, 32}, {-1, 32}}, {-1, 0}},
    {hover_calls_hovered, 0, {}, {hover_unit, 0}},
    {hover_calls_copy, 3, {{-3, 0}, {hover_definition, 32}, {-1, 32}}, {-1, 0}},
};

// End of reference cases hhvwzvxqxy.
// Reference cases, generated: set gjnxzthpjv, 4 cases. Do not edit by hand.
enum DrawBuffer : int8_t { draw_point, draw_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DrawCase {
    DrawRef start{};
    int16_t dx{};
    int16_t dz{};
    uint32_t colour{};
    uint32_t point_x{};
    uint32_t point_z{};
    uint32_t game_x{};
    uint32_t game_z{};
    int32_t game_width{};
    int32_t game_height{};
    DrawRef world{};
    /// Index into draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DrawCase draw_cases[] = {
    {{draw_point, 0},
     3,
     -2,
     2870096982u,
     2147483647u,
     2147514522u,
     8u,
     15u,
     3,
     3,
     {draw_game, 0},
     0,
     3},
    {{draw_point, 0}, -5, 7, 2870096982u, 74565u, 4294853991u, 8u, 15u, 3, 3, {draw_game, 0}, 3, 3},
    {{draw_point, 0}, 0, 0, 1u, 0u, 0u, 0u, 0u, 0, 0, {draw_game, 0}, 6, 3},
    {{draw_point, 0}, 16, 16, 2870096982u, 0u, 0u, 8u, 15u, 3, 3, {draw_game, 0}, 9, 3},
};

enum DrawCalled : uint8_t { draw_calls_height, draw_calls_draw };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawCall {
    DrawCalled called{};
    uint8_t argument_count{};
    DrawRef arguments[5]{};
    DrawRef result{};
};

inline constexpr DrawCall draw_calls[] = {
    {draw_calls_height, 1, {{draw_point, 0}}, {-1, 4294967295}},
    {draw_calls_height, 1, {{-2, 0}}, {-1, 4294967295}},
    {draw_calls_draw,
     5,
     {{-1, 32759}, {-1, 4294934514}, {-1, 4294934522}, {-1, 32752}, {-1, 2870096982}},
     {-1, 0}},
    {draw_calls_height, 1, {{draw_point, 0}}, {-1, 4294967295}},
    {draw_calls_height, 1, {{-2, 0}}, {-1, 4294967295}},
    {draw_calls_draw,
     5,
     {{-1, 4294967289}, {-1, 4294967280}, {-1, 4294967284}, {-1, 4294967287}, {-1, 2870096982}},
     {-1, 0}},
    {draw_calls_height, 1, {{draw_point, 0}}, {-1, 4294967295}},
    {draw_calls_height, 1, {{-2, 0}}, {-1, 4294967295}},
    {draw_calls_draw, 5, {{-1, 0}, {-1, 1}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {draw_calls_height, 1, {{draw_point, 0}}, {-1, 14}},
    {draw_calls_height, 1, {{-2, 0}}, {-1, 18}},
    {draw_calls_draw,
     5,
     {{-1, 4294967288}, {-1, 4294967274}, {-1, 8}, {-1, 4294967288}, {-1, 2870096982}},
     {-1, 0}},
};

// End of reference cases gjnxzthpjv.
// Reference cases, generated: set hkwxgwhvys, 6 cases. Do not edit by hand.
enum MissionBuffer : int8_t {
    mission_radar,
    mission_game,
    mission_mission,
    mission_text,
    mission_source,
    mission_frame,
    mission_palette
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MissionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MissionCase {
    MissionRef self{};
    uint8_t radar_custom{};
    uint32_t radar_width{};
    uint32_t radar_height{};
    MissionRef radar_chars{};
    uint32_t radar_length{};
    uint32_t radar_capacity{};
    MissionRef game_mission{};
    uint8_t mission_data[4]{};
    uint8_t text_data[4]{};
    uint8_t frame_key{};
    MissionRef world{};
    /// Index into mission_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into mission_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MissionCase mission_cases[] = {
    {{mission_radar, 0},
     1u,
     100u,
     97u,
     {mission_text, 1},
     3u,
     31u,
     {mission_mission, 0},
     {77u, 97u, 112u, 0u},
     {79u, 108u, 100u, 0u},
     0u,
     {mission_game, 0},
     0,
     0,
     0,
     0},
    {{mission_radar, 0},
     0u,
     100u,
     97u,
     {mission_text, 1},
     3u,
     31u,
     {mission_mission, 0},
     {0u, 0u, 0u, 0u},
     {79u, 108u, 100u, 0u},
     0u,
     {mission_game, 0},
     0,
     0,
     0,
     0},
    {{mission_radar, 0},
     0u,
     100u,
     97u,
     {mission_text, 1},
     3u,
     31u,
     {mission_mission, 0},
     {77u, 97u, 112u, 0u},
     {77u, 97u, 112u, 0u},
     0u,
     {mission_game, 0},
     0,
     0,
     0,
     1},
    {{mission_radar, 0},
     0u,
     100u,
     97u,
     {mission_text, 1},
     3u,
     31u,
     {mission_mission, 0},
     {77u, 97u, 112u, 0u},
     {79u, 108u, 100u, 0u},
     0u,
     {mission_game, 0},
     0,
     3,
     1,
     5},
    {{mission_radar, 0},
     0u,
     100u,
     97u,
     {mission_text, 1},
     3u,
     31u,
     {mission_mission, 0},
     {77u, 97u, 112u, 0u},
     {79u, 108u, 100u, 0u},
     0u,
     {mission_game, 0},
     3,
     4,
     6,
     17},
    {{mission_radar, 0},
     0u,
     100u,
     97u,
     {mission_text, 1},
     3u,
     31u,
     {mission_mission, 0},
     {77u, 97u, 112u, 0u},
     {79u, 108u, 100u, 0u},
     0u,
     {mission_game, 0},
     7,
     4,
     23,
     17},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MissionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MissionChange mission_changes[] = {
    {mission_text, 1, 0x4d},
    {mission_text, 2, 0x61},
    {mission_text, 3, 0x70},
    {mission_text, 1, 0x4d},
    {mission_text, 2, 0x61},
    {mission_text, 3, 0x70},
    {mission_frame, 8, 0x09},
    {mission_text, 1, 0x4d},
    {mission_text, 2, 0x61},
    {mission_text, 3, 0x70},
    {mission_frame, 8, 0x09},
};

enum MissionCalled : uint8_t {
    mission_calls_lock,
    mission_calls_enter,
    mission_calls_leave,
    mission_calls_install,
    mission_calls_drop,
    mission_calls_name,
    mission_calls_path,
    mission_calls_load,
    mission_calls_renderer,
    mission_calls_scale,
    mission_calls_palette_name,
    mission_calls_palette,
    mission_calls_claim,
    mission_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MissionCall {
    MissionCalled called{};
    uint8_t argument_count{};
    MissionRef arguments[6]{};
    MissionRef result{};
};

inline constexpr MissionCall mission_calls[] = {
    {mission_calls_name, 1, {{mission_mission, 0}}, {mission_mission, 2588}},
    {mission_calls_name, 1, {{mission_mission, 0}}, {mission_mission, 2588}},
    {mission_calls_path, 2, {{mission_mission, 0}, {-1, 1}}, {-1, 123}},
    {mission_calls_load, 4, {{-1, 123}, {-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {mission_calls_install, 3, {{mission_radar, 0}, {-1, 1}, {-1, 4294967295}}, {-1, 0}},
    {mission_calls_name, 1, {{mission_mission, 0}}, {mission_mission, 2588}},
    {mission_calls_name, 1, {{mission_mission, 0}}, {mission_mission, 2588}},
    {mission_calls_path, 2, {{mission_mission, 0}, {-1, 1}}, {-1, 123}},
    {mission_calls_load, 4, {{-1, 123}, {-2, 0}, {-2, 0}, {-1, 1}}, {mission_source, 0}},
    {mission_calls_renderer, 0, {}, {-1, 29}},
    {mission_calls_scale,
     6,
     {{-1, 29}, {mission_source, 0}, {-1, 100}, {-1, 97}, {-1, 384}, {-1, 464}},
     {mission_frame, 0}},
    {mission_calls_palette_name, 1, {{mission_mission, 0}}, {-1, 100}},
    {mission_calls_palette, 1, {{-1, 100}}, {mission_palette, 0}},
    {mission_calls_lock, 0, {}, {-1, 93}},
    {mission_calls_enter, 1, {{-1, 93}}, {-1, 63}},
    {mission_calls_claim,
     4,
     {{-1, 63}, {mission_frame, 0}, {-1, 18}, {mission_palette, 0}},
     {-1, 17}},
    {mission_calls_install, 3, {{mission_radar, 0}, {-1, 1}, {-1, 17}}, {-1, 0}},
    {mission_calls_drop, 1, {{-1, 17}}, {-1, 0}},
    {mission_calls_release, 1, {{mission_frame, 0}}, {-1, 0}},
    {mission_calls_release, 1, {{mission_palette, 0}}, {-1, 0}},
    {mission_calls_lock, 0, {}, {-1, 93}},
    {mission_calls_leave, 1, {{-1, 93}}, {-1, 0}},
    {mission_calls_name, 1, {{mission_mission, 0}}, {mission_mission, 2588}},
    {mission_calls_name, 1, {{mission_mission, 0}}, {mission_mission, 2588}},
    {mission_calls_path, 2, {{mission_mission, 0}, {-1, 1}}, {-1, 123}},
    {mission_calls_load, 4, {{-1, 123}, {-2, 0}, {-2, 0}, {-1, 1}}, {mission_source, 0}},
    {mission_calls_renderer, 0, {}, {-1, 29}},
    {mission_calls_scale,
     6,
     {{-1, 29}, {mission_source, 0}, {-1, 100}, {-1, 97}, {-1, 16}, {-1, 464}},
     {mission_frame, 0}},
    {mission_calls_palette_name, 1, {{mission_mission, 0}}, {-1, 100}},
    {mission_calls_palette, 1, {{-1, 100}}, {mission_palette, 0}},
    {mission_calls_lock, 0, {}, {-1, 93}},
    {mission_calls_enter, 1, {{-1, 93}}, {-1, 63}},
    {mission_calls_claim,
     4,
     {{-1, 63}, {mission_frame, 0}, {-1, 18}, {mission_palette, 0}},
     {-1, 17}},
    {mission_calls_install, 3, {{mission_radar, 0}, {-1, 1}, {-1, 17}}, {-1, 0}},
    {mission_calls_drop, 1, {{-1, 17}}, {-1, 0}},
    {mission_calls_release, 1, {{mission_frame, 0}}, {-1, 0}},
    {mission_calls_release, 1, {{mission_palette, 0}}, {-1, 0}},
    {mission_calls_lock, 0, {}, {-1, 93}},
    {mission_calls_leave, 1, {{-1, 93}}, {-1, 0}},
    {mission_calls_name, 1, {{mission_mission, 0}}, {mission_mission, 2588}},
};

// End of reference cases hkwxgwhvys.
// Reference cases, generated: set txxwpkgxng, 5 cases. Do not edit by hand.
enum PressBuffer : int8_t { press_button, press_point, press_game, press_desk, press_audio };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PressRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PressCase {
    PressRef self{};
    PressRef message{};
    uint32_t button_state{};
    uint32_t button_count{};
    PressRef button_sounds{};
    uint8_t game_mode{};
    PressRef desk_capture{};
    uint32_t audio_ids[3]{};
    PressRef world{};
    PressRef desktop{};
    uint8_t result{};
    /// Index into press_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into press_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PressCase press_cases[] = {
    {{press_button, 0},
     {press_point, 0},
     2u,
     3u,
     {press_audio, 0},
     13u,
     {-1, 0},
     {12u, 23u, 34u},
     {press_game, 0},
     {press_desk, 0},
     1u,
     0,
     3,
     0,
     1},
    {{press_button, 0},
     {press_point, 0},
     2u,
     3u,
     {press_audio, 0},
     14u,
     {-1, 0},
     {12u, 23u, 34u},
     {press_game, 0},
     {press_desk, 0},
     0u,
     3,
     0,
     1,
     0},
    {{press_button, 0},
     {press_point, 0},
     2u,
     3u,
     {press_audio, 0},
     15u,
     {-1, 0},
     {12u, 23u, 34u},
     {press_game, 0},
     {press_desk, 0},
     1u,
     3,
     3,
     1,
     1},
    {{press_button, 0},
     {press_point, 0},
     0u,
     3u,
     {press_audio, 0},
     0u,
     {-1, 0},
     {12u, 23u, 34u},
     {press_game, 0},
     {press_desk, 0},
     1u,
     6,
     0,
     2,
     1},
    {{press_button, 0},
     {press_point, 0},
     1u,
     3u,
     {press_audio, 0},
     0u,
     {-1, 0},
     {12u, 23u, 34u},
     {press_game, 0},
     {press_desk, 0},
     1u,
     6,
     0,
     3,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PressChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PressChange press_changes[] = {
    {press_button, 60, 0x01},
    {press_desk, 21, 0x10},
    {press_desk, 23, 0x38},
    {press_button, 60, 0x01},
    {press_desk, 21, 0x10},
    {press_desk, 23, 0x38},
};

enum PressCalled : uint8_t { press_calls_play };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PressCall {
    PressCalled called{};
    uint8_t argument_count{};
    PressRef arguments[1]{};
    PressRef result{};
};

inline constexpr PressCall press_calls[] = {
    {press_calls_play, 1, {{-1, 23}}, {-1, 0}},
    {press_calls_play, 1, {{-1, 23}}, {-1, 0}},
    {press_calls_play, 1, {{-1, 12}}, {-1, 0}},
};

// End of reference cases txxwpkgxng.
// Reference cases, generated: set shxvrzhghq, 5 cases. Do not edit by hand.
enum RadarClassBuffer : int8_t { radar_class_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadarClassRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadarClassCase {
    RadarClassRef query{};
    uint8_t text_data[14]{};
    uint8_t result{};
};

inline constexpr RadarClassCase radar_class_cases[] = {
    {{-1, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u},
    {{radar_class_text, 0},
     {82u, 97u, 100u, 97u, 114u, 73u, 109u, 97u, 103u, 101u, 0u, 0u, 0u, 0u},
     1u},
    {{radar_class_text, 0},
     {114u, 97u, 100u, 97u, 114u, 105u, 109u, 97u, 103u, 101u, 0u, 0u, 0u, 0u},
     0u},
    {{radar_class_text, 0},
     {82u, 97u, 100u, 97u, 114u, 73u, 109u, 97u, 103u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {{radar_class_text, 0},
     {82u, 97u, 100u, 97u, 114u, 73u, 109u, 97u, 103u, 101u, 33u, 0u, 0u, 0u},
     0u},
};

// End of reference cases shxvrzhghq.
// Reference cases, generated: set mzpvzrmhnr, 5 cases. Do not edit by hand.
enum RadarEndBuffer : int8_t { radar_end_radar, radar_end_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadarEndRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadarEndCase {
    RadarEndRef self{};
    uint8_t flags{};
    uint8_t radar_custom{};
    uint32_t radar_width{};
    uint32_t radar_height{};
    RadarEndRef radar_chars{};
    uint32_t radar_length{};
    uint32_t radar_capacity{};
    uint8_t radar_lead{};
    uint8_t text_count{};
    RadarEndRef result{};
    /// Index into radar_end_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_end_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RadarEndCase radar_end_cases[] = {
    {{radar_end_radar, 0},
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     4u,
     31u,
     77u,
     0u,
     {radar_end_radar, 0},
     0,
     2,
     0,
     1},
    {{radar_end_radar, 0},
     1u,
     0u,
     0u,
     0u,
     {radar_end_text, 1},
     4u,
     31u,
     78u,
     0u,
     {radar_end_radar, 0},
     2,
     5,
     1,
     3},
    {{radar_end_radar, 0},
     2u,
     0u,
     0u,
     0u,
     {radar_end_text, 1},
     4u,
     31u,
     79u,
     255u,
     {radar_end_radar, 0},
     7,
     5,
     4,
     2},
    {{radar_end_radar, 0},
     3u,
     0u,
     0u,
     0u,
     {radar_end_text, 1},
     4u,
     31u,
     80u,
     2u,
     {radar_end_radar, 0},
     12,
     6,
     6,
     2},
    {{radar_end_radar, 0},
     4u,
     0u,
     0u,
     0u,
     {radar_end_text, 1},
     4u,
     31u,
     81u,
     1u,
     {radar_end_radar, 0},
     18,
     6,
     8,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadarEndChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RadarEndChange radar_end_changes[] = {
    {radar_end_radar, 130, 0x00}, {radar_end_radar, 134, 0x00}, {radar_end_radar, 126, 0x00},
    {radar_end_radar, 127, 0x00}, {radar_end_radar, 129, 0x00}, {radar_end_radar, 130, 0x00},
    {radar_end_radar, 134, 0x00}, {radar_end_radar, 126, 0x00}, {radar_end_radar, 127, 0x00},
    {radar_end_radar, 129, 0x00}, {radar_end_radar, 130, 0x00}, {radar_end_radar, 134, 0x00},
    {radar_end_radar, 126, 0x00}, {radar_end_radar, 127, 0x00}, {radar_end_radar, 129, 0x00},
    {radar_end_radar, 130, 0x00}, {radar_end_radar, 134, 0x00}, {radar_end_text, 0, 0x01},
    {radar_end_radar, 126, 0x00}, {radar_end_radar, 127, 0x00}, {radar_end_radar, 129, 0x00},
    {radar_end_radar, 130, 0x00}, {radar_end_radar, 134, 0x00}, {radar_end_text, 0, 0x00},
};

enum RadarEndCalled : uint8_t { radar_end_calls_release, radar_end_calls_base };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadarEndCall {
    RadarEndCalled called{};
    uint8_t argument_count{};
    RadarEndRef arguments[1]{};
    RadarEndRef result{};
};

inline constexpr RadarEndCall radar_end_calls[] = {
    {radar_end_calls_base, 1, {{radar_end_radar, 0}}, {-1, 0}},
    {radar_end_calls_release, 1, {{radar_end_text, 0}}, {-1, 0}},
    {radar_end_calls_base, 1, {{radar_end_radar, 0}}, {-1, 0}},
    {radar_end_calls_release, 1, {{radar_end_radar, 0}}, {-1, 0}},
    {radar_end_calls_release, 1, {{radar_end_text, 0}}, {-1, 0}},
    {radar_end_calls_base, 1, {{radar_end_radar, 0}}, {-1, 0}},
    {radar_end_calls_base, 1, {{radar_end_radar, 0}}, {-1, 0}},
    {radar_end_calls_release, 1, {{radar_end_radar, 0}}, {-1, 0}},
    {radar_end_calls_base, 1, {{radar_end_radar, 0}}, {-1, 0}},
};

// End of reference cases mzpvzrmhnr.
// Reference cases, generated: set gjpmqkwnpk, 1 case. Do not edit by hand.
enum RadarInitBuffer : int8_t { radar_init_radar, radar_init_parent, radar_init_fresh };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadarInitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RadarInitCase {
    RadarInitRef self{};
    RadarInitRef source{};
    uint8_t radar_custom{};
    uint32_t radar_width{};
    uint32_t radar_height{};
    RadarInitRef radar_chars{};
    uint32_t radar_length{};
    uint32_t radar_capacity{};
    uint32_t parent_owner{};
    RadarInitRef result{};
    /// Index into radar_init_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_init_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RadarInitCase radar_init_cases[] = {
    {{radar_init_radar, 0},
     {radar_init_parent, 0},
     9u,
     0u,
     0u,
     {radar_init_parent, 1},
     3u,
     31u,
     75u,
     {radar_init_radar, 0},
     0,
     15,
     0,
     10},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadarInitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RadarInitChange radar_init_changes[] = {
    {radar_init_radar, 0, 0xa8},
    {radar_init_radar, 1, 0x11},
    {radar_init_radar, 2, 0x5f},
    {radar_init_radar, 121, 0x00},
    {radar_init_radar, 122, 0x38},
    {radar_init_radar, 127, 0x12},
    {radar_init_radar, 130, 0x05},
    {radar_init_parent, 23, 0x01},
    {radar_init_fresh, 0, 0x00},
    {radar_init_fresh, 1, 0x45},
    {radar_init_fresh, 2, 0x4d},
    {radar_init_fresh, 3, 0x50},
    {radar_init_fresh, 4, 0x54},
    {radar_init_fresh, 5, 0x59},
    {radar_init_fresh, 6, 0x00},
};

enum RadarInitCalled : uint8_t {
    radar_init_calls_base,
    radar_init_calls_allocate,
    radar_init_calls_init,
    radar_init_calls_start,
    radar_init_calls_write,
    radar_init_calls_skip,
    radar_init_calls_load,
    radar_init_calls_attach,
    radar_init_calls_finish,
    radar_init_calls_end
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadarInitCall {
    RadarInitCalled called{};
    uint8_t argument_count{};
    RadarInitRef arguments[2]{};
    RadarInitRef result{};
};

inline constexpr RadarInitCall radar_init_calls[] = {
    {radar_init_calls_base, 1, {{radar_init_radar, 0}}, {-1, 0}},
    {radar_init_calls_allocate, 1, {{-1, 33}}, {radar_init_fresh, 0}},
    {radar_init_calls_init, 1, {{-2, 0}}, {-1, 0}},
    {radar_init_calls_start, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {radar_init_calls_write, 2, {{-2, 0}, {radar_init_parent, 0}}, {-1, 0}},
    {radar_init_calls_skip, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {radar_init_calls_load, 2, {{radar_init_radar, 0}, {-2, 0}}, {-1, 0}},
    {radar_init_calls_attach, 2, {{radar_init_radar, 0}, {-1, 75}}, {-1, 0}},
    {radar_init_calls_finish, 1, {{-2, 0}}, {-1, 0}},
    {radar_init_calls_end, 1, {{-2, 0}}, {-1, 0}},
};

// End of reference cases gjpmqkwnpk.
// Reference cases, generated: set pwprnmxxkw, 11 cases. Do not edit by hand.
enum RenameBuffer : int8_t {
    rename_radar,
    rename_game,
    rename_mission,
    rename_text,
    rename_last,
    rename_fresh
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RenameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RenameCase {
    RenameRef self{};
    uint8_t radar_custom{};
    uint32_t radar_width{};
    uint32_t radar_height{};
    RenameRef radar_chars{};
    uint32_t radar_length{};
    uint32_t radar_capacity{};
    RenameRef game_mission{};
    uint8_t mission_data[4]{};
    uint8_t text_count{};
    uint8_t text_data[33]{};
    uint8_t last_data[4]{};
    RenameRef world{};
    /// Index into rename_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into rename_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RenameCase rename_cases[] = {
    {{rename_radar, 0},
     0u,
     0u,
     0u,
     {rename_text, 1},
     32u,
     63u,
     {rename_mission, 0},
     {77u, 97u, 112u, 0u},
     2u,
     {48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 97u, 98u, 99u,  100u, 101u, 102u, 48u,
      49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 97u, 98u, 99u, 100u, 101u, 102u, 0u},
     {77u, 0u, 0u, 0u},
     {rename_game, 0},
     0,
     37,
     0,
     6},
    {{rename_radar, 0},
     0u,
     0u,
     0u,
     {rename_text, 1},
     3u,
     31u,
     {rename_mission, 0},
     {77u, 97u, 112u, 0u},
     2u,
     {79u, 108u, 100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {77u, 0u, 0u, 0u},
     {rename_game, 0},
     37,
     8,
     6,
     6},
    {{rename_radar, 0},
     0u,
     0u,
     0u,
     {rename_text, 1},
     3u,
     31u,
     {rename_mission, 0},
     {77u, 97u, 112u, 0u},
     1u,
     {79u, 108u, 100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {77u, 97u, 112u, 0u},
     {rename_game, 0},
     45,
     7,
     12,
     6},
    {{rename_radar, 0},
     0u,
     0u,
     0u,
     {rename_text, 1},
     3u,
     31u,
     {rename_mission, 0},
     {77u, 97u, 112u, 0u},
     2u,
     {79u, 108u, 100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {77u, 97u, 112u, 0u},
     {rename_game, 0},
     52,
     7,
     18,
     6},
    {{rename_radar, 0},
     0u,
     0u,
     0u,
     {rename_text, 1},
     3u,
     31u,
     {rename_mission, 0},
     {77u, 97u, 112u, 0u},
     0u,
     {79u, 108u, 100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {77u, 97u, 0u, 0u},
     {rename_game, 0},
     59,
     4,
     24,
     5},
    {{rename_radar, 0},
     0u,
     0u,
     0u,
     {rename_text, 1},
     3u,
     31u,
     {rename_mission, 0},
     {77u, 97u, 112u, 0u},
     255u,
     {79u, 108u, 100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {77u, 97u, 112u, 0u},
     {rename_game, 0},
     63,
     3,
     29,
     5},
    {{rename_radar, 0},
     0u,
     0u,
     0u,
     {rename_text, 1},
     3u,
     32u,
     {rename_mission, 0},
     {77u, 97u, 112u, 0u},
     0u,
     {79u, 108u, 100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {77u, 97u, 112u, 0u},
     {rename_game, 0},
     66,
     7,
     34,
     7},
    {{rename_radar, 0},
     0u,
     0u,
     0u,
     {rename_text, 1},
     3u,
     2u,
     {rename_mission, 0},
     {77u, 97u, 112u, 0u},
     0u,
     {79u, 108u, 100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {77u, 97u, 112u, 0u},
     {rename_game, 0},
     73,
     7,
     41,
     7},
    {{rename_radar, 0},
     0u,
     0u,
     0u,
     {rename_text, 1},
     3u,
     31u,
     {rename_mission, 0},
     {77u, 97u, 112u, 0u},
     0u,
     {79u, 108u, 100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u},
     {rename_game, 0},
     80,
     6,
     48,
     6},
    {{rename_radar, 0},
     0u,
     0u,
     0u,
     {rename_text, 1},
     3u,
     31u,
     {rename_mission, 0},
     {77u, 97u, 112u, 0u},
     3u,
     {79u, 108u, 100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u},
     {rename_game, 0},
     86,
     7,
     54,
     5},
    {{rename_radar, 0},
     0u,
     0u,
     0u,
     {rename_text, 1},
     3u,
     3u,
     {rename_mission, 0},
     {77u, 97u, 112u, 0u},
     0u,
     {79u, 108u, 100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {77u, 97u, 112u, 0u},
     {rename_game, 0},
     93,
     3,
     59,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RenameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RenameChange rename_changes[] = {
    {rename_radar, 127, 0x95}, {rename_radar, 130, 0x01}, {rename_radar, 134, 0x1f},
    {rename_text, 0, 0x01},    {rename_fresh, 0, 0x00},   {rename_fresh, 1, 0x4d},
    {rename_fresh, 2, 0x00},   {rename_fresh, 3, 0x32},   {rename_fresh, 4, 0x33},
    {rename_fresh, 5, 0x34},   {rename_fresh, 6, 0x35},   {rename_fresh, 7, 0x36},
    {rename_fresh, 8, 0x37},   {rename_fresh, 9, 0x38},   {rename_fresh, 10, 0x39},
    {rename_fresh, 11, 0x61},  {rename_fresh, 12, 0x62},  {rename_fresh, 13, 0x63},
    {rename_fresh, 14, 0x64},  {rename_fresh, 15, 0x65},  {rename_fresh, 16, 0x66},
    {rename_fresh, 17, 0x30},  {rename_fresh, 18, 0x31},  {rename_fresh, 19, 0x32},
    {rename_fresh, 20, 0x33},  {rename_fresh, 21, 0x34},  {rename_fresh, 22, 0x35},
    {rename_fresh, 23, 0x36},  {rename_fresh, 24, 0x37},  {rename_fresh, 25, 0x38},
    {rename_fresh, 26, 0x39},  {rename_fresh, 27, 0x61},  {rename_fresh, 28, 0x62},
    {rename_fresh, 29, 0x63},  {rename_fresh, 30, 0x64},  {rename_fresh, 31, 0x65},
    {rename_fresh, 32, 0x00},  {rename_radar, 127, 0x95}, {rename_radar, 130, 0x01},
    {rename_text, 0, 0x01},    {rename_fresh, 0, 0x00},   {rename_fresh, 1, 0x4d},
    {rename_fresh, 2, 0x00},   {rename_fresh, 3, 0x64},   {rename_fresh, 4, 0x00},
    {rename_radar, 127, 0x95}, {rename_text, 0, 0x00},    {rename_fresh, 0, 0x00},
    {rename_fresh, 1, 0x4d},   {rename_fresh, 2, 0x61},   {rename_fresh, 3, 0x70},
    {rename_fresh, 4, 0x00},   {rename_radar, 127, 0x95}, {rename_text, 0, 0x01},
    {rename_fresh, 0, 0x00},   {rename_fresh, 1, 0x4d},   {rename_fresh, 2, 0x61},
    {rename_fresh, 3, 0x70},   {rename_fresh, 4, 0x00},   {rename_radar, 130, 0x02},
    {rename_text, 1, 0x4d},    {rename_text, 2, 0x61},    {rename_text, 3, 0x00},
    {rename_text, 1, 0x4d},    {rename_text, 2, 0x61},    {rename_text, 3, 0x70},
    {rename_radar, 127, 0x95}, {rename_radar, 134, 0x1f}, {rename_fresh, 0, 0x00},
    {rename_fresh, 1, 0x4d},   {rename_fresh, 2, 0x61},   {rename_fresh, 3, 0x70},
    {rename_fresh, 4, 0x00},   {rename_radar, 127, 0x95}, {rename_radar, 134, 0x1f},
    {rename_fresh, 0, 0x00},   {rename_fresh, 1, 0x4d},   {rename_fresh, 2, 0x61},
    {rename_fresh, 3, 0x70},   {rename_fresh, 4, 0x00},   {rename_radar, 126, 0x00},
    {rename_radar, 127, 0x00}, {rename_radar, 128, 0x00}, {rename_radar, 129, 0x00},
    {rename_radar, 130, 0x00}, {rename_radar, 134, 0x00}, {rename_radar, 126, 0x00},
    {rename_radar, 127, 0x00}, {rename_radar, 128, 0x00}, {rename_radar, 129, 0x00},
    {rename_radar, 130, 0x00}, {rename_radar, 134, 0x00}, {rename_text, 0, 0x02},
    {rename_text, 1, 0x4d},    {rename_text, 2, 0x61},    {rename_text, 3, 0x70},
};

enum RenameCalled : uint8_t {
    rename_calls_name,
    rename_calls_path,
    rename_calls_load,
    rename_calls_install,
    rename_calls_grow,
    rename_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RenameCall {
    RenameCalled called{};
    uint8_t argument_count{};
    RenameRef arguments[4]{};
    RenameRef result{};
};

inline constexpr RenameCall rename_calls[] = {
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_mission, 2588}},
    {rename_calls_path, 2, {{rename_mission, 0}, {-1, 1}}, {-1, 123}},
    {rename_calls_load, 4, {{-1, 123}, {-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {rename_calls_install, 3, {{rename_radar, 0}, {-1, 1}, {-1, 4294967295}}, {-1, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_last, 0}},
    {rename_calls_grow, 1, {{-1, 33}}, {rename_fresh, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_mission, 2588}},
    {rename_calls_path, 2, {{rename_mission, 0}, {-1, 1}}, {-1, 123}},
    {rename_calls_load, 4, {{-1, 123}, {-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {rename_calls_install, 3, {{rename_radar, 0}, {-1, 1}, {-1, 4294967295}}, {-1, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_last, 0}},
    {rename_calls_grow, 1, {{-1, 33}}, {rename_fresh, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_mission, 2588}},
    {rename_calls_path, 2, {{rename_mission, 0}, {-1, 1}}, {-1, 123}},
    {rename_calls_load, 4, {{-1, 123}, {-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {rename_calls_install, 3, {{rename_radar, 0}, {-1, 1}, {-1, 4294967295}}, {-1, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_last, 0}},
    {rename_calls_grow, 1, {{-1, 33}}, {rename_fresh, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_mission, 2588}},
    {rename_calls_path, 2, {{rename_mission, 0}, {-1, 1}}, {-1, 123}},
    {rename_calls_load, 4, {{-1, 123}, {-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {rename_calls_install, 3, {{rename_radar, 0}, {-1, 1}, {-1, 4294967295}}, {-1, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_last, 0}},
    {rename_calls_grow, 1, {{-1, 33}}, {rename_fresh, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_mission, 2588}},
    {rename_calls_path, 2, {{rename_mission, 0}, {-1, 1}}, {-1, 123}},
    {rename_calls_load, 4, {{-1, 123}, {-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {rename_calls_install, 3, {{rename_radar, 0}, {-1, 1}, {-1, 4294967295}}, {-1, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_last, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_mission, 2588}},
    {rename_calls_path, 2, {{rename_mission, 0}, {-1, 1}}, {-1, 123}},
    {rename_calls_load, 4, {{-1, 123}, {-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {rename_calls_install, 3, {{rename_radar, 0}, {-1, 1}, {-1, 4294967295}}, {-1, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_last, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_mission, 2588}},
    {rename_calls_path, 2, {{rename_mission, 0}, {-1, 1}}, {-1, 123}},
    {rename_calls_load, 4, {{-1, 123}, {-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {rename_calls_install, 3, {{rename_radar, 0}, {-1, 1}, {-1, 4294967295}}, {-1, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_last, 0}},
    {rename_calls_release, 1, {{rename_text, 0}}, {-1, 0}},
    {rename_calls_grow, 1, {{-1, 33}}, {rename_fresh, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_mission, 2588}},
    {rename_calls_path, 2, {{rename_mission, 0}, {-1, 1}}, {-1, 123}},
    {rename_calls_load, 4, {{-1, 123}, {-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {rename_calls_install, 3, {{rename_radar, 0}, {-1, 1}, {-1, 4294967295}}, {-1, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_last, 0}},
    {rename_calls_release, 1, {{rename_text, 0}}, {-1, 0}},
    {rename_calls_grow, 1, {{-1, 33}}, {rename_fresh, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_mission, 2588}},
    {rename_calls_path, 2, {{rename_mission, 0}, {-1, 1}}, {-1, 123}},
    {rename_calls_load, 4, {{-1, 123}, {-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {rename_calls_install, 3, {{rename_radar, 0}, {-1, 1}, {-1, 4294967295}}, {-1, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_last, 0}},
    {rename_calls_release, 1, {{rename_text, 0}}, {-1, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_mission, 2588}},
    {rename_calls_path, 2, {{rename_mission, 0}, {-1, 1}}, {-1, 123}},
    {rename_calls_load, 4, {{-1, 123}, {-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {rename_calls_install, 3, {{rename_radar, 0}, {-1, 1}, {-1, 4294967295}}, {-1, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_last, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_mission, 2588}},
    {rename_calls_path, 2, {{rename_mission, 0}, {-1, 1}}, {-1, 123}},
    {rename_calls_load, 4, {{-1, 123}, {-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {rename_calls_install, 3, {{rename_radar, 0}, {-1, 1}, {-1, 4294967295}}, {-1, 0}},
    {rename_calls_name, 1, {{rename_mission, 0}}, {rename_last, 0}},
};

// End of reference cases pwprnmxxkw.
// Reference cases, generated: set sjwkptzntp, 2 cases. Do not edit by hand.
enum SavedBuffer : int8_t { saved_radar, saved_file, saved_bank, saved_pixels };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SavedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SavedCase {
    SavedRef self{};
    SavedRef path{};
    uint8_t radar_custom{};
    uint32_t radar_width{};
    uint32_t radar_height{};
    SavedRef radar_chars{};
    uint32_t radar_length{};
    uint32_t radar_capacity{};
    /// Index into saved_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into saved_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SavedCase saved_cases[] = {
    {{saved_radar, 0}, {-1, 0}, 1u, 0u, 0u, {-1, 0}, 0u, 0u, 0, 1, 0, 0},
    {{saved_radar, 0}, {saved_file, 0}, 0u, 0u, 0u, {-1, 0}, 0u, 0u, 1, 2, 0, 18},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SavedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SavedChange saved_changes[] = {
    {saved_radar, 121, 0x00},
    {saved_radar, 121, 0x01},
    {saved_pixels, 0, 0x03},
};

enum SavedCalled : uint8_t {
    saved_calls_lock,
    saved_calls_enter,
    saved_calls_leave,
    saved_calls_install,
    saved_calls_drop,
    saved_calls_open,
    saved_calls_choose,
    saved_calls_seek,
    saved_calls_read,
    saved_calls_allocate,
    saved_calls_claim,
    saved_calls_state,
    saved_calls_close,
    saved_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SavedCall {
    SavedCalled called{};
    uint8_t argument_count{};
    SavedRef arguments[5]{};
    SavedRef result{};
};

inline constexpr SavedCall saved_calls[] = {
    {saved_calls_open, 1, {{saved_file, 0}}, {saved_bank, 0}},
    {saved_calls_choose, 2, {{saved_bank, 0}, {-3, 0}}, {-1, 1}},
    {saved_calls_seek, 2, {{saved_bank, 0}, {-1, 0}}, {-1, 0}},
    {saved_calls_read, 3, {{saved_bank, 0}, {-2, 0}, {-1, 4}}, {-1, 4}},
    {saved_calls_read, 3, {{saved_bank, 0}, {-2, 0}, {-1, 4}}, {-1, 4}},
    {saved_calls_allocate, 1, {{-1, 18}}, {saved_pixels, 0}},
    {saved_calls_read, 3, {{saved_bank, 0}, {saved_pixels, 0}, {-1, 18}}, {-1, 4}},
    {saved_calls_lock, 0, {}, {-1, 93}},
    {saved_calls_enter, 1, {{-1, 93}}, {-1, 63}},
    {saved_calls_claim, 5, {{-1, 63}, {-1, 3}, {-1, 3}, {saved_pixels, 0}, {-1, 18}}, {-1, 27}},
    {saved_calls_install, 3, {{saved_radar, 0}, {-1, 1}, {-1, 27}}, {-1, 0}},
    {saved_calls_state, 2, {{saved_radar, 0}, {-1, 1}}, {-1, 0}},
    {saved_calls_close, 1, {{saved_bank, 0}}, {-1, 0}},
    {saved_calls_release, 1, {{saved_bank, 0}}, {-1, 0}},
    {saved_calls_release, 1, {{saved_pixels, 0}}, {-1, 0}},
    {saved_calls_drop, 1, {{-1, 27}}, {-1, 0}},
    {saved_calls_lock, 0, {}, {-1, 93}},
    {saved_calls_leave, 1, {{-1, 93}}, {-1, 0}},
};

// End of reference cases sjwkptzntp.
// Reference cases, generated: set mwwqvqyhsw, 3 cases. Do not edit by hand.
enum ShadeBuffer : int8_t { shade_tokens, shade_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShadeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShadeCase {
    ShadeRef command{};
    uint32_t game_cache{};
    ShadeRef world{};
    uint32_t first{};
    uint32_t second{};
    bool first_written{};
    uint32_t first_after{};
    bool second_written{};
    uint32_t second_after{};
    /// Index into shade_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ShadeCase shade_cases[] = {
    {{shade_tokens, 0}, 73u, {shade_game, 0}, 0u, 0u, true, 12u, true, 14u, 0, 3},
    {{shade_tokens, 0}, 73u, {shade_game, 0}, 0u, 0u, true, 18u, true, 13u, 3, 3},
    {{shade_tokens, 0}, 73u, {shade_game, 0}, 0u, 0u, true, 41u, true, 4294967286u, 6, 3},
};

enum ShadeCalled : uint8_t { shade_calls_token, shade_calls_rebuild };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShadeCall {
    ShadeCalled called{};
    uint8_t argument_count{};
    ShadeRef arguments[3]{};
    ShadeRef result{};
};

inline constexpr ShadeCall shade_calls[] = {
    {shade_calls_token, 3, {{shade_tokens, 0}, {-1, 2}, {-1, 0}}, {-1, 14}},
    {shade_calls_token, 3, {{shade_tokens, 0}, {-1, 1}, {-1, 0}}, {-1, 12}},
    {shade_calls_rebuild, 1, {{-1, 73}}, {-1, 0}},
    {shade_calls_token, 3, {{shade_tokens, 0}, {-1, 2}, {-1, 0}}, {-1, 29}},
    {shade_calls_token, 3, {{shade_tokens, 0}, {-1, 1}, {-1, 0}}, {-1, 18}},
    {shade_calls_rebuild, 1, {{-1, 73}}, {-1, 0}},
    {shade_calls_token, 3, {{shade_tokens, 0}, {-1, 2}, {-1, 0}}, {-1, 1}},
    {shade_calls_token, 3, {{shade_tokens, 0}, {-1, 1}, {-1, 0}}, {-1, 41}},
    {shade_calls_rebuild, 1, {{-1, 73}}, {-1, 0}},
};

// End of reference cases mwwqvqyhsw.
// Reference cases, generated: set yhwgynhrhq, 6 cases. Do not edit by hand.
enum SubtractBuffer : int8_t { subtract_button, subtract_point, subtract_game, subtract_desk };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SubtractRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SubtractCase {
    SubtractRef self{};
    SubtractRef msg{};
    uint32_t button_state{};
    uint32_t button_count{};
    uint32_t point_x{};
    uint32_t point_y{};
    uint8_t game_mode{};
    SubtractRef desk_capture{};
    SubtractRef world{};
    SubtractRef desktop{};
    uint8_t result{};
    /// Index into subtract_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into subtract_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SubtractCase subtract_cases[] = {
    {{subtract_button, 0},
     {-1, 0},
     1u,
     3u,
     12u,
     23u,
     0u,
     {subtract_button, 0},
     {subtract_game, 0},
     {subtract_desk, 0},
     0u,
     0,
     0,
     0,
     0},
    {{subtract_button, 0},
     {subtract_point, 0},
     1u,
     3u,
     12u,
     23u,
     14u,
     {subtract_button, 0},
     {subtract_game, 0},
     {subtract_desk, 0},
     0u,
     0,
     0,
     0,
     0},
    {{subtract_button, 0},
     {subtract_point, 0},
     1u,
     3u,
     12u,
     23u,
     0u,
     {-1, 0},
     {subtract_game, 0},
     {subtract_desk, 0},
     0u,
     0,
     0,
     0,
     0},
    {{subtract_button, 0},
     {subtract_point, 0},
     0u,
     3u,
     12u,
     23u,
     0u,
     {subtract_button, 0},
     {subtract_game, 0},
     {subtract_desk, 0},
     1u,
     0,
     2,
     0,
     0},
    {{subtract_button, 0},
     {subtract_point, 0},
     1u,
     3u,
     12u,
     23u,
     0u,
     {subtract_button, 0},
     {subtract_game, 0},
     {subtract_desk, 0},
     1u,
     2,
     3,
     0,
     1},
    {{subtract_button, 0},
     {subtract_point, 0},
     1u,
     3u,
     12u,
     23u,
     0u,
     {subtract_button, 0},
     {subtract_game, 0},
     {subtract_desk, 0},
     1u,
     5,
     3,
     1,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SubtractChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SubtractChange subtract_changes[] = {
    {subtract_desk, 21, 0x00},
    {subtract_desk, 23, 0x00},
    {subtract_button, 60, 0x02},
    {subtract_desk, 21, 0x00},
    {subtract_desk, 23, 0x00},
    {subtract_button, 60, 0x02},
    {subtract_desk, 21, 0x00},
    {subtract_desk, 23, 0x00},
};

enum SubtractCalled : uint8_t { subtract_calls_hit, subtract_calls_act };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SubtractCall {
    SubtractCalled called{};
    uint8_t argument_count{};
    SubtractRef arguments[3]{};
    SubtractRef result{};
};

inline constexpr SubtractCall subtract_calls[] = {
    {subtract_calls_hit, 3, {{subtract_button, 0}, {-1, 12}, {-1, 23}}, {-1, 256}},
    {subtract_calls_hit, 3, {{subtract_button, 0}, {-1, 12}, {-1, 23}}, {-1, 1}},
    {subtract_calls_act, 2, {{subtract_button, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases yhwgynhrhq.
// Reference cases, generated: set xvqwjrwrmk, 4 cases. Do not edit by hand.
enum VictoryBuffer : int8_t { victory_holder, victory_desktop, victory_panel };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VictoryRef {
    int8_t buffer{};
    int64_t offset{};
};

struct VictoryCase {
    uint32_t cursor{};
    bool cursor_written{};
    uint32_t cursor_after{};
    /// Index into victory_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr VictoryCase victory_cases[] = {
    {0u, false, 0, 0, 5},
    {0u, true, 939528192u, 5, 10},
    {79u, false, 0, 15, 8},
    {0u, false, 0, 23, 9},
};

enum VictoryCalled : uint8_t {
    victory_calls_lock,
    victory_calls_enter,
    victory_calls_leave,
    victory_calls_find,
    victory_calls_allocate,
    victory_calls_select,
    victory_calls_load,
    victory_calls_attach,
    victory_calls_place
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct VictoryCall {
    VictoryCalled called{};
    uint8_t argument_count{};
    VictoryRef arguments[2]{};
    VictoryRef result{};
};

inline constexpr VictoryCall victory_calls[] = {
    {victory_calls_lock, 0, {}, {-1, 93}},
    {victory_calls_enter, 1, {{-1, 93}}, {-1, 63}},
    {victory_calls_find, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {victory_calls_lock, 0, {}, {-1, 93}},
    {victory_calls_leave, 1, {{-1, 93}}, {-1, 0}},
    {victory_calls_lock, 0, {}, {-1, 93}},
    {victory_calls_enter, 1, {{-1, 93}}, {-1, 63}},
    {victory_calls_find, 2, {{-3, 0}, {-1, 0}}, {victory_desktop, 0}},
    {victory_calls_allocate, 1, {{-1, 4}}, {victory_holder, 0}},
    {victory_calls_select, 2, {{victory_holder, 0}, {-1, 20}}, {-1, 0}},
    {victory_calls_load, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {victory_calls_attach, 2, {{victory_panel, 0}, {victory_desktop, 0}}, {-1, 0}},
    {victory_calls_place, 2, {{victory_panel, 0}, {-1, 0}}, {-1, 0}},
    {victory_calls_lock, 0, {}, {-1, 93}},
    {victory_calls_leave, 1, {{-1, 93}}, {-1, 0}},
    {victory_calls_lock, 0, {}, {-1, 93}},
    {victory_calls_enter, 1, {{-1, 93}}, {-1, 63}},
    {victory_calls_find, 2, {{-3, 0}, {-1, 0}}, {victory_desktop, 0}},
    {victory_calls_load, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {victory_calls_attach, 2, {{victory_panel, 0}, {victory_desktop, 0}}, {-1, 0}},
    {victory_calls_place, 2, {{victory_panel, 0}, {-1, 0}}, {-1, 0}},
    {victory_calls_lock, 0, {}, {-1, 93}},
    {victory_calls_leave, 1, {{-1, 93}}, {-1, 0}},
    {victory_calls_lock, 0, {}, {-1, 93}},
    {victory_calls_enter, 1, {{-1, 93}}, {-1, 63}},
    {victory_calls_find, 2, {{-3, 0}, {-1, 0}}, {victory_desktop, 0}},
    {victory_calls_allocate, 1, {{-1, 4}}, {-1, 0}},
    {victory_calls_load, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {victory_calls_attach, 2, {{victory_panel, 0}, {victory_desktop, 0}}, {-1, 0}},
    {victory_calls_place, 2, {{victory_panel, 0}, {-1, 0}}, {-1, 0}},
    {victory_calls_lock, 0, {}, {-1, 93}},
    {victory_calls_leave, 1, {{-1, 93}}, {-1, 0}},
};
// End of reference cases xvqwjrwrmk.

/// Applies each recorded byte to the initial contents of the corresponding buffer.
template <class Record, class Row, class Change>
Record changed(Record initial, int buffer, const Row& row, const Change& changes) {
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        if (change.buffer != buffer)
            continue;
        OA_CHECK(change.offset < sizeof initial);
        if (change.offset < sizeof initial)
            reinterpret_cast<uint8_t*>(&initial)[change.offset] = change.value;
    }
    return initial;
}

template <class T>
void same(const T& actual, const T& expected) {
    OA_CHECK(std::memcmp(&actual, &expected, sizeof actual) == 0);
}

void check_names() {
    for (const auto& c : answer_cases) {
        gui::WindowMessage msg{};
        msg.key = static_cast<int32_t>(c.message_key);
        OA_CHECK(
            static_cast<uint8_t>(ui_hud_clear_low_byte(c.msg.buffer < 0 ? nullptr : &msg)) ==
            c.result
        );
    }
    for (const auto& c : radar_class_cases)
        OA_CHECK(
            static_cast<uint8_t>(RadarImage::class_name_is(
                c.query.buffer < 0 ? nullptr : reinterpret_cast<const char*>(c.text_data)
            )) == c.result
        );
    for (const auto& c : build_class_cases)
        OA_CHECK(
            static_cast<uint8_t>(BuildButton::class_name_is(
                c.query.buffer < 0 ? nullptr : reinterpret_cast<const char*>(c.text_data)
            )) == c.result
        );
}

void check_lines() {
    for (const auto& c : draw_cases) {
        KingdomsGame game{};
        game.view_x = static_cast<int32_t>(c.game_x);
        game.view_y = static_cast<int32_t>(c.game_z);
        game.map_tiles_x = c.game_width;
        game.map_tiles_y = c.game_height;
        std::array<sim::map::MapPlot, 9> plots{};
        plots[0].height = 14;
        plots[4].height = 18;
        OA_CHECK(c.call_count == 3);
        OA_CHECK(draw_calls[c.first_call].called == draw_calls_height);
        OA_CHECK(draw_calls[c.first_call + 1].called == draw_calls_height);
        std::vector<std::array<uint32_t, 5>> drawn;
        OverlayHooks h{};
        h.context = &drawn;
        h.line = [](void* p, ScreenPoint a, ScreenPoint b, uint32_t colour) {
            static_cast<decltype(drawn)*>(p)->push_back(
                {uint32_t(a.x), uint32_t(a.y), uint32_t(b.x), uint32_t(b.y), colour}
            );
        };
        ui_hud_draw_world_line(
            {int32_t(c.point_x), 0, int32_t(c.point_z)}, c.dx, c.dz, c.colour, game, plots, h
        );
        const auto& draw = draw_calls[c.first_call + 2];
        OA_CHECK(draw.called == draw_calls_draw && drawn.size() == 1);
        for (const auto& args : drawn)
            for (size_t i = 0; i < args.size(); ++i)
                OA_CHECK(args[i] == draw.arguments[i].offset);
    }
}

void check_shades() {
    for (const auto& c : shade_cases) {
        struct Console {
            uint32_t next{};
            int32_t first{};
            int32_t second{};
        } console{c.first_call};

        BattleHooks h{};
        h.context = &console;
        h.token = [](void* p, int32_t index, int32_t fallback) {
            const auto& call = shade_calls[static_cast<Console*>(p)->next++];
            OA_CHECK(call.called == shade_calls_token);
            OA_CHECK(index == call.arguments[1].offset && fallback == call.arguments[2].offset);
            return int32_t(call.result.offset);
        };
        h.shades = [](void* p, int32_t first, int32_t second) {
            auto& q = *static_cast<Console*>(p);
            q.first = first;
            q.second = std::min(31 - first, second);
        };
        sim::core::cache::ObjectCache cache{};
        cache.held = c.game_cache;
        ui_hud_store_shade_pair(cache, h);
        OA_CHECK(
            uint32_t(console.first) == c.first_after && uint32_t(console.second) == c.second_after
        );
        OA_CHECK(shade_calls[console.next].called == shade_calls_rebuild);
        OA_CHECK(cache.held == 0);
    }
}

void check_hover() {
    for (const auto& c : hover_cases) {
        KingdomsGame game{};
        game.unit_array_begin = 3000;
        game.unit_array_end = 3312;
        game.hover_unit = hover_calls[c.first_call].result.buffer == hover_unit ? 1 : 0;
        std::array<KingdomsUnit, 2> units{};
        units[1].flags = 0x1000000;
        units[1].def = 92;
        Desktop desktop{game, units};
        KingdomsUnitDef def{};
        std::memcpy(def.unitname, c.definition_text, 32);
        BattleHooks h{};
        h.context = &def;
        h.definition = [](void* p, oa_ref32 ref) -> const KingdomsUnitDef& {
            OA_CHECK(ref == 92);
            return *static_cast<KingdomsUnitDef*>(p);
        };
        std::array<char, 32> buffer{};
        buffer.fill('!');
        auto expected = buffer;
        if (c.call_count == 2) {
            const auto& copy = hover_calls[c.first_call + 1];
            OA_CHECK(
                copy.called == hover_calls_copy && copy.arguments[1].buffer == hover_definition
            );
            const size_t limit = static_cast<size_t>(copy.arguments[2].offset) - 1;
            const auto* end = std::find(c.definition_text, c.definition_text + limit, 0);
            *std::copy(c.definition_text, end, expected.begin()) = '\0';
        }
        ui_hud_copy_hover_unit_name(buffer, desktop, h);
        OA_CHECK(buffer == expected);
    }
}

/// A screen store with distinct live blocks and observable releases.
struct Screen {
    struct Block {
        uint32_t id{};
        uint8_t* data{};
        size_t size{};
    };

    std::vector<Block> blocks;
    std::vector<uint32_t> freed;
    std::vector<std::string> events;
    BattleDisplay display{};
    KingdomsUi ui{};
    KingdomsUiBlock desk{};
    KingdomsWindow parent{};
    KingdomsWindow panel{};
    KingdomsDrawPrefix draw{};
    std::array<oa_ref32, 4> children{};
    std::array<uint8_t, 128> storage{};
    std::array<int32_t, 2> frames{-1, -1};
    uint32_t allocation{8000};
    uint32_t requested{};
    int depth{};
    int image{};
    int32_t caption_style{};
    const ButtonCase* option{};
    std::vector<char> caption;
    std::string path;
    std::array<oa_ref32, 22> cursors{};
    oa_ref32 destroyed{};
    BattleBanner* banner{};
    ingame_menus::BattleDesktop* desktop{};
    bool detach{};
    bool found{true};

    template <class T>
    void bind(uint32_t id, T& object) {
        blocks.push_back({id, reinterpret_cast<uint8_t*>(&object), sizeof object});
    }

    static Screen& get(void* p) { return *static_cast<Screen*>(p); }

    explicit Screen(uint32_t owner = 500, uint32_t overlay = 750) {
        bind(1200, desk);
        bind(owner, parent);
        bind(overlay, panel);
        bind(1000, children);
        bind(1100, frames);
        parent.children_begin = 1000;
        parent.children_end = 1000;
        parent.children_cap = 1016;
        auto& r = display.records;
        r.desktop = 1200;
        auto& store = r.store;
        store.context = this;
        store.bytes = [](void* p, oa_ref32 ref) -> uint8_t* {
            for (const auto& block : get(p).blocks)
                if (ref >= block.id && ref - block.id < block.size)
                    return block.data + (ref - block.id);
            OA_CHECK(false);
            return nullptr;
        };
        store.reference_of = [](void* p, const void* obj) -> oa_ref32 {
            for (const auto& block : get(p).blocks)
                if (block.data == obj)
                    return block.id;
            OA_CHECK(false);
            return 0;
        };
        store.allocate = [](void* p, uint32_t size) {
            auto& q = get(p);
            q.requested = size;
            OA_CHECK(size <= q.storage.size());
            if (q.allocation)
                q.bind(q.allocation, q.storage);
            q.events.push_back("allocate");
            return q.allocation;
        };
        store.release = [](void* p, oa_ref32 ref) {
            get(p).freed.push_back(ref);
            get(p).events.push_back("release");
        };
        auto& h = r.hooks;
        h.context = this;
        h.control_table = [](void*, oa_ref32, gui::ControlTable kind) {
            return gui::CallTable{kind == gui::ControlTable::label ? 13u : 14u};
        };
        h.construct_window = [](void* p, oa_ref32) { get(p).events.push_back("window"); };
        h.desktop_remove = [](void* p, oa_ref32) { get(p).events.push_back("attach"); };
        h.create_text = [](void* p, const char* text, int32_t style) {
            auto& q = get(p);
            q.caption_style = style;
            q.events.push_back("caption");
            q.caption.assign(text, text + std::strlen(text) + 1);
            return 90;
        };
        h.add_image = [](void* p, int32_t id) {
            auto& q = get(p);
            OA_CHECK(id == q.frames[1]);
            q.events.push_back("install");
        };
        h.release_image = [](void* p, int32_t id) {
            auto& q = get(p);
            OA_CHECK(q.depth == 1 && id == q.image);
            q.events.push_back("drop");
        };
        h.release_font = [](void* p, int32_t id) {
            auto& q = get(p);
            OA_CHECK(q.depth == 1);
            q.events.push_back("font " + std::to_string(id));
        };
        h.destroy_window = [](void* p, oa_ref32 ref) {
            auto& q = get(p);
            OA_CHECK(q.display.saved_cursor == 0);
            OA_CHECK(ref == 0 || ref == q.display.records.store.reference_of(p, &q.panel));
            q.destroyed = ref;
            q.events.push_back("destroy");
            if (q.detach)
                q.banner->window = 0;
            if (q.desktop) {
                BattleBanner cleared{};
                std::memcpy(q.desktop->banner, &cleared, sizeof cleared);
            }
        };
        auto& hooks = display.hooks;
        hooks.context = this;
        hooks.release_window = [](void* p, KingdomsWindow&) { get(p).events.push_back("base"); };
        hooks.delete_window = [](void* p, KingdomsWindow& window, uint32_t flags) {
            OA_CHECK(&window == &get(p).panel && flags == 1);
            get(p).events.push_back("delete");
        };
        hooks.release_picture = [](void* p, KingdomsGafFile& picture) {
            auto& q = get(p);
            q.events.push_back("art");
            for (const uint32_t id : {picture.parsed, picture.name, picture.palette})
                if (id)
                    q.freed.push_back(id);
            picture = {};
        };
        hooks.release_cursor = [](void* p, oa_ref32 ref) {
            OA_CHECK(get(p).depth == 1);
            get(p).events.push_back("cursor " + std::to_string(ref));
        };
        auto& screens = display.screens;
        screens.context = this;
        screens.apply_cursor = [](void* p, oa_ref32 held) {
            OA_CHECK(get(p).display.saved_cursor == held);
            get(p).events.push_back("restore");
        };
        auto& lock = screens.cursor.interface;
        lock.context = this;
        lock.acquire = [](void* p) -> KingdomsUi& {
            auto& q = get(p);
            if (++q.depth == 1)
                q.events.push_back("enter");
            return q.ui;
        };
        lock.release = [](void* p) {
            auto& q = get(p);
            if (--q.depth == 0)
                q.events.push_back("leave");
        };
        auto& images = display.images;
        images.context = this;
        images.claim = [](void* p, oa_ref32, int32_t surface, uint32_t flags) {
            OA_CHECK(surface == 50 && flags == 0x812);
            OA_CHECK(get(p).depth == 1);
            get(p).events.push_back("claim");
            return get(p).image;
        };
    }
};

void check_quantities() {
    // The caption argument is a temporary string. Each entry is its text at the call.
    constexpr std::string_view labels[] = {
        "+3", "+9999999", "+++", "", "+++", "", "", "", "", "", "", "", "", "", "", "+-1"
    };
    static_assert(std::size(labels) == std::size(build_quantity_cases));
    for (size_t i = 0; i < std::size(build_quantity_cases); ++i) {
        const auto& c = build_quantity_cases[i];
        Screen q;
        KingdomsGame game{};
        std::array<KingdomsUnit, 2> units{};
        Desktop desktop{game, units};
        game.unit_array_begin = 1000 + static_cast<uint32_t>(c.game_begin.offset);
        game.unit_array_end = 1000 + static_cast<uint32_t>(c.game_end.offset);
        units[1].motion = c.units_motion;
        units[1].flags = c.units_flags;
        units[1].node_list = c.units_head.buffer == build_quantity_order ? 1 : 0;
        orders::KingdomsOrder order{};
        order.marks = c.order_marks;
        order.count = static_cast<int32_t>(c.order_kind);
        order.extra = c.order_amount;
        gui::UnitLinkReader links{};
        links.context = &order;
        links.read = [](void* p, oa_ref32 ref, uint32_t& marks, uint32_t& id, int32_t& amount) {
            OA_CHECK(ref == 1);
            const auto& piece = *static_cast<const orders::KingdomsOrder*>(p);
            marks = piece.marks;
            id = static_cast<uint32_t>(piece.count);
            amount = piece.extra;
            return piece.next;
        };
        BuildButton button{};
        KingdomsUnitDef def{};
        def.id = c.product_id;
        q.bind(2000, def);
        button.definition = c.button_definition.buffer == build_quantity_product ? 2000 : 0;
        button.window.enabled = c.button_enabled;
        std::array<int32_t, 3> faces{-1, 71, 72};
        q.bind(3000, faces);
        button.window.text_begin = 3000;
        button.window.text_end = button.window.text_cap = 3012;
        button.window.state_count = 3;
        auto& hooks = q.display.records.hooks;
        hooks.release_text = [](void* p, int32_t id) { Screen::get(p).freed.push_back(id); };
        const HudSelection selection{c.selected, c.slot};
        button.update_quantity(selection, desktop, links, q.display.records);
        OA_CHECK(selection.count == c.selected && selection.last_slot == c.slot);
        if (!c.call_count) {
            OA_CHECK(q.freed.empty() && q.caption.empty());
            OA_CHECK(faces[1] == 71 && faces[2] == 72);
            continue;
        }
        OA_CHECK(c.call_count == 1);
        const auto& call = build_quantity_calls[c.first_call];
        OA_CHECK(call.called == build_quantity_calls_caption && call.argument_count == 3);
        OA_CHECK(call.arguments[0].buffer == c.self.buffer);
        OA_CHECK((q.freed == std::vector<uint32_t>{72, 71}));
        OA_CHECK(faces[0] == -1);
        if (call.arguments[1].buffer == -1) {
            OA_CHECK(q.caption.empty() && faces[1] == -1 && faces[2] == -1);
        } else {
            OA_CHECK(q.caption_style == call.arguments[2].offset);
            OA_CHECK(faces[1] == 90 && faces[2] == 90);
            OA_CHECK(
                q.caption.size() == labels[i].size() + 1 &&
                std::memcmp(q.caption.data(), labels[i].data(), q.caption.size()) == 0
            );
        }
    }
}

void check_button() {
    constexpr std::string_view captions[] = {
        "Gate\nCost 7", "Gate\nCost -6", "Gate\nCost 512", "Gate\nCost 0"
    };
    static_assert(std::size(captions) == std::size(button_cases));
    for (size_t i = 0; i < std::size(button_cases); ++i) {
        const auto& c = button_cases[i];
        Screen q;
        q.option = &c;
        BuildButton button{};
        KingdomsUnitDef def{};
        def.build_cost = std::bit_cast<float>(c.definition_cost);
        std::memcpy(def.name, c.definition_text, sizeof c.definition_text);
        const auto expected = changed(button, button_button, c, button_changes);
        q.bind(expected.definition, def);
        q.display.button_calls = 321;
        q.display.text.context = &q;
        q.display.text.construct_button = [](void* p, KingdomsNoFocusButton* b) {
            Screen::get(p).events.push_back("base");
            b->help_text = -1;
        };
        q.display.hooks.label = [](void* p, const char* key) {
            OA_CHECK(std::string_view(key) == "UNIT_COST_HELPTEXT");
            Screen::get(p).events.push_back("label");
            return reinterpret_cast<const char*>(Screen::get(p).option->label_text);
        };
        OA_CHECK(&button.construct(def, q.display) == &button);
        OA_CHECK(c.call_count == 3);
        OA_CHECK(button_calls[c.first_call].called == button_calls_base);
        OA_CHECK(button_calls[c.first_call + 1].called == button_calls_lookup);
        OA_CHECK(button_calls[c.first_call + 2].called == button_calls_caption);
        OA_CHECK(
            q.caption.size() == captions[i].size() + 1 &&
            std::memcmp(q.caption.data(), captions[i].data(), q.caption.size()) == 0
        );
        OA_CHECK(
            button.window.help_text == 90 && button.window.calls == 321 &&
            button.definition == expected.definition
        );
        OA_CHECK((q.events == std::vector<std::string>{"base", "label", "caption"}));
    }
}

struct Builder {
    Screen screen;
    KingdomsGame game{};
    BuildButton button{};
    std::array<KingdomsUnit, 3> units{};
    std::array<KingdomsUnitDef, 2> defs{};
    Desktop desktop{game, units, {}, defs};
    uint32_t drag_latch{};
    orders::OrderPieceEnv pieces{};
    orders::VtolBuildHooks orders_hooks{};
    orders::OrderQueueEnv queue{};
    orders::KingdomsOrder nodes[2]{};
    uint8_t live[2]{0, 1};
    orders::OrderStore store{nodes, live, 2, 0};
    orders::ScriptKind script{};
    BuildControls controls{desktop, drag_latch, pieces, orders_hooks, screen.display};
    uint16_t type{1};
    uint16_t slot{1};
    bool hit{};
    int32_t hit_x{}, hit_y{};
    uint32_t lookup_count{};
    std::vector<ActionCalled> calls;
    char label[24]{"Gate"};

    static Builder& get(void* p) { return *static_cast<Builder*>(p); }

    Builder() {
        screen.bind(0x38001000, button);
        auto& d = screen.display;
        d.records.store.name_text = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 51);
            return reinterpret_cast<char*>(Screen::get(p).display.records.store.bytes(p, 51));
        };
        screen.bind(51, label);
        button.window.name = 51;
        game.unit_array_begin = 3000;
        game.unit_array_end = 3312;
        units[1].flags = 0x1000010;
        units[1].node_list = 1;
        units[1].seat_byte = 2;
        nodes[1].extra = 40;
        nodes[1].count = 1;
        nodes[1].kind = 7;
        pieces.queue = &queue;
        queue.game = &game;
        queue.orders = &store;
        queue.units = units.data();
        queue.unit_count = 3;
        pieces.hooks.context = this;
        pieces.hooks.script_by_kind = [](void* p, uint8_t kind) -> const orders::ScriptKind* {
            OA_CHECK(kind == 7);
            return &get(p).script;
        };
        orders_hooks.context = this;
        orders_hooks.type_id = [](void* p, const char* name) {
            auto& q = get(p);
            OA_CHECK(name == q.label);
            if (!q.lookup_count++)
                q.calls.push_back(action_calls_lookup);
            return q.type;
        };
        orders_hooks.find_named_index = [](void* p, const char* name) -> uint8_t {
            auto& q = get(p);
            OA_CHECK(std::string_view(name) == (q.type ? "BUILDINGBUILD" : "BUILDWEAPON"));
            q.calls.push_back(action_calls_queue);
            return 7;
        };
        auto& h = d.hooks;
        h.context = this;
        h.selected = [](void* p) {
            get(p).calls.push_back(action_calls_selected);
            return get(p).slot;
        };
        desktop.hooks.context = this;
        desktop.hooks.release_drag = [](void* p) {
            auto& q = get(p);
            constexpr uint32_t drag_flags = 0x28;
            OA_CHECK((q.game.command_flags & drag_flags) == 0 && q.drag_latch != 0);
            q.drag_latch = 0;
            q.calls.push_back(action_calls_release_drag);
        };
        desktop.hooks.release_order = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == get(p).desktop.order_object && ref != 0);
            get(p).calls.push_back(action_calls_free_ghost);
        };
        h.play = [](void* p, const char* sound, int32_t group, int32_t option, int32_t volume) {
            OA_CHECK(
                std::string_view(sound) == "addbuild" && group == 7 && option == 0 && volume == 127
            );
            OA_CHECK(get(p).game.order_mode == 14 && get(p).game.order_def == 1);
            get(p).calls.push_back(action_calls_play);
        };
        d.records.hooks.contains = [](void* p, oa_ref32 ref, int32_t x, int32_t y) {
            auto& q = *static_cast<Builder*>(Screen::get(p).display.hooks.context);
            OA_CHECK(
                ref == 0x38001000 && q.screen.desk.leading[5] == 0 &&
                q.button.window.state_index == 2
            );
            q.hit_x = x;
            q.hit_y = y;
            return q.hit;
        };
    }
};

void check_action() {
    std::array<bool, std::size(adjust_cases)> exercised{};
    for (const auto& c : action_cases) {
        Builder q;
        auto& game = q.game;
        game.unit_array_end = game.unit_array_begin + uint32_t(c.game_end.offset);
        if (c.game_begin.buffer < 0)
            game.unit_array_begin = uint32_t(c.game_begin.offset);
        game.order_mode = c.game_mode;
        game.mouse_keys = c.game_keys;
        game.order_def = c.game_old;
        game.command_flags = c.game_commands;
        q.desktop.order_object = c.game_ghost;
        q.drag_latch = c.game_latch;
        q.units[1].flags = c.units_flags;
        q.defs[1].bmcode = c.defs_code;
        auto expected = game;
        int32_t adjustment{};
        std::vector<ActionCalled> calls;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = action_calls[c.first_call + i];
            calls.push_back(call.called);
            if (call.called == action_calls_lookup)
                q.type = uint16_t(call.result.offset);
            if (call.called == action_calls_selected)
                q.slot = uint16_t(call.result.offset);
            if (call.called == action_calls_queue)
                adjustment = int32_t(call.arguments[2].offset);
        }
        if (!q.type) {
            std::memcpy(q.label, "MAKEWEAPON1", 12);
            q.nodes[1].count = 0;
        }
        auto node = q.nodes[1];
        auto unit = q.units[1];
        if (adjustment && adjustment != -10000000) {
            const auto* row = std::find_if(
                std::begin(adjust_cases), std::end(adjust_cases), [&](const AdjustCase& a) {
                    return a.amount == adjustment && a.piece_count == node.count;
                }
            );
            OA_CHECK(row != std::end(adjust_cases));
            if (row == std::end(adjust_cases))
                continue;
            exercised[static_cast<size_t>(row - adjust_cases)] = true;
            OA_CHECK(row->type_word == node.kind && row->piece_kind == node.kind);
            OA_CHECK(row->parameter == uint32_t(node.count) && row->piece_extra == node.extra);
            OA_CHECK(row->unit_head.buffer == adjust_piece && unit.node_list == 1);
            node = changed(node, adjust_piece, *row, adjust_changes);
            unit = changed(unit, adjust_unit, *row, adjust_changes);
        }
        expected = changed(expected, action_game, c, action_changes);
        ui_hud_build_action(q.button, c.add, q.controls);
        OA_CHECK(q.calls == calls);
        same(game, expected);
        OA_CHECK(q.drag_latch == 0);
        OA_CHECK(
            q.desktop.order_object ==
            (std::find(calls.begin(), calls.end(), action_calls_free_ghost) == calls.end()
                 ? c.game_ghost
                 : 0u)
        );
        if (adjustment == -10000000) {
            OA_CHECK(q.units[1].node_list == 0 && !q.live[1]);
        } else {
            same(q.nodes[1], node);
            OA_CHECK(q.units[1].node_list == unit.node_list && q.live[1] == 1);
        }
    }
    OA_CHECK(std::all_of(exercised.begin(), exercised.end(), [](bool ran) { return ran; }));
}

template <class Cases, class Calls, class Changes, class Release>
void check_release(
    const Cases& cases, const Calls& calls, const Changes& changes, Release release
) {
    for (const auto& c : cases) {
        Builder q;
        q.game.order_mode = c.game_mode;
        q.button.window.state_index = c.button_state;
        q.button.window.state_count = c.button_count;
        q.screen.desk.leading[5] = c.desk_capture.buffer < 0 ? 0 : 0x38001000;
        gui::WindowMessage message{};
        message.x = int32_t(c.point_x);
        message.y = int32_t(c.point_y);
        if (c.call_count)
            q.hit = uint8_t(calls[c.first_call].result.offset) != 0;
        const auto desk = changed(q.screen.desk, c.desktop.buffer, c, changes);
        const auto button = changed(q.button, c.self.buffer, c, changes);
        OA_CHECK(
            static_cast<uint8_t>(
                release(q.button, c.msg.buffer < 0 ? nullptr : &message, q.controls)
            ) == c.result
        );
        same(q.screen.desk, desk);
        same(q.button, button);
        if (c.call_count) {
            OA_CHECK(q.hit_x == calls[c.first_call].arguments[1].offset);
            OA_CHECK(q.hit_y == calls[c.first_call].arguments[2].offset);
        } else
            OA_CHECK(!q.hit_x && !q.hit_y);
        if (c.call_count == 2) {
            if (calls[c.first_call + 1].arguments[1].offset)
                OA_CHECK(q.game.order_mode == 14);
            else
                OA_CHECK(q.units[1].node_list == 0);
        } else
            OA_CHECK(q.calls.empty());
    }
}

void check_presses() {
    for (const auto& c : press_cases) {
        Builder q;
        q.game.order_mode = c.game_mode;
        auto& screen = q.screen;
        std::array<uint32_t, 3> sounds{};
        std::copy_n(c.audio_ids, 3, sounds.begin());
        screen.bind(4000, sounds);
        q.button.window.sound_begin = 4000;
        q.button.window.state_count = c.button_count;
        q.button.window.state_index = c.button_state;
        screen.display.records.hooks.play_sound = [](void* p, int32_t id) {
            Screen::get(p).events.push_back(std::to_string(id));
        };
        const auto expected = changed(q.button, press_button, c, press_changes);
        const auto desk = changed(screen.desk, press_desk, c, press_changes);
        OA_CHECK(
            static_cast<uint8_t>(
                ui_hud_build_button_press(q.button, q.game, screen.display.records)
            ) == c.result
        );
        same(q.button, expected);
        same(screen.desk, desk);
        OA_CHECK(screen.events.size() == c.call_count);
        if (c.call_count && !screen.events.empty())
            OA_CHECK(
                screen.events.front() ==
                std::to_string(press_calls[c.first_call].arguments[0].offset)
            );
    }
    check_release(add_cases, add_calls, add_changes, ui_hud_build_button_add);
    check_release(subtract_cases, subtract_calls, subtract_changes, ui_hud_build_button_subtract);
}

void check_radar_lifetime() {
    for (const auto& c : radar_init_cases) {
        Screen q(c.parent_owner);
        RadarImage radar{};
        KingdomsWindow source{};
        source.parent = c.parent_owner;
        q.bind(0x38001100, source);
        q.bind(2000, radar);
        radar.custom = c.radar_custom;
        radar.mission.characters = 0x38001100 + uint32_t(c.radar_chars.offset);
        radar.mission.length = c.radar_length;
        radar.mission.capacity = c.radar_capacity;
        q.display.radar_calls = 311;
        q.storage.fill(0xa5);
        const auto fresh = changed(q.storage, radar_init_fresh, c, radar_init_changes);
        auto& stream = q.display.stream;
        stream.context = &q;
        stream.type_code = [](void*, const KingdomsWindow&) { return 11; };
        stream.write_record = [](void* p, const KingdomsWindow& from, gui::ControlText& text) {
            OA_CHECK(!from.close);
            gui::append_control_byte(text, 'x');
            Screen::get(p).events.push_back("write");
        };
        stream.load_record = [](void* p, KingdomsWindow& window, gui::ControlText& text) {
            OA_CHECK(window.calls == 311);
            OA_CHECK(text.bytes[text.position] == ' ' && text.bytes[text.position + 1] == 'x');
            Screen::get(p).events.push_back("load");
        };
        const auto expected = changed(radar, radar_init_radar, c, radar_init_changes);
        const auto parent = changed(source, radar_init_parent, c, radar_init_changes);
        OA_CHECK(&radar.construct(source, q.display) == &radar);
        same(source, parent);
        OA_CHECK(radar.custom == expected.custom && radar.mission.lead == expected.mission.lead);
        OA_CHECK(radar.window.parent == c.parent_owner && q.children[0] == 2000);
        OA_CHECK(
            radar.mission.characters == 8001 &&
            radar.mission.capacity == expected.mission.capacity && q.storage == fresh
        );
        OA_CHECK(
            radar.mission.length == expected.mission.length &&
            q.requested == radar_init_calls[c.first_call + 1].arguments[0].offset
        );
        OA_CHECK(std::memcmp(q.storage.data(), "\0EMPTY", 7) == 0);
        OA_CHECK(
            (q.events == std::vector<std::string>{"window", "allocate", "write", "load", "attach"})
        );
    }
    for (const auto& c : radar_end_cases) {
        Screen q;
        RadarImage radar{};
        q.bind(2000, radar);
        q.bind(0x38001100, q.storage);
        if (c.radar_chars.buffer >= 0)
            radar.mission.characters = 0x38001101;
        radar.mission.length = c.radar_length;
        radar.mission.capacity = c.radar_capacity;
        radar.mission.lead = c.radar_lead;
        q.storage[0] = c.text_count;
        const auto expected = changed(radar, radar_end_radar, c, radar_end_changes);
        const auto bytes = changed(q.storage, radar_end_text, c, radar_end_changes);
        OA_CHECK(radar.destroy(c.flags, q.display) == 2000);
        same(radar, expected);
        OA_CHECK(q.storage == bytes);
        std::vector<uint32_t> freed;
        std::vector<std::string> events;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = radar_end_calls[c.first_call + i];
            if (call.called == radar_end_calls_base)
                events.push_back("base");
            else {
                events.push_back("release");
                freed.push_back(call.arguments[0].buffer == radar_end_text ? 0x38001100u : 2000u);
            }
        }
        OA_CHECK(q.events == events && q.freed == freed);
    }
}

struct Preview {
    Screen screen;
    RadarImage radar{};
    KingdomsGame game{};
    present::core::Picture picture{};
    std::array<char, 4> name{};
    std::array<uint8_t, 65> text{};
    int32_t width{24};
    oa_ref32 renderer{};
    oa_ref32 receiver{};
    bool loaded{};
    bool replace{};
    std::array<char, 4> next_name{};
    std::array<int32_t, 4> dimensions{};

    static Preview& get(void* p) { return *static_cast<Preview*>(p); }

    Preview() {
        screen.bind(2000, picture);
        screen.bind(3000, text);
        game.mission = 85;
        radar.window.state_count = 2;
        radar.window.frame_begin = 1100;
        radar.window.frame_end = 1108;
        radar.window.frame_cap = 1108;
        auto& h = screen.display.hooks;
        h.context = this;
        h.has_mission = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 85);
            return get(p).name[0] != 0;
        };
        h.mission_name = [](void* p, oa_ref32 ref) -> const char* {
            OA_CHECK(ref == 85);
            get(p).screen.events.push_back("name");
            return get(p).name.data();
        };
        h.path = [](void* p, oa_ref32 ref, int32_t index) {
            OA_CHECK(ref == 85 && index == 1);
            get(p).screen.events.push_back("path");
            return "Maps/Meadow.tnt";
        };
        h.load = [](void* p, const char* path, int32_t& x, int32_t& y, int32_t option) -> oa_ref32 {
            auto& q = get(p);
            OA_CHECK(std::string_view(path) == "Maps/Meadow.tnt" && option == 1);
            q.screen.events.push_back("load");
            if (q.replace)
                q.name = q.next_name;
            x = q.width;
            y = 29;
            return q.loaded ? 43u : 0u;
        };
        h.renderer = [](void* p) {
            get(p).screen.events.push_back("renderer");
            return get(p).renderer;
        };
        h.scale = [](void* p,
                     oa_ref32 receiver,
                     oa_ref32 ref,
                     int32_t x,
                     int32_t y,
                     int32_t w,
                     int32_t height) -> oa_ref32 {
            OA_CHECK(ref == 43);
            get(p).receiver = receiver;
            get(p).screen.events.push_back("scale");
            get(p).dimensions = {x, y, w, height};
            return 2000;
        };
        h.kingdom = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 85);
            get(p).screen.events.push_back("kingdom");
            return "Water";
        };
        h.palette = [](void* p, const char* kingdom) -> oa_ref32 {
            OA_CHECK(std::string_view(kingdom) == "Water");
            get(p).screen.events.push_back("palette");
            return 4000;
        };
        screen.display.images.store_frame =
            [](void* p, oa_ref32, oa_ref32 frame, oa_ref32 palette) {
                auto& q = get(Screen::get(p).display.hooks.context);
                OA_CHECK(q.picture.key == 9 && frame == 2000 && palette == 4000);
                OA_CHECK(q.screen.depth == 1);
                return 50;
            };
    }
};

void check_rename() {
    for (const auto& c : rename_cases) {
        Preview q;
        auto& r = q.radar;
        r.mission.characters = 3001;
        r.mission.capacity = c.radar_capacity;
        r.mission.length = c.radar_length;
        q.replace = true;
        std::memcpy(q.next_name.data(), c.last_data, 4);
        std::memcpy(q.name.data(), c.mission_data, 4);
        std::memcpy(q.text.data() + 1, c.text_data, sizeof c.text_data);
        q.text[0] = c.text_count;
        q.screen.storage.fill(0xa5);
        auto expected = changed(r, rename_radar, c, rename_changes);
        auto bytes = changed(q.text, rename_text, c, rename_changes);
        auto fresh = changed(q.screen.storage, rename_fresh, c, rename_changes);
        uint32_t requested{};
        std::vector<std::string> events;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = rename_calls[c.first_call + i];
            switch (call.called) {
            case rename_calls_name:
                events.push_back("name");
                break;
            case rename_calls_path:
                events.push_back("path");
                break;
            case rename_calls_load:
                events.push_back("load");
                break;
            case rename_calls_install:
                events.push_back("install");
                break;
            case rename_calls_grow:
                requested = uint32_t(call.arguments[0].offset);
                expected.mission.characters = 8001;
                events.push_back("allocate");
                break;
            case rename_calls_release:
                events.push_back("release");
                break;
            }
        }
        ui_hud_load_mission_radar(r, q.game, q.screen.display);
        OA_CHECK(q.screen.events == events);
        OA_CHECK(q.text == bytes && q.screen.storage == fresh);
        OA_CHECK(q.screen.requested == requested);
        same(r, expected);
    }
}

void check_art() {
    for (const auto& c : art_cases) {
        Screen q(500, 768);
        ingame_menus::BattleDesktop desk{};
        ingame_menus::DesktopState state{};
        state.chat_font = int32_t(c.handle);
        q.desktop = &desk;
        BattleBanner banner{0, c.desk_window.buffer == art_window ? 768u : 0u};
        std::memcpy(desk.banner, &banner, sizeof banner);
        q.display.desktop_cursor = c.game_cursor;
        BattleControls controls{};
        controls.picture = {
            c.desk_filename,
            c.desk_parsed,
            c.desk_seq,
            c.desk_frame,
            int32_t(c.desk_layer),
            c.desk_palette
        };
        std::memcpy(desk.controls, &controls, sizeof controls);
        auto expected = changed(desk, art_desk, c, art_changes);
        q.display.desktop_calls = expected.panel.window.calls;
        std::vector<uint32_t> freed;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = art_calls[c.first_call + i];
            if (call.called == art_calls_destroy)
                OA_CHECK(call.arguments[0].buffer == art_window);
            if (call.called == art_calls_release || call.called == art_calls_discard)
                freed.push_back(uint32_t(call.arguments[0].offset));
        }
        ui_hud_destroy_desktop(desk, state, q.display);
        same(desk, expected);
        OA_CHECK(q.destroyed == banner.window);
        OA_CHECK(q.freed == freed && uint32_t(state.chat_font) == c.handle_after);
        OA_CHECK(std::find(q.events.begin(), q.events.end(), "delete") == q.events.end());
    }
}

void check_mission() {
    for (const auto& c : mission_cases) {
        Preview q;
        auto& r = q.radar;
        r.custom = c.radar_custom;
        r.window.width = int32_t(c.radar_width);
        r.window.height = int32_t(c.radar_height);
        r.mission.characters = 3001;
        r.mission.capacity = c.radar_capacity;
        r.mission.length = c.radar_length;
        std::memcpy(q.name.data(), c.mission_data, 4);
        std::memcpy(q.text.data() + 1, c.text_data, sizeof c.text_data);
        q.picture.key = c.frame_key;
        const auto bytes = changed(q.text, mission_text, c, mission_changes);
        const auto frame = changed(q.picture, mission_frame, c, mission_changes);
        int32_t image = -1;
        std::vector<std::string> events;
        oa_ref32 receiver{};
        std::array<int32_t, 4> dimensions{};
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = mission_calls[c.first_call + i];
            switch (call.called) {
            case mission_calls_name:
                events.push_back("name");
                break;
            case mission_calls_path:
                events.push_back("path");
                break;
            case mission_calls_load:
                q.loaded = call.result.buffer == mission_source;
                events.push_back("load");
                break;
            case mission_calls_renderer:
                q.renderer = static_cast<oa_ref32>(call.result.offset);
                events.push_back("renderer");
                break;
            case mission_calls_scale:
                receiver = static_cast<oa_ref32>(call.arguments[0].offset);
                OA_CHECK(call.arguments[1].buffer == mission_source);
                events.push_back("scale");
                for (size_t j = 0; j < 4; ++j)
                    dimensions[j] = int32_t(call.arguments[j + 2].offset);
                break;
            case mission_calls_palette_name:
                events.push_back("kingdom");
                break;
            case mission_calls_palette:
                events.push_back("palette");
                break;
            case mission_calls_enter:
                events.push_back("enter");
                break;
            case mission_calls_leave:
                events.push_back("leave");
                break;
            case mission_calls_claim:
                q.screen.image = int32_t(call.result.offset);
                events.push_back("claim");
                break;
            case mission_calls_install:
                image = int32_t(call.arguments[2].offset);
                events.push_back("install");
                break;
            case mission_calls_drop:
                events.push_back("drop");
                break;
            case mission_calls_release:
                events.push_back("release");
                break;
            default:
                break;
            }
        }
        if (&c == &mission_cases[5])
            q.width = 0x10000001;
        ui_hud_load_mission_radar(r, q.game, q.screen.display);
        OA_CHECK(q.screen.events == events);
        OA_CHECK(q.text == bytes && q.screen.frames[1] == image);
        OA_CHECK(q.receiver == receiver && q.dimensions == dimensions);
        same(q.picture, frame);
        OA_CHECK(r.mission.length == 3 && r.mission.characters == 3001 && r.mission.capacity == 31);
        if (q.loaded)
            OA_CHECK((q.screen.freed == std::vector<uint32_t>{2000, 4000}));
    }
}

struct PreviewInput {
    std::array<uint8_t, 4> width{};
    uint32_t bytes{26};
};

bool read_save(void* p, const char* path, bank::ByteImage* out) {
    OA_CHECK(std::string_view(path) == "battle");
    bank::Bank b{};
    OA_CHECK(bank::bank_reset(&b));
    OA_CHECK(!bank::bank_open_account(&b, "Summary"));
    OA_CHECK(!bank::bank_open_blob_name(&b, "Radar Image"));
    std::array<uint8_t, 26> data{3, 0, 0, 0, 3, 0, 0, 0, 3};
    const auto* input = static_cast<PreviewInput*>(p);
    if (input)
        std::memcpy(data.data(), input->width.data(), 4);
    const auto bytes = input ? input->bytes : 26u;
    OA_CHECK(bank::bank_blob_write(&b, data.data(), bytes) == bytes);
    const bool ok = bank::bank_write_image(
        &b, "Kingdoms Saved Game v1", false, out, data::persist::bank_layout
    );
    bank::bank_destroy(&b);
    return ok;
}

void check_saves() {
    for (const auto& c : saved_cases) {
        Preview q;
        q.radar.custom = c.radar_custom;
        auto& screen = q.screen;
        screen.display.images.store_pixels =
            [](void* p, oa_ref32, uint32_t w, uint32_t h, oa_ref32 pixels) {
                auto& s = Screen::get(p);
                OA_CHECK(w == 3 && h == 3 && pixels == s.allocation && s.depth == 1);
                return 50;
            };
        auto expected = changed(q.radar, saved_radar, c, saved_changes);
        const auto bytes = changed(screen.storage, saved_pixels, c, saved_changes);
        if (c.call_count) {
            const auto* calls = saved_calls + c.first_call;
            screen.image = int32_t(calls[9].result.offset);
            expected.window.state_index = int32_t(calls[11].arguments[1].offset);
        }
        ui_hud_load_saved_radar_image(
            q.radar, c.path.buffer < 0 ? nullptr : "battle", {nullptr, read_save}, screen.display
        );
        same(q.radar, expected);
        OA_CHECK(bytes == screen.storage);
        if (c.call_count) {
            const auto* calls = saved_calls + c.first_call;
            OA_CHECK(screen.requested == calls[5].arguments[0].offset);
            OA_CHECK(screen.frames[1] == calls[10].arguments[2].offset);
            OA_CHECK(
                (screen.events ==
                 std::vector<std::string>{
                     "allocate", "enter", "claim", "install", "release", "drop", "leave"
                 })
            );
            OA_CHECK((screen.freed == std::vector<uint32_t>{8000}));
        } else
            OA_CHECK(screen.events.empty());
    }
    PreviewInput malformed[]{{{3, 0, 0, 255}}, {{0}}, {{4}}, {{3}, 24}, {{3}, 7}, {{3}, 3}};
    for (auto& input : malformed) {
        Preview bad;
        ui_hud_load_saved_radar_image(bad.radar, "battle", {&input, read_save}, bad.screen.display);
        OA_CHECK(bad.radar.custom == 1 && bad.screen.events.empty());
    }
}

void bind_panel(Screen& q) {
    auto& h = q.display.screens;
    h.windows.context = &q;
    h.windows.panel = [](void* p, const char* name, const char* filter) -> KingdomsWindow* {
        OA_CHECK(std::string_view(name) == "InGameDesktop" && !filter);
        auto& s = Screen::get(p);
        s.events.push_back("find");
        return s.found ? &s.parent : nullptr;
    };
    q.cursors[20] = 67;
    h.cursors = [](void* p) -> std::span<const oa_ref32> { return Screen::get(p).cursors; };
    h.cursor.context = &q;
    h.cursor.acquire = [](void* p) -> KingdomsDrawPrefix& { return Screen::get(p).draw; };
    h.cursor.drawing = [](void*, KingdomsDrawPrefix&) -> uint8_t { return 1; };
    h.cursor.cursor = [](void*, KingdomsUi&) { return 34; };
    h.cursor.select = [](void* p, oa_ref32 id) {
        OA_CHECK(id == 67 && Screen::get(p).depth == 2);
        Screen::get(p).events.push_back("select");
    };
    h.cursor.release = [](void*) {};
    h.file_size = [](void* p, const char* path) -> uint32_t {
        Screen::get(p).path = path;
        Screen::get(p).events.push_back("load");
        return 10;
    };
    h.take_bytes = [](void*, uint32_t) -> oa_ref32 { return 45; };
    h.read_file = [](void*, const char*, oa_ref32, uint32_t, uint32_t) {};
    h.make_stream = [](void*, uint32_t) -> oa_ref32 { return 42; };
    h.open_stream = [](void*, oa_ref32, oa_ref32, uint32_t, int32_t, int32_t) {};
    h.build_widget = [](void*, oa_ref32, oa_ref32& out) { out = 750; };
    h.finish_stream = [](void*, oa_ref32) {};
    h.destroy_stream = [](void*, oa_ref32, int32_t) {};
    h.release_bytes = [](void*, oa_ref32) {};
    h.view_size = [](void*) { return profiles::ViewSize{640, 480}; };
    h.windows.move = [](void* p, KingdomsWindow& window, int32_t x, int32_t y) {
        auto& s = Screen::get(p);
        OA_CHECK(&s.panel == &window && window.parent == 500 && x == 256 && y == 216);
        s.events.push_back("place");
    };
}

template <class Cases, class Calls>
void check_panels(
    const Cases& cases, const Calls& calls, void (*show)(BattleDisplay&), const char* file
) {
    for (const auto& c : cases) {
        Screen q;
        bind_panel(q);
        q.display.saved_cursor = c.cursor;
        std::vector<std::string> events;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = calls[c.first_call + i];
            switch (static_cast<int>(call.called)) {
            case victory_calls_enter:
                events.push_back("enter");
                break;
            case victory_calls_leave:
                events.push_back("leave");
                break;
            case victory_calls_find:
                events.push_back("find");
                q.found = call.result.buffer >= 0;
                break;
            case victory_calls_allocate:
                events.push_back("allocate");
                q.allocation = call.result.buffer < 0 ? 0 : c.cursor_after;
                break;
            case victory_calls_select:
                events.push_back("select");
                break;
            case victory_calls_load:
                events.push_back("load");
                break;
            case victory_calls_attach:
                events.push_back("attach");
                break;
            case victory_calls_place:
                events.push_back("place");
                break;
            default:
                break;
            }
        }
        show(q.display);
        OA_CHECK(q.events == events && q.depth == 0);
        OA_CHECK(q.display.saved_cursor == (c.cursor_written ? c.cursor_after : c.cursor));
        if (q.found)
            OA_CHECK(q.path == file && q.children[0] == 750);
        if (c.cursor_written) {
            int32_t saved{};
            std::memcpy(&saved, q.storage.data(), 4);
            OA_CHECK(q.requested == 4 && saved == 34);
        }
    }
}

void check_close() {
    for (const auto& c : close_cases) {
        Screen q(500, 0x38001100);
        BattleBanner banner{1, 0x38001100};
        const auto expected = changed(banner, close_overlay, c, close_changes);
        q.banner = &banner;
        q.detach = c.change_count != 0;
        q.display.saved_cursor = c.cursor;
        std::vector<std::string> events;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = close_calls[c.first_call + i];
            constexpr const char* names[]{"restore", "release", "destroy", "delete"};
            events.push_back(names[call.called]);
        }
        ui_hud_close_overlay(banner, q.display);
        OA_CHECK(q.events == events);
        OA_CHECK(q.display.saved_cursor == c.cursor_after);
        same(banner, expected);
        OA_CHECK(q.destroyed == 0x38001100);
        if (c.cursor)
            OA_CHECK((q.freed == std::vector<uint32_t>{c.cursor}));
    }
}

void check_desktop() {
    for (const auto& c : desktop_cases) {
        Screen q;
        ingame_menus::BattleDesktop desk{};
        ingame_menus::DesktopState state{};
        q.display.desktop_calls = 79;
        q.display.desktop_cursor = c.game_cursor;
        state.chat_font = int32_t(c.handle);
        q.bind(3000, q.storage);
        q.storage[0] = c.strings_count0;
        q.storage[8] = c.strings_count1;
        q.storage[16] = c.strings_count2;
        q.storage[24] = c.strings_count3;
        q.storage[32] = c.strings_count4;
        auto init = [](KingdomsStringObject& line, DesktopRef ref) {
            if (ref.buffer >= 0)
                line.characters = 3000 + uint32_t(ref.offset);
        };
        init(desk.panel.enter, c.desk_first);
        init(desk.panel.escape, c.desk_second);
        init(desk.first_line, c.desk_third);
        init(desk.second_line, c.desk_fourth);
        init(desk.third_line, c.desk_last);
        auto bytes = changed(q.storage, desktop_strings, c, desktop_changes);
        ui_hud_destroy_desktop(desk, state, q.display);
        OA_CHECK(desk.panel.window.calls == 79 && uint32_t(state.chat_font) == c.handle_after);
        OA_CHECK(
            q.storage == bytes && !desk.panel.enter.characters && !desk.panel.escape.characters
        );
        OA_CHECK(
            !desk.first_line.characters && !desk.second_line.characters &&
            !desk.third_line.characters
        );
        std::vector<uint32_t> freed;
        std::vector<std::string> events;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = desktop_calls[c.first_call + i];
            switch (call.called) {
            case desktop_calls_enter:
                events.push_back("enter");
                break;
            case desktop_calls_leave:
                events.push_back("leave");
                break;
            case desktop_calls_cursor:
                events.push_back("cursor " + std::to_string(call.arguments[0].offset));
                break;
            case desktop_calls_font:
                events.push_back("font " + std::to_string(call.arguments[0].offset));
                break;
            case desktop_calls_close:
                events.push_back("destroy");
                break;
            case desktop_calls_release:
                events.push_back("release");
                freed.push_back(3000 + uint32_t(call.arguments[0].offset));
                break;
            case desktop_calls_art:
                events.push_back("art");
                break;
            case desktop_calls_base:
                events.push_back("base");
                break;
            default:
                break;
            }
        }
        OA_CHECK(q.freed == freed && q.events == events);
    }
}
#ifndef _WIN32
/// A broken owner binding should report the missing operation, even on a boundary.
template <class Run>
void check_missing(const char* operation, Run run) {
    int channel[2]{};
    if (pipe(channel) != 0) {
        OA_CHECK(false);
        return;
    }
    const auto pid = fork();
    if (pid == 0) {
        close(channel[0]);
        if (dup2(channel[1], STDERR_FILENO) < 0)
            _exit(1);
        close(channel[1]);
        run();
        _exit(0);
    }
    close(channel[1]);
    char diagnostic[128]{};
    auto count = read(channel[0], diagnostic, sizeof diagnostic - 1);
    close(channel[0]);
    int status{};
    OA_CHECK(pid > 0 && waitpid(pid, &status, 0) == pid);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    OA_CHECK(count > 0 && diagnostic == std::string("not implemented: ") + operation + "\n");
}

void check_bindings() {
    check_missing("end cursor", [] {
        Screen q;
        bind_panel(q);
        q.display.screens.cursors = [](void* p) -> std::span<const oa_ref32> {
            return std::span(Screen::get(p).cursors).first(20);
        };
        ui_hud_show_victory_text(q.display);
    });
    check_missing("build definition", [] {
        Builder q;
        q.desktop.definitions = q.desktop.definitions.first(1);
        ui_hud_build_action(q.button, 1, q.controls);
    });
    check_missing("renderer", [] {
        Preview q;
        q.loaded = true;
        q.name[0] = 'X';
        q.screen.display.hooks.renderer = nullptr;
        ui_hud_load_mission_radar(q.radar, q.game, q.screen.display);
    });
    check_missing("release_picture", [] {
        Screen q;
        ingame_menus::BattleDesktop desk{};
        ingame_menus::DesktopState state{};
        q.display.hooks.release_picture = nullptr;
        ui_hud_destroy_desktop(desk, state, q.display);
    });
    Builder q;
    q.desktop.units = q.desktop.units.first(1);
    ui_hud_build_action(q.button, 1, q.controls);
    OA_CHECK((q.calls == std::vector<ActionCalled>{action_calls_lookup, action_calls_selected}));
}
#endif

} // namespace

int main() {
    OA_CHECK(not_implemented_battle_widgets().empty());
    check_names();
    check_lines();
    check_shades();
    check_hover();
    check_button();
    check_quantities();
    check_action();
    check_presses();
    check_radar_lifetime();
    check_mission();
    check_rename();
    check_art();
    check_saves();
    check_panels(victory_cases, victory_calls, ui_hud_show_victory_text, "guis\\VictoryText.gui");
    check_panels(defeat_cases, defeat_calls, ui_hud_show_defeat_text, "guis\\DefeatText.gui");
    check_close();
    check_desktop();
#ifndef _WIN32
    check_bindings();
#endif
    return oa::test::check_exit_status();
}
