// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The connection and battle room of a local network game.
#include "lan.hpp"
#include "oa/kingdoms/data/content_digest.hpp"
#include "oa/kingdoms/data/defs_misc.hpp"
#include "oa/kingdoms/data/defs_units.hpp"
#include "oa/kingdoms/netgame/records/record_types.hpp"
#include "oa/kingdoms/sim/core/seats.hpp"
#include "oa/netgame/transport/wire.hpp"

#include "campaign.hpp"
#include "game_sound.hpp"
#include "match_state.hpp"
#include "menu_controls.hpp"
#include "oa/kingdoms/app/menu_input.hpp"
#include "load_clock.hpp"
#include "skirmish.hpp"
#include "unit_ceiling.hpp"
#include "widget_desk.hpp"
#include "widget_shift.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "prepare_seat.hpp"
#include "oa/base/bytes.hpp"
#include "oa/base/rand15.hpp"
#include "oa/base/sha256.hpp"
#include "oa/base/text.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/mod_profile.hpp"
#include "oa/data/mutator_library/library.hpp"
#include "oa/data/mutators/loadout.hpp"
#include "oa/data/map_pack/map_name.hpp"
#include "oa/netgame/room_loadout/room_loadout.hpp"
#include "oa/data/mission_bind.hpp"
#include "oa/kingdoms/data/languages.hpp"
#include "oa/kingdoms/netgame/control.hpp"
#include "oa/kingdoms/netgame/launch.hpp"
#include "oa/kingdoms/netgame/lobby/battle_room.hpp"
#include "oa/kingdoms/netgame/session.hpp"
#include "oa/kingdoms/session/recorder.hpp"
#include "oa/kingdoms/session/recording.hpp"
#include "oa/kingdoms/session/recording/game_file.hpp"
#include "oa/kingdoms/netgame/lobby/roster.hpp"
#include "oa/kingdoms/netgame/lobby/seats.hpp"
#include "oa/kingdoms/netgame/lobby/selection.hpp"
#include "oa/kingdoms/sim/combat.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/core/remote.hpp"
#include "oa/kingdoms/ui/console/message_ring.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"
#include "oa/kingdoms/netgame/match_status/reports.hpp"
#include "oa/kingdoms/netgame/match_status/unit_stream.hpp"
#include "oa/kingdoms/netgame/records/status_records.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/transport/receive.hpp"
#include "oa/kingdoms/sim/orders/construction_orders.hpp"
#include "oa/kingdoms/ui/frontend/lobby.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"
#include "oa/kingdoms/ui/frontend/screens.hpp"
#include "oa/kingdoms/ui/multiplayer.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/ui/screens_skirmish/room_controls.hpp"
#include "oa/kingdoms/ui/screens_skirmish/seating.hpp"
#include "oa/netgame/transport/presence_codec.hpp"
#include "oa/netgame/vote_reject.hpp"
#include "oa/netgame/socket/socket_host.hpp"
#include "oa/netgame/transport/frame.hpp"
#include "oa/netgame/transport/session.hpp"
#include "oa/platform/system.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <deque>
#include <vector>
#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <ostream>
#include <span>
#include <sstream>
#include <string_view>
#include <thread>
#include <variant>

namespace oa::kingdoms::app {
namespace {
namespace wire = oa::netgame;
namespace sock = wire::sock;
namespace session = wire::session;
namespace identity = netgame::session;
namespace lobby = netgame::lobby;
namespace control = netgame::control;
namespace records = netgame::records;
namespace record_type = records::record_type;
namespace votes = wire::match;
namespace seats = sim::core::seats;
namespace transport = netgame::transport;

constexpr auto layout = records::kingdoms_record_layout();
constexpr uint32_t wait_ms = 30000; // the longest wait for a step of the open room
/// How long a guest may take to settle in a room, or to settle again when another player comes. It is
/// shorter than `wait_ms`, so that the guests who wait for the same player are still there.
constexpr uint32_t settle_ms = 25000;
constexpr uint32_t second_ms = 1000;
// An update goes out once. A step on fixed steps that lacks one plays on as soon as that
// player's next one comes. When none comes for this long, both machines may have lost one and
// wait for each other. A slow machine or one still entering the battle needs less, and giving
// up on it would make the battle depend on its speed.
constexpr uint32_t lost_update_ms = 10000;
/// How far a player who has left a match on fixed steps may stand behind and
/// still have played every tick: a second of updates lost on their way.
constexpr uint32_t left_level_ticks = 30;
constexpr uint32_t scores_wait_ms = 250; // the pause between requests for the final scores
constexpr uint32_t pump_ms = 10;
constexpr uint8_t unset_colour = 255;
constexpr uint8_t ready = 0x20, start_requested = 0x40, entering = 0x80;
constexpr uint8_t left_the_game = 1; ///< why a player was taken out: it left
constexpr int32_t network_mission = 3;
// Scaled display ticks between load samples. The scale is the display's rate.
constexpr uint32_t load_clock_step = 0x3c;
// Most frames one loading pass reads after its first, so a flood cannot hold it.
constexpr int load_reads = 64;
// The most a player's kept messages take while this machine cannot use them yet, 4 MiB. A
// machine that loads slowly keeps what the others already play. Theirs is a few kilobytes a
// second, so this holds many minutes of it.
constexpr std::size_t most_kept_bytes = std::size_t{4} * 1024 * 1024;
// The most lines of talk the battle room keeps. Its screen takes each line as it comes.
constexpr std::size_t most_chat_lines = 512;
// The most record types the opening room's report lists, which is one line of the log.
constexpr std::size_t most_reported_records = 1024;
constexpr uint8_t player_count_mask = 0x0f;
constexpr int32_t joining = 2, in_play = 3;
constexpr char stock_map[] = "abnar's terrace";
// The names a room uses when the player gives none.
constexpr char host_name[] = "Host";
constexpr char guest_name[] = "Join";
static_assert(identity::player_name_limit < sizeof KingdomsPlayer::name);
static_assert(identity::player_name_limit == ui::multiplayer::host_player_limit);
constexpr char game_name[] = "Capture";
// A battle room over a local network seats at most eight players.
constexpr uint8_t seat_limit = 8;
/// What a vote asks, the player's id and why the vote is open (view_kind::vote).
constexpr std::size_t vote_message_bytes = 1 + sizeof(uint32_t) + 1;
constexpr uint16_t host_units = 150, guest_units = 100;
// The most units a launch may ask for without a mod's profile. The service that writes it
// keeps the original game's.
constexpr int32_t most_launched_units = OA_KINGDOMS_RELEASED_UNIT_MODULUS_MAX;
constexpr uint8_t playing_seat = 1, computer_seat = OA_KINGDOMS_NET_ROLE_NO_LOBBY;
constexpr uint16_t computer_units = 100;
constexpr uint8_t creon_allowed = 8; ///< the room lets its players choose Creon
constexpr uint8_t initial_high_flags = creon_allowed;
constexpr uint8_t creon_side = 7;
// The most places a launched battle's room can have.
constexpr int32_t most_launched_places = 6;
constexpr uint8_t host_rule_byte = 1;
constexpr uint8_t host_options = OA_KINGDOMS_INFO_LOW_OPTION | OA_KINGDOMS_INFO_MAPPING |
                                 OA_KINGDOMS_INFO_LINE_OF_SIGHT | OA_KINGDOMS_INFO_MONARCH_DEATH |
                                 OA_KINGDOMS_INFO_RANDOM_START | OA_KINGDOMS_INFO_NO_MAP_SCRIPT;

namespace mut = oa::data::mutators;

/// Returns the settings of the network game a launch started; all zero for
/// a room the player opened.
const ui::frontend::FrontendMissionSetup& live_settings() {
    return *netgame::launch::net_get_online_launch_block();
}

/// Returns the players the launched battle is for, 0 when the launch sets no
/// limit, which a limit below two does not.
int32_t launched_places() {
    const int32_t limit = live_settings().player_limit;
    return limit > 1 ? std::min(limit, most_launched_places) : 0;
}

/// The name a sentence gives a machine's mod.
std::string mod_named(const std::optional<wire::PresenceMod>& mod) {
    return mod ? "the mod " + mod->name : std::string{"no mod"};
}

/// Displays a frame without changing the stream's number format.
std::string hex_bytes(std::span<const uint8_t> bytes) {
    constexpr char digits[] = "0123456789abcdef";
    std::string line;
    for (auto byte : bytes) {
        line += digits[byte >> 4];
        line += digits[byte & 15];
    }
    return line;
}

/// Finds a named child widget anywhere inside a parsed GUI tree.
const formats::gui::Widget*
find_widget_named(const formats::gui::Widget& root, std::string_view name) {
    if (same_name(root.name.text, name))
        return &root;
    for (const auto& child : root.children) {
        if (const auto* found = find_widget_named(child, name))
            return found;
    }
    return nullptr;
}

/// Live frontend `Reject.gui` window held as toolkit records while a remote seat is late.
struct LiveRejectDialog {
    formats::gui::Widget root{};
    std::unique_ptr<WidgetDesk> desk{};
    std::string shown{}; ///< countdown line last written to the room's log

    ui::frontend::RejectPlayer& record() {
        return *reinterpret_cast<ui::frontend::RejectPlayer*>(&desk->window(desk->root()));
    }
};

/// Completes the alliance-table reset scope after a seat is dropped.
/// The alliance scope destructor performs no cleanup work.
void end_alliance_reset_scope(void*) noexcept {
}

} // namespace

/// A frame kept until it can be read, with the players it is from and to.
struct KeptFrame {
    uint32_t from{}, to{};
    std::vector<uint8_t> bytes;
};

/// One player's messages that this machine cannot use yet, in the order they came.
class Backlog {
  public:

    /// @return true when nothing is kept
    bool empty() const { return frames.empty(); }

    /// @return the oldest message, of which there must be one
    const KeptFrame& front() const { return frames.front(); }

    /// Keeps one more message.
    /// @return false when the player's messages would take more than `most_kept_bytes`
    [[nodiscard]] bool keep(KeptFrame frame) {
        const auto size = cost(frame);
        if (size > most_kept_bytes - kept)
            return false;
        kept += size;
        frames.push_back(std::move(frame));
        return true;
    }

    /// Takes the oldest message, of which there must be one.
    KeptFrame take() {
        auto frame = std::move(frames.front());
        frames.pop_front();
        kept -= cost(frame);
        return frame;
    }

    void clear() {
        frames.clear();
        kept = 0;
    }

  private:

    /// A message of a few bytes takes more room for its entry than for itself.
    static std::size_t cost(const KeptFrame& frame) { return sizeof frame + frame.bytes.size(); }

    std::deque<KeptFrame> frames{};
    std::size_t kept{};
};

/// Owns the socket, send channels and every player's receive ring until close.
struct LanRoom::Room : MatchState {
    friend class LoadProbe;
    bool hosting{};
    std::ostream& out;
    const oa::ui::game_switch::GameServices& services;
    sock::Host socket{};
    sock::HostConfig config{.bind_ip = {127, 0, 0, 1}, .enum_target = {127, 0, 0, 1}};
    KingdomsNetSession network{};
    std::array<uint8_t, wire::max_receive_frame_bytes> packet{};
    session::Session& connection = delivery.delivery;
    records::Session match{game, network, env, info, packet};
    std::array<KingdomsNetPlayerSetup, OA_KINGDOMS_PLAYER_COUNT> setups{};
    sim::orders::ConstructionEnv* construction{};
    records::StatusSession placements{delivery, std::span(info).first<OA_KINGDOMS_PLAYER_COUNT>()};
    const records::Session* events{};
    const records::StatusVictory* result{};
    const KingdomsMatchSettings* rules{};
    const netgame::match_status::UnitStreamHooks* stream{};
    // Each other player's monarch: its type, and the slot its placement named.
    std::array<uint16_t, seat_limit> commander_types{}, commander_slots{};
    std::array<bool, seat_limit> commander_built{};
    records::UnitNameExchange names{delivery, selected.header, setups};
    records::TransferSession files{delivery, 0, {}, {}};
    control::MapTransferStore transfer_store{};
    control::StallMonitor stall_monitor{};
    votes::VoteBoard vote_board{};
    uint32_t vote_seconds{};        ///< a vote someone asked for; 0 without votes
    uint32_t silent_vote_seconds{}; ///< a vote on a player who stopped answering
    int32_t drop_timeout_secs{skirmish_settings().multi_timeout_secs};
    bool drop_allowed{skirmish_settings().can_drop_player != 0};
    sim::combat::Announcements* announcements{};
    const oa::AssetStore* artwork{};
    const data::languages::TranslationTable* labels{};
    int32_t display_width{};
    int32_t display_height{};
    netgame::match_status::ReportHooks report_hooks{};
    /// The clock of an online battle's scores, which stands still while no battle is online.
    netgame::match_status::ReportLaunch score_clock{};
    bool scores_due{};
    std::unique_ptr<LiveRejectDialog> reject_dialog{};
    std::array<char, OA_KINGDOMS_MESSAGE_TEXT_BYTES> notice_buffer{};
    // This machine's own names, and room for those of players who may have more.
    std::array<std::vector<records::UnitName>, seat_limit> keys{};
    wire::Condenser condenser{};
    // One directed channel for each seat. The local seat's is unused.
    std::array<wire::SendChannel, seat_limit> directed{};
    wire::SendChannel broadcast{};
    // Each other player's records, taken off the ring in the ticks they are due.
    wire::FrameReceiver receiver{};
    // The last frame read, while an earlier one of its sender still has records to apply.
    std::optional<KeptFrame> waiting{};
    // Each player's frames of play that overtook its last loading records, in the
    // order they came. Play goes in datagrams, loading on the stream before it.
    std::array<Backlog, seat_limit> held{};
    // Each player's records that came before this machine could take them, from the
    // first one of `too_early` on, in the order they came.
    std::array<Backlog, seat_limit> set_aside{};
    // The players who left a match on fixed steps. Their units stay as their
    // last update left them, and no later update is waited for.
    std::array<bool, seat_limit> departed{};
    // The players who have gone since the loading began. Nobody waits for them or listens to
    // them. They keep their seats until every machine has given out its units by the players
    // the match started with, and until this machine can end what units they have.
    std::array<bool, seat_limit> gone_loading{};
    /// Lines for the battle's messages, kept until its next step can show them: who left while
    /// it loaded, and what a player's own words did to a vote.
    std::vector<std::string> notices{};
    bool end_told{}; ///< the player has read that the battle ended while it loaded
    uint32_t local_id{}, remote_id{};
    std::optional<uint32_t> scores_asked{}; ///< when the final scores were last asked for
    bool names_agreed{};                    ///< every player's unit names are here
    bool units_differ{};                    ///< some player has a name that another lacks
    /// The names that every player has, in this machine's order.
    std::vector<std::string> shared_units{};
    bool peers_gone{}; ///< the last other player has left the session itself
    LanStage stage{LanStage::idle};
    using ListedGame = ui::frontend::messages::ListedGame;
    using Descriptions = ui::frontend::messages::GameDescriptions;
    Descriptions listed{};
    std::array<wire::dplay::SessionEntry, std::tuple_size_v<Descriptions>> endpoints{};
    bool list_changed{};
    /// The mutators changed since keep_wild_seat last looked at them.
    bool wild_seat_due{};
    std::size_t listed_count{}, chosen{};
    std::span<const std::string> maps{};

    /// @return true when the host's map name can only name a file in the map folder
    static bool plain_map_name(std::string_view name) {
        return name.find_first_of("/\\:") == std::string_view::npos &&
               name.find("..") == std::string_view::npos;
    }

    /// Accepts only installed maps when the host changes the room selection.
    bool installed(std::string_view name) const {
        return (maps.empty() && same_name(name, stock_map)) ||
               std::ranges::any_of(maps, [&](const auto& item) { return same_name(name, item); });
    }

    std::function<std::optional<wire::PresenceMapPack>(std::string_view)> installed_pack{};
    std::function<bool(const wire::PresenceMapPack&)> has_release{};
    bool awaits_mutators{}; ///< a guest without the host's mutators stays to fetch them
    bool lacking{};         ///< the last build of the host's list failed
    bool wrong_pack{};      ///< this guest has another release of the selected pack
    bool repacked{};        ///< the host's pack may have changed: the guests must hear of it

    /// A guest must have the selected pack before it can mark itself ready.
    bool missing_pack() const {
        if (hosting)
            return false;
        const std::string_view name(info[host_seat].map_name);
        const auto split = oa::data::map_pack::split_pack_map_name(name);
        return split && (wrong_pack || !installed(name));
    }

    /// Takes back the ready mark of a guest without the map pack the host chose.
    /// No player sends a pack, so the battle could not start on this machine.
    /// @return true when the guest was ready
    bool unready_without_packages() {
        if (hosting || !(info[local].session_flags & ready) || (!lacking && !missing_pack()))
            return false;
        set_own_ready(false);
        if (stage == LanStage::ready)
            stage = LanStage::seated;
        return true;
    }

    bool connected{};
    bool failed{};
    bool hold_wire{};
    bool load_screen{true};
    bool creator_left{};
    bool rejected{};                     ///< the host put this guest out of the open room
    std::optional<uint32_t> rejecting{}; ///< whom the host puts out once the room is settled
    std::vector<uint32_t> refused{}; ///< whom the host puts out of the open room at its next step
    // Other machines' players who were taken out of the open room, until the message that
    // they left the session is read. Nobody seats them again or listens to them meanwhile.
    // The next player to join after that message can have the same id.
    std::vector<uint32_t> unseated{};
    lobby::ColourOwners owners{};
    // The agreement with each Open Annihilation player. It travels only
    // between two such machines, each record alone in its frame: the host
    // and each guest exchange the room's, and every pair the data digests.
    std::array<bool, seat_limit> engine_seat{};
    /// This machine shows what other players send for the view alone, and tells them so.
    bool reads_views{};
    std::string computer_name_format{}; ///< setup.ai-player-name-format, or empty
    /// The other machines that said so. No other machine is sent such a record.
    std::array<bool, seat_limit> peer_reads_views{};
    std::vector<LanRoom::ViewMessage> view_messages{}; ///< arrived and not yet shown
    // The seats of computer players that other machines run. A machine's own
    // player joins first, so a later player from the same machine is a computer.
    std::array<bool, seat_limit> remote_computer{};
    // Only labels cross the network. The choices that start scripts stay on their owner.
    std::array<std::optional<wire::PresenceBrain>, seat_limit> brain_labels{};
    std::array<std::array<bool, seat_limit>, seat_limit> brain_sent{}; ///< computer, then recipient
    // Keep the session id and colour reserved even when the loader needs the
    // row empty. These players have no army or owner clock.
    std::array<uint32_t, seat_limit> registering{};
    // The rows the host closed: nobody can take them until it opens them again.
    std::array<bool, seat_limit> closed{};
    std::array<std::optional<wire::PresenceRecord>, seat_limit> peer_room{};
    std::function<bool()> files_differ{};
    std::function<void()> wait_service{}; // LanRoom::bind_wait_service
    std::array<bool, seat_limit> differing_files{};
    // Each player's agreement digests, in the order exchange_units sends them:
    // unit and weapon values, then scripts, models, features and menus.
    std::array<std::array<std::optional<wire::PresenceDigest>, 5>, seat_limit> peer_data{};
    std::array<std::size_t, seat_limit> peer_data_count{};
    const oa::data::mod_profile::ModProfile* profile{};
    /// The profile whose unit limits hold the room (LanRoom::limit_units); null for none.
    const oa::data::mod_profile::ModProfile* unit_profile{};
    std::vector<mut::ResolvedMutator> own_mutators{}, played{};
    std::filesystem::path mutators_folder{};
    std::string problem{};
    uint32_t began{};
    /// When a frame last came from each player, from the start of loading on.
    std::array<uint32_t, seat_limit> heard{};
    BaseOffer base_offer{};
    uint32_t load_stamp{};
    std::chrono::duration<double> next_load_pass{};
    std::optional<uint32_t> room_pinged{}; ///< when the open room last measured the way
    const media::video::DisplayTables* load_display{};
    media::video::ClockHooks load_clock{};
    std::vector<std::vector<uint8_t>> sent_records;
    std::vector<std::vector<uint8_t>> inbox;
    size_t system_message_size{};
    std::array<uint8_t, sizeof(records::wire::JoinData)> join_data{};
    /// The last look at the socket found no further message.
    bool wire_empty{};
    /// Several frames are being applied as one; the late-player scan waits for the last.
    bool catching_up{};
    /// How the match being dispatched keeps time with the other machines.
    LanPace pace{LanPace::live};
    // Battle-room chat lines received from the other players, in arrival
    // order, and how many of them the room's screen has already taken.
    std::vector<LanChatLine> chat_lines;
    std::size_t chat_taken{};
    uint32_t send_time{};
    // Settings and colour records received from each seat in the room.
    std::array<bool, seat_limit> setup_from{}, colour_from{};
    // The ids of the player whose record is being judged and of the player it was sent to.
    uint32_t sender{}, recipient{};
    // A player was seated or left after the room opened.
    bool joined{};
    // The host gave one of this machine's computer players another colour.
    bool recoloured{};
    // Frames from players the session has not listed yet.
    std::vector<KeptFrame> early;
    std::string player_name, game_title;
    /// Keeps the game for a recording. Null when it is not recorded.
    std::unique_ptr<oa::kingdoms::session::recorder::Recorder> recorder;
    oa::kingdoms::session::recording::game_file::BroadcastCopies recorded_broadcasts{};
    /// The last datagram taken from the socket, sealed as it arrived.
    std::vector<uint8_t> arrived;
    std::string recording_note;
    std::string recording_problem; ///< why the finished recording is not whole
    /// The recording this battle wrote. Empty when it wrote none or the write failed.
    std::filesystem::path kept_recording;
    std::string battle_map_name{stock_map};
    bool game_named{};
    bool map_named{}; ///< a launch named the map
    bool launched{};  ///< a launch named the rules
    /// The battle still sends on the loading stream, until the others have begun it too.
    bool opening_stream{};
    /// Tells whether an installed map has a script. Without it none has.
    std::function<bool(std::string_view)> has_script;
    /// A search that does not wait asks again this long after its last request.
    static constexpr uint32_t request_interval_ms = 1000;
    std::optional<uint32_t> asked{};
    std::string received{}; ///< the types of the records that opened the room, for its report
    std::size_t received_count{};
    bool frames_shown{}; ///< LanRoom::show_frames
    // Each machine lists its own controller first and the other players
    // in the order they arrived. The host publishes map starts by player
    // ID, independently of the local seat numbers.
    static constexpr uint8_t local = 0, remote = 1;
    // A guest learns the host's seat when the host's player is seated.
    uint8_t host_seat;
    const uint8_t guest_seat;

    /// Sets up the empty seats before their network ids become available.
    Room(bool host, std::ostream& output, const oa::ui::game_switch::GameServices& run_services)
        : hosting(host), out(output), services(run_services), host_seat(host ? local : remote),
          guest_seat(host ? remote : local) {
        player_name = hosting ? host_name : guest_name;
        game_title = game_name;
        // A fresh session clears chat and leaves vacant IDs after every real
        // player in the network unit pool. Retain our own join data.
        const auto own_data = info[local];
        lobby::net_reset_player_roster(
            game,
            0,
            {.context = this,
             .info_for = info_for,
             .set_status = set_status<info_for>,
             .clear_chat = [](void*, KingdomsGame& state) {
                 ui::console::clear_message_ring(state);
             }}
        );
        info[local] = own_data;
        selected.header.kind = network_mission;
        game.local_seat = local;
        game.periodic_seat = local;
        game.match_phase = joining;
        owners.fill(lobby::colour_free_mark);
        auto& own = info[local];
        own.host = hosting;
        own.colour = unset_colour;
        own.lobby_role = playing_seat;
        own.unit_modulus_low = hosting ? host_units : guest_units;
        own.flags_hi = initial_high_flags;
        sim::core::phases::info_alliance_mark(own).mark = ui::multiplayer::no_team;
        if (hosting) {
            std::memcpy(own.map_name, stock_map, sizeof stock_map);
            own.session_flags = host_rule_byte;
            own.flags = host_options;
        }
    }

    ~Room() { leave(); }

    /// Leaves the session; a second call does nothing.
    void leave() {
        // The recording ends with the battle as it stood, before the end of
        // every unit that still lived, which the battle queued as it went.
        if (recorder) {
            recorder->finish(game.sim_tick);
            recording_problem = recorder->problem();
            if (recording_problem.empty())
                kept_recording = recorder->file();
        }
        recorder.reset();
        if (connected) {
            // A match of a set length ends for both players at once.
            if (pace == LanPace::live)
                flush();
            sock::host_close(&socket);
            connected = false;
            // What the match still sends while it is taken down has nobody to reach.
            peers_gone = true;
        }
    }

    /// Opens both DirectPlay endpoints on the selected local interface.
    bool open() {
        if (!sock::host_open(&socket, config))
            return false;
        connected = true;
        if (!identity::bind_identity(
                connection, socket.engine, sock::host_session_backend(&socket)
            ))
            return false;
        if (!hosting) {
            socket.engine.browser_sessions = endpoints;
            socket.engine.browser_context = this;
            socket.engine.accept_session =
                [](void* context, std::size_t slot, const wire::dplay::SessionEntry& answer) {
                    return static_cast<Room*>(context)->accept_game(slot, answer);
                };
        }
        if (hosting && launched && launched_places() != 0)
            connection.max_players = static_cast<uint32_t>(launched_places());
        session::session_set_guaranteed(&connection, true);
        return true;
    }

    /// Publishes the host's rule bytes and three length-prefixed names:
    /// the game, this machine's player and the battle's map.
    bool advertise() {
        return identity::publish_advertisement(
            connection,
            game_title.c_str(),
            player_name.c_str(),
            battle_map_name.c_str(),
            info[local]
        );
    }

    /// Lists the host's game again under the map now chosen.
    bool advertise_map() {
        battle_map_name = info[local].map_name;
        return identity::update_advertisement(
            connection,
            game_title.c_str(),
            player_name.c_str(),
            battle_map_name.c_str(),
            info[local]
        );
    }

    /// Rejects incomplete names before the list displays any of their fields.
    static bool complete_name(const ListedGame& row) {
        char full[sizeof row.session_name]{};
        const auto field = [](const auto& text) {
            return std::string_view(text, strnlen(text, sizeof text));
        };
        return identity::write_session_name(
                   full, sizeof full, field(row.game), field(row.host), field(row.map)
               ) &&
               row.session_name == std::string_view(full);
    }

    /// The browser and the join endpoint share a slot. A malformed update
    /// must leave both the previous row and its address alone.
    bool accept_game(std::size_t slot, const wire::dplay::SessionEntry& answer) {
        if (stage > LanStage::listed || wire::dplay::guid_is_zero(answer.instance))
            return false;
        ListedGame row{};
        network.name_count = 0;
        if (!lobby::net_on_enumerate_sessions(network, {&row, 1}, answer.desc, answer.name, 0))
            return false;
        // A game name finds its game whatever map the host has since chosen.
        const bool another =
            game_named
                ? std::strncmp(row.game, game_title.c_str(), sizeof row.game) != 0
                : map_named && std::strncmp(row.map, battle_map_name.c_str(), sizeof row.map) != 0;
        if (another || row.description.version != connection.join_version_word ||
            row.description.stored_mark != transport::net_player_data_size() || !complete_name(row))
            return false;
        if (slot >= listed_count || std::memcmp(&listed[slot], &row, sizeof row) != 0) {
            listed[slot] = row;
            list_changed = true;
            out << "Kingdoms game " << row.session_name << std::endl;
        }
        return true;
    }

