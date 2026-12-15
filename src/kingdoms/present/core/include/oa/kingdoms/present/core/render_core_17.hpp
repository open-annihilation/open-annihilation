// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Software frame drawing, texture ownership and frame statistics.
#pragma once

#include "oa/kingdoms/present/core/render_core_16.hpp"

#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

/// Lists the software drawing operations awaiting implementation.
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> pending_render_core_17() noexcept;

/// One clipped draw. A paired writer may transfer two adjacent samples together.
struct SoftwareSpan {
    surface::Frame& frame;
    const SoftwareTexture& texture;
    blit::Draw draw{};
    bool paired{};
};

/// Returns the sides of the clip outside which the point lies.
/// @param frame source of the exclusive clip rectangle
/// @param x column in pixels
/// @param y row in pixels
/// @return left, right, top and bottom in bits zero through three
[[nodiscard]] uint32_t render_clip_outcode(const surface::Frame& frame, int32_t x, int32_t y);

/// Clips a segment in place, moving the first outside endpoint first.
/// @param frame source of the exclusive clip rectangle
/// @param[in,out] x first column in pixels
/// @param[in,out] y first row in pixels
/// @param[in,out] u last column in pixels
/// @param[in,out] v last row in pixels
/// @return true if the segment is rejected, possibly after moving an endpoint
[[nodiscard]] bool
render_clip_segment(const surface::Frame& frame, int32_t& x, int32_t& y, int32_t& u, int32_t& v);

} // namespace oa::kingdoms::present::core
