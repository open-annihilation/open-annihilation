// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Darien Crusades' own console: the territory map and its standing, the
// way into its war room, and the box that asks before leaving. Its war room
// is the War Room console opened on the Crusades' panels, which the owner
// shows. The War Room session opens it and passes it what the Crusades
// service answers.
#pragma once

#include "oa/boneyards/kingdoms_crusades.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_nni.hpp"
#include "oa/boneyards/service.hpp"
#include "oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

namespace oa::boneyards::kingdoms_ui_screens_by_meta {

/// The help the console gives once: a box the first time a kind of
/// territory, or the selected one's standing, is pressed. The values are the
/// bits the settings remember.
enum class MapHelp : int32_t {
    contested = 1, ///< a territory battles are fought over
    held = 2,      ///< a territory a side holds
    standing = 4,  ///< the labels and the capture scale beside the map
};

/// The Crusades' war room the player asked for.
struct WarRoomAsked {
    int territory{}; ///< place in the map of the territory whose room it is
    bool battles{};  ///< it opens on its battles
};

/// A page the console shows about the Crusades or one of their territories.
enum class TerritoryPage : uint8_t {
    overview, ///< what each side still needs to win
    held,     ///< a territory a side holds
    contested ///< a territory battles are fought over
};

/// What the meta console asks its owner to do about the Crusades.
struct MetaActions {
    void* user{}; ///< the owner the calls below are made on
    /// Asks to enter the Crusades.
    ServiceResult (*enter)(void* user){};
    /// Asks to leave the Crusades.
    ServiceResult (*leave)(void* user){};
    /// Selects a territory by its place in the map and asks for its standing.
    ServiceResult (*select)(void* user, int index){};
    /// Asks for one kind of territory news: overview, status, history,
    /// mapinfo or recon.
    ServiceResult (*request)(void* user, int32_t terr_id, const char* kind){};
    /// Opens a page about a territory, by its place in the map. Called before
    /// the page's news is asked for.
    void (*show_page)(void* user, int index, TerritoryPage page){};
    /// Opens the current war's replay over the map. Required for History.
    void (*show_history)(void* user){};
    /// Returns the place in the map of the territory selected.
    int (*selected)(void* user){};
    /// Tells whether the player's settings say the leave box is not to be
    /// shown again. Read each time the public War Room is asked for.
    bool (*dont_show)(void* user){};
    /// Remembers in the player's settings that the leave box is not to be
    /// shown again.
    void (*remember_dont_show)(void* user){};
    /// Tells whether the player has not read a help box yet, and remembers
    /// in the player's settings that it is read now.
    bool (*first_help)(void* user, MapHelp help){};
    /// Tells whether the player's settings keep the selected territory lit
    /// instead of flashing.
    bool (*stays_lit)(void* user){};
    /// Remembers in the player's settings whether it stays lit.
    void (*remember_lit)(void* user, bool lit){};
};

/// The Crusades' meta console and its leave box.
class MetaConsole final : public oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue {
  public:

    /// Creates a closed meta console.
    MetaConsole();
    /// Destroys the meta console.
    ~MetaConsole() override;
    MetaConsole(const MetaConsole&) = delete;
    MetaConsole& operator=(const MetaConsole&) = delete;

    /// Opens the console on the territory map and asks to enter. Tells the
    /// player nothing: what the entry's answer says comes by set_notice().
    ///
    /// @param data the territory map, kept and read as answers refresh it
    /// @param actions what the console asks its owner to do
    void open(const kingdoms_crusades::CrusadesData& data, const MetaActions& actions);

    /// Closes the console. Sends nothing.
    void close();

    /// Tells whether the console is open.
    [[nodiscard]] bool is_open() const noexcept;

    /// Runs the map's clock: the selected territory flashes, the fires and the
    /// capture scale burn, and the window moves while the pointer rests at an
    /// edge of the screen. While a box, a page or a menu is over the map only
    /// the window waits.
    ///
    /// @param clock_ms the game's running clock, in milliseconds
    void pump(uint32_t clock_ms);

    /// Centres on the next contested land when a side takes the old one.
    /// The map is already painted, so the flash keeps its current tint.
    void follow_contest();

