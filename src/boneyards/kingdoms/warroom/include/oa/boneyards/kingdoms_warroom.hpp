// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' War Room extension and its session on the shared Rover client
// with the Kingdoms profile. Opens a session when the player selects the War
// Room control on the connection screen, pumps it each frame and closes it
// (logging out first while logged in) when the player leaves.
#pragma once

#include "oa/app/shell/extension.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile.hpp"
#include "oa/boneyards/service.hpp"
#include "oa/kingdoms/app/extension.hpp"

#include <cstdint>
#include <string>

namespace oa::boneyards::kingdoms_warroom {

/// Paths and test options passed to the War Room session.
struct SessionConfig {
    std::string install_dir{};   ///< UTF-8 path to the Kingdoms installation folder
    std::string player_folder{}; ///< UTF-8 path to the player's own folder
    std::string server_list{};   ///< server list path, or a host with or without ":9120"
    std::string replay_file{};   ///< UTF-8 Rover replay file for offline checks
};

/// Current state of the Kingdoms War Room session.
struct SessionStatus {
    bool open{false};                      ///< true while the War Room is open
    bool closing{false};                   ///< true while waiting for logout to finish
    bool replay_installed{false};          ///< true while a Rover replay is installed
    bool logout_requested{false};          ///< true once leave sent logout while logged in
    bool logout_confirmed{false};          ///< true once a replay confirmed the logout request
    oa::boneyards::SessionRecord record{}; ///< latest session record reported by Rover
    std::string last_status{};             ///< latest login status line
};

/// Owns the War Room session on the shared Rover client with the Kingdoms profile.
class WarRoomSession {
  public:

    /// Creates an idle War Room session.
    WarRoomSession();
    /// Shuts down any open session and uninstalls any installed replay.
    ~WarRoomSession();
    WarRoomSession(const WarRoomSession&) = delete;
    WarRoomSession& operator=(const WarRoomSession&) = delete;

    /// Stores the directories, server list and replay file for subsequent opens.
    ///
    /// Resolves the server list and reads the replay file once, so a bad
    /// option is known at start and not when the player opens the War Room. A
    /// refused configuration leaves the session with none.
    ///
    /// @param config session configuration
    /// @param[out] error the option at fault and the reason; may be null
    /// @return false when the server list or the replay cannot be used
    [[nodiscard]] bool configure(const SessionConfig& config, std::string* error = nullptr);

    /// Opens the War Room session on the shared Rover with the Kingdoms profile.
    ///
    /// Configures Rover's files, installs any configured replay file, obtains
    /// the shared service with oa::rover::kingdoms_profile(), binds session
    /// events and activates the client. Calling open() while already open is a
    /// no-op and returns true. When a replay file is configured, starts login
    /// with OA_BY_USER/OA_BY_PASSWORD or the guest check account.
    ///
    /// @param[out] error populated with the reason on failure; may be null
    /// @return true when the session is open
    [[nodiscard]] bool open(std::string* error = nullptr);

    /// Submits a login request on an open session.
    ///
    /// @param request account credentials and optional server location
    /// @return service result; not_connected when the session is not open
    [[nodiscard]] oa::boneyards::ServiceResult login(const oa::boneyards::LoginRequest& request);

    /// Pumps the shared Rover session for one frame.
    ///
    /// Tells Rover the frontend clock, thirty units a second, and runs the
    /// service pump while the session is open or waiting for logout completion.
    ///
    /// @param clock_ms the game's running clock, in milliseconds
    void pump(uint32_t clock_ms);

    /// Closes the War Room session on leave.
    ///
    /// While logged in, sends logout through the shared service and waits for
    /// the logout callback on subsequent pumps; otherwise releases immediately.
    void leave();

    /// Finishes any pending logout and uninstalls any installed replay.
    void shutdown();

    /// Returns the dialogues over a player's profile and one's own.
    ///
    /// They open only while the session is open, and leaving closes them.
    ///
    /// @return the session's profile dialogues
    [[nodiscard]] oa::boneyards::kingdoms_ui_screens_by_profile::ProfileDialogues&
    profiles() noexcept;

    /// Returns the current session status.
    ///
    /// @return session status snapshot
    [[nodiscard]] const SessionStatus& status() const noexcept;

    /// Returns the process's War Room session owned by the Kingdoms extension.
    ///
    /// @return the War Room session
    [[nodiscard]] static WarRoomSession& instance() noexcept;

  private:

    /// Records the latest login status text reported by Rover.
    ///
    /// @param text status line; ignored when null
    void on_login_status(const char* text);
    /// Updates session status and prints lifecycle lines on session transitions.
    ///
    /// @param record latest session record; ignored when null
    void on_session_changed(const oa::boneyards::SessionRecord* record);
    /// Installs the configured replay file.
    ///
    /// @param[out] error the option and the reason; may be null
    /// @return false when the file cannot be read
    [[nodiscard]] bool install_replay(std::string* error);
    /// Uninstalls the replay while one is installed.
    void drop_replay();

    SessionConfig config_{};
    SessionStatus status_{};
    oa::boneyards::BoneyardsService service_{};
    oa::boneyards::ServiceEvents events_{};
    oa::boneyards::kingdoms_ui_screens_by_profile::ProfileDialogues profiles_{};
    std::string server_list_{}; ///< the list config_.server_list resolved to
    uint32_t clock_ms_{};       ///< the clock the last pump was given
    bool logged_in_reported_{false};
    bool dossier_reported_{false};
};

/// Fills a Kingdoms extension table with the War Room hooks.
///
/// @param[out] table zeroed Kingdoms extension table to populate
void fill_kingdoms_extension(oa::kingdoms::app::Extension* table);

/// Fills a shell extension table so Kingdoms observes --boneyards-replay and
/// --boneyards-server without consuming them from other extensions.
///
/// @param[out] table zeroed shell extension table to populate
void fill_shell_extension(oa::app::ShellExtension* table);

} // namespace oa::boneyards::kingdoms_warroom

/// Entry point registered with oa_add_extension(... GAME kingdoms).
///
/// @param[out] table zeroed Kingdoms extension table to populate
void oa_extension_init_kingdoms_warroom(oa::kingdoms::app::Extension* table);

/// Shell entry point registered via SHELL_INIT on oa-boneyards-kingdoms-warroom.
///
/// @param[out] table zeroed shell extension table to populate
void oa_extension_init_kingdoms_warroom_shell(oa::app::ShellExtension* table);
