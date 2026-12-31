// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "prebuilt_base.hpp"
#include "oa/data/mutators/choice.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/media/video/display.hpp"
#include "oa/kingdoms/platform/options.hpp"
#include "oa/kingdoms/ui/frontend/lobby.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"
#include "oa/netgame/transport/presence.hpp"
#include "oa/ui/brain_picker/model.hpp"
#include "oa/ui/game_switch/game_switch.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <iosfwd>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa {
class AssetStore;
}

namespace oa::data::mod_profile {
struct ModProfile;
}

namespace oa::kingdoms::data::languages {
struct TranslationTable;
}

namespace oa::kingdoms::data::defs_units {
struct UnitTable;
}

namespace oa::kingdoms::data::content_digest {
struct Digests;
}

namespace oa::kingdoms::netgame::records {
enum class Delivery;
struct RecordSession;
struct Session;
struct StartRoster;
struct StatusVictory;
} // namespace oa::kingdoms::netgame::records

namespace oa::kingdoms::netgame::match_status {
struct ReportHooks;
struct UnitStreamHooks;
} // namespace oa::kingdoms::netgame::match_status

namespace oa::kingdoms::present::surface {
class Frame;
}

namespace oa::kingdoms::session::recorder {
struct Input;
}

namespace oa::kingdoms::sim::combat {
struct Announcements;
}

namespace oa::kingdoms::sim::orders {
struct ConstructionEnv;
}

namespace oa::kingdoms::ui::screens_skirmish {
class ComputerNames;
}

namespace oa::kingdoms::app {

struct MatchState;
struct MenuEvent;
struct PictureCache;
class GameSound;

/// Progress of a single network room.
enum class LanStage {
    idle,
    listed,
    waiting,
    opening,
    groups,
    count,
    seated,
    ready,
    starting,
    catalogue,
    agreed,
    loading,
    loaded,
    placed
};

/// How a match in play treats the other machines' ticks.
enum class LanPace : uint8_t {
    /// Plays on its own clock. Other machines' late updates slow the clock, and
    /// a player silent for too long is counted down and dropped.
    live,
    /// Waits each tick for the other machine's update of that tick. Headless
    /// matches on fixed steps use it to stay together at any speed.
    locked,
};

/// What became of a click on the name in a battle-room row.
enum class RowClick : uint8_t {
    none,    ///< the row has nothing to change for this player, or the room is still settling
    changed, ///< the player changed between watching and playing, or a computer row changed
    ask,     ///< the host is to be asked whether to put this player out
    full,    ///< the session has no place for another player
    failed,  ///< the change could not be sent
};

/// One battle-room chat line, with the seat that sent it.
struct LanChatLine {
    uint8_t seat{};
    std::string text;
};

/// Reads the match rules from a host's setup block.
///
/// @param host setup block the host sent
/// @return the rules, with the sides left at their defaults
[[nodiscard]] KingdomsMatchSettings host_settings(const KingdomsPlayerInfo& host);

/// Writes the match rules into a host's setup block, as host_settings() reads them.
///
/// The unit limit and the sides stand elsewhere in the block and stay.
///
/// @param[in,out] host the host's setup block
/// @param rules the rules
void store_settings(KingdomsPlayerInfo& host, const KingdomsMatchSettings& rules);

/// What a view message holds (LanRoom::ViewMessage).
namespace view_kind {
inline constexpr uint8_t whiteboard = 1; ///< a batch of whiteboard records
inline constexpr uint8_t camera = 2;     ///< the camera's centre, two 16-bit map pixels
/// A seat's mana: the seat, then its level, cap and income as 32-bit floats.
inline constexpr uint8_t mana = 3;
/// A vote on a player (network.vote-reject): what it asks, the player's id in 32
/// bits and why the vote is open. The room takes it itself.
inline constexpr uint8_t vote = 4;
} // namespace view_kind

/// Keeps one session from a connection screen search through loading.
class LanRoom {
  public:

    /// Starts with an empty roster and a closed connection.
    /// @param hosting true for the machine advertising the game
    /// @param[out] output connection progress
    /// @param services the run's, which hold the unit limit this machine offers
    LanRoom(bool hosting, std::ostream& output, const oa::ui::game_switch::GameServices& services);
    /// Closes the room and releases both network endpoints.
    ~LanRoom();

    /// Writes every frame sent and received to the output from now on, talk included, and the
    /// types of the records that open the room. The checks read them. A player's own game
    /// neither writes nor keeps them.
    void show_frames();

    /// Leaves the session and ends its recording. The other machines hear that
    /// this player has gone. The match's records stay until the room is released.
    void leave();

