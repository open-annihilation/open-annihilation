// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Image slots and the fire surface. The registered names are the ones that have no body yet.

#include "oa/kingdoms/present/core.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <iterator>
#include <string_view>

namespace {

constexpr std::string_view k_names[] = {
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

void check_render_core_08() {
    const auto names = oa::kingdoms::present::core::pending_render_core_08();
    OA_CHECK(names.size() == std::size(k_names));
    const std::size_t count = names.size() < std::size(k_names) ? names.size() : std::size(k_names);
    for (std::size_t i = 0; i < count; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_names[i]);
    }
}
