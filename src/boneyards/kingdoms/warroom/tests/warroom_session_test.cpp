// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms War Room session and extension hooks: verifies the Kingdoms Rover
// profile (port 9120, HousesManager), replay login and dossier delivery through
// per-frame pumping, entry without a sector map, clean
// logout recorded by the replay on leave (at both logged_in and
// dossier_loaded), shutdown drain, shell option peeking, the server's port, a
// bad option refused at start, and a client that cannot start refusing the
// entry with its reason. The update console comes first and the login console
// after it; Okay logs in with what was typed, a refused password is told and
// can be tried again, and the login's name and BetaLoginUX are kept in the
// player's folder.
#include "oa/app/shell/web_address.hpp"
#include "oa/app/shell/web_address_opener.hpp"
#include "oa/boneyards/kingdoms_launch.hpp"
#include "oa/kingdoms/netgame/launch.hpp"
#include "oa/boneyards/kingdoms_warroom.hpp"

#include "oa/boneyards/network_link.hpp"
#include "oa/boneyards/rover_calls.hpp"
#include "oa/boneyards/rover_replay.hpp"
#include "oa/boneyards/rover_session.hpp"
#include "oa/formats/gui.hpp"
#include "oa/formats/png.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/rover/profile.hpp"
#include "oa/test/check.hpp"
#include "oa/test/quiet_game_services.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/settings/profile.hpp"
#include "oa/kingdoms/core/game.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace {

using oa::boneyards::LoginRequest;
using oa::boneyards::ReplayRequest;
using oa::boneyards::ReplaySent;
using oa::boneyards::ServiceResult;
using oa::boneyards::SessionLevel;
using oa::boneyards::kingdoms_warroom::SessionConfig;
using oa::boneyards::kingdoms_warroom::WarRoomSession;
using oa::boneyards::kingdoms_warroom::fill_kingdoms_extension;
using oa::boneyards::kingdoms_warroom::fill_shell_extension;

/// The services of every session here but those a check gives its own.
oa::test::QuietGameServices plain_services{};

constexpr const char* kEntryReplay = OA_KINGDOMS_WARROOM_TEST_DATA "/kingdoms_warroom_entry.replay";
constexpr const char* kMoviesReplay =
    OA_KINGDOMS_WARROOM_TEST_DATA "/kingdoms_crusades_movies.replay";
constexpr const char* kRefusedReplay =
    OA_KINGDOMS_WARROOM_TEST_DATA "/kingdoms_warroom_refused.replay";
constexpr const char* kTerritoryReplay =
    OA_KINGDOMS_WARROOM_TEST_DATA "/kingdoms_crusades_territory.replay";

struct CaptureStdout {
    std::ostringstream buffer;
    std::streambuf* previous{};

    CaptureStdout() : previous(std::cout.rdbuf(buffer.rdbuf())) {}

    ~CaptureStdout() { std::cout.rdbuf(previous); }
};

/// The login console's controls with a name and a password typed.
oa::formats::gui::Widget typed_login(const char* name, const char* password) {
    oa::formats::gui::Widget root;
    const std::pair<const char*, const char*> entries[] = {
        {"Username", name}, {"Password", password}
    };
    for (const auto& [control, text] : entries) {
        auto& entry = root.children.emplace_back();
        entry.name.text = control;
        entry.kind = oa::formats::gui::Kind::edit_box;
        entry.edit_text = {static_cast<int32_t>(std::strlen(text)), text};
    }
    for (const char* control : {"Okay", "Cancel", "Register"}) {
        auto& button = root.children.emplace_back();
        button.name.text = control;
        button.kind = oa::formats::gui::Kind::button;
        button.state = 2;
    }
    return root;
}

/// Plays the update pass until the login console shows.
void reach_login(WarRoomSession& session, uint32_t now = 0) {
    for (int frame = 0; frame < 60 && session.dialogue().screen() != "byloginconsole"; ++frame) {
        OA_CHECK(session.dialogue().screen() == "byupdateconsole");
        session.pump(now);
    }
    OA_CHECK(session.dialogue().screen() == "byloginconsole");
}

/// Logs in as the player does: the update pass, then Okay with a name and a password.
void login_via_console(
    WarRoomSession& session, uint32_t now = 0, std::string_view server = "CorePrime (Alpha)"
) {
    reach_login(session, now);
    auto panel = typed_login("oa_check", "secret");
    oa::boneyards::ReplayLogin asked{};
    session.dialogue().press(panel, "Okay");
    OA_CHECK(oa::boneyards::rover_replay_login(&asked));
    OA_CHECK(std::string_view(asked.name) == "oa_check");
    OA_CHECK(std::string_view(asked.password) == "secret");
    OA_CHECK(std::string_view(asked.server) == server);
    // The answer comes later, so the console stays.
    OA_CHECK(session.dialogue().screen() == "byloginconsole");
}

/// The words of the login console's status list.
std::vector<std::string> login_rows(WarRoomSession& session) {
    std::vector<std::string> rows;
    for (const auto& list : session.dialogue().lists())
        if (list.control == "Status")
            for (const auto& row : list.rows)
                rows.push_back(row.text);
    return rows;
}

/// Tells whether the login console's status list holds a row.
bool login_says(WarRoomSession& session, const std::string& row) {
    const auto rows = login_rows(session);
    return std::find(rows.begin(), rows.end(), row) != rows.end();
}

/// Pumps until the login console has gone or a refusal has ended the login.
void await_answer(WarRoomSession& session, const char* last_row) {
    for (int frame = 0; frame < 120; ++frame) {
        if (session.dialogue().screen() != "byloginconsole" || login_says(session, last_row))
            return;
        session.pump(0);
    }
    OA_CHECK(false);
}

void check_session_replay_lifecycle() {
    WarRoomSession session;
    SessionConfig config{.services = &plain_services};
    config.replay_file = kEntryReplay;
    OA_CHECK(session.configure(config));

    // Login before open is refused cleanly.
    const LoginRequest early{"oa_check", "", false, nullptr};
    OA_CHECK(session.login(early) == ServiceResult::not_connected);

    CaptureStdout captured;
    std::string error;
    OA_CHECK(session.open(&error));
    OA_CHECK(error.empty());
    login_via_console(session);
    OA_CHECK(session.status().open);
    OA_CHECK(session.status().replay_installed);
    OA_CHECK(!session.profiles().edit());
    OA_CHECK(oa::rover::active_profile().default_yard_port == 9120);
    OA_CHECK(std::strcmp(oa::rover::active_profile().houses_service_name, "HousesManager") == 0);
    OA_CHECK(
        captured.buffer.str().find(
            "War Room: session opened (port 9120, service HousesManager)."
        ) != std::string::npos
    );
    // Dossier line must not appear before dossier_loaded.
    OA_CHECK(captured.buffer.str().find("dossier loaded") == std::string::npos);

    // Opening while already open is idempotent.
    OA_CHECK(session.open(&error));

    bool seen_logging_in = false;
    for (int frame = 0; frame < 6 && session.status().record.level != SessionLevel::dossier_loaded;
         ++frame) {
        session.pump(0);
        // Profiles open once the dossier has come. One asked for sooner would
        // take the answer the login waits for.
        const bool loaded = session.status().record.level == SessionLevel::dossier_loaded;
        OA_CHECK(session.profiles().edit() == loaded && session.profiles().view(7) == loaded);
        seen_logging_in |= session.status().record.level == SessionLevel::logged_in;
        session.profiles().dismiss();
        session.profiles().dismiss();
    }
    OA_CHECK(seen_logging_in);
    OA_CHECK(session.status().record.level == SessionLevel::dossier_loaded);
    OA_CHECK(session.status().record.user_id == 1);
    OA_CHECK(std::strcmp(session.status().record.user_name, "oa_check") == 0);
    OA_CHECK(session.status().record.allegiance == 'A');
    OA_CHECK(session.status().last_status == "Verifying Clearance");
    OA_CHECK(captured.buffer.str().find("War Room: logged in (user 1).") != std::string::npos);
    OA_CHECK(
        captured.buffer.str().find("War Room: dossier loaded for oa_check (user 1).") !=
        std::string::npos
    );

    // Leaving closes the player's own profile.
    OA_CHECK(session.profiles().edit());
    OA_CHECK(session.profiles().screen() == "byprofileeditdialogue");
    OA_CHECK(session.console().screen() == "bywarconsole");
    OA_CHECK(session.dialogue().screen() == "byprofileeditdialogue");

    session.leave();
    OA_CHECK(!session.status().open);
    OA_CHECK(session.status().closing);
    OA_CHECK(session.status().logout_requested);
    OA_CHECK(session.dialogue().screen().empty() && !session.profiles().view(1));
    // Login while closing (service bound, session not open) is refused cleanly.
    OA_CHECK(session.login(early) == ServiceResult::not_connected);

    // Replay recorded the logout request immediately when leave() called close().
    bool saw_logout = false;
    ReplaySent sent{};
    for (std::size_t index = 0; oa::boneyards::rover_replay_sent(index, &sent); ++index) {
        if (sent.request == ReplayRequest::logout && sent.target_user_id == 1)
            saw_logout = true;
    }
    OA_CHECK(saw_logout);

    // Pumping completes the replay's logout callback and drops Rover to offline.
    for (int frame = 0; frame < 4 && session.status().closing; ++frame)
        session.pump(0);
    OA_CHECK(!session.status().closing);
    OA_CHECK(session.status().logout_confirmed);
    OA_CHECK(session.status().record.level == SessionLevel::offline);
    OA_CHECK(!oa::boneyards::rover_module_state()->bound);
    OA_CHECK(
        captured.buffer.str().find("War Room: session closed (logout received for user 1).") !=
        std::string::npos
    );

    session.shutdown();
    OA_CHECK(!session.status().replay_installed);
    OA_CHECK(oa::boneyards::rover_replay_sent_count() == 0);
    OA_CHECK(oa::boneyards::rover_session()->events.user == nullptr);
}

/// Counts the times `text` was printed.
int printed(const CaptureStdout& captured, const std::string& text) {
    const std::string all = captured.buffer.str();
    int count = 0;
    for (auto at = all.find(text); at != std::string::npos; at = all.find(text, at + text.size()))
        ++count;
    return count;
}

