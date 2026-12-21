// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The update console's placeholder pass and the login console, over the
// shared login and update-pass models. The multiplayer screens fill and
// scroll the lists, type in the entries and draw the asterisks; this file
// says what the lists hold and what the buttons do.

#include "oa/boneyards/kingdoms_ui_screens_by_shell.hpp"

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
/// A button's faces: greyed and refusing a press, and ready for one.
constexpr int32_t kDisabled = 0;
constexpr int32_t kReady = 2;
/// The pixels a status row may take before the list breaks it. The consoles
/// break their lines into rows themselves, so the list keeps each row whole.
constexpr int32_t kWholeRow = std::numeric_limits<int16_t>::max();

/// The console showing.
enum class Console : uint8_t { none, update, login };

/// Copies `text` into a fixed field, as the shared models keep it.
///
/// @param[out] out field to fill
/// @param capacity bytes in `out`, including the terminator
/// @param text text to copy
void copy_field(char* out, std::size_t capacity, std::string_view text) {
    std::snprintf(out, capacity, "%.*s", static_cast<int>(text.size()), text.data());
}

/// Adds each line of `text` to a list. A line ends at a newline, or at the
/// two characters "\\n" the shared texts use for one.
///
/// @param text the lines
/// @param[in,out] rows receives their rows
void append_lines(std::string_view text, std::vector<std::string>& rows) {
    constexpr std::string_view written_break = "\\n";
    while (!text.empty()) {
        const std::size_t newline = text.find('\n');
        const std::size_t written = text.find(written_break);
        const std::size_t end = std::min(newline, written);
        append_list_rows(text.substr(0, end), rows);
        if (end == std::string_view::npos)
            return;
        text.remove_prefix(end + (end == written ? written_break.size() : 1));
    }
}

/// Makes the rows of a list from its lines.
///
/// @param lines the lines, one row each
/// @return the rows
std::vector<shown::DialogueRow> rows_of(const std::vector<std::string>& lines) {
    std::vector<shown::DialogueRow> rows;
    for (const std::string& line : lines)
        rows.push_back({line});
    return rows;
}

} // namespace

