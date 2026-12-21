// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The War Room's first two consoles as one dialogue of the game's
// multiplayer screens: the update console's placeholder pass, then the login
// console with the master server baked into the build, over the shared login
// and update-pass models.
#pragma once

#include "oa/boneyards/screens/login.hpp"
#include "oa/boneyards/screens/update_pass.hpp"
#include "oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::boneyards::kingdoms_ui_screens_by_shell {

/// The installed screen of the update console.
inline constexpr std::string_view kUpdateScreen = "byupdateconsole";
/// The installed screen of the login console.
inline constexpr std::string_view kLoginScreen = "byloginconsole";

/// The master server baked into the build, as the login list shows it. The
/// login goes to the entry the session's server list selects, which is this
/// one unless the player names another list.
inline constexpr const char* kMasterServerLabel = "Alpha (alpha.coreprime.net)";

/// What the Kingdoms update console's list says, in the order the lines appear.
inline constexpr const char* kUpdatePassLines[screens::kUpdatePassLineCount] = {
    "Checking for updates...",
    "Contacting update server",
    "Checking boneyards.hpi",
    "Checking boneyards2.hpi",
    "Checking the Darien Crusades data",
    "Checking the Crusades battles",
    "Checking the Crusades map",
    "Update sequence complete",
};

/// The update console's progress bar, as the installed console places it.
inline constexpr int32_t kProgressWidth = 166;
inline constexpr int32_t kProgressHeight = 17;
/// The bar's blue: red, green, blue and opacity.
inline constexpr std::array<uint8_t, 4> kProgressBrush = {13, 14, 240, 75};

/// The login list says this while it looks for the server.
inline constexpr const char* kSearchingLine = "Searching for a Server";
/// The login list says this once the server has answered.
inline constexpr const char* kServerFoundLine = "Server System Found...";
/// The login list says this while the server checks the account.
inline constexpr const char* kRequestingLine = "Requesting Permission";
/// The login list says this when the server lets the player in.
inline constexpr const char* kGrantedLine = "Permission Granted";
/// The login list says these before the server's own reason for a refusal.
inline constexpr const char* kDeniedLines[] = {
    "PERMISSION DENIED",
    "If you are a registered user, check Username and/or Password for errors.",
    "Otherwise, press the register button to register.",
};
/// The login list opens with these for a player who has logged in before.
inline constexpr const char* kReturningPrompt[] = {
    "Welcome to the Boneyards.",
    "Enter your username and",
    "password, or press the",
    "button at the upper right",
    "corner to register.",
};
/// The login list opens with these when no login is remembered.
inline constexpr const char* kFirstVisitPrompt[] = {
    "Welcome to the Boneyards.",
    "If this is your first time",
    "here, press the ",
    "button at the upper right",
    "corner to register.",
};

/// How many characters of a line a console's list shows before it goes on in
/// the next row.
inline constexpr std::size_t kListRowCharacters = 30;

/// Breaks one line into the rows a console's list shows.
///
/// A row breaks before the last space, backslash, slash or full stop among
/// its first kListRowCharacters, and one character short of that count when
/// it has none. Spaces at the break are left out, and each row after the
/// first is indented by two spaces.
///
/// @param text the line
/// @param[in,out] rows receives the rows; an empty line adds none
void append_list_rows(std::string_view text, std::vector<std::string>& rows);

namespace detail {

/// What the consoles keep between calls.
struct ShellState;

} // namespace detail

/// The update console, then the login console, of one War Room visit.
///
/// The session opens it with the War Room and passes it what the service
/// reports about the login. The update console is the screen the game opens
/// for the War Room; the session's frames play its pass. The login console
/// is a dialogue of the game's multiplayer screens, which pass it the
/// player's presses. Once the dossier of a login has come, it shows nothing
/// and the War Room console takes its place.
class ShellDialogue final : public oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue {
  public:

    /// Creates the dialogue with no console showing.
    ShellDialogue();
    /// Destroys the dialogue without sending anything.
    ~ShellDialogue() override;
    ShellDialogue(const ShellDialogue&) = delete;
    ShellDialogue& operator=(const ShellDialogue&) = delete;

    /// Shows the update console and starts its pass.
    ///
    /// @param service the service Okay logs in through; null leaves Okay
    ///     without a login
    /// @param beta_login_ux BetaLoginUX the last login stored, 0 or 1
    /// @param saved_name the name of the last login; empty for none
    void open(const BoneyardsService* service, int32_t beta_login_ux, std::string saved_name);

    /// Closes the console showing without sending anything more.
    void close();

    /// Plays one frame of the update pass. The frame the pass finishes, the
    /// login console takes the update console's place. Another console does
    /// not change.
    void step();

    /// Adds what the service reports about a login to the login console's list.
    ///
    /// The server's answer and its account check have Kingdoms' own lines. A
    /// text that follows the account check is its refusal: kDeniedLines come
    /// before it. A wrong password also names the reset address, as the
    /// shared login shows it.
    ///
    /// @param text the service's status text; null is ignored
    void login_report(const char* text);

    /// Takes the end of a login attempt without a login: Okay logs in again.
    void login_ended();

    /// Adds kGrantedLine to the login list: the server let the player in,
    /// and the account's dossier is on its way.
    void login_granted();

    /// Returns the update console's or the login console's screen; empty when
    /// neither shows.
    [[nodiscard]] std::string_view screen() const override;

    /// Fills the login console the screens have just loaded: the name of the
    /// last login, Guest Login not offered, and Okay waiting for a name and a
    /// password.
    ///
    /// @param panel the console's controls
    /// @param files the installed game files
    void opened(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;

    /// Greys Okay while the name or the password is empty, or while a login
    /// is on its way.
    ///
    /// @param panel the login console's controls
    /// @param files the installed game files
    /// @return true when Okay changed its face
    bool refresh(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;

    /// Acts on a control of the login console: Okay logs in with the name and
    /// password typed, Cancel leaves the War Room, and Register opens the
    /// registration console the login model is given, or nothing.
    ///
    /// @param panel the console's controls, with what the player typed
    /// @param control the control's name
    void press(oa::formats::gui::Widget& panel, std::string_view control) override;

    /// Leaves the War Room, as Cancel does.
    void dismiss() override;

    /// Returns nothing: the consoles tell the player everything in their lists.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueNotice take_notice() override;

    /// Does nothing: the consoles ask no question.
    void agree() override;

    /// Returns the characters the name and the password take.
    ///
    /// @param control the entry's name
    [[nodiscard]] std::size_t text_limit(std::string_view control) const override;

    /// Tells that the password shows asterisks.
    ///
    /// @param control the entry's name
    [[nodiscard]] bool masked(std::string_view control) const override;

    /// Returns the update console's progress bar, filled as far as the pass has gone.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialoguePicture>
    pictures() const override;

    /// Returns no page: the consoles' lists scroll with their own sliders.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueScroll scroll() const override;

    /// Does nothing: the consoles have no page to move.
    ///
    /// @param position steps below the first place
    void scroll_to(int32_t position) override;

    /// Returns the update list, or the server list and the status list.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialogueList>
    lists() const override;

    /// Tells that the login console is gone once it has closed.
    ///
    /// @param screen a screen shown before
    [[nodiscard]] bool holds(std::string_view screen) const override;

    /// Tells, once, that Cancel or Escape left the War Room.
    [[nodiscard]] bool leaves() override;

  private:

    std::unique_ptr<detail::ShellState> state_;
};

} // namespace oa::boneyards::kingdoms_ui_screens_by_shell
