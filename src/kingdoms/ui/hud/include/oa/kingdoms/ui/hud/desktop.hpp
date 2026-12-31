// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle view, pointer commands and the selection display.
#pragma once

#include "oa/data/match_rules.hpp"
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/media/video/display.hpp"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/sim/orders/seat_grids.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"

#include <array>
#include <limits>
#include <span>
#include <stdint.h>

namespace oa::kingdoms::sim::core::units {
struct UnitCalls;
}

namespace oa::kingdoms::sim::core::walk {
struct WalkHooks;
}

namespace oa::kingdoms::sim::orders {
struct VtolBuildHooks;
}

namespace oa::kingdoms::ui::hud {

/// Describes the window found by name and whether it has battle controls.
struct DesktopPanel {
    oa_ref32 window{};
    bool in_game{};
};

/// Actions taken on release of the button that started a playfield gesture.
enum class FieldAction : uint8_t { click, box, stored, move };

/// Services of the match, desktop and renderer. Each is required on the path
/// that uses it. A missing service ends the program with its name.
struct DesktopHooks {
    void* context{};
    /// Returns the shared lock, creating it on first use.
    oa_ref32 (*gui_lock)(void*){};
    /// Acquires the given lock for this thread. The lock's payload is unused.
    void (*enter)(void*, oa_ref32 lock){};
    /// Releases one level of ownership of the given lock.
    void (*leave)(void*, oa_ref32 lock){};
    /// Returns the named window of the given class, or an empty result.
    DesktopPanel (*find_panel)(void*, const char* name, const char* kind){};
    /// Clears the panel's selection summary, build menu and selected count.
    void (*reset_panel)(void*, oa_ref32 panel){};
    /// Rebuilds the selection display from the local player's units.
    /// This may close the desktop.
    void (*refresh_selection)(void*){};
    /// Releases the order model, its pieces and its child objects.
    void (*release_order)(void*, oa_ref32 model){};
    /// Saves the pointer and view, hides the cursor and begins mouse look.
    void (*begin_mouse_look)(void*){};
    /// Resolves a nonzero match reference for the selection sweep.
    void* (*record_at)(oa_ref32){};

    /// Passes the whole cursor reference to the active GUI if present. Required under the lock.
    void (*show_cursor)(void*, oa_ref32){};
    /// Clears the drag latch and restores the saved pointer position. Required when latched.
    void (*release_drag)(void*){};
    /// Dispatches an unconsumed radar press or a captured playfield release.
    void (*field_action)(void*, FieldAction){};

