// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat names, roster reset and the ten saved controller accounts.
#include "oa/kingdoms/netgame/lobby.hpp"

#include "oa/kingdoms/core/net.h"
#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <span>
#include <string>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame::lobby;
namespace bank = oa::data::save_bank;

// Reference cases, generated: set vpzmkjqghj, 6 cases. Do not edit by hand.
enum ControllersBuffer : int8_t {
    controllers_game,
    controllers_info,
    controllers_mode,
    controllers_settings,
    controllers_side,
    controllers_label
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ControllersRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ControllersCase {
    const char* name{};
    ControllersRef bank{};
    ControllersRef game_mission{};
    uint32_t mode_value{};
    uint8_t settings_slot{};
    int32_t settings_controller{};
    uint8_t settings_has_name{};
    uint8_t settings_has_side{};
    uint8_t side_text[16]{};
    uint8_t label_text[20]{};
    ControllersRef match_state{};
    ControllersRef copy_slot{};
    /// Index into controllers_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into controllers_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ControllersCase controllers_cases[] = {
    {"name wins",
     {controllers_settings, 0},
     {controllers_mode, 0},
     2u,
     9u,
     2,
     1u,
     1u,
     {66u, 108u, 117u, 101u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u,
      75u, 76u, 77u, 78u, 79u, 80u, 0u,  0u,  0u,  0u},
     {controllers_game, 0},
     {-1, 196864},
     0,
     35,
     0,
     19},
    {"side wins",
     {controllers_settings, 0},
     {controllers_mode, 0},
     2u,
     0u,
     258,
     0u,
     1u,
     {71u, 114u, 101u, 101u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {controllers_game, 0},
     {-1, 196864},
     35,
     25,
     19,
     19},
    {"default name",
     {controllers_settings, 0},
     {controllers_mode, 0},
     2u,
     5u,
     2,
     0u,
     0u,
     {65u, 73u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {controllers_game, 0},
     {-1, 196864},
     60,
     22,
     38,
     19},
    {"other kind",
     {controllers_settings, 0},
     {controllers_mode, 0},
     1u,
     2u,
     2,
     0u,
     0u,
     {65u, 73u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {controllers_game, 0},
     {-1, 196864},
     82,
     19,
     57,
     16},
    {"no computer",
     {controllers_settings, 0},
     {controllers_mode, 0},
     2u,
     7u,
     1,
     0u,
     0u,
     {65u, 73u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {controllers_game, 0},
     {-1, 196864},
     101,
     19,
     73,
     16},
    {"empty name",
     {controllers_settings, 0},
     {controllers_mode, 0},
     2u,
     3u,
     2,
     1u,
     1u,
     {82u, 117u, 98u, 121u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {controllers_game, 0},
     {-1, 196864},
     120,
     20,
     89,
     19},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ControllersChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ControllersChange controllers_changes[] = {
    {controllers_game, 9454, 0x03},  {controllers_game, 9726, 0x00},
    {controllers_game, 9998, 0x00},  {controllers_game, 10270, 0x00},
    {controllers_game, 10542, 0x00}, {controllers_game, 10814, 0x00},
    {controllers_game, 11086, 0x00}, {controllers_game, 11358, 0x00},
    {controllers_game, 11630, 0x00}, {controllers_game, 11752, 0x41},
    {controllers_game, 11753, 0x42}, {controllers_game, 11754, 0x43},
    {controllers_game, 11755, 0x44}, {controllers_game, 11756, 0x45},
    {controllers_game, 11757, 0x46}, {controllers_game, 11758, 0x47},
    {controllers_game, 11759, 0x48}, {controllers_game, 11760, 0x49},
    {controllers_game, 11761, 0x4a}, {controllers_game, 11762, 0x4b},
    {controllers_game, 11763, 0x4c}, {controllers_game, 11764, 0x4d},
    {controllers_game, 11765, 0x4e}, {controllers_game, 11766, 0x4f},
    {controllers_game, 11767, 0x00}, {controllers_game, 11902, 0x02},
    {controllers_info, 288, 0x00},   {controllers_info, 444, 0x00},
    {controllers_info, 600, 0x00},   {controllers_info, 756, 0x00},
    {controllers_info, 912, 0x00},   {controllers_info, 1068, 0x00},
    {controllers_info, 1224, 0x00},  {controllers_info, 1380, 0x00},
    {controllers_info, 1536, 0x02},  {controllers_game, 9304, 0x47},
    {controllers_game, 9305, 0x72},  {controllers_game, 9306, 0x65},
    {controllers_game, 9307, 0x65},  {controllers_game, 9308, 0x6e},
    {controllers_game, 9309, 0x00},  {controllers_game, 9454, 0x02},
    {controllers_game, 9726, 0x03},  {controllers_game, 9998, 0x00},
    {controllers_game, 10270, 0x00}, {controllers_game, 10542, 0x00},
    {controllers_game, 10814, 0x00}, {controllers_game, 11086, 0x00},
    {controllers_game, 11358, 0x00}, {controllers_game, 11630, 0x00},
    {controllers_game, 11902, 0x00}, {controllers_info, 132, 0x02},
    {controllers_info, 444, 0x00},   {controllers_info, 600, 0x00},
    {controllers_info, 756, 0x00},   {controllers_info, 912, 0x00},
    {controllers_info, 1068, 0x00},  {controllers_info, 1224, 0x00},
    {controllers_info, 1380, 0x00},  {controllers_info, 1536, 0x00},
    {controllers_game, 9454, 0x00},  {controllers_game, 9726, 0x00},
    {controllers_game, 9998, 0x00},  {controllers_game, 10270, 0x00},
    {controllers_game, 10542, 0x00}, {controllers_game, 10664, 0x41},
    {controllers_game, 10665, 0x49}, {controllers_game, 10666, 0x00},
    {controllers_game, 10814, 0x02}, {controllers_game, 11086, 0x03},
    {controllers_game, 11358, 0x00}, {controllers_game, 11630, 0x00},
    {controllers_game, 11902, 0x00}, {controllers_info, 132, 0x00},
    {controllers_info, 288, 0x00},   {controllers_info, 444, 0x00},
    {controllers_info, 600, 0x00},   {controllers_info, 756, 0x00},
    {controllers_info, 912, 0x02},   {controllers_info, 1224, 0x00},
    {controllers_info, 1380, 0x00},  {controllers_info, 1536, 0x00},
    {controllers_game, 9454, 0x00},  {controllers_game, 9726, 0x00},
    {controllers_game, 9998, 0x02},  {controllers_game, 10270, 0x03},
    {controllers_game, 10542, 0x00}, {controllers_game, 10814, 0x00},
    {controllers_game, 11086, 0x00}, {controllers_game, 11358, 0x00},
    {controllers_game, 11630, 0x00}, {controllers_game, 11902, 0x00},
    {controllers_info, 132, 0x00},   {controllers_info, 288, 0x00},
    {controllers_info, 444, 0x02},   {controllers_info, 756, 0x00},
    {controllers_info, 912, 0x00},   {controllers_info, 1068, 0x00},
    {controllers_info, 1224, 0x00},  {controllers_info, 1380, 0x00},
    {controllers_info, 1536, 0x00},  {controllers_game, 9454, 0x00},
    {controllers_game, 9726, 0x00},  {controllers_game, 9998, 0x00},
    {controllers_game, 10270, 0x00}, {controllers_game, 10542, 0x00},
    {controllers_game, 10814, 0x00}, {controllers_game, 11086, 0x00},
    {controllers_game, 11358, 0x01}, {controllers_game, 11630, 0x03},
    {controllers_game, 11902, 0x00}, {controllers_info, 132, 0x00},
    {controllers_info, 288, 0x00},   {controllers_info, 444, 0x00},
    {controllers_info, 600, 0x00},   {controllers_info, 756, 0x00},
    {controllers_info, 912, 0x00},   {controllers_info, 1068, 0x00},
    {controllers_info, 1224, 0x01},  {controllers_info, 1536, 0x00},
    {controllers_game, 9454, 0x00},  {controllers_game, 9726, 0x00},
    {controllers_game, 9998, 0x00},  {controllers_game, 10120, 0x00},
    {controllers_game, 10270, 0x02}, {controllers_game, 10542, 0x03},
    {controllers_game, 10814, 0x00}, {controllers_game, 11086, 0x00},
    {controllers_game, 11358, 0x00}, {controllers_game, 11630, 0x00},
    {controllers_game, 11902, 0x00}, {controllers_info, 132, 0x00},
    {controllers_info, 288, 0x00},   {controllers_info, 444, 0x00},
    {controllers_info, 600, 0x02},   {controllers_info, 912, 0x00},
    {controllers_info, 1068, 0x00},  {controllers_info, 1224, 0x00},
    {controllers_info, 1380, 0x00},  {controllers_info, 1536, 0x00},
};

enum ControllersCalled : uint8_t {
    controllers_calls_open_account,
    controllers_calls_controller,
    controllers_calls_kind,
    controllers_calls_read_text,
    controllers_calls_copy
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ControllersCall {
    ControllersCalled called{};
    uint8_t argument_count{};
    ControllersRef arguments[3]{};
    ControllersRef result{};
};

inline constexpr ControllersCall controllers_calls[] = {
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 1}},
    {controllers_calls_controller, 3, {{controllers_settings, 0}, {-3, 0}, {-1, 0}}, {-1, 3}},
    {controllers_calls_kind, 1, {{controllers_mode, 0}}, {-1, 2}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 1}},
    {controllers_calls_controller, 3, {{controllers_settings, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {controllers_calls_kind, 1, {{controllers_mode, 0}}, {-1, 2}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 1}},
    {controllers_calls_controller, 3, {{controllers_settings, 0}, {-3, 0}, {-1, 0}}, {-1, 2}},
    {controllers_calls_kind, 1, {{controllers_mode, 0}}, {-1, 2}},
    {controllers_calls_read_text,
     3,
     {{controllers_settings, 0}, {-3, 0}, {-3, 0}},
     {controllers_side, 0}},
    {controllers_calls_read_text,
     3,
     {{controllers_settings, 0}, {-3, 0}, {controllers_side, 0}},
     {controllers_label, 0}},
    {controllers_calls_copy,
     3,
     {{controllers_game, 11752}, {controllers_label, 0}, {-1, 16}},
     {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 1}},
    {controllers_calls_controller, 3, {{controllers_settings, 0}, {-3, 0}, {-1, 0}}, {-1, 258}},
    {controllers_calls_kind, 1, {{controllers_mode, 0}}, {-1, 2}},
    {controllers_calls_read_text,
     3,
     {{controllers_settings, 0}, {-3, 0}, {-3, 0}},
     {controllers_side, 0}},
    {controllers_calls_read_text,
     3,
     {{controllers_settings, 0}, {-3, 0}, {controllers_side, 0}},
     {controllers_side, 0}},
    {controllers_calls_copy,
     3,
     {{controllers_game, 9304}, {controllers_side, 0}, {-1, 16}},
     {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 1}},
    {controllers_calls_controller, 3, {{controllers_settings, 0}, {-3, 0}, {-1, 0}}, {-1, 3}},
    {controllers_calls_kind, 1, {{controllers_mode, 0}}, {-1, 2}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 1}},
    {controllers_calls_controller, 3, {{controllers_settings, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {controllers_calls_kind, 1, {{controllers_mode, 0}}, {-1, 2}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 1}},
    {controllers_calls_controller, 3, {{controllers_settings, 0}, {-3, 0}, {-1, 0}}, {-1, 2}},
    {controllers_calls_kind, 1, {{controllers_mode, 0}}, {-1, 2}},
    {controllers_calls_read_text,
     3,
     {{controllers_settings, 0}, {-3, 0}, {-3, 0}},
     {controllers_side, 0}},
    {controllers_calls_read_text,
     3,
     {{controllers_settings, 0}, {-3, 0}, {controllers_side, 0}},
     {controllers_side, 0}},
    {controllers_calls_copy,
     3,
     {{controllers_game, 10664}, {controllers_side, 0}, {-1, 16}},
     {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 1}},
    {controllers_calls_controller, 3, {{controllers_settings, 0}, {-3, 0}, {-1, 0}}, {-1, 3}},
    {controllers_calls_kind, 1, {{controllers_mode, 0}}, {-1, 2}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 1}},
    {controllers_calls_controller, 3, {{controllers_settings, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {controllers_calls_kind, 1, {{controllers_mode, 0}}, {-1, 2}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 1}},
    {controllers_calls_controller, 3, {{controllers_settings, 0}, {-3, 0}, {-1, 0}}, {-1, 2}},
    {controllers_calls_kind, 1, {{controllers_mode, 0}}, {-1, 1}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 1}},
    {controllers_calls_controller, 3, {{controllers_settings, 0}, {-3, 0}, {-1, 0}}, {-1, 3}},
    {controllers_calls_kind, 1, {{controllers_mode, 0}}, {-1, 1}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 1}},
    {controllers_calls_controller, 3, {{controllers_settings, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {controllers_calls_kind, 1, {{controllers_mode, 0}}, {-1, 1}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 1}},
    {controllers_calls_controller, 3, {{controllers_settings, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {controllers_calls_kind, 1, {{controllers_mode, 0}}, {-1, 2}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 1}},
    {controllers_calls_controller, 3, {{controllers_settings, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {controllers_calls_kind, 1, {{controllers_mode, 0}}, {-1, 2}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 1}},
    {controllers_calls_controller, 3, {{controllers_settings, 0}, {-3, 0}, {-1, 0}}, {-1, 3}},
    {controllers_calls_kind, 1, {{controllers_mode, 0}}, {-1, 2}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 1}},
    {controllers_calls_controller, 3, {{controllers_settings, 0}, {-3, 0}, {-1, 0}}, {-1, 2}},
    {controllers_calls_kind, 1, {{controllers_mode, 0}}, {-1, 2}},
    {controllers_calls_read_text,
     3,
     {{controllers_settings, 0}, {-3, 0}, {-3, 0}},
     {controllers_side, 0}},
    {controllers_calls_read_text,
     3,
     {{controllers_settings, 0}, {-3, 0}, {controllers_side, 0}},
     {controllers_label, 0}},
    {controllers_calls_copy,
     3,
     {{controllers_game, 10120}, {controllers_label, 0}, {-1, 16}},
     {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 1}},
    {controllers_calls_controller, 3, {{controllers_settings, 0}, {-3, 0}, {-1, 0}}, {-1, 3}},
    {controllers_calls_kind, 1, {{controllers_mode, 0}}, {-1, 2}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 1}},
    {controllers_calls_controller, 3, {{controllers_settings, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {controllers_calls_kind, 1, {{controllers_mode, 0}}, {-1, 2}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
    {controllers_calls_open_account, 2, {{controllers_settings, 0}, {-2, 0}}, {-1, 0}},
};

// End of reference cases vpzmkjqghj.
// Reference cases, generated: set sywtvqkqwk, 19 cases. Do not edit by hand.
enum NamedBuffer : int8_t { named_game, named_info, named_mode, named_source };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NamedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NamedCase {
    const char* name{};
    uint8_t slot{};
    int8_t controller{};
    int8_t side{};
    NamedRef given{};
    uint32_t game_script{};
    NamedRef game_mission{};
    uint32_t mode_value{};
    uint8_t source_text[48]{};
    NamedRef match_state{};
    NamedRef copy_slot{};
    NamedRef profile{};
    /// Index into named_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into named_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr NamedCase named_cases[] = {
    {"spare seat",
     10u,
     0,
     -1,
     {-1, 0},
     0u,
     {named_mode, 0},
     1u,
     {72u, 111u, 117u, 115u, 101u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {named_game, 0},
     {-1, 196864},
     {-1, 0},
     0,
     110,
     0,
     2},
    {"profile",
     9u,
     1,
     0,
     {-1, 0},
     0u,
     {named_mode, 0},
     1u,
     {80u, 105u, 108u, 111u, 116u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {named_game, 0},
     {-1, 196864},
     {named_source, 0},
     110,
     143,
     2,
     3},
    {"no profile",
     0u,
     1,
     -1,
     {-1, 0},
     0u,
     {named_mode, 0},
     1u,
     {74u, 111u, 117u, 101u, 117u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {named_game, 0},
     {-1, 196864},
     {-1, 0},
     253,
     42,
     5,
     3},
    {"full profile",
     5u,
     1,
     3,
     {-1, 0},
     0u,
     {named_mode, 0},
     1u,
     {97u,  98u,  99u,  100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u,
      109u, 110u, 111u, 112u, 113u, 114u, 115u, 116u, 117u, 118u, 119u, 120u,
      121u, 122u, 48u,  49u,  50u,  51u,  52u,  53u,  54u,  55u,  56u,  57u,
      0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u},
     {named_game, 0},
     {-1, 196864},
     {named_source, 0},
     295,
     46,
     8,
     3},
    {"localized player",
     2u,
     1,
     1,
     {-1, 0},
     1u,
     {named_mode, 0},
     2u,
     {74u, 111u, 117u, 101u, 117u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {named_game, 0},
     {-1, 196864},
     {-1, 0},
     341,
     21,
     11,
     5},
    {"long localized",
     9u,
     1,
     2,
     {-1, 0},
     0u,
     {named_mode, 0},
     2u,
     {65u,  32u,  118u, 101u, 114u, 121u, 32u,  108u, 111u, 110u, 103u, 32u, 112u, 108u, 97u, 121u,
      101u, 114u, 32u,  110u, 97u,  109u, 101u, 0u,   0u,   0u,   0u,   0u,  0u,   0u,   0u,  0u,
      0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,  0u,   0u,   0u,  0u},
     {named_game, 0},
     {-1, 196864},
     {-1, 0},
     362,
     135,
     16,
     5},
    {"supplied name",
     3u,
     2,
     4,
     {named_source, 0},
     1u,
     {named_mode, 0},
     1u,
     {65u,  66u,  67u,  68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 109u,
      111u, 114u, 101u, 0u,  0u,  0u,  0u,  0u,  0u,  0u,  0u,  0u,  0u,  0u,  0u,  0u,
      0u,   0u,   0u,   0u,  0u,  0u,  0u,  0u,  0u,  0u,  0u,  0u,  0u,  0u,  0u,  0u},
     {named_game, 0},
     {-1, 196864},
     {-1, 0},
     497,
     30,
     21,
     4},
    {"side name",
     8u,
     2,
     -1,
     {-1, 0},
     0u,
     {named_mode, 0},
     2u,
     {72u, 111u, 117u, 115u, 101u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {named_game, 0},
     {-1, 196864},
     {-1, 0},
     527,
     19,
     25,
     6},
    {"mission already named",
     1u,
     2,
     3,
     {named_source, 0},
     7u,
     {named_mode, 0},
     2u,
     {73u, 103u, 110u, 111u, 114u, 101u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {named_game, 0},
     {-1, 196864},
     {-1, 0},
     546,
     14,
     31,
     4},
    {"remote",
     4u,
     3,
     -2,
     {-1, 0},
     0u,
     {named_mode, 0},
     2u,
     {72u, 111u, 117u, 115u, 101u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {named_game, 0},
     {-1, 196864},
     {-1, 0},
     560,
     12,
     35,
     3},
    {"other mode",
     6u,
     1,
     1,
     {-1, 0},
     0u,
     {named_mode, 0},
     3u,
     {74u, 111u, 117u, 101u, 117u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {named_game, 0},
     {-1, 196864},
     {-1, 0},
     572,
     14,
     38,
     3},
    {"signed status",
     7u,
     -1,
     (-127 - 1),
     {-1, 0},
     0u,
     {named_mode, 0},
     1u,
     {72u, 111u, 117u, 115u, 101u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {named_game, 0},
     {-1, 196864},
     {-1, 0},
     586,
     13,
     41,
     2},
    {"single side",
     0u,
     2,
     0,
     {-1, 0},
     0u,
     {named_mode, 0},
     1u,
     {72u, 111u, 117u, 115u, 101u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {named_game, 0},
     {-1, 196864},
     {-1, 0},
     599,
     17,
     43,
     5},
    {"last side",
     1u,
     2,
     15,
     {-1, 0},
     0u,
     {named_mode, 0},
     1u,
     {72u, 111u, 117u, 115u, 101u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {named_game, 0},
     {-1, 196864},
     {-1, 0},
     616,
     20,
     48,
     5},
    {"no controller",
     5u,
     0,
     0,
     {-1, 0},
     0u,
     {named_mode, 0},
     1u,
     {72u, 111u, 117u, 115u, 101u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {named_game, 0},
     {-1, 196864},
     {-1, 0},
     636,
     13,
     53,
     2},
    {"zero mode",
     6u,
     1,
     -1,
     {-1, 0},
     0u,
     {named_mode, 0},
     0u,
     {74u, 111u, 117u, 101u, 117u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {named_game, 0},
     {-1, 196864},
     {-1, 0},
     649,
     13,
     55,
     3},
    {"other low byte",
     1u,
     1,
     0,
     {-1, 0},
     0u,
     {named_mode, 0},
     257u,
     {74u, 111u, 117u, 101u, 117u, 114u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {named_game, 0},
     {-1, 196864},
     {-1, 0},
     662,
     14,
     58,
     3},
    {"short name",
     2u,
     2,
     1,
     {named_source, 0},
     0u,
     {named_mode, 0},
     2u,
     {70u, 111u, 120u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {named_game, 0},
     {-1, 196864},
     {-1, 0},
     676,
     18,
     61,
     5},
    {"localized percent",
     2u,
     1,
     1,
     {-1, 0},
     1u,
     {named_mode, 0},
     2u,
     {74u, 111u, 117u, 101u, 117u, 114u, 32u, 49u, 48u, 48u, 37u, 37u, 0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,   0u,  0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u,
      0u,  0u,   0u,   0u,   0u,   0u,   0u,  0u,  0u,  0u,  0u,  0u,  0u, 0u, 0u, 0u},
     {named_game, 0},
     {-1, 196864},
     {-1, 0},
     694,
     26,
     66,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct NamedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr NamedChange named_changes[] = {
    {named_game, 11940, 0x01}, {named_game, 11941, 0x00}, {named_game, 11942, 0x00},
    {named_game, 11943, 0x00}, {named_game, 11944, 0x0a}, {named_game, 11945, 0x00},
    {named_game, 11946, 0x00}, {named_game, 11947, 0x00}, {named_game, 11952, 0x00},
    {named_game, 11953, 0x00}, {named_game, 11954, 0x00}, {named_game, 11955, 0x00},
    {named_game, 12017, 0x00}, {named_game, 12068, 0x00}, {named_game, 12069, 0x00},
    {named_game, 12070, 0x00}, {named_game, 12071, 0x00}, {named_game, 12112, 0x00},
    {named_game, 12113, 0x00}, {named_game, 12114, 0x00}, {named_game, 12115, 0x00},
    {named_game, 12116, 0x00}, {named_game, 12117, 0x00}, {named_game, 12118, 0x00},
    {named_game, 12119, 0x00}, {named_game, 12120, 0x00}, {named_game, 12121, 0x00},
    {named_game, 12122, 0x01}, {named_game, 12123, 0x00}, {named_game, 12124, 0x00},
    {named_game, 12125, 0x00}, {named_game, 12126, 0x00}, {named_game, 12127, 0x00},
    {named_game, 12128, 0x00}, {named_game, 12129, 0x00}, {named_game, 12130, 0x00},
    {named_game, 12131, 0x00}, {named_game, 12132, 0x00}, {named_game, 12133, 0x01},
    {named_game, 12134, 0x00}, {named_game, 12135, 0x00}, {named_game, 12136, 0x00},
    {named_game, 12137, 0x00}, {named_game, 12138, 0x00}, {named_game, 12139, 0x00},
    {named_game, 12140, 0x00}, {named_game, 12141, 0x00}, {named_game, 12142, 0x00},
    {named_game, 12143, 0x00}, {named_game, 12144, 0x00}, {named_game, 12145, 0x00},
    {named_game, 12146, 0x00}, {named_game, 12147, 0x00}, {named_game, 12148, 0x00},
    {named_game, 12149, 0x00}, {named_game, 12150, 0x00}, {named_game, 12151, 0x00},
    {named_game, 12152, 0x00}, {named_game, 12153, 0x00}, {named_game, 12154, 0x00},
    {named_game, 12155, 0x00}, {named_game, 12156, 0x00}, {named_game, 12157, 0x00},
    {named_game, 12158, 0x00}, {named_game, 12159, 0x00}, {named_game, 12160, 0x00},
    {named_game, 12161, 0x00}, {named_game, 12162, 0x00}, {named_game, 12163, 0x00},
    {named_game, 12164, 0x00}, {named_game, 12165, 0x00}, {named_game, 12166, 0x00},
    {named_game, 12167, 0x01}, {named_game, 12174, 0x00}, {named_game, 12175, 0x0a},
    {named_game, 12176, 0x0a}, {named_game, 12177, 0x00}, {named_game, 12178, 0x00},
    {named_game, 12179, 0x00}, {named_game, 12180, 0x00}, {named_game, 12181, 0x00},
    {named_game, 12182, 0x00}, {named_game, 12183, 0x00}, {named_game, 12184, 0x00},
    {named_game, 12185, 0x00}, {named_game, 12186, 0x00}, {named_game, 12187, 0x00},
    {named_game, 12188, 0x00}, {named_game, 12189, 0x00}, {named_game, 12190, 0x00},
    {named_game, 12191, 0x00}, {named_game, 12192, 0x00}, {named_game, 12193, 0x00},
    {named_game, 12194, 0x00}, {named_game, 12195, 0x00}, {named_game, 12196, 0x00},
    {named_game, 12197, 0x01}, {named_game, 12198, 0x00}, {named_game, 12199, 0x00},
    {named_game, 12200, 0x00}, {named_game, 12201, 0x00}, {named_game, 12202, 0x00},
    {named_game, 12203, 0x00}, {named_game, 12204, 0x00}, {named_game, 12205, 0x00},
    {named_game, 12206, 0x00}, {named_game, 12207, 0x00}, {named_info, 1692, 0x00},
    {named_info, 1698, 0x04},  {named_info, 1713, 0xdf},  {named_game, 11668, 0x01},
    {named_game, 11669, 0x00}, {named_game, 11670, 0x00}, {named_game, 11671, 0x00},
    {named_game, 11672, 0x09}, {named_game, 11673, 0x00}, {named_game, 11674, 0x00},
    {named_game, 11675, 0x00}, {named_game, 11680, 0x00}, {named_game, 11681, 0x00},
    {named_game, 11682, 0x00}, {named_game, 11683, 0x00}, {named_game, 11745, 0x00},
    {named_game, 11752, 0x50}, {named_game, 11753, 0x69}, {named_game, 11754, 0x6c},
    {named_game, 11755, 0x6f}, {named_game, 11756, 0x74}, {named_game, 11757, 0x00},
    {named_game, 11758, 0x00}, {named_game, 11759, 0x00}, {named_game, 11760, 0x00},
    {named_game, 11761, 0x00}, {named_game, 11762, 0x00}, {named_game, 11763, 0x00},
    {named_game, 11764, 0x00}, {named_game, 11765, 0x00}, {named_game, 11766, 0x00},
    {named_game, 11767, 0x00}, {named_game, 11768, 0x00}, {named_game, 11769, 0x00},
    {named_game, 11770, 0x00}, {named_game, 11771, 0x00}, {named_game, 11772, 0x00},
    {named_game, 11773, 0x00}, {named_game, 11774, 0x00}, {named_game, 11775, 0x00},
    {named_game, 11776, 0x00}, {named_game, 11777, 0x00}, {named_game, 11778, 0x00},
    {named_game, 11779, 0x00}, {named_game, 11780, 0x00}, {named_game, 11781, 0x00},
    {named_game, 11782, 0x00}, {named_game, 11783, 0x00}, {named_game, 11796, 0x00},
    {named_game, 11797, 0x00}, {named_game, 11798, 0x00}, {named_game, 11799, 0x00},
    {named_game, 11840, 0x00}, {named_game, 11841, 0x00}, {named_game, 11842, 0x00},
    {named_game, 11843, 0x00}, {named_game, 11844, 0x00}, {named_game, 11845, 0x00},
    {named_game, 11846, 0x00}, {named_game, 11847, 0x00}, {named_game, 11848, 0x00},
    {named_game, 11849, 0x01}, {named_game, 11850, 0x00}, {named_game, 11851, 0x00},
    {named_game, 11852, 0x00}, {named_game, 11853, 0x00}, {named_game, 11854, 0x00},
    {named_game, 11855, 0x00}, {named_game, 11856, 0x00}, {named_game, 11857, 0x00},
    {named_game, 11858, 0x00}, {named_game, 11859, 0x00}, {named_game, 11860, 0x01},
    {named_game, 11861, 0x00}, {named_game, 11862, 0x00}, {named_game, 11863, 0x00},
    {named_game, 11864, 0x00}, {named_game, 11865, 0x00}, {named_game, 11866, 0x00},
    {named_game, 11867, 0x00}, {named_game, 11868, 0x00}, {named_game, 11869, 0x00},
    {named_game, 11870, 0x00}, {named_game, 11871, 0x00}, {named_game, 11872, 0x00},
    {named_game, 11873, 0x00}, {named_game, 11874, 0x00}, {named_game, 11875, 0x00},
    {named_game, 11876, 0x00}, {named_game, 11877, 0x00}, {named_game, 11878, 0x00},
    {named_game, 11879, 0x00}, {named_game, 11880, 0x00}, {named_game, 11881, 0x00},
    {named_game, 11882, 0x00}, {named_game, 11883, 0x00}, {named_game, 11884, 0x00},
    {named_game, 11885, 0x00}, {named_game, 11886, 0x00}, {named_game, 11887, 0x00},
    {named_game, 11888, 0x00}, {named_game, 11889, 0x00}, {named_game, 11890, 0x00},
    {named_game, 11891, 0x00}, {named_game, 11892, 0x00}, {named_game, 11893, 0x00},
    {named_game, 11894, 0x00}, {named_game, 11895, 0x01}, {named_game, 11902, 0x01},
    {named_game, 11903, 0x09}, {named_game, 11904, 0x09}, {named_game, 11905, 0x00},
    {named_game, 11906, 0x00}, {named_game, 11907, 0x00}, {named_game, 11908, 0x00},
    {named_game, 11909, 0x00}, {named_game, 11910, 0x00}, {named_game, 11911, 0x00},
    {named_game, 11912, 0x00}, {named_game, 11913, 0x00}, {named_game, 11914, 0x00},
    {named_game, 11915, 0x00}, {named_game, 11916, 0x00}, {named_game, 11917, 0x00},
    {named_game, 11918, 0x00}, {named_game, 11919, 0x00}, {named_game, 11920, 0x00},
    {named_game, 11921, 0x00}, {named_game, 11922, 0x00}, {named_game, 11923, 0x00},
    {named_game, 11924, 0x01}, {named_game, 11925, 0x00}, {named_game, 11926, 0x00},
    {named_game, 11927, 0x00}, {named_game, 11928, 0x00}, {named_game, 11929, 0x00},
    {named_game, 11930, 0x00}, {named_game, 11931, 0x00}, {named_game, 11932, 0x00},
    {named_game, 11933, 0x00}, {named_game, 11934, 0x01}, {named_game, 11935, 0x00},
    {named_info, 1536, 0x01},  {named_info, 1537, 0x00},  {named_info, 1542, 0x04},
    {named_info, 1557, 0xdf},  {named_game, 9220, 0x01},  {named_game, 9304, 0x00},
    {named_game, 9305, 0x00},  {named_game, 9306, 0x00},  {named_game, 9307, 0x00},
    {named_game, 9308, 0x00},  {named_game, 9309, 0x00},  {named_game, 9310, 0x00},
    {named_game, 9311, 0x00},  {named_game, 9312, 0x00},  {named_game, 9313, 0x00},
    {named_game, 9314, 0x00},  {named_game, 9315, 0x00},  {named_game, 9316, 0x00},
    {named_game, 9317, 0x00},  {named_game, 9318, 0x00},  {named_game, 9319, 0x00},
    {named_game, 9320, 0x00},  {named_game, 9321, 0x00},  {named_game, 9322, 0x00},
    {named_game, 9323, 0x00},  {named_game, 9324, 0x00},  {named_game, 9325, 0x00},
    {named_game, 9326, 0x00},  {named_game, 9327, 0x00},  {named_game, 9328, 0x00},
    {named_game, 9329, 0x00},  {named_game, 9330, 0x00},  {named_game, 9331, 0x00},
    {named_game, 9332, 0x00},  {named_game, 9333, 0x00},  {named_game, 9334, 0x00},
    {named_game, 9335, 0x00},  {named_game, 9392, 0x01},  {named_game, 9403, 0x01},
    {named_game, 9447, 0x01},  {named_game, 9454, 0x01},  {named_game, 9467, 0x01},
    {named_game, 9477, 0x01},  {named_info, 132, 0x01},   {named_info, 138, 0x04},
    {named_info, 153, 0xdf},   {named_game, 10580, 0x01}, {named_game, 10584, 0x05},
    {named_game, 10664, 0x61}, {named_game, 10665, 0x62}, {named_game, 10666, 0x63},
    {named_game, 10667, 0x64}, {named_game, 10668, 0x65}, {named_game, 10669, 0x66},
    {named_game, 10670, 0x67}, {named_game, 10671, 0x68}, {named_game, 10672, 0x69},
    {named_game, 10673, 0x6a}, {named_game, 10674, 0x6b}, {named_game, 10675, 0x6c},
    {named_game, 10676, 0x6d}, {named_game, 10677, 0x6e}, {named_game, 10678, 0x6f},
    {named_game, 10679, 0x70}, {named_game, 10680, 0x71}, {named_game, 10681, 0x72},
    {named_game, 10682, 0x73}, {named_game, 10683, 0x74}, {named_game, 10684, 0x75},
    {named_game, 10685, 0x76}, {named_game, 10686, 0x77}, {named_game, 10687, 0x78},
    {named_game, 10688, 0x79}, {named_game, 10689, 0x7a}, {named_game, 10690, 0x30},
    {named_game, 10691, 0x31}, {named_game, 10692, 0x32}, {named_game, 10693, 0x33},
    {named_game, 10694, 0x34}, {named_game, 10695, 0x35}, {named_game, 10757, 0x01},
    {named_game, 10768, 0x01}, {named_game, 10807, 0x01}, {named_game, 10814, 0x01},
    {named_game, 10815, 0x05}, {named_game, 10816, 0x05}, {named_game, 10832, 0x01},
    {named_game, 10842, 0x01}, {named_info, 912, 0x01},   {named_info, 913, 0x03},
    {named_info, 918, 0x04},   {named_info, 933, 0xdf},   {named_game, 9764, 0x01},
    {named_game, 9768, 0x02},  {named_game, 9848, 0x4a},  {named_game, 9849, 0x6f},
    {named_game, 9850, 0x75},  {named_game, 9851, 0x65},  {named_game, 9852, 0x75},
    {named_game, 9853, 0x72},  {named_game, 9854, 0x00},  {named_game, 9938, 0x01},
    {named_game, 9949, 0x01},  {named_game, 9991, 0x01},  {named_game, 9998, 0x01},
    {named_game, 9999, 0x02},  {named_game, 10000, 0x02}, {named_game, 10013, 0x01},
    {named_game, 10023, 0x01}, {named_info, 444, 0x01},   {named_info, 445, 0x01},
    {named_info, 450, 0x04},   {named_info, 465, 0xdf},   {named_game, 11668, 0x01},
    {named_game, 11669, 0x00}, {named_game, 11670, 0x00}, {named_game, 11671, 0x00},
    {named_game, 11672, 0x09}, {named_game, 11673, 0x00}, {named_game, 11674, 0x00},
    {named_game, 11675, 0x00}, {named_game, 11680, 0x00}, {named_game, 11681, 0x00},
    {named_game, 11682, 0x00}, {named_game, 11683, 0x00}, {named_game, 11745, 0x00},
    {named_game, 11752, 0x41}, {named_game, 11753, 0x20}, {named_game, 11754, 0x76},
    {named_game, 11755, 0x65}, {named_game, 11756, 0x72}, {named_game, 11757, 0x79},
    {named_game, 11758, 0x20}, {named_game, 11759, 0x6c}, {named_game, 11760, 0x6f},
    {named_game, 11761, 0x6e}, {named_game, 11762, 0x67}, {named_game, 11763, 0x20},
    {named_game, 11764, 0x70}, {named_game, 11765, 0x6c}, {named_game, 11766, 0x61},
    {named_game, 11767, 0x79}, {named_game, 11768, 0x65}, {named_game, 11769, 0x72},
    {named_game, 11770, 0x20}, {named_game, 11771, 0x6e}, {named_game, 11772, 0x61},
    {named_game, 11773, 0x6d}, {named_game, 11774, 0x65}, {named_game, 11775, 0x00},
    {named_game, 11796, 0x00}, {named_game, 11797, 0x00}, {named_game, 11798, 0x00},
    {named_game, 11799, 0x00}, {named_game, 11840, 0x00}, {named_game, 11841, 0x00},
    {named_game, 11842, 0x00}, {named_game, 11843, 0x00}, {named_game, 11844, 0x00},
    {named_game, 11845, 0x00}, {named_game, 11846, 0x00}, {named_game, 11847, 0x00},
    {named_game, 11848, 0x00}, {named_game, 11849, 0x01}, {named_game, 11850, 0x00},
    {named_game, 11851, 0x00}, {named_game, 11852, 0x00}, {named_game, 11853, 0x00},
    {named_game, 11854, 0x00}, {named_game, 11855, 0x00}, {named_game, 11856, 0x00},
    {named_game, 11857, 0x00}, {named_game, 11858, 0x00}, {named_game, 11859, 0x00},
    {named_game, 11860, 0x01}, {named_game, 11861, 0x00}, {named_game, 11862, 0x00},
    {named_game, 11863, 0x00}, {named_game, 11864, 0x00}, {named_game, 11865, 0x00},
    {named_game, 11866, 0x00}, {named_game, 11867, 0x00}, {named_game, 11868, 0x00},
    {named_game, 11869, 0x00}, {named_game, 11870, 0x00}, {named_game, 11871, 0x00},
    {named_game, 11872, 0x00}, {named_game, 11873, 0x00}, {named_game, 11874, 0x00},
    {named_game, 11875, 0x00}, {named_game, 11876, 0x00}, {named_game, 11877, 0x00},
    {named_game, 11878, 0x00}, {named_game, 11879, 0x00}, {named_game, 11880, 0x00},
    {named_game, 11881, 0x00}, {named_game, 11882, 0x00}, {named_game, 11883, 0x00},
    {named_game, 11884, 0x00}, {named_game, 11885, 0x00}, {named_game, 11886, 0x00},
    {named_game, 11887, 0x00}, {named_game, 11888, 0x00}, {named_game, 11889, 0x00},
    {named_game, 11890, 0x00}, {named_game, 11891, 0x00}, {named_game, 11892, 0x00},
    {named_game, 11893, 0x00}, {named_game, 11894, 0x00}, {named_game, 11895, 0x01},
    {named_game, 11902, 0x01}, {named_game, 11903, 0x09}, {named_game, 11904, 0x09},
    {named_game, 11905, 0x00}, {named_game, 11906, 0x00}, {named_game, 11907, 0x00},
    {named_game, 11908, 0x00}, {named_game, 11909, 0x00}, {named_game, 11910, 0x00},
    {named_game, 11911, 0x00}, {named_game, 11912, 0x00}, {named_game, 11913, 0x00},
    {named_game, 11914, 0x00}, {named_game, 11915, 0x00}, {named_game, 11916, 0x00},
    {named_game, 11917, 0x00}, {named_game, 11918, 0x00}, {named_game, 11919, 0x00},
    {named_game, 11920, 0x00}, {named_game, 11921, 0x00}, {named_game, 11922, 0x00},
    {named_game, 11923, 0x00}, {named_game, 11924, 0x01}, {named_game, 11925, 0x00},
    {named_game, 11926, 0x00}, {named_game, 11927, 0x00}, {named_game, 11928, 0x00},
    {named_game, 11929, 0x00}, {named_game, 11930, 0x00}, {named_game, 11931, 0x00},
    {named_game, 11932, 0x00}, {named_game, 11933, 0x00}, {named_game, 11934, 0x01},
    {named_game, 11935, 0x00}, {named_info, 1536, 0x01},  {named_info, 1537, 0x02},
    {named_info, 1542, 0x04},  {named_info, 1557, 0xdf},  {named_game, 10036, 0x01},
    {named_game, 10040, 0x03}, {named_game, 10120, 0x41}, {named_game, 10121, 0x42},
    {named_game, 10122, 0x43}, {named_game, 10123, 0x44}, {named_game, 10124, 0x45},
    {named_game, 10125, 0x46}, {named_game, 10126, 0x47}, {named_game, 10127, 0x48},
    {named_game, 10128, 0x49}, {named_game, 10129, 0x4a}, {named_game, 10130, 0x4b},
    {named_game, 10131, 0x4c}, {named_game, 10132, 0x4d}, {named_game, 10133, 0x4e},
    {named_game, 10134, 0x4f}, {named_game, 10135, 0x00}, {named_game, 10211, 0x01},
    {named_game, 10222, 0x01}, {named_game, 10263, 0x01}, {named_game, 10270, 0x02},
    {named_game, 10271, 0x03}, {named_game, 10272, 0x03}, {named_game, 10286, 0x01},
    {named_game, 10296, 0x01}, {named_info, 600, 0x02},   {named_info, 601, 0x04},
    {named_info, 606, 0x04},   {named_info, 621, 0xdf},   {named_game, 11396, 0x01},
    {named_game, 11400, 0x08}, {named_game, 11480, 0x48}, {named_game, 11481, 0x6f},
    {named_game, 11482, 0x75}, {named_game, 11483, 0x73}, {named_game, 11484, 0x65},
    {named_game, 11485, 0x00}, {named_game, 11576, 0x01}, {named_game, 11587, 0x01},
    {named_game, 11623, 0x01}, {named_game, 11630, 0x02}, {named_game, 11631, 0x08},
    {named_game, 11632, 0x08}, {named_game, 11651, 0x01}, {named_game, 11661, 0x01},
    {named_info, 1380, 0x02},  {named_info, 1386, 0x04},  {named_info, 1401, 0xdf},
    {named_game, 9492, 0x01},  {named_game, 9496, 0x01},  {named_game, 9665, 0x01},
    {named_game, 9676, 0x01},  {named_game, 9719, 0x01},  {named_game, 9726, 0x02},
    {named_game, 9727, 0x01},  {named_game, 9728, 0x01},  {named_game, 9740, 0x01},
    {named_game, 9750, 0x01},  {named_info, 288, 0x02},   {named_info, 289, 0x03},
    {named_info, 294, 0x04},   {named_info, 309, 0xdf},   {named_game, 10308, 0x01},
    {named_game, 10312, 0x04}, {named_game, 10484, 0x01}, {named_game, 10495, 0x01},
    {named_game, 10535, 0x01}, {named_game, 10542, 0x03}, {named_game, 10543, 0x04},
    {named_game, 10544, 0x04}, {named_game, 10559, 0x01}, {named_game, 10569, 0x01},
    {named_info, 762, 0x04},   {named_info, 777, 0xdf},   {named_game, 10852, 0x01},
    {named_game, 10856, 0x06}, {named_game, 11030, 0x01}, {named_game, 11041, 0x01},
    {named_game, 11079, 0x01}, {named_game, 11086, 0x01}, {named_game, 11087, 0x06},
    {named_game, 11088, 0x06}, {named_game, 11105, 0x01}, {named_game, 11115, 0x01},
    {named_info, 1068, 0x01},  {named_info, 1069, 0x01},  {named_info, 1074, 0x04},
    {named_info, 1089, 0xdf},  {named_game, 11124, 0x01}, {named_game, 11128, 0x07},
    {named_game, 11303, 0x01}, {named_game, 11314, 0x01}, {named_game, 11351, 0x01},
    {named_game, 11358, 0xff}, {named_game, 11359, 0x07}, {named_game, 11360, 0x07},
    {named_game, 11378, 0x01}, {named_game, 11388, 0x01}, {named_info, 1224, 0xff},
    {named_info, 1230, 0x04},  {named_info, 1245, 0xdf},  {named_game, 9220, 0x01},
    {named_game, 9304, 0x48},  {named_game, 9305, 0x6f},  {named_game, 9306, 0x75},
    {named_game, 9307, 0x73},  {named_game, 9308, 0x65},  {named_game, 9309, 0x00},
    {named_game, 9392, 0x01},  {named_game, 9403, 0x01},  {named_game, 9447, 0x01},
    {named_game, 9454, 0x02},  {named_game, 9467, 0x01},  {named_game, 9477, 0x01},
    {named_info, 132, 0x02},   {named_info, 133, 0x00},   {named_info, 138, 0x04},
    {named_info, 153, 0xdf},   {named_game, 9492, 0x01},  {named_game, 9496, 0x01},
    {named_game, 9576, 0x48},  {named_game, 9577, 0x6f},  {named_game, 9578, 0x75},
    {named_game, 9579, 0x73},  {named_game, 9580, 0x65},  {named_game, 9581, 0x00},
    {named_game, 9665, 0x01},  {named_game, 9676, 0x01},  {named_game, 9719, 0x01},
    {named_game, 9726, 0x02},  {named_game, 9727, 0x01},  {named_game, 9728, 0x01},
    {named_game, 9740, 0x01},  {named_game, 9750, 0x01},  {named_info, 288, 0x02},
    {named_info, 289, 0x0f},   {named_info, 294, 0x04},   {named_info, 309, 0xdf},
    {named_game, 10580, 0x01}, {named_game, 10584, 0x05}, {named_game, 10757, 0x01},
    {named_game, 10768, 0x01}, {named_game, 10807, 0x01}, {named_game, 10815, 0x05},
    {named_game, 10816, 0x05}, {named_game, 10832, 0x01}, {named_game, 10842, 0x01},
    {named_info, 912, 0x00},   {named_info, 913, 0x00},   {named_info, 918, 0x04},
    {named_info, 933, 0xdf},   {named_game, 10852, 0x01}, {named_game, 10856, 0x06},
    {named_game, 11030, 0x01}, {named_game, 11041, 0x01}, {named_game, 11079, 0x01},
    {named_game, 11086, 0x01}, {named_game, 11087, 0x06}, {named_game, 11088, 0x06},
    {named_game, 11105, 0x01}, {named_game, 11115, 0x01}, {named_info, 1068, 0x01},
    {named_info, 1074, 0x04},  {named_info, 1089, 0xdf},  {named_game, 9492, 0x01},
    {named_game, 9496, 0x01},  {named_game, 9665, 0x01},  {named_game, 9676, 0x01},
    {named_game, 9719, 0x01},  {named_game, 9726, 0x01},  {named_game, 9727, 0x01},
    {named_game, 9728, 0x01},  {named_game, 9740, 0x01},  {named_game, 9750, 0x01},
    {named_info, 288, 0x01},   {named_info, 289, 0x00},   {named_info, 294, 0x04},
    {named_info, 309, 0xdf},   {named_game, 9764, 0x01},  {named_game, 9768, 0x02},
    {named_game, 9848, 0x46},  {named_game, 9849, 0x6f},  {named_game, 9850, 0x78},
    {named_game, 9851, 0x00},  {named_game, 9938, 0x01},  {named_game, 9949, 0x01},
    {named_game, 9991, 0x01},  {named_game, 9998, 0x02},  {named_game, 9999, 0x02},
    {named_game, 10000, 0x02}, {named_game, 10013, 0x01}, {named_game, 10023, 0x01},
    {named_info, 444, 0x02},   {named_info, 445, 0x01},   {named_info, 450, 0x04},
    {named_info, 465, 0xdf},   {named_game, 9764, 0x01},  {named_game, 9768, 0x02},
    {named_game, 9848, 0x4a},  {named_game, 9849, 0x6f},  {named_game, 9850, 0x75},
    {named_game, 9851, 0x65},  {named_game, 9852, 0x75},  {named_game, 9853, 0x72},
    {named_game, 9854, 0x20},  {named_game, 9855, 0x31},  {named_game, 9856, 0x30},
    {named_game, 9857, 0x30},  {named_game, 9858, 0x25},  {named_game, 9859, 0x00},
    {named_game, 9938, 0x01},  {named_game, 9949, 0x01},  {named_game, 9991, 0x01},
    {named_game, 9998, 0x01},  {named_game, 9999, 0x02},  {named_game, 10000, 0x02},
    {named_game, 10013, 0x01}, {named_game, 10023, 0x01}, {named_info, 444, 0x01},
    {named_info, 445, 0x01},   {named_info, 450, 0x04},   {named_info, 465, 0xdf},
};

enum NamedCalled : uint8_t {
    named_calls_status,
    named_calls_kind,
    named_calls_lookup,
    named_calls_copy
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NamedCall {
    NamedCalled called{};
    uint8_t argument_count{};
    NamedRef arguments[3]{};
    NamedRef result{};
};

inline constexpr NamedCall named_calls[] = {
    {named_calls_status, 2, {{named_game, 11940}, {-1, 0}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 1}},
    {named_calls_status, 2, {{named_game, 11668}, {-1, 1}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 1}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 1}},
    {named_calls_status, 2, {{named_game, 9220}, {-1, 1}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 1}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 1}},
    {named_calls_status, 2, {{named_game, 10580}, {-1, 1}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 1}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 1}},
    {named_calls_status, 2, {{named_game, 9764}, {-1, 1}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_lookup, 1, {{-3, 0}}, {named_source, 0}},
    {named_calls_status, 2, {{named_game, 11668}, {-1, 1}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_lookup, 1, {{-3, 0}}, {named_source, 0}},
    {named_calls_status, 2, {{named_game, 10036}, {-1, 2}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 1}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 1}},
    {named_calls_copy, 3, {{named_game, 10120}, {named_source, 0}, {-1, 16}}, {-1, 0}},
    {named_calls_status, 2, {{named_game, 11396}, {-1, 2}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_lookup, 1, {{named_game, 13528}}, {named_source, 0}},
    {named_calls_copy, 3, {{named_game, 11480}, {named_source, 0}, {-1, 16}}, {-1, 0}},
    {named_calls_status, 2, {{named_game, 9492}, {-1, 2}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_status, 2, {{named_game, 10308}, {-1, 3}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_status, 2, {{named_game, 10852}, {-1, 1}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 3}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 3}},
    {named_calls_status, 2, {{named_game, 11124}, {-1, 4294967295}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 1}},
    {named_calls_status, 2, {{named_game, 9220}, {-1, 2}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 1}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 1}},
    {named_calls_lookup, 1, {{named_game, 12408}}, {named_source, 0}},
    {named_calls_copy, 3, {{named_game, 9304}, {named_source, 0}, {-1, 16}}, {-1, 0}},
    {named_calls_status, 2, {{named_game, 9492}, {-1, 2}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 1}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 1}},
    {named_calls_lookup, 1, {{named_game, 15768}}, {named_source, 0}},
    {named_calls_copy, 3, {{named_game, 9576}, {named_source, 0}, {-1, 16}}, {-1, 0}},
    {named_calls_status, 2, {{named_game, 10580}, {-1, 0}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 1}},
    {named_calls_status, 2, {{named_game, 10852}, {-1, 1}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 0}},
    {named_calls_status, 2, {{named_game, 9492}, {-1, 1}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 257}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 257}},
    {named_calls_status, 2, {{named_game, 9764}, {-1, 2}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_copy, 3, {{named_game, 9848}, {named_source, 0}, {-1, 16}}, {-1, 0}},
    {named_calls_status, 2, {{named_game, 9764}, {-1, 1}}, {-1, 0}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_kind, 1, {{named_mode, 0}}, {-1, 2}},
    {named_calls_lookup, 1, {{-3, 0}}, {named_source, 0}},
};
// End of reference cases sywtvqkqwk.

// Reference cases, generated: set syjxyvxkkr, 2 cases. Do not edit by hand.
enum RosterBuffer : int8_t { roster_game, roster_info, roster_options };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RosterRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RosterCase {
    const char* name{};
    uint8_t options_keep{};
    RosterRef match_state{};
    RosterRef settings{};
    /// Index into roster_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into roster_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RosterCase roster_cases[] = {
    {"clear chat", 0u, {roster_game, 0}, {roster_options, 0}, 0, 282, 0, 23},
    {"retain chat", 1u, {roster_game, 0}, {roster_options, 0}, 282, 278, 23, 22},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RosterChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RosterChange roster_changes[] = {
    {roster_game, 9220, 0x00},  {roster_game, 9224, 0xff},  {roster_game, 9225, 0xff},
    {roster_game, 9226, 0xff},  {roster_game, 9227, 0xff},  {roster_game, 9304, 0x50},
    {roster_game, 9305, 0x6c},  {roster_game, 9306, 0x61},  {roster_game, 9307, 0x79},
    {roster_game, 9308, 0x65},  {roster_game, 9309, 0x72},  {roster_game, 9310, 0x20},
    {roster_game, 9311, 0x30},  {roster_game, 9402, 0x01},  {roster_game, 9413, 0x01},
    {roster_game, 9455, 0x0a},  {roster_game, 9491, 0x00},  {roster_game, 9492, 0x00},
    {roster_game, 9496, 0xff},  {roster_game, 9497, 0xff},  {roster_game, 9498, 0xff},
    {roster_game, 9499, 0xff},  {roster_game, 9576, 0x50},  {roster_game, 9577, 0x6c},
    {roster_game, 9578, 0x61},  {roster_game, 9579, 0x79},  {roster_game, 9580, 0x65},
    {roster_game, 9581, 0x72},  {roster_game, 9582, 0x20},  {roster_game, 9583, 0x31},
    {roster_game, 9674, 0x01},  {roster_game, 9685, 0x01},  {roster_game, 9727, 0x0a},
    {roster_game, 9763, 0x00},  {roster_game, 9764, 0x00},  {roster_game, 9768, 0xff},
    {roster_game, 9769, 0xff},  {roster_game, 9770, 0xff},  {roster_game, 9771, 0xff},
    {roster_game, 9848, 0x50},  {roster_game, 9849, 0x6c},  {roster_game, 9850, 0x61},
    {roster_game, 9851, 0x79},  {roster_game, 9852, 0x65},  {roster_game, 9853, 0x72},
    {roster_game, 9854, 0x20},  {roster_game, 9855, 0x32},  {roster_game, 9946, 0x01},
    {roster_game, 9957, 0x01},  {roster_game, 9999, 0x0a},  {roster_game, 10035, 0x00},
    {roster_game, 10036, 0x00}, {roster_game, 10040, 0xff}, {roster_game, 10041, 0xff},
    {roster_game, 10042, 0xff}, {roster_game, 10043, 0xff}, {roster_game, 10120, 0x50},
    {roster_game, 10121, 0x6c}, {roster_game, 10122, 0x61}, {roster_game, 10123, 0x79},
    {roster_game, 10124, 0x65}, {roster_game, 10125, 0x72}, {roster_game, 10126, 0x20},
    {roster_game, 10127, 0x33}, {roster_game, 10218, 0x01}, {roster_game, 10229, 0x01},
    {roster_game, 10271, 0x0a}, {roster_game, 10307, 0x00}, {roster_game, 10308, 0x00},
    {roster_game, 10312, 0xff}, {roster_game, 10313, 0xff}, {roster_game, 10314, 0xff},
    {roster_game, 10315, 0xff}, {roster_game, 10392, 0x50}, {roster_game, 10393, 0x6c},
    {roster_game, 10394, 0x61}, {roster_game, 10395, 0x79}, {roster_game, 10396, 0x65},
    {roster_game, 10397, 0x72}, {roster_game, 10398, 0x20}, {roster_game, 10399, 0x34},
    {roster_game, 10490, 0x01}, {roster_game, 10501, 0x01}, {roster_game, 10543, 0x0a},
    {roster_game, 10579, 0x00}, {roster_game, 10580, 0x00}, {roster_game, 10584, 0xff},
    {roster_game, 10585, 0xff}, {roster_game, 10586, 0xff}, {roster_game, 10587, 0xff},
    {roster_game, 10664, 0x50}, {roster_game, 10665, 0x6c}, {roster_game, 10666, 0x61},
    {roster_game, 10667, 0x79}, {roster_game, 10668, 0x65}, {roster_game, 10669, 0x72},
    {roster_game, 10670, 0x20}, {roster_game, 10671, 0x35}, {roster_game, 10762, 0x01},
    {roster_game, 10773, 0x01}, {roster_game, 10815, 0x0a}, {roster_game, 10851, 0x00},
    {roster_game, 10852, 0x00}, {roster_game, 10856, 0xff}, {roster_game, 10857, 0xff},
    {roster_game, 10858, 0xff}, {roster_game, 10859, 0xff}, {roster_game, 10936, 0x50},
    {roster_game, 10937, 0x6c}, {roster_game, 10938, 0x61}, {roster_game, 10939, 0x79},
    {roster_game, 10940, 0x65}, {roster_game, 10941, 0x72}, {roster_game, 10942, 0x20},
    {roster_game, 10943, 0x36}, {roster_game, 11034, 0x01}, {roster_game, 11045, 0x01},
    {roster_game, 11087, 0x0a}, {roster_game, 11123, 0x00}, {roster_game, 11124, 0x00},
    {roster_game, 11128, 0xff}, {roster_game, 11129, 0xff}, {roster_game, 11130, 0xff},
    {roster_game, 11131, 0xff}, {roster_game, 11208, 0x50}, {roster_game, 11209, 0x6c},
    {roster_game, 11210, 0x61}, {roster_game, 11211, 0x79}, {roster_game, 11212, 0x65},
    {roster_game, 11213, 0x72}, {roster_game, 11214, 0x20}, {roster_game, 11215, 0x37},
    {roster_game, 11306, 0x01}, {roster_game, 11317, 0x01}, {roster_game, 11359, 0x0a},
    {roster_game, 11395, 0x00}, {roster_game, 11396, 0x00}, {roster_game, 11400, 0xff},
    {roster_game, 11401, 0xff}, {roster_game, 11402, 0xff}, {roster_game, 11403, 0xff},
    {roster_game, 11480, 0x50}, {roster_game, 11481, 0x6c}, {roster_game, 11482, 0x61},
    {roster_game, 11483, 0x79}, {roster_game, 11484, 0x65}, {roster_game, 11485, 0x72},
    {roster_game, 11486, 0x20}, {roster_game, 11487, 0x38}, {roster_game, 11578, 0x01},
    {roster_game, 11589, 0x01}, {roster_game, 11631, 0x0a}, {roster_game, 11667, 0x00},
    {roster_game, 11668, 0x00}, {roster_game, 11672, 0xff}, {roster_game, 11673, 0xff},
    {roster_game, 11674, 0xff}, {roster_game, 11675, 0xff}, {roster_game, 11752, 0x50},
    {roster_game, 11753, 0x6c}, {roster_game, 11754, 0x61}, {roster_game, 11755, 0x79},
    {roster_game, 11756, 0x65}, {roster_game, 11757, 0x72}, {roster_game, 11758, 0x20},
    {roster_game, 11759, 0x39}, {roster_game, 11850, 0x01}, {roster_game, 11861, 0x01},
    {roster_game, 11903, 0x0a}, {roster_game, 11939, 0x00}, {roster_game, 11940, 0x00},
    {roster_game, 11944, 0xff}, {roster_game, 11945, 0xff}, {roster_game, 11946, 0xff},
    {roster_game, 11947, 0xff}, {roster_game, 12024, 0x50}, {roster_game, 12025, 0x6c},
    {roster_game, 12026, 0x61}, {roster_game, 12027, 0x79}, {roster_game, 12028, 0x65},
    {roster_game, 12029, 0x72}, {roster_game, 12030, 0x20}, {roster_game, 12031, 0x31},
    {roster_game, 12032, 0x30}, {roster_game, 12122, 0x01}, {roster_game, 12133, 0x01},
    {roster_game, 12175, 0x0a}, {roster_game, 12211, 0x00}, {roster_game, 12394, 0x00},
    {roster_game, 12395, 0x00}, {roster_game, 12396, 0x00}, {roster_game, 12397, 0x00},
    {roster_game, 12398, 0x00}, {roster_game, 12399, 0x00}, {roster_game, 85820, 0x00},
    {roster_game, 85821, 0x00}, {roster_game, 85822, 0x00}, {roster_game, 85823, 0x00},
    {roster_game, 85824, 0x00}, {roster_game, 85825, 0x00}, {roster_game, 85826, 0x00},
    {roster_game, 85827, 0x00}, {roster_game, 85828, 0x00}, {roster_game, 85829, 0x00},
    {roster_game, 85830, 0x00}, {roster_game, 85831, 0x00}, {roster_game, 85832, 0x00},
    {roster_game, 85833, 0x00}, {roster_game, 85834, 0x00}, {roster_game, 85835, 0x00},
    {roster_game, 85836, 0x00}, {roster_game, 85837, 0x00}, {roster_game, 85838, 0x00},
    {roster_game, 85839, 0x00}, {roster_game, 85840, 0x00}, {roster_game, 85841, 0x00},
    {roster_game, 85842, 0x00}, {roster_game, 85843, 0x00}, {roster_game, 85844, 0x00},
    {roster_game, 85845, 0x00}, {roster_game, 85846, 0x00}, {roster_game, 85847, 0x00},
    {roster_game, 85848, 0x00}, {roster_game, 85849, 0x00}, {roster_game, 85850, 0x00},
    {roster_game, 85851, 0x00}, {roster_game, 85852, 0x00}, {roster_game, 85853, 0x00},
    {roster_game, 85854, 0x00}, {roster_game, 85855, 0x00}, {roster_game, 85856, 0x00},
    {roster_game, 85857, 0x00}, {roster_game, 85858, 0x00}, {roster_game, 85859, 0x00},
    {roster_game, 85860, 0x00}, {roster_game, 85861, 0x00}, {roster_game, 85862, 0x00},
    {roster_game, 85863, 0x00}, {roster_info, 0, 0x00},     {roster_info, 134, 0xff},
    {roster_info, 138, 0x04},   {roster_info, 155, 0x00},   {roster_info, 156, 0x00},
    {roster_info, 290, 0xff},   {roster_info, 294, 0x04},   {roster_info, 311, 0x00},
    {roster_info, 312, 0x00},   {roster_info, 446, 0xff},   {roster_info, 450, 0x04},
    {roster_info, 467, 0x00},   {roster_info, 468, 0x00},   {roster_info, 602, 0xff},
    {roster_info, 606, 0x04},   {roster_info, 623, 0x00},   {roster_info, 624, 0x00},
    {roster_info, 758, 0xff},   {roster_info, 762, 0x04},   {roster_info, 779, 0x00},
    {roster_info, 780, 0x00},   {roster_info, 914, 0xff},   {roster_info, 918, 0x04},
    {roster_info, 935, 0x00},   {roster_info, 936, 0x00},   {roster_info, 1070, 0xff},
    {roster_info, 1074, 0x04},  {roster_info, 1091, 0x00},  {roster_info, 1092, 0x00},
    {roster_info, 1226, 0xff},  {roster_info, 1230, 0x04},  {roster_info, 1247, 0x00},
    {roster_info, 1248, 0x00},  {roster_info, 1382, 0xff},  {roster_info, 1386, 0x04},
    {roster_info, 1403, 0x00},  {roster_info, 1404, 0x00},  {roster_info, 1538, 0xff},
    {roster_info, 1542, 0x04},  {roster_info, 1559, 0x00},  {roster_info, 1560, 0x00},
    {roster_info, 1694, 0xff},  {roster_info, 1698, 0x04},  {roster_info, 1715, 0x00},
    {roster_game, 9220, 0x00},  {roster_game, 9224, 0xff},  {roster_game, 9225, 0xff},
    {roster_game, 9226, 0xff},  {roster_game, 9227, 0xff},  {roster_game, 9304, 0x50},
    {roster_game, 9305, 0x6c},  {roster_game, 9306, 0x61},  {roster_game, 9307, 0x79},
    {roster_game, 9308, 0x65},  {roster_game, 9309, 0x72},  {roster_game, 9310, 0x20},
    {roster_game, 9311, 0x30},  {roster_game, 9402, 0x01},  {roster_game, 9413, 0x01},
    {roster_game, 9455, 0x0a},  {roster_game, 9491, 0x00},  {roster_game, 9492, 0x00},
    {roster_game, 9496, 0xff},  {roster_game, 9497, 0xff},  {roster_game, 9498, 0xff},
    {roster_game, 9499, 0xff},  {roster_game, 9576, 0x50},  {roster_game, 9577, 0x6c},
    {roster_game, 9578, 0x61},  {roster_game, 9579, 0x79},  {roster_game, 9580, 0x65},
    {roster_game, 9581, 0x72},  {roster_game, 9582, 0x20},  {roster_game, 9583, 0x31},
    {roster_game, 9674, 0x01},  {roster_game, 9685, 0x01},  {roster_game, 9727, 0x0a},
    {roster_game, 9763, 0x00},  {roster_game, 9764, 0x00},  {roster_game, 9768, 0xff},
    {roster_game, 9769, 0xff},  {roster_game, 9770, 0xff},  {roster_game, 9771, 0xff},
    {roster_game, 9848, 0x50},  {roster_game, 9849, 0x6c},  {roster_game, 9850, 0x61},
    {roster_game, 9851, 0x79},  {roster_game, 9852, 0x65},  {roster_game, 9853, 0x72},
    {roster_game, 9854, 0x20},  {roster_game, 9855, 0x32},  {roster_game, 9946, 0x01},
    {roster_game, 9957, 0x01},  {roster_game, 9999, 0x0a},  {roster_game, 10035, 0x00},
    {roster_game, 10036, 0x00}, {roster_game, 10040, 0xff}, {roster_game, 10041, 0xff},
    {roster_game, 10042, 0xff}, {roster_game, 10043, 0xff}, {roster_game, 10120, 0x50},
    {roster_game, 10121, 0x6c}, {roster_game, 10122, 0x61}, {roster_game, 10123, 0x79},
    {roster_game, 10124, 0x65}, {roster_game, 10125, 0x72}, {roster_game, 10126, 0x20},
    {roster_game, 10127, 0x33}, {roster_game, 10218, 0x01}, {roster_game, 10229, 0x01},
    {roster_game, 10271, 0x0a}, {roster_game, 10307, 0x00}, {roster_game, 10308, 0x00},
    {roster_game, 10312, 0xff}, {roster_game, 10313, 0xff}, {roster_game, 10314, 0xff},
    {roster_game, 10315, 0xff}, {roster_game, 10392, 0x50}, {roster_game, 10393, 0x6c},
    {roster_game, 10394, 0x61}, {roster_game, 10395, 0x79}, {roster_game, 10396, 0x65},
    {roster_game, 10397, 0x72}, {roster_game, 10398, 0x20}, {roster_game, 10399, 0x34},
    {roster_game, 10490, 0x01}, {roster_game, 10501, 0x01}, {roster_game, 10543, 0x0a},
    {roster_game, 10579, 0x00}, {roster_game, 10580, 0x00}, {roster_game, 10584, 0xff},
    {roster_game, 10585, 0xff}, {roster_game, 10586, 0xff}, {roster_game, 10587, 0xff},
    {roster_game, 10664, 0x50}, {roster_game, 10665, 0x6c}, {roster_game, 10666, 0x61},
    {roster_game, 10667, 0x79}, {roster_game, 10668, 0x65}, {roster_game, 10669, 0x72},
    {roster_game, 10670, 0x20}, {roster_game, 10671, 0x35}, {roster_game, 10762, 0x01},
    {roster_game, 10773, 0x01}, {roster_game, 10815, 0x0a}, {roster_game, 10851, 0x00},
    {roster_game, 10852, 0x00}, {roster_game, 10856, 0xff}, {roster_game, 10857, 0xff},
    {roster_game, 10858, 0xff}, {roster_game, 10859, 0xff}, {roster_game, 10936, 0x50},
    {roster_game, 10937, 0x6c}, {roster_game, 10938, 0x61}, {roster_game, 10939, 0x79},
    {roster_game, 10940, 0x65}, {roster_game, 10941, 0x72}, {roster_game, 10942, 0x20},
    {roster_game, 10943, 0x36}, {roster_game, 11034, 0x01}, {roster_game, 11045, 0x01},
    {roster_game, 11087, 0x0a}, {roster_game, 11123, 0x00}, {roster_game, 11124, 0x00},
    {roster_game, 11128, 0xff}, {roster_game, 11129, 0xff}, {roster_game, 11130, 0xff},
    {roster_game, 11131, 0xff}, {roster_game, 11208, 0x50}, {roster_game, 11209, 0x6c},
    {roster_game, 11210, 0x61}, {roster_game, 11211, 0x79}, {roster_game, 11212, 0x65},
    {roster_game, 11213, 0x72}, {roster_game, 11214, 0x20}, {roster_game, 11215, 0x37},
    {roster_game, 11306, 0x01}, {roster_game, 11317, 0x01}, {roster_game, 11359, 0x0a},
    {roster_game, 11395, 0x00}, {roster_game, 11396, 0x00}, {roster_game, 11400, 0xff},
    {roster_game, 11401, 0xff}, {roster_game, 11402, 0xff}, {roster_game, 11403, 0xff},
    {roster_game, 11480, 0x50}, {roster_game, 11481, 0x6c}, {roster_game, 11482, 0x61},
    {roster_game, 11483, 0x79}, {roster_game, 11484, 0x65}, {roster_game, 11485, 0x72},
    {roster_game, 11486, 0x20}, {roster_game, 11487, 0x38}, {roster_game, 11578, 0x01},
    {roster_game, 11589, 0x01}, {roster_game, 11631, 0x0a}, {roster_game, 11667, 0x00},
    {roster_game, 11668, 0x00}, {roster_game, 11672, 0xff}, {roster_game, 11673, 0xff},
    {roster_game, 11674, 0xff}, {roster_game, 11675, 0xff}, {roster_game, 11752, 0x50},
    {roster_game, 11753, 0x6c}, {roster_game, 11754, 0x61}, {roster_game, 11755, 0x79},
    {roster_game, 11756, 0x65}, {roster_game, 11757, 0x72}, {roster_game, 11758, 0x20},
    {roster_game, 11759, 0x39}, {roster_game, 11850, 0x01}, {roster_game, 11861, 0x01},
    {roster_game, 11903, 0x0a}, {roster_game, 11939, 0x00}, {roster_game, 11940, 0x00},
    {roster_game, 11944, 0xff}, {roster_game, 11945, 0xff}, {roster_game, 11946, 0xff},
    {roster_game, 11947, 0xff}, {roster_game, 12024, 0x50}, {roster_game, 12025, 0x6c},
    {roster_game, 12026, 0x61}, {roster_game, 12027, 0x79}, {roster_game, 12028, 0x65},
    {roster_game, 12029, 0x72}, {roster_game, 12030, 0x20}, {roster_game, 12031, 0x31},
    {roster_game, 12032, 0x30}, {roster_game, 12122, 0x01}, {roster_game, 12133, 0x01},
    {roster_game, 12175, 0x0a}, {roster_game, 12211, 0x00}, {roster_game, 12398, 0x00},
    {roster_game, 12399, 0x00}, {roster_game, 85820, 0x00}, {roster_game, 85821, 0x00},
    {roster_game, 85822, 0x00}, {roster_game, 85823, 0x00}, {roster_game, 85824, 0x00},
    {roster_game, 85825, 0x00}, {roster_game, 85826, 0x00}, {roster_game, 85827, 0x00},
    {roster_game, 85828, 0x00}, {roster_game, 85829, 0x00}, {roster_game, 85830, 0x00},
    {roster_game, 85831, 0x00}, {roster_game, 85832, 0x00}, {roster_game, 85833, 0x00},
    {roster_game, 85834, 0x00}, {roster_game, 85835, 0x00}, {roster_game, 85836, 0x00},
    {roster_game, 85837, 0x00}, {roster_game, 85838, 0x00}, {roster_game, 85839, 0x00},
    {roster_game, 85840, 0x00}, {roster_game, 85841, 0x00}, {roster_game, 85842, 0x00},
    {roster_game, 85843, 0x00}, {roster_game, 85844, 0x00}, {roster_game, 85845, 0x00},
    {roster_game, 85846, 0x00}, {roster_game, 85847, 0x00}, {roster_game, 85848, 0x00},
    {roster_game, 85849, 0x00}, {roster_game, 85850, 0x00}, {roster_game, 85851, 0x00},
    {roster_game, 85852, 0x00}, {roster_game, 85853, 0x00}, {roster_game, 85854, 0x00},
    {roster_game, 85855, 0x00}, {roster_game, 85856, 0x00}, {roster_game, 85857, 0x00},
    {roster_game, 85858, 0x00}, {roster_game, 85859, 0x00}, {roster_game, 85860, 0x00},
    {roster_game, 85861, 0x00}, {roster_game, 85862, 0x00}, {roster_game, 85863, 0x00},
    {roster_info, 0, 0x00},     {roster_info, 134, 0xff},   {roster_info, 138, 0x04},
    {roster_info, 155, 0x00},   {roster_info, 156, 0x00},   {roster_info, 290, 0xff},
    {roster_info, 294, 0x04},   {roster_info, 311, 0x00},   {roster_info, 312, 0x00},
    {roster_info, 446, 0xff},   {roster_info, 450, 0x04},   {roster_info, 467, 0x00},
    {roster_info, 468, 0x00},   {roster_info, 602, 0xff},   {roster_info, 606, 0x04},
    {roster_info, 623, 0x00},   {roster_info, 624, 0x00},   {roster_info, 758, 0xff},
    {roster_info, 762, 0x04},   {roster_info, 779, 0x00},   {roster_info, 780, 0x00},
    {roster_info, 914, 0xff},   {roster_info, 918, 0x04},   {roster_info, 935, 0x00},
    {roster_info, 936, 0x00},   {roster_info, 1070, 0xff},  {roster_info, 1074, 0x04},
    {roster_info, 1091, 0x00},  {roster_info, 1092, 0x00},  {roster_info, 1226, 0xff},
    {roster_info, 1230, 0x04},  {roster_info, 1247, 0x00},  {roster_info, 1248, 0x00},
    {roster_info, 1382, 0xff},  {roster_info, 1386, 0x04},  {roster_info, 1403, 0x00},
    {roster_info, 1404, 0x00},  {roster_info, 1538, 0xff},  {roster_info, 1542, 0x04},
    {roster_info, 1559, 0x00},  {roster_info, 1560, 0x00},  {roster_info, 1694, 0xff},
    {roster_info, 1698, 0x04},  {roster_info, 1715, 0x00},
};

enum RosterCalled : uint8_t { roster_calls_status, roster_calls_clear_chat };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RosterCall {
    RosterCalled called{};
    uint8_t argument_count{};
    RosterRef arguments[2]{};
    RosterRef result{};
};

inline constexpr RosterCall roster_calls[] = {
    {roster_calls_status, 2, {{roster_game, 9220}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 9492}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 9764}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 10036}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 10308}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 10580}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 10852}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 11124}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 11396}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 11668}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 11940}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 9220}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 9492}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 9764}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 10036}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 10308}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 10580}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 10852}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 11124}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 11396}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 11668}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 11940}, {-1, 0}}, {-1, 0}},
    {roster_calls_clear_chat, 0, {}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 9220}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 9492}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 9764}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 10036}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 10308}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 10580}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 10852}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 11124}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 11396}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 11668}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 11940}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 9220}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 9492}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 9764}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 10036}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 10308}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 10580}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 10852}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 11124}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 11396}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 11668}, {-1, 0}}, {-1, 0}},
    {roster_calls_status, 2, {{roster_game, 11940}, {-1, 0}}, {-1, 0}},
};
// End of reference cases syjxyvxkkr.

