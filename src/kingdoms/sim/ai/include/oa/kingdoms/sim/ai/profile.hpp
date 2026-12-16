// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Computer-player profiles and build-grid margins.
#pragma once

#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::map {
struct SeatSearch;
}

namespace oa::kingdoms::sim::ai::profile {

/// Cells added to a land build-grid step.
inline constexpr int32_t land_grid_margin = 6;

/// Cells added to a water build-grid step.
inline constexpr int32_t water_grid_margin = 9;

/// Seeds both build grids in the seat's search record.
/// @param[out] seat search state to receive land and water grids
/// @param[in,out] random_state synchronized generator, advanced eight draws
void sim_seed_build_grids(map::SeatSearch& seat, uint32_t& random_state) noexcept;

/// Binds one weight or limit column and its per-definition lock words to the shared walks.
template <class Value>
struct ProfileEntries {
    std::span<Value> values{};
    std::span<uint32_t> locks{};

    /// Reads the lock word of the selected type.
    static uint32_t locked(const ProfileEntries& p, uint32_t index) { return p.locks[index]; }

    /// Excludes the selected type from later category changes.
    static void lock(ProfileEntries& p, uint32_t index) { p.locks[index] = 1; }

    /// Reads the current percentage.
    static Value percent(const ProfileEntries& p, uint32_t index) { return p.values[index]; }

    /// Replaces the percentage after scaling.
    static void set_percent(ProfileEntries& p, uint32_t index, uint8_t value) {
        p.values[index] = value;
    }

    /// Stores a signed limit, including the unlimited value.
    static void set_limit(ProfileEntries& p, uint32_t index, int32_t value) {
        p.values[index] = static_cast<Value>(value);
    }
};

/// Each pass reads the same command text but checks its own locks.
struct ProfileLines {
    std::span<const KingdomsUnitDef> defs{};
    std::span<const uint32_t> locks{};

    /// Checks whether the type has its own downloadable profile.
    static bool downloadable(const ProfileLines& lines, uint32_t i) {
        return (lines.defs[i].trait_flags & OA_KINGDOMS_TRAIT_DOWNLOADABLE) != 0;
    }

    /// Tests for the explicit single-type lock.
    static bool locked(const ProfileLines& lines, uint32_t i) { return lines.locks[i] == 1; }

    /// Borrows the directive for both profile passes.
    static const char* text(const ProfileLines& lines, uint32_t i) {
        return lines.defs[i].ai_weight;
    }
};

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

/// Lists profile operations without a body.
///
/// @return the names in this group
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::ai::profile
