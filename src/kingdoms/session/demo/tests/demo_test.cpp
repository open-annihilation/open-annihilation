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
#include "oa/kingdoms/session/recording/recording_walk.hpp"
#include "packet_capture.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace {

using namespace oa::kingdoms;
namespace demo = session::demo;

constexpr uint8_t unit_state = 0x2c;

std::filesystem::path capture(const std::filesystem::path& corpus, const char* name) {
    return corpus / "captures" / name;
}

/// Readies the recording a packet capture makes.
demo::Watch watch_capture(const std::filesystem::path& file) {
    return demo::prepare_watch(oa::test::capture::Recording(file).file());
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
        const auto host = watch_capture(capture(corpus, folder) / "host.pcap");
        const auto join = watch_capture(capture(corpus, folder) / "join.pcap");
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
    const auto room = watch_capture(path);
    std::filesystem::remove_all(scratch);
    OA_CHECK(room.map == "abnar's terrace");
    OA_CHECK(room.problem == "The recording holds no battle.");
}

/// The watcher takes one of the ten seats, and the rest must be playable.
void unplayable_seats_are_refused(const std::filesystem::path& corpus) {
    const auto watch = watch_capture(capture(corpus, "chat") / "host.pcap");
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
    const auto room = watch_capture(capture(corpus, "chat") / "host.pcap");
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
    const auto watch = watch_capture(capture(corpus, "2026-12-12-two-client-tcp") / "host.pcap");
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

/// The records of a battle room, made of what the corpus's relay game holds: the setup and one
/// unit state of its host, the host's unit names in the batches they were sent in, and the
/// checksum the guest answered each batch with. The first batches alone are a shorter list, and
/// the answer to the last of them is that list's checksum.
struct RoomRecords {
    std::vector<uint8_t> setup;
    std::vector<uint8_t> state;
    std::vector<std::vector<uint8_t>> batches;
    std::vector<std::vector<uint8_t>> answers;
};

RoomRecords room_records(const std::filesystem::path& corpus) {
    namespace recording = session::recording;
    constexpr uint8_t player_setup = 0x1e, unit_names = 0x2d;
    constexpr std::size_t name_header = 3, answer_bytes = 7;
    RoomRecords found;
    const auto take = [](std::vector<uint8_t>& into, const recording::Record& record) {
        into.assign(record.bytes.begin(), record.bytes.end());
    };
    const auto host = recording::each_record(relay(corpus, "steve"), [&](const auto& record) {
        const auto type = record.bytes.front();
        if (type == player_setup && record.tick == 0)
            take(found.setup, record);
        else if (type == unit_state && found.state.empty())
            take(found.state, record);
        else if (
            type == unit_names && record.bytes.size() > name_header &&
            record.bytes.size() != answer_bytes
        )
            take(found.batches.emplace_back(), record);
        return true;
    });
    const auto guest = recording::each_record(relay(corpus, "second"), [&](const auto& record) {
        if (record.bytes.front() == unit_names && record.bytes.size() == answer_bytes)
            take(found.answers.emplace_back(), record);
        return true;
    });
    OA_CHECK(host.acceptable() && guest.acceptable());
    // A batch sent again before its answer came is answered again too.
    for (auto* list : {&found.batches, &found.answers}) {
        std::vector<std::vector<uint8_t>> once;
        for (auto& record : *list)
            if (std::ranges::find(once, record) == once.end())
                once.push_back(std::move(record));
        *list = std::move(once);
    }
    return found;
}

/// Writes a recorded game out of single records.
class RoomFile {
  public:

    explicit RoomFile(const RoomRecords& records) : records_(records) {
        // The names below are not the whole catalogue, so unit states are not read by them.
        session::recording::game_file::Header header;
        header.mod = "a-mod";
        session::recording::game_file::put_header(header, bytes_);
    }

    void send(uint32_t from, uint32_t to, std::span<const uint8_t> record) {
        namespace game_file = session::recording::game_file;
        constexpr uint8_t stored[]{3};
        std::vector<uint8_t> clear{0xff, 0xff, 0xff, 0xff};
        clear.insert(clear.end(), record.begin(), record.end());
        std::vector<uint8_t> sealed;
        OA_CHECK(frames_.send_again(stored, clear, sealed));
        const auto payload = game_file::datagram_payload(from, to, sealed);
        game_file::put_chunk({.kind = game_file::ChunkKind::received, .payload = payload}, bytes_);
    }

    /// The first batches of the list, sent to everyone.
    void names(uint32_t from, std::size_t batches) {
        for (const auto& batch : std::span(records_.batches).first(batches))
            send(from, 0, batch);
    }

    /// The answers to those batches of another player's list.
    void answer(uint32_t from, uint32_t to, std::size_t batches) {
        for (const auto& checksum : std::span(records_.answers).first(batches))
            send(from, to, checksum);
    }

    void finish(uint32_t from, uint32_t to) {
        constexpr uint8_t whole[]{0x2d, 3, 0};
        send(from, to, whole);
    }

    void left(uint32_t id) {
        namespace game_file = session::recording::game_file;
        uint8_t payload[4];
        oa::base::bytes::store_le32(payload, id);
        game_file::put_chunk({.kind = game_file::ChunkKind::left, .payload = payload}, bytes_);
    }

    /// Starts the battle with one unit state of each player and reads the file.
    demo::Watch battle(std::initializer_list<uint32_t> players) {
        namespace game_file = session::recording::game_file;
        for (const auto id : players)
            send(id, 0, records_.state);
        game_file::put_chunk({.kind = game_file::ChunkKind::end}, bytes_);
        const auto folder = oa::test::make_scratch_directory("kingdoms-demo-units");
        const auto file = folder / "room.tkd";
        std::ofstream(file, std::ios::binary)
            .write(
                reinterpret_cast<const char*>(bytes_.data()),
                static_cast<std::streamsize>(bytes_.size())
            );
        auto watch = demo::prepare_watch(file);
        std::filesystem::remove_all(folder);
        return watch;
    }

  private:

    const RoomRecords& records_;
    session::recording::Frames frames_;
    std::vector<uint8_t> bytes_;
};

/// A recording gives the units its battle was played with, or it is refused.
void units_come_from_whole_lists(const std::filesystem::path& corpus) {
    constexpr auto refused =
        "The players had different unit files, and this recording does not say "
        "which units they all had.";
    constexpr uint32_t ann = 101, ben = 102, cat = 103;
    constexpr std::size_t some = 3, fewer = 2, batch_names = 8;
    const auto records = room_records(corpus);
    const auto all = records.batches.size();
    OA_CHECK(all == 9 && records.answers.size() == all);
    if (all != 9 || records.answers.size() != all)
        return;
    const auto whole = oa::base::bytes::load_le32(records.answers.back().data() + 3);
    OA_CHECK((whole & 0xffff) == 70);

    // One player's own log: the names it sent, and its answers to the other's.
    const auto own_log = [&](std::size_t own, std::size_t other) {
        RoomFile file(records);
        file.send(ann, 0, records.setup);
        file.names(ann, own);
        file.answer(ann, ben, other);
        file.finish(ann, ben);
        return file.battle({ann});
    };
    const auto equal = own_log(all, all);
    OA_CHECK(equal.problem.empty() && equal.shared_units.empty());
    OA_CHECK(equal.names_checksum == whole);
    OA_CHECK(own_log(all, some).problem == refused);
    OA_CHECK(own_log(some, all).problem == refused);

    // What a machine sent and received. The third player leaves while the battle loads.
    const auto room = [&](std::size_t guest, std::size_t third, bool third_finished) {
        RoomFile file(records);
        file.send(ann, 0, records.setup);
        file.names(ann, all);
        file.answer(ben, ann, all);
        file.names(ben, guest);
        file.answer(ann, ben, guest);
        if (third) {
            file.names(cat, third);
            file.answer(ann, cat, third);
        }
        file.finish(ann, ben);
        file.finish(ben, ann);
        if (third_finished)
            file.finish(cat, ann);
        if (third)
            file.left(cat);
        return file.battle({ann, ben});
    };
    const auto differed = room(some, 0, false);
    OA_CHECK(differed.problem.empty());
    OA_CHECK(differed.shared_units.size() == some * batch_names);
    const auto same = room(all, 0, false);
    OA_CHECK(same.problem.empty() && same.shared_units.empty() && same.names_checksum == whole);

    // A player who left before sending every name had no part in the battle's units.
    const auto early = room(all, fewer, false);
    OA_CHECK(early.problem.empty() && early.shared_units.empty());
    OA_CHECK(early.names_checksum == whole);
    const auto early_short = room(some, fewer, false);
    OA_CHECK(early_short.problem.empty());
    OA_CHECK(early_short.shared_units.size() == some * batch_names);
    // One who had sent them all may have had, which matters only if it changes the units.
    OA_CHECK(room(all, some, true).problem == refused);
    OA_CHECK(room(some, all, true).shared_units.size() == some * batch_names);
}

/// The players of every recorded game of the original had equal lists.
void recorded_games_have_equal_lists(const std::filesystem::path& corpus) {
    int battles = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(corpus)) {
        const auto name = entry.path().filename().string();
        if (!name.ends_with(".pcap") && !name.ends_with(".rec.zst"))
            continue;
        const auto watch = name.ends_with(".pcap") ? watch_capture(entry.path())
                                                   : demo::prepare_watch(entry.path());
        const bool plays = watch.problem.empty();
        OA_CHECK(plays || watch.problem == "The recording holds no battle.");
        if (!plays)
            std::fprintf(stderr, "%s: %s\n", entry.path().string().c_str(), watch.problem.c_str());
        OA_CHECK(watch.shared_units.empty());
        battles += plays;
    }
    std::printf("recorded battles with equal unit lists: %d\n", battles);
    OA_CHECK(battles >= 12);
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
    units_come_from_whole_lists(corpus);
    recorded_games_have_equal_lists(corpus);
    other_files_are_refused(corpus);
    return oa::test::check_exit_status();
}
