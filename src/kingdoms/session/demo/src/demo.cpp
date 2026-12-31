// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Watching a recorded Kingdoms game: the recorded players take seats in a
// network match, and their records reach it at the ticks they were sent on.

#include "oa/kingdoms/netgame/records/record_types.hpp"
#include "oa/kingdoms/session/demo.hpp"

#include "oa/base/text.hpp"
#include "oa/data/replays/interface_words.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/records/unit_records.hpp"
#include "oa/kingdoms/session/recording.hpp"
#include "oa/kingdoms/sim/core/seats.hpp"
#include "oa/netgame/transport/wire.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <memory>
#include <ranges>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::session::demo {
namespace {

namespace recording = oa::kingdoms::session::recording;
namespace records = oa::kingdoms::netgame::records;
namespace wire = records::wire;
namespace record_type = records::record_type;
using oa::netgame::load_u16;
using oa::netgame::load_u32;

constexpr uint8_t playing = 1, watching = 2;
constexpr uint32_t no_id = static_cast<uint32_t>(OA_KINGDOMS_NET_NO_ID);
/// Above every recorded id, so the watcher's empty window follows the players'.
constexpr uint32_t watcher_id = no_id - 1;
constexpr uint16_t loaded_percent = 100;

/// Tests whether an id names a player. Zero addresses every player.
bool names_player(uint32_t id) {
    return id != 0 && id != no_id;
}

/// Reads a record by value from the bytes sent for it.
template <typename Message>
Message read_message(std::span<const uint8_t> bytes) {
    Message message{};
    std::memcpy(&message, bytes.data(), std::min(bytes.size(), sizeof message));
    return message;
}

/// Tests whether the battle takes a record.
///
/// Room and loading records have done their work before the battle opens. A
/// tile damage record asks the host to apply a hit, and the host's answer is a
/// feature record of its own. A pause record is dropped because no tick passes
/// between a pause and its release.
bool battle_takes(std::span<const uint8_t> bytes, uint32_t tick) {
    switch (bytes.front()) {
    case record_type::chat:
        return tick != 0;
    case record_type::speed:
        return read_message<wire::PairMessage>(bytes).first != 0;
    case record_type::spawn:
    case record_type::carry:
    case record_type::hit:
    case record_type::death:
    case record_type::projectile:
    case record_type::feature:
    case record_type::script:
    case record_type::aim:
    case record_type::fire:
    case record_type::activity:
    case record_type::completion:
    case record_type::player_status:
    case record_type::mana:
    case record_type::unit_position:
    case record_type::unit_state:
        return true;
    default:
        return false;
    }
}

WatchSeat& seat_for(Watch& watch, uint32_t id) {
    const auto at = std::ranges::lower_bound(watch.seats, id, {}, &WatchSeat::id);
    if (at != watch.seats.end() && at->id == id)
        return *at;
    return *watch.seats.insert(at, WatchSeat{.id = id, .name = {}});
}

/// What the file holds of the players' lists of unit names.
struct NameLists {
    /// The names each player sent.
    std::map<uint32_t, std::vector<records::UnitName>> names{};
    /// The answer others gave to each player's list, for the most names of it they had.
    std::map<uint32_t, uint32_t> answered{};
    std::set<uint32_t> checksums{}; ///< every checksum in the file
    /// Players who said that another player has their whole list.
    std::set<uint32_t> finished{};
};

/// The number of names a list's checksum counts.
uint32_t name_count(uint32_t checksum) {
    return checksum & 0xffffu;
}

/// Tests whether a list holds a name, in any spelling.
bool holds(const std::vector<records::UnitName>& names, std::string_view name) {
    return std::ranges::any_of(names, [&](const records::UnitName& held) {
        return oa::base::text::iequals(std::string_view{held.text}, name);
    });
}

/// Adds the names of one record to its sender's list, each once.
void take_list(std::vector<records::UnitName>& names, std::string_view text) {
    constexpr std::string_view separators = " \t\r\n";
    for (auto at = text.find_first_not_of(separators); at != text.npos;
         at = text.find_first_not_of(separators)) {
        text.remove_prefix(at);
        const auto word = text.substr(0, text.find_first_of(separators));
        text.remove_prefix(word.size());
        if (word.size() < sizeof(records::UnitName) && names.size() < records::most_unit_names &&
            !holds(names, word))
            oa::base::text::copy_terminated(names.emplace_back().text, word);
    }
}

/// The checksum a player answers a whole list with.
uint32_t list_checksum(std::vector<records::UnitName>& names) {
    const auto game = std::make_unique<KingdomsGame>();
    records::RecordSession delivery{*game};
    const sim::core::units::MissionHeader mission{};
    const std::array<KingdomsNetPlayerSetup, OA_KINGDOMS_PLAYER_COUNT> seats{};
    records::UnitNameExchange exchange{delivery, mission, seats};
    exchange.storage[0] = names;
    exchange.list.names[0].names_begin = 1;
    exchange.list.names[0].names_end = static_cast<uint32_t>(names.size()) + 1;
    return records::net_checksum_unit_names(exchange, 0);
}

/// Finds the units that every one of some players had.
/// @return their folded names, sorted
std::vector<std::string> shared_names(const NameLists& lists, const std::set<uint32_t>& players) {
    std::vector<std::string> shared;
    for (const auto& name : lists.names.at(*players.begin())) {
        const std::string_view text{name.text};
        if (!std::ranges::all_of(players, [&](uint32_t id) {
                return holds(lists.names.at(id), text);
            }))
            continue;
        auto& folded = shared.emplace_back(text);
        for (auto& letter : folded)
            if (letter >= 'A' && letter <= 'Z')
                letter = static_cast<char>(letter - 'A' + 'a');
    }
    std::ranges::sort(shared);
    return shared;
}

/// Finds the units the battle was played with: those of the one list when every player had the
/// same, else the ones that all of them had.
///
/// A player who left while the battle loaded, before the others had the whole list, has no say in
/// the units. One who left after that may have had, so the units must be the same either way.
/// @param left players who left, with the tick
/// @return false when the lists differed and the file does not give the units
bool settle_units(Watch& watch, NameLists& lists, std::span<const recording::DepartedPlayer> left) {
    // What the others answered speaks for a list that the file holds in part or not at all.
    auto sums = lists.answered;
    for (auto& [id, names] : lists.names)
        sums.try_emplace(id, list_checksum(names));
    const auto one_list = [&sums](const auto& players) {
        return std::ranges::all_of(players, [&](uint32_t id) {
            return sums.at(id) == sums.at(*players.begin());
        });
    };
    if (sums.empty() || one_list(std::views::keys(sums)))
        return true;
    std::set<uint32_t> played, unsure;
    for (const auto id : std::views::keys(sums)) {
        const auto seat = std::ranges::find(watch.seats, id, &WatchSeat::id);
        const bool in_battle = seat != watch.seats.end() && seat->last_tick != 0;
        const auto names = lists.names.find(id);
        const bool finished = lists.finished.contains(id);
        if (names != lists.names.end() && !finished && !in_battle)
            continue;
        if (names == lists.names.end() || !finished ||
            list_checksum(names->second) != sums.at(id) || !lists.checksums.contains(sums.at(id)))
            return false;
        const bool left_loading = std::ranges::any_of(left, [&](const auto& gone) {
            return gone.id == id && gone.tick == 0;
        });
        (left_loading ? unsure : played).insert(id);
    }
    if (played.empty())
        return false;
    auto shared = shared_names(lists, played);
    unsure.insert(played.begin(), played.end());
    if (shared_names(lists, unsure) != shared)
        return false;
    if (one_list(played))
        watch.names_checksum = sums.at(*played.begin());
    else if (shared.empty())
        return false;
    else
        watch.shared_units = std::move(shared);
    return true;
}

/// Keeps the whole catalogue's checksum and its names. The players send the
/// checksum of what they hold so far, and the count in its low word grows to
/// the whole catalogue. A record without a body ends its sender's list.
void take_names(Watch& watch, NameLists& lists, const recording::Record& record) {
    const auto bytes = record.bytes;
    const auto body = bytes.subspan(std::min(sizeof(records::UnitRecordHeader), bytes.size()));
    if (body.empty()) {
        lists.finished.insert(record.sender);
        return;
    }
    if (body.size() == sizeof(uint32_t)) {
        const auto checksum = load_u32(body.data());
        lists.checksums.insert(checksum);
        if (names_player(record.target)) {
            auto& most = lists.answered[record.target];
            most = std::ranges::max(most, checksum, {}, name_count);
        }
        watch.names_checksum = std::ranges::max(watch.names_checksum, checksum, {}, name_count);
        return;
    }
    const std::string_view text(reinterpret_cast<const char*>(body.data()), body.size());
    const auto sent = text.substr(0, text.find('\0'));
    watch.unit_names.append(sent);
    take_list(lists.names[record.sender], sent);
}

/// Notes the players and the setup one record names.
void take_setup(Watch& watch, NameLists& lists, const recording::Record& record) {
    const auto bytes = record.bytes;
    if (names_player(record.target))
        (void)seat_for(watch, record.target);
    if (bytes.front() == record_type::roster) {
        for (const auto& entry : read_message<wire::RosterMessage>(bytes).players)
            if (const auto id = load_u32(entry.id); names_player(id))
                (void)seat_for(watch, id);
    } else if (bytes.front() == record_type::unit_names) {
        take_names(watch, lists, record);
    } else if (bytes.front() == record_type::player_setup) {
        const auto info = read_message<wire::PlayerSetup>(bytes).info;
        // The block is sent again as the side and colour settle. The last one
        // before the battle is the one it was played with.
        // A computer has its own setup even though its machine exchanges
        // the unit names for it. Watching is marked separately in flags_hi.
        if (info.lobby_role != playing && info.lobby_role != OA_KINGDOMS_NET_ROLE_NO_LOBBY)
            return;
        auto& seat = seat_for(watch, record.sender);
        seat.info = info;
        seat.described = true;
        // A guest's own block names no map.
        const std::string_view map(info.map_name, strnlen(info.map_name, sizeof info.map_name));
        if (!map.empty())
            watch.map = map;
    }
}

/// Finds the unit limit.
///
/// The host's setup block names it. A guest's stream holds only the guest's
/// own block, which does not. Its units then give the limit: the windows
/// follow each other in id order, one limit long each, so the limit is the
/// smallest whose windows reach every unit the recorded players placed.
int32_t unit_limit(const Watch& watch) {
    if (watch.rules.host != 0)
        return watch.rules.unit_modulus_low;
    int32_t limit = 0;
    for (const auto& record : watch.records) {
        if (record.bytes.front() != record_type::spawn)
            continue;
        const auto slot = read_message<sim::core::units::UnitSpawnMessage>(record.bytes).slot;
        const auto at = std::ranges::lower_bound(watch.seats, record.sender, {}, &WatchSeat::id);
        const auto windows = static_cast<int32_t>(at - watch.seats.begin()) + 1;
        limit = std::max(limit, (slot + windows - 1) / windows);
    }
    return limit;
}

/// Tests whether the recorded catalogue names a unit.
bool catalogue_names(const Watch& watch, std::string_view unit) {
    std::string_view rest = watch.unit_names;
    while (!rest.empty()) {
        const auto end = std::min(rest.find(' '), rest.size());
        if (oa::base::text::iequals(rest.substr(0, end), unit))
            return true;
        rest.remove_prefix(std::min(end + 1, rest.size()));
    }
    return false;
}

/// Picks the side of a player whose setup block is not in the file.
int32_t missing_side(const KingdomsGame& game, const Watch& watch) {
    int32_t shared = -1;
    for (const auto side : std::views::iota(0, static_cast<int32_t>(game.side_count))) {
        const auto& commander = game.sides[side].commander;
        if (!catalogue_names(watch, commander))
            continue;
        const bool led = std::ranges::any_of(watch.seats, [&](const WatchSeat& seat) {
            return seat.described && seat.info.side == side;
        });
        if (!led)
            return side;
        shared = side;
    }
    return shared;
}

/// Picks the lowest colour no seat has taken.
uint8_t free_colour(std::span<const KingdomsPlayerInfo> info, const KingdomsGame& game) {
    const auto taken = [&](int colour) {
        return std::ranges::any_of(game.players, [&](const KingdomsPlayer& seat) {
            return seat.occupied != 0 && info[seat.index].colour == colour;
        });
    };
    return static_cast<uint8_t>(*std::ranges::find_if_not(std::views::iota(0), taken));
}

} // namespace

