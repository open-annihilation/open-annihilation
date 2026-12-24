// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Saved mission rows, player scores, unit state and radar image row order.

#include "oa/kingdoms/data/persist.hpp"
#include "oa/kingdoms/sim/ai/squads.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms::data::persist;
namespace sb = oa::data::save_bank;

// Reference cases, generated: set xjrgtypsxk, 3 cases. Do not edit by hand.
enum ManaReadBuffer : int8_t {
    mana_read_bank,
    mana_read_table,
    mana_read_account,
    mana_read_blob,
    mana_read_label,
    mana_read_data,
    mana_read_unit
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ManaReadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ManaReadCase {
    ManaReadRef current{};
    ManaReadRef unit_ref{};
    ManaReadRef bank_ref{};
    uint32_t blob_size{};
    uint32_t blob_position{};
    uint8_t label_text[16]{};
    uint8_t data_bytes[48]{};
    uint16_t unit_slot{};
    uint32_t unit_mana{};
    /// Index into mana_read_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ManaReadCase mana_read_cases[] = {
    {{mana_read_unit, 216},
     {mana_read_unit, 0},
     {mana_read_bank, 0},
     5u,
     2u,
     {117u, 97u, 98u, 99u, 100u, 97u, 99u, 99u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u, 12u, 13u, 14u, 15u, 16u,
      17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u,
      33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u},
     43981u,
     1081106448u,
     0,
     5},
    {{mana_read_unit, 216},
     {mana_read_unit, 0},
     {mana_read_bank, 0},
     2u,
     1u,
     {117u, 48u, 48u, 48u, 51u, 97u, 99u, 99u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {255u, 254u, 253u, 252u, 251u, 250u, 249u, 248u, 247u, 246u, 245u, 244u,
      243u, 242u, 241u, 240u, 239u, 238u, 237u, 236u, 235u, 234u, 233u, 232u,
      231u, 230u, 229u, 228u, 227u, 226u, 225u, 224u, 223u, 222u, 221u, 220u,
      219u, 218u, 217u, 216u, 215u, 214u, 213u, 212u, 211u, 210u, 209u, 208u},
     3u,
     3316503103u,
     5,
     3},
    {{mana_read_unit, 216},
     {mana_read_unit, 0},
     {mana_read_bank, 0},
     0u,
     0u,
     {117u, 102u, 102u, 102u, 102u, 97u, 99u, 99u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {255u, 254u, 253u, 252u, 251u, 250u, 249u, 248u, 247u, 246u, 245u, 244u,
      243u, 242u, 241u, 240u, 239u, 238u, 237u, 236u, 235u, 234u, 233u, 232u,
      231u, 230u, 229u, 228u, 227u, 226u, 225u, 224u, 223u, 222u, 221u, 220u,
      219u, 218u, 217u, 216u, 215u, 214u, 213u, 212u, 211u, 210u, 209u, 208u},
     65535u,
     3316503103u,
     8,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ManaReadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ManaReadChange mana_read_changes[] = {
    {mana_read_blob, 12, 0x04},
    {mana_read_unit, 216, 0x01},
    {mana_read_unit, 217, 0x02},
    {mana_read_unit, 218, 0x03},
    {mana_read_unit, 219, 0x04},
    {mana_read_blob, 12, 0x02},
    {mana_read_unit, 216, 0xff},
    {mana_read_unit, 217, 0xfe},
};
// End of reference cases xjrgtypsxk.

// Reference cases, generated: set zrmpghygsn, 2 cases. Do not edit by hand.
enum ManaWriteBuffer : int8_t {
    mana_write_bank,
    mana_write_table,
    mana_write_account,
    mana_write_blob,
    mana_write_label,
    mana_write_data,
    mana_write_unit
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ManaWriteRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ManaWriteCase {
    ManaWriteRef current{};
    ManaWriteRef unit_ref{};
    ManaWriteRef bank_ref{};
    uint32_t blob_size{};
    uint32_t blob_position{};
    uint8_t label_text[16]{};
    uint8_t data_bytes[48]{};
    uint16_t unit_slot{};
    uint32_t unit_mana{};
    /// Index into mana_write_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ManaWriteCase mana_write_cases[] = {
    {{mana_write_unit, 216},
     {mana_write_unit, 0},
     {mana_write_bank, 0},
     5u,
     2u,
     {117u, 97u, 98u, 99u, 100u, 97u, 99u, 99u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u, 12u, 13u, 14u, 15u, 16u,
      17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u,
      33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u},
     43981u,
     1081106448u,
     0,
     5},
    {{mana_write_unit, 216},
     {mana_write_unit, 0},
     {mana_write_bank, 0},
     5u,
     2u,
     {117u, 48u, 48u, 48u, 51u, 97u, 99u, 99u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {255u, 254u, 253u, 252u, 251u, 250u, 249u, 248u, 247u, 246u, 245u, 244u,
      243u, 242u, 241u, 240u, 239u, 238u, 237u, 236u, 235u, 234u, 233u, 232u,
      231u, 230u, 229u, 228u, 227u, 226u, 225u, 224u, 223u, 222u, 221u, 220u,
      219u, 218u, 217u, 216u, 215u, 214u, 213u, 212u, 211u, 210u, 209u, 208u},
     3u,
     3316503103u,
     5,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ManaWriteChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ManaWriteChange mana_write_changes[] = {
    {mana_write_blob, 12, 0x04},
    {mana_write_data, 0, 0x10},
    {mana_write_data, 1, 0x60},
    {mana_write_data, 2, 0x70},
    {mana_write_data, 3, 0x40},
    {mana_write_blob, 12, 0x04},
    {mana_write_data, 0, 0x3f},
    {mana_write_data, 1, 0xd2},
    {mana_write_data, 2, 0xad},
    {mana_write_data, 3, 0xc5},
};
// End of reference cases zrmpghygsn.

// Reference cases, generated: set kjttpxgpkp, 3 cases. Do not edit by hand.
enum MotionReadBuffer : int8_t {
    motion_read_bank,
    motion_read_table,
    motion_read_account,
    motion_read_blob,
    motion_read_label,
    motion_read_data,
    motion_read_unit,
    motion_read_motion
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MotionReadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MotionReadCase {
    MotionReadRef motion_ref{};
    MotionReadRef unit_ref{};
    MotionReadRef bank_ref{};
    uint32_t blob_size{};
    uint32_t blob_position{};
    uint8_t label_text[16]{};
    uint8_t data_bytes[48]{};
    uint16_t unit_slot{};
    uint32_t unit_mana{};
    uint8_t motion_state[56]{};
    /// Index into motion_read_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr MotionReadCase motion_read_cases[] = {
    {{motion_read_motion, 0},
     {motion_read_unit, 0},
     {motion_read_bank, 0},
     45u,
     22u,
     {117u, 97u, 98u, 99u, 100u, 109u, 111u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u, 12u, 13u, 14u, 15u, 16u,
      17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u,
      33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u},
     43981u,
     1081106448u,
     {55u, 54u, 53u, 52u, 51u, 50u, 49u, 48u, 47u, 46u, 45u, 44u, 43u, 42u, 41u, 40u, 39u, 38u, 37u,
      36u, 35u, 34u, 33u, 32u, 31u, 30u, 29u, 28u, 27u, 26u, 25u, 24u, 23u, 22u, 21u, 20u, 19u, 18u,
      17u, 16u, 15u, 14u, 13u, 12u, 11u, 10u, 9u,  8u,  7u,  6u,  5u,  4u,  3u,  2u,  1u,  227u},
     0,
     44},
    {{motion_read_motion, 0},
     {motion_read_unit, 0},
     {motion_read_bank, 0},
     44u,
     22u,
     {117u, 48u, 48u, 48u, 51u, 109u, 111u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {255u, 254u, 253u, 252u, 251u, 250u, 249u, 248u, 247u, 246u, 245u, 244u,
      243u, 242u, 241u, 240u, 239u, 238u, 237u, 236u, 235u, 234u, 233u, 232u,
      231u, 230u, 229u, 228u, 227u, 226u, 225u, 224u, 223u, 222u, 221u, 220u,
      219u, 218u, 217u, 216u, 215u, 214u, 213u, 212u, 211u, 210u, 209u, 208u},
     3u,
     3316503103u,
     {255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u,
      255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u,
      255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u,
      255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u},
     44,
     44},
    {{motion_read_motion, 0},
     {motion_read_unit, 0},
     {motion_read_bank, 0},
     0u,
     0u,
     {117u, 102u, 102u, 102u, 102u, 109u, 111u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {255u, 254u, 253u, 252u, 251u, 250u, 249u, 248u, 247u, 246u, 245u, 244u,
      243u, 242u, 241u, 240u, 239u, 238u, 237u, 236u, 235u, 234u, 233u, 232u,
      231u, 230u, 229u, 228u, 227u, 226u, 225u, 224u, 223u, 222u, 221u, 220u,
      219u, 218u, 217u, 216u, 215u, 214u, 213u, 212u, 211u, 210u, 209u, 208u},
     65535u,
     3316503103u,
     {255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u,
      255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u,
      255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u,
      255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u},
     88,
     44},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MotionReadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MotionReadChange motion_read_changes[] = {
    {motion_read_blob, 12, 0x2c},   {motion_read_motion, 8, 0x01},  {motion_read_motion, 9, 0x02},
    {motion_read_motion, 10, 0x03}, {motion_read_motion, 11, 0x04}, {motion_read_motion, 12, 0x05},
    {motion_read_motion, 13, 0x06}, {motion_read_motion, 14, 0x07}, {motion_read_motion, 15, 0x08},
    {motion_read_motion, 16, 0x09}, {motion_read_motion, 17, 0x0a}, {motion_read_motion, 18, 0x0b},
    {motion_read_motion, 19, 0x0c}, {motion_read_motion, 20, 0x0d}, {motion_read_motion, 21, 0x0e},
    {motion_read_motion, 22, 0x0f}, {motion_read_motion, 23, 0x10}, {motion_read_motion, 24, 0x11},
    {motion_read_motion, 25, 0x12}, {motion_read_motion, 26, 0x13}, {motion_read_motion, 27, 0x14},
    {motion_read_motion, 28, 0x15}, {motion_read_motion, 29, 0x16}, {motion_read_motion, 30, 0x17},
    {motion_read_motion, 32, 0x19}, {motion_read_motion, 33, 0x1a}, {motion_read_motion, 34, 0x1b},
    {motion_read_motion, 35, 0x1c}, {motion_read_motion, 36, 0x1d}, {motion_read_motion, 37, 0x1e},
    {motion_read_motion, 38, 0x1f}, {motion_read_motion, 39, 0x20}, {motion_read_motion, 40, 0x21},
    {motion_read_motion, 41, 0x22}, {motion_read_motion, 42, 0x23}, {motion_read_motion, 43, 0x24},
    {motion_read_motion, 48, 0x25}, {motion_read_motion, 49, 0x26}, {motion_read_motion, 50, 0x27},
    {motion_read_motion, 51, 0x28}, {motion_read_motion, 52, 0x29}, {motion_read_motion, 53, 0x2a},
    {motion_read_motion, 54, 0x2b}, {motion_read_motion, 55, 0xec}, {motion_read_blob, 12, 0x2c},
    {motion_read_motion, 9, 0xfe},  {motion_read_motion, 10, 0xfd}, {motion_read_motion, 11, 0xfc},
    {motion_read_motion, 12, 0xfb}, {motion_read_motion, 13, 0xfa}, {motion_read_motion, 14, 0xf9},
    {motion_read_motion, 15, 0xf8}, {motion_read_motion, 16, 0xf7}, {motion_read_motion, 17, 0xf6},
    {motion_read_motion, 18, 0xf5}, {motion_read_motion, 19, 0xf4}, {motion_read_motion, 20, 0xf3},
    {motion_read_motion, 21, 0xf2}, {motion_read_motion, 22, 0xf1}, {motion_read_motion, 23, 0xf0},
    {motion_read_motion, 24, 0xef}, {motion_read_motion, 25, 0xee}, {motion_read_motion, 26, 0xed},
    {motion_read_motion, 27, 0xec}, {motion_read_motion, 28, 0xeb}, {motion_read_motion, 29, 0xea},
    {motion_read_motion, 30, 0xe9}, {motion_read_motion, 31, 0xe8}, {motion_read_motion, 32, 0xe7},
    {motion_read_motion, 33, 0xe6}, {motion_read_motion, 34, 0xe5}, {motion_read_motion, 35, 0xe4},
    {motion_read_motion, 36, 0xe3}, {motion_read_motion, 37, 0xe2}, {motion_read_motion, 38, 0xe1},
    {motion_read_motion, 39, 0xe0}, {motion_read_motion, 40, 0xdf}, {motion_read_motion, 41, 0xde},
    {motion_read_motion, 42, 0xdd}, {motion_read_motion, 43, 0xdc}, {motion_read_motion, 48, 0xdb},
    {motion_read_motion, 49, 0xda}, {motion_read_motion, 50, 0xd9}, {motion_read_motion, 51, 0xd8},
    {motion_read_motion, 52, 0xd7}, {motion_read_motion, 53, 0xd6}, {motion_read_motion, 54, 0xd5},
    {motion_read_motion, 55, 0xf4}, {motion_read_motion, 8, 0x00},  {motion_read_motion, 9, 0x00},
    {motion_read_motion, 10, 0x00}, {motion_read_motion, 11, 0x00}, {motion_read_motion, 12, 0x00},
    {motion_read_motion, 13, 0x00}, {motion_read_motion, 14, 0x00}, {motion_read_motion, 15, 0x00},
    {motion_read_motion, 16, 0x00}, {motion_read_motion, 17, 0x00}, {motion_read_motion, 18, 0x00},
    {motion_read_motion, 19, 0x00}, {motion_read_motion, 20, 0x00}, {motion_read_motion, 21, 0x00},
    {motion_read_motion, 22, 0x00}, {motion_read_motion, 23, 0x00}, {motion_read_motion, 24, 0x00},
    {motion_read_motion, 25, 0x00}, {motion_read_motion, 26, 0x00}, {motion_read_motion, 27, 0x00},
    {motion_read_motion, 28, 0x00}, {motion_read_motion, 29, 0x00}, {motion_read_motion, 30, 0x00},
    {motion_read_motion, 31, 0x00}, {motion_read_motion, 32, 0x00}, {motion_read_motion, 33, 0x00},
    {motion_read_motion, 34, 0x00}, {motion_read_motion, 35, 0x00}, {motion_read_motion, 36, 0x00},
    {motion_read_motion, 37, 0x00}, {motion_read_motion, 38, 0x00}, {motion_read_motion, 39, 0x00},
    {motion_read_motion, 40, 0x00}, {motion_read_motion, 41, 0x00}, {motion_read_motion, 42, 0x00},
    {motion_read_motion, 43, 0x00}, {motion_read_motion, 48, 0x00}, {motion_read_motion, 49, 0x00},
    {motion_read_motion, 50, 0x00}, {motion_read_motion, 51, 0x00}, {motion_read_motion, 52, 0x00},
    {motion_read_motion, 53, 0x00}, {motion_read_motion, 54, 0x00}, {motion_read_motion, 55, 0xe0},
};
// End of reference cases kjttpxgpkp.

// Reference cases, generated: set zqxxkrywtp, 2 cases. Do not edit by hand.
enum MotionWriteBuffer : int8_t {
    motion_write_bank,
    motion_write_table,
    motion_write_account,
    motion_write_blob,
    motion_write_label,
    motion_write_data,
    motion_write_unit,
    motion_write_motion
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MotionWriteRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MotionWriteCase {
    MotionWriteRef motion_ref{};
    MotionWriteRef unit_ref{};
    MotionWriteRef bank_ref{};
    uint32_t blob_size{};
    uint32_t blob_position{};
    uint8_t label_text[16]{};
    uint8_t data_bytes[48]{};
    uint16_t unit_slot{};
    uint32_t unit_mana{};
    uint8_t motion_state[56]{};
    /// Index into motion_write_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr MotionWriteCase motion_write_cases[] = {
    {{motion_write_motion, 0},
     {motion_write_unit, 0},
     {motion_write_bank, 0},
     45u,
     22u,
     {117u, 97u, 98u, 99u, 100u, 109u, 111u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {1u,  2u,  3u,  4u,  5u,  6u,  7u,  8u,  9u,  10u, 11u, 12u, 13u, 14u, 15u, 16u,
      17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u,
      33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u},
     43981u,
     1081106448u,
     {55u, 54u, 53u, 52u, 51u, 50u, 49u, 48u, 47u, 46u, 45u, 44u, 43u, 42u, 41u, 40u, 39u, 38u, 37u,
      36u, 35u, 34u, 33u, 32u, 31u, 30u, 29u, 28u, 27u, 26u, 25u, 24u, 23u, 22u, 21u, 20u, 19u, 18u,
      17u, 16u, 15u, 14u, 13u, 12u, 11u, 10u, 9u,  8u,  7u,  6u,  5u,  4u,  3u,  2u,  1u,  227u},
     0,
     44},
    {{motion_write_motion, 0},
     {motion_write_unit, 0},
     {motion_write_bank, 0},
     45u,
     22u,
     {117u, 48u, 48u, 48u, 51u, 109u, 111u, 98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {255u, 254u, 253u, 252u, 251u, 250u, 249u, 248u, 247u, 246u, 245u, 244u,
      243u, 242u, 241u, 240u, 239u, 238u, 237u, 236u, 235u, 234u, 233u, 232u,
      231u, 230u, 229u, 228u, 227u, 226u, 225u, 224u, 223u, 222u, 221u, 220u,
      219u, 218u, 217u, 216u, 215u, 214u, 213u, 212u, 211u, 210u, 209u, 208u},
     3u,
     3316503103u,
     {255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u,
      255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u,
      255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u,
      255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u},
     44,
     44},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MotionWriteChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MotionWriteChange motion_write_changes[] = {
    {motion_write_blob, 12, 0x2c}, {motion_write_data, 0, 0x2f},  {motion_write_data, 1, 0x2e},
    {motion_write_data, 2, 0x2d},  {motion_write_data, 3, 0x2c},  {motion_write_data, 4, 0x2b},
    {motion_write_data, 5, 0x2a},  {motion_write_data, 6, 0x29},  {motion_write_data, 7, 0x28},
    {motion_write_data, 8, 0x27},  {motion_write_data, 9, 0x26},  {motion_write_data, 10, 0x25},
    {motion_write_data, 11, 0x24}, {motion_write_data, 12, 0x23}, {motion_write_data, 13, 0x22},
    {motion_write_data, 14, 0x21}, {motion_write_data, 15, 0x20}, {motion_write_data, 16, 0x1f},
    {motion_write_data, 17, 0x1e}, {motion_write_data, 18, 0x1d}, {motion_write_data, 19, 0x1c},
    {motion_write_data, 20, 0x1b}, {motion_write_data, 21, 0x1a}, {motion_write_data, 22, 0x19},
    {motion_write_data, 24, 0x17}, {motion_write_data, 25, 0x16}, {motion_write_data, 26, 0x15},
    {motion_write_data, 27, 0x14}, {motion_write_data, 28, 0x13}, {motion_write_data, 29, 0x12},
    {motion_write_data, 30, 0x11}, {motion_write_data, 31, 0x10}, {motion_write_data, 32, 0x0f},
    {motion_write_data, 33, 0x0e}, {motion_write_data, 34, 0x0d}, {motion_write_data, 35, 0x0c},
    {motion_write_data, 36, 0x07}, {motion_write_data, 37, 0x06}, {motion_write_data, 38, 0x05},
    {motion_write_data, 39, 0x04}, {motion_write_data, 40, 0x03}, {motion_write_data, 41, 0x02},
    {motion_write_data, 42, 0x01}, {motion_write_data, 43, 0x03}, {motion_write_blob, 12, 0x2c},
    {motion_write_data, 1, 0xff},  {motion_write_data, 2, 0xff},  {motion_write_data, 3, 0xff},
    {motion_write_data, 4, 0xff},  {motion_write_data, 5, 0xff},  {motion_write_data, 6, 0xff},
    {motion_write_data, 7, 0xff},  {motion_write_data, 8, 0xff},  {motion_write_data, 9, 0xff},
    {motion_write_data, 10, 0xff}, {motion_write_data, 11, 0xff}, {motion_write_data, 12, 0xff},
    {motion_write_data, 13, 0xff}, {motion_write_data, 14, 0xff}, {motion_write_data, 15, 0xff},
    {motion_write_data, 16, 0xff}, {motion_write_data, 17, 0xff}, {motion_write_data, 18, 0xff},
    {motion_write_data, 19, 0xff}, {motion_write_data, 20, 0xff}, {motion_write_data, 21, 0xff},
    {motion_write_data, 22, 0xff}, {motion_write_data, 23, 0xff}, {motion_write_data, 24, 0xff},
    {motion_write_data, 25, 0xff}, {motion_write_data, 26, 0xff}, {motion_write_data, 27, 0xff},
    {motion_write_data, 28, 0xff}, {motion_write_data, 29, 0xff}, {motion_write_data, 30, 0xff},
    {motion_write_data, 31, 0xff}, {motion_write_data, 32, 0xff}, {motion_write_data, 33, 0xff},
    {motion_write_data, 34, 0xff}, {motion_write_data, 35, 0xff}, {motion_write_data, 36, 0xff},
    {motion_write_data, 37, 0xff}, {motion_write_data, 38, 0xff}, {motion_write_data, 39, 0xff},
    {motion_write_data, 40, 0xff}, {motion_write_data, 41, 0xff}, {motion_write_data, 42, 0xff},
    {motion_write_data, 43, 0x1f},
};
// End of reference cases zqxxkrywtp.

// Reference cases, generated: set yvmnyshgxm, 2 cases. Do not edit by hand.
enum OpenGameBuffer : int8_t { open_game_path, open_game_storage };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpenGameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OpenGameCase {
    OpenGameRef path_ref{};
    OpenGameRef result{};
    /// Index into open_game_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OpenGameCase open_game_cases[] = {
    {{open_game_path, 0}, {open_game_storage, 0}, 0, 2},
    {{open_game_path, 0}, {-1, 0}, 2, 3},
};

enum OpenGameCalled : uint8_t {
    open_game_calls_allocate,
    open_game_calls_read,
    open_game_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpenGameCall {
    OpenGameCalled called{};
    uint8_t argument_count{};
    OpenGameRef arguments[4]{};
    OpenGameRef result{};
};

inline constexpr OpenGameCall open_game_calls[] = {
    {open_game_calls_allocate, 1, {{-1, 4}}, {open_game_storage, 0}},
    {open_game_calls_read,
     4,
     {{open_game_storage, 0}, {open_game_path, 0}, {-3, 0}, {-1, 0}},
     {-1, 1}},
    {open_game_calls_allocate, 1, {{-1, 4}}, {open_game_storage, 0}},
    {open_game_calls_read,
     4,
     {{open_game_storage, 0}, {open_game_path, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
    {open_game_calls_release, 1, {{open_game_storage, 0}}, {-1, 0}},
};
// End of reference cases yvmnyshgxm.

// Reference cases, generated: set prntrvqqkj, 5 cases. Do not edit by hand.
enum StridedBuffer : int8_t {
    strided_bank,
    strided_table,
    strided_account,
    strided_blob,
    strided_label,
    strided_data,
    strided_rows,
    strided_pixels
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StridedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StridedCase {
    StridedRef rows_ref{};
    StridedRef bank_ref{};
    uint32_t blob_size{};
    uint32_t blob_position{};
    uint8_t label_text[16]{};
    uint8_t data_bytes[48]{};
    uint32_t rows_width{};
    int32_t rows_height{};
    int32_t rows_stride{};
    StridedRef rows_base{};
    uint8_t pixels_samples[16]{};
    /// Index into strided_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr StridedCase strided_cases[] = {
    {{strided_rows, 0},
     {strided_bank, 0},
     24u,
     9u,
     {82u, 111u, 119u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u,
      170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u,
      0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,
      0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u},
     3u,
     3,
     5,
     {strided_pixels, 1},
     {20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u},
     0,
     18},
    {{strided_rows, 0},
     {strided_bank, 0},
     24u,
     9u,
     {82u, 111u, 119u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u,
      170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u,
      0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,
      0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u},
     4u,
     1,
     4,
     {strided_pixels, 0},
     {20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u},
     18,
     13},
    {{strided_rows, 0},
     {strided_bank, 0},
     24u,
     9u,
     {82u, 111u, 119u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u,
      170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u,
      0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,
      0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u},
     4u,
     0,
     5,
     {strided_pixels, 0},
     {20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u},
     31,
     9},
    {{strided_rows, 0},
     {strided_bank, 0},
     24u,
     9u,
     {82u, 111u, 119u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u,
      170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u,
      0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,
      0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u},
     9u,
     -1,
     5,
     {strided_pixels, 0},
     {20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u},
     40,
     9},
    {{strided_rows, 0},
     {strided_bank, 0},
     24u,
     9u,
     {82u, 111u, 119u, 115u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u,
      170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u, 170u,
      0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,
      0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u,   0u},
     2u,
     2,
     -3,
     {strided_pixels, 4},
     {20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u},
     49,
     13},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StridedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StridedChange strided_changes[] = {
    {strided_blob, 12, 0x11}, {strided_data, 0, 0x03},  {strided_data, 1, 0x00},
    {strided_data, 2, 0x00},  {strided_data, 3, 0x00},  {strided_data, 4, 0x03},
    {strided_data, 5, 0x00},  {strided_data, 6, 0x00},  {strided_data, 7, 0x00},
    {strided_data, 8, 0x15},  {strided_data, 9, 0x16},  {strided_data, 10, 0x17},
    {strided_data, 11, 0x1a}, {strided_data, 12, 0x1b}, {strided_data, 13, 0x1c},
    {strided_data, 14, 0x1f}, {strided_data, 15, 0x20}, {strided_data, 16, 0x21},
    {strided_blob, 12, 0x0c}, {strided_data, 0, 0x04},  {strided_data, 1, 0x00},
    {strided_data, 2, 0x00},  {strided_data, 3, 0x00},  {strided_data, 4, 0x01},
    {strided_data, 5, 0x00},  {strided_data, 6, 0x00},  {strided_data, 7, 0x00},
    {strided_data, 8, 0x14},  {strided_data, 9, 0x15},  {strided_data, 10, 0x16},
    {strided_data, 11, 0x17}, {strided_blob, 12, 0x08}, {strided_data, 0, 0x04},
    {strided_data, 1, 0x00},  {strided_data, 2, 0x00},  {strided_data, 3, 0x00},
    {strided_data, 4, 0x00},  {strided_data, 5, 0x00},  {strided_data, 6, 0x00},
    {strided_data, 7, 0x00},  {strided_blob, 12, 0x08}, {strided_data, 0, 0x09},
    {strided_data, 1, 0x00},  {strided_data, 2, 0x00},  {strided_data, 3, 0x00},
    {strided_data, 4, 0xff},  {strided_data, 5, 0xff},  {strided_data, 6, 0xff},
    {strided_data, 7, 0xff},  {strided_blob, 12, 0x0c}, {strided_data, 0, 0x02},
    {strided_data, 1, 0x00},  {strided_data, 2, 0x00},  {strided_data, 3, 0x00},
    {strided_data, 4, 0x02},  {strided_data, 5, 0x00},  {strided_data, 6, 0x00},
    {strided_data, 7, 0x00},  {strided_data, 8, 0x18},  {strided_data, 9, 0x19},
    {strided_data, 10, 0x15}, {strided_data, 11, 0x16},
};
// End of reference cases prntrvqqkj.

using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::sim::movement::Motion;

/// Compares the entire unit, motion and selected blob against a case's changed bytes.
template <class Case, class Change, class Invoke>
void check_blob(const Case& c, const Change& changes, Invoke invoke) {
    sb::Bank bank{};
    OA_CHECK(sb::bank_reset(&bank));
    sb::bank_open_account(&bank, "Units");
    const auto* label = reinterpret_cast<const char*>(c.label_text);
    sb::bank_open_blob_name(&bank, label);
    OA_CHECK(sb::bank_blob_write(&bank, c.data_bytes, c.blob_size) == c.blob_size);
    sb::bank_blob_seek(&bank, static_cast<int32_t>(c.blob_position));

    KingdomsUnit unit{};
    Motion motion{};
    if constexpr (requires { c.unit_slot; }) {
        unit.slot_index = c.unit_slot;
        unit.mana_current = std::bit_cast<float>(c.unit_mana);
        if constexpr (requires { c.motion_state; })
            std::memcpy(static_cast<void*>(&motion), c.motion_state, sizeof motion);
        // Leave another blob open so a missing selection is observable.
        sb::bank_open_blob_name(&bank, "Other");
    }

    auto expected_unit = unit;
    auto expected_motion = motion;
    auto expected_bytes = std::to_array(c.data_bytes);
    auto position = c.blob_position;
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        switch (change.buffer) {
        case mana_read_blob:
            OA_CHECK(change.offset == 12);
            position = change.value;
            break;
        case mana_read_data:
            expected_bytes[change.offset] = change.value;
            break;
        case mana_read_unit:
            reinterpret_cast<uint8_t*>(&expected_unit)[change.offset] = change.value;
            break;
        case motion_read_motion:
            reinterpret_cast<uint8_t*>(&expected_motion)[change.offset] = change.value;
            break;
        default:
            OA_CHECK(false);
        }
    }
    invoke(bank, unit, motion);
    OA_CHECK(std::memcmp(&expected_unit, &unit, sizeof unit) == 0);
    OA_CHECK(std::memcmp(&expected_motion, &motion, sizeof motion) == 0);
    const auto& account = bank.accounts->items[0];
    OA_CHECK(account.open_blob == 0);
    const auto& blob = account.blobs[0];
    OA_CHECK(std::string_view(blob.name) == label);
    OA_CHECK(blob.size == static_cast<int32_t>(c.blob_size));
    OA_CHECK(blob.position == static_cast<int32_t>(position));
    if (blob.size > 0 && blob.size == static_cast<int32_t>(c.blob_size))
        OA_CHECK(std::memcmp(blob.data, expected_bytes.data(), c.blob_size) == 0);
    sb::bank_destroy(&bank);
}

void check_unit_blobs() {
    for (const auto& c : mana_read_cases)
        check_blob(c, mana_read_changes, [](auto& b, auto& u, Motion&) {
            save_read_unit_acc(b, u);
        });
    for (const auto& c : mana_write_cases)
        check_blob(c, mana_write_changes, [](auto& b, auto& u, Motion&) {
            save_write_unit_acc(b, u);
        });
    for (const auto& c : motion_read_cases)
        check_blob(c, motion_read_changes, [](auto& b, auto& u, Motion& m) {
            save_read_unit_mobility(b, u, m);
        });
    for (const auto& c : motion_write_cases)
        check_blob(c, motion_write_changes, [](auto& b, auto& u, Motion& m) {
            save_write_unit_mobility(b, u, m);
        });
}

void check_image_rows() {
    for (const auto& c : strided_cases)
        check_blob(c, strided_changes, [&](auto& bank, KingdomsUnit&, Motion&) {
            sb::ImageRows image{
                c.rows_width,
                static_cast<uint32_t>(c.rows_height),
                static_cast<uint32_t>(c.rows_stride),
                c.pixels_samples + c.rows_base.offset
            };
            sb::save_write_image_rows(&image, &bank);
        });
}

struct GameFile {
    sb::ByteImage image{};
    std::string opened{};
    int reads{};

    static bool read(void* context, const char* path, sb::ByteImage* image) {
        auto& file = *static_cast<GameFile*>(context);
        file.opened = path;
        ++file.reads;
        return sb::byte_image_assign(image, file.image.data, file.image.size);
    }
};

void check_open_game() {
    sb::Bank saved{};
    OA_CHECK(sb::bank_reset(&saved));
    sb::bank_open_account(&saved, "Summary");
    sb::bank_set_int(&saved, "Game Time", 17);
    sb::bank_open_account(&saved, "Units");
    sb::bank_set_int(&saved, "Version", 44);
    for (const auto& c : open_game_cases) {
        const auto calls = std::span(open_game_calls).subspan(c.first_call, c.call_count);
        OA_CHECK(calls[0].called == open_game_calls_allocate);
        OA_CHECK(calls[1].called == open_game_calls_read);
        OA_CHECK(calls[1].arguments[1].buffer == c.path_ref.buffer);
        OA_CHECK(calls[1].arguments[3].offset == 0);
        GameFile file{};
        const char* description = calls[1].result.offset ? "Kingdoms Saved Game v1" : "Other";
        OA_CHECK(sb::bank_write_image(&saved, description, true, &file.image, bank_layout));
        const sb::FileSource files{&file, GameFile::read};
        auto game = save_open_kingdoms_saved_game("Test.sav", files);
        OA_CHECK(file.opened == "Test.sav" && file.reads == 1);
        OA_CHECK(bool(game) == (c.result.buffer == open_game_storage));
        if (game) {
            OA_CHECK(calls.size() == 2);
            OA_CHECK(sb::bank_open_account(game.get(), "Summary"));
            OA_CHECK(sb::bank_get_int(game.get(), "Game Time", 0) == 17);
            OA_CHECK(sb::bank_open_account(game.get(), "Units"));
            OA_CHECK(sb::bank_get_int(game.get(), "Version", 0) == 44);
        } else {
            OA_CHECK(calls.size() == 3 && calls.back().called == open_game_calls_release);
        }
        sb::byte_image_free(&file.image);
        OA_CHECK(!save_open_kingdoms_saved_game("Empty.sav", files));
    }
    sb::bank_destroy(&saved);
}

// Reference cases, generated: set qsqjpymhwh, 1 case. Do not edit by hand.
enum SaveInitEmptyBlankRecordBuffer : int8_t {
    save_init_empty_blank_record_record,
    save_init_empty_blank_record_text
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveInitEmptyBlankRecordRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveInitEmptyBlankRecordCase {
    SaveInitEmptyBlankRecordRef out{};
    SaveInitEmptyBlankRecordRef result{};
    /// Index into save_init_empty_blank_record_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into save_init_empty_blank_record_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveInitEmptyBlankRecordCase save_init_empty_blank_record_cases[] = {
    {{save_init_empty_blank_record_record, 0},
     {save_init_empty_blank_record_record, 0},
     0,
     66,
     0,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SaveInitEmptyBlankRecordChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SaveInitEmptyBlankRecordChange save_init_empty_blank_record_changes[] = {
    {save_init_empty_blank_record_record, 0, 0x00},
    {save_init_empty_blank_record_record, 4, 0x01},
    {save_init_empty_blank_record_record, 5, 0x11},
    {save_init_empty_blank_record_record, 6, 0x00},
    {save_init_empty_blank_record_record, 7, 0x38},
    {save_init_empty_blank_record_record, 8, 0x05},
    {save_init_empty_blank_record_record, 9, 0x00},
    {save_init_empty_blank_record_record, 10, 0x00},
    {save_init_empty_blank_record_record, 11, 0x00},
    {save_init_empty_blank_record_record, 12, 0x1f},
    {save_init_empty_blank_record_record, 13, 0x00},
    {save_init_empty_blank_record_record, 14, 0x00},
    {save_init_empty_blank_record_record, 15, 0x00},
    {save_init_empty_blank_record_record, 16, 0x00},
    {save_init_empty_blank_record_record, 20, 0x22},
    {save_init_empty_blank_record_record, 21, 0x11},
    {save_init_empty_blank_record_record, 22, 0x00},
    {save_init_empty_blank_record_record, 23, 0x38},
    {save_init_empty_blank_record_record, 24, 0x05},
    {save_init_empty_blank_record_record, 25, 0x00},
    {save_init_empty_blank_record_record, 26, 0x00},
    {save_init_empty_blank_record_record, 27, 0x00},
    {save_init_empty_blank_record_record, 28, 0x1f},
    {save_init_empty_blank_record_record, 29, 0x00},
    {save_init_empty_blank_record_record, 30, 0x00},
    {save_init_empty_blank_record_record, 31, 0x00},
    {save_init_empty_blank_record_record, 32, 0x00},
    {save_init_empty_blank_record_record, 36, 0x00},
    {save_init_empty_blank_record_record, 37, 0x00},
    {save_init_empty_blank_record_record, 38, 0x00},
    {save_init_empty_blank_record_record, 39, 0x00},
    {save_init_empty_blank_record_record, 40, 0x00},
    {save_init_empty_blank_record_record, 41, 0x00},
    {save_init_empty_blank_record_record, 42, 0x00},
    {save_init_empty_blank_record_record, 43, 0x00},
    {save_init_empty_blank_record_record, 44, 0x00},
    {save_init_empty_blank_record_record, 45, 0x00},
    {save_init_empty_blank_record_record, 46, 0x00},
    {save_init_empty_blank_record_record, 47, 0x00},
    {save_init_empty_blank_record_record, 48, 0x00},
    {save_init_empty_blank_record_record, 52, 0x00},
    {save_init_empty_blank_record_record, 53, 0x00},
    {save_init_empty_blank_record_record, 54, 0x00},
    {save_init_empty_blank_record_record, 55, 0x00},
    {save_init_empty_blank_record_record, 56, 0x00},
    {save_init_empty_blank_record_record, 57, 0x00},
    {save_init_empty_blank_record_record, 58, 0x00},
    {save_init_empty_blank_record_record, 59, 0x00},
    {save_init_empty_blank_record_record, 60, 0x00},
    {save_init_empty_blank_record_record, 61, 0x00},
    {save_init_empty_blank_record_record, 62, 0x00},
    {save_init_empty_blank_record_record, 63, 0x00},
    {save_init_empty_blank_record_text, 0, 0x00},
    {save_init_empty_blank_record_text, 1, 0x45},
    {save_init_empty_blank_record_text, 2, 0x6d},
    {save_init_empty_blank_record_text, 3, 0x70},
    {save_init_empty_blank_record_text, 4, 0x74},
    {save_init_empty_blank_record_text, 5, 0x79},
    {save_init_empty_blank_record_text, 6, 0x00},
    {save_init_empty_blank_record_text, 33, 0x00},
    {save_init_empty_blank_record_text, 34, 0x42},
    {save_init_empty_blank_record_text, 35, 0x6c},
    {save_init_empty_blank_record_text, 36, 0x61},
    {save_init_empty_blank_record_text, 37, 0x6e},
    {save_init_empty_blank_record_text, 38, 0x6b},
    {save_init_empty_blank_record_text, 39, 0x00},
};

enum SaveInitEmptyBlankRecordCalled : uint8_t { save_init_empty_blank_record_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveInitEmptyBlankRecordCall {
    SaveInitEmptyBlankRecordCalled called{};
    uint8_t argument_count{};
    SaveInitEmptyBlankRecordRef arguments[1]{};
    SaveInitEmptyBlankRecordRef result{};
};

inline constexpr SaveInitEmptyBlankRecordCall save_init_empty_blank_record_calls[] = {
    {save_init_empty_blank_record_calls_allocate,
     1,
     {{-1, 33}},
     {save_init_empty_blank_record_text, 0}},
    {save_init_empty_blank_record_calls_allocate,
     1,
     {{-1, 33}},
     {save_init_empty_blank_record_text, 33}},
};

// End of reference cases qsqjpymhwh.
// Reference cases, generated: set yhrxrxmtsq, 7 cases. Do not edit by hand.
enum SaveReadCampaignMissionBuffer : int8_t {
    save_read_campaign_mission_record,
    save_read_campaign_mission_text,
    save_read_campaign_mission_profile,
    save_read_campaign_mission_bank,
    save_read_campaign_mission_book,
    save_read_campaign_mission_chapter
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveReadCampaignMissionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveReadCampaignMissionCase {
    SaveReadCampaignMissionRef out{};
    uint32_t lead{};
    SaveReadCampaignMissionRef filename{};
    uint32_t length{};
    uint32_t capacity{};
    uint8_t text_shares{};
    SaveReadCampaignMissionRef player{};
    SaveReadCampaignMissionRef result{};
    /// Index into save_read_campaign_mission_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into save_read_campaign_mission_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SaveReadCampaignMissionCase save_read_campaign_mission_cases[] = {
    {{save_read_campaign_mission_record, 0},
     49u,
     {save_read_campaign_mission_text, 1},
     6u,
     31u,
     253u,
     {save_read_campaign_mission_profile, 0},
     {save_read_campaign_mission_record, 0},
     0,
     41,
     0,
     8},
    {{save_read_campaign_mission_record, 0},
     49u,
     {save_read_campaign_mission_text, 1},
     6u,
     31u,
     253u,
     {save_read_campaign_mission_profile, 0},
     {save_read_campaign_mission_record, 0},
     41,
     18,
     8,
     2},
    {{save_read_campaign_mission_record, 0},
     49u,
     {-1, 0},
     0u,
     0u,
     253u,
     {-1, 0},
     {save_read_campaign_mission_record, 0},
     59,
     13,
     10,
     2},
    {{save_read_campaign_mission_record, 0},
     49u,
     {save_read_campaign_mission_text, 1},
     6u,
     16777247u,
     255u,
     {save_read_campaign_mission_profile, 0},
     {save_read_campaign_mission_record, 0},
     72,
     91,
     12,
     10},
    {{save_read_campaign_mission_record, 0},
     49u,
     {save_read_campaign_mission_text, 1},
     6u,
     31u,
     254u,
     {save_read_campaign_mission_profile, 0},
     {save_read_campaign_mission_record, 0},
     163,
     27,
     22,
     7},
    {{save_read_campaign_mission_record, 0},
     49u,
     {save_read_campaign_mission_text, 1},
     0u,
     31u,
     1u,
     {save_read_campaign_mission_profile, 0},
     {save_read_campaign_mission_record, 0},
     190,
     14,
     29,
     2},
    {{save_read_campaign_mission_record, 0},
     49u,
     {save_read_campaign_mission_text, 1},
     6u,
     31u,
     0u,
     {-1, 0},
     {save_read_campaign_mission_record, 0},
     204,
     18,
     31,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SaveReadCampaignMissionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SaveReadCampaignMissionChange save_read_campaign_mission_changes[] = {
    {save_read_campaign_mission_record, 0, 0x31},  {save_read_campaign_mission_record, 4, 0x01},
    {save_read_campaign_mission_record, 5, 0x11},  {save_read_campaign_mission_record, 7, 0x38},
    {save_read_campaign_mission_record, 8, 0x06},  {save_read_campaign_mission_record, 12, 0x1f},
    {save_read_campaign_mission_record, 20, 0x22}, {save_read_campaign_mission_record, 21, 0x11},
    {save_read_campaign_mission_record, 23, 0x38}, {save_read_campaign_mission_record, 24, 0x05},
    {save_read_campaign_mission_record, 28, 0x1f}, {save_read_campaign_mission_record, 36, 0x43},
    {save_read_campaign_mission_record, 37, 0x11}, {save_read_campaign_mission_record, 39, 0x38},
    {save_read_campaign_mission_record, 40, 0x06}, {save_read_campaign_mission_record, 44, 0x1f},
    {save_read_campaign_mission_record, 52, 0x64}, {save_read_campaign_mission_record, 53, 0x11},
    {save_read_campaign_mission_record, 55, 0x38}, {save_read_campaign_mission_record, 56, 0x03},
    {save_read_campaign_mission_record, 60, 0x1f}, {save_read_campaign_mission_text, 33, 0x00},
    {save_read_campaign_mission_text, 34, 0x42},   {save_read_campaign_mission_text, 35, 0x6c},
    {save_read_campaign_mission_text, 36, 0x61},   {save_read_campaign_mission_text, 37, 0x6e},
    {save_read_campaign_mission_text, 38, 0x6b},   {save_read_campaign_mission_text, 39, 0x00},
    {save_read_campaign_mission_text, 66, 0x00},   {save_read_campaign_mission_text, 67, 0x44},
    {save_read_campaign_mission_text, 68, 0x61},   {save_read_campaign_mission_text, 69, 0x72},
    {save_read_campaign_mission_text, 70, 0x69},   {save_read_campaign_mission_text, 71, 0x65},
    {save_read_campaign_mission_text, 72, 0x6e},   {save_read_campaign_mission_text, 73, 0x00},
    {save_read_campaign_mission_text, 99, 0x00},   {save_read_campaign_mission_text, 100, 0x49},
    {save_read_campaign_mission_text, 101, 0x63},  {save_read_campaign_mission_text, 102, 0x65},
    {save_read_campaign_mission_text, 103, 0x00},  {save_read_campaign_mission_record, 0, 0x31},
    {save_read_campaign_mission_record, 4, 0x01},  {save_read_campaign_mission_record, 5, 0x11},
    {save_read_campaign_mission_record, 7, 0x38},  {save_read_campaign_mission_record, 8, 0x06},
    {save_read_campaign_mission_record, 12, 0x1f}, {save_read_campaign_mission_record, 20, 0x22},
    {save_read_campaign_mission_record, 21, 0x11}, {save_read_campaign_mission_record, 23, 0x38},
    {save_read_campaign_mission_record, 24, 0x05}, {save_read_campaign_mission_record, 28, 0x1f},
    {save_read_campaign_mission_text, 33, 0x00},   {save_read_campaign_mission_text, 34, 0x42},
    {save_read_campaign_mission_text, 35, 0x6c},   {save_read_campaign_mission_text, 36, 0x61},
    {save_read_campaign_mission_text, 37, 0x6e},   {save_read_campaign_mission_text, 38, 0x6b},
    {save_read_campaign_mission_text, 39, 0x00},   {save_read_campaign_mission_record, 0, 0x31},
    {save_read_campaign_mission_record, 20, 0x22}, {save_read_campaign_mission_record, 21, 0x11},
    {save_read_campaign_mission_record, 23, 0x38}, {save_read_campaign_mission_record, 24, 0x05},
    {save_read_campaign_mission_record, 28, 0x1f}, {save_read_campaign_mission_text, 33, 0x00},
    {save_read_campaign_mission_text, 34, 0x42},   {save_read_campaign_mission_text, 35, 0x6c},
    {save_read_campaign_mission_text, 36, 0x61},   {save_read_campaign_mission_text, 37, 0x6e},
    {save_read_campaign_mission_text, 38, 0x6b},   {save_read_campaign_mission_text, 39, 0x00},
    {save_read_campaign_mission_record, 0, 0x31},  {save_read_campaign_mission_record, 4, 0x22},
    {save_read_campaign_mission_record, 5, 0x11},  {save_read_campaign_mission_record, 7, 0x38},
    {save_read_campaign_mission_record, 8, 0x06},  {save_read_campaign_mission_record, 12, 0x1f},
    {save_read_campaign_mission_record, 16, 0x01}, {save_read_campaign_mission_record, 20, 0x43},
    {save_read_campaign_mission_record, 21, 0x11}, {save_read_campaign_mission_record, 23, 0x38},
    {save_read_campaign_mission_record, 24, 0x05}, {save_read_campaign_mission_record, 28, 0x1f},
    {save_read_campaign_mission_record, 32, 0x01}, {save_read_campaign_mission_record, 36, 0x64},
    {save_read_campaign_mission_record, 37, 0x11}, {save_read_campaign_mission_record, 39, 0x38},
    {save_read_campaign_mission_record, 40, 0x2d}, {save_read_campaign_mission_record, 44, 0x3f},
    {save_read_campaign_mission_record, 48, 0x01}, {save_read_campaign_mission_record, 52, 0xa5},
    {save_read_campaign_mission_record, 53, 0x11}, {save_read_campaign_mission_record, 55, 0x38},
    {save_read_campaign_mission_record, 56, 0x03}, {save_read_campaign_mission_record, 60, 0x1f},
    {save_read_campaign_mission_text, 33, 0x00},   {save_read_campaign_mission_text, 34, 0x50},
    {save_read_campaign_mission_text, 35, 0x31},   {save_read_campaign_mission_text, 36, 0x2e},
    {save_read_campaign_mission_text, 37, 0x73},   {save_read_campaign_mission_text, 38, 0x61},
    {save_read_campaign_mission_text, 39, 0x76},   {save_read_campaign_mission_text, 40, 0x00},
    {save_read_campaign_mission_text, 66, 0x00},   {save_read_campaign_mission_text, 67, 0x42},
    {save_read_campaign_mission_text, 68, 0x6c},   {save_read_campaign_mission_text, 69, 0x61},
    {save_read_campaign_mission_text, 70, 0x6e},   {save_read_campaign_mission_text, 71, 0x6b},
    {save_read_campaign_mission_text, 72, 0x00},   {save_read_campaign_mission_text, 99, 0x00},
    {save_read_campaign_mission_text, 100, 0x41},  {save_read_campaign_mission_text, 101, 0x20},
    {save_read_campaign_mission_text, 102, 0x76},  {save_read_campaign_mission_text, 103, 0x65},
    {save_read_campaign_mission_text, 104, 0x72},  {save_read_campaign_mission_text, 105, 0x79},
    {save_read_campaign_mission_text, 106, 0x20},  {save_read_campaign_mission_text, 107, 0x6c},
    {save_read_campaign_mission_text, 108, 0x6f},  {save_read_campaign_mission_text, 109, 0x6e},
    {save_read_campaign_mission_text, 110, 0x67},  {save_read_campaign_mission_text, 111, 0x20},
    {save_read_campaign_mission_text, 112, 0x6e},  {save_read_campaign_mission_text, 113, 0x61},
    {save_read_campaign_mission_text, 114, 0x6d},  {save_read_campaign_mission_text, 115, 0x65},
    {save_read_campaign_mission_text, 116, 0x20},  {save_read_campaign_mission_text, 117, 0x66},
    {save_read_campaign_mission_text, 118, 0x6f},  {save_read_campaign_mission_text, 119, 0x72},
    {save_read_campaign_mission_text, 120, 0x20},  {save_read_campaign_mission_text, 121, 0x61},
    {save_read_campaign_mission_text, 122, 0x20},  {save_read_campaign_mission_text, 123, 0x72},
    {save_read_campaign_mission_text, 124, 0x65},  {save_read_campaign_mission_text, 125, 0x63},
    {save_read_campaign_mission_text, 126, 0x6f},  {save_read_campaign_mission_text, 127, 0x72},
    {save_read_campaign_mission_text, 128, 0x64},  {save_read_campaign_mission_text, 129, 0x20},
    {save_read_campaign_mission_text, 130, 0x6e},  {save_read_campaign_mission_text, 131, 0x75},
    {save_read_campaign_mission_text, 132, 0x6d},  {save_read_campaign_mission_text, 133, 0x62},
    {save_read_campaign_mission_text, 134, 0x65},  {save_read_campaign_mission_text, 135, 0x72},
    {save_read_campaign_mission_text, 136, 0x65},  {save_read_campaign_mission_text, 137, 0x64},
    {save_read_campaign_mission_text, 138, 0x20},  {save_read_campaign_mission_text, 139, 0x74},
    {save_read_campaign_mission_text, 140, 0x77},  {save_read_campaign_mission_text, 141, 0x65},
    {save_read_campaign_mission_text, 142, 0x6c},  {save_read_campaign_mission_text, 143, 0x76},
    {save_read_campaign_mission_text, 144, 0x65},  {save_read_campaign_mission_text, 145, 0x00},
    {save_read_campaign_mission_text, 164, 0x00},  {save_read_campaign_mission_text, 165, 0x49},
    {save_read_campaign_mission_text, 166, 0x63},  {save_read_campaign_mission_text, 167, 0x65},
    {save_read_campaign_mission_text, 168, 0x00},  {save_read_campaign_mission_record, 0, 0x31},
    {save_read_campaign_mission_record, 4, 0x22},  {save_read_campaign_mission_record, 5, 0x11},
    {save_read_campaign_mission_record, 7, 0x38},  {save_read_campaign_mission_record, 8, 0x06},
    {save_read_campaign_mission_record, 12, 0x1f}, {save_read_campaign_mission_record, 20, 0x43},
    {save_read_campaign_mission_record, 21, 0x11}, {save_read_campaign_mission_record, 23, 0x38},
    {save_read_campaign_mission_record, 24, 0x05}, {save_read_campaign_mission_record, 28, 0x1f},
    {save_read_campaign_mission_text, 0, 0xfd},    {save_read_campaign_mission_text, 33, 0x00},
    {save_read_campaign_mission_text, 34, 0x50},   {save_read_campaign_mission_text, 35, 0x31},
    {save_read_campaign_mission_text, 36, 0x2e},   {save_read_campaign_mission_text, 37, 0x73},
    {save_read_campaign_mission_text, 38, 0x61},   {save_read_campaign_mission_text, 39, 0x76},
    {save_read_campaign_mission_text, 40, 0x00},   {save_read_campaign_mission_text, 66, 0x00},
    {save_read_campaign_mission_text, 67, 0x42},   {save_read_campaign_mission_text, 68, 0x6c},
    {save_read_campaign_mission_text, 69, 0x61},   {save_read_campaign_mission_text, 70, 0x6e},
    {save_read_campaign_mission_text, 71, 0x6b},   {save_read_campaign_mission_text, 72, 0x00},
    {save_read_campaign_mission_record, 0, 0x31},  {save_read_campaign_mission_record, 20, 0x22},
    {save_read_campaign_mission_record, 21, 0x11}, {save_read_campaign_mission_record, 23, 0x38},
    {save_read_campaign_mission_record, 24, 0x05}, {save_read_campaign_mission_record, 28, 0x1f},
    {save_read_campaign_mission_text, 0, 0x00},    {save_read_campaign_mission_text, 33, 0x00},
    {save_read_campaign_mission_text, 34, 0x42},   {save_read_campaign_mission_text, 35, 0x6c},
    {save_read_campaign_mission_text, 36, 0x61},   {save_read_campaign_mission_text, 37, 0x6e},
    {save_read_campaign_mission_text, 38, 0x6b},   {save_read_campaign_mission_text, 39, 0x00},
    {save_read_campaign_mission_record, 0, 0x31},  {save_read_campaign_mission_record, 4, 0x01},
    {save_read_campaign_mission_record, 5, 0x11},  {save_read_campaign_mission_record, 7, 0x38},
    {save_read_campaign_mission_record, 8, 0x06},  {save_read_campaign_mission_record, 12, 0x1f},
    {save_read_campaign_mission_record, 20, 0x22}, {save_read_campaign_mission_record, 21, 0x11},
    {save_read_campaign_mission_record, 23, 0x38}, {save_read_campaign_mission_record, 24, 0x05},
    {save_read_campaign_mission_record, 28, 0x1f}, {save_read_campaign_mission_text, 33, 0x00},
    {save_read_campaign_mission_text, 34, 0x42},   {save_read_campaign_mission_text, 35, 0x6c},
    {save_read_campaign_mission_text, 36, 0x61},   {save_read_campaign_mission_text, 37, 0x6e},
    {save_read_campaign_mission_text, 38, 0x6b},   {save_read_campaign_mission_text, 39, 0x00},
};

enum SaveReadCampaignMissionCalled : uint8_t {
    save_read_campaign_mission_calls_allocate,
    save_read_campaign_mission_calls_open,
    save_read_campaign_mission_calls_field,
    save_read_campaign_mission_calls_close,
    save_read_campaign_mission_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SaveReadCampaignMissionCall {
    SaveReadCampaignMissionCalled called{};
    uint8_t argument_count{};
    SaveReadCampaignMissionRef arguments[3]{};
    SaveReadCampaignMissionRef result{};
};

inline constexpr SaveReadCampaignMissionCall save_read_campaign_mission_calls[] = {
    {save_read_campaign_mission_calls_allocate,
     1,
     {{-1, 33}},
     {save_read_campaign_mission_text, 33}},
    {save_read_campaign_mission_calls_open, 1, {{-2, 0}}, {save_read_campaign_mission_bank, 0}},
    {save_read_campaign_mission_calls_field,
     3,
     {{save_read_campaign_mission_bank, 0}, {-3, 0}, {-1, 0}},
     {save_read_campaign_mission_book, 0}},
    {save_read_campaign_mission_calls_allocate,
     1,
     {{-1, 33}},
     {save_read_campaign_mission_text, 66}},
    {save_read_campaign_mission_calls_field,
     3,
     {{save_read_campaign_mission_bank, 0}, {-3, 0}, {-1, 0}},
     {save_read_campaign_mission_chapter, 0}},
    {save_read_campaign_mission_calls_allocate,
     1,
     {{-1, 33}},
     {save_read_campaign_mission_text, 99}},
    {save_read_campaign_mission_calls_close, 1, {{save_read_campaign_mission_bank, 0}}, {-1, 0}},
    {save_read_campaign_mission_calls_release, 1, {{save_read_campaign_mission_bank, 0}}, {-1, 0}},
    {save_read_campaign_mission_calls_allocate,
     1,
     {{-1, 33}},
     {save_read_campaign_mission_text, 33}},
    {save_read_campaign_mission_calls_open, 1, {{-2, 0}}, {-1, 0}},
    {save_read_campaign_mission_calls_allocate,
     1,
     {{-1, 33}},
     {save_read_campaign_mission_text, 33}},
    {save_read_campaign_mission_calls_open, 1, {{-2, 0}}, {-1, 0}},
    {save_read_campaign_mission_calls_allocate,
     1,
     {{-1, 33}},
     {save_read_campaign_mission_text, 33}},
    {save_read_campaign_mission_calls_allocate,
     1,
     {{-1, 33}},
     {save_read_campaign_mission_text, 66}},
    {save_read_campaign_mission_calls_open, 1, {{-2, 0}}, {save_read_campaign_mission_bank, 0}},
    {save_read_campaign_mission_calls_field,
     3,
     {{save_read_campaign_mission_bank, 0}, {-3, 0}, {-1, 0}},
     {save_read_campaign_mission_book, 0}},
    {save_read_campaign_mission_calls_allocate,
     1,
     {{-1, 65}},
     {save_read_campaign_mission_text, 99}},
    {save_read_campaign_mission_calls_field,
     3,
     {{save_read_campaign_mission_bank, 0}, {-3, 0}, {-1, 0}},
     {save_read_campaign_mission_chapter, 0}},
    {save_read_campaign_mission_calls_allocate,
     1,
     {{-1, 33}},
     {save_read_campaign_mission_text, 164}},
    {save_read_campaign_mission_calls_close, 1, {{save_read_campaign_mission_bank, 0}}, {-1, 0}},
    {save_read_campaign_mission_calls_release, 1, {{save_read_campaign_mission_bank, 0}}, {-1, 0}},
    {save_read_campaign_mission_calls_release, 1, {{save_read_campaign_mission_text, 0}}, {-1, 0}},
    {save_read_campaign_mission_calls_allocate,
     1,
     {{-1, 33}},
     {save_read_campaign_mission_text, 33}},
    {save_read_campaign_mission_calls_allocate,
     1,
     {{-1, 33}},
     {save_read_campaign_mission_text, 66}},
    {save_read_campaign_mission_calls_open, 1, {{-2, 0}}, {save_read_campaign_mission_bank, 0}},
    {save_read_campaign_mission_calls_field,
     3,
     {{save_read_campaign_mission_bank, 0}, {-3, 0}, {-1, 0}},
     {save_read_campaign_mission_book, 0}},
    {save_read_campaign_mission_calls_field,
     3,
     {{save_read_campaign_mission_bank, 0}, {-3, 0}, {-1, 0}},
     {save_read_campaign_mission_chapter, 0}},
    {save_read_campaign_mission_calls_close, 1, {{save_read_campaign_mission_bank, 0}}, {-1, 0}},
    {save_read_campaign_mission_calls_release, 1, {{save_read_campaign_mission_bank, 0}}, {-1, 0}},
    {save_read_campaign_mission_calls_allocate,
     1,
     {{-1, 33}},
     {save_read_campaign_mission_text, 33}},
    {save_read_campaign_mission_calls_open, 1, {{-2, 0}}, {-1, 0}},
    {save_read_campaign_mission_calls_allocate,
     1,
     {{-1, 33}},
     {save_read_campaign_mission_text, 33}},
    {save_read_campaign_mission_calls_open, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases yhrxrxmtsq.

struct MissionRowCase {
    SavedMissionRecord row{};
    std::array<uint8_t, 264> text{};
    SavedMissionText storage{0x38001100, text, 0};
    SavedMissionRecord expected{};
    std::array<uint8_t, 264> expected_text{};
    uint32_t expected_used{};

    /// Applies the recorded writes to a copy of each input buffer.
    template <class Changes>
    void prepare(Changes changes, int8_t record_buffer, int8_t text_buffer) {
        expected = row;
        expected_text = text;
        expected_used = storage.used;
        for (const auto& change : changes) {
            if (change.buffer == record_buffer)
                reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
            else {
                OA_CHECK(change.buffer == text_buffer);
                expected_text[change.offset] = change.value;
            }
        }
    }

    /// Checks the position and size of a text allocation.
    template <class Call>
    void allocation(const Call& call, int8_t text_buffer) {
        OA_CHECK(call.result.buffer == text_buffer);
        OA_CHECK(call.result.offset == expected_used);
        expected_used += static_cast<uint32_t>(call.arguments[0].offset);
    }

    /// Checks both the changed and unchanged bytes.
    void check() const {
        OA_CHECK(std::memcmp(&row, &expected, sizeof row) == 0);
        OA_CHECK(text == expected_text);
        OA_CHECK(storage.used == expected_used);
    }
};

/// Opens an in-memory summary and keeps the time of its release observable.
struct MissionHeaderCase : sb::Bank {
    std::string path{};
    bool available{};
    bool closed{};
    const char* campaign{};
    const char* mission{};
    const MissionRowCase* entry{};
    uint32_t opening_used{};
    uint32_t closing_used{};

    static void close(sb::Bank* bank) {
        auto& state = *static_cast<MissionHeaderCase*>(bank);
        OA_CHECK(!state.closed);
        OA_CHECK(state.entry->storage.used == state.closing_used);
        sb::bank_destroy(bank);
        state.closed = true;
    }

    static MissionSummary open(void* context, const char* path) {
        auto& state = *static_cast<MissionHeaderCase*>(context);
        OA_CHECK(state.path.empty());
        state.path = path;
        OA_CHECK(state.entry->storage.used == state.opening_used);
        if (!state.available)
            return MissionSummary(nullptr, close);
        OA_CHECK(sb::bank_reset(&state));
        sb::bank_open_account(&state, "Summary");
        OA_CHECK(sb::bank_set_text(&state, "Campaign", state.campaign));
        OA_CHECK(sb::bank_set_text(&state, "Mission", state.mission));
        return MissionSummary(&state, close);
    }
};

void check_saved_mission_rows() {
    for (const auto& c : save_init_empty_blank_record_cases) {
        MissionRowCase item{};
        std::memset(static_cast<void*>(&item.row), 0xa5, sizeof item.row);
        item.text.fill(0xcc);
        item.prepare(
            std::span(save_init_empty_blank_record_changes).subspan(c.first_change, c.change_count),
            save_init_empty_blank_record_record,
            save_init_empty_blank_record_text
        );
        for (const auto& call :
             std::span(save_init_empty_blank_record_calls).subspan(c.first_call, c.call_count))
            item.allocation(call, save_init_empty_blank_record_text);
        auto& returned = save_init_empty_blank_record(item.row, item.storage);
        OA_CHECK(c.result.buffer == save_init_empty_blank_record_record && c.result.offset == 0);
        OA_CHECK(&returned == &item.row);
        item.check();
    }

    struct Input {
        const char* path{};
        const char* campaign{};
        const char* mission{};
    };

    constexpr Input inputs[]{
        {R"(SavedGames\Tess\P1.sav)", "Darien", "Ice"},
        {R"(SavedGames\Tess\P1.sav)", "Darien", "Ice"},
        {R"(SavedGames\\)", "Darien", "Ice"},
        {R"(SavedGames\Tess\P1.sav)", "A very long name for a record numbered twelve", "Ice"},
        {R"(SavedGames\Tess\P1.sav)", "", ""},
        {R"(SavedGames\Tess\)", "Darien", "Ice"},
        {R"(SavedGames\\P1.sav)", "Darien", "Ice"},
    };
    static_assert(std::size(inputs) == std::size(save_read_campaign_mission_cases));
    for (std::size_t index = 0; index < std::size(inputs); ++index) {
        const auto& input = inputs[index];
        const auto& c = save_read_campaign_mission_cases[index];
        MissionRowCase item{};
        item.text.fill(0xcc);
        item.text[0] = c.text_shares;
        if (c.length || c.filename.buffer < 0)
            std::memcpy(item.text.data() + 1, "P1.sav", 7);
        else
            item.text[1] = 0;
        item.storage.used = 33;
        item.prepare(
            std::span(save_read_campaign_mission_changes).subspan(c.first_change, c.change_count),
            save_read_campaign_mission_record,
            save_read_campaign_mission_text
        );
        oa::kingdoms::KingdomsStringObject filename{};
        filename.lead = static_cast<uint8_t>(c.lead);
        filename.characters = c.filename.buffer < 0
                                  ? 0
                                  : item.storage.first + static_cast<uint32_t>(c.filename.offset);
        filename.length = c.length;
        filename.capacity = c.capacity;
        MissionHeaderCase state{};
        state.entry = &item;
        state.campaign = input.campaign;
        state.mission = input.mission;
        bool closed = false;
        for (const auto& call :
             std::span(save_read_campaign_mission_calls).subspan(c.first_call, c.call_count)) {
            if (call.called == save_read_campaign_mission_calls_allocate)
                item.allocation(call, save_read_campaign_mission_text);
            if (call.called == save_read_campaign_mission_calls_open) {
                state.opening_used = item.expected_used;
                state.available = call.result.buffer == save_read_campaign_mission_bank;
            }
            if (call.called == save_read_campaign_mission_calls_close) {
                state.closing_used = item.expected_used;
                closed = true;
            }
        }
        auto& returned = save_read_campaign_mission(
            item.row,
            item.storage,
            filename,
            c.player.buffer < 0 ? nullptr : "Tess",
            {&state, MissionHeaderCase::open}
        );
        OA_CHECK(c.result.buffer == save_read_campaign_mission_record && c.result.offset == 0);
        OA_CHECK(&returned == &item.row);
        OA_CHECK(state.path == input.path);
        OA_CHECK(state.closed == closed);
        item.check();
    }
}

// Reference cases, generated: set thyhnjxnrk, 6 cases. Do not edit by hand.
enum ScoreLoadBuffer : int8_t {
    score_load_game,
    score_load_info,
    score_load_pool,
    score_load_bank,
    score_load_payload,
    score_load_side
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScoreLoadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScoreLoadCase {
    ScoreLoadRef store{};
    ScoreLoadRef game_first_info{};
    ScoreLoadRef game_first_pool{};
    ScoreLoadRef game_info{};
    ScoreLoadRef game_pool{};
    uint8_t game_status{};
    uint8_t game_absent{};
    uint8_t game_watcher{};
    uint8_t game_custom{};
    uint8_t game_human{};
    int32_t game_sides{};
    uint8_t game_side[6]{};
    uint8_t game_name[5]{};
    uint32_t game_clock[8]{};
    uint8_t game_allied[11]{};
    uint32_t game_update{};
    uint32_t game_outcome{};
    uint16_t game_kills{};
    uint16_t game_losses{};
    uint32_t game_score{};
    uint8_t info_side{};
    uint8_t info_colour{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_cap{};
    /// Bit pattern.
    uint32_t pool_gate{};
    /// Bit pattern.
    uint64_t pool_total{};
    /// Bit pattern.
    uint64_t pool_wasted{};
    ScoreLoadRef bank_table{};
    ScoreLoadRef bank_accounts{};
    ScoreLoadRef bank_fields{};
    ScoreLoadRef bank_blobs{};
    uint32_t bank_size{};
    ScoreLoadRef bank_data{};
    uint32_t bank_kind0{};
    /// Bit pattern.
    uint64_t bank_real0{};
    uint32_t bank_kind1{};
    /// Bit pattern.
    uint64_t bank_real1{};
    uint32_t bank_kind2{};
    /// Bit pattern.
    uint64_t bank_real2{};
    uint32_t bank_kind3{};
    /// Bit pattern.
    uint64_t bank_real3{};
    uint32_t payload_clock[8]{};
    uint8_t payload_allied[11]{};
    uint8_t side_name[6]{};
    ScoreLoadRef match{};
    /// Index into score_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into score_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ScoreLoadCase score_load_cases[] = {
    {{score_load_bank, 0},
     {-1, 0},
     {-1, 0},
     {score_load_info, 0},
     {score_load_pool, 0},
     2u,
     3u,
     5u,
     133u,
     6u,
     2,
     {65u, 122u, 118u, 101u, 114u, 90u},
     {65u, 108u, 112u, 104u, 97u},
     {111u, 222u, 333u, 444u, 555u, 2147549184u, 666u, 777u},
     {0u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u},
     1234u,
     4567u,
     65534u,
     32768u,
     2147483658u,
     4u,
     3u,
     0x42870000u,
     0x42040000u,
     0x414c0000u,
     0x3ff1000000000000ull,
     0x4019800000000000ull,
     {score_load_bank, 4},
     {score_load_bank, 16},
     {score_load_bank, 64},
     {score_load_bank, 40},
     43u,
     {score_load_payload, 0},
     2u,
     0x3ff4000000000000ull,
     2u,
     0x4014800000000000ull,
     2u,
     0x4023800000000000ull,
     2u,
     0x3fd4000000000000ull,
     {123u, 234u, 345u, 456u, 567u, 1879305675u, 678u, 789u},
     {1u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 1u},
     {97u, 90u, 86u, 69u, 82u, 122u},
     {score_load_game, 0},
     0,
     48,
     0,
     30},
    {{score_load_bank, 0},
     {-1, 0},
     {-1, 0},
     {score_load_info, 0},
     {score_load_pool, 0},
     2u,
     3u,
     5u,
     132u,
     6u,
     2,
     {65u, 122u, 118u, 101u, 114u, 90u},
     {65u, 108u, 112u, 104u, 97u},
     {111u, 222u, 333u, 444u, 555u, 2147549184u, 666u, 777u},
     {0u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u},
     1234u,
     4567u,
     65534u,
     32768u,
     2147483658u,
     1u,
     3u,
     0x42870000u,
     0x42040000u,
     0x414c0000u,
     0x3ff1000000000000ull,
     0x4019800000000000ull,
     {score_load_bank, 4},
     {score_load_bank, 16},
     {score_load_bank, 64},
     {score_load_bank, 40},
     43u,
     {score_load_payload, 0},
     2u,
     0x3ff4000000000000ull,
     2u,
     0x4014800000000000ull,
     2u,
     0x4023800000000000ull,
     2u,
     0x3fd4000000000000ull,
     {123u, 234u, 345u, 456u, 567u, 1879305675u, 678u, 789u},
     {1u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 1u},
     {97u, 90u, 86u, 69u, 82u, 122u},
     {score_load_game, 0},
     48,
     36,
     30,
     30},
    {{score_load_bank, 0},
     {-1, 0},
     {-1, 0},
     {score_load_info, 0},
     {score_load_pool, 0},
     2u,
     3u,
     5u,
     128u,
     6u,
     2,
     {65u, 122u, 118u, 101u, 114u, 90u},
     {65u, 108u, 112u, 104u, 97u},
     {111u, 222u, 333u, 444u, 555u, 2147549184u, 666u, 777u},
     {0u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u},
     1234u,
     4567u,
     65534u,
     32768u,
     2147483658u,
     1u,
     3u,
     0x42870000u,
     0x42040000u,
     0x414c0000u,
     0x3ff1000000000000ull,
     0x4019800000000000ull,
     {score_load_bank, 4},
     {score_load_bank, 16},
     {score_load_bank, 64},
     {score_load_bank, 40},
     43u,
     {score_load_payload, 0},
     2u,
     0x3ff0000000000000ull,
     2u,
     0x4014800000000000ull,
     2u,
     0x4023800000000000ull,
     2u,
     0x3fd4000000000000ull,
     {123u, 234u, 345u, 456u, 567u, 1879305675u, 678u, 789u},
     {1u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 1u},
     {83u, 104u, 97u, 100u, 111u, 119u},
     {score_load_game, 0},
     84,
     38,
     60,
     28},
    {{score_load_bank, 0},
     {-1, 0},
     {-1, 0},
     {score_load_info, 0},
     {score_load_pool, 0},
     2u,
     3u,
     5u,
     133u,
     6u,
     1,
     {65u, 122u, 118u, 101u, 114u, 90u},
     {65u, 108u, 112u, 104u, 97u},
     {111u, 222u, 333u, 444u, 555u, 2147549184u, 666u, 777u},
     {0u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u},
     1234u,
     4567u,
     65534u,
     32768u,
     2147483658u,
     4u,
     3u,
     0x42870000u,
     0x42040000u,
     0x414c0000u,
     0x3ff1000000000000ull,
     0x4019800000000000ull,
     {score_load_bank, 4},
     {score_load_bank, 16},
     {score_load_bank, 64},
     {score_load_bank, 40},
     43u,
     {score_load_payload, 0},
     2u,
     0x3ff4000000000000ull,
     2u,
     0x4014800000000000ull,
     2u,
     0x4023800000000000ull,
     2u,
     0x3fd4000000000000ull,
     {123u, 234u, 345u, 456u, 567u, 1879305675u, 678u, 789u},
     {1u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 1u},
     {97u, 90u, 86u, 69u, 82u, 122u},
     {score_load_game, 0},
     122,
     48,
     88,
     30},
    {{score_load_bank, 0},
     {-1, 0},
     {-1, 0},
     {score_load_info, 0},
     {score_load_pool, 0},
     2u,
     3u,
     5u,
     133u,
     6u,
     2,
     {65u, 122u, 118u, 101u, 114u, 48u},
     {65u, 108u, 112u, 104u, 97u},
     {111u, 222u, 333u, 444u, 555u, 2147549184u, 666u, 777u},
     {0u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u},
     1234u,
     4567u,
     65534u,
     32768u,
     2147483658u,
     4u,
     3u,
     0x42870000u,
     0x42040000u,
     0x414c0000u,
     0x3ff1000000000000ull,
     0x4019800000000000ull,
     {score_load_bank, 4},
     {score_load_bank, 16},
     {score_load_bank, 64},
     {score_load_bank, 40},
     43u,
     {score_load_payload, 0},
     2u,
     0x3fe0000000000000ull,
     2u,
     0x4014800000000000ull,
     2u,
     0x4023800000000000ull,
     2u,
     0x3fd4000000000000ull,
     {123u, 234u, 345u, 456u, 567u, 1879305675u, 678u, 789u},
     {1u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 1u},
     {97u, 122u, 118u, 101u, 114u, 48u},
     {score_load_game, 0},
     170,
     46,
     118,
     30},
    {{score_load_bank, 0},
     {-1, 0},
     {-1, 0},
     {score_load_info, 0},
     {score_load_pool, 0},
     2u,
     3u,
     5u,
     133u,
     6u,
     2,
     {0u, 0u, 0u, 0u, 0u, 0u},
     {65u, 108u, 112u, 104u, 97u},
     {111u, 222u, 333u, 444u, 555u, 2147549184u, 666u, 777u},
     {0u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u},
     1234u,
     4567u,
     65534u,
     32768u,
     2147483658u,
     4u,
     3u,
     0x42870000u,
     0x42040000u,
     0x414c0000u,
     0x3ff1000000000000ull,
     0x4019800000000000ull,
     {score_load_bank, 4},
     {score_load_bank, 16},
     {score_load_bank, 64},
     {score_load_bank, 40},
     43u,
     {score_load_payload, 0},
     2u,
     0x3ff4000000000000ull,
     2u,
     0x4014800000000000ull,
     2u,
     0x4023800000000000ull,
     2u,
     0x3fd4000000000000ull,
     {123u, 234u, 345u, 456u, 567u, 1879305675u, 678u, 789u},
     {1u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 1u, 0u, 1u},
     {0u, 0u, 0u, 0u, 0u, 0u},
     {score_load_game, 0},
     216,
     48,
     148,
     30},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ScoreLoadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ScoreLoadChange score_load_changes[] = {
    {score_load_game, 9454, 0x00},   {score_load_game, 11820, 0x2f},
    {score_load_game, 11821, 0x00},  {score_load_game, 11824, 0x3a},
    {score_load_game, 11825, 0x00},  {score_load_game, 11828, 0x19},
    {score_load_game, 11829, 0x00},  {score_load_game, 11830, 0x24},
    {score_load_game, 11831, 0x00},  {score_load_game, 11832, 0x15},
    {score_load_game, 11833, 0xcd},  {score_load_game, 11834, 0x5b},
    {score_load_game, 11835, 0x07},  {score_load_game, 11840, 0x01},
    {score_load_game, 11844, 0x01},  {score_load_game, 11845, 0x00},
    {score_load_game, 11846, 0x01},  {score_load_game, 11848, 0x01},
    {score_load_game, 11849, 0x01},  {score_load_game, 11850, 0x01},
    {score_load_game, 12398, 0x08},  {score_load_game, 12399, 0x08},
    {score_load_game, 12400, 0x81},  {score_load_game, 106292, 0x7b},
    {score_load_game, 106296, 0xea}, {score_load_game, 106300, 0x59},
    {score_load_game, 106304, 0xc8}, {score_load_game, 106308, 0x37},
    {score_load_game, 106312, 0xcb}, {score_load_game, 106313, 0xed},
    {score_load_game, 106314, 0x02}, {score_load_game, 106315, 0x70},
    {score_load_game, 106316, 0xa6}, {score_load_game, 106320, 0x15},
    {score_load_info, 133, 0x01},    {score_load_info, 134, 0x0d},
    {score_load_pool, 2, 0xa0},      {score_load_pool, 3, 0x3f},
    {score_load_pool, 6, 0xa0},      {score_load_pool, 7, 0x3f},
    {score_load_pool, 22, 0xa4},     {score_load_pool, 23, 0x40},
    {score_load_pool, 29, 0x80},     {score_load_pool, 30, 0x23},
    {score_load_pool, 31, 0x40},     {score_load_pool, 37, 0x00},
    {score_load_pool, 38, 0xd4},     {score_load_pool, 39, 0x3f},
    {score_load_game, 9454, 0x00},   {score_load_game, 11820, 0x00},
    {score_load_game, 11821, 0x00},  {score_load_game, 11824, 0x00},
    {score_load_game, 11825, 0x00},  {score_load_game, 11828, 0x00},
    {score_load_game, 11829, 0x00},  {score_load_game, 11831, 0x00},
    {score_load_game, 11832, 0x00},  {score_load_game, 11835, 0x00},
    {score_load_game, 11849, 0x01},  {score_load_game, 12398, 0x0a},
    {score_load_game, 12399, 0x0a},  {score_load_game, 12400, 0x80},
    {score_load_game, 106292, 0x7b}, {score_load_game, 106296, 0xea},
    {score_load_game, 106300, 0x59}, {score_load_game, 106304, 0xc8},
    {score_load_game, 106308, 0x37}, {score_load_game, 106312, 0xcb},
    {score_load_game, 106313, 0xed}, {score_load_game, 106314, 0x02},
    {score_load_game, 106315, 0x70}, {score_load_game, 106316, 0xa6},
    {score_load_game, 106320, 0x15}, {score_load_info, 133, 0x00},
    {score_load_info, 134, 0x00},    {score_load_pool, 2, 0x00},
    {score_load_pool, 3, 0x00},      {score_load_pool, 22, 0x00},
    {score_load_pool, 23, 0x00},     {score_load_pool, 30, 0x00},
    {score_load_pool, 31, 0x00},     {score_load_pool, 37, 0x00},
    {score_load_pool, 38, 0x00},     {score_load_pool, 39, 0x00},
    {score_load_game, 9454, 0x00},   {score_load_game, 11820, 0x08},
    {score_load_game, 11821, 0x00},  {score_load_game, 11824, 0x09},
    {score_load_game, 11825, 0x00},  {score_load_game, 11828, 0x05},
    {score_load_game, 11829, 0x00},  {score_load_game, 11830, 0x06},
    {score_load_game, 11831, 0x00},  {score_load_game, 11832, 0x07},
    {score_load_game, 11835, 0x00},  {score_load_game, 11849, 0x01},
    {score_load_game, 12398, 0x0a},  {score_load_game, 12399, 0x0a},
    {score_load_game, 12400, 0x84},  {score_load_game, 106292, 0x7b},
    {score_load_game, 106296, 0xea}, {score_load_game, 106300, 0x59},
    {score_load_game, 106304, 0xc8}, {score_load_game, 106308, 0x37},
    {score_load_game, 106312, 0xcb}, {score_load_game, 106313, 0xed},
    {score_load_game, 106314, 0x02}, {score_load_game, 106315, 0x70},
    {score_load_game, 106316, 0xa6}, {score_load_game, 106320, 0x15},
    {score_load_info, 133, 0x00},    {score_load_info, 134, 0xf4},
    {score_load_pool, 2, 0x80},      {score_load_pool, 3, 0x3f},
    {score_load_pool, 22, 0xa4},     {score_load_pool, 23, 0x40},
    {score_load_pool, 29, 0x80},     {score_load_pool, 30, 0x23},
    {score_load_pool, 31, 0x40},     {score_load_pool, 37, 0x00},
    {score_load_pool, 38, 0xd4},     {score_load_pool, 39, 0x3f},
    {score_load_game, 9454, 0x00},   {score_load_game, 11820, 0x2f},
    {score_load_game, 11821, 0x00},  {score_load_game, 11824, 0x3a},
    {score_load_game, 11825, 0x00},  {score_load_game, 11828, 0x19},
    {score_load_game, 11829, 0x00},  {score_load_game, 11830, 0x24},
    {score_load_game, 11831, 0x00},  {score_load_game, 11832, 0x15},
    {score_load_game, 11833, 0xcd},  {score_load_game, 11834, 0x5b},
    {score_load_game, 11835, 0x07},  {score_load_game, 11840, 0x01},
    {score_load_game, 11844, 0x01},  {score_load_game, 11845, 0x00},
    {score_load_game, 11846, 0x01},  {score_load_game, 11848, 0x01},
    {score_load_game, 11849, 0x01},  {score_load_game, 11850, 0x01},
    {score_load_game, 12398, 0x08},  {score_load_game, 12399, 0x08},
    {score_load_game, 12400, 0x81},  {score_load_game, 106292, 0x7b},
    {score_load_game, 106296, 0xea}, {score_load_game, 106300, 0x59},
    {score_load_game, 106304, 0xc8}, {score_load_game, 106308, 0x37},
    {score_load_game, 106312, 0xcb}, {score_load_game, 106313, 0xed},
    {score_load_game, 106314, 0x02}, {score_load_game, 106315, 0x70},
    {score_load_game, 106316, 0xa6}, {score_load_game, 106320, 0x15},
    {score_load_info, 133, 0x00},    {score_load_info, 134, 0x0d},
    {score_load_pool, 2, 0xa0},      {score_load_pool, 3, 0x3f},
    {score_load_pool, 6, 0xa0},      {score_load_pool, 7, 0x3f},
    {score_load_pool, 22, 0xa4},     {score_load_pool, 23, 0x40},
    {score_load_pool, 29, 0x80},     {score_load_pool, 30, 0x23},
    {score_load_pool, 31, 0x40},     {score_load_pool, 37, 0x00},
    {score_load_pool, 38, 0xd4},     {score_load_pool, 39, 0x3f},
    {score_load_game, 9454, 0x00},   {score_load_game, 11820, 0x2f},
    {score_load_game, 11821, 0x00},  {score_load_game, 11824, 0x3a},
    {score_load_game, 11825, 0x00},  {score_load_game, 11828, 0x19},
    {score_load_game, 11829, 0x00},  {score_load_game, 11830, 0x24},
    {score_load_game, 11831, 0x00},  {score_load_game, 11832, 0x15},
    {score_load_game, 11833, 0xcd},  {score_load_game, 11834, 0x5b},
    {score_load_game, 11835, 0x07},  {score_load_game, 11840, 0x01},
    {score_load_game, 11844, 0x01},  {score_load_game, 11845, 0x00},
    {score_load_game, 11846, 0x01},  {score_load_game, 11848, 0x01},
    {score_load_game, 11849, 0x01},  {score_load_game, 11850, 0x01},
    {score_load_game, 12398, 0x08},  {score_load_game, 12399, 0x08},
    {score_load_game, 12400, 0x81},  {score_load_game, 106292, 0x7b},
    {score_load_game, 106296, 0xea}, {score_load_game, 106300, 0x59},
    {score_load_game, 106304, 0xc8}, {score_load_game, 106308, 0x37},
    {score_load_game, 106312, 0xcb}, {score_load_game, 106313, 0xed},
    {score_load_game, 106314, 0x02}, {score_load_game, 106315, 0x70},
    {score_load_game, 106316, 0xa6}, {score_load_game, 106320, 0x15},
    {score_load_info, 133, 0x01},    {score_load_info, 134, 0x0d},
    {score_load_pool, 2, 0x00},      {score_load_pool, 3, 0x3f},
    {score_load_pool, 22, 0xa4},     {score_load_pool, 23, 0x40},
    {score_load_pool, 29, 0x80},     {score_load_pool, 30, 0x23},
    {score_load_pool, 31, 0x40},     {score_load_pool, 37, 0x00},
    {score_load_pool, 38, 0xd4},     {score_load_pool, 39, 0x3f},
    {score_load_game, 9454, 0x00},   {score_load_game, 11820, 0x2f},
    {score_load_game, 11821, 0x00},  {score_load_game, 11824, 0x3a},
    {score_load_game, 11825, 0x00},  {score_load_game, 11828, 0x19},
    {score_load_game, 11829, 0x00},  {score_load_game, 11830, 0x24},
    {score_load_game, 11831, 0x00},  {score_load_game, 11832, 0x15},
    {score_load_game, 11833, 0xcd},  {score_load_game, 11834, 0x5b},
    {score_load_game, 11835, 0x07},  {score_load_game, 11840, 0x01},
    {score_load_game, 11844, 0x01},  {score_load_game, 11845, 0x00},
    {score_load_game, 11846, 0x01},  {score_load_game, 11848, 0x01},
    {score_load_game, 11849, 0x01},  {score_load_game, 11850, 0x01},
    {score_load_game, 12398, 0x08},  {score_load_game, 12399, 0x08},
    {score_load_game, 12400, 0x81},  {score_load_game, 106292, 0x7b},
    {score_load_game, 106296, 0xea}, {score_load_game, 106300, 0x59},
    {score_load_game, 106304, 0xc8}, {score_load_game, 106308, 0x37},
    {score_load_game, 106312, 0xcb}, {score_load_game, 106313, 0xed},
    {score_load_game, 106314, 0x02}, {score_load_game, 106315, 0x70},
    {score_load_game, 106316, 0xa6}, {score_load_game, 106320, 0x15},
    {score_load_info, 133, 0x00},    {score_load_info, 134, 0x0d},
    {score_load_pool, 2, 0xa0},      {score_load_pool, 3, 0x3f},
    {score_load_pool, 6, 0xa0},      {score_load_pool, 7, 0x3f},
    {score_load_pool, 22, 0xa4},     {score_load_pool, 23, 0x40},
    {score_load_pool, 29, 0x80},     {score_load_pool, 30, 0x23},
    {score_load_pool, 31, 0x40},     {score_load_pool, 37, 0x00},
    {score_load_pool, 38, 0xd4},     {score_load_pool, 39, 0x3f},
};

enum ScoreLoadCalled : uint8_t {
    score_load_calls_account,
    score_load_calls_blob,
    score_load_calls_kind,
    score_load_calls_integer,
    score_load_calls_text,
    score_load_calls_real_index,
    score_load_calls_length,
    score_load_calls_team
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScoreLoadCall {
    ScoreLoadCalled called{};
    uint8_t argument_count{};
    ScoreLoadRef arguments[3]{};
    ScoreLoadRef result{};
};

inline constexpr ScoreLoadCall score_load_calls[] = {
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-3, 0}}, {-1, 1}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 10}}, {-1, 8}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 2}},
    {score_load_calls_blob, 2, {{score_load_bank, 0}, {-3, 0}}, {-1, 1}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 1}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 25}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 36}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 123456789}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 47}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 58}},
    {score_load_calls_text, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {score_load_side, 0}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 13}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 2}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 3}},
    {score_load_calls_blob, 2, {{score_load_bank, 0}, {-3, 0}}, {-1, 1}},
    {score_load_calls_length, 1, {{score_load_bank, 0}}, {-1, 11}},
    {score_load_calls_kind, 1, {{-1, 0}}, {-1, 2}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 4}}, {-1, 7}},
    {score_load_calls_team, 3, {{-2, 0}, {score_load_game, 11668}, {-1, 7}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-3, 0}}, {-1, 1}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 10}}, {-1, 10}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {score_load_calls_blob, 2, {{score_load_bank, 0}, {-3, 0}}, {-1, 1}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 1}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {score_load_calls_text, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 4294967295}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 4294967295}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 4294967295}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 4294967295}},
    {score_load_calls_blob, 2, {{score_load_bank, 0}, {-3, 0}}, {-1, 1}},
    {score_load_calls_length, 1, {{score_load_bank, 0}}, {-1, 12}},
    {score_load_calls_kind, 1, {{-1, 0}}, {-1, 2}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 4}}, {-1, 4}},
    {score_load_calls_team, 3, {{-2, 0}, {score_load_game, 11668}, {-1, 4}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-3, 0}}, {-1, 1}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 10}}, {-1, 10}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 3}},
    {score_load_calls_blob, 2, {{score_load_bank, 0}, {-3, 0}}, {-1, 1}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 1}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 5}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 6}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 7}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 8}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 9}},
    {score_load_calls_text, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {score_load_side, 0}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 244}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 2}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 3}},
    {score_load_calls_blob, 2, {{score_load_bank, 0}, {-3, 0}}, {-1, 1}},
    {score_load_calls_length, 1, {{score_load_bank, 0}}, {-1, 10}},
    {score_load_calls_kind, 1, {{-1, 0}}, {-1, 1}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-3, 0}}, {-1, 1}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 10}}, {-1, 8}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 2}},
    {score_load_calls_blob, 2, {{score_load_bank, 0}, {-3, 0}}, {-1, 1}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 1}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 25}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 36}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 123456789}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 47}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 58}},
    {score_load_calls_text, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {score_load_side, 0}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 13}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 2}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 3}},
    {score_load_calls_blob, 2, {{score_load_bank, 0}, {-3, 0}}, {-1, 1}},
    {score_load_calls_length, 1, {{score_load_bank, 0}}, {-1, 11}},
    {score_load_calls_kind, 1, {{-1, 0}}, {-1, 2}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 4}}, {-1, 7}},
    {score_load_calls_team, 3, {{-2, 0}, {score_load_game, 11668}, {-1, 7}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-3, 0}}, {-1, 1}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 10}}, {-1, 8}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 2}},
    {score_load_calls_blob, 2, {{score_load_bank, 0}, {-3, 0}}, {-1, 1}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 1}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 25}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 36}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 123456789}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 47}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 58}},
    {score_load_calls_text, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {score_load_side, 0}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 13}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 2}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 3}},
    {score_load_calls_blob, 2, {{score_load_bank, 0}, {-3, 0}}, {-1, 1}},
    {score_load_calls_length, 1, {{score_load_bank, 0}}, {-1, 11}},
    {score_load_calls_kind, 1, {{-1, 0}}, {-1, 2}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 4}}, {-1, 7}},
    {score_load_calls_team, 3, {{-2, 0}, {score_load_game, 11668}, {-1, 7}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-3, 0}}, {-1, 1}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 10}}, {-1, 8}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 2}},
    {score_load_calls_blob, 2, {{score_load_bank, 0}, {-3, 0}}, {-1, 1}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_load_calls_account, 2, {{score_load_bank, 0}, {-2, 0}}, {-1, 1}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 25}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 36}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 123456789}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 47}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 58}},
    {score_load_calls_text, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {score_load_side, 0}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 13}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 2}},
    {score_load_calls_real_index, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 3}},
    {score_load_calls_blob, 2, {{score_load_bank, 0}, {-3, 0}}, {-1, 1}},
    {score_load_calls_length, 1, {{score_load_bank, 0}}, {-1, 11}},
    {score_load_calls_kind, 1, {{-1, 0}}, {-1, 2}},
    {score_load_calls_integer, 3, {{score_load_bank, 0}, {-3, 0}, {-1, 4}}, {-1, 7}},
    {score_load_calls_team, 3, {{-2, 0}, {score_load_game, 11668}, {-1, 7}}, {-1, 0}},
};
// End of reference cases thyhnjxnrk.

