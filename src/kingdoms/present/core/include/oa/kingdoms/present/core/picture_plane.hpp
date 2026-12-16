// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/present/core/render_core_01.hpp"

namespace oa::kingdoms::present::core {

/// Allocates a picture and its raw indexed pixels together, retaining the colour key.
/// @param name allocation label
/// @param width columns, fitting an unsigned 16-bit field
/// @param height rows, fitting an unsigned 16-bit field
/// @param access names the first pixel
/// @param allocate provides a header with an initialized key followed by the pixel plane
/// @param context allocator state
/// @return the start of the block or null on an invalid size or allocation failure
[[nodiscard]] Picture* render_alloc_picture_plane(
    const char* name,
    int32_t width,
    int32_t height,
    const PictureAccess& access,
    SurfaceAllocator allocate,
    void* context
);

} // namespace oa::kingdoms::present::core
