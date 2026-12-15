// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mogrium pool bytes, the three sample figures, gifts and seat setup.

#include "oa/kingdoms/sim/economy.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim::economy::pool;
using sim::ai::profile::ProfileHooks;
using sim::orders::SeatGridHooks;

// Reference cases, generated: set vgtqhtgjzy, 1 case. Do not edit by hand.
enum ClearPoolBuffer : int8_t { clear_pool_pool };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearPoolRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClearPoolCase {
    const char* name{};
    ClearPoolRef block{};
    ClearPoolRef result{};
    /// Index into clear_pool_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClearPoolCase clear_pool_cases[] = {
    {"all words", {clear_pool_pool, 0}, {clear_pool_pool, 0}, 0, 400},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearPoolChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClearPoolChange clear_pool_changes[] = {
    {clear_pool_pool, 0, 0x00},   {clear_pool_pool, 1, 0x00},   {clear_pool_pool, 2, 0x00},
    {clear_pool_pool, 3, 0x00},   {clear_pool_pool, 4, 0x00},   {clear_pool_pool, 5, 0x00},
    {clear_pool_pool, 6, 0x00},   {clear_pool_pool, 7, 0x00},   {clear_pool_pool, 8, 0x00},
    {clear_pool_pool, 9, 0x00},   {clear_pool_pool, 10, 0x00},  {clear_pool_pool, 11, 0x00},
    {clear_pool_pool, 12, 0x00},  {clear_pool_pool, 13, 0x00},  {clear_pool_pool, 14, 0x00},
    {clear_pool_pool, 15, 0x00},  {clear_pool_pool, 16, 0x00},  {clear_pool_pool, 17, 0x00},
    {clear_pool_pool, 18, 0x00},  {clear_pool_pool, 19, 0x00},  {clear_pool_pool, 20, 0x00},
    {clear_pool_pool, 21, 0x00},  {clear_pool_pool, 22, 0x00},  {clear_pool_pool, 23, 0x00},
    {clear_pool_pool, 24, 0x00},  {clear_pool_pool, 25, 0x00},  {clear_pool_pool, 26, 0x00},
    {clear_pool_pool, 27, 0x00},  {clear_pool_pool, 28, 0x00},  {clear_pool_pool, 29, 0x00},
    {clear_pool_pool, 30, 0x00},  {clear_pool_pool, 31, 0x00},  {clear_pool_pool, 32, 0x00},
    {clear_pool_pool, 33, 0x00},  {clear_pool_pool, 34, 0x00},  {clear_pool_pool, 35, 0x00},
    {clear_pool_pool, 36, 0x00},  {clear_pool_pool, 37, 0x00},  {clear_pool_pool, 38, 0x00},
    {clear_pool_pool, 39, 0x00},  {clear_pool_pool, 40, 0x00},  {clear_pool_pool, 41, 0x00},
    {clear_pool_pool, 42, 0x00},  {clear_pool_pool, 43, 0x00},  {clear_pool_pool, 44, 0x00},
    {clear_pool_pool, 45, 0x00},  {clear_pool_pool, 46, 0x00},  {clear_pool_pool, 47, 0x00},
    {clear_pool_pool, 48, 0x00},  {clear_pool_pool, 49, 0x00},  {clear_pool_pool, 50, 0x00},
    {clear_pool_pool, 51, 0x00},  {clear_pool_pool, 52, 0x00},  {clear_pool_pool, 53, 0x00},
    {clear_pool_pool, 54, 0x00},  {clear_pool_pool, 55, 0x00},  {clear_pool_pool, 56, 0x00},
    {clear_pool_pool, 57, 0x00},  {clear_pool_pool, 58, 0x00},  {clear_pool_pool, 59, 0x00},
    {clear_pool_pool, 60, 0x00},  {clear_pool_pool, 61, 0x00},  {clear_pool_pool, 62, 0x00},
    {clear_pool_pool, 63, 0x00},  {clear_pool_pool, 64, 0x00},  {clear_pool_pool, 65, 0x00},
    {clear_pool_pool, 66, 0x00},  {clear_pool_pool, 67, 0x00},  {clear_pool_pool, 68, 0x00},
    {clear_pool_pool, 69, 0x00},  {clear_pool_pool, 70, 0x00},  {clear_pool_pool, 71, 0x00},
    {clear_pool_pool, 72, 0x00},  {clear_pool_pool, 73, 0x00},  {clear_pool_pool, 74, 0x00},
    {clear_pool_pool, 75, 0x00},  {clear_pool_pool, 76, 0x00},  {clear_pool_pool, 77, 0x00},
    {clear_pool_pool, 78, 0x00},  {clear_pool_pool, 79, 0x00},  {clear_pool_pool, 80, 0x00},
    {clear_pool_pool, 81, 0x00},  {clear_pool_pool, 82, 0x00},  {clear_pool_pool, 83, 0x00},
    {clear_pool_pool, 84, 0x00},  {clear_pool_pool, 85, 0x00},  {clear_pool_pool, 86, 0x00},
    {clear_pool_pool, 87, 0x00},  {clear_pool_pool, 88, 0x00},  {clear_pool_pool, 89, 0x00},
    {clear_pool_pool, 90, 0x00},  {clear_pool_pool, 91, 0x00},  {clear_pool_pool, 92, 0x00},
    {clear_pool_pool, 93, 0x00},  {clear_pool_pool, 94, 0x00},  {clear_pool_pool, 95, 0x00},
    {clear_pool_pool, 96, 0x00},  {clear_pool_pool, 97, 0x00},  {clear_pool_pool, 98, 0x00},
    {clear_pool_pool, 99, 0x00},  {clear_pool_pool, 100, 0x00}, {clear_pool_pool, 101, 0x00},
    {clear_pool_pool, 102, 0x00}, {clear_pool_pool, 103, 0x00}, {clear_pool_pool, 104, 0x00},
    {clear_pool_pool, 105, 0x00}, {clear_pool_pool, 106, 0x00}, {clear_pool_pool, 107, 0x00},
    {clear_pool_pool, 108, 0x00}, {clear_pool_pool, 109, 0x00}, {clear_pool_pool, 110, 0x00},
    {clear_pool_pool, 111, 0x00}, {clear_pool_pool, 112, 0x00}, {clear_pool_pool, 113, 0x00},
    {clear_pool_pool, 114, 0x00}, {clear_pool_pool, 115, 0x00}, {clear_pool_pool, 116, 0x00},
    {clear_pool_pool, 117, 0x00}, {clear_pool_pool, 118, 0x00}, {clear_pool_pool, 119, 0x00},
    {clear_pool_pool, 120, 0x00}, {clear_pool_pool, 121, 0x00}, {clear_pool_pool, 122, 0x00},
    {clear_pool_pool, 123, 0x00}, {clear_pool_pool, 124, 0x00}, {clear_pool_pool, 125, 0x00},
    {clear_pool_pool, 126, 0x00}, {clear_pool_pool, 127, 0x00}, {clear_pool_pool, 128, 0x00},
    {clear_pool_pool, 129, 0x00}, {clear_pool_pool, 130, 0x00}, {clear_pool_pool, 131, 0x00},
    {clear_pool_pool, 132, 0x00}, {clear_pool_pool, 133, 0x00}, {clear_pool_pool, 134, 0x00},
    {clear_pool_pool, 135, 0x00}, {clear_pool_pool, 136, 0x00}, {clear_pool_pool, 137, 0x00},
    {clear_pool_pool, 138, 0x00}, {clear_pool_pool, 139, 0x00}, {clear_pool_pool, 140, 0x00},
    {clear_pool_pool, 141, 0x00}, {clear_pool_pool, 142, 0x00}, {clear_pool_pool, 143, 0x00},
    {clear_pool_pool, 144, 0x00}, {clear_pool_pool, 145, 0x00}, {clear_pool_pool, 146, 0x00},
    {clear_pool_pool, 147, 0x00}, {clear_pool_pool, 148, 0x00}, {clear_pool_pool, 149, 0x00},
    {clear_pool_pool, 150, 0x00}, {clear_pool_pool, 151, 0x00}, {clear_pool_pool, 152, 0x00},
    {clear_pool_pool, 153, 0x00}, {clear_pool_pool, 154, 0x00}, {clear_pool_pool, 155, 0x00},
    {clear_pool_pool, 156, 0x00}, {clear_pool_pool, 157, 0x00}, {clear_pool_pool, 158, 0x00},
    {clear_pool_pool, 159, 0x00}, {clear_pool_pool, 160, 0x00}, {clear_pool_pool, 161, 0x00},
    {clear_pool_pool, 162, 0x00}, {clear_pool_pool, 163, 0x00}, {clear_pool_pool, 164, 0x00},
    {clear_pool_pool, 165, 0x00}, {clear_pool_pool, 166, 0x00}, {clear_pool_pool, 167, 0x00},
    {clear_pool_pool, 168, 0x00}, {clear_pool_pool, 169, 0x00}, {clear_pool_pool, 170, 0x00},
    {clear_pool_pool, 171, 0x00}, {clear_pool_pool, 172, 0x00}, {clear_pool_pool, 173, 0x00},
    {clear_pool_pool, 174, 0x00}, {clear_pool_pool, 175, 0x00}, {clear_pool_pool, 176, 0x00},
    {clear_pool_pool, 177, 0x00}, {clear_pool_pool, 178, 0x00}, {clear_pool_pool, 179, 0x00},
    {clear_pool_pool, 180, 0x00}, {clear_pool_pool, 181, 0x00}, {clear_pool_pool, 182, 0x00},
    {clear_pool_pool, 183, 0x00}, {clear_pool_pool, 184, 0x00}, {clear_pool_pool, 185, 0x00},
    {clear_pool_pool, 186, 0x00}, {clear_pool_pool, 187, 0x00}, {clear_pool_pool, 188, 0x00},
    {clear_pool_pool, 189, 0x00}, {clear_pool_pool, 190, 0x00}, {clear_pool_pool, 191, 0x00},
    {clear_pool_pool, 192, 0x00}, {clear_pool_pool, 193, 0x00}, {clear_pool_pool, 194, 0x00},
    {clear_pool_pool, 195, 0x00}, {clear_pool_pool, 196, 0x00}, {clear_pool_pool, 197, 0x00},
    {clear_pool_pool, 198, 0x00}, {clear_pool_pool, 199, 0x00}, {clear_pool_pool, 200, 0x00},
    {clear_pool_pool, 201, 0x00}, {clear_pool_pool, 202, 0x00}, {clear_pool_pool, 203, 0x00},
    {clear_pool_pool, 204, 0x00}, {clear_pool_pool, 205, 0x00}, {clear_pool_pool, 206, 0x00},
    {clear_pool_pool, 207, 0x00}, {clear_pool_pool, 208, 0x00}, {clear_pool_pool, 209, 0x00},
    {clear_pool_pool, 210, 0x00}, {clear_pool_pool, 211, 0x00}, {clear_pool_pool, 212, 0x00},
    {clear_pool_pool, 213, 0x00}, {clear_pool_pool, 214, 0x00}, {clear_pool_pool, 215, 0x00},
    {clear_pool_pool, 216, 0x00}, {clear_pool_pool, 217, 0x00}, {clear_pool_pool, 218, 0x00},
    {clear_pool_pool, 219, 0x00}, {clear_pool_pool, 220, 0x00}, {clear_pool_pool, 221, 0x00},
    {clear_pool_pool, 222, 0x00}, {clear_pool_pool, 223, 0x00}, {clear_pool_pool, 224, 0x00},
    {clear_pool_pool, 225, 0x00}, {clear_pool_pool, 226, 0x00}, {clear_pool_pool, 227, 0x00},
    {clear_pool_pool, 228, 0x00}, {clear_pool_pool, 229, 0x00}, {clear_pool_pool, 230, 0x00},
    {clear_pool_pool, 231, 0x00}, {clear_pool_pool, 232, 0x00}, {clear_pool_pool, 233, 0x00},
    {clear_pool_pool, 234, 0x00}, {clear_pool_pool, 235, 0x00}, {clear_pool_pool, 236, 0x00},
    {clear_pool_pool, 237, 0x00}, {clear_pool_pool, 238, 0x00}, {clear_pool_pool, 239, 0x00},
    {clear_pool_pool, 240, 0x00}, {clear_pool_pool, 241, 0x00}, {clear_pool_pool, 242, 0x00},
    {clear_pool_pool, 243, 0x00}, {clear_pool_pool, 244, 0x00}, {clear_pool_pool, 245, 0x00},
    {clear_pool_pool, 246, 0x00}, {clear_pool_pool, 247, 0x00}, {clear_pool_pool, 248, 0x00},
    {clear_pool_pool, 249, 0x00}, {clear_pool_pool, 250, 0x00}, {clear_pool_pool, 251, 0x00},
    {clear_pool_pool, 252, 0x00}, {clear_pool_pool, 253, 0x00}, {clear_pool_pool, 254, 0x00},
    {clear_pool_pool, 255, 0x00}, {clear_pool_pool, 256, 0x00}, {clear_pool_pool, 257, 0x00},
    {clear_pool_pool, 258, 0x00}, {clear_pool_pool, 259, 0x00}, {clear_pool_pool, 260, 0x00},
    {clear_pool_pool, 261, 0x00}, {clear_pool_pool, 262, 0x00}, {clear_pool_pool, 263, 0x00},
    {clear_pool_pool, 264, 0x00}, {clear_pool_pool, 265, 0x00}, {clear_pool_pool, 266, 0x00},
    {clear_pool_pool, 267, 0x00}, {clear_pool_pool, 268, 0x00}, {clear_pool_pool, 269, 0x00},
    {clear_pool_pool, 270, 0x00}, {clear_pool_pool, 271, 0x00}, {clear_pool_pool, 272, 0x00},
    {clear_pool_pool, 273, 0x00}, {clear_pool_pool, 274, 0x00}, {clear_pool_pool, 275, 0x00},
    {clear_pool_pool, 276, 0x00}, {clear_pool_pool, 277, 0x00}, {clear_pool_pool, 278, 0x00},
    {clear_pool_pool, 279, 0x00}, {clear_pool_pool, 280, 0x00}, {clear_pool_pool, 281, 0x00},
    {clear_pool_pool, 282, 0x00}, {clear_pool_pool, 283, 0x00}, {clear_pool_pool, 284, 0x00},
    {clear_pool_pool, 285, 0x00}, {clear_pool_pool, 286, 0x00}, {clear_pool_pool, 287, 0x00},
    {clear_pool_pool, 288, 0x00}, {clear_pool_pool, 289, 0x00}, {clear_pool_pool, 290, 0x00},
    {clear_pool_pool, 291, 0x00}, {clear_pool_pool, 292, 0x00}, {clear_pool_pool, 293, 0x00},
    {clear_pool_pool, 294, 0x00}, {clear_pool_pool, 295, 0x00}, {clear_pool_pool, 296, 0x00},
    {clear_pool_pool, 297, 0x00}, {clear_pool_pool, 298, 0x00}, {clear_pool_pool, 299, 0x00},
    {clear_pool_pool, 300, 0x00}, {clear_pool_pool, 301, 0x00}, {clear_pool_pool, 302, 0x00},
    {clear_pool_pool, 303, 0x00}, {clear_pool_pool, 304, 0x00}, {clear_pool_pool, 305, 0x00},
    {clear_pool_pool, 306, 0x00}, {clear_pool_pool, 307, 0x00}, {clear_pool_pool, 308, 0x00},
    {clear_pool_pool, 309, 0x00}, {clear_pool_pool, 310, 0x00}, {clear_pool_pool, 311, 0x00},
    {clear_pool_pool, 312, 0x00}, {clear_pool_pool, 313, 0x00}, {clear_pool_pool, 314, 0x00},
    {clear_pool_pool, 315, 0x00}, {clear_pool_pool, 316, 0x00}, {clear_pool_pool, 317, 0x00},
    {clear_pool_pool, 318, 0x00}, {clear_pool_pool, 319, 0x00}, {clear_pool_pool, 320, 0x00},
    {clear_pool_pool, 321, 0x00}, {clear_pool_pool, 322, 0x00}, {clear_pool_pool, 323, 0x00},
    {clear_pool_pool, 324, 0x00}, {clear_pool_pool, 325, 0x00}, {clear_pool_pool, 326, 0x00},
    {clear_pool_pool, 327, 0x00}, {clear_pool_pool, 328, 0x00}, {clear_pool_pool, 329, 0x00},
    {clear_pool_pool, 330, 0x00}, {clear_pool_pool, 331, 0x00}, {clear_pool_pool, 332, 0x00},
    {clear_pool_pool, 333, 0x00}, {clear_pool_pool, 334, 0x00}, {clear_pool_pool, 335, 0x00},
    {clear_pool_pool, 336, 0x00}, {clear_pool_pool, 337, 0x00}, {clear_pool_pool, 338, 0x00},
    {clear_pool_pool, 339, 0x00}, {clear_pool_pool, 340, 0x00}, {clear_pool_pool, 341, 0x00},
    {clear_pool_pool, 342, 0x00}, {clear_pool_pool, 343, 0x00}, {clear_pool_pool, 344, 0x00},
    {clear_pool_pool, 345, 0x00}, {clear_pool_pool, 346, 0x00}, {clear_pool_pool, 347, 0x00},
    {clear_pool_pool, 348, 0x00}, {clear_pool_pool, 349, 0x00}, {clear_pool_pool, 350, 0x00},
    {clear_pool_pool, 351, 0x00}, {clear_pool_pool, 352, 0x00}, {clear_pool_pool, 353, 0x00},
    {clear_pool_pool, 354, 0x00}, {clear_pool_pool, 355, 0x00}, {clear_pool_pool, 356, 0x00},
    {clear_pool_pool, 357, 0x00}, {clear_pool_pool, 358, 0x00}, {clear_pool_pool, 359, 0x00},
    {clear_pool_pool, 360, 0x00}, {clear_pool_pool, 361, 0x00}, {clear_pool_pool, 362, 0x00},
    {clear_pool_pool, 363, 0x00}, {clear_pool_pool, 364, 0x00}, {clear_pool_pool, 365, 0x00},
    {clear_pool_pool, 366, 0x00}, {clear_pool_pool, 367, 0x00}, {clear_pool_pool, 368, 0x00},
    {clear_pool_pool, 369, 0x00}, {clear_pool_pool, 370, 0x00}, {clear_pool_pool, 371, 0x00},
    {clear_pool_pool, 372, 0x00}, {clear_pool_pool, 373, 0x00}, {clear_pool_pool, 374, 0x00},
    {clear_pool_pool, 375, 0x00}, {clear_pool_pool, 376, 0x00}, {clear_pool_pool, 377, 0x00},
    {clear_pool_pool, 378, 0x00}, {clear_pool_pool, 379, 0x00}, {clear_pool_pool, 380, 0x00},
    {clear_pool_pool, 381, 0x00}, {clear_pool_pool, 382, 0x00}, {clear_pool_pool, 383, 0x00},
    {clear_pool_pool, 384, 0x00}, {clear_pool_pool, 385, 0x00}, {clear_pool_pool, 386, 0x00},
    {clear_pool_pool, 387, 0x00}, {clear_pool_pool, 388, 0x00}, {clear_pool_pool, 389, 0x00},
    {clear_pool_pool, 390, 0x00}, {clear_pool_pool, 391, 0x00}, {clear_pool_pool, 392, 0x00},
    {clear_pool_pool, 393, 0x00}, {clear_pool_pool, 394, 0x00}, {clear_pool_pool, 395, 0x00},
    {clear_pool_pool, 396, 0x00}, {clear_pool_pool, 397, 0x00}, {clear_pool_pool, 398, 0x00},
    {clear_pool_pool, 399, 0x00},
};
// End of reference cases vgtqhtgjzy.

// Reference cases, generated: set mwzmgxrknq, 11 cases. Do not edit by hand.
enum RollPoolBuffer : int8_t { roll_pool_pool };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RollPoolRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RollPoolCase {
    const char* name{};
    RollPoolRef block{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_cap{};
    /// Bit pattern.
    uint32_t pool_ratio{};
    /// Bit pattern.
    uint32_t pool_produced{};
    /// Bit pattern.
    uint32_t pool_requested{};
    /// Bit pattern.
    uint32_t pool_gate{};
    /// Bit pattern.
    uint64_t pool_total{};
    /// Bit pattern.
    uint64_t pool_wasted{};
    /// Bit pattern.
    uint32_t pool_first[9]{};
    /// Bit pattern.
    uint32_t pool_last[9]{};
    /// Index into roll_pool_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RollPoolCase roll_pool_cases[] = {
    {"replace cap and slide",
     {roll_pool_pool, 0},
     0x40e00000u,
     0x41700000u,
     0x3f600000u,
     0x40100000u,
     0x40480000u,
     0x40900000u,
     0x4023000000000000ull,
     0x4026000000000001ull,
     {0x3f800000u,
      0x40000000u,
      0x40400000u,
      0x40800000u,
      0x40a00000u,
      0x40c00000u,
      0x40e00000u,
      0x41000000u,
      0x41100000u},
     {0x42a40000u,
      0x42a60000u,
      0x42a80000u,
      0x42aa0000u,
      0x42ac0000u,
      0x42ae0000u,
      0x42b00000u,
      0x42b20000u,
      0x42b40000u},
     0,
     39},
    {"debt",
     {roll_pool_pool, 0},
     0xbf000000u,
     0x41200000u,
     0x3f600000u,
     0x40100000u,
     0x40480000u,
     0xbf000000u,
     0x4023000000000000ull,
     0x4026000000000001ull,
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     39,
     10},
    {"both clamps",
     {roll_pool_pool, 0},
     0xc0400000u,
     0xbf800000u,
     0x3f600000u,
     0x40100000u,
     0x40480000u,
     0x00000000u,
     0x4023000000000000ull,
     0x4026000000000001ull,
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     49,
     13},
    {"unchanged cap",
     {roll_pool_pool, 0},
     0x40b00000u,
     0x40c00000u,
     0x3f600000u,
     0x40100000u,
     0x40480000u,
     0x00000000u,
     0x4023000000000000ull,
     0x4026000000000001ull,
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     62,
     10},
    {"fractional gate",
     {roll_pool_pool, 0},
     0x3fa00000u,
     0x40000000u,
     0x3f600000u,
     0x40100000u,
     0x40480000u,
     0x3e800000u,
     0x4023000000000000ull,
     0x4026000000000001ull,
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     72,
     15},
    {"small balance",
     {roll_pool_pool, 0},
     0x3e800000u,
     0x40e00000u,
     0x3f600000u,
     0x40100000u,
     0x40480000u,
     0x00000000u,
     0x4023000000000000ull,
     0x4026000000000001ull,
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     87,
     10},
    {"widen before subtracting",
     {roll_pool_pool, 0},
     0x4c800000u,
     0x3f800000u,
     0x3f600000u,
     0x40100000u,
     0x40480000u,
     0x00000000u,
     0x4023000000000000ull,
     0xc190000000000000ull,
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     97,
     13},
    {"negative zero",
     {roll_pool_pool, 0},
     0x80000000u,
     0x40a00000u,
     0x3f600000u,
     0x40100000u,
     0x40480000u,
     0x00000000u,
     0x4023000000000000ull,
     0x4026000000000001ull,
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     110,
     9},
    {"equal to cap",
     {roll_pool_pool, 0},
     0x00000000u,
     0x80000000u,
     0x3f600000u,
     0x40100000u,
     0x40480000u,
     0x00000000u,
     0x4023000000000000ull,
     0x4026000000000001ull,
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     119,
     8},
    {"unordered balance",
     {roll_pool_pool, 0},
     0x7fc01234u,
     0x40a00000u,
     0x3f600000u,
     0x40100000u,
     0x40480000u,
     0x00000000u,
     0x4023000000000000ull,
     0x4026000000000001ull,
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     127,
     18},
    {"unordered gate",
     {roll_pool_pool, 0},
     0x41100000u,
     0x41000000u,
     0x3f600000u,
     0x40100000u,
     0x40480000u,
     0x7fc04321u,
     0x4023000000000000ull,
     0x4026000000000001ull,
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     145,
     11},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RollPoolChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RollPoolChange roll_pool_changes[] = {
    {roll_pool_pool, 2, 0x90},   {roll_pool_pool, 6, 0x90},   {roll_pool_pool, 7, 0x40},
    {roll_pool_pool, 14, 0x00},  {roll_pool_pool, 15, 0x00},  {roll_pool_pool, 18, 0x00},
    {roll_pool_pool, 19, 0x00},  {roll_pool_pool, 38, 0x2b},  {roll_pool_pool, 43, 0x40},
    {roll_pool_pool, 46, 0xa0},  {roll_pool_pool, 50, 0xc0},  {roll_pool_pool, 54, 0xe0},
    {roll_pool_pool, 58, 0x00},  {roll_pool_pool, 59, 0x41},  {roll_pool_pool, 62, 0x10},
    {roll_pool_pool, 63, 0x41},  {roll_pool_pool, 66, 0x00},  {roll_pool_pool, 67, 0x00},
    {roll_pool_pool, 71, 0x00},  {roll_pool_pool, 74, 0x00},  {roll_pool_pool, 75, 0x00},
    {roll_pool_pool, 354, 0xa4}, {roll_pool_pool, 355, 0x42}, {roll_pool_pool, 358, 0xa6},
    {roll_pool_pool, 359, 0x42}, {roll_pool_pool, 362, 0xa8}, {roll_pool_pool, 363, 0x42},
    {roll_pool_pool, 366, 0xaa}, {roll_pool_pool, 370, 0xac}, {roll_pool_pool, 374, 0xae},
    {roll_pool_pool, 378, 0xb0}, {roll_pool_pool, 382, 0xb2}, {roll_pool_pool, 386, 0xb4},
    {roll_pool_pool, 390, 0x90}, {roll_pool_pool, 391, 0x40}, {roll_pool_pool, 394, 0x10},
    {roll_pool_pool, 395, 0x40}, {roll_pool_pool, 398, 0x48}, {roll_pool_pool, 399, 0x40},
    {roll_pool_pool, 3, 0x00},   {roll_pool_pool, 14, 0x00},  {roll_pool_pool, 15, 0x00},
    {roll_pool_pool, 18, 0x00},  {roll_pool_pool, 19, 0x00},  {roll_pool_pool, 38, 0x25},
    {roll_pool_pool, 394, 0x10}, {roll_pool_pool, 395, 0x40}, {roll_pool_pool, 398, 0x48},
    {roll_pool_pool, 399, 0x40}, {roll_pool_pool, 2, 0x80},   {roll_pool_pool, 3, 0xbf},
    {roll_pool_pool, 14, 0x00},  {roll_pool_pool, 15, 0x00},  {roll_pool_pool, 18, 0x00},
    {roll_pool_pool, 19, 0x00},  {roll_pool_pool, 38, 0x22},  {roll_pool_pool, 390, 0x80},
    {roll_pool_pool, 391, 0xbf}, {roll_pool_pool, 394, 0x10}, {roll_pool_pool, 395, 0x40},
    {roll_pool_pool, 398, 0x48}, {roll_pool_pool, 399, 0x40}, {roll_pool_pool, 14, 0x00},
    {roll_pool_pool, 15, 0x00},  {roll_pool_pool, 18, 0x00},  {roll_pool_pool, 19, 0x00},
    {roll_pool_pool, 390, 0xb0}, {roll_pool_pool, 391, 0x40}, {roll_pool_pool, 394, 0x10},
    {roll_pool_pool, 395, 0x40}, {roll_pool_pool, 398, 0x48}, {roll_pool_pool, 399, 0x40},
    {roll_pool_pool, 2, 0x80},   {roll_pool_pool, 3, 0x3e},   {roll_pool_pool, 6, 0x80},
    {roll_pool_pool, 7, 0x3e},   {roll_pool_pool, 14, 0x00},  {roll_pool_pool, 15, 0x00},
    {roll_pool_pool, 18, 0x00},  {roll_pool_pool, 19, 0x00},  {roll_pool_pool, 38, 0x28},
    {roll_pool_pool, 390, 0x80}, {roll_pool_pool, 391, 0x3e}, {roll_pool_pool, 394, 0x10},
    {roll_pool_pool, 395, 0x40}, {roll_pool_pool, 398, 0x48}, {roll_pool_pool, 399, 0x40},
    {roll_pool_pool, 14, 0x00},  {roll_pool_pool, 15, 0x00},  {roll_pool_pool, 18, 0x00},
    {roll_pool_pool, 19, 0x00},  {roll_pool_pool, 390, 0x80}, {roll_pool_pool, 391, 0x3e},
    {roll_pool_pool, 394, 0x10}, {roll_pool_pool, 395, 0x40}, {roll_pool_pool, 398, 0x48},
    {roll_pool_pool, 399, 0x40}, {roll_pool_pool, 3, 0x3f},   {roll_pool_pool, 14, 0x00},
    {roll_pool_pool, 15, 0x00},  {roll_pool_pool, 18, 0x00},  {roll_pool_pool, 19, 0x00},
    {roll_pool_pool, 38, 0xf0},  {roll_pool_pool, 39, 0xbf},  {roll_pool_pool, 390, 0x80},
    {roll_pool_pool, 391, 0x3f}, {roll_pool_pool, 394, 0x10}, {roll_pool_pool, 395, 0x40},
    {roll_pool_pool, 398, 0x48}, {roll_pool_pool, 399, 0x40}, {roll_pool_pool, 14, 0x00},
    {roll_pool_pool, 15, 0x00},  {roll_pool_pool, 18, 0x00},  {roll_pool_pool, 19, 0x00},
    {roll_pool_pool, 391, 0x80}, {roll_pool_pool, 394, 0x10}, {roll_pool_pool, 395, 0x40},
    {roll_pool_pool, 398, 0x48}, {roll_pool_pool, 399, 0x40}, {roll_pool_pool, 14, 0x00},
    {roll_pool_pool, 15, 0x00},  {roll_pool_pool, 18, 0x00},  {roll_pool_pool, 19, 0x00},
    {roll_pool_pool, 394, 0x10}, {roll_pool_pool, 395, 0x40}, {roll_pool_pool, 398, 0x48},
    {roll_pool_pool, 399, 0x40}, {roll_pool_pool, 0, 0x00},   {roll_pool_pool, 1, 0x00},
    {roll_pool_pool, 2, 0x00},   {roll_pool_pool, 3, 0x00},   {roll_pool_pool, 14, 0x00},
    {roll_pool_pool, 15, 0x00},  {roll_pool_pool, 18, 0x00},  {roll_pool_pool, 19, 0x00},
    {roll_pool_pool, 32, 0x00},  {roll_pool_pool, 35, 0x80},  {roll_pool_pool, 36, 0x46},
    {roll_pool_pool, 37, 0x02},  {roll_pool_pool, 38, 0xf8},  {roll_pool_pool, 39, 0x7f},
    {roll_pool_pool, 394, 0x10}, {roll_pool_pool, 395, 0x40}, {roll_pool_pool, 398, 0x48},
    {roll_pool_pool, 399, 0x40}, {roll_pool_pool, 2, 0x00},   {roll_pool_pool, 14, 0x00},
    {roll_pool_pool, 15, 0x00},  {roll_pool_pool, 18, 0x00},  {roll_pool_pool, 19, 0x00},
    {roll_pool_pool, 38, 0x28},  {roll_pool_pool, 391, 0x41}, {roll_pool_pool, 394, 0x10},
    {roll_pool_pool, 395, 0x40}, {roll_pool_pool, 398, 0x48}, {roll_pool_pool, 399, 0x40},
};
// End of reference cases mwzmgxrknq.

// Reference cases, generated: set ngnjgghhjz, 4 cases. Do not edit by hand.
enum BalanceBuffer : int8_t { balance_pool };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BalanceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BalanceCase {
    const char* name{};
    BalanceRef block{};
    /// Bit pattern.
    uint32_t pool_first[9]{};
    /// Bit pattern.
    uint32_t pool_last[9]{};
    /// The 80-bit result's low 64 bits.
    uint64_t result_low{};
    /// Its sign and exponent.
    uint16_t result_high{};
};

inline constexpr BalanceCase balance_cases[] = {
    {"empty",
     {balance_pool, 0},
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     0x0000000000000000ull,
     0u},
    {"ends and newest",
     {balance_pool, 0},
     {0x3f800000u,
      0x40000000u,
      0x40400000u,
      0x40800000u,
      0x40a00000u,
      0x40c00000u,
      0x40e00000u,
      0x41000000u,
      0x41100000u},
     {0x42a40000u,
      0x42a60000u,
      0x42a80000u,
      0x42aa0000u,
      0x42ac0000u,
      0x42ae0000u,
      0x42b00000u,
      0x42b20000u,
      0x42b40000u},
     0xc58469e200000000ull,
     16385u},
    {"wide sum",
     {balance_pool, 0},
     {0x4c000000u,
      0x4d800000u,
      0x4e800000u,
      0x3f800000u,
      0x40000000u,
      0x40400000u,
      0xcc000000u,
      0xcd800000u,
      0xce800000u},
     {0x3e800000u,
      0x3f000000u,
      0x3f400000u,
      0xc0000000u,
      0xc0400000u,
      0xc0800000u,
      0x4479c000u,
      0x44798000u,
      0x44794000u},
     0xd3dcb08000000000ull,
     49145u},
    {"ordered sum",
     {balance_pool, 0},
     {0x5d800000u,
      0x5d800000u,
      0x5d800000u,
      0x3f800000u,
      0x40000000u,
      0x40400000u,
      0xdd800000u,
      0xdd800000u,
      0xdd800000u},
     {0x3f900000u,
      0x40180000u,
      0x40780000u,
      0x3ca3d70au,
      0x3f333333u,
      0x3cf5c28fu,
      0x4479c000u,
      0x44798000u,
      0x44794000u},
     0xa1b8ac4557377000ull,
     16378u},
};
// End of reference cases ngnjgghhjz.

// Reference cases, generated: set ygvzrhmtzn, 4 cases. Do not edit by hand.
enum IncomeBuffer : int8_t { income_pool };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IncomeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct IncomeCase {
    const char* name{};
    IncomeRef block{};
    /// Bit pattern.
    uint32_t pool_first[9]{};
    /// Bit pattern.
    uint32_t pool_last[9]{};
    /// The 80-bit result's low 64 bits.
    uint64_t result_low{};
    /// Its sign and exponent.
    uint16_t result_high{};
};

inline constexpr IncomeCase income_cases[] = {
    {"empty",
     {income_pool, 0},
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     0x0000000000000000ull,
     0u},
    {"ends and newest",
     {income_pool, 0},
     {0x3f800000u,
      0x40000000u,
      0x40400000u,
      0x40800000u,
      0x40a00000u,
      0x40c00000u,
      0x40e00000u,
      0x41000000u,
      0x41100000u},
     {0x42a40000u,
      0x42a60000u,
      0x42a80000u,
      0x42aa0000u,
      0x42ac0000u,
      0x42ae0000u,
      0x42b00000u,
      0x42b20000u,
      0x42b40000u},
     0xbe58462000000000ull,
     16390u},
    {"wide sum",
     {income_pool, 0},
     {0x4c000000u,
      0x4d800000u,
      0x4e800000u,
      0x3f800000u,
      0x40000000u,
      0x40400000u,
      0xcc000000u,
      0xcd800000u,
      0xce800000u},
     {0x3e800000u,
      0x3f000000u,
      0x3f400000u,
      0xc0000000u,
      0xc0400000u,
      0xc0800000u,
      0x4479c000u,
      0x44798000u,
      0x44794000u},
     0x8469ee0000000000ull,
     49150u},
    {"ordered sum",
     {income_pool, 0},
     {0x5d800000u,
      0x5d800000u,
      0x5d800000u,
      0x3f800000u,
      0x40000000u,
      0x40400000u,
      0xdd800000u,
      0xdd800000u,
      0xdd800000u},
     {0x3f900000u,
      0x40180000u,
      0x40780000u,
      0x3ca3d70au,
      0x3f333333u,
      0x3cf5c28fu,
      0x4479c000u,
      0x44798000u,
      0x44794000u},
     0xcb961112c2350000ull,
     16384u},
};
// End of reference cases ygvzrhmtzn.

// Reference cases, generated: set qnhhkqmqzy, 4 cases. Do not edit by hand.
enum OutgoBuffer : int8_t { outgo_pool };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OutgoRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OutgoCase {
    const char* name{};
    OutgoRef block{};
    /// Bit pattern.
    uint32_t pool_first[9]{};
    /// Bit pattern.
    uint32_t pool_last[9]{};
    /// The 80-bit result's low 64 bits.
    uint64_t result_low{};
    /// Its sign and exponent.
    uint16_t result_high{};
};

inline constexpr OutgoCase outgo_cases[] = {
    {"empty",
     {outgo_pool, 0},
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     {0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u,
      0x00000000u},
     0x0000000000000000ull,
     0u},
    {"ends and newest",
     {outgo_pool, 0},
     {0x3f800000u,
      0x40000000u,
      0x40400000u,
      0x40800000u,
      0x40a00000u,
      0x40c00000u,
      0x40e00000u,
      0x41000000u,
      0x41100000u},
     {0x42a40000u,
      0x42a60000u,
      0x42a80000u,
      0x42aa0000u,
      0x42ac0000u,
      0x42ae0000u,
      0x42b00000u,
      0x42b20000u,
      0x42b40000u},
     0xc384696c00000000ull,
     16390u},
    {"wide sum",
     {outgo_pool, 0},
     {0x4c000000u,
      0x4d800000u,
      0x4e800000u,
      0x3f800000u,
      0x40000000u,
      0x40400000u,
      0xcc000000u,
      0xcd800000u,
      0xce800000u},
     {0x3e800000u,
      0x3f000000u,
      0x3f400000u,
      0xc0000000u,
      0xc0400000u,
      0xc0800000u,
      0x4479c000u,
      0x44798000u,
      0x44794000u},
     0x8469ee0000000000ull,
     49149u},
    {"ordered sum",
     {outgo_pool, 0},
     {0x5d800000u,
      0x5d800000u,
      0x5d800000u,
      0x3f800000u,
      0x40000000u,
      0x40400000u,
      0xdd800000u,
      0xdd800000u,
      0xdd800000u},
     {0x3f900000u,
      0x40180000u,
      0x40780000u,
      0x3ca3d70au,
      0x3f333333u,
      0x3cf5c28fu,
      0x4479c000u,
      0x44798000u,
      0x44794000u},
     0x8144da96070fe000ull,
     16385u},
};
// End of reference cases qnhhkqmqzy.

// Reference cases, generated: set kzgqkssxms, 16 cases. Do not edit by hand.
enum ShareBuffer : int8_t { share_from_seat, share_to_seat, share_source, share_destination };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShareRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ShareCase {
    const char* name{};
    ShareRef origin{};
    ShareRef target{};
    /// Bit pattern.
    uint32_t amount{};
    uint8_t from_seat_index{};
    ShareRef from_seat_pool{};
    uint32_t to_seat_occupied{};
    uint8_t to_seat_status{};
    uint8_t to_seat_index{};
    ShareRef to_seat_pool{};
    /// Bit pattern.
    uint32_t source_level{};
    /// Bit pattern.
    uint32_t source_requested{};
    /// Bit pattern.
    uint32_t destination_level{};
    /// Bit pattern.
    uint32_t destination_cap{};
    /// Bit pattern.
    uint64_t destination_total{};
    /// Index into share_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into share_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ShareCase share_cases[] = {
    {"same seat",
     {share_from_seat, 0},
     {share_from_seat, 0},
     0x40000000u,
     4u,
     {share_source, 0},
     1u,
     2u,
     7u,
     {share_destination, 0},
     0x40f80000u,
     0x3f900000u,
     0x3fc00000u,
     0x40a00000u,
     0x4031000000000001ull,
     0,
     0,
     0,
     0},
    {"negative amount",
     {share_from_seat, 0},
     {share_to_seat, 0},
     0xbf000000u,
     4u,
     {share_source, 0},
     1u,
     3u,
     7u,
     {share_destination, 0},
     0x40f80000u,
     0x3f900000u,
     0x3fc00000u,
     0x40a00000u,
     0x4031000000000001ull,
     0,
     0,
     0,
     0},
    {"zero amount",
     {share_from_seat, 0},
     {share_to_seat, 0},
     0x00000000u,
     4u,
     {share_source, 0},
     1u,
     3u,
     7u,
     {share_destination, 0},
     0x40f80000u,
     0x3f900000u,
     0x3fc00000u,
     0x40a00000u,
     0x4031000000000001ull,
     0,
     0,
     0,
     0},
    {"empty source",
     {share_from_seat, 0},
     {share_to_seat, 0},
     0x3f800000u,
     4u,
     {share_source, 0},
     1u,
     3u,
     7u,
     {share_destination, 0},
     0x00000000u,
     0x3f900000u,
     0x3fc00000u,
     0x40a00000u,
     0x4031000000000001ull,
     0,
     0,
     0,
     0},
    {"debt",
     {share_from_seat, 0},
     {share_to_seat, 0},
     0x40a00000u,
     4u,
     {share_source, 0},
     1u,
     2u,
     7u,
     {share_destination, 0},
     0xbf800000u,
     0x3f900000u,
     0x3fc00000u,
     0x40a00000u,
     0x4031000000000001ull,
     0,
     0,
     0,
     0},
    {"unordered amount",
     {share_from_seat, 0},
     {share_to_seat, 0},
     0x7fc04321u,
     4u,
     {share_source, 0},
     1u,
     2u,
     7u,
     {share_destination, 0},
     0x40f80000u,
     0x3f900000u,
     0x3fc00000u,
     0x40a00000u,
     0x4031000000000001ull,
     0,
     0,
     0,
     0},
    {"fractional amount",
     {share_from_seat, 0},
     {share_to_seat, 0},
     0x3f000000u,
     4u,
     {share_source, 0},
     1u,
     2u,
     7u,
     {share_destination, 0},
     0x40f80000u,
     0x3f900000u,
     0x3fc00000u,
     0x40a00000u,
     0x4031000000000001ull,
     0,
     5,
     0,
     0},
    {"fits locally",
     {share_from_seat, 0},
     {share_to_seat, 0},
     0x40000000u,
     4u,
     {share_source, 0},
     1u,
     2u,
     7u,
     {share_destination, 0},
     0x40f80000u,
     0x3f900000u,
     0x3fc00000u,
     0x40a00000u,
     0x4031000000000001ull,
     5,
     6,
     0,
     0},
    {"source limit",
     {share_from_seat, 0},
     {share_to_seat, 0},
     0x40a00000u,
     4u,
     {share_source, 0},
     1u,
     2u,
     7u,
     {share_destination, 0},
     0x3fe00000u,
     0x3f900000u,
     0x3fc00000u,
     0x40a00000u,
     0x4031000000000001ull,
     11,
     8,
     0,
     0},
    {"destination limit",
     {share_from_seat, 0},
     {share_to_seat, 0},
     0x40c00000u,
     4u,
     {share_source, 0},
     1u,
     2u,
     7u,
     {share_destination, 0},
     0x40f80000u,
     0x3f900000u,
     0x3fc00000u,
     0x40a00000u,
     0x4031000000000001ull,
     19,
     7,
     0,
     0},
    {"already over cap",
     {share_from_seat, 0},
     {share_to_seat, 0},
     0x40000000u,
     4u,
     {share_source, 0},
     1u,
     2u,
     7u,
     {share_destination, 0},
     0x40f80000u,
     0x3f900000u,
     0x41000000u,
     0x40a00000u,
     0x4031000000000001ull,
     26,
     8,
     0,
     0},
    {"empty remote seat",
     {share_from_seat, 0},
     {share_to_seat, 0},
     0x40c00000u,
     4u,
     {share_source, 0},
     0u,
     3u,
     7u,
     {share_destination, 0},
     0x40f80000u,
     0x3f900000u,
     0x3fc00000u,
     0x40a00000u,
     0x4031000000000001ull,
     34,
     7,
     0,
     0},
    {"occupied remote seat",
     {share_from_seat, 0},
     {share_to_seat, 0},
     0x40c00000u,
     4u,
     {share_source, 0},
     256u,
     3u,
     7u,
     {share_destination, 0},
     0x40f80000u,
     0x3f900000u,
     0x3fc00000u,
     0x40a00000u,
     0x4031000000000001ull,
     41,
     4,
     0,
     1},
    {"remote source limit",
     {share_from_seat, 0},
     {share_to_seat, 0},
     0x41100000u,
     4u,
     {share_source, 0},
     1u,
     3u,
     7u,
     {share_destination, 0},
     0x40f80000u,
     0x3f900000u,
     0x3fc00000u,
     0x40a00000u,
     0x4031000000000001ull,
     45,
     4,
     1,
     1},
    {"other status",
     {share_from_seat, 0},
     {share_to_seat, 0},
     0x40c00000u,
     4u,
     {share_source, 0},
     1u,
     4u,
     7u,
     {share_destination, 0},
     0x40f80000u,
     0x3f900000u,
     0x3fc00000u,
     0x40a00000u,
     0x4031000000000001ull,
     49,
     7,
     2,
     0},
    {"rounded free space",
     {share_from_seat, 0},
     {share_to_seat, 0},
     0x40400000u,
     4u,
     {share_source, 0},
     1u,
     2u,
     7u,
     {share_destination, 0},
     0x40f80000u,
     0x3f900000u,
     0x3dcccccdu,
     0x40000000u,
     0x4031000000000001ull,
     56,
     15,
     2,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShareChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ShareChange share_changes[] = {
    {share_source, 2, 0xe8},       {share_source, 18, 0xd0},      {share_destination, 2, 0x00},
    {share_destination, 3, 0x40},  {share_destination, 29, 0x80}, {share_source, 2, 0xb8},
    {share_source, 18, 0x48},      {share_source, 19, 0x40},      {share_destination, 2, 0x60},
    {share_destination, 3, 0x40},  {share_destination, 30, 0x33}, {share_source, 2, 0x00},
    {share_source, 3, 0x00},       {share_source, 18, 0x38},      {share_source, 19, 0x40},
    {share_destination, 2, 0x50},  {share_destination, 3, 0x40},  {share_destination, 29, 0xc0},
    {share_destination, 30, 0x32}, {share_source, 2, 0x88},       {share_source, 18, 0x94},
    {share_source, 19, 0x40},      {share_destination, 2, 0xa0},  {share_destination, 3, 0x40},
    {share_destination, 29, 0x80}, {share_destination, 30, 0x34}, {share_source, 2, 0x2c},
    {share_source, 3, 0x41},       {share_source, 18, 0xf0},      {share_source, 19, 0xbf},
    {share_destination, 2, 0xa0},  {share_destination, 3, 0x40},  {share_destination, 24, 0x02},
    {share_destination, 30, 0x2c}, {share_source, 2, 0x88},       {share_source, 18, 0x94},
    {share_source, 19, 0x40},      {share_destination, 2, 0xa0},  {share_destination, 3, 0x40},
    {share_destination, 29, 0x80}, {share_destination, 30, 0x34}, {share_source, 2, 0xe0},
    {share_source, 3, 0x3f},       {share_source, 18, 0xe4},      {share_source, 19, 0x40},
    {share_source, 2, 0x00},       {share_source, 3, 0x00},       {share_source, 18, 0x0e},
    {share_source, 19, 0x41},      {share_source, 2, 0x88},       {share_source, 18, 0x94},
    {share_source, 19, 0x40},      {share_destination, 2, 0xa0},  {share_destination, 3, 0x40},
    {share_destination, 29, 0x80}, {share_destination, 30, 0x34}, {share_source, 0, 0x33},
    {share_source, 1, 0x33},       {share_source, 2, 0xbb},       {share_source, 16, 0x9a},
    {share_source, 17, 0x99},      {share_source, 18, 0x41},      {share_source, 19, 0x40},
    {share_destination, 0, 0x00},  {share_destination, 1, 0x00},  {share_destination, 2, 0x00},
    {share_destination, 3, 0x40},  {share_destination, 27, 0x66}, {share_destination, 28, 0x66},
    {share_destination, 29, 0xe6}, {share_destination, 30, 0x32},
};

enum ShareCalled : uint8_t { share_calls_send };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShareCall {
    ShareCalled called{};
    uint8_t argument_count{};
    ShareRef arguments[4]{};
    ShareRef result{};
};

inline constexpr ShareCall share_calls[] = {
    {share_calls_send,
     4,
     {{-1, 1086324740}, {share_to_seat, 7}, {-1, 1086324736}, {-1, 3}},
     {-1, 0}},
    {share_calls_send,
     4,
     {{-1, 1089994756}, {share_to_seat, 7}, {-1, 1089994752}, {-1, 3}},
     {-1, 0}},
};
// End of reference cases kzgqkssxms.

// Reference cases, generated: set vvxnsmpwrp, 2 cases. Do not edit by hand.
enum SetupBuffer : int8_t { setup_pools, setup_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetupRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetupCase {
    const char* name{};
    uint32_t pools_dirty0{};
    uint32_t pools_dirty1{};
    uint32_t pools_dirty2{};
    uint32_t pools_dirty3{};
    uint32_t pools_dirty4{};
    uint32_t pools_dirty5{};
    uint32_t pools_dirty6{};
    uint32_t pools_dirty7{};
    uint32_t pools_dirty8{};
    uint32_t pools_dirty9{};
    uint32_t game_seat0_occupied{};
    uint8_t game_seat0_status{};
    uint8_t game_seat0_index{};
    uint32_t game_seat1_occupied{};
    uint8_t game_seat1_status{};
    uint8_t game_seat1_index{};
    uint32_t game_seat2_occupied{};
    uint8_t game_seat2_status{};
    uint8_t game_seat2_index{};
    uint32_t game_seat3_occupied{};
    uint8_t game_seat3_status{};
    uint8_t game_seat3_index{};
    uint32_t game_seat4_occupied{};
    uint8_t game_seat4_status{};
    uint8_t game_seat4_index{};
    uint32_t game_seat5_occupied{};
    uint8_t game_seat5_status{};
    uint8_t game_seat5_index{};
    uint32_t game_seat6_occupied{};
    uint8_t game_seat6_status{};
    uint8_t game_seat6_index{};
    uint32_t game_seat7_occupied{};
    uint8_t game_seat7_status{};
    uint8_t game_seat7_index{};
    uint32_t game_seat8_occupied{};
    uint8_t game_seat8_status{};
    uint8_t game_seat8_index{};
    uint32_t game_seat9_occupied{};
    uint8_t game_seat9_status{};
    uint8_t game_seat9_index{};
    uint32_t game_seat10_occupied{};
    uint8_t game_seat10_status{};
    uint8_t game_seat10_index{};
    SetupRef match{};
    /// Index into setup_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into setup_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SetupCase setup_cases[] = {
    {"all seat kinds",
     1u,
     2u,
     3u,
     4u,
     5u,
     6u,
     7u,
     8u,
     9u,
     10u,
     1u,
     1u,
     0u,
     1u,
     2u,
     1u,
     1u,
     3u,
     2u,
     1u,
     0u,
     3u,
     1u,
     4u,
     4u,
     0u,
     1u,
     5u,
     1u,
     2u,
     10u,
     256u,
     3u,
     11u,
     1u,
     1u,
     9u,
     1u,
     2u,
     8u,
     1u,
     3u,
     7u,
     {setup_game, 0},
     0,
     59,
     0,
     17},
    {"empty seats",
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {setup_game, 0},
     59,
     49,
     17,
     11},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetupChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetupChange setup_changes[] = {
    {setup_pools, 6, 0x80},    {setup_pools, 7, 0x3f},    {setup_pools, 396, 0x00},
    {setup_pools, 406, 0x80},  {setup_pools, 407, 0x3f},  {setup_pools, 796, 0x00},
    {setup_pools, 806, 0x80},  {setup_pools, 807, 0x3f},  {setup_pools, 1196, 0x00},
    {setup_pools, 1206, 0x80}, {setup_pools, 1207, 0x3f}, {setup_pools, 1596, 0x00},
    {setup_pools, 1606, 0x80}, {setup_pools, 1607, 0x3f}, {setup_pools, 1996, 0x00},
    {setup_pools, 2006, 0x80}, {setup_pools, 2007, 0x3f}, {setup_pools, 2396, 0x00},
    {setup_pools, 2406, 0x80}, {setup_pools, 2407, 0x3f}, {setup_pools, 2796, 0x00},
    {setup_pools, 2806, 0x80}, {setup_pools, 2807, 0x3f}, {setup_pools, 3196, 0x00},
    {setup_pools, 3206, 0x80}, {setup_pools, 3207, 0x3f}, {setup_pools, 3596, 0x00},
    {setup_pools, 3606, 0x80}, {setup_pools, 3607, 0x3f}, {setup_pools, 3996, 0x00},
    {setup_game, 9489, 0x10},  {setup_game, 9491, 0x38},  {setup_game, 9760, 0x90},
    {setup_game, 9761, 0x11},  {setup_game, 9763, 0x38},  {setup_game, 10032, 0x20},
    {setup_game, 10033, 0x13}, {setup_game, 10035, 0x38}, {setup_game, 10304, 0xb0},
    {setup_game, 10305, 0x14}, {setup_game, 10307, 0x38}, {setup_game, 10576, 0x40},
    {setup_game, 10577, 0x16}, {setup_game, 10579, 0x38}, {setup_game, 10848, 0xd0},
    {setup_game, 10849, 0x17}, {setup_game, 10851, 0x38}, {setup_game, 11120, 0x60},
    {setup_game, 11121, 0x19}, {setup_game, 11123, 0x38}, {setup_game, 11392, 0xf0},
    {setup_game, 11393, 0x1a}, {setup_game, 11395, 0x38}, {setup_game, 11664, 0x80},
    {setup_game, 11665, 0x1c}, {setup_game, 11667, 0x38}, {setup_game, 11936, 0x10},
    {setup_game, 11937, 0x1e}, {setup_game, 11939, 0x38}, {setup_pools, 6, 0x80},
    {setup_pools, 7, 0x3f},    {setup_pools, 406, 0x80},  {setup_pools, 407, 0x3f},
    {setup_pools, 806, 0x80},  {setup_pools, 807, 0x3f},  {setup_pools, 1206, 0x80},
    {setup_pools, 1207, 0x3f}, {setup_pools, 1606, 0x80}, {setup_pools, 1607, 0x3f},
    {setup_pools, 2006, 0x80}, {setup_pools, 2007, 0x3f}, {setup_pools, 2406, 0x80},
    {setup_pools, 2407, 0x3f}, {setup_pools, 2806, 0x80}, {setup_pools, 2807, 0x3f},
    {setup_pools, 3206, 0x80}, {setup_pools, 3207, 0x3f}, {setup_pools, 3606, 0x80},
    {setup_pools, 3607, 0x3f}, {setup_game, 9489, 0x10},  {setup_game, 9491, 0x38},
    {setup_game, 9760, 0x90},  {setup_game, 9761, 0x11},  {setup_game, 9763, 0x38},
    {setup_game, 10032, 0x20}, {setup_game, 10033, 0x13}, {setup_game, 10035, 0x38},
    {setup_game, 10304, 0xb0}, {setup_game, 10305, 0x14}, {setup_game, 10307, 0x38},
    {setup_game, 10576, 0x40}, {setup_game, 10577, 0x16}, {setup_game, 10579, 0x38},
    {setup_game, 10848, 0xd0}, {setup_game, 10849, 0x17}, {setup_game, 10851, 0x38},
    {setup_game, 11120, 0x60}, {setup_game, 11121, 0x19}, {setup_game, 11123, 0x38},
    {setup_game, 11392, 0xf0}, {setup_game, 11393, 0x1a}, {setup_game, 11395, 0x38},
    {setup_game, 11664, 0x80}, {setup_game, 11665, 0x1c}, {setup_game, 11667, 0x38},
    {setup_game, 11936, 0x10}, {setup_game, 11937, 0x1e}, {setup_game, 11939, 0x38},
};

enum SetupCalled : uint8_t { setup_calls_allocate, setup_calls_grids, setup_calls_profile };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SetupCall {
    SetupCalled called{};
    uint8_t argument_count{};
    SetupRef arguments[1]{};
    SetupRef result{};
};

inline constexpr SetupCall setup_calls[] = {
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 0}},
    {setup_calls_grids, 1, {{setup_game, 9220}}, {-1, 0}},
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 400}},
    {setup_calls_grids, 1, {{setup_game, 9492}}, {-1, 0}},
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 800}},
    {setup_calls_grids, 1, {{setup_game, 9764}}, {-1, 0}},
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 1200}},
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 1600}},
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 2000}},
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 2400}},
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 2800}},
    {setup_calls_grids, 1, {{setup_game, 11124}}, {-1, 0}},
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 3200}},
    {setup_calls_grids, 1, {{setup_game, 11396}}, {-1, 0}},
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 3600}},
    {setup_calls_grids, 1, {{setup_game, 11668}}, {-1, 0}},
    {setup_calls_profile, 0, {}, {-1, 0}},
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 0}},
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 400}},
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 800}},
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 1200}},
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 1600}},
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 2000}},
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 2400}},
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 2800}},
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 3200}},
    {setup_calls_allocate, 1, {{-1, 400}}, {setup_pools, 3600}},
    {setup_calls_profile, 0, {}, {-1, 0}},
};
// End of reference cases vvxnsmpwrp.

