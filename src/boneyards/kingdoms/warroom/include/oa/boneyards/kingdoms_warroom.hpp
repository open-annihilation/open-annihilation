// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' War Room extension and its session on the shared Rover client
// with the Kingdoms profile. Opens a session when the player selects the War
// Room control on the connection screen, pumps it each frame and closes it
// (logging out first while logged in) when the player leaves.
#pragma once

#include "oa/app/shell/extension.hpp"
#include "oa/boneyards/kingdoms_crusades.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_battles.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_war.hpp"
#include "oa/boneyards/kingdoms_warroom/front_dialogue.hpp"
#include "oa/boneyards/service.hpp"
#include "oa/kingdoms/app/extension.hpp"

#include <cstdint>
#include <string>
#include <string_view>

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
    bool territories_loaded{false};        ///< true once the territory map was loaded
    oa::boneyards::SessionRecord record{}; ///< latest session record reported by Rover
    std::string last_status{};             ///< latest login status line
    /// What the player is told about entering or leaving the Crusades; empty
    /// when nothing.
    std::string crusades_notice{};
    bool crusades_refused{false}; ///< true once the service refused the entry
    bool crusades_anew{false};    ///< true when another war runs than on the last visit
};

/// What the player's settings remember of the last visit to the Crusades.
struct CrusadesVisit {
    int32_t terr_id{};       ///< territory selected last; 0 for none
    std::string darien_id{}; ///< which war it was; empty for none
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

    /// Asks to join a battle of the session's area.
    ///
    /// @param game_id the battle's id
    /// @param password the battle's password, or null for none
    /// @return service result; not_connected when the session is not open
    [[nodiscard]] oa::boneyards::ServiceResult
    join_battle(const char* game_id, const char* password);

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

    /// Returns the shared battle list the session keeps for the area, with
    /// Kingdoms' types and window rules. It opens with the player's dossier
    /// and is released when the session ends. The battle dialogues draw it
    /// through the formatters of the by-battles module.
    ///
    /// @return the session's battle list
    [[nodiscard]] oa::boneyards::screens::BattleList& battles() noexcept;

    /// Returns the notice shown when a battle went away while a panel was
    /// open, or an empty string.
    ///
    /// @return the notice text
    [[nodiscard]] const std::string& battle_notice() const noexcept;

    /// Returns how often the battle list's panels opened, closed or swapped.
    ///
    /// @return the panel change count since the list opened
    [[nodiscard]] uint32_t battle_panels_revision() const noexcept;

    /// Returns the result of the last host or join reply, or 0 while none
    /// has arrived. A refusal's text is `launch_refusal_text` of this value.
    ///
    /// @return the launch reply's result
    [[nodiscard]] int32_t last_launch_result() const noexcept;

    /// Returns the text of the last launch refusal, or an empty string while
    /// the last host or join was accepted or none has arrived.
    ///
    /// @return the refusal text
    [[nodiscard]] const std::string& last_launch_text() const noexcept;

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

    /// Returns the War Room console, open from the dossier's arrival until leave().
    ///
    /// @return the console, which the session passes what the client reports
    [[nodiscard]] kingdoms_ui_screens_by_war::WarConsole& console() noexcept;

    /// Returns what the game's screens show: the console, under the profiles that open over it.
    ///
    /// @return the one dialogue of the session
    [[nodiscard]] oa::kingdoms::ui::screens_multiplayer::WarRoomDialogue& dialogue() noexcept;

    /// Returns the territory map loaded for this session.
    ///
    /// The map is loaded from the installation when the session opens and
    /// refreshed by the answers of the Crusades service that arrive while it
    /// pumps. Opening the session asks the service for nothing.
    ///
    /// @return the territory data; empty when it was not loaded
    [[nodiscard]] const kingdoms_crusades::CrusadesData& territories() const noexcept;

