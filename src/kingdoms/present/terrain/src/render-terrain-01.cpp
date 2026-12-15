// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/terrain/sections.hpp"

#include "oa/kingdoms/present/core.hpp"

namespace oa::kingdoms::present::terrain {

oa_ref32 render_note_terrain_gap(oa_ref32, core::ImageBuffers&, const core::PictureAccess&) {
    core::not_implemented(__func__);
}

std::span<const std::string_view> sections_not_implemented() noexcept {
    static constexpr std::string_view names[] = {
        "render_load_terrain_section",
        "render_note_terrain_gap",
    };
    return names;
}

} // namespace oa::kingdoms::present::terrain
