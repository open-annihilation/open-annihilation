// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// War Room battles against recorded cases: the list's rows and order, the
// forming panel, the battle in progress panel, its players and the rank
// pictures. The host dialogue closes, and asks for a name, as recorded.

#include "oa/boneyards/kingdoms_ui_screens_by_battles.hpp"

#include "oa/boneyards/kingdoms_ui_screens_by_profile/profile_page.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace {

using namespace oa::boneyards;
using namespace oa::boneyards::kingdoms_ui_screens_by_battles;
using oa::formats::gui::Kind;
using oa::formats::gui::Widget;

// Reference cases, generated: set zzkjjyywxx, 25 cases. Do not edit by hand.
enum BattleRowBuffer : int8_t { battle_row_row, battle_row_session };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BattleRowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BattleRowCase {
    const char* name{};
    BattleRowRef row_item{};
    uint32_t row_caption{};
    int32_t row_forming{};
    int32_t row_side{};
    int32_t row_players{};
    uint8_t row_creon{};
    uint32_t row_icon{};
    uint8_t session_crusades{};
    BattleRowRef open_session{};
    /// Index into battle_row_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BattleRowCase battle_row_cases[] = {
    {"forming 0, crusades 0, players 0, side 0, creon 0, plague 0",
     {battle_row_row, 0},
     0u,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     {battle_row_session, 0},
     0,
     3},
    {"forming 0, crusades 0, players 2, side 1, creon 1, plague 0",
     {battle_row_row, 0},
     0u,
     0,
     1,
     2,
     1u,
     0u,
     0u,
     {battle_row_session, 0},
     3,
     3},
    {"forming 0, crusades 1, players 2, side 1, creon 1, plague 0",
     {battle_row_row, 0},
     0u,
     0,
     1,
     2,
     1u,
     0u,
     1u,
     {battle_row_session, 0},
     6,
     3},
    {"forming 0, crusades 1, players 4, side 2, creon 0, plague 0",
     {battle_row_row, 0},
     0u,
     0,
     2,
     4,
     0u,
     0u,
     1u,
     {battle_row_session, 0},
     9,
     3},
    {"forming 1, crusades 0, players 0, side 0, creon 0, plague 0",
     {battle_row_row, 0},
     0u,
     1,
     0,
     0,
     0u,
     0u,
     0u,
     {battle_row_session, 0},
     12,
     3},
    {"forming 1, crusades 0, players 2, side 1, creon 0, plague 0",
     {battle_row_row, 0},
     0u,
     1,
     1,
     2,
     0u,
     0u,
     0u,
     {battle_row_session, 0},
     15,
     3},
    {"forming 1, crusades 0, players 4, side 2, creon 0, plague 0",
     {battle_row_row, 0},
     0u,
     1,
     2,
     4,
     0u,
     0u,
     0u,
     {battle_row_session, 0},
     18,
     3},
    {"forming 1, crusades 0, players 0, side 0, creon 1, plague 0",
     {battle_row_row, 0},
     0u,
     1,
     0,
     0,
     1u,
     0u,
     0u,
     {battle_row_session, 0},
     21,
     5},
    {"forming 1, crusades 0, players 0, side 0, creon 1, plague 1",
     {battle_row_row, 0},
     0u,
     1,
     0,
     0,
     1u,
     0u,
     0u,
     {battle_row_session, 0},
     26,
     4},
    {"forming 1, crusades 1, players 0, side 1, creon 0, plague 0",
     {battle_row_row, 0},
     0u,
     1,
     1,
     0,
     0u,
     0u,
     1u,
     {battle_row_session, 0},
     30,
     3},
    {"forming 1, crusades 1, players 0, side 2, creon 0, plague 0",
     {battle_row_row, 0},
     0u,
     1,
     2,
     0,
     0u,
     0u,
     1u,
     {battle_row_session, 0},
     33,
     3},
    {"forming 1, crusades 1, players 1, side 1, creon 0, plague 0",
     {battle_row_row, 0},
     0u,
     1,
     1,
     1,
     0u,
     0u,
     1u,
     {battle_row_session, 0},
     36,
     3},
    {"forming 1, crusades 1, players 1, side 2, creon 0, plague 0",
     {battle_row_row, 0},
     0u,
     1,
     2,
     1,
     0u,
     0u,
     1u,
     {battle_row_session, 0},
     39,
     3},
    {"forming 1, crusades 1, players 2, side 1, creon 0, plague 0",
     {battle_row_row, 0},
     0u,
     1,
     1,
     2,
     0u,
     0u,
     1u,
     {battle_row_session, 0},
     42,
     3},
    {"forming 1, crusades 1, players 2, side 2, creon 0, plague 0",
     {battle_row_row, 0},
     0u,
     1,
     2,
     2,
     0u,
     0u,
     1u,
     {battle_row_session, 0},
     45,
     3},
    {"forming 1, crusades 1, players 3, side 1, creon 0, plague 0",
     {battle_row_row, 0},
     0u,
     1,
     1,
     3,
     0u,
     0u,
     1u,
     {battle_row_session, 0},
     48,
     3},
    {"forming 1, crusades 1, players 3, side 2, creon 0, plague 0",
     {battle_row_row, 0},
     0u,
     1,
     2,
     3,
     0u,
     0u,
     1u,
     {battle_row_session, 0},
     51,
     3},
    {"forming 1, crusades 1, players 4, side 1, creon 0, plague 0",
     {battle_row_row, 0},
     0u,
     1,
     1,
     4,
     0u,
     0u,
     1u,
     {battle_row_session, 0},
     54,
     3},
    {"forming 1, crusades 1, players 4, side 2, creon 0, plague 0",
     {battle_row_row, 0},
     0u,
     1,
     2,
     4,
     0u,
     0u,
     1u,
     {battle_row_session, 0},
     57,
     3},
    {"forming 1, crusades 1, players 5, side 1, creon 0, plague 0",
     {battle_row_row, 0},
     0u,
     1,
     1,
     5,
     0u,
     0u,
     1u,
     {battle_row_session, 0},
     60,
     3},
    {"forming 1, crusades 1, players 5, side 2, creon 0, plague 0",
     {battle_row_row, 0},
     0u,
     1,
     2,
     5,
     0u,
     0u,
     1u,
     {battle_row_session, 0},
     63,
     3},
    {"forming 1, crusades 1, players 3, side 1, creon 1, plague 0",
     {battle_row_row, 0},
     0u,
     1,
     1,
     3,
     1u,
     0u,
     1u,
     {battle_row_session, 0},
     66,
     5},
    {"forming 1, crusades 1, players 3, side 1, creon 1, plague 1",
     {battle_row_row, 0},
     0u,
     1,
     1,
     3,
     1u,
     0u,
     1u,
     {battle_row_session, 0},
     71,
     4},
    {"forming 1, crusades 1, players 2, side 1, creon 1, plague 0",
     {battle_row_row, 0},
     0u,
     1,
     1,
     2,
     1u,
     0u,
     1u,
     {battle_row_session, 0},
     75,
     3},
    {"forming 1, crusades 1, players 4, side 2, creon 1, plague 0",
     {battle_row_row, 0},
     0u,
     1,
     2,
     4,
     1u,
     0u,
     1u,
     {battle_row_session, 0},
     78,
     3},
};

