// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The diplomacy dialog of a network battle.
#pragma once

#include "network_box.hpp"

#include <memory>
#include <string>

namespace oa::kingdoms::app {

/// The match services the dialog asks for. Each one reached must be bound.
struct DiplomacyServices {
    PlayerInfoSource players{};
    void* context{};
    /// Gives the local player's selected units to a seat.
    void (*share_units)(void*, uint8_t seat){};
    /// Shares or stops sharing the local player's sight with a seat.
    void (*share_map)(void*, uint8_t seat, bool enabled){};
};

/// The installed Diplomacy screen, filled by the game's routine and answered
/// by its button handler.
class DiplomacyScreen final : public NetworkBox {
  public:

    /// Reads the installed screen, centres it in the battlefield and fills its rows.
    /// @param store the installation's files, which outlive the dialog
    /// @param width display width
    /// @param height display height
    /// @param[in,out] game seats, sides and the local player, with the mana shares Ok sets
    /// @param[in,out] console chat recipients, which Ok sets
    /// @param services player information and sharing
    /// @param[out] problem why the screen could not be read
    /// @return the open dialog, or null with the problem set
    static std::unique_ptr<DiplomacyScreen> open(
        const AssetStore& store,
        int32_t width,
        int32_t height,
        KingdomsGame& game,
        ui::console::ConsoleDialog& console,
        const DiplomacyServices& services,
        std::string& problem
    );

  protected:

    /// Passes an activated button to the dialog's handler.
    /// @param button the button's window
    void run_button(oa_ref32 button) override;
    /// Fills the rows again, with a notice, when the number of players has changed.
    void check_players() override;

  private:

    /// Keeps the records Ok changes. open() reads the screen.
    /// @param[in,out] game seats, sides and the local player
    /// @param[in,out] console chat recipients
    /// @param services player information and sharing
    DiplomacyScreen(
        KingdomsGame& game, ui::console::ConsoleDialog& console, const DiplomacyServices& services
    )
        : NetworkBox("Diplomacy", services.players), game_(game), console_(console),
          services_(services) {}

    KingdomsGame& game_;
    ui::console::ConsoleDialog& console_;
    DiplomacyServices services_;
};

} // namespace oa::kingdoms::app