// Reference cases, generated: set mmzktxqytr, 4 cases. Do not edit by hand.
enum ScoreSaveBuffer : int8_t {
    score_save_game,
    score_save_info,
    score_save_pool,
    score_save_bank
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ScoreSaveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ScoreSaveCase {
    ScoreSaveRef store{};
    ScoreSaveRef game_first_info{};
    ScoreSaveRef game_first_pool{};
    ScoreSaveRef game_info{};
    ScoreSaveRef game_pool{};
    uint8_t game_status{};
    uint8_t game_absent{};
    uint8_t game_watcher{};
    uint8_t game_custom{};
    uint8_t game_human{};
    int32_t game_sides{};
    uint8_t game_side[6]{};
    uint8_t game_name[5]{};
    uint32_t game_clock[8]{};
    uint8_t game_allied[11]{};
    uint32_t game_update{};
    uint32_t game_outcome{};
    uint16_t game_kills{};
    uint16_t game_losses{};
    uint32_t game_score{};
    uint8_t info_side{};
    uint8_t info_colour{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_cap{};
    /// Bit pattern.
    uint32_t pool_gate{};
    /// Bit pattern.
    uint64_t pool_total{};
    /// Bit pattern.
    uint64_t pool_wasted{};
    ScoreSaveRef match{};
    /// Index into score_save_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ScoreSaveCase score_save_cases[] = {
    {{score_save_bank, 0},
     {-1, 0},
     {-1, 0},
     {score_save_info, 0},
     {score_save_pool, 0},
     2u,
     0u,
     5u,
     133u,
     6u,
     2,
     {65u, 122u, 118u, 101u, 114u, 90u},
     {65u, 108u, 112u, 104u, 97u},
     {111u, 222u, 333u, 444u, 555u, 2147549184u, 666u, 777u},
     {0u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u},
     1234u,
     4567u,
     65534u,
     32768u,
     2147483658u,
     1u,
     3u,
     0x42870000u,
     0x42040000u,
     0x414c0000u,
     0x3ff1000000000000ull,
     0x4019800000000000ull,
     {score_save_game, 0},
     0,
     25},
    {{score_save_bank, 0},
     {-1, 0},
     {-1, 0},
     {score_save_info, 0},
     {score_save_pool, 0},
     2u,
     0u,
     5u,
     251u,
     6u,
     2,
     {65u, 122u, 118u, 101u, 114u, 90u},
     {65u, 108u, 112u, 104u, 97u},
     {111u, 222u, 333u, 444u, 555u, 2147549184u, 666u, 777u},
     {0u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u},
     1234u,
     4567u,
     65534u,
     32768u,
     2147483658u,
     1u,
     3u,
     0x42870000u,
     0x42040000u,
     0x414c0000u,
     0x3ff1000000000000ull,
     0x4019800000000000ull,
     {score_save_game, 0},
     25,
     22},
    {{score_save_bank, 0},
     {-1, 0},
     {-1, 0},
     {score_save_info, 0},
     {score_save_pool, 0},
     1u,
     0u,
     5u,
     133u,
     6u,
     2,
     {65u, 122u, 118u, 101u, 114u, 90u},
     {65u, 108u, 112u, 104u, 97u},
     {111u, 222u, 333u, 444u, 555u, 2147549184u, 666u, 777u},
     {0u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u},
     1234u,
     4567u,
     65534u,
     32768u,
     2147483658u,
     1u,
     3u,
     0x42870000u,
     0x42040000u,
     0x414c0000u,
     0x3ff1000000000000ull,
     0x4019800000000000ull,
     {score_save_game, 0},
     47,
     24},
    {{score_save_bank, 0},
     {score_save_info, 0},
     {score_save_pool, 0},
     {score_save_info, 0},
     {score_save_pool, 0},
     0u,
     3u,
     5u,
     133u,
     6u,
     2,
     {65u, 122u, 118u, 101u, 114u, 90u},
     {65u, 108u, 112u, 104u, 97u},
     {111u, 222u, 333u, 444u, 555u, 2147549184u, 666u, 777u},
     {0u, 0u, 1u, 0u, 0u, 1u, 0u, 0u, 0u, 0u, 0u},
     1234u,
     4567u,
     65534u,
     32768u,
     2147483658u,
     1u,
     3u,
     0x42870000u,
     0x42040000u,
     0x414c0000u,
     0x3ff1000000000000ull,
     0x4019800000000000ull,
     {score_save_game, 0},
     71,
     24},
};

enum ScoreSaveCalled : uint8_t {
    score_save_calls_account,
    score_save_calls_blob,
    score_save_calls_kind,
    score_save_calls_integer,
    score_save_calls_text,
    score_save_calls_real,
    score_save_calls_write,
    score_save_calls_team
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ScoreSaveCall {
    ScoreSaveCalled called{};
    uint8_t argument_count{};
    ScoreSaveRef arguments[4]{};
    ScoreSaveRef result{};
};

inline constexpr ScoreSaveCall score_save_calls[] = {
    {score_save_calls_account, 2, {{score_save_bank, 0}, {-3, 0}}, {-1, 0}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 6}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {score_save_calls_blob, 2, {{score_save_bank, 0}, {-3, 0}}, {-1, 0}},
    {score_save_calls_write,
     3,
     {{score_save_bank, 0}, {score_save_game, 106292}, {-1, 32}},
     {-1, 32}},
    {score_save_calls_account, 2, {{score_save_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 4294967294}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 4294934528}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 2147483658}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 1234}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 4567}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 2}}, {-1, 1}},
    {score_save_calls_kind, 1, {{-1, 0}}, {-1, 2}},
    {score_save_calls_text, 3, {{score_save_bank, 0}, {-3, 0}, {score_save_game, 11752}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 3}}, {-1, 1}},
    {score_save_calls_text, 3, {{score_save_bank, 0}, {-3, 0}, {score_save_game, 12632}}, {-1, 1}},
    {score_save_calls_real, 4, {{score_save_bank, 0}, {-3, 0}, {-1, 0}, {-1, 1079042048}}, {-1, 1}},
    {score_save_calls_real, 4, {{score_save_bank, 0}, {-3, 0}, {-1, 0}, {-1, 1076461568}}, {-1, 1}},
    {score_save_calls_real, 4, {{score_save_bank, 0}, {-3, 0}, {-1, 0}, {-1, 1072758784}}, {-1, 1}},
    {score_save_calls_real, 4, {{score_save_bank, 0}, {-3, 0}, {-1, 0}, {-1, 1075412992}}, {-1, 1}},
    {score_save_calls_blob, 2, {{score_save_bank, 0}, {-3, 0}}, {-1, 0}},
    {score_save_calls_write,
     3,
     {{score_save_bank, 0}, {score_save_game, 11840}, {-1, 11}},
     {-1, 11}},
    {score_save_calls_kind, 1, {{-1, 0}}, {-1, 2}},
    {score_save_calls_team, 2, {{-2, 0}, {score_save_game, 11668}}, {-1, 243}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 243}}, {-1, 1}},
    {score_save_calls_account, 2, {{score_save_bank, 0}, {-3, 0}}, {-1, 0}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 6}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {score_save_calls_blob, 2, {{score_save_bank, 0}, {-3, 0}}, {-1, 0}},
    {score_save_calls_write,
     3,
     {{score_save_bank, 0}, {score_save_game, 106292}, {-1, 32}},
     {-1, 32}},
    {score_save_calls_account, 2, {{score_save_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 4294967294}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 4294934528}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 2147483658}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 1234}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 4567}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 2}}, {-1, 1}},
    {score_save_calls_kind, 1, {{-1, 0}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 3}}, {-1, 1}},
    {score_save_calls_text, 3, {{score_save_bank, 0}, {-3, 0}, {score_save_game, 12632}}, {-1, 1}},
    {score_save_calls_real, 4, {{score_save_bank, 0}, {-3, 0}, {-1, 0}, {-1, 1079042048}}, {-1, 1}},
    {score_save_calls_real, 4, {{score_save_bank, 0}, {-3, 0}, {-1, 0}, {-1, 1076461568}}, {-1, 1}},
    {score_save_calls_real, 4, {{score_save_bank, 0}, {-3, 0}, {-1, 0}, {-1, 1072758784}}, {-1, 1}},
    {score_save_calls_real, 4, {{score_save_bank, 0}, {-3, 0}, {-1, 0}, {-1, 1075412992}}, {-1, 1}},
    {score_save_calls_blob, 2, {{score_save_bank, 0}, {-3, 0}}, {-1, 0}},
    {score_save_calls_write,
     3,
     {{score_save_bank, 0}, {score_save_game, 11840}, {-1, 11}},
     {-1, 11}},
    {score_save_calls_kind, 1, {{-1, 0}}, {-1, 1}},
    {score_save_calls_account, 2, {{score_save_bank, 0}, {-3, 0}}, {-1, 0}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 6}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {score_save_calls_blob, 2, {{score_save_bank, 0}, {-3, 0}}, {-1, 0}},
    {score_save_calls_write,
     3,
     {{score_save_bank, 0}, {score_save_game, 106292}, {-1, 32}},
     {-1, 32}},
    {score_save_calls_account, 2, {{score_save_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 4294967294}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 4294934528}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 2147483658}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 1234}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 4567}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {score_save_calls_kind, 1, {{-1, 0}}, {-1, 2}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 3}}, {-1, 1}},
    {score_save_calls_text, 3, {{score_save_bank, 0}, {-3, 0}, {score_save_game, 12632}}, {-1, 1}},
    {score_save_calls_real, 4, {{score_save_bank, 0}, {-3, 0}, {-1, 0}, {-1, 1079042048}}, {-1, 1}},
    {score_save_calls_real, 4, {{score_save_bank, 0}, {-3, 0}, {-1, 0}, {-1, 1076461568}}, {-1, 1}},
    {score_save_calls_real, 4, {{score_save_bank, 0}, {-3, 0}, {-1, 0}, {-1, 1072758784}}, {-1, 1}},
    {score_save_calls_real, 4, {{score_save_bank, 0}, {-3, 0}, {-1, 0}, {-1, 1075412992}}, {-1, 1}},
    {score_save_calls_blob, 2, {{score_save_bank, 0}, {-3, 0}}, {-1, 0}},
    {score_save_calls_write,
     3,
     {{score_save_bank, 0}, {score_save_game, 11840}, {-1, 11}},
     {-1, 11}},
    {score_save_calls_kind, 1, {{-1, 0}}, {-1, 2}},
    {score_save_calls_team, 2, {{-2, 0}, {score_save_game, 11668}}, {-1, 243}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 243}}, {-1, 1}},
    {score_save_calls_account, 2, {{score_save_bank, 0}, {-3, 0}}, {-1, 0}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 6}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {score_save_calls_blob, 2, {{score_save_bank, 0}, {-3, 0}}, {-1, 0}},
    {score_save_calls_write,
     3,
     {{score_save_bank, 0}, {score_save_game, 106292}, {-1, 32}},
     {-1, 32}},
    {score_save_calls_account, 2, {{score_save_bank, 0}, {-2, 0}}, {-1, 0}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 3}}, {-1, 1}},
    {score_save_calls_kind, 1, {{-1, 0}}, {-1, 3}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 3}}, {-1, 1}},
    {score_save_calls_text, 3, {{score_save_bank, 0}, {-3, 0}, {score_save_game, 12632}}, {-1, 1}},
    {score_save_calls_real, 4, {{score_save_bank, 0}, {-3, 0}, {-1, 0}, {-1, 1079042048}}, {-1, 1}},
    {score_save_calls_real, 4, {{score_save_bank, 0}, {-3, 0}, {-1, 0}, {-1, 1076461568}}, {-1, 1}},
    {score_save_calls_real, 4, {{score_save_bank, 0}, {-3, 0}, {-1, 0}, {-1, 1072758784}}, {-1, 1}},
    {score_save_calls_real, 4, {{score_save_bank, 0}, {-3, 0}, {-1, 0}, {-1, 1075412992}}, {-1, 1}},
    {score_save_calls_blob, 2, {{score_save_bank, 0}, {-3, 0}}, {-1, 0}},
    {score_save_calls_write,
     3,
     {{score_save_bank, 0}, {score_save_game, 9392}, {-1, 11}},
     {-1, 11}},
    {score_save_calls_kind, 1, {{-1, 0}}, {-1, 3}},
    {score_save_calls_team, 2, {{-2, 0}, {score_save_game, 9220}}, {-1, 243}},
    {score_save_calls_integer, 3, {{score_save_bank, 0}, {-3, 0}, {-1, 243}}, {-1, 1}},
};
// End of reference cases mmzktxqytr.

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsPlayerInfo;
using oa::kingdoms::KingdomsPlayerPool;

