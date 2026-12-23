// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Recorded network matches: placement records and idle unit updates come back
// unchanged, and the seat advance sends placement on the ticks those matches
// recorded. Idle updates are broadcast by net_send_unit_state. The relay
// game's two sent streams are read with parse_cgr1 when the recordings
// directory has them.
#include "oa/kingdoms/netgame/match_status.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/session/recording/recording_walk.hpp"
#include "oa/kingdoms/sim/core/commands.hpp"
#include "oa/kingdoms/sim/core/session.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/scenario/victory.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <span>
#include <string_view>
#include <system_error>
#include <vector>

namespace {

namespace records = oa::kingdoms::netgame::records;
namespace recording = oa::kingdoms::session::recording;
namespace status = oa::kingdoms::netgame::match_status;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsNetSession;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsPlayerInfo;
using oa::kingdoms::KingdomsPlayerPool;

constexpr uint8_t kPlacement = 0x24;
constexpr uint8_t kUnitState = 0x2c;
constexpr uint8_t kSpeed = 0x18;
constexpr uint8_t kStall = 0x19;
constexpr uint8_t kPlacementReply = 0x25;
constexpr uint8_t kLocalSeat = 1;
constexpr uint8_t kRemoteSeat = 3;
constexpr int32_t kNetworkMission = 3;
constexpr uint32_t kFirstPlacementTick = 90;
constexpr uint32_t kPlacementStep = 120;
constexpr uint32_t kPlayThrough = 1890;
constexpr unsigned kPlayers = 2;
constexpr std::size_t kTickLimit = 4096;
constexpr unsigned kTypeBits = 8;

/// Captures that are not an undisturbed match of two seats played past `kPlayThrough`: a
/// monarch's death and the placement replies that follow a result, two rooms of three with
/// stall records, a match stopped soon after tick 600, and a match paused and played at every
/// speed.
constexpr std::string_view kOtherMatches[] = {
    "end-screen",
    "host-leaves-three",
    "host-migration",
    "integrity-mismatch",
    "pause-speeds",
};

struct Sent {
    std::array<uint8_t, sizeof(records::wire::PlayerStatus)> bytes{};
    std::size_t size{};
};

std::vector<uint8_t> read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

/// One dead unit in the rotation slot, so the sender writes an empty type id.
struct IdleUnit {
    oa::kingdoms::KingdomsUnit slot{};
    oa::kingdoms::sim::movement::UnitLinks link{};
    records::UnitStateCursors cursors{};
    records::UnitStateHooks hooks{};
    oa::kingdoms::KingdomsMatchSettings settings{};

    IdleUnit() { settings.unit_modulus = 1; }

