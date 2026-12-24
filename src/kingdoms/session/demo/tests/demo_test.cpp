// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Readies the corpus recordings for watching: who played, with what rules, and
// which record reaches the battle at each tick. The battle itself is played by
// kingdoms-app-playback.

#include "oa/kingdoms/netgame/lobby/roster.hpp"
#include "oa/base/bytes.hpp"
#include "oa/kingdoms/session/demo.hpp"
#include "oa/kingdoms/session/recorder.hpp"
#include "oa/kingdoms/session/recording.hpp"
#include "oa/kingdoms/session/recording/game_file.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace oa::kingdoms;
namespace demo = session::demo;

constexpr uint8_t unit_state = 0x2c;

std::filesystem::path capture(const std::filesystem::path& corpus, const char* name) {
    return corpus / "captures" / name;
}

std::filesystem::path relay(const std::filesystem::path& corpus, const char* player) {
    return corpus / "relay" / "513a65dedcef72" /
           (std::string("513a65dedcef72-") + player + "-out.rec.zst");
}

/// A network match with two sides, for seating recorded players without game files.
struct Room {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    std::array<KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_RECORD_COUNT> info{};

    Room() {
        game->side_count = 2;
        std::copy_n("ARAKING", 8, game->sides[0].commander);
        std::copy_n("TARNECRO", 9, game->sides[1].commander);
        for (std::size_t i = 0; i < std::size(game->players); ++i)
            game->players[i].player_info = static_cast<oa_ref32>(i + 1);
    }

    static KingdomsPlayerInfo* info_for(void* context, oa_ref32 reference) {
        return &static_cast<Room*>(context)->info[reference - 1];
    }

    netgame::lobby::RosterHooks hooks() {
        netgame::lobby::RosterHooks hooks{};
        hooks.context = this;
        hooks.info_for = info_for;
        hooks.set_status = netgame::lobby::set_status<info_for>;
        hooks.mission_kind = [](void*, oa_ref32) { return uint32_t{3}; };
        hooks.lookup = [](void*, const char* key) { return key; };
        hooks.clear_chat = [](void*, KingdomsGame&) {};
        return hooks;
    }
};

/// Both ends of a capture name the same players, rules and catalogue.
void captures_name_their_players(const std::filesystem::path& corpus) {
    for (const auto* folder : {"chat", "team-change"}) {
        const auto host = demo::prepare_watch(capture(corpus, folder) / "host.pcap");
        const auto join = demo::prepare_watch(capture(corpus, folder) / "join.pcap");
        for (const auto* watch : {&host, &join}) {
            OA_CHECK(watch->problem.empty());
            OA_CHECK(watch->map == "abnar's terrace");
            OA_CHECK(watch->unit_limit == 150);
            OA_CHECK(watch->rules.host == 1);
            OA_CHECK(watch->seats.size() == 2);
            if (watch->seats.size() != 2)
                return;
            OA_CHECK(watch->seats[0].id < watch->seats[1].id);
            OA_CHECK(watch->seats[0].name == "Join");
            OA_CHECK(watch->seats[1].name == "Host");
            OA_CHECK(watch->seats[0].described && watch->seats[0].info.side == 0);
            OA_CHECK(watch->seats[1].described && watch->seats[1].info.side == 1);
            OA_CHECK(watch->seats[0].info.colour == 1);
            OA_CHECK(watch->seats[1].info.colour == 0);
        }
        OA_CHECK(host.names_checksum == join.names_checksum);
        // The low word counts the Aramon and Taros units.
        OA_CHECK((host.names_checksum & 0xffff) == 70);
    }
}

/// A relay log holds one player's sends. The other player is known only by id.
void relay_logs_name_one_player(const std::filesystem::path& corpus) {
    const auto host = demo::prepare_watch(relay(corpus, "steve"));
    const auto guest = demo::prepare_watch(relay(corpus, "second"));
    for (const auto* watch : {&host, &guest}) {
        OA_CHECK(watch->problem.empty());
        OA_CHECK(watch->map == "Athri Cay");
        // The guest's log does not state the limit: its unit slots give it.
        OA_CHECK(watch->unit_limit == 200);
        OA_CHECK(watch->seats.size() == 2);
        if (watch->seats.size() != 2)
            return;
    }
    OA_CHECK(host.seats[0].name == "steve");
    OA_CHECK(host.seats[0].last_tick == 16986);
    OA_CHECK(host.seats[1].name.empty());
    OA_CHECK(!host.seats[1].described);
    OA_CHECK(host.seats[1].last_tick == 0);
    OA_CHECK(guest.seats[1].name == "second");
    OA_CHECK(guest.seats[1].last_tick == 16971);
    OA_CHECK(!guest.seats[0].described);
    OA_CHECK(host.seats[0].id == guest.seats[0].id);
    OA_CHECK(host.seats[1].id == guest.seats[1].id);
    OA_CHECK(host.names_checksum == guest.names_checksum);
}

