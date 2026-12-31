// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Adventure screens over the installed game's controls and campaign lists.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/ui/frontend/lobby.hpp"
#include "oa/kingdoms/ui/screens_campaign/choice.hpp"

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace oa::kingdoms::ui::screens_campaign {

using Widget = oa::formats::gui::Widget;
enum class Screen { menu, book, choice, saves, loading, briefing, information };

/// The Atlas is a browser document with no in-game buttons.
inline constexpr std::string_view atlas_page = "atlas/index.html";

/// Highest playable chapter per player and book, counted from one.
using Progress = std::map<std::pair<std::string, std::string>, uint32_t>;

/// Options in effect when the book opens.
struct BookOptions {
    std::string language{};
    bool suppress_expansion{};
    bool crusades_balance{};
    std::string favorite_user{};
    std::string favorite_campaign{};
    Progress* progress{}; ///< Session marks, or null for an independent visit.
    /// The engine's own folder of players. Empty keeps them in SavedGames of the opened folder.
    std::filesystem::path saves{};
    /// Measures the chooser's name, which takes only the letters its field has room for.
    gui::panel::TextMeasure name_width{};
    /// Names a book that brings its own title. An empty name, or no hook, leaves the
    /// game's word for the file.
    std::function<std::string(std::string_view)> title{};
    /// Makes a book's files readable before they are read. Returns why it cannot, for
    /// the player, or nothing.
    std::function<std::string(std::string_view)> show{};
};

/// Checks the two expansion tables and the first playable map.
/// @param store mounted game files
/// @param suppressed whether the player's options hide the expansion
/// @return true when the expansion can be offered
[[nodiscard]] bool expansion_installed(const oa::AssetStore& store, bool suppressed);

/// Reads a campaign from the active installation, including added files in camps.
/// @param store mounted game files
/// @param path campaign asset path
/// @return file contents, or no value for a missing or damaged asset
[[nodiscard]] std::optional<oa::AssetData>
read_campaign(const oa::AssetStore& store, std::string_view path);

/// Finds a mission or map asset in the requested language.
/// @param store installation or selected map package
/// @param language language word, empty for the plain file
/// @param stem path without a language or extension
/// @param suffix file extension including the dot
/// @return the localized path if nonempty, otherwise the plain path
[[nodiscard]] std::string mission_asset(
    const oa::AssetStore& store, const char* language, const std::string& stem, const char* suffix
);

/// Reads one mission briefing. A language pack's copy of the file wins.
/// @param store mounted game files
/// @param path the briefing's path in the installation
/// @return the text, empty when there is none
[[nodiscard]] std::string read_briefing(const oa::AssetStore& store, const std::string& path);

/// Selects the illustration for a chapter.
/// @param file campaign file name
/// @param index zero-based chapter
/// @param frames pictures in the installed sequence
/// @return picture index, or the blank page if the picture is missing
[[nodiscard]] int32_t chapter_picture(std::string_view file, int32_t index, int32_t frames);

/// Opens the book at the requested mode and prepares the chapter picture.
///
/// @param[out] panel book panel
/// @param[in,out] root installed book controls
/// @param mode initial or returning book
/// @param frames number of frames in the chapter sequence
/// @param help Change User help when the player can choose a campaign
void ui_open_book_of_darien(
    frontend::BookScreen& panel, Widget& root, int32_t mode, int32_t frames, std::string_view help
);

/// Updates the current chapter number, picture and title.
///
/// @param[in,out] root installed book
/// @param file campaign file name
/// @param index zero-based mission number
/// @param title mission title in the interface language
/// @param balance optional label for the selected unit balance
void tdf_load_campaign_chapter(
    Widget& root,
    std::string_view file,
    int32_t index,
    std::string_view title,
    std::string_view balance
);

/// Owns the book and the current dialog. A menu change never edits the installation.
class Adventure {
  public:

    /// Attaches to the running game's mounted data.
    /// @param store files for the lifetime of the menus
    /// @param[in,out] game active game that supplies the load and pause state
    Adventure(const AssetStore& store, KingdomsGame& game);
    /// Releases the book.
    ~Adventure();
    /// Opens the player and campaign dialog over the book.
    /// @param folder directory containing the game's SavedGames, only read when the options name
    ///               the engine's own folder of players
    /// @param options language and expansion preferences
    void open(const std::filesystem::path& folder, const BookOptions& options = {});
    /// Delivers a control activation on the current screen.
    /// @param name name of the activated control
    /// @param twice second click on a row
    void click(std::string_view name, bool twice = false);
    /// Closes the current panel, releasing a pause held by the briefing.
    void back();
    /// Takes the answer to the question before a player is deleted, which is open while
    /// `choice.confirmation` has words.
    /// @param remove true for Yes
    void answer_delete(bool remove);
    /// Edits a player name, sends a key to the book or scrolls the mission information.
    /// @param key character or navigation key
    void key(int32_t key);
    /// Opens the paused briefing or the game information page.
    /// @param information true for the scrolling page
    /// @param wrap wraps text in the specified label's font
    /// @param context drawing services
    void brief(bool information, void (*wrap)(void*, const Widget&, std::string&), void* context);
    /// Returns the selected mission's name.
    /// @return the name from the campaign table
    [[nodiscard]] std::string_view mission() const;

    /// @return accepted player, independent of edits in the chooser
    [[nodiscard]] const std::string& player() const;
    /// @return the accepted player's folder in the installed game, which is only read. Empty
    ///         without one and once the player was deleted.
    [[nodiscard]] std::filesystem::path installed_folder() const;
    /// @return file for the displayed book
    [[nodiscard]] const std::string& file() const;
    /// @return displayed chapter, counted from one
    [[nodiscard]] uint32_t page() const;
    /// @return chapters confirmed for this player and book
    [[nodiscard]] int32_t mark() const;
    /// @return whether the previewed chapter may be started
    [[nodiscard]] bool playable() const;
    /// @return whether the expansion is available for selection
    [[nodiscard]] bool expansion_available() const;
    /// @return whether the dialog asks for a campaign as well as a player
    [[nodiscard]] bool chooses_campaign() const;
    /// @return localized captions for this visit
    [[nodiscard]] const data::languages::TranslationTable& captions() const;
    /// Displays the book and page from an installed saved battle without awarding progress.
    /// @param file campaign table selected by the saved mission
    /// @param chapter saved page, counted from one
    void resume_page(std::string_view file, uint32_t chapter);
    /// Returns to the same book, advancing only after a victory.
    /// @param won true when the chapter ended in victory
    void finish(bool won);
    /// @return campaign chosen for play, including the alternate ending
    [[nodiscard]] const std::string& launch_file() const;
    /// @return mission chosen for play, which names the alternate ending's own mission
    [[nodiscard]] const std::string& launch_mission() const;

    Screen screen{Screen::menu};
    Widget book{};
    Widget root{};
    Choice choice{};
    ListPointer lists{};
    KingdomsListBox rows{};
    bool shift{};
    bool control{}; ///< Control or Command was held with the last key
    std::string problem{};

  private:

    struct State;
    std::unique_ptr<State> state_;
    /// Loads the selected chapter's map and presents the completed load stages.
    void load();
    /// Routes one book or profile notification to the active journal.
    /// @param name sender of the click or choice
    void dispatch(std::string_view name);
    /// Delivers a radio button or dismissal to the parent information dialog.
    /// @param name name of the clicked widget
    void information_click(std::string_view name);
    /// Consumes an opening request and synchronizes both page buttons.
    /// @param options player and campaign preferences at entry
    void update_pages(const BookOptions& options = {});
    /// Updates the book's captions and chapter picture.
    void refresh();
    /// Opens the combined chooser with the current account selected.
    /// @param player previously selected profile
    /// @param campaign previously selected file or caption
    void choose(std::string_view player = {}, std::string_view campaign = {});
};

} // namespace oa::kingdoms::ui::screens_campaign
