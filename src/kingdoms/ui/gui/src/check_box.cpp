// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check box names that still have no body.

#include "oa/kingdoms/ui/gui/check_box.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "CheckBox::set_state_texts", // CheckBox: set state texts.
};

} // namespace

std::span<const std::string_view> not_implemented_check_box() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
