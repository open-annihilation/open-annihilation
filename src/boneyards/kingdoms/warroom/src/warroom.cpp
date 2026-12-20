// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms War Room session on the shared Rover client with the Kingdoms
// profile: configures Rover's files, installs an optional Rover replay, opens
// the session, pumps it each frame, and logs out and closes cleanly on leave.
#include "oa/boneyards/kingdoms_warroom.hpp"

#include "oa/base/game_loop.hpp"
#include "oa/boneyards/rover_replay.hpp"
#include "oa/boneyards/rover_session.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/system.hpp"
#include "oa/platform/text_font.hpp"
#include "oa/rover/profile.hpp"

#include <cstddef>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>

namespace oa::boneyards::kingdoms_warroom {
namespace {

/// Guest account name used when an offline replay runs without OA_BY_USER.
constexpr const char* kReplayDefaultUser = "oa_check";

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
    return true;
}

bool WarRoomSession::install_replay(std::string* error) {
    char reason[0x200] = {};
    if (!rover_replay_install(config_.replay_file.c_str(), reason, sizeof reason)) {
        if (error != nullptr)
            *error = std::string("--boneyards-replay: ") + reason;
        return false;
    }
    status_.replay_installed = true;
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
    logged_in_reported_ = false;
    dossier_reported_ = false;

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
    events_.session_changed = [](void* user, const SessionRecord* record) {
        static_cast<WarRoomSession*>(user)->on_session_changed(record);
    };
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
    profiles_.set_font_folder(
        oa::platform::path_to_utf8(oa::platform::text_font::bundled_font_directory())
    );
    profiles_.bind(&service_);
    const oa::rover::GameProfile& profile = oa::rover::active_profile();
    std::cout << "War Room: session opened (port " << profile.default_yard_port << ", service "
              << (profile.houses_service_name != nullptr ? profile.houses_service_name : "")
              << ").\n"
              << std::flush;

    if (status_.replay_installed) {
        const std::string user =
            oa::platform::environment_value("OA_BY_USER").value_or(kReplayDefaultUser);
        const std::string password = oa::platform::environment_value("OA_BY_PASSWORD").value_or("");
        const LoginRequest request{user.c_str(), password.c_str(), false, nullptr};
        (void)login(request);
    }
    return true;
}

ServiceResult WarRoomSession::login(const LoginRequest& request) {
    if (!status_.open || service_.login == nullptr)
        return ServiceResult::not_connected;
    logged_in_reported_ = false;
    dossier_reported_ = false;
    return service_.login(service_.user, &request);
}

void WarRoomSession::pump(uint32_t clock_ms) {
    if (!status_.open && !status_.closing)
        return;
    clock_ms_ = clock_ms;
    rover_session_note_clock(oa::base::game_loop::scaled_clock(clock_ms, kFrontendClockHz));
    if (service_.pump != nullptr)
        service_.pump(service_.user);
}

void WarRoomSession::leave() {
    if (!status_.open)
        return;
    status_.open = false;
    status_.closing = true;
    profiles_.bind(nullptr);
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

oa::boneyards::kingdoms_ui_screens_by_profile::ProfileDialogues&
WarRoomSession::profiles() noexcept {
    return profiles_;
}

const SessionStatus& WarRoomSession::status() const noexcept {
    return status_;
}

void WarRoomSession::on_login_status(const char* text) {
    if (text != nullptr)
        status_.last_status = text;
}

void WarRoomSession::on_session_changed(const SessionRecord* record) {
    if (record == nullptr)
        return;
    status_.record = *record;
    // A profile asked for sooner would take the answer the login waits for.
    if (status_.open && record->level == SessionLevel::dossier_loaded)
        profiles_.set_player(record->user_id);
    if (record->level == SessionLevel::logged_in && !logged_in_reported_) {
        logged_in_reported_ = true;
        std::cout << "War Room: logged in (user " << record->user_id << ").\n" << std::flush;
    } else if (record->level == SessionLevel::dossier_loaded && !dossier_reported_) {
        dossier_reported_ = true;
        std::cout << "War Room: dossier loaded for " << record->user_name << " (user "
                  << record->user_id << ").\n"
                  << std::flush;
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
