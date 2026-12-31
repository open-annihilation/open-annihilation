// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/netgame/match/identity_audit.hpp"

namespace oa::netgame::match {

IdentityDigest identity_digest_of(World* world, uint8_t slot, uint32_t tick) noexcept {
    IdentityDigest digest{};
    digest.player_slot = slot;
    digest.digest = identity_digest_empty;
    digest.tick = tick;
    const auto& player = world->game.players[slot];
    if (player.in_use == 0)
        return digest;
    uint32_t count = 0;
    const Unit* units = world_player_units(world, &player, &count);
    for (uint32_t at = 0; units != nullptr && at < count; ++at) {
        const Unit& unit = units[at];
        if (unit.type_index == 0)
            continue;
        digest.digest = identity_digest_fold(digest.digest, unit.id, unit.type_index);
        ++digest.live;
    }
    return digest;
}

void identity_audit_step(IdentityAudit& audit, World* world) noexcept {
    const uint32_t tick = world->game.tick;
    if (tick < audit.last_tick)
        audit = IdentityAudit{};
    audit.last_tick = tick;
    if (tick == 0 || tick % identity_audit_period_ticks != 0)
        return;
    auto& view = audit.views[tick / identity_audit_period_ticks % identity_audit_views];
    if (view.tick == tick)
        return;
    view.tick = tick;
    for (uint8_t slot = 0; slot < OA_PLAYER_COUNT; ++slot)
        view.players[slot] = identity_digest_of(world, slot, tick);
}

std::optional<IdentityDigest>
identity_digest_due(const IdentityAudit& audit, uint8_t slot, uint32_t tick) noexcept {
    if (slot >= OA_PLAYER_COUNT)
        return std::nullopt;
    const uint32_t after = tick % identity_audit_period_ticks;
    const auto& view = audit.views[tick / identity_audit_period_ticks % identity_audit_views];
    if (after != identity_audit_send_delay_ticks + slot * identity_audit_send_slot_ticks ||
        view.tick == 0 || view.tick != tick - after)
        return std::nullopt;
    return view.players[slot];
}

IdentityVerdict identity_audit_compare(
    IdentityAudit& audit, const IdentityDigest& received, IdentityDigest* own
) noexcept {
    if (received.player_slot >= OA_PLAYER_COUNT || received.tick == 0)
        return IdentityVerdict::unknown;
    for (const auto& view : audit.views) {
        if (view.tick != received.tick)
            continue;
        const auto& here = view.players[received.player_slot];
        if (own != nullptr)
            *own = here;
        ++audit.received;
        auto& differing = audit.differing[received.player_slot];
        if (here == received) {
            differing = 0;
            return IdentityVerdict::agrees;
        }
        ++audit.disagreements;
        ++differing;
        if (differing == 1)
            return IdentityVerdict::differs;
        return differing == identity_audit_lasting_count ? IdentityVerdict::lasting
                                                         : IdentityVerdict::still;
    }
    return IdentityVerdict::unknown;
}

} // namespace oa::netgame::match