    /// Pumps replies and publishes the accepted descriptions in reply order.
    bool discover(bool wait, bool& changed) {
        std::array<session::GameEntry, std::tuple_size_v<Descriptions>> entries{};
        const auto count =
            wait ? session::session_get_games(&connection, entries.data(), entries.size())
                 : session::session_list_games(&connection, entries.data(), entries.size());
        if (count < 0)
            return false;
        network.name_count = static_cast<uint32_t>(count);
        changed = std::exchange(list_changed, false) || network.name_count != listed_count;
        listed_count = network.name_count;
        chosen = 0;
        stage = listed_count ? LanStage::listed : LanStage::idle;
        return true;
    }

    /// Registers this machine before the other player arrives.
    bool add_local() {
        const char* name = player_name.c_str();
        const std::string marked = identity::engine_short_name(name);
        if (!session::session_add_player(
                &connection,
                &local_id,
                marked.c_str(),
                name,
                "",
                connection.join_version_word,
                connection.join_version_mark
            ))
            return false;
        if (hosting)
            out << "Kingdoms host listening" << std::endl;
        if (!seat_local())
            return false;
        began = sock::host_now_ms(&socket);
        stage = LanStage::waiting;
        wild_seat_due = true;
        return keep_wild_seat();
    }

    /// Seats this machine's player, who has a row before anybody else is in the
    /// room. A host also has a colour from then on.
    bool seat_local() {
        // Seating a player clears their team, and a launch has already named this one's.
        const auto team = sim::core::phases::info_alliance_mark(info[local]).mark;
        if (!seat_player(local, local_id, seats::status_local))
            return false;
        sim::core::phases::info_alliance_mark(info[local]).mark = team;
        colour_host();
        return true;
    }

    /// Gives the host's player the first colour, unless they already have one.
    void colour_host() {
        if (hosting && info[local].colour == unset_colour)
            lobby::net_resolve_player_colour(owners, match, delivery, game.players[local], 0);
    }

    /// Sends this machine's settings to everybody seated. Nobody needs them while
    /// it is alone: whoever comes in is sent them then.
    bool publish() {
        if (stage == LanStage::waiting)
            return true;
        records::net_send_player_setup(match);
        return flush();
    }

    /// @return true while the players of this machine can change their rows
    bool rows_open() const {
        return stage == LanStage::seated || stage == LanStage::ready ||
               (hosting && stage == LanStage::waiting);
    }

    /// Takes back a guest's ready mark once a row of theirs changes, as the
    /// original room does. The guest presses Ready again.
    /// @return true when the guest was ready
    bool unready() {
        if (hosting || stage != LanStage::ready)
            return false;
        set_own_ready(false);
        stage = LanStage::seated;
        return true;
    }

    /// Sends what a settled room queued, a colour another player asked for, for instance.
    bool serve_room() { return (stage != LanStage::seated && stage != LanStage::ready) || flush(); }

    /// @return the row of a seated or registering player, or seat_limit for any other id
    uint8_t seat_of(uint32_t id) const {
        for (uint8_t slot = 0; slot < seat_limit; ++slot)
            if (id && (registering[slot] == id ||
                       (game.players[slot].occupied && game.players[slot].directplay_id == id)))
                return slot;
        return seat_limit;
    }

    /// @return true for the id of a player who was taken out of the room and is not known to
    /// have left the session
    bool was_unseated(uint32_t id) const {
        return std::ranges::find(unseated, id) != unseated.end();
    }

    /// @return true for the seat of another player who is still in the match
    bool other_player(uint8_t slot) const {
        if (slot == local || slot >= seat_limit || departed[slot] || registering[slot] ||
            gone_loading[slot])
            return false;
        const auto& seat = game.players[slot];
        return seat.occupied && seat.status == seats::status_remote;
    }

    /// @return true for the seat of another machine's own player, not of a computer it runs
    bool other_person(uint8_t slot) const { return other_player(slot) && !remote_computer[slot]; }

    /// @return true for the seat of this machine's player or of a computer player it runs
    bool own_seat(uint8_t slot) const {
        if (slot >= seat_limit)
            return false;
        const auto& seat = game.players[slot];
        return seat.occupied &&
               (seat.status == seats::status_local || seat.status == seats::status_computer);
    }

    /// @return true for the id of a player of this machine
    bool own_player(uint32_t id) const { return id && (id == local_id || own_seat(seat_of(id))); }

    /// @return the first empty seat that is not closed, or seat_limit when there is none
    uint8_t free_seat() const {
        uint8_t slot = 0;
        while (slot < seat_limit &&
               (game.players[slot].occupied || registering[slot] || closed[slot]))
            ++slot;
        return slot;
    }

    /// Closes an empty seat, or opens it again. The session offers as many places
    /// as the room has, so nobody comes in to find no row, and every machine hears of it.
    /// @return false when the other machines could not be told
    bool close_seat(uint8_t slot, bool shut) {
        if (closed[slot] == shut)
            return true;
        closed[slot] = shut;
        // The host may close more rows than its launch left places. No places at all would
        // mean a session without a limit, so one always stays.
        const auto shut_rows = static_cast<uint32_t>(std::ranges::count(closed, true));
        const uint32_t most = connection.max_players;
        if (most != 0)
            connection.desc.max_players = most > shut_rows ? most - shut_rows : 1;
        return advertise_map();
    }

    /// @return true while the session has a place for another player
    bool has_place() const {
        const auto places = socket.engine.desc.max_players;
        return places == 0 || static_cast<uint32_t>(game.player_count) < places;
    }

    /// @return the seat whose round trip a row shows: a computer player's is that of the
    /// player it shares a machine with, who answers for the whole machine
    uint8_t measured_seat(uint8_t slot) const {
        if (slot < seat_limit && remote_computer[slot])
            for (uint8_t person = 0; person < seat_limit; ++person)
                if (other_person(person) && speaks_for(person, slot))
                    return person;
        return slot;
    }

    /// @return true when a seated player joined from the same machine as this one
    bool machine_seated(const wire::dplay::EnginePlayer& player) const {
        for (uint8_t slot = remote; slot < seat_limit; ++slot) {
            if (!other_player(slot))
                continue;
            const auto* seated =
                wire::dplay::engine_find_player(&socket.engine, game.players[slot].directplay_id);
            if (seated && seated->info.system_id == player.info.system_id)
                return true;
        }
        return false;
    }

    /// Seats one player and reads the name its machine registered.
    /// @param slot an empty seat
    /// @param id the player's session id
    /// @param controller who plays the seat: this machine's player, its computer or another machine
    bool seat_player(uint8_t slot, uint32_t id, uint8_t controller) {
        // A player can already be gone when we read its creation. Look up the
        // names before occupying a seat. Only the short name marks engine peers.
        auto& seat = game.players[slot];
        char short_name[sizeof seat.name]{}, long_name[sizeof seat.name]{};
        if (!session::session_player_names(
                &connection, id, short_name, long_name, sizeof long_name
            ) ||
            !long_name[0])
            return false;
        const lobby::RosterHooks hooks{
            .context = this,
            .info_for = info_for,
            .set_status = set_status<info_for>,
            .mission_kind = [](void* context, oa_ref32) {
                const auto& header = static_cast<Room*>(context)->selected.header;
                return static_cast<uint32_t>(oa::data::mission_bind::campaign_kind(&header));
            }
        };
        lobby::net_init_named_seat(
            game, slot, static_cast<int8_t>(controller), -1, nullptr, nullptr, hooks
        );
        seat.directplay_id = id;
        // Settings sent to or by an earlier player in this seat say nothing about this one.
        std::ranges::fill(seat.setup_checksums, 0u);
        for (auto& other : game.players)
            other.setup_checksums[slot] = 0;
        brain_labels[slot].reset();
        for (auto& recipients : brain_sent)
            recipients[slot] = false;
        setup_from[slot] = colour_from[slot] = false;
        std::memcpy(seat.name, long_name, sizeof seat.name);
        engine_seat[slot] =
            controller == seats::status_remote && identity::engine_named(short_name, seat.name);
        ++game.player_count;
        return true;
    }

    /// Returns the highest unit limit this room can play. The original game holds the
    /// host's limit to its own maximum and numbers every unit by it, so a room that seats
    /// a player of it keeps to that maximum. A computer player plays on the machine that
    /// seated it, whose own player is asked.
    int32_t unit_ceiling() const {
        // Seating a guest must not lower the agreed limit to the host's local preference.
        if (launched) {
            const auto* set = profile_unit_limits(unit_profile);
            return set ? set->maximum : most_launched_units;
        }
        const int32_t offered = unit_range(services, unit_profile).most;
        for (uint8_t slot = 0; slot < seat_limit; ++slot)
            if (other_person(slot) && !engine_seat[slot])
                return std::min(offered, OA_KINGDOMS_RELEASED_UNIT_MODULUS_MAX);
        return offered;
    }

    /// Returns the lowest unit limit this room can play.
    int32_t unit_floor() const { return unit_range(services, unit_profile).least; }

    /// Lowers the host's unit limit to what everyone seated can play.
    void hold_units() {
        const int32_t units = info[local].unit_modulus_low;
        info[local].unit_modulus_low = static_cast<uint16_t>(std::min(units, unit_ceiling()));
    }

    /// Admits each real player with the same join data, ignoring system players.
    /// @param pump wait for network input before listing the players
    bool admit(bool pump = true) {
        if (pump)
            sock::host_pump(&socket, pump_ms);
        std::vector<uint32_t> found;
        if (session::session_enum_players(
                &connection,
                [](void* context, uint32_t id) {
                    static_cast<std::vector<uint32_t>*>(context)->push_back(id);
                },
                &found
            ) != wire::transport_result::ok)
            return false;
        for (const auto id : found) {
            if (id == local_id || seat_of(id) != seat_limit || was_unseated(id))
                continue;
            const bool first = !remote_id;
            if (free_seat() == seat_limit) {
                out << "Kingdoms room is full: player " << id << " was not seated\n";
                continue;
            }
            const auto* player = wire::dplay::engine_find_player(&socket.engine, id);
            const auto slot = free_seat();
            const bool computer = player && machine_seated(*player);
            // Another machine wrote this player's announcement. One that no copy of the game
            // writes gets no seat, and the room goes on without it.
            if (!player || id == static_cast<uint32_t>(OA_KINGDOMS_NET_NO_ID) ||
                wire::check_create_player_data(
                    player->info.data,
                    player->info.data_size,
                    false,
                    "",
                    connection.join_version_word,
                    connection.join_version_mark
                ) != wire::JoinVerdict::accepted ||
                !seat_player(slot, id, seats::status_remote)) {
                // A guest can do nothing in a room whose host it cannot seat.
                if (!hosting && first)
                    return false;
                out << "Kingdoms player " << id << " was not seated\n";
                unseated.push_back(id);
                continue;
            }
            remote_computer[slot] = computer;
            if (hosting)
                hold_units();
            // The host's player belongs to the machine that serves the session.
            if (!hosting && !computer && player->info.system_id == socket.engine.name_server_id)
                host_seat = slot;
            if (first) {
                remote_id = id;
                out << "Kingdoms local " << local_id << " remote " << remote_id << '\n';
                if (engine_seat[slot])
                    out << "Kingdoms peer runs Open Annihilation\n";
            } else {
                out << (computer ? "Kingdoms remote computer " : "Kingdoms remote ") << id << '\n';
                greet(slot);
                base_offer.offered = false;
                joined = true;
            }
        }
        return true;
    }

    /// Opens a channel to a player seated after the room opened and sends
    /// this machine's settings at once. The host also gives the player a colour.
    void greet(uint8_t slot) {
        if (!(game.send_enable & OA_KINGDOMS_SEND_ENABLE))
            return;
        wire::send_channel_init(&directed[slot], game.players[slot].directplay_id, 0);
        records::net_send_player_setup(match);
        // A computer player's machine picks its colour and sends it with the settings.
        if (hosting && !remote_computer[slot])
            lobby::net_forward_player_colour(game.players[slot], -1, match.hooks);
        flush();
        if (hosting && engine_seat[slot] && stage < LanStage::starting)
            (void)send_host_agreement(game.players[slot].directplay_id);
    }

    /// Registers a computer player with the session and seats it here, as the
    /// skirmish room seats one: with the given name and the first free colour.
    /// @param slot an empty seat
    /// @param name the computer player's name
    /// @return false when the session has no place for another player
    bool add_computer(uint8_t slot, const std::string& name) {
        uint32_t id{};
        if (!session::session_add_player(
                &connection,
                &id,
                name.c_str(),
                name.c_str(),
                "",
                connection.join_version_word,
                connection.join_version_mark
            ))
            return false;
        auto& seat = game.players[slot];
        auto& own = info[slot];
        (void)prepare_seat(seat, own, seat.player_info);
        if (!seat_player(slot, id, seats::status_computer))
            return false;
        own.unit_modulus_low = computer_units;
        own.colour = unset_colour;
        sim::core::phases::info_alliance_mark(own).mark = ui::multiplayer::no_team;
        lobby::net_store_player_count(own, static_cast<uint8_t>(game.player_count));
        own.colour = ui::screens_skirmish::next_colour(game, info, slot);
        if (hosting) {
            own.colour = lobby::net_allocate_colour(owners, seat, own.colour);
            owners[own.colour] = slot;
        }
        return true;
    }

    /// Gives the units no player owns their seat after the host's mutators changed,
    /// when one of them asks for some, and takes the seat away when none does. A
    /// room that is still settling keeps the change until its rows are open again.
    /// The seat is a computer that watches; the host may put it out like any other.
    /// @return false when the session refused the seat
    bool keep_wild_seat() {
        if (!hosting || !wild_seat_due || !rows_open())
            return true;
        wild_seat_due = false;
        const bool wanted = std::ranges::any_of(own_mutators, [](const auto& one) {
            const auto& layers = one.manifest.layers;
            return std::ranges::find(layers, oa::formats::oamut::Layer::wild) != layers.end();
        });
        for (uint8_t slot = remote; slot < seat_limit; ++slot) {
            if (!own_seat(slot) || !(info[slot].flags_hi & OA_KINGDOMS_INFO_HI_OPEN))
                continue;
            if (wanted)
                return true;
            // The guests hear that it leaves, and the drop frees its seat.
            if (stage == LanStage::waiting)
                unseat_computer(slot);
            else
                records::net_send_reject(match, game.players[slot].directplay_id, left_the_game);
            return reopen();
        }
        if (!wanted || !has_place())
            return true;
        for (uint8_t slot = seat_limit; slot-- > remote;) {
            if (game.players[slot].occupied || closed[slot])
                continue;
            if (!add_computer(slot, "Monsters"))
                return false;
            info[slot].flags_hi |= OA_KINGDOMS_INFO_HI_OPEN;
            out << "Kingdoms wild units seat " << +slot << '\n';
            return reopen();
        }
        return true;
    }

    /// Takes the colours the other machines chose for their computer players. A
    /// colour someone already has is answered with a free one.
    void settle_computer_colours() {
        for (uint8_t slot = remote; hosting && slot < seat_limit; ++slot) {
            const auto colour = info[slot].colour;
            if (!other_player(slot) || !remote_computer[slot] || !setup_from[slot] ||
                colour >= owners.size() || owners[colour] == slot)
                continue;
            auto& seat = game.players[slot];
            if (owners[colour] != lobby::colour_free_mark) {
                lobby::net_forward_player_colour(seat, -1, match.hooks);
                continue;
            }
            lobby::net_release_player_colour(owners, seat);
            owners[colour] = slot;
        }
    }

    /// Notes which players share a machine. Once two do, a broadcast goes to
    /// each other machine once instead of to every player in the session.
    void note_machines() {
        lobby::net_note_shared_machines(game);
        delivery.relay = game.shared_machines != 0;
    }

    /// Changes the ready mark of this machine's player and of the computers it runs.
    void set_own_ready(bool value) {
        for (uint8_t slot = 0; slot < seat_limit; ++slot)
            if (own_seat(slot))
                info[slot].session_flags = static_cast<uint8_t>(
                    value ? info[slot].session_flags | ready : info[slot].session_flags & ~ready
                );
    }

    /// Takes a computer player out of a room nobody has joined, so nobody has to hear of it.
    void unseat_computer(uint8_t slot) {
        (void)session::session_remove_player(&connection, game.players[slot].directplay_id);
        release_seat(slot);
    }

    /// Frees the session reservation as well as any remaining roster entry.
    void release_seat(uint8_t slot) {
        registering[slot] = 0;
        lobby::net_release_player_colour(owners, game.players[slot]);
        if (game.players[slot].occupied)
            remove_from_roster(slot);
    }

    /// Removes a player who never entered the simulation from the battle roster.
    void remove_from_roster(uint8_t slot) {
        auto& seat = game.players[slot];
        // The allocator sorts even vacant seats by id when assigning unit pools.
        seat.directplay_id = static_cast<uint32_t>(OA_KINGDOMS_NET_NO_ID);
        seat.occupied = 0;
        lobby::set_status<info_for>(this, seat, 0);
        --game.player_count;
    }

    /// Settles the room again after a change of its players. A host who is alone
    /// has nobody to settle with.
    bool reopen() {
        if (stage == LanStage::waiting) {
            note_machines();
            return true;
        }
        if (!hosting)
            set_own_ready(false);
        records::net_send_player_setup(match);
        note_machines();
        stage = LanStage::opening;
        began = sock::host_now_ms(&socket);
        return flush();
    }

    /// Ends the place of a player who sent something no copy of the game sends, and of the
    /// computers of the same machine. The others go on without them.
    ///
    /// The host answers for the open room. A guest there passes over what another guest sent,
    /// but cannot stay with a host it does not understand. Once the match loads every machine
    /// may give a player up, as it does one who has gone silent.
    /// @param id the player whose message it was
    /// @param what the message, for the log
    void refuse_sender(uint32_t id, std::string_view what) {
        const auto slot = measured_seat(seat_of(id));
        if (!other_player(slot) || was_refused(id))
            return;
        const auto person = game.players[slot].directplay_id;
        if (stage < LanStage::starting) {
            if (hosting)
                refused.push_back(person);
            else if (slot == host_seat)
                failed = true;
            else
                return;
        }
        out << "Kingdoms refused " << what << " from " << game.players[slot].name << '\n';
        if (stage >= LanStage::starting)
            (void)records::net_send_reject(match, person, control::stall_reject_reason);
    }

    /// Puts a guest who cannot play the host's game out of the room and tells the host why.
    /// The room goes on without them.
    /// @param slot the guest's seat
    /// @param why a sentence for the host
    void turn_away(uint8_t slot, std::string why) {
        const auto id = game.players[slot].directplay_id;
        if (was_refused(id))
            return;
        refuse_sender(id, "a game that differs");
        out << why << '\n';
        keep_line({seat_limit, std::move(why)});
    }

    /// @return true while the host waits for something this player has not sent
    bool holds_up(uint8_t slot) const {
        if (!other_player(slot))
            return false;
        if (stage == LanStage::opening)
            return !setup_from[slot] || (!remote_computer[slot] && !colour_from[slot]);
        if (stage == LanStage::groups)
            return !game.players[slot].group;
        if (stage != LanStage::seated || remote_computer[slot])
            return false;
        const auto& guest = peer_room[slot];
        return !(info[slot].session_flags & ready) ||
               std::strcmp(info[host_seat].map_name, info[slot].map_name) ||
               (engine_seat[slot] && (!guest || !answers_last_list(*guest) ||
                                      (guest->mutators && !guest->mutators->built)));
    }

    /// Puts out the guests an open room has waited for long enough, so that one who joins and
    /// then sends nothing does not end it for the others.
    /// @return false when the room waits for nobody, or not yet for long
    bool leave_silent_behind() {
        const auto longest = stage < LanStage::seated ? settle_ms : wait_ms;
        if (!hosting || stage == LanStage::waiting || sock::host_now_ms(&socket) - began < longest)
            return false;
        bool any = false;
        for (uint8_t slot = 0; slot < seat_limit; ++slot)
            if (holds_up(slot)) {
                refuse_sender(game.players[slot].directplay_id, "a long silence");
                any = true;
            }
        if (any)
            began = sock::host_now_ms(&socket);
        return any;
    }

    /// @return true for a player the host is about to put out of the open room
    bool was_refused(uint32_t id) const {
        const auto slot = measured_seat(seat_of(id));
        return slot != seat_limit &&
               std::ranges::find(refused, game.players[slot].directplay_id) != refused.end();
    }

    /// Puts out the players whose records the host refused.
    /// @return false when the others could not be told
    bool carry_out_refusals() {
        for (const auto id : std::exchange(refused, {}))
            if (!put_out(seat_of(id)))
                return false;
        return true;
    }

    /// Answers for the records the match refused since the last look, all of them from the
    /// player whose record was read last.
    void settle_malformed() {
        if (std::exchange(match.malformed, 0u))
            refuse_sender(sender, "a malformed record");
    }

    /// Lists a record's type for the report of the opening room, when the frames are shown.
    void report_record(uint8_t type) {
        if (!frames_shown || stage > LanStage::opening || received_count == most_reported_records)
            return;
        ++received_count;
        received += " " + hex_bytes({&type, 1});
    }

    /// Adds a line of talk. The oldest goes once the room has kept `most_chat_lines`.
    void keep_line(LanChatLine line) {
        if (chat_lines.size() == most_chat_lines) {
            chat_lines.erase(chat_lines.begin());
            chat_taken -= chat_taken != 0;
        }
        chat_lines.push_back(std::move(line));
    }

    /// Puts out the player the host rejected, together with the computers of their machine.
    /// A room that is settling again, for a guest who just joined, does it once it has settled.
    /// @return false when the others could not be told
    bool carry_out_rejection() {
        if (!rejecting || !rows_open())
            return true;
        return put_out(seat_of(*std::exchange(rejecting, std::nullopt)));
    }

    /// Takes a player out of the open room, together with the computers of their machine.
    /// @return false when the others could not be told
    bool put_out(int32_t seat) {
        // They may have left while the host was asked.
        if (!other_player(static_cast<uint8_t>(seat)))
            return true;
        constexpr int32_t confirmed = 1;
        // One thread draws the room and changes it, so the display has no lock to take.
        ui::frontend::screens::ScreenHooks screen{};
        screen.text_lock = [](void*) { return oa_ref32{}; };
        screen.text_acquire = [](void*, oa_ref32) {};
        screen.text_release = [](void*, oa_ref32) {};
        lobby::net_reject_selected_seat(match, seat, confirmed, screen);
        // Those who are put out hear of it before a host who is now alone stops sending.
        if (!flush())
            return false;
        if (!remote_id)
            stage = LanStage::waiting;
        return reopen();
    }

    static KingdomsPlayerInfo* info_for(void* context, oa_ref32 reference) {
        return &static_cast<Room*>(context)->info[reference - 1];
    }

    /// Seals and sends a complete frame, reporting both forms for comparison.
    static void emit(void* context, uint32_t from, uint32_t to, const uint8_t* data, size_t size) {
        auto& self = *static_cast<Room*>(context);
        // The last local ticks can outlive the remote endpoint. A player this
        // machine dropped is still in the session and hears the rejection.
        if (self.peers_gone && to != self.local_id)
            return;
        auto& stats = self.delivery.traffic;
        const auto before = stats.condensed_bytes;
        const auto link = session::session_transport(&self.connection);
        if (!transport::net_log_send_size(
                self.condenser,
                link,
                stats,
                from,
                to,
                {data, size},
                0,
                self.connection.guaranteed,
                false,
                0
            ))
            // Like a lost one, a frame that cannot be sent is not missed: its
            // player's machine may have left just before the session says so.
            return;
        // A recording keeps the battle, not what the players showed each other over it.
        if (self.recorder && to != self.local_id && !of_view({data, size}) &&
            !(self.delivery.relay &&
              self.recorded_broadcasts.repeated(self.game.sim_tick, from, to, {data, size})))
            self.recorder->sent(
                self.game.sim_tick, from, to, {self.condenser.frame, stats.condensed_bytes - before}
            );
        if (!self.frames_shown)
            return;
        const bool agreement = size > wire::frame_header_bytes &&
                               data[wire::frame_header_bytes] == wire::presence_record_type;
        self.out << (to == self.local_id ? "Kingdoms local frame "
                     : agreement         ? "Kingdoms agreement frame "
                                         : "Kingdoms sent frame ")
                 << hex_bytes({data, size}) << " sealed "
                 << hex_bytes({self.condenser.frame, stats.condensed_bytes - before})
                 << self.computer_mark(from) << '\n';
    }

    /// @return the words that tell a computer player's frame in the log from its machine's own
    std::string computer_mark(uint32_t from) const {
        const auto slot = seat_of(from);
        const bool computer =
            slot != seat_limit && slot != local && (remote_computer[slot] || own_seat(slot));
        return computer ? " computer " + std::to_string(from) : std::string{};
    }

    /// Queues a normal record, or sends an unguaranteed one at once.
    uint32_t
    deliver(uint32_t from, uint32_t to, std::span<const uint8_t> bytes, records::Delivery mode) {
        if (mode == records::Delivery::unguaranteed)
            return records::net_send_directed_unguaranteed(delivery, from, to, bytes);
        return queue(from, to, bytes);
    }

    /// Queues a directed or broadcast record on the channel for its recipient.
    uint32_t queue(uint32_t from, uint32_t to, std::span<const uint8_t> bytes) {
        // A record addressed to this machine is already local. It is not put on the wire.
        if (own_player(to))
            return 1;
        if (hold_wire) {
            sent_records.emplace_back(bytes.begin(), bytes.end());
            return 1;
        }
        const auto seat = seat_of(to);
        if (to != wire::broadcast_destination_id && seat == seat_limit) {
            failed = true;
            return 0;
        }
        auto& channel = to == wire::broadcast_destination_id ? broadcast : directed[seat];
        if (!own_player(from) ||
            wire::send_channel_queue(
                &channel, from, bytes.data(), bytes.size(), send_time, {this, emit}
            ) != wire::WireError::ok)
            failed = true;
        return !failed;
    }

    /// Sends one agreement record to one player, alone in its frame.
    bool send_agreement(const wire::PresenceRecord& record, uint32_t to) {
        uint8_t bytes[wire::presence_record_max_bytes];
        std::size_t written = 0;
        if (wire::encode_presence(record, bytes, sizeof bytes, &written) != wire::WireError::ok) {
            problem = "This machine's mod, profile or mutators could not be sent.";
            return false;
        }
        // Every pair of machines exchanges the data digests, so those carry the announcement.
        constexpr uint8_t newest_form = 1;
        if (reads_views && !record.engine)
            (void)wire::append_presence_field(
                bytes,
                written,
                sizeof bytes,
                wire::PresenceTag::view_messages,
                {&newest_form, 1},
                &written
            );
        if (!flush())
            return false;
        queue(local_id, to, {bytes, written});
        return flush();
    }

