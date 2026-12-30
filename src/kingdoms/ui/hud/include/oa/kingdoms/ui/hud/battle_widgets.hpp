// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build-button actions, shading, the hovered unit's name and the battle's end text.
#pragma once

#include "oa/kingdoms/sim/core/cache.hpp"
#include "oa/kingdoms/sim/orders/vtol_build.hpp"
#include "oa/kingdoms/ui/gui/room_lists.hpp"
#include "oa/kingdoms/ui/gui/text_handler.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/kingdoms/ui/hud/footprints.hpp"
#include "oa/kingdoms/ui/ingame_menus/menu_actions.hpp"

#include <span>

namespace oa::kingdoms::ui::hud {

struct BattleHooks;
struct BuildControls;
struct BattleDisplay;
struct HudSelection;

#pragma pack(push, 1)

/// The build option keeps the definition that supplied its help text.
struct BuildButton {
    KingdomsNoFocusButton window{};
    oa_ref32 definition{};

    /// Sets the button's help to its unit name and whole build cost.
    /// @param unit definition in the screen's store
    /// @param[in,out] display widget services
    /// @return this button
    BuildButton& construct(const KingdomsUnitDef& unit, BattleDisplay& display);

    /// Shows the selected builder's queued amount on both button faces.
    /// @param selection local selection
    /// @param desktop match and unit pool
    /// @param links reads orders from the match
    /// @param records button and text storage
    void update_quantity(
        const HudSelection& selection,
        const Desktop& desktop,
        const gui::UnitLinkReader& links,
        const gui::DesktopRecords& records
    );

    /// Tells whether the build buttons show the ground through them: while a
    /// building waits for its site, on the menu of a builder that moves.
    /// @param selection local selection
    /// @param desktop match and unit pool
    /// @param dialog a dialog is in front of the battle, which keeps them solid
    /// @return whether each button's picture is drawn at half strength
    [[nodiscard]] static bool
    faded(const HudSelection& selection, const Desktop& desktop, bool dialog) noexcept;

    /// Tests a class name with case significant.
    /// @param name class name or null
    /// @return true for BuildButton
    [[nodiscard]] static bool class_name_is(const char* name) noexcept;
};

#pragma pack(pop)

OA_ASSERT_SIZE(BuildButton, 0x7d);
OA_ASSERT_OFFSET(BuildButton, window, 0);
OA_ASSERT_OFFSET(BuildButton, definition, 0x79);

/// Battle services. A missing operation stops the program when needed.
struct BattleHooks {
    void* context{};
    /// Reads one signed console argument, using the supplied default if absent.
    int32_t (*token)(void*, int32_t index, int32_t fallback){};
    /// Stores the two shade terms and limits their sum to 31.
    void (*shades)(void*, int32_t first, int32_t second){};
    /// Resolves the hovered unit's definition.
    const KingdomsUnitDef& (*definition)(void*, oa_ref32){};
    /// Returns the localised cost label.
    const char* (*label)(void*, const char*){};
    /// Returns the single selected unit slot, zero for any other selection.
    uint16_t (*selected)(void*){};
    /// Plays a named sound with its group, option and volume.
    void (*play)(void*, const char*, int32_t, int32_t, int32_t){};
};

/// Owner bindings and persistent references for the battle display.
struct BattleDisplay {
    gui::DesktopRecords records{};
    BattleHooks hooks{};
    gui::TextHooks text{};
    frontend::screens::ScreenHooks screens{};
    oa_ref32 button_calls{};
    oa_ref32 saved_cursor{};
};

/// The desktop owns the unit pool, definitions and current placement model.
struct BuildControls {
    Desktop& desktop;
    const uint32_t& drag_latch; ///< nonzero until the desktop restores the saved pointer
    sim::orders::OrderPieceEnv& pieces;
    const sim::orders::VtolBuildHooks& orders;
    BattleDisplay& display;
};

/// Applies the console shade pair and invalidates cached objects.
/// @param[in,out] cache active match's object cache
/// @param hooks console and model services
void ui_hud_store_shade_pair(sim::core::cache::ObjectCache& cache, const BattleHooks& hooks);

/// Copies the hovered unit type's internal name when a unit is under the pointer.
/// @param[in,out] name previous name, retained on a miss
/// @param desktop match and unit pool for the pointer hit
/// @param hooks definition lookup
void ui_hud_copy_hover_unit_name(
    std::span<char, 32> name, const Desktop& desktop, const BattleHooks& hooks
);

/// Presses a build button outside placement mode.
/// @param[in,out] button pressed control
/// @param game active match
/// @param records desktop and widget services
/// @return whether the press was handled
[[nodiscard]] bool ui_hud_build_button_press(
    BuildButton& button, const KingdomsGame& game, const gui::DesktopRecords& records
);

/// Releases capture and requests an addition on a hit.
/// @param[in,out] button released control
/// @param message release location or null
/// @param[in,out] controls live builder and display
/// @return whether the button handled the release
[[nodiscard]] bool ui_hud_build_button_add(
    BuildButton& button, const gui::WindowMessage* message, BuildControls& controls
);

/// Releases capture and requests a subtraction on a hit.
/// @param[in,out] button released control
/// @param message release location or null
/// @param[in,out] controls live builder and display
/// @return whether the button handled the release
[[nodiscard]] bool ui_hud_build_button_subtract(
    BuildButton& button, const gui::WindowMessage* message, BuildControls& controls
);

/// Changes the selected builder's queue or starts or cancels placement.
/// @param button build option whose name identifies the order
/// @param add zero subtracts, any other byte adds
/// @param[in,out] controls live builder and display
void ui_hud_build_action(const BuildButton& button, uint8_t add, BuildControls& controls);

/// Installed end panels used by both the streamed and native desktops.
inline constexpr char victory_file[] = "VictoryText.gui";
inline constexpr char defeat_file[] = "DefeatText.gui";

/// Shows the victory panel on the active battle desktop.
/// @param[in,out] display screen services and cursor hold
void ui_hud_show_victory_text(BattleDisplay& display);

/// Shows the defeat panel on the active battle desktop.
/// @param[in,out] display screen services and cursor hold
void ui_hud_show_defeat_text(BattleDisplay& display);

} // namespace oa::kingdoms::ui::hud
