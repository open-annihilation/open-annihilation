// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Button states, floating dock outlines, grid items and page tabs.
#pragma once

#include "oa/kingdoms/core/ui.h"

#include <span>
#include <string_view>

namespace oa::kingdoms::ui::gui {

#pragma pack(push, 1)

/// One grid item, including the picture for each button state.
struct GridCell {
    oa_ref32 name{};
    int32_t state{};
    int32_t images[3]{};
};

/// One page and the tab that selects it.
struct PagePair {
    oa_ref32 page{};
    oa_ref32 tab{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(GridCell, OA_KINGDOMS_GRID_CELL_BYTES);
OA_ASSERT_OFFSET(GridCell, name, 0);
OA_ASSERT_OFFSET(GridCell, state, 4);
OA_ASSERT_OFFSET(GridCell, images, 8);
OA_ASSERT_SIZE(PagePair, 8);
OA_ASSERT_OFFSET(PagePair, page, 0);
OA_ASSERT_OFFSET(PagePair, tab, 4);

/// Desktop measurements and access to records owned by the screen.
/// Each operation is required when reached. A missing operation stops the game.
struct ItemPageHooks {
    void* context{};
    /// Reads the full desktop width in pixels, zero without a desktop.
    int32_t (*desktop_width)(void* context){};
    /// Reads the full desktop height in pixels, zero without a desktop.
    int32_t (*desktop_height)(void* context){};
    /// Reads one grid or page list slot. A zero result denotes an empty slot.
    oa_ref32 (*read_slot)(void* context, oa_ref32 cursor){};
    /// Resolves a nonzero grid item reference for an in-place state change.
    GridCell& (*cell)(void* context, oa_ref32 item){};
    /// Resolves an item's name to a terminated string of bytes.
    const char* (*name)(void* context, oa_ref32 text){};
    /// Resolves a nonzero entry in a page control's list.
    const PagePair& (*pair)(void* context, oa_ref32 entry){};
    /// Refreshes the grid's child names, states and pictures from its current page.
    void (*fill_grid)(void* context, KingdomsGridBox& grid){};
};

/// Tests the button's current state independently of its visibility.
///
/// @param window button to inspect
/// @return true only for the disabled state
[[nodiscard]] bool gui_is_disabled(const KingdomsWindow& window) noexcept;

/// Moves a floating dock outline within the desktop.
///
/// @param[in,out] bar dock bar whose outline moves
/// @param dx horizontal movement in pixels
/// @param dy vertical movement in pixels
/// @param hooks desktop size queries
/// @quirk Each axis checks the near edge first. Fitting the far edge of an
///        oversized outline can leave its origin negative.
void gui_move_dock_outline(
    KingdomsDockBar& bar, int32_t dx, int32_t dy, const ItemPageHooks& hooks
);

/// Enables the first item with this exact name and refreshes the displayed page.
///
/// @param[in,out] grid grid owning the items and visible cells
/// @param name terminated, case-sensitive item name
/// @param hooks screen records and grid refresh operation
/// @quirk A match refreshes the page even when the item is already enabled.
void gui_enable_grid_item(KingdomsGridBox& grid, const char* name, const ItemPageHooks& hooks);

/// Disables the first item with this exact name and refreshes the displayed page.
///
/// @param[in,out] grid grid owning the items and visible cells
/// @param name terminated, case-sensitive item name
/// @param hooks screen records and grid refresh operation
/// @quirk A match refreshes the page even when the item is already disabled.
void gui_disable_grid_item(KingdomsGridBox& grid, const char* name, const ItemPageHooks& hooks);

/// Tests whether a notification came from one of the page control's tabs.
///
/// @param pages control whose tab list to search
/// @param source window reference from the notification
/// @param hooks screen records used by the list
/// @return true for a matching nonzero tab, even if its page is absent
[[nodiscard]] bool
gui_has_notify_id(const KingdomsPageControl& pages, oa_ref32 source, const ItemPageHooks& hooks);

/// Lists item and page operations still awaiting implementation.
///
/// @return the pending names, empty when all operations are available
[[nodiscard]] std::span<const std::string_view> not_implemented_item_page_state() noexcept;

} // namespace oa::kingdoms::ui::gui
