// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms War Room session on the shared Rover client with the Kingdoms
// profile: configures Rover's files, installs an optional Rover replay, opens
// the session, pumps it each frame, and logs out and closes cleanly on leave.
#include "oa/boneyards/kingdoms_warroom.hpp"

#include "oa/app/shell/web_address.hpp"
#include "oa/base/game_loop.hpp"
#include "oa/boneyards/kingdoms_launch.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_misc.hpp"
#include "oa/boneyards/overlay_launch.hpp"
#include "oa/boneyards/release.hpp"
#include "oa/boneyards/rover_replay.hpp"
#include "oa/boneyards/rover_session.hpp"
#include "oa/boneyards/screens/registration.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/platform/system.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/rover/profile.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace oa::boneyards::kingdoms_warroom {
namespace {

/// The Boneyards value holding the name of the last login.
constexpr std::string_view kLoginName = "Username";

/// The area of a player whose login names none.
constexpr uint32_t kFirstArea = 1;

/// The name a check that plays a launched battle logs in with, unless
/// OA_BY_USER names another.
constexpr const char* kLaunchCheckUser = "oa_check";

// The Boneyards values the Crusades remember between visits, by the game's names.
constexpr std::string_view kLastDarienName = "BYLastDarien";
constexpr std::string_view kLastTerritoryName = "BYMetaConsole_LastTerr";
constexpr std::string_view kStaysLitName = "BYMetaConsole_Purpleize";
/// Set once the player has been told of the Crusades.
constexpr std::string_view kToldOfCrusadesName = "BYGoPlayTheMetaGame";
constexpr std::string_view kDontShowName = "MetaConsoleDontShowAgain";
constexpr std::string_view kMapHelpName = "BYHelp_MetaConsole";

namespace preferences = oa::platform::preferences;

/// Returns the user whose logout the installed replay received.
///
/// @return the user id, or none without a replay or before a logout
[[nodiscard]] std::optional<uint32_t> replay_logout_user() {
    ReplaySent sent{};
    for (std::size_t index = 0; rover_replay_sent(index, &sent); ++index) {
        if (sent.request == ReplayRequest::logout)
            return sent.target_user_id;
    }
    return std::nullopt;
}

/// Prints the battle requests, Quick Play's among them, the installed replay received
/// since the last call.
///
/// @param[in,out] seen the replay's requests already looked at
void print_battle_requests(std::size_t& seen) {
    ReplaySent sent{};
    for (; rover_replay_sent(seen, &sent); ++seen)
        if (sent.request == ReplayRequest::record &&
            (std::strstr(sent.text, "command=host_game>") != nullptr ||
             std::strstr(sent.text, "command=quickplay_join>") != nullptr))
            std::cout << "War Room: battle requested " << sent.text << '\n' << std::flush;
}

/// Converts an activation failure into a plain-English error message.
///
/// @param result activation outcome
/// @return description of the failure
[[nodiscard]] const char* activation_error_text(ActivationResult result) {
    switch (result) {
    case ActivationResult::module_missing:
        return "The War Room could not be loaded.";
    case ActivationResult::attach_failed:
        return "The War Room could not be attached. Close other programs and try again.";
    case ActivationResult::activate_failed:
    case ActivationResult::ok:
        break;
    }
    return "The War Room could not be started. Close other programs and try again.";
}

/// Requests a battle on the process's War Room session.
///
/// @param hosting true to host the battle, false to join it
/// @param game_id the battle to join, or null
/// @param password the battle's password, or null
/// @return false when the session is not open or the request was refused
bool request_war_room_battle(bool hosting, const char* game_id, const char* password) {
    return WarRoomSession::instance().request_battle(hosting, game_id, password);
}

} // namespace

WarRoomSession::WarRoomSession() = default;

WarRoomSession::~WarRoomSession() {
    shutdown();
}

WarRoomSession& WarRoomSession::instance() noexcept {
    static WarRoomSession session;
    return session;
}

bool WarRoomSession::configure(const SessionConfig& config, std::string* error) {
    config_ = config;
    oa::boneyards::kingdoms_launch::note_battle_role(!config_.launch_role.empty());
    server_list_.clear();
    if (!config_.server_list.empty()) {
        std::string reason;
        const std::string list =
            rover_session_server_list(config_.server_list, oa::rover::kingdoms_profile(), &reason);
        if (list.empty()) {
            if (error != nullptr)
                *error = "--boneyards-server: " + reason;
            config_ = SessionConfig{};
            return false;
        }
        // Rover reads the list later, when the folder may be another one.
        server_list_ = oa::platform::path_to_utf8(
            std::filesystem::absolute(oa::platform::path_from_utf8(list))
        );
    }
    if (!config_.replay_file.empty()) {
        if (!install_replay(error)) {
            config_ = SessionConfig{};
            server_list_.clear();
            return false;
        }
        drop_replay();
    }
    read_login_preferences();
    return true;
}