    /// Keeps one warning in chat until the player repairs the files or leaves.
    void note_files(uint8_t slot, bool differ) {
        if (std::exchange(differing_files[slot], differ) || !differ)
            return;
        using oa::data::languages::interface_text;
        if (slot == local) {
            keep_line(
                {seat_limit,
                 std::string(interface_text(
                     "Your game files differ from Kingdoms', so this battle cannot start. Leave "
                     "it and repair them in Settings."
                 ))}
            );
            return;
        }
        constexpr std::string_view hole = "{player}";
        const auto& name = game.players[slot].name;
        std::string line(interface_text(
            "{player}'s game files differ from Kingdoms'; they must repair them "
            "before this battle can start."
        ));
        if (const auto at = line.find(hole); at != std::string::npos)
            line.replace(
                at,
                hole.size(),
                std::string(std::begin(name), std::find(std::begin(name), std::end(name), '\0'))
            );
        keep_line({seat_limit, std::move(line)});
    }

    /// The engine, mod and profile fields of this machine's room record.
    wire::PresenceRecord identity_record() const {
        wire::PresenceRecord record;
        record.engine = wire::PresenceEngine{OA_ENGINE_VERSION, "", ""};
        if (launched)
            record.bundles = wire::PresenceBundles{"kingdoms", {}, differing_files[local]};
        if (profile) {
            // A mod the record refuses is left out; the profile's digest still compares.
            mut::presence_keep_field(
                record,
                &wire::PresenceRecord::mod,
                {profile->id, profile->name, profile->version, 0},
                mut::OversizedField::refused
            );
            record.sim_hash = profile->sim_hash;
        }
        return record;
    }

    /// The host's record to one guest: its mod, its profile, its whole mutator list and
    /// its map's pack.
    bool send_host_agreement(uint32_t to) {
        auto record = identity_record();
        if (!own_mutators.empty()) {
            auto& field = record.mutators.emplace();
            field.built = true;
            record.mutator_modes = mut::presence_host_field(
                field, own_mutators, oa::formats::oamut::ClashMode::replace
            );
        }
        if (installed_pack && oa::data::map_pack::split_pack_map_name(info[local].map_name)) {
            if (auto pack = installed_pack(info[local].map_name)) {
                mut::presence_keep_field(
                    record,
                    &wire::PresenceRecord::map_pack,
                    std::move(*pack),
                    mut::OversizedField::refused,
                    [](wire::PresenceMapPack& value) {
                        value.name.clear();
                        value.version.clear();
                        value.descriptor_url.clear();
                    }
                );
                // A long list has priority over the optional map field.
                if (!mut::presence_accepts(record, mut::OversizedField::refused))
                    record.map_pack.reset();
            }
        }
        return send_agreement(record, to);
    }

    /// Waits for each guest's answer again before the host can start.
    /// @return true when the room is open to a changed record
    bool await_agreements() {
        if (!hosting || stage < LanStage::opening || stage >= LanStage::starting)
            return false;
        problem.clear();
        for (uint8_t slot = remote; slot < seat_limit; ++slot)
            if (engine_seat[slot])
                peer_room[slot].reset();
        if (stage == LanStage::ready)
            stage = LanStage::seated;
        began = sock::host_now_ms(&socket);
        return true;
    }

    /// Sends the host's record to every seated player whose machine runs Open Annihilation.
    bool send_host_agreements() {
        for (uint8_t slot = remote; slot < seat_limit; ++slot)
            if (other_player(slot) && engine_seat[slot] &&
                !send_host_agreement(game.players[slot].directplay_id))
                return false;
        return true;
    }

    /// Tells whether a guest answers the list this host sent last. A changed
    /// list can cross the answer to the one before it. A guest names the list
    /// it was sent, also when it cannot build it, and names none for an empty one.
    bool answers_last_list(const wire::PresenceRecord& guest) const {
        if (own_mutators.empty())
            return !guest.mutators;
        return guest.mutators &&
               guest.mutators->digest == mut::loadout_digest(mut::loadout_of(own_mutators));
    }

    /// Compares the other machine's mod and profile with this machine's.
    void compare_identity(const wire::PresenceRecord& peer, const char* who) {
        const auto mine = identity_record();
        if (peer.mod.has_value() != mine.mod.has_value() ||
            (peer.mod && peer.mod->id != mine.mod->id)) {
            problem = std::string(who) + " plays " + mod_named(peer.mod) +
                      " and this machine plays " + mod_named(mine.mod) + ".";
        } else if (peer.sim_hash != mine.sim_hash) {
            problem = std::string(who) + "'s mod profile differs from this machine's.";
        }
    }

    /// Recheck only when the host changes the map or its record, or the guest installs one.
    void check_pack() {
        wrong_pack = false;
        if (hosting || !installed_pack || !peer_room[host_seat])
            return;
        const auto& pack = peer_room[host_seat]->map_pack;
        const std::string_view name(info[host_seat].map_name);
        const auto split = oa::data::map_pack::split_pack_map_name(name);
        if (pack && split && split->id == pack->key)
            wrong_pack = !has_release(*pack);
    }

    /// A guest builds the host's list and answers the host with what it built.
    bool take_host_agreement(const wire::PresenceRecord& host) {
        compare_identity(host, "The host");
        played.clear();
        lacking = false;
        auto reply = identity_record();
        if (host.mutators) {
            wire::PresenceLoadoutAssembly assembly;
            static_cast<void>(wire::presence_assembly_take(assembly, host));
            mut::HostLoadoutBuild build;
            mut::RoomListState state{
                .phase = mut::RoomMutatorPhase::receiving,
                .digest = assembly.digest,
                .total = assembly.total,
                .held = static_cast<uint8_t>(assembly.mutators.size())
            };
            if (!wire::presence_assembly_whole(assembly)) {
                if (problem.empty())
                    problem = "The host's mutator list did not arrive whole.";
            } else {
                const auto listing = oa::data::mutator_library::list_installed(mutators_folder);
                build = mut::build_host_loadout(listing, assembly, host.mutator_modes);
                for (std::size_t at = 0; at < build.codes.size(); ++at) {
                    const auto code = build.codes[at];
                    if (code == 0 || state.index != wire::presence_mutator_index_none)
                        continue;
                    state.index = static_cast<uint8_t>(at);
                    lacking = true;
                    const auto reason =
                        (code == 1 ? "This machine does not have the host's mutator "
                                   : "This machine has another release of the host's mutator ") +
                        assembly.mutators[at].id + ".";
                    out << reason << '\n';
                    if (!awaits_mutators && problem.empty())
                        problem = reason;
                }
                state.phase =
                    build.ok ? mut::RoomMutatorPhase::built : mut::RoomMutatorPhase::lacking;
                state.codes = build.codes;
                if (build.ok)
                    played = std::move(build.resolved);
            }
            reply.mutators = mut::presence_state_field(state, mut::PartialList::lacking);
        }
        peer_room[host_seat] = host;
        check_pack();
        if (unready_without_packages() && !publish())
            return false;
        out << "Kingdoms host loadout: " << (host.mod ? host.mod->id : std::string{"no mod"})
            << ", " << played.size() << " mutators"
            << (lacking           ? ", waiting"
                : problem.empty() ? ", taken"
                                  : ", refused")
            << '\n';
        return send_agreement(reply, game.players[host_seat].directplay_id) && problem.empty();
    }

    /// The host checks that a guest built its list and plays its mod and
    /// profile. A guest who does not is put out. An answer to an earlier list changes nothing: the answer to
    /// the last one is still to come.
    bool take_guest_agreement(const wire::PresenceRecord& guest, uint8_t from) {
        if (!answers_last_list(guest)) {
            out << "Kingdoms guest loadout answers an earlier list\n";
            return true;
        }
        compare_identity(guest, "The other player");
        auto why = std::exchange(problem, {});
        if (!own_mutators.empty() && why.empty()) {
            const auto& field = guest.mutators;
            if (!field->built && !awaits_mutators) {
                std::string named = "this game's mutators";
                if (field->index < own_mutators.size())
                    named = own_mutators[field->index].manifest.id;
                why = "The other player does not have " + named + ".";
            }
        }
        peer_room[from] = guest;
        out << "Kingdoms guest loadout "
            << (guest.mutators && !guest.mutators->built ? "waiting"
                : why.empty()                            ? "agrees"
                                                         : "differs")
            << std::endl;
        if (!why.empty())
            turn_away(from, std::move(why));
        return true;
    }

    /// Reads a single computer's label. A new computer can arrive before the
    /// room has assigned machine groups, so check the session's owner directly.
    bool take_brain(std::span<const uint8_t> bytes, uint8_t from) {
        if (!other_person(from))
            return false;
        wire::PresenceBrain brain;
        std::span<const uint8_t> field;
        if (wire::find_presence_field(
                bytes.data(), bytes.size(), wire::PresenceTag::computer_brains, &field
            )) {
            auto brains = wire::decode_presence_brains(field);
            if (!brains || brains->size() != 1)
                return false;
            brain = std::move(brains->front());
        } else if (
            wire::find_presence_field(
                bytes.data(), bytes.size(), wire::PresenceTag::computers, &field
            ) &&
            field.size() == sizeof(uint32_t) + 1 && field.back() == 0
        ) {
            brain.player = base::bytes::load_le32(field.data());
        } else {
            return false;
        }
        const auto slot = seat_of(brain.player);
        // A late label for a computer that left must not close the room.
        if (slot == seat_limit)
            return true;
        if (!other_player(slot) || !remote_computer[slot])
            return false;
        const auto* owner =
            wire::dplay::engine_find_player(&socket.engine, game.players[from].directplay_id);
        const auto* computer = wire::dplay::engine_find_player(&socket.engine, brain.player);
        if (!owner || !computer || owner->info.system_id != computer->info.system_id)
            return false;
        brain_labels[slot] = std::move(brain);
        return true;
    }

    /// Tells whether a frame holds what one player shows another.
    static bool of_view(std::span<const uint8_t> frame) {
        std::span<const uint8_t> field;
        return frame.size() > wire::frame_header_bytes &&
               frame[wire::frame_header_bytes] == wire::presence_record_type &&
               wire::find_presence_field(
                   frame.data() + wire::frame_header_bytes,
                   frame.size() - wire::frame_header_bytes,
                   wire::PresenceTag::view_message,
                   &field
               );
    }

    /// Keeps what another player shows this one until the battle takes it.
    /// @param field the view_message value
    /// @param from the sender's seat
    void keep_view_message(std::span<const uint8_t> field, uint8_t from) {
        if (!field.empty() && field.front() == view_kind::vote) {
            take_vote(field.subspan(1), from);
            return;
        }
        constexpr std::size_t most_kept = 256;
        if (reads_views && !field.empty() && other_person(from) && view_messages.size() < most_kept)
            view_messages.push_back({from, field.front(), {field.begin() + 1, field.end()}});
    }

    /// Reads the room agreement, a computer's label or one of the loaded
    /// data's digests, in the order exchange_units sends them.
    ///
    /// @param from the sender's seat
    bool take_agreement(std::span<const uint8_t> bytes, uint8_t from) {
        wire::PresenceRecord record;
        if (from == seat_limit || !engine_seat[from] ||
            wire::decode_presence(bytes.data(), bytes.size(), &record) != wire::WireError::ok)
            return false;
        std::span<const uint8_t> field;
        if (wire::find_presence_field(
                bytes.data(), bytes.size(), wire::PresenceTag::view_messages, &field
            ))
            peer_reads_views[from] = true;
        if (!record.engine) {
            if (wire::find_presence_field(
                    bytes.data(), bytes.size(), wire::PresenceTag::view_message, &field
                )) {
                keep_view_message(field, from);
                return true;
            }
            if (!record.sim_hash)
                return take_brain(bytes, from);
            auto& count = peer_data_count[from];
            if (count >= peer_data[from].size())
                return false;
            peer_data[from][count++] = record.sim_hash;
            return true;
        }
        if (launched && other_person(from))
            note_files(from, wire::presence_files_differ(bytes));
        // Guests answer the host alone. A guest takes the room's record only from the host.
        if (hosting)
            return take_guest_agreement(record, from);
        return from == host_seat && take_host_agreement(record);
    }

    /// Whether the host may confirm the room: the agreement has arrived and holds.
    bool agreement_ready() {
        if (!problem.empty())
            return false;
        bool all_arrived = true;
        for (uint8_t slot = remote; slot < seat_limit; ++slot) {
            if (!other_person(slot))
                continue;
            if (engine_seat[slot]) {
                const auto& guest = peer_room[slot];
                all_arrived = all_arrived && guest && answers_last_list(*guest) &&
                              (!guest->mutators || guest->mutators->built);
                continue;
            }
            // The room stays open: the host is told, and can choose another map.
            if (oa::data::map_pack::split_pack_map_name(info[local].map_name))
                return false;
            if (!own_mutators.empty())
                turn_away(
                    slot,
                    "The other player plays the original game, which cannot play with mutators."
                );
            else if (profile)
                turn_away(
                    slot,
                    "The other player plays the original game, which cannot play with a mod "
                    "profile."
                );
            all_arrived = all_arrived && own_mutators.empty() && !profile;
        }
        return all_arrived;
    }

    /// Exchanges the initial player settings and colour choices before applying replies.
    bool send_setup() {
        colour_host();
        game.send_enable |= OA_KINGDOMS_SEND_ENABLE;
        for (uint8_t slot = remote; slot < seat_limit; ++slot)
            if (other_player(slot))
                wire::send_channel_init(&directed[slot], game.players[slot].directplay_id, 0);
        wire::send_channel_init(&broadcast, wire::broadcast_destination_id, 0);
        delivery.queued = true;
        delivery.hooks.context = this;
        delivery.hooks.directed =
            [](void* context, uint32_t from, uint32_t to, std::span<const uint8_t> bytes) {
                return static_cast<Room*>(context)->queue(from, to, bytes);
            };
        delivery.hooks.enqueue = [](void* context, uint32_t from, std::span<const uint8_t> bytes) {
            return static_cast<Room*>(context)->queue(from, wire::broadcast_destination_id, bytes);
        };
        delivery.hooks.flush = [](void* context, uint32_t force) {
            auto& peer = *static_cast<Room*>(context);
            // A change of delivery mode also sets the next send time. Keep
            // that deadline on the same scaled clock as the match step.
            peer.flush(force != 0);
        };
        match.hooks.context = this;
        match.hooks.direct = [](void* context,
                                uint32_t from,
                                uint32_t to,
                                std::span<const uint8_t> bytes,
                                records::Delivery mode) {
            return static_cast<Room*>(context)->deliver(from, to, bytes, mode);
        };
        auto& hooks = match.hooks;
        hooks.broadcast =
            [](void* ctx, uint32_t from, std::span<const uint8_t> bytes, records::Delivery mode) {
                auto& room = *static_cast<Room*>(ctx);
                if (mode == records::Delivery::unguaranteed)
                    return room.broadcast_alone(from, bytes);
                return records::net_broadcast_record(room.delivery, from, bytes);
            };
        hooks.receive = [](void* ctx,
                           std::span<uint8_t> bytes,
                           KingdomsNetSession& net,
                           records::SessionNotice& notice) {
            auto& room = *static_cast<Room*>(ctx);
            if (room.system_message_size)
                notice.join_data = room.join_data;
            return room.read_record(bytes, net);
        };
        hooks.join = [](void* ctx, uint32_t id) -> uint32_t {
            auto& room = *static_cast<Room*>(ctx);
            const auto slot = room.free_seat();
            if (slot == seat_limit || room.seat_of(id) != seat_limit ||
                !room.seat_player(slot, id, seats::status_remote))
                return 0;
            room.registering[slot] = id;
            room.game.players[slot].group = lobby::net_free_machine_group(room.game);
            room.greet(slot);
            return 1;
        };
        hooks.version = [](void* ctx) -> int32_t {
            return static_cast<Room*>(ctx)->connection.join_version_word;
        };
        hooks.tick = [](void* ctx) { return static_cast<Room*>(ctx)->scaled_clock(); };
        hooks.seconds = [](void* ctx) {
            const auto& room = *static_cast<Room*>(ctx);
            if (room.load_clock.seconds)
                return room.load_clock.seconds(room.load_clock.context);
            const auto now = sock::host_now_ms(&room.socket);
            return static_cast<double>(now) / OA_KINGDOMS_NET_CLOCK_SCALE;
        };
        hooks.timeout = [](void* ctx) {
            auto& room = *static_cast<Room*>(ctx);
            if (room.stage == LanStage::placed) {
                if (!room.catching_up && room.rules && room.load_display &&
                    room.load_clock.seconds && room.artwork && room.labels)
                    room.vote_seconds != 0 ? room.poll_votes() : room.poll_stall();
                return;
            }
            // Loading looks for a silent player itself, once it has read all that came.
            if (room.stage < LanStage::starting && room.expired())
                room.failed = true;
        };
        hooks.drop = [](void* ctx, uint32_t id) {
            auto& room = *static_cast<Room*>(ctx);
            if (room.stage >= LanStage::starting && room.stage < LanStage::placed) {
                room.lose_while_loading(id);
                return;
            }
            if (room.stage < LanStage::starting && room.other_player(room.seat_of(id)))
                room.unseated.push_back(id);
            room.drop_seat(id);
        };
        hooks.notice_text =
            [](void* ctx, const KingdomsPlayer& seat, bool mismatch) -> std::string_view {
            auto& room = *static_cast<Room*>(ctx);
            return control::format_session_notice(seat, mismatch, room.notice_buffer);
        };
        hooks.set_status = [](void* ctx, KingdomsPlayer& seat, uint8_t status) {
            lobby::set_status<info_for>(ctx, seat, status);
        };
        hooks.message_lock = [](void*, bool) {};
        hooks.connection_notice = [](void* ctx, bool last_peer) {
            if (last_peer)
                static_cast<Room*>(ctx)->failed = true;
        };
        hooks.update = [](void* ctx, int32_t event, uint8_t audience) {
            auto& room = *static_cast<Room*>(ctx);
            (void)netgame::match_status::net_submit_match_report(
                room.reports, event, audience, room.report_hooks
            );
        };
        hooks.refresh = [](void* ctx) {
            auto& room = *static_cast<Room*>(ctx);
            if (room.game.send_enable & OA_KINGDOMS_SEND_ENABLE)
                records::net_send_player_setup(room.match);
        };
        hooks.file = [](void* ctx, std::span<const uint8_t> bytes, uint8_t seat) {
            static_cast<Room*>(ctx)->take_file_record(bytes, seat);
        };
        hooks.speed = [](void* owner, uint8_t value, int32_t send) {
            const auto& calls = static_cast<Room*>(owner)->events->hooks;
            calls.speed(calls.context, value, send);
        };
        hooks.finish = [](void* owner, uint8_t seat, bool victory_flag) {
            const auto& calls = static_cast<Room*>(owner)->events->hooks;
            calls.finish(calls.context, seat, victory_flag);
        };
        hooks.chat = [](void* ctx, std::string_view text, uint8_t, uint16_t, uint8_t seat) {
            auto& room = *static_cast<Room*>(ctx);
            // The room's list belongs to the battle room. Once the room hands
            // over to the match, the match's own chat path shows the line.
            if (room.stage < LanStage::starting) {
                room.keep_line({seat, std::string(text)});
                if (seat == room.host_seat)
                    room.base_offer.hear_host(text);
            }
        };
        hooks.groups = [](void* ctx) {
            auto& room = *static_cast<Room*>(ctx);
            room.settle_computer_colours();
            room.note_machines();
        };
        hooks.free_group = [](void* ctx) {
            return lobby::net_free_machine_group(static_cast<Room*>(ctx)->game);
        };
        hooks.colour = [](void* ctx, KingdomsPlayer& seat, int32_t wanted) {
            auto& room = *static_cast<Room*>(ctx);
            lobby::net_resolve_player_colour(room.owners, room.match, room.delivery, seat, wanted);
        };
        if (hosting) {
            records::net_send_player_setup(match);
            for (uint8_t slot = remote; slot < seat_limit; ++slot)
                if (other_person(slot))
                    lobby::net_forward_player_colour(game.players[slot], -1, hooks);
            if (!flush())
                return false;
            if (!send_host_agreements())
                return false;
        } else {
            // The guest tries the default colour twice and then asks for any free one.
            for (const auto colour : {0, 0, -1})
                lobby::net_forward_player_colour(game.players[local], colour, hooks);
            records::net_send_player_setup(match);
        }
        return flush();
    }

    /// @return the name under which a player without the selected map asks the host for it
    std::string map_path() const { return "MAPS\\" + std::string(selected.mission_name) + ".KMP"; }

    /// Answers a request for the selected map, which only the host sends, or takes the next
    /// part of it. A guest whose host refuses the map or sends one it cannot take has no battle.
    void take_file_record(std::span<const uint8_t> bytes, uint8_t seat) {
        using Result = records::TransferResult;
        transfer_store.offer(hosting && selected.mission_name[0] ? map_path() : std::string{});
        const bool receiving = seat < files.slots.size() && files.slots[seat] &&
                               std::holds_alternative<records::RecvData>(files.slots[seat]->state);
        const auto outcome = records::net_handle_file_transfer(files, bytes, seat);
        if (receiving && (outcome == Result::rejected || outcome == Result::malformed ||
                          outcome == Result::unavailable))
            failed = true;
        else if (outcome == Result::malformed)
            refuse_sender(sender, "a malformed map request");
    }

    /// Sends a clock record in a datagram of its own, after the records
    /// already queued, as the original sends it.
    uint32_t broadcast_alone(uint32_t from, std::span<const uint8_t> bytes) {
        if (!flush())
            return 0;
        const bool guaranteed = connection.guaranteed;
        session::session_set_guaranteed(&connection, false);
        const auto sent = records::net_broadcast_record(delivery, from, bytes);
        flush();
        session::session_set_guaranteed(&connection, guaranteed);
        return sent && !failed;
    }

    bool flush(bool force = true) {
        const wire::FrameSink sink{this, emit};
        wire::send_channel_flush(&broadcast, send_time, force, sink);
        for (auto& channel : directed)
            wire::send_channel_flush(&channel, send_time, force, sink);
        return !failed;
    }

    /// Sends the next block of each file another player is waiting for.
    void serve_files() {
        if (!records::net_any_file_slot_pending(files.slots))
            return;
        records::net_service_pending_file_slots(files);
    }

    bool expired() { return sock::host_now_ms(&socket) - began >= wait_ms; }

    /// Counts every player's silence from now, as loading starts.
    void hear_everyone() { heard.fill(sock::host_now_ms(&socket)); }

    /// Looks for players who have gone silent while the match loads. One who loads slowly
    /// goes on sending, however long it takes. One who sends nothing gets as long as a
    /// silent player does in play: the game's timeout and the countdown after it. This
    /// machine may itself have been too busy to read, so nobody is silent before
    /// everything that came has been read.
    void reject_silent() {
        if (!wire_empty)
            return;
        const auto now = sock::host_now_ms(&socket);
        const auto longest =
            static_cast<uint32_t>(drop_timeout_secs + control::stall_grace_seconds) * second_ms;
        for (uint8_t slot = 0; slot < seat_limit; ++slot)
            if (other_person(slot) && now - heard[slot] >= longest)
                (void)records::net_send_reject(
                    match, game.players[slot].directplay_id, control::stall_reject_reason
                );
    }

    /// Notes that a player has gone while the match loads, with the computers of the same
    /// machine. The others are told once and load on without them.
    void lose_while_loading(uint32_t id) {
        const auto slot = seat_of(id);
        if (own_seat(slot)) {
            // The others gave this machine up. It has no part in their battle.
            failed = true;
            return;
        }
        if (!other_player(slot))
            return;
        std::array<bool, seat_limit> machine{};
        for (uint8_t seat = 0; seat < seat_limit; ++seat)
            machine[seat] = speaks_for(slot, seat);
        // Without its host the battle ends here for everyone, and the others go too.
        const bool ending = gone_loading[host_seat] && game.match_phase != in_play;
        for (uint8_t seat = 0; seat < seat_limit; ++seat) {
            if (!machine[seat])
                continue;
            if (!remote_computer[seat] && !ending) {
                out << "Kingdoms player " << game.players[seat].name << " left the game.\n";
                notices.emplace_back(
                    control::format_session_notice(game.players[seat], false, notice_buffer)
                );
            }
            gone_loading[seat] = true;
            setups[seat].role = {};
            commander_built[seat] = true;
            set_aside[seat].clear();
            held[seat].clear();
            if (waiting && waiting->from == game.players[seat].directplay_id)
                waiting.reset();
            // A map this machine still sends there would hold up its own loading.
            if (auto& file = files.slots[seat]) {
                if (std::holds_alternative<records::SendData>(file->state))
                    records::net_destroy_send_data(*file);
                file.reset();
            }
        }
    }

    /// Runs what goes on beside the loading (LanRoom::bind_wait_service). An exception must
    /// not pass through the mission's own load, so one ends this machine's loading instead.
    /// @return false when it threw
    bool serve_wait() {
        if (!wait_service)
            return true;
        try {
            wait_service();
        } catch (const std::exception& error) {
            out << "Loading: " << error.what() << '\n';
            failed = true;
        }
        return !failed;
    }

    /// Looks who is still there while the match loads. The others load on without a guest
    /// who has gone. Without the host nobody can finish loading, as nobody gives out the
    /// starts, but once the battle has begun another player takes the host's part over.
    /// @return false when the battle ends here: the host is needed, or nobody else is left
    bool still_together() {
        if (failed || !serve_wait())
            return false;
        reject_silent();
        if (std::ranges::none_of(gone_loading, std::identity{}))
            return !failed;
        const bool begun = game.match_phase == in_play;
        bool others = false;
        for (uint8_t slot = 0; slot < seat_limit; ++slot)
            others = others || other_person(slot);
        if (others && (begun || !gone_loading[host_seat]))
            return !failed;
        out << "The other Kingdoms player left the game.\n";
        end_told = failed = true;
        return false;
    }

    /// Takes everyone who left while the match loaded out of it, as a live match does at
    /// once: their units go, and the match's own result check decides who has won.
    void drop_gone_loading() {
        for (uint8_t slot = 0; slot < seat_limit; ++slot)
            if (std::exchange(gone_loading[slot], false))
                drop_seat(game.players[slot].directplay_id);
    }

    /// Shows the kept lines in the battle's own messages. Only for a step of the battle, which
    /// lends the room its messages.
    void show_notices() {
        constexpr uint8_t notice_channel = 4;
        const auto& calls = events->hooks;
        for (const auto& line : std::exchange(notices, {}))
            calls.chat(calls.context, line, notice_channel, 0, local);
    }

    /// Scaled display clock (30 ticks per second) shared by pings, samples and stall checks.
    uint32_t scaled_clock() const {
        if (load_display && load_clock.seconds)
            return media::video::video_scale_display_clock(*load_display, load_clock);
        return 0;
    }

