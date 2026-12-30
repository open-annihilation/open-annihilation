// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' War Room extension and its session on the shared Rover client
// with the Kingdoms profile. Opens a session when the player selects the War
// Room control on the connection screen, pumps it each frame and closes it
// (logging out first while logged in) when the player leaves.
#pragma once

#include "boneyards_data.hpp"
#include "oa/app/shell/extension.hpp"
#include "oa/boneyards/html_scripts.hpp"
#include "oa/boneyards/kingdoms_crusades.hpp"
#include "oa/boneyards/kingdoms_crusades_movies.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_battles.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_gatherings.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_houses.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_nni.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_profile.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_meta.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_shell.hpp"
#include "oa/boneyards/kingdoms_ui_screens_by_war.hpp"
#include "oa/boneyards/kingdoms_warroom/front_dialogue.hpp"
#include "oa/boneyards/screens/profile.hpp"
#include "oa/boneyards/service.hpp"
#include "oa/kingdoms/app/extension.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::boneyards::kingdoms_warroom {

/// The file in the player's folder that keeps what the Boneyards remember
/// between sessions, in the preferences store's form. Each value's key is
/// kBoneyardsSettingPrefix and the game's own name for it.
inline constexpr const char* kBoneyardsSettingsFile = "warroom.conf";
/// What starts the key of each remembered Boneyards value.
inline constexpr const char* kBoneyardsSettingPrefix = "open-annihilation.kingdoms.boneyards.";

/// Paths and test options passed to the War Room session.
struct SessionConfig {
    std::string install_dir{}; ///< UTF-8 path to the Kingdoms installation folder
    /// UTF-8 path to the player's own folder, which keeps the last login; empty keeps none
    std::string player_folder{};
    std::string server_list{}; ///< server list path, or a host with or without ":9120"
    std::string replay_file{}; ///< UTF-8 Rover replay file for offline checks
    oa::kingdoms::app::WarRoomLoadoutHooks loadout{};
    /// The files of the game being played, read after the player's own copy.
    /// Without them the War Room reads the installation folder.
    oa::kingdoms::app::GameFilesHook files{};
    /// Keeps a page's faces those of the language shown; null for none.
    oa::boneyards::html::FollowFaces follow_faces{};
    /// What the engine does for the game: its settings, its shared folder and
    /// the check of its files. Without them no battle counts.
    oa::ui::game_switch::GameServices* services{};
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
    /// events, activates the client and shows the update console, whose pass
    /// the pumps play into the login console, where the player logs in.
    /// Calling open() while already open is a no-op and returns true.
    ///
    /// @param[out] error populated with the reason on failure; may be null
    /// @return true when the session is open
    [[nodiscard]] bool open(std::string* error = nullptr);

    /// Submits a login request on an open session.
    ///
    /// @param request account credentials and the server's location; without one
    ///     the login goes to the server the list selects
    /// @return service result; not_connected when the session is not open
    [[nodiscard]] oa::boneyards::ServiceResult login(const oa::boneyards::LoginRequest& request);

    /// Pumps the shared Rover session for one frame.
    ///
    /// Tells Rover the frontend clock, thirty units a second, and runs the
    /// service pump while the session is open or waiting for logout
    /// completion. Plays one frame of the update console's pass.
    ///
    /// @param clock_ms the game's running clock, in milliseconds
    void pump(uint32_t clock_ms);

    /// Closes the War Room session on leave.
    ///
    /// While logged in, sends logout through the shared service and waits for
    /// the logout callback on subsequent pumps; otherwise releases immediately.
    void leave();

    /// Takes the news that the player has left a battle the War Room launched.
    /// The next pump builds the console again, which goes back to the gathering
    /// the battle was hosted or joined in. Without such a battle it does nothing.
    void battle_left() noexcept;

    /// Keeps the rules the launched battle begins with, which its reports are
    /// judged on until it ends, and leaves the battle on refusal.
    ///
    /// @return true when the battle may send its settings
    [[nodiscard]] bool permit_start();

    /// Judges the rules the active battle began with and the game's files as
    /// they are now, and leaves the battle on refusal. A setting changed while
    /// the battle is played counts from the next one.
    ///
    /// @return true while this battle may send its scores
    [[nodiscard]] bool permit_report();

    /// Finishes any pending logout and uninstalls any installed replay.
    void shutdown();

    /// Returns the dialogues over a player's profile and one's own.
    ///
    /// They open only while the session is open, and leaving closes them.
    ///
    /// @return the session's profile dialogues
    [[nodiscard]] oa::boneyards::kingdoms_ui_screens_by_profile::ProfileDialogues&
    profiles() noexcept;

    /// Returns the session's movie screens.
    ///
    /// @return the movie dialogues
    [[nodiscard]] oa::boneyards::kingdoms_crusades_movies::MovieDialogues& movies() noexcept;

