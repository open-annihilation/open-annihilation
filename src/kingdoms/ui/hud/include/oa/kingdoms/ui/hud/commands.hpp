// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build menu, command buttons and the progress readout.
#pragma once

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/ui.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/orders/seat_orders.hpp"
#include "oa/kingdoms/ui/gui/desktop_buttons.hpp"
#include "oa/kingdoms/ui/gui/toolkit_hooks.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/kingdoms/ui/ingame_menus/battle_menus.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::hud {

/// Names this part of the battle display still has to implement.
[[nodiscard]] std::span<const std::string_view> not_implemented_commands() noexcept;

/// The screen owner's window records and services. Each service is required when called.
struct CommandUi {
    void* context{};
    gui::ToolkitStore store{};
    gui::ToolkitHooks hooks{};
    /// Acquires the interface lock and returns the locked service reference.
    oa_ref32 (*lock)(void*){};
    /// Releases the interface lock.
    void (*unlock)(void*){};
    /// Finds the InGameDesktop panel and returns it only if it is an in-game desktop.
    KingdomsWindow* (*desktop)(void*){};
};

#pragma pack(push, 1)

/// Build-button dimensions and placement on the battle screen, in pixels and cells.
struct BuildMenu {
    int32_t width{};
    int32_t height{};
    int32_t count{};
    int32_t columns{};
    int32_t rows{};
    int32_t span_x{};
    int32_t span_y{};
    uint8_t bottom_up{};
    KingdomsGafFile art{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(BuildMenu, 53);
OA_ASSERT_OFFSET(BuildMenu, width, 0);
OA_ASSERT_OFFSET(BuildMenu, height, 4);
OA_ASSERT_OFFSET(BuildMenu, count, 8);
OA_ASSERT_OFFSET(BuildMenu, columns, 12);
OA_ASSERT_OFFSET(BuildMenu, rows, 16);
OA_ASSERT_OFFSET(BuildMenu, span_x, 20);
OA_ASSERT_OFFSET(BuildMenu, span_y, 24);
OA_ASSERT_OFFSET(BuildMenu, bottom_up, 28);
OA_ASSERT_OFFSET(BuildMenu, art, 29);

/// Positions the desktop's build buttons and resizes their panel.
/// @param[in,out] menu measured grid and resulting button count
/// @param[in,out] desktop root of the battle controls
/// @param ui records and window services
void ui_hud_open_build_menu(BuildMenu& menu, KingdomsWindow& desktop, CommandUi& ui);

/// Measures the area beside the unit panel and above the bottom bar, then lays out the grid.
/// @param[in,out] menu cell dimensions and resulting layout
/// @param[in,out] desktop root of the battle controls, or null
/// @param ui records and window services
/// @param screen desktop service supplying the screen dimensions for absent panels
void ui_hud_place_unit_menu(
    BuildMenu& menu, KingdomsWindow* desktop, CommandUi& ui, oa_ref32 screen
);

/// Docks the panels against the lower corners and refits the build grid.
/// @param[in,out] menu build cells and their available area
/// @param[in,out] desktop resized battle screen
/// @param ui window records and layout notifications
/// @param screen desktop service for the dimensions of a screen without panels
/// @return false to continue the desktop refresh
bool ui_hud_align_unit_menu(
    BuildMenu& menu, KingdomsWindow& desktop, CommandUi& ui, oa_ref32 screen
);

/// Services for build buttons. A missing operation ends the program when used.
struct BuildMenuHooks {
    void* context{};
    /// Opens the picture collection by path, returning success in the result word.
    uint32_t (*load_gaf)(void*, KingdomsGafFile&, const char*){};
    /// Measures the available cells and places the buttons under the given desktop.
    void (*place)(void*, BuildMenu&, KingdomsWindow&){};
};

/// Prepares the build menu and loads the button pictures.
///
/// @param[in,out] menu placement and pictures, retaining the column count
/// @param hooks picture loader
/// @return the same menu, including when the picture file is unavailable
BuildMenu& ui_hud_load_build_buttons(BuildMenu& menu, const BuildMenuHooks& hooks);

/// Hides the build menu and lays out the buttons using its cell size.
///
/// @param[in,out] menu saved dimensions and placement
/// @param[in,out] desktop battle screen, or null to leave the menu alone
/// @param ui window store
/// @param hooks layout service
void ui_hud_close_build_menu(
    BuildMenu& menu, KingdomsWindow* desktop, CommandUi& ui, const BuildMenuHooks& hooks
);

/// Detaches and destroys each build button, then resets the button count.
///
/// @param[in,out] menu button counter
/// @param[in,out] desktop battle screen, or null to leave the count alone
/// @param ui window store
/// @param hooks window teardown and storage release
/// @quirk An already empty build menu keeps its visibility.
void ui_hud_refresh_build_menu(
    BuildMenu& menu, KingdomsWindow* desktop, CommandUi& ui, const gui::DesktopButtonHooks& hooks
);

#pragma pack(push, 1)

/// State kept while a dialog covers the battle display.
struct BattleHold {
    /// Saves the current pause state and stops the local clock.
    /// @param[in,out] game match under the menu
    void pause(KingdomsGame& game);
    /// Restores the local clock without disturbing other flags.
    /// @param[in,out] game match uncovered by the menu
    void restore(KingdomsGame& game) const;

    uint8_t paused{};
    uint8_t hidden_menu{};
    uint8_t dismiss_menu{};
    uint8_t refresh_selection{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(BattleHold, 4);
OA_ASSERT_OFFSET(BattleHold, paused, 0);
OA_ASSERT_OFFSET(BattleHold, hidden_menu, 1);
OA_ASSERT_OFFSET(BattleHold, dismiss_menu, 2);
OA_ASSERT_OFFSET(BattleHold, refresh_selection, 3);

/// Marks every top-level window for closing under the desktop lock.
///
/// @param[in,out] ui lock and window store
/// @param desktop top-level window list
void ui_hud_close_all_windows(CommandUi& ui, const KingdomsUiBlock& desktop);

/// Saves the battle display state and switches to the menu cursor.
///
/// @param[in,out] ui desktop and cursor services
/// @param[in,out] menus match and F2 dialog
/// @param[in,out] saved state to restore when the dialog closes
/// @param force_refresh clear the selection display even if empty
/// @param hide_menu hide the enabled battle menu
/// @param dismiss_menu close the battle menu on return
/// @param hooks selection and cursor operations
/// @return the saved state
/// @quirk Multiplayer leaves the saved pause byte untouched.
BattleHold& ui_hud_query_desktop_panel(
    CommandUi& ui,
    ingame_menus::Menus& menus,
    BattleHold& saved,
    uint8_t force_refresh,
    uint8_t hide_menu,
    uint8_t dismiss_menu,
    int32_t,
    const DesktopHooks& hooks
);

/// Restores the battle display after a dialog closes.
///
/// @param[in,out] ui desktop and cursor services
/// @param[in,out] menus match and F2 dialog
/// @param saved state held by the closing dialog
/// @param hooks selection, mouse and cursor operations
/// @quirk A closing desktop still processes mouse input and applies the resting cursor.
void ui_hud_query_desktop(
    CommandUi& ui, ingame_menus::Menus& menus, const BattleHold& saved, const DesktopHooks& hooks
);

/// Changes the progress value within the bar's current range.
///
/// @param[in,out] ui window services
/// @param[in,out] owner window containing the progress bar
/// @param value requested progress in bar units
/// @param hooks progress control operations
void ui_hud_find_progress_bar(
    CommandUi& ui, KingdomsWindow& owner, int32_t value, const DesktopHooks& hooks
);

/// Writes the progress bar's stored setting independently of its fill.
///
/// @param[in,out] ui window services
/// @param[in,out] owner window containing the progress bar
/// @param setting value to store
void ui_hud_find_progress(CommandUi& ui, KingdomsWindow& owner, int32_t setting);

/// Changes the progress bar's upper limit without adjusting its value.
///
/// @param[in,out] ui window services
/// @param[in,out] owner window containing the progress bar
/// @param limit maximum progress in bar units
void ui_hud_find_progress_widget(CommandUi& ui, KingdomsWindow& owner, int32_t limit);
#pragma pack(push, 1)

/// Accumulates orders, command availability and button pictures for the selection.
struct CommandSummary {
    uint32_t fire{};
    uint32_t move{};
    uint32_t stance{};
    uint32_t active{};
    uint32_t weapon{};  ///< one-based slot, zero for none, four for mixed
    uint32_t weapons{}; ///< one bit for each slot with pictures
    uint32_t cloak{};
    uint8_t stop{};
    uint8_t attack{};
    uint8_t can_move{};
    uint8_t guard{};
    uint8_t patrol{};
    uint8_t load{};
    uint8_t heal{};
    uint8_t clear{};
    uint8_t capture{};
    uint8_t blast{};
    uint32_t count{};
    int32_t images[3][4]{}; ///< up, down, disabled and selected for each of the unit's three slots
    KingdomsStringObject labels[3]{};
    uint16_t unit_type{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(CommandSummary, 0x8c);
OA_ASSERT_OFFSET(CommandSummary, fire, 0);
OA_ASSERT_OFFSET(CommandSummary, move, 4);
OA_ASSERT_OFFSET(CommandSummary, stance, 8);
OA_ASSERT_OFFSET(CommandSummary, active, 0xc);
OA_ASSERT_OFFSET(CommandSummary, weapon, 0x10);
OA_ASSERT_OFFSET(CommandSummary, weapons, 0x14);
OA_ASSERT_OFFSET(CommandSummary, cloak, 0x18);
OA_ASSERT_OFFSET(CommandSummary, stop, 0x1c);
OA_ASSERT_OFFSET(CommandSummary, attack, 0x1d);
OA_ASSERT_OFFSET(CommandSummary, can_move, 0x1e);
OA_ASSERT_OFFSET(CommandSummary, guard, 0x1f);
OA_ASSERT_OFFSET(CommandSummary, patrol, 0x20);
OA_ASSERT_OFFSET(CommandSummary, load, 0x21);
OA_ASSERT_OFFSET(CommandSummary, heal, 0x22);
OA_ASSERT_OFFSET(CommandSummary, clear, 0x23);
OA_ASSERT_OFFSET(CommandSummary, capture, 0x24);
OA_ASSERT_OFFSET(CommandSummary, blast, 0x25);
OA_ASSERT_OFFSET(CommandSummary, count, 0x26);
OA_ASSERT_OFFSET(CommandSummary, images, 0x2a);
OA_ASSERT_OFFSET(CommandSummary, labels, 0x5a);
OA_ASSERT_OFFSET(CommandSummary, unit_type, 0x8a);

/// Creates button pictures in the active interface.
struct SummaryHooks {
    void* context{};
    /// Creates an image on the locked interface from width, height, picture and flags.
    /// Returns the signed handle or -1 on failure. A missing hook ends the program.
    int32_t (*image)(void*, oa_ref32, int32_t, int32_t, oa_ref32, uint32_t){};
};

/// Clears the orders and button handles for a new selection, keeping the label buffers.
///
/// @param[in,out] summary the menu's selection state
/// @param desktop the open desktop, or null to leave the selection alone
void ui_hud_reset_selected_orders(CommandSummary& summary, const KingdomsWindow* desktop);

/// Combines one selected unit's orders with the summary and updates the button pictures.
///
/// Heal and clear require every unit to allow them. The other command flags accumulate.
/// @param[in,out] summary the menu's selection state
/// @param desktop the open desktop, or null to leave the selection alone
/// @param unit the next selected unit
/// @param[in,out] ui the interface lock, image service and storage for unit records and labels
/// @param hooks the picture loader
void ui_hud_merge_selected_orders(
    CommandSummary& summary,
    const KingdomsWindow* desktop,
    const KingdomsUnit& unit,
    CommandUi& ui,
    const SummaryHooks& hooks
);

/// The lamps the player pressed since the selection was last shown.
///
/// A pressed lamp lights at once. The units take the order when the battle
/// next moves on, which it does not do while it is paused.
struct PressedLamps {
    std::optional<uint32_t> stance{}; ///< 0 passive, 1 defensive, 2 offensive
    std::optional<uint32_t> active{}; ///< 1 activated, 0 not
    std::optional<uint32_t> cloak{};  ///< 1 cloaked, 0 not
    uint32_t tick{};                  ///< the battle's tick at the last press
};

/// Notes the lamp a unit-menu button lights. A button without a lamp is ignored.
///
/// @param[in,out] lamps the lamps pressed for this selection
/// @param name the button's name, ignoring letter case
/// @param tick the battle's tick at the press
void press_lamp(PressedLamps& lamps, std::string_view name, uint32_t tick);

/// Puts the pressed lamps in place of the units' own orders in the summary.
///
/// A lamp is forgotten once the battle has moved on and the units agree with it.
/// An order the selection does not have stays without one.
/// @param[in,out] lamps the lamps pressed for this selection
/// @param[in,out] summary the selected units' orders, merged
/// @param tick the battle's tick now
void show_pressed_lamps(PressedLamps& lamps, CommandSummary& summary, uint32_t tick);

/// The selection display's last update after refreshing the commands.
struct CommandMenuHooks {
    void* context{};
    /// Updates weapon choices from the single selected unit. Required even without UnitMenu.
    void (*set_weapon_buttons)(void*, CommandSummary&, KingdomsWindow&){};
};

/// Displays the available commands and gives their buttons the selected units' states.
///
/// @param[in,out] summary selection and images handed on to the buttons
/// @param[in,out] desktop battle screen, or null to skip the update
/// @param ui window and image services
/// @param hooks final single-unit update
void ui_hud_build_command_menu(
    CommandSummary& summary, KingdomsWindow* desktop, CommandUi& ui, const CommandMenuHooks& hooks
);

/// Clears the unit commands while keeping the crystal ball, help and mana indicators.
///
/// @param[in,out] desktop battle screen, or null for no display
/// @param ui window store
void ui_hud_set_unit_menu_help(KingdomsWindow* desktop, CommandUi& ui);

/// Sends a left press and release at the button's top left corner.
///
/// @param[in,out] button command to click, or null for no action
/// @param ui window handlers
void ui_hud_click_command_button(KingdomsWindow* button, CommandUi& ui);

/// Clicks the command named by a keyboard shortcut while holding the interface lock.
///
/// @param[in,out] game match whose move mode can change
/// @param command shortcut name, ignoring letter case
/// @param ui window store, desktop lookup and pointer handlers
/// @quirk MoveFight sets the fight flag after clicking Move.
void ui_hud_sync_patrol_buttons(KingdomsGame& game, const char* command, CommandUi& ui);

/// Match services for the unit menu. An unbound call ends the program and names it.
struct DispatchHooks {
    void* context{};
    /// Returns the single selected unit's slot, zero when there is none. Only the
    /// slot word is read. The selection display supplies this call.
    uint16_t (*selected_slot)(void* context){};
    /// Asks combat to change a unit's weapon. The full index is passed, and
    /// combat decides whether the unit can switch and starts its script.
    void (*switch_weapon)(void* context, KingdomsUnit& unit, uint32_t index){};
    /// Plays a named sound at the given priority, flags and volume. Audio
    /// looks up or adds the sound and the command ignores the play result.
    void (*play_named_sound)(
        void* context, const char* name, int32_t priority, int32_t flags, int32_t volume
    ){};
};

/// Applies the command named by the control that sent a unit-menu notification.
///
/// A mode change clears the pending move flags. Standing orders use the match's
/// current mouse modifiers. Weapon buttons walk the local seat's inclusive range.
///
/// @param[in,out] ui windows and control state
/// @param[in,out] summary standing orders and switches shown for the selection
/// @param desktop battle desktop, or null to ignore the command
/// @param event the control notification, or null to ignore it
/// @param[in,out] game current match
/// @param[in,out] issue order tables, bounded lists, clock seed and order services
/// @param[in,out] random_state match draw state for issued orders
/// @param hooks selection, combat and sound services
/// @quirk Stance buttons write the move field. Wrapping the cloak button sends
///        CLOAK_OFF but leaves the summary's cloak field set.
void ui_hud_sync_command_buttons(
    CommandUi& ui,
    CommandSummary& summary,
    const KingdomsWindow* desktop,
    const gui::WindowNotify* event,
    KingdomsGame& game,
    sim::orders::CommandIssue& issue,
    uint32_t& random_state,
    const DispatchHooks& hooks
);
} // namespace oa::kingdoms::ui::hud
