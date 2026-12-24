// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Control dialog of a network battle: the host puts players out with it.
#pragma once

#include "network_box.hpp"
#include "oa/kingdoms/netgame/records.hpp"

#include <memory>
#include <string>

namespace oa::kingdoms::app {

/// The installed MultiPlayerControl screen: one row per player who can be put
/// out, each with a Boot lamp. Ok asks about every lit player in turn, and Yes
/// sends the rejection to the whole session. The dialog closes after the last
/// question.
class ControlScreen final : public NetworkBox {
  public:

    /// Reads the installed screen, centres it in the battlefield and fills its rows.
    /// @param store the installation's files, which outlive the dialog
    /// @param width display width
    /// @param height display height
    /// @param[in,out] session the room's match and delivery services
    /// @param players player information
    /// @param[out] problem why the screen could not be read
    /// @return the open dialog, or null with the problem set
    static std::unique_ptr<ControlScreen> open(
        const AssetStore& store,
        int32_t width,
        int32_t height,
        netgame::records::Session& session,
        const PlayerInfoSource& players,
        std::string& problem
    );

  protected:

    /// Passes an activated button to the dialog's handler.
    /// @param button the button's window
    void run_button(oa_ref32 button) override;
    /// Fills the rows again, with a notice, when the number of players has changed.
    void check_players() override;
    /// Sends the rejection for Yes, and asks about the next lit player.
    /// @param choice Yes 4 or No 8
    void answered(int32_t choice) override;

  private:

    /// Keeps the match and its services. open() reads the screen.
    /// @param[in,out] session the room's match and delivery services
    /// @param players player information
    ControlScreen(netgame::records::Session& session, const PlayerInfoSource& players)
        : NetworkBox("Control", players), session_(session) {}

    /// Passes a button's activation, or the end of the questions, to the dialog.
    void activate(ui::ingame_menus::Click click);
    /// Asks about the next lit player, or tells the dialog that none is left.
    void ask_next();

    netgame::records::Session& session_;
    ui::ingame_menus::BootQueue queue_{};
};

} // namespace oa::kingdoms::app