    /// Returns the low byte indicating whether the selection display is populated.
    uint8_t (*has_selection)(void*){};
    /// Resets the command summary, hides the commands and empties the build menu.
    void (*clear_selection_display)(void*){};
    /// Returns the menu cursor handle for this battle.
    int32_t (*menu_cursor)(void*, const KingdomsGame&){};
    /// Releases the window's previous cursor, stores the new handle and retains it.
    void (*window_cursor)(void*, KingdomsWindow&, int32_t){};
    /// Processes the current mouse input in the battle view.
    void (*dispatch_view_input)(void*){};
    /// Returns the resting cursor handle of the UI obtained while taking the lock.
    int32_t (*resting_cursor)(void*, oa_ref32 locked_ui){};
    /// Sets the bar value if it lies between zero and the range, inclusive.
    void (*progress_value)(void*, KingdomsProgress&, int32_t){};
};

/// Holds the match records and services used by the battle controls.
/// The unit span starts at unit_array_begin. The visible ids are the storage
/// named by hot_ids. Definitions use the same indices as the order system.
struct Desktop {
    KingdomsGame& game;
    std::span<KingdomsUnit> units{};
    std::span<const uint16_t> visible{};
    std::span<const KingdomsUnitDef> definitions{};
    DesktopHooks hooks{};
    oa_ref32 order_object{}; ///< model owned by the current order
    /// Live sessions reuse the unit walk, including its per-match address resolver.
    const sim::core::walk::WalkHooks* walk{};
    bool seat_slots{}; ///< player intervals are slots in the live local pool
    bool full_map{};   ///< the full map covers the playfield and takes its drags
    /// The match's rules. Left unset, the desktop selects as in 4.0BB.
    oa::data::match_rules::MatchRulesView rules{};
};

/// Drops a selected unit that can no longer participate after its carrier changes.
/// @param[in,out] desktop live unit pool and selection display
/// @param[in,out] unit subject of the carry change
void recheck_unit_selection(Desktop& desktop, KingdomsUnit& unit);

/// Clears selection and cycle marks across the whole pool.
///
/// @param[in,out] desktop match and current unit storage
/// @return number of live selected units before clearing
int32_t clear_selection(Desktop& desktop);

/// Resets the selection summary under the window lock if the battle panel exists.
///
/// @param hooks window lookup, locking and panel services
void ui_hud_query_desktop_root(const DesktopHooks& hooks);

/// Returns to the normal order mode and discards the order model.
///
/// @param[in,out] desktop current command and model owner
void reset_order(Desktop& desktop);

/// Finds the live unit under the pointer, even if it cannot be selected.
///
/// @param desktop match and unit pool
/// @param fallback last contact for UnitInfo over a panel, zero for other callers
/// @return live unit at the hovered slot or, when the slot is zero, at the fallback slot
[[nodiscard]] KingdomsUnit* hovered_unit(const Desktop& desktop, uint16_t fallback = 0);

/// Toggles the hovered unit with Shift or selects it alone and plays its cue.
///
/// @param[in,out] desktop battle state and local selection
/// @param mouse pointer event with the modifier keys
/// @param sound_override forced sound class, negative to use the unit definition
/// @param voice zero requests the default cue
/// @param sound audio service for the selected unit
void select_hovered_unit(
    Desktop& desktop,
    const sim::orders::OrderGesture& mouse,
    int32_t sound_override,
    int32_t voice,
    const sim::orders::OrderSoundHooks& sound
);

/// Checks the current building site or starts a map drag on a left press.
///
/// @param[in,out] desktop current selection, command and preview
/// @param mouse pointer event with the modifier keys
/// @param alternate whether the alternate mouse controls are enabled
/// @param cursors battle cursor references indexed by action
/// @param[in,out] queue orders of the selected builders
/// @param orders building and sound services
/// @return true if the press was consumed
[[nodiscard]] bool sim_confirm_build(
    Desktop& desktop,
    const sim::orders::OrderGesture& mouse,
    bool alternate,
    std::span<const oa_ref32> cursors,
    sim::orders::OrderQueueEnv& queue,
    const sim::orders::VtolBuildHooks& orders
);

/// Handles a right press before the battle view starts a drag.
///
/// @param[in,out] desktop order, selection and pointer state
/// @param mouse pointer event with the modifier keys
/// @param alternate whether the alternate mouse controls are enabled
/// @param cursors battle cursor references indexed by action
/// @return true if the press was consumed
[[nodiscard]] bool handle_right_press(
    Desktop& desktop,
    const sim::orders::OrderGesture& mouse,
    bool alternate,
    std::span<const oa_ref32> cursors
);

/// Stores one bit per type, starting at the low end of the first word.
using SelectionMask = std::array<uint32_t, 16>;
inline constexpr uint32_t selection_type_count =
    std::tuple_size_v<SelectionMask> * std::numeric_limits<uint32_t>::digits;

/// Tests whether the screen list includes a unit.
///
/// @param desktop current battle display
/// @param unit unit whose slot to find
/// @return true when the slot is listed
[[nodiscard]] bool unit_listed(const Desktop& desktop, const KingdomsUnit& unit);

/// Adds every selectable unit in the local seat's range and refreshes the controls.
/// @param[in,out] desktop unit pool, current order and selection display
void select_all_units(Desktop& desktop);

/// Adds selectable units of every currently selected type and refreshes the display.
///
/// @param[in,out] desktop local player's units and command state
/// @param shown restrict additions to the screen list
void select_matching_types(Desktop& desktop, bool shown);

/// Applies one bit per unit type to the local player's selectable units.
///
/// @param[in,out] desktop local player's units and command state
/// @param mask sixteen words, least significant bit first, left unchanged
/// @param additive keep existing selections outside the mask or screen
/// @param shown require membership in the screen list as well
void select_type_mask(Desktop& desktop, SelectionMask& mask, bool additive, bool shown);

/// Selects local selectable units on screen, refreshing only if at least one qualifies.
///
/// @param[in,out] desktop screen list, unit pool and command state
/// @param additive retain the previous selection and cycle marks
void select_visible_units(Desktop& desktop, bool additive);

/// Removes both cycle marks from all live units.
///
/// @param[in,out] desktop battle display with the full unit pool
void clear_cycle_marks(Desktop& desktop);

/// Steps through the local player's selected units, wrapping at the ends.
///
/// @param desktop battle display with the full unit pool
/// @param first first slot of the local player
/// @param last last slot of the local player, inclusive
/// @param start current unit, or null to start at the first slot
/// @param backward search towards lower slots first
/// @return the next live selected unit, possibly the start itself, or null if none
[[nodiscard]] KingdomsUnit* next_selected_unit(
    const Desktop& desktop, uint16_t first, uint16_t last, const KingdomsUnit* start, bool backward
);

/// Marks live local units on screen as visited in the selection cycle.
///
/// @param[in,out] desktop screen list and unit pool
void mark_visible(Desktop& desktop);

/// Finds the local player's first live unit that the unit cycle has not visited.
///
/// A unit with either cycle mark is passed over. When every live local unit
/// carries one, the marks are removed from all live units and the search
/// runs once more.
///
/// @param[in,out] desktop battle display with the local player and unit pool
/// @return the unit, or null when the local player has no live unit
[[nodiscard]] KingdomsUnit* next_unvisited_unit(Desktop& desktop);

/// Which units the idle cycles of ui.selection-shortcuts go through.
struct IdleWalk {
    bool buildings{}; ///< buildings that build, not units that do
    void* context{};
    /// Whether the unit has nothing to do. Null ends play when the walk reads one.
    bool (*idle)(void* context, const KingdomsUnit& unit){};
};

/// Selects the local player's next idle builder alone.
///
/// The walk starts after the last one it gave and comes round once, to that
/// one last.
///
/// @param[in,out] desktop battle display with the local player and unit pool
/// @param cycle which units it goes through
/// @param after the slot of the last one it gave, or 0
/// @return the unit now selected, or null, which leaves the selection as it was
KingdomsUnit* select_next_idle(Desktop& desktop, const IdleWalk& cycle, uint16_t after);

/// Counts selected live units in the local player's range, ignoring excluded units.
///
/// @param desktop battle display with the local player and unit pool
/// @return the number of selected units
[[nodiscard]] int32_t count_selected(const Desktop& desktop);

/// Replaces the local squad with the current selection.
/// @param[in,out] desktop local seat and unit pool
/// @param squad number to assign
/// @param calls match services that move a unit between squads
void ui_hud_file_control_group(
    Desktop& desktop, int32_t squad, const sim::core::units::UnitCalls& calls
);

/// Selects a squad and refreshes the command display.
///
/// @param[in,out] desktop local player's units and command state
/// @param squad squad number
/// @param additive retain selections outside the squad
/// @param already when set, written true when the selection was already exactly the squad
/// @return true when at least one squad member was chosen
/// @quirk A squad with an armed member leaves its builder structures unselected.
[[nodiscard]] bool
recall_squad(Desktop& desktop, uint32_t squad, bool additive, bool* already = nullptr);

/// Checks a local squad for selectable builder structures.
///
/// @param desktop local player's units and definitions
/// @param squad squad number
/// @return true when a selectable member is a structure with the builder trait
[[nodiscard]] bool squad_has_builder(const Desktop& desktop, uint32_t squad);

/// Checks a local squad for selectable armed units.
///
/// @param desktop local player's units
/// @param squad squad number
/// @return true when a selectable member is armed
[[nodiscard]] bool squad_has_armed_unit(const Desktop& desktop, uint32_t squad);

#pragma pack(push, 1)

/// Match display dimensions in pixels.
struct HudSize {
    uint32_t width{};
    uint32_t height{};
};

/// Load percentages from map preparation through movement data.
struct HudLoadStages {
    uint8_t map{};
    uint8_t terrain{};
    uint8_t map_data{};
    uint8_t units{};
    uint8_t features{};
    uint8_t movement{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(HudSize, 8);
OA_ASSERT_OFFSET(HudSize, width, 0);
OA_ASSERT_OFFSET(HudSize, height, 4);
OA_ASSERT_SIZE(HudLoadStages, 6);
OA_ASSERT_OFFSET(HudLoadStages, map, 0);
OA_ASSERT_OFFSET(HudLoadStages, terrain, 1);
OA_ASSERT_OFFSET(HudLoadStages, map_data, 2);
OA_ASSERT_OFFSET(HudLoadStages, units, 3);
OA_ASSERT_OFFSET(HudLoadStages, features, 4);
OA_ASSERT_OFFSET(HudLoadStages, movement, 5);

/// Restores the standard display size before a match loads or closes.
///
/// @param[out] size match display dimensions in pixels
void reset_hud_size(HudSize& size) noexcept;

/// Sets the inclusive play area and stores its dimensions in the match.
///
/// @param[out] game receives integer pixel counts in the map coordinate words
/// @param[out] bounds inclusive play area in pixels
/// @param width display width in pixels
/// @param height display height in pixels
void set_hud_bounds(
    KingdomsGame& game, present::core::PictureRect& bounds, uint32_t width, uint32_t height
) noexcept;

/// Combines the nine loading stages into a whole percentage.
///
/// @param game map download and setup percentages
/// @param textures texture loading percentage
/// @param stages remaining loading percentages
/// @return weighted mean rounded down, counting terrain three times and units twice
[[nodiscard]] int32_t
hud_load_progress(const KingdomsGame& game, uint8_t textures, const HudLoadStages& stages) noexcept;

/// Dispatches a radar press or advances playfield capture after picking and command handling.
/// A press on the small radar acts at once. One on the full map starts a drag, as on the
/// playfield. Releases that issue orders are handled separately.
/// @param[in,out] desktop live command and drag state
/// @param clock display sample for a new press
/// @param consumed whether a command took the press
void update_playfield_drag(Desktop& desktop, uint32_t clock, bool consumed);

/// Routes the playfield gesture after picking the point and resolving the command.
/// @param[in,out] desktop live input records and command services
/// @param clock display sample for a press
/// @param consumed whether a command took the press
/// @param dragging whether the held gesture has passed the drag threshold
void render_dispatch_view_input(Desktop& desktop, uint32_t clock, bool consumed, bool dragging);

/// Tests whether a held click has lasted or travelled far enough to drag.
///
/// @param game button state, click time and two corners in fixed-point map coordinates
/// @param display active display with its tick scale
/// @param clock elapsed time source
/// @param pixels how far a press may move, in whole units, and still be a click
/// @param ticks how long a press may be held, in display ticks, and still be a click
/// @return true for a held drag at least `ticks` old or `pixels` whole units along either axis
[[nodiscard]] bool hud_drag_active(
    const KingdomsGame& game,
    const media::video::DisplayTables& display,
    const media::video::ClockHooks& clock,
    uint32_t pixels = 32,
    uint32_t ticks = 25
);

/// Drops both drag flags before releasing a held pointer.
///
/// @param[in,out] game match to update, or null outside a match
/// @param latch nonzero when the match has a saved pointer position
/// @param hooks pointer restoration service
void cancel_hud_drag(KingdomsGame* game, uint32_t latch, const DesktopHooks& hooks);

/// Shows a battle cursor while holding the GUI lock.
///
/// @param hooks GUI services
/// @param cursors match cursor references, including the empty first slot
/// @param index valid slot in the table
void select_hud_cursor(
    const DesktopHooks& hooks, std::span<const oa_ref32> cursors, uint32_t index
);

} // namespace oa::kingdoms::ui::hud