struct ScoreState {
    KingdomsGame game{};
    KingdomsPlayerInfo info{};
    KingdomsPlayerPool pool{};
    int32_t kind{};
    int kind_calls{};
    int team_calls{};
    uint8_t team{};
    const KingdomsPlayer* team_player{};

    PlayerScoreHooks hooks() {
        return {
            this,
            [](void* context, uint32_t ref) -> KingdomsPlayerInfo& {
                OA_CHECK(ref == 1);
                return static_cast<ScoreState*>(context)->info;
            },
            [](void* context, uint32_t ref) -> KingdomsPlayerPool& {
                OA_CHECK(ref == 2);
                return static_cast<ScoreState*>(context)->pool;
            },
            [](void* context, uint32_t mission) {
                OA_CHECK(mission == 0);
                auto& state = *static_cast<ScoreState*>(context);
                ++state.kind_calls;
                return state.kind;
            },
            [](void* context, KingdomsPlayer& player, uint8_t team) {
                auto& state = *static_cast<ScoreState*>(context);
                ++state.team_calls;
                state.team = team;
                state.team_player = &player;
            },
            [](void* context, const KingdomsPlayer& player) {
                auto& state = *static_cast<ScoreState*>(context);
                ++state.team_calls;
                state.team_player = &player;
                return state.team;
            },
        };
    }

