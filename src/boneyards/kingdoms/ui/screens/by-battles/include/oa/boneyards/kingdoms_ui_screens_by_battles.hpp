// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// War Room battles: the battles window and the dialogues over it, which host
// a battle, join one that is forming, ask for its password and show one in
// progress. Also Kingdoms' rules for the shared battle list and host panel,
// and what each panel shows for a battle's record. The multiplayer screens
// draw the dialogues and route the player's input to them.
#pragma once

#include "oa/boneyards/screens/battle_list.hpp"
#include "oa/boneyards/screens/profile.hpp"
#include "oa/boneyards/service.hpp"
#include "oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace oa::boneyards::kingdoms_ui_screens_by_battles {

using BattleList = oa::boneyards::screens::BattleList;
using BattleEntry = oa::boneyards::screens::BattleEntry;

/// Player rows of the battle in progress panel.
inline constexpr std::size_t kProgressRows = 8;

/// What the battle rows depend on besides the battle itself.
struct BattlesOptions {
    bool crusades{};    ///< the player is in the Darien Crusades
    bool iron_plague{}; ///< the Iron Plague expansion is installed
};

/// Kingdoms' rules for the shared battle list: every type a battle can have,
/// in one list without category rows.
///
/// @return the rules, which live as long as the program
[[nodiscard]] const oa::boneyards::screens::BattleListRules& battle_list_rules();

/// Kingdoms' rules for the shared host panel: the four types the host
/// dialogue offers and the on-death codes it sends.
///
/// @return the rules, which live as long as the program
[[nodiscard]] const oa::boneyards::screens::GameSetupRules& host_rules();

/// The Darien Crusades' rules for the shared host panel: the one type its
/// host dialogue sends, for two or four players, with neither the skill nor
/// what a monarch's death does.
///
/// @return the rules, which live as long as the program
[[nodiscard]] const oa::boneyards::screens::GameSetupRules& meta_host_rules();

/// Names a battle's game type.
///
/// @param type game type value
/// @return the type's name, "Unknown" for any other value
[[nodiscard]] const char* battle_rules_name(int32_t type);

/// Names what a monarch's death does in a battle.
///
/// @param on_death the battle's on-death code
/// @return the wording, "Unknown" for any other code
[[nodiscard]] const char* battle_death_name(int32_t on_death);

/// Words a battle's running time.
///
/// @param minutes minutes the battle has run
/// @return "Game Time: Not Available" under one minute, otherwise "N Minutes"
[[nodiscard]] std::string game_time_text(int32_t minutes);

/// Gives the text shown when the service refuses a hosted or joined battle.
///
/// @param result the launch reply's result; 0 is no refusal
/// @param crusades true in the Darien Crusades, which words result 7 its own way
/// @return the refusal text, or null when `result` is 0
[[nodiscard]] const char* launch_refusal_text(int32_t result, bool crusades);

/// The caption colour of a battle row that takes the list's own colour.
inline constexpr uint32_t kListCaptionColor = 0xffffffff;

/// One row of the battles window.
struct BattleRowView {
    std::string caption{};                     ///< the battle's name
    int32_t icon{};                            ///< frame of the battle icons
    uint32_t caption_color{kListCaptionColor}; ///< 0x00rrggbb, or kListCaptionColor

    bool operator==(const BattleRowView&) const = default;
};

/// Gives what a battle's row shows.
///
/// @param battle the battle's record
/// @param options what the battle rows depend on
/// @return the row
[[nodiscard]] BattleRowView
battle_row_view(const BattleEntry& battle, const BattlesOptions& options);

/// Where a battle's row has its name and its picture.
inline constexpr int32_t kBattleNameColumn = 31, kBattlePictureRow = 4;