    /// Broadcasts the idle update for `tick`. The sender writes the type, length, tick and end.
    void broadcast(records::RecordSession& session, uint32_t tick) {
        session.game.sim_tick = tick;
        session.game.type_id_bits = kTypeBits;
        slot = {};
        auto& player = session.game.players[0];
        player.unit_limit = 0;
        player.index = 0;
        records::net_send_unit_state(
            session,
            cursors,
            player,
            settings,
            {&slot, &slot},
            std::span<const oa::kingdoms::sim::movement::UnitLinks>(&link, 1),
            hooks
        );
    }
};

/// Applies one captured placement and sends it again from the updated seat.
void round_trip_placement(records::StatusSession& session, std::span<const uint8_t> bytes) {
    OA_CHECK(bytes.size() == sizeof(records::wire::PlayerStatus));
    if (bytes.size() != sizeof(records::wire::PlayerStatus))
        return;
    records::wire::PlayerStatus record{};
    std::memcpy(&record, bytes.data(), sizeof record);
    auto& sender = session.delivery.game.players[0];
    sender.pos_tick = -1;
    oa::kingdoms::sim::scenario::victory::Controller controller{};
    oa::kingdoms::sim::core::units::MissionHeader mission{};
    oa::kingdoms::sim::core::session::SeatInfoHooks seats{};
    oa::kingdoms::sim::scenario::victory::Hooks victory_hooks{};
    const records::StatusVictory victory{controller, mission, seats, victory_hooks};
    records::net_handle_player_status(session, record, &sender, victory);
    std::memcpy(session.outgoing.reserved, record.reserved, sizeof record.reserved);
    auto& sent = *static_cast<Sent*>(session.delivery.hooks.context);
    sent.size = 0;
    records::net_send_player_status(session, sender, nullptr, record.request);
    OA_CHECK(sent.size == bytes.size());
    OA_CHECK(
        sent.size == bytes.size() && std::memcmp(sent.bytes.data(), bytes.data(), bytes.size()) == 0
    );
}

struct Capture {
    int placement{};
    int idle{};
    int full{};
    int delta{};
    int speed{};
    int stall{};
    int reply{};
    int rejected{};
    std::array<uint16_t, kTickLimit> unit_ticks{};
    std::vector<uint32_t> placement_ticks;
};

void note_unit(
    records::RecordSession& session, IdleUnit& idle, Capture& seen, std::span<const uint8_t> record
) {
    OA_CHECK(record.size() >= 7);
    if (record.size() < 7)
        return;
    const auto tick = oa::netgame::load_u32(record.data() + 3);
    OA_CHECK(tick < kTickLimit);
    if (tick < kTickLimit)
        ++seen.unit_ticks[tick];
    const bool idle_record =
        record.size() == 10 && record[7] == 0xff && record[8] == 0xff && record[9] == 0;
    const bool ended = record.size() >= 9 && record[7] == 0xff && record[8] == 0xff;
    if (idle_record) {
        auto& sent = *static_cast<Sent*>(session.hooks.context);
        sent.size = 0;
        idle.broadcast(session, tick);
        OA_CHECK(sent.size == record.size());
        OA_CHECK(
            sent.size == record.size() &&
            std::memcmp(sent.bytes.data(), record.data(), record.size()) == 0
        );
        ++seen.idle;
    } else if (ended) {
        OA_CHECK(record.size() == 41 || record.size() == 42);
        ++seen.full;
    } else {
        OA_CHECK(record.size() == 14);
        ++seen.delta;
    }
}

void note_placement(Capture& seen, std::span<const uint8_t> record) {
    OA_CHECK(record.size() >= 18);
    if (record.size() < 18)
        return;
    seen.placement_ticks.push_back(oa::netgame::load_u32(record.data() + 14));
    ++seen.placement;
}

void read_capture(
    const std::filesystem::path& path, Capture& seen, records::RecordSession& session
) {
    const auto bytes = read_file(path);
    OA_CHECK(!bytes.empty());
    const auto layout = records::kingdoms_record_layout();
    recording::CaptureCounts counts{};
    recording::Frames frames;
    IdleUnit idle{};
    const auto complete = recording::read_pcap_records(
        bytes,
        &layout,
        counts,
        [&](std::span<const uint8_t> record) {
            OA_CHECK(!record.empty());
            if (record.empty())
                return true;
            const auto type = record[0];
            if (type == kPlacement)
                note_placement(seen, record);
            else if (type == kUnitState)
                note_unit(session, idle, seen, record);
            else if (type == kSpeed)
                ++seen.speed;
            else if (type == kStall)
                ++seen.stall;
            else if (type == kPlacementReply)
                ++seen.reply;
            return true;
        },
        frames
    );
    OA_CHECK(complete);
    seen.rejected += counts.rejected;
}

/// The two seats of one capture, and the placement ticks they share.
void check_players(Capture& seen) {
    std::sort(seen.placement_ticks.begin(), seen.placement_ticks.end());
    seen.placement_ticks.erase(
        std::unique(seen.placement_ticks.begin(), seen.placement_ticks.end()),
        seen.placement_ticks.end()
    );
    OA_CHECK(seen.rejected == 0);
    OA_CHECK(seen.speed == 0);
    OA_CHECK(seen.stall == 0);
    OA_CHECK(seen.reply == 0);
    OA_CHECK(seen.idle > 0);
    OA_CHECK(seen.delta == static_cast<int>(kPlayers));
    OA_CHECK(seen.unit_ticks[1] == kPlayers);
    uint32_t paired = 0;
    for (uint32_t tick = 1; tick < kTickLimit; ++tick) {
        OA_CHECK(seen.unit_ticks[tick] <= kPlayers);
        if (seen.unit_ticks[tick] == kPlayers)
            paired = tick;
    }
    OA_CHECK(paired >= kPlayThrough);
    for (uint32_t tick = 1; tick <= paired; ++tick)
        OA_CHECK(seen.unit_ticks[tick] == kPlayers);
    OA_CHECK(!seen.placement_ticks.empty());
    OA_CHECK(seen.placement_ticks.front() == kFirstPlacementTick);
    OA_CHECK(seen.placement_ticks.back() >= kPlayThrough);
    for (std::size_t i = 1; i < seen.placement_ticks.size(); ++i) {
        OA_CHECK(seen.placement_ticks[i] == seen.placement_ticks[i - 1] + kPlacementStep);
    }
}

struct Schedule {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    oa::kingdoms::sim::map::PathSearch search{};
    oa::kingdoms::sim::movement::SearchStores stores{};
    status::StatusState state{search, stores};
    KingdomsPlayerInfo info{};
    KingdomsPlayerPool pool{};
    std::vector<uint32_t> sent;

