// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The checksum of a unit's script file. The definition is the caller's: each
// game keeps its own record size and its own place for the identity word.
// The caller supplies the script version and the bytes to hash, after any
// correction that caller applies.
#pragma once

#include "oa/formats/tdf.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace oa::sim::script_checksum {

/// Bytes of one script file, as the caller prepared them for the hash.
struct ScriptFile {
    /// First byte. Unused when `size` is 0.
    const uint8_t* data{};
    /// Byte count.
    std::size_t size{};
    /// Set when the caller read a file. Clear leaves the identity word unchanged.
    bool present{};
};

/// Hashes one file into four byte lanes.
///
/// Lanes, low byte first: sum of bytes, xor of bytes, sum of (index ^ byte),
/// xor of the low 8 bits of (index + byte). The index is taken modulo 256.
/// An empty file hashes to 0.
///
/// @param bytes the file
/// @return the hash; 0 when the file is empty or longer than a positive int32
/// @quirk The length test is signed, so a length that does not fit a positive
///        int32 hashes to 0.
[[nodiscard]] inline uint32_t file_hash(std::span<const uint8_t> bytes) noexcept {
    if (bytes.empty() ||
        bytes.size() > static_cast<std::size_t>(std::numeric_limits<int32_t>::max()))
        return 0;
    return oa::formats::tdf::buffer_hash(bytes.data(), static_cast<int32_t>(bytes.size()));
}

/// Folds a script file's hash into the definition's identity word.
///
/// When the word is already set, it is left as it is and `fetch` is not
/// called. Otherwise `fetch` is called with the unit's name and
/// `script_version`. The version is only passed on to `fetch`; it is not
/// mixed into the hash. A file that was not read leaves the word at 0. A file
/// that was read stores the word exclusive-or the file's hash, reading the
/// word again at that step.
///
/// `Definition` provides `unit_name` (the unit's name), `identity` (the stored
/// word) and `store_identity`. `Fetch` is called as
/// `fetch(definition.unit_name(), script_version)` and returns a `ScriptFile`
/// whose bytes stay valid through the call.
///
/// @tparam Definition the caller's unit definition
/// @tparam Fetch reads the script for a name and a script version
/// @param[in,out] definition the definition whose identity word may change
/// @param script_version the script version the caller accepts; passed to `fetch`
/// @param fetch reads the file and applies any correction that caller owns
template <class Definition, class Fetch>
void fold_script_checksum(Definition& definition, uint32_t script_version, Fetch&& fetch) {
    if (definition.identity() != 0)
        return;
    const ScriptFile file = fetch(definition.unit_name(), script_version);
    if (!file.present)
        return;
    const uint32_t hash = file_hash(std::span<const uint8_t>(file.data, file.size));
    definition.store_identity(definition.identity() ^ hash);
}

} // namespace oa::sim::script_checksum