Watch prepare_watch(const std::filesystem::path& path) {
    Watch watch;
    NameLists lists;
    const auto read = recording::each_record(path, [&](const recording::Record& record) {
        if (record.tick == 0)
            take_setup(watch, lists, record);
        if (record.states_tick) {
            ++watch.states;
            auto& seat = seat_for(watch, record.sender);
            seat.last_tick = std::max(seat.last_tick, record.tick);
            watch.last_tick = std::max(watch.last_tick, record.tick);
        }
        if (battle_takes(record.bytes, record.tick)) {
            (void)seat_for(watch, record.sender);
            // Mana belongs to the addressed player, even when watching from another seat.
            const auto target = record.bytes.front() == record_type::mana ? record.target : 0u;
            watch.records.push_back(
                {{record.bytes.begin(), record.bytes.end()}, record.sender, record.tick, target}
            );
            watch.largest = std::max(watch.largest, record.bytes.size());
        }
        return true;
    });
    watch.total = read.records;
    if (!read.acceptable()) {
        watch.problem = read.problem.empty() ? "The recording could not be read." : read.problem;
        watch.past_limit = read.past_limit;
        return watch;
    }
    if (watch.states == 0 || watch.map.empty()) {
        watch.problem = "The recording holds no battle.";
        return watch;
    }
    for (const auto& player : read.named)
        for (auto& seat : watch.seats)
            if (seat.id == player.id)
                seat.name = player.name;
    for (auto& seat : watch.seats) {
        // A relay log is one player's stream, and its header names that player.
        if (read.sent_only && seat.last_tick != 0)
            seat.name = read.player;
        if (seat.described && watch.rules.host == 0)
            watch.rules = seat.info;
    }
    // An imported relay log does not say which mod was played.
    watch.names_mod = read.kind == recording::Kind::game && !read.relayed;
    watch.mod = read.mod;
    watch.mutators = read.mutators;
    for (const auto& player : read.left) {
        const auto at = std::ranges::find(watch.seats, player.id, &WatchSeat::id);
        if (at == watch.seats.end())
            continue;
        watch.departures.push_back(
            {static_cast<std::size_t>(at - watch.seats.begin()), player.tick}
        );
        watch.last_tick = std::max(watch.last_tick, player.tick);
    }
    if (!settle_units(watch, lists, read.left)) {
        watch.problem = oa::data::replays::shared_units_unknown;
        return watch;
    }
    // Streams of different players interleave in the file a few ticks apart.
    std::ranges::stable_sort(watch.records, {}, &WatchRecord::tick);
    watch.unit_limit = unit_limit(watch);
    if (watch.unit_limit == 0)
        watch.problem = "The recording does not give the unit limit it was played with.";
    return watch;
}