/// The recorded players take remote seats at 100%, and only the watcher is local.
void recorded_players_take_their_seats(const std::filesystem::path& corpus) {
    const auto watch = demo::prepare_watch(relay(corpus, "steve"));
    Room room;
    OA_CHECK(demo::seat_players(*room.game, room.info, room.hooks(), watch).empty());
    const auto& seats = room.game->players;
    OA_CHECK(room.game->player_count == 3);
    OA_CHECK(room.game->local_seat == 0);
    OA_CHECK(seats[0].status == 1);
    OA_CHECK(room.info[0].lobby_role == 2);
    OA_CHECK((room.info[0].flags_hi & OA_KINGDOMS_INFO_HI_OPEN) != 0);
    OA_CHECK(std::string(seats[1].name) == "steve");
    OA_CHECK(std::string(seats[2].name) == "Player 2");
    for (int i = 1; i <= 2; ++i) {
        OA_CHECK(seats[i].status == 3);
        OA_CHECK(seats[i].load_state == 100);
        OA_CHECK((seats[i].load_flag & OA_KINGDOMS_LOAD_MARK) != 0);
        OA_CHECK(room.info[i].lobby_role == 1);
        OA_CHECK(room.info[i].unit_modulus_low == 200);
        OA_CHECK(seats[i].directplay_id == watch.seats[static_cast<std::size_t>(i) - 1].id);
    }
    OA_CHECK(seats[3].occupied == 0);
    // The catalogue names both commanders and the recorded player leads Aramon.
    OA_CHECK(room.info[1].side == 0);
    OA_CHECK(room.info[2].side == 1);
    // steve's log says colour 0. The others take the next free ones.
    OA_CHECK(room.info[1].colour == 0);
    OA_CHECK(room.info[2].colour == 1);
    OA_CHECK(room.info[0].colour == 2);

    // The guest played Taros, so an installation with Aramon alone refuses the guest's log.
    const auto guest = demo::prepare_watch(relay(corpus, "second"));
    Room bare;
    bare.game->side_count = 1;
    OA_CHECK(!demo::seat_players(*bare.game, bare.info, bare.hooks(), guest).empty());
}

/// A capture that stops in the room holds players and a map, and no battle.
void a_room_is_not_a_recording(const std::filesystem::path& corpus) {
    std::ifstream whole(capture(corpus, "chat") / "host.pcap", std::ios::binary);
    const std::vector<char> bytes{std::istreambuf_iterator<char>(whole), {}};
    // The first unit state is in the file's packet 324.
    constexpr std::size_t file_header = 24, packet_header = 16, length_at = 8;
    std::size_t end = file_header;
    for (int packet = 1; packet < 324; ++packet) {
        OA_CHECK(end + packet_header <= bytes.size());
        uint32_t length = 0;
        std::memcpy(&length, bytes.data() + end + length_at, sizeof length);
        end += packet_header + length;
    }
    const auto scratch = oa::test::make_scratch_directory("kingdoms-session-demo");
    const auto path = scratch / "room.pcap";
    std::ofstream(path, std::ios::binary).write(bytes.data(), static_cast<std::streamsize>(end));
    const auto room = demo::prepare_watch(path);
    std::filesystem::remove_all(scratch);
    OA_CHECK(room.map == "abnar's terrace");
    OA_CHECK(room.problem == "The recording holds no battle.");
}