    /// Runs the stall scan against the real `Reject.gui` frontend window and translation table.
    void poll_stall() {
        const control::StallUiHooks ui{
            .context = this,
            .find_dialog = [](void* ctx) -> ui::frontend::RejectPlayer* {
                auto& room = *static_cast<Room*>(ctx);
                return room.reject_dialog ? &room.reject_dialog->record() : nullptr;
            },
            .open_dialog = [](void* ctx, uint32_t player_id) -> ui::frontend::RejectPlayer* {
                auto& room = *static_cast<Room*>(ctx);
                auto dlg = std::make_unique<LiveRejectDialog>();
                if (const auto problem = read_panel(*room.artwork, "reject", dlg->root);
                    !problem.empty())
                    return nullptr;
                shift_widget(
                    dlg->root,
                    (room.display_width - dlg->root.width) / 2 - dlg->root.x,
                    (room.display_height - dlg->root.height) / 2 - dlg->root.y
                );
                dlg->desk = std::make_unique<WidgetDesk>(
                    dlg->root,
                    room.display_width,
                    room.display_height,
                    static_cast<uint32_t>(sizeof(ui::frontend::RejectPlayer))
                );
                auto& rec = dlg->record();
                rec.selected = player_id;
                rec.window.close = 0;
                dlg->desk->apply();
                room.reject_dialog = std::move(dlg);
                return &room.reject_dialog->record();
            },
            .find_child = [](void* ctx,
                             ui::frontend::RejectPlayer& dialog,
                             const char* name,
                             const char* kind) -> KingdomsWindow* {
                auto& room = *static_cast<Room*>(ctx);
                return ui::gui::window_named(
                    room.reject_dialog->desk->records(), dialog.window, name, kind
                );
            },
            .lookup_text = [](void* ctx, const char* key) -> const char* {
                return data::languages::translate(static_cast<Room*>(ctx)->labels, key);
            },
            .set_caption =
                [](void* ctx, KingdomsWindow* widget, const char* text, int32_t style) {
                    auto& room = *static_cast<Room*>(ctx);
                    if (!widget)
                        return;
                    auto& shown = room.reject_dialog->shown;
                    if (shown != text) {
                        shown = text;
                        room.out << shown << '\n';
                    }
                    const auto desk_records = room.reject_dialog->desk->records();
                    ui::gui::gui_set_state_text(
                        desk_records, *widget, widget->state_index, text, style
                    );
                    room.reject_dialog->desk->apply();
                },
            .close_dialog = [](
                                void* ctx, ui::frontend::RejectPlayer&
                            ) { static_cast<Room*>(ctx)->reject_dialog.reset(); },
        };
        control::poll_stall_timeout(stall_monitor, *rules, match, scaled_clock(), ui);
    }

    /// Counts who votes on a player: every person but one who stopped answering,
    /// and which of them the player allies both ways.
    votes::VoteElectorate voters(const votes::Vote& vote, uint8_t target) const {
        votes::VoteElectorate electorate{};
        for (uint8_t seat = 0; seat < seat_limit; ++seat) {
            if ((seat != local && !other_person(seat)) || !game.players[seat].occupied ||
                (seat == target && vote.flag == oa::netgame::vote_flag_timeout))
                continue;
            ++electorate.count;
            if (seat != target && game.players[seat].allied[target] != 0 &&
                game.players[target].allied[seat] != 0)
                electorate.target_allies =
                    static_cast<uint16_t>(electorate.target_allies | (1u << seat));
        }
        return electorate;
    }

    /// Writes a line of the votes in the battle's messages and the log. A player types between
    /// the battle's steps, and a vote can also arrive before the first one: the next step shows
    /// such a line.
    void vote_notice(const std::string& line) {
        notices.push_back(line);
        if (events)
            show_notices();
        out << line << '\n';
    }

    /// Shows a vote as it opens or changes.
    void show_vote(const votes::Vote& vote) {
        const auto target = seat_of(vote.target_id);
        if (target == seat_limit)
            return;
        std::ostringstream line;
        line << (vote.flag == oa::netgame::vote_flag_timeout ? "Timeout" : "Vote") << ": reject "
             << game.players[target].name << " (" << std::popcount(vote.yes) << " yes/"
             << std::popcount(vote.no) << " no/" << +voters(vote, target).count << ", "
             << votes::vote_seconds_left(vote, scaled_clock()) << "s)";
        vote_notice(line.str());
    }

    /// Sends one player what LanRoom::send_view_message describes.
    void send_view(uint8_t kind, std::span<const uint8_t> bytes, uint8_t seat);

    /// Tells the other people's machines about a vote.
    void send_vote(uint8_t asks, const votes::Vote& vote);

    /// Opens a vote for this machine.
    /// @return the vote, or null when none can be opened
    votes::Vote* open_vote(uint32_t target, uint8_t flag) {
        const auto seconds =
            flag == oa::netgame::vote_flag_timeout ? silent_vote_seconds : vote_seconds;
        return votes::vote_open(
            vote_board, target, flag, scaled_clock(), seconds * votes::vote_time_ticks_per_second
        );
    }

    /// Takes a vote message of another person's machine.
    void take_vote(std::span<const uint8_t> bytes, uint8_t from) {
        if (vote_seconds == 0 || stage != LanStage::placed || !other_person(from) ||
            bytes.size() != vote_message_bytes)
            return;
        const uint8_t asks = bytes.front(), flag = bytes.back();
        const auto target = oa::netgame::load_u32(bytes.data() + 1);
        auto* vote = votes::vote_find(vote_board, target);
        if (asks == oa::netgame::vote_op_propose) {
            const auto seat = seat_of(target);
            // Each machine sees for itself who stopped answering.
            if (flag != oa::netgame::vote_flag_manual || (seat != local && !other_person(seat)))
                return;
            if (!vote)
                vote = open_vote(target, flag);
        }
        if (!vote)
            return;
        votes::vote_cast(*vote, from, asks != oa::netgame::vote_op_no);
        show_vote(*vote);
    }

    /// Opens a vote on every player who has stopped answering, ends the vote on one
    /// who answers again, and removes a player once a vote on them passes.
    void poll_votes() {
        const auto now = scaled_clock();
        const auto limit =
            static_cast<uint32_t>(rules->multi_timeout_secs) * votes::vote_time_ticks_per_second;
        // Nobody falls silent while the game is paused, as without votes.
        const bool paused = (game.pause_bit & OA_KINGDOMS_PAUSE_BIT) != 0;
        if (paused)
            stall_monitor.reject_clock = now;
        for (uint8_t seat = 0; seat < seat_limit; ++seat) {
            if (!other_person(seat))
                continue;
            const auto& player = game.players[seat];
            const auto heard_at = std::max(player.clock_sample, stall_monitor.reject_clock);
            const bool silent = !paused && now - heard_at > limit;
            auto* vote = votes::vote_find(vote_board, player.directplay_id);
            if (silent && !vote) {
                vote = open_vote(player.directplay_id, oa::netgame::vote_flag_timeout);
                if (vote)
                    show_vote(*vote);
            } else if (!silent && vote && vote->flag == oa::netgame::vote_flag_timeout) {
                *vote = {};
            }
        }
        for (auto& vote : vote_board.votes) {
            if (vote.target_id == 0)
                continue;
            const auto target = seat_of(vote.target_id);
            if (target == seat_limit) {
                vote = {};
                continue;
            }
            const auto verdict = votes::vote_tally(vote, voters(vote, target), now);
            if (verdict == votes::VoteResult::open)
                continue;
            const auto id = vote.target_id;
            const std::string name = game.players[target].name;
            votes::vote_close(vote_board, vote, verdict, now);
            const bool passed = verdict == votes::VoteResult::passed;
            vote_notice(name + (passed ? " rejected" : " stays in the game"));
            // The player's own machine leaves when another tells it to.
            if (passed && target != local)
                (void)records::net_send_reject(match, id, control::stall_reject_reason);
        }
    }

    /// Drops a rejected or disconnected seat and updates host ownership on handover.
    void drop_seat(uint32_t id) {
        if (const auto slot = seat_of(id); slot != seat_limit && registering[slot]) {
            release_seat(slot);
            return;
        }
        if (stage < LanStage::starting) {
            const auto slot = seat_of(id);
            if (slot == seat_limit)
                return;
            // A guest who is put out leaves the whole room, so its rows no longer matter.
            if (!hosting && id == local_id) {
                rejected = true;
                return;
            }
            out << "Kingdoms " << (remote_computer[slot] ? "computer " : "player ")
                << game.players[slot].name << " left the room.\n";
            remote_computer[slot] = false;
            setup_from[slot] = false;
            peer_room[slot].reset();
            differing_files[slot] = false;
            std::erase_if(early, [&](const auto& item) { return item.from == id; });
            joined = true;
        } else if (recorder)
            recorder->left(game.sim_tick, id);
        if (const auto slot = seat_of(id); slot != seat_limit && stage >= LanStage::starting) {
            out << "Kingdoms dropped player " << game.players[slot].name << " at tick "
                << game.sim_tick << ".\n";
            // The drop clears the seat's id. The match's score report still names the player by it.
            reports.seats[slot].player.net_id = id;
            set_aside[slot].clear();
            held[slot].clear();
        }
        const control::DropPlayerHooks drop_hooks{
            .context = this,
            .find_player = [](void* ctx, uint32_t target) -> KingdomsPlayer* {
                auto& room = *static_cast<Room*>(ctx);
                const auto slot = records::net_find_player_slot(room.match, target);
                return slot != OA_KINGDOMS_PLAYER_COUNT ? &room.game.players[slot] : nullptr;
            },
            .reset_alliances =
                [](void* ctx, uint8_t full) {
                    auto& room = *static_cast<Room*>(ctx);
                    int32_t scope = 0;
                    (void)sim::core::phases::sim_reset_seat_alliances(
                        room.game, full, &scope, {.context = ctx, .info_for = info_for}
                    );
                },
            .clear_team =
                [](void* ctx, KingdomsPlayer& seat, uint8_t team_mark) {
                    auto& room = *static_cast<Room*>(ctx);
                    sim::core::phases::info_alliance_mark(room.info[seat.index]).mark = team_mark;
                    records::net_send_player_setup(room.match);
                    const sim::core::remote::AlliedHooks allied{
                        .context = ctx,
                        .next_allied_seat =
                            [](void* raw, int32_t s, int32_t start) {
                                auto& r = *static_cast<Room*>(raw);
                                return sim::core::remote::sim_next_allied_seat(
                                    r.game, s, start, {.context = raw, .info_for = info_for}
                                );
                            },
                        .seats = {.context = ctx, .info_for = info_for},
                    };
                    sim::core::remote::sim_rebuild_alliance_rows(room.game, allied);
                },
            .find_slot =
                [](void* ctx, uint32_t target) {
                    return records::net_find_player_slot(static_cast<Room*>(ctx)->match, target);
                },
            .destroy_units =
                [](void* ctx, uint8_t slot) {
                    auto& room = *static_cast<Room*>(ctx);
                    if (room.announcements) {
                        sim::combat::sim_destroy_player_units(*room.announcements, slot);
                        return;
                    }
                    if (room.game.players[slot].unit_limit == 0)
                        return;
                    records::not_implemented("sim_destroy_player_units");
                },
            .set_status = [](void* ctx,
                             KingdomsPlayer& seat,
                             uint8_t status) { lobby::set_status<info_for>(ctx, seat, status); },
            .remove_player =
                [](void* ctx, uint32_t target) {
                    auto& room = *static_cast<Room*>(ctx);
                    if (!room.connected)
                        return;
                    // Its last settings still wait to be sent, and only it can send them.
                    if (!room.flush())
                        room.failed = true;
                    (void)session::session_remove_player(&room.connection, target);
                },
            .release_colour =
                [](void* ctx, KingdomsPlayer& seat) {
                    lobby::net_release_player_colour(static_cast<Room*>(ctx)->owners, seat);
                },
            .mission_kind = [](void* ctx) { return static_cast<Room*>(ctx)->selected.header.kind; },
            .submit_report =
                [](void* ctx, int32_t event, uint8_t routes) {
                    auto& room = *static_cast<Room*>(ctx);
                    (void)netgame::match_status::net_submit_match_report(
                        room.reports, event, routes, room.report_hooks
                    );
                },
            .designate_host =
                [](void* ctx) {
                    auto& room = *static_cast<Room*>(ctx);
                    records::sim_designate_highest_slot(room.match);
                    const auto elected = lobby::net_find_host_seat(room.match);
                    if (elected != seat_limit) {
                        room.host_seat = elected;
                        room.hosting = elected == local;
                        const auto& seat = room.game.players[elected];
                        room.out << "Kingdoms host is now " << seat.name << " id "
                                 << seat.directplay_id << (room.hosting ? ", this machine" : "")
                                 << ".\n";
                    }
                },
            .finish_reset = end_alliance_reset_scope,
        };
        control::net_drop_player(game, info, id, drop_hooks);
        if (id == remote_id) {
            remote_id = 0;
            for (uint8_t slot = remote; slot != seat_limit; ++slot) {
                const auto& seat = game.players[slot];
                if (other_player(slot)) {
                    remote_id = seat.directplay_id;
                    break;
                }
            }
        }
    }

    /// Routes a DirectPlay system message already decoded into `packet` during play.
    bool dispatch_system_message(size_t size) {
        // A battle's players bring their data in their own settings and keep the names they
        // joined with, so a change the session announces has nothing to apply to.
        constexpr uint32_t data_changed = 0x102, name_changed = 0x103;
        const auto event = size < sizeof(uint32_t) ? 0 : base::bytes::load_le32(packet.data());
        if (event == data_changed || event == name_changed)
            return !socket.engine.session_lost;
        system_message_size = size;
        wire::dplay::PlayerDestroyedView player{};
        const bool left =
            wire::dplay::decode_player_destroyed_image(packet.data(), size, &player) &&
            player.player_type == wire::dplay::system_message::player_type_player;
        records::net_dispatch_records(match);
        settle_malformed();
        if (!remote_id) {
            // The drop destroyed the player's units. The match plays on and its
            // own result check decides it.
            if (left) {
                peers_gone = true;
                out << "The other Kingdoms player left the game.\n";
            }
            return true;
        }
        return !socket.engine.session_lost;
    }

    /// One loading sample when the display clock has reached the next step.
    /// A clock that is not bound yet leaves the stamp alone.
    void sample_load_clock() {
        if (selected.header.kind != network_mission || !load_display || !load_clock.seconds)
            return;
        const auto now = media::video::video_scale_display_clock(*load_display, load_clock);
        if (static_cast<int32_t>(now - load_stamp) < static_cast<int32_t>(load_clock_step))
            return;
        load_stamp = now;
        records::net_broadcast_load_state(delivery);
        records::net_send_ping(match);
        step_score_clock();
    }

    void step_score_clock() {
        netgame::match_status::ReportHooks hooks{};
        hooks.context = this;
        hooks.submit = [](void* owner, int32_t, uint8_t) -> uint32_t {
            static_cast<Room*>(owner)->scores_due = true;
            return 0;
        };
        netgame::match_status::core_step_countdown_timer(&score_clock, false, hooks);
    }

    /// The first player of a machine also sends some records about the units of
    /// the computer players that the machine runs.
    /// @param from the seat a record came from
    /// @param seat the seat whose unit it names
    /// @return true when both players are on the same other machine
    bool speaks_for(uint8_t from, uint8_t seat) const {
        return other_player(from) && other_player(seat) &&
               (from == seat ||
                (game.players[from].group && game.players[from].group == game.players[seat].group));
    }

    /// Unit creation and conversion messages belong to the sending machine's pools.
    bool remote_slot(uint16_t slot) const {
        const auto from = seat_of(sender);
        if (!slot || slot >= env.unit_count)
            return false;
        for (uint8_t owner = remote; owner < seat_limit; ++owner)
            if (const auto& seat = game.players[owner];
                speaks_for(from, owner) && slot >= seat.units_begin && slot <= seat.units_end)
                return true;
        return false;
    }

    /// Admit only the other player's room messages before the match starts.
    bool accept(std::span<const uint8_t> bytes) {
        const auto type = bytes.front();
        if (type == record_type::ping)
            return bytes.size() == sizeof(records::wire::ClockMessage);
        // Chat is admitted at every stage: the battle room shows it before
        // the start, and the match shows it afterwards.
        if (type == record_type::chat)
            return bytes.size() == layout.length[record_type::chat];
        if (type == record_type::speed)
            return stage == LanStage::placed && events &&
                   bytes.size() == sizeof(records::wire::PairMessage);
        if (type == record_type::reject)
            return bytes.size() == layout.length[record_type::reject];
        if (type == record_type::disconnect)
            return bytes.size() == layout.length[record_type::disconnect];
        if (type == record_type::mismatch)
            return bytes.size() == layout.length[record_type::mismatch] &&
                   match.hooks.chat != nullptr;
        if (type == record_type::finish)
            return stage == LanStage::placed && events &&
                   bytes.size() == layout.length[record_type::finish];
        if (type == record_type::file_transfer)
            return stage >= LanStage::catalogue && stage < LanStage::placed &&
                   bytes.size() >= sizeof(records::TransferHeader);
        if (type == record_type::player_setup) {
            records::wire::PlayerSetup message{};
            std::memcpy(&message, bytes.data(), sizeof message);
            const auto& peer = message.info;
            const auto from = seat_of(sender);
            // Only the host's settings carry the host mark, and they always name a map. In a
            // battle whose host has left, settings written before the sender knew its new host
            // can arrive after this machine does, and the reverse: hand_over keeps the mark.
            const bool from_host =
                stage == LanStage::placed ? peer.host != 0 : !hosting && from == host_seat;
            if (from == seat_limit || peer.version != connection.join_version_word ||
                peer.stored_mark != transport::net_player_data_size() ||
                bool(peer.host) != from_host ||
                peer.lobby_role != (remote_computer[from] ? computer_seat : playing_seat) ||
                (peer.colour != unset_colour && peer.colour >= owners.size()) ||
                peer.side >= std::size(game.sides) ||
                !std::memchr(peer.map_name, 0, sizeof peer.map_name) ||
                (from_host && !peer.map_name[0]) || !plain_map_name(peer.map_name) ||
                // A guest can echo a launch's map even when the host lacks it.
                (hosting && peer.map_name[0] && !same_name(peer.map_name, info[local].map_name) &&
                 !installed(peer.map_name)) ||
                (stage >= LanStage::starting && from_host &&
                 std::strcmp(peer.map_name, info[local].map_name)))
                return false;
            setup_from[from] = true;
        } else if (type == record_type::player_status_reply) {
            return stage == LanStage::placed && bytes.size() == sizeof(records::wire::PairMessage);
        } else if (type == record_type::player_status) {
            return stage == LanStage::placed && result &&
                   bytes.size() == sizeof(records::wire::PlayerStatus);
        } else if (type == record_type::unit_state) {
            return stage == LanStage::placed && stream && rules;
        } else if (type == record_type::spawn) {
            const auto from = seat_of(sender);
            const bool opening = stage == LanStage::loaded && construction && from < seat_limit &&
                                 !commander_slots[from];
            if (!opening && !events)
                return false;
            sim::core::units::UnitSpawnMessage spawn{};
            std::memcpy(&spawn, bytes.data(), sizeof spawn);
            if (!remote_slot(spawn.slot) || !spawn.type || spawn.type >= env.def_count ||
                (opening && (spawn.type != commander_types[from] ||
                             (env.units[spawn.slot].flags & OA_KINGDOMS_UNIT_ALIVE))))
                return false;
            if (opening)
                commander_slots[from] = spawn.slot;
        } else if (type == record_type::unit_position) {
            // An unload places the passenger before releasing the link to the carrier.
            if (!events || bytes.size() != sizeof(records::wire::MoveMessage))
                return false;
            records::wire::MoveMessage move{};
            std::memcpy(&move, bytes.data(), sizeof move);
            // The passenger can be another player's, an ally's one for instance.
            return base::bytes::load_le16(move.unit) < env.unit_count;
        } else if (type == record_type::carry) {
            if (!events || !events->links || bytes.size() != sizeof(KingdomsCarryRecord))
                return false;
            KingdomsCarryRecord link{};
            std::memcpy(&link, bytes.data(), sizeof link);
            // Each machine frees what a destroyed carrier held, whoever owns the units.
            // `ignored` has passed over a link to a carrier that is falling.
            return base::bytes::load_le16(link.child) < env.unit_count &&
                   base::bytes::load_le16(link.parent) < env.unit_count;
        } else if (type == record_type::feature) {
            return events && bytes.size() == layout.length[record_type::feature];
        } else if (type == record_type::tile_damage) {
            // The host alone keeps the damage of map features.
            return events && hosting && bytes.size() == sizeof(records::wire::TileDamage);
        } else if (type == record_type::conversion) {
            if (!events || bytes.size() != sizeof(records::wire::ConvertMessage))
                return false;
            records::wire::ConvertMessage given{};
            std::memcpy(&given, bytes.data(), sizeof given);
            return remote_slot(base::bytes::load_le16(given.unit));
        } else if (type == record_type::unit_name) {
            if (!events || bytes.size() != sizeof(records::wire::UnitNameMessage))
                return false;
            records::wire::UnitNameMessage named{};
            std::memcpy(&named, bytes.data(), sizeof named);
            return remote_slot(base::bytes::load_le16(named.unit));
        } else if (type == record_type::mana) {
            if (stage != LanStage::placed || !events || !own_player(recipient) ||
                bytes.size() != sizeof(records::wire::ManaMessage))
                return false;
            records::wire::ManaMessage given{};
            std::memcpy(&given, bytes.data(), sizeof given);
            return std::isfinite(std::bit_cast<float>(base::bytes::load_le32(given.amount)));
        } else if (type == record_type::team) {
            return events && bytes.size() == sizeof(records::wire::DirectedMessage);
        } else if (type == record_type::completion) {
            const auto from = seat_of(sender);
            return events || (stage == LanStage::loaded && construction && from < seat_limit &&
                              commander_slots[from]);
        } else if (
            type == record_type::script || type == record_type::activity ||
            type == record_type::hit || type == record_type::death ||
            type == record_type::projectile || type == record_type::aim || type == record_type::fire
        ) {
            return events != nullptr;
        } else if (
            type == record_type::loaded ||
            type == (hosting ? record_type::roster_reply : record_type::roster)
        ) {
            // The match loads from the unit name exchange on. In a room of more
            // than two, the host and the other guests can be further on than
            // this machine and send their loaded records and the starts then.
            return stage >= LanStage::catalogue;
        } else if (type == record_type::unit_names) {
            // The last catalogue completion can follow the commander even
            // on the reliable stream. Keep dispatching that empty record to
            // the exchange, but never add names to a running match.
            return names.active && stage >= LanStage::catalogue &&
                   (stage < LanStage::placed || bytes.size() == sizeof(records::UnitRecordHeader));
        } else if (type == record_type::load_state) {
            // The host can start while this machine still settles the room, when
            // a computer player was the last to join: every guest was ready.
            return stage >= LanStage::opening;
        } else if (type == (hosting ? record_type::colour_request : record_type::colour_reply)) {
            const auto from = seat_of(sender);
            if (from == seat_limit ||
                (!hosting && (from != host_seat || bytes[1] >= owners.size())))
                return false;
            colour_from[from] = true;
            recoloured = recoloured || (!hosting && recipient != local_id);
        } else if (type != (hosting ? record_type::group_request : record_type::group_reply))
            return false;
        return true;
    }

    /// The ring owns its own copy. Dispatch can reuse the session packet for a reply.
    size_t read_record(std::span<uint8_t> bytes, KingdomsNetSession& net) {
        settle_malformed();
        if (system_message_size) {
            sender = wire::system_message_sender_id;
            net.receive_from = wire::system_message_sender_id;
            net.receive_to = local_id;
            return std::exchange(system_message_size, 0);
        }
        if (!inbox.empty()) {
            auto message = std::move(inbox.front());
            inbox.erase(inbox.begin());
            sender = remote_id;
            recipient = local_id;
            if (message.empty() || message.size() > bytes.size() || !accept(message)) {
                failed = true;
                return 0;
            }
            net.receive_from = remote_id;
            net.receive_to = local_id;
            hand_over(bytes, message);
            return message.size();
        }
        for (uint8_t slot = remote; slot < seat_limit; ++slot) {
            auto& kept = set_aside[slot];
            if (!kept_due(slot))
                continue;
            const auto message = kept.take();
            sender = message.from;
            recipient = message.to;
            if (message.bytes.size() > bytes.size() || !accept(message.bytes)) {
                refuse_sender(sender, "a record");
                if (failed)
                    return 0;
                // The player's other records go with its place.
                --slot;
                continue;
            }
            net.receive_from = sender;
            net.receive_to = recipient;
            report_record(message.bytes.front());
            hand_over(bytes, message.bytes);
            return message.bytes.size();
        }
        const uint8_t* data{};
        uint16_t length{};
        uint16_t expected{};
        for (;;) {
            if (failed || !take_due(data, length))
                return 0;
            if (!length || length > bytes.size() ||
                wire::record_wire_length(data, length, &expected, &layout) != wire::WireError::ok ||
                length != expected) {
                refuse_sender(sender, "a malformed record");
                continue;
            }
            // A player who left the match can still have records waiting. No seat takes them.
            const auto from = seat_of(sender);
            if (stage >= LanStage::starting && (from == seat_limit || gone_loading[from]))
                continue;
            if (was_unseated(sender) || was_refused(sender))
                continue;
            // A record that came too early waits, and so does everything that player
            // sends after it; the others' records go on arriving meanwhile.
            if (from < seat_limit && (!set_aside[from].empty() || too_early(from, data[0]))) {
                if (!set_aside[from].keep({sender, local_id, {data, data + length}}))
                    refuse_sender(sender, "more early records than are kept");
                continue;
            }
            if (ignored({data, length}))
                continue;
            if (accept({data, length}))
                break;
            refuse_sender(sender, "a record");
        }
        net.receive_from = sender;
        net.receive_to = recipient;
        report_record(data[0]);
        hand_over(bytes, {data, length});
        return length;
    }

    /// @return true when the host's battle runs its map's script
    bool scripted() const {
        return !(info[hosting ? local : host_seat].flags & OA_KINGDOMS_INFO_NO_MAP_SCRIPT);
    }

    /// Turns the map's script on for a map that has one, and off for any other.
    void script_follows_map() {
        auto& own = info[local];
        const bool script = has_script && has_script(own.map_name);
        own.flags = static_cast<uint8_t>(
            script ? own.flags & ~OA_KINGDOMS_INFO_NO_MAP_SCRIPT
                   : own.flags | OA_KINGDOMS_INFO_NO_MAP_SCRIPT
        );
    }

    /// Gives the host's settings the values every battle with a map's script has: the players
    /// start in the order of their seats and see what their units see on a map still to be
    /// explored, and the death of a monarch beats nobody. The room's own choices are out of use.
    void script_sets_rules() {
        auto& own = info[local];
        const auto kept =
            own.flags & ~(OA_KINGDOMS_INFO_RANDOM_START | OA_KINGDOMS_INFO_MONARCH_DEATH);
        own.flags =
            static_cast<uint8_t>(kept | OA_KINGDOMS_INFO_MAPPING | OA_KINGDOMS_INFO_LINE_OF_SIGHT);
    }

