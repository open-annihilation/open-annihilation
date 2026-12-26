// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The War Room's first consoles as one dialogue of the game's multiplayer
// screens: the update console's file checks, the login console with the
// master server baked into the build, and the registration consoles its
// Register button opens, over the shared login, update-pass and registration
// models.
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
/// The web registration console: the page's address and its code.
inline constexpr std::string_view kRegisterScreen = "oa_by_register";
/// The web registration console of a machine that cannot open a browser.
inline constexpr std::string_view kRegisterDeckScreen = "oa_by_register_deck";
/// The registration form an account with BetaLoginUX can open in the game.
inline constexpr std::string_view kRegisterFormScreen = "byregisterconsole";

/// Shows a selection of the required Kingdoms archives, with their sizes in
/// bytes. Entry has checked the files before the console opens.
inline constexpr const char* kUpdatePassLines[screens::kUpdatePassLineCount] = {
    "Checking for updates...",
    "boneyards.hpi: begin verify (file size: 460225)",
    "boneyards2.hpi: begin verify (file size: 48535)",
    "Jersey.hpi: begin verify (file size: 67469)",
    "V2Rocket.hpi: begin verify (file size: 486289)",
    "V3Rocket.hpi: begin verify (file size: 2735599)",
    "meta.hpi: begin verify (file size: 2105720)",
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
/// The login list opens with these for a player who has logged in before. The
/// original leaves the button's name out of the sentence; here it has the name
/// its help line gives it.
inline constexpr const char* kReturningPrompt[] = {
    "Welcome to the Boneyards.",
    "Enter your username and",
    "password, or press the",
    "Register button at the",
    "upper right corner to",
    "register.",
};
/// The login list opens with these when no login is remembered, with the
/// button's name as in kReturningPrompt.
inline constexpr const char* kFirstVisitPrompt[] = {
    "Welcome to the Boneyards.",
    "If this is your first time",
    "here, press the Register",
    "button at the upper right",
    "corner to register.",
};

/// The login console's help line for Guest Login and its words, while guests
/// are not offered.
inline constexpr const char* kNoGuestsHelp = "No guests. Register makes an account.";
/// Its help line for Okay while the name or the password is empty.
inline constexpr const char* kMissingHelp = "Type your username and password";
/// Its help line for Okay while a login is on its way.
inline constexpr const char* kBusyHelp = "Signing in...";

/// The most characters the registration form's entries take.
inline constexpr int32_t kRegisterNameCharacters = 14;
inline constexpr int32_t kRegisterPasswordCharacters = 15;
inline constexpr int32_t kRegisterEmailCharacters = 63;
/// The registration form's list opens with these.
inline constexpr const char* kRegisterPrompt[] = {
    "Register here for the",
    "Boneyards. If you've already",
    "registered for TA97 you",
    "may register with the same",
    "username and password.",
};
/// The registration form's list says this when Okay sends the form.
inline constexpr const char* kSubmittingLine = "Submitting Registration Request";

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

/// The update console, the login console and the registration consoles of one
/// War Room visit.
///
/// The session opens it with the War Room and passes it what the service
/// reports about the login. The update console is the screen the game opens
/// for the War Room; the session's frames play its pass. The login console
/// is a dialogue of the game's multiplayer screens, which pass it the
/// player's presses. Register opens a registration console over it, which
/// goes back to it with what the player typed. Once the dossier of a login has come, it shows nothing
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
    /// The server list is read again, since the server may have sent its own.
    void login_ended();

    /// Adds kGrantedLine to the login list: the server let the player in,
    /// and the account's dossier is on its way.
    void login_granted();

    /// Returns the screen of the console showing; empty when none shows.
    [[nodiscard]] std::string_view screen() const override;

    /// Returns the panel of the registration console showing; empty for the
    /// update and login consoles, which the game installs.
    [[nodiscard]] std::string_view layout() const override;

    /// Fills the console the screens have just loaded. The login console has
    /// the name of the last login, Guest Login not offered with a help line
    /// that says so, and Okay waiting for a name and a password. The web registration console has the page's
    /// address, and its way to the form only with BetaLoginUX. The form has
    /// the note about the player's details that the installed form shows.
    ///
    /// @param panel the console's controls
    /// @param files the installed game files
    void opened(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;

    /// Greys the login console's Okay while the name or the password is
    /// empty, or while a login is on its way, and the registration form's
    /// while one of its entries is empty. The help line of the login console's
    /// Okay says why it is grey.
    ///
    /// @param panel the console's controls
    /// @param files the installed game files
    /// @return true when Okay changed its face or its help line
    bool refresh(oa::formats::gui::Widget& panel, const oa::AssetStore& files) override;

    /// Acts on a control of the console showing. On the login console Okay
    /// logs in to the chosen server with the name and password typed, Cancel leaves the War Room,
    /// and Register opens the web registration console. There Okay opens the
    /// page in the player's browser and InGame opens the form. The form's
    /// Okay checks what was typed and says why it cannot be sent, or that the
    /// server takes no registrations from the game yet. Cancel on a
    /// registration console goes back to the login console.
    ///
    /// @param panel the console's controls, with what the player typed
    /// @param control the control's name
    void press(oa::formats::gui::Widget& panel, std::string_view control) override;

    /// Chooses the server the next login goes to. While a login is on its way
    /// the choice stays.
    ///
    /// @param panel the console's controls
    /// @param list the list box's name; only the login console's server list has a choice
    /// @param row the row, from 0
    void choose(oa::formats::gui::Widget& panel, std::string_view list, int32_t row) override;

    /// Keeps the control under the pointer, whose help line may change while
    /// the pointer rests on it.
    ///
    /// @param panel the console's controls
    /// @param control the control's name; empty for none
    void pointed(oa::formats::gui::Widget& panel, std::string_view control) override;

    /// Shows Guest Login's help line for the words beside it too.
    ///
    /// @param panel the console's controls
    /// @param x the pointer's column on the screen
    /// @param y the pointer's row on the screen
    void moved(oa::formats::gui::Widget& panel, int32_t x, int32_t y) override;

    /// Does what Cancel does: goes back from a registration console, and
    /// leaves the War Room from another one.
    void dismiss() override;

    /// Returns nothing: the consoles tell the player everything in their lists.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueNotice take_notice() override;

    /// Does nothing: the consoles ask no question.
    void agree() override;

    /// Returns the characters an entry of the console showing takes.
    ///
    /// @param control the entry's name
    [[nodiscard]] std::size_t text_limit(std::string_view control) const override;

    /// Tells that the password shows asterisks.
    ///
    /// @param control the entry's name
    [[nodiscard]] bool masked(std::string_view control) const override;

    /// Returns the update console's progress bar, filled as far as the pass
    /// has gone, or the web registration console's code.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialoguePicture>
    pictures() const override;

    /// Returns no page: the consoles' lists scroll with their own sliders.
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::DialogueScroll scroll() const override;

    /// Does nothing: the consoles have no page to move.
    ///
    /// @param position steps below the first place
    void scroll_to(int32_t position) override;

    /// Returns the update list, the login console's server list and status
    /// list, or the registration form's status list.
    [[nodiscard]] std::span<const oa::kingdoms::ui::screens_multiplayer::DialogueList>
    lists() const override;

    /// Tells which consoles are gone: the login console once it has closed,
    /// and a registration console once another one shows.
    ///
    /// @param screen a screen shown before
    [[nodiscard]] bool holds(std::string_view screen) const override;

    /// Tells, once, that Cancel or Escape left the War Room.
    [[nodiscard]] bool leaves() override;

  private:

    std::unique_ptr<detail::ShellState> state_;
};

} // namespace oa::boneyards::kingdoms_ui_screens_by_shell