void WarRoomSession::read_login_preferences() {
    beta_login_ux_ = boneyards_value(kBetaLoginUxKey) == "1" ? 1 : 0;
    login_name_ = boneyards_value(kLoginName);
}

void WarRoomSession::store_login_preferences(const SessionRecord& record) {
    const int32_t status =
        record.matchmaking_enabled != 0 ? kAccountStatusAdmin : kAccountStatusActive;
    beta_login_ux_ = beta_login_ux_for_status(status);
    if (record.user_name[0] != '\0')
        login_name_ = record.user_name;
    if (config_.player_folder.empty())
        return;
    // The login stands without them; the next login console asks for the name again.
    if (!store_boneyards_value(kBetaLoginUxKey, beta_login_ux_ != 0 ? "1" : "0") ||
        !store_boneyards_value(kLoginName, login_name_))
        std::cerr << "War Room: the login's name was not kept.\n";
}

bool WarRoomSession::install_replay(std::string* error) {
    char reason[0x200] = {};
    if (!rover_replay_install(config_.replay_file.c_str(), reason, sizeof reason)) {
        if (error != nullptr)
            *error = std::string("--boneyards-replay: ") + reason;
        return false;
    }
    status_.replay_installed = true;
    replay_seen_ = 0;
    return true;
}

void WarRoomSession::drop_replay() {
    if (!status_.replay_installed)
        return;
    rover_replay_uninstall();
    status_.replay_installed = false;
}

bool WarRoomSession::open(std::string* error) {
    if (status_.open)
        return true;
    // A replay's answer to an earlier logout is one pump away.
    pump(clock_ms_);
    drop_replay();

    status_ = SessionStatus{};
    territories_ = kingdoms_crusades::CrusadesData{};
    last_visit_ = CrusadesVisit{};
    selected_territory_ = 0;
    crusades_asked_ = false;
    battles_open_ = false;
    logged_in_reported_ = false;
    dossier_reported_ = false;
    disconnected_reported_ = false;
    battle_requested_ = false;
    house_members_ = 0;
    replay_requests_ = 0;

    rover_session_configure(
        config_.install_dir.empty() ? nullptr : config_.install_dir.c_str(),
        server_list_.empty() ? nullptr : server_list_.c_str()
    );
    if (!config_.player_folder.empty())
        rover_session_set_player_folder(config_.player_folder.c_str());

    if (!config_.replay_file.empty() && !install_replay(error))
        return false;

    *rover_session() = RoverSession{};
    service_ = rover_session_service(oa::rover::kingdoms_profile());

    events_ = ServiceEvents{};
    events_.user = this;
    events_.login_status = [](void* user, const char* text) {
        static_cast<WarRoomSession*>(user)->on_login_status(text);
    };
    // A yard the login cannot reach is a message the console would show.
    // The line is one row, so a check can tell it from a service that says nothing.
    events_.notice = [](void* user, const char* text) {
        if (text == nullptr || text[0] == '\0')
            return;
        auto* session = static_cast<WarRoomSession*>(user);
        session->on_login_status(text);
        std::string line(text);
        for (char& letter : line) {
            if (letter == '\n' || letter == '\r')
                letter = ' ';
        }
        std::cout << "War Room: " << line << '\n' << std::flush;
    };
    events_.login_reset = [](void* user) {
        static_cast<WarRoomSession*>(user)->shell_.login_ended();
    };
    events_.session_changed = [](void* user, const SessionRecord* record) {
        static_cast<WarRoomSession*>(user)->on_session_changed(record);
    };
    bind_console();
    events_.launch = [](void* user, const LaunchReport* launch) {
        static_cast<WarRoomSession*>(user)->on_launch(launch);
    };
    events_.territory_answer = [](void* user, const oa::boneyards::TerritoryAnswer* answer) {
        static_cast<WarRoomSession*>(user)->on_territory_answer(answer);
    };
    events_.file_arrived = [](void* user, const char* url, const char* path, int32_t status) {
        static_cast<WarRoomSession*>(user)->on_file_arrived(url, path, status);
    };
    bind_battles();
    service_.set_events(service_.user, &events_);
    oa::boneyards::kingdoms_launch::bind_battle_requester(request_war_room_battle);

    const ActivationResult activated = service_.activate(service_.user);
    if (activated != ActivationResult::ok) {
        service_.set_events(service_.user, nullptr);
        // Lets go of what the failed step had started, so the next try begins afresh.
        service_.close(service_.user);
        service_ = BoneyardsService{};
        drop_replay();
        if (error != nullptr)
            *error = activation_error_text(activated);
        return false;
    }

    status_.open = true;
    if (!config_.install_dir.empty()) {
        std::string territory_error;
        if (kingdoms_crusades::load_crusades_data(
                config_.install_dir, &territories_, &territory_error
            )) {
            status_.territories_loaded = true;
            std::cout << "War Room: territory map loaded (" << territories_.map.territories.size()
                      << " territories).\n"
                      << std::flush;
        } else {
            status_.last_status = "Territory map did not load: " + territory_error;
            std::cout << "War Room: territory map did not load: " << territory_error << ".\n"
                      << std::flush;
        }
    }
    const std::string fonts =
        oa::platform::path_to_utf8(oa::platform::text_font::bundled_font_directory());
    profiles_.set_font_folder(fonts);
    battles_.set_font_folder(fonts);
    battles_.set_crusades(false);
    gatherings_.set_font_folder(fonts);
    houses_.set_font_folder(fonts);
    contents_.set_font_folder(fonts);
    houses_.set_crests(&territories_.crests);
    profiles_.bind(&service_);
    houses_.bind(&service_);
    movies_.bind(&service_);
    screens::registration_set_web_entry(
        {oa::app::web_address_available, oa::app::open_web_address}
    );
    shell_.open(&service_, beta_login_ux_, login_name_);
    const oa::rover::GameProfile& profile = oa::rover::active_profile();
    std::cout << "War Room: session opened (port " << profile.default_yard_port << ", service "
              << (profile.houses_service_name != nullptr ? profile.houses_service_name : "")
              << ").\n"
              << std::flush;
    // A check that plays a launched battle has no one at the login console.
    // A replay supplies the account when the environment does not; a live
    // check names the account and does not fall back to the replay's name.
    if (!config_.launch_role.empty()) {
        const auto named = oa::platform::environment_value("OA_BY_USER");
        std::string user;
        if (named && !named->empty())
            user = *named;
        else if (status_.replay_installed)
            user = kLaunchCheckUser;
        const std::string password = oa::platform::environment_value("OA_BY_PASSWORD").value_or("");
        if (status_.replay_installed || !user.empty())
            (void)login({user.c_str(), password.c_str(), false, nullptr});
    }
    return true;
}