/// A second login on one session is told again, and a session that goes away closes itself.
void check_second_login_and_destruction() {
    CaptureStdout captured;
    {
        WarRoomSession session;
        SessionConfig config{.services = &plain_services};
        config.replay_file = kEntryReplay;
        OA_CHECK(session.configure(config));
        OA_CHECK(session.open());
        login_via_console(session);
        for (int frame = 0; frame < 6; ++frame)
            session.pump(0);
        OA_CHECK(printed(captured, "War Room: logged in (user 1).\n") == 1);
        OA_CHECK(printed(captured, "War Room: dossier loaded for oa_check (user 1).\n") == 1);
        const LoginRequest again{"oa_check", "", false, nullptr};
        OA_CHECK(session.login(again) == ServiceResult::pending);
        for (int frame = 0; frame < 6; ++frame)
            session.pump(0);
        OA_CHECK(printed(captured, "War Room: logged in (user 1).\n") == 2);
        OA_CHECK(printed(captured, "War Room: dossier loaded for oa_check (user 1).\n") == 2);

        // Entering again straight after leaving finishes the first session and opens a new one.
        session.leave();
        OA_CHECK(session.status().closing);
        OA_CHECK(session.open());
        OA_CHECK(
            printed(captured, "War Room: session closed (logout received for user 1).\n") == 1
        );
        OA_CHECK(session.status().open && !session.status().closing);
        OA_CHECK(!session.status().logout_requested);
    }
    OA_CHECK(!oa::boneyards::rover_module_state()->bound);
    OA_CHECK(oa::boneyards::rover_session()->events.user == nullptr);
    OA_CHECK(printed(captured, "War Room: session closed.\n") == 1);
}

/// Register's page is opened through the opener the running game installed.
void check_registration_page() {
    std::string opened;
    oa::app::install_web_address_opener({&opened, [](void* context, const char* address) {
                                             *static_cast<std::string*>(context) = address;
                                             return true;
                                         }});
    WarRoomSession session;
    SessionConfig config{.services = &plain_services};
    config.replay_file = kEntryReplay;
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    reach_login(session);
    auto panel = typed_login("", "");
    session.dialogue().press(panel, "Register");
    // A Steam Deck in Game Mode has no browser and gets the console without Okay's page.
    const bool browser = oa::app::web_address_available();
    OA_CHECK(session.dialogue().screen() == (browser ? "oa_by_register" : "oa_by_register_deck"));
    // The War Room's front dialogue passes the panel on.
    OA_CHECK(!session.dialogue().layout().empty());
    OA_CHECK(session.dialogue().pictures().size() == 1);
    OA_CHECK(opened.empty());
    session.dialogue().press(panel, "Okay");
    OA_CHECK(opened == (browser ? "https://register.coreprime.net" : ""));
    session.dialogue().press(panel, "Cancel");
    OA_CHECK(session.dialogue().screen() == "byloginconsole");
    OA_CHECK(session.dialogue().layout().empty());
    session.shutdown();
    oa::app::install_web_address_opener({});
}

/// The update console opens with the War Room and plays its pass under the
/// session's frames; the login console follows, and Cancel there leaves.
void check_consoles_in_front() {
    WarRoomSession session;
    SessionConfig config{.services = &plain_services};
    config.replay_file = kEntryReplay;
    OA_CHECK(session.configure(config));
    OA_CHECK(session.dialogue().screen().empty());
    OA_CHECK(session.open());
    OA_CHECK(session.dialogue().screen() == "byupdateconsole");
    OA_CHECK(session.dialogue().pictures().size() == 1);
    OA_CHECK(session.dialogue().lists().size() == 1);
    reach_login(session);
    const auto lists = session.dialogue().lists();
    OA_CHECK(lists.size() == 2 && lists[0].control == "ServerList");
    OA_CHECK(lists[0].rows.size() == 1 && lists[0].rows[0].text == "CorePrime (Alpha)");
    OA_CHECK(session.dialogue().masked("Password") && !session.dialogue().masked("Username"));
    // Nothing logs in until Okay, however long the console waits.
    for (int frame = 0; frame < 30; ++frame)
        session.pump(0);
    OA_CHECK(session.status().record.level < SessionLevel::logged_in);
    oa::boneyards::ReplayLogin asked{};
    OA_CHECK(!oa::boneyards::rover_replay_login(&asked));
    OA_CHECK(!session.dialogue().leaves());
    auto panel = typed_login("", "");
    session.dialogue().press(panel, "Cancel");
    OA_CHECK(session.dialogue().leaves());
    OA_CHECK(session.dialogue().screen() != "byloginconsole");
    session.shutdown();

    // Leaving the War Room from the login console closes it.
    WarRoomSession left;
    OA_CHECK(left.configure(config));
    OA_CHECK(left.open());
    reach_login(left);
    left.leave();
    OA_CHECK(left.dialogue().screen() != "byloginconsole" && login_rows(left).empty());
    left.shutdown();
}

/// A refused password keeps the login console with the original's lines and
/// the server's reason, and a second Okay logs in.
void check_refused_login() {
    WarRoomSession session;
    SessionConfig config{.services = &plain_services};
    config.replay_file = kRefusedReplay;
    OA_CHECK(session.configure(config));
    CaptureStdout captured;
    OA_CHECK(session.open());
    login_via_console(session);
    await_answer(session, "  coreprime.net/forgot");
    OA_CHECK(session.dialogue().screen() == "byloginconsole");
    OA_CHECK(session.status().record.level < SessionLevel::logged_in);
    for (const char* row :
         {"Searching for a Server",
          "Server System Found...",
          "Requesting Permission",
          "PERMISSION DENIED",
          "If you are a registered user,",
          "The password you provided was",
          "  coreprime.net/forgot"})
        OA_CHECK(login_says(session, row));
    OA_CHECK(!login_says(session, "Permission Granted"));
    auto panel = typed_login("oa_check", "secret");
    session.dialogue().press(panel, "Okay");
    await_answer(session, "Permission Granted");
    for (int frame = 0; frame < 60 && session.dialogue().screen() == "byloginconsole"; ++frame)
        session.pump(0);
    OA_CHECK(session.dialogue().screen() == "bywarconsole");
    OA_CHECK(session.status().record.level == SessionLevel::dossier_loaded);
    session.shutdown();
}

/// The dossier's name and BetaLoginUX are kept in the player's folder, and
/// the next login console fills the name in.
void check_login_preferences() {
    namespace fs = std::filesystem;
    namespace preferences = oa::platform::preferences;
    const fs::path scratch = oa::test::make_scratch_directory("oa-kingdoms-warroom-keeps-test");
    const fs::path file = scratch / oa::boneyards::kingdoms_warroom::kBoneyardsSettingsFile;
    preferences::save(file, {{"another.key", "kept"}});
    // A Beta Tester's login.
    const fs::path beta = scratch / "beta.replay";
    {
        std::ofstream out(beta, std::ios::binary | std::ios::trunc);
        out << "delay 1\n"
               "progress 4 0 0 0\n"
               "progress 7 0 0 0\n"
               "progress 8 0 1 0\n"
               "delay 1\n"
               "dossier USER_STATUS int 5\n"
               "dossier LOGINNAME string oa_check\n"
               "dossier ALLEGIANCE string A\n";
    }
    const oa::AssetStore files(scratch);
    CaptureStdout captured;
    const auto visit = [&](const fs::path& replay, bool log_in) {
        WarRoomSession session;
        SessionConfig config{.services = &plain_services};
        config.replay_file = oa::platform::path_to_utf8(replay);
        config.player_folder = oa::platform::path_to_utf8(scratch);
        OA_CHECK(session.configure(config));
        OA_CHECK(session.open());
        reach_login(session);
        auto shown = typed_login("", "");
        session.dialogue().opened(shown, files);
        const std::string name = shown.children[0].edit_text.text;
        // A remembered login opens with the prompt for one.
        const auto rows = login_rows(session);
        OA_CHECK(
            rows.size() > 1 &&
            rows[1] == (name.empty() ? "If this is your first time" : "Enter your username and")
        );
        if (log_in) {
            auto panel = typed_login("oa_check", "secret");
            session.dialogue().press(panel, "Okay");
            for (int frame = 0; frame < 60 && session.dialogue().screen() == "byloginconsole";
                 ++frame)
                session.pump(0);
            OA_CHECK(session.status().record.level == SessionLevel::dossier_loaded);
        }
        session.shutdown();
        return name;
    };
    const std::string beta_key = "open-annihilation.kingdoms.boneyards.BetaLoginUX";
    const std::string name_key = "open-annihilation.kingdoms.boneyards.Username";
    OA_CHECK(visit(kEntryReplay, true).empty());
    auto stored = preferences::load(file);
    OA_CHECK(stored[beta_key] == "0" && stored[name_key] == "oa_check");
    OA_CHECK(stored["another.key"] == "kept");
    OA_CHECK(visit(beta, true) == "oa_check");
    stored = preferences::load(file);
    OA_CHECK(stored[beta_key] == "1" && stored[name_key] == "oa_check");
    OA_CHECK(visit(kEntryReplay, false) == "oa_check");
    OA_CHECK(preferences::load(file)[beta_key] == "1");
    std::error_code ignored;
    fs::remove_all(scratch, ignored);
}

void check_leave_at_logged_in_and_shutdown_drain() {
    WarRoomSession session;
    SessionConfig config{.services = &plain_services};
    config.replay_file = kEntryReplay;
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    login_via_console(session);

    // One pump delivers progress 4, 7, 8 -> SessionLevel::logged_in (before dossier).
    session.pump(0);
    OA_CHECK(session.status().record.level == SessionLevel::logged_in);
    OA_CHECK(login_says(session, "Permission Granted"));

    // Shutdown while open calls leave() at logged_in and drains the logout callback.
    session.shutdown();
    // Leaving closes the login console.
    OA_CHECK(session.dialogue().screen() != "byloginconsole" && login_rows(session).empty());
    OA_CHECK(!session.status().open);
    OA_CHECK(!session.status().closing);
    OA_CHECK(session.status().logout_requested);
    OA_CHECK(session.status().logout_confirmed);
    OA_CHECK(session.status().record.level == SessionLevel::offline);
    OA_CHECK(!oa::boneyards::rover_module_state()->bound);
    OA_CHECK(!session.status().replay_installed);
    OA_CHECK(oa::boneyards::rover_replay_sent_count() == 0);
    OA_CHECK(oa::boneyards::rover_session()->events.user == nullptr);
}

