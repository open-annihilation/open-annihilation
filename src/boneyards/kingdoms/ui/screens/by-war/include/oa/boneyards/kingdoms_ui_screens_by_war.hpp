// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The War Room's console: the chat of a gathering, the people in it, the chat
// areas with their gatherings, and the pages players send each other. It
// talks to the shared online session, and the multiplayer screens show it.
#pragma once

#include "oa/boneyards/kingdoms_ui_screens_by_gatherings.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_houses.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_battles.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_nni.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile.hpp"
#include "oa/boneyards/service.hpp"
#include "oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace oa::boneyards::kingdoms_crusades {
struct MarkerPictures;
}

namespace oa::boneyards::kingdoms_ui_screens_by_war {

/// The War Room console and the windows and dialogs over it.
///
/// The owner opens it once the player's dossier has arrived and passes it what
/// the online client reports. The game's multiplayer screens show it.
class WarConsole final : public oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue {
  public:

    /// Makes a closed console.
    WarConsole();
    /// Closes the console.
    ~WarConsole() override;
    WarConsole(const WarConsole&) = delete;
    WarConsole& operator=(const WarConsole&) = delete;

    /// Asks for the chat areas before login requests the player's dossier.
    /// @param service the online client's calls, copied
    void request_login_areas(const BoneyardsService& service);

    /// Opens the console and asks for the player's first gathering. On returning
    /// to the console it asks again for the areas and the player's profile.
    ///
    /// @param service the online client's calls, copied
    /// @param session the player's session record; its area is the one whose
    ///        gathering the player enters, the first when it is 0
    /// @param profiles the session's profile dialogues, which a person's menu
    ///        opens, and a player without a side who hosts or joins a
    ///        battle of the Crusades; kept until close()
    /// @param battles the session's battles, whose window is the console's
    ///        fourth tab; kept until close()
    /// @param gatherings the session's gathering, locator and Quick Play
    ///        dialogues, which the console's buttons open; kept until close(),
    ///        which ends them
    /// @param houses the session's house screens, which the Crusades' console
    ///        opens in place of Quick Play; kept until close()
    /// @param on_battles true to open on the battles, false on the people
    void open(
        const BoneyardsService& service,
        const SessionRecord& session,
        kingdoms_ui_screens_by_profile::ProfileDialogues& profiles,
        kingdoms_ui_screens_by_battles::BattleDialogues& battles,
        kingdoms_ui_screens_by_gatherings::Gatherings& gatherings,
        kingdoms_ui_screens_by_houses::HouseDialogues& houses,
        bool on_battles = false
    );

    /// Closes the console and forgets what it showed, the Crusades' panels
    /// too. The session stays with its owner.
    void close();

    /// Leaves the gathering the player is in, and its battles, and empties the
    /// list of people. The console stays as it is. The next open() goes back to
    /// the gathering, unless forget_gathering() is called first.
    void leave_gathering();

    /// At Play both players tell the chat service again which gathering they left.
    void battle_started();

    /// Lets the next open() enter the area's default gathering.
    void forget_gathering();

    /// Tells whether the console is open.
    /// @return true from open() to close()
    [[nodiscard]] bool is_open() const noexcept;

    /// Runs the console's clock, and that of the gathering dialogues.
    /// @param clock_ms the game's running clock, in milliseconds
    void pump(uint32_t clock_ms);

    /// Takes one chat area of the list open() asked for.
    void area_listed(uint32_t area_id, const char* name);

    /// Takes a gathering, or the news that one has gone.
    ///
    /// @param gone true when the gathering no longer exists
    /// @param gathering the gathering; id 0 marks the end of an empty list
    /// @param last true for the last row of a list that was asked for
    void room_listed(
        bool gone, const kingdoms_ui_screens_by_gatherings::Gathering& gathering, bool last
    );

    /// Takes the answer to making a gathering, and goes there.
    ///
    /// @param area_id its area; 0 when refused
    /// @param room_id its id; 0 when refused
    /// @param name its name
    void room_created(uint32_t area_id, uint32_t room_id, const char* name);

    /// Takes the answer to entering a gathering.
    /// @param result 0 when the player is in it
    void room_entered(int32_t result);

    /// Returns the area of the gathering the player is in, 0 for none.
    [[nodiscard]] uint32_t area() const noexcept;

    /// Takes a member of the gathering who arrived, changed or left.
    ///
    /// @param left true when they left
    /// @param user_id the member
    /// @param name their name
    /// @param latency how fast their connection is, from 1
    /// @param icon their rank's picture
    /// @param rank their rank
    /// @param allegiance their side
    void room_member(
        bool left,
        uint32_t user_id,
        const char* name,
        int32_t latency,
        int32_t icon,
        int32_t rank,
        const char* allegiance
    );

    /// Takes the house of a member room_member() has just reported.
    ///
    /// @param user_id the member
    /// @param house_id their house; 0 when they are in none
    void member_house(uint32_t user_id, uint32_t house_id);

    /// Takes a line said in the gathering, or whispered to the player.
    void chat_message(uint32_t user_id, const char* text);

    /// Shows a battle report in the console's talk.
    void game_message(const char* text);

    /// Joins or leaves the gathering from the battle room.
    void set_public_chat(bool enabled) override;

    /// Handles a battle room whisper or page and keeps the reply in the room.
    /// @param text the trimmed input line
    /// @return true if the line was a directed command
    [[nodiscard]] bool battle_command(std::string_view text) override;

