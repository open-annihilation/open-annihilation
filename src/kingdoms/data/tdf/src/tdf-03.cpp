// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Document helpers grouped with definition text. The path cut writes one terminator.

#include "oa/kingdoms/data/tdf.hpp"

#include <cstdint>

namespace oa::kingdoms::data::tdf::document {

char* cut_path_at_last_dot(char* path) noexcept {
    uint32_t length = 0;
    while (path[length] != '\0') {
        ++length;
    }
    int32_t index = static_cast<int32_t>(length);
    if (index >= 0) {
        while (path[index] != '.') {
            --index;
            if (index < 0) {
                return path;
            }
        }
        path[index] = '\0';
    }
    return path;
}

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::data::tdf::document
