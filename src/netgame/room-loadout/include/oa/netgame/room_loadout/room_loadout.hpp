// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The host's mutator list in a battle room, as the presence record carries
// it, and a guest's build of that list from its own Mutators folder. Both
// games' rooms send and take the host's list through these.
#pragma once

#include "oa/base/sha256.hpp"
#include "oa/data/mutators/choice.hpp"
#include "oa/data/mutators/loadout.hpp"
#include "oa/netgame/transport/presence.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace oa::data::mutator_library {
struct Listing;
}

namespace oa::data::mutators {

/// Why the host's options do not fit the wire, or empty when they do.
///
/// Only a value that differs from the manifest's default is sent. More than
/// eight of those, or a key or value the wire refuses, names that mutator.
///
/// @param chosen the mutators, top first
/// @param[out] position the mutator, when the reason is not empty
/// @return the reason, or empty
[[nodiscard]] std::string
presence_options_refused(std::span<const ResolvedMutator> chosen, uint8_t* position);

/// Writes the host's mutators into a presence field: each one's id, version,
/// the first eight bytes of its package's SHA-256, and the options that
/// differ from the manifest's defaults. Past the field's 32 mutators, or an
/// option past eight or that the wire refuses, is left out.
///
/// @param[out] field the field; its items are appended
/// @param chosen the mutators, top first
void presence_host_items(netgame::PresenceMutators& field, std::span<const ResolvedMutator> chosen);

/// One bit per mutator: set means Add, clear means Replace.
///
/// Bits at or past the wire's list length stay clear.
///
/// @param loadout the loadout, modes already in force
/// @return the mask
[[nodiscard]] uint32_t presence_clash_mask(const Loadout& loadout) noexcept;

/// Writes the host's clash mode onto each resolved mutator.
///
/// A mask that names the list sets Add where its bit is set and Replace
/// where it is clear. No mask, or one the wire refuses, sets every mode to
/// Replace. The player's choice then wins over the manifest and over this
/// machine's default.
///
/// @param[in,out] resolved the mutators, top first
/// @param modes the host's mask, or nothing when the record has none
void presence_apply_modes(
    std::vector<ResolvedMutator>& resolved, std::optional<uint32_t> modes
) noexcept;

/// A guest's build of the host's list.
struct HostLoadoutBuild {
    /// Every mutator of the list is installed here at the host's release, and
    /// the loadout they make has the host's digest.
    bool ok{false};
    /// The mutators found, in the host's order, the host's modes applied.
    std::vector<ResolvedMutator> resolved{};
    /// One code per position of the host's list, as field 0x50 states them:
    /// 0 has it, 1 not installed, 2 another release installed. When every
    /// mutator is found but the loadout's digest differs, position 0 reads 2.
    std::vector<uint8_t> codes{};
    /// The digest of the loadout built here; zero unless every mutator was found.
    base::sha256::Digest wanted{};
};

/// Builds the host's list from the mutators installed here.
///
/// Each mutator is looked up by id in `listing` with the host's options. One
/// that is missing, or whose version or package prefix differs from the
/// host's, is marked so. When all are found, the host's modes are applied and
/// the loadout's digest is compared with the host's.
///
/// @param listing this machine's installed mutators
/// @param assembly the host's list, whole
/// @param modes the host's clash-mode mask, or nothing
/// @return the build
[[nodiscard]] HostLoadoutBuild build_host_loadout(
    const mutator_library::Listing& listing,
    const netgame::PresenceLoadoutAssembly& assembly,
    std::optional<uint32_t> modes
);

} // namespace oa::data::mutators
