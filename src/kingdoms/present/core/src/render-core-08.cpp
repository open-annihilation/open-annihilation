// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Image slots and the fire surface. A call names the routine and ends the program.

#include "oa/kingdoms/present/core/render_core_08.hpp"

namespace oa::kingdoms::present::core {

namespace {

constexpr std::string_view k_pending[] = {
    "ImageHandler::construct",
    "ImageHandler::destroy",
    "render_clear_image_slot",
    "ImageHandler::load",
    "ImageHandler::release",
    "ImageHandler::add_ref",
    "ImageHandler::read_entry",
    "ImageHandler::write_entry",
    "ImageHandler::load_joined",
    "render_image_slot_dword",
    "render_visit_live_image_slots",
    "SurfaceHandler::init",
    "FireSurfHandler::destroy",
};

} // namespace

std::span<const std::string_view> pending_render_core_08() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::present::core
