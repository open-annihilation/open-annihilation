// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The graphics handler, the cursor, and the brush. The registered names are the ones that have no body yet.

#include "oa/kingdoms/present/core.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <iterator>
#include <string_view>

namespace {

constexpr std::string_view k_names[] = {
    "GraphicsHandler::draw_frame",
    "GraphicsHandler::fill_quad",
    "CursorInterface::construct",
    "CursorHandler::destroy",
    "CursorHandler::load",
    "CursorHandler::release",
    "CursorHandler::add_ref",
    "CursorHandler::read_entry",
    "CursorHandler::write_entry",
    "CursorHandler::set_active",
    "BrushHandler::construct",
    "BrushHandler::destroy",
    "BrushHandler::alloc_color",
    "BrushHandler::fill_rect",
    "BrushHandler::free_color",
    "BrushHandler::read_color",
    "BrushHandler::write_color",
};

} // namespace

void check_render_core_07() {
    const auto names = oa::kingdoms::present::core::pending_render_core_07();
    OA_CHECK(names.size() == std::size(k_names));
    const std::size_t count = names.size() < std::size(k_names) ? names.size() : std::size(k_names);
    for (std::size_t i = 0; i < count; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_names[i]);
    }
}
