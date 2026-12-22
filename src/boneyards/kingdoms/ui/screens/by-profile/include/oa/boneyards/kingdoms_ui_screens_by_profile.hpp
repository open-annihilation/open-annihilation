// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The War Room's profile dialogues: viewing a player's profile, editing one's
// own, changing the registration's password and e-mail address, and choosing a
// side in the Crusades. They ask and change profiles through the shared
// Boneyards service, and the multiplayer screens show them. The dialogue of a
// viewed profile also shows the installed pages other screens ask for.
#pragma once

#include "oa/boneyards/kingdoms_ui_screens_by_profile/profile_page.hpp"
#include "oa/boneyards/screens/profile.hpp"
#include "oa/boneyards/service.hpp"
#include "oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace oa::boneyards::kingdoms_ui_screens_by_profile {

/// A player's place in the Crusades, as their profile tells it.
struct Standing {
    int32_t side{};                  ///< 1 honour, 2 terror, 0 for none chosen yet
    int32_t rank{-1};                ///< -1 when the profile names none
    std::optional<uint32_t> house{}; ///< 0 for a player in none; empty when the profile is silent
};

/// Reads a player's place in the Crusades.
///
/// @param fields the profile the server answered with
[[nodiscard]] Standing read_standing(const screens::ProfileFields& fields);

/// Told the side a player has changed to: 1 honour, 2 terror.
using SideChanged = void (*)(void* context, int32_t side);

/// An installed page to show in the dialogue a profile is viewed in.
struct PageRequest {
    std::string_view file{};    ///< the installed page, a constant's text
    std::string_view heading{}; ///< the dialogue's title, a constant's text
    PageFields fields{};        ///< the fields known now
    /// Adds the fields that are read from the game's files, each time the page
    /// is about to be drawn with new ones. May be null.
    void (*complete)(const oa::AssetStore& files, PageFields& fields){};
    /// Draws the page's game pictures. Null draws players' ranks.
    GamePictureDraw pictures{};
};

/// The profile dialogues of one War Room session, in the order they opened.
///
/// The service's replies arrive through its pump on the thread that calls
/// these functions. The object must stay in place until that service is
/// closed. A reply to a dialogue that has closed changes nothing.
class ProfileDialogues final : public oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue {
  public:

    /// Creates the dialogues with none open.
    ProfileDialogues();
    /// Closes the page's fonts.
    ~ProfileDialogues() override;
    ProfileDialogues(const ProfileDialogues&) = delete;
    ProfileDialogues& operator=(const ProfileDialogues&) = delete;

    /// Names the folder of the fonts the profile page is set in.
    ///
    /// The fonts are opened with the first page. When they cannot be opened
    /// the page has no words, and the reason is printed once.
    ///
    /// @param folder UTF-8 path of the folder
    void set_font_folder(std::string folder);

    /// Binds the service the dialogues ask, and closes any dialogue open.
    ///
    /// @param service the open session's service; null when the session ends
    void bind(const BoneyardsService* service);

    /// Names the player whose own profile the edit dialogues change.
    ///
    /// The client waits for one profile at a time, and the login's dossier is
    /// one: no profile opens until the dossier has come and this is called.
    ///
    /// @param user_id the logged-in player
    void set_player(uint32_t user_id);

    /// Opens a player's profile and asks the server for it.
    ///
    /// @param user_id the player to view
    /// @return false when no service is bound or nobody is logged in
    [[nodiscard]] bool view(uint32_t user_id);

    /// Opens an installed page in the dialogue of a viewed profile.
    ///
    /// The page shows its own words for every field the request lacks, until
    /// add_page_fields() is called. Its game pictures are players' ranks,
    /// unless the request names what draws them.
    ///
    /// @param request the page
    /// @return false when no service is bound or nobody is logged in
    [[nodiscard]] bool view_page(PageRequest request);

    /// Adds fields to the page view_page() opened, and shows it again from its
    /// top. A closed page and an open profile take nothing.
    ///
    /// @param fields the fields; a field the page has already takes the new text
    void add_page_fields(const PageFields& fields);

    /// Opens the player's own profile for editing and asks the server for it.
    ///
    /// @return false when no service is bound or nobody is logged in
    [[nodiscard]] bool edit();

    /// Asks the player for a side in the Crusades, and the server for the change.
    ///
    /// Choosing the side the player has closes the dialogue without asking. A
    /// player with a rank to lose is warned before the request goes out.
    ///
    /// @param standing the player's place now
    /// @param changed called once the server has made the change; may be null
    /// @param context passed to `changed`
    /// @return false when no service is bound or nobody is logged in
    [[nodiscard]] bool choose_side(const Standing& standing, SideChanged changed, void* context);

    /// Takes the server's answer to a change of side; every other reply, and
    /// one that comes after the dialogue has closed, is left alone.
    ///
    /// @param reply one of the replies the service's house_take gives
    void take(const HouseReply& reply);

    /// Returns the dialogue in front, by its panel's name; empty when none is open.
    [[nodiscard]] std::string_view screen() const override;

    /// Fills a panel the screens have just loaded.
    ///
    /// @param panel the dialogue's controls
    /// @param files the installed game files
    void opened(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;

    /// Puts the server's latest answer in the panel.
    ///
    /// @param panel the dialogue's controls
    /// @param files the installed game files
    /// @return true when something on the screen changed
    bool refresh(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;

    /// Acts on a control the player pressed.
    ///
    /// @param panel the dialogue's controls
    /// @param control the control's name
    void press(oa::formats::gui::Widget& panel, std::string_view control) override;

    /// Closes the dialogue in front without sending anything.
    void dismiss() override;

    /// Returns what the player is to read in a message box, once.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueNotice take_notice() override;

    /// Goes on after the player accepts the question, or has read the warning, shown last.
    void agree() override;

    /// Returns the characters an entry takes.
    ///
    /// @param control the entry's name
    [[nodiscard]] std::size_t text_limit(std::string_view control) const override;

    /// Returns whether an entry shows asterisks for its text.
    ///
    /// @param control the entry's name
    [[nodiscard]] bool masked(std::string_view control) const override;

    /// Returns the pictures the profile's page is shown in.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialoguePicture>
    pictures() const override;

    /// Returns where the page stands in its slider's range.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueScroll scroll() const override;

    /// Moves the page.
    ///
    /// @param position steps below the top
    void scroll_to(int32_t position) override;

    /// Tells whether one of these dialogues is still open.
    ///
    /// @param screen a panel's name
    /// @return true for a panel of another dialogue too
    [[nodiscard]] bool holds(std::string_view screen) const override;

  private:

    struct State;
    std::unique_ptr<State> state_;
};

} // namespace oa::boneyards::kingdoms_ui_screens_by_profile
