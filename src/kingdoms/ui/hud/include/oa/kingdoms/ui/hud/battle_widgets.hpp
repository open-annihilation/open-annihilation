// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build-button actions, the cursor holder and the radar picture widget.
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
#include <string_view>

namespace oa::kingdoms::ui::hud {

/// Lists outstanding battle widget operations.
/// @return the pending names
[[nodiscard]] std::span<const std::string_view> not_implemented_battle_widgets() noexcept;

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

/// A preview showing either a saved picture or the most recent mission.
struct RadarImage {
    KingdomsStatic window{};
    uint8_t custom{};
    KingdomsStringObject mission{};

    /// Copies a static control's layout and retires it in favour of the preview.
    /// @param[in,out] source original control in the window tree
    /// @param[in,out] display widget services
    /// @return this preview
    RadarImage& construct(KingdomsWindow& source, BattleDisplay& display);

    /// Tests a class name with case significant.
    /// @param name class name or null
    /// @return true for RadarImage
    [[nodiscard]] static bool class_name_is(const char* name) noexcept;

    /// Releases the mission name and static control, then optionally the widget storage.
    /// @param flags bit zero requests release of the allocation
    /// @param[in,out] display widget services
    /// @return the former widget reference
    oa_ref32 destroy(uint8_t flags, BattleDisplay& display);
};

/// Text displayed over the play area.
struct BattleBanner {
    uint8_t shown{};
    oa_ref32 window{};
};

/// The desktop's build controls include the current selection picture.
struct BattleControls {
    uint8_t before_picture[0x1d]{};
    KingdomsGafFile picture{};
    uint8_t after_picture[0x5a]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(BuildButton, 0x7d);
OA_ASSERT_OFFSET(BuildButton, window, 0);
OA_ASSERT_OFFSET(BuildButton, definition, 0x79);
OA_ASSERT_SIZE(RadarImage, 0x8a);
OA_ASSERT_OFFSET(RadarImage, window, 0);
OA_ASSERT_OFFSET(RadarImage, custom, 0x79);
OA_ASSERT_OFFSET(RadarImage, mission, 0x7a);
OA_ASSERT_SIZE(BattleBanner, 5);
OA_ASSERT_OFFSET(BattleBanner, shown, 0);
OA_ASSERT_OFFSET(BattleBanner, window, 1);
OA_ASSERT_SIZE(BattleControls, 0x8f);
OA_ASSERT_OFFSET(BattleControls, before_picture, 0);
OA_ASSERT_OFFSET(BattleControls, picture, 0x1d);
OA_ASSERT_OFFSET(BattleControls, after_picture, 0x35);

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
    /// Returns whether the current mission has a nonempty name.
    bool (*has_mission)(void*, oa_ref32){};
    /// Returns the current mission's name for the preview cache.
    const char* (*mission_name)(void*, oa_ref32){};
    /// Returns the requested mission path or null for an empty path.
    const char* (*path)(void*, oa_ref32, int32_t){};
    /// Loads a map preview and writes both map dimensions in tiles. Zero indicates failure.
    oa_ref32 (*load)(void*, const char*, int32_t& width, int32_t& height, int32_t option){};
    /// Acquires the cached map renderer, creating it on first use.
    oa_ref32 (*renderer)(void*){};
    /// Asks the renderer to scale the source to the widget using both world dimensions.
    /// Returns the new picture reference.
    oa_ref32 (*scale)(
        void*, oa_ref32 renderer, oa_ref32 source, int32_t, int32_t, int32_t, int32_t
    ){};
    /// Returns the mission's kingdom name for the palette.
    const char* (*kingdom)(void*, oa_ref32){};
    /// Loads a palette into the screen store and returns its reference.
    oa_ref32 (*palette)(void*, const char*){};
    /// Frees the parsed picture, name and palette and clears all six picture fields.
    void (*release_picture)(void*, KingdomsGafFile&){};
    /// Releases a window's resources without freeing its record.
    void (*release_window)(void*, KingdomsWindow&){};
    /// Deletes a detached banner with the supplied deletion flags.
    void (*delete_window)(void*, KingdomsWindow&, uint32_t){};
    /// Releases the desktop's cursor from the cursor handler.
    void (*release_cursor)(void*, oa_ref32){};
};

/// Owner bindings and persistent references for the battle display.
struct BattleDisplay {
    gui::DesktopRecords records{};
    BattleHooks hooks{};
    gui::RoomListHooks stream{};
    gui::TextHooks text{};
    frontend::screens::ScreenHooks screens{};
    present::core::ImageSlotHooks images{};
    oa_ref32 button_calls{};
    oa_ref32 radar_calls{};
    oa_ref32 desktop_calls{};
    oa_ref32 saved_cursor{};
    oa_ref32 desktop_cursor{};
};

/// The desktop owns the unit pool, definitions and current placement model.
struct BuildControls {
    Desktop& desktop;
    const uint32_t& drag_latch; ///< nonzero until the desktop restores the saved pointer
    sim::orders::OrderPieceEnv& pieces;
    const sim::orders::VtolBuildHooks& orders;
    BattleDisplay& display;
};

/// Draws a segment with a displacement in whole world units.
/// @param start first point in 16.16 units
/// @param dx horizontal displacement
/// @param dz depth displacement
/// @param colour line colour
/// @param game camera position and map bounds
/// @param plots terrain grid in map order
/// @param hooks surface drawing operations
void ui_hud_draw_world_line(
    const sim::map::CellPoint& start,
    int16_t dx,
    int16_t dz,
    uint32_t colour,
    const KingdomsGame& game,
    std::span<const sim::map::MapPlot> plots,
    const OverlayHooks& hooks
);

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

/// Updates the preview when the mission changes and no saved image is active.
/// @param[in,out] radar display and cached mission name
/// @param game current mission owner
/// @param[in,out] display picture and window services
/// @quirk A failed load also updates the cached name.
void ui_hud_load_mission_radar(RadarImage& radar, const KingdomsGame& game, BattleDisplay& display);

/// Reads a saved preview into the second image slot.
/// @param[in,out] radar preview control
/// @param path save path, or null to return to mission previews
/// @param files save source
/// @param[in,out] display picture and window services
void ui_hud_load_saved_radar_image(
    RadarImage& radar,
    const char* path,
    const oa::data::save_bank::FileSource& files,
    BattleDisplay& display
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

/// Restores a held cursor before disposing of the end text.
/// @param[in,out] banner text control
/// @param[in,out] display screen services and cursor hold
void ui_hud_close_overlay(BattleBanner& banner, BattleDisplay& display);

/// Installed end panels used by both the streamed and native desktops.
inline constexpr char victory_file[] = "VictoryText.gui";
inline constexpr char defeat_file[] = "DefeatText.gui";

/// Shows the victory panel on the active battle desktop.
/// @param[in,out] display screen services and cursor hold
void ui_hud_show_victory_text(BattleDisplay& display);

/// Shows the defeat panel on the active battle desktop.
/// @param[in,out] display screen services and cursor hold
void ui_hud_show_defeat_text(BattleDisplay& display);

/// Releases the chat font, cursor, banner, text, selection picture and base panel.
/// @param[in,out] desktop battle window and embedded controls
/// @param[in,out] state retained chat font
/// @param[in,out] display screen services and cursor hold
void ui_hud_destroy_desktop(
    ingame_menus::BattleDesktop& desktop, ingame_menus::DesktopState& state, BattleDisplay& display
);

/// Declines a desktop notification.
/// @return false for every message, including a missing one
[[nodiscard]] bool ui_hud_clear_low_byte(const gui::WindowMessage*) noexcept;

} // namespace oa::kingdoms::ui::hud
