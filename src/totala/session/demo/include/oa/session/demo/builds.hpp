// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The builds in a TA recording, read from its start-build and finish records
// without loading the map or starting a match. Unit names are the caller's
// table. The packet layer and the match pump's admission are playback's, so
// a create is stamped on the tick playback would apply it.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace oa::session::demo {

/// One unit type of the table a build list is read against.
///
/// Index 0 is the empty type. Index n is the type a create record names,
/// after the catalog has dropped the types the recording did not keep and
/// sorted the rest by name, as playback numbers them.
struct BuildUnitType {
    uint32_t fbi_hash{}; ///< UnitDef.fbi_hash
    std::string name{};  ///< UnitDef.unit_name; empty prints the index
    /// How a 0x2c delta for this type is laid out: 0 none, 1 ground, 2 air.
    uint8_t movement{};
    /// True when the unit's definition sets isfeature. A builder link that
    /// finishes it removes the unit, so the build has no finish tick.
    bool feature{};
};

/// One player of a build list, in the recording's player order.
struct BuildPlayer {
    uint8_t slot{};     ///< index in that order
    std::string side{}; ///< arm, core, watcher, or the side number
    uint8_t colour{};   ///< the lobby colour, or the player chunk's colour
    std::string name{}; ///< the player name, decoded to UTF-8
};

/// One build a start-build record opened.
///
/// The start tick is the tick playback applies the create record. The finish
/// tick is the later tick the unit first stands finished, as a playback
/// export's finished line, and is absent when the records never finish it.
/// The builder is the first builder-link record of that unit, or 0 when
/// there is none. A unit that appears only from a full record is not a build.
struct BuildLine {
    uint32_t start_tick{};
    std::optional<uint32_t> finish_tick{};
    uint8_t player{};   ///< BuildPlayer.slot of the owner
    uint16_t unit{};    ///< the built unit's id
    uint16_t builder{}; ///< the builder's id; 0 when none was linked
    std::string type{}; ///< the type's name, or its index in decimal
    int32_t x{};        ///< build position, whole world units
    int32_t z{};
};

/// The builds read from a recording, or why they were not.
///
/// A unit table that is not the recording's sets `refusal` and
/// `table_mismatch`, and leaves `builds` empty. A file that is not a TA
/// recording, or whose header is cut off before the unit checks end, sets
/// `refusal` and leaves `truncated` clear. A recording cut off after that
/// head, mid-record, sets `truncated` and still keeps every build before the
/// cut. Any other refusal leaves `builds` empty and `truncated` clear.
struct BuildReport {
    std::string map{};    ///< the map name, decoded to UTF-8
    uint64_t length_ms{}; ///< the last whole packet's recorder clock, milliseconds
    std::vector<BuildPlayer> players{};
    std::vector<BuildLine> builds{};
    bool truncated{};
    uint64_t truncated_at{}; ///< file offset of a cut after the head
    std::string refusal{};
    bool table_mismatch{};
};

/// Reads the unit-check keys a recording's table is judged by.
///
/// Verdicts keep the types both sides agreed. Without verdicts the keys are
/// the recorder's subtype-2 list, or every key when that list is empty.
/// A file that is not a recording, or a head cut off before the unit checks
/// end, sets `refusal`.
struct RecordedUnitKeys {
    std::vector<uint32_t> hashes{};
    bool verdicts{}; ///< true when the hashes are the agreed verdicts
    std::string refusal{};
};

/// Reads a recording file's unit-check keys without playing it.
///
/// @param path the `.tad` or `.ted`
/// @return the keys, or a refusal naming the file
[[nodiscard]] RecordedUnitKeys demo_recorded_unit_keys(const std::filesystem::path& path);

/// Reads every build in a recording without loading its map or starting a match.
///
/// Create records open a build and builder-link records name the builder and
/// can finish the unit, as playback's replication does. A unit-state record
/// can finish a build sooner. The unit table is compared with the recording's
/// unit-check keys by the same rule as `--demo-unit-table strict`, and a
/// table that differs uses `demo_unit_table_text`. A file cut off after the
/// head keeps the builds before the cut and reports the offset.
///
/// @param recording the file bytes
/// @param unit_table the game's unit table, index 0 the empty type
/// @return the builds, a truncation, or a refusal
[[nodiscard]] BuildReport
demo_list_builds(std::span<const uint8_t> recording, std::span<const BuildUnitType> unit_table);

/// Reads every build in a recording file without loading its map.
///
/// @param path the `.tad` or `.ted`
/// @param unit_table the game's unit table, index 0 the empty type
/// @return the builds, a truncation, or a refusal naming the file
[[nodiscard]] BuildReport
demo_list_builds(const std::filesystem::path& path, std::span<const BuildUnitType> unit_table);

/// Writes a build report as text, or as JSON Lines.
///
/// Text is one `map` line, one `length` line, one `player` line each, then
/// one `start` line per build. A cut after the head adds a last line
/// `truncated at offset N`. JSON Lines is one `{"kind":"header"}` object,
/// one `{"kind":"build"}` object per build, and, when the recording is cut
/// after the head, a last `{"kind":"truncated","offset":N}` object. A refusal
/// writes nothing: the caller prints it.
///
/// @param report the report
/// @param as_json true for JSON Lines
/// @return the text, ending in a newline when it is not empty
[[nodiscard]] std::string demo_builds_text(const BuildReport& report, bool as_json);

} // namespace oa::session::demo
