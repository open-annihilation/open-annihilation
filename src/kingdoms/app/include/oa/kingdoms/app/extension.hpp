// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' extension table. A library linked into the game adds the online
// entry, a lobby launch, a battle hand-over and an end-of-game report
// through these hooks. The build registers it with oa_add_extension
// (cmake/OaExtensions.cmake) and GAME kingdoms:
// void <init>(oa::kingdoms::app::Extension* table). SHELL_INIT on that same
// registration fills the shell table, which is active for the whole process.
// The init here is called only while Kingdoms is running.
//
// The list combines the running extensions by these rules:
// - the first that takes it, asking the last extension in the list first:
//   honours_option, network_available, online_entry, online_dialogue,
//   lobby_launch, take_war_room_launch, war_room_session_named,
//   war_room_launch_notice and take_war_room_disconnect;
// - every extension, in list order: run_paths, online_pump, battle_handover,
//   end_of_game_report, war_room_battle_started, war_room_battle_scores,
//   war_room_launch_ended and war_room_battle_left;
// - every extension, in reverse list order: online_leave and shutdown.
// An extension later in the list builds on those before it. With one
// extension the combined table behaves as that extension's own. A hook no
// running extension fills keeps the game's own behaviour.
//
// The game calls every hook on the thread that runs main(), and passes
// Extension::context back unchanged. The extension owns that context. When
// Kingdoms shuts down, the release function the registration names is called
// with that context, and the hooks are not called again until Kingdoms runs.
// A registration that names no release function keeps the context: the same
// one is restored, without another init, the next time Kingdoms runs.
// Pointers a hook receives are valid for that call only unless its
// documentation says otherwise.
//
// A hook reports a bad call by throwing std::runtime_error. The game calls
// every hook through call_hook (hook_call.hpp), which catches what it throws.
// Every hook here raises: the game throws the hook's message as its own
// error and does not use the hook's answer. When several extensions fill a
// hook, those after the one that threw are not called for that call.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

/// Kingdoms' own table version (Extension). An extension checks
/// oa::kingdoms::app::kingdoms_extension_api_version, its typed copy below,
/// with static_assert. Raise it when a hook here is added, removed or
/// renamed, or its parameters, return, null meaning, call order or error
/// behaviour change.
#define OA_KINGDOMS_EXTENSION_API_VERSION 10

namespace oa::kingdoms::ui::screens_multiplayer {
class WarRoomDialogue;
}