enum BattleRowCalled : uint8_t {
    battle_row_calls_caption_colour,
    battle_row_calls_has_plague,
    battle_row_calls_load_picture,
    battle_row_calls_set_picture
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BattleRowCall {
    BattleRowCalled called{};
    uint8_t argument_count{};
    BattleRowRef arguments[4]{};
    BattleRowRef result{};
};

inline constexpr BattleRowCall battle_row_calls[] = {
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 4294967295}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 3}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 4294967295}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 3}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 4294967295}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 3}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 4294967295}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 3}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 4294967295}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 0}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 4294967295}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 0}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 4294967295}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 0}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 4294967295}}, {-1, 0}},
    {battle_row_calls_has_plague, 0, {}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 10066329}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 0}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 4294967295}}, {-1, 0}},
    {battle_row_calls_has_plague, 0, {}, {-1, 1}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 0}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 10909534}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 0}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 10268034}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 0}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 10909534}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 0}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 10268034}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 0}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 10909534}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 1}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 10268034}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 1}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 10909534}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 0}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 10268034}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 0}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 10909534}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 2}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 10268034}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 2}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 10909534}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 0}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 10268034}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 0}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 10909534}}, {-1, 0}},
    {battle_row_calls_has_plague, 0, {}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 10066329}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 0}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 10909534}}, {-1, 0}},
    {battle_row_calls_has_plague, 0, {}, {-1, 1}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 0}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 10909534}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 1}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {battle_row_calls_caption_colour, 3, {{-1, 0}, {-3, 0}, {-1, 10268034}}, {-1, 0}},
    {battle_row_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 2}, {-1, 9}}, {-1, 7}},
    {battle_row_calls_set_picture, 3, {{-1, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
};
// End of reference cases zzkjjyywxx.

// Reference cases, generated: set kqkmkwytrp, 5 cases. Do not edit by hand.
enum ListOrderBuffer : int8_t {
    list_order_row,
    list_order_other,
    list_order_table,
    list_order_parent,
    list_order_items,
    list_order_children
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ListOrderRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ListOrderCase {
    const char* name{};
    ListOrderRef row_item{};
    int32_t forming{};
    ListOrderRef row_table{};
    ListOrderRef row_first{};
    ListOrderRef row_end{};
    ListOrderRef row_parent{};
    ListOrderRef other_table{};
    ListOrderRef parent_first{};
    ListOrderRef parent_end{};
    ListOrderRef items_list[6]{};
    /// Index into list_order_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into list_order_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ListOrderCase list_order_cases[] = {
    {"forming, battles first",
     {list_order_row, 0},
     1,
     {list_order_table, 0},
     {list_order_children, 0},
     {list_order_children, 4},
     {list_order_parent, 0},
     {list_order_table, 0},
     {list_order_items, 0},
     {list_order_items, 12},
     {{list_order_other, 0},
      {list_order_other, 0},
      {list_order_other, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     0,
     1,
     0,
     5},
    {"forming, a slider first",
     {list_order_row, 0},
     1,
     {list_order_table, 0},
     {list_order_children, 0},
     {list_order_children, 4},
     {list_order_parent, 0},
     {list_order_table, 0},
     {list_order_items, 0},
     {list_order_items, 12},
     {{list_order_other, 0},
      {list_order_other, 0},
      {list_order_other, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     1,
     1,
     5,
     6},
    {"forming, no battle in the list",
     {list_order_row, 0},
     1,
     {list_order_table, 0},
     {list_order_children, 0},
     {list_order_children, 4},
     {list_order_parent, 0},
     {list_order_table, 0},
     {list_order_items, 0},
     {list_order_items, 8},
     {{list_order_other, 0}, {list_order_other, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     2,
     1,
     11,
     6},
    {"in progress",
     {list_order_row, 0},
     0,
     {list_order_table, 0},
     {list_order_children, 0},
     {list_order_children, 4},
     {list_order_parent, 0},
     {list_order_table, 0},
     {list_order_items, 0},
     {list_order_items, 12},
     {{list_order_other, 0},
      {list_order_other, 0},
      {list_order_other, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     3,
     0,
     17,
     3},
    {"neither",
     {list_order_row, 0},
     2,
     {list_order_table, 0},
     {list_order_children, 0},
     {list_order_children, 4},
     {list_order_parent, 0},
     {list_order_table, 0},
     {list_order_items, 0},
     {list_order_items, 12},
     {{list_order_other, 0},
      {list_order_other, 0},
      {list_order_other, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     3,
     1,
     20,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ListOrderChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ListOrderChange list_order_changes[] = {
    {list_order_row, 473, 0x01},
    {list_order_row, 473, 0x01},
    {list_order_row, 473, 0x01},
    {list_order_row, 473, 0x02},
};

enum ListOrderCalled : uint8_t {
    list_order_calls_take_out,
    list_order_calls_put_before,
    list_order_calls_put_last,
    list_order_calls_is_battle,
    list_order_calls_arrange,
    list_order_calls_redraw
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ListOrderCall {
    ListOrderCalled called{};
    uint8_t argument_count{};
    ListOrderRef arguments[3]{};
    ListOrderRef result{};
};

inline constexpr ListOrderCall list_order_calls[] = {
    {list_order_calls_take_out, 2, {{list_order_parent, 0}, {list_order_row, 0}}, {-1, 0}},
    {list_order_calls_is_battle, 2, {{list_order_other, 0}, {-3, 0}}, {-1, 1}},
    {list_order_calls_put_before,
     3,
     {{list_order_parent, 0}, {list_order_row, 0}, {list_order_items, 0}},
     {-1, 0}},
    {list_order_calls_arrange, 1, {{list_order_parent, 0}}, {-1, 0}},
    {list_order_calls_redraw, 1, {{list_order_row, 0}}, {-1, 0}},
    {list_order_calls_take_out, 2, {{list_order_parent, 0}, {list_order_row, 0}}, {-1, 0}},
    {list_order_calls_is_battle, 2, {{list_order_other, 0}, {-3, 0}}, {-1, 0}},
    {list_order_calls_is_battle, 2, {{list_order_other, 0}, {-3, 0}}, {-1, 1}},
    {list_order_calls_put_before,
     3,
     {{list_order_parent, 0}, {list_order_row, 0}, {list_order_items, 4}},
     {-1, 0}},
    {list_order_calls_arrange, 1, {{list_order_parent, 0}}, {-1, 0}},
    {list_order_calls_redraw, 1, {{list_order_row, 0}}, {-1, 0}},
    {list_order_calls_take_out, 2, {{list_order_parent, 0}, {list_order_row, 0}}, {-1, 0}},
    {list_order_calls_is_battle, 2, {{list_order_other, 0}, {-3, 0}}, {-1, 0}},
    {list_order_calls_is_battle, 2, {{list_order_other, 0}, {-3, 0}}, {-1, 0}},
    {list_order_calls_put_before,
     3,
     {{list_order_parent, 0}, {list_order_row, 0}, {-1, 0}},
     {-1, 0}},
    {list_order_calls_arrange, 1, {{list_order_parent, 0}}, {-1, 0}},
    {list_order_calls_redraw, 1, {{list_order_row, 0}}, {-1, 0}},
    {list_order_calls_put_last, 2, {{list_order_parent, 0}, {list_order_row, 0}}, {-1, 0}},
    {list_order_calls_arrange, 1, {{list_order_parent, 0}}, {-1, 0}},
    {list_order_calls_redraw, 1, {{list_order_row, 0}}, {-1, 0}},
    {list_order_calls_put_last, 2, {{list_order_parent, 0}, {list_order_row, 0}}, {-1, 0}},
    {list_order_calls_arrange, 1, {{list_order_parent, 0}}, {-1, 0}},
    {list_order_calls_redraw, 1, {{list_order_row, 0}}, {-1, 0}},
};
// End of reference cases kqkmkwytrp.

// Reference cases, generated: set jhzhphgmwx, 4 cases. Do not edit by hand.
enum FormingPanelBuffer : int8_t {
    forming_panel_console,
    forming_panel_panel,
    forming_panel_page,
    forming_panel_words,
    forming_panel_dialogue,
    forming_panel_control,
    forming_panel_table,
    forming_panel_row
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FormingPanelRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FormingPanelCase {
    const char* name{};
    FormingPanelRef console_item{};
    FormingPanelRef row_item{};
    FormingPanelRef console_panel{};
    FormingPanelRef panel_caption{};
    FormingPanelRef panel_page{};
    FormingPanelRef dialogue_words{};
    FormingPanelRef control_table{};
    int32_t row_type{};
    int32_t row_password{};
    int32_t row_death{};
    int32_t row_count{};
    FormingPanelRef open_dialogue{};
    /// Index into forming_panel_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into forming_panel_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FormingPanelCase forming_panel_cases[] = {
    {"type 4, death 2, count 3, password 0",
     {forming_panel_console, 0},
     {forming_panel_row, 0},
     {forming_panel_panel, 0},
     {forming_panel_control, 0},
     {forming_panel_page, 0},
     {forming_panel_words, 0},
     {forming_panel_table, 0},
     4,
     0,
     2,
     3,
     {forming_panel_dialogue, 0},
     0,
     0,
     0,
     26},
    {"type 0, death 1, count 0, password 1",
     {forming_panel_console, 0},
     {forming_panel_row, 0},
     {forming_panel_panel, 0},
     {forming_panel_control, 0},
     {forming_panel_page, 0},
     {forming_panel_words, 0},
     {forming_panel_table, 0},
     0,
     1,
     1,
     0,
     {forming_panel_dialogue, 0},
     0,
     1,
     26,
     25},
    {"type 6, death 3, count 12, password 0",
     {forming_panel_console, 0},
     {forming_panel_row, 0},
     {forming_panel_panel, 0},
     {forming_panel_control, 0},
     {forming_panel_page, 0},
     {forming_panel_words, 0},
     {forming_panel_table, 0},
     6,
     0,
     3,
     12,
     {forming_panel_dialogue, 0},
     1,
     0,
     51,
     26},
    {"type 5, death 0, count 1, password 1",
     {forming_panel_console, 0},
     {forming_panel_row, 0},
     {forming_panel_panel, 0},
     {forming_panel_control, 0},
     {forming_panel_page, 0},
     {forming_panel_words, 0},
     {forming_panel_table, 0},
     5,
     1,
     0,
     1,
     {forming_panel_dialogue, 0},
     1,
     1,
     77,
     30},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FormingPanelChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FormingPanelChange forming_panel_changes[] = {
    {forming_panel_panel, 193, 0x01},
    {forming_panel_panel, 193, 0x01},
};

enum FormingPanelCalled : uint8_t {
    forming_panel_calls_set_caption,
    forming_panel_calls_make_text,
    forming_panel_calls_assign_text,
    forming_panel_calls_tidy_text,
    forming_panel_calls_room_text,
    forming_panel_calls_set_word,
    forming_panel_calls_refresh,
    forming_panel_calls_set_players,
    forming_panel_calls_set_ranks
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FormingPanelCall {
    FormingPanelCalled called{};
    uint8_t argument_count{};
    FormingPanelRef arguments[4]{};
    FormingPanelRef result{};
};

inline constexpr FormingPanelCall forming_panel_calls[] = {
    {forming_panel_calls_set_caption,
     3,
     {{forming_panel_control, 0}, {forming_panel_row, 126}, {-1, 0}},
     {-1, 0}},
    {forming_panel_calls_make_text, 3, {{-2, 0}, {forming_panel_row, 126}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_make_text, 3, {{-2, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {forming_panel_calls_assign_text, 3, {{-2, 0}, {-3, 0}, {-1, 14}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {forming_panel_calls_assign_text, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {forming_panel_calls_assign_text, 3, {{-2, 0}, {forming_panel_row, 217}, {-1, 3}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_set_players,
     2,
     {{forming_panel_panel, 0}, {forming_panel_row, 581}},
     {-1, 0}},
    {forming_panel_calls_set_ranks,
     4,
     {{forming_panel_panel, 0},
      {forming_panel_row, 650},
      {forming_panel_row, 779},
      {forming_panel_row, 908}},
     {-1, 0}},
    {forming_panel_calls_set_caption,
     3,
     {{forming_panel_control, 0}, {forming_panel_row, 126}, {-1, 0}},
     {-1, 0}},
    {forming_panel_calls_make_text, 3, {{-2, 0}, {forming_panel_row, 126}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_make_text, 3, {{-2, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {forming_panel_calls_assign_text, 3, {{-2, 0}, {-3, 0}, {-1, 9}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {forming_panel_calls_assign_text, 3, {{-2, 0}, {forming_panel_row, 217}, {-1, 3}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_set_players,
     2,
     {{forming_panel_panel, 0}, {forming_panel_row, 581}},
     {-1, 0}},
    {forming_panel_calls_set_ranks,
     4,
     {{forming_panel_panel, 0},
      {forming_panel_row, 650},
      {forming_panel_row, 779},
      {forming_panel_row, 908}},
     {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {forming_panel_calls_room_text, 3, {{-2, 0}, {-1, 8}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_set_caption,
     3,
     {{forming_panel_control, 0}, {forming_panel_row, 126}, {-1, 0}},
     {-1, 0}},
    {forming_panel_calls_make_text, 3, {{-2, 0}, {forming_panel_row, 126}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_make_text, 3, {{-2, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {forming_panel_calls_assign_text, 3, {{-2, 0}, {-3, 0}, {-1, 10}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {forming_panel_calls_assign_text, 3, {{-2, 0}, {-2, 0}, {-1, 2}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {forming_panel_calls_assign_text, 3, {{-2, 0}, {forming_panel_row, 217}, {-1, 0}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_set_players,
     2,
     {{forming_panel_panel, 0}, {forming_panel_row, 581}},
     {-1, 0}},
    {forming_panel_calls_set_ranks,
     4,
     {{forming_panel_panel, 0},
      {forming_panel_row, 650},
      {forming_panel_row, 779},
      {forming_panel_row, 908}},
     {-1, 0}},
    {forming_panel_calls_set_caption,
     3,
     {{forming_panel_control, 0}, {forming_panel_row, 126}, {-1, 0}},
     {-1, 0}},
    {forming_panel_calls_make_text, 3, {{-2, 0}, {forming_panel_row, 126}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_make_text, 3, {{-2, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {forming_panel_calls_assign_text, 3, {{-2, 0}, {-3, 0}, {-1, 7}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {forming_panel_calls_assign_text, 3, {{-2, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {forming_panel_calls_assign_text, 3, {{-2, 0}, {forming_panel_row, 217}, {-1, 3}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
    {forming_panel_calls_set_players,
     2,
     {{forming_panel_panel, 0}, {forming_panel_row, 581}},
     {-1, 0}},
    {forming_panel_calls_set_ranks,
     4,
     {{forming_panel_panel, 0},
      {forming_panel_row, 650},
      {forming_panel_row, 779},
      {forming_panel_row, 908}},
     {-1, 0}},
    {forming_panel_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {forming_panel_calls_room_text, 3, {{-2, 0}, {-1, 8}, {-1, 1}}, {-1, 0}},
    {forming_panel_calls_set_word, 3, {{forming_panel_words, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {forming_panel_calls_refresh, 1, {{forming_panel_page, 0}}, {-1, 0}},
};
// End of reference cases jhzhphgmwx.

// Reference cases, generated: set qpsxrvwgnk, 5 cases. Do not edit by hand.
enum ProgressPanelBuffer : int8_t {
    progress_panel_console,
    progress_panel_panel,
    progress_panel_row
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProgressPanelRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ProgressPanelCase {
    const char* name{};
    ProgressPanelRef console_item{};
    ProgressPanelRef row_item{};
    ProgressPanelRef console_panel{};
    int32_t row_players{};
    /// Index into progress_panel_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ProgressPanelCase progress_panel_cases[] = {
    {"0 players of 0 reported",
     {progress_panel_console, 0},
     {progress_panel_row, 0},
     {progress_panel_panel, 0},
     0,
     0,
     10},
    {"1 players of 1 reported",
     {progress_panel_console, 0},
     {progress_panel_row, 0},
     {progress_panel_panel, 0},
     1,
     10,
     10},
    {"3 players of 3 reported",
     {progress_panel_console, 0},
     {progress_panel_row, 0},
     {progress_panel_panel, 0},
     3,
     20,
     10},
    {"2 players of 3 reported",
     {progress_panel_console, 0},
     {progress_panel_row, 0},
     {progress_panel_panel, 0},
     2,
     30,
     10},
    {"8 players of 8 reported",
     {progress_panel_console, 0},
     {progress_panel_row, 0},
     {progress_panel_panel, 0},
     8,
     40,
     10},
};

enum ProgressPanelCalled : uint8_t {
    progress_panel_calls_set_time,
    progress_panel_calls_set_name,
    progress_panel_calls_set_player
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ProgressPanelCall {
    ProgressPanelCalled called{};
    uint8_t argument_count{};
    ProgressPanelRef arguments[7]{};
    ProgressPanelRef result{};
};

inline constexpr ProgressPanelCall progress_panel_calls[] = {
    {progress_panel_calls_set_time,
     2,
     {{progress_panel_panel, 0}, {progress_panel_row, 1037}},
     {-1, 0}},
    {progress_panel_calls_set_name, 2, {{progress_panel_panel, 0}, {-2, 0}}, {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 3}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 4}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 6}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_time,
     2,
     {{progress_panel_panel, 0}, {progress_panel_row, 1037}},
     {-1, 0}},
    {progress_panel_calls_set_name, 2, {{progress_panel_panel, 0}, {-2, 0}}, {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-2, 0}, {-2, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 3}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 4}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 6}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_time,
     2,
     {{progress_panel_panel, 0}, {progress_panel_row, 1037}},
     {-1, 0}},
    {progress_panel_calls_set_name, 2, {{progress_panel_panel, 0}, {-2, 0}}, {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-2, 0}, {-2, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 1}, {-2, 0}, {-1, 0}, {-2, 0}, {-2, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 2}, {-2, 0}, {-1, 0}, {-2, 0}, {-2, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 3}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 4}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 6}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_time,
     2,
     {{progress_panel_panel, 0}, {progress_panel_row, 1037}},
     {-1, 0}},
    {progress_panel_calls_set_name, 2, {{progress_panel_panel, 0}, {-2, 0}}, {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-2, 0}, {-2, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 1}, {-2, 0}, {-1, 0}, {-2, 0}, {-2, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 3}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 4}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 6}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 7}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_time,
     2,
     {{progress_panel_panel, 0}, {progress_panel_row, 1037}},
     {-1, 0}},
    {progress_panel_calls_set_name, 2, {{progress_panel_panel, 0}, {-2, 0}}, {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 0}, {-2, 0}, {-1, 0}, {-2, 0}, {-2, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 1}, {-2, 0}, {-1, 0}, {-2, 0}, {-2, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 2}, {-2, 0}, {-1, 0}, {-2, 0}, {-2, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 3}, {-2, 0}, {-1, 0}, {-2, 0}, {-2, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 4}, {-2, 0}, {-1, 0}, {-2, 0}, {-2, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 5}, {-2, 0}, {-1, 0}, {-2, 0}, {-2, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 6}, {-2, 0}, {-1, 0}, {-2, 0}, {-2, 0}, {-1, 0}},
     {-1, 0}},
    {progress_panel_calls_set_player,
     7,
     {{progress_panel_panel, 0}, {-1, 7}, {-2, 0}, {-1, 0}, {-2, 0}, {-2, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases qpsxrvwgnk.

// Reference cases, generated: set kztqjnsphm, 4 cases. Do not edit by hand.
enum PlayerLineBuffer : int8_t {
    player_line_panel,
    player_line_text,
    player_line_control,
    player_line_kills_control,
    player_line_losses_control,
    player_line_rank_control,
    player_line_table,
    player_line_heap
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlayerLineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PlayerLineCase {
    const char* name{};
    PlayerLineRef panel_item{};
    uint32_t line{};
    PlayerLineRef player{};
    uint32_t user{};
    PlayerLineRef kills{};
    PlayerLineRef losses{};
    uint32_t icon{};
    PlayerLineRef panel_names[8]{};
    PlayerLineRef panel_killed[8]{};
    PlayerLineRef panel_lost[8]{};
    PlayerLineRef panel_ranks[8]{};
    PlayerLineRef control_table{};
    PlayerLineRef kills_control_table{};
    PlayerLineRef losses_control_table{};
    /// Index into player_line_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into player_line_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PlayerLineCase player_line_cases[] = {
    {"first line",
     {player_line_panel, 0},
     0u,
     {player_line_text, 0},
     77u,
     {player_line_text, 32},
     {player_line_text, 64},
     5u,
     {{player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0}},
     {{player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0}},
     {{player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0}},
     {{player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0}},
     {player_line_table, 0},
     {player_line_table, 0},
     {player_line_table, 0},
     0,
     6,
     0,
     6},
    {"last line",
     {player_line_panel, 0},
     7u,
     {player_line_text, 0},
     77u,
     {player_line_text, 32},
     {player_line_text, 64},
     5u,
     {{player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0}},
     {{player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0}},
     {{player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0}},
     {{player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0}},
     {player_line_table, 0},
     {player_line_table, 0},
     {player_line_table, 0},
     6,
     6,
     6,
     6},
    {"no player",
     {player_line_panel, 0},
     2u,
     {-1, 0},
     77u,
     {player_line_text, 32},
     {player_line_text, 64},
     5u,
     {{player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0}},
     {{player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0}},
     {{player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0}},
     {{player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0}},
     {player_line_table, 0},
     {player_line_table, 0},
     {player_line_table, 0},
     12,
     1,
     12,
     4},
    {"empty name",
     {player_line_panel, 0},
     2u,
     {player_line_text, 0},
     77u,
     {player_line_text, 32},
     {player_line_text, 64},
     5u,
     {{player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0},
      {player_line_control, 0}},
     {{player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0},
      {player_line_kills_control, 0}},
     {{player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0},
      {player_line_losses_control, 0}},
     {{player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0},
      {player_line_rank_control, 0}},
     {player_line_table, 0},
     {player_line_table, 0},
     {player_line_table, 0},
     13,
     1,
     16,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PlayerLineChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PlayerLineChange player_line_changes[] = {
    {player_line_panel, 329, 0x4d},
    {player_line_panel, 365, 0x01},
    {player_line_panel, 366, 0x1b},
    {player_line_panel, 368, 0x38},
    {player_line_panel, 369, 0x03},
    {player_line_rank_control, 20, 0x00},
    {player_line_panel, 357, 0x4d},
    {player_line_panel, 477, 0x01},
    {player_line_panel, 478, 0x1b},
    {player_line_panel, 480, 0x38},
    {player_line_panel, 481, 0x03},
    {player_line_rank_control, 20, 0x00},
    {player_line_rank_control, 20, 0x00},
    {player_line_rank_control, 20, 0x00},
};

enum PlayerLineCalled : uint8_t {
    player_line_calls_set_text,
    player_line_calls_string_tidy,
    player_line_calls_string_room,
    player_line_calls_set_picture
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PlayerLineCall {
    PlayerLineCalled called{};
    uint8_t argument_count{};
    PlayerLineRef arguments[3]{};
    PlayerLineRef result{};
};

inline constexpr PlayerLineCall player_line_calls[] = {
    {player_line_calls_set_text,
     3,
     {{player_line_control, 0}, {player_line_text, 0}, {-1, 1}},
     {-1, 0}},
    {player_line_calls_set_text,
     3,
     {{player_line_kills_control, 0}, {player_line_text, 32}, {-1, 0}},
     {-1, 0}},
    {player_line_calls_set_text,
     3,
     {{player_line_losses_control, 0}, {player_line_text, 64}, {-1, 0}},
     {-1, 0}},
    {player_line_calls_string_tidy, 2, {{player_line_panel, 361}, {-1, 1}}, {-1, 0}},
    {player_line_calls_string_room, 2, {{player_line_panel, 361}, {-1, 3}}, {-1, 0}},
    {player_line_calls_set_picture, 3, {{player_line_rank_control, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {player_line_calls_set_text,
     3,
     {{player_line_control, 0}, {player_line_text, 0}, {-1, 1}},
     {-1, 0}},
    {player_line_calls_set_text,
     3,
     {{player_line_kills_control, 0}, {player_line_text, 32}, {-1, 0}},
     {-1, 0}},
    {player_line_calls_set_text,
     3,
     {{player_line_losses_control, 0}, {player_line_text, 64}, {-1, 0}},
     {-1, 0}},
    {player_line_calls_string_tidy, 2, {{player_line_panel, 473}, {-1, 1}}, {-1, 0}},
    {player_line_calls_string_room, 2, {{player_line_panel, 473}, {-1, 3}}, {-1, 0}},
    {player_line_calls_set_picture, 3, {{player_line_rank_control, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {player_line_calls_set_text, 3, {{player_line_control, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {player_line_calls_set_text, 3, {{player_line_kills_control, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {player_line_calls_set_text, 3, {{player_line_losses_control, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {player_line_calls_set_picture, 3, {{player_line_rank_control, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {player_line_calls_set_text, 3, {{player_line_control, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {player_line_calls_set_text, 3, {{player_line_kills_control, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {player_line_calls_set_text, 3, {{player_line_losses_control, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {player_line_calls_set_picture, 3, {{player_line_rank_control, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases kztqjnsphm.

// Reference cases, generated: set vxqyynxxwq, 7 cases. Do not edit by hand.
enum RankStripBuffer : int8_t {
    rank_strip_profile,
    rank_strip_session,
    rank_strip_panel,
    rank_strip_text,
    rank_strip_rank_control
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RankStripRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RankStripCase {
    const char* name{};
    uint32_t known{};
    RankStripRef answer{};
    uint8_t session_crusades{};
    RankStripRef panel_controls[8]{};
    uint32_t panel_pictures[8]{};
    RankStripRef panel_names[29]{};
    uint8_t panel_busy{};
    RankStripRef open_panel{};
    RankStripRef open_session{};
    /// Index into rank_strip_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into rank_strip_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RankStripCase rank_strip_cases[] = {
    {"crusades 0, Vex, icon 5, found 1, named 1",
     1u,
     {rank_strip_profile, 0},
     0u,
     {{rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0}},
     {0u, 44u, 0u, 0u, 0u, 0u, 0u, 0u},
     {{rank_strip_text, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {rank_strip_text, 16},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     1u,
     {rank_strip_panel, 0},
     {rank_strip_session, 0},
     0,
     4,
     0,
     5},
    {"crusades 1, Vex, icon 5, found 1, named 1",
     1u,
     {rank_strip_profile, 0},
     1u,
     {{rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0}},
     {0u, 44u, 0u, 0u, 0u, 0u, 0u, 0u},
     {{rank_strip_text, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {rank_strip_text, 16},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     1u,
     {rank_strip_panel, 0},
     {rank_strip_session, 0},
     4,
     4,
     5,
     5},
    {"crusades 0, Mor, icon 0, found 1, named 1",
     1u,
     {rank_strip_profile, 0},
     0u,
     {{rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0}},
     {0u, 44u, 0u, 0u, 0u, 0u, 0u, 0u},
     {{rank_strip_text, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {rank_strip_text, 16},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     1u,
     {rank_strip_panel, 0},
     {rank_strip_session, 0},
     8,
     4,
     10,
     6},
    {"crusades 1, Mor, icon 19, found 1, named 1",
     1u,
     {rank_strip_profile, 0},
     1u,
     {{rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0}},
     {0u, 44u, 0u, 0u, 0u, 0u, 0u, 0u},
     {{rank_strip_text, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {rank_strip_text, 16},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     1u,
     {rank_strip_panel, 0},
     {rank_strip_session, 0},
     12,
     4,
     16,
     6},
    {"crusades 0, Zed, icon 5, found 1, named 1",
     1u,
     {rank_strip_profile, 0},
     0u,
     {{rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0}},
     {0u, 44u, 0u, 0u, 0u, 0u, 0u, 0u},
     {{rank_strip_text, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {rank_strip_text, 16},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     1u,
     {rank_strip_panel, 0},
     {rank_strip_session, 0},
     16,
     1,
     22,
     3},
    {"crusades 0, Vex, icon 5, found 0, named 1",
     1u,
     {rank_strip_profile, 0},
     0u,
     {{rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0}},
     {0u, 44u, 0u, 0u, 0u, 0u, 0u, 0u},
     {{rank_strip_text, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {rank_strip_text, 16},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     1u,
     {rank_strip_panel, 0},
     {rank_strip_session, 0},
     17,
     1,
     25,
     2},
    {"crusades 0, Vex, icon 5, found 1, named 0",
     1u,
     {rank_strip_profile, 0},
     0u,
     {{rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0},
      {rank_strip_rank_control, 0}},
     {0u, 44u, 0u, 0u, 0u, 0u, 0u, 0u},
     {{rank_strip_text, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {rank_strip_text, 16},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0},
      {-1, 0}},
     1u,
     {rank_strip_panel, 0},
     {rank_strip_session, 0},
     18,
     2,
     27,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RankStripChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RankStripChange rank_strip_changes[] = {
    {rank_strip_panel, 297, 0x07}, {rank_strip_panel, 501, 0x00},
    {rank_strip_text, 143, 0x00},  {rank_strip_rank_control, 20, 0x01},
    {rank_strip_panel, 297, 0x07}, {rank_strip_panel, 501, 0x00},
    {rank_strip_text, 143, 0x00},  {rank_strip_rank_control, 20, 0x01},
    {rank_strip_panel, 301, 0x07}, {rank_strip_panel, 501, 0x00},
    {rank_strip_text, 143, 0x00},  {rank_strip_rank_control, 20, 0x01},
    {rank_strip_panel, 301, 0x07}, {rank_strip_panel, 501, 0x00},
    {rank_strip_text, 143, 0x00},  {rank_strip_rank_control, 20, 0x01},
    {rank_strip_text, 143, 0x00},  {rank_strip_panel, 501, 0x00},
    {rank_strip_panel, 501, 0x00}, {rank_strip_text, 143, 0x00},
};

enum RankStripCalled : uint8_t {
    rank_strip_calls_tidy_text,
    rank_strip_calls_read_number,
    rank_strip_calls_read_text,
    rank_strip_calls_drop_picture,
    rank_strip_calls_load_picture,
    rank_strip_calls_set_picture,
    rank_strip_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RankStripCall {
    RankStripCalled called{};
    uint8_t argument_count{};
    RankStripRef arguments[4]{};
    RankStripRef result{};
};

inline constexpr RankStripCall rank_strip_calls[] = {
    {rank_strip_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {rank_strip_calls_read_number, 3, {{rank_strip_profile, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {rank_strip_calls_read_text, 3, {{rank_strip_profile, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {rank_strip_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 5}, {-1, 9}}, {-1, 7}},
    {rank_strip_calls_set_picture, 3, {{rank_strip_rank_control, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {rank_strip_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {rank_strip_calls_read_number, 3, {{rank_strip_profile, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {rank_strip_calls_read_text, 3, {{rank_strip_profile, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {rank_strip_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 5}, {-1, 9}}, {-1, 7}},
    {rank_strip_calls_set_picture, 3, {{rank_strip_rank_control, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {rank_strip_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {rank_strip_calls_read_number, 3, {{rank_strip_profile, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {rank_strip_calls_read_text, 3, {{rank_strip_profile, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {rank_strip_calls_drop_picture, 1, {{-1, 44}}, {-1, 0}},
    {rank_strip_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 0}, {-1, 9}}, {-1, 7}},
    {rank_strip_calls_set_picture, 3, {{rank_strip_rank_control, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {rank_strip_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {rank_strip_calls_read_number, 3, {{rank_strip_profile, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {rank_strip_calls_read_text, 3, {{rank_strip_profile, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {rank_strip_calls_drop_picture, 1, {{-1, 44}}, {-1, 0}},
    {rank_strip_calls_load_picture, 4, {{-3, 0}, {-3, 0}, {-1, 19}, {-1, 9}}, {-1, 7}},
    {rank_strip_calls_set_picture, 3, {{rank_strip_rank_control, 0}, {-1, 1}, {-1, 7}}, {-1, 0}},
    {rank_strip_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {rank_strip_calls_read_number, 3, {{rank_strip_profile, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {rank_strip_calls_read_text, 3, {{rank_strip_profile, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {rank_strip_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {rank_strip_calls_read_number, 3, {{rank_strip_profile, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
    {rank_strip_calls_tidy_text, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {rank_strip_calls_read_number, 3, {{rank_strip_profile, 0}, {-3, 0}, {-2, 0}}, {-1, 1}},
    {rank_strip_calls_read_text, 3, {{rank_strip_profile, 0}, {-3, 0}, {-2, 0}}, {-1, 0}},
};
// End of reference cases vxqyynxxwq.

// Reference cases, generated: set rtwqyjpqrw, 4 cases. Do not edit by hand.
enum TypeChoiceBuffer : int8_t {
    type_choice_dialogue,
    type_choice_two,
    type_choice_three,
    type_choice_three_plus,
    type_choice_four
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TypeChoiceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TypeChoiceCase {
    const char* name{};
    TypeChoiceRef dialogue_item{};
    TypeChoiceRef dialogue_two{};
    TypeChoiceRef dialogue_three{};
    TypeChoiceRef dialogue_three_plus{};
    TypeChoiceRef dialogue_four{};
    /// Index into type_choice_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr TypeChoiceCase type_choice_cases[] = {
    {"type 0",
     {type_choice_dialogue, 0},
     {type_choice_two, 0},
     {type_choice_three, 0},
     {type_choice_three_plus, 0},
     {type_choice_four, 0},
     0,
     6},
    {"type 1",
     {type_choice_dialogue, 0},
     {type_choice_two, 0},
     {type_choice_three, 0},
     {type_choice_three_plus, 0},
     {type_choice_four, 0},
     6,
     9},
    {"type 2",
     {type_choice_dialogue, 0},
     {type_choice_two, 0},
     {type_choice_three, 0},
     {type_choice_three_plus, 0},
     {type_choice_four, 0},
     15,
     9},
    {"type 4",
     {type_choice_dialogue, 0},
     {type_choice_two, 0},
     {type_choice_three, 0},
     {type_choice_three_plus, 0},
     {type_choice_four, 0},
     24,
     9},
};

enum TypeChoiceCalled : uint8_t { type_choice_calls_chosen_type, type_choice_calls_set_state };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TypeChoiceCall {
    TypeChoiceCalled called{};
    uint8_t argument_count{};
    TypeChoiceRef arguments[2]{};
    TypeChoiceRef result{};
};

inline constexpr TypeChoiceCall type_choice_calls[] = {
    {type_choice_calls_chosen_type, 1, {{type_choice_dialogue, 0}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_two, 0}, {-1, 2}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_three, 0}, {-1, 2}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_three_plus, 0}, {-1, 2}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_four, 0}, {-1, 2}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_two, 0}, {-1, 1}}, {-1, 0}},
    {type_choice_calls_chosen_type, 1, {{type_choice_dialogue, 0}}, {-1, 1}},
    {type_choice_calls_set_state, 2, {{type_choice_two, 0}, {-1, 2}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_three, 0}, {-1, 2}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_three_plus, 0}, {-1, 2}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_four, 0}, {-1, 2}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_two, 0}, {-1, 1}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_three, 0}, {-1, 0}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_three_plus, 0}, {-1, 0}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_four, 0}, {-1, 0}}, {-1, 0}},
    {type_choice_calls_chosen_type, 1, {{type_choice_dialogue, 0}}, {-1, 2}},
    {type_choice_calls_set_state, 2, {{type_choice_two, 0}, {-1, 2}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_three, 0}, {-1, 2}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_three_plus, 0}, {-1, 2}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_four, 0}, {-1, 2}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_two, 0}, {-1, 0}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_three, 0}, {-1, 1}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_three_plus, 0}, {-1, 2}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_four, 0}, {-1, 2}}, {-1, 0}},
    {type_choice_calls_chosen_type, 1, {{type_choice_dialogue, 0}}, {-1, 4}},
    {type_choice_calls_set_state, 2, {{type_choice_two, 0}, {-1, 2}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_three, 0}, {-1, 2}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_three_plus, 0}, {-1, 2}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_four, 0}, {-1, 2}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_two, 0}, {-1, 1}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_three, 0}, {-1, 0}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_three_plus, 0}, {-1, 0}}, {-1, 0}},
    {type_choice_calls_set_state, 2, {{type_choice_four, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases rtwqyjpqrw.

// Reference cases, generated: set knpgzqyksr, 8 cases. Do not edit by hand.
enum HostSubmitBuffer : int8_t {
    host_submit_event,
    host_submit_dialogue,
    host_submit_okay,
    host_submit_cancel,
    host_submit_name_entry,
    host_submit_password_entry,
    host_submit_types,
    host_submit_novice,
    host_submit_seasoned,
    host_submit_expert,
    host_submit_two,
    host_submit_three,
    host_submit_four,
    host_submit_ends,
    host_submit_name_text,
    host_submit_password_text,
    host_submit_session,
    host_submit_box,
    host_submit_bag,
    host_submit_screen,
    host_submit_message_box
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HostSubmitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HostSubmitCase {
    const char* name{};
    HostSubmitRef dialogue_item{};
    HostSubmitRef event_item{};
    HostSubmitRef event_control{};
    HostSubmitRef dialogue_cancel{};
    HostSubmitRef dialogue_okay{};
    HostSubmitRef dialogue_name_entry{};
    HostSubmitRef dialogue_password_entry{};
    HostSubmitRef dialogue_types{};
    HostSubmitRef dialogue_novice{};
    HostSubmitRef dialogue_seasoned{};
    HostSubmitRef dialogue_expert{};
    HostSubmitRef dialogue_two{};
    HostSubmitRef dialogue_three{};
    HostSubmitRef dialogue_four{};
    HostSubmitRef dialogue_ends{};
    int32_t okay_state{};
    HostSubmitRef name_entry_text{};
    uint32_t name_entry_length{};
    uint32_t name_entry_room{};
    HostSubmitRef password_entry_text{};
    uint32_t password_entry_length{};
    uint32_t password_entry_room{};
    int32_t novice_state{};
    int32_t seasoned_state{};
    int32_t expert_state{};
    int32_t two_state{};
    int32_t three_state{};
    int32_t four_state{};
    int32_t ends_state{};
    uint32_t session_lobby{};
    HostSubmitRef open_screen{};
    HostSubmitRef open_session{};
    /// Index into host_submit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into host_submit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HostSubmitCase host_submit_cases[] = {
    {"open battle",
     {host_submit_dialogue, 0},
     {host_submit_event, 0},
     {host_submit_okay, 0},
     {host_submit_cancel, 0},
     {host_submit_okay, 0},
     {host_submit_name_entry, 0},
     {host_submit_password_entry, 0},
     {host_submit_types, 0},
     {host_submit_novice, 0},
     {host_submit_seasoned, 0},
     {host_submit_expert, 0},
     {host_submit_two, 0},
     {host_submit_three, 0},
     {host_submit_four, 0},
     {host_submit_ends, 0},
     1,
     {host_submit_name_text, 1},
     10u,
     127u,
     {-1, 0},
     0u,
     127u,
     2,
     1,
     2,
     1,
     2,
     2,
     1,
     77u,
     {host_submit_screen, 0},
     {host_submit_session, 0},
     0,
     1,
     0,
     9},
    {"locked battle",
     {host_submit_dialogue, 0},
     {host_submit_event, 0},
     {host_submit_okay, 0},
     {host_submit_cancel, 0},
     {host_submit_okay, 0},
     {host_submit_name_entry, 0},
     {host_submit_password_entry, 0},
     {host_submit_types, 0},
     {host_submit_novice, 0},
     {host_submit_seasoned, 0},
     {host_submit_expert, 0},
     {host_submit_two, 0},
     {host_submit_three, 0},
     {host_submit_four, 0},
     {host_submit_ends, 0},
     1,
     {host_submit_name_text, 1},
     9u,
     127u,
     {host_submit_password_text, 1},
     6u,
     127u,
     1,
     2,
     2,
     2,
     1,
     2,
     2,
     77u,
     {host_submit_screen, 0},
     {host_submit_session, 0},
     1,
     1,
     9,
     9},
    {"fifth race ticked",
     {host_submit_dialogue, 0},
     {host_submit_event, 0},
     {host_submit_okay, 0},
     {host_submit_cancel, 0},
     {host_submit_okay, 0},
     {host_submit_name_entry, 0},
     {host_submit_password_entry, 0},
     {host_submit_types, 0},
     {host_submit_novice, 0},
     {host_submit_seasoned, 0},
     {host_submit_expert, 0},
     {host_submit_two, 0},
     {host_submit_three, 0},
     {host_submit_four, 0},
     {host_submit_ends, 0},
     1,
     {host_submit_name_text, 1},
     9u,
     127u,
     {-1, 0},
     0u,
     127u,
     2,
     2,
     1,
     2,
     2,
     1,
     1,
     77u,
     {host_submit_screen, 0},
     {host_submit_session, 0},
     2,
     1,
     18,
     11},
    {"fifth race unticked",
     {host_submit_dialogue, 0},
     {host_submit_event, 0},
     {host_submit_okay, 0},
     {host_submit_cancel, 0},
     {host_submit_okay, 0},
     {host_submit_name_entry, 0},
     {host_submit_password_entry, 0},
     {host_submit_types, 0},
     {host_submit_novice, 0},
     {host_submit_seasoned, 0},
     {host_submit_expert, 0},
     {host_submit_two, 0},
     {host_submit_three, 0},
     {host_submit_four, 0},
     {host_submit_ends, 0},
     1,
     {host_submit_name_text, 1},
     9u,
     127u,
     {-1, 0},
     0u,
     127u,
     2,
     1,
     2,
     1,
     2,
     2,
     1,
     77u,
     {host_submit_screen, 0},
     {host_submit_session, 0},
     3,
     1,
     29,
     10},
    {"long words",
     {host_submit_dialogue, 0},
     {host_submit_event, 0},
     {host_submit_okay, 0},
     {host_submit_cancel, 0},
     {host_submit_okay, 0},
     {host_submit_name_entry, 0},
     {host_submit_password_entry, 0},
     {host_submit_types, 0},
     {host_submit_novice, 0},
     {host_submit_seasoned, 0},
     {host_submit_expert, 0},
     {host_submit_two, 0},
     {host_submit_three, 0},
     {host_submit_four, 0},
     {host_submit_ends, 0},
     1,
     {host_submit_name_text, 1},
     70u,
     127u,
     {host_submit_password_text, 1},
     70u,
     127u,
     2,
     1,
     2,
     1,
     2,
     2,
     2,
     77u,
     {host_submit_screen, 0},
     {host_submit_session, 0},
     4,
     1,
     39,
     9},
    {"no name",
     {host_submit_dialogue, 0},
     {host_submit_event, 0},
     {host_submit_okay, 0},
     {host_submit_cancel, 0},
     {host_submit_okay, 0},
     {host_submit_name_entry, 0},
     {host_submit_password_entry, 0},
     {host_submit_types, 0},
     {host_submit_novice, 0},
     {host_submit_seasoned, 0},
     {host_submit_expert, 0},
     {host_submit_two, 0},
     {host_submit_three, 0},
     {host_submit_four, 0},
     {host_submit_ends, 0},
     1,
     {-1, 0},
     0u,
     127u,
     {host_submit_password_text, 1},
     1u,
     127u,
     2,
     1,
     2,
     1,
     2,
     2,
     1,
     77u,
     {host_submit_screen, 0},
     {host_submit_session, 0},
     5,
     0,
     48,
     4},
    {"cancel",
     {host_submit_dialogue, 0},
     {host_submit_event, 0},
     {host_submit_cancel, 0},
     {host_submit_cancel, 0},
     {host_submit_okay, 0},
     {host_submit_name_entry, 0},
     {host_submit_password_entry, 0},
     {host_submit_types, 0},
     {host_submit_novice, 0},
     {host_submit_seasoned, 0},
     {host_submit_expert, 0},
     {host_submit_two, 0},
     {host_submit_three, 0},
     {host_submit_four, 0},
     {host_submit_ends, 0},
     1,
     {host_submit_name_text, 1},
     10u,
     127u,
     {-1, 0},
     0u,
     127u,
     2,
     1,
     2,
     1,
     2,
     2,
     1,
     77u,
     {host_submit_screen, 0},
     {host_submit_session, 0},
     5,
     1,
     52,
     0},
    {"okay disabled",
     {host_submit_dialogue, 0},
     {host_submit_event, 0},
     {host_submit_okay, 0},
     {host_submit_cancel, 0},
     {host_submit_okay, 0},
     {host_submit_name_entry, 0},
     {host_submit_password_entry, 0},
     {host_submit_types, 0},
     {host_submit_novice, 0},
     {host_submit_seasoned, 0},
     {host_submit_expert, 0},
     {host_submit_two, 0},
     {host_submit_three, 0},
     {host_submit_four, 0},
     {host_submit_ends, 0},
     0,
     {host_submit_name_text, 1},
     10u,
     127u,
     {-1, 0},
     0u,
     127u,
     2,
     1,
     2,
     1,
     2,
     2,
     1,
     77u,
     {host_submit_screen, 0},
     {host_submit_session, 0},
     6,
     0,
     52,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HostSubmitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HostSubmitChange host_submit_changes[] = {
    {host_submit_dialogue, 23, 0x01},
    {host_submit_dialogue, 23, 0x01},
    {host_submit_dialogue, 23, 0x01},
    {host_submit_dialogue, 23, 0x01},
    {host_submit_dialogue, 23, 0x01},
    {host_submit_dialogue, 23, 0x01},
};

enum HostSubmitCalled : uint8_t {
    host_submit_calls_set_state,
    host_submit_calls_allocate,
    host_submit_calls_show_message,
    host_submit_calls_chosen_type,
    host_submit_calls_make_bag,
    host_submit_calls_put_number,
    host_submit_calls_find_box,
    host_submit_calls_box_ticked,
    host_submit_calls_host_game,
    host_submit_calls_drop_bag
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HostSubmitCall {
    HostSubmitCalled called{};
    uint8_t argument_count{};
    HostSubmitRef arguments[8]{};
    HostSubmitRef result{};
};

inline constexpr HostSubmitCall host_submit_calls[] = {
    {host_submit_calls_set_state, 2, {{host_submit_okay, 0}, {-1, 0}}, {-1, 0}},
    {host_submit_calls_chosen_type, 1, {{host_submit_dialogue, 0}}, {-1, 0}},
    {host_submit_calls_make_bag, 0, {}, {host_submit_bag, 0}},
    {host_submit_calls_put_number, 3, {{host_submit_bag, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {host_submit_calls_put_number, 3, {{host_submit_bag, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {host_submit_calls_put_number, 3, {{host_submit_bag, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {host_submit_calls_find_box, 3, {{host_submit_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {host_submit_calls_host_game,
     8,
     {{-1, 77}, {-1, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {host_submit_bag, 0}, {-3, 0}, {-3, 0}},
     {-1, 0}},
    {host_submit_calls_drop_bag, 1, {{host_submit_bag, 0}}, {-1, 0}},
    {host_submit_calls_set_state, 2, {{host_submit_okay, 0}, {-1, 0}}, {-1, 0}},
    {host_submit_calls_chosen_type, 1, {{host_submit_dialogue, 0}}, {-1, 2}},
    {host_submit_calls_make_bag, 0, {}, {host_submit_bag, 0}},
    {host_submit_calls_put_number, 3, {{host_submit_bag, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {host_submit_calls_put_number, 3, {{host_submit_bag, 0}, {-3, 0}, {-1, 3}}, {-1, 0}},
    {host_submit_calls_put_number, 3, {{host_submit_bag, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {host_submit_calls_find_box, 3, {{host_submit_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {host_submit_calls_host_game,
     8,
     {{-1, 77}, {-1, 2}, {-2, 0}, {-2, 0}, {-1, 0}, {host_submit_bag, 0}, {-3, 0}, {-3, 0}},
     {-1, 0}},
    {host_submit_calls_drop_bag, 1, {{host_submit_bag, 0}}, {-1, 0}},
    {host_submit_calls_set_state, 2, {{host_submit_okay, 0}, {-1, 0}}, {-1, 0}},
    {host_submit_calls_chosen_type, 1, {{host_submit_dialogue, 0}}, {-1, 2}},
    {host_submit_calls_make_bag, 0, {}, {host_submit_bag, 0}},
    {host_submit_calls_put_number, 3, {{host_submit_bag, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {host_submit_calls_put_number, 3, {{host_submit_bag, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {host_submit_calls_put_number, 3, {{host_submit_bag, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {host_submit_calls_find_box,
     3,
     {{host_submit_screen, 0}, {-3, 0}, {-3, 0}},
     {host_submit_box, 0}},
    {host_submit_calls_box_ticked, 1, {{host_submit_box, 0}}, {-1, 1}},
    {host_submit_calls_put_number, 3, {{host_submit_bag, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {host_submit_calls_host_game,
     8,
     {{-1, 77}, {-1, 2}, {-2, 0}, {-1, 0}, {-1, 0}, {host_submit_bag, 0}, {-3, 0}, {-3, 0}},
     {-1, 0}},
    {host_submit_calls_drop_bag, 1, {{host_submit_bag, 0}}, {-1, 0}},
    {host_submit_calls_set_state, 2, {{host_submit_okay, 0}, {-1, 0}}, {-1, 0}},
    {host_submit_calls_chosen_type, 1, {{host_submit_dialogue, 0}}, {-1, 1}},
    {host_submit_calls_make_bag, 0, {}, {host_submit_bag, 0}},
    {host_submit_calls_put_number, 3, {{host_submit_bag, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {host_submit_calls_put_number, 3, {{host_submit_bag, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {host_submit_calls_put_number, 3, {{host_submit_bag, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {host_submit_calls_find_box,
     3,
     {{host_submit_screen, 0}, {-3, 0}, {-3, 0}},
     {host_submit_box, 0}},
    {host_submit_calls_box_ticked, 1, {{host_submit_box, 0}}, {-1, 0}},
    {host_submit_calls_host_game,
     8,
     {{-1, 77}, {-1, 1}, {-2, 0}, {-1, 0}, {-1, 0}, {host_submit_bag, 0}, {-3, 0}, {-3, 0}},
     {-1, 0}},
    {host_submit_calls_drop_bag, 1, {{host_submit_bag, 0}}, {-1, 0}},
    {host_submit_calls_set_state, 2, {{host_submit_okay, 0}, {-1, 0}}, {-1, 0}},
    {host_submit_calls_chosen_type, 1, {{host_submit_dialogue, 0}}, {-1, 4}},
    {host_submit_calls_make_bag, 0, {}, {host_submit_bag, 0}},
    {host_submit_calls_put_number, 3, {{host_submit_bag, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {host_submit_calls_put_number, 3, {{host_submit_bag, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {host_submit_calls_put_number, 3, {{host_submit_bag, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {host_submit_calls_find_box, 3, {{host_submit_screen, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {host_submit_calls_host_game,
     8,
     {{-1, 77}, {-1, 4}, {-2, 0}, {-2, 0}, {-1, 0}, {host_submit_bag, 0}, {-3, 0}, {-3, 0}},
     {-1, 0}},
    {host_submit_calls_drop_bag, 1, {{host_submit_bag, 0}}, {-1, 0}},
    {host_submit_calls_set_state, 2, {{host_submit_okay, 0}, {-1, 0}}, {-1, 0}},
    {host_submit_calls_allocate, 1, {{-1, 135}}, {host_submit_message_box, 0}},
    {host_submit_calls_show_message,
     6,
     {{host_submit_message_box, 0}, {-3, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {host_submit_calls_set_state, 2, {{host_submit_okay, 0}, {-1, 2}}, {-1, 0}},
};
// End of reference cases knpgzqyksr.

// Reference cases, generated: set hkzjknxgpk, 8 cases. Do not edit by hand.
enum MetaSubmitBuffer : int8_t {
    meta_submit_event,
    meta_submit_dialogue,
    meta_submit_okay,
    meta_submit_cancel,
    meta_submit_name_entry,
    meta_submit_password_entry,
    meta_submit_two,
    meta_submit_four,
    meta_submit_name_text,
    meta_submit_password_text,
    meta_submit_session,
    meta_submit_box,
    meta_submit_bag,
    meta_submit_screen,
    meta_submit_message_box
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MetaSubmitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MetaSubmitCase {
    const char* name{};
    MetaSubmitRef dialogue_item{};
    MetaSubmitRef event_item{};
    MetaSubmitRef event_control{};
    MetaSubmitRef dialogue_cancel{};
    MetaSubmitRef dialogue_okay{};
    MetaSubmitRef dialogue_name_entry{};
    MetaSubmitRef dialogue_password_entry{};
    MetaSubmitRef dialogue_two{};
    MetaSubmitRef dialogue_four{};
    int32_t okay_state{};
    MetaSubmitRef name_entry_text{};
    uint32_t name_entry_length{};
    uint32_t name_entry_room{};
    MetaSubmitRef password_entry_text{};
    uint32_t password_entry_length{};
    uint32_t password_entry_room{};
    int32_t two_state{};
    int32_t four_state{};
    uint32_t session_lobby{};
    MetaSubmitRef open_screen{};
    MetaSubmitRef open_session{};
    /// Index into meta_submit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into meta_submit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MetaSubmitCase meta_submit_cases[] = {
    {"two players",
     {meta_submit_dialogue, 0},
     {meta_submit_event, 0},
     {meta_submit_okay, 0},
     {meta_submit_cancel, 0},
     {meta_submit_okay, 0},
     {meta_submit_name_entry, 0},
     {meta_submit_password_entry, 0},
     {meta_submit_two, 0},
     {meta_submit_four, 0},
     1,
     {meta_submit_name_text, 1},
     10u,
     127u,
     {-1, 0},
     0u,
     127u,
     1,
     2,
     77u,
     {meta_submit_screen, 0},
     {meta_submit_session, 0},
     0,
     1,
     0,
     6},
    {"four players, locked",
     {meta_submit_dialogue, 0},
     {meta_submit_event, 0},
     {meta_submit_okay, 0},
     {meta_submit_cancel, 0},
     {meta_submit_okay, 0},
     {meta_submit_name_entry, 0},
     {meta_submit_password_entry, 0},
     {meta_submit_two, 0},
     {meta_submit_four, 0},
     1,
     {meta_submit_name_text, 1},
     9u,
     127u,
     {meta_submit_password_text, 1},
     6u,
     127u,
     2,
     1,
     77u,
     {meta_submit_screen, 0},
     {meta_submit_session, 0},
     1,
     1,
     6,
     6},
    {"fifth race ticked",
     {meta_submit_dialogue, 0},
     {meta_submit_event, 0},
     {meta_submit_okay, 0},
     {meta_submit_cancel, 0},
     {meta_submit_okay, 0},
     {meta_submit_name_entry, 0},
     {meta_submit_password_entry, 0},
     {meta_submit_two, 0},
     {meta_submit_four, 0},
     1,
     {meta_submit_name_text, 1},
     9u,
     127u,
     {-1, 0},
     0u,
     127u,
     2,
     1,
     77u,
     {meta_submit_screen, 0},
     {meta_submit_session, 0},
     2,
     1,
     12,
     8},
    {"fifth race unticked",
     {meta_submit_dialogue, 0},
     {meta_submit_event, 0},
     {meta_submit_okay, 0},
     {meta_submit_cancel, 0},
     {meta_submit_okay, 0},
     {meta_submit_name_entry, 0},
     {meta_submit_password_entry, 0},
     {meta_submit_two, 0},
     {meta_submit_four, 0},
     1,
     {meta_submit_name_text, 1},
     9u,
     127u,
     {-1, 0},
     0u,
     127u,
     1,
     2,
     77u,
     {meta_submit_screen, 0},
     {meta_submit_session, 0},
     3,
     1,
     20,
     7},
    {"long words",
     {meta_submit_dialogue, 0},
     {meta_submit_event, 0},
     {meta_submit_okay, 0},
     {meta_submit_cancel, 0},
     {meta_submit_okay, 0},
     {meta_submit_name_entry, 0},
     {meta_submit_password_entry, 0},
     {meta_submit_two, 0},
     {meta_submit_four, 0},
     1,
     {meta_submit_name_text, 1},
     70u,
     127u,
     {meta_submit_password_text, 1},
     70u,
     127u,
     1,
     2,
     77u,
     {meta_submit_screen, 0},
     {meta_submit_session, 0},
     4,
     1,
     27,
     6},
    {"no name",
     {meta_submit_dialogue, 0},
     {meta_submit_event, 0},
     {meta_submit_okay, 0},
     {meta_submit_cancel, 0},
     {meta_submit_okay, 0},
     {meta_submit_name_entry, 0},
     {meta_submit_password_entry, 0},
     {meta_submit_two, 0},
     {meta_submit_four, 0},
     1,
     {-1, 0},
     0u,
     127u,
     {meta_submit_password_text, 1},
     1u,
     127u,
     1,
     2,
     77u,
     {meta_submit_screen, 0},
     {meta_submit_session, 0},
     5,
     0,
     33,
     4},
    {"cancel",
     {meta_submit_dialogue, 0},
     {meta_submit_event, 0},
     {meta_submit_cancel, 0},
     {meta_submit_cancel, 0},
     {meta_submit_okay, 0},
     {meta_submit_name_entry, 0},
     {meta_submit_password_entry, 0},
     {meta_submit_two, 0},
     {meta_submit_four, 0},
     1,
     {meta_submit_name_text, 1},
     10u,
     127u,
     {-1, 0},
     0u,
     127u,
     1,
     2,
     77u,
     {meta_submit_screen, 0},
     {meta_submit_session, 0},
     5,
     1,
     37,
     0},
    {"okay disabled",
     {meta_submit_dialogue, 0},
     {meta_submit_event, 0},
     {meta_submit_okay, 0},
     {meta_submit_cancel, 0},
     {meta_submit_okay, 0},
     {meta_submit_name_entry, 0},
     {meta_submit_password_entry, 0},
     {meta_submit_two, 0},
     {meta_submit_four, 0},
     0,
     {meta_submit_name_text, 1},
     10u,
     127u,
     {-1, 0},
     0u,
     127u,
     1,
     2,
     77u,
     {meta_submit_screen, 0},
     {meta_submit_session, 0},
     6,
     0,
     37,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MetaSubmitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MetaSubmitChange meta_submit_changes[] = {
    {meta_submit_dialogue, 23, 0x01},
    {meta_submit_dialogue, 23, 0x01},
    {meta_submit_dialogue, 23, 0x01},
    {meta_submit_dialogue, 23, 0x01},
    {meta_submit_dialogue, 23, 0x01},
    {meta_submit_dialogue, 23, 0x01},
};

enum MetaSubmitCalled : uint8_t {
    meta_submit_calls_set_state,
    meta_submit_calls_allocate,
    meta_submit_calls_show_message,
    meta_submit_calls_make_bag,
    meta_submit_calls_put_number,
    meta_submit_calls_find_box,
    meta_submit_calls_box_ticked,
    meta_submit_calls_host_game,
    meta_submit_calls_drop_bag
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MetaSubmitCall {
    MetaSubmitCalled called{};
    uint8_t argument_count{};
    MetaSubmitRef arguments[8]{};
    MetaSubmitRef result{};
};

inline constexpr MetaSubmitCall meta_submit_calls[] = {
    {meta_submit_calls_set_state, 2, {{meta_submit_okay, 0}, {-1, 0}}, {-1, 0}},
    {meta_submit_calls_make_bag, 0, {}, {meta_submit_bag, 0}},
    {meta_submit_calls_put_number, 3, {{meta_submit_bag, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {meta_submit_calls_find_box, 3, {{-1, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {meta_submit_calls_host_game,
     8,
     {{-1, 77}, {-1, 5}, {-2, 0}, {-1, 0}, {-1, 0}, {meta_submit_bag, 0}, {-3, 0}, {-3, 0}},
     {-1, 0}},
    {meta_submit_calls_drop_bag, 1, {{meta_submit_bag, 0}}, {-1, 0}},
    {meta_submit_calls_set_state, 2, {{meta_submit_okay, 0}, {-1, 0}}, {-1, 0}},
    {meta_submit_calls_make_bag, 0, {}, {meta_submit_bag, 0}},
    {meta_submit_calls_put_number, 3, {{meta_submit_bag, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {meta_submit_calls_find_box, 3, {{-1, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {meta_submit_calls_host_game,
     8,
     {{-1, 77}, {-1, 5}, {-2, 0}, {-2, 0}, {-1, 0}, {meta_submit_bag, 0}, {-3, 0}, {-3, 0}},
     {-1, 0}},
    {meta_submit_calls_drop_bag, 1, {{meta_submit_bag, 0}}, {-1, 0}},
    {meta_submit_calls_set_state, 2, {{meta_submit_okay, 0}, {-1, 0}}, {-1, 0}},
    {meta_submit_calls_make_bag, 0, {}, {meta_submit_bag, 0}},
    {meta_submit_calls_put_number, 3, {{meta_submit_bag, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {meta_submit_calls_find_box, 3, {{-1, 0}, {-3, 0}, {-3, 0}}, {meta_submit_box, 0}},
    {meta_submit_calls_box_ticked, 1, {{meta_submit_box, 0}}, {-1, 1}},
    {meta_submit_calls_put_number, 3, {{meta_submit_bag, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {meta_submit_calls_host_game,
     8,
     {{-1, 77}, {-1, 5}, {-2, 0}, {-1, 0}, {-1, 0}, {meta_submit_bag, 0}, {-3, 0}, {-3, 0}},
     {-1, 0}},
    {meta_submit_calls_drop_bag, 1, {{meta_submit_bag, 0}}, {-1, 0}},
    {meta_submit_calls_set_state, 2, {{meta_submit_okay, 0}, {-1, 0}}, {-1, 0}},
    {meta_submit_calls_make_bag, 0, {}, {meta_submit_bag, 0}},
    {meta_submit_calls_put_number, 3, {{meta_submit_bag, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {meta_submit_calls_find_box, 3, {{-1, 0}, {-3, 0}, {-3, 0}}, {meta_submit_box, 0}},
    {meta_submit_calls_box_ticked, 1, {{meta_submit_box, 0}}, {-1, 0}},
    {meta_submit_calls_host_game,
     8,
     {{-1, 77}, {-1, 5}, {-2, 0}, {-1, 0}, {-1, 0}, {meta_submit_bag, 0}, {-3, 0}, {-3, 0}},
     {-1, 0}},
    {meta_submit_calls_drop_bag, 1, {{meta_submit_bag, 0}}, {-1, 0}},
    {meta_submit_calls_set_state, 2, {{meta_submit_okay, 0}, {-1, 0}}, {-1, 0}},
    {meta_submit_calls_make_bag, 0, {}, {meta_submit_bag, 0}},
    {meta_submit_calls_put_number, 3, {{meta_submit_bag, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {meta_submit_calls_find_box, 3, {{-1, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {meta_submit_calls_host_game,
     8,
     {{-1, 77}, {-1, 5}, {-2, 0}, {-2, 0}, {-1, 0}, {meta_submit_bag, 0}, {-3, 0}, {-3, 0}},
     {-1, 0}},
    {meta_submit_calls_drop_bag, 1, {{meta_submit_bag, 0}}, {-1, 0}},
    {meta_submit_calls_set_state, 2, {{meta_submit_okay, 0}, {-1, 0}}, {-1, 0}},
    {meta_submit_calls_allocate, 1, {{-1, 135}}, {meta_submit_message_box, 0}},
    {meta_submit_calls_show_message,
     6,
     {{meta_submit_message_box, 0}, {-3, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {meta_submit_calls_set_state, 2, {{meta_submit_okay, 0}, {-1, 2}}, {-1, 0}},
};
// End of reference cases hkzjknxgpk.

// Reference cases, generated: set ktqmmwjpmg, 5 cases. Do not edit by hand.
enum MetaPlayersBuffer : int8_t { meta_players_dialogue, meta_players_two, meta_players_four };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MetaPlayersRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MetaPlayersCase {
    const char* name{};
    MetaPlayersRef dialogue_item{};
    MetaPlayersRef dialogue_two{};
    MetaPlayersRef dialogue_four{};
    int32_t two_state{};
    int32_t four_state{};
    int32_t result{};
};

inline constexpr MetaPlayersCase meta_players_cases[] = {
    {"two 1, four 2",
     {meta_players_dialogue, 0},
     {meta_players_two, 0},
     {meta_players_four, 0},
     1,
     2,
     2},
    {"two 2, four 1",
     {meta_players_dialogue, 0},
     {meta_players_two, 0},
     {meta_players_four, 0},
     2,
     1,
     4},
    {"two 2, four 2",
     {meta_players_dialogue, 0},
     {meta_players_two, 0},
     {meta_players_four, 0},
     2,
     2,
     1},
    {"two 1, four 0",
     {meta_players_dialogue, 0},
     {meta_players_two, 0},
     {meta_players_four, 0},
     1,
     0,
     2},
    {"two 0, four 1",
     {meta_players_dialogue, 0},
     {meta_players_two, 0},
     {meta_players_four, 0},
     0,
     1,
     4},
};
// End of reference cases ktqmmwjpmg.

/// The calls of one case.
template <typename Call, std::size_t Count, typename Case>
std::vector<Call> calls_of(const Call (&calls)[Count], const Case& c) {
    return {calls + c.first_call, calls + c.first_call + c.call_count};
}

/// A service that keeps the requests it is sent.
struct FakeService {
    BoneyardsService service{};
    std::vector<HostGameRequest> hosted{};
    std::vector<std::string> joined{};
    std::string name{};
    std::string password{};
    /// Players whose profile was asked for, and where the last answer goes.
    std::vector<uint32_t> asked{};
    ProfileCallback answer{};
    void* answer_context{};

    FakeService() {
        service.user = this;
        service.request_profile =
            [](void* user, uint32_t id, ProfileCallback done, LadderCallback, void* context) {
                auto& fake = *static_cast<FakeService*>(user);
                fake.asked.push_back(id);
                fake.answer = done;
                fake.answer_context = context;
                return ServiceResult::pending;
            };
        service.enter_battles = [](void*, uint32_t) { return ServiceResult::pending; };
        service.get_battle = [](void*, uint32_t, const char*) { return ServiceResult::pending; };
        service.join_game = [](void* user, uint32_t area, const char* id, const char* password) {
            static_cast<FakeService*>(user)->joined.push_back(
                std::to_string(area) + " " + id + " " + (password != nullptr ? password : "-")
            );
            return ServiceResult::pending;
        };
        service.host_game = [](void* user, const HostGameRequest* request) {
            auto& fake = *static_cast<FakeService*>(user);
            fake.hosted.push_back(*request);
            fake.name = request->name != nullptr ? request->name : "";
            fake.password = request->password != nullptr ? request->password : "";
            return ServiceResult::pending;
        };
    }
};

void copy_text(char* out, std::size_t size, const std::string& text) {
    std::snprintf(out, size, "%s", text.c_str());
}

Widget& add(Widget& panel, Kind kind, const char* name) {
    auto& control = panel.children.emplace_back();
    control.kind = kind;
    control.name.text = name;
    control.width = control.height = 2;
    control.state = 2;
    control.state_count = 1;
    return control;
}

Widget& named(Widget& panel, std::string_view name) {
    return *std::ranges::find_if(panel.children, [&](const Widget& w) {
        return w.name.text == name;
    });
}

/// The controls of the host dialogue that its choices move, in the installed panel's order.
Widget host_panel() {
    Widget panel;
    panel.children.reserve(32);
    add(panel, Kind::list_box, "GameType").height = 70;
    add(panel, Kind::single_edit, "GameName");
    add(panel, Kind::single_edit, "GamePassword");
    add(panel, Kind::group_box, "PlayerSkillBox");
    for (const char* skill : {"Novice", "Seasoned", "Expert"})
        add(panel, Kind::radio_button, skill);
    add(panel, Kind::group_box, "NumPlayersBox");
    for (const char* players : {"Two", "Three", "Four", "ThreePlus"})
        add(panel, Kind::radio_button, players);
    add(panel, Kind::group_box, "MonarchDeathBox");
    for (const char* death : {"Continues", "Ends"})
        add(panel, Kind::radio_button, death);
    return panel;
}

void check_rows() {
    for (const BattleRowCase& c : battle_row_cases) {
        uint32_t color = kListCaptionColor;
        int64_t icon = -1;
        bool asked = false;
        bool plague = false;
        for (const BattleRowCall& call : calls_of(battle_row_calls, c)) {
            if (call.called == battle_row_calls_caption_colour)
                color = static_cast<uint32_t>(call.arguments[2].offset);
            else if (call.called == battle_row_calls_load_picture)
                icon = call.arguments[2].offset;
            else if (call.called == battle_row_calls_has_plague) {
                asked = true;
                plague = call.result.offset != 0;
            }
        }
        BattleEntry battle{};
        copy_text(battle.name, sizeof battle.name, "Dawn Clash");
        copy_text(battle.host_name, sizeof battle.host_name, "Vex");
        battle.forming = c.row_forming;
        battle.side = c.row_side;
        battle.player_count = c.row_players;
        battle.fifth_race = c.row_creon != 0;
        for (const bool installed : {false, true}) {
            if (asked && installed != plague)
                continue;
            const BattleRowView row = battle_row_view(battle, {c.session_crusades != 0, installed});
            const bool same =
                row.caption == "Dawn Clash" && row.icon == icon && row.caption_color == color;
            OA_CHECK(same);
            if (!same)
                std::fprintf(stderr, "  %s\n", c.name);
        }
    }
}

void check_forming() {
    for (const FormingPanelCase& c : forming_panel_cases) {
        // The lengths of the words set one by one: on-death, the player
        // count when there is one, the host, and the password's word.
        std::vector<int64_t> lengths;
        int64_t required = 0;
        for (const FormingPanelCall& call : calls_of(forming_panel_calls, c)) {
            if (call.called == forming_panel_calls_assign_text)
                lengths.push_back(call.arguments[2].offset);
            else if (call.called == forming_panel_calls_room_text)
                required = call.arguments[1].offset;
        }
        BattleEntry battle{};
        copy_text(battle.name, sizeof battle.name, "Dawn Clash");
        battle.type = c.row_type;
        battle.has_password = c.row_password;
        battle.on_death = c.row_death;
        battle.report_count = c.row_count;
        battle.player_count = c.row_count + 1; // the players it takes are not shown
        copy_text(battle.host_name, sizeof battle.host_name, lengths.back() != 0 ? "Vex" : "");
        battle.scores[0].user_id = 47;
        copy_text(battle.scores[0].name, sizeof battle.scores[0].name, "Vex");
        battle.scores[0].icon = 5;
        battle.scores[1].user_id = 1;
        copy_text(battle.scores[1].name, sizeof battle.scores[1].name, "Mor");
        // The players end with the first place nobody took.
        copy_text(battle.scores[2].name, sizeof battle.scores[2].name, "gone");
        const FormingView view = forming_view(battle);
        OA_CHECK((view.in_game == std::vector<FormingPlayer>{{"Vex", 5}, {"Mor", 0}}));
        OA_CHECK(view.name == "Dawn Clash");
        const std::pair<int32_t, const char*> type_names[] = {
            {0, "For Fun"},
            {1, "Duel"},
            {2, "Winner Takes All"},
            {4, "Clash of Nations"},
            {6, "Crusades Units Testing"},
            {7, "Revised Balance"},
        };
        const char* type_name = "Unknown";
        for (const auto& [type, name] : type_names)
            if (type == c.row_type)
                type_name = name;
        OA_CHECK(view.type == type_name);
        OA_CHECK(static_cast<int64_t>(view.on_death.size()) == lengths.front());
        OA_CHECK(view.players.empty() == (lengths.size() == 2));
        if (lengths.size() == 3) {
            OA_CHECK(static_cast<int64_t>(view.players.size()) == lengths[1]);
            OA_CHECK(view.players == std::to_string(c.row_count));
        }
        OA_CHECK(static_cast<int64_t>(view.host.size()) == lengths.back());
        OA_CHECK(static_cast<int64_t>(view.password.size()) == required);
        // The panel notes a locked battle, whose word shows.
        bool locked = false;
        for (std::size_t n = 0; n < c.change_count; ++n)
            locked = locked || forming_panel_changes[c.first_change + n].value != 0;
        OA_CHECK(view.password == (locked ? "Required" : ""));
    }
    OA_CHECK(std::string(battle_death_name(1)) == "Game Ends");
    OA_CHECK(std::string(battle_death_name(2)) == "Game Continues");
    OA_CHECK(std::string(battle_death_name(3)) == "DeathMatch");
    OA_CHECK(std::string(battle_death_name(0)) == "Unknown");
}

void check_progress() {
    for (const ProgressPanelCase& c : progress_panel_cases) {
        const int reported = std::atoi(std::strstr(c.name, "of ") + 3);
        BattleEntry battle{};
        copy_text(battle.name, sizeof battle.name, "Night War");
        battle.game_time = 45;
        battle.report_count = c.row_players;
        for (int i = 0; i < reported; ++i) {
            screens::BattlePlayer& player = battle.scores[i];
            player.user_id = static_cast<uint32_t>(i + 1);
            copy_text(player.name, sizeof player.name, "Player" + std::to_string(i + 1));
            copy_text(player.kills, sizeof player.kills, std::to_string(7 * i));
            copy_text(player.losses, sizeof player.losses, std::to_string(40 - i));
        }
        const ProgressView view = progress_view(battle);
        OA_CHECK(view.time == "45 Minutes");
        OA_CHECK(view.name == "Night War");
        std::size_t rows = 0;
        for (const ProgressPanelCall& call : calls_of(progress_panel_calls, c)) {
            if (call.called != progress_panel_calls_set_player)
                continue;
            const auto line = static_cast<std::size_t>(call.arguments[1].offset);
            ProgressRowView expected{};
            if (call.arguments[2].buffer != -1)
                expected = {
                    "Player" + std::to_string(line + 1),
                    std::to_string(7 * line),
                    std::to_string(40 - line),
                    -1
                };
            OA_CHECK(view.rows[line] == expected);
            ++rows;
        }
        OA_CHECK(rows == kProgressRows);
    }
    OA_CHECK(game_time_text(0) == "Game Time: Not Available");
    OA_CHECK(game_time_text(1) == "1 Minutes");
}

void check_player_lines() {
    for (const PlayerLineCase& c : player_line_cases) {
        BattleEntry battle{};
        battle.report_count = static_cast<int32_t>(kProgressRows);
        screens::BattlePlayer& player = battle.scores[c.line];
        player.user_id = c.user;
        // A named line notes its user among the eight that start at offset 329.
        bool named = false;
        for (std::size_t n = 0; n < c.change_count; ++n) {
            const PlayerLineChange& change = player_line_changes[c.first_change + n];
            if (change.buffer == player_line_panel && change.offset == 329 + 4 * c.line)
                named = change.value == c.user;
        }
        copy_text(player.name, sizeof player.name, named ? "Vex" : "");
        copy_text(player.kills, sizeof player.kills, "12");
        copy_text(player.losses, sizeof player.losses, "3");
        std::vector<std::string> shown;
        for (const PlayerLineCall& call : calls_of(player_line_calls, c)) {
            if (call.called != player_line_calls_set_text)
                continue;
            const PlayerLineRef& text = call.arguments[1];
            if (text.buffer != player_line_text)
                shown.emplace_back();
            else
                shown.emplace_back(text.offset == 0 ? "Vex" : text.offset == 32 ? "12" : "3");
        }
        const ProgressRowView row = progress_view(battle).rows[c.line];
        OA_CHECK((shown == std::vector<std::string>{row.name, row.kills, row.losses}));
        OA_CHECK(row.rank_frame == -1);
    }
}

void check_rank_pictures() {
    struct Profile {
        char name[8]{};
        int icon{};
        bool has_icon{};
        bool has_name{};
    };

    for (const RankStripCase& c : rank_strip_cases) {
        Profile profile{};
        int crusades = 0;
        OA_CHECK(
            std::sscanf(
                c.name, "crusades %d, %3s, icon %d", &crusades, profile.name, &profile.icon
            ) == 3
        );
        int64_t frame = -1;
        for (const RankStripCall& call : calls_of(rank_strip_calls, c)) {
            if (call.called == rank_strip_calls_load_picture)
                frame = call.arguments[2].offset;
            else if (call.called == rank_strip_calls_read_number)
                profile.has_icon = call.result.offset != 0;
            else if (call.called == rank_strip_calls_read_text)
                profile.has_name = call.result.offset != 0;
        }
        // The row the picture went to: the pictures' slots start at offset 297.
        std::size_t row = kProgressRows;
        for (std::size_t n = 0; n < c.change_count; ++n) {
            const RankStripChange& change = rank_strip_changes[c.first_change + n];
            if (change.buffer == rank_strip_panel && change.offset < 297 + 4 * kProgressRows)
                row = (change.offset - 297) / 4;
        }

        BattleEntry battle{};
        battle.report_count = 2;
        copy_text(battle.scores[0].name, sizeof battle.scores[0].name, "Vex");
        copy_text(battle.scores[1].name, sizeof battle.scores[1].name, "Mor");
        screens::ProfileFields fields{};
        fields.user = &profile;
        fields.get_int = [](void* user, const char* key, int32_t* out) {
            const auto& from = *static_cast<Profile*>(user);
            *out = from.icon;
            return from.has_icon && std::strcmp(key, "ICON") == 0;
        };
        fields.get_string = [](void* user, const char* key, char* out, std::size_t size) {
            const auto& from = *static_cast<Profile*>(user);
            std::snprintf(out, size, "%s", from.name);
            return from.has_name && std::strcmp(key, "LOGINNAME") == 0;
        };
        ProgressView view = progress_view(battle);
        progress_show_rank(view, fields);
        for (std::size_t i = 0; i < kProgressRows; ++i)
            OA_CHECK(view.rows[i].rank_frame == (i == row ? frame : -1));

        const PictureSet pictures = rank_pictures(c.session_crusades != 0);
        OA_CHECK(
            std::string(pictures.name) ==
            (crusades != 0 ? "BYPlayerMetaRankIcons" : "BYPlayerRankIcons")
        );
        OA_CHECK(
            std::string(pictures.file) ==
            (crusades != 0 ? "bymetaplayer\\BYMetaPlayer.tsf" : "png ranks\\BYPlayerRankIcons.tsf")
        );
    }
}

void check_single_list() {
    FakeService fake;
    screens::BattleList list{};
    screens::battle_list_init(&list, &fake.service, {}, battle_list_rules());
    OA_CHECK(list.category_count == 1);
    OA_CHECK(list.row_count == 0);
    // Each type's own name, and none of them a Total Annihilation-only type.
    const std::pair<int32_t, const char*> type_names[] = {
        {0, "For Fun"},
        {1, "Duel"},
        {2, "Winner Takes All"},
        {4, "Clash of Nations"},
        {6, "Crusades Units Testing"},
        {7, "Revised Balance"},
    };
    for (const auto& [type, name] : type_names) {
        OA_CHECK(std::string(battle_rules_name(type)) == name);
        OA_CHECK(std::string(name) != "Galactic War");
        OA_CHECK(std::string(name) != "War Training");
    }
    screens::battle_list_release(&list);
}

/// The shared list under Kingdoms' rules: order, panel swap and removal.
void check_list_panels() {
    FakeService fake;
    screens::BattleList list{};

    struct PanelNotes {
        int panels{};
        std::string gone{};
    } notes;

    int& panels = notes.panels;
    screens::BattleUi ui{};
    ui.user = &notes;
    ui.panels_changed = [](void* user) { ++static_cast<PanelNotes*>(user)->panels; };
    ui.battle_gone = [](void* user, const char* name) {
        static_cast<PanelNotes*>(user)->gone = name != nullptr ? name : "";
    };
    screens::battle_list_init(&list, &fake.service, ui, battle_list_rules());
    BattleListing first{};
    first.game_id = "A-1";
    first.name = "Moved";
    first.type = 4;
    first.forming = 1;
    screens::battle_list_on_battle_listed(&list, 1, &first);
    BattleListing second{};
    second.game_id = "B-2";
    second.name = "Other";
    second.type = 0;
    second.forming = 1;
    screens::battle_list_on_battle_listed(&list, 1, &second);
    screens::battle_list_rebuild_rows(&list);
    OA_CHECK(list.row_count == 2);
    const int32_t shown = screens::battle_list_find(&list, "A-1");
    OA_CHECK(shown != screens::kNoBattle);
    screens::battle_list_hold(&list, screens::BattlePanel::join, shown);
    OA_CHECK(screens::battle_list_panel_shown(&list, screens::BattlePanel::join));
    // Forming to in progress swaps the panel through panels_changed.
    const int before = panels;
    BattleListing started = first;
    started.forming = 0;
    screens::battle_list_on_battle_listed(&list, 1, &started);
    OA_CHECK(panels > before);
    OA_CHECK(screens::battle_list_panel_shown(&list, screens::BattlePanel::scoreboard));
    OA_CHECK(!screens::battle_list_panel_shown(&list, screens::BattlePanel::join));
    // Removal closes the panel through panels_changed.
    const int before_remove = panels;
    BattleListing removed = started;
    removed.change = 1;
    screens::battle_list_on_battle_listed(&list, 1, &removed);
    OA_CHECK(panels > before_remove);
    OA_CHECK(notes.gone == "Moved");
    OA_CHECK(!screens::battle_list_panel_shown(&list, screens::BattlePanel::scoreboard));
    screens::battle_list_release(&list);
}

/// The shared list's order under Kingdoms' rules, from the recorded cases.
void check_list_order() {
    for (const ListOrderCase& c : list_order_cases) {
        // A list always holds battles only, so a control among them is left out.
        std::size_t others = 0;
        bool first = false;
        for (const ListOrderCall& call : calls_of(list_order_calls, c)) {
            if (call.called == list_order_calls_is_battle && call.result.offset != 0)
                others = 2;
            if (call.called == list_order_calls_put_before)
                first = true;
            if (call.called == list_order_calls_put_last)
                others = 2;
        }
        FakeService fake;
        screens::BattleList list{};
        screens::battle_list_init(&list, &fake.service, {}, battle_list_rules());
        const auto report = [&list](const char* id, const char* name, int32_t forming) {
            BattleListing battle{};
            battle.game_id = id;
            battle.name = name;
            battle.type = 4;
            battle.forming = forming;
            screens::battle_list_on_battle_listed(&list, 1, &battle);
        };
        // The moved battle starts at the end it must leave.
        const int32_t before = c.forming == 1 ? 0 : 1;
        if (others != 0 && before == 1) {
            report("other-1", "One", 1);
            report("other-2", "Two", 1);
        }
        report("A-1", "Moved", before);
        if (others != 0 && before == 0) {
            report("other-1", "One", 1);
            report("other-2", "Two", 1);
        }
        report("A-1", "Moved", c.forming);
        screens::battle_list_rebuild_rows(&list);
        OA_CHECK(list.row_count == others + 1);
        const screens::BattleEntry* moved =
            screens::battle_list_entry(&list, list.rows[first ? 0 : list.row_count - 1].battle);
        OA_CHECK(moved != nullptr);
        if (moved != nullptr) {
            OA_CHECK(std::string(moved->name) == "Moved");
            // The row keeps its new state, and its icon shows it.
            int32_t state = 0;
            for (std::size_t n = 0; n < c.change_count; ++n)
                state = list_order_changes[c.first_change + n].value;
            OA_CHECK(state == c.forming);
            OA_CHECK((battle_row_view(*moved, {}).icon == 0) == (state == 1));
        }
        screens::battle_list_release(&list);
    }
}

/// The host panel's four types and the players each allows.
void check_type_choices() {
    const char* type_names[] = {"For Fun", "Duel", "Winner Takes All", "Clash of Nations"};
    for (const TypeChoiceCase& c : type_choice_cases) {
        std::array<int64_t, 3> states{};
        int64_t type = -1;
        for (const TypeChoiceCall& call : calls_of(type_choice_calls, c)) {
            if (call.called == type_choice_calls_chosen_type) {
                type = call.result.offset;
                continue;
            }
            const int8_t control = call.arguments[0].buffer;
            if (control == type_choice_two)
                states[0] = call.arguments[1].offset;
            else if (control == type_choice_three)
                states[1] = call.arguments[1].offset;
            else if (control == type_choice_four)
                states[2] = call.arguments[1].offset;
        }
        FakeService fake;
        screens::GameSetupPanel panel{};
        screens::game_setup_init(&panel, &fake.service, nullptr, nullptr);
        screens::game_setup_use_rules(&panel, &host_rules());
        OA_CHECK(panel.type_count == 4);
        for (std::size_t i = 0; i < 4; ++i)
            OA_CHECK(std::string(panel.types[i].name) == type_names[i]);
        int32_t index = -1;
        for (std::size_t i = 0; i < panel.type_count; ++i)
            if (static_cast<int32_t>(panel.types[i].mode) == type)
                index = static_cast<int32_t>(i);
        OA_CHECK(index >= 0);
        // From another type, so the choice is seen to undo the last one.
        screens::game_setup_select_type(&panel, index == 1 ? 2 : 1);
        screens::game_setup_select_type(&panel, index);
        OA_CHECK(panel.selected_type == index);
        for (std::size_t i = 0; i < states.size(); ++i)
            OA_CHECK(panel.players.members[i].value == states[i]);

        // The dialogue's radio buttons take the same faces. A button the group does not have keeps
        // its own.
        BattleDialogues dialogues;
        dialogues.open(fake.service, 7);
        Widget shown = host_panel();
        dialogues.press(shown, "BattleAction");
        named(shown, "ThreePlus").state = 7;
        dialogues.choose(shown, "GameType", index == 1 ? 2 : 1);
        dialogues.choose(shown, "GameType", index);
        OA_CHECK(dialogues.lists()[1].selected == index);
        const char* buttons[] = {"Two", "Three", "Four"};
        for (std::size_t i = 0; i < states.size(); ++i)
            OA_CHECK(named(shown, buttons[i]).state == states[i]);
        OA_CHECK(named(shown, "ThreePlus").state == 7);
    }
}

/// Host requests from the shared host panel, as the service receives them.
void check_host_requests() {
    const std::string long_name =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQR";
    const std::string long_password =
        "RQPONMLKJIHGFEDCBAZYXWVUTSRQPONMLKJIHGFEDCBAZYXWVUTSRQPONMLKJIHGFEDCBA";
    const std::string words[][2] = {
        {"Dawn Clash", ""},
        {"Night War", "s3same"},
        {"Creon War", ""},
        {"Creon War", ""},
        {long_name, long_password},
        {"", "x"},
        {"Dawn Clash", ""},
        {"Dawn Clash", ""},
    };
    static_assert(std::size(words) == std::size(host_submit_cases));
    for (std::size_t i = 0; i < std::size(host_submit_cases); ++i) {
        const HostSubmitCase& c = host_submit_cases[i];
        OA_CHECK(words[i][0].size() == c.name_entry_length);
        OA_CHECK(words[i][1].size() == c.password_entry_length);
        std::vector<int64_t> numbers;
        int64_t type = 0;
        const HostSubmitCall* host = nullptr;
        bool ticked = false;
        for (std::size_t n = 0; n < c.call_count; ++n) {
            const HostSubmitCall& call = host_submit_calls[c.first_call + n];
            if (call.called == host_submit_calls_chosen_type)
                type = call.result.offset;
            else if (call.called == host_submit_calls_put_number)
                numbers.push_back(call.arguments[2].offset);
            else if (call.called == host_submit_calls_box_ticked)
                ticked = call.result.offset != 0;
            else if (call.called == host_submit_calls_host_game)
                host = &call;
        }
        // Cancelling, and asking for a name first, are the dialogue's.
        if (host == nullptr)
            continue;
        FakeService fake;
        screens::GameSetupPanel panel{};
        screens::game_setup_init(&panel, &fake.service, nullptr, nullptr);
        screens::game_setup_use_rules(&panel, &host_rules());
        panel.area_id = static_cast<uint32_t>(host->arguments[0].offset);
        int32_t index = -1;
        for (std::size_t t = 0; t < panel.type_count; ++t)
            if (static_cast<int32_t>(panel.types[t].mode) == type)
                index = static_cast<int32_t>(t);
        OA_CHECK(index >= 0);
        screens::game_setup_select_type(&panel, index);
        if (c.novice_state == 1)
            screens::radio_select_by_name(&panel.skill, "Novice");
        else if (c.seasoned_state == 1)
            screens::radio_select_by_name(&panel.skill, "Seasoned");
        else if (c.expert_state == 1)
            screens::radio_select_by_name(&panel.skill, "Expert");
        if (c.two_state == 1)
            screens::radio_select_by_name(&panel.players, "2");
        else if (c.three_state == 1)
            screens::radio_select_by_name(&panel.players, "3");
        else if (c.four_state == 1)
            screens::radio_select_by_name(&panel.players, "4");
        screens::radio_select_by_name(
            &panel.commander_death, c.ends_state == 1 ? "Ends" : "Continues"
        );
        panel.fifth_race = ticked;
        // An entry holds 63 characters; the panel's field keeps the bytes.
        std::snprintf(panel.game_name, 64, "%s", words[i][0].c_str());
        std::snprintf(panel.password, 64, "%s", words[i][1].c_str());
        OA_CHECK(screens::game_setup_start(&panel));
        OA_CHECK(fake.hosted.size() == 1);
        if (fake.hosted.empty())
            continue;
        const HostGameRequest& sent = fake.hosted.front();
        OA_CHECK(sent.area_id == host->arguments[0].offset);
        OA_CHECK(sent.game_mode == host->arguments[1].offset);
        OA_CHECK(fake.name == words[i][0].substr(0, 63));
        OA_CHECK((sent.password == nullptr) == (host->arguments[3].buffer == -1));
        OA_CHECK(fake.password == words[i][1].substr(0, 63));
        OA_CHECK(numbers.size() == (ticked ? 4u : 3u));
        OA_CHECK(sent.skill == numbers[0]);
        OA_CHECK(sent.players + 2 == numbers[1]);
        OA_CHECK(sent.commander_death == numbers[2]);
        OA_CHECK(sent.fifth_race == ticked);
    }
}

/// Okay and Cancel over the host dialogue: what is sent, what is told and
/// whether the dialogue closes are the recorded ones.
void check_host_dialogue() {
    for (const HostSubmitCase& c : host_submit_cases) {
        // The screens never press a greyed button.
        if (c.okay_state == 0)
            continue;
        std::vector<int64_t> numbers;
        int64_t type = 0;
        bool ticked = false;
        for (const HostSubmitCall& call : calls_of(host_submit_calls, c)) {
            if (call.called == host_submit_calls_chosen_type)
                type = call.result.offset;
            else if (call.called == host_submit_calls_put_number)
                numbers.push_back(call.arguments[2].offset);
            else if (call.called == host_submit_calls_box_ticked)
                ticked = call.result.offset != 0;
        }
        FakeService fake;
        BattleDialogues dialogues;
        dialogues.open(fake.service, c.session_lobby);
        Widget panel = host_panel();
        dialogues.press(panel, "BattleAction");
        OA_CHECK(dialogues.screen() == "bybattlehostdialogue");
        dialogues.opened(panel, oa::AssetStore(std::filesystem::path(".")));
        named(panel, "GameName").edit_text.text = std::string(c.name_entry_length, 'n');
        named(panel, "GamePassword").edit_text.text = std::string(c.password_entry_length, 'p');
        // The player's choices, in the recorded order of the types' modes.
        const int64_t modes[] = {0, 1, 2, 4};
        dialogues.choose(
            panel, "GameType", static_cast<int32_t>(std::ranges::find(modes, type) - modes)
        );
        const std::pair<int32_t, const char*> choices[] = {
            {c.novice_state, "Novice"},
            {c.seasoned_state, "Seasoned"},
            {c.expert_state, "Expert"},
            {c.two_state, "Two"},
            {c.three_state, "Three"},
            {c.four_state, "Four"},
            {c.ends_state, "Ends"}
        };
        for (const auto& [state, radio] : choices)
            if (state == 1)
                dialogues.press(panel, radio);
        if (c.ends_state != 1)
            dialogues.press(panel, "Continues");
        add(panel, Kind::check_box, "Creon_CB").state = ticked ? 4 : 3;
        dialogues.press(panel, c.event_control.buffer == host_submit_okay ? "Okay" : "Cancel");

        bool hosted = false, told = false, closed = false;
        for (const HostSubmitCall& call : calls_of(host_submit_calls, c)) {
            hosted |= call.called == host_submit_calls_host_game;
            told |= call.called == host_submit_calls_show_message;
        }
        // The dialogue's own flag for closing is its byte 23.
        for (std::size_t n = 0; n < c.change_count; ++n) {
            const HostSubmitChange& change = host_submit_changes[c.first_change + n];
            closed |=
                change.buffer == host_submit_dialogue && change.offset == 23 && change.value != 0;
        }
        OA_CHECK(fake.hosted.size() == (hosted ? 1u : 0u));
        if (hosted && fake.hosted.size() == 1 && numbers.size() >= 3) {
            const HostGameRequest& sent = fake.hosted.front();
            OA_CHECK(sent.game_mode == type && sent.fifth_race == ticked);
            OA_CHECK(sent.skill == numbers[0] && sent.players + 2 == numbers[1]);
            OA_CHECK(sent.commander_death == numbers[2]);
        }
        OA_CHECK(dialogues.take_notice().text.empty() == !told);
        OA_CHECK(dialogues.screen().empty() == closed);
    }
}

/// The window's rows, and the dialogues over it, as battles and players come in.
void check_dialogues() {
    const oa::AssetStore files(std::filesystem::path("."));
    FakeService fake;
    BattleDialogues dialogues;
    dialogues.open(fake.service, 7);
    BattleListing listing{};
    listing.forming = 1;
    for (const auto& [id, name] : {std::pair{"B-1", "Dusk"}, {"A-1", "Dawn Clash"}}) {
        listing.game_id = id;
        listing.name = name;
        dialogues.on_listed(listing);
    }
    listing.game_id = "C-1";
    listing.name = "Night War";
    listing.forming = 0;
    dialogues.on_listed(listing);

    Widget console;
    console.children.reserve(1);
    add(console, Kind::list_box, "BattleList");
    OA_CHECK(dialogues.show_window(console) && !dialogues.show_window(console));
    constexpr int32_t window_colour[] = {50, 50, 50, 150};
    OA_CHECK(
        std::ranges::equal(window_colour, named(console, "BattleList").selected_colour.component)
    );
    OA_CHECK(dialogues.lists().size() == 1 && dialogues.lists()[0].rows.size() == 3);
    for (const int32_t row : {1, 0}) {
        dialogues.choose(console, "BattleList", row);
        OA_CHECK(!dialogues.show_window(console) && dialogues.lists()[0].selected == row);
    }

    // The host dialogue, opened twice: its list is new each time.
    for (const uint32_t revision : {1u, 2u}) {
        Widget host = host_panel();
        dialogues.press(host, "BattleAction");
        dialogues.opened(host, files);
        OA_CHECK(dialogues.lists().size() == 2 && dialogues.lists()[1].revision == revision);
        constexpr int32_t type_colour[] = {190, 175, 90, 100};
        const Widget& types = named(host, "GameType");
        OA_CHECK(std::ranges::equal(type_colour, types.selected_colour.component));
        OA_CHECK(types.height == 75);
        OA_CHECK(named(host, "ThreePlus").width == 0 && named(host, "ThreePlus").state == 0);
        OA_CHECK(named(host, "Seasoned").state == 1 && named(host, "Ends").state == 1);
        OA_CHECK(dialogues.scroll().slider.empty());
        dialogues.dismiss();
    }
    OA_CHECK(dialogues.masked("GamePassword") && dialogues.masked("Password"));
    OA_CHECK(!dialogues.masked("GameName"));

    // A battle that forms: the page changes only with what is told of it.
    dialogues.press_row(console, "BattleList", {.row = 0, .twice = true});
    OA_CHECK(dialogues.screen() == "bybattleformingdialogue");
    OA_CHECK(dialogues.holds("bybattleformingdialogue"));
    OA_CHECK(!dialogues.holds("oa_by_battle_password") && dialogues.holds("bywarconsole"));
    OA_CHECK(dialogues.scroll().slider == "HTMLSlider");
    Widget forming;
    dialogues.opened(forming, files);
    OA_CHECK(!dialogues.refresh(forming, files));
    BattleReport report{};
    report.game_id = "A-1";
    report.user_id = 47;
    report.user_name = "Vex";
    report.message = "";
    dialogues.on_report(report);
    OA_CHECK(dialogues.refresh(forming, files) && !dialogues.refresh(forming, files));
    dialogues.dismiss();
    OA_CHECK(dialogues.screen().empty() && !dialogues.holds("bybattleformingdialogue"));

    // A battle in progress: one rank is asked for at a time, and shows where the panel has a place.
    dialogues.press_row(console, "BattleList", {.row = 2, .twice = true});
    OA_CHECK(dialogues.screen() == "bybattleinprogressdialogue");
    report.game_id = "C-1";
    dialogues.on_report(report);
    report.user_id = 48;
    report.user_name = "Mor";
    dialogues.on_report(report);
    Widget progress;
    add(progress, Kind::static_widget, "Playercolor1");
    add(progress, Kind::button, "Cancel");
    add(progress, Kind::button, "Okay");
    dialogues.opened(progress, files);
    OA_CHECK(std::ranges::none_of(progress.children, [](const Widget& w) {
        return w.name.text == "Cancel";
    }));
    OA_CHECK(named(progress, "Okay").width > 0 && named(progress, "Okay").state == 2);
    OA_CHECK(!dialogues.refresh(progress, files) && !dialogues.refresh(progress, files));
    OA_CHECK(fake.asked == std::vector<uint32_t>{47});
    OA_CHECK(dialogues.pictures().empty());
    const auto answer = [&](const char* name) {
        screens::ProfileFields fields{};
        fields.user = const_cast<char*>(name);
        fields.get_int = [](void*, const char*, int32_t* out) {
            *out = 0;
            return true;
        };
        fields.get_string = [](void* user, const char*, char* out, std::size_t capacity) {
            std::snprintf(out, capacity, "%s", static_cast<const char*>(user));
            return true;
        };
        fake.answer(fake.answer_context, true, &fields);
    };
    if (fake.answer == nullptr)
        return;
    answer("Vex");
    OA_CHECK(dialogues.refresh(progress, files) && dialogues.pictures().size() == 1);
    OA_CHECK((fake.asked == std::vector<uint32_t>{47, 48}));
    answer("Mor");
    OA_CHECK(dialogues.refresh(progress, files) && dialogues.pictures().size() == 1);

    // Each refusal is told, in order.
    LaunchReport launch{};
    for (const int32_t result : {5, 6}) {
        launch.result = result;
        dialogues.on_launch(launch);
    }
    OA_CHECK(dialogues.take_notice().text == "Wrong password for game");
    OA_CHECK(dialogues.take_notice().text == "Game is full");
    OA_CHECK(dialogues.take_notice().text.empty());
}

/// A battle the locator found in another area: shown, or joined at once.
void check_found_battle() {
    FakeService fake;
    BattleDialogues dialogues;
    GameLocateReport found{};
    found.area_id = 9;
    copy_text(found.game_id, sizeof found.game_id, "F-1");
    copy_text(found.name, sizeof found.name, "Ford Skirmish");
    found.type = 1;
    found.forming = true;
    dialogues.view(found, true);
    OA_CHECK(dialogues.screen().empty() && fake.joined.empty());

    dialogues.open(fake.service, 7);
    dialogues.view(found, false);
    OA_CHECK(dialogues.screen() == "bybattleformingdialogue");
    OA_CHECK(dialogues.lists()[0].rows.empty());
    Widget panel;
    dialogues.press(panel, "Okay");
    OA_CHECK(dialogues.screen().empty() && fake.joined == std::vector<std::string>{"9 F-1 -"});
    dialogues.view(found, true);
    OA_CHECK(dialogues.screen().empty() && fake.joined.size() == 2);

    // Asked for by the menu, the password stands alone; by the page's button, on the page.
    found.pass_required = true;
    add(panel, Kind::single_edit, "Password").edit_text.text = "oak";
    dialogues.view(found, true);
    OA_CHECK(dialogues.screen() == "oa_by_battle_password");
    dialogues.dismiss();
    OA_CHECK(dialogues.screen().empty() && fake.joined.size() == 2);
    dialogues.view(found, true);
    dialogues.press(panel, "Ok");
    OA_CHECK(dialogues.screen().empty() && fake.joined.back() == "9 F-1 oak");
    dialogues.view(found, false);
    OA_CHECK(dialogues.screen() == "bybattleformingdialogue");
    dialogues.press(panel, "Okay");
    OA_CHECK(dialogues.screen() == "oa_by_battle_password");
    dialogues.dismiss();
    OA_CHECK(dialogues.screen() == "bybattleformingdialogue");

    // One in progress is watched, however it was asked for.
    found.forming = false;
    copy_text(found.game_id, sizeof found.game_id, "F-2");
    dialogues.view(found, true);
    OA_CHECK(dialogues.screen() == "bybattleinprogressdialogue" && fake.joined.size() == 3);
}

/// The Crusades' host dialogue, whose choices are two or four players.
Widget meta_host_panel() {
    Widget panel;
    panel.children.reserve(16);
    add(panel, Kind::single_edit, "GameName");
    add(panel, Kind::single_edit, "GamePassword");
    add(panel, Kind::group_box, "NumPlayersBox");
    for (const char* players : {"Two", "Four"})
        add(panel, Kind::radio_button, players);
    add(panel, Kind::check_box, "PersistantUnits").width = 20;
    add(panel, Kind::static_widget, "StaticX").width = 20;
    return panel;
}

/// Okay and Cancel over the Crusades' host dialogue, by the recorded cases.
void check_meta_host_dialogue() {
    const oa::AssetStore files(std::filesystem::path("."));
    for (const MetaSubmitCase& c : meta_submit_cases) {
        // The screens never press a greyed button.
        if (c.okay_state == 0)
            continue;
        std::vector<int64_t> numbers;
        bool ticked = false, told = false;
        const MetaSubmitCall* host = nullptr;
        const auto calls = calls_of(meta_submit_calls, c);
        for (const MetaSubmitCall& call : calls) {
            if (call.called == meta_submit_calls_put_number)
                numbers.push_back(call.arguments[2].offset);
            else if (call.called == meta_submit_calls_box_ticked)
                ticked = call.result.offset != 0;
            else if (call.called == meta_submit_calls_host_game)
                host = &call;
            told |= call.called == meta_submit_calls_show_message;
        }
        // The one byte a call changes in the dialogue marks it as done.
        const bool closed = std::ranges::any_of(
            std::span(meta_submit_changes).subspan(c.first_change, c.change_count),
            [](const MetaSubmitChange& change) {
                return change.buffer == meta_submit_dialogue && change.value == 1;
            }
        );
        FakeService fake;
        BattleDialogues dialogues;
        dialogues.open(fake.service, c.session_lobby);
        dialogues.set_crusades(true);
        Widget panel = meta_host_panel();
        dialogues.press(panel, "BattleAction");
        OA_CHECK(dialogues.screen() == "bymetabattlehostdialogue");
        OA_CHECK(dialogues.holds("bymetabattlehostdialogue"));
        OA_CHECK(!dialogues.holds("bybattlehostdialogue"));
        dialogues.opened(panel, files);
        OA_CHECK(named(panel, "PersistantUnits").width == 0);
        OA_CHECK(named(panel, "StaticX").width == 0);
        // There is no list of types to choose from.
        OA_CHECK(dialogues.lists().size() == 1);
        OA_CHECK(named(panel, "Two").state == 1 && named(panel, "Four").state == 2);
        named(panel, "GameName").edit_text.text = std::string(c.name_entry_length, 'n');
        named(panel, "GamePassword").edit_text.text = std::string(c.password_entry_length, 'p');
        if (c.four_state == 1)
            dialogues.press(panel, "Four");
        add(panel, Kind::check_box, "Creon_CB").state = ticked ? 4 : 3;
        dialogues.press(panel, c.event_control.buffer == meta_submit_okay ? "Okay" : "Cancel");
        OA_CHECK(fake.hosted.size() == (host != nullptr ? 1u : 0u));
        OA_CHECK(dialogues.take_notice().text.empty() == !told);
        OA_CHECK(dialogues.screen().empty() == closed);
        if (host == nullptr || fake.hosted.empty())
            continue;
        const HostGameRequest& sent = fake.hosted.front();
        OA_CHECK(sent.area_id == host->arguments[0].offset);
        OA_CHECK(sent.game_mode == host->arguments[1].offset);
        OA_CHECK((sent.password == nullptr) == (host->arguments[3].buffer == -1));
        // The players, and the fifth race when it is ticked, are all it names.
        OA_CHECK(sent.players_only && numbers.size() == (ticked ? 2u : 1u));
        OA_CHECK(sent.players + 2 == numbers[0]);
        OA_CHECK(sent.fifth_race == ticked);
    }
    // Out of the Crusades the host dialogue is the War Room's.
    FakeService fake;
    BattleDialogues dialogues;
    dialogues.open(fake.service, 7);
    Widget panel = host_panel();
    dialogues.press(panel, "BattleAction");
    OA_CHECK(dialogues.screen() == "bybattlehostdialogue");
    OA_CHECK(!dialogues.holds("bymetabattlehostdialogue"));
}

/// The number of players each choice of the Crusades' dialogue asks for.
void check_meta_players() {
    for (const MetaPlayersCase& c : meta_players_cases) {
        FakeService fake;
        screens::GameSetupPanel panel{};
        screens::game_setup_init(&panel, &fake.service, nullptr, nullptr);
        screens::game_setup_use_rules(&panel, &meta_host_rules());
        screens::game_setup_select_type(&panel, 0);
        OA_CHECK(panel.players.count == 2);
        // A chosen button has state 1; the dialogue always has one chosen.
        if (c.two_state != 1 && c.four_state != 1)
            continue;
        screens::radio_select_by_name(&panel.players, c.two_state == 1 ? "2" : "4");
        std::snprintf(panel.game_name, sizeof panel.game_name, "Night War");
        OA_CHECK(screens::game_setup_start(&panel));
        OA_CHECK(fake.hosted.size() == 1 && fake.hosted.front().players + 2 == c.result);
    }
}

/// A forming battle has a page of its own in the Darien Crusades.
void check_forming_pages() {
    namespace profile = oa::boneyards::kingdoms_ui_screens_by_profile;
    const std::filesystem::path root = oa::test::make_scratch_directory("oa-by-battles-pages");
    const auto templates = root / "Boneyards" / "Templates";
    std::filesystem::create_directories(templates);
    std::ofstream(templates / "gameform.htm") << "<BODY>Battle <$NUM_PLAYERS|2$></BODY>";
    std::ofstream(templates / "MGgameform.htm") << "<BODY><$GAME_FORMING_NAME|none$></BODY>";
    const oa::AssetStore files(root);
    const auto samples = [](const auto& page) {
        const auto pictures = page.pictures();
        OA_CHECK(pictures.size() == 2);
        return pictures.empty()
                   ? std::vector<uint16_t>{}
                   : std::vector<uint16_t>(pictures[0].samples.begin(), pictures[0].samples.end());
    };
    const auto looks = [&](const char* file) {
        profile::ProfilePage page(file);
        page.set_font_folder(OA_FONTS_DIR);
        page.load(files, {{"GAME_FORMING_NAME", "Ford Skirmish"}});
        return samples(page);
    };
    const auto plain = looks("Boneyards/Templates/gameform.htm");
    const auto crusade = looks("Boneyards/Templates/MGgameform.htm");
    OA_CHECK(plain != crusade);

    FakeService fake;
    BattleDialogues dialogues;
    dialogues.set_font_folder(OA_FONTS_DIR);
    dialogues.open(fake.service, 7);
    GameLocateReport found{};
    found.area_id = 7;
    copy_text(found.game_id, sizeof found.game_id, "F-1");
    copy_text(found.name, sizeof found.name, "Ford Skirmish");
    found.forming = true;
    for (const bool crusades : {false, true, false}) {
        dialogues.set_crusades(crusades);
        dialogues.view(found, false);
        Widget panel;
        dialogues.opened(panel, files);
        OA_CHECK(samples(dialogues) == (crusades ? crusade : plain));
        dialogues.dismiss();
    }
    std::error_code ignored;
    std::filesystem::remove_all(root, ignored);
}

void check_words() {
    OA_CHECK(launch_refusal_text(0, false) == nullptr);
    OA_CHECK(std::string(launch_refusal_text(-1, false)) == "INTERNAL:  Unknown failure");
    const std::pair<int32_t, const char*> refusals[] = {
        {1, "User already in game"},
        {2, "INTERNAL:  bad area id or user in incorrect area"},
        {3, "INTERNAL:  failed to create the game info structure or add it to the gaem dictionary"},
        {4, "INTERNAL:  some options specified by the user did not match the requested game type"},
        {5, "Wrong password for game"},
        {6, "Game is full"},
        {7,
         "INTERNAL:  the player is not the correct type to start/join the requested type of game "
         "in that battle area"},
        {8, "INTERNAL:  Unknown failure"},
        {1001,
         "You can not join this game. It already contains too many crusaders of your allegiance."},
    };
    for (const auto& [result, text] : refusals)
        OA_CHECK(std::string(launch_refusal_text(result, false)) == text);
    OA_CHECK(
        std::string(launch_refusal_text(7, true)) ==
        "You can not join this battle. Terror vs. Terror and Honor vs. Honor battles are not "
        "allowed."
    );
}

} // namespace

int main() {
    check_rows();
    check_forming();
    check_progress();
    check_player_lines();
    check_rank_pictures();
    check_single_list();
    check_list_panels();
    check_list_order();
    check_type_choices();
    check_host_requests();
    check_host_dialogue();
    check_meta_host_dialogue();
    check_meta_players();
    check_dialogues();
    check_found_battle();
    check_forming_pages();
    check_words();
    return oa::test::check_exit_status();
}