    /// Applies the completed units other machines report: before the battle only each
    /// player's commander, then whatever the battle builds.
    void bind_completions() {
        match.hooks.builder =
            [](void* owner, KingdomsUnit* source, KingdomsUnit& unit, int32_t mode) {
                auto& peer = *static_cast<Room*>(owner);
                // A completion names a unit of the machine that sent it.
                const auto from = peer.seat_of(peer.sender);
                if (peer.events) {
                    const auto& calls = peer.events->hooks;
                    if (!peer.speaks_for(from, unit.seat_byte) ||
                        (source && !peer.speaks_for(from, source->seat_byte)))
                        peer.refuse_sender(peer.sender, "a completed unit");
                    else
                        calls.builder(calls.context, source, unit, mode);
                    return;
                }
                if (!peer.construction || !peer.other_player(from) || peer.commander_built[from] ||
                    source != &unit || unit.slot_index != peer.commander_slots[from] ||
                    unit.type_index != peer.commander_types[from]) {
                    peer.refuse_sender(peer.sender, "a completed unit");
                    return;
                }
                sim::orders::sim_finish_construction(source, &unit, mode, *peer.construction);
                // Completion clears the build fraction. Only the owner's state stream
                // supplies current health for a remote unit.
                if (unit.seat_byte != from || !(unit.flags & OA_KINGDOMS_UNIT_ALIVE) ||
                    (unit.flags & OA_KINGDOMS_UNIT_DYING) || unit.build_remaining != 0.0f) {
                    peer.failed = true;
                    return;
                }
                peer.commander_built[from] = true;
                if (std::ranges::all_of(peer.commander_built, [](bool built) { return built; }))
                    peer.stage = LanStage::placed;
            };
    }

    /// Sends the last loading records on the stream, then lets the battle's own go as
    /// datagrams.
    /// @return empty on success, otherwise the network error
    std::string leave_loading() {
        if (!flush())
            return "The last loading records could not be sent.";
        session::session_set_guaranteed(&connection, false);
        return {};
    }

    /// @return true once the players' commander records can be applied
    bool placing() const {
        return (stage == LanStage::loaded && construction) || stage >= LanStage::placed;
    }

    /// The machines of a room do not pass the steps of loading together.
    ///
    /// @param from the seat a record came from
    /// @param type the record's first byte
    /// @return true while this machine cannot take that record yet
    bool too_early(uint8_t from, uint8_t type) const {
        // One who has heard every player start sends its unit names. In a room of three or
        // more, another player's start can still be on its way here then.
        if (stage == LanStage::starting)
            return type == record_type::unit_names;
        // A player can append its commander records to its last loaded announcement. They
        // wait until placement is bound. A map's script can also speak or decide the match
        // before it places a unit.
        return stage >= LanStage::loading && !placing() && game.loaded_ack[from] &&
               (type == record_type::spawn ||
                (scripted() && (type == record_type::chat || type == record_type::finish)));
    }

    /// @return true when the first record set aside for a player can now be applied
    bool kept_due(uint8_t from) const {
        const auto& kept = set_aside[from];
        return !kept.empty() && !too_early(from, kept.front().bytes.front());
    }

    /// @return true when a player's records set aside while loading can now be applied
    bool set_aside_due() const {
        for (uint8_t slot = remote; slot < seat_limit; ++slot)
            if (kept_due(slot))
                return true;
        return false;
    }

    /// Puts an accepted record into the match's buffer. In a battle every machine finds the
    /// next host itself, so settings get the host mark of the seat as this machine knows it.
    /// @param[out] bytes the match's buffer, which has room for the record
    void hand_over(std::span<uint8_t> bytes, std::span<const uint8_t> record) const {
        std::memcpy(bytes.data(), record.data(), record.size());
        if (stage == LanStage::placed && record.front() == record_type::player_setup)
            bytes[offsetof(records::wire::PlayerSetup, info) + offsetof(KingdomsPlayerInfo, host)] =
                !hosting && seat_of(sender) == host_seat;
    }

    /// A guest that has not yet received the host's settings sends its colour
    /// request to every player. Another guest takes no action on it. Only the host gives out
    /// the starts and says which players share a machine, whatever another guest claims.
    /// A carrier can fall here before its owner's last passenger is known.
    bool ignored(std::span<const uint8_t> bytes) const {
        const auto type = bytes.front();
        if (type == record_type::carry && events && bytes.size() == sizeof(KingdomsCarryRecord)) {
            KingdomsCarryRecord link{};
            std::memcpy(&link, bytes.data(), sizeof link);
            return falling_carrier(
                {env.units, static_cast<size_t>(env.unit_count)},
                base::bytes::load_le16(link.parent)
            );
        }
        return !hosting && seat_of(sender) != host_seat &&
               (type == record_type::colour_request || type == record_type::group_reply ||
                type == record_type::roster);
    }

    /// The tick records are stamped with and taken at. Records are due at once
    /// while no display clock is bound, as they are at its tick 0. On fixed steps they
    /// always are: the step that takes a datagram applies all of it, however fast the
    /// machine plays its steps against the display clock.
    int32_t record_tick() const {
        return pace == LanPace::locked ? 0 : static_cast<int32_t>(scaled_clock());
    }

    /// Takes the first due record, looking at the players in the order they were first heard.
    /// `sender` and `recipient` then name its two players.
    /// @param[out] data the record, in its player's copy of the frame
    /// @param[out] length its length in bytes
    /// @return false when no record is due
    bool take_due(const uint8_t*& data, uint16_t& length) {
        const auto tick = record_tick();
        for (auto& peer : receiver.peers) {
            if (!wire::pop_due_record(&peer.records, tick, &data, &length))
                continue;
            sender = peer.records.from_id;
            recipient = peer.records.to_id;
            return true;
        }
        return false;
    }

    /// @return true when a received record can be applied now
    bool any_due() const {
        return std::ranges::any_of(receiver.peers, [tick = record_tick()](const auto& peer) {
            return wire::record_due(peer.records, tick);
        });
    }

    /// @return the received records not applied yet, due or not
    size_t queued_records() const {
        size_t count = 0;
        for (const auto& peer : receiver.peers)
            count += peer.records.count;
        return count;
    }

    /// Applies the records that can be read, and answers for any the match refused.
    void dispatch_records() {
        records::net_dispatch_records(match);
        settle_malformed();
    }

    /// Dispatches the records that are due, including late load retries filtered
    /// by the match phase. The others stay in their player's ring.
    bool drain() {
        const auto queued = queued_records();
        dispatch_records();
        return !failed && queued_records() < queued;
    }

    /// Splits a frame into its sender's ring, its records spread over the ticks since
    /// that player's last frame. Every frame is: none is kept back for its sequence.
    /// While the ring still holds records, they become due instead and the frame waits.
    bool store_frame(std::span<const uint8_t> frame, uint32_t from, uint32_t to) {
        auto* peer = transport::net_find_player_frame(receiver, game, from);
        if (!peer)
            return false;
        auto& ring = peer->records;
        wire::UnpackOutcome outcome{};
        if (transport::net_unpack_received_frame(
                ring, frame, record_tick(), from, to, true, outcome
            ) != wire::WireError::ok)
            return false;
        if (outcome == wire::UnpackOutcome::requeued) {
            waiting = KeptFrame{from, to, {frame.begin(), frame.end()}};
            return true;
        }
        if (!ring.count)
            return true;
        // The records fill the frame to its last byte.
        const auto& last = ring.records[ring.write_index];
        return size_t{last.offset} + last.length == frame.size();
    }

    /// @param records a frame's records, without its header
    /// @return true when one of them can only be sent by a player whose match has begun
    static bool of_play(std::span<const uint8_t> records) {
        constexpr std::array<uint8_t, 20> begun{record_type::unit_state,
                                                record_type::player_status,
                                                record_type::player_status_reply,
                                                record_type::speed,
                                                record_type::finish,
                                                record_type::mana,
                                                record_type::unit_position,
                                                record_type::carry,
                                                record_type::team,
                                                record_type::script,
                                                record_type::activity,
                                                record_type::hit,
                                                record_type::death,
                                                record_type::unit_name,
                                                record_type::projectile,
                                                record_type::feature,
                                                record_type::tile_damage,
                                                record_type::conversion,
                                                record_type::aim,
                                                record_type::fire};
        uint16_t length{};
        while (!records.empty()) {
            if (std::ranges::find(begun, records.front()) != begun.end())
                return true;
            if (wire::record_wire_length(records.data(), records.size(), &length, &layout) !=
                    wire::WireError::ok ||
                !length || length > records.size())
                return false;
            records = records.subspan(length);
        }
        return false;
    }

    /// Splits a frame into its sender's records. One that cannot be split ends its sender's
    /// place.
    /// @return false when this machine's part in the room is over
    bool take_records(std::span<const uint8_t> frame, uint32_t from, uint32_t to) {
        if (!store_frame(frame, from, to))
            refuse_sender(from, "a malformed frame");
        return !failed;
    }

    /// Takes a message off the wire that is too long for any frame of the game.
    /// @param size its length in bytes
    /// @return false when it could not be taken
    bool refuse_long_message(uint32_t size) {
        std::vector<uint8_t> message(size);
        if (session::session_receive(&connection, message.data(), &size) !=
            wire::transport_result::ok)
            return false;
        refuse_sender(connection.recv_from, "a message that is too long");
        return !failed;
    }

    /// Queues socket bytes without dispatching them. The loading pass sends first.
    /// @param wait longest wait for a message, in milliseconds
    bool take_frame(uint32_t wait = pump_ms) {
        wire_empty = false;
        if (any_due() || !inbox.empty() || set_aside_due())
            return true;
        if (waiting) {
            const auto frame = std::move(*waiting);
            waiting.reset();
            return take_records(frame.bytes, frame.from, frame.to);
        }
        if (hold_wire) {
            wire_empty = true;
            return true;
        }
        if (stream) {
            for (auto& frames : held) {
                if (frames.empty())
                    continue;
                const auto frame = frames.take();
                return take_records(frame.bytes, frame.from, frame.to);
            }
        }
        const bool open_room = stage > LanStage::waiting && stage < LanStage::starting;
        if (open_room && !early.empty()) {
            if (!admit(false))
                return false;
            const auto known = std::ranges::find_if(early, [&](const auto& item) {
                return seat_of(item.from) != seat_limit;
            });
            if (known != early.end()) {
                const auto frame = std::move(*known);
                early.erase(known);
                return take_records(frame.bytes, frame.from, frame.to);
            }
        }
        sock::host_pump(&socket, wait);
        auto size = static_cast<uint32_t>(packet.size());
        // Opening a datagram changes its bytes, so a recording copies them first.
        const wire::NetTransport arrivals{
            this,
            nullptr,
            [](void* context, uint32_t* from, uint32_t* to, uint8_t* buffer, uint32_t* length) {
                auto& self = *static_cast<Room*>(context);
                const auto link = session::session_transport(&self.connection);
                const auto status = link.receive(link.context, from, to, buffer, length);
                self.arrived.clear();
                if (status == wire::transport_result::ok)
                    self.arrived.assign(buffer, buffer + *length);
                return status;
            }
        };
        const auto decoded = transport::net_decode_condenser_frame(
            condenser,
            connection,
            delivery.traffic,
            packet.data(),
            size,
            recorder ? &arrivals : nullptr
        );
        if (decoded == wire::transport_result::no_messages) {
            wire_empty = true;
            return true;
        }
        if (decoded == wire::transport_result::buffer_too_small && size > packet.size())
            return refuse_long_message(size);
        if (decoded != wire::transport_result::ok)
            return false;
        // The session hands a broadcast and each of its own messages to every
        // player of this machine. One copy is enough.
        const bool to_all = connection.recv_from == wire::system_message_sender_id ||
                            (size >= wire::frame_header_bytes &&
                             static_cast<int32_t>(base::bytes::load_le32(packet.data())) !=
                                 wire::unicast_frame_sequence);
        if (to_all && connection.recv_to != local_id && own_player(connection.recv_to))
            return true;
        if (connection.recv_from == wire::system_message_sender_id) {
            // A machine admitted before Play can still register a player. Preserve the
            // join data across the setup sent by the join hook in the same packet buffer.
            wire::dplay::CreatePlayerView created{};
            if (stage >= LanStage::starting &&
                wire::dplay::decode_create_player_image(packet.data(), size, &created)) {
                if (created.data_size == join_data.size())
                    std::copy_n(created.data, join_data.size(), join_data.begin());
                // Setup, colour and any rejection need a seated recipient. Once the
                // notice is handled, loading must see exactly the seats fixed at Play.
                const bool loading = stage < LanStage::placed;
                const bool sent = dispatch_system_message(size) && flush();
                const auto slot = seat_of(created.id);
                if (loading && slot != seat_limit && registering[slot] &&
                    game.players[slot].occupied)
                    remove_from_roster(slot);
                return sent;
            }
            // On fixed steps the other machine leaves once it has played its
            // ticks. Its units stay as its last update left them. A live match
            // drops a player who leaves at once, and a fixed one only when the
            // match plays on without that player.
            const bool playing = stage == LanStage::placed && game.match_phase == in_play;
            const bool stepped = playing && pace == LanPace::locked;
            // Once a seat has gone, no further owner tick can arrive from it.
            wire::dplay::PlayerDestroyedView player{};
            const bool destroyed =
                wire::dplay::decode_player_destroyed_image(packet.data(), size, &player) &&
                player.player_type == wire::dplay::system_message::player_type_player;
            const auto slot = destroyed ? seat_of(player.id) : seat_limit;
            if (slot != seat_limit && registering[slot] && !game.players[slot].occupied) {
                release_seat(slot);
                return true;
            }
            if ((playing && !stepped) || (slot != seat_limit && registering[slot]))
                return dispatch_system_message(size);
            // One who leaves while the match loads is taken out of it. The loading then
            // looks whether it can go on.
            if (stage >= LanStage::starting && stage < LanStage::placed &&
                (other_player(slot) || (slot != seat_limit && gone_loading[slot]))) {
                (void)records::net_send_reject(match, player.id, left_the_game);
                return !failed;
            }
            if (destroyed)
                std::erase(unseated, player.id);
            // Anybody but the host can leave the open room, which the others stay in. A host
            // who is then alone waits for the next guest.
            if (open_room && other_player(slot) && slot != host_seat) {
                drop_seat(player.id);
                if (!remote_id)
                    stage = LanStage::waiting;
                note_machines();
                return true;
            }
            if (other_player(slot)) {
                creator_left = open_room;
                // The losing player may already be back at the menu. Let the
                // normal result check run after the final death has completed.
                if (!stream || (!stepped && awaiting_owner(slot))) {
                    out << "The other Kingdoms player left the game.\n";
                    return false;
                }
                departed[slot] = true;
                remote_id = 0;
                for (uint8_t other = remote; other < seat_limit && !remote_id; ++other)
                    if (other_player(other))
                        remote_id = game.players[other].directplay_id;
                peers_gone = remote_id == 0;
                if (peers_gone)
                    out << "The other Kingdoms player left the game.\n";
                else
                    out << "Kingdoms player " << game.players[slot].name << " left the game.\n";
                return true;
            }
            if (slot != seat_limit && player.id != local_id) {
                out << "A Kingdoms player left the battle room.\n";
                return false;
            }
            return !socket.engine.session_lost;
        }
        if (own_player(connection.recv_from) || was_unseated(connection.recv_from))
            return true;
        if (const auto slot = seat_of(connection.recv_from); slot != seat_limit)
            heard[slot] = sock::host_now_ms(&socket);
        if (recorder && !of_view({packet.data(), size}))
            recorder->received(game.sim_tick, connection.recv_from, connection.recv_to, arrived);
        // Seat any player who has arrived before reading records about them.
        // A new guest's own records can come before the session lists that
        // guest: keep them until it does.
        if (open_room && !admit(false))
            return false;
        if ((open_room || stage == LanStage::waiting) &&
            seat_of(connection.recv_from) == seat_limit && own_player(connection.recv_to) &&
            size > wire::frame_header_bytes && early.size() < seat_limit) {
            early.push_back(
                {connection.recv_from, connection.recv_to, {packet.begin(), packet.begin() + size}}
            );
            return true;
        }
        if (stage >= LanStage::starting) {
            const auto slot = seat_of(connection.recv_from);
            if (slot == seat_limit || registering[slot] || gone_loading[slot])
                return true;
        }
        // Settings can still be on their way to a computer player that just left.
        if (open_room && !own_player(connection.recv_to))
            return true;
        // Nobody here takes what a player without a seat sends, or what is sent to nobody.
        const auto from = seat_of(connection.recv_from);
        if (from == seat_limit || !own_player(connection.recv_to))
            return true;
        if (size <= wire::frame_header_bytes) {
            refuse_sender(connection.recv_from, "an empty frame");
            return !failed;
        }
        if (packet[wire::frame_header_bytes] == wire::presence_record_type) {
            if (frames_shown)
                out << "Kingdoms agreement frame received\n";
            if (take_agreement(
                    {packet.data() + wire::frame_header_bytes, size - wire::frame_header_bytes},
                    from
                ))
                return true;
            if (!problem.empty())
                return false;
            refuse_sender(connection.recv_from, "a malformed agreement");
            return !failed;
        }
        if (frames_shown)
            out << "Kingdoms received frame " << hex_bytes({packet.data(), size})
                << computer_mark(connection.recv_from) << '\n';
        // A lost or late segment holds back the guaranteed placement on the
        // stream while the owner's datagrams go on arriving. Keep them until
        // dispatch has the completed commander and its unit stream hooks.
        if (stage >= LanStage::loading && stage < LanStage::placed &&
            of_play({packet.data() + wire::frame_header_bytes, size - wire::frame_header_bytes})) {
            if (!held[from].keep(
                    {connection.recv_from,
                     connection.recv_to,
                     {packet.begin(), packet.begin() + size}}
                ))
                refuse_sender(connection.recv_from, "more early frames than are kept");
            return !failed;
        }
        return take_records({packet.data(), size}, connection.recv_from, connection.recv_to);
    }

    /// Resumes a pending frame before taking another one from the socket.
    /// @param wait longest wait for a message, in milliseconds
    bool receive(uint32_t wait = pump_ms) {
        if (!take_frame(wait))
            return false;
        if (any_due())
            return drain();
        if (!inbox.empty()) {
            dispatch_records();
            return !failed && inbox.empty();
        }
        if (set_aside_due()) {
            dispatch_records();
            return !failed;
        }
        if (stage == LanStage::placed)
            match.hooks.timeout(this);
        return !failed;
    }

    /// Applies everything that has arrived without waiting for more, then looks
    /// once for a player who has gone silent. A live match never waits for another
    /// machine: its clock slows as the others fall behind, and a player who stays
    /// silent is counted down and dropped. A step takes no more messages than the
    /// receive queue holds, so that no sender can hold it: the rest waits for the next.
    bool catch_up() {
        catching_up = true;
        bool ok = !failed;
        std::size_t taken = 0;
        do
            ok = ok && receive(0);
        while (ok && !wire_empty && ++taken < wire::dplay::receive_queue_entries);
        catching_up = false;
        // Nobody is silent before everything that came has been read.
        if (ok && wire_empty)
            match.hooks.timeout(this);
        return ok && !failed;
    }

    /// @return true while another player has not sent its first owner update
    bool entering_play() const {
        for (uint8_t slot = remote; slot < seat_limit; ++slot)
            if (other_player(slot) && !game.players[slot].body_tick)
                return true;
        return false;
    }

    /// A map's script gives a player its units in that player's own first tick, or some seconds
    /// into the battle. Until then it has none here, just like a player who was beaten, but only
    /// a beaten player ever had any. A player who only watches never gets one.
    ///
    /// @param player the seat of another player
    /// @return true while a player who takes part in the battle has yet to get its first unit
    bool awaiting_first_unit(uint8_t player) const {
        return !game.players[player].units_built &&
               !(info[player].flags_hi & OA_KINGDOMS_INFO_HI_OPEN);
    }

    /// Waits for every other machine's owner update of the tick just played, so
    /// headless matches on fixed steps stay together at any speed. An update can
    /// be lost: that player's next one ends the wait too, and so does a long silence.
    /// A silent player gets the same countdown as in live play, even when nobody
    /// else is sending updates.
    bool keep_step() {
        const auto through = game.players[local].body_tick;
        const auto paused = [&] { return (game.pause_bit & OA_KINGDOMS_PAUSE_BIT) != 0; };
        // Another player has not sent that update yet; standing: one with units still standing,
        // or one who has yet to get its first.
        const auto behind = [&](bool standing) {
            for (uint8_t slot = remote; slot < seat_limit; ++slot)
                if (other_player(slot) && game.players[slot].body_tick < through &&
                    (!standing || awaiting_first_unit(slot) || awaiting_owner(slot)))
                    return true;
            return false;
        };
        // Dispatch precedes the unit walk. On the opening step there is no previous
        // update to apply. A faster peer's first update belongs to the next step.
        if (!paused() && game.sim_tick == 1 && through == 0)
            return !failed;
        if (paused() || !behind(false))
            return receive();
        const auto entered = sock::host_now_ms(&socket);
        bool ok = !failed;
        while (ok && !paused() && behind(false) &&
               sock::host_now_ms(&socket) - entered < lost_update_ms) {
            ok = receive();
            if (ok && !behind(true))
                break;
        }
        return ok;
    }

    /// Finds a player who left a match on fixed steps before it was over. One who
    /// has played every tick leaves level with this machine, and at most its last
    /// updates were lost. One who falls further behind was beaten or gave up.
    ///
    /// @return the seat of such a player, `seat_limit` when there is none
    uint8_t left_early() const {
        for (uint8_t slot = remote; slot < seat_limit; ++slot)
            if (departed[slot] && game.players[slot].occupied &&
                game.sim_tick > game.players[slot].body_tick + left_level_ticks)
                return slot;
        return seat_limit;
    }

    /// Drops everyone who left early, as a live match does at once: their units
    /// go, and the match's own result check decides who has won.
    void drop_left_early() {
        for (auto slot = left_early(); slot != seat_limit; slot = left_early()) {
            departed[slot] = false;
            // Tell the survivors and retire the computers of the same machine too.
            records::net_send_reject(match, game.players[slot].directplay_id, left_the_game);
        }
    }

    /// Dispatches records queued ahead of this loading pass.
    bool dispatch_loaded() {
        if (inbox.empty() && !any_due())
            return !failed;
        dispatch_records();
        if (!inbox.empty())
            failed = true;
        return !failed;
    }

    /// A defeated player can leave the last silhouette fading on this machine.
    /// The local unit walk finishes that animation without another owner update.
    ///
    /// @param player the seat of another player
    /// @return true while that player has a unit standing
    bool awaiting_owner(uint8_t player) const {
        const auto& seat = game.players[player];
        if (!seat.unit_limit)
            return false;
        for (uint32_t slot = seat.units_begin; slot <= seat.units_end; ++slot) {
            const auto flags = env.units[slot].flags;
            if ((flags & OA_KINGDOMS_UNIT_ALIVE) && !(flags & OA_KINGDOMS_UNIT_DYING))
                return true;
        }
        return false;
    }

    /// Lets every player know its machine: two people never share one, and a
    /// computer player shares the one that runs it.
    bool grouped() const {
        std::array<bool, OA_KINGDOMS_PLAYER_COUNT> people{};
        for (uint8_t slot = 0; slot < seat_limit; ++slot) {
            const auto& seat = game.players[slot];
            if (!seat.occupied)
                continue;
            if (!seat.group)
                return false;
            if (slot == local || other_person(slot)) {
                if (seat.group >= people.size() || people[seat.group])
                    return false;
                people[seat.group] = true;
            }
        }
        return game.player_count >= 2;
    }

    /// The host has every guest's settings and colour request, and the settings
    /// of the computers they run. A guest has the host's settings and its own colour.
    bool opened() const {
        if (!hosting)
            return setup_from[host_seat] && colour_from[host_seat];
        for (uint8_t slot = remote; slot < seat_limit; ++slot)
            if (other_player(slot) &&
                (!setup_from[slot] || (!remote_computer[slot] && !colour_from[slot])))
                return false;
        return true;
    }

    /// @return true when every guest is ready on the host's map
    bool guests_ready() const {
        const auto& host = info[host_seat];
        for (uint8_t slot = 0; slot < seat_limit; ++slot) {
            if (slot == host_seat || (slot != local && !other_person(slot)))
                continue;
            if (!(info[slot].session_flags & ready) ||
                std::strcmp(host.map_name, info[slot].map_name))
                return false;
        }
        return true;
    }

    /// @return true when every player has a colour of its own, which the host has given or noted
    bool coloured() const {
        std::array<bool, OA_KINGDOMS_PLAYER_COUNT> taken{};
        for (uint8_t slot = 0; slot < seat_limit; ++slot) {
            if (!game.players[slot].occupied)
                continue;
            const auto colour = info[slot].colour;
            if (colour >= owners.size() || taken[colour] || (hosting && owners[colour] != slot))
                return false;
            taken[colour] = true;
        }
        return true;
    }

    /// Measures the way to the other players while the room is open.
    ///
    /// The display clock starts with loading, so the room counts its own time.
    void ping_room() {
        constexpr uint32_t milliseconds = 1000, pulses = 30;
        constexpr uint32_t between = OA_KINGDOMS_NET_PING_STEP * milliseconds / pulses;
        const auto now = sock::host_now_ms(&socket);
        if (!remote_id || (room_pinged && now - *room_pinged < between))
            return;
        room_pinged = now;
        const auto stamp = game.ping_stamp;
        game.ping_stamp = scaled_clock() - OA_KINGDOMS_NET_PING_STEP - 1;
        records::net_send_ping(match);
        game.ping_stamp = stamp;
    }

    /// A group reply can share a frame with settings. Advance every satisfied
    /// transition before waiting for another packet.
    bool advance() {
        if (stage == LanStage::waiting) {
            // Those a host put out can still be sending. The host reads on until they have
            // left, so that nothing of theirs is taken for the next guest's. One who never
            // stops does not keep the next guest out.
            wire_empty = false;
            for (std::size_t taken = 0;
                 !unseated.empty() && !wire_empty && taken < wire::dplay::receive_queue_entries;
                 ++taken)
                if (!receive(0))
                    return false;
            if (!admit())
                return false;
            if (!remote_id)
                return true;
            joined = false;
            began = sock::host_now_ms(&socket);
            stage = LanStage::opening;
            return send_setup();
        }
        // A player can still join until the host starts the game.
        if (stage < LanStage::starting && !admit(false))
            return false;
        if (!receive())
            return false;
        if (rejected) {
            problem = "The host put this player out of the battle room.";
            return false;
        }
        if (!carry_out_refusals())
            return false;
        // The last guest may be the one who was put out.
        if (stage == LanStage::waiting)
            return true;
        if (joined && stage > LanStage::opening && stage < LanStage::starting) {
            stage = LanStage::opening;
            began = sock::host_now_ms(&socket);
        }
        joined = false;
        if (!keep_wild_seat() || !serve_room())
            return false;
        if (std::exchange(repacked, false) && !send_host_agreements())
            return false;
        if (std::exchange(recoloured, false)) {
            records::net_send_player_setup(match);
            if (!flush())
                return false;
        }
        auto& own = info[local];
        const auto& host = info[host_seat];
        if (!hosting && stage == LanStage::ready && (host.session_flags & start_requested)) {
            if (engine_seat[host_seat] && !peer_room[host_seat]) {
                problem = "The host started before its mod, profile and mutators arrived.";
                return false;
            }
            if (!engine_seat[host_seat] && profile) {
                problem = "The host plays the original game, which cannot play with a mod profile.";
                return false;
            }
            stage = LanStage::starting;
        }
        if (stage == LanStage::opening && opened()) {
            if (frames_shown)
                out << "Kingdoms " << (hosting ? "host" : "join") << " received" << received
                    << '\n';
            if (lobby::net_find_host_seat(match) != host_seat)
                return false;
            stage = LanStage::groups;
        }
        if (!hosting && stage >= LanStage::groups && stage < LanStage::starting &&
            lobby::net_take_host_map(own, host)) {
            check_pack();
            (void)unready_without_packages();
            records::net_send_player_setup(match);
            if (!flush())
                return false;
        }
        if (stage == LanStage::groups && grouped()) {
            if (hosting) {
                lobby::net_store_player_count(own, static_cast<uint8_t>(game.player_count));
                records::net_send_player_setup(match);
            }
            stage = LanStage::count;
        }
        if (stage == LanStage::count) {
            if (!flush())
                return false;
            if ((host.session_flags & player_count_mask) == game.player_count) {
                stage = LanStage::seated;
                began = sock::host_now_ms(&socket);
            }
        }
        if (hosting && stage == LanStage::ready && !guests_ready())
            stage = LanStage::seated;
        if (stage == LanStage::seated && hosting) {
            if (!flush())
                return false;
            if (guests_ready()) {
                if (!agreement_ready())
                    return problem.empty();
                // A computer player's colour can still be on its way.
                return !coloured() || confirm();
            }
        }
        // A ready guest waits for every other player's colour and readiness.
        if (stage == LanStage::seated && !hosting && settled())
            return confirm();
        return true;
    }