namespace oa::kingdoms::app {

/// OA_KINGDOMS_EXTENSION_API_VERSION, typed.
inline constexpr uint32_t kingdoms_extension_api_version = OA_KINGDOMS_EXTENSION_API_VERSION;

/// What the War Room entry did (offer_war_room).
struct WarRoomEntryResult {
    /// True when an extension opened the War Room.
    bool opened{false};
    /// The sentence the player is told when the War Room stays closed.
    /// Null when it opened.
    const char* notice{};
};

/// The sentence offer_war_room gives when no extension opens the War Room.
/// The connection screen keeps its War Room entry. Opening the War Room is
/// an extension's online_entry. With none, the entry stays on the connection
/// screen and the player is told this.
inline constexpr const char* war_room_not_in_this_build = "The War Room is not in this build.";

/// The sentence offer_war_room gives when an extension refuses without a reason.
inline constexpr const char* war_room_could_not_open = "The War Room could not open.";

/// What an extension does with the War Room entry (Extension::online_entry).
enum class OnlineEntry : uint8_t {
    unavailable, ///< no answer: the next extension is asked; with none, the entry stays
    taken,       ///< the extension opened the War Room
    refused,     ///< the extension has the War Room and could not open it: nobody else is asked
};

/// What an extension does with a lobby launch (Extension::lobby_launch).
enum class LobbyLaunch : uint8_t {
    declined, ///< no launch: the next extension is asked; with none, no lobby starts
    started,  ///< the extension started the lobby
};

/// A dropped connection is announced in the battle room's chat or in a box over the game list.
struct WarRoomDisconnect {
    const char* text{};      ///< valid until the next pump or the session closes
    uint32_t battle_lines{}; ///< how many times to print it in chat, zero for a box
};

/// A battle the War Room has been told to launch (Extension::take_war_room_launch).
/// The texts are valid until the extension is next asked for a launch, told
/// the battle ended, or shut down; the game copies what it keeps.
struct WarRoomLaunch {
    /// True when this machine hosts the battle.
    bool hosting{};
    /// The reply's session name, which the room names the game with. Null when none.
    const char* session{};
    /// The reply's address: the host's address a joiner reaches. Null when none.
    const char* address{};
    /// The reply's password, empty for an open battle. Null when none.
    const char* password{};
    /// The reply's mission text, which names the battle's map. Null when none.
    const char* mission{};
    /// The War Room login name, which names this machine's player. Null when none.
    const char* player_name{};
    /// True when the reply carried a usable overlay.
    bool has_overlay{};
    /// This machine's overlay address when has_overlay is true, first octet first.
    uint8_t overlay_ip[4]{};
    /// The reply's game id, which the score report names. Null when none.
    const char* game_id{};
    /// The planet the launch reply names. 0 when the reply names none.
    uint32_t area_id{};
};

/// How many seats a launched battle can hand to its score report.
inline constexpr int32_t war_room_score_seats = 10;

/// One player of a launched battle as it starts.
struct WarRoomBattlePlayer {
    uint32_t dpid{};
    const char* name{};
    /// The name of the player's side, as the side definitions spell it.
    const char* side{};
    /// The player's team from 1, or 0 for none.
    int32_t team{};
};

/// A launched battle whose host has pressed Play
/// (Extension::war_room_battle_started). Its texts are valid for the call.
struct WarRoomBattleStart {
    /// Only the host reports the rules and players and starts the score clock.
    bool hosting{};
    /// The gathering the launch reply names.
    uint32_t area_id{};
    /// The battle's game id. Null when the launch named none.
    const char* game_id{};
    /// The battle's map.
    const char* mission{};
    /// The options the launch locks, as its reply gives them.
    int32_t lock_options{};
    /// The most players the launch allows.
    int32_t player_limit{};
    /// The most units each player can have.
    int32_t max_units{};
    /// The tournament the launch names, 0 for none.
    int32_t tournament{};
    /// The death of a monarch beats their player.
    bool monarch_death{};
    /// The players start at places drawn by lot.
    bool random_start{};
    /// The battle can be watched.
    bool watching{};
    /// The map is known from the start.
    bool map_revealed{};
    /// The map's own script runs.
    bool map_script{};
    /// Players in `players`.
    int32_t player_count{};
    /// The players in the order of their seats.
    WarRoomBattlePlayer players[war_room_score_seats]{};
    /// The room's clock, valid only for this call. The reporter starts it on
    /// the host after announcing the players. Null when no clock is supplied.
    void* clock_context{};
    void (*start_score_clock)(void* context){};
};

/// One listed seat, read before the battle is released, for its score report.
/// A seat is listed while it is occupied or it has built units.
struct WarRoomScoreSeat {
    uint32_t dpid{};
    int32_t seat{};
    int32_t kills{};
    int32_t losses{};
    uint32_t total_score{};
    int32_t pos_tick{};
    uint32_t peak_units{};
    /// Current Units.
    uint32_t current_units{};
    uint8_t has_pool{};
    double mana_total{};
    double mana_wasted{};
    /// Nonzero while the seat is occupied.
    uint8_t occupied{};
};

/// A buffer the match fills with listed seats before it releases them.
struct WarRoomScoreRead {
    /// Listed seats. Null skips the read.
    WarRoomScoreSeat* seats{};
    /// How many seats `seats` can hold.
    int32_t capacity{};
    /// How many listed seats were copied.
    int32_t count{};
    /// The match's local seat.
    uint8_t local_seat{};
    /// The match's link flags.
    uint16_t link_flags{};
    /// Minus one until the match has a local result.
    int32_t finish_clock{-1};
};

/// What a launched battle's end hands back (Extension::war_room_launch_ended).
struct WarRoomLaunchEnd {
    /// Packets the battle sent or received directly while its route was
    /// installed, as the shared socket layer counts them.
    uint64_t direct_packets{};
    /// The planet the launch reply names. The score report uses it.
    uint32_t area_id{};
    /// The battle's game id. Null when the launch named none. Valid for the call.
    const char* game_id{};
    /// The local seat index.
    uint8_t local_seat{};
    /// The match link flags, including whether the local link was cleared.
    uint16_t link_flags{};
    /// Minus one when the battle ended with no local result. Zero and above
    /// is a result: the winner's machine then sends the final scores.
    int32_t finish_clock{-1};
    /// Listed seats in `seats`.
    int32_t seat_count{};
    /// Listed seats, read before the battle was released.
    WarRoomScoreSeat seats[war_room_score_seats]{};
};

/// What a lobby launch asks an extension to start.
struct LobbyRequest {
    /// Where the lobby is reached. Null when the extension chooses.
    const char* address{};
    /// The player who is launching. Null when the launch names nobody.
    const char* player_name{};
};

/// A battle the game hands to an extension (Extension::battle_handover).
struct BattleHandover {
    /// The map the battle plays. Null when the battle has no map name.
    const char* map_name{};
    /// How many players the battle hands over.
    int32_t players{};
};

/// The end of a battle an extension reports (Extension::end_of_game_report).
struct GameReport {
    /// The map the battle played. Null when the battle had no map name.
    const char* map_name{};
    /// The winning seat, or -1 when the battle names no winner.
    int32_t winner{};
};

/// Reads the loadout selected for a War Room battle, up to shutdown.
struct WarRoomLoadoutHooks {
    void* context{};
    /// Supplies the active mod flag and mutator count. Null means a plain game.
    void (*read)(void* context, bool& mod, uint32_t& mutators){};
};

/// Directories the Kingdoms runtime passes to its extensions at start-up
/// (Extension::run_paths).
struct RunPaths {
    /// UTF-8 path of the Kingdoms installation folder. Null when none.
    const char* install_dir{};
    /// UTF-8 path of the player's own folder. Null when none.
    const char* player_folder{};
    WarRoomLoadoutHooks loadout{};
};

/// Kingdoms' extension table.
///
/// Hooks for command-line option acceptance, start-up paths, the network
/// check, the War Room lifecycle (entry, per-frame pump, dialogue, leave and
/// shutdown), a lobby launch, a battle hand-over and an end-of-game report. An extension fills a zeroed
/// table from its init and leaves null every hook it does not serve.
/// OA_KINGDOMS_EXTENSION_API_VERSION is this table's version.
struct Extension {
    /// Passed back to every hook; owned by the extension.
    void* context{};

