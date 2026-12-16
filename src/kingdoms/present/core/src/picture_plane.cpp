// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core/picture_plane.hpp"

#include "oa/kingdoms/present/core.hpp"
#include "oa/present/drawing/picture_plane.hpp"

#include <limits>
#include <utility>

namespace oa::kingdoms::present::core {

Picture* render_alloc_picture_plane(
    const char* name,
    int32_t width,
    int32_t height,
    const PictureAccess& access,
    SurfaceAllocator allocate,
    void* context
) {
    constexpr auto maximum = std::numeric_limits<uint16_t>::max();
    if (width < 0 || height < 0 || width > maximum || height > maximum)
        return nullptr;
    if (!allocate || !access.refer)
        not_implemented("picture plane storage");
    return oa::present::drawing::create_picture_plane(
        static_cast<uint16_t>(width), static_cast<uint16_t>(height), [&](std::size_t bytes) {
            auto* picture = static_cast<Picture*>(allocate(context, name, sizeof(Picture) + bytes));
            return std::pair{picture, picture ? access.refer(access.context, picture + 1) : 0u};
        }
    );
}

} // namespace oa::kingdoms::present::core