    template <class Case>
    void prepare(const Case& data) {
        game.players[0].status = data.game_absent;
        game.players[0].player_info = data.game_first_info.buffer == -1 ? 0 : 1;
        game.players[0].float_object = data.game_first_pool.buffer == -1 ? 0 : 2;
        game.players[10].status = data.game_watcher;
        game.send_enable = data.game_custom;
        game.local_seat = data.game_human;
        game.side_count = data.game_sides;
        std::memcpy(game.sides[1].name, data.game_side, sizeof data.game_side);
        std::memcpy(
            reinterpret_cast<uint8_t*>(&game) + offsetof(KingdomsGame, last_clock),
            data.game_clock,
            sizeof data.game_clock
        );
        auto& player = game.players[9];
        player.player_info = static_cast<uint32_t>(data.game_info.buffer);
        player.float_object = static_cast<uint32_t>(data.game_pool.buffer);
        player.status = data.game_status;
        std::memcpy(player.name, data.game_name, sizeof data.game_name);
        std::memcpy(player.allied, data.game_allied, sizeof data.game_allied);
        player.schedule_tick = data.game_update;
        player.win_lose_tick = data.game_outcome;
        player.kills = data.game_kills;
        player.losses = data.game_losses;
        player.score = data.game_score;
        info.side = data.info_side;
        info.colour = data.info_colour;
        pool.level = std::bit_cast<float>(data.pool_level);
        pool.cap = std::bit_cast<float>(data.pool_cap);
        pool.gate = std::bit_cast<float>(data.pool_gate);
        pool.total = std::bit_cast<double>(data.pool_total);
        pool.wasted = std::bit_cast<double>(data.pool_wasted);
    }
};