void append_list_rows(std::string_view text, std::vector<std::string>& rows) {
    constexpr std::string_view break_marks = " \\/.";
    constexpr const char* indent = "  ";
    bool first = true;
    while (!text.empty()) {
        std::size_t taken = text.size();
        if (taken > kListRowCharacters) {
            taken = text.substr(0, kListRowCharacters).find_last_of(break_marks);
            if (taken == std::string_view::npos || taken == 0)
                taken = kListRowCharacters - 1;
        }
        rows.push_back((first ? "" : indent) + std::string(text.substr(0, taken)));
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

    std::vector<std::string> status_lines{};
    std::vector<shown::DialogueRow> update_rows{}, server_rows{}, status_rows{};
    uint32_t status_revision{};
    std::vector<shown::DialogueList> lists{};

    std::vector<uint16_t> bar{};
    shown::DialoguePicture picture{};

    [[nodiscard]] bool busy() const { return login.state == screens::LoginState::connecting; }

    /// Shows the update pass as far as it has gone: its lines and its bar.
    void show_pass() {
        std::vector<std::string> lines;
        for (int32_t line = 0; line < pass.lines; ++line)
            append_list_rows(kUpdatePassLines[line], lines);
        update_rows = rows_of(lines);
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
        shown::DialogueList checks;
        checks.control = kUpdateList;
        checks.shape = shown::DialogueRows::wrapped;
        checks.rows = update_rows;
        checks.wrap = kWholeRow;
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
        ++status_revision;
        shown::DialogueList servers;
        servers.control = kServerList;
        servers.shape = shown::DialogueRows::lines;
        servers.rows = server_rows;
        servers.selected = 0;
        shown::DialogueList status;
        status.control = kStatusList;
        status.shape = shown::DialogueRows::wrapped;
        status.rows = status_rows;
        status.wrap = kWholeRow;
        status.revision = status_revision;
        status.follows = true;
        lists = {servers, status};
    }

    /// Adds a line to the status list.
    void say(std::string_view line) {
        append_list_rows(line, status_lines);
        show_login_lists();
    }

    /// Shows the login console with its opening lines.
    void show_login() {
        console = Console::login;
        status_lines.clear();
        if (saved_name.empty()) {
            for (const char* line : kFirstVisitPrompt)
                append_list_rows(line, status_lines);
        } else {
            for (const char* line : kReturningPrompt)
                append_list_rows(line, status_lines);
        }
        show_login_lists();
    }

    /// Leaves the War Room, giving up a login on its way.
    void leave() {
        if (busy() && login.service != nullptr)
            screens::login_on_control(&login, screens::LoginControl::cancel_button);
        console = Console::none;
        lists.clear();
        leaving = true;
    }

    /// Greys Okay while the name or the password is empty, or while a login
    /// is on its way.
    ///
    /// @param panel the login console's controls
    /// @return true when Okay changed its face
    bool face_okay(Widget& panel) const {
        Widget* okay = panel::find(panel, "Okay");
        if (console != Console::login || okay == nullptr)
            return false;
        const bool ready = !busy() && !panel::typed(panel, kNameEntry).empty() &&
                           !panel::typed(panel, kPasswordEntry).empty();
        const int32_t face = ready ? kReady : kDisabled;
        if (okay->state == face)
            return false;
        okay->state = face;
        return true;
    }

    /// Logs in with the name and password typed, when both are there.
    void log_in(Widget& panel) {
        copy_field(login.name, sizeof login.name, panel::typed(panel, kNameEntry));
        copy_field(login.password, sizeof login.password, panel::typed(panel, kPasswordEntry));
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
    state_->server_rows = {{kMasterServerLabel}};
}

ShellDialogue::~ShellDialogue() = default;

void ShellDialogue::open(
    const BoneyardsService* service, int32_t beta_login_ux, std::string saved_name
) {
    State& s = *state_;
    screens::login_init(&s.login, service, nullptr, nullptr);
    screens::login_set_registration_access(&s.login, beta_login_ux);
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
            append_list_rows(line, s.status_lines);
    }
    // The shared login words a wrong password's line.
    screens::login_set_status(&s.login, text);
    append_lines(s.login.status, s.status_lines);
    s.show_login_lists();
}

void ShellDialogue::login_ended() {
    State& s = *state_;
    screens::login_on_reset(&s.login);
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
    case Console::none:
        break;
    }
    return {};
}

void ShellDialogue::opened(Widget& panel, const oa::AssetStore& /*files*/) {
    State& s = *state_;
    if (s.console != Console::login)
        return;
    if (Widget* name = panel::find(panel, kNameEntry))
        name->edit_text = {static_cast<int32_t>(s.saved_name.size()), s.saved_name};
    // Guest Login is not offered: the choice is drawn greyed.
    if (Widget* guest = panel::find(panel, "GuestLogin"); guest && !screens::kGuestsOffered)
        guest->state = kDisabled;
    s.face_okay(panel);
}

bool ShellDialogue::refresh(Widget& panel, const oa::AssetStore& /*files*/) {
    return state_->face_okay(panel);
}

void ShellDialogue::press(Widget& panel, std::string_view control) {
    State& s = *state_;
    if (s.console != Console::login)
        return;
    if (control == "Okay")
        s.log_in(panel);
    else if (control == "Cancel")
        s.leave();
    else if (control == "Register")
        screens::login_on_control(&s.login, screens::LoginControl::register_button);
}

void ShellDialogue::dismiss() {
    if (state_->console != Console::none)
        state_->leave();
}

shown::DialogueNotice ShellDialogue::take_notice() {
    return {};
}

void ShellDialogue::agree() {
}

std::size_t ShellDialogue::text_limit(std::string_view control) const {
    return control == kNameEntry || control == kPasswordEntry
               ? static_cast<std::size_t>(kPlayerNameCharacters)
               : 0;
}

bool ShellDialogue::masked(std::string_view control) const {
    return control == kPasswordEntry;
}

std::span<const shown::DialoguePicture> ShellDialogue::pictures() const {
    if (state_->console != Console::update)
        return {};
    return {&state_->picture, 1};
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
    return screen != kLoginScreen || state_->console == Console::login;
}

bool ShellDialogue::leaves() {
    return std::exchange(state_->leaving, false);
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_shell
