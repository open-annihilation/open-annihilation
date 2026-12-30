// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The update console's file checks, the login console and the
// registration consoles, over the shared login, update-pass and registration
// models. The multiplayer screens fill and scroll the lists, type in the
// entries and draw the asterisks; this file says what the lists hold and what
// the buttons do.

#include "oa/boneyards/kingdoms_ui_screens_by_shell.hpp"

#include "panels.hpp"
#include "registration_code.hpp"

#include "oa/base/text/line_break.hpp"
#include "oa/boneyards/screens/registration.hpp"
#include "oa/boneyards/shown_text.hpp"
#include "oa/formats/gui.hpp"
#include "oa/kingdoms/ui/gui/panel_parts.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <limits>
#include <utility>

namespace oa::boneyards::kingdoms_ui_screens_by_shell {
namespace {

using oa::formats::gui::Widget;
namespace shown = oa::kingdoms::ui::screens_multiplayer;
namespace panel = oa::kingdoms::ui::gui::panel;

constexpr std::string_view kUpdateList = "UpdateStatus";
constexpr std::string_view kProgressBar = "ProgressBar";
constexpr std::string_view kServerList = "ServerList";
constexpr std::string_view kStatusList = "Status";
constexpr std::string_view kNameEntry = "Username";
constexpr std::string_view kPasswordEntry = "Password";
constexpr std::string_view kEmailEntry = "Email";
constexpr std::string_view kFormEntries[] = {kNameEntry, kPasswordEntry, kEmailEntry};
constexpr std::string_view kHelpLine = "HelpText";
constexpr std::string_view kGuestChoice = "GuestLogin";
/// The words beside the login console's Guest Login.
constexpr std::string_view kGuestWords = "Static0";
constexpr std::string_view kCodePicture = "QR";
/// The way from the web console to the form: the button and what it stands on.
constexpr std::string_view kInGameParts[] = {"InGame", "InGameEdge", "InGameFace", "InGameLabel"};
/// The gold of its letters: red, green and blue.
constexpr int32_t kInGameLetters[] = {214, 172, 66};
/// A button's faces: greyed and refusing a press, and ready for one.
constexpr int32_t kDisabled = 0;
constexpr int32_t kReady = 2;
/// The pixels a status row may take before the list breaks it. The consoles
/// break the lines of the game's own languages into rows themselves, so the
/// list keeps each row whole.
constexpr int32_t kWholeRow = std::numeric_limits<int16_t>::max();
/// What each further row of a line begins with.
constexpr std::string_view kListRowIndent = "  ";

/// Pixels a row of the update console's list has before the list's scroll bar.
constexpr int32_t kUpdateListRoom = 151;

/// The opacity of the progress bar's fill, as the loading bar has it.
constexpr auto kProgressAlpha = [] {
    std::array<uint8_t, static_cast<std::size_t>(kProgressWidth * kProgressHeight)> alpha{};
    alpha.fill(kProgressBrush[3]);
    return alpha;
}();

/// The console showing.
enum class Console : uint8_t { none, update, login, register_web, register_deck, register_form };

/// Tells whether a console is one Register opens.
bool registers(Console console) {
    return console == Console::register_web || console == Console::register_deck ||
           console == Console::register_form;
}

/// Gives a control the line the console shows while the pointer is on it.
///
/// @param[in,out] control the control
/// @param line the line
/// @return true when the control had another one
bool set_help(Widget& control, std::string_view line) {
    if (control.help.text.text == line)
        return false;
    control.help.text = {static_cast<int32_t>(line.size()), std::string(line)};
    return true;
}

/// Copies `text` into a fixed field, as the shared models keep it.
///
/// @param[out] out field to fill
/// @param capacity bytes in `out`, including the terminator
/// @param text text to copy
void copy_field(char* out, std::size_t capacity, std::string_view text) {
    std::snprintf(out, capacity, "%.*s", static_cast<int>(text.size()), text.data());
}

/// Tells whether the words shown are an installed language pack's.
///
/// Its letters are of any width, so a list breaks its lines to its own room.
/// The game's own languages keep the rows Kingdoms gives them.
///
/// @return true for a pack's language
bool pack_shown() {
    namespace languages = oa::data::languages;
    return languages::interface_language().source == languages::Source::installed;
}

/// Adds one line to a list: broken into its rows, or whole for the list to
/// break when a language pack is shown.
///
/// @param line the line, as it is shown
/// @param[in,out] rows receives its rows; an empty line adds none
void append_line(std::string_view line, std::vector<std::string>& rows) {
    if (!pack_shown())
        append_list_rows(line, rows);
    else if (!line.empty())
        rows.emplace_back(line);
}

/// Adds each line of `text` to a list. A line ends at a newline, or at the
/// two characters "\\n" the shared texts use for one. Each line is an id of its
/// own for a language pack.
///
/// @param text the lines
/// @param[in,out] rows receives their rows
void append_lines(std::string_view text, std::vector<std::string>& rows) {
    constexpr std::string_view written_break = "\\n";
    while (!text.empty()) {
        const std::size_t newline = text.find('\n');
        const std::size_t written = text.find(written_break);
        const std::size_t end = std::min(newline, written);
        append_line(worded(text.substr(0, end)), rows);
        if (end == std::string_view::npos)
            return;
        text.remove_prefix(end + (end == written ? written_break.size() : 1));
    }
}

/// Makes the rows of a list from its lines.
///
/// @param lines the lines, one row each
/// @return the rows
std::vector<shown::DialogueRow> rows_of(std::span<const std::string> lines) {
    std::vector<shown::DialogueRow> rows;
    for (const std::string& line : lines)
        rows.push_back({line});
    return rows;
}

/// Returns the note about the player's details from the installed form.
///
/// It is the caption at the place of our form's own note, which holds no words.
///
/// @param panel our form
/// @param note its note
/// @param files the installed game files
/// @return its words; empty when the installed form has none there
std::string installed_note(const Widget& panel, const Widget& note, const oa::AssetStore& files) {
    const auto file = files.read_if_present("guis/" + std::string(kRegisterFormScreen) + ".gui");
    if (!file)
        return {};
    const auto installed = oa::formats::gui::parse(
        {reinterpret_cast<const char*>(file->bytes.data()), file->bytes.size()}
    );
    if (!installed.ok() || installed.value->roots.empty())
        return {};
    const Widget& form = installed.value->roots.front();
    for (const Widget& w : form.children) {
        const auto state = static_cast<std::size_t>(w.state);
        const bool there = w.x - form.x == note.x - panel.x && w.y - form.y == note.y - panel.y;
        if (w.kind == note.kind && there && state < w.texts.size())
            return w.texts[state].text.text;
    }
    return {};
}

/// Counts the bytes of a text's first characters, so that no letter is cut.
///
/// @param text the text, in UTF-8
/// @param characters how many characters to take
/// @return their bytes, or the whole text's when it has no more
std::size_t bytes_of(std::string_view text, std::size_t characters) {
    std::size_t at = 0;
    for (; at < text.size(); ++at)
        if ((static_cast<uint8_t>(text[at]) & 0xc0) != 0x80 && characters-- == 0)
            break;
    return at;
}

} // namespace

void append_list_rows(std::string_view text, std::vector<std::string>& rows) {
    constexpr std::string_view break_marks = " \\/.";
    const std::string indent(kListRowIndent);
    bool first = true;
    while (!text.empty()) {
        std::size_t taken = text.size();
        if (oa::base::text::has_wide_script(text)) {
            // Its characters are twice as wide, and it has no spaces to break at.
            const auto row = oa::base::text::first_row(text, [](std::string_view start) {
                return oa::base::text::text_columns(start) <= kListRowCharacters;
            });
            rows.push_back(
                (first ? std::string() : indent) + std::string(text.substr(0, row.bytes))
            );
            first = false;
            text.remove_prefix(row.next);
            continue;
        }
        if (const std::size_t full = bytes_of(text, kListRowCharacters); full < text.size()) {
            taken = text.substr(0, full).find_last_of(break_marks);
            if (taken == std::string_view::npos || taken == 0)
                taken = bytes_of(text, kListRowCharacters - 1);
        }
        rows.push_back((first ? std::string() : indent) + std::string(text.substr(0, taken)));
        first = false;
        text.remove_prefix(taken);
        text.remove_prefix(std::min(text.find_first_not_of(' '), text.size()));
    }
}

namespace detail {

struct ShellState {
    Console console{Console::none};
    screens::UpdatePass pass{};
    screens::LoginDialog login{};
    std::string saved_name{};
    bool awaiting_permission{}; ///< the server is checking the account
    bool leaving{};             ///< Cancel or Escape left the War Room
    std::string okay_help{};    ///< the login console's own help line for Okay
    std::string pointed{};      ///< the control under the pointer

