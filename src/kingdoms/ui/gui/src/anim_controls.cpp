// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// AnimButton, AnimStatic. These routines have no body yet.

#include "oa/kingdoms/ui/gui/anim_controls.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "gui_bind_user_chat",    // Bind user chat.
    "AnimButton::construct", // AnimButton: construct.
    "AnimButton::construct", // AnimButton: construct.
    "AnimStatic::construct", // AnimStatic: construct.
};

} // namespace

std::span<const std::string_view> not_implemented_anim_controls() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
