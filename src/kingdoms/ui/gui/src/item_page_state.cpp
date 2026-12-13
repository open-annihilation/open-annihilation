// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/gui/item_page_state.hpp"

#include "oa/kingdoms/ui/gui.hpp"

#include <cstring>

namespace oa::kingdoms::ui::gui {
namespace {

constexpr int32_t disabled = 0;
constexpr int32_t unpressed = 2;

/// Requires the screen owner to supply each operation the widget uses.
template <typename Function>
Function require(Function operation, const char* name) {
    if (!operation) {
        not_implemented(name);
    }
    return operation;
}

/// Changes only the first matching item, then redraws the page from its new state.
void set_item_state(
    KingdomsGridBox& grid, const char* name, int32_t state, const ItemPageHooks& hooks
) {
    for (oa_ref32 cursor = grid.cells_begin; cursor != grid.cells_end; cursor += sizeof(oa_ref32)) {
        const auto item = require(hooks.read_slot, "read_slot")(hooks.context, cursor);
        if (item == 0) {
            continue;
        }
        auto& cell = require(hooks.cell, "cell")(hooks.context, item);
        const char* label = require(hooks.name, "name")(hooks.context, cell.name);
        if (std::strcmp(name, label) == 0) {
            cell.state = state;
            require(hooks.fill_grid, "gui_note_empty_widget")(hooks.context, grid);
            return;
        }
    }
}

} // namespace

bool gui_is_disabled(const KingdomsWindow& window) noexcept {
    return window.state_index == disabled;
}

void gui_move_dock_outline(
    KingdomsDockBar& bar, int32_t dx, int32_t dy, const ItemPageHooks& hooks
) {
    // Keep the low 32 bits of each movement before comparing signed coordinates.
    uint32_t x = static_cast<uint32_t>(dx);
    uint32_t y = static_cast<uint32_t>(dy);
    if (static_cast<int32_t>(static_cast<uint32_t>(bar.rect_left) + x) < 0) {
        x = 0u - static_cast<uint32_t>(bar.rect_left);
    } else {
        const auto width = require(hooks.desktop_width, "gui_desktop_width");
        const int32_t limit = width(hooks.context);
        const auto right =
            static_cast<uint32_t>(bar.rect_width) + x + static_cast<uint32_t>(bar.rect_left);
        if (limit < static_cast<int32_t>(right)) {
            const auto available = static_cast<uint32_t>(width(hooks.context));
            x = available - static_cast<uint32_t>(bar.rect_width) -
                static_cast<uint32_t>(bar.rect_left);
        }
    }
    auto top = static_cast<uint32_t>(bar.rect_top);
    if (static_cast<int32_t>(top + y) < 0) {
        y = 0u - top;
    } else {
        const auto height = require(hooks.desktop_height, "gui_desktop_height");
        const int32_t limit = height(hooks.context);
        const auto bottom = top + y + static_cast<uint32_t>(bar.rect_height);
        if (limit < static_cast<int32_t>(bottom)) {
            top = static_cast<uint32_t>(bar.rect_top);
            const auto available = static_cast<uint32_t>(height(hooks.context));
            y = available - top - static_cast<uint32_t>(bar.rect_height);
        }
    }
    bar.rect_left = static_cast<int32_t>(static_cast<uint32_t>(bar.rect_left) + x);
    bar.rect_top = static_cast<int32_t>(top + y);
}

void gui_enable_grid_item(KingdomsGridBox& grid, const char* name, const ItemPageHooks& hooks) {
    set_item_state(grid, name, unpressed, hooks);
}

void gui_disable_grid_item(KingdomsGridBox& grid, const char* name, const ItemPageHooks& hooks) {
    set_item_state(grid, name, disabled, hooks);
}

bool gui_has_notify_id(
    const KingdomsPageControl& pages, oa_ref32 source, const ItemPageHooks& hooks
) {
    if (source == 0) {
        return false;
    }
    for (oa_ref32 cursor = pages.pages_begin; cursor != pages.pages_end;
         cursor += sizeof(oa_ref32)) {
        const auto entry = require(hooks.read_slot, "read_slot")(hooks.context, cursor);
        if (entry != 0 && require(hooks.pair, "pair")(hooks.context, entry).tab == source) {
            return true;
        }
    }
    return false;
}

std::span<const std::string_view> not_implemented_item_page_state() noexcept {
    return {};
}

} // namespace oa::kingdoms::ui::gui