    /// Names this machine's player and, for a host, the game, before opening a room.
    /// A joiner given a game name joins only that game.
    /// @param player the player's name, empty for the default
    /// @param game the game's name, empty for the default
    /// @return false once the room is open, or for a player's name longer than 16 characters
    [[nodiscard]] bool name(std::string_view player, std::string_view game);
    /// Names this machine's player, who can still type a name while the games are listed.
    /// @param player the player's name, empty to keep the one the room has
    /// @return false once the player is in a game, or for a name longer than 16 characters
    [[nodiscard]] bool name_player(std::string_view player);
    /// Reads this player's own rule for other players who go silent in the match.
    /// @param options `MultiTimeOutSecs`, the seconds of silence before the countdown
    ///        opens, and `CanDropPlayer`, which never counts a player down when off
    void read_drop_rule(const platform::Options& options);
    /// Names the map a launched battle plays, before opening the room.
    /// A host advertises and plays it; a guest who was given no game name looks for a game on it.
    /// @param name installed map the launch's mission names
    /// @return false once the room is open, or for a name too long to carry
    [[nodiscard]] bool battle_map(std::string_view name);
    /// Sets or clears the host's game password before opening the room.
    ///
    /// A non-empty password sets the password bit and stores the folded
    /// password code in the host's settings and session advertisement. An
    /// empty password clears both.
    ///
    /// @param text password text, at most 15 characters, empty for an unlocked game
    /// @return false when not hosting, once the room is open, or longer than 15 characters
    [[nodiscard]] bool password(std::string_view text);
    /// Draws lots for a god, as a player's own hosted game does once, before opening the room.
    ///
    /// How likely a god is and in which minutes it comes are read from
    /// gamedata/gods.tdf. The second goes to every guest in the host's setup.
    /// Nothing is drawn for a room that does not host or is already open.
    ///
    /// @param store the played game's files
    /// @param random_state start of the two random numbers the lots take
    void draw_god(const AssetStore& store, uint32_t random_state);
    /// Sets the rules a launch names before opening the room.
    ///
    /// Both machines take their own player's kingdom and team. The host also
    /// takes the battle's rules, which the room then sends its guests. A
    /// rule outside the values it can have keeps the room's own, and the
    /// unit limit is held between 20 and 500. A host's room lets players
    /// choose Creon only when the launch does. Once open, it has a place for
    /// each player of the launch's limit, at most six.
    ///
    /// @param setup the network game's live settings
    /// @return false once the room is open
    [[nodiscard]] bool launch_rules(const ui::frontend::FrontendMissionSetup& setup);
    /// Tells whether the launch locks the room's map and teams.
    /// @return true when only sides, colours and readiness may change
    [[nodiscard]] bool options_locked() const;
    /// Tells whether the launch keeps this machine's player from a race.
    ///
    /// A side that is none of the five races is never refused, and neither is
    /// any side in a room the player opened.
    ///
    /// @param side installed side
    /// @return true when the player may not choose the side in this room
    [[nodiscard]] bool side_refused(uint8_t side) const;
    /// Tells whether this machine's player may choose the map: a host whose
    /// launch does not lock the options. Every other player views it.
    /// @return true when the room offers Map, false when it offers ViewMap
    [[nodiscard]] bool may_choose_map() const;
    /// Sets what this machine plays, which an Open Annihilation peer must agree with.
    ///
    /// The host sends its mod, mod profile and mutators to a guest that is an
    /// Open Annihilation machine. Such a guest builds the host's mutators from
    /// its own Mutators folder and plays them in place of its own, and the
    /// room refuses to start when the mods or profiles differ or a mutator is
    /// missing. A peer that is the original game is sent nothing new: a host
    /// that plays mutators or a mod profile refuses to start with it.
    /// @param profile the mod profile this run plays; null for none
    /// @param mutators the mutators named for this run, top first
    /// @param folder the Mutators folder a guest builds the host's list from
    /// @param files_differ rechecks the played files at Ready or Play in a launched room
    void set_loadout(
        const oa::data::mod_profile::ModProfile* profile,
        std::span<const oa::data::mutators::ResolvedMutator> mutators,
        const std::filesystem::path& folder,
        std::function<bool()> files_differ = {}
    );
    /// Compares the release of the selected map's pack with the other players'. The first
    /// callback reads its catalogue origin, if it has one. The second tells whether this
    /// machine has the release of a pack, wherever the player got it.
    /// @param awaits_mutators a guest without the host's mutators stays to fetch them; a
    ///        room with no button for them closes instead
    void offer_packages(
        std::function<std::optional<oa::netgame::PresenceMapPack>(std::string_view)> pack,
        std::function<bool(const oa::netgame::PresenceMapPack&)> has_release,
        bool awaits_mutators
    );
    /// The room record a guest last received. Null before it arrives or on a host.
    [[nodiscard]] const oa::netgame::PresenceRecord* host_loadout() const;
    /// True while the guest cannot build the host's list.
    [[nodiscard]] bool missing_mutators() const;
    /// The first guest waiting for a mutator and its name, or two empty strings.
    [[nodiscard]] std::pair<std::string, std::string> waiting_for_mutators() const;
    /// Rebuild the host's list after an installation and send the new answer.
    [[nodiscard]] bool recheck_loadout();
    /// Whether the selected pack release is absent, including an older local release.
    [[nodiscard]] bool missing_pack() const;

