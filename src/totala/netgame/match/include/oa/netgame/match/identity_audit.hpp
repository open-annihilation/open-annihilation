// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The unit identity audit (network.identity-digest): every machine digests
// which units each player has at the same ticks, each player's own machine
// sends its digest, and the others compare it with theirs. A disagreement is
// reported and changes nothing.

#include "oa/core/world.h"
#include "oa/netgame/private_channel.hpp"

#include <array>
#include <cstdint>
#include <optional>

namespace oa::netgame::match {

/// Every machine digests the players' units at each tick this divides.
inline constexpr uint32_t identity_audit_period_ticks = 150;
/// How many of its latest digests a machine keeps to compare with.
inline constexpr std::size_t identity_audit_views = 4;
/// A player sends its digest this many ticks after it was taken ...
inline constexpr uint32_t identity_audit_send_delay_ticks = 1;
/// ... and as many more for each player slot before its own.
inline constexpr uint32_t identity_audit_send_slot_ticks = 3;
/// Disagreements in a row that are no longer records still on their way.
inline constexpr uint32_t identity_audit_lasting_count = 3;

/// Which units every player has here at one tick.
struct IdentityView {
    uint32_t tick{}; ///< the tick it was taken at; 0 for an unused view
    std::array<IdentityDigest, OA_PLAYER_COUNT> players{};
};

/// What a received digest says beside this machine's own.
enum class IdentityVerdict : uint8_t {
    unknown, ///< this machine has no digest of that tick
    agrees,  ///< the units are the same
    differs, ///< the first disagreement since the last agreement
    still,   ///< a later one that is not reported
    lasting, ///< identity_audit_lasting_count in a row: the machines play different games
};

/// The audit of one match.
struct IdentityAudit {
    std::array<IdentityView, identity_audit_views> views{};
    std::array<uint32_t, OA_PLAYER_COUNT> differing{}; ///< disagreements in a row, by player slot
    uint32_t last_tick{};                              ///< the tick of the last step
    uint32_t sent{};                                   ///< digests this machine sent
    uint32_t received{};                               ///< digests it compared
    uint32_t disagreements{};                          ///< those that differed
};

/// Digests the units of one player's block: every slot that holds a unit, in slot order.
///
/// @param world the world
/// @param slot the player's slot
/// @param tick the tick the digest is said to be of
/// @return the digest
[[nodiscard]] IdentityDigest identity_digest_of(World* world, uint8_t slot, uint32_t tick) noexcept;

/// Takes this machine's view of every player once a tick has run, when that tick is due for one.
///
/// A tick below the last one starts the audit again.
///
/// @param[in,out] audit the audit
/// @param world the world
void identity_audit_step(IdentityAudit& audit, World* world) noexcept;

/// Returns the digest a local player sends at a tick.
///
/// @param audit the audit
/// @param slot the player's slot
/// @param tick the tick now
/// @return its digest of the last due tick when that slot sends now; nothing otherwise
[[nodiscard]] std::optional<IdentityDigest>
identity_digest_due(const IdentityAudit& audit, uint8_t slot, uint32_t tick) noexcept;

/// Compares a player's digest of its own units with this machine's of the same tick.
///
/// @param[in,out] audit the audit
/// @param received the digest, whose player slot is the sender's
/// @param[out] own this machine's digest, when it has one
/// @return what the two say
[[nodiscard]] IdentityVerdict identity_audit_compare(
    IdentityAudit& audit, const IdentityDigest& received, IdentityDigest* own
) noexcept;

} // namespace oa::netgame::match
