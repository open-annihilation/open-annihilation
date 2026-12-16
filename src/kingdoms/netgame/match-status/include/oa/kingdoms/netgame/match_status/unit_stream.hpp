// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/netgame/transport/bitstream.hpp"

#include <span>

namespace oa::kingdoms::netgame::match_status {

/// Operations on a sender's movement drivers and the rotating full update.
struct UnitStreamHooks {
    void* context{};
    /// Reads into the existing motion navigator.
    void (*delta)(void*, KingdomsUnit&, oa::netgame::BitReader&){};
    /// Reads a discarded ground path.
    void (*ground)(void*, oa::netgame::BitReader&){};
    /// Reads a discarded flyer into temporary storage.
    void (*flyer)(void*, oa::netgame::BitReader&){};
    /// Releases the preceding temporary flyer.
    void (*release_flyer)(void*){};
    /// Steps motion on a moving unit.
    void (*move)(void*, KingdomsUnit&){};
    /// Settles the current height if the unit is still alive.
    void (*settle)(void*, KingdomsUnit&){};
    /// Applies the final update to the slot selected by the sender's tick.
    void (*full)(void*, KingdomsUnit&, oa::netgame::BitReader&){};
};

/// Applies a state record in the window belonging to its sender.
/// @param[in,out] world match, slots and definitions
/// @param[in,out] sender sending player, or null if absent
/// @param bytes complete state record
/// @param settings match rotation period
/// @param hooks movement, settlement and full-state services
/// @return stream status, including truncated for an overrun
/// @quirk An invalid delta slot or type still advances live units and skips the final update.
[[nodiscard]] oa::netgame::WireError net_apply_unit_state(
    sim::core::units::UnitEnv& world,
    KingdomsPlayer* sender,
    std::span<const uint8_t> bytes,
    const KingdomsMatchSettings& settings,
    const UnitStreamHooks& hooks
);

} // namespace oa::kingdoms::netgame::match_status