    explicit Schedule() {
        search.end_a = 1;
        game->finish_clock = -1;
        game->local_seat = 0;
        game->periodic_seat = 0;
        game->player_count = kPlayers;
        auto& local = game->players[0];
        local.occupied = 1;
        local.status = kLocalSeat;
        local.index = 0;
        local.units_built = 1;
        local.player_info = 1;
        local.float_object = 1;
        auto& remote = game->players[1];
        remote.occupied = 1;
        remote.status = kRemoteSeat;
        remote.index = 1;
        remote.units_built = 1;
        info.flags_hi = OA_KINGDOMS_INFO_HI_OPEN;
        state.pictures[0] = nullptr;
        state.pictures[1] = nullptr;
        state.finish.context = this;
        state.finish.sweep_enabled = [](void*) { return static_cast<uint8_t>(0); };
        auto& hooks = state.hooks;
        hooks.context = this;
        hooks.info = [](void* p, oa::kingdoms::oa_ref32) -> const KingdomsPlayerInfo& {
            return static_cast<Schedule*>(p)->info;
        };
        hooks.pool = [](void* p, oa::kingdoms::oa_ref32) -> const KingdomsPlayerPool& {
            return static_cast<Schedule*>(p)->pool;
        };
        hooks.mission_kind = [](void*, oa::kingdoms::oa_ref32) { return kNetworkMission; };
        hooks.won = [](void*, oa::kingdoms::oa_ref32) { return 0; };
        hooks.lost = [](void*, oa::kingdoms::oa_ref32) { return 0; };
        hooks.radar = [](void*) { return static_cast<oa::kingdoms::oa_ref32>(1); };
        hooks.mark_units = [](void*, oa::kingdoms::oa_ref32) {};
        hooks.refresh_map = [](void*, oa::kingdoms::oa_ref32) {};
        hooks.send_status = [](void* p, KingdomsPlayer&, uint32_t, uint8_t) {
            auto& schedule = *static_cast<Schedule*>(p);
            schedule.sent.push_back(schedule.game->sim_tick);
        };
        hooks.step_countdown = [](void*) {};
    }