    /// Tells whether this extension honours a command-line option that the
    /// Kingdoms start does not list in honoured_options().
    ///
    /// Called during command-line validation for each option word not in
    /// honoured_options(). The last extension in the list is asked first.
    ///
    /// @param context Extension::context
    /// @param option the option word (for example "--some-option")
    /// @return true when this extension honours `option`
    bool (*honours_option)(void* context, const char* option){};

    /// Passes the installation and player folders to the extension at start-up.
    ///
    /// Called once on a full installation before the menu loop starts. Every
    /// running extension is called, in list order. A null hook does nothing.
    /// An extension whose own option cannot be used throws here, and the start
    /// ends with its message.
    ///
    /// @param context Extension::context
    /// @param paths the run's directories; valid for this call
    void (*run_paths)(void* context, const RunPaths& paths){};

    /// Tells whether this machine has a network connection.
    ///
    /// Asked when the player chooses the War Room entry, before online_entry.
    /// With no true answer the player is asked whether to go on without a
    /// connection. The last extension in the list is asked first. A null hook
    /// counts as false.
    ///
    /// @param context Extension::context
    /// @return true when a network interface other than the loopback is up
    bool (*network_available)(void* context){};

    /// Opens the War Room from its entry, or leaves the entry to the game.
    ///
    /// Called when the player chooses the War Room entry. The extension may
    /// open the War Room and answer taken. One that has the War Room and
    /// cannot open it answers refused and says why: the player stays on the
    /// connection screen and reads the reason. A null hook, or an answer the
    /// enum does not hold, counts as unavailable. When every running extension
    /// answers unavailable, the entry stays on the connection screen and the
    /// player is told war_room_not_in_this_build. The last extension in the
    /// list is asked first.
    ///
    /// @param context Extension::context
    /// @param[out] reason set with a refused answer: the sentence the player
    ///        is told, which the extension keeps until this hook is called
    ///        again. Left null, the player is told war_room_could_not_open.
    /// @return unavailable when this extension does not open the War Room;
    ///         taken when it has opened it; refused when it could not
    OnlineEntry (*online_entry)(void* context, const char** reason){};