using Pools = std::array<KingdomsPlayerPool, 10>;

/// Apply the recorded bytes to a copy, so a write anywhere else also fails.
template <class T, class Case, class Change, size_t N>
T after(T before, const Case& c, const Change (&changes)[N], int8_t buffer) {
    auto bytes = std::as_writable_bytes(std::span(&before, 1));
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        if (change.buffer == buffer)
            bytes[change.offset] = std::byte{change.value};
    }
    return before;
}

template <class T>
void check_bytes(const T& actual, const T& expected) {
    OA_CHECK(std::memcmp(&actual, &expected, sizeof(T)) == 0);
}

/// Both ends hold three samples. All intervening slots start empty.
void seed_samples(KingdomsPlayerPool& pool, const auto& c) {
    for (size_t i = 0; i < 3; ++i) {
        const auto sample = [i](const uint32_t* bits) {
            return KingdomsPoolSample{
                std::bit_cast<float>(bits[3 * i]),
                std::bit_cast<float>(bits[3 * i + 1]),
                std::bit_cast<float>(bits[3 * i + 2])
            };
        };
        pool.samples[i] = sample(c.pool_first);
        pool.samples[27 + i] = sample(c.pool_last);
    }
}

void check_clear() {
    for (const auto& c : clear_pool_cases) {
        KingdomsPlayerPool pool{};
        std::memset(&pool, 0xa5, sizeof(pool));
        const auto expected = after(pool, c, clear_pool_changes, clear_pool_pool);
        OA_CHECK(c.block.buffer == clear_pool_pool && c.block.offset == 0);
        OA_CHECK(c.result.buffer == c.block.buffer && c.result.offset == c.block.offset);
        OA_CHECK(sim_clear_resource_block(pool) == &pool);
        check_bytes(pool, expected);
    }
}