// Reference cases, generated: set ksmghmkrjt, 14 cases. Do not edit by hand.
enum BattleCensusBuffer : int8_t {
    battle_census_game,
    battle_census_local_seat,
    battle_census_computer_seat
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BattleCensusRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BattleCensusCase {
    const char* name{};
    uint32_t game_first_taken{};
    uint8_t game_first_status{};
    uint8_t game_first_index{};
    uint32_t game_second_taken{};
    uint8_t game_second_status{};
    uint8_t game_second_index{};
    uint32_t game_last_taken{};
    uint8_t game_last_status{};
    uint8_t game_last_index{};
    uint32_t game_spare_taken{};
    uint8_t game_spare_status{};
    uint8_t game_spare_index{};
    uint16_t game_count{};
    uint8_t local_seat_hi{};
    uint8_t computer_seat_hi{};
    BattleCensusRef match_state{};
    int32_t result{};
    /// Index into battle_census_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BattleCensusCase battle_census_cases[] = {
    {"local_and_computer",    1u, 1u, 0u, 1u, 2u, 1u, 0u, 3u, 9u, 0u, 2u, 0u, 0u, 0u, 0u,
     {battle_census_game, 0}, 2,  0,  1},
    {"watching_computer",     1u, 1u, 0u, 1u, 2u, 1u, 0u, 3u, 9u, 0u, 2u, 0u, 0u, 0u, 1u,
     {battle_census_game, 0}, 1,  1,  1},
    {"other_flag",
     1u,
     1u,
     0u,
     1u,
     2u,
     1u,
     0u,
     3u,
     9u,
     0u,
     2u,
     0u,
     65535u,
     0u,
     2u,
     {battle_census_game, 0},
     2,
     2,
     2},
    {"remote",
     1u,
     1u,
     0u,
     1u,
     3u,
     1u,
     0u,
     3u,
     9u,
     0u,
     2u,
     0u,
     65535u,
     0u,
     0u,
     {battle_census_game, 0},
     2,
     4,
     2},
    {"closed",
     1u,
     1u,
     0u,
     1u,
     4u,
     1u,
     0u,
     3u,
     9u,
     0u,
     2u,
     0u,
     65535u,
     0u,
     0u,
     {battle_census_game, 0},
     1,
     6,
     2},
    {"unknown",
     1u,
     1u,
     0u,
     1u,
     0u,
     1u,
     0u,
     3u,
     9u,
     0u,
     2u,
     0u,
     65535u,
     0u,
     0u,
     {battle_census_game, 0},
     1,
     8,
     2},
    {"unassigned",
     1u,
     1u,
     0u,
     1u,
     2u,
     10u,
     0u,
     3u,
     9u,
     0u,
     2u,
     0u,
     65535u,
     0u,
     0u,
     {battle_census_game, 0},
     1,
     10,
     2},
    {"beyond",
     1u,
     1u,
     0u,
     1u,
     2u,
     11u,
     0u,
     3u,
     9u,
     0u,
     2u,
     0u,
     65535u,
     0u,
     0u,
     {battle_census_game, 0},
     2,
     12,
     2},
    {"absent",
     0u,
     1u,
     0u,
     1u,
     2u,
     1u,
     0u,
     3u,
     9u,
     0u,
     2u,
     0u,
     65535u,
     0u,
     0u,
     {battle_census_game, 0},
     1,
     14,
     2},
    {"empty",
     0u,
     1u,
     0u,
     0u,
     2u,
     1u,
     0u,
     3u,
     9u,
     0u,
     2u,
     0u,
     65535u,
     0u,
     0u,
     {battle_census_game, 0},
     0,
     16,
     2},
    {"last",
     1u,
     1u,
     0u,
     1u,
     2u,
     1u,
     2u,
     3u,
     9u,
     0u,
     2u,
     0u,
     65535u,
     0u,
     0u,
     {battle_census_game, 0},
     3,
     18,
     2},
    {"spare",
     1u,
     1u,
     0u,
     1u,
     2u,
     1u,
     0u,
     3u,
     9u,
     1u,
     2u,
     0u,
     65535u,
     0u,
     0u,
     {battle_census_game, 0},
     2,
     20,
     2},
    {"watching_local",        1u, 1u, 0u, 1u, 2u, 1u, 0u, 3u, 9u, 0u, 2u, 0u, 65535u, 1u, 0u,
     {battle_census_game, 0}, 1,  22, 2},
    {"watching_both",         1u, 1u, 0u, 1u, 2u, 1u, 0u, 3u, 9u, 0u, 2u, 0u, 65535u, 1u, 1u,
     {battle_census_game, 0}, 0,  24, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BattleCensusChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BattleCensusChange battle_census_changes[] = {
    {battle_census_game, 12392, 0x02}, {battle_census_game, 12392, 0x02},
    {battle_census_game, 12392, 0x02}, {battle_census_game, 12393, 0x00},
    {battle_census_game, 12392, 0x02}, {battle_census_game, 12393, 0x00},
    {battle_census_game, 12392, 0x01}, {battle_census_game, 12393, 0x00},
    {battle_census_game, 12392, 0x01}, {battle_census_game, 12393, 0x00},
    {battle_census_game, 12392, 0x01}, {battle_census_game, 12393, 0x00},
    {battle_census_game, 12392, 0x02}, {battle_census_game, 12393, 0x00},
    {battle_census_game, 12392, 0x01}, {battle_census_game, 12393, 0x00},
    {battle_census_game, 12392, 0x00}, {battle_census_game, 12393, 0x00},
    {battle_census_game, 12392, 0x03}, {battle_census_game, 12393, 0x00},
    {battle_census_game, 12392, 0x02}, {battle_census_game, 12393, 0x00},
    {battle_census_game, 12392, 0x02}, {battle_census_game, 12393, 0x00},
    {battle_census_game, 12392, 0x02}, {battle_census_game, 12393, 0x00},
};
// End of reference cases ksmghmkrjt.

struct State {
    KingdomsGame game{};
    KingdomsPlayerInfo info[11]{};

    State() {
        for (unsigned i = 0; i < 11; ++i)
            game.players[i].player_info = 11 - i;
        game.mission = 73;
    }
};

/// Applies only the recorded differences, then checks even the unchanged bytes.
template <class Case, class Change, size_t N>
void check_state(
    const State& actual, State& expected, const Case& item, const Change (&changes)[N]
) {
    for (const auto& change : std::span(changes).subspan(item.first_change, item.change_count)) {
        auto bytes = change.buffer == item.match_state.buffer
                         ? std::as_writable_bytes(std::span(&expected.game, 1))
                         : std::as_writable_bytes(std::span(expected.info));
        OA_CHECK(change.buffer == 0 || change.buffer == 1);
        OA_CHECK(change.offset < bytes.size());
        if (change.offset < bytes.size())
            bytes[change.offset] = std::byte{change.value};
    }
    OA_CHECK(std::memcmp(&actual.game, &expected.game, sizeof actual.game) == 0);
    OA_CHECK(std::memcmp(actual.info, expected.info, sizeof actual.info) == 0);
}

enum class Action { status, kind, lookup, chat };

struct Event {
    Action action{};
    int64_t object{};
    uint32_t value{};
    std::string text{};
};

struct Fixture {
    State state{};
    std::vector<Event> calls;
    uint32_t mode{};
    std::string local_text;
    bank::Bank saved{};

    ~Fixture() { bank::bank_destroy(&saved); }

    static KingdomsPlayerInfo* resolve(void* context, oa_ref32 ref) {
        OA_CHECK(ref >= 1 && ref <= 11);
        if (ref < 1 || ref > 11)
            return nullptr;
        return &static_cast<Fixture*>(context)->state.info[11 - ref];
    }

    static void set_status(void* context, KingdomsPlayer& seat, int32_t controller) {
        auto& f = *static_cast<Fixture*>(context);
        const auto slot = static_cast<size_t>(&seat - f.state.game.players);
        const auto position = offsetof(KingdomsGame, players) + slot * sizeof seat;
        std::string account;
        if (auto* accounts = f.saved.accounts) {
            OA_CHECK(accounts->open >= 0 && accounts->open < accounts->count);
            if (accounts->open >= 0 && accounts->open < accounts->count)
                account = accounts->items[accounts->open].name;
        }
        f.calls.push_back(
            {Action::status,
             static_cast<int64_t>(position),
             static_cast<uint32_t>(controller),
             account}
        );
        seat.status = static_cast<uint8_t>(controller);
        if (controller != 3) {
            auto* info = resolve(context, seat.player_info);
            if (info) {
                KingdomsNetPlayerSetup setup{};
                std::memcpy(&setup, info, sizeof setup);
                setup.role = seat.status;
                std::memcpy(info, &setup, sizeof setup);
            }
        }
    }

    static uint32_t kind(void* context, oa_ref32 mission) {
        auto& f = *static_cast<Fixture*>(context);
        OA_CHECK(mission == 73);
        f.calls.push_back({Action::kind, 0, f.mode});
        return f.mode;
    }

    static const char* lookup(void* context, const char* key) {
        auto& f = *static_cast<Fixture*>(context);
        int64_t position = 0;
        for (size_t i = 0; i < 16; ++i) {
            if (key == f.state.game.sides[i].name)
                position =
                    static_cast<int64_t>(offsetof(KingdomsGame, sides) + i * sizeof(KingdomsSide));
        }
        f.calls.push_back({Action::lookup, position, 0, key});
        return f.local_text.c_str();
    }

    static void clear_chat(void* context, KingdomsGame& game) {
        auto& f = *static_cast<Fixture*>(context);
        f.calls.push_back({Action::chat});
        game.ring_write = 0;
        game.ring_read = 0;
    }

    RosterHooks hooks() { return {this, resolve, set_status, kind, lookup, clear_chat}; }
};

void check_battle_census() {
    for (const auto& c : battle_census_cases) {
        Fixture f;
        auto& game = f.state.game;
        game.player_count = c.game_count;
        auto place =
            [&](size_t slot, uint32_t occupied, uint8_t status, uint8_t index, oa_ref32 reference) {
                auto& seat = game.players[slot];
                seat.occupied = occupied;
                seat.status = status;
                seat.index = index;
                seat.player_info = reference;
            };
        const auto local = game.players[0].player_info;
        const auto computer = game.players[1].player_info;
        place(0, c.game_first_taken, c.game_first_status, c.game_first_index, local);
        place(1, c.game_second_taken, c.game_second_status, c.game_second_index, computer);
        place(
            OA_KINGDOMS_PLAYER_COUNT - 1,
            c.game_last_taken,
            c.game_last_status,
            c.game_last_index,
            computer
        );
        place(
            OA_KINGDOMS_PLAYER_COUNT,
            c.game_spare_taken,
            c.game_spare_status,
            c.game_spare_index,
            computer
        );
        f.state.info[0].flags_hi = c.local_seat_hi;
        f.state.info[1].flags_hi = c.computer_seat_hi;
        State expected = f.state;
        OA_CHECK(net_count_battle_players(game, f.hooks()) == c.result);
        check_state(f.state, expected, c, battle_census_changes);
    }
}

void check_named_seats() {
    for (const auto& item : named_cases) {
        Fixture f;
        auto& game = f.state.game;
        auto& seat = game.players[item.slot];
        if (item.slot >= 9) {
            const auto ref = seat.player_info;
            std::memset(&seat, 0xa5, sizeof seat);
            seat.player_info = ref;
        } else {
            std::memset(seat.name, 0xa5, sizeof seat.name);
        }
        std::memset(f.state.info, 0xa5, sizeof f.state.info);
        auto& info = f.state.info[item.slot];
        info.side = 5;
        info.session_flags = 0xff;
        game.mission_script = item.game_script;
        std::memcpy(game.sides[item.side < 0 ? 5 : item.side].name, "Faction", 8);
        f.mode = item.mode_value;
        const char* source = reinterpret_cast<const char*>(item.source_text);
        f.local_text = source;
        State expected = f.state;
        net_init_named_seat(
            game,
            item.slot,
            item.controller,
            item.side,
            item.given.buffer == named_source ? source : nullptr,
            item.profile.buffer == named_source ? source : nullptr,
            f.hooks()
        );
        check_state(f.state, expected, item, named_changes);
        size_t next = 0;
        for (const auto& call : std::span(named_calls).subspan(item.first_call, item.call_count)) {
            if (call.called == named_calls_copy) {
                OA_CHECK(
                    call.arguments[0].offset ==
                    static_cast<int64_t>(
                        offsetof(KingdomsGame, players) + item.slot * sizeof seat +
                        offsetof(KingdomsPlayer, name)
                    )
                );
                OA_CHECK(call.arguments[1].buffer == named_source);
                OA_CHECK(call.arguments[2].offset == 16);
                continue;
            }
            OA_CHECK(next < f.calls.size());
            if (next >= f.calls.size())
                break;
            const Event& event = f.calls[next++];
            if (call.called == named_calls_kind) {
                OA_CHECK(event.action == Action::kind && event.value == call.result.offset);
            } else if (call.called == named_calls_status) {
                OA_CHECK(
                    event.action == Action::status && event.object == call.arguments[0].offset
                );
                OA_CHECK(event.value == call.arguments[1].offset);
            } else {
                OA_CHECK(
                    event.action == Action::lookup && event.object == call.arguments[0].offset
                );
                OA_CHECK(
                    event.text == (call.arguments[0].buffer == named_game ? "Faction" : "Player")
                );
            }
        }
        OA_CHECK(next == f.calls.size());
    }
}

void check_reset() {
    for (const auto& item : roster_cases) {
        Fixture f;
        auto& game = f.state.game;
        game.ring_write = game.ring_read = 0x5555;
        game.local_seat = game.periodic_seat = 0x55;
        RosterAssignments assignments{};
        assignments.before_seats[55] = assignments.after_seats[0] = 0x55;
        std::memset(assignments.seats, 0x55, sizeof assignments.seats);
        std::memcpy(game.block_after_input_block, &assignments, sizeof assignments);
        for (auto& seat : game.players) {
            seat.occupied = 0x55;
            seat.float_object = 0x55000000;
        }
        for (auto& info : f.state.info) {
            std::memset(&info, 0x55, 1);
            info.flags_hi = 0x55;
        }
        State expected = f.state;
        net_reset_player_roster(game, item.options_keep, f.hooks());
        check_state(f.state, expected, item, roster_changes);
        OA_CHECK(f.calls.size() == item.call_count);
        for (size_t i = 0; i < item.call_count && i < f.calls.size(); ++i) {
            const auto& call = roster_calls[item.first_call + i];
            const auto& event = f.calls[i];
            if (call.called == roster_calls_status) {
                OA_CHECK(event.action == Action::status);
                OA_CHECK(
                    event.object == call.arguments[0].offset &&
                    event.value == call.arguments[1].offset
                );
            } else {
                OA_CHECK(event.action == Action::chat);
            }
        }
    }
}

void check_controllers() {
    for (const auto& item : controllers_cases) {
        Fixture f;
        f.mode = item.mode_value;
        auto& game = f.state.game;
        for (auto& seat : game.players)
            seat.status = 0x77;
        auto& computer = game.players[item.settings_slot];
        std::memset(computer.name, 0x55, sizeof computer.name);
        std::memset(f.state.info, 0x55, sizeof f.state.info);
        OA_CHECK(bank::bank_reset(&f.saved));
        const auto calls = std::span(controllers_calls).subspan(item.first_call, item.call_count);
        int account = -1;
        for (const auto& call : calls) {
            if (call.called == controllers_calls_open_account) {
                ++account;
                if (call.result.offset) {
                    const auto key = "Player" + std::to_string(account);
                    OA_CHECK(!bank::bank_open_account(&f.saved, key.c_str()));
                }
            } else if (call.called == controllers_calls_controller) {
                if (call.result.offset != 0)
                    OA_CHECK(
                        bank::bank_set_int(
                            &f.saved, "Controller", static_cast<int32_t>(call.result.offset)
                        )
                    );
                if (account == item.settings_slot) {
                    if (item.settings_has_name)
                        OA_CHECK(
                            bank::bank_set_text(
                                &f.saved, "Name", reinterpret_cast<const char*>(item.label_text)
                            )
                        );
                    if (item.settings_has_side)
                        OA_CHECK(
                            bank::bank_set_text(
                                &f.saved, "Side", reinterpret_cast<const char*>(item.side_text)
                            )
                        );
                }
            }
        }
        State expected = f.state;
        net_load_seat_controllers(game, f.saved, f.hooks());
        check_state(f.state, expected, item, controllers_changes);
        OA_CHECK(f.saved.accounts->count == 10);
        size_t next = 0;
        account = -1;
        for (const auto& call : calls) {
            if (call.called == controllers_calls_copy || call.called == controllers_calls_read_text)
                continue;
            if (call.called == controllers_calls_open_account) {
                ++account;
                if (call.result.offset)
                    continue;
            }
            OA_CHECK(next < f.calls.size());
            if (next >= f.calls.size())
                break;
            const auto& event = f.calls[next++];
            if (call.called == controllers_calls_kind) {
                OA_CHECK(event.action == Action::kind && event.value == call.result.offset);
            } else {
                OA_CHECK(event.action == Action::status && event.value == call.result.offset);
                OA_CHECK(event.text == "Player" + std::to_string(account));
            }
        }
        OA_CHECK(next == f.calls.size());
    }
}

#ifndef _WIN32
void check_invalid_inputs() {
    constexpr const char* diagnostics[] = {
        "set_status",
        "info_for",
        "sim_mission_first_dword",
        "lookup_sorted_string",
        "clear_chat",
        "info_for",
        "seat index",
        "side name"
    };
    for (size_t failure = 0; failure < std::size(diagnostics); ++failure) {
        int channel[2]{};
        if (pipe(channel) != 0) {
            OA_CHECK(false);
            return;
        }
        const auto child = fork();
        OA_CHECK(child >= 0);
        if (child < 0) {
            close(channel[0]);
            close(channel[1]);
            return;
        }
        if (!child) {
            close(channel[0]);
            if (dup2(channel[1], STDERR_FILENO) == -1)
                _exit(1);
            close(channel[1]);
            Fixture f;
            f.mode = 1;
            auto hooks = f.hooks();
            switch (failure) {
            case 0:
                hooks.set_status = nullptr;
                break;
            case 1:
                hooks.info_for = nullptr;
                break;
            case 2:
                hooks.mission_kind = nullptr;
                break;
            case 3:
                hooks.lookup = nullptr;
                break;
            case 4:
                hooks.clear_chat = nullptr;
                net_reset_player_roster(f.state.game, 0, hooks);
                break;
            case 5:
                hooks.info_for = [](void*, oa_ref32) -> KingdomsPlayerInfo* { return nullptr; };
                break;
            }
            net_init_named_seat(
                f.state.game,
                failure == 6 ? 11 : 0,
                2,
                failure == 7 ? 16 : 0,
                nullptr,
                nullptr,
                hooks
            );
            _exit(0);
        }
        close(channel[1]);
        std::string diagnostic;
        char buffer[256];
        for (;;) {
            const auto bytes = read(channel[0], buffer, sizeof buffer);
            if (bytes <= 0)
                break;
            diagnostic.append(buffer, static_cast<size_t>(bytes));
        }
        close(channel[0]);
        OA_CHECK(diagnostic == std::string("not implemented: ") + diagnostics[failure] + "\n");
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    }
}
#endif

} // namespace

int main() {
    check_battle_census();
    check_named_seats();
    check_reset();
    check_controllers();
#ifndef _WIN32
    check_invalid_inputs();
#endif
    return oa::test::check_exit_status();
}
