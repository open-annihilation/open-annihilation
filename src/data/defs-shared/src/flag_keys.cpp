// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/defs_shared/flag_keys.hpp"

namespace oa::data::defs_shared {

uint32_t read_flags(
    const formats::tdf::Block* block, std::span<const FlagKey> keys, uint32_t word
) noexcept {
    for (const FlagKey& flag : keys)
        word = with_flag(word, flag.mask, formats::tdf::get_int(block, flag.key, flag.fallback));
    return word;
}

} // namespace oa::data::defs_shared