void check_roll() {
    for (const auto& c : roll_pool_cases) {
        std::printf("settle %s\n", c.name);
        OA_CHECK(c.block.buffer == roll_pool_pool && c.block.offset == 0);
        KingdomsPlayerPool pool{};
        pool.level = std::bit_cast<float>(c.pool_level);
        pool.cap = std::bit_cast<float>(c.pool_cap);
        pool.ratio = std::bit_cast<float>(c.pool_ratio);
        pool.produced = std::bit_cast<float>(c.pool_produced);
        pool.requested = std::bit_cast<float>(c.pool_requested);
        pool.gate = std::bit_cast<float>(c.pool_gate);
        pool.total = std::bit_cast<double>(c.pool_total);
        pool.wasted = std::bit_cast<double>(c.pool_wasted);
        seed_samples(pool, c);
        const auto expected = after(pool, c, roll_pool_changes, roll_pool_pool);
        sim_roll_resource_sample(pool);
        check_bytes(pool, expected);
    }
}

/// Compare the explicit leading bit, fraction, sign and biased exponent.
/// These sums are all normal doubles or zero.
void check_column(const auto& cases, int8_t buffer, double (*sum)(const KingdomsPlayerPool&)) {
    for (const auto& c : cases) {
        std::printf("sample %s\n", c.name);
        OA_CHECK(c.block.buffer == buffer && c.block.offset == 0);
        KingdomsPlayerPool pool{};
        seed_samples(pool, c);
        const auto before = pool;
        const auto bits = std::bit_cast<uint64_t>(sum(pool));
        const uint64_t exponent = (bits >> 52) & 0x7ffu;
        const uint64_t sign = (bits >> 63) << 15;
        const auto leading = uint64_t{1} << 63;
        OA_CHECK(c.result_low == (exponent ? leading | (bits << 11) : 0));
        OA_CHECK(c.result_high == (sign | (exponent ? exponent + 16383 - 1023 : 0)));
        check_bytes(pool, before);
    }
}

