// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Particle motion, sprite selection, fade timing and bounded emitter rings.
#include "oa/kingdoms/present/effects.hpp"

#include "oa/base/rand15.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
namespace fx = oa::kingdoms::present::effects;
namespace map = oa::kingdoms::sim::map;
using namespace oa::kingdoms;

// Reference cases, generated: set stvsmpzjsg, 2 cases. Do not edit by hand.
enum DamageStartBuffer : int8_t {
    damage_start_particle,
    damage_start_origin,
    damage_start_animation
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DamageStartRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DamageStartCase {
    DamageStartRef particle_ref{};
    DamageStartRef origin_ref{};
    DamageStartRef animation_ref{};
    int32_t origin_point[3]{};
    uint16_t animation_count{};
    uint16_t animation_repeat{};
    uint16_t animation_first_ticks{};
    uint16_t animation_second_ticks{};
    uint32_t animation_token{};
    DamageStartRef result{};
    /// Index into damage_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr DamageStartCase damage_start_cases[] = {
    {{damage_start_particle, 0},
     {damage_start_origin, 0},
     {damage_start_animation, 0},
     {(-2147483647 - 1), 1898165334, -13837},
     2u,
     0u,
     756u,
     159u,
     939528704u,
     {damage_start_particle, 0},
     0,
     25},
    {{damage_start_particle, 0},
     {damage_start_origin, 0},
     {damage_start_animation, 0},
     {(-2147483647 - 1), 1898165334, -13837},
     2u,
     39564u,
     756u,
     159u,
     939528704u,
     {damage_start_particle, 0},
     25,
     25},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DamageStartChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DamageStartChange damage_start_changes[] = {
    {damage_start_particle, 0, 0x00},  {damage_start_particle, 1, 0x00},
    {damage_start_particle, 2, 0x00},  {damage_start_particle, 3, 0x80},
    {damage_start_particle, 4, 0x56},  {damage_start_particle, 5, 0xb4},
    {damage_start_particle, 6, 0x23},  {damage_start_particle, 7, 0x71},
    {damage_start_particle, 8, 0xf3},  {damage_start_particle, 9, 0xc9},
    {damage_start_particle, 10, 0xff}, {damage_start_particle, 11, 0xff},
    {damage_start_particle, 12, 0x00}, {damage_start_particle, 13, 0x00},
    {damage_start_particle, 14, 0xf4}, {damage_start_particle, 15, 0x02},
    {damage_start_particle, 16, 0x00}, {damage_start_particle, 20, 0x00},
    {damage_start_particle, 21, 0x12}, {damage_start_particle, 22, 0x00},
    {damage_start_particle, 23, 0x38}, {damage_start_particle, 24, 0x0f},
    {damage_start_particle, 25, 0x00}, {damage_start_particle, 26, 0x00},
    {damage_start_particle, 27, 0x00}, {damage_start_particle, 0, 0x00},
    {damage_start_particle, 1, 0x00},  {damage_start_particle, 2, 0x00},
    {damage_start_particle, 3, 0x80},  {damage_start_particle, 4, 0x56},
    {damage_start_particle, 5, 0xb4},  {damage_start_particle, 6, 0x23},
    {damage_start_particle, 7, 0x71},  {damage_start_particle, 8, 0xf3},
    {damage_start_particle, 9, 0xc9},  {damage_start_particle, 10, 0xff},
    {damage_start_particle, 11, 0xff}, {damage_start_particle, 12, 0x00},
    {damage_start_particle, 13, 0x00}, {damage_start_particle, 14, 0xf4},
    {damage_start_particle, 15, 0x02}, {damage_start_particle, 16, 0x8c},
    {damage_start_particle, 20, 0x00}, {damage_start_particle, 21, 0x12},
    {damage_start_particle, 22, 0x00}, {damage_start_particle, 23, 0x38},
    {damage_start_particle, 24, 0x0f}, {damage_start_particle, 25, 0x00},
    {damage_start_particle, 26, 0x00}, {damage_start_particle, 27, 0x00},
};

// End of reference cases stvsmpzjsg.
// Reference cases, generated: set rmsyshtgty, 7 cases. Do not edit by hand.
enum DamageTickBuffer : int8_t { damage_tick_particle, damage_tick_animation };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DamageTickRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DamageTickCase {
    const char* name{};
    DamageTickRef particle_ref{};
    uint16_t particle_frame{};
    uint16_t particle_remaining{};
    uint8_t particle_repeat{};
    uint32_t particle_token{};
    int32_t particle_life{};
    uint16_t animation_count{};
    uint16_t animation_repeat{};
    uint16_t animation_first_ticks{};
    uint16_t animation_second_ticks{};
    uint8_t result{};
    /// Index into damage_tick_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr DamageTickCase damage_tick_cases[] = {
    {"last tick",
     {damage_tick_particle, 0},
     0u,
     1u,
     0u,
     939528448u,
     1,
     2u,
     0u,
     756u,
     159u,
     0u,
     0,
     1},
    {"count down",
     {damage_tick_particle, 0},
     1u,
     2u,
     0u,
     939528448u,
     2,
     2u,
     0u,
     756u,
     159u,
     1u,
     1,
     2},
    {"advance", {damage_tick_particle, 0}, 0u, 1u, 0u, 939528448u, 8, 2u, 0u, 756u, 159u, 1u, 3, 3},
    {"ends", {damage_tick_particle, 0}, 1u, 1u, 0u, 939528448u, 12, 2u, 0u, 756u, 159u, 0u, 6, 4},
    {"repeats",
     {damage_tick_particle, 0},
     1u,
     0u,
     7u,
     939528448u,
     4,
     2u,
     7u,
     756u,
     159u,
     1u,
     10,
     4},
    {"inactive", {damage_tick_particle, 0}, 0u, 3u, 0u, 0u, 6, 2u, 0u, 756u, 159u, 0u, 14, 1},
    {"life wraps",
     {damage_tick_particle, 0},
     0u,
     65535u,
     0u,
     939528448u,
     (-2147483647 - 1),
     2u,
     0u,
     756u,
     159u,
     1u,
     15,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DamageTickChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DamageTickChange damage_tick_changes[] = {
    {damage_tick_particle, 24, 0x00}, {damage_tick_particle, 14, 0x01},
    {damage_tick_particle, 24, 0x01}, {damage_tick_particle, 12, 0x01},
    {damage_tick_particle, 14, 0x9f}, {damage_tick_particle, 24, 0x07},
    {damage_tick_particle, 12, 0x02}, {damage_tick_particle, 21, 0x00},
    {damage_tick_particle, 23, 0x00}, {damage_tick_particle, 24, 0x0b},
    {damage_tick_particle, 12, 0x00}, {damage_tick_particle, 14, 0xf4},
    {damage_tick_particle, 15, 0x02}, {damage_tick_particle, 24, 0x03},
    {damage_tick_particle, 24, 0x05}, {damage_tick_particle, 14, 0xfe},
    {damage_tick_particle, 24, 0xff}, {damage_tick_particle, 25, 0xff},
    {damage_tick_particle, 26, 0xff}, {damage_tick_particle, 27, 0x7f},
};

// End of reference cases rmsyshtgty.
// Reference cases, generated: set zsrpxnvqrg, 1 case. Do not edit by hand.
enum FlameStartBuffer : int8_t { flame_start_particle, flame_start_origin, flame_start_speed };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlameStartRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FlameStartCase {
    FlameStartRef particle_ref{};
    FlameStartRef origin_ref{};
    FlameStartRef speed_ref{};
    int32_t life{};
    int32_t kind{};
    int32_t origin_point[3]{};
    int32_t speed_point[3]{};
    FlameStartRef result{};
    /// Index into flame_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr FlameStartCase flame_start_cases[] = {
    {{flame_start_particle, 0},
     {flame_start_origin, 0},
     {flame_start_speed, 0},
     97,
     2,
     {(-2147483647 - 1), 1898165334, -13837},
     {-774, 2147483647, 0},
     {flame_start_particle, 0},
     0,
     36},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FlameStartChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FlameStartChange flame_start_changes[] = {
    {flame_start_particle, 0, 0x00},  {flame_start_particle, 1, 0x00},
    {flame_start_particle, 2, 0x00},  {flame_start_particle, 3, 0x80},
    {flame_start_particle, 4, 0x56},  {flame_start_particle, 5, 0xb4},
    {flame_start_particle, 6, 0x23},  {flame_start_particle, 7, 0x71},
    {flame_start_particle, 8, 0xf3},  {flame_start_particle, 9, 0xc9},
    {flame_start_particle, 10, 0xff}, {flame_start_particle, 11, 0xff},
    {flame_start_particle, 12, 0xfa}, {flame_start_particle, 13, 0xfc},
    {flame_start_particle, 14, 0xff}, {flame_start_particle, 15, 0xff},
    {flame_start_particle, 16, 0xff}, {flame_start_particle, 17, 0xff},
    {flame_start_particle, 18, 0xff}, {flame_start_particle, 19, 0x7f},
    {flame_start_particle, 20, 0x00}, {flame_start_particle, 21, 0x00},
    {flame_start_particle, 22, 0x00}, {flame_start_particle, 23, 0x00},
    {flame_start_particle, 24, 0x61}, {flame_start_particle, 25, 0x00},
    {flame_start_particle, 26, 0x00}, {flame_start_particle, 27, 0x00},
    {flame_start_particle, 28, 0x61}, {flame_start_particle, 29, 0x00},
    {flame_start_particle, 30, 0x00}, {flame_start_particle, 31, 0x00},
    {flame_start_particle, 32, 0x02}, {flame_start_particle, 33, 0x00},
    {flame_start_particle, 34, 0x00}, {flame_start_particle, 35, 0x00},
};

// End of reference cases zsrpxnvqrg.
// Reference cases, generated: set rmhqsnnssz, 4 cases. Do not edit by hand.
enum FlameTickBuffer : int8_t { flame_tick_particle };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlameTickRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FlameTickCase {
    const char* name{};
    FlameTickRef particle_ref{};
    int32_t particle_point[3]{};
    int32_t particle_speed[3]{};
    int32_t particle_life{};
    uint8_t result{};
    /// Index into flame_tick_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr FlameTickCase flame_tick_cases[] = {
    {"moving",
     {flame_tick_particle, 0},
     {2147483647, (-2147483647 - 1), -5},
     {2, -3, 7},
     2,
     1u,
     0,
     13},
    {"last tick",
     {flame_tick_particle, 0},
     {2147483647, (-2147483647 - 1), -5},
     {2, -3, 7},
     1,
     0u,
     13,
     1},
    {"expired",
     {flame_tick_particle, 0},
     {2147483647, (-2147483647 - 1), -5},
     {2, -3, 7},
     0,
     0u,
     14,
     4},
    {"life wraps",
     {flame_tick_particle, 0},
     {2147483647, (-2147483647 - 1), -5},
     {2, -3, 7},
     (-2147483647 - 1),
     1u,
     18,
     16},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FlameTickChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FlameTickChange flame_tick_changes[] = {
    {flame_tick_particle, 0, 0x01},  {flame_tick_particle, 1, 0x00},
    {flame_tick_particle, 2, 0x00},  {flame_tick_particle, 3, 0x80},
    {flame_tick_particle, 4, 0xfd},  {flame_tick_particle, 5, 0xff},
    {flame_tick_particle, 6, 0xff},  {flame_tick_particle, 7, 0x7f},
    {flame_tick_particle, 8, 0x02},  {flame_tick_particle, 9, 0x00},
    {flame_tick_particle, 10, 0x00}, {flame_tick_particle, 11, 0x00},
    {flame_tick_particle, 24, 0x01}, {flame_tick_particle, 24, 0x00},
    {flame_tick_particle, 24, 0xff}, {flame_tick_particle, 25, 0xff},
    {flame_tick_particle, 26, 0xff}, {flame_tick_particle, 27, 0xff},
    {flame_tick_particle, 0, 0x01},  {flame_tick_particle, 1, 0x00},
    {flame_tick_particle, 2, 0x00},  {flame_tick_particle, 3, 0x80},
    {flame_tick_particle, 4, 0xfd},  {flame_tick_particle, 5, 0xff},
    {flame_tick_particle, 6, 0xff},  {flame_tick_particle, 7, 0x7f},
    {flame_tick_particle, 8, 0x02},  {flame_tick_particle, 9, 0x00},
    {flame_tick_particle, 10, 0x00}, {flame_tick_particle, 11, 0x00},
    {flame_tick_particle, 24, 0xff}, {flame_tick_particle, 25, 0xff},
    {flame_tick_particle, 26, 0xff}, {flame_tick_particle, 27, 0x7f},
};

// End of reference cases rmhqsnnssz.
// Reference cases, generated: set wrxsjsqvtn, 1 case. Do not edit by hand.
enum SplashStartBuffer : int8_t { splash_start_particle, splash_start_origin };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SplashStartRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SplashStartCase {
    SplashStartRef particle_ref{};
    SplashStartRef origin_ref{};
    uint32_t sequence{};
    int32_t origin_point[3]{};
    SplashStartRef result{};
    /// Index into splash_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SplashStartCase splash_start_cases[] = {
    {{splash_start_particle, 0},
     {splash_start_origin, 0},
     2265034495u,
     {(-2147483647 - 1), 1898165334, -13837},
     {splash_start_particle, 0},
     0,
     16},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SplashStartChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SplashStartChange splash_start_changes[] = {
    {splash_start_particle, 12, 0xff},
    {splash_start_particle, 13, 0xae},
    {splash_start_particle, 14, 0x01},
    {splash_start_particle, 15, 0x87},
    {splash_start_particle, 16, 0x00},
    {splash_start_particle, 17, 0x00},
    {splash_start_particle, 18, 0x00},
    {splash_start_particle, 19, 0x80},
    {splash_start_particle, 20, 0x56},
    {splash_start_particle, 21, 0xb4},
    {splash_start_particle, 22, 0x23},
    {splash_start_particle, 23, 0x71},
    {splash_start_particle, 24, 0xf3},
    {splash_start_particle, 25, 0xc9},
    {splash_start_particle, 26, 0xff},
    {splash_start_particle, 27, 0xff},
};

// End of reference cases wrxsjsqvtn.
// Reference cases, generated: set zxhxxrpkxm, 1 case. Do not edit by hand.
enum SprayStartBuffer : int8_t { spray_start_particle, spray_start_origin, spray_start_speed };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SprayStartRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SprayStartCase {
    SprayStartRef particle_ref{};
    SprayStartRef origin_ref{};
    SprayStartRef speed_ref{};
    uint32_t sequence{};
    int32_t origin_point[3]{};
    int32_t speed_point[3]{};
    SprayStartRef result{};
    /// Index into spray_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SprayStartCase spray_start_cases[] = {
    {{spray_start_particle, 0},
     {spray_start_origin, 0},
     {spray_start_speed, 0},
     2265034495u,
     {(-2147483647 - 1), 1898165334, -13837},
     {-774, 2147483647, 0},
     {spray_start_particle, 0},
     0,
     32},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SprayStartChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SprayStartChange spray_start_changes[] = {
    {spray_start_particle, 8, 0x00},  {spray_start_particle, 9, 0x00},
    {spray_start_particle, 10, 0x00}, {spray_start_particle, 11, 0x00},
    {spray_start_particle, 12, 0xff}, {spray_start_particle, 13, 0xae},
    {spray_start_particle, 14, 0x01}, {spray_start_particle, 15, 0x87},
    {spray_start_particle, 16, 0x00}, {spray_start_particle, 17, 0x00},
    {spray_start_particle, 18, 0x00}, {spray_start_particle, 19, 0x80},
    {spray_start_particle, 20, 0x56}, {spray_start_particle, 21, 0xb4},
    {spray_start_particle, 22, 0x23}, {spray_start_particle, 23, 0x71},
    {spray_start_particle, 24, 0xf3}, {spray_start_particle, 25, 0xc9},
    {spray_start_particle, 26, 0xff}, {spray_start_particle, 27, 0xff},
    {spray_start_particle, 28, 0xfa}, {spray_start_particle, 29, 0xfc},
    {spray_start_particle, 30, 0xff}, {spray_start_particle, 31, 0xff},
    {spray_start_particle, 32, 0xff}, {spray_start_particle, 33, 0xff},
    {spray_start_particle, 34, 0xff}, {spray_start_particle, 35, 0x7f},
    {spray_start_particle, 36, 0x00}, {spray_start_particle, 37, 0x00},
    {spray_start_particle, 38, 0x00}, {spray_start_particle, 39, 0x00},
};

// End of reference cases zxhxxrpkxm.
// Reference cases, generated: set tkxhpqpynz, 6 cases. Do not edit by hand.
enum WakeStartBuffer : int8_t { wake_start_particle, wake_start_origin, wake_start_speed };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WakeStartRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WakeStartCase {
    WakeStartRef particle_ref{};
    WakeStartRef origin_ref{};
    WakeStartRef speed_ref{};
    int32_t stage{};
    int32_t period{};
    int32_t origin_point[3]{};
    int32_t speed_point[3]{};
    WakeStartRef result{};
    /// Index into wake_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr WakeStartCase wake_start_cases[] = {
    {{wake_start_particle, 0},
     {wake_start_origin, 0},
     {wake_start_speed, 0},
     0,
     11,
     {(-2147483647 - 1), 1898165334, -13837},
     {-774, 2147483647, 0},
     {wake_start_particle, 0},
     0,
     44},
    {{wake_start_particle, 0},
     {wake_start_origin, 0},
     {wake_start_speed, 0},
     1,
     12,
     {(-2147483647 - 1), 1898165334, -13837},
     {-774, 2147483647, 0},
     {wake_start_particle, 0},
     44,
     44},
    {{wake_start_particle, 0},
     {wake_start_origin, 0},
     {wake_start_speed, 0},
     2,
     13,
     {(-2147483647 - 1), 1898165334, -13837},
     {-774, 2147483647, 0},
     {wake_start_particle, 0},
     88,
     44},
    {{wake_start_particle, 0},
     {wake_start_origin, 0},
     {wake_start_speed, 0},
     3,
     14,
     {(-2147483647 - 1), 1898165334, -13837},
     {-774, 2147483647, 0},
     {wake_start_particle, 0},
     132,
     44},
    {{wake_start_particle, 0},
     {wake_start_origin, 0},
     {wake_start_speed, 0},
     4,
     15,
     {(-2147483647 - 1), 1898165334, -13837},
     {-774, 2147483647, 0},
     {wake_start_particle, 0},
     176,
     44},
    {{wake_start_particle, 0},
     {wake_start_origin, 0},
     {wake_start_speed, 0},
     5,
     16,
     {(-2147483647 - 1), 1898165334, -13837},
     {-774, 2147483647, 0},
     {wake_start_particle, 0},
     220,
     44},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WakeStartChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WakeStartChange wake_start_changes[] = {
    {wake_start_particle, 8, 0x00},  {wake_start_particle, 9, 0x00},
    {wake_start_particle, 10, 0x00}, {wake_start_particle, 11, 0x00},
    {wake_start_particle, 12, 0xde}, {wake_start_particle, 13, 0xde},
    {wake_start_particle, 14, 0x29}, {wake_start_particle, 15, 0xff},
    {wake_start_particle, 16, 0x00}, {wake_start_particle, 17, 0x00},
    {wake_start_particle, 18, 0x00}, {wake_start_particle, 19, 0x80},
    {wake_start_particle, 20, 0x56}, {wake_start_particle, 21, 0xb4},
    {wake_start_particle, 22, 0x23}, {wake_start_particle, 23, 0x71},
    {wake_start_particle, 24, 0xf3}, {wake_start_particle, 25, 0xc9},
    {wake_start_particle, 26, 0xff}, {wake_start_particle, 27, 0xff},
    {wake_start_particle, 28, 0xfa}, {wake_start_particle, 29, 0xfc},
    {wake_start_particle, 30, 0xff}, {wake_start_particle, 31, 0xff},
    {wake_start_particle, 32, 0xff}, {wake_start_particle, 33, 0xff},
    {wake_start_particle, 34, 0xff}, {wake_start_particle, 35, 0x7f},
    {wake_start_particle, 36, 0x00}, {wake_start_particle, 37, 0x00},
    {wake_start_particle, 38, 0x00}, {wake_start_particle, 39, 0x00},
    {wake_start_particle, 40, 0x00}, {wake_start_particle, 41, 0x00},
    {wake_start_particle, 42, 0x00}, {wake_start_particle, 43, 0x00},
    {wake_start_particle, 44, 0x0b}, {wake_start_particle, 45, 0x00},
    {wake_start_particle, 46, 0x00}, {wake_start_particle, 47, 0x00},
    {wake_start_particle, 48, 0x0b}, {wake_start_particle, 49, 0x00},
    {wake_start_particle, 50, 0x00}, {wake_start_particle, 51, 0x00},
    {wake_start_particle, 8, 0x00},  {wake_start_particle, 9, 0x00},
    {wake_start_particle, 10, 0x00}, {wake_start_particle, 11, 0x00},
    {wake_start_particle, 12, 0xc2}, {wake_start_particle, 13, 0xc2},
    {wake_start_particle, 14, 0x25}, {wake_start_particle, 15, 0xff},
    {wake_start_particle, 16, 0x00}, {wake_start_particle, 17, 0x00},
    {wake_start_particle, 18, 0x00}, {wake_start_particle, 19, 0x80},
    {wake_start_particle, 20, 0x56}, {wake_start_particle, 21, 0xb4},
    {wake_start_particle, 22, 0x23}, {wake_start_particle, 23, 0x71},
    {wake_start_particle, 24, 0xf3}, {wake_start_particle, 25, 0xc9},
    {wake_start_particle, 26, 0xff}, {wake_start_particle, 27, 0xff},
    {wake_start_particle, 28, 0xfa}, {wake_start_particle, 29, 0xfc},
    {wake_start_particle, 30, 0xff}, {wake_start_particle, 31, 0xff},
    {wake_start_particle, 32, 0xff}, {wake_start_particle, 33, 0xff},
    {wake_start_particle, 34, 0xff}, {wake_start_particle, 35, 0x7f},
    {wake_start_particle, 36, 0x00}, {wake_start_particle, 37, 0x00},
    {wake_start_particle, 38, 0x00}, {wake_start_particle, 39, 0x00},
    {wake_start_particle, 40, 0x01}, {wake_start_particle, 41, 0x00},
    {wake_start_particle, 42, 0x00}, {wake_start_particle, 43, 0x00},
    {wake_start_particle, 44, 0x0c}, {wake_start_particle, 45, 0x00},
    {wake_start_particle, 46, 0x00}, {wake_start_particle, 47, 0x00},
    {wake_start_particle, 48, 0x0c}, {wake_start_particle, 49, 0x00},
    {wake_start_particle, 50, 0x00}, {wake_start_particle, 51, 0x00},
    {wake_start_particle, 8, 0x00},  {wake_start_particle, 9, 0x00},
    {wake_start_particle, 10, 0x00}, {wake_start_particle, 11, 0x00},
    {wake_start_particle, 12, 0x9d}, {wake_start_particle, 13, 0x9d},
    {wake_start_particle, 14, 0x1f}, {wake_start_particle, 15, 0xff},
    {wake_start_particle, 16, 0x00}, {wake_start_particle, 17, 0x00},
    {wake_start_particle, 18, 0x00}, {wake_start_particle, 19, 0x80},
    {wake_start_particle, 20, 0x56}, {wake_start_particle, 21, 0xb4},
    {wake_start_particle, 22, 0x23}, {wake_start_particle, 23, 0x71},
    {wake_start_particle, 24, 0xf3}, {wake_start_particle, 25, 0xc9},
    {wake_start_particle, 26, 0xff}, {wake_start_particle, 27, 0xff},
    {wake_start_particle, 28, 0xfa}, {wake_start_particle, 29, 0xfc},
    {wake_start_particle, 30, 0xff}, {wake_start_particle, 31, 0xff},
    {wake_start_particle, 32, 0xff}, {wake_start_particle, 33, 0xff},
    {wake_start_particle, 34, 0xff}, {wake_start_particle, 35, 0x7f},
    {wake_start_particle, 36, 0x00}, {wake_start_particle, 37, 0x00},
    {wake_start_particle, 38, 0x00}, {wake_start_particle, 39, 0x00},
    {wake_start_particle, 40, 0x02}, {wake_start_particle, 41, 0x00},
    {wake_start_particle, 42, 0x00}, {wake_start_particle, 43, 0x00},
    {wake_start_particle, 44, 0x0d}, {wake_start_particle, 45, 0x00},
    {wake_start_particle, 46, 0x00}, {wake_start_particle, 47, 0x00},
    {wake_start_particle, 48, 0x0d}, {wake_start_particle, 49, 0x00},
    {wake_start_particle, 50, 0x00}, {wake_start_particle, 51, 0x00},
    {wake_start_particle, 8, 0x00},  {wake_start_particle, 9, 0x00},
    {wake_start_particle, 10, 0x00}, {wake_start_particle, 11, 0x00},
    {wake_start_particle, 12, 0x6d}, {wake_start_particle, 13, 0x6d},
    {wake_start_particle, 14, 0x18}, {wake_start_particle, 15, 0xff},
    {wake_start_particle, 16, 0x00}, {wake_start_particle, 17, 0x00},
    {wake_start_particle, 18, 0x00}, {wake_start_particle, 19, 0x80},
    {wake_start_particle, 20, 0x56}, {wake_start_particle, 21, 0xb4},
    {wake_start_particle, 22, 0x23}, {wake_start_particle, 23, 0x71},
    {wake_start_particle, 24, 0xf3}, {wake_start_particle, 25, 0xc9},
    {wake_start_particle, 26, 0xff}, {wake_start_particle, 27, 0xff},
    {wake_start_particle, 28, 0xfa}, {wake_start_particle, 29, 0xfc},
    {wake_start_particle, 30, 0xff}, {wake_start_particle, 31, 0xff},
    {wake_start_particle, 32, 0xff}, {wake_start_particle, 33, 0xff},
    {wake_start_particle, 34, 0xff}, {wake_start_particle, 35, 0x7f},
    {wake_start_particle, 36, 0x00}, {wake_start_particle, 37, 0x00},
    {wake_start_particle, 38, 0x00}, {wake_start_particle, 39, 0x00},
    {wake_start_particle, 40, 0x03}, {wake_start_particle, 41, 0x00},
    {wake_start_particle, 42, 0x00}, {wake_start_particle, 43, 0x00},
    {wake_start_particle, 44, 0x0e}, {wake_start_particle, 45, 0x00},
    {wake_start_particle, 46, 0x00}, {wake_start_particle, 47, 0x00},
    {wake_start_particle, 48, 0x0e}, {wake_start_particle, 49, 0x00},
    {wake_start_particle, 50, 0x00}, {wake_start_particle, 51, 0x00},
    {wake_start_particle, 8, 0x00},  {wake_start_particle, 9, 0x00},
    {wake_start_particle, 10, 0x00}, {wake_start_particle, 11, 0x00},
    {wake_start_particle, 12, 0x4c}, {wake_start_particle, 13, 0x4c},
    {wake_start_particle, 14, 0x13}, {wake_start_particle, 15, 0xff},
    {wake_start_particle, 16, 0x00}, {wake_start_particle, 17, 0x00},
    {wake_start_particle, 18, 0x00}, {wake_start_particle, 19, 0x80},
    {wake_start_particle, 20, 0x56}, {wake_start_particle, 21, 0xb4},
    {wake_start_particle, 22, 0x23}, {wake_start_particle, 23, 0x71},
    {wake_start_particle, 24, 0xf3}, {wake_start_particle, 25, 0xc9},
    {wake_start_particle, 26, 0xff}, {wake_start_particle, 27, 0xff},
    {wake_start_particle, 28, 0xfa}, {wake_start_particle, 29, 0xfc},
    {wake_start_particle, 30, 0xff}, {wake_start_particle, 31, 0xff},
    {wake_start_particle, 32, 0xff}, {wake_start_particle, 33, 0xff},
    {wake_start_particle, 34, 0xff}, {wake_start_particle, 35, 0x7f},
    {wake_start_particle, 36, 0x00}, {wake_start_particle, 37, 0x00},
    {wake_start_particle, 38, 0x00}, {wake_start_particle, 39, 0x00},
    {wake_start_particle, 40, 0x04}, {wake_start_particle, 41, 0x00},
    {wake_start_particle, 42, 0x00}, {wake_start_particle, 43, 0x00},
    {wake_start_particle, 44, 0x0f}, {wake_start_particle, 45, 0x00},
    {wake_start_particle, 46, 0x00}, {wake_start_particle, 47, 0x00},
    {wake_start_particle, 48, 0x0f}, {wake_start_particle, 49, 0x00},
    {wake_start_particle, 50, 0x00}, {wake_start_particle, 51, 0x00},
    {wake_start_particle, 8, 0x00},  {wake_start_particle, 9, 0x00},
    {wake_start_particle, 10, 0x00}, {wake_start_particle, 11, 0x00},
    {wake_start_particle, 12, 0x2f}, {wake_start_particle, 13, 0x2f},
    {wake_start_particle, 14, 0x0f}, {wake_start_particle, 15, 0xff},
    {wake_start_particle, 16, 0x00}, {wake_start_particle, 17, 0x00},
    {wake_start_particle, 18, 0x00}, {wake_start_particle, 19, 0x80},
    {wake_start_particle, 20, 0x56}, {wake_start_particle, 21, 0xb4},
    {wake_start_particle, 22, 0x23}, {wake_start_particle, 23, 0x71},
    {wake_start_particle, 24, 0xf3}, {wake_start_particle, 25, 0xc9},
    {wake_start_particle, 26, 0xff}, {wake_start_particle, 27, 0xff},
    {wake_start_particle, 28, 0xfa}, {wake_start_particle, 29, 0xfc},
    {wake_start_particle, 30, 0xff}, {wake_start_particle, 31, 0xff},
    {wake_start_particle, 32, 0xff}, {wake_start_particle, 33, 0xff},
    {wake_start_particle, 34, 0xff}, {wake_start_particle, 35, 0x7f},
    {wake_start_particle, 36, 0x00}, {wake_start_particle, 37, 0x00},
    {wake_start_particle, 38, 0x00}, {wake_start_particle, 39, 0x00},
    {wake_start_particle, 40, 0x05}, {wake_start_particle, 41, 0x00},
    {wake_start_particle, 42, 0x00}, {wake_start_particle, 43, 0x00},
    {wake_start_particle, 44, 0x10}, {wake_start_particle, 45, 0x00},
    {wake_start_particle, 46, 0x00}, {wake_start_particle, 47, 0x00},
    {wake_start_particle, 48, 0x10}, {wake_start_particle, 49, 0x00},
    {wake_start_particle, 50, 0x00}, {wake_start_particle, 51, 0x00},
};
// End of reference cases tkxhpqpynz.

// Reference cases, generated: set jpmjhzvynx, 2 cases. Do not edit by hand.
enum CircleStartBuffer : int8_t { circle_start_particle, circle_start_origin, circle_start_speed };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CircleStartRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CircleStartCase {
    CircleStartRef particle_ref{};
    CircleStartRef origin_ref{};
    CircleStartRef speed_ref{};
    int32_t life{};
    uint32_t sequence{};
    int32_t origin_point[3]{};
    int32_t speed_point[3]{};
    CircleStartRef result{};
    /// Index into circle_start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CircleStartCase circle_start_cases[] = {
    {{circle_start_particle, 0},
     {circle_start_origin, 0},
     {circle_start_speed, 0},
     137,
     2265034495u,
     {(-2147483647 - 1), 1898165334, -13837},
     {-774, 2147483647, 0},
     {circle_start_particle, 0},
     0,
     36},
    {{circle_start_particle, 0},
     {circle_start_origin, 0},
     {circle_start_speed, 0},
     1,
     17u,
     {20397, 707, 12345678},
     {1, -2, 3},
     {circle_start_particle, 0},
     36,
     36},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CircleStartChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CircleStartChange circle_start_changes[] = {
    {circle_start_particle, 0, 0x00},  {circle_start_particle, 1, 0x00},
    {circle_start_particle, 2, 0x00},  {circle_start_particle, 3, 0x80},
    {circle_start_particle, 4, 0x56},  {circle_start_particle, 5, 0xb4},
    {circle_start_particle, 6, 0x23},  {circle_start_particle, 7, 0x71},
    {circle_start_particle, 8, 0xf3},  {circle_start_particle, 9, 0xc9},
    {circle_start_particle, 10, 0xff}, {circle_start_particle, 11, 0xff},
    {circle_start_particle, 12, 0xfa}, {circle_start_particle, 13, 0xfc},
    {circle_start_particle, 14, 0xff}, {circle_start_particle, 15, 0xff},
    {circle_start_particle, 16, 0xff}, {circle_start_particle, 17, 0xff},
    {circle_start_particle, 18, 0xff}, {circle_start_particle, 19, 0x7f},
    {circle_start_particle, 20, 0x00}, {circle_start_particle, 21, 0x00},
    {circle_start_particle, 22, 0x00}, {circle_start_particle, 23, 0x00},
    {circle_start_particle, 24, 0xff}, {circle_start_particle, 25, 0xae},
    {circle_start_particle, 26, 0x01}, {circle_start_particle, 27, 0x87},
    {circle_start_particle, 28, 0x89}, {circle_start_particle, 29, 0x00},
    {circle_start_particle, 30, 0x00}, {circle_start_particle, 31, 0x00},
    {circle_start_particle, 32, 0x89}, {circle_start_particle, 33, 0x00},
    {circle_start_particle, 34, 0x00}, {circle_start_particle, 35, 0x00},
    {circle_start_particle, 0, 0xad},  {circle_start_particle, 1, 0x4f},
    {circle_start_particle, 2, 0x00},  {circle_start_particle, 3, 0x00},
    {circle_start_particle, 4, 0xc3},  {circle_start_particle, 5, 0x02},
    {circle_start_particle, 6, 0x00},  {circle_start_particle, 7, 0x00},
    {circle_start_particle, 8, 0x4e},  {circle_start_particle, 9, 0x61},
    {circle_start_particle, 10, 0xbc}, {circle_start_particle, 11, 0x00},
    {circle_start_particle, 12, 0x01}, {circle_start_particle, 13, 0x00},
    {circle_start_particle, 14, 0x00}, {circle_start_particle, 15, 0x00},
    {circle_start_particle, 16, 0xfe}, {circle_start_particle, 17, 0xff},
    {circle_start_particle, 18, 0xff}, {circle_start_particle, 19, 0xff},
    {circle_start_particle, 20, 0x03}, {circle_start_particle, 21, 0x00},
    {circle_start_particle, 22, 0x00}, {circle_start_particle, 23, 0x00},
    {circle_start_particle, 24, 0x11}, {circle_start_particle, 25, 0x00},
    {circle_start_particle, 26, 0x00}, {circle_start_particle, 27, 0x00},
    {circle_start_particle, 28, 0x01}, {circle_start_particle, 29, 0x00},
    {circle_start_particle, 30, 0x00}, {circle_start_particle, 31, 0x00},
    {circle_start_particle, 32, 0x01}, {circle_start_particle, 33, 0x00},
    {circle_start_particle, 34, 0x00}, {circle_start_particle, 35, 0x00},
};
// End of reference cases jpmjhzvynx.

// Reference cases, generated: set jyjpznntqn, 8 cases. Do not edit by hand.
enum CircleEmitBuffer : int8_t {
    circle_emit_emitter,
    circle_emit_nodes,
    circle_emit_origin,
    circle_emit_stream,
    circle_emit_pictures
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CircleEmitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CircleEmitCase {
    CircleEmitRef emitter_ref{};
    uint32_t request{};
    CircleEmitRef origin_ref{};
    int32_t life{};
    int32_t speed{};
    CircleEmitRef pictures_ref{};
    uint32_t emitter_base{};
    uint32_t emitter_live{};
    uint32_t emitter_cap{};
    uint32_t nodes_links0[2]{};
    uint32_t nodes_links1[2]{};
    uint32_t nodes_links2[2]{};
    uint32_t nodes_links3[2]{};
    int32_t origin_point[3]{};
    uint32_t stream_seed{};
    CircleEmitRef pictures_first{};
    CircleEmitRef pictures_last{};
    uint32_t pictures_values[3]{};
    CircleEmitRef free_head{};
    /// Index into circle_emit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into circle_emit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CircleEmitCase circle_emit_cases[] = {
    {{circle_emit_emitter, 0},
     0u,
     {circle_emit_origin, 0},
     51,
     65536,
     {circle_emit_pictures, 0},
     939528448u,
     0u,
     3u,
     {939528448u, 939528448u},
     {939528536u, 0u},
     {939528580u, 0u},
     {0u, 0u},
     {-133422, 7536640, 909009},
     4711u,
     {circle_emit_pictures, 12},
     {circle_emit_pictures, 16},
     {13u, 420u, 98765u},
     {circle_emit_nodes, 44},
     0,
     0,
     0,
     0},
    {{circle_emit_emitter, 0},
     1u,
     {circle_emit_origin, 0},
     53,
     65536,
     {circle_emit_pictures, 0},
     939528448u,
     3u,
     3u,
     {939528492u, 939528580u},
     {939528536u, 939528448u},
     {939528580u, 939528492u},
     {939528448u, 939528536u},
     {-133422, 7536640, 909009},
     65535u,
     {circle_emit_pictures, 12},
     {circle_emit_pictures, 20},
     {13u, 420u, 98765u},
     {-1, 0},
     0,
     0,
     0,
     0},
    {{circle_emit_emitter, 0},
     1u,
     {circle_emit_origin, 0},
     1,
     234567,
     {circle_emit_pictures, 0},
     939528448u,
     0u,
     3u,
     {939528448u, 939528448u},
     {939528536u, 0u},
     {939528580u, 0u},
     {0u, 0u},
     {-133422, 7536640, 909009},
     321u,
     {circle_emit_pictures, 12},
     {circle_emit_pictures, 16},
     {13u, 420u, 98765u},
     {circle_emit_nodes, 44},
     0,
     25,
     0,
     1},
    {{circle_emit_emitter, 0},
     3u,
     {circle_emit_origin, 0},
     17,
     164720,
     {circle_emit_pictures, 0},
     939528448u,
     0u,
     3u,
     {939528448u, 939528448u},
     {939528536u, 0u},
     {939528580u, 0u},
     {0u, 0u},
     {-133422, 7536640, 909009},
     1u,
     {circle_emit_pictures, 12},
     {circle_emit_pictures, 24},
     {13u, 420u, 98765u},
     {circle_emit_nodes, 44},
     25,
     68,
     1,
     3},
    {{circle_emit_emitter, 0},
     4u,
     {circle_emit_origin, 0},
     8,
     (-2147483647 - 1),
     {circle_emit_pictures, 0},
     939528448u,
     1u,
     3u,
     {939528492u, 939528492u},
     {939528448u, 939528448u},
     {939528580u, 0u},
     {0u, 0u},
     {-133422, 7536640, 909009},
     32768u,
     {circle_emit_pictures, 12},
     {circle_emit_pictures, 20},
     {13u, 420u, 98765u},
     {circle_emit_nodes, 88},
     93,
     40,
     4,
     2},
    {{circle_emit_emitter, 0},
     3u,
     {circle_emit_origin, 0},
     67,
     -167777,
     {circle_emit_pictures, 0},
     939528448u,
     0u,
     3u,
     {939528448u, 939528448u},
     {939528536u, 0u},
     {939528580u, 0u},
     {0u, 0u},
     {-133422, 7536640, 909009},
     4028364353u,
     {circle_emit_pictures, 12},
     {circle_emit_pictures, 24},
     {13u, 420u, 98765u},
     {circle_emit_nodes, 44},
     133,
     72,
     6,
     3},
    {{circle_emit_emitter, 0},
     1u,
     {circle_emit_origin, 0},
     1,
     234567,
     {circle_emit_pictures, 0},
     939528448u,
     0u,
     3u,
     {939528448u, 939528448u},
     {939528536u, 0u},
     {939528580u, 0u},
     {0u, 0u},
     {-133422, 7536640, 909009},
     3782276673u,
     {circle_emit_pictures, 12},
     {circle_emit_pictures, 20},
     {13u, 420u, 98765u},
     {circle_emit_nodes, 44},
     205,
     26,
     9,
     1},
    {{circle_emit_emitter, 0},
     1u,
     {circle_emit_origin, 0},
     1,
     234567,
     {circle_emit_pictures, 0},
     939528448u,
     0u,
     3u,
     {939528448u, 939528448u},
     {939528536u, 0u},
     {939528580u, 0u},
     {0u, 0u},
     {-133422, 7536640, 909009},
     1000994369u,
     {circle_emit_pictures, 12},
     {circle_emit_pictures, 24},
     {13u, 420u, 98765u},
     {circle_emit_nodes, 44},
     231,
     26,
     10,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CircleEmitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CircleEmitChange circle_emit_changes[] = {
    {circle_emit_emitter, 12, 0x01}, {circle_emit_nodes, 0, 0x2c},
    {circle_emit_nodes, 4, 0x2c},    {circle_emit_nodes, 44, 0x00},
    {circle_emit_nodes, 49, 0x11},   {circle_emit_nodes, 51, 0x38},
    {circle_emit_nodes, 52, 0xd2},   {circle_emit_nodes, 53, 0xf6},
    {circle_emit_nodes, 54, 0xfd},   {circle_emit_nodes, 55, 0xff},
    {circle_emit_nodes, 58, 0x73},   {circle_emit_nodes, 60, 0xd1},
    {circle_emit_nodes, 61, 0xde},   {circle_emit_nodes, 62, 0x0d},
    {circle_emit_nodes, 72, 0xb9},   {circle_emit_nodes, 73, 0x6b},
    {circle_emit_nodes, 74, 0xfc},   {circle_emit_nodes, 75, 0xff},
    {circle_emit_nodes, 76, 0x0d},   {circle_emit_nodes, 80, 0x01},
    {circle_emit_nodes, 84, 0x01},   {circle_emit_stream, 20, 0x00},
    {circle_emit_stream, 21, 0xdf},  {circle_emit_stream, 22, 0x3e},
    {circle_emit_stream, 23, 0x04},  {circle_emit_emitter, 12, 0x03},
    {circle_emit_nodes, 0, 0x2c},    {circle_emit_nodes, 4, 0x84},
    {circle_emit_nodes, 49, 0x11},   {circle_emit_nodes, 51, 0x38},
    {circle_emit_nodes, 52, 0xd2},   {circle_emit_nodes, 53, 0xf6},
    {circle_emit_nodes, 54, 0xfd},   {circle_emit_nodes, 55, 0xff},
    {circle_emit_nodes, 58, 0x73},   {circle_emit_nodes, 60, 0xd1},
    {circle_emit_nodes, 61, 0xde},   {circle_emit_nodes, 62, 0x0d},
    {circle_emit_nodes, 72, 0x90},   {circle_emit_nodes, 73, 0x7c},
    {circle_emit_nodes, 74, 0xfd},   {circle_emit_nodes, 75, 0xff},
    {circle_emit_nodes, 76, 0x0d},   {circle_emit_nodes, 80, 0x11},
    {circle_emit_nodes, 84, 0x11},   {circle_emit_nodes, 92, 0x2c},
    {circle_emit_nodes, 93, 0x11},   {circle_emit_nodes, 95, 0x38},
    {circle_emit_nodes, 96, 0xd2},   {circle_emit_nodes, 97, 0xf6},
    {circle_emit_nodes, 98, 0xfd},   {circle_emit_nodes, 99, 0xff},
    {circle_emit_nodes, 102, 0x73},  {circle_emit_nodes, 104, 0xd1},
    {circle_emit_nodes, 105, 0xde},  {circle_emit_nodes, 106, 0x0d},
    {circle_emit_nodes, 108, 0x22},  {circle_emit_nodes, 109, 0xd0},
    {circle_emit_nodes, 110, 0xfd},  {circle_emit_nodes, 111, 0xff},
    {circle_emit_nodes, 116, 0x2a},  {circle_emit_nodes, 117, 0x3d},
    {circle_emit_nodes, 118, 0x01},  {circle_emit_nodes, 120, 0xa4},
    {circle_emit_nodes, 121, 0x01},  {circle_emit_nodes, 124, 0x11},
    {circle_emit_nodes, 128, 0x11},  {circle_emit_nodes, 133, 0x11},
    {circle_emit_nodes, 135, 0x38},  {circle_emit_nodes, 136, 0x58},
    {circle_emit_nodes, 137, 0x11},  {circle_emit_nodes, 139, 0x38},
    {circle_emit_nodes, 140, 0xd2},  {circle_emit_nodes, 141, 0xf6},
    {circle_emit_nodes, 142, 0xfd},  {circle_emit_nodes, 143, 0xff},
    {circle_emit_nodes, 146, 0x73},  {circle_emit_nodes, 148, 0xd1},
    {circle_emit_nodes, 149, 0xde},  {circle_emit_nodes, 150, 0x0d},
    {circle_emit_nodes, 152, 0xf0},  {circle_emit_nodes, 153, 0x2b},
    {circle_emit_nodes, 154, 0x02},  {circle_emit_nodes, 160, 0xff},
    {circle_emit_nodes, 161, 0x43},  {circle_emit_nodes, 162, 0x01},
    {circle_emit_nodes, 164, 0x0d},  {circle_emit_nodes, 168, 0x11},
    {circle_emit_nodes, 172, 0x11},  {circle_emit_stream, 20, 0x3a},
    {circle_emit_stream, 21, 0x87},  {circle_emit_stream, 22, 0xbe},
    {circle_emit_stream, 23, 0x18},  {circle_emit_emitter, 12, 0x03},
    {circle_emit_nodes, 4, 0x84},    {circle_emit_nodes, 44, 0x58},
    {circle_emit_nodes, 92, 0x2c},   {circle_emit_nodes, 93, 0x11},
    {circle_emit_nodes, 95, 0x38},   {circle_emit_nodes, 96, 0xd2},
    {circle_emit_nodes, 97, 0xf6},   {circle_emit_nodes, 98, 0xfd},
    {circle_emit_nodes, 99, 0xff},   {circle_emit_nodes, 102, 0x73},
    {circle_emit_nodes, 104, 0xd1},  {circle_emit_nodes, 105, 0xde},
    {circle_emit_nodes, 106, 0x0d},  {circle_emit_nodes, 119, 0x80},
    {circle_emit_nodes, 120, 0x0d},  {circle_emit_nodes, 124, 0x08},
    {circle_emit_nodes, 128, 0x08},  {circle_emit_nodes, 133, 0x11},
    {circle_emit_nodes, 135, 0x38},  {circle_emit_nodes, 136, 0x58},
    {circle_emit_nodes, 137, 0x11},  {circle_emit_nodes, 139, 0x38},
    {circle_emit_nodes, 140, 0xd2},  {circle_emit_nodes, 141, 0xf6},
    {circle_emit_nodes, 142, 0xfd},  {circle_emit_nodes, 143, 0xff},
    {circle_emit_nodes, 146, 0x73},  {circle_emit_nodes, 148, 0xd1},
    {circle_emit_nodes, 149, 0xde},  {circle_emit_nodes, 150, 0x0d},
    {circle_emit_nodes, 163, 0x80},  {circle_emit_nodes, 164, 0xa4},
    {circle_emit_nodes, 165, 0x01},  {circle_emit_nodes, 168, 0x08},
    {circle_emit_nodes, 172, 0x08},  {circle_emit_stream, 20, 0x7a},
    {circle_emit_stream, 21, 0x0e},  {circle_emit_stream, 22, 0x2c},
    {circle_emit_stream, 23, 0x52},  {circle_emit_emitter, 12, 0x03},
    {circle_emit_nodes, 0, 0x2c},    {circle_emit_nodes, 4, 0x84},
    {circle_emit_nodes, 49, 0x11},   {circle_emit_nodes, 51, 0x38},
    {circle_emit_nodes, 52, 0xd2},   {circle_emit_nodes, 53, 0xf6},
    {circle_emit_nodes, 54, 0xfd},   {circle_emit_nodes, 55, 0xff},
    {circle_emit_nodes, 58, 0x73},   {circle_emit_nodes, 60, 0xd1},
    {circle_emit_nodes, 61, 0xde},   {circle_emit_nodes, 62, 0x0d},
    {circle_emit_nodes, 72, 0x61},   {circle_emit_nodes, 73, 0x8f},
    {circle_emit_nodes, 74, 0x02},   {circle_emit_nodes, 76, 0xcd},
    {circle_emit_nodes, 77, 0x81},   {circle_emit_nodes, 78, 0x01},
    {circle_emit_nodes, 80, 0x43},   {circle_emit_nodes, 84, 0x43},
    {circle_emit_nodes, 92, 0x2c},   {circle_emit_nodes, 93, 0x11},
    {circle_emit_nodes, 95, 0x38},   {circle_emit_nodes, 96, 0xd2},
    {circle_emit_nodes, 97, 0xf6},   {circle_emit_nodes, 98, 0xfd},
    {circle_emit_nodes, 99, 0xff},   {circle_emit_nodes, 102, 0x73},
    {circle_emit_nodes, 104, 0xd1},  {circle_emit_nodes, 105, 0xde},
    {circle_emit_nodes, 106, 0x0d},  {circle_emit_nodes, 108, 0x42},
    {circle_emit_nodes, 109, 0x3a},  {circle_emit_nodes, 110, 0x02},
    {circle_emit_nodes, 116, 0xf3},  {circle_emit_nodes, 117, 0xbc},
    {circle_emit_nodes, 118, 0xfe},  {circle_emit_nodes, 119, 0xff},
    {circle_emit_nodes, 120, 0xa4},  {circle_emit_nodes, 121, 0x01},
    {circle_emit_nodes, 124, 0x43},  {circle_emit_nodes, 128, 0x43},
    {circle_emit_nodes, 133, 0x11},  {circle_emit_nodes, 135, 0x38},
    {circle_emit_nodes, 136, 0x58},  {circle_emit_nodes, 137, 0x11},
    {circle_emit_nodes, 139, 0x38},  {circle_emit_nodes, 140, 0xd2},
    {circle_emit_nodes, 141, 0xf6},  {circle_emit_nodes, 142, 0xfd},
    {circle_emit_nodes, 143, 0xff},  {circle_emit_nodes, 146, 0x73},
    {circle_emit_nodes, 148, 0xd1},  {circle_emit_nodes, 149, 0xde},
    {circle_emit_nodes, 150, 0x0d},  {circle_emit_nodes, 152, 0xbe},
    {circle_emit_nodes, 153, 0xc9},  {circle_emit_nodes, 154, 0xfd},
    {circle_emit_nodes, 155, 0xff},  {circle_emit_nodes, 160, 0xfe},
    {circle_emit_nodes, 161, 0xb5},  {circle_emit_nodes, 162, 0xfe},
    {circle_emit_nodes, 163, 0xff},  {circle_emit_nodes, 164, 0xa4},
    {circle_emit_nodes, 165, 0x01},  {circle_emit_nodes, 168, 0x43},
    {circle_emit_nodes, 172, 0x43},  {circle_emit_stream, 20, 0x7a},
    {circle_emit_stream, 21, 0x8e},  {circle_emit_stream, 22, 0x1e},
    {circle_emit_stream, 23, 0x36},  {circle_emit_emitter, 12, 0x01},
    {circle_emit_nodes, 0, 0x2c},    {circle_emit_nodes, 4, 0x2c},
    {circle_emit_nodes, 44, 0x00},   {circle_emit_nodes, 49, 0x11},
    {circle_emit_nodes, 51, 0x38},   {circle_emit_nodes, 52, 0xd2},
    {circle_emit_nodes, 53, 0xf6},   {circle_emit_nodes, 54, 0xfd},
    {circle_emit_nodes, 55, 0xff},   {circle_emit_nodes, 58, 0x73},
    {circle_emit_nodes, 60, 0xd1},   {circle_emit_nodes, 61, 0xde},
    {circle_emit_nodes, 62, 0x0d},   {circle_emit_nodes, 72, 0xb9},
    {circle_emit_nodes, 73, 0x6b},   {circle_emit_nodes, 74, 0xfc},
    {circle_emit_nodes, 75, 0xff},   {circle_emit_nodes, 76, 0xa4},
    {circle_emit_nodes, 77, 0x01},   {circle_emit_nodes, 80, 0x01},
    {circle_emit_nodes, 84, 0x01},   {circle_emit_stream, 20, 0x00},
    {circle_emit_stream, 21, 0x00},  {circle_emit_stream, 22, 0x00},
    {circle_emit_stream, 23, 0x40},  {circle_emit_emitter, 12, 0x01},
    {circle_emit_nodes, 0, 0x2c},    {circle_emit_nodes, 4, 0x2c},
    {circle_emit_nodes, 44, 0x00},   {circle_emit_nodes, 49, 0x11},
    {circle_emit_nodes, 51, 0x38},   {circle_emit_nodes, 52, 0xd2},
    {circle_emit_nodes, 53, 0xf6},   {circle_emit_nodes, 54, 0xfd},
    {circle_emit_nodes, 55, 0xff},   {circle_emit_nodes, 58, 0x73},
    {circle_emit_nodes, 60, 0xd1},   {circle_emit_nodes, 61, 0xde},
    {circle_emit_nodes, 62, 0x0d},   {circle_emit_nodes, 72, 0xb9},
    {circle_emit_nodes, 73, 0x6b},   {circle_emit_nodes, 74, 0xfc},
    {circle_emit_nodes, 75, 0xff},   {circle_emit_nodes, 76, 0xa4},
    {circle_emit_nodes, 77, 0x01},   {circle_emit_nodes, 80, 0x01},
    {circle_emit_nodes, 84, 0x01},   {circle_emit_stream, 20, 0x00},
    {circle_emit_stream, 21, 0x00},  {circle_emit_stream, 22, 0x55},
    {circle_emit_stream, 23, 0x55},
};

enum CircleEmitCalled : uint8_t { circle_emit_calls_stream };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CircleEmitCall {
    CircleEmitCalled called{};
    uint8_t argument_count{};
    CircleEmitRef arguments[1]{};
    CircleEmitRef result{};
};

inline constexpr CircleEmitCall circle_emit_calls[] = {
    {circle_emit_calls_stream, 0, {}, {circle_emit_stream, 0}},
    {circle_emit_calls_stream, 0, {}, {circle_emit_stream, 0}},
    {circle_emit_calls_stream, 0, {}, {circle_emit_stream, 0}},
    {circle_emit_calls_stream, 0, {}, {circle_emit_stream, 0}},
    {circle_emit_calls_stream, 0, {}, {circle_emit_stream, 0}},
    {circle_emit_calls_stream, 0, {}, {circle_emit_stream, 0}},
    {circle_emit_calls_stream, 0, {}, {circle_emit_stream, 0}},
    {circle_emit_calls_stream, 0, {}, {circle_emit_stream, 0}},
    {circle_emit_calls_stream, 0, {}, {circle_emit_stream, 0}},
    {circle_emit_calls_stream, 0, {}, {circle_emit_stream, 0}},
    {circle_emit_calls_stream, 0, {}, {circle_emit_stream, 0}},
};
// End of reference cases jyjpznntqn.

/// Seeds all bytes, including the screen position a later draw will set.
template <class Record>
Record marked_particle() {
    std::array<uint8_t, sizeof(Record)> bytes{};
    bytes.fill(0xa5);
    return std::bit_cast<Record>(bytes);
}

/// Applies the recorded writes to the pre-tick state, keeping all untouched bytes.
template <class Record, class Case, class Change>
Record expected_particle(const Record& before, const Case& sample, const Change* changes) {
    auto bytes = std::bit_cast<std::array<uint8_t, sizeof(Record)>>(before);
    for (uint32_t i = 0; i < sample.change_count; ++i) {
        const auto& change = changes[sample.first_change + i];
        OA_CHECK(change.buffer == sample.particle_ref.buffer);
        OA_CHECK(change.offset < bytes.size());
        if (change.offset < bytes.size())
            bytes[change.offset] = change.value;
    }
    return std::bit_cast<Record>(bytes);
}

/// Checks that initialization returns the destination and preserves every untouched field.
template <class Record, class Case>
void check_particle_start(
    const Case& sample, const Record& particle, const Record& result, const Record& expected
) {
    OA_CHECK(sample.result.buffer == sample.particle_ref.buffer);
    OA_CHECK(sample.result.offset == sample.particle_ref.offset);
    OA_CHECK(&result == &particle);
    OA_CHECK(std::memcmp(&particle, &expected, sizeof(Record)) == 0);
}

/// Reads a three-axis position or speed in fixed-point units.
map::CellPoint particle_point(const int32_t (&values)[3]) {
    return {values[0], values[1], values[2]};
}

/// Loads two frames with different durations in the second sequence slot.
template <class Case>
std::array<oa::formats::gaf::Sequence, 2> damage_sequences(const Case& sample) {
    std::array<oa::formats::gaf::Sequence, 2> sequences{};
    auto& sequence = sequences[1];
    sequence.repeat_flags = sample.animation_repeat;
    sequence.frames.resize(sample.animation_count);
    sequence.frames[0].duration = sample.animation_first_ticks;
    sequence.frames[1].duration = sample.animation_second_ticks;
    return sequences;
}

/// Checks the full record for each initial state and each life and animation step.
void check_particle_records() {
    OA_CHECK(std::size(map::spray_phase_value) == 6);
    for (const auto& sample : circle_start_cases) {
        auto particle = marked_particle<fx::CircleParticle>();
        const auto expected = expected_particle(particle, sample, circle_start_changes);
        const auto& result = fx::render_start_circle(
            particle,
            particle_point(sample.origin_point),
            particle_point(sample.speed_point),
            sample.life,
            sample.sequence
        );
        check_particle_start(sample, particle, result, expected);
    }

    for (const auto& sample : flame_start_cases) {
        auto particle = marked_particle<fx::FlameParticle>();
        const auto expected = expected_particle(particle, sample, flame_start_changes);
        const auto& result = fx::render_fill_particle_record(
            particle,
            particle_point(sample.origin_point),
            particle_point(sample.speed_point),
            sample.life,
            sample.kind
        );
        check_particle_start(sample, particle, result, expected);
    }

    for (const auto& sample : flame_tick_cases) {
        auto particle = marked_particle<fx::FlameParticle>();
        particle.position = particle_point(sample.particle_point);
        particle.velocity = particle_point(sample.particle_speed);
        particle.life = sample.particle_life;
        const auto expected = expected_particle(particle, sample, flame_tick_changes);
        const auto actual = fx::render_step_particle_life(particle);
        OA_CHECK(static_cast<int>(actual) == sample.result);
        OA_CHECK(std::memcmp(&particle, &expected, sizeof(particle)) == 0);
    }

    for (const auto& sample : wake_start_cases) {
        auto particle = marked_particle<map::WaterDroplet>();
        const auto expected = expected_particle(particle, sample, wake_start_changes);
        const auto& result = fx::render_init_effect_node(
            particle,
            particle_point(sample.origin_point),
            particle_point(sample.speed_point),
            sample.stage,
            sample.period
        );
        check_particle_start(sample, particle, result, expected);
    }

    for (const auto& sample : spray_start_cases) {
        auto particle = marked_particle<fx::SprayParticle>();
        const auto expected = expected_particle(particle, sample, spray_start_changes);
        const auto& result = fx::render_store_two_vectors(
            particle,
            particle_point(sample.origin_point),
            particle_point(sample.speed_point),
            sample.sequence
        );
        check_particle_start(sample, particle, result, expected);
    }

    for (const auto& sample : splash_start_cases) {
        auto particle = marked_particle<fx::SplashParticle>();
        const auto expected = expected_particle(particle, sample, splash_start_changes);
        const auto& result = fx::render_init_splash_particle(
            particle, particle_point(sample.origin_point), sample.sequence
        );
        check_particle_start(sample, particle, result, expected);
    }

    for (const auto& sample : damage_start_cases) {
        const auto sequences = damage_sequences(sample);
        auto particle = marked_particle<fx::DamageFlame>();
        auto expected = expected_particle(particle, sample, damage_start_changes);
        OA_CHECK(expected.cursor.sequence == sample.animation_token);
        expected.cursor.sequence = 2;
        const auto& result = fx::render_init_spray_particle(
            particle, particle_point(sample.origin_point), 2, sequences
        );
        check_particle_start(sample, particle, result, expected);
    }

    for (const auto& sample : damage_tick_cases) {
        const auto sequences = damage_sequences(sample);
        auto particle = marked_particle<fx::DamageFlame>();
        particle.life = sample.particle_life;
        particle.cursor.frame = sample.particle_frame;
        particle.cursor.remaining = sample.particle_remaining;
        particle.cursor.repeat = sample.particle_repeat;
        particle.cursor.sequence = sample.particle_token;
        auto expected = expected_particle(particle, sample, damage_tick_changes);
        // Map the recorded sequence to the one-based slot, preserving a cleared cursor.
        if (expected.cursor.sequence != 0) {
            OA_CHECK(expected.cursor.sequence == sample.particle_token);
            expected.cursor.sequence = 2;
        }
        if (particle.cursor.sequence != 0)
            particle.cursor.sequence = 2;
        const auto actual = fx::render_step_particle_transform(particle, sequences);
        OA_CHECK(static_cast<int>(actual) == sample.result);
        OA_CHECK(std::memcmp(&particle, &expected, sizeof(particle)) == 0);
    }
}

// clang-format off
// Reference cases, generated: set hpyxvrmzqm, 9 cases. Do not edit by hand.
enum FlameDrawBuffer : int8_t { flame_draw_item, flame_draw_game, flame_draw_first, flame_draw_other, flame_draw_last };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlameDrawRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FlameDrawCase {
    const char* name{};
    FlameDrawRef particle{};
    int32_t item_position[3]{};
    int32_t item_life{};
    int32_t item_initial{};
    int32_t item_kind{};
    int32_t game_x{};
    int32_t game_y{};
    FlameDrawRef game_primary{};
    FlameDrawRef game_second{};
    FlameDrawRef game_third{};
    int32_t game_view[4]{};
    uint16_t first_count{};
    uint32_t first_frame0{};
    uint32_t first_frame1{};
    uint32_t first_frame2{};
    uint32_t first_frame3{};
    uint32_t first_frame4{};
    uint32_t first_frame5{};
    uint16_t other_count{};
    uint32_t other_frame0{};
    uint32_t other_frame1{};
    uint32_t other_frame2{};
    uint32_t other_frame3{};
    uint32_t other_frame4{};
    uint32_t other_frame5{};
    uint16_t last_count{};
    uint32_t last_frame0{};
    uint32_t last_frame1{};
    uint32_t last_frame2{};
    uint32_t last_frame3{};
    uint32_t last_frame4{};
    uint32_t last_frame5{};
    FlameDrawRef match{};
    /// Index into flame_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FlameDrawCase flame_draw_cases[] = {
    {"first frame", {flame_draw_item, 0}, {1280510, -137421, 4394238}, 10, 10, 0, 12, -2, {flame_draw_first, 0}, {flame_draw_other, 0}, {flame_draw_last, 0}, {-100, -100, 100, 100}, 6u, 101u, 102u, 103u, 104u, 105u, 106u, 5u, 201u, 202u, 203u, 204u, 205u, 0u, 4u, 301u, 302u, 303u, 304u, 0u, 0u, {flame_draw_game, 0}, 0, 2},
    {"middle frame", {flame_draw_item, 0}, {-133635, 520158, -4141585}, 5, 10, 1, 12, -2, {flame_draw_first, 0}, {flame_draw_other, 0}, {flame_draw_last, 0}, {-100, -100, 100, 100}, 6u, 101u, 102u, 103u, 104u, 105u, 106u, 5u, 201u, 202u, 203u, 204u, 205u, 0u, 4u, 301u, 302u, 303u, 304u, 0u, 0u, {flame_draw_game, 0}, 2, 2},
    {"last frame", {flame_draw_item, 0}, {1280510, -137421, 4394238}, 1, 10, 2, 12, -2, {flame_draw_first, 0}, {flame_draw_other, 0}, {flame_draw_last, 0}, {-100, -100, 100, 100}, 6u, 101u, 102u, 103u, 104u, 105u, 106u, 5u, 201u, 202u, 203u, 204u, 205u, 0u, 4u, 301u, 302u, 303u, 304u, 0u, 0u, {flame_draw_game, 0}, 4, 2},
    {"uncommon kind", {flame_draw_item, 0}, {1280510, -137421, 4394238}, 2, 10, -1, 12, -2, {flame_draw_first, 0}, {flame_draw_other, 0}, {flame_draw_last, 0}, {-100, -100, 100, 100}, 6u, 101u, 102u, 103u, 104u, 105u, 106u, 5u, 201u, 202u, 203u, 204u, 205u, 0u, 4u, 301u, 302u, 303u, 304u, 0u, 0u, {flame_draw_game, 0}, 6, 2},
    {"long lifetime", {flame_draw_item, 0}, {1280510, -137421, 4394238}, 268435456, 1073741824, 0, 12, -2, {flame_draw_first, 0}, {flame_draw_other, 0}, {flame_draw_last, 0}, {-100, -100, 100, 100}, 6u, 101u, 102u, 103u, 104u, 105u, 106u, 5u, 201u, 202u, 203u, 204u, 205u, 0u, 4u, 301u, 302u, 303u, 304u, 0u, 0u, {flame_draw_game, 0}, 8, 2},
    {"signed quotient", {flame_draw_item, 0}, {1280510, -137421, 4394238}, 850000000, 1500000000, 0, 12, -2, {flame_draw_first, 0}, {flame_draw_other, 0}, {flame_draw_last, 0}, {-100, -100, 100, 100}, 6u, 101u, 102u, 103u, 104u, 105u, 106u, 5u, 201u, 202u, 203u, 204u, 205u, 0u, 4u, 301u, 302u, 303u, 304u, 0u, 0u, {flame_draw_game, 0}, 10, 2},
    {"diesel first frame", {flame_draw_item, 0}, {1280510, -137421, 4394238}, 10, 10, 2, 12, -2, {flame_draw_first, 0}, {flame_draw_other, 0}, {flame_draw_last, 0}, {-100, -100, 100, 100}, 6u, 101u, 102u, 103u, 104u, 105u, 106u, 5u, 201u, 202u, 203u, 204u, 205u, 0u, 4u, 301u, 302u, 303u, 304u, 0u, 0u, {flame_draw_game, 0}, 12, 2},
    {"view corner", {flame_draw_item, 0}, {7340032, 0, 6422528}, 1, 10, 0, 12, -2, {flame_draw_first, 0}, {flame_draw_other, 0}, {flame_draw_last, 0}, {-100, -100, 100, 100}, 6u, 101u, 102u, 103u, 104u, 105u, 106u, 5u, 201u, 202u, 203u, 204u, 205u, 0u, 4u, 301u, 302u, 303u, 304u, 0u, 0u, {flame_draw_game, 0}, 14, 2},
    {"clipped", {flame_draw_item, 0}, {(-2147483647 - 1), 2147483647, 2147483647}, 9, 10, 1, 2147483647, (-2147483647 - 1), {flame_draw_first, 0}, {flame_draw_other, 0}, {flame_draw_last, 0}, {-100, -100, 100, 100}, 6u, 101u, 102u, 103u, 104u, 105u, 106u, 5u, 201u, 202u, 203u, 204u, 205u, 0u, 4u, 301u, 302u, 303u, 304u, 0u, 0u, {flame_draw_game, 0}, 16, 1},
};
enum FlameDrawCalled : uint8_t { flame_draw_calls_inside, flame_draw_calls_draw };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FlameDrawCall {
    FlameDrawCalled called{};
    uint8_t argument_count{};
    FlameDrawRef arguments[6]{};
    FlameDrawRef result{};
};
inline constexpr FlameDrawCall flame_draw_calls[] = {
    {flame_draw_calls_inside, 3, {{flame_draw_game, 106052}, {-1, 7}, {-1, 71}}, {-1, 1}},
    {flame_draw_calls_draw, 6, {{-1, 101}, {-1, 7}, {-1, 71}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {flame_draw_calls_inside, 3, {{flame_draw_game, 106052}, {-1, 4294967281}, {-1, 4294967231}}, {-1, 1}},
    {flame_draw_calls_draw, 6, {{-1, 203}, {-1, 4294967281}, {-1, 4294967231}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {flame_draw_calls_inside, 3, {{flame_draw_game, 106052}, {-1, 7}, {-1, 71}}, {-1, 1}},
    {flame_draw_calls_draw, 6, {{-1, 304}, {-1, 7}, {-1, 71}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {flame_draw_calls_inside, 3, {{flame_draw_game, 106052}, {-1, 7}, {-1, 71}}, {-1, 1}},
    {flame_draw_calls_draw, 6, {{-1, 105}, {-1, 7}, {-1, 71}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {flame_draw_calls_inside, 3, {{flame_draw_game, 106052}, {-1, 7}, {-1, 71}}, {-1, 1}},
    {flame_draw_calls_draw, 6, {{-1, 101}, {-1, 7}, {-1, 71}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {flame_draw_calls_inside, 3, {{flame_draw_game, 106052}, {-1, 7}, {-1, 71}}, {-1, 1}},
    {flame_draw_calls_draw, 6, {{-1, 101}, {-1, 7}, {-1, 71}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {flame_draw_calls_inside, 3, {{flame_draw_game, 106052}, {-1, 7}, {-1, 71}}, {-1, 1}},
    {flame_draw_calls_draw, 6, {{-1, 301}, {-1, 7}, {-1, 71}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {flame_draw_calls_inside, 3, {{flame_draw_game, 106052}, {-1, 100}, {-1, 100}}, {-1, 1}},
    {flame_draw_calls_draw, 6, {{-1, 106}, {-1, 100}, {-1, 100}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {flame_draw_calls_inside, 3, {{flame_draw_game, 106052}, {-1, 2147450881}, {-1, 2147500032}}, {-1, 0}},
};
// End of reference cases hpyxvrmzqm.
// Reference cases, generated: set qmnngngwjk, 7 cases. Do not edit by hand.
enum SmokeDrawBuffer : int8_t { smoke_draw_item, smoke_draw_game, smoke_draw_first, smoke_draw_other, smoke_draw_last };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SmokeDrawRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SmokeDrawCase {
    const char* name{};
    SmokeDrawRef particle{};
    uint8_t item_kind{};
    int32_t item_position[3]{};
    int32_t item_frame{};
    uint8_t item_steam{};
    int32_t game_x{};
    int32_t game_y{};
    SmokeDrawRef game_primary{};
    SmokeDrawRef game_second{};
    SmokeDrawRef game_third{};
    int32_t game_view[4]{};
    uint16_t first_count{};
    uint32_t first_frame0{};
    uint32_t first_frame1{};
    uint32_t first_frame2{};
    uint32_t first_frame3{};
    uint32_t first_frame4{};
    uint32_t first_frame5{};
    uint16_t other_count{};
    uint32_t other_frame0{};
    uint32_t other_frame1{};
    uint32_t other_frame2{};
    uint32_t other_frame3{};
    uint32_t other_frame4{};
    uint32_t other_frame5{};
    uint16_t last_count{};
    uint32_t last_frame0{};
    uint32_t last_frame1{};
    uint32_t last_frame2{};
    uint32_t last_frame3{};
    uint32_t last_frame4{};
    uint32_t last_frame5{};
    SmokeDrawRef match{};
    /// Index into smoke_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SmokeDrawCase smoke_draw_cases[] = {
    {"first frame", {smoke_draw_item, 0}, 0u, {1280510, -137421, 4394238}, 0, 0u, 12, -2, {smoke_draw_first, 0}, {smoke_draw_other, 0}, {smoke_draw_last, 0}, {-100, -100, 100, 100}, 6u, 101u, 102u, 103u, 104u, 105u, 106u, 5u, 201u, 202u, 203u, 204u, 205u, 0u, 4u, 301u, 302u, 303u, 304u, 0u, 0u, {smoke_draw_game, 0}, 0, 2},
    {"middle frame", {smoke_draw_item, 0}, 1u, {-133635, 520158, -4141585}, 3, 0u, 12, -2, {smoke_draw_first, 0}, {smoke_draw_other, 0}, {smoke_draw_last, 0}, {-100, -100, 100, 100}, 6u, 101u, 102u, 103u, 104u, 105u, 106u, 5u, 201u, 202u, 203u, 204u, 205u, 0u, 4u, 301u, 302u, 303u, 304u, 0u, 0u, {smoke_draw_game, 0}, 2, 2},
    {"last frame", {smoke_draw_item, 0}, 2u, {1280510, -137421, 4394238}, 3, 2u, 12, -2, {smoke_draw_first, 0}, {smoke_draw_other, 0}, {smoke_draw_last, 0}, {-100, -100, 100, 100}, 6u, 101u, 102u, 103u, 104u, 105u, 106u, 5u, 201u, 202u, 203u, 204u, 205u, 0u, 4u, 301u, 302u, 303u, 304u, 0u, 0u, {smoke_draw_game, 0}, 4, 2},
    {"uncommon kind", {smoke_draw_item, 0}, 255u, {1280510, -137421, 4394238}, 4, 0u, 12, -2, {smoke_draw_first, 0}, {smoke_draw_other, 0}, {smoke_draw_last, 0}, {-100, -100, 100, 100}, 6u, 101u, 102u, 103u, 104u, 105u, 106u, 5u, 201u, 202u, 203u, 204u, 205u, 0u, 4u, 301u, 302u, 303u, 304u, 0u, 0u, {smoke_draw_game, 0}, 6, 2},
    {"steam only", {smoke_draw_item, 0}, 0u, {1280510, -137421, 4394238}, 1, 1u, 12, -2, {smoke_draw_first, 0}, {smoke_draw_other, 0}, {smoke_draw_last, 0}, {-100, -100, 100, 100}, 6u, 101u, 102u, 103u, 104u, 105u, 106u, 5u, 201u, 202u, 203u, 204u, 205u, 0u, 4u, 301u, 302u, 303u, 304u, 0u, 0u, {smoke_draw_game, 0}, 8, 2},
    {"view corner", {smoke_draw_item, 0}, 0u, {7340032, 0, 6422528}, 5, 0u, 12, -2, {smoke_draw_first, 0}, {smoke_draw_other, 0}, {smoke_draw_last, 0}, {-100, -100, 100, 100}, 6u, 101u, 102u, 103u, 104u, 105u, 106u, 5u, 201u, 202u, 203u, 204u, 205u, 0u, 4u, 301u, 302u, 303u, 304u, 0u, 0u, {smoke_draw_game, 0}, 10, 2},
    {"clipped", {smoke_draw_item, 0}, 1u, {(-2147483647 - 1), 2147483647, 2147483647}, 1, 0u, 2147483647, (-2147483647 - 1), {smoke_draw_first, 0}, {smoke_draw_other, 0}, {smoke_draw_last, 0}, {-100, -100, 100, 100}, 6u, 101u, 102u, 103u, 104u, 105u, 106u, 5u, 201u, 202u, 203u, 204u, 205u, 0u, 4u, 301u, 302u, 303u, 304u, 0u, 0u, {smoke_draw_game, 0}, 12, 1},
};
enum SmokeDrawCalled : uint8_t { smoke_draw_calls_inside, smoke_draw_calls_draw };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SmokeDrawCall {
    SmokeDrawCalled called{};
    uint8_t argument_count{};
    SmokeDrawRef arguments[6]{};
    SmokeDrawRef result{};
};
inline constexpr SmokeDrawCall smoke_draw_calls[] = {
    {smoke_draw_calls_inside, 3, {{smoke_draw_game, 106052}, {-1, 7}, {-1, 71}}, {-1, 1}},
    {smoke_draw_calls_draw, 6, {{-1, 101}, {-1, 7}, {-1, 71}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {smoke_draw_calls_inside, 3, {{smoke_draw_game, 106052}, {-1, 4294967281}, {-1, 4294967231}}, {-1, 1}},
    {smoke_draw_calls_draw, 6, {{-1, 204}, {-1, 4294967281}, {-1, 4294967231}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {smoke_draw_calls_inside, 3, {{smoke_draw_game, 106052}, {-1, 7}, {-1, 71}}, {-1, 1}},
    {smoke_draw_calls_draw, 6, {{-1, 304}, {-1, 7}, {-1, 71}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {smoke_draw_calls_inside, 3, {{smoke_draw_game, 106052}, {-1, 7}, {-1, 71}}, {-1, 1}},
    {smoke_draw_calls_draw, 6, {{-1, 205}, {-1, 7}, {-1, 71}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {smoke_draw_calls_inside, 3, {{smoke_draw_game, 106052}, {-1, 7}, {-1, 71}}, {-1, 1}},
    {smoke_draw_calls_draw, 6, {{-1, 302}, {-1, 7}, {-1, 71}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {smoke_draw_calls_inside, 3, {{smoke_draw_game, 106052}, {-1, 100}, {-1, 100}}, {-1, 1}},
    {smoke_draw_calls_draw, 6, {{-1, 106}, {-1, 100}, {-1, 100}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {smoke_draw_calls_inside, 3, {{smoke_draw_game, 106052}, {-1, 2147450881}, {-1, 2147500032}}, {-1, 0}},
};
// End of reference cases qmnngngwjk.
// Reference cases, generated: set szqjtjywzn, 7 cases. Do not edit by hand.
enum FallingDropBuffer : int8_t { falling_drop_item, falling_drop_game, falling_drop_plots, falling_drop_pool };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FallingDropRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FallingDropCase {
    const char* name{};
    FallingDropRef particle{};
    uint32_t item_sequence{};
    int32_t item_position[3]{};
    int32_t item_velocity[3]{};
    int32_t game_width{};
    int32_t game_height{};
    int32_t game_gravity{};
    uint8_t game_sea{};
    FallingDropRef game_terrain{};
    uint8_t plots_corner0{};
    uint8_t plots_corner1{};
    uint8_t plots_corner2{};
    uint8_t plots_corner3{};
    FallingDropRef match{};
    FallingDropRef emitter{};
    uint8_t result{};
    /// Index into falling_drop_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into falling_drop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FallingDropCase falling_drop_cases[] = {
    {"above ground", {falling_drop_item, 0}, 901u, {65809, 403555, 135441}, {458757, 260240, 204526}, 2, 2, 34, 2u, {falling_drop_plots, 0}, 9u, 9u, 9u, 9u, {falling_drop_game, 0}, {falling_drop_pool, 0}, 1u, 0, 9, 0, 0},
    {"touching ground", {falling_drop_item, 0}, 901u, {65809, 403555, 135441}, {458757, 199684, 204526}, 2, 2, 34, 8u, {falling_drop_plots, 0}, 9u, 9u, 9u, 9u, {falling_drop_game, 0}, {falling_drop_pool, 0}, 0u, 9, 10, 0, 1},
    {"touching sea", {falling_drop_item, 0}, 901u, {65809, 403555, 135441}, {458757, 199684, 204526}, 2, 2, 34, 9u, {falling_drop_plots, 0}, 16u, 16u, 16u, 16u, {falling_drop_game, 0}, {falling_drop_pool, 0}, 0u, 19, 10, 1, 0},
    {"submerged", {falling_drop_item, 0}, 901u, {65809, 403555, 135441}, {458757, 199684, 204526}, 2, 2, 34, 190u, {falling_drop_plots, 0}, 200u, 200u, 200u, 200u, {falling_drop_game, 0}, {falling_drop_pool, 0}, 0u, 29, 10, 1, 0},
    {"falling onto slope", {falling_drop_item, 0}, 901u, {65809, 403555, 135441}, {458757, -183185, 204526}, 2, 2, 34, 1u, {falling_drop_plots, 0}, 8u, 32u, 4u, 28u, {falling_drop_game, 0}, {falling_drop_pool, 0}, 0u, 39, 9, 1, 1},
    {"negative height", {falling_drop_item, 0}, 901u, {65809, 403555, 135441}, {458757, -520483, 204526}, 2, 2, 34, 0u, {falling_drop_plots, 0}, 10u, 10u, 10u, 10u, {falling_drop_game, 0}, {falling_drop_pool, 0}, 0u, 48, 10, 2, 0},
    {"wrapped motion", {falling_drop_item, 0}, 901u, {2147483647, (-2147483647 - 1), (-2147483647 - 1)}, {257, (-2147483647 - 1), -20771}, 2, 2, 4096, 255u, {falling_drop_plots, 0}, 12u, 12u, 12u, 12u, {falling_drop_game, 0}, {falling_drop_pool, 0}, 1u, 58, 12, 2, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FallingDropChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FallingDropChange falling_drop_changes[] = {
    {falling_drop_item, 16, 0x16},
    {falling_drop_item, 18, 0x08},
    {falling_drop_item, 20, 0xf3},
    {falling_drop_item, 21, 0x20},
    {falling_drop_item, 22, 0x0a},
    {falling_drop_item, 24, 0xff},
    {falling_drop_item, 25, 0x2f},
    {falling_drop_item, 26, 0x05},
    {falling_drop_item, 32, 0x6e},
    {falling_drop_item, 16, 0x16},
    {falling_drop_item, 18, 0x08},
    {falling_drop_item, 20, 0x67},
    {falling_drop_item, 21, 0x34},
    {falling_drop_item, 22, 0x09},
    {falling_drop_item, 24, 0xff},
    {falling_drop_item, 25, 0x2f},
    {falling_drop_item, 26, 0x05},
    {falling_drop_item, 32, 0xe2},
    {falling_drop_item, 33, 0x0b},
    {falling_drop_item, 16, 0x16},
    {falling_drop_item, 18, 0x08},
    {falling_drop_item, 20, 0x67},
    {falling_drop_item, 21, 0x34},
    {falling_drop_item, 22, 0x09},
    {falling_drop_item, 24, 0xff},
    {falling_drop_item, 25, 0x2f},
    {falling_drop_item, 26, 0x05},
    {falling_drop_item, 32, 0xe2},
    {falling_drop_item, 33, 0x0b},
    {falling_drop_item, 16, 0x16},
    {falling_drop_item, 18, 0x08},
    {falling_drop_item, 20, 0x67},
    {falling_drop_item, 21, 0x34},
    {falling_drop_item, 22, 0x09},
    {falling_drop_item, 24, 0xff},
    {falling_drop_item, 25, 0x2f},
    {falling_drop_item, 26, 0x05},
    {falling_drop_item, 32, 0xe2},
    {falling_drop_item, 33, 0x0b},
    {falling_drop_item, 16, 0x16},
    {falling_drop_item, 18, 0x08},
    {falling_drop_item, 20, 0xd2},
    {falling_drop_item, 21, 0x5c},
    {falling_drop_item, 22, 0x13},
    {falling_drop_item, 24, 0xff},
    {falling_drop_item, 25, 0x2f},
    {falling_drop_item, 26, 0x05},
    {falling_drop_item, 32, 0x4d},
    {falling_drop_item, 16, 0x16},
    {falling_drop_item, 18, 0x08},
    {falling_drop_item, 20, 0x40},
    {falling_drop_item, 21, 0x37},
    {falling_drop_item, 22, 0xfe},
    {falling_drop_item, 23, 0xff},
    {falling_drop_item, 24, 0xff},
    {falling_drop_item, 25, 0x2f},
    {falling_drop_item, 26, 0x05},
    {falling_drop_item, 32, 0xbb},
    {falling_drop_item, 16, 0x00},
    {falling_drop_item, 17, 0x01},
    {falling_drop_item, 18, 0x00},
    {falling_drop_item, 19, 0x80},
    {falling_drop_item, 23, 0x00},
    {falling_drop_item, 24, 0xdd},
    {falling_drop_item, 25, 0xae},
    {falling_drop_item, 26, 0xff},
    {falling_drop_item, 27, 0x7f},
    {falling_drop_item, 33, 0xf0},
    {falling_drop_item, 34, 0xff},
    {falling_drop_item, 35, 0x7f},
};
enum FallingDropCalled : uint8_t { falling_drop_calls_splash };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FallingDropCall {
    FallingDropCalled called{};
    uint8_t argument_count{};
    FallingDropRef arguments[4]{};
    FallingDropRef result{};
};
inline constexpr FallingDropCall falling_drop_calls[] = {
    {falling_drop_calls_splash, 4, {{falling_drop_pool, 0}, {-1, 1}, {falling_drop_item, 16}, {-1, 901}}, {-1, 0}},
    {falling_drop_calls_splash, 4, {{falling_drop_pool, 0}, {-1, 1}, {falling_drop_item, 16}, {-1, 901}}, {-1, 0}},
};
// End of reference cases szqjtjywzn.
// clang-format on

/// Records the projected point, frame lookup and scene draw in that order.
namespace view = oa::kingdoms::present::view;

struct ParticleDrawProbe {
    oa::formats::gaf::Sequence pictures[3]{};
    oa_ref32 references[3]{};
    uint32_t lookups{};
    uint32_t draws{};
    const oa::formats::gaf::Frame* frame{};
    uint32_t arguments[5]{};
};

const oa::formats::gaf::Sequence& resolve_picture(void* context, oa_ref32 sequence) {
    auto& probe = *static_cast<ParticleDrawProbe*>(context);
    OA_CHECK(probe.lookups == 0 && probe.draws == 0);
    ++probe.lookups;
    for (unsigned i = 0; i < 3; ++i)
        if (probe.references[i] == sequence)
            return probe.pictures[i];
    OA_CHECK(false);
    return probe.pictures[0];
}

void check_scene_frame(
    void* context,
    const oa::formats::gaf::Frame* frame,
    int32_t x,
    int32_t y,
    uint8_t blend,
    int32_t mode,
    uint32_t alpha
) {
    auto& probe = *static_cast<ParticleDrawProbe*>(context);
    OA_CHECK(probe.lookups == 1 && probe.draws == 0);
    ++probe.draws;
    probe.frame = frame;
    probe.arguments[0] = static_cast<uint32_t>(x);
    probe.arguments[1] = static_cast<uint32_t>(y);
    probe.arguments[2] = blend;
    probe.arguments[3] = static_cast<uint32_t>(mode);
    probe.arguments[4] = alpha;
}

template <class Case, class Call, class Called>
void check_particle_picture(
    KingdomsGame& game, const Case& c, const Call* calls, Called inside, Called draw
) {
    game.view_x = c.game_x;
    game.view_y = c.game_y;
    const oa::Rect32 clip{c.game_view[0], c.game_view[1], c.game_view[2], c.game_view[3]};
    ParticleDrawProbe probe{};
    probe.references[0] = static_cast<oa_ref32>(c.game_primary.buffer);
    probe.references[1] = static_cast<oa_ref32>(c.game_second.buffer);
    probe.references[2] = static_cast<oa_ref32>(c.game_third.buffer);
    probe.pictures[0].frames.resize(c.first_count);
    probe.pictures[1].frames.resize(c.other_count);
    probe.pictures[2].frames.resize(c.last_count);
    const uint32_t frames[][6] = {
        {c.first_frame0,
         c.first_frame1,
         c.first_frame2,
         c.first_frame3,
         c.first_frame4,
         c.first_frame5},
        {c.other_frame0,
         c.other_frame1,
         c.other_frame2,
         c.other_frame3,
         c.other_frame4,
         c.other_frame5},
        {c.last_frame0, c.last_frame1, c.last_frame2, c.last_frame3, c.last_frame4, c.last_frame5}
    };
    const view::SpriteHooks hooks{&probe, resolve_picture, check_scene_frame};
    const auto position = particle_point(c.item_position);
    if constexpr (requires { c.item_steam; }) {
        game.fx_bigsmoke = probe.references[0];
        game.fx_smoke = probe.references[1];
        game.fx_steam = probe.references[2];
        const fx::SmokePuff puff{c.item_kind, position, 0, 0, 0, c.item_frame, c.item_steam};
        fx::render_draw_smoke_sprite(game, clip, puff, hooks);
    } else {
        game.fx_flame = probe.references[0];
        game.fx_blue_fire = probe.references[1];
        game.fx_diesel_flame = probe.references[2];
        const fx::FlameParticle flame{position, {}, c.item_life, c.item_initial, c.item_kind};
        fx::render_draw_flame_sprite(game, clip, flame, hooks);
    }
    OA_CHECK(probe.draws == c.call_count - 1 && probe.lookups == probe.draws);
    const auto& check = calls[c.first_call];
    OA_CHECK(check.called == inside && check.argument_count == 3);
    OA_CHECK(check.arguments[0].buffer == c.match.buffer);
    view::ParticlePoint point{};
    point.position = position;
    const auto actual = view::render_point_batch_visible(game, clip, point);
    OA_CHECK(static_cast<int>(actual) == check.result.offset);
    OA_CHECK(static_cast<uint32_t>(point.screen.x) == check.arguments[1].offset);
    OA_CHECK(static_cast<uint32_t>(point.screen.y) == check.arguments[2].offset);
    if (c.call_count == 2) {
        const auto& picture = calls[c.first_call + 1];
        OA_CHECK(picture.called == draw && picture.argument_count == 6);
        const oa::formats::gaf::Frame* expected = nullptr;
        for (unsigned i = 0; i < 3; ++i)
            for (std::size_t j = 0; j < probe.pictures[i].frames.size(); ++j)
                if (frames[i][j] == picture.arguments[0].offset)
                    expected = &probe.pictures[i].frames[j];
        OA_CHECK(expected && probe.frame == expected);
        for (unsigned i = 0; i < 5; ++i)
            OA_CHECK(probe.arguments[i] == picture.arguments[i + 1].offset);
    }
}

void check_falling_drop(KingdomsGame& game, const FallingDropCase& c) {
    game.map_tiles_x = c.game_width;
    game.map_tiles_y = c.game_height;
    game.gravity = c.game_gravity;
    game.sea_level = c.game_sea;
    map::MapPlot plots[4]{};
    plots[0].height = c.plots_corner0;
    plots[1].height = c.plots_corner1;
    plots[2].height = c.plots_corner2;
    plots[3].height = c.plots_corner3;
    fx::ParticleNode<fx::SplashParticle> nodes[3]{};
    fx::ParticleStore<fx::SplashParticle> store{nodes};
    fx::ParticleChain list{};
    list.cap = 2;
    nodes[0].next = 1;
    nodes[0].previous = 1;
    fx::SprayParticle drop{
        0,
        0,
        0,
        c.item_sequence,
        {c.item_position[0], c.item_position[1], c.item_position[2]},
        {c.item_velocity[0], c.item_velocity[1], c.item_velocity[2]}
    };
    auto expected = drop;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto change = falling_drop_changes[c.first_change + i];
        OA_CHECK(change.buffer == falling_drop_item);
        reinterpret_cast<unsigned char*>(&expected)[change.offset] = change.value;
    }
    const auto actual = fx::render_step_falling_particle(game, plots, drop, list, store);
    OA_CHECK(static_cast<int>(actual) == c.result);
    OA_CHECK(std::memcmp(&drop, &expected, sizeof drop) == 0);
    OA_CHECK(list.count == c.call_count);
    if (c.call_count != 0) {
        const auto& call = falling_drop_calls[c.first_call];
        OA_CHECK(call.called == falling_drop_calls_splash && call.argument_count == 4);
        OA_CHECK(call.arguments[0].buffer == c.emitter.buffer);
        OA_CHECK(call.arguments[1].offset == list.count);
        OA_CHECK(call.arguments[2].buffer == c.particle.buffer);
        OA_CHECK(
            call.arguments[2].offset == static_cast<int64_t>(offsetof(fx::SprayParticle, position))
        );
        const auto index = nodes[0].next - 1;
        OA_CHECK(index > 0 && index < 3);
        if (index > 0 && index < 3) {
            const auto& splash = nodes[index].particle;
            OA_CHECK(splash.colour == call.arguments[3].offset);
            OA_CHECK(splash.position.x == expected.position.x);
            OA_CHECK(splash.position.y == expected.position.y);
            OA_CHECK(splash.position.z == expected.position.z);
        }
    }
}

void check_draw_and_fall() {
    auto game = std::make_unique<KingdomsGame>();
    for (const auto& c : flame_draw_cases)
        check_particle_picture(
            *game, c, flame_draw_calls, flame_draw_calls_inside, flame_draw_calls_draw
        );
    for (const auto& c : smoke_draw_cases)
        check_particle_picture(
            *game, c, smoke_draw_calls, smoke_draw_calls_inside, smoke_draw_calls_draw
        );
    for (const auto& c : falling_drop_cases)
        check_falling_drop(*game, c);
}

// Reference cases, generated: set wzrhmsnyvg, 5 cases. Do not edit by hand.
enum SpliceBuffer : int8_t { splice_emitter, splice_nodes, splice_origin, splice_speed };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpliceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SpliceCase {
    SpliceRef emitter_ref{};
    uint32_t request{};
    SpliceRef origin_ref{};
    SpliceRef speed_ref{};
    int32_t ticks{};
    uint32_t emitter_base{};
    uint32_t emitter_live{};
    uint32_t emitter_cap{};
    int32_t emitter_kind{};
    uint32_t nodes_links0[2]{};
    uint32_t nodes_links1[2]{};
    uint32_t nodes_links2[2]{};
    uint32_t nodes_links3[2]{};
    int32_t origin_point[3]{};
    int32_t speed_point[3]{};
    SpliceRef free_head{};
    /// Index into splice_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SpliceCase splice_cases[] = {
    {{splice_emitter, 0},
     2u,
     {splice_origin, 0},
     {splice_speed, 0},
     51,
     939528448u,
     0u,
     3u,
     0,
     {939528448u, 939528448u},
     {939528536u, 0u},
     {939528580u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     {-123457, 2147483647, (-2147483647 - 1)},
     {splice_nodes, 44},
     0,
     49},
    {{splice_emitter, 0},
     4u,
     {splice_origin, 0},
     {splice_speed, 0},
     51,
     939528448u,
     1u,
     3u,
     1,
     {939528492u, 939528492u},
     {939528448u, 939528448u},
     {939528580u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     {-123457, 2147483647, (-2147483647 - 1)},
     {splice_nodes, 88},
     49,
     53},
    {{splice_emitter, 0},
     1u,
     {splice_origin, 0},
     {splice_speed, 0},
     51,
     939528448u,
     2u,
     2u,
     2,
     {939528492u, 939528536u},
     {939528536u, 939528448u},
     {939528448u, 939528492u},
     {0u, 0u},
     {305419896, -65793, 77},
     {-123457, 2147483647, (-2147483647 - 1)},
     {splice_nodes, 132},
     102,
     0},
    {{splice_emitter, 0},
     0u,
     {splice_origin, 0},
     {splice_speed, 0},
     51,
     939528448u,
     0u,
     3u,
     3,
     {939528448u, 939528448u},
     {939528536u, 0u},
     {939528580u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     {-123457, 2147483647, (-2147483647 - 1)},
     {splice_nodes, 44},
     102,
     0},
    {{splice_emitter, 0},
     1u,
     {splice_origin, 0},
     {splice_speed, 0},
     51,
     939528448u,
     0u,
     1u,
     4,
     {939528448u, 939528448u},
     {939528536u, 0u},
     {939528580u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     {-123457, 2147483647, (-2147483647 - 1)},
     {splice_nodes, 44},
     102,
     27},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SpliceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SpliceChange splice_changes[] = {
    {splice_emitter, 12, 0x02}, {splice_nodes, 0, 0x2c},    {splice_nodes, 4, 0x58},
    {splice_nodes, 49, 0x11},   {splice_nodes, 51, 0x38},   {splice_nodes, 52, 0x78},
    {splice_nodes, 53, 0x56},   {splice_nodes, 54, 0x34},   {splice_nodes, 55, 0x12},
    {splice_nodes, 56, 0xff},   {splice_nodes, 57, 0xfe},   {splice_nodes, 58, 0xfe},
    {splice_nodes, 59, 0xff},   {splice_nodes, 60, 0x4d},   {splice_nodes, 64, 0xbf},
    {splice_nodes, 65, 0x1d},   {splice_nodes, 66, 0xfe},   {splice_nodes, 67, 0xff},
    {splice_nodes, 68, 0xff},   {splice_nodes, 69, 0xff},   {splice_nodes, 70, 0xff},
    {splice_nodes, 71, 0x7f},   {splice_nodes, 75, 0x80},   {splice_nodes, 76, 0x33},
    {splice_nodes, 80, 0x33},   {splice_nodes, 88, 0x00},   {splice_nodes, 92, 0x2c},
    {splice_nodes, 93, 0x11},   {splice_nodes, 95, 0x38},   {splice_nodes, 96, 0x78},
    {splice_nodes, 97, 0x56},   {splice_nodes, 98, 0x34},   {splice_nodes, 99, 0x12},
    {splice_nodes, 100, 0xff},  {splice_nodes, 101, 0xfe},  {splice_nodes, 102, 0xfe},
    {splice_nodes, 103, 0xff},  {splice_nodes, 104, 0x4d},  {splice_nodes, 108, 0xbf},
    {splice_nodes, 109, 0x1d},  {splice_nodes, 110, 0xfe},  {splice_nodes, 111, 0xff},
    {splice_nodes, 112, 0xff},  {splice_nodes, 113, 0xff},  {splice_nodes, 114, 0xff},
    {splice_nodes, 115, 0x7f},  {splice_nodes, 119, 0x80},  {splice_nodes, 120, 0x33},
    {splice_nodes, 124, 0x33},  {splice_emitter, 12, 0x03}, {splice_nodes, 4, 0x84},
    {splice_nodes, 44, 0x58},   {splice_nodes, 92, 0x2c},   {splice_nodes, 93, 0x11},
    {splice_nodes, 95, 0x38},   {splice_nodes, 96, 0x78},   {splice_nodes, 97, 0x56},
    {splice_nodes, 98, 0x34},   {splice_nodes, 99, 0x12},   {splice_nodes, 100, 0xff},
    {splice_nodes, 101, 0xfe},  {splice_nodes, 102, 0xfe},  {splice_nodes, 103, 0xff},
    {splice_nodes, 104, 0x4d},  {splice_nodes, 108, 0xbf},  {splice_nodes, 109, 0x1d},
    {splice_nodes, 110, 0xfe},  {splice_nodes, 111, 0xff},  {splice_nodes, 112, 0xff},
    {splice_nodes, 113, 0xff},  {splice_nodes, 114, 0xff},  {splice_nodes, 115, 0x7f},
    {splice_nodes, 119, 0x80},  {splice_nodes, 120, 0x33},  {splice_nodes, 124, 0x33},
    {splice_nodes, 128, 0x01},  {splice_nodes, 133, 0x11},  {splice_nodes, 135, 0x38},
    {splice_nodes, 136, 0x58},  {splice_nodes, 137, 0x11},  {splice_nodes, 139, 0x38},
    {splice_nodes, 140, 0x78},  {splice_nodes, 141, 0x56},  {splice_nodes, 142, 0x34},
    {splice_nodes, 143, 0x12},  {splice_nodes, 144, 0xff},  {splice_nodes, 145, 0xfe},
    {splice_nodes, 146, 0xfe},  {splice_nodes, 147, 0xff},  {splice_nodes, 148, 0x4d},
    {splice_nodes, 152, 0xbf},  {splice_nodes, 153, 0x1d},  {splice_nodes, 154, 0xfe},
    {splice_nodes, 155, 0xff},  {splice_nodes, 156, 0xff},  {splice_nodes, 157, 0xff},
    {splice_nodes, 158, 0xff},  {splice_nodes, 159, 0x7f},  {splice_nodes, 163, 0x80},
    {splice_nodes, 164, 0x33},  {splice_nodes, 168, 0x33},  {splice_nodes, 172, 0x01},
    {splice_emitter, 12, 0x01}, {splice_nodes, 0, 0x2c},    {splice_nodes, 4, 0x2c},
    {splice_nodes, 44, 0x00},   {splice_nodes, 49, 0x11},   {splice_nodes, 51, 0x38},
    {splice_nodes, 52, 0x78},   {splice_nodes, 53, 0x56},   {splice_nodes, 54, 0x34},
    {splice_nodes, 55, 0x12},   {splice_nodes, 56, 0xff},   {splice_nodes, 57, 0xfe},
    {splice_nodes, 58, 0xfe},   {splice_nodes, 59, 0xff},   {splice_nodes, 60, 0x4d},
    {splice_nodes, 64, 0xbf},   {splice_nodes, 65, 0x1d},   {splice_nodes, 66, 0xfe},
    {splice_nodes, 67, 0xff},   {splice_nodes, 68, 0xff},   {splice_nodes, 69, 0xff},
    {splice_nodes, 70, 0xff},   {splice_nodes, 71, 0x7f},   {splice_nodes, 75, 0x80},
    {splice_nodes, 76, 0x33},   {splice_nodes, 80, 0x33},   {splice_nodes, 84, 0x04},
};

// End of reference cases wzrhmsnyvg.
// Reference cases, generated: set kxhkkryxrj, 6 cases. Do not edit by hand.
enum HeadingBuffer : int8_t {
    heading_emitter,
    heading_nodes,
    heading_origin,
    heading_stream,
    heading_colours
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HeadingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HeadingCase {
    HeadingRef emitter_ref{};
    uint32_t request{};
    HeadingRef origin_ref{};
    uint32_t emitter_base{};
    uint32_t emitter_live{};
    uint32_t emitter_cap{};
    uint32_t emitter_size{};
    uint32_t nodes_links0[2]{};
    uint32_t nodes_links1[2]{};
    uint32_t nodes_links2[2]{};
    uint32_t nodes_links3[2]{};
    int32_t origin_point[3]{};
    uint32_t stream_seed{};
    uint32_t colours_values[3]{};
    HeadingRef free_head{};
    /// Index into heading_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into heading_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HeadingCase heading_cases[] = {
    {{heading_emitter, 0},
     2u,
     {heading_origin, 0},
     939528448u,
     0u,
     3u,
     3u,
     {939528448u, 939528448u},
     {939528544u, 0u},
     {939528592u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     123456u,
     {4279317401u, 4289607015u, 4293844428u},
     {heading_nodes, 48},
     0,
     55,
     0,
     8},
    {{heading_emitter, 0},
     4u,
     {heading_origin, 0},
     939528448u,
     1u,
     3u,
     3u,
     {939528496u, 939528496u},
     {939528448u, 939528448u},
     {939528592u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     4294945741u,
     {4279317401u, 4289607015u, 4293844428u},
     {heading_nodes, 96},
     55,
     57,
     8,
     8},
    {{heading_emitter, 0},
     1u,
     {heading_origin, 0},
     939528448u,
     2u,
     2u,
     3u,
     {939528496u, 939528544u},
     {939528544u, 939528448u},
     {939528448u, 939528496u},
     {0u, 0u},
     {305419896, -65793, 77},
     10u,
     {4279317401u, 4289607015u, 4293844428u},
     {heading_nodes, 144},
     112,
     0,
     16,
     0},
    {{heading_emitter, 0},
     0u,
     {heading_origin, 0},
     939528448u,
     0u,
     3u,
     3u,
     {939528448u, 939528448u},
     {939528544u, 0u},
     {939528592u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     1u,
     {4279317401u, 4289607015u, 4293844428u},
     {heading_nodes, 48},
     112,
     0,
     16,
     0},
    {{heading_emitter, 0},
     1u,
     {heading_origin, 0},
     939528448u,
     0u,
     1u,
     3u,
     {939528448u, 939528448u},
     {939528544u, 0u},
     {939528592u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     27u,
     {4279317401u, 4289607015u, 4293844428u},
     {heading_nodes, 48},
     112,
     34,
     16,
     4},
    {{heading_emitter, 0},
     3u,
     {heading_origin, 0},
     939528448u,
     0u,
     3u,
     3u,
     {939528448u, 939528448u},
     {939528544u, 0u},
     {939528592u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     42u,
     {4279317401u, 4289607015u, 4293844428u},
     {heading_nodes, 48},
     146,
     79,
     20,
     12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HeadingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr HeadingChange heading_changes[] = {
    {heading_emitter, 12, 0x02}, {heading_nodes, 0, 0x30},    {heading_nodes, 4, 0x60},
    {heading_nodes, 53, 0x11},   {heading_nodes, 55, 0x38},   {heading_nodes, 68, 0x99},
    {heading_nodes, 69, 0x33},   {heading_nodes, 70, 0x11},   {heading_nodes, 71, 0xff},
    {heading_nodes, 72, 0x78},   {heading_nodes, 73, 0x56},   {heading_nodes, 74, 0x34},
    {heading_nodes, 75, 0x12},   {heading_nodes, 76, 0xff},   {heading_nodes, 77, 0xfe},
    {heading_nodes, 78, 0xfe},   {heading_nodes, 79, 0xff},   {heading_nodes, 80, 0x4d},
    {heading_nodes, 84, 0x3e},   {heading_nodes, 85, 0x1e},   {heading_nodes, 88, 0x68},
    {heading_nodes, 89, 0xbc},   {heading_nodes, 92, 0x82},   {heading_nodes, 93, 0x54},
    {heading_nodes, 96, 0x00},   {heading_nodes, 100, 0x30},  {heading_nodes, 101, 0x11},
    {heading_nodes, 103, 0x38},  {heading_nodes, 116, 0x99},  {heading_nodes, 117, 0x33},
    {heading_nodes, 118, 0x11},  {heading_nodes, 119, 0xff},  {heading_nodes, 120, 0x78},
    {heading_nodes, 121, 0x56},  {heading_nodes, 122, 0x34},  {heading_nodes, 123, 0x12},
    {heading_nodes, 124, 0xff},  {heading_nodes, 125, 0xfe},  {heading_nodes, 126, 0xfe},
    {heading_nodes, 127, 0xff},  {heading_nodes, 128, 0x4d},  {heading_nodes, 132, 0xc7},
    {heading_nodes, 133, 0x9f},  {heading_nodes, 134, 0xff},  {heading_nodes, 135, 0xff},
    {heading_nodes, 136, 0x7e},  {heading_nodes, 137, 0x6f},  {heading_nodes, 140, 0x62},
    {heading_nodes, 141, 0xa4},  {heading_nodes, 142, 0xff},  {heading_nodes, 143, 0xff},
    {heading_stream, 20, 0x08},  {heading_stream, 21, 0x49},  {heading_stream, 22, 0xcd},
    {heading_stream, 23, 0x1f},  {heading_emitter, 12, 0x03}, {heading_nodes, 4, 0x90},
    {heading_nodes, 48, 0x60},   {heading_nodes, 100, 0x30},  {heading_nodes, 101, 0x11},
    {heading_nodes, 103, 0x38},  {heading_nodes, 116, 0xcc},  {heading_nodes, 117, 0xdd},
    {heading_nodes, 118, 0xee},  {heading_nodes, 119, 0xff},  {heading_nodes, 120, 0x78},
    {heading_nodes, 121, 0x56},  {heading_nodes, 122, 0x34},  {heading_nodes, 123, 0x12},
    {heading_nodes, 124, 0xff},  {heading_nodes, 125, 0xfe},  {heading_nodes, 126, 0xfe},
    {heading_nodes, 127, 0xff},  {heading_nodes, 128, 0x4d},  {heading_nodes, 132, 0x83},
    {heading_nodes, 133, 0x0d},  {heading_nodes, 136, 0x3e},  {heading_nodes, 137, 0x37},
    {heading_nodes, 140, 0xb8},  {heading_nodes, 141, 0xf0},  {heading_nodes, 142, 0xff},
    {heading_nodes, 143, 0xff},  {heading_nodes, 145, 0x11},  {heading_nodes, 147, 0x38},
    {heading_nodes, 148, 0x60},  {heading_nodes, 149, 0x11},  {heading_nodes, 151, 0x38},
    {heading_nodes, 164, 0x99},  {heading_nodes, 165, 0x33},  {heading_nodes, 166, 0x11},
    {heading_nodes, 167, 0xff},  {heading_nodes, 168, 0x78},  {heading_nodes, 169, 0x56},
    {heading_nodes, 170, 0x34},  {heading_nodes, 171, 0x12},  {heading_nodes, 172, 0xff},
    {heading_nodes, 173, 0xfe},  {heading_nodes, 174, 0xfe},  {heading_nodes, 175, 0xff},
    {heading_nodes, 176, 0x4d},  {heading_nodes, 180, 0x0c},  {heading_nodes, 181, 0x7d},
    {heading_nodes, 182, 0xff},  {heading_nodes, 183, 0xff},  {heading_nodes, 184, 0xeb},
    {heading_nodes, 185, 0xd4},  {heading_nodes, 188, 0x2a},  {heading_nodes, 189, 0xe7},
    {heading_stream, 20, 0xb5},  {heading_stream, 21, 0xef},  {heading_stream, 22, 0x5f},
    {heading_stream, 23, 0x48},  {heading_emitter, 12, 0x01}, {heading_nodes, 0, 0x30},
    {heading_nodes, 4, 0x30},    {heading_nodes, 48, 0x00},   {heading_nodes, 53, 0x11},
    {heading_nodes, 55, 0x38},   {heading_nodes, 68, 0x99},   {heading_nodes, 69, 0x33},
    {heading_nodes, 70, 0x11},   {heading_nodes, 71, 0xff},   {heading_nodes, 72, 0x78},
    {heading_nodes, 73, 0x56},   {heading_nodes, 74, 0x34},   {heading_nodes, 75, 0x12},
    {heading_nodes, 76, 0xff},   {heading_nodes, 77, 0xfe},   {heading_nodes, 78, 0xfe},
    {heading_nodes, 79, 0xff},   {heading_nodes, 80, 0x4d},   {heading_nodes, 84, 0xde},
    {heading_nodes, 85, 0xd3},   {heading_nodes, 86, 0xff},   {heading_nodes, 87, 0xff},
    {heading_nodes, 88, 0x9d},   {heading_nodes, 89, 0x40},   {heading_nodes, 90, 0x01},
    {heading_nodes, 92, 0x4b},   {heading_nodes, 93, 0xe3},   {heading_nodes, 94, 0xff},
    {heading_nodes, 95, 0xff},   {heading_stream, 20, 0x4f},  {heading_stream, 21, 0x99},
    {heading_stream, 22, 0x72},  {heading_stream, 23, 0x73},  {heading_emitter, 12, 0x03},
    {heading_nodes, 0, 0x30},    {heading_nodes, 4, 0x90},    {heading_nodes, 53, 0x11},
    {heading_nodes, 55, 0x38},   {heading_nodes, 68, 0x99},   {heading_nodes, 69, 0x33},
    {heading_nodes, 70, 0x11},   {heading_nodes, 71, 0xff},   {heading_nodes, 72, 0x78},
    {heading_nodes, 73, 0x56},   {heading_nodes, 74, 0x34},   {heading_nodes, 75, 0x12},
    {heading_nodes, 76, 0xff},   {heading_nodes, 77, 0xfe},   {heading_nodes, 78, 0xfe},
    {heading_nodes, 79, 0xff},   {heading_nodes, 80, 0x4d},   {heading_nodes, 84, 0xd7},
    {heading_nodes, 85, 0x3c},   {heading_nodes, 88, 0x84},   {heading_nodes, 89, 0x45},
    {heading_nodes, 90, 0x01},   {heading_nodes, 92, 0x7e},   {heading_nodes, 93, 0x04},
    {heading_nodes, 100, 0x30},  {heading_nodes, 101, 0x11},  {heading_nodes, 103, 0x38},
    {heading_nodes, 116, 0x67},  {heading_nodes, 117, 0x35},  {heading_nodes, 118, 0xae},
    {heading_nodes, 119, 0xff},  {heading_nodes, 120, 0x78},  {heading_nodes, 121, 0x56},
    {heading_nodes, 122, 0x34},  {heading_nodes, 123, 0x12},  {heading_nodes, 124, 0xff},
    {heading_nodes, 125, 0xfe},  {heading_nodes, 126, 0xfe},  {heading_nodes, 127, 0xff},
    {heading_nodes, 128, 0x4d},  {heading_nodes, 132, 0x9f},  {heading_nodes, 133, 0x66},
    {heading_nodes, 136, 0xa6},  {heading_nodes, 137, 0x6a},  {heading_nodes, 140, 0xde},
    {heading_nodes, 141, 0xad},  {heading_nodes, 142, 0xff},  {heading_nodes, 143, 0xff},
    {heading_nodes, 145, 0x11},  {heading_nodes, 147, 0x38},  {heading_nodes, 148, 0x60},
    {heading_nodes, 149, 0x11},  {heading_nodes, 151, 0x38},  {heading_nodes, 164, 0x67},
    {heading_nodes, 165, 0x35},  {heading_nodes, 166, 0xae},  {heading_nodes, 167, 0xff},
    {heading_nodes, 168, 0x78},  {heading_nodes, 169, 0x56},  {heading_nodes, 170, 0x34},
    {heading_nodes, 171, 0x12},  {heading_nodes, 172, 0xff},  {heading_nodes, 173, 0xfe},
    {heading_nodes, 174, 0xfe},  {heading_nodes, 175, 0xff},  {heading_nodes, 176, 0x4d},
    {heading_nodes, 180, 0x35},  {heading_nodes, 181, 0x46},  {heading_nodes, 182, 0x01},
    {heading_nodes, 184, 0x7b},  {heading_nodes, 185, 0x44},  {heading_nodes, 186, 0x01},
    {heading_nodes, 188, 0x3b},  {heading_nodes, 189, 0x70},  {heading_stream, 20, 0x96},
    {heading_stream, 21, 0xf3},  {heading_stream, 22, 0xfe},  {heading_stream, 23, 0xf4},
};

enum HeadingCalled : uint8_t { heading_calls_stream };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HeadingCall {
    HeadingCalled called{};
    uint8_t argument_count{};
    HeadingRef arguments[1]{};
    HeadingRef result{};
};

inline constexpr HeadingCall heading_calls[] = {
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
    {heading_calls_stream, 0, {}, {heading_stream, 0}},
};

// End of reference cases kxhkkryxrj.
// Reference cases, generated: set ksxzrhmzzj, 6 cases. Do not edit by hand.
enum ScaledBuffer : int8_t {
    scaled_emitter,
    scaled_nodes,
    scaled_origin,
    scaled_stream,
    scaled_colours,
    scaled_speed
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScaledRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScaledCase {
    ScaledRef emitter_ref{};
    uint32_t request{};
    ScaledRef origin_ref{};
    ScaledRef speed_ref{};
    uint32_t emitter_base{};
    uint32_t emitter_live{};
    uint32_t emitter_cap{};
    uint32_t emitter_size{};
    uint32_t nodes_links0[2]{};
    uint32_t nodes_links1[2]{};
    uint32_t nodes_links2[2]{};
    uint32_t nodes_links3[2]{};
    int32_t origin_point[3]{};
    uint32_t stream_seed{};
    uint32_t colours_values[3]{};
    int32_t speed_point[3]{};
    ScaledRef free_head{};
    /// Index into scaled_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into scaled_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ScaledCase scaled_cases[] = {
    {{scaled_emitter, 0},
     2u,
     {scaled_origin, 0},
     {scaled_speed, 0},
     939528448u,
     0u,
     3u,
     3u,
     {939528448u, 939528448u},
     {939528544u, 0u},
     {939528592u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     123456u,
     {4279317401u, 4289607015u, 4293844428u},
     {-123457, 2147483647, (-2147483647 - 1)},
     {scaled_nodes, 48},
     0,
     63,
     0,
     10},
    {{scaled_emitter, 0},
     4u,
     {scaled_origin, 0},
     {scaled_speed, 0},
     939528448u,
     1u,
     3u,
     3u,
     {939528496u, 939528496u},
     {939528448u, 939528448u},
     {939528592u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     4294945741u,
     {4279317401u, 4289607015u, 4293844428u},
     {-123457, 2147483647, (-2147483647 - 1)},
     {scaled_nodes, 96},
     63,
     65,
     10,
     10},
    {{scaled_emitter, 0},
     1u,
     {scaled_origin, 0},
     {scaled_speed, 0},
     939528448u,
     2u,
     2u,
     3u,
     {939528496u, 939528544u},
     {939528544u, 939528448u},
     {939528448u, 939528496u},
     {0u, 0u},
     {305419896, -65793, 77},
     10u,
     {4279317401u, 4289607015u, 4293844428u},
     {-123457, 2147483647, (-2147483647 - 1)},
     {scaled_nodes, 144},
     128,
     0,
     20,
     0},
    {{scaled_emitter, 0},
     0u,
     {scaled_origin, 0},
     {scaled_speed, 0},
     939528448u,
     0u,
     3u,
     3u,
     {939528448u, 939528448u},
     {939528544u, 0u},
     {939528592u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     1u,
     {4279317401u, 4289607015u, 4293844428u},
     {-123457, 2147483647, (-2147483647 - 1)},
     {scaled_nodes, 48},
     128,
     0,
     20,
     0},
    {{scaled_emitter, 0},
     1u,
     {scaled_origin, 0},
     {scaled_speed, 0},
     939528448u,
     0u,
     1u,
     3u,
     {939528448u, 939528448u},
     {939528544u, 0u},
     {939528592u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     27u,
     {4279317401u, 4289607015u, 4293844428u},
     {-123457, 2147483647, (-2147483647 - 1)},
     {scaled_nodes, 48},
     128,
     35,
     20,
     5},
    {{scaled_emitter, 0},
     3u,
     {scaled_origin, 0},
     {scaled_speed, 0},
     939528448u,
     0u,
     3u,
     3u,
     {939528448u, 939528448u},
     {939528544u, 0u},
     {939528592u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     42u,
     {4279317401u, 4289607015u, 4293844428u},
     {-123457, 2147483647, (-2147483647 - 1)},
     {scaled_nodes, 48},
     163,
     89,
     25,
     15},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScaledChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ScaledChange scaled_changes[] = {
    {scaled_emitter, 12, 0x02}, {scaled_nodes, 0, 0x30},    {scaled_nodes, 4, 0x60},
    {scaled_nodes, 53, 0x11},   {scaled_nodes, 55, 0x38},   {scaled_nodes, 68, 0x99},
    {scaled_nodes, 69, 0x33},   {scaled_nodes, 70, 0x11},   {scaled_nodes, 71, 0xff},
    {scaled_nodes, 72, 0x78},   {scaled_nodes, 73, 0x56},   {scaled_nodes, 74, 0x34},
    {scaled_nodes, 75, 0x12},   {scaled_nodes, 76, 0xff},   {scaled_nodes, 77, 0xfe},
    {scaled_nodes, 78, 0xfe},   {scaled_nodes, 79, 0xff},   {scaled_nodes, 80, 0x4d},
    {scaled_nodes, 84, 0xb2},   {scaled_nodes, 85, 0x93},   {scaled_nodes, 86, 0xff},
    {scaled_nodes, 87, 0xff},   {scaled_nodes, 88, 0x90},   {scaled_nodes, 89, 0x7e},
    {scaled_nodes, 90, 0x48},   {scaled_nodes, 91, 0x16},   {scaled_nodes, 92, 0x1a},
    {scaled_nodes, 93, 0x5e},   {scaled_nodes, 94, 0xb7},   {scaled_nodes, 95, 0xe9},
    {scaled_nodes, 96, 0x00},   {scaled_nodes, 100, 0x30},  {scaled_nodes, 101, 0x11},
    {scaled_nodes, 103, 0x38},  {scaled_nodes, 116, 0x67},  {scaled_nodes, 117, 0x35},
    {scaled_nodes, 118, 0xae},  {scaled_nodes, 119, 0xff},  {scaled_nodes, 120, 0x78},
    {scaled_nodes, 121, 0x56},  {scaled_nodes, 122, 0x34},  {scaled_nodes, 123, 0x12},
    {scaled_nodes, 124, 0xff},  {scaled_nodes, 125, 0xfe},  {scaled_nodes, 126, 0xfe},
    {scaled_nodes, 127, 0xff},  {scaled_nodes, 128, 0x4d},  {scaled_nodes, 132, 0x85},
    {scaled_nodes, 133, 0x90},  {scaled_nodes, 134, 0xff},  {scaled_nodes, 135, 0xff},
    {scaled_nodes, 136, 0x3b},  {scaled_nodes, 137, 0xc3},  {scaled_nodes, 138, 0x0a},
    {scaled_nodes, 139, 0x15},  {scaled_nodes, 140, 0xea},  {scaled_nodes, 141, 0x0d},
    {scaled_nodes, 142, 0xf5},  {scaled_nodes, 143, 0xea},  {scaled_stream, 20, 0xc2},
    {scaled_stream, 21, 0x5f},  {scaled_stream, 22, 0xea},  {scaled_stream, 23, 0xcd},
    {scaled_emitter, 12, 0x03}, {scaled_nodes, 4, 0x90},    {scaled_nodes, 48, 0x60},
    {scaled_nodes, 100, 0x30},  {scaled_nodes, 101, 0x11},  {scaled_nodes, 103, 0x38},
    {scaled_nodes, 116, 0xcc},  {scaled_nodes, 117, 0xdd},  {scaled_nodes, 118, 0xee},
    {scaled_nodes, 119, 0xff},  {scaled_nodes, 120, 0x78},  {scaled_nodes, 121, 0x56},
    {scaled_nodes, 122, 0x34},  {scaled_nodes, 123, 0x12},  {scaled_nodes, 124, 0xff},
    {scaled_nodes, 125, 0xfe},  {scaled_nodes, 126, 0xfe},  {scaled_nodes, 127, 0xff},
    {scaled_nodes, 128, 0x4d},  {scaled_nodes, 132, 0x62},  {scaled_nodes, 133, 0x95},
    {scaled_nodes, 134, 0xff},  {scaled_nodes, 135, 0xff},  {scaled_nodes, 136, 0x4c},
    {scaled_nodes, 137, 0x89},  {scaled_nodes, 138, 0xae},  {scaled_nodes, 139, 0x1b},
    {scaled_nodes, 140, 0x7b},  {scaled_nodes, 141, 0x23},  {scaled_nodes, 142, 0x51},
    {scaled_nodes, 143, 0xe4},  {scaled_nodes, 145, 0x11},  {scaled_nodes, 147, 0x38},
    {scaled_nodes, 148, 0x60},  {scaled_nodes, 149, 0x11},  {scaled_nodes, 151, 0x38},
    {scaled_nodes, 164, 0x99},  {scaled_nodes, 165, 0x33},  {scaled_nodes, 166, 0x11},
    {scaled_nodes, 167, 0xff},  {scaled_nodes, 168, 0x78},  {scaled_nodes, 169, 0x56},
    {scaled_nodes, 170, 0x34},  {scaled_nodes, 171, 0x12},  {scaled_nodes, 172, 0xff},
    {scaled_nodes, 173, 0xfe},  {scaled_nodes, 174, 0xfe},  {scaled_nodes, 175, 0xff},
    {scaled_nodes, 176, 0x4d},  {scaled_nodes, 180, 0x12},  {scaled_nodes, 181, 0xa0},
    {scaled_nodes, 182, 0xff},  {scaled_nodes, 183, 0xff},  {scaled_nodes, 184, 0xd0},
    {scaled_nodes, 185, 0x31},  {scaled_nodes, 186, 0xaf},  {scaled_nodes, 187, 0x1b},
    {scaled_nodes, 188, 0x14},  {scaled_nodes, 189, 0xd6},  {scaled_nodes, 190, 0x50},
    {scaled_nodes, 191, 0xe4},  {scaled_stream, 20, 0xd7},  {scaled_stream, 21, 0x83},
    {scaled_stream, 22, 0x14},  {scaled_stream, 23, 0x16},  {scaled_emitter, 12, 0x01},
    {scaled_nodes, 0, 0x30},    {scaled_nodes, 4, 0x30},    {scaled_nodes, 48, 0x00},
    {scaled_nodes, 53, 0x11},   {scaled_nodes, 55, 0x38},   {scaled_nodes, 68, 0x99},
    {scaled_nodes, 69, 0x33},   {scaled_nodes, 70, 0x11},   {scaled_nodes, 71, 0xff},
    {scaled_nodes, 72, 0x78},   {scaled_nodes, 73, 0x56},   {scaled_nodes, 74, 0x34},
    {scaled_nodes, 75, 0x12},   {scaled_nodes, 76, 0xff},   {scaled_nodes, 77, 0xfe},
    {scaled_nodes, 78, 0xfe},   {scaled_nodes, 79, 0xff},   {scaled_nodes, 80, 0x4d},
    {scaled_nodes, 84, 0xfb},   {scaled_nodes, 85, 0xe3},   {scaled_nodes, 86, 0xff},
    {scaled_nodes, 87, 0xff},   {scaled_nodes, 88, 0x71},   {scaled_nodes, 89, 0xb3},
    {scaled_nodes, 90, 0xf1},   {scaled_nodes, 91, 0x02},   {scaled_nodes, 92, 0x74},
    {scaled_nodes, 93, 0xa2},   {scaled_nodes, 94, 0x0e},   {scaled_nodes, 95, 0xfd},
    {scaled_stream, 20, 0xd6},  {scaled_stream, 21, 0xce},  {scaled_stream, 22, 0x74},
    {scaled_stream, 23, 0xe2},  {scaled_emitter, 12, 0x03}, {scaled_nodes, 0, 0x30},
    {scaled_nodes, 4, 0x90},    {scaled_nodes, 53, 0x11},   {scaled_nodes, 55, 0x38},
    {scaled_nodes, 68, 0x99},   {scaled_nodes, 69, 0x33},   {scaled_nodes, 70, 0x11},
    {scaled_nodes, 71, 0xff},   {scaled_nodes, 72, 0x78},   {scaled_nodes, 73, 0x56},
    {scaled_nodes, 74, 0x34},   {scaled_nodes, 75, 0x12},   {scaled_nodes, 76, 0xff},
    {scaled_nodes, 77, 0xfe},   {scaled_nodes, 78, 0xfe},   {scaled_nodes, 79, 0xff},
    {scaled_nodes, 80, 0x4d},   {scaled_nodes, 84, 0x54},   {scaled_nodes, 85, 0x04},
    {scaled_nodes, 88, 0x67},   {scaled_nodes, 89, 0x35},   {scaled_nodes, 90, 0x64},
    {scaled_nodes, 92, 0xd3},   {scaled_nodes, 93, 0xfe},   {scaled_nodes, 94, 0x9b},
    {scaled_nodes, 95, 0xff},   {scaled_nodes, 100, 0x30},  {scaled_nodes, 101, 0x11},
    {scaled_nodes, 103, 0x38},  {scaled_nodes, 116, 0x67},  {scaled_nodes, 117, 0x35},
    {scaled_nodes, 118, 0xae},  {scaled_nodes, 119, 0xff},  {scaled_nodes, 120, 0x78},
    {scaled_nodes, 121, 0x56},  {scaled_nodes, 122, 0x34},  {scaled_nodes, 123, 0x12},
    {scaled_nodes, 124, 0xff},  {scaled_nodes, 125, 0xfe},  {scaled_nodes, 126, 0xfe},
    {scaled_nodes, 127, 0xff},  {scaled_nodes, 128, 0x4d},  {scaled_nodes, 132, 0x5e},
    {scaled_nodes, 133, 0xc0},  {scaled_nodes, 134, 0xff},  {scaled_nodes, 135, 0xff},
    {scaled_nodes, 136, 0xc0},  {scaled_nodes, 137, 0xfd},  {scaled_nodes, 138, 0xd3},
    {scaled_nodes, 139, 0x07},  {scaled_nodes, 140, 0xe9},  {scaled_nodes, 141, 0xc6},
    {scaled_nodes, 142, 0x2b},  {scaled_nodes, 143, 0xf8},  {scaled_nodes, 145, 0x11},
    {scaled_nodes, 147, 0x38},  {scaled_nodes, 148, 0x60},  {scaled_nodes, 149, 0x11},
    {scaled_nodes, 151, 0x38},  {scaled_nodes, 164, 0xcc},  {scaled_nodes, 165, 0xdd},
    {scaled_nodes, 166, 0xee},  {scaled_nodes, 167, 0xff},  {scaled_nodes, 168, 0x78},
    {scaled_nodes, 169, 0x56},  {scaled_nodes, 170, 0x34},  {scaled_nodes, 171, 0x12},
    {scaled_nodes, 172, 0xff},  {scaled_nodes, 173, 0xfe},  {scaled_nodes, 174, 0xfe},
    {scaled_nodes, 175, 0xff},  {scaled_nodes, 176, 0x4d},  {scaled_nodes, 180, 0x6d},
    {scaled_nodes, 181, 0x86},  {scaled_nodes, 182, 0xff},  {scaled_nodes, 183, 0xff},
    {scaled_nodes, 184, 0xba},  {scaled_nodes, 185, 0x5b},  {scaled_nodes, 186, 0x3f},
    {scaled_nodes, 187, 0x1d},  {scaled_nodes, 188, 0x20},  {scaled_nodes, 189, 0x49},
    {scaled_nodes, 190, 0xc0},  {scaled_nodes, 191, 0xe2},  {scaled_stream, 20, 0x83},
    {scaled_stream, 21, 0x72},  {scaled_stream, 22, 0x20},  {scaled_stream, 23, 0x89},
};

enum ScaledCalled : uint8_t { scaled_calls_stream };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScaledCall {
    ScaledCalled called{};
    uint8_t argument_count{};
    ScaledRef arguments[1]{};
    ScaledRef result{};
};

inline constexpr ScaledCall scaled_calls[] = {
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
    {scaled_calls_stream, 0, {}, {scaled_stream, 0}},
};

// End of reference cases ksxzrhmzzj.
// Reference cases, generated: set svrkyrvgss, 6 cases. Do not edit by hand.
enum SplashBuffer : int8_t { splash_emitter, splash_nodes, splash_origin };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SplashRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SplashCase {
    SplashRef emitter_ref{};
    uint32_t request{};
    SplashRef origin_ref{};
    uint32_t colour{};
    uint32_t emitter_base{};
    uint32_t emitter_live{};
    uint32_t emitter_cap{};
    uint32_t nodes_links0[2]{};
    uint32_t nodes_links1[2]{};
    uint32_t nodes_links2[2]{};
    uint32_t nodes_links3[2]{};
    int32_t origin_point[3]{};
    SplashRef free_head{};
    /// Index into splash_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SplashCase splash_cases[] = {
    {{splash_emitter, 0},
     2u,
     {splash_origin, 0},
     4289427474u,
     939528448u,
     0u,
     3u,
     {939528448u, 939528448u},
     {939528520u, 0u},
     {939528556u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     {splash_nodes, 36},
     0,
     35},
    {{splash_emitter, 0},
     2u,
     {splash_origin, 0},
     4289427474u,
     939528448u,
     2u,
     3u,
     {939528484u, 939528520u},
     {939528520u, 939528448u},
     {939528448u, 939528484u},
     {0u, 0u},
     {305419896, -65793, 77},
     {splash_nodes, 108},
     35,
     38},
    {{splash_emitter, 0},
     2u,
     {splash_origin, 0},
     4289427474u,
     939528448u,
     3u,
     3u,
     {939528484u, 939528556u},
     {939528520u, 939528448u},
     {939528556u, 939528484u},
     {939528448u, 939528520u},
     {305419896, -65793, 77},
     {-1, 0},
     73,
     34},
    {{splash_emitter, 0},
     0u,
     {splash_origin, 0},
     4289427474u,
     939528448u,
     2u,
     2u,
     {939528484u, 939528520u},
     {939528520u, 939528448u},
     {939528448u, 939528484u},
     {0u, 0u},
     {305419896, -65793, 77},
     {splash_nodes, 108},
     107,
     0},
    {{splash_emitter, 0},
     1u,
     {splash_origin, 0},
     4289427474u,
     939528448u,
     1u,
     2u,
     {939528484u, 939528484u},
     {939528448u, 939528448u},
     {939528556u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     {splash_nodes, 72},
     107,
     20},
    {{splash_emitter, 0},
     3u,
     {splash_origin, 0},
     4289427474u,
     939528448u,
     3u,
     3u,
     {939528484u, 939528556u},
     {939528520u, 939528448u},
     {939528556u, 939528484u},
     {939528448u, 939528520u},
     {305419896, -65793, 77},
     {-1, 0},
     127,
     47},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SplashChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SplashChange splash_changes[] = {
    {splash_emitter, 12, 0x02}, {splash_nodes, 0, 0x24},   {splash_nodes, 4, 0x48},
    {splash_nodes, 41, 0x11},   {splash_nodes, 43, 0x38},  {splash_nodes, 56, 0x12},
    {splash_nodes, 57, 0x78},   {splash_nodes, 58, 0xab},  {splash_nodes, 59, 0xff},
    {splash_nodes, 60, 0x78},   {splash_nodes, 61, 0x56},  {splash_nodes, 62, 0x34},
    {splash_nodes, 63, 0x12},   {splash_nodes, 64, 0xff},  {splash_nodes, 65, 0xfe},
    {splash_nodes, 66, 0xfe},   {splash_nodes, 67, 0xff},  {splash_nodes, 68, 0x4d},
    {splash_nodes, 72, 0x00},   {splash_nodes, 76, 0x24},  {splash_nodes, 77, 0x11},
    {splash_nodes, 79, 0x38},   {splash_nodes, 92, 0x12},  {splash_nodes, 93, 0x78},
    {splash_nodes, 94, 0xab},   {splash_nodes, 95, 0xff},  {splash_nodes, 96, 0x78},
    {splash_nodes, 97, 0x56},   {splash_nodes, 98, 0x34},  {splash_nodes, 99, 0x12},
    {splash_nodes, 100, 0xff},  {splash_nodes, 101, 0xfe}, {splash_nodes, 102, 0xfe},
    {splash_nodes, 103, 0xff},  {splash_nodes, 104, 0x4d}, {splash_emitter, 12, 0x03},
    {splash_nodes, 0, 0x48},    {splash_nodes, 4, 0x6c},   {splash_nodes, 36, 0x6c},
    {splash_nodes, 40, 0x48},   {splash_nodes, 56, 0x12},  {splash_nodes, 57, 0x78},
    {splash_nodes, 58, 0xab},   {splash_nodes, 59, 0xff},  {splash_nodes, 60, 0x78},
    {splash_nodes, 61, 0x56},   {splash_nodes, 62, 0x34},  {splash_nodes, 63, 0x12},
    {splash_nodes, 64, 0xff},   {splash_nodes, 65, 0xfe},  {splash_nodes, 66, 0xfe},
    {splash_nodes, 67, 0xff},   {splash_nodes, 68, 0x4d},  {splash_nodes, 72, 0x24},
    {splash_nodes, 76, 0x00},   {splash_nodes, 109, 0x11}, {splash_nodes, 111, 0x38},
    {splash_nodes, 112, 0x24},  {splash_nodes, 113, 0x11}, {splash_nodes, 115, 0x38},
    {splash_nodes, 128, 0x12},  {splash_nodes, 129, 0x78}, {splash_nodes, 130, 0xab},
    {splash_nodes, 131, 0xff},  {splash_nodes, 132, 0x78}, {splash_nodes, 133, 0x56},
    {splash_nodes, 134, 0x34},  {splash_nodes, 135, 0x12}, {splash_nodes, 136, 0xff},
    {splash_nodes, 137, 0xfe},  {splash_nodes, 138, 0xfe}, {splash_nodes, 139, 0xff},
    {splash_nodes, 140, 0x4d},  {splash_nodes, 0, 0x6c},   {splash_nodes, 4, 0x24},
    {splash_nodes, 36, 0x00},   {splash_nodes, 40, 0x48},  {splash_nodes, 56, 0x12},
    {splash_nodes, 57, 0x78},   {splash_nodes, 58, 0xab},  {splash_nodes, 59, 0xff},
    {splash_nodes, 60, 0x78},   {splash_nodes, 61, 0x56},  {splash_nodes, 62, 0x34},
    {splash_nodes, 63, 0x12},   {splash_nodes, 64, 0xff},  {splash_nodes, 65, 0xfe},
    {splash_nodes, 66, 0xfe},   {splash_nodes, 67, 0xff},  {splash_nodes, 68, 0x4d},
    {splash_nodes, 72, 0x24},   {splash_nodes, 76, 0x6c},  {splash_nodes, 92, 0x12},
    {splash_nodes, 93, 0x78},   {splash_nodes, 94, 0xab},  {splash_nodes, 95, 0xff},
    {splash_nodes, 96, 0x78},   {splash_nodes, 97, 0x56},  {splash_nodes, 98, 0x34},
    {splash_nodes, 99, 0x12},   {splash_nodes, 100, 0xff}, {splash_nodes, 101, 0xfe},
    {splash_nodes, 102, 0xfe},  {splash_nodes, 103, 0xff}, {splash_nodes, 104, 0x4d},
    {splash_nodes, 108, 0x48},  {splash_nodes, 112, 0x00}, {splash_emitter, 12, 0x02},
    {splash_nodes, 4, 0x48},    {splash_nodes, 36, 0x48},  {splash_nodes, 72, 0x00},
    {splash_nodes, 76, 0x24},   {splash_nodes, 77, 0x11},  {splash_nodes, 79, 0x38},
    {splash_nodes, 92, 0x12},   {splash_nodes, 93, 0x78},  {splash_nodes, 94, 0xab},
    {splash_nodes, 95, 0xff},   {splash_nodes, 96, 0x78},  {splash_nodes, 97, 0x56},
    {splash_nodes, 98, 0x34},   {splash_nodes, 99, 0x12},  {splash_nodes, 100, 0xff},
    {splash_nodes, 101, 0xfe},  {splash_nodes, 102, 0xfe}, {splash_nodes, 103, 0xff},
    {splash_nodes, 104, 0x4d},  {splash_nodes, 0, 0x6c},   {splash_nodes, 4, 0x24},
    {splash_nodes, 36, 0x00},   {splash_nodes, 40, 0x48},  {splash_nodes, 56, 0x12},
    {splash_nodes, 57, 0x78},   {splash_nodes, 58, 0xab},  {splash_nodes, 59, 0xff},
    {splash_nodes, 60, 0x78},   {splash_nodes, 61, 0x56},  {splash_nodes, 62, 0x34},
    {splash_nodes, 63, 0x12},   {splash_nodes, 64, 0xff},  {splash_nodes, 65, 0xfe},
    {splash_nodes, 66, 0xfe},   {splash_nodes, 67, 0xff},  {splash_nodes, 68, 0x4d},
    {splash_nodes, 72, 0x24},   {splash_nodes, 76, 0x6c},  {splash_nodes, 92, 0x12},
    {splash_nodes, 93, 0x78},   {splash_nodes, 94, 0xab},  {splash_nodes, 95, 0xff},
    {splash_nodes, 96, 0x78},   {splash_nodes, 97, 0x56},  {splash_nodes, 98, 0x34},
    {splash_nodes, 99, 0x12},   {splash_nodes, 100, 0xff}, {splash_nodes, 101, 0xfe},
    {splash_nodes, 102, 0xfe},  {splash_nodes, 103, 0xff}, {splash_nodes, 104, 0x4d},
    {splash_nodes, 108, 0x48},  {splash_nodes, 112, 0x00}, {splash_nodes, 128, 0x12},
    {splash_nodes, 129, 0x78},  {splash_nodes, 130, 0xab}, {splash_nodes, 131, 0xff},
    {splash_nodes, 132, 0x78},  {splash_nodes, 133, 0x56}, {splash_nodes, 134, 0x34},
    {splash_nodes, 135, 0x12},  {splash_nodes, 136, 0xff}, {splash_nodes, 137, 0xfe},
    {splash_nodes, 138, 0xfe},  {splash_nodes, 139, 0xff}, {splash_nodes, 140, 0x4d},
};

// End of reference cases svrkyrvgss.
// Reference cases, generated: set yvxnjytwmy, 6 cases. Do not edit by hand.
enum VariantBuffer : int8_t {
    variant_emitter,
    variant_nodes,
    variant_origin,
    variant_stream,
    variant_pools,
    variant_anims
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VariantRef {
    int8_t buffer{};
    int64_t offset{};
};

struct VariantCase {
    VariantRef emitter_ref{};
    uint32_t request{};
    VariantRef origin_ref{};
    uint32_t variant{};
    uint32_t emitter_base{};
    uint32_t emitter_live{};
    uint32_t emitter_cap{};
    uint32_t nodes_links0[2]{};
    uint32_t nodes_links1[2]{};
    uint32_t nodes_links2[2]{};
    uint32_t nodes_links3[2]{};
    int32_t origin_point[3]{};
    uint32_t stream_seed{};
    uint32_t pools_tokens[6]{};
    uint16_t anims_meta0[2]{};
    uint16_t anims_meta1[2]{};
    uint16_t anims_meta2[2]{};
    uint16_t anims_ticks0{};
    uint16_t anims_ticks1{};
    uint16_t anims_ticks2{};
    VariantRef free_head{};
    uint32_t size0{};
    VariantRef pool0{};
    uint32_t size1{};
    VariantRef pool1{};
    uint32_t size2{};
    VariantRef pool2{};
    /// Index into variant_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into variant_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr VariantCase variant_cases[] = {
    {{variant_emitter, 0},
     2u,
     {variant_origin, 0},
     2u,
     939528448u,
     0u,
     3u,
     {939528448u, 939528448u},
     {939528520u, 0u},
     {939528556u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     123456u,
     {939529520u, 939529568u, 939529472u, 939529568u, 939529520u, 939529472u},
     {1u, 7u},
     {1u, 0u},
     {1u, 1u},
     12u,
     45u,
     129u,
     {variant_nodes, 36},
     1u,
     {variant_pools, 0},
     2u,
     {variant_pools, 4},
     3u,
     {variant_pools, 12},
     0,
     42,
     0,
     2},
    {{variant_emitter, 0},
     4u,
     {variant_origin, 0},
     1u,
     939528448u,
     1u,
     3u,
     {939528484u, 939528484u},
     {939528448u, 939528448u},
     {939528556u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     4294945741u,
     {939529520u, 939529568u, 939529472u, 939529568u, 939529520u, 939529472u},
     {1u, 7u},
     {1u, 0u},
     {1u, 1u},
     12u,
     45u,
     129u,
     {variant_nodes, 72},
     1u,
     {variant_pools, 0},
     2u,
     {variant_pools, 4},
     3u,
     {variant_pools, 12},
     42,
     43,
     2,
     2},
    {{variant_emitter, 0},
     1u,
     {variant_origin, 0},
     2u,
     939528448u,
     2u,
     2u,
     {939528484u, 939528520u},
     {939528520u, 939528448u},
     {939528448u, 939528484u},
     {0u, 0u},
     {305419896, -65793, 77},
     10u,
     {939529520u, 939529568u, 939529472u, 939529568u, 939529520u, 939529472u},
     {1u, 7u},
     {1u, 0u},
     {1u, 1u},
     12u,
     45u,
     129u,
     {variant_nodes, 108},
     1u,
     {variant_pools, 0},
     2u,
     {variant_pools, 4},
     3u,
     {variant_pools, 12},
     85,
     0,
     4,
     0},
    {{variant_emitter, 0},
     0u,
     {variant_origin, 0},
     0u,
     939528448u,
     0u,
     3u,
     {939528448u, 939528448u},
     {939528520u, 0u},
     {939528556u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     1u,
     {939529520u, 939529568u, 939529472u, 939529568u, 939529520u, 939529472u},
     {1u, 7u},
     {1u, 0u},
     {1u, 1u},
     12u,
     45u,
     129u,
     {variant_nodes, 36},
     1u,
     {variant_pools, 0},
     2u,
     {variant_pools, 4},
     3u,
     {variant_pools, 12},
     85,
     0,
     4,
     0},
    {{variant_emitter, 0},
     1u,
     {variant_origin, 0},
     0u,
     939528448u,
     0u,
     1u,
     {939528448u, 939528448u},
     {939528520u, 0u},
     {939528556u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     27u,
     {939529520u, 939529568u, 939529472u, 939529568u, 939529520u, 939529472u},
     {1u, 7u},
     {1u, 0u},
     {1u, 1u},
     12u,
     45u,
     129u,
     {variant_nodes, 36},
     1u,
     {variant_pools, 0},
     2u,
     {variant_pools, 4},
     3u,
     {variant_pools, 12},
     85,
     23,
     4,
     1},
    {{variant_emitter, 0},
     3u,
     {variant_origin, 0},
     2u,
     939528448u,
     0u,
     3u,
     {939528448u, 939528448u},
     {939528520u, 0u},
     {939528556u, 0u},
     {0u, 0u},
     {305419896, -65793, 77},
     42u,
     {939529520u, 939529568u, 939529472u, 939529568u, 939529520u, 939529472u},
     {1u, 7u},
     {1u, 0u},
     {1u, 1u},
     12u,
     45u,
     129u,
     {variant_nodes, 36},
     1u,
     {variant_pools, 0},
     2u,
     {variant_pools, 4},
     3u,
     {variant_pools, 12},
     108,
     61,
     5,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct VariantChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr VariantChange variant_changes[] = {
    {variant_emitter, 12, 0x02}, {variant_nodes, 0, 0x24},    {variant_nodes, 4, 0x48},
    {variant_nodes, 41, 0x11},   {variant_nodes, 43, 0x38},   {variant_nodes, 44, 0x78},
    {variant_nodes, 45, 0x56},   {variant_nodes, 46, 0x34},   {variant_nodes, 47, 0x12},
    {variant_nodes, 48, 0xff},   {variant_nodes, 49, 0xfe},   {variant_nodes, 50, 0xfe},
    {variant_nodes, 51, 0xff},   {variant_nodes, 52, 0x4d},   {variant_nodes, 58, 0x81},
    {variant_nodes, 60, 0x01},   {variant_nodes, 64, 0x60},   {variant_nodes, 65, 0x15},
    {variant_nodes, 67, 0x38},   {variant_nodes, 68, 0x0f},   {variant_nodes, 72, 0x00},
    {variant_nodes, 76, 0x24},   {variant_nodes, 77, 0x11},   {variant_nodes, 79, 0x38},
    {variant_nodes, 80, 0x78},   {variant_nodes, 81, 0x56},   {variant_nodes, 82, 0x34},
    {variant_nodes, 83, 0x12},   {variant_nodes, 84, 0xff},   {variant_nodes, 85, 0xfe},
    {variant_nodes, 86, 0xfe},   {variant_nodes, 87, 0xff},   {variant_nodes, 88, 0x4d},
    {variant_nodes, 94, 0x0c},   {variant_nodes, 96, 0x07},   {variant_nodes, 101, 0x15},
    {variant_nodes, 103, 0x38},  {variant_nodes, 104, 0x0f},  {variant_stream, 20, 0xba},
    {variant_stream, 21, 0x82},  {variant_stream, 22, 0x22},  {variant_stream, 23, 0xd9},
    {variant_emitter, 12, 0x03}, {variant_nodes, 4, 0x6c},    {variant_nodes, 36, 0x48},
    {variant_nodes, 76, 0x24},   {variant_nodes, 77, 0x11},   {variant_nodes, 79, 0x38},
    {variant_nodes, 80, 0x78},   {variant_nodes, 81, 0x56},   {variant_nodes, 82, 0x34},
    {variant_nodes, 83, 0x12},   {variant_nodes, 84, 0xff},   {variant_nodes, 85, 0xfe},
    {variant_nodes, 86, 0xfe},   {variant_nodes, 87, 0xff},   {variant_nodes, 88, 0x4d},
    {variant_nodes, 94, 0x0c},   {variant_nodes, 96, 0x07},   {variant_nodes, 101, 0x15},
    {variant_nodes, 103, 0x38},  {variant_nodes, 104, 0x0f},  {variant_nodes, 109, 0x11},
    {variant_nodes, 111, 0x38},  {variant_nodes, 112, 0x48},  {variant_nodes, 113, 0x11},
    {variant_nodes, 115, 0x38},  {variant_nodes, 116, 0x78},  {variant_nodes, 117, 0x56},
    {variant_nodes, 118, 0x34},  {variant_nodes, 119, 0x12},  {variant_nodes, 120, 0xff},
    {variant_nodes, 121, 0xfe},  {variant_nodes, 122, 0xfe},  {variant_nodes, 123, 0xff},
    {variant_nodes, 124, 0x4d},  {variant_nodes, 130, 0x0c},  {variant_nodes, 132, 0x07},
    {variant_nodes, 137, 0x15},  {variant_nodes, 139, 0x38},  {variant_nodes, 140, 0x0f},
    {variant_stream, 20, 0xaf},  {variant_stream, 21, 0xe0},  {variant_stream, 22, 0xbb},
    {variant_stream, 23, 0x6e},  {variant_emitter, 12, 0x01}, {variant_nodes, 0, 0x24},
    {variant_nodes, 4, 0x24},    {variant_nodes, 36, 0x00},   {variant_nodes, 41, 0x11},
    {variant_nodes, 43, 0x38},   {variant_nodes, 44, 0x78},   {variant_nodes, 45, 0x56},
    {variant_nodes, 46, 0x34},   {variant_nodes, 47, 0x12},   {variant_nodes, 48, 0xff},
    {variant_nodes, 49, 0xfe},   {variant_nodes, 50, 0xfe},   {variant_nodes, 51, 0xff},
    {variant_nodes, 52, 0x4d},   {variant_nodes, 58, 0x2d},   {variant_nodes, 64, 0x30},
    {variant_nodes, 65, 0x15},   {variant_nodes, 67, 0x38},   {variant_nodes, 68, 0x0f},
    {variant_stream, 20, 0x72},  {variant_stream, 21, 0xca},  {variant_stream, 22, 0x7e},
    {variant_emitter, 12, 0x03}, {variant_nodes, 0, 0x24},    {variant_nodes, 4, 0x6c},
    {variant_nodes, 41, 0x11},   {variant_nodes, 43, 0x38},   {variant_nodes, 44, 0x78},
    {variant_nodes, 45, 0x56},   {variant_nodes, 46, 0x34},   {variant_nodes, 47, 0x12},
    {variant_nodes, 48, 0xff},   {variant_nodes, 49, 0xfe},   {variant_nodes, 50, 0xfe},
    {variant_nodes, 51, 0xff},   {variant_nodes, 52, 0x4d},   {variant_nodes, 58, 0x81},
    {variant_nodes, 60, 0x01},   {variant_nodes, 64, 0x60},   {variant_nodes, 65, 0x15},
    {variant_nodes, 67, 0x38},   {variant_nodes, 68, 0x0f},   {variant_nodes, 76, 0x24},
    {variant_nodes, 77, 0x11},   {variant_nodes, 79, 0x38},   {variant_nodes, 80, 0x78},
    {variant_nodes, 81, 0x56},   {variant_nodes, 82, 0x34},   {variant_nodes, 83, 0x12},
    {variant_nodes, 84, 0xff},   {variant_nodes, 85, 0xfe},   {variant_nodes, 86, 0xfe},
    {variant_nodes, 87, 0xff},   {variant_nodes, 88, 0x4d},   {variant_nodes, 94, 0x81},
    {variant_nodes, 96, 0x01},   {variant_nodes, 100, 0x60},  {variant_nodes, 101, 0x15},
    {variant_nodes, 103, 0x38},  {variant_nodes, 104, 0x0f},  {variant_nodes, 109, 0x11},
    {variant_nodes, 111, 0x38},  {variant_nodes, 112, 0x48},  {variant_nodes, 113, 0x11},
    {variant_nodes, 115, 0x38},  {variant_nodes, 116, 0x78},  {variant_nodes, 117, 0x56},
    {variant_nodes, 118, 0x34},  {variant_nodes, 119, 0x12},  {variant_nodes, 120, 0xff},
    {variant_nodes, 121, 0xfe},  {variant_nodes, 122, 0xfe},  {variant_nodes, 123, 0xff},
    {variant_nodes, 124, 0x4d},  {variant_nodes, 130, 0x2d},  {variant_nodes, 136, 0x30},
    {variant_nodes, 137, 0x15},  {variant_nodes, 139, 0x38},  {variant_nodes, 140, 0x0f},
    {variant_stream, 20, 0xe7},  {variant_stream, 21, 0x8e},  {variant_stream, 22, 0xcd},
    {variant_stream, 23, 0x45},
};

enum VariantCalled : uint8_t { variant_calls_stream };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct VariantCall {
    VariantCalled called{};
    uint8_t argument_count{};
    VariantRef arguments[1]{};
    VariantRef result{};
};

inline constexpr VariantCall variant_calls[] = {
    {variant_calls_stream, 0, {}, {variant_stream, 0}},
    {variant_calls_stream, 0, {}, {variant_stream, 0}},
    {variant_calls_stream, 0, {}, {variant_stream, 0}},
    {variant_calls_stream, 0, {}, {variant_stream, 0}},
    {variant_calls_stream, 0, {}, {variant_stream, 0}},
    {variant_calls_stream, 0, {}, {variant_stream, 0}},
    {variant_calls_stream, 0, {}, {variant_stream, 0}},
    {variant_calls_stream, 0, {}, {variant_stream, 0}},
};

// End of reference cases yvxnjytwmy.
// Reference cases, generated: set wsgxqwwnpt, 2 cases. Do not edit by hand.
enum MakeSprayBuffer : int8_t {
    make_spray_emitter,
    make_spray_nodes,
    make_spray_colours,
    make_spray_vertices,
    make_spray_copy
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MakeSprayRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MakeSprayCase {
    MakeSprayRef emitter_ref{};
    uint32_t cap{};
    MakeSprayRef colours_ref{};
    uint32_t size{};
    uint32_t colours_values[3]{};
    uint32_t vertices_tokens[3]{};
    MakeSprayRef free_head{};
    MakeSprayRef result{};
    /// Index into make_spray_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into make_spray_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MakeSprayCase make_spray_cases[] = {
    {{make_spray_emitter, 0},
     3u,
     {make_spray_colours, 0},
     3u,
     {4279317401u, 4289607015u, 4293844428u},
     {939528448u, 939528960u, 939529216u},
     {make_spray_nodes, 0},
     {make_spray_emitter, 0},
     0,
     32,
     0,
     3},
    {{make_spray_emitter, 0},
     0u,
     {make_spray_colours, 0},
     2u,
     {4279317401u, 4289607015u, 4293844428u},
     {939528448u, 939528960u, 939529216u},
     {make_spray_nodes, 0},
     {make_spray_emitter, 0},
     32,
     20,
     3,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MakeSprayChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MakeSprayChange make_spray_changes[] = {
    {make_spray_emitter, 0, 0x80},  {make_spray_emitter, 1, 0x2b},  {make_spray_emitter, 2, 0x5f},
    {make_spray_emitter, 9, 0x11},  {make_spray_emitter, 11, 0x38}, {make_spray_emitter, 16, 0x03},
    {make_spray_emitter, 25, 0x13}, {make_spray_emitter, 27, 0x38}, {make_spray_emitter, 29, 0x13},
    {make_spray_emitter, 31, 0x38}, {make_spray_emitter, 32, 0x60}, {make_spray_emitter, 33, 0x13},
    {make_spray_emitter, 35, 0x38}, {make_spray_emitter, 37, 0x14}, {make_spray_emitter, 39, 0x38},
    {make_spray_emitter, 40, 0x03}, {make_spray_nodes, 1, 0x11},    {make_spray_nodes, 3, 0x38},
    {make_spray_nodes, 5, 0x11},    {make_spray_nodes, 7, 0x38},    {make_spray_copy, 0, 0x99},
    {make_spray_copy, 1, 0x33},     {make_spray_copy, 2, 0x11},     {make_spray_copy, 3, 0xff},
    {make_spray_copy, 4, 0x67},     {make_spray_copy, 5, 0x35},     {make_spray_copy, 6, 0xae},
    {make_spray_copy, 7, 0xff},     {make_spray_copy, 8, 0xcc},     {make_spray_copy, 9, 0xdd},
    {make_spray_copy, 10, 0xee},    {make_spray_copy, 11, 0xff},    {make_spray_emitter, 0, 0x80},
    {make_spray_emitter, 1, 0x2b},  {make_spray_emitter, 2, 0x5f},  {make_spray_emitter, 9, 0x11},
    {make_spray_emitter, 11, 0x38}, {make_spray_emitter, 37, 0x14}, {make_spray_emitter, 39, 0x38},
    {make_spray_emitter, 40, 0x02}, {make_spray_nodes, 1, 0x11},    {make_spray_nodes, 3, 0x38},
    {make_spray_nodes, 5, 0x11},    {make_spray_nodes, 7, 0x38},    {make_spray_copy, 0, 0x99},
    {make_spray_copy, 1, 0x33},     {make_spray_copy, 2, 0x11},     {make_spray_copy, 3, 0xff},
    {make_spray_copy, 4, 0x67},     {make_spray_copy, 5, 0x35},     {make_spray_copy, 6, 0xae},
    {make_spray_copy, 7, 0xff},
};

enum MakeSprayCalled : uint8_t { make_spray_calls_allocate, make_spray_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MakeSprayCall {
    MakeSprayCalled called{};
    uint8_t argument_count{};
    MakeSprayRef arguments[1]{};
    MakeSprayRef result{};
};

inline constexpr MakeSprayCall make_spray_calls[] = {
    {make_spray_calls_allocate, 1, {{-1, 96}}, {make_spray_vertices, 0}},
    {make_spray_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {make_spray_calls_allocate, 1, {{-1, 12}}, {make_spray_copy, 0}},
    {make_spray_calls_allocate, 1, {{-1, 8}}, {make_spray_copy, 0}},
};

// End of reference cases wsgxqwwnpt.
// Reference cases, generated: set ykstkvsqxm, 3 cases. Do not edit by hand.
enum ReleaseSprayBuffer : int8_t {
    release_spray_emitter,
    release_spray_nodes,
    release_spray_vertices,
    release_spray_colours
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseSprayRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseSprayCase {
    ReleaseSprayRef emitter_ref{};
    uint32_t emitter_base{};
    uint32_t emitter_live{};
    uint32_t emitter_cap{};
    uint32_t emitter_buffers[4]{};
    uint32_t emitter_size{};
    uint32_t nodes_links0[2]{};
    uint32_t nodes_links1[2]{};
    uint32_t nodes_links2[2]{};
    uint32_t nodes_links3[2]{};
    uint32_t colours_values[3]{};
    ReleaseSprayRef free_head{};
    /// Index into release_spray_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_spray_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseSprayCase release_spray_cases[] = {
    {{release_spray_emitter, 0},
     939528448u,
     0u,
     3u,
     {939528704u, 939528736u, 939528800u, 939528960u},
     3u,
     {939528448u, 939528448u},
     {939528544u, 0u},
     {939528592u, 0u},
     {0u, 0u},
     {0u, 0u, 0u},
     {-1, 0},
     0,
     15,
     0,
     2},
    {{release_spray_emitter, 0},
     939528448u,
     3u,
     3u,
     {939528704u, 939528736u, 939528800u, 939528960u},
     3u,
     {939528496u, 939528592u},
     {939528544u, 939528448u},
     {939528592u, 939528496u},
     {939528448u, 939528544u},
     {0u, 0u, 0u},
     {-1, 0},
     15,
     23,
     2,
     2},
    {{release_spray_emitter, 0},
     939528448u,
     2u,
     3u,
     {939528704u, 939528736u, 939528800u, 939528960u},
     3u,
     {939528448u, 939528448u},
     {939528544u, 0u},
     {939528592u, 0u},
     {0u, 0u},
     {0u, 0u, 0u},
     {-1, 0},
     38,
     16,
     4,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleaseSprayChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReleaseSprayChange release_spray_changes[] = {
    {release_spray_emitter, 0, 0xb8},  {release_spray_emitter, 1, 0x03},
    {release_spray_emitter, 2, 0x5f},  {release_spray_emitter, 9, 0x00},
    {release_spray_emitter, 11, 0x00}, {release_spray_emitter, 25, 0x00},
    {release_spray_emitter, 27, 0x00}, {release_spray_emitter, 28, 0x00},
    {release_spray_emitter, 29, 0x00}, {release_spray_emitter, 31, 0x00},
    {release_spray_emitter, 32, 0x00}, {release_spray_emitter, 33, 0x00},
    {release_spray_emitter, 35, 0x00}, {release_spray_nodes, 1, 0x00},
    {release_spray_nodes, 3, 0x00},    {release_spray_emitter, 0, 0xb8},
    {release_spray_emitter, 1, 0x03},  {release_spray_emitter, 2, 0x5f},
    {release_spray_emitter, 9, 0x00},  {release_spray_emitter, 11, 0x00},
    {release_spray_emitter, 12, 0x00}, {release_spray_emitter, 25, 0x00},
    {release_spray_emitter, 27, 0x00}, {release_spray_emitter, 28, 0x00},
    {release_spray_emitter, 29, 0x00}, {release_spray_emitter, 31, 0x00},
    {release_spray_emitter, 32, 0x00}, {release_spray_emitter, 33, 0x00},
    {release_spray_emitter, 35, 0x00}, {release_spray_nodes, 0, 0x90},
    {release_spray_nodes, 4, 0x00},    {release_spray_nodes, 48, 0x00},
    {release_spray_nodes, 49, 0x00},   {release_spray_nodes, 51, 0x00},
    {release_spray_nodes, 96, 0x30},   {release_spray_nodes, 100, 0x00},
    {release_spray_nodes, 144, 0x60},  {release_spray_nodes, 148, 0x00},
    {release_spray_emitter, 0, 0xb8},  {release_spray_emitter, 1, 0x03},
    {release_spray_emitter, 2, 0x5f},  {release_spray_emitter, 9, 0x00},
    {release_spray_emitter, 11, 0x00}, {release_spray_emitter, 12, 0x00},
    {release_spray_emitter, 25, 0x00}, {release_spray_emitter, 27, 0x00},
    {release_spray_emitter, 28, 0x00}, {release_spray_emitter, 29, 0x00},
    {release_spray_emitter, 31, 0x00}, {release_spray_emitter, 32, 0x00},
    {release_spray_emitter, 33, 0x00}, {release_spray_emitter, 35, 0x00},
    {release_spray_nodes, 1, 0x00},    {release_spray_nodes, 3, 0x00},
};

enum ReleaseSprayCalled : uint8_t { release_spray_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseSprayCall {
    ReleaseSprayCalled called{};
    uint8_t argument_count{};
    ReleaseSprayRef arguments[1]{};
    ReleaseSprayRef result{};
};

inline constexpr ReleaseSprayCall release_spray_calls[] = {
    {release_spray_calls_release, 1, {{release_spray_colours, 0}}, {-1, 0}},
    {release_spray_calls_release, 1, {{release_spray_vertices, 0}}, {-1, 0}},
    {release_spray_calls_release, 1, {{release_spray_colours, 0}}, {-1, 0}},
    {release_spray_calls_release, 1, {{release_spray_vertices, 0}}, {-1, 0}},
    {release_spray_calls_release, 1, {{release_spray_colours, 0}}, {-1, 0}},
    {release_spray_calls_release, 1, {{release_spray_vertices, 0}}, {-1, 0}},
};
// End of reference cases ykstkvsqxm.

// clang-format off
// Reference cases, generated: set hkyyhgrrvh, 8 cases. Do not edit by hand.
enum WakeSpawnBuffer : int8_t { wake_spawn_emitter, wake_spawn_nodes, wake_spawn_origin, wake_spawn_stream, wake_spawn_target };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WakeSpawnRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WakeSpawnCase {
    const char* name{};
    WakeSpawnRef emitter_ref{};
    uint32_t count{};
    WakeSpawnRef origin_ref{};
    WakeSpawnRef target_ref{};
    int32_t period{};
    uint32_t emitter_base{};
    uint32_t emitter_live{};
    uint32_t emitter_cap{};
    uint32_t nodes_links0[2]{};
    uint32_t nodes_links1[2]{};
    uint32_t nodes_links2[2]{};
    uint32_t nodes_links3[2]{};
    int32_t origin_point[3]{};
    uint32_t stream_seed{};
    int32_t target_point[3]{};
    WakeSpawnRef free_head{};
    /// Index into wake_spawn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wake_spawn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr WakeSpawnCase wake_spawn_cases[] = {
    {"diagonal clamped", {wake_spawn_emitter, 0}, 5u, {wake_spawn_origin, 0}, {wake_spawn_target, 0}, 12, 939528448u, 1u, 3u, {939528508u, 939528508u}, {939528448u, 939528448u}, {939528628u, 0u}, {0u, 0u}, {-2147483640, 74565, 2147483633}, 0u, {-2147287032, -187579, 2147483633}, {wake_spawn_nodes, 120}, 0, 60, 0, 6},
    {"doubled wraps to zero", {wake_spawn_emitter, 0}, 1u, {wake_spawn_origin, 0}, {wake_spawn_target, 0}, 7, 939528448u, 0u, 2u, {939528448u, 939528448u}, {939528568u, 0u}, {939528628u, 0u}, {0u, 0u}, {-2147483640, 74565, 2147483633}, 1u, {8, 74565, 2147483633}, {wake_spawn_nodes, 60}, 60, 26, 6, 3},
    {"coincident", {wake_spawn_emitter, 0}, 1u, {wake_spawn_origin, 0}, {wake_spawn_target, 0}, 7, 939528448u, 0u, 2u, {939528448u, 939528448u}, {939528568u, 0u}, {939528628u, 0u}, {0u, 0u}, {-2147483640, 74565, 2147483633}, 4294967295u, {-2147483640, 74565, 2147483633}, {wake_spawn_nodes, 60}, 86, 26, 9, 3},
    {"short", {wake_spawn_emitter, 0}, 1u, {wake_spawn_origin, 0}, {wake_spawn_target, 0}, 11, 939528448u, 0u, 2u, {939528448u, 939528448u}, {939528568u, 0u}, {939528628u, 0u}, {0u, 0u}, {-2147483640, 74565, 2147483633}, 4277009102u, {-2147483639, 74565, 2147483633}, {wake_spawn_nodes, 60}, 112, 29, 12, 3},
    {"subunit", {wake_spawn_emitter, 0}, 1u, {wake_spawn_origin, 0}, {wake_spawn_target, 0}, 17, 939528448u, 0u, 3u, {939528448u, 939528448u}, {939528568u, 0u}, {939528628u, 0u}, {0u, 0u}, {-2147483640, 74565, 2147483633}, 123u, {(-2147483647 - 1), 74562, 2147483627}, {wake_spawn_nodes, 60}, 141, 37, 15, 3},
    {"large", {wake_spawn_emitter, 0}, 1u, {wake_spawn_origin, 0}, {wake_spawn_target, 0}, 9, 939528448u, 0u, 3u, {939528448u, 939528448u}, {939528568u, 0u}, {939528628u, 0u}, {0u, 0u}, {-2147483640, 74565, 2147483633}, 123456u, {2135, 0, 1734}, {wake_spawn_nodes, 60}, 178, 34, 18, 3},
    {"zero", {wake_spawn_emitter, 0}, 0u, {wake_spawn_origin, 0}, {wake_spawn_target, 0}, 9, 939528448u, 0u, 2u, {939528448u, 939528448u}, {939528568u, 0u}, {939528628u, 0u}, {0u, 0u}, {-2147483640, 74565, 2147483633}, 44u, {-2147483640, 74565, 2147483633}, {wake_spawn_nodes, 60}, 212, 0, 21, 0},
    {"full", {wake_spawn_emitter, 0}, 9u, {wake_spawn_origin, 0}, {wake_spawn_target, 0}, 8, 939528448u, 2u, 2u, {939528508u, 939528568u}, {939528568u, 939528448u}, {939528448u, 939528508u}, {0u, 0u}, {-2147483640, 74565, 2147483633}, 99u, {-2147483640, 74565, 2147483633}, {wake_spawn_nodes, 180}, 212, 0, 21, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WakeSpawnChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr WakeSpawnChange wake_spawn_changes[] = {
    {wake_spawn_emitter, 12, 0x03},
    {wake_spawn_nodes, 4, 0xb4},
    {wake_spawn_nodes, 60, 0x78},
    {wake_spawn_nodes, 124, 0x3c},
    {wake_spawn_nodes, 125, 0x11},
    {wake_spawn_nodes, 127, 0x38},
    {wake_spawn_nodes, 140, 0xde},
    {wake_spawn_nodes, 141, 0xde},
    {wake_spawn_nodes, 142, 0x29},
    {wake_spawn_nodes, 143, 0xff},
    {wake_spawn_nodes, 144, 0x08},
    {wake_spawn_nodes, 146, 0xfd},
    {wake_spawn_nodes, 147, 0x7f},
    {wake_spawn_nodes, 148, 0x45},
    {wake_spawn_nodes, 149, 0x23},
    {wake_spawn_nodes, 150, 0xff},
    {wake_spawn_nodes, 151, 0xff},
    {wake_spawn_nodes, 152, 0xf1},
    {wake_spawn_nodes, 153, 0xff},
    {wake_spawn_nodes, 155, 0x80},
    {wake_spawn_nodes, 156, 0xcb},
    {wake_spawn_nodes, 157, 0x4c},
    {wake_spawn_nodes, 160, 0x9c},
    {wake_spawn_nodes, 161, 0x99},
    {wake_spawn_nodes, 162, 0xff},
    {wake_spawn_nodes, 163, 0xff},
    {wake_spawn_nodes, 172, 0x0c},
    {wake_spawn_nodes, 176, 0x0c},
    {wake_spawn_nodes, 181, 0x11},
    {wake_spawn_nodes, 183, 0x38},
    {wake_spawn_nodes, 184, 0x78},
    {wake_spawn_nodes, 185, 0x11},
    {wake_spawn_nodes, 187, 0x38},
    {wake_spawn_nodes, 200, 0xde},
    {wake_spawn_nodes, 201, 0xde},
    {wake_spawn_nodes, 202, 0x29},
    {wake_spawn_nodes, 203, 0xff},
    {wake_spawn_nodes, 204, 0x08},
    {wake_spawn_nodes, 206, 0xfd},
    {wake_spawn_nodes, 207, 0x7f},
    {wake_spawn_nodes, 208, 0x45},
    {wake_spawn_nodes, 209, 0x23},
    {wake_spawn_nodes, 210, 0xff},
    {wake_spawn_nodes, 211, 0xff},
    {wake_spawn_nodes, 212, 0xf1},
    {wake_spawn_nodes, 213, 0xff},
    {wake_spawn_nodes, 214, 0xfe},
    {wake_spawn_nodes, 215, 0x7f},
    {wake_spawn_nodes, 216, 0xcb},
    {wake_spawn_nodes, 217, 0x4c},
    {wake_spawn_nodes, 220, 0x9c},
    {wake_spawn_nodes, 221, 0x99},
    {wake_spawn_nodes, 222, 0xff},
    {wake_spawn_nodes, 223, 0xff},
    {wake_spawn_nodes, 232, 0x0c},
    {wake_spawn_nodes, 236, 0x0c},
    {wake_spawn_stream, 20, 0x5e},
    {wake_spawn_stream, 21, 0x55},
    {wake_spawn_stream, 22, 0x15},
    {wake_spawn_stream, 23, 0x2e},
    {wake_spawn_emitter, 12, 0x01},
    {wake_spawn_nodes, 0, 0x3c},
    {wake_spawn_nodes, 4, 0x3c},
    {wake_spawn_nodes, 60, 0x00},
    {wake_spawn_nodes, 65, 0x11},
    {wake_spawn_nodes, 67, 0x38},
    {wake_spawn_nodes, 80, 0xde},
    {wake_spawn_nodes, 81, 0xde},
    {wake_spawn_nodes, 82, 0x29},
    {wake_spawn_nodes, 83, 0xff},
    {wake_spawn_nodes, 84, 0x08},
    {wake_spawn_nodes, 86, 0xfd},
    {wake_spawn_nodes, 87, 0x7f},
    {wake_spawn_nodes, 88, 0x45},
    {wake_spawn_nodes, 89, 0x23},
    {wake_spawn_nodes, 90, 0x01},
    {wake_spawn_nodes, 92, 0xf1},
    {wake_spawn_nodes, 93, 0xff},
    {wake_spawn_nodes, 94, 0xfd},
    {wake_spawn_nodes, 95, 0x7f},
    {wake_spawn_nodes, 112, 0x07},
    {wake_spawn_nodes, 116, 0x07},
    {wake_spawn_stream, 20, 0x3a},
    {wake_spawn_stream, 21, 0x87},
    {wake_spawn_stream, 22, 0xbe},
    {wake_spawn_stream, 23, 0x18},
    {wake_spawn_emitter, 12, 0x01},
    {wake_spawn_nodes, 0, 0x3c},
    {wake_spawn_nodes, 4, 0x3c},
    {wake_spawn_nodes, 60, 0x00},
    {wake_spawn_nodes, 65, 0x11},
    {wake_spawn_nodes, 67, 0x38},
    {wake_spawn_nodes, 80, 0xde},
    {wake_spawn_nodes, 81, 0xde},
    {wake_spawn_nodes, 82, 0x29},
    {wake_spawn_nodes, 83, 0xff},
    {wake_spawn_nodes, 84, 0x08},
    {wake_spawn_nodes, 86, 0xfd},
    {wake_spawn_nodes, 87, 0x7f},
    {wake_spawn_nodes, 88, 0x45},
    {wake_spawn_nodes, 89, 0x23},
    {wake_spawn_nodes, 90, 0x04},
    {wake_spawn_nodes, 92, 0xf1},
    {wake_spawn_nodes, 93, 0xff},
    {wake_spawn_nodes, 94, 0xfc},
    {wake_spawn_nodes, 95, 0x7f},
    {wake_spawn_nodes, 112, 0x07},
    {wake_spawn_nodes, 116, 0x07},
    {wake_spawn_stream, 20, 0x70},
    {wake_spawn_stream, 21, 0x2f},
    {wake_spawn_stream, 22, 0x2e},
    {wake_spawn_stream, 23, 0x8d},
    {wake_spawn_emitter, 12, 0x01},
    {wake_spawn_nodes, 0, 0x3c},
    {wake_spawn_nodes, 4, 0x3c},
    {wake_spawn_nodes, 60, 0x00},
    {wake_spawn_nodes, 65, 0x11},
    {wake_spawn_nodes, 67, 0x38},
    {wake_spawn_nodes, 80, 0xde},
    {wake_spawn_nodes, 81, 0xde},
    {wake_spawn_nodes, 82, 0x29},
    {wake_spawn_nodes, 83, 0xff},
    {wake_spawn_nodes, 84, 0x08},
    {wake_spawn_nodes, 86, 0xff},
    {wake_spawn_nodes, 87, 0x7f},
    {wake_spawn_nodes, 88, 0x45},
    {wake_spawn_nodes, 89, 0x23},
    {wake_spawn_nodes, 90, 0xff},
    {wake_spawn_nodes, 91, 0xff},
    {wake_spawn_nodes, 92, 0xf1},
    {wake_spawn_nodes, 93, 0xff},
    {wake_spawn_nodes, 95, 0x80},
    {wake_spawn_nodes, 97, 0x80},
    {wake_spawn_nodes, 98, 0xff},
    {wake_spawn_nodes, 99, 0xff},
    {wake_spawn_nodes, 112, 0x0b},
    {wake_spawn_nodes, 116, 0x0b},
    {wake_spawn_stream, 20, 0x9b},
    {wake_spawn_stream, 21, 0x4f},
    {wake_spawn_stream, 22, 0xe8},
    {wake_spawn_stream, 23, 0x4d},
    {wake_spawn_emitter, 12, 0x01},
    {wake_spawn_nodes, 0, 0x3c},
    {wake_spawn_nodes, 4, 0x3c},
    {wake_spawn_nodes, 60, 0x00},
    {wake_spawn_nodes, 65, 0x11},
    {wake_spawn_nodes, 67, 0x38},
    {wake_spawn_nodes, 80, 0xde},
    {wake_spawn_nodes, 81, 0xde},
    {wake_spawn_nodes, 82, 0x29},
    {wake_spawn_nodes, 83, 0xff},
    {wake_spawn_nodes, 84, 0x08},
    {wake_spawn_nodes, 86, 0xfd},
    {wake_spawn_nodes, 87, 0x7f},
    {wake_spawn_nodes, 88, 0x45},
    {wake_spawn_nodes, 89, 0x23},
    {wake_spawn_nodes, 90, 0x02},
    {wake_spawn_nodes, 92, 0xf1},
    {wake_spawn_nodes, 93, 0xff},
    {wake_spawn_nodes, 95, 0x80},
    {wake_spawn_nodes, 96, 0x99},
    {wake_spawn_nodes, 97, 0x99},
    {wake_spawn_nodes, 98, 0xff},
    {wake_spawn_nodes, 99, 0xff},
    {wake_spawn_nodes, 100, 0x99},
    {wake_spawn_nodes, 101, 0xd9},
    {wake_spawn_nodes, 102, 0xff},
    {wake_spawn_nodes, 103, 0xff},
    {wake_spawn_nodes, 104, 0x33},
    {wake_spawn_nodes, 105, 0xb3},
    {wake_spawn_nodes, 106, 0xff},
    {wake_spawn_nodes, 107, 0xff},
    {wake_spawn_nodes, 112, 0x11},
    {wake_spawn_nodes, 116, 0x11},
    {wake_spawn_stream, 20, 0x5c},
    {wake_spawn_stream, 21, 0x72},
    {wake_spawn_stream, 22, 0x23},
    {wake_spawn_stream, 23, 0x5a},
    {wake_spawn_emitter, 12, 0x01},
    {wake_spawn_nodes, 0, 0x3c},
    {wake_spawn_nodes, 4, 0x3c},
    {wake_spawn_nodes, 60, 0x00},
    {wake_spawn_nodes, 65, 0x11},
    {wake_spawn_nodes, 67, 0x38},
    {wake_spawn_nodes, 80, 0xde},
    {wake_spawn_nodes, 81, 0xde},
    {wake_spawn_nodes, 82, 0x29},
    {wake_spawn_nodes, 83, 0xff},
    {wake_spawn_nodes, 84, 0x08},
    {wake_spawn_nodes, 86, 0xff},
    {wake_spawn_nodes, 87, 0x7f},
    {wake_spawn_nodes, 88, 0x45},
    {wake_spawn_nodes, 89, 0x23},
    {wake_spawn_nodes, 90, 0x02},
    {wake_spawn_nodes, 92, 0xf1},
    {wake_spawn_nodes, 93, 0xff},
    {wake_spawn_nodes, 94, 0xfe},
    {wake_spawn_nodes, 95, 0x7f},
    {wake_spawn_nodes, 98, 0xff},
    {wake_spawn_nodes, 99, 0xff},
    {wake_spawn_nodes, 100, 0xfd},
    {wake_spawn_nodes, 101, 0xff},
    {wake_spawn_nodes, 102, 0xff},
    {wake_spawn_nodes, 103, 0xff},
    {wake_spawn_nodes, 106, 0xff},
    {wake_spawn_nodes, 107, 0xff},
    {wake_spawn_nodes, 112, 0x09},
    {wake_spawn_nodes, 116, 0x09},
    {wake_spawn_stream, 20, 0x95},
    {wake_spawn_stream, 21, 0x7e},
    {wake_spawn_stream, 22, 0xa6},
    {wake_spawn_stream, 23, 0x27},
};
enum WakeSpawnCalled : uint8_t { wake_spawn_calls_stream };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WakeSpawnCall {
    WakeSpawnCalled called{};
    uint8_t argument_count{};
    WakeSpawnRef arguments[1]{};
    WakeSpawnRef result{};
};
inline constexpr WakeSpawnCall wake_spawn_calls[] = {
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
    {wake_spawn_calls_stream, 0, {}, {wake_spawn_stream, 0}},
};
// End of reference cases hkyyhgrrvh.
// clang-format on

/// Applies the recorded byte writes to an initially identical record.
template <class T>
void write_byte(T& value, uint32_t offset, uint8_t byte) {
    OA_CHECK(offset < sizeof(T));
    if (offset < sizeof(T))
        reinterpret_cast<unsigned char*>(&value)[offset] = byte;
}

/// Converts a link in a case's node block to a one-based slot.
template <class Node>
oa_ref32 node_slot(uint32_t base, uint32_t value) {
    if (!value)
        return 0;
    OA_CHECK(value >= base && (value - base) % sizeof(Node) == 0);
    return 1 + (value - base) / static_cast<uint32_t>(sizeof(Node));
}

/// Builds the complete live and free chains, including the sentinel.
template <class Particle, class Node = fx::ParticleNode<Particle>, class Case>
auto initial_nodes(const Case& c) {
    std::array<Node, 4> nodes{};
    const uint32_t* links[] = {c.nodes_links0, c.nodes_links1, c.nodes_links2, c.nodes_links3};
    for (unsigned i = 0; i < 4; ++i) {
        nodes[i].next = links[i][0];
        if constexpr (requires { nodes[i].prev; })
            nodes[i].prev = links[i][1];
        else
            nodes[i].previous = links[i][1];
    }
    return nodes;
}

template <class Nodes>
void resolve_links(Nodes& nodes, uint32_t base) {
    for (auto& item : nodes) {
        item.next = node_slot<typename Nodes::value_type>(base, item.next);
        if constexpr (requires { item.prev; })
            item.prev = node_slot<typename Nodes::value_type>(base, item.prev);
        else
            item.previous = node_slot<typename Nodes::value_type>(base, item.previous);
    }
}

/// Checks a whole batch including the surviving old nodes and the next random state.
template <
    class Particle,
    class Node = fx::ParticleNode<Particle>,
    class Case,
    class Change,
    class Spawn>
void check_batch(const Case& c, const Change* changes, Spawn spawn) {
    auto expected = initial_nodes<Particle, Node>(c);
    auto nodes = expected;
    resolve_links(nodes, c.emitter_base);
    fx::ParticleChain list{};
    list.cap = c.emitter_cap;
    list.count = c.emitter_live;
    fx::ParticleStore<Particle, Node> store{nodes};
    if (c.free_head.buffer >= 0)
        store.free_head = node_slot<Node>(
            c.emitter_base, c.emitter_base + static_cast<uint32_t>(c.free_head.offset)
        );

    auto expected_list = list;
    uint32_t seed{};
    if constexpr (requires { c.stream_seed; })
        seed = c.stream_seed;
    uint32_t stream[6]{0, 0, 0, 0, 0, seed};
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto change = changes[c.first_change + i];
        if (change.buffer == c.emitter_ref.buffer)
            write_byte(expected_list, change.offset, change.value);
        else if (change.buffer == 1)
            write_byte(expected, change.offset, change.value);
        else {
            OA_CHECK(change.buffer == 3);
            write_byte(stream, change.offset, change.value);
        }
    }
    resolve_links(expected, c.emitter_base);
    if constexpr (requires { c.pools_tokens; }) {
        for (auto& item : expected) {
            auto& cursor = item.particle.cursor;
            if (cursor.sequence != 0) {
                const auto slot = (cursor.sequence - c.pools_tokens[2]) / 48;
                OA_CHECK(slot < 3);
                cursor.sequence = slot + 1;
            }
        }
    }
    spawn(list, store, seed, particle_point(c.origin_point));
    OA_CHECK(std::memcmp(&list, &expected_list, sizeof(list)) == 0);
    OA_CHECK(std::memcmp(&nodes, &expected, sizeof(nodes)) == 0);
    OA_CHECK(seed == stream[5]);
}

/// Checks that the exact number of draws reached the recorded stream state.
template <class Case, class Call>
void check_stream(const Case& c, const Call* calls, int stream, uint32_t seed) {
    uint32_t state = c.stream_seed;
    for (uint32_t i = 0; i < c.call_count; ++i) {
        const auto& call = calls[c.first_call + i];
        OA_CHECK(call.argument_count == 0 && call.result.buffer == stream);
        (void)oa::base::rand15::rand15_step(&state);
    }
    OA_CHECK(seed == state);
}

template <class Case, class Change, class Call>
void check_spray_batch(const Case& c, const Change* changes, const Call* calls, int stream) {
    check_batch<fx::SprayParticle>(
        c, changes, [&](auto& list, auto& store, uint32_t& seed, map::CellPoint point) {
            uint32_t colours[3]{};
            fx::ParticleVertex vertices[3]{};
            fx::SprayStore spray{store, vertices, colours};
            fx::SprayEmitter emitter{};
            if (c.emitter_live == 0) {
                emitter.construct(
                    spray, list.cap, std::span(c.colours_values).first(c.emitter_size)
                );
            } else {
                std::copy_n(c.colours_values, c.emitter_size, colours);
                emitter.colour_count = c.emitter_size;
                emitter.palette = 1;
                emitter.list = list;
            }
            if constexpr (requires { c.speed_point; })
                fx::render_emit_scaled_heading(
                    emitter, spray, seed, c.request, point, particle_point(c.speed_point)
                );
            else
                fx::render_emit_on_random_heading(emitter, spray, seed, c.request, point);
            list = emitter.list;
            check_stream(c, calls, stream, seed);
        }
    );
}

// Reference cases, generated: set wmtwnppnmj, 10 cases. Do not edit by hand.
enum SmokeSpawnBuffer : int8_t {
    smoke_spawn_emitter,
    smoke_spawn_nodes,
    smoke_spawn_origin,
    smoke_spawn_stream,
    smoke_spawn_game,
    smoke_spawn_frames
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SmokeSpawnRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SmokeSpawnCase {
    const char* name{};
    SmokeSpawnRef emitter_ref{};
    uint32_t count{};
    SmokeSpawnRef origin_ref{};
    int32_t period{};
    uint8_t kind{};
    uint8_t steam{};
    uint32_t emitter_base{};
    uint32_t emitter_live{};
    uint32_t emitter_cap{};
    uint32_t nodes_links0[2]{};
    uint32_t nodes_links1[2]{};
    uint32_t nodes_links2[2]{};
    uint32_t nodes_links3[2]{};
    int32_t origin_point[3]{};
    uint32_t stream_seed{};
    SmokeSpawnRef game_large{};
    SmokeSpawnRef game_normal{};
    SmokeSpawnRef game_steam{};
    uint16_t frames_large{};
    uint16_t frames_normal{};
    uint16_t frames_steam{};
    SmokeSpawnRef match{};
    SmokeSpawnRef free_head{};
    /// Index into smoke_spawn_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into smoke_spawn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SmokeSpawnCase smoke_spawn_cases[] = {
    {"large default",
     {smoke_spawn_emitter, 0},
     3u,
     {smoke_spawn_origin, 0},
     0,
     0u,
     0u,
     939528448u,
     0u,
     3u,
     {939528448u, 939528448u},
     {939528528u, 0u},
     {939528568u, 0u},
     {0u, 0u},
     {-2147483640, 74565, 2147483633},
     1u,
     {smoke_spawn_frames, 0},
     {smoke_spawn_frames, 4},
     {smoke_spawn_frames, 8},
     18u,
     12u,
     22u,
     {smoke_spawn_game, 0},
     {smoke_spawn_nodes, 40},
     0,
     53,
     0,
     3},
    {"small clamped",
     {smoke_spawn_emitter, 0},
     8u,
     {smoke_spawn_origin, 0},
     11,
     128u,
     0u,
     939528448u,
     1u,
     3u,
     {939528488u, 939528488u},
     {939528448u, 939528448u},
     {939528568u, 0u},
     {0u, 0u},
     {-2147483640, 74565, 2147483633},
     12345u,
     {smoke_spawn_frames, 0},
     {smoke_spawn_frames, 4},
     {smoke_spawn_frames, 8},
     18u,
     12u,
     22u,
     {smoke_spawn_game, 0},
     {smoke_spawn_nodes, 80},
     53,
     41,
     3,
     2},
    {"steam overrides smoke",
     {smoke_spawn_emitter, 0},
     1u,
     {smoke_spawn_origin, 0},
     4,
     2u,
     129u,
     939528448u,
     0u,
     3u,
     {939528448u, 939528448u},
     {939528528u, 0u},
     {939528568u, 0u},
     {0u, 0u},
     {-2147483640, 74565, 2147483633},
     123456789u,
     {smoke_spawn_frames, 0},
     {smoke_spawn_frames, 4},
     {smoke_spawn_frames, 8},
     18u,
     12u,
     22u,
     {smoke_spawn_game, 0},
     {smoke_spawn_nodes, 40},
     94,
     24,
     5,
     1},
    {"empty sequence",
     {smoke_spawn_emitter, 0},
     1u,
     {smoke_spawn_origin, 0},
     6,
     1u,
     1u,
     939528448u,
     0u,
     2u,
     {939528448u, 939528448u},
     {939528528u, 0u},
     {939528568u, 0u},
     {0u, 0u},
     {-2147483640, 74565, 2147483633},
     333u,
     {smoke_spawn_frames, 0},
     {smoke_spawn_frames, 4},
     {smoke_spawn_frames, 8},
     18u,
     12u,
     0u,
     {smoke_spawn_game, 0},
     {smoke_spawn_nodes, 40},
     118,
     24,
     6,
     1},
    {"unsigned count",
     {smoke_spawn_emitter, 0},
     1u,
     {smoke_spawn_origin, 0},
     9,
     0u,
     5u,
     939528448u,
     0u,
     3u,
     {939528448u, 939528448u},
     {939528528u, 0u},
     {939528568u, 0u},
     {0u, 0u},
     {-2147483640, 74565, 2147483633},
     9u,
     {smoke_spawn_frames, 0},
     {smoke_spawn_frames, 4},
     {smoke_spawn_frames, 8},
     18u,
     12u,
     65000u,
     {smoke_spawn_game, 0},
     {smoke_spawn_nodes, 40},
     142,
     22,
     7,
     1},
    {"full",
     {smoke_spawn_emitter, 0},
     3u,
     {smoke_spawn_origin, 0},
     0,
     1u,
     0u,
     939528448u,
     2u,
     2u,
     {939528488u, 939528528u},
     {939528528u, 939528448u},
     {939528448u, 939528488u},
     {0u, 0u},
     {-2147483640, 74565, 2147483633},
     0u,
     {smoke_spawn_frames, 0},
     {smoke_spawn_frames, 4},
     {smoke_spawn_frames, 8},
     18u,
     12u,
     23u,
     {smoke_spawn_game, 0},
     {smoke_spawn_nodes, 120},
     164,
     0,
     8,
     0},
    {"zero",
     {smoke_spawn_emitter, 0},
     0u,
     {smoke_spawn_origin, 0},
     5,
     1u,
     1u,
     939528448u,
     1u,
     2u,
     {939528488u, 939528488u},
     {939528448u, 939528448u},
     {939528568u, 0u},
     {0u, 0u},
     {-2147483640, 74565, 2147483633},
     4u,
     {smoke_spawn_frames, 0},
     {smoke_spawn_frames, 4},
     {smoke_spawn_frames, 8},
     18u,
     12u,
     20u,
     {smoke_spawn_game, 0},
     {smoke_spawn_nodes, 80},
     164,
     0,
     8,
     0},
    {"negative period",
     {smoke_spawn_emitter, 0},
     3u,
     {smoke_spawn_origin, 0},
     -13,
     0u,
     0u,
     939528448u,
     0u,
     3u,
     {939528448u, 939528448u},
     {939528528u, 0u},
     {939528568u, 0u},
     {0u, 0u},
     {-2147483640, 74565, 2147483633},
     536u,
     {smoke_spawn_frames, 0},
     {smoke_spawn_frames, 4},
     {smoke_spawn_frames, 8},
     4u,
     12u,
     22u,
     {smoke_spawn_game, 0},
     {smoke_spawn_nodes, 40},
     164,
     71,
     8,
     3},
    {"two frames",
     {smoke_spawn_emitter, 0},
     3u,
     {smoke_spawn_origin, 0},
     1,
     0u,
     0u,
     939528448u,
     0u,
     3u,
     {939528448u, 939528448u},
     {939528528u, 0u},
     {939528568u, 0u},
     {0u, 0u},
     {-2147483640, 74565, 2147483633},
     48888u,
     {smoke_spawn_frames, 0},
     {smoke_spawn_frames, 4},
     {smoke_spawn_frames, 8},
     2u,
     12u,
     22u,
     {smoke_spawn_game, 0},
     {smoke_spawn_nodes, 40},
     235,
     53,
     11,
     3},
    {"exact cap",
     {smoke_spawn_emitter, 0},
     3u,
     {smoke_spawn_origin, 0},
     2147483647,
     0u,
     0u,
     939528448u,
     0u,
     3u,
     {939528448u, 939528448u},
     {939528528u, 0u},
     {939528568u, 0u},
     {0u, 0u},
     {-2147483640, 74565, 2147483633},
     4294967294u,
     {smoke_spawn_frames, 0},
     {smoke_spawn_frames, 4},
     {smoke_spawn_frames, 8},
     33u,
     12u,
     22u,
     {smoke_spawn_game, 0},
     {smoke_spawn_nodes, 40},
     288,
     71,
     14,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SmokeSpawnChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SmokeSpawnChange smoke_spawn_changes[] = {
    {smoke_spawn_emitter, 12, 0x03}, {smoke_spawn_nodes, 0, 0x28},
    {smoke_spawn_nodes, 4, 0x78},    {smoke_spawn_nodes, 45, 0x11},
    {smoke_spawn_nodes, 47, 0x38},   {smoke_spawn_nodes, 49, 0x08},
    {smoke_spawn_nodes, 52, 0x80},   {smoke_spawn_nodes, 53, 0x45},
    {smoke_spawn_nodes, 54, 0x23},   {smoke_spawn_nodes, 55, 0x01},
    {smoke_spawn_nodes, 57, 0xf1},   {smoke_spawn_nodes, 58, 0xff},
    {smoke_spawn_nodes, 59, 0xff},   {smoke_spawn_nodes, 60, 0x7f},
    {smoke_spawn_nodes, 61, 0x08},   {smoke_spawn_nodes, 65, 0x02},
    {smoke_spawn_nodes, 69, 0x08},   {smoke_spawn_nodes, 84, 0x28},
    {smoke_spawn_nodes, 85, 0x11},   {smoke_spawn_nodes, 87, 0x38},
    {smoke_spawn_nodes, 89, 0x08},   {smoke_spawn_nodes, 92, 0x80},
    {smoke_spawn_nodes, 93, 0x45},   {smoke_spawn_nodes, 94, 0x23},
    {smoke_spawn_nodes, 95, 0x01},   {smoke_spawn_nodes, 97, 0xf1},
    {smoke_spawn_nodes, 98, 0xff},   {smoke_spawn_nodes, 99, 0xff},
    {smoke_spawn_nodes, 100, 0x7f},  {smoke_spawn_nodes, 101, 0x08},
    {smoke_spawn_nodes, 105, 0x0a},  {smoke_spawn_nodes, 109, 0x08},
    {smoke_spawn_nodes, 121, 0x11},  {smoke_spawn_nodes, 123, 0x38},
    {smoke_spawn_nodes, 124, 0x50},  {smoke_spawn_nodes, 125, 0x11},
    {smoke_spawn_nodes, 127, 0x38},  {smoke_spawn_nodes, 129, 0x08},
    {smoke_spawn_nodes, 132, 0x80},  {smoke_spawn_nodes, 133, 0x45},
    {smoke_spawn_nodes, 134, 0x23},  {smoke_spawn_nodes, 135, 0x01},
    {smoke_spawn_nodes, 137, 0xf1},  {smoke_spawn_nodes, 138, 0xff},
    {smoke_spawn_nodes, 139, 0xff},  {smoke_spawn_nodes, 140, 0x7f},
    {smoke_spawn_nodes, 141, 0x08},  {smoke_spawn_nodes, 145, 0x04},
    {smoke_spawn_nodes, 149, 0x08},  {smoke_spawn_stream, 20, 0x3a},
    {smoke_spawn_stream, 21, 0x87},  {smoke_spawn_stream, 22, 0xbe},
    {smoke_spawn_stream, 23, 0x18},  {smoke_spawn_emitter, 12, 0x03},
    {smoke_spawn_nodes, 4, 0x78},    {smoke_spawn_nodes, 40, 0x50},
    {smoke_spawn_nodes, 84, 0x28},   {smoke_spawn_nodes, 85, 0x11},
    {smoke_spawn_nodes, 87, 0x38},   {smoke_spawn_nodes, 88, 0x80},
    {smoke_spawn_nodes, 89, 0x08},   {smoke_spawn_nodes, 92, 0x80},
    {smoke_spawn_nodes, 93, 0x45},   {smoke_spawn_nodes, 94, 0x23},
    {smoke_spawn_nodes, 95, 0x01},   {smoke_spawn_nodes, 97, 0xf1},
    {smoke_spawn_nodes, 98, 0xff},   {smoke_spawn_nodes, 99, 0xff},
    {smoke_spawn_nodes, 100, 0x7f},  {smoke_spawn_nodes, 101, 0x0b},
    {smoke_spawn_nodes, 105, 0x04},  {smoke_spawn_nodes, 109, 0x0b},
    {smoke_spawn_nodes, 121, 0x11},  {smoke_spawn_nodes, 123, 0x38},
    {smoke_spawn_nodes, 124, 0x50},  {smoke_spawn_nodes, 125, 0x11},
    {smoke_spawn_nodes, 127, 0x38},  {smoke_spawn_nodes, 128, 0x80},
    {smoke_spawn_nodes, 129, 0x08},  {smoke_spawn_nodes, 132, 0x80},
    {smoke_spawn_nodes, 133, 0x45},  {smoke_spawn_nodes, 134, 0x23},
    {smoke_spawn_nodes, 135, 0x01},  {smoke_spawn_nodes, 137, 0xf1},
    {smoke_spawn_nodes, 138, 0xff},  {smoke_spawn_nodes, 139, 0xff},
    {smoke_spawn_nodes, 140, 0x7f},  {smoke_spawn_nodes, 141, 0x0b},
    {smoke_spawn_nodes, 145, 0x07},  {smoke_spawn_nodes, 149, 0x0b},
    {smoke_spawn_stream, 20, 0x7b},  {smoke_spawn_stream, 21, 0x68},
    {smoke_spawn_stream, 22, 0xdc},  {smoke_spawn_stream, 23, 0x4a},
    {smoke_spawn_emitter, 12, 0x01}, {smoke_spawn_nodes, 0, 0x28},
    {smoke_spawn_nodes, 4, 0x28},    {smoke_spawn_nodes, 40, 0x00},
    {smoke_spawn_nodes, 45, 0x11},   {smoke_spawn_nodes, 47, 0x38},
    {smoke_spawn_nodes, 48, 0x02},   {smoke_spawn_nodes, 49, 0x08},
    {smoke_spawn_nodes, 52, 0x80},   {smoke_spawn_nodes, 53, 0x45},
    {smoke_spawn_nodes, 54, 0x23},   {smoke_spawn_nodes, 55, 0x01},
    {smoke_spawn_nodes, 57, 0xf1},   {smoke_spawn_nodes, 58, 0xff},
    {smoke_spawn_nodes, 59, 0xff},   {smoke_spawn_nodes, 60, 0x7f},
    {smoke_spawn_nodes, 61, 0x04},   {smoke_spawn_nodes, 65, 0x09},
    {smoke_spawn_nodes, 69, 0x04},   {smoke_spawn_nodes, 77, 0x81},
    {smoke_spawn_stream, 20, 0x84},  {smoke_spawn_stream, 21, 0xcb},
    {smoke_spawn_stream, 22, 0xcb},  {smoke_spawn_stream, 23, 0xb3},
    {smoke_spawn_emitter, 12, 0x01}, {smoke_spawn_nodes, 0, 0x28},
    {smoke_spawn_nodes, 4, 0x28},    {smoke_spawn_nodes, 40, 0x00},
    {smoke_spawn_nodes, 45, 0x11},   {smoke_spawn_nodes, 47, 0x38},
    {smoke_spawn_nodes, 48, 0x01},   {smoke_spawn_nodes, 49, 0x08},
    {smoke_spawn_nodes, 52, 0x80},   {smoke_spawn_nodes, 53, 0x45},
    {smoke_spawn_nodes, 54, 0x23},   {smoke_spawn_nodes, 55, 0x01},
    {smoke_spawn_nodes, 57, 0xf1},   {smoke_spawn_nodes, 58, 0xff},
    {smoke_spawn_nodes, 59, 0xff},   {smoke_spawn_nodes, 60, 0x7f},
    {smoke_spawn_nodes, 61, 0x06},   {smoke_spawn_nodes, 65, 0x02},
    {smoke_spawn_nodes, 69, 0x06},   {smoke_spawn_nodes, 77, 0x01},
    {smoke_spawn_stream, 20, 0xdc},  {smoke_spawn_stream, 21, 0x0e},
    {smoke_spawn_stream, 22, 0x66},  {smoke_spawn_stream, 23, 0x04},
    {smoke_spawn_emitter, 12, 0x01}, {smoke_spawn_nodes, 0, 0x28},
    {smoke_spawn_nodes, 4, 0x28},    {smoke_spawn_nodes, 40, 0x00},
    {smoke_spawn_nodes, 45, 0x11},   {smoke_spawn_nodes, 47, 0x38},
    {smoke_spawn_nodes, 49, 0x08},   {smoke_spawn_nodes, 52, 0x80},
    {smoke_spawn_nodes, 53, 0x45},   {smoke_spawn_nodes, 54, 0x23},
    {smoke_spawn_nodes, 55, 0x01},   {smoke_spawn_nodes, 57, 0xf1},
    {smoke_spawn_nodes, 58, 0xff},   {smoke_spawn_nodes, 59, 0xff},
    {smoke_spawn_nodes, 60, 0x7f},   {smoke_spawn_nodes, 61, 0x09},
    {smoke_spawn_nodes, 65, 0x88},   {smoke_spawn_nodes, 69, 0x09},
    {smoke_spawn_nodes, 77, 0x05},   {smoke_spawn_stream, 20, 0xa8},
    {smoke_spawn_stream, 21, 0x02},  {smoke_spawn_stream, 22, 0x44},
    {smoke_spawn_emitter, 12, 0x03}, {smoke_spawn_nodes, 0, 0x28},
    {smoke_spawn_nodes, 4, 0x78},    {smoke_spawn_nodes, 45, 0x11},
    {smoke_spawn_nodes, 47, 0x38},   {smoke_spawn_nodes, 49, 0x08},
    {smoke_spawn_nodes, 52, 0x80},   {smoke_spawn_nodes, 53, 0x45},
    {smoke_spawn_nodes, 54, 0x23},   {smoke_spawn_nodes, 55, 0x01},
    {smoke_spawn_nodes, 57, 0xf1},   {smoke_spawn_nodes, 58, 0xff},
    {smoke_spawn_nodes, 59, 0xff},   {smoke_spawn_nodes, 60, 0x7f},
    {smoke_spawn_nodes, 61, 0xf3},   {smoke_spawn_nodes, 62, 0xff},
    {smoke_spawn_nodes, 63, 0xff},   {smoke_spawn_nodes, 64, 0xff},
    {smoke_spawn_nodes, 65, 0x02},   {smoke_spawn_nodes, 69, 0xf3},
    {smoke_spawn_nodes, 70, 0xff},   {smoke_spawn_nodes, 71, 0xff},
    {smoke_spawn_nodes, 72, 0xff},   {smoke_spawn_nodes, 84, 0x28},
    {smoke_spawn_nodes, 85, 0x11},   {smoke_spawn_nodes, 87, 0x38},
    {smoke_spawn_nodes, 89, 0x08},   {smoke_spawn_nodes, 92, 0x80},
    {smoke_spawn_nodes, 93, 0x45},   {smoke_spawn_nodes, 94, 0x23},
    {smoke_spawn_nodes, 95, 0x01},   {smoke_spawn_nodes, 97, 0xf1},
    {smoke_spawn_nodes, 98, 0xff},   {smoke_spawn_nodes, 99, 0xff},
    {smoke_spawn_nodes, 100, 0x7f},  {smoke_spawn_nodes, 101, 0xf3},
    {smoke_spawn_nodes, 102, 0xff},  {smoke_spawn_nodes, 103, 0xff},
    {smoke_spawn_nodes, 104, 0xff},  {smoke_spawn_nodes, 105, 0x02},
    {smoke_spawn_nodes, 109, 0xf3},  {smoke_spawn_nodes, 110, 0xff},
    {smoke_spawn_nodes, 111, 0xff},  {smoke_spawn_nodes, 112, 0xff},
    {smoke_spawn_nodes, 121, 0x11},  {smoke_spawn_nodes, 123, 0x38},
    {smoke_spawn_nodes, 124, 0x50},  {smoke_spawn_nodes, 125, 0x11},
    {smoke_spawn_nodes, 127, 0x38},  {smoke_spawn_nodes, 129, 0x08},
    {smoke_spawn_nodes, 132, 0x80},  {smoke_spawn_nodes, 133, 0x45},
    {smoke_spawn_nodes, 134, 0x23},  {smoke_spawn_nodes, 135, 0x01},
    {smoke_spawn_nodes, 137, 0xf1},  {smoke_spawn_nodes, 138, 0xff},
    {smoke_spawn_nodes, 139, 0xff},  {smoke_spawn_nodes, 140, 0x7f},
    {smoke_spawn_nodes, 141, 0xf3},  {smoke_spawn_nodes, 142, 0xff},
    {smoke_spawn_nodes, 143, 0xff},  {smoke_spawn_nodes, 144, 0xff},
    {smoke_spawn_nodes, 145, 0x02},  {smoke_spawn_nodes, 149, 0xf3},
    {smoke_spawn_nodes, 150, 0xff},  {smoke_spawn_nodes, 151, 0xff},
    {smoke_spawn_nodes, 152, 0xff},  {smoke_spawn_stream, 20, 0xcd},
    {smoke_spawn_stream, 21, 0x42},  {smoke_spawn_stream, 22, 0x12},
    {smoke_spawn_stream, 23, 0xee},  {smoke_spawn_emitter, 12, 0x03},
    {smoke_spawn_nodes, 0, 0x28},    {smoke_spawn_nodes, 4, 0x78},
    {smoke_spawn_nodes, 45, 0x11},   {smoke_spawn_nodes, 47, 0x38},
    {smoke_spawn_nodes, 49, 0x08},   {smoke_spawn_nodes, 52, 0x80},
    {smoke_spawn_nodes, 53, 0x45},   {smoke_spawn_nodes, 54, 0x23},
    {smoke_spawn_nodes, 55, 0x01},   {smoke_spawn_nodes, 57, 0xf1},
    {smoke_spawn_nodes, 58, 0xff},   {smoke_spawn_nodes, 59, 0xff},
    {smoke_spawn_nodes, 60, 0x7f},   {smoke_spawn_nodes, 61, 0x01},
    {smoke_spawn_nodes, 65, 0x02},   {smoke_spawn_nodes, 69, 0x01},
    {smoke_spawn_nodes, 84, 0x28},   {smoke_spawn_nodes, 85, 0x11},
    {smoke_spawn_nodes, 87, 0x38},   {smoke_spawn_nodes, 89, 0x08},
    {smoke_spawn_nodes, 92, 0x80},   {smoke_spawn_nodes, 93, 0x45},
    {smoke_spawn_nodes, 94, 0x23},   {smoke_spawn_nodes, 95, 0x01},
    {smoke_spawn_nodes, 97, 0xf1},   {smoke_spawn_nodes, 98, 0xff},
    {smoke_spawn_nodes, 99, 0xff},   {smoke_spawn_nodes, 100, 0x7f},
    {smoke_spawn_nodes, 101, 0x01},  {smoke_spawn_nodes, 105, 0x02},
    {smoke_spawn_nodes, 109, 0x01},  {smoke_spawn_nodes, 121, 0x11},
    {smoke_spawn_nodes, 123, 0x38},  {smoke_spawn_nodes, 124, 0x50},
    {smoke_spawn_nodes, 125, 0x11},  {smoke_spawn_nodes, 127, 0x38},
    {smoke_spawn_nodes, 129, 0x08},  {smoke_spawn_nodes, 132, 0x80},
    {smoke_spawn_nodes, 133, 0x45},  {smoke_spawn_nodes, 134, 0x23},
    {smoke_spawn_nodes, 135, 0x01},  {smoke_spawn_nodes, 137, 0xf1},
    {smoke_spawn_nodes, 138, 0xff},  {smoke_spawn_nodes, 139, 0xff},
    {smoke_spawn_nodes, 140, 0x7f},  {smoke_spawn_nodes, 141, 0x01},
    {smoke_spawn_nodes, 145, 0x02},  {smoke_spawn_nodes, 149, 0x01},
    {smoke_spawn_stream, 20, 0x2d},  {smoke_spawn_stream, 21, 0xd7},
    {smoke_spawn_stream, 22, 0x74},  {smoke_spawn_stream, 23, 0xfd},
    {smoke_spawn_emitter, 12, 0x03}, {smoke_spawn_nodes, 0, 0x28},
    {smoke_spawn_nodes, 4, 0x78},    {smoke_spawn_nodes, 45, 0x11},
    {smoke_spawn_nodes, 47, 0x38},   {smoke_spawn_nodes, 49, 0x08},
    {smoke_spawn_nodes, 52, 0x80},   {smoke_spawn_nodes, 53, 0x45},
    {smoke_spawn_nodes, 54, 0x23},   {smoke_spawn_nodes, 55, 0x01},
    {smoke_spawn_nodes, 57, 0xf1},   {smoke_spawn_nodes, 58, 0xff},
    {smoke_spawn_nodes, 59, 0xff},   {smoke_spawn_nodes, 60, 0x7f},
    {smoke_spawn_nodes, 61, 0xff},   {smoke_spawn_nodes, 62, 0xff},
    {smoke_spawn_nodes, 63, 0xff},   {smoke_spawn_nodes, 64, 0x7f},
    {smoke_spawn_nodes, 65, 0x02},   {smoke_spawn_nodes, 69, 0xff},
    {smoke_spawn_nodes, 70, 0xff},   {smoke_spawn_nodes, 71, 0xff},
    {smoke_spawn_nodes, 72, 0x7f},   {smoke_spawn_nodes, 84, 0x28},
    {smoke_spawn_nodes, 85, 0x11},   {smoke_spawn_nodes, 87, 0x38},
    {smoke_spawn_nodes, 89, 0x08},   {smoke_spawn_nodes, 92, 0x80},
    {smoke_spawn_nodes, 93, 0x45},   {smoke_spawn_nodes, 94, 0x23},
    {smoke_spawn_nodes, 95, 0x01},   {smoke_spawn_nodes, 97, 0xf1},
    {smoke_spawn_nodes, 98, 0xff},   {smoke_spawn_nodes, 99, 0xff},
    {smoke_spawn_nodes, 100, 0x7f},  {smoke_spawn_nodes, 101, 0xff},
    {smoke_spawn_nodes, 102, 0xff},  {smoke_spawn_nodes, 103, 0xff},
    {smoke_spawn_nodes, 104, 0x7f},  {smoke_spawn_nodes, 105, 0x13},
    {smoke_spawn_nodes, 109, 0xff},  {smoke_spawn_nodes, 110, 0xff},
    {smoke_spawn_nodes, 111, 0xff},  {smoke_spawn_nodes, 112, 0x7f},
    {smoke_spawn_nodes, 121, 0x11},  {smoke_spawn_nodes, 123, 0x38},
    {smoke_spawn_nodes, 124, 0x50},  {smoke_spawn_nodes, 125, 0x11},
    {smoke_spawn_nodes, 127, 0x38},  {smoke_spawn_nodes, 129, 0x08},
    {smoke_spawn_nodes, 132, 0x80},  {smoke_spawn_nodes, 133, 0x45},
    {smoke_spawn_nodes, 134, 0x23},  {smoke_spawn_nodes, 135, 0x01},
    {smoke_spawn_nodes, 137, 0xf1},  {smoke_spawn_nodes, 138, 0xff},
    {smoke_spawn_nodes, 139, 0xff},  {smoke_spawn_nodes, 140, 0x7f},
    {smoke_spawn_nodes, 141, 0xff},  {smoke_spawn_nodes, 142, 0xff},
    {smoke_spawn_nodes, 143, 0xff},  {smoke_spawn_nodes, 144, 0x7f},
    {smoke_spawn_nodes, 145, 0x12},  {smoke_spawn_nodes, 149, 0xff},
    {smoke_spawn_nodes, 150, 0xff},  {smoke_spawn_nodes, 151, 0xff},
    {smoke_spawn_nodes, 152, 0x7f},  {smoke_spawn_stream, 20, 0x8b},
    {smoke_spawn_stream, 21, 0x03},  {smoke_spawn_stream, 22, 0x66},
    {smoke_spawn_stream, 23, 0x47},
};

enum SmokeSpawnCalled : uint8_t { smoke_spawn_calls_stream };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SmokeSpawnCall {
    SmokeSpawnCalled called{};
    uint8_t argument_count{};
    SmokeSpawnRef arguments[1]{};
    SmokeSpawnRef result{};
};

inline constexpr SmokeSpawnCall smoke_spawn_calls[] = {
    {smoke_spawn_calls_stream, 0, {}, {smoke_spawn_stream, 0}},
    {smoke_spawn_calls_stream, 0, {}, {smoke_spawn_stream, 0}},
    {smoke_spawn_calls_stream, 0, {}, {smoke_spawn_stream, 0}},
    {smoke_spawn_calls_stream, 0, {}, {smoke_spawn_stream, 0}},
    {smoke_spawn_calls_stream, 0, {}, {smoke_spawn_stream, 0}},
    {smoke_spawn_calls_stream, 0, {}, {smoke_spawn_stream, 0}},
    {smoke_spawn_calls_stream, 0, {}, {smoke_spawn_stream, 0}},
    {smoke_spawn_calls_stream, 0, {}, {smoke_spawn_stream, 0}},
    {smoke_spawn_calls_stream, 0, {}, {smoke_spawn_stream, 0}},
    {smoke_spawn_calls_stream, 0, {}, {smoke_spawn_stream, 0}},
    {smoke_spawn_calls_stream, 0, {}, {smoke_spawn_stream, 0}},
    {smoke_spawn_calls_stream, 0, {}, {smoke_spawn_stream, 0}},
    {smoke_spawn_calls_stream, 0, {}, {smoke_spawn_stream, 0}},
    {smoke_spawn_calls_stream, 0, {}, {smoke_spawn_stream, 0}},
    {smoke_spawn_calls_stream, 0, {}, {smoke_spawn_stream, 0}},
    {smoke_spawn_calls_stream, 0, {}, {smoke_spawn_stream, 0}},
    {smoke_spawn_calls_stream, 0, {}, {smoke_spawn_stream, 0}},
};
// End of reference cases wmtwnppnmj.

/// Model heads occupy the low slots, including when a second block is attached.
void check_build_particle_blocks() {
    constexpr oa_ref32 heads = 11;
    constexpr size_t block = 8192 / sizeof(fx::EnergyNode);
    std::array<fx::EnergyNode, 2 * block> nodes{};
    fx::ParticleStore<fx::EnergyParticle, fx::EnergyNode> pool{nodes};
    OA_CHECK(pool.refill(heads));
    OA_CHECK(pool.used == block);
    OA_CHECK(pool.free_head == heads + block);
    OA_CHECK(nodes.front().next == 0);
    nodes.back().previous = heads;
    pool.free_head = 0;
    OA_CHECK(pool.refill(heads));
    OA_CHECK(pool.used == nodes.size());
    OA_CHECK(pool.free_head == heads + nodes.size());
    OA_CHECK(nodes[block].next == 0);
    OA_CHECK(nodes[block - 1].next == heads + block - 1);
    OA_CHECK(nodes.back().previous == heads);
    OA_CHECK(nodes.back().next == heads + nodes.size() - 1);
    OA_CHECK(!pool.refill(heads));
}

void check_batches() {
    for (const auto& c : circle_emit_cases) {
        check_batch<fx::CircleParticle>(
            c,
            circle_emit_changes,
            [&](auto& list, auto& store, uint32_t& seed, map::CellPoint point) {
                const auto bytes = c.pictures_last.offset - c.pictures_first.offset;
                const auto count = static_cast<size_t>(bytes) / sizeof(oa_ref32);
                fx::render_emit_circle(
                    list,
                    store,
                    seed,
                    c.request,
                    point,
                    c.life,
                    c.speed,
                    std::span(c.pictures_values).first(count)
                );
                check_stream(c, circle_emit_calls, circle_emit_stream, seed);
            }
        );
    }

    for (const auto& c : smoke_spawn_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->fx_bigsmoke = 1;
        game->fx_smoke = 2;
        game->fx_steam = 3;
        std::array<oa::formats::gaf::Sequence, 3> pictures{};
        pictures[0].frames.resize(c.frames_large);
        pictures[1].frames.resize(c.frames_normal);
        pictures[2].frames.resize(c.frames_steam);
        check_batch<fx::SmokePuff>(
            c, smoke_spawn_changes, [&](auto& list, auto& store, uint32_t& seed, auto point) {
                fx::render_spawn_smoke(
                    list, store, *game, pictures, seed, c.count, point, c.period, c.kind, c.steam
                );
                check_stream(c, smoke_spawn_calls, smoke_spawn_stream, seed);
            }
        );
    }
    for (const auto& c : wake_spawn_cases) {
        check_batch<map::WaterDroplet, map::SprayNode>(
            c,
            wake_spawn_changes,
            [&](auto& list, auto& store, uint32_t& seed, map::CellPoint point) {
                fx::render_spawn_nodes_along_segment(
                    list, store, seed, c.count, point, particle_point(c.target_point), c.period
                );
                check_stream(c, wake_spawn_calls, wake_spawn_stream, seed);
            }
        );
    }
    for (const auto& c : splice_cases) {
        check_batch<fx::FlameParticle>(
            c, splice_changes, [&](auto& list, auto& store, uint32_t&, map::CellPoint point) {
                fx::FlameEmitter emitter{list, c.emitter_kind};
                fx::render_splice_particle_records(
                    emitter, store, c.request, point, particle_point(c.speed_point), c.ticks
                );
                list = emitter.list;
            }
        );
    }
    for (const auto& c : splash_cases) {
        check_batch<fx::SplashParticle>(
            c, splash_changes, [&](auto& list, auto& store, uint32_t&, map::CellPoint point) {
                fx::render_drop_oldest_particles(list, store, c.request, point, c.colour);
            }
        );
    }
    for (const auto& c : heading_cases)
        check_spray_batch(c, heading_changes, heading_calls, heading_stream);
    for (const auto& c : scaled_cases)
        check_spray_batch(c, scaled_changes, scaled_calls, scaled_stream);
    for (const auto& c : variant_cases) {
        check_batch<fx::DamageFlame>(
            c, variant_changes, [&](auto& list, auto& store, uint32_t& seed, map::CellPoint point) {
                std::array<oa::formats::gaf::Sequence, 3> sequences{};
                const uint16_t* meta[] = {c.anims_meta0, c.anims_meta1, c.anims_meta2};
                const uint16_t ticks[] = {c.anims_ticks0, c.anims_ticks1, c.anims_ticks2};
                for (unsigned i = 0; i < 3; ++i) {
                    sequences[i].repeat_flags = meta[i][1];
                    sequences[i].frames.resize(meta[i][0]);
                    sequences[i].frames[0].duration = ticks[i];
                }
                KingdomsDamageFlame entries[6]{};
                for (unsigned i = 0; i < 6; ++i)
                    entries[i].sequence = 1 + (c.pools_tokens[i] - c.pools_tokens[2]) / 48;
                fx::DamageFlamePools pools{};
                pools.entries = entries;
                pools.sequences = sequences;
                pools.pools[0] = {
                    static_cast<int32_t>(c.size0), 1 + static_cast<uint32_t>(c.pool0.offset) / 4
                };
                pools.pools[1] = {
                    static_cast<int32_t>(c.size1), 1 + static_cast<uint32_t>(c.pool1.offset) / 4
                };
                pools.pools[2] = {
                    static_cast<int32_t>(c.size2), 1 + static_cast<uint32_t>(c.pool2.offset) / 4
                };
                fx::render_spawn_spray_variants(
                    list, store, seed, c.request, point, c.variant, pools
                );
                check_stream(c, variant_calls, variant_stream, seed);
            }
        );
    }
}

void check_emitter_lifetime() {
    for (const auto& c : make_spray_cases) {
        fx::SprayEmitter expected{};
        expected.list.sentinel = 0;
        fx::ParticleNode<fx::SprayParticle> sentinel{};
        uint32_t copied[3]{};
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = make_spray_changes[c.first_change + i];
            if (change.buffer == make_spray_emitter)
                write_byte(expected, change.offset, change.value);
            else if (change.buffer == make_spray_nodes)
                write_byte(sentinel, change.offset, change.value);
            else {
                OA_CHECK(change.buffer == make_spray_copy);
                write_byte(copied, change.offset, change.value);
            }
        }
        fx::ParticleNode<fx::SprayParticle> nodes[4]{};
        fx::ParticleVertex vertices[3]{};
        uint32_t colours[3]{};
        fx::SprayStore store{{nodes}, vertices, colours};
        fx::SprayEmitter emitter{};
        emitter.list.sentinel = 0;
        emitter.list.count = 1;
        emitter.cap_high = 255;
        store.drops.free_head = 1;
        auto& result = emitter.construct(store, c.cap, std::span(c.colours_values).first(c.size));
        OA_CHECK(&result == &emitter && c.result.buffer == c.emitter_ref.buffer);
        OA_CHECK(store.drops.free_head == 0);
        OA_CHECK(expected.list.calls != 0);
        OA_CHECK(emitter.list.sentinel == 1 && expected.list.sentinel == c.vertices_tokens[0]);
        OA_CHECK(nodes[0].next == 1 && sentinel.next == c.vertices_tokens[0]);
        OA_CHECK(nodes[0].previous == 1 && sentinel.previous == c.vertices_tokens[0]);
        OA_CHECK(
            emitter.list.count == expected.list.count && emitter.list.cap == expected.list.cap
        );
        OA_CHECK(emitter.cap_high == expected.cap_high);
        OA_CHECK(emitter.vertex_begin == (expected.vertex_begin ? 1u : 0u));
        OA_CHECK(emitter.vertex_end == emitter.vertex_begin);
        OA_CHECK(expected.vertex_end == expected.vertex_begin);
        OA_CHECK(
            emitter.vertex_limit - emitter.vertex_begin ==
            expected.vertex_limit - expected.vertex_begin
        );
        OA_CHECK(emitter.palette == 1 && expected.palette == c.vertices_tokens[2]);
        OA_CHECK(emitter.colour_count == expected.colour_count);
        OA_CHECK(std::memcmp(colours, copied, sizeof colours) == 0);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = make_spray_calls[c.first_call + i];
            if (call.called == make_spray_calls_release)
                OA_CHECK(call.arguments[0].offset == 0);
            else if (call.result.buffer == make_spray_vertices)
                OA_CHECK(call.arguments[0].offset == emitter.vertex_limit - emitter.vertex_begin);
            else {
                OA_CHECK(call.result.buffer == make_spray_copy);
                OA_CHECK(call.arguments[0].offset == emitter.colour_count * 4);
            }
        }
    }

    for (const auto& c : release_spray_cases) {
        auto expected_nodes = initial_nodes<fx::SprayParticle>(c);
        auto nodes = expected_nodes;
        resolve_links(nodes, c.emitter_base);
        fx::ParticleVertex vertices[3]{};
        uint32_t colours[3]{};
        fx::SprayStore store{{nodes}, vertices, colours};
        fx::SprayEmitter emitter{};
        emitter.list.cap = c.emitter_cap;
        emitter.list.count = c.emitter_live;
        emitter.vertex_begin = 1;
        emitter.vertex_end = 33;
        emitter.vertex_limit = 97;
        emitter.colour_count = c.emitter_size;
        emitter.palette = 1;
        auto expected = emitter;
        expected.list.sentinel = c.emitter_base;
        expected.vertex_begin = c.emitter_buffers[0];
        expected.vertex_end = c.emitter_buffers[1];
        expected.vertex_limit = c.emitter_buffers[2];
        expected.palette = c.emitter_buffers[3];
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = release_spray_changes[c.first_change + i];
            if (change.buffer == release_spray_emitter)
                write_byte(expected, change.offset, change.value);
            else {
                OA_CHECK(change.buffer == release_spray_nodes);
                write_byte(expected_nodes, change.offset, change.value);
            }
        }
        resolve_links(expected_nodes, c.emitter_base);
        emitter.destroy(store);
        OA_CHECK(store.drops.free_head == 1);
        OA_CHECK(std::memcmp(&nodes, &expected_nodes, sizeof(nodes)) == 0);
        OA_CHECK(emitter.list.sentinel == expected.list.sentinel);
        OA_CHECK(emitter.list.count == expected.list.count);
        OA_CHECK(emitter.vertex_begin == expected.vertex_begin);
        OA_CHECK(emitter.vertex_end == expected.vertex_end);
        OA_CHECK(emitter.vertex_limit == expected.vertex_limit);
        OA_CHECK(emitter.colour_count == expected.colour_count);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = release_spray_calls[c.first_call + i];
            OA_CHECK(call.called == release_spray_calls_release);
            if (call.arguments[0].buffer == release_spray_colours)
                OA_CHECK(store.colours.empty());
            else {
                OA_CHECK(call.arguments[0].buffer == release_spray_vertices);
                OA_CHECK(store.vertices.empty());
            }
        }
    }
}
#ifndef _WIN32
/// Checks that the owner gets a named failure before an invalid access.
template <class Operation>
void check_stop(std::string_view name, Operation operation) {
    int channel[2]{};
    if (pipe(channel) != 0) {
        OA_CHECK(false);
        return;
    }
    std::fflush(nullptr);
    const auto child = fork();
    if (child == 0) {
        close(channel[0]);
        if (dup2(channel[1], STDERR_FILENO) == -1)
            _exit(1);
        close(channel[1]);
        std::signal(SIGABRT, [](int) { _exit(77); });
        operation();
        _exit(1);
    }
    close(channel[1]);
    OA_CHECK(child > 0);
    if (child > 0) {
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 77);
        char text[128]{};
        OA_CHECK(read(channel[0], text, sizeof(text) - 1) > 0);
        OA_CHECK(std::string_view(text).find(name) != std::string_view::npos);
    }
    close(channel[0]);
}

void check_missing_storage_and_calls() {
    fx::ParticleNode<fx::SprayParticle> nodes[2]{};
    fx::ParticleVertex vertices[1]{};
    uint32_t palette[2]{};
    const uint32_t colours[] = {1, 2};
    fx::SprayEmitter emitter{};
    fx::SprayStore store{{nodes}, vertices, palette};
    check_stop("spray emitter store", [&] {
        store.drops.nodes = store.drops.nodes.first(1);
        emitter.construct(store, 1, colours);
    });
    check_stop("spray emitter store", [&] {
        store.vertices = {};
        emitter.construct(store, 1, colours);
    });
    check_stop("spray emitter store", [&] {
        store.colours = store.colours.first(1);
        emitter.construct(store, 1, colours);
    });
    emitter.construct(store, 1, colours);
    check_stop("spray colours", [&] {
        uint32_t seed{};
        store.colours = store.colours.first(1);
        fx::render_emit_on_random_heading(emitter, store, seed, 1, {});
    });
    check_stop("particle list", [&] {
        uint32_t seed{};
        store.drops.nodes = store.drops.nodes.first(1);
        fx::render_emit_on_random_heading(emitter, store, seed, 1, {});
    });
    check_stop("splash particle list", [] {
        fx::ParticleChain list{};
        fx::ParticleStore<fx::SplashParticle> spots{};
        fx::render_drop_oldest_particles(list, spots, 1, {}, 0);
    });
    check_stop("circle pictures", [] {
        fx::ParticleChain list{};
        list.cap = 1;
        fx::ParticleStore<fx::CircleParticle> circles{};
        uint32_t seed{};
        fx::render_emit_circle(list, circles, seed, 1, {}, 15, 65536, {});
    });
    check_stop("damage flame sequence", [] {
        fx::DamageFlame flame{};
        fx::render_init_spray_particle(flame, {}, 1, {});
    });
    auto game = std::make_unique<KingdomsGame>();
    view::SpriteHooks hooks{};
    fx::SmokePuff puff{};
    const auto draw = [&] { fx::render_draw_smoke_sprite(*game, {}, puff, hooks); };
    check_stop("sequence", draw);
    oa::formats::gaf::Sequence picture{};
    picture.frames.resize(1);
    hooks.context = &picture;
    hooks.sequence = [](void* context, oa_ref32) -> const oa::formats::gaf::Sequence& {
        return *static_cast<const oa::formats::gaf::Sequence*>(context);
    };
    check_stop("draw_scene_node", draw);
    puff.frame = 1;
    check_stop("particle frame\n", draw);
}
#endif

} // namespace

int main() {
    OA_CHECK(fx::not_implemented_render_effects_05().empty());
    check_particle_records();
    check_draw_and_fall();
    check_build_particle_blocks();
    check_batches();
    check_emitter_lifetime();
#ifndef _WIN32
    check_missing_storage_and_calls();
#endif
    return oa::test::check_exit_status();
}