std::string seat_players(
    KingdomsGame& game,
    std::span<KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_RECORD_COUNT> info,
    const netgame::lobby::RosterHooks& hooks,
    const Watch& watch
) {
    // The watcher needs a seat beside the players.
    if (watch.seats.size() >= OA_KINGDOMS_PLAYER_COUNT)
        return "The recording holds more players than a battle can seat.";
    netgame::lobby::net_reset_player_roster(game, 0, hooks);
    game.player_count = static_cast<decltype(game.player_count)>(watch.seats.size() + 1);
    uint8_t index = 0;
    for (const auto& recorded : watch.seats) {
        ++index;
        netgame::lobby::net_init_named_seat(
            game, index, sim::core::seats::status_remote, -1, nullptr, nullptr, hooks
        );
        auto& seat = game.players[index];
        seat.directplay_id = recorded.id;
        const auto name = recorded.name.empty() ? "Player " + std::to_string(index) : recorded.name;
        oa::base::text::copy_terminated(seat.name, name);
        seat.load_state = loaded_percent;
        seat.load_flag |= OA_KINGDOMS_LOAD_MARK;
        if (recorded.described)
            info[index] = recorded.info;
    }
    index = 0;
    for (const auto& recorded : watch.seats) {
        ++index;
        auto& block = info[index];
        if (!recorded.described) {
            const auto side = missing_side(game, watch);
            if (side < 0)
                return "The recording does not name the side of " +
                       std::string(game.players[index].name) + ".";
            block = watch.rules;
            block.host = watch.rules.host == 0;
            block.side = static_cast<uint8_t>(side);
            block.colour = UINT8_MAX;
            block.colour = free_colour(info, game);
        }
        // The units no player owns have a side without a monarch, and their seat watches.
        const bool wild = (block.flags_hi & OA_KINGDOMS_INFO_HI_OPEN) != 0;
        if (block.side >= game.side_count ||
            (!wild && game.sides[block.side].commander[0] == '\0') ||
            block.colour >= OA_KINGDOMS_PLAYER_COUNT)
            return "The recording names a side or colour this installation does not have.";
        block.unit_modulus_low = static_cast<uint16_t>(watch.unit_limit);
    }
    netgame::lobby::net_init_named_seat(
        game, 0, sim::core::seats::status_local, -1, nullptr, nullptr, hooks
    );
    game.players[0].directplay_id = watcher_id;
    auto& own = info[0];
    own = info[1];
    own.host = 0;
    own.lobby_role = watching;
    own.flags_hi |= OA_KINGDOMS_INFO_HI_OPEN;
    own.colour = UINT8_MAX;
    own.colour = free_colour(info, game);
    game.local_seat = 0;
    game.periodic_seat = 0;
    return {};
}