    std::vector<std::string> status_lines{};
    std::vector<shown::DialogueRow> update_rows{}, server_rows{}, status_rows{};
    int32_t chosen_server{-1}; ///< the row of server_rows the login goes to; -1 for none
    uint32_t server_revision{}, status_revision{};
    std::vector<shown::DialogueList> lists{};

    std::vector<uint16_t> bar{};
    shown::DialoguePicture picture{};

    screens::RegistrationConsole web{};
    screens::RegistrationForm form{};
    std::vector<std::string> form_lines{};
    std::vector<shown::DialogueRow> form_rows{};

    [[nodiscard]] bool busy() const { return login.state == screens::LoginState::connecting; }

    /// Shows the update pass as far as it has gone: its lines and its bar.
    void show_pass() {
        update_rows.clear();
        for (int32_t line = 0; line < pass.lines; ++line)
            update_rows.push_back({worded(kUpdatePassLines[line])});
        Widget bar_control;
        bar_control.width = kProgressWidth;
        bar_control.height = kProgressHeight;
        const auto [red, green, blue, opacity] = kProgressBrush;
        bar = panel::progress_fill(
            bar_control,
            pass.fill,
            screens::kUpdatePassFillFull,
            {red, green, blue, opacity},
            shown::dialogue_clear_sample
        );
        picture = {kProgressBar, kProgressWidth, kProgressHeight, bar};
        picture.alpha = kProgressAlpha;
        shown::DialogueList checks;
        checks.control = kUpdateList;
        checks.shape = shown::DialogueRows::wrapped;
        checks.rows = update_rows;
        checks.wrap = kUpdateListRoom;
        // The bar rises every frame; the list is drawn again with it.
        checks.revision = static_cast<uint32_t>(pass.frame) + 1;
        checks.follows = true;
        lists = {checks};
    }

