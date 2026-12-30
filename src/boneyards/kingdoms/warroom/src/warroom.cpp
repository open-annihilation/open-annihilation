// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms War Room session on the shared Rover client with the Kingdoms
// profile: configures Rover's files, installs an optional Rover replay, opens
// the session, pumps it each frame, and logs out and closes cleanly on leave.
#include "oa/boneyards/kingdoms_warroom.hpp"

#include "oa/app/content/expansion.hpp"
#include "oa/app/shell/web_address.hpp"
#include "oa/base/game_loop.hpp"
#include "oa/boneyards/kingdoms_launch.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_misc.hpp"
#include "oa/boneyards/overlay_launch.hpp"
#include "oa/boneyards/release.hpp"
#include "oa/boneyards/rover_calls.hpp"
#include "oa/boneyards/rover_replay.hpp"
#include "oa/boneyards/rover_session.hpp"
#include "oa/boneyards/screens/login.hpp"
#include "oa/boneyards/screens/registration.hpp"
#include "oa/boneyards/shown_text.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/kingdoms/netgame/launch.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/platform/system.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/rover/profile.hpp"
#include "oa/ui/game_switch/game_switch.hpp"
#include "oa/ui/settings/settings.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace oa::boneyards::kingdoms_warroom {
namespace {

/// Reads one of the game's files for the session, a loose file ahead of the
/// archives, as the War Room's pages are installed.
///
/// @param context the GameFilesHook to ask
/// @param path the relative path
/// @param[out] out receives the bytes; unchanged when there is no such file
/// @return false when there is no such file or no store yet
bool read_game_file(void* context, const char* path, std::vector<uint8_t>* out) {
    const auto& files = *static_cast<const oa::kingdoms::app::GameFilesHook*>(context);
    const oa::AssetStore* const store = files.store(files.context);
    if (store == nullptr)
        return false;
    auto found = store->read_if_present(path, oa::LoosePolicy::prefer_loose);
    if (!found)
        return false;
    *out = std::move(found->bytes);
    return true;
}

// The Boneyards values the Crusades remember between visits, by the game's names.
constexpr std::string_view kLastDarienName = "BYLastDarien";
constexpr std::string_view kLastTerritoryName = "BYMetaConsole_LastTerr";
constexpr std::string_view kStaysLitName = "BYMetaConsole_Purpleize";
/// Set once the player has been told of the Crusades.
constexpr std::string_view kToldOfCrusadesName = "BYGoPlayTheMetaGame";
constexpr std::string_view kDontShowName = "MetaConsoleDontShowAgain";
constexpr std::string_view kMapHelpName = "BYHelp_MetaConsole";

namespace html = oa::boneyards::html;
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

screens::SettingsStore WarRoomSession::login_settings() {
    screens::SettingsStore settings{};
    settings.user = this;
    settings.read_string = [](void* user, const char* key, char* out, std::size_t capacity) {
        const std::string value = static_cast<WarRoomSession*>(user)->boneyards_value(key);
        if (value.empty() || value.size() >= capacity)
            return false;
        std::memcpy(out, value.c_str(), value.size() + 1);
        return true;
    };
    settings.save_string = [](void* user, const char* key, const char* value) {
        return static_cast<WarRoomSession*>(user)->store_boneyards_value(key, value);
    };
    settings.save_number = [](void* user, const char* key, int32_t value) {
        return static_cast<WarRoomSession*>(user)->store_boneyards_value(
            key, std::to_string(value)
        );
    };
    return settings;
}

void WarRoomSession::read_login_preferences() {
    const auto settings = login_settings();
    char flag[2]{};
    char name[sizeof(SessionRecord::user_name)]{};
    settings.read_string(settings.user, kBetaLoginUxKey, flag, sizeof flag);
    beta_login_ux_ = std::strcmp(flag, "1") == 0 ? 1 : 0;
    settings.read_string(settings.user, screens::kUsernameKey, name, sizeof name);
    login_name_ = name;
}

void WarRoomSession::store_login_preferences(const SessionRecord& record) {
    beta_login_ux_ = screens::dossier_beta_login_ux(record);
    if (record.user_name[0] != '\0')
        login_name_ = record.user_name;
    if (config_.player_folder.empty())
        return;
    if (!screens::remember_login(login_settings(), record))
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
    disconnect_pending_ = false;
    battle_lines_ = 0;
    house_members_ = 0;
    house_leader_.clear();
    at_console_ = false;
    replay_requests_ = 0;

    rover_session_configure(
        config_.install_dir.empty() ? nullptr : config_.install_dir.c_str(),
        server_list_.empty() ? nullptr : server_list_.c_str()
    );
    if (!config_.player_folder.empty())
        rover_session_set_player_folder(config_.player_folder.c_str());
    if (config_.files.store != nullptr)
        rover_session_set_virtual_files(read_game_file, &config_.files);

    // The Library's shared folder can differ from the Kingdoms player folder.
    // The session takes the new copy on this visit, before it opens any files.
    namespace content = oa::app::content;
    if (const auto* user = config_.services ? config_.services->request.files : nullptr) {
        const auto version = content::war_room_version(*user);
        if (!version.empty()) {
            const auto* bundle = oa::data::content_bundles::find_bundle(content::war_room_package);
            const auto folder =
                oa::platform::path_to_utf8(content::expansion_folder(*user, *bundle));
            rover_session_set_expansion_folder(folder.c_str());
            const std::string marker(bundle->files.front().copy_name);
            std::cout << "War Room: using Boneyards version " << version << " from "
                      << rover_session_placed_path(marker.c_str()) << '\n';
        }
    }

    if (!config_.replay_file.empty() && !install_replay(error))
        return false;

    *rover_session() = RoverSession{};
    service_ = rover_session_service(oa::rover::kingdoms_profile());

    events_ = ServiceEvents{};
    events_.user = this;
    events_.login_status = [](void* user, const char* text) {
        static_cast<WarRoomSession*>(user)->on_login_status(text);
    };
    // Only a failed connection attempt belongs in the login console.
    // The line is one row, so a check can tell it from a service that says nothing.
    events_.notice = [](void* user, const char* text) {
        if (text == nullptr || text[0] == '\0')
            return;
        auto* session = static_cast<WarRoomSession*>(user);
        if (session->status_.record.level == SessionLevel::disconnected) {
            session->status_.last_status = text;
            session->disconnect_pending_ = true;
        } else
            session->on_login_status(text);
        std::string line(text);
        for (char& letter : line) {
            if (letter == '\n' || letter == '\r')
                letter = ' ';
        }
        std::cout << "War Room: " << line << '\n' << std::flush;
    };
    events_.battle_active = [](void*) {
        return oa::kingdoms::netgame::launch::net_get_online_launch_block()->from_service != 0;
    };
    events_.battle_message = [](void* user, const char* text) {
        auto& session = *static_cast<WarRoomSession*>(user);
        session.status_.last_status = text;
        ++session.battle_lines_;
        session.disconnect_pending_ = true;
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
    events_.territory_answer = [](void* user, const oa::boneyards::ServiceAnswer* answer) {
        static_cast<WarRoomSession*>(user)->on_territory_answer(answer);
    };
    events_.house_answer = [](void* user, const oa::boneyards::ServiceAnswer* answer) {
        static_cast<WarRoomSession*>(user)->house_answers_.push_back(*answer);
    };
    events_.file_arrived = [](void* user, const char* url, const char* path, int32_t status) {
        static_cast<WarRoomSession*>(user)->on_file_arrived(url, path, status);
    };
    bind_battles();
    service_.set_events(service_.user, &events_);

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
    const oa::AssetStore* const files =
        config_.files.store != nullptr ? config_.files.store(config_.files.context) : nullptr;
    if (files != nullptr || !config_.install_dir.empty()) {
        std::string territory_error;
        if (files != nullptr
                ? kingdoms_crusades::load_crusades_data(*files, &territories_, &territory_error)
                : kingdoms_crusades::load_crusades_data(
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
    html::page_fonts_follow(config_.follow_faces);
    houses_.set_crests(&territories_.crests);
    houses_.set_profiles(&profiles_);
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
    return true;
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
    // Each entry is told anew who holds what; the map waits for that.
    if (!territories_.map.entered)
        territories_.map.owners_known = false;
    // The map asks for the numbers of the land it opens on before entering.
    // The first owners' list can then move it to another land.
    if (territories_.map.owners_known)
        show_contested_land();
    else
        (void)select_territory(selected_territory_);
    if (!territories_.map.entered) {
        // A new war may offer no address for Darien History.
        territories_.map.darien_id.clear();
        return service_.enter_metagame(service_.user);
    }
    return request_overview();
}

bool WarRoomSession::in_crusades() const noexcept {
    // The Crusades' war room stands even when the service never confirms the entry.
    return crusades_war_ || territories_.map.entered;
}

bool WarRoomSession::selected_contested() const {
    return territories_.map.territories[static_cast<std::size_t>(selected_territory_)].owner ==
           kingdoms_crusades::Owner::contested;
}

void WarRoomSession::show_contested_land() {
    // The map opens without its files too, and then has no territory to show.
    if (territories_.map.territories.empty())
        return;
    if (!selected_contested())
        if (const int found =
                kingdoms_crusades::contested_territory(territories_.map, selected_territory_);
            found >= 0) {
            selected_territory_ = found;
            meta_.follow_contest();
        }
    (void)select_territory(selected_territory_);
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

namespace {

/// Prints what a territory's page is told of its past or of the fight for it.
void print_territory_page(const oa::boneyards::ServiceAnswer& answer) {
    std::cout << "War Room: " << answer.command;
    for (const auto& field : answer.fields)
        if (field.key != "command")
            std::cout << ' ' << field.key << '=' << field.value;
    std::cout << '\n' << std::flush;
}

} // namespace

void WarRoomSession::on_territory_answer(const oa::boneyards::ServiceAnswer* answer) {
    if (answer == nullptr || !status_.territories_loaded)
        return;
    const bool war_was_over = territories_.map.war_over;
    const bool owners_were_known = territories_.map.owners_known;
    kingdoms_crusades::apply_answer(&territories_, *answer);
    profiles_.add_page_fields(kingdoms_ui_screens_by_misc::answer_fields(territories_, *answer));
    if (answer->command == "terr_hist" || answer->command == "terr_recon")
        print_territory_page(*answer);
    if (!war_was_over)
        (void)movies_.open_end_of_war(territories_);
    movies_.follow_war(territories_.map);
    battles_.set_crusades(in_crusades());
    std::string_view result;
    for (const auto& field : answer->fields)
        if (field.key == "result")
            result = field.value;
    if (answer->command == "metagame_enter_conf" && !territories_.map.territories.empty())
        on_crusades_entry(result);
    else if (
        answer->command == "terr_allegiance" && crusades_asked_ && !crusades_war_ &&
        (!owners_were_known || !selected_contested())
    )
        show_contested_land();
    else if (answer->command == "metagame_leave_conf" && result == "1")
        status_.crusades_notice = "Could not logout of metagame. Please try again later";
    if (in_meta_ && answer->command == "metagame_enter_conf")
        meta_.set_notice(status_.crusades_notice, status_.crusades_anew, result == "2");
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
    // A login that names no server reaches none, so it goes to the one the list selects.
    if (named.server_name == nullptr || named.server_name[0] == '\0')
        named.server_name = rover_session_selected_server();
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
    const bool film_closed = movies_.map_wanted();
    const bool leave_movie = movies_.war_room_wanted();
    // The film was the last of the war that ended.
    if (film_closed || leave_movie)
        territories_.map.war_over = territories_.map.honor_won = territories_.map.war_begun = false;
    const bool crusades_pressed =
        status_.open && (console_.takes_crusades() || map_pressed || film_closed);
    if (crusades_pressed && in_meta_) {
        meta_.show_again();
        show_contested_land();
        if ((crusades_war_ || film_closed) && !territories_.map.territories.empty())
            (void)request_overview();
        leave_gathering_for_crusades();
        crusades_war_ = false;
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
        actions.show_history = [](void* user) {
            auto& session = *static_cast<WarRoomSession*>(user);
            (void)session.movies_.open_replay(session.territories_);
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
        leave_gathering_for_crusades();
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
    if (leave_movie)
        (void)leave_crusades();
    if ((in_meta_ && meta_.war_room_wanted()) || leave_movie) {
        if (in_meta_)
            close_meta();
        reopen_console(false);
    }
    if (std::exchange(battle_over_, false) && status_.open)
        reopen_console(crusades_war_);
    movies_.pump(clock_ms);
}

void WarRoomSession::leave_gathering_for_crusades() {
    console_.leave_gathering();
    // The way back leads to the default gathering, not to the last one.
    console_.forget_gathering();
}

void WarRoomSession::battle_left() noexcept {
    if (!std::exchange(in_battle_, false))
        return;
    if (!battle_id_.empty())
        (void)rover_call_send_left_game(battle_area_, battle_id_.c_str());
    battle_id_.clear();
    battle_rules_.reset();
    battle_over_ = true;
}

namespace {

/// What Kingdoms says when a battle or its report is refused.
constexpr oa::app::DataWords kWarRoomWords{
    .mod = "Switch your mod off. The War Room launches and reports battles only on Kingdoms and "
           "The Iron Plague.",
    .mutators = "The Boneyards launches and reports games only without mutators. Turn the mutators "
                "off to play in the Boneyards.",
    .developer = "Developer Mode changes the rules of this battle. Turn Developer Mode off in "
                 "Settings › Developer.",
    .overrides = "Developer Mode changes the rules of this battle. Turn Developer Mode off in "
                 "Settings › Developer.",
    .enhanced = "Turn Enhanced Mode off to play in the War Room.",
    .unreadable = "The War Room could not check the game files and rules.",
    .file = "{file} in {folder} is not one of Kingdoms' own files. Leave the War Room and repair "
            "it in Settings › Game Content.",
};

/// Reads the rules a battle beginning now plays: the mod, the mutators,
/// Enhanced Mode and Developer Mode's changes.
///
/// @param config the session's configuration
/// @return the rules, without the game's files
oa::app::DataFacts battle_rules(const SessionConfig& config) {
    namespace profiles = oa::data::mod_profile;
    oa::app::DataFacts facts{.words = kWarRoomWords};
    facts.options.game = profiles::kingdoms_base_game_id;
    // Nothing says then what the battle plays.
    if (config.services == nullptr) {
        facts.unreadable = true;
        return facts;
    }
    try {
        if (config.loadout.read)
            config.loadout.read(config.loadout.context, facts.mod_folder, facts.mutator_count);
        const auto* profile = config.services->request.profile;
        const auto settings = oa::ui::settings::active_settings(*config.services);
        facts.enhanced_mode = settings.enhanced_mode;
        facts.developer_mode = settings.developer_mode;
        if (facts.developer_mode) {
            facts.options.accept_unimplemented_hacks = true;
            facts.options.overrides = settings.hack_overrides;
            if (profile && facts.options.overrides.empty()) {
                const auto saved = oa::platform::preferences::load(*profile);
                const auto key = oa::platform::kingdoms().hack_overrides_key;
                if (const auto it = saved.find(std::string(key)); it != saved.end())
                    facts.options.overrides =
                        profiles::read_overrides(it->second, facts.options.game);
            }
        }
    } catch (const std::exception&) {
        facts.unreadable = true;
    }
    return facts;
}

/// Judges a battle's rules with the game's files as they are now.
///
/// @param facts the battle's rules
/// @param config the session's configuration
/// @param use a launch or a report
/// @return whether the battle counts, with the reason when it does not
oa::app::DataVerdict
battle_verdict(oa::app::DataFacts facts, const SessionConfig& config, oa::app::DataUse use) {
    try {
        if (config.services != nullptr) {
            const auto folder = oa::platform::path_from_utf8(config.install_dir);
            const auto problem = config.services->entry_files(folder, false);
            facts.stock_file = problem.file;
            facts.stock_folder = oa::platform::path_to_utf8(problem.folder);
        }
    } catch (const std::exception&) {
        facts.unreadable = true;
    }
    return oa::app::boneyards_data_verdict(facts, use);
}

} // namespace

bool WarRoomSession::permit_start() {
    if (in_battle_)
        battle_rules_ = battle_rules(config_);
    return permit_report();
}

bool WarRoomSession::permit_report() {
    if (!in_battle_)
        return false;
    const auto verdict = battle_verdict(
        battle_rules_ ? *battle_rules_ : battle_rules(config_), config_, oa::app::DataUse::report
    );
    if (verdict.allowed)
        return true;
    battles_.tell(verdict.message);
    battle_left();
    return false;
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
    for (const oa::boneyards::ServiceAnswer& reply : std::exchange(house_answers_, {})) {
        profiles_.take(reply);
        houses_.take(reply);
    }
    if (const auto standing = houses_.takes_standing())
        console_.set_standing(*standing);
    // An invitation waits until the player is at a console, and the console has
    // been shown: what was open before it would stay on the screen else.
    const std::string_view front = dialogue().screen();
    const bool at_console = !in_battle_ && (front == "bywarconsole" || front == "bymetawarconsole");
    if (std::exchange(at_console_, at_console) && at_console)
        houses_.show_invitation();
    const std::size_t members = houses_.member_count();
    const std::string leader = houses_.leader_name();
    if (members != 0 && (members != house_members_ || leader != house_leader_))
        std::cout << "War Room: house members " << members << " (leader " << leader << ").\n"
                  << std::flush;
    house_members_ = members;
    house_leader_ = leader;
    for (ReplaySent sent{}; rover_replay_sent(replay_requests_, &sent); ++replay_requests_)
        if (std::ranges::any_of(kPrintedRequests, [&](std::string_view command) {
                return std::string_view(sent.text).find(command) != std::string_view::npos;
            }))
            std::cout << "War Room: house request received " << sent.text << ".\n" << std::flush;
}

void WarRoomSession::on_launch(const LaunchReport* launch) {
    if (launch == nullptr)
        return;
    battles_.on_launch(*launch);
    if (launch->result != 0)
        return;
    const auto verdict = battle_verdict(battle_rules(config_), config_, oa::app::DataUse::launch);
    if (!verdict.allowed) {
        battles_.tell(verdict.message);
        if (launch->game_id && *launch->game_id)
            (void)rover_call_send_left_game(launch->area_id, launch->game_id);
        return;
    }
    std::string notice;
    if (oa::boneyards::kingdoms_launch::note_launch(
            *launch,
            oa::boneyards::current_overlay_launch(),
            {status_.record.user_name, in_crusades(), battles_.iron_plague()},
            &notice
        )) {
        // The player is in the battle room now, and comes back when it closes.
        console_.leave_gathering();
        battle_id_ = launch->game_id ? launch->game_id : "";
        battle_area_ = launch->area_id;
        battle_rules_.reset();
        in_battle_ = true;
    } else if (!notice.empty())
        battles_.tell(std::move(notice));
}

void WarRoomSession::leave() {
    oa::boneyards::kingdoms_launch::finish_launch();
    oa::boneyards::kingdoms_launch::drop_launch();
    if (!status_.open)
        return;
    shell_.close();
    console_.close();
    console_.forget_gathering();
    battle_left();
    battle_over_ = false;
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
    html::page_fonts_follow(nullptr);
    html::page_fonts_set_directory(nullptr);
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
    console_.leave_gathering();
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
    if (alert.invitation != nullptr) {
        houses_.invited(*alert.invitation, alert.text);
        return;
    }
    if (alert.kind == static_cast<int32_t>(AlertKind::message_box))
        houses_.members_may_differ();
    if (!contents_.is_open())
        console_.alert(alert);
    else if (alert.kind == static_cast<int32_t>(AlertKind::message_box) && alert.text != nullptr)
        contents_.tell(alert.text);
}

void WarRoomSession::reopen_console(bool crusades, bool on_battles) {
    // Each way between the Crusades and the War Room builds the console
    // again, with the panels and welcome of the one entered.
    console_.leave_gathering();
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
        console_.tell_of_crusades(territories_.markers);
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
    events_.intel = [](void* user, const char*, const char* text) {
        static_cast<WarRoomSession*>(user)->console_.game_message(text);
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

bool WarRoomSession::take_disconnect(oa::kingdoms::app::WarRoomDisconnect& drop) {
    if (!status_.open || !std::exchange(disconnect_pending_, false))
        return false;
    status_.last_status = worded(status_.last_status);
    drop = {status_.last_status.c_str(), std::exchange(battle_lines_, 0)};
    return true;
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
    // The house answers of a session that has ended are dropped.
    if (record->level == SessionLevel::offline || record->level == SessionLevel::client_active)
        house_answers_.clear();
    // A profile asked for sooner would take the answer the login waits for.
    if (status_.open && record->level == SessionLevel::dossier_loaded) {
        profiles_.set_player(record->user_id);
        houses_.set_player(record->user_id);
        // The console asks for the battles of the gathering it enters.
        if (!std::exchange(battles_open_, true))
            battles_.open(service_, 0);
    }
    if (record->level == SessionLevel::logged_in && !logged_in_reported_) {
        logged_in_reported_ = true;
        console_.request_login_areas(service_);
        shell_.login_granted();
        if (ReplayLogin asked{}; rover_replay_login(&asked))
            std::cout << "War Room: login received for " << asked.name << ".\n";
        std::cout << "War Room: logged in (user " << record->user_id << ").\n" << std::flush;
    } else if (record->level == SessionLevel::dossier_loaded && !dossier_reported_) {
        dossier_reported_ = true;
        store_login_preferences(*record);
        shell_.close();
        std::cout << "War Room: dossier loaded for " << record->user_name << " (user "
                  << record->user_id << ").\n"
                  << std::flush;
        console_.open(service_, *record, profiles_, battles_, gatherings_, houses_);
        if (record->invitation.house_id != 0)
            houses_.invited(record->invitation, nullptr);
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
