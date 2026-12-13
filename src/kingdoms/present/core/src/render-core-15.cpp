// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The renderer factory and the software backend's mode, present, and row copies. A call names the routine and ends the program.

#include "oa/kingdoms/present/core/render_core_15.hpp"

namespace oa::kingdoms::present::core {

namespace {

constexpr std::string_view k_pending[] = {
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

std::span<const std::string_view> pending_render_core_15() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::present::core
