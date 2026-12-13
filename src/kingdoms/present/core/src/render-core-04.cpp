// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A loaded-surface log, packed nodes and bounds, and palette runs. A call names the routine and ends the program.

#include "oa/kingdoms/present/core/render_core_04.hpp"

namespace oa::kingdoms::present::core {

namespace {

constexpr std::string_view k_pending[] = {
    "render_log_loaded_surface",
    "render_relocate_packed_node",
    "render_packed_node_size",
    "render_accumulate_bounds",
    "render_copy_palette_run",
    "render_scale_palette",
    "render_build_alpha_table",
};

} // namespace

std::span<const std::string_view> pending_render_core_04() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::present::core