bool WarRoomSession::request_battle(bool hosting, const char* game_id, const char* password) {
    if (!status_.open)
        return false;
    const uint32_t area = status_.record.area_id != 0 ? status_.record.area_id : kFirstArea;
    if (!hosting)
        return game_id != nullptr && service_.join_game != nullptr &&
               service_.join_game(service_.user, area, game_id, password) == ServiceResult::pending;
    if (service_.host_game == nullptr)
        return false;
    const HostGameRequest request{area, 0, "War Room battle", password, 0, 0, 0};
    return service_.host_game(service_.user, &request) != ServiceResult::failed;
}

const kingdoms_crusades::CrusadesData& WarRoomSession::territories() const noexcept {
    return territories_;
}

ServiceResult WarRoomSession::request_territory(int32_t terr_id, const char* kind) {
    if (!status_.open || service_.request_territory_info == nullptr)
        return ServiceResult::not_connected;
    return service_.request_territory_info(service_.user, terr_id, kind);
}

ServiceResult WarRoomSession::enter_crusades(const CrusadesVisit& last) {
    if (!status_.open || service_.enter_metagame == nullptr || territories_.map.territories.empty())
        return ServiceResult::not_connected;
    last_visit_ = last;
    status_.crusades_notice.clear();
    status_.crusades_refused = false;
    status_.crusades_anew = false;
    selected_territory_ = kingdoms_crusades::opening_territory(territories_.map, last.terr_id);
    crusades_asked_ = true;
    if (territories_.map.entered)
        return request_overview();
    return service_.enter_metagame(service_.user);
}

ServiceResult WarRoomSession::leave_crusades() {
    if (!crusades_asked_ || service_.leave_metagame == nullptr)
        return ServiceResult::not_connected;
    crusades_asked_ = false;
    status_.crusades_notice.clear();
    return service_.leave_metagame(service_.user);
}

ServiceResult WarRoomSession::select_territory(int index) {
    const auto& territories = territories_.map.territories;
    if (index < 0 || static_cast<std::size_t>(index) >= territories.size())
        return ServiceResult::failed;
    selected_territory_ = index;
    return request_territory(territories[static_cast<std::size_t>(index)].terr_id, "status");
}

int WarRoomSession::selected_territory() const noexcept {
    return selected_territory_;
}