/// A house answer that comes in the same pump as the logout's answer, before it, is dropped.
///
/// The replay hands over the logout ahead of every record, so the answer is raised by hand.
void check_house_answer_dropped_at_logout() {
    WarRoomSession session;
    SessionConfig config{.services = &plain_services};
    config.replay_file = kEntryReplay;
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    login_via_console(session);
    for (int frame = 0; frame < 5; ++frame)
        session.pump(0);
    OA_CHECK(session.status().record.level == SessionLevel::dossier_loaded);
    OA_CHECK(session.dialogue().take_notice().text.empty());

    // Told on any screen: the house's texts were not taken.
    const auto raise_answer = [] {
        const oa::boneyards::ServiceAnswer refused{"house_info_set_conf", {{"result", "1"}}};
        const auto& events = oa::boneyards::rover_session()->events;
        events.house_answer(events.user, &refused);
    };
    raise_answer();
    session.pump(0);
    OA_CHECK(!session.dialogue().take_notice().text.empty());

    session.leave();
    OA_CHECK(session.status().closing);
    raise_answer();
    session.pump(0);
    OA_CHECK(session.status().logout_confirmed && !session.status().closing);
    OA_CHECK(session.dialogue().take_notice().text.empty());
    session.shutdown();
}

void check_no_sector_and_non_logout_records() {
    namespace fs = std::filesystem;
    const fs::path scratch = oa::test::make_scratch_directory("oa-kingdoms-warroom-sector-test");
    const fs::path replay = scratch / "darien_area.replay";
    {
        std::ofstream out(replay, std::ios::binary | std::ios::trunc);
        out << "delay 1\n"
               "progress 4 0 0 0\n"
               "progress 7 0 0 0\n"
               "progress 8 0 7 0\n"
               "delay 1\n"
               "dossier USER_STATUS int 1\n"
               "dossier LOGINNAME string darien_user\n"
               "dossier ALLEGIANCE string A\n"
               "area_name darien\n"
               "area 1 1 Halls\nroom 1 11 1 1 0 Great Hall\nentered 1 11 0\n";
    }

    WarRoomSession session;
    SessionConfig config{.services = &plain_services};
    config.replay_file = oa::platform::path_to_utf8(replay);
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    login_via_console(session);

    // The dossier ends the login at once: Kingdoms has no sector maps, and asks the
    // service for none.
    for (int frame = 0; frame < 5; ++frame)
        session.pump(0);
    OA_CHECK(session.status().record.level == SessionLevel::dossier_loaded);
    OA_CHECK(session.status().record.user_id == 7);
    OA_CHECK(!oa::boneyards::rover_session_sector_fetch_pending());
    oa::boneyards::ReplaySent sent{};
    for (std::size_t at = 0; oa::boneyards::rover_replay_sent(at, &sent); ++at)
        OA_CHECK(std::string(sent.text).find("get_sector") == std::string::npos);
    OA_CHECK(oa::boneyards::rover_replay_sent_count() >= 1);

    // Leaving sends logout for user 7 alongside the earlier non-logout record.
    session.shutdown();
    OA_CHECK(session.status().logout_confirmed);
    OA_CHECK(session.status().record.level == SessionLevel::offline);
    std::error_code ignored;
    fs::remove_all(scratch, ignored);
}

/// A replay or a server that cannot be used is refused when the options are read.
void check_bad_options_refused() {
    WarRoomSession session;
    SessionConfig config{.services = &plain_services};
    config.replay_file = OA_KINGDOMS_WARROOM_TEST_DATA "/no_such_file.replay";
    std::string error;
    OA_CHECK(!session.configure(config, &error));
    OA_CHECK(error.find("--boneyards-replay: ") == 0);
    OA_CHECK(error.size() > std::strlen("--boneyards-replay: "));
    OA_CHECK(!session.status().replay_installed);
    OA_CHECK(!session.configure(config));

    SessionConfig server{};
    server.server_list = ":9120";
    error.clear();
    OA_CHECK(!session.configure(server, &error));
    OA_CHECK(error == "--boneyards-server: neither a server list nor a host name: :9120");
    OA_CHECK(!session.configure(server));

    server.server_list = "127.0.0.1:9110";
    error.clear();
    OA_CHECK(!session.configure(server, &error));
    OA_CHECK(
        error == "--boneyards-server: Rover dials the yard master on port 9120 only: 127.0.0.1:9110"
    );
}

/// Kingdoms' own port is accepted, and the session then reads a list holding that host.
void check_server_port() {
    WarRoomSession session;
    SessionConfig config{.services = &plain_services};
    config.server_list = "127.0.0.1:9120";
    config.replay_file = kEntryReplay;
    std::string error;
    OA_CHECK(session.configure(config, &error));
    OA_CHECK(error.empty());
    // The file is only read here. Nothing stands in for Rover until the War Room opens.
    OA_CHECK(!session.status().replay_installed);
    CaptureStdout captured;
    OA_CHECK(session.open(&error));
    OA_CHECK(session.status().open);
    OA_CHECK(oa::boneyards::rover_session_uses_host_list());
    session.shutdown();
    OA_CHECK(!session.status().open);

    // Without a server the next configuration reads the saved list again.
    config.server_list.clear();
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    OA_CHECK(!oa::boneyards::rover_session_uses_host_list());
    session.shutdown();
}

const RoverInterface* g_real_table = nullptr;
RoverInterface g_failing_table{};
int g_deactivates = 0;
int g_detaches = 0;

void ROVER_CALL count_deactivate() {
    ++g_deactivates;
    g_real_table->deactivate();
}

void ROVER_CALL count_detach() {
    ++g_detaches;
    g_real_table->detach();
}

bool ROVER_CALL refuse_step() {
    return false;
}

void ROVER_CALL give_failing_table(const RoverInterface** table) {
    *table = &g_failing_table;
}

/// Gives Rover's own table with one step failing, as a machine out of sockets or threads would.
void use_failing_client(bool attach_fails) {
    rover_get_interface(&g_real_table);
    g_failing_table = *g_real_table;
    if (attach_fails)
        g_failing_table.attach = refuse_step;
    else
        g_failing_table.activate = refuse_step;
    g_failing_table.deactivate = count_deactivate;
    g_failing_table.detach = count_detach;
    g_deactivates = 0;
    g_detaches = 0;
    oa::boneyards::rover_module_set_source(give_failing_table);
}

/// The War Room's hooks on the shell's table.
oa::app::ShellExtension shell_hooks() {
    oa::app::ShellExtension shell{};
    oa_extension_init_kingdoms_warroom_shell(&shell);
    return shell;
}

/// Begins a run of Kingdoms for the War Room.
void begin_run(oa::kingdoms::app::RunPaths paths) {
    oa::app::ShellSession run{&oa::platform::kingdoms(), &paths};
    const auto shell = shell_hooks();
    shell.startup(shell.context, &run);
}

/// Ends a run of Kingdoms for the War Room.
void end_run() {
    oa::app::ShellSession run{&oa::platform::kingdoms(), nullptr};
    const auto shell = shell_hooks();
    shell.shutdown(shell.context, &run);
}

/// A client that cannot start refuses the entry with a reason, and a later press can open it.
void check_failed_client_refuses_entry() {
    oa::kingdoms::app::Extension table{};
    oa_extension_init_kingdoms_warroom(&table);
    const auto& war_room = *table.war_room;
    begin_run(oa::kingdoms::app::RunPaths{});
    const auto& status = WarRoomSession::instance().status();
    using oa::kingdoms::app::OnlineEntry;

    const char* reason = nullptr;
    oa::boneyards::rover_module_set_source(nullptr);
    OA_CHECK(war_room.enter(war_room.context, &reason) == OnlineEntry::refused);
    OA_CHECK(std::strcmp(reason, "The War Room could not be loaded.") == 0);
    OA_CHECK(!status.open);

    use_failing_client(true);
    OA_CHECK(war_room.enter(war_room.context, &reason) == OnlineEntry::refused);
    OA_CHECK(
        std::strcmp(
            reason, "The War Room could not be attached. Close other programs and try again."
        ) == 0
    );
    OA_CHECK(!status.open && !oa::boneyards::rover_module_state()->bound);

    use_failing_client(false);
    OA_CHECK(war_room.enter(war_room.context, &reason) == OnlineEntry::refused);
    OA_CHECK(
        std::strcmp(
            reason, "The War Room could not be started. Close other programs and try again."
        ) == 0
    );
    OA_CHECK(!status.open && !oa::boneyards::rover_module_state()->bound);
    OA_CHECK(g_deactivates == 1 && g_detaches == 1);

    // The game goes on: frames, leaving and shutting down touch nothing.
    war_room.pump(war_room.context, 40);
    war_room.leave(war_room.context);
    OA_CHECK(!status.closing);

    oa::boneyards::rover_module_set_source(rover_get_interface);
    reason = nullptr;
    CaptureStdout captured;
    OA_CHECK(war_room.enter(war_room.context, &reason) == OnlineEntry::taken);
    OA_CHECK(reason == nullptr && status.open);
    war_room.leave(war_room.context);
    // Nobody was logged in, so leaving waits for no answer.
    OA_CHECK(!status.closing && !status.logout_requested);
    OA_CHECK(captured.buffer.str().find("War Room: session closed.\n") != std::string::npos);
    end_run();
}

/// The entry's network check is the one Enter Boneyards asks.
void check_network_hook() {
    using oa::boneyards::NetworkInterface;
    oa::kingdoms::app::Extension table{};
    oa_extension_init_kingdoms_warroom(&table);
    const auto& war_room = *table.war_room;
    static NetworkInterface only{};
    const auto list = [](void*, NetworkInterface* out, std::size_t) -> std::size_t {
        out[0] = only;
        return 1;
    };
    only = {.up = true, .loopback = true};
    oa::boneyards::rover_session_set_network_interfaces(list, nullptr);
    OA_CHECK(!war_room.network_available(war_room.context));
    only = {.up = true, .loopback = false};
    OA_CHECK(war_room.network_available(war_room.context));
    oa::boneyards::rover_session_set_network_interfaces(nullptr, nullptr);
}

struct FakeCursor {
    const char* value{};
};

const char* fake_next(void* arguments) {
    return static_cast<FakeCursor*>(arguments)->value;
}

const char* fake_following(void* arguments) {
    return static_cast<FakeCursor*>(arguments)->value;
}

