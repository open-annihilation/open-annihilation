// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Panel. These routines have no body yet.

#include "oa/kingdoms/ui/gui/slider_list.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "Panel::construct",         // Panel: construct.
    "gui_list_box_stream_read", // List box stream read.
};

} // namespace

std::span<const std::string_view> not_implemented_slider_list() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