constexpr const char* score_reals[] = {
    "Mogrium", "MogriumSpecialLimit", "MogriumProduced", "MogriumWasted"
};

void test_score_load() {
    constexpr const char* accounts[] = {
        "Players",
        "Player0",
        "Player1",
        "Player2",
        "Player3",
        "Player4",
        "Player5",
        "Player6",
        "Player7",
        "Player8",
        "Player9"
    };
    constexpr const char* fields[] = {
        "Human Player",
        "Custom Scoring",
        "Kills",
        "Losses",
        "Score",
        "UpdateTime",
        "WinLoseTime",
        "Logo",
        "Team"
    };
    for (const auto& data : score_load_cases) {
        ScoreState state{};
        state.prepare(data);
        auto expected = state;
        uint8_t* buffers[] = {
            reinterpret_cast<uint8_t*>(&expected.game),
            reinterpret_cast<uint8_t*>(&expected.info),
            reinterpret_cast<uint8_t*>(&expected.pool)
        };
        for (auto change :
             std::span(score_load_changes).subspan(data.first_change, data.change_count))
            buffers[change.buffer][change.offset] = change.value;

        sb::Bank bank{};
        OA_CHECK(sb::bank_reset(&bank));
        int field = 0;
        int real = 0;
        size_t account = 0;
        int team_calls = 0;
        int kind_calls = 0;
        int64_t team = 0;
        const uint64_t reals[] = {
            data.bank_real0, data.bank_real1, data.bank_real2, data.bank_real3
        };
        for (const auto& call :
             std::span(score_load_calls).subspan(data.first_call, data.call_count)) {
            const int64_t value = call.result.offset;
            switch (call.called) {
            case score_load_calls_account:
                OA_CHECK(account < std::size(accounts));
                if (value != 0 && account < std::size(accounts))
                    sb::bank_open_account(&bank, accounts[account]);
                ++account;
                break;
            case score_load_calls_integer:
                if (call.arguments[2].offset != value)
                    OA_CHECK(sb::bank_set_int(&bank, fields[field], static_cast<int32_t>(value)));
                ++field;
                break;
            case score_load_calls_blob:
                sb::bank_open_blob_name(&bank, account == 1 ? "GameTime" : "Alliances");
                if (account == 1)
                    sb::bank_blob_write(&bank, data.payload_clock, sizeof data.payload_clock);
                sb::bank_blob_seek(&bank, 0);
                break;
            case score_load_calls_text:
                if (call.result.buffer == score_load_side) {
                    char side[7]{};
                    std::memcpy(side, data.side_name, sizeof data.side_name);
                    OA_CHECK(sb::bank_set_text(&bank, "Side", side));
                }
                break;
            case score_load_calls_real_index:
                if (value < 4)
                    OA_CHECK(
                        sb::bank_set_real(
                            &bank, score_reals[real], std::bit_cast<double>(reals[value])
                        )
                    );
                ++real;
                break;
            case score_load_calls_length: {
                uint8_t row[12]{};
                std::memcpy(row, data.payload_allied, sizeof data.payload_allied);
                sb::bank_blob_write(&bank, row, static_cast<uint32_t>(value));
                sb::bank_blob_seek(&bank, 0);
                break;
            }
            case score_load_calls_kind:
                state.kind = static_cast<int32_t>(value);
                ++kind_calls;
                break;
            case score_load_calls_team:
                ++team_calls;
                team = call.arguments[2].offset;
                break;
            }
        }
        OA_CHECK(account == std::size(accounts));
        save_read_player_scores(state.game, bank, state.hooks());
        OA_CHECK(std::memcmp(&state.game, &expected.game, sizeof state.game) == 0);
        OA_CHECK(std::memcmp(&state.info, &expected.info, sizeof state.info) == 0);
        OA_CHECK(std::memcmp(&state.pool, &expected.pool, sizeof state.pool) == 0);
        OA_CHECK(state.kind_calls == kind_calls);
        OA_CHECK(state.team_calls == team_calls);
        OA_CHECK(state.team == team);
        if (team_calls)
            OA_CHECK(state.team_player == &state.game.players[9]);
        OA_CHECK(bank.accounts->count == 11);
        OA_CHECK(bank.accounts->open == 1);
        // Only Players and the last seat existed before the read.
        if (bank.accounts->count == 11) {
            for (size_t i = 2; i < std::size(accounts); ++i)
                OA_CHECK(std::strcmp(bank.accounts->items[i].name, accounts[i - 1]) == 0);
        }
        sb::bank_destroy(&bank);
    }
}

