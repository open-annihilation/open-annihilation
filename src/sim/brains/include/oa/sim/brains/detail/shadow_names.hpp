// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once
#include <cstring>
#include <cstdint>

namespace oa::sim::brains {
inline constexpr uint32_t name_limit = 16;

/// Copies a section name into a fixed log field.
inline void copy_name(char* out, const char* text) noexcept {
    uint32_t index = 0;
    if (text != nullptr) {
        while (text[index] != '\0' && index + 1 < name_limit) {
            out[index] = text[index];
            ++index;
        }
    }
    out[index] = '\0';
}

/// Compares two log names, treating a missing name as unequal.
inline bool same_name(const char* left, const char* right) noexcept {
    if (left == nullptr || right == nullptr)
        return left == right;
    return std::strcmp(left, right) == 0;
}

} // namespace oa::sim::brains