    /// Shows the login console's two lists, while the login console shows.
    void show_login_lists() {
        if (console != Console::login)
            return;
        status_rows = rows_of(status_lines);
        shown::DialogueList servers;
        servers.control = kServerList;
        servers.shape = shown::DialogueRows::lines;
        servers.rows = server_rows;
        servers.selected = chosen_server;
        servers.revision = ++server_revision;
        lists = {servers, status_list(status_rows)};
    }

    /// Returns the status list of a console, showing its newest row.
    shown::DialogueList status_list(const std::vector<shown::DialogueRow>& rows) {
        shown::DialogueList status;
        status.control = kStatusList;
        status.shape = shown::DialogueRows::wrapped;
        status.rows = rows;
        if (pack_shown())
            status.hanging = kListRowIndent;
        else
            status.wrap = kWholeRow;
        status.revision = ++status_revision;
        status.follows = true;
        return status;
    }

    /// Adds a line to the status list.
    void say(std::string_view line) {
        append_line(worded(line), status_lines);
        show_login_lists();
    }

    /// Shows the login console with its opening lines.
    void show_login() {
        console = Console::login;
        status_lines.clear();
        if (saved_name.empty()) {
            for (const char* line : kFirstVisitPrompt)
                append_line(worded(line), status_lines);
        } else {
            for (const char* line : kReturningPrompt)
                append_line(worded(line), status_lines);
        }
        login.status_user = this;
        login.show_servers = [](void* user, std::span<const std::string> locations, int32_t row) {
            auto& shell = *static_cast<ShellState*>(user);
            shell.server_rows = rows_of(locations);
            shell.chosen_server = row;
            shell.show_login_lists();
        };
        screens::login_refresh_servers(&login);
    }

    /// Leaves the War Room, giving up a login on its way.
    void leave() {
        if (busy() && login.service != nullptr)
            screens::login_on_control(&login, screens::LoginControl::cancel_button);
        console = Console::none;
        lists.clear();
        leaving = true;
    }

    /// Shows the web registration console over the login console. A machine
    /// that cannot open a browser has the one without the button for it.
    void show_registration() {
        const bool browser = screens::registration_browser_available();
        screens::registration_init(
            &web, generated::registration_address, browser ? 1 : 0, login.registration_form
        );
        console = browser ? Console::register_web : Console::register_deck;
        lists.clear();
    }

