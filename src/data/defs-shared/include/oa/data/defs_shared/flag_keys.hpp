// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// On/off keys of a definition file read into the bits of a flag word. Each
// game keeps its own table of keys.
#pragma once

#include "oa/formats/tdf.hpp"

#include <cstdint>
#include <span>

namespace oa::data::defs_shared {

/// One integer key whose lowest bit switches a flag.
struct FlagKey {
    const char* key{};
    uint32_t mask{};    ///< bits set when the value is odd, cleared when it is even
    int32_t fallback{}; ///< value used when the key is absent
};

/// Sets or clears the bits of a mask by the lowest bit of a value.
///
/// @param word flag word to start from
/// @param mask bits to replace
/// @param value set when odd, clear when even
/// @return the changed word; bits outside `mask` are kept
[[nodiscard]] constexpr uint32_t with_flag(uint32_t word, uint32_t mask, int32_t value) noexcept {
    return (static_cast<uint32_t>(value) & 1u) != 0 ? word | mask : word & ~mask;
}

/// Reads every key of a table into a flag word, in table order.
///
/// @param block section that holds the keys; null gives every key its fallback
/// @param keys game-specific table of keys
/// @param word flag word to start from
/// @return the changed word; bits no key names are kept
[[nodiscard]] uint32_t
read_flags(const formats::tdf::Block* block, std::span<const FlagKey> keys, uint32_t word) noexcept;

} // namespace oa::data::defs_shared