/// Checks the optional recipient mask independently in both directions.
void test_mana_recipients() {
    ScoreState state{};
    auto& player = state.game.players[0];
    player.status = 1;
    player.player_info = 1;
    player.float_object = 2;
    player.share_with[1] = player.share_with[9] = 1;
    sb::Bank bank{};
    OA_CHECK(sb::bank_reset(&bank));
    save_write_player_scores(state.game, bank, state.hooks());
    OA_CHECK(sb::bank_open_account(&bank, "Player0"));
    OA_CHECK(sb::bank_get_int(&bank, "AutoShareMana", 0) == 514);
    OA_CHECK(sb::bank_set_int(&bank, "AutoShareMana", 4));
    save_read_player_scores(state.game, bank, state.hooks());
    for (size_t seat = 0; seat < std::size(player.share_with); ++seat)
        OA_CHECK(player.share_with[seat] == (seat == 2));
    player.share_with[2] = 0;
    save_write_player_scores(state.game, bank, state.hooks());
    OA_CHECK(sb::bank_open_account(&bank, "Player0"));
    OA_CHECK(sb::bank_get_int(&bank, "AutoShareMana", 0) == 0);
    sb::bank_destroy(&bank);
}

void test_score_save() {
    constexpr const char* players[] = {"Player9", "Player9", "Player9", "Player0"};
    static_assert(std::size(players) == std::size(score_save_cases));
    size_t index = 0;
    constexpr const char* integers[] = {
        "Human Player",
        "Custom Scoring",
        "Kills",
        "Losses",
        "Score",
        "UpdateTime",
        "WinLoseTime",
        "Controller",
        "Logo",
        "Team"
    };
    for (const auto& data : score_save_cases) {
        ScoreState state{};
        state.prepare(data);
        const auto calls = std::span(score_save_calls).subspan(data.first_call, data.call_count);
        int kind_calls = 0;
        int team_calls = 0;
        for (const auto& call : calls) {
            if (call.called == score_save_calls_kind) {
                ++kind_calls;
                state.kind = static_cast<int32_t>(call.result.offset);
            } else if (call.called == score_save_calls_team) {
                ++team_calls;
                state.team = static_cast<uint8_t>(call.result.offset);
            }
        }
        sb::Bank bank{};
        OA_CHECK(sb::bank_reset(&bank));
        const auto before = state.game;
        save_write_player_scores(state.game, bank, state.hooks());
        OA_CHECK(std::memcmp(&state.game, &before, sizeof before) == 0);
        OA_CHECK(state.kind_calls == kind_calls);
        OA_CHECK(state.team_calls == team_calls);
        OA_CHECK(bank.accounts->count == 2);
        int account = -1;
        int field = 0;
        int integer = 0;
        int real = 0;
        const char* player_account = players[index++];
        const auto* bytes = reinterpret_cast<const uint8_t*>(&before);
        for (const auto& call : calls) {
            if (call.called == score_save_calls_account) {
                ++account;
                field = 0;
            }
            if (account >= bank.accounts->count)
                break;
            const auto& saved = bank.accounts->items[account];
            switch (call.called) {
            case score_save_calls_account:
                OA_CHECK(std::strcmp(saved.name, account == 0 ? "Players" : player_account) == 0);
                OA_CHECK(saved.blob_count == 1);
                break;
            case score_save_calls_team:
                OA_CHECK(
                    reinterpret_cast<const uint8_t*>(state.team_player) ==
                    reinterpret_cast<const uint8_t*>(&state.game) + call.arguments[1].offset
                );
                break;
            case score_save_calls_blob:
                if (saved.blob_count)
                    OA_CHECK(
                        std::strcmp(saved.blobs[0].name, account == 0 ? "GameTime" : "Alliances") ==
                        0
                    );
                break;
            case score_save_calls_write:
                if (saved.blob_count) {
                    const auto& blob = saved.blobs[0];
                    OA_CHECK(blob.size == call.arguments[2].offset);
                    OA_CHECK(blob.position == call.result.offset);
                    if (blob.size == call.arguments[2].offset)
                        OA_CHECK(
                            std::memcmp(
                                blob.data,
                                bytes + call.arguments[1].offset,
                                static_cast<size_t>(blob.size)
                            ) == 0
                        );
                }
                break;
            case score_save_calls_integer:
            case score_save_calls_real:
            case score_save_calls_text: {
                OA_CHECK(field < saved.field_count);
                if (field >= saved.field_count)
                    break;
                const auto& target = saved.fields[field++];
                if (call.called == score_save_calls_integer) {
                    OA_CHECK(std::strcmp(target.name, integers[integer++]) == 0);
                    OA_CHECK(target.type == sb::BankFieldType::integer);
                    OA_CHECK(static_cast<uint32_t>(target.integer) == call.arguments[2].offset);
                } else if (call.called == score_save_calls_real) {
                    OA_CHECK(std::strcmp(target.name, score_reals[real++]) == 0);
                    OA_CHECK(target.type == sb::BankFieldType::real);
                    const auto bits = std::bit_cast<uint64_t>(target.real);
                    OA_CHECK(static_cast<uint32_t>(bits) == call.arguments[2].offset);
                    OA_CHECK(static_cast<uint32_t>(bits >> 32) == call.arguments[3].offset);
                } else {
                    const auto* text =
                        reinterpret_cast<const char*>(bytes + call.arguments[2].offset);
                    OA_CHECK(
                        std::strcmp(
                            target.name, text == before.players[9].name ? "Name" : "Side"
                        ) == 0
                    );
                    OA_CHECK(target.type == sb::BankFieldType::text);
                    OA_CHECK(target.text && std::strcmp(target.text, text) == 0);
                }
                break;
            }
            case score_save_calls_kind:
                break;
            }
        }
        if (bank.accounts->count == 2)
            OA_CHECK(field == bank.accounts->items[1].field_count);
        sb::bank_destroy(&bank);
    }
}

#ifndef _WIN32
/// Checks an owner's invalid input in a child so the other cases can still run.
template <class Operation>
void expect_save_stop(Operation operation) {
    const pid_t child = fork();
    OA_CHECK(child >= 0);
    if (child == 0) {
        std::signal(SIGABRT, [](int) { _exit(77); });
        operation();
        _exit(1);
    }
    if (child > 0) {
        int status = 0;
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 77);
    }
}

void check_owner_bounds() {
    // Two short counted strings fit exactly in 66 bytes.
    MissionRowCase item{};
    item.storage.bytes = std::span(item.text).first(66);
    save_init_empty_blank_record(item.row, item.storage);
    OA_CHECK(item.storage.used == 66);
    expect_save_stop([] {
        MissionRowCase row{};
        row.storage.bytes = std::span(row.text).first(65);
        save_init_empty_blank_record(row.row, row.storage);
    });
    for (uint32_t index : {0u, 1u, 2u}) {
        expect_save_stop([index] {
            MissionRowCase row{};
            row.storage.used = 2;
            oa::kingdoms::KingdomsStringObject name{};
            name.characters = row.storage.first + index;
            name.length = 1;
            MissionHeaderCase state{};
            state.entry = &row;
            save_read_campaign_mission(
                row.row, row.storage, name, nullptr, {&state, MissionHeaderCase::open}
            );
        });
    }
    expect_save_stop([] {
        ScoreState state{};
        state.game.players[0].status = 2;
        state.game.players[0].player_info = 1;
        state.game.players[0].float_object = 2;
        state.info.side = 16;
        sb::Bank bank{};
        OA_CHECK(sb::bank_reset(&bank));
        save_write_player_scores(state.game, bank, state.hooks());
        sb::bank_destroy(&bank);
    });
    expect_save_stop([] {
        KingdomsGame game{};
        game.unit_array_begin = 1;
        game.unit_array_end = 313;
        KingdomsUnit unit{};
        sb::Bank bank{};
        OA_CHECK(sb::bank_reset(&bank));
        save_write_units(bank, game, {&unit, 1}, {});
        sb::bank_destroy(&bank);
    });
}
#endif