    /// Shows the registration form with its opening lines, when the account
    /// is offered it.
    void show_form() {
        screens::registration_select(&web, 1);
        if (web.route == 0)
            return;
        screens::registration_form_init(&form);
        form.single_entry = 1;
        form_lines.clear();
        for (const char* line : kRegisterPrompt)
            append_line(worded(line), form_lines);
        console = Console::register_form;
        show_form_list();
    }

    /// Shows the registration form's list.
    void show_form_list() {
        form_rows = rows_of(form_lines);
        lists = {status_list(form_rows)};
    }

    /// Goes back from a registration console to the login console.
    void back_to_login() {
        console = Console::login;
        form = {};
        show_login_lists();
    }

    /// Tells whether every entry of the registration form holds something.
    static bool form_filled(Widget& panel) {
        return std::ranges::none_of(kFormEntries, [&](std::string_view entry) {
            return panel::typed(panel, entry).empty();
        });
    }

    /// Checks the registration form and says why it cannot be sent, or what
    /// the server answers. No server takes registrations from the game yet, so
    /// a form that passes gets that answer and the page's address, and can be
    /// sent again.
    void send_form(Widget& panel) {
        if (!form_filled(panel))
            return;
        copy_field(form.name, sizeof form.name, panel::typed(panel, kNameEntry));
        copy_field(form.password, sizeof form.password, panel::typed(panel, kPasswordEntry));
        copy_field(form.email, sizeof form.email, panel::typed(panel, kEmailEntry));
        if (screens::registration_form_submit(&form) != screens::registration_check::ok) {
            // The line after the form's two hints says what is wrong.
            constexpr std::size_t problem = 2;
            append_lines(oa::boneyards::shown_text(form.status[problem]), form_lines);
        } else {
            append_line(worded(kSubmittingLine), form_lines);
            screens::registration_form_receive(&form);
            char reply[256];
            screens::registration_reply_text(form.reply, form.name, reply, sizeof reply);
            append_lines(oa::boneyards::shown_text(reply), form_lines);
            append_line(web.host, form_lines);
            screens::registration_form_abandon(&form);
        }
        show_form_list();
    }

    /// Greys Okay while an entry of the login console or of the registration
    /// form is empty, or while a login is on its way.
    ///
    /// On the login console its help line says why it is grey.
    ///
    /// @param panel the console's controls
    /// @return true when Okay changed its face or its help line
    bool face_okay(Widget& panel) const {
        if (console == Console::register_form)
            return panel::set_face(panel, "Okay", form_filled(panel) ? kReady : kDisabled);
        if (console != Console::login)
            return false;
        const bool filled = !panel::typed(panel, kNameEntry).empty() &&
                            !panel::typed(panel, kPasswordEntry).empty();
        const bool ready = !busy() && filled;
        bool changed = panel::set_face(panel, "Okay", ready ? kReady : kDisabled);
        const std::string line = busy()   ? worded(kBusyHelp)
                                 : filled ? worded(okay_help)
                                          : worded(kMissingHelp);
        if (Widget* okay = panel::find(panel, "Okay"); okay && set_help(*okay, line)) {
            changed = true;
            if (pointed == "Okay")
                (void)panel::recaption(panel, kHelpLine, line);
        }
        return changed;
    }

