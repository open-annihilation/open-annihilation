// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Computer-player profiles and build-grid margins.
// The grid seed still takes the other game's records, so it is not called here.
#pragma once

#include "oa/kingdoms/core/game.h"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::ai::profile {

/// Cells added to a land build-grid step.
inline constexpr int32_t land_grid_margin = 6;

/// Cells added to a water build-grid step.
inline constexpr int32_t water_grid_margin = 9;

/// Arguments available for substitutions in the profile script.
#pragma pack(push, 1)

struct ProfileTokens {
    oa_ref32 words[128]{};
    char text[128]{};
    int32_t count{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(ProfileTokens, 0x284);
OA_ASSERT_OFFSET(ProfileTokens, words, 0);
OA_ASSERT_OFFSET(ProfileTokens, text, 0x200);
OA_ASSERT_OFFSET(ProfileTokens, count, 0x280);

/// Services used while applying a profile. A missing call stops play and names it
/// when reached. The match owns the context and the file storage.
struct ProfileHooks {
    void* context{};
    /// Looks up a string on the mission. An empty slot returns null.
    const char* (*mission_string)(void* context, oa_ref32 mission, int32_t slot){};
    /// Borrows the file through script execution and writes its byte count.
    /// A missing file or null path returns null and writes -1.
    const char* (*load_file)(void* context, const char* path, int32_t& size){};
    /// Sets the argument count to zero, leaving the words and text alone.
    void (*clear_tokens)(void* context, ProfileTokens& tokens){};
    /// Runs size bytes with the given arguments and allowed commands.
    /// Returns the combined command masks, which the profile ignores.
    uint32_t (*exec_script)(
        void* context, const char* text, int32_t size, const ProfileTokens& tokens, uint32_t mask
    ){};
    /// Applies downloadable definitions' directives with the seat's weight locks.
    void (*apply_weights)(void* context, uint32_t seat){};
    /// Applies the directives again with the seat's limit locks.
    void (*apply_limits)(void* context, uint32_t seat){};
};

/// Runs the mission's computer-player profile, falling back to the default file.
///
/// Visits occupied computer seats in order, applying weights before limits
/// for each seat even when neither file could be loaded.
///
/// @param game match supplying the mission and player records
/// @param hooks mission, file, console and per-seat services
void sim_load_default_ai(const KingdomsGame& game, const ProfileHooks& hooks) noexcept;

/// Lists the pending build-grid routine.
///
/// @return the name of the grid initialiser
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::ai::profile
