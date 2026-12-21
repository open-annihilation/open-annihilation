// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "crest.hpp"

namespace oa::boneyards::kingdoms_ui_screens_by_houses {

uint32_t pack_crest(const kingdoms_crusades::Crest& crest) noexcept {
    const auto bits = [](int32_t value, uint32_t mask, int shift) {
        return (static_cast<uint32_t>(value) & mask) << shift;
    };
    return bits(crest.icon, 0xff, 0) | bits(crest.icon_colour, 0xf, 8) |
           bits(crest.shape, 0xff, 12) | bits(crest.primary, 0xf, 20) |
           bits(crest.secondary, 0xf, 24);
}

int32_t crest_shown(int32_t value, int32_t last, int32_t place) noexcept {
    const int32_t shown = last - value + place;
    if (shown < 0)
        return shown + last + 1;
    return shown > last ? shown - last - 1 : shown;
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_houses
