// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Overlay picture: projection and pixel fill. A call names the routine and ends the program.

#include "oa/kingdoms/ui/hud/picture.hpp"

namespace oa::kingdoms::ui::hud {
namespace {

constexpr std::string_view k_pending[] = {
    "ui_hud_project_overlay_point", // Projects one overlay point into the picture.
};

} // namespace

std::span<const std::string_view> not_implemented_picture() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::hud
