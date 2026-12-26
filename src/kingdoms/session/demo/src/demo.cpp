// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Watching a recorded Kingdoms game: the recorded players take seats in a
// network match, and their records reach it at the ticks they were sent on.

#include "oa/kingdoms/session/demo.hpp"

#include "oa/base/text.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/records/unit_records.hpp"
#include "oa/kingdoms/session/recording.hpp"
#include "oa/netgame/transport/wire.hpp"

#include <algorithm>
#include <cstring>
#include <ranges>
#include <utility>

namespace oa::kingdoms::session::demo {
namespace {

namespace recording = oa::kingdoms::session::recording;
namespace records = oa::kingdoms::netgame::records;
namespace wire = records::wire;
using oa::netgame::load_u16;
using oa::netgame::load_u32;

constexpr uint8_t chat = 0x05, spawn = 0x06, carry = 0x07, hit = 0x08, death = 0x09;
constexpr uint8_t projectile = 0x0b, feature = 0x0c, script = 0x0e, aim = 0x0f, fire = 0x10;
constexpr uint8_t activity = 0x11, completion = 0x12, speed = 0x18, roster = 0x1c;
constexpr uint8_t player_setup = 0x1e, player_status = 0x24, move = 0x29, unit_state = 0x2c;
constexpr uint8_t mana = 0x28, unit_names = 0x2d;
constexpr uint8_t playing = 1, watching = 2;
constexpr int8_t local_seat = 1, mirrored_seat = 3;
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
    case chat:
        return tick != 0;
    case speed:
        return read_message<wire::PairMessage>(bytes).first != 0;
    case spawn:
    case carry:
    case hit:
    case death:
    case projectile:
    case feature:
    case script:
    case aim:
    case fire:
    case activity:
    case completion:
    case player_status:
    case mana:
    case move:
    case unit_state:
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

/// Keeps the whole catalogue's checksum and its names. The players send the
/// checksum of what they hold so far, and the count in its low word grows to
/// the whole catalogue.
void take_names(Watch& watch, std::span<const uint8_t> bytes) {
    const auto body = bytes.subspan(std::min(sizeof(records::UnitRecordHeader), bytes.size()));
    if (body.size() == sizeof(uint32_t)) {
        const auto count = [](uint32_t checksum) { return checksum & 0xffffu; };
        watch.names_checksum =
            std::ranges::max(watch.names_checksum, load_u32(body.data()), {}, count);
        return;
    }
    const std::string_view text(reinterpret_cast<const char*>(body.data()), body.size());
    watch.unit_names.append(text.substr(0, text.find('\0')));
}

/// Notes the players and the setup one record names.
void take_setup(Watch& watch, const recording::Record& record) {
    const auto bytes = record.bytes;
    if (names_player(record.target))
        (void)seat_for(watch, record.target);
    if (bytes.front() == roster) {
        for (const auto& entry : read_message<wire::RosterMessage>(bytes).players)
            if (const auto id = load_u32(entry.id); names_player(id))
                (void)seat_for(watch, id);
    } else if (bytes.front() == unit_names) {
        take_names(watch, bytes);
    } else if (bytes.front() == player_setup) {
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
        if (record.bytes.front() != spawn)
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
    const auto read = recording::each_record(path, [&watch](const recording::Record& record) {
        if (record.tick == 0)
            take_setup(watch, record);
        if (record.states_tick) {
            ++watch.states;
            auto& seat = seat_for(watch, record.sender);
            seat.last_tick = std::max(seat.last_tick, record.tick);
            watch.last_tick = std::max(watch.last_tick, record.tick);
        }
        if (battle_takes(record.bytes, record.tick)) {
            (void)seat_for(watch, record.sender);
            // Mana belongs to the addressed player, even when watching from another seat.
            const auto target = record.bytes.front() == mana ? record.target : 0u;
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
            game, index, mirrored_seat, -1, nullptr, nullptr, hooks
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
        if (block.side >= game.side_count || game.sides[block.side].commander[0] == '\0' ||
            block.colour >= OA_KINGDOMS_PLAYER_COUNT)
            return "The recording names a side or colour this installation does not have.";
        block.unit_modulus_low = static_cast<uint16_t>(watch.unit_limit);
    }
    netgame::lobby::net_init_named_seat(game, 0, local_seat, -1, nullptr, nullptr, hooks);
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

void Playback::release_ended_players(KingdomsGame& game) const noexcept {
    for (std::size_t i = 0; i < watch_->seats.size(); ++i)
        if (game.sim_tick >= watch_->seats[i].last_tick)
            game.players[i + 1].body_tick = game.sim_tick;
}

} // namespace oa::kingdoms::session::demo