void check_extension_hooks() {
    namespace fs = std::filesystem;
    const fs::path scratch = oa::test::make_scratch_directory("oa-kingdoms-warroom-hooks-test");
    const fs::path install_dir = scratch / "install";
    const fs::path player_dir = scratch / "player";
    fs::create_directories(install_dir);
    fs::create_directories(player_dir);
    const std::string install_utf8 = oa::platform::path_to_utf8(install_dir);
    const std::string player_utf8 = oa::platform::path_to_utf8(player_dir);

    oa::app::ShellExtension shell{};
    oa_extension_init_kingdoms_warroom_shell(&shell);
    OA_CHECK(shell.context != nullptr);
    OA_CHECK(shell.take_option != nullptr);
    OA_CHECK(shell.startup != nullptr);
    OA_CHECK(shell.shutdown != nullptr);

    FakeCursor cursor{kEntryReplay};
    oa::app::OptionValues values{&cursor, nullptr, fake_following};
    oa::app::OptionValues no_follow{&cursor, nullptr, nullptr};
    uint32_t effects = 0;
    // Null guards on shell.take_option return false safely.
    OA_CHECK(!shell.take_option(nullptr, "--boneyards-replay", values, effects));
    OA_CHECK(!shell.take_option(shell.context, nullptr, values, effects));
    OA_CHECK(!shell.take_option(shell.context, "--boneyards-replay", no_follow, effects));
    // Peeking returns false so Total Annihilation's handler still consumes the option.
    OA_CHECK(!shell.take_option(shell.context, "--boneyards-replay", values, effects));
    OA_CHECK(effects == 0);

    oa::kingdoms::app::Extension table{};
    oa_extension_init_kingdoms_warroom(&table);
    const auto& war_room = *table.war_room;
    OA_CHECK(war_room.context == &WarRoomSession::instance());
    OA_CHECK(table.honours_option != nullptr);
    OA_CHECK(war_room.network_available != nullptr);
    OA_CHECK(war_room.enter != nullptr);
    OA_CHECK(war_room.pump != nullptr);
    OA_CHECK(
        war_room.dialogue != nullptr &&
        war_room.dialogue(war_room.context) == &WarRoomSession::instance().dialogue()
    );
    OA_CHECK(war_room.leave != nullptr);

    OA_CHECK(table.honours_option(table.context, "--boneyards-replay"));
    OA_CHECK(table.honours_option(table.context, "--boneyards-server"));
    OA_CHECK(!table.honours_option(table.context, "--content"));
    OA_CHECK(!table.honours_option(table.context, nullptr));

    const oa::kingdoms::app::RunPaths paths{
        .install_dir = install_utf8.c_str(),
        .player_folder = player_utf8.c_str(),
        .services = &plain_services
    };
    begin_run(paths);
    const char* reason = nullptr;
    OA_CHECK(war_room.enter(war_room.context, &reason) == oa::kingdoms::app::OnlineEntry::taken);
    OA_CHECK(reason == nullptr);
    OA_CHECK(
        oa::boneyards::rover_session_write_path("check.txt").find(player_utf8) == 0 &&
        oa::boneyards::rover_session_placed_path("install_only.txt").find(install_utf8) == 0
    );

    {
        // The update pass plays, then Okay logs in on the login console.
        auto* front = war_room.dialogue(war_room.context);
        for (int frame = 0; frame < 60; ++frame)
            war_room.pump(war_room.context, static_cast<uint32_t>(frame * 33));
        OA_CHECK(front->screen() == "byloginconsole");
        auto panel = typed_login("oa_check", "secret");
        front->press(panel, "Okay");
    }
    for (int frame = 0; frame < 6; ++frame)
        war_room.pump(war_room.context, static_cast<uint32_t>(2000 + frame * 33));
    OA_CHECK(WarRoomSession::instance().status().record.level == SessionLevel::dossier_loaded);

    war_room.leave(war_room.context);
    for (int frame = 0; frame < 4; ++frame)
        war_room.pump(war_room.context, static_cast<uint32_t>(300 + frame * 33));
    OA_CHECK(WarRoomSession::instance().status().logout_confirmed);
    OA_CHECK(WarRoomSession::instance().status().record.level == SessionLevel::offline);

    end_run();
    OA_CHECK(!WarRoomSession::instance().status().replay_installed);

    // Null tables and null directories are ignored safely.
    fill_kingdoms_extension(nullptr);
    fill_shell_extension(nullptr);
    const oa::kingdoms::app::RunPaths null_paths{nullptr, nullptr};
    begin_run(null_paths);

    // A bad replay ends the start with its reason.
    FakeCursor bad{OA_KINGDOMS_WARROOM_TEST_DATA "/missing.replay"};
    oa::app::OptionValues bad_values{&bad, nullptr, fake_following};
    OA_CHECK(!shell.take_option(shell.context, "--boneyards-replay", bad_values, effects));
    bool threw = false;
    try {
        begin_run(paths);
    } catch (const std::runtime_error& err) {
        threw = std::string(err.what()).find("--boneyards-replay") != std::string::npos;
    }
    OA_CHECK(threw);

    // Reset shell replay option so nothing leaks past this test.
    FakeCursor clear{""};
    oa::app::OptionValues clear_values{&clear, nullptr, fake_following};
    OA_CHECK(!shell.take_option(shell.context, "--boneyards-replay", clear_values, effects));
    OA_CHECK(!shell.take_option(shell.context, "--boneyards-server", clear_values, effects));
    std::error_code ignored;
    fs::remove_all(scratch, ignored);
}

/// A dialogue that has a screen while it is named, and counts what it is told.
struct Spoken final : oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue {
    using Widget = oa::formats::gui::Widget;
    std::string_view name{};
    std::string sentence{};
    int agreed{};

    explicit Spoken(std::string_view shown) : name(shown) {}

    std::string_view screen() const override { return name; }

    void opened(Widget&, const oa::AssetStore&) override {}

    bool refresh(Widget&, const oa::AssetStore&) override { return false; }

    void press(Widget&, std::string_view) override {}

    void dismiss() override { name = {}; }

    oa::kingdoms::ui::screens_multiplayer::DialogueNotice take_notice() override {
        return {std::exchange(sentence, {}), true};
    }

    void agree() override { ++agreed; }

    std::size_t text_limit(std::string_view) const override { return 0; }

    bool masked(std::string_view) const override { return false; }

    std::vector<oa::kingdoms::ui::screens_multiplayer::DialoguePicture> drawn{};

    std::span<const oa::kingdoms::ui::screens_multiplayer::DialoguePicture>
    pictures() const override {
        return drawn;
    }

    oa::kingdoms::ui::screens_multiplayer::DialogueScroll scroll() const override { return {}; }

    void scroll_to(int32_t) override {}

    bool alone{}; ///< has a picture behind it, and no pointer

    oa::kingdoms::ui::screens_multiplayer::DialogueIcon backdrop() const override {
        return {alone ? "Behind.gaf" : "", "", 0};
    }

    bool pointer_hidden() const override { return alone; }
};

/// The dialogue over the others is the one closed and agreed with; both are heard.
void check_front_dialogue() {
    Spoken over("byviewprofiledialogue"), under("bywarconsole");
    oa::boneyards::kingdoms_warroom::FrontDialogue front(over, under);
    under.sentence = "Below.";
    OA_CHECK(front.take_notice().text == "Below." && front.take_notice().text.empty());
    over.sentence = "Above.";
    OA_CHECK(front.take_notice().text == "Above.");
    front.agree();
    OA_CHECK(over.agreed == 1 && under.agreed == 0);
    under.alone = true;
    OA_CHECK(front.backdrop().file.empty() && !front.pointer_hidden());
    front.dismiss();
    OA_CHECK(front.backdrop().file == "Behind.gaf" && front.pointer_hidden());
    OA_CHECK(front.screen() == "bywarconsole");
    front.agree();
    OA_CHECK(over.agreed == 1 && under.agreed == 1);
    // The one that asked hears the answer, though another lies over it since.
    over.name = "byviewprofiledialogue";
    under.sentence = "Below.";
    OA_CHECK(front.take_notice().text == "Below.");
    front.agree();
    OA_CHECK(over.agreed == 1 && under.agreed == 2);
}

/// The pictures of the screens below stay drawn only where that is asked for.
void check_front_pictures() {
    using oa::boneyards::kingdoms_warroom::FrontDialogue;
    Spoken over("byviewprofiledialogue"), under("bymetaconsole");
    over.drawn = {{"HTML_Left", 1, 1, {}}, {"HTML_Right", 1, 1, {}}};
    under.drawn = {{"LargeMap0", 1, 1, {}}};
    const auto shown = [](const FrontDialogue& front) {
        std::string names;
        for (const auto& picture : front.pictures())
            names += std::string(picture.control) + ' ';
        return names;
    };
    FrontDialogue covering(over, under);
    FrontDialogue beside(over, under, FrontDialogue::Pictures::both);
    OA_CHECK(shown(covering) == "HTML_Left HTML_Right ");
    OA_CHECK(shown(beside) == "LargeMap0 HTML_Left HTML_Right ");
    // Asked again, they are the same ones.
    OA_CHECK(shown(beside) == "LargeMap0 HTML_Left HTML_Right ");
    beside.dismiss();
    OA_CHECK(shown(beside) == "LargeMap0 " && shown(covering) == "LargeMap0 ");
}

/// Writes one made-up indexed picture of a territory install.
void write_territory_picture(
    const std::filesystem::path& path,
    const oa::formats::png::Rgb palette[3],
    const std::vector<uint8_t>& pixels
) {
    oa::formats::png::Image image{};
    image.header.width = 6;
    image.header.height = 4;
    image.header.bit_depth = 8;
    image.header.color_type = oa::formats::png::ColorType::palette;
    std::vector<oa::formats::png::Rgb> full_palette(256);
    for (int entry = 0; entry < 3; ++entry)
        full_palette[entry] = palette[entry];
    image.palette = full_palette;
    image.rows = pixels;
    std::vector<uint8_t> bytes;
    OA_CHECK(oa::formats::png::write(image, &bytes));
    std::ofstream out(path, std::ios::binary);
    out.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
}

/// Makes a two-territory install in a scratch folder and returns its path.
std::filesystem::path make_territory_install() {
    const std::filesystem::path folder = oa::test::make_scratch_directory("oa-warroom-territory");
    const std::filesystem::path metagame = folder / "Boneyards" / "Metagame";
    std::filesystem::create_directories(metagame);
    {
        std::ofstream def(metagame / "Darien.def", std::ios::binary);
        def << "{[DarienMap<S:command=world_attribs><S:name=Darien><I:height=4><I:width=6>"
               "<I:parcels=2><I:borders=1>]}"
               "{[DarienMap<S:command=parcel><S:name=Left Land><I:chatareaid=8199>"
               "<S:description=Left briefing.><I:xfireanchor=0><I:yfireanchor=0>"
               "<S:nativerace=Aramon><S:terrain=Coastal>]}"
               "{[DarienMap<S:command=parcel><S:name=Right Land><I:chatareaid=8200>"
               "<S:description=Right briefing.><I:xfireanchor=5><I:yfireanchor=3>"
               "<S:nativerace=Taros><S:terrain=Forest>]}";
    }
    // Borders: yellow, magenta interior, black border column at x=2.
    const oa::formats::png::Rgb borders_palette[3] = {{255, 204, 0}, {255, 0, 255}, {0, 0, 0}};
    std::vector<uint8_t> borders(24, 1);
    for (int y = 0; y < 4; ++y)
        borders[y * 6 + 2] = 2;
    write_territory_picture(metagame / "Borders.png", borders_palette, borders);
    const oa::formats::png::Rgb side_palette[3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}};
    write_territory_picture(
        metagame / "ContestedMap.png", side_palette, std::vector<uint8_t>(24, 0)
    );
    write_territory_picture(metagame / "HonorMap.png", side_palette, std::vector<uint8_t>(24, 1));
    write_territory_picture(metagame / "TerrorMap.png", side_palette, std::vector<uint8_t>(24, 2));
    return folder;
}