namespace unit_cases {

using namespace oa::kingdoms;
namespace squads = oa::kingdoms::sim::ai::squads;

// Reference cases, generated: set mgkqqgvhrm, 7 cases. Do not edit by hand.
enum ReadUnitsBuffer : int8_t { read_units_account };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadUnitsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadUnitsCase {
    const char* name{};
    ReadUnitsRef bank{};
    /// Index into read_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadUnitsCase read_units_cases[] = {
    {"no account", {read_units_account, 0}, 0, 1},
    {"other version", {read_units_account, 0}, 1, 2},
    {"later version", {read_units_account, 0}, 3, 2},
    {"no units", {read_units_account, 0}, 5, 3},
    {"negative count", {read_units_account, 0}, 8, 3},
    {"sparse and short", {read_units_account, 0}, 11, 25},
    {"legacy only", {read_units_account, 0}, 36, 7},
};

enum ReadUnitsCalled : uint8_t {
    read_units_calls_open,
    read_units_calls_field,
    read_units_calls_blob,
    read_units_calls_seek,
    read_units_calls_read,
    read_units_calls_resolve
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadUnitsCall {
    ReadUnitsCalled called{};
    uint8_t argument_count{};
    ReadUnitsRef arguments[3]{};
    ReadUnitsRef result{};
};

inline constexpr ReadUnitsCall read_units_calls[] = {
    {read_units_calls_open, 2, {{read_units_account, 0}, {-3, 0}}, {-1, 0}},
    {read_units_calls_open, 2, {{read_units_account, 0}, {-3, 0}}, {-1, 1}},
    {read_units_calls_field, 3, {{read_units_account, 0}, {-3, 0}, {-1, 0}}, {-1, 43}},
    {read_units_calls_open, 2, {{read_units_account, 0}, {-3, 0}}, {-1, 1}},
    {read_units_calls_field, 3, {{read_units_account, 0}, {-3, 0}, {-1, 0}}, {-1, 45}},
    {read_units_calls_open, 2, {{read_units_account, 0}, {-3, 0}}, {-1, 1}},
    {read_units_calls_field, 3, {{read_units_account, 0}, {-3, 0}, {-1, 0}}, {-1, 44}},
    {read_units_calls_field, 3, {{read_units_account, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {read_units_calls_open, 2, {{read_units_account, 0}, {-3, 0}}, {-1, 1}},
    {read_units_calls_field, 3, {{read_units_account, 0}, {-3, 0}, {-1, 0}}, {-1, 44}},
    {read_units_calls_field, 3, {{read_units_account, 0}, {-3, 0}, {-1, 0}}, {-1, 4294967295}},
    {read_units_calls_open, 2, {{read_units_account, 0}, {-3, 0}}, {-1, 1}},
    {read_units_calls_field, 3, {{read_units_account, 0}, {-3, 0}, {-1, 0}}, {-1, 44}},
    {read_units_calls_field, 3, {{read_units_account, 0}, {-3, 0}, {-1, 0}}, {-1, 7}},
    {read_units_calls_blob, 2, {{read_units_account, 0}, {-1, 0}}, {-1, 1}},
    {read_units_calls_seek, 2, {{read_units_account, 0}, {-1, 0}}, {-1, 0}},
    {read_units_calls_read, 3, {{read_units_account, 0}, {-2, 0}, {-1, 235}}, {-1, 235}},
    {read_units_calls_resolve, 2, {{-1, 305441730}, {read_units_account, 0}}, {-1, 0}},
    {read_units_calls_blob, 2, {{read_units_account, 0}, {-1, 1}}, {-1, 0}},
    {read_units_calls_blob, 2, {{read_units_account, 0}, {-1, 2}}, {-1, 1}},
    {read_units_calls_seek, 2, {{read_units_account, 0}, {-1, 0}}, {-1, 0}},
    {read_units_calls_read, 3, {{read_units_account, 0}, {-2, 0}, {-1, 235}}, {-1, 232}},
    {read_units_calls_blob, 2, {{read_units_account, 0}, {-1, 3}}, {-1, 1}},
    {read_units_calls_seek, 2, {{read_units_account, 0}, {-1, 0}}, {-1, 0}},
    {read_units_calls_read, 3, {{read_units_account, 0}, {-2, 0}, {-1, 235}}, {-1, 233}},
    {read_units_calls_resolve, 2, {{-1, 305397760}, {read_units_account, 0}}, {-1, 0}},
    {read_units_calls_blob, 2, {{read_units_account, 0}, {-1, 4}}, {-1, 1}},
    {read_units_calls_seek, 2, {{read_units_account, 0}, {-1, 0}}, {-1, 0}},
    {read_units_calls_read, 3, {{read_units_account, 0}, {-2, 0}, {-1, 235}}, {-1, 234}},
    {read_units_calls_blob, 2, {{read_units_account, 0}, {-1, 5}}, {-1, 1}},
    {read_units_calls_seek, 2, {{read_units_account, 0}, {-1, 0}}, {-1, 0}},
    {read_units_calls_read, 3, {{read_units_account, 0}, {-2, 0}, {-1, 235}}, {-1, 1}},
    {read_units_calls_blob, 2, {{read_units_account, 0}, {-1, 6}}, {-1, 1}},
    {read_units_calls_seek, 2, {{read_units_account, 0}, {-1, 0}}, {-1, 0}},
    {read_units_calls_read, 3, {{read_units_account, 0}, {-2, 0}, {-1, 235}}, {-1, 235}},
    {read_units_calls_resolve, 2, {{-1, 305441730}, {read_units_account, 0}}, {-1, 0}},
    {read_units_calls_open, 2, {{read_units_account, 0}, {-3, 0}}, {-1, 1}},
    {read_units_calls_field, 3, {{read_units_account, 0}, {-3, 0}, {-1, 0}}, {-1, 44}},
    {read_units_calls_field, 3, {{read_units_account, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {read_units_calls_blob, 2, {{read_units_account, 0}, {-1, 0}}, {-1, 1}},
    {read_units_calls_seek, 2, {{read_units_account, 0}, {-1, 0}}, {-1, 0}},
    {read_units_calls_read, 3, {{read_units_account, 0}, {-2, 0}, {-1, 235}}, {-1, 233}},
    {read_units_calls_resolve, 2, {{-1, 305397760}, {read_units_account, 0}}, {-1, 0}},
};

// End of reference cases mgkqqgvhrm.
// Reference cases, generated: set rxyrjknwxv, 7 cases. Do not edit by hand.
enum WriteUnitsBuffer : int8_t {
    write_units_account,
    write_units_game,
    write_units_slots,
    write_units_queue,
    write_units_kind,
    write_units_model,
    write_units_script,
    write_units_motion,
    write_units_player,
    write_units_shortname
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteUnitsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WriteUnitsCase {
    const char* name{};
    WriteUnitsRef bank{};
    WriteUnitsRef game_begin{};
    WriteUnitsRef game_end{};
    uint16_t slots_slot{};
    uint32_t slots_flags{};
    int8_t slots_tracks{};
    uint32_t slots_tail{};
    WriteUnitsRef slots_carrier{};
    WriteUnitsRef slots_credit{};
    WriteUnitsRef slots_defn{};
    WriteUnitsRef slots_script{};
    WriteUnitsRef slots_model{};
    WriteUnitsRef slots_seat{};
    int32_t slots_squad{};
    WriteUnitsRef slots_orders{};
    WriteUnitsRef slots_repeat{};
    WriteUnitsRef slots_motion{};
    WriteUnitsRef slots_follow_def{};
    WriteUnitsRef slots_follow_script{};
    WriteUnitsRef slots_follow_seat{};
    WriteUnitsRef queue_next{};
    uint8_t model_silhouette{};
    WriteUnitsRef match{};
    /// Index into write_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WriteUnitsCase write_units_cases[] = {
    {"empty range",
     {write_units_account, 0},
     {write_units_slots, 312},
     {write_units_slots, 0},
     43981u,
     16777216u,
     0,
     2u,
     {write_units_slots, 0},
     {-1, 0},
     {write_units_kind, 0},
     {write_units_script, 0},
     {write_units_model, 0},
     {write_units_player, 0},
     0,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {write_units_queue, 114},
     1u,
     {write_units_game, 0},
     0,
     1},
    {"only vacant",
     {write_units_account, 0},
     {write_units_slots, 0},
     {write_units_slots, 312},
     43981u,
     0u,
     7,
     2u,
     {write_units_slots, 0},
     {-1, 0},
     {write_units_kind, 0},
     {write_units_script, 0},
     {write_units_model, 0},
     {write_units_player, 0},
     0,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {write_units_queue, 114},
     1u,
     {write_units_game, 0},
     1,
     1},
    {"unattached",
     {write_units_account, 0},
     {write_units_slots, 312},
     {write_units_slots, 312},
     43981u,
     3791650815u,
     7,
     2u,
     {write_units_slots, 0},
     {-1, 0},
     {write_units_kind, 0},
     {write_units_script, 0},
     {write_units_model, 0},
     {write_units_player, 0},
     0,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {write_units_queue, 114},
     1u,
     {write_units_game, 0},
     2,
     17},
    {"active and linked",
     {write_units_account, 0},
     {write_units_slots, 0},
     {write_units_slots, 312},
     43981u,
     3512052394u,
     3,
     253u,
     {write_units_slots, 624},
     {write_units_slots, 624},
     {write_units_kind, 0},
     {write_units_script, 0},
     {write_units_model, 0},
     {write_units_player, 0},
     3,
     {write_units_queue, 0},
     {write_units_queue, 228},
     {write_units_motion, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {write_units_queue, 114},
     1u,
     {write_units_game, 0},
     19,
     21},
    {"negative tracks",
     {write_units_account, 0},
     {write_units_slots, 312},
     {write_units_slots, 312},
     43981u,
     285212673u,
     -1,
     2u,
     {write_units_slots, 0},
     {-1, 0},
     {write_units_kind, 0},
     {write_units_script, 0},
     {write_units_model, 0},
     {write_units_player, 0},
     3,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {write_units_queue, 114},
     1u,
     {write_units_game, 0},
     40,
     17},
    {"two live slots",
     {write_units_account, 0},
     {write_units_slots, 312},
     {write_units_slots, 624},
     43981u,
     285212672u,
     1,
     2u,
     {write_units_slots, 0},
     {-1, 0},
     {write_units_kind, 0},
     {write_units_script, 0},
     {write_units_model, 0},
     {write_units_player, 0},
     0,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {write_units_shortname, 0},
     {write_units_script, 0},
     {write_units_player, 0},
     {write_units_queue, 114},
     1u,
     {write_units_game, 0},
     57,
     31},
    {"dying without silhouette",
     {write_units_account, 0},
     {write_units_slots, 312},
     {write_units_slots, 312},
     43981u,
     285212673u,
     -1,
     2u,
     {write_units_slots, 0},
     {-1, 0},
     {write_units_kind, 0},
     {write_units_script, 0},
     {write_units_model, 0},
     {write_units_player, 0},
     3,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {write_units_queue, 114},
     0u,
     {write_units_game, 0},
     88,
     17},
};

enum WriteUnitsCalled : uint8_t {
    write_units_calls_open,
    write_units_calls_named,
    write_units_calls_script,
    write_units_calls_order,
    write_units_calls_motion,
    write_units_calls_mana,
    write_units_calls_value,
    write_units_calls_formation,
    write_units_calls_numbered,
    write_units_calls_write,
    write_units_calls_field
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WriteUnitsCall {
    WriteUnitsCalled called{};
    uint8_t argument_count{};
    WriteUnitsRef arguments[4]{};
    WriteUnitsRef result{};
};

inline constexpr WriteUnitsCall write_units_calls[] = {
    {write_units_calls_open, 2, {{write_units_account, 0}, {-3, 0}}, {-1, 1}},
    {write_units_calls_open, 2, {{write_units_account, 0}, {-3, 0}}, {-1, 1}},
    {write_units_calls_open, 2, {{write_units_account, 0}, {-3, 0}}, {-1, 1}},
    {write_units_calls_named, 2, {{write_units_account, 0}, {-2, 0}}, {-1, 0}},
    {write_units_calls_script, 2, {{write_units_script, 0}, {write_units_account, 0}}, {-1, 0}},
    {write_units_calls_mana,
     3,
     {{write_units_slots, 528}, {write_units_slots, 312}, {write_units_account, 0}},
     {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 2}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 3}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 5}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 6}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 7}}, {-1, 0}},
    {write_units_calls_formation, 2, {{write_units_player, 0}, {-1, 0}}, {-1, 0}},
    {write_units_calls_numbered, 2, {{write_units_account, 0}, {-1, 0}}, {-1, 0}},
    {write_units_calls_write, 3, {{write_units_account, 0}, {-2, 0}, {-1, 235}}, {-1, 235}},
    {write_units_calls_field, 3, {{write_units_account, 0}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {write_units_calls_field, 3, {{write_units_account, 0}, {-3, 0}, {-1, 44}}, {-1, 1}},
    {write_units_calls_open, 2, {{write_units_account, 0}, {-3, 0}}, {-1, 1}},
    {write_units_calls_named, 2, {{write_units_account, 0}, {-2, 0}}, {-1, 0}},
    {write_units_calls_script, 2, {{write_units_script, 0}, {write_units_account, 0}}, {-1, 0}},
    {write_units_calls_order,
     4,
     {{write_units_queue, 0}, {write_units_slots, 312}, {write_units_account, 0}, {-2, 0}},
     {-1, 0}},
    {write_units_calls_order,
     4,
     {{write_units_queue, 114}, {write_units_slots, 312}, {write_units_account, 0}, {-2, 0}},
     {-1, 0}},
    {write_units_calls_order,
     4,
     {{write_units_queue, 228}, {write_units_slots, 312}, {write_units_account, 0}, {-2, 0}},
     {-1, 0}},
    {write_units_calls_motion,
     3,
     {{write_units_motion, 0}, {write_units_slots, 312}, {write_units_account, 0}},
     {-1, 0}},
    {write_units_calls_mana,
     3,
     {{write_units_slots, 528}, {write_units_slots, 312}, {write_units_account, 0}},
     {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 0}}, {-1, 1}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 1}}, {-1, 2}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 2}}, {-1, 3}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 3}}, {-1, 4}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 4}}, {-1, 5}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 5}}, {-1, 6}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 6}}, {-1, 7}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 7}}, {-1, 8}},
    {write_units_calls_formation, 2, {{write_units_player, 0}, {-1, 3}}, {-1, 3}},
    {write_units_calls_numbered, 2, {{write_units_account, 0}, {-1, 0}}, {-1, 0}},
    {write_units_calls_write, 3, {{write_units_account, 0}, {-2, 0}, {-1, 235}}, {-1, 235}},
    {write_units_calls_field, 3, {{write_units_account, 0}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {write_units_calls_field, 3, {{write_units_account, 0}, {-3, 0}, {-1, 44}}, {-1, 1}},
    {write_units_calls_open, 2, {{write_units_account, 0}, {-3, 0}}, {-1, 1}},
    {write_units_calls_named, 2, {{write_units_account, 0}, {-2, 0}}, {-1, 0}},
    {write_units_calls_script, 2, {{write_units_script, 0}, {write_units_account, 0}}, {-1, 0}},
    {write_units_calls_mana,
     3,
     {{write_units_slots, 528}, {write_units_slots, 312}, {write_units_account, 0}},
     {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 0}}, {-1, 1}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 1}}, {-1, 2}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 2}}, {-1, 3}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 3}}, {-1, 4}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 4}}, {-1, 5}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 5}}, {-1, 6}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 6}}, {-1, 7}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 7}}, {-1, 8}},
    {write_units_calls_formation, 2, {{write_units_player, 0}, {-1, 3}}, {-1, 2}},
    {write_units_calls_numbered, 2, {{write_units_account, 0}, {-1, 0}}, {-1, 0}},
    {write_units_calls_write, 3, {{write_units_account, 0}, {-2, 0}, {-1, 235}}, {-1, 235}},
    {write_units_calls_field, 3, {{write_units_account, 0}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {write_units_calls_field, 3, {{write_units_account, 0}, {-3, 0}, {-1, 44}}, {-1, 1}},
    {write_units_calls_open, 2, {{write_units_account, 0}, {-3, 0}}, {-1, 1}},
    {write_units_calls_named, 2, {{write_units_account, 0}, {-2, 0}}, {-1, 0}},
    {write_units_calls_script, 2, {{write_units_script, 0}, {write_units_account, 0}}, {-1, 0}},
    {write_units_calls_mana,
     3,
     {{write_units_slots, 528}, {write_units_slots, 312}, {write_units_account, 0}},
     {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 2}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 3}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 5}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 6}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 7}}, {-1, 0}},
    {write_units_calls_formation, 2, {{write_units_player, 0}, {-1, 0}}, {-1, 0}},
    {write_units_calls_numbered, 2, {{write_units_account, 0}, {-1, 0}}, {-1, 0}},
    {write_units_calls_write, 3, {{write_units_account, 0}, {-2, 0}, {-1, 235}}, {-1, 235}},
    {write_units_calls_named, 2, {{write_units_account, 0}, {-2, 0}}, {-1, 0}},
    {write_units_calls_script, 2, {{write_units_script, 0}, {write_units_account, 0}}, {-1, 0}},
    {write_units_calls_mana,
     3,
     {{write_units_slots, 840}, {write_units_slots, 624}, {write_units_account, 0}},
     {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 2}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 3}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 4}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 5}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 6}}, {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 0}, {-1, 7}}, {-1, 0}},
    {write_units_calls_formation, 2, {{write_units_player, 0}, {-1, 0}}, {-1, 0}},
    {write_units_calls_numbered, 2, {{write_units_account, 0}, {-1, 1}}, {-1, 0}},
    {write_units_calls_write, 3, {{write_units_account, 0}, {-2, 0}, {-1, 235}}, {-1, 235}},
    {write_units_calls_field, 3, {{write_units_account, 0}, {-3, 0}, {-1, 2}}, {-1, 1}},
    {write_units_calls_field, 3, {{write_units_account, 0}, {-3, 0}, {-1, 44}}, {-1, 1}},
    {write_units_calls_open, 2, {{write_units_account, 0}, {-3, 0}}, {-1, 1}},
    {write_units_calls_named, 2, {{write_units_account, 0}, {-2, 0}}, {-1, 0}},
    {write_units_calls_script, 2, {{write_units_script, 0}, {write_units_account, 0}}, {-1, 0}},
    {write_units_calls_mana,
     3,
     {{write_units_slots, 528}, {write_units_slots, 312}, {write_units_account, 0}},
     {-1, 0}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 0}}, {-1, 1}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 1}}, {-1, 2}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 2}}, {-1, 3}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 3}}, {-1, 4}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 4}}, {-1, 5}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 5}}, {-1, 6}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 6}}, {-1, 7}},
    {write_units_calls_value, 3, {{write_units_player, 0}, {-1, 3}, {-1, 7}}, {-1, 8}},
    {write_units_calls_formation, 2, {{write_units_player, 0}, {-1, 3}}, {-1, 2}},
    {write_units_calls_numbered, 2, {{write_units_account, 0}, {-1, 0}}, {-1, 0}},
    {write_units_calls_write, 3, {{write_units_account, 0}, {-2, 0}, {-1, 235}}, {-1, 235}},
    {write_units_calls_field, 3, {{write_units_account, 0}, {-3, 0}, {-1, 1}}, {-1, 1}},
    {write_units_calls_field, 3, {{write_units_account, 0}, {-3, 0}, {-1, 44}}, {-1, 1}},
};
// End of reference cases rxyrjknwxv.

/// Script, order, movement and mana names in call order across the unit saves.
constexpr std::string_view written_names[] = {
    "Script0",
    "uabcdacc",
    "Script0",
    "uabcdm0000",
    "uabcdm0001",
    "uabcdm0002",
    "uabcdmob",
    "uabcdacc",
    "Script0",
    "uabcdacc",
    "Script0",
    "uabcdacc",
    "Script1",
    "u002bacc",
    "Script0",
    "uabcdacc"
};

