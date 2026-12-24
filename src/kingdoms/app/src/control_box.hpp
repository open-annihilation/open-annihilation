// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Control dialog of a network battle: the host puts players out with it.
#pragma once

#include "network_box.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/ui/screens_dialogs.hpp"

#include <memory>
#include <optional>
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

    /// Releases the dialog and an open question.
    ~ControlScreen() override;

    /// Draws the box, and over it the open question. Only the front one stays bright.
    /// @param store the installation's files
    /// @param[in,out] frame destination
    /// @param[in,out] cache picture and font cache
    /// @param dim called once, before the box in front of all the others is drawn
    /// @return empty on success or what could not be drawn
    [[nodiscard]] std::string draw(
        AssetStore& store, present::surface::Frame& frame, PictureCache& cache, const Dim& dim
    ) override;
    /// Takes one event. An open question has all of them until it is answered.
    /// @param event the event, in the frame's coordinates
    /// @return the pressed control's name, "Yes" or "No" for an answer, or empty
    std::string take(const MenuEvent& event) override;
    /// @return the box's own line, with the words and buttons of an open question
    [[nodiscard]] std::string describe() const override;

  protected:

    /// Passes an activated button to the dialog's handler.
    /// @param button the button's window
    void run_button(oa_ref32 button) override;

  private:

    /// The question about one player, over the dialog.
    struct Question;

    /// Keeps the match and its services. open() reads the screen.
    /// @param store the installation's files, which outlive the dialog
    /// @param width display width
    /// @param height display height
    /// @param[in,out] session the room's match and delivery services
    /// @param players player information
    ControlScreen(
        const AssetStore& store,
        int32_t width,
        int32_t height,
        netgame::records::Session& session,
        const PlayerInfoSource& players
    );

    /// Passes a button's activation, or the end of the questions, to the dialog.
    void activate(ui::ingame_menus::Click click);
    /// Asks about the next lit player, or tells the dialog that none is left.
    void ask_next();
    /// Opens the question over the dialog.
    /// @param text the question's words
    void ask(const char* text);

    const AssetStore& store_;
    int32_t width_;
    int32_t height_;
    netgame::records::Session& session_;
    ui::ingame_menus::BootQueue queue_{};
    int32_t pointer_x_{};
    int32_t pointer_y_{};
    std::unique_ptr<Question> question_;
};

} // namespace oa::kingdoms::app