    /// Sends the player's words with the battle room's mark.
    void say_in_gathering(std::string_view text) override;

    /// Takes the lines heard since the lamp was lit or the last call.
    [[nodiscard]] std::vector<oa::kingdoms::ui::screens_multiplayer::DialogueRow>
    take_gathering_chat() override;

    /// Takes the player's place in the Crusades after it was read again, as
    /// when they have joined a house or left one. Only the Crusades' console
    /// keeps it.
    ///
    /// @param standing the place
    void set_standing(const kingdoms_ui_screens_by_profile::Standing& standing);

    /// Invites a new player to try the Darien Crusades.
    /// @param markers the map's lettering, kept for the visit
    void tell_of_crusades(const kingdoms_crusades::MarkerPictures& markers);

    /// Takes a message for a box of its own, or a page from another player.
    void alert(const AlertReport& alert);

    /// Returns the screen in front; empty while the console is closed.
    [[nodiscard]] std::string_view screen() const override;

    /// Prepares a panel the screens have just loaded.
    /// @param[in,out] panel the panel
    /// @param files the installed game files
    void opened(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;

    /// Shows what changed on the screen in front.
    /// @param[in,out] panel its panel
    /// @param files the installed game files
    /// @return true when the panel changed
    bool refresh(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;

    /// Keeps the console's title, tabs and way out right while a dialogue stands on it.
    /// @param screen the screen under the one in front
    /// @param[in,out] panel its panel
    /// @return true when the panel changed
    bool refresh_under(std::string_view screen, oa::formats::gui::Widget& panel) override;

    /// Does what a button, a tab or a line of a row's menu is for.
    /// @param[in,out] panel the panel showing, with the text the player typed
    /// @param control the control's name
    void press(oa::formats::gui::Widget& panel, std::string_view control) override;

    /// Takes the choice of a battle by the keys.
    /// @param[in,out] panel the panel showing
    /// @param list the list's name
    /// @param row the row, from 0
    void choose(oa::formats::gui::Widget& panel, std::string_view list, int32_t row) override;

    /// Opens an area or a battle, enters a gathering, or opens the menu of a
    /// gathering or a person, or a person's profile. In the Crusades a member of
    /// a house can invite a person in none from their menu.
    /// @param[in,out] panel the panel showing
    /// @param list the list's name
    /// @param pressed the row, the place and the button
    void press_row(
        oa::formats::gui::Widget& panel,
        std::string_view list,
        const oa::kingdoms::ui::screens_multiplayer::DialogueRowPress& pressed
    ) override;

    /// Closes the menu of a row when the player presses beside it.
    void
    pressed_away(oa::formats::gui::Widget& panel, int32_t x, int32_t y, bool secondary) override;

    /// Shades the line of a row's menu under the pointer.
    /// @param[in,out] panel the panel showing
    /// @param control the control under the pointer; empty for none
    void pointed(oa::formats::gui::Widget& panel, std::string_view control) override;

    /// Says the line typed in the console, or runs it as a command.
    /// @param[in,out] panel the panel showing
    /// @return false on the dialogues, whose button Enter presses
    bool entered(oa::formats::gui::Widget& panel) override;

    /// Tells whether one of the console's screens is still open.
    /// @param screen a screen this console showed before
    [[nodiscard]] bool holds(std::string_view screen) const override;

    /// Closes the screen in front without sending anything.
    void dismiss() override;

    /// Returns, once, the question before a player is invited into a house. The
    /// console's messages have a screen of their own.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueNotice take_notice() override;

    /// Invites the player the last question was about.
    void agree() override;

    /// Returns the characters an entry holds.
    /// @param control the entry's name
    [[nodiscard]] std::size_t text_limit(std::string_view control) const override;

    /// Returns false: the console hides nothing that is typed.
    [[nodiscard]] bool masked(std::string_view control) const override;

    /// Returns no pictures.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialoguePicture>
    pictures() const override;

    /// Returns no page: the lists move themselves.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueScroll scroll() const override;

    /// Does nothing: there is no page.
    void scroll_to(int32_t position) override;

    /// Returns the chat, the people, the areas with their gatherings, the
    /// battles, and the lists of the dialogues that stand on the console.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialogueList>
    lists() const override;

    /// Returns the window at the console's right: the people, the gatherings, the locator or the battles.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueWindow window() const override;

    /// Tells, once, that the player leaves the War Room.
    [[nodiscard]] bool leaves() override;

    /// Uses the Crusades' war console screens instead of the War Room's.
    ///
    /// The chat, gatherings, people and battles are the same; the installed
    /// panels differ, and the chat opens with the Crusades' welcome instead
    /// of the War Room's. Call before open(), which writes the welcome.
    ///
    /// @param crusades true for the Crusades' panels
    void set_crusades(bool crusades);

    /// Tells, once, that the player pressed the Crusades button.
    /// @return true once for each press since the last call
    [[nodiscard]] bool takes_crusades();

    /// Returns, once, the console of pages the player asked for: the news or the
    /// online help.
    [[nodiscard]] std::optional<kingdoms_ui_screens_by_nni::ContentsKind> takes_contents();

  private:

    /// A gathering to go back to.
    struct LastGathering {
        uint32_t area{};
        uint32_t room{};        ///< 0 for none
        std::string password{}; ///< what the player typed to enter it
    };

    struct State;
    LastGathering last_{};
    std::unique_ptr<State> state_;
};

} // namespace oa::boneyards::kingdoms_ui_screens_by_war
