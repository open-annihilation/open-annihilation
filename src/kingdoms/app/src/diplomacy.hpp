// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The diplomacy dialog of a network battle.
#pragma once

#include "menu_controls.hpp"
#include "widget_desk.hpp"
#include "oa/kingdoms/ui/ingame_menus/menu_actions.hpp"

#include <memory>
#include <string>

namespace oa::kingdoms::app {

/// The match services the dialog asks for. Each one reached must be bound.
struct DiplomacyServices {
    void* context{};
    /// Returns the setup block a player's information reference names.
    KingdomsPlayerInfo& (*info)(void*, oa_ref32 player_info){};
    /// Gives the local player's selected units to a seat.
    void (*share_units)(void*, uint8_t seat){};
    /// Shares or stops sharing the local player's sight with a seat.
    void (*share_map)(void*, uint8_t seat, bool enabled){};
};

/// The installed Diplomacy screen, filled by the game's routine and answered
/// by its button handler.
class DiplomacyScreen {
  public:

    /// Reads the installed screen, centres it in the play area and fills its rows.
    /// @param store the installation's files
    /// @param width display width
    /// @param height display height
    /// @param play_width width of the play area, left of the side panel
    /// @param game seats, sides and the local player
    /// @param console chat recipients
    /// @param services player information and sharing
    /// @param[out] problem why the screen could not be read
    /// @return the open dialog, or null with the problem set
    static std::unique_ptr<DiplomacyScreen> open(
        const AssetStore& store,
        int32_t width,
        int32_t height,
        int32_t play_width,
        const KingdomsGame& game,
        const ui::console::ConsoleDialog& console,
        const DiplomacyServices& services,
        std::string& problem
    );

    /// Draws the dialog over the frame.
    /// @return empty on success or what could not be drawn
    [[nodiscard]] std::string
    draw(AssetStore& store, present::surface::Frame& frame, PictureCache& cache);

    /// Presses the control under the pointer: a check box changes, a button runs.
    /// @param x pointer x in the frame
    /// @param y pointer y in the frame
    /// @param[in,out] game players and their mana shares
    /// @param[in,out] console chat recipients
    /// @return the control's name, empty when no enabled control is there
    std::string
    press(int32_t x, int32_t y, KingdomsGame& game, ui::console::ConsoleDialog& console);

    /// Presses the button the screen's help text names for Escape.
    /// @param[in,out] game players and their mana shares
    /// @param[in,out] console chat recipients
    /// @return the button's name, empty when the screen names none
    std::string escape(KingdomsGame& game, ui::console::ConsoleDialog& console);

    /// @return whether Ok or Cancel closed the dialog
    [[nodiscard]] bool closed();

    /// One line naming the dialog's position and each shown row's boxes.
    [[nodiscard]] std::string describe() const;

    DiplomacyScreen(const DiplomacyScreen&) = delete;
    DiplomacyScreen& operator=(const DiplomacyScreen&) = delete;
    /// Releases the dialog's records.
    ~DiplomacyScreen();

  private:

    DiplomacyScreen() = default;
    struct Parts;
    std::unique_ptr<Parts> parts_;

    /// Runs one button's handler.
    void run_button(oa_ref32 button, KingdomsGame& game, ui::console::ConsoleDialog& console);
};

} // namespace oa::kingdoms::app
