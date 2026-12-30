// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// War Room gatherings, the locator and Quick Play: the dialogues the war
// console opens to make, view and enter a gathering, to find a player or a
// battle, and to be matched with one. The creation, the searches and the Quick
// Play card are the models Total Annihilation's Boneyards uses.
#pragma once

#include "oa/boneyards/screens/locator.hpp"
#include "oa/boneyards/service.hpp"
#include "oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::boneyards::screens {
struct ChatConsole;
struct ChatRules;
} // namespace oa::boneyards::screens

namespace oa::boneyards::kingdoms_ui_screens_by_gatherings {

/// One gathering of the War Room.
struct Gathering {
    uint32_t area{};
    uint32_t id{};
    std::string name{};
    int32_t people{};
    bool password{}; ///< entering asks for a password
    std::string description{};
    int32_t type{};        ///< room_type value
    std::string creator{}; ///< who made it
    bool hidden{};         ///< the player took it off the list
};

/// What a line of a found row's menu does.
enum class QuickLine : uint8_t {
    view_profile,
    go_to, ///< to the gathering the person is in
    page_person,
    find_battle,  ///< the person's own
    go_to_server, ///< to the server the person is on
    page,         ///< page_person, on the menu of a person who reads pages
    crusades,     ///< to the Darien Crusades
    view_battle,
    join_battle,
};

/// The menu of a person or a battle the locator found, and what it is for.
struct QuickAccess {
    std::vector<QuickLine> lines{};
    LocateReport person{};     ///< empty on a battle's menu
    GameLocateReport battle{}; ///< empty on a person's menu
};

/// Returns a line's words, in English.
[[nodiscard]] const char* quick_line_text(QuickLine line);

/// The console the dialogues open over.
struct GatheringHost {
    /// The session's chat, which makes the gatherings. Its rules hold set_gathering_rules.
    screens::ChatConsole* chat{};
    void* user{};
    /// Goes to a gathering, listed on the console or not. A null password asks
    /// for one when the gathering needs it.
    void (*enter)(void* user, const Gathering& room, const char* password){};
};

/// Sets where the War Room's chat makes gatherings, how long their words are,
/// and what a refusal says.
///
/// @param[in,out] rules the chat's rules
void set_gathering_rules(screens::ChatRules& rules);

/// The War Room's gathering, locator and Quick Play dialogues for one session.
///
/// The multiplayer screens show them. This class says which is in front, what
/// its lists hold and what its buttons do.
class Gatherings final : public oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue {
  public:

    /// Creates the dialogues with no session.
    Gatherings();
    /// Releases the dialogues. Sends nothing.
    ~Gatherings() override;
    Gatherings(const Gatherings&) = delete;
    Gatherings& operator=(const Gatherings&) = delete;

    /// Takes a session's service and console. No dialogue opens.
    ///
    /// @param service the session's service; kept until end()
    /// @param host the console; its chat is kept until end()
    void begin(BoneyardsService& service, const GatheringHost& host);
    /// Closes the dialogue showing, stops a search for a battle and forgets the session.
    void end();
    /// Tells whether the dialogues have a session.
    ///
    /// @return true between begin and end
    [[nodiscard]] bool open() const;

    /// Opens the dialogue that makes a gathering.
    void create();
    /// Closes that dialogue once the gathering has been made.
    void created();
    /// Shows a gathering's page, from which the player can enter it.
    ///
    /// @param gathering the gathering, copied
    void view(const Gathering& gathering);
    /// Asks for a gathering's password, to enter it.
    ///
    /// @param gathering the gathering, copied
    void ask_password(const Gathering& gathering);
    /// Opens the dialogue that finds a player or a battle.
    void locate();
    /// Opens the Quick Play card.
    void quick_play();

    /// Returns the menu of a row of the locator window.
    ///
    /// @param row the row, from 0
    /// @return the menu; none for a row that is not a found person's or battle's name,
    ///     or when nothing can be done with it
    [[nodiscard]] std::optional<QuickAccess> quick_access(int32_t row) const;
    /// Looks for a battle by its name and adds the answer under the rows of
    /// the locator window.
    ///
    /// @param name the battle's name
    void find_named(const char* name);

    /// Tells the player something over the dialogue showing.
    ///
    /// @param text the sentence, in English
    /// @return false when no dialogue is showing, which drops it
    bool tell(const char* text);

    /// Moves the searches and the searching picture on, and takes Quick Play's answers.
    ///
    /// @param clock_ms the game's running clock, in milliseconds
    void pump(uint32_t clock_ms);
    /// Names the folder of the fonts a gathering's page is set in.
    ///
    /// @param folder UTF-8 path of the folder, used from the next session on
    void set_font_folder(std::string folder);

    /// Returns the installed screen in front; empty when none is open.
    [[nodiscard]] std::string_view screen() const override;
    /// Tells whether a screen under the one showing is still open.
    ///
    /// @param screen a screen shown before
    [[nodiscard]] bool holds(std::string_view screen) const override;
    /// Fills a newly loaded panel.
    ///
    /// @param[in,out] panel the panel, its controls in file order
    /// @param files the installed game files
    void opened(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;
    /// Shows what changed since the last call.
    ///
    /// @param[in,out] panel the panel showing
    /// @param files the installed game files
    /// @return true when something on the screen changed
    bool refresh(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;
    /// Takes a press of a button.
    ///
    /// @param[in,out] panel the panel showing
    /// @param control the control's name
    void press(oa::formats::gui::Widget& panel, std::string_view control) override;
    /// Closes the dialogue in front without sending anything.
    void dismiss() override;
    /// Returns what the player is to read in a message box, once.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueNotice take_notice() override;
    /// Goes on after the player accepts the question shown last.
    void agree() override;
    /// Returns the most characters an entry holds.
    ///
    /// @param control the entry's name
    [[nodiscard]] std::size_t text_limit(std::string_view control) const override;
    /// Tells whether an entry shows asterisks.
    ///
    /// @param control the entry's name
    [[nodiscard]] bool masked(std::string_view control) const override;
    /// Returns the pictures over the panel.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialoguePicture>
    pictures() const override;
    /// Returns the range and place of the page in front.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueScroll scroll() const override;
    /// Moves the page.
    ///
    /// @param position steps below the first place
    void scroll_to(int32_t position) override;
    /// Returns the Quick Play card's game types and maps, and the locator window's results.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialogueList>
    lists() const override;
    /// Takes the player's choice of a row.
    ///
    /// @param[in,out] panel the panel showing
    /// @param list the list box's name
    /// @param row the row, from 0
    void choose(oa::formats::gui::Widget& panel, std::string_view list, int32_t row) override;

  private:

    struct State;
    /// Outlives a session: an answer to its search can still arrive.
    std::unique_ptr<screens::Locator> locator_;
    std::unique_ptr<State> state_;
    std::string font_folder_{};
};

} // namespace oa::boneyards::kingdoms_ui_screens_by_gatherings