/// The watcher takes one of the ten seats, and the rest must be playable.
void unplayable_seats_are_refused(const std::filesystem::path& corpus) {
    const auto watch = demo::prepare_watch(capture(corpus, "chat") / "host.pcap");
    const auto seat = [](const demo::Watch& changed) {
        Room room;
        return demo::seat_players(*room.game, room.info, room.hooks(), changed);
    };
    auto crowd = watch;
    while (crowd.seats.size() < 9)
        crowd.seats.push_back(crowd.seats.front());
    for (std::size_t i = 0; i < crowd.seats.size(); ++i)
        crowd.seats[i].info.colour = static_cast<uint8_t>(i);
    OA_CHECK(seat(crowd).empty());
    crowd.seats.push_back(crowd.seats.front());
    OA_CHECK(seat(crowd) == "The recording holds more players than a battle can seat.");

    auto painted = watch;
    painted.seats[0].info.colour = 9;
    OA_CHECK(seat(painted).empty());
    painted.seats[0].info.colour = 10;
    OA_CHECK(!seat(painted).empty());

    // The others take the lowest colours left over: 0 for the player, 1 for the watcher.
    const auto log = demo::prepare_watch(relay(corpus, "steve"));
    auto red = log;
    for (auto& player : red.seats)
        if (player.described)
            player.info.colour = 3;
    Room spare;
    OA_CHECK(demo::seat_players(*spare.game, spare.info, spare.hooks(), red).empty());
    OA_CHECK(spare.info[1].colour == 3);
    OA_CHECK(spare.info[2].colour == 0);
    OA_CHECK(spare.info[0].colour == 1);

    Room leaderless;
    leaderless.game->sides[1].commander[0] = '\0';
    OA_CHECK(
        !demo::seat_players(*leaderless.game, leaderless.info, leaderless.hooks(), watch).empty()
    );
}

int count_of(const demo::Watch& watch, uint8_t type) {
    return static_cast<int>(std::ranges::count_if(watch.records, [&](const auto& record) {
        return record.bytes.front() == type;
    }));
}

/// Battle chat and speed changes are played. Chat from the room is not.
void battle_chat_and_speed_are_kept(const std::filesystem::path& corpus) {
    constexpr uint8_t chat = 0x05, speed = 0x18, setup = 0x1e, names = 0x2d;
    const auto steve = demo::prepare_watch(relay(corpus, "steve"));
    const auto second = demo::prepare_watch(relay(corpus, "second"));
    const auto room = demo::prepare_watch(capture(corpus, "chat") / "host.pcap");
    OA_CHECK(count_of(steve, chat) == 2);
    OA_CHECK(count_of(second, chat) == 1);
    OA_CHECK(count_of(room, chat) == 0);
    OA_CHECK(count_of(steve, speed) == 0);
    OA_CHECK(count_of(second, speed) == 10);
    // Counted in the files by record type, apart from room and loading records.
    OA_CHECK(steve.records.size() == 18880);
    OA_CHECK(second.records.size() == 18422);
    OA_CHECK(room.records.size() == 3867);
    for (const auto* watch : {&steve, &second, &room}) {
        OA_CHECK(count_of(*watch, setup) == 0);
        OA_CHECK(count_of(*watch, names) == 0);
    }
}

/// Each record leaves at its own tick, in order, and none is lost.
void records_leave_at_their_ticks(const std::filesystem::path& corpus) {
    const auto path = capture(corpus, "2026-12-12-two-client-tcp") / "host.pcap";
    const auto watch = demo::prepare_watch(path);
    demo::Playback playback(watch);
    std::vector<uint8_t> packet(watch.largest);
    KingdomsNetSession network{};
    constexpr uint32_t watcher = 77;
    int states = 0;
    for (uint32_t tick = 1; tick <= watch.last_tick; ++tick) {
        OA_CHECK(!playback.ended());
        while (const auto size = playback.receive(tick, packet, network, watcher)) {
            OA_CHECK(network.receive_to == watcher);
            OA_CHECK(
                network.receive_from == watch.seats[0].id ||
                network.receive_from == watch.seats[1].id
            );
            if (packet[0] != unit_state)
                continue;
            ++states;
            OA_CHECK(size > 7);
            const uint32_t sent = packet[3] | packet[4] << 8 | packet[5] << 16 |
                                  static_cast<uint32_t>(packet[6]) << 24;
            OA_CHECK(sent == tick);
        }
    }
    OA_CHECK(playback.ended());
    OA_CHECK(playback.taken() == watch.records.size());
    OA_CHECK(states == 3847);

    // The player whose stream stops first is not waited for.
    auto game = std::make_unique<KingdomsGame>();
    const auto shorter = watch.seats[0].last_tick < watch.seats[1].last_tick ? 0u : 1u;
    OA_CHECK(watch.seats[shorter].last_tick < watch.seats[1 - shorter].last_tick);
    game->sim_tick = watch.seats[shorter].last_tick;
    playback.release_ended_players(*game);
    OA_CHECK(game->players[shorter + 1].body_tick == game->sim_tick);
    OA_CHECK(game->players[2 - shorter].body_tick == 0);
}

