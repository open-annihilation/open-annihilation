// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The feature-animation pool. A record carries two links and the bytes after
// them. sim_unlink_feature_slot moves one record between the match's lists.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/game.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::features {

/// Bytes from one feature-animation record to the next.
inline constexpr int32_t feature_anim_bytes = 0x60;

/// No named routine of this unit is waiting for a body.
inline constexpr std::array<std::string_view, 0> pool_not_implemented = {};

#pragma pack(push, 1)

/// One record of the feature-animation pool.
///
/// Records sit one after another, feature_anim_bytes apart. The next link is
/// the first 16-bit field and the previous link is the field after it. The
/// bytes after the two links are carried with the record. The list move does
/// not read them.
struct FeatureAnimation {
    int16_t next{};
    int16_t prev{};
    /// Carried with the record. The list move does not read it.
    uint8_t block_after_links[0x59]{};
    /// Order bits the animation accepts. An order whose bit is clear here does
    /// not take the feature. The list move does not read it.
    uint8_t allow{};
    /// Carried with the record. The list move does not read it.
    uint8_t block_after_allow[2]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(FeatureAnimation, feature_anim_bytes);
OA_ASSERT_OFFSET(FeatureAnimation, next, 0);
OA_ASSERT_OFFSET(FeatureAnimation, prev, 2);
OA_ASSERT_OFFSET(FeatureAnimation, block_after_links, 4);
OA_ASSERT_OFFSET(FeatureAnimation, allow, 0x5d);
OA_ASSERT_OFFSET(FeatureAnimation, block_after_allow, 0x5e);

/// Unlinks one feature-animation record and pushes it onto `destination`.
///
/// The record is `slot` steps of feature_anim_bytes from `records`. When its
/// previous link names no record, the sign-extended next link is written into
/// the first of the active, settled and free heads that equals `slot`.
/// Otherwise the previous record's next link becomes this next link. When the
/// next link names a record, that record's previous link becomes this previous
/// link. This previous link is then set to name no record, this next link
/// becomes the low 16 bits of the destination head, and the destination head
/// becomes `slot`. When the new next link names a record, that record's
/// previous link becomes the low 16 bits of `slot`.
///
/// The free head is an unsigned word. It is read and written as a signed
/// index. The destination head is read after a searched head has been updated,
/// so a destination that is one of those heads sees the update.
///
/// @param[in,out] records feature-animation table
/// @param slot record to move
/// @param[in,out] destination address of the destination list's 32-bit head
/// @param[in,out] game match whose active, settled and free heads are searched
/// @quirk A link that names a record is followed even when that record is
///        outside the table, and `slot` itself is indexed as given.
void sim_unlink_feature_slot(
    FeatureAnimation* records, int32_t slot, int32_t* destination, KingdomsGame& game
) noexcept;

} // namespace oa::kingdoms::sim::features
