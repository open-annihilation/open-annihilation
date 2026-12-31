// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The connection screen, battle room and match dialogs.
#pragma once

#include "oa/formats/gui.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/netgame/lobby/battle_room.hpp"
#include "oa/kingdoms/netgame/records/session_records.hpp"
#include "oa/kingdoms/ui/multiplayer.hpp"
#include "oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp"
#include "oa/kingdoms/ui/ingame_menus/menu_actions.hpp"
#include "oa/kingdoms/present/surface.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::ui::text::fonts {
struct FontHostStore;
}

namespace oa::kingdoms::ui::screens_multiplayer {

/// A face borrowed from the menu's picture cache for the duration of a chat line.
struct ChatFont {
    KingdomsFontHandler& handler;
    text::fonts::FontHostStore& store;
    int32_t slot{};
};

/// Applies the watching choice and starts the boot queue on OK.
///
/// @param[in,out] panel the control dialog
/// @param[in,out] click button notification, completed with OK if the source was absent
/// @param[in,out] match the local seat, displayed players and setup delivery
/// @param[in,out] queue seats awaiting confirmation
/// @param[in,out] hooks window store and confirmation services
void ui_cancel_watch(
    ingame_menus::ControlDialog& panel,
    ingame_menus::Click& click,
    netgame::records::Session& match,
    ingame_menus::BootQueue& queue,
    ingame_menus::ActionHooks& hooks
);

/// Work that leaves the menu. The session supplies search results and handles
/// host and join requests. A player viewing a recording joins as a watcher.
enum class Action {
    none,
    main_menu,
    online,
    search,
    host,
    join,
    play,
    options,
    view_map,
    choose_map,
    briefing,
    settings,
    reject,
    chat,
    dismiss
};

/// Values accepted by the host form.
struct HostedGame {
    std::string player;
    std::string title;
    std::string password;
    bool allow_creon{};
};

/// Statistics supplied by the running game, in displayed player order.
struct Score {
    std::string player;
    int32_t kills{}, losses{}, score{};
};

/// Match notifications that bring up an overlay.
enum class Overlay { none, leaderboard, reject };

/// Pending confirmation supplied by the match's message box service.
struct ControlQuestion {
    std::string text{};
    void (*answer)(int32_t){};
};

/// The session's input to one visit to the connection screen.
struct Session {
    netgame::lobby::HostedNames launch{};
    bool expansion{};
    KingdomsMatchSettings settings{};
    /// The unit limit in Settings, which is the most the room's slider offers.
    /// Zero keeps the original game's room.
    int32_t unit_ceiling{};
    /// The lowest unit limit the room's slider offers.
    int32_t unit_floor{OA_KINGDOMS_UNIT_MODULUS_MIN};
    /// The unit limit a room starts with, held to what its slider offers.
    int32_t unit_start{150};
    std::string map_name{};
    std::string briefing_text{};
    bool restrict_control{};
    /// True when the selected map offers a script.
    bool map_script_available{};
    /// Returns the live match settings, or the visit's settings before a match exists.
    KingdomsMatchSettings& rules();
    /// Cancels a pending order when the pause menu opens.
    void (*cancel_command)(void*, KingdomsGame&){};
    /// The match's live control dialog, when opened from F2.
    ingame_menus::ControlDialog* control{};
    ingame_menus::ActionHooks* actions{};
    ingame_menus::BootQueue* queue{};
    ControlQuestion* confirmation{};
    netgame::records::Session* match{};
    /// Owner of the session, replay and sound services below.
    void* context{};
    /// Whether the player is connected to the Internet.
    bool (*connected)(void*){};
    /// Opens the online screen after the connection check or the player's consent.
    void (*connect)(void*, int32_t){};
    /// Gives the online session's dialogue over the War Room. Null, or a null
    /// answer, has none.
    WarRoomDialogue* (*war_room_dialogue)(void*){};
    /// Resolves a TCP/IP host name. Null uses the system resolver.
    /// Runs on a helper thread and may outlive the screen.
    bool (*resolve_host)(const char*, uint8_t ip[4]){};
    /// Lists sessions for a numeric address or the local subnet when empty.
    std::span<const frontend::messages::ListedGame> (*discover)(void*, std::string_view){};
    /// Registers the accepted hosting fields with the room.
    void (*host)(void*, const HostedGame&){};
    /// Starts play with the locally chosen recording name, empty for automatic naming.
    void (*play)(void*, std::string_view){};
    /// Keeps the name `.record` gave the game's recording, empty for automatic
    /// naming. Called as the line is typed, since the room may start at any time.
    void (*record)(void*, std::string_view){};
    /// Supplies the next incoming line and its seat, or false when none is queued.
    /// Seat ten identifies a room announcement. Null disables incoming chat.
    bool (*receive_chat)(void*, uint32_t&, std::string&){};
    /// Names the player in a seat, for a room whose match is not bound.
    /// Null keeps the match's own names.
    std::string (*player_name)(void*, uint32_t){};
    /// Publishes the local player's chosen team (`0..4`). Returns an error or empty.
    std::string (*choose_team)(void*, uint8_t){};
    /// Reads the current team (`0..4`) of a seat, for a room whose match is not bound.
    uint8_t (*seat_team)(void*, uint32_t){};
    /// Loads the indicated face in the menu cache. Required for visible chat.
    std::function<ChatFont(const char*)> chat_font{};
    /// Measures a line in a font file as a label draws it, in any script. Null
    /// leaves the War Room's names and entries uncut.
    std::function<int32_t(const char* font, const std::string& text)> text_width{};
    /// Tells whether a language pack's fonts draw every text, which a label then fits to its
    /// width in smaller letters. Null, or false, cuts the title of a contents list at its edge.
    bool (*fits_labels)() noexcept {};
    /// Measures the height a label of this width needs to show every line of a
    /// text. Null leaves the message boxes as their files have them.
    std::function<int32_t(const char* font, const std::string& text, int32_t width)> text_height{};
    /// Counts the pictures of an installed file's sequence. Null shows no
    /// pictures in the War Room's lists.
    std::function<int32_t(const DialogueIcon&)> picture_frames{};
    /// Routes page commands without the leading plus. Null means paging is unavailable.
    void (*page)(void*, std::string_view){};
    /// Clears active cheats when the switch is off or the mission forbids them.
    /// Required when changing cheats in a live match.
    void (*clear_cheats)(void*){};
    /// Enables cheats with the match's two mode arguments. Required when allowed.
    void (*apply_cheats)(void*, int32_t, int32_t){};
    /// Sends a chat line to the room.
    void (*chat)(void*, std::string_view){};
    /// Opens the player's recordings over the connection screen. Null leaves
    /// its Recordings button without an effect.
    void (*open_recordings)(void*){};
    /// Plays a named menu sound on an enabled audio device.
    void (*sound)(void*, std::string_view){};
    /// Consumes one pending match notification, filling the timeout id for Reject.
    Overlay (*poll)(void*, uint32_t&){};
    /// Reads the current scores while the board is visible.
    std::span<const Score> (*scores)(void*){};
    /// The timeout owner sets this before opening Reject.
    uint32_t late_player{};
    /// Joins the selected instance as the named player. Returns true on success.
    bool (*join)(void*, const frontend::messages::ListedGame&, const char*){};
    /// Reads the password code of an entered password. Required for a protected game.
    uint32_t (*password_code)(const char*){};
    /// Names the command line gave the host form. Empty fields keep the saved text.
    multiplayer::HostCommand command{};
    /// Saved host-form text. A field the command left unset keeps this.
    std::string saved_player{};
    std::string saved_game{};
    std::string saved_password{};
    /// Receives the player's name, the game's name and its password, in the order above,
    /// whenever the screens save them. The owner gives them to the next visit.
    void (*save_texts)(void*, std::string player, std::string game, std::string password){};
};

/// Returns the player's wording of an English text.
using Wording = std::function<std::string(const std::string&)>;

/// Puts rows in a list box, in place of the rows it has: a dialogue's lists
/// over the War Room and the chat of the online battle room.
///
/// The view stays at its first row unless the list follows its newest one and
/// its end was in view.
///
/// @param[in,out] root the panel
/// @param place the list box's place in the panel
/// @param list the rows
/// @param wording the player's language
/// @param session the faces, text widths and pictures the rows are measured by
void fill_list(
    formats::gui::Widget& root,
    std::size_t place,
    const DialogueList& list,
    const Wording& wording,
    const Session& session
);

/// A few words beside a button of the connection screen.
struct Hint {
    std::string text{};
    int32_t x{}, y{}; ///< the point the words are about, in screen pixels
    int32_t width{};  ///< width of their box in pixels
};

/// Owns a visit to the multiplayer screens. The installation and the session's
/// borrowed records must outlive the visit.
class Screens {
  public:

