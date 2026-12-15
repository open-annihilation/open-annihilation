// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The feature-animation pool and the lists that own its records.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace oa::kingdoms::sim::features {

/// Bytes from one feature-animation record to the next.
inline constexpr int32_t feature_anim_bytes = 0x60;

/// No named routine of this unit is waiting for a body.
inline constexpr std::array<std::string_view, 0> pool_not_implemented = {};

#pragma pack(push, 1)

/// One record of the feature-animation pool.
///
/// A picture uses the model and position storage for two picture cursors.
/// Unlinking a record changes only its links and the list heads.
struct FeatureAnimation {
    int16_t next{};
    int16_t prev{};
    oa_ref32 model{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    int32_t velocity_x{};
    int32_t velocity_y{};
    int32_t velocity_z{};
    int16_t angle_xy{};
    int16_t angle_xz{};
    int16_t angle_yz{};
    uint16_t damage{};
    int16_t cell_x{};
    int16_t cell_z{};
    uint16_t definition{};
    uint8_t state{};
    uint8_t phase{};
    float scale{};
    float scale_step{};
    oa_ref32 effect{};
    /// Remaining decay time in ticks, refreshed while reclaiming.
    uint32_t decompose_time{};
    uint32_t sink_ticks{};
    uint8_t burn_timer{};
    KingdomsFeatureCursor front_flame{};
    KingdomsFeatureCursor back_flame{};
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
OA_ASSERT_OFFSET(FeatureAnimation, model, 0x4);
OA_ASSERT_OFFSET(FeatureAnimation, pos_x, 0x8);
OA_ASSERT_OFFSET(FeatureAnimation, pos_y, 0xc);
OA_ASSERT_OFFSET(FeatureAnimation, pos_z, 0x10);
OA_ASSERT_OFFSET(FeatureAnimation, velocity_x, 0x14);
OA_ASSERT_OFFSET(FeatureAnimation, velocity_y, 0x18);
OA_ASSERT_OFFSET(FeatureAnimation, velocity_z, 0x1c);
OA_ASSERT_OFFSET(FeatureAnimation, angle_xy, 0x20);
OA_ASSERT_OFFSET(FeatureAnimation, angle_xz, 0x22);
OA_ASSERT_OFFSET(FeatureAnimation, angle_yz, 0x24);
OA_ASSERT_OFFSET(FeatureAnimation, damage, 0x26);
OA_ASSERT_OFFSET(FeatureAnimation, cell_x, 0x28);
OA_ASSERT_OFFSET(FeatureAnimation, cell_z, 0x2a);
OA_ASSERT_OFFSET(FeatureAnimation, definition, 0x2c);
OA_ASSERT_OFFSET(FeatureAnimation, state, 0x2e);
OA_ASSERT_OFFSET(FeatureAnimation, phase, 0x2f);
OA_ASSERT_OFFSET(FeatureAnimation, scale, 0x30);
OA_ASSERT_OFFSET(FeatureAnimation, scale_step, 0x34);
OA_ASSERT_OFFSET(FeatureAnimation, effect, 0x38);
OA_ASSERT_OFFSET(FeatureAnimation, decompose_time, 0x3c);
OA_ASSERT_OFFSET(FeatureAnimation, sink_ticks, 0x40);
OA_ASSERT_OFFSET(FeatureAnimation, burn_timer, 0x44);
OA_ASSERT_OFFSET(FeatureAnimation, front_flame, 0x45);
OA_ASSERT_OFFSET(FeatureAnimation, back_flame, 0x51);
OA_ASSERT_OFFSET(FeatureAnimation, allow, 0x5d);
OA_ASSERT_OFFSET(FeatureAnimation, block_after_allow, 0x5e);

/// Reads a picture cursor from the storage shared with model state.
/// The main cursor begins at model and the shadow begins at pos_z.
[[nodiscard]] inline KingdomsFeatureCursor
picture_cursor(const FeatureAnimation& animation, std::size_t offset) noexcept {
    KingdomsFeatureCursor cursor{};
    std::memcpy(&cursor, reinterpret_cast<const std::byte*>(&animation) + offset, sizeof cursor);
    return cursor;
}

/// Writes a changed picture cursor without disturbing the adjacent fields.
inline void set_picture_cursor(
    FeatureAnimation& animation, std::size_t offset, KingdomsFeatureCursor cursor
) noexcept {
    std::memcpy(reinterpret_cast<std::byte*>(&animation) + offset, &cursor, sizeof cursor);
}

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