    /// Shows the map again after the Crusades' war room, over the territory selected now.
    void show_again();

    /// Takes what an answer to entering or leaving the Crusades told the player.
    ///
    /// @param notice the sentence for the status line; empty clears it
    /// @param anew true when the entry's answer names another war than the
    ///     one the player's settings remember: a hint over the map says
    ///     so, once no box, page or menu is in front
    /// @param warning true to show the entry warning in a box over the map
    void set_notice(std::string_view notice, bool anew, bool warning = false);

    /// Draws the invitation beside the Crusades button of the War Room.
    /// @param[out] panel the hint over the console
    /// @param markers the map's lettering
    /// @param elapsed_ms milliseconds since the hint opened
    /// @return true once the invitation has fully appeared
    static bool prepare_invitation(
        oa::formats::gui::Widget& panel,
        const kingdoms_crusades::MarkerPictures& markers,
        uint32_t elapsed_ms
    );

    /// Tells, once, that the player left the Crusades for the public War Room.
    [[nodiscard]] bool war_room_wanted();

    /// Tells, once, that the player asked for the Crusades' war room, which
    /// the owner then shows over the console.
    [[nodiscard]] std::optional<WarRoomAsked> war_console_wanted();

    /// Returns, once, the console of pages the player asked for: the news or the
    /// online help.
    [[nodiscard]] std::optional<kingdoms_ui_screens_by_nni::ContentsKind> takes_contents();

    /// Returns the screen in front: the leave box, a territory's menu or the meta console.
    [[nodiscard]] std::string_view screen() const override;
    /// Prepares a freshly loaded panel of the screen in front.
    void opened(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;
    /// Writes into the front panel whatever has changed since the last frame; true when it changed the panel.
    bool refresh(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;
    /// Writes the meta console into a panel of its own screen while the leave box or a menu stands over it.
    bool refresh_under(std::string_view screen, oa::formats::gui::Widget& panel) override;
    /// Presses a button of the screen in front.
    void press(oa::formats::gui::Widget& panel, std::string_view control) override;
    /// Chooses the contested territory pressed on the map, or opens a
    /// territory's menu for the secondary button. A press on the small map
    /// moves the map window there, and the first one on the labels tells what
    /// they say. Beside a menu it closes the menu.
    void
    pressed_away(oa::formats::gui::Widget& panel, int32_t x, int32_t y, bool secondary) override;
    /// Opens the details of the territory pressed twice.
    void pressed_twice(oa::formats::gui::Widget& panel, int32_t x, int32_t y) override;
    /// Notes where the pointer is; pump() moves the map window by it.
    void moved(oa::formats::gui::Widget& panel, int32_t x, int32_t y) override;
    /// Shades the line of a menu under the pointer.
    void pointed(oa::formats::gui::Widget& panel, std::string_view control) override;
    /// Takes the map's keys: the arrows move its window, C brings it to the
    /// selected territory, and S keeps that one lit or lets it flash.
    bool key(oa::formats::gui::Widget& panel, int32_t code) override;
    /// Holds a screen of its own while it is showing.
    [[nodiscard]] bool holds(std::string_view screen) const override;
    /// Closes the screen in front one step: the leave box, a menu, or the console.
    void dismiss() override;
    /// Takes the next sentence to show the player.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueNotice take_notice() override;
    /// Agrees to nothing: the console asks no question.
    void agree() override;
    /// Returns how many characters a field holds.
    [[nodiscard]] std::size_t text_limit(std::string_view control) const override;
    /// Tells that no field is typed in secret.
    [[nodiscard]] bool masked(std::string_view control) const override;
    /// Returns the map window, the small map, the window's frame on it and
    /// the capture scale, once the Crusades are entered.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialoguePicture>
    pictures() const override;
    /// Returns no scroll: the console has no scrolled page.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueScroll scroll() const override;
    /// Scrolls nothing.
    void scroll_to(int32_t position) override;
    /// Tells, once, that the player leaves the Boneyards by Back.
    [[nodiscard]] bool leaves() override;

  private:

    struct State;
    std::unique_ptr<State> state_;
};

} // namespace oa::boneyards::kingdoms_ui_screens_by_meta
