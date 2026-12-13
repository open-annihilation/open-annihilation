// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The renderer factory and the software backend's mode, present, and row copies. The registered names are the ones that have no body yet.

#include "oa/kingdoms/present/core.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <iterator>
#include <string_view>

namespace {

constexpr std::string_view k_names[] = {
    "RendererFactory::set_mask",      "RendererFactory::create_backend",
    "RendererFactory::create_sized",  "render_build_texture",
    "render_release_flagged_pair",    "SoftwareBackend::construct",
    "SoftwareBackend::destroy",       "render_log_blend_mode",
    "SoftwareBackend::set_mode_flag", "SoftwareBackend::set_size",
    "SoftwareBackend::query_value",   "render_enum_display_modes",
    "SoftwareBackend::enum_modes",    "render_append_sized_mode",
    "SoftwareBackend::present",       "SoftwareBackend::write_bmp",
    "SoftwareBackend::read_rect",     "SoftwareBackend::copy_rows",
    "SoftwareBackend::convert_rows",
};

} // namespace

void check_render_core_15() {
    const auto names = oa::kingdoms::present::core::pending_render_core_15();
    OA_CHECK(names.size() == std::size(k_names));
    const std::size_t count = names.size() < std::size(k_names) ? names.size() : std::size(k_names);
    for (std::size_t i = 0; i < count; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_names[i]);
    }
}
