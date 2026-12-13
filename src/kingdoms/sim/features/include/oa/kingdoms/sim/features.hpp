// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms map features in a battle. This header publishes the size of a
// feature-animation record, the link that ends a list, which match fields
// head the active, settled and free lists, and the move of one record
// between those lists.
#pragma once

#include "oa/kingdoms/sim/features/pool.hpp"

#include "oa/kingdoms/core/game.hpp"

#include <span>
#include <string_view>
#include <type_traits>

namespace oa::kingdoms::sim::features {

/// A next or previous link that names no record.
///
/// A link stores it in 16 bits. A list head stores it in 32 bits.
inline constexpr int32_t feature_link_none = -1;

/// KingdomsGame.feature_index. A taken slot is linked onto this list.
inline constexpr int32_t KingdomsGame::* active_list = &KingdomsGame::feature_index;

/// KingdomsGame.feature_slot. A slot that has stopped is linked onto this list.
inline constexpr int32_t KingdomsGame::* settled_list = &KingdomsGame::feature_slot;

/// KingdomsGame.feature_extra. A removed slot is linked back onto this list.
///
/// The field is unsigned. A move reads and writes it as a signed index, and
/// an empty head is feature_link_none.
inline constexpr uint32_t KingdomsGame::* free_list = &KingdomsGame::feature_extra;

static_assert(std::is_same_v<decltype(KingdomsGame::feature_index), int32_t>);
static_assert(std::is_same_v<decltype(KingdomsGame::feature_slot), int32_t>);
static_assert(std::is_same_v<decltype(KingdomsGame::feature_extra), uint32_t>);
static_assert(OA_KINGDOMS_FEATURE_ANIM_COUNT * feature_anim_bytes == 0x30000);
static_assert(feature_link_none == -1);
static_assert(sizeof(FeatureAnimation) == static_cast<std::size_t>(feature_anim_bytes));

/// Names of the feature routines declared here that have no body yet.
///
/// @return those names, in declaration order
[[nodiscard]] inline std::span<const std::string_view> not_implemented_routines() noexcept {
    return pool_not_implemented;
}

/// Prints `not implemented:` and the name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::sim::features