    void run_until(uint32_t last) {
        for (uint32_t tick = 0; tick <= last; ++tick) {
            game->sim_tick = tick;
            status::net_tick_player_status(*game, 0, 0, state);
        }
    }
};

void check_schedule(const std::vector<uint32_t>& captured) {
    Schedule schedule;
    schedule.run_until(captured.back());
    OA_CHECK(schedule.sent.size() == captured.size());
    OA_CHECK(
        schedule.sent.size() == captured.size() &&
        std::memcmp(schedule.sent.data(), captured.data(), captured.size() * sizeof(uint32_t)) == 0
    );
}

void check_file(const std::filesystem::path& path) {
    auto game = std::make_unique<KingdomsGame>();
    auto& sender = game->players[0];
    sender.occupied = 1;
    sender.status = kLocalSeat;
    sender.index = 0;
    sender.directplay_id = 1;
    game->send_enable = OA_KINGDOMS_SEND_ENABLE;
    Sent sent{};
    records::RecordSession delivery{*game};
    delivery.queued = true;
    delivery.hooks.context = &sent;
    delivery.hooks.enqueue = [](void* context, uint32_t, std::span<const uint8_t> bytes) {
        auto& out = *static_cast<Sent*>(context);
        out.size = bytes.size();
        if (bytes.size() <= out.bytes.size())
            std::memcpy(out.bytes.data(), bytes.data(), bytes.size());
        return 1u;
    };
    std::array<KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_COUNT> info{};
    records::StatusSession session{delivery, info};

    Capture seen{};
    const auto bytes = read_file(path);
    OA_CHECK(!bytes.empty());
    const auto layout = records::kingdoms_record_layout();
    recording::CaptureCounts counts{};
    recording::Frames frames;
    const auto complete = recording::read_pcap_records(
        bytes,
        &layout,
        counts,
        [&](std::span<const uint8_t> record) {
            OA_CHECK(!record.empty());
            if (record.empty())
                return true;
            if (record[0] == kPlacement)
                round_trip_placement(session, record);
            return true;
        },
        frames
    );
    OA_CHECK(complete);
    read_capture(path, seen, delivery);
    check_players(seen);
    check_schedule(seen.placement_ticks);
    std::printf(
        "%s placement %d idle %d full %d delta %d through %u\n",
        path.parent_path().filename().string().c_str(),
        seen.placement,
        seen.idle,
        seen.full,
        seen.delta,
        seen.placement_ticks.empty() ? 0u : seen.placement_ticks.back()
    );
}

constexpr const char* kHostRelay = "513a65dedcef72-steve-out.rec.zst";
constexpr const char* kJoinRelay = "513a65dedcef72-second-out.rec.zst";
constexpr uint32_t kRelayLocal = 1;
constexpr uint32_t kRelayRemote = 2;

std::filesystem::path find_named(const std::filesystem::path& root, const char* name) {
    std::error_code error;
    if (!std::filesystem::exists(root, error))
        return {};
    std::filesystem::recursive_directory_iterator it(root, error);
    const std::filesystem::recursive_directory_iterator end;
    for (; !error && it != end; it.increment(error)) {
        if (it->is_regular_file(error) && it->path().filename() == name)
            return it->path();
    }
    return {};
}

bool same_bytes(std::span<const uint8_t> got, std::span<const uint8_t> want) {
    return got.size() == want.size() && std::memcmp(got.data(), want.data(), want.size()) == 0;
}

/// Seats for one relay recording. Handlers take the captured records, and the
/// senders broadcast the same bytes again.
struct RelayPlay {
    std::unique_ptr<KingdomsGame> held = std::make_unique<KingdomsGame>();
    KingdomsGame& game = *held;
    KingdomsNetSession network{};
    oa::kingdoms::sim::core::units::UnitEnv world{.game = &game};
    std::array<KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_RECORD_COUNT> info{};
    std::array<uint8_t, 512> packet{};
    records::Session match{game, network, world, info, packet};
    records::RecordSession delivery{game};
    Sent sent{};
    std::vector<std::vector<uint8_t>> directed;
    std::vector<uint8_t> inbox;
    oa::kingdoms::sim::core::commands::GameSpeed speed{};
    records::SpeedHooks speed_hooks{};