struct Sender {
    std::span<const ShareCall> calls{};
    const KingdomsPlayerPool* giver{};
    float debited{};
    float previous_demand{};
};

void send(void* context, uint8_t source, uint8_t destination, float amount, uint8_t kind) {
    auto& sender = *static_cast<Sender*>(context);
    OA_CHECK(!sender.calls.empty());
    if (sender.calls.empty())
        return;
    const auto& call = sender.calls.front();
    sender.calls = sender.calls.subspan(1);
    OA_CHECK(call.called == share_calls_send && call.argument_count == 4);
    // The two player identifiers are bytes, even when a whole word was supplied.
    OA_CHECK(source == static_cast<uint8_t>(call.arguments[0].offset));
    OA_CHECK(destination == static_cast<uint8_t>(call.arguments[1].offset));
    OA_CHECK(std::bit_cast<uint32_t>(amount) == call.arguments[2].offset);
    OA_CHECK(kind == call.arguments[3].offset);
    OA_CHECK(sender.giver->level == sender.debited);
    OA_CHECK(sender.giver->requested == sender.previous_demand);
}

void check_gifts() {
    for (const auto& c : share_cases) {
        std::printf("gift %s\n", c.name);
        KingdomsPlayer source{}, destination{};
        OA_CHECK(c.origin.buffer == share_from_seat && c.origin.offset == 0);
        OA_CHECK(c.from_seat_pool.buffer == share_source && c.from_seat_pool.offset == 0);
        OA_CHECK(c.to_seat_pool.buffer == share_destination && c.to_seat_pool.offset == 0);
        source.index = c.from_seat_index;
        source.float_object = 10;
        destination.index = c.to_seat_index;
        destination.occupied = c.to_seat_occupied;
        destination.status = c.to_seat_status;
        destination.float_object = 1;
        Pools pools{};
        auto& giver = pools.back();
        auto& receiver = pools.front();
        giver.level = std::bit_cast<float>(c.source_level);
        giver.requested = std::bit_cast<float>(c.source_requested);
        receiver.level = std::bit_cast<float>(c.destination_level);
        receiver.cap = std::bit_cast<float>(c.destination_cap);
        receiver.total = std::bit_cast<double>(c.destination_total);
        const auto expected_source = after(source, c, share_changes, share_from_seat);
        const auto expected_destination = after(destination, c, share_changes, share_to_seat);
        Pools expected = pools;
        expected.back() = after(giver, c, share_changes, share_source);
        expected.front() = after(receiver, c, share_changes, share_destination);
        Sender sender{
            std::span(share_calls).subspan(c.first_call, c.call_count),
            &giver,
            expected.back().level,
            giver.requested
        };
        const auto& target = c.target.buffer == share_from_seat ? source : destination;
        sim_transfer_seat_resource(
            source, target, std::bit_cast<float>(c.amount), pools, {&sender, send}
        );
        OA_CHECK(sender.calls.empty());
        check_bytes(pools, expected);
        check_bytes(source, expected_source);
        check_bytes(destination, expected_destination);
    }
}