    /// Pumps the extension's online session once per menu frame, and while a
    /// battle it launched loads.
    ///
    /// Called each frame while Kingdoms is running. Every running extension is
    /// called, in list order. A null hook does nothing.
    ///
    /// @param context Extension::context
    /// @param clock_ms the runtime clock, in milliseconds
    void (*online_pump)(void* context, uint32_t clock_ms){};

    /// Gives the dialogue the session shows over the War Room.
    ///
    /// Asked while the War Room is on screen, once a frame and at the player's
    /// input. The game shows, draws and routes input to the dialogue
    /// (oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp). The last extension in the list
    /// is asked first. A null hook, or a null answer, has no dialogue.
    ///
    /// @param context Extension::context
    /// @return the session's dialogue, which stays in place until shutdown and
    ///         names no screen while none is open; null when it has none
    ui::screens_multiplayer::WarRoomDialogue* (*online_dialogue)(void* context){};

    /// Closes the War Room session when the player leaves the War Room.
    ///
    /// Called when the player leaves the War Room back to the connection
    /// screen or closes multiplayer while in the War Room. Every running
    /// extension is called, in reverse list order. A null hook does nothing.
    ///
    /// @param context Extension::context
    void (*online_leave)(void* context){};

    /// Stops any active extension work when Kingdoms shuts down.
    ///
    /// Called once as the Kingdoms session shuts down. Every running extension
    /// is called, in reverse list order. A null hook does nothing.
    ///
    /// @param context Extension::context
    void (*shutdown)(void* context){};

    /// Starts a lobby, or leaves the launch to the game.
    ///
    /// Called when a lobby is launched. The extension may start it and answer
    /// started. A null hook, or an answer the enum does not hold, counts as
    /// declined. When no running extension answers started, no lobby starts.
    /// The last extension in the list is asked first.
    ///
    /// @param context Extension::context
    /// @param request the launch; valid for this call
    /// @return declined when this extension does not start the lobby; started
    ///         when it has started it
    LobbyLaunch (*lobby_launch)(void* context, const LobbyRequest& request){};

    /// Takes a battle the game hands over.
    ///
    /// Called once as a battle is handed from the lobby to the game. Every
    /// running extension is called, in list order. A null hook does nothing.
    ///
    /// @param context Extension::context
    /// @param battle the battle; valid for this call
    void (*battle_handover)(void* context, const BattleHandover& battle){};

    /// Reports a finished battle.
    ///
    /// Called once when a battle has ended. Every running extension is
    /// called, in list order. A null hook reports nothing.
    ///
    /// @param context Extension::context
    /// @param report the battle's end; valid for this call
    void (*end_of_game_report)(void* context, const GameReport& report){};