    /// Logs in to the chosen server with the name and password typed, when both are there.
    void log_in(Widget& panel) {
        copy_field(login.name, sizeof login.name, panel::typed(panel, kNameEntry));
        copy_field(login.password, sizeof login.password, panel::typed(panel, kPasswordEntry));
        copy_field(
            login.server,
            sizeof login.server,
            chosen_server < 0 ? std::string_view{}
                              : server_rows[static_cast<std::size_t>(chosen_server)].text
        );
        screens::login_update_button(&login);
        if (login.login_value == 0 || login.service == nullptr || busy())
            return;
        say(kSearchingLine);
        awaiting_permission = false;
        const std::size_t rows = status_lines.size();
        screens::login_on_control(&login, screens::LoginControl::login_button);
        // A service that refuses at once reports nothing of its own.
        if (!busy() && status_lines.size() == rows) {
            append_lines(login.status, status_lines);
            show_login_lists();
        }
    }
};

} // namespace detail

using State = detail::ShellState;

ShellDialogue::ShellDialogue() : state_(std::make_unique<State>()) {
}

ShellDialogue::~ShellDialogue() = default;

void ShellDialogue::open(
    const BoneyardsService* service, int32_t beta_login_ux, std::string saved_name
) {
    State& s = *state_;
    screens::login_init(&s.login, service, nullptr, nullptr);
    screens::login_set_registration_access(&s.login, beta_login_ux);
    s.login.registration_user = &s;
    s.login.open_registration = [](void* user) { static_cast<State*>(user)->show_registration(); };
    s.saved_name = std::move(saved_name);
    s.leaving = false;
    screens::update_pass_reset(&s.pass);
    s.console = Console::update;
    s.show_pass();
}

void ShellDialogue::close() {
    State& s = *state_;
    s.console = Console::none;
    s.lists.clear();
}

void ShellDialogue::step() {
    State& s = *state_;
    if (s.console != Console::update)
        return;
    screens::update_pass_step(&s.pass);
    s.show_pass();
    if (s.pass.finished)
        s.show_login();
}

void ShellDialogue::login_report(const char* text) {
    State& s = *state_;
    if (text == nullptr)
        return;
    if (std::strcmp(text, screens::kLoginContactText) == 0) {
        s.say(kServerFoundLine);
        return;
    }
    if (std::strcmp(text, screens::kLoginClearanceText) == 0) {
        s.awaiting_permission = true;
        s.say(kRequestingLine);
        return;
    }
    if (s.awaiting_permission) {
        s.awaiting_permission = false;
        for (const char* line : kDeniedLines)
            append_line(worded(line), s.status_lines);
    }
    // The shared login words a wrong password's line.
    screens::login_set_status(&s.login, text);
    append_lines(s.login.status, s.status_lines);
    s.show_login_lists();
}

void ShellDialogue::login_ended() {
    screens::login_on_reset(&state_->login);
}

void ShellDialogue::login_granted() {
    State& s = *state_;
    s.say(kGrantedLine);
}

std::string_view ShellDialogue::screen() const {
    switch (state_->console) {
    case Console::update:
        return kUpdateScreen;
    case Console::login:
        return kLoginScreen;
    case Console::register_web:
        return kRegisterScreen;
    case Console::register_deck:
        return kRegisterDeckScreen;
    case Console::register_form:
        return kRegisterFormScreen;
    case Console::none:
        break;
    }
    return {};
}

std::string_view ShellDialogue::layout() const {
    switch (state_->console) {
    case Console::register_web:
        return panels::web_console();
    case Console::register_deck:
        return panels::deck_console();
    case Console::register_form:
        return panels::form_console();
    case Console::none:
    case Console::update:
    case Console::login:
        break;
    }
    return {};
}

void ShellDialogue::opened(Widget& panel, const oa::AssetStore& files) {
    State& s = *state_;
    if (s.console == Console::register_form) {
        if (Widget* note = panel::find(panel, "Privacy"))
            panel::caption(*note, worded(installed_note(panel, *note, files)));
        s.face_okay(panel);
        return;
    }
    if (registers(s.console)) {
        (void)panel::recaption(panel, "Address", s.web.host);
        if (Widget* okay = panel::find(panel, "Okay")) {
            // The address stands above it: the line has no room for both.
            set_help(*okay, worded("Open this page in your browser"));
        }
        if (s.web.in_game_route == 0) {
            for (const std::string_view part : kInGameParts)
                panel::hide(panel, part);
        } else if (Widget* label = panel::find(panel, "InGameLabel")) {
            constexpr int32_t plain_colour = 3; // red, green, blue and opacity
            label->text_colour.kind = plain_colour;
            std::ranges::copy(kInGameLetters, std::begin(label->text_colour.component));
        }
        return;
    }
    if (s.console != Console::login)
        return;
    if (Widget* name = panel::find(panel, kNameEntry))
        name->edit_text = {static_cast<int32_t>(s.saved_name.size()), s.saved_name};
    // Guest Login is not offered: the choice is drawn greyed and says so.
    if (Widget* guest = panel::find(panel, kGuestChoice); guest && !screens::kGuestsOffered) {
        guest->state = kDisabled;
        set_help(*guest, worded(kNoGuestsHelp));
    }
    if (const Widget* okay = panel::find(panel, "Okay"))
        s.okay_help = okay->help.text.text;
    s.face_okay(panel);
}

bool ShellDialogue::refresh(Widget& panel, const oa::AssetStore& /*files*/) {
    return state_->face_okay(panel);
}

void ShellDialogue::press(Widget& panel, std::string_view control) {
    State& s = *state_;
    if (registers(s.console)) {
        if (control == "Cancel")
            s.back_to_login();
        else if (control == "InGame")
            s.show_form();
        else if (control == "Okay" && s.console == Console::register_form)
            s.send_form(panel);
        else if (control == "Okay")
            screens::registration_open_browser(&s.web);
        return;
    }
    if (s.console != Console::login)
        return;
    if (control == "Okay")
        s.log_in(panel);
    else if (control == "Cancel")
        s.leave();
    else if (control == "Register")
        screens::login_on_control(&s.login, screens::LoginControl::register_button);
}

void ShellDialogue::choose(Widget& /*panel*/, std::string_view list, int32_t row) {
    State& s = *state_;
    if (s.console != Console::login || list != kServerList)
        return;
    if (!s.busy() && row >= 0 && static_cast<std::size_t>(row) < s.server_rows.size())
        s.chosen_server = row;
    // The list box has moved its choice already, so it is shown again either way.
    s.show_login_lists();
}

void ShellDialogue::pointed(Widget& /*panel*/, std::string_view control) {
    state_->pointed = control;
}

void ShellDialogue::moved(Widget& panel, int32_t x, int32_t y) {
    if (state_->console != Console::login)
        return;
    const Widget* words = panel::find(panel, kGuestWords);
    const Widget* guest = panel::find(panel, kGuestChoice);
    if (words == nullptr || guest == nullptr)
        return;
    if (x >= words->x && y >= words->y && x < words->x + words->width &&
        y < words->y + words->height)
        (void)panel::recaption(panel, kHelpLine, guest->help.text.text);
}

void ShellDialogue::dismiss() {
    if (registers(state_->console))
        state_->back_to_login();
    else if (state_->console != Console::none)
        state_->leave();
}

shown::DialogueNotice ShellDialogue::take_notice() {
    return {};
}

void ShellDialogue::agree() {
}

std::size_t ShellDialogue::text_limit(std::string_view control) const {
    if (state_->console == Console::register_form) {
        if (control == kNameEntry)
            return static_cast<std::size_t>(screens::kRegistrationNameMax);
        if (control == kEmailEntry)
            return static_cast<std::size_t>(kRegisterEmailCharacters);
        return control == kPasswordEntry ? static_cast<std::size_t>(kRegisterPasswordCharacters)
                                         : 0;
    }
    if (control == kNameEntry)
        return static_cast<std::size_t>(kPlayerNameCharacters);
    return control == kPasswordEntry ? static_cast<std::size_t>(kPasswordCharacters) : 0;
}

bool ShellDialogue::masked(std::string_view control) const {
    return control == kPasswordEntry;
}

std::span<const shown::DialoguePicture> ShellDialogue::pictures() const {
    // The page's address as a code, which the build draws.
    static const shown::DialoguePicture code{
        kCodePicture,
        generated::registration_code_side,
        generated::registration_code_side,
        generated::registration_code
    };
    switch (state_->console) {
    case Console::update:
        return {&state_->picture, 1};
    case Console::register_web:
    case Console::register_deck:
        return {&code, 1};
    case Console::none:
    case Console::login:
    case Console::register_form:
        break;
    }
    return {};
}

shown::DialogueScroll ShellDialogue::scroll() const {
    return {};
}

void ShellDialogue::scroll_to(int32_t /*position*/) {
}

std::span<const shown::DialogueList> ShellDialogue::lists() const {
    return state_->lists;
}

bool ShellDialogue::holds(std::string_view screen) const {
    if (screen == kLoginScreen)
        return state_->console == Console::login || registers(state_->console);
    const bool registration =
        screen == kRegisterScreen || screen == kRegisterDeckScreen || screen == kRegisterFormScreen;
    return !registration || screen == this->screen();
}

bool ShellDialogue::leaves() {
    return std::exchange(state_->leaving, false);
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_shell