    /// Takes the notice of a lost service connection once.
    ///
    /// @param[out] drop the words to show and how often to print them in a battle room
    /// @return true when a notice was waiting
    bool take_disconnect(oa::kingdoms::app::WarRoomDisconnect& drop);

    /// Returns the current session status.
    ///
    /// @return session status snapshot
    [[nodiscard]] const SessionStatus& status() const noexcept;

    /// Returns the War Room console, open from the dossier's arrival until leave().
    ///
    /// @return the console, which the session passes what the client reports
    [[nodiscard]] kingdoms_ui_screens_by_war::WarConsole& console() noexcept;

    /// Returns what the game's screens show: the update and login consoles
    /// until the dossier comes, then the War Room console, under the battles,
    /// the gathering dialogues, the houses and the profiles that open over it.
    /// In the Crusades it is their map, under the pages about its territories.
    /// The news and the online help stand in place of either.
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
    /// one, asks for its numbers and asks to enter. The confirmation comes as the session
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

    /// Reads a value the Boneyards remember between sessions.
    ///
    /// @param name the game's name for it, such as BYLastDarien
    /// @return the value; empty when none is kept, the session has no
    ///     player's folder or the file cannot be read
    [[nodiscard]] std::string boneyards_value(std::string_view name) const;

    /// Remembers a Boneyards value between sessions, keeping the file's other
    /// values.
    ///
    /// @param name the game's name for it
    /// @param value what to keep
    /// @return false when the session has no player's folder or the file
    ///     cannot be written
    bool store_boneyards_value(std::string_view name, std::string_view value);

    /// Returns the process's War Room session owned by the Kingdoms extension.
    ///
    /// @return the War Room session
    [[nodiscard]] static WarRoomSession& instance() noexcept;

  private:

    /// Remembers the territory selected and closes the meta console.
    void close_meta();
    /// Leaves the gathering as the map of the Crusades opens. The War Room is
    /// entered anew after it.
    void leave_gathering_for_crusades();
    /// Builds the War Room console again, on the Crusades' panels or the War Room's.
    ///
    /// @param crusades true for the Crusades' war room, in the chat area of
    ///     the territory selected
    /// @param on_battles true to open it on the battles
    void reopen_console(bool crusades, bool on_battles = false);
    /// Opens the news or the online help in place of the War Room console, or
    /// over the map of Darien, which stays underneath.
    ///
    /// @param kind which one
    void open_contents(kingdoms_ui_screens_by_nni::ContentsKind kind);
    /// Opens the console of pages a button led to, does what the one open asks
    /// and prints the list and the page it shows.
    ///
    /// @return true when the player asked for the map of Darien
    bool pump_contents();
    /// Shows a system alert over the console showing.
    ///
    /// @param alert the alert
    void on_alert(const oa::boneyards::AlertReport& alert);
    /// Tells of the Crusades in the console's message box, once for a player
    /// whose settings can remember it.
    void tell_of_crusades();
    /// Passes the console the answer to entering a gathering. In the Crusades'
    /// war room its territory is selected and remembered for the next visit.
    ///
    /// @param result 0 when the player is in it
    void on_room_entered(int32_t result);
    /// Keeps a launch reply's result and refusal text, and stores an
    /// accepted launch with this session's login name.
    ///
    /// @param launch the launch reply; ignored when null
    void on_launch(const oa::boneyards::LaunchReport* launch);
    /// Records the latest login status text reported by Rover.
    ///
    /// @param text status line; ignored when null
    void on_login_status(const char* text);
    /// Updates session status and prints lifecycle lines on session transitions.
    ///
    /// @param record latest session record; ignored when null
    void on_session_changed(const oa::boneyards::SessionRecord* record);
    /// Returns the login settings backed by this player's War Room preferences.
    screens::SettingsStore login_settings();
    /// Reads the name and BetaLoginUX the last login kept in the player's folder.
    void read_login_preferences();
    /// Keeps the dossier's name and the account's BetaLoginUX in the player's folder.
    ///
    /// @param record session record the dossier filled
    void store_login_preferences(const oa::boneyards::SessionRecord& record);
    /// Passes the console the client's reports of gatherings, members, chat and alerts.
    void bind_console();
    /// Opens a page about a territory over the meta console.
    ///
    /// @param index place of the territory in the map
    /// @param page which page
    void show_territory_page(int index, kingdoms_ui_screens_by_meta::TerritoryPage page);
    /// Applies one Crusades answer to the held territory map, gives it to the
    /// page open about a territory, and goes on with the entry once it is
    /// confirmed.
    ///
    /// @param answer territory answer; ignored when null or not loaded
    void on_territory_answer(const oa::boneyards::ServiceAnswer* answer);
    /// Hands a finished download to the movie viewer and the console of pages.
    ///
    /// @param url address fetched
    /// @param path file it was saved to
    /// @param status fetch status
    void on_file_arrived(const char* url, const char* path, int32_t status);
    /// Takes the entry confirmation: tells the player, then asks for the
    /// overview and the selected territory's numbers unless the entry was refused.
    ///
    /// @param result what the confirmation says: "1" refuses, "2" warns
    void on_crusades_entry(std::string_view result);
    /// Tells whether the player is in the Crusades: in their war room, or
    /// confirmed by the service.
    [[nodiscard]] bool in_crusades() const noexcept;
    /// Tells whether no side holds the selected territory.
    [[nodiscard]] bool selected_contested() const;
    /// Asks for the numbers of the territory the map shows. When a side holds
    /// it, the next contested one is selected first and the map goes there.
    void show_contested_land();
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
    /// Binds the service's five battle events to the battle dialogues.
    void bind_battles();
    /// Gives the house screens and the choice of a side the answers of this pump,
    /// and prints the members of the house showing and the changes of a member
    /// or a side a replay received.
    void pump_houses();

