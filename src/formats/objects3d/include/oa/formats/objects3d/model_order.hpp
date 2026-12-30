// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The source-height order that a 3DO piece keeps throughout a match.
#pragma once

#include "oa/formats/objects3d.hpp"

namespace oa::formats::objects3d {

/// Averages a face's original vertex heights in signed 16.16 units.
/// @param vertices piece vertices in file orientation
/// @param corners unsigned indices into those vertices
/// @return truncated mean, or zero for no corners
/// @quirk The sum wraps to 32 bits before division. A missing vertex contributes zero.
[[nodiscard]] inline int32_t
mean_vertex_y(std::span<const FixedVector3> vertices, std::span<const uint16_t> corners) noexcept {
    const auto count = static_cast<int32_t>(corners.size());
    if (count == 0)
        return 0;
    uint32_t sum = 0;
    for (const uint16_t index : corners)
        if (index < vertices.size())
            sum += static_cast<uint32_t>(vertices[index].y);
    return static_cast<int32_t>(sum) / count;
}

/// Puts a valid selection first and stably orders the remaining faces by mean height.
/// @param count faces in this piece
/// @param selection selection index or -1
/// @param height returns the signed mean of the face currently in a slot
/// @param exchange swaps two whole faces or their positions in a drawing order
/// @return whether the selection now occupies slot zero
/// @quirk With no selection, slot zero still stays out of the sort.
template <class Height, class Exchange>
bool order_piece_faces(uint32_t count, int32_t selection, Height height, Exchange exchange) {
    const bool selected = selection >= 0 && static_cast<uint32_t>(selection) < count;
    if (selected)
        exchange(0, static_cast<uint32_t>(selection));
    if (count < 3)
        return selected;
    bool swapped;
    do {
        swapped = false;
        for (uint32_t i = 1; i + 1 < count; ++i) {
            const int32_t here = height(i);
            const int32_t next = height(i + 1);
            if (next < here) {
                exchange(i, i + 1);
                swapped = true;
            }
        }
    } while (swapped);
    return selected;
}

} // namespace oa::formats::objects3d