/// Runs the session's pump a few frames, enough for the answers due.
void pump_frames(WarRoomSession& session) {
    for (int frame = 0; frame < 8; ++frame)
        session.pump(0);
}

/// The texts of the records sent to the Crusades service, in order.
std::vector<std::string> crusades_records() {
    std::vector<std::string> records;
    ReplaySent sent{};
    for (std::size_t index = 0; oa::boneyards::rover_replay_sent(index, &sent); ++index)
        if (std::strstr(sent.text, "[Crusades<") != nullptr)
            records.emplace_back(sent.text);
    return records;
}

/// The texts of the records that tell the service a battle was left, in order.
std::vector<std::string> battles_left() {
    std::vector<std::string> records;
    ReplaySent sent{};
    for (std::size_t index = 0; oa::boneyards::rover_replay_sent(index, &sent); ++index)
        if (std::strstr(sent.text, "<S:command=left_game>") != nullptr)
            records.emplace_back(sent.text);
    return records;
}

/// Whether a sent record asks for one kind of a territory's information.
bool asks_for(const std::string& record, const char* terr_id, const char* kind) {
    return record.find("command=terr_info_req") != std::string::npos &&
           record.find(std::string("<U:terr_id=") + terr_id + ">") != std::string::npos &&
           record.find(std::string("<S:type=") + kind + ">") != std::string::npos;
}

/// Territory answers over a replay refresh the held map live.
void check_territory_replay() {
    WarRoomSession session;
    SessionConfig config{.services = &plain_services};
    config.install_dir = make_territory_install().string();
    config.replay_file = kTerritoryReplay;
    OA_CHECK(session.configure(config));
    OA_CHECK(session.request_territory(8199, "status") == ServiceResult::not_connected);
    OA_CHECK(session.enter_crusades({}) == ServiceResult::not_connected);
    OA_CHECK(session.open());
    OA_CHECK(session.status().territories_loaded);
    login_via_console(session);
    pump_frames(session);
    OA_CHECK(session.status().record.level == SessionLevel::dossier_loaded);
    OA_CHECK(session.selected_territory() == 0);
    // Opening and logging in ask the Crusades service for nothing.
    OA_CHECK(crusades_records().empty());

    OA_CHECK(session.enter_crusades({8200, "first"}) == ServiceResult::pending);
    OA_CHECK(session.selected_territory() == 1);
    pump_frames(session);
    const auto& map = session.territories().map;
    const auto& territories = map.territories;
    OA_CHECK(territories.size() == 2);
    if (territories.size() != 2)
        return;
    using oa::boneyards::kingdoms_crusades::Owner;
    OA_CHECK(map.entered && map.darien_id == "second");
    OA_CHECK(session.status().crusades_anew);
    OA_CHECK(territories[0].owner == Owner::honor);
    OA_CHECK(territories[1].owner == Owner::contested);
    // Only the contested territory has activity: 'R' is strength 5, side 1.
    OA_CHECK(territories[0].activity_count == 0);
    OA_CHECK(territories[1].activity_count == 5 && territories[1].activity_side == 1);
    OA_CHECK(territories[1].crest.icon == 0x12 && territories[1].crest.secondary == 7);
    OA_CHECK(
        map.event_line ==
        "Right Land is now controlled by Terror. Sir Robin owns top honors in this land."
    );
    OA_CHECK(map.needed.size() == 2);
    const auto& painted = session.territories().painted;
    OA_CHECK(painted.pixels.size() == 24);
    if (painted.pixels.size() == 24) {
        OA_CHECK(painted.pixels[0] == 0x83e0);         // Left Land in Honor's green
        OA_CHECK(painted.pixels[3 * 6 + 5] == 0xfc00); // Right Land still contested red
    }

    // The territory the map opens on has its numbers without a press.
    OA_CHECK(session.selected_territory() == 1);
    OA_CHECK(asks_for(crusades_records().back(), "2008", "status"));
    OA_CHECK(territories[1].games_forming == 2 && territories[1].players_chatting == 7);

    // Selecting a territory asks for its status; a long text arrives whole.
    OA_CHECK(session.select_territory(2) == ServiceResult::failed);
    OA_CHECK(session.select_territory(-1) == ServiceResult::failed);
    OA_CHECK(session.select_territory(0) == ServiceResult::pending);
    pump_frames(session);
    OA_CHECK(asks_for(crusades_records().back(), "2007", "status"));
    OA_CHECK(territories[0].contest_line == "1d 1h 1m Contested");
    OA_CHECK(territories[0].map_type == "Coastal");
    OA_CHECK(territories[0].map_name == std::string(850, 'M'));

    OA_CHECK(session.request_territory(8199, nullptr) == ServiceResult::failed);
    OA_CHECK(session.request_territory(8199, "") == ServiceResult::failed);
    OA_CHECK(session.request_territory(8199, "weather") == ServiceResult::failed);
    for (const char* kind : {"recon", "history", "mapinfo"}) {
        OA_CHECK(session.request_territory(8199, kind) == ServiceResult::pending);
        pump_frames(session);
        OA_CHECK(asks_for(crusades_records().back(), "2007", kind));
    }
    OA_CHECK(territories[0].influence == 9);
    OA_CHECK(territories[0].momentum_line == "Honor has momentum ( 2 / 3 )");
    OA_CHECK(territories[0].past_owner[0] == Owner::honor);
    OA_CHECK(territories[0].past_house[0].name == "House Lern");
    OA_CHECK(territories[0].past_house[0].crest.icon == 77);
    OA_CHECK(territories[0].conquest_count == 4);
    OA_CHECK(territories[0].map_revealed == true);
    OA_CHECK(territories[0].map_name == "Geola");
    OA_CHECK(territories[0].honor_races == "Aramon" && territories[0].terror_races == "Zhon");
    OA_CHECK(territories[0].description == "Left briefing.");

    // Already entered: a further visit asks for the overview at once. The land
    // seen last is Honor's now, so the map opens on the one fought over.
    OA_CHECK(session.enter_crusades({8199, "second"}) == ServiceResult::pending);
    pump_frames(session);
    OA_CHECK(session.selected_territory() == 1);
    OA_CHECK(asks_for(crusades_records().back(), "2008", "overview"));

    // The first confirmation says the leave did not succeed, the second that
    // it did.
    OA_CHECK(session.leave_crusades() == ServiceResult::pending);
    pump_frames(session);
    OA_CHECK(crusades_records().back().find("command=leave_metagame") != std::string::npos);
    OA_CHECK(map.entered);
    OA_CHECK(
        session.status().crusades_notice == "Could not logout of metagame. Please try again later"
    );
    OA_CHECK(session.leave_crusades() == ServiceResult::not_connected);
    OA_CHECK(session.enter_crusades({8199, "second"}) == ServiceResult::pending);
    OA_CHECK(session.status().crusades_notice.empty());
    pump_frames(session);
    OA_CHECK(session.leave_crusades() == ServiceResult::pending);
    pump_frames(session);
    OA_CHECK(!map.entered && session.status().crusades_notice.empty());

    // Coming back, the owners told on the last visit are not shown.
    OA_CHECK(map.owners_known);
    OA_CHECK(session.enter_crusades({8199, "second"}) == ServiceResult::pending);
    OA_CHECK(!map.owners_known);
    // Closing the War Room while in the Crusades asks to leave them too.
    pump_frames(session);
    session.leave();
    OA_CHECK(session.request_territory(8199, "status") == ServiceResult::not_connected);
    OA_CHECK(session.enter_crusades({8199, "second"}) == ServiceResult::not_connected);
    session.pump(0);
    OA_CHECK(crusades_records().back().find("command=leave_metagame") != std::string::npos);
    session.shutdown();
    std::filesystem::remove_all(config.install_dir);
}

/// The map's buttons open a territory's page over it, which the answers fill.
void check_territory_page() {
    const std::filesystem::path install = make_territory_install();
    const std::filesystem::path pages = install / "Boneyards" / "Profile";
    std::filesystem::create_directories(pages);
    std::ofstream(pages / "TAK_reconhistory.htm")
        << "<BODY><$territoryname|none$> <$house1_name|nobody$></BODY>";
    const oa::AssetStore files(install);
    WarRoomSession session;
    SessionConfig config{.services = &plain_services};
    config.install_dir = install.string();
    config.replay_file = kTerritoryReplay;
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    login_via_console(session);
    pump_frames(session);
    oa::formats::gui::Widget panel;
    session.dialogue().press(panel, "Metagame");
    pump_frames(session);
    OA_CHECK(session.dialogue().screen() == "bymetaconsole");
    session.dialogue().opened(panel, files);
    (void)session.dialogue().refresh(panel, files);
    const std::size_t map_pictures = session.dialogue().pictures().size();
    OA_CHECK(map_pictures > 0);

    const std::size_t asked = crusades_records().size();
    const std::string chosen =
        std::to_string(session.territories()
                           .map.territories[static_cast<std::size_t>(session.selected_territory())]
                           .terr_id);
    {
        CaptureStdout capture;
        session.dialogue().press(panel, "Details");
        OA_CHECK(
            capture.buffer.str() ==
            "War Room: page boneyards/Profile/TAK_reconhistory.htm opened for territory " + chosen +
                ".\n"
        );
    }
    OA_CHECK(session.dialogue().screen() == "byviewprofiledialogue");
    session.dialogue().opened(panel, files);
    // The page has its two pictures, and the map keeps its own.
    OA_CHECK(session.dialogue().pictures().size() == map_pictures + 2);
    const auto page = [&] {
        const auto shown = session.dialogue().pictures().back().samples;
        const auto left = session.dialogue().pictures()[map_pictures].samples;
        std::vector<uint16_t> samples(left.begin(), left.end());
        samples.insert(samples.end(), shown.begin(), shown.end());
        return samples;
    };
    const auto before = page();
    pump_frames(session);
    // A contested territory's reconnaissance is asked for too.
    OA_CHECK(crusades_records().size() == asked + 4);
    OA_CHECK(session.dialogue().refresh(panel, files));
    OA_CHECK(page() != before);
    session.dialogue().press(panel, "Okay");
    // The change of hands in the replay left its news over the map.
    OA_CHECK(session.dialogue().screen() == "rc1line");
    oa::formats::gui::Widget news;
    session.dialogue().opened(news, files);
    OA_CHECK(news.width == 300 && news.x == 170);
    session.dialogue().press(news, "DismissHelp");
    OA_CHECK(session.dialogue().screen() == "bymetaconsole");
    OA_CHECK(session.dialogue().pictures().size() == map_pictures);
    session.shutdown();
    std::filesystem::remove_all(install);
}

