// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "menu_controls.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/data/campaign.hpp"
#include "oa/kingdoms/sim/scenario/mission_state.hpp"
#include "oa/kingdoms/ui/screens_campaign.hpp"

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>

namespace oa::kingdoms::app {

/// Opens a screen definition from the active installation.
/// @param store mounted game files
/// @param name screen stem
/// @param[out] panel first root on success
/// @return error text, empty on success
std::string read_panel(const AssetStore& store, const char* name, formats::gui::Widget& panel);

/// Sets the displayed caption, retaining the control's alignment.
/// @param[in,out] widget control to update
/// @param text replacement caption
void caption(formats::gui::Widget& widget, const std::string& text);

/// Places the installed scroll track and its buttons at the right of a list.
/// @param control list with slider children
/// @param[out] scrollbars controls to draw on the panel
/// @param list position to show, or null to keep the saved slider position
void append_list_bar(
    const formats::gui::Widget& control,
    std::vector<formats::gui::Widget>& scrollbars,
    const KingdomsListBox* list
);

/// Fills the visible list rows from the screen's installed template.
/// @param control list with the row template and dimensions
/// @param name caption control in each row
/// @param[in,out] list current selection and visible range
/// @param[out] rows fields to draw in the panel
/// @param title caption by row number
/// @return error text when the template cannot fit a row
std::string append_list_rows(
    const formats::gui::Widget& control,
    std::string_view name,
    KingdomsListBox& list,
    std::vector<formats::gui::Widget>& rows,
    const std::function<const std::string&(size_t)>& title
);

/// Native file storage and text spans over a packed mission. The shared reader
/// stages its scalar writes here, then copies them to the mission by value.
struct CampaignFile {
    using Mission = sim::scenario::mission_state::Mission;
    Mission& record;
    std::span<char> campaign_name;
    std::span<char[256]> paths;
    int32_t kind{};
    int32_t mission_file_size{};
    formats::tdf::Document campaign{};
    char* briefing_text{};

    /// @param selected mission to initialize
    /// @param session campaign, skirmish or multiplayer
    /// @param store mounted game
    CampaignFile(Mission& selected, int32_t session, const AssetStore& store);
    /// Releases the briefing buffer and the parsed book. The mission stays with the caller.
    ~CampaignFile();
    CampaignFile(const CampaignFile&) = delete;
    CampaignFile& operator=(const CampaignFile&) = delete;
};

/// Sets the computer player's mission path from the map's AIProfile.
/// @param[out] mission receives the selected profile
/// @param store mounted game files
/// @param name profile name from Map Data, empty for the default
/// @param language current interface language, empty for the base file
/// @return false if the path cannot fit in the mission
[[nodiscard]] bool set_computer_profile(
    CampaignFile::Mission& mission,
    const AssetStore& store,
    std::string_view name,
    const char* language
);

struct MatchMove;

/// Locates a mission in the installed books without changing the visible page.
struct ChapterLocation {
    int32_t book{};  ///< row in the campaign list
    uint32_t page{}; ///< chapter number, starting at one
};

/// A session's installed books. Chapter previews leave player progress unchanged.
struct Campaign {
    struct Book {
        std::string file{};
        std::string title{};
        data::campaign::CampaignTable table{};
        std::vector<std::string> titles{};
    };

    using Progress = std::map<std::pair<std::string, std::string>, uint32_t>;
    std::vector<Book> books{};
    std::span<const MatchMove> moves{};
    KingdomsListBox choices{};
    ui::frontend::profiles::PageCursor cursor{};
    std::vector<ui::frontend::profiles::MissionNode> pages{};
    std::optional<formats::gui::Widget> chooser{};
    std::string player{};
    std::string active_player{};
    int32_t active_book{};
    uint32_t unlocked{1};
    bool choosing{true};
    ui::screens_campaign::Adventure journal;
    std::optional<bool> victory{};
    /// Last dialog picture, retained while a briefing covers the loaded chapter.
    std::optional<present::surface::Frame> loading_picture{};
    /// The battle picture under the game information the briefing key opens.
    std::optional<present::surface::Frame> battle_picture{};
    /// Present each stage during synchronous setup. Empty in a headless run.
    std::function<void(const present::surface::Frame&)> present_loading{};
    std::string chapter_label{};
    std::string mission_path{};
    sim::scenario::mission_state::Mission mission{};
    formats::gui::Widget briefing{};
    bool reading{};
    std::string orders{};
    std::string notice{};

    /// Connects the book to the active desktop and mounted installation.
    Campaign(const AssetStore& store, KingdomsGame& game) : journal(store, game) {}

    /// Selects the saved player and book when they still exist.
    /// @param accounts chapter marks by player and book file
    /// @param name preferred player
    /// @param title preferred campaign file or displayed title
    void restore_favorites(const Progress& accounts, std::string_view name, std::string_view title);

    /// Builds the player and campaign rows from the installed templates.
    /// @param store mounted installation
    /// @param[out] panel player dialog
    /// @return error text, empty on success
    std::string choose(const AssetStore& store, formats::gui::Widget& panel);

    /// Opens the player's last unlocked page.
    /// @param page highest playable chapter, counted from one
    void select(uint32_t page = 1);

    /// @return whether the displayed chapter can be played
    [[nodiscard]] bool playable() const { return cursor.current <= unlocked; }

    /// Opens the chooser and lists the installed books in chapter order.
    /// @param store mounted installation
    /// @param[out] reports localized chapter names
    /// @param folder player folder
    /// @param options language, player preferences and session marks
    /// @return error text, empty on success
    std::string open(
        const AssetStore& store,
        std::vector<std::string>& reports,
        const std::filesystem::path& folder,
        const ui::screens_campaign::BookOptions& options
    );

    /// Displays the saved game dialog's message in the journal.
    /// @param key message from the dialog
    void show_notice(const std::string& key);

    /// Looks up a saved chapter by the file and mission title stored with the battle.
    /// @param store mounted installation
    /// @param file saved campaign filename
    /// @param title saved mission title
    /// @return book and page when the mission is installed
    [[nodiscard]] std::optional<ChapterLocation>
    find_chapter(const AssetStore& store, std::string_view file, std::string_view title) const;

    /// Resolves the chapter's files and fills the briefing controls.
    /// @param store mounted game files
    /// @return error text, empty on success
    std::string read_orders(const AssetStore& store);

    /// @return book selected in the campaign list
    [[nodiscard]] const Book& book() const;

    /// @return mission under the current page
    [[nodiscard]] const data::campaign::CampaignMission& chapter() const {
        return book().table.missions[journal.page() - 1];
    }
};
} // namespace oa::kingdoms::app