/// A gift goes to the recorded recipient even when a third seat is watching.
void directed_mana() {
    namespace game_file = session::recording::game_file;
    const auto folder = oa::test::make_scratch_directory("kingdoms-demo-mana");
    const auto file = folder / "gift.tkd";
    constexpr uint8_t sealed[]{3, 45, 4, 252, 251, 250, 249, 47, 11, 9, 0, 72, 66};
    const auto payload = game_file::datagram_payload(123, 789, sealed);
    std::vector<uint8_t> bytes;
    game_file::put_header({}, bytes);
    game_file::put_chunk({.kind = game_file::ChunkKind::received, .payload = payload}, bytes);
    game_file::put_chunk({.kind = game_file::ChunkKind::end}, bytes);
    std::ofstream(file, std::ios::binary)
        .write(
            reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
        );
    // This fragment contains just the gift, without a map or units.
    const auto watch = demo::prepare_watch(file);
    demo::Playback playback(watch);
    KingdomsNetSession network{};
    uint8_t packet[6]{};
    OA_CHECK(playback.receive(1, packet, network, 77) == 6);
    OA_CHECK(network.receive_from == 123);
    OA_CHECK(network.receive_to == 789);
    constexpr uint8_t gift[]{40, 3, 0, 0, 72, 66};
    OA_CHECK(std::ranges::equal(packet, gift));
    OA_CHECK(playback.ended());
}

/// A player the recording says was dropped leaves at that tick, once.
void dropped_players_leave(const std::filesystem::path& corpus) {
    namespace game_file = session::recording::game_file;
    const auto folder = oa::test::make_scratch_directory("kingdoms-demo-departures");
    const auto log = folder / "steve.cgr1";
    std::filesystem::copy_file(relay(corpus, "steve"), log);
    const auto file = session::recorder::import_relay_log(log, "").file;
    const auto whole = demo::prepare_watch(file);
    OA_CHECK(whole.problem.empty() && whole.departures.empty() && !whole.names_mod);

    // After the last record, as when the connection closes.
    const uint32_t dropped = whole.last_tick + 1;
    std::ifstream in(file, std::ios::binary);
    std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
    // The end chunk has no payload. The departure goes before it.
    bytes.resize(bytes.size() - game_file::chunk_header_bytes);
    uint8_t id[4];
    oa::base::bytes::store_le32(id, whole.seats.at(1).id);
    game_file::put_chunk(
        {.kind = game_file::ChunkKind::left, .tick = dropped, .payload = id}, bytes
    );
    const auto cut = folder / "dropped.tkd";
    std::ofstream(cut, std::ios::binary)
        .write(
            reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
        );
    const auto watch = demo::prepare_watch(cut);
    OA_CHECK(watch.problem.empty());
    OA_CHECK(watch.departures.size() == 1);
    OA_CHECK(watch.last_tick == dropped);
    demo::Playback playback(watch);
    std::vector<uint8_t> packet(watch.largest);
    KingdomsNetSession network{};
    while (playback.receive(dropped, packet, network, 77)) {
    }
    OA_CHECK(playback.taken() == watch.records.size());
    OA_CHECK(playback.next_departure(dropped - 1) == -1);
    OA_CHECK(!playback.ended());
    OA_CHECK(playback.next_departure(dropped) == 1);
    OA_CHECK(playback.ended());
    OA_CHECK(playback.next_departure(dropped) == -1);
}

void other_files_are_refused(const std::filesystem::path& corpus) {
    const auto watch = demo::prepare_watch(corpus / "index.tsv");
    OA_CHECK(!watch.problem.empty());
    OA_CHECK(watch.records.empty());
}

} // namespace

int main() {
    const auto corpus = oa::test::kingdoms_corpus_directory();
    if (corpus.empty())
        oa::test::skip_test(
            "kingdoms session demo", "set OA_KINGDOMS_CORPUS_DIR to the recordings directory"
        );
    captures_name_their_players(corpus);
    relay_logs_name_one_player(corpus);
    recorded_players_take_their_seats(corpus);
    a_room_is_not_a_recording(corpus);
    unplayable_seats_are_refused(corpus);
    battle_chat_and_speed_are_kept(corpus);
    records_leave_at_their_ticks(corpus);
    directed_mana();
    dropped_players_leave(corpus);
    other_files_are_refused(corpus);
    return oa::test::check_exit_status();
}