/// The complete byte sequences supplied to the numbered blob writes, in call order.
constexpr uint8_t written_units[][235] = {
    {0x42, 0x69, 0x73, 0x6f, 0x6e, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x04, 0xcd, 0xab, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xc0, 0xd0, 0xe0, 0xf0, 0xa1,
     0xb1, 0xc1, 0xd1, 0xef, 0x03, 0x29, 0x63, 0xcc, 0x00, 0xdd, 0x00, 0xee, 0x00, 0xea, 0x7f, 0x78,
     0x56, 0xde, 0xad, 0xbe, 0xef, 0x00, 0x00, 0x60, 0x40, 0x90, 0xa0, 0xb0, 0xc0, 0x20, 0x30, 0x40,
     0x50, 0x00, 0x00, 0x00, 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x00, 0x07, 0x64, 0x73, 0x82,
     0x91, 0x00, 0x00, 0x00, 0x00, 0x12, 0x00, 0x34, 0x00, 0x56, 0x00, 0x00, 0x01, 0x05, 0x44, 0x33,
     0x22, 0x00, 0x00, 0x00, 0x00, 0x77, 0x00, 0x88, 0x00, 0x99, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00,
     0x00, 0xff, 0x05, 0xa9, 0xff, 0xd7, 0xff, 0xaa, 0x00, 0xbb, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10,
     0x20, 0x30, 0x40, 0x00, 0x00, 0x20, 0x40, 0x74, 0x26, 0x24, 0x50, 0x60, 0x70, 0x80, 0x18, 0x82,
     0x00, 0xff, 0x40, 0x34, 0x56, 0x78, 0x9a, 0x07, 0x01, 0x00, 0x02, 0x00, 0x03, 0x00, 0x04, 0x00,
     0x05, 0x00, 0x06, 0x00, 0x07, 0x00, 0x7a, 0xff, 0x9a, 0x01, 0x12, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa0, 0x3f, 0x00,
     0x00, 0xf0, 0x40, 0xf5, 0x7f, 0xfc, 0x0f, 0x4e, 0x00, 0x00, 0x00},
    {0x42, 0x69, 0x73, 0x6f, 0x6e, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x04, 0xcd, 0xab, 0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0xc0, 0xd0, 0xe0, 0xf0, 0xa1,
     0xb1, 0xc1, 0xd1, 0xef, 0x03, 0x29, 0x63, 0xcc, 0x00, 0xdd, 0x00, 0xee, 0x00, 0xea, 0x7f, 0x78,
     0x56, 0xde, 0xad, 0xbe, 0xef, 0x00, 0x00, 0x60, 0x40, 0x90, 0xa0, 0xb0, 0xc0, 0x20, 0x30, 0x40,
     0x50, 0x00, 0x00, 0x00, 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x00, 0x07, 0x64, 0x73, 0x82,
     0x91, 0x00, 0x00, 0x00, 0x00, 0x12, 0x00, 0x34, 0x00, 0x56, 0x00, 0x00, 0x01, 0x05, 0x44, 0x33,
     0x22, 0x00, 0x00, 0x00, 0x00, 0x77, 0x00, 0x88, 0x00, 0x99, 0x00, 0x00, 0x02, 0x2b, 0x00, 0x2b,
     0x00, 0xfe, 0x05, 0xa9, 0xff, 0xd7, 0xff, 0xaa, 0x00, 0xbb, 0x00, 0x03, 0x00, 0x00, 0x00, 0x10,
     0x20, 0x30, 0x40, 0x00, 0x00, 0x20, 0x40, 0x74, 0x26, 0x24, 0x50, 0x60, 0x70, 0x80, 0x18, 0x82,
     0x00, 0xff, 0x40, 0x34, 0x56, 0x78, 0x9a, 0x03, 0x01, 0x00, 0x02, 0x00, 0x03, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7a, 0xff, 0x9a, 0x01, 0x12, 0x01, 0x00, 0x00, 0x00, 0x02,
     0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x06,
     0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa0, 0x3f, 0x00,
     0x00, 0xf0, 0x40, 0xa5, 0x6a, 0x68, 0x05, 0xbf, 0x01, 0x00, 0x00},
    {0x42, 0x69, 0x73, 0x6f, 0x6e, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x04, 0xcd, 0xab, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xc0, 0xd0, 0xe0, 0xf0, 0xa1,
     0xb1, 0xc1, 0xd1, 0xef, 0x03, 0x29, 0x63, 0xcc, 0x00, 0xdd, 0x00, 0xee, 0x00, 0xea, 0x7f, 0x78,
     0x56, 0xde, 0xad, 0xbe, 0xef, 0x00, 0x00, 0x60, 0x40, 0x90, 0xa0, 0xb0, 0xc0, 0x20, 0x30, 0x40,
     0x50, 0x00, 0x00, 0x00, 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x00, 0x07, 0x64, 0x73, 0x82,
     0x91, 0x00, 0x00, 0x00, 0x00, 0x12, 0x00, 0x34, 0x00, 0x56, 0x00, 0x00, 0x01, 0x05, 0x44, 0x33,
     0x22, 0x00, 0x00, 0x00, 0x00, 0x77, 0x00, 0x88, 0x00, 0x99, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00,
     0x00, 0xff, 0x05, 0xa9, 0xff, 0xd7, 0xff, 0xaa, 0x00, 0xbb, 0x00, 0x03, 0x00, 0x00, 0x00, 0x10,
     0x20, 0x30, 0x40, 0x00, 0x00, 0x20, 0x40, 0x74, 0x26, 0x24, 0x50, 0x60, 0x70, 0x80, 0x18, 0x82,
     0x00, 0xff, 0x40, 0x34, 0x56, 0x78, 0x9a, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7a, 0xff, 0x9a, 0x01, 0x12, 0x01, 0x00, 0x00, 0x00, 0x02,
     0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x06,
     0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa0, 0x3f, 0x00,
     0x00, 0xf0, 0x40, 0x15, 0x00, 0x00, 0x00, 0x43, 0x00, 0x00, 0x00},
    {0x42, 0x69, 0x73, 0x6f, 0x6e, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x04, 0xcd, 0xab, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xc0, 0xd0, 0xe0, 0xf0, 0xa1,
     0xb1, 0xc1, 0xd1, 0xef, 0x03, 0x29, 0x63, 0xcc, 0x00, 0xdd, 0x00, 0xee, 0x00, 0xea, 0x7f, 0x78,
     0x56, 0xde, 0xad, 0xbe, 0xef, 0x00, 0x00, 0x60, 0x40, 0x90, 0xa0, 0xb0, 0xc0, 0x20, 0x30, 0x40,
     0x50, 0x00, 0x00, 0x00, 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x00, 0x07, 0x64, 0x73, 0x82,
     0x91, 0x00, 0x00, 0x00, 0x00, 0x12, 0x00, 0x34, 0x00, 0x56, 0x00, 0x00, 0x01, 0x05, 0x44, 0x33,
     0x22, 0x00, 0x00, 0x00, 0x00, 0x77, 0x00, 0x88, 0x00, 0x99, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00,
     0x00, 0xff, 0x05, 0xa9, 0xff, 0xd7, 0xff, 0xaa, 0x00, 0xbb, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10,
     0x20, 0x30, 0x40, 0x00, 0x00, 0x20, 0x40, 0x74, 0x26, 0x24, 0x50, 0x60, 0x70, 0x80, 0x18, 0x82,
     0x00, 0xff, 0x40, 0x34, 0x56, 0x78, 0x9a, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7a, 0xff, 0x9a, 0x01, 0x12, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa0, 0x3f, 0x00,
     0x00, 0xf0, 0x40, 0x05, 0x00, 0x00, 0x00, 0x43, 0x00, 0x00, 0x00},
    {0x41, 0x00, 0x73, 0x6f, 0x6e, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x2b, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x42, 0x69, 0x73, 0x6f, 0x6e, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x04, 0xcd, 0xab, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xc0, 0xd0, 0xe0, 0xf0, 0xa1,
     0xb1, 0xc1, 0xd1, 0xef, 0x03, 0x29, 0x63, 0xcc, 0x00, 0xdd, 0x00, 0xee, 0x00, 0xea, 0x7f, 0x78,
     0x56, 0xde, 0xad, 0xbe, 0xef, 0x00, 0x00, 0x60, 0x40, 0x90, 0xa0, 0xb0, 0xc0, 0x20, 0x30, 0x40,
     0x50, 0x00, 0x00, 0x00, 0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x00, 0x07, 0x64, 0x73, 0x82,
     0x91, 0x00, 0x00, 0x00, 0x00, 0x12, 0x00, 0x34, 0x00, 0x56, 0x00, 0x00, 0x01, 0x05, 0x44, 0x33,
     0x22, 0x00, 0x00, 0x00, 0x00, 0x77, 0x00, 0x88, 0x00, 0x99, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00,
     0x00, 0xff, 0x05, 0xa9, 0xff, 0xd7, 0xff, 0xaa, 0x00, 0xbb, 0x00, 0x03, 0x00, 0x00, 0x00, 0x10,
     0x20, 0x30, 0x40, 0x00, 0x00, 0x20, 0x40, 0x74, 0x26, 0x24, 0x50, 0x60, 0x70, 0x80, 0x18, 0x82,
     0x00, 0xff, 0x40, 0x34, 0x56, 0x78, 0x9a, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7a, 0xff, 0x9a, 0x01, 0x12, 0x01, 0x00, 0x00, 0x00, 0x02,
     0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x06,
     0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa0, 0x3f, 0x00,
     0x00, 0xf0, 0x40, 0x15, 0x00, 0x00, 0x00, 0x41, 0x00, 0x00, 0x00},
};

/// Runs the recorded account, header and blob inputs through the shared bank.
void check_reads() {
    for (const auto& c : read_units_cases) {
        const auto calls = std::span(read_units_calls).subspan(c.first_call, c.call_count);
        sb::Bank bank{};
        OA_CHECK(sb::bank_reset(&bank));
        std::vector<uint16_t> expected;
        int32_t blob_id = -1;
        size_t field = 0;
        for (const auto& call : calls) {
            switch (call.called) {
            case read_units_calls_open:
                if (call.result.offset)
                    sb::bank_open_account(&bank, "Units");
                break;
            case read_units_calls_field:
                if (call.result.offset != call.arguments[2].offset)
                    sb::bank_set_int(
                        &bank,
                        field ? "Number of Units" : "Version",
                        static_cast<int32_t>(call.result.offset)
                    );
                ++field;
                break;
            case read_units_calls_blob:
                blob_id = static_cast<int32_t>(call.arguments[1].offset);
                if (call.result.offset)
                    sb::bank_open_blob_id(&bank, blob_id);
                break;
            case read_units_calls_seek:
                sb::bank_blob_seek(&bank, static_cast<int32_t>(call.arguments[1].offset));
                break;
            case read_units_calls_read: {
                SavedUnit entry{};
                entry.slot[0] = 0xc2;
                entry.slot[1] = 0xab;
                entry.order_count[0] = 0x34;
                entry.order_count[1] = 0x12;
                const auto count = static_cast<uint32_t>(call.result.offset);
                OA_CHECK(sb::bank_blob_write(&bank, &entry, count) == count);
                break;
            }
            case read_units_calls_resolve:
                expected.push_back(static_cast<uint16_t>(call.arguments[0].offset));
                break;
            }
        }

        // A valid record behind the wrong version must never be visited.
        if (field == 1) {
            sb::bank_set_int(&bank, "Number of Units", 1);
            sb::bank_open_blob_id(&bank, 0);
            SavedUnit entry{};
            sb::bank_blob_write(&bank, &entry, sizeof entry);
            sb::bank_open_account(&bank, "Units");
            blob_id = 0;
        }

        struct Restores {
            sb::Bank* bank{};
            std::vector<uint16_t> slots{};
        } restores{&bank};

        UnitSaveHooks hooks{};
        hooks.context = &restores;
        hooks.restore = [](void* context, uint16_t slot, sb::Bank& current) -> KingdomsUnit* {
            auto& seen = *static_cast<Restores*>(context);
            OA_CHECK(&current == seen.bank);
            seen.slots.push_back(slot);
            return nullptr;
        };
        save_read_units(bank, hooks);
        OA_CHECK(restores.slots == expected);
        OA_CHECK(bank.accounts->count == 1);
        if (bank.accounts->count == 1) {
            const auto& account = bank.accounts->items[0];
            OA_CHECK(std::string_view(account.name) == "Units");
            OA_CHECK(account.blob_count == blob_id + 1);
            OA_CHECK(
                field == 1
                    ? account.open_blob == -1
                    : (account.open_blob >= 0 ? account.blobs[account.open_blob].id == blob_id
                                              : blob_id == -1)
            );
            for (int32_t i = 0; i < account.blob_count; ++i)
                OA_CHECK(account.blobs[i].position == account.blobs[i].size);
        }
        sb::bank_destroy(&bank);
    }
}

/// Maps each recorded buffer to a separate nonzero group of references.
oa_ref32 token(WriteUnitsRef ref) {
    if (ref.buffer < 0)
        return 0;
    return static_cast<oa_ref32>((ref.buffer + 1) * 4096 + ref.offset);
}

/// Supplies the two unit definitions, model, units, order links and squad values.
struct UnitFixture {
    std::span<const WriteUnitsCall> calls{};
    sb::Bank bank{};
    std::array<KingdomsUnit, 3> units{};
    std::array<sim::orders::KingdomsOrder, 3> orders{};
    KingdomsUnitDef type{};
    KingdomsUnitDef short_type{};
    KingdomsModelObject model{};
    KingdomsPlayer player{};
    squads::SquadTable table{};
    size_t order_index{};
    size_t writes{};
    std::span<const std::string_view> names{};

    /// Checks the next name before another write can reuse its buffer.
    void check_name(const char* name) {
        OA_CHECK(name && !names.empty());
        if (!name || names.empty())
            return;
        const std::string actual = name;
        OA_CHECK(actual == names.front());
        names = names.subspan(1);
    }

    /// Consumes one call, checking its position relative to the surrounding writes.
    const WriteUnitsCall& next(WriteUnitsCalled kind) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return write_units_calls[0];
        const auto& call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }

    /// Checks the currently open blob.
    const sb::BankBlob& current() const {
        const auto& account = bank.accounts->items[bank.accounts->open];
        OA_CHECK(account.open_blob >= 0);
        if (account.open_blob < 0)
            std::abort();
        return account.blobs[account.open_blob];
    }

    /// Verifies the full record and its numbered destination.
    void finish_unit() {
        if (calls.empty() || calls.front().called != write_units_calls_numbered)
            return;
        const auto& numbered = next(write_units_calls_numbered);
        const int32_t i =
            sb::bank_find_blob_id(&bank, static_cast<int32_t>(numbered.arguments[1].offset), false);
        OA_CHECK(i >= 0);
        if (i < 0)
            return;
        const auto& blob = bank.accounts->items[bank.accounts->open].blobs[i];
        const auto& write = next(write_units_calls_write);
        OA_CHECK(blob.size == write.arguments[2].offset);
        OA_CHECK(blob.position == write.result.offset);
        OA_CHECK(writes < std::size(written_units));
        if (blob.size == 235 && writes < std::size(written_units))
            OA_CHECK(std::memcmp(blob.data, written_units[writes], 235) == 0);
        ++writes;
    }
};

/// Opens a script in the same account as the previous unit.
void write_script(void* context, oa_ref32 script, sb::Bank& bank) {
    auto& f = *static_cast<UnitFixture*>(context);
    OA_CHECK(&bank == &f.bank);
    f.finish_unit();
    f.next(write_units_calls_named);
    OA_CHECK(f.current().named);
    f.check_name(f.current().name);
    OA_CHECK(script == token(f.next(write_units_calls_script).arguments[0]));
    f.order_index = 0;
}

/// Writes three orders in the primary and repeat queues without resetting the index.
oa_ref32 write_order(
    void* context, oa_ref32 order, const KingdomsUnit& unit, sb::Bank& bank, const char* name
) {
    auto& f = *static_cast<UnitFixture*>(context);
    OA_CHECK(&bank == &f.bank);
    const auto& call = f.next(write_units_calls_order);
    OA_CHECK(order == token(call.arguments[0]));
    OA_CHECK(&unit == &f.units[1]);
    f.check_name(name);
    const auto index = f.order_index++;
    OA_CHECK(index < f.orders.size());
    if (index >= f.orders.size())
        return 0;
    return f.orders[index].next;
}

/// Resolves a motion to its owner's storage.
void write_mobility(void* context, sb::Bank& bank, const KingdomsUnit& unit) {
    auto& f = *static_cast<UnitFixture*>(context);
    OA_CHECK(&bank == &f.bank);
    OA_CHECK(unit.motion == token(f.next(write_units_calls_motion).arguments[0]));
    sim::movement::Motion motion{};
    save_write_unit_mobility(bank, unit, motion);
    OA_CHECK(f.current().named);
    f.check_name(f.current().name);
}

/// Finds the type after mana has been written.
const KingdomsUnitDef& definition(void* context, oa_ref32 ref) {
    auto& f = *static_cast<UnitFixture*>(context);
    const auto& call = f.next(write_units_calls_mana);
    const auto index = static_cast<size_t>(call.arguments[1].offset / 312);
    OA_CHECK(index < f.units.size() && f.units[index].def == ref);
    OA_CHECK(f.current().named);
    f.check_name(f.current().name);
    OA_CHECK(f.current().size == 4);
    return index == 1 ? f.type : f.short_type;
}

/// Follows a nonzero reference to a live or vacant slot.
const KingdomsUnit& linked_unit(void* context, oa_ref32 ref, SavedLink) {
    auto& f = *static_cast<UnitFixture*>(context);
    OA_CHECK(ref == token({write_units_slots, 0}) || ref == token({write_units_slots, 624}));
    return f.units[ref == token({write_units_slots, 0}) ? 0 : 2];
}

/// Checks the eight ordered lookups against the owning seat's squad.
int32_t squad_value(void* context, oa_ref32 seat, int32_t squad, int32_t slot) {
    auto& f = *static_cast<UnitFixture*>(context);
    const auto& call = f.next(write_units_calls_value);
    OA_CHECK(seat == token(call.arguments[0]));
    OA_CHECK(squad == call.arguments[1].offset);
    OA_CHECK(slot == call.arguments[2].offset);
    const int32_t value = squads::sim_squad_dword(&f.player, squad, slot, f.table);
    OA_CHECK(value == call.result.offset);
    return value;
}

/// Reads the squad formation after the eight values.
int32_t formation(void* context, oa_ref32 seat, int32_t squad) {
    auto& f = *static_cast<UnitFixture*>(context);
    const auto& call = f.next(write_units_calls_formation);
    OA_CHECK(seat == token(call.arguments[0]));
    OA_CHECK(squad == call.arguments[1].offset);
    const int32_t value = squads::sim_squad_field(&f.player, squad, f.table);
    OA_CHECK(value == call.result.offset);
    return value;
}

/// Returns the selected model's silhouette state.
const KingdomsModelObject& model(void* context, oa_ref32 ref) {
    OA_CHECK(ref == token({write_units_model, 0}));
    return static_cast<UnitFixture*>(context)->model;
}

/// Reads the slot word kept by the unit owner.
uint32_t reload_state(void* context, const KingdomsWeaponSlot& slot) {
    auto& f = *static_cast<UnitFixture*>(context);
    constexpr uint32_t values[] = {0x50403020, 0x91827364, 0x22334405};
    for (size_t i = 0; i < std::size(values); ++i) {
        if (&slot == &f.units[1].weapons[i])
            return values[i];
        if (&slot == &f.units[2].weapons[i])
            return 0;
    }
    OA_CHECK(false);
    return 0;
}

/// Prepares all fields of an occupied slot and its two possible links.
void set_units(UnitFixture& f, const WriteUnitsCase& c) {
    std::memcpy(f.type.unitname, "Bison", 6);
    std::memcpy(f.short_type.unitname, "A", 2);
    f.orders[0].next = token(c.queue_next);
    f.model.silhouette = c.model_silhouette;
    f.units[0].slot_index = 66;
    auto& follow = f.units[2];
    follow.flags = 0x01000000;
    follow.slot_index = 43;
    follow.def = token(c.slots_follow_def);
    follow.script = token(c.slots_follow_script);
    follow.seat = token(c.slots_follow_seat);
    auto& u = f.units[1];
    u.slot_index = c.slots_slot;
    u.flags = c.slots_flags;
    u.track_count = c.slots_tracks;
    u.flag_tail = c.slots_tail;
    u.carrier = token(c.slots_carrier);
    u.credit_unit = token(c.slots_credit);
    u.def = token(c.slots_defn);
    u.script = token(c.slots_script);
    u.script_machine = token(c.slots_model);
    u.seat = token(c.slots_seat);
    u.squad_index = static_cast<uint32_t>(c.slots_squad);
    u.node_list = token(c.slots_orders);
    u.flagged_node_list = token(c.slots_repeat);
    u.motion = token(c.slots_motion);
    u.weapons[0] = {0, {}, 0x2211, 0x4433, 0x6655, 0xff};
    u.weapons[1] = {0, {}, 0x12, 0x34, 0x56, 0xf9};
    u.weapons[2] = {0, {}, 0x77, 0x88, 0x99, 0xfa};
    u.pos_x = static_cast<int32_t>(0xf0e0d0c0u);
    u.pos_y = static_cast<int32_t>(0xd1c1b1a1u);
    u.pos_z = 0x632903ef;
    u.cell[0] = -87;
    u.cell[1] = -41;
    u.footprint_x = 170;
    u.footprint_z = 187;
    u.bank = 0xcc;
    u.heading = 0xdd;
    u.pitch = 0xee;
    u.callback_cleared = 0x40302010;
    u.dirty_bits = 0x80706050;
    u.trigger_bits = 0xc0b0a090;
    u.attack_scale = 1.25f;
    u.armor_scale = 7.5f;
    u.experience = static_cast<int32_t>(0xefbeaddeu);
    u.level_override = 3.5f;
    u.credit_seat = 5;
    u.seat_byte = 4;
    u.kill_count = 0x5678;
    u.build_remaining = 2.5f;
    u.health = 0x7fea;
    u.credit_state = 0x74;
    u.place_mark_a = 0x26;
    u.place_mark_b = 0x24;
    u.attach_piece = -2;
    u.attach_extra = 0x18;
    u.activity = 0x82;
    u.activity_gate = -1;
    u.step_code = 0x40;
    for (uint16_t i = 0; i < 7; ++i)
        u.track_unit[i] = static_cast<uint16_t>(i + 1);
    u.saved_cell_x = 0xff7a;
    u.saved_cell_z = 0x19a;
    u.stage = 0x12;
    u.speed_limit = static_cast<int32_t>(0x9a785634u);
    u.script_bits = 0xf5;
    f.player.squads = 1;
    f.table[3].formation = u.motion ? 3 : 2;
    for (int32_t i = 0; i < 8; ++i)
        f.table[3].values[i] = i + 1;
}

/// Checks the complete blob writes and the calls surrounding each one.
void check_writes() {
    std::span<const std::string_view> names = written_names;
    size_t writes = 0;
    for (const auto& c : write_units_cases) {
        UnitFixture f{};
        f.writes = writes;
        f.names = names;
        f.calls = std::span(write_units_calls).subspan(c.first_call, c.call_count);
        set_units(f, c);
        KingdomsGame game{};
        game.unit_array_begin = token(c.game_begin);
        game.unit_array_end = token(c.game_end);
        OA_CHECK(sb::bank_reset(&f.bank));
        sb::bank_open_account(&f.bank, "Units");
        sb::bank_open_account(&f.bank, "Other");
        f.next(write_units_calls_open);
        const UnitSaveHooks hooks{
            &f,
            nullptr,
            write_script,
            write_order,
            write_mobility,
            definition,
            linked_unit,
            squad_value,
            formation,
            model,
            reload_state
        };
        const auto start = static_cast<size_t>(c.game_begin.offset / 312);
        save_write_units(f.bank, game, std::span(f.units).subspan(start), hooks);
        OA_CHECK(f.bank.accounts->open == 0);
        f.finish_unit();
        const auto& account = f.bank.accounts->items[0];
        if (f.calls.empty()) {
            OA_CHECK(account.field_count == 0);
            OA_CHECK(account.blob_count == 0);
        } else {
            OA_CHECK(account.field_count == 2);
            for (const char* field : {"Number of Units", "Version"}) {
                const auto& call = f.next(write_units_calls_field);
                OA_CHECK(sb::bank_get_int(&f.bank, field, -1) == call.arguments[2].offset);
            }
            if (account.field_count == 2) {
                OA_CHECK(std::string_view(account.fields[0].name) == "Number of Units");
                OA_CHECK(std::string_view(account.fields[1].name) == "Version");
            }
        }
        OA_CHECK(f.calls.empty());
        writes = f.writes;
        names = f.names;
        sb::bank_destroy(&f.bank);
    }
    OA_CHECK(writes == std::size(written_units));
    OA_CHECK(names.empty());
}

} // namespace unit_cases

} // namespace

int main() {
    check_open_game();
    check_image_rows();
    check_unit_blobs();
    check_saved_mission_rows();
    test_score_load();
    test_score_save();
    test_mana_recipients();
#ifndef _WIN32
    check_owner_bounds();
#endif
    unit_cases::check_reads();
    unit_cases::check_writes();
    return oa::test::check_exit_status();
}