/// Hosts a battle from the War Room's host dialogue and takes in the answer.
void host_battle(WarRoomSession& session, const char* console = "bywarconsole") {
    auto& dialogue = session.dialogue();
    oa::formats::gui::Widget panel;
    dialogue.press(panel, "BattleAction");
    auto& name = panel.children.emplace_back();
    name.name.text = "GameName";
    name.edit_text.text = "dawn";
    dialogue.press(panel, "Okay");
    OA_CHECK(dialogue.screen() == console);
    pump_frames(session);
    pump_frames(session);
}

/// Hosts a battle the service refuses, and returns what the player is told.
std::string refusal(WarRoomSession& session) {
    host_battle(session);
    return session.dialogue().take_notice().text;
}

/// Each run gets the same accepted battle. Rules that are not plain when it
/// is launched or begins stop its reports. Rules changed while it is played
/// are the next battle's, and a file changed then still stops them.
void check_battle_guard(
    const oa::kingdoms::app::WarRoomHooks& war_room,
    const std::string& install,
    const std::string& player
) {
    namespace app = oa::kingdoms::app;
    namespace games = oa::ui::game_switch;
    enum class Change { none, mod, mutator, developer, enhanced, archive, services };
    enum class When { launch, settings, interval, result };

    struct Files final : oa::test::QuietGameServices {
        bool changed{}; ///< an archive of the game is not its own

        games::GameFileProblem
        entry_files(const std::filesystem::path& folder, bool quiet) override {
            OA_CHECK(!quiet);
            return changed ? games::GameFileProblem{.file = "Ridge.ufo", .folder = folder}
                           : games::GameFileProblem{};
        }
    };

    WarRoomSession& session = WarRoomSession::instance();
    const auto run = [&](Change change, When when, std::string_view reason) {
        const bool refused =
            change == Change::archive || change == Change::services ||
            (change != Change::none && (when == When::launch || when == When::settings));
        Change current = Change::none;
        oa::ui::settings::ProfileSettings settings{};
        settings.current.developer_mode = true;
        Files files;
        files.settings = &settings;
        app::RunPaths paths{install.c_str(), player.c_str()};
        if (change != Change::services)
            paths.services = &files;
        paths.loadout.context = &current;
        paths.loadout.read = [](void* context, bool& mod, uint32_t& mutators) {
            mod = *static_cast<Change*>(context) == Change::mod;
            mutators = *static_cast<Change*>(context) == Change::mutator;
        };
        begin_run(paths);
        const char* error = nullptr;
        OA_CHECK(war_room.enter(war_room.context, &error) == app::OnlineEntry::taken);
        login_via_console(session);
        pump_frames(session);
        const auto apply = [&](When step) {
            if (step == when) {
                current = change;
                files.changed = current == Change::archive;
                settings.current.enhanced_mode = current == Change::enhanced;
                if (current == Change::developer)
                    settings.current.hack_overrides = {{"setup.unit-set", true, {}}};
            }
        };
        apply(When::launch);
        host_battle(session);
        app::WarRoomLaunch launch{};
        const bool accepted = war_room.take_launch(war_room.context, &launch);
        OA_CHECK(accepted == (change == Change::none || when != When::launch));
        if (accepted) {
            app::WarRoomBattleStart start{};
            start.area_id = launch.area_id;
            start.game_id = launch.game_id;
            start.hosting = true;
            start.player_count = 1;
            start.players[0].name = "oa_host";
            start.players[0].dpid = 11;
            apply(When::settings);
            war_room.battle_started(war_room.context, start);
            app::WarRoomLaunchEnd scores{};
            scores.area_id = launch.area_id;
            scores.game_id = launch.game_id;
            scores.seat_count = 1;
            scores.seats[0].occupied = 1;
            scores.seats[0].peak_units = 1;
            scores.seats[0].dpid = 11;
            apply(When::interval);
            war_room.battle_scores(war_room.context, scores);
            // Repair after an earlier refusal cannot revive this battle.
            current = Change::none;
            files.changed = false;
            settings.current.enhanced_mode = false;
            settings.current.hack_overrides.clear();
            apply(When::result);
            scores.link_flags = OA_KINGDOMS_LINK_CLEARED;
            scores.finish_clock = 90;
            war_room.launch_ended(war_room.context, &scores);
        }
        pump_frames(session);
        const auto notice = session.dialogue().take_notice().text;
        if (refused) {
            OA_CHECK(notice.find(reason) != std::string::npos);
            OA_CHECK(battles_left().size() == 1);
        } else {
            OA_CHECK(notice.empty());
            OA_CHECK(battles_left().empty());
        }
        int reports = 0, starts = 0;
        ReplaySent sent{};
        for (std::size_t i = 0; oa::boneyards::rover_replay_sent(i, &sent); ++i) {
            reports += std::strstr(sent.text, "command=score_report>") != nullptr;
            starts += std::strstr(sent.text, "command=game_settings>") != nullptr;
        }
        OA_CHECK(starts == (!refused || when > When::settings));
        OA_CHECK(reports == (!refused ? 2 : when == When::result ? 1 : 0));
        war_room.battle_left(war_room.context);
        pump_frames(session);
        const auto left = battles_left();
        OA_CHECK(
            left.size() == 1 &&
            left.front().find("<U:area_id=b><S:command=left_game><S:game_id=c0ffee0a11b223>") !=
                std::string::npos
        );
        end_run();
    };
    run(Change::none, When::launch, {});
    for (const auto when : {When::launch, When::settings, When::interval, When::result}) {
        run(Change::mod, when, "Switch your mod off");
        run(Change::mutator, when, "Turn the mutators off");
        run(Change::developer, when, "Turn Developer Mode off");
        run(Change::enhanced, when, "Turn Enhanced Mode off");
        run(Change::archive, when, "Ridge.ufo in " + install);
    }
    // A run that names no services has nothing to say what it plays.
    run(Change::services, When::launch, "could not check the game files and rules");
}

/// The launch that answers a battle hosted from the War Room's dialogue is
/// stored for the application until leave ends it.
void check_hosted_battle_is_launched() {
    namespace fs = std::filesystem;
    namespace launch = oa::boneyards::kingdoms_launch;
    const fs::path scratch = oa::test::make_scratch_directory("oa-kingdoms-warroom-launch-test");
    const fs::path replay = scratch / "launch.replay";
    {
        std::ofstream out(replay, std::ios::binary | std::ios::trunc);
        out << "progress 4 0 0 0\nprogress 7 0 0 0\nprogress 8 0 11 0\n\n"
               "delay 2\n"
               "dossier USER_STATUS int 1\n"
               "dossier LOGINNAME string oa_host\n"
               "dossier ALLEGIANCE string A\n\n"
               "delay 2\n"
               "area 1 1 Halls\nroom 1 11 1 1 0 Great Hall\nentered 1 11 0\n"
               "answer host_game {[Rover<S:command=launch_game><U:area_id=b>"
               "<S:game_id=c0ffee0a11b223><S:address=10.66.1.10><S:password=secret>"
               "<S:session=c0ffee0a11b223><I:creator=1><I:result=0><S:overlay_ip=10.66.1.10>"
               "<U:max_units=fa><I:tournament=1><I:lockOptions=1>"
               "<S:key=000102030405060708090a0b0c0d0e0f><U:key_id=1><S:relay=127.0.0.1%69>]}\n";
    }
    const std::string replay_utf8 = oa::platform::path_to_utf8(replay);

    oa::app::ShellExtension shell{};
    oa_extension_init_kingdoms_warroom_shell(&shell);
    uint32_t effects = 0;
    FakeCursor replay_cursor{replay_utf8.c_str()};
    oa::app::OptionValues replay_values{&replay_cursor, fake_next, fake_following};
    OA_CHECK(!shell.take_option(shell.context, "--boneyards-replay", replay_values, effects));
    // No option of the shell's plays a battle without the dialogues.
    OA_CHECK(!shell.take_option(shell.context, "--check-warroom-launch", replay_values, effects));

    oa::kingdoms::app::Extension table{};
    oa_extension_init_kingdoms_warroom(&table);
    const auto& war_room = *table.war_room;
    OA_CHECK(!table.honours_option(table.context, "--check-warroom-launch"));
    OA_CHECK(war_room.session_named(war_room.context));
    const fs::path install_dir = scratch / "install";
    const fs::path player_dir = scratch / "player";
    fs::create_directories(install_dir);
    fs::create_directories(player_dir);
    const std::string install_utf8 = oa::platform::path_to_utf8(install_dir);
    const std::string player_utf8 = oa::platform::path_to_utf8(player_dir);
    const oa::kingdoms::app::RunPaths paths{
        .install_dir = install_utf8.c_str(),
        .player_folder = player_utf8.c_str(),
        .services = &plain_services
    };
    begin_run(paths);

    CaptureStdout captured;
    const char* reason = nullptr;
    OA_CHECK(war_room.enter(war_room.context, &reason) == oa::kingdoms::app::OnlineEntry::taken);
    WarRoomSession& session = WarRoomSession::instance();
    login_via_console(session);
    pump_frames(session);
    OA_CHECK(!launch::launch_pending());
    host_battle(session);
    oa::kingdoms::app::WarRoomLaunch handed{};
    OA_CHECK(war_room.take_launch(war_room.context, &handed));
    OA_CHECK(handed.hosting);
    OA_CHECK(handed.session != nullptr && std::string(handed.session) == "c0ffee0a11b223");
    OA_CHECK(handed.address != nullptr && std::string(handed.address) == "10.66.1.10");
    OA_CHECK(handed.password != nullptr && std::string(handed.password) == "secret");
    OA_CHECK(handed.player_name != nullptr && std::string(handed.player_name) == "oa_host");
    OA_CHECK(handed.has_overlay);
    OA_CHECK(handed.overlay_ip[0] == 10 && handed.overlay_ip[3] == 10);
    OA_CHECK(!launch::launch_pending());
    // The rules the reply names are the network game's until the battle ends.
    const auto& live = *oa::kingdoms::netgame::launch::net_get_online_launch_block();
    OA_CHECK(live.creator == 1 && live.max_units == 250);
    OA_CHECK(live.tournament == 1 && live.lock_options == 1);
    OA_CHECK(live.watching == 2 && live.game_kind == 0);

    // The battle's end alone leaves the player reading its scores. The service hears once
    // that the player has gone, and by the battle's own id and area.
    war_room.launch_ended(war_room.context, nullptr);
    pump_frames(session);
    OA_CHECK(battles_left().empty());
    war_room.battle_left(war_room.context);
    war_room.battle_left(war_room.context);
    pump_frames(session);
    const auto left = battles_left();
    OA_CHECK(left.size() == 1);
    OA_CHECK(
        !left.empty() && left[0] == "{[GameManager<U:area_id=b><S:command=left_game>"
                                    "<S:game_id=c0ffee0a11b223>]}"
    );

    war_room.leave(war_room.context);
    OA_CHECK(live.from_service == 0 && live.max_units == 0);
    OA_CHECK(!launch::launch_pending());
    end_run();

    check_battle_guard(war_room, install_utf8, player_utf8);

    // Reset the shell options so nothing leaks past this test.
    FakeCursor clear{""};
    oa::app::OptionValues clear_values{&clear, fake_next, fake_following};
    OA_CHECK(!shell.take_option(shell.context, "--boneyards-replay", clear_values, effects));
    OA_CHECK(!war_room.session_named(war_room.context));
    std::error_code ignored;
    fs::remove_all(scratch, ignored);
}