    RelayPlay() {
        game.match_phase = 3;
        game.send_enable = OA_KINGDOMS_SEND_ENABLE;
        auto& local = game.players[0];
        local.occupied = 1;
        local.status = kLocalSeat;
        local.index = 0;
        local.directplay_id = kRelayLocal;
        auto& remote = game.players[1];
        remote.occupied = 1;
        remote.status = kRemoteSeat;
        remote.index = 1;
        remote.directplay_id = kRelayRemote;
        delivery.queued = true;
        delivery.hooks.context = this;
        delivery.hooks.flush = [](void*, uint32_t) {};
        delivery.hooks.enqueue = [](void* context, uint32_t, std::span<const uint8_t> bytes) {
            auto& play = *static_cast<RelayPlay*>(context);
            play.sent.size = bytes.size();
            if (bytes.size() <= play.sent.bytes.size())
                std::memcpy(play.sent.bytes.data(), bytes.data(), bytes.size());
            return 1u;
        };
        delivery.hooks.directed =
            [](void* context, uint32_t, uint32_t, std::span<const uint8_t> bytes) {
                auto& play = *static_cast<RelayPlay*>(context);
                play.directed.emplace_back(bytes.begin(), bytes.end());
                return 1u;
            };
        speed_hooks.context = this;
        speed_hooks.online_speed_fixed = [](void*) { return false; };
        speed_hooks.mission_kind = [](void*) { return kNetworkMission; };
        speed_hooks.lookup_text = [](void*, const char* key) { return key; };
        speed_hooks.post_text = [](void*, const char*, uint32_t, uint32_t, uint8_t) {};
        match.hooks.context = this;
        match.hooks.receive = [](void* context,
                                 std::span<uint8_t> dest,
                                 KingdomsNetSession& net,
                                 records::SessionNotice&) {
            auto& play = *static_cast<RelayPlay*>(context);
            if (play.inbox.empty())
                return std::size_t{0};
            if (play.inbox.size() > dest.size())
                return std::size_t{0};
            std::memcpy(dest.data(), play.inbox.data(), play.inbox.size());
            const auto size = play.inbox.size();
            play.inbox.clear();
            net.receive_from = kRelayRemote;
            net.receive_to = kRelayLocal;
            return size;
        };
        match.hooks.tick = [](void*) -> uint32_t { return 0; };
        match.hooks.groups = [](void*) {};
        match.hooks.timeout = [](void*) {};
        match.hooks.speed = [](void* context, uint8_t value, int32_t send) {
            auto& play = *static_cast<RelayPlay*>(context);
            play.speed.target = -1;
            records::net_send_speed(play.delivery, play.speed, value, send != 0, play.speed_hooks);
        };
    }

    void feed(std::span<const uint8_t> record) {
        sent.size = 0;
        directed.clear();
        inbox.assign(record.begin(), record.end());
        const auto applied = records::net_dispatch_records(match);
        OA_CHECK(applied == 1);
        OA_CHECK(match.malformed == 0);
    }

    void send_speed(std::span<const uint8_t> record) {
        sent.size = 0;
        speed.target = -1;
        records::net_send_speed(delivery, speed, record[2], true, speed_hooks);
        OA_CHECK(
            sent.size == record.size() && sent.size <= sent.bytes.size() &&
            same_bytes({sent.bytes.data(), sent.size}, record)
        );
        feed(record);
        OA_CHECK(sent.size == 0);
        OA_CHECK(speed.target == record[2]);
    }

