// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The War Room's house screens: the console of the player's house, what its
// leader does with the members and the house's texts, how a member leaves,
// what a player in no house reads, how they answer an invitation, and how
// they create a house. They ask the shared Boneyards service,
// and the multiplayer screens show them.
#pragma once

#include "oa/boneyards/kingdoms_ui_screens_by_nni.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile.hpp"
#include "oa/boneyards/service.hpp"
#include "oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace oa::boneyards::kingdoms_crusades {
struct CrestPictures;
}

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

    /// Names the pictures a new house's crest is painted with. Without any the
    /// crest cannot be changed.
    ///
    /// @param pictures the pictures, which must outlive the screens; may be null
    void set_crests(const kingdoms_crusades::CrestPictures* pictures);

    /// Names the dialogues that ask a player without a side for one before they
    /// create a house. Without any such a player cannot create one.
    ///
    /// @param dialogues the dialogues, which must outlive the screens; may be null
    void set_profiles(kingdoms_ui_screens_by_profile::ProfileDialogues* dialogues);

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

    /// Takes one of the replies the service's house_take gives. One for a
    /// screen that is not open changes nothing. That a house's texts could not
    /// be set, or a change of its members was refused, is told whichever
    /// screen is open.
    ///
    /// @param reply the reply
    void take(const HouseReply& reply);

    /// Takes a house's invitation, at login or while the player is online.
    ///
    /// The dialogue that answers it opens with show_invitation(). While the
    /// player has yet to answer another house, this one is only told: the
    /// server names the houses that invited one after the other.
    ///
    /// @param invitation the house
    /// @param text the server's sentence about it; may be null
    void invited(const HouseInvitation& invitation, const char* text);

    /// Opens the dialogue that answers an invitation, once for each, unless
    /// another screen of these is open. Call while the player is at a console.
    void show_invitation();

    /// Asks for the members of the console's house again, after the server has
    /// told the player something that may have changed them.
    void members_may_differ();

    /// Returns, once, the player's place in the Crusades after it was read
    /// again or changed here.
    [[nodiscard]] std::optional<kingdoms_ui_screens_by_profile::Standing> takes_standing();

    /// Returns what a player is asked before they invite another into their house.
    ///
    /// @param name the player to invite
    [[nodiscard]] static std::string invite_question(const std::string& name);

    /// Asks the server to invite a player into a house. A refusal is told, and
    /// the server tells of the player's answer in a message of its own.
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

    /// Returns, once, the console of pages the player asked for: the news or the
    /// online help.
    [[nodiscard]] std::optional<kingdoms_ui_screens_by_nni::ContentsKind> takes_contents();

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

    /// Returns the most characters one of the entries for a new house holds.
    ///
    /// @param control the entry's name
    [[nodiscard]] std::size_t text_limit(std::string_view control) const override;

    /// Returns false: every entry of a house screen shows what is typed.
    [[nodiscard]] bool masked(std::string_view control) const override;

    /// Returns the two halves of the page beside the list, also under a menu,
    /// the five shields of a new house's crest, or the crest of the house that
    /// invited the player.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialoguePicture>
    pictures() const override;

    /// Returns the page's range and place.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueScroll scroll() const override;

    /// Moves the page.
    ///
    /// @param position steps below the first place
    void scroll_to(int32_t position) override;

    /// Paints the crest again after one of its sliders moved.
    ///
    /// @param[in,out] panel the panel showing
    /// @param slider the slider's name
    /// @param value its new value
    void slid(oa::formats::gui::Widget& panel, std::string_view slider, int32_t value) override;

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

    /// Closes a member's menu, or turns the crest to the shield pressed.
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
