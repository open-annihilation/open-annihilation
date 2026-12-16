// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Footprint changes on the first, middle and last class grids.

#include "oa/kingdoms/sim/movement/class_motion.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace {

// clang-format off
// Reference cases, generated: set xqjmspjpzy, 12 cases. Do not edit by hand.
enum ClassPassabilityBuffer : int8_t { class_passability_game, class_passability_plots, class_passability_features, class_passability_first, class_passability_middle, class_passability_last };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClassPassabilityRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ClassPassabilityCase {
    uint32_t cell{};
    uint32_t footprint{};
    uint32_t game_width{};
    uint32_t game_height{};
    ClassPassabilityRef game_plots{};
    ClassPassabilityRef game_features{};
    uint32_t game_count{};
    uint8_t game_sea{};
    uint32_t plots_h1{};
    uint32_t plots_h2{};
    uint16_t plots_block{};
    uint16_t plots_object{};
    uint32_t features_flags{};
    ClassPassabilityRef world{};
    int32_t base_z{};
    int32_t base_x{};
    uint32_t first_name{};
    uint32_t first_foot{};
    uint32_t first_depth{};
    uint32_t first_bad{};
    uint32_t first_slopes{};
    uint32_t first_width{};
    uint32_t first_height{};
    ClassPassabilityRef first_grid{};
    uint32_t middle_name{};
    uint32_t middle_foot{};
    uint32_t middle_depth{};
    uint32_t middle_bad{};
    uint32_t middle_slopes{};
    uint32_t middle_width{};
    uint32_t middle_height{};
    ClassPassabilityRef middle_grid{};
    uint32_t last_name{};
    uint32_t last_foot{};
    uint32_t last_depth{};
    uint32_t last_bad{};
    uint32_t last_slopes{};
    uint32_t last_width{};
    uint32_t last_height{};
    ClassPassabilityRef last_grid{};
    bool base_z_written{};
    int32_t base_z_after{};
    bool base_x_written{};
    int32_t base_x_after{};
    bool first_name_written{};
    uint32_t first_name_after{};
    bool first_foot_written{};
    uint32_t first_foot_after{};
    bool first_depth_written{};
    uint32_t first_depth_after{};
    bool first_bad_written{};
    uint32_t first_bad_after{};
    bool first_slopes_written{};
    uint32_t first_slopes_after{};
    bool first_width_written{};
    uint32_t first_width_after{};
    bool first_height_written{};
    uint32_t first_height_after{};
    bool middle_name_written{};
    uint32_t middle_name_after{};
    bool middle_foot_written{};
    uint32_t middle_foot_after{};
    bool middle_depth_written{};
    uint32_t middle_depth_after{};
    bool middle_bad_written{};
    uint32_t middle_bad_after{};
    bool middle_slopes_written{};
    uint32_t middle_slopes_after{};
    bool middle_width_written{};
    uint32_t middle_width_after{};
    bool middle_height_written{};
    uint32_t middle_height_after{};
    bool last_name_written{};
    uint32_t last_name_after{};
    bool last_foot_written{};
    uint32_t last_foot_after{};
    bool last_depth_written{};
    uint32_t last_depth_after{};
    bool last_bad_written{};
    uint32_t last_bad_after{};
    bool last_slopes_written{};
    uint32_t last_slopes_after{};
    bool last_width_written{};
    uint32_t last_width_after{};
    bool last_height_written{};
    uint32_t last_height_after{};
    /// Index into class_passability_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ClassPassabilityCase class_passability_cases[] = {
    {262148u, 131074u, 16u, 16u, {class_passability_plots, 0}, {class_passability_features, 0}, 2u, 98u, 198920u, 353843u, 4096u, 1u, 32u, {class_passability_game, 0}, 291, 291, 1u, 65537u, 3639617296u, 3639617296u, 4294967295u, 16u, 16u, {class_passability_first, 0}, 14u, 65537u, 3639617296u, 3639617296u, 4294967295u, 11u, 13u, {class_passability_middle, 0}, 32u, 131078u, 3639617296u, 3639617296u, 4294967295u, 15u, 11u, {class_passability_last, 0}, true, 2, true, 2, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 0, 45},
    {589834u, 131073u, 16u, 16u, {class_passability_plots, 0}, {class_passability_features, 0}, 2u, 34u, 198920u, 353843u, 4096u, 1u, 131104u, {class_passability_game, 0}, 291, 291, 1u, 327685u, 3639617296u, 3639617296u, 4294967295u, 16u, 16u, {class_passability_first, 0}, 14u, 65537u, 3639617296u, 3639617296u, 4294967295u, 11u, 13u, {class_passability_middle, 0}, 0u, 131078u, 3639617296u, 3639617296u, 4294967295u, 15u, 11u, {class_passability_last, 0}, true, 7, true, 8, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 45, 32},
    {65537u, 786441u, 16u, 16u, {class_passability_plots, 0}, {class_passability_features, 0}, 2u, 14u, 198920u, 353843u, 4096u, 1u, 0u, {class_passability_game, 0}, 291, 291, 1u, 196610u, 3639617296u, 3639617296u, 4294967295u, 16u, 16u, {class_passability_first, 0}, 0u, 65537u, 3639617296u, 3639617296u, 4294967295u, 11u, 13u, {class_passability_middle, 0}, 32u, 131078u, 3639617296u, 3639617296u, 4294967295u, 15u, 11u, {class_passability_last, 0}, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 77, 143},
    {196616u, 196613u, 16u, 16u, {class_passability_plots, 0}, {class_passability_features, 0}, 2u, 60u, 198920u, 353843u, 4096u, 1u, 131104u, {class_passability_game, 0}, 291, 291, 1u, 131077u, 3639617296u, 3639617296u, 4294967295u, 16u, 16u, {class_passability_first, 0}, 0u, 65537u, 3639617296u, 3639617296u, 4294967295u, 11u, 13u, {class_passability_middle, 0}, 0u, 131078u, 3639617296u, 3639617296u, 4294967295u, 15u, 11u, {class_passability_last, 0}, true, 0, true, 2, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 220, 44},
    {196616u, 196614u, 16u, 16u, {class_passability_plots, 0}, {class_passability_features, 0}, 2u, 60u, 198920u, 353843u, 4096u, 1u, 32u, {class_passability_game, 0}, 291, 291, 1u, 131077u, 3639617296u, 3639617296u, 4294967295u, 16u, 16u, {class_passability_first, 0}, 0u, 65537u, 3639617296u, 3639617296u, 4294967295u, 11u, 13u, {class_passability_middle, 0}, 0u, 131078u, 3639617296u, 3639617296u, 4294967295u, 15u, 11u, {class_passability_last, 0}, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 264, 48},
    {262148u, 65535u, 16u, 16u, {class_passability_plots, 0}, {class_passability_features, 0}, 2u, 65u, 198920u, 353843u, 4096u, 1u, 131104u, {class_passability_game, 0}, 291, 291, 0u, 65537u, 3639617296u, 3639617296u, 4294967295u, 16u, 16u, {class_passability_first, 0}, 14u, 65537u, 3639617296u, 3639617296u, 4294967295u, 11u, 13u, {class_passability_middle, 0}, 32u, 131078u, 3639617296u, 3639617296u, 4294967295u, 15u, 11u, {class_passability_last, 0}, true, 2, true, 2, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 312, 10},
    {0u, 131075u, 16u, 16u, {class_passability_plots, 0}, {class_passability_features, 0}, 2u, 20u, 198920u, 353843u, 4096u, 1u, 32u, {class_passability_game, 0}, 291, 291, 1u, 131073u, 3639617296u, 3639617296u, 4294967295u, 16u, 16u, {class_passability_first, 0}, 0u, 65537u, 3639617296u, 3639617296u, 4294967295u, 11u, 13u, {class_passability_middle, 0}, 32u, 131078u, 3639617296u, 3639617296u, 4294967295u, 15u, 11u, {class_passability_last, 0}, true, -1, true, -1, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 322, 16},
    {4294836220u, 65537u, 16u, 16u, {class_passability_plots, 0}, {class_passability_features, 0}, 2u, 82u, 198920u, 353843u, 4096u, 1u, 0u, {class_passability_game, 0}, 291, 291, 1u, 131074u, 3639617296u, 3639617296u, 4294967295u, 16u, 16u, {class_passability_first, 0}, 14u, 65537u, 3639617296u, 3639617296u, 4294967295u, 11u, 13u, {class_passability_middle, 0}, 32u, 131078u, 3639617296u, 3639617296u, 4294967295u, 15u, 11u, {class_passability_last, 0}, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 338, 295},
    {720908u, 262147u, 16u, 16u, {class_passability_plots, 0}, {class_passability_features, 0}, 2u, 58u, 198920u, 353843u, 4096u, 1u, 32u, {class_passability_game, 0}, 291, 291, 0u, 196610u, 3639617296u, 3639617296u, 4294967295u, 16u, 16u, {class_passability_first, 0}, 0u, 65537u, 3639617296u, 3639617296u, 4294967295u, 11u, 13u, {class_passability_middle, 0}, 32u, 131078u, 3639617296u, 3639617296u, 4294967295u, 15u, 11u, {class_passability_last, 0}, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 633, 18},
    {1441814u, 131075u, 16u, 16u, {class_passability_plots, 0}, {class_passability_features, 0}, 2u, 118u, 198920u, 353843u, 4096u, 1u, 131104u, {class_passability_game, 0}, 291, 291, 1u, 131074u, 3639617296u, 3639617296u, 4294967295u, 16u, 16u, {class_passability_first, 0}, 14u, 65537u, 3639617296u, 3639617296u, 4294967295u, 11u, 13u, {class_passability_middle, 0}, 32u, 131078u, 3639617296u, 3639617296u, 4294967295u, 15u, 11u, {class_passability_last, 0}, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 651, 0},
    {65537u, 262148u, 16u, 16u, {class_passability_plots, 0}, {class_passability_features, 0}, 2u, 8u, 198920u, 353843u, 4096u, 1u, 32u, {class_passability_game, 0}, 291, 291, 1u, 131074u, 3639617296u, 3639617296u, 4294967295u, 0u, 0u, {class_passability_first, 0}, 0u, 65537u, 3639617296u, 3639617296u, 4294967295u, 0u, 0u, {class_passability_middle, 0}, 0u, 131078u, 3639617296u, 3639617296u, 4294967295u, 0u, 0u, {class_passability_last, 0}, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 651, 0},
    {327684u, 131073u, 16u, 16u, {class_passability_plots, 0}, {class_passability_features, 0}, 2u, 115u, 198920u, 353843u, 4096u, 1u, 131104u, {class_passability_game, 0}, 291, 291, 0u, 131074u, 3639617296u, 3639617296u, 4294967295u, 16u, 16u, {class_passability_first, 0}, 0u, 65537u, 3639617296u, 3639617296u, 4294967295u, 11u, 13u, {class_passability_middle, 0}, 0u, 131078u, 3639617296u, 3639617296u, 4294967295u, 15u, 11u, {class_passability_last, 0}, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 651, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClassPassabilityChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ClassPassabilityChange class_passability_changes[] = {
    {class_passability_first, 13, 0xea},
    {class_passability_first, 14, 0xee},
    {class_passability_first, 15, 0xae},
    {class_passability_first, 17, 0xea},
    {class_passability_first, 18, 0xce},
    {class_passability_first, 19, 0xac},
    {class_passability_first, 21, 0xea},
    {class_passability_first, 22, 0xce},
    {class_passability_first, 23, 0xa8},
    {class_passability_first, 25, 0xea},
    {class_passability_first, 26, 0xce},
    {class_passability_first, 27, 0xac},
    {class_passability_middle, 13, 0xea},
    {class_passability_middle, 14, 0xee},
    {class_passability_middle, 15, 0xae},
    {class_passability_middle, 17, 0xea},
    {class_passability_middle, 18, 0xce},
    {class_passability_middle, 19, 0xac},
    {class_passability_middle, 21, 0xea},
    {class_passability_middle, 22, 0xce},
    {class_passability_middle, 23, 0xa8},
    {class_passability_middle, 25, 0xea},
    {class_passability_middle, 26, 0xce},
    {class_passability_middle, 27, 0xac},
    {class_passability_last, 1, 0xcc},
    {class_passability_last, 2, 0x8c},
    {class_passability_last, 3, 0xa8},
    {class_passability_last, 5, 0xee},
    {class_passability_last, 6, 0x8c},
    {class_passability_last, 7, 0xa8},
    {class_passability_last, 9, 0xee},
    {class_passability_last, 10, 0x8c},
    {class_passability_last, 11, 0xa8},
    {class_passability_last, 13, 0xee},
    {class_passability_last, 14, 0x8c},
    {class_passability_last, 15, 0xa8},
    {class_passability_last, 17, 0xee},
    {class_passability_last, 18, 0x8c},
    {class_passability_last, 19, 0xa8},
    {class_passability_last, 21, 0xee},
    {class_passability_last, 22, 0x8c},
    {class_passability_last, 23, 0xa8},
    {class_passability_last, 25, 0xee},
    {class_passability_last, 26, 0xcc},
    {class_passability_last, 27, 0xac},
    {class_passability_first, 22, 0x99},
    {class_passability_first, 23, 0xc9},
    {class_passability_first, 26, 0xcc},
    {class_passability_first, 27, 0xcc},
    {class_passability_first, 30, 0xee},
    {class_passability_first, 31, 0xee},
    {class_passability_first, 34, 0xee},
    {class_passability_first, 35, 0xee},
    {class_passability_first, 38, 0xee},
    {class_passability_first, 39, 0xee},
    {class_passability_first, 42, 0xcc},
    {class_passability_first, 43, 0xcc},
    {class_passability_first, 46, 0x88},
    {class_passability_first, 47, 0x88},
    {class_passability_first, 84, 0xee},
    {class_passability_first, 85, 0x8c},
    {class_passability_first, 88, 0xee},
    {class_passability_first, 89, 0x8c},
    {class_passability_first, 92, 0xee},
    {class_passability_first, 93, 0x8c},
    {class_passability_first, 96, 0xee},
    {class_passability_first, 97, 0x8c},
    {class_passability_first, 100, 0xee},
    {class_passability_first, 101, 0x8c},
    {class_passability_first, 104, 0xcc},
    {class_passability_first, 105, 0x8c},
    {class_passability_first, 108, 0x88},
    {class_passability_first, 109, 0x88},
    {class_passability_middle, 80, 0xee},
    {class_passability_middle, 81, 0xee},
    {class_passability_middle, 84, 0xee},
    {class_passability_middle, 85, 0xee},
    {class_passability_first, 0, 0xcc},
    {class_passability_first, 1, 0xcc},
    {class_passability_first, 2, 0xcc},
    {class_passability_first, 3, 0xcc},
    {class_passability_first, 4, 0xec},
    {class_passability_first, 5, 0xee},
    {class_passability_first, 6, 0xee},
    {class_passability_first, 7, 0xee},
    {class_passability_first, 8, 0xec},
    {class_passability_first, 9, 0xee},
    {class_passability_first, 10, 0xee},
    {class_passability_first, 11, 0xee},
    {class_passability_first, 12, 0xec},
    {class_passability_first, 13, 0xee},
    {class_passability_first, 14, 0xee},
    {class_passability_first, 15, 0xee},
    {class_passability_first, 16, 0xec},
    {class_passability_first, 17, 0xee},
    {class_passability_first, 18, 0xee},
    {class_passability_first, 19, 0xee},
    {class_passability_first, 20, 0xec},
    {class_passability_first, 21, 0xee},
    {class_passability_first, 22, 0xee},
    {class_passability_first, 23, 0xee},
    {class_passability_first, 24, 0xec},
    {class_passability_first, 25, 0xee},
    {class_passability_first, 26, 0xee},
    {class_passability_first, 27, 0xee},
    {class_passability_first, 28, 0xec},
    {class_passability_first, 29, 0xee},
    {class_passability_first, 30, 0xee},
    {class_passability_first, 31, 0xee},
    {class_passability_first, 32, 0xec},
    {class_passability_first, 33, 0xee},
    {class_passability_first, 34, 0xee},
    {class_passability_first, 35, 0xee},
    {class_passability_first, 36, 0xec},
    {class_passability_first, 37, 0xee},
    {class_passability_first, 38, 0xee},
    {class_passability_first, 39, 0xee},
    {class_passability_first, 40, 0xec},
    {class_passability_first, 41, 0xee},
    {class_passability_first, 42, 0xee},
    {class_passability_first, 43, 0xee},
    {class_passability_first, 64, 0xcc},
    {class_passability_first, 65, 0xcc},
    {class_passability_first, 66, 0x8c},
    {class_passability_first, 68, 0xee},
    {class_passability_first, 69, 0xee},
    {class_passability_first, 70, 0x8c},
    {class_passability_first, 72, 0xee},
    {class_passability_first, 73, 0xee},
    {class_passability_first, 74, 0x8c},
    {class_passability_first, 76, 0xee},
    {class_passability_first, 77, 0xee},
    {class_passability_first, 78, 0x8c},
    {class_passability_first, 80, 0xee},
    {class_passability_first, 81, 0xee},
    {class_passability_first, 82, 0x8c},
    {class_passability_first, 84, 0xee},
    {class_passability_first, 85, 0xee},
    {class_passability_first, 86, 0x8c},
    {class_passability_first, 88, 0xee},
    {class_passability_first, 89, 0xee},
    {class_passability_first, 90, 0x8c},
    {class_passability_first, 92, 0xee},
    {class_passability_first, 93, 0xee},
    {class_passability_first, 94, 0x8c},
    {class_passability_first, 96, 0xee},
    {class_passability_first, 97, 0xee},
    {class_passability_first, 98, 0x8c},
    {class_passability_first, 100, 0xee},
    {class_passability_first, 101, 0xee},
    {class_passability_first, 102, 0x8c},
    {class_passability_first, 104, 0xee},
    {class_passability_first, 105, 0xee},
    {class_passability_first, 106, 0x8c},
    {class_passability_last, 0, 0xcc},
    {class_passability_last, 1, 0xcc},
    {class_passability_last, 2, 0xcc},
    {class_passability_last, 3, 0xcc},
    {class_passability_last, 4, 0xec},
    {class_passability_last, 5, 0xee},
    {class_passability_last, 6, 0xee},
    {class_passability_last, 7, 0xee},
    {class_passability_last, 8, 0xec},
    {class_passability_last, 9, 0xee},
    {class_passability_last, 10, 0xee},
    {class_passability_last, 11, 0xee},
    {class_passability_last, 12, 0xec},
    {class_passability_last, 13, 0xee},
    {class_passability_last, 14, 0xee},
    {class_passability_last, 15, 0xee},
    {class_passability_last, 16, 0xec},
    {class_passability_last, 17, 0xee},
    {class_passability_last, 18, 0xee},
    {class_passability_last, 19, 0xee},
    {class_passability_last, 20, 0xec},
    {class_passability_last, 21, 0xee},
    {class_passability_last, 22, 0xee},
    {class_passability_last, 23, 0xee},
    {class_passability_last, 24, 0xec},
    {class_passability_last, 25, 0xee},
    {class_passability_last, 26, 0xee},
    {class_passability_last, 27, 0xee},
    {class_passability_last, 28, 0xec},
    {class_passability_last, 29, 0xee},
    {class_passability_last, 30, 0xee},
    {class_passability_last, 31, 0xee},
    {class_passability_last, 32, 0xec},
    {class_passability_last, 33, 0xee},
    {class_passability_last, 34, 0xee},
    {class_passability_last, 35, 0xee},
    {class_passability_last, 36, 0xcc},
    {class_passability_last, 37, 0xcc},
    {class_passability_last, 38, 0xcc},
    {class_passability_last, 39, 0xcc},
    {class_passability_last, 40, 0x88},
    {class_passability_last, 41, 0x88},
    {class_passability_last, 42, 0x88},
    {class_passability_last, 43, 0x88},
    {class_passability_last, 60, 0xcc},
    {class_passability_last, 61, 0xac},
    {class_passability_last, 64, 0xee},
    {class_passability_last, 65, 0xae},
    {class_passability_last, 68, 0xee},
    {class_passability_last, 69, 0xae},
    {class_passability_last, 72, 0xee},
    {class_passability_last, 73, 0xae},
    {class_passability_last, 76, 0xee},
    {class_passability_last, 77, 0xae},
    {class_passability_last, 80, 0xee},
    {class_passability_last, 81, 0xae},
    {class_passability_last, 84, 0xee},
    {class_passability_last, 85, 0xae},
    {class_passability_last, 88, 0xee},
    {class_passability_last, 89, 0xae},
    {class_passability_last, 92, 0xee},
    {class_passability_last, 93, 0xae},
    {class_passability_last, 96, 0xcc},
    {class_passability_last, 97, 0xac},
    {class_passability_last, 100, 0x88},
    {class_passability_last, 101, 0xa8},
    {class_passability_first, 12, 0xea},
    {class_passability_first, 13, 0xee},
    {class_passability_first, 14, 0x9c},
    {class_passability_first, 15, 0xa9},
    {class_passability_first, 16, 0xea},
    {class_passability_first, 17, 0xee},
    {class_passability_first, 18, 0x9c},
    {class_passability_first, 19, 0xa9},
    {class_passability_first, 20, 0xea},
    {class_passability_first, 21, 0xee},
    {class_passability_first, 22, 0x9c},
    {class_passability_first, 23, 0xa9},
    {class_passability_first, 24, 0xea},
    {class_passability_first, 25, 0xee},
    {class_passability_first, 26, 0xcc},
    {class_passability_first, 27, 0xac},
    {class_passability_first, 28, 0xea},
    {class_passability_first, 29, 0xee},
    {class_passability_first, 30, 0xee},
    {class_passability_first, 31, 0xae},
    {class_passability_first, 32, 0xea},
    {class_passability_first, 33, 0xee},
    {class_passability_first, 34, 0xee},
    {class_passability_first, 35, 0xae},
    {class_passability_first, 36, 0xea},
    {class_passability_first, 37, 0xee},
    {class_passability_first, 38, 0xee},
    {class_passability_first, 39, 0xae},
    {class_passability_first, 40, 0xca},
    {class_passability_first, 41, 0xcc},
    {class_passability_first, 42, 0xcc},
    {class_passability_first, 43, 0xac},
    {class_passability_first, 44, 0x8a},
    {class_passability_first, 45, 0x88},
    {class_passability_first, 46, 0x88},
    {class_passability_first, 47, 0xa8},
    {class_passability_first, 48, 0x8a},
    {class_passability_first, 49, 0x88},
    {class_passability_first, 50, 0x88},
    {class_passability_first, 51, 0xa8},
    {class_passability_first, 52, 0x8a},
    {class_passability_first, 53, 0x88},
    {class_passability_first, 54, 0x88},
    {class_passability_first, 55, 0xa8},
    {class_passability_first, 12, 0xea},
    {class_passability_first, 13, 0xee},
    {class_passability_first, 14, 0x8c},
    {class_passability_first, 15, 0xa8},
    {class_passability_first, 16, 0xea},
    {class_passability_first, 17, 0xee},
    {class_passability_first, 18, 0x8c},
    {class_passability_first, 19, 0xa8},
    {class_passability_first, 20, 0xea},
    {class_passability_first, 21, 0xee},
    {class_passability_first, 22, 0x8c},
    {class_passability_first, 23, 0xa8},
    {class_passability_first, 24, 0xea},
    {class_passability_first, 25, 0xee},
    {class_passability_first, 26, 0xcc},
    {class_passability_first, 27, 0xac},
    {class_passability_first, 28, 0xea},
    {class_passability_first, 29, 0xee},
    {class_passability_first, 30, 0xee},
    {class_passability_first, 31, 0xae},
    {class_passability_first, 32, 0xea},
    {class_passability_first, 33, 0xee},
    {class_passability_first, 34, 0xee},
    {class_passability_first, 35, 0xae},
    {class_passability_first, 36, 0xea},
    {class_passability_first, 37, 0xee},
    {class_passability_first, 38, 0xee},
    {class_passability_first, 39, 0xae},
    {class_passability_first, 40, 0xca},
    {class_passability_first, 41, 0xcc},
    {class_passability_first, 42, 0xcc},
    {class_passability_first, 43, 0xac},
    {class_passability_first, 44, 0x8a},
    {class_passability_first, 45, 0x88},
    {class_passability_first, 46, 0x88},
    {class_passability_first, 47, 0xa8},
    {class_passability_first, 48, 0x8a},
    {class_passability_first, 49, 0x88},
    {class_passability_first, 50, 0x88},
    {class_passability_first, 51, 0xa8},
    {class_passability_first, 52, 0x8a},
    {class_passability_first, 53, 0x88},
    {class_passability_first, 54, 0x88},
    {class_passability_first, 55, 0xa8},
    {class_passability_first, 56, 0x8a},
    {class_passability_first, 57, 0x88},
    {class_passability_first, 58, 0x88},
    {class_passability_first, 59, 0xa8},
    {class_passability_middle, 13, 0xea},
    {class_passability_middle, 14, 0xae},
    {class_passability_last, 1, 0xcc},
    {class_passability_last, 2, 0xac},
    {class_passability_last, 5, 0xee},
    {class_passability_last, 6, 0xac},
    {class_passability_last, 9, 0xee},
    {class_passability_last, 10, 0xac},
    {class_passability_last, 13, 0xee},
    {class_passability_last, 14, 0xac},
    {class_passability_first, 0, 0xcc},
    {class_passability_first, 1, 0xac},
    {class_passability_first, 4, 0xec},
    {class_passability_first, 5, 0xae},
    {class_passability_first, 8, 0xec},
    {class_passability_first, 9, 0xae},
    {class_passability_first, 12, 0xec},
    {class_passability_first, 13, 0xae},
    {class_passability_last, 0, 0xcc},
    {class_passability_last, 1, 0xac},
    {class_passability_last, 4, 0xec},
    {class_passability_last, 5, 0xae},
    {class_passability_last, 8, 0xec},
    {class_passability_last, 9, 0xae},
    {class_passability_last, 12, 0xec},
    {class_passability_last, 13, 0xae},
    {class_passability_first, 0, 0xcc},
    {class_passability_first, 1, 0xcc},
    {class_passability_first, 2, 0xcc},
    {class_passability_first, 3, 0xcc},
    {class_passability_first, 4, 0xec},
    {class_passability_first, 5, 0xee},
    {class_passability_first, 6, 0xee},
    {class_passability_first, 7, 0xee},
    {class_passability_first, 8, 0xec},
    {class_passability_first, 9, 0xee},
    {class_passability_first, 10, 0xee},
    {class_passability_first, 11, 0xee},
    {class_passability_first, 12, 0xec},
    {class_passability_first, 13, 0xee},
    {class_passability_first, 14, 0xee},
    {class_passability_first, 15, 0xee},
    {class_passability_first, 16, 0xec},
    {class_passability_first, 17, 0xee},
    {class_passability_first, 18, 0xee},
    {class_passability_first, 19, 0xee},
    {class_passability_first, 20, 0xec},
    {class_passability_first, 21, 0xee},
    {class_passability_first, 22, 0xee},
    {class_passability_first, 23, 0xee},
    {class_passability_first, 24, 0xec},
    {class_passability_first, 25, 0xee},
    {class_passability_first, 26, 0xee},
    {class_passability_first, 27, 0xee},
    {class_passability_first, 28, 0xec},
    {class_passability_first, 29, 0xee},
    {class_passability_first, 30, 0xee},
    {class_passability_first, 31, 0xee},
    {class_passability_first, 32, 0xec},
    {class_passability_first, 33, 0xee},
    {class_passability_first, 34, 0xee},
    {class_passability_first, 35, 0xee},
    {class_passability_first, 36, 0xec},
    {class_passability_first, 37, 0xee},
    {class_passability_first, 38, 0xee},
    {class_passability_first, 39, 0xee},
    {class_passability_first, 40, 0xec},
    {class_passability_first, 41, 0xee},
    {class_passability_first, 42, 0xee},
    {class_passability_first, 43, 0xee},
    {class_passability_first, 44, 0xec},
    {class_passability_first, 45, 0xee},
    {class_passability_first, 46, 0xee},
    {class_passability_first, 47, 0xee},
    {class_passability_first, 48, 0xec},
    {class_passability_first, 49, 0xee},
    {class_passability_first, 50, 0xee},
    {class_passability_first, 51, 0xee},
    {class_passability_first, 52, 0xcc},
    {class_passability_first, 53, 0xcc},
    {class_passability_first, 54, 0xcc},
    {class_passability_first, 55, 0xcc},
    {class_passability_first, 56, 0x88},
    {class_passability_first, 57, 0x88},
    {class_passability_first, 58, 0x88},
    {class_passability_first, 59, 0x88},
    {class_passability_first, 60, 0x88},
    {class_passability_first, 61, 0x88},
    {class_passability_first, 62, 0x88},
    {class_passability_first, 63, 0x88},
    {class_passability_first, 64, 0xcc},
    {class_passability_first, 65, 0xcc},
    {class_passability_first, 66, 0xcc},
    {class_passability_first, 67, 0x88},
    {class_passability_first, 68, 0xee},
    {class_passability_first, 69, 0xee},
    {class_passability_first, 70, 0xce},
    {class_passability_first, 71, 0x88},
    {class_passability_first, 72, 0xee},
    {class_passability_first, 73, 0xee},
    {class_passability_first, 74, 0xce},
    {class_passability_first, 75, 0x88},
    {class_passability_first, 76, 0xee},
    {class_passability_first, 77, 0xee},
    {class_passability_first, 78, 0xce},
    {class_passability_first, 79, 0x88},
    {class_passability_first, 80, 0xee},
    {class_passability_first, 81, 0xee},
    {class_passability_first, 82, 0xce},
    {class_passability_first, 83, 0x88},
    {class_passability_first, 84, 0xee},
    {class_passability_first, 85, 0xee},
    {class_passability_first, 86, 0xce},
    {class_passability_first, 87, 0x88},
    {class_passability_first, 88, 0xee},
    {class_passability_first, 89, 0xee},
    {class_passability_first, 90, 0xce},
    {class_passability_first, 91, 0x88},
    {class_passability_first, 92, 0xee},
    {class_passability_first, 93, 0xee},
    {class_passability_first, 94, 0xce},
    {class_passability_first, 95, 0x88},
    {class_passability_first, 96, 0xee},
    {class_passability_first, 97, 0xee},
    {class_passability_first, 98, 0xce},
    {class_passability_first, 99, 0x88},
    {class_passability_first, 100, 0xee},
    {class_passability_first, 101, 0xee},
    {class_passability_first, 102, 0xce},
    {class_passability_first, 103, 0x88},
    {class_passability_first, 104, 0xee},
    {class_passability_first, 105, 0xee},
    {class_passability_first, 106, 0xce},
    {class_passability_first, 107, 0x88},
    {class_passability_first, 108, 0xee},
    {class_passability_first, 109, 0xee},
    {class_passability_first, 110, 0xce},
    {class_passability_first, 111, 0x88},
    {class_passability_first, 112, 0xee},
    {class_passability_first, 113, 0xee},
    {class_passability_first, 114, 0xce},
    {class_passability_first, 115, 0x88},
    {class_passability_first, 116, 0xcc},
    {class_passability_first, 117, 0xcc},
    {class_passability_first, 118, 0xcc},
    {class_passability_first, 119, 0x88},
    {class_passability_first, 120, 0x88},
    {class_passability_first, 121, 0x88},
    {class_passability_first, 122, 0x88},
    {class_passability_first, 123, 0x88},
    {class_passability_first, 124, 0x88},
    {class_passability_first, 125, 0x88},
    {class_passability_first, 126, 0x88},
    {class_passability_first, 127, 0x88},
    {class_passability_middle, 0, 0xcc},
    {class_passability_middle, 1, 0xcc},
    {class_passability_middle, 2, 0xcc},
    {class_passability_middle, 3, 0xcc},
    {class_passability_middle, 4, 0xec},
    {class_passability_middle, 5, 0xee},
    {class_passability_middle, 6, 0xee},
    {class_passability_middle, 7, 0xee},
    {class_passability_middle, 8, 0xec},
    {class_passability_middle, 9, 0xee},
    {class_passability_middle, 10, 0xee},
    {class_passability_middle, 11, 0xee},
    {class_passability_middle, 12, 0xec},
    {class_passability_middle, 13, 0xee},
    {class_passability_middle, 14, 0xee},
    {class_passability_middle, 15, 0xee},
    {class_passability_middle, 16, 0xec},
    {class_passability_middle, 17, 0xee},
    {class_passability_middle, 18, 0xee},
    {class_passability_middle, 19, 0xee},
    {class_passability_middle, 20, 0xec},
    {class_passability_middle, 21, 0xee},
    {class_passability_middle, 22, 0xee},
    {class_passability_middle, 23, 0xee},
    {class_passability_middle, 24, 0xec},
    {class_passability_middle, 25, 0xee},
    {class_passability_middle, 26, 0xee},
    {class_passability_middle, 27, 0xee},
    {class_passability_middle, 28, 0xec},
    {class_passability_middle, 29, 0xee},
    {class_passability_middle, 30, 0xee},
    {class_passability_middle, 31, 0xee},
    {class_passability_middle, 32, 0xec},
    {class_passability_middle, 33, 0xee},
    {class_passability_middle, 34, 0xee},
    {class_passability_middle, 35, 0xee},
    {class_passability_middle, 36, 0xec},
    {class_passability_middle, 37, 0xee},
    {class_passability_middle, 38, 0xee},
    {class_passability_middle, 39, 0xee},
    {class_passability_middle, 40, 0xec},
    {class_passability_middle, 41, 0xee},
    {class_passability_middle, 42, 0xee},
    {class_passability_middle, 43, 0xee},
    {class_passability_middle, 44, 0xcc},
    {class_passability_middle, 45, 0xcc},
    {class_passability_middle, 46, 0xac},
    {class_passability_middle, 48, 0xee},
    {class_passability_middle, 49, 0xee},
    {class_passability_middle, 50, 0xae},
    {class_passability_middle, 52, 0xee},
    {class_passability_middle, 53, 0xee},
    {class_passability_middle, 54, 0xae},
    {class_passability_middle, 56, 0xee},
    {class_passability_middle, 57, 0xee},
    {class_passability_middle, 58, 0xae},
    {class_passability_middle, 60, 0xee},
    {class_passability_middle, 61, 0xee},
    {class_passability_middle, 62, 0xae},
    {class_passability_middle, 64, 0xee},
    {class_passability_middle, 65, 0xee},
    {class_passability_middle, 66, 0xae},
    {class_passability_middle, 68, 0xee},
    {class_passability_middle, 69, 0xee},
    {class_passability_middle, 70, 0xae},
    {class_passability_middle, 72, 0xee},
    {class_passability_middle, 73, 0xee},
    {class_passability_middle, 74, 0xae},
    {class_passability_middle, 76, 0xee},
    {class_passability_middle, 77, 0xee},
    {class_passability_middle, 78, 0xae},
    {class_passability_middle, 80, 0xee},
    {class_passability_middle, 81, 0xee},
    {class_passability_middle, 82, 0xae},
    {class_passability_middle, 84, 0xee},
    {class_passability_middle, 85, 0xee},
    {class_passability_middle, 86, 0xae},
    {class_passability_last, 0, 0xcc},
    {class_passability_last, 1, 0xcc},
    {class_passability_last, 2, 0xcc},
    {class_passability_last, 3, 0xcc},
    {class_passability_last, 4, 0xec},
    {class_passability_last, 5, 0xee},
    {class_passability_last, 6, 0xee},
    {class_passability_last, 7, 0xee},
    {class_passability_last, 8, 0xec},
    {class_passability_last, 9, 0xee},
    {class_passability_last, 10, 0xee},
    {class_passability_last, 11, 0xee},
    {class_passability_last, 12, 0xec},
    {class_passability_last, 13, 0xee},
    {class_passability_last, 14, 0xee},
    {class_passability_last, 15, 0xee},
    {class_passability_last, 16, 0xec},
    {class_passability_last, 17, 0xee},
    {class_passability_last, 18, 0xee},
    {class_passability_last, 19, 0xee},
    {class_passability_last, 20, 0xec},
    {class_passability_last, 21, 0xee},
    {class_passability_last, 22, 0xee},
    {class_passability_last, 23, 0xee},
    {class_passability_last, 24, 0xec},
    {class_passability_last, 25, 0xee},
    {class_passability_last, 26, 0xee},
    {class_passability_last, 27, 0xee},
    {class_passability_last, 28, 0xec},
    {class_passability_last, 29, 0xee},
    {class_passability_last, 30, 0xee},
    {class_passability_last, 31, 0xee},
    {class_passability_last, 32, 0xec},
    {class_passability_last, 33, 0xee},
    {class_passability_last, 34, 0xee},
    {class_passability_last, 35, 0xee},
    {class_passability_last, 36, 0xcc},
    {class_passability_last, 37, 0xcc},
    {class_passability_last, 38, 0xcc},
    {class_passability_last, 39, 0xcc},
    {class_passability_last, 40, 0x88},
    {class_passability_last, 41, 0x88},
    {class_passability_last, 42, 0x88},
    {class_passability_last, 43, 0x88},
    {class_passability_last, 44, 0x88},
    {class_passability_last, 45, 0x88},
    {class_passability_last, 46, 0x88},
    {class_passability_last, 47, 0x88},
    {class_passability_last, 48, 0x88},
    {class_passability_last, 49, 0x88},
    {class_passability_last, 50, 0x88},
    {class_passability_last, 51, 0x88},
    {class_passability_last, 52, 0x88},
    {class_passability_last, 53, 0x88},
    {class_passability_last, 54, 0x88},
    {class_passability_last, 55, 0x88},
    {class_passability_last, 56, 0x88},
    {class_passability_last, 57, 0x88},
    {class_passability_last, 58, 0x88},
    {class_passability_last, 59, 0x88},
    {class_passability_last, 60, 0xcc},
    {class_passability_last, 61, 0xac},
    {class_passability_last, 64, 0xee},
    {class_passability_last, 65, 0xae},
    {class_passability_last, 68, 0xee},
    {class_passability_last, 69, 0xae},
    {class_passability_last, 72, 0xee},
    {class_passability_last, 73, 0xae},
    {class_passability_last, 76, 0xee},
    {class_passability_last, 77, 0xae},
    {class_passability_last, 80, 0xee},
    {class_passability_last, 81, 0xae},
    {class_passability_last, 84, 0xee},
    {class_passability_last, 85, 0xae},
    {class_passability_last, 88, 0xee},
    {class_passability_last, 89, 0xae},
    {class_passability_last, 92, 0xee},
    {class_passability_last, 93, 0xae},
    {class_passability_last, 96, 0xcc},
    {class_passability_last, 97, 0xac},
    {class_passability_last, 100, 0x88},
    {class_passability_last, 101, 0xa8},
    {class_passability_last, 104, 0x88},
    {class_passability_last, 105, 0xa8},
    {class_passability_last, 108, 0x88},
    {class_passability_last, 109, 0xa8},
    {class_passability_last, 112, 0x88},
    {class_passability_last, 113, 0xa8},
    {class_passability_last, 116, 0x88},
    {class_passability_last, 117, 0xa8},
    {class_passability_last, 84, 0xea},
    {class_passability_last, 85, 0xae},
    {class_passability_last, 88, 0xea},
    {class_passability_last, 89, 0xae},
    {class_passability_last, 92, 0xea},
    {class_passability_last, 93, 0xae},
    {class_passability_last, 96, 0xca},
    {class_passability_last, 97, 0xac},
    {class_passability_last, 100, 0x8a},
    {class_passability_last, 101, 0xa8},
    {class_passability_last, 104, 0x8a},
    {class_passability_last, 105, 0xa8},
    {class_passability_last, 108, 0x8a},
    {class_passability_last, 109, 0xa8},
    {class_passability_last, 112, 0x8a},
    {class_passability_last, 113, 0xa8},
    {class_passability_last, 116, 0x8a},
    {class_passability_last, 117, 0xa8},
};
// End of reference cases xqjmspjpzy.
// clang-format on

using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::data::defs_movement::MovementClass;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::movement::ClassPassability;
using oa::kingdoms::sim::movement::sim_alloc_class_grid;
using oa::kingdoms::sim::movement::sim_stamp_class_grids;
using oa::kingdoms::sim::movement::sim_stamp_unit_on_class_grids;

using Grid = std::array<uint32_t, 32>;

void set_height(MapPlot& plot, uint32_t packed) {
    plot.height = static_cast<uint8_t>(packed);
    plot.high_height = static_cast<uint8_t>(packed >> 8);
    plot.low_height = static_cast<uint8_t>(packed >> 16);
    plot.metal = static_cast<uint8_t>(packed >> 24);
}

void check(const ClassPassabilityCase& c, bool from_unit) {
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = static_cast<int32_t>(c.game_width);
    game->map_tiles_y = static_cast<int32_t>(c.game_height);
    game->sea_level = c.game_sea;
    game->feature_def_count = static_cast<int32_t>(c.game_count);
    std::array<MapPlot, 16 * 16> plots{};
    set_height(plots[4 * 16 + 4], c.plots_h1);
    set_height(plots[5 * 16 + 8], c.plots_h2);
    plots[3 * 16 + 6].marks = c.plots_block;
    plots[6 * 16 + 5].feature = c.plots_object;
    std::array<KingdomsFeature, 2> features{};
    features[1].flags = c.features_flags;
    ClassPassability samples{};
    samples.world.game = game.get();
    samples.world.plots = plots.data();
    samples.world.features = features.data();
    samples.window.origin_x = c.base_x;
    samples.window.origin_z = c.base_z;
    std::array<MovementClass, 32> classes{};
    std::array<Grid, 3> words{};
    for (auto& grid : words) {
        grid.fill(0xaaaaaaaau);
    }
    const auto open = [&](std::size_t slot,
                          Grid& grid,
                          uint32_t name,
                          uint32_t foot,
                          uint32_t depth,
                          uint32_t bad,
                          uint32_t slopes,
                          uint32_t width,
                          uint32_t height) {
        auto& m = classes[slot];
        m.name = name;
        m.footprint_x = static_cast<int16_t>(foot);
        m.footprint_z = static_cast<int16_t>(foot >> 16);
        m.max_water_depth = static_cast<int16_t>(depth);
        m.min_water_depth = static_cast<int16_t>(depth >> 16);
        m.bad_max_water_depth = static_cast<int16_t>(bad);
        m.bad_min_water_depth = static_cast<int16_t>(bad >> 16);
        m.max_slope = static_cast<uint8_t>(slopes);
        m.bad_slope = static_cast<uint8_t>(slopes >> 8);
        m.max_water_slope = static_cast<uint8_t>(slopes >> 16);
        m.bad_water_slope = static_cast<uint8_t>(slopes >> 24);
        if (width != 0 && height != 0) {
            samples.grids[slot].cells = grid;
        }
        sim_alloc_class_grid(
            m, static_cast<int32_t>(width), static_cast<int32_t>(height), samples.grids[slot]
        );
    };
    open(
        0,
        words[0],
        c.first_name,
        c.first_foot,
        c.first_depth,
        c.first_bad,
        c.first_slopes,
        c.first_width,
        c.first_height
    );
    open(
        13,
        words[1],
        c.middle_name,
        c.middle_foot,
        c.middle_depth,
        c.middle_bad,
        c.middle_slopes,
        c.middle_width,
        c.middle_height
    );
    open(
        31,
        words[2],
        c.last_name,
        c.last_foot,
        c.last_depth,
        c.last_bad,
        c.last_slopes,
        c.last_width,
        c.last_height
    );

    auto expected = words;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = class_passability_changes[c.first_change + i];
        OA_CHECK(
            change.buffer >= class_passability_first && change.buffer <= class_passability_last
        );
        auto& grid = expected[static_cast<std::size_t>(change.buffer - class_passability_first)];
        auto data = std::as_writable_bytes(std::span{grid});
        OA_CHECK(change.offset < data.size());
        data[change.offset] = static_cast<std::byte>(change.value);
    }
    if (from_unit) {
        KingdomsUnit unit{};
        unit.cell[0] = static_cast<int16_t>(c.cell);
        unit.cell[1] = static_cast<int16_t>(c.cell >> 16);
        unit.footprint_x = static_cast<int16_t>(c.footprint);
        unit.footprint_z = static_cast<int16_t>(c.footprint >> 16);
        sim_stamp_unit_on_class_grids(classes, unit, nullptr, *game, {&unit, &unit}, samples);
    } else {
        sim_stamp_class_grids(classes, c.cell, c.footprint, samples);
    }
    OA_CHECK(samples.window.origin_x == (c.base_x_written ? c.base_x_after : c.base_x));
    OA_CHECK(samples.window.origin_z == (c.base_z_written ? c.base_z_after : c.base_z));
    OA_CHECK(words == expected);
}

} // namespace

int main() {
    for (const auto& c : class_passability_cases) {
        check(c, false);
        check(c, true);
    }
    return oa::test::check_exit_status();
}
