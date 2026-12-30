// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The War Room, as Kingdoms calls it: the record one extension hands over in
// its table (Extension::war_room). It opens the War Room from the connection
// screen, shows its dialogue, launches its battles into the game's own battle
// room and hears how they go. Without one the entry stays on the connection
// screen and says that the War Room is not in this build.
//
// The game calls every hook on the thread that runs main(), passes
// WarRoomHooks::context back unchanged, and raises what a hook throws as its
// own error (hook_call.hpp). A null hook does nothing. Pointers a hook
// receives are valid for that call only unless its documentation says
// otherwise.
#pragma once

#include <cstdint>

namespace oa::kingdoms::ui::screens_multiplayer {
class WarRoomDialogue;
}

namespace oa::kingdoms::app {

/// What the War Room entry did (offer_war_room).
struct WarRoomEntryResult {
    /// True when an extension opened the War Room.
    bool opened{false};
    /// The sentence the player is told when the War Room stays closed.
    /// Null when it opened.
    const char* notice{};
};

/// The sentence offer_war_room gives when no extension opens the War Room.
/// The connection screen keeps its War Room entry, and the player is told this.
inline constexpr const char* war_room_not_in_this_build = "The War Room is not in this build.";

/// The sentence offer_war_room gives when an extension refuses without a reason.
inline constexpr const char* war_room_could_not_open = "The War Room could not open.";

/// What an extension does with the War Room entry (WarRoomHooks::enter).
enum class OnlineEntry : uint8_t {
    unavailable, ///< no answer: the player stays on the connection screen
    taken,       ///< the extension opened the War Room
    refused,     ///< the extension has the War Room and could not open it
};

/// A dropped connection is announced in the battle room's chat or in a box over the game list.
struct WarRoomDisconnect {
    const char* text{};      ///< valid until the next pump or the session closes
    uint32_t battle_lines{}; ///< how many times to print it in chat, zero for a box
};

/// A battle the War Room has been told to launch (WarRoomHooks::take_launch).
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

/// A recorded battle the game hands the extension when the results stay up
/// (WarRoomHooks::recorded_battle). The extension keeps the battle's wire
/// type from the launch it handed over. The texts are valid for the call.
struct WarRoomRecordedBattle {
    /// The recording's path. Null or empty when the battle kept none.
    const char* recording{};
    /// The game's answer: this start offers Core Prime for Kingdoms. The
    /// extension does not read the Library.
    bool can_share{};
    /// Handed to open_library.
    void* library{};
    /// Opens the Library on `recording` with the share question.
    ///
    /// @param library WarRoomRecordedBattle::library
    /// @param recording the path, as given on this offer
    /// @return true when the Library opened
    bool (*open_library)(void* library, const char* recording){};
    /// Handed to ask_prompt.
    void* prompts{};
    /// Shows the question on the results. `request` is an oa::app::PromptRequest.
    ///
    /// @param prompts WarRoomRecordedBattle::prompts
    /// @param request the prompt, valid for the call
    /// @return an id that is never 0, or 0 when the question was not shown
    uint32_t (*ask_prompt)(void* prompts, const void* request){};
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
/// (WarRoomHooks::battle_started). Its texts are valid for the call.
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

/// What a launched battle's end hands back (WarRoomHooks::launch_ended).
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

/// The War Room's hooks. OA_KINGDOMS_EXTENSION_API_VERSION (extension.hpp) is
/// their version too.
struct WarRoomHooks {
    /// Passed back to every hook; owned by the extension.
    void* context{};

    /// Tells whether this machine has a network connection.
    ///
    /// Asked when the player chooses the War Room entry, before enter.
    /// With no true answer the player is asked whether to go on without a
    /// connection. A null hook counts as false.
    ///
    /// @param context WarRoomHooks::context
    /// @return true when a network interface other than the loopback is up
    bool (*network_available)(void* context){};

    /// Opens the War Room from its entry.
    ///
    /// Called when the player chooses the War Room entry. The extension may
    /// open the War Room and answer taken. One that has the War Room and
    /// cannot open it answers refused and says why: the player stays on the
    /// connection screen and reads the reason. A null hook, and an answer the
    /// enum does not hold, counts as unavailable: the player stays there and is
    /// told war_room_not_in_this_build.
    ///
    /// @param context WarRoomHooks::context
    /// @param[out] reason set with a refused answer: the sentence the player
    ///        is told, which the extension keeps until this hook is called
    ///        again. Left null, the player is told war_room_could_not_open.
    /// @return unavailable when this extension does not open the War Room;
    ///         taken when it has opened it; refused when it could not
    OnlineEntry (*enter)(void* context, const char** reason){};

    /// Does the online session's work of one frame.
    ///
    /// Called once a frame while Kingdoms runs, after the battle's running
    /// scores are reported and before the menu reads its input, and while a
    /// battle the War Room launched loads. It is not the shell's frame hook:
    /// it follows the run's own clock and stands at this point of the frame.
    ///
    /// @param context WarRoomHooks::context
    /// @param clock_ms the runtime clock, in milliseconds
    void (*pump)(void* context, uint32_t clock_ms){};

