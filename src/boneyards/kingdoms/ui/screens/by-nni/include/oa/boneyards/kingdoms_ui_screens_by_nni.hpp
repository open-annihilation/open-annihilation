// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Boneyards' consoles of pages: News and Information, with its News,
// Ladders and Profile lists, and the online help. Each has a list of
// headlines in categories, the page of the headline chosen, and a search. The
// War Room session opens them and does what the buttons that lead away ask.
#pragma once

#include "oa/boneyards/service.hpp"
#include "oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

namespace oa::boneyards::kingdoms_ui_screens_by_nni {

/// Returns the arrow before a part of a list that opens and closes.
///
/// @param open whether what is under the part shows
/// @return the picture
[[nodiscard]] constexpr oa::kingdoms::ui::screens_multiplayer::DialogueIcon tree_arrow(bool open) {
    return {"BYIconsNonPlayer.Gaf", open ? "Icon_Arrow_Down" : "Icon_Arrow_Up", 0};
}

/// The console to open.
enum class ContentsKind : uint8_t {
    news, ///< News and Information, which opens on the news
    help, ///< the online help
};

/// Where the player asked to go from a console.
enum class ContentsRequest : uint8_t {
    none,
    war_room,     ///< the War Room console, or the Crusades' war room
    map,          ///< the map of Darien
    quick_play,   ///< Quick Play
    edit_profile, ///< the dialogue that edits the player's own profile
};

/// The two consoles of pages, of which one is open at a time.
///
/// The service's answers arrive through its pump on the thread that calls
/// these functions, and the object must stay in place until that service is
/// closed. A file fetched for a console that has closed since is deleted.
class ContentsConsole final : public oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue {
  public:

    /// Creates the consoles with neither open.
    ContentsConsole();
    /// Closes the page's fonts.
    ~ContentsConsole() override;
    ContentsConsole(const ContentsConsole&) = delete;
    ContentsConsole& operator=(const ContentsConsole&) = delete;

    /// Names the folder of the fonts the pages are set in.
    ///
    /// @param folder UTF-8 path of the folder
    void set_font_folder(std::string folder);

    /// Opens a console, in place of the one open.
    ///
    /// @param service the session's service, copied
    /// @param record who is logged in, copied
    /// @param kind which console
    /// @param crusades whether it is opened from the Crusades, which its way
    ///     to the war room then leads back to
    void open(
        const BoneyardsService& service,
        const SessionRecord& record,
        ContentsKind kind,
        bool crusades
    );

    /// Closes the console. Sends nothing.
    void close();

    /// Tells whether a console is open.
    [[nodiscard]] bool is_open() const noexcept;

    /// Runs the clock the way out turns by.
    ///
    /// @param clock_ms the game's running clock, in milliseconds
    void pump(uint32_t clock_ms);

    /// Takes a file the service has fetched. One that no console asked for is
    /// left alone.
    ///
    /// @param url the address it was asked for by
    /// @param path the file it was saved to
    /// @param status the fetch's status, kFetchFailed for one that failed
    void on_file_arrived(const char* url, const char* path, int32_t status);

    /// Shows the player a sentence over the console.
    ///
    /// @param text the sentence
    void tell(std::string text);

    /// Returns, once, where the player asked to go.
    [[nodiscard]] ContentsRequest take_request();

    /// Asks for the player's profile again, once it has been edited.
    void profile_edited();

    /// Returns the address of the list of headlines read last; empty before
    /// the console's first.
    [[nodiscard]] std::string_view list_shown() const noexcept;

    /// Returns the address of the page showing; empty before the console's first.
    [[nodiscard]] std::string_view page_shown() const noexcept;

    /// Returns the screen in front: the search or the console.
    [[nodiscard]] std::string_view screen() const override;
    /// Prepares a freshly loaded panel of the screen in front.
    void opened(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;
    /// Reads the files that came, and shows what has changed since the last call.
    bool refresh(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;
    /// Presses a button of the screen in front.
    void press(oa::formats::gui::Widget& panel, std::string_view control) override;
    /// Closes the search, or leaves the Boneyards.
    void dismiss() override;
    /// Returns what the player is to read in a message box, once.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueNotice take_notice() override;
    /// Agrees to nothing: the consoles ask no question.
    void agree() override;
    /// Returns how many characters the search holds.
    [[nodiscard]] std::size_t text_limit(std::string_view control) const override;
    /// Tells that no entry is typed in secret.
    [[nodiscard]] bool masked(std::string_view control) const override;
    /// Returns the two pictures the page is shown in.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialoguePicture>
    pictures() const override;
    /// Returns where the page stands in its slider's range.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueScroll scroll() const override;
    /// Moves the page.
    void scroll_to(int32_t position) override;
    /// Returns the list of categories and headlines.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialogueList>
    lists() const override;
    /// Opens the page of a headline, or opens or closes a category.
    void choose(oa::formats::gui::Widget& panel, std::string_view list, int32_t row) override;
    /// Follows the page's link under the pointer.
    void
    pressed_away(oa::formats::gui::Widget& panel, int32_t x, int32_t y, bool secondary) override;
    /// Tells whether a screen of these consoles is still open.
    [[nodiscard]] bool holds(std::string_view screen) const override;
    /// Tells, once, that the player leaves the Boneyards by the way out.
    [[nodiscard]] bool leaves() override;

  private:

    struct State;
    std::unique_ptr<State> state_;
};

} // namespace oa::boneyards::kingdoms_ui_screens_by_nni
