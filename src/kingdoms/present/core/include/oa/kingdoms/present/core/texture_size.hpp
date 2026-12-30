// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The texture size a renderer accepts.
#pragma once

#include "oa/base/geometry.hpp"
#include "oa/kingdoms/core/ui.h"

#include <cstdint>

namespace oa::kingdoms::present::core {

struct HandlerDrawHooks;

/// Fits a surface to the active renderer's size and aspect limits.
/// @param draw required holder, acquire, query_value and leave operations
/// @param width requested width in pixels
/// @param height requested height in pixels
/// @param[out] width_out adjusted width in pixels
/// @param[out] height_out adjusted height in pixels
/// @quirk The aspect limit uses integer division and can raise a side past its maximum.
void render_round_surface_extent(
    const HandlerDrawHooks& draw,
    int32_t width,
    int32_t height,
    int32_t& width_out,
    int32_t& height_out
);

} // namespace oa::kingdoms::present::core
