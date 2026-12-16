// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mission startup, its load progress and the order of the match services.
#include "mission_fixture.hpp"
#include "oa/kingdoms/sim/core.hpp"
#include "oa/test/check.hpp"

#include <bit>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace {
// Reference cases, generated: set qgymjwhpqr, 6 cases. Do not edit by hand.
enum StartupBuffer : int8_t { startup_game, startup_holder, startup_settings, startup_mission };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartupRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StartupCase {
    StartupRef game_mission{};
    uint32_t game_command{};
    uint16_t game_link{};
    uint32_t game_tick{};
    StartupRef holder_settings{};
    uint8_t settings_disable{};
    int32_t mission_kind{};
    StartupRef match{};
    StartupRef options{};
    /// Index into startup_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into startup_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StartupCase startup_cases[] = {
    {{startup_mission, 0},
     4294967295u,
     65535u,
     2601723315u,
     {startup_settings, 0},
     1u,
     1,
     {startup_game, 0},
     {startup_holder, 0},
     0,
     80,
     0,
     33},
    {{startup_mission, 0},
     0u,
     0u,
     1361959223u,
     {startup_settings, 0},
     1u,
     2,
     {startup_game, 0},
     {startup_holder, 0},
     80,
     78,
     33,
     33},
    {{startup_mission, 0},
     64u,
     2u,
     2143222275u,
     {startup_settings, 0},
     0u,
     3,
     {startup_game, 0},
     {startup_holder, 0},
     158,
     80,
     66,
     33},
    {{startup_mission, 0},
     128u,
     4u,
     4146626660u,
     {startup_settings, 0},
     255u,
     1,
     {startup_game, 0},
     {startup_holder, 0},
     238,
     80,
     99,
     33},
    {{startup_mission, 0},
     192u,
     16u,
     691690634u,
     {startup_settings, 0},
     0u,
     0,
     {startup_game, 0},
     {startup_holder, 0},
     318,
     80,
     132,
     33},
    {{startup_mission, 0},
     305419896u,
     43981u,
     209630052u,
     {startup_settings, 0},
     2u,
     257,
     {startup_game, 0},
     {startup_holder, 0},
     398,
     80,
     165,
     33},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StartupChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StartupChange startup_changes[] = {
    {startup_game, 24, 0x00},     {startup_game, 25, 0x00},     {startup_game, 26, 0x02},
    {startup_game, 27, 0x00},     {startup_game, 28, 0x60},     {startup_game, 29, 0x09},
    {startup_game, 30, 0x02},     {startup_game, 31, 0x00},     {startup_game, 32, 0xa0},
    {startup_game, 33, 0x0f},     {startup_game, 34, 0x02},     {startup_game, 35, 0x00},
    {startup_game, 9448, 0x00},   {startup_game, 9449, 0x00},   {startup_game, 9450, 0x00},
    {startup_game, 9451, 0x00},   {startup_game, 9720, 0x00},   {startup_game, 9721, 0x00},
    {startup_game, 9722, 0x00},   {startup_game, 9723, 0x00},   {startup_game, 9992, 0x00},
    {startup_game, 9993, 0x00},   {startup_game, 9994, 0x00},   {startup_game, 9995, 0x00},
    {startup_game, 10264, 0x00},  {startup_game, 10265, 0x00},  {startup_game, 10266, 0x00},
    {startup_game, 10267, 0x00},  {startup_game, 10536, 0x00},  {startup_game, 10537, 0x00},
    {startup_game, 10538, 0x00},  {startup_game, 10539, 0x00},  {startup_game, 10808, 0x00},
    {startup_game, 10809, 0x00},  {startup_game, 10810, 0x00},  {startup_game, 10811, 0x00},
    {startup_game, 11080, 0x00},  {startup_game, 11081, 0x00},  {startup_game, 11082, 0x00},
    {startup_game, 11083, 0x00},  {startup_game, 11352, 0x00},  {startup_game, 11353, 0x00},
    {startup_game, 11354, 0x00},  {startup_game, 11355, 0x00},  {startup_game, 11624, 0x00},
    {startup_game, 11625, 0x00},  {startup_game, 11626, 0x00},  {startup_game, 11627, 0x00},
    {startup_game, 11896, 0x00},  {startup_game, 11897, 0x00},  {startup_game, 11898, 0x00},
    {startup_game, 11899, 0x00},  {startup_game, 12402, 0xff},  {startup_game, 95698, 0x64},
    {startup_game, 95780, 0x00},  {startup_game, 95781, 0x00},  {startup_game, 95782, 0xff},
    {startup_game, 95783, 0xff},  {startup_game, 95788, 0x01},  {startup_game, 95789, 0x00},
    {startup_game, 95790, 0x00},  {startup_game, 95795, 0x3f},  {startup_game, 106292, 0x6b},
    {startup_game, 106293, 0xc7}, {startup_game, 106294, 0x45}, {startup_game, 106295, 0xe4},
    {startup_game, 106308, 0x00}, {startup_game, 106309, 0x00}, {startup_game, 106310, 0x00},
    {startup_game, 106311, 0x00}, {startup_game, 106328, 0x00}, {startup_game, 106329, 0x00},
    {startup_game, 106330, 0x00}, {startup_game, 106331, 0x00}, {startup_game, 106332, 0x88},
    {startup_game, 106333, 0x13}, {startup_game, 106334, 0x00}, {startup_game, 106335, 0x00},
    {startup_game, 106388, 0xe9}, {startup_game, 106390, 0x00}, {startup_game, 24, 0x00},
    {startup_game, 25, 0xd0},     {startup_game, 26, 0x04},     {startup_game, 27, 0x00},
    {startup_game, 28, 0x60},     {startup_game, 29, 0xd9},     {startup_game, 30, 0x04},
    {startup_game, 31, 0x00},     {startup_game, 32, 0xa0},     {startup_game, 33, 0xdf},
    {startup_game, 34, 0x04},     {startup_game, 35, 0x00},     {startup_game, 9448, 0x00},
    {startup_game, 9449, 0x00},   {startup_game, 9450, 0x00},   {startup_game, 9451, 0x00},
    {startup_game, 9720, 0x00},   {startup_game, 9721, 0x00},   {startup_game, 9722, 0x00},
    {startup_game, 9723, 0x00},   {startup_game, 9992, 0x00},   {startup_game, 9993, 0x00},
    {startup_game, 9994, 0x00},   {startup_game, 9995, 0x00},   {startup_game, 10264, 0x00},
    {startup_game, 10265, 0x00},  {startup_game, 10266, 0x00},  {startup_game, 10267, 0x00},
    {startup_game, 10536, 0x00},  {startup_game, 10537, 0x00},  {startup_game, 10538, 0x00},
    {startup_game, 10539, 0x00},  {startup_game, 10808, 0x00},  {startup_game, 10809, 0x00},
    {startup_game, 10810, 0x00},  {startup_game, 10811, 0x00},  {startup_game, 11080, 0x00},
    {startup_game, 11081, 0x00},  {startup_game, 11082, 0x00},  {startup_game, 11083, 0x00},
    {startup_game, 11352, 0x00},  {startup_game, 11353, 0x00},  {startup_game, 11354, 0x00},
    {startup_game, 11355, 0x00},  {startup_game, 11624, 0x00},  {startup_game, 11625, 0x00},
    {startup_game, 11626, 0x00},  {startup_game, 11627, 0x00},  {startup_game, 11896, 0x00},
    {startup_game, 11897, 0x00},  {startup_game, 11898, 0x00},  {startup_game, 11899, 0x00},
    {startup_game, 12402, 0xff},  {startup_game, 95698, 0x64},  {startup_game, 95780, 0x00},
    {startup_game, 95781, 0x00},  {startup_game, 95782, 0xff},  {startup_game, 95783, 0xff},
    {startup_game, 95788, 0x01},  {startup_game, 95789, 0x00},  {startup_game, 95790, 0x00},
    {startup_game, 106292, 0x6b}, {startup_game, 106293, 0x23}, {startup_game, 106294, 0x6e},
    {startup_game, 106295, 0x73}, {startup_game, 106308, 0x00}, {startup_game, 106309, 0x00},
    {startup_game, 106310, 0x00}, {startup_game, 106311, 0x00}, {startup_game, 106328, 0x00},
    {startup_game, 106329, 0x00}, {startup_game, 106330, 0x00}, {startup_game, 106331, 0x00},
    {startup_game, 106332, 0x88}, {startup_game, 106333, 0x13}, {startup_game, 106334, 0x00},
    {startup_game, 106335, 0x00}, {startup_game, 106390, 0x00}, {startup_game, 24, 0x00},
    {startup_game, 25, 0x00},     {startup_game, 26, 0x0d},     {startup_game, 27, 0x00},
    {startup_game, 28, 0x60},     {startup_game, 29, 0x09},     {startup_game, 30, 0x0d},
    {startup_game, 31, 0x00},     {startup_game, 32, 0xa0},     {startup_game, 33, 0x0f},
    {startup_game, 34, 0x0d},     {startup_game, 35, 0x00},     {startup_game, 9448, 0x00},
    {startup_game, 9449, 0x00},   {startup_game, 9450, 0x00},   {startup_game, 9451, 0x00},
    {startup_game, 9720, 0x00},   {startup_game, 9721, 0x00},   {startup_game, 9722, 0x00},
    {startup_game, 9723, 0x00},   {startup_game, 9992, 0x00},   {startup_game, 9993, 0x00},
    {startup_game, 9994, 0x00},   {startup_game, 9995, 0x00},   {startup_game, 10264, 0x00},
    {startup_game, 10265, 0x00},  {startup_game, 10266, 0x00},  {startup_game, 10267, 0x00},
    {startup_game, 10536, 0x00},  {startup_game, 10537, 0x00},  {startup_game, 10538, 0x00},
    {startup_game, 10539, 0x00},  {startup_game, 10808, 0x00},  {startup_game, 10809, 0x00},
    {startup_game, 10810, 0x00},  {startup_game, 10811, 0x00},  {startup_game, 11080, 0x00},
    {startup_game, 11081, 0x00},  {startup_game, 11082, 0x00},  {startup_game, 11083, 0x00},
    {startup_game, 11352, 0x00},  {startup_game, 11353, 0x00},  {startup_game, 11354, 0x00},
    {startup_game, 11355, 0x00},  {startup_game, 11624, 0x00},  {startup_game, 11625, 0x00},
    {startup_game, 11626, 0x00},  {startup_game, 11627, 0x00},  {startup_game, 11896, 0x00},
    {startup_game, 11897, 0x00},  {startup_game, 11898, 0x00},  {startup_game, 11899, 0x00},
    {startup_game, 12402, 0xff},  {startup_game, 95698, 0x64},  {startup_game, 95780, 0x00},
    {startup_game, 95781, 0x00},  {startup_game, 95782, 0xff},  {startup_game, 95783, 0xff},
    {startup_game, 95788, 0x01},  {startup_game, 95789, 0x00},  {startup_game, 95790, 0x00},
    {startup_game, 95795, 0x00},  {startup_game, 106292, 0x81}, {startup_game, 106293, 0x9b},
    {startup_game, 106294, 0x0e}, {startup_game, 106295, 0x32}, {startup_game, 106308, 0x00},
    {startup_game, 106309, 0x00}, {startup_game, 106310, 0x00}, {startup_game, 106311, 0x00},
    {startup_game, 106328, 0x00}, {startup_game, 106329, 0x00}, {startup_game, 106330, 0x00},
    {startup_game, 106331, 0x00}, {startup_game, 106332, 0x88}, {startup_game, 106333, 0x13},
    {startup_game, 106334, 0x00}, {startup_game, 106335, 0x00}, {startup_game, 106388, 0x00},
    {startup_game, 106390, 0x00}, {startup_game, 24, 0x00},     {startup_game, 25, 0xc0},
    {startup_game, 26, 0x0a},     {startup_game, 27, 0x00},     {startup_game, 28, 0x60},
    {startup_game, 29, 0xc9},     {startup_game, 30, 0x0a},     {startup_game, 31, 0x00},
    {startup_game, 32, 0xa0},     {startup_game, 33, 0xcf},     {startup_game, 34, 0x0a},
    {startup_game, 35, 0x00},     {startup_game, 9448, 0x00},   {startup_game, 9449, 0x00},
    {startup_game, 9450, 0x00},   {startup_game, 9451, 0x00},   {startup_game, 9720, 0x00},
    {startup_game, 9721, 0x00},   {startup_game, 9722, 0x00},   {startup_game, 9723, 0x00},
    {startup_game, 9992, 0x00},   {startup_game, 9993, 0x00},   {startup_game, 9994, 0x00},
    {startup_game, 9995, 0x00},   {startup_game, 10264, 0x00},  {startup_game, 10265, 0x00},
    {startup_game, 10266, 0x00},  {startup_game, 10267, 0x00},  {startup_game, 10536, 0x00},
    {startup_game, 10537, 0x00},  {startup_game, 10538, 0x00},  {startup_game, 10539, 0x00},
    {startup_game, 10808, 0x00},  {startup_game, 10809, 0x00},  {startup_game, 10810, 0x00},
    {startup_game, 10811, 0x00},  {startup_game, 11080, 0x00},  {startup_game, 11081, 0x00},
    {startup_game, 11082, 0x00},  {startup_game, 11083, 0x00},  {startup_game, 11352, 0x00},
    {startup_game, 11353, 0x00},  {startup_game, 11354, 0x00},  {startup_game, 11355, 0x00},
    {startup_game, 11624, 0x00},  {startup_game, 11625, 0x00},  {startup_game, 11626, 0x00},
    {startup_game, 11627, 0x00},  {startup_game, 11896, 0x00},  {startup_game, 11897, 0x00},
    {startup_game, 11898, 0x00},  {startup_game, 11899, 0x00},  {startup_game, 12402, 0xff},
    {startup_game, 95698, 0x64},  {startup_game, 95780, 0x00},  {startup_game, 95781, 0x00},
    {startup_game, 95782, 0xff},  {startup_game, 95783, 0xff},  {startup_game, 95788, 0x01},
    {startup_game, 95789, 0x00},  {startup_game, 95790, 0x00},  {startup_game, 95795, 0x00},
    {startup_game, 106292, 0xb1}, {startup_game, 106293, 0x54}, {startup_game, 106294, 0x1c},
    {startup_game, 106295, 0x51}, {startup_game, 106308, 0x00}, {startup_game, 106309, 0x00},
    {startup_game, 106310, 0x00}, {startup_game, 106311, 0x00}, {startup_game, 106328, 0x00},
    {startup_game, 106329, 0x00}, {startup_game, 106330, 0x00}, {startup_game, 106331, 0x00},
    {startup_game, 106332, 0x88}, {startup_game, 106333, 0x13}, {startup_game, 106334, 0x00},
    {startup_game, 106335, 0x00}, {startup_game, 106388, 0x00}, {startup_game, 106390, 0x00},
    {startup_game, 24, 0x00},     {startup_game, 25, 0x40},     {startup_game, 26, 0x06},
    {startup_game, 27, 0x00},     {startup_game, 28, 0x60},     {startup_game, 29, 0x49},
    {startup_game, 30, 0x06},     {startup_game, 31, 0x00},     {startup_game, 32, 0xa0},
    {startup_game, 33, 0x4f},     {startup_game, 34, 0x06},     {startup_game, 35, 0x00},
    {startup_game, 9448, 0x00},   {startup_game, 9449, 0x00},   {startup_game, 9450, 0x00},
    {startup_game, 9451, 0x00},   {startup_game, 9720, 0x00},   {startup_game, 9721, 0x00},
    {startup_game, 9722, 0x00},   {startup_game, 9723, 0x00},   {startup_game, 9992, 0x00},
    {startup_game, 9993, 0x00},   {startup_game, 9994, 0x00},   {startup_game, 9995, 0x00},
    {startup_game, 10264, 0x00},  {startup_game, 10265, 0x00},  {startup_game, 10266, 0x00},
    {startup_game, 10267, 0x00},  {startup_game, 10536, 0x00},  {startup_game, 10537, 0x00},
    {startup_game, 10538, 0x00},  {startup_game, 10539, 0x00},  {startup_game, 10808, 0x00},
    {startup_game, 10809, 0x00},  {startup_game, 10810, 0x00},  {startup_game, 10811, 0x00},
    {startup_game, 11080, 0x00},  {startup_game, 11081, 0x00},  {startup_game, 11082, 0x00},
    {startup_game, 11083, 0x00},  {startup_game, 11352, 0x00},  {startup_game, 11353, 0x00},
    {startup_game, 11354, 0x00},  {startup_game, 11355, 0x00},  {startup_game, 11624, 0x00},
    {startup_game, 11625, 0x00},  {startup_game, 11626, 0x00},  {startup_game, 11627, 0x00},
    {startup_game, 11896, 0x00},  {startup_game, 11897, 0x00},  {startup_game, 11898, 0x00},
    {startup_game, 11899, 0x00},  {startup_game, 12402, 0xff},  {startup_game, 95698, 0x64},
    {startup_game, 95780, 0x00},  {startup_game, 95781, 0x00},  {startup_game, 95782, 0xff},
    {startup_game, 95783, 0xff},  {startup_game, 95788, 0x01},  {startup_game, 95789, 0x00},
    {startup_game, 95790, 0x00},  {startup_game, 95795, 0x00},  {startup_game, 106292, 0xe2},
    {startup_game, 106293, 0x35}, {startup_game, 106294, 0x17}, {startup_game, 106295, 0x0c},
    {startup_game, 106308, 0x00}, {startup_game, 106309, 0x00}, {startup_game, 106310, 0x00},
    {startup_game, 106311, 0x00}, {startup_game, 106328, 0x00}, {startup_game, 106329, 0x00},
    {startup_game, 106330, 0x00}, {startup_game, 106331, 0x00}, {startup_game, 106332, 0x88},
    {startup_game, 106333, 0x13}, {startup_game, 106334, 0x00}, {startup_game, 106335, 0x00},
    {startup_game, 106388, 0x00}, {startup_game, 106390, 0x00}, {startup_game, 24, 0x00},
    {startup_game, 25, 0xd0},     {startup_game, 26, 0x03},     {startup_game, 27, 0x00},
    {startup_game, 28, 0x60},     {startup_game, 29, 0xd9},     {startup_game, 30, 0x03},
    {startup_game, 31, 0x00},     {startup_game, 32, 0xa0},     {startup_game, 33, 0xdf},
    {startup_game, 34, 0x03},     {startup_game, 35, 0x00},     {startup_game, 9448, 0x00},
    {startup_game, 9449, 0x00},   {startup_game, 9450, 0x00},   {startup_game, 9451, 0x00},
    {startup_game, 9720, 0x00},   {startup_game, 9721, 0x00},   {startup_game, 9722, 0x00},
    {startup_game, 9723, 0x00},   {startup_game, 9992, 0x00},   {startup_game, 9993, 0x00},
    {startup_game, 9994, 0x00},   {startup_game, 9995, 0x00},   {startup_game, 10264, 0x00},
    {startup_game, 10265, 0x00},  {startup_game, 10266, 0x00},  {startup_game, 10267, 0x00},
    {startup_game, 10536, 0x00},  {startup_game, 10537, 0x00},  {startup_game, 10538, 0x00},
    {startup_game, 10539, 0x00},  {startup_game, 10808, 0x00},  {startup_game, 10809, 0x00},
    {startup_game, 10810, 0x00},  {startup_game, 10811, 0x00},  {startup_game, 11080, 0x00},
    {startup_game, 11081, 0x00},  {startup_game, 11082, 0x00},  {startup_game, 11083, 0x00},
    {startup_game, 11352, 0x00},  {startup_game, 11353, 0x00},  {startup_game, 11354, 0x00},
    {startup_game, 11355, 0x00},  {startup_game, 11624, 0x00},  {startup_game, 11625, 0x00},
    {startup_game, 11626, 0x00},  {startup_game, 11627, 0x00},  {startup_game, 11896, 0x00},
    {startup_game, 11897, 0x00},  {startup_game, 11898, 0x00},  {startup_game, 11899, 0x00},
    {startup_game, 12402, 0xff},  {startup_game, 95698, 0x64},  {startup_game, 95780, 0x00},
    {startup_game, 95781, 0x00},  {startup_game, 95782, 0xff},  {startup_game, 95783, 0xff},
    {startup_game, 95788, 0x01},  {startup_game, 95789, 0x00},  {startup_game, 95790, 0x00},
    {startup_game, 95795, 0x38},  {startup_game, 106292, 0x43}, {startup_game, 106293, 0x03},
    {startup_game, 106294, 0xda}, {startup_game, 106295, 0x5d}, {startup_game, 106308, 0x00},
    {startup_game, 106309, 0x00}, {startup_game, 106310, 0x00}, {startup_game, 106311, 0x00},
    {startup_game, 106328, 0x00}, {startup_game, 106329, 0x00}, {startup_game, 106330, 0x00},
    {startup_game, 106331, 0x00}, {startup_game, 106332, 0x88}, {startup_game, 106333, 0x13},
    {startup_game, 106334, 0x00}, {startup_game, 106335, 0x00}, {startup_game, 106388, 0xc9},
    {startup_game, 106390, 0x00},
};

enum StartupCalled : uint8_t {
    startup_calls_ring,
    startup_calls_script,
    startup_calls_textures,
    startup_calls_features,
    startup_calls_enable,
    startup_calls_samples,
    startup_calls_emitters,
    startup_calls_seats,
    startup_calls_effects,
    startup_calls_explosions,
    startup_calls_sounds,
    startup_calls_shots,
    startup_calls_terrain,
    startup_calls_camera,
    startup_calls_movement,
    startup_calls_pool,
    startup_calls_wrecks,
    startup_calls_close,
    startup_calls_paths,
    startup_calls_wind,
    startup_calls_points,
    startup_calls_clock,
    startup_calls_speed,
    startup_calls_radar,
    startup_calls_blips,
    startup_calls_resources,
    startup_calls_alliances,
    startup_calls_search,
    startup_calls_manager,
    startup_calls_commands,
    startup_calls_startup
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StartupCall {
    StartupCalled called{};
    uint8_t argument_count{};
    StartupRef arguments[2]{};
    StartupRef result{};
};

inline constexpr StartupCall startup_calls[] = {
    {startup_calls_ring, 0, {}, {-1, 0}},
    {startup_calls_script, 1, {{-1, 0}}, {-1, 0}},
    {startup_calls_textures, 0, {}, {-1, 0}},
    {startup_calls_features, 0, {}, {-1, 0}},
    {startup_calls_enable, 0, {}, {-1, 0}},
    {startup_calls_samples, 0, {}, {-1, 0}},
    {startup_calls_emitters, 0, {}, {-1, 0}},
    {startup_calls_seats, 0, {}, {-1, 0}},
    {startup_calls_effects, 0, {}, {-1, 0}},
    {startup_calls_explosions, 0, {}, {-1, 0}},
    {startup_calls_sounds, 0, {}, {-1, 0}},
    {startup_calls_shots, 0, {}, {-1, 0}},
    {startup_calls_terrain, 0, {}, {-1, 0}},
    {startup_calls_camera, 0, {}, {-1, 0}},
    {startup_calls_movement, 0, {}, {-1, 0}},
    {startup_calls_pool, 0, {}, {-1, 0}},
    {startup_calls_wrecks, 0, {}, {-1, 0}},
    {startup_calls_close, 0, {}, {-1, 0}},
    {startup_calls_paths, 0, {}, {-1, 0}},
    {startup_calls_wind, 0, {}, {-1, 0}},
    {startup_calls_points, 2, {{-3, 0}, {-1, 2400}}, {-1, 131072}},
    {startup_calls_points, 2, {{-3, 0}, {-1, 1600}}, {-1, 133472}},
    {startup_calls_points, 2, {{-3, 0}, {-1, 160}}, {-1, 135072}},
    {startup_calls_clock, 0, {}, {-1, 3829778283}},
    {startup_calls_speed, 0, {}, {-1, 0}},
    {startup_calls_radar, 0, {}, {-1, 0}},
    {startup_calls_blips, 0, {}, {-1, 0}},
    {startup_calls_resources, 0, {}, {-1, 0}},
    {startup_calls_alliances, 0, {}, {-1, 0}},
    {startup_calls_search, 0, {}, {-1, 0}},
    {startup_calls_manager, 0, {}, {-1, 0}},
    {startup_calls_commands, 0, {}, {-1, 0}},
    {startup_calls_startup, 0, {}, {-1, 0}},
    {startup_calls_ring, 0, {}, {-1, 0}},
    {startup_calls_script, 1, {{startup_settings, 1}}, {-1, 0}},
    {startup_calls_textures, 0, {}, {-1, 0}},
    {startup_calls_features, 0, {}, {-1, 0}},
    {startup_calls_enable, 0, {}, {-1, 0}},
    {startup_calls_samples, 0, {}, {-1, 0}},
    {startup_calls_emitters, 0, {}, {-1, 0}},
    {startup_calls_seats, 0, {}, {-1, 0}},
    {startup_calls_effects, 0, {}, {-1, 0}},
    {startup_calls_explosions, 0, {}, {-1, 0}},
    {startup_calls_sounds, 0, {}, {-1, 0}},
    {startup_calls_shots, 0, {}, {-1, 0}},
    {startup_calls_terrain, 0, {}, {-1, 0}},
    {startup_calls_camera, 0, {}, {-1, 0}},
    {startup_calls_movement, 0, {}, {-1, 0}},
    {startup_calls_pool, 0, {}, {-1, 0}},
    {startup_calls_wrecks, 0, {}, {-1, 0}},
    {startup_calls_close, 0, {}, {-1, 0}},
    {startup_calls_paths, 0, {}, {-1, 0}},
    {startup_calls_wind, 0, {}, {-1, 0}},
    {startup_calls_points, 2, {{-3, 0}, {-1, 2400}}, {-1, 315392}},
    {startup_calls_points, 2, {{-3, 0}, {-1, 1600}}, {-1, 317792}},
    {startup_calls_points, 2, {{-3, 0}, {-1, 160}}, {-1, 319392}},
    {startup_calls_clock, 0, {}, {-1, 1936597867}},
    {startup_calls_speed, 0, {}, {-1, 0}},
    {startup_calls_radar, 0, {}, {-1, 0}},
    {startup_calls_blips, 0, {}, {-1, 0}},
    {startup_calls_resources, 0, {}, {-1, 0}},
    {startup_calls_alliances, 0, {}, {-1, 0}},
    {startup_calls_search, 0, {}, {-1, 0}},
    {startup_calls_manager, 0, {}, {-1, 0}},
    {startup_calls_commands, 0, {}, {-1, 0}},
    {startup_calls_startup, 0, {}, {-1, 0}},
    {startup_calls_ring, 0, {}, {-1, 0}},
    {startup_calls_script, 1, {{startup_settings, 0}}, {-1, 0}},
    {startup_calls_textures, 0, {}, {-1, 0}},
    {startup_calls_features, 0, {}, {-1, 0}},
    {startup_calls_enable, 0, {}, {-1, 0}},
    {startup_calls_samples, 0, {}, {-1, 0}},
    {startup_calls_emitters, 0, {}, {-1, 0}},
    {startup_calls_seats, 0, {}, {-1, 0}},
    {startup_calls_effects, 0, {}, {-1, 0}},
    {startup_calls_explosions, 0, {}, {-1, 0}},
    {startup_calls_sounds, 0, {}, {-1, 0}},
    {startup_calls_shots, 0, {}, {-1, 0}},
    {startup_calls_terrain, 0, {}, {-1, 0}},
    {startup_calls_camera, 0, {}, {-1, 0}},
    {startup_calls_movement, 0, {}, {-1, 0}},
    {startup_calls_pool, 0, {}, {-1, 0}},
    {startup_calls_wrecks, 0, {}, {-1, 0}},
    {startup_calls_close, 0, {}, {-1, 0}},
    {startup_calls_paths, 0, {}, {-1, 0}},
    {startup_calls_wind, 0, {}, {-1, 0}},
    {startup_calls_points, 2, {{-3, 0}, {-1, 2400}}, {-1, 851968}},
    {startup_calls_points, 2, {{-3, 0}, {-1, 1600}}, {-1, 854368}},
    {startup_calls_points, 2, {{-3, 0}, {-1, 160}}, {-1, 855968}},
    {startup_calls_clock, 0, {}, {-1, 839818113}},
    {startup_calls_speed, 0, {}, {-1, 0}},
    {startup_calls_radar, 0, {}, {-1, 0}},
    {startup_calls_blips, 0, {}, {-1, 0}},
    {startup_calls_resources, 0, {}, {-1, 0}},
    {startup_calls_alliances, 0, {}, {-1, 0}},
    {startup_calls_search, 0, {}, {-1, 0}},
    {startup_calls_manager, 0, {}, {-1, 0}},
    {startup_calls_commands, 0, {}, {-1, 0}},
    {startup_calls_startup, 0, {}, {-1, 0}},
    {startup_calls_ring, 0, {}, {-1, 0}},
    {startup_calls_script, 1, {{-1, 0}}, {-1, 0}},
    {startup_calls_textures, 0, {}, {-1, 0}},
    {startup_calls_features, 0, {}, {-1, 0}},
    {startup_calls_enable, 0, {}, {-1, 0}},
    {startup_calls_samples, 0, {}, {-1, 0}},
    {startup_calls_emitters, 0, {}, {-1, 0}},
    {startup_calls_seats, 0, {}, {-1, 0}},
    {startup_calls_effects, 0, {}, {-1, 0}},
    {startup_calls_explosions, 0, {}, {-1, 0}},
    {startup_calls_sounds, 0, {}, {-1, 0}},
    {startup_calls_shots, 0, {}, {-1, 0}},
    {startup_calls_terrain, 0, {}, {-1, 0}},
    {startup_calls_camera, 0, {}, {-1, 0}},
    {startup_calls_movement, 0, {}, {-1, 0}},
    {startup_calls_pool, 0, {}, {-1, 0}},
    {startup_calls_wrecks, 0, {}, {-1, 0}},
    {startup_calls_close, 0, {}, {-1, 0}},
    {startup_calls_paths, 0, {}, {-1, 0}},
    {startup_calls_wind, 0, {}, {-1, 0}},
    {startup_calls_points, 2, {{-3, 0}, {-1, 2400}}, {-1, 704512}},
    {startup_calls_points, 2, {{-3, 0}, {-1, 1600}}, {-1, 706912}},
    {startup_calls_points, 2, {{-3, 0}, {-1, 160}}, {-1, 708512}},
    {startup_calls_clock, 0, {}, {-1, 1360811185}},
    {startup_calls_speed, 0, {}, {-1, 0}},
    {startup_calls_radar, 0, {}, {-1, 0}},
    {startup_calls_blips, 0, {}, {-1, 0}},
    {startup_calls_resources, 0, {}, {-1, 0}},
    {startup_calls_alliances, 0, {}, {-1, 0}},
    {startup_calls_search, 0, {}, {-1, 0}},
    {startup_calls_manager, 0, {}, {-1, 0}},
    {startup_calls_commands, 0, {}, {-1, 0}},
    {startup_calls_startup, 0, {}, {-1, 0}},
    {startup_calls_ring, 0, {}, {-1, 0}},
    {startup_calls_script, 1, {{startup_settings, 0}}, {-1, 0}},
    {startup_calls_textures, 0, {}, {-1, 0}},
    {startup_calls_features, 0, {}, {-1, 0}},
    {startup_calls_enable, 0, {}, {-1, 0}},
    {startup_calls_samples, 0, {}, {-1, 0}},
    {startup_calls_emitters, 0, {}, {-1, 0}},
    {startup_calls_seats, 0, {}, {-1, 0}},
    {startup_calls_effects, 0, {}, {-1, 0}},
    {startup_calls_explosions, 0, {}, {-1, 0}},
    {startup_calls_sounds, 0, {}, {-1, 0}},
    {startup_calls_shots, 0, {}, {-1, 0}},
    {startup_calls_terrain, 0, {}, {-1, 0}},
    {startup_calls_camera, 0, {}, {-1, 0}},
    {startup_calls_movement, 0, {}, {-1, 0}},
    {startup_calls_pool, 0, {}, {-1, 0}},
    {startup_calls_wrecks, 0, {}, {-1, 0}},
    {startup_calls_close, 0, {}, {-1, 0}},
    {startup_calls_paths, 0, {}, {-1, 0}},
    {startup_calls_wind, 0, {}, {-1, 0}},
    {startup_calls_points, 2, {{-3, 0}, {-1, 2400}}, {-1, 409600}},
    {startup_calls_points, 2, {{-3, 0}, {-1, 1600}}, {-1, 412000}},
    {startup_calls_points, 2, {{-3, 0}, {-1, 160}}, {-1, 413600}},
    {startup_calls_clock, 0, {}, {-1, 202847714}},
    {startup_calls_speed, 0, {}, {-1, 0}},
    {startup_calls_radar, 0, {}, {-1, 0}},
    {startup_calls_blips, 0, {}, {-1, 0}},
    {startup_calls_resources, 0, {}, {-1, 0}},
    {startup_calls_alliances, 0, {}, {-1, 0}},
    {startup_calls_search, 0, {}, {-1, 0}},
    {startup_calls_manager, 0, {}, {-1, 0}},
    {startup_calls_commands, 0, {}, {-1, 0}},
    {startup_calls_startup, 0, {}, {-1, 0}},
    {startup_calls_ring, 0, {}, {-1, 0}},
    {startup_calls_script, 1, {{startup_settings, 2}}, {-1, 0}},
    {startup_calls_textures, 0, {}, {-1, 0}},
    {startup_calls_features, 0, {}, {-1, 0}},
    {startup_calls_enable, 0, {}, {-1, 0}},
    {startup_calls_samples, 0, {}, {-1, 0}},
    {startup_calls_emitters, 0, {}, {-1, 0}},
    {startup_calls_seats, 0, {}, {-1, 0}},
    {startup_calls_effects, 0, {}, {-1, 0}},
    {startup_calls_explosions, 0, {}, {-1, 0}},
    {startup_calls_sounds, 0, {}, {-1, 0}},
    {startup_calls_shots, 0, {}, {-1, 0}},
    {startup_calls_terrain, 0, {}, {-1, 0}},
    {startup_calls_camera, 0, {}, {-1, 0}},
    {startup_calls_movement, 0, {}, {-1, 0}},
    {startup_calls_pool, 0, {}, {-1, 0}},
    {startup_calls_wrecks, 0, {}, {-1, 0}},
    {startup_calls_close, 0, {}, {-1, 0}},
    {startup_calls_paths, 0, {}, {-1, 0}},
    {startup_calls_wind, 0, {}, {-1, 0}},
    {startup_calls_points, 2, {{-3, 0}, {-1, 2400}}, {-1, 249856}},
    {startup_calls_points, 2, {{-3, 0}, {-1, 1600}}, {-1, 252256}},
    {startup_calls_points, 2, {{-3, 0}, {-1, 160}}, {-1, 253856}},
    {startup_calls_clock, 0, {}, {-1, 1574568771}},
    {startup_calls_speed, 0, {}, {-1, 0}},
    {startup_calls_radar, 0, {}, {-1, 0}},
    {startup_calls_blips, 0, {}, {-1, 0}},
    {startup_calls_resources, 0, {}, {-1, 0}},
    {startup_calls_alliances, 0, {}, {-1, 0}},
    {startup_calls_search, 0, {}, {-1, 0}},
    {startup_calls_manager, 0, {}, {-1, 0}},
    {startup_calls_commands, 0, {}, {-1, 0}},
    {startup_calls_startup, 0, {}, {-1, 0}},
};
// End of reference cases qgymjwhpqr.

using namespace oa::kingdoms;
namespace tick = oa::kingdoms::sim::core::tick;

struct Run {
    const StartupCase& input;
    KingdomsGame game{};
    tick::EffectSlot radar{};
    uint32_t index{};
};

Run* current{};

const StartupCall& observe(StartupCalled called, uint8_t progress = 100) {
    auto& run = *current;
    if (run.index >= run.input.call_count) {
        OA_CHECK(false);
        return startup_calls[0];
    }
    const auto& call = startup_calls[run.input.first_call + run.index++];
    OA_CHECK(call.called == called);
    OA_CHECK(run.game.load_percent == progress);
    OA_CHECK(run.game.sim_tick == (called >= startup_calls_speed ? 0u : run.input.game_tick));
    return call;
}

template <StartupCalled operation, uint8_t progress = 100>
void service(void* context) {
    OA_CHECK(context == current);
    observe(operation, progress);
}

void camera(KingdomsGame& game) noexcept {
    OA_CHECK(&game == &current->game);
    observe(startup_calls_camera);
}

int32_t milliseconds(void* context) {
    OA_CHECK(context == current);
    const auto& game = current->game;
    const uint32_t refs[] = {game.temp_xform_pts, game.temp_projected_pts, game.assem_pts};
    const int sizes[] = {2400, 1600, 160};
    for (size_t i = 0; i < 3; ++i) {
        const auto& allocation = observe(startup_calls_points);
        OA_CHECK(allocation.argument_count == 2);
        OA_CHECK(allocation.arguments[0].buffer == -3);
        OA_CHECK(allocation.arguments[1].offset == sizes[i]);
        OA_CHECK(refs[i] == allocation.result.offset);
    }
    return static_cast<int32_t>(observe(startup_calls_clock).result.offset);
}

void replay(const StartupCase& input) {
    Run run{input};
    current = &run;
    auto& game = run.game;
    std::memset(&game, 0xa5, sizeof game);
    game.command_flags = input.game_command;
    game.link_flags = input.game_link;
    game.sim_tick = input.game_tick;
    game.mission = 1;
    auto expected = game;
    for (uint32_t i = 0; i < input.change_count; ++i) {
        const auto& change = startup_changes[input.first_change + i];
        OA_CHECK(change.buffer == startup_game);
        OA_CHECK(change.offset < sizeof expected);
        if (change.offset < sizeof expected)
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
    }

    auto fixture = std::make_unique<tick::MissionFixture>(game, camera);
    auto& setup = fixture->setup;
    fixture->schema.header.kind = input.mission_kind;
    setup.test_multiscript = 7;
    for (uint32_t i = 0; i < input.call_count; ++i) {
        const auto& call = startup_calls[input.first_call + i];
        if (call.called == startup_calls_points) {
            setup.point_base = static_cast<uint32_t>(call.result.offset);
            break;
        }
    }
    auto& h = setup.services;
    h.context = &run;
    h.clear_messages = service<startup_calls_ring, 165>;
    h.load_textures = service<startup_calls_textures, 165>;
    h.open_features = service<startup_calls_features, 1>;
    h.latch_samples = service<startup_calls_samples, 5>;
    h.create_emitters = service<startup_calls_emitters, 10>;
    h.clear_effects = service<startup_calls_effects, 10>;
    h.load_explosions = service<startup_calls_explosions, 15>;
    h.load_sounds = service<startup_calls_sounds, 20>;
    h.load_terrain = service<startup_calls_terrain>;
    h.load_movement = service<startup_calls_movement>;
    h.close_features = service<startup_calls_close>;
    h.load_blips = [](void* c, tick::EffectSlot& slot) {
        OA_CHECK(&slot == &current->radar);
        service<startup_calls_blips>(c);
    };
    h.create_search = service<startup_calls_search>;
    h.create_manager = service<startup_calls_manager>;
    h.register_commands = service<startup_calls_commands>;
    h.register_startup = service<startup_calls_startup>;
    tick::TickHooks hooks{};
    hooks.context = &run;
    hooks.milliseconds = milliseconds;
    hooks.effect_slot = [](void* c) {
        service<startup_calls_radar>(c);
        return &current->radar;
    };
    KingdomsMatchSettings settings{};
    settings.disable_map_script = input.settings_disable;
    settings.unit_modulus = 150;
    sim::core::units::UnitEnv units{};
    units.game = &game;
    data::defs_movement::MovementClass classes[32]{};
    sim::movement::PathGridHooks path{};
    tick::MatchClock clock{};
    tick::MatchStartArgs start{};
    start.units = &units;
    start.settings = &settings;
    start.mission = &setup;
    start.path_hooks = &path;
    start.classes = classes;
    tick::core_init_mission_state(game, clock, start, hooks);
    OA_CHECK(run.index == input.call_count);
    OA_CHECK(std::memcmp(&game, &expected, sizeof game) == 0);
    current = nullptr;
}
} // namespace

// This executable isolates startup's own writes. The match clock test runs
// the same path with the simulation libraries and their real stores.
namespace oa::kingdoms::sim {
[[noreturn]] void core::not_implemented(std::string_view name) noexcept {
    std::fprintf(
        stderr, "Unexpected missing service %.*s\n", static_cast<int>(name.size()), name.data()
    );
    std::abort();
}

void orders::sim_init_seat_grids(
    KingdomsPlayer&, const KingdomsGame&, uint8_t*, uint32_t, const SeatGridHooks&
) {
    OA_CHECK(false);
}

void scenario::sim_open_map_script(
    ActiveMapScript&,
    KingdomsGame& game,
    core::pool::GodSchedule&,
    const ScriptSchema&,
    uint8_t disabled,
    uint8_t testing,
    const ScriptLifetimeHooks&
) {
    const auto& call = observe(startup_calls_script, 165);
    OA_CHECK(call.argument_count == 1);
    OA_CHECK(disabled == static_cast<uint8_t>(call.arguments[0].offset));
    OA_CHECK(testing == 7);
    OA_CHECK(game.order_mode == 1 && game.order_def == 0);
    OA_CHECK(game.hover_unit == 0 && game.hover_feature == 65535);
}

void combat::sim_enable_meteors(uint32_t&) noexcept {
    observe(startup_calls_enable, 5);
}

void scenario::mission_state::sim_alloc_seat_objects(KingdomsGame&, SeatStore&) noexcept {
    observe(startup_calls_seats, 10);
}

void combat::sim_alloc_weapon_array(ShotPool&) {
    observe(startup_calls_shots, 80);
}

void core::pool::sim_allocate_unit_pool(
    units::UnitEnv& env, int32_t each, const PoolStorage&, const SeatOrderHooks&
) {
    OA_CHECK(env.game == &current->game && each == 150);
    observe(startup_calls_pool);
}

void features::sim_link_feature_wrecks(
    FeatureTable& table, uint8_t& percent, std::span<uint16_t>, const FeatureWreckHooks&
) noexcept {
    OA_CHECK(&table.game == &current->game && percent == 165);
    observe(startup_calls_wrecks);
}

void movement::sim_build_class_paths(
    KingdomsGame&,
    std::span<data::defs_movement::MovementClass, data::defs_movement::move_class_count>,
    PathShoreList&,
    PathShoreList&,
    const PathGridHooks&
) {
    observe(startup_calls_paths);
}

void core::tick::sim_step_wind(KingdomsGame& game, MatchClock&) noexcept {
    observe(startup_calls_wind);
    OA_CHECK(game.wind_strength_divisor == 5000 && game.wind_next == 0);
}

void core::commands::sim_snap_game_speed(GameSpeed&, KingdomsGame&, int32_t kind) noexcept {
    OA_CHECK(kind == current->input.mission_kind);
    observe(startup_calls_speed);
}

void economy::pool::sim_alloc_seat_resources(
    KingdomsGame&,
    SeatPools,
    const SightGrids&,
    const orders::SeatGridHooks&,
    const ai::profile::ProfileHooks&,
    decltype(orders::sim_init_seat_grids)& grids
) {
    OA_CHECK(&grids == &orders::sim_init_seat_grids);
    observe(startup_calls_resources);
}

void core::remote::sim_mark_allied_team_bytes(KingdomsGame&, const AlliedHooks&) noexcept {
    observe(startup_calls_alliances);
}
} // namespace oa::kingdoms::sim

int main() {
    for (const auto& input : startup_cases)
        replay(input);
    return oa::test::check_exit_status();
}
