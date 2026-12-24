// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Saved features and their definition order.
#include "oa/kingdoms/sim/features/archive.hpp"
#include "oa/test/check.hpp"

#include "limits.hpp"

#include <array>
#include <cstring>
#include <memory>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::features;
using namespace oa::data::save_bank;

// Reference cases, generated: set swxpgxtyph, 14 cases. Do not edit by hand.
enum FeatureSaveBuffer : int8_t {
    feature_save_game,
    feature_save_file,
    feature_save_plots,
    feature_save_defs,
    feature_save_anim,
    feature_save_names
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FeatureSaveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FeatureSaveCase {
    const char* name{};
    FeatureSaveRef account{};
    FeatureSaveRef game_animations{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint32_t game_count{};
    FeatureSaveRef game_defs{};
    FeatureSaveRef game_plots{};
    uint16_t plots_cell0[3]{};
    uint16_t plots_cell1[3]{};
    uint16_t plots_cell2[3]{};
    uint16_t plots_cell3[3]{};
    uint8_t defs_first[5]{};
    uint32_t defs_flags{};
    uint8_t defs_second[5]{};
    uint32_t defs_other{};
    uint32_t defs_burn{};
    uint32_t defs_die{};
    uint8_t defs_suffix[123]{};
    uint8_t defs_caption{};
    uint16_t anim_frame{};
    uint32_t anim_sequence{};
    uint16_t anim_damage{};
    uint8_t anim_wait{};
    uint8_t anim_allow{};
    int32_t anim_pos[3]{};
    uint16_t anim_angles[3]{};
    uint16_t anim_amount{};
    FeatureSaveRef match{};
    /// Index into feature_save_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into feature_save_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FeatureSaveCase feature_save_cases[] = {
    {"all",
     {feature_save_file, 0},
     {feature_save_anim, 0},
     2u,
     2u,
     2u,
     {feature_save_defs, 0},
     {feature_save_plots, 0},
     {0u, 9266u, 32768u},
     {1u, 1u, 2048u},
     {0u, 0u, 2048u},
     {65534u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     257u,
     123u,
     83u,
     183u,
     0u,
     {345, -8, 77},
     {4u, 99u, 32768u},
     92u,
     {feature_save_game, 0},
     0,
     8,
     0,
     20},
    {"second sequence",
     {feature_save_file, 0},
     {feature_save_anim, 0},
     2u,
     2u,
     2u,
     {feature_save_defs, 0},
     {feature_save_plots, 0},
     {65535u, 0u, 0u},
     {0u, 0u, 2048u},
     {65535u, 0u, 0u},
     {0u, 9266u, 32768u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     257u,
     321u,
     83u,
     183u,
     0u,
     {345, -8, 77},
     {4u, 99u, 32768u},
     92u,
     {feature_save_game, 0},
     8,
     8,
     20,
     16},
    {"reclaiming",
     {feature_save_file, 0},
     {feature_save_anim, 0},
     2u,
     2u,
     2u,
     {feature_save_defs, 0},
     {feature_save_plots, 0},
     {0u, 9266u, 32768u},
     {65535u, 0u, 0u},
     {65535u, 0u, 0u},
     {0u, 0u, 2048u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     257u,
     456u,
     83u,
     169u,
     2u,
     {345, -8, 77},
     {4u, 99u, 32768u},
     92u,
     {feature_save_game, 0},
     16,
     8,
     36,
     16},
    {"no sequence",
     {feature_save_file, 0},
     {feature_save_anim, 0},
     2u,
     2u,
     2u,
     {feature_save_defs, 0},
     {feature_save_plots, 0},
     {65535u, 0u, 0u},
     {0u, 0u, 2048u},
     {65535u, 0u, 0u},
     {65535u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     257u,
     0u,
     83u,
     183u,
     0u,
     {345, -8, 77},
     {4u, 99u, 32768u},
     92u,
     {feature_save_game, 0},
     24,
     8,
     52,
     8},
    {"reserved",
     {feature_save_file, 0},
     {feature_save_anim, 0},
     2u,
     2u,
     2u,
     {feature_save_defs, 0},
     {feature_save_plots, 0},
     {65530u, 0u, 0u},
     {65534u, 0u, 0u},
     {65535u, 0u, 0u},
     {65535u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     257u,
     123u,
     83u,
     183u,
     0u,
     {345, -8, 77},
     {4u, 99u, 32768u},
     92u,
     {feature_save_game, 0},
     32,
     8,
     60,
     8},
    {"two pictures",
     {feature_save_file, 0},
     {feature_save_anim, 0},
     2u,
     2u,
     2u,
     {feature_save_defs, 0},
     {feature_save_plots, 0},
     {0u, 9266u, 32768u},
     {0u, 9266u, 32768u},
     {65535u, 0u, 0u},
     {65535u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     257u,
     123u,
     83u,
     183u,
     0u,
     {345, -8, 77},
     {4u, 99u, 32768u},
     92u,
     {feature_save_game, 0},
     40,
     8,
     68,
     16},
    {"timed pictures",
     {feature_save_file, 0},
     {feature_save_anim, 0},
     2u,
     2u,
     2u,
     {feature_save_defs, 0},
     {feature_save_plots, 0},
     {0u, 65293u, 1u},
     {1u, 1u, 2048u},
     {0u, 0u, 2049u},
     {65534u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     257u,
     123u,
     83u,
     183u,
     0u,
     {345, -8, 77},
     {4u, 99u, 32768u},
     92u,
     {feature_save_game, 0},
     48,
     8,
     84,
     20},
    {"top row and last column",
     {feature_save_file, 0},
     {feature_save_anim, 0},
     2u,
     2u,
     2u,
     {feature_save_defs, 0},
     {feature_save_plots, 0},
     {65530u, 0u, 0u},
     {0u, 259u, 16385u},
     {0u, 769u, 8192u},
     {0u, 33031u, 4096u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     257u,
     123u,
     83u,
     183u,
     0u,
     {345, -8, 77},
     {4u, 99u, 32768u},
     92u,
     {feature_save_game, 0},
     56,
     8,
     104,
     20},
    {"timer only",
     {feature_save_file, 0},
     {feature_save_anim, 0},
     2u,
     2u,
     2u,
     {feature_save_defs, 0},
     {feature_save_plots, 0},
     {0u, 9266u, 32768u},
     {65535u, 0u, 0u},
     {65535u, 0u, 0u},
     {0u, 0u, 2048u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     254u,
     456u,
     83u,
     15u,
     130u,
     {345, -8, 77},
     {4u, 99u, 32768u},
     92u,
     {feature_save_game, 0},
     64,
     8,
     124,
     16},
    {"no action",
     {feature_save_file, 0},
     {feature_save_anim, 0},
     2u,
     2u,
     2u,
     {feature_save_defs, 0},
     {feature_save_plots, 0},
     {65535u, 0u, 0u},
     {0u, 0u, 2048u},
     {65535u, 0u, 0u},
     {65535u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     257u,
     0u,
     83u,
     183u,
     1u,
     {345, -8, 77},
     {4u, 99u, 32768u},
     92u,
     {feature_save_game, 0},
     72,
     8,
     140,
     8},
    {"burn before death",
     {feature_save_file, 0},
     {feature_save_anim, 0},
     2u,
     2u,
     2u,
     {feature_save_defs, 0},
     {feature_save_plots, 0},
     {65535u, 0u, 0u},
     {0u, 0u, 2048u},
     {65535u, 0u, 0u},
     {0u, 9266u, 32768u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     123u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     257u,
     123u,
     83u,
     255u,
     0u,
     {345, -8, 77},
     {4u, 99u, 32768u},
     92u,
     {feature_save_game, 0},
     80,
     8,
     148,
     16},
    {"append to existing list",
     {feature_save_file, 0},
     {feature_save_anim, 0},
     2u,
     2u,
     2u,
     {feature_save_defs, 0},
     {feature_save_plots, 0},
     {0u, 9266u, 32768u},
     {0u, 9266u, 32768u},
     {65535u, 0u, 0u},
     {65535u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     257u,
     123u,
     83u,
     183u,
     0u,
     {345, -8, 77},
     {4u, 99u, 32768u},
     92u,
     {feature_save_game, 0},
     88,
     8,
     164,
     16},
    {"static timer and high byte",
     {feature_save_file, 0},
     {feature_save_anim, 0},
     2u,
     2u,
     2u,
     {feature_save_defs, 0},
     {feature_save_plots, 0},
     {0u, 65283u, 2047u},
     {0u, 9266u, 32768u},
     {65535u, 0u, 0u},
     {65535u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
      0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     257u,
     123u,
     83u,
     183u,
     0u,
     {345, -8, 77},
     {4u, 99u, 32768u},
     92u,
     {feature_save_game, 0},
     96,
     8,
     180,
     16},
    {"names at both lengths",
     {feature_save_file, 0},
     {feature_save_anim, 0},
     2u,
     2u,
     2u,
     {feature_save_defs, 0},
     {feature_save_plots, 0},
     {0u, 9266u, 32768u},
     {1u, 1u, 2048u},
     {0u, 0u, 2048u},
     {65534u, 0u, 0u},
     {65u, 0u, 66u, 67u, 68u},
     1u,
     {82u, 79u, 67u, 75u, 83u},
     2u,
     123u,
     321u,
     {65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 82u,
      83u, 84u, 85u, 86u, 87u, 88u, 89u, 90u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u,
      75u, 76u, 77u, 78u, 79u, 80u, 81u, 82u, 83u, 84u, 85u, 86u, 87u, 88u, 89u, 90u, 65u, 66u,
      67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 82u, 83u, 84u,
      85u, 86u, 87u, 88u, 89u, 90u, 65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u,
      77u, 78u, 79u, 80u, 81u, 82u, 83u, 84u, 85u, 86u, 87u, 88u, 89u, 90u, 65u, 66u, 67u, 68u,
      69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 82u, 83u},
     83u,
     257u,
     123u,
     83u,
     183u,
     0u,
     {345, -8, 77},
     {4u, 99u, 32768u},
     92u,
     {feature_save_game, 0},
     104,
     129,
     196,
     20},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FeatureSaveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FeatureSaveChange feature_save_changes[] = {
    {feature_save_names, 0, 0x54},   {feature_save_names, 1, 0x72},
    {feature_save_names, 2, 0x65},   {feature_save_names, 3, 0x65},
    {feature_save_names, 128, 0x52}, {feature_save_names, 129, 0x6f},
    {feature_save_names, 130, 0x63}, {feature_save_names, 131, 0x6b},
    {feature_save_names, 0, 0x54},   {feature_save_names, 1, 0x72},
    {feature_save_names, 2, 0x65},   {feature_save_names, 3, 0x65},
    {feature_save_names, 128, 0x52}, {feature_save_names, 129, 0x6f},
    {feature_save_names, 130, 0x63}, {feature_save_names, 131, 0x6b},
    {feature_save_names, 0, 0x54},   {feature_save_names, 1, 0x72},
    {feature_save_names, 2, 0x65},   {feature_save_names, 3, 0x65},
    {feature_save_names, 128, 0x52}, {feature_save_names, 129, 0x6f},
    {feature_save_names, 130, 0x63}, {feature_save_names, 131, 0x6b},
    {feature_save_names, 0, 0x54},   {feature_save_names, 1, 0x72},
    {feature_save_names, 2, 0x65},   {feature_save_names, 3, 0x65},
    {feature_save_names, 128, 0x52}, {feature_save_names, 129, 0x6f},
    {feature_save_names, 130, 0x63}, {feature_save_names, 131, 0x6b},
    {feature_save_names, 0, 0x54},   {feature_save_names, 1, 0x72},
    {feature_save_names, 2, 0x65},   {feature_save_names, 3, 0x65},
    {feature_save_names, 128, 0x52}, {feature_save_names, 129, 0x6f},
    {feature_save_names, 130, 0x63}, {feature_save_names, 131, 0x6b},
    {feature_save_names, 0, 0x54},   {feature_save_names, 1, 0x72},
    {feature_save_names, 2, 0x65},   {feature_save_names, 3, 0x65},
    {feature_save_names, 128, 0x52}, {feature_save_names, 129, 0x6f},
    {feature_save_names, 130, 0x63}, {feature_save_names, 131, 0x6b},
    {feature_save_names, 0, 0x54},   {feature_save_names, 1, 0x72},
    {feature_save_names, 2, 0x65},   {feature_save_names, 3, 0x65},
    {feature_save_names, 128, 0x52}, {feature_save_names, 129, 0x6f},
    {feature_save_names, 130, 0x63}, {feature_save_names, 131, 0x6b},
    {feature_save_names, 0, 0x54},   {feature_save_names, 1, 0x72},
    {feature_save_names, 2, 0x65},   {feature_save_names, 3, 0x65},
    {feature_save_names, 128, 0x52}, {feature_save_names, 129, 0x6f},
    {feature_save_names, 130, 0x63}, {feature_save_names, 131, 0x6b},
    {feature_save_names, 0, 0x54},   {feature_save_names, 1, 0x72},
    {feature_save_names, 2, 0x65},   {feature_save_names, 3, 0x65},
    {feature_save_names, 128, 0x52}, {feature_save_names, 129, 0x6f},
    {feature_save_names, 130, 0x63}, {feature_save_names, 131, 0x6b},
    {feature_save_names, 0, 0x54},   {feature_save_names, 1, 0x72},
    {feature_save_names, 2, 0x65},   {feature_save_names, 3, 0x65},
    {feature_save_names, 128, 0x52}, {feature_save_names, 129, 0x6f},
    {feature_save_names, 130, 0x63}, {feature_save_names, 131, 0x6b},
    {feature_save_names, 0, 0x54},   {feature_save_names, 1, 0x72},
    {feature_save_names, 2, 0x65},   {feature_save_names, 3, 0x65},
    {feature_save_names, 128, 0x52}, {feature_save_names, 129, 0x6f},
    {feature_save_names, 130, 0x63}, {feature_save_names, 131, 0x6b},
    {feature_save_names, 0, 0x54},   {feature_save_names, 1, 0x72},
    {feature_save_names, 2, 0x65},   {feature_save_names, 3, 0x65},
    {feature_save_names, 128, 0x52}, {feature_save_names, 129, 0x6f},
    {feature_save_names, 130, 0x63}, {feature_save_names, 131, 0x6b},
    {feature_save_names, 0, 0x54},   {feature_save_names, 1, 0x72},
    {feature_save_names, 2, 0x65},   {feature_save_names, 3, 0x65},
    {feature_save_names, 128, 0x52}, {feature_save_names, 129, 0x6f},
    {feature_save_names, 130, 0x63}, {feature_save_names, 131, 0x6b},
    {feature_save_names, 0, 0x41},   {feature_save_names, 128, 0x52},
    {feature_save_names, 129, 0x4f}, {feature_save_names, 130, 0x43},
    {feature_save_names, 131, 0x4b}, {feature_save_names, 132, 0x53},
    {feature_save_names, 133, 0x41}, {feature_save_names, 134, 0x42},
    {feature_save_names, 135, 0x43}, {feature_save_names, 136, 0x44},
    {feature_save_names, 137, 0x45}, {feature_save_names, 138, 0x46},
    {feature_save_names, 139, 0x47}, {feature_save_names, 140, 0x48},
    {feature_save_names, 141, 0x49}, {feature_save_names, 142, 0x4a},
    {feature_save_names, 143, 0x4b}, {feature_save_names, 144, 0x4c},
    {feature_save_names, 145, 0x4d}, {feature_save_names, 146, 0x4e},
    {feature_save_names, 147, 0x4f}, {feature_save_names, 148, 0x50},
    {feature_save_names, 149, 0x51}, {feature_save_names, 150, 0x52},
    {feature_save_names, 151, 0x53}, {feature_save_names, 152, 0x54},
    {feature_save_names, 153, 0x55}, {feature_save_names, 154, 0x56},
    {feature_save_names, 155, 0x57}, {feature_save_names, 156, 0x58},
    {feature_save_names, 157, 0x59}, {feature_save_names, 158, 0x5a},
    {feature_save_names, 159, 0x41}, {feature_save_names, 160, 0x42},
    {feature_save_names, 161, 0x43}, {feature_save_names, 162, 0x44},
    {feature_save_names, 163, 0x45}, {feature_save_names, 164, 0x46},
    {feature_save_names, 165, 0x47}, {feature_save_names, 166, 0x48},
    {feature_save_names, 167, 0x49}, {feature_save_names, 168, 0x4a},
    {feature_save_names, 169, 0x4b}, {feature_save_names, 170, 0x4c},
    {feature_save_names, 171, 0x4d}, {feature_save_names, 172, 0x4e},
    {feature_save_names, 173, 0x4f}, {feature_save_names, 174, 0x50},
    {feature_save_names, 175, 0x51}, {feature_save_names, 176, 0x52},
    {feature_save_names, 177, 0x53}, {feature_save_names, 178, 0x54},
    {feature_save_names, 179, 0x55}, {feature_save_names, 180, 0x56},
    {feature_save_names, 181, 0x57}, {feature_save_names, 182, 0x58},
    {feature_save_names, 183, 0x59}, {feature_save_names, 184, 0x5a},
    {feature_save_names, 185, 0x41}, {feature_save_names, 186, 0x42},
    {feature_save_names, 187, 0x43}, {feature_save_names, 188, 0x44},
    {feature_save_names, 189, 0x45}, {feature_save_names, 190, 0x46},
    {feature_save_names, 191, 0x47}, {feature_save_names, 192, 0x48},
    {feature_save_names, 193, 0x49}, {feature_save_names, 194, 0x4a},
    {feature_save_names, 195, 0x4b}, {feature_save_names, 196, 0x4c},
    {feature_save_names, 197, 0x4d}, {feature_save_names, 198, 0x4e},
    {feature_save_names, 199, 0x4f}, {feature_save_names, 200, 0x50},
    {feature_save_names, 201, 0x51}, {feature_save_names, 202, 0x52},
    {feature_save_names, 203, 0x53}, {feature_save_names, 204, 0x54},
    {feature_save_names, 205, 0x55}, {feature_save_names, 206, 0x56},
    {feature_save_names, 207, 0x57}, {feature_save_names, 208, 0x58},
    {feature_save_names, 209, 0x59}, {feature_save_names, 210, 0x5a},
    {feature_save_names, 211, 0x41}, {feature_save_names, 212, 0x42},
    {feature_save_names, 213, 0x43}, {feature_save_names, 214, 0x44},
    {feature_save_names, 215, 0x45}, {feature_save_names, 216, 0x46},
    {feature_save_names, 217, 0x47}, {feature_save_names, 218, 0x48},
    {feature_save_names, 219, 0x49}, {feature_save_names, 220, 0x4a},
    {feature_save_names, 221, 0x4b}, {feature_save_names, 222, 0x4c},
    {feature_save_names, 223, 0x4d}, {feature_save_names, 224, 0x4e},
    {feature_save_names, 225, 0x4f}, {feature_save_names, 226, 0x50},
    {feature_save_names, 227, 0x51}, {feature_save_names, 228, 0x52},
    {feature_save_names, 229, 0x53}, {feature_save_names, 230, 0x54},
    {feature_save_names, 231, 0x55}, {feature_save_names, 232, 0x56},
    {feature_save_names, 233, 0x57}, {feature_save_names, 234, 0x58},
    {feature_save_names, 235, 0x59}, {feature_save_names, 236, 0x5a},
    {feature_save_names, 237, 0x41}, {feature_save_names, 238, 0x42},
    {feature_save_names, 239, 0x43}, {feature_save_names, 240, 0x44},
    {feature_save_names, 241, 0x45}, {feature_save_names, 242, 0x46},
    {feature_save_names, 243, 0x47}, {feature_save_names, 244, 0x48},
    {feature_save_names, 245, 0x49}, {feature_save_names, 246, 0x4a},
    {feature_save_names, 247, 0x4b}, {feature_save_names, 248, 0x4c},
    {feature_save_names, 249, 0x4d}, {feature_save_names, 250, 0x4e},
    {feature_save_names, 251, 0x4f}, {feature_save_names, 252, 0x50},
    {feature_save_names, 253, 0x51}, {feature_save_names, 254, 0x52},
    {feature_save_names, 255, 0x53},
};

enum FeatureSaveCalled : uint8_t {
    feature_save_calls_open,
    feature_save_calls_select,
    feature_save_calls_length,
    feature_save_calls_seek,
    feature_save_calls_reserve,
    feature_save_calls_release,
    feature_save_calls_write,
    feature_save_calls_count
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FeatureSaveCall {
    FeatureSaveCalled called{};
    uint8_t argument_count{};
    FeatureSaveRef arguments[3]{};
    FeatureSaveRef result{};
};

inline constexpr FeatureSaveCall feature_save_calls[] = {
    {feature_save_calls_open, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_reserve, 1, {{-1, 256}}, {feature_save_names, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_write,
     3,
     {{feature_save_file, 0}, {feature_save_names, 0}, {-1, 256}},
     {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 26}}, {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 10}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {feature_save_calls_release, 1, {{feature_save_names, 0}}, {-1, 0}},
    {feature_save_calls_open, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_reserve, 1, {{-1, 256}}, {feature_save_names, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_write,
     3,
     {{feature_save_file, 0}, {feature_save_names, 0}, {-1, 256}},
     {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 10}}, {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {feature_save_calls_release, 1, {{feature_save_names, 0}}, {-1, 0}},
    {feature_save_calls_open, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_reserve, 1, {{-1, 256}}, {feature_save_names, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_write,
     3,
     {{feature_save_file, 0}, {feature_save_names, 0}, {-1, 256}},
     {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 10}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {feature_save_calls_release, 1, {{feature_save_names, 0}}, {-1, 0}},
    {feature_save_calls_open, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_reserve, 1, {{-1, 256}}, {feature_save_names, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_write,
     3,
     {{feature_save_file, 0}, {feature_save_names, 0}, {-1, 256}},
     {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_release, 1, {{feature_save_names, 0}}, {-1, 0}},
    {feature_save_calls_open, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_reserve, 1, {{-1, 256}}, {feature_save_names, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_write,
     3,
     {{feature_save_file, 0}, {feature_save_names, 0}, {-1, 256}},
     {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_release, 1, {{feature_save_names, 0}}, {-1, 0}},
    {feature_save_calls_open, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_reserve, 1, {{-1, 256}}, {feature_save_names, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_write,
     3,
     {{feature_save_file, 0}, {feature_save_names, 0}, {-1, 256}},
     {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_release, 1, {{feature_save_names, 0}}, {-1, 0}},
    {feature_save_calls_open, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_reserve, 1, {{-1, 256}}, {feature_save_names, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_write,
     3,
     {{feature_save_file, 0}, {feature_save_names, 0}, {-1, 256}},
     {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 26}}, {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 10}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {feature_save_calls_release, 1, {{feature_save_names, 0}}, {-1, 0}},
    {feature_save_calls_open, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_reserve, 1, {{-1, 256}}, {feature_save_names, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_write,
     3,
     {{feature_save_file, 0}, {feature_save_names, 0}, {-1, 256}},
     {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 3}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_release, 1, {{feature_save_names, 0}}, {-1, 0}},
    {feature_save_calls_open, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_reserve, 1, {{-1, 256}}, {feature_save_names, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_write,
     3,
     {{feature_save_file, 0}, {feature_save_names, 0}, {-1, 256}},
     {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 10}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {feature_save_calls_release, 1, {{feature_save_names, 0}}, {-1, 0}},
    {feature_save_calls_open, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_reserve, 1, {{-1, 256}}, {feature_save_names, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_write,
     3,
     {{feature_save_file, 0}, {feature_save_names, 0}, {-1, 256}},
     {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_release, 1, {{feature_save_names, 0}}, {-1, 0}},
    {feature_save_calls_open, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_reserve, 1, {{-1, 256}}, {feature_save_names, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_write,
     3,
     {{feature_save_file, 0}, {feature_save_names, 0}, {-1, 256}},
     {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 10}}, {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {feature_save_calls_release, 1, {{feature_save_names, 0}}, {-1, 0}},
    {feature_save_calls_open, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_reserve, 1, {{-1, 256}}, {feature_save_names, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_write,
     3,
     {{feature_save_file, 0}, {feature_save_names, 0}, {-1, 256}},
     {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 8}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 8}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 16}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 16}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_release, 1, {{feature_save_names, 0}}, {-1, 0}},
    {feature_save_calls_open, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_reserve, 1, {{-1, 256}}, {feature_save_names, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_write,
     3,
     {{feature_save_file, 0}, {feature_save_names, 0}, {-1, 256}},
     {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_release, 1, {{feature_save_names, 0}}, {-1, 0}},
    {feature_save_calls_open, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_reserve, 1, {{-1, 256}}, {feature_save_names, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_write,
     3,
     {{feature_save_file, 0}, {feature_save_names, 0}, {-1, 256}},
     {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 8}}, {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 26}}, {-1, 0}},
    {feature_save_calls_select, 2, {{feature_save_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_save_calls_length, 1, {{feature_save_file, 0}}, {-1, 0}},
    {feature_save_calls_seek, 2, {{feature_save_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_save_calls_write, 3, {{feature_save_file, 0}, {-2, 0}, {-1, 10}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {feature_save_calls_count, 3, {{feature_save_file, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {feature_save_calls_release, 1, {{feature_save_names, 0}}, {-1, 0}},
};

// End of reference cases swxpgxtyph.
// Reference cases, generated: set qmkzvxkgsg, 14 cases. Do not edit by hand.
enum FeatureLoadBuffer : int8_t {
    feature_load_game,
    feature_load_file,
    feature_load_plots,
    feature_load_defs,
    feature_load_anim,
    feature_load_names
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FeatureLoadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FeatureLoadCase {
    const char* name{};
    FeatureLoadRef account{};
    FeatureLoadRef game_animations{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint32_t game_count{};
    FeatureLoadRef game_defs{};
    FeatureLoadRef game_plots{};
    uint16_t plots_cell0[3]{};
    uint16_t plots_cell1[3]{};
    uint16_t plots_cell2[3]{};
    uint16_t plots_cell3[3]{};
    uint8_t defs_first[5]{};
    uint32_t defs_flags{};
    uint8_t defs_second[5]{};
    uint32_t defs_other{};
    uint32_t defs_burn{};
    uint32_t defs_die{};
    uint16_t anim_frame{};
    uint32_t anim_sequence{};
    uint16_t anim_damage{};
    uint8_t anim_wait{};
    uint8_t anim_allow{};
    int32_t anim_pos[3]{};
    uint16_t anim_angles[3]{};
    uint16_t anim_amount{};
    FeatureLoadRef match{};
    /// Index into feature_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into feature_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FeatureLoadCase feature_load_cases[] = {
    {"empty",
     {feature_load_file, 0},
     {feature_load_anim, 0},
     2u,
     2u,
     1u,
     {feature_load_defs, 0},
     {feature_load_plots, 0},
     {0u, 0u, 0u},
     {65535u, 0u, 0u},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {0, 0, 0},
     {0u, 0u, 0u},
     0u,
     {feature_load_game, 0},
     0,
     0,
     0,
     14},
    {"short normal",
     {feature_load_file, 0},
     {feature_load_anim, 0},
     2u,
     2u,
     1u,
     {feature_load_defs, 0},
     {feature_load_plots, 0},
     {0u, 0u, 0u},
     {65535u, 0u, 0u},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {0, 0, 0},
     {0u, 0u, 0u},
     0u,
     {feature_load_game, 0},
     0,
     0,
     14,
     16},
    {"normal",
     {feature_load_file, 0},
     {feature_load_anim, 0},
     2u,
     2u,
     1u,
     {feature_load_defs, 0},
     {feature_load_plots, 0},
     {0u, 0u, 0u},
     {65535u, 0u, 0u},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {0, 0, 0},
     {0u, 0u, 0u},
     0u,
     {feature_load_game, 0},
     0,
     1,
     30,
     17},
    {"animated",
     {feature_load_file, 0},
     {feature_load_anim, 0},
     2u,
     2u,
     1u,
     {feature_load_defs, 0},
     {feature_load_plots, 0},
     {0u, 0u, 0u},
     {65535u, 0u, 0u},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {0, 0, 0},
     {0u, 0u, 0u},
     0u,
     {feature_load_game, 0},
     1,
     3,
     47,
     18},
    {"dying",
     {feature_load_file, 0},
     {feature_load_anim, 0},
     2u,
     2u,
     1u,
     {feature_load_defs, 0},
     {feature_load_plots, 0},
     {0u, 0u, 0u},
     {65535u, 0u, 0u},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {0, 0, 0},
     {0u, 0u, 0u},
     0u,
     {feature_load_game, 0},
     4,
     3,
     65,
     18},
    {"reclaimed",
     {feature_load_file, 0},
     {feature_load_anim, 0},
     2u,
     2u,
     1u,
     {feature_load_defs, 0},
     {feature_load_plots, 0},
     {0u, 0u, 0u},
     {65535u, 0u, 0u},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {0, 0, 0},
     {0u, 0u, 0u},
     0u,
     {feature_load_game, 0},
     7,
     3,
     83,
     18},
    {"model",
     {feature_load_file, 0},
     {feature_load_anim, 0},
     2u,
     2u,
     1u,
     {feature_load_defs, 0},
     {feature_load_plots, 0},
     {0u, 0u, 0u},
     {65535u, 0u, 0u},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     2u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {0, 0, 0},
     {0u, 0u, 0u},
     0u,
     {feature_load_game, 0},
     10,
     1,
     101,
     17},
    {"unchanged",
     {feature_load_file, 0},
     {feature_load_anim, 0},
     2u,
     2u,
     2u,
     {feature_load_defs, 0},
     {feature_load_plots, 0},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {0, 0, 0},
     {0u, 0u, 0u},
     0u,
     {feature_load_game, 0},
     11,
     2,
     118,
     18},
    {"reordered",
     {feature_load_file, 0},
     {feature_load_anim, 0},
     2u,
     2u,
     2u,
     {feature_load_defs, 0},
     {feature_load_plots, 0},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {0, 0, 0},
     {0u, 0u, 0u},
     0u,
     {feature_load_game, 0},
     13,
     5,
     136,
     18},
    {"missing",
     {feature_load_file, 0},
     {feature_load_anim, 0},
     2u,
     2u,
     2u,
     {feature_load_defs, 0},
     {feature_load_plots, 0},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {0, 0, 0},
     {0u, 0u, 0u},
     0u,
     {feature_load_game, 0},
     18,
     5,
     154,
     19},
    {"high damage",
     {feature_load_file, 0},
     {feature_load_anim, 0},
     2u,
     2u,
     1u,
     {feature_load_defs, 0},
     {feature_load_plots, 0},
     {0u, 0u, 0u},
     {65535u, 0u, 0u},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {0, 0, 0},
     {0u, 0u, 0u},
     0u,
     {feature_load_game, 0},
     23,
     2,
     173,
     17},
    {"duplicate definition",
     {feature_load_file, 0},
     {feature_load_anim, 0},
     2u,
     2u,
     2u,
     {feature_load_defs, 0},
     {feature_load_plots, 0},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {84u, 82u, 69u, 69u, 0u},
     2u,
     123u,
     321u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {0, 0, 0},
     {0u, 0u, 0u},
     0u,
     {feature_load_game, 0},
     25,
     5,
     190,
     18},
    {"inactive name",
     {feature_load_file, 0},
     {feature_load_anim, 0},
     2u,
     2u,
     1u,
     {feature_load_defs, 0},
     {feature_load_plots, 0},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {83u, 116u, 111u, 110u, 101u},
     2u,
     123u,
     321u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {0, 0, 0},
     {0u, 0u, 0u},
     0u,
     {feature_load_game, 0},
     30,
     7,
     208,
     19},
    {"absent list counts",
     {feature_load_file, 0},
     {feature_load_anim, 0},
     2u,
     2u,
     1u,
     {feature_load_defs, 0},
     {feature_load_plots, 0},
     {0u, 0u, 0u},
     {65535u, 0u, 0u},
     {0u, 0u, 0u},
     {0u, 0u, 0u},
     {84u, 114u, 101u, 101u, 0u},
     1u,
     {82u, 111u, 99u, 107u, 0u},
     2u,
     123u,
     321u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {0, 0, 0},
     {0u, 0u, 0u},
     0u,
     {feature_load_game, 0},
     37,
     0,
     227,
     14},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FeatureLoadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FeatureLoadChange feature_load_changes[] = {
    {feature_load_plots, 24, 0x36},  {feature_load_anim, 4, 0x47},
    {feature_load_anim, 38, 0x36},   {feature_load_anim, 68, 0x90},
    {feature_load_anim, 4, 0x47},    {feature_load_anim, 38, 0x36},
    {feature_load_anim, 68, 0x90},   {feature_load_anim, 4, 0x47},
    {feature_load_anim, 38, 0x36},   {feature_load_anim, 68, 0x90},
    {feature_load_anim, 38, 0x36},   {feature_load_names, 2, 0x45},
    {feature_load_names, 3, 0x45},   {feature_load_names, 0, 0x01},
    {feature_load_names, 128, 0x74}, {feature_load_names, 129, 0x72},
    {feature_load_names, 130, 0x65}, {feature_load_names, 131, 0x65},
    {feature_load_names, 0, 0xff},   {feature_load_names, 1, 0xff},
    {feature_load_names, 2, 0x6f},   {feature_load_names, 3, 0x6e},
    {feature_load_names, 4, 0x65},   {feature_load_plots, 24, 0x36},
    {feature_load_plots, 25, 0xe5},  {feature_load_names, 2, 0x01},
    {feature_load_names, 128, 0x74}, {feature_load_names, 129, 0x72},
    {feature_load_names, 130, 0x65}, {feature_load_names, 131, 0x65},
    {feature_load_names, 2, 0xff},   {feature_load_names, 3, 0xff},
    {feature_load_names, 128, 0x53}, {feature_load_names, 129, 0x74},
    {feature_load_names, 130, 0x6f}, {feature_load_names, 131, 0x6e},
    {feature_load_names, 132, 0x65},
};

enum FeatureLoadCalled : uint8_t {
    feature_load_calls_open,
    feature_load_calls_select,
    feature_load_calls_length,
    feature_load_calls_seek,
    feature_load_calls_reserve,
    feature_load_calls_release,
    feature_load_calls_catalog,
    feature_load_calls_link,
    feature_load_calls_close,
    feature_load_calls_count,
    feature_load_calls_read,
    feature_load_calls_place,
    feature_load_calls_burn,
    feature_load_calls_apply,
    feature_load_calls_ensure
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FeatureLoadCall {
    FeatureLoadCalled called{};
    uint8_t argument_count{};
    FeatureLoadRef arguments[5]{};
    FeatureLoadRef result{};
};

inline constexpr FeatureLoadCall feature_load_calls[] = {
    {feature_load_calls_open, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_catalog, 0, {}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_reserve, 1, {{-1, 2}}, {feature_load_names, 0}},
    {feature_load_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {feature_load_calls_link, 0, {}, {-1, 0}},
    {feature_load_calls_close, 0, {}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_release, 1, {{feature_load_names, 0}}, {-1, 0}},
    {feature_load_calls_open, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_catalog, 0, {}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_reserve, 1, {{-1, 2}}, {feature_load_names, 0}},
    {feature_load_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {feature_load_calls_link, 0, {}, {-1, 0}},
    {feature_load_calls_close, 0, {}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_seek, 2, {{feature_load_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_read, 3, {{feature_load_file, 0}, {-2, 0}, {-1, 8}}, {-1, 7}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_release, 1, {{feature_load_names, 0}}, {-1, 0}},
    {feature_load_calls_open, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_catalog, 0, {}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_reserve, 1, {{-1, 2}}, {feature_load_names, 0}},
    {feature_load_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {feature_load_calls_link, 0, {}, {-1, 0}},
    {feature_load_calls_close, 0, {}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_seek, 2, {{feature_load_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_read, 3, {{feature_load_file, 0}, {-2, 0}, {-1, 8}}, {-1, 8}},
    {feature_load_calls_place,
     5,
     {{feature_load_plots, 14}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 10}},
     {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_release, 1, {{feature_load_names, 0}}, {-1, 0}},
    {feature_load_calls_open, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_catalog, 0, {}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_reserve, 1, {{-1, 2}}, {feature_load_names, 0}},
    {feature_load_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {feature_load_calls_link, 0, {}, {-1, 0}},
    {feature_load_calls_close, 0, {}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_seek, 2, {{feature_load_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_read, 3, {{feature_load_file, 0}, {-2, 0}, {-1, 10}}, {-1, 10}},
    {feature_load_calls_place,
     5,
     {{feature_load_plots, 14}, {feature_load_game, 61440}, {-1, 0}, {-1, 0}, {-1, 10}},
     {-1, 0}},
    {feature_load_calls_burn, 3, {{-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_release, 1, {{feature_load_names, 0}}, {-1, 0}},
    {feature_load_calls_open, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_catalog, 0, {}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_reserve, 1, {{-1, 2}}, {feature_load_names, 0}},
    {feature_load_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {feature_load_calls_link, 0, {}, {-1, 0}},
    {feature_load_calls_close, 0, {}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_seek, 2, {{feature_load_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_read, 3, {{feature_load_file, 0}, {-2, 0}, {-1, 10}}, {-1, 10}},
    {feature_load_calls_place,
     5,
     {{feature_load_plots, 14}, {feature_load_game, 61440}, {-1, 0}, {-1, 0}, {-1, 10}},
     {-1, 0}},
    {feature_load_calls_apply, 3, {{-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_release, 1, {{feature_load_names, 0}}, {-1, 0}},
    {feature_load_calls_open, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_catalog, 0, {}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_reserve, 1, {{-1, 2}}, {feature_load_names, 0}},
    {feature_load_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {feature_load_calls_link, 0, {}, {-1, 0}},
    {feature_load_calls_close, 0, {}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_seek, 2, {{feature_load_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_read, 3, {{feature_load_file, 0}, {-2, 0}, {-1, 10}}, {-1, 10}},
    {feature_load_calls_place,
     5,
     {{feature_load_plots, 14}, {feature_load_game, 61440}, {-1, 0}, {-1, 0}, {-1, 10}},
     {-1, 0}},
    {feature_load_calls_apply, 3, {{-1, 1}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_release, 1, {{feature_load_names, 0}}, {-1, 0}},
    {feature_load_calls_open, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_catalog, 0, {}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_reserve, 1, {{-1, 2}}, {feature_load_names, 0}},
    {feature_load_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {feature_load_calls_link, 0, {}, {-1, 0}},
    {feature_load_calls_close, 0, {}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_seek, 2, {{feature_load_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_read, 3, {{feature_load_file, 0}, {-2, 0}, {-1, 26}}, {-1, 26}},
    {feature_load_calls_place,
     5,
     {{feature_load_plots, 14}, {-2, 0}, {-2, 0}, {-2, 0}, {-1, 10}},
     {-1, 0}},
    {feature_load_calls_release, 1, {{feature_load_names, 0}}, {-1, 0}},
    {feature_load_calls_open, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_catalog, 0, {}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_length, 1, {{feature_load_file, 0}}, {-1, 128}},
    {feature_load_calls_reserve, 1, {{-1, 2}}, {feature_load_names, 0}},
    {feature_load_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {feature_load_calls_reserve, 1, {{-1, 128}}, {feature_load_names, 0}},
    {feature_load_calls_read,
     3,
     {{feature_load_file, 0}, {feature_load_names, 0}, {-1, 128}},
     {-1, 128}},
    {feature_load_calls_release, 1, {{feature_load_names, 0}}, {-1, 0}},
    {feature_load_calls_link, 0, {}, {-1, 0}},
    {feature_load_calls_close, 0, {}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_release, 1, {{feature_load_names, 0}}, {-1, 0}},
    {feature_load_calls_open, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_catalog, 0, {}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_length, 1, {{feature_load_file, 0}}, {-1, 256}},
    {feature_load_calls_reserve, 1, {{-1, 4}}, {feature_load_names, 0}},
    {feature_load_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {feature_load_calls_reserve, 1, {{-1, 256}}, {feature_load_names, 0}},
    {feature_load_calls_read,
     3,
     {{feature_load_file, 0}, {feature_load_names, 0}, {-1, 256}},
     {-1, 256}},
    {feature_load_calls_release, 1, {{feature_load_names, 0}}, {-1, 0}},
    {feature_load_calls_link, 0, {}, {-1, 0}},
    {feature_load_calls_close, 0, {}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_release, 1, {{feature_load_names, 0}}, {-1, 0}},
    {feature_load_calls_open, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_catalog, 0, {}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_length, 1, {{feature_load_file, 0}}, {-1, 128}},
    {feature_load_calls_reserve, 1, {{-1, 2}}, {feature_load_names, 0}},
    {feature_load_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {feature_load_calls_reserve, 1, {{-1, 128}}, {feature_load_names, 0}},
    {feature_load_calls_read,
     3,
     {{feature_load_file, 0}, {feature_load_names, 0}, {-1, 128}},
     {-1, 128}},
    {feature_load_calls_ensure, 1, {{feature_load_names, 0}}, {-1, 65535}},
    {feature_load_calls_release, 1, {{feature_load_names, 0}}, {-1, 0}},
    {feature_load_calls_link, 0, {}, {-1, 0}},
    {feature_load_calls_close, 0, {}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_release, 1, {{feature_load_names, 0}}, {-1, 0}},
    {feature_load_calls_open, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_catalog, 0, {}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_reserve, 1, {{-1, 2}}, {feature_load_names, 0}},
    {feature_load_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {feature_load_calls_link, 0, {}, {-1, 0}},
    {feature_load_calls_close, 0, {}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 1}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_seek, 2, {{feature_load_file, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_read, 3, {{feature_load_file, 0}, {-2, 0}, {-1, 8}}, {-1, 8}},
    {feature_load_calls_place,
     5,
     {{feature_load_plots, 14}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 10}},
     {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_release, 1, {{feature_load_names, 0}}, {-1, 0}},
    {feature_load_calls_open, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_catalog, 0, {}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_length, 1, {{feature_load_file, 0}}, {-1, 256}},
    {feature_load_calls_reserve, 1, {{-1, 4}}, {feature_load_names, 0}},
    {feature_load_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {feature_load_calls_reserve, 1, {{-1, 256}}, {feature_load_names, 0}},
    {feature_load_calls_read,
     3,
     {{feature_load_file, 0}, {feature_load_names, 0}, {-1, 256}},
     {-1, 256}},
    {feature_load_calls_release, 1, {{feature_load_names, 0}}, {-1, 0}},
    {feature_load_calls_link, 0, {}, {-1, 0}},
    {feature_load_calls_close, 0, {}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_release, 1, {{feature_load_names, 0}}, {-1, 0}},
    {feature_load_calls_open, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_catalog, 0, {}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_length, 1, {{feature_load_file, 0}}, {-1, 256}},
    {feature_load_calls_reserve, 1, {{-1, 4}}, {feature_load_names, 0}},
    {feature_load_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {feature_load_calls_reserve, 1, {{-1, 256}}, {feature_load_names, 0}},
    {feature_load_calls_read,
     3,
     {{feature_load_file, 0}, {feature_load_names, 0}, {-1, 256}},
     {-1, 256}},
    {feature_load_calls_ensure, 1, {{feature_load_names, 128}}, {-1, 65535}},
    {feature_load_calls_release, 1, {{feature_load_names, 0}}, {-1, 0}},
    {feature_load_calls_link, 0, {}, {-1, 0}},
    {feature_load_calls_close, 0, {}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 1}},
    {feature_load_calls_release, 1, {{feature_load_names, 0}}, {-1, 0}},
    {feature_load_calls_open, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_catalog, 0, {}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_reserve, 1, {{-1, 2}}, {feature_load_names, 0}},
    {feature_load_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {feature_load_calls_link, 0, {}, {-1, 0}},
    {feature_load_calls_close, 0, {}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_count, 3, {{feature_load_file, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {feature_load_calls_select, 2, {{feature_load_file, 0}, {-3, 0}}, {-1, 0}},
    {feature_load_calls_release, 1, {{feature_load_names, 0}}, {-1, 0}},
};
// End of reference cases qmkzvxkgsg.
/// Contents of the list writes, in call order.
constexpr uint8_t writes[][26] = {
    {0, 0, 0, 0, 0, 0, 50, 36},
    {1, 0, 0, 0, 1, 0, 92, 0, 89, 1, 0, 0, 248, 255, 255, 255, 77, 0, 0, 0, 4, 0, 99, 0, 0, 128},
    {0, 0, 1, 0, 0, 0, 83, 0, 1, 176},
    {1, 0, 0, 0, 0, 0, 83, 0, 1, 177},
    {1, 0, 1, 0, 0, 0, 50, 36},
    {0, 0, 0, 0, 0, 0, 50, 36},
    {1, 0, 1, 0, 0, 0, 83, 0, 1, 162},
    {0, 0, 0, 0, 0, 0, 50, 36},
    {1, 0, 0, 0, 0, 0, 50, 36},
    {0, 0, 0, 0, 0, 0, 13, 255},
    {1, 0, 0, 0, 1, 0, 92, 0, 89, 1, 0, 0, 248, 255, 255, 255, 77, 0, 0, 0, 4, 0, 99, 0, 0, 128},
    {0, 0, 1, 0, 0, 0, 83, 0, 1, 176},
    {1, 0, 0, 0, 0, 0, 3, 1},
    {0, 0, 1, 0, 0, 0, 1, 3},
    {1, 0, 1, 0, 0, 0, 7, 129},
    {0, 0, 0, 0, 0, 0, 50, 36},
    {1, 0, 1, 0, 0, 0, 83, 0, 254, 2},
    {1, 0, 0, 0, 0, 0, 83, 0, 1, 240},
    {1, 0, 1, 0, 0, 0, 50, 36},
    {0, 0, 0, 0, 0, 0, 50, 36},
    {1, 0, 0, 0, 0, 0, 50, 36},
    {0, 0, 0, 0, 0, 0, 3, 255},
    {1, 0, 0, 0, 0, 0, 50, 36},
    {0, 0, 0, 0, 0, 0, 50, 36},
    {1, 0, 0, 0, 1, 0, 92, 0, 89, 1, 0, 0, 248, 255, 255, 255, 77, 0, 0, 0, 4, 0, 99, 0, 0, 128},
    {0, 0, 1, 0, 0, 0, 83, 0, 1, 176},
};
constexpr const char* keys[] = {
    "Number of Normal Features", "Number of 3D Features", "Number of Animating Features"
};
constexpr const char* lists[] = {"Normal Features", "3D Features", "Animating Features"};

struct Match {
    KingdomsGame game{};
    KingdomsFeature defs[3]{};
    FeatureAnimation anims[2]{};
    map::MapPlot plots[4]{};
    FeatureObjects objects{game, plots, defs, anims};
    Bank bank{};
    SavedFeatureName names[3]{};
    bool catalog{};
    bool linked{};
    bool loaded{};
    bool placed{};
    oa_ref32 sequence{};
    oa::formats::gaf::Sequence frames{};
    uint8_t action{};

    template <class Case>
    explicit Match(const Case& c) {
        OA_CHECK(bank_reset(&bank));
        game.map_tiles_x = static_cast<int32_t>(c.game_width);
        game.map_tiles_y = static_cast<int32_t>(c.game_height);
        game.feature_def_count = static_cast<int32_t>(c.game_count);
        game.feature_index = -1;
        game.feature_slot = -1;
        std::memcpy(defs[0].name, c.defs_first, 5);
        std::memcpy(defs[1].name, c.defs_second, 5);
        if constexpr (requires { c.defs_suffix; }) {
            std::memcpy(defs[1].name + 5, c.defs_suffix, 123);
            defs[1].description[0] = static_cast<char>(c.defs_caption);
        }
        defs[0].flags = c.defs_flags;
        defs[1].flags = c.defs_other;
        defs[0].seq_name_burn = c.defs_burn;
        defs[0].seq_name_die = c.defs_die;
        size_t i{};
        for (auto* row : {c.plots_cell0, c.plots_cell1, c.plots_cell2, c.plots_cell3}) {
            auto& plot = plots[i++];
            plot.feature = row[0];
            plot.back_z = static_cast<uint8_t>(row[1]);
            plot.back_x = static_cast<uint8_t>(row[1] >> 8);
            plot.marks = row[2];
        }
        auto& a = anims[0];
        a.next = a.prev = -1;
        a.model = c.anim_frame;
        a.pos_y = static_cast<int32_t>(c.anim_sequence);
        a.damage = c.anim_damage;
        a.burn_timer = c.anim_wait;
        a.allow = c.anim_allow;
        auto& b = anims[1];
        b.pos_x = c.anim_pos[0];
        b.pos_y = c.anim_pos[1];
        b.pos_z = c.anim_pos[2];
        b.angle_xy = static_cast<int16_t>(c.anim_angles[0]);
        b.angle_xz = static_cast<int16_t>(c.anim_angles[1]);
        b.angle_yz = static_cast<int16_t>(c.anim_angles[2]);
        b.damage = c.anim_amount;
    }

    ~Match() { bank_destroy(&bank); }

    static Match& self(void* p) { return *static_cast<Match*>(p); }

    static void open(void* p) { self(p).catalog = true; }

    static void close(void* p) {
        OA_CHECK(self(p).linked);
        self(p).catalog = false;
    }

    static oa_ref32 select(void* p, const KingdomsFeature&) {
        OA_CHECK(self(p).catalog);
        self(p).linked = true;
        return 1;
    }

    static int32_t read(void*, oa_ref32, std::span<char> text, const char*, const char*) {
        text[0] = 0;
        return 0;
    }

    static uint16_t load(void* p, const char* name) {
        OA_CHECK(self(p).catalog && !self(p).linked);
        OA_CHECK(std::string_view(name) == "Stone");
        self(p).loaded = true;
        return 65535;
    }

    static void stamp(void* p, uint32_t cell, uint32_t) {
        OA_CHECK(!self(p).catalog && self(p).linked && cell == 1);
        self(p).placed = true;
    }

    static oa_ref32 create(void*, oa_ref32, oa_ref32) { return 1; }

    static void bounds(void*, oa_ref32, const FeatureBounds&) {}

    static const oa::formats::gaf::Sequence* resolve(void* p, oa_ref32 sequence) {
        self(p).sequence = sequence;
        self(p).frames.frames.resize(1);
        return &self(p).frames;
    }

    static void announce(void* p, uint32_t, const FeatureEvent& event) {
        OA_CHECK(event.x == 1 && event.y == 0);
        self(p).action = event.action;
    }
};

void save() {
    size_t write{};
    for (const auto& c : feature_save_cases) {
        Match m{c};
        int32_t offsets[3]{};
        if (std::string_view(c.name) == "append to existing list") {
            bank_open_account(&m.bank, "Features");
            bank_open_blob_name(&m.bank, lists[0]);
            const uint8_t prefix[8] = {1, 0, 0, 0, 0, 0, 31, 0};
            bank_blob_write(&m.bank, prefix, 8);
            bank_blob_seek(&m.bank, 0);
            offsets[0] = 8;
        }
        // A full last name ends exactly where the spare entry begins.
        std::memset(m.names[2].text, 0x5a, 128);
        const auto spare = m.names[2];
        m.objects.definitions = m.objects.definitions.first(2);
        net_list_feature_types(m.bank, m.objects, std::span{m.names}.first(2));
        OA_CHECK(std::memcmp(&m.names[2], &spare, 128) == 0);
        OA_CHECK(bank_open_account(&m.bank, "Features"));
        OA_CHECK(bank_open_blob_name(&m.bank, "Feature Type Names"));
        bank_blob_seek(&m.bank, 0);
        uint8_t names[256]{};
        uint8_t expected[256]{};
        for (const auto& d :
             std::span{feature_save_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(d.buffer == feature_save_names);
            expected[d.offset] = d.value;
        }
        OA_CHECK(bank_blob_read(&m.bank, names, 256) == 256);
        OA_CHECK(std::memcmp(expected, names, 256) == 0);
        size_t key{};
        for (const auto& call : std::span{feature_save_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == feature_save_calls_count) {
                OA_CHECK(bank_get_int(&m.bank, keys[key], -1) == call.arguments[2].offset);
                ++key;
            }
            if (call.called != feature_save_calls_write ||
                call.arguments[1].buffer == feature_save_names)
                continue;
            const auto n = static_cast<uint32_t>(call.arguments[2].offset);
            const size_t index = n == 8 ? 0 : n == 26 ? 1 : 2;
            OA_CHECK(bank_open_blob_name(&m.bank, lists[index]));
            bank_blob_seek(&m.bank, offsets[index]);
            uint8_t data[26]{};
            OA_CHECK(bank_blob_read(&m.bank, data, n) == n);
            OA_CHECK(std::memcmp(writes[write++], data, n) == 0);
            offsets[index] += static_cast<int32_t>(n);
        }
        OA_CHECK(key == 3);
        for (size_t i = 0; i < 3; ++i) {
            bank_open_blob_name(&m.bank, lists[i]);
            OA_CHECK(bank_blob_size(&m.bank) == offsets[i]);
        }
    }
    OA_CHECK(write == std::size(writes));
}

void load() {
    for (const auto& c : feature_load_cases) {
        Match m{c};
        bank_open_account(&m.bank, "Features");
        const std::string_view name{c.name};
        const size_t order[] = {0, 2, 1};
        size_t section{};
        bool placed{};
        bool ensured{};
        const FeatureLoadCall* action{};
        for (const auto& call : std::span{feature_load_calls}.subspan(c.first_call, c.call_count)) {
            if (call.called == feature_load_calls_count) {
                if (name != "absent list counts")
                    bank_set_int(
                        &m.bank, keys[order[section]], static_cast<int32_t>(call.result.offset)
                    );
                else
                    OA_CHECK(call.result.offset == 0 && call.arguments[2].offset == 0);
                ++section;
            } else if (call.called == feature_load_calls_read) {
                const auto n = static_cast<uint32_t>(call.result.offset);
                if (!section) {
                    char strings[256]{};
                    if (name == "inactive name") {
                        std::memcpy(strings, "tree", 4);
                        std::memcpy(strings + 128, "Stone", 5);
                    } else if (name == "duplicate definition") {
                        std::memcpy(strings, "tree", 4);
                        std::memcpy(strings + 128, "tree", 4);
                    } else if (name == "reordered") {
                        std::memcpy(strings, "rock", 4);
                        std::memcpy(strings + 128, "tree", 4);
                    } else if (name == "missing") {
                        std::memcpy(strings, "Stone", 5);
                    } else {
                        std::memcpy(strings, "TREE", 4);
                    }
                    bank_open_blob_name(&m.bank, "Feature Type Names");
                    OA_CHECK(bank_blob_write(&m.bank, strings, n) == n);
                    bank_blob_seek(&m.bank, 0);
                } else {
                    uint8_t record[26] = {1, 0, 0, 0,  0, 0, 54, 0,  11, 0, 0, 0, 22,
                                          0, 0, 0, 33, 0, 0, 0,  12, 0,  4, 0, 5, 0};
                    if (name == "high damage")
                        record[7] = 229;
                    if (section == 2) {
                        record[8] = 71;
                        record[9] = name == "animated" ? 144 : name == "dying" ? 145 : 146;
                    }
                    bank_open_blob_name(&m.bank, lists[order[section - 1]]);
                    OA_CHECK(bank_blob_write(&m.bank, record, n) == n);
                }
            } else if (call.called == feature_load_calls_place) {
                placed = true;
                OA_CHECK(call.arguments[0].offset == 14 && call.arguments[4].offset == 10);
            } else if (call.called == feature_load_calls_apply) {
                action = &call;
            } else if (call.called == feature_load_calls_ensure) {
                ensured = true;
            }
        }
        uint16_t pending[2]{}, indices[2]{};
        uint8_t progress{};
        uint32_t random{};
        FeatureTable table{m.game, m.defs, &m, m.load};
        FeatureEvents events{m.objects, random, 0, &m};
        events.sequence = m.resolve;
        events.broadcast = m.announce;
        m.objects.hooks = {&m, m.stamp, m.create, m.bounds};
        FeatureRestore restore{
            table, progress, m.names, indices, pending, {&m, m.select, m.read}, m.open, m.close
        };
        if (name == "absent list counts") {
            // A stale list can outlive the count that made it visible.
            const SavedFeature unused{1, 0, 0, 54};
            bank_open_blob_name(&m.bank, "Normal Features");
            bank_blob_write(&m.bank, &unused, 8);
            bank_blob_seek(&m.bank, 0);
        }
        bank_open_account(&m.bank, "Other");
        m.objects.definitions = {};
        net_describe_feature_counts(m.bank, events, restore);
        OA_CHECK(m.objects.definitions.data() == m.defs);
        OA_CHECK(m.placed == placed && m.loaded == ensured && !m.catalog && m.linked);
        if (placed)
            OA_CHECK(m.plots[1].metal == 10 && m.plots[1].feature == 0);
        const auto& a = m.anims[0];
        if (action) {
            OA_CHECK(
                a.cell_x == action->arguments[0].offset && a.cell_z == action->arguments[1].offset
            );
            OA_CHECK(
                (a.allow & 2) != 0 ? action->arguments[2].offset == 1
                                   : action->arguments[2].offset == 0
            );
        }
        if (name == "model") {
            OA_CHECK(a.pos_x == 11 && a.pos_y == 22 && a.pos_z == 33);
            OA_CHECK(a.angle_xy == 12 && a.angle_xz == 4 && a.angle_yz == 5);
        }
        if (name == "reclaimed")
            OA_CHECK((a.allow & 2) == 2);
        if (name == "animated")
            OA_CHECK(m.action == 2 && m.sequence == 123);
        if (name == "dying")
            OA_CHECK(m.action == 0 && m.sequence == 321);
        // Both temporary arrays share a buffer in these cases. Only the
        // first word per saved name belongs to the final index list.
        const size_t index_bytes =
            name == "reordered" || name == "duplicate definition" || name == "inactive name" ? 4
                                                                                             : 2;
        for (const auto& d :
             std::span{feature_load_changes}.subspan(c.first_change, c.change_count)) {
            const auto bytes =
                d.buffer == feature_load_anim    ? std::as_bytes(std::span{m.anims}).data()
                : d.buffer == feature_load_plots ? std::as_bytes(std::span{m.plots}).data()
                : d.offset < index_bytes         ? std::as_bytes(std::span{indices}).data()
                                                 : std::as_bytes(std::span{m.names}).data();
            OA_CHECK(std::to_integer<uint8_t>(bytes[d.offset]) == d.value);
        }
    }
}

/// Every index below the missing word is usable. Repeating a saved
/// name uses the same loaded definition even in the last available slot.
void check_full_index_list() {
    Match m{feature_load_cases[0]};
    constexpr size_t count = 65535;
    auto names = std::make_unique<SavedFeatureName[]>(count);
    auto indices = std::make_unique<uint16_t[]>(count);
    for (size_t i = 0; i < count; ++i)
        std::memcpy(names[i].text, "TREE", 4);
    indices[count - 1] = 65535;
    bank_open_account(&m.bank, "Features");
    bank_open_blob_name(&m.bank, "Feature Type Names");
    constexpr uint32_t bytes = 128 * 65535;
    OA_CHECK(bank_blob_write(&m.bank, names.get(), bytes) == bytes);
    bank_blob_seek(&m.bank, 0);
    uint32_t random{};
    uint16_t pending[2]{};
    uint8_t progress{};
    FeatureEvents events{m.objects, random};
    FeatureTable table{m.game, m.defs, &m, m.load};
    FeatureRestore restore{
        table,
        progress,
        {names.get(), count},
        {indices.get(), count},
        pending,
        {&m, m.select, m.read},
        m.open,
        m.close
    };
    net_describe_feature_counts(m.bank, events, restore);
    OA_CHECK(indices[count - 1] == 0 && m.linked && !m.loaded);
}

/// A saved battle fits when its lists do: the names, the definitions its
/// features point at, and the moving features of both kinds together.
void check_fit() {
    Bank bank{};
    OA_CHECK(bank_reset(&bank));
    OA_CHECK(saved_features_fit(bank));
    const auto put = [&](const char* list, const char* count, const auto& rows) {
        bank_open_account(&bank, "Features");
        bank_set_int(&bank, count, static_cast<int32_t>(rows.size()));
        bank_open_blob_name(&bank, list);
        bank_blob_seek(&bank, 0);
        const auto bytes = static_cast<uint32_t>(rows.size() * sizeof rows[0]);
        OA_CHECK(bank_blob_write(&bank, rows.data(), bytes) == bytes);
    };
    const auto names = [&](size_t count) {
        bank_open_account(&bank, "Features");
        bank_open_blob_name(&bank, "Feature Type Names");
        const std::vector<SavedFeatureName> texts(count);
        const auto bytes = static_cast<uint32_t>(count * sizeof texts[0]);
        OA_CHECK(bank_blob_write(&bank, texts.data(), bytes) == bytes);
    };
    names(2);
    std::vector<SavedFeature> still(3);
    still[2].definition = 1;
    put("Normal Features", "Number of Normal Features", still);
    OA_CHECK(saved_features_fit(bank));
    still[2].definition = 2;
    put("Normal Features", "Number of Normal Features", still);
    OA_CHECK(!saved_features_fit(bank));
    still[2].definition = 1;
    still[2].x = 11;
    still[2].z = 7;
    put("Normal Features", "Number of Normal Features", still);
    // The feature stands in the last cell of a map of twelve by eight.
    OA_CHECK(saved_features_fit(bank, 12, 8));
    OA_CHECK(!saved_features_fit(bank, 11, 8));
    OA_CHECK(!saved_features_fit(bank, 12, 7));
    std::vector<SavedModel> models(1);
    put("3D Features", "Number of 3D Features", models);
    std::vector<SavedPicture> pictures(OA_KINGDOMS_FEATURE_ANIM_COUNT - 1);
    put("Animating Features", "Number of Animating Features", pictures);
    OA_CHECK(saved_features_fit(bank));
    pictures.emplace_back();
    put("Animating Features", "Number of Animating Features", pictures);
    OA_CHECK(!saved_features_fit(bank));
    // The count is what the load follows, whatever the list is long.
    bank_set_int(&bank, "Number of Animating Features", 1);
    OA_CHECK(saved_features_fit(bank));
    bank_destroy(&bank);
}

#ifndef _WIN32
/// Keep the backing arrays intact while restricting the lengths available
/// to the match. The first saved battle has a model in slot one.
void check_limits() {
    Match m{feature_save_cases[0]};
    feature_tests::expect_abort([&] {
        net_list_feature_types(m.bank, m.objects, std::span{m.names}.first(1));
    });
    feature_tests::expect_abort([&] {
        m.objects.definitions = m.objects.definitions.first(1);
        net_list_feature_types(m.bank, m.objects, m.names);
    });
    feature_tests::expect_abort([&] {
        m.objects.animations = m.objects.animations.first(1);
        net_list_feature_types(m.bank, m.objects, m.names);
    });
    feature_tests::expect_abort([&] {
        m.objects.plots = m.objects.plots.first(3);
        net_list_feature_types(m.bank, m.objects, m.names);
    });
    uint32_t random{};
    uint16_t indices[2]{}, pending[2]{};
    uint8_t progress{};
    FeatureEvents events{m.objects, random};
    FeatureTable table{m.game, m.defs, &m, m.load};
    FeatureRestore restore{
        table, progress, m.names, indices, pending, {&m, m.select, m.read}, m.open, m.close
    };
    feature_tests::expect_abort([&] {
        restore.indices = restore.indices.first(1);
        net_describe_feature_counts(m.bank, events, restore);
    });
    bank_open_account(&m.bank, "Features");
    bank_open_blob_name(&m.bank, "Feature Type Names");
    bank_blob_write(&m.bank, m.names, 256);
    bank_blob_seek(&m.bank, 0);
    feature_tests::expect_abort([&] {
        restore.names = restore.names.first(1);
        net_describe_feature_counts(m.bank, events, restore);
    });
    bank_set_int(&m.bank, "Number of Normal Features", 1);
    bank_open_blob_name(&m.bank, "Normal Features");
    for (const SavedFeature invalid : {SavedFeature{2, 0, 0, 0}, SavedFeature{0, 0, 2, 0}}) {
        feature_tests::expect_abort([&] {
            bank_blob_write(&m.bank, &invalid, 8);
            m.objects.hooks = {&m, m.stamp, m.create, m.bounds};
            net_describe_feature_counts(m.bank, events, restore);
        });
    }
}
#endif
} // namespace

int main() {
#ifndef _WIN32
    check_limits();
#endif
    save();
    load();
    check_full_index_list();
    check_fit();
    return oa::test::check_exit_status();
}