ServiceResult WarRoomSession::request_overview() {
    return request_territory(
        territories_.map.territories[static_cast<std::size_t>(selected_territory_)].terr_id,
        "overview"
    );
}

void WarRoomSession::on_territory_answer(const oa::boneyards::TerritoryAnswer* answer) {
    if (answer == nullptr || !status_.territories_loaded)
        return;
    const bool war_was_over = territories_.map.war_over;
    kingdoms_crusades::apply_answer(&territories_, *answer);
    profiles_.add_page_fields(kingdoms_ui_screens_by_misc::answer_fields(territories_, *answer));
    if (!war_was_over)
        (void)movies_.open_end_of_war(territories_);
    battles_.set_crusades(territories_.map.entered);
    std::string_view result;
    for (const auto& field : answer->fields)
        if (field.key == "result")
            result = field.value;
    if (answer->command == "metagame_enter_conf" && !territories_.map.territories.empty())
        on_crusades_entry(result);
    else if (answer->command == "metagame_leave_conf" && result == "1")
        status_.crusades_notice = "Could not logout of metagame. Please try again later";
    if (in_meta_ && answer->command == "metagame_enter_conf")
        meta_.set_notice(status_.crusades_notice, status_.crusades_anew);
    else if (in_meta_ && answer->command == "metagame_leave_conf")
        meta_.set_notice(status_.crusades_notice, false);
}

void WarRoomSession::show_territory_page(
    int index, kingdoms_ui_screens_by_meta::TerritoryPage page
) {
    const auto& territory = territories_.map.territories[static_cast<std::size_t>(index)];
    auto request = kingdoms_ui_screens_by_misc::territory_page(page, territory);
    const std::string_view file = request.file;
    if (profiles_.view_page(std::move(request)))
        std::cout << "War Room: page " << file << " opened for territory " << territory.terr_id
                  << ".\n"
                  << std::flush;
}

void WarRoomSession::on_crusades_entry(std::string_view result) {
    if (result == "1") {
        status_.crusades_refused = true;
        status_.crusades_notice = "Could not login to the Darien Crusades. Please try back later";
        return;
    }
    if (result == "2")
        status_.crusades_notice =
            "Warning: While attempting to login to metagame, you were already logged in";
    const std::string& darien = territories_.map.darien_id;
    status_.crusades_anew =
        !darien.empty() && !last_visit_.darien_id.empty() && darien != last_visit_.darien_id;
    // The war entered is remembered for the next visit's comparison.
    if (!darien.empty())
        (void)store_boneyards_value(kLastDarienName, darien);
    (void)request_overview();
}

ServiceResult WarRoomSession::login(const LoginRequest& request) {
    if (!status_.open || service_.login == nullptr)
        return ServiceResult::not_connected;
    logged_in_reported_ = false;
    dossier_reported_ = false;
    LoginRequest named = request;
    // A null name is the list's selected entry. An empty name selects nothing,
    // so a list given for this session is named before the login starts.
    // A replay answers the login itself and keeps the name it was given.
    if (named.server_name == nullptr && !status_.replay_installed && !config_.server_list.empty()) {
        const char* selected = rover_session_selected_server();
        if (selected != nullptr && selected[0] != '\0')
            named.server_name = selected;
    }
    return service_.login(service_.user, &named);
}