    /// Opens the connection screen.
    /// @param store installed game files
    /// @param session current launch settings and match services
    explicit Screens(AssetStore& store, Session session = {});
    /// Releases the screen files and dialog records.
    ~Screens();

    /// Loads an installed screen.
    /// @param id lower-case screen name
    /// @return false for a missing or unreadable screen
    bool open(std::string_view id);
    /// Returns the active screen name.
    [[nodiscard]] std::string_view current() const;
    /// Returns the active controls in file order, including nested controls.
    [[nodiscard]] std::span<const formats::gui::Widget> controls() const;
    /// Returns the visible panels from back to front in screen coordinates.
    [[nodiscard]] std::span<const formats::gui::Widget> panels() const;
    /// Lets the painter keep the view of an entry as it measures the lines.
    /// @return the same panels as panels(), in drawing order
    [[nodiscard]] std::span<formats::gui::Widget> panels_for_drawing();
    /// Returns the box that dims everything beneath it: the one in front, while
    /// it leaves some of the screen behind it in view. Null when there is none.
    /// The panels beneath it do not dim each other.
    [[nodiscard]] const formats::gui::Widget* front_box() const;
    /// Returns the picture that covers everything beneath a panel. It is
    /// darkened with the rest when the panel is the front box.
    /// @param panel one of panels()
    /// @return a panel of that picture alone; empty when the panel has none
    [[nodiscard]] std::optional<formats::gui::Widget>
    backdrop(const formats::gui::Widget& panel) const;
    /// Tells whether the War Room's dialogue hides the pointer. A message over it
    /// shows the pointer.
    [[nodiscard]] bool pointer_hidden() const;
    /// Shows a hint on the connection screen, in the player's language. The
    /// next press or key closes it and then does its own work, except that
    /// Escape only closes the hint.
    /// @param hint the words in English, and their place
    void show_hint(Hint hint);
    /// Returns the hint that is showing, or null.
    [[nodiscard]] const Hint* hint() const;
    /// Shows a message over the current screen, falling back to the help line.
    /// @param notice the words and buttons of the box
    /// @return true when the box opened
    bool show_notice(const DialogueNotice& notice);
    /// Returns the latest notice, or an empty string.
    [[nodiscard]] std::string_view notice() const;
    /// Tells whether the War Room is showing, under a dialogue or not.
    [[nodiscard]] bool in_war_room() const;
    /// Returns the text of an entry as it shows: asterisks where the War
    /// Room's dialogue hides what is typed.
    /// @param entry an entry of the active panel
    [[nodiscard]] std::string shown_text(const formats::gui::Widget& entry) const;
    /// Tells where the next letter goes in an entry, for its caret.
    /// @param entry one of the controls of a panel, by its place there
    /// @return bytes of its text before the caret, or none while the keys go elsewhere
    [[nodiscard]] std::optional<std::size_t> caret_in(const formats::gui::Widget& entry) const;
    /// Presents discovered games in their discovery order.
    /// @param games session descriptions from the network
    void discovered(std::span<const frontend::messages::ListedGame> games);
    /// Returns the hosted game, with the player's name and password.
    [[nodiscard]] const HostedGame& hosted() const;
    /// Returns the chosen address, recording name or chat line for the requested action.
    [[nodiscard]] const std::string& value() const;
    /// Displays a refusal returned by discovery or the session.
    /// @param reason the player's explanation
    void refuse(std::string reason);
    /// Refreshes scores and handles late players or leaderboard requests.
    /// @return true when the visible panels changed
    bool update();
    /// Shows the help for the button under the pointer.
    /// @param x horizontal position
    /// @param y vertical position
    void hover(int x, int y);
    /// Does what a pressed control stands for, with the sound of letting it go.
    /// The press itself was heard where it was made.
    /// @param index control in file order
    /// @param twice true for a double click
    /// @return the work for the session or another screen family
    Action activate(std::size_t index, bool twice = false);
    /// Routes a press and release to the same control.
    /// @param x column in screen pixels
    /// @param y row in screen pixels
    /// @param down true for press, false for release
    /// @param secondary true for the secondary button, which only the rows of
    ///        the War Room's lists take
    /// @return the requested session action
    Action pointer(int x, int y, bool down, bool secondary = false);
    /// Turns the wheel over a list of the War Room.
    /// @param x column in screen pixels
    /// @param y row in screen pixels
    /// @param rows rows to go down; negative goes up
    /// @return true when a list moved
    bool wheel(int x, int y, int rows);
    /// Tells whether typed text goes to an entry of the War Room.
    [[nodiscard]] bool takes_text() const;
    /// Types text in the War Room's entry.
    /// @param text UTF-8 text
    void type(std::string_view text);
    /// Handles typing, list navigation and the dialog's default buttons.
    /// A chat action has already sent the text and shown the local copy.
    /// @param code character or navigation key
    /// @return the requested session action
    Action key(int32_t code);
    /// Paints the Recordings button of the connection screen, which stays under
    /// every box over that screen.
    /// @param[in,out] frame the composed screen
    void draw(present::surface::Frame& frame) const;
    /// Paints the War Room dialogue's pictures over the controls they cover,
    /// and the caret of the entry typed in; or, under the controls, the
    /// pictures that go between the panel's picture and its controls.
    /// @param panel the panel just drawn, one of panels()
    /// @param[in,out] frame the composed screen
    /// @param under true to paint only the pictures under the controls
    void draw_pictures(
        const formats::gui::Widget& panel, present::surface::Frame& frame, bool under = false
    ) const;

  private:

    /// Presses and releases one control for a key, with the sounds of a click.
    /// @param index control in file order
    /// @return the work for the session or another screen family
    Action press(std::size_t index);

    /// Opens, refreshes and closes the panels of the War Room's dialogue and
    /// shows what it has to say.
    /// @return true when the visible panels changed
    bool follow_dialogue();

    struct State;
    std::unique_ptr<State> state_;
};

} // namespace oa::kingdoms::ui::screens_multiplayer
