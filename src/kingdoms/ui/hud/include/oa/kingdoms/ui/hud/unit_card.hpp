// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Bottom bar, unit card and the selection display.
#pragma once

#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/present/core/render_core_05.hpp"
#include "oa/kingdoms/ui/frontend/profiles.hpp"
#include "oa/kingdoms/ui/gui/anim_buttons.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/dialog.hpp"
#include "oa/kingdoms/ui/gui/slider_list.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"
#include "oa/kingdoms/ui/hud/commands.hpp"
#include "oa/kingdoms/ui/ingame_menus/battle_menus.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::hud {

/// Names this part of the battle display still has to implement.
[[nodiscard]] std::span<const std::string_view> not_implemented_unit_card() noexcept;

/// The summary shared by the command menu and the selected unit card.
struct HudSelection {
    uint32_t count{};
    uint16_t last_slot{};
};

#pragma pack(push, 1)

/// The panel that holds the ten numbered groups.
struct HudGroupPanel {
    oa_ref32 window{};
};

/// Prefix of the battle desktop through the numbered groups.
struct SelectionDesktop {
    KingdomsPanel panel{};
    uint8_t before_menu[32]{};
    BuildMenu menu{};
    CommandSummary commands{};
    uint8_t before_groups[5]{};
    HudGroupPanel groups{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(HudGroupPanel, 4);
OA_ASSERT_OFFSET(HudGroupPanel, window, 0);
OA_ASSERT_SIZE(SelectionDesktop, 355);
OA_ASSERT_OFFSET(SelectionDesktop, panel, 0);
OA_ASSERT_OFFSET(SelectionDesktop, before_menu, 121);
OA_ASSERT_OFFSET(SelectionDesktop, menu, 153);
OA_ASSERT_OFFSET(SelectionDesktop, commands, 206);
OA_ASSERT_OFFSET(SelectionDesktop, before_groups, 346);
OA_ASSERT_OFFSET(SelectionDesktop, groups, 351);

/// Looks up the selection's command summary under the interface lock.
/// @param[in,out] ui window services for this battle
/// @param desktop storage of the active desktop
/// @return the summary owned by that desktop
[[nodiscard]] const CommandSummary&
ui_hud_query_desktop_page(CommandUi& ui, const SelectionDesktop& desktop);

/// Command display services. A missing operation ends the program when requested.
struct SelectionHooks {
    void* context{};
    /// Gets the current text lock object.
    oa_ref32 (*get_lock)(void*){};
    /// Enters the lock and returns the drawing context it protects.
    oa_ref32 (*acquire)(void*, oa_ref32){};
    /// Leaves one level of the lock.
    void (*release)(void*, oa_ref32){};
    /// Looks up a panel by name and class. Returns null for a missing or non-battle panel.
    SelectionDesktop* (*find_desktop)(void*, const char* name, const char* kind){};
    /// Remembers the grid dimensions and hides the build menu on the given desktop.
    void (*hide)(void*, BuildMenu&, KingdomsPanel&){};
    /// Clears the command summary, setting the three orders to their unset states.
    void (*reset)(void*, CommandSummary&, KingdomsPanel&){};
    /// Hides the command buttons, leaving the unit help visible.
    void (*help)(void*, CommandSummary&, KingdomsPanel&){};
    /// Removes all build buttons and resets the menu's count.
    void (*clear)(void*, BuildMenu&, KingdomsPanel&){};
    /// Folds one unit into the command summary.
    void (*merge)(void*, CommandSummary&, KingdomsPanel&, const KingdomsUnit&){};
    /// Applies the command summary to the unit menu.
    void (*commands)(void*, CommandSummary&, KingdomsPanel&){};
    /// Creates a build button on the menu for the given definition.
    void (*append)(void*, BuildMenu&, KingdomsPanel&, const KingdomsUnitDef&){};
    /// Resolves a live unit slot in the match.
    const KingdomsUnit& (*unit)(void*, oa_ref32){};
    /// Resolves a unit definition in the match.
    const KingdomsUnitDef& (*definition)(void*, oa_ref32){};
    /// Reads an unsigned type index from the definition's build list.
    uint16_t (*build_id)(void*, oa_ref32 list, int32_t index){};
};

/// Attaches the group panel and gives each numbered group a translucent black brush.
///
/// @param groups holder for the group panel
/// @param[in,out] parent new parent, or null for a top-level panel
/// @param records window store and brush services
void ui_hud_find_group_box(
    const HudGroupPanel& groups, KingdomsWindow* parent, const gui::DesktopRecords& records
);

/// Initializes the groups, build grid and command summary on the battle desktop.
///
/// @param[in,out] desktop panel and command menu records
/// @param records window store and brush services
/// @param hooks command menu operations
void ui_hud_initialize_selection(
    SelectionDesktop& desktop, const gui::DesktopRecords& records, const SelectionHooks& hooks
);

/// Tests whether any units are selected.
///
/// @param selection current count and last unit slot
/// @return the count with its low byte replaced by the truth value
[[nodiscard]] uint32_t ui_hud_has_selection(const HudSelection& selection) noexcept;

/// Clears the command and build menus, then forgets the current selection.
///
/// @param[in,out] desktop battle desktop
/// @param[out] selection count and last unit slot to clear
/// @param hooks command and build menu operations
void ui_hud_reset_selection(
    SelectionDesktop& desktop, HudSelection& selection, const SelectionHooks& hooks
);

/// Clears the selection display under the text lock if the battle desktop is open.
///
/// @param[in,out] selection count and last unit slot to clear
/// @param hooks desktop and menu operations
void ui_hud_query_desktop_layer(HudSelection& selection, const SelectionHooks& hooks);

/// Adds one selected unit's commands and records its slot.
///
/// @param[in,out] desktop battle desktop
/// @param[in,out] selection count and last unit slot
/// @param unit unit being added
/// @param hooks command menu operations
void ui_hud_add_selected_unit(
    SelectionDesktop& desktop,
    HudSelection& selection,
    const KingdomsUnit& unit,
    const SelectionHooks& hooks
);

/// Displays the command summary and populates the build menu for a single live unit.
///
/// @param[in,out] desktop battle desktop
/// @param selection count and last unit slot
/// @param game unit table bounds and definitions
/// @param hooks command and build menu operations and match records
void ui_hud_finish_selection(
    SelectionDesktop& desktop,
    const HudSelection& selection,
    const KingdomsGame& game,
    const SelectionHooks& hooks
);

/// Rebuilds the commands from the local seat's selected units under the text lock.
///
/// @param[in,out] selection count and last slot, unchanged if the panel is absent
/// @param game local seat and unit table
/// @param hooks desktop and menu operations and match records
void ui_hud_load_ingame_desktop(
    HudSelection& selection, const KingdomsGame& game, const SelectionHooks& hooks
);

/// Resources for the progress labels on both unit cards.
/// Every service is required on the path that uses it.
struct UnitBarHooks {
    void* context{};
    /// Returns the state and image storage owned by a newly allocated label.
    gui::AnimStore (*storage)(void*, gui::AnimStatic&){};
    gui::AnimHooks animation{};
    gui::WidgetHooks widgets{};
    gui::SliderListHooks panels{};
    gui::WindowLoadSource resources{};
    oa_ref32 panel_calls{};
    oa_ref32 bar_calls{};
    /// Fills the tile width and height in pixels for an image handle.
    void (*measure)(void*, int32_t image, int32_t& width, int32_t& height){};
};

#pragma pack(push, 1)

/// The bar remembers which unit picture it last loaded.
struct BottomBar {
    KingdomsPanel panel{};
    uint16_t picture_type{};

    /// Copies the loaded panel through a layout stream and replaces its bar labels.
    ///
    /// @param[in,out] loaded source panel to close after attaching its replacement
    /// @param records desktop and window storage
    /// @param[in,out] hooks panel, stream and progress widget services
    /// @return this bar
    BottomBar&
    construct(KingdomsPanel& loaded, const gui::DesktopRecords& records, UnitBarHooks& hooks);
};

/// Pause state and the label owned by the battle desktop.
struct PauseLabel {
    uint8_t paused{};
    oa_ref32 label{};
};

/// Chat line through the flag that keeps text entry active.
struct HudChat {
    KingdomsIWindow dialog{};
    uint8_t entry_controls[27]{};
    uint8_t entering{};
};

/// Drag origin, pointer, motion and button state.
struct HudDrag {
    present::core::PicturePoint origin{};
    present::core::PicturePoint pointer{};
    uint8_t motion[16]{};
    uint8_t down{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(BottomBar, 123);
OA_ASSERT_OFFSET(BottomBar, panel, 0);
OA_ASSERT_OFFSET(BottomBar, picture_type, 121);
OA_ASSERT_SIZE(PauseLabel, 5);
OA_ASSERT_OFFSET(PauseLabel, paused, 0);
OA_ASSERT_OFFSET(PauseLabel, label, 1);
OA_ASSERT_SIZE(HudChat, 182);
OA_ASSERT_OFFSET(HudChat, dialog, 0);
OA_ASSERT_OFFSET(HudChat, entry_controls, 154);
OA_ASSERT_OFFSET(HudChat, entering, 181);
OA_ASSERT_SIZE(HudDrag, 33);
OA_ASSERT_OFFSET(HudDrag, origin, 0);
OA_ASSERT_OFFSET(HudDrag, pointer, 8);
OA_ASSERT_OFFSET(HudDrag, motion, 16);
OA_ASSERT_OFFSET(HudDrag, down, 32);

/// Replaces the health and mana labels on each existing card in order.
///
/// @param[in,out] bar root of the two unit panels
/// @param records window hierarchy and label storage
/// @param[in,out] hooks animated label and child services
/// @quirk A failed label allocation leaves the static control in place.
void ui_hud_place_unit_bars(
    BottomBar& bar, const gui::DesktopRecords& records, UnitBarHooks& hooks
);

/// Centres the bar's unit-info group across the bar, then moves it right
/// until it clears the end cap when the centred place would cover the cap.
/// The move shifts every child of the group by the same amount, so the
/// gauge labels, card text and backgrounds stay together.
///
/// @param[in,out] bar bottom bar holding the group and the end cap
/// @param records window hierarchy and label storage
/// @return true
[[nodiscard]] bool ui_hud_align_unit_info_group(BottomBar& bar, const gui::DesktopRecords& records);

/// Tiles the bar from right to left, then paints its children.
///
/// @param[in,out] bar panel with a positive-width image in its second state
/// @param records image rows, drawing services and children
/// @param hooks image dimensions
/// @return true after dispatching the draw messages
/// @quirk The leftmost tile may start left of the screen.
[[nodiscard]] bool ui_hud_draw_bottom_bar(
    BottomBar& bar, const gui::DesktopRecords& records, const UnitBarHooks& hooks
);

/// Builds and hides the pause label at the centre of the play area.
///
/// @param[out] holder pause state and label reference
/// @param menus screen loader and desktop records
/// @param hooks desktop lookup and lock
/// @param display dimensions including the side and bottom bars, in pixels
/// @param windows placement services
/// @return the supplied holder
PauseLabel& ui_hud_query_desktop_child(
    PauseLabel& holder,
    const ingame_menus::Menus& menus,
    const SelectionHooks& hooks,
    frontend::profiles::ViewSize display,
    const frontend::profiles::WindowHooks& windows
);

/// Closes chat entry and returns the focus to the battle desktop if present.
///
/// @param[in,out] chat entry window
/// @param[in,out] counts open and covering window counts
/// @param records window storage and keyboard focus
/// @param hooks desktop lookup and lock
void ui_hud_query_desktop_slot(
    HudChat& chat,
    gui::OpenWindowCounts& counts,
    const gui::DesktopRecords& records,
    const SelectionHooks& hooks
);

/// Pointer sampling and drawing operations. An unset operation ends the program when used.
struct HudDragHooks {
    void* context{};
    /// Returns the game window's rectangle in screen pixels.
    present::core::PictureRect (*bounds)(void*, oa_ref32 window){};
    /// Returns the cursor position in screen pixels.
    present::core::PicturePoint (*cursor)(void*){};
    /// Returns a nonzero word for a point within the inclusive edges.
    int32_t (*inside)(void*, const present::core::PictureRect&, int32_t x, int32_t y){};
    /// Fills a rectangle with the given colour.
    void (*solid)(void*, const present::core::PictureRect&, uint32_t colour){};
    /// Draws from the origin to the pointer in the given colour.
    void (*line)(void*, int32_t x, int32_t y, int32_t end_x, int32_t end_y, uint32_t colour){};
};

/// Checks the cursor against the drag area in window coordinates.
///
/// @param game match with the game window handle
/// @param area inclusive drag rectangle in pixels
/// @param hooks window, cursor and rectangle operations
/// @return true inside the area
[[nodiscard]] bool ui_hud_cursor_in_drag_area(
    const KingdomsGame& game, const present::core::PictureRect& area, const HudDragHooks& hooks
);

/// Marks the drag origin and draws a line to the pointer while dragging.
///
/// @param drag current drag in pixels
/// @param hooks rectangle and line drawing
void ui_hud_draw_drag_marker(const HudDrag& drag, const HudDragHooks& hooks);

/// Services for the selected unit and feature displays. A missing service stops
/// the program when that service is needed.
struct CardHooks {
    void* context{};
    gui::ToolkitStore store{};
    gui::ToolkitHooks toolkit{};
    uint32_t game_mode{};
    /// Resolves the unit's definition reference.
    const KingdomsUnitDef* (*definition)(void*, oa_ref32){};
    /// Resolves a type index in the match's definition table.
    const KingdomsUnitDef* (*type)(void*, uint16_t){};
    /// Resolves the unit's seat reference.
    const KingdomsPlayer* (*owner)(void*, oa_ref32){};
    /// Resolves a custom name stored with the unit.
    const char* (*suffix)(void*, oa_ref32){};
    /// Looks up a feature name or description in the active language.
    const char* (*lookup)(void*, const char*){};
    /// Replaces a control's caption with the supplied text and style.
    void (*caption)(void*, KingdomsWindow&, const char*, int32_t){};
    /// Sets the maximum of the animated bar's ProgressBar child.
    void (*progress_limit)(void*, KingdomsWindow&, uint32_t){};
    /// Sets the missing amount of the animated bar's ProgressBar child.
    void (*progress_amount)(void*, KingdomsWindow&, uint32_t){};
    /// Returns the unit's whole veteran level, capped at ten.
    int32_t (*level)(void*, const KingdomsUnit&){};
    /// Returns the size in bytes of the named archive member, zero for absent.
    int32_t (*picture_size)(void*, const char*){};
    /// Acquires an image by name and mode and returns its handle.
    int32_t (*load_picture)(void*, const char*, int32_t){};
    /// Returns the single selected slot, zero unless the selection has size one.
    uint16_t (*selected_slot)(void*, const HudSelection&){};
    /// Returns the referenced weapon's mana per shot divided by unit strength.
    double (*mana_cost)(void*, oa_ref32, const KingdomsUnit&){};
};

/// Updates the three weapon buttons for the single selected unit.
///
/// @param[in,out] panel window containing the UnitMenu
/// @param selection current selection count and last slot
/// @param units live slots, including the unused zero slot
/// @param hooks window and weapon services
/// @quirk A ready button already showing a nonzero state keeps that state
/// when its weapon is affordable but another weapon is selected.
void ui_hud_set_weapon_buttons(
    KingdomsWindow& panel,
    const HudSelection& selection,
    std::span<const KingdomsUnit> units,
    const CardHooks& hooks
);

/// Shows a unit's name, remaining health and mana, experience, picture and kills.
///
/// @param[in,out] bar bottom bar remembering the last picture type
/// @param unit unit to display, null to hide its controls
/// @param[in,out] panel unit information window
/// @param hooks match, image and control services
/// @quirk Negative health leaves the bar empty but counts as unsigned for its colour.
void ui_hud_fill_selected_unit_card(
    BottomBar& bar, const KingdomsUnit* unit, KingdomsWindow& panel, const CardHooks& hooks
);

/// Replaces the unit bars with the description of the feature under the pointer.
///
/// @param feature feature definition
/// @param[in,out] panel unit information window
/// @param show_names whether names may be included
/// @param show_details whether detailed captions are enabled
/// @param hooks text and control services
/// @quirk The kill count stays as it was when there is no text control.
void ui_hud_fill_unit_bars(
    const KingdomsFeature& feature,
    KingdomsWindow& panel,
    bool show_names,
    bool show_details,
    const CardHooks& hooks
);

#pragma pack(push, 1)

/// The unit information dialog owns the archive used to look up build pictures.
struct UnitInfoDialog {
    frontend::screens::HelpDialog base{};
    KingdomsGafFile pictures{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(UnitInfoDialog, 185);
OA_ASSERT_OFFSET(UnitInfoDialog, base, 0);
OA_ASSERT_OFFSET(UnitInfoDialog, pictures, 161);

/// Services shared by the unit information dialog and bottom bar.
/// Each missing operation stops the program the first time it is needed.
struct InfoHooks {
    void* context{};
    CardHooks card{};
    oa_ref32 desktop{};
    oa_ref32 dialog_calls{};
    int32_t panels{};
    bool show_names{};
    bool show_details{};
    /// Resolves a carried unit, its carrier, or its next passenger.
    const KingdomsUnit* (*unit)(void*, oa_ref32){};
    /// Resolves the feature under the pointer from its table and index.
    const KingdomsFeature* (*feature)(void*, oa_ref32, uint16_t){};
    /// Resolves a seat's resource history.
    const KingdomsPlayerPool& (*pool)(void*, oa_ref32){};
    /// Returns the hovered live unit or null.
    const KingdomsUnit* (*hover)(void*){};
    /// Tests whether a unit is visible to the viewer. A nonzero word means visible.
    int32_t (*sight)(void*, const KingdomsPlayer&, const KingdomsUnit&){};
    /// Counts live selected units of this player, excluding held units.
    int32_t (*count_selected)(void*, const KingdomsPlayer&){};
    /// Finds the next selected live unit from the starting unit, or null at the end.
    const KingdomsUnit* (*next_selected)(
        void*, const KingdomsPlayer&, const KingdomsUnit*, bool backwards
    ){};
    /// Supplies the text of the unit's current order.
    const char* (*action)(void*, const KingdomsUnit&){};
    /// Resolves the unit targeted by the current order or null.
    const KingdomsUnit* (*target)(void*, const KingdomsUnit&){};
    /// Gets the text lock for the current display.
    oa_ref32 (*get_lock)(void*){};
    /// Enters the lock, returning the protected display.
    oa_ref32 (*acquire)(void*, oa_ref32){};
    /// Releases one level of the lock.
    void (*release)(void*, oa_ref32){};
    /// Writes the pointer coordinates in screen pixels for this display.
    void (*cursor)(void*, oa_ref32, int32_t& x, int32_t& y){};
    /// Finds the desktop window by exact name and optional class, or null.
    KingdomsWindow* (*find)(void*, const char*, const char*){};
    /// Finds the type by the hit control's name reference. Zero means no match.
    uint16_t (*type_id)(void*, oa_ref32){};
    /// Allocates the dialog in the screen's store, returning null if full.
    UnitInfoDialog* (*allocate)(void*, uint32_t bytes){};
    /// The screen owner supplies the dialog counts and loader when opening a new dialog.
    frontend::screens::ScreenMenuState* menu{};
    const frontend::screens::ScreenHooks* screen{};
    /// Opens the archive and its optional palette. A nonzero word means success.
    int32_t (*load)(void*, KingdomsGafFile&, const char*){};
    /// Tests for a sequence without changing the current one.
    bool (*probe)(void*, KingdomsGafFile&, const char*){};
    /// Sets the image from the named file, sequence, frame and mode.
    void (*image)(void*, KingdomsWindow&, const char*, const char*, int32_t, int32_t){};
    /// Returns the signed motion scale in ticks per second.
    int32_t (*scale)(void*){};
};

/// Services for the new button and its pictures.
struct BuildButtonHooks {
    InfoHooks info{};
    gui::WindowHooks cursors{};
    /// Constructs a build button with the definition's help and attaches it to its panel.
    KingdomsWindow& (*create)(void*, KingdomsWindow&, const KingdomsUnitDef&, int32_t, int32_t){};
    /// Acquires the named button font and colour.
    void (*font)(void*, KingdomsWindow&, const char*, uint32_t){};
};

/// Adds a unit to the build menu, choosing its portrait, archive sequence or default artwork.
/// @param[in,out] menu grid and button archive
/// @param[in,out] desktop battle screen, or null
/// @param type definition of the unit to offer, or null
/// @param hooks desktop, control construction and picture services
void text_load_build_buttons(
    BuildMenu& menu,
    KingdomsWindow* desktop,
    const KingdomsUnitDef* type,
    const BuildButtonHooks& hooks
);

/// Sets the desktop help to the passenger count or the local mana amount and capacity.
/// @param[in,out] desktop window supplying the help text over the playfield
/// @param unit inspected or selected unit, or null for open ground
/// @param game local seat and resource pool
/// @param records window and text storage
/// @param hooks unit, passenger, language and history services
void info_desktop_help(
    KingdomsWindow& desktop,
    const KingdomsUnit* unit,
    const KingdomsGame& game,
    const gui::DesktopRecords& records,
    const InfoHooks& hooks
);

/// Updates the crystal, income and expense controls from the local resource history.
/// @param[in,out] menu unit panel containing the three controls
/// @param player local seat
/// @param records menu windows and text store
/// @param hooks player pool lookup and caption service
void info_resource_controls(
    KingdomsWindow& menu,
    const KingdomsPlayer& player,
    const gui::DesktopRecords& records,
    const InfoHooks& hooks
);

/// Resolves the feature when no visible unit covers it.
/// @param game last terrain pick and feature directory
/// @param hooks feature access and display preferences
/// @return the feature to show, or null on open ground or for a hidden detail
const KingdomsFeature* info_hover_feature(const KingdomsGame& game, const InfoHooks& hooks);

/// Resolves the viewed seat's order target and updates the action caption when present.
/// @param unit inspected or selected unit, or null for open ground
/// @param game viewing seat
/// @param[in,out] action optional action label
/// @param hooks order and caption services
/// @return The target of the current order or null for no visible target.
const KingdomsUnit* info_order_target(
    const KingdomsUnit* unit,
    const KingdomsGame& game,
    KingdomsWindow* action,
    const InfoHooks& hooks
);

/// Updates the hover and target cards, action text and local mogrium controls.
///
/// @param[in,out] bar bottom bar and picture cache
/// @param game seat, feature and player records
/// @param hooks display options, match and screen services
/// @quirk Sight follows the viewing seat while resource text follows the local seat.
void ui_hud_update_unit_info_text(BottomBar& bar, const KingdomsGame& game, const InfoHooks& hooks);

/// Builds the unit information dialog and opens its picture archive.
///
/// @param[out] dialog new dialog in the screen store
/// @param game current match for dialog placement
/// @param hooks dialog and archive services
/// @return the initialized dialog
UnitInfoDialog&
ui_hud_load_unit_info_art(UnitInfoDialog& dialog, KingdomsGame& game, const InfoHooks& hooks);

/// Shows the build picture and the three movement figures for one unit type.
///
/// @param[in,out] dialog unit information dialog
/// @param type definition index
/// @param hooks definition, picture and text services
/// @quirk Speed and turn rate have a trailing space, acceleration has none.
void ui_hud_format_motion_stats(UnitInfoDialog& dialog, uint16_t type, const InfoHooks& hooks);

/// Shows the type under the pointer, preferring a named control to a visible unit.
///
/// @param game viewing seat and players
/// @param hooks display, dialog and unit services
void ui_hud_open_unit_info(KingdomsGame& game, const InfoHooks& hooks);

/// Marks the unit information dialog for closing on an Ok click.
///
/// @param[in,out] dialog recipient of the click
/// @param event control notification
/// @param hooks screen store for the sending control
void ui_hud_close_unit_info(
    UnitInfoDialog& dialog, const gui::WindowNotify& event, const CardHooks& hooks
);

} // namespace oa::kingdoms::ui::hud
