// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// GridBox, DockBar, PageControl, and others. These routines have no body yet.

#include "oa/kingdoms/ui/gui/grid_page.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "GridBox::create",    // GridBox: create.
    "GridBox::construct", // GridBox: construct.
};

} // namespace

std::span<const std::string_view> not_implemented_grid_page() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
