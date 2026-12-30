// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/netgame/transport/presence.hpp"

namespace oa::netgame {

/// Writes a presence record.
///
/// Fields that are present go out in the order engine, content, bundles,
/// language, mod, mod origin, sim hash, limits, the highest Enhanced Mode
/// revision, the room's Enhanced Mode revision, mutators, mutator modes, map
/// pack, mutator part, developer, game hacks, view hacks. A list field carries its full count
/// and as many entries, in order, as keep the record within min(capacity,
/// 1024). Whole mutators are filled before developer overrides and hack
/// ids. A mutator part is written whole. A string that does not fit its
/// rule is refused; it is never cut. The record is never longer than 1024
/// bytes.
///
/// @param record the fields to write
/// @param[out] out storage for the record
/// @param capacity bytes available at out
/// @param[out] written the record's length
/// @return ok; bad_argument for a null pointer, a version of 0, or a value
///         outside its rule; buffer_too_small when the fixed fields do not fit
[[nodiscard]] WireError encode_presence(
    const PresenceRecord& record, uint8_t* out, std::size_t capacity, std::size_t* written
) noexcept;

/// Reads a presence record.
///
/// A wrong frame, a version of 0, or a field that runs past the end refuses
/// the whole record and leaves `out` unchanged. An unknown tag is skipped.
/// A known field whose value breaks its rule is left out: a content field
/// whose value is not one byte, a bundles field whose value breaks its
/// rule, a mutators or mutator-part field outside its rule, and a mutator
/// modes field that is not four bytes or that sets a bit past the list,
/// among them. Bits of a flag byte other than the ones named above are ignored.
/// A repeated tag keeps the first occurrence. It may allocate.
///
/// @param record the record, type byte first
/// @param size its length in bytes; nothing past size is read
/// @param[out] out the fields that were kept
/// @return ok; invalid_type; truncated; length_mismatch when the length word
///         is not size or is outside 4 to 1024; bad_argument for a null
///         pointer or a version of 0
[[nodiscard]] WireError
decode_presence(const uint8_t* record, std::size_t size, PresenceRecord* out);

/// Finds the first value of a tag in a well-framed record.
///
/// The value is not checked against the tag's rule. A record whose frame is
/// wrong, or a tag that is absent, answers false and leaves `value` unchanged.
///
/// @param record the record, type byte first
/// @param size its length in bytes
/// @param tag the tag to find
/// @param[out] value the first value's bytes, inside the record
/// @return true when the record is well-framed and the tag occurs
[[nodiscard]] bool find_presence_field(
    const uint8_t* record, std::size_t size, PresenceTag tag, std::span<const uint8_t>* value
) noexcept;

/// Reads the sim hash of a well-framed record, without allocating.
///
/// The first 0x20 field is the hash when its value is 32 bytes.
///
/// @param record the record, type byte first; null is nothing
/// @param size its length in bytes
/// @return the hash, or nothing
[[nodiscard]] std::optional<PresenceDigest>
presence_sim_hash(const uint8_t* record, std::size_t size) noexcept;

/// Reads the build ceilings of a well-framed record, without allocating.
///
/// The first 0x24 field is kept when its value is five bytes and names at
/// least 256 weapon types and five sides. A shorter, longer or smaller
/// value, and a record without the tag, answers nothing.
///
/// @param record the record, type byte first; null is nothing
/// @param size its length in bytes
/// @return the ceilings, or nothing
[[nodiscard]] std::optional<PresenceLimits>
presence_limits(const uint8_t* record, std::size_t size) noexcept;

/// Tells whether a record is well-framed: its type byte, a length word of
/// `size`, a version of 1 or more, and fields that end where the record ends.
///
/// Nothing is checked against a field's own rule.
///
/// @param record the record, type byte first; null is not well-framed
/// @param size its length in bytes
/// @return true when the fields can be read
[[nodiscard]] bool presence_well_framed(const uint8_t* record, std::size_t size) noexcept;

/// Reads the highest Enhanced Mode revision a machine plays, without allocating.
///
/// The first 0x26 field is kept when it is four bytes and nonzero.
///
/// @param record the record, type byte first; null is nothing
/// @param size its length in bytes
/// @return the revision, or nothing when the field is absent or malformed:
///     the machine has no Enhanced Mode
[[nodiscard]] std::optional<uint32_t>
presence_enhanced_highest_revision(const uint8_t* record, std::size_t size) noexcept;

/// Reads the room's Enhanced Mode revision from a host's record, without allocating.
///
/// The first 0x27 field is kept when it is four bytes; 0 is Off.
///
/// @param record the record, type byte first; null is nothing
/// @param size its length in bytes
/// @return the revision, or nothing when the field is absent or malformed:
///     the room is Off
[[nodiscard]] std::optional<uint32_t>
presence_enhanced_room_revision(const uint8_t* record, std::size_t size) noexcept;

/// Writes the unit-sync field's value.
///
/// Groups are written in order. Each keeps its count, and lists as many of
/// its units as still fit in `capacity`; a group whose machines do not fit
/// is left out, and the total still counts its units.
///
/// @param sync the field; at least one group, each with 1 to 10 machines
/// @param[out] out storage for the value
/// @param capacity bytes available at out
/// @param[out] written bytes written
/// @return ok; bad_argument for a field that breaks the rule; buffer_too_small
///         when not even the first group's machines fit
[[nodiscard]] WireError encode_presence_unit_sync(
    const PresenceUnitSync& sync, uint8_t* out, std::size_t capacity, std::size_t* written
);

/// Reads the unit-sync field.
///
/// @param record the record, type byte first
/// @return the field; nothing when it is absent or breaks its rule
[[nodiscard]] std::optional<PresenceUnitSync> presence_unit_sync(std::span<const uint8_t> record);

/// Reads a record's differs-from-known flag, without allocating.
///
/// The flag is set when a file of the base game or of a rule-changing
/// expansion the machine plays is not a known hash, or a stray archive lies
/// in such a bundle's folder.
///
/// @param record the record, type byte first
/// @return true when the bundles field is there, keeps its rule, and has the flag set
[[nodiscard]] bool presence_files_differ(std::span<const uint8_t> record) noexcept;

/// Tells whether a record says its machine plays known files, without allocating.
///
/// @param record the record, type byte first
/// @return true when the bundles field is there, keeps its rule, and has
///         the differs-from-known flag clear
[[nodiscard]] bool presence_files_known(std::span<const uint8_t> record) noexcept;

/// Compares the bundles fields of two records, without allocating.
///
/// An expansion `presence_compares_expansion` passes over is ignored, and
/// the expansions are a set. Either side's
/// differs-from-known flag makes them differ, including when both are set.
/// A record that omits the field, or whose field broke its rule, makes the
/// result unknown: the caller does not treat that as a difference.
///
/// @param first_record one record, type byte first; empty is unknown
/// @param second_record the other record
/// @return unknown, same or differs
[[nodiscard]] PresenceContentMatch presence_content_match(
    std::span<const uint8_t> first_record, std::span<const uint8_t> second_record
) noexcept;

/// Tells whether two machines play different mods, without allocating.
///
/// Mods are the same when their ids and versions are; the packaging
/// revision is not compared. A record without the mod field plays no mod.
///
/// @param first_record one record, type byte first
/// @param second_record the other record
/// @return true when they differ; false when a record is empty or not
///         well-framed
[[nodiscard]] bool presence_mods_differ(
    std::span<const uint8_t> first_record, std::span<const uint8_t> second_record
) noexcept;

/// Names how a player's bundles differ from the host's.
///
/// Music is ignored. The result is not comparable when either record omits
/// the field. It may allocate.
///
/// @param player the player's record
/// @param host the host's record
/// @return the gap
[[nodiscard]] PresenceContentGap
presence_content_gap(const PresenceRecord& player, const PresenceRecord& host);

/// Writes the canonical bytes of a record's bundles, for the integrity digest.
///
/// Empty, and `written` zero, when the record has no bundles field, so a
/// digest that appends these bytes is unchanged. Otherwise: the base game,
/// a zero, each rule-changing expansion in lexicographic order each ended
/// by a zero, one more zero, then a byte 1 when differs-from-known is set
/// and 0 otherwise. Music is left out. Duplicates are left out.
///
/// @param record the record
/// @param[out] out storage for the bytes
/// @param capacity bytes available at out
/// @param[out] written how many bytes were written
/// @return ok; bad_argument for a null pointer or a bundles value outside
///         its rule; buffer_too_small
[[nodiscard]] WireError presence_content_identity(
    const PresenceRecord& record, uint8_t* out, std::size_t capacity, std::size_t* written
) noexcept;

/// Writes the value of a map-pack field, tag 0x40, without its field header.
///
/// @param pack the map pack
/// @param[out] out storage for the value
/// @param capacity bytes available at out
/// @param[out] written the value's length
/// @return ok; bad_argument for a null pointer or a value outside its rule;
///         buffer_too_small
[[nodiscard]] WireError encode_presence_map_pack(
    const PresenceMapPack& pack, uint8_t* out, std::size_t capacity, std::size_t* written
) noexcept;

/// Adds a field to a well-framed presence record and fixes its length word.
///
/// The field is written at the record's end. A result past 1024 bytes, or
/// past capacity, is refused and the record is left unchanged.
///
/// @param[in,out] record the record, type byte first
/// @param size the record's length before the field is added
/// @param capacity bytes available at record
/// @param tag the field's tag
/// @param value the field's value
/// @param[out] written the record's length after the field is added
/// @return ok; bad_argument for a null pointer, a value of more than 65535
///         bytes, or a record that is not well-framed; buffer_too_small
[[nodiscard]] WireError append_presence_field(
    uint8_t* record,
    std::size_t size,
    std::size_t capacity,
    PresenceTag tag,
    std::span<const uint8_t> value,
    std::size_t* written
) noexcept;

/// Writes the value of a computer-brains field, tag 0x43, without its field header.
///
/// The value is a count and that many whole items, in order, as many as fit
/// in `capacity` and never more than ten. A name, version or level longer
/// than its limit is cut at a UTF-8 character boundary. An id or a level id
/// is not cut. `sent` is how many items were written. The count byte is that
/// number, not the size of `brains`.
///
/// @param brains the computer players that play a brain, in the order to send
/// @param[out] out storage for the value
/// @param capacity bytes available at out
/// @param[out] written the value's length
/// @param[out] sent how many items were written
/// @return ok; bad_argument for a null pointer, an empty list, or an item
///         outside its rule; buffer_too_small when not even one item fits
[[nodiscard]] WireError encode_presence_brains(
    std::span<const PresenceBrain> brains,
    uint8_t* out,
    std::size_t capacity,
    std::size_t* written,
    std::size_t* sent
) noexcept;

/// Reads the value of a computer-brains field, tag 0x43.
///
/// A value that breaks the field's rule is left out: a count outside 1 to
/// 10, an id or a level id that is not kebab, an empty name or level, a
/// version or a text that is not well-formed, a flag bit past 0, bytes left
/// over, or a value cut short. The read never looks past `value`. A broken
/// value does not refuse the record it was found in; the caller leaves the
/// field out.
///
/// @param value the field's value, without its header
/// @return the items, or nothing when the value breaks the rule
[[nodiscard]] std::optional<std::vector<PresenceBrain>>
decode_presence_brains(std::span<const uint8_t> value);

/// Writes the value of a mutator-part field, tag 0x51, without its field header.
///
/// The value is the loadout digest, `first`, and as many whole mutators from
/// that position as fit in `capacity`. `sent` is how many were written.
///
/// @param loadout the loadout the part is drawn from
/// @param first the position of the first mutator to write
/// @param[out] out storage for the value
/// @param capacity bytes available at out
/// @param[out] written the value's length
/// @param[out] sent how many mutators were written
/// @return ok; bad_argument for a null pointer, a `first` at or past the
///         loadout's mutator count or past 31, or a mutator outside its
///         rule; buffer_too_small when not even one mutator fits
[[nodiscard]] WireError encode_presence_mutator_part(
    const PresenceMutators& loadout,
    uint8_t first,
    uint8_t* out,
    std::size_t capacity,
    std::size_t* written,
    uint8_t* sent
) noexcept;

/// Reads the first mutators field's fixed part, without allocating.
///
/// The mutators after the fixed part are not read. A record with no mutators
/// field, a field shorter than the fixed part, or a fixed part outside its
/// rule answers nothing.
///
/// @param record the record, type byte first; null is nothing
/// @param size its length in bytes
/// @return the state, or nothing
[[nodiscard]] std::optional<PresenceMutatorsState>
presence_mutators_state(const uint8_t* record, std::size_t size) noexcept;

/// Folds one host record into an assembly of its loadout.
///
/// A record with no mutators field empties the assembly. A mutators field
/// whose digest or total differs from the assembly starts it again from
/// that field's mutators. Mutators and a part of the same digest are added
/// where they continue the list: a part whose `first` is past the count
/// already held is ignored, and items already held are skipped. Anything
/// else is ignored. The assembly is never longer than `total`.
///
/// @param[in,out] assembly the loadout so far
/// @param host one host record
/// @return true when the assembly changed
[[nodiscard]] bool
presence_assembly_take(PresenceLoadoutAssembly& assembly, const PresenceRecord& host);

/// Tells whether every mutator of the loadout has arrived.
///
/// @param assembly the loadout so far
/// @return true when `total` is not 0 and every position has a mutator
[[nodiscard]] bool presence_assembly_whole(const PresenceLoadoutAssembly& assembly) noexcept;

/// Writes the clash mode of each mutator in a host's list.
///
/// Bit n of `mask` set writes Add at position n; a clear bit writes Replace.
/// A reader that has the loadout and this mask builds each entry's mode from
/// the byte written here. A mask that sets a bit at or past `count` is
/// refused and `modes` is left unchanged.
///
/// @param mask the 0x52 value
/// @param count how many mutators the list names, 1 to 32
/// @param[out] modes one mode per position; `count` entries
/// @return ok; bad_argument for a null pointer, a count outside 1 to 32, or
///         a bit at or past `count`
[[nodiscard]] WireError
presence_clash_modes(uint32_t mask, uint8_t count, PresenceClashMode* modes) noexcept;

} // namespace oa::netgame
