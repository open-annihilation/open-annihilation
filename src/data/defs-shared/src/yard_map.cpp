// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/defs_shared/yard_map.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::data::defs_shared {

void compile_yard_map(
    std::string_view text, int16_t width, int16_t height, uint8_t* cells, const YardCodes& codes
) noexcept {
    if (width <= 0 || height <= 0 || cells == nullptr)
        return;
    std::size_t cursor = 0;
    uint32_t written = 0;
    for (int32_t z = 0; z < height; ++z) {
        int32_t x = 0;
        while (x < width) {
            if (cursor >= text.size() || text[cursor] == '\0')
                return;
            bool recognised = false;
            for (const YardCode& code : codes.entries) {
                if (code.symbol == text[cursor]) {
                    cells[written] = code.cell;
                    recognised = true;
                    break;
                }
            }
            if (!recognised) {
                ++cursor;
                continue;
            }
            ++x;
            ++written;
            if (cursor + 1 < text.size() && text[cursor + 1] != '\0')
                ++cursor;
        }
    }
}

} // namespace oa::data::defs_shared