    /// Sends the list `set_loadout` holds now to the guests already seated,
    /// each of whom must build it before the host can start.
    ///
    /// What a guest answered to an earlier list no longer counts, and an answer
    /// to one that is still on its way is left out. Does nothing on a guest's
    /// machine, before a guest is seated, and once the game starts.
    /// @return empty on success or the reason the list could not be sent
    [[nodiscard]] std::string resend_loadout();
    /// @return the mutators the match plays: the host's own, or on a guest the
    ///         host's list as this machine built it
    [[nodiscard]] std::span<const oa::data::mutators::ResolvedMutator> match_mutators() const;
    /// Starts keeping every datagram sent and received, for a recording of the
    /// game. Nothing reaches the other players. Call before `connect`.
    void listen();
    /// @return true while the room keeps what a recording needs
    [[nodiscard]] bool listening() const;
    /// Opens the recording's file, once the room has chosen its map and players.
    /// @param file where the recording goes, replacing a file of that name
    /// @param mod id of the mod played, empty for none
    /// @param engine this version of Open Annihilation
    /// @return why the game is not recorded, empty when it is
    [[nodiscard]] std::string open_recording(
        const std::filesystem::path& file, std::string_view mod, std::string_view engine
    );
    /// Adds what this machine's player did in the battle to the recording.
    /// @param input a key, button or pointer event
    void record_input(const session::recorder::Input& input);
    /// Sets the line about the recording the battle shows when it opens.
    /// @param line what to tell this machine's player
    void note_recording(std::string line);
    /// Takes the line `note_recording` set.
    /// @return the line, empty when there is none or it was taken
    [[nodiscard]] std::string take_recording_note();
    /// @return why the recording's file is not whole, also once the room is left; empty when it is
    [[nodiscard]] std::string recording_problem() const;
    /// The recording this battle wrote, empty when it wrote none or the write failed.
    /// Valid after leave, until the room is released.
    [[nodiscard]] const std::filesystem::path& kept_recording() const;
    /// Sets the socket interface and directed search target before opening a room.
    /// @param local local interface, empty to listen on all interfaces and route replies automatically
    /// @param target host address, empty for a subnet search, unused by a host
    /// @return false if the socket is open or an address is unavailable
    [[nodiscard]] bool addresses(const std::string& local, const std::string& target);
    /// Sets the address this machine gives the other players in its messages,
    /// for a machine whose own address they cannot reach, such as one inside a
    /// container behind a forwarded port. Call before opening the room.
    /// @param address the reachable IPv4 address, empty for this machine's own
    /// @return false if the socket is open or the address is unavailable
    [[nodiscard]] bool advertise(const std::string& address);
    /// Refreshes the list of compatible games on the selected network.
    /// @param wait true to wait for the answers; false to ask at most once a
    ///        second and list the answers already here, without waiting
    /// @return an error or an empty string after a successful search
    [[nodiscard]] std::string search(bool wait = true);
    /// Collects further answers to the menu's request without sending another.
    /// @return true when the list changed or a search ended with no games
    [[nodiscard]] bool poll_search();
    /// @return the compatible games in reply order, valid until the next search or poll
    [[nodiscard]] std::span<const ui::frontend::messages::ListedGame> games() const;
    /// Chooses the advertised session to join, even when several share a title.
    /// @param game the row picked on the connection screen
    /// @return false if this instance is no longer listed
    [[nodiscard]] bool select_game(const ui::frontend::messages::ListedGame& game);
    /// Tells the room which installed maps have a script, before it opens.
    /// Without this no map has one.
    /// @param has_script answers for a map's name as the room writes it
    void bind_map_scripts(std::function<bool(std::string_view)> has_script);
    /// Tells a host that a player of the original game sits before a map pack's map, which
    /// that game cannot play. The room stays open, and the battle cannot start on this map.
    [[nodiscard]] bool guest_cannot_play_pack() const;
    /// Rebinds the room's list after an install or removal in the Library.
    /// @param maps installed names until the next change or the end of the room
    void set_maps(std::span<const std::string> maps);
    /// Opens the advertised game or joins the instance selected by search.
    /// @param maps installed names for the life of the room, empty for the opening exchange
    /// @return empty on success, otherwise a description of the problem
    [[nodiscard]] std::string connect(std::span<const std::string> maps = {});
    /// Publishes the host's selection and waits for the guest to return the same name.
    /// Players who search for games from then on see the new map. The map's script is
    /// used when it has one.
    /// @param name installed map from the battle room list
    /// @return empty on success or the reason the change failed
    [[nodiscard]] std::string choose_map(std::string_view name);
    /// Pumps the network until the next frame or a room transition.
    /// @param interactive allow players time to join, choose sides and press Play
    /// @return empty while the session remains usable
    [[nodiscard]] std::string poll(bool interactive);
    /// Publishes a local choice while the player can still change sides. A guest
    /// who was ready no longer is.
    /// @param side installed side with a starting commander
    /// @param seat this machine's player, or a computer player it seated; any other is left alone
    /// @return a message if the change could not be sent
    [[nodiscard]] std::string choose_side(uint8_t side, uint8_t seat = 0);
    /// Takes the next free colour for a player of this machine. A guest asks the
    /// host for it, and has it once the host has answered. A guest who was ready
    /// no longer is.
    /// @param seat this machine's player, or a computer player it seated; any other is left alone
    /// @return empty on success or the reason the change failed
    [[nodiscard]] std::string choose_colour(uint8_t seat = 0);
    /// Publishes a local team choice while the player can still change teams. A
    /// guest who was ready no longer is.
    /// @param team team index `0..3` or `4` for no team
    /// @param seat this machine's player, or a computer player it seated; any other is left alone
    /// @return empty on success or the reason the change failed
    [[nodiscard]] std::string choose_team(uint8_t team, uint8_t seat = 0);
    /// Tells whether this machine's player changes the settings other than the unit limit:
    /// a host whose launch does not lock the options.
    [[nodiscard]] bool may_choose_rules() const;
    /// Tells whether this machine's player changes the unit limit: a host who may change the
    /// other settings, in a room no launch opened. The service sets a launched battle's limit.
    [[nodiscard]] bool may_choose_units() const;
    /// Returns the highest unit limit the room offers: the unit limit in Settings, or the
    /// original game's highest while one of its players is seated.
    [[nodiscard]] int32_t unit_ceiling() const;
    /// Returns the lowest unit limit the room offers: the original game's, or the least the
    /// mod's profile allows.
    [[nodiscard]] int32_t unit_floor() const;
    /// Holds the room to the unit limits of the profile this machine plays, and starts a
    /// host's room at the profile's own number. Called before the room opens.
    /// @param profile the profile, which outlives the room; null for none
    void limit_units(const oa::data::mod_profile::ModProfile* profile);
    /// Publishes the host's unit limit, held to what the room offers.
    /// @param units units per player
    /// @return empty on success or the reason the change failed
    [[nodiscard]] std::string choose_units(int32_t units);
    /// Publishes a change of one of the host's settings. The map's script can be used
    /// only on a map that has one. While it is, the monarch, start, map and sight
    /// settings stay as they are.
    /// @param name the setting's box in the room's panel
    /// @param ticked whether the box is ticked now
    /// @return empty on success or the reason the change failed
    [[nodiscard]] std::string choose_rule(std::string_view name, bool ticked);
    /// Choices of computer players run here, kept only for this connection.
    std::array<oa::ui::brain_picker::Choice, OA_KINGDOMS_PLAYER_COUNT> brain_choices{};
    /// Sends a local computer's label once to each engine peer, and again on a change.
    /// @param seat the computer's row
    /// @param brain the picker names, empty for the built-in player
    void publish_brain(uint8_t seat, oa::netgame::PresenceBrain brain);

