// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Playfield helpers that stay with the battle display. A call names the routine and ends the
// program.

#include "oa/kingdoms/ui/hud/playfield.hpp"

namespace oa::kingdoms::ui::hud {
namespace {

constexpr std::string_view k_pending[] = {
    "ui_hud_release_radar", // Releases the radar pictures and buffers.
};

} // namespace

std::span<const std::string_view> not_implemented_playfield() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::hud