void WarRoomSession::pump(uint32_t clock_ms) {
    if (!status_.open && !status_.closing)
        return;
    clock_ms_ = clock_ms;
    rover_session_note_clock(oa::base::game_loop::scaled_clock(clock_ms, kFrontendClockHz));
    if (service_.pump != nullptr)
        service_.pump(service_.user);
    print_battle_requests(replay_seen_);
    console_.pump(clock_ms);
    shell_.step();
    pump_houses();
    // The Crusades button of the War Room console opens the meta console;
    // the same button of the Crusades' war room, of a house and of the news
    // goes back to it.
    const bool house_map = houses_.takes_map();
    const bool map_pressed = pump_contents() || house_map;
    const bool crusades_pressed = status_.open && (console_.takes_crusades() || map_pressed);
    if (crusades_pressed && in_meta_) {
        crusades_war_ = false;
        meta_.show_again();
    } else if (crusades_pressed) {
        kingdoms_ui_screens_by_meta::MetaActions actions{};
        actions.user = this;
        actions.enter = [](void* user) {
            auto* self = static_cast<WarRoomSession*>(user);
            CrusadesVisit last;
            last.terr_id = std::atoi(self->boneyards_value(kLastTerritoryName).c_str());
            last.darien_id = self->boneyards_value(kLastDarienName);
            return self->enter_crusades(last);
        };
        actions.leave = [](void* user) {
            return static_cast<WarRoomSession*>(user)->leave_crusades();
        };
        actions.select = [](void* user, int index) {
            return static_cast<WarRoomSession*>(user)->select_territory(index);
        };
        actions.request = [](void* user, int32_t terr_id, const char* kind) {
            return static_cast<WarRoomSession*>(user)->request_territory(terr_id, kind);
        };
        actions.show_page =
            [](void* user, int index, kingdoms_ui_screens_by_meta::TerritoryPage page) {
                static_cast<WarRoomSession*>(user)->show_territory_page(index, page);
            };
        actions.selected = [](void* user) {
            return static_cast<WarRoomSession*>(user)->selected_territory();
        };
        actions.dont_show = [](void* user) {
            const std::string kept =
                static_cast<WarRoomSession*>(user)->boneyards_value(kDontShowName);
            return std::atoi(kept.empty() ? "0" : kept.c_str()) != 0;
        };
        actions.remember_dont_show = [](void* user) {
            (void)static_cast<WarRoomSession*>(user)->store_boneyards_value(kDontShowName, "1");
        };
        actions.first_help = [](void* user, kingdoms_ui_screens_by_meta::MapHelp help) {
            auto* self = static_cast<WarRoomSession*>(user);
            const int read = std::atoi(self->boneyards_value(kMapHelpName).c_str());
            const int bit = static_cast<int>(help);
            if ((read & bit) != 0)
                return false;
            (void)self->store_boneyards_value(kMapHelpName, std::to_string(read | bit));
            return true;
        };
        actions.stays_lit = [](void* user) {
            const auto* self = static_cast<WarRoomSession*>(user);
            return std::atoi(self->boneyards_value(kStaysLitName).c_str()) != 0;
        };
        actions.remember_lit = [](void* user, bool lit) {
            (void)static_cast<WarRoomSession*>(user)->store_boneyards_value(
                kStaysLitName, lit ? "1" : "0"
            );
        };
        meta_.open(territories_, actions);
        in_meta_ = true;
    }
    if (in_meta_ && !crusades_war_ && !contents_.is_open())
        meta_.pump(clock_ms);
    if (const auto asked = in_meta_ ? meta_.war_console_wanted() : std::nullopt) {
        // The war room is that of the territory's own chat area.
        selected_territory_ = asked->territory;
        reopen_console(true, asked->battles);
        crusades_war_ = true;
    }
    if (in_meta_ && meta_.war_room_wanted()) {
        close_meta();
        reopen_console(false);
    }
    movies_.pump(clock_ms);
    // A join with no battle id yet reads the id a live driver writes once
    // the host's launch names it. A replay join already has the id, and the
    // host never reads the file. The write is a whole file, so a missing or
    // empty file is not a partial id.
    if (status_.open && config_.launch_role == "join" && config_.launch_game_id.empty() &&
        !status_.replay_installed) {
        const auto path = oa::platform::environment_value("OA_BY_GAME_FILE");
        if (path && !path->empty()) {
            std::ifstream in(*path);
            std::string text;
            if (in && std::getline(in, text)) {
                const auto first = text.find_first_not_of(" \t\r\n");
                if (first != std::string::npos) {
                    const auto last = text.find_last_not_of(" \t\r\n");
                    text = text.substr(first, last - first + 1);
                    if (!text.empty())
                        config_.launch_game_id = std::move(text);
                }
            }
        }
    }
    // A configured launch role asks for its battle once the dossier is in,
    // after the pump that brought it, so the request is not made inside a
    // session callback. A join with no battle id yet waits: a live driver
    // writes the id after the host's launch, and a replay join already has it.
    if (!battle_requested_ && !config_.launch_role.empty() &&
        oa::boneyards::kingdoms_launch::session_ready()) {
        const bool hosting = config_.launch_role == "host";
        if (hosting || !config_.launch_game_id.empty()) {
            battle_requested_ = true;
            (void)oa::boneyards::kingdoms_launch::request_battle(
                hosting, config_.launch_game_id, config_.launch_password
            );
        }
    }
}

namespace {

/// The house requests a replayed session prints once the service has them.
constexpr std::string_view kPrintedRequests[] = {
    "command=set_house_member_info>",
    "command=set_affiliation>",
    "command=find_house>",
    "command=create_house>",
    "command=set_house_info>",
};

} // namespace