std::size_t Playback::receive(
    uint32_t tick, std::span<uint8_t> packet, KingdomsNetSession& network, uint32_t watcher
) noexcept {
    if (next_ == watch_->records.size())
        return 0;
    const auto& record = watch_->records[next_];
    if (record.tick > tick)
        return 0;
    ++next_;
    network.receive_from = record.sender;
    network.receive_to = record.target ? record.target : watcher;
    const auto size = std::min(packet.size(), record.bytes.size());
    std::memcpy(packet.data(), record.bytes.data(), size);
    return record.bytes.size();
}

int Playback::next_departure(uint32_t tick) noexcept {
    if (next_departure_ == watch_->departures.size() ||
        watch_->departures[next_departure_].tick > tick)
        return -1;
    return static_cast<int>(watch_->departures[next_departure_++].seat);
}

void Playback::skip_through(uint32_t tick) noexcept {
    while (next_ < watch_->records.size() && watch_->records[next_].tick <= tick)
        ++next_;
    while (next_departure_ < watch_->departures.size() &&
           watch_->departures[next_departure_].tick <= tick)
        ++next_departure_;
}

void Playback::release_ended_players(KingdomsGame& game) const noexcept {
    for (std::size_t i = 0; i < watch_->seats.size(); ++i)
        if (game.sim_tick >= watch_->seats[i].last_tick)
            game.players[i + 1].body_tick = game.sim_tick;
}

} // namespace oa::kingdoms::session::demo
