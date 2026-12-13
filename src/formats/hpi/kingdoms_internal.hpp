// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The signature key a Kingdoms folder may hold. The public archive reader
// does not expose it; discovery asks whether an archive's signature matches.
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

namespace oa::hpi_detail {

/// Whether a key file turns signature checks on.
enum class KeyState : uint8_t {
    inactive,  ///< missing, empty, or a word of zero: every archive may mount
    malformed, ///< present, but not a key of four integers
    active,    ///< signatures are checked
};

/// The four integers of a key file, when the file turns checks on.
struct SignatureKey {
    KeyState state{KeyState::inactive};
    /// Modulus, subgroup order, generator and public value, little-endian limbs.
    std::vector<uint32_t> modulus;
    std::vector<uint32_t> order;
    std::vector<uint32_t> generator;
    std::vector<uint32_t> public_value;
    /// Byte length of one half of a signature.
    int half{};
};

/// Most bytes a key file may hold. A larger file is malformed and is not mixed.
inline constexpr std::size_t SignatureKeyByteLimit = 4096;

/// Most bytes of one integer in a key. A longer integer is malformed.
inline constexpr std::size_t SignatureIntegerByteLimit = 256;

/// Reads a key file's bytes.
///
/// A buffer longer than SignatureKeyByteLimit is malformed before it is
/// mixed. An empty buffer, or one whose mix word is zero, is inactive. A
/// buffer that is not a sequence of four integers, or whose integers are
/// longer than SignatureIntegerByteLimit, is malformed.
///
/// @param bytes the file
/// @return the key
[[nodiscard]] SignatureKey load_signature_key(std::span<const uint8_t> bytes);

/// Tells whether an archive's signature matches an active key.
///
/// @param key an active key
/// @param archive the archive file
/// @return true when the signature matches
[[nodiscard]] bool signature_accepts(const SignatureKey& key, const std::filesystem::path& archive);

} // namespace oa::hpi_detail