/// Observe each allocation through its published reference before the next
/// grid or profile call. Later seats must still be untouched at that point.
struct Setup {
    KingdomsGame game{};
    Pools pools{};
    Pools expected{};
    SightGrids grids{};
    std::span<const SetupCall> calls{};
    size_t ready{};

    void check_until(SetupCalled event) {
        while (!calls.empty() && calls.front().called == setup_calls_allocate) {
            const auto& call = calls.front();
            OA_CHECK(call.argument_count == 1);
            OA_CHECK(call.arguments[0].offset == sizeof(KingdomsPlayerPool));
            OA_CHECK(call.result.buffer == setup_pools);
            OA_CHECK(
                call.result.offset == static_cast<int64_t>(ready * sizeof(KingdomsPlayerPool))
            );
            OA_CHECK(game.players[ready].float_object == ready + 1);
            check_bytes(pools[ready], expected[ready]);
            ++ready;
            calls = calls.subspan(1);
        }
        for (size_t i = ready; i < 10; ++i)
            OA_CHECK(game.players[i].float_object == 0);
        OA_CHECK(!calls.empty() && calls.front().called == event);
    }
};

void prepare_grid(
    KingdomsPlayer& seat,
    const KingdomsGame& game,
    uint8_t* data,
    uint32_t size,
    const SeatGridHooks& hooks
) {
    auto& run = *static_cast<Setup*>(hooks.context);
    run.check_until(setup_calls_grids);
    if (run.calls.empty())
        return;
    const auto& call = run.calls.front();
    OA_CHECK(&game == &run.game);
    OA_CHECK(call.argument_count == 1 && call.arguments[0].buffer == setup_game);
    const auto slot = static_cast<size_t>(&seat - game.players);
    const auto offset = offsetof(KingdomsGame, players) + slot * sizeof(KingdomsPlayer);
    OA_CHECK(static_cast<int64_t>(offset) == call.arguments[0].offset);
    const auto grid = run.grids[slot];
    OA_CHECK(data == grid.data() && size == grid.size());
    run.calls = run.calls.subspan(1);
}

