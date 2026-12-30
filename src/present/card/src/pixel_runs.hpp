// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Triangles cut into the runs of pixels a renderer that keeps fractions
// fills, for one that drops them.
#ifndef OA_APP_CARD_PIXEL_RUNS_HPP
#define OA_APP_CARD_PIXEL_RUNS_HPP

#include "oa/present/card.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace oa::present::card {

/// The page a run's texels are read from; no edge without a page.
struct RunPage {
    uint32_t width{};
    uint32_t height{};
};

/// Appends the pixels whose centre lies in each triangle, an edge along the
/// top or the left of one taking the centres on it, as rectangles a pixel
/// high of one texel and one colour each: those the triangle has at the
/// first pixel's centre. Their corners are whole pixels and whole texels, so
/// that no renderer has a fraction to drop. In a target with several samples
/// along each axis of a pixel the pixels cut are the target's own: a
/// rectangle is one sample high and its corners lie on whole samples, so
/// that an edge is smoothed when the target is reduced.
///
/// @param vertices the vertices the indices name
/// @param indices three to a triangle
/// @param page the page the texture coordinates are shares of
/// @param within the pixels of the target that may be written
/// @param samples the target's samples along each axis of a pixel, above 0
/// @param[in,out] runs the rectangles, four vertices each
/// @param[in,out] run_indices six to a rectangle
void append_pixel_runs(
    std::span<const Vertex> vertices,
    std::span<const Index> indices,
    RunPage page,
    const Rect& within,
    uint32_t samples,
    std::vector<Vertex>& runs,
    std::vector<Index>& run_indices
);

} // namespace oa::present::card

#endif