    /// Takes a battle the War Room has been told to launch, if one waits.
    ///
    /// Called while the player is in the War Room and no battle room is
    /// open. The extension hands the game a plain description of the
    /// launch; the game hosts or joins the battle in its own room. The
    /// last extension in the list is asked first. A null hook, or an
    /// answer of false, has no launch waiting.
    ///
    /// @param context Extension::context
    /// @param[out] launch the launch; its texts stay valid until the
    ///        extension is next asked for a launch, told the battle
    ///        ended, or shut down
    /// @return true when a launch was waiting and has been handed over
    bool (*take_war_room_launch)(void* context, WarRoomLaunch* launch){};

    /// Tells the extension that a launched battle starts, on every machine.
    ///
    /// Called once, when the host has pressed Play and before the battle
    /// loads. Every running extension is called, in list order. A null hook
    /// does nothing.
    ///
    /// @param context Extension::context
    /// @param start the battle's identity, rules and players, valid for this call
    void (*war_room_battle_started)(void* context, const WarRoomBattleStart& start){};

    /// Hands the extension the scores of a launched battle still played.
    ///
    /// Called about once a minute, on the host's machine. Every running
    /// extension is called, in list order. A null hook does nothing.
    ///
    /// @param context Extension::context
    /// @param scores the battle so far, without a result; valid for this call
    void (*war_room_battle_scores)(void* context, const WarRoomLaunchEnd& scores){};

    /// Tells the extension that a launched battle has ended.
    ///
    /// Called once when a battle the War Room launched is over or its room
    /// is left, after the game has left the network game. The player may
    /// still be reading the battle's scores. The
    /// extension removes the launch's overlay route. Every running
    /// extension is called, in list order. A null hook does nothing.
    ///
    /// @param context Extension::context
    /// @param[out] end what the battle's end hands back; may be null
    void (*war_room_launch_ended)(void* context, WarRoomLaunchEnd* end){};

    /// Tells the extension that the player has left a launched battle.
    ///
    /// Called once for each launch the game took, after
    /// war_room_launch_ended: at once when the player leaves the room or
    /// the battle, and when the scores are closed after a battle played to
    /// its end. The extension tells the service, which takes the battle off
    /// its list. Every running extension is called, in list order. A null
    /// hook does nothing.
    ///
    /// @param context Extension::context
    void (*war_room_battle_left)(void* context){};

    /// Tells whether this run was started with a War Room session to enter.
    ///
    /// Asked when a scripted match decides whether the connection
    /// screen must open, whose control enters the War Room. The last
    /// extension in the list is asked first. A null hook counts as false.
    ///
    /// @param context Extension::context
    /// @return true when the command line names the session's server or replies
    bool (*war_room_session_named)(void* context){};

    /// Gives the sentence the player is shown when a launched battle's
    /// relay cannot be reached, once for each failure.
    ///
    /// Asked while the player is in the War Room. The last extension in
    /// the list is asked first. A null hook, or a null answer, has no
    /// sentence waiting.
    ///
    /// @param context Extension::context
    /// @return the sentence, which the extension keeps until this hook
    ///         is called again; null when none waits
    const char* (*war_room_launch_notice)(void* context){};

    /// Reports a lost service connection once, after the session pump.
    /// The last extension is asked first. A missing hook has no report.
    ///
    /// @param context Extension::context
    /// @param[out] drop what the player is told
    /// @return true when the session lost its connection
    bool (*take_war_room_disconnect)(void* context, WarRoomDisconnect* drop){};
};

/// An extension the build registered with oa_add_extension and GAME kingdoms.
struct RegisteredExtension {
    /// Its library's CMake target, which messages name.
    const char* name{};
    /// Fills a zeroed table the first time Kingdoms runs, and again after
    /// release has freed its state.
    ///
    /// Not called again when release is null: the filled table is kept and
    /// restored. Not called while Kingdoms is not running.
    ///
    /// @param[out] table the extension's own table, zeroed on entry
    void (*init)(Extension* table){};
    /// Frees the context the extension handed the table, when Kingdoms shuts down.
    ///
    /// Null when the extension keeps that context until the process exits.
    /// Not called when the context is null. It must not throw.
    ///
    /// @param context the extension's context
    void (*release)(void* context){};
};

/// Returns the Kingdoms extensions this build registered, in the order the
/// game combines them: an extension after every registered extension its
/// library links, the rest in the order they were registered.
///
/// Defined in the source the build generates from the registrations
/// (cmake/OaExtensions.cmake); empty when none is registered.
///
/// @return the extensions, which live as long as the process
[[nodiscard]] std::span<const RegisteredExtension> registered_extensions() noexcept;

/// The Kingdoms extensions of one run, and the table that combines them.
///
/// The combined table's context is state the list keeps, so the list must
/// outlive every copy of that table and every call of its hooks.
class ExtensionList {
  public:

