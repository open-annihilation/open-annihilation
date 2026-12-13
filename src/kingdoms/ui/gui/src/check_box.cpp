// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// CheckBox. These routines have no body yet.

#include "oa/kingdoms/ui/gui/check_box.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "CheckBox::set_four_frames",  // CheckBox: set four frames.
    "CheckBox::set_state_texts",  // CheckBox: set state texts.
    "CheckBox::right_double",     // CheckBox: right double.
    "CheckBox::load_from_stream", // CheckBox: load from stream.
    "CheckBox::write_to_stream",  // CheckBox: write to stream.
};

} // namespace

std::span<const std::string_view> not_implemented_check_box() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