    /// Enters the Crusades, as their console does when it opens.
    ///
    /// Selects the territory of the last visit, or the liveliest contested
    /// one, and asks to enter. The confirmation arrives while the session
    /// pumps: a refused entry tells the player so in
    /// SessionStatus::crusades_notice, and any other asks for the overview.
    /// Once entered, a further call selects the territory and asks for the
    /// overview at once.
    ///
    /// @param last what the player's settings remember of the last visit
    /// @return service result; not_connected when the session is not open or
    ///     holds no territories
    [[nodiscard]] ServiceResult enter_crusades(const CrusadesVisit& last);

    /// Asks to leave the Crusades; the War Room session stays open.
    ///
    /// The confirmation arrives while the session pumps. When it says the
    /// leave did not succeed, the player stays in and is told so in
    /// SessionStatus::crusades_notice.
    ///
    /// @return service result; not_connected when the entry was not asked for
    [[nodiscard]] ServiceResult leave_crusades();

    /// Selects a territory of the map and asks for its status.
    ///
    /// @param index place of the territory in the map
    /// @return service result; failed when the map has no such territory
    [[nodiscard]] ServiceResult select_territory(int index);

    /// Returns the place of the selected territory in the map.
    ///
    /// @return the index; 0 before a selection
    [[nodiscard]] int selected_territory() const noexcept;

    /// Asks the Crusades service for one territory's information.
    ///
    /// The kind is "overview", "status", "history", "mapinfo" or "recon". The
    /// answer arrives while the session pumps and refreshes the territory.
    ///
    /// @param terr_id territory asked about
    /// @param kind kind of information asked for
    /// @return service result; not_connected when the session is not open
    [[nodiscard]] ServiceResult request_territory(int32_t terr_id, const char* kind);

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
    /// Passes the console the client's reports of gatherings, members, chat and alerts.
    void bind_console();
    /// Applies one Crusades answer to the held territory map, and goes on
    /// with the entry once it is confirmed.
    ///
    /// @param answer territory answer; ignored when null or not loaded
    void on_territory_answer(const oa::boneyards::TerritoryAnswer* answer);
    /// Takes the entry confirmation: tells the player, then asks for the
    /// overview unless the entry was refused.
    ///
    /// @param result what the confirmation says: "1" refuses, "2" warns
    void on_crusades_entry(std::string_view result);
    /// Asks for the overview of the selected territory.
    ///
    /// @return service result
    ServiceResult request_overview();
    /// Installs the configured replay file.
    ///
    /// @param[out] error the option and the reason; may be null
    /// @return false when the file cannot be read
    [[nodiscard]] bool install_replay(std::string* error);
    /// Uninstalls the replay while one is installed.
    void drop_replay();
    /// Binds the service's five battle events to the battle list.
    void bind_battles();
    /// Opens the battle list on the area the login named.
    void open_battles();
    /// Notes that the battle list's panels opened, closed or swapped.
    void on_battle_panels_changed();
    /// Notes the battle that went away while a panel was open.
    ///
    /// @param name the battle's name
    void on_battle_gone(const char* name);

    SessionConfig config_{};
    SessionStatus status_{};
    kingdoms_crusades::CrusadesData territories_{}; ///< territory map and its answers
    CrusadesVisit last_visit_{};                    ///< the visit enter_crusades was given
    int selected_territory_{};                      ///< place of the selected territory
    bool crusades_asked_{false}; ///< true from asking to enter until asking to leave
    oa::boneyards::BoneyardsService service_{};
    oa::boneyards::ServiceEvents events_{};
    oa::boneyards::kingdoms_ui_screens_by_profile::ProfileDialogues profiles_{};
    kingdoms_ui_screens_by_war::WarConsole console_{};
    FrontDialogue front_{profiles_, console_};
    oa::boneyards::screens::BattleList battles_{};
    bool battles_open_{};
    std::string battle_notice_{};
    uint32_t battle_panels_revision_{};
    int32_t last_launch_result_{};
    std::string last_launch_text_{};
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
