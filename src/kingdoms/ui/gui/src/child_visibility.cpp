// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Showing and hiding a control's children by its enabled byte.

#include "oa/kingdoms/ui/gui/child_visibility.hpp"

namespace oa::kingdoms::ui::gui {
namespace {

/// Writes one enabled value through every child pointer in the span.
void set_child_enabled(KingdomsWindow& window, KingdomsWindow** slots, uint8_t enabled) {
    const uint32_t begin = window.children_begin;
    if (begin != 0u && ((window.children_end - begin) & 0xfffffffcu) != 0u &&
        begin != window.children_end) {
        uint32_t cursor = begin;
        do {
            if (*slots != nullptr) {
                (*slots)->enabled = enabled;
            }
            ++slots;
            cursor += 4u;
        } while (cursor != window.children_end);
    }
}

} // namespace

void gui_show_children(KingdomsWindow& window, KingdomsWindow** slots) {
    set_child_enabled(window, slots, 1);
}

void gui_hide_children(KingdomsWindow& window, KingdomsWindow** slots) {
    set_child_enabled(window, slots, 0);
}

std::span<const std::string_view> not_implemented_child_visibility() noexcept {
    return {};
}

} // namespace oa::kingdoms::ui::gui