    /// Gives the dialogue the session shows over the War Room.
    ///
    /// Asked while the War Room is on screen, once a frame and at the player's
    /// input. The game shows, draws and routes input to the dialogue
    /// (oa/kingdoms/ui/screens_multiplayer/war_room_dialogue.hpp). A null hook,
    /// or a null answer, has no dialogue.
    ///
    /// @param context WarRoomHooks::context
    /// @return the session's dialogue, which stays in place until shutdown and
    ///         names no screen while none is open; null when it has none
    ui::screens_multiplayer::WarRoomDialogue* (*dialogue)(void* context){};

    /// Closes the War Room session when the player leaves the War Room.
    ///
    /// Called when the player leaves the War Room back to the connection
    /// screen or closes multiplayer while in the War Room.
    ///
    /// @param context WarRoomHooks::context
    void (*leave)(void* context){};

    /// Takes a battle the War Room has been told to launch, if one waits.
    ///
    /// Called while the player is in the War Room and no battle room is
    /// open. The extension hands the game a plain description of the
    /// launch; the game hosts or joins the battle in its own room. A null
    /// hook, or an answer of false, has no launch waiting.
    ///
    /// @param context WarRoomHooks::context
    /// @param[out] launch the launch; its texts stay valid until the
    ///        extension is next asked for a launch, told the battle
    ///        ended, or shut down
    /// @return true when a launch was waiting and has been handed over
    bool (*take_launch)(void* context, WarRoomLaunch* launch){};

    /// Tells the extension that a launched battle starts, on every machine.
    ///
    /// Called once, when the host has pressed Play and before the battle
    /// loads.
    ///
    /// @param context WarRoomHooks::context
    /// @param start the battle's identity, rules and players, valid for this call
    void (*battle_started)(void* context, const WarRoomBattleStart& start){};

    /// Hands the extension the scores of a launched battle still played.
    ///
    /// Called about once a minute, on the host's machine.
    ///
    /// @param context WarRoomHooks::context
    /// @param scores the battle so far, without a result; valid for this call
    void (*battle_scores)(void* context, const WarRoomLaunchEnd& scores){};

    /// Tells the extension that a launched battle has ended.
    ///
    /// Called once when a battle the War Room launched is over or its room
    /// is left, after the game has left the network game. The player may
    /// still be reading the battle's scores. The extension removes the
    /// launch's overlay route.
    ///
    /// @param context WarRoomHooks::context
    /// @param[out] end what the battle's end hands back; may be null
    void (*launch_ended)(void* context, WarRoomLaunchEnd* end){};

    /// Tells the extension that the player has left a launched battle.
    ///
    /// Called once for each launch the game took, after launch_ended: at once
    /// when the player leaves the room or the battle, and when the scores are
    /// closed after a battle played to its end. The extension tells the
    /// service, which takes the battle off its list.
    ///
    /// @param context WarRoomHooks::context
    void (*battle_left)(void* context){};

    /// Tells whether this run was started with a War Room session to enter.
    ///
    /// Asked when a scripted match decides whether the connection
    /// screen must open, whose control enters the War Room. A null hook
    /// counts as false.
    ///
    /// @param context WarRoomHooks::context
    /// @return true when the command line names the session's server or replies
    bool (*session_named)(void* context){};

    /// Gives the sentence the player is shown when a launched battle's
    /// relay cannot be reached, once for each failure.
    ///
    /// Asked while the player is in the War Room. A null hook, or a null
    /// answer, has no sentence waiting.
    ///
    /// @param context WarRoomHooks::context
    /// @return the sentence, which the extension keeps until this hook
    ///         is called again; null when none waits
    const char* (*launch_notice)(void* context){};

    /// Reports a lost service connection once, after the session pump.
    /// A null hook has no report.
    ///
    /// @param context WarRoomHooks::context
    /// @param[out] drop what the player is told
    /// @return true when the session lost its connection
    bool (*take_disconnect)(void* context, WarRoomDisconnect* drop){};

    /// Asks once about sharing a battle whose results are on screen.
    ///
    /// Called after the launch has ended, while the player is still reading
    /// the results. The extension asks when the launch was For Fun, the
    /// battle kept a recording and can_share is set. Share… is taken on a
    /// later pump, which calls open_library. Not now leaves the results.
    ///
    /// @param context WarRoomHooks::context
    /// @param battle the recording and the game's offer; null asks nothing
    void (*recorded_battle)(void* context, const WarRoomRecordedBattle* battle){};

    /// Compares every hook and the context.
    bool operator==(const WarRoomHooks&) const = default;
};

/// Offers the War Room entry to the extension.
///
/// @param war_room the War Room's hooks; none leaves the player on the
///        connection screen with war_room_not_in_this_build
/// @return whether the War Room opened, and the sentence when it did not
[[nodiscard]] WarRoomEntryResult offer_war_room(const WarRoomHooks& war_room);

} // namespace oa::kingdoms::app