    /// Stores `extensions` and, when `running` is true, fills each one.
    ///
    /// A list that is not running leaves every extension unfilled: it is
    /// inactive and holds no state the game can see, and the combined table's
    /// hooks are null. Throws std::runtime_error naming the extension when
    /// one that is filled registers no init.
    ///
    /// @param extensions the extensions in list order; each name must live
    ///        as long as the list
    /// @param running true while Kingdoms is running
    explicit ExtensionList(std::span<const RegisteredExtension> extensions, bool running);
    /// Shuts the extensions down when the list is still running.
    ~ExtensionList();
    ExtensionList(const ExtensionList&) = delete;
    ExtensionList& operator=(const ExtensionList&) = delete;
    ExtensionList(ExtensionList&&) = delete;
    ExtensionList& operator=(ExtensionList&&) = delete;

    /// Fills every extension that is not already filled, and combines the tables.
    ///
    /// An extension whose release function ran, or that was never filled, has
    /// its init called. One whose release is null and that was filled before
    /// is restored without another init. Does nothing when the list is
    /// already running.
    void activate();

    /// Stops calling the extensions and combines an empty table.
    ///
    /// Calls each extension's release function, in reverse list order, when
    /// it names one and its context is not null. Does nothing when the list
    /// is not running.
    void deactivate();

    /// Tells whether the extensions are being called.
    ///
    /// @return true while Kingdoms is running through this list
    [[nodiscard]] bool running() const noexcept;

    /// Returns the table that combines the running extensions' hooks.
    ///
    /// While the list is not running every hook is null, so the game keeps
    /// its own behaviour and no extension is called.
    ///
    /// @return the combined table, whose context this list keeps
    [[nodiscard]] const Extension& table() const noexcept;

    /// Returns one extension's context while the list is running.
    ///
    /// @param name the extension's registration name
    /// @return the context its table holds; null when the name is unknown,
    ///         the list is not running, or it set no context
    [[nodiscard]] void* context_of(const char* name) const noexcept;

  private:

    struct State;
    std::unique_ptr<State> state_;
};

/// Activates the extensions this build registers, for one run of Kingdoms.
class RunningExtensions {
  public:

    /// Fills the registered extensions. Kingdoms is running.
    RunningExtensions();
    /// Shuts those extensions down.
    ~RunningExtensions();
    RunningExtensions(const RunningExtensions&) = delete;
    RunningExtensions& operator=(const RunningExtensions&) = delete;

    /// The combined table for this run.
    ///
    /// @return the table RunningExtensions keeps
    [[nodiscard]] const Extension& table() const noexcept;

  private:

