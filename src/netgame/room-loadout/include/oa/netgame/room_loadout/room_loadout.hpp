// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a battle room's machines say of the host's mutator list in their
// presence records, and a guest's build of that list from its own Mutators
// folder. Both games' rooms send and take the host's list through these.
#pragma once

#include "oa/base/sha256.hpp"
#include "oa/data/mutators/choice.hpp"
#include "oa/data/mutators/loadout.hpp"
#include "oa/formats/oamut/manifest.hpp"
#include "oa/netgame/transport/presence.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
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

/// Whether a field that keeps the record's rules but does not fit in one is refused.
enum class OversizedField : uint8_t {
    accepted, ///< the whole record's size is the caller's to settle
    refused,  ///< a field that does not fit on its own is left out
};

/// Tells whether a record keeps every field's rule.
///
/// @param record the record
/// @param oversized the answer for one refused only for its size
/// @return true when it encodes, or when only its size is wrong and that is accepted
[[nodiscard]] bool
presence_accepts(const netgame::PresenceRecord& record, OversizedField oversized) noexcept;

/// What became of a field offered to a record.
enum class FieldKept : uint8_t {
    whole,     ///< the record holds it as it was given
    shortened, ///< the record holds it without the part it refused
    left_out,  ///< the record is unchanged
};

/// Puts a field in a record when the record accepts it.
///
/// The field is tried alone, except the clash modes, which are tried beside
/// the record's mutators because each bit names one of them.
///
/// @param[in,out] record the record
/// @param field the record's field
/// @param value the value to put there
/// @param oversized what a value too large for a record is
/// @param shorten clears the part of a refused value that may be sent
///        empty, after which it is tried once more; null leaves it out
/// @return what became of it
template <class Field>
FieldKept presence_keep_field(
    netgame::PresenceRecord& record,
    std::optional<Field> netgame::PresenceRecord::* field,
    std::type_identity_t<Field> value,
    OversizedField oversized,
    void (*shorten)(std::type_identity_t<Field>& value) = nullptr
) {
    netgame::PresenceRecord probe;
    if constexpr (std::is_same_v<Field, uint32_t>) {
        if (field == &netgame::PresenceRecord::mutator_modes)
            probe.mutators = record.mutators;
    }
    probe.*field = std::move(value);
    FieldKept kept = FieldKept::whole;
    if (!presence_accepts(probe, oversized)) {
        if (shorten == nullptr)
            return FieldKept::left_out;
        shorten(*(probe.*field));
        if (!presence_accepts(probe, oversized))
            return FieldKept::left_out;
        kept = FieldKept::shortened;
    }
    record.*field = std::move(probe.*field);
    return kept;
}

/// Writes the host's list into its mutators field, and returns its clash modes.
///
/// The field gets the loadout's digest, how many mutators it names (at most
/// 32), all of them held, and each one's id, version, the first eight bytes
/// of its package's SHA-256 and the options that differ from the manifest's
/// defaults. A mutator past the 32nd, or an option past the eighth or that
/// the wire refuses, is left out. What the host's build came to is the
/// caller's to write.
///
/// @param[in,out] field the field
/// @param chosen the mutators, top first
/// @param clash_default the mode of a mutator for which neither the player
///        nor the manifest names one
/// @return one bit per mutator sent: set means Add, clear means Replace
[[nodiscard]] uint32_t presence_host_field(
    netgame::PresenceMutators& field,
    std::span<const ResolvedMutator> chosen,
    formats::oamut::ClashMode clash_default
);

/// What a machine last did with the room's mutator list.
enum class RoomMutatorPhase : uint8_t {
    none,      ///< this room plays no mutators
    receiving, ///< the host's list has not all arrived
    lacking,   ///< a mutator of the list is not installed here
    built,     ///< the list was built
    failed,    ///< the build stopped
};

/// What a machine says of a list that has not all arrived.
enum class PartialList : uint8_t {
    unknown, ///< it waits for the rest, and each package's state is not known yet
    lacking, ///< it lacks the list, and no package is named
};

/// What one machine says of the room's list, without the mutators themselves.
struct RoomListState {
    RoomMutatorPhase phase{RoomMutatorPhase::none};
    netgame::PresenceDigest digest{}; ///< the loadout digest the phase is for
    netgame::PresenceDigest folded{}; ///< the mutator digest, sent only while built
    /// The mutator the phase names, sent while lacking, built or failed.
    uint8_t index{netgame::presence_mutator_index_none};
    uint8_t total{}; ///< how many mutators the loadout names
    uint8_t held{};  ///< how many leading mutators the machine holds
    /// One two-bit state per position; a position past the end is not known.
    std::span<const uint8_t> codes{};
};

/// The mutators field that says a machine's state, with no mutators in it.
///
/// @param state the state
/// @param partial what the machine says while it is receiving
/// @return the field; nothing for the phase none, when `total` is outside 1
///         to 32, or when `held` is past it
[[nodiscard]] std::optional<netgame::PresenceMutators>
presence_state_field(const RoomListState& state, PartialList partial);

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
