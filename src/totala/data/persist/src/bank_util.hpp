// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Small helpers shared by the persistence sources.
#pragma once

#include "oa/base/bytes.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace oa::data::persist::detail {

/// Copies a NUL-terminated text into a block allocated with malloc.
///
/// @param text the text to copy
/// @return the copy, which the caller frees with free; null when allocation fails
inline char* duplicate(const char* text) {
    const std::size_t length = std::strlen(text) + 1;
    auto* copy = static_cast<char*>(std::malloc(length));
    if (copy != nullptr)
        std::memcpy(copy, text, length);
    return copy;
}

// Little-endian fields of save files and banks.
using base::bytes::load_le16;
using base::bytes::load_le32;
using base::bytes::store_le16;
using base::bytes::store_le32;

} // namespace oa::data::persist::detail
