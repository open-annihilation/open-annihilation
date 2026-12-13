// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Progress, GroupBox. These routines have no body yet.

#include "oa/kingdoms/ui/gui/progress_group.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

constexpr std::string_view k_pending[] = {
    "Progress::construct",        // Progress: construct.
    "Progress::load_from_stream", // Progress: load from stream.
    "Progress::write_to_stream",  // Progress: write to stream.
    "GroupBox::child_at_point",   // GroupBox: child at point.
    "GroupBox::draw",             // GroupBox: draw.
    "GroupBox::load_from_stream", // GroupBox: load from stream.
    "GroupBox::write_to_stream",  // GroupBox: write to stream.
    "gui_property_name",          // Property name.
    "gui_destroy_child_vector",   // Destroy child vector.
    "gui_set_top_and_width",      // Set top and width.
    "gui_find_window_by_name",    // Find window by name.
};

} // namespace

std::span<const std::string_view> not_implemented_progress_group() noexcept {
    return k_pending;
}

} // namespace oa::kingdoms::ui::gui
