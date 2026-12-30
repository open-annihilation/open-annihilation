// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Burning, breaking and reclaiming map features.
#pragma once

#include "oa/kingdoms/sim/features/objects.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/sim/match_records.hpp"
#include "oa/sim/sprite_animation.hpp"

#include <cstdint>

namespace oa::kingdoms::sim::features {

/// Feature change broadcast to the match.
using FeatureEvent = oa::sim::match_records::FeatureEvent<0x0c>;

#pragma pack(push, 1)

/// Request sent only to the host, which applies the hit.
struct FeatureDamageRequest {
    uint8_t type{0x0d};
    uint16_t x{};
    uint16_t z{};
    uint16_t amount{};
    uint8_t fire{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(FeatureDamageRequest, 8);
OA_ASSERT_OFFSET(FeatureDamageRequest, type, 0);
OA_ASSERT_OFFSET(FeatureDamageRequest, x, 1);
OA_ASSERT_OFFSET(FeatureDamageRequest, z, 3);
OA_ASSERT_OFFSET(FeatureDamageRequest, amount, 5);
OA_ASSERT_OFFSET(FeatureDamageRequest, fire, 7);

/// Match state used by feature changes. A required operation or record
/// missing on the path taken ends the match.
struct FeatureEvents {
    FeatureObjects& objects;
    uint32_t& random_state;
    uint32_t suppress_damage{};
    void* context{};
    /// Reads the mission's first word. Three means a network game.
    uint32_t (*session_kind)(void*, oa_ref32){};
    /// Resolves the unit's seat for a reclaim notification.
    const KingdomsPlayer* (*player)(void*, oa_ref32){};
    /// Resolves the setup block named by a seat's player info.
    const KingdomsPlayerInfo* (*info)(void*, oa_ref32){};
    /// Broadcasts a six-byte action from the supplied network id.
    void (*broadcast)(void*, uint32_t, const FeatureEvent&){};
    /// Sends the eight-byte request from the local player to the host.
    void (*directed)(void*, uint32_t, uint32_t, const FeatureDamageRequest&){};
    /// Resolves a sequence handle for the shared picture clock.
    const oa::formats::gaf::Sequence* (*sequence)(void*, oa_ref32){};
    /// Applies the feature's burn effect at the centre of its footprint.
    void (*ignite)(void*, oa_ref32, const map::CellPoint&){};
};

/// Starts the burn sequence of an unmarked feature with a free slot.
///
/// @param[in,out] events match state, random stream and notification operations
/// @param x cell column
/// @param z cell row
/// @param received zero to broadcast the change, low bit recorded in the animation
void net_send_map_tile_action(FeatureEvents& events, int32_t x, int32_t z, int32_t received);

/// Finds the pictures of a feature that is on fire.
///
/// @param objects the match's features
/// @param plot the feature's anchor
/// @return its animation, or null when nothing burns there
[[nodiscard]] const FeatureAnimation*
burning_feature(const FeatureObjects& objects, const map::MapPlot& plot) noexcept;

/// Replaces a feature with its dead form unless it was reclaimed.
///
/// @param[in,out] events match state and placement operations
/// @param x anchor column
/// @param z anchor row
/// @param reclaim nonzero to remove the feature without a replacement
void sim_replace_feature(FeatureEvents& events, int32_t x, int32_t z, uint8_t reclaim);

/// Starts a feature's disappearance, following a continuation to its anchor.
///
/// @param[in,out] events match state and animation operations
/// @param x cell column
/// @param z cell row
/// @param reclaim zero for destruction, nonzero for reclaim
/// @quirk Reclaim accepts a slot at the nominal count when the caller stores a record there.
///        Otherwise an exhausted pool removes the feature at once.
void net_apply_map_tile_action(FeatureEvents& events, int32_t x, int32_t z, int32_t reclaim);

/// Applies a reclaim and announces the original cell from the unit's seat.
///
/// @param[in,out] events match state and notification operations
/// @param unit unit that finished reclaiming
/// @param point position in 16.16 world units
/// @return one when the cell was accepted, otherwise zero
[[nodiscard]] uint32_t net_send_map_tile_followup(
    FeatureEvents& events, const KingdomsUnit& unit, const map::CellPoint& point
);

/// Spreads a fire to neighbouring features and then along the wind.
///
/// @param[in,out] events match state, random stream and effect operations
/// @param feature burning feature definition
/// @param origin anchor cell of the burning feature
void sim_spread_feature_fire(
    FeatureEvents& events, const KingdomsFeature& feature, map::CellIndex origin
);

/// Replaces a finished fire with the burnt form when one exists.
///
/// @param[in,out] events match state and placement operations
/// @param animation finished animation in the feature pool
void sim_restore_burnt_feature(FeatureEvents& events, const FeatureAnimation& animation);

/// Applies damage or ignition locally, or sends a request to the host.
///
/// @param[in,out] events match state, random stream and notification operations
/// @param[in,out] plot target plot, or null for an off-map hit
/// @param x anchor column
/// @param z anchor row
/// @param damage damage points
/// @param fire nonzero to ignite a flammable feature
/// @quirk Damage on an animated model wraps in its 16-bit counter before
///        comparison. A static feature compares the full sum.
void net_send_tile_damage(
    FeatureEvents& events, map::MapPlot* plot, int32_t x, int32_t z, uint16_t damage, int32_t fire
);

} // namespace oa::kingdoms::sim::features