    SessionConfig config_{};
    SessionStatus status_{};
    kingdoms_crusades::CrusadesData territories_{}; ///< territory map and its answers
    CrusadesVisit last_visit_{};                    ///< the visit enter_crusades was given
    int selected_territory_{};                      ///< place of the selected territory
    std::size_t replay_seen_{};                     ///< the replay's requests already looked at
    bool crusades_asked_{false}; ///< true from asking to enter until asking to leave
    oa::boneyards::BoneyardsService service_{};
    oa::boneyards::ServiceEvents events_{};
    oa::boneyards::kingdoms_ui_screens_by_profile::ProfileDialogues profiles_{};
    oa::boneyards::kingdoms_crusades_movies::MovieDialogues movies_{}; ///< movie screens
    oa::boneyards::kingdoms_ui_screens_by_battles::BattleDialogues battles_{};
    kingdoms_ui_screens_by_war::WarConsole console_{};
    kingdoms_ui_screens_by_gatherings::Gatherings gatherings_{};
    kingdoms_ui_screens_by_houses::HouseDialogues houses_{};
    kingdoms_ui_screens_by_meta::MetaConsole meta_{};
    /// The pages about the territories over the meta console, whose map stays drawn.
    FrontDialogue meta_front_{profiles_, meta_, FrontDialogue::Pictures::both};
    bool in_meta_{};      ///< the player is in the Crusades
    bool crusades_war_{}; ///< the Crusades' war room stands over the meta console
    FrontDialogue over_console_{battles_, console_}; ///< a battle's dialogues over the console
    /// The gathering dialogues over the battles and the console.
    FrontDialogue gathering_front_{gatherings_, over_console_};
    /// The house screens over those, which the Crusades' war room opens.
    FrontDialogue house_front_{houses_, gathering_front_};
    FrontDialogue front_{profiles_, house_front_};
    kingdoms_ui_screens_by_nni::ContentsConsole contents_{};
    /// The profile being edited over the news, whose page stays drawn.
    FrontDialogue contents_front_{profiles_, contents_, FrontDialogue::Pictures::both};
    bool editing_profile_{};      ///< it was opened from there
    std::string contents_list_{}; ///< the list of headlines last printed
    std::string contents_page_{}; ///< the page last printed
    /// The update and login consoles, before any of the others.
    kingdoms_ui_screens_by_shell::ShellDialogue shell_{};
    FrontDialogue shell_front_{shell_, front_};
    uint32_t battle_area_{};
    std::string battle_id_{}; ///< kept until the service hears that the player left
    /// The rules the battle began with; none before it begins.
    std::optional<oa::app::DataFacts> battle_rules_{};

    int32_t beta_login_ux_{};   ///< BetaLoginUX of the last login, 0 or 1
    std::string login_name_{};  ///< name of the last login; empty for none
    bool battles_open_{};       ///< the battles window has been opened this session
    bool in_battle_{};          ///< the player is in a launched battle or its room
    bool battle_over_{};        ///< the player has left a launched battle since the last pump
    std::string server_list_{}; ///< the list config_.server_list resolved to
    uint32_t clock_ms_{};       ///< the clock the last pump was given

    /// The house answers of this pump, handled after its other events.
    std::vector<oa::boneyards::ServiceAnswer> house_answers_{};
    std::size_t house_members_{};   ///< members of the house last printed
    std::string house_leader_{};    ///< its leader
    bool at_console_{};             ///< a War Room console was in front at the last pump
    std::size_t replay_requests_{}; ///< requests of the replay already looked at
    bool logged_in_reported_{false};
    bool dossier_reported_{false};
    bool disconnected_reported_{false};
    bool disconnect_pending_{};
    uint32_t battle_lines_{};
};

/// Hands a Kingdoms extension table the War Room and its options.
///
/// @param[out] table zeroed Kingdoms extension table to populate
void fill_kingdoms_extension(oa::kingdoms::app::Extension* table);

/// Fills a shell extension table: Kingdoms observes --boneyards-replay and
/// --boneyards-server without consuming them from other extensions, and the
/// War Room session is configured as a run starts and shut down as it ends.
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