    /// What one player shows another over the battle. It never changes the battle.
    struct ViewMessage {
        uint8_t seat{};               ///< the sender's seat
        uint8_t kind{};               ///< what it holds, one of the values of view_kind
        std::vector<uint8_t> bytes{}; ///< the content, as that kind writes it
    };

    /// Names the computer players this machine seats from a format
    /// (setup.ai-player-name-format) in place of the installed names.
    /// @param format the format, or empty for the installed names
    void name_computers(std::string format);

    /// Tells the other machines, before the battle, whether this one shows what
    /// their players send for the view.
    /// @param on a hack that shows it is on
    void show_views(bool on);
    /// Sends one player what this machine's player shows. Only a machine that said it
    /// shows such messages is sent any.
    /// @param kind what the bytes hold, one of the values of view_kind
    /// @param bytes the content, below 1000 bytes
    /// @param seat the player's seat
    void send_view_message(uint8_t kind, std::span<const uint8_t> bytes, uint8_t seat);
    /// Takes what the other players have shown since the last call.
    /// @return the messages in the order they came
    [[nodiscard]] std::vector<ViewMessage> take_view_messages();
    /// Puts the removal of a player during the battle to a vote of every machine
    /// (network.vote-reject). Every machine of the room must do the same.
    /// @param asked_seconds how long a vote someone asked for stays open; 0 for no votes
    /// @param silent_seconds how long a vote on a player who stopped answering stays open
    void vote_on_removals(uint32_t asked_seconds, uint32_t silent_seconds);
    /// @return true when removals are put to a vote
    [[nodiscard]] bool votes_on_removals() const;
    /// Asks every machine for a vote on a player, and votes yes.
    /// @param seat the player's seat
    /// @return false when there can be no vote on them now
    bool propose_removal(uint8_t seat);
    /// Votes for this machine's player on the vote that ends first.
    /// @param yes true to remove the player
    /// @return false when no vote is open
    bool cast_vote(bool yes);
    /// Looks up a label supplied by another computer player's owner.
    /// @param seat the row on this machine
    /// @return the label, or null when the owner has sent none
    [[nodiscard]] const oa::netgame::PresenceBrain* remote_brain(uint8_t seat) const;
    /// Tells whether a computer player, of this machine or another, has a row.
    /// @param seat the row, from 0
    [[nodiscard]] bool computer(uint8_t seat) const;
    /// Tells whether a seat watches the battle without taking a start.
    /// @param seat the row, from 0
    /// @return true for an occupied watching seat
    [[nodiscard]] bool watching(uint8_t seat) const;
    /// Tells how long the way to a player's machine and back took when it was last measured.
    /// @param seat the player's row, from 0
    /// @return milliseconds; 0 for the players of this machine
    [[nodiscard]] int32_t round_trip(uint8_t seat) const;
    /// @return whether the host offers every player a base, by what the host said in the room
    [[nodiscard]] BaseOffer base_offer() const;
    /// Tells how long nothing has arrived from a player's machine.
    /// @param seat the player's row, from 0
    /// @return milliseconds; 0 for a player of this machine, a computer player and an empty row
    [[nodiscard]] uint32_t silent_ms(uint8_t seat) const;
    /// Tells whether the host closed a row: nobody can take it until it is opened again.
    /// @param seat the row, from 0
    [[nodiscard]] bool closed(uint8_t seat) const;
    /// @param name the room's map name, including its pack when there is one
    /// @return true when the map is in this machine's list of playable maps
    [[nodiscard]] bool installed(std::string_view name) const;
    /// Tells whether the host has two players and every guest is ready.
    [[nodiscard]] bool may_start() const;
    /// @param seat playing seat index
    /// @return true for this machine's player and the computer players it runs
    [[nodiscard]] bool own_seat(uint8_t seat) const;
    /// Switches the local player between playing and watching on a click on their
    /// name. Watching clears the team. An empty row seats a computer and the name of
    /// such a player removes it. Any player may seat computers. The room then
    /// settles again, and a guest who was ready no longer is. A row the host
    /// empties is closed until the host clicks it again. The name of another
    /// machine's player changes nothing yet: the host is asked about it first.
    /// @param seat the row, from 0
    /// @param[in,out] names the installed names of computer players
    /// @return what became of the click
    [[nodiscard]] RowClick click_name(uint8_t seat, ui::screens_skirmish::ComputerNames& names);
    /// Tells whether this machine's player can put the player of a row out of the room:
    /// a host can, unless a launch locks the options, and only another machine's player.
    /// @param seat the row, from 0
    [[nodiscard]] bool may_reject(uint8_t seat) const;
    /// Puts another machine's player out of the open room. A person leaves with the
    /// computer players of their machine. They are told, the others see them go, and the
    /// rows are free again. A room that is settling does it as soon as it has settled.
    /// @param id the player's session id; one who has left since changes nothing
    /// @return empty on success or the reason the others could not be told
    [[nodiscard]] std::string reject_player(uint32_t id);
    /// @param seat playing seat index
    /// @return the seat's current team mark (`0..3` or `4` for no team)
    [[nodiscard]] uint8_t seat_team(uint8_t seat) const;
    /// Tells whether a press on Ready counts. A guest's does once the host's settings have
    /// come, also while the room settles again because somebody seated or removed a player,
    /// and until the host starts the battle.
    [[nodiscard]] bool takes_ready() const;
    /// Changes the guest's ready mark and publishes it to the host.
    /// @return empty on success or the reason the change failed
    [[nodiscard]] std::string toggle_guest_ready();
    /// Sends one battle-room chat line to every other seated player.
    /// @param text the line as typed, without a terminator
    /// @return empty on success or the reason the line could not be sent
    [[nodiscard]] std::string send_chat(std::string_view text);
    /// Puts one record on the channel for its recipient, as the room's match does.
    /// @param from sending player id
    /// @param to receiving player id
    /// @param bytes the record
    /// @param mode normal delivery is queued; unguaranteed delivery goes out at once
    /// @return the transport result
    [[nodiscard]] uint32_t send_directed(
        uint32_t from, uint32_t to, std::span<const uint8_t> bytes, netgame::records::Delivery mode
    );
    /// @return every battle-room chat line received so far, in arrival order
    [[nodiscard]] std::span<const LanChatLine> chat_lines() const;
    /// Takes the oldest received line that `take_chat` has not returned yet.
    /// @param[out] seat the seat that sent the line
    /// @param[out] text the line, without a terminator
    /// @return false when no line is waiting
    [[nodiscard]] bool take_chat(uint32_t& seat, std::string& text);
    /// @param seat playing seat index
    /// @return the name of the player in the seat, empty for any other seat
    [[nodiscard]] std::string player_name(uint32_t seat) const;
    /// Starts the clock of an online battle's scores: they fall due after about a minute.
    void start_score_clock();
    /// Steps the clock of the scores once. Without an online battle it stands still.
    void step_score_clock();
    /// Tells, once each time, that the scores of an online battle are due.
    [[nodiscard]] bool take_scores_due();
    /// Requests a start once the guest has confirmed both seats.
    [[nodiscard]] bool start_host();
    /// @return the match with the room's own delivery services, which send and
    ///     apply the setups and rejections of the battle menu
    [[nodiscard]] netgame::records::Session& session();
    /// @return the shared mission, player records and delivery services
    [[nodiscard]] MatchState& state();
    /// @return game rules chosen by the host, with the sides of both seats
    [[nodiscard]] KingdomsMatchSettings settings() const;
    /// Publishes the selected map and waits for both players to begin loading.
    /// @return empty on success or the reason the start failed
    [[nodiscard]] std::string start_loading();
    /// Exchanges the unit names with every other player and keeps those that all of them
    /// have. Later calls do nothing.
    /// @param units local definitions filtered by the occupied sides
    /// @param show draws the loading screen again whenever waiting_name() changes, or null
    /// @return empty once every player's list is here and the others have this machine's
    [[nodiscard]] std::string exchange_names(
        const data::defs_units::UnitTable& units, const std::function<void()>& show = {}
    );
    /// @return the unit files every player has, in this machine's order, once the names are
    ///     exchanged. The battle loads these units and no others.
    [[nodiscard]] const std::vector<std::string>& shared_units() const;
    /// @return true when some player has a unit file that another lacks. Every player of the
    ///     battle finds the same.
    [[nodiscard]] bool units_differ() const;
    /// @return the first player whose unit names have not all arrived, null when nobody is
    ///     waited for
    [[nodiscard]] const char* waiting_name() const;
    /// Asks the host for the room's map package and waits until it is saved.
    /// @return empty once the package is in the transfer folder
    [[nodiscard]] std::string fetch_map();
    /// Exchanges the unit names unless that is done. With an
    /// Open Annihilation peer, the two machines then compare a digest of every
    /// unit and weapon value they loaded and one digest per kind of script,
    /// model, feature and menu file, and refuse to play when one differs,
    /// naming the kind that differs.
    /// @param units definitions of the units every player has
    /// @param content digests of this machine's script, model, feature and menu files
    /// @return empty after receiving the peer's completion and matching checksum
    [[nodiscard]] std::string exchange_units(
        const data::defs_units::UnitTable& units, const data::content_digest::Digests& content
    );
    /// @return the current host ID, or -1 if the connection failed
    [[nodiscard]] int32_t host_id() const;
    /// @return the current host's seat index
    [[nodiscard]] uint8_t host_seat() const;
    /// Binds mounted archives and a download directory for 0x2E map transfers.
    /// @param assets mounted game files used to serve map requests, or null
    /// @param download_root directory for loose maps and saved downloads
    void bind_transfer_store(const oa::AssetStore* assets, std::filesystem::path download_root);
    /// Binds match-level combat, translation, artwork and reporting services used
    /// when a seat is dropped or the stall reject dialogue is opened on screen.
    /// @param announcements unit death and sweep services (shared kill path)
    /// @param artwork mounted game archives used to open `Reject.gui`
    /// @param labels game translation table for the countdown line
    /// @param width display width in pixels
    /// @param height display height in pixels
    /// @param report_hooks optional online match-report delivery hooks
    void bind_match_services(
        sim::combat::Announcements& announcements,
        const oa::AssetStore* artwork,
        const data::languages::TranslationTable* labels,
        int32_t width,
        int32_t height,
        const netgame::match_status::ReportHooks* report_hooks = nullptr
    );
    /// @return true while the stall reject dialogue is open on screen
    [[nodiscard]] bool reject_dialog_open() const;
    /// @return current caption in the open reject dialogue's Message child, or empty
    [[nodiscard]] std::string reject_dialog_message() const;
    /// Draws the open reject dialogue over the battle frame, which the battle has dimmed.
    /// @param store mounted game archives for panels and fonts
    /// @param[in,out] frame destination frame
    /// @param[in,out] cache picture and font cache
    /// @param[out] drawn_lines optional list receiving each caption line drawn
    /// @return empty on success or a description of what could not be drawn
    [[nodiscard]] std::string draw_reject_dialog(
        oa::AssetStore& store,
        present::surface::Frame& frame,
        PictureCache& cache,
        std::vector<std::string>* drawn_lines = nullptr
    );
    /// Handles a menu event while the reject dialogue is open (for example its Reject button).
    /// @param event battle input event
    /// @param sound session mixer that plays the pressed button's sound, null for none
    /// @return true when the event activated a control on the open reject dialogue
    bool handle_reject_input(const MenuEvent& event, GameSound* sound = nullptr);
    /// Trades the final scores with every other player once the match has its
    /// result. Asks again four times a second until each has answered.
    /// @return true once no other player is still to be asked or heard
    [[nodiscard]] bool scores_settled();
    /// Requests a missing map file from the supplying seat through 0x2E.
    /// @param path game-relative map path
    /// @param seat supplying seat
    /// @return true when the transfer slot was allocated and the request sent
    [[nodiscard]] bool request_map_file(std::string_view path, const KingdomsPlayer& seat);
    /// @return 1 while any 0x2E transfer is incomplete, otherwise 0
    [[nodiscard]] uint8_t file_transfer_pending() const;
    /// @return lowest whole percentage across active 0x2E transfers (100 when idle)
    [[nodiscard]] uint8_t file_transfer_progress() const;
    /// Pumps ready and roster acknowledgements at the loader's wait point.
    /// @param owner active match
    /// @param send publishes the loaded flag and host assignments
    /// @return true while the load can proceed
    [[nodiscard]] bool poll_load(void* owner, uint32_t (*send)(void*));
    /// Sends this player's commander and applies every other player's placement and completion.
    /// @param[in,out] build match construction and activity services
    /// @param types each seat's starting unit, by seat number; the local seat's is not read
    /// @return empty once every placement has completed, otherwise the network error
    [[nodiscard]] std::string exchange_commanders(
        sim::orders::ConstructionEnv& build,
        const std::array<uint16_t, OA_KINGDOMS_PLAYER_COUNT>& types
    );
    /// Ends the loading of a battle whose map's script places the players' units.
    /// @return empty once the battle can run, otherwise why it cannot
    [[nodiscard]] std::string enter_scripted_battle();
    /// Flushes the room's active channels at the network step.
    /// @param now current scaled display time
    /// @param force send even when a channel is not due
    /// @return whether delivery is still working
    [[nodiscard]] bool flush(uint32_t now, bool force);
    /// Queue a clock probe when the match timer calls for one.
    void send_ping();
    /// Reports this seat's current placement to a peer or to the whole room.
    /// @param seat controlled seat
    /// @param destination receiving player id, zero for broadcast
    /// @param request nonzero for a placement confirmation request
    void send_status(const KingdomsPlayer& seat, uint32_t destination, uint8_t request);
    /// Applies the events and updates the other machines have sent.
    /// @param rules live settings used to rotate full state records
    /// @param hooks services for the remote owner's unit window
    /// @param events construction, script and combat services for the current match
    /// @param victory mission controller for placement acknowledgements
    /// @param pace whether to wait for the other machine's update of this tick
    /// @return false on a failed send, receive or malformed update
    [[nodiscard]] bool dispatch(
        const KingdomsMatchSettings& rules,
        const netgame::match_status::UnitStreamHooks& hooks,
        const netgame::records::Session& events,
        const netgame::records::StatusVictory& victory,
        LanPace pace
    );
    /// Samples the display clock on each loading pass. The rate is the display's own scale.
    /// @param display active display, kept for the rest of the load
    /// @param clock elapsed-seconds source
    void
    bind_load_clock(const media::video::DisplayTables& display, media::video::ClockHooks clock);
    /// Names what goes on while the match loads and this machine waits for the others.
    ///
    /// Loading holds the game's frame loop until every player is through, which takes as long
    /// as the slowest machine needs. The War Room's session is served from that loop, and its
    /// service drops a player who leaves its probes unanswered. This is called at every pass
    /// and every wait of the loading, several times a second.
    /// @param service what to run; empty runs nothing
    void bind_wait_service(std::function<void()> service);
    /// Finishes the load screen once the gate is open.
    /// @return false when the advertising machine has already left
    [[nodiscard]] bool close_load_screen();
    /// @return true for the seat of a player who left while the match loaded and whom the
    /// battle's first tick takes out
    [[nodiscard]] bool left_loading(uint8_t seat) const;
    /// @return true until the load screen has been closed
    [[nodiscard]] bool load_screen_open() const;
    /// @return true when the advertising machine left the open room, or left before the load
    /// screen closed
    [[nodiscard]] bool creator_left() const;
    /// @return true once the host has put this guest out of the open room
    [[nodiscard]] bool rejected() const;
    /// @return the stage reached by both the connection and room controls
    [[nodiscard]] LanStage stage() const;
    /// @return the current compatible row, or null if there is no selection
    [[nodiscard]] const ui::frontend::messages::ListedGame* selection() const;
    /// @return the playing seats, this machine's first, and the remaining vacant seats
    [[nodiscard]] const KingdomsGame& game() const;
    /// @return the settings published by the host on either machine
    [[nodiscard]] const KingdomsPlayerInfo& host_info() const;
    /// @param seat playing seat index
    /// @return the seat's current local or received setup
    [[nodiscard]] const KingdomsPlayerInfo& info(uint8_t seat) const;