    ExtensionList list_;
};

/// Asks the combined table whether a running extension honours `option`.
///
/// @param table the combined table; a zeroed table is a build with no extension
/// @param option the option word
/// @return true when a running extension honours `option`
[[nodiscard]] bool extension_honours_option(const Extension& table, const char* option);

/// Passes the run's directories to every running extension.
///
/// A null hook does nothing.
///
/// @param table the combined table
/// @param paths the installation and player folders
void notify_run_paths(const Extension& table, const RunPaths& paths);

/// Asks the combined table whether this machine has a network connection.
///
/// @param table the combined table
/// @return true when a running extension found one; false with a null hook
[[nodiscard]] bool war_room_network_available(const Extension& table);

/// Offers the War Room entry to the combined table.
///
/// An answer of taken opens the War Room. A refused answer gives the
/// extension's reason as the notice. Any other answer, and a null hook,
/// leaves the player on the connection screen with war_room_not_in_this_build.
///
/// @param table the combined table; a zeroed table is a build with no extension
/// @return whether the War Room opened, and the sentence when it did not
[[nodiscard]] WarRoomEntryResult offer_war_room(const Extension& table);

/// Pumps every running extension's online session for one frame.
///
/// A null hook does nothing.
///
/// @param table the combined table
/// @param clock_ms the runtime clock, in milliseconds
void pump_war_room(const Extension& table, uint32_t clock_ms);

/// Asks the combined table for the dialogue over the War Room.
///
/// @param table the combined table
/// @return the dialogue; null when no running extension has one
[[nodiscard]] ui::screens_multiplayer::WarRoomDialogue* war_room_dialogue(const Extension& table);

/// Tells every running extension that the player left the War Room.
///
/// A null hook does nothing.
///
/// @param table the combined table
void leave_war_room(const Extension& table);

/// Shuts down every running extension when Kingdoms exits.
///
/// A null hook does nothing.
///
/// @param table the combined table
void shutdown_extensions(const Extension& table);

/// Offers a lobby launch to the combined table.
///
/// An answer other than started, and a null hook, starts no lobby.
///
/// @param table the combined table
/// @param request the launch
/// @return started when an extension started the lobby; declined otherwise
[[nodiscard]] LobbyLaunch offer_lobby_launch(const Extension& table, const LobbyRequest& request);

/// Hands a battle to every running extension.
///
/// A null hook hands the battle to nobody. The game keeps the battle either way.
///
/// @param table the combined table
/// @param battle the battle
void hand_over_battle(const Extension& table, const BattleHandover& battle);

/// Reports a finished battle to every running extension.
///
/// A null hook reports nothing.
///
/// @param table the combined table
/// @param report the battle's end
void report_end_of_game(const Extension& table, const GameReport& report);

/// Takes a battle the War Room has been told to launch, if one waits.
///
/// A null hook has no launch waiting.
///
/// @param table the combined table
/// @param[out] launch the launch, when one was waiting
/// @return true when a launch was waiting and has been handed over
[[nodiscard]] bool take_war_room_launch(const Extension& table, WarRoomLaunch* launch);

/// Tells every running extension that a launched battle starts.
///
/// A null hook does nothing.
///
/// @param table the combined table
/// @param start the battle's rules and players
void start_war_room_battle(const Extension& table, const WarRoomBattleStart& start);

/// Hands every running extension the scores of a launched battle still played.
///
/// A null hook does nothing.
///
/// @param table the combined table
/// @param scores the battle so far
void report_war_room_scores(const Extension& table, const WarRoomLaunchEnd& scores);

/// Tells every running extension that a launched battle has ended.
///
/// A null hook does nothing.
///
/// @param table the combined table
/// @param[out] end what the battle's end hands back; may be null
void end_war_room_launch(const Extension& table, WarRoomLaunchEnd* end);

/// Tells every running extension that the player has left a launched battle.
///
/// A null hook does nothing.
///
/// @param table the combined table
void leave_war_room_battle(const Extension& table);

/// Asks the combined table whether this run was started with a War Room session to enter.
///
/// @param table the combined table
/// @return true when a running extension was given the session's server or replies
[[nodiscard]] bool war_room_session_named(const Extension& table);

/// Asks the combined table for the sentence a failed relay gives the player.
///
/// @param table the combined table
/// @return the sentence; null when no running extension has one waiting
[[nodiscard]] const char* war_room_launch_notice(const Extension& table);

/// Takes a dropped connection's notice from the combined table.
///
/// @param table the combined table
/// @param[out] drop the notice when one waits
/// @return true when a running extension had a notice
[[nodiscard]] bool take_war_room_disconnect(const Extension& table, WarRoomDisconnect* drop);

} // namespace oa::kingdoms::app