void WarRoomSession::pump_houses() {
    for (oa::boneyards::HouseReply reply{};
         service_.house_take != nullptr && service_.house_take(service_.user, &reply);
         reply = {}) {
        profiles_.take(reply);
        houses_.take(reply);
    }
    const std::size_t members = houses_.member_count();
    if (members != 0 && members != house_members_)
        std::cout << "War Room: house members " << members << " (leader " << houses_.leader_name()
                  << ").\n"
                  << std::flush;
    house_members_ = members;
    for (ReplaySent sent{}; rover_replay_sent(replay_requests_, &sent); ++replay_requests_)
        if (std::ranges::any_of(kPrintedRequests, [&](std::string_view command) {
                return std::string_view(sent.text).find(command) != std::string_view::npos;
            }))
            std::cout << "War Room: house request received " << sent.text << ".\n" << std::flush;
}

void WarRoomSession::note_battle_ended() {
    if (!status_.open)
        return;
    battle_requested_ = false;
    if (!config_.launch_role.empty() && !status_.replay_installed) {
        config_.launch_role.clear();
        oa::boneyards::kingdoms_launch::note_battle_role(false);
        status_.single_battle = true;
        leave();
        return;
    }
    oa::boneyards::kingdoms_launch::note_session_ready();
}

void WarRoomSession::on_launch(const LaunchReport* launch) {
    if (launch == nullptr)
        return;
    battles_.on_launch(*launch);
    std::string notice;
    if (!oa::boneyards::kingdoms_launch::note_launch(
            *launch,
            oa::boneyards::current_overlay_launch(),
            {status_.record.user_name, territories_.map.entered, battles_.iron_plague()},
            &notice
        ) &&
        !notice.empty())
        battles_.tell(std::move(notice));
}

void WarRoomSession::leave() {
    oa::boneyards::kingdoms_launch::finish_launch();
    oa::boneyards::kingdoms_launch::drop_launch();
    if (!status_.open)
        return;
    shell_.close();
    console_.close();
    if (in_meta_)
        close_meta();
    contents_.close();
    battles_.close();
    status_.open = false;
    status_.closing = true;
    (void)leave_crusades();
    profiles_.bind(nullptr);
    houses_.bind(nullptr);
    movies_.bind(nullptr);
    if (status_.record.level >= SessionLevel::logged_in)
        status_.logout_requested = true;
    if (service_.close != nullptr)
        service_.close(service_.user);
}

void WarRoomSession::shutdown() {
    leave();
    // A replay's answer to the logout is one pump away.
    pump(clock_ms_);
    if (service_.set_events != nullptr)
        service_.set_events(service_.user, nullptr);
    service_ = BoneyardsService{};
    drop_replay();
}

kingdoms_ui_screens_by_war::WarConsole& WarRoomSession::console() noexcept {
    return console_;
}

void WarRoomSession::close_meta() {
    // The territory last selected is remembered for the next visit.
    const auto& territories = territories_.map.territories;
    if (!territories.empty() && selected_territory_ >= 0 &&
        static_cast<std::size_t>(selected_territory_) < territories.size())
        (void)store_boneyards_value(
            kLastTerritoryName,
            std::to_string(territories[static_cast<std::size_t>(selected_territory_)].terr_id)
        );
    meta_.close();
    in_meta_ = false;
    crusades_war_ = false;
}

void WarRoomSession::open_contents(kingdoms_ui_screens_by_nni::ContentsKind kind) {
    console_.close();
    crusades_war_ = false;
    contents_list_.clear();
    contents_page_.clear();
    contents_.open(service_, status_.record, kind, in_meta_);
}

bool WarRoomSession::pump_contents() {
    using kingdoms_ui_screens_by_nni::ContentsRequest;
    // Each is asked, so that none answers later for a press made now.
    const auto from_house = houses_.takes_contents();
    const auto from_console = console_.takes_contents();
    const auto from_map = meta_.takes_contents();
    const auto asked = from_house ? from_house : from_console ? from_console : from_map;
    if (asked && status_.open)
        open_contents(*asked);
    if (!contents_.is_open())
        return false;
    contents_.pump(clock_ms_);
    const auto print = [](const char* what, std::string_view showing, std::string& printed) {
        if (showing == printed)
            return;
        printed = showing;
        if (!printed.empty())
            std::cout << "War Room: " << what << ' ' << printed << '\n' << std::flush;
    };
    print("contents", contents_.list_shown(), contents_list_);
    print("page", contents_.page_shown(), contents_page_);
    if (editing_profile_ && profiles_.screen().empty()) {
        editing_profile_ = false;
        contents_.profile_edited();
    }
    const ContentsRequest request = contents_.take_request();
    switch (request) {
    case ContentsRequest::none:
        break;
    case ContentsRequest::edit_profile:
        editing_profile_ = profiles_.edit();
        break;
    case ContentsRequest::map:
        contents_.close();
        break;
    case ContentsRequest::war_room:
    case ContentsRequest::quick_play:
        contents_.close();
        reopen_console(in_meta_);
        crusades_war_ = in_meta_;
        if (request == ContentsRequest::quick_play)
            gatherings_.quick_play();
        break;
    }
    return request == ContentsRequest::map;
}