/// The mission lookup starts the actual profile loader. Neither file is present.
const char* mission_string(void* context, oa_ref32, int32_t) {
    auto& run = *static_cast<Setup*>(context);
    run.check_until(setup_calls_profile);
    if (!run.calls.empty()) {
        OA_CHECK(run.calls.front().argument_count == 0);
        run.calls = run.calls.subspan(1);
    }
    return nullptr;
}

void check_setup() {
    for (const auto& c : setup_cases) {
        std::printf("setup %s\n", c.name);
        Setup run{};
        OA_CHECK(c.match.buffer == setup_game && c.match.offset == 0);
        run.calls = std::span(setup_calls).subspan(c.first_call, c.call_count);
        const auto seed = [&](size_t i, uint32_t occupied, uint8_t status, uint8_t index) {
            auto& seat = run.game.players[i];
            seat.occupied = occupied;
            seat.status = status;
            seat.index = index;
        };
        seed(0, c.game_seat0_occupied, c.game_seat0_status, c.game_seat0_index);
        seed(1, c.game_seat1_occupied, c.game_seat1_status, c.game_seat1_index);
        seed(2, c.game_seat2_occupied, c.game_seat2_status, c.game_seat2_index);
        seed(3, c.game_seat3_occupied, c.game_seat3_status, c.game_seat3_index);
        seed(4, c.game_seat4_occupied, c.game_seat4_status, c.game_seat4_index);
        seed(5, c.game_seat5_occupied, c.game_seat5_status, c.game_seat5_index);
        seed(6, c.game_seat6_occupied, c.game_seat6_status, c.game_seat6_index);
        seed(7, c.game_seat7_occupied, c.game_seat7_status, c.game_seat7_index);
        seed(8, c.game_seat8_occupied, c.game_seat8_status, c.game_seat8_index);
        seed(9, c.game_seat9_occupied, c.game_seat9_status, c.game_seat9_index);
        seed(10, c.game_seat10_occupied, c.game_seat10_status, c.game_seat10_index);
        const uint32_t dirty[] = {
            c.pools_dirty0,
            c.pools_dirty1,
            c.pools_dirty2,
            c.pools_dirty3,
            c.pools_dirty4,
            c.pools_dirty5,
            c.pools_dirty6,
            c.pools_dirty7,
            c.pools_dirty8,
            c.pools_dirty9
        };
        uint8_t grids[10][16]{};
        for (size_t i = 0; i < 10; ++i) {
            run.pools[i].samples[29].requested = std::bit_cast<float>(dirty[i]);
            run.grids[i] = grids[i];
        }
        run.expected = after(run.pools, c, setup_changes, setup_pools);
        auto expected_game = after(run.game, c, setup_changes, setup_game);
        // Convert the recorded contiguous blocks to one-based pool slots.
        const auto first = expected_game.players[0].float_object;
        for (size_t i = 0; i < 10; ++i) {
            auto& seat = expected_game.players[i];
            const auto distance = seat.float_object - first;
            OA_CHECK(distance % 400 == 0);
            seat.float_object = distance / 400 + 1;
        }
        ProfileHooks profile{};
        profile.context = &run;
        profile.mission_string = mission_string;
        profile.load_file = [](void*, const char*, int32_t& size) -> const char* {
            size = -1;
            return nullptr;
        };
        profile.apply_weights = [](void*, uint32_t) {};
        profile.apply_limits = [](void*, uint32_t) {};
        SeatGridHooks hooks{};
        hooks.context = &run;
        if (c.game_seat0_occupied)
            sim_alloc_seat_resources(run.game, run.pools, run.grids, hooks, profile, prepare_grid);
        else
            sim_alloc_seat_resources(run.game, run.pools, run.grids, hooks, profile);
        OA_CHECK(run.calls.empty());
        OA_CHECK(run.ready == 10);
        check_bytes(run.game, expected_game);
        check_bytes(run.pools, run.expected);
    }
}