/// Makes a battle's row for a list: its picture and its name.
///
/// @param battle the battle's record
/// @param options what the battle rows depend on
/// @return the row
[[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueRow
battle_row(const BattleEntry& battle, const BattlesOptions& options);

/// The host dialogue's list of game types: rows of plain words.
inline constexpr oa::kingdoms::ui::screens_multiplayer::DialogueList kTypeRows{
    .control = "GameType",
    .shape = oa::kingdoms::ui::screens_multiplayer::DialogueRows::pictured,
    .words_from = 3,
};

/// Gives the host dialogue's list of game types its height and the shade of
/// its chosen row.
///
/// @param[in,out] panel the host dialogue's panel
void prepare_type_list(oa::formats::gui::Widget& panel);

/// One player the forming panel names.
struct FormingPlayer {
    std::string name{};
    int32_t rank{}; ///< frame of the page's rank pictures

    bool operator==(const FormingPlayer&) const = default;
};

/// What the forming panel shows.
struct FormingView {
    std::string name{};
    std::string type{};
    std::string on_death{};
    std::string players{}; ///< players reported in the battle, empty when none is
    std::string host{};
    std::string password{};               ///< "Required" for a locked battle, otherwise empty
    std::vector<FormingPlayer> in_game{}; ///< the players who have joined

    bool operator==(const FormingView&) const = default;
};

/// Gives what the forming panel shows for a battle.
///
/// @param battle the battle's record
/// @return the panel's words
[[nodiscard]] FormingView forming_view(const BattleEntry& battle);

/// One player's row of the battle in progress panel; an empty row is blank.
struct ProgressRowView {
    std::string name{};
    std::string kills{};
    std::string losses{};
    int32_t rank_frame{-1}; ///< frame of the rank pictures, -1 while none is shown

    bool operator==(const ProgressRowView&) const = default;
};

/// What the battle in progress panel shows.
struct ProgressView {
    std::string time{};
    std::string name{};
    std::array<ProgressRowView, kProgressRows> rows{};

    bool operator==(const ProgressView&) const = default;
};

/// Gives what the battle in progress panel shows for a battle, without rank
/// pictures.
///
/// @param battle the battle's record
/// @return the panel's words
[[nodiscard]] ProgressView progress_view(const BattleEntry& battle);

/// Puts a player's rank picture on the row that names the player. A profile
/// without a rank or a name, or of a player no row names, changes nothing.
///
/// @param[in,out] view the panel's words, from progress_view
/// @param profile the player's profile as the service answered it
void progress_show_rank(ProgressView& view, const oa::boneyards::screens::ProfileFields& profile);

/// A set of pictures in the game's files.
struct PictureSet {
    const char* file{};
    const char* name{};
};

/// Names the rank pictures the battle in progress panel uses.
///
/// @param crusades true in the Darien Crusades
/// @return the pictures
[[nodiscard]] PictureSet rank_pictures(bool crusades);

/// A forming battle the player asks to join.
struct BattleToJoin {
    uint32_t area{};        ///< the number the service lists the battle under
    std::string id{};       ///< the battle's id
    std::string password{}; ///< what the player typed; empty for an open battle
};

/// Tells whether a battle may be asked for now. When it answers false the
/// caller goes on with BattleDialogues::join() later, or not at all.
using JoinAllowed = bool (*)(void* context, const BattleToJoin& battle);

/// The battles window of one War Room session and the dialogues over it.
///
/// The service's answers arrive through its pump on the thread that calls
/// these functions, and the session hands them on. The object must stay in
/// place until that service is closed.
class BattleDialogues final : public oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue {
  public:

    /// Creates the dialogues with none open.
    BattleDialogues();
    /// Frees the battle list and the page's fonts.
    ~BattleDialogues() override;
    BattleDialogues(const BattleDialogues&) = delete;
    BattleDialogues& operator=(const BattleDialogues&) = delete;

    /// Names the folder of the fonts the forming battle's page is set in.
    ///
    /// @param folder UTF-8 path of the folder
    void set_font_folder(std::string folder);

    /// Opens the battles window. Every gathering has battles of its own: the
    /// service lists them, and takes a battle hosted or joined, under the
    /// gathering's id and not its area's.
    ///
    /// @param service the open session's service, copied
    /// @param gathering the id of the gathering whose battles are asked for;
    ///        0 asks for none until enter_gathering()
    void open(const BoneyardsService& service, uint32_t gathering);

    /// Goes on to another gathering: leaves the battles of the last one and
    /// asks for those of the new one.
    ///
    /// @param gathering the id of the gathering the player has entered
    void enter_gathering(uint32_t gathering);

    /// Leaves the gathering's battles, and empties the window.
    void leave_gathering();

    /// Finds out whether The Iron Plague, whose battles the rows mark, is installed.
    ///
    /// @param files the installed game files
    void set_installed(const oa::AssetStore& files);

    /// Tells whether set_installed last found The Iron Plague.
    ///
    /// @return true when it is installed
    [[nodiscard]] bool iron_plague() const noexcept;

    /// Puts what the service told in the battles window, which stands on the
    /// War Room console.
    ///
    /// @param[in,out] panel the console's panel with the window's controls
    /// @return true when something changed
    bool show_window(oa::formats::gui::Widget& panel);

    /// Opens a battle a search found, which can be in another area than the
    /// player.
    ///
    /// @param battle the search's answer
    /// @param joins true to join it at once, or to ask for its password; false to show it
    void view(const GameLocateReport& battle, bool joins);

    /// Names who is asked before the player joins a battle.
    ///
    /// @param allowed asked as the forming battle's dialogue closes; null asks nobody
    /// @param context passed to `allowed`, and kept until the next call
    void set_join_allowed(JoinAllowed allowed, void* context);

    /// Asks the service to join a battle.
    ///
    /// @param battle the battle, as `JoinAllowed` was told it
    void join(const BattleToJoin& battle);

    /// Counts the battles the window lists.
    ///
    /// @return how many there are in the player's gathering
    [[nodiscard]] std::size_t listed() const;

    /// Closes every dialogue and frees the list. Sends nothing.
    void close();

    /// Tells the dialogues whether the player is in the Darien Crusades,
    /// which colour the rows and have ranks, refusals, a host dialogue and a
    /// forming battle's page of their own.
    ///
    /// @param crusades true while the player is
    void set_crusades(bool crusades);

    /// Takes the end of the service's answer to entering the battles.
    void on_done();
    /// Takes a battle added, changed or removed.
    void on_listed(const BattleListing& battle);
    /// Takes a battle's settings.
    void on_intel(const BattleIntel& intel);
    /// Takes one player's line of a battle.
    void on_report(const BattleReport& report);
    /// Takes the answer to a battle hosted or joined: tells the player why
    /// the service refused it.
    void on_launch(const LaunchReport& launch);
    /// Tells the player something in a message box, once the dialogues are open.
    ///
    /// @param text the text, or its key
    void tell(std::string text);

    /// Returns the dialogue in front; empty when none is open over the
    /// battles window.
    [[nodiscard]] std::string_view screen() const override;
    /// Fills a panel the screens have just loaded.
    void opened(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;
    /// Puts what the service told since the last call in the panel.
    bool refresh(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;
    /// Acts on a control the player pressed, on a dialogue or on the window.
    void press(oa::formats::gui::Widget& panel, std::string_view control) override;
    /// Closes the dialogue in front.
    void dismiss() override;
    /// Returns what the player is to read in a message box, once.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueNotice take_notice() override;
    /// Does nothing: no battle notice asks the player anything.
    void agree() override;
    /// Returns the characters an entry takes.
    [[nodiscard]] std::size_t text_limit(std::string_view control) const override;
    /// Returns whether an entry is a password.
    [[nodiscard]] bool masked(std::string_view control) const override;
    /// Returns the forming battle's page, or the ranks of a battle in progress.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialoguePicture>
    pictures() const override;
    /// Returns where the forming battle's page stands in its slider's range.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueScroll scroll() const override;
    /// Moves the forming battle's page.
    void scroll_to(int32_t position) override;
    /// Returns the battles, and the types a battle can be hosted with.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialogueList>
    lists() const override;
    /// Takes the battle or the type the player selected.
    void choose(oa::formats::gui::Widget& panel, std::string_view list, int32_t row) override;
    /// Takes a press on a row. The second press of a double click opens the battle.
    void press_row(
        oa::formats::gui::Widget& panel,
        std::string_view list,
        const oa::kingdoms::ui::screens_multiplayer::DialogueRowPress& pressed
    ) override;
    /// Tells whether a dialogue under the one in front is still open.
    [[nodiscard]] bool holds(std::string_view screen) const override;

  private:

    struct State;
    std::unique_ptr<State> state_;
};

} // namespace oa::boneyards::kingdoms_ui_screens_by_battles
