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
//   online_entry and lobby_launch;
// - every extension, in list order: battle_handover and end_of_game_report.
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
#define OA_KINGDOMS_EXTENSION_API_VERSION 1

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

/// What an extension does with the War Room entry (Extension::online_entry).
enum class OnlineEntry : uint8_t {
    unavailable, ///< no answer: the next extension is asked; with none, the entry stays
    taken,       ///< the extension opened the War Room
};

/// What an extension does with a lobby launch (Extension::lobby_launch).
enum class LobbyLaunch : uint8_t {
    declined, ///< no launch: the next extension is asked; with none, no lobby starts
    started,  ///< the extension started the lobby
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

/// Kingdoms' extension table.
///
/// Four hooks: the War Room entry, a lobby launch, a battle hand-over and an
/// end-of-game report. An extension fills a zeroed table from its init and
/// leaves null every hook it does not serve. OA_KINGDOMS_EXTENSION_API_VERSION
/// is this table's version.
struct Extension {
    /// Passed back to every hook; owned by the extension.
    void* context{};

    /// Opens the War Room from its entry, or leaves the entry to the game.
    ///
    /// Called when the player chooses the War Room entry. The extension may
    /// open the War Room and answer taken. A null hook, or an answer the
    /// enum does not hold, counts as unavailable. When no running extension
    /// answers taken, the entry stays on the connection screen and the player
    /// is told war_room_not_in_this_build. The last extension in the list is
    /// asked first.
    ///
    /// @param context Extension::context
    /// @return unavailable when this extension does not open the War Room;
    ///         taken when it has opened it
    OnlineEntry (*online_entry)(void* context){};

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

/// Offers the War Room entry to the combined table.
///
/// An answer of taken opens the War Room. Any other answer, and a null hook,
/// leaves the player on the connection screen with war_room_not_in_this_build.
///
/// @param table the combined table; a zeroed table is a build with no extension
/// @return whether the War Room opened, and the sentence when it did not
[[nodiscard]] WarRoomEntryResult offer_war_room(const Extension& table);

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

} // namespace oa::kingdoms::app