/// The gatherings and battles entered and left since the last call, in order.
std::vector<std::string> moves(std::size_t& from) {
    using oa::boneyards::ReplayRequest;
    std::vector<std::string> made;
    oa::boneyards::ReplaySent sent{};
    for (; oa::boneyards::rover_replay_sent(from, &sent); ++from) {
        const std::string text(sent.text);
        if (sent.request == ReplayRequest::enter_room)
            made.push_back("enter " + std::to_string(sent.room_id));
        else if (sent.request == ReplayRequest::leave_room)
            made.push_back("leave " + std::to_string(sent.room_id));
        else if (sent.request == ReplayRequest::leave_battles)
            made.push_back("leave battles " + std::to_string(sent.area_id));
        for (const char* command : {"enter_battles", "host_game"})
            if (text.find(std::string("<S:command=") + command + ">") != text.npos) {
                const auto area = text.find("<U:area_id=");
                OA_CHECK(area != text.npos);
                made.push_back(
                    std::string(command) + ' ' +
                    text.substr(area + 11, text.find('>', area) - area - 11)
                );
            }
    }
    return made;
}

/// The service hears that the player leaves the gathering and its battles for
/// the news, the help, the map of the Crusades and a battle, and which
/// gathering the player comes back to.
void check_gathering_is_left() {
    using Moves = std::vector<std::string>;
    const std::filesystem::path install = make_territory_install();
    const std::filesystem::path replay = install / "gatherings.replay";
    {
        std::ofstream out(replay, std::ios::binary | std::ios::trunc);
        out << "progress 4 0 0 0\nprogress 7 0 0 0\nprogress 8 0 1 0\n"
               "dossier USER_STATUS int 1\ndossier ALLEGIANCE string A\n"
               "area 1 1 Halls\nroom 1 11 1 1 0 Great Hall\nentered 1 11 0\n"
               "area 8199 1 Left Land\nroom 8199 401 1 1 0 Left Hall\nentered 8199 401 0\n"
               "crusades_reply {[Rover<S:command=terr_status>]}\n"
               "crusades_reply {[Rover<S:command=metagame_enter_conf><I:result=0>]}\n"
               "answer host_game {[Rover<S:command=launch_game><U:area_id=b><S:game_id=B-1>"
               "<S:address=127.0.0.1><S:password=oak><S:session=B-1><I:creator=1><I:result=0>"
               "<S:mission=adamantine gate><I:playerlimit=2>]}\n";
    }
    WarRoomSession session;
    SessionConfig config{.services = &plain_services};
    config.install_dir = install.string();
    config.replay_file = oa::platform::path_to_utf8(replay);
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    login_via_console(session);
    std::size_t from = 0;
    pump_frames(session);
    const Moves entered{"enter 11", "enter_battles b"};
    const Moves left{"leave 11", "leave battles 11"};
    OA_CHECK(moves(from) == entered);

    oa::formats::gui::Widget panel;
    const auto press = [&](const char* control) {
        session.dialogue().press(panel, control);
        pump_frames(session);
        return std::string(session.dialogue().screen());
    };
    for (const char* button : {"News", "Help"}) {
        const std::string screen = press(button);
        OA_CHECK(screen == "bynniconsole" || screen == "byhelpconsole");
        OA_CHECK(moves(from) == left);
        OA_CHECK(press("WarRoom") == "bywarconsole");
        OA_CHECK(moves(from) == entered);
    }

    // Hosting names the gathering, and the launch takes the player out of it.
    host_battle(session);
    OA_CHECK(moves(from) == (Moves{"host_game b", "leave 11", "leave battles 11"}));
    OA_CHECK(oa::boneyards::kingdoms_launch::take_launch().has_value());
    pump_frames(session);
    OA_CHECK(moves(from).empty());
    // Play leaves chat again, but the battle list was left at launch.
    session.console().battle_started();
    OA_CHECK(moves(from) == Moves{"leave 11"});
    session.battle_left();
    session.battle_left();
    pump_frames(session);
    OA_CHECK(moves(from) == entered);
    // Leaving it twice enters nothing twice.
    session.battle_left();
    pump_frames(session);
    OA_CHECK(moves(from).empty());
    oa::boneyards::kingdoms_launch::finish_launch();

    OA_CHECK(press("Metagame") == "bymetaconsole");
    OA_CHECK(moves(from) == left);
    // The war room of a territory has a gathering of its own.
    OA_CHECK(press("MetaWarConsole") == "bymetawarconsole");
    OA_CHECK(moves(from) == (Moves{"enter 401", "enter_battles 191"}));
    OA_CHECK(press("Metagame") == "bymetaconsole");
    OA_CHECK(moves(from) == (Moves{"leave 401", "leave battles 401"}));
    session.shutdown();
    std::filesystem::remove_all(install);
}

/// What each result of the entry confirmation tells the player and asks for.
void check_crusades_entry() {
    struct Entry {
        const char* result;
        const char* notice;
        bool refused;
    };

    constexpr Entry entries[] = {
        {"0", "", false},
        {"1", "Could not login to the Darien Crusades. Please try back later", true},
        {"2", "Warning: While attempting to login to metagame, you were already logged in", false},
    };
    const std::filesystem::path install = make_territory_install();
    for (const Entry& entry : entries) {
        const std::filesystem::path replay = install / "entry.replay";
        {
            std::ofstream out(replay, std::ios::binary | std::ios::trunc);
            out << "delay 1\nprogress 4 0 0 0\nprogress 7 0 0 0\nprogress 8 0 1 0\n"
                   "dossier USER_STATUS int 1\n"
                   "crusades_reply {[Rover<S:command=terr_status>]}\n"
                   "crusades_reply {[Rover<S:command=metagame_enter_conf><I:result="
                << entry.result
                << "><S:darien_id=d7>]}\n"
                   "area 1 1 Halls\nroom 1 11 1 1 0 Great Hall\nentered 1 11 0\n"
                   "answer host_game {[Rover<S:command=launch_game><U:area_id=b>"
                   "<S:game_id=B-1><S:address=127.0.0.1><S:password=oak><S:session=B-1>"
                   "<I:result=7>]}\n";
        }
        WarRoomSession session;
        SessionConfig config{.services = &plain_services};
        config.install_dir = install.string();
        config.replay_file = oa::platform::path_to_utf8(replay);
        OA_CHECK(session.configure(config));
        OA_CHECK(session.open());
        login_via_console(session);
        pump_frames(session);
        OA_CHECK(session.enter_crusades({}) == ServiceResult::pending);
        // The opening territory's numbers are asked for before the entry.
        session.pump(0);
        const auto opening = crusades_records();
        OA_CHECK(opening.size() == 2);
        if (opening.size() == 2) {
            OA_CHECK(asks_for(opening[0], "2007", "status"));
            OA_CHECK(opening[1].find("command=enter_metagame") != std::string::npos);
        }
        pump_frames(session);
        OA_CHECK(session.status().crusades_notice == entry.notice);
        OA_CHECK(session.status().crusades_refused == entry.refused);
        OA_CHECK(!session.status().crusades_anew); // no war is remembered
        OA_CHECK(session.territories().map.entered == !entry.refused);
        const auto records = crusades_records();
        OA_CHECK(records.size() == (entry.refused ? 2u : 3u));
        if (!entry.refused && records.size() == 3)
            OA_CHECK(asks_for(records[2], "2007", "overview"));
        // In the Crusades a refused battle has its own words.
        using oa::boneyards::kingdoms_ui_screens_by_battles::launch_refusal_text;
        OA_CHECK(refusal(session) == launch_refusal_text(7, !entry.refused));
        // Leaving takes the entry's notice away.
        OA_CHECK(session.leave_crusades() == ServiceResult::pending);
        OA_CHECK(session.status().crusades_notice.empty());
        // The next session is not in the Crusades.
        session.leave();
        pump_frames(session);
        OA_CHECK(session.open());
        login_via_console(session);
        pump_frames(session);
        OA_CHECK(refusal(session) == launch_refusal_text(7, false));
        session.shutdown();
    }
    std::filesystem::remove_all(install);
}