    void send_reply(std::span<const uint8_t> record) {
        directed.clear();
        game.players[0].sync_flag[game.players[1].index] = static_cast<uint8_t>(record[2] != 0);
        records::wire::PlayerStatus placement{};
        placement.request = 1;
        oa::kingdoms::sim::scenario::victory::Controller controller{};
        oa::kingdoms::sim::core::units::MissionHeader mission{};
        oa::kingdoms::sim::core::session::SeatInfoHooks seats{};
        oa::kingdoms::sim::scenario::victory::Hooks victory_hooks{};
        const records::StatusVictory victory{controller, mission, seats, victory_hooks};
        std::array<KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_COUNT> status_info{};
        records::StatusSession status{delivery, status_info};
        records::net_handle_player_status(status, placement, &game.players[1], victory);
        int replies = 0;
        bool matched = false;
        for (const auto& bytes : directed) {
            if (bytes.empty() || bytes[0] != kPlacementReply)
                continue;
            ++replies;
            matched = same_bytes(bytes, record);
        }
        OA_CHECK(replies == 1);
        OA_CHECK(matched);
        game.players[0].sync_flag[1] = 0;
        game.players[0].sync_ack[1] = 0;
        feed(record);
        OA_CHECK(game.players[0].sync_flag[1] == static_cast<uint8_t>(record[1] != 0));
        OA_CHECK(
            game.players[0].sync_ack[1] == static_cast<uint8_t>(record[1] != 0 && record[2] != 0)
        );
    }
};

bool idle_record(std::span<const uint8_t> record) {
    return record.size() == 10 && record[7] == 0xff && record[8] == 0xff && record[9] == 0;
}

/// Round-trips placement replies, speeds and idle unit updates from one sent stream.
void round_trip_relay(const std::filesystem::path& path, bool expect_speed) {
    const auto compressed = read_file(path);
    std::vector<uint8_t> blob;
    OA_CHECK(recording::inflate_recording(compressed, blob));
    if (blob.empty())
        return;
    std::vector<recording::Cgr1Record> payloads;
    OA_CHECK(recording::parse_cgr1(blob, payloads));
    RelayPlay play;
    IdleUnit idle;
    int replies = 0;
    int speeds = 0;
    int idles = 0;
    int moving = 0;
    const auto layout = records::kingdoms_record_layout();
    recording::Frames pipe;
    bool complete = true;
    for (const auto& frame : payloads) {
        recording::CaptureCounts counts{};
        if (!recording::split_capture_payload(
                frame.payload,
                &layout,
                counts,
                recording::CaptureFraming::relay,
                [&](std::span<const uint8_t> record) {
                    if (record.empty())
                        return true;
                    if (record[0] == kPlacementReply && record.size() == 3) {
                        play.send_reply(record);
                        ++replies;
                    } else if (record[0] == kSpeed && record.size() == 3 && record[1] != 0) {
                        play.send_speed(record);
                        ++speeds;
                    } else if (record[0] == kUnitState && record.size() >= 7) {
                        if (idle_record(record)) {
                            play.sent.size = 0;
                            idle.broadcast(play.delivery, oa::netgame::load_u32(record.data() + 3));
                            OA_CHECK(
                                play.sent.size == record.size() &&
                                play.sent.size <= play.sent.bytes.size() &&
                                same_bytes({play.sent.bytes.data(), play.sent.size}, record)
                            );
                            ++idles;
                        } else {
                            ++moving;
                        }
                    }
                    return true;
                },
                pipe
            )) {
            complete = false;
            break;
        }
    }
    OA_CHECK(complete);
    OA_CHECK(replies > 0);
    OA_CHECK(idles > 0);
    OA_CHECK(expect_speed ? speeds > 0 : speeds == 0);
    if (moving > 0) {
        std::printf(
            "owed %s: in-play unit updates that carry movement (%d)\n",
            path.filename().string().c_str(),
            moving
        );
    }
    std::printf(
        "%s replies %d speeds %d idle %d\n",
        path.filename().string().c_str(),
        replies,
        speeds,
        idles
    );
}

void check_relay(const std::filesystem::path& corpus) {
    const auto host = find_named(corpus, kHostRelay);
    const auto join = find_named(corpus, kJoinRelay);
    if (host.empty()) {
        std::printf("owed %s: placement replies 0x25, in-play unit updates 0x2c\n", kHostRelay);
    } else {
        round_trip_relay(host, false);
    }
    if (join.empty()) {
        std::printf(
            "owed %s: speed records 0x18, placement replies 0x25, in-play unit updates 0x2c\n",
            kJoinRelay
        );
    } else {
        round_trip_relay(join, true);
    }
}

} // namespace

int main() {
    const auto corpus = oa::test::kingdoms_corpus_directory();
    if (corpus.empty())
        oa::test::skip_test("kingdoms match capture", "OA_KINGDOMS_CORPUS_DIR is not set");
    const auto captures = corpus / "captures";
    std::vector<std::filesystem::path> files;
    for (const auto& scenario : std::filesystem::directory_iterator(captures)) {
        const auto folder = scenario.path().filename().string();
        if (!scenario.is_directory() ||
            std::find(std::begin(kOtherMatches), std::end(kOtherMatches), folder) !=
                std::end(kOtherMatches))
            continue;
        for (const char* name : {"host.pcap", "join.pcap"}) {
            const auto path = scenario.path() / name;
            if (std::filesystem::is_regular_file(path))
                files.push_back(path);
        }
    }
    std::sort(files.begin(), files.end());
    OA_CHECK(files.size() >= 10);
    for (const auto& path : files)
        check_file(path);
    check_relay(corpus);
    return oa::test::check_exit_status();
}