void WarRoomSession::on_alert(const AlertReport& alert) {
    if (!contents_.is_open())
        console_.alert(alert);
    else if (alert.kind == static_cast<int32_t>(AlertKind::message_box) && alert.text != nullptr)
        contents_.tell(alert.text);
}

void WarRoomSession::reopen_console(bool crusades, bool on_battles) {
    // Each way between the Crusades and the War Room builds the console
    // again, with the panels and welcome of the one entered.
    console_.close();
    console_.set_crusades(crusades);
    SessionRecord record = status_.record;
    const auto& territories = territories_.map.territories;
    if (crusades && !territories.empty())
        record.area_id = static_cast<uint32_t>(
            territories[static_cast<std::size_t>(selected_territory_)].terr_id
        );
    console_.open(service_, record, profiles_, battles_, gatherings_, houses_, on_battles);
    battles_.set_crusades(crusades);
    tell_of_crusades();
}

void WarRoomSession::tell_of_crusades() {
    if (std::atoi(boneyards_value(kToldOfCrusadesName).c_str()) == 0 &&
        store_boneyards_value(kToldOfCrusadesName, "1"))
        console_.alert(
            {static_cast<int32_t>(AlertKind::message_box),
             "The epic battle of honor and terror, the Darien Crusades, is now ready for action. "
             "Come and get it!",
             0,
             ""}
        );
}

void WarRoomSession::on_room_entered(int32_t result) {
    console_.room_entered(result);
    if (!crusades_war_ || result != 0 || console_.area() == 0)
        return;
    // The territory whose war room the player is in is the one the map shows next.
    const auto area = static_cast<int32_t>(console_.area());
    (void)store_boneyards_value(kLastTerritoryName, std::to_string(area));
    if (const int found = kingdoms_crusades::find_territory(territories_.map, area); found >= 0)
        selected_territory_ = found;
}

std::string WarRoomSession::boneyards_value(std::string_view name) const {
    if (config_.player_folder.empty())
        return {};
    try {
        const preferences::Values kept = preferences::load(
            oa::platform::path_from_utf8(config_.player_folder) / kBoneyardsSettingsFile
        );
        const auto found = kept.find(std::string(kBoneyardsSettingPrefix) + std::string(name));
        return found == kept.end() ? std::string{} : found->second;
    } catch (const std::exception&) {
        return {};
    }
}

