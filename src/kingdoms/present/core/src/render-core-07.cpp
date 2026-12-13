// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The graphics handler, the cursor, and the brush. A call names the routine and ends the program.

#include "oa/kingdoms/present/core/render_core_07.hpp"

namespace oa::kingdoms::present::core {

namespace {

constexpr std::string_view k_pending[] = {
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

std::span<const std::string_view> pending_render_core_07() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::present::core