/// A service that answers the entry with who holds each land, and never says
/// that the player is in: the map opens on the land still fought over, and
/// the battles of its war room are the Crusades'.
void check_unconfirmed_entry() {
    const std::filesystem::path install = make_territory_install();
    const std::filesystem::path replay = install / "unconfirmed.replay";
    {
        std::ofstream out(replay, std::ios::binary | std::ios::trunc);
        out << "delay 1\nprogress 4 0 0 0\nprogress 7 0 0 0\nprogress 8 0 1 0\n"
               "dossier USER_STATUS int 1\ndossier CRUSADES_ALLEGIANCE int 1\n"
               "crusades_reply {[Rover<S:command=terr_status>]}\n"
               "crusades_reply {[Rover<S:command=terr_allegiance><S:allegiances=HC>]}\n"
               "area 1 1 Halls\nroom 1 11 1 1 0 Great Hall\nentered 1 11 0\n"
               "area 8200 1 Right Land\nroom 8200 402 1 1 0 Right Hall\nentered 8200 402 0\n"
               "answer host_game {[Rover<S:command=launch_game><U:area_id=192><S:game_id=B-1>"
               "<S:address=127.0.0.1><S:password=oak><S:session=B-1><I:result=7>]}\n";
    }
    WarRoomSession session;
    SessionConfig config{.services = &plain_services};
    config.install_dir = install.string();
    config.replay_file = oa::platform::path_to_utf8(replay);
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    login_via_console(session);
    pump_frames(session);
    oa::formats::gui::Widget panel;
    const auto press = [&](const char* control) {
        session.dialogue().press(panel, control);
        pump_frames(session);
        return std::string(session.dialogue().screen());
    };
    OA_CHECK(press("Metagame") == "bymetaconsole");
    const auto& map = session.territories().map;
    OA_CHECK(!map.entered && map.owners_known);
    // Honor holds the first land, so the map goes to the second and asks for its numbers.
    OA_CHECK(session.selected_territory() == 1);
    OA_CHECK(asks_for(crusades_records().back(), "2008", "status"));

    OA_CHECK(press("MetaWarConsole") == "bymetawarconsole");
    // An answer that arrives in the war room does not take the player out of the Crusades.
    OA_CHECK(session.request_territory(8200, "status") == ServiceResult::pending);
    pump_frames(session);
    host_battle(session, "bymetawarconsole");
    using oa::boneyards::kingdoms_ui_screens_by_battles::launch_refusal_text;
    OA_CHECK(session.dialogue().take_notice().text == launch_refusal_text(7, true));
    session.shutdown();
    std::filesystem::remove_all(install);
}

/// A launch in the Darien Crusades has their rules, and one with the fifth
/// race tells a player without The Iron Plague what the battle needs. The
/// service writes an unsigned number in base 16: fa is 250.
void check_crusades_launch() {
    namespace launch = oa::boneyards::kingdoms_launch;
    const std::filesystem::path install = make_territory_install();
    const std::filesystem::path replay = install / "launch.replay";
    {
        const std::string reply =
            "answer host_game {[Rover<S:command=launch_game><U:area_id=b><S:game_id=B-1>"
            "<S:address=127.0.0.1><S:password=oak><S:session=B-1><I:creator=1><I:result=0>"
            "<I:game_type=4><U:max_units=fa>";
        std::ofstream out(replay, std::ios::binary | std::ios::trunc);
        out << "delay 1\nprogress 4 0 0 0\nprogress 7 0 0 0\nprogress 8 0 1 0\n"
               "dossier USER_STATUS int 1\n"
               "crusades_reply {[Rover<S:command=terr_status>]}\n"
               "crusades_reply {[Rover<S:command=metagame_enter_conf><I:result=0>"
               "<S:darien_id=d7>]}\n"
               "area 1 1 Halls\nroom 1 11 1 1 0 Great Hall\nentered 1 11 0\n"
            << reply << "]}\n"
            << reply << "<I:5th_race=1>]}\n";
    }
    WarRoomSession session;
    SessionConfig config{.services = &plain_services};
    config.install_dir = install.string();
    config.replay_file = oa::platform::path_to_utf8(replay);
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    login_via_console(session);
    pump_frames(session);
    OA_CHECK(session.enter_crusades({}) == ServiceResult::pending);
    pump_frames(session);
    OA_CHECK(session.territories().map.entered);

    OA_CHECK(refusal(session).empty());
    const auto plan = launch::take_launch();
    OA_CHECK(plan && plan->hosting && plan->setup.max_units == 250);
    OA_CHECK(plan && plan->setup.watching == 1 && plan->setup.game_kind == 1);
    launch::finish_launch();
    session.battle_left();
    pump_frames(session);

    OA_CHECK(refusal(session) == "NEED_EXPANSION_TO_PLAY");
    OA_CHECK(!launch::launch_pending());
    OA_CHECK(session.status().open);
    session.shutdown();
    std::filesystem::remove_all(install);
}

/// An install without the Crusades' files: the War Room opens and says why
/// there is no map.
void check_missing_territory_install() {
    const std::filesystem::path folder = oa::test::make_scratch_directory("oa-warroom-missing");
    WarRoomSession session;
    SessionConfig config{.services = &plain_services};
    config.install_dir = folder.string();
    config.replay_file = kTerritoryReplay;
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    OA_CHECK(!session.status().territories_loaded);
    OA_CHECK(session.status().last_status.rfind("Territory map did not load: ", 0) == 0);
    OA_CHECK(session.enter_crusades({}) == ServiceResult::not_connected);
    session.shutdown();
    std::filesystem::remove_all(folder);
}

/// An install whose definition names no territories: entry asks for none.
void check_empty_territory_install() {
    const std::filesystem::path folder = oa::test::make_scratch_directory("oa-warroom-empty");
    const std::filesystem::path metagame = folder / "Boneyards" / "Metagame";
    std::filesystem::create_directories(metagame);
    {
        std::ofstream def(metagame / "Darien.def", std::ios::binary);
        def << "{[DarienMap<S:command=world_attribs><S:name=Darien><I:height=4><I:width=6>"
               "<I:parcels=0><I:borders=1>]}";
    }
    const oa::formats::png::Rgb palette[3] = {{255, 204, 0}, {255, 0, 255}, {0, 0, 0}};
    write_territory_picture(metagame / "Borders.png", palette, std::vector<uint8_t>(24, 1));
    write_territory_picture(metagame / "ContestedMap.png", palette, std::vector<uint8_t>(24, 1));
    write_territory_picture(metagame / "HonorMap.png", palette, std::vector<uint8_t>(24, 1));
    write_territory_picture(metagame / "TerrorMap.png", palette, std::vector<uint8_t>(24, 1));

    WarRoomSession session;
    SessionConfig config{.services = &plain_services};
    config.install_dir = folder.string();
    config.replay_file = kTerritoryReplay;
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    OA_CHECK(session.status().territories_loaded);
    OA_CHECK(session.territories().map.territories.empty());
    login_via_console(session);
    pump_frames(session);
    OA_CHECK(session.enter_crusades({}) == ServiceResult::not_connected);
    pump_frames(session);
    // The map without territories opens, and the news lead back to it.
    oa::formats::gui::Widget panel;
    for (const char* button : {"Metagame", "News", "Metagame"}) {
        session.dialogue().press(panel, button);
        pump_frames(session);
        OA_CHECK(
            session.dialogue().screen() ==
            (std::string_view(button) == "News" ? "bynniconsole" : "bymetaconsole")
        );
    }
    OA_CHECK(crusades_records().empty());
    session.shutdown();
    std::filesystem::remove_all(folder);
}

} // namespace

/// The war ends while the player is in the Crusades: the War Room shows the
/// end-of-war screen, which gives way to the war's replay. The replay's first
/// file comes from the war's address and plays to its last frame, and leaving
/// closes the viewer. The whole run goes through the hooks the game calls.
void check_movies_replay() {
    const std::filesystem::path install = make_territory_install();
    WarRoomSession session;
    SessionConfig config{.services = &plain_services};
    config.install_dir = install.string();
    config.replay_file = kMoviesReplay;
    OA_CHECK(session.configure(config));
    OA_CHECK(session.open());
    login_via_console(session);
    pump_frames(session);
    oa::kingdoms::app::Extension table{};
    fill_kingdoms_extension(&table);
    const auto& war_room = *table.war_room;
    const auto shown = [&] { return war_room.dialogue(&session); };
    OA_CHECK(shown() == &session.dialogue());

    OA_CHECK(session.enter_crusades({}) == ServiceResult::pending);
    uint32_t clock_ms = 0;
    const auto run_until = [&](auto&& done) {
        for (int frame = 0; frame < 2000 && !done(); ++frame) {
            clock_ms += 100;
            war_room.pump(&session, clock_ms);
        }
        OA_CHECK(done());
    };
    run_until([&] { return shown()->screen() == "bymetamovie"; });
    OA_CHECK(session.territories().map.event_line == "The War is Over - Honor is Victorious.");
    run_until([&] { return shown()->screen() == "bymovieviewerdialogue"; });

    // Frames 1 to 3: the file's change at frame 3 runs it one frame past.
    run_until([&] { return shown()->scroll().position == 3; });
    OA_CHECK(shown()->scroll().last == 3);
    std::vector<std::string> fetched;
    ReplaySent sent{};
    for (std::size_t index = 0; oa::boneyards::rover_replay_sent(index, &sent); ++index)
        if (sent.request == oa::boneyards::ReplayRequest::fetch)
            fetched.emplace_back(sent.text);
    OA_CHECK(!fetched.empty() && fetched[0] == "70.frd");

    // The next war has begun: Ok opens the map, which asks for its land's numbers, and the
    // war that ended is over for good, so the film can be seen again without its credits.
    OA_CHECK(session.territories().map.war_over && session.territories().map.war_begun);
    const std::size_t asked = crusades_records().size();
    oa::formats::gui::Widget panel;
    panel.children.resize(1);
    panel.children[0].name.text = "Ok";
    panel.children[0].state = 2;
    session.movies().press(panel, "Ok");
    run_until([&] {
        return shown()->screen() == "bymetaconsole" && crusades_records().size() >= asked + 2;
    });
    const auto records = crusades_records();
    OA_CHECK(records.size() == asked + 2);
    if (records.size() == asked + 2) {
        OA_CHECK(records[asked].find("<S:type=status>") != std::string::npos);
        OA_CHECK(records[asked + 1].find("<S:type=overview>") != std::string::npos);
    }
    OA_CHECK(!session.territories().map.war_over && !session.territories().map.war_begun);

    war_room.leave(&session);
    OA_CHECK(shown() == &session.dialogue());
    session.shutdown();
    std::filesystem::remove_all(install);
}

int main() {
    check_front_dialogue();
    check_front_pictures();
    check_session_replay_lifecycle();
    check_territory_replay();
    check_territory_page();
    check_gathering_is_left();
    check_crusades_entry();
    check_unconfirmed_entry();
    check_missing_territory_install();
    check_empty_territory_install();
    check_second_login_and_destruction();
    check_registration_page();
    check_consoles_in_front();
    check_refused_login();
    check_login_preferences();
    check_leave_at_logged_in_and_shutdown_drain();
    check_house_answer_dropped_at_logout();
    check_no_sector_and_non_logout_records();
    check_bad_options_refused();
    check_server_port();
    check_failed_client_refuses_entry();
    check_network_hook();
    check_extension_hooks();
    check_movies_replay();
    check_hosted_battle_is_launched();
    check_crusades_launch();
    return oa::test::check_exit_status();
}