bool WarRoomSession::store_boneyards_value(std::string_view name, std::string_view value) {
    if (config_.player_folder.empty())
        return false;
    try {
        const auto file =
            oa::platform::path_from_utf8(config_.player_folder) / kBoneyardsSettingsFile;
        preferences::Values kept = preferences::load(file);
        kept[std::string(kBoneyardsSettingPrefix) + std::string(name)] = std::string(value);
        preferences::save(file, kept);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue& WarRoomSession::dialogue() noexcept {
    if (contents_.is_open())
        return contents_front_;
    if (in_meta_ && !crusades_war_)
        return meta_front_;
    return shell_front_;
}

void WarRoomSession::bind_battles() {
    events_.battles_done = [](void* user, bool) {
        static_cast<WarRoomSession*>(user)->battles_.on_done();
    };
    events_.battle_listed = [](void* user, const BattleListing* battle) {
        static_cast<WarRoomSession*>(user)->battles_.on_listed(*battle);
    };
    events_.battle_intel = [](void* user, const BattleIntel* intel) {
        static_cast<WarRoomSession*>(user)->battles_.on_intel(*intel);
    };
    events_.battle_report = [](void* user, const BattleReport* report) {
        static_cast<WarRoomSession*>(user)->battles_.on_report(*report);
    };
}

oa::boneyards::kingdoms_ui_screens_by_profile::ProfileDialogues&
WarRoomSession::profiles() noexcept {
    return profiles_;
}

oa::boneyards::kingdoms_crusades_movies::MovieDialogues& WarRoomSession::movies() noexcept {
    return movies_;
}

void WarRoomSession::on_file_arrived(const char* url, const char* path, int32_t status) {
    movies_.on_file_arrived(url, path, status);
    contents_.on_file_arrived(url, path, status);
}

const SessionStatus& WarRoomSession::status() const noexcept {
    return status_;
}

namespace {

/// Returns a gathering as the client reports one, whose texts may be null.
kingdoms_ui_screens_by_gatherings::Gathering gathering(
    uint32_t area,
    uint32_t room,
    const char* name,
    const char* description,
    bool password,
    int32_t people,
    int32_t type,
    const char* creator
) {
    const auto text = [](const char* words) { return words != nullptr ? words : ""; };
    return {area, room, text(name), people, password, text(description), type, text(creator)};
}

} // namespace

void WarRoomSession::bind_console() {
    events_.area_listed = [](void* user, uint32_t area, const char* name, int32_t, bool) {
        static_cast<WarRoomSession*>(user)->console_.area_listed(area, name);
    };
    events_.room_listed = [](void* user,
                             int32_t change,
                             uint32_t area,
                             uint32_t room,
                             const char* name,
                             const char* description,
                             bool password,
                             int32_t people,
                             int32_t type,
                             const char* creator,
                             bool last,
                             bool,
                             int32_t) {
        static_cast<WarRoomSession*>(user)->console_.room_listed(
            change != 0,
            gathering(area, room, name, description, password, people, type, creator),
            last
        );
    };
    events_.room_updated = [](void* user,
                              int32_t change,
                              uint32_t area,
                              uint32_t room,
                              const char* name,
                              const char* description,
                              bool password,
                              int32_t people,
                              int32_t type,
                              const char* creator) {
        static_cast<WarRoomSession*>(user)->console_.room_listed(
            change != 0,
            gathering(area, room, name, description, password, people, type, creator),
            false
        );
    };
    events_.room_created = [](void* user, uint32_t area, uint32_t room, const char* name) {
        static_cast<WarRoomSession*>(user)->console_.room_created(area, room, name);
    };
    events_.room_entered = [](void* user, int32_t result) {
        static_cast<WarRoomSession*>(user)->on_room_entered(result);
    };
    events_.room_member = [](void* user,
                             int32_t change,
                             uint32_t member,
                             const char* name,
                             int32_t latency,
                             int32_t icon,
                             int32_t rank,
                             const char* allegiance) {
        static_cast<WarRoomSession*>(user)->console_.room_member(
            change != 0, member, name, latency, icon, rank, allegiance
        );
    };
    events_.member_house = [](void* user, uint32_t member, uint32_t house) {
        static_cast<WarRoomSession*>(user)->console_.member_house(member, house);
    };
    events_.chat_message = [](void* user, bool, uint32_t speaker, const char* text) {
        static_cast<WarRoomSession*>(user)->console_.chat_message(speaker, text);
    };
    events_.system_alert = [](void* user, const AlertReport* alert) {
        if (alert != nullptr)
            static_cast<WarRoomSession*>(user)->on_alert(*alert);
    };
}

void WarRoomSession::on_login_status(const char* text) {
    if (text == nullptr)
        return;
    status_.last_status = text;
    shell_.login_report(text);
}

void WarRoomSession::on_session_changed(const SessionRecord* record) {
    if (record == nullptr)
        return;
    status_.record = *record;
    // A profile asked for sooner would take the answer the login waits for.
    if (status_.open && record->level == SessionLevel::dossier_loaded) {
        profiles_.set_player(record->user_id);
        houses_.set_player(record->user_id);
        if (!std::exchange(battles_open_, true))
            battles_.open(service_, record->area_id != 0 ? record->area_id : kFirstArea);
    }
    if (record->level == SessionLevel::logged_in && !logged_in_reported_) {
        logged_in_reported_ = true;
        shell_.login_granted();
        if (ReplayLogin asked{}; rover_replay_login(&asked))
            std::cout << "War Room: login received for " << asked.name << ".\n";
        std::cout << "War Room: logged in (user " << record->user_id << ").\n" << std::flush;
    } else if (record->level == SessionLevel::dossier_loaded && !dossier_reported_) {
        dossier_reported_ = true;
        store_login_preferences(*record);
        shell_.close();
        oa::boneyards::kingdoms_launch::note_session_ready();
        std::cout << "War Room: dossier loaded for " << record->user_name << " (user "
                  << record->user_id << ").\n"
                  << std::flush;
        console_.open(service_, *record, profiles_, battles_, gatherings_, houses_);
        tell_of_crusades();
    } else if (record->level == SessionLevel::disconnected && !disconnected_reported_) {
        disconnected_reported_ = true;
        std::cout << "War Room: session disconnected.\n" << std::flush;
    } else if (record->level == SessionLevel::offline && status_.closing) {
        status_.closing = false;
        if (const auto user = replay_logout_user()) {
            status_.logout_confirmed = true;
            std::cout << "War Room: session closed (logout received for user " << *user << ").\n"
                      << std::flush;
        } else {
            std::cout << "War Room: session closed.\n" << std::flush;
        }
    }
}

} // namespace oa::boneyards::kingdoms_warroom