    /// @return true when every seat has a colour and every guest is ready
    bool settled() const { return guests_ready() && coloured(); }

    bool confirm() {
        const auto& host = info[host_seat];
        const auto& own = info[local];
        if (!grouped() || std::strncmp(host.map_name, own.map_name, sizeof host.map_name) ||
            !coloured())
            return false;
        stage = LanStage::ready;
        began = sock::host_now_ms(&socket);
        out << "Kingdoms room " << host.map_name << " players " << game.player_count << '\n';
        if (launched)
            out << "Kingdoms room rules units " << host.unit_modulus_low << " tournament "
                << live_settings().tournament << " watching "
                << int((host.flags & OA_KINGDOMS_INFO_LOW_OPTION) != 0) << '\n'
                << "Kingdoms room own team "
                << int(sim::core::phases::info_alliance_mark(info[local]).mark) << '\n';
        // The host's seat first, then the others in this machine's order.
        const auto report = [&](uint8_t slot) {
            const auto& p = game.players[slot];
            const auto& settings = info[slot];
            out << "Kingdoms seat " << int(p.index) << " " << p.name << " id " << p.directplay_id
                << " host " << int(settings.host) << " colour " << int(settings.colour) << " group "
                << p.group << " ready " << bool(settings.session_flags & ready) << '\n';
        };
        report(host_seat);
        for (uint8_t slot = 0; slot < seat_limit; ++slot)
            if (slot != host_seat && game.players[slot].occupied)
                report(slot);
        out.flush();
        return true;
    }
};

LanRoom::LanRoom(
    bool hosting, std::ostream& output, const oa::ui::game_switch::GameServices& services
)
    : room(std::make_unique<Room>(hosting, output, services)) {
}

LanRoom::~LanRoom() = default;

void LanRoom::show_frames() {
    room->frames_shown = true;
}

void LanRoom::leave() {
    room->leave();
}

void LanRoom::set_loadout(
    const oa::data::mod_profile::ModProfile* profile,
    std::span<const oa::data::mutators::ResolvedMutator> mutators,
    const std::filesystem::path& folder,
    std::function<bool()> files_differ
) {
    room->files_differ = std::move(files_differ);
    room->profile = profile;
    room->own_mutators.assign(mutators.begin(), mutators.end());
    room->mutators_folder = folder;
    room->wild_seat_due = true;
    (void)room->keep_wild_seat();
}

void LanRoom::offer_packages(
    std::function<std::optional<wire::PresenceMapPack>(std::string_view)> pack,
    std::function<bool(const wire::PresenceMapPack&)> has_release,
    bool awaits_mutators
) {
    room->installed_pack = std::move(pack);
    room->has_release = std::move(has_release);
    room->awaits_mutators = awaits_mutators;
}

const wire::PresenceRecord* LanRoom::host_loadout() const {
    const auto& host = room->peer_room[room->host_seat];
    return !room->hosting && host ? &*host : nullptr;
}

bool LanRoom::missing_mutators() const {
    return room->lacking;
}

bool LanRoom::missing_pack() const {
    return room->missing_pack();
}

bool LanRoom::recheck_loadout() {
    const auto* host = host_loadout();
    return !host || room->take_host_agreement(*host);
}

std::pair<std::string, std::string> LanRoom::waiting_for_mutators() const {
    if (room->hosting)
        for (uint8_t slot = Room::remote; slot < seat_limit; ++slot) {
            const auto& guest = room->peer_room[slot];
            if (!guest || !room->other_person(slot) || !guest->mutators || guest->mutators->built ||
                guest->mutators->index >= room->own_mutators.size())
                continue;
            const auto& manifest = room->own_mutators[guest->mutators->index].manifest;
            return {player_name(slot), manifest.name.empty() ? manifest.id : manifest.name};
        }
    return {};
}

std::string LanRoom::resend_loadout() {
    auto& r = *room;
    return !r.await_agreements() || r.send_host_agreements() ? std::string{}
                                                             : "The mutators could not be sent.";
}

std::span<const oa::data::mutators::ResolvedMutator> LanRoom::match_mutators() const {
    // A guest plays the host's list, never its own: none with the original game.
    return room->hosting ? std::span<const oa::data::mutators::ResolvedMutator>(room->own_mutators)
                         : std::span<const oa::data::mutators::ResolvedMutator>(room->played);
}

LanStage LanRoom::stage() const {
    return room->stage;
}

const KingdomsGame& LanRoom::game() const {
    return room->game;
}

const KingdomsPlayerInfo& LanRoom::host_info() const {
    return room->info[room->host_seat];
}

const KingdomsPlayerInfo& LanRoom::info(uint8_t seat) const {
    return room->info[seat];
}

const ui::frontend::messages::ListedGame* LanRoom::selection() const {
    return stage() == LanStage::listed ? &room->listed[room->chosen] : nullptr;
}

std::span<const ui::frontend::messages::ListedGame> LanRoom::games() const {
    return std::span(room->listed).first(room->listed_count);
}

bool LanRoom::select_game(const ui::frontend::messages::ListedGame& game) {
    if (stage() != LanStage::listed)
        return false;
    for (std::size_t i = 0; i < room->listed_count; ++i) {
        if (std::memcmp(&game.instance, &room->listed[i].instance, sizeof game.instance) == 0) {
            // Ask the host while the search screen can still report a failed
            // join and refresh its list. The room may have started since Update.
            session::Guid instance{};
            std::memcpy(instance.bytes, &game.instance, sizeof instance);
            if (!session::session_join_game(&room->connection, instance))
                return false;
            if (room->socket.engine.desc.flags & wire::session_flag_join_disabled) {
                session::session_quit_game(&room->connection);
                return false;
            }
            room->chosen = i;
            return true;
        }
    }
    return false;
}

bool LanRoom::addresses(const std::string& local, const std::string& target) {
    auto config = room->config;
    if (room->connected)
        return false;
    if (local.empty())
        std::fill_n(config.bind_ip, std::size(config.bind_ip), 0);
    else if (!sock::resolve_ipv4(local.c_str(), config.bind_ip) || !config.bind_ip[0])
        return false;
    if (!room->hosting) {
        if (target.empty())
            std::ranges::copy(sock::local_networks_ip, config.enum_target);
        else if (!sock::resolve_ipv4(target.c_str(), config.enum_target))
            return false;
    }
    room->config = config;
    return true;
}

bool LanRoom::advertise(const std::string& address) {
    auto config = room->config;
    if (room->connected)
        return false;
    if (address.empty())
        std::fill_n(config.advertised_ip, std::size(config.advertised_ip), 0);
    else if (!sock::resolve_ipv4(address.c_str(), config.advertised_ip) || !config.advertised_ip[0])
        return false;
    room->config = config;
    return true;
}

std::string LanRoom::search(bool wait) {
    if (room->hosting || stage() > LanStage::listed)
        return "A game is already open.";
    if (!room->connected && !room->open())
        return "Could not open the network connection.";
    if (wait)
        room->asked.reset();
    else {
        const auto now = sock::host_now_ms(&room->socket);
        if (!room->asked || now - *room->asked >= Room::request_interval_ms) {
            if (!session::session_request_games(&room->connection))
                return "Could not search for Kingdoms games.";
            room->asked = now;
        }
    }
    bool changed = false;
    if (!room->discover(wait, changed))
        return "Could not search for Kingdoms games.";
    return {};
}

bool LanRoom::poll_search() {
    if (!room->asked || stage() > LanStage::listed)
        return false;
    bool changed = false;
    if (!room->discover(false, changed) ||
        sock::host_now_ms(&room->socket) - *room->asked >= room->connection.enum_timeout_ms) {
        room->asked.reset();
        return changed || games().empty();
    }
    return changed;
}

bool LanRoom::name(std::string_view player, std::string_view game) {
    auto& r = *room;
    if (r.connected || stage() != LanStage::idle || !name_player(player))
        return false;
    if (!game.empty()) {
        r.game_title = game;
        r.game_named = true;
    }
    return true;
}

bool LanRoom::name_player(std::string_view player) {
    auto& r = *room;
    if (stage() > LanStage::listed || player.size() > identity::player_name_limit) {
        if (stage() == LanStage::listed &&
            r.socket.engine.state == wire::dplay::EngineState::open_client)
            session::session_quit_game(&r.connection);
        return false;
    }
    if (!player.empty())
        r.player_name = player;
    return true;
}

/// The players' machines name a room's map in lower case.
static std::string room_map_name(std::string_view name) {
    std::string lower(name);
    std::ranges::transform(lower, lower.begin(), [](char letter) {
        return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
    });
    return lower;
}

bool LanRoom::battle_map(std::string_view name) {
    auto& r = *room;
    if (r.connected || stage() != LanStage::idle)
        return false;
    if (name.empty() || name.size() >= sizeof r.info[Room::local].map_name)
        return false;
    r.battle_map_name = room_map_name(name);
    r.map_named = true;
    if (r.hosting) {
        auto& current = r.info[Room::local].map_name;
        std::memset(current, 0, sizeof current);
        std::ranges::copy(r.battle_map_name, current);
    }
    return true;
}

bool LanRoom::password(std::string_view text) {
    auto& r = *room;
    if (!r.hosting || r.connected || stage() != LanStage::idle)
        return false;
    if (text.size() > ui::multiplayer::host_text_limit)
        return false;
    ui::multiplayer::apply_game_password(r.info[Room::local], text);
    return true;
}

void LanRoom::draw_god(const AssetStore& store, uint32_t random_state) {
    auto& r = *room;
    if (!r.hosting || r.connected || stage() != LanStage::idle)
        return;
    // Without a file, or with one that cannot be read, the built-in chance and times stand.
    data::defs_misc::GodSchedule schedule;
    if (const auto file = store.read_if_present("gamedata/gods.tdf"); file && !file->bytes.empty())
        (void)data::defs_misc::read_god_schedule(
            {reinterpret_cast<const char*>(file->bytes.data()), file->bytes.size()}, &schedule
        );
    const std::array draws{
        oa::base::rand15::rand15_step(&random_state), oa::base::rand15::rand15_step(&random_state)
    };
    int16_t second = 0;
    if (data::defs_misc::god_appearance_second(schedule, draws, nullptr, &second))
        r.info[Room::local].copied_word = static_cast<uint16_t>(second);
}

bool LanRoom::launch_rules(const ui::frontend::FrontendMissionSetup& setup) {
    auto& r = *room;
    if (r.connected || stage() != LanStage::idle)
        return false;
    r.launched = true;
    auto& own = r.info[Room::local];
    // The seat's own kingdom and team, each named from 1; the last team is none.
    if (setup.kingdom >= 1 && setup.kingdom <= 4)
        own.side = static_cast<uint8_t>(setup.kingdom - 1);
    if (setup.team >= 1 && setup.team <= ui::multiplayer::no_team + 1)
        sim::core::phases::info_alliance_mark(own).mark = static_cast<uint8_t>(setup.team - 1);
    // Only the host's own block says whether the battle allows Creon.
    own.flags_hi = static_cast<uint8_t>(
        r.hosting && setup.race_cr == 0 ? own.flags_hi | creon_allowed
                                        : own.flags_hi & ~creon_allowed
    );
    if (!r.hosting)
        return true;
    // Each rule is named 1 or 2, and any other value keeps the room's own.
    const auto rule = [&own](uint8_t flag, int32_t value, int32_t on) {
        if (value == 1 || value == 2)
            own.flags = static_cast<uint8_t>(value == on ? own.flags | flag : own.flags & ~flag);
    };
    rule(OA_KINGDOMS_INFO_MAPPING, setup.map_revealed, 1);
    rule(OA_KINGDOMS_INFO_LINE_OF_SIGHT, setup.line_of_sight, 2);
    rule(OA_KINGDOMS_INFO_MONARCH_DEATH, setup.on_death, 1);
    rule(OA_KINGDOMS_INFO_RANDOM_START, setup.location, 2);
    rule(OA_KINGDOMS_INFO_RULE_BIT, setup.cheats, 2);
    rule(OA_KINGDOMS_INFO_LOW_OPTION, setup.watching, 2);
    rule(OA_KINGDOMS_INFO_NO_MAP_SCRIPT, setup.marked, 1);
    // This one is off unless the launch turns it on.
    rule(OA_KINGDOMS_INFO_HIGH_OPTION, setup.carried_after_location == 2 ? 2 : 1, 2);
    own.flags_hi = static_cast<uint8_t>(
        setup.game_kind != 0 ? own.flags_hi | OA_KINGDOMS_INFO_HI_CRUSADES
                             : own.flags_hi & ~OA_KINGDOMS_INFO_HI_CRUSADES
    );
    // The room starts at the profile's own number, which a launch that names none keeps.
    if (setup.max_units >= 1)
        own.unit_modulus_low = static_cast<uint16_t>(
            ui::frontend::room_units(setup.max_units, r.unit_ceiling(), r.unit_floor())
        );
    else if (!profile_unit_limits(r.unit_profile))
        own.unit_modulus_low = host_units;
    return true;
}

bool LanRoom::options_locked() const {
    return live_settings().lock_options != 0;
}

bool LanRoom::side_refused(uint8_t side) const {
    if (!room->launched)
        return false;
    const auto& setup = live_settings();
    if (side == creon_side)
        return setup.race_cr != 0;
    const std::array races{setup.race_ar, setup.race_ta, setup.race_ve, setup.race_zh};
    return side < races.size() && races[side] != 0;
}

std::size_t next_side(
    std::span<const std::pair<uint8_t, std::string>> playable, std::size_t at, const LanRoom* room
) {
    for (std::size_t step = 1; step < playable.size(); ++step) {
        const auto next = (at + step) % playable.size();
        if (room == nullptr || !room->side_refused(playable[next].first))
            return next;
    }
    return at;
}

bool LanRoom::may_choose_map() const {
    return info(game().local_seat).host != 0 && !options_locked();
}

void LanRoom::listen() {
    room->recorder = std::make_unique<oa::kingdoms::session::recorder::Recorder>();
}

bool LanRoom::listening() const {
    return room->recorder != nullptr;
}

std::string LanRoom::open_recording(
    const std::filesystem::path& file, std::string_view mod, std::string_view engine
) {
    auto& r = *room;
    if (!r.recorder)
        return "The battle room was not kept.";
    const auto& host = host_info();
    const std::string_view map(host.map_name, strnlen(host.map_name, sizeof host.map_name));
    std::vector<oa::kingdoms::session::recording::NamedPlayer> players;
    for (const auto& seat : std::span(r.game.players).first(seat_limit))
        if (seat.occupied)
            players.push_back(
                {seat.directplay_id, {seat.name, strnlen(seat.name, sizeof seat.name)}}
            );
    auto problem = r.recorder->open(
        {.started_ms = {},
         .map = std::string(map),
         .game = {},
         .player = r.player_name,
         .mod = std::string(mod),
         .engine = std::string(engine)},
        players,
        file
    );
    if (!problem.empty()) {
        r.recorder.reset();
        return problem;
    }
    return {};
}

void LanRoom::record_input(const oa::kingdoms::session::recorder::Input& input) {
    if (room->recorder)
        room->recorder->input(room->game.sim_tick, input);
}

void LanRoom::note_recording(std::string line) {
    room->recording_note = std::move(line);
}

std::string LanRoom::take_recording_note() {
    return std::exchange(room->recording_note, {});
}

std::string LanRoom::recording_problem() const {
    return room->recorder ? room->recorder->problem() : room->recording_problem;
}

const std::filesystem::path& LanRoom::kept_recording() const {
    return room->kept_recording;
}

void LanRoom::bind_map_scripts(std::function<bool(std::string_view)> has_script) {
    room->has_script = std::move(has_script);
}

bool LanRoom::guest_cannot_play_pack() const {
    const auto& r = *room;
    if (!r.hosting || !oa::data::map_pack::split_pack_map_name(r.info[Room::local].map_name))
        return false;
    for (uint8_t slot = Room::remote; slot < seat_limit; ++slot)
        if (r.other_person(slot) && !r.engine_seat[slot])
            return true;
    return false;
}

void LanRoom::set_maps(std::span<const std::string> maps) {
    room->maps = maps;
    room->check_pack();
    // The next poll tells the others. The Library may have changed the map's pack.
    if (room->hosting && room->installed_pack &&
        oa::data::map_pack::split_pack_map_name(room->info[Room::local].map_name) &&
        room->await_agreements())
        room->repacked = true;
    if (room->unready_without_packages())
        room->recoloured = true;
}

std::string LanRoom::connect(std::span<const std::string> maps) {
    set_maps(maps);
    if (room->hosting) {
        // A launch can ask for a script the map does not have.
        if (!room->has_script || !room->has_script(room->info[Room::local].map_name))
            room->script_follows_map();
        if (!room->open() || !room->advertise())
            return "Could not advertise the Kingdoms game.";
    } else if (room->socket.engine.state != wire::dplay::EngineState::open_client) {
        const auto* row = selection();
        if (!row || !select_game(*row))
            return "Could not join the Kingdoms game.";
    }
    if (!room->add_local())
        return "Could not register the local player.";
    return {};
}

std::string LanRoom::poll(bool interactive) {
    if (stage() < LanStage::waiting || stage() >= LanStage::starting)
        return {};
    const bool awaiting_player = (room->hosting && stage() == LanStage::waiting) ||
                                 stage() == LanStage::seated || stage() == LanStage::ready;
    if (interactive && awaiting_player)
        room->began = sock::host_now_ms(&room->socket);
    else if (!room->leave_silent_behind() && room->expired())
        return "Timed out waiting for the other Kingdoms player.";
    if (!room->advance())
        return room->problem.empty() ? "The players could not agree on the Kingdoms battle room."
                                     : room->problem;
    if (!room->carry_out_rejection())
        return "Could not tell the players who was put out of the room.";
    if (stage() >= LanStage::seated && stage() < LanStage::starting)
        room->ping_room();
    return {};
}

std::string LanRoom::choose_map(std::string_view name) {
    auto& r = *room;
    auto& current = r.info[r.local].map_name;
    if (!r.hosting || !r.rows_open())
        return "Only the host can select the map before play.";
    if (name.empty() || name.size() >= sizeof current || !r.installed(name))
        return "The selected map is not available in this room.";
    if (same_name(name, current))
        return {};
    std::memset(current, 0, sizeof current);
    std::ranges::copy(room_map_name(name), current);
    r.script_follows_map();
    if (r.stage == LanStage::ready)
        r.stage = LanStage::seated;
    r.began = sock::host_now_ms(&r.socket);
    if (!r.advertise_map() || !r.publish() ||
        (r.installed_pack && oa::data::map_pack::split_pack_map_name(current) &&
         !r.send_host_agreements()))
        return "Could not send the selected map.";
    return {};
}

std::string LanRoom::choose_side(uint8_t side, uint8_t seat) {
    if (!room->own_seat(seat) || !room->rows_open())
        return {};
    room->info[seat].side = side;
    room->unready();
    if (!room->publish())
        return "Could not send the selected side.";
    return {};
}

std::string LanRoom::choose_colour(uint8_t seat) {
    auto& r = *room;
    if (!r.own_seat(seat) || !r.rows_open())
        return {};
    const auto next = r.info[seat].colour + 1;
    lobby::net_resolve_player_colour(r.owners, r.match, r.delivery, r.game.players[seat], next);
    const bool sent = r.unready() ? r.publish() : stage() == LanStage::waiting || r.flush();
    if (!sent)
        return "Could not send the selected colour.";
    return {};
}

bool LanRoom::may_choose_rules() const {
    return may_choose_map();
}

bool LanRoom::may_choose_units() const {
    return may_choose_rules() && !room->launched;
}

int32_t LanRoom::unit_ceiling() const {
    return room->unit_ceiling();
}

int32_t LanRoom::unit_floor() const {
    return room->unit_floor();
}

void LanRoom::limit_units(const oa::data::mod_profile::ModProfile* profile) {
    auto& r = *room;
    r.unit_profile = profile;
    if (const auto* set = profile_unit_limits(profile); set && r.hosting)
        r.info[Room::local].unit_modulus_low = static_cast<uint16_t>(
            ui::frontend::room_units(set->default_limit, r.unit_ceiling(), r.unit_floor())
        );
}

std::string LanRoom::choose_units(int32_t units) {
    auto& r = *room;
    if (!may_choose_units() || !r.rows_open())
        return "Only the host can set the unit limit before play.";
    r.info[r.local].unit_modulus_low =
        static_cast<uint16_t>(ui::frontend::room_units(units, r.unit_ceiling(), r.unit_floor()));
    if (!r.publish())
        return "Could not send the unit limit.";
    return {};
}

std::string LanRoom::choose_rule(std::string_view name, bool ticked) {
    auto& r = *room;
    auto& own = r.info[r.local];
    auto rules = host_settings(own);
    if (!may_choose_rules() || !r.rows_open())
        return "Only the host can change the settings before play.";
    // A map's script sets these itself, and their boxes are out of use beside it.
    constexpr std::array<std::string_view, 4> scripted_rules{
        "MonarchDeath", "StartLocations", "Mapping", "LineOfSight"
    };
    const auto named = [name](std::string_view rule) { return same_name(rule, name); };
    if (r.scripted() && std::ranges::any_of(scripted_rules, named))
        return {};
    // Only a map with a script lets its box be ticked.
    if (named("MapScript") && ticked && !(r.has_script && r.has_script(own.map_name)))
        return {};
    if (!ui::screens_skirmish::change_rule(rules, name, ticked))
        return "The room has no such setting.";
    store_settings(own, rules);
    if (!r.publish())
        return "Could not send the changed setting.";
    return {};
}

std::string LanRoom::choose_team(uint8_t team, uint8_t seat) {
    if (team > ui::multiplayer::no_team)
        return "Invalid team selection.";
    if (!room->own_seat(seat) || !room->rows_open())
        return {};
    sim::core::phases::info_alliance_mark(room->info[seat]).mark = team;
    room->unready();
    if (!room->publish())
        return "Could not send the selected team.";
    return {};
}

uint8_t LanRoom::seat_team(uint8_t seat) const {
    if (seat >= std::size(room->info))
        return ui::multiplayer::no_team;
    return sim::core::phases::info_alliance_mark(room->info[seat]).mark;
}

bool LanRoom::own_seat(uint8_t seat) const {
    return room->own_seat(seat);
}

void LanRoom::publish_brain(uint8_t seat, wire::PresenceBrain brain) {
    auto& r = *room;
    if (!computer(seat) || !own_seat(seat) || r.stage < LanStage::seated ||
        r.stage >= LanStage::starting)
        return;
    brain.player = r.game.players[seat].directplay_id;
    auto& sent = r.brain_sent[seat];
    if (r.brain_labels[seat] != brain) {
        r.brain_labels[seat] = brain;
        sent.fill(false);
    }
    for (uint8_t peer = Room::remote; peer < seat_limit; ++peer) {
        if (sent[peer] || !r.other_person(peer) || !r.engine_seat[peer])
            continue;
        // One seat per record so even the longest names fit. A computer
        // without a brain has no level in Kingdoms: its field ends in zero.
        uint8_t bytes[wire::presence_record_max_bytes], value[wire::presence_record_max_bytes];
        std::size_t size{}, written{}, count{};
        if (wire::encode_presence({}, bytes, sizeof bytes, &size) != wire::WireError::ok)
            return;
        auto tag = wire::PresenceTag::computer_brains;
        if (brain.id.empty()) {
            tag = wire::PresenceTag::computers;
            base::bytes::store_le32(value, brain.player);
            value[sizeof brain.player] = 0;
            written = sizeof brain.player + 1;
        } else if (
            wire::encode_presence_brains({&brain, 1}, value, sizeof value, &written, &count) !=
            wire::WireError::ok
        ) {
            return;
        }
        if (wire::append_presence_field(bytes, size, sizeof bytes, tag, {value, written}, &size) !=
            wire::WireError::ok)
            return;
        // Leave all other channels, including broadcasts, untouched.
        auto& channel = r.directed[peer];
        wire::send_channel_flush(&channel, r.send_time, true, {&r, Room::emit});
        sent[peer] = r.queue(r.local_id, r.game.players[peer].directplay_id, {bytes, size}) != 0;
        wire::send_channel_flush(&channel, r.send_time, true, {&r, Room::emit});
    }
}

void LanRoom::name_computers(std::string format) {
    room->computer_name_format = std::move(format);
}

void LanRoom::show_views(bool on) {
    room->reads_views = on;
}

void LanRoom::send_view_message(uint8_t kind, std::span<const uint8_t> bytes, uint8_t seat) {
    room->send_view(kind, bytes, seat);
}

void LanRoom::Room::send_view(uint8_t kind, std::span<const uint8_t> bytes, uint8_t seat) {
    auto& r = *this;
    if (!r.reads_views || !r.other_person(seat) || !r.engine_seat[seat] ||
        !r.peer_reads_views[seat])
        return;
    std::vector<uint8_t> value{kind};
    value.insert(value.end(), bytes.begin(), bytes.end());
    uint8_t record[wire::presence_record_max_bytes];
    std::size_t size{};
    if (wire::encode_presence({}, record, sizeof record, &size) != wire::WireError::ok ||
        wire::append_presence_field(
            record, size, sizeof record, wire::PresenceTag::view_message, value, &size
        ) != wire::WireError::ok)
        return;
    // The record travels alone in its frame, as every presence record does.
    auto& channel = r.directed[seat];
    wire::send_channel_flush(&channel, r.send_time, true, {&r, Room::emit});
    (void)r.queue(r.local_id, r.game.players[seat].directplay_id, {record, size});
    wire::send_channel_flush(&channel, r.send_time, true, {&r, Room::emit});
}

void LanRoom::Room::send_vote(uint8_t asks, const votes::Vote& vote) {
    std::array<uint8_t, vote_message_bytes> bytes{asks};
    oa::netgame::store_u32(bytes.data() + 1, vote.target_id);
    bytes.back() = vote.flag;
    for (uint8_t seat = 0; seat < seat_limit; ++seat)
        if (other_person(seat))
            send_view(view_kind::vote, bytes, seat);
}

void LanRoom::vote_on_removals(uint32_t asked_seconds, uint32_t silent_seconds) {
    room->vote_seconds = asked_seconds;
    room->silent_vote_seconds = silent_seconds;
}

bool LanRoom::votes_on_removals() const {
    return room->vote_seconds != 0;
}

bool LanRoom::propose_removal(uint8_t seat) {
    auto& r = *room;
    if (r.vote_seconds == 0 || r.stage != LanStage::placed || !r.other_person(seat))
        return false;
    auto* vote = r.open_vote(r.game.players[seat].directplay_id, oa::netgame::vote_flag_manual);
    if (!vote)
        return false;
    votes::vote_cast(*vote, r.local, true);
    r.send_vote(oa::netgame::vote_op_propose, *vote);
    r.show_vote(*vote);
    return true;
}

bool LanRoom::cast_vote(bool yes) {
    auto& r = *room;
    votes::Vote* first = nullptr;
    for (auto& vote : r.vote_board.votes)
        if (vote.target_id != 0 &&
            (!first || static_cast<int32_t>(vote.deadline - first->deadline) < 0))
            first = &vote;
    if (!first)
        return false;
    votes::vote_cast(*first, r.local, yes);
    r.send_vote(yes ? oa::netgame::vote_op_yes : oa::netgame::vote_op_no, *first);
    r.show_vote(*first);
    return true;
}

std::vector<LanRoom::ViewMessage> LanRoom::take_view_messages() {
    return std::exchange(room->view_messages, {});
}

const wire::PresenceBrain* LanRoom::remote_brain(uint8_t seat) const {
    if (!room->other_player(seat) || !room->remote_computer[seat] || !room->brain_labels[seat])
        return nullptr;
    return &*room->brain_labels[seat];
}

bool LanRoom::computer(uint8_t seat) const {
    return seat < seat_limit &&
           (room->remote_computer[seat] || (seat != room->local && room->own_seat(seat)));
}

bool LanRoom::watching(uint8_t seat) const {
    return seat < seat_limit && room->game.players[seat].occupied &&
           (room->info[seat].flags_hi & OA_KINGDOMS_INFO_HI_OPEN);
}

BaseOffer LanRoom::base_offer() const {
    return room->base_offer;
}

uint32_t LanRoom::silent_ms(uint8_t seat) const {
    return seat < seat_limit && room->other_person(seat)
               ? static_cast<uint32_t>(sock::host_now_ms(&room->socket) - room->heard[seat])
               : 0;
}

int32_t LanRoom::round_trip(uint8_t seat) const {
    return room->game.players[room->measured_seat(seat)].clock_delta;
}

bool LanRoom::closed(uint8_t seat) const {
    return seat < seat_limit && room->closed[seat];
}

bool LanRoom::installed(std::string_view name) const {
    return room->installed(name);
}

bool LanRoom::may_start() const {
    if (!room->hosting || stage() != LanStage::ready || !installed(host_info().map_name))
        return false;
    if (room->launched)
        for (uint8_t slot = Room::remote; slot < seat_limit; ++slot)
            if (room->other_person(slot) && room->differing_files[slot])
                return false;
    const lobby::RosterHooks hooks{.context = room.get(), .info_for = Room::info_for};
    return lobby::net_count_battle_players(room->game, hooks) >= 2;
}

bool LanRoom::may_reject(uint8_t seat) const {
    return room->hosting && !options_locked() && room->other_player(seat);
}

std::string LanRoom::reject_player(uint32_t id) {
    auto& r = *room;
    if (!may_reject(r.seat_of(id)))
        return {};
    r.rejecting = id;
    if (!r.carry_out_rejection())
        return "Could not tell the players who was put out of the room.";
    return {};
}

RowClick LanRoom::click_name(uint8_t seat, ui::screens_skirmish::ComputerNames& names) {
    using ui::screens_skirmish::NameClick;
    auto& r = *room;
    if (seat >= seat_limit || !r.rows_open())
        return RowClick::none;
    if (seat == r.local) {
        if (options_locked() || !(r.info[r.host_seat].flags & OA_KINGDOMS_INFO_LOW_OPTION))
            return RowClick::none;
        auto& own = r.info[seat];
        own.flags_hi ^= OA_KINGDOMS_INFO_HI_OPEN;
        sim::core::phases::info_alliance_mark(own).mark = ui::multiplayer::no_team;
        r.unready();
        return r.publish() ? RowClick::changed : RowClick::failed;
    }
    if (r.closed[seat])
        return r.close_seat(seat, false) ? RowClick::changed : RowClick::failed;
    switch (ui::screens_skirmish::click_name(r.game.players[seat])) {
    case NameClick::none:
        return may_reject(seat) ? RowClick::ask : RowClick::none;
    case NameClick::clear:
        // The other players hear that it leaves, and the drop frees its seat.
        if (stage() == LanStage::waiting)
            r.unseat_computer(seat);
        else
            records::net_send_reject(r.match, r.game.players[seat].directplay_id, left_the_game);
        // The host's click takes the place away with the player, and the next one gives it back.
        if (r.hosting && !r.close_seat(seat, true))
            return RowClick::failed;
        break;
    case NameClick::seat: {
        // Without a place left the host's click closes the row, which then reads Blocked. A guest
        // sees a row the host closed as empty, and a click there does nothing.
        if (!r.has_place()) {
            if (!r.hosting)
                return RowClick::none;
            return r.close_seat(seat, true) ? RowClick::changed : RowClick::failed;
        }
        const auto taken = [&](const char* name) {
            return std::ranges::any_of(r.game.players, [&](const auto& player) {
                return player.occupied && !std::strcmp(player.name, name);
            });
        };
        const char* name = names.next();
        // Two machines can come to the same name. The next one is as good.
        for (int tries = 0; name && taken(name) && tries < OA_KINGDOMS_PLAYER_COUNT; ++tries)
            name = names.next();
        std::string given = name && name[0]
                                ? std::string(name).substr(0, session::player_name_bytes - 1)
                                : "AI:" + r.player_name;
        if (!r.computer_name_format.empty())
            given = ui::screens_skirmish::formatted_computer_name(
                r.computer_name_format, r.player_name.c_str(), seat
            );
        if (!r.add_computer(seat, given))
            return RowClick::full;
        brain_choices[seat] = {};
        r.out << "Kingdoms computer " << r.game.players[seat].name << " id "
              << r.game.players[seat].directplay_id << " seated\n";
        break;
    }
    }
    return r.reopen() ? RowClick::changed : RowClick::failed;
}

bool LanRoom::takes_ready() const {
    const auto& r = *room;
    return !r.hosting && r.stage >= LanStage::opening && r.stage < LanStage::starting &&
           r.setup_from[r.host_seat] && !(r.info[r.host_seat].session_flags & start_requested);
}

std::string LanRoom::toggle_guest_ready() {
    if (!takes_ready())
        return "Only the seated guest can change readiness.";
    auto& own = room->info[room->guest_seat];
    if (room->launched && room->files_differ && !(own.session_flags & ready)) {
        const bool differ = room->files_differ();
        if (differ != room->differing_files[Room::local]) {
            room->note_files(Room::local, differ);
            if (room->engine_seat[room->host_seat] &&
                !room->send_agreement(
                    room->identity_record(), room->game.players[room->host_seat].directplay_id
                ))
                return "Could not send the guest's game file check.";
        }
        if (differ && !room->engine_seat[room->host_seat])
            return {};
    }
    if (room->lacking || room->missing_pack())
        return {};
    lobby::net_toggle_seat_ready(own);
    // The computer players of a machine are ready when its player is.
    room->set_own_ready(own.session_flags & ready);
    records::net_send_player_setup(room->match);
    if (!room->flush())
        return "Could not send the guest's settings.";
    // A room that is still settling confirms the mark itself once everybody is seated.
    if (stage() == LanStage::ready)
        room->stage = LanStage::seated;
    else if (stage() == LanStage::seated && room->settled() && !room->confirm())
        return "Could not confirm the guest's settings.";
    return {};
}

uint32_t LanRoom::send_directed(
    uint32_t from, uint32_t to, std::span<const uint8_t> bytes, records::Delivery mode
) {
    return room->deliver(from, to, bytes, mode);
}

std::string LanRoom::send_chat(std::string_view text) {
    auto& r = *room;
    if (text.empty())
        return "There is no chat line to send.";
    if (r.hosting)
        r.base_offer.hear_host(text);
    bool sent = false;
    for (uint8_t slot = Room::remote; slot < seat_limit; ++slot) {
        if (!r.other_person(slot))
            continue;
        const auto& seat = r.game.players[slot];
        // The shared record buffer also carries received records. Clear it so
        // the bytes after the line's terminator are zero, not a past record's.
        std::fill(r.packet.begin(), r.packet.end(), uint8_t{0});
        records::net_send_chat(r.match, seat, text);
        sent = true;
    }
    if (!sent)
        return "There is no other player in the battle room.";
    if (!r.flush())
        return "Could not send the chat line.";
    return {};
}

std::span<const LanChatLine> LanRoom::chat_lines() const {
    return room->chat_lines;
}

bool LanRoom::take_chat(uint32_t& seat, std::string& text) {
    auto& r = *room;
    if (r.chat_taken >= r.chat_lines.size())
        return false;
    const auto& line = r.chat_lines[r.chat_taken++];
    seat = line.seat;
    text = line.text;
    return true;
}

std::string LanRoom::player_name(uint32_t seat) const {
    if (seat >= std::size(room->game.players))
        return {};
    const auto& player = room->game.players[seat];
    return {player.name, std::find(std::begin(player.name), std::end(player.name), '\0')};
}

void LanRoom::read_drop_rule(const platform::Options& options) {
    constexpr const char* section = "GameOptions";
    constexpr uint32_t shortest = 30, longest = 150;
    const auto usual = static_cast<uint32_t>(skirmish_settings().multi_timeout_secs);
    room->drop_timeout_secs = static_cast<int32_t>(
        options.clamped_dword(section, "MultiTimeOutSecs", shortest, longest, usual)
    );
    room->drop_allowed = options.flag(section, "CanDropPlayer", true);
}

/// Reads the host's settings and the side selected by each player.
KingdomsMatchSettings LanRoom::settings() const {
    auto rules = host_settings(host_info());
    rules.multi_timeout_secs = room->drop_timeout_secs;
    rules.can_drop_player = room->drop_allowed;
    rules.side = info(0).side;
    rules.enemy_side = info(1).side;
    return rules;
}

void store_settings(KingdomsPlayerInfo& host, const KingdomsMatchSettings& rules) {
    const auto mark = [](uint8_t& flags, uint8_t flag, bool on) {
        flags = static_cast<uint8_t>(on ? flags | flag : flags & ~flag);
    };
    mark(host.flags, OA_KINGDOMS_INFO_MAPPING, rules.mapping_on != 0);
    mark(host.flags, OA_KINGDOMS_INFO_LINE_OF_SIGHT, rules.los_on != 0);
    mark(host.flags, OA_KINGDOMS_INFO_MONARCH_DEATH, rules.monarch_death != 0);
    mark(host.flags, OA_KINGDOMS_INFO_RULE_BIT, rules.allow_cheating != 0);
    mark(host.flags, OA_KINGDOMS_INFO_RANDOM_START, rules.random_start_locations != 0);
    mark(host.flags, OA_KINGDOMS_INFO_NO_MAP_SCRIPT, rules.disable_map_script != 0);
    mark(host.flags, OA_KINGDOMS_INFO_LOW_OPTION, rules.option_low != 0);
    mark(host.flags, OA_KINGDOMS_INFO_HIGH_OPTION, rules.option_high != 0);
    mark(host.flags_hi, OA_KINGDOMS_INFO_HI_CRUSADES, rules.crusades_balance != 0);
}

KingdomsMatchSettings host_settings(const KingdomsPlayerInfo& host) {
    auto rules = skirmish_settings();
    rules.unit_modulus = host.unit_modulus_low;
    rules.mapping_on = (host.flags & OA_KINGDOMS_INFO_MAPPING) != 0;
    rules.los_on = (host.flags & OA_KINGDOMS_INFO_LINE_OF_SIGHT) != 0;
    rules.monarch_death = (host.flags & OA_KINGDOMS_INFO_MONARCH_DEATH) != 0;
    rules.allow_cheating = (host.flags & OA_KINGDOMS_INFO_RULE_BIT) != 0;
    rules.random_start_locations = (host.flags & OA_KINGDOMS_INFO_RANDOM_START) != 0;
    rules.crusades_balance = (host.flags_hi & OA_KINGDOMS_INFO_HI_CRUSADES) != 0;
    rules.disable_map_script = (host.flags & OA_KINGDOMS_INFO_NO_MAP_SCRIPT) != 0;
    rules.option_low = (host.flags & OA_KINGDOMS_INFO_LOW_OPTION) != 0;
    rules.option_high = (host.flags & OA_KINGDOMS_INFO_HIGH_OPTION) != 0;
    return rules;
}

netgame::records::Session& LanRoom::session() {
    return room->match;
}

MatchState& LanRoom::state() {
    return *room;
}

void LanRoom::start_score_clock() {
    constexpr int32_t first_wait = 60;
    room->score_clock.online = 1;
    room->score_clock.countdown = first_wait;
}

void LanRoom::step_score_clock() {
    room->step_score_clock();
}

bool LanRoom::take_scores_due() {
    return std::exchange(room->scores_due, false);
}

bool LanRoom::start_host() {
    if (!may_start())
        return false;
    if (room->launched && room->files_differ) {
        room->note_files(Room::local, room->files_differ());
        if (room->differing_files[Room::local])
            return false;
    }
    // Every player's battle takes the rules the host starts with.
    if (room->scripted())
        room->script_sets_rules();
    room->stage = LanStage::starting;
    return true;
}

std::string LanRoom::start_loading() {
    auto& r = *room;
    // A player who fetched the map has already entered.
    if (r.names_agreed)
        return {};
    if (stage() != LanStage::starting || (!r.selected.after_kingdom && !r.selected.mission_name[0]))
        return "The network mission is not selected.";
    auto& hooks = r.delivery.hooks;
    hooks.progress = [](void* context) {
        const auto& g = static_cast<Room*>(context)->game;
        const ui::hud::HudLoadStages stages{
            g.map_load_percent,
            g.terrain_load_percent,
            g.plot_load_percent,
            g.unit_load_percent,
            g.wreck_load_percent,
            g.path_setup_percent
        };
        return static_cast<uint8_t>(ui::hud::hud_load_progress(g, g.texture_percent, stages));
    };
    hooks.ready = [](void* context, oa_ref32 mission) -> uint8_t {
        const auto& state = *static_cast<Room*>(context);
        return mission && mission == state.game.mission ? state.selected.after_kingdom : 0;
    };
    // The percentages are still clear. The bound clock is already a step
    // behind, so this pass sends 0% before the start and entering settings.
    r.sample_load_clock();
    r.hear_everyone();
    // This machine's computer players start and enter with it.
    const auto each_own = [&r](auto change) {
        for (uint8_t slot = 0; slot < seat_limit; ++slot)
            if (r.own_seat(slot))
                r.info[slot].session_flags = change(slot, r.info[slot].session_flags);
    };
    each_own([&r](uint8_t slot, uint8_t flags) {
        return lobby::net_ready_session_flags(
            flags, static_cast<uint8_t>(r.game.player_count), r.hosting && slot == Room::local
        );
    });
    if (r.hosting)
        records::net_send_player_setup(r.match);
    each_own([](uint8_t, uint8_t flags) { return lobby::net_entering_session_flags(flags); });
    if (r.hosting) {
        r.connection.desc.flags |= wire::session_flag_join_disabled;
        if (r.connected && !r.advertise_map())
            return "Could not close the Kingdoms game to new players.";
    }
    records::net_send_player_setup(r.match);
    if (!r.flush())
        return "Could not send the mission settings.";
    const auto entered = [&r] {
        // A player without the map enters too, and asks the host for it then.
        for (uint8_t slot = Room::remote; slot < seat_limit; ++slot)
            if (r.other_player(slot) && !(r.info[slot].session_flags & entering))
                return false;
        return true;
    };
    while (!entered()) {
        // A guest who still settles the room asks for the group of the last player.
        r.sample_load_clock();
        if (!r.receive() || !r.flush() || !r.still_together())
            return "The other Kingdoms player did not start loading.";
    }
    r.stage = LanStage::catalogue;
    r.out << "Kingdoms loading " << r.selected.mission_name << " players " << r.game.player_count
          << '\n';
    return {};
}

const std::vector<std::string>& LanRoom::shared_units() const {
    return room->shared_units;
}

bool LanRoom::units_differ() const {
    return room->units_differ;
}

const char* LanRoom::waiting_name() const {
    return records::net_waiting_unit_name_player(room->names);
}

std::string LanRoom::exchange_names(
    const data::defs_units::UnitTable& units, const std::function<void()>& show
) {
    auto& r = *room;
    if (r.names_agreed)
        return {};
    if (stage() != LanStage::catalogue || units.units.size() <= 1)
        return "No unit catalogue for this mission.";
    const auto count = units.units.size() - 1;
    auto& exchange = r.names;
    for (size_t i = 0; i < r.setups.size(); ++i)
        r.setups[i] = std::bit_cast<KingdomsNetPlayerSetup>(r.info[i]);
    // Nobody waits for the names of a player who has already gone.
    for (uint8_t slot = 0; slot < seat_limit; ++slot)
        if (r.gone_loading[slot])
            r.setups[slot].role = {};
    for (size_t i = 0; i < r.keys.size(); ++i) {
        r.keys[i].resize(i == r.local ? count : std::max(count, records::most_unit_names));
        exchange.storage[i] = r.keys[i];
    }
    for (size_t i = 0; i < count; ++i) {
        const auto& name = units.units[i + 1].stem;
        auto& key = r.keys[r.local][i];
        if (name.empty() || name.size() >= sizeof(key.text))
            return "Invalid network unit name.";
        std::memcpy(key.text, name.c_str(), name.size() + 1);
    }
    // The loader has already filtered and sorted the directory. Expose its one-based slots.
    exchange.hooks.filter = [](void*, records::UnitNameList list) {
        list.slots.names_begin = 1;
        list.slots.names_end = list.slots.names_capacity =
            static_cast<uint32_t>(list.storage.size()) + 1;
    };
    r.match.hooks.names = [](void* context, std::span<const uint8_t> bytes, uint8_t seat) {
        auto& owner = *static_cast<Room*>(context);
        if (!records::net_accept_unit_name_list(owner.names, bytes, seat))
            owner.refuse_sender(owner.sender, "a list of unit names");
    };
    records::net_start_unit_names(exchange);
    // Every other player has acknowledged this machine's whole list.
    const auto acknowledged = [&r, &exchange] {
        for (uint8_t slot = Room::remote; slot < seat_limit; ++slot)
            if (r.other_person(slot) && !exchange.list.checksum_ack[slot])
                return false;
        return true;
    };
    // Every list comes from its first name on, so one that has reached a different name or more
    // names than this machine's is another list. A release that plays only with equal lists
    // leaves then.
    const auto differing = [&r, &exchange, count] {
        for (uint8_t slot = Room::remote; slot < seat_limit; ++slot) {
            const auto& slots = exchange.list.names[slot];
            const std::size_t got = slots.names_end - slots.names_begin;
            const std::span<const records::UnitName> own(r.keys[Room::local]);
            if (got > count ||
                (r.other_person(slot) && exchange.list.finished[slot] && got != count) ||
                !std::ranges::equal(
                    own.first(got),
                    std::span(r.keys[slot]).first(got),
                    [](const auto& a, const auto& b) { return std::strcmp(a.text, b.text) == 0; }
                ))
                return true;
        }
        return false;
    };
    const auto ended = [&differing](const char* reason) -> std::string {
        return differing() ? "The players selected different unit files." : reason;
    };
    const char* shown = nullptr;
    const auto show_waiting = [&] {
        const auto* name = waiting_name();
        if (show && std::exchange(shown, name) != name)
            show();
    };
    bool finished = false;
    while (!finished || !records::net_unit_names_ready(exchange)) {
        show_waiting();
        // A player who waits goes on telling the others that it is there.
        r.sample_load_clock();
        if (!finished && (exchange.list.zero < count || acknowledged())) {
            records::net_send_unit_name_list(exchange);
            finished = acknowledged();
        }
        r.serve_files();
        if (!r.flush() || !r.receive() || !r.flush())
            return ended("Failed to exchange the selected unit names.");
        if (!r.still_together())
            return ended("Timed out waiting for the peer's unit catalogue.");
    }
    show_waiting();
    std::vector<records::UnitName> shared(count);
    KingdomsUnitListSlot slots{};
    records::net_match_watcher_names(exchange, {shared, slots});
    shared.resize(slots.names_end - slots.names_begin);
    for (const auto& name : shared)
        r.shared_units.emplace_back(name.text);
    for (uint8_t slot = 0; slot < seat_limit; ++slot) {
        const auto& list = exchange.list.names[slot];
        if ((slot == r.local || (r.other_person(slot) && !r.gone_loading[slot])) &&
            list.names_end - list.names_begin != shared.size())
            r.units_differ = true;
    }
    r.out << "Kingdoms agreed units " << shared.size() << " checksum "
          << records::net_checksum_unit_names(exchange, r.local) << '\n';
    if (shared.size() < count)
        r.out << "Kingdoms leaves out units " << count - shared.size() << '\n';
    r.names_agreed = true;
    return {};
}

std::string LanRoom::fetch_map() {
    auto& r = *room;
    const auto path = r.map_path();
    if (!records::net_alloc_file_request_slot(r.files, path, r.game.players[r.host_seat]))
        return "Could not ask the host for the map.";
    r.out << "Kingdoms asked the host for " << path << '\n';
    while (records::net_any_file_slot_pending(r.files.slots)) {
        r.sample_load_clock();
        if (!r.flush() || !r.receive())
            return "The host did not send the map.";
        if (!r.still_together())
            return "Timed out waiting for the host's map.";
        r.game.start_percent = records::net_lowest_file_slot_progress(r.files.slots);
    }
    records::net_destroy_file_transfer_slots(r.files.slots);
    r.out << "Kingdoms received " << path << '\n';
    return {};
}

std::string LanRoom::exchange_units(
    const data::defs_units::UnitTable& units, const data::content_digest::Digests& content
) {
    if (auto error = exchange_names(units); !error.empty())
        return error;
    auto& r = *room;
    const auto engines = [&r] {
        std::vector<uint8_t> seats;
        for (uint8_t slot = Room::remote; slot < seat_limit; ++slot)
            if (r.other_player(slot) && r.engine_seat[slot])
                seats.push_back(slot);
        return seats;
    }();
    if (!engines.empty()) {
        // The battle's units are agreed. Two Open Annihilation machines also compare every
        // unit and weapon value they loaded and the script, model, feature
        // and menu files they play, mod and mutators applied. One record
        // carries each digest, in that order, and travels only between such
        // machines, as the unit digest did before: from each to every other.
        namespace digest = data::content_digest;
        const std::array<wire::PresenceDigest, 5> own{
            data::defs_units::table_digest(units),
            content.kinds[static_cast<std::size_t>(digest::Kind::scripts)],
            content.kinds[static_cast<std::size_t>(digest::Kind::models)],
            content.kinds[static_cast<std::size_t>(digest::Kind::features)],
            content.kinds[static_cast<std::size_t>(digest::Kind::menus)]
        };
        for (const auto slot : engines) {
            for (const auto& value : own) {
                wire::PresenceRecord record;
                record.sim_hash = value;
                if (!r.send_agreement(record, r.game.players[slot].directplay_id))
                    return "Could not send this machine's unit data.";
            }
        }
        const auto arrived = [&r, &engines] {
            return std::ranges::all_of(engines, [&r](uint8_t slot) {
                return r.gone_loading[slot] || r.peer_data_count[slot] == r.peer_data[slot].size();
            });
        };
        // A release that plays only with equal lists leaves here at the latest.
        const auto ended = [&r](const char* reason) {
            return r.units_differ ? "The players selected different unit files." : reason;
        };
        while (!arrived()) {
            r.sample_load_clock();
            r.serve_files();
            if (!r.flush() || !r.receive())
                return ended("Failed to exchange the unit data.");
            if (!r.still_together())
                return ended("Timed out waiting for the other player's unit data.");
        }
        for (const auto slot : engines) {
            if (r.gone_loading[slot])
                continue;
            for (std::size_t kind = 0; kind < own.size(); ++kind) {
                if (*r.peer_data[slot][kind] != own[kind]) {
                    const auto name = kind == 0 ? std::string_view{"unit and weapon data"}
                                                : digest::kind_name(kind - 1);
                    return "The other player's " + std::string(name) +
                           " differ from this machine's, so the match would play differently on "
                           "each machine.";
                }
            }
        }
        const auto text = base::sha256::to_hex(own.front());
        r.out << "Kingdoms agreed unit data " << std::string_view(text.data(), text.size()) << '\n';
    }
    r.stage = LanStage::agreed;
    return {};
}

int32_t LanRoom::host_id() const {
    return room->failed ? -1 : static_cast<int32_t>(records::net_setup_host_id(room->match));
}

uint8_t LanRoom::host_seat() const {
    return room->host_seat;
}

void LanRoom::bind_transfer_store(
    const oa::AssetStore* assets, std::filesystem::path download_root
) {
    control::bind_map_transfer(room->files, room->transfer_store, assets, std::move(download_root));
}

void LanRoom::bind_match_services(
    sim::combat::Announcements& announcements,
    const oa::AssetStore* artwork,
    const data::languages::TranslationTable* labels,
    int32_t width,
    int32_t height,
    const netgame::match_status::ReportHooks* report_hooks
) {
    room->announcements = &announcements;
    room->artwork = artwork;
    room->labels = labels;
    room->display_width = width;
    room->display_height = height;
    room->report_hooks = report_hooks ? *report_hooks : netgame::match_status::ReportHooks{};
}

bool LanRoom::reject_dialog_open() const {
    return room->reject_dialog != nullptr;
}

std::string LanRoom::reject_dialog_message() const {
    if (!room->reject_dialog)
        return {};
    const auto* msg = find_widget_named(room->reject_dialog->root, "Message");
    if (!msg)
        return {};
    const auto slot = static_cast<std::size_t>(msg->state);
    return slot < msg->texts.size() ? msg->texts[slot].text.text : std::string{};
}

std::string LanRoom::draw_reject_dialog(
    oa::AssetStore& store,
    present::surface::Frame& frame,
    PictureCache& cache,
    std::vector<std::string>* drawn_lines
) {
    if (!room->reject_dialog)
        return {};
    auto& root = room->reject_dialog->root;
    if (auto problem = draw_panel(store, root, frame, cache); !problem.empty())
        return problem;
    formats::gui::Widget shown{};
    WidgetDesk::flatten(shown, root);
    auto drawn = draw_controls(store, shown, frame, cache);
    if (drawn_lines)
        *drawn_lines = std::move(drawn.lines);
    return drawn.problem;
}

bool LanRoom::handle_reject_input(const MenuEvent& event, GameSound* sound) {
    if (!room->reject_dialog || event.kind != MenuEvent::Kind::press)
        return false;
    auto& dlg = *room->reject_dialog;
    const auto ref = dlg.desk->control_at(event.x, event.y);
    auto* item = ref ? dlg.desk->widget(ref) : nullptr;
    if (!item || ref == dlg.desk->root())
        return false;
    if (sound && item->kind == formats::gui::Kind::button)
        sound->press(*item);
    ui::frontend::DialogHooks hooks{};
    hooks.context = room.get();
    hooks.control = [](void* ctx, oa_ref32 r) -> KingdomsWindow& {
        return static_cast<Room*>(ctx)->reject_dialog->desk->window(r);
    };
    hooks.widget_named = [](void* ctx, KingdomsWindow* w, const char* key) -> uint8_t {
        const auto recs = static_cast<Room*>(ctx)->reject_dialog->desk->records();
        return ui::gui::toolkit_ops::window_is_named(
            w, key, ui::gui::ToolkitAccess(recs.store, recs.hooks, recs.desktop)
        );
    };
    hooks.send_reject = [](void* ctx, uint32_t id, int32_t code) {
        auto& r = *static_cast<Room*>(ctx);
        (void)records::net_send_reject(r.match, id, static_cast<uint8_t>(code));
        (void)r.flush();
    };
    ui::frontend::ui_send_reject(
        dlg.record(), {static_cast<uint32_t>(ui::gui::activated_code()), ref}, hooks
    );
    if (dlg.record().window.close != 0)
        room->reject_dialog.reset();
    return true;
}

bool LanRoom::request_map_file(std::string_view path, const KingdomsPlayer& seat) {
    return records::net_alloc_file_request_slot(room->files, path, seat);
}

uint8_t LanRoom::file_transfer_pending() const {
    return records::net_any_file_slot_pending(room->files.slots);
}

uint8_t LanRoom::file_transfer_progress() const {
    return records::net_lowest_file_slot_progress(room->files.slots);
}

bool LanRoom::poll_load(void* owner, uint32_t (*send)(void*)) {
    auto& r = *room;
    auto& g = r.game;
    namespace tick = sim::core::tick;
    const bool first = stage() == LanStage::agreed;
    if (first) {
        // Unlike a local spectator, a network watcher needs the host's start
        // assignments to place the other players on the map.
        for (uint8_t slot = 0; slot < seat_limit; ++slot)
            if (watching(slot))
                g.roster_ack[slot] = 0;
        r.stage = LanStage::loading;
    }
    // Mission work can continue until the next pass. Only the final wait
    // for acknowledgements sleeps, and a map transfer always gets service.
    const auto& hooks = r.match.hooks;
    const auto now = [&] { return std::chrono::duration<double>(hooks.seconds(hooks.context)); };
    if (stage() != LanStage::loading || r.failed) {
        r.failed = true;
        return false;
    }
    if (!first && !records::net_any_file_slot_pending(r.files.slots)) {
        const auto remaining = r.next_load_pass - now();
        if (remaining > remaining.zero()) {
            if (!(g.loaded_gate & OA_KINGDOMS_LOADED_GATE_BIT))
                return true;
            std::this_thread::sleep_for(remaining);
        }
    }
    if (!r.take_frame() || !r.still_together()) {
        r.failed = true;
        return false;
    }
    // The mission's own load gives out the units by the seats, so those who left keep theirs
    // until this machine has done it. The machines notice at different moments, and the
    // units need the same places on all of them.
    if (g.loaded_gate & OA_KINGDOMS_LOADED_GATE_BIT)
        r.drop_gone_loading();
    // The loaded announcement waits until no file transfer is still open.
    if (!(g.loaded_gate & tick::loaded_gate_open_bit) &&
        !records::net_any_file_slot_pending(r.files.slots))
        app::poll_load(g, owner, send);
    if (r.selected.header.kind == network_mission) {
        if (!r.load_display || !r.load_clock.seconds)
            records::not_implemented("load clock");
        r.sample_load_clock();
        if (!r.dispatch_loaded())
            return false;
        // Each guest repeats its loaded announcement every pass, so with more
        // than one guest they arrive faster than one a pass. Read all that have
        // come, or the host's own records fall ever further behind them.
        for (int more = 0; more < load_reads && !r.wire_empty; ++more) {
            if (!r.take_frame(0)) {
                r.failed = true;
                return false;
            }
            if (!r.dispatch_loaded())
                return false;
        }
        records::net_send_unit_name_list(r.names);
        r.serve_files();
    }
    if (!r.still_together()) {
        r.failed = true;
        return false;
    }
    if (!r.flush())
        return false;
    if (g.loaded_gate & tick::loaded_gate_ready_bit) {
        // Progress is a periodic display sample. Only the acknowledged
        // roster and loaded records control the gate.
        r.stage = LanStage::loaded;
        // The host's seat first, then the others in player id order, which
        // every machine shares.
        std::array<uint8_t, seat_limit> order{};
        std::size_t count = 0;
        order[count++] = r.host_seat;
        for (uint8_t slot = 0; slot < seat_limit; ++slot) {
            if (slot == r.host_seat || !(r.own_seat(slot) || r.other_player(slot)))
                continue;
            auto at = count++;
            for (; at > 1 && g.players[order[at - 1]].directplay_id > g.players[slot].directplay_id;
                 --at)
                order[at] = order[at - 1];
            order[at] = slot;
        }
        r.out << "Kingdoms loaded";
        for (std::size_t at = 0; at < count; ++at)
            r.out << ' ' << g.loaded_ack[order[at]];
        r.out << " starts";
        for (std::size_t at = 0; at < count; ++at)
            r.out << ' ' << +g.players[order[at]].roster_flag;
        r.out << '\n';
    }
    constexpr auto load_pause = std::chrono::milliseconds(200);
    r.next_load_pass = now() + load_pause;
    if (first)
        r.out << "Kingdoms loading mission" << std::endl;
    return true;
}

void LanRoom::bind_load_clock(
    const media::video::DisplayTables& display, media::video::ClockHooks clock
) {
    room->load_display = &display;
    room->load_clock = clock;
    // This clock starts with the match. Leave the stamp one step behind so
    // the first loading pass is due before a percentage is stored.
    if (clock.seconds) {
        const auto now = media::video::video_scale_display_clock(display, clock);
        room->load_stamp = now - load_clock_step;
        room->game.ping_stamp = room->load_stamp;
    }
}

void LanRoom::bind_wait_service(std::function<void()> service) {
    room->wait_service = std::move(service);
}

bool LanRoom::close_load_screen() {
    auto& r = *room;
    if (r.selected.header.kind == network_mission && host_id() == -1) {
        if (!r.end_told)
            r.out << "The other Kingdoms player left the game.\n";
        r.creator_left = true;
        r.load_screen = false;
        return false;
    }
    for (uint8_t slot = 0; slot < seat_limit; ++slot)
        if (r.own_seat(slot))
            r.info[slot].session_flags =
                static_cast<uint8_t>(r.info[slot].session_flags | entering);
    r.load_screen = false;
    return true;
}

bool LanRoom::left_loading(uint8_t seat) const {
    return seat < seat_limit && room->gone_loading[seat];
}

bool LanRoom::load_screen_open() const {
    return room->load_screen;
}

bool LanRoom::creator_left() const {
    return room->creator_left;
}

bool LanRoom::rejected() const {
    return room->rejected;
}

void LanRoom::send_ping() {
    if (room->remote_id)
        records::net_send_ping(room->match);
}

bool LanRoom::flush(uint32_t now, bool force) {
    room->send_time = now;
    return room->flush(force);
}

void LanRoom::send_status(const KingdomsPlayer& seat, uint32_t destination, uint8_t request) {
    auto& r = *room;
    const KingdomsPlayer* target = nullptr;
    if (destination) {
        const auto slot = records::net_find_player_slot(r.match, destination);
        if (slot >= OA_KINGDOMS_PLAYER_COUNT || r.game.players[slot].directplay_id != destination) {
            r.failed = true;
            return;
        }
        target = &r.game.players[slot];
    }
    records::net_send_player_status(r.placements, seat, target, request);
}

bool LanRoom::scores_settled() {
    auto& r = *room;
    if (r.failed || r.peers_gone || !r.remote_id)
        return true;
    const auto now = sock::host_now_ms(&r.socket);
    if (r.scores_asked && now - *r.scores_asked < scores_wait_ms)
        return false;
    r.scores_asked = now;
    r.placements.hooks.delay = [](void*, uint32_t) {};
    const bool settled = records::net_send_status_handshake(r.placements) != 0;
    return !r.flush() || settled;
}

bool LanRoom::dispatch(
    const KingdomsMatchSettings& rules,
    const netgame::match_status::UnitStreamHooks& hooks,
    const records::Session& events,
    const netgame::records::StatusVictory& victory,
    LanPace pace
) {
    auto& r = *room;
    if (r.stage != LanStage::placed || r.failed)
        return false;
    const bool alone = r.peers_gone || (!r.remote_id && pace == LanPace::locked);
    if (alone && (pace == LanPace::live || r.left_early() == seat_limit))
        return true;
    r.pace = pace;
    r.rules = &rules;
    r.events = &events;
    r.match.scripts = events.scripts;
    r.match.death = events.death;
    r.match.links = events.links;
    r.match.hooks.chat =
        [](void* owner, std::string_view text, uint8_t channel, uint16_t flags, uint8_t seat) {
            const auto& calls = static_cast<Room*>(owner)->events->hooks;
            calls.chat(calls.context, text, channel, flags, seat);
        };
    r.match.hooks.spawn_unit = [](sim::core::units::UnitEnv& units,
                                  uint8_t seat,
                                  const sim::core::units::UnitSpawnMessage& spawn) {
        sim::core::units::sim_vacate_slot(units, spawn.slot);
        return sim::core::units::net_handle_unit_spawn(units, seat, spawn);
    };
    r.match.hooks.hit = [](void* owner, const sim::combat::HitRecord& record) {
        auto& peer = *static_cast<Room*>(owner);
        if (!record.target || record.target >= peer.env.unit_count) {
            peer.refuse_sender(peer.sender, "a hit");
            return;
        }
        const auto& calls = peer.events->hooks;
        calls.hit(calls.context, record);
    };
    r.match.hooks.script = [](void* owner,
                              oa_ref32 script,
                              int32_t function,
                              oa_ref32 callback,
                              int32_t immediate,
                              uint8_t count,
                              std::array<uint32_t, 4> arguments) {
        auto& peer = *static_cast<Room*>(owner);
        if (count > arguments.size()) {
            peer.refuse_sender(peer.sender, "a script call");
            return;
        }
        const auto& calls = peer.events->hooks;
        calls.script(calls.context, script, function, callback, immediate, count, arguments);
    };
    // Changes to the map's features and units given to a player here reach the battle too.
    r.match.hooks.tile = [](void* owner, uint16_t x, uint16_t z, int32_t reclaim) {
        const auto& calls = static_cast<Room*>(owner)->events->hooks;
        calls.tile(calls.context, x, z, reclaim);
    };
    r.match.hooks.remove_tile = [](void* owner, uint16_t x, uint16_t z, int32_t received) {
        const auto& calls = static_cast<Room*>(owner)->events->hooks;
        calls.remove_tile(calls.context, x, z, received);
    };
    r.match.hooks.damage = [](void* owner,
                              const sim::map::MapPlot* plot,
                              uint16_t x,
                              uint16_t z,
                              uint16_t amount,
                              uint8_t fire) {
        const auto& calls = static_cast<Room*>(owner)->events->hooks;
        calls.damage(calls.context, plot, x, z, amount, fire);
    };
    r.match.hooks.convert = [](void* owner,
                               KingdomsUnit& unit,
                               KingdomsPlayer& receiver,
                               std::span<const uint8_t> bytes) {
        const auto& calls = static_cast<Room*>(owner)->events->hooks;
        calls.convert(calls.context, unit, receiver, bytes);
    };
    r.match.hooks.share = [](void* owner, uint8_t from, uint8_t to, float amount, uint8_t hops) {
        const auto& calls = static_cast<Room*>(owner)->events->hooks;
        calls.share(calls.context, from, to, amount, hops);
    };
    // A shared or withheld sight reaches the battle that owns the units.
    r.match.hooks.team = [](void* owner, KingdomsPlayer& receiver, uint8_t sender, uint8_t value) {
        const auto& calls = static_cast<Room*>(owner)->events->hooks;
        calls.team(calls.context, receiver, sender, value);
    };
    r.match.hooks.rename =
        [](void* owner, KingdomsUnit& unit, std::string_view text, int32_t send) {
            const auto& calls = static_cast<Room*>(owner)->events->hooks;
            calls.rename(calls.context, unit, text, send);
        };
    r.result = &victory;
    r.match.hooks.placement =
        [](void* context, std::span<const uint8_t> bytes, KingdomsPlayer& sender) {
            auto& peer = *static_cast<Room*>(context);
            records::wire::PlayerStatus message{};
            std::memcpy(&message, bytes.data(), sizeof message);
            records::net_handle_player_status(peer.placements, message, &sender, *peer.result);
        };
    r.stream = &hooks;
    r.match.hooks.state =
        [](void* context, KingdomsPlayer& sender, std::span<const uint8_t> bytes) {
            auto& peer = *static_cast<Room*>(context);
            if (!peer.other_player(static_cast<uint8_t>(&sender - peer.game.players)) ||
                netgame::match_status::net_apply_unit_state(
                    peer.env, &sender, bytes, *peer.rules, *peer.stream
                ) != wire::WireError::ok)
                peer.refuse_sender(peer.sender, "a unit update");
        };
    r.drop_gone_loading();
    r.show_notices();
    if (pace == LanPace::locked)
        r.drop_left_early();
    bool ok = alone || (pace == LanPace::live ? r.catch_up() : r.keep_step());
    if (ok && r.opening_stream && !r.entering_play()) {
        r.opening_stream = false;
        ok = r.leave_loading().empty();
    }
    r.events = nullptr;
    r.match.scripts = {};
    r.match.death = nullptr;
    r.match.links = nullptr;
    r.result = nullptr;
    r.stream = nullptr;
    r.rules = nullptr;
    return ok;
}

std::string LanRoom::exchange_commanders(
    sim::orders::ConstructionEnv& build, const std::array<uint16_t, OA_KINGDOMS_PLAYER_COUNT>& types
) {
    auto& r = *room;
    if (stage() != LanStage::loaded || (!watching(r.local) && !r.game.players[r.local].unit_limit))
        return "Missing starting commander.";
    for (uint8_t slot = Room::remote; slot < seat_limit; ++slot) {
        const bool expected = r.other_player(slot) && !watching(slot);
        r.commander_types[slot] = expected ? types[slot] : 0;
        r.commander_slots[slot] = 0;
        r.commander_built[slot] = !expected;
        if (expected && (!types[slot] || types[slot] >= r.env.def_count))
            return "Missing starting commander.";
    }
    r.commander_built[Room::local] = true;
    // A host playing its own computers may have only watchers on the other machines.
    if (std::ranges::all_of(r.commander_built, [](bool built) { return built; }))
        r.stage = LanStage::placed;
    r.construction = &build;
    r.bind_completions();
    while (stage() != LanStage::placed) {
        // A player who waits goes on telling the others that it is there.
        records::net_send_ping(r.match);
        if (!r.flush() || !r.receive() || !r.still_together()) {
            r.construction = nullptr;
            return "The peer's commander could not be placed.";
        }
        // Nobody waits for the monarch of a player who has gone.
        if (std::ranges::all_of(r.commander_built, std::identity{}))
            r.stage = LanStage::placed;
    }
    r.construction = nullptr;
    return r.leave_loading();
}

std::string LanRoom::enter_scripted_battle() {
    auto& r = *room;
    if (stage() != LanStage::loaded)
        return "The network match did not finish loading.";
    // A script gives each player any number of units, or none yet, so no one placement
    // ends the loading. What the others sent waits for the battle's first tick. Updates
    // sent as datagrams could overtake the placements on a machine that still loads.
    r.bind_completions();
    r.stage = LanStage::placed;
    r.opening_stream = true;
    return {};
}

std::string exchange_lan_setup(
    bool hosting,
    std::ostream& output,
    const oa::ui::game_switch::GameServices& services,
    const std::string& local,
    const std::string& target,
    const std::string& player,
    const std::string& game,
    const std::string& advertised
) {
    LanRoom peer(hosting, output, services);
    peer.show_frames();
    if (!peer.name(player, game))
        return "The player's name is longer than 16 characters.";
    if (!peer.addresses(local, target) || !peer.advertise(advertised))
        return "Could not resolve the local or host address.";
    if (!hosting) {
        if (auto error = peer.search(); !error.empty())
            return error;
    }
    if (auto error = peer.connect(); !error.empty())
        return error;
    while (peer.stage() != LanStage::ready) {
        if (!hosting && peer.stage() == LanStage::seated) {
            if (auto error = peer.toggle_guest_ready(); !error.empty())
                return error;
            continue;
        }
        if (auto error = peer.poll(false); !error.empty())
            return error;
    }
    const auto room_chat = oa::platform::environment_value("OA_KINGDOMS_ROOM_CHAT").value_or("");
    if (!room_chat.empty()) {
        if (auto error = peer.send_chat(room_chat); !error.empty())
            return error;
        uint32_t seat{};
        std::string line;
        while (!peer.take_chat(seat, line)) {
            if (auto error = peer.poll(false); !error.empty())
                return error;
        }
        output << "Kingdoms room chat " << peer.player_name(seat) << ": " << line << '\n';
    }
    return {};
}

namespace {

/// Joins the listed launched battle when the launch's password opens it.
///
/// A listed game with the password mark carries the host's password word;
/// a guest whose word differs is refused here, as the password prompt
/// refuses it, and never joins.
///
/// @param[in,out] room the guest room with a listed game
/// @param password the launch reply's password, empty for an open battle
/// @param maps installed names for the life of the room
/// @return empty on success or the reason the join failed
std::string
join_launched_room(LanRoom& room, std::string_view password, std::span<const std::string> maps) {
    const auto* listed = room.selection();
    if (listed == nullptr)
        return {};
    if (listed->description.flags_hi & OA_KINGDOMS_INFO_HI_PASSWORD) {
        const uint16_t expected =
            oa::base::bytes::load_le16(listed->description.block_after_stored_text);
        const auto given =
            static_cast<uint16_t>(ui::multiplayer::password_code(std::string(password).c_str()));
        if (given != expected)
            return "Wrong password for game";
    }
    return room.connect(maps);
}

} // namespace

std::string prepare_launched_room(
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
) {
    // Every machine cuts the name alike, so the players still find their host.
    constexpr std::size_t session_name_length = 15;
    if (!room.name(player, session.substr(0, session_name_length)))
        return "The launch's names are too long for a room.";
    // The War Room names a map as its screens show it; the room uses the map's own name.
    if (std::ranges::none_of(maps, [&](const auto& map) { return same_name(map, mission); })) {
        const auto shown = std::ranges::find_if(maps, [&](const auto& map) {
            return same_name(ui::screens_skirmish::shown_map_name(map), mission);
        });
        if (shown != maps.end())
            mission = *shown;
    }
    if (!mission.empty() && !room.battle_map(mission))
        return "The launch's map name is too long for a room.";
    if (hosting && !password.empty() && !room.password(password))
        return "The launch's password is too long for a room.";
    if (const auto& setup = live_settings(); setup.from_service != 0 && !room.launch_rules(setup))
        return "The launch's rules came after the room was opened.";
    if (!room.addresses(local, target) || !room.advertise(advertised))
        return "Could not resolve the local or host address.";
    return hosting ? room.connect(maps) : std::string{};
}

std::string search_launched_room(
    LanRoom& room, std::string_view password, std::span<const std::string> maps, bool wait
) {
    if (auto error = room.search(wait); !error.empty())
        return error;
    return join_launched_room(room, password, maps);
}

std::string advance_launched_room(LanRoom& room) {
    const auto local = room.game().local_seat;
    const auto& own = room.info(local);
    if (room.stage() == LanStage::seated && !own.host && !(own.session_flags & ready))
        return room.toggle_guest_ready();
    if (room.stage() == LanStage::ready && own.host &&
        room.game().player_count >= launched_places()) {
        if (!room.start_host())
            return "The host could not start the launched battle.";
    }
    return {};
}

void LoadProbe::arm(LanRoom& room, uint32_t local, uint32_t remote) {
    auto& r = *room.room;
    r.local_id = local;
    r.remote_id = remote;
    r.hold_wire = true;
    // Opening the room starts the wait. The probe does not open a socket, so
    // the same clock starts here. A dispatch otherwise treats the room as expired.
    r.began = sock::host_now_ms(&r.socket);
    r.hear_everyone();
    // The socket open installs this identity. The probe does not open a socket.
    oa::netgame::WireRules rules{};
    if (netgame::session::fill_wire_rules(rules))
        oa::netgame::session::session_use_rules(&r.connection, rules);
    r.game.player_count = 0;
    const lobby::RosterHooks hooks{
        .context = &r,
        .info_for = LanRoom::Room::info_for,
        .set_status = lobby::set_status<LanRoom::Room::info_for>,
        .mission_kind = [](void* context, oa_ref32) {
            const auto& header = static_cast<LanRoom::Room*>(context)->selected.header;
            return static_cast<uint32_t>(oa::data::mission_bind::campaign_kind(&header));
        }
    };
    for (const auto slot : {LanRoom::Room::local, LanRoom::Room::remote}) {
        auto& seat = r.game.players[slot];
        seat.player_info = static_cast<oa_ref32>(slot + 1);
        const auto controller =
            slot == LanRoom::Room::local ? seats::status_local : seats::status_remote;
        lobby::net_init_named_seat(
            r.game, slot, static_cast<int8_t>(controller), -1, nullptr, nullptr, hooks
        );
        seat.directplay_id = slot == LanRoom::Room::local ? local : remote;
        const char* name = slot == LanRoom::Room::local ? (r.hosting ? host_name : guest_name)
                                                        : (r.hosting ? guest_name : host_name);
        std::memcpy(seat.name, name, std::strlen(name) + 1);
        ++r.game.player_count;
    }
    r.send_setup();
}

void LoadProbe::hold_clock(LanRoom& room, std::atomic<uint32_t>& now_ms) {
    auto& socket = room.room->socket;
    now_ms = std::max(now_ms.load(), sock::host_now_ms(&socket));
    auto& clock = socket.config.clock;
    clock.context = &now_ms;
    clock.now_ms = [](void* now) { return static_cast<const std::atomic<uint32_t>*>(now)->load(); };
}

void LoadProbe::release_clock(LanRoom& room) {
    auto& socket = room.room->socket;
    const auto held = sock::host_now_ms(&socket);
    socket.config.clock = {};
    socket.clock_origin += static_cast<int64_t>(sock::host_now_ms(&socket)) - held;
}

void LoadProbe::reach(LanRoom& room, LanStage stage) {
    room.room->stage = stage;
}

void LoadProbe::mark_remote_loading(LanRoom& room) {
    auto& r = *room.room;
    r.info[LanRoom::Room::remote].session_flags =
        static_cast<uint8_t>(r.info[LanRoom::Room::remote].session_flags | entering);
    r.game.players[LanRoom::Room::remote].load_flag = static_cast<uint16_t>(
        r.game.players[LanRoom::Room::remote].load_flag | OA_KINGDOMS_LOAD_MARK
    );
}

bool LoadProbe::accept_record(LanRoom& room, std::span<const uint8_t> bytes) {
    // A recorded record comes from the other machine's player.
    room.room->sender = room.room->remote_id;
    return !bytes.empty() && room.room->accept(bytes);
}

void LoadProbe::feed(LanRoom& room, std::span<const uint8_t> bytes) {
    room.room->inbox.emplace_back(bytes.begin(), bytes.end());
}

std::vector<std::vector<uint8_t>> LoadProbe::take_sent(LanRoom& room) {
    auto sent = std::move(room.room->sent_records);
    room.room->sent_records.clear();
    return sent;
}

void LoadProbe::set_progress(LanRoom& room, uint8_t percent) {
    auto& g = room.room->game;
    g.map_load_percent = percent;
    g.terrain_load_percent = percent;
    g.plot_load_percent = percent;
    g.unit_load_percent = percent;
    g.wreck_load_percent = percent;
    g.path_setup_percent = percent;
    g.load_percent = percent;
    g.start_percent = percent;
    g.texture_percent = percent;
}

std::string_view LoadProbe::kept_records(const LanRoom& room) {
    return room.room->received;
}

void LoadProbe::arm_name_finish(LanRoom& room) {
    auto& r = *room.room;
    r.names.active = true;
    r.names.list.local_id = r.local_id;
    r.names.list.checksum_ack[LanRoom::Room::remote] = 1;
    r.setups[LanRoom::Room::remote].role = OA_KINGDOMS_NET_ROLE_NAMES;
}

void LoadProbe::note_link_failed(LanRoom& room) {
    room.room->failed = true;
}

KingdomsGame& LoadProbe::game(LanRoom& room) {
    return room.room->game;
}

KingdomsPlayerInfo& LoadProbe::info(LanRoom& room, uint8_t seat) {
    return room.room->info[seat];
}

records::RecordSession& LoadProbe::delivery(LanRoom& room) {
    return room.room->delivery;
}

records::StartRoster& LoadProbe::roster(LanRoom& room) {
    return room.room->roster;
}

void LoadProbe::prepare_mission(LanRoom& room) {
    room.room->selected.after_kingdom = 1;
    room.room->info[LanRoom::Room::local].flags = static_cast<uint8_t>(
        room.room->info[LanRoom::Room::local].flags &
        static_cast<uint8_t>(~OA_KINGDOMS_INFO_RANDOM_START)
    );
}

std::array<uint8_t, 4> LoadProbe::player_address(LanRoom& room, uint32_t id) {
    std::array<uint8_t, 4> address{};
    const auto& engine = room.room->socket.engine;
    const auto* player = wire::dplay::engine_find_player(&engine, id);
    if (player && player->info.system_id != id)
        player = wire::dplay::engine_find_player(&engine, player->info.system_id);
    // This machine writes its configured address into each message it sends,
    // or the one it finds toward each destination when none is configured.
    if (player && player->local)
        std::memcpy(address.data(), engine.config.stream.ip, address.size());
    else if (player)
        std::memcpy(address.data(), player->info.stream.ip, address.size());
    return address;
}

bool LoadProbe::dispatch(LanRoom& room) {
    auto& r = *room.room;
    if (r.inbox.empty())
        return r.receive();
    r.dispatch_records();
    return !r.failed && r.inbox.empty();
}

void LoadProbe::publish_setup(LanRoom& room) {
    records::net_send_player_setup(room.room->match);
    room.room->flush();
}

void LoadProbe::note_engine_peer(LanRoom& room, bool announced) {
    room.room->engine_seat[LanRoom::Room::remote] = announced;
    if (room.room->hosting)
        room.room->hold_units();
}

void LoadProbe::close_row(LanRoom& room, uint8_t seat) {
    room.room->closed[seat] = true;
}

bool LoadProbe::announce_data(LanRoom& room, std::span<const uint8_t> data) {
    auto& r = *room.room;
    return wire::dplay::engine_set_player_data(
               &r.socket.engine, r.local_id, data.data(), data.size()
           ) == wire::dplay::result::ok;
}

void LoadProbe::bind_events(LanRoom& room, const netgame::records::Session& events) {
    room.room->events = &events;
}

} // namespace oa::kingdoms::app