#ifndef _WIN32
/// An invalid slot or a missing sender must stop play with a diagnostic.
void check_fault(oa_ref32 ref, const char* message) {
    int channel[2]{};
    if (pipe(channel) != 0) {
        OA_CHECK(false);
        return;
    }
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        close(channel[0]);
        if (dup2(channel[1], STDERR_FILENO) == -1)
            _exit(1);
        close(channel[1]);
        Pools pools{};
        pools[0].level = 2;
        KingdomsPlayer source{}, destination{};
        source.float_object = ref;
        destination.occupied = 1;
        destination.status = 3;
        sim_transfer_seat_resource(source, destination, 1, pools, {});
        _exit(1);
    }
    close(channel[1]);
    char text[128]{};
    OA_CHECK(read(channel[0], text, sizeof(text) - 1) > 0);
    close(channel[0]);
    int status{};
    OA_CHECK(child > 0 && waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    OA_CHECK(std::strcmp(text, message) == 0);
}
#endif
} // namespace

int main() {
    OA_CHECK(not_implemented().empty());
    check_clear();
    check_roll();
    check_column(balance_cases, balance_pool, sim_sum_sample_column_0);
    check_column(income_cases, income_pool, sim_sum_sample_column_1);
    check_column(outgo_cases, outgo_pool, sim_sum_sample_column_2);
    check_gifts();
    check_setup();
#ifndef _WIN32
    check_fault(11, "invalid player pool\n");
    check_fault(1, "not implemented: net_send_shared_resource\n");
#endif
    return oa::test::check_exit_status();
}