  private:

    struct Room;
    std::unique_ptr<Room> room;
    friend class LoadProbe;
};

/// Finds the side a press on a player's side button takes next.
///
/// @param playable the sides with a starting commander, by number and name
/// @param at place in `playable` of the side the player has now
/// @param room the battle room, whose refused sides are passed over; null for
///        a skirmish, which refuses none
/// @return place of the next side, wrapping at the end; `at` when every other
///         side is refused
[[nodiscard]] std::size_t next_side(
    std::span<const std::pair<uint8_t, std::string>> playable, std::size_t at, const LanRoom* room
);

/// Drives the room's own loading calls from a recording. The match does not use it.
class LoadProbe {
  public:

    /// Installs the two seats and the room's send path without opening a peer socket.
    /// @param room host or guest room
    /// @param local this machine's player id
    /// @param remote the other machine's player id
    static void arm(LanRoom& room, uint32_t local, uint32_t remote);
    /// Has the room's waits read a clock that only the check moves. Rooms can share one.
    /// @param[in,out] now_ms the clock in milliseconds, moved on to the room's own time
    ///        when it is behind; it must outlive the hold
    static void hold_clock(LanRoom& room, std::atomic<uint32_t>& now_ms);
    /// Lets the room's clock run again from where it was held. A closing room needs it, as it
    /// waits a moment for what it sent to be read.
    static void release_clock(LanRoom& room);
    /// Moves the room to a stage the loader can enter.
    static void reach(LanRoom& room, LanStage stage);
    /// Marks the other seat as having started to load.
    static void mark_remote_loading(LanRoom& room);
    /// Asks the room's own admission check to judge one recorded record.
    /// @return the room's decision
    [[nodiscard]] static bool accept_record(LanRoom& room, std::span<const uint8_t> bytes);
    /// Queues one recorded record for the next load pass to dispatch.
    static void feed(LanRoom& room, std::span<const uint8_t> bytes);
    /// Takes the records the room queued, then clears that list.
    [[nodiscard]] static std::vector<std::vector<uint8_t>> take_sent(LanRoom& room);
    /// Stores one progress value in every input the load sample reads.
    static void set_progress(LanRoom& room, uint8_t percent);
    /// @return the types of the records that opened the room, as kept for its report
    [[nodiscard]] static std::string_view kept_records(const LanRoom& room);
    /// Replies with a finished name list on later loading passes.
    static void arm_name_finish(LanRoom& room);
    /// Changes the data the session keeps for this machine's player, which tells the others.
    /// The game never does it during a battle.
    /// @return false when the session refused the data
    [[nodiscard]] static bool announce_data(LanRoom& room, std::span<const uint8_t> data);
    /// Marks the connection failed so the host id is no longer available.
    static void note_link_failed(LanRoom& room);
    /// @return the match the room is loading
    [[nodiscard]] static KingdomsGame& game(LanRoom& room);
    /// Closes one row of the room, as the host's click does.
    static void close_row(LanRoom& room, uint8_t seat);
    /// @return one seat's published settings
    [[nodiscard]] static KingdomsPlayerInfo& info(LanRoom& room, uint8_t seat);
    /// @return the delivery services the loaded announcement uses
    [[nodiscard]] static netgame::records::RecordSession& delivery(LanRoom& room);
    /// @return the host's start assignment
    [[nodiscard]] static netgame::records::StartRoster& roster(LanRoom& room);
    /// Marks the mission selected and leaves start positions in seat order.
    static void prepare_mission(LanRoom& room);
    /// @return the IPv4 address of a seated player's machine: for this machine's
    /// player, the address its messages carry (zeros: found per destination);
    /// for another, the one it advertises, which can be its router's; zeros for
    /// an unknown player
    [[nodiscard]] static std::array<uint8_t, 4> player_address(LanRoom& room, uint32_t id);
    /// Dispatches records queued for the room and lets it answer them.
    /// @return false when the room rejects a record or stops sending
    [[nodiscard]] static bool dispatch(LanRoom& room);
    /// Sends this machine's current settings the way a change in the room does.
    static void publish_setup(LanRoom& room);
    /// Records whether the other machine has announced itself as this engine.
    /// The room reads the flag when it sends, so set it before the seats are armed. A
    /// host's unit limit is held to what the seated players can play, as when one sits down.
    static void note_engine_peer(LanRoom& room, bool announced);
    /// Binds the match services a running match would bind, for admission checks.
    static void bind_events(LanRoom& room, const netgame::records::Session& events);
};

/// Configures a room for a battle launched from the War Room. A host's room
/// is opened too; a guest's waits for search_launched_room.
///
/// The room names its player with `player` and its game with `session`, so
/// the advertised session name is the length-prefixed game, host and map
/// the session layer writes. The launch's `mission` names the map the
/// battle plays. A host also sets `password`. `local` is the interface to
/// bind, empty for every interface, and `advertised` the address this machine's messages
/// carry, empty for its own.
///
/// @param[in,out] room the room to configure; not yet open
/// @param hosting true to host the battle, false to join it
/// @param player the War Room login name, which names this machine's player
/// @param session the launch reply's session name, whose first 15 characters name the game
/// @param password the launch reply's password, empty for an open battle
/// @param mission the launch reply's mission text, which names the map
/// @param local address of the local interface, empty for every interface
/// @param target address to search when joining, empty for a subnet search
/// @param advertised the address the other players reach this machine at
/// @param maps installed names for the life of the room
/// @return empty on success or the reason the room could not be prepared
[[nodiscard]] std::string prepare_launched_room(
    LanRoom& room,
    bool hosting,
    std::string_view player,
    std::string_view session,
    std::string_view password,
    std::string_view mission,
    const std::string& local,
    const std::string& target,
    const std::string& advertised,
    std::span<const std::string> maps
);

/// Looks for a launched battle's host and joins it when it is listed and the
/// password opens it. Call it each frame until the room leaves stage idle.
///
/// @param[in,out] room the guest room prepare_launched_room configured
/// @param password the launch reply's password, empty for an open battle
/// @param maps installed names for the life of the room
/// @param wait true to wait for answers, which a scripted match does so it
///        spends no frames; false keeps the player's frames moving
/// @return empty on success or the reason the join failed; empty with no
///         selection while the host is still not listed
[[nodiscard]] std::string search_launched_room(
    LanRoom& room, std::string_view password, std::span<const std::string> maps, bool wait
);

/// Takes one step of a scripted match's launched room toward the battle. In
/// a player's room the players press Ready and Play themselves.
///
/// A seated guest marks itself ready; a host whose guests are ready starts
/// once the room holds as many players as the launch is for. Every other
/// stage is left to the room's own poll.
///
/// @param[in,out] room the launched room
/// @return empty on success or the reason the step failed
[[nodiscard]] std::string advance_launched_room(LanRoom& room);

/// Hosts or joins a game through guest readiness.
/// @param hosting true to advertise, false to search for the host
/// @param[out] output session progress and wire bytes
/// @param services the run's
/// @param local address of the local interface
/// @param target address to search when joining
/// @param player this machine's player name, empty for the default
/// @param game the game's name, empty for the default
/// @param advertised the address the other players reach this machine at, empty for its own
/// @return empty on success or the reason the connection stopped
[[nodiscard]] std::string exchange_lan_setup(
    bool hosting,
    std::ostream& output,
    const oa::ui::game_switch::GameServices& services,
    const std::string& local,
    const std::string& target,
    const std::string& player,
    const std::string& game,
    const std::string& advertised
);

} // namespace oa::kingdoms::app
