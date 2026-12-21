// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The War Room's house screens: the console of the player's house, what its
// leader does with the members, and what a player in no house reads. They ask
// the shared Boneyards service, and the multiplayer screens show them.
#pragma once

#include "oa/boneyards/service.hpp"
#include "oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace oa::boneyards::kingdoms_ui_screens_by_houses {

/// The house screens of one War Room session, in the order they opened.
///
/// Replies arrive through the service's pump, on the thread that calls these
/// functions, and through take(). The object must stay in place until that
/// service is closed. A reply to a screen that has closed changes nothing.
class HouseDialogues final : public oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue {
  public:

    /// Creates the screens with none open.
    HouseDialogues();
    /// Closes the page's fonts.
    ~HouseDialogues() override;
    HouseDialogues(const HouseDialogues&) = delete;
    HouseDialogues& operator=(const HouseDialogues&) = delete;

    /// Names the folder of the fonts the house's page is set in.
    ///
    /// @param folder UTF-8 path of the folder
    void set_font_folder(std::string folder);

    /// Binds the service the screens ask, and closes any screen open.
    ///
    /// @param service the open session's service; null when the session ends
    void bind(const BoneyardsService* service);

    /// Names the player, whose own profile says which house they belong to.
    ///
    /// @param user_id the logged-in player
    void set_player(uint32_t user_id);

    /// Asks for the player's profile, then opens the screen that fits it.
    ///
    /// A member gets their house's console, of honour or of terror by their
    /// side. Anyone else reads how to join a house. A profile that says nothing
    /// of houses opens nothing.
    ///
    /// @return false when no service is bound or nobody is logged in
    bool enter();

    /// Takes one of the replies the service's house_take gives. Without an open
    /// console it changes nothing.
    ///
    /// @param reply the reply
    void take(const HouseReply& reply);

    /// Returns what a player is asked before they invite another into their house.
    ///
    /// @param name the player to invite
    [[nodiscard]] static std::string invite_question(const std::string& name);

    /// Asks the server to invite a player into a house. The answer goes to the
    /// player invited; nothing here follows it.
    ///
    /// @param user_id the player to invite
    /// @param house_id the house of the player who invites
    void invite(uint32_t user_id, uint32_t house_id);

    /// Returns how many members the console's house has; 0 before they are known.
    [[nodiscard]] std::size_t member_count() const noexcept;
    /// Returns the leader's name; empty before it is known.
    [[nodiscard]] std::string leader_name() const;

    /// Tells, once, that the player pressed the console's way to the map of Darien.
    [[nodiscard]] bool takes_map();

    /// Returns the screen in front, by its panel's name; empty when none is open.
    [[nodiscard]] std::string_view screen() const override;

    /// Tells whether a screen is still open.
    ///
    /// @param screen a screen; one these dialogues never show counts as open
    [[nodiscard]] bool holds(std::string_view screen) const override;

    /// Fills a newly loaded panel.
    ///
    /// @param[in,out] panel the panel, its controls in file order
    /// @param files the installed game files
    void opened(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;

    /// Shows what the server has answered since the last call.
    ///
    /// @param[in,out] panel the panel showing
    /// @param files the installed game files
    /// @return true when something on the screen changed
    bool refresh(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;

    /// Keeps the console's list and button right while a menu stands on it.
    ///
    /// @param screen the screen under the one in front
    /// @param[in,out] panel its panel
    /// @return true when the panel changed
    bool refresh_under(std::string_view screen, oa::formats::gui::Widget& panel) override;

    /// Takes a press of a button.
    ///
    /// @param[in,out] panel the panel showing
    /// @param control the control's name
    void press(oa::formats::gui::Widget& panel, std::string_view control) override;

    /// Closes the screen in front without sending anything.
    void dismiss() override;

    /// Returns what the player is to read in a message box, once.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueNotice take_notice() override;

    /// Sends the action the player was asked about last.
    void agree() override;

    /// Returns 0: no house screen here has an entry.
    [[nodiscard]] std::size_t text_limit(std::string_view control) const override;

    /// Returns false: no house screen here has an entry.
    [[nodiscard]] bool masked(std::string_view control) const override;

    /// Returns the two halves of the page beside the list, also under a menu.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialoguePicture>
    pictures() const override;

    /// Returns the page's range and place.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueScroll scroll() const override;

    /// Moves the page.
    ///
    /// @param position steps below the first place
    void scroll_to(int32_t position) override;

    /// Returns the console's list while the console is open, also under a menu.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialogueList>
    lists() const override;

    /// Shows a row's page beside the list.
    ///
    /// @param[in,out] panel the console's panel
    /// @param list the list box's name
    /// @param row the row, from 0
    void choose(oa::formats::gui::Widget& panel, std::string_view list, int32_t row) override;

    /// Takes a press on a row: the primary button chooses it, the secondary
    /// one opens a member's menu at the pointer.
    ///
    /// @param[in,out] panel the console's panel
    /// @param list the list box's name
    /// @param pressed the row, the place and the button
    void press_row(
        oa::formats::gui::Widget& panel,
        std::string_view list,
        const oa::kingdoms::ui::screens_multiplayer::DialogueRowPress& pressed
    ) override;

    /// Closes a member's menu.
    ///
    /// @param[in,out] panel the panel showing
    /// @param x the pointer's column on the screen
    /// @param y the pointer's row on the screen
    /// @param secondary true for the secondary button
    void
    pressed_away(oa::formats::gui::Widget& panel, int32_t x, int32_t y, bool secondary) override;

    /// Shades the line of a member's menu under the pointer.
    ///
    /// @param[in,out] panel the panel showing
    /// @param control the name of the button under the pointer; empty for none
    void pointed(oa::formats::gui::Widget& panel, std::string_view control) override;

    /// Tells, once, that the player pressed the console's way out of the War Room.
    [[nodiscard]] bool leaves() override;

  private:

    struct State;
    std::unique_ptr<State> state_;
};

} // namespace oa::boneyards::kingdoms_ui_screens_by_houses
