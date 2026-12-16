// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstddef>
#include <cstdint>

namespace oa::present::drawing {

/// Makes a raw indexed picture with its allocation's colour key.
/// @param width columns per row
/// @param height rows in the picture
/// @param allocate receives the plane's byte count and returns the header and pixel reference
/// @return the header, or null when allocation failed
template <class Allocate>
[[nodiscard]] auto create_picture_plane(uint16_t width, uint16_t height, Allocate allocate) {
    auto [picture, data] = allocate(static_cast<std::size_t>(width) * height);
    if (picture) {
        const auto key = picture->key;
        *picture = {};
        picture->key = key;
        picture->width = width;
        picture->height = height;
        picture->data = data;
    }
    return picture;
}

} // namespace oa::present::drawing
