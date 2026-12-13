// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Button, RadioButton. These routines have no body yet.

#include "oa/kingdoms/ui/gui/desktop_buttons.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "Button::load_from_stream",      // Button: load from stream.
    "Button::write_to_stream",       // Button: write to stream.
    "gui_set_radio_frames",          // Set radio frames.
    "gui_set_radio_text",            // Set radio text.
    "RadioButton::load_from_stream", // RadioButton: load from stream.
    "RadioButton::write_to_stream",  // RadioButton: write to stream.
};

} // namespace

std::span<const std::string_view> not_implemented_desktop_buttons() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
