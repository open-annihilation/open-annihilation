// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A loaded-surface log, packed nodes and bounds, and palette runs. The registered names are the ones that have no body yet.

#include "oa/kingdoms/present/core.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <iterator>
#include <string_view>

namespace {

constexpr std::string_view k_names[] = {
    "render_log_loaded_surface",
    "render_relocate_packed_node",
    "render_packed_node_size",
    "render_accumulate_bounds",
    "render_copy_palette_run",
    "render_scale_palette",
    "render_build_alpha_table",
};

} // namespace

void check_render_core_04() {
    const auto names = oa::kingdoms::present::core::pending_render_core_04();
    OA_CHECK(names.size() == std::size(k_names));
    const std::size_t count = names.size() < std::size(k_names) ? names.size() : std::size(k_names);
    for (std::size_t i = 0; i < count; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_names[i]);
    }
}
